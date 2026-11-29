#include "StdAfx.h"
#include "ModelInstance.h"
#include "Model.h"
#include "GrannyApiLock.h"

CRITICAL_SECTION CGrannyApiLock::ms_cs;
volatile bool CGrannyApiLock::ms_bInit = false;

static inline bool GrannyModelInstancePtrOk(const granny_model_instance* p)
{
	// 0x1 / other near-null garbage passes `if (p)` and crashes in Granny (binding_cache).
	return p != nullptr && reinterpret_cast<uintptr_t>(p) >= 0x10000u;
}

void CGrannyModelInstance::CopyMotion(CGrannyModelInstance * pModelInstance, bool bIsFreeSourceControl)
{
	if (!pModelInstance || !pModelInstance->IsMotionPlaying())
		return;
	if (!GrannyModelInstancePtrOk(m_pgrnModelInstance))
		return;

	CGrannyApiLock grannyLock;
	if (m_pgrnCtrl)
		GrannyFreeControl(m_pgrnCtrl);

	float localTime = GetLocalTime();
	m_pgrnAni = pModelInstance->m_pgrnAni;
	if (!m_pgrnAni)
		return;
	m_pgrnCtrl = GrannyPlayControlledAnimation(localTime, m_pgrnAni, m_pgrnModelInstance);

	if (!m_pgrnCtrl)
		return;

	GrannySetControlSpeed(m_pgrnCtrl, GrannyGetControlSpeed(pModelInstance->m_pgrnCtrl));
	GrannySetControlLoopCount(m_pgrnCtrl, GrannyGetControlLoopCount(pModelInstance->m_pgrnCtrl));

	GrannySetControlEaseIn(m_pgrnCtrl, true);
	GrannySetControlEaseOut(m_pgrnCtrl, false);

	GrannySetControlRawLocalClock(m_pgrnCtrl, GrannyGetControlRawLocalClock(pModelInstance->m_pgrnCtrl));

	GrannyFreeControlOnceUnused(m_pgrnCtrl);

	if (bIsFreeSourceControl)
	{
		GrannyFreeControl(pModelInstance->m_pgrnCtrl);
		pModelInstance->m_pgrnCtrl = NULL;
	}

#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
	MarkPoseDirty();
#endif
}

bool CGrannyModelInstance::IsMotionPlaying()
{
	if (!m_pgrnCtrl)
		return false;

	if (GrannyControlIsComplete(m_pgrnCtrl))
		return false;

	return true;
}

void CGrannyModelInstance::SetMotionPointer(const CGrannyMotion * pMotion, float blendTime, int loopCount, float speedRatio)
{
	// TEST
	if (!m_pgrnWorldPoseReal)
		return;
	// END_OF_TEST
	if (!pMotion)
		return;

	granny_model_instance * pgrnModelInstance = m_pgrnModelInstance;
	if (!GrannyModelInstancePtrOk(pgrnModelInstance))
		return;

	// Motion change invalidates cached rest pose (DeformNoSkinStatic).
	m_bRestWorldPoseReady = false;
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
	MarkPoseDirty();
#endif

	float localTime = GetLocalTime();
	CGrannyApiLock grannyLock;

	bool isFirst=false;
	if (m_pgrnCtrl)
	{
		GrannySetControlEaseOutCurve(m_pgrnCtrl, localTime, localTime + blendTime, 1.0f, 1.0f, 0.0f, 0.0f);

		GrannySetControlEaseIn(m_pgrnCtrl, false);
		GrannySetControlEaseOut(m_pgrnCtrl, true);

		GrannyCompleteControlAt(m_pgrnCtrl, localTime + blendTime);
		GrannyFreeControlIfComplete(m_pgrnCtrl);
	}
	else
	{
		isFirst=true;
	}

	m_pgrnAni = pMotion->GetGrannyAnimationPointer();
	if (!m_pgrnAni)
		return;
	m_pgrnCtrl = GrannyPlayControlledAnimation(localTime, m_pgrnAni, pgrnModelInstance);
	if (!m_pgrnCtrl)
		return;

	GrannySetControlSpeed(m_pgrnCtrl, speedRatio);
	GrannySetControlLoopCount(m_pgrnCtrl, loopCount);

	if (isFirst)
	{
		GrannySetControlEaseIn(m_pgrnCtrl, false);
		GrannySetControlEaseOut(m_pgrnCtrl, false);
	}
	else
	{
		GrannySetControlEaseIn(m_pgrnCtrl, true);
		GrannySetControlEaseOut(m_pgrnCtrl, false);
		if (blendTime > 0.0f)
			GrannySetControlEaseInCurve(m_pgrnCtrl, localTime, localTime + blendTime, 0.0f, 0.0f, 1.0f, 1.0f);
	}

	//GrannyEaseControlIn(m_pgrnCtrl, blendTime, false);
	GrannyFreeControlOnceUnused(m_pgrnCtrl);
	//Tracef("easeIn %f\n", blendTime);
}

void CGrannyModelInstance::ChangeMotionPointer(const CGrannyMotion* pMotion, int loopCount, float speedRatio)
{
	if (!pMotion)
		return;
	granny_model_instance * pgrnModelInstance = m_pgrnModelInstance;
	if (!GrannyModelInstancePtrOk(pgrnModelInstance))
		return;

#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
	MarkPoseDirty();
#endif

	float fSkipTime = 0.3f;
	float localTime = GetLocalTime() - fSkipTime;
	CGrannyApiLock grannyLock;

	if (m_pgrnCtrl)
	{
		GrannySetControlEaseIn(m_pgrnCtrl, false);
		GrannySetControlEaseOut(m_pgrnCtrl, false);
		GrannyCompleteControlAt(m_pgrnCtrl, localTime);
		GrannyFreeControlIfComplete(m_pgrnCtrl);
	}

	m_pgrnAni = pMotion->GetGrannyAnimationPointer();
	if (!m_pgrnAni)
		return;
	m_pgrnCtrl = GrannyPlayControlledAnimation(localTime, m_pgrnAni, pgrnModelInstance);
	if (!m_pgrnCtrl)
		return;

	GrannySetControlSpeed(m_pgrnCtrl, speedRatio);
	GrannySetControlLoopCount(m_pgrnCtrl, loopCount);
	GrannySetControlEaseIn(m_pgrnCtrl, false);
	GrannySetControlEaseOut(m_pgrnCtrl, false);

	GrannyFreeControlOnceUnused(m_pgrnCtrl);
}

void CGrannyModelInstance::SetMotionAtEnd()
{
	if (!m_pgrnCtrl)
		return;

	//Tracef("%f\n", endingTime);
	float endingTime = GrannyGetControlLocalDuration(m_pgrnCtrl);
	GrannySetControlRawLocalClock(m_pgrnCtrl, endingTime);
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
