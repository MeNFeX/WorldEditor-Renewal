#pragma once

#include "PerfConfig.h"
#include "PerfTypes.h"

#if PERF_SYSTEM_ENABLED()

// Maps alive-entity density → scheduling policy.
// Never hides characters, never strips VFX, never lowers texture quality.
class CPerfCrowdDirector
{
public:
	CPerfCrowdDirector();

	void ConfigureThresholds(uint32_t lightMax, uint32_t mediumMax, uint32_t heavyMax);
	void BeginFrame(uint32_t aliveEntities);

	const SPerfCrowdPolicy& GetPolicy() const { return m_policy; }
	EPerfCrowdTier GetTier() const { return m_policy.tier; }
	uint32_t GetAlive() const { return m_policy.aliveEntities; }

	SPerfFrameBudgetPlan BuildBudgetPlan(float frameTargetMs) const;

	static EPerfCrowdTier Classify(uint32_t alive, uint32_t lightMax, uint32_t mediumMax, uint32_t heavyMax);

private:
	void RebuildPolicy();

	uint32_t m_lightMax;
	uint32_t m_mediumMax;
	uint32_t m_heavyMax;
	SPerfCrowdPolicy m_policy;
};

#endif
