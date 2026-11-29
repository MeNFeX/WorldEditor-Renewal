#include "StdAfx.h"
#include "PerfFrameBudget.h"

#if PERF_SYSTEM_ENABLED()

CPerfFrameBudget::CPerfFrameBudget()
{
	ZeroMemory(&m_plan, sizeof(m_plan));
	ZeroMemory(m_used, sizeof(m_used));
	m_plan.frameTargetMs = 16.67f;
}

void CPerfFrameBudget::Reset(const SPerfFrameBudgetPlan& plan)
{
	m_plan = plan;
	ZeroMemory(m_used, sizeof(m_used));
	if (m_plan.frameTargetMs <= 0.0f)
		m_plan.frameTargetMs = 16.67f;
}

void CPerfFrameBudget::SetLaneBudget(EPerfBudgetLane lane, float ms)
{
	const uint32_t i = (uint32_t)lane;
	if (i >= (uint32_t)EPerfBudgetLane::Count)
		return;
	m_plan.laneMs[i] = (ms > 0.0f) ? ms : 0.0f;
}

bool CPerfFrameBudget::TryConsume(EPerfBudgetLane lane, float costMs)
{
	const uint32_t i = (uint32_t)lane;
	if (i >= (uint32_t)EPerfBudgetLane::Count)
		return false;
	if (costMs < 0.0f)
		costMs = 0.0f;

	const float budget = m_plan.laneMs[i];
	if (budget <= 0.0f)
	{
		m_used[i] += costMs;
		return true; // uncapped lane
	}
	if (m_used[i] >= budget)
		return false;
	m_used[i] += costMs;
	return true;
}

void CPerfFrameBudget::ForceConsume(EPerfBudgetLane lane, float costMs)
{
	const uint32_t i = (uint32_t)lane;
	if (i >= (uint32_t)EPerfBudgetLane::Count)
		return;
	if (costMs < 0.0f)
		costMs = 0.0f;
	m_used[i] += costMs;
}

float CPerfFrameBudget::GetLaneBudget(EPerfBudgetLane lane) const
{
	const uint32_t i = (uint32_t)lane;
	return (i < (uint32_t)EPerfBudgetLane::Count) ? m_plan.laneMs[i] : 0.0f;
}

float CPerfFrameBudget::GetLaneUsed(EPerfBudgetLane lane) const
{
	const uint32_t i = (uint32_t)lane;
	return (i < (uint32_t)EPerfBudgetLane::Count) ? m_used[i] : 0.0f;
}

float CPerfFrameBudget::GetLaneRemaining(EPerfBudgetLane lane) const
{
	const uint32_t i = (uint32_t)lane;
	if (i >= (uint32_t)EPerfBudgetLane::Count)
		return 0.0f;
	const float budget = m_plan.laneMs[i];
	if (budget <= 0.0f)
		return 1.0e6f;
	const float rem = budget - m_used[i];
	return (rem > 0.0f) ? rem : 0.0f;
}

float CPerfFrameBudget::GetTotalUsed() const
{
	float sum = 0.0f;
	for (uint32_t i = 0; i < (uint32_t)EPerfBudgetLane::Count; ++i)
		sum += m_used[i];
	return sum;
}

float CPerfFrameBudget::GetUsedPercent() const
{
	if (m_plan.frameTargetMs <= 0.0f)
		return 0.0f;
	return (GetTotalUsed() * 100.0f) / m_plan.frameTargetMs;
}

#endif
