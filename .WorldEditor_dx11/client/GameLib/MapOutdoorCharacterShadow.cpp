#include "StdAfx.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/VTFInstanceManager.h"
#include "../eterlib/Camera.h"
#include "../eterLib/ShaderInit.h"
#include "../EterBase/StepTimer.h"
#include "../eterBase/Timer.h"
#include "../UserInterface/Locale_inc.h"
#include "../UserInterface/PythonCharacterManager.h"
#include "../UserInterface/InstanceBase.h"
#ifdef AET2_CUSTOM_VEGETATION
#include "../AthVegetation/VegetationManager.h"
#include "../AthVegetation/VegetationGrass.h"
#endif
#ifdef AET2_GRASS_GPU
#include <map>
#include <memory>
#include <vector>
#include <string>
#include "../eterPack/EterPackManager.h"
#include "../eterBase/FileLoader.h"
#include "../eterLib/ResourceManager.h"
#include "../eterLib/GrpImage.h"
#include "../eterLib/GrpImageTexture.h"
#include "../SphereLib/frustum.h"
#include "../eterBase/Timer.h"
#include "../eterBase/ClientPath.h"
#include "../eterBase/ClientDebugFiles.h"
#include "../eterBase/Debug.h"
#endif

#include "MapOutdoor.h"
#include "FlyingObjectManager.h"
#include "GrassGpuDebug.h"
#include "../eterLib/GpuFrameTimer.h"
#include "../AthVegetation/AthTreeForestDX11.h"

static SGrassGpuFrame s_grassGpuDbg;

// Player position at last successful C1+ bake (amortize compare — not sun-shifted center).
static Vector3 s_vShadowAmortizePlayer[4];
// After chars moved to C0, Mid must rebuild once without them (clears frozen char depth).
static bool s_bMidCharlessReady = false;
// Mid-only tree cast: Far/Big still hold old tree depth until scrubbed once.
static bool s_bScrubbedFarTreeDepth = false;
// Player pos when cascade center was last rebuilt — orbit must NOT move the SM.
static Vector3 s_vShadowCenterPlayerAnchor[4];
// Exact light matrices reused while standing still — kills flea-crawl when camera orbits.
static Matrix s_matShadowLightViewSaved[4];
static Matrix s_matShadowLightProjSaved[4];
static bool s_bShadowLightMatSaved[4] = {};
static float s_fShadowSunStepAccum = 0.0f;

// ---------------------------------------------------------------------------
// High CSM layout (world units, 100 = 1 m). One table instead of four layers of
// ad-hoc multipliers that made C2 (64 m) almost the same as C1 (55 m) while
// characters only cast inside a 10 m box.
//   C0  40 m  @4096  characters (≤96 nearest) + props within ~11 m, every frame
//   C1  65 m  @2048  props + trees (live wind) + stones
//   C2 180 m  @2048  props + trees + stones (static, re-baked on re-center)
//   C3 420 m  @1024  big props + trees + stones (static)
// C1..C3 are world-anchored: the light matrix stays fixed until the player
// walks kCsmRecenter * size away, so walking no longer re-bakes every frame.
// ---------------------------------------------------------------------------
// C0 = live characters/mobs (every frame). 6000u = 60 m field at ~1.5 u/texel on 4096
// (was 4000: chars ~20 m away already had no shadow). C1 follows so it still extends C0.
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
// v125: C0 8000u on 5504 texels = the same 1.45 u/texel as 6000u @4096, so the
// character field reaches ~40 m with identical sharpness. C3 at 2048 (was 1024,
// 41 u/texel) so far shadows do not turn into blobs that sharpen on approach.
static const float kCsmOrtho[4]    = { 8000.0f, 9000.0f, 18000.0f, 42000.0f };
// v128: Mid (C1, the tree / prop shadows around the player) 3072 instead of
// 2048 -> 2.9 u/texel instead of 4.4: visibly sharper tree and house shadows.
static const WORD  kCsmLadderCap[4] = { 5504, 3072, 2048, 2048 };
#else
static const float kCsmOrtho[4]    = { 6000.0f, 9000.0f, 18000.0f, 42000.0f };
static const WORD  kCsmLadderCap[4] = { 4096, 2048, 2048, 1024 };
#endif
static const float kCsmRecenter[4] = { 0.0f, 0.10f, 0.12f, 0.12f };
// Safety re-bake (frames) for streamed areas / doors / spawns while standing still.
static const DWORD kCsmSafetyFrames[4] = { 1, 120, 90, 180 };
static DWORD s_adwCsmLastBake[4] = {};
static bool  s_abCsmKeepCenter[4] = {};

// Map Update feeds CAMERA into m_v3Player. CSM must track the CHARACTER —
// looking down + orbit made camera XY circle the player → shadows walked with you.
bool CMapOutdoor::GetShadowAnchorGfx(Vector3& outGfx) const
{
	CInstanceBase* pMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pMain)
		return false;
	// Prefer pixel→graphic (x, -y, z) — matches camera target / map convention.
	TPixelPosition pp;
	pMain->NEW_GetPixelPosition(&pp);
	outGfx.x = pp.x;
	outGfx.y = -pp.y;
	outGfx.z = pp.z;
	if (fabsf(outGfx.x) < 1.0f && fabsf(outGfx.y) < 1.0f && fabsf(outGfx.z) < 1.0f)
	{
		const Vector3& p = pMain->GetGraphicThingInstanceRef().GetPosition();
		if (fabsf(p.x) < 1.0f && fabsf(p.y) < 1.0f && fabsf(p.z) < 1.0f)
			return false;
		outGfx.x = p.x;
		outGfx.y = p.y;
		outGfx.z = p.z;
	}
	return true;
}

SGrassGpuFrame& GrassGpuDebugFrame()
{
	return s_grassGpuDbg;
}

static double GrassGpuMs(const LARGE_INTEGER& a, const LARGE_INTEGER& b)
{
	static LARGE_INTEGER s_freq;
	if (s_freq.QuadPart == 0)
		QueryPerformanceFrequency(&s_freq);
	if (s_freq.QuadPart == 0)
		return 0.0;
	return (double)(b.QuadPart - a.QuadPart) * 1000.0 / (double)s_freq.QuadPart;
}

static int recreate = false;

void CMapOutdoor::SetShadowCascadeCount(int n)
{
	if (n < 1) n = 1;
	if (n > CSM_NUM_CASCADES) n = CSM_NUM_CASCADES;
	if (m_iShadowCascadeCount != n)
	{
		m_iShadowCascadeCount = n;
		// Drop unused cascade textures (e.g. leftover C3 after High→3).
		recreate = true;
	}
}

bool CMapOutdoor::CreateShadowMap(WORD size, ID3D11Texture2D** ppTexture, ID3D11ShaderResourceView** ppSRV,
								  ID3D11RenderTargetView** ppRTV, ID3D11DepthStencilView** ppDSV)
{
	if (!ms_pDevice)
		return false;

	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = size;
	texDesc.Height = size;
	texDesc.MipLevels = 1;
	texDesc.ArraySize = 1;
	texDesc.Format = DXGI_FORMAT_R32_TYPELESS;
	texDesc.SampleDesc.Count = 1;
	texDesc.Usage = D3D11_USAGE_DEFAULT;
	texDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

	if (FAILED(ms_pDevice->CreateTexture2D(&texDesc, nullptr, ppTexture)))
		return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;
	if (FAILED(ms_pDevice->CreateShaderResourceView(*ppTexture, &srvDesc, ppSRV)))
	{
		SAFE_RELEASE(*ppTexture);
		return false;
	}

	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
	dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	if (FAILED(ms_pDevice->CreateDepthStencilView(*ppTexture, &dsvDesc, ppDSV)))
	{
		SAFE_RELEASE(*ppSRV);
		SAFE_RELEASE(*ppTexture);
		return false;
	}

	if (ppRTV)
		*ppRTV = nullptr;
	return true;
}

void CMapOutdoor::SetShadowTextureSize(WORD size)
{
	if (m_wShadowMapSize != size)
	{
		recreate = true;
		m_bCharCookieValid = false;
		m_bTreeCookieValid = false;
		Tracenf("ShadowTextureSize changed %d -> %d", m_wShadowMapSize, size);
	}
	m_wShadowMapSize = size;
	if (size > 0)
		SHADERMANAGER.SetShadowTexelSize(1.0f / (float)size);   // real texel size for the PCF kernel
}

void CMapOutdoor::BindDx11CascadeShadows()
{
	// Never leave shadow-depth pass flag on during color receive (kills lighting on piers).
	SHADERMANAGER.SetCharacterShadowPass(false);

	// Low: char cookie; tree cookie only when treeShadow>=2 actually rendered it.
	if (Frustum::Instance().shadowType < 2)
	{
		ID3D11ShaderResourceView* pChar = m_lpCharacterShadowMapTexture;
		if (!pChar)
			return;
		const bool bTreeCookie =
			(Frustum::Instance().treeShadow >= 2) && m_lpTreeCookieSRV && m_bTreeCookieValid;
		ID3D11ShaderResourceView* pTree = bTreeCookie ? m_lpTreeCookieSRV : pChar;
		SHADERMANAGER.SetClassicCookieShadow(true);
		SHADERMANAGER.SetShadowTextures(pTree, pChar);
		SHADERMANAGER.SetShadowMidFarTextures(pTree, pTree);
		const Matrix* pCharMat = reinterpret_cast<const Matrix*>(&m_matCharShadowForTerrain);
		const Matrix* pTreeMat = bTreeCookie
			? reinterpret_cast<const Matrix*>(&m_matTreeShadowForTerrain)
			: pCharMat;
		SHADERMANAGER.SetShadowMatrices(pTreeMat, pCharMat);
		SHADERMANAGER.SetShadowMidFarMatrices(pTreeMat, pTreeMat);
		SHADERMANAGER.RestoreShadowComparisonSampler();
		return;
	}

	// High/cascade: always clear cookie mode first (EndCookie may have left it ON)
	SHADERMANAGER.SetClassicCookieShadow(false);
	if (!m_lpShadowMapSRV[0])
		return;

	// Slot map: Local=C0, Mid=C1, Far=C2 (when 3+), Big=last.
	// Never fall Mid/Far back to C0 — that made terrain sample chars-only into the
	// Mid slot and painted the bright C0 rectangle while "thinking" Mid was bound.
	const int nSh = GetShadowCascadeCount();
	const int iBig = (nSh > 1) ? (nSh - 1) : 0;
	const int iFar = (nSh > 2) ? 2 : iBig;
	const int iMid = (nSh > 1) ? 1 : 0;
	ID3D11ShaderResourceView* pBig = m_lpShadowMapSRV[iBig] ? m_lpShadowMapSRV[iBig] : m_lpShadowMapSRV[0];
	ID3D11ShaderResourceView* pMid = (iMid > 0 && m_lpShadowMapSRV[iMid]) ? m_lpShadowMapSRV[iMid] : pBig;
	ID3D11ShaderResourceView* pFar = (iFar > 0 && m_lpShadowMapSRV[iFar]) ? m_lpShadowMapSRV[iFar] : pMid;
	// C0 bake skipped — mesh Local fallback aliases Mid (valid depth).
	ID3D11ShaderResourceView* pLocal = m_lpShadowMapSRV[0];
	const Matrix* pLocalMat = &m_matShadowCascade[0];
	if ((!m_bShadowCascadeValid[0] || !pLocal) && pMid)
	{
		pLocal = pMid;
		pLocalMat = &m_matShadowCascade[iMid];
	}
	// Do NOT alias Local→Mid while FLY_EXP is alive — that masked s2 poison by
	// dropping C0 and could strengthen the Mid ortho edge (same diagonal look).
	// Fix is RestoreShadowComparisonSampler / PopState lighting at the fly source.
	SHADERMANAGER.SetShadowTextures(pBig, pLocal);
	SHADERMANAGER.SetShadowMidFarTextures(pMid, pFar);
	SHADERMANAGER.SetShadowMatrices(&m_matShadowCascade[iBig], pLocalMat);
	SHADERMANAGER.SetShadowMidFarMatrices(
		&m_matShadowCascade[(iMid > 0) ? iMid : iBig],
		&m_matShadowCascade[(iFar > 0) ? iFar : ((iMid > 0) ? iMid : iBig)]);
	{
		const WORD cMid = (m_wCascadeMapSize[iMid] > 0) ? m_wCascadeMapSize[iMid] : m_wShadowMapSize;
		if (cMid > 0)
			SHADERMANAGER.SetShadowTexelSize(1.0f / (float)cMid);
	}
	// Water/normals may have stomped slot-2 comparison sampler — restore before receive.
	SHADERMANAGER.RestoreShadowComparisonSampler();
}

void CMapOutdoor::InvalidateShadowSun()
{
	m_bShadowSunLatched = false;
	s_fShadowSunStepAccum = 0.0f;
	m_fShadowSunBlendBoost = 0.0f;
	for (int i = 0; i < CSM_NUM_CASCADES; ++i)
	{
		m_bShadowCascadeValid[i] = false;
		s_bShadowLightMatSaved[i] = false;
	}
}

void CMapOutdoor::InvalidateTreeCookie()
{
	m_bTreeCookieValid = false;
	m_bCharCookieValid = false;
}

void CMapOutdoor::CreateCharacterShadowTexture()
{
	extern bool GRAPHICS_CAPS_CAN_NOT_DRAW_SHADOW;
	if (GRAPHICS_CAPS_CAN_NOT_DRAW_SHADOW)
		return;
	if (!ms_pDevice)
		return;

	// Unbind before Release — otherwise nvwgf2um crashes (use-after-free SRV/DSV)
	if (ms_pContext)
	{
		m_bShadowRenderActive = false;
		SHADERMANAGER.SetShadowTextures(nullptr, nullptr);
		SHADERMANAGER.SetShadowMidFarTextures(nullptr, nullptr);
		SHADERMANAGER.UnbindPixelShaderResources();
		ID3D11ShaderResourceView* nullSRV[16] = {};
		ms_pContext->PSSetShaderResources(0, 16, nullSRV);
		ms_pContext->VSSetShaderResources(0, 16, nullSRV);
		SHADERMANAGER.RestoreShadowComparisonSampler();
	}

	ReleaseCharacterShadowTexture();

	for (int i = 0; i < CSM_NUM_CASCADES; ++i)
	{
		m_bShadowCascadeValid[i] = false;
		s_vShadowAmortizePlayer[i] = Vector3(0.0f, 0.0f, 0.0f);
		s_vShadowCenterPlayerAnchor[i] = Vector3(0.0f, 0.0f, 0.0f);
	}
	s_bMidCharlessReady = false;
	s_bScrubbedFarTreeDepth = false;
	m_bCharCookieValid = false;
	m_bTreeCookieValid = false;

	if (IsLowTextureMemory())
		SetShadowTextureSize(128);

	m_fShadowOpacity = SHADOW_OPACITY_DEFAULT;

	m_ShadowMapViewport.TopLeftX = 1.0f;
	m_ShadowMapViewport.TopLeftY = 1.0f;
	m_ShadowMapViewport.Width = static_cast<float>(m_wShadowMapSize - 2);
	m_ShadowMapViewport.Height = static_cast<float>(m_wShadowMapSize - 2);
	m_ShadowMapViewport.MinDepth = 0.0f;
	m_ShadowMapViewport.MaxDepth = 1.0f;

	// Cascades for High/CSM (shadowType>=2). Do NOT gate only on leftover size —
	// Create often runs before RefreshShadowLevel bumps Low 1024 → High 2048, which
	// left shadowType=2 with NULL cascade SRVs → terrain SetShadowOpacity(0) → no shadows.
	bool bNeedCascades = (Frustum::Instance().shadowType >= 2);
	// 2048 matches the clean DX11 client. Tight orthos make this sharper than 4096 over 12k.
	if (bNeedCascades && m_wShadowMapSize < 2048)
		SetShadowTextureSize(2048);
	// Low cookie RTs at up to 2048 (char + tree cookie): bigger field AND sharper texels.
	const bool bNeedCookie = !bNeedCascades && (m_wShadowMapSize <= 2048);
	for (int i = 0; i < CSM_NUM_CASCADES; ++i)
		m_wCascadeMapSize[i] = 0;
	if (bNeedCascades)
	{
		// Near cascades stay sharp; Far/Big at 1024 cuts fill-rate without culling casters.
		const WORD* kLadderCap = kCsmLadderCap;
		const int nCascades = (m_iShadowCascadeCount > 0 && m_iShadowCascadeCount <= CSM_NUM_CASCADES)
			? m_iShadowCascadeCount : CSM_NUM_CASCADES;
		for (int i = 0; i < nCascades; ++i)
		{
			WORD sz = m_wShadowMapSize;
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
			if ((i == 0 || i == 1) && m_wShadowMapSize >= 2048)
				sz = kLadderCap[i]; // C0 characters / C1 Mid get their own size
#else
			if (i == 0 && m_wShadowMapSize >= 2048)
				sz = kLadderCap[0]; // characters field: 40 m at ~1 u/texel
#endif
			if (sz > kLadderCap[i])
				sz = kLadderCap[i];
			if (sz < 128)
				sz = 128;
			m_wCascadeMapSize[i] = sz;
			if (!CreateShadowMap(sz, &m_lpShadowMapTexture[i], &m_lpShadowMapSRV[i],
				&m_lpShadowMapRTV[i], &m_lpShadowMapDSV[i]))
			{
				TraceError("CMapOutdoor: Failed to create cascade %d shadow map (%ux%u)\n", i, sz, sz);
			}
		}
	}

	// Classic cookie RTs only for Low. High CSM never samples cookie color RTs.
	if (bNeedCookie)
	{
		ID3D11Texture2D* pShadowTexture = nullptr;
		D3D11_TEXTURE2D_DESC texDesc = {};
		texDesc.Width = m_wShadowMapSize;
		texDesc.Height = m_wShadowMapSize;
		texDesc.MipLevels = 1;
		texDesc.ArraySize = 1;
		texDesc.Format = DXGI_FORMAT_B5G6R5_UNORM;
		texDesc.SampleDesc.Count = 1;
		texDesc.Usage = D3D11_USAGE_DEFAULT;
		texDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		HRESULT hr = ms_pDevice->CreateTexture2D(&texDesc, nullptr, &pShadowTexture);
		if (FAILED(hr))
		{
			texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			hr = ms_pDevice->CreateTexture2D(&texDesc, nullptr, &pShadowTexture);
			if (FAILED(hr))
			{
				TraceError("CMapOutdoor Unable to create Character Shadow render target texture\n");
				return;
			}
		}

		if (FAILED(ms_pDevice->CreateShaderResourceView(pShadowTexture, nullptr, &m_lpCharacterShadowMapTexture)))
		{
			pShadowTexture->Release();
			return;
		}
		if (FAILED(ms_pDevice->CreateRenderTargetView(pShadowTexture, nullptr, &m_lpCharacterShadowMapRenderTargetSurface)))
		{
			SAFE_RELEASE(m_lpCharacterShadowMapTexture);
			pShadowTexture->Release();
			return;
		}
		pShadowTexture->Release();

		ID3D11Texture2D* pDepthTexture = nullptr;
		D3D11_TEXTURE2D_DESC depthDesc = {};
		depthDesc.Width = m_wShadowMapSize;
		depthDesc.Height = m_wShadowMapSize;
		depthDesc.MipLevels = 1;
		depthDesc.ArraySize = 1;
		depthDesc.Format = DXGI_FORMAT_D16_UNORM;
		depthDesc.SampleDesc.Count = 1;
		depthDesc.Usage = D3D11_USAGE_DEFAULT;
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

		if (FAILED(ms_pDevice->CreateTexture2D(&depthDesc, nullptr, &pDepthTexture)))
			return;
		if (FAILED(ms_pDevice->CreateDepthStencilView(pDepthTexture, nullptr, &m_lpCharacterShadowMapDepthSurface)))
		{
			pDepthTexture->Release();
			return;
		}
		pDepthTexture->Release();

		// Tree cookie RT only when Low actually casts tree/prop cookies (treeShadow>=2).
		// Low preset uses treeShadow=1 (chars only) — allocating this wasted ~4MB and
		// BindDx11CascadeShadows used to sample an uncleared RT.
		if (Frustum::Instance().treeShadow >= 2)
		{
			ID3D11Texture2D* pTreeTex = nullptr;
			D3D11_TEXTURE2D_DESC treeDesc = texDesc;
			treeDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			if (SUCCEEDED(ms_pDevice->CreateTexture2D(&treeDesc, nullptr, &pTreeTex)))
			{
				if (FAILED(ms_pDevice->CreateShaderResourceView(pTreeTex, nullptr, &m_lpTreeCookieSRV)) ||
					FAILED(ms_pDevice->CreateRenderTargetView(pTreeTex, nullptr, &m_lpTreeCookieRTV)))
				{
					SAFE_RELEASE(m_lpTreeCookieSRV);
					SAFE_RELEASE(m_lpTreeCookieRTV);
				}
				pTreeTex->Release();
			}
		}
		MatrixIdentity(&m_matTreeShadowForTerrain);
	}

	Tracenf("CMapOutdoor: CSM maps C0=%u C1=%u C2=%u C3=%u cookie=%d",
		m_wCascadeMapSize[0], m_wCascadeMapSize[1], m_wCascadeMapSize[2], m_wCascadeMapSize[3],
		bNeedCookie ? 1 : 0);
}

void CMapOutdoor::ReleaseCharacterShadowTexture()
{
	SAFE_RELEASE(m_lpCharacterShadowMapRenderTargetSurface);
	SAFE_RELEASE(m_lpCharacterShadowMapDepthSurface);
	SAFE_RELEASE(m_lpCharacterShadowMapTexture);
	SAFE_RELEASE(m_lpTreeCookieRTV);
	SAFE_RELEASE(m_lpTreeCookieSRV);

	for (int i = 0; i < CSM_NUM_CASCADES; ++i)
	{
		SAFE_RELEASE(m_lpShadowMapRTV[i]);
		SAFE_RELEASE(m_lpShadowMapDSV[i]);
		SAFE_RELEASE(m_lpShadowMapSRV[i]);
		SAFE_RELEASE(m_lpShadowMapTexture[i]);
	}

	SAFE_RELEASE(m_pPuddleRTV);
	SAFE_RELEASE(m_pPuddleSRV);
	SAFE_RELEASE(m_pPuddleColorTex);
	SAFE_RELEASE(m_pPuddleDSV);
	SAFE_RELEASE(m_pPuddleDepthTex);
	SAFE_RELEASE(m_lpBackupPuddleRTV);
	SAFE_RELEASE(m_lpBackupPuddleDSV);
	// Do NOT release water reflection RTs here — shadow recreate used to destroy
	// them every High toggle / cascade resize → full water RT realloc + hitch.
	// Water RTs live with map / device reset only.
}

DWORD dwLightEnable = FALSE;
DWORD dwSavedParticleColor = 0xFFFFFFFF;
bool CMapOutdoor::BeginRenderCharacterShadowToTexture(int cascadeIndex)
{
	if (!ms_pContext)
	{
		m_bShadowRenderActive = false;
		return false;
	}

	if (cascadeIndex < 0 || cascadeIndex >= CSM_NUM_CASCADES)
	{
		m_bShadowRenderActive = false;
		return false;
	}

	CCamera* pCurrentCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCurrentCamera)
	{
		m_bShadowRenderActive = false;
		return false;
	}

	if (recreate)
	{
		CreateCharacterShadowTexture();
		recreate = false;
	}
	else if (Frustum::Instance().shadowType >= 2)
	{
		// Migrate only when layout is wrong (must be false after a good Create — no per-frame loop).
		// MUST match kLadderCap in CreateCharacterShadowTexture.
		const WORD* kLadderCap = kCsmLadderCap;
		bool bNeedMigrate = false;
		if (m_lpCharacterShadowMapTexture != nullptr)
			bNeedMigrate = true; // leftover Low cookie while CSM is on
		else if (!m_lpShadowMapTexture[0])
			bNeedMigrate = true;
		else
		{
			const int nCascades = GetShadowCascadeCount();
			for (int i = 0; i < CSM_NUM_CASCADES; ++i)
			{
				const bool bWant = (i < nCascades);
				const bool bHave = (m_lpShadowMapTexture[i] != nullptr);
				if (bWant != bHave)
				{
					bNeedMigrate = true;
					break;
				}
				if (!bHave)
					continue;
				WORD expect = m_wShadowMapSize;
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
				if ((i == 0 || i == 1) && m_wShadowMapSize >= 2048)
					expect = kLadderCap[i];
#else
				if (i == 0 && m_wShadowMapSize >= 2048)
					expect = kLadderCap[0];
#endif
				if (expect > kLadderCap[i])
					expect = kLadderCap[i];
				if (expect < 128)
					expect = 128;
				// Prefer size recorded at Create when valid.
				if (m_wCascadeMapSize[i] >= 128)
					expect = m_wCascadeMapSize[i];
				D3D11_TEXTURE2D_DESC d = {};
				m_lpShadowMapTexture[i]->GetDesc(&d);
				if (d.Width != expect)
				{
					bNeedMigrate = true;
					break;
				}
			}
		}
		if (bNeedMigrate)
			CreateCharacterShadowTexture();
	}

	ID3D11RenderTargetView* pRTV = m_lpShadowMapRTV[cascadeIndex];
	ID3D11DepthStencilView* pDSV = m_lpShadowMapDSV[cascadeIndex];

	if (!pDSV)
	{
		m_bShadowRenderActive = false;
		return false;
	}

	// Fallback camera center uses graphic Y (-m_v3Player.y). Prefer character feet.
	Vector3 v3TargetEarly(m_v3Player.x, -m_v3Player.y, m_v3Player.z);
	{
		Vector3 vChar;
		if (GetShadowAnchorGfx(vChar))
			v3TargetEarly = vChar;
	}

	// Sun + shadow frame index BEFORE amortize early-outs (C0 often skipped).
	{
		static DWORD s_dwSunStepMs = 0;
		const DWORD dwSunNow = ELTimer_GetMSec();
		if (dwSunNow != s_dwSunStepMs)
		{
			s_dwSunStepMs = dwSunNow;
			static bool s_bFlushStaleFarTreeCascades = true;
			if (s_bFlushStaleFarTreeCascades)
			{
				m_bShadowCascadeValid[2] = false;
				m_bShadowCascadeValid[3] = false;
				s_bShadowLightMatSaved[2] = false;
				s_bShadowLightMatSaved[3] = false;
				s_bFlushStaleFarTreeCascades = false;
			}
			++m_dwShadowFrameIndex;
			m_bShadowSunStepped = false;
			Vector3 vTarget = m_v3ShadowSunDir;
			if (mc_pEnvironmentData)
			{
				Vector3 vLightDir = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction;
				if (vLightDir.z > 0.0f)
					vLightDir = Vector3(-vLightDir.x, -vLightDir.y, -vLightDir.z);
				float len = sqrtf(vLightDir.x * vLightDir.x + vLightDir.y * vLightDir.y + vLightDir.z * vLightDir.z);
				if (len > 0.001f)
				{
					vLightDir.x /= len; vLightDir.y /= len; vLightDir.z /= len;
					float fAzimuthX = -vLightDir.x;
					float fAzimuthY = -vLightDir.y;
					float fHorizSrc = sqrtf(fAzimuthX * fAzimuthX + fAzimuthY * fAzimuthY);
					if (fHorizSrc < 0.22f)
					{
						fAzimuthX = m_v3ShadowSunDir.x;
						fAzimuthY = m_v3ShadowSunDir.y;
						fHorizSrc = sqrtf(fAzimuthX * fAzimuthX + fAzimuthY * fAzimuthY);
						if (fHorizSrc < 0.05f)
						{
							fAzimuthX = -0.55f;
							fAzimuthY = -0.55f;
							fHorizSrc = sqrtf(fAzimuthX * fAzimuthX + fAzimuthY * fAzimuthY);
						}
					}
					const float fAzimuth = atan2f(fAzimuthY, fAzimuthX);
					float fElevZ = -vLightDir.z;
					if (fElevZ < 0.22f) fElevZ = 0.22f;
					if (fElevZ > 0.88f) fElevZ = 0.88f;
					const float fHoriz = sqrtf(max(0.0f, 1.0f - fElevZ * fElevZ));
					vTarget.x = cosf(fAzimuth) * fHoriz;
					vTarget.y = sinf(fAzimuth) * fHoriz;
					vTarget.z = fElevZ;
				}
			}
			float fDt = CTimer::Instance().GetElapsedSecond();
			if (fDt < 0.001f) fDt = 0.001f;
			if (fDt > 0.050f) fDt = 0.050f;
			if (!m_bShadowSunLatched)
			{
				m_v3ShadowSunDir = vTarget;
				m_bShadowSunLatched = true;
				m_bShadowSunStepped = true;
				s_fShadowSunStepAccum = 0.0f;
			}
			else
			{
				Vector3 vCur = m_v3ShadowSunDir;
				float fCurLen = sqrtf(vCur.x * vCur.x + vCur.y * vCur.y + vCur.z * vCur.z);
				if (fCurLen > 0.0001f)
				{
					vCur.x /= fCurLen; vCur.y /= fCurLen; vCur.z /= fCurLen;
				}
				Vector3 vDelta(vTarget.x - vCur.x, vTarget.y - vCur.y, vTarget.z - vCur.z);
				float fDelta = sqrtf(vDelta.x * vDelta.x + vDelta.y * vDelta.y + vDelta.z * vDelta.z);
				if (m_fShadowSunBlendBoost > 0.0f)
					m_fShadowSunBlendBoost = max(0.0f, m_fShadowSunBlendBoost - fDt);
				if (m_fShadowSunBlendBoost <= 0.0f)
					m_bShadowSunStepped = false;
				else if (fDelta <= 0.012f)
				{
					m_v3ShadowSunDir = vCur;
					m_bShadowSunStepped = false;
				}
				else
				{
					float fT = 3.2f * fDt;
					if (fT < 0.0f) fT = 0.0f;
					if (fT > 1.0f) fT = 1.0f;
					vCur.x += (vTarget.x - vCur.x) * fT;
					vCur.y += (vTarget.y - vCur.y) * fT;
					vCur.z += (vTarget.z - vCur.z) * fT;
					float fN = sqrtf(vCur.x * vCur.x + vCur.y * vCur.y + vCur.z * vCur.z);
					if (fN > 0.0001f)
					{
						vCur.x /= fN; vCur.y /= fN; vCur.z /= fN;
					}
					m_v3ShadowSunDir = vCur;
					m_bShadowSunStepped = true;
				}
			}
			if (m_bShadowSunStepped)
			{
				m_bTreeCookieValid = false;
				m_bCharCookieValid = false;
			}
			Vector3 vInto(-m_v3ShadowSunDir.x, -m_v3ShadowSunDir.y, -m_v3ShadowSunDir.z);
			Vec3Normalize(&vInto, &vInto);
			Frustum::Instance().rotatedLightDirection = vInto;
			Frustum::Instance().treeLightDirection = vInto;
			m_current_v3SunPosition = vInto;
		}
	}

	// Live tree wind: Mid owns the swaying canopy — it re-bakes at >= ~55 Hz.
	const bool bTreeWindLive =
		(Frustum::Instance().treeShadow >= 3) &&
		(CAthTreeForestDX11::Instance().GetWindStrength() >= 0.01f);

	// Streamed areas (load/unload) change the static caster set: re-bake C1..C3.
	if (cascadeIndex == 0 && Frustum::Instance().shadowType >= 2)
	{
		static DWORD_PTR s_areaSig = 0;
		DWORD_PTR sig = 0;
		for (int ai = 0; ai < AROUND_AREA_NUM; ++ai)
			sig = sig * 1099511u + (DWORD_PTR)m_pArea[ai] + (DWORD_PTR)ai;
		if (sig != s_areaSig)
		{
			s_areaSig = sig;
			for (int ci = 1; ci < CSM_NUM_CASCADES; ++ci)
				m_bShadowCascadeValid[ci] = false;
		}
	}

	// C1..C3: world-anchored. Skip the whole pass unless the player left the
	// re-center ring, the sun stepped, wind is due (C1) or the safety timer ran out.
	s_abCsmKeepCenter[cascadeIndex] = false;
	if (cascadeIndex >= 1 && Frustum::Instance().shadowType >= 2
		&& m_bShadowCascadeValid[cascadeIndex] && !m_bShadowSunStepped)
	{
		const Vector3& v3Anchor = s_vShadowAmortizePlayer[cascadeIndex];
		const float fdx = v3TargetEarly.x - v3Anchor.x;
		const float fdy = v3TargetEarly.y - v3Anchor.y;
		const float fdz = v3TargetEarly.z - v3Anchor.z;
		const float fRe = kCsmOrtho[cascadeIndex] * kCsmRecenter[cascadeIndex];
		const bool bRecenter = (fdx * fdx + fdy * fdy) > (fRe * fRe)
			|| (cascadeIndex == 1 && fabsf(fdz) > 28.0f); // bridge decks: Mid rim
		const bool bSafety = (m_dwShadowFrameIndex - s_adwCsmLastBake[cascadeIndex]) >= kCsmSafetyFrames[cascadeIndex];
		bool bWindDue = false;
		if (cascadeIndex == 1 && bTreeWindLive)
		{
			// Canopy sway shadow at >= ~40 Hz whatever the FPS (90 fps → every
			// 2nd frame, 150 → 3rd). Was >= 55 Hz → every frame below 100 fps,
			// i.e. a full Mid re-bake (~1.2 ms GPU) on every High frame.
			const float fFrameDt = CTimer::Instance().GetElapsedSecond();
			DWORD dwWindStride = 1;
			if (fFrameDt > 0.0005f)
			{
				// v128: >= 60 Hz (was 40): tree shadows sway smoothly at high FPS.
				dwWindStride = (DWORD)(1.0f / (fFrameDt * 60.0f));
				if (dwWindStride < 1) dwWindStride = 1;
				if (dwWindStride > 5) dwWindStride = 5;
			}
			bWindDue = (m_dwShadowFrameIndex % dwWindStride) == 0;
		}
		if (!bRecenter && !bSafety && !bWindDue)
		{
			SHADERMANAGER.SetShadowCullPlanes(nullptr);
			m_bShadowRenderActive = false;
			return false;
		}
		// Wind / safety refresh: same light matrix → no texel swim, same coverage.
		s_abCsmKeepCenter[cascadeIndex] = !bRecenter;
	}
	s_adwCsmLastBake[cascadeIndex] = m_dwShadowFrameIndex;

	const float SHADOW_SUN_DIR_X = m_v3ShadowSunDir.x;
	const float SHADOW_SUN_DIR_Y = m_v3ShadowSunDir.y;
	const float SHADOW_SUN_DIR_Z = m_v3ShadowSunDir.z;

	// CSM center: MAIN CHARACTER graphic XYZ — not m_v3Player (that is camera from
	// UpdateMap). Looking down made camera XY circle the player → shadows walked.
	Vector3 vPlayerGfx(m_v3Player.x, -m_v3Player.y, m_v3Player.z);
	{
		Vector3 vChar;
		if (GetShadowAnchorGfx(vChar))
		{
			vPlayerGfx = vChar;
			// Re-assert for tree/Area cast radius this frame (orbit must not move it).
			Frustum::Instance().characterPosition = Vector3(vChar.x, vChar.y, vChar.z);
		}
	}

	// Always rebuild cascades when Begin runs. Freezing the depth map while idle
	// made shadows "replay" every Mid refresh and drop building/wood contact on orbit.
	// Center is CHARACTER ONLY — never GetTarget()/camera. Orbit must not move the SM.
	Vector3 v3Target = vPlayerGfx;
	(void)pCurrentCamera;
	float mapSize = m_fCascadeSize[cascadeIndex];
	const int iFarCascade = GetShadowCascadeCount() - 1;
	float mapSizeFar = m_fCascadeSize[(iFarCascade >= 0 && iFarCascade < CSM_NUM_CASCADES)
		? iFarCascade : (CSM_NUM_CASCADES - 1)];
	{
		const float fRange = Frustum::Instance().increaseShadowRangeFrustum;
		if (fRange > 0.05f)
		{
			if (Frustum::Instance().shadowType < 2)
			{
				mapSize = SHADOW_PROJECTION_SIZE;
				mapSizeFar = SHADOW_PROJECTION_SIZE;
			}
			else
			{
				if (cascadeIndex == 0)
					mapSize *= min(max(fRange * 0.40f, 1.0f), 1.18f);
				else if (cascadeIndex == 1)
					mapSize *= min(max(fRange * 0.50f, 1.0f), 1.40f);
				else if (cascadeIndex == 2)
					mapSize *= min(max(fRange * 0.60f, 1.0f), 1.55f);
				else if (cascadeIndex >= 3)
					mapSize *= min(max(fRange * 0.70f, 1.0f), 1.85f);
				mapSizeFar *= min(max(fRange * 0.70f, 1.0f), 1.85f);
			}
		}
	}
	if (Frustum::Instance().shadowType < 2)
	{
		mapSize = SHADOW_PROJECTION_SIZE;
		mapSizeFar = SHADOW_PROJECTION_SIZE;
	}

	// Elevated bridge decks: sun tilt adds Z*|sunXY| into light UV. Terrain/water
	// sample Mid (C0 is skipped) — without Mid pad the deck goes fully lit while the
	// flat path at the same XY stays shadowed → hard seam at the bridge entrance.
	if (Frustum::Instance().shadowType >= 2)
	{
		// C0 must cover tall sash arches + horse legs. 1.35 left the upper ribbon
		// outside the ortho → half the sash ground shadow missing/fleas at the rim.
		mapSize = kCsmOrtho[cascadeIndex];
		mapSizeFar = kCsmOrtho[CSM_NUM_CASCADES - 1];
	}

	Vector3 vZ(SHADOW_SUN_DIR_X, SHADOW_SUN_DIR_Y, SHADOW_SUN_DIR_Z);
	{
		float fZLen = sqrtf(vZ.x * vZ.x + vZ.y * vZ.y + vZ.z * vZ.z);
		if (fZLen > 0.0001f)
		{
			vZ.x /= fZLen; vZ.y /= fZLen; vZ.z /= fZLen;
		}
	}
	if (Frustum::Instance().shadowType >= 2 && cascadeIndex == 1)
	{
		const float fSunHoriz = sqrtf(vZ.x * vZ.x + vZ.y * vZ.y);
		// Cover ~280u decks under typical sun tilt (both sides of the ortho).
		mapSize += 280.0f * fSunHoriz * 2.0f;
	}
	Vector3 vX(-vZ.y, vZ.x, 0.0f);
	{
		float fLen = sqrtf(vX.x * vX.x + vX.y * vX.y);
		if (fLen > 0.001f)
		{
			vX.x /= fLen;
			vX.y /= fLen;
		}
		else
		{
			vX.x = 1.0f; vX.y = 0.0f; vX.z = 0.0f;
		}
		// Keep light-basis hemisphere — crossing the singularity flipped U and made
		// building/bridge/pier shadows jump to the opposite side of the screen.
		static Vector3 s_vShadowBasisX(-1.0f, 0.0f, 0.0f);
		if (cascadeIndex == 0)
		{
			if ((vX.x * s_vShadowBasisX.x + vX.y * s_vShadowBasisX.y) < 0.0f)
			{
				vX.x = -vX.x;
				vX.y = -vX.y;
			}
			s_vShadowBasisX = vX;
		}
		else if ((vX.x * s_vShadowBasisX.x + vX.y * s_vShadowBasisX.y) < 0.0f)
		{
			vX.x = -vX.x;
			vX.y = -vX.y;
		}
	}
	Vector3 vY(
		vZ.y * vX.z - vZ.z * vX.y,
		vZ.z * vX.x - vZ.x * vX.z,
		vZ.x * vX.y - vZ.y * vX.x);
	{
		float fYLen = sqrtf(vY.x * vY.x + vY.y * vY.y + vY.z * vY.z);
		if (fYLen > 0.0001f)
		{
			vY.x /= fYLen; vY.y /= fYLen; vY.z /= fYLen;
		}
	}

	// NEVER shift cascade center toward the sun eye. Even 8–10% of Mid (~300u) pushed
	// anti-sun bridge/house/trunk tips out of the ortho → receive went fully lit while
	// casters still existed. Center stays on CHARACTER feet only.

	// v125: C0 got a wider ortho with the same texel size; keep its light-space
	// DEPTH range as before (6000u), so the normalized depth bias in the
	// receive shaders (0.00070) still means the same world distance (no
	// detached-feet shadows from a stretched depth range).
	float fDepthSize = mapSize;
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
	if (cascadeIndex == 0 && Frustum::Instance().shadowType >= 2 && fDepthSize > 6000.0f)
		fDepthSize = 6000.0f;
#endif
	const float fLightDist = max(SHADOW_LIGHT_OFFSET * 5.0f, fDepthSize * 1.35f);
	const float fShadowNear = 5.0f;
	const float fShadowFar = fLightDist + fDepthSize * 2.80f + 12000.0f;

	// Orbit-stable: while feet + sun are unchanged, reuse the exact light LookAt/ortho.
	// Rebuilding every frame from floats + texel snap still crawled UV with camera noise
	// in m_v3Player fallbacks and made plaza shadows blink off.
	bool bReuseLightMat = false;
	if (cascadeIndex >= 1 && s_abCsmKeepCenter[cascadeIndex] && s_bShadowLightMatSaved[cascadeIndex])
		bReuseLightMat = true;
	else if (cascadeIndex == 0 && s_bShadowLightMatSaved[cascadeIndex] && m_bShadowCascadeValid[cascadeIndex] && !m_bShadowSunStepped)
	{
		const Vector3& vPrev = s_vShadowCenterPlayerAnchor[cascadeIndex];
		const float fdx = vPlayerGfx.x - vPrev.x;
		const float fdy = vPlayerGfx.y - vPrev.y;
		const float fdz = vPlayerGfx.z - vPrev.z;
		if ((fdx * fdx + fdy * fdy + fdz * fdz) < 4.0f)
			bReuseLightMat = true;
	}

	Matrix matLightProj;
	if (bReuseLightMat)
	{
		m_matLightView = s_matShadowLightViewSaved[cascadeIndex];
		matLightProj = s_matShadowLightProjSaved[cascadeIndex];
		v3Target = m_v3ShadowCascadeCenter[cascadeIndex];
	}
	else
	{
		// Classic CSM texel snap — only when the light volume actually moves.
		if (m_wShadowMapSize > 0)
		{
			const WORD cascadeTexels = (m_wCascadeMapSize[cascadeIndex] > 0)
				? m_wCascadeMapSize[cascadeIndex] : m_wShadowMapSize;
			const float fTexel = mapSize / (float)cascadeTexels;

			float fU = v3Target.x * vX.x + v3Target.y * vX.y + v3Target.z * vX.z;
			float fV = v3Target.x * vY.x + v3Target.y * vY.y + v3Target.z * vY.z;
			float fW = v3Target.x * vZ.x + v3Target.y * vZ.y + v3Target.z * vZ.z;

			// Snap only the shadow-map plane. Snapping fW (light depth) made a one-texel
			// step drop every receiver — water/bamboo shadows vanished on a small move.
			fU = floorf(fU / fTexel + 1e-4f) * fTexel;
			fV = floorf(fV / fTexel + 1e-4f) * fTexel;

			v3Target.x = vX.x * fU + vY.x * fV + vZ.x * fW;
			v3Target.y = vX.y * fU + vY.y * fV + vZ.y * fW;
			v3Target.z = vX.z * fU + vY.z * fV + vZ.z * fW;
		}

		// Light eye = CHARACTER + direction-toward-sun (m_v3ShadowSunDir). Never -sun
		// (into ground) and never camera eye / GetTarget.
		Vector3 v3LightEye;
		v3LightEye.x = v3Target.x + vZ.x * fLightDist;
		v3LightEye.y = v3Target.y + vZ.y * fLightDist;
		v3LightEye.z = v3Target.z + vZ.z * fLightDist;

		MatrixLookAtRH(&m_matLightView, &v3LightEye, &v3Target, &vY);
		MatrixOrthoRH(&matLightProj, mapSize, mapSize, fShadowNear, fShadowFar);
		MatrixMultiply(&m_matShadowCascade[cascadeIndex], &m_matLightView, &matLightProj);

		m_v3ShadowCascadeCenter[cascadeIndex] = v3Target;
		s_matShadowLightViewSaved[cascadeIndex] = m_matLightView;
		s_matShadowLightProjSaved[cascadeIndex] = matLightProj;
		s_bShadowLightMatSaved[cascadeIndex] = true;
	}

	{
		m_bShadowCascadeValid[cascadeIndex] = true;
		// C1..C3 anchor = player position at the last re-center only.
		if (!bReuseLightMat)
		{
			s_vShadowCenterPlayerAnchor[cascadeIndex] = vPlayerGfx;
			if (cascadeIndex > 0)
				s_vShadowAmortizePlayer[cascadeIndex] = vPlayerGfx;
		}
		if (cascadeIndex == 1)
			s_bMidCharlessReady = true;
	}

	{
		// Light-space side planes of this cascade, same as the clean DX11 client.
		// A world-XY radius kept casters whose shadow never lands in the map.
		const Matrix& M = m_matShadowCascade[cascadeIndex];
		// +1.50 NDC slack: casters just outside ortho still write contact.
		float afPlane[4][4] =
		{
			{  M._11,  M._21,  M._31,  M._41 + 1.50f },
			{ -M._11, -M._21, -M._31, -M._41 + 1.50f },
			{  M._12,  M._22,  M._32,  M._42 + 1.50f },
			{ -M._12, -M._22, -M._32, -M._42 + 1.50f },
		};
		for (int i = 0; i < 4; ++i)
		{
			float fLen = sqrtf(
				afPlane[i][0] * afPlane[i][0] +
				afPlane[i][1] * afPlane[i][1] +
				afPlane[i][2] * afPlane[i][2]);
			if (fLen > 0.000001f)
			{
				afPlane[i][0] /= fLen;
				afPlane[i][1] /= fLen;
				afPlane[i][2] /= fLen;
				afPlane[i][3] /= fLen;
			}
		}
		SHADERMANAGER.SetShadowCullPlanes(&afPlane[0][0]);
	}

	SHADERMANAGER.PushState();

	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &m_matLightView);
	SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &matLightProj);
	SHADERMANAGER.SetLightingEnabled(false);
	SHADERMANAGER.SetParticleColor(0xFF808080);
	SHADERMANAGER.SetCharacterShadowPass(true);

	BeginShaderShadowRender();

	SHADERMANAGER.SetShadowTextures(nullptr, nullptr);
	SHADERMANAGER.SetShadowMidFarTextures(nullptr, nullptr);
	SHADERMANAGER.UnbindPixelShaderResources();
	SHADERMANAGER.CommitChanges();

	bool bSuccess = true;

	ms_pContext->OMGetRenderTargets(1, &m_lpBackupRenderTargetSurface, &m_lpBackupDepthSurface);

	if (!m_lpBackupRenderTargetSurface)
	{
		TraceError("CMapOutdoor::BeginRenderCharacterShadowToTexture : Unable to Save Window Render Target\n");
		bSuccess = false;
	}

	ms_pContext->OMSetRenderTargets(0, nullptr, pDSV);
	ms_pContext->ClearDepthStencilView(pDSV, D3D11_CLEAR_DEPTH, 1.0f, 0);

	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);

	// Slope only — constant DepthBias on D32_FLOAT pushed hoof contact off the
	// feet (looked detached). CULL_NONE in BeginShadow covers two-sided tips.
	const float fSlopeScaledBias = (cascadeIndex == 0) ? 0.08f : 0.10f;
	DWORD dwSlopeScaledBias;
	memcpy(&dwSlopeScaledBias, &fSlopeScaledBias, sizeof(DWORD));
	SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, dwSlopeScaledBias);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHBIAS, 0);

	UINT numViewports = 1;
	ms_pContext->RSGetViewports(&numViewports, &m_BackupViewport);
	{
		const WORD vpSize = (m_wCascadeMapSize[cascadeIndex] > 2)
			? m_wCascadeMapSize[cascadeIndex] : m_wShadowMapSize;
		D3D11_VIEWPORT vp = m_ShadowMapViewport;
		vp.TopLeftX = 1.0f;
		vp.TopLeftY = 1.0f;
		vp.Width = static_cast<float>(vpSize > 2 ? (vpSize - 2) : vpSize);
		vp.Height = vp.Width;
		ms_pContext->RSSetViewports(1, &vp);
	}

	m_bShadowRenderActive = true;
	return bSuccess;
}

void CMapOutdoor::EndRenderCharacterShadowToTexture()
{
	if (!m_bShadowRenderActive)
		return;

	if (!ms_pContext)
	{
		m_bShadowRenderActive = false;
		return;
	}

	m_bShadowRenderActive = false;

	SHADERMANAGER.SetShadowCullPlanes(nullptr);

	EndShaderShadowRender();

	// Unbind shadow DSV before any later SRV bind of the same cascade textures
	SHADERMANAGER.UnbindPixelShaderResources();

	D3D11_VIEWPORT vpRestore = CGraphicBase::GetViewport();
	if (vpRestore.Width > 0.0f && vpRestore.Height > 0.0f)
		ms_pContext->RSSetViewports(1, &vpRestore);
	else
		ms_pContext->RSSetViewports(1, &m_BackupViewport);
	{
		ID3D11RenderTargetView* pRTV = m_lpBackupRenderTargetSurface
			? m_lpBackupRenderTargetSurface : GetRenderTargetView();
		ID3D11DepthStencilView* pDSV = m_lpBackupDepthSurface
			? m_lpBackupDepthSurface : GetDepthStencilView();
		ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);
	}

	SAFE_RELEASE(m_lpBackupRenderTargetSurface);
	SAFE_RELEASE(m_lpBackupDepthSurface);

	SHADERMANAGER.SetCharacterShadowPass(false);
	SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
	SHADERMANAGER.PopState();
	// AFTER PopState + Commit: drop slope bias on GPU (a1 "clădiri după mine").
	{
		const float fZero = 0.0f;
		DWORD dwZero = 0;
		memcpy(&dwZero, &fZero, sizeof(DWORD));
		SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, dwZero);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHBIAS, 0);
		SHADERMANAGER.CommitRenderState();
	}
	UpdateViewMatrix();
	UpdateProjMatrix();
}

bool CMapOutdoor::BeginRenderCharacterCookieToTexture()
{
	if (!ms_pContext)
	{
		m_bShadowRenderActive = false;
		return false;
	}

	if (!CCameraManager::Instance().GetCurrentCamera())
	{
		m_bShadowRenderActive = false;
		return false;
	}

	// Low has no CSM cascade-0 sun step — still latch azimuth so building/pier
	// diffuse matches cookie and does not flicker with camera.
	if (Frustum::Instance().shadowType < 2 && mc_pEnvironmentData)
	{
		Vector3 vLightDir = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND].Direction;
		if (vLightDir.z > 0.0f)
			vLightDir = Vector3(-vLightDir.x, -vLightDir.y, -vLightDir.z);
		float len = sqrtf(vLightDir.x * vLightDir.x + vLightDir.y * vLightDir.y + vLightDir.z * vLightDir.z);
		if (len > 0.001f)
		{
			vLightDir.x /= len; vLightDir.y /= len; vLightDir.z /= len;
			float fAzimuthX = -vLightDir.x;
			float fAzimuthY = -vLightDir.y;
			float fHorizSrc = sqrtf(fAzimuthX * fAzimuthX + fAzimuthY * fAzimuthY);
			if (fHorizSrc < 0.22f)
			{
				fAzimuthX = m_v3ShadowSunDir.x;
				fAzimuthY = m_v3ShadowSunDir.y;
				fHorizSrc = sqrtf(fAzimuthX * fAzimuthX + fAzimuthY * fAzimuthY);
				if (fHorizSrc < 0.05f)
				{
					fAzimuthX = -0.55f;
					fAzimuthY = -0.55f;
				}
			}
			const float fAzimuth = atan2f(fAzimuthY, fAzimuthX);
			float fElevZ = -vLightDir.z;
			if (fElevZ < 0.22f) fElevZ = 0.22f;
			if (fElevZ > 0.88f) fElevZ = 0.88f;
			const float fHoriz = sqrtf(max(0.0f, 1.0f - fElevZ * fElevZ));
			Vector3 vTarget(cosf(fAzimuth) * fHoriz, sinf(fAzimuth) * fHoriz, fElevZ);
			m_bShadowSunStepped = false;
			if (!m_bShadowSunLatched)
			{
				m_v3ShadowSunDir = vTarget;
				m_bShadowSunLatched = true;
				m_bShadowSunStepped = true;
			}
			else
			{
				Vector3 vCur = m_v3ShadowSunDir;
				float fCurLen = sqrtf(vCur.x * vCur.x + vCur.y * vCur.y + vCur.z * vCur.z);
				if (fCurLen > 0.0001f)
				{
					vCur.x /= fCurLen; vCur.y /= fCurLen; vCur.z /= fCurLen;
				}
				Vector3 vDelta(vTarget.x - vCur.x, vTarget.y - vCur.y, vTarget.z - vCur.z);
				float fDelta = sqrtf(vDelta.x * vDelta.x + vDelta.y * vDelta.y + vDelta.z * vDelta.z);
				float fDt = CTimer::Instance().GetElapsedSecond();
				if (fDt < 0.001f) fDt = 0.001f;
				if (fDt > 0.050f) fDt = 0.050f;
				const float fMaxStep = 0.006f * (fDt / 0.016f);
				if (fDelta <= 0.004f)
					m_v3ShadowSunDir = vCur;
				else
				{
					const float fT = (fDelta > fMaxStep) ? (fMaxStep / fDelta) : 1.0f;
					vCur.x += vDelta.x * fT;
					vCur.y += vDelta.y * fT;
					vCur.z += vDelta.z * fT;
					float fN = sqrtf(vCur.x * vCur.x + vCur.y * vCur.y + vCur.z * vCur.z);
					if (fN > 0.0001f)
					{
						vCur.x /= fN; vCur.y /= fN; vCur.z /= fN;
					}
					m_v3ShadowSunDir = vCur;
					m_bShadowSunStepped = true;
				}
			}
			if (m_bShadowSunStepped)
			{
				m_bTreeCookieValid = false;
				m_bCharCookieValid = false;
			}
			Vector3 vInto(-m_v3ShadowSunDir.x, -m_v3ShadowSunDir.y, -m_v3ShadowSunDir.z);
			Vec3Normalize(&vInto, &vInto);
			Frustum::Instance().rotatedLightDirection = vInto;
			Frustum::Instance().treeLightDirection = vInto;
			m_current_v3SunPosition = vInto;
		}
	}

	if (recreate)
	{
		CreateCharacterShadowTexture();
		recreate = false;
	}

	if (!m_lpCharacterShadowMapRenderTargetSurface || !m_lpCharacterShadowMapDepthSurface)
	{
		m_bShadowRenderActive = false;
		return false;
	}

	// Classic Metin2 character/NPC blob — 5600u so the ortho edge stays off-screen
	// (4200 made a hard rectangle of missing tree/ground shadows around the player).
	// 8000u (+-40 m) on 2048 = 3.9 u/texel: wider AND sharper than the old 5600u on 1024
	// (5.5 u/texel, blocky edges). Nearby NPCs/mobs/players cast into it too.
	const float fCookieSize = (m_wShadowMapSize >= 2048) ? 8000.0f : 5600.0f;
	const float mapSize = (m_wShadowMapSize > 0) ? (float)m_wShadowMapSize : 1024.0f;
	const float texelStep = fCookieSize / mapSize;

	// Cookie center = CHARACTER graphic XY (NOT camera from UpdateMap / GetTarget).
	Vector3 v3CookieTarget(m_v3Player.x, -m_v3Player.y, m_v3Player.z);
	{
		Vector3 vChar;
		if (GetShadowAnchorGfx(vChar))
			v3CookieTarget = vChar;
	}
	// Never pull cookie to GetTarget — looking down made camera/target pull shadows with you.
	m_v3CharCookieSnap = v3CookieTarget;
	m_bCharCookieValid = true;

	const float fHalf = fCookieSize * 0.5f;
	const Vector3 v3Target = v3CookieTarget;
	Vector3 v3Eye(
		v3Target.x - 1.732f * fHalf,
		v3Target.y - fHalf,
		v3Target.z + 2.0f * 1.732f * fHalf);
	const Vector3 vUp(0.0f, 0.0f, 1.0f);
	MatrixLookAtRH(&m_matLightView, &v3Eye, &v3Target, &vUp);

	if (texelStep > 0.0f)
	{
		m_matLightView._41 = floorf(m_matLightView._41 / texelStep) * texelStep;
		m_matLightView._42 = floorf(m_matLightView._42 / texelStep) * texelStep;
		m_matLightView._43 = floorf(m_matLightView._43 / texelStep) * texelStep;
	}

	Matrix matLightProj;
	MatrixOrthoRH(&matLightProj, fCookieSize, fCookieSize, 1.0f, 250000.0f);
	m_matLightProj = *reinterpret_cast<Matrix*>(&matLightProj);

	Matrix matScale;
	MatrixScaling(&matScale, 1.0f / fCookieSize, -1.0f / fCookieSize, 1.0f);
	matScale._41 = 0.5f;
	matScale._42 = 0.5f;
	m_matDynamicShadowScale = matScale;

	Matrix matCookieUV;
	MatrixMultiply(&matCookieUV, &m_matLightView, reinterpret_cast<const Matrix*>(&matScale));
	m_matCharShadowForTerrain = *reinterpret_cast<Matrix*>(&matCookieUV);
	m_bCharShadowMatrixReady = true;

	SHADERMANAGER.PushState();
	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &m_matLightView);
	SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &matLightProj);
	SHADERMANAGER.SetLightingEnabled(false);
	SHADERMANAGER.SetParticleColor(0xFF505050);
	SHADERMANAGER.SetCharacterShadowPass(true);
	SHADERMANAGER.SetClassicCookieShadow(true);
	SHADERMANAGER.SetShadowCullPlanes(nullptr);

	BeginShaderShadowRender();

	SHADERMANAGER.SetShadowTextures(nullptr, nullptr);
	SHADERMANAGER.SetShadowMidFarTextures(nullptr, nullptr);
	SHADERMANAGER.UnbindPixelShaderResources();
	SHADERMANAGER.CommitChanges();

	bool bSuccess = true;
	ms_pContext->OMGetRenderTargets(1, &m_lpBackupRenderTargetSurface, &m_lpBackupDepthSurface);
	if (!m_lpBackupRenderTargetSurface)
	{
		TraceError("CMapOutdoor::BeginRenderCharacterCookieToTexture : Unable to Save Window Render Target\n");
		bSuccess = false;
	}

	ms_pContext->OMSetRenderTargets(1, &m_lpCharacterShadowMapRenderTargetSurface, m_lpCharacterShadowMapDepthSurface);
	const float clearColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	ms_pContext->ClearRenderTargetView(m_lpCharacterShadowMapRenderTargetSurface, clearColor);
	ms_pContext->ClearDepthStencilView(m_lpCharacterShadowMapDepthSurface, D3D11_CLEAR_DEPTH, 1.0f, 0);

	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, 0);

	UINT numViewports = 1;
	ms_pContext->RSGetViewports(&numViewports, &m_BackupViewport);
	ms_pContext->RSSetViewports(1, &m_ShadowMapViewport);

	m_bShadowRenderActive = true;
	return bSuccess;
}

void CMapOutdoor::EndRenderCharacterCookieToTexture()
{
	if (!m_bShadowRenderActive)
		return;

	if (!ms_pContext)
	{
		m_bShadowRenderActive = false;
		return;
	}

	m_bShadowRenderActive = false;

	EndShaderShadowRender();
	SHADERMANAGER.UnbindPixelShaderResources();

	D3D11_VIEWPORT vpRestore = CGraphicBase::GetViewport();
	if (vpRestore.Width > 0.0f && vpRestore.Height > 0.0f)
		ms_pContext->RSSetViewports(1, &vpRestore);
	else
		ms_pContext->RSSetViewports(1, &m_BackupViewport);
	{
		ID3D11RenderTargetView* pRTV = m_lpBackupRenderTargetSurface
			? m_lpBackupRenderTargetSurface : GetRenderTargetView();
		ID3D11DepthStencilView* pDSV = m_lpBackupDepthSurface
			? m_lpBackupDepthSurface : GetDepthStencilView();
		ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);
	}

	SAFE_RELEASE(m_lpBackupRenderTargetSurface);
	SAFE_RELEASE(m_lpBackupDepthSurface);

	SHADERMANAGER.SetCharacterShadowPass(false);
	SHADERMANAGER.SetClassicCookieShadow(Frustum::Instance().shadowType < 2);
	SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
	SHADERMANAGER.PopState();
}

bool CMapOutdoor::BeginRenderTreeCookieToTexture()
{
	if (!ms_pContext || !m_lpTreeCookieRTV || !m_lpCharacterShadowMapDepthSurface)
	{
		m_bShadowRenderActive = false;
		return false;
	}

	float fCookieSize = 2550.0f;
	if (mc_pEnvironmentData)
		fCookieSize = mc_pEnvironmentData->GetFogFarDistance() * 2.0f;
	if (fCookieSize < 12000.0f)
		fCookieSize = 12000.0f;
	// Low classic: smaller tree cookie = less fill; High CSM does not use this path.
	// 2048 RT: 16000u at 7.8 u/texel is still sharper than the old 12000u on 1024 (11.7).
	const float fCookieCap = (Frustum::Instance().shadowType < 2)
		? ((m_wShadowMapSize >= 2048) ? 16000.0f : 12000.0f) : 28000.0f;
	if (fCookieSize > fCookieCap)
		fCookieSize = fCookieCap;

	const float mapSize = (m_wShadowMapSize > 0) ? (float)m_wShadowMapSize : 1024.0f;
	const float texelStep = fCookieSize / mapSize;

	// Trees are static in the world. Freeze the cookie until the player leaves the cell.
	// Smaller cell than before — empty bake + huge freeze left pier/props without shadows.
	// Low budget: re-bake only every ~15% of the cookie (≈18 m) of walking.
	// Coverage stays ≥ ±47 m around the player; steady state costs nothing.
	float cell = fCookieSize * 0.15f;
	if (cell < texelStep * 10.0f)
		cell = texelStep * 10.0f;

	Vector3 v3PlayerGfx(m_v3Player.x, -m_v3Player.y, m_v3Player.z);
	{
		Vector3 vChar;
		if (GetShadowAnchorGfx(vChar))
			v3PlayerGfx = vChar;
	}
	// No GetTarget pull — looking down made tree cookie (and shadows) walk with camera.
	Vector3 v3Snap(
		floorf(v3PlayerGfx.x / cell) * cell + cell * 0.5f,
		floorf(v3PlayerGfx.y / cell) * cell + cell * 0.5f,
		v3PlayerGfx.z);

	// Cell freeze is fine for static props. Live tree wind must refresh the cookie
	// or a frozen blob sits beside the swaying SpeedTree silhouette.
	// Low (cookie) keeps the tree bake static even with wind: a 30 Hz re-bake of
	// all props + trees is far over the 0.5 ms Low shadow budget.
	const bool bTreeWindLive = (Frustum::Instance().shadowType >= 2) &&
		(Frustum::Instance().treeShadow >= 3) &&
		(CAthTreeForestDX11::Instance().GetWindStrength() >= 0.01f);
	static DWORD s_dwLastTreeCookieWindMs = 0;
	const DWORD dwCookieNow = ELTimer_GetMSec();
	const bool bWindCookieDue = bTreeWindLive && (dwCookieNow - s_dwLastTreeCookieWindMs >= 33);
	if (m_bTreeCookieValid
		&& v3Snap.x == m_v3TreeCookieSnap.x
		&& v3Snap.y == m_v3TreeCookieSnap.y
		&& (!bTreeWindLive || !bWindCookieDue))
	{
		m_bShadowRenderActive = false;
		return false;
	}
	if (bWindCookieDue)
		s_dwLastTreeCookieWindMs = dwCookieNow;

	m_v3TreeCookieSnap = v3Snap;
	// Do NOT mark valid until End — a clear+early-out left a permanent white cookie
	// (no building/pier/leaf shadows until the player left the cell).
	m_bTreeCookieValid = false;

	const float fHalf = fCookieSize * 0.5f;
	const Vector3 v3Target = v3Snap;
	Vector3 v3Eye(
		v3Target.x - 1.732f * fHalf,
		v3Target.y - fHalf,
		v3Target.z + 2.0f * 1.732f * fHalf);
	const Vector3 vUp(0.0f, 0.0f, 1.0f);
	MatrixLookAtRH(&m_matLightView, &v3Eye, &v3Target, &vUp);

	if (texelStep > 0.0f)
	{
		m_matLightView._41 = floorf(m_matLightView._41 / texelStep) * texelStep;
		m_matLightView._42 = floorf(m_matLightView._42 / texelStep) * texelStep;
		m_matLightView._43 = floorf(m_matLightView._43 / texelStep) * texelStep;
	}

	Matrix matLightProj;
	MatrixOrthoRH(&matLightProj, fCookieSize, fCookieSize, 1.0f, 250000.0f);

	Matrix matScale;
	MatrixScaling(&matScale, 1.0f / fCookieSize, -1.0f / fCookieSize, 1.0f);
	matScale._41 = 0.5f;
	matScale._42 = 0.5f;

	Matrix matCookieUV;
	MatrixMultiply(&matCookieUV, &m_matLightView, reinterpret_cast<const Matrix*>(&matScale));
	m_matTreeShadowForTerrain = *reinterpret_cast<Matrix*>(&matCookieUV);

	SHADERMANAGER.PushState();
	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &m_matLightView);
	SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &matLightProj);
	SHADERMANAGER.SetLightingEnabled(false);
	SHADERMANAGER.SetParticleColor(0xFF404040);
	SHADERMANAGER.SetCharacterShadowPass(true);
	SHADERMANAGER.SetClassicCookieShadow(true);
	SHADERMANAGER.SetShadowCullPlanes(nullptr);

	BeginShaderShadowRender();
	SHADERMANAGER.SetShadowTextures(nullptr, nullptr);
	SHADERMANAGER.SetShadowMidFarTextures(nullptr, nullptr);
	SHADERMANAGER.UnbindPixelShaderResources();
	SHADERMANAGER.CommitChanges();

	bool bSuccess = true;
	ms_pContext->OMGetRenderTargets(1, &m_lpBackupRenderTargetSurface, &m_lpBackupDepthSurface);
	if (!m_lpBackupRenderTargetSurface)
		bSuccess = false;

	ms_pContext->OMSetRenderTargets(1, &m_lpTreeCookieRTV, m_lpCharacterShadowMapDepthSurface);
	const float clearColor[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
	ms_pContext->ClearRenderTargetView(m_lpTreeCookieRTV, clearColor);
	ms_pContext->ClearDepthStencilView(m_lpCharacterShadowMapDepthSurface, D3D11_CLEAR_DEPTH, 1.0f, 0);

	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
	SHADERMANAGER.SetPipelineState(PSTATE_SLOPESCALEDDEPTHBIAS, 0);

	UINT numViewports = 1;
	ms_pContext->RSGetViewports(&numViewports, &m_BackupViewport);
	ms_pContext->RSSetViewports(1, &m_ShadowMapViewport);

	m_bShadowRenderActive = true;
	return bSuccess;
}

void CMapOutdoor::EndRenderTreeCookieToTexture()
{
	if (!m_bShadowRenderActive)
		return;

	if (!ms_pContext)
	{
		m_bShadowRenderActive = false;
		return;
	}

	m_bShadowRenderActive = false;

	EndShaderShadowRender();
	SHADERMANAGER.UnbindPixelShaderResources();

	D3D11_VIEWPORT vpRestore = CGraphicBase::GetViewport();
	if (vpRestore.Width > 0.0f && vpRestore.Height > 0.0f)
		ms_pContext->RSSetViewports(1, &vpRestore);
	else
		ms_pContext->RSSetViewports(1, &m_BackupViewport);
	{
		ID3D11RenderTargetView* pRTV = m_lpBackupRenderTargetSurface
			? m_lpBackupRenderTargetSurface : GetRenderTargetView();
		ID3D11DepthStencilView* pDSV = m_lpBackupDepthSurface
			? m_lpBackupDepthSurface : GetDepthStencilView();
		ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);
	}

	SAFE_RELEASE(m_lpBackupRenderTargetSurface);
	SAFE_RELEASE(m_lpBackupDepthSurface);

	m_bTreeCookieValid = true;

	SHADERMANAGER.SetCharacterShadowPass(false);
	SHADERMANAGER.SetClassicCookieShadow(Frustum::Instance().shadowType < 2);
	SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
	SHADERMANAGER.PopState();
}

void CMapOutdoor::RenderObjectShadowsToTexture(int cascadeIndex)
{
	Frustum::Instance().shadowCastCascade = cascadeIndex;

	// Color pass consumes the shared prop-deform budget. Without a reset here,
	// mid-size casters (<200r) inherit budget=0 after a busy orbit and write
	// stale VTF → ground shadows blink off at certain camera angles.
	CArea::BeginPropRenderFrame();

	SHADERMANAGER.BeginShadow();
	// Keep classic cookie gray output if Low cookie pass is active.
	if (Frustum::Instance().shadowType < 2)
	{
		SHADERMANAGER.SetClassicCookieShadow(true);
		SHADERMANAGER.SetCharacterShadowPass(true);
		SHADERMANAGER.SetParticleColor(0xFF404040);
	}

	if (CVTFInstanceManager::Instance().IsInitialized())
	{
		CVTFInstanceManager::Instance().ClearDeferredShadowBatches();
		CVTFInstanceManager::Instance().ResetShadowFrameStats();
	}

	for (int i = 0; i < AROUND_AREA_NUM; ++i)
	{
		CArea* pArea = m_pArea[i];
		if (pArea)
		{
			pArea->RenderToShadowMapVTF();
			pArea->RenderDungeonShadowVTFBatched();
		}
	}

	if (CVTFInstanceManager::Instance().IsInitialized() &&
		CVTFInstanceManager::Instance().HasDeferredShadowBatches())
	{
		CVTFInstanceManager::Instance().FlushDeferredShadowBatches();
	}
}

void CMapOutdoor::RenderTreeShadowsToTexture(int cascadeIndex)
{
	// High CSM: SpeedTree only on Mid (1) or classic cookie (-1).
	// Same canopy in Mid+Far+Big while Far/Big amortize → terrain max() unions two
	// wind poses → bamboo static blob + moving line on the path.
	// High CSM: trees on C1 (live wind) and C2/C3 (static bake). Receivers only
	// read C2/C3 where C1 does not cover → no double wind silhouettes.
	if (Frustum::Instance().shadowType >= 2 && cascadeIndex == 0)
		return;
	if (Frustum::Instance().shadowType < 2)
	{
		SHADERMANAGER.SetClassicCookieShadow(true);
		SHADERMANAGER.SetCharacterShadowPass(true);
		SHADERMANAGER.SetParticleColor(0xFF404040);
	}
	CAthTreeForestDX11& rkForest = CAthTreeForestDX11::Instance();
	rkForest.RenderToShadowMap(cascadeIndex);
}

#ifdef AET2_GRASS_GPU
static bool s_bGrassInitializedDX11 = false;
static const size_t GRASS_MAX_TEX_PER_TERRAIN_DX11 = 8;
static const UINT GRASS_INSTANCE_CAPACITY = 4096;
// Wide-field carpet: one big instanced buffer → few (ideally 1) draws.
#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES && defined(ATH64_GRASS_STREAM) && ATH64_GRASS_STREAM
#define ATH64_GRASS_STREAM_ON 1
#else
#define ATH64_GRASS_STREAM_ON 0
#endif
#if ATH64_GRASS_STREAM_ON
// v125: the near extra tuft is now planted in the same ring walk as the main
// tuft (keeps near-to-far order without the upload sort). 49152 then cut the
// OUTER ring (smaller carpet) instead of the last near extras -> room for the
// full dense disc (~56k tufts at the max density slider).
// v133: 128k - the carpet now reaches the horizon with a thinned far field;
// the GPU cull keeps the VS cost to the tufts actually on screen.
static const UINT GRASS_GPU_BUFFER_CAP = 131072;
#else
static const UINT GRASS_GPU_BUFFER_CAP = 49152;
#endif
// Clump mesh: classic cross, 2 cards (0/90 deg) x 2 tris. Keep in sync with the
// index buffer built in EnsureGrassDX11Buffers.
static const int GRASS_MESH_CARDS = 2;
static const UINT GRASS_MESH_INDEX_COUNT = (UINT)(GRASS_MESH_CARDS * 6);

#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
// v121: procedural 3D grass. One instance = one tuft of real blades (geometry,
// no alpha-tested cards). Shape / wind / push / LOD are built in grass_vs.hlsl
// from the instance rows written at placement (see GrassFillBladeInstance).
static const int GRASS_BLADES_PER_TUFT = 24; // dense meadow (v122)
static const int GRASS_BLADE_SEGS = 3;                                   // 3 quads, last one a triangle
static const int GRASS_BLADE_VERTS = GRASS_BLADE_SEGS * 2 + 1;          // 7
static const int GRASS_BLADE_TRIS = GRASS_BLADE_SEGS * 2 - 1;           // 5
static const UINT GRASS_BLADE_INDEX_COUNT = (UINT)(GRASS_BLADES_PER_TUFT * GRASS_BLADE_TRIS * 3);
static inline UINT GrassMeshIndexCount() { return GRASS_BLADE_INDEX_COUNT; }

// Average colour of a terrain tile texture (smallest mip >= 4x4, read back once
// per texture). Used as the root colour of the blades growing on that tile.
static bool GrassDecodeAvg(DXGI_FORMAT fmt, const BYTE* p, UINT rowPitch, UINT w, UINT h, float out[3])
{
	double acc[3] = { 0.0, 0.0, 0.0 };
	double n = 0.0;
	auto c565 = [](WORD c, float rgb[3])
	{
		rgb[0] = (float)((c >> 11) & 31) / 31.0f;
		rgb[1] = (float)((c >> 5) & 63) / 63.0f;
		rgb[2] = (float)(c & 31) / 31.0f;
	};
	switch (fmt)
	{
	case DXGI_FORMAT_BC1_UNORM: case DXGI_FORMAT_BC1_UNORM_SRGB:
	case DXGI_FORMAT_BC2_UNORM: case DXGI_FORMAT_BC2_UNORM_SRGB:
	case DXGI_FORMAT_BC3_UNORM: case DXGI_FORMAT_BC3_UNORM_SRGB:
	{
		const bool bc1 = (fmt == DXGI_FORMAT_BC1_UNORM || fmt == DXGI_FORMAT_BC1_UNORM_SRGB);
		const UINT blockBytes = bc1 ? 8u : 16u;
		const UINT bw = (w + 3) / 4, bh = (h + 3) / 4;
		for (UINT by = 0; by < bh; ++by)
		{
			const BYTE* row = p + by * rowPitch;
			for (UINT bx = 0; bx < bw; ++bx)
			{
				const BYTE* blk = row + bx * blockBytes + (bc1 ? 0u : 8u);
				const WORD c0 = (WORD)(blk[0] | (blk[1] << 8));
				const WORD c1 = (WORD)(blk[2] | (blk[3] << 8));
				const DWORD idx = (DWORD)blk[4] | ((DWORD)blk[5] << 8) | ((DWORD)blk[6] << 16) | ((DWORD)blk[7] << 24);
				float pal[4][3];
				c565(c0, pal[0]);
				c565(c1, pal[1]);
				const bool four = !bc1 || c0 > c1;
				for (int k = 0; k < 3; ++k)
				{
					pal[2][k] = four ? (2.0f * pal[0][k] + pal[1][k]) / 3.0f : 0.5f * (pal[0][k] + pal[1][k]);
					pal[3][k] = four ? (pal[0][k] + 2.0f * pal[1][k]) / 3.0f : 0.0f;
				}
				for (int t = 0; t < 16; ++t)
				{
					const int i = (int)((idx >> (t * 2)) & 3u);
					if (!four && i == 3)
						continue; // transparent texel
					acc[0] += pal[i][0]; acc[1] += pal[i][1]; acc[2] += pal[i][2];
					n += 1.0;
				}
			}
		}
		break;
	}
	case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
	case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
	case DXGI_FORMAT_B8G8R8X8_UNORM: case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB:
	{
		const bool rgba = (fmt == DXGI_FORMAT_R8G8B8A8_UNORM || fmt == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB);
		for (UINT y = 0; y < h; ++y)
		{
			const BYTE* row = p + y * rowPitch;
			for (UINT x = 0; x < w; ++x)
			{
				const BYTE* px = row + x * 4;
				const float r = (rgba ? px[0] : px[2]) / 255.0f;
				const float g = px[1] / 255.0f;
				const float b = (rgba ? px[2] : px[0]) / 255.0f;
				acc[0] += r; acc[1] += g; acc[2] += b;
				n += 1.0;
			}
		}
		break;
	}
	default:
		return false;
	}
	if (n < 1.0)
		return false;
	out[0] = (float)(acc[0] / n);
	out[1] = (float)(acc[1] / n);
	out[2] = (float)(acc[2] / n);
	return true;
}

#if ATH64_GRASS_STREAM_ON
// v125: asynchronous version. The blocking Map(READ) right after the copy
// flushed the GPU and waited for it once per new tile texture (a hitch each
// time a re-plant reached a tile texture not seen before). Now: first call
// queues the copy and returns -1 (pending); later calls Map with DO_NOT_WAIT.
// Returns 1 colour ready, 0 no colour (unsupported format / no texture),
// -1 still in flight (caller retries the cell next frame).
struct SGrassAvgPending
{
	ID3D11Texture2D* pStage;
	DXGI_FORMAT fmt;
	UINT w, h;
};
static std::map<ID3D11ShaderResourceView*, SGrassAvgPending> s_grassAvgPending;
struct SGrassAvg { float c[3]; bool ok; };
static std::map<ID3D11ShaderResourceView*, SGrassAvg> s_grassAvgCache;

static void GrassTileAvgColorReset()
{
	for (std::map<ID3D11ShaderResourceView*, SGrassAvgPending>::iterator it = s_grassAvgPending.begin();
		it != s_grassAvgPending.end(); ++it)
	{
		if (it->second.pStage)
			it->second.pStage->Release();
	}
	s_grassAvgPending.clear();
	s_grassAvgCache.clear();
}

static int GrassTileAvgColorAsync(ID3D11Device* pDev, ID3D11DeviceContext* pCtx, ID3D11ShaderResourceView* pSRV, float out[3])
{
	if (!pSRV || !pDev || !pCtx)
		return 0;
	std::map<ID3D11ShaderResourceView*, SGrassAvg>::iterator itC = s_grassAvgCache.find(pSRV);
	if (itC != s_grassAvgCache.end())
	{
		if (itC->second.ok)
			memcpy(out, itC->second.c, sizeof(float) * 3);
		return itC->second.ok ? 1 : 0;
	}
	std::map<ID3D11ShaderResourceView*, SGrassAvgPending>::iterator itP = s_grassAvgPending.find(pSRV);
	if (itP != s_grassAvgPending.end())
	{
		SGrassAvg avg = {};
		D3D11_MAPPED_SUBRESOURCE mp;
		const HRESULT hr = pCtx->Map(itP->second.pStage, 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mp);
		if (hr == DXGI_ERROR_WAS_STILL_DRAWING)
			return -1;
		if (SUCCEEDED(hr))
		{
			avg.ok = GrassDecodeAvg(itP->second.fmt, (const BYTE*)mp.pData, mp.RowPitch, itP->second.w, itP->second.h, avg.c);
			pCtx->Unmap(itP->second.pStage, 0);
		}
		itP->second.pStage->Release();
		s_grassAvgPending.erase(itP);
		s_grassAvgCache[pSRV] = avg;
		if (avg.ok)
			memcpy(out, avg.c, sizeof(float) * 3);
		return avg.ok ? 1 : 0;
	}

	// First request: queue the copy of the smallest mip >= 4x4.
	bool bQueued = false;
	ID3D11Resource* pRes = nullptr;
	pSRV->GetResource(&pRes);
	ID3D11Texture2D* pTex = nullptr;
	if (pRes && SUCCEEDED(pRes->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&pTex)) && pTex)
	{
		D3D11_TEXTURE2D_DESC d;
		pTex->GetDesc(&d);
		const UINT mips = d.MipLevels ? d.MipLevels : 1u;
		UINT mip = 0;
		for (UINT m = 0; m < mips; ++m)
		{
			if ((d.Width >> m) >= 4 && (d.Height >> m) >= 4)
				mip = m;
		}
		const UINT w = (d.Width >> mip) ? (d.Width >> mip) : 1u;
		const UINT h = (d.Height >> mip) ? (d.Height >> mip) : 1u;
		D3D11_TEXTURE2D_DESC sd = {};
		sd.Width = w;
		sd.Height = h;
		sd.MipLevels = 1;
		sd.ArraySize = 1;
		sd.Format = d.Format;
		sd.SampleDesc.Count = 1;
		sd.Usage = D3D11_USAGE_STAGING;
		sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		ID3D11Texture2D* pStage = nullptr;
		if (w >= 4 && h >= 4 && d.SampleDesc.Count == 1
			&& SUCCEEDED(pDev->CreateTexture2D(&sd, nullptr, &pStage)) && pStage)
		{
			pCtx->CopySubresourceRegion(pStage, 0, 0, 0, 0, pTex, D3D11CalcSubresource(mip, 0, mips), nullptr);
			SGrassAvgPending pend;
			pend.pStage = pStage;
			pend.fmt = d.Format;
			pend.w = w;
			pend.h = h;
			s_grassAvgPending[pSRV] = pend;
			bQueued = true;
		}
		pTex->Release();
	}
	if (pRes)
		pRes->Release();
	if (bQueued)
		return -1;
	SGrassAvg none = {};
	s_grassAvgCache[pSRV] = none;
	return 0;
}
#else

static bool GrassTileAvgColor(ID3D11Device* pDev, ID3D11DeviceContext* pCtx, ID3D11ShaderResourceView* pSRV, float out[3])
{
	struct SAvg { float c[3]; bool ok; };
	static std::map<ID3D11ShaderResourceView*, SAvg> s_cache;
	if (!pSRV || !pDev || !pCtx)
		return false;
	auto it = s_cache.find(pSRV);
	if (it != s_cache.end())
	{
		if (it->second.ok)
			memcpy(out, it->second.c, sizeof(float) * 3);
		return it->second.ok;
	}
	SAvg avg = {};
	ID3D11Resource* pRes = nullptr;
	pSRV->GetResource(&pRes);
	ID3D11Texture2D* pTex = nullptr;
	if (pRes && SUCCEEDED(pRes->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&pTex)) && pTex)
	{
		D3D11_TEXTURE2D_DESC d;
		pTex->GetDesc(&d);
		const UINT mips = d.MipLevels ? d.MipLevels : 1u;
		UINT mip = 0;
		for (UINT m = 0; m < mips; ++m)
		{
			if ((d.Width >> m) >= 4 && (d.Height >> m) >= 4)
				mip = m;
		}
		const UINT w = (d.Width >> mip) ? (d.Width >> mip) : 1u;
		const UINT h = (d.Height >> mip) ? (d.Height >> mip) : 1u;
		D3D11_TEXTURE2D_DESC sd = {};
		sd.Width = w;
		sd.Height = h;
		sd.MipLevels = 1;
		sd.ArraySize = 1;
		sd.Format = d.Format;
		sd.SampleDesc.Count = 1;
		sd.Usage = D3D11_USAGE_STAGING;
		sd.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		ID3D11Texture2D* pStage = nullptr;
		if (w >= 4 && h >= 4 && d.SampleDesc.Count == 1 && SUCCEEDED(pDev->CreateTexture2D(&sd, nullptr, &pStage)) && pStage)
		{
			pCtx->CopySubresourceRegion(pStage, 0, 0, 0, 0, pTex, D3D11CalcSubresource(mip, 0, mips), nullptr);
			D3D11_MAPPED_SUBRESOURCE mp;
			if (SUCCEEDED(pCtx->Map(pStage, 0, D3D11_MAP_READ, 0, &mp)))
			{
				avg.ok = GrassDecodeAvg(d.Format, (const BYTE*)mp.pData, mp.RowPitch, w, h, avg.c);
				pCtx->Unmap(pStage, 0);
			}
			pStage->Release();
		}
		pTex->Release();
	}
	if (pRes)
		pRes->Release();
	s_cache[pSRV] = avg;
	if (avg.ok)
		memcpy(out, avg.c, sizeof(float) * 3);
	return avg.ok;
}
#endif // ATH64_GRASS_STREAM_ON
#else
static inline UINT GrassMeshIndexCount() { return GRASS_MESH_INDEX_COUNT; }
#endif

struct SGrassResidentBatch
{
	CGraphicTexture* pTex;
	UINT start;
	UINT count;
	int w;
	int h;
};
static std::vector<SGrassResidentBatch> s_grassResident;
static bool s_grassGpuDirty = true;
static int s_grassRefillLeft = 0;
static std::deque<Matrix> s_grassPendingMats;
static std::deque<CGraphicTexture*> s_grassPendingTex;
static bool s_grassBuildActive = false;
static int s_grassRing = 0;       // Chebyshev ring from player (near → far)
static int s_grassRingCursor = 0; // index within current ring
static int s_grassOriginCX = 0;
static int s_grassOriginCY = 0;
static int s_grassMaxRing = 0;
static Vector3 s_grassBuildPos(0.0f, 0.0f, 0.0f);
static float s_grassBuildRadius = 0.0f;
static float s_grassBuildCell = 120.0f;
static int s_grassBuildPass = 0; // 0 = one blade on every green cell, 1 = extra if budget left
// Bumped whenever s_grassPendingMats is cleared (new build / re-center / swap /
// release): the streaming upload restarts its back buffer on a change.
static unsigned s_grassPendingSerial = 1;

#if ATH64_GRASS_STREAM_ON
// ---------------------------------------------------------------------------
// v125 grass streaming.
// Two DEFAULT instance buffers: FRONT is drawn, BACK receives the tufts of the
// build in progress a frame's worth at a time (UpdateSubresource of the new
// range only). When the build completes the buffers swap: nothing big is
// uploaded on that frame. The CPU deques are kept exactly as before (other
// code reads grassMatrices.empty()).
// ---------------------------------------------------------------------------
static ID3D11Buffer* s_pGrassStreamBuf[2] = { nullptr, nullptr };
static ID3D11ShaderResourceView* s_pGrassStreamSRV[2] = { nullptr, nullptr };
static int s_iGrassStreamFront = 0;
static UINT s_uGrassStreamFrontCount = 0;      // tufts valid in FRONT
static bool s_bGrassStreamFrontValid = false;  // FRONT mirrors grassMatrices
static UINT s_uGrassStreamBackCount = 0;       // tufts of the pending build already in BACK
static unsigned s_uGrassStreamBackSerial = 0;

static void GrassStreamRelease()
{
	for (int i = 0; i < 2; ++i)
	{
		SAFE_RELEASE(s_pGrassStreamSRV[i]);
		SAFE_RELEASE(s_pGrassStreamBuf[i]);
	}
	s_iGrassStreamFront = 0;
	s_uGrassStreamFrontCount = 0;
	s_bGrassStreamFrontValid = false;
	s_uGrassStreamBackCount = 0;
	s_uGrassStreamBackSerial = 0;
}

static bool GrassStreamEnsure(ID3D11Device* pDev)
{
	if (s_pGrassStreamBuf[0] && s_pGrassStreamBuf[1] && s_pGrassStreamSRV[0] && s_pGrassStreamSRV[1])
		return true;
	GrassStreamRelease();
	if (!pDev)
		return false;
	for (int i = 0; i < 2; ++i)
	{
		D3D11_BUFFER_DESC bd = {};
		bd.ByteWidth = GRASS_GPU_BUFFER_CAP * sizeof(Matrix);
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		bd.CPUAccessFlags = 0;
		bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
		bd.StructureByteStride = sizeof(Matrix);
		if (FAILED(pDev->CreateBuffer(&bd, NULL, &s_pGrassStreamBuf[i])))
		{
			GrassStreamRelease();
			return false;
		}
		D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
		sd.Format = DXGI_FORMAT_UNKNOWN;
		sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
		sd.Buffer.FirstElement = 0;
		sd.Buffer.NumElements = GRASS_GPU_BUFFER_CAP;
		if (FAILED(pDev->CreateShaderResourceView(s_pGrassStreamBuf[i], &sd, &s_pGrassStreamSRV[i])))
		{
			GrassStreamRelease();
			return false;
		}
	}
	return true;
}

// Copy src[first, first+count) (deque) into buffer 'which' at element 'first'.
static void GrassStreamUpload(ID3D11DeviceContext* pCtx, int which, const std::deque<Matrix>& src, UINT first, UINT count)
{
	if (!pCtx || which < 0 || which > 1 || !s_pGrassStreamBuf[which] || count == 0)
		return;
	if (first >= GRASS_GPU_BUFFER_CAP)
		return;
	if (first + count > GRASS_GPU_BUFFER_CAP)
		count = GRASS_GPU_BUFFER_CAP - first;
	if ((size_t)first + count > src.size())
		return;
	static std::vector<Matrix> s_tmp;
	// Chunks keep the temporary small and contiguous.
	const UINT kChunk = 4096;
	UINT done = 0;
	while (done < count)
	{
		const UINT n = min(kChunk, count - done);
		s_tmp.resize(n);
		for (UINT i = 0; i < n; ++i)
			s_tmp[i] = src[first + done + i];
		D3D11_BOX box = {};
		box.left = (first + done) * (UINT)sizeof(Matrix);
		box.right = box.left + n * (UINT)sizeof(Matrix);
		box.top = 0;
		box.bottom = 1;
		box.front = 0;
		box.back = 1;
		pCtx->UpdateSubresource(s_pGrassStreamBuf[which], 0, &box, s_tmp.data(), 0, 0);
		done += n;
	}
}

// ---------------------------------------------------------------------------
// Per-cell tuft cache (toroidal, 256 x 256 cells around the player). A re-plant
// copies every cell it already computed and only computes the new crescent.
// Results are deterministic per cell (hash jitter / terrain / tile colour), so
// the copy is the exact tuft the old path would rebuild. Never cached: cells on
// terrain not streamed in yet, tiles whose colour readback is still in flight.
// ---------------------------------------------------------------------------
enum { GRASS_TC_DIM = 256, GRASS_TC_MASK = GRASS_TC_DIM - 1 };
enum { GRASS_TC_NONE = 0, GRASS_TC_REJECT = 1, GRASS_TC_TUFT = 2 };
struct SGrassTuftCache
{
	int cx, cy;
	unsigned gen;
	BYTE state[2];
	BYTE code[2];
	Matrix m[2];
	CGraphicTexture* tex[2];
	// v125b grow/sink animation: build serial that last planted this tuft, and
	// the build serial of the carpet it was last seen on screen in.
	unsigned pend[2];
	unsigned shown[2];
};
// ---------------------------------------------------------------------------
// v133 GPU grass cull (grass_cull_cs.hlsl). Each frame a compute pass reads the
// carpet buffer and keeps only the tufts the VS would draw (in carpet order), sorted into three
// blade-LOD buckets. Off-screen / behind-camera / faded tufts no longer run the
// 168-vertex tuft through the VS, and distant tufts draw 16 or 8 blades.
// ---------------------------------------------------------------------------
#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
struct SGrassCullCB
{
	float matViewProj[16];
	float cam[4];
	float fwd[4];
	float fade[4];
	float lod[4];
	// v133 Hi-Z occlusion (previous frame), see grass_cull_cs.hlsl
	float hizViewProj[16];
	float hizEye[4];
	float hizInfo[4];
};
static_assert(sizeof(SGrassCullCB) % 16 == 0, "constant buffer size must be a multiple of 16");
static const UINT kGrassCullBuckets = 3;
static const UINT kGrassCullBlades[kGrassCullBuckets] = { (UINT)GRASS_BLADES_PER_TUFT, 16u, 8u };
static ID3D11Buffer* s_pGrassCullBuf[kGrassCullBuckets] = {};
static ID3D11UnorderedAccessView* s_pGrassCullUAV[kGrassCullBuckets] = {};
static ID3D11ShaderResourceView* s_pGrassCullSRV[kGrassCullBuckets] = {};
static ID3D11Buffer* s_pGrassCullArgs = nullptr;
static ID3D11Buffer* s_pGrassCullCB = nullptr;
static bool s_bGrassCullFailed = false;
// v134 order-preserving compaction (replaces the Append buffers, which drew the
// near -> far carpet in random order: no early-Z for the hidden blades).
static const UINT kGrassCullGroup = 256u;      // grass_cull_cs.hlsl GRASS_CULL_GROUP
static const UINT kGrassCullMaxGroups = 512u;  // grass_cull_cs.hlsl GRASS_SCAN_GROUPS
static_assert(GRASS_GPU_BUFFER_CAP <= kGrassCullGroup * kGrassCullMaxGroups, "grass scan covers at most 512 groups");
static ID3D11Buffer* s_pGrassCullBucketBuf = nullptr;            // uint per tuft
static ID3D11UnorderedAccessView* s_pGrassCullBucketUAV = nullptr;
static ID3D11Buffer* s_pGrassCullGroupBuf = nullptr;             // uint4 per group
static ID3D11UnorderedAccessView* s_pGrassCullGroupUAV = nullptr;
static ID3D11UnorderedAccessView* s_pGrassCullArgsUAV = nullptr; // raw view of the args

static void GrassCullRelease()
{
	for (UINT i = 0; i < kGrassCullBuckets; ++i)
	{
		SAFE_RELEASE(s_pGrassCullSRV[i]);
		SAFE_RELEASE(s_pGrassCullUAV[i]);
		SAFE_RELEASE(s_pGrassCullBuf[i]);
	}
	SAFE_RELEASE(s_pGrassCullArgsUAV);
	SAFE_RELEASE(s_pGrassCullBucketUAV);
	SAFE_RELEASE(s_pGrassCullBucketBuf);
	SAFE_RELEASE(s_pGrassCullGroupUAV);
	SAFE_RELEASE(s_pGrassCullGroupBuf);
	SAFE_RELEASE(s_pGrassCullArgs);
	SAFE_RELEASE(s_pGrassCullCB);
}

static bool GrassCullCreateStructured(ID3D11Device* pDev, UINT count, UINT stride,
	ID3D11Buffer** ppBuf, ID3D11UnorderedAccessView** ppUAV)
{
	D3D11_BUFFER_DESC bd = {};
	bd.ByteWidth = count * stride;
	bd.Usage = D3D11_USAGE_DEFAULT;
	bd.BindFlags = D3D11_BIND_UNORDERED_ACCESS;
	bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	bd.StructureByteStride = stride;
	if (FAILED(pDev->CreateBuffer(&bd, NULL, ppBuf)))
		return false;
	D3D11_UNORDERED_ACCESS_VIEW_DESC ud = {};
	ud.Format = DXGI_FORMAT_UNKNOWN;
	ud.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
	ud.Buffer.NumElements = count;
	return SUCCEEDED(pDev->CreateUnorderedAccessView(*ppBuf, &ud, ppUAV));
}

static bool GrassCullEnsure(ID3D11Device* pDev)
{
	if (s_pGrassCullArgs && s_pGrassCullCB && s_pGrassCullArgsUAV)
		return true;
	if (s_bGrassCullFailed || !pDev)
		return false;
	bool ok = true;
	for (UINT i = 0; i < kGrassCullBuckets && ok; ++i)
	{
		D3D11_BUFFER_DESC bd = {};
		bd.ByteWidth = GRASS_GPU_BUFFER_CAP * sizeof(Matrix);
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_UNORDERED_ACCESS;
		bd.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
		bd.StructureByteStride = sizeof(Matrix);
		ok = SUCCEEDED(pDev->CreateBuffer(&bd, NULL, &s_pGrassCullBuf[i]));
		if (ok)
		{
			D3D11_UNORDERED_ACCESS_VIEW_DESC ud = {};
			ud.Format = DXGI_FORMAT_UNKNOWN;
			ud.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
			ud.Buffer.FirstElement = 0;
			ud.Buffer.NumElements = GRASS_GPU_BUFFER_CAP;
			ud.Buffer.Flags = 0; // v134: indexed writes (CSCompact), no append counter
			ok = SUCCEEDED(pDev->CreateUnorderedAccessView(s_pGrassCullBuf[i], &ud, &s_pGrassCullUAV[i]));
		}
		if (ok)
		{
			D3D11_SHADER_RESOURCE_VIEW_DESC sd = {};
			sd.Format = DXGI_FORMAT_UNKNOWN;
			sd.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
			sd.Buffer.FirstElement = 0;
			sd.Buffer.NumElements = GRASS_GPU_BUFFER_CAP;
			ok = SUCCEEDED(pDev->CreateShaderResourceView(s_pGrassCullBuf[i], &sd, &s_pGrassCullSRV[i]));
		}
	}
	if (ok)
	{
		// DrawIndexedInstanced args per bucket: index count, instances (GPU), 0, 0, 0.
		UINT args[kGrassCullBuckets * 5] = {};
		for (UINT i = 0; i < kGrassCullBuckets; ++i)
			args[i * 5] = kGrassCullBlades[i] * (UINT)GRASS_BLADE_TRIS * 3u;
		D3D11_BUFFER_DESC ad = {};
		ad.ByteWidth = sizeof(args);
		ad.Usage = D3D11_USAGE_DEFAULT;
		ad.BindFlags = D3D11_BIND_UNORDERED_ACCESS; // CSScan writes the instance counts
		ad.MiscFlags = D3D11_RESOURCE_MISC_DRAWINDIRECT_ARGS | D3D11_RESOURCE_MISC_BUFFER_ALLOW_RAW_VIEWS;
		D3D11_SUBRESOURCE_DATA init = { args, 0, 0 };
		ok = SUCCEEDED(pDev->CreateBuffer(&ad, &init, &s_pGrassCullArgs));
		if (ok)
		{
			D3D11_UNORDERED_ACCESS_VIEW_DESC ud = {};
			ud.Format = DXGI_FORMAT_R32_TYPELESS;
			ud.ViewDimension = D3D11_UAV_DIMENSION_BUFFER;
			ud.Buffer.NumElements = kGrassCullBuckets * 5u;
			ud.Buffer.Flags = D3D11_BUFFER_UAV_FLAG_RAW;
			ok = SUCCEEDED(pDev->CreateUnorderedAccessView(s_pGrassCullArgs, &ud, &s_pGrassCullArgsUAV));
		}
	}
	if (ok)
		ok = GrassCullCreateStructured(pDev, GRASS_GPU_BUFFER_CAP, sizeof(UINT), &s_pGrassCullBucketBuf, &s_pGrassCullBucketUAV)
			&& GrassCullCreateStructured(pDev, kGrassCullMaxGroups, 4u * sizeof(UINT), &s_pGrassCullGroupBuf, &s_pGrassCullGroupUAV);
	if (ok)
	{
		D3D11_BUFFER_DESC cd = {};
		cd.ByteWidth = sizeof(SGrassCullCB);
		cd.Usage = D3D11_USAGE_DYNAMIC;
		cd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		cd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		ok = SUCCEEDED(pDev->CreateBuffer(&cd, NULL, &s_pGrassCullCB));
	}
	if (!ok)
	{
		GrassCullRelease();
		s_bGrassCullFailed = true; // keep the plain draw for this session
		TraceError("RenderGrass: GPU cull buffers could not be created - drawing every tuft");
	}
	return ok;
}

// Cull pSrcSRV[0, tuftCount) and draw the survivors. False = nothing drawn
// (caller falls back to the plain instanced draw).
static bool GrassCullAndDraw(ID3D11Device* pDev, ID3D11ShaderResourceView* pSrcSRV, UINT tuftCount,
	CGraphicTexture* pTex, const float camFwd[3], bool bFwdValid, float fadeEnd, float refX, float refY, unsigned& outDraws)
{
	if (!pSrcSRV || tuftCount == 0 || !pTex || !pTex->GetD3DTexture())
		return false;
	if (!SHADERMANAGER.IsComputeShaderValid(CS_GRASS_CULL)
		|| !SHADERMANAGER.IsComputeShaderValid(CS_GRASS_SCAN)
		|| !SHADERMANAGER.IsComputeShaderValid(CS_GRASS_COMPACT))
		return false;
	ID3D11DeviceContext* pCtx = SHADERMANAGER.GetActiveContext();
	if (!pCtx || !GrassCullEnsure(pDev))
		return false;
	if (tuftCount > GRASS_GPU_BUFFER_CAP)
		tuftCount = GRASS_GPU_BUFFER_CAP;

	SGrassCullCB cb = {};
	Matrix vp;
	MatrixMultiply(&vp, &SHADERMANAGER.GetTransformMatrix(MATRIX_VIEW), &SHADERMANAGER.GetTransformMatrix(MATRIX_PROJECTION));
	memcpy(cb.matViewProj, &vp, sizeof(cb.matViewProj));
	SHADERMANAGER.GetShaderCameraPosition(cb.cam);
	cb.cam[3] = (float)tuftCount;
	cb.fwd[0] = camFwd[0];
	cb.fwd[1] = camFwd[1];
	cb.fwd[2] = camFwd[2];
	cb.fwd[3] = bFwdValid ? 1.0f : 0.0f;
	cb.fade[0] = fadeEnd;
	cb.fade[1] = refX;
	cb.fade[2] = refY;
	cb.fade[3] = (float)GRASS_BLADES_PER_TUFT;
	cb.lod[0] = (float)kGrassCullBlades[1];
	cb.lod[1] = (float)kGrassCullBlades[2];
	ID3D11ShaderResourceView* pHiZ = nullptr;
	UINT hizMips = 0;
	if (SHADERMANAGER.GetHiZForGpu(&pHiZ, cb.hizViewProj, cb.hizEye, cb.hizInfo, hizMips) && pHiZ)
	{
		cb.lod[2] = 1.0f;
		cb.lod[3] = (float)hizMips;
	}
	else
		pHiZ = nullptr;
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(pCtx->Map(s_pGrassCullCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return false;
	memcpy(mapped.pData, &cb, sizeof(cb));
	pCtx->Unmap(s_pGrassCullCB, 0);

	// The bucket buffers are VS inputs of the previous frame: unbind before writing.
	ID3D11ShaderResourceView* nullSRV = nullptr;
	pCtx->VSSetShaderResources(1, 1, &nullSRV);
	// v134: test + count per group -> scan of the group counts (also writes the
	// draw args) -> stable compaction. Every kept tuft lands in the same order
	// as in the carpet (near -> far), so the draws get early-Z back.
	enum { kCullUAVs = kGrassCullBuckets + 3 };
	GpuFrameTimer_Mark(pCtx, GPU_SEG_GRASS); // v134b: grass setup before the cull
	ID3D11UnorderedAccessView* uavs[kCullUAVs] = {
		s_pGrassCullUAV[0], s_pGrassCullUAV[1], s_pGrassCullUAV[2],
		s_pGrassCullBucketUAV, s_pGrassCullGroupUAV, s_pGrassCullArgsUAV };
	const UINT groups = (tuftCount + kGrassCullGroup - 1u) / kGrassCullGroup;
	pCtx->CSSetShaderResources(0, 1, &pSrcSRV);
	pCtx->CSSetShaderResources(1, 1, &pHiZ);
	pCtx->CSSetUnorderedAccessViews(0, kCullUAVs, uavs, nullptr);
	pCtx->CSSetConstantBuffers(0, 1, &s_pGrassCullCB);
	SHADERMANAGER.DispatchCompute(CS_GRASS_CULL, groups);
	SHADERMANAGER.DispatchCompute(CS_GRASS_SCAN, 1u);
	SHADERMANAGER.DispatchCompute(CS_GRASS_COMPACT, groups);
	ID3D11UnorderedAccessView* nullUAV[kCullUAVs] = {};
	pCtx->CSSetUnorderedAccessViews(0, kCullUAVs, nullUAV, nullptr);
	pCtx->CSSetShaderResources(0, 1, &nullSRV);
	pCtx->CSSetShaderResources(1, 1, &nullSRV);
	ID3D11Buffer* nullCB = nullptr;
	pCtx->CSSetConstantBuffers(0, 1, &nullCB);
	pCtx->CSSetShader(nullptr, nullptr, 0);
	GpuFrameTimer_Mark(pCtx, GPU_SEG_GCULL);

	SHADERMANAGER.SetShaderResource(0, pTex->GetD3DTexture());
	for (UINT i = 0; i < kGrassCullBuckets; ++i)
	{
		SHADERMANAGER.SetVertexShaderResource(1, s_pGrassCullSRV[i]);
		SHADERMANAGER.CommitChanges();
		SHADERMANAGER.DrawIndexedInstancedIndirect(TOPOLOGY_TRIANGLELIST, s_pGrassCullArgs, i * 5u * sizeof(UINT));
		GpuFrameTimer_Mark(pCtx, GPU_SEG_G24 + (int)i);
		++outDraws;
	}
	return true;
}
#endif

static std::vector<SGrassTuftCache> s_grassTuftCache;
static unsigned s_grassTuftCacheGen = 1;

static SGrassTuftCache* GrassTuftCacheSlot(int cx, int cy)
{
	if (s_grassTuftCache.empty())
	{
		s_grassTuftCache.resize((size_t)GRASS_TC_DIM * GRASS_TC_DIM);
		for (size_t i = 0; i < s_grassTuftCache.size(); ++i)
			s_grassTuftCache[i].gen = 0;
	}
	SGrassTuftCache& e = s_grassTuftCache[(size_t)(cx & GRASS_TC_MASK) * GRASS_TC_DIM + (size_t)(cy & GRASS_TC_MASK)];
	if (e.gen != s_grassTuftCacheGen || e.cx != cx || e.cy != cy)
	{
		e.gen = s_grassTuftCacheGen;
		e.cx = cx;
		e.cy = cy;
		e.state[0] = e.state[1] = GRASS_TC_NONE;
		e.code[0] = e.code[1] = 0;
		e.tex[0] = e.tex[1] = nullptr;
		e.pend[0] = e.pend[1] = 0;
		e.shown[0] = e.shown[1] = 0;
	}
	return &e;
}

// Same slot WITHOUT claiming it (nullptr when it holds another cell).
static SGrassTuftCache* GrassTuftCachePeek(int cx, int cy)
{
	if (s_grassTuftCache.empty())
		return nullptr;
	SGrassTuftCache& e = s_grassTuftCache[(size_t)(cx & GRASS_TC_MASK) * GRASS_TC_DIM + (size_t)(cy & GRASS_TC_MASK)];
	if (e.gen != s_grassTuftCacheGen || e.cx != cx || e.cy != cy)
		return nullptr;
	return &e;
}

// ---------------------------------------------------------------------------
// v125b grow / sink animation.
// Instance r3.w = -(1 + edge + 2*state): edge = distance / carpet radius,
// state 0 = on screen already, 1 = new (grows out of the ground), 2 = left the
// carpet (sinks back into the ground). The VS reads the clock from
// vDiffuseColor.w: >= 0 seconds since the last carpet swap; < 0 first-fill
// wave radius (-(1 + edge)) while the very first carpet is still planting.
// ---------------------------------------------------------------------------
static unsigned s_uGrassFrontBuildId = 0xFFFFFFFFu; // build serial of the drawn carpet
static DWORD s_dwGrassSwapMs = 0;
static bool s_bGrassSwapAnim = false;              // false: no grow/sink running
static float s_fGrassWave = 0.0f;                  // first-fill wave (edge units)
static bool s_bGrassWaveActive = false;            // first carpet still growing in
static size_t s_uGrassDyingScan = 0;
static unsigned s_uGrassDyingSerial = 0;
static const float kGrassGrowSeconds = 0.65f;      // VS: 0.15 s stagger + 0.45 s grow (v125c)
// v125c: the carpet is planted AHEAD of a moving player (velocity x expected
// build time), so its front edge stays far in front instead of trailing.
static Vector3 s_vGrassVel(0.0f, 0.0f, 0.0f);
static DWORD s_dwGrassBuildStartMs = 0;
static float s_fGrassBuildSecAvg = 0.6f;

static inline float GrassEncodeR3W(float edgeN, int state)
{
	return -(1.0f + edgeN + 2.0f * (float)state);
}
static inline bool GrassDecodeR3W(float w, float& edgeN, int& state)
{
	if (w > -0.5f)
		return false;
	const float v = -w;
	int s = (int)floorf((v - 1.0f) * 0.5f + 1e-4f);
	if (s < 0) s = 0;
	if (s > 2) s = 2;
	state = s;
	edgeN = v - 1.0f - 2.0f * (float)s;
	if (edgeN < 0.0f) edgeN = 0.0f;
	if (edgeN > 1.0f) edgeN = 1.0f;
	return true;
}

static void GrassTuftCacheInvalidate()
{
	++s_grassTuftCacheGen;
	if (s_grassTuftCacheGen == 0)
		s_grassTuftCacheGen = 1;
}
#endif // ATH64_GRASS_STREAM_ON

// Enumerate cells on Chebyshev ring r around origin (near-first carpet fill).
static bool GrassRingCellAt(int originCX, int originCY, int r, int idx, int& outCX, int& outCY)
{
	if (r <= 0)
	{
		if (idx != 0)
			return false;
		outCX = originCX;
		outCY = originCY;
		return true;
	}
	const int perSide = 2 * r;
	const int ringCount = perSide * 4;
	if (idx < 0 || idx >= ringCount)
		return false;
	const int side = idx / perSide;
	const int t = idx % perSide;
	switch (side)
	{
	case 0: outCX = originCX - r + t; outCY = originCY - r; break; // top
	case 1: outCX = originCX + r;     outCY = originCY - r + t; break; // right
	case 2: outCX = originCX + r - t; outCY = originCY + r; break; // bottom
	default: outCX = originCX - r;    outCY = originCY + r - t; break; // left
	}
	return true;
}

static int GrassRingCount(int r)
{
	return (r <= 0) ? 1 : (8 * r);
}

static unsigned GrassCellHash(int x, int y, int salt)
{
	unsigned h = (unsigned)(x * 374761393 + y * 668265263 + salt * 2246822519u);
	h = (h ^ (h >> 13)) * 1274126177u;
	return h ^ (h >> 16);
}

static float GrassCell01(int x, int y, int salt)
{
	return (float)(GrassCellHash(x, y, salt) & 0x00FFFFFFu) / 16777215.0f;
}

struct GrassTexRuleDX11
{
	std::string terrainTex;
	std::vector<std::string> grassTexPaths;
};

static std::map<std::string, std::vector<GrassTexRuleDX11> > s_grassConfigDX11;
static std::map<std::string, CGraphicTexture*> s_grassTextureCacheDX11;
static std::vector<std::unique_ptr<CGraphicImageTexture>> s_ownedGrassTextures;
static std::vector<CGraphicImage::TRef> s_grassImages;
static bool s_grassConfigLoadedDX11 = false;

static std::string GrassToLowerDX11(const std::string& in)
{
	std::string s = in;
	for (size_t i = 0; i < s.size(); ++i)
		if (s[i] >= 'A' && s[i] <= 'Z') s[i] = (char)(s[i] + 32);
	return s;
}

static void GrassTrimDX11(std::string& s)
{
	while (!s.empty() && (s[0] == ' ' || s[0] == '\t' || s[0] == '\r' || s[0] == '\n')) s.erase(s.begin());
	while (!s.empty() && (s[s.size() - 1] == ' ' || s[s.size() - 1] == '\t' || s[s.size() - 1] == '\r' || s[s.size() - 1] == '\n')) s.erase(s.end() - 1);
}

static std::string GrassNormalizePathDX11(const std::string& in)
{
	std::string s = GrassToLowerDX11(in);
	for (size_t i = 0; i < s.size(); ++i)
		if (s[i] == '\\') s[i] = '/';
	return s;
}

static std::string GrassFixPathSlashesDX11(const std::string& in)
{
	std::string s = in;
	for (size_t i = 0; i < s.size(); ++i)
		if (s[i] == '\\') s[i] = '/';
	return s;
}

static std::string GrassBasenameDX11(const std::string& path)
{
	size_t slash = path.find_last_of('/');
	if (slash == std::string::npos)
		slash = path.find_last_of('\\');
	if (slash == std::string::npos)
		return path;
	return path.substr(slash + 1);
}

static CGraphicImageTexture s_grassFallbackTex;
static bool s_grassFallbackReady = false;

static void ResetGrassFallbackTextureDX11()
{
	s_grassFallbackTex.Destroy();
	s_grassFallbackReady = false;
}

static CGraphicTexture* GetFallbackGrassTextureDX11()
{
	if (s_grassFallbackReady && !s_grassFallbackTex.IsEmpty() && s_grassFallbackTex.GetD3DTexture())
		return &s_grassFallbackTex;
	ResetGrassFallbackTextureDX11();
	if (!s_grassFallbackTex.Create(64, 64, DXGI_FORMAT_R8G8B8A8_UNORM, 0))
		return NULL;
	BYTE pixels[64 * 64 * 4];
	for (int y = 0; y < 64; ++y)
	{
		for (int x = 0; x < 64; ++x)
		{
			float u = (x + 0.5f) / 64.0f;
			float v = (y + 0.5f) / 64.0f;
			float cx = fabsf(u - 0.5f) * 2.0f;
			float halfW = 0.22f + (1.0f - v) * 0.55f;
			float blade = 1.0f - cx / halfW;
			if (blade < 0.0f) blade = 0.0f;
			if (blade > 1.0f) blade = 1.0f;
			float tip = (0.97f - v) / 0.97f;
			if (tip < 0.0f) tip = 0.0f;
			if (tip > 1.0f) tip = 1.0f;
			blade *= tip;
			BYTE a = (BYTE)(blade * 255.0f);
			BYTE g = (BYTE)(40.0f + blade * 140.0f);
			BYTE r = (BYTE)(18.0f + blade * 40.0f);
			BYTE b = (BYTE)(10.0f + blade * 28.0f);
			int i = (y * 64 + x) * 4;
			pixels[i + 0] = r;
			pixels[i + 1] = g;
			pixels[i + 2] = b;
			pixels[i + 3] = a;
		}
	}
	if (s_grassFallbackTex.GetTexture() && CGraphicBase::GetContext())
		CGraphicBase::GetContext()->UpdateSubresource(s_grassFallbackTex.GetTexture(), 0, NULL, pixels, 64 * 4, 0);
	s_grassFallbackReady = !s_grassFallbackTex.IsEmpty();
	return s_grassFallbackReady ? &s_grassFallbackTex : NULL;
}

static void ClearGrassTextureCacheDX11()
{
#if ATH64_GRASS_STREAM_ON
	GrassTuftCacheInvalidate(); // cached tufts hold grass texture pointers
#endif
	s_grassTextureCacheDX11.clear();
	s_ownedGrassTextures.clear();
	s_grassImages.clear();
}

static CGraphicTexture* GetOrLoadGrassTextureDX11(const std::string& pathIn)
{
	const std::string path = GrassFixPathSlashesDX11(pathIn);
	const std::string key = GrassNormalizePathDX11(path);
	std::map<std::string, CGraphicTexture*>::iterator it = s_grassTextureCacheDX11.find(key);
	if (it != s_grassTextureCacheDX11.end())
	{
		CGraphicTexture* pCached = it->second;
		if (pCached && !pCached->IsEmpty() && pCached->GetD3DTexture())
			return pCached;
		// Stale after logout / texture-quality reload — drop and reload.
		s_grassTextureCacheDX11.erase(it);
	}

	CGraphicTexture* pTex = NULL;
	CResource* pRes = CResourceManager::Instance().GetResourcePointer(path.c_str());
	if (pRes && pRes->IsType(CGraphicImage::Type()))
	{
		CGraphicImage* pImage = static_cast<CGraphicImage*>(pRes);
		pImage->EnsureTextureReady();
		pTex = pImage->GetTexturePointer();
		if (pTex && !pTex->IsEmpty())
			s_grassImages.emplace_back(pImage);
		else
			pTex = NULL;
	}

	if (!pTex)
	{
		CMappedFile mappedFile;
		LPCVOID pvData = NULL;
		if (CEterPackManager::Instance().Get(mappedFile, path.c_str(), &pvData, __FUNCTION__) && pvData && mappedFile.Size())
		{
			auto pMemTex = std::make_unique<CGraphicImageTexture>();
			if (pMemTex->CreateFromMemoryFile(mappedFile.Size(), pvData, DXGI_FORMAT_UNKNOWN, path.c_str(), 0)
				&& !pMemTex->IsEmpty() && pMemTex->GetD3DTexture())
			{
				pTex = pMemTex.get();
				s_ownedGrassTextures.push_back(std::move(pMemTex));
			}
		}
	}
	// Loose file next to the exe (client-test/sound/grass/...) when pack misses.
	if (!pTex)
	{
		char exePath[MAX_PATH] = { 0 };
		GetModuleFileNameA(nullptr, exePath, MAX_PATH);
		if (char* slash = strrchr(exePath, '\\'))
			*slash = '\0';
		char diskPath[MAX_PATH] = { 0 };
		sprintf_s(diskPath, "%s\\%s", exePath, path.c_str());
		for (char* p = diskPath; *p; ++p)
			if (*p == '/')
				*p = '\\';
		auto pDiskTex = std::make_unique<CGraphicImageTexture>();
		if (pDiskTex->CreateFromDiskFile(diskPath, DXGI_FORMAT_UNKNOWN, 0)
			&& !pDiskTex->IsEmpty() && pDiskTex->GetD3DTexture())
		{
			pTex = pDiskTex.get();
			s_ownedGrassTextures.push_back(std::move(pDiskTex));
		}
	}

	if (!pTex)
		pTex = GetFallbackGrassTextureDX11();
	if (!pTex)
		return NULL;
	s_grassTextureCacheDX11[key] = pTex;
	return pTex;
}

static bool GrassTerrainMatchesRuleDX11(const std::string& terrainLowerNorm, const std::string& ruleLowerNorm)
{
	if (terrainLowerNorm.empty() || ruleLowerNorm.empty())
		return false;
	if (terrainLowerNorm == ruleLowerNorm)
		return true;
	const std::string tb = GrassBasenameDX11(terrainLowerNorm);
	const std::string rb = GrassBasenameDX11(ruleLowerNorm);
	return !tb.empty() && tb == rb;
}

// Hard surfaces — never plant (stone/tile/beach/bridge/path).
static bool GrassTileNameIsBlockedDX11(const std::string& terrainLowerNorm)
{
	const std::string b = GrassBasenameDX11(terrainLowerNorm);
	if (b.empty())
		return true;
	return b.find("sand") != std::string::npos || b.find("beach") != std::string::npos
		|| b.find("rock") != std::string::npos || b.find("stone") != std::string::npos
		|| b.find("water") != std::string::npos || b.find("lava") != std::string::npos
		|| b.find("snow") != std::string::npos || b.find("ice") != std::string::npos
		|| b.find("road") != std::string::npos || b.find("path") != std::string::npos
		|| b.find("brick") != std::string::npos || b.find("wood") != std::string::npos
		|| b.find("tile") != std::string::npos || b.find("bridge") != std::string::npos
		|| b.find("deck") != std::string::npos || b.find("pier") != std::string::npos
		|| b.find("plank") != std::string::npos || b.find("floor") != std::string::npos;
}

// Painted grass splat tiles.
static bool GrassTileNameIsCoreGrassDX11(const std::string& terrainLowerNorm)
{
	const std::string b = GrassBasenameDX11(terrainLowerNorm);
	if (b.empty() || GrassTileNameIsBlockedDX11(terrainLowerNorm))
		return false;
	return b.find("grass") != std::string::npos || b.find("meadow") != std::string::npos;
}

// Only painted grass tiles (grass*/meadow*). field* is dirt/sand on this map — not green.
static bool GrassTileNameIsGrassDX11(const std::string& terrainLowerNorm)
{
	return GrassTileNameIsCoreGrassDX11(terrainLowerNorm);
}

static std::map<std::string, std::vector<GrassTexRuleDX11> >::const_iterator
FindGrassConfigDX11(const std::string& mapName)
{
	const std::string lower = GrassToLowerDX11(mapName);
	std::map<std::string, std::vector<GrassTexRuleDX11> >::const_iterator it = s_grassConfigDX11.find(lower);
	if (it != s_grassConfigDX11.end())
		return it;
	const std::string base = GrassBasenameDX11(lower);
	it = s_grassConfigDX11.find(base);
	if (it != s_grassConfigDX11.end())
		return it;
	for (it = s_grassConfigDX11.begin(); it != s_grassConfigDX11.end(); ++it)
	{
		if (GrassBasenameDX11(it->first) == base)
			return it;
	}
	return s_grassConfigDX11.end();
}

static float GrassTerrainYDX11(float wy)
{
	return (wy < 0.0f) ? -wy : wy;
}

static void LoadGrassConfigOnceDX11()
{
	if (s_grassConfigLoadedDX11)
		return;
	s_grassConfigLoadedDX11 = true;
	s_grassConfigDX11.clear();

	const char* c_szGrassInfoFile = "locale/common/grassinfo.txt";
	CMappedFile kFile;
	const void* pvData = NULL;
	DWORD dwSize = 0;
	static std::vector<char> s_grassInfoDisk;

	// Pack first (source: tools/FoxFSArchiver/source/locale/common/grassinfo.txt).
	// Disk fallback only from FoxFS source — never client-test/locale (not a pack path).
	auto tryDisk = [&](const char* path) -> bool {
		FILE* fpDisk = fopen(path, "rb");
		if (!fpDisk)
			return false;
		fseek(fpDisk, 0, SEEK_END);
		long nSize = ftell(fpDisk);
		fseek(fpDisk, 0, SEEK_SET);
		if (nSize <= 0)
		{
			fclose(fpDisk);
			return false;
		}
		s_grassInfoDisk.resize((size_t)nSize);
		fread(&s_grassInfoDisk[0], 1, (size_t)nSize, fpDisk);
		fclose(fpDisk);
		pvData = &s_grassInfoDisk[0];
		dwSize = (DWORD)nSize;
		return true;
	};

	bool loaded = false;
	if (CEterPackManager::Instance().Get(kFile, c_szGrassInfoFile, &pvData, __FUNCTION__) && pvData && kFile.Size())
	{
		dwSize = kFile.Size();
		loaded = true;
	}
	if (!loaded)
	{
		loaded = tryDisk("tools/FoxFSArchiver/source/locale/common/grassinfo.txt")
			|| tryDisk("../tools/FoxFSArchiver/source/locale/common/grassinfo.txt");
	}
	if (!loaded)
		return;

	CMemoryTextFileLoader kTextFileLoader;
	kTextFileLoader.Bind(dwSize, pvData);

	std::string curMap;
	for (DWORD i = 0; i < kTextFileLoader.GetLineCount(); ++i)
	{
		std::string s = kTextFileLoader.GetLineString(i);
		GrassTrimDX11(s);
		if (s.empty() || s[0] == '#')
			continue;
		if (s.find('\t') == std::string::npos)
		{
			curMap = GrassToLowerDX11(s);
			continue;
		}

		CTokenVector kTokens;
		if (!kTextFileLoader.SplitLineByTab(i, &kTokens))
			continue;
		if (curMap.empty() || kTokens.size() < 2)
			continue;

		std::string terrainTex = kTokens[0];
		GrassTrimDX11(terrainTex);
		if (terrainTex.empty())
			continue;

		GrassTexRuleDX11 rule;
		rule.terrainTex = GrassNormalizePathDX11(terrainTex);
		const size_t maxGrassCols = min(kTokens.size(), (size_t)1 + GRASS_MAX_TEX_PER_TERRAIN_DX11);
		for (size_t t = 1; t < maxGrassCols; ++t)
		{
			std::string grassPath = kTokens[t];
			GrassTrimDX11(grassPath);
			if (!grassPath.empty())
				rule.grassTexPaths.push_back(GrassFixPathSlashesDX11(grassPath));
		}
		if (rule.grassTexPaths.empty())
			continue;
		s_grassConfigDX11[curMap].push_back(rule);
	}

	auto itBlue = s_grassConfigDX11.find("aet2_map1_blue");
	if (itBlue != s_grassConfigDX11.end())
	{
		if (s_grassConfigDX11.find("aet2_map1_red") == s_grassConfigDX11.end())
			s_grassConfigDX11["aet2_map1_red"] = itBlue->second;
		if (s_grassConfigDX11.find("aet2_map1_yellow") == s_grassConfigDX11.end())
			s_grassConfigDX11["aet2_map1_yellow"] = itBlue->second;
	}
}

bool CMapOutdoor::IsGrassMapConfigured(const std::string& strMapName)
{
	LoadGrassConfigOnceDX11();
	return FindGrassConfigDX11(strMapName) != s_grassConfigDX11.end();
}

void CMapOutdoor::RefreshGrassPlacement()
{
	// Keep the last carpet on screen while the new disc builds. Clearing
	// matrices here wiped every blade for many frames on each slider tick
	// ("nu e in timp real" + hitch + "3 fire").
	Frustum::Instance().lastGrassPosition = Vector3(FLT_MAX, FLT_MAX, FLT_MAX);
	s_bGrassInitializedDX11 = false;
	s_grassGpuDirty = true;
	s_grassRefillLeft = 0;
	s_grassPendingMats.clear(); ++s_grassPendingSerial;
	s_grassPendingTex.clear();
	s_grassBuildActive = false;
	s_grassRing = 0;
	s_grassRingCursor = 0;
	s_grassBuildPass = 0;
}

bool CMapOutdoor::IsGrassBuildInProgress()
{
	return s_grassBuildActive;
}

void CMapOutdoor::ReleaseGrass()
{
	SAFE_RELEASE(m_pGrassInstanceSRV);
	SAFE_RELEASE(m_pGrassInstanceBuffer);
	SAFE_RELEASE(m_pGrassVertexBuffer);
	SAFE_RELEASE(m_pGrassIndexBuffer);
	m_uGrassInstanceCapacity = 0;
	Frustum::Instance().grassTexturesInitialized = false;
	Frustum::Instance().grassMatrices.clear();
	Frustum::Instance().grassMatrixTypes.clear();
	Frustum::Instance().grassMatrixTextures.clear();
	Frustum::Instance().lastGrassPosition = Vector3(FLT_MAX, FLT_MAX, FLT_MAX);
	s_bGrassInitializedDX11 = false;
	s_grassGpuDirty = true;
	s_grassRefillLeft = 0;
	s_grassResident.clear();
	s_grassPendingMats.clear(); ++s_grassPendingSerial;
	s_grassPendingTex.clear();
	s_grassBuildActive = false;
	s_grassRing = 0;
	s_grassRingCursor = 0;
	s_grassBuildPass = 0;
#if ATH64_GRASS_STREAM_ON
	GrassStreamRelease();
	GrassTileAvgColorReset();
#endif
#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
	GrassCullRelease();
#endif
	ClearGrassTextureCacheDX11();
	ResetGrassFallbackTextureDX11();
}

static bool EnsureGrassDX11Buffers(ID3D11Device* pDevice,
	ID3D11Buffer*& pVB, ID3D11Buffer*& pIB, ID3D11Buffer*& pInst, ID3D11ShaderResourceView*& pSRV, UINT& cap)
{
	// Reference look: thick bushy clump cards (full grass_map UV), knee-tall,
	// crossed so the carpet reads solid from every angle — not thin cropped blades.
	float h01 = Frustum::Instance().fGrassHeightScale;
	if (h01 < 0.0f) h01 = 0.0f;
	if (h01 > 1.0f) h01 = 1.0f;
	const float width = 95.0f + h01 * 45.0f;   // 95 .. 140
	const float height = 105.0f + h01 * 75.0f; // 105 .. 180
#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
	const int kMeshRev = 102; // v133 blade tuft, blades in rank order (24 thin blades x 3 segments)
#else
	const int kMeshRev = 9; // back to the original full-UV cross clumps
#endif
	static float s_cachedW = 0.0f;
	static float s_cachedH = 0.0f;
	static int s_cachedRev = 0;
	if (pVB && (s_cachedW != width || s_cachedH != height || s_cachedRev != kMeshRev))
	{
		SAFE_RELEASE(pSRV);
		SAFE_RELEASE(pInst);
		SAFE_RELEASE(pIB);
		SAFE_RELEASE(pVB);
		cap = 0;
		s_grassGpuDirty = true;
	}
	if (pInst && cap != GRASS_GPU_BUFFER_CAP)
	{
		SAFE_RELEASE(pSRV);
		SAFE_RELEASE(pInst);
		cap = 0;
	}
	if (pVB && pIB && pInst && pSRV)
		return true;
	s_cachedW = width;
	s_cachedH = height;
	s_cachedRev = kMeshRev;
	struct GrassVtx { float x, y, z, u, v; };
#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
	// Tuft of blades: roots on a sunflower spiral inside the unit disc (even
	// spread, no clumping); blade rank is a stride permutation so the LOD drop
	// (rank > keep in the VS) removes blades evenly across the tuft.
	std::vector<GrassVtx> bladeVerts;
	std::vector<WORD> bladeIdx;
	bladeVerts.reserve(GRASS_BLADES_PER_TUFT * GRASS_BLADE_VERTS);
	bladeIdx.reserve(GRASS_BLADE_INDEX_COUNT);
	// v133: blades are emitted in rank order, so the first N blades of the index
	// buffer are exactly the N the VS keeps (rank <= keep): the GPU cull draws
	// distant tufts with 16 / 8 blades instead of shading 24 and hiding most.
	for (int q = 0; q < GRASS_BLADES_PER_TUFT; ++q)
	{
		int b = 0;
		while (b < GRASS_BLADES_PER_TUFT - 1 && ((b * 5) % GRASS_BLADES_PER_TUFT) != q)
			++b;
		const float r = sqrtf(((float)b + 0.5f) / (float)GRASS_BLADES_PER_TUFT);
		const float a = (float)b * 2.39996323f;
		const float ox = r * cosf(a);
		const float oy = r * sinf(a);
		const float rank = ((float)((b * 5) % GRASS_BLADES_PER_TUFT) + 0.5f) / (float)GRASS_BLADES_PER_TUFT;
		const WORD base = (WORD)bladeVerts.size();
		for (int sgm = 0; sgm < GRASS_BLADE_SEGS; ++sgm)
		{
			const float t = (float)sgm / (float)GRASS_BLADE_SEGS;
			bladeVerts.push_back({ ox, oy, rank, -1.0f, t });
			bladeVerts.push_back({ ox, oy, rank,  1.0f, t });
		}
		bladeVerts.push_back({ ox, oy, rank, 0.0f, 1.0f }); // tip
		for (int sgm = 0; sgm < GRASS_BLADE_SEGS; ++sgm)
		{
			const WORD l0 = (WORD)(base + sgm * 2);
			const WORD r0 = (WORD)(l0 + 1);
			if (sgm < GRASS_BLADE_SEGS - 1)
			{
				const WORD l1 = (WORD)(l0 + 2);
				const WORD r1 = (WORD)(l0 + 3);
				bladeIdx.push_back(l0); bladeIdx.push_back(r0); bladeIdx.push_back(l1);
				bladeIdx.push_back(l1); bladeIdx.push_back(r0); bladeIdx.push_back(r1);
			}
			else
			{
				const WORD tip = (WORD)(l0 + 2);
				bladeIdx.push_back(l0); bladeIdx.push_back(r0); bladeIdx.push_back(tip);
			}
		}
	}
	const void* pMeshVerts = bladeVerts.data();
	const UINT meshVertBytes = (UINT)(bladeVerts.size() * sizeof(GrassVtx));
	const void* pMeshIdx = bladeIdx.data();
	const UINT meshIdxBytes = (UINT)(bladeIdx.size() * sizeof(WORD));
	(void)width;
	(void)height;
#else
	// Classic Metin2 cross (+) — 2 cards, full texture (clump already has thickness).
	GrassVtx grassVertices[GRASS_MESH_CARDS * 4];
	WORD grassIndices[GRASS_MESH_INDEX_COUNT];
	{
		const float kAngles[GRASS_MESH_CARDS] = { 0.0f, 1.5707963f }; // 0°, 90°
		int vi = 0;
		int ii = 0;
		for (int c = 0; c < GRASS_MESH_CARDS; ++c)
		{
			const float ca = cosf(kAngles[c]);
			const float sa = sinf(kAngles[c]);
			const float px = -sa;
			const float py = ca;
			const float u0 = 0.0f;
			const float u1 = 1.0f;
			grassVertices[vi + 0] = { -width * px, -width * py, 0.0f, u0, 1.0f };
			grassVertices[vi + 1] = {  width * px,  width * py, 0.0f, u1, 1.0f };
			grassVertices[vi + 2] = { -width * px, -width * py, height, u0, 0.0f };
			grassVertices[vi + 3] = {  width * px,  width * py, height, u1, 0.0f };
			grassIndices[ii + 0] = (WORD)(vi + 0);
			grassIndices[ii + 1] = (WORD)(vi + 1);
			grassIndices[ii + 2] = (WORD)(vi + 2);
			grassIndices[ii + 3] = (WORD)(vi + 2);
			grassIndices[ii + 4] = (WORD)(vi + 1);
			grassIndices[ii + 5] = (WORD)(vi + 3);
			vi += 4;
			ii += 6;
		}
	}

	const void* pMeshVerts = grassVertices;
	const UINT meshVertBytes = (UINT)sizeof(grassVertices);
	const void* pMeshIdx = grassIndices;
	const UINT meshIdxBytes = (UINT)sizeof(grassIndices);
#endif

	D3D11_BUFFER_DESC vbDesc = {};
	vbDesc.ByteWidth = meshVertBytes;
	vbDesc.Usage = D3D11_USAGE_IMMUTABLE;
	vbDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	D3D11_SUBRESOURCE_DATA vbData = { pMeshVerts, 0, 0 };
	if (FAILED(pDevice->CreateBuffer(&vbDesc, &vbData, &pVB)))
		return false;

	D3D11_BUFFER_DESC ibDesc = {};
	ibDesc.ByteWidth = meshIdxBytes;
	ibDesc.Usage = D3D11_USAGE_IMMUTABLE;
	ibDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;
	D3D11_SUBRESOURCE_DATA ibData = { pMeshIdx, 0, 0 };
	if (FAILED(pDevice->CreateBuffer(&ibDesc, &ibData, &pIB)))
		return false;

	cap = GRASS_GPU_BUFFER_CAP;
	D3D11_BUFFER_DESC instDesc = {};
	instDesc.ByteWidth = GRASS_GPU_BUFFER_CAP * sizeof(Matrix);
	instDesc.Usage = D3D11_USAGE_DYNAMIC;
	instDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	instDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	instDesc.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
	instDesc.StructureByteStride = sizeof(Matrix);
	if (FAILED(pDevice->CreateBuffer(&instDesc, NULL, &pInst)))
		return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = DXGI_FORMAT_UNKNOWN;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_BUFFER;
	srvDesc.Buffer.FirstElement = 0;
	srvDesc.Buffer.NumElements = GRASS_GPU_BUFFER_CAP;
	if (FAILED(pDevice->CreateShaderResourceView(pInst, &srvDesc, &pSRV)))
		return false;

	return true;
}

void CMapOutdoor::RenderGrass()
{
#ifndef ENABLE_GRASS_INSTANCED_BATCH
	return;
#else
#ifdef AET2_CUSTOM_VEGETATION
	if (!CVegetationGrass::IsEnabled())
	{
		SGrassGpuFrame dbgSkip{};
		strncpy_s(dbgSkip.skip, "vegetation grass disabled", _TRUNCATE);
		GrassGpuDebugFrame() = dbgSkip;
		return;
	}
#endif
	SGrassGpuFrame dbg;
	memset(&dbg, 0, sizeof(dbg));
	dbg.instCap = (unsigned)GRASS_GPU_BUFFER_CAP;
	dbg.renderGrass = Frustum::Instance().renderGrass;
	dbg.graphicsLevel = Frustum::Instance().graphicsLevel;
	dbg.nearRadius = 2800.0f;

	if (!ms_pDevice || !ms_pContext || !SHADERMANAGER.IsInitialized())
	{
		strncpy_s(dbg.skip, "no device / shader manager", _TRUNCATE);
		GrassGpuDebugFrame() = dbg;
		return;
	}
	if (Frustum::Instance().renderGrass != 1)
	{
		strncpy_s(dbg.skip, "Iarba OFF", _TRUNCATE);
		GrassGpuDebugFrame() = dbg;
		{
			static DWORD s_dwLastSkipLog = 0;
			const DWORD dwNow = ELTimer_GetMSec();
			if (dwNow - s_dwLastSkipLog >= 3000)
			{
				s_dwLastSkipLog = dwNow;
				TraceError("RenderGrass SKIP: renderGrass=%d gfx=%d mapGrass=%d dens=%.2f rad=%.0f",
					Frustum::Instance().renderGrass, Frustum::Instance().graphicsLevel,
					Frustum::Instance().mapWithGrass ? 1 : 0,
					Frustum::Instance().fGrassDensity, Frustum::Instance().fGrassViewRadius);
			}
		}
		return;
	}
	// High can keep grass while graphicsLevel briefly drifts after logout.

	static int s_grassLogicRev = 0;
	if (s_grassLogicRev != 39)
	{
		s_grassLogicRev = 39; // smooth walk: small grass budget
		s_grassConfigLoadedDX11 = false;
		s_bGrassInitializedDX11 = false;
		SAFE_RELEASE(m_pGrassInstanceSRV);
		SAFE_RELEASE(m_pGrassInstanceBuffer);
		SAFE_RELEASE(m_pGrassIndexBuffer);
		SAFE_RELEASE(m_pGrassVertexBuffer);
		m_uGrassInstanceCapacity = 0;
		Frustum::Instance().grassMatrices.clear();
		Frustum::Instance().grassMatrixTypes.clear();
		Frustum::Instance().grassMatrixTextures.clear();
		Frustum::Instance().lastGrassPosition = Vector3(FLT_MAX, FLT_MAX, FLT_MAX);
		s_grassGpuDirty = true;
		s_grassRefillLeft = 0;
		s_grassResident.clear();
		s_grassPendingMats.clear(); ++s_grassPendingSerial;
		s_grassPendingTex.clear();
		s_grassBuildActive = false;
		s_grassRing = 0;
		s_grassRingCursor = 0;
	}

	LoadGrassConfigOnceDX11();
	if (!EnsureGrassDX11Buffers(ms_pDevice, m_pGrassVertexBuffer, m_pGrassIndexBuffer, m_pGrassInstanceBuffer, m_pGrassInstanceSRV, m_uGrassInstanceCapacity))
	{
		strncpy_s(dbg.skip, "grass buffers failed", _TRUNCATE);
		GrassGpuDebugFrame() = dbg;
		return;
	}

	Vector3 grassPosition = Frustum::Instance().characterPosition;
	// Slider is 2000..25600. A hard 9000 cap made everything above ~30% look identical.
	const float radiusCfg = Frustum::Instance().fGrassViewRadius;
	float radius = radiusCfg;
	if (radius < 2000.0f) radius = 2000.0f;
	if (radius > 25600.0f) radius = 25600.0f;
	const float density = Frustum::Instance().fGrassDensity;
	float dens = density;
	if (dens < 0.0f) dens = 0.0f;
	if (dens > 1.0f) dens = 1.0f;
	// Distansa slider is the real plant radius. The old camH*2.15 lens crushed
	// that to ~1500–4000 so raising Distansa past the minimum looked identical
	// ("iarba doar langa mine"). Fade still tightens when the camera is high.
	// Never crush Distansa — camera-lens fade made the carpet retreat behind
	// the player ("apare cand ma duc / dispare cand plec").
	float plantRadius = radius;
#if ATH64_GRASS_STREAM_ON
	// v126: the Distanta slider (2000..25600) really sets the blade carpet
	// radius now: 25 m .. 90 m. (Before: floored to 140 m and then capped to
	// 70 m, so the slider did nothing.)
	// v133: the Distanta slider sets the DENSE disc (25 m .. 60 m); past it a
	// thinned far field always reaches 180 m, so there are blades out to the
	// horizon instead of bare terrain (wider tufts, see grassFarDense below).
	const float grassDenseRadius = 2500.0f + (radius - 2000.0f) * ((6000.0f - 2500.0f) / (25600.0f - 2000.0f));
	plantRadius = 18000.0f;
#else
	if (Frustum::Instance().graphicsLevel >= 2 && plantRadius < 14000.0f)
		plantRadius = 14000.0f;
#endif
#if defined(ENABLE_GRASS_DISTANCE_TAPER) && ENABLE_GRASS_DISTANCE_TAPER
	// Soft far-field grass taper under dense packs (keep carpet, cut outer fill).
	{
#ifndef PC_CROWD_EXTREME_ALIVE
#define PC_CROWD_EXTREME_ALIVE 200
#endif
		const DWORD alive = CPythonCharacterManager::Instance().GetAliveCharacterCount();
		if (alive >= (DWORD)PC_CROWD_EXTREME_ALIVE && dens > 0.40f)
		{
			dens *= 0.82f;
			if (plantRadius > 8000.0f)
				plantRadius *= 0.90f;
		}
	}
#endif
#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
	// v124: blade meadow spends the whole instance budget on a nearer disc
	// (blades past ~70 m are a few pixels; far ring is thinned in the VS) so
	// the carpet is dense instead of a sparse wide field.
#if !ATH64_GRASS_STREAM_ON
	if (plantRadius > 7000.0f)
		plantRadius = 7000.0f;
#endif
#endif
	const float fadeEnd = plantRadius;
	const float fadeStart = plantRadius * 0.92f;
	const float visibleRadius = plantRadius;
	// Density packs the near disc; Distansa stretches cell size. Keep enough
	// cells that 50–100% dens is obviously denser without filling 32k again.
	// Near carpet stays dense; Distansa stretches the disc (wide FOV like reference).
#if ATH64_GRASS_STREAM_ON
	// v126: Densitate sets the tuft spacing directly (90u sparse .. 38u dense);
	// a wide Distanta can only stretch it as far as the instance budget allows
	// (~46k main tufts) and the tuft cache (disc <= 126 cells).
	// v133: dense disc up to grassFarDense (45 m), a thinned far field past it
	// (keep ~ (near/d)^2, tufts widened to keep the ground covered). The cell
	// must leave room for both inside the instance budget.
	const float cellsTarget = 100000.0f;
	const float grassFarDense = min(plantRadius, grassDenseRadius);
	const float grassFarLog = (plantRadius > grassFarDense + 1.0f) ? logf(plantRadius / grassFarDense) : 0.0f;
	float cell = 90.0f + (38.0f - 90.0f) * dens;
	// near disc (with the 0.55 extra pass ~1.3 tufts / cell) <= 65% of the budget
	const float cellMin = max(grassFarDense * sqrtf(3.14159265f * 1.3f / (cellsTarget * 0.65f)), grassFarDense / 125.0f);
	if (cell < cellMin) cell = cellMin;
	const float cellMax = 130.0f;
#elif defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
	const float cellsTarget = 20000.0f + dens * 26000.0f; // 20000 .. 46000 tufts
	float cell = plantRadius * sqrtf(3.14159265f / cellsTarget);
	const float cellMin = 36.0f;
	if (cell < cellMin) cell = cellMin;
	const float cellMax = 85.0f;
#else
	const float cellsTarget = 9000.0f + dens * 28000.0f; // 9000 .. 37000
	float cell = plantRadius * sqrtf(3.14159265f / cellsTarget);
	const float cellMin = max(20.0f, plantRadius / 180.0f);
	if (cell < cellMin) cell = cellMin;
	// Cap rises with radius so far field still gets blades without 100k instances.
	const float cellMax = min(160.0f, 70.0f + plantRadius * 0.0045f);
#endif
	if (cell > cellMax) cell = cellMax;
#if ATH64_GRASS_STREAM_ON
	// v133: share of far cells kept so near disc + far field fit cellsTarget.
	float grassFarK = 1.0f;
	{
		const float perCell = 3.14159265f * grassFarDense * grassFarDense / (cell * cell);
		const float nearCount = perCell * 1.3f;
		const float farUnit = 2.0f * perCell * grassFarLog;
		if (farUnit > 1.0f)
			grassFarK = max(0.05f, min(1.0f, (cellsTarget - nearCount) / farUnit));
	}
#endif
	const float passMul = (dens > 0.30f) ? 1.70f : 1.30f;
	size_t maxGrassInstances = (size_t)(cellsTarget * passMul);
	if (maxGrassInstances < 8000)
		maxGrassInstances = 8000;
	if (maxGrassInstances > (size_t)GRASS_GPU_BUFFER_CAP)
		maxGrassInstances = (size_t)GRASS_GPU_BUFFER_CAP;
#if ATH64_GRASS_STREAM_ON
	maxGrassInstances = (size_t)GRASS_GPU_BUFFER_CAP - 4096; // room for the sinking carry-over
#endif
	const float grassHeight = 6.0f;

	std::string grassMapName = GetName();
	if (grassMapName.empty())
		grassMapName = Frustum::Instance().currentMapNameSave;
	else
		Frustum::Instance().currentMapNameSave = grassMapName;
	const std::string grassMapLower = GrassToLowerDX11(grassMapName);
	std::map<std::string, std::vector<GrassTexRuleDX11> >::const_iterator itCfg = FindGrassConfigDX11(grassMapName);
	const bool bMapInConfig = (itCfg != s_grassConfigDX11.end());

	dbg.density = density;
	dbg.radius = visibleRadius;
	dbg.nearRadius = visibleRadius;
	dbg.maxStored = (unsigned)maxGrassInstances;
	dbg.mapInConfig = bMapInConfig ? 1 : 0;
	strncpy_s(dbg.mapName, grassMapLower.c_str(), _TRUNCATE);

	// ONE texture → one DrawIndexedInstanced. Placement is 1 tile lookup (no 5-tap).
	CGraphicTexture* batchTexture = nullptr;
	auto PickGrassBatchTex = [&batchTexture](float /*wx*/, float /*wy*/, int /*blade*/) -> CGraphicTexture* {
		if (!batchTexture)
			batchTexture = GetOrLoadGrassTextureDX11("sound/grass/grass_map1_1.dds");
		return batchTexture;
	};

	// 0 ok, 1 water, 2 block, 3 no terrain tex, 4 not green/hard edge, 5 no rule, 6 tex load, 7 no map config, 8 thinned
	signed char tileClass[256];
	memset(tileClass, -1, sizeof(tileClass));
	auto GetGrassPlacement = [this, dens, &PickGrassBatchTex, &tileClass](float wx, float wy, int cellX, int cellY, int blade, CGraphicTexture** ppTex) -> int {
		if (ppTex)
			*ppTex = NULL;
		const float ty = GrassTerrainYDX11(wy);

		// Tile class cache: the old path built + lower-cased + pattern-matched a
		// std::string for EVERY cell (thousands per frame). Terrain tiles index a
		// texture set of <=256 entries, so classify each tile index once.
		// -1 = unknown, 0 = not grass / blocked, 1 = grass.
		{
			// Same rounding as PR_FLOAT_TO_INT (lrintf) without its asm temporaries.
			const int iX = (int)lrintf(wx);
			const int iY = (int)lrintf(ty);
			if (iX < 0 || iY < 0 || iX > m_sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE
				|| iY > m_sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE)
				return 3;
			const WORD wTX = (WORD)(iX / CTerrainImpl::TERRAIN_XSIZE);
			const WORD wTY = (WORD)(iY / CTerrainImpl::TERRAIN_YSIZE);
			BYTE byTerrainNum;
			if (!GetTerrainNumFromCoord(wTX, wTY, &byTerrainNum))
				return 3;
			CTerrain* pTerrain;
			if (!GetTerrainPointer(byTerrainNum, &pTerrain))
				return 3;
			const WORD wLX = (WORD)((iX - wTX * CTerrainImpl::TERRAIN_XSIZE) / (CTerrainImpl::HALF_CELLSCALE));
			const WORD wLY = (WORD)((iY - wTY * CTerrainImpl::TERRAIN_YSIZE) / (CTerrainImpl::HALF_CELLSCALE));
			BYTE byTile;
			if (!pTerrain->GetTileNum(wLX, wLY, &byTile))
				return 3;
			CTextureSet* pSet = CTerrainImpl::GetTextureSet();
			if (!pSet || byTile >= pSet->GetTextureCount())
				return 3;
			signed char& rClass = tileClass[byTile];
			if (rClass < 0)
			{
				const std::string texLower = GrassNormalizePathDX11(pSet->GetTexture(byTile).stFilename);
				rClass = (!GrassTileNameIsBlockedDX11(texLower) && GrassTileNameIsGrassDX11(texLower)) ? 1 : 0;
			}
			if (rClass == 0)
				return 4;
		}
		if (isAttrOn(wx, ty, CTerrainImpl::ATTRIBUTE_WATER))
			return 1;
		if (isAttrOn(wx, ty, CTerrainImpl::ATTRIBUTE_BLOCK))
			return 2;
		const float densityKeep = 0.90f + 0.10f * dens;
		if (GrassCell01(cellX, cellY, blade + 17) > densityKeep)
			return 8;

		CGraphicTexture* pGrassTex = PickGrassBatchTex(wx, wy, blade);
		if (!pGrassTex)
			return 6;
		if (ppTex)
			*ppTex = pGrassTex;
		return 0;
	};

#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
	// v121: tile lookup for blade edge / colour (same math as GetGrassPlacement).
	// Returns 1 grass tile, 0 other tile, -1 no terrain; outputs the tile SRV.
	auto GrassTileAt = [this, &tileClass](float wx, float wy, ID3D11ShaderResourceView** ppSRV) -> int {
		if (ppSRV)
			*ppSRV = nullptr;
		const float ty = GrassTerrainYDX11(wy);
		const int iX = (int)lrintf(wx);
		const int iY = (int)lrintf(ty);
		if (iX < 0 || iY < 0 || iX > m_sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE
			|| iY > m_sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE)
			return -1;
		const WORD wTX = (WORD)(iX / CTerrainImpl::TERRAIN_XSIZE);
		const WORD wTY = (WORD)(iY / CTerrainImpl::TERRAIN_YSIZE);
		BYTE byTerrainNum;
		if (!GetTerrainNumFromCoord(wTX, wTY, &byTerrainNum))
			return -1;
		CTerrain* pTerrain;
		if (!GetTerrainPointer(byTerrainNum, &pTerrain))
			return -1;
		const WORD wLX = (WORD)((iX - wTX * CTerrainImpl::TERRAIN_XSIZE) / (CTerrainImpl::HALF_CELLSCALE));
		const WORD wLY = (WORD)((iY - wTY * CTerrainImpl::TERRAIN_YSIZE) / (CTerrainImpl::HALF_CELLSCALE));
		BYTE byTile;
		if (!pTerrain->GetTileNum(wLX, wLY, &byTile))
			return -1;
		CTextureSet* pSet = CTerrainImpl::GetTextureSet();
		if (!pSet || byTile >= pSet->GetTextureCount())
			return -1;
		if (ppSRV)
			*ppSRV = pSet->GetTexture(byTile).pd3dTexture;
		signed char& rClass = tileClass[byTile];
		if (rClass < 0)
		{
			const std::string texLower = GrassNormalizePathDX11(pSet->GetTexture(byTile).stFilename);
			rClass = (!GrassTileNameIsBlockedDX11(texLower) && GrassTileNameIsGrassDX11(texLower)) ? 1 : 0;
		}
		return rClass;
	};
	float h01Blade = Frustum::Instance().fGrassHeightScale;
	if (h01Blade < 0.0f) h01Blade = 0.0f;
	if (h01Blade > 1.0f) h01Blade = 1.0f;
#endif
	static unsigned s_placeAttempts = 0;
	static unsigned s_placeKeep = 0;
	static unsigned s_placeFar = 0;
	static unsigned s_placeWater = 0;
	static unsigned s_placeBlock = 0;
	static unsigned s_placeNoTerrain = 0;
	static unsigned s_placeNotGrass = 0;
	static unsigned s_placeNoRule = 0;
	static unsigned s_placeNoConfig = 0;
	static unsigned s_placeNoGpuTex = 0;
	static float s_lastRefillMs = 0.f;

	Vector3 grasDistance = grassPosition - Frustum::Instance().lastGrassPosition;
	const bool bEmpty = Frustum::Instance().grassMatrices.empty();
	static DWORD s_dwLastEmptyPlace = 0;
	const DWORD dwPlaceNow = ELTimer_GetMSec();
	// A completed build that placed ZERO blades on loaded terrain (map/area
	// without grass tiles) latches here. Before, the empty result re-armed the
	// bootstrap, so every frame re-scanned with the 2 ms empty-carpet budget:
	// High on grass-less maps paid ~1.7 ms CPU per frame for 0 draws.
	// Re-scan only after walking fRefillDist, a map change, or lens/cell change.
	static bool s_bGrassEmptyLatched = false;
	static Vector3 s_vGrassEmptyPos(0.0f, 0.0f, 0.0f);
	static std::string s_strGrassEmptyMap;
	if (s_bGrassEmptyLatched)
	{
		const Vector3 dEmpty = grassPosition - s_vGrassEmptyPos;
		const float fEmptyMove = min(visibleRadius * 0.30f, 4500.0f);
		if (!bEmpty || s_strGrassEmptyMap != grassMapLower
			|| Vec3LengthSq(&dEmpty) > fEmptyMove * fEmptyMove)
			s_bGrassEmptyLatched = false;
	}
	const bool bRetryEmpty = bEmpty && !s_grassBuildActive && !s_bGrassEmptyLatched
		&& (dwPlaceNow - s_dwLastEmptyPlace >= 400);
	const bool bNeedBootstrap = !s_bGrassInitializedDX11 && bEmpty && !s_grassBuildActive
		&& !s_bGrassEmptyLatched;
	// Start the next carpet well before the old one runs out (was 55% / 75 m:
	// with a multi-second fill the player reached bare ground first). The fill
	// is time-budgeted below, so an earlier start does not cost more per frame.
#if ATH64_GRASS_STREAM_ON
	// v125: re-plants copy the cached cells and only compute the new crescent,
	// so they are short: start one every ~10 m instead of ~21 m. The carpet
	// edge in front of the player then never comes near the camera view.
	const float fRefillDist = min(visibleRadius * 0.10f, 700.0f); // v125c: ~7 m
#else
	const float fRefillDist = min(visibleRadius * 0.30f, 4500.0f);
#endif
	// Cells that failed only because their terrain was not streamed in yet
	// (code 3) are retried by a quick re-plant instead of waiting for the next
	// 45 m walk — that was the "empty patch, grass pops 5-6 s later".
	static DWORD s_dwGrassRetryNoTerrainAt = 0;
	static int s_iGrassNoTerrainRetries = 0; // map edge = permanent "no terrain": cap retries
	const bool bRetryNoTerrain = (s_dwGrassRetryNoTerrainAt != 0) && !s_grassBuildActive
		&& (dwPlaceNow >= s_dwGrassRetryNoTerrainAt);
	const bool bLensChanged = s_bGrassInitializedDX11
		&& fabsf(visibleRadius - s_grassBuildRadius) > max(500.0f, s_grassBuildRadius * 0.18f);
	const bool bCellChanged = s_bGrassInitializedDX11
		&& fabsf(cell - s_grassBuildCell) > max(8.0f, s_grassBuildCell * 0.20f);
	const float kGrassCell = cell;
	LARGE_INTEGER qPlace0, qPlace1;
	QueryPerformanceCounter(&qPlace0);

	// v125c: smoothed player velocity -> plant the next carpet where the player
	// will be when it goes live (build time + grow time ahead), capped.
	Vector3 grassBuildCenter = grassPosition;
	float fGrassSpeed = 0.0f;
#if ATH64_GRASS_STREAM_ON
	{
		static Vector3 s_vPrev(0.0f, 0.0f, 0.0f);
		static DWORD s_dwPrevMs = 0;
		const DWORD dwNowMs = ELTimer_GetMSec();
		if (s_dwPrevMs != 0)
		{
			const float dt = (float)(dwNowMs - s_dwPrevMs) * 0.001f;
			if (dt > 0.0005f && dt < 0.5f)
			{
				Vector3 vInst((grassPosition.x - s_vPrev.x) / dt, (grassPosition.y - s_vPrev.y) / dt, 0.0f);
				if (vInst.x * vInst.x + vInst.y * vInst.y > 6000.0f * 6000.0f)
					vInst = Vector3(0.0f, 0.0f, 0.0f); // warp / teleport
				const float k = min(dt * 4.0f, 1.0f);    // ~0.25 s smoothing
				s_vGrassVel.x += (vInst.x - s_vGrassVel.x) * k;
				s_vGrassVel.y += (vInst.y - s_vGrassVel.y) * k;
			}
			else if (dt >= 0.5f)
				s_vGrassVel = Vector3(0.0f, 0.0f, 0.0f);
		}
		s_vPrev = grassPosition;
		s_dwPrevMs = dwNowMs;
		fGrassSpeed = sqrtf(s_vGrassVel.x * s_vGrassVel.x + s_vGrassVel.y * s_vGrassVel.y);
		if (fGrassSpeed > 60.0f && !bEmpty)
		{
			const float tAhead = min(max(s_fGrassBuildSecAvg, 0.2f), 2.5f) + 0.30f;
			float lx = s_vGrassVel.x * tAhead;
			float ly = s_vGrassVel.y * tAhead;
			const float fMaxLead = visibleRadius * 0.30f;
			const float fLead = sqrtf(lx * lx + ly * ly);
			if (fLead > fMaxLead)
			{
				lx *= fMaxLead / fLead;
				ly *= fMaxLead / fLead;
			}
			grassBuildCenter.x += lx;
			grassBuildCenter.y += ly;
		}
	}
#endif

	// If the player walked far during a long fill, re-center pending without
	// touching the visible carpet (grassMatrices stays until atomic swap).
	if (s_grassBuildActive && !bEmpty)
	{
		Vector3 dRebuild = grassPosition - s_grassBuildPos;
		const float fReCenter = max(fRefillDist * 1.15f, visibleRadius * 0.50f);
		if (Vec3LengthSq(&dRebuild) > fReCenter * fReCenter)
		{
			s_grassPendingMats.clear(); ++s_grassPendingSerial;
			s_grassPendingTex.clear();
			s_grassBuildPos = grassBuildCenter;
			s_grassBuildRadius = visibleRadius;
			s_grassBuildCell = kGrassCell;
			s_grassOriginCX = (int)floorf(grassBuildCenter.x / kGrassCell);
			s_grassOriginCY = (int)floorf(grassBuildCenter.y / kGrassCell);
			s_grassMaxRing = (int)ceilf(visibleRadius / kGrassCell) + 1;
			s_grassRing = 0;
			s_grassRingCursor = 0;
			s_grassBuildPass = 0;
		}
	}

	if (!s_grassBuildActive && (bNeedBootstrap || bRetryEmpty || bLensChanged || bCellChanged || bRetryNoTerrain
		|| Vec3LengthSq(&grasDistance) > fRefillDist * fRefillDist))
	{
		if (!bRetryNoTerrain)
			s_iGrassNoTerrainRetries = 0;
		s_dwGrassRetryNoTerrainAt = 0;
		if (bRetryEmpty)
			s_dwLastEmptyPlace = dwPlaceNow;
		s_bGrassInitializedDX11 = true;

		s_grassBuildPos = grassBuildCenter;
#if ATH64_GRASS_STREAM_ON
		s_dwGrassBuildStartMs = ELTimer_GetMSec();
#endif
		s_grassBuildRadius = visibleRadius;
		s_grassBuildCell = kGrassCell;
		s_grassOriginCX = (int)floorf(grassBuildCenter.x / kGrassCell);
		s_grassOriginCY = (int)floorf(grassBuildCenter.y / kGrassCell);
		s_grassMaxRing = (int)ceilf(visibleRadius / kGrassCell) + 1;
		s_grassRing = 0;
		s_grassRingCursor = 0;
		s_grassBuildPass = 0;
		s_grassPendingMats.clear(); ++s_grassPendingSerial;
		s_grassPendingTex.clear();
		s_grassBuildActive = true;
		s_placeAttempts = 0;
		s_placeKeep = 0;
		s_placeFar = 0;
		s_placeWater = 0;
		s_placeBlock = 0;
		s_placeNoTerrain = 0;
		s_placeNotGrass = 0;
		s_placeNoRule = 0;
		s_placeNoConfig = 0;
		s_placeNoGpuTex = 0;
		// Do NOT move lastGrassPosition here — that made every finished fill
		// immediately re-trigger because the player had already walked on.
	}

	if (s_grassBuildActive)
	{
		dbg.didRefill = 1;
		// Soft fill — bootstrap after login needs a larger budget or plaza field
		// tiles starve the carpet for many seconds (syserr keep=3/160).
		// Time budget instead of a fixed 160 cells/frame (~58k cells → 2-6 s per
		// re-plant). 0.45 ms/frame normally, 2 ms while the carpet is empty;
		// never fewer than the old 160 cells.
		const bool bCarpetEmpty = Frustum::Instance().grassMatrices.empty();
		const int kCellBudgetMin = bCarpetEmpty ? 720 : 160;
		static LARGE_INTEGER s_qGrassFreq = {};
		if (s_qGrassFreq.QuadPart == 0)
			QueryPerformanceFrequency(&s_qGrassFreq);
		// v125c: a bit more per frame while moving fast so the carpet keeps up.
		const double dGrassBudgetMs = bCarpetEmpty ? 2.0 : ((fGrassSpeed > 400.0f) ? 0.70 : 0.45);
		const LONGLONG llBudgetTicks = (LONGLONG)(dGrassBudgetMs * 1e-3 * (double)s_qGrassFreq.QuadPart);
		const float radiusSq = s_grassBuildRadius * s_grassBuildRadius;
		const float cell = s_grassBuildCell > 1.0f ? s_grassBuildCell : kGrassCell;
#if ATH64_GRASS_STREAM_ON
		// v125: anything that changes what a cell grows drops the tuft cache.
		{
			static float s_tcCell = -1.0f;
			static float s_tcH01 = -1.0f;
			static float s_tcDens = -1.0f;
			static std::string s_tcMap;
			if (s_tcCell != cell || s_tcH01 != h01Blade || s_tcDens != dens || s_tcMap != grassMapLower)
			{
				if (s_tcMap != grassMapLower)
					GrassTileAvgColorReset(); // new map: terrain textures (SRV keys) change
				s_tcCell = cell;
				s_tcH01 = h01Blade;
				s_tcDens = dens;
				s_tcMap = grassMapLower;
				GrassTuftCacheInvalidate();
			}
		}
		// The disc must fit the toroidal cache without two cells sharing a slot.
		const bool bTuftCache = (2 * s_grassMaxRing + 1) <= (int)GRASS_TC_DIM;
		const float tuck = min(grassHeight, 6.0f);
		// One tuft (pass p) of cell (cx,cy) rooted at (ax,ay): the exact rows the
		// v124 path wrote. Returns the placement code (0 = tuft in 'out'), or -1
		// when the tile colour readback is still in flight (retry next frame).
		auto ComputeTuft = [&](int cx, int cy, int p, float ax, float ay,
			Matrix& out, CGraphicTexture*& outTex, bool& bCacheable) -> int
		{
			bCacheable = true;
			outTex = NULL;
			const int placeCode = GetGrassPlacement(ax, ay, cx, cy, p * 3, &outTex);
			if (placeCode != 0)
			{
				// Terrain not streamed in yet / texture load failure: retry later.
				if (placeCode == 3 || placeCode == 6)
					bCacheable = false;
				return placeCode;
			}
			// Row 2 source first: if the colour is not ready nothing else is done.
			ID3D11ShaderResourceView* pTileSRV = nullptr;
			float tileRgb[3] = { 0.0f, 0.0f, 0.0f };
			int rgbState = 0;
			if (GrassTileAt(ax, ay, &pTileSRV) >= 0)
				rgbState = GrassTileAvgColorAsync(ms_pDevice, ms_pContext, pTileSRV, tileRgb);
			if (rgbState < 0)
				return -1;
			const float fGroundHeight = GetHeight(ax, ay);
			MatrixTranslation(&out, ax, ay, fGroundHeight - tuck);
			// Row 0: terrain normal + edge factor (share of grass tiles around).
			const float dN = 30.0f;
			const float hx0 = GetHeight(ax - dN, ay);
			const float hx1 = GetHeight(ax + dN, ay);
			const float hy0 = GetHeight(ax, ay - dN);
			const float hy1 = GetHeight(ax, ay + dN);
			Vector3 nrm(hx0 - hx1, hy0 - hy1, 2.0f * dN);
			Vec3Normalize(&nrm, &nrm);
			const float eR = max(cell * 0.75f, 70.0f);
			int grassAround = 0;
			for (int k = 0; k < 8; ++k)
			{
				const float a = (float)k * 0.78539816f;
				const int t = GrassTileAt(ax + cosf(a) * eR, ay + sinf(a) * eR, nullptr);
				if (t == 1)
					++grassAround;
				else if (t < 0)
					bCacheable = false; // neighbour terrain not loaded (or map edge)
			}
			out._11 = nrm.x;
			out._12 = nrm.y;
			out._13 = nrm.z;
			out._14 = (float)grassAround / 8.0f;
			// Row 1: blade height / width / tuft radius / blade-mode flag.
			// v125d: tighter clumps (was cell*0.78 = one even carpet): blades stand
			// together in tufts with ground showing between them, like real grass.
			const float tuftR = min(max(cell * 0.70f, 22.0f), 100.0f); // v125e: 0.60 left too much bare ground
			const float widen = min(max(sqrtf(cell / 60.0f), 1.0f), 1.6f);
			// v125c: shorter, finer meadow (was 60..115 tall, 3.6..5.2 wide).
			// v125e: between v124 (too tall) and v125c (vanished from a high camera).
			// v126: Inaltime slider really drives it: 30 (0%) .. 110 (100%).
			out._21 = 30.0f + h01Blade * 80.0f;
			out._22 = (3.0f + h01Blade * 1.3f) * widen;
			out._23 = tuftR;
			out._24 = 1.0f;
			// Row 2: average colour of the terrain tile under the tuft.
			out._31 = tileRgb[0];
			out._32 = tileRgb[1];
			out._33 = tileRgb[2];
			out._34 = (rgbState > 0) ? 1.0f : 0.0f;
			return 0;
		};

		int done = 0;
		while (s_grassPendingMats.size() < maxGrassInstances)
		{
			if (done >= kCellBudgetMin && (done & 63) == 0)
			{
				LARGE_INTEGER qNow;
				QueryPerformanceCounter(&qNow);
				if (qNow.QuadPart - qPlace0.QuadPart >= llBudgetTicks)
					break;
			}
			if (s_grassRing > s_grassMaxRing)
				break;
			const int savedRing = s_grassRing;
			const int savedCursor = s_grassRingCursor;
			int cx = 0, cy = 0;
			if (!GrassRingCellAt(s_grassOriginCX, s_grassOriginCY, s_grassRing, s_grassRingCursor, cx, cy))
			{
				++s_grassRing;
				s_grassRingCursor = 0;
				continue;
			}
			++s_grassRingCursor;
			if (s_grassRingCursor >= GrassRingCount(s_grassRing))
			{
				++s_grassRing;
				s_grassRingCursor = 0;
			}
			++done;
			const float ccx = ((float)cx + 0.5f) * cell;
			const float ccy = ((float)cy + 0.5f) * cell;
			const float cdx = ccx - s_grassBuildPos.x;
			const float cdy = ccy - s_grassBuildPos.y;
			const float cellDistSq = cdx * cdx + cdy * cdy;
			if (cellDistSq > radiusSq)
			{
				++s_placeAttempts;
				++s_placeFar;
				continue;
			}
			const float cellDist = sqrtf(cellDistSq);
			const float dRatio = (s_grassBuildRadius > 1.0f) ? (cellDist / s_grassBuildRadius) : 0.0f;
			// Light far thin only past 70% (same as v124).
			if (dRatio > 0.70f)
			{
				const float t = (dRatio - 0.70f) / 0.30f;
				const float keepFar = 1.0f - t * 0.35f;
				if (GrassCell01(cx, cy, 91) > keepFar)
				{
					++s_placeAttempts;
					++s_placeFar;
					continue;
				}
			}
			// v133: far field past the dense disc: keep (near/d)^2 * farK of the
			// cells, widen the survivors by 1/sqrt(keep) (max 3x) so the meadow
			// still reads as one surface from the camera.
			float farWiden = 1.0f;
			if (cellDist > grassFarDense)
			{
				const float pKeep = grassFarK * (grassFarDense / cellDist) * (grassFarDense / cellDist);
				if (GrassCell01(cx, cy, 57) > pKeep)
				{
					++s_placeAttempts;
					++s_placeFar;
					continue;
				}
				farWiden = min(sqrtf(1.0f / max(pKeep, 0.01f)), 3.0f);
			}
			// The near extra tuft (old "pass 1", same salt and limits) is planted in
			// the same ring walk, so the buffer stays near-to-far without a sort.
			const int nPass = (dens > 0.20f && cellDist <= grassFarDense * 0.55f) ? 2 : 1;
			Matrix tm[2];
			CGraphicTexture* tt[2] = { NULL, NULL };
			int codes[2] = { -2, -2 }; // -2 = outside the disc after jitter
			float edgeN[2] = { 0.0f, 0.0f };
			bool bStall = false;
			SGrassTuftCache* pC = bTuftCache ? GrassTuftCacheSlot(cx, cy) : nullptr;
			for (int ps = 0; ps < nPass; ++ps)
			{
				const int salt = ps * 3;
				const float jx = GrassCell01(cx, cy, salt * 3 + 11) - 0.5f;
				const float jy = GrassCell01(cx, cy, salt * 3 + 29) - 0.5f;
				const float actualX = ccx + jx * cell * 0.40f;
				const float actualZ = ccy + jy * cell * 0.40f;
				const float pdx = actualX - s_grassBuildPos.x;
				const float pdy = actualZ - s_grassBuildPos.y;
				const float pd2 = pdx * pdx + pdy * pdy;
				if (pd2 > radiusSq)
					continue;
				edgeN[ps] = (s_grassBuildRadius > 1.0f) ? min(sqrtf(pd2) / s_grassBuildRadius, 1.0f) : 0.0f;
				if (pC && pC->state[ps] != GRASS_TC_NONE)
				{
					if (pC->state[ps] == GRASS_TC_TUFT)
					{
						codes[ps] = 0;
						tm[ps] = pC->m[ps];
						tt[ps] = pC->tex[ps];
					}
					else
						codes[ps] = pC->code[ps];
					continue;
				}
				bool bCacheable = false;
				const int code = ComputeTuft(cx, cy, ps, actualX, actualZ, tm[ps], tt[ps], bCacheable);
				if (code < 0)
				{
					bStall = true;
					break;
				}
				codes[ps] = code;
				if (pC && bCacheable)
				{
					pC->state[ps] = (BYTE)((code == 0) ? GRASS_TC_TUFT : GRASS_TC_REJECT);
					pC->code[ps] = (BYTE)code;
					if (code == 0)
					{
						pC->m[ps] = tm[ps];
						pC->tex[ps] = tt[ps];
					}
				}
			}
			if (bStall)
			{
				// Tile colour still in flight: redo this cell next frame (nothing of
				// it was pushed; results that were ready are in the cache).
				s_grassRing = savedRing;
				s_grassRingCursor = savedCursor;
				break;
			}
			++s_placeAttempts;
			for (int ps = 0; ps < nPass; ++ps)
			{
				const int code = codes[ps];
				if (code == -2)
					continue;
				if (code != 0)
				{
					if (code == 1) ++s_placeWater;
					else if (code == 2) ++s_placeBlock;
					else if (code == 3) ++s_placeNoTerrain;
					else if (code == 4) ++s_placeNotGrass;
					else if (code == 5) ++s_placeNoRule;
					else if (code == 6) ++s_placeNoGpuTex;
					else if (code == 8) { /* soft thin */ }
					else ++s_placeNoConfig;
					continue;
				}
				if (s_grassPendingMats.size() >= maxGrassInstances)
					break;
				++s_placeKeep;
				// r3.w < 0: the blade VS fades the tuft out over the last part of
				// ITS carpet (-1 - distance/radius), so a carpet the player walked
				// ahead of ends softly instead of with a hard line.
				// v125b: new on screen -> grows out of the ground.
				int animState = 0;
				if (Frustum::Instance().grassMatrices.empty())
					animState = 1; // first carpet (login / map change / slider)
				if (pC)
				{
					if (pC->pend[ps] != 0 && pC->pend[ps] == s_uGrassFrontBuildId)
						pC->shown[ps] = s_uGrassFrontBuildId;
					if (pC->shown[ps] != s_uGrassFrontBuildId)
						animState = 1;
					pC->pend[ps] = s_grassPendingSerial;
				}
				tm[ps]._44 = GrassEncodeR3W(edgeN[ps], animState);
				tm[ps]._22 *= farWiden; // v133 far field: wider blades in a wider tuft
				tm[ps]._23 *= farWiden;
				s_grassPendingMats.push_back(tm[ps]);
				s_grassPendingTex.push_back(tt[ps]);
			}
		}
#else
		int done = 0;
		while (s_grassPendingMats.size() < maxGrassInstances)
		{
			if (done >= kCellBudgetMin && (done & 63) == 0)
			{
				LARGE_INTEGER qNow;
				QueryPerformanceCounter(&qNow);
				if (qNow.QuadPart - qPlace0.QuadPart >= llBudgetTicks)
					break;
			}
			if (s_grassRing > s_grassMaxRing)
			{
				if (s_grassBuildPass == 0 && dens > 0.20f)
				{
					s_grassBuildPass = 1;
					s_grassRing = 0;
					s_grassRingCursor = 0;
					continue;
				}
				break;
			}
			int cx = 0, cy = 0;
			if (!GrassRingCellAt(s_grassOriginCX, s_grassOriginCY, s_grassRing, s_grassRingCursor, cx, cy))
			{
				++s_grassRing;
				s_grassRingCursor = 0;
				continue;
			}
			++s_grassRingCursor;
			if (s_grassRingCursor >= GrassRingCount(s_grassRing))
			{
				++s_grassRing;
				s_grassRingCursor = 0;
			}
			++done;
			++s_placeAttempts;
			const float ccx = ((float)cx + 0.5f) * cell;
			const float ccy = ((float)cy + 0.5f) * cell;
			const float cdx = ccx - s_grassBuildPos.x;
			const float cdy = ccy - s_grassBuildPos.y;
			const float cellDistSq = cdx * cdx + cdy * cdy;
			if (cellDistSq > radiusSq)
			{
				++s_placeFar;
				continue;
			}
			// Wide FOV: full density near, thin gradually outward so Distansa
			// can stretch without blowing the instance budget.
			const float cellDist = sqrtf(cellDistSq);
			const float dRatio = (s_grassBuildRadius > 1.0f) ? (cellDist / s_grassBuildRadius) : 0.0f;
			// Light far thin only past 70% — heavy thin made the carpet "retreat".
			if (dRatio > 0.70f)
			{
				const float t = (dRatio - 0.70f) / 0.30f;
				const float keepFar = 1.0f - t * 0.35f; // keep >=65% at rim
				if (GrassCell01(cx, cy, 91) > keepFar)
				{
					++s_placeFar;
					continue;
				}
			}
			// Extra tuft pass only in the near carpet (far already thinned).
			if (s_grassBuildPass > 0 && dRatio > 0.55f)
				continue;
			const int bladeBase = s_grassBuildPass * 3;
			const int blades = 1;
			for (int b = 0; b < blades; ++b)
			{
				if (s_grassPendingMats.size() >= maxGrassInstances)
					break;
				const int salt = bladeBase + b;
				const float jx = GrassCell01(cx, cy, salt * 3 + 11) - 0.5f;
				const float jy = GrassCell01(cx, cy, salt * 3 + 29) - 0.5f;
				// Tight jitter — wide cards already overlap; big scatter made holes.
				const float actualX = ccx + jx * cell * 0.40f;
				const float actualZ = ccy + jy * cell * 0.40f;
				const float pdx = actualX - s_grassBuildPos.x;
				const float pdy = actualZ - s_grassBuildPos.y;
				if (pdx * pdx + pdy * pdy > radiusSq)
					continue;
				CGraphicTexture* pConfigGrassTex = NULL;
				const int placeCode = GetGrassPlacement(actualX, actualZ, cx, cy, salt, &pConfigGrassTex);
				if (placeCode != 0)
				{
					if (placeCode == 1) ++s_placeWater;
					else if (placeCode == 2) ++s_placeBlock;
					else if (placeCode == 3) ++s_placeNoTerrain;
					else if (placeCode == 4) ++s_placeNotGrass;
					else if (placeCode == 5) ++s_placeNoRule;
					else if (placeCode == 6) ++s_placeNoGpuTex;
					else if (placeCode == 8) { /* soft thin */ }
					else ++s_placeNoConfig;
					continue;
				}
				++s_placeKeep;
				Matrix matTranslation;
				const float fGroundHeight = GetHeight(actualX, actualZ);
				const float tuck = min(grassHeight, 6.0f);
				MatrixTranslation(&matTranslation, actualX, actualZ, fGroundHeight - tuck);
#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
				{
					// Row 0: terrain normal + edge factor (share of grass tiles around).
					const float dN = 30.0f;
					const float hx0 = GetHeight(actualX - dN, actualZ);
					const float hx1 = GetHeight(actualX + dN, actualZ);
					const float hy0 = GetHeight(actualX, actualZ - dN);
					const float hy1 = GetHeight(actualX, actualZ + dN);
					Vector3 nrm(hx0 - hx1, hy0 - hy1, 2.0f * dN);
					Vec3Normalize(&nrm, &nrm);
					const float eR = max(cell * 0.75f, 70.0f);
					int grassAround = 0;
					for (int k = 0; k < 8; ++k)
					{
						const float a = (float)k * 0.78539816f;
						if (GrassTileAt(actualX + cosf(a) * eR, actualZ + sinf(a) * eR, nullptr) == 1)
							++grassAround;
					}
					const float edge = (float)grassAround / 8.0f;
					matTranslation._11 = nrm.x;
					matTranslation._12 = nrm.y;
					matTranslation._13 = nrm.z;
					matTranslation._14 = edge;
					// Row 1: blade height / width / tuft radius / blade-mode flag.
					// Dense, thin, knee-high meadow blades (tuft covers its whole cell).
					const float tuftR = min(max(cell * 0.78f, 25.0f), 115.0f);
					const float widen = min(max(sqrtf(cell / 60.0f), 1.0f), 1.6f);
					matTranslation._21 = 60.0f + h01Blade * 55.0f;
					matTranslation._22 = (3.6f + h01Blade * 1.6f) * widen;
					matTranslation._23 = tuftR;
					matTranslation._24 = 1.0f;
					// Row 2: average colour of the terrain tile under the tuft.
					ID3D11ShaderResourceView* pTileSRV = nullptr;
					float tileRgb[3] = { 0.0f, 0.0f, 0.0f };
					const bool bTileRgb = GrassTileAt(actualX, actualZ, &pTileSRV) >= 0
						&& GrassTileAvgColor(ms_pDevice, ms_pContext, pTileSRV, tileRgb);
					matTranslation._31 = tileRgb[0];
					matTranslation._32 = tileRgb[1];
					matTranslation._33 = tileRgb[2];
					matTranslation._34 = bTileRgb ? 1.0f : 0.0f;
				}
#endif
				s_grassPendingMats.push_back(matTranslation);
				s_grassPendingTex.push_back(pConfigGrassTex);
			}
		}
#endif // ATH64_GRASS_STREAM_ON
		bool bGrassBuildDone = (s_grassRing > s_grassMaxRing || s_grassPendingMats.size() >= maxGrassInstances);
#if ATH64_GRASS_STREAM_ON
		// v125b: before going live, carry over (as "sinking") the tufts of the
		// drawn carpet that the new one no longer has, so they go back into the
		// ground instead of vanishing. Time-budgeted, may span a few frames.
		if (bGrassBuildDone && !s_grassPendingMats.empty() && !Frustum::Instance().grassMatrices.empty())
		{
			if (s_uGrassDyingSerial != s_grassPendingSerial)
			{
				s_uGrassDyingSerial = s_grassPendingSerial;
				s_uGrassDyingScan = 0;
			}
			const std::deque<Matrix>& kOld = Frustum::Instance().grassMatrices;
			const std::deque<CGraphicTexture*>& kOldTex = Frustum::Instance().grassMatrixTextures;
			const float fBuildR2 = s_grassBuildRadius * s_grassBuildRadius;
			while (s_uGrassDyingScan < kOld.size())
			{
				if ((s_uGrassDyingScan & 255) == 0)
				{
					LARGE_INTEGER qNow;
					QueryPerformanceCounter(&qNow);
					if (qNow.QuadPart - qPlace0.QuadPart >= llBudgetTicks + llBudgetTicks / 2)
						break;
				}
				const size_t oi = s_uGrassDyingScan++;
				const Matrix& om = kOld[oi];
				float oEdge = 0.0f;
				int oState = 0;
				if (!GrassDecodeR3W(om._44, oEdge, oState) || oState == 2)
					continue; // already sunk
				bool bInNew = false;
				bool bKnown = false;
				if (bTuftCache && cell > 1.0f)
				{
					const int ocx = (int)floorf(om._41 / cell);
					const int ocy = (int)floorf(om._42 / cell);
					SGrassTuftCache* pk = GrassTuftCachePeek(ocx, ocy);
					if (pk)
					{
						for (int ps = 0; ps < 2; ++ps)
						{
							if (pk->state[ps] == GRASS_TC_TUFT
								&& fabsf(pk->m[ps]._41 - om._41) < 0.01f && fabsf(pk->m[ps]._42 - om._42) < 0.01f)
							{
								bKnown = true;
								bInNew = (pk->pend[ps] == s_grassPendingSerial);
								break;
							}
						}
					}
				}
				if (!bKnown)
				{
					const float dx = om._41 - s_grassBuildPos.x;
					const float dy = om._42 - s_grassBuildPos.y;
					bInNew = (dx * dx + dy * dy) <= fBuildR2;
				}
				if (bInNew || s_grassPendingMats.size() >= (size_t)GRASS_GPU_BUFFER_CAP)
					continue;
				Matrix dm = om;
				dm._44 = GrassEncodeR3W(oEdge, 2);
				s_grassPendingMats.push_back(dm);
				s_grassPendingTex.push_back(oi < kOldTex.size() ? kOldTex[oi] : NULL);
			}
			if (s_uGrassDyingScan < kOld.size())
				bGrassBuildDone = false; // finish the carry-over next frame
		}
#endif
		if (bGrassBuildDone)
		{
			// Atomic swap only — never replace a good carpet with an empty pending.
			if (!s_grassPendingMats.empty())
			{
#if ATH64_GRASS_STREAM_ON
				// v125: the finished build is already (almost all) in BACK: send the
				// last frame's tufts and make BACK the drawn buffer. No full upload.
				if (GrassStreamEnsure(ms_pDevice))
				{
					const int back = 1 - s_iGrassStreamFront;
					if (s_uGrassStreamBackSerial != s_grassPendingSerial)
					{
						s_uGrassStreamBackSerial = s_grassPendingSerial;
						s_uGrassStreamBackCount = 0;
					}
					const UINT total = (UINT)min(s_grassPendingMats.size(), (size_t)GRASS_GPU_BUFFER_CAP);
					if (total > s_uGrassStreamBackCount)
						GrassStreamUpload(ms_pContext, back, s_grassPendingMats, s_uGrassStreamBackCount, total - s_uGrassStreamBackCount);
					s_iGrassStreamFront = back;
					s_uGrassStreamFrontCount = total;
					// v125b: the swap starts the grow / sink animation. The very
					// first carpet already grew in with the fill wave.
					const bool bFirstCarpet = Frustum::Instance().grassMatrices.empty();
					s_uGrassFrontBuildId = s_grassPendingSerial;
					s_dwGrassSwapMs = ELTimer_GetMSec();
					s_bGrassSwapAnim = !bFirstCarpet;
					if (s_dwGrassBuildStartMs != 0)
					{
						const float fSec = (float)(ELTimer_GetMSec() - s_dwGrassBuildStartMs) * 0.001f;
						if (fSec >= 0.0f && fSec < 10.0f)
							s_fGrassBuildSecAvg += (fSec - s_fGrassBuildSecAvg) * 0.5f;
					}
					if (!bFirstCarpet)
						s_bGrassWaveActive = false;
					s_bGrassStreamFrontValid = true;
					s_uGrassStreamBackCount = 0;
					s_uGrassStreamBackSerial = 0;
				}
#endif
				Frustum::Instance().grassMatrices.swap(s_grassPendingMats);
				Frustum::Instance().grassMatrixTextures.swap(s_grassPendingTex);
				s_grassGpuDirty = true;
				s_bGrassInitializedDX11 = true;
				// Anchor to CURRENT feet so the next walk does not instantly re-refill.
				Frustum::Instance().lastGrassPosition = grassPosition;
				// Terrain still streaming for part of the disc → quick re-plant.
				if (s_placeNoTerrain > 64 && s_iGrassNoTerrainRetries < 4)
				{
					++s_iGrassNoTerrainRetries;
					s_dwGrassRetryNoTerrainAt = ELTimer_GetMSec() + 900;
				}
			}
			else if (s_placeNoTerrain * 4 > s_placeAttempts)
			{
				// Empty plant (terrain not ready after logout/relogin) — keep
				// bootstrap armed so the next frame retries immediately.
				s_bGrassInitializedDX11 = false;
				Frustum::Instance().lastGrassPosition = Vector3(FLT_MAX, FLT_MAX, FLT_MAX);
			}
			else
			{
				// Terrain WAS there and holds no grass tile: latch instead of
				// re-bootstrapping (and re-paying the 2 ms budget) every frame.
				s_bGrassInitializedDX11 = true;
				s_bGrassEmptyLatched = true;
				s_vGrassEmptyPos = grassPosition;
				s_strGrassEmptyMap = grassMapLower;
				s_dwLastEmptyPlace = ELTimer_GetMSec();
				Frustum::Instance().lastGrassPosition = grassPosition;
			}
			s_grassPendingMats.clear(); ++s_grassPendingSerial;
			s_grassPendingTex.clear();
			s_grassBuildActive = false;
		}
		QueryPerformanceCounter(&qPlace1);
		s_lastRefillMs = (float)GrassGpuMs(qPlace0, qPlace1);
		dbg.placeMs = s_lastRefillMs;
	}

	dbg.lastRefillMs = s_lastRefillMs;
	dbg.placeAttempts = s_placeAttempts;
	dbg.placeKeep = s_placeKeep;
	dbg.placeFar = s_placeFar;
	dbg.placeWater = s_placeWater;
	dbg.placeBlock = s_placeBlock;
	dbg.placeNoTerrain = s_placeNoTerrain;
	dbg.placeNotGrass = s_placeNotGrass;
	dbg.placeNoRule = s_placeNoRule;
	dbg.placeNoConfig = s_placeNoConfig;
	dbg.placeNoGpuTex = s_placeNoGpuTex;

#if ATH64_GRASS_STREAM_ON
	// v125: streaming upload. FRONT = drawn carpet, BACK = build in progress.
	const bool bDrawPending = s_grassBuildActive
		&& Frustum::Instance().grassMatrices.empty()
		&& s_grassPendingMats.size() >= 16;
	const std::deque<Matrix>& kGrassMats = bDrawPending ? s_grassPendingMats : Frustum::Instance().grassMatrices;
	const std::deque<CGraphicTexture*>& kGrassTex = bDrawPending ? s_grassPendingTex : Frustum::Instance().grassMatrixTextures;
	int iGrassStreamDraw = -1;
	dbg.gpuResident = 1;
	if (GrassStreamEnsure(ms_pDevice))
	{
		LARGE_INTEGER qUp0, qUp1;
		QueryPerformanceCounter(&qUp0);
		UINT upBytes = 0;
		// FRONT must mirror grassMatrices. It only changes through the swap above
		// (handled there) or an outside clear/release (size changes -> re-mirror,
		// normally to 0).
		{
			const UINT nFront = (UINT)min(Frustum::Instance().grassMatrices.size(), (size_t)GRASS_GPU_BUFFER_CAP);
			if (!s_bGrassStreamFrontValid || s_uGrassStreamFrontCount != nFront)
			{
				GrassStreamUpload(ms_pContext, s_iGrassStreamFront, Frustum::Instance().grassMatrices, 0, nFront);
				s_uGrassStreamFrontCount = nFront;
				s_bGrassStreamFrontValid = true;
				upBytes += nFront * (UINT)sizeof(Matrix);
				dbg.gpuResident = 0;
			}
		}
		const int back = 1 - s_iGrassStreamFront;
		if (s_grassBuildActive)
		{
			if (s_uGrassStreamBackSerial != s_grassPendingSerial)
			{
				s_uGrassStreamBackSerial = s_grassPendingSerial;
				s_uGrassStreamBackCount = 0;
			}
			const UINT total = (UINT)min(s_grassPendingMats.size(), (size_t)GRASS_GPU_BUFFER_CAP);
			if (total > s_uGrassStreamBackCount)
			{
				GrassStreamUpload(ms_pContext, back, s_grassPendingMats, s_uGrassStreamBackCount, total - s_uGrassStreamBackCount);
				upBytes += (total - s_uGrassStreamBackCount) * (UINT)sizeof(Matrix);
				s_uGrassStreamBackCount = total;
			}
		}
		UINT drawCount = 0;
		if (bDrawPending)
		{
			iGrassStreamDraw = back;
			drawCount = s_uGrassStreamBackCount;
		}
		else
		{
			iGrassStreamDraw = s_iGrassStreamFront;
			drawCount = s_uGrassStreamFrontCount;
		}
		// All blade tufts share one texture (PickGrassBatchTex); fallback as before.
		CGraphicTexture* pDrawTex = NULL;
		if (!kGrassTex.empty() && kGrassTex.front())
			pDrawTex = kGrassTex.front();
		if (!pDrawTex)
			pDrawTex = GetOrLoadGrassTextureDX11("sound/grass/flower1.dds");
		s_grassResident.clear();
		if (pDrawTex && pDrawTex->GetD3DTexture() && drawCount > 0)
		{
			SGrassResidentBatch batch;
			batch.pTex = pDrawTex;
			batch.start = 0;
			batch.count = drawCount;
			batch.w = pDrawTex->GetWidth();
			batch.h = pDrawTex->GetHeight();
			s_grassResident.push_back(batch);
		}
		QueryPerformanceCounter(&qUp1);
		dbg.uploadMs = (float)GrassGpuMs(qUp0, qUp1);
		dbg.uploadBytes = upBytes;
	}
	else
	{
		s_grassResident.clear();
		++dbg.mapFails;
	}
	s_grassGpuDirty = false;
#else
	// First bootstrap only: stream pending while carpet is still empty.
	// Walk rebuilds keep the old GPU carpet until the atomic swap — mid-draw
	// pending was the appear/disappear flicker.
	const bool bDrawPending = s_grassBuildActive
		&& Frustum::Instance().grassMatrices.empty()
		&& s_grassPendingMats.size() >= 16;
	const std::deque<Matrix>& kGrassMats = bDrawPending ? s_grassPendingMats : Frustum::Instance().grassMatrices;
	const std::deque<CGraphicTexture*>& kGrassTex = bDrawPending ? s_grassPendingTex : Frustum::Instance().grassMatrixTextures;
	{
		static size_t s_grassBootPublish = 0;
		if (bDrawPending)
		{
			const size_t pending = s_grassPendingMats.size();
			if (pending >= s_grassBootPublish + 512)
			{
				s_grassGpuDirty = true;
				s_grassBootPublish = pending;
			}
		}
		else if (!s_grassBuildActive)
			s_grassBootPublish = 0;
	}
	dbg.gpuResident = s_grassGpuDirty ? 0 : 1;
	if (s_grassGpuDirty)
	{
		LARGE_INTEGER qUp0, qUp1;
		QueryPerformanceCounter(&qUp0);
		std::map<CGraphicTexture*, std::vector<Matrix> > grassInstancesByTexture;
		for (size_t gi = 0; gi < kGrassMats.size(); ++gi)
		{
			const Matrix& matrix = kGrassMats[gi];
			CGraphicTexture* texture = NULL;
			if (gi < kGrassTex.size() && kGrassTex[gi])
				texture = kGrassTex[gi];
			if (!texture)
				texture = GetOrLoadGrassTextureDX11("sound/grass/flower1.dds");
			if (texture && texture->GetD3DTexture())
				grassInstancesByTexture[texture].push_back(matrix);
		}

		s_grassResident.clear();
		UINT cursor = 0;
		D3D11_MAPPED_SUBRESOURCE mapped;
		const bool bMapped = !grassInstancesByTexture.empty() &&
			SUCCEEDED(ms_pContext->Map(m_pGrassInstanceBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped));
		if (!grassInstancesByTexture.empty() && !bMapped)
			++dbg.mapFails;
		if (bMapped)
		{
			BYTE* pBytes = (BYTE*)mapped.pData;
			for (std::map<CGraphicTexture*, std::vector<Matrix> >::iterator itB = grassInstancesByTexture.begin();
				itB != grassInstancesByTexture.end(); ++itB)
			{
				if (!itB->first || itB->second.empty())
					continue;
				if (cursor >= GRASS_GPU_BUFFER_CAP)
					break;
				UINT count = (UINT)itB->second.size();
				if (cursor + count > GRASS_GPU_BUFFER_CAP)
					count = GRASS_GPU_BUFFER_CAP - cursor;
				// Near-to-far ring order around the carpet centre (player). The
				// buffer is resident, so this is paid only on rebuild: a counting
				// sort on squared distance (equal-area rings, O(n), no sqrt).
				// Near blades fill depth first and early-Z rejects the blades they
				// hide, instead of fully shading (shadow PCF, fog, lighting) every
				// overlapping card in placement order.
				{
					enum { GRASS_RINGS = 64 };
					const std::vector<Matrix>& src = itB->second;
					static std::vector<BYTE> s_ringOf;
					s_ringOf.resize(count);
					float fMaxD2 = 1.0f;
					for (UINT n = 0; n < count; ++n)
					{
						const float dx = src[n]._41 - grassPosition.x;
						const float dy = src[n]._42 - grassPosition.y;
						const float d2 = dx * dx + dy * dy;
						if (d2 > fMaxD2)
							fMaxD2 = d2;
					}
					const float fRingScale = (float)GRASS_RINGS / fMaxD2;
					UINT ringStart[GRASS_RINGS + 1] = {};
					for (UINT n = 0; n < count; ++n)
					{
						const float dx = src[n]._41 - grassPosition.x;
						const float dy = src[n]._42 - grassPosition.y;
						int r = (int)((dx * dx + dy * dy) * fRingScale);
						if (r >= GRASS_RINGS)
							r = GRASS_RINGS - 1;
						s_ringOf[n] = (BYTE)r;
						++ringStart[r + 1];
					}
					for (int r = 0; r < GRASS_RINGS; ++r)
						ringStart[r + 1] += ringStart[r];
					Matrix* pDst = reinterpret_cast<Matrix*>(pBytes + cursor * sizeof(Matrix));
					for (UINT n = 0; n < count; ++n)
						memcpy(&pDst[ringStart[s_ringOf[n]]++], &src[n], sizeof(Matrix));
				}
				SGrassResidentBatch batch;
				batch.pTex = itB->first;
				batch.start = cursor;
				batch.count = count;
				batch.w = itB->first->GetWidth();
				batch.h = itB->first->GetHeight();
				s_grassResident.push_back(batch);
				cursor += count;
			}
			ms_pContext->Unmap(m_pGrassInstanceBuffer, 0);
			dbg.uploadBytes = cursor * (unsigned)sizeof(Matrix);
		}
		QueryPerformanceCounter(&qUp1);
		dbg.uploadMs = (float)GrassGpuMs(qUp0, qUp1);
		s_grassGpuDirty = false;
		dbg.gpuResident = 0;
	}

#endif // ATH64_GRASS_STREAM_ON
	dbg.stored = (unsigned)kGrassMats.size();
	dbg.texBatches = (unsigned)s_grassResident.size();
	{
		unsigned vis = 0;
		unsigned slot = 0;
		for (size_t bi = 0; bi < s_grassResident.size(); ++bi)
		{
			vis += s_grassResident[bi].count;
			if (slot < (unsigned)GRASS_GPU_DBG_BATCHES)
			{
				dbg.batchInst[slot] = s_grassResident[bi].count;
				dbg.batchDraws[slot] = s_grassResident[bi].count > 0 ? 1 : 0;
				dbg.batchW[slot] = s_grassResident[bi].w;
				dbg.batchH[slot] = s_grassResident[bi].h;
				++slot;
			}
		}
		dbg.visible = vis;
		dbg.culled = 0;
		dbg.tris = vis * 4;
	}

	if (s_grassResident.empty())
	{
		// Matrices exist but GPU upload skipped (stale tex after logout) — wipe and replant.
		if (!Frustum::Instance().grassMatrices.empty() && !s_grassBuildActive)
		{
			Frustum::Instance().grassMatrices.clear();
			Frustum::Instance().grassMatrixTextures.clear();
			Frustum::Instance().grassMatrixTypes.clear();
			Frustum::Instance().lastGrassPosition = Vector3(FLT_MAX, FLT_MAX, FLT_MAX);
			s_bGrassInitializedDX11 = false;
			s_grassGpuDirty = true;
			ClearGrassTextureCacheDX11();
		}
		{
			static DWORD s_dwLastEmptyLog = 0;
			const DWORD dwNow = ELTimer_GetMSec();
			if (dwNow - s_dwLastEmptyLog >= 2000)
			{
				s_dwLastEmptyLog = dwNow;
				FILE* fp = fopen(CLIENT_LOG_PATH("grass_debug.txt"), "a");
				if (fp)
				{
					fprintf(fp, "[%u] EMPTY map=%s cfg=%d stored=%u renderGrass=%d gfx=%d mapGrass=%d shaderInit=%d\n",
						dwNow, grassMapLower.c_str(), bMapInConfig ? 1 : 0,
						(unsigned)kGrassMats.size(),
						Frustum::Instance().renderGrass, Frustum::Instance().graphicsLevel,
						Frustum::Instance().mapWithGrass ? 1 : 0,
						SHADERMANAGER.IsInitialized() ? 1 : 0);
					fclose(fp);
				}
			}
		}
#if AMERIA_DEBUG_FILES()
		{
			static DWORD s_dwLastEmptyTrace = 0;
			const DWORD dwTraceNow = ELTimer_GetMSec();
			if (dwTraceNow - s_dwLastEmptyTrace >= 3000)
			{
				s_dwLastEmptyTrace = dwTraceNow;
				TraceError("RenderGrass EMPTY map=%s keep=%u noTerr=%u notGrass=%u water=%u block=%u texFail=%u attempts=%u dens=%.2f rad=%.0f pos=(%.0f,%.0f,%.0f)",
					grassMapLower.c_str(), s_placeKeep, s_placeNoTerrain, s_placeNotGrass,
					s_placeWater, s_placeBlock, s_placeNoGpuTex, s_placeAttempts,
					density, visibleRadius, grassPosition.x, grassPosition.y, grassPosition.z);
			}
		}
#endif
		strncpy_s(dbg.skip, "no visible grass", _TRUNCATE);
		GrassGpuDebugFrame() = dbg;
		return;
	}

	{
		static DWORD s_dwLastOkLog = 0;
		const DWORD dwNow = ELTimer_GetMSec();
		if (dwNow - s_dwLastOkLog >= 2000)
		{
			s_dwLastOkLog = dwNow;
			FILE* fp = fopen(CLIENT_LOG_PATH("grass_debug.txt"), "a");
			if (fp)
			{
				fprintf(fp, "[%u] DRAW map=%s cfg=%d stored=%u visible=%u texBatches=%u resident=%d\n",
					dwNow, grassMapLower.c_str(), bMapInConfig ? 1 : 0,
					(unsigned)kGrassMats.size(), dbg.visible, (unsigned)s_grassResident.size(),
					dbg.gpuResident);
				fclose(fp);
			}
		}
	}

	// Soft leaf-tempo wind (was 14–45 → frantic twitch).
	float windStrength = 10.0f;
	dbg.wind = Frustum::Instance().branchWindLevel;
	if (Frustum::Instance().branchWindLevel == 0) windStrength = 6.0f;
	if (Frustum::Instance().branchWindLevel == 2) windStrength = 9.0f;
	if (Frustum::Instance().branchWindLevel == 3) windStrength = 12.0f;
	if (Frustum::Instance().branchWindLevel == 7) windStrength = 16.0f;

	// Soft outer fade (may be tighter than plantRadius when the camera is high).
	const float fFadeStart = fadeStart;
	const float fFadeEnd = fadeEnd;

	LARGE_INTEGER qDraw0, qDraw1;
	QueryPerformanceCounter(&qDraw0);
	SHADERMANAGER.PushState();
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SHADERMANAGER.SetAlphaTestEnabled(true);
	SHADERMANAGER.SetAlphaTestRefByte(40);
	// Depth WRITE on: characters/mobs must occlude & be occluded by blades (was FALSE → always on top).
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
#ifdef AET2_CUSTOM_VEGETATION
	CVegetationGrass::OnRenderBegin();
#endif
	SHADERMANAGER.BeginGrass();
	if (SHADERMANAGER.GetCurrentShader() != SHADER_GRASS)
	{
		static bool s_bGrassShaderErr = false;
		if (!s_bGrassShaderErr)
		{
			s_bGrassShaderErr = true;
			TraceError("RenderGrass: SHADER_GRASS not bound (HLSL missing from pack or compile failed)");
		}
		SHADERMANAGER.PopState();
#ifdef AET2_CUSTOM_VEGETATION
		CVegetationGrass::OnRenderEnd();
#endif
		strncpy_s(dbg.skip, "SHADER_GRASS not bound", _TRUNCATE);
		QueryPerformanceCounter(&qDraw1);
		dbg.drawMs = (float)GrassGpuMs(qDraw0, qDraw1);
		GrassGpuDebugFrame() = dbg;
		return;
	}
	// Shadows on blades (character/buildings) — same CSM bind as terrain.
	{
		const bool bReady =
			m_bDrawShadow &&
			(Frustum::Instance().shadowType >= 2
				? (m_lpShadowMapSRV[0] != nullptr)
				: (m_bDrawChrShadow && m_lpCharacterShadowMapTexture != nullptr));
		if (bReady)
		{
			BindDx11CascadeShadows();
			float fOp = Frustum::Instance().shadowOpacity;
			if (Frustum::Instance().shadowType < 2)
				fOp = max(fOp, 0.88f);
			if (fOp < 0.05f)
				fOp = 0.05f;
			SHADERMANAGER.SetShadowOpacity(fOp * 120.0f);
			SHADERMANAGER.RestoreShadowComparisonSampler();
		}
		else
		{
			SHADERMANAGER.SetShadowOpacity(0.0f);
		}
	}
	Matrix matIdentity;
	MatrixIdentity(&matIdentity);
	SHADERMANAGER.SetWorldMatrix(reinterpret_cast<const Matrix*>(&matIdentity));
#if ATH64_GRASS_STREAM_ON
	// v125b grow / sink clock for the blade VS (vDiffuseColor.w; the PS only
	// reads .rgb). >= 0: seconds since the carpet swap. < 0: first-fill wave.
	{
		static DWORD s_dwGrassAnimPrevMs = 0;
		const DWORD dwAnimNow = ELTimer_GetMSec();
		float fDt = (s_dwGrassAnimPrevMs != 0) ? (float)(dwAnimNow - s_dwGrassAnimPrevMs) * 0.001f : 0.0f;
		if (fDt < 0.0f || fDt > 0.25f)
			fDt = 0.0f;
		s_dwGrassAnimPrevMs = dwAnimNow;
		float fAnimClock = 99.0f;
		if (bDrawPending)
		{
			if (!s_bGrassWaveActive)
				s_fGrassWave = 0.0f;
			s_bGrassWaveActive = true;
		}
		if (s_bGrassWaveActive)
		{
			// Every cell closer than ring * cell is already planted (Chebyshev
			// ring <= euclidean distance / cell), so the wave never shows a gap.
			float fFront = 1.10f;
			if (bDrawPending && s_grassBuildRadius > 1.0f)
				fFront = (float)s_grassRing * s_grassBuildCell / s_grassBuildRadius;
			s_fGrassWave = min(s_fGrassWave + 0.80f * fDt, fFront); // v125c: faster wave
			if (s_fGrassWave < 0.0f)
				s_fGrassWave = 0.0f;
			fAnimClock = -(1.0f + s_fGrassWave);
			if (!bDrawPending && s_fGrassWave >= 1.10f)
				s_bGrassWaveActive = false;
		}
		else if (s_bGrassSwapAnim)
		{
			fAnimClock = (float)(dwAnimNow - s_dwGrassSwapMs) * 0.001f;
			if (fAnimClock < 0.0f)
				fAnimClock = 0.0f;
			if (fAnimClock > kGrassGrowSeconds + 0.25f)
			{
				fAnimClock = 99.0f;
				s_bGrassSwapAnim = false;
			}
		}
		SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, fAnimClock);
	}
#else
	SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
#endif
	SHADERMANAGER.SetEmissiveColor(grassPosition.x, grassPosition.y, grassPosition.z);
	SHADERMANAGER.SetWaterVisualParams(windStrength, fFadeStart, fFadeEnd);
#ifdef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
	{
		CCamera* pGrassCam = CCameraManager::Instance().GetCurrentCamera();
		if (pGrassCam)
		{
			Vector3 grassFwd = pGrassCam->GetView();
			if (Vec3LengthSq(&grassFwd) > 0.01f)
			{
				Vec3Normalize(&grassFwd, &grassFwd);
				SHADERMANAGER.SetSpecularColor(grassFwd.x, grassFwd.y, grassFwd.z);
			}
		}
	}
#else
	SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
#endif
	if (mc_pEnvironmentData && mc_pEnvironmentData->bDirLightsEnable[ENV_DIRLIGHT_BACKGROUND])
	{
		SHADERMANAGER.EnableLight(0, true);
		const auto& grassSun = mc_pEnvironmentData->DirLights[ENV_DIRLIGHT_BACKGROUND];
		SHADERMANAGER.SetLight(0, &grassSun);
		const Vector3 sunDir = m_v3ShadowSunDir.z > 0.0f
			? Vector3(-m_v3ShadowSunDir.x, -m_v3ShadowSunDir.y, -m_v3ShadowSunDir.z) : GetStableEnvironmentSunDirection();
		const float sunIntensity = max(0.40f, (grassSun.Diffuse.r + grassSun.Diffuse.g + grassSun.Diffuse.b) / 3.0f)
			* (0.55f + 0.55f * max(0.0f, -sunDir.z));
		SHADERMANAGER.SetSunDirection(sunDir.x, sunDir.y, sunDir.z, sunIntensity);
	}

	UINT stride = sizeof(float) * 5;
	UINT offset = 0;
	SHADERMANAGER.SetVertexBuffer(0, m_pGrassVertexBuffer, stride, offset);
	SHADERMANAGER.SetIndexBuffer(m_pGrassIndexBuffer, DXGI_FORMAT_R16_UINT, 0);
	SHADERMANAGER.SetEmissiveColor(grassPosition.x, grassPosition.y, grassPosition.z);
#if ATH64_GRASS_STREAM_ON
	ID3D11ShaderResourceView* pGrassInstSRV = (iGrassStreamDraw >= 0) ? s_pGrassStreamSRV[iGrassStreamDraw] : nullptr;
#else
	ID3D11ShaderResourceView* pGrassInstSRV = m_pGrassInstanceSRV;
#endif
	SHADERMANAGER.SetVertexShaderResource(1, pGrassInstSRV);
	SHADERMANAGER.CommitChanges();
	SHADERMANAGER.SetVertexShaderResource(1, pGrassInstSRV);

	bool bGrassCulledDraw = false;
#if defined(ATH64_GRASS_BLADES) && ATH64_GRASS_BLADES
	// v133: one streamed carpet (one batch at 0) -> GPU cull + blade LOD buckets.
	if (s_grassResident.size() == 1 && s_grassResident[0].start == 0)
	{
		float cullFwd[3] = { 0.0f, 0.0f, 0.0f };
		bool bCullFwd = false;
#ifdef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
		if (CCamera* pCullCam = CCameraManager::Instance().GetCurrentCamera())
		{
			Vector3 f = pCullCam->GetView();
			if (Vec3LengthSq(&f) > 0.01f)
			{
				Vec3Normalize(&f, &f);
				cullFwd[0] = f.x;
				cullFwd[1] = f.y;
				cullFwd[2] = f.z;
				bCullFwd = true;
			}
		}
#endif
		// Fade reference: same point as grass_vs (between feet and camera).
		float camNow[3];
		SHADERMANAGER.GetShaderCameraPosition(camNow);
		float refX = camNow[0], refY = camNow[1];
		if (grassPosition.x * grassPosition.x + grassPosition.y * grassPosition.y > 1.0f)
		{
			refX = grassPosition.x + (camNow[0] - grassPosition.x) * 0.35f;
			refY = grassPosition.y + (camNow[1] - grassPosition.y) * 0.35f;
		}
		unsigned cullDraws = 0;
		bGrassCulledDraw = GrassCullAndDraw(ms_pDevice, pGrassInstSRV, s_grassResident[0].count, s_grassResident[0].pTex,
			cullFwd, bCullFwd, fFadeEnd, refX, refY, cullDraws);
		dbg.draws += cullDraws;
	}
#endif
	for (size_t bi = 0; !bGrassCulledDraw && bi < s_grassResident.size(); ++bi)
	{
		SGrassResidentBatch& batch = s_grassResident[bi];
		if (!batch.pTex || batch.count == 0 || !batch.pTex->GetD3DTexture())
			continue;
		SHADERMANAGER.SetShaderResource(0, batch.pTex->GetD3DTexture());
		SHADERMANAGER.CommitChanges();
		// 2-card cross = 12 indices.
		SHADERMANAGER.DrawIndexedInstanced(TOPOLOGY_TRIANGLELIST, GrassMeshIndexCount(), batch.count, 0, 0, batch.start);
		++dbg.draws;
	}

	// Grass leaves diffuse on t0 + instance SRV on VS t1. If the cache thinks
	// those are still unbound while the GPU keeps them, the next GR2/mesh can
	// sample grass DDS on wood panels ("textura se schimba").
	SHADERMANAGER.SetVertexShaderResource(1, NULL);
	SHADERMANAGER.UnbindPixelShaderResources();
	SHADERMANAGER.SetEmissiveColor(0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetWaterVisualParams(0.0f, 1.0f, 0.0f);
#if ATH64_GRASS_STREAM_ON
	SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f); // animation clock lived in .w
#endif
	SHADERMANAGER.RestoreOpaqueMeshPipeline();
	SHADERMANAGER.RestoreShadowComparisonSampler();
	SHADERMANAGER.End();
	SHADERMANAGER.PopState();
#ifdef AET2_CUSTOM_VEGETATION
	CVegetationGrass::OnRenderEnd();
#endif
	QueryPerformanceCounter(&qDraw1);
	dbg.drawMs = (float)GrassGpuMs(qDraw0, qDraw1);
	dbg.shaderBound = 1;
	GrassGpuDebugFrame() = dbg;
#endif // ENABLE_GRASS_INSTANCED_BATCH
}
#endif // AET2_GRASS_GPU

void CMapOutdoor::DepthShadowDebugValidateTerrainFx()
{
	// DX11: terrain uses SHADERMANAGER/terrain_ps — no TerrainBase.fx validation
}

//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
