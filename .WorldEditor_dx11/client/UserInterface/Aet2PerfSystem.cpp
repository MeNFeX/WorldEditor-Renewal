#include "StdAfx.h"
#include "Aet2PerfSystem.h"

#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM

#include "InstanceBase.h"
#include "PythonCharacterManager.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/LODController.h"
#include "../GameLib/ActorInstance.h"
#include "../GameLib/RaceData.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#endif

CAet2PerfSystem& CAet2PerfSystem::Instance()
{
	static CAet2PerfSystem s;
	return s;
}

CAet2PerfSystem::CAet2PerfSystem()
	: m_dwFrame(0)
	, m_dwAlive(0)
	, m_dwPoseBankFollowers(0)
	, m_dwPoseBankDonors(0)
	, m_dwMountMotionSkipped(0)
	, m_dwMountDeformLite(0)
{
}

void CAet2PerfSystem::BeginFrame()
{
	++m_dwFrame;
	m_dwAlive = CPythonCharacterManager::Instance().GetAliveEntityCount();
	m_dwPoseBankFollowers = 0;
	m_dwPoseBankDonors = 0;
	m_dwMountMotionSkipped = 0;
	m_dwMountDeformLite = 0;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	// Bridge: AET2 remains mount-policy submodule; alive count feeds PerfSystem telemetry.
	if (CPerfSystem::Instance().IsInitialized())
		CPerfSystem::Instance().Telemetry().SetAliveEntities(m_dwAlive);
#endif
}

void CAet2PerfSystem::EndFrame()
{
}

bool CAet2PerfSystem::ShouldSkipMountGrannySample(CGrannyModelInstance* /*pHorseMI*/) const
{
	// Always sample — shared-pose skip on horses = frozen gallop / "replay".
	return false;
}

bool CAet2PerfSystem::ShouldSkipMountMotion(CInstanceBase& rider) const
{
	(void)rider;
	// Always Motion — IdlePoseBank skipMot left mounts stuck in RUN.
	return false;
}

#endif // ENABLE_AET2_PERF_SYSTEM
