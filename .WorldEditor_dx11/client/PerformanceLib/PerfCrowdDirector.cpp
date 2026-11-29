#include "StdAfx.h"
#include "PerfCrowdDirector.h"

#if PERF_SYSTEM_ENABLED()

#ifndef MOB_CROWD_ANI_THRESHOLD
#define MOB_CROWD_ANI_THRESHOLD 160
#endif

CPerfCrowdDirector::CPerfCrowdDirector()
	: m_lightMax(80)
	, m_mediumMax(160)
	, m_heavyMax(200)
{
	ZeroMemory(&m_policy, sizeof(m_policy));
	m_policy.tier = EPerfCrowdTier::Empty;
}

void CPerfCrowdDirector::ConfigureThresholds(uint32_t lightMax, uint32_t mediumMax, uint32_t heavyMax)
{
	if (lightMax == 0) lightMax = 80;
	if (mediumMax <= lightMax) mediumMax = lightMax + 80;
	if (heavyMax <= mediumMax) heavyMax = mediumMax + 160;
	m_lightMax = lightMax;
	m_mediumMax = mediumMax;
	m_heavyMax = heavyMax;
}

EPerfCrowdTier CPerfCrowdDirector::Classify(uint32_t alive, uint32_t lightMax, uint32_t mediumMax, uint32_t heavyMax)
{
	if (alive == 0)
		return EPerfCrowdTier::Empty;
	if (alive <= lightMax)
		return EPerfCrowdTier::Light;
	if (alive <= mediumMax)
		return EPerfCrowdTier::Medium;
	if (alive <= heavyMax)
		return EPerfCrowdTier::Heavy;
	return EPerfCrowdTier::Extreme;
}

void CPerfCrowdDirector::BeginFrame(uint32_t aliveEntities)
{
	m_policy.aliveEntities = aliveEntities;
	m_policy.tier = Classify(aliveEntities, m_lightMax, m_mediumMax, m_heavyMax);
	RebuildPolicy();
}

void CPerfCrowdDirector::RebuildPolicy()
{
	m_policy.crowdAniFpsCap = 0;
	m_policy.deformSkipMidDist = 0.0f;
	m_policy.deformSkipFarDist = 0.0f;
	m_policy.shadowCasterSoftMax = 0;
	m_policy.textTailSoftMax = 0;
	m_policy.preferShadowCasterCache = false;
	m_policy.preferDeformListSplit = false;
	m_policy.preferMeshDeformBatch = true;
	m_policy.preferMountSharedPose = false;
	m_policy.mountPoseBankMin = 0;
	m_policy.preferMobSharedPose = false;
	m_policy.mobSharedPoseMin = 0;
	m_policy.preferMetinFastPath = false;
	m_policy.metinFxShowDist = 0.0f;
	m_policy.metinFxCheckMs = 0;
	m_policy.preferHeavyGearLod = false;
	m_policy.heavyGearDist = 0.0f;
	m_policy.riderHideDist = 0.0f;

	switch (m_policy.tier)
	{
	case EPerfCrowdTier::Empty:
	case EPerfCrowdTier::Light:
		m_policy.preferMeshDeformBatch = true;
		break;

	case EPerfCrowdTier::Medium:
		m_policy.crowdAniFpsCap = 0;
		m_policy.preferShadowCasterCache = true;
		m_policy.preferDeformListSplit = true;
		m_policy.shadowCasterSoftMax = 16;
		m_policy.preferMetinFastPath = true;
		m_policy.metinFxCheckMs = 300;
		break;

	case EPerfCrowdTier::Heavy:
		m_policy.crowdAniFpsCap = 0;
		m_policy.preferShadowCasterCache = true;
		m_policy.preferDeformListSplit = true;
		m_policy.preferMeshDeformBatch = true;
		m_policy.shadowCasterSoftMax = 12;
		m_policy.textTailSoftMax = 0; // never hide PC names
		// OFF — SkipSharedPoseDeform on WAIT horses = tremor on stop + spike leave.
		m_policy.preferMountSharedPose = false;
		m_policy.mountPoseBankMin = 0;
		m_policy.preferMobSharedPose = false;
		m_policy.mobSharedPoseMin = 0;
		m_policy.preferMetinFastPath = true;
		m_policy.metinFxShowDist = 2800.0f;
		m_policy.metinFxCheckMs = 400;
		m_policy.preferHeavyGearLod = true;
		m_policy.heavyGearDist = 400.0f;
		m_policy.riderHideDist = 0.0f;
		break;

	case EPerfCrowdTier::Extreme:
		m_policy.crowdAniFpsCap = 0;
		m_policy.preferShadowCasterCache = true;
		m_policy.preferDeformListSplit = true;
		m_policy.preferMeshDeformBatch = true;
		m_policy.shadowCasterSoftMax = 6;
		m_policy.textTailSoftMax = 0; // never hide PC names
		m_policy.preferMountSharedPose = false;
		m_policy.mountPoseBankMin = 0;
		m_policy.preferMobSharedPose = false;
		m_policy.mobSharedPoseMin = 0;
		m_policy.preferMetinFastPath = true;
		m_policy.metinFxShowDist = 2200.0f; // Extreme: soft FX distance (combat local stays)
		m_policy.metinFxCheckMs = 500;
		// SkipAttach = aura/arrow; SkipHeavy = shine/FX only — never hair/weapon/sash.
		m_policy.preferHeavyGearLod = true;
		m_policy.heavyGearDist = 280.0f;
		m_policy.riderHideDist = 0.0f;
		break;

	default:
		break;
	}

	// If locale defines a crowd threshold, never cap ani below that density.
	if (m_policy.aliveEntities < (uint32_t)MOB_CROWD_ANI_THRESHOLD)
		m_policy.crowdAniFpsCap = 0;
}

SPerfFrameBudgetPlan CPerfCrowdDirector::BuildBudgetPlan(float frameTargetMs) const
{
	SPerfFrameBudgetPlan plan{};
	plan.frameTargetMs = (frameTargetMs > 1.0f) ? frameTargetMs : 16.67f;

	// Soft planning envelopes — ForceConsume still allowed for correctness work.
	switch (m_policy.tier)
	{
	case EPerfCrowdTier::Empty:
	case EPerfCrowdTier::Light:
		plan.laneMs[(uint32_t)EPerfBudgetLane::AnimUpdate] = 4.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Deform] = 6.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::GpuSkinSubmit] = 3.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Nameplates] = 2.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::ShadowPrep] = 1.5f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Particles] = 2.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Loading] = 2.0f;
		break;
	case EPerfCrowdTier::Medium:
		plan.laneMs[(uint32_t)EPerfBudgetLane::AnimUpdate] = 5.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Deform] = 7.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::GpuSkinSubmit] = 4.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Nameplates] = 2.5f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::ShadowPrep] = 2.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Particles] = 2.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Loading] = 1.5f;
		break;
	case EPerfCrowdTier::Heavy:
		plan.laneMs[(uint32_t)EPerfBudgetLane::AnimUpdate] = 6.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Deform] = 8.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::GpuSkinSubmit] = 5.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Nameplates] = 3.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::ShadowPrep] = 2.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Particles] = 2.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Loading] = 1.0f;
		break;
	case EPerfCrowdTier::Extreme:
	default:
		plan.laneMs[(uint32_t)EPerfBudgetLane::AnimUpdate] = 7.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Deform] = 9.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::GpuSkinSubmit] = 5.5f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Nameplates] = 3.5f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::ShadowPrep] = 2.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Particles] = 2.0f;
		plan.laneMs[(uint32_t)EPerfBudgetLane::Loading] = 0.5f;
		break;
	}
	return plan;
}

#endif
