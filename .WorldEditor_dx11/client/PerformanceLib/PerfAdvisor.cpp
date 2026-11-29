#include "StdAfx.h"
#include "PerfAdvisor.h"

#if PERF_SYSTEM_ENABLED()

CPerfAdvisor::CPerfAdvisor()
{
	ZeroMemory(&m_advice, sizeof(m_advice));
	m_advice.idlePcStrideMul = 100;
	m_advice.hint = "";
}

void CPerfAdvisor::BeginFrame(const SPerfCrowdPolicy& crowd, uint32_t lastDeformVerts, float lastDeformMs)
{
	ZeroMemory(&m_advice, sizeof(m_advice));
	m_advice.idlePcStrideMul = 100;
	m_advice.preferShadowCache = crowd.preferShadowCasterCache;
	m_advice.shadowSoftMax = crowd.shadowCasterSoftMax;
	m_advice.aniFpsCap = crowd.crowdAniFpsCap;
	m_advice.mountPoseBankMin = crowd.mountPoseBankMin;
	m_advice.preferMountSharedPose = crowd.preferMountSharedPose;
	m_advice.preferHeavyGearLod = crowd.preferHeavyGearLod;
	m_advice.hint = "";

	// Crowd scenes often sit at ~0.7–1.0M GR2 verts with deform ~4ms — treat that as Extreme pressure.
	const bool heavyVerts = (lastDeformVerts >= 600000u) || (lastDeformMs >= 3.5f);
	const bool extremeVerts = (lastDeformVerts >= 750000u) || (lastDeformMs >= 4.0f);
	m_advice.highDeformPressure = heavyVerts;

	switch (crowd.tier)
	{
	case EPerfCrowdTier::Medium:
		if (heavyVerts)
		{
			m_advice.idlePcStrideMul = 125;
			m_advice.hint = "deform pressure MED — idle PC stride +25%";
		}
		break;
	case EPerfCrowdTier::Heavy:
		m_advice.idlePcStrideMul = heavyVerts ? 175 : 140;
		m_advice.preferHeavyGearLod = crowd.preferHeavyGearLod;
		m_advice.preferMountSharedPose = false;
		m_advice.mountPoseBankMin = 0;
		m_advice.aniFpsCap = 0; // never — mount replay
		m_advice.hint = heavyVerts
			? "Heavy — FX amortize (no SkipSharedPose mounts)"
			: "crowd Heavy — FX amortize";
		break;
	case EPerfCrowdTier::Extreme:
		m_advice.idlePcStrideMul = extremeVerts ? 140 : 120;
		m_advice.preferMountSharedPose = false;
		m_advice.preferHeavyGearLod = true;
		m_advice.mountPoseBankMin = 0;
		m_advice.aniFpsCap = 0;
		if (m_advice.shadowSoftMax == 0 || m_advice.shadowSoftMax > 6)
			m_advice.shadowSoftMax = 6;
		m_advice.hint = "Extreme — SoftLOD remotes + attach LOD (atlas/mount share OFF)";
		break;
	default:
		if (lastDeformMs >= 5.0f)
		{
			m_advice.idlePcStrideMul = 125;
			m_advice.hint = "deform ms high — mild idle stride";
		}
		break;
	}
}

uint32_t CPerfAdvisor::ScaleIdlePcStride(uint32_t baseStride) const
{
	if (baseStride == 0)
		baseStride = 1;
	uint32_t s = (baseStride * m_advice.idlePcStrideMul) / 100u;
	if (s < baseStride)
		s = baseStride;
	if (s > 24u)
		s = 24u;
	return s;
}

#endif
