#include "StdAfx.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/ResourceManager.h"
#include "EffectMeshInstance.h"
#include "EffectInstance.h"
#include "EffectParticlePoolLock.h"
#include "../UserInterface/Locale_inc.h"
#include "../eterlib/GrpMath.h"

#include "../EterBase/StepTimer.h"
#include <string.h>

static bool IsGroundGrassEffectMesh(const char* szName)
{
	if (!szName || !szName[0])
		return false;

	char buf[256];
	int n = 0;
	for (; szName[n] && n < 255; ++n)
	{
		char c = szName[n];
		if (c >= 'A' && c <= 'Z')
			c = (char)(c + 32);
		buf[n] = c;
	}
	buf[n] = 0;
	if (strstr(buf, "glass"))
		return false;
	if (strstr(buf, "grass") || strstr(buf, "iarba") || strstr(buf, "bladegrass"))
		return true;
	return false;
}

CDynamicPool<CEffectMeshInstance>		CEffectMeshInstance::ms_kPool;

void CEffectMeshInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

CEffectMeshInstance* CEffectMeshInstance::New()
{
#if defined(ENABLE_FX_PARALLEL_UPDATE) && ENABLE_FX_PARALLEL_UPDATE
	CEffectParticlePoolLock lock;
#endif
	return ms_kPool.Alloc();
}

void CEffectMeshInstance::Delete(CEffectMeshInstance* pkMeshInstance)
{
	pkMeshInstance->Destroy();
#if defined(ENABLE_FX_PARALLEL_UPDATE) && ENABLE_FX_PARALLEL_UPDATE
	CEffectParticlePoolLock lock;
#endif
	ms_kPool.Free(pkMeshInstance);
}

BOOL CEffectMeshInstance::isActive()
{
	if (!CEffectElementBaseInstance::isActive())
		return FALSE;

	if (!m_MeshFrameController.isActive())
		return FALSE;

	for (DWORD j = 0; j < m_TextureInstanceVector.size(); ++j)
	{
		int iCurrentFrame = m_MeshFrameController.GetCurrentFrame();
		if (m_TextureInstanceVector[j].TextureFrameController.isActive(iCurrentFrame))
			return TRUE;
	}

	return FALSE;
}

bool CEffectMeshInstance::OnUpdate(float fElapsedTime)
{
	if (!isActive())
		return false;

	if (m_MeshFrameController.isActive())
		m_MeshFrameController.Update(fElapsedTime);

	for (DWORD j = 0; j < m_TextureInstanceVector.size(); ++j)
	{
		int iCurrentFrame = m_MeshFrameController.GetCurrentFrame();
		if (m_TextureInstanceVector[j].TextureFrameController.isActive(iCurrentFrame))
			m_TextureInstanceVector[j].TextureFrameController.Update(fElapsedTime);
	}

	return true;
}

void CEffectMeshInstance::OnRender()
{
	if (!isActive())
		return;

	CEffectMesh * pEffectMesh = m_roMesh.GetPointer();
	if (!pEffectMesh)
		return;

	for (DWORD i = 0; i < pEffectMesh->GetMeshCount(); ++i)
	{
		assert(i < m_TextureInstanceVector.size());

		CFrameController & rTextureFrameController = m_TextureInstanceVector[i].TextureFrameController;
		if (!rTextureFrameController.isActive(m_MeshFrameController.GetCurrentFrame()))
			continue;

		int iBillboardType = m_pMeshScript->GetBillboardType(i);

		Matrix m_matWorld;
		MatrixIdentity(&m_matWorld);

		switch(iBillboardType)
		{
			case MESH_BILLBOARD_TYPE_ALL:
				{
					Matrix matTemp;
					MatrixRotationX(&matTemp, XM_PIDIV2);  // 90 degrees in radians (π/2)
					MatrixInverse(&m_matWorld, NULL, &CScreen::GetViewMatrix());

					m_matWorld = matTemp * m_matWorld;
				}
				break;

			case MESH_BILLBOARD_TYPE_Y:
				{
					Matrix matTemp;
					MatrixIdentity(&matTemp);

					MatrixInverse(&matTemp, NULL, &CScreen::GetViewMatrix());
					m_matWorld._11 = matTemp._11;
					m_matWorld._12 = matTemp._12;
					m_matWorld._21 = matTemp._21;
					m_matWorld._22 = matTemp._22;
				}
				break;

			case MESH_BILLBOARD_TYPE_MOVE:
				{
					Vector3 Position;
					m_pMeshScript->GetPosition(m_fLocalTime, Position);
					Vector3 LastPosition;
					m_pMeshScript->GetPosition(m_fLocalTime - DX::StepTimer::Instance().GetElapsedSeconds(), LastPosition);
					Position -= LastPosition;
					if (Vec3LengthSq(&Position)>0.001f)
					{
						Vec3Normalize(&Position,&Position);
						Quaternion q = SafeRotationNormalizedArc(Vector3(0.0f,-1.0f,0.0f),Position);
						MatrixRotationQuaternion(&m_matWorld,&q);
					}
				}
				break;
		}

		SHADERMANAGER.BeginEffectMesh();
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
		SHADERMANAGER.SetTextureColorSwap(false);
		const BOOL bDepth = SHADERMANAGER.GetWorldParticleDepthTest() ? TRUE : FALSE;
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, bDepth);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);

		const bool bGroundGrass = IsGroundGrassEffectMesh(m_pMeshScript->GetMeshFileName());

		if (!m_pMeshScript->isBlendingEnable(i))
		{
			SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
			SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
			SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
		}
		else
		{
			int iBlendingSrcType = m_pMeshScript->GetBlendingSrcType(i);
			int iBlendingDestType = m_pMeshScript->GetBlendingDestType(i);
			if (iBlendingSrcType == 12)
				iBlendingSrcType = BLEND_SRCALPHA;
			else if (iBlendingSrcType == 13)
				iBlendingSrcType = BLEND_INVSRCALPHA;
			if (iBlendingDestType == 12)
				iBlendingDestType = BLEND_INVSRCALPHA;
			else if (iBlendingDestType == 13)
				iBlendingDestType = BLEND_SRCALPHA;
			// Grass MSE uses dest=ONE (additive) + near-white ColorFactor -> neon glow.
			if (bGroundGrass)
			{
				iBlendingSrcType = BLEND_SRCALPHA;
				iBlendingDestType = BLEND_INVSRCALPHA;
			}
			SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, iBlendingSrcType);
			SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, iBlendingDestType);
			SHADERMANAGER.SetParticleDestBlend((DWORD)iBlendingDestType);
		}

		Vector3 Position;
		m_pMeshScript->GetPosition(m_fLocalTime, Position);
		m_matWorld._41 = Position.x;
		m_matWorld._42 = Position.y;
		m_matWorld._43 = Position.z;
		m_matWorld = m_matWorld * *mc_pmatLocal;
		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matWorld);

		BYTE byType = TEXOP_MODULATE;  // Default to modulate
		Color meshColor(1.0f, 1.0f, 1.0f, 1.0f);
		m_pMeshScript->GetColorOperationType(i, &byType);
		SHADERMANAGER.SetParticleColorOp(byType);
		{
			Color dxColor(1.0f, 1.0f, 1.0f, 1.0f);
			m_pMeshScript->GetColorFactor(i, &dxColor);
			meshColor = dxColor;
			if (bGroundGrass)
			{
				meshColor.r *= 0.50f;
				meshColor.g *= 0.44f;
				meshColor.b *= 0.26f;
			}
		}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		if (IsSkillColorActive(m_dwSkillColor))
		{
			Color sk(m_dwSkillColor);
			meshColor.r = sk.r;
			meshColor.g = sk.g;
			meshColor.b = sk.b;
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
			if (m_bEffectColorMask)
				SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_EFFECT_OVERRIDE);
			else
#endif
			if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
				SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_SKILL_OVERRIDE);
			else
				// Tint the authored ray texture. SKILL_OVERRIDE drops the RGB
				// falloff and leaves only the bright core (thin streaks).
				SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
			// Only near-black needs alpha blend; keep additive soft glow otherwise.
			if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
			{
				SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
				SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
				SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
			}
		}
#endif

		TTimeEventTableFloat * TableAlpha;

		float fAlpha = 1.0f;
		if (m_pMeshScript->GetTimeTableAlphaPointer(i, &TableAlpha) && !TableAlpha->empty())
			GetTimeEventBlendValue(m_fLocalTime,*TableAlpha, &fAlpha);

		// Render
		CEffectMesh::TEffectMeshData * pMeshData = pEffectMesh->GetMeshDataPointer(i);

		assert(m_MeshFrameController.GetCurrentFrame() < pMeshData->EffectFrameDataVector.size());
		CEffectMesh::TEffectFrameData & rFrameData = pMeshData->EffectFrameDataVector[m_MeshFrameController.GetCurrentFrame()];

		float fFinalAlpha = fAlpha * rFrameData.fVisibility;
		if (fFinalAlpha < 0.004f)  // ~1/255, essentially invisible
			continue;

		int iSrc = m_pMeshScript->GetBlendingSrcType(i);
		if (iSrc == BLEND_ONE)
		{
			meshColor.r *= fFinalAlpha;
			meshColor.g *= fFinalAlpha;
			meshColor.b *= fFinalAlpha;
		}
		meshColor.a = fFinalAlpha;

		ID3D11ShaderResourceView * pEffectTexture = NULL;
		DWORD dwcurTextureFrame = rTextureFrameController.GetCurrentFrame();
		if (dwcurTextureFrame < m_TextureInstanceVector[i].TextureInstanceVector.size())
		{
			CGraphicImageInstance * pImageInstance = m_TextureInstanceVector[i].TextureInstanceVector[dwcurTextureFrame];
			if (pImageInstance && pImageInstance->GetTexturePointer())
				pEffectTexture = pImageInstance->GetTexturePointer()->GetD3DTexture();
		}
		SHADERMANAGER.SetShaderResource(0, pEffectTexture);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		if (!IsSkillColorActive(m_dwSkillColor) && pEffectTexture && byType == TEXOP_SELECTARG2)
#else
		if (pEffectTexture && byType == TEXOP_SELECTARG2)
#endif
			SHADERMANAGER.SetParticleColorOp(TEXOP_MODULATE);

		const DWORD dwPacked =
			((DWORD)(max(0.0f, min(1.0f, meshColor.a)) * 255.0f) << 24) |
			((DWORD)(max(0.0f, min(1.0f, meshColor.r)) * 255.0f) << 16) |
			((DWORD)(max(0.0f, min(1.0f, meshColor.g)) * 255.0f) << 8) |
			((DWORD)(max(0.0f, min(1.0f, meshColor.b)) * 255.0f));

		if (SHADERMANAGER.IsInitialized())
		{
			SHADERMANAGER.SetParticleColor(dwPacked);
			SHADERMANAGER.SetDiffuseColor(meshColor.r, meshColor.g, meshColor.b, meshColor.a);
		}

		if (rFrameData.dwIndexCount) // @fixme027
		{
			const UINT vertCount = (rFrameData.dwIndexCount / 3) * 3;
			if (vertCount == 0 || rFrameData.PDTVertexVector.size() < vertCount)
				continue;

			const bool bBatch =
				CEffectInstance::ms_bBatchRenderState
				&& SHADERMANAGER.IsParticleBatchingActive();

			if (bBatch)
			{
				static std::vector<TPDTVertex> s_worldVerts;
				s_worldVerts.resize(vertCount);
				for (UINT vi = 0; vi < vertCount; ++vi)
				{
					const TPTVertex& src = rFrameData.PDTVertexVector[vi];
					Vector3 pos(src.position.x, src.position.y, src.position.z);
					Vec3TransformCoord(&pos, &pos, &m_matWorld);
					s_worldVerts[vi].position.x = pos.x;
					s_worldVerts[vi].position.y = pos.y;
					s_worldVerts[vi].position.z = pos.z;
					s_worldVerts[vi].diffuse = dwPacked;
					s_worldVerts[vi].texCoord = src.texCoord;
				}

				CShaderManager::EffectMeshBatchKey key = {};
				key.effectKind = 1;
				key.pTexture = pEffectTexture;
				if (!m_pMeshScript->isBlendingEnable(i))
				{
					key.srcBlend = BLEND_SRCALPHA;
					key.destBlend = BLEND_INVSRCALPHA;
				}
				else
				{
					int iBlendingSrcType = m_pMeshScript->GetBlendingSrcType(i);
					int iBlendingDestType = m_pMeshScript->GetBlendingDestType(i);
					if (iBlendingSrcType == 12)
						iBlendingSrcType = BLEND_SRCALPHA;
					else if (iBlendingSrcType == 13)
						iBlendingSrcType = BLEND_INVSRCALPHA;
					if (iBlendingDestType == 12)
						iBlendingDestType = BLEND_INVSRCALPHA;
					else if (iBlendingDestType == 13)
						iBlendingDestType = BLEND_SRCALPHA;
					if (bGroundGrass)
					{
						iBlendingSrcType = BLEND_SRCALPHA;
						iBlendingDestType = BLEND_INVSRCALPHA;
					}
					key.srcBlend = (DWORD)iBlendingSrcType;
					key.destBlend = (DWORD)iBlendingDestType;
				}
#ifdef ENABLE_SKILL_COLOR_SYSTEM
				if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
				{
					key.srcBlend = BLEND_SRCALPHA;
					key.destBlend = BLEND_INVSRCALPHA;
				}
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
				if (IsSkillColorActive(m_dwSkillColor))
				{
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
					if (m_bEffectColorMask)
						key.colorOp = PARTICLE_COLOROP_EFFECT_OVERRIDE;
					else
#endif
					if (SkillColorNeedsAlphaBlend(m_dwSkillColor))
						key.colorOp = PARTICLE_COLOROP_SKILL_OVERRIDE;
					else
						key.colorOp = PARTICLE_COLOROP_MODULATE;
				}
				else
#endif
				{
					key.colorOp = byType;
					if (pEffectTexture && byType == TEXOP_SELECTARG2)
						key.colorOp = TEXOP_MODULATE;
				}
				key.depthTest = bDepth ? 1 : 0;
				SHADERMANAGER.AddEffectMeshToBatch(key, s_worldVerts.data(), vertCount);
			}
			else
			{
				SHADERMANAGER.DrawDynamic(TOPOLOGY_TRIANGLELIST,
										 rFrameData.dwIndexCount/3,
										 &rFrameData.PDTVertexVector[0],
										 sizeof(TPTVertex));
				SHADERMANAGER.StatsNoteMeshElem();
			}
		}
	}
}

void CEffectMeshInstance::OnSetDataPointer(CEffectElementBase * pElement)
{
	CEffectMeshScript * pMesh = (CEffectMeshScript *)pElement;
	m_pMeshScript = pMesh;

	const char * c_szMeshFileName = pMesh->GetMeshFileName();

	m_pEffectMesh = (CEffectMesh *) CResourceManager::Instance().GetResourcePointer(c_szMeshFileName);

	if (!m_pEffectMesh)
		return;

	m_roMesh.SetPointer(m_pEffectMesh);

	m_MeshFrameController.Clear();
	const DWORD nMeshFrames = m_roMesh.GetPointer()->GetFrameCount();
	m_MeshFrameController.SetMaxFrame(nMeshFrames);
	// Short one-shot meshes (crit / penetrate / hit) ship with a frame delay of
	// ~0.3–0.5s, so the slash steps at 2–3 fps ("reluare"). Cap those to ~30 fps.
	// Long sequences keep their authored timing.
	float fMeshDelay = pMesh->GetMeshAnimationFrameDelay();
	if (nMeshFrames > 0 && nMeshFrames <= 24 && fMeshDelay > 0.10f)
		fMeshDelay = 0.033f;
	m_MeshFrameController.SetFrameTime(fMeshDelay);
	m_MeshFrameController.SetLoopFlag(pMesh->isMeshAnimationLoop());
	m_MeshFrameController.SetLoopCount(pMesh->GetMeshAnimationLoopCount());
	m_MeshFrameController.SetStartFrame(0);

	m_TextureInstanceVector.clear();
	m_TextureInstanceVector.resize(m_pEffectMesh->GetMeshCount());
	for (DWORD j = 0; j < m_TextureInstanceVector.size(); ++j)
	{
		CEffectMeshScript::TMeshData * pMeshData;
		if (!m_pMeshScript->GetMeshDataPointer(j, &pMeshData))
			continue;

		CEffectMesh* pkEftMesh=m_roMesh.GetPointer();

		if (!pkEftMesh)
			continue;

		std::vector<CGraphicImage*>* pTextureVector = pkEftMesh->GetTextureVectorPointer(j);
		if (!pTextureVector)
			continue;

		std::vector<CGraphicImage*>& rTextureVector = *pTextureVector;

		CFrameController & rFrameController = m_TextureInstanceVector[j].TextureFrameController;
		rFrameController.Clear();
		const DWORD nTexFrames = (DWORD)rTextureVector.size();
		rFrameController.SetMaxFrame(nTexFrames);
		float fTexDelay = pMeshData->fTextureAnimationFrameDelay;
		if (nTexFrames > 1 && nTexFrames <= 24 && fTexDelay > 0.10f)
			fTexDelay = 0.033f;
		rFrameController.SetFrameTime(fTexDelay);
		rFrameController.SetLoopFlag(pMeshData->bTextureAnimationLoopEnable);
		rFrameController.SetStartFrame(pMeshData->dwTextureAnimationStartFrame);

		std::vector<CGraphicImageInstance*> & rImageInstanceVector = m_TextureInstanceVector[j].TextureInstanceVector;
		rImageInstanceVector.clear();
		rImageInstanceVector.reserve(rTextureVector.size());
		for (std::vector<CGraphicImage*>::iterator itor = rTextureVector.begin(); itor != rTextureVector.end(); ++itor)
		{
			CGraphicImage * pImage = *itor;
			CGraphicImageInstance * pImageInstance = CGraphicImageInstance::ms_kPool.Alloc();
			pImageInstance->SetImagePointer(pImage);
			rImageInstanceVector.push_back(pImageInstance);
		}
	}
}

void CEffectMeshInstance_DeleteImageInstance(CGraphicImageInstance * pkInstance)
{
	CGraphicImageInstance::ms_kPool.Free(pkInstance);
}

void CEffectMeshInstance_DeleteTextureInstance(CEffectMeshInstance::TTextureInstance & rkInstance)
{
	std::vector<CGraphicImageInstance*> & rVector = rkInstance.TextureInstanceVector;
	for_each(rVector.begin(), rVector.end(), CEffectMeshInstance_DeleteImageInstance);
	rVector.clear();
}

void CEffectMeshInstance::OnInitialize()
{
#if defined(__BL_BATTLE_ROYALE__)
	m_v3Scale.x = m_v3Scale.y = m_v3Scale.z = 1.0f;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	m_dwSkillColor = 0;
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	m_bEffectColorMask = false;
#endif
#endif
}

void CEffectMeshInstance::OnDestroy()
{
	for_each(m_TextureInstanceVector.begin(), m_TextureInstanceVector.end(), CEffectMeshInstance_DeleteTextureInstance);
	m_TextureInstanceVector.clear();
	m_roMesh.SetPointer(NULL);
}

CEffectMeshInstance::CEffectMeshInstance()
{
	Initialize();
}

CEffectMeshInstance::~CEffectMeshInstance()
{
	Destroy();
}

#if defined(__BL_BATTLE_ROYALE__)
void CEffectMeshInstance::SetScale(const Vector3& c_rv3Scale)
{
	m_v3Scale = c_rv3Scale;
}
#endif
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
