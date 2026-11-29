#include "StdAfx.h"
#include <algorithm>

#include "../UserInterface/Locale_inc.h"
#include "../EterLib/ResourceManager.h"
#include "../EterLib/StateManager.h"
#include "../EterLib/Camera.h"
#include "../EterLib/CameraColorCull.h"
#include "../effectLib/EffectManager.h"
#include "../AthVegetation/AthTreeForestDX11.h"
#include "../eterBase/Timer.h"
#ifdef AET2_CUSTOM_VEGETATION
#include "../AthVegetation/VegetationManager.h"
#endif

// #include "../UserInterface/StdAfx.h"
#include "../UserInterface/PythonCharacterManager.h"
#include "../UserInterface/PythonBackground.h"

#include "../eterLib/ShaderManager.h"
#include "../eterLib/VTFInstanceManager.h"
#include "../eterLib/GrpScreen.h"
#include "../SphereLib/frustum.h"
#include "../EterGrnLib/Model.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/LODController.h"
#include "../EterGrnLib/ThingInstance.h"
#include "Area.h"
#include "PropertyManager.h"
#include "Property.h"
#include "../UserInterface/PythonApplication.h"
#include "MapEffectPerfTracker.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfMapPerformance.h"
#endif
#include <boost/algorithm/string.hpp>
#include <cstring>

#if defined(__BL_STONE_DOOR__)
#include "DoorManager.h"
#endif

CDynamicPool<CArea::TObjectInstance>	CArea::ms_ObjectInstancePool;
CDynamicPool<CAttributeInstance>		CArea::ms_AttributeInstancePool;
CDynamicPool<CArea::TAmbienceInstance>	CArea::ms_AmbienceInstancePool;
CDynamicPool<CDungeonBlock>				CArea::ms_DungeonBlockInstancePool;
CDynamicPool<CArea>						CArea::ms_kPool;

void CArea::TObjectData::InitializeRotation()
{
	m_fYaw=m_fPitch=m_fRoll=0.0f;
}

CArea* CArea::New()
{
	return ms_kPool.Alloc();
}

void CArea::Delete(CArea* pkArea)
{
	pkArea->Clear();
	ms_kPool.Free(pkArea);
}

void CArea::DestroySystem()
{
	ms_kPool.Destroy();

	ms_ObjectInstancePool.Destroy();
	ms_AttributeInstancePool.Destroy();
	ms_AmbienceInstancePool.Destroy();
	ms_DungeonBlockInstancePool.Destroy();
}

void CArea::__UpdateAniThingList()
{
	{
		CGraphicThingInstance* pkThingInst;
		static DWORD s_lodFrame = 0;
		++s_lodFrame;

		const Vector3& vRef = Frustum::Instance().characterPosition;
		// Far props: LOD every 4th frame while walking into dense towns (bridge?city hitch).
		const float kFarLodDistSq = 9000.0f * 9000.0f;

		TThingInstanceVector::iterator i=m_ThingCloneInstaceVector.begin();
		while (i!=m_ThingCloneInstaceVector.end())
		{
			pkThingInst=*i++;
			if (!pkThingInst->isShow())
				continue;

			const Vector3& pos = pkThingInst->GetPosition();
			const float dx = pos.x - vRef.x;
			const float dy = pos.y - vRef.y;
			const float dz = pos.z - vRef.z;
			const float distSq = dx * dx + dy * dy + dz * dz;
			if (distSq > kFarLodDistSq && ((s_lodFrame + (DWORD)(uintptr_t)pkThingInst) & 3) != 0)
				continue;

			pkThingInst->UpdateLODLevel();
		}
	}

	{
		CGraphicThingInstance* pkThingInst;

		TThingInstanceVector::iterator i=m_AniThingCloneInstanceVector.begin();
		while (i!=m_AniThingCloneInstanceVector.end())
		{
			pkThingInst=*i++;
#if defined(ATH64_ANITHING_SINGLE_DEFORM) && ATH64_ANITHING_SINGLE_DEFORM
			// The pre-UpdateTime Deform sampled the SAME clock the last render-pass
			// Deform already sampled (identical pose). Keep it only for a prop that
			// was never deformed, so its shadow/first draw is not skipped.
			if (!pkThingInst->IsDeformUpdated())
#endif
			{
			pkThingInst->Deform();
#ifdef ENABLE_MESH_DEFORM_CS
			// CharacterManager may leave defer-CS on; map AniThings are not in that flush.
			pkThingInst->FlushDeferredMeshDeformCS();
#endif
			}
			pkThingInst->Update();
		}
#if defined(ATH64_ANITHING_SINGLE_DEFORM) && ATH64_ANITHING_SINGLE_DEFORM
		++m_uAniUpdateSerial; // clock advanced -> next render pass must re-deform
#endif
	}
}

void CArea::__DeformAniThingsOncePerUpdate()
{
#if defined(ATH64_ANITHING_SINGLE_DEFORM) && ATH64_ANITHING_SINGLE_DEFORM
	if (m_uAniDeformedSerial == m_uAniUpdateSerial)
		return; // already deformed for this clock (e.g. a second OnRender pass)
	m_uAniDeformedSerial = m_uAniUpdateSerial;
#endif
	CGraphicThingInstance* pkThingInst;
	TThingInstanceVector::iterator i = m_AniThingCloneInstanceVector.begin();
	while (i != m_AniThingCloneInstanceVector.end())
	{
		pkThingInst = *i++;
		pkThingInst->Deform();
#ifdef ENABLE_MESH_DEFORM_CS
		pkThingInst->FlushDeferredMeshDeformCS();
#endif
	}
}

// public
void CArea::__UpdateEffectList()
{
	int peNum;
	float pfStart, pfEnd, pfFarClip;
	static auto& background = CPythonBackground::Instance();
	static auto& effect_manager = CEffectManager::Instance();
	
	background.GetDistanceSetInfo(&peNum, &pfStart, &pfEnd, &pfFarClip);
	auto* const player = CPythonCharacterManager::instance().GetMainInstancePtr();
	if (!player)
		return;

	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
	bool bCloseCameraView = (pCamera && pCamera->GetDistance() < 200.0f);
	bool bSkipEffectUpdates = CPythonApplication::Instance().IsRenderBufferingSkipped();
	float fFarClipOverride = pfFarClip;
#ifndef MAP_FX_FAR_SCALE
#define MAP_FX_FAR_SCALE 0.95f
#endif
#ifndef MAP_FX_FAR_SCALE_CLOSE_CAM
#define MAP_FX_FAR_SCALE_CLOSE_CAM 0.55f
#endif
	if (bCloseCameraView)
		fFarClipOverride *= MAP_FX_FAR_SCALE_CLOSE_CAM;
	else
		fFarClipOverride *= MAP_FX_FAR_SCALE;
	if (bSkipEffectUpdates)
		fFarClipOverride *= 0.85f;

	const float fMaxWorldDist = fFarClipOverride * fFarClipOverride;
	const TPixelPosition playerPixelPosition = player->GetGraphicThingInstanceRef().GetPosition();

	for (auto i = m_EffectInstanceMap.begin(); i != m_EffectInstanceMap.end();)
	{
		auto* effect = i->second;
		const auto& gMatrix = effect->GetGlobalMatrix();
		const TPixelPosition effectPixelPosition(gMatrix._41, gMatrix._42, gMatrix._43);
		const float fPixelDist = GetPixelPositionDistance(playerPixelPosition, effectPixelPosition);
		const float fWorldDist = (playerPixelPosition.x - effectPixelPosition.x) * (playerPixelPosition.x - effectPixelPosition.x)
			+ (playerPixelPosition.y - effectPixelPosition.y) * (playerPixelPosition.y - effectPixelPosition.y)
			+ (playerPixelPosition.z - effectPixelPosition.z) * (playerPixelPosition.z - effectPixelPosition.z);

		if (pfStart < fPixelDist || fWorldDist > fMaxWorldDist)
		{
			effect->Hide();
			++i;
			continue;
		}

#ifdef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
		if (pCamera)
		{
			const Vector3 pos(effectPixelPosition.x, effectPixelPosition.y, effectPixelPosition.z);
			if (CameraColorCull_PointNotVisible(pos, 100.0f))
			{
				effect->Hide();
				++i;
				continue;
			}
		}
#endif
	
		effect->Show();
		if (!bSkipEffectUpdates)
		{
			effect->Update();
		}
		else
		{
			const float fNearUpdateDist = (fFarClipOverride * 0.4f);
			const float fNearUpdateDistSqr = fNearUpdateDist * fNearUpdateDist;
			if (fWorldDist <= fNearUpdateDistSqr || (m_iUpdateCount % 3) == 0)
				effect->Update();
		}
	
		if (!effect->isAlive())
		{
			i = m_EffectInstanceMap.erase(i);
			effect_manager.DestroyUnsafeEffectInstance(effect);
		}
		else
			++i;
	}
}

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
void CArea::Update(Vector3& v3Player)
{
	// Instances are built in __Load_BuildObjectInstances, same as the official
	// client. Do not stream them in after the player is already on the map.
	__UpdateAniThingList();
	__UpdateEffectList(v3Player);
}
#else
void CArea::Update()
{
	__UpdateAniThingList();
}
#endif

void CArea::UpdateAroundAmbience(float fX, float fY, float fZ)
{
	// Ambience
	TAmbienceInstanceVector::iterator i;
	for (i = m_AmbienceCloneInstanceVector.begin(); i != m_AmbienceCloneInstanceVector.end(); ++i)
	{
		TAmbienceInstance * pInstance = *i;
		pInstance->__Update(fX, fY, fZ);
	}
}

struct CArea_LessEffectInstancePtrRenderOrder
{
	bool operator() (CEffectInstance* pkLeft, CEffectInstance* pkRight)
	{
		return pkLeft->LessRenderOrder(pkRight);
	}
};

struct CArea_FEffectInstanceRender
{
	inline void operator () (CEffectInstance * pkEftInst)
	{
		pkEftInst->Render();
	}
};

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
void CArea::AppendShownEffects(std::vector<CEffectInstance*>& rkOut) const
{
	if (m_kVct_pkEftInstSort.empty())
		return;
	rkOut.insert(rkOut.end(), m_kVct_pkEftInstSort.begin(), m_kVct_pkEftInstSort.end());
}

void CArea::RenderEffect()
{

	// Prefer CMapOutdoor::RenderEffect (global budget + batch). Fallback if called alone.
	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);
	std::sort(m_kVct_pkEftInstSort.begin(), m_kVct_pkEftInstSort.end(), CArea_LessEffectInstancePtrRenderOrder());
	std::for_each(m_kVct_pkEftInstSort.begin(), m_kVct_pkEftInstSort.end(), CArea_FEffectInstanceRender());
	CMapEffectPerfTracker::Instance().AddAreaCounts(0, 0, 0, (DWORD)m_kVct_pkEftInstSort.size());

}
#else
void CArea::RenderEffect()
{

	__UpdateEffectList();

	// Effect
	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);

	bool m_isDisableSortRendering=false;

	if (m_isDisableSortRendering)
	{
		TEffectInstanceIterator i;
		for (i = m_EffectInstanceMap.begin(); i != m_EffectInstanceMap.end();)
		{
			CEffectInstance * pEffectInstance = i->second;
			pEffectInstance->Render();
			++i;
		}
	}
    else
    {
        static std::vector<CEffectInstance*> s_kVct_pkEftInstSort;
        s_kVct_pkEftInstSort.clear();
        s_kVct_pkEftInstSort.reserve(m_EffectInstanceMap.size());

        for (const auto& [k, effect] : m_EffectInstanceMap)
        {
            s_kVct_pkEftInstSort.emplace_back(effect);
        }

		// Serial for typical sizes ? execution::par thread-pool spin was hitching on bridges.
		if (s_kVct_pkEftInstSort.size() >= 64)
			std::sort(std::execution::par, s_kVct_pkEftInstSort.begin(), s_kVct_pkEftInstSort.end(), CArea_LessEffectInstancePtrRenderOrder());
		else
			std::sort(s_kVct_pkEftInstSort.begin(), s_kVct_pkEftInstSort.end(), CArea_LessEffectInstancePtrRenderOrder());
        std::for_each(s_kVct_pkEftInstSort.begin(), s_kVct_pkEftInstSort.end(), CArea_FEffectInstanceRender());
    }

}
#endif

DWORD CArea::DEBUG_GetRenderedCRCNum()
{ return m_kRenderedThingInstanceCRCWithNumberVector.size(); }

CArea::TCRCWithNumberVector & CArea::DEBUG_GetRenderedCRCWithNumVector()
{ return m_kRenderedThingInstanceCRCWithNumberVector; }

DWORD CArea::DEBUG_GetRenderedGrapphicThingInstanceNum()
{ return m_kRenderedGrapphicThingInstanceVector.size(); }

void CArea::CollectRenderingObject(std::vector<CGraphicThingInstance*>& rkVct_pkOpaqueThingInst)
{
	TThingInstanceVector::iterator i;
	for (i=m_ThingCloneInstaceVector.begin(); i!=m_ThingCloneInstaceVector.end(); ++i)
	{
		CGraphicThingInstance* pkThingInst=*i;
		if (pkThingInst->isShow())
		{
			if (!pkThingInst->HaveBlendThing())
				rkVct_pkOpaqueThingInst.push_back(*i);
		}
	}
}

void CArea::CollectBlendRenderingObject(std::vector<CGraphicThingInstance*>& rkVct_pkBlendThingInst)
{
	TThingInstanceVector::iterator i;
	for (i=m_ThingCloneInstaceVector.begin(); i!=m_ThingCloneInstaceVector.end(); ++i)
	{
		CGraphicThingInstance* pkThingInst=*i;
		if (pkThingInst->isShow())
		{
			if (pkThingInst->HaveBlendThing())
				rkVct_pkBlendThingInst.push_back(*i);
		}
	}
}

void CArea::Render()
{
	__DeformAniThingsOncePerUpdate();

	CGraphicThingInstance* pkThingInst;

	TThingInstanceVector::iterator i=m_ThingCloneInstaceVector.begin();

	m_kRenderedThingInstanceCRCWithNumberVector.clear();
	m_kRenderedGrapphicThingInstanceVector.clear();
	TGraphicThingInstanceCRCMap::iterator aGraphicThingInstanceCRCMapIterator;

	while (i!=m_ThingCloneInstaceVector.end())
	{
		pkThingInst=*i++;
		if (pkThingInst->Render())
		{
			aGraphicThingInstanceCRCMapIterator = m_GraphicThingInstanceCRCMap.find(pkThingInst);
			DWORD dwCRC = (*aGraphicThingInstanceCRCMapIterator).second;

			m_kRenderedGrapphicThingInstanceVector.push_back(pkThingInst);

			TCRCWithNumberVector::iterator aCRCWithNumberVectorIterator = std::find_if(m_kRenderedThingInstanceCRCWithNumberVector.begin(), m_kRenderedThingInstanceCRCWithNumberVector.end(), FFindIfCRC(dwCRC));

			if ( m_kRenderedThingInstanceCRCWithNumberVector.end() == aCRCWithNumberVectorIterator)
			{
				TCRCWithNumber aCRCWithNumber;
				aCRCWithNumber.dwCRC = dwCRC;
				aCRCWithNumber.dwNumber = 1;
				m_kRenderedThingInstanceCRCWithNumberVector.push_back(aCRCWithNumber);
			}
			else
			{
				TCRCWithNumber & rCRCWithNumber = *aCRCWithNumberVectorIterator;
				rCRCWithNumber.dwNumber += 1;
			}
		}
	}
 	std::sort(m_kRenderedThingInstanceCRCWithNumberVector.begin(), m_kRenderedThingInstanceCRCWithNumberVector.end(), CRCNumComp());

}


void CArea::RenderCollision()
{

	DWORD i;

	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);

	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, FALSE);
	STATEMANAGER.SavePipelineState(PSTATE_CULLMODE, CULL_NONE);
	STATEMANAGER.SetLightingEnabled(false);
	STATEMANAGER.SetParticleColor(0xff000000);
	for(i=0;i<GetObjectInstanceCount();i++)
	{
		const TObjectInstance * po;
		if (GetObjectInstancePointer(i,&po))
		{
			if (po->pTree && po->pTree->isShow())
			{
				DWORD j;
				for(j=0;j<po->pTree->GetCollisionInstanceCount();j++)
				{
					po->pTree->GetCollisionInstanceData(j)->Render();
				}
			}
			if (po->pThingInstance && po->pThingInstance->isShow())
			{
				DWORD j;
				for(j=0;j<po->pThingInstance->GetCollisionInstanceCount();j++)
				{
					po->pThingInstance->GetCollisionInstanceData(j)->Render();
				}
			}
			if (po->pDungeonBlock && po->pDungeonBlock->isShow())
			{
				DWORD j;
				for(j=0;j<po->pDungeonBlock->GetCollisionInstanceCount();j++)
				{
					po->pDungeonBlock->GetCollisionInstanceData(j)->Render();
				}
			}
		}
	}

	STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);
	STATEMANAGER.RestorePipelineState(PSTATE_CULLMODE);
	STATEMANAGER.SetLightingEnabled(true);

}

void CArea::RenderAmbience()
{
    for (const auto &clone : m_AmbienceCloneInstanceVector)
    {
        clone->Render();
    }

}

void CArea::RenderDungeon()
{

#ifdef WORLD_EDITOR
	bool bRenderTransparent = false;

	DWORD oldAlphaBlendState = 0;
	DWORD oldZWriteenableState = 0;

	if (GetAsyncKeyState(VK_LSHIFT) & 0x8001)
	{
		bRenderTransparent = true;

		oldAlphaBlendState = STATEMANAGER.GetPipelineState(PSTATE_BLENDENABLE);
		oldZWriteenableState = STATEMANAGER.GetPipelineState(PSTATE_DEPTHWRITEMASK);

		STATEMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		STATEMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);

		STATEMANAGER.SetParticleColor(D3DCOLOR_ARGB( 128, 255, 0, 0));
	}
#endif

    for (const auto &clone : m_DungeonBlockCloneInstanceVector)
    {
        if (!clone->TryDeferBatch())
            clone->Render();
    }

#ifdef WORLD_EDITOR
	if (bRenderTransparent)
	{
		STATEMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, oldZWriteenableState);
		STATEMANAGER.SetPipelineState(PSTATE_BLENDENABLE, oldAlphaBlendState);
	}
#endif

}

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
void CArea::Refresh(TObjectInstance* pObjectInstance, bool bRemove)
{
	if (!pObjectInstance)
		return;

	if (prt::PROPERTY_TYPE_TREE == pObjectInstance->dwType)
	{
		if (pObjectInstance->pTree)
		{
			if (bRemove)
			{
				auto it = std::find(m_TreeCloneInstaceVector.begin(), m_TreeCloneInstaceVector.end(), pObjectInstance->pTree);
				if (it != m_TreeCloneInstaceVector.end())
					m_TreeCloneInstaceVector.erase(it);
			}
			else
			{
				m_TreeCloneInstaceVector.emplace_back(pObjectInstance->pTree);

				pObjectInstance->pTree->UpdateBoundingSphere();
				pObjectInstance->pTree->UpdateCollisionData();
			}
		}
	}
	else if (prt::PROPERTY_TYPE_BUILDING == pObjectInstance->dwType)
	{
		if (bRemove)
		{
			auto it = std::find(m_ThingCloneInstaceVector.begin(), m_ThingCloneInstaceVector.end(), pObjectInstance->pThingInstance);
			if (it != m_ThingCloneInstaceVector.end())
				m_ThingCloneInstaceVector.erase(it);

			if (pObjectInstance->pThingInstance->IsMotionThing())
			{
				auto it = std::find(m_AniThingCloneInstanceVector.begin(), m_AniThingCloneInstanceVector.end(), pObjectInstance->pThingInstance);
				if (it != m_AniThingCloneInstanceVector.end())
					m_AniThingCloneInstanceVector.erase(it);
			}

			{
				auto it = std::find(m_ShadowThingCloneInstaceVector.begin(), m_ShadowThingCloneInstaceVector.end(), pObjectInstance->pThingInstance);
				if (it != m_ShadowThingCloneInstaceVector.end())
					m_ShadowThingCloneInstaceVector.erase(it);
			}
		}
		else
		{
			pObjectInstance->pThingInstance->Update();
			pObjectInstance->pThingInstance->Transform();
			pObjectInstance->pThingInstance->Show();
			pObjectInstance->pThingInstance->DeformAll();
			m_ThingCloneInstaceVector.emplace_back(pObjectInstance->pThingInstance);

			pObjectInstance->pThingInstance->BuildBoundingSphere();
			pObjectInstance->pThingInstance->UpdateBoundingSphere();

			if (pObjectInstance->pThingInstance->IsMotionThing())
			{
				m_AniThingCloneInstanceVector.emplace_back(pObjectInstance->pThingInstance);
				m_uAniDeformedSerial = 0xFFFFFFFF;
				pObjectInstance->pThingInstance->SetMotion(0);
			}

			// Always cast outdoor buildings — map ShadowFlag omits most village houses
			// (bridges were flagged; houses weren't ? no ground shadow).
			m_ShadowThingCloneInstaceVector.emplace_back(pObjectInstance->pThingInstance);

			if (pObjectInstance->pAttributeInstance)
			{
				pObjectInstance->pThingInstance->UpdateCollisionData(&pObjectInstance->pAttributeInstance->GetObjectPointer()->GetCollisionDataVector());
				pObjectInstance->pAttributeInstance->RefreshObject(pObjectInstance->pThingInstance->GetTransform());
				pObjectInstance->pThingInstance->UpdateHeightInstance(pObjectInstance->pAttributeInstance);
			}
		}
	}
	else if (prt::PROPERTY_TYPE_EFFECT == pObjectInstance->dwType)
	{
	}
	else if (prt::PROPERTY_TYPE_AMBIENCE == pObjectInstance->dwType)
	{
		if (bRemove)
		{
			auto it = std::find(m_AmbienceCloneInstanceVector.begin(), m_AmbienceCloneInstanceVector.end(), pObjectInstance->pAmbienceInstance);
			if (it != m_AmbienceCloneInstanceVector.end())
				m_AmbienceCloneInstanceVector.erase(it);
		}
		else
		{
			m_AmbienceCloneInstanceVector.emplace_back(pObjectInstance->pAmbienceInstance);
		}
	}
	else if (prt::PROPERTY_TYPE_DUNGEON_BLOCK == pObjectInstance->dwType)
	{
		if (bRemove)
		{
			auto it = std::find(m_DungeonBlockCloneInstanceVector.begin(), m_DungeonBlockCloneInstanceVector.end(), pObjectInstance->pDungeonBlock);
			if (it != m_DungeonBlockCloneInstanceVector.end())
				m_DungeonBlockCloneInstanceVector.erase(it);
		}
		else
		{
			pObjectInstance->pDungeonBlock->Update();
			pObjectInstance->pDungeonBlock->Deform();
			pObjectInstance->pDungeonBlock->UpdateBoundingSphere();
			m_DungeonBlockCloneInstanceVector.emplace_back(pObjectInstance->pDungeonBlock);

			if (pObjectInstance->pAttributeInstance)
			{
				pObjectInstance->pDungeonBlock->UpdateCollisionData(&pObjectInstance->pAttributeInstance->GetObjectPointer()->GetCollisionDataVector());
				pObjectInstance->pAttributeInstance->RefreshObject(pObjectInstance->pDungeonBlock->GetTransform());
				pObjectInstance->pDungeonBlock->UpdateHeightInstance(pObjectInstance->pAttributeInstance);
			}
		}
	}
}
#else
void CArea::Refresh()
{
	m_TreeCloneInstaceVector.clear();
	m_ThingCloneInstaceVector.clear();
	m_DungeonBlockCloneInstanceVector.clear();
	m_AniThingCloneInstanceVector.clear();
	m_uAniDeformedSerial = 0xFFFFFFFF;
	m_ShadowThingCloneInstaceVector.clear();
	m_AmbienceCloneInstanceVector.clear();

	TObjectInstanceVector::iterator it;

	for(it = m_ObjectInstanceVector.begin();it!=m_ObjectInstanceVector.end();++it)
	{
		TObjectInstance * pObjectInstance = *it;

		if (prt::PROPERTY_TYPE_TREE == pObjectInstance->dwType)
		{
			if (pObjectInstance->pTree)
			{
				m_TreeCloneInstaceVector.push_back(pObjectInstance->pTree);

				pObjectInstance->pTree->UpdateBoundingSphere();
				pObjectInstance->pTree->UpdateCollisionData();
			}
		}
		else if (prt::PROPERTY_TYPE_BUILDING == pObjectInstance->dwType)
		{
			pObjectInstance->pThingInstance->Update();
			pObjectInstance->pThingInstance->Transform();
			pObjectInstance->pThingInstance->Show();
			pObjectInstance->pThingInstance->DeformAll();
			m_ThingCloneInstaceVector.push_back(pObjectInstance->pThingInstance);

			pObjectInstance->pThingInstance->BuildBoundingSphere();
			pObjectInstance->pThingInstance->UpdateBoundingSphere();

			if (pObjectInstance->pThingInstance->IsMotionThing())
			{
				m_AniThingCloneInstanceVector.push_back(pObjectInstance->pThingInstance);
				m_uAniDeformedSerial = 0xFFFFFFFF;
				pObjectInstance->pThingInstance->SetMotion(0);
			}

			// Always cast outdoor buildings (ShadowFlag omits most village houses).
			m_ShadowThingCloneInstaceVector.push_back(pObjectInstance->pThingInstance);

			if (pObjectInstance->pAttributeInstance)
			{
				pObjectInstance->pThingInstance->UpdateCollisionData(&pObjectInstance->pAttributeInstance->GetObjectPointer()->GetCollisionDataVector());
  				pObjectInstance->pAttributeInstance->RefreshObject(pObjectInstance->pThingInstance->GetTransform());
				pObjectInstance->pThingInstance->UpdateHeightInstance(pObjectInstance->pAttributeInstance);
			}
		}
		else if (prt::PROPERTY_TYPE_EFFECT == pObjectInstance->dwType)
		{
		}
		else if (prt::PROPERTY_TYPE_AMBIENCE == pObjectInstance->dwType)
		{
			m_AmbienceCloneInstanceVector.push_back(pObjectInstance->pAmbienceInstance);
		}
		else if (prt::PROPERTY_TYPE_DUNGEON_BLOCK == pObjectInstance->dwType)
		{
			pObjectInstance->pDungeonBlock->Update();
			pObjectInstance->pDungeonBlock->Deform();
			pObjectInstance->pDungeonBlock->UpdateBoundingSphere();
			m_DungeonBlockCloneInstanceVector.push_back(pObjectInstance->pDungeonBlock);

			if (pObjectInstance->pAttributeInstance)
			{
				pObjectInstance->pDungeonBlock->UpdateCollisionData(&pObjectInstance->pAttributeInstance->GetObjectPointer()->GetCollisionDataVector());
  				pObjectInstance->pAttributeInstance->RefreshObject(pObjectInstance->pDungeonBlock->GetTransform());
				pObjectInstance->pDungeonBlock->UpdateHeightInstance(pObjectInstance->pAttributeInstance);
			}
		}
	}
}
#endif

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
void CArea::__Load_BuildObjectInstances()
{
	// Official CArea::Load builds every prop before the area is shown.
	// Leaving null slots here made the terrain appear first and the objects
	// drip in later (14 per frame) after a teleport.
	m_ObjectInstanceVector.clear();
	m_ObjectInstanceVector.resize(GetObjectDataCount(), nullptr);

	m_GraphicThingInstanceCRCMap.clear();

	std::sort(m_ObjectDataVector.begin(), m_ObjectDataVector.end(), ObjectDataComp());

	const DWORD nCount = (DWORD)m_ObjectInstanceVector.size();
	for (DWORD i = 0; i < nCount; ++i)
	{
		const TObjectData* c_pObjectData;
		if (!GetObjectDataPointer(i, &c_pObjectData))
			continue;

		TObjectInstance* pInst = ms_ObjectInstancePool.Alloc();
		pInst->Clear();
		m_ObjectInstanceVector[i] = pInst;

		__SetObjectInstance(pInst, c_pObjectData);

		if (pInst->dwType == prt::PROPERTY_TYPE_BUILDING)
			m_GraphicThingInstanceCRCMap.emplace(
				TGraphicThingInstanceCRCMap::value_type(pInst->pThingInstance, c_pObjectData->dwCRC));

		Refresh(pInst, false);
	}
}
#else
void CArea::__Load_BuildObjectInstances()
{
	m_ObjectInstanceVector.clear();
	m_ObjectInstanceVector.resize(GetObjectDataCount());

	m_GraphicThingInstanceCRCMap.clear();

 	std::sort(m_ObjectDataVector.begin(), m_ObjectDataVector.end(), ObjectDataComp());

	DWORD i=0;
	TObjectInstanceVector::iterator it;
	for (it = m_ObjectInstanceVector.begin(); it!=m_ObjectInstanceVector.end();++it,++i)
	{
		*it = ms_ObjectInstancePool.Alloc();
		(*it)->Clear();

		const TObjectData * c_pObjectData;

		if (!GetObjectDataPointer(i, &c_pObjectData))
			continue;

		__SetObjectInstance(*it, c_pObjectData);

		// ÃÖÀûÈ­¿ë
		if ((*it)->dwType == prt::PROPERTY_TYPE_BUILDING)
			m_GraphicThingInstanceCRCMap.insert(TGraphicThingInstanceCRCMap::value_type( (*it)->pThingInstance, c_pObjectData->dwCRC ) );
	}

	//////////
	Refresh();
	//////////
}
#endif

void CArea::__SetObjectInstance(TObjectInstance * pObjectInstance, const TObjectData * c_pData)
{
	CProperty * pProperty;
	if (!CPropertyManager::Instance().Get(c_pData->dwCRC, &pProperty))
		return;

	const char * c_szPropertyType;

	if (!pProperty->GetString("PropertyType", &c_szPropertyType))
		return;

	switch (prt::GetPropertyType(c_szPropertyType))
	{
		case prt::PROPERTY_TYPE_TREE:
			__SetObjectInstance_SetTree(pObjectInstance, c_pData, pProperty);
			break;

		case prt::PROPERTY_TYPE_BUILDING:
			__SetObjectInstance_SetBuilding(pObjectInstance, c_pData, pProperty);
			break;

		case prt::PROPERTY_TYPE_EFFECT:
			__SetObjectInstance_SetEffect(pObjectInstance, c_pData, pProperty);
			break;

		case prt::PROPERTY_TYPE_AMBIENCE:
			__SetObjectInstance_SetAmbience(pObjectInstance, c_pData, pProperty);
			break;

		case prt::PROPERTY_TYPE_DUNGEON_BLOCK:
			__SetObjectInstance_SetDungeonBlock(pObjectInstance, c_pData, pProperty);
			break;
	}
}

void CArea::__SetObjectInstance_SetEffect(TObjectInstance * pObjectInstance, const TObjectData * c_pData, CProperty * pProperty)
{
	prt::TPropertyEffect Data;
	if (!prt::PropertyEffectStringToData(pProperty, &Data))
		return;

	pObjectInstance->dwType = prt::PROPERTY_TYPE_EFFECT;
	pObjectInstance->dwEffectID = GetCaseCRC32(Data.strFileName.c_str(),Data.strFileName.size());
	CEffectManager & rem = CEffectManager::Instance();
	CEffectData * pData;
	if (!rem.GetEffectData(pObjectInstance->dwEffectID,&pData))
	{
		if (!rem.RegisterEffect(Data.strFileName.c_str()))
		{
			pObjectInstance->dwEffectID = 0xffffffff;
			TraceError("CArea::SetEffect effect register error %s\n",Data.strFileName.c_str());
			return;
		}
	}

	CEffectInstance * pEffectInstance;
	rem.CreateUnsafeEffectInstance(pObjectInstance->dwEffectID, &pEffectInstance);

	Matrix mat;
	MatrixRotationYawPitchRoll(&mat,
		ToRadian(c_pData->m_fYaw),
		ToRadian(c_pData->m_fPitch),
		ToRadian(c_pData->m_fRoll)
	);

	mat._41 = c_pData->Position.x;
	mat._42 = c_pData->Position.y;
	mat._43 = c_pData->Position.z + c_pData->m_fHeightBias;

	pEffectInstance->SetGlobalMatrix(mat);
	pEffectInstance->SetMapPropEffect(true);
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	pObjectInstance->dwEffectInstanceIndex = (DWORD_PTR)pEffectInstance;
#else
	pObjectInstance->dwEffectInstanceIndex = m_EffectInstanceMap.size();
#endif
	m_EffectInstanceMap.insert(TEffectInstanceMap::value_type(pObjectInstance->dwEffectInstanceIndex, pEffectInstance));
}

void CArea::__SetObjectInstance_SetTree(TObjectInstance * pObjectInstance, const TObjectData * c_pData, CProperty * pProperty)
{
	const char * c_szTreeName;
	if (!pProperty->GetString("TreeFile", &c_szTreeName))
		return;

	pObjectInstance->SetTree(
		c_pData->Position.x,
		c_pData->Position.y,
		c_pData->Position.z + c_pData->m_fHeightBias,
		c_pData->dwCRC,
		c_szTreeName
	);
}

void CArea::TObjectInstance::SetTree(float x, float y, float z, DWORD dwTreeCRC, const char* c_szTreeName)
{
	CAthTreeForestDX11& rkForest=CAthTreeForestDX11::Instance();
	pTree=rkForest.CreateInstance(x, y, z, dwTreeCRC, c_szTreeName);
	dwType = prt::PROPERTY_TYPE_TREE;

#ifdef AET2_CUSTOM_VEGETATION
	vegHandle = pTree ? pTree->GetVegetationHandle() : CVegetationManager::INVALID_HANDLE;
#endif
}

void CArea::__SetObjectInstance_SetBuilding(TObjectInstance * pObjectInstance, const TObjectData * c_pData, CProperty * pProperty)
{
	prt::TPropertyBuilding Data;
	if (!prt::PropertyBuildingStringToData(pProperty, &Data))
		return;

	CResourceManager& rkResMgr=CResourceManager::Instance();

	CGraphicThing * pThing = (CGraphicThing *)rkResMgr.GetResourcePointer(Data.strFileName.c_str());
	pThing->AddReference();

	if (pThing->IsEmpty())
	{
#ifdef _DEBUG
		TraceError("CArea::SetBuilding: There is no data: %s", Data.strFileName.c_str());
#endif
		return;
	}

	int iModelCount = pThing->GetModelCount();
	int iMotionCount = pThing->GetMotionCount();

	pObjectInstance->dwType = prt::PROPERTY_TYPE_BUILDING;
	pObjectInstance->pThingInstance = CGraphicThingInstance::New();
	pObjectInstance->pThingInstance->Initialize();
	pObjectInstance->pThingInstance->ReserveModelThing(iModelCount);
	pObjectInstance->pThingInstance->ReserveModelInstance(iModelCount);
	pObjectInstance->pThingInstance->RegisterModelThing(0, pThing);
	for (int j = 0; j < PORTAL_ID_MAX_NUM; ++j)
		if (0 != c_pData->abyPortalID[j])
			pObjectInstance->pThingInstance->SetPortal(j, c_pData->abyPortalID[j]);

#ifdef USE_MODELS_LOD
    {
        std::string stSrcModelFileName=Data.strFileName;
        std::string stLODModelFileName;
    
        char szLODModelFileNameEnd[256];
        for (UINT uLODIndex = 1; uLODIndex <= 3; ++uLODIndex)
        {
            sprintf(szLODModelFileNameEnd, "_lod_%.2d.gr2", uLODIndex);
            stLODModelFileName = CFileNameHelper::NoExtension(stSrcModelFileName) + szLODModelFileNameEnd;
            if (!rkResMgr.IsFileExist(stLODModelFileName.c_str(), __FUNCTION__))
            {
                break;
            }

            CGraphicThing* pLODModelThing = (CGraphicThing *)rkResMgr.GetResourcePointer(stLODModelFileName.c_str());
            if (!pLODModelThing)
            {
                break;
            }

            pObjectInstance->pThingInstance->RegisterLODThing(0, pLODModelThing);
        }
    }
#endif

	for (int i = 0; i < iModelCount; ++i)
		pObjectInstance->pThingInstance->SetModelInstance(i, 0, i);

    if (iMotionCount)
    {
        pObjectInstance->pThingInstance->RegisterMotionThing(pObjectInstance->pThingInstance->GetMotionIndex(), 0, pThing);
    }

	pObjectInstance->pThingInstance->SetPosition(c_pData->Position.x, c_pData->Position.y, c_pData->Position.z + c_pData->m_fHeightBias);
	pObjectInstance->pThingInstance->SetRotation(
		c_pData->m_fYaw,
		c_pData->m_fPitch,
		c_pData->m_fRoll
	);
	pObjectInstance->isShadowFlag = Data.isShadowFlag;
	pObjectInstance->pThingInstance->RegisterBoundingSphere();
	__LoadAttribute(pObjectInstance, Data.strAttributeDataFileName.c_str());
#if defined(__BL_STONE_DOOR__)
	CDoorManager::Instance().Register(Data.strFileName, pObjectInstance->pThingInstance, pObjectInstance->pAttributeInstance, c_pData->Position);
#endif
	pThing->Release();
}

void CArea::__SetObjectInstance_SetAmbience(TObjectInstance * pObjectInstance, const TObjectData * c_pData, CProperty * pProperty)
{
	pObjectInstance->pAmbienceInstance = ms_AmbienceInstancePool.Alloc();
 	if (!prt::PropertyAmbienceStringToData(pProperty, &pObjectInstance->pAmbienceInstance->AmbienceData))
		return;

	pObjectInstance->dwType = prt::PROPERTY_TYPE_AMBIENCE;

	TAmbienceInstance * pAmbienceInstance = pObjectInstance->pAmbienceInstance;
	pAmbienceInstance->fx = c_pData->Position.x;
	pAmbienceInstance->fy = c_pData->Position.y;
	pAmbienceInstance->fz = c_pData->Position.z + c_pData->m_fHeightBias;
	pAmbienceInstance->dwRange = c_pData->dwRange;
	pAmbienceInstance->fMaxVolumeAreaPercentage = c_pData->fMaxVolumeAreaPercentage;

	if (0 == pAmbienceInstance->AmbienceData.strPlayType.compare("ONCE"))
	{
		pAmbienceInstance->Update = &TAmbienceInstance::UpdateOnceSound;
	}
	else if (0 == pAmbienceInstance->AmbienceData.strPlayType.compare("STEP"))
	{
		pAmbienceInstance->Update = &TAmbienceInstance::UpdateStepSound;
	}
	else if (0 == pAmbienceInstance->AmbienceData.strPlayType.compare("LOOP"))
	{
		pAmbienceInstance->Update = &TAmbienceInstance::UpdateLoopSound;
	}
}

void CArea::__SetObjectInstance_SetDungeonBlock(TObjectInstance * pObjectInstance, const TObjectData * c_pData, CProperty * pProperty)
{
	prt::TPropertyDungeonBlock Data;
	if (!prt::PropertyDungeonBlockStringToData(pProperty, &Data))
		return;

	pObjectInstance->dwType = prt::PROPERTY_TYPE_DUNGEON_BLOCK;
	pObjectInstance->pDungeonBlock = ms_DungeonBlockInstancePool.Alloc();
	pObjectInstance->pDungeonBlock->Load(Data.strFileName.c_str());
	pObjectInstance->pDungeonBlock->SetPosition(c_pData->Position.x, c_pData->Position.y, c_pData->Position.z + c_pData->m_fHeightBias);
	pObjectInstance->pDungeonBlock->SetRotation(
		c_pData->m_fYaw,
		c_pData->m_fPitch,
		c_pData->m_fRoll
	);
	pObjectInstance->pDungeonBlock->Update();
	pObjectInstance->pDungeonBlock->BuildBoundingSphere();
	pObjectInstance->pDungeonBlock->RegisterBoundingSphere();
	for (int j = 0; j < PORTAL_ID_MAX_NUM; ++j)
		if (0 != c_pData->abyPortalID[j])
			pObjectInstance->pDungeonBlock->SetPortal(j, c_pData->abyPortalID[j]);
	__LoadAttribute(pObjectInstance, Data.strAttributeDataFileName.c_str());
}


void CArea::__LoadAttribute(TObjectInstance * pObjectInstance, const char * c_szAttributeFileName)
{
	// OBB¸¦ »ç¿ëÇÑ Ãæµ¹ Á¤º¸ ÀÚµ¿ »ý¼º.
	const bool bFileExist = CResourceManager::Instance().IsFileExist(c_szAttributeFileName, __FUNCTION__);

	CAttributeData * pAttributeData = (CAttributeData *) CResourceManager::Instance().GetResourcePointer(c_szAttributeFileName);

	CAttributeInstance * pAttrInstance = ms_AttributeInstancePool.Alloc();
	pAttrInstance->Clear();
	pAttrInstance->SetObjectPointer(pAttributeData);

	if (false == bFileExist)
	{
		std::string attrFileName(c_szAttributeFileName);
		boost::algorithm::to_lower(attrFileName);
		const bool bIsDungeonObject = (std::string::npos != attrFileName.find("/dungeon/")) || (std::string::npos != attrFileName.find("\\dungeon\\"));

		// NOTE: dungeon ¿ÀºêÁ§Æ®´Â Dummy CollisionÀ» ÀÚµ¿À¸·Î »ý¼ºÇÏÁö ¾Êµµ·Ï ÇÔ (´øÀüÀÇ °æ¿ì ´õ¹Ì ÄÃ¸®Àü¶§¹®¿¡ ¹®Á¦°¡ µÈ °æ¿ì°¡ ¼öÂ÷·Ê ÀÖ¾úÀ½. ÀÌ·¸°Ô ÇÏ±â·Î ±×·¡ÇÈ ÆÀ°ú ÇùÀÇ ¿Ï·á)
		if (pAttributeData->IsEmpty() && false == bIsDungeonObject)
		{
			if (NULL != pObjectInstance && NULL != pObjectInstance->pThingInstance)
			{
				CGraphicThingInstance* object = pObjectInstance->pThingInstance;

				Vector3 v3Min, v3Max;

				object->GetBoundingAABB(v3Min, v3Max);

				CStaticCollisionData collision;
				collision.dwType = COLLISION_TYPE_OBB;
				QuaternionRotationYawPitchRoll(&collision.quatRotation, object->GetYaw(), object->GetPitch(), object->GetRoll());
				strcpy(collision.szName, "DummyCollisionOBB");
				collision.v3Position = (v3Min + v3Max) * 0.5f;

				Vector3 vDelta = (v3Max - v3Min);
				collision.fDimensions[0] = vDelta.x * 0.5f;
				collision.fDimensions[1] = vDelta.y * 0.5f;
				collision.fDimensions[2] = vDelta.z * 0.5f;

				pAttributeData->AddCollisionData(collision);
			}
		}
	}

	if (!pAttributeData->IsEmpty())
	{
		pObjectInstance->pAttributeInstance = pAttrInstance;
	}
	else
	{
		pAttrInstance->Clear();
		ms_AttributeInstancePool.Free(pAttrInstance);
	}
}


/*
void CArea::__LoadAttribute(TObjectInstance * pObjectInstance, const char * c_szAttributeFileName)
{
	// AABB¸¦ »ç¿ëÇÑ Ãæµ¹ Á¤º¸ ÀÚµ¿ »ý¼º.
	const bool bFileExist = CResourceManager::Instance().IsFileExist(c_szAttributeFileName);

	CAttributeData * pAttributeData = (CAttributeData *) CResourceManager::Instance().GetResourcePointer(c_szAttributeFileName);

	CAttributeInstance * pAttrInstance = ms_AttributeInstancePool.Alloc();
	pAttrInstance->Clear();
	pAttrInstance->SetObjectPointer(pAttributeData);

	if (false == bFileExist)
	{
		if (pAttributeData->IsEmpty())
		{
			if (NULL != pObjectInstance && NULL != pObjectInstance->pThingInstance)
			{
				CGraphicThingInstance* object = pObjectInstance->pThingInstance;

				Vector3 v3Min, v3Max;

				object->GetBoundingAABB(v3Min, v3Max);

				CStaticCollisionData collision;
				collision.dwType = COLLISION_TYPE_AABB;
				collision.quatRotation = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
				strcpy(collision.szName, "DummyCollisionAABB");
				collision.v3Position = (v3Min + v3Max) * 0.5f;

				Vector3 vDelta = (v3Max - v3Min);
				collision.fDimensions[0] = vDelta.x * 0.5f; // v3Min, v3Max¸¦ ±¸ÇÏ±â À§ÇÑ °¡·Î, ¼¼·Î, ³ôÀÌÀÇ Àý¹Ý°ª ÀúÀå
				collision.fDimensions[1] = vDelta.y * 0.5f;
				collision.fDimensions[2] = vDelta.z * 0.5f;


				pAttributeData->AddCollisionData(collision);
			}
		}
	}

	if (!pAttributeData->IsEmpty())
	{
		pObjectInstance->pAttributeInstance = pAttrInstance;
	}
	else
	{
		pAttrInstance->Clear();
		ms_AttributeInstancePool.Free(pAttrInstance);
	}
}
*/
/*
void CArea::__LoadAttribute(TObjectInstance * pObjectInstance, const char * c_szAttributeFileName)
{
	// Sphere¸¦ »ç¿ëÇÑ Ãæµ¹ Á¤º¸ ÀÚµ¿ »ý¼º.
	const bool bFileExist = CResourceManager::Instance().IsFileExist(c_szAttributeFileName);

	CAttributeData * pAttributeData = (CAttributeData *) CResourceManager::Instance().GetResourcePointer(c_szAttributeFileName);

	CAttributeInstance * pAttrInstance = ms_AttributeInstancePool.Alloc();
	pAttrInstance->Clear();
	pAttrInstance->SetObjectPointer(pAttributeData);

	if (false == bFileExist)
	{
		if (pAttributeData->IsEmpty())
		{
			if (NULL != pObjectInstance && NULL != pObjectInstance->pThingInstance)
			{
				CGraphicThingInstance* object = pObjectInstance->pThingInstance;

				Vector3 v3Center;
				float fRadius = 0.0f;

				object->GetBoundingSphere(v3Center, fRadius);

				CStaticCollisionData collision;
				collision.dwType = COLLISION_TYPE_SPHERE;
				collision.quatRotation = Quaternion(0.0f, 0.0f, 0.0f, 1.0f);
				strcpy(collision.szName, "DummyCollisionSphere");
				collision.fDimensions[0] = fRadius * 0.25;
				collision.v3Position = v3Center;

				pAttributeData->AddCollisionData(collision);
			}
		}
	}

	if (!pAttributeData->IsEmpty())
	{
		pObjectInstance->pAttributeInstance = pAttrInstance;
	}
	else
	{
		pAttrInstance->Clear();
		ms_AttributeInstancePool.Free(pAttrInstance);
	}
}

*/

bool CArea::Load(const char * c_szPathName)
{
	Clear();

	std::string strObjectDataFileName = c_szPathName + std::string("AreaData.txt");
	std::string strAmbienceDataFileName = c_szPathName + std::string("AreaAmbienceData.txt");

	__Load_LoadObject(strObjectDataFileName.c_str());
	__Load_LoadAmbience(strAmbienceDataFileName.c_str());
	__Load_BuildObjectInstances();

	return true;
}

bool CArea::__Load_LoadObject(const char * c_szFileName)
{
	CTokenVectorMap stTokenVectorMap;

	if (!LoadMultipleTextData(c_szFileName, stTokenVectorMap))
	{
		TraceError(" CArea::Load File Load %s ERROR", c_szFileName);
		return false;
	}

	if (stTokenVectorMap.end() == stTokenVectorMap.find("areadatafile"))
	{
		TraceError(" CArea::__LoadObject File Format %s ERROR 1", c_szFileName);
		return false;
	}

	if (stTokenVectorMap.end() == stTokenVectorMap.find("objectcount"))
	{
		TraceError(" CArea::__LoadObject File Format %s ERROR 2", c_szFileName);
		return false;
	}

	const std::string & c_rstrCount = stTokenVectorMap["objectcount"][0];

	DWORD dwCount = atoi(c_rstrCount.c_str());

	char szObjectName[32+1];

	for (DWORD i = 0; i < dwCount; ++i)
	{
		_snprintf(szObjectName, sizeof(szObjectName), "object%03d", i);

		if (stTokenVectorMap.end() == stTokenVectorMap.find(szObjectName))
			continue;

		const CTokenVector & rVector = stTokenVectorMap[szObjectName];

		const std::string & c_rstrxPosition = rVector[0].c_str();
		const std::string & c_rstryPosition = rVector[1].c_str();
		const std::string & c_rstrzPosition = rVector[2].c_str();
		const std::string & c_rstrCRC = rVector[3].c_str();

		TObjectData ObjectData;
		ZeroMemory(&ObjectData, sizeof(ObjectData));
		ObjectData.Position.x = atof(c_rstrxPosition.c_str());
		ObjectData.Position.y = atof(c_rstryPosition.c_str());
		ObjectData.Position.z = atof(c_rstrzPosition.c_str());
		ObjectData.dwCRC = atoi	(c_rstrCRC.c_str());

		// 20041217.myevan.·ÎÅ×ÀÌ¼Ç °ø½Ä º¯°æ
		ObjectData.InitializeRotation(); //ObjectData.m_fYaw = ObjectData.m_fPitch = ObjectData.m_fRoll = 0;
		if (rVector.size() > 4)
		{
			std::string::size_type s=rVector[4].find('#');
			if (s!=rVector[4].npos)
			{
				ObjectData.m_fYaw = atoi(rVector[4].substr(0,s-1).c_str());
				int p = s+1;
				s = rVector[4].find('#',p);
				ObjectData.m_fPitch = atoi(rVector[4].substr(p,s-1-p+1).c_str());
				ObjectData.m_fRoll = atoi(rVector[4].substr(s+1).c_str());
			}
			else
			{
				ObjectData.m_fYaw = 0.0f;
				ObjectData.m_fPitch = 0.0f;
				ObjectData.m_fRoll = atoi(rVector[4].c_str());
			}
		}

		ObjectData.m_fHeightBias = 0.0f;
		if (rVector.size() > 5)
		{
			ObjectData.m_fHeightBias = atof(rVector[5].c_str());
		}

		if (rVector.size() > 6)
		{
			for (int portalIdx = 0; portalIdx < min(rVector.size()-6, PORTAL_ID_MAX_NUM); ++portalIdx)
			{
				ObjectData.abyPortalID[portalIdx] = atoi(rVector[6+portalIdx].c_str());
			}
		}

		// If data is not inside property, then delete it.
		CProperty * pProperty;
		if (!CPropertyManager::Instance().Get(ObjectData.dwCRC, &pProperty))
		{
			TraceError(" CArea::LoadObject Property(%u) Load ERROR", ObjectData.dwCRC);
			continue;
		}

		m_ObjectDataVector.push_back(ObjectData);
#if defined(__BL_STONE_DOOR__)
		if (CDoorManager::Instance().IsMiddleDamCRC(ObjectData.dwCRC))
		{
			ObjectData.dwCRC = CDoorManager::Instance().GetStoneDoorCRC();
			m_ObjectDataVector.push_back(ObjectData);
		}
#endif
	}

	return true;
}

bool CArea::__Load_LoadAmbience(const char * c_szFileName)
{
	CTokenVectorMap stTokenVectorMap;

	if (!LoadMultipleTextData(c_szFileName, stTokenVectorMap))
	{
		TraceError(" CArea::Load File Load %s ERROR", c_szFileName);
		return false;
	}

	if (stTokenVectorMap.end() == stTokenVectorMap.find("areaambiencedatafile"))
	{
		TraceError(" CArea::__LoadAmbience File Format %s ERROR 1", c_szFileName);
		return false;
	}

	if (stTokenVectorMap.end() == stTokenVectorMap.find("objectcount"))
	{
		TraceError(" CArea::__LoadAmbience File Format %s ERROR 2", c_szFileName);
		return false;
	}

	const std::string & c_rstrCount = stTokenVectorMap["objectcount"][0];

	DWORD dwCount = atoi(c_rstrCount.c_str());

	char szObjectName[32+1];

	for (DWORD i = 0; i < dwCount; ++i)
	{
		_snprintf(szObjectName, sizeof(szObjectName), "object%03d", i);

		if (stTokenVectorMap.end() == stTokenVectorMap.find(szObjectName))
			continue;

		const CTokenVector & rVector = stTokenVectorMap[szObjectName];

		const std::string & c_rstrxPosition = rVector[0].c_str();
		const std::string & c_rstryPosition = rVector[1].c_str();
		const std::string & c_rstrzPosition = rVector[2].c_str();
		const std::string & c_rstrCRC = rVector[3].c_str();
		const std::string & c_rstrRange = rVector[4].c_str();

		TObjectData ObjectData;
		ZeroMemory(&ObjectData, sizeof(ObjectData));
		ObjectData.Position.x = atof(c_rstrxPosition.c_str());
		ObjectData.Position.y = atof(c_rstryPosition.c_str());
		ObjectData.Position.z = atof(c_rstrzPosition.c_str());
		ObjectData.dwCRC = atoi	(c_rstrCRC.c_str());
		ObjectData.dwRange = atoi(c_rstrRange.c_str());

		// 20041217.myevan.·ÎÅ×ÀÌ¼Ç ÃÊ±âÈ­
		ObjectData.InitializeRotation();
		ObjectData.m_fHeightBias = 0.0f;
		ObjectData.fMaxVolumeAreaPercentage = 0.0f;

		if (rVector.size() >= 6)
		{
			const std::string & c_rstrPercentage = rVector[5].c_str();
			ObjectData.fMaxVolumeAreaPercentage = atof(c_rstrPercentage.c_str());
		}

		// If data is not inside property, then delete it.
		CProperty * pProperty;
		if (!CPropertyManager::Instance().Get(ObjectData.dwCRC, &pProperty))
		{
			TraceError(" CArea::LoadAmbience Property(%d) Load ERROR", ObjectData.dwCRC);
			continue;
		}

		m_ObjectDataVector.push_back(ObjectData);
	}

	return true;
}

//////////////////////////////////////////////////////////////////////////

bool CArea::CheckObjectIndex(DWORD dwIndex) const
{
	if (dwIndex >= m_ObjectDataVector.size())
		return false;

	return true;
}

DWORD CArea::GetObjectDataCount()
{
	return m_ObjectDataVector.size();
}

bool CArea::GetObjectDataPointer(DWORD dwIndex, const TObjectData ** ppObjectData) const
{
	if (!CheckObjectIndex(dwIndex))
	{
		assert(!"Setting Object Index is corrupted!");
		return false;
	}

	*ppObjectData = &m_ObjectDataVector[dwIndex];
	return true;
}

const DWORD CArea::GetObjectInstanceCount() const
{
	return m_ObjectInstanceVector.size();
}

const bool CArea::GetObjectInstancePointer(const DWORD & dwIndex, const TObjectInstance ** ppObjectInstance) const
{
	if (dwIndex >= m_ObjectInstanceVector.size())
		return false;

	*ppObjectInstance = m_ObjectInstanceVector[dwIndex];
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	return (*ppObjectInstance) != nullptr;
#else
	return true;
#endif
}

void CArea::EnablePortal(BOOL bFlag)
{
	if (m_bPortalEnable == bFlag)
		return;

	m_bPortalEnable = bFlag;
}

void CArea::ClearPortal()
{
	m_kSet_ShowingPortalID.clear();
}

void CArea::AddShowingPortalID(int iNum)
{
	m_kSet_ShowingPortalID.insert(iNum);
}

void CArea::RefreshPortal()
{
	std::set<TObjectInstance *> kSet_ShowingObjectInstance;
	kSet_ShowingObjectInstance.clear();
	for (DWORD i = 0; i < m_ObjectDataVector.size(); ++i)
	{
		TObjectData & rData = m_ObjectDataVector[i];
		TObjectInstance * pInstance = m_ObjectInstanceVector[i];
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		if (!pInstance)
			continue;
#endif
		for (int j = 0; j < PORTAL_ID_MAX_NUM; ++j)
		{
			BYTE byPortalID = rData.abyPortalID[j];
			if (0 == byPortalID)
				break;

			if (m_kSet_ShowingPortalID.end() == m_kSet_ShowingPortalID.find(byPortalID))
				continue;

			kSet_ShowingObjectInstance.insert(pInstance);
			break;
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////

	m_TreeCloneInstaceVector.clear();
	m_ThingCloneInstaceVector.clear();
	m_DungeonBlockCloneInstanceVector.clear();

	TObjectInstanceVector::iterator it;
	for(it = m_ObjectInstanceVector.begin(); it != m_ObjectInstanceVector.end(); ++it)
	{
		TObjectInstance * pObjectInstance = *it;
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		if (!pObjectInstance)
			continue;
#endif
		if (m_bPortalEnable)
		{
			if (kSet_ShowingObjectInstance.end() == kSet_ShowingObjectInstance.find(pObjectInstance))
				continue;
		}

		if (prt::PROPERTY_TYPE_TREE == pObjectInstance->dwType)
		{
			if (pObjectInstance->pTree)
				m_TreeCloneInstaceVector.push_back(pObjectInstance->pTree);
		}
		else if (prt::PROPERTY_TYPE_BUILDING == pObjectInstance->dwType)
		{
			assert(pObjectInstance->pThingInstance);
			m_ThingCloneInstaceVector.push_back(pObjectInstance->pThingInstance);
		}
		else if (prt::PROPERTY_TYPE_DUNGEON_BLOCK == pObjectInstance->dwType)
		{
			assert(pObjectInstance->pDungeonBlock);
			m_DungeonBlockCloneInstanceVector.push_back(pObjectInstance->pDungeonBlock);
		}
	}
}

//////////////////////////////////////////////////////////////////////////

void CArea::Clear()
{
	// Real Instances
	TObjectInstanceVector::iterator it;
	for (it = m_ObjectInstanceVector.begin();it!=m_ObjectInstanceVector.end();++it)
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	{
		if ((*it) != nullptr)
			__Clear_DestroyObjectInstance(*it);
	}
#else
		__Clear_DestroyObjectInstance(*it);
#endif

	m_ObjectDataVector.clear();
	m_ObjectInstanceVector.clear();
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	m_dwObjectStreamCursor = 0;
#endif

	// Clones
	m_TreeCloneInstaceVector.clear();
	m_ThingCloneInstaceVector.clear();
	m_DungeonBlockCloneInstanceVector.clear();
	m_AniThingCloneInstanceVector.clear();
	m_uAniDeformedSerial = 0xFFFFFFFF;
	m_ShadowThingCloneInstaceVector.clear();
	m_AmbienceCloneInstanceVector.clear();
	m_GraphicThingInstanceCRCMap.clear();
	m_kRenderedThingInstanceCRCWithNumberVector.clear();
	m_kRenderedGrapphicThingInstanceVector.clear();

	m_bPortalEnable = FALSE;
	ClearPortal();

	CEffectManager& rkEftMgr=CEffectManager::Instance();

	TEffectInstanceIterator i;
	for (i = m_EffectInstanceMap.begin(); i != m_EffectInstanceMap.end(); ++i)
	{
		CEffectInstance * pEffectInstance = i->second;
		rkEftMgr.DestroyUnsafeEffectInstance(pEffectInstance);
	}
	m_EffectInstanceMap.clear();
}

void CArea::__Clear_DestroyObjectInstance(TObjectInstance * pObjectInstance)
{
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	if (pObjectInstance->dwEffectInstanceIndex != 0)
#else
	if (pObjectInstance->dwEffectInstanceIndex!=0xffffffff)
#endif
	{
		TEffectInstanceIterator f= m_EffectInstanceMap.find(pObjectInstance->dwEffectInstanceIndex);
		if (m_EffectInstanceMap.end()!=f)
		{
			CEffectInstance * pEffectInstance = f->second;
			m_EffectInstanceMap.erase(f);

			if (CEffectManager::InstancePtr())
				CEffectManager::Instance().DestroyUnsafeEffectInstance(pEffectInstance);
		}
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		pObjectInstance->dwEffectInstanceIndex = 0;
#else
		pObjectInstance->dwEffectInstanceIndex = 0xffffffff;
#endif
	}

	if (pObjectInstance->pAttributeInstance)
	{
		pObjectInstance->pAttributeInstance->Clear();
		ms_AttributeInstancePool.Free(pObjectInstance->pAttributeInstance);
		pObjectInstance->pAttributeInstance = NULL;
	}

	if (pObjectInstance->pTree)
	{
#ifdef AET2_CUSTOM_VEGETATION
		pObjectInstance->vegHandle = CVegetationManager::INVALID_HANDLE;
#endif
		pObjectInstance->pTree->Clear();
		CAthTreeForestDX11::Instance().DeleteInstance(pObjectInstance->pTree);
		pObjectInstance->pTree = NULL;
	}

	if (pObjectInstance->pThingInstance)
	{
#if defined(__BL_STONE_DOOR__)
		CDoorManager::Instance().Delete(pObjectInstance->pThingInstance);
#endif
		CGraphicThingInstance::Delete(pObjectInstance->pThingInstance);
		pObjectInstance->pThingInstance = NULL;
	}

	if (pObjectInstance->pAmbienceInstance)
	{
		ms_AmbienceInstancePool.Free(pObjectInstance->pAmbienceInstance);
		pObjectInstance->pAmbienceInstance = NULL;
	}

	if (pObjectInstance->pDungeonBlock)
	{
		ms_DungeonBlockInstancePool.Free(pObjectInstance->pDungeonBlock);
		pObjectInstance->pDungeonBlock = NULL;
	}

	pObjectInstance->Clear();

	ms_ObjectInstancePool.Free(pObjectInstance);
}


//////////////////////////////////////////////////////////////////////////
// Coordination °ü·Ã
void CArea::GetCoordinate(unsigned short * usCoordX, unsigned short * usCoordY)
{
	*usCoordX = m_wX;
	*usCoordY = m_wY;
}

void CArea::SetCoordinate(const unsigned short & usCoordX, const unsigned short & usCoordY)
{
	m_wX = usCoordX;
	m_wY = usCoordY;
}

//////////////////////////////////////////////////////////////////////////

void CArea::SetMapOutDoor(CMapOutdoor * pOwnerOutdoorMap)
{
	m_pOwnerOutdoorMap=pOwnerOutdoorMap;
}

CArea::CArea()
{
	m_wX = m_wY = 0xFF;
	m_uAniUpdateSerial = 0;
	m_uAniDeformedSerial = 0xFFFFFFFF;
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	m_iUpdateCount = 0;
	m_dwObjectStreamCursor = 0;
#endif
}

CArea::~CArea()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////

void CArea::TAmbienceInstance::__Update(float fxCenter, float fyCenter, float fzCenter)
{
	if (0 == dwRange)
		return;

	(this->*Update)(fxCenter, fyCenter, fzCenter);
}

void CArea::TAmbienceInstance::UpdateOnceSound(float fxCenter, float fyCenter, float fzCenter)
{
	float fDistance = sqrtf((fx - fxCenter)*(fx - fxCenter) + (fy - fyCenter)*(fy - fyCenter) + (fz - fzCenter)*(fz - fzCenter));
	if (DWORD(fDistance) < dwRange)
	{
		if (-1 == iPlaySoundIndex)
		{
			if (AmbienceData.AmbienceSoundVector.empty())
				return;

			const char * c_szFileName = AmbienceData.AmbienceSoundVector[0].c_str();
			iPlaySoundIndex = CSoundManager::Instance().PlayAmbienceSound3D(fx, fy, fz, c_szFileName);
//			Tracef(" %d : OncePlay [%f] : %s\n", iPlaySoundIndex, fDistance, c_szFileName);
		}
	}
	else
	{
		iPlaySoundIndex = -1;
	}
}

void CArea::TAmbienceInstance::UpdateStepSound(float fxCenter, float fyCenter, float fzCenter)
{
	float fDistance = sqrtf((fx - fxCenter)*(fx - fxCenter) + (fy - fyCenter)*(fy - fyCenter) + (fz - fzCenter)*(fz - fzCenter));
	if (DWORD(fDistance) < dwRange)
	{
		float fcurTime = CTimer::Instance().GetCurrentSecond();

		if (fcurTime > fNextPlayTime)
		{
			if (AmbienceData.AmbienceSoundVector.empty())
				return;

			const char * c_szFileName = AmbienceData.AmbienceSoundVector[0].c_str();
			iPlaySoundIndex = CSoundManager::Instance().PlayAmbienceSound3D(fx, fy, fz, c_szFileName);
//			Tracef(" %d : StepPlay [%f] : %s\n", iPlaySoundIndex, fDistance, c_szFileName);

			fNextPlayTime = CTimer::Instance().GetCurrentSecond();
			fNextPlayTime += AmbienceData.fPlayInterval + frandom(0.0f, AmbienceData.fPlayIntervalVariation);
		}
	}
	else
	{
		iPlaySoundIndex = -1;
		fNextPlayTime = 0.0f;
	}
}

void CArea::TAmbienceInstance::UpdateLoopSound(float fxCenter, float fyCenter, float fzCenter)
{
	float fDistance = sqrtf((fx - fxCenter)*(fx - fxCenter) + (fy - fyCenter)*(fy - fyCenter) + (fz - fzCenter)*(fz - fzCenter));
	if (DWORD(fDistance) < dwRange)
	{
		if (-1 == iPlaySoundIndex)
		{
			if (AmbienceData.AmbienceSoundVector.empty())
				return;

			const char * c_szFileName = AmbienceData.AmbienceSoundVector[0].c_str();
			iPlaySoundIndex = CSoundManager::Instance().PlayAmbienceSound3D(fx, fy, fz, c_szFileName, 0);
//			Tracef(" %d : LoopPlay [%f] : %s\n", iPlaySoundIndex, fDistance, c_szFileName);
		}

		if (-1 != iPlaySoundIndex)
		{
//			Tracef("%d : %f\n", iPlaySoundIndex, __GetVolumeFromDistance(fDistance));
			CSoundManager::Instance().SetSoundVolume3D(iPlaySoundIndex, __GetVolumeFromDistance(fDistance));
		}
	}
	else
	{
		if (-1 != iPlaySoundIndex)
		{
//			Tracef(" %d : LoopStop\n", iPlaySoundIndex);
			CSoundManager::Instance().StopSound3D(iPlaySoundIndex);
			iPlaySoundIndex = -1;
		}
	}
}

float CArea::TAmbienceInstance::__GetVolumeFromDistance(float fDistance)
{
	float fMaxVolumeAreaRadius = float(dwRange) * fMaxVolumeAreaPercentage;
	if (fMaxVolumeAreaRadius <= 0.0f)
		return 1.0f;
	if (fDistance <= fMaxVolumeAreaRadius)
		return 1.0f;

	return 1.0f - ((fDistance - fMaxVolumeAreaRadius) / (dwRange - fMaxVolumeAreaRadius));
}

void CArea::TAmbienceInstance::Render()
{
	float fBoxSize = 10.0f;
	STATEMANAGER.SetParticleColor(0xff00ff00);
	RenderCube(fx-fBoxSize, fy-fBoxSize, fz-fBoxSize, fx+fBoxSize, fy+fBoxSize, fz+fBoxSize);
	STATEMANAGER.SetParticleColor(0xffffffff);
	RenderSphere(NULL, fx, fy, fz, float(dwRange) * fMaxVolumeAreaPercentage, FILL_POINT);
	RenderSphere(NULL, fx, fy, fz, float(dwRange), FILL_POINT);
	RenderCircle2d(fx, fy, fz, float(dwRange) * fMaxVolumeAreaPercentage);
	RenderCircle2d(fx, fy, fz, float(dwRange));

	for (int i = 0; i < 4; ++i)
	{
		float fxAdd = cosf(float(i) * MATH_PI/4.0f) * float(dwRange) / 2.0f;
		float fyAdd = sinf(float(i) * MATH_PI/4.0f) * float(dwRange) / 2.0f;

		if (i%2)
		{
			fxAdd /= 2.0f;
			fyAdd /= 2.0f;
		}

		RenderLine2d(fx + fxAdd, fy + fyAdd, fx - fxAdd, fy - fyAdd, fz);
	}
}

bool CArea::SAmbienceInstance::Picking()
{
	return CGraphicCollisionObject::IntersectSphere(Vector3(fx, fy, fz), dwRange);
}

CArea::SAmbienceInstance::SAmbienceInstance()
{
	fx = 0.0f;
	fy = 0.0f;
	fz = 0.0f;
	dwRange = 0;
	iPlaySoundIndex = -1;
	fNextPlayTime = 0.0f;
}

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
//#include "../UserInterface/PythonApplication.h"

// Preload ALL objects in range without any time throttle - call during loading screen
// PeekMessage every N objects so Windows does not mark the client Not Responding.
void CArea::PreloadAllObjects(Vector3& v3Player)
{
	DWORD idx = 0;
	while (!PreloadAllObjectsBudgeted(v3Player, idx, 0x7fffffff))
	{
	}
}

bool CArea::PreloadAllObjectsBudgeted(Vector3& v3Player, DWORD& rObjectIndex, DWORD dwBudgetMs)
{
	const float fMaxDist = GetMaxLoadingDistanceSqr();
	const DWORD t0 = GetTickCount();
	const DWORD nCount = (DWORD)m_ObjectInstanceVector.size();

	for (; rObjectIndex < nCount; ++rObjectIndex)
	{
		const TObjectData* c_pObjectData;

		if (!GetObjectDataPointer(rObjectIndex, &c_pObjectData))
			continue;

		const float fDist = (v3Player.x - c_pObjectData->Position.x) * (v3Player.x - c_pObjectData->Position.x)
			+ (v3Player.y - c_pObjectData->Position.y) * (v3Player.y - c_pObjectData->Position.y);

		if (fMaxDist > fDist)
		{
			if (m_ObjectInstanceVector[rObjectIndex] == nullptr)
			{
				m_ObjectInstanceVector[rObjectIndex] = ms_ObjectInstancePool.Alloc();
				m_ObjectInstanceVector[rObjectIndex]->Clear();

				__SetObjectInstance(m_ObjectInstanceVector[rObjectIndex], c_pObjectData);

				if (m_ObjectInstanceVector[rObjectIndex]->dwType == prt::PROPERTY_TYPE_BUILDING)
					m_GraphicThingInstanceCRCMap.emplace(TGraphicThingInstanceCRCMap::value_type(
						m_ObjectInstanceVector[rObjectIndex]->pThingInstance, c_pObjectData->dwCRC));

				Refresh(m_ObjectInstanceVector[rObjectIndex], false);
			}
		}

		// Budget check every object — Refresh can be 10-50ms (was overshooting 45ms?450ms).
		if ((GetTickCount() - t0) >= dwBudgetMs)
		{
			++rObjectIndex;
			MSG msg;
			while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&msg);
				DispatchMessage(&msg);
			}
			return false;
		}

		// Pump often ? every 32 objects left the mouse frozen for long Refresh spikes.
		if ((rObjectIndex & 7) == 7)
		{
			MSG msg;
			while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
			{
				TranslateMessage(&msg);
				DispatchMessage(&msg);
			}
		}
	}

	return true;
}

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
static DWORD s_dwObjectStreamFrameStart = 0;
#ifndef MAP_OBJECT_STREAM_BUDGET_MS
#define MAP_OBJECT_STREAM_BUDGET_MS 18
#endif
#ifndef MAP_OBJECT_STREAM_MAX_LOADS
#define MAP_OBJECT_STREAM_MAX_LOADS 14
#endif
static DWORD s_dwObjectStreamBudgetMs = MAP_OBJECT_STREAM_BUDGET_MS;
static DWORD s_dwObjectStreamLoadsLeft = MAP_OBJECT_STREAM_MAX_LOADS;

void CArea::BeginObjectStreamFrame(DWORD dwBudgetMs, DWORD dwMaxLoads)
{
	s_dwObjectStreamFrameStart = ELTimer_GetMSec();
	s_dwObjectStreamBudgetMs = dwBudgetMs ? dwBudgetMs : MAP_OBJECT_STREAM_BUDGET_MS;
	s_dwObjectStreamLoadsLeft = dwMaxLoads ? dwMaxLoads : MAP_OBJECT_STREAM_MAX_LOADS;
}
#endif

#ifndef MAP_PROP_NEW_DEFORM_PER_FRAME
#define MAP_PROP_NEW_DEFORM_PER_FRAME 10
#endif
static DWORD s_dwPropNewDeformsLeft = MAP_PROP_NEW_DEFORM_PER_FRAME;

void CArea::BeginPropRenderFrame()
{
	DWORD budget = (DWORD)MAP_PROP_NEW_DEFORM_PER_FRAME;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (CPerfSystem::Instance().IsInitialized())
		budget = (DWORD)CPerfSystem::Instance().GetMapPropNewDeformBudget();
#endif
	s_dwPropNewDeformsLeft = budget;
}

void CArea::__UpdateLoadedObjectInstances(Vector3& v3Player)
{
	const float fMaxDist = GetMaxLoadingDistanceSqr();
	const float fUnloadDist = fMaxDist * 0.7744f;
	// Priority band: load objects under your feet first (fixes walk-in pop-in).
	const float fNearDist = fMaxDist * 0.12f; // ~35% of load radius in linear space
	const DWORD nCount = (DWORD)m_ObjectInstanceVector.size();
	if (nCount == 0)
		return;

	// Shared budget across ALL areas this frame (see BeginObjectStreamFrame).
	if (s_dwObjectStreamLoadsLeft == 0)
	{
		const DWORD dwElapsed = ELTimer_GetMSec() - s_dwObjectStreamFrameStart;
		if (dwElapsed >= s_dwObjectStreamBudgetMs)
			return;
	}

	auto tryLoadAt = [&](DWORD i) -> bool
	{
		TObjectInstance*& rpInst = m_ObjectInstanceVector[i];
		if (rpInst != nullptr)
			return false;

		const TObjectData* c_pObjectData;
		if (!GetObjectDataPointer(i, &c_pObjectData))
			return false;

		const float fDist = (v3Player.x - c_pObjectData->Position.x) * (v3Player.x - c_pObjectData->Position.x)
			+ (v3Player.y - c_pObjectData->Position.y) * (v3Player.y - c_pObjectData->Position.y);
		if (fDist >= fMaxDist)
			return false;
		if (s_dwObjectStreamLoadsLeft == 0)
			return false;

		rpInst = ms_ObjectInstancePool.Alloc();
		rpInst->Clear();
		__SetObjectInstance(rpInst, c_pObjectData);
		if (rpInst->dwType == prt::PROPERTY_TYPE_BUILDING)
			m_GraphicThingInstanceCRCMap.emplace(TGraphicThingInstanceCRCMap::value_type(rpInst->pThingInstance, c_pObjectData->dwCRC));
		Refresh(rpInst, false);
		--s_dwObjectStreamLoadsLeft;
		return true;
	};

	// Pass 1: nearest unloaded objects (walk-into / metin bases).
	if (s_dwObjectStreamLoadsLeft > 0)
	{
		for (DWORD i = 0; i < nCount && s_dwObjectStreamLoadsLeft > 0; ++i)
		{
			if ((ELTimer_GetMSec() - s_dwObjectStreamFrameStart) >= s_dwObjectStreamBudgetMs
				&& s_dwObjectStreamLoadsLeft == 0)
				break;

			TObjectInstance*& rpInst = m_ObjectInstanceVector[i];
			if (rpInst != nullptr)
				continue;
			const TObjectData* c_pObjectData;
			if (!GetObjectDataPointer(i, &c_pObjectData))
				continue;
			const float fDist = (v3Player.x - c_pObjectData->Position.x) * (v3Player.x - c_pObjectData->Position.x)
				+ (v3Player.y - c_pObjectData->Position.y) * (v3Player.y - c_pObjectData->Position.y);
			if (fDist > fNearDist)
				continue;
			if (!tryLoadAt(i))
				continue;
			if ((ELTimer_GetMSec() - s_dwObjectStreamFrameStart) >= s_dwObjectStreamBudgetMs
				|| s_dwObjectStreamLoadsLeft == 0)
				break;
		}
	}

	if (m_dwObjectStreamCursor >= nCount)
		m_dwObjectStreamCursor = 0;

	DWORD dwScanned = 0;
	while (dwScanned < nCount)
	{
		const DWORD dwElapsed = ELTimer_GetMSec() - s_dwObjectStreamFrameStart;
		if (dwElapsed >= s_dwObjectStreamBudgetMs && s_dwObjectStreamLoadsLeft == 0)
			break;

		const DWORD i = m_dwObjectStreamCursor;
		m_dwObjectStreamCursor = (m_dwObjectStreamCursor + 1) % nCount;
		++dwScanned;

		TObjectInstance*& rpInst = m_ObjectInstanceVector[i];
		const TObjectData* c_pObjectData;

		if (!GetObjectDataPointer(i, &c_pObjectData))
			continue;

		const float fDist = (v3Player.x - c_pObjectData->Position.x) * (v3Player.x - c_pObjectData->Position.x)
			+ (v3Player.y - c_pObjectData->Position.y) * (v3Player.y - c_pObjectData->Position.y);

		if (fMaxDist > fDist)
		{
			if (rpInst == nullptr)
			{
				if (s_dwObjectStreamLoadsLeft == 0)
					break;

				if (!tryLoadAt(i))
					break;

				if ((ELTimer_GetMSec() - s_dwObjectStreamFrameStart) >= s_dwObjectStreamBudgetMs
					|| s_dwObjectStreamLoadsLeft == 0)
					break;
			}
		}
		else if (fDist > fUnloadDist)
		{
			if (rpInst != nullptr)
			{
				if ((ELTimer_GetMSec() - s_dwObjectStreamFrameStart) >= s_dwObjectStreamBudgetMs)
					break;

				if (rpInst->dwType == prt::PROPERTY_TYPE_BUILDING)
					m_GraphicThingInstanceCRCMap.erase(rpInst->pThingInstance);

				Refresh(rpInst, true);

				__Clear_DestroyObjectInstance(rpInst);
				rpInst = nullptr;
			}
		}
	}
}

void CArea::__UpdateEffectList(Vector3& v3Player)
{
	LARGE_INTEGER liStart, liEnd, liFreq;
	QueryPerformanceFrequency(&liFreq);
	QueryPerformanceCounter(&liStart);

	m_kVct_pkEftInstSort.clear();

	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
	bool bCloseCameraView = (pCamera && pCamera->GetDistance() < 200.0f);
	const int iUpdateFPS = 30;
	const float fMaxDist = GetMaxLoadingDistanceSqr();
#ifndef MAP_FX_FAR_SCALE
#define MAP_FX_FAR_SCALE 0.95f
#endif
#ifndef MAP_FX_FAR_SCALE_CLOSE_CAM
#define MAP_FX_FAR_SCALE_CLOSE_CAM 0.55f
#endif
	// Keep FX visible at nearly full object distance; stagger updates instead of Hide().
	const float fFarScale = bCloseCameraView ? MAP_FX_FAR_SCALE_CLOSE_CAM : MAP_FX_FAR_SCALE;
	const float fScaledMaxDist = fMaxDist * fFarScale * fFarScale;

	CMapEffectPerfTracker& rkMapFx = CMapEffectPerfTracker::Instance();
	// Density stagger ? still shown/rendered; only Update() rate drops under load.
	const DWORD dwPrevShown = rkMapFx.GetLastFrame().instancesShown;
	int iDensityMinRatio = 1;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (CPerfSystem::Instance().IsInitialized())
		iDensityMinRatio = (int)CPerfSystem::Instance().GetMapFxDensityMinRatio(dwPrevShown);
	else
#endif
	{
#ifndef MAP_FX_DENSITY_STAGGER_MED
#define MAP_FX_DENSITY_STAGGER_MED 100
#endif
#ifndef MAP_FX_DENSITY_STAGGER_HIGH
#define MAP_FX_DENSITY_STAGGER_HIGH 200
#endif
		if (dwPrevShown >= (DWORD)MAP_FX_DENSITY_STAGGER_HIGH)
			iDensityMinRatio = 3;
		else if (dwPrevShown >= (DWORD)MAP_FX_DENSITY_STAGGER_MED)
			iDensityMinRatio = 2;
	}

	DWORD dwUpdated = 0;

	if (CEffectManager* pEffectManager = CEffectManager::InstancePtr())
	{
		for (auto i = m_EffectInstanceMap.begin(); i != m_EffectInstanceMap.end();)
		{
			CEffectInstance* pEffectInstance = i->second;
			if (!pEffectInstance->IsMapPropEffect())
				pEffectInstance->SetMapPropEffect(true);

			const D3DMATRIX& gMatrix = pEffectInstance->GetGlobalMatrix();
			const float fDist = (v3Player.x - gMatrix._41) * (v3Player.x - gMatrix._41)
				+ (v3Player.y - gMatrix._42) * (v3Player.y - gMatrix._42);

			int iDistRatio = fScaledMaxDist > 0.0f
				? HermiteInterpolation(1, iUpdateFPS / 2, fDist / fScaledMaxDist)
				: (iUpdateFPS / 2);
			if (iDistRatio < 1)
				iDistRatio = 1;
			if (iDistRatio < iDensityMinRatio)
				iDistRatio = iDensityMinRatio;

			if (fDist > fScaledMaxDist)
			{
				if (pEffectInstance->isShow())
					pEffectInstance->Hide();
			}
#ifdef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
			else if (pCamera)
			{
				const Vector3 pos(gMatrix._41, gMatrix._42, gMatrix._43);
				const bool bBehind = CameraColorCull_PointNotVisible(pos, 100.0f);
				if (bBehind)
				{
					if (pEffectInstance->isShow())
						pEffectInstance->Hide();
				}
				else
				{
					if (!pEffectInstance->isShow())
						pEffectInstance->Show();

					const DWORD dwPhase = (iDistRatio <= 1)
						? 0
						: (((DWORD)(uintptr_t)pEffectInstance >> 4) % (DWORD)iDistRatio);
					if (((DWORD)m_iUpdateCount % (DWORD)iDistRatio) == dwPhase)
					{
						pEffectInstance->Update();
						++dwUpdated;
					}
				}
			}
#endif
			else
			{
				if (!pEffectInstance->isShow())
					pEffectInstance->Show();

				const DWORD dwPhase = (iDistRatio <= 1)
					? 0
					: (((DWORD)(uintptr_t)pEffectInstance >> 4) % (DWORD)iDistRatio);
				if (((DWORD)m_iUpdateCount % (DWORD)iDistRatio) == dwPhase)
				{
					pEffectInstance->Update();
					++dwUpdated;
				}
			}

			if (!pEffectInstance->isAlive())
			{
				i = m_EffectInstanceMap.erase(i);
				pEffectManager->DestroyUnsafeEffectInstance(pEffectInstance);
				continue;
			}

			if (pEffectInstance->isShow())
				m_kVct_pkEftInstSort.emplace_back(pEffectInstance);

			++i;
		}
	}

	QueryPerformanceCounter(&liEnd);
	const float fUpdateMs = (liFreq.QuadPart > 0)
		? (float)((double)(liEnd.QuadPart - liStart.QuadPart) * 1000.0 / (double)liFreq.QuadPart)
		: 0.0f;

	rkMapFx.AddAreaCounts(
		(DWORD)m_EffectInstanceMap.size(),
		(DWORD)m_kVct_pkEftInstSort.size(),
		dwUpdated,
		0);
	rkMapFx.AddUpdateMs(fUpdateMs);

	++m_iUpdateCount;
	if (m_iUpdateCount > iUpdateFPS)
		m_iUpdateCount = 0;
}

float CArea::GetMaxLoadingDistanceSqr() const
{
	float fDist = CPythonBackground::instance().GetObjectDistance();
	if (fDist < MAP_OBJECT_DIST_MIN)
		fDist = MAP_OBJECT_DIST_MIN;
	return fDist * fDist;
}
#endif


static bool AreaThingHasDeformMeshes(CGraphicThingInstance* pkThingInst)
{
	if (!pkThingInst)
		return false;

	const DWORD lodCount = pkThingInst->GetLODControllerCount();
	for (DWORD i = 0; i < lodCount; ++i)
	{
		CGrannyLODController* pLod = pkThingInst->GetLODControllerPointer(i);
		if (!pLod)
			continue;
		CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
		if (!pModelInst || pModelInst->IsEmpty())
			continue;
		CGrannyModel* pModel = pModelInst->GetModel();
		if (!pModel)
			continue;
		if (pModel->GetMeshNodeList(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT)
			|| pModel->GetMeshNodeList(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT))
			return true;
	}
	return false;
}

#ifndef MAP_PROP_COLOR_CULL_DIST
#define MAP_PROP_COLOR_CULL_DIST 16000.0f
#endif

static bool AreaTryDeferThingRigid(CGraphicThingInstance* pkThingInst, bool bShadow,
	UINT* pDeformCalls, UINT* pDeformSkipped, UINT* pFrustumCulled, float* pDeformMs)
{
	if (!pkThingInst)
		return false;
	// Shadow: hidden-by-camera props must still cast. Color keeps isShow gate.
	if (!bShadow && !pkThingInst->isShow())
		return false;

	const DWORD lodCount = pkThingInst->GetLODControllerCount();
	if (lodCount == 0)
		return false;

	// Frustum cull before expensive deform (color pass only; shadow uses cascade cull).
	if (!bShadow)
	{
		Vector3 v3Center;
		float fRadius = 400.0f;
		if (!pkThingInst->GetBoundingSphere(v3Center, fRadius))
		{
			const Vector3& pos = pkThingInst->GetPosition();
			v3Center = pos;
			fRadius = 400.0f;
		}
		// Hard cull only past fog ? short GetObjectDistance used to pop skyline "dintr-o bucata".
		{
			const Vector3& vRef = Frustum::Instance().characterPosition;
			const float dx = v3Center.x - vRef.x;
			const float dy = v3Center.y - vRef.y;
			const float dz = v3Center.z - vRef.z;
			float kFarProp = MAP_PROP_COLOR_CULL_DIST;
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
			const float fObj = CPythonBackground::instance().GetObjectDistance();
			// Keep drawing through the fog band; only snap to slider if it is already long.
			if (fObj > kFarProp)
				kFarProp = fObj;
			else if (fObj > 1.0f && fObj * 1.25f > kFarProp)
				kFarProp = fObj * 1.25f;
#endif
			if (kFarProp < 28000.0f)
				kFarProp = 28000.0f;
			if ((dx * dx + dy * dy + dz * dz) > (kFarProp * kFarProp))
			{
				if (pFrustumCulled)
					++(*pFrustumCulled);
				return false;
			}
		}
#ifdef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
		// Behind eye / outside FOV — not visible, don't deform or draw.
		if (CameraColorCull_SphereNotVisible(v3Center, fRadius > 40.0f ? fRadius : 200.0f))
		{
			if (pFrustumCulled)
				++(*pFrustumCulled);
			return false;
		}
#endif
		Vector3d center(v3Center.x, v3Center.y, v3Center.z);
		if (CScreen::GetFrustum().ViewVolumeTest(center, fRadius) == VS_OUTSIDE)
		{
			if (pFrustumCulled)
				++(*pFrustumCulled);
			return false;
		}
	}

	// Animated / skinned map props:
	// - IsMotionThing: already Deform()'d via m_AniThingCloneInstanceVector
	// - TYPE_DEFORM: VTF only draws RIGID — must full Render() or skinned parts vanish
	// - never EnsureStaticDeformCached (rest-pose freeze)
	const bool bMotion = pkThingInst->IsMotionThing();
	if (bMotion && AreaThingHasDeformMeshes(pkThingInst))
		return false;

	LARGE_INTEGER liStart, liEnd, liFreq;
	if (pDeformMs)
	{
		QueryPerformanceFrequency(&liFreq);
		QueryPerformanceCounter(&liStart);
	}

	bool bDidDeform = true;
	if (bMotion)
	{
		// Bone-driven rigid props: live pose every frame (no matrix-cache skip).
		pkThingInst->DeformNoSkin();
	}
	else
	{
		// Spread first-hit / matrix-change static deform across frames (bridge->city).
		// Return true so caller skips full Render() fallback (would be even costlier).
		// Shadow cast must always deform ? stale VTF = missing ground contact at orbit.
		if (!pkThingInst->IsStaticDeformCacheCurrent())
		{
			if (!bShadow)
			{
				if (s_dwPropNewDeformsLeft == 0)
				{
					if (pDeformSkipped)
						++(*pDeformSkipped);
					return true;
				}
				--s_dwPropNewDeformsLeft;
			}
		}
		bDidDeform = pkThingInst->EnsureStaticDeformCached();
	}

	if (pDeformMs && liFreq.QuadPart > 0)
	{
		QueryPerformanceCounter(&liEnd);
		*pDeformMs += (float)((double)(liEnd.QuadPart - liStart.QuadPart) * 1000.0 / (double)liFreq.QuadPart);
	}
	if (bDidDeform)
	{
		if (pDeformCalls)
			++(*pDeformCalls);
	}
	else if (pDeformSkipped)
	{
		++(*pDeformSkipped);
	}

	bool any = false;
	for (DWORD i = 0; i < lodCount; ++i)
	{
		CGrannyLODController* pLod = pkThingInst->GetLODControllerPointer(i);
		if (!pLod)
			continue;
		// Map props: ALWAYS the highest mesh, in color AND shadow, at every
		// distance. Distance LOD swapped the mesh/DDS while the shadow map kept the
		// highest one -> walking toward a bridge/house/water edge changed its
		// texture slightly and its shadows vanished (self-shadow mismatch).
		// Locking the controller also covers the solo Render() fallback path.
		if (!pLod->IsLockHighestMeshLOD())
			pLod->SetLockHighestMeshLOD(true);
		const bool bUseHighest = true;
		CGrannyModelInstance* pModelInst = bUseHighest
			? pLod->GetHighestModelInstance()
			: pLod->GetModelInstance();
		if (!pModelInst || pModelInst->IsEmpty() || !pModelInst->HasRigidMeshes())
			continue;
		CGrannyModel* pModel = pModelInst->GetModel();
		if (!pModel || !pModel->GetPNTD3DVertexBuffer() || !pModel->GetD3DIndexBuffer())
			continue;

		// Color VTF flush draws RIGID diffuse + blend ? defer either (was diffuse-only ? solo Render).
		if (!bShadow
			&& !pModel->GetMeshNodeList(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT)
			&& !pModel->GetMeshNodeList(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT))
			continue;

		if (bShadow)
		{
			if (CVTFInstanceManager::Instance().DeferRigidModelInstanceForShadow(pModel, pModelInst))
				any = true;
		}
		else
		{
			// Key by model only so duplicate outdoor props coalesce (palette SRV can differ per instance).
			if (CVTFInstanceManager::Instance().DeferRigidModelInstanceByModel(pModel, pModelInst))
				any = true;
		}
	}
	return any;
}

// Shadow cast eligibility: player-centered radius.
// ShadowThing list = mapmakers set isShadowFlag (crates, benches, buildings) —
// NEVER size-cull those (minRadius 200 killed chests/crates ? no ground contact).
// Fallback to ALL ThingClone only when the list is empty: then skip tiny bushes.
static bool AreaShouldCastThingShadow(CGraphicThingInstance* pkThingInst, bool bFallbackAllThings)
{
	if (!pkThingInst)
		return false;

	Vector3 vCenter;
	float fRadius = 0.0f;
	if (!pkThingInst->GetBoundingSphere(vCenter, fRadius) || fRadius < 0.0f)
	{
		vCenter = pkThingInst->GetPosition();
		fRadius = 0.0f;
	}

	// High C0 is now the 40 m character field. Props there only right around the
	// player (old 10 m Local behaviour); the rest comes from C1..C3.
	if (Frustum::Instance().shadowType >= 2 && Frustum::Instance().shadowCastCascade == 0)
	{
		const Vector3& vRef0 = Frustum::Instance().characterPosition;
		const float ex = vCenter.x - vRef0.x;
		const float ey = vCenter.y - vRef0.y;
		const float fReach0 = 1100.0f + fRadius;
		if ((ex * ex + ey * ey) > (fReach0 * fReach0))
			return false;
	}

	// Large houses/bridges: NEVER light-frustum cull. Mid ortho edge + inflated
	// sphere still dropped roofs when the light volume snapped ? walls went fully
	// lit while the mesh stayed on screen. Player-radius test below is enough.
	const bool bLargeBuilding = (fRadius >= 200.0f);

	// Cascade pass: keep only objects that can write this map (small props).
	if (!bLargeBuilding && SHADERMANAGER.IsShadowCullActive())
	{
		if (fRadius > 150.0f)
			fRadius = fRadius * 1.65f + 500.0f;
		return SHADERMANAGER.IsInShadowCull(vCenter.x, vCenter.y, vCenter.z, fRadius);
	}

	Vector3 vRef = Frustum::Instance().characterPosition;
	// Near = full cast. Only skip ultra-far (off-camera fill), never strip the plaza.
	float fMaxR = 12000.0f;
	// Fallback-all: skip only dust-sized debris. Flagged list: no size cull.
	float fMinRadius = bFallbackAllThings ? 80.0f : 0.0f;
	if (Frustum::Instance().shadowType >= 2)
	{
		const int ci = Frustum::Instance().shadowCastCascade;
		if (ci <= 0)
		{
			fMaxR = 22000.0f; // cover Local + soft rim (tables/benches/bridge ends)
			if (bFallbackAllThings)
				fMinRadius = 40.0f; // picnic tables
		}
		else if (ci == 1)
		{
			// Mid must cast small props — otherwise masa vanishes at Local rim.
			fMaxR = 65000.0f;
			if (bFallbackAllThings)
				fMinRadius = 40.0f;
		}
		else if (ci == 2)
		{
			// Far/Big are amortized (6/10 frames) - mid-size props (fences, carts,
			// small huts) can cast there at almost no cost. Was 400/500.
			fMaxR = 26000.0f;
			if (bFallbackAllThings)
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
				fMinRadius = 60.0f; // v125: fences/carts/crates keep casting past the C1 rim (C2 = 8.8 u/texel)
#else
				fMinRadius = 220.0f;
#endif
		}
		else
		{
			fMaxR = 32000.0f;
			if (bFallbackAllThings)
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
				fMinRadius = 120.0f; // v125: C3 is 2048 now (20 u/texel)
#else
				fMinRadius = 320.0f;
#endif
		}
	}

#ifdef ENABLE_CSM_STABLE_CASTERS
	// Sphere already fetched above ? nearest-point reach so roofs outside origin still cast.
	const float dx = vCenter.x - vRef.x;
	const float dy = vCenter.y - vRef.y;
	const float dz = vCenter.z - vRef.z;
	const float fReach = fMaxR + fRadius;
	if ((dx * dx + dy * dy + dz * dz) > (fReach * fReach))
		return false;

	if (fMinRadius > 0.0f && fRadius > 0.0f && fRadius < fMinRadius)
		return false;
#else
	const float dx = vCenter.x - vRef.x;
	const float dy = vCenter.y - vRef.y;
	const float dz = vCenter.z - vRef.z;
	if ((dx * dx + dy * dy + dz * dz) > (fMaxR * fMaxR))
		return false;

	if (fMinRadius > 0.0f && fRadius > 0.0f && fRadius < fMinRadius)
		return false;
#endif

	return true;
}

static void AreaCastThingShadowInstance(CGraphicThingInstance* pkThingInst)
{
	if (!pkThingInst)
		return;
	// Do NOT gate on isShow() — camera frustum Hide() left cookie/CSM without
	// buildings when you looked away, then shadows "came back" on turn.
	// Force deform so OnRenderToShadowMap (!m_bUpdated) cannot skip houses.
	if (!pkThingInst->EnsureStaticDeformCached())
	{
		// Cache hit still needs a valid updated flag for the shadow draw.
		if (!pkThingInst->IsDeformUpdated())
			pkThingInst->DeformNoSkinStatic();
	}
	pkThingInst->RenderToShadowMap();
}

static bool AreaShadowListContains(const std::vector<CGraphicThingInstance*>& rkList, CGraphicThingInstance* pk)
{
	for (size_t s = 0; s < rkList.size(); ++s)
	{
		if (rkList[s] == pk)
			return true;
	}
	return false;
}

// Near props without isShadowFlag (many crates/chests) still need contact shadows.
static bool AreaShouldCastNearUnflaggedProp(CGraphicThingInstance* pkThingInst)
{
	if (!pkThingInst)
		return false;
	Vector3 vRef = Frustum::Instance().characterPosition;
	const Vector3& pos = pkThingInst->GetPosition();
	const float dx = pos.x - vRef.x;
	const float dy = pos.y - vRef.y;
	const float dz = pos.z - vRef.z;
	const float fMaxR = 9000.0f; // near field ? crates/benches/tables around the player
	if ((dx * dx + dy * dy + dz * dz) > (fMaxR * fMaxR))
		return false;
	Vector3 vCenter;
	float fRadius = 0.0f;
	if (!pkThingInst->GetBoundingSphere(vCenter, fRadius) || fRadius <= 0.0f)
		return true;
	// Skip dust only. Large buildings use AreaShouldCastLargeUnflaggedBuilding.
	if (fRadius < 40.0f || fRadius > 2000.0f)
		return false;
	return true;
}

// Village houses / temples often omit isShadowFlag. Bridges were flagged so the
// orbit-stable path worked; unflagged buildings hit radius>2000 and never cast.
// Same reach test as flagged casters (sphere + cascade radius) on C0+C1.
static bool AreaShouldCastLargeUnflaggedBuilding(CGraphicThingInstance* pkThingInst)
{
	if (!pkThingInst)
		return false;
	Vector3 vCenter;
	float fRadius = 0.0f;
	if (!pkThingInst->GetBoundingSphere(vCenter, fRadius) || fRadius < 200.0f)
		return false;
	return AreaShouldCastThingShadow(pkThingInst, false);
}

void CArea::RenderToShadowMap()
{
	// CSM: always walk full ThingClone so village houses cannot be omitted.
	// Low cookie still prefers the (now building-complete) ShadowThing list.
	const bool bCascade = Frustum::Instance().shadowType >= 2;
	const bool bFallbackAllThings = bCascade || m_ShadowThingCloneInstaceVector.empty();
	TThingInstanceVector& rkList = bFallbackAllThings
		? m_ThingCloneInstaceVector : m_ShadowThingCloneInstaceVector;
	for (TThingInstanceVector::iterator i = rkList.begin(); i != rkList.end(); ++i)
	{
		if (!AreaShouldCastThingShadow(*i, bFallbackAllThings))
			continue;
		AreaCastThingShadowInstance(*i);
	}

	// Near props (tables/benches) on C0+C1 — Mid-only gap made them vanish at Local rim.
	if (!bFallbackAllThings && Frustum::Instance().shadowCastCascade <= 1)
	{
		for (TThingInstanceVector::iterator i = m_ThingCloneInstaceVector.begin();
			i != m_ThingCloneInstaceVector.end(); ++i)
		{
			CGraphicThingInstance* pk = *i;
			if (!pk || !AreaShouldCastNearUnflaggedProp(pk))
				continue;
			if (AreaShadowListContains(m_ShadowThingCloneInstaceVector, pk))
				continue;
			AreaCastThingShadowInstance(pk);
		}
	}

	// Bridges/houses without isShadowFlag need C2 too ? Mid-only left far deck unshadowed.
	if (!bFallbackAllThings && Frustum::Instance().shadowCastCascade <= 2)
	{
		for (TThingInstanceVector::iterator i = m_ThingCloneInstaceVector.begin();
			i != m_ThingCloneInstaceVector.end(); ++i)
		{
			CGraphicThingInstance* pk = *i;
			if (!pk || !AreaShouldCastLargeUnflaggedBuilding(pk))
				continue;
			if (AreaShadowListContains(m_ShadowThingCloneInstaceVector, pk))
				continue;
			AreaCastThingShadowInstance(pk);
		}
	}
}

void CArea::RenderToShadowMapVTF()
{
	if (!CVTFInstanceManager::Instance().IsInitialized())
	{
		RenderToShadowMap();
		return;
	}

	const bool bCascade = Frustum::Instance().shadowType >= 2;
	const bool bFallbackAllThings = bCascade || m_ShadowThingCloneInstaceVector.empty();
	TThingInstanceVector& rkList = bFallbackAllThings
		? m_ThingCloneInstaceVector : m_ShadowThingCloneInstaceVector;

	static std::vector<CGraphicThingInstance*> s_shadowFallback;
	s_shadowFallback.clear();

	auto enqueue = [&](CGraphicThingInstance* pkThingInst)
	{
		if (!pkThingInst)
			return;
		// Building-scale (>=200): full mesh on Mid for roof/wall contact quality.
		// Far/Big stay VTF-batched (texel size cannot resolve those walls).
		Vector3 vBCenter;
		float fBRadius = 0.0f;
		if (pkThingInst->GetBoundingSphere(vBCenter, fBRadius) && fBRadius >= 200.0f
			&& Frustum::Instance().shadowCastCascade <= 1)
		{
			s_shadowFallback.push_back(pkThingInst);
			return;
		}
		if (!AreaTryDeferThingRigid(pkThingInst, true, NULL, NULL, NULL, NULL))
			s_shadowFallback.push_back(pkThingInst);
	};

	for (TThingInstanceVector::iterator i = rkList.begin(); i != rkList.end(); ++i)
	{
		if (!AreaShouldCastThingShadow(*i, bFallbackAllThings))
			continue;
		enqueue(*i);
	}

	// Near props on Mid (and C0 if ever used again). Was cascade<=0 only, so when
	// objects skip C0 these tables/benches never cast and vanish at the Local rim.
	if (!bFallbackAllThings && Frustum::Instance().shadowCastCascade <= 1)
	{
		for (TThingInstanceVector::iterator i = m_ThingCloneInstaceVector.begin();
			i != m_ThingCloneInstaceVector.end(); ++i)
		{
			CGraphicThingInstance* pk = *i;
			if (!pk || !AreaShouldCastNearUnflaggedProp(pk))
				continue;
			if (AreaShadowListContains(m_ShadowThingCloneInstaceVector, pk))
				continue;
			enqueue(pk);
		}
	}

	if (!bFallbackAllThings && Frustum::Instance().shadowCastCascade <= 2)
	{
		for (TThingInstanceVector::iterator i = m_ThingCloneInstaceVector.begin();
			i != m_ThingCloneInstaceVector.end(); ++i)
		{
			CGraphicThingInstance* pk = *i;
			if (!pk || !AreaShouldCastLargeUnflaggedBuilding(pk))
				continue;
			if (AreaShadowListContains(m_ShadowThingCloneInstaceVector, pk))
				continue;
			enqueue(pk);
		}
	}

	for (size_t fi = 0; fi < s_shadowFallback.size(); ++fi)
		AreaCastThingShadowInstance(s_shadowFallback[fi]);
}

void CArea::RenderVTFBatched()
{
	// Map props must never inherit draw gates left by mobs / metins / pets /
	// PC chrome from the previous frame: ForceDiffuse (vPBRParams.w < 0 or
	// vEmissiveColor.w < 0) turns OFF cascade receive + makes lighting flat, and
	// the PC sash tune (vPBRParams.z >= 1) strips the Local cascade in mesh_ps.
	// Which of those leaked depended on what was on screen -> GR2 buildings /
	// bridges / docks lost their shadows and changed shade when the camera moved.
	CGrannyMaterial::SetForceDiffuseOnly(false);
	SHADERMANAGER.SetMobForceDiffuseOnly(false);
	SHADERMANAGER.SetSpecularTune(0.0f, 0.0f);
	SHADERMANAGER.CommitChanges();

	__DeformAniThingsOncePerUpdate();

	if (!CVTFInstanceManager::Instance().IsInitialized())
	{
		Render(); // its own Deform call is a no-op now (same serial)
		return;
	}

	static std::vector<CGraphicThingInstance*> s_opaqueFallback;
	s_opaqueFallback.clear();

	m_kRenderedThingInstanceCRCWithNumberVector.clear();
	m_kRenderedGrapphicThingInstanceVector.clear();

	UINT deformCalls = 0, deformSkipped = 0, frustumCulled = 0;
	float deformMs = 0.0f;

	for (TThingInstanceVector::iterator i = m_ThingCloneInstaceVector.begin();
		i != m_ThingCloneInstaceVector.end(); ++i)
	{
		CGraphicThingInstance* pkThingInst = *i;
		if (!pkThingInst || !pkThingInst->isShow())
			continue;
		if (pkThingInst->HaveBlendThing())
			continue;

		// v133 Hi-Z occlusion (main camera pass only): a prop completely behind
		// hills / other buildings in the last frames is not deformed nor drawn.
		// Shadow casting goes through RenderToShadowMapVTF, unaffected.
		if (SHADERMANAGER.IsOcclusionPassActive())
		{
			Vector3 v3OccCenter;
			float fOccRadius = 0.0f;
			if (pkThingInst->GetBoundingSphere(v3OccCenter, fOccRadius) && fOccRadius > 1.0f
				&& SHADERMANAGER.IsOccludedCached(pkThingInst, v3OccCenter.x, v3OccCenter.y, v3OccCenter.z, fOccRadius * 1.3f + 50.0f))
			{
				++frustumCulled;
				continue;
			}
		}

		if (AreaTryDeferThingRigid(pkThingInst, false, &deformCalls, &deformSkipped, &frustumCulled, &deformMs))
		{
			m_kRenderedGrapphicThingInstanceVector.push_back(pkThingInst);
			continue;
		}

		// Frustum-culled: AreaTryDeferThingRigid already counted; skip fallback.
		Vector3 v3Center;
		float fRadius = 400.0f;
		if (!pkThingInst->GetBoundingSphere(v3Center, fRadius))
		{
			const Vector3& pos = pkThingInst->GetPosition();
			v3Center = pos;
			fRadius = 400.0f;
		}
		Vector3d center(v3Center.x, v3Center.y, v3Center.z);
		if (CScreen::GetFrustum().ViewVolumeTest(center, fRadius) == VS_OUTSIDE)
			continue;

		s_opaqueFallback.push_back(pkThingInst);
	}

	CVTFInstanceManager::Instance().NoteAreaDeformStats(deformCalls, deformSkipped, frustumCulled, deformMs);

	// v79: solo (non-instanced) props are opaque (blend things were skipped above);
	// draw the nearest first so early-Z rejects the hidden pixels of the ones behind.
	if (s_opaqueFallback.size() > 1)
	{
		if (CCamera* pCam = CCameraManager::Instance().GetCurrentCamera())
		{
			const Vector3& eye = pCam->GetEye();
			static std::vector<std::pair<float, CGraphicThingInstance*> > s_keyed;
			s_keyed.clear();
			s_keyed.reserve(s_opaqueFallback.size());
			for (size_t fi = 0; fi < s_opaqueFallback.size(); ++fi)
			{
				CGraphicThingInstance* p = s_opaqueFallback[fi];
				Vector3 c;
				float r = 0.0f;
				if (!p->GetBoundingSphere(c, r))
					c = p->GetPosition();
				const float dx = c.x - eye.x, dy = c.y - eye.y, dz = c.z - eye.z;
				s_keyed.push_back(std::make_pair(dx * dx + dy * dy + dz * dz, p));
			}
			std::stable_sort(s_keyed.begin(), s_keyed.end(),
				[](const std::pair<float, CGraphicThingInstance*>& a, const std::pair<float, CGraphicThingInstance*>& b) { return a.first < b.first; });
			for (size_t fi = 0; fi < s_keyed.size(); ++fi)
				s_opaqueFallback[fi] = s_keyed[fi].second;
		}
	}

	for (size_t fi = 0; fi < s_opaqueFallback.size(); ++fi)
	{
		CGraphicThingInstance* pkThingInst = s_opaqueFallback[fi];
		// Same clean gates per solo prop (a specular prop may raise the tune).
		CGrannyMaterial::SetForceDiffuseOnly(false);
		SHADERMANAGER.SetMobForceDiffuseOnly(false);
		SHADERMANAGER.SetSpecularTune(0.0f, 0.0f);
		if (pkThingInst->Render())
			m_kRenderedGrapphicThingInstanceVector.push_back(pkThingInst);
	}
}

void CArea::RenderDungeonVTFBatched()
{
	RenderDungeon();
}

void CArea::RenderDungeonShadowVTFBatched()
{
}
