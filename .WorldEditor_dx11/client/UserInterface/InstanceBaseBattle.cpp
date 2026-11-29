#include "StdAfx.h"
#include "InstanceBase.h"
#include "PythonBackground.h"
#include "PythonCharacterManager.h"
#include "../PRTerrainLib/Terrain.h"
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_BLOOD_EFFECT)
#include "../EffectLib/EffectManager.h"
#include "../GameLib/FlyingObjectManager.h"
#include "../GameLib/MapManager.h"
#include "../SphereLib/frustum.h"
#endif
#ifdef __AUTO_HUNT__
#include "PythonPlayer.h"
#endif
#ifdef ENABLE_DEBUG_OVERLAY
#include "MobTraceDebug.h"
#endif

float NEW_UnsignedDegreeToSignedDegree(float fUD)
{
	float fSD;
	if (fUD>180.0f)
		fSD=-(360.0f-fUD);
	else if (fUD<-180.0f)
		fSD=+(360.0f+fUD);
	else
		fSD=fUD;

	return fSD;
}

float NEW_GetSignedDegreeFromDirPixelPosition(const TPixelPosition& kPPosDir)
{
	Vector3 vtDir(kPPosDir.x, -kPPosDir.y, kPPosDir.z);
	Vector3 vtDirNormal;
	Vec3Normalize(&vtDirNormal, &vtDir);

	Vector3 vtDirNormalStan(0, -1, 0);
	float fDirRot = ToDegree(acosf(Vec3Dot(&vtDirNormal, &vtDirNormalStan)));

	if (vtDirNormal.x<0.0f)
		fDirRot=-fDirRot;

	return fDirRot;
}

bool CInstanceBase::IsFlyTargetObject()
{
	return m_GraphicThingInstance.IsFlyTargetObject();
}

float CInstanceBase::GetFlyTargetDistance()
{
	return m_GraphicThingInstance.GetFlyTargetDistance();
}

void CInstanceBase::ClearFlyTargetInstance()
{
	m_GraphicThingInstance.ClearFlyTarget();
}

void CInstanceBase::SetFlyTargetInstance(CInstanceBase& rkInstDst)
{
// NOTE : NEW_Attack �� Target�� �ٲܶ� ���⼭ ���� �Ǿ���� - [levites]
//	if (isLock())
//		return;

	m_GraphicThingInstance.SetFlyTarget(rkInstDst.GetGraphicThingInstancePtr());
}

void CInstanceBase::AddFlyTargetPosition(const TPixelPosition& c_rkPPosDst)
{
	m_GraphicThingInstance.AddFlyTarget(c_rkPPosDst);
}

void CInstanceBase::AddFlyTargetInstance(CInstanceBase& rkInstDst)
{
	m_GraphicThingInstance.AddFlyTarget(rkInstDst.GetGraphicThingInstancePtr());
}


float CInstanceBase::NEW_GetDistanceFromDestInstance(CInstanceBase& rkInstDst)
{
	TPixelPosition kPPosDst;
	rkInstDst.NEW_GetPixelPosition(&kPPosDst);

	return NEW_GetDistanceFromDestPixelPosition(kPPosDst);
}

float CInstanceBase::NEW_GetDistanceFromDestPixelPosition(const TPixelPosition& c_rkPPosDst)
{
	TPixelPosition kPPosCur;
	NEW_GetPixelPosition(&kPPosCur);

	TPixelPosition kPPosDir;
	kPPosDir=c_rkPPosDst-kPPosCur;

	return NEW_GetDistanceFromDirPixelPosition(kPPosDir);
}

float CInstanceBase::NEW_GetDistanceFromDirPixelPosition(const TPixelPosition& c_rkPPosDir)
{
	return sqrtf(c_rkPPosDir.x*c_rkPPosDir.x+c_rkPPosDir.y*c_rkPPosDir.y);
}

float CInstanceBase::NEW_GetRotation()
{
	float fCurRot=GetRotation();
	return NEW_UnsignedDegreeToSignedDegree(fCurRot);
}

float CInstanceBase::NEW_GetRotationFromDirPixelPosition(const TPixelPosition& c_rkPPosDir)
{
	return NEW_GetSignedDegreeFromDirPixelPosition(c_rkPPosDir);
}

float CInstanceBase::NEW_GetRotationFromDestPixelPosition(const TPixelPosition& c_rkPPosDst)
{
	TPixelPosition kPPosCur;
	NEW_GetPixelPosition(&kPPosCur);

	TPixelPosition kPPosDir;
	kPPosDir=c_rkPPosDst-kPPosCur;

	return NEW_GetRotationFromDirPixelPosition(kPPosDir);
}

float CInstanceBase::NEW_GetRotationFromDestInstance(CInstanceBase& rkInstDst)
{
	TPixelPosition kPPosDst;
	rkInstDst.NEW_GetPixelPosition(&kPPosDst);

	return NEW_GetRotationFromDestPixelPosition(kPPosDst);
}

void CInstanceBase::NEW_GetRandomPositionInFanRange(CInstanceBase& rkInstTarget, TPixelPosition* pkPPosDst)
{
	float fDstDirRot=NEW_GetRotationFromDestInstance(rkInstTarget);

	float fRot=frandom(fDstDirRot-10.0f, fDstDirRot+10.0f);

	Matrix kMatRot;
	MatrixRotationZ(&kMatRot, ToRadian(-fRot));

	Vector3 v3Src(0.0f, 8000.0f, 0.0f);
	Vector3 v3Pos;
	Vec3TransformCoord(&v3Pos, &v3Src, &kMatRot);

	const TPixelPosition& c_rkPPosCur=NEW_GetCurPixelPositionRef();
	//const TPixelPosition& c_rkPPosFront=rkInstTarget.NEW_GetCurPixelPositionRef();

	pkPPosDst->x=c_rkPPosCur.x+v3Pos.x;
	pkPPosDst->y=c_rkPPosCur.y+v3Pos.y;
	pkPPosDst->z=__GetBackgroundHeight(c_rkPPosCur.x, c_rkPPosCur.y);
}

bool CInstanceBase::NEW_GetFrontInstance(CInstanceBase ** ppoutTargetInstance, float fDistance)
{
	const float HALF_FAN_ROT_MIN = 10.0f;
	const float HALF_FAN_ROT_MAX = 50.0f;
	const float HALF_FAN_ROT_MIN_DISTANCE = 1000.0f;
	const float RPM = (HALF_FAN_ROT_MAX-HALF_FAN_ROT_MIN)/HALF_FAN_ROT_MIN_DISTANCE;

	float fDstRot=NEW_GetRotation();

	std::multimap<float, CInstanceBase*> kMap_pkInstNear;
	{
		CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
		CPythonCharacterManager::CharacterIterator i;
		for(i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd(); ++i)
		{
			CInstanceBase* pkInstEach=*i;
			if (pkInstEach==this)
				continue;

			if (!IsAttackableInstance(*pkInstEach))
				continue;

			if (NEW_GetDistanceFromDestInstance(*pkInstEach) > fDistance)
				continue;

			float fEachInstDistance=min(NEW_GetDistanceFromDestInstance(*pkInstEach), HALF_FAN_ROT_MIN_DISTANCE);
			float fEachInstDirRot=NEW_GetRotationFromDestInstance(*pkInstEach);

			float fHalfFanRot=(HALF_FAN_ROT_MAX-HALF_FAN_ROT_MIN)-RPM*fEachInstDistance+HALF_FAN_ROT_MIN;

			float fMinDstDirRot=fDstRot-fHalfFanRot;
			float fMaxDstDirRot=fDstRot+fHalfFanRot;

			if (fEachInstDirRot>=fMinDstDirRot && fEachInstDirRot<=fMaxDstDirRot)
				kMap_pkInstNear.insert(std::multimap<float, CInstanceBase*>::value_type(fEachInstDistance, pkInstEach));
		}
	}

	if (kMap_pkInstNear.empty())
		return false;

	*ppoutTargetInstance = kMap_pkInstNear.begin()->second;

	return true;
}

// 2004.07.21.levites - ���ĺ� ���� Ÿ�� ����
bool CInstanceBase::NEW_GetInstanceVectorInFanRange(float fSkillDistance, CInstanceBase& rkInstTarget, std::vector<CInstanceBase*>* pkVct_pkInst)
{
	const float HALF_FAN_ROT_MIN = 20.0f;
	const float HALF_FAN_ROT_MAX = 40.0f;
	const float HALF_FAN_ROT_MIN_DISTANCE = 1000.0f;
	const float RPM = (HALF_FAN_ROT_MAX-HALF_FAN_ROT_MIN)/HALF_FAN_ROT_MIN_DISTANCE;

	float fDstDirRot=NEW_GetRotationFromDestInstance(rkInstTarget);

	// 2004.07.24.myevan - ���ĺ� ������ �ִ� ������ ����
	std::multimap<float, CInstanceBase*> kMap_pkInstNear;
	{
		CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
		CPythonCharacterManager::CharacterIterator i;
		for(i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd(); ++i)
		{
			CInstanceBase* pkInstEach=*i;
			if (pkInstEach==this)
				continue;

			// 2004.07.25.myevan - ���� ��츸 �߰��Ѵ�
			if (!IsAttackableInstance(*pkInstEach))
				continue;

			// 2004.07.21.levites - ���ĺ� ���� Ÿ�� ����
			if (m_GraphicThingInstance.IsClickableDistanceDestInstance(pkInstEach->m_GraphicThingInstance, fSkillDistance))
			{
				float fEachInstDistance=min(NEW_GetDistanceFromDestInstance(*pkInstEach), HALF_FAN_ROT_MIN_DISTANCE);
				float fEachInstDirRot=NEW_GetRotationFromDestInstance(*pkInstEach);

				float fHalfFanRot=(HALF_FAN_ROT_MAX-HALF_FAN_ROT_MIN)-RPM*fEachInstDistance+HALF_FAN_ROT_MIN;

				float fMinDstDirRot=fDstDirRot-fHalfFanRot;
				float fMaxDstDirRot=fDstDirRot+fHalfFanRot;

				if (fEachInstDirRot>=fMinDstDirRot && fEachInstDirRot<=fMaxDstDirRot)
					kMap_pkInstNear.insert(std::multimap<float, CInstanceBase*>::value_type(fEachInstDistance, pkInstEach));
			}
		}
	}

	{
		std::multimap<float, CInstanceBase*>::iterator i=kMap_pkInstNear.begin();
		for (i=kMap_pkInstNear.begin(); i!=kMap_pkInstNear.end(); ++i)
			pkVct_pkInst->push_back(i->second);
	}

	if (pkVct_pkInst->empty())
		return false;

	return true;
}

bool CInstanceBase::NEW_GetInstanceVectorInCircleRange(float fSkillDistance, std::vector<CInstanceBase*>* pkVct_pkInst)
{
	std::multimap<float, CInstanceBase*> kMap_pkInstNear;

	{
		CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
		CPythonCharacterManager::CharacterIterator i;
		for(i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd(); ++i)
		{
			CInstanceBase* pkInstEach=*i;

			// �ڽ��� ��� �߰����� �ʴ´�
			if (pkInstEach==this)
				continue;

			// ���� ��츸 �߰��Ѵ�
			if (!IsAttackableInstance(*pkInstEach))
				continue;

			if (m_GraphicThingInstance.IsClickableDistanceDestInstance(pkInstEach->m_GraphicThingInstance, fSkillDistance))
			{
				float fEachInstDistance=NEW_GetDistanceFromDestInstance(*pkInstEach);
				kMap_pkInstNear.insert(std::make_pair(fEachInstDistance, pkInstEach));
			}
		}
	}

	{
		std::multimap<float, CInstanceBase*>::iterator i=kMap_pkInstNear.begin();
		for (i=kMap_pkInstNear.begin(); i!=kMap_pkInstNear.end(); ++i)
			pkVct_pkInst->push_back(i->second);
	}

	if (pkVct_pkInst->empty())
		return false;

	return true;
}

BOOL CInstanceBase::NEW_IsClickableDistanceDestPixelPosition(const TPixelPosition& c_rkPPosDst)
{
	float fDistance=NEW_GetDistanceFromDestPixelPosition(c_rkPPosDst);

	if (fDistance>150.0f)
		return FALSE;

	return TRUE;
}

BOOL CInstanceBase::NEW_IsClickableDistanceDestInstance(CInstanceBase& rkInstDst)
{
	float fDistance = 150.0f;

	if (IsBowMode())
		fDistance = __GetBowRange();

	if (rkInstDst.IsNPC())
		fDistance = 500.0f;

	if (rkInstDst.IsResource())
		fDistance = 100.0f;

	return m_GraphicThingInstance.IsClickableDistanceDestInstance(rkInstDst.m_GraphicThingInstance, fDistance);
}

bool CInstanceBase::NEW_UseSkill(UINT uSkill, UINT uMot, UINT uMotLoopCount, bool isMovingSkill)
{
	if (IsDead())
		return false;

	if (IsStun())
		return false;

	if (IsKnockDown())
		return false;

	
	if (isMovingSkill)
	{
		if (!IsWalking())
			StartWalking();

		m_isGoing = TRUE;
	}
	else
	{
		if (IsWalking())
			EndWalking();

		m_isGoing = FALSE;
	}

	float fCurRot=m_GraphicThingInstance.GetTargetRotation();
	SetAdvancingRotation(fCurRot);

#ifdef __SKILL_COSTUME__
	m_GraphicThingInstance.InterceptOnceMotion(CRaceMotionData::NAME_SKILL + CheckSkillMotion(uMot), 0.1f, uSkill, 1.0f);
#else
	m_GraphicThingInstance.InterceptOnceMotion(CRaceMotionData::NAME_SKILL + uMot, 0.1f, uSkill, 1.0f);
#endif

	m_GraphicThingInstance.__OnUseSkill(uMot, uMotLoopCount, isMovingSkill);

	if (uMotLoopCount > 0)
		m_GraphicThingInstance.SetMotionLoopCount(uMotLoopCount);

	return true;
}

void CInstanceBase::NEW_Attack()
{
	float fDirRot=GetRotation();
	NEW_Attack(fDirRot);
}

void CInstanceBase::NEW_Attack(float fDirRot)
{
	if (IsDead())
		return;

	if (IsStun())
		return;

	if (IsKnockDown())
		return;

	if (IsUsingSkill())
		return;

	if (IsWalking())
		EndWalking();

	m_isGoing = FALSE;

	if (IsPoly())
	{
		InputNormalAttack(fDirRot);
	}
	else
	{
		if (m_kHorse.IsMounting())
		{
			InputComboAttack(fDirRot);
		}
		else
		{
			InputComboAttack(fDirRot);
		}
	}
}


void CInstanceBase::NEW_AttackToDestPixelPositionDirection(const TPixelPosition& c_rkPPosDst)
{
	float fDirRot=NEW_GetRotationFromDestPixelPosition(c_rkPPosDst);

	NEW_Attack(fDirRot);
}

bool CInstanceBase::NEW_AttackToDestInstanceDirection(CInstanceBase& rkInstDst, IFlyEventHandler* pkFlyHandler)
{
	return NEW_AttackToDestInstanceDirection(rkInstDst);
}

bool CInstanceBase::NEW_AttackToDestInstanceDirection(CInstanceBase& rkInstDst)
{
	TPixelPosition kPPosDst;
	rkInstDst.NEW_GetPixelPosition(&kPPosDst);
	NEW_AttackToDestPixelPositionDirection(kPPosDst);

	return true;
}

void CInstanceBase::AttackProcess()
{
	if (!m_GraphicThingInstance.CanCheckAttacking())
		return;

	CInstanceBase* pkInstLast = NULL;
	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();

	if (!__IsMainInstance() && !IsPC())
	{
		CInstanceBase* pkInstMain = rkChrMgr.GetMainInstancePtr();
		if (pkInstMain && pkInstMain != this && IsAttackableInstance(*pkInstMain))
		{
			if (CheckAttacking(*pkInstMain))
				pkInstLast = pkInstMain;
		}
	}
	else
	{
		// Squared distance — avoid sqrt×N while swing-checking dense metin packs.
		static const float MAX_ATTACK_CHECK_DISTANCE_SQ = 520.0f * 520.0f;

		TPixelPosition kPPosSelf;
		NEW_GetPixelPosition(&kPPosSelf);

		CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin();
		while (rkChrMgr.CharacterInstanceEnd() != i)
		{
			CInstanceBase* pkInstEach = *i;
			++i;

			if (pkInstEach == this)
				continue;

			if (pkInstEach->IsDead())
				continue;

			if (!IsAttackableInstance(*pkInstEach))
				continue;

			TPixelPosition kPPosEach;
			pkInstEach->NEW_GetPixelPosition(&kPPosEach);
			const float dx = kPPosEach.x - kPPosSelf.x;
			const float dy = kPPosEach.y - kPPosSelf.y;
			if (dx * dx + dy * dy > MAX_ATTACK_CHECK_DISTANCE_SQ)
				continue;

			if (CheckAttacking(*pkInstEach))
				pkInstLast = pkInstEach;
		}
	}

	if (pkInstLast)
		m_dwLastDmgActorVID = pkInstLast->GetVirtualID();
}

void CInstanceBase::InputNormalAttack(float fAtkDirRot)
{
	m_GraphicThingInstance.InputNormalAttackCommand(fAtkDirRot);
}

void CInstanceBase::InputComboAttack(float fAtkDirRot)
{
	m_GraphicThingInstance.InputComboAttackCommand(fAtkDirRot);
	__ComboProcess();
}

void CInstanceBase::RunNormalAttack(float fAtkDirRot)
{
	EndGoing();
	m_GraphicThingInstance.NormalAttack(fAtkDirRot);
}

void CInstanceBase::RunComboAttack(float fAtkDirRot, DWORD wMotionIndex)
{
	EndGoing();
	m_GraphicThingInstance.ComboAttack(wMotionIndex, fAtkDirRot);
}

// ���ϰ� TRUE�� �����ΰ��� �ִ�
BOOL CInstanceBase::CheckAdvancing()
{
#ifdef __MOVIE_MODE__
	if (IsMovieMode())
		return FALSE;
#endif
	// if (IsBuffi())
		// return false;
	
	if (!__IsMainInstance() && !IsAttacking())
	{
		if (IsPC() && IsWalking())
		{
			CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
			for(CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd();++i)
			{
				CInstanceBase* pkInstEach=*i;
				if (pkInstEach==this)
					continue;
				if (!pkInstEach->IsDoor())
					continue;

				if (m_GraphicThingInstance.TestActorCollision(pkInstEach->GetGraphicThingInstanceRef()))
				{
					BlockMovement();
					return true;
				}
			}
		}
		return FALSE;
	}

#ifdef __AUTO_HUNT__
	if (HasAffect(AFFECT_AUTO_HUNT) || (__IsMainInstance() && CPythonPlayer::Instance().GetAutoHuntStatus()))
		return FALSE;
#endif
	if (m_GraphicThingInstance.CanSkipCollision() && !IsAttacking())
		return FALSE;
	BOOL bUsingSkill = m_GraphicThingInstance.IsUsingSkill();

	m_dwAdvActorVID = 0;
	UINT uCollisionCount=0;

	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	for(CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd();++i)
	{
		CInstanceBase* pkInstEach=*i;
		if (pkInstEach==this)
			continue;

		if (pkInstEach->IsPC() && !IsAttacking() && !pkInstEach->IsAttacking())
			continue;

#ifdef ENABLE_MOBS_WITHOUT_COLLISIONS
		if (pkInstEach->IsEnemy())
			continue;
#endif

		CActorInstance& rkActorSelf=m_GraphicThingInstance;
		CActorInstance& rkActorEach=pkInstEach->GetGraphicThingInstanceRef();

		if( bUsingSkill && !rkActorEach.IsDoor() )
			continue;
		CInstanceBase* pkInstBase = rkChrMgr.GetInstancePtr(rkActorEach.GetVirtualID());
		if (pkInstBase)
		{
			if ((pkInstBase->HasAffect(AFFECT_INVISIBILITY) || pkInstBase->HasAffect(AFFECT_EUNHYEONG)) && !__MainCanSeeHiddenThing())
				continue;
		}

		if (rkActorSelf.TestActorCollision(rkActorEach))
		{
			if (pkInstEach->IsPC())
				pkInstEach->__DisableSkipCollision();

			uCollisionCount++;
			if (uCollisionCount == 2)
			{
				rkActorSelf.BlockMovement();
				return TRUE;
			}
			rkActorSelf.AdjustDynamicCollisionMovement(&rkActorEach);

			if (rkActorSelf.TestActorCollision(rkActorEach))
			{
				rkActorSelf.BlockMovement();
				return TRUE;
			}
			else
			{
				NEW_MoveToDestPixelPositionDirection(NEW_GetDstPixelPositionRef());
			}
		}
	}

	// �ʼӼ� üũ
	CPythonBackground& rkBG=CPythonBackground::Instance();
	const Vector3 & rv3Position = m_GraphicThingInstance.GetPosition();
	const Vector3 & rv3MoveDirection = m_GraphicThingInstance.GetMovementVectorRef();

	// NOTE : ���� �̵� �Ÿ��� ũ�ٸ� �ɰ��� ���� ���� �Ӽ��� üũ�� ����
	//        ���� ������ ���� 10.0f�� ������ �Ÿ� - [levites]
	int iStep = int(Vec3Length(&rv3MoveDirection) / 10.0f);
	Vector3 v3CheckStep = rv3MoveDirection / float(iStep);
	Vector3 v3CheckPosition = rv3Position;
	for (int j = 0; j < iStep; ++j)
	{
		v3CheckPosition += v3CheckStep;

		// Check
		if (rkBG.isAttrOn(v3CheckPosition.x, -v3CheckPosition.y, CTerrainImpl::ATTRIBUTE_BLOCK))
		{
			BlockMovement();
			//return TRUE;
		}
	}

	// Check
	Vector3 v3NextPosition = rv3Position + rv3MoveDirection;
	if (rkBG.isAttrOn(v3NextPosition.x, -v3NextPosition.y, CTerrainImpl::ATTRIBUTE_BLOCK))
	{
		BlockMovement();
		return TRUE;
	}

	return FALSE;
}

BOOL CInstanceBase::CheckAttacking(CInstanceBase& rkInstVictim)
{
	if (IsInSafe())
		return FALSE;

	if (rkInstVictim.IsInSafe())
		return FALSE;

#ifdef __MOVIE_MODE__
	return FALSE;
#endif

	if (!m_GraphicThingInstance.AttackingProcess(rkInstVictim.m_GraphicThingInstance))
		return FALSE;

	return TRUE;
}

BOOL CInstanceBase::isNormalAttacking()
{
	return m_GraphicThingInstance.isNormalAttacking();
}

BOOL CInstanceBase::isComboAttacking()
{
	return m_GraphicThingInstance.isComboAttacking();
}

BOOL CInstanceBase::IsUsingSkill()
{
	return m_GraphicThingInstance.IsUsingSkill();
}

BOOL CInstanceBase::IsUsingMovingSkill()
{
	return m_GraphicThingInstance.IsUsingMovingSkill();
}

BOOL CInstanceBase::CanCancelSkill()
{
	return m_GraphicThingInstance.CanCancelSkill();
}

BOOL CInstanceBase::CanAttackHorseLevel()
{
	if (!IsMountingHorse())
		return FALSE;

	return m_kHorse.CanAttack();
}

bool CInstanceBase::IsAffect(UINT uAffect)
{
	return m_kAffectFlagContainer.IsSet(uAffect);
}

MOTION_KEY CInstanceBase::GetNormalAttackIndex()
{
	return m_GraphicThingInstance.GetNormalAttackIndex();
}

DWORD CInstanceBase::GetComboIndex()
{
	return m_GraphicThingInstance.GetComboIndex();
}

float CInstanceBase::GetAttackingElapsedTime()
{
	return m_GraphicThingInstance.GetAttackingElapsedTime();
}

void CInstanceBase::ProcessHitting(DWORD dwMotionKey, CInstanceBase * pVictimInstance)
{
	assert(!"-_-" && "CInstanceBase::ProcessHitting");
	//m_GraphicThingInstance.ProcessSucceedingAttacking(dwMotionKey, pVictimInstance->m_GraphicThingInstance);
}

void CInstanceBase::ProcessHitting(DWORD dwMotionKey, BYTE byEventIndex, CInstanceBase * pVictimInstance)
{
	assert(!"-_-" && "CInstanceBase::ProcessHitting");
	//m_GraphicThingInstance.ProcessSucceedingAttacking(dwMotionKey, byEventIndex, pVictimInstance->m_GraphicThingInstance);
}

void CInstanceBase::GetBlendingPosition(TPixelPosition * pPixelPosition)
{
	m_GraphicThingInstance.GetBlendingPosition(pPixelPosition);
}

void CInstanceBase::SetBlendingPosition(const TPixelPosition & c_rPixelPosition)
{
	m_GraphicThingInstance.SetBlendingPosition(c_rPixelPosition);
}

void CInstanceBase::ServerAttack(DWORD dwVID)
{
	m_GraphicThingInstance.ServerAttack(dwVID);
}

BOOL CInstanceBase::ProcessingClientAttack(DWORD dwVID)
{
	return m_GraphicThingInstance.ProcessingClientAttack(dwVID);
}

float CInstanceBase::GetBlendingRemainTime()
{
	return m_GraphicThingInstance.GetBlendingRemainTime();
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////

void CInstanceBase::Revive()
{
	m_isGoing=FALSE;
	m_GraphicThingInstance.Revive();

	__AttachHorseSaddle();
}

void CInstanceBase::Stun()
{
	NEW_Stop();
	m_GraphicThingInstance.Stun();

	__AttachEffect(EFFECT_STUN);
}

void CInstanceBase::Die()
{
	__DetachHorseSaddle();

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Enemies stay on VS_INST until despawn (IsEligibleForSkinnedInstancedRender).
	// Clearing SkipCS here forced a one-frame solo mesh_ps path without durable
	// ForceDiffuse → sphere/sun specular washed fur on kill (pale snout/paws).
	// Only drop shared-pose; leave SkipCS for ApplySkinnedInstDeformSkip next Deform.
	{
		CActorInstance& rkActor = m_GraphicThingInstance;
		const DWORD lodCount = rkActor.GetLODControllerCount();
		const bool bEnemyKeepVsInst = IsEnemy() && !IsPC() && !IsStone();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
			pMI->SetSkipSharedPoseDeform(false);
#ifdef ENABLE_MESH_DEFORM_CS
			if (!bEnemyKeepVsInst)
			{
				pMI->SetSkipMeshDeformCS(false);
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				pMI->ClearMeshDeformBatchBinding();
#endif
			}
#endif
		}
#ifdef ENABLE_DEBUG_OVERLAY
		if (IsEnemy() && !IsPC() && !IsStone() && CMobTraceDebug::Instance().IsEnabled())
			CMobTraceDebug::Instance().Push(GetVirtualID(), "DIE", "kept SkipCS for VS_INST mot=%u",
				rkActor.GetCurMotionType());
#endif
	}
#endif

	// if (IsAffect(AFFECT_SPAWN))
		// __AttachEffect(EFFECT_SPAWN_DISAPPEAR);

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_BLOOD_EFFECT)
	if (Frustum::Instance().bloodLevel == 0)
	{
		if (!IsStone())
		{
			CEffectManager& rkEftMgr = CEffectManager::Instance();
			const Vector3& c_rv3Pos = m_GraphicThingInstance.GetPosition();
			// Cap blood MSE per frame — uncapped CreateEffect caused kill-frame spikes.
#ifdef ENABLE_FIX_MOBS_LAG
			float fScale = 1.0f;
			if (!rkEftMgr.AcquireCombatEffectSpawn(c_rv3Pos, true, &fScale))
			{
				// Already spilled hit-blood this frame / too many kills — skip Die blood.
			}
			else
#endif
			{
				float fGrountHeight = CFlyingManager::Instance().GetMapManagerPtr()->GetHeight(c_rv3Pos.x, c_rv3Pos.y);
				float randomFloat = frandom(-10.0f, 50.0f);
				float randomFloat2 = frandom(-15.0f, -30.0f);
				float randomFlotRotation = frandom(0.0f, 360.0f);

				if (IsIceBlood())
				{
					if (frandom(0.0f, 1.0f) < 0.5f)
						rkEftMgr.CreateEffect("d:/ymir work/zone/plechi_env/halloween/effects/bloodIce/blood.mse", Vector3(c_rv3Pos.x + randomFloat, c_rv3Pos.y + randomFloat2, fGrountHeight), Vector3(0.0f, 0.0f, randomFlotRotation));
					else
						rkEftMgr.CreateEffect("d:/ymir work/zone/plechi_env/halloween/effects/bloodIce/bloodjtx.mse", Vector3(c_rv3Pos.x + randomFloat, c_rv3Pos.y + randomFloat2, fGrountHeight), Vector3(0.0f, 0.0f, randomFlotRotation));
				}
				else if (IsTreeBlood())
				{
					if (frandom(0.0f, 1.0f) < 0.5f)
						rkEftMgr.CreateEffect("d:/ymir work/zone/plechi_env/halloween/effects/bloodTree/blood.mse", Vector3(c_rv3Pos.x + randomFloat, c_rv3Pos.y + randomFloat2, fGrountHeight), Vector3(0.0f, 0.0f, randomFlotRotation));
					else
						rkEftMgr.CreateEffect("d:/ymir work/zone/plechi_env/halloween/effects/bloodTree/bloodjtx.mse", Vector3(c_rv3Pos.x + randomFloat, c_rv3Pos.y + randomFloat2, fGrountHeight), Vector3(0.0f, 0.0f, randomFlotRotation));
				}
				else
				{
					if (frandom(0.0f, 1.0f) < 0.5f)
						rkEftMgr.CreateEffect("d:/ymir work/zone/plechi_env/halloween/effects/blood.mse", Vector3(c_rv3Pos.x + randomFloat, c_rv3Pos.y + randomFloat2, fGrountHeight), Vector3(0.0f, 0.0f, randomFlotRotation));
					else
						rkEftMgr.CreateEffect("d:/ymir work/zone/plechi_env/halloween/effects/bloodjtx.mse", Vector3(c_rv3Pos.x + randomFloat, c_rv3Pos.y + randomFloat2, fGrountHeight), Vector3(0.0f, 0.0f, randomFlotRotation));
				}
			}
		}
	}
#endif

	// 2004.07.25.����Ʈ �Ⱥٴ� �����ذ�
	////////////////////////////////////////
	__ClearAffects();
	////////////////////////////////////////

	OnUnselected();
	OnUntargeted();

#ifdef __AUTO_HUNT__
	if (__IsMainInstance() && CPythonPlayer::Instance().GetAutoHuntStatus())
		CPythonPlayer::Instance().SetAutoHuntDieCheck(12);
#endif

	m_dwDeadDeformFrames = 0;
	// Finish any pending SPAWN keyframes without re-firing, then start DEAD
	// (metinstone_blow.msa — shatter into pieces). Stay alive until GC Destroy
	// so blow.msa + motion EFFECTS can play; do NOT hard-delete here.
	if (IsStone())
	{
		m_GraphicThingInstance.SkipMotionEventsToEnd();
		// Race MSM loop (metinstone_loop_2_*.mse — blue/aqua smoke) is Attach
		// INFINITE and only cleared on Destroy. GC remove often arrives 10–15s
		// later → smoke hangs after shatter. Strip it now; DEAD MSE re-attaches
		// blow FX after InterceptOnceMotion.
		m_GraphicThingInstance.ClearAttachingEffect();
	}
	m_GraphicThingInstance.Die();
}

void CInstanceBase::Hide()
{
	m_GraphicThingInstance.SetAlphaValue(0.0f);
	m_GraphicThingInstance.BlendAlphaValue(0.0f, 0.1f);
}

void CInstanceBase::Show()
{
	m_GraphicThingInstance.SetAlphaValue(1.0f);
	m_GraphicThingInstance.BlendAlphaValue(1.0f, 0.1f);
}