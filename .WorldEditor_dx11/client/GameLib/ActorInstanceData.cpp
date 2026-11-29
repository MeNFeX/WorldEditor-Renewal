#include "StdAfx.h"
#include "ActorInstance.h"
#include "RaceManager.h"
#include "ItemManager.h"
#include "RaceData.h"

#include "../eterlib/ResourceManager.h"
#include "../eterlib/GrpImage.h"
#include "../eterbase/Filename.h"
#include "../etergrnlib/util.h"
#include "../EterGrnLib/LODController.h"

#ifdef ENABLE_SKILL_COLOR_SYSTEM
#include "../UserInterface/InstanceBase.h"
#include "../UserInterface/PythonSkill.h"
#endif
#include "../UserInterface/PythonNonPlayer.h"
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
#include "../UserInterface/MetinstoneSwapManager.h"
#endif
DWORD CActorInstance::GetVirtualID()
{
	return m_dwSelfVID;
}

void CActorInstance::SetVirtualID(DWORD dwVID)
{
	m_dwSelfVID=dwVID;
}

void CActorInstance::UpdateAttribute()
{
	if (!m_pAttributeInstance)
		return;

	if (!m_bNeedUpdateCollision)
		return;

	m_bNeedUpdateCollision = FALSE;

	const CStaticCollisionDataVector & c_rkVec_ColliData = m_pAttributeInstance->GetObjectPointer()->GetCollisionDataVector();
	UpdateCollisionData(&c_rkVec_ColliData);

	m_pAttributeInstance->RefreshObject(GetTransform());
	UpdateHeightInstance(m_pAttributeInstance);

	//BOOL isHeightData = m_pAttributeInstance->IsEmpty();
}

void CActorInstance::__CreateAttributeInstance(CAttributeData * pData)
{
	m_pAttributeInstance = CAttributeInstance::New();
	m_pAttributeInstance->Clear();
	m_pAttributeInstance->SetObjectPointer(pData);
	if (pData->IsEmpty())
	{
		m_pAttributeInstance->Clear();
		CAttributeInstance::Delete(m_pAttributeInstance);
	}
}

DWORD CActorInstance::GetRace()
{
	return m_eRace;
}

bool CActorInstance::SetRace(DWORD eRace)
{
	static auto& race_manager = CRaceManager::Instance();
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	DWORD eventRace = eRace;

	if (IsStone() && MetinstoneSwap::Manager::Instance().GetEventFlag())
	{
		const MetinstoneSwap::SwapInfo* swapInfo = MetinstoneSwap::Manager::Instance().GetSwapDataByVnum(eventRace);
		if (swapInfo)
			eventRace = swapInfo->swap_vnum;
	}

	CRaceData* pRaceData = nullptr;
	if (!race_manager.GetRaceDataPointer(eventRace, &pRaceData))
#else
	CRaceData* pRaceData = nullptr;
	if (!race_manager.GetRaceDataPointer(eRace, &pRaceData))
#endif
	{
		m_eRace = 0;
		m_pkCurRaceData = nullptr;
		return false;
	}

	m_eRace = eRace;
	m_pkCurRaceData = pRaceData;

	CGraphicThingInstance::SetMotionIndex(eRace);

	if (CAttributeData* pAttributeData = pRaceData->GetAttributeDataPtr())
		__CreateAttributeInstance(pAttributeData);

	memset(m_adwPartItemID, 0, sizeof(m_adwPartItemID));
	__ClearAttachingEffect();
	CGraphicThingInstance::Clear();

	// 🔴 FĂ AȘA PENTRU TOATE RACE-URILE
	CGraphicThingInstance::ReserveModelThing(CRaceData::PART_MAX_NUM);
	CGraphicThingInstance::ReserveModelInstance(CRaceData::PART_MAX_NUM);

	// 🔴 Poți liniștit să încarci toate motion-urile
	pRaceData->LoadAllMotions();

	return true;
}


void CActorInstance::SetHair(DWORD eHair)
{
	m_eHair = eHair;

	CRaceData * pRaceData;

	if (!CRaceManager::Instance().GetRaceDataPointer(m_eRace, &pRaceData))
		return;

	CRaceData::SHair* pkHair=pRaceData->FindHair(eHair);
	if (pkHair)
	{
		if (!pkHair->m_stModelFileName.empty())
		{
			CGraphicThing * pkHairThing = (CGraphicThing *)CResourceManager::Instance().GetResourcePointer(pkHair->m_stModelFileName.c_str());
			RegisterModelThing(CRaceData::PART_HAIR, pkHairThing);
			SetModelInstance(CRaceData::PART_HAIR, CRaceData::PART_HAIR, 0, CRaceData::PART_MAIN);
		}

		const std::vector<CRaceData::SSkin>& c_rkVct_kSkin = pkHair->m_kVct_kSkin;
		std::vector<CRaceData::SSkin>::const_iterator i;
		for (i = c_rkVct_kSkin.begin(); i != c_rkVct_kSkin.end(); ++i)
		{
			const CRaceData::SSkin& c_rkSkinItem = *i;

			CResource * pkRes = CResourceManager::Instance().GetResourcePointer(c_rkSkinItem.m_stDstFileName.c_str());

			if (pkRes)
				SetMaterialImagePointer(CRaceData::PART_HAIR, c_rkSkinItem.m_stSrcFileName.c_str(), static_cast<CGraphicImage*>(pkRes));
		}
	}
}



void CActorInstance::SetShape(DWORD eShape, float fSpecular)
{
	m_eShape = eShape;

#ifdef ENABLE_MONSTER_SPECULAR
	// NPC armor only — never feed specular_table into enemy/stone fur.
	if (IsNPC() && !IsEnemy() && !IsStone())
	{
		const float tableSpec = CPythonNonPlayer::Instance().GetSpecularMob(m_eRace);
		if (tableSpec > 0.0f)
		{
			fSpecular = tableSpec;
			if (fSpecular > 0.35f)
				fSpecular = 0.35f;
		}
	}
#endif

	CRaceData * pRaceData;
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	DWORD eventRace = m_eRace;

	if (IsStone() && MetinstoneSwap::Manager::Instance().GetEventFlag())
	{
		const MetinstoneSwap::SwapInfo* swapInfo = MetinstoneSwap::Manager::Instance().GetSwapDataByVnum(eventRace);
		if (swapInfo)
			eventRace = swapInfo->swap_vnum;
	}

	if (!CRaceManager::Instance().GetRaceDataPointer(eventRace, &pRaceData))
		return;
#else
	if (!CRaceManager::Instance().GetRaceDataPointer(m_eRace, &pRaceData))
		return;
#endif

	CRaceData::SShape* pkShape=pRaceData->FindShape(eShape);
	if (pkShape)
	{
		CResourceManager& rkResMgr=CResourceManager::Instance();

		if (pkShape->m_stModelFileName.empty())
		{
			CGraphicThing* pModelThing = pRaceData->GetBaseModelThing();
			RegisterModelThing(0, pModelThing);
		}
		else
		{
			CGraphicThing* pModelThing = (CGraphicThing *)rkResMgr.GetResourcePointer(pkShape->m_stModelFileName.c_str());
			RegisterModelThing(0, pModelThing);
		}

#ifdef USE_MODELS_LOD
        {
            std::string stLODModelFileName;

            char szLODModelFileNameEnd[256];
            for (UINT uLODIndex = 1; uLODIndex <= 3; ++uLODIndex)
            {
                sprintf(szLODModelFileNameEnd, "_lod_%.2d.gr2", uLODIndex);
                stLODModelFileName = CFileNameHelper::NoExtension(pkShape->m_stModelFileName) + szLODModelFileNameEnd;
                if (!rkResMgr.IsFileExist(stLODModelFileName.c_str(), __FUNCTION__))
                {
                    break;
                }

                CGraphicThing* pLODModelThing = (CGraphicThing *)rkResMgr.GetResourcePointer(stLODModelFileName.c_str());
                if (!pLODModelThing)
                {
                    break;
                }

                RegisterLODThing(0, pLODModelThing);
            }
        }
#endif

		SetModelInstance(0, 0, 0);

		const std::vector<CRaceData::SSkin>& c_rkVct_kSkin = pkShape->m_kVct_kSkin;
		std::vector<CRaceData::SSkin>::const_iterator i;
		for (i = c_rkVct_kSkin.begin(); i != c_rkVct_kSkin.end(); ++i)
		{
			const CRaceData::SSkin& c_rkSkinItem = *i;

			CResource * pkRes = CResourceManager::Instance().GetResourcePointer(c_rkSkinItem.m_stDstFileName.c_str());

			if (pkRes)
			{
				if (fSpecular > 0.0f)
				{
					SMaterialData kMaterialData;
					kMaterialData.pImage = static_cast<CGraphicImage*>(pkRes);
					kMaterialData.isSpecularEnable = TRUE;
					kMaterialData.fSpecularPower = fSpecular;
					kMaterialData.bSphereMapIndex = 0;
	 				SetMaterialData(c_rkSkinItem.m_ePart, c_rkSkinItem.m_stSrcFileName.c_str(), kMaterialData);
				}
				else
				{
	 				SetMaterialImagePointer(c_rkSkinItem.m_ePart, c_rkSkinItem.m_stSrcFileName.c_str(), static_cast<CGraphicImage*>(pkRes));
				}
			}
		}
	}
	else
	{
		if (pRaceData->IsTree())
		{
			__CreateTree(pRaceData->GetTreeFileName());
		}
		else
		{
			CGraphicThing* pModelThing = pRaceData->GetBaseModelThing();
			RegisterModelThing(0, pModelThing);

#ifdef USE_MODELS_LOD
            CGraphicThing* pLODModelThing = pRaceData->GetLODModelThing();
            RegisterLODThing(0, pLODModelThing);
#endif

			SetModelInstance(0, 0, 0);
		}
	}

	// Enemy fur: strip sphere-map specular (camera-tracking wash). NPCs keep shine.
	// Lock highest mesh LOD immediately — low-LOD GR2 uses different DDS
	// (far pack = all yellow) until the one-shot in InstanceBase::Update runs.
	if (IsEnemy() && !IsNPC())
	{
		const int partCount = GetLODControllerCount();
		for (int iPart = 0; iPart < partCount; ++iPart)
		{
			CGraphicThingInstance::SetSpecularInfo((UINT)iPart, NULL, FALSE, 0.0f);
			CGrannyLODController* pLod = GetLODControllerPointer((DWORD)iPart);
			if (pLod)
				pLod->SetLockHighestMeshLOD(true);
		}
	}

	// Attaching Objects
	for (DWORD i = 0; i < pRaceData->GetAttachingDataCount(); ++i)
	{
		const NRaceData::TAttachingData * c_pAttachingData;
		if (!pRaceData->GetAttachingDataPointer(i, &c_pAttachingData))
			continue;

		switch (c_pAttachingData->dwType)
		{
			case NRaceData::ATTACHING_DATA_TYPE_EFFECT:
				if (c_pAttachingData->isAttaching)
				{
					AttachEffectByName(0, c_pAttachingData->strAttachingBoneName.c_str(), c_pAttachingData->pEffectData->strFileName.c_str());
				}
				else
				{
					AttachEffectByName(0, 0, c_pAttachingData->pEffectData->strFileName.c_str());
				}
				break;
		}
	}

#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	if (IsStone() && MetinstoneSwap::Manager::Instance().GetEventFlag())
	{
		if (m_pkCurRaceDataStoneShapeEvent)
		{
			for (DWORD i = 0; i < m_pkCurRaceDataStoneShapeEvent->GetAttachingDataCount(); ++i)
			{
				const NRaceData::TAttachingData* c_pAttachingData;
				if (!m_pkCurRaceDataStoneShapeEvent->GetAttachingDataPointer(i, &c_pAttachingData))
					continue;

				switch (c_pAttachingData->dwType)
				{
				case NRaceData::ATTACHING_DATA_TYPE_EFFECT:
					if (c_pAttachingData->isAttaching)
					{
						AttachEffectByName(0, c_pAttachingData->strAttachingBoneName.c_str(), c_pAttachingData->pEffectData->strFileName.c_str());
					}
					else
					{
						AttachEffectByName(0, 0, c_pAttachingData->pEffectData->strFileName.c_str());
					}
					break;
				}
			}
		}
	}
#endif
}

void CActorInstance::ChangeMaterial(const char * c_szFileName)
{
	CRaceData * pRaceData;
	if (!CRaceManager::Instance().GetRaceDataPointer(m_eRace, &pRaceData))
		return;

	CRaceData::SShape* pkShape=pRaceData->FindShape(m_eShape);
	if (!pkShape)
		return;

	const std::vector<CRaceData::SSkin>& c_rkVct_kSkin = pkShape->m_kVct_kSkin;
	if (c_rkVct_kSkin.empty())
		return;

	std::vector<CRaceData::SSkin>::const_iterator i = c_rkVct_kSkin.begin();
	const CRaceData::SSkin& c_rkSkinItem = *i;

	CResource * pkRes = CResourceManager::Instance().GetResourcePointer(c_szFileName);
	if (!pkRes)
		return;
	if (!pkRes->IsType(CGraphicImage::Type()))
		return;

	CGraphicImage* pkImage = static_cast<CGraphicImage*>(pkRes);

	// Try full MSM path first, then basename (GR2 texture name)
	SetMaterialImagePointer(c_rkSkinItem.m_ePart, c_rkSkinItem.m_stSrcFileName.c_str(), pkImage);

	std::string stSrc = c_rkSkinItem.m_stSrcFileName;
	std::string stBase = CFileNameHelper::NoPath(stSrc);
	if (!stBase.empty() && stBase != c_rkSkinItem.m_stSrcFileName)
		SetMaterialImagePointer(c_rkSkinItem.m_ePart, stBase.c_str(), pkImage);

	// Common guild_symbol texture name in GR2
	if (m_eRace == 14200)
		SetMaterialImagePointer(c_rkSkinItem.m_ePart, "guild_symbol01.dds", pkImage);
}
/*
void CActorInstance::SetPart(DWORD dwPartIndex, DWORD dwItemID)
{
	if (dwPartIndex>=CRaceData::PART_MAX_NUM)
		return;

	if (!m_pkCurRaceData)
	{
		assert(m_pkCurRaceData);
		return;
	}

	CItemData * pItemData;
	if (!CItemManager::Instance().GetItemDataPointer(dwItemID, &pItemData))
		return;

	RegisterModelThing(dwPartIndex, pItemData->GetModelThing());
	for (DWORD i = 0; i < pItemData->GetLODModelThingCount(); ++i)
	{
		CGraphicThing * pThing;
		if (!pItemData->GetLODModelThingPointer(i, &pThing))
			continue;

		RegisterLODThing(dwPartIndex, pThing);
	}
	SetModelInstance(dwPartIndex, dwPartIndex, 0);

	m_adwPartItemID[dwPartIndex] = dwItemID;
}
*/

DWORD CActorInstance::GetPartItemID(DWORD dwPartIndex)
{
	if (dwPartIndex>=CRaceData::PART_MAX_NUM)
	{
		TraceError("CActorInstance::GetPartIndex(dwPartIndex=%d/CRaceData::PART_MAX_NUM=%d)", dwPartIndex, CRaceData::PART_MAX_NUM);
		return 0;
	}

	return m_adwPartItemID[dwPartIndex];
}

void CActorInstance::SetSpecularInfo(BOOL bEnable, int iPart, float fAlpha)
{
	CRaceData * pkRaceData;
	if (!CRaceManager::Instance().GetRaceDataPointer(m_eRace, &pkRaceData))
		return;

	CRaceData::SShape * pkShape = pkRaceData->FindShape(m_eShape);
	if (pkShape->m_kVct_kSkin.empty())
		return;

	std::string filename = pkShape->m_kVct_kSkin[0].m_stSrcFileName.c_str();
	CFileNameHelper::ChangeDosPath(filename);

	CGraphicThingInstance::SetSpecularInfo(iPart, filename.c_str(), bEnable, fAlpha);
}

void CActorInstance::SetSpecularInfoForce(BOOL bEnable, int iPart, float fAlpha)
{
	CGraphicThingInstance::SetSpecularInfo(iPart, NULL, bEnable, fAlpha);
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
DWORD* CActorInstance::GetSkillColorByEffectID(DWORD dwEffectID)
{
#ifdef ENABLE_SHINING_SYSTEM
	// Prevent skill colors from affecting any shining effects
	if ((dwEffectID >= CInstanceBase::EFFECT_SHINING_ARMOR &&
		 dwEffectID < CInstanceBase::EFFECT_SHINING_ARMOR_END) ||
		(dwEffectID >= CInstanceBase::EFFECT_SHINING_WEAPON &&
		 dwEffectID < CInstanceBase::EFFECT_SHINING_WEAPON_END) ||
		(dwEffectID >= CInstanceBase::EFFECT_SHINING_SPECIAL &&
		 dwEffectID < CInstanceBase::EFFECT_SHINING_SPECIAL_END))
	{
		return NULL;
	}
#endif

	switch (dwEffectID)
	{
	case 14: // FLY_CHAIN_LIGHTNING
		return m_dwSkillColor[108];
		break;

	case 16: //FLY_SKILL_MUYEONG
		return m_dwSkillColor[78];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_CHEONGEUN:
	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_FALLEN_CHEONGEUN:
		return m_dwSkillColor[19];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_GYEONGGONG:
		return m_dwSkillColor[49];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_GWIGEOM:
		return m_dwSkillColor[63];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_GONGPO:
		return m_dwSkillColor[64];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_JUMAGAP:
		return m_dwSkillColor[65];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_HOSIN:
		return m_dwSkillColor[94];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_BUFFI_HOSIN:
		return m_dwSkillColor[164];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_BOHO:
		return m_dwSkillColor[95];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_KWAESOK:
		return m_dwSkillColor[110];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_BUFFI_KWAESOK:
		return m_dwSkillColor[166];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_HEUKSIN:
		return m_dwSkillColor[79];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_MUYEONG:
		return m_dwSkillColor[78];

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_FIRE:
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_GICHEON:
		return m_dwSkillColor[96];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_BUFFI_GICHEON:
		return m_dwSkillColor[165];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_JEUNGRYEOK:
		return m_dwSkillColor[111];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_BUFFI_JEUNGRYEO:
		return m_dwSkillColor[167];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_PABEOP:
		return m_dwSkillColor[66];
		break;

	case CInstanceBase::EFFECT_WEAPON + CInstanceBase::WEAPON_ONEHAND:
	case CInstanceBase::EFFECT_WEAPON + CInstanceBase::WEAPON_TWOHAND:
		return m_dwSkillColor[4];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_RED_POSSESSION:
		return m_dwSkillColor[174];
		break;

	case CInstanceBase::EFFECT_AFFECT + CInstanceBase::AFFECT_BLUE_POSSESSION:
		return m_dwSkillColor[175];
		break;

	}

	DWORD dwMotionIndex = GET_MOTION_INDEX(dwEffectID);
	for (BYTE byLayer = 0; byLayer < CPythonSkill::SKILL_EFFECT_COUNT; ++byLayer)
	{
		for (BYTE bySlot = 0; bySlot < MAX_SKILL_COUNT; ++bySlot)
		{
			if ((dwMotionIndex == ((CRaceMotionData::NAME_SKILL + bySlot + 1) + (byLayer * 25)))
				|| (dwMotionIndex == ((CRaceMotionData::NAME_SKILL + 15 + bySlot + 1) + (byLayer * 25))))
				return m_dwSkillColor[(dwMotionIndex - CRaceMotionData::NAME_SKILL) - (byLayer * 25)];
		}
	}
	return NULL;
}
#endif
