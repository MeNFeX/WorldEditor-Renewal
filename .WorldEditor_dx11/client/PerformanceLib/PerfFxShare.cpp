#include "StdAfx.h"
#include "PerfFxShare.h"

#if PERF_SYSTEM_ENABLED()

CPerfFxShare::CPerfFxShare()
	: m_wantShare(true)
	, m_shareMin(2)
	, m_uniqueSimStride(1)
	, m_farAmortizeDistSq(1500.0f * 1500.0f)
	, m_donors(0)
	, m_followers(0)
	, m_fullSims(0)
	, m_amortizedSkips(0)
{
}

void CPerfFxShare::BeginFrame(const SPerfCrowdPolicy& policy)
{
	m_donors = 0;
	m_followers = 0;
	m_fullSims = 0;
	m_amortizedSkips = 0;

	m_wantShare = true;
	m_shareMin = 2;
	m_uniqueSimStride = 1;
	m_farAmortizeDistSq = 1500.0f * 1500.0f;

	switch (policy.tier)
	{
	case EPerfCrowdTier::Empty:
	case EPerfCrowdTier::Light:
		// Quiet maps: full sim every frame.
		m_uniqueSimStride = 1;
		m_farAmortizeDistSq = 1500.0f * 1500.0f;
		break;
	case EPerfCrowdTier::Medium:
		// Distance-gated amortize ONLY beyond farSq — near FX stay full rate.
		// Render always draws last particle cloud (no hide).
		m_uniqueSimStride = 2;
		m_farAmortizeDistSq = 800.0f * 800.0f;
		break;
	case EPerfCrowdTier::Heavy:
		m_uniqueSimStride = 3;
		m_farAmortizeDistSq = 750.0f * 750.0f;
		break;
	case EPerfCrowdTier::Extreme:
	default:
		// FULL STRESS: far unique sim every 12th frame; near + shared donors full.
		// Render still draws last simulated cloud — locale UPDATE_CAP does the hard cut.
		m_uniqueSimStride = 12;
		m_farAmortizeDistSq = 250.0f * 250.0f;
		m_shareMin = 2;
		break;
	}

#if defined(ATTACHED_FX_SIM_SHARE_MIN) && (ATTACHED_FX_SIM_SHARE_MIN > 0)
	if ((uint32_t)ATTACHED_FX_SIM_SHARE_MIN > m_shareMin)
		m_shareMin = (uint32_t)ATTACHED_FX_SIM_SHARE_MIN;
#endif
}

#endif
