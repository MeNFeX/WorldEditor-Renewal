#include "StdAfx.h"
#include "PerfMapPerformance.h"

#if PERF_SYSTEM_ENABLED()

CPerfMapPerformance::CPerfMapPerformance()
	: m_tier(EPerfCrowdTier::Empty)
	, m_propNewDeformBudget(28)
	, m_preferRigidBatch(true)
	, m_treeLodNearLow(4500.0f)
	, m_treeLodMidLow(9000.0f)
	, m_treeLodFarLow(15000.0f)
	, m_treeLodNearHigh(6000.0f)
	, m_treeLodMidHigh(12000.0f)
	, m_treeLodFarHigh(20000.0f)
	, m_treeColorCullLow(28000.0f)
	, m_treeColorCullHigh(32000.0f)
	, m_treeShadowLow(14000.0f)
	, m_treeShadowHigh(26000.0f)
	, m_propDeforms(0)
	, m_propDeformDeferred(0)
	, m_mapFxUpdates(0)
	, m_mapFxStaggerSkips(0)
{
}

void CPerfMapPerformance::BeginFrame(const SPerfCrowdPolicy& policy)
{
	m_tier = policy.tier;
	m_propDeforms = 0;
	m_propDeformDeferred = 0;
	m_mapFxUpdates = 0;
	m_mapFxStaggerSkips = 0;
	m_preferRigidBatch = true;

	// Tree LOD/cull — independent of crowd; empty dense forests still need this.
	m_treeLodNearLow = 4500.0f;
	m_treeLodMidLow = 9000.0f;
	m_treeLodFarLow = 15000.0f;
	m_treeLodNearHigh = 6000.0f;
	m_treeLodMidHigh = 12000.0f;
	m_treeLodFarHigh = 20000.0f;
	m_treeColorCullLow = 28000.0f;
	m_treeColorCullHigh = 32000.0f;
	m_treeShadowLow = 14000.0f;
	m_treeShadowHigh = 26000.0f;

	// Locale baseline; denser tiers amortize NEW deforms more (props still draw).
#ifndef MAP_PROP_NEW_DEFORM_PER_FRAME
#define MAP_PROP_NEW_DEFORM_PER_FRAME 10
#endif
	uint32_t budget = (uint32_t)MAP_PROP_NEW_DEFORM_PER_FRAME;
	switch (policy.tier)
	{
	case EPerfCrowdTier::Empty:
	case EPerfCrowdTier::Light:
		if (budget < 24)
			budget = 24;
		break;
	case EPerfCrowdTier::Medium:
		m_treeLodNearLow = 5000.0f;
		m_treeLodMidLow = 10000.0f;
		m_treeLodFarLow = 17000.0f;
		m_treeColorCullLow = 28000.0f;
		break;
	case EPerfCrowdTier::Heavy:
		if (budget > 10)
			budget = 10;
		m_treeLodNearLow = 4800.0f;
		m_treeLodMidLow = 9500.0f;
		m_treeLodFarLow = 16000.0f;
		m_treeLodNearHigh = 6000.0f;
		m_treeLodMidHigh = 12000.0f;
		m_treeLodFarHigh = 20000.0f;
		m_treeColorCullLow = 28000.0f;
		m_treeColorCullHigh = 32000.0f;
		m_treeShadowLow = 12000.0f;
		m_treeShadowHigh = 22000.0f;
		break;
	case EPerfCrowdTier::Extreme:
	default:
		if (budget > 8)
			budget = 8;
		// Wide LOD + cull past fog — no hard pop of canopy/skyline.
		m_treeLodNearLow = 5000.0f;
		m_treeLodMidLow = 10000.0f;
		m_treeLodFarLow = 17000.0f;
		m_treeLodNearHigh = 6500.0f;
		m_treeLodMidHigh = 13000.0f;
		m_treeLodFarHigh = 22000.0f;
		m_treeColorCullLow = 28000.0f;
		m_treeColorCullHigh = 32000.0f;
		m_treeShadowLow = 12000.0f;
		m_treeShadowHigh = 22000.0f;
		break;
	}
	m_propNewDeformBudget = budget;
}

uint32_t CPerfMapPerformance::GetMapFxDensityMinRatio(uint32_t shownLastFrame) const
{
	// Still Show/Render every FX — only Update rate rises with density.
#ifndef MAP_FX_DENSITY_STAGGER_MED
#define MAP_FX_DENSITY_STAGGER_MED 100
#endif
#ifndef MAP_FX_DENSITY_STAGGER_HIGH
#define MAP_FX_DENSITY_STAGGER_HIGH 200
#endif
	uint32_t med = (uint32_t)MAP_FX_DENSITY_STAGGER_MED;
	uint32_t high = (uint32_t)MAP_FX_DENSITY_STAGGER_HIGH;

	// Under Extreme character load, stagger map FX Update earlier (map still full visual).
	if (m_tier >= EPerfCrowdTier::Extreme)
	{
		if (med > 60)
			med = 60;
		if (high > 120)
			high = 120;
	}
	else if (m_tier >= EPerfCrowdTier::Heavy)
	{
		if (med > 80)
			med = 80;
		if (high > 160)
			high = 160;
	}

	if (shownLastFrame >= high)
		return 3;
	if (shownLastFrame >= med)
		return 2;
	return 1;
}

bool CPerfMapPerformance::ShouldUpdateMapFx(uint32_t updateCount, uint32_t phaseSeed, uint32_t densityRatio) const
{
	if (densityRatio <= 1)
		return true;
	const uint32_t phase = phaseSeed % densityRatio;
	return (updateCount % densityRatio) == phase;
}

#endif
