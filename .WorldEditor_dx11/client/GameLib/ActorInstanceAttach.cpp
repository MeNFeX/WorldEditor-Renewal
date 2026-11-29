#include "StdAfx.h"
#include "../EffectLib/EffectManager.h"
#include "ActorInstance.h"
#include "ItemData.h"
#include "ItemManager.h"
#include "RaceData.h"
#include "WeaponTrace.h"
#include "GameLibDefines.h"
#include "../UserInterface/Locale_inc.h"
#include "../eterLib/Camera.h"
#include <ctype.h>

BOOL USE_WEAPON_SPECULAR = TRUE;

BOOL USE_VIETNAM_CONVERT_WEAPON_VNUM = FALSE;

DWORD Vietnam_ConvertWeaponVnum(DWORD vnum)
{
	DWORD base = vnum / 10 * 10;
	DWORD rest = vnum % 10;
	switch (base)
	{
	case  10:base = 5000;break;
	case  20:base = 5010;break;
	case  30:base = 5020;break;
	case  40:base = 5030;break;
	case  50:base = 5030;break;
	case  60:base = 5040;break;
	case  70:base = 5040;break;
	case  80:base = 5050;break;
	case  90:base = 5050;break;
	case 100:base = 5060;break;
	case 110:base = 5060;break;
	case 120:base = 5070;break;
	case 130:base = 5070;break;
	case 140:base = 5080;break;
	case 150:base = 5080;break;
	case 160:base = 5090;break;
	case 170:base = 5090;break;
	case 180:base = 5100;break;
	case 190:base = 5100;break;
	case 200:base = 5110;break;
	case 210:base = 5110;break;
	case 220:base = 5120;break;
	case 230:base = 5120;break;
	case 240:base = 5130;break;
	case 250:base = 5130;break;
	case 260:base = 5140;break;
	case 270:base = 5140;break;
	case 280:base = 5150;break;
	case 290:base = 5150;break;
	case 1000:base = 5000;break;
	case 1010:base = 5010;break;
	case 1020:base = 5020;break;
	case 1030:base = 5030;break;
	case 1040:base = 5040;break;
	case 1050:base = 5050;break;
	case 1060:base = 5060;break;
	case 1070:base = 5070;break;
	case 1080:base = 5080;break;
	case 1090:base = 5090;break;
	case 1100:base = 5100;break;
	case 1110:base = 5110;break;
	case 1120:base = 5120;break;
	case 1130:base = 5130;break;
	case 1140:base = 5140;break;
	case 1150:base = 5150;break;
	case 1160:base = 5150;break;
	case 1170:base = 5150;break;
	case 3000:base = 5000;break;
	case 3010:base = 5010;break;
	case 3020:base = 5020;break;
	case 3030:base = 5030;break;
	case 3040:base = 5040;break;
	case 3050:base = 5050;break;
	case 3060:base = 5060;break;
	case 3070:base = 5070;break;
	case 3080:base = 5080;break;
	case 3090:base = 5090;break;
	case 3100:base = 5100;break;
	case 3110:base = 5100;break;
	case 3120:base = 5110;break;
	case 3130:base = 5110;break;
	case 3140:base = 5120;break;
	case 3150:base = 5120;break;
	case 3160:base = 5130;break;
	case 3170:base = 5130;break;
	case 3180:base = 5140;break;
	case 3190:base = 5140;break;
	case 3200:base = 5150;break;
	case 3210:base = 5150;break;
	}
	return base + rest;
}

void CActorInstance::ChangePart(DWORD dwPartIndex, DWORD dwItemIndex)
{
	m_adwPartItemID[dwPartIndex] = dwItemIndex;
}

DWORD CActorInstance::AttachSmokeEffect(DWORD eSmoke)
{
	if (!m_pkCurRaceData)
		return 0;

	DWORD dwSmokeEffectID=m_pkCurRaceData->GetSmokeEffectID(eSmoke);
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	if (m_pkCurRaceDataStoneShapeEvent)
		dwSmokeEffectID = m_pkCurRaceDataStoneShapeEvent->GetSmokeEffectID(eSmoke);
#endif

	return AttachEffectByID(0, m_pkCurRaceData->GetSmokeBone().c_str(), dwSmokeEffectID);
}

bool CActorInstance::__IsLeftHandWeapon(DWORD type)
{
	if (CItemData::WEAPON_DAGGER == type || (CItemData::WEAPON_FAN == type && __IsMountingHorse()))
		return true;
	else if (CItemData::WEAPON_BOW == type)
		return true;
#ifdef ENABLE_WOLFMAN_CHARACTER
	else if (CItemData::WEAPON_CLAW == type)
		return true;
#endif
	else
		return false;
}

bool CActorInstance::__IsRightHandWeapon(DWORD type)
{
	if (CItemData::WEAPON_DAGGER == type || (CItemData::WEAPON_FAN == type && __IsMountingHorse()))
		return true;
	else if (CItemData::WEAPON_BOW == type)
		return false;
#ifdef ENABLE_WOLFMAN_CHARACTER
	else if (CItemData::WEAPON_CLAW == type)
		return true;
#endif
	else
		return true;
}

bool CActorInstance::__IsWeaponTrace(DWORD weaponType)
{
	switch(weaponType)
	{
	case CItemData::WEAPON_BELL:
	case CItemData::WEAPON_FAN:
	case CItemData::WEAPON_BOW:
		return false;
	default:
		return true;

	}
}

void CActorInstance::AttachWeapon(DWORD dwItemIndex,DWORD dwParentPartIndex, DWORD dwPartIndex)
{
	if (dwPartIndex>=CRaceData::PART_MAX_NUM)
		return;

	m_adwPartItemID[dwPartIndex]=dwItemIndex;

	if (USE_VIETNAM_CONVERT_WEAPON_VNUM)
		dwItemIndex = Vietnam_ConvertWeaponVnum(dwItemIndex);

	CItemData * pItemData;
	if (!CItemManager::Instance().GetItemDataPointer(dwItemIndex, &pItemData))
	{
		RegisterModelThing(dwPartIndex, NULL);
		SetModelInstance(dwPartIndex, dwPartIndex, 0);

		RegisterModelThing(CRaceData::PART_WEAPON_LEFT, NULL);
		SetModelInstance(CRaceData::PART_WEAPON_LEFT, CRaceData::PART_WEAPON_LEFT, 0);

		RefreshActorInstance();
		return;
	}

	__DestroyWeaponTrace();
	//��չ���(�ڰ� �̵���) �޼�,������ ��ο� ����.
	if (__IsRightHandWeapon(pItemData->GetWeaponType()))
		AttachWeapon(dwParentPartIndex, CRaceData::PART_WEAPON, pItemData);
	if (__IsLeftHandWeapon(pItemData->GetWeaponType()))
		AttachWeapon(dwParentPartIndex, CRaceData::PART_WEAPON_LEFT, pItemData);
}

BOOL CActorInstance::GetAttachingBoneName(DWORD dwPartIndex, const char ** c_pszBoneName)
{
	return m_pkCurRaceData->GetAttachingBoneName(dwPartIndex, c_pszBoneName);
}

#define AUTODETECT_LYCAN_RODNPICK_BONE
void CActorInstance::AttachWeapon(DWORD dwParentPartIndex, DWORD dwPartIndex, CItemData * pItemData)
{
//	assert(m_pkCurRaceData);
	if (!pItemData)
		return;

#if defined(ENABLE_WOLFMAN_CHARACTER) && defined(AUTODETECT_LYCAN_RODNPICK_BONE)
	const char * szBoneName;
	if ((GetRace()==8) && (pItemData->GetType()==CItemData::ITEM_TYPE_ROD || pItemData->GetType()==CItemData::ITEM_TYPE_PICK))
	{
		szBoneName = "equip_right";
	}
	else if (!GetAttachingBoneName(dwPartIndex, &szBoneName))
		return;
#else
	const char * szBoneName;
	if (!GetAttachingBoneName(dwPartIndex, &szBoneName))
		return;
#endif

	// NOTE : (�̵���ó��)�ܵ��� ��� ���°� �ٸ� ������ ��´�. ���� ��� ����Ʈ�� ����
	if (CRaceData::PART_WEAPON_LEFT == dwPartIndex)
	{
		RegisterModelThing(dwPartIndex, pItemData->GetSubModelThing());
	}
	else
	{
		RegisterModelThing(dwPartIndex, pItemData->GetModelThing());
	}

#ifdef USE_MODELS_LOD
	for (DWORD i = 0; i < pItemData->GetLODModelThingCount(); ++i)
	{
		CGraphicThing * pThing;

		if (!pItemData->GetLODModelThingPointer(i, &pThing))
			continue;

		RegisterLODThing(dwPartIndex, pThing);
	}
#endif

	SetModelInstance(dwPartIndex, dwPartIndex, 0);
	AttachModelInstance(dwParentPartIndex, szBoneName, dwPartIndex);

	// 20041208.myevan.���⽺��ŧ��(������ SetShape���� ���� ���ش�.)
	if (USE_WEAPON_SPECULAR)
	{
		// Calm scroll — attach-bone normal noise + live sphere = weapon chrome strobe.
		SMaterialData kMaterialData;
		kMaterialData.pImage = NULL;
		kMaterialData.isSpecularEnable = TRUE;
		kMaterialData.fSpecularPower = pItemData->GetSpecularPowerf();
		kMaterialData.bSphereMapIndex = 0;
		kMaterialData.bCalmSpecular = 1;
		SetMaterialData(dwPartIndex, NULL, kMaterialData);
	}

	// Weapon Trace
	if (__IsWeaponTrace(pItemData->GetWeaponType()))
	{
		CWeaponTrace * pWeaponTrace = CWeaponTrace::New();
		pWeaponTrace->SetWeaponInstance(this, dwPartIndex, szBoneName);
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
		pWeaponTrace->SetCustomColor(m_dwWeaponTraceColor);
#endif
		m_WeaponTraceVector.push_back(pWeaponTrace);
	}
	/*
	if (CGrannyLODController* pLODController = m_LODControllerVector[dwPartIndex])
	{
		if (CGrannyModelInstance* pWeaponModelInstance = pLODController->GetModelInstance())
		{
			CGraphicThing* pItemGraphicThing = pItemData->GetModelThing();
			if (CGrannyMotion* pItemMotion = pItemGraphicThing->GetMotionPointer(0))
			{
				pWeaponModelInstance->SetMotionPointer(pItemMotion);
			}
		}
	}*/
}

void  CActorInstance::DettachEffect(DWORD dwEID)
{
	std::list<TAttachingEffect>::iterator i = m_AttachingEffectList.begin();

	while (i != m_AttachingEffectList.end())
	{
		TAttachingEffect & rkAttEft = (*i);

		if (rkAttEft.dwEffectIndex == dwEID)
		{
			i = m_AttachingEffectList.erase(i);
			CEffectManager::Instance().DestroyEffectInstance(dwEID);
		}
		else
		{
			++i;
		}
	}
}

DWORD CActorInstance::AttachEffectByName(DWORD dwParentPartIndex, const char * c_pszBoneName, const char * c_pszEffectName)
{
	std::string str;
	DWORD dwCRC;
	StringPath(c_pszEffectName, str);
	dwCRC = GetCaseCRC32(str.c_str(), str.length());

	return AttachEffectByID(dwParentPartIndex, c_pszBoneName, dwCRC);
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
DWORD CActorInstance::AttachEffectByID(DWORD dwParentPartIndex, const char* c_pszBoneName, DWORD dwEffectID, const Vector3* c_pv3Position, float fParticleScale, const Vector3* c_pv3MeshScale, DWORD* dwSkillColor, bool bEffectColorMask)
#else
DWORD CActorInstance::AttachEffectByID(DWORD dwParentPartIndex, const char* c_pszBoneName, DWORD dwEffectID, const Vector3* c_pv3Position, float fParticleScale, const Vector3* c_pv3MeshScale)
#endif
{
	TAttachingEffect ae;
	ae.iLifeType = EFFECT_LIFE_INFINITE;
	ae.dwEndTime = 0;
	ae.dwModelIndex = dwParentPartIndex;
	ae.dwEffectIndex = CEffectManager::Instance().GetEmptyIndex();
	ae.isAttaching = TRUE;
	if (c_pv3Position)
	{
		MatrixTranslation(&ae.matTranslation, c_pv3Position->x, c_pv3Position->y, c_pv3Position->z);
	}
	else
	{
		MatrixIdentity(&ae.matTranslation);
	}
	CEffectManager& rkEftMgr = CEffectManager::Instance();

	if (c_pv3MeshScale)
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		rkEftMgr.CreateEffectInstance(ae.dwEffectIndex, dwEffectID, fParticleScale, c_pv3MeshScale, dwSkillColor, true, bEffectColorMask);
#else
		rkEftMgr.CreateEffectInstance(ae.dwEffectIndex, dwEffectID, fParticleScale, c_pv3MeshScale, true);
#endif
	else
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		rkEftMgr.CreateEffectInstance(ae.dwEffectIndex, dwEffectID, 1.0f, NULL, dwSkillColor, true, bEffectColorMask);
#else
		rkEftMgr.CreateEffectInstance(ae.dwEffectIndex, dwEffectID, 1.0f, NULL, true);
#endif

	if (c_pszBoneName)
	{
		int iBoneIndex;
		if (!FindBoneIndex(dwParentPartIndex, c_pszBoneName, &iBoneIndex))
		{
			ae.iBoneIndex = -1;
			//Tracef("Cannot get Bone Index\n");
			//assert(false && "Cannot get Bone Index");
		}
		else
		{
			ae.iBoneIndex = iBoneIndex;
		}
	}
	else
	{
		ae.iBoneIndex = -1;
	}

	m_AttachingEffectList.push_back(ae);

	return ae.dwEffectIndex;
}

void CActorInstance::RefreshActorInstance()
{
	if (!m_pkCurRaceData)
	{
		TraceError("void CActorInstance::RefreshActorInstance() - m_pkCurRaceData=NULL");
		return;
	}

	// This is Temporary place before making the weapon detection system
	// Setup Collison Detection Data
	m_BodyPointInstanceList.clear();
	//m_AttackingPointInstanceList.clear();
	m_DefendingPointInstanceList.clear();

	// Base
	for (DWORD i = 0; i < m_pkCurRaceData->GetAttachingDataCount(); ++i)
	{
		const NRaceData::TAttachingData * c_pAttachingData;

		if (!m_pkCurRaceData->GetAttachingDataPointer(i, &c_pAttachingData))
			continue;

		switch (c_pAttachingData->dwType)
		{
			case NRaceData::ATTACHING_DATA_TYPE_COLLISION_DATA:
			{
				const NRaceData::TCollisionData * c_pCollisionData = c_pAttachingData->pCollisionData;

				TCollisionPointInstance PointInstance;
				if (NRaceData::COLLISION_TYPE_ATTACKING == c_pCollisionData->iCollisionType)
					continue;

				if (!CreateCollisionInstancePiece(CRaceData::PART_MAIN, c_pAttachingData, &PointInstance))
					continue;

				switch (c_pCollisionData->iCollisionType)
				{
					case NRaceData::COLLISION_TYPE_ATTACKING:
						//m_AttackingPointInstanceList.push_back(PointInstance);
						break;
					case NRaceData::COLLISION_TYPE_DEFENDING:
						m_DefendingPointInstanceList.push_back(PointInstance);
						break;
					case NRaceData::COLLISION_TYPE_BODY:
						m_BodyPointInstanceList.push_back(PointInstance);
						break;
				}
			}
			break;

			case NRaceData::ATTACHING_DATA_TYPE_EFFECT:
				// MUST keep this guard — RefreshActorInstance is called from gear/scale
				// refreshes (RefreshBossScale). Without it, race fire/ice auras stack every
				// call (wiki Razador/Nemere "million effects" + FPS death).
				if (!m_bEffectInitialized)
				{
					// Die clears MSM loop smoke; do not re-attach while shattered stone
					// waits for GC (that was the blue fog lingering 10–15s).
					if (IsStone() && IsDead())
					{
						m_bEffectInitialized = true;
						break;
					}
					if (c_pAttachingData->isAttaching)
					{
						AttachEffectByName(0, c_pAttachingData->strAttachingBoneName.c_str(), c_pAttachingData->pEffectData->strFileName.c_str());
					}
					else
					{
						AttachEffectByName(0, 0, c_pAttachingData->pEffectData->strFileName.c_str());
					}
				}
				break;

			case NRaceData::ATTACHING_DATA_TYPE_OBJECT:
				break;

			default:
				assert(false/*NOT_IMPLEMENTED*/);
				break;
		}
	}

	for (DWORD j = 0; j < CRaceData::PART_MAX_NUM; ++j)
	{
		if (0 == m_adwPartItemID[j])
			continue;

		CItemData * pItemData;
		if (!CItemManager::Instance().GetItemDataPointer(m_adwPartItemID[j], &pItemData))
			return;

		for (DWORD k = 0; k < pItemData->GetAttachingDataCount(); ++k)
		{
			const NRaceData::TAttachingData * c_pAttachingData;

			if (!pItemData->GetAttachingDataPointer(k, &c_pAttachingData))
				continue;

			switch(c_pAttachingData->dwType)
			{
				case NRaceData::ATTACHING_DATA_TYPE_COLLISION_DATA:
					{
						const NRaceData::TCollisionData * c_pCollisionData = c_pAttachingData->pCollisionData;

						// FIXME : ù��° ���ڴ� Part�� ��ȣ��.
						//         Base�� ������ 0�ΰ�? - [levites]
						TCollisionPointInstance PointInstance;
						if (NRaceData::COLLISION_TYPE_ATTACKING == c_pCollisionData->iCollisionType)
							continue;
						if (!CreateCollisionInstancePiece(j, c_pAttachingData, &PointInstance))
							continue;

						switch (c_pCollisionData->iCollisionType)
						{
						case NRaceData::COLLISION_TYPE_ATTACKING:
							//m_AttackingPointInstanceList.push_back(PointInstance);
							break;
						case NRaceData::COLLISION_TYPE_DEFENDING:
							m_DefendingPointInstanceList.push_back(PointInstance);
							break;
						case NRaceData::COLLISION_TYPE_BODY:
							m_BodyPointInstanceList.push_back(PointInstance);
							break;
						}
					}
					break;

				case NRaceData::ATTACHING_DATA_TYPE_EFFECT:
					if (!m_bEffectInitialized)
					{
						DWORD dwCRC;
						StringPath(c_pAttachingData->pEffectData->strFileName);
						dwCRC = GetCaseCRC32(c_pAttachingData->pEffectData->strFileName.c_str(),c_pAttachingData->pEffectData->strFileName.length());

						TAttachingEffect ae;
						ae.iLifeType = EFFECT_LIFE_INFINITE;
						ae.dwEndTime = 0;
						ae.dwModelIndex = j;
						ae.dwEffectIndex = CEffectManager::Instance().GetEmptyIndex();
						ae.isAttaching = TRUE;
						CEffectManager::Instance().CreateEffectInstance(ae.dwEffectIndex, dwCRC, 1.0f, NULL,
#ifdef ENABLE_SKILL_COLOR_SYSTEM
							NULL,
#endif
							true);

						int iBoneIndex;
						if (!FindBoneIndex(j,c_pAttachingData->strAttachingBoneName.c_str(), &iBoneIndex))
						{
							Tracef("Cannot get Bone Index\n");
							assert(false/*Cannot get Bone Index*/);
						}
						Tracef("Creating %p %d %d\n", this, j,k);

						ae.iBoneIndex = iBoneIndex;

						m_AttachingEffectList.push_back(ae);
					}
					break;

				case NRaceData::ATTACHING_DATA_TYPE_OBJECT:
					break;

				default:
					assert(false/*NOT_IMPLEMENTED*/);
					break;
			}
		}
	}

	m_bEffectInitialized = true;
}

void CActorInstance::SetWeaponTraceTexture(const char * szTextureName)
{
	std::vector<CWeaponTrace*>::iterator it;
	for (it = m_WeaponTraceVector.begin(); it != m_WeaponTraceVector.end(); ++it)
	{
		(*it)->SetTexture(szTextureName);
	}
}

void CActorInstance::UseTextureWeaponTrace()
{
	for_each(
			m_WeaponTraceVector.begin(),
			m_WeaponTraceVector.end(),
			std::mem_fn(&CWeaponTrace::UseTexture)
			);
}

void CActorInstance::UseAlphaWeaponTrace()
{
	for_each(
			m_WeaponTraceVector.begin(),
			m_WeaponTraceVector.end(),
			std::mem_fn(&CWeaponTrace::UseAlpha)
			);
}

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
void CActorInstance::SetWeaponTraceColor(DWORD dwColor)
{
	m_dwWeaponTraceColor = dwColor;
	for (std::vector<CWeaponTrace*>::iterator it = m_WeaponTraceVector.begin(); it != m_WeaponTraceVector.end(); ++it)
	{
		if (*it)
			(*it)->SetCustomColor(dwColor);
	}
}
#endif

void CActorInstance::UpdateAttachingInstances()
{
	CEffectManager& rkEftMgr=CEffectManager::Instance();

	// Crowd sash-only LOD: do NOT hide weapon/hair FX. Sash mesh is skipped in render.

#if defined(ENABLE_EFFECT_RENDER_CAP) || defined(ENABLE_FIX_MOBS_LAG)
	// Distant mob/NPC: skip attaching matrix refresh (FX often render-capped).
	// Stones with FX shown: always refresh — zoomed camera eye made 3500 cull hide auras.
	// Queue metin / SkipLod previews: always update.
	if (!IsMainInstance() && !m_AttachingEffectList.empty()
		&& !GetSkipLod()
		&& (IsStone() || IsEnemy() || IsNPC())
		&& !(IsStone() && GetQueueElement() == 1)
		&& !(IsStone() && GetEffectStatus()))
	{
		CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
		if (pCamera)
		{
			const Vector3& eye = pCamera->GetEye();
			const float dx = m_x - eye.x;
			const float dy = m_y - eye.y;
			const float dz = m_z - eye.z;
			const float distSq = dx * dx + dy * dy + dz * dz;
#ifndef METIN_FX_ATTACH_UPDATE_DIST
#define METIN_FX_ATTACH_UPDATE_DIST 14000.0f
#endif
			const float fCull = IsStone() ? METIN_FX_ATTACH_UPDATE_DIST : 3500.0f;
			if (distSq > fCull * fCull)
				return;
		}
	}
#endif

	std::list<TAttachingEffect>::iterator it;
	DWORD dwCurrentTime = CTimer::Instance().GetCurrentMillisecond();
	for (it = m_AttachingEffectList.begin(); it!= m_AttachingEffectList.end();)
	{
		if (EFFECT_LIFE_WITH_MOTION == it->iLifeType)
		{
			++it;
			continue;
		}

		// v85: ONE map lookup per attached effect. Was IsAliveEffect + Select +
		// GetEffectInstance = 3 std::map finds on a ~1.3k-node map for every
		// attached FX every frame (PvP: ~850 FX -> ~2.5k finds, the bulk of the
		// serial transform tail). Same checks, same order, same writes.
		CEffectInstance* pEft = nullptr;
		const bool bAlive = (EFFECT_LIFE_NORMAL == it->iLifeType && it->dwEndTime < dwCurrentTime)
			? false
			: (rkEftMgr.GetEffectInstance(it->dwEffectIndex, &pEft) && pEft && pEft->isAlive());
		if (!bAlive)
		{
			rkEftMgr.DestroyEffectInstance(it->dwEffectIndex);
			it = m_AttachingEffectList.erase(it);
		}
		else
		{
			if (it->isAttaching)
			{
				if (it->iBoneIndex == -1)
				{
					Matrix matTransform;
					matTransform = it->matTranslation;
					matTransform *= m_worldMatrix;
					pEft->SetGlobalMatrix(matTransform);
				}
				else
				{
					Matrix * pBoneMat;
					if (GetBoneMatrix(it->dwModelIndex, it->iBoneIndex, &pBoneMat))
					{
						Matrix matTransform;
						matTransform = *pBoneMat;
						matTransform *= it->matTranslation;
						matTransform *= m_worldMatrix;
						pEft->SetGlobalMatrix(matTransform);
					}
				}

				// UI render-target previews (SkipLod) sit at world origin — mark FX so
				// the world EffectManager skip-culls them, then simulate here after bones.
				// Also keep updating if already wiki-flagged (SkipLod can drop after
				// ChangeArmor/SetRace until PreparePreviewModel runs again).
				{
					const bool bPreviewOwned = GetSkipLod()
						|| pEft->IsIgnoreFrustum()
#ifdef ENABLE_WIKI
						|| pEft->IsWikiIgnoreFrustum()
#endif
						;
					if (bPreviewOwned)
					{
						pEft->SetIgnoreFrustum(true);
#ifdef ENABLE_WIKI
						pEft->SetWikiIgnoreFrustum(true);
#endif
						pEft->Show();
						pEft->SetActive();
						pEft->Update();
					}
				}
			}

			++it;
		}
	}
}

void CActorInstance::ShowAllAttachingEffect()
{
	std::list<TAttachingEffect>::iterator it;
	for(it = m_AttachingEffectList.begin(); it!= m_AttachingEffectList.end();++it)
	{
		CEffectManager::Instance().SelectEffectInstance(it->dwEffectIndex);
		CEffectManager::Instance().ShowEffect();
#ifdef __ENABLE_STEALTH_FIX__
		CEffectManager::Instance().ReleaseAlwaysHidden();
#endif
	}
}

void CActorInstance::HideAllAttachingEffect()
{
	std::list<TAttachingEffect>::iterator it;
	for(it = m_AttachingEffectList.begin(); it!= m_AttachingEffectList.end();++it)
	{
		CEffectManager::Instance().SelectEffectInstance(it->dwEffectIndex);
		CEffectManager::Instance().HideEffect();
#ifdef __ENABLE_STEALTH_FIX__
		CEffectManager::Instance().ApplyAlwaysHidden();
#endif
	}
}

void CActorInstance::__ClearAttachingEffect()
{
	m_bEffectInitialized = false;

	std::list<TAttachingEffect>::iterator it;
	for(it = m_AttachingEffectList.begin(); it!= m_AttachingEffectList.end();++it)
	{
		CEffectManager::Instance().DestroyEffectInstance(it->dwEffectIndex);
	}
	m_AttachingEffectList.clear();
	m_vecStoneMotionEftIDs.clear();
	m_dwStoneMotEvtKey = 0;
	m_uStoneMotEvtFiredMask = 0;
}

void CActorInstance::__TrackStoneMotionEffect(DWORD dwEffectIndex)
{
	m_vecStoneMotionEftIDs.push_back(dwEffectIndex);
}

void CActorInstance::__ClearStoneMotionEffects()
{
	for (size_t i = 0; i < m_vecStoneMotionEftIDs.size(); ++i)
		DettachEffect(m_vecStoneMotionEftIDs[i]);
	m_vecStoneMotionEftIDs.clear();
	m_dwStoneMotEvtKey = 0;
	m_uStoneMotEvtFiredMask = 0;
}
#ifdef ENABLE_SASH_SYSTEM
#ifdef ENABLE_OBJ_SCALLING
void CActorInstance::AttachSash(CItemData * pItemData, float fSpecular, float fScaleX, float fScaleY, float fScaleZ, float fPosX, float fPosY, float fPosZ)
#else
void CActorInstance::AttachSash(CItemData * pItemData, float fSpecular)
#endif
{
	const bool bHasSashLOD =
		CheckModelInstanceIndex(CRaceData::PART_MAIN) &&
		CheckModelInstanceIndex(CRaceData::PART_SASH);

	// Always detach previous sash (unequip + swap) so pamblica/ribbon cannot stick.
	if (bHasSashLOD)
		DetachModelInstance(CRaceData::PART_MAIN, *this, CRaceData::PART_SASH);

#ifdef ENABLE_OBJ_SCALLING
	ClearPartTransform(CRaceData::PART_SASH);
	m_bHasPartScale[CRaceData::PART_SASH] = false;
	m_bHasPartPosition[CRaceData::PART_SASH] = false;
	m_v3PartScale[CRaceData::PART_SASH] = Vector3(1.0f, 1.0f, 1.0f);
	m_v3PartPosition[CRaceData::PART_SASH] = Vector3(0.0f, 0.0f, 0.0f);
	// item_scale.txt uses SetScale + SetScalePosition → m_TransformMatrix (LeNnT).
	SetScale(1.0f, 1.0f, 1.0f, true);
	SetScalePosition(0.0f, 0.0f, 0.0f);
#endif
	m_adwPartItemID[CRaceData::PART_SASH] = 0;

	RegisterModelThing(CRaceData::PART_SASH, NULL);
	SetModelInstance(CRaceData::PART_SASH, CRaceData::PART_SASH, 0);

	if (!pItemData)
	{
		RefreshActorInstance();
		return;
	}

	m_adwPartItemID[CRaceData::PART_SASH] = pItemData->GetIndex();

	RegisterModelThing(CRaceData::PART_SASH, pItemData->GetModelThing());
	SetModelInstance(CRaceData::PART_SASH, CRaceData::PART_SASH, 0);
	AttachModelInstance(CRaceData::PART_MAIN, "Bip01 Spine2", CRaceData::PART_SASH);
	// Rebuild frustum sphere so long ribbons are not camera-clipped.
	m_fRadius = -1.0f;

	if (fSpecular > 0.0f)
	{
		// Calm scroll — live sphere + Spine2 attach normals strobed chrome in Game.
		SMaterialData kMaterialData;
		kMaterialData.pImage = NULL;
		kMaterialData.isSpecularEnable = TRUE;
		kMaterialData.fSpecularPower = fSpecular;
		kMaterialData.bSphereMapIndex = 0;
		kMaterialData.bCalmSpecular = 1;
		SetMaterialData(CRaceData::PART_SASH, NULL, kMaterialData);
	}

	CGrannyLODController* lodInst = m_LODControllerVector[CRaceData::PART_SASH];
	if (lodInst)
	{
		// SoftLOD: stamp every MI — live-only left dormant LODs cascade-receiving.
		lodInst->SetSashMountPoseFixAll(true);
		if (CGrannyModelInstance* modelInst = lodInst->GetModelInstance())
		{
			// Rider-on-saddle: Spine2 includes the saddle. Without this the
			// arch is sampled above the head. Foot (no grandparent) is unchanged.
			CGraphicThing* pItemGraphicThing = pItemData->GetModelThing();
			if (pItemGraphicThing)
			{
				if (std::shared_ptr<CGrannyMotion> pItemMotion = pItemGraphicThing->GetMotionPointer(0))
					modelInst->SetMotionPointer(pItemMotion);
			}
		}
	}

#ifdef ENABLE_OBJ_SCALLING
	// Same path as locale item_scale.txt / LeNnT: ScaleMatrix + ScalePosition → Transform().
	SetScale(fScaleX, fScaleY, fScaleZ, true);
	SetScalePosition(fPosX, fPosY, fPosZ);
#endif
}
#endif

#ifdef ENABLE_OBJ_SCALLING
void CActorInstance::SetPartScale(DWORD dwPart, float fX, float fY, float fZ)
{
	if (dwPart >= CRaceData::PART_MAX_NUM)
		return;

	m_v3PartScale[dwPart].x = fX;
	m_v3PartScale[dwPart].y = fY;
	m_v3PartScale[dwPart].z = fZ;
	m_bHasPartScale[dwPart] = true;
}

void CActorInstance::SetPartScalePosition(DWORD dwPart, float fX, float fY, float fZ)
{
	if (dwPart >= CRaceData::PART_MAX_NUM)
		return;

	m_v3PartPosition[dwPart].x = fX;
	m_v3PartPosition[dwPart].y = fY;
	m_v3PartPosition[dwPart].z = fZ;
	m_bHasPartPosition[dwPart] = true;
}

bool CActorInstance::GetPartTransformMatrix(DWORD dwPart, Matrix* pMatrix)
{
	if (dwPart >= CRaceData::PART_MAX_NUM || !pMatrix)
		return false;

	if (!m_bHasPartScale[dwPart] && !m_bHasPartPosition[dwPart])
		return false;

	Matrix matScale, matPos;
	MatrixIdentity(&matScale);
	MatrixIdentity(&matPos);

	if (m_bHasPartScale[dwPart])
		MatrixScaling(&matScale, m_v3PartScale[dwPart].x, m_v3PartScale[dwPart].y, m_v3PartScale[dwPart].z);

	if (m_bHasPartPosition[dwPart])
		MatrixTranslation(&matPos, m_v3PartPosition[dwPart].x, m_v3PartPosition[dwPart].y, m_v3PartPosition[dwPart].z);

	// Scale then offset (item_scale.txt): offsets must NOT be scaled with the mesh.
	MatrixMultiply(pMatrix, &matScale, &matPos);
	return true;
}
#endif

void CActorInstance::RenderAllAttachingEffect()
{
	for (const auto& it : m_AttachingEffectList)
		CEffectManager::Instance().RenderOne(it.dwEffectIndex);
}

static bool __EffectPathContainsInsensitive(const char* c_szPath, const char* c_szNeedle)
{
	if (!c_szPath || !c_szNeedle || !c_szNeedle[0])
		return false;

	char szPath[512];
	char szNeedle[128];
	strncpy(szPath, c_szPath, sizeof(szPath) - 1);
	szPath[sizeof(szPath) - 1] = 0;
	strncpy(szNeedle, c_szNeedle, sizeof(szNeedle) - 1);
	szNeedle[sizeof(szNeedle) - 1] = 0;

	for (char* p = szPath; *p; ++p)
		*p = (char)tolower((unsigned char)*p);
	for (char* p = szNeedle; *p; ++p)
		*p = (char)tolower((unsigned char)*p);

	return strstr(szPath, szNeedle) != NULL;
}

int CActorInstance::DetachAttachingEffectsMatching(const char* c_szNeedle)
{
	if (!c_szNeedle || !c_szNeedle[0])
		return 0;

	int iRemoved = 0;
	for (std::list<TAttachingEffect>::iterator it = m_AttachingEffectList.begin();
		it != m_AttachingEffectList.end();)
	{
		const char* szFile = CEffectManager::Instance().GetEffectInstanceFileName(it->dwEffectIndex);
		if (__EffectPathContainsInsensitive(szFile, c_szNeedle))
		{
			CEffectManager::Instance().DestroyEffectInstance(it->dwEffectIndex);
			it = m_AttachingEffectList.erase(it);
			++iRemoved;
		}
		else
		{
			++it;
		}
	}
	return iRemoved;
}

#ifdef ENABLE_GRAPHIC_ON_OFF
void CActorInstance::ShowAllAttachingEffectEx()
{
	std::list<TAttachingEffect>::iterator it;
	for (it = m_AttachingEffectList.begin(); it != m_AttachingEffectList.end(); ++it)
		CEffectManager::Instance().ActiveEffectInstance(it->dwEffectIndex);
	SetEffectStatus(true);

}
void CActorInstance::HideAllAttachingEffectEx()
{
	std::list<TAttachingEffect>::iterator it;
	for (it = m_AttachingEffectList.begin(); it != m_AttachingEffectList.end(); ++it)
		CEffectManager::Instance().DeactiveEffectInstance(it->dwEffectIndex);
	SetEffectStatus(false);
}
#endif

#if defined(ENABLE_WIKI) || defined(INSIDE_RENDER)
void CActorInstance::RenderAllAttachingEffectWiki()
{
	for (const auto& it : m_AttachingEffectList)
		CEffectManager::Instance().RenderOneWiki(it.dwEffectIndex);
}
#endif
