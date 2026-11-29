#include "StdAfx.h"
#include "MapOutdoor.h"

#include <unordered_map>

#include "../eterlib/ShaderManager.h"
#include "../eterlib/ShaderInit.h"
#include "../SphereLib/frustum.h"
#include "TerrainTextureNormal.h"

namespace
{
	unsigned TerrainTextureFlags(ID3D11ShaderResourceView* color, ID3D11ShaderResourceView* normal)
	{
		D3D11_SHADER_RESOURCE_VIEW_DESC colorDesc = {}, normalDesc = {};
		if (color) color->GetDesc(&colorDesc);
		if (normal) normal->GetDesc(&normalDesc);
		const bool srgb = colorDesc.Format == DXGI_FORMAT_BC1_UNORM_SRGB
			|| colorDesc.Format == DXGI_FORMAT_BC2_UNORM_SRGB || colorDesc.Format == DXGI_FORMAT_BC3_UNORM_SRGB
			|| colorDesc.Format == DXGI_FORMAT_BC7_UNORM_SRGB || colorDesc.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB
			|| colorDesc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || colorDesc.Format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB;
		return (normalDesc.Format == DXGI_FORMAT_BC5_UNORM ? 1u : 0u)
			| (srgb ? 2u : 0u)
			| (normalDesc.Format == DXGI_FORMAT_BC5_SNORM ? 4u : 0u);
	}
}

void CMapOutdoor::__RenderTerrain_RenderHardwareTransformPatch()
{
	DWORD dwFogColor;
	float fFogFarDistance;
	float fFogNearDistance;
	if (mc_pEnvironmentData)
	{
		dwFogColor = mc_pEnvironmentData->FogColor;
		fFogNearDistance = mc_pEnvironmentData->GetFogNearDistance();
		fFogFarDistance = mc_pEnvironmentData->GetFogFarDistance();
	}
	else
	{
		dwFogColor = 0xffffffff;
		fFogNearDistance = 5000.0f;
		fFogFarDistance = 10000.0f;
	}

	// Always use shaders
	BeginTerrainShaderRender();

	SHADERMANAGER.PushState();

	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetAlphaTestEnabled(true);

	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSV, ADDRESS_CLAMP);

	SHADERMANAGER.SetBestFiltering(0);
	SHADERMANAGER.SetBestFiltering(1);

	m_matWorldForCommonUse._41 = 0.0f;
	m_matWorldForCommonUse._42 = 0.0f;
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matWorldForCommonUse);

	SetShaderWorldMatrix(&m_matWorldForCommonUse);

	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &m_matWorldForCommonUse);
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &m_matWorldForCommonUse);

	// Render State & TextureStageState
	//////////////////////////////////////////////////////////////////////////

	m_iRenderedSplatNumSqSum = 0;
	m_iRenderedPatchNum = 0;
	m_iRenderedSplatNum = 0;
	m_RenderedTextureNumVector.clear();

	std::pair<float, long> fog_far(fFogFarDistance + 1600.0f, 0);
	std::pair<float, long> fog_near(fFogNearDistance - 3200.0f, 0);

	std::vector<std::pair<float, long> >::iterator far_it = std::upper_bound(m_PatchVector.begin(), m_PatchVector.end(), fog_far);
	std::vector<std::pair<float, long> >::iterator near_it = std::upper_bound(m_PatchVector.begin(), m_PatchVector.end(), fog_near);

#ifdef WORLD_EDITOR
	near_it = m_PatchVector.begin();
	far_it = m_PatchVector.end();
#endif

	WORD wPrimitiveCount;
	EPrimitiveTopology ePrimitiveType;

	BYTE byCUrrentLODLevel = 0;

	float fLODLevel1Distance = __GetNoFogDistance();
	float fLODLevel2Distance = __GetFogDistance();

	{
		SelectIndexBuffer(0, &wPrimitiveCount, &ePrimitiveType);
	}

	bool bFogEnable = SHADERMANAGER.GetFogEnabled();
	std::vector<std::pair<float, long> >::iterator it = m_PatchVector.begin();

#ifdef WORLD_EDITOR
	SHADERMANAGER.SetFogEnabled(false);

	for (; it != near_it; ++it)
	{
		{
			if (byCUrrentLODLevel == 0 && fLODLevel1Distance <= it->first)
			{
				byCUrrentLODLevel = 1;
				SelectIndexBuffer(1, &wPrimitiveCount, &ePrimitiveType);
			}
			else if (byCUrrentLODLevel == 1 && fLODLevel2Distance <= it->first)
			{
				byCUrrentLODLevel = 2;
				SelectIndexBuffer(2, &wPrimitiveCount, &ePrimitiveType);
			}
		}

		__HardwareTransformPatch_RenderPatchSplat(it->second, wPrimitiveCount, ePrimitiveType);
		if (m_iRenderedSplatNum >= m_iSplatLimit)
			break;

		if (m_bDrawWireFrame)
			DrawWireFrame(it->second, wPrimitiveCount, ePrimitiveType);
	}

	SHADERMANAGER.SetFogEnabled(bFogEnable);

	if (m_iRenderedSplatNum < m_iSplatLimit)
	{
		for (it = near_it; it != far_it; ++it)
		{
			{
				if (byCUrrentLODLevel == 0 && fLODLevel1Distance <= it->first)
				{
					byCUrrentLODLevel = 1;
					SelectIndexBuffer(1, &wPrimitiveCount, &ePrimitiveType);
				}
				else if (byCUrrentLODLevel == 1 && fLODLevel2Distance <= it->first)
				{
					byCUrrentLODLevel = 2;
					SelectIndexBuffer(2, &wPrimitiveCount, &ePrimitiveType);
				}
			}

			__HardwareTransformPatch_RenderPatchSplat(it->second, wPrimitiveCount, ePrimitiveType);

			if (m_iRenderedSplatNum >= m_iSplatLimit)
				break;

			if (m_bDrawWireFrame)
				DrawWireFrame(it->second, wPrimitiveCount, ePrimitiveType);
		}
	}

#else
	{
		std::vector<SPatchRenderInfo> allPatches;
		allPatches.reserve(m_PatchVector.size());

		// Collect all patches — per-pixel ApplyModernFog handles clear zone (dist < start).
		// Legacy patch fog ON/OFF left terrain without fog while SpeedTree still fogged (= color blotch on trees).
		byCUrrentLODLevel = 0;
		for (it = m_PatchVector.begin(); it != far_it; ++it)
		{
			{
				if (byCUrrentLODLevel == 0 && fLODLevel1Distance <= it->first)
					byCUrrentLODLevel = 1;
				else if (byCUrrentLODLevel == 1 && fLODLevel2Distance <= it->first)
					byCUrrentLODLevel = 2;
			}

			SPatchRenderInfo info;
			info.patchNum = it->second;
			info.byLODLevel = byCUrrentLODLevel;
			info.bFogEnabled = true;
			allPatches.push_back(info);
		}

		__HardwareTransformPatch_RenderBatchedByTexture(allPatches);

		// Nidavelir-style: character/terrain shadows are applied IN terrain_ps color path
		// (ComputeCascadeShadow). The old DX11 ZERO/SRCCOLOR multiply pass painted a hard
		// black rectangle = cascade 0 footprint (~600u) — do NOT restore that path.

		// Wireframe debug
		if (m_bDrawWireFrame)
		{
			BYTE byWFLOD = 0;
			SelectIndexBuffer(0, &wPrimitiveCount, &ePrimitiveType);
			for (const auto& info : allPatches)
			{
				if (info.byLODLevel != byWFLOD)
				{
					byWFLOD = info.byLODLevel;
					SelectIndexBuffer(byWFLOD, &wPrimitiveCount, &ePrimitiveType);
				}
				DrawWireFrame(info.patchNum, wPrimitiveCount, ePrimitiveType);
			}
		}
	}
#endif

	SHADERMANAGER.SetFogEnabled(false);
	SHADERMANAGER.SetLightingEnabled(false);

	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.SetShaderResource(1, NULL);

	{
		float fr = ((dwFogColor >> 16) & 0xFF) / 255.0f;
		float fg = ((dwFogColor >> 8) & 0xFF) / 255.0f;
		float fb = (dwFogColor & 0xFF) / 255.0f;
		SHADERMANAGER.SetDiffuseColor(fr, fg, fb, 1.0f);
		SHADERMANAGER.CommitChanges();
	}

	SHADERMANAGER.SetFogEnabled(bFogEnable);
	SHADERMANAGER.SetLightingEnabled(true);

	std::sort(m_RenderedTextureNumVector.begin(), m_RenderedTextureNumVector.end());

	//////////////////////////////////////////////////////////////////////////
	// Restore complete render state

	SHADERMANAGER.PopState();

	EndTerrainShaderRender();

	// Render State & TextureStageState
	//////////////////////////////////////////////////////////////////////////
}

void CMapOutdoor::__HardwareTransformPatch_RenderPatchSplat(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType)
{
	assert(NULL != m_pTerrainPatchProxyList && "__HardwareTransformPatch_RenderPatchSplat");
	CTerrainPatchProxy* pTerrainPatchProxy = &m_pTerrainPatchProxyList[patchnum];

	if (!pTerrainPatchProxy->isUsed())
		return;

	long sPatchNum = pTerrainPatchProxy->GetPatchNum();
	if (sPatchNum < 0)
		return;

	BYTE ucTerrainNum = pTerrainPatchProxy->GetTerrainNum();
	if (0xFF == ucTerrainNum)
		return;

	CTerrain* pTerrain;
	if (!GetTerrainPointer(ucTerrainNum, &pTerrain))
		return;

	DWORD dwFogColor;
	if (mc_pEnvironmentData)
		dwFogColor = mc_pEnvironmentData->FogColor;
	else
		dwFogColor = 0xffffffff;

	WORD wCoordX, wCoordY;
	pTerrain->GetCoordinate(&wCoordX, &wCoordY);

	TTerrainSplatPatch& rTerrainSplatPatch = pTerrain->GetTerrainSplatPatch();

	Matrix matTexTransform, matSplatAlphaTexTransform, matSplatColorTexTransform;
	m_matWorldForCommonUse._41 = -(float)(wCoordX * CTerrainImpl::TERRAIN_XSIZE);
	m_matWorldForCommonUse._42 = (float)(wCoordY * CTerrainImpl::TERRAIN_YSIZE);
	MatrixMultiply(&matTexTransform, &m_matViewInverse, &m_matWorldForCommonUse);
	MatrixMultiply(&matSplatAlphaTexTransform, &matTexTransform, &m_matSplatAlpha);
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &matSplatAlphaTexTransform);

	Matrix matTiling;
	MatrixScaling(&matTiling, 1.0f / 640.0f, -1.0f / 640.0f, 0.0f);
	matTiling._41 = 0.0f;
	matTiling._42 = 0.0f;

	// DX11 terrain_vs uses mul(worldPos, matTexture0). DX9 FF used
	// ViewInverse * tiling with CAMERASPACEPOSITION (cancels to world*tiling).
	// Passing ViewInverse here makes UVs swim with the camera/character.
	matSplatColorTexTransform = matTiling;
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &matSplatColorTexTransform);

	SHADERMANAGER.SetMaterialParams(1.0f / 640.0f, -1.0f / 640.0f, 0.0f, 0.0f);

	Matrix matWorldOffsetForShader;
	MatrixIdentity(&matWorldOffsetForShader);
	matWorldOffsetForShader._41 = -(float)(wCoordX * CTerrainImpl::TERRAIN_XSIZE);  // Offset X to tile-local
	matWorldOffsetForShader._42 = (float)(wCoordY * CTerrainImpl::TERRAIN_YSIZE);   // Offset Y (positive, because worldPos.y is already negative)

	Matrix matSplatAlphaForShader;
	MatrixMultiply(&matSplatAlphaForShader, &matWorldOffsetForShader, &m_matSplatAlpha);
	SetTerrainShaderTextureTransforms(&matSplatColorTexTransform, &matSplatAlphaForShader);

	CGraphicVertexBuffer* pkVB = pTerrainPatchProxy->HardwareTransformPatch_GetVertexBufferPtr();
	if (!pkVB)
		return;

	SHADERMANAGER.SetVertexBuffer(0, pkVB->GetD3DVertexBuffer(), m_iPatchTerrainVertexSize);

	SHADERMANAGER.SetLightingEnabled(true);

	int iPrevRenderedSplatNum = m_iRenderedSplatNum;

#ifdef WORLD_EDITOR

	int nRenderTextureCount = 0;

	//	if (!m_bShowEntirePatchTextureCount && !(GetAsyncKeyState(VK_LCONTROL) & 0x8000) )
	if (1)
	{
		for (DWORD j = 1; j < pTerrain->GetNumTextures(); ++j)
		{
			TTerainSplat& rSplat = rTerrainSplatPatch.Splats[j];

			if (!rSplat.Active)
				continue;

			if (rTerrainSplatPatch.PatchTileCount[sPatchNum][j] == 0)
				continue;

			++nRenderTextureCount;
		}

		DWORD dwParticleColor = SHADERMANAGER.GetParticleColor();

		static int DefaultTCT = 8;
		int TextureCountThreshold = DefaultTCT;
		DWORD dwTFactor = 0xFFFFFFFF;

		if (GetAsyncKeyState(VK_LSHIFT) & 0x8000)
		{
			if (GetAsyncKeyState(VK_1) & 0x8000)
			{
				TextureCountThreshold = 2;
				dwTFactor = 0xFF0000FF;
			}
			else if (GetAsyncKeyState(VK_2) & 0x8000)
			{
				TextureCountThreshold = 3;
				dwTFactor = 0xFF00FF00;
			}
			else if (GetAsyncKeyState(VK_3) & 0x8000)
			{
				TextureCountThreshold = 4;
				dwTFactor = 0xFF00FFFF;
			}
			else if (GetAsyncKeyState(VK_4) & 0x8000)
			{
				TextureCountThreshold = 5;
				dwTFactor = 0xFFFF0000;
			}
			else if (GetAsyncKeyState(VK_5) & 0x8000)
			{
				TextureCountThreshold = 6;
				dwTFactor = 0xFFFFFF00;
			}
			else if (GetAsyncKeyState(VK_6) & 0x8000)
			{
				TextureCountThreshold = 7;
				dwTFactor = 0xFFFF00ff;
			}
			// new stuff
			else if (GetAsyncKeyState(VK_8) & 0x8000)
			{
				TextureCountThreshold = DefaultTCT = 8;
				dwTFactor = 0xFFFFFFFF;
			}
			else if (GetAsyncKeyState(VK_0) & 0x8000)
			{
				TextureCountThreshold = DefaultTCT = 255;
				dwTFactor = 0xFFFFFFFF;
			}

		}

		if (nRenderTextureCount >= TextureCountThreshold)
		{
			SHADERMANAGER.SetParticleColor(dwTFactor);
			SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
			SHADERMANAGER.SetParticleColor(dwParticleColor);
		}
		else
		{
			if (0 < rTerrainSplatPatch.PatchTileCount[sPatchNum][0])
			{
				DWORD dwParticleColorFor0Texture = SHADERMANAGER.GetParticleColor();
				SHADERMANAGER.SetParticleColor(0xFF88FF88);
				SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
				SHADERMANAGER.SetParticleColor(dwParticleColorFor0Texture);
			}

			for (DWORD j = 1; j < pTerrain->GetNumTextures(); ++j)
			{
				TTerainSplat& rSplat = rTerrainSplatPatch.Splats[j];

				if (!rSplat.Active)
					continue;

				DWORD dwTextureCount = rTerrainSplatPatch.PatchTileCount[sPatchNum][j];
				if (dwTextureCount == 0)
					continue;

				DWORD dwParticleColorForTextureBalance = 0xFFFFFFFF;

				if (!(GetAsyncKeyState(VK_LSHIFT) & 0x8000))
				{
					const TTerrainTexture& rTexture = m_TextureSet.GetTexture(j);

					MatrixMultiply(&matSplatColorTexTransform, &m_matViewInverse, &rTexture.m_matTransform);
					SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &matSplatColorTexTransform);

					SHADERMANAGER.SetMaterialParams(rTexture.m_matTransform._11, rTexture.m_matTransform._22, 0.0f, 0.0f);

					SHADERMANAGER.SetShaderResource(0, rTexture.pd3dTexture);
					SHADERMANAGER.SetShaderResource(1, rSplat.pd3dTexture);
					SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
				}
				else
				{
					if (dwTextureCount < 71)
					{
						dwParticleColorForTextureBalance = SHADERMANAGER.GetParticleColor();
						if (dwTextureCount < 51)
							SHADERMANAGER.SetParticleColor(0xFFFF0000);
						else
							SHADERMANAGER.SetParticleColor(0xFF0000FF);
						SHADERMANAGER.SetDefaultTexture(0);
					}
					else
					{
						const TTerrainTexture& rTexture = m_TextureSet.GetTexture(j);

						MatrixMultiply(&matSplatColorTexTransform, &m_matViewInverse, &rTexture.m_matTransform);
						SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &matSplatColorTexTransform);

						SHADERMANAGER.SetMaterialParams(rTexture.m_matTransform._11, rTexture.m_matTransform._22, 0.0f, 0.0f);

						SHADERMANAGER.SetShaderResource(0, rTexture.pd3dTexture);
					}
					SHADERMANAGER.SetShaderResource(1, rSplat.pd3dTexture);
					SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
					if (dwTextureCount < 71)
					{
						SHADERMANAGER.SetParticleColor(dwParticleColorForTextureBalance);
					}
				}

				std::vector<int>::iterator aIterator = std::find(m_RenderedTextureNumVector.begin(), m_RenderedTextureNumVector.end(), (int)j);
				if (aIterator == m_RenderedTextureNumVector.end())
					m_RenderedTextureNumVector.push_back(j);
				++m_iRenderedSplatNum;
				if (m_iRenderedSplatNum >= m_iSplatLimit)
					break;
			}
		}
	}
	else
	{
		int TextureCountThreshold = 6;
		DWORD dwTFactor = 0xFFFF00FF;

		if (GetAsyncKeyState(VK_LSHIFT) & 0x8000)
		{
			if (GetAsyncKeyState(VK_1) & 0x8000)
			{
				TextureCountThreshold = 1;
				dwTFactor = 0xFF0000FF;
			}
			else if (GetAsyncKeyState(VK_2) & 0x8000)
			{
				TextureCountThreshold = 2;
				dwTFactor = 0xFF00FF00;
			}
			else if (GetAsyncKeyState(VK_3) & 0x8000)
			{
				TextureCountThreshold = 3;
				dwTFactor = 0xFF00FFFF;
			}
			else if (GetAsyncKeyState(VK_4) & 0x8000)
			{
				TextureCountThreshold = 4;
				dwTFactor = 0xFFFF0000;
			}
			else if (GetAsyncKeyState(VK_5) & 0x8000)
			{
				TextureCountThreshold = 5;
				dwTFactor = 0xFFFFFF00;
			}
		}

		for (DWORD j = 1; j < pTerrain->GetNumTextures(); ++j)
		{
			TTerainSplat& rSplat = rTerrainSplatPatch.Splats[j];

			if (!rSplat.Active)
				continue;

			if (rTerrainSplatPatch.PatchTileCount[sPatchNum][j] == 0)
				continue;

			DWORD dwParticleColor;

			if (nRenderTextureCount >= TextureCountThreshold)
			{
				dwParticleColor = SHADERMANAGER.GetParticleColor();
				SHADERMANAGER.SetParticleColor(dwTFactor);
				SHADERMANAGER.SetDefaultTexture(0);
			}
			else
			{
				const TTerrainTexture& rTexture = m_TextureSet.GetTexture(j);

				MatrixMultiply(&matSplatColorTexTransform, &m_matViewInverse, &rTexture.m_matTransform);
				SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &matSplatColorTexTransform);

				SHADERMANAGER.SetMaterialParams(rTexture.m_matTransform._11, rTexture.m_matTransform._22, 0.0f, 0.0f);

				SHADERMANAGER.SetShaderResource(0, rTexture.pd3dTexture);
			}
			SHADERMANAGER.SetShaderResource(1, rSplat.pd3dTexture);
			SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
			if (nRenderTextureCount >= TextureCountThreshold)
			{
				SHADERMANAGER.SetParticleColor(dwParticleColor);
			}

			++nRenderTextureCount;

			std::vector<int>::iterator aIterator = std::find(m_RenderedTextureNumVector.begin(), m_RenderedTextureNumVector.end(), (int)j);
			if (aIterator == m_RenderedTextureNumVector.end())
				m_RenderedTextureNumVector.push_back(j);
			++m_iRenderedSplatNum;
			if (m_iRenderedSplatNum >= m_iSplatLimit)
				break;

		}
	}

#else

	bool isFirst = true;
	for (DWORD j = 1; j < pTerrain->GetNumTextures(); ++j)
	{
		TTerainSplat& rSplat = rTerrainSplatPatch.Splats[j];

		if (!rSplat.Active)
			continue;

		if (rTerrainSplatPatch.PatchTileCount[sPatchNum][j] == 0)
			continue;

		TTerrainTexture& rTexture = const_cast<TTerrainTexture&>(m_TextureSet.GetTexture(j));

		matSplatColorTexTransform = rTexture.m_matTransform;
		SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &matSplatColorTexTransform);

		SHADERMANAGER.SetMaterialParams(rTexture.m_matTransform._11, rTexture.m_matTransform._22, 12.0f, isFirst ? 1.0f : 0.0f);

		SetTerrainShaderTextureTransforms(&matSplatColorTexTransform, NULL);

		SHADERMANAGER.SetShaderResource(0, rTexture.pd3dTexture);
		SHADERMANAGER.SetShaderResource(1, rSplat.pd3dTexture);

		// v130: look up once even with normal maps OFF - the same lookup loads
		// the surface maps (_roughness / _ao / _height).
		if (!rTexture.bNormalMapLookupDone)
			TerrainTextureNormal_EnsureLoaded(rTexture, (int)j);
		// Per-tile normal map (grass.dds -> grass_n.dds). Toggle OFF = flat.
		if (Frustum::Instance().fTerrainNormalMapEnable < 0.5f)
		{
			SHADERMANAGER.SetFlatNormalTexture(6);
		}
		else
		{
			if (rTexture.pd3dNormalTexture)
				SHADERMANAGER.SetShaderResource(6, rTexture.pd3dNormalTexture);
			else
				SHADERMANAGER.SetFlatNormalTexture(6);
		}

		if (auto* context = SHADERMANAGER.GetActiveContext())
			context->PSSetShaderResources(65, _countof(rTexture.SurfaceTextures), rTexture.SurfaceTextures);
		SHADERMANAGER.SetMaterialParams(rTexture.m_matTransform._11, rTexture.m_matTransform._22, 12.0f,
			static_cast<float>(TerrainTextureFlags(rTexture.pd3dTexture, rTexture.pd3dNormalTexture)));

		// Re-push specular/normals each splat — mesh SetSpecularTune shares vPBRParams.z/w.
		{
			float specUp = Frustum::Instance().fLightSpecularPower * 1.6f;
			if (Frustum::Instance().IsSnowMap())
				specUp = Frustum::Instance().fLightSpecularPower * 3.0f;
			if (specUp < 0.0f) specUp = 0.0f;
			if (specUp > 6.0f) specUp = 6.0f;
			float nStr = Frustum::Instance().fTerrainNormalStrength;
			if (nStr < 0.50f) nStr = 0.50f;
			if (nStr > 1.50f) nStr = 1.50f;
			float lightSc = Frustum::Instance().userTerrainLightScale;
			if (lightSc < 0.25f) lightSc = 0.25f;
			if (lightSc > 1.50f) lightSc = 1.50f;
			SHADERMANAGER.SetTerrainVisualParams(
				Frustum::Instance().fTerrainNormalMapEnable >= 0.5f ? 1.0f : 0.0f,
				nStr,
				lightSc,
				specUp);
			SHADERMANAGER.SetMaterial(12.0f);
			// Force raw slider on per-frame CB every splat (backup for terrain_ps)
			SHADERMANAGER.SetGlobalSpecularLightPower(Frustum::Instance().fLightSpecularPower);

			static DWORD s_dwLastSplatSpecDbg = 0;
			const DWORD nowSplat = GetTickCount();
			if (nowSplat - s_dwLastSplatSpecDbg > 1000)
			{
				s_dwLastSplatSpecDbg = nowSplat;
				SHADERMANAGER.DebugLogSpecularLight("HTP_SplatRePush", Frustum::Instance().fLightSpecularPower, specUp);
			}
		}

		SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
		isFirst = false;

		std::vector<int>::iterator aIterator = std::find(m_RenderedTextureNumVector.begin(), m_RenderedTextureNumVector.end(), (int)j);
		if (aIterator == m_RenderedTextureNumVector.end())
			m_RenderedTextureNumVector.push_back(j);
		++m_iRenderedSplatNum;
		if (m_iRenderedSplatNum >= m_iSplatLimit)
			break;

	}

#endif

#ifdef WORLD_EDITOR
	if (m_bDrawShadow && m_bDrawChrShadow && m_lpCharacterShadowMapTexture)
	{
		SHADERMANAGER.PushState();

		SHADERMANAGER.SetLightingEnabled(true);

		SHADERMANAGER.SetFogColor(0xFFFFFFFF);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_ZERO);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_SRCCOLOR);

		SHADERMANAGER.SetDefaultTexture(0);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);

		SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &m_matDynamicShadow);
		SHADERMANAGER.SetShaderResource(1, m_lpCharacterShadowMapTexture);
		SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
		SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSV, ADDRESS_CLAMP);

		Matrix matIdentity;
		MatrixIdentity(&matIdentity);
		SetTerrainShaderTextureTransforms(&matIdentity, &m_matDynamicShadow);

		SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 1.0f, 0.0f);

		SHADERMANAGER.SetShadowTextures(m_lpShadowMapSRV[3], m_lpShadowMapSRV[0]);
		SHADERMANAGER.SetShadowMidFarTextures(m_lpShadowMapSRV[1], m_lpShadowMapSRV[2]);

		SHADERMANAGER.CommitChanges();

		ms_faceCount += wPrimitiveCount;
		SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
		++m_iRenderedSplatNum;

		SHADERMANAGER.PopState();
	}
#endif
	++m_iRenderedPatchNum;

	int iCurRenderedSplatNum = m_iRenderedSplatNum - iPrevRenderedSplatNum;

	m_iRenderedSplatNumSqSum += iCurRenderedSplatNum * iCurRenderedSplatNum;
}

void CMapOutdoor::__HardwareTransformPatch_RenderPatchNone(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType)
{
	assert(NULL != m_pTerrainPatchProxyList && "__HardwareTransformPatch_RenderPatchNone");
	CTerrainPatchProxy* pTerrainPatchProxy = &m_pTerrainPatchProxyList[patchnum];

	if (!pTerrainPatchProxy->isUsed())
		return;

	CGraphicVertexBuffer* pkVB = pTerrainPatchProxy->HardwareTransformPatch_GetVertexBufferPtr();
	if (!pkVB)
		return;

	SHADERMANAGER.SetVertexBuffer(0, pkVB->GetD3DVertexBuffer(), m_iPatchTerrainVertexSize);
	SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
}

void CMapOutdoor::__RenderTerrainShadowPass(long patchnum, WORD wPrimitiveCount, EPrimitiveTopology ePrimitiveType)
{
	if (!m_pTerrainPatchProxyList)
		return;

	CTerrainPatchProxy* pProxy = &m_pTerrainPatchProxyList[patchnum];
	if (!pProxy->isUsed())
		return;

	CGraphicVertexBuffer* pkVB = pProxy->HardwareTransformPatch_GetVertexBufferPtr();
	if (!pkVB)
		return;

	SHADERMANAGER.SetVertexBuffer(0, pkVB->GetD3DVertexBuffer(), m_iPatchTerrainVertexSize);
	SHADERMANAGER.CommitChanges();

	ms_faceCount += wPrimitiveCount;
	SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
	++m_iRenderedSplatNum;
}

// ---------------------------------------------------------------------------
// Single-pass multi-layer terrain (terrain_ps TerrainMultiLayerMaterial).
// One draw per patch composites up to TERRAIN_SP_MAX_LAYERS splat layers in the
// shader; the old path re-ran the full terrain shader (POM, CSM, spec, puddles,
// fog) once per covering layer (~3.5x the screen in town).
// ---------------------------------------------------------------------------
#ifndef TERRAIN_SINGLE_PASS
#define TERRAIN_SINGLE_PASS 1
#endif
namespace
{
	enum { TERRAIN_SP_MAX_LAYERS = 8, TERRAIN_SP_SLOT_COLOR = 9, TERRAIN_SP_SLOT_SPLAT = 17, TERRAIN_SP_SLOT_NORMAL = 25 };

	struct STerrainLayerCB
	{
		UINT  info[4];                         // x = layer count, y = max aniso
		float u[TERRAIN_SP_MAX_LAYERS][4];
		float v[TERRAIN_SP_MAX_LAYERS][4];
	};
	static_assert(sizeof(STerrainLayerCB) % 16 == 0, "CB size must be 16-byte aligned");

	ID3D11Buffer* s_pTerrainLayerCB = nullptr;
	ID3D11Device* s_pTerrainLayerCBDevice = nullptr;

	ID3D11Buffer* TerrainLayerCB_Get(ID3D11Device* pDev)
	{
		if (s_pTerrainLayerCB && s_pTerrainLayerCBDevice == pDev)
			return s_pTerrainLayerCB;
		if (s_pTerrainLayerCB)
		{
			s_pTerrainLayerCB->Release();
			s_pTerrainLayerCB = nullptr;
		}
		s_pTerrainLayerCBDevice = pDev;
		if (!pDev)
			return nullptr;
		D3D11_BUFFER_DESC d = {};
		d.ByteWidth = sizeof(STerrainLayerCB);
		d.Usage = D3D11_USAGE_DYNAMIC;
		d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if (FAILED(pDev->CreateBuffer(&d, nullptr, &s_pTerrainLayerCB)))
			s_pTerrainLayerCB = nullptr;
		return s_pTerrainLayerCB;
	}

	bool TerrainLayerCB_Write(ID3D11DeviceContext* pCtx, ID3D11Buffer* pCB, const STerrainLayerCB& data)
	{
		D3D11_MAPPED_SUBRESOURCE ms;
		if (FAILED(pCtx->Map(pCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &ms)))
			return false;
		memcpy(ms.pData, &data, sizeof(data));
		pCtx->Unmap(pCB, 0);
		return true;
	}
}

void CMapOutdoor::__HardwareTransformPatch_RenderBatchedByTexture(
	const std::vector<SPatchRenderInfo>& patches)
{
	SHADERMANAGER.PushState();
	const auto& terrainSettings = Frustum::Instance();
	const float specularScale = terrainSettings.IsSnowMap() ? 3.0f : 1.6f;
	SHADERMANAGER.SetTerrainVisualParams(
		terrainSettings.fTerrainNormalMapEnable >= 0.5f ? 1.0f : 0.0f,
		std::clamp(terrainSettings.fTerrainNormalStrength, 0.50f, 1.50f),
		std::clamp(terrainSettings.userTerrainLightScale, 0.25f, 1.50f),
		std::clamp(terrainSettings.fLightSpecularPower * specularScale, 0.0f, 6.0f));
	// Extended texture/patch pair with LOD and fog info
	struct STexturePatchPair
	{
		DWORD dwTextureIdx;
		long  patchNum;
		ID3D11ShaderResourceView* pColorTex;
		ID3D11ShaderResourceView* pSplatTex;
		ID3D11ShaderResourceView* pNormalTex;
		ID3D11ShaderResourceView* surface[4];
		unsigned textureFlags;
		Matrix matColorTransform;
		float fTileScaleU;
		float fTileScaleV;
		BYTE  byLODLevel;
		bool  bFogEnabled;
		bool  bFirst;        // base (opaque) layer of its patch — precomputed, no hash lookups in sort
		BYTE  byTerrainNum;
	};

	std::vector<STexturePatchPair> texPatchPairs;
	texPatchPairs.reserve(patches.size() * 4);  // ~4 textures per patch average

	for (const auto& patchInfo : patches)
	{
		long patchnum = patchInfo.patchNum;
		if (!m_pTerrainPatchProxyList)
			continue;

		CTerrainPatchProxy* pProxy = &m_pTerrainPatchProxyList[patchnum];
		if (!pProxy->isUsed())
			continue;

		long sPatchNum = pProxy->GetPatchNum();
		if (sPatchNum < 0)
			continue;

		BYTE ucTerrainNum = pProxy->GetTerrainNum();
		if (ucTerrainNum == 0xFF)
			continue;

		CTerrain* pTerrain;
		if (!GetTerrainPointer(ucTerrainNum, &pTerrain))
			continue;

		TTerrainSplatPatch& rSplatPatch = pTerrain->GetTerrainSplatPatch();

		for (DWORD j = 1; j < pTerrain->GetNumTextures(); ++j)
		{
			TTerainSplat& rSplat = rSplatPatch.Splats[j];
			if (!rSplat.Active)
				continue;
			if (rSplatPatch.PatchTileCount[sPatchNum][j] == 0)
				continue;

			const TTerrainTexture& rTextureConst = m_TextureSet.GetTexture(j);
			TTerrainTexture& rTexture = const_cast<TTerrainTexture&>(rTextureConst);
			// EnsureLoaded already caches the result; skip the call after lookup.
			if (!rTexture.bNormalMapLookupDone)
				TerrainTextureNormal_EnsureLoaded(rTexture, (int)j);

			STexturePatchPair pair;
			pair.dwTextureIdx = j;
			pair.patchNum = patchnum;
			pair.pColorTex = rTexture.pd3dTexture;
			pair.pSplatTex = rSplat.pd3dTexture;
			pair.pNormalTex = rTexture.pd3dNormalTexture;
			memcpy(pair.surface, rTexture.SurfaceTextures, sizeof(pair.surface));
			pair.textureFlags = TerrainTextureFlags(pair.pColorTex, pair.pNormalTex);
			pair.fTileScaleU = rTexture.m_matTransform._11;
			pair.fTileScaleV = rTexture.m_matTransform._22;
			pair.byLODLevel = patchInfo.byLODLevel;
			pair.bFogEnabled = patchInfo.bFogEnabled;
			pair.bFirst = false;
			pair.byTerrainNum = ucTerrainNum;

			// World-space tiling only (see __HardwareTransformPatch_RenderPatchSplat).
			pair.matColorTransform = rTexture.m_matTransform;

			texPatchPairs.push_back(pair);
		}
	}

	// Pairs of one patch are pushed consecutively with ascending texture index, so the
	// first pair of each patch run IS its base layer. Precompute it once: the old sort
	// comparator and IsFirstLayer did 2-4 unordered_map lookups per call (render_draw_cost:
	// ~200 us CPU before the first terrain draw).
	for (size_t i = 0; i < texPatchPairs.size(); ++i)
		texPatchPairs[i].bFirst = (i == 0) || (texPatchPairs[i - 1].patchNum != texPatchPairs[i].patchNum);

#if TERRAIN_SINGLE_PASS
	ID3D11DeviceContext* pSPCtx = SHADERMANAGER.GetActiveContext();
	ID3D11Buffer* pSPCB = TerrainLayerCB_Get(SHADERMANAGER.GetDevice());
	if (pSPCtx && pSPCB && !texPatchPairs.empty())
	{
		// Sampler s0 decides the hardware mip pick; the shader rebuilds it from
		// explicit gradients, so it needs the same anisotropy.
		UINT uMaxAniso = 1;
		{
			ID3D11SamplerState* pS0 = nullptr;
			pSPCtx->PSGetSamplers(0, 1, &pS0);
			if (pS0)
			{
				D3D11_SAMPLER_DESC sd;
				pS0->GetDesc(&sd);
				if (sd.Filter == D3D11_FILTER_ANISOTROPIC || sd.Filter == D3D11_FILTER_COMPARISON_ANISOTROPIC)
					uMaxAniso = (sd.MaxAnisotropy < 1) ? 1 : sd.MaxAnisotropy;
				pS0->Release();
			}
		}
		ID3D11ShaderResourceView* pFlatNormal = SHADERMANAGER.GetFlatNormalSRV();
		const bool bNormalsOn = Frustum::Instance().fTerrainNormalMapEnable >= 0.5f;

		pSPCtx->PSSetConstantBuffers(10, 1, &pSPCB);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);

		std::vector<STexturePatchPair> legacyPairs;
		ID3D11ShaderResourceView* aLastSRV[TERRAIN_SP_MAX_LAYERS * 7];
		for (int s = 0; s < TERRAIN_SP_MAX_LAYERS * 7; ++s)
			aLastSRV[s] = (ID3D11ShaderResourceView*)~0ull; // water_ps owns t9/t10 between frames
		BYTE bySPLod = 0xFF;
		WORD wSPPrim = 0;
		EPrimitiveTopology eSPTopo = TOPOLOGY_TRIANGLELIST;
		BYTE bySPTerrain = 0xFF;
		bool bSPStop = false;

		size_t i0 = 0;
		while (i0 < texPatchPairs.size())
		{
			size_t i1 = i0 + 1;
			while (i1 < texPatchPairs.size() && texPatchPairs[i1].patchNum == texPatchPairs[i0].patchNum)
				++i1;
			const size_t nLayers = i1 - i0;
			if (bSPStop || nLayers > (size_t)TERRAIN_SP_MAX_LAYERS)
			{
				if (!bSPStop)
					legacyPairs.insert(legacyPairs.end(), texPatchPairs.begin() + i0, texPatchPairs.begin() + i1);
				i0 = i1;
				continue;
			}

			const STexturePatchPair& base = texPatchPairs[i0];
			CTerrainPatchProxy* pProxy = &m_pTerrainPatchProxyList[base.patchNum];
			CGraphicVertexBuffer* pkVB = pProxy->HardwareTransformPatch_GetVertexBufferPtr();
			if (!pkVB)
			{
				i0 = i1;
				continue;
			}

			STerrainLayerCB cb = {};
			cb.info[0] = (UINT)nLayers;
			cb.info[1] = uMaxAniso;
			ID3D11ShaderResourceView* aSRV[TERRAIN_SP_MAX_LAYERS * 7] = {};
			for (size_t l = 0; l < nLayers; ++l)
			{
				const STexturePatchPair& p = texPatchPairs[i0 + l];
				const Matrix& t = p.matColorTransform;
				// Row-vector convention of terrain_vs mul(worldPos, matTexture0).
				cb.u[l][0] = t._11; cb.u[l][1] = t._21; cb.u[l][2] = t._31; cb.u[l][3] = t._41;
				cb.v[l][0] = t._12; cb.v[l][1] = t._22; cb.v[l][2] = t._32; cb.v[l][3] = t._42;
				aSRV[l] = p.pColorTex;
				cb.info[2] |= (p.textureFlags & 1u) << l;
				cb.info[2] |= ((p.textureFlags >> 2) & 1u) << (l + 8);
				cb.info[3] |= ((p.textureFlags >> 1) & 1u) << l;
				aSRV[TERRAIN_SP_MAX_LAYERS + l] = p.pSplatTex;
				aSRV[TERRAIN_SP_MAX_LAYERS * 2 + l] = (bNormalsOn && p.pNormalTex) ? p.pNormalTex : pFlatNormal;
				for (size_t channel = 0; channel < _countof(p.surface); ++channel)
					aSRV[TERRAIN_SP_MAX_LAYERS * (3 + channel) + l] = p.surface[channel];
			}
			if (!TerrainLayerCB_Write(pSPCtx, pSPCB, cb))
			{
				legacyPairs.insert(legacyPairs.end(), texPatchPairs.begin() + i0, texPatchPairs.begin() + i1);
				i0 = i1;
				continue;
			}

			// Bind only changed ranges (layers 1..n of neighbouring patches often match).
			for (int grp = 0; grp < 7; ++grp)
			{
				ID3D11ShaderResourceView** pNew = &aSRV[grp * TERRAIN_SP_MAX_LAYERS];
				ID3D11ShaderResourceView** pOld = &aLastSRV[grp * TERRAIN_SP_MAX_LAYERS];
				if (memcmp(pNew, pOld, sizeof(ID3D11ShaderResourceView*) * TERRAIN_SP_MAX_LAYERS) != 0)
				{
					pSPCtx->PSSetShaderResources(TERRAIN_SP_SLOT_COLOR + grp * TERRAIN_SP_MAX_LAYERS, TERRAIN_SP_MAX_LAYERS, pNew);
					memcpy(pOld, pNew, sizeof(ID3D11ShaderResourceView*) * TERRAIN_SP_MAX_LAYERS);
				}
			}
			// t0 = base layer color: keeps the profiler / debug label meaningful.
			SHADERMANAGER.SetShaderResource(0, base.pColorTex);
			SHADERMANAGER.SetMaterialParams(base.fTileScaleU, base.fTileScaleV, 0.0f, 0.0f);

			if (base.byTerrainNum != bySPTerrain)
			{
				bySPTerrain = base.byTerrainNum;
				CTerrain* pTerrain;
				if (GetTerrainPointer(base.byTerrainNum, &pTerrain))
				{
					WORD wCoordX, wCoordY;
					pTerrain->GetCoordinate(&wCoordX, &wCoordY);
					Matrix matWorldOffsetForShader;
					MatrixIdentity(&matWorldOffsetForShader);
					matWorldOffsetForShader._41 = -(float)(wCoordX * CTerrainImpl::TERRAIN_XSIZE);
					matWorldOffsetForShader._42 = (float)(wCoordY * CTerrainImpl::TERRAIN_YSIZE);
					Matrix matSplatAlphaForShader;
					MatrixMultiply(&matSplatAlphaForShader, &matWorldOffsetForShader, &m_matSplatAlpha);
					SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &matSplatAlphaForShader);
					SetTerrainShaderTextureTransforms(&base.matColorTransform, &matSplatAlphaForShader);
				}
			}

			if (base.byLODLevel != bySPLod)
			{
				bySPLod = base.byLODLevel;
				SelectIndexBuffer(bySPLod, &wSPPrim, &eSPTopo);
			}
			SHADERMANAGER.SetVertexBuffer(0, pkVB->GetD3DVertexBuffer(), m_iPatchTerrainVertexSize);
			SHADERMANAGER.SetLightingEnabled(true);
			SHADERMANAGER.DrawIndexed(eSPTopo, 0, m_iPatchTerrainVertexCount, 0, wSPPrim);

			for (size_t l = 0; l < nLayers; ++l)
			{
				++m_iRenderedPatchNum;
				if (l > 0 && ++m_iRenderedSplatNum >= m_iSplatLimit)
					bSPStop = true;
			}
			i0 = i1;
		}

		// Patches with more layers than the shader holds: legacy layer-per-pass below.
		STerrainLayerCB cbOff = {};
		TerrainLayerCB_Write(pSPCtx, pSPCB, cbOff);
		texPatchPairs.swap(legacyPairs);
		if (texPatchPairs.empty())
		{
			if (bySPLod != 0xFF)
				SelectIndexBuffer(bySPLod, &wSPPrim, &eSPTopo);
			SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
			SHADERMANAGER.PopState();
			return;
		}
	}
#endif

	std::sort(texPatchPairs.begin(), texPatchPairs.end(),
		[](const STexturePatchPair& a, const STexturePatchPair& b) {
			if (a.bFirst != b.bFirst)
				return a.bFirst;  // first-pass pairs before secondary pairs
			if (a.bFogEnabled != b.bFogEnabled)
				return !a.bFogEnabled;  // fog-off before fog-on
			if (a.byLODLevel != b.byLODLevel)
				return a.byLODLevel < b.byLODLevel;
			if (a.dwTextureIdx != b.dwTextureIdx)
				return a.dwTextureIdx < b.dwTextureIdx;
			if (a.byTerrainNum != b.byTerrainNum)
				return a.byTerrainNum < b.byTerrainNum;
			return a.patchNum < b.patchNum;
		});

	bool bFogEnable = SHADERMANAGER.GetFogEnabled();
	bool bCurrentFog = true;
	// Keep atmospheric fog ON for all terrain patches (clear zone is per-pixel in terrain_ps).
	SHADERMANAGER.SetFogEnabled(bFogEnable);

	BYTE byCurrentLOD = 0;
	WORD wPrimitiveCount;
	EPrimitiveTopology ePrimitiveType;
	SelectIndexBuffer(0, &wPrimitiveCount, &ePrimitiveType);

	ID3D11ShaderResourceView* pLastColorTex = nullptr;
	ID3D11ShaderResourceView* pLastSplatTex = nullptr;
	ID3D11ShaderResourceView* pLastNormalTex = (ID3D11ShaderResourceView*)~0ull;
	BYTE byLastSplatAlphaTerrain = 0xFF;

	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	bool bBlendOn = false;
	(void)bCurrentFog;

	const UINT kVertsPerPatch = (UINT)m_iPatchTerrainVertexCount;
	const UINT kStride = (UINT)m_iPatchTerrainVertexSize;

	auto IsFirstLayer = [](const STexturePatchPair& p) -> bool
	{
		return p.bFirst;
	};

	auto HasCpuVerts = [&](const STexturePatchPair& p) -> bool
	{
		if (kVertsPerPatch == 0 || kStride == 0)
			return false;
		if (p.byLODLevel >= TERRAINPATCH_LODMAX)
			return false;
		if (m_terrainBatchTris[p.byLODLevel].size() < 3)
			return false;
		UINT uCount = 0;
		UINT uStride = 0;
		const void* pCpu = m_pTerrainPatchProxyList[p.patchNum].HardwareTransformPatch_GetCpuVertices(&uCount, &uStride);
		return pCpu && uCount == kVertsPerPatch && uStride == kStride;
	};

	auto ApplyPairState = [&](const STexturePatchPair& pair)
	{
		if (pair.byLODLevel != byCurrentLOD)
		{
			byCurrentLOD = pair.byLODLevel;
			SelectIndexBuffer(byCurrentLOD, &wPrimitiveCount, &ePrimitiveType);
		}

		const bool bIsFirstForPatch = IsFirstLayer(pair);
		if (!bIsFirstForPatch && !bBlendOn)
		{
			SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
			SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
			bBlendOn = true;
		}
		// vMaterialParams.z = 1 on alpha-blended splat layers: terrain_ps discards
		// pixels where this layer's splat weight is ~0 (they add nothing under
		// SRCALPHA/INVSRCALPHA) instead of running POM + CSM + spec + puddles for
		// them. Base layers (blend off) keep z = 0 and always shade.
		SHADERMANAGER.SetMaterialParams(pair.fTileScaleU, pair.fTileScaleV, bBlendOn ? 1.0f : 0.0f, static_cast<float>(pair.textureFlags));

		if (pair.pColorTex != pLastColorTex)
		{
			SHADERMANAGER.SetShaderResource(0, pair.pColorTex);
			SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &pair.matColorTransform);
			SetTerrainShaderTextureTransforms(&pair.matColorTransform, NULL);
			pLastColorTex = pair.pColorTex;
		}

		if (pair.pSplatTex != pLastSplatTex)
		{
			SHADERMANAGER.SetShaderResource(1, pair.pSplatTex);
			pLastSplatTex = pair.pSplatTex;
		}

		if (auto* context = SHADERMANAGER.GetActiveContext())
			context->PSSetShaderResources(65, _countof(pair.surface), pair.surface);

		if (pair.pNormalTex != pLastNormalTex)
		{
			if (pair.pNormalTex)
				SHADERMANAGER.SetShaderResource(6, pair.pNormalTex);
			else
				SHADERMANAGER.SetFlatNormalTexture(6);
			pLastNormalTex = pair.pNormalTex;
		}

		// All layers of one terrain use exactly the same alpha-space matrix.
		// A texture change affects MATRIX_TEXTURE0, not MATRIX_TEXTURE1.
		// Keep the first bind and every actual terrain transition unchanged.
		if (pair.byTerrainNum != byLastSplatAlphaTerrain)
		{
			CTerrain* pTerrain;
			if (GetTerrainPointer(pair.byTerrainNum, &pTerrain))
			{
				WORD wCoordX, wCoordY;
				pTerrain->GetCoordinate(&wCoordX, &wCoordY);

				Matrix matWorldOffsetForShader;
				MatrixIdentity(&matWorldOffsetForShader);
				matWorldOffsetForShader._41 = -(float)(wCoordX * CTerrainImpl::TERRAIN_XSIZE);
				matWorldOffsetForShader._42 = (float)(wCoordY * CTerrainImpl::TERRAIN_YSIZE);

				Matrix matSplatAlphaForShader;
				MatrixMultiply(&matSplatAlphaForShader, &matWorldOffsetForShader, &m_matSplatAlpha);
				SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &matSplatAlphaForShader);
				SetTerrainShaderTextureTransforms(NULL, &matSplatAlphaForShader);
				byLastSplatAlphaTerrain = pair.byTerrainNum;
			}
		}
	};

	auto NoteDrawn = [&](const STexturePatchPair& p) -> bool
	{
		++m_iRenderedPatchNum;
		if (!IsFirstLayer(p))
		{
			++m_iRenderedSplatNum;
			if (m_iRenderedSplatNum >= m_iSplatLimit)
				return false;
		}
		return true;
	};

	auto DrawSingle = [&](const STexturePatchPair& p) -> bool
	{
		CTerrainPatchProxy* pProxy = &m_pTerrainPatchProxyList[p.patchNum];
		CGraphicVertexBuffer* pkVB = pProxy->HardwareTransformPatch_GetVertexBufferPtr();
		if (!pkVB)
			return true;

		SelectIndexBuffer(p.byLODLevel, &wPrimitiveCount, &ePrimitiveType);
		byCurrentLOD = p.byLODLevel;
		SHADERMANAGER.SetVertexBuffer(0, pkVB->GetD3DVertexBuffer(), m_iPatchTerrainVertexSize);
		SHADERMANAGER.SetLightingEnabled(true);
		SHADERMANAGER.DrawIndexed(ePrimitiveType, 0, m_iPatchTerrainVertexCount, 0, wPrimitiveCount);
		return NoteDrawn(p);
	};

	static std::vector<BYTE> s_batchVerts;
	static std::vector<WORD> s_batchIndices;

	bool bStop = false;
	size_t iPair = 0;
	while (iPair < texPatchPairs.size() && !bStop)
	{
		const STexturePatchPair& pair = texPatchPairs[iPair];
		(void)pair.bFogEnabled;

		size_t runEnd = iPair + 1;
		while (runEnd < texPatchPairs.size())
		{
			const STexturePatchPair& next = texPatchPairs[runEnd];
			if (next.dwTextureIdx != pair.dwTextureIdx || next.byLODLevel != pair.byLODLevel)
				break;
			if (next.pColorTex != pair.pColorTex || next.pSplatTex != pair.pSplatTex || next.pNormalTex != pair.pNormalTex
				|| memcmp(next.surface, pair.surface, sizeof(pair.surface)) != 0)
				break;
			if (IsFirstLayer(next) != IsFirstLayer(pair))
				break;
			if (next.byTerrainNum != pair.byTerrainNum)
				break;
			++runEnd;
		}

		ApplyPairState(pair);

		const BYTE byLod = pair.byLODLevel;
		const UINT idxPerPatch = (byLod < TERRAINPATCH_LODMAX) ? (UINT)m_terrainBatchTris[byLod].size() : 0;
		UINT maxPatches = 1;
		if (idxPerPatch >= 3 && kVertsPerPatch && kStride)
		{
			const UINT bytesPerPatchV = kStride * kVertsPerPatch;
			const UINT bytesPerPatchI = idxPerPatch * (UINT)sizeof(WORD);
			UINT byVB = bytesPerPatchV ? (CShaderManager::DYNAMIC_VB_SIZE / bytesPerPatchV) : 1;
			UINT byIB = bytesPerPatchI ? (CShaderManager::DYNAMIC_IB_SIZE / bytesPerPatchI) : 1;
			UINT by16 = 65535u / kVertsPerPatch;
			maxPatches = byVB;
			if (byIB < maxPatches)
				maxPatches = byIB;
			if (by16 < maxPatches)
				maxPatches = by16;
			if (maxPatches < 2)
				maxPatches = 1;
		}

		size_t k = iPair;
		while (k < runEnd && !bStop)
		{
			const bool bCanMerge = maxPatches >= 2 && HasCpuVerts(texPatchPairs[k]) && (k + 1 < runEnd) && HasCpuVerts(texPatchPairs[k + 1]);
			if (!bCanMerge)
			{
				if (!DrawSingle(texPatchPairs[k]))
					bStop = true;
				++k;
				continue;
			}

			size_t chunkEnd = k + 1;
			while (chunkEnd < runEnd && (chunkEnd - k) < maxPatches && HasCpuVerts(texPatchPairs[chunkEnd]))
				++chunkEnd;

			const UINT chunkCount = (UINT)(chunkEnd - k);
			const UINT vertCount = chunkCount * kVertsPerPatch;
			const UINT indexCount = chunkCount * idxPerPatch;
			s_batchVerts.resize((size_t)vertCount * kStride);
			s_batchIndices.resize(indexCount);

			BYTE* pDstV = s_batchVerts.data();
			WORD* pDstI = s_batchIndices.data();
			const WORD* pSrcI = m_terrainBatchTris[byLod].data();
			UINT base = 0;
			bool bFilled = true;
			for (size_t c = k; c < chunkEnd; ++c)
			{
				UINT uCount = 0;
				UINT uStride = 0;
				const void* pCpu = m_pTerrainPatchProxyList[texPatchPairs[c].patchNum].HardwareTransformPatch_GetCpuVertices(&uCount, &uStride);
				if (!pCpu || uCount != kVertsPerPatch || uStride != kStride)
				{
					bFilled = false;
					break;
				}
				memcpy(pDstV, pCpu, (size_t)kVertsPerPatch * kStride);
				pDstV += (size_t)kVertsPerPatch * kStride;
				for (UINT n = 0; n < idxPerPatch; ++n)
					*pDstI++ = (WORD)(pSrcI[n] + base);
				base += kVertsPerPatch;
			}

			if (!bFilled || indexCount < 3 || (indexCount % 3) != 0)
			{
				for (size_t c = k; c < chunkEnd && !bStop; ++c)
				{
					if (!DrawSingle(texPatchPairs[c]))
						bStop = true;
				}
			}
			else
			{
				SHADERMANAGER.SetLightingEnabled(true);
				SHADERMANAGER.DrawIndexedDynamic(
					TOPOLOGY_TRIANGLELIST,
					0,
					vertCount,
					indexCount / 3,
					s_batchIndices.data(),
					DXGI_FORMAT_R16_UINT,
					s_batchVerts.data(),
					kStride);
				for (size_t c = k; c < chunkEnd && !bStop; ++c)
				{
					if (!NoteDrawn(texPatchPairs[c]))
						bStop = true;
				}
			}
			k = chunkEnd;
		}

		iPair = runEnd;
	}

	SelectIndexBuffer(byCurrentLOD, &wPrimitiveCount, &ePrimitiveType);
	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f); // drop the splat-discard flag
	SHADERMANAGER.PopState();
}

void CMapOutdoor::__RenderTerrain_RenderHardwareTransformPatchOriginal()
{
	__RenderTerrain_RenderHardwareTransformPatch();
}
