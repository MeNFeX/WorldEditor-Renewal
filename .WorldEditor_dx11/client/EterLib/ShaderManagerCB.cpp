#include "StdAfx.h"
#include "ShaderManager.h"
#include "SkyBox.h"
#include "Camera.h"
#include "../SphereLib/frustum.h"
#include "../eterBase/Debug.h"
#include "../eterBase/ClientPath.h"
#include "../eterBase/ClientDebugFiles.h"
#include <stdio.h>
#include <math.h>

// ---------------------------------------------------------------------------
// v130: surface-map tuning constant buffer (b11). Layout must match
// CBSurfaceTune in terrain_ps.hlsl / mesh_vtf_ps.hlsl / vegetation_vs.hlsl.
// ---------------------------------------------------------------------------
namespace
{
	struct SSurfaceTuneCB
	{
		float tune[3][12];   // [target][channel], 3 float4 per target (0 terrain, 1 tree, 2 tree extra / wind)
		float control[4];    // x = 1 (bound), y = debug view
		float building[12]; // append after control to preserve b11 offsets
	};
	struct SSurfaceTuneState
	{
		SSurfaceTuneCB cb;
		ID3D11Buffer* pCB = nullptr;
		bool dirty = true;
		SSurfaceTuneState()
		{
			for (int t = 0; t < 3; ++t)
				for (int c = 0; c < 12; ++c)
					cb.tune[t][c] = 1.0f;
			for (float& value : cb.building) value = 1.0f;
			cb.control[0] = 1.0f;
			cb.control[1] = 0.0f;
			cb.control[2] = 0.0f;
			cb.control[3] = 0.0f;
		}
	};
	SSurfaceTuneState& SurfaceTune()
	{
		static SSurfaceTuneState s;
		return s;
	}
}

void CShaderManager::SetSurfaceTune(int target, int channel, float value)
{
	if (target < 0 || target > 3 || channel < 0 || channel >= 12)
		return;
	if (value < 0.0f) value = 0.0f;
	if (value > 99.0f) value = 99.0f; // F12 tree material sliders go up to 99
	auto& s = SurfaceTune();
	float& current = target == 3 ? s.cb.building[channel] : s.cb.tune[target][channel];
	if (current != value)
	{
		current = value;
		s.dirty = true;
	}
}

float CShaderManager::GetSurfaceTune(int target, int channel)
{
	if (target < 0 || target > 3 || channel < 0 || channel >= 12)
		return 1.0f;
	const auto& cb = SurfaceTune().cb;
	return target == 3 ? cb.building[channel] : cb.tune[target][channel];
}

void CShaderManager::SetSurfaceDebugView(int mode)
{
	if (mode < 0) mode = 0;
	if (mode > 10) mode = 10;
	auto& s = SurfaceTune();
	if (s.cb.control[1] != (float)mode)
	{
		s.cb.control[1] = (float)mode;
		s.dirty = true;
	}
}

int CShaderManager::GetSurfaceDebugView() const
{
	return (int)(SurfaceTune().cb.control[1] + 0.5f);
}

void CShaderManager::BindSurfaceTune()
{
	auto& s = SurfaceTune();
	ID3D11DeviceContext* pCtx = GetActiveContext();
	if (!pCtx || !m_pDevice)
		return;
	// The graphics preset sets dynamicLight independently of the current pass's lights.
	const float classicLighting = Frustum::Instance().dynamicLight == 0 ? 1.0f : 0.0f;
	if (s.cb.control[2] != classicLighting)
	{
		s.cb.control[2] = classicLighting;
		s.dirty = true;
	}
	if (!s.pCB)
	{
		D3D11_BUFFER_DESC bd = {};
		bd.ByteWidth = (UINT)((sizeof(SSurfaceTuneCB) + 15) & ~15u);
		bd.Usage = D3D11_USAGE_DEFAULT;
		bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		D3D11_SUBRESOURCE_DATA init = { &s.cb, 0, 0 };
		if (FAILED(m_pDevice->CreateBuffer(&bd, &init, &s.pCB)))
		{
			s.pCB = nullptr;
			return;
		}
		s.dirty = false;
	}
	if (s.dirty)
	{
		pCtx->UpdateSubresource(s.pCB, 0, nullptr, &s.cb, 0, 0);
		s.dirty = false;
	}
	pCtx->VSSetConstantBuffers(11, 1, &s.pCB);
	pCtx->PSSetConstantBuffers(11, 1, &s.pCB);
}

// v80 per-object CB dedupe state (see CommitChanges).
static CBPerObject s_lastPerObjectData;
static ID3D11Buffer* s_pLastPerObjectBuf = nullptr;

bool CShaderManager::CreateConstantBuffers()
{
	m_bSkinnedInstMetaGpuValid = false; // new b9 buffer: contents unknown
	if (!m_pCBPerFrame.Create(m_pDevice) ||
		!m_pCBPerObject.Create(m_pDevice) ||
		!m_pCBLighting.Create(m_pDevice) ||
		!m_pCBSpeedTree.Create(m_pDevice) ||
		!m_pCBSkinning.Create(m_pDevice) ||
		!m_pCBInstanceWorlds.Create(m_pDevice) ||
		!m_pCBSkinnedInstMeta.Create(m_pDevice) ||
		!m_pCBGodRays.Create(m_pDevice) ||
		!m_pCBSkyGradient.Create(m_pDevice) ||
		!m_pCBClouds.Create(m_pDevice) ||
		!m_pCBAA.Create(m_pDevice) ||
		!m_pCBDoF.Create(m_pDevice) ||
		!m_pCBParticleCS.Create(m_pDevice) ||
		!m_pCBFlyTraceCS.Create(m_pDevice) ||
		!m_pCBWeaponTraceCS.Create(m_pDevice)
#ifdef ENABLE_MESH_DEFORM_CS
		|| !m_pCBMeshDeformHeader.Create(m_pDevice)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		|| !m_pCBMeshDeformBatch.Create(m_pDevice)
#endif
#endif
		)
	{
		TraceError("CreateConstantBuffers: Failed to create constant buffers");
		return false;
	}

	m_dwPerObjectPoolIndex = 0;
	for (UINT i = 0; i < PEROBJECT_CB_POOL_SIZE; ++i)
	{
		if (!m_pPerObjectCBPool[i].Create(m_pDevice))
		{
			TraceError("CreateConstantBuffers: Failed PerObject CB pool[%u]", i);
			return false;
		}
	}

#ifdef ENABLE_BLOOM
	if (!m_pCBBloom.Create(m_pDevice))
	{
		TraceError("CreateConstantBuffers: Failed to create Bloom constant buffer");
		return false;
	}
#endif


	// Leaf billboard rot must start as identity (zero CB would collapse leaf offsets).
	SetSpeedTreeLeafBillboardRotation(nullptr);

	for (UINT i = 0; i < SKINNING_CB_POOL_SIZE; ++i)
	{
		if (!m_pSkinningCBPool[i].Create(m_pDevice, D3D11_USAGE_DEFAULT))
		{
			TraceError("CreateConstantBuffers: Failed to create Skinning pool buffer %u", i);
			return false;
		}
	}

#ifdef ENABLE_SSAO
	// User-facing controls mapped into Intel ASSAO settings at draw time.
	m_cbSSAO.vSSAOParams = XMFLOAT4(1.0f, 0.010f, 0.6f, 0.0f);
#endif

	m_bSkyGradientDirty = false;

	for (int i = 0; i < MAX_BONES; ++i)
		m_cbSkinning.boneMatrices[i] = XMMatrixIdentity();

	m_cbGodRays.vLightScreenPos = XMFLOAT4(0.5f, 0.3f, 1.0f, 0.97f);
	m_cbGodRays.vRayParams = XMFLOAT4(0.5f, 0.5f, 0.3f, 64.0f);
	m_cbGodRays.vRayColor = XMFLOAT4(1.0f, 0.9f, 0.7f, 0.52f);

#ifdef ENABLE_BLOOM
	m_cbBloom.vBloomParams = XMFLOAT4(BLOOM_DEFAULT_THRESHOLD, BLOOM_DEFAULT_INTENSITY, 0.35f, 0.0f);
	m_cbBloom.vColorGrade = XMFLOAT4(0.0f, 1.0f, 1.0f, 0.0f);
	m_cbBloom.vColorGrade2 = XMFLOAT4(1.0f, 0.0f, 0.0f, 0.0f);
	m_cbBloom.vTexelSize = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
	m_cbBloom.vBlurDirection = XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
	m_cbBloom.vGaussianWeights[0] = XMFLOAT4(0.227027f, 0.194594f, 0.121622f, 0.054054f);
	m_cbBloom.vGaussianWeights[1] = XMFLOAT4(0.016216f, 0.0f, 0.0f, 0.0f);
	m_cbBloom.vGaussianParams = XMFLOAT4(0.0f, 0.0f, 4.0f, 0.0f);
#endif

	return true;
}

void CShaderManager::SetSkyGradient(const float* pColors, int count, int upperSegments)
{
	if (!m_pCBSkyGradient.IsValid() || !m_pContext) return;
	count = min(count, SKY_GRADIENT_MAX_POINTS);
	for (int i = 0; i < count; ++i)
		m_cbSkyGradient.colors[i] = XMFLOAT4(pColors[i * 4], pColors[i * 4 + 1], pColors[i * 4 + 2], pColors[i * 4 + 3]);
	m_cbSkyGradient.colorCount = count;
	m_cbSkyGradient.upperSegments = upperSegments;
	m_bSkyGradientDirty = true;
}

void CShaderManager::SetViewProjection(const Matrix* pView, const Matrix* pProj)
{
	m_cbPerFrame.matView = XMMatrixTranspose(XMLoadFloat4x4((XMFLOAT4X4*)pView));
	m_cbPerFrame.matProjection = XMMatrixTranspose(XMLoadFloat4x4((XMFLOAT4X4*)pProj));
	m_bPerFrameDirty = true;
	m_Matrices[MATRIX_VIEW] = *pView;
	m_Matrices[MATRIX_PROJECTION] = *pProj;
	m_bViewProjCacheDirty = true;
}

void CShaderManager::SetCameraPosition(const Vector3* pCameraPos)
{
	if (pCameraPos) { m_cbPerFrame.vCameraPos.x = pCameraPos->x; m_cbPerFrame.vCameraPos.y = pCameraPos->y; m_cbPerFrame.vCameraPos.z = pCameraPos->z; }
	m_bPerFrameDirty = true;
}

void CShaderManager::SetFog(bool bEnabled, float fStart, float fEnd, DWORD dwColor, bool bLinear)
{
	// Distant haze inside the view frustum (photo-2 style), not a near-camera wall
	// and not start pushed past far-clip so mountains never fog.
	if (bEnabled)
	{
		if (fStart < 8000.0f)
			fStart = 8000.0f;
		if (fEnd < fStart + 4000.0f)
			fEnd = fStart + 8000.0f;
		if (m_volFogStart > 0.0f && m_volFogStart < fStart)
			m_volFogStart = fStart;
	}
	m_cbPerFrame.vFogParams.x = fStart;
	m_cbPerFrame.vFogParams.y = fEnd;
	if (!bEnabled)
		m_cbPerFrame.vFogParams.w = 0.0f;
	else
		m_cbPerFrame.vFogParams.w = bLinear ? 1.0f : 2.0f;
	// Env fog is often sky-blue — desaturate toward gray (cenusie) for atmospheric haze.
	// Never lift dark dungeon fog (black → mid-gray looked like a white void indoors).
	{
		float r = ((dwColor >> 16) & 0xFF) / 255.0f;
		float g = ((dwColor >> 8) & 0xFF) / 255.0f;
		float b = (dwColor & 0xFF) / 255.0f;
		float luma = r * 0.30f + g * 0.50f + b * 0.20f;
		if (luma >= 0.12f && !CSkyBox::IsEnclosedNoSky())
		{
			const float gray = luma * 0.55f + 0.42f; // soft mid-gray
			const float k = 0.72f; // pull hard toward gray
			r = r + (gray - r) * k;
			g = g + (gray - g) * k;
			b = b + (gray - b) * k;
		}
		float sr, sg, sb;
		if (CSkyBox::GetSkyFogColor(sr, sg, sb))
		{
			r = sr;
			g = sg;
			b = sb;
		}
		m_cbPerFrame.vFogColor = XMFLOAT4(r, g, b, 1.0f);
	}
	m_bPerFrameDirty = true;
	ReapplyVolFogDials();
}

void CShaderManager::SetAmbient(const Color* pColor)
{
	if (pColor)
		SetGlobalAmbient(pColor->r, pColor->g, pColor->b, 1.0f);
}

void CShaderManager::SetSunDirection(float x, float y, float z, float intensity)
{
	float len = sqrtf(x * x + y * y + z * z);
	if (len > 0.0001f)
	{
		x /= len;
		y /= len;
		z /= len;
	}
	m_cbPerFrame.vSunDirection = XMFLOAT4(x, y, z, intensity);
	m_bPerFrameDirty = true;
}

void CShaderManager::SetShadowTexelSize(float fTexelSize)
{
	m_cbPerFrame.vShadowParams.z = fTexelSize;
	m_bPerFrameDirty = true;
}

void CShaderManager::SetReflectionClipZ(float fWaterZ)
{
	if (fWaterZ > 1.0f)
	{
		// Active planar-reflection clip (mesh/terrain/trees).
		m_cbPerFrame.vShadowParams.y = fWaterZ;
	}
	else
	{
		// Clear clip — but KEEP underwater shadow encoding so DisableClipPlane /
		// BindMainColorTarget cannot wipe SetWaterSurfaceShadowZ every frame.
		m_cbPerFrame.vShadowParams.y =
			(m_fWaterSurfaceShadowZ > 1.0f) ? -m_fWaterSurfaceShadowZ : 0.0f;
	}
	m_bPerFrameDirty = true;
	if (fWaterZ <= 0.0001f)
		CommitChanges();
}

void CShaderManager::SetWaterSurfaceShadowZ(float fWaterZ)
{
	// Remember surface Z. Encode as negative in vShadowParams.y when clip is idle
	// (positive y = reflection clip). Terrain kills shadows under this sheet.
	m_fWaterSurfaceShadowZ = (fWaterZ > 1.0f) ? fWaterZ : 0.0f;
	if (m_cbPerFrame.vShadowParams.y > 1.0f)
		return; // reflection clip active — do not overwrite
	m_cbPerFrame.vShadowParams.y =
		(m_fWaterSurfaceShadowZ > 1.0f) ? -m_fWaterSurfaceShadowZ : 0.0f;
	m_bPerFrameDirty = true;
}

void CShaderManager::SetShadowMidFarMatrices(const Matrix* pMid, const Matrix* pFar)
{
	if (pMid)
		m_cbPerFrame.matShadowMid = XMMatrixTranspose(XMLoadFloat4x4((const XMFLOAT4X4*)pMid));
	if (pFar)
		m_cbPerFrame.matShadowFar = XMMatrixTranspose(XMLoadFloat4x4((const XMFLOAT4X4*)pFar));
	m_bPerFrameDirty = true;
}

void CShaderManager::SetPuddleReflectMatrix(const Matrix* pVP)
{
	if (!pVP)
	{
		m_cbPerFrame.matPuddleReflect = XMMatrixIdentity();
		m_bPerFrameDirty = true;
		return;
	}
	m_cbPerFrame.matPuddleReflect = XMMatrixTranspose(XMLoadFloat4x4((const XMFLOAT4X4*)pVP));
	m_bPerFrameDirty = true;
}

void CShaderManager::SetLightingEnabled(bool bEnabled)
{
	m_bLightingEnabled = bEnabled;
	// Enable/disable light 0 (the primary directional light)
	EnableLight(0, bEnabled);
}

void CShaderManager::SetWorldMatrix(const Matrix* pWorld)
{
	XMMATRIX matWorld = XMLoadFloat4x4((XMFLOAT4X4*)pWorld);
	if (m_bViewProjCacheDirty)
	{
		const XMMATRIX matView = XMLoadFloat4x4((XMFLOAT4X4*)&m_Matrices[MATRIX_VIEW]);
		const XMMATRIX matProj = XMLoadFloat4x4((XMFLOAT4X4*)&m_Matrices[MATRIX_PROJECTION]);
		XMStoreFloat4x4(&m_matViewProjCache, matView * matProj);
		m_bViewProjCacheDirty = false;
	}
	XMMATRIX matWVP = matWorld * XMLoadFloat4x4(&m_matViewProjCache);
	m_cbPerObject.matWorld = XMMatrixTranspose(matWorld);
	m_cbPerObject.matWorldViewProj = XMMatrixTranspose(matWVP);
	m_bPerObjectDirty = true;
}

void CShaderManager::SetAlphaTest(bool bEnabled, float fRef)
{
	float fEnabledVal = bEnabled ? 1.0f : 0.0f;
	if (m_cbPerObject.vMaterialParams.x == fRef &&
		m_cbPerObject.vMaterialParams.y == fEnabledVal)
		return;
	m_cbPerObject.vMaterialParams.x = fRef;
	m_cbPerObject.vMaterialParams.y = fEnabledVal;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetTextureColorSwap(bool bEnabled)
{
	float v = bEnabled ? 1.0f : 0.0f;
	if (m_cbPerObject.vMaterialParams.z == v) return;
	m_cbPerObject.vMaterialParams.z = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetSpecularColor(float r, float g, float b)
{
	XMFLOAT4& cur = m_cbPerObject.vSpecularColor;
	if (cur.x == r && cur.y == g && cur.z == b) return;
	cur.x = r; cur.y = g; cur.z = b;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetEmissiveColor(float r, float g, float b)
{
	XMFLOAT4& cur = m_cbPerObject.vEmissiveColor;
	const float keepW = m_bMobForceDiffuseOnly ? -1.0f : 0.0f;
	if (cur.x == r && cur.y == g && cur.z == b && cur.w == keepW) return;
	cur = XMFLOAT4(r, g, b, keepW);
	m_bPerObjectDirty = true;
}

void CShaderManager::SetGlowLightingParams(float centerX, float centerY, float halfSize, float enable)
{
	m_cbPerObject.vSkyTint = XMFLOAT4(centerX, centerY, halfSize, enable);
	m_bPerObjectDirty = true;
}

void CShaderManager::SetGlowBlobTexture(ID3D11ShaderResourceView* pSRV)
{
	if (!m_pContext)
		return;
	m_pContext->PSSetShaderResources(8, 1, &pSRV);
}

bool CShaderManager::IsTwoTextureBlendEnabled() const
{
	return m_bTwoTextureBlend;
}

void CShaderManager::SetMaterialParams(float x, float y, float z, float w)
{
	XMFLOAT4& cur = m_cbPerObject.vMaterialParams;
	if (cur.x == x && cur.y == y && cur.z == z && cur.w == w)
		return;
	cur.x = x;
	cur.y = y;
	cur.z = z;
	cur.w = w;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetCharacterShadowPass(bool bEnabled)
{
	float v = bEnabled ? 1.0f : 0.0f;
	if (m_cbPerObject.vRenderFlags.x == v)
		return;
	m_cbPerObject.vRenderFlags.x = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetClassicCookieShadow(bool bEnabled)
{
	float v = bEnabled ? 1.0f : 0.0f;
	if (m_cbPerFrame.vTime.w == v)
		return;
	m_cbPerFrame.vTime.w = v;
	m_bPerFrameDirty = true;
}

#ifdef ENABLE_ENTITY_OUTLINE
void CShaderManager::SetOutlineMaskPass(bool bEnabled)
{
	float v = bEnabled ? 1.0f : 0.0f;
	if (m_cbPerObject.vRenderFlags.w == v)
		return;
	m_cbPerObject.vRenderFlags.w = v;
	m_bPerObjectDirty = true;
}
#endif

void CShaderManager::SetMeshTextureAlphaEnabled(bool bEnabled)
{
	const float v = bEnabled ? 1.0f : 0.0f;
	if (m_cbPerObject.vRenderFlags.y == v)
		return;

	m_cbPerObject.vRenderFlags.y = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::CommitChanges()
{
	if (!m_pContext)
		return;

	// vTime / vCameraPos are refreshed once per frame in ResetDynamicBuffers.
	// Do not poll GetTickCount / camera here — CommitChanges runs every draw.

	// Re-assert ONLY while mob ForceDiffuse is intentionally on. Never stomp a PC
	// chrome upload (sash/armor ApplySpecular) — that left eșarfe flat in-game.
	if (m_bMobForceDiffuseOnly)
	{
		m_cbPerObject.vPBRParams.w = -1.0f;
		m_cbPerObject.vEmissiveColor.w = -1.0f;
		m_bPerObjectDirty = true;
	}
	else if (m_cbPerObject.vEmissiveColor.w < -0.5f)
	{
		// Leftover durable gate after SetMobForceDiffuseOnly(false) race.
		m_cbPerObject.vEmissiveColor.w = 0.0f;
		if (m_cbPerObject.vPBRParams.w < 0.0f)
			m_cbPerObject.vPBRParams.w = 0.0f;
		m_bPerObjectDirty = true;
	}

	if (m_bPerFrameDirty)
	{
		if (m_pCBPerFrame.Update(m_pContext, m_cbPerFrame))
		{
			// Post shaders use their own CB on PS b0.
			// Rebinding PerFrame here overwrote CBBloom → fullscreen white fog film.
			const bool bPostPS =
#ifdef ENABLE_BLOOM
				m_eCurrentShader == SHADER_BLOOM_BRIGHT ||
				m_eCurrentShader == SHADER_BLOOM_BLUR ||
				m_eCurrentShader == SHADER_BLOOM_COMPOSITE ||
#endif
#ifdef ENABLE_GODRAYS
				m_eCurrentShader == SHADER_GODRAYS ||
#endif
#ifdef ENABLE_SSAO
				m_eCurrentShader == SHADER_DEPTH_RESOLVE ||
#endif
				false;
			if (bPostPS)
			{
				m_pCBPerFrame.BindVS(m_pContext, 0);
				// Explicit: never leave PerFrame on PS b0 during post (HUD milk)
				ID3D11Buffer* nullCB = nullptr;
				m_pContext->PSSetConstantBuffers(0, 1, &nullCB);
			}
			else
				m_pCBPerFrame.BindVSPS(m_pContext, 0);
			m_bPerFrameDirty = false;
		}
	}

	// v80: skip the per-object CB upload when the data is byte-identical to the
	// last upload AND that buffer is still the one bound on VS/PS b1. Many draws
	// mark the CB dirty without changing it (same material/state re-set per draw);
	// each upload was a Map(DISCARD)+memcpy+Unmap+2 binds (~1-3 us CPU per draw).
	// The bound-buffer check makes this safe against any other code rebinding b1.
	if (m_bPerObjectDirty && s_pLastPerObjectBuf)
	{
		if (memcmp(&s_lastPerObjectData, &m_cbPerObject, sizeof(m_cbPerObject)) == 0)
		{
			ID3D11Buffer* pVS = nullptr;
			ID3D11Buffer* pPS = nullptr;
			m_pContext->VSGetConstantBuffers(1, 1, &pVS);
			m_pContext->PSGetConstantBuffers(1, 1, &pPS);
			const bool bStillBound = (pVS == s_pLastPerObjectBuf) && (pPS == s_pLastPerObjectBuf);
			if (pVS) pVS->Release();
			if (pPS) pPS->Release();
			if (bStillBound)
				m_bPerObjectDirty = false;
		}
	}

	if (m_bPerObjectDirty)
	{
		const UINT i = m_dwPerObjectPoolIndex % PEROBJECT_CB_POOL_SIZE;
		++m_dwPerObjectPoolIndex;
		if (m_pPerObjectCBPool[i].Update(m_pContext, m_cbPerObject))
		{
			m_pPerObjectCBPool[i].BindVSPS(m_pContext, 1);
			m_bPerObjectDirty = false;
			memcpy(&s_lastPerObjectData, &m_cbPerObject, sizeof(m_cbPerObject));
			s_pLastPerObjectBuf = m_pPerObjectCBPool[i].Get();
		}
		else if (m_pCBPerObject.Update(m_pContext, m_cbPerObject))
		{
			m_pCBPerObject.BindVSPS(m_pContext, 1);
			m_bPerObjectDirty = false;
			memcpy(&s_lastPerObjectData, &m_cbPerObject, sizeof(m_cbPerObject));
			s_pLastPerObjectBuf = m_pCBPerObject.Get();
		}
		else
			s_pLastPerObjectBuf = nullptr;
	}

	if (m_bLightingDirty)
	{
		if (m_pCBLighting.Update(m_pContext, m_cbLighting))
		{
			m_pCBLighting.BindVSPS(m_pContext, 2);
			m_bLightingDirty = false;
		}
	}

	if (m_bSpeedTreeDirty && (m_eCurrentShader == SHADER_SPEEDTREE || m_eCurrentShader == SHADER_SPEEDTREE_LEAF
		|| m_eCurrentShader == SHADER_SPEEDTREE_VTF || m_eCurrentShader == SHADER_SPEEDTREE_LEAF_VTF))
	{
		if (m_pCBSpeedTree.Update(m_pContext, m_cbSpeedTree))
		{
			m_pCBSpeedTree.BindVS(m_pContext, 3);
			m_bSpeedTreeDirty = false;
		}
	}

	if (m_bSkinningDirty && (m_eCurrentShader == SHADER_MESH_SKINNED || m_eCurrentShader == SHADER_SHADOW_SKINNED
#ifdef ENABLE_ENTITY_OUTLINE
		|| m_eCurrentShader == SHADER_OUTLINE_MASK_SKINNED
#endif
		))
	{
		UINT i = m_dwSkinningPoolIndex;

		if (i < SKINNING_CB_POOL_SIZE && m_pSkinningCBPool[i].Update(m_pContext, m_cbSkinning))
		{
			m_pSkinningCBPool[i].BindVS(m_pContext, 3);
			++m_dwSkinningPoolIndex;
			m_bSkinningDirty = false;
		}
		else if (m_pCBSkinning.Update(m_pContext, m_cbSkinning))
		{
			m_pCBSkinning.BindVS(m_pContext, 3);
			m_bSkinningDirty = false;
		}
	}

	if (m_bSkyGradientDirty && m_eCurrentShader == SHADER_SKY)
	{
		if (m_pCBSkyGradient.Update(m_pContext, m_cbSkyGradient))
		{
			m_pCBSkyGradient.BindPS(m_pContext, 2);
			m_bSkyGradientDirty = false;
		}
	}
}

void CShaderManager::SetLight(UINT index, const DX11Light& light)
{
	if (index >= MAX_SHADER_LIGHTS) return;


	m_cbLighting.lights[index] = light;
	m_bLightingDirty = true;

	// Update active light count + loop end (PS light loops stop at lightEnd
	// instead of always walking 15 slots — identical result, slots past the
	// last enabled one were skipped by the Direction.w test anyway).
	int numActive = 0;
	int lightEnd = 0;
	for (int i = 0; i < MAX_SHADER_LIGHTS; ++i)
	{
		if (m_cbLighting.lights[i].Direction.w > 0.5f)
		{
			++numActive;
			lightEnd = i + 1;
		}
	}
	m_cbLighting.numActiveLights = numActive;
	m_cbLighting.lightEnd = lightEnd;
}

void CShaderManager::GetLight(UINT index, TLight* pLight) const
{
	if (index >= MAX_SHADER_LIGHTS || !pLight) return;

	const DX11Light& src = m_cbLighting.lights[index];

	// Convert DX11Light back to TLight format
	pLight->Type = (ELightType)(int)src.Position.w;
	pLight->Position.x = src.Position.x;
	pLight->Position.y = src.Position.y;
	pLight->Position.z = src.Position.z;
	pLight->Direction.x = src.Direction.x;
	pLight->Direction.y = src.Direction.y;
	pLight->Direction.z = src.Direction.z;
	pLight->Diffuse.r = src.Color.x;
	pLight->Diffuse.g = src.Color.y;
	pLight->Diffuse.b = src.Color.z;
	pLight->Diffuse.a = src.Color.w;
	pLight->Attenuation0 = src.Attenuation.x;
	pLight->Attenuation1 = src.Attenuation.y;
	pLight->Attenuation2 = src.Attenuation.z;
	pLight->Range = src.Attenuation.w;
	// Initialize other fields to defaults
	pLight->Ambient = Color(0.0f, 0.0f, 0.0f, 1.0f);
	pLight->Specular = Color(0.0f, 0.0f, 0.0f, 1.0f);
	pLight->Falloff = 1.0f;
	pLight->Theta = 0.0f;
	pLight->Phi = 0.0f;
}

void CShaderManager::EnableLight(UINT index, bool bEnable)
{
	if (index >= MAX_SHADER_LIGHTS) return;


	const float enabled = bEnable ? 1.0f : 0.0f;
	// Re-applying the same light mode on every draw used to rescan all 16
	// light slots and schedule an unnecessary lighting CB upload.
	// If the CB is already dirty for another reason, leave that flag set.
	if (m_cbLighting.lights[index].Direction.w == enabled)
		return;
	m_cbLighting.lights[index].Direction.w = enabled;
	m_bLightingDirty = true;

	// Update active light count + loop end (PS light loops stop at lightEnd
	// instead of always walking 15 slots — identical result, slots past the
	// last enabled one were skipped by the Direction.w test anyway).
	int numActive = 0;
	int lightEnd = 0;
	for (int i = 0; i < MAX_SHADER_LIGHTS; ++i)
	{
		if (m_cbLighting.lights[i].Direction.w > 0.5f)
		{
			++numActive;
			lightEnd = i + 1;
		}
	}
	m_cbLighting.numActiveLights = numActive;
	m_cbLighting.lightEnd = lightEnd;
}

void CShaderManager::SetGlobalAmbient(float r, float g, float b, float a)
{
	SetGlobalAmbient(XMFLOAT4(r, g, b, a));
}

void CShaderManager::SetFogEnabled(bool bEnabled)
{
	m_bFogEnabled = bEnabled;
	if (!bEnabled)
	{
		m_cbPerFrame.vFogParams.w = 0.0f;
	}
	else
	{
		if (m_cbPerFrame.vFogParams.w < 0.5f)
			m_cbPerFrame.vFogParams.w = 1.0f;
		// Init defaults were (0,1000) — enabling those milks the whole scene.
		if (m_cbPerFrame.vFogParams.x < 8000.0f)
			m_cbPerFrame.vFogParams.x = 8000.0f;
		if (m_cbPerFrame.vFogParams.y < m_cbPerFrame.vFogParams.x + 4000.0f)
			m_cbPerFrame.vFogParams.y = m_cbPerFrame.vFogParams.x + 8000.0f;
	}
	m_bPerFrameDirty = true;
	ReapplyVolFogDials();
}

void CShaderManager::SetFogParams(float fStart, float fEnd, DWORD dwColor)
{
	if (fStart < 8000.0f)
		fStart = 8000.0f;
	if (fEnd < fStart + 4000.0f)
		fEnd = fStart + 8000.0f;
	m_cbPerFrame.vFogParams.x = fStart;
	m_cbPerFrame.vFogParams.y = fEnd;
	if (m_volFogStart > 0.0f && m_volFogStart < fStart)
		m_volFogStart = fStart;
	m_bPerFrameDirty = true;
	SetFogColor(dwColor);
	ReapplyVolFogDials();
}

void CShaderManager::SetAlphaTestEnabled(bool bEnabled)
{
	m_bAlphaTestEnabled = bEnabled;
	m_cbPerObject.vMaterialParams.y = bEnabled ? 1.0f : 0.0f;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetMaterial(const TMaterial* pMaterial)
{
	if (!pMaterial) return;

	m_CurrentMaterial = *pMaterial;

	SetDiffuseColor(pMaterial->Diffuse.r, pMaterial->Diffuse.g, pMaterial->Diffuse.b, pMaterial->Diffuse.a);
	SetSpecularColor(pMaterial->Specular.r, pMaterial->Specular.g, pMaterial->Specular.b);
	SetEmissiveColor(pMaterial->Emissive.r, pMaterial->Emissive.g, pMaterial->Emissive.b);
	SetMaterial(pMaterial->Power);
}

void CShaderManager::SetLight(UINT index, const TLight* pLight)
{
	if (!pLight || index >= MAX_SHADER_LIGHTS) return;

	DX11Light dx11Light;
	dx11Light.Position = XMFLOAT4(pLight->Position.x, pLight->Position.y, pLight->Position.z, (float)pLight->Type);
	dx11Light.Direction = XMFLOAT4(pLight->Direction.x, pLight->Direction.y, pLight->Direction.z,
		m_cbLighting.lights[index].Direction.w);  // Preserve enabled state
	dx11Light.Color = XMFLOAT4(pLight->Diffuse.r, pLight->Diffuse.g, pLight->Diffuse.b, 1.0f);
	dx11Light.Attenuation = XMFLOAT4(pLight->Attenuation0, pLight->Attenuation1, pLight->Attenuation2, pLight->Range);

	SetLight(index, dx11Light);
}

void CShaderManager::SetBoneMatrices(const Matrix* pMatrices, int count)
{
	if (!pMatrices || count <= 0)
		return;

	// Clamp to maximum bones
	if (count > MAX_BONES)
		count = MAX_BONES;

	const size_t bytes = (size_t)count * sizeof(XMMATRIX);

	memcpy(m_cbSkinning.boneMatrices, pMatrices, bytes);
	// Clear only slots that previously held another skeleton's bones.
	// Full 0..MAX identity every call was ~16KB CPU churn × hundreds of solo PC draws.
	// Constructor / first use leaves the tail as identity; growing count overwrites it.
	if (m_iActiveBoneCount > count)
	{
		const XMMATRIX id = XMMatrixIdentity();
		XMMATRIX* p = m_cbSkinning.boneMatrices;
		for (int i = count; i < m_iActiveBoneCount; ++i)
			p[i] = id;
	}
	m_iActiveBoneCount = count;
	m_bSkinningDirty = true;
}

void CShaderManager::SyncPerFrameToContext(ID3D11DeviceContext* pDeferredCtx, ID3D11Buffer* pCBPerFrame)
{
	if (!pDeferredCtx || !pCBPerFrame)
		return;

	// Map and copy the per-frame constant buffer data
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(pDeferredCtx->Map(pCBPerFrame, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, &m_cbPerFrame, sizeof(CBPerFrame));
		pDeferredCtx->Unmap(pCBPerFrame, 0);
	}

	// Bind the constant buffer to the deferred context
	pDeferredCtx->VSSetConstantBuffers(0, 1, &pCBPerFrame);
	pDeferredCtx->PSSetConstantBuffers(0, 1, &pCBPerFrame);
}

void CShaderManager::SyncAllConstantBuffers(ID3D11DeviceContext* pDeferredCtx,
	ID3D11Buffer* pCBPerFrame, ID3D11Buffer* pCBPerObject,
	ID3D11Buffer* pCBLighting, ID3D11Buffer* pCBSkinning)
{
	if (!pDeferredCtx)
		return;

	// Sync per-frame data
	if (pCBPerFrame)
	{
		SyncPerFrameToContext(pDeferredCtx, pCBPerFrame);
	}

	// Sync per-object data (initial state)
	if (pCBPerObject)
	{
		D3D11_MAPPED_SUBRESOURCE mapped;
		if (SUCCEEDED(pDeferredCtx->Map(pCBPerObject, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		{
			memcpy(mapped.pData, &m_cbPerObject, sizeof(CBPerObject));
			pDeferredCtx->Unmap(pCBPerObject, 0);
		}
		pDeferredCtx->VSSetConstantBuffers(1, 1, &pCBPerObject);
		pDeferredCtx->PSSetConstantBuffers(1, 1, &pCBPerObject);
	}

	// Sync lighting data
	if (pCBLighting)
	{
		SyncLightingToContext(pDeferredCtx, pCBLighting);
	}

	if (pCBSkinning)
	{
		D3D11_MAPPED_SUBRESOURCE mapped;
		if (SUCCEEDED(pDeferredCtx->Map(pCBSkinning, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		{
			memcpy(mapped.pData, &m_cbSkinning, sizeof(CBSkinning));
			pDeferredCtx->Unmap(pCBSkinning, 0);
		}
		pDeferredCtx->VSSetConstantBuffers(4, 1, &pCBSkinning);
	}
}

void CShaderManager::UpdatePerObjectOnContext(ID3D11DeviceContext* pDeferredCtx, ID3D11Buffer* pCBPerObject,
	const Matrix* pWorld, const XMFLOAT4* pDiffuseColor)
{
	if (!pDeferredCtx || !pCBPerObject || !pWorld)
		return;

	// Build the per-object constant buffer data
	CBPerObject cbData = m_cbPerObject;  // Start with current state

	// Update world matrix
	cbData.matWorld = XMLoadFloat4x4(reinterpret_cast<const XMFLOAT4X4*>(pWorld));

	// Calculate world-view-proj
	XMMATRIX matWVP = cbData.matWorld * m_cbPerFrame.matView * m_cbPerFrame.matProjection;
	cbData.matWorldViewProj = matWVP;

	// Update diffuse color if provided
	if (pDiffuseColor)
		cbData.vDiffuseColor = *pDiffuseColor;

	// Map and update
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(pDeferredCtx->Map(pCBPerObject, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, &cbData, sizeof(CBPerObject));
		pDeferredCtx->Unmap(pCBPerObject, 0);
	}
}

void CShaderManager::SetSpeedTreeWindMatrix(int nIndex, const float* p)
{
	if (!p || nIndex < 0 || nIndex >= SPEEDTREE_NUM_WIND_MATRICES)
		return;

	m_cbSpeedTree.matWindMatrices[nIndex] = XMMATRIX(
		p[0], p[1], p[2], p[3],
		p[4], p[5], p[6], p[7],
		p[8], p[9], p[10], p[11],
		p[12], p[13], p[14], p[15]);
	m_bSpeedTreeDirty = true;
}

void CShaderManager::SetSpeedTreeLeafTables(int nFirstEntry, const float* p, UINT uiEntryCount)
{
	if (!p || nFirstEntry < 0) return;

	const int nMax = min((int)uiEntryCount, SPEEDTREE_MAX_LEAF_TABLES - nFirstEntry);
	for (int i = 0; i < nMax; ++i)
	{
		m_cbSpeedTree.vLeafTables[nFirstEntry + i] =
			XMFLOAT4(p[i * 4 + 0], p[i * 4 + 1], p[i * 4 + 2], p[i * 4 + 3]);
	}
	m_cbSpeedTree.nNumLeafTables = max(m_cbSpeedTree.nNumLeafTables, nFirstEntry + nMax);
	m_bSpeedTreeDirty = true;
}

void CShaderManager::SetSpeedTreeLeafBillboardRotation(const float* pRowMajor3x3)
{
	if (!pRowMajor3x3)
	{
		m_cbSpeedTree.vLeafBillboardRot[0] = XMFLOAT4(1.0f, 0.0f, 0.0f, 0.0f);
		m_cbSpeedTree.vLeafBillboardRot[1] = XMFLOAT4(0.0f, 1.0f, 0.0f, 0.0f);
		m_cbSpeedTree.vLeafBillboardRot[2] = XMFLOAT4(0.0f, 0.0f, 1.0f, 0.0f);
	}
	else
	{
		m_cbSpeedTree.vLeafBillboardRot[0] = XMFLOAT4(pRowMajor3x3[0], pRowMajor3x3[1], pRowMajor3x3[2], 0.0f);
		m_cbSpeedTree.vLeafBillboardRot[1] = XMFLOAT4(pRowMajor3x3[3], pRowMajor3x3[4], pRowMajor3x3[5], 0.0f);
		m_cbSpeedTree.vLeafBillboardRot[2] = XMFLOAT4(pRowMajor3x3[6], pRowMajor3x3[7], pRowMajor3x3[8], 0.0f);
	}
	m_bSpeedTreeDirty = true;
}

void CShaderManager::SetSpeedTreeLight(const float* p)
{
	if (!p) return;
	m_cbSpeedTree.vLightDir = XMFLOAT4(p[0], p[1], p[2], p[3]);
	m_cbSpeedTree.vLightDiffuse = XMFLOAT4(p[4], p[5], p[6], p[7]);
	m_cbSpeedTree.vLightAmbient = XMFLOAT4(p[8], p[9], p[10], p[11]);
	m_bSpeedTreeDirty = true;
}

void CShaderManager::SetSpeedTreeFogParams(const float* p)
{
	if (!p) return;
	m_cbSpeedTree.vFogParams = XMFLOAT4(p[0], p[1], p[2], p[3]);
	m_bSpeedTreeDirty = true;
}

void CShaderManager::SetGodRaysParams(float fScreenX, float fScreenY, float fIntensity, float fDecay)
{
	m_cbGodRays.vLightScreenPos.x = fScreenX;
	m_cbGodRays.vLightScreenPos.y = fScreenY;
	m_cbGodRays.vLightScreenPos.z = fIntensity;
	m_cbGodRays.vLightScreenPos.w = fDecay;
	m_bGodRaysDirty = true;
}

void CShaderManager::SetGodRaysColor(float r, float g, float b)
{
	m_cbGodRays.vRayColor.x = r;
	m_cbGodRays.vRayColor.y = g;
	m_cbGodRays.vRayColor.z = b;
	m_cbGodRays.vRayColor.w = 0.32f;
	m_bGodRaysDirty = true;
}

#ifdef ENABLE_BLOOM
void CShaderManager::SetBloomParams(float threshold, float intensity)
{
	m_cbBloom.vBloomParams.x = threshold;
	m_cbBloom.vBloomParams.y = intensity;
	m_cbBloom.vBloomParams.z = 0.50f;
}

void CShaderManager::SetColorGradeParams(float brightness, float contrast, float saturation, float hue, float vibrance, float sharpness)
{
	m_cbBloom.vColorGrade = XMFLOAT4(brightness, contrast, saturation, hue);
	m_cbBloom.vColorGrade2 = XMFLOAT4(vibrance, sharpness, 0.0f, 0.0f);
}

bool CShaderManager::HasColorGrade() const
{
	const XMFLOAT4& g = m_cbBloom.vColorGrade;
	const XMFLOAT4& g2 = m_cbBloom.vColorGrade2;
	// Identity: bright=0, contrast=1, sat=1, hue=0, vibrance=1, sharp=0
	if (fabsf(g.x) > 0.001f) return true;
	if (fabsf(g.y - 1.0f) > 0.001f) return true;
	if (fabsf(g.z - 1.0f) > 0.001f) return true;
	if (fabsf(g.w) > 0.01f) return true;
	if (fabsf(g2.x - 1.0f) > 0.001f) return true;
	if (fabsf(g2.y) > 0.001f) return true;
	return false;
}
#endif


void CShaderManager::GetProjectionMatrix(Matrix* pProj) const
{
	if (!pProj) return;
	// Transpose back since we store transposed
	XMMATRIX mat = XMMatrixTranspose(m_cbPerFrame.matProjection);
	XMStoreFloat4x4((XMFLOAT4X4*)pProj, mat);
}

void CShaderManager::SetViewportSize(float width, float height)
{
	m_cbPerFrame.vCameraPos.w = width;
	m_cbPerFrame.vFogParams.z = height;
	m_bPerFrameDirty = true;
}

void CShaderManager::SetLight(const Vector3* pDirection, const Color* pColor, float fIntensity)
{
	// Legacy API - sets light 0 as a directional light
	DX11Light light;
	light.Position = XMFLOAT4(0, 0, 0, LIGHT_DIRECTIONAL);  // w = type
	light.Direction = XMFLOAT4(
		pDirection ? pDirection->x : 0.0f,
		pDirection ? pDirection->y : -1.0f,
		pDirection ? pDirection->z : 0.0f,
		1.0f);  // w = enabled
	light.Color = XMFLOAT4(
		pColor ? pColor->r : 1.0f,
		pColor ? pColor->g : 1.0f,
		pColor ? pColor->b : 1.0f,
		fIntensity);
	light.Attenuation = XMFLOAT4(1.0f, 0.0f, 0.0f, 10000.0f);  // No attenuation for directional
	SetLight(0, light);
}

void CShaderManager::SetTime(float fTotalTime, float fDeltaTime)
{
	m_cbPerFrame.vTime.x = fTotalTime;
	m_cbPerFrame.vTime.y = fDeltaTime;
	// z = cloud layer2 speed multiplier (set separately)
	m_bPerFrameDirty = true;
}

void CShaderManager::SetShadowOpacity(float fOpacity)
{
	m_cbPerFrame.vShadowParams.x = fOpacity;
	m_bPerFrameDirty = true;
}

float CShaderManager::GetShadowOpacity() const
{
	return m_cbPerFrame.vShadowParams.x;
}

void CShaderManager::SetGlobalSpecularLightPower(float fPower)
{
	if (fPower < 0.0f)
		fPower = 0.0f;
	else if (fPower > 2.0f)
		fPower = 2.0f;
	if (m_cbPerFrame.vShadowParams.w == fPower)
		return;
	m_cbPerFrame.vShadowParams.w = fPower;
	m_bPerFrameDirty = true;
}

void CShaderManager::DebugLogSpecularLight(const char* szWhere, float fSpecRawExpected, float fSpecUploadExpected)
{
#if !AMERIA_DEBUG_FILES()
	(void)szWhere;
	(void)fSpecRawExpected;
	(void)fSpecUploadExpected;
	return;
#else
	char absDir[MAX_PATH];
	char absPath[MAX_PATH];
	_snprintf(absDir, sizeof(absDir), "%s\\%s", ClientPath_GetClientRoot(), CLIENT_LOGS_DIR);
	absDir[MAX_PATH - 1] = '\0';
	ClientPath_EnsureDir(absDir);
	_snprintf(absPath, sizeof(absPath), "%s\\specular_light_debug.txt", absDir);
	absPath[MAX_PATH - 1] = '\0';

	FILE* fp = fopen(absPath, "at");
	if (!fp)
	{
		ClientPath_EnsureDir(CLIENT_LOGS_DIR);
		fp = fopen(CLIENT_LOG_PATH("specular_light_debug.txt"), "at");
	}
	if (!fp)
		return;

	SYSTEMTIME st;
	GetLocalTime(&st);

	const XMFLOAT4& pbr = m_cbPerObject.vPBRParams;
	const XMFLOAT4& sh = m_cbPerFrame.vShadowParams;
	const XMFLOAT4& sun = m_cbPerFrame.vSunDirection;
	const XMFLOAT4& cam = m_cbPerFrame.vCameraPos;
	const XMFLOAT4& mat = m_cbPerObject.vMaterialParams;
	const XMFLOAT4& puddle = m_cbPerObject.vParticleParams;

	// Same L flip as terrain_ps: from-sun (z<=0) → L toward sun
	float fsx = sun.x, fsy = sun.y, fsz = sun.z;
	if (fsz > 0.0f)
	{
		fsx = -fsx;
		fsy = -fsy;
		fsz = -fsz;
	}
	float lx = -fsx, ly = -fsy, lz = -fsz;
	float llen = sqrtf(lx * lx + ly * ly + lz * lz);
	if (llen > 1e-4f)
	{
		lx /= llen; ly /= llen; lz /= llen;
	}
	else
	{
		lx = 0.35f; ly = 0.25f; lz = 0.90f;
	}
	if (lz < 0.05f)
	{
		lz = (lz < 0.0f) ? -lz : 0.25f;
		if (lz < 0.25f) lz = 0.25f;
		llen = sqrtf(lx * lx + ly * ly + lz * lz);
		lx /= llen; ly /= llen; lz /= llen;
	}

	// Flat Z-up: when looking toward sun, V≈L → H≈L → NdotH≈L.z
	const float estNdotH_lookAtSun = (lz < 0.0f) ? 0.0f : (lz > 1.0f ? 1.0f : lz);
	// Camera↔sun align on XY (matches terrain_ps "raza" — needed when sun is Y-dominant)
	const float lh = sqrtf(lx * lx + ly * ly);
	float camSunAlign = 0.0f;
	// Assume looking toward sun on ground: Vh ≈ Lh → align=1
	if (lh > 0.05f)
		camSunAlign = 1.0f; // max when player looks at sun azimuth
	const float sunUp = (lz > fabsf(ly) * 0.55f) ? lz : (fabsf(ly) * 0.55f);
	float sunUpClamped = sunUp;
	if (sunUpClamped < 0.0f) sunUpClamped = 0.0f;
	if (sunUpClamped > 1.0f) sunUpClamped = 1.0f;
	const float specForRaza = (pbr.w > 0.01f) ? pbr.w : (sh.w * 1.6f);
	const float razaEst = powf(camSunAlign, 2.8f) * (0.40f + 0.60f * sunUpClamped) * (specForRaza / 3.2f);
	const float fillEst = powf((estNdotH_lookAtSun < 1e-5f) ? 1e-5f : estNdotH_lookAtSun, 4.0f)
		* (specForRaza / 3.2f) * 0.35f;
	float amtEst = fillEst + razaEst * 0.95f;
	if (amtEst < 0.0f) amtEst = 0.0f;
	if (amtEst > 1.0f) amtEst = 1.0f;

	const int sunYDom = (fabsf(ly) > fabsf(lz) + 0.15f) ? 1 : 0;

	fprintf(fp,
		"[%02d:%02d:%02d.%03d] %s\n"
		"  expect raw=%.3f upload=%.3f | CB shadow.w(raw)=%.3f pbr.w(upload)=%.3f pbr.xyz(nEn=%.2f nStr=%.2f light=%.2f)\n"
		"  mat.z(SetMaterial/texSpec)=%.2f | sun=(%.3f,%.3f,%.3f) sunI=%.2f | L_toward=(%.3f,%.3f,%.3f) sunYDominant=%d\n"
		"  cam=(%.1f,%.1f,%.1f) | puddle yzw=(en=%.2f thr=%.2f op=%.2f)\n"
		"  VIS_HINT: estNdotH_Z=%.3f razaEst(lookAtSun)=%.3f fillEst=%.3f amtEst=%.3f\n",
		st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
		szWhere ? szWhere : "?",
		fSpecRawExpected, fSpecUploadExpected,
		sh.w, pbr.w, pbr.x, pbr.y, pbr.z,
		mat.z,
		sun.x, sun.y, sun.z, sun.w,
		lx, ly, lz, sunYDom,
		cam.x, cam.y, cam.z,
		puddle.y, puddle.z, puddle.w,
		estNdotH_lookAtSun, razaEst, fillEst, amtEst);

	// Diagnosis lines
	if (fSpecRawExpected >= 0.0f && fabsf(sh.w - fSpecRawExpected) > 0.02f)
		fprintf(fp, "  DIAG: FAIL shadow.w != expect raw (slider/CB per-frame not sticking)\n");
	if (fSpecUploadExpected >= 0.0f && fabsf(pbr.w - fSpecUploadExpected) > 0.05f)
		fprintf(fp, "  DIAG: FAIL pbr.w != expect upload (SetTerrainVisualParams lost / mesh overwrite)\n");
	if (sh.w < 0.01f && pbr.w < 0.01f)
		fprintf(fp, "  DIAG: DEAD slider/CB both ~0 — nothing to show in terrain_ps\n");
	else if (pbr.w < 0.01f && sh.w >= 0.01f)
		fprintf(fp, "  DIAG: WARN only shadow.w set; pbr.w=0 — terrain uses max(pbr.w, shadow.w*1.6) so OK via backup\n");
	else if (sunYDom && estNdotH_lookAtSun < 0.45f)
		fprintf(fp, "  DIAG: Sun is Y-dominant (Metin2). Pure Z NdotH is weak — terrain_ps uses XY cam-sun raza. Rebuild not needed for HLSL; restart client.\n");
	else if (amtEst < 0.08f)
		fprintf(fp, "  DIAG: WEAK lobe — look toward sun azimuth on ground. CB values ARE set.\n");
	else
		fprintf(fp, "  DIAG: CB OK + sheen should be VISIBLE when looking toward sun (amtEst=%.3f).\n", amtEst);
	if (puddle.y > 0.5f && puddle.z < 1.15f)
		fprintf(fp, "  DIAG: NOTE Balti/puddles ON — wet sparkle can be confused with specular slider\n");
	if (mat.z > 0.5f)
		fprintf(fp, "  DIAG: NOTE mat.z=%.2f forces terrain_vs shadowMode UV path (SetMaterial for texSpec)\n", mat.z);

	fprintf(fp, "\n");
	fclose(fp);
#endif
}

void CShaderManager::DebugLogFog(const char* szWhere,
	int uiFogEnv, float uiFogDist,
	int mapFogEnv, int envFogEnable,
	float envNear, float envFar,
	float viewDist,
	int shaderOverride, float overrideNear, float overrideFar)
{
#if !AMERIA_DEBUG_FILES()
	(void)szWhere;
	(void)uiFogEnv;
	(void)uiFogDist;
	(void)mapFogEnv;
	(void)envFogEnable;
	(void)envNear;
	(void)envFar;
	(void)viewDist;
	(void)shaderOverride;
	(void)overrideNear;
	(void)overrideFar;
	return;
#else
	char absDir[MAX_PATH];
	char absPath[MAX_PATH];
	_snprintf(absDir, sizeof(absDir), "%s\\%s", ClientPath_GetClientRoot(), CLIENT_LOGS_DIR);
	absDir[MAX_PATH - 1] = '\0';
	ClientPath_EnsureDir(absDir);
	_snprintf(absPath, sizeof(absPath), "%s\\fog-debug.txt", absDir);
	absPath[MAX_PATH - 1] = '\0';

	FILE* fp = fopen(absPath, "at");
	if (!fp)
	{
		ClientPath_EnsureDir(CLIENT_LOGS_DIR);
		fp = fopen(CLIENT_LOG_PATH("fog-debug.txt"), "at");
	}
	if (!fp)
		return;

	SYSTEMTIME st;
	GetLocalTime(&st);

	const XMFLOAT4& fogP = m_cbPerFrame.vFogParams;
	const XMFLOAT4& fogC = m_cbPerFrame.vFogColor;
	const XMFLOAT4& cam = m_cbPerFrame.vCameraPos;
	const float cbStart = fogP.x;
	const float cbEnd = fogP.y;
	const float cbEn = fogP.w;
	const float band = (cbEnd > cbStart) ? (cbEnd - cbStart) : 0.0f;
	const float mid = cbStart + band * 0.5f;
	float tSlider = -1.0f;
	if (uiFogDist >= 0.0f)
		tSlider = uiFogDist / 16384.0f;

	fprintf(fp,
		"[%02d:%02d:%02d.%03d] %s\n"
		"  UI: fogEnv=%d fogDist=%.0f (t=%.3f 0=weak..1=dense) | mapFogEnv=%d env.bFogEnable=%d\n"
		"  ENV baseline: near=%.0f far=%.0f | override=%d near=%.0f far=%.0f | viewDist=%.0f\n"
		"  CB: start=%.0f end=%.0f w(en)=%.2f | color=(%.2f,%.2f,%.2f) a=%.2f\n"
		"  flags: m_bFogEnabled=%d volStart=%.0f volDensity=%.2f | cam=(%.0f,%.0f,%.0f)\n"
		"  MATH: band=%.0f mid=%.0f | soft floor start>=8000 (haze inside view)\n",
		st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
		szWhere ? szWhere : "?",
		uiFogEnv, uiFogDist, tSlider,
		mapFogEnv, envFogEnable,
		envNear, envFar,
		shaderOverride, overrideNear, overrideFar, viewDist,
		cbStart, cbEnd, cbEn,
		fogC.x, fogC.y, fogC.z, fogC.w,
		m_bFogEnabled ? 1 : 0, m_volFogStart, m_volFogDensity,
		cam.x, cam.y, cam.z,
		band, mid);

	const bool gateOn = (mapFogEnv > 0 && envFogEnable > 0);
	const bool cbOn = (m_bFogEnabled && cbEn > 0.5f);
	const float camLen2 = cam.x * cam.x + cam.y * cam.y + cam.z * cam.z;

	if (camLen2 < 1.0f)
		fprintf(fp, "  DIAG: FAIL cam≈(0,0,0) — fog distance = |worldPos| → solid paint on near meshes\n");
	if (uiFogEnv == 0)
		fprintf(fp, "  DIAG: UI checkbox OFF — ApplyFogDensityFromSlider early-outs; no distant haze from slider\n");
	if (mapFogEnv == 0)
		fprintf(fp, "  DIAG: map m_bFogEnviroment OFF — BeginEnvironment will force CB fog off\n");
	if (envFogEnable == 0)
		fprintf(fp, "  DIAG: env.bFogEnable=0 (msenv) — map fog gate fails even if UI ON\n");
	if (uiFogEnv > 0 && mapFogEnv >= 0 && envFogEnable >= 0 && !gateOn)
		fprintf(fp, "  DIAG: UI ON but gate OFF (need mapFogEnv AND env.bFogEnable)\n");
	if (gateOn && !cbOn)
		fprintf(fp, "  DIAG: gate ON but CB fog disabled (w=%.2f m_bFog=%d) — SetFog/SetFogEnabled lost?\n", cbEn, m_bFogEnabled ? 1 : 0);
	if (cbOn && viewDist > 0.0f && cbStart < viewDist * 0.85f && cbEnd > viewDist * 0.95f)
		fprintf(fp, "  DIAG: OK distant haze band inside view (start=%.0f view=%.0f) — look at horizon\n", cbStart, viewDist);
	else if (cbOn && viewDist > 0.0f && cbStart > viewDist * 0.95f)
		fprintf(fp, "  DIAG: start beyond/at viewDist — haze barely visible; lower start\n");
	if (cbOn && (fogC.z > fogC.x + 0.08f && fogC.z > fogC.y + 0.05f))
		fprintf(fp, "  DIAG: fog color still bluish (%.2f,%.2f,%.2f) — desaturate path may not have run\n", fogC.x, fogC.y, fogC.z);
	if (cbOn && gateOn && camLen2 >= 1.0f)
		fprintf(fp, "  DIAG: OK path — gray distant haze on far terrain/trees\n");
	if (!cbOn && uiFogEnv < 0 && mapFogEnv < 0)
		fprintf(fp, "  DIAG: CB fog off (no UI context passed)\n");

	fprintf(fp, "\n");
	fclose(fp);
#endif
}

void CShaderManager::SetShadowMatrices(const Matrix* pBig, const Matrix* pLocal)
{
	if (pBig)
		m_cbPerFrame.matShadowBig = XMMatrixTranspose(XMLoadFloat4x4((const XMFLOAT4X4*)pBig));
	if (pLocal)
		m_cbPerFrame.matShadowLocal = XMMatrixTranspose(XMLoadFloat4x4((const XMFLOAT4X4*)pLocal));
	m_bPerFrameDirty = true;
}

void CShaderManager::SetCascadeSplits(float s0, float s1, float s2, float s3)
{
	m_cbPerFrame.vCascadeSplits.x = s0;
	m_cbPerFrame.vCascadeSplits.y = s1;
	m_cbPerFrame.vCascadeSplits.z = s2;
	m_cbPerFrame.vCascadeSplits.w = s3;
	m_bPerFrameDirty = true;
}

void CShaderManager::SetDiffuseColor(float r, float g, float b, float a)
{
	XMFLOAT4& cur = m_cbPerObject.vDiffuseColor;
	if (cur.x == r && cur.y == g && cur.z == b && cur.w == a)
		return;
	cur = XMFLOAT4(r, g, b, a);
	m_bPerObjectDirty = true;
}

void CShaderManager::SetMaterial(float fSpecularPower)
{
	if (m_cbPerObject.vMaterialParams.z == fSpecularPower)
		return;
	m_cbPerObject.vMaterialParams.z = fSpecularPower;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetSpecularTune(float fIntensity, float fPower)
{
	XMFLOAT4& p = m_cbPerObject.vPBRParams;
	// Sticky mob gate: refuse accidental w>=0 clears from material Apply races.
	// Specular intensity uses .z; .w < 0 is ForceDiffuse kill-switch in mesh_skinned_ps.
	if (m_bMobForceDiffuseOnly && !(fPower < 0.0f))
		fPower = -1.0f;
	// Chrome Apply (fPower > 0): never leave a leftover ForceDiffuse .w < 0, or
	// PC sash stays flat in-game after enemy packs (select has no mob ForceDiffuse).
	if (!m_bMobForceDiffuseOnly && fPower >= 0.0f && p.w < 0.0f)
		p.w = 0.0f;
	// Always dirty when entering/leaving ForceDiffuseOnly (w < 0) — early-out
	// left stale w=0 and mob fur kept cascade crush / dynamic lights.
	if (p.z == fIntensity && p.w == fPower && !(fPower < 0.0f || p.w < 0.0f))
		return;
	p.z = fIntensity;
	// Keep ForceDiffuse as w < 0. Positive "power" args are legacy — do not store
	// them in .w (would be fine) but never overwrite a cleared gate with nothing.
	if (fPower < 0.0f)
		p.w = fPower;
	else if (p.w < 0.0f)
		p.w = 0.0f;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetMobForceDiffuseOnly(bool bForce)
{
	m_bMobForceDiffuseOnly = bForce;
	XMFLOAT4& p = m_cbPerObject.vPBRParams;
	XMFLOAT4& e = m_cbPerObject.vEmissiveColor;
	if (bForce)
	{
		p.z = 0.0f;
		p.w = -1.0f;
		// Durable gate — terrain SetTerrainVisualParams owns vPBRParams.w and
		// wiped ForceDiffuse mid-frame (brown→black packs / death).
		e.w = -1.0f;
		m_bPerObjectDirty = true;
	}
	else
	{
		// Clear the kill-switch only. Do not zero .z — that is the sphere
		// intensity ApplySpecular just wrote (wiping it left sash flat).
		if (p.w < 0.0f)
			p.w = 0.0f;
		if (e.w < 0.0f)
			e.w = 0.0f;
		m_bPerObjectDirty = true;
	}
}

void CShaderManager::LockPcMeshSpecular()
{
	m_bMobForceDiffuseOnly = false;
	XMFLOAT4& p = m_cbPerObject.vPBRParams;
	XMFLOAT4& e = m_cbPerObject.vEmissiveColor;
	if (p.w < 0.0f)
		p.w = 0.0f;
	if (e.w < -0.5f)
		e.w = 0.0f;
	// mesh_ps roofGate requires z >= 1 or sash/armor chrome goes flat.
	if (p.z < 1.0f)
		p.z = 1.35f;
	XMFLOAT4& s = m_cbPerObject.vSpecularColor;
	const float specMag = s.x * s.x + s.y * s.y + s.z * s.z;
	if (specMag < 1.0e-6f)
		s = XMFLOAT4(1.0f, 1.0f, 1.0f, 48.0f);
	m_bPerObjectDirty = true;

	if (m_pContext && m_pCBSkinnedInstMeta.Get())
	{
		m_cbSkinnedInstMeta.forceDiffuseOnly = 0;
		if (UploadSkinnedInstMeta())
			m_pCBSkinnedInstMeta.BindVSPS(m_pContext, 9);
	}
	CommitChanges();
}

void CShaderManager::SetSpecularScrollOffset(float u, float v)
{
	XMFLOAT4& p = m_cbPerObject.vPBRParams;
	if (p.x == u && p.y == v)
		return;
	p.x = u;
	p.y = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetSpecularPower(float power)
{
	if (m_cbPerObject.vSpecularColor.w == power) return;
	m_cbPerObject.vSpecularColor.w = power;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetGraphicsQuality(float quality)
{
	if (m_cbPerObject.vRenderFlags.z == quality)
		return;
	m_cbPerObject.vRenderFlags.z = quality;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetWaterVisualParams(float wave, float contrast, float tint, float reflectOpacity)
{
	XMFLOAT4& p = m_cbPerObject.vParticleParams;
	const bool bSame = (p.y == wave && p.z == contrast && p.w == tint
		&& (reflectOpacity < 0.0f || p.x == reflectOpacity));
	if (bSame)
		return;
	p.y = wave;
	p.z = contrast;
	p.w = tint;
	if (reflectOpacity >= 0.0f)
		p.x = reflectOpacity;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetTerrainVisualParams(float normalEnable, float normalStrength, float lightMultiply, float specularEnable)
{
	// Always write — early-out skipped so mesh SetSpecularTune(0) cannot leave stale 0
	// while splat thinks "same as last frame" and skips upload.
	XMFLOAT4& p = m_cbPerObject.vPBRParams;
	p.x = normalEnable;
	p.y = normalStrength;
	p.z = lightMultiply;
	// Never wipe mob ForceDiffuse while sticky — emissive.w is the durable gate,
	// but keep w < 0 consistent so shaders that only check PBR still work.
	if (m_bMobForceDiffuseOnly)
		p.w = -1.0f;
	else
		p.w = specularEnable;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetTwoTextureBlend(bool bEnabled)
{
	m_bTwoTextureBlend = bEnabled;

	float v = bEnabled ? 1.0f : 0.0f;
	if (m_cbPerObject.vMaterialParams.w == v)
		return;
	m_cbPerObject.vMaterialParams.w = v;
	m_bPerObjectDirty = true;
}

// Sky mode for sky_ps (aurora/stars/…). Lives in CBClouds.p1.w — NEVER in
// vRenderFlags.x (that flag is CharacterShadowPass; sharing it killed shadows
// / specular / SpeedTree color when a sky mode leaked into the world pass).
void CShaderManager::SetSkyMode(int mode)
{
	float v = (float)mode;
	if (m_cbClouds.p1.w != v)
	{
		m_cbClouds.p1.w = v;
		// Keep shadow-pass flag clear while sky selects its mode.
		SetCharacterShadowPass(false);
	}
	// sky_ps reads p1.w. BeginSky used to upload this buffer before SetSkyMode,
	// so Aurora/Sterne/Nightmare/Cosmos stayed on the standard gradient.
	if (m_pContext)
	{
		m_pCBClouds.Update(m_pContext, m_cbClouds);
		m_pCBClouds.BindPS(m_pContext, 4);
	}
}

// Live procedural day-sky controls (read by sky_procedural_ps via the dedicated CBClouds).
// Stored CPU-side here; uploaded + bound in BeginSkyProcedural().
void CShaderManager::SetCloudParams(float size, float coverage, float soft, float speed, float shadow, float windAngle, float sunGlow)
{
	// Preserve skyMode in p1.w (SetSkyMode) — don't clobber with 0.
	const float skyMode = m_cbClouds.p1.w;
	m_cbClouds.p0 = XMFLOAT4(size, coverage, soft, speed);
	m_cbClouds.p1 = XMFLOAT4(shadow, windAngle, sunGlow, skyMode);
}

void CShaderManager::SetCloudColors(float topR, float topG, float topB, float horR, float horG, float horB, float cloudR, float cloudG, float cloudB)
{
	m_cbClouds.skyTop     = XMFLOAT4(topR, topG, topB, 1.0f);
	m_cbClouds.skyHorizon = XMFLOAT4(horR, horG, horB, 1.0f);
	m_cbClouds.cloudTint  = XMFLOAT4(cloudR, cloudG, cloudB, 1.0f);
}

void CShaderManager::SetCloudSun(float azimuth, float elevation, float tightness, float godRaysOn)
{
	m_cbClouds.sun = XMFLOAT4(azimuth, elevation, tightness, godRaysOn);
}

// Lightmap modulate (dungeon blocks): pure DX9-style tex0 * tex1 in mesh2tex_ps.
// vMaterialParams.w == 2.0 is the shader signal for this mode. Unlike
// SetTwoTextureBlend (shadow-receive), it does NOT set m_bTwoTextureBlend, so the
// second texture (the baked lightmap) is still bound in RenderMeshNodeListWithTwoTexture.
void CShaderManager::SetLightmapModulate(bool bEnabled)
{
	float v = bEnabled ? 2.0f : 0.0f;
	if (m_cbPerObject.vMaterialParams.w == v)
		return;
	m_cbPerObject.vMaterialParams.w = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetParticleColorOp(BYTE byColorOp)
{
	const float v = (float)byColorOp;
	if (m_cbPerObject.vParticleParams.x == v)
		return;
	m_cbPerObject.vParticleParams.x = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetParticleDestBlend(DWORD destBlend)
{
	const float v = (float)destBlend;
	if (m_cbPerObject.vParticleParams.y == v)
		return;
	m_cbPerObject.vParticleParams.y = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetMiniMapMaskLatch(bool bEnabled)
{
	const float v = bEnabled ? 1.0f : 0.0f;
	if (m_cbPerObject.vParticleParams.z == v)
		return;
	m_cbPerObject.vParticleParams.z = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetTextureMatrix(int slot, const Matrix* pMatrix)
{
	if (!pMatrix) return;

	XMMATRIX mat = XMLoadFloat4x4((const XMFLOAT4X4*)pMatrix);
	mat = XMMatrixTranspose(mat);

	if (slot == 0)
		m_cbPerObject.matTexture0 = mat;
	else if (slot == 1)
		m_cbPerObject.matTexture1 = mat;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetParticleColor(DWORD dwColor)
{
	m_dwParticleColor = dwColor;
	XMFLOAT4 v(
		((dwColor >> 16) & 0xFF) / 255.0f,
		((dwColor >> 8) & 0xFF) / 255.0f,
		(dwColor & 0xFF) / 255.0f,
		((dwColor >> 24) & 0xFF) / 255.0f
	);
	// Do not force A=1: particle fade and texture-alpha sprites use A=0..1.
	// Skill RGB is packed with the particle's own alpha in GetColor().
	XMFLOAT4& cur = m_cbPerObject.vParticleColor;
	if (cur.x == v.x && cur.y == v.y && cur.z == v.z && cur.w == v.w)
		return;
	cur = v;
	m_bPerObjectDirty = true;
}

void CShaderManager::SetSkyTint(DWORD dwColor)
{
	XMFLOAT4 vFactor(
		((dwColor >> 16) & 0xFF) / 255.0f,
		((dwColor >> 8) & 0xFF) / 255.0f,
		(dwColor & 0xFF) / 255.0f,
		((dwColor >> 24) & 0xFF) / 255.0f
	);
	m_dwSkyTint = dwColor;
	XMFLOAT4& cur = m_cbPerObject.vSkyTint;
	if (cur.x == vFactor.x && cur.y == vFactor.y && cur.z == vFactor.z && cur.w == vFactor.w)
		return;
	cur = vFactor;
	m_bPerObjectDirty = true;
}

bool CShaderManager::IsLightEnabled(UINT index) const
{
	if (index >= MAX_SHADER_LIGHTS) return false;
	return m_cbLighting.lights[index].Direction.w > 0.5f;
}

void CShaderManager::SetFogColor(DWORD dwColor)
{
	float a = ((dwColor >> 24) & 0xFF) / 255.0f;
	if (a < 0.01f)
		a = 1.0f;
	float r = ((dwColor >> 16) & 0xFF) / 255.0f;
	float g = ((dwColor >> 8) & 0xFF) / 255.0f;
	float b = (dwColor & 0xFF) / 255.0f;
	float luma = r * 0.30f + g * 0.50f + b * 0.20f;
	if (luma >= 0.12f && !CSkyBox::IsEnclosedNoSky())
	{
		const float gray = luma * 0.55f + 0.42f;
		const float k = 0.72f;
		r = r + (gray - r) * k;
		g = g + (gray - g) * k;
		b = b + (gray - b) * k;
	}
	float sr, sg, sb;
	if (CSkyBox::GetSkyFogColor(sr, sg, sb))
	{
		r = sr;
		g = sg;
		b = sb;
	}
	m_cbPerFrame.vFogColor = XMFLOAT4(r, g, b, a);
	m_bPerFrameDirty = true;
	ReapplyVolFogDials();
}

void CShaderManager::SetAlphaTestRefByte(DWORD dwRef)
{
	m_dwAlphaTestRef = dwRef;
	m_cbPerObject.vMaterialParams.x = (float)dwRef / 255.0f;
	m_bPerObjectDirty = true;
}

void CShaderManager::GetMaterial(TMaterial* pMaterial) const
{
	if (pMaterial)
		*pMaterial = m_CurrentMaterial;
}

void CShaderManager::LightEnable(UINT index, BOOL bEnable)
{
	EnableLight(index, bEnable != FALSE);
}

void CShaderManager::SyncLightingToContext(ID3D11DeviceContext* pDeferredCtx, ID3D11Buffer* pCBLighting)
{
	if (!pDeferredCtx || !pCBLighting)
		return;

	// Map and copy the lighting constant buffer data
	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(pDeferredCtx->Map(pCBLighting, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, &m_cbLighting, sizeof(CBLighting));
		pDeferredCtx->Unmap(pCBLighting, 0);
	}

	pDeferredCtx->VSSetConstantBuffers(2, 1, &pCBLighting);
	pDeferredCtx->PSSetConstantBuffers(2, 1, &pCBLighting);
}

void CShaderManager::UpdateSkinningOnContext(ID3D11DeviceContext* pDeferredCtx, ID3D11Buffer* pCBSkinning,
	const Matrix* pBoneMatrices, int boneCount)
{
	if (!pDeferredCtx || !pCBSkinning || !pBoneMatrices || boneCount <= 0)
		return;

	// Clamp to maximum bones
	if (boneCount > MAX_BONES)
		boneCount = MAX_BONES;

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (SUCCEEDED(pDeferredCtx->Map(pCBSkinning, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		CBSkinning* pData = reinterpret_cast<CBSkinning*>(mapped.pData);

		// WRITE_DISCARD → whole CB undefined: memcpy live bones + memcpy identity tail.
		static XMMATRIX s_identityBones[MAX_BONES];
		static bool s_identityReady = false;
		if (!s_identityReady)
		{
			const XMMATRIX id = XMMatrixIdentity();
			for (int i = 0; i < MAX_BONES; ++i)
				s_identityBones[i] = id;
			s_identityReady = true;
		}
		memcpy(pData->boneMatrices, pBoneMatrices, (size_t)boneCount * sizeof(XMMATRIX));
		if (boneCount < MAX_BONES)
		{
			memcpy(pData->boneMatrices + boneCount,
				s_identityBones + boneCount,
				(size_t)(MAX_BONES - boneCount) * sizeof(XMMATRIX));
		}

		pDeferredCtx->Unmap(pCBSkinning, 0);
	}
}

void CShaderManager::SetSpeedTreeTreePosition(const float* p)
{
	if (!p) return;
	m_cbSpeedTree.vTreePos = XMFLOAT4(p[0], p[1], p[2], p[3]);
	m_bSpeedTreeDirty = true;
}

void CShaderManager::SetSpeedTreeLeafLightingAdjustment(const float* p)
{
	if (!p) return;
	m_cbSpeedTree.vLeafLightingAdj = XMFLOAT4(p[0], p[1], p[2], p[3]);
	m_bSpeedTreeDirty = true;
}

void CShaderManager::SetSpeedTreeMaterial(const float* p)
{
	if (!p) return;
	m_cbSpeedTree.vMaterialDiffuse = XMFLOAT4(p[0], p[1], p[2], p[3]);
	m_cbSpeedTree.vMaterialAmbient = XMFLOAT4(p[4], p[5], p[6], p[7]);
	m_bSpeedTreeDirty = true;
}

void CShaderManager::SetSpeedTreeCompoundMatrix(const float* p)
{
	if (!p) return;
	m_cbPerObject.matWorldViewProj = XMMATRIX(
		p[0], p[1], p[2], p[3],
		p[4], p[5], p[6], p[7],
		p[8], p[9], p[10], p[11],
		p[12], p[13], p[14], p[15]);
	m_bPerObjectDirty = true;
}

void CShaderManager::SetGodRaysRayParams(float fDensity, float fWeight, float fExposure, int nSamples)
{
	m_cbGodRays.vRayParams.x = fDensity;
	m_cbGodRays.vRayParams.y = fWeight;
	m_cbGodRays.vRayParams.z = fExposure;
	m_cbGodRays.vRayParams.w = (float)nSamples;
	m_bGodRaysDirty = true;
}

bool CShaderManager::DispatchFlyTraceCS(const FlyTraceSegmentInput* pSegments, UINT count)
{
	if (!m_bFlyTraceCSAvailable || !pSegments || count == 0)
		return false;

	if (count > MAX_FLYTRACE_SEGMENTS)
		count = MAX_FLYTRACE_SEGMENTS;

	ID3D11DeviceContext* pCtx = m_pContext;
	if (!pCtx)
		return false;

	D3D11_MAPPED_SUBRESOURCE mapped{};
	if (FAILED(pCtx->Map(m_flyTraceCSInput.pBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		return false;

	memcpy(mapped.pData, pSegments, count * sizeof(FlyTraceSegmentInput));
	pCtx->Unmap(m_flyTraceCSInput.pBuffer, 0);

	CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
	if (!pCam)
		return false;

	const Vector3& vEye = pCam->GetEye();
	const Vector3& vView = pCam->GetView();

	m_cbFlyTraceCS.camEye = XMFLOAT3(vEye.x, vEye.y, vEye.z);
	m_cbFlyTraceCS.camFwd = XMFLOAT3(vView.x, vView.y, vView.z);
	m_cbFlyTraceCS.segmentCount = count;

	if (!m_pCBFlyTraceCS.Update(pCtx, m_cbFlyTraceCS))
		return false;

	CSSetSRV(0, m_flyTraceCSInput.pSRV);
	CSSetUAV(0, m_flyTraceCSOutput.pUAV);
	m_pCBFlyTraceCS.BindCS(pCtx, 0);

	UINT groups = (count + 63) / 64;
	DispatchCompute(CS_FLYTRACE, groups);

	CSUnbindResources();
	InvalidateIACache();

	return true;
}

void CShaderManager::SetActorMeshPass(bool bEnabled)
{
	static float s_fSavedW = 0.0f;
	static bool s_bActive = false;
	XMFLOAT4& p = m_cbPerObject.vParticleParams;
	if (bEnabled)
	{
		if (!s_bActive)
		{
			s_fSavedW = p.w;
			s_bActive = true;
		}
		if (p.w != -7.0f)
		{
			p.w = -7.0f;
			m_bPerObjectDirty = true;
		}
	}
	else if (s_bActive)
	{
		s_bActive = false;
		if (p.w != s_fSavedW)
		{
			p.w = s_fSavedW;
			m_bPerObjectDirty = true;
		}
	}
}
