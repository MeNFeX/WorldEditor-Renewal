#pragma once

#include "PerfConfig.h"
#include "PerfTypes.h"

#if PERF_SYSTEM_ENABLED()

// Per-frame soft budgets. TryConsume returns false when lane is exhausted —
// callers may defer non-critical prep work. Never used to drop visible meshes.
class CPerfFrameBudget
{
public:
	CPerfFrameBudget();

	void Reset(const SPerfFrameBudgetPlan& plan);
	void SetLaneBudget(EPerfBudgetLane lane, float ms);

	bool TryConsume(EPerfBudgetLane lane, float costMs);
	void ForceConsume(EPerfBudgetLane lane, float costMs);

	float GetLaneBudget(EPerfBudgetLane lane) const;
	float GetLaneUsed(EPerfBudgetLane lane) const;
	float GetLaneRemaining(EPerfBudgetLane lane) const;
	float GetTotalUsed() const;
	float GetFrameTargetMs() const { return m_plan.frameTargetMs; }
	float GetUsedPercent() const;

	const SPerfFrameBudgetPlan& GetPlan() const { return m_plan; }

private:
	SPerfFrameBudgetPlan m_plan;
	float m_used[(uint32_t)EPerfBudgetLane::Count];
};

#endif
