#include "StdAfx.h"
#include "PerfMeshDeformPolicy.h"

#if PERF_SYSTEM_ENABLED()

CPerfMeshDeformPolicy::CPerfMeshDeformPolicy()
	: m_enqueued(0)
	, m_skippedClean(0)
	, m_batchDispatches(0)
	, m_singleDispatches(0)
{
}

void CPerfMeshDeformPolicy::BeginFrame()
{
	m_enqueued = 0;
	m_skippedClean = 0;
	m_batchDispatches = 0;
	m_singleDispatches = 0;
}

void CPerfMeshDeformPolicy::NoteEnqueue()
{
	++m_enqueued;
}

void CPerfMeshDeformPolicy::NoteSkipClean()
{
	++m_skippedClean;
}

void CPerfMeshDeformPolicy::NoteBatchDispatch(uint32_t entities)
{
	++m_batchDispatches;
	(void)entities;
}

void CPerfMeshDeformPolicy::NoteSingleDispatch()
{
	++m_singleDispatches;
}

#endif
