#include "StdAfx.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/StateManager.h"
#include "../eterLib/ResourceManager.h"
#include "../eterLib/ShaderInit.h"
#include "../eterLib/Camera.h"
#include "../SphereLib/frustum.h"

#include "MapOutdoor.h"
#include "TerrainPatch.h"

#include "../EterBase/StepTimer.h"
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
#include "WaterReflectionDebug.h"
#include "WaterDebug.h"
#include <tuple>
#endif

#if defined(ENABLE_SSAO)
// Water SSR: private copy of the scene colour taken right before the water draw.
namespace
{
	ID3D11Texture2D*          s_pWaterSsrColor = nullptr;
	ID3D11ShaderResourceView* s_pWaterSsrColorSRV = nullptr;
	UINT                      s_uWaterSsrW = 0;
	UINT                      s_uWaterSsrH = 0;
	DXGI_FORMAT               s_eWaterSsrFmt = DXGI_FORMAT_UNKNOWN;

	bool WaterSsr_IsTypeless(DXGI_FORMAT f)
	{
		return f == DXGI_FORMAT_R8G8B8A8_TYPELESS || f == DXGI_FORMAT_B8G8R8A8_TYPELESS
			|| f == DXGI_FORMAT_R10G10B10A2_TYPELESS || f == DXGI_FORMAT_R16G16B16A16_TYPELESS;
	}

	bool WaterSsr_EnsureColor(ID3D11Device* pDev, const D3D11_TEXTURE2D_DESC& src)
	{
		if (s_pWaterSsrColor && s_uWaterSsrW == src.Width && s_uWaterSsrH == src.Height
			&& s_eWaterSsrFmt == src.Format)
			return true;
		if (s_pWaterSsrColorSRV) { s_pWaterSsrColorSRV->Release(); s_pWaterSsrColorSRV = nullptr; }
		if (s_pWaterSsrColor) { s_pWaterSsrColor->Release(); s_pWaterSsrColor = nullptr; }
		if (!pDev)
			return false;
		D3D11_TEXTURE2D_DESC d = {};
		d.Width = src.Width;
		d.Height = src.Height;
		d.MipLevels = 1;
		d.ArraySize = 1;
		d.Format = src.Format;
		d.SampleDesc.Count = 1;
		d.Usage = D3D11_USAGE_DEFAULT;
		d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		if (FAILED(pDev->CreateTexture2D(&d, nullptr, &s_pWaterSsrColor)) || !s_pWaterSsrColor)
			return false;
		if (FAILED(pDev->CreateShaderResourceView(s_pWaterSsrColor, nullptr, &s_pWaterSsrColorSRV)))
		{
			s_pWaterSsrColor->Release();
			s_pWaterSsrColor = nullptr;
			return false;
		}
		s_uWaterSsrW = src.Width;
		s_uWaterSsrH = src.Height;
		s_eWaterSsrFmt = src.Format;
		return true;
	}

	bool WaterSsr_SrvSize(ID3D11ShaderResourceView* pSRV, UINT& w, UINT& h)
	{
		w = h = 0;
		if (!pSRV)
			return false;
		ID3D11Resource* pRes = nullptr;
		pSRV->GetResource(&pRes);
		if (!pRes)
			return false;
		ID3D11Texture2D* pTex = nullptr;
		pRes->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&pTex);
		pRes->Release();
		if (!pTex)
			return false;
		D3D11_TEXTURE2D_DESC d = {};
		pTex->GetDesc(&d);
		pTex->Release();
		w = d.Width;
		h = d.Height;
		return true;
	}
}
#endif

// Water visibility from the previous frames (GPU occlusion query, never stalls).
// Lets the planar mirror + SSR copy be skipped while no water pixel is on screen
// (water near the player but hidden behind houses/hills cost ~1-2 ms GPU).
namespace
{
	enum { WATER_OCC_Q = 3 };
	ID3D11Query* s_apWaterOccQ[WATER_OCC_Q] = {};
	bool         s_abWaterOccPending[WATER_OCC_Q] = {};
	int          s_iWaterOccNext = 0;
	UINT64       s_ullWaterOccSamples = 1;
	bool         s_bWaterOccKnown = false;
	DWORD        s_dwWaterOccLastDrawMs = 0;
	ID3D11Device* s_waterDevice = nullptr; // Non-owning identity of the cached resources.
}

void CMapOutdoor::ReleaseWaterRenderResources()
{
	for (int i = 0; i < WATER_OCC_Q; ++i)
	{
		if (s_apWaterOccQ[i])
			s_apWaterOccQ[i]->Release();
		s_apWaterOccQ[i] = nullptr;
		s_abWaterOccPending[i] = false;
	}
	s_bWaterOccKnown = false;
	s_iWaterOccNext = 0;
#if defined(ENABLE_SSAO)
	if (s_pWaterSsrColorSRV)
		s_pWaterSsrColorSRV->Release();
	if (s_pWaterSsrColor)
		s_pWaterSsrColor->Release();
	s_pWaterSsrColorSRV = nullptr;
	s_pWaterSsrColor = nullptr;
#endif
	s_waterDevice = nullptr;
}

// Used by CPythonBackground::RenderWaterReflection.
bool MapOutdoorWater_WasVisibleRecently()
{
	// Unknown / stale (water not drawn for a while) → assume visible.
	if (!s_bWaterOccKnown)
		return true;
	if (ELTimer_GetMSec() - s_dwWaterOccLastDrawMs > 500)
		return true;
	return s_ullWaterOccSamples > 0;
}

void CMapOutdoor::LoadWaterTexture()
{
	UnloadWaterTexture();
	char buf[256];
	for (int i = 0; i < 30; ++i)
	{
		sprintf(buf, "d:/ymir Work/special/water/%02d.dds", i+1);
		m_WaterInstances[i].SetImagePointer((CGraphicImage *) CResourceManager::Instance().GetResourcePointer(buf));
	}

	CResource* pFoam = CResourceManager::Instance().GetResourcePointer(
		"d:/ymir work/special/water/foam.dds");
	if (!pFoam)
		pFoam = CResourceManager::Instance().GetResourcePointer(
			"d:/ymir work/special/water/foam.png");
	if (pFoam)
		m_WaterFoamInstance.SetImagePointer((CGraphicImage*)pFoam);

	CResource* pShoreFoam = CResourceManager::Instance().GetResourcePointer(
		"d:/ymir work/special/water/foam_shore.dds");
	if (!pShoreFoam)
		pShoreFoam = CResourceManager::Instance().GetResourcePointer(
			"d:/ymir work/special/water/shore_foam.dds");
	if (pShoreFoam)
		m_WaterShoreFoamInstance.SetImagePointer((CGraphicImage*)pShoreFoam);

	CResource* pWaterN = CResourceManager::Instance().GetResourcePointer(
		"d:/ymir work/special/water/water_normal.dds");
	if (!pWaterN)
		pWaterN = CResourceManager::Instance().GetResourcePointer(
			"D:/ymir work/terrainmaps/temp/normalmaps/playground_sand_nor_gl_1k.dds");
	if (pWaterN)
		m_WaterNormalInstance.SetImagePointer((CGraphicImage*)pWaterN);

	CResource* pWaveN = CResourceManager::Instance().GetResourcePointer(
		"d:/ymir work/special/water/wave_normal.dds");
	if (pWaveN)
		m_WaterWaveNormalInstance.SetImagePointer((CGraphicImage*)pWaveN);
	else if (pWaterN)
		m_WaterWaveNormalInstance.SetImagePointer((CGraphicImage*)pWaterN);
}

void CMapOutdoor::UnloadWaterTexture()
{
	for (int i = 0; i < 30; ++i)
		m_WaterInstances[i].Destroy();
	m_WaterFoamInstance.Destroy();
	m_WaterShoreFoamInstance.Destroy();
	m_WaterNormalInstance.Destroy();
	m_WaterWaveNormalInstance.Destroy();
}

void CMapOutdoor::RenderWater()
{
	if (s_waterDevice != ms_pDevice)
	{
		ReleaseWaterRenderResources();
		s_waterDevice = ms_pDevice;
	}
	if (m_PatchVector.empty() || !IsVisiblePart(PART_WATER))
		return;

	SHADERMANAGER.PushState();

	// --- Screen-space reflection setup (High water + reflection ON) ---
	// Characters/mobs/horses/pets are already drawn: one colour copy + the scene
	// depth lets water_ps reflect them for ~one full-screen copy + a short ray
	// march on water pixels only (no extra geometry pass).
	bool bWaterSSR = false;
	bool bSsrNeedRODSV = false;
	bool bSsrDepthMS = false; // v134c: depth read straight from the MSAA buffer (t11)
	ID3D11RenderTargetView* pSsrRTV = nullptr;
	ID3D11DepthStencilView* pSsrDSV = nullptr;
	ID3D11ShaderResourceView* pSsrDepthSRV = nullptr;
	ID3D11DeviceContext* pSsrCtx = SHADERMANAGER.GetActiveContext();
#if defined(ENABLE_SSAO)
	if (pSsrCtx
		&& MapOutdoorWater_WasVisibleRecently()
		&& Frustum::Instance().fWaterShaderEnable >= 0.5f
		&& Frustum::Instance().fWaterReflectEnable >= 0.5f
		&& Frustum::Instance().graphicsWaterLevel >= 1)
	{
		pSsrCtx->OMGetRenderTargets(1, &pSsrRTV, &pSsrDSV);
		ID3D11Texture2D* pSrcTex = nullptr;
		if (pSsrRTV && pSsrDSV)
		{
			ID3D11Resource* pRes = nullptr;
			pSsrRTV->GetResource(&pRes);
			if (pRes)
			{
				pRes->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&pSrcTex);
				pRes->Release();
			}
		}
		if (pSrcTex)
		{
			D3D11_TEXTURE2D_DESC sd = {};
			pSrcTex->GetDesc(&sd);
			if (!WaterSsr_IsTypeless(sd.Format) && WaterSsr_EnsureColor(ms_pDevice, sd))
			{
				if (sd.SampleDesc.Count > 1)
				{
#ifdef ENABLE_MSAA
					// v134c: read sample 0 of the MSAA depth through a read-only DSV
					// binding. The 8x full-screen depth resolve this used to cost
					// (~0.06 ms, and it left the shared per-frame resolve stale) is gone.
					if (pSsrDSV == ms_pMSAADepthStencilView && ms_pMSAADepthStencilViewReadOnly && ms_pMSAADepthStencilSRV)
					{
						pSsrDepthSRV = ms_pMSAADepthStencilSRV;
						bSsrNeedRODSV = true;
						bSsrDepthMS = true;
					}
					else
#endif
					{
						// Resolves MSAA depth into its own R32 texture (saves/restores OM).
						pSsrDepthSRV = ResolveAndGetDepthSRV();
						// Effects / items still write depth after water: the Hi-Z / ASSAO
						// resolve later this frame must not reuse this one.
						InvalidateResolvedDepth();
					}
				}
				else if (pSsrDSV == ms_pDepthStencilView && ms_pDepthStencilViewReadOnly && ms_pDepthStencilSRV)
				{
					// 1x: sample the live depth through a read-only DSV binding.
					pSsrDepthSRV = ms_pDepthStencilSRV;
					bSsrNeedRODSV = true;
				}
				UINT dw = 0, dh = 0;
				if (pSsrDepthSRV && (!WaterSsr_SrvSize(pSsrDepthSRV, dw, dh) || dw != sd.Width || dh != sd.Height))
				{
					pSsrDepthSRV = nullptr;
					bSsrNeedRODSV = false;
					bSsrDepthMS = false;
				}
				if (pSsrDepthSRV)
				{
					pSsrCtx->OMSetRenderTargets(0, nullptr, nullptr);
					if (sd.SampleDesc.Count > 1)
						pSsrCtx->ResolveSubresource(s_pWaterSsrColor, 0, pSrcTex, 0, sd.Format);
					else
						pSsrCtx->CopyResource(s_pWaterSsrColor, pSrcTex);
					pSsrCtx->OMSetRenderTargets(1, &pSsrRTV, pSsrDSV);
					bWaterSSR = true;
				}
			}
			pSrcTex->Release();
		}
	}
#endif

	Matrix matTexTransformWater;

	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	// LESSEQUAL: deck already in depth buffer stays above the sheet.
	// NO slope bias — at low camera angles MaxDepthSlope exploded and water
	// failed the depth test → pontoon legs/beams punched through ("iese din apa").
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHBIAS, 0);
	{
		float slopeBias = 0.0f;
		SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slopeBias);
	}
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);

	const DWORD dwWaterTime = (DWORD)DX::StepTimer::instance().GetTotalMillieSeconds();
	// WaterShadowMap-style binds:
	// t0 = foam, t1 = planar reflect, t2 = water_normal, t3 = shore foam, t4 = wave_normal.
	CGraphicTexture* pFoamTex = m_WaterFoamInstance.GetTexturePointer();
	CGraphicTexture* pShoreFoamTex = m_WaterShoreFoamInstance.GetTexturePointer();
	CGraphicTexture* pNormalTex = m_WaterNormalInstance.GetTexturePointer();
	CGraphicTexture* pWaveNormalTex = m_WaterWaveNormalInstance.GetTexturePointer();
	CGraphicTexture* pWaterAtlas = m_WaterInstances[(dwWaterTime / 70) % 30].GetTexturePointer();
	const bool bClassicWater = (Frustum::Instance().fWaterShaderEnable < 0.5f);
	if (bClassicWater)
	{
		// Classic Metin2: animated water atlas, no normals / foam layers
		if (pWaterAtlas)
			SHADERMANAGER.SetShaderResource(0, pWaterAtlas->GetD3DTexture());
		else if (pFoamTex)
			SHADERMANAGER.SetShaderResource(0, pFoamTex->GetD3DTexture());
	}
	else if (pFoamTex)
		SHADERMANAGER.SetShaderResource(0, pFoamTex->GetD3DTexture());
	else if (pWaterAtlas)
		SHADERMANAGER.SetShaderResource(0, pWaterAtlas->GetD3DTexture());

	// World-space water UVs (scale only). Do NOT multiply ViewInverse — on DX11 that
	// made the water atlas spin with the camera ("billboard waves").
	MatrixScaling(&matTexTransformWater, m_fWaterTexCoordBase, -m_fWaterTexCoordBase, 0.0f);

	SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_PD);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_WRAP);

	SHADERMANAGER.End();
	SHADERMANAGER.BeginWater();
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHBIAS, 0);
	{
		float slopeBias = 0.0f;
		SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slopeBias);
	}
	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &ms_matView);
	SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &ms_matProj);
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &matTexTransformWater);

	// Fog / view — keep MapManager distances; do NOT shove start to 28k (kills horizon haze).
	{
		float fogNear = SHADERMANAGER.GetFogStart();
		float fogFar = SHADERMANAGER.GetFogEnd();
		DWORD fogColor = 0xFF8090A0;
		bool bFogOn = SHADERMANAGER.GetFogEnabled();
		if (mc_pEnvironmentData)
			fogColor = (DWORD)mc_pEnvironmentData->FogColor;
		if (fogNear < 8000.0f)
			fogNear = 8000.0f;
		if (fogFar < fogNear + 4000.0f)
			fogFar = fogNear + 8000.0f;
		SHADERMANAGER.SetFog(bFogOn, fogNear, fogFar, fogColor, true);
	}

	// Keep sun dir for water glitter / pier shadow agreement — MUST match CSM latch
	// (raw env Direction drifted vs mesh → light/shadow after pontoon flipped with camera).
	{
		SHADERMANAGER.SetCharacterShadowPass(false);
		SHADERMANAGER.SetClassicCookieShadow(false);

		Vector3 sunDir(-0.45f, -0.35f, -0.82f);
		if (m_bShadowSunLatched)
		{
			sunDir.x = -m_v3ShadowSunDir.x;
			sunDir.y = -m_v3ShadowSunDir.y;
			sunDir.z = -m_v3ShadowSunDir.z;
		}
		else if (mc_pEnvironmentData
			&& mc_pEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_BACKGROUND])
		{
			const auto& d = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction;
			sunDir = Vector3(d.x, d.y, d.z);
		}
		else
		{
			sunDir = Frustum::Instance().treeLightDirection;
		}
		if (Vec3LengthSq(&sunDir) < 0.0001f)
			sunDir = Vector3(-0.45f, -0.35f, -0.82f);
		Vec3Normalize(&sunDir, &sunDir);
		float sunI = 1.0f;
		const bool bClassicWaterSun = (Frustum::Instance().fWaterShaderEnable < 0.5f);
		if (bClassicWaterSun)
		{
			// Low classic water: no sun intensity → PS skips glint path.
			sunI = 0.0f;
		}
		else if (mc_pEnvironmentData
			&& mc_pEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_BACKGROUND])
		{
			const auto& diff = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Diffuse;
			sunI = max(0.55f, (diff.r + diff.g + diff.b) / 3.0f);
			if (sunI > 1.25f) sunI = 1.25f;
		}
		SHADERMANAGER.SetSunDirection(sunDir.x, sunDir.y, sunDir.z, sunI);
	}

	if (bClassicWater)
	{
		if (pWaterAtlas)
			SHADERMANAGER.SetShaderResource(0, pWaterAtlas->GetD3DTexture());
		else if (pFoamTex)
			SHADERMANAGER.SetShaderResource(0, pFoamTex->GetD3DTexture());
		SHADERMANAGER.SetShaderResourceNullable(1, nullptr);
		SHADERMANAGER.SetFlatNormalTexture(2);
		SHADERMANAGER.SetFlatNormalTexture(3);
		SHADERMANAGER.SetFlatNormalTexture(4);
	}
	else
	{
		if (pFoamTex)
			SHADERMANAGER.SetShaderResource(0, pFoamTex->GetD3DTexture());
		else if (pWaterAtlas)
			SHADERMANAGER.SetShaderResource(0, pWaterAtlas->GetD3DTexture());
		SHADERMANAGER.SetShaderResourceNullable(1, nullptr);
		SHADERMANAGER.SetShaderResourceNullable(2, nullptr);
		SHADERMANAGER.SetShaderResourceNullable(3, nullptr);
		SHADERMANAGER.SetShaderResourceNullable(4, nullptr);
		// t2 = water_normal.dds
		if (pNormalTex)
			SHADERMANAGER.SetShaderResource(2, pNormalTex->GetD3DTexture());
		else
			SHADERMANAGER.SetFlatNormalTexture(2);
		// t3 = shore foam (breaking waves at edge)
		if (pShoreFoamTex)
			SHADERMANAGER.SetShaderResource(3, pShoreFoamTex->GetD3DTexture());
		else if (pFoamTex)
			SHADERMANAGER.SetShaderResource(3, pFoamTex->GetD3DTexture());
		else
			SHADERMANAGER.SetFlatNormalTexture(3);
		// t4 = wave_normal.dds (second ripple layer, like DX9 WaterShadowMap s4/s5)
		if (pWaveNormalTex)
			SHADERMANAGER.SetShaderResource(4, pWaveNormalTex->GetD3DTexture());
		else if (pNormalTex)
			SHADERMANAGER.SetShaderResource(4, pNormalTex->GetD3DTexture());
		else
			SHADERMANAGER.SetFlatNormalTexture(4);
	}
	SHADERMANAGER.SetSamplerState(2, SAMPLER_MINFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(2, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(2, SAMPLER_ADDRESSU, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(2, SAMPLER_ADDRESSV, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(3, SAMPLER_MINFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(3, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(3, SAMPLER_ADDRESSU, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(3, SAMPLER_ADDRESSV, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(4, SAMPLER_MINFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(4, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(4, SAMPLER_ADDRESSU, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(4, SAMPLER_ADDRESSV, ADDRESS_WRAP);

	// CSM on water surface: t5-t8 (t0-t4 are foam/reflect/normals). Do NOT call
	// BindDx11CascadeShadows here — it would stomp water normals on t2-t5.
	if (!bClassicWater
		&& Frustum::Instance().shadowType >= 2
		&& m_lpShadowMapSRV[0]
		&& m_bDrawShadow)
	{
		SHADERMANAGER.SetClassicCookieShadow(false);
		const int nSh = GetShadowCascadeCount();
		const int iBig = (nSh > 1) ? (nSh - 1) : 0;
		const int iFar = (nSh > 2) ? 2 : iBig;
		const int iMid = (nSh > 1) ? 1 : 0;
		SHADERMANAGER.SetShadowMatrices(&m_matShadowCascade[iBig], &m_matShadowCascade[0]);
		SHADERMANAGER.SetShadowMidFarMatrices(&m_matShadowCascade[iMid], &m_matShadowCascade[iFar]);
		float fOp = Frustum::Instance().shadowOpacity;
		SHADERMANAGER.SetShadowOpacity(fOp * 120.0f);
		SHADERMANAGER.SetShaderResource(5, m_lpShadowMapSRV[0]);
		SHADERMANAGER.SetShaderResource(6, m_lpShadowMapSRV[iMid] ? m_lpShadowMapSRV[iMid] : m_lpShadowMapSRV[0]);
		SHADERMANAGER.SetShaderResource(7, m_lpShadowMapSRV[iFar] ? m_lpShadowMapSRV[iFar] : m_lpShadowMapSRV[0]);
		SHADERMANAGER.SetShaderResource(8, m_lpShadowMapSRV[iBig] ? m_lpShadowMapSRV[iBig] : m_lpShadowMapSRV[0]);
		SHADERMANAGER.RestoreShadowComparisonSampler();
	}

	SHADERMANAGER.SetMaterialParams(bWaterSSR ? 1.0f : 0.0f, 0.0f, 0.0f, 0.0f);
	// graphicsWaterLevel: 0=Low/Med (no planar RT), 2=High/Ultra (mirror RT available).
	// Wave / contrast / tint / reflect opacity come from GameOption sliders (Frustum).
	{
		float waterQ = (float)Frustum::Instance().graphicsWaterLevel;
		if (waterQ < 0.0f)
			waterQ = 0.0f;
		if (waterQ > 2.0f)
			waterQ = 2.0f;
		SHADERMANAGER.SetGraphicsQuality(waterQ);
	}
	{
		float wave = Frustum::Instance().fWaterWaveIntensity;
		float contrast = Frustum::Instance().fWaterColorContrast;
		float tint = Frustum::Instance().fWaterColorTint;
		float reflectOp = Frustum::Instance().fWaterReflectOpacity;
		const bool bShaderOn = (Frustum::Instance().fWaterShaderEnable >= 0.5f);
		const bool bReflectWanted = bShaderOn
			&& (Frustum::Instance().fWaterReflectEnable >= 0.5f)
			&& (Frustum::Instance().graphicsWaterLevel >= 1);
		// Sliders drive the shader. Do not floor wave/reflect — that made
		// Game Options look stuck (always ~0.70 ripple and a forced mirror).
		if (!bShaderOn)
		{
			wave = 0.0f;
			reflectOp = 0.0f;
		}
		else if (!bReflectWanted)
			reflectOp = 0.0f;
		if (wave < 0.0f)
			wave = 0.0f;
		if (wave > 2.0f)
			wave = 2.0f;
		if (contrast < 0.5f)
			contrast = 0.5f;
		if (contrast > 1.5f)
			contrast = 1.5f;
		if (tint < 0.0f)
			tint = 0.0f;
		if (tint > 1.0f)
			tint = 1.0f;
		if (reflectOp < 0.0f)
			reflectOp = 0.0f;
		if (reflectOp > 1.0f)
			reflectOp = 1.0f;
		SHADERMANAGER.SetWaterVisualParams(wave, contrast, tint, reflectOp);
		SHADERMANAGER.SetGlobalSpecularLightPower(
			bShaderOn ? Frustum::Instance().fLightSpecularPower : 0.0f);
	}
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
	SHADERMANAGER.SetReflectionClipZ(Frustum::Instance().waterLevel);
	if (HasWaterReflectVP())
		SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &GetWaterReflectVP());
	if (GetWaterReflectionSRV()
		&& Frustum::Instance().graphicsWaterLevel >= 1
		&& Frustum::Instance().fWaterReflectEnable >= 0.5f
		&& Frustum::Instance().fWaterShaderEnable >= 0.5f)
	{
		SHADERMANAGER.SetShaderResource(1, GetWaterReflectionSRV());
		SHADERMANAGER.SetSamplerState(1, SAMPLER_MINFILTER, FILTER_LINEAR);
		SHADERMANAGER.SetSamplerState(1, SAMPLER_MAGFILTER, FILTER_LINEAR);
		SHADERMANAGER.SetSamplerState(1, SAMPLER_MIPFILTER, FILTER_LINEAR);
		SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
		SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	}
#else
	SHADERMANAGER.SetReflectionClipZ(0.0f);
#endif

	MatrixIdentity(&m_matWorldForCommonUse);
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matWorldForCommonUse);
	STATEMANAGER.DisableClipPlane(0);
	SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
	SHADERMANAGER.CommitChanges();

#if defined(ENABLE_SSAO)
	if (bWaterSSR && pSsrCtx)
	{
		if (bSsrNeedRODSV)
		{
#ifdef ENABLE_MSAA
			ID3D11DepthStencilView* pRO = bSsrDepthMS ? ms_pMSAADepthStencilViewReadOnly : ms_pDepthStencilViewReadOnly;
#else
			ID3D11DepthStencilView* pRO = ms_pDepthStencilViewReadOnly;
#endif
			pSsrCtx->OMSetRenderTargets(1, &pSsrRTV, pRO);
		}
		// water_ps: t10 = 1x / resolved depth, t11 = MSAA depth (sample 0); the unbound one reads as 0x0.
		ID3D11ShaderResourceView* aSsrSRV[3] = { s_pWaterSsrColorSRV,
			bSsrDepthMS ? nullptr : pSsrDepthSRV, bSsrDepthMS ? pSsrDepthSRV : nullptr };
		pSsrCtx->PSSetShaderResources(9, 3, aSsrSRV);
	}
#endif

	// Occlusion query around the sheet: poll old results (no flush, no stall),
	// then measure this frame's draw.
	ID3D11Query* pOccQ = nullptr;
	if (pSsrCtx && ms_pDevice)
	{
		for (int k = 0; k < WATER_OCC_Q; ++k)
		{
			const int qi = (s_iWaterOccNext + k) % WATER_OCC_Q;
			if (!s_abWaterOccPending[qi] || !s_apWaterOccQ[qi])
				continue;
			UINT64 n = 0;
			if (pSsrCtx->GetData(s_apWaterOccQ[qi], &n, sizeof(n), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK)
			{
				s_ullWaterOccSamples = n;
				s_bWaterOccKnown = true;
				s_abWaterOccPending[qi] = false;
			}
		}
		const int cur = s_iWaterOccNext;
		if (!s_apWaterOccQ[cur])
		{
			D3D11_QUERY_DESC qd = {};
			qd.Query = D3D11_QUERY_OCCLUSION;
			ms_pDevice->CreateQuery(&qd, &s_apWaterOccQ[cur]);
		}
		if (s_apWaterOccQ[cur] && !s_abWaterOccPending[cur])
		{
			pOccQ = s_apWaterOccQ[cur];
			pSsrCtx->Begin(pOccQ);
		}
	}

	for (const auto& patch : m_PatchVector)
		DrawWater(patch.second);

	if (pOccQ)
	{
		pSsrCtx->End(pOccQ);
		s_abWaterOccPending[s_iWaterOccNext] = true;
		s_iWaterOccNext = (s_iWaterOccNext + 1) % WATER_OCC_Q;
	}
	s_dwWaterOccLastDrawMs = ELTimer_GetMSec();

	if (pSsrCtx && (bWaterSSR || pSsrRTV || pSsrDSV))
	{
		if (bWaterSSR)
		{
			ID3D11ShaderResourceView* aNull[3] = { nullptr, nullptr, nullptr };
			pSsrCtx->PSSetShaderResources(9, 3, aNull);
			if (bSsrNeedRODSV)
				pSsrCtx->OMSetRenderTargets(1, &pSsrRTV, pSsrDSV);
		}
		if (pSsrRTV) pSsrRTV->Release();
		if (pSsrDSV) pSsrDSV->Release();
		pSsrRTV = nullptr;
		pSsrDSV = nullptr;
	}

	m_matWorldForCommonUse._43 = 0.0f;

	SHADERMANAGER.End();
	SHADERMANAGER.SetShaderResourceNullable(1, nullptr);
	SHADERMANAGER.SetShaderResourceNullable(2, nullptr);
	SHADERMANAGER.SetShaderResourceNullable(3, nullptr);
	SHADERMANAGER.SetShaderResourceNullable(4, nullptr);
	SHADERMANAGER.SetShaderResourceNullable(5, nullptr);
	SHADERMANAGER.SetShaderResourceNullable(6, nullptr);
	SHADERMANAGER.SetShaderResourceNullable(7, nullptr);
	SHADERMANAGER.SetShaderResourceNullable(8, nullptr);
	// Clear water depth bias so later passes are not pushed back.
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHBIAS, 0);
	{
		float slopeBias0 = 0.0f;
		SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, *(DWORD*)&slopeBias0);
	}
	// Restore underwater-shadow encoding (positive y would clip mesh/terrain).
	SHADERMANAGER.SetWaterSurfaceShadowZ(Frustum::Instance().waterLevel);
	SHADERMANAGER.SetTwoTextureBlend(false);
	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetWaterVisualParams(
		Frustum::Instance().fPuddleEnable,
		Frustum::Instance().puddleThreshold,
		Frustum::Instance().fPuddleReflectOpacity);
	{
		float restoreQ = 1.0f;
		if (Frustum::Instance().graphicsLevel >= 2)
			restoreQ = 2.0f;
		SHADERMANAGER.SetGraphicsQuality(restoreQ);
	}
	SHADERMANAGER.PopState();
}

void CMapOutdoor::DrawWater(long patchnum)
{
	assert(NULL!=m_pTerrainPatchProxyList);
	if (!m_pTerrainPatchProxyList)
		return;

	CTerrainPatchProxy& rkTerrainPatchProxy = m_pTerrainPatchProxyList[patchnum];

	if (!rkTerrainPatchProxy.isUsed())
		return;

	if (!rkTerrainPatchProxy.isWaterExists())
		return;

	CGraphicVertexBuffer* pkVB=rkTerrainPatchProxy.GetWaterVertexBufferPointer();
	if (!pkVB)
		return;

	if (!pkVB->GetD3DVertexBuffer())
		return;

	UINT uPriCount=rkTerrainPatchProxy.GetWaterFaceCount();
	if (!uPriCount)
		return;

	SHADERMANAGER.SetVertexBuffer(0, pkVB->GetD3DVertexBuffer(), sizeof(SWaterVertex));
	SHADERMANAGER.Draw(TOPOLOGY_TRIANGLELIST, 0, uPriCount);

	ms_faceCount += uPriCount;
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
bool CMapOutdoor::FindNearestWaterSurfaceZ(float fRefX, float fRefY, float& outSurfaceZ, float fMaxXYDist)
{
	if (m_PatchVector.empty() || !m_pTerrainPatchProxyList)
		return false;

	const float fMax2 = (fMaxXYDist > 1.0f) ? (fMaxXYDist * fMaxXYDist) : 1e20f;
	float fBestDist2 = fMax2;
	bool bFound = false;

	for (size_t i = 0; i < m_PatchVector.size(); ++i)
	{
		const long patchnum = m_PatchVector[i].second;
		if (patchnum < 0)
			continue;

		CTerrainPatchProxy& rkProxy = m_pTerrainPatchProxyList[patchnum];
		if (!rkProxy.isUsed() || !rkProxy.isWaterExists())
			continue;

		float fWaterX = 0.0f, fWaterY = 0.0f, fWaterZ = 0.0f;
		if (!rkProxy.GetWaterSamplePosition(fWaterX, fWaterY, fWaterZ))
			continue;

		const float fDx = fWaterX - fRefX;
		const float fDy = fWaterY - fRefY;
		const float fDist2 = fDx * fDx + fDy * fDy;
		if (fDist2 < fBestDist2)
		{
			fBestDist2 = fDist2;
			outSurfaceZ = fWaterZ;
			bFound = true;
		}
	}

	return bFound;
}

void CMapOutdoor::RebuildWaterSurfacePoints()
{
	if (m_PatchVector.empty() || !m_pTerrainPatchProxyList)
		return;

	for (size_t i = 0; i < m_PatchVector.size(); ++i)
	{
		const long patchnum = m_PatchVector[i].second;
		if (patchnum < 0)
			continue;

		CTerrainPatchProxy& rkProxy = m_pTerrainPatchProxyList[patchnum];
		if (!rkProxy.isUsed() || !rkProxy.isWaterExists())
			continue;

		float sampleX = 0.0f, sampleY = 0.0f, sampleZ = 0.0f;
		if (!rkProxy.GetWaterSamplePosition(sampleX, sampleY, sampleZ))
			continue;

		bool tooClose = false;
		for (const auto& point : Frustum::Instance().waterPoints)
		{
			float waterX, waterY, waterZ;
			std::tie(waterX, waterY, waterZ) = point;

			const float dx = waterX - sampleX;
			const float dy = waterY - sampleY;
			const float dz = waterZ - sampleZ;
			const float distance = sqrtf(dx * dx + dy * dy + dz * dz);
			if (distance < 300.0f)
			{
				tooClose = true;
				break;
			}
		}

		if (!tooClose && Frustum::Instance().waterPoints.size() < 512)
			Frustum::Instance().waterPoints.insert(std::make_tuple(sampleX, sampleY, sampleZ));
	}
}

bool CMapOutdoor::HasActiveWaterPatches()
{
	if (m_PatchVector.empty() || !m_pTerrainPatchProxyList)
		return false;

	for (size_t i = 0; i < m_PatchVector.size(); ++i)
	{
		const long patchnum = m_PatchVector[i].second;
		if (patchnum < 0)
			continue;
		if (!m_pTerrainPatchProxyList[patchnum].isUsed())
			continue;
		if (m_pTerrainPatchProxyList[patchnum].isWaterExists())
			return true;
	}
	return false;
}

bool CMapOutdoor::IsWaterVisible()
{
	// DX11: no occlusion query — visible if any water patches are active.
	return HasActiveWaterPatches();
}
#endif

