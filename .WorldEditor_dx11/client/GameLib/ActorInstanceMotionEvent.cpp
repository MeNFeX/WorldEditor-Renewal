#include "StdAfx.h"
#include "../EffectLib/EffectManager.h"
#include "../AudioLib/SoundManager.h"

#include "ActorInstance.h"
#include "FlyingObjectManager.h"
#include "FlyingInstance.h"
#include "GameEventManager.h"

#include "FlyHandler.h"
#include "GameLibDefines.h"

void CActorInstance::MotionEventProcess()
{
	if (!m_pkCurRaceMotionData)
		return;

	// Fire each keyframe's events once per visit of that keyframe (see header).
	// A loop wrap or a motion change always yields a different (frame, key, data).
	if (m_kCurMotNode.dwcurFrame == m_dwMotEvtLastFrame
		&& m_kCurMotNode.dwMotionKey == m_dwMotEvtLastKey
		&& (const void*)m_pkCurRaceMotionData == m_pMotEvtLastData)
		return;
	m_dwMotEvtLastFrame = m_kCurMotNode.dwcurFrame;
	m_dwMotEvtLastKey = m_kCurMotNode.dwMotionKey;
	m_pMotEvtLastData = (const void*)m_pkCurRaceMotionData;

	for (DWORD i = 0; i < m_pkCurRaceMotionData->GetMotionEventDataCount(); ++i)
	{
		const CRaceMotionData::TMotionEventData* c_pData;
		if (!m_pkCurRaceMotionData->GetMotionEventDataPointer(i, &c_pData))
			continue;

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		if (m_kCurMotNode.uSkill == 0)
			MotionEventProcess(m_kCurMotNode.dwcurFrame, i, c_pData, GetSkillColorByEffectID(m_kCurMotNode.dwMotionKey));
		else
			MotionEventProcess(m_kCurMotNode.dwcurFrame, i, c_pData, m_dwSkillColor[m_kCurMotNode.uSkill]);
#else
		MotionEventProcess(m_kCurMotNode.dwcurFrame, i, c_pData);
#endif
	}
}

void CActorInstance::SoundEventProcess(BOOL bCheckFrequency)
{
	if (!m_pkCurRaceMotionData)
		return;

	CSoundManager& rkSndMgr=CSoundManager::Instance();
	const NSound::TSoundInstanceVector* c_pkVct_kSndInst=m_pkCurRaceMotionData->GetSoundInstanceVectorPointer();
	rkSndMgr.UpdateSoundInstance(m_x, m_y, m_z, m_kCurMotNode.dwcurFrame, c_pkVct_kSndInst, bCheckFrequency);
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CActorInstance::MotionEventProcess(DWORD dwcurFrame, int iIndex, const CRaceMotionData::TMotionEventData* c_pData, DWORD* dwSkillColor)
#else
void CActorInstance::MotionEventProcess(DWORD dwcurFrame, int iIndex, const CRaceMotionData::TMotionEventData* c_pData)
#endif
{
	if (c_pData->dwFrame != dwcurFrame)
		return;

	// Metin SPAWN hitch/half-rate can re-visit the same keyframe index after a
	// motion-key refresh; fire each MSE index once per motion session only.
	if (IsStone() && iIndex >= 0 && iIndex < 64)
	{
		if (m_kCurMotNode.dwMotionKey != m_dwStoneMotEvtKey)
		{
			m_dwStoneMotEvtKey = m_kCurMotNode.dwMotionKey;
			m_uStoneMotEvtFiredMask = 0;
		}
		const uint64_t bit = (uint64_t)1 << iIndex;
		if (m_uStoneMotEvtFiredMask & bit)
			return;
		m_uStoneMotEvtFiredMask |= bit;
	}

	switch (c_pData->iType)
	{
	case CRaceMotionData::MOTION_EVENT_TYPE_EFFECT:
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		ProcessMotionEventEffectEvent(c_pData, dwSkillColor);
#else
		ProcessMotionEventEffectEvent(c_pData);
#endif
		break;

	case CRaceMotionData::MOTION_EVENT_TYPE_EFFECT_TO_TARGET:
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		ProcessMotionEventEffectToTargetEvent(c_pData, dwSkillColor);
#else
		ProcessMotionEventEffectToTargetEvent(c_pData);
#endif
		break;

	case CRaceMotionData::MOTION_EVENT_TYPE_SCREEN_WAVING:
		CGameEventManager::Instance().ProcessEventScreenWaving(this, (const CRaceMotionData::TScreenWavingEventData*)c_pData);
		break;

	case CRaceMotionData::MOTION_EVENT_TYPE_SPECIAL_ATTACKING:
		ProcessMotionEventSpecialAttacking(iIndex, c_pData);
		break;

	case CRaceMotionData::MOTION_EVENT_TYPE_SOUND:
		ProcessMotionEventSound(c_pData);
		break;

	case CRaceMotionData::MOTION_EVENT_TYPE_FLY:
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		ProcessMotionEventFly(c_pData, dwSkillColor);
#else
		ProcessMotionEventFly(c_pData);
#endif
		break;

	case CRaceMotionData::MOTION_EVENT_TYPE_CHARACTER_SHOW:
		__ShowEvent();
		break;

	case CRaceMotionData::MOTION_EVENT_TYPE_CHARACTER_HIDE:
		__HideEvent();
		break;

	case CRaceMotionData::MOTION_EVENT_TYPE_WARP:
#ifndef WORLD_EDITOR
		ProcessMotionEventWarp(c_pData);
#endif
		break;
	}
}

void CActorInstance::__ShowEvent()
{
	m_isHiding = FALSE;
	// Spawn/mount grace is over — allow later HIDE (die/warp) again.
	m_bSuppressMotionHide = FALSE;
	RestoreRenderMode();
	SetAlphaValue(1.0f);
}

void CActorInstance::__HideEvent()
{
	// Mount/dismount / Create arms SuppressMotionHide so WAIT/SPAWN HIDE does not
	// zero alpha for minutes until SHOW (names float, meshes gone).
	if (m_bSuppressMotionHide)
		return;

	m_isHiding = TRUE;
	SetBlendRenderMode();
	SetAlphaValue(0.0f);
}

BOOL CActorInstance::__IsHiding()
{
	return m_isHiding;
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CActorInstance::ProcessMotionEventEffectEvent(const CRaceMotionData::TMotionEventData* c_pData, DWORD* dwSkillColor)
#else
void CActorInstance::ProcessMotionEventEffectEvent(const CRaceMotionData::TMotionEventData* c_pData)
#endif
{
	if (CRaceMotionData::MOTION_EVENT_TYPE_EFFECT != c_pData->iType)
		return;

	const CRaceMotionData::TMotionEffectEventData* c_pEffectData = (const CRaceMotionData::TMotionEffectEventData*)c_pData;

	// Stones: always AttachEffectByID + track. Independent CreateEffect orphans
	// dust/fire for 10–15s after Die; following Attach INFINITE stacks/loops
	// SPAWN fire until the particle dies. __ClearMotion destroys tracked IDs.
	if (IsStone())
	{
		const char* c_szBone = NULL;
		if (c_pEffectData->isAttaching && !c_pEffectData->strAttachingBoneName.empty())
			c_szBone = c_pEffectData->strAttachingBoneName.c_str();
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		const DWORD dwEID = AttachEffectByID(0, c_szBone, c_pEffectData->dwEffectIndex,
			&c_pEffectData->v3EffectPosition, 1.0f, NULL, dwSkillColor);
#else
		const DWORD dwEID = AttachEffectByID(0, c_szBone, c_pEffectData->dwEffectIndex,
			&c_pEffectData->v3EffectPosition);
#endif
		__TrackStoneMotionEffect(dwEID);
		// Blow/shatter MSE was INFINITE until GC Destroy (10–15s blue fog after
		// multi-metin kills). Cap life to the shatter window.
#ifndef METIN_MOTION_FX_LIFE_MS
#define METIN_MOTION_FX_LIFE_MS 2500u
#endif
		{
			std::list<TAttachingEffect>::reverse_iterator it = m_AttachingEffectList.rbegin();
			for (; it != m_AttachingEffectList.rend(); ++it)
			{
				if (it->dwEffectIndex != dwEID)
					continue;
				it->iLifeType = EFFECT_LIFE_NORMAL;
				it->dwEndTime = CTimer::Instance().GetCurrentMillisecond() + METIN_MOTION_FX_LIFE_MS;
				break;
			}
		}
		return;
	}

	if (c_pEffectData->isIndependent)
	{
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		int iIndex = CEffectManager::Instance().CreateEffect(c_pEffectData->dwEffectIndex, Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 0.0f), 1.0f, dwSkillColor);
#else
		int iIndex = CEffectManager::Instance().CreateEffect(c_pEffectData->dwEffectIndex, Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 0.0f));
#endif

		Matrix matLocalPosition;
		MatrixTranslation(&matLocalPosition, c_pEffectData->v3EffectPosition.x, c_pEffectData->v3EffectPosition.y, c_pEffectData->v3EffectPosition.z);

		Matrix matWorld;
		matWorld = matLocalPosition;
		matWorld *= m_worldMatrix;

		CEffectManager::Instance().SelectEffectInstance(iIndex);
		CEffectManager::Instance().SetEffectInstanceGlobalMatrix(matWorld);
		return;
	}

	// Mobs re-fire their body FX on every motion loop / hit / attack restart.
	// AttachEffectByID always added a NEW instance. ghost_fx_probe: one idle
	// Flame Ghost reached 184 live fire_ghost_body instances (em=0): attached FX
	// off-screen / beyond the 3.5k attach-update cull are never simulated, so
	// they never age out; walking into view started all of them at once ->
	// giant additive fire ball. Combat restarts stacked the same way.
	// Mobs keep ONE instance per (MSE, bone, offset): reuse it and rewind its
	// one-shot emitters. Players keep the original stacking.
	auto __ReuseMobMotionEffect = [this](const CRaceMotionData::TMotionEffectEventData* pEff, bool bUseBone) -> bool
	{
#if ENABLE_ATTACHED_FX_SIM_SHARE
		if (IsPC())
			return false;
		int iBone = -1;
		if (bUseBone && !pEff->strAttachingBoneName.empty())
		{
			int iFound;
			if (FindBoneIndex(0, pEff->strAttachingBoneName.c_str(), &iFound))
				iBone = iFound;
		}
		CEffectManager& rkEftMgr = CEffectManager::Instance();
		const Vector3& v3Ofs = pEff->v3EffectPosition;
		for (std::list<TAttachingEffect>::iterator it = m_AttachingEffectList.begin();
			it != m_AttachingEffectList.end(); ++it)
		{
			if (it->iLifeType != EFFECT_LIFE_INFINITE || !it->isAttaching
				|| it->dwModelIndex != 0 || it->iBoneIndex != iBone)
				continue;
			if (it->matTranslation._41 != v3Ofs.x || it->matTranslation._42 != v3Ofs.y
				|| it->matTranslation._43 != v3Ofs.z)
				continue;
			CEffectInstance* pEft = nullptr;
			if (!rkEftMgr.GetEffectInstance(it->dwEffectIndex, &pEft) || !pEft)
				continue;
			if (pEft->GetEffectDataCRC() != pEff->dwEffectIndex || !pEft->isAlive())
				continue;
			pEft->RestartOneShotEmitters();
			return true;
		}
#else
		(void)pEff; (void)bUseBone;
#endif
		return false;
	};

	if (c_pEffectData->isAttaching)
	{
		if (c_pEffectData->isFollowing)
		{
			if (__ReuseMobMotionEffect(c_pEffectData, true))
				return;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			AttachEffectByID(0,
				c_pEffectData->strAttachingBoneName.c_str(),
				c_pEffectData->dwEffectIndex,
				&c_pEffectData->v3EffectPosition,
				1.0f, NULL, dwSkillColor);
#else
			AttachEffectByID(0,
				c_pEffectData->strAttachingBoneName.c_str(),
				c_pEffectData->dwEffectIndex,
				&c_pEffectData->v3EffectPosition);
#endif
		}
		else
		{
			int iBoneIndex;
			DWORD dwPartIndex = 0;
			if (FindBoneIndex(dwPartIndex, c_pEffectData->strAttachingBoneName.c_str(), &iBoneIndex))
			{
				Matrix* pBoneMat;
				GetBoneMatrix(dwPartIndex, iBoneIndex, &pBoneMat);

				Matrix matLocalPosition;
				MatrixTranslation(&matLocalPosition, c_pEffectData->v3EffectPosition.x, c_pEffectData->v3EffectPosition.y, c_pEffectData->v3EffectPosition.z);

				/////////////////////////////////////////////////////////////////////
				Matrix matWorld;
				matWorld = *pBoneMat;
				matWorld *= matLocalPosition;
				matWorld *= m_worldMatrix;
				/////////////////////////////////////////////////////////////////////

#ifdef ENABLE_SKILL_COLOR_SYSTEM
				int iIndex = CEffectManager::Instance().CreateEffect(
					c_pEffectData->dwEffectIndex,
					c_pEffectData->v3EffectPosition,
					Vector3(0.0f, 0.0f, 0.0f),
					1.0f,
					dwSkillColor);
#else
				int iIndex = CEffectManager::Instance().CreateEffect(c_pEffectData->dwEffectIndex,
					c_pEffectData->v3EffectPosition,
					Vector3(0.0f, 0.0f, 0.0f));
#endif
				CEffectManager::Instance().SelectEffectInstance(iIndex);
				CEffectManager::Instance().SetEffectInstanceGlobalMatrix(matWorld);
			}
		}
	}
	else
	{
		if (__ReuseMobMotionEffect(c_pEffectData, false))
			return;
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		AttachEffectByID(0, NULL, c_pEffectData->dwEffectIndex, &c_pEffectData->v3EffectPosition, 1.0f, NULL, dwSkillColor);
#else
		AttachEffectByID(0, NULL, c_pEffectData->dwEffectIndex, &c_pEffectData->v3EffectPosition);
#endif
	}
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CActorInstance::ProcessMotionEventEffectToTargetEvent(const CRaceMotionData::TMotionEventData* c_pData, DWORD* dwSkillColor)
#else
void CActorInstance::ProcessMotionEventEffectToTargetEvent(const CRaceMotionData::TMotionEventData* c_pData)
#endif
{
	if (CRaceMotionData::MOTION_EVENT_TYPE_EFFECT_TO_TARGET != c_pData->iType)
		return;

	const CRaceMotionData::TMotionEffectToTargetEventData* c_pEffectToTargetData = (const CRaceMotionData::TMotionEffectToTargetEventData*)c_pData;

	if (c_pEffectToTargetData->isFishingEffect)
	{
		CEffectManager& rkEftMgr = CEffectManager::Instance();

		if (-1 != m_iFishingEffectID)
		{
			rkEftMgr.DeactiveEffectInstance(m_iFishingEffectID);
		}

		m_iFishingEffectID = rkEftMgr.CreateEffect(c_pEffectToTargetData->dwEffectIndex, m_v3FishingPosition, Vector3(0.0f, 0.0f, 0.0f));
	}
	else
	{
		if (!m_kFlyTarget.IsValidTarget())
		{
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			// In preview (fara tinta), ataseaza efectul pe propriul model ca sa se vada culoarea.
			if (m_bSkillPreviewMode)
			{
				Vector3 v3Position(c_pEffectToTargetData->v3EffectPosition.x,
					c_pEffectToTargetData->v3EffectPosition.y,
					c_pEffectToTargetData->v3EffectPosition.z);
				AttachEffectByID(0, NULL, c_pEffectToTargetData->dwEffectIndex, &v3Position, 1.0f, NULL, dwSkillColor);
			}
#endif
			return;
		}

		if (c_pEffectToTargetData->isFollowing && IsFlyTargetObject())
		{
			CActorInstance* pTargetInstance = (CActorInstance*)m_kFlyTarget.GetFlyTarget();
			Vector3 v3Position(c_pEffectToTargetData->v3EffectPosition.x,
				c_pEffectToTargetData->v3EffectPosition.y,
				c_pEffectToTargetData->v3EffectPosition.z);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			pTargetInstance->AttachEffectByID(0, NULL, c_pEffectToTargetData->dwEffectIndex, &v3Position, 1.0f, NULL, dwSkillColor);
#else
			pTargetInstance->AttachEffectByID(0, NULL, c_pEffectToTargetData->dwEffectIndex, &v3Position);
#endif
		}
		else
		{
			const Vector3& c_rv3FlyTarget = m_kFlyTarget.GetFlyTargetPosition();
			Vector3 v3Position(c_rv3FlyTarget.x + c_pEffectToTargetData->v3EffectPosition.x,
				c_rv3FlyTarget.y + c_pEffectToTargetData->v3EffectPosition.y,
				c_rv3FlyTarget.z + c_pEffectToTargetData->v3EffectPosition.z);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			CEffectManager::Instance().CreateEffect(c_pEffectToTargetData->dwEffectIndex, v3Position, Vector3(0.0f, 0.0f, 0.0f), 1.0f, dwSkillColor);
#else
			CEffectManager::Instance().CreateEffect(c_pEffectToTargetData->dwEffectIndex, v3Position, Vector3(0.0f, 0.0f, 0.0f));
#endif
		}
	}
}

void CActorInstance::ProcessMotionEventSpecialAttacking(int iMotionEventIndex, const CRaceMotionData::TMotionEventData * c_pData)
{
	if (CRaceMotionData::MOTION_EVENT_TYPE_SPECIAL_ATTACKING != c_pData->iType)
		return;

	const CRaceMotionData::TMotionAttackingEventData * c_pAttackingData = (const CRaceMotionData::TMotionAttackingEventData *)c_pData;

	float fRadian = ToRadian(270.0f + 360.0f - GetRotation());
	m_kSplashArea.isEnableHitProcess=c_pAttackingData->isEnableHitProcess;
	m_kSplashArea.uSkill=m_kCurMotNode.uSkill;
	m_kSplashArea.MotionKey = m_kCurMotNode.dwMotionKey;
	m_kSplashArea.fDisappearingTime = GetLocalTime() + c_pAttackingData->fDurationTime;
	m_kSplashArea.c_pAttackingEvent = c_pAttackingData;
	m_kSplashArea.HittedInstanceMap.clear();

	m_kSplashArea.SphereInstanceVector.clear();
	m_kSplashArea.SphereInstanceVector.resize(c_pAttackingData->CollisionData.SphereDataVector.size());
	for (DWORD i = 0; i < c_pAttackingData->CollisionData.SphereDataVector.size(); ++i)
	{
		const TSphereData & c_rSphereData = c_pAttackingData->CollisionData.SphereDataVector[i].GetAttribute();
		CDynamicSphereInstance & rSphereInstance = m_kSplashArea.SphereInstanceVector[i];

		rSphereInstance.fRadius = c_rSphereData.fRadius;
		//rSphereInstance.v3Advance = Vector3(0.0f, 0.0f, 0.0f);

		rSphereInstance.v3Position.x = m_x + c_rSphereData.v3Position.x*sinf(fRadian) + c_rSphereData.v3Position.y*cosf(fRadian);
		rSphereInstance.v3Position.y = m_y + c_rSphereData.v3Position.x*cosf(fRadian) - c_rSphereData.v3Position.y*sinf(fRadian);
		rSphereInstance.v3Position.z = m_z + c_rSphereData.v3Position.z;
		rSphereInstance.v3LastPosition = rSphereInstance.v3Position;
	}
}

void CActorInstance::ProcessMotionEventSound(const CRaceMotionData::TMotionEventData * c_pData)
{
	if (CRaceMotionData::MOTION_EVENT_TYPE_SOUND != c_pData->iType)
		return;

	const CRaceMotionData::TMotionSoundEventData * c_pSoundData = (const CRaceMotionData::TMotionSoundEventData *)c_pData;

	Tracenf("PLAY SOUND: %s", c_pSoundData->strSoundFileName.c_str());
	CSoundManager::Instance().PlaySound3D(m_x, m_y, m_z, c_pSoundData->strSoundFileName.c_str());
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CActorInstance::ProcessMotionEventFly(const CRaceMotionData::TMotionEventData* c_pData, DWORD* dwSkillColor)
#else
void CActorInstance::ProcessMotionEventFly(const CRaceMotionData::TMotionEventData* c_pData)
#endif
{
	if (CRaceMotionData::MOTION_EVENT_TYPE_FLY != c_pData->iType)
		return;

	const CRaceMotionData::TMotionFlyEventData * c_pFlyData = (const CRaceMotionData::TMotionFlyEventData *)c_pData;

	if (m_kFlyTarget.IsValidTarget())
	{
		CFlyingManager & rfm = CFlyingManager::Instance();

		Vector3 v3Start(c_pFlyData->v3FlyPosition);
		v3Start += m_v3Position;

		if (c_pFlyData->isAttaching)
		{
			Matrix * pBoneMat;
			int iBoneIndex;
			DWORD dwPartIndex = 0;

			if (FindBoneIndex(dwPartIndex, c_pFlyData->strAttachingBoneName.c_str(), &iBoneIndex))
			if (GetBoneMatrix(dwPartIndex,iBoneIndex,&pBoneMat))
			{
				v3Start.x += pBoneMat->_41;
				v3Start.y += pBoneMat->_42;
				v3Start.z += pBoneMat->_43;
			}
		}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		CFlyingInstance* pInstance = rfm.CreateFlyingInstanceFlyTarget(c_pFlyData->dwFlyIndex, v3Start, m_kFlyTarget, true, dwSkillColor);
#else
		CFlyingInstance* pInstance = rfm.CreateFlyingInstanceFlyTarget(c_pFlyData->dwFlyIndex, v3Start, m_kFlyTarget, true);
#endif
		if (pInstance)
		{
			pInstance->SetEventHandler(m_pFlyEventHandler);
			pInstance->SetOwner(this);
			pInstance->SetSkillIndex(m_kCurMotNode.uSkill);
		}

		if (m_pFlyEventHandler)
		{
			m_pFlyEventHandler->OnShoot(m_kCurMotNode.uSkill);
		}
	}
	else
	{
		//TraceError("ActorInstance::ProcessMotionEventFly No Target");
	}
}

void CActorInstance::ProcessMotionEventWarp(const CRaceMotionData::TMotionEventData * c_pData)
{
	if (CRaceMotionData::MOTION_EVENT_TYPE_WARP != c_pData->iType)
		return;

	// FIXME : TMotionWarpEventData�� �� ���� - [levites]
	static const float sc_fDistanceFromTarget = 270.0f;

	if (m_kFlyTarget.IsValidTarget())
	{
		Vector3 v3MainPosition(m_x, m_y, m_z);
		const Vector3 & c_rv3TargetPosition = __GetFlyTargetPosition();

		Vector3 v3Distance = c_rv3TargetPosition - v3MainPosition;
		Vec3Normalize(&v3Distance, &v3Distance);
		TPixelPosition DestPixelPosition = c_rv3TargetPosition - (v3Distance * sc_fDistanceFromTarget);

		// 2004.07.05.myevan.�ý�ź�� �ʿ� ���̴� �����ذ�. ��ǥ��ġ�� �̵� ���ϴ� ���� ��� �̵����� �ʴ´�
		IBackground& rkBG=GetBackground();
		if (!rkBG.IsBlock(DestPixelPosition.x, -DestPixelPosition.y))
			SetPixelPosition(DestPixelPosition);

		LookAt(c_rv3TargetPosition.x, c_rv3TargetPosition.y);

		__OnWarp();
	}
	else
	{
		//TraceError("ActorInstance::ProcessMotionEventFly No Target");
	}
}

#ifdef ENABLE_WOLFMAN_CHARACTER
void CActorInstance::ProcessMotionEventUnk11(DWORD dwcurFrame, int iIndex, const CRaceMotionData::TMotionEventData * c_pData) // AniSpeed ON
{
	if (CRaceMotionData::MOTION_EVENT_TYPE_UNK11 != c_pData->iType)
		return;

	const CRaceMotionData::TMotionUnk11EventData * c_pUnk11TargetData = (const CRaceMotionData::TMotionUnk11EventData *)c_pData;

	// workaround
	{
		static const float sc_fDistanceFromTarget = 270.0f;

		if (m_kFlyTarget.IsValidTarget())
		{
			Vector3 v3MainPosition(m_x, m_y, m_z);
			const Vector3 & c_rv3TargetPosition = __GetFlyTargetPosition();

			Vector3 v3Distance = c_rv3TargetPosition - v3MainPosition;
			Vec3Normalize(&v3Distance, &v3Distance);
			TPixelPosition DestPixelPosition = c_rv3TargetPosition - (v3Distance * (sc_fDistanceFromTarget+c_pUnk11TargetData->iAniSpeed));

			// 2004.07.05.myevan.�ý�ź�� �ʿ� ���̴� �����ذ�. ��ǥ��ġ�� �̵� ���ϴ� ���� ��� �̵����� �ʴ´�
			IBackground& rkBG=GetBackground();
			if (!rkBG.IsBlock(DestPixelPosition.x, -DestPixelPosition.y))
				SetPixelPosition(DestPixelPosition);

			LookAt(c_rv3TargetPosition.x, c_rv3TargetPosition.y);

			__OnWarp();
		}
	}

	return;
}

void CActorInstance::ProcessMotionEventUnk12(DWORD dwcurFrame, int iIndex, const CRaceMotionData::TMotionEventData * c_pData) // AniSpeed OFF
{
	if (CRaceMotionData::MOTION_EVENT_TYPE_UNK12 != c_pData->iType)
		return;

	const CRaceMotionData::TMotionUnk12EventData * c_pUnk12TargetData = (const CRaceMotionData::TMotionUnk12EventData *)c_pData;

	// workaround
	{
	}

	return;
}
#endif

