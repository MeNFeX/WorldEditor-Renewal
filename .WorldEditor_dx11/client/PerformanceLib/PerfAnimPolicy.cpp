#include "StdAfx.h"
#include "PerfAnimPolicy.h"

#if PERF_SYSTEM_ENABLED()

CPerfAnimPolicy::CPerfAnimPolicy()
	: m_aniFpsCap(0)
	, m_wantDeformSplit(false)
{
}

void CPerfAnimPolicy::BeginFrame(const SPerfCrowdPolicy& crowd)
{
	m_aniFpsCap = crowd.crowdAniFpsCap;
	m_wantDeformSplit = crowd.preferDeformListSplit;
}


#endif
