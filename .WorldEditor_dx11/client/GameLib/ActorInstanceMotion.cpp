#include "StdAfx.h"
#include "ActorInstance.h"
#include "RaceData.h"
#include "../SphereLib/frustum.h"
#include "FlyHandler.h"
#include "GameLibDefines.h"

UINT CActorInstance::__GetMotionType() const
{
	if (!m_pkCurRaceMotionData)
		return CRaceMotionData::TYPE_NONE;

	return m_pkCurRaceMotionData->GetType();
}

void CActorInstance::__MotionEventProcess(BOOL isPC)
{
	DWORD dwNextFrame = DWORD(GetAttackingElapsedTime() * g_fGameFPS);
	// Metin SPAWN: hitch / create-burst / half-rate catch-up walks many frames at
	// once and re-fires every independent MSE (smoke jet ×10–20). Skip the backlog
	// — still emit events for the newest frame only; Granny fall keeps advancing.
	if (IsStone() && IsSpawnMotion()
		&& dwNextFrame > m_kCurMotNode.dwcurFrame + 1u)
	{
		m_kCurMotNode.dwcurFrame = dwNextFrame - 1u;
	}

	if (isAttacking())
	{
		for (; m_kCurMotNode.dwcurFrame < dwNextFrame; ++m_kCurMotNode.dwcurFrame)
		{
			MotionEventProcess();
			SoundEventProcess(!isPC);
		}
	}
	else
	{
		for (; m_kCurMotNode.dwcurFrame < dwNextFrame; ++m_kCurMotNode.dwcurFrame)
		{
			MotionEventProcess();
			SoundEventProcess(TRUE);
		}
	}
}

void CActorInstance::MotionProcess(BOOL isPC)
{
	__MotionEventProcess(isPC);
	CurrentMotionProcess();
	ReservingMotionProcess();
}

void CActorInstance::SkipMotionEventsToEnd()
{
	if (m_kCurMotNode.dwFrameCount > 0)
		m_kCurMotNode.dwcurFrame = m_kCurMotNode.dwFrameCount;
	else
		m_kCurMotNode.dwcurFrame = 0x7fffffffu;
	m_kCurMotNode.iLoopCount = 0;
}

void CActorInstance::MotionProcessNoEvents()
{
	CurrentMotionProcess();
	ReservingMotionProcess();
}

void CActorInstance::HORSE_MotionProcess(BOOL isPC)
{
	// Full Motion path — the old event-only stub skipped CurrentMotionProcess /
	// ReservingMotionProcess so RUN loops desynced from Granny clock (~2 FPS legs).
	MotionProcess(isPC);
}

void CActorInstance::ReservingMotionProcess()
{
	if (m_MotionDeque.empty())
		return;

	TReservingMotionNode & rReservingMotionNode = m_MotionDeque.front();

	float fCurrentTime = GetLocalTime();
	if (rReservingMotionNode.fStartTime > fCurrentTime)
		return;

	DWORD dwNextMotionIndex = GET_MOTION_INDEX(rReservingMotionNode.dwMotionKey);
	switch (dwNextMotionIndex)
	{
		case CRaceMotionData::NAME_STAND_UP:
		case CRaceMotionData::NAME_STAND_UP_BACK:
			if (IsFaint())
			{
				//Tracenf("�Ͼ���� ������ ������");

				SetEndStopMotion();

				// ������ ��� ���� 1�ʾ� ������
				TMotionDeque::iterator itor = m_MotionDeque.begin();
				for (; itor != m_MotionDeque.end(); ++itor)
				{
					TReservingMotionNode & rNode = *itor;
					rNode.fStartTime += 1.0f;
				}
				return;
			}
			break;
	}

	SCurrentMotionNode kPrevMotionNode=m_kCurMotNode;

	EMotionPushType iMotionType=rReservingMotionNode.iMotionType;
	float fSpeedRatio=rReservingMotionNode.fSpeedRatio;
	float fBlendTime=rReservingMotionNode.fBlendTime;

	DWORD dwMotionKey=rReservingMotionNode.dwMotionKey;

	m_MotionDeque.pop_front();

	DWORD dwCurrentMotionIndex=GET_MOTION_INDEX(dwMotionKey);
	switch (dwCurrentMotionIndex)
	{
		case CRaceMotionData::NAME_STAND_UP:
		case CRaceMotionData::NAME_STAND_UP_BACK:
			if (IsDead())
			{
				//Tracenf("�Ͼ���� ������ ���");
				// ���� �����ͷ� ����
				m_kCurMotNode=kPrevMotionNode;
				__ClearMotion();

				// ���� ���� ������ ���� ����
				SetEndStopMotion();
				return;
			}
			break;
	}

	//Tracenf("MOTION %d", GET_MOTION_INDEX(dwMotionKey));

	int iLoopCount;
	if (MOTION_TYPE_ONCE == iMotionType)
		iLoopCount=1;
	else
		iLoopCount=0;

	SSetMotionData kSetMotData;
	kSetMotData.dwMotKey=dwMotionKey;
	kSetMotData.fBlendTime=fBlendTime;
	kSetMotData.fSpeedRatio=fSpeedRatio;
	kSetMotData.iLoopCount=iLoopCount;

	DWORD dwRealMotionKey = __SetMotion(kSetMotData);

	if (0 == dwRealMotionKey)
		return;

	// FIX: ������ ȣ���� __SetMotion �Լ� �ȿ��� �������� �ٸ� ����� ����� ���ɼ��� �����Ƿ� duration�� '���� �������' ����� duration���� ����ؾ� ��.
	//float fDurationTime=rReservingMotionNode.fDuration;
	float fDurationTime = GetMotionDuration(dwRealMotionKey) / fSpeedRatio;
	float fStartTime = rReservingMotionNode.fStartTime;
	float fEndTime = fStartTime + fDurationTime;

	if (dwRealMotionKey == 16777473)
	{
		int bp = 0;
		bp++;
	}

	m_kCurMotNode.uSkill = 0;
	m_kCurMotNode.iMotionType = iMotionType;
	m_kCurMotNode.fSpeedRatio = fSpeedRatio;
	m_kCurMotNode.fStartTime = fStartTime;
	m_kCurMotNode.fEndTime = fEndTime;
	m_kCurMotNode.dwMotionKey = dwRealMotionKey;
	m_kCurMotNode.dwcurFrame = 0;
	m_kCurMotNode.dwFrameCount = fDurationTime / (1.0f / g_fGameFPS);
}

void CActorInstance::CurrentMotionProcess()
{
	if (MOTION_TYPE_LOOP == m_kCurMotNode.iMotionType) // �ӽô�. �������� ��ǥ�� Once�� ����� �Ѿ�� �ȵȴ�. - [levites]
		if (m_kCurMotNode.dwcurFrame >= m_kCurMotNode.dwFrameCount)
			m_kCurMotNode.dwcurFrame = 0;

	if (IsDead())
		return;

	if (!m_MotionDeque.empty())
		return;

	float fCurrentTime = GetLocalTime();

	DWORD dwMotionIndex=GET_MOTION_INDEX(m_kCurMotNode.dwMotionKey);

	bool isLooping=false;

	// �����ٸ� Playing Flag�� ����
	if (m_pkCurRaceMotionData && m_pkCurRaceMotionData->IsLoopMotion())
	{
		if (m_kCurMotNode.iLoopCount > 1 || m_kCurMotNode.iLoopCount == -1)
		{
			if (fCurrentTime - m_kCurMotNode.fStartTime > m_pkCurRaceMotionData->GetLoopEndTime())
			{
				m_kCurMotNode.dwcurFrame = DWORD(m_pkCurRaceMotionData->GetLoopStartTime() * g_fGameFPS);
				__SetLocalTime(m_kCurMotNode.fStartTime + m_pkCurRaceMotionData->GetLoopStartTime());
				if (-1 != m_kCurMotNode.iLoopCount)
					--m_kCurMotNode.iLoopCount;

				isLooping=true;
			}
		}
		else if (!m_kQue_kFlyTarget.empty())
		{
			if (!m_kBackupFlyTarget.IsObject())
			{
				m_kBackupFlyTarget = m_kFlyTarget;
			}

			if (fCurrentTime - m_kCurMotNode.fStartTime > m_pkCurRaceMotionData->GetLoopEndTime())
			{
				m_kCurMotNode.dwcurFrame = DWORD(m_pkCurRaceMotionData->GetLoopStartTime() * g_fGameFPS);
				__SetLocalTime(m_kCurMotNode.fStartTime + m_pkCurRaceMotionData->GetLoopStartTime());

				SetFlyTarget(m_kQue_kFlyTarget.front());
				m_kQue_kFlyTarget.pop_front();

				isLooping=true;
			}
		}
	}

	if (!isLooping)
	{
		if (fCurrentTime > m_kCurMotNode.fEndTime)
		{
			if (m_kBackupFlyTarget.IsValidTarget())
			{
				m_kFlyTarget = m_kBackupFlyTarget;
				m_kBackupFlyTarget.Clear();
			}

			////////////////////////////////////////////

			if (MOTION_TYPE_ONCE == m_kCurMotNode.iMotionType)
			{
				switch (dwMotionIndex)
				{
					case CRaceMotionData::NAME_DAMAGE_FLYING:
					case CRaceMotionData::NAME_DAMAGE_FLYING_BACK:
					case CRaceMotionData::NAME_DEAD:
					case CRaceMotionData::NAME_INTRO_SELECTED:
					case CRaceMotionData::NAME_INTRO_NOT_SELECTED:
						m_kCurMotNode.fEndTime+=3.0f;
						SetEndStopMotion();
						// Metin shatter smoke (blow.mse) — drop when anim freezes so it
						// does not hang until GC Destroy while the husk waits.
						if (IsStone() && dwMotionIndex == CRaceMotionData::NAME_DEAD)
							__ClearStoneMotionEffects();
						break;
					default:
						InterceptLoopMotion(CRaceMotionData::NAME_WAIT);
						break;
				}
			}
			else if (MOTION_TYPE_LOOP == m_kCurMotNode.iMotionType)
			{
				if (CRaceMotionData::NAME_WAIT == dwMotionIndex)
				{
					// SetLoopMotion used to leave fEndTime=0 → this branch every frame →
					// PushLoopMotion/SetMotion restarted WAIT continuously. On mounts that
					// looked like stop-tremble (wants to walk, can't). Renew the window.
					if (IsWaiting() && m_MotionDeque.empty())
					{
						const float dur = GetMotionDuration(m_kCurMotNode.dwMotionKey);
						const float spd = (m_kCurMotNode.fSpeedRatio > 0.01f) ? m_kCurMotNode.fSpeedRatio : 1.0f;
						m_kCurMotNode.fStartTime = GetLocalTime();
						m_kCurMotNode.fEndTime = m_kCurMotNode.fStartTime + ((dur > 0.01f) ? (dur / spd) : 1.0f);
						m_kCurMotNode.dwcurFrame = 0;
					}
					else
						PushLoopMotion(CRaceMotionData::NAME_WAIT, 0.5f);
				}
			}
		}
	}
}

void CActorInstance::SetMotionMode(int iMotionMode)
{
	if (IsPoly())
		iMotionMode=CRaceMotionData::MODE_GENERAL;

	m_wcurMotionMode = iMotionMode;
}

int CActorInstance::GetMotionMode()
{
	return m_wcurMotionMode;
}

void CActorInstance::SetMotionLoopCount(int iCount)
{
	assert(iCount >= -1 && iCount < 100);
	m_kCurMotNode.iLoopCount = iCount;
}

void CActorInstance::PushMotion(EMotionPushType iMotionType, DWORD dwMotionKey, float fBlendTime, float fSpeedRatio)
{
	if (!CheckMotionThingIndex(dwMotionKey))
	{
		Tracef(" Error - Not found want to using motion : %d\n", GET_MOTION_INDEX(dwMotionKey));
		return;
	}

	TReservingMotionNode MotionNode;

	MotionNode.iMotionType = iMotionType;
	MotionNode.dwMotionKey = dwMotionKey;
	MotionNode.fStartTime = GetLastMotionTime(fBlendTime);
	MotionNode.fBlendTime = fBlendTime;
	MotionNode.fSpeedRatio = fSpeedRatio;
	MotionNode.fDuration = GetMotionDuration(dwMotionKey);

	m_MotionDeque.push_back(MotionNode);
}

bool CActorInstance::InterceptOnceMotion(DWORD dwMotion, float fBlendTime, UINT uSkill, float fSpeedRatio)
{
	return InterceptMotion(MOTION_TYPE_ONCE, dwMotion, fBlendTime, uSkill, fSpeedRatio);
}

bool CActorInstance::InterceptLoopMotion(DWORD dwMotion, float fBlendTime)
{
	return InterceptMotion(MOTION_TYPE_LOOP, dwMotion, fBlendTime);
}

void CActorInstance::SetLoopMotion(DWORD dwMotion, float fBlendTime, float fSpeedRatio)
{
	if (!m_pkCurRaceData)
	{
		Tracenf("CActorInstance::SetLoopMotion(dwMotion=%d, fBlendTime=%f, fSpeedRatio=%f)",
			dwMotion, fBlendTime, fSpeedRatio);
		return;
	}
#ifdef ENABLE_FAST_MOB_MOVE_SPEED
	if(!IsPC() && !(CRaceMotionData::NAME_WALK == dwMotion || dwMotion == CRaceMotionData::NAME_RUN) && fSpeedRatio > 1.5)
		fSpeedRatio = 1.5;
#endif

	MOTION_KEY dwMotionKey;
	if (!m_pkCurRaceData->GetMotionKey(m_wcurMotionMode, dwMotion, &dwMotionKey))
	{
		// Mounted: walk the horse-mode table. Bare MODE_HORSE often lacks WAIT while
		// MODE_HORSE_ONEHAND/TWOHAND has the seat clip (and the reverse).
		bool bResolved = false;
		if (m_pkHorse)
		{
			static const WORD s_horseModes[] = {
				CRaceMotionData::MODE_HORSE,
				CRaceMotionData::MODE_HORSE_ONEHAND_SWORD,
				CRaceMotionData::MODE_HORSE_TWOHAND_SWORD,
				CRaceMotionData::MODE_HORSE_DUALHAND_SWORD,
				CRaceMotionData::MODE_HORSE_BOW,
				CRaceMotionData::MODE_HORSE_FAN,
				CRaceMotionData::MODE_HORSE_BELL,
#ifdef ENABLE_WOLFMAN_CHARACTER
				CRaceMotionData::MODE_HORSE_CLAW,
#endif
			};
			for (size_t i = 0; i < sizeof(s_horseModes) / sizeof(s_horseModes[0]); ++i)
			{
				const WORD mode = s_horseModes[i];
				if (mode == m_wcurMotionMode)
					continue;
				if (m_pkCurRaceData->GetMotionKey(mode, dwMotion, &dwMotionKey))
				{
					m_wcurMotionMode = mode;
					bResolved = true;
					break;
				}
			}
		}
		if (!bResolved)
		{
			Tracenf("CActorInstance::SetLoopMotion(dwMotion=%d, fBlendTime=%f, fSpeedRatio=%f) - GetMotionKey(m_wcurMotionMode=%d, dwMotion=%d, &MotionKey) ERROR",
				dwMotion, fBlendTime, fSpeedRatio, m_wcurMotionMode, dwMotion);
			return;
		}
	}

	__ClearMotion();

	SSetMotionData kSetMotData;
	kSetMotData.dwMotKey=dwMotionKey;
	kSetMotData.fBlendTime=fBlendTime;
	kSetMotData.fSpeedRatio=fSpeedRatio;

	DWORD dwRealMotionKey = __SetMotion(kSetMotData);

	if (0 == dwRealMotionKey)
		return;

	m_kCurMotNode.iMotionType = MOTION_TYPE_LOOP;
	m_kCurMotNode.fStartTime = GetLocalTime();
	m_kCurMotNode.dwMotionKey = dwRealMotionKey;
	// Real end time — fEndTime=0 made WAIT hit PushLoopMotion every frame (mount tremble).
	{
		const float dur = GetMotionDuration(dwRealMotionKey);
		const float spd = (fSpeedRatio > 0.01f) ? fSpeedRatio : 1.0f;
		m_kCurMotNode.fEndTime = m_kCurMotNode.fStartTime + ((dur > 0.01f) ? (dur / spd) : 1.0f);
	}
	m_kCurMotNode.fSpeedRatio = fSpeedRatio;
	m_kCurMotNode.dwcurFrame = 0;
	m_kCurMotNode.dwFrameCount = GetMotionDuration(dwRealMotionKey) / (1.0f / g_fGameFPS);
	m_kCurMotNode.uSkill = 0;
}

// ���ϰ� == SetMotion�� ���ϰ� == ������ �ִϸ��̼� �����͸� �÷��� �ߴ���?
bool CActorInstance::InterceptMotion(EMotionPushType iMotionType, WORD wMotion, float fBlendTime, UINT uSkill, float fSpeedRatio)
{
	if (!m_pkCurRaceData)
	{
		Tracef("CActorInstance::InterceptMotion(iMotionType=%d, wMotion=%d, fBlendTime=%f) - m_pkCurRaceData=NULL", iMotionType, wMotion, fBlendTime);
		return false;
	}
#ifdef ENABLE_FAST_MOB_MOVE_SPEED
	if (!IsPC() && !(CRaceMotionData::NAME_WALK == wMotion || wMotion == CRaceMotionData::NAME_RUN) && fSpeedRatio > 1.0)
		fSpeedRatio = 1.0;
#endif
	MOTION_KEY dwMotionKey;
	WORD wMotionModeToUse = m_wcurMotionMode;
	
	if (!m_pkCurRaceData->GetMotionKey(m_wcurMotionMode, wMotion, &dwMotionKey))
	{
		bool bResolved = false;
		// Mounted: try every horse seat mode — NEVER MODE_GENERAL on a horse
		// (foot WAIT + saddle parent = frozen T-pose).
		if (m_pkHorse)
		{
			static const WORD s_horseModes[] = {
				CRaceMotionData::MODE_HORSE,
				CRaceMotionData::MODE_HORSE_ONEHAND_SWORD,
				CRaceMotionData::MODE_HORSE_TWOHAND_SWORD,
				CRaceMotionData::MODE_HORSE_DUALHAND_SWORD,
				CRaceMotionData::MODE_HORSE_BOW,
				CRaceMotionData::MODE_HORSE_FAN,
				CRaceMotionData::MODE_HORSE_BELL,
#ifdef ENABLE_WOLFMAN_CHARACTER
				CRaceMotionData::MODE_HORSE_CLAW,
#endif
			};
			for (size_t i = 0; i < sizeof(s_horseModes) / sizeof(s_horseModes[0]); ++i)
			{
				const WORD mode = s_horseModes[i];
				if (mode == m_wcurMotionMode)
					continue;
				if (m_pkCurRaceData->GetMotionKey(mode, wMotion, &dwMotionKey))
				{
					wMotionModeToUse = mode;
					m_wcurMotionMode = mode;
					bResolved = true;
					break;
				}
			}
		}
		// Foot only: GENERAL fallback for WAIT/INTRO when weapon mode lacks the key.
		else if (m_wcurMotionMode != CRaceMotionData::MODE_GENERAL
			&& m_pkCurRaceData->GetMotionKey(CRaceMotionData::MODE_GENERAL, wMotion, &dwMotionKey))
		{
			wMotionModeToUse = CRaceMotionData::MODE_GENERAL;
			m_wcurMotionMode = CRaceMotionData::MODE_GENERAL;
			bResolved = true;
		}

		if (!bResolved)
		{
			Tracenf("CActorInstance::InterceptMotion(iLoopType=%d, wMotionMode=%d, wMotion=%d, fBlendTime=%f) - GetMotionKey(m_wcurMotionMode=%d, wMotion=%d, &MotionKey) ERROR",
				iMotionType, m_wcurMotionMode, wMotion, fBlendTime, m_wcurMotionMode, wMotion);
			return false;
		}
	}

	__ClearMotion();

	int iLoopCount;
	if (MOTION_TYPE_ONCE == iMotionType)
		iLoopCount=1;
	else
		iLoopCount=0;

	SSetMotionData kSetMotData;
	kSetMotData.dwMotKey=dwMotionKey;
	kSetMotData.fBlendTime=fBlendTime;
	kSetMotData.iLoopCount=iLoopCount;
	kSetMotData.fSpeedRatio=fSpeedRatio;
	if (IsPoly()){fSpeedRatio = GetMotionDuration(dwMotionKey) / 1.1f * fSpeedRatio;kSetMotData.fSpeedRatio=fSpeedRatio;}kSetMotData.uSkill=uSkill;DWORD dwRealMotionKey = 0;{if (IsPoly()){dwRealMotionKey = __SetMotion(kSetMotData, kSetMotData.dwMotKey);}else{dwRealMotionKey = __SetMotion(kSetMotData);}}

	if (0 == dwRealMotionKey)
		return false;

	if (m_pFlyEventHandler)
	{
		if (__IsNeedFlyTargetMotion())
		{
			m_pFlyEventHandler->OnSetFlyTarget();
		}
	}

	assert(NULL != m_pkCurRaceMotionData);

	// FIX : ������ ȣ���� __SetMotion �Լ� ������ �������� �ٸ� ����� ������ ���� �ֱ� ������ dwMotionKey���� ��ȿ���� �ʰ�
	// ���� �ش� Ű�� ������ duration�� ��ȿ���� ����. �翬�� ���� play���� ����� �ð��� ���ؾ� ��.. -_-;;
	// float fDuration=GetMotionDuration(dwMotionKey)/fSpeedRatio;
	float fDuration = GetMotionDuration(dwRealMotionKey) / fSpeedRatio;

	m_kCurMotNode.iMotionType = iMotionType;
	m_kCurMotNode.fStartTime = GetLocalTime();
	m_kCurMotNode.fEndTime = m_kCurMotNode.fStartTime + fDuration;
	m_kCurMotNode.dwMotionKey = dwRealMotionKey;
	m_kCurMotNode.dwcurFrame = 0;
	m_kCurMotNode.dwFrameCount = fDuration / (1.0f / g_fGameFPS);
	m_kCurMotNode.uSkill = uSkill;
	m_kCurMotNode.fSpeedRatio = fSpeedRatio;

	return true;
}

bool CActorInstance::PushOnceMotion(DWORD dwMotion, float fBlendTime, float fSpeedRatio)
{
	if (!m_pkCurRaceData)
	{
		Tracenf("CActorInstance::PushOnceMotion(dwMotion=%d) - m_pkCurRaceData=NULL", dwMotion);
		return false;
	}

	MOTION_KEY MotionKey;
	if (!m_pkCurRaceData->GetMotionKey(m_wcurMotionMode, dwMotion, &MotionKey))
		return false;

	PushMotion(MOTION_TYPE_ONCE, MotionKey, fBlendTime, fSpeedRatio);
	return true;
}

bool CActorInstance::PushLoopMotion(DWORD dwMotion, float fBlendTime, float fSpeedRatio)
{
	if (!m_pkCurRaceData)
	{
		Tracenf("CActorInstance::PushLoopMotion(dwMotion=%d) - m_pkCurRaceData=NULL", dwMotion);
		return false;
	}

	MOTION_KEY MotionKey;
	if (!m_pkCurRaceData->GetMotionKey(m_wcurMotionMode, dwMotion, &MotionKey))
	{
		if (!m_pkHorse)
			return false;
		static const WORD s_horseModes[] = {
			CRaceMotionData::MODE_HORSE,
			CRaceMotionData::MODE_HORSE_ONEHAND_SWORD,
			CRaceMotionData::MODE_HORSE_TWOHAND_SWORD,
			CRaceMotionData::MODE_HORSE_DUALHAND_SWORD,
			CRaceMotionData::MODE_HORSE_BOW,
			CRaceMotionData::MODE_HORSE_FAN,
			CRaceMotionData::MODE_HORSE_BELL,
#ifdef ENABLE_WOLFMAN_CHARACTER
			CRaceMotionData::MODE_HORSE_CLAW,
#endif
		};
		bool bOk = false;
		for (size_t i = 0; i < sizeof(s_horseModes) / sizeof(s_horseModes[0]); ++i)
		{
			const WORD mode = s_horseModes[i];
			if (mode == m_wcurMotionMode)
				continue;
			if (m_pkCurRaceData->GetMotionKey(mode, dwMotion, &MotionKey))
			{
				m_wcurMotionMode = mode;
				bOk = true;
				break;
			}
		}
		if (!bOk)
			return false;
	}

	PushMotion(MOTION_TYPE_LOOP, MotionKey, fBlendTime, fSpeedRatio);
	return true;
}

WORD CActorInstance::__GetCurrentMotionIndex()
{
	return GET_MOTION_INDEX(m_kCurMotNode.dwMotionKey);
}

DWORD CActorInstance::__GetCurrentMotionKey()
{
	return m_kCurMotNode.dwMotionKey;
}

BOOL CActorInstance::IsUsingSkill()
{
	DWORD dwCurMotionIndex=__GetCurrentMotionIndex();

	if (dwCurMotionIndex>=CRaceMotionData::NAME_SKILL && dwCurMotionIndex<CRaceMotionData::NAME_SKILL_END)
		return TRUE;

#ifdef __SKILL_COSTUME__
	if (dwCurMotionIndex >= CRaceMotionData::NAME_MAX_NUM)
		return TRUE;
#endif

	switch (dwCurMotionIndex)
	{
		case CRaceMotionData::NAME_SPECIAL_1:
		case CRaceMotionData::NAME_SPECIAL_2:
		case CRaceMotionData::NAME_SPECIAL_3:
		case CRaceMotionData::NAME_SPECIAL_4:
		case CRaceMotionData::NAME_SPECIAL_5:
		case CRaceMotionData::NAME_SPECIAL_6:
			return TRUE;
	}

	return FALSE;
}

BOOL CActorInstance::IsFishing()
{
	if (!m_pkCurRaceMotionData)
		return FALSE;

	if (__GetCurrentMotionIndex() == CRaceMotionData::NAME_FISHING_WAIT ||
		__GetCurrentMotionIndex() == CRaceMotionData::NAME_FISHING_REACT)
		return TRUE;

	return FALSE;
}

BOOL CActorInstance::CanCancelSkill()
{
	assert(IsUsingSkill());
	return m_pkCurRaceMotionData->IsCancelEnableSkill();
}

BOOL CActorInstance::isLock()
{
	DWORD dwCurMotionIndex=__GetCurrentMotionIndex();

	// Locked during attack
	switch (dwCurMotionIndex)
	{
		case CRaceMotionData::NAME_NORMAL_ATTACK:
		case CRaceMotionData::NAME_COMBO_ATTACK_1:
		case CRaceMotionData::NAME_COMBO_ATTACK_2:
		case CRaceMotionData::NAME_COMBO_ATTACK_3:
		case CRaceMotionData::NAME_COMBO_ATTACK_4:
		case CRaceMotionData::NAME_COMBO_ATTACK_5:
		case CRaceMotionData::NAME_COMBO_ATTACK_6:
		case CRaceMotionData::NAME_COMBO_ATTACK_7:
		case CRaceMotionData::NAME_COMBO_ATTACK_8:
		case CRaceMotionData::NAME_SPECIAL_1:
		case CRaceMotionData::NAME_SPECIAL_2:
		case CRaceMotionData::NAME_SPECIAL_3:
		case CRaceMotionData::NAME_SPECIAL_4:
		case CRaceMotionData::NAME_SPECIAL_5:
		case CRaceMotionData::NAME_SPECIAL_6:
		case CRaceMotionData::NAME_FISHING_THROW:
		case CRaceMotionData::NAME_FISHING_WAIT:
		case CRaceMotionData::NAME_FISHING_STOP:
		case CRaceMotionData::NAME_FISHING_REACT:
		case CRaceMotionData::NAME_FISHING_CATCH:
		case CRaceMotionData::NAME_FISHING_FAIL:
		case CRaceMotionData::NAME_CLAP:
		case CRaceMotionData::NAME_DANCE_1:
		case CRaceMotionData::NAME_DANCE_2:
		case CRaceMotionData::NAME_DANCE_3:
		case CRaceMotionData::NAME_DANCE_4:
		case CRaceMotionData::NAME_DANCE_5:
		case CRaceMotionData::NAME_DANCE_6:
		case CRaceMotionData::NAME_DANCE_1 + 6:
		case CRaceMotionData::NAME_PUSH_UP:
		case CRaceMotionData::NAME_EXERCISE:
		case CRaceMotionData::NAME_DOZE:
		case CRaceMotionData::NAME_SELFIE:
		case CRaceMotionData::NAME_CONGRATULATION:
		case CRaceMotionData::NAME_FORGIVE:
		case CRaceMotionData::NAME_ANGRY:
		case CRaceMotionData::NAME_ATTRACTIVE:
		case CRaceMotionData::NAME_SAD:
		case CRaceMotionData::NAME_SHY:
		case CRaceMotionData::NAME_CHEERUP:
		case CRaceMotionData::NAME_BANTER:
		case CRaceMotionData::NAME_JOY:
		case CRaceMotionData::NAME_CHEERS_1:
		case CRaceMotionData::NAME_CHEERS_2:
		case CRaceMotionData::NAME_KISS_WITH_WARRIOR:
		case CRaceMotionData::NAME_KISS_WITH_ASSASSIN:
		case CRaceMotionData::NAME_KISS_WITH_SURA:
		case CRaceMotionData::NAME_KISS_WITH_SHAMAN:
#ifdef ENABLE_WOLFMAN_CHARACTER
		case CRaceMotionData::NAME_KISS_WITH_WOLFMAN:
#endif
		case CRaceMotionData::NAME_FRENCH_KISS_WITH_WARRIOR:
		case CRaceMotionData::NAME_FRENCH_KISS_WITH_ASSASSIN:
		case CRaceMotionData::NAME_FRENCH_KISS_WITH_SURA:
		case CRaceMotionData::NAME_FRENCH_KISS_WITH_SHAMAN:
#ifdef ENABLE_WOLFMAN_CHARACTER
		case CRaceMotionData::NAME_FRENCH_KISS_WITH_WOLFMAN:
#endif
		case CRaceMotionData::NAME_SLAP_HIT_WITH_WARRIOR:
		case CRaceMotionData::NAME_SLAP_HIT_WITH_ASSASSIN:
		case CRaceMotionData::NAME_SLAP_HIT_WITH_SURA:
		case CRaceMotionData::NAME_SLAP_HIT_WITH_SHAMAN:
#ifdef ENABLE_WOLFMAN_CHARACTER
		case CRaceMotionData::NAME_SLAP_HIT_WITH_WOLFMAN:
#endif
		case CRaceMotionData::NAME_SLAP_HURT_WITH_WARRIOR:
		case CRaceMotionData::NAME_SLAP_HURT_WITH_ASSASSIN:
		case CRaceMotionData::NAME_SLAP_HURT_WITH_SURA:
		case CRaceMotionData::NAME_SLAP_HURT_WITH_SHAMAN:
#ifdef ENABLE_WOLFMAN_CHARACTER
		case CRaceMotionData::NAME_SLAP_HURT_WITH_WOLFMAN:
#endif
			return TRUE;
			break;
	}

	// Locked during using skill
	if (IsUsingSkill())
	{
		if (m_pkCurRaceMotionData->IsCancelEnableSkill())
			return FALSE;

		return TRUE;
	}

	return FALSE;
}

float CActorInstance::GetLastMotionTime(float fBlendTime)
{
	if (m_MotionDeque.empty())
	{
		if (MOTION_TYPE_ONCE == m_kCurMotNode.iMotionType)
			return (m_kCurMotNode.fEndTime - fBlendTime);

		return GetLocalTime();
	}

	TReservingMotionNode & rMotionNode = m_MotionDeque[m_MotionDeque.size()-1];

	return rMotionNode.fStartTime + rMotionNode.fDuration - fBlendTime;
}

float CActorInstance::GetMotionDuration(DWORD dwMotionKey)
{
	CGraphicThing * pMotion;

	if (!GetMotionThingPointer(dwMotionKey, &pMotion))
	{
		Tracenf("CActorInstance::GetMotionDuration - Cannot get motion: %d / %d",
			GET_MOTION_MODE(dwMotionKey), GET_MOTION_INDEX(dwMotionKey));
		return 0.0f;
	}

	if (0 == pMotion->GetMotionCount())
	{
#ifdef _DEBUG
		Tracenf("CActorInstance::GetMotionDuration - Invalid Motion Key : %d, %d, %d",
				GET_MOTION_MODE(dwMotionKey), GET_MOTION_INDEX(dwMotionKey), GET_MOTION_SUB_INDEX(dwMotionKey));
#endif
		return 0.0f;
	}

	std::shared_ptr<CGrannyMotion> pGrannyMotion = pMotion->GetMotionPointer(0);
	return pGrannyMotion->GetDuration();
}

MOTION_KEY CActorInstance::GetRandomMotionKey(MOTION_KEY dwMotionKey)
{
	// NOTE : ���� ȣ�� �Ǵ� �κ��� �ƴ����� ��� ������ ����ȭ ������ ���� - [levites]
	// FIXME : ó���� ���õ� ����� ���� �Ϳ� ���� ó���� �Ǿ� ���� �ʴ�.
	WORD wMode = GET_MOTION_MODE(dwMotionKey);
	WORD wIndex = GET_MOTION_INDEX(dwMotionKey);

	const CRaceData::TMotionVector * c_pMotionVector;
	if (m_pkCurRaceData->GetMotionVectorPointer(wMode, wIndex, &c_pMotionVector))
	if (c_pMotionVector->size() > 1)
	{
		int iPercentage = random() % 100;
		for (DWORD i = 0; i < c_pMotionVector->size(); ++i)
		{
			const CRaceData::TMotion & c_rMotion = c_pMotionVector->at(i);
			iPercentage -= c_rMotion.byPercentage;

			if (iPercentage < 0)
			{
				dwMotionKey = MAKE_RANDOM_MOTION_KEY(wMode, wIndex, i);

				// Temporary
				// NOTE: ����μ� ���⼭ �غ��� �ǹ̾���. ��ü������ Ȯ�ΰ�� �Ʒ��� ������ �ڵ�� �ٸ������� �ذ��ؾ� �ϹǷ� �ϴ� �ּ�ó����. ���߿� ��ä�� ������..
				// m_kCurMotNode.fEndTime = m_kCurMotNode.fStartTime + GetMotionDuration(dwMotionKey);
				// Temporary

				return dwMotionKey;
			}
		}
	}

	return dwMotionKey;
}

void CActorInstance::PreAttack()
{
}

void CActorInstance::__ClearMotion()
{
	__HideWeaponTrace();

	// SPAWN→WAIT / Die: kill tracked metin fire/dust so Attach INFINITE and
	// independent CreateEffect do not keep looping / orphan for 10–15s.
	if (IsStone())
		__ClearStoneMotionEffects();

	m_MotionDeque.clear();
	m_kCurMotNode.dwcurFrame=0;
	m_kCurMotNode.dwFrameCount=0;
	m_kCurMotNode.uSkill=0;
	m_kCurMotNode.iLoopCount=0;
	m_kCurMotNode.iMotionType=MOTION_TYPE_NONE;
	// Stale key/type survived Clear — SetShape/SetModelInstance destroys Granny
	// controls, then Intercept WAIT saw "already waiting" and skipped SetMotion →
	// permanent T-pose on the saddle until RUN replaced the key.
	m_kCurMotNode.dwMotionKey = 0;
	m_pkCurRaceMotionData = NULL;
}


DWORD CActorInstance::__SetMotion(const SSetMotionData& c_rkSetMotData, DWORD dwRandMotKey)
{
	DWORD dwMotKey = dwRandMotKey;

	if (dwMotKey == 0)
		dwMotKey = GetRandomMotionKey(c_rkSetMotData.dwMotKey);

	UINT uNextMot = GET_MOTION_INDEX(c_rkSetMotData.dwMotKey);

	if (IsDead())
	{
		if (uNextMot!=CRaceMotionData::NAME_DAMAGE_FLYING && uNextMot!=CRaceMotionData::NAME_DAMAGE_FLYING_BACK && uNextMot!=CRaceMotionData::NAME_DEAD && uNextMot!=CRaceMotionData::NAME_DEAD_BACK)
			return 0;
	}
	else
	{
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DEATH_CAMERA)
		if (m_isMain && Frustum::Instance().bIsDead)
			Frustum::Instance().bIsDead = false;
#endif
	}

	if (IsUsingSkill())
	{
		__OnStop();
	}

	if (__IsStandUpMotion())
	{
		__OnStop();
	}


	if (__IsMoveMotion())
	{
		if (uNextMot==CRaceMotionData::NAME_DAMAGE || uNextMot==CRaceMotionData::NAME_DAMAGE_BACK || uNextMot==CRaceMotionData::NAME_DAMAGE_FLYING || uNextMot==CRaceMotionData::NAME_DAMAGE_FLYING_BACK)
		{
			if (!m_isMain)
			{
				Logn(0, "Only MainActor can receive damage when moving");
				return false;
			}
		}

		if (uNextMot!=CRaceMotionData::NAME_RUN &&
			uNextMot!=CRaceMotionData::NAME_WALK &&
			!__IsMovingSkill(c_rkSetMotData.uSkill))
		{
			__OnStop();
		}
	}
	else
	{
		if (uNextMot==CRaceMotionData::NAME_RUN || __IsMovingSkill(c_rkSetMotData.uSkill))
		{
			__OnMove();
		}
	}


	// NOTE : ��ų ����� ������� ������ ���� ���� ��ġ - [levites]
	if (__IsHiding())
	{
		__ShowEvent();
	}


	if (-1 != m_iFishingEffectID)
	{
		CEffectManager& rkEftMgr=CEffectManager::Instance();
 		rkEftMgr.DeactiveEffectInstance(m_iFishingEffectID);

		m_iFishingEffectID = -1;
	}

	if (m_pkHorse)
	{
		WORD wMotionIndex = GET_MOTION_INDEX(dwMotKey);
		WORD wMotionSubIndex = GET_MOTION_SUB_INDEX(dwMotKey);
		// Rider MODE_HORSE WAIT is wait / wait_1 / wait_2. The mount GR2 only
		// has wait.msa (sub 0). Copying sub 1/2 makes SetMotion fail, so the
		// horse keeps the run clip and looks like it never stops. Sub 0 also
		// keeps the key stable so the restart skip below actually matches.
		if (wMotionIndex == CRaceMotionData::NAME_WAIT)
			wMotionSubIndex = 0;
		DWORD dwChildMotKey = MAKE_RANDOM_MOTION_KEY(m_pkHorse->m_wcurMotionMode, wMotionIndex, wMotionSubIndex);

		// Stop/EndWalking can spam NAME_WAIT a few times (net + local). Each
		// SetMotion resets horse localTime → WAIT restarts 2–3 times. Keep the
		// current loop only when the FULL motion key already matches (mode+index).
		// Index-only skip blocked foot WAIT → MODE_HORSE WAIT on mount → standing
		// / T-pose clipped through the horse (seat anim never applied).
		const bool bSkipHorseWaitRestart =
			(wMotionIndex == CRaceMotionData::NAME_WAIT)
			&& m_pkHorse->IsWaiting()
			&& (m_pkHorse->m_kCurMotNode.dwMotionKey == dwChildMotKey);

		// Never skip rider SetMotion unless Granny MAIN control is actually live.
		bool bRiderMotionLive = false;
		{
			CGrannyLODController* pLod = GetLODControllerPointer(0);
			if (pLod && pLod->isModelInstance())
			{
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				bRiderMotionLive = (pMI && pMI->IsMotionPlaying());
			}
		}

		if (CRaceMotionData::NAME_DEAD == wMotionIndex)
			CGraphicThingInstance::ChangeMotion(dwMotKey, c_rkSetMotData.iLoopCount, c_rkSetMotData.fSpeedRatio);
		else if (!(bSkipHorseWaitRestart
			&& m_kCurMotNode.dwMotionKey == dwMotKey
			&& IsWaiting()
			&& bRiderMotionLive))
			CGraphicThingInstance::SetMotion(dwMotKey, c_rkSetMotData.fBlendTime, c_rkSetMotData.iLoopCount, c_rkSetMotData.fSpeedRatio);

		if (!bSkipHorseWaitRestart)
		{
			m_pkHorse->SetMotion(dwChildMotKey, c_rkSetMotData.fBlendTime, c_rkSetMotData.iLoopCount, c_rkSetMotData.fSpeedRatio);
			m_pkHorse->__BindMotionData(dwChildMotKey);

			if (c_rkSetMotData.iLoopCount)
				m_pkHorse->m_kCurMotNode.iMotionType = MOTION_TYPE_ONCE;
			else
				m_pkHorse->m_kCurMotNode.iMotionType = MOTION_TYPE_LOOP;

			m_pkHorse->m_kCurMotNode.dwFrameCount	= m_pkHorse->GetMotionDuration(dwChildMotKey) / (1.0f / g_fGameFPS);
			m_pkHorse->m_kCurMotNode.dwcurFrame		= 0;
			m_pkHorse->m_kCurMotNode.dwMotionKey	= dwChildMotKey;
		}
	}
	else
	{
		CGraphicThingInstance::SetMotion(dwMotKey, c_rkSetMotData.fBlendTime, c_rkSetMotData.iLoopCount, c_rkSetMotData.fSpeedRatio);
	}

	__HideWeaponTrace();

	if (__BindMotionData(dwMotKey))
	{
		int iLoopCount = __GetLoopCount();
		SetMotionLoopCount(iLoopCount);

		if (__CanAttack())
		{
			// ���⼭ ���� ����� ����� ó���� �մϴ� - [levites]
			__ShowWeaponTrace();

			m_HitDataMap.clear();
			//PreAttack();
		}

		if (__IsComboAttacking())
		{
			if (!__CanNextComboAttack())
			{
				// 2004.11.19.myevan.���� ���Ž� �̺κп��� �ٷ� ���µǾ� �������� �ȳ��´�
				m_dwcurComboIndex = 0; // �޺� ���� - [levites]

				// NOTE : ClearCombo() �� �����ؼ��� �ȵȴ�.
				//        �޺� ������ ��ų�� �̾ ����� ��� m_pkCurRaceMotionData���� �ʱ�ȭ �Ǿ� ������.
				//Tracef("MotionData�� �޺� ����Ÿ�� ��� ���� �ʽ��ϴ�.\n");
			}
		}
	}

	return dwMotKey;
}

bool CActorInstance::__BindMotionData(DWORD dwMotionKey)
{
	if (!m_pkCurRaceData->GetMotionDataPointer(dwMotionKey, &m_pkCurRaceMotionData))
	{
		Tracen("Failed to bind motion.");
		m_pkCurRaceMotionData=NULL;
		m_dwcurComboIndex=0;
		return false;
	}

	return true;
}

int CActorInstance::__GetLoopCount()
{
	if (!m_pkCurRaceMotionData)
	{
		TraceError("CActorInstance::__GetLoopCount() - m_pkCurRaceMotionData==NULL");
		return -1;
	}

	return m_pkCurRaceMotionData->GetLoopCount();
}

bool CActorInstance::__CanAttack()
{
	if (!m_pkCurRaceMotionData)
	{
		TraceError("CActorInstance::__CanAttack() - m_pkCurRaceMotionData==NULL");
		return false;
	}

	if (!m_pkCurRaceMotionData->isAttackingMotion())
		return false;

	return true;
}

bool CActorInstance::__CanNextComboAttack()
{
	if (!m_pkCurRaceMotionData)
	{
		TraceError("CActorInstance::__CanNextComboAttack() - m_pkCurRaceMotionData==NULL");
		return false;
	}

	if (!m_pkCurRaceMotionData->IsComboInputTimeData())
		return false;

	return true;
}

bool CActorInstance::__IsComboAttacking()
{
	if (0 == m_dwcurComboIndex)
		return false;

	return true;
}

bool CActorInstance::__IsNeedFlyTargetMotion()
{
	if (!m_pkCurRaceMotionData)
		return true;

	for (DWORD i = 0; i < m_pkCurRaceMotionData->GetMotionEventDataCount(); ++i)
	{
		const CRaceMotionData::TMotionEventData * c_pData;
		if (!m_pkCurRaceMotionData->GetMotionEventDataPointer(i, &c_pData))
			continue;
#ifdef ENABLE_WOLFMAN_CHARACTER
		if (c_pData->iType == CRaceMotionData::MOTION_EVENT_TYPE_UNK11)
			return true;
#endif
		if (c_pData->iType == CRaceMotionData::MOTION_EVENT_TYPE_WARP)
			return true;

		if (c_pData->iType == CRaceMotionData::MOTION_EVENT_TYPE_FLY)
			return true;

		if (c_pData->iType == CRaceMotionData::MOTION_EVENT_TYPE_EFFECT_TO_TARGET)
			return true;
	}

	return false;
}

bool CActorInstance::__HasMotionFlyEvent()
{
	if (!m_pkCurRaceMotionData)
		return true;

	for (DWORD i = 0; i < m_pkCurRaceMotionData->GetMotionEventDataCount(); ++i)
	{
		const CRaceMotionData::TMotionEventData * c_pData;
		if (!m_pkCurRaceMotionData->GetMotionEventDataPointer(i, &c_pData))
			continue;

		if (c_pData->iType == CRaceMotionData::MOTION_EVENT_TYPE_FLY)
			return true;
	}
	return false;
}

bool CActorInstance::__IsWaitMotion()
{
	return (__GetMotionType()==CRaceMotionData::TYPE_WAIT);
}

bool CActorInstance::__IsMoveMotion()
{
	return (__GetMotionType()==CRaceMotionData::TYPE_MOVE);
}

bool CActorInstance::__IsAttackMotion()
{
	return (__GetMotionType()==CRaceMotionData::TYPE_ATTACK);
}

bool CActorInstance::__IsComboAttackMotion()
{
	return (__GetMotionType()==CRaceMotionData::TYPE_COMBO);
}


bool CActorInstance::__IsDamageMotion()
{
	return (__GetMotionType()==CRaceMotionData::TYPE_DAMAGE);
}

bool CActorInstance::__IsKnockDownMotion()
{
	return (__GetMotionType()==CRaceMotionData::TYPE_KNOCKDOWN);
}

bool CActorInstance::__IsDieMotion()
{
	if (__IsKnockDownMotion())
		return true;

	return (__GetMotionType()==CRaceMotionData::TYPE_DIE);
}

UINT CActorInstance::GetCurMotionType()
{
	return __GetMotionType();
}

BOOL CActorInstance::IsSpawnMotion() const
{
	// SPAWN / scripted intro uses TYPE_EVENT on most race data.
	return (__GetMotionType() == CRaceMotionData::TYPE_EVENT) ? TRUE : FALSE;
}

BOOL CActorInstance::IsDieMotion()
{
	return __IsDieMotion() ? TRUE : FALSE;
}

bool CActorInstance::__IsStandUpMotion()
{
	return (__GetMotionType()==CRaceMotionData::TYPE_STANDUP);
}
