#include "StdAfx.h"
#include "PerfDeformMonitor.h"

#if PERF_SYSTEM_ENABLED()

CPerfDeformMonitor::CPerfDeformMonitor()
{
	BeginFrame();
	m_lastVerts = 0;
	m_lastFull = 0;
	m_lastSkipShared = 0;
	m_lastSkipClean = 0;
	m_lastSkipCs = 0;
	m_lastAtlasHits = 0;
	m_lastAtlasMisses = 0;
}

void CPerfDeformMonitor::BeginFrame()
{
	m_verts = 0;
	m_fullDeforms = 0;
	m_skipShared = 0;
	m_skipClean = 0;
	m_skipCs = 0;
	m_atlasHits = 0;
	m_atlasMisses = 0;
}

void CPerfDeformMonitor::EndFrame()
{
	m_lastVerts = m_verts;
	m_lastFull = m_fullDeforms;
	m_lastSkipShared = m_skipShared;
	m_lastSkipClean = m_skipClean;
	m_lastSkipCs = m_skipCs;
	m_lastAtlasHits = m_atlasHits;
	m_lastAtlasMisses = m_atlasMisses;
}

void CPerfDeformMonitor::NoteFullDeform(uint32_t vertexCount)
{
	++m_fullDeforms;
	m_verts += vertexCount;
}

void CPerfDeformMonitor::NoteSkipSharedPose()
{
	++m_skipShared;
}

void CPerfDeformMonitor::NoteSkipCleanPose()
{
	++m_skipClean;
}

void CPerfDeformMonitor::NoteSkipCsPath()
{
	++m_skipCs;
}

void CPerfDeformMonitor::NoteAtlasHit()
{
	++m_atlasHits;
}

void CPerfDeformMonitor::NoteAtlasMiss()
{
	++m_atlasMisses;
}

float CPerfDeformMonitor::GetPressure() const
{
	const uint32_t v = (m_lastVerts > 0) ? m_lastVerts : m_verts;
	const float p = (float)v / 1500000.0f;
	if (p < 0.0f) return 0.0f;
	if (p > 1.0f) return 1.0f;
	return p;
}

#endif
