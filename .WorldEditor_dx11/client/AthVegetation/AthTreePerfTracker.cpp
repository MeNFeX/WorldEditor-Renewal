#include "StdAfx.h"
#include "AthTreePerfTracker.h"

#include "../eterLib/StateManager.h"
#include "../eterLib/ShaderManager.h"

CAthTreePerfTracker::CAthTreePerfTracker()
	: m_bEnabled(true)
	, m_bPassActive(false)
	, m_bShadowPass(false)
	, m_bNeedNewFrame(true)
	, m_bHasDisplay(false)
	, m_qpcFrequency(0)
	, m_passStartTicks(0)
	, m_sectionStartTicks(0)
	, m_activeSection(SECTION_ADVANCE)
	, m_bSectionActive(false)
	, m_sectionStartDraws(0)
	, m_sectionStartTris(0)
{
	LARGE_INTEGER freq;
	if (QueryPerformanceFrequency(&freq))
		m_qpcFrequency = (unsigned long long)freq.QuadPart;
}

unsigned long long CAthTreePerfTracker::QueryTicks() const
{
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	return (unsigned long long)now.QuadPart;
}

float CAthTreePerfTracker::TicksToMs(unsigned long long ticks) const
{
	if (!m_qpcFrequency)
		return 0.0f;
	return (float)((double)ticks * 1000.0 / (double)m_qpcFrequency);
}

DWORD CAthTreePerfTracker::SnapshotDraws() const
{
	return (DWORD)CShaderManager::GetSubsystemDrawCount();
}

DWORD CAthTreePerfTracker::SnapshotTris() const
{
	return STATEMANAGER.GetTriangleCount();
}

void CAthTreePerfTracker::AddSectionToBucket(SSpeedTreePassBucket& bucket, ESection section,
	float ms, DWORD draws, DWORD tris)
{
	switch (section)
	{
	case SECTION_ADVANCE:
		bucket.msAdvance += ms;
		break;
	case SECTION_BRANCHES:
		bucket.msBranches += ms;
		bucket.drawsBranches += draws;
		bucket.trisBranches += tris;
		break;
	case SECTION_FRONDS:
		bucket.msFronds += ms;
		bucket.drawsFronds += draws;
		bucket.trisFronds += tris;
		break;
	case SECTION_LEAVES:
		bucket.msLeaves += ms;
		bucket.drawsLeaves += draws;
		bucket.trisLeaves += tris;
		break;
	case SECTION_BILLBOARDS:
		bucket.msBillboards += ms;
		bucket.drawsBillboards += draws;
		bucket.trisBillboards += tris;
		break;
	default:
		break;
	}
}

void CAthTreePerfTracker::FinalizeBucket(SSpeedTreePassBucket& bucket)
{
	bucket.drawsTotal = bucket.drawsBranches + bucket.drawsFronds
		+ bucket.drawsLeaves + bucket.drawsBillboards;
	bucket.trisTotal = bucket.trisBranches + bucket.trisFronds
		+ bucket.trisLeaves + bucket.trisBillboards;

	const float timed = bucket.msAdvance + bucket.msBranches + bucket.msFronds
		+ bucket.msLeaves + bucket.msBillboards;
	if (bucket.msTotal > timed)
		bucket.msSetup = bucket.msTotal - timed;
	else
		bucket.msSetup = 0.0f;
}

void CAthTreePerfTracker::BeginPass(bool bShadowPass, bool bMiniMapPass)
{
	if (!m_bEnabled || bMiniMapPass)
	{
		m_bPassActive = false;
		return;
	}

	// New tree-frame starts after a completed color pass (typical: shadow → color).
	if (m_bNeedNewFrame)
	{
		m_accum.Reset();
		m_bNeedNewFrame = false;
	}

	if (bShadowPass)
		m_accum.shadow.Reset();
	else
		m_accum.color.Reset();

	m_bPassActive = true;
	m_bShadowPass = bShadowPass;
	m_bSectionActive = false;
	m_passStartTicks = QueryTicks();

	CShaderManager::ResetSubsystemDrawCount();
}

void CAthTreePerfTracker::EndPass()
{
	if (!m_bPassActive)
		return;

	if (m_bSectionActive)
		EndSection(m_activeSection);

	SSpeedTreePassBucket& bucket = m_bShadowPass ? m_accum.shadow : m_accum.color;
	const unsigned long long now = QueryTicks();
	if (now >= m_passStartTicks)
		bucket.msTotal += TicksToMs(now - m_passStartTicks);

	FinalizeBucket(bucket);

	m_bPassActive = false;

	m_accum.msGrandTotal = m_accum.color.msTotal + m_accum.shadow.msTotal;
	m_display = m_accum;
	m_bHasDisplay = true;

	// Color pass closes the frame so the next BeginPass clears accumulators.
	if (!m_bShadowPass)
		m_bNeedNewFrame = true;
}

void CAthTreePerfTracker::BeginSection(ESection section)
{
	if (!m_bPassActive)
		return;

	if (m_bSectionActive)
		EndSection(m_activeSection);

	m_activeSection = section;
	m_bSectionActive = true;
	m_sectionStartTicks = QueryTicks();
	CShaderManager::ResetSubsystemDrawCount();
	m_sectionStartDraws = 0;
	m_sectionStartTris = SnapshotTris();
}

void CAthTreePerfTracker::EndSection(ESection section)
{
	if (!m_bPassActive || !m_bSectionActive)
		return;

	const unsigned long long now = QueryTicks();
	float ms = 0.0f;
	if (now >= m_sectionStartTicks)
		ms = TicksToMs(now - m_sectionStartTicks);

	DWORD draws = 0;
	draws = SnapshotDraws();

	DWORD tris = 0;
	const DWORD trisNow = SnapshotTris();
	if (trisNow >= m_sectionStartTris)
		tris = trisNow - m_sectionStartTris;

	SSpeedTreePassBucket& bucket = m_bShadowPass ? m_accum.shadow : m_accum.color;
	AddSectionToBucket(bucket, section, ms, draws, tris);

	m_bSectionActive = false;
}

void CAthTreePerfTracker::SetInstanceCounts(DWORD mainTypes, DWORD total, DWORD visible)
{
	if (!m_bPassActive)
		return;

	SSpeedTreePassBucket& bucket = m_bShadowPass ? m_accum.shadow : m_accum.color;
	bucket.mainTreeTypes = mainTypes;
	bucket.instancesTotal = total;
	bucket.instancesVisible = visible;
	bucket.instancesCulled = (total > visible) ? (total - visible) : 0;
}
