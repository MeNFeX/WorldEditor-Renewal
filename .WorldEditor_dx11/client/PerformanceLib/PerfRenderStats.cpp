#include "StdAfx.h"
#include "PerfRenderStats.h"

#if PERF_SYSTEM_ENABLED()

CPerfRenderStats::CPerfRenderStats()
{
	BeginFrame();
}

void CPerfRenderStats::BeginFrame()
{
	m_drawCalls = 0;
	m_computeDispatches = 0;
	m_triangles = 0;
	m_textTailCount = 0;
	m_visibleCharacters = 0;
	m_skinnedInstances = 0;
	m_skinnedBones = 0;
}

void CPerfRenderStats::AddDrawCalls(uint32_t n) { m_drawCalls += n; }
void CPerfRenderStats::AddComputeDispatches(uint32_t n) { m_computeDispatches += n; }
void CPerfRenderStats::AddTriangles(uint32_t n) { m_triangles += n; }
void CPerfRenderStats::SetTextTailCount(uint32_t n) { m_textTailCount = n; }
void CPerfRenderStats::SetVisibleCharacters(uint32_t n) { m_visibleCharacters = n; }
void CPerfRenderStats::SetSkinnedInstances(uint32_t n) { m_skinnedInstances = n; }
void CPerfRenderStats::SetSkinnedBones(uint32_t n) { m_skinnedBones = n; }

#endif
