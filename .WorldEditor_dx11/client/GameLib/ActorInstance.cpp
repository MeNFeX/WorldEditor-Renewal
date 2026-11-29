#include "StdAfx.h"
#include "ActorInstance.h"
#include "AreaTerrain.h"
#include "RaceData.h"
#include "../AthVegetation/AthTreeForestDX11.h"
#include "../AthVegetation/AthTreeWrapper.h"
#include "../SphereLib/frustum.h"
#include "GameLibDefines.h"
#include "../UserInterface/Locale_inc.h"
#ifdef RACE_HEIGHT
#include "RaceManager.h"
#endif
//#include "../UserInterface/CheatQueueManager.h"

void CActorInstance::INSTANCEBASE_Deform()
{
	Deform();
	TraceProcess();
}

static void ActorInstance_SyncPartAttachEaseZ(CActorInstance& rkActor, float fEaseZ)
{
	CGrannyLODController* pLod = rkActor.GetLODControllerPointer(CRaceData::PART_MAIN);
	if (!pLod || !pLod->isModelInstance())
		return;
	// Current LOD only — SoftLOD pool "highest" can be dormant / recycled.
	CGrannyModelInstance* pMI = pLod->GetModelInstance();
	if (pMI)
		pMI->SetAttachEaseZ(fEaseZ);
}

void CActorInstance::BeginMountSeatEase(float fStartZ, float fDuration, bool bAttachEase)
{
	if (fabsf(fStartZ) < 1.0f)
	{
		ClearMountSeatEase();
		return;
	}

	m_fMountSeatEaseStartZ = fStartZ;
	m_fMountSeatEaseZ = fStartZ;
	m_fMountSeatEaseElapsed = 0.0f;
	m_fMountSeatEaseDuration = (fDuration > 0.05f) ? fDuration : 0.05f;
	m_bMountSeatEaseAttach = bAttachEase;

	if (bAttachEase)
		ActorInstance_SyncPartAttachEaseZ(*this, fStartZ);
	else
		ActorInstance_SyncPartAttachEaseZ(*this, 0.0f);
}

void CActorInstance::ClearMountSeatEase()
{
	m_fMountSeatEaseZ = 0.0f;
	m_fMountSeatEaseStartZ = 0.0f;
	m_fMountSeatEaseElapsed = 0.0f;
	m_fMountSeatEaseDuration = 0.0f;
	m_bMountSeatEaseAttach = false;
	ActorInstance_SyncPartAttachEaseZ(*this, 0.0f);
}

void CActorInstance::INSTANCEBASE_TransformMountedPrepare()
{
	// Soft seat blend: ease residual Z toward 0 each frame.
	if (m_fMountSeatEaseStartZ != 0.0f || m_fMountSeatEaseZ != 0.0f)
	{
		// Cap hitch spikes (weak PCs) so seat ease does not jump in one frame.
		{
			float fDt = GetAverageSecondElapsed();
			if (fDt > 0.05f)
				fDt = 0.05f;
			m_fMountSeatEaseElapsed += fDt;
		}
		const float fDur = (m_fMountSeatEaseDuration > 0.05f) ? m_fMountSeatEaseDuration : 0.05f;
		float t = m_fMountSeatEaseElapsed / fDur;
		if (t >= 1.0f)
		{
			ClearMountSeatEase();
		}
		else
		{
			const float s = t * t * (3.0f - 2.0f * t);
			m_fMountSeatEaseZ = m_fMountSeatEaseStartZ * (1.0f - s);
			if (m_bMountSeatEaseAttach)
				ActorInstance_SyncPartAttachEaseZ(*this, m_fMountSeatEaseZ);
			else
				ActorInstance_SyncPartAttachEaseZ(*this, 0.0f);
		}
	}
}

void CActorInstance::INSTANCEBASE_Transform()
{
	INSTANCEBASE_TransformMountedPrepare();

	if (m_pkHorse)
	{
		m_pkHorse->INSTANCEBASE_Transform();

		m_x = m_pkHorse->NEW_GetCurPixelPositionRef().x;
		m_y = -m_pkHorse->NEW_GetCurPixelPositionRef().y;
		m_z = m_pkHorse->NEW_GetCurPixelPositionRef().z;
		m_bNeedUpdateCollision = TRUE;
	}

	//DWORD t2=ELTimer_GetMSec();
	// OnUpdate only: CGraphicObjectInstance::Update() also ran UpdateBoundingSphere
	// here, BEFORE the new position/matrix — wasted SpherePack update x every actor;
	// the correct one runs at the end of this function.
	OnUpdate();
	//DWORD t3=ELTimer_GetMSec();
	TransformProcess();
	//DWORD t4=ELTimer_GetMSec();
	// Dismount fall: lift world Z while ease decays (no saddle parent).
	if (!m_pkHorse && m_fMountSeatEaseZ != 0.0f && !m_bMountSeatEaseAttach)
		SetPosition(m_x, m_y, m_z + m_fMountSeatEaseZ);
	Transform();
#ifdef ENABLE_FIX_EFFECT_MOVEMENT
	// Refresh attaching FX on bones. Remote idle can throttle via SetAttachingUpdateIntervalMs
	// (main / moving always interval 0). Never skip forever — hair/sash would drift.
	{
		const DWORD now = ELTimer_GetFrameMSec();
		if (m_dwAttachingUpdateIntervalMs == 0
			|| now - m_dwLastAttachingUpdateMsec >= m_dwAttachingUpdateIntervalMs)
		{
			UpdateAttachingInstances();
			m_dwLastAttachingUpdateMsec = now;
		}
	}
#endif
	//DWORD t5=ELTimer_GetMSec();
	UpdatePointInstance();
	//DWORD t6=ELTimer_GetMSec();
	ShakeProcess();
	//DWORD t7=ELTimer_GetMSec();
	UpdateBoundingSphere();
	//DWORD t8=ELTimer_GetMSec();
	UpdateAttribute();
}

bool CActorInstance::CanTransformParallel() const
{
#ifndef ENABLE_FIX_EFFECT_MOVEMENT
	// OnUpdate would run UpdateAttachingInstances (effect manager) on a worker.
	return false;
#endif
	// Horse/seat ease: rider transform reads the horse and syncs attach parts.
	if (m_pkHorse)
		return false;
	if (m_fMountSeatEaseStartZ != 0.0f || m_fMountSeatEaseZ != 0.0f)
		return false;
	// Shake writes m_TransformMatrix after attaches in the serial order.
	if (m_dwShakeTime)
		return false;
	// Multi-LOD controllers may switch model instance (CopyMotion = Granny
	// play outside the API lock) inside UpdateLODLevel/UpdateTime.
	for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
	{
		const CGrannyLODController* pLod = m_LODControllerVector[i];
		if (pLod && pLod->GetMeshLODCount() > 1)
			return false;
	}
	return true;
}

bool CActorInstance::CanTransformParallelMounted() const
{
#ifndef ENABLE_FIX_EFFECT_MOVEMENT
	return false;
#endif
	if (!m_pkHorse || m_pkHorse == this)
		return false;
	if (m_dwShakeTime)
		return false;
	// Dismount-fall lift only runs without a horse; with a horse it is a no-op.
	for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
	{
		const CGrannyLODController* pLod = m_LODControllerVector[i];
		if (pLod && pLod->GetMeshLODCount() > 1)
			return false;
	}
	return m_pkHorse->CanTransformParallel();
}

void CActorInstance::INSTANCEBASE_TransformMountedBody()
{
	// Horse first (rider reads its final position), exactly like INSTANCEBASE_Transform.
	m_pkHorse->INSTANCEBASE_TransformParallelBody();
	m_x = m_pkHorse->NEW_GetCurPixelPositionRef().x;
	m_y = -m_pkHorse->NEW_GetCurPixelPositionRef().y;
	m_z = m_pkHorse->NEW_GetCurPixelPositionRef().z;
	m_bNeedUpdateCollision = TRUE;
	OnUpdate();
	TransformProcess();
	Transform();
	UpdatePointInstance();
}

void CActorInstance::INSTANCEBASE_TransformMountedTail()
{
	m_pkHorse->INSTANCEBASE_TransformSerialTail();
	INSTANCEBASE_TransformSerialTail();
}

void CActorInstance::INSTANCEBASE_TransformParallelBody()
{
	// Same order as INSTANCEBASE_Transform (no horse / no seat ease here).
	OnUpdate();
	TransformProcess();
	Transform();
	UpdatePointInstance();
}

void CActorInstance::INSTANCEBASE_TransformSerialTail()
{
#ifdef ENABLE_FIX_EFFECT_MOVEMENT
	{
		const DWORD now = ELTimer_GetFrameMSec();
		if (m_dwAttachingUpdateIntervalMs == 0
			|| now - m_dwLastAttachingUpdateMsec >= m_dwAttachingUpdateIntervalMs)
		{
			UpdateAttachingInstances();
			m_dwLastAttachingUpdateMsec = now;
		}
	}
#endif
	ShakeProcess();
	UpdateBoundingSphere();
	UpdateAttribute();
}

/*
void CActorInstance::TEMP_Update()
{
	//DWORD t1=ELTimer_GetMSec();
	OnUpdate();
	//DWORD t2=ELTimer_GetMSec();
	UpdateBoundingSphere();
	//DWORD t3=ELTimer_GetMSec();

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_actor_update.txt", "w");

		if (t3-t1>3)
		{
			fprintf(fp, "AIU.Total %d (Time %f)\n",
				t3-t1, ELTimer_GetMSec()/1000.0f);
			fprintf(fp, "AIU.UP %d\n", t2-t1);
			fprintf(fp, "AIU.UBS %d\n", t3-t2);
			fprintf(fp, "-------------------------------- \n");
			fflush(fp);
		}
		fflush(fp);
	}
#endif
}
*/

void CActorInstance::OnUpdate()
{
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=ELTimer_GetMSec();
#endif
	if (!IsParalysis())
		CGraphicThingInstance::OnUpdate();
#ifdef __PERFORMANCE_CHECKER__
	DWORD t2=ELTimer_GetMSec();
#endif

#ifndef ENABLE_FIX_EFFECT_MOVEMENT
	UpdateAttachingInstances();
#endif

#ifdef __PERFORMANCE_CHECKER__
	DWORD t3=ELTimer_GetMSec();
#endif

	__BlendAlpha_Update();

#ifdef __PERFORMANCE_CHECKER__
	DWORD t4=ELTimer_GetMSec();
	{
		static FILE* fp=fopen("perf_actor_update2.txt", "w");

		if (t4-t1>3)
		{
			fprintf(fp, "AIU2.Total %d (Time %f)\n",
				t4-t1, ELTimer_GetMSec()/1000.0f);
			fprintf(fp, "AIU2.GU %d\n", t2-t1);
			fprintf(fp, "AIU2.UAI %d\n", t3-t2);
			fprintf(fp, "AIU2.BAU %d\n", t4-t3);
			fprintf(fp, "-------------------------------- \n");
			fflush(fp);
		}
		fflush(fp);
	}
#endif
}


// 2004.07.05.myevan. �ý�ź�� �ʿ� ���̴� �����ذ�
IBackground& CActorInstance::GetBackground()
{
	return IBackground::Instance();
}


void CActorInstance::SetMainInstance()
{
	m_isMain=true;
}

bool CActorInstance::IsMainInstance()
{
	return m_isMain != FALSE;
}

void CActorInstance::SetParalysis(bool isParalysis)
{
	m_isParalysis=isParalysis;
}

void CActorInstance::SetFaint(bool isFaint)
{
	m_isFaint=isFaint;
}

void CActorInstance::SetSleep(bool isSleep)
{
	m_isSleep=isSleep;

	Stop();
}

void CActorInstance::SetResistFallen(bool isResistFallen)
{
	m_isResistFallen=isResistFallen;
}

void CActorInstance::SetReachScale(float fScale)
{
	m_fReachScale=fScale;
}

float CActorInstance::__GetReachScale()
{
	return m_fReachScale;
}

float CActorInstance::__GetAttackSpeed()
{
	return m_fAtkSpd;
}

WORD CActorInstance::__GetCurrentComboType()
{
	if (IsBowMode())
		return 0;
	if (IsHandMode())
		return 0;
#ifdef ENABLE_STANDING_MOUNT
	if (__IsMountingHorse())
	{
		DWORD dwRace = m_pkHorse->GetRace();
		if (dwRace != SURFBOARD_1 && 
			dwRace != SURFBOARD_2 && 
			dwRace != SURFBOARD_3)
			return 0;
	}
#else
	if (__IsMountingHorse())
		return 0;
#endif

	return m_wcurComboType;
}

void CActorInstance::SetComboType(WORD wComboType)
{
	m_wcurComboType = wComboType;
}

void CActorInstance::SetAttackSpeed(float fAtkSpd)
{
	if(m_fAtkSpd > 1.7f){m_fAtkSpd = 1.7f;return;}
	
	m_fAtkSpd=fAtkSpd;
}

void CActorInstance::SetMoveSpeed(float fMovSpd)
{
	// Clamp incoming speed. Old code aborted when *current* was already >2,
	// so server chase speeds (250/350 → 2.5/3.5) never applied after overshoot.
	// PC stays at 2.0; monsters allow up to 3.5 to match ENABLE_MOB_MOVE_SPEED.
	const float fMax = IsPC() ? 2.0f : 3.5f;
	if (fMovSpd > fMax)
		fMovSpd = fMax;

	if (m_fMovSpd == fMovSpd)
		return;

	m_fMovSpd = fMovSpd;

	if (__IsMoveMotion())
	{
		Stop();
		Move();
	}
}

void CActorInstance::SetFishingPosition(Vector3 & rv3Position)
{
	m_v3FishingPosition = rv3Position;
}

// ActorInstanceMotion.cpp �� �ֵ��� ����
void  CActorInstance::Move()
{
	if (m_isWalking)
	{
		SetLoopMotion(CRaceMotionData::NAME_WALK, 0.15f, m_fMovSpd);
	}
	else
	{
		SetLoopMotion(CRaceMotionData::NAME_RUN, 0.15f, m_fMovSpd);
	}
}

void  CActorInstance::Stop(float fBlendingTime)
{
	// Already idle in THIS mode: clearing + re-WAIT restarts mount/rider anim.
	// Mode must match — foot WAIT → mount used to return here, so the seat
	// clip never started and the rider stayed in the bind T-pose on the horse.
	// Also require a live Granny control — SetShape clears meshes but left a
	// stale WAIT key, so this early-out locked the T-pose forever.
	bool bMotionLive = false;
	{
		CGrannyLODController* pLod = GetLODControllerPointer(0);
		if (pLod && pLod->isModelInstance())
		{
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			bMotionLive = (pMI && pMI->IsMotionPlaying());
		}
	}
	if (bMotionLive
		&& IsWaiting()
		&& GET_MOTION_INDEX(m_kCurMotNode.dwMotionKey) == CRaceMotionData::NAME_WAIT
		&& (WORD)GET_MOTION_MODE(m_kCurMotNode.dwMotionKey) == m_wcurMotionMode
		&& m_MotionDeque.empty())
		return;

	__ClearMotion();
	SetLoopMotion(CRaceMotionData::NAME_WAIT, fBlendingTime);
}

void CActorInstance::SetOwner(DWORD dwOwnerVID)
{
	m_fOwnerBaseTime=GetLocalTime();
	m_dwOwnerVID=dwOwnerVID;
}

void CActorInstance::SetActorType(UINT eType)
{
	m_eActorType=eType;
}

UINT CActorInstance::GetActorType() const
{
	return m_eActorType;
}

bool CActorInstance::IsHandMode()
{
	if (CRaceMotionData::MODE_GENERAL==GetMotionMode())
		return true;

	if (CRaceMotionData::MODE_HORSE==GetMotionMode())
		return true;

#ifdef ENABLE_STANDING_MOUNT
	if (CRaceMotionData::MODE_HORSE_STAND == GetMotionMode())
		return true;
#endif

	return false;
}

bool CActorInstance::IsTwoHandMode()
{
	if (CRaceMotionData::MODE_TWOHAND_SWORD==GetMotionMode())
		return true;

	return false;
}

bool CActorInstance::IsBowMode()
{
	if (CRaceMotionData::MODE_BOW==GetMotionMode())
		return true;

	if (CRaceMotionData::MODE_BOW_SPECIAL == GetMotionMode())
		return true;
	
	if (CRaceMotionData::MODE_HORSE_BOW==GetMotionMode())
		return true;

#ifdef ENABLE_STANDING_MOUNT
	if (CRaceMotionData::MODE_HORSE_STAND_BOW == GetMotionMode())
		return true;

	if (CRaceMotionData::MODE_HORSE_STAND_BOW_SPECIAL == GetMotionMode())
		return true;
#endif

	return false;
}

bool CActorInstance::IsPoly()
{
	if (TYPE_POLY==m_eActorType)
		return true;

	if (TYPE_PC==m_eActorType)
		if (m_eRace >= MAIN_RACE_MAX_NUM)
			return TRUE;

	return false;
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_BLOOD_EFFECT)
bool CActorInstance::IsIceBlood()
{
	switch (GetRace())
	{
	case 1101:
	case 1102:
	case 1103:
	case 1104:
	case 1105:
	case 1107:
	case 1131:
	case 1132:
	case 1133:
	case 1134:
	case 1135:
	case 1137:
	case 1151:
	case 1152:
	case 1153:
	case 1154:
	case 1155:
	case 1157:
	case 1171:
	case 1172:
	case 1173:
	case 1174:
	case 1175:
	case 1177:
	case 1191:
	case 1192:
	case 1901:
		return true;
	}

	return false;
}

bool CActorInstance::IsTreeBlood()
{
	switch (GetRace())
	{
	case 1301:
	case 1302:
	case 1303:
	case 1305:
	case 1331:
	case 1332:
	case 1333:
	case 1335:
	case 2001:
	case 2002:
	case 2003:
	case 2004:
	case 2005:
	case 2031:
	case 2032:
	case 2033:
	case 2034:
	case 2035:
	case 2051:
	case 2052:
	case 2053:
	case 2054:
	case 2055:
	case 2061:
	case 2062:
	case 2063:
	case 2064:
	case 2065:
	case 2071:
	case 2072:
	case 2073:
	case 2074:
	case 2075:
	case 2091:
	case 2301:
	case 2302:
	case 2303:
	case 2304:
	case 2305:
	case 2311:
	case 2312:
	case 2313:
	case 2314:
	case 2315:
		return true;
	}

	return false;
}
#endif

bool CActorInstance::IsPC()
{
	if (TYPE_PC==m_eActorType)
		return true;

	return false;
}

bool CActorInstance::IsNPC()
{
	if (TYPE_NPC==m_eActorType)
		return true;

	return false;
}

#ifdef NEW_PET_SYSTEM
bool CActorInstance::IsNewPet()
{
	if (m_eRace >= 34001 && m_eRace <= 34060)
		return true;

	return false;
}
#endif
bool CActorInstance::IsEnemy()
{
	if (TYPE_ENEMY==m_eActorType)
		return true;

	return false;
}

bool CActorInstance::IsStone()
{
	if (TYPE_STONE==m_eActorType)
		return true;

	return false;
}

bool CActorInstance::IsWarp()
{
	if (TYPE_WARP==m_eActorType)
		return true;

	return false;
}

bool CActorInstance::IsGoto()
{
	if (TYPE_GOTO==m_eActorType)
		return true;

	return false;
}

bool CActorInstance::IsBuilding()
{
	if (TYPE_BUILDING==m_eActorType)
		return true;

	return false;
}

bool CActorInstance::IsDoor()
{
	if (TYPE_DOOR==m_eActorType)
		return true;
#ifdef ENABLE_DEFENSAWESHIP
	if (m_eRace == 9016 || m_eRace == 9036 || m_eRace == 9037)
		return true;
#endif
	return false;
}

bool CActorInstance::IsObject()
{
	if (TYPE_OBJECT==m_eActorType)
		return true;

	return false;
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CActorInstance::ChangeSkillColor(const DWORD* c_dwSkillColor)
{
	memcpy(m_dwSkillColor, c_dwSkillColor, sizeof(m_dwSkillColor));
}
#endif

void CActorInstance::DestroySystem()
{
}

void CActorInstance::DieEnd()
{
	Die();

	CGraphicThingInstance::SetMotionAtEnd();
	// Without this, next MotionProcess walks dwcurFrame 0→end and re-fires every
	// SPAWN EFFECT keyframe (metin fall smoke ×10–15).
	SkipMotionEventsToEnd();
}

void CActorInstance::Die()
{
	if (m_isRealDead)
		return;

	if (__IsMoveMotion())
		Stop();

	SetAdvancingRotation(GetRotation());

	// Stones too: NAME_DEAD → metinstone_blow.msa (shatter into pieces).
	// Hard-delete without this skipped the break FX entirely.
	if (!__IsDieMotion())
		InterceptOnceMotion(CRaceMotionData::NAME_DEAD);

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DEATH_CAMERA)
	if (m_isMain)
		Frustum::Instance().bIsDead = true;
#endif

	m_isRealDead = TRUE;
}

BOOL CActorInstance::IsSleep()
{
	return m_isSleep;
}

BOOL CActorInstance::IsParalysis()
{
	return m_isParalysis;
}

BOOL CActorInstance::IsFaint()
{
	return m_isFaint;
}

BOOL CActorInstance::IsResistFallen()
{
	return m_isResistFallen;
}

BOOL CActorInstance::IsMoving()
{
	return __IsMoveMotion();
}

BOOL CActorInstance::IsWaiting()
{
	return __IsWaitMotion();
}

BOOL CActorInstance::IsDead()
{
	return m_isRealDead;
}

BOOL CActorInstance::IsKnockDown()
{
	return __IsKnockDownMotion();
}

BOOL CActorInstance::IsDamage()
{
	return __IsDamageMotion();
}

BOOL CActorInstance::IsAttacked()
{
	if (IsPushing())
		return TRUE;

	if (__IsDamageMotion())
		return TRUE;

	if (__IsKnockDownMotion())
		return TRUE;

	if (__IsDieMotion())
		return TRUE;

	return FALSE;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Process
void CActorInstance::PhysicsProcess()
{
	m_PhysicsObject.Update(m_fSecondElapsed);
	AddMovement(m_PhysicsObject.GetXMovement(), m_PhysicsObject.GetYMovement(), 0.0f);
}

void CActorInstance::__AccumulationMovement(float fRot)
{
	// NOTE - �ϴ��� WAIT�� �̲����� ����
	//        ���Ŀ��� RaceMotionData�� �̵��Ǵ� ��������� ���� Flag�� ���� �ְԲ� �Ѵ�. - [levites]
	if (CRaceMotionData::NAME_WAIT == __GetCurrentMotionIndex())
		return;

	Matrix s_matRotationZ;
	MatrixRotationZ(&s_matRotationZ, ToRadian(fRot));
	UpdateTransform(&s_matRotationZ, GetAverageSecondElapsed());

	AddMovement(s_matRotationZ._41, s_matRotationZ._42, s_matRotationZ._43);
}

void CActorInstance::AccumulationMovement()
{
	if (m_pkTree)
		return;

#ifdef ENABLE_STANDING_MOUNT
	if (m_pkHorse)
	{
		DWORD dwRace = m_pkHorse->GetRace();
		if (dwRace == SURFBOARD_1 || 
			dwRace == SURFBOARD_2 || 
			dwRace == SURFBOARD_3)
		{
			// On surfboard: both horse and player accumulate movement
			m_pkHorse->__AccumulationMovement(m_fcurRotation);
			__AccumulationMovement(m_fAdvancingRotation);
			return;
		}
		else
		{
			m_pkHorse->__AccumulationMovement(m_fcurRotation);
			return;
		}
	}
#else
	if (m_pkHorse)
	{
		m_pkHorse->__AccumulationMovement(m_fcurRotation);
		return;
	}
#endif

	__AccumulationMovement(m_fAdvancingRotation);
}

void CActorInstance::TransformProcess()
{
	if (!IsParalysis())
	{
		m_x += m_v3Movement.x;
		m_y += m_v3Movement.y;
		m_z += m_v3Movement.z;
	}

	__InitializeMovement();

	SetPosition(m_x, m_y, m_z);
}


///////////////////////////////////////////////////////////////////////////////////////////////////
// Process

void CActorInstance::OnUpdateCollisionData(const CStaticCollisionDataVector * pscdVector)
{
	assert(pscdVector);
	CStaticCollisionDataVector::const_iterator it;
	for(it = pscdVector->begin();it!=pscdVector->end();++it)
	{
		const CStaticCollisionData & c_rColliData = *it;
		const Matrix & c_rMatrix = GetTransform();
		AddCollision(&c_rColliData, &c_rMatrix);
	}
}

void CActorInstance::OnUpdateHeighInstance(CAttributeInstance * pAttributeInstance)
{
	assert(pAttributeInstance);
	SetHeightInstance(pAttributeInstance);
}

bool CActorInstance::OnGetObjectHeight(float fX, float fY, float * pfHeight)
{
	if (!m_pHeightAttributeInstance)
		return false;

	if (TYPE_BUILDING != GetType())
		return false;

	return m_pHeightAttributeInstance->GetHeight(fX, fY, pfHeight) == 1 ? true : false;
}

//////////////////////////////////////////////////////////////////
// Battle
void CActorInstance::Revive()
{
	m_isSleep = FALSE;
	m_isParalysis = FALSE;
	m_isFaint = FALSE;
	m_isRealDead = FALSE;
	m_isStun = FALSE;
	m_isWalking = FALSE;
	m_isMain = FALSE;
	m_isResistFallen = FALSE;

#ifdef ENABLE_FLY_MOUNT
	m_isFlying = FALSE;
	m_fFlyingHeight = 0.0f;
	m_fCurrentHeight = 0.0f;
	m_isFlyLower = FALSE;
#endif

	__InitializeCollisionData();
}

BOOL CActorInstance::IsStun()
{
	return m_isStun;
}

void CActorInstance::Stun()
{
	m_isStun = TRUE;
}

void CActorInstance::SetWalkMode()
{
	m_isWalking = TRUE;
	if (CRaceMotionData::NAME_RUN == GET_MOTION_INDEX(m_kCurMotNode.dwMotionKey))
		SetLoopMotion(CRaceMotionData::NAME_WALK, 0.15f, m_fMovSpd);
}

void CActorInstance::SetRunMode()
{
	m_isWalking = FALSE;
	if (CRaceMotionData::NAME_WALK == GET_MOTION_INDEX(m_kCurMotNode.dwMotionKey))
		SetLoopMotion(CRaceMotionData::NAME_RUN, 0.15f, m_fMovSpd);
}

MOTION_KEY CActorInstance::GetNormalAttackIndex()
{
	WORD wMotionIndex;
	m_pkCurRaceData->GetNormalAttackIndex(GetMotionMode(), &wMotionIndex);

	return MAKE_MOTION_KEY(GetMotionMode(), wMotionIndex);
}

//////////////////////////////////////////////////////////////////
// Movement
void CActorInstance::__InitializeMovement()
{
	m_v3Movement.x = 0.0f;
	m_v3Movement.y = 0.0f;
	m_v3Movement.z = 0.0f;
}

void CActorInstance::AddMovement(float fx, float fy, float fz)
{
	m_v3Movement.x += fx;
	m_v3Movement.y += fy;
	m_v3Movement.z += fz;
}

const float gc_fActorSlideMoveSpeed = 5.0f;

void CActorInstance::AdjustDynamicCollisionMovement(const CActorInstance * c_pActorInstance)
{
	if (m_pkHorse)
	{
		m_pkHorse->AdjustDynamicCollisionMovement(c_pActorInstance);
		return;
	}

	// NOTE : ������ Sphere Overlap������?ó���� ���⸦ �ϸ��� Penetration�� ������ ���Ƽ� ( �����ε� ���԰� --)
	// Sphere�� Collision�� ������ ��� ������ġ�� RollBack�ϴ� ������� �ٲ��.
	// �� BGObject�� ���ؼ���.

	if (isAttacking())
	{
		if (!c_pActorInstance || !IsPC() || c_pActorInstance->GetActorType() != TYPE_PC)
			return;
	}

	UINT uActorType = c_pActorInstance->GetActorType();
	if( (uActorType == TYPE_BUILDING) || (uActorType == TYPE_OBJECT) || (uActorType == TYPE_DOOR) || (uActorType == TYPE_STONE))
	{
		BlockMovement();

		//Movement�ʱ�ȭ
	/*	m_v3Movement = Vector3(0.f,0.f,0.f);

		TCollisionPointInstanceListIterator itMain = m_BodyPointInstanceList.begin();
		for (; itMain != m_BodyPointInstanceList.end(); ++itMain)
		{
			CDynamicSphereInstanceVector & c_rMainSphereVector = (*itMain).SphereInstanceVector;
			for (DWORD i = 0; i < c_rMainSphereVector.size(); ++i)
			{
				CDynamicSphereInstance & c_rMainSphere = c_rMainSphereVector[i];
				c_rMainSphere.v3Position =c_rMainSphere.v3LastPosition;
			}
		}*/
	}
	else
	{

		float move_length = Vec3Length(&m_v3Movement);
		if (move_length>gc_fActorSlideMoveSpeed)
			m_v3Movement*=gc_fActorSlideMoveSpeed/move_length;

		TCollisionPointInstanceListIterator itMain = m_BodyPointInstanceList.begin();
		for (; itMain != m_BodyPointInstanceList.end(); ++itMain)
		{
			CDynamicSphereInstanceVector & c_rMainSphereVector = (*itMain).SphereInstanceVector;
			for (DWORD i = 0; i < c_rMainSphereVector.size(); ++i)
			{
				CDynamicSphereInstance & c_rMainSphere = c_rMainSphereVector[i];

				TCollisionPointInstanceList::const_iterator itOpp = c_pActorInstance->m_BodyPointInstanceList.begin();
				for(;itOpp != c_pActorInstance->m_BodyPointInstanceList.end();++itOpp)
				{
					CSphereCollisionInstance s;
					s.GetAttribute().fRadius=itOpp->SphereInstanceVector[0].fRadius;
					s.GetAttribute().v3Position=itOpp->SphereInstanceVector[0].v3Position;
					Vector3 v3Delta = s.GetCollisionMovementAdjust(c_rMainSphere);
					m_v3Movement+=v3Delta;
					c_rMainSphere.v3Position+=v3Delta;

					if (v3Delta.x !=0.0f || v3Delta.y !=0.0f || v3Delta.z !=0.0f )
					{
						move_length = Vec3Length(&m_v3Movement);
						if (move_length>gc_fActorSlideMoveSpeed)
						{
							m_v3Movement*=gc_fActorSlideMoveSpeed/move_length;
							c_rMainSphere.v3Position = c_rMainSphere.v3LastPosition;
							c_rMainSphere.v3Position+=m_v3Movement;
						}
					}
				}
			}
		}
	}
}


void CActorInstance::__AdjustCollisionMovement(const CGraphicObjectInstance * c_pGraphicObjectInstance)
{
	if (m_pkHorse)
	{
		m_pkHorse->__AdjustCollisionMovement(c_pGraphicObjectInstance);
		return;
	}

	// Body�� �ϳ����� �����մϴ�.

	if (m_v3Movement.x == 0.0f && m_v3Movement.y == 0.0f && m_v3Movement.z == 0.0f)
		return;

	float move_length = Vec3Length(&m_v3Movement);
	if (move_length>gc_fActorSlideMoveSpeed)
		m_v3Movement*=gc_fActorSlideMoveSpeed/move_length;

	TCollisionPointInstanceListIterator itMain = m_BodyPointInstanceList.begin();
	for (; itMain != m_BodyPointInstanceList.end(); ++itMain)
	{
		CDynamicSphereInstanceVector & c_rMainSphereVector = (*itMain).SphereInstanceVector;
		for (DWORD i = 0; i < c_rMainSphereVector.size(); ++i)
		{
			CDynamicSphereInstance & c_rMainSphere = c_rMainSphereVector[i];

			Vector3 v3Delta = c_pGraphicObjectInstance->GetCollisionMovementAdjust(c_rMainSphere);
			m_v3Movement+=v3Delta;
			c_rMainSphere.v3Position+=v3Delta;

			if (v3Delta.x !=0.0f || v3Delta.y !=0.0f || v3Delta.z !=0.0f )
			{
				move_length = Vec3Length(&m_v3Movement);
				if (move_length>gc_fActorSlideMoveSpeed)
				{
					m_v3Movement*=gc_fActorSlideMoveSpeed/move_length;
					c_rMainSphere.v3Position = c_rMainSphere.v3LastPosition;
					c_rMainSphere.v3Position+=m_v3Movement;
				}
			}

			/*if (c_pObjectInstance->CollisionDynamicSphere(c_rMainSphere))
			{
				const Vector3 & c_rv3Position = c_pObjectInstance->GetPosition();
				//if (GetVector3Distance(c_rMainSphere.v3Position, c_rv3Position) <
				//	GetVector3Distance(c_rMainSphere.v3LastPosition, c_rv3Position))
				{
					return TRUE;
				}

				return FALSE;
			}*/
		}
	}
}

BOOL CActorInstance::IsMovement()
{
	if (m_pkHorse)
		if (m_pkHorse->IsMovement())
			return TRUE;

	if (0.0f != m_v3Movement.x)
		return TRUE;
	if (0.0f != m_v3Movement.y)
		return TRUE;
	if (0.0f != m_v3Movement.z)
		return TRUE;

	return FALSE;
}
#ifdef RACE_HEIGHT
float CActorInstance::GetHeight()
{
	// For PC characters, use bounding box directly with scale applied
	if (IsPC())
	{
#ifdef ENABLE_OBJ_SCALLING
		return CGraphicThingInstance::GetHeight(true);
#else
		return CGraphicThingInstance::GetHeight();
#endif
	}

	// For non-PC (mobs, mounts, NPCs), use cached UNIFORM height to prevent jumping during animations
	DWORD dwRace = GetRace();
	float fRaceHeight = CRaceManager::instance().GetRaceHeight(dwRace);
	
	if (fRaceHeight == 0.0f)
	{
		// Cache base (unscaled) height only - scale is applied below
#ifdef ENABLE_OBJ_SCALLING
		fRaceHeight = CGraphicThingInstance::GetHeight(false);
#else
		fRaceHeight = CGraphicThingInstance::GetHeight();
#endif
		if (fRaceHeight > 0.0f)
		{
			CRaceManager::instance().SetRaceHeight(dwRace, fRaceHeight);
		}
	}

#ifdef ENABLE_OBJ_SCALLING
	{
		const Vector3& vtScale = GetScale();
		if (vtScale.z > 0.0f && vtScale.z != 1.0f)
			fRaceHeight *= vtScale.z;
	}
#endif

	return fRaceHeight;
}
#else
float CActorInstance::GetHeight()
{
#ifdef ENABLE_OBJ_SCALLING
	return CGraphicThingInstance::GetHeight(true);
#else
	return CGraphicThingInstance::GetHeight();
#endif
}
#endif

bool CActorInstance::IntersectDefendingSphere()
{
	for (TCollisionPointInstanceList::iterator it = m_DefendingPointInstanceList.begin(); it != m_DefendingPointInstanceList.end(); ++it)
	{
		CDynamicSphereInstanceVector & rSphereInstanceVector = (*it).SphereInstanceVector;

		CDynamicSphereInstanceVector::iterator it2 = rSphereInstanceVector.begin();
		for (; it2 != rSphereInstanceVector.end(); ++it2)
		{
			CDynamicSphereInstance & rInstance = *it2;
			Vector3 v3SpherePosition = rInstance.v3Position;
			float fRadius = rInstance.fRadius;

			Vector3 v3Orig;
			Vector3 v3Dir;
			float fRange;
			ms_Ray.GetStartPoint(&v3Orig);
			ms_Ray.GetDirection(&v3Dir, &fRange);

			Vector3 v3Distance = v3Orig - v3SpherePosition;
			float b = Vec3Dot(&v3Dir, &v3Distance);
			float c = Vec3Dot(&v3Distance, &v3Distance) - fRadius*fRadius;

			if (b*b - c >= 0)
				return true;
		}
	}
	return false;
}

bool CActorInstance::__IsMountingHorse()
{
	return NULL != m_pkHorse;
}

void CActorInstance::MountHorse(CActorInstance * pkHorse)
{
	m_pkHorse = pkHorse;

	if (m_pkHorse)
	{
		m_pkHorse->SetCurPixelPosition(NEW_GetCurPixelPositionRef());
		m_pkHorse->SetRotation(GetRotation());
		m_pkHorse->SetAdvancingRotation(GetRotation());
	}
}

void CActorInstance::__CreateTree(const char * c_szFileName)
{
	__DestroyTree();

	CAthTreeForestDX11& rkForest=CAthTreeForestDX11::Instance();
	m_pkTree=rkForest.CreateInstance(m_x, m_y, m_z, GetCaseCRC32(c_szFileName, strlen(c_szFileName)), c_szFileName);
}

void CActorInstance::__DestroyTree()
{
	if (!m_pkTree)
		return;

	CAthTreeForestDX11::Instance().DeleteInstance(m_pkTree);
	m_pkTree = nullptr;
}

void CActorInstance::__SetTreePosition(float fx, float fy, float fz)
{
	if (!m_pkTree)
		return;
	if (m_x == fx && m_y == fy && m_z == fz)
		return;

	m_pkTree->SetPosition(fx, fy, fz);
	m_pkTree->UpdateBoundingSphere();
	m_pkTree->UpdateCollisionData();
}

void CActorInstance::ClearAttachingEffect()
{
	__ClearAttachingEffect();
}

void CActorInstance::Destroy()
{
	ClearFlyTargeter();

	m_HitDataMap.clear();
	m_MotionDeque.clear();

	if (m_pAttributeInstance)
	{
		m_pAttributeInstance->Clear();
		CAttributeInstance::Delete(m_pAttributeInstance);
		m_pAttributeInstance = NULL;
	}

	__ClearAttachingEffect();

	CGraphicThingInstance::Clear();

	__DestroyWeaponTrace();
	__DestroyTree();
	//m_PhysicsObject.SetActorInstance(NULL);


	__Initialize();
}

void CActorInstance::__InitializeRotationData()
{
	m_fAtkDirRot = 0.0f;
	m_fcurRotation = 0.0f;
	m_rotBegin = 0.0f;
	m_rotEnd = 0.0f;
	m_rotEndTime = 0.0f;
	m_rotBeginTime = 0.0f;
	m_rotBlendTime = 0.0f;
	m_fAdvancingRotation = 0.0f;
	m_rotX = 0.0f;
	m_rotY = 0.0f;
}


void CActorInstance::__InitializeStateData()
{
	m_bEffectInitialized = false;

	m_isPreInput = FALSE;
	m_isNextPreInput = FALSE;

	m_isSleep = FALSE;
	m_isParalysis = FALSE;
	m_isFaint = FALSE;
	m_isRealDead = FALSE;
	m_isWalking = FALSE;
	m_isMain = FALSE;
	m_isStun = FALSE;
	m_isHiding = FALSE;
	m_bSuppressMotionHide = FALSE;
	m_isResistFallen = FALSE;

	m_iRenderMode = RENDER_MODE_NORMAL;
	m_fAlphaValue = 0.0f;
	m_AddColor = Color(0.0f, 0.0f, 0.0f, 1.0f);

	m_dwMtrlColor=0xffffffff;
	m_dwMtrlAlpha=0xff000000;

#ifdef ENABLE_ENTITY_OUTLINE
	m_bOutlineEnabled = false;
	m_dwOutlineColor = 0;
	m_fOutlineScale = 1.0f;
#endif

	m_dwBattleHitEffectID = 0;
	m_dwBattleAttachEffectID = 0;
}

void CActorInstance::__InitializeMotionData()
{
	m_wcurMotionMode = CRaceMotionData::MODE_GENERAL;
	m_wcurComboType = 0;

	m_fReachScale=1.0f;
	m_fMovSpd=1.0f;
	m_fAtkSpd=1.0f;

	m_fInvisibleTime = 0.0f;

	m_kSplashArea.isEnableHitProcess=TRUE;
	m_kSplashArea.uSkill=0;
	m_kSplashArea.MotionKey=0;
	m_kSplashArea.fDisappearingTime = 0.0f;
	m_kSplashArea.SphereInstanceVector.clear();
	m_kSplashArea.HittedInstanceMap.clear();

	memset(&m_kCurMotNode, 0, sizeof(m_kCurMotNode));

	m_dwStoneMotEvtKey = 0;
	m_uStoneMotEvtFiredMask = 0;
	m_vecStoneMotionEftIDs.clear();

	__ClearCombo();
}

void CActorInstance::__Initialize()
{
	m_pkCurRaceMotionData=NULL;
	m_pkCurRaceData=NULL;
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	m_pkCurRaceDataStoneShapeEvent = NULL;
#endif
	m_pkHorse=NULL;
	m_pkTree=NULL;
	m_fMountSeatEaseZ = 0.0f;
	m_fMountSeatEaseStartZ = 0.0f;
	m_fMountSeatEaseElapsed = 0.0f;
	m_fMountSeatEaseDuration = 0.0f;
	m_bMountSeatEaseAttach = false;

#ifdef ENABLE_FLY_MOUNT
	m_isFlying = FALSE;
	m_fFlyingHeight = 0.0f;
	m_fCurrentHeight = 0.0f;
	m_isFlyLower = FALSE;
#endif

	m_fOwnerBaseTime=0.0f;

	m_eActorType = TYPE_PC;
	m_eRace = 0;

#ifdef ENABLE_GRAPHIC_ON_OFF
	m_bEffectStatus = true;
	m_bRenderStatus = true;
#endif
	m_bCrowdLodFxHidden = false;
	m_dwAttachingUpdateIntervalMs = 0;
	m_dwLastAttachingUpdateMsec = 0;

	m_bRankIndex = 0;

	m_eShape = 0;
	m_eHair = 0;

	m_dwSelfVID = 0;
	m_dwOwnerVID = 0;

	m_pkEventHandler =  NULL;

	m_PhysicsObject.Initialize();

	m_pAttributeInstance = NULL;

	m_pFlyEventHandler = 0;

	m_v3FishingPosition = Vector3(0.0f, 0.0f, 0.0f);
	m_iFishingEffectID = -1;

	m_pkHorse = NULL;

	__InitializePositionData();
	__InitializeRotationData();
	__InitializeMotionData();
	__InitializeStateData();
	__InitializeCollisionData();

	__BlendAlpha_Initialize();

	ClearFlyTargeter();

#ifdef ENABLE_SKILL_COLOR_SYSTEM
	memset(m_dwSkillColor, 0, sizeof(m_dwSkillColor));
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	m_dwWeaponTraceColor = 0;
#endif

#ifdef ENABLE_OBJ_SCALLING
	for (int i = 0; i < CRaceData::PART_MAX_NUM; ++i)
	{
		m_v3PartScale[i] = Vector3(1.0f, 1.0f, 1.0f);
		m_v3PartPosition[i] = Vector3(0.0f, 0.0f, 0.0f);
		m_bHasPartScale[i] = false;
		m_bHasPartPosition[i] = false;
	}
#endif

}

CActorInstance::CActorInstance()
{
	__Initialize();
	m_PhysicsObject.SetActorInstance(this);
}

CActorInstance::~CActorInstance()
{
	Destroy();
}


bool CActorInstance::IsMountRace(DWORD dwRace)
{
	// #MOUNT# ADD HERE - mount nou in IsMount(): case XXXXX:  (search: #MOUNT#)
	switch (dwRace)
	{
		case 20109:
		case 20110:
		case 20111:
		case 20112:
		case 20113:
		case 20244:
		case 20245:
		case 20246:
		case 20247:
		case 32002:
		case 32003:
		case 32004:
		case 32005:
		case 32006:
		case 32007:
		case 32009:
		case 32010:
		case 32011:
		case 32012:
		case 32013:
		case 32014:
		case 32015:
		case 32016:
		case 32017:
		case 32018:
		case 32019:
		case 32020:
		case 32021:
		case 32022:
		case 32023:
		case 32024:
		case 32025:
		case 32026:
		case 32027:
		case 32028:
		case 65002:
		case 65003:
		case 65004:
		case 65005:
		case 32029:
		case 32030:
		case 32031:
		case 32032:
		case 32033:
		case 32034:
		case 32035:
		case 32036:
		case 20142:
		case 20143:
		case 36000: // halloween_2024_skeleton
		case 36001: // halloween_2024_skeleton_2
		// #MOUNT# <- adauga case-uri noi deasupra acestei linii (IsMount)
		case 40003: // Turbo Surfboard
		case 40004:
		case 40005:
			return true;
	}
	return false;
}

bool CActorInstance::IsMount()
{
	return IsMountRace(GetRace());
}

#ifdef ENABLE_NEW_PET_SYSTEM
bool CActorInstance::IsPet()
{
	if (TYPE_PET == m_eActorType)
		return true;
	return false;
}
bool CActorInstance::IsNewPet()
{
	if (TYPE_PET != m_eActorType)
		return false;

	switch (GetRace())
	{
		case 34041:
		case 34042:
		case 34045:
		case 34046:
		case 34049:
		case 34050:
		case 34053:
		case 34054:
		case 34036:
		case 34037:
		case 34064:
		case 34065:
		case 34073:
		case 34074:
		case 34075:
		case 34076:
		case 34080:
		case 34081:
		case 34082:
		case 34083:
		case 34047:
		case 34048:
		case 34077:
		case 34078:
			return true;
	}
	return false;
}
#endif

#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
void CActorInstance::ResetRaceDataStoneShapeEvent()
{
	m_pkCurRaceDataStoneShapeEvent = NULL;
}

bool CActorInstance::SetRaceDataStoneShapeEvent(DWORD dwRace)
{
	if (CRaceManager::Instance().GetRaceDataPointer(dwRace, &m_pkCurRaceDataStoneShapeEvent))
		return true;

	ResetRaceDataStoneShapeEvent();
	return false;
}
#endif

