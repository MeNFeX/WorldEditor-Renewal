#pragma once

#include "PerfConfig.h"
#include "PerfTypes.h"

#if PERF_SYSTEM_ENABLED()

#include "PerfFrameTelemetry.h"
#include "PerfFrameBudget.h"
#include "PerfCrowdDirector.h"
#include "PerfAdvisor.h"
#include "PerfDeformMonitor.h"

class CPerfMeshDeformPolicy;
class CPerfAnimPolicy;
class CPerfSceneJobs;
class CPerfResourceWorkingSet;
class CPerfRenderStats;
class CPerfFxShare;
class CPerfMapPerformance;

class CPerfSystem
{
public:
	static CPerfSystem& Instance();

	void Initialize();
	void Shutdown();

	void BeginFrame(uint32_t aliveEntities);
	void BeginFrame();
	void EndFrame();

	bool IsEnabled() const { return true; }
	bool IsInitialized() const { return m_bInitialized; }

	CPerfFrameTelemetry& Telemetry() { return m_telemetry; }
	const CPerfFrameTelemetry& Telemetry() const { return m_telemetry; }
	CPerfFrameBudget& Budget() { return m_budget; }
	const CPerfFrameBudget& Budget() const { return m_budget; }
	CPerfCrowdDirector& Crowd() { return m_crowd; }
	const CPerfCrowdDirector& Crowd() const { return m_crowd; }
	CPerfAdvisor& Advisor() { return m_advisor; }
	const CPerfAdvisor& Advisor() const { return m_advisor; }
	CPerfDeformMonitor& DeformMonitor() { return m_deformMon; }

	const SPerfFrameSnapshot& GetLastSnapshot() const { return m_telemetry.GetLastSnapshot(); }
	const SPerfHistoryStats& GetHistory() const { return m_telemetry.GetHistory(); }
	const SPerfCrowdPolicy& GetCrowdPolicy() const { return m_crowd.GetPolicy(); }
	const SPerfAdvice& GetAdvice() const { return m_advisor.GetAdvice(); }

	CPerfMeshDeformPolicy* MeshDeformPolicy() { return m_pMeshDeform; }
	CPerfAnimPolicy* AnimPolicy() { return m_pAnim; }
	CPerfSceneJobs* SceneJobs() { return m_pSceneJobs; }
	CPerfResourceWorkingSet* ResourceWorkingSet() { return m_pWorkingSet; }
	CPerfRenderStats* RenderStats() { return m_pRenderStats; }
	CPerfFxShare* FxShare() { return m_pFxShare; }
	CPerfMapPerformance* MapPerformance() { return m_pMapPerf; }
	// Alias name for clean Effect API (same object as FxShare).
	CPerfFxShare* EffectPerformance() { return m_pFxShare; }

	bool WantAttachedFxSimShare() const;
	uint32_t GetAttachedFxSimShareMin() const;
	uint32_t GetAttachedFxUniqueSimStride() const;
	float GetAttachedFxFarAmortizeDistSq() const;
	uint32_t GetMapPropNewDeformBudget() const;
	uint32_t GetMapFxDensityMinRatio(uint32_t shownLastFrame) const;

	uint32_t GetFrameIndex() const { return m_frameIndex; }
	uint32_t GetRecommendedCrowdAniFpsCap() const;
	uint32_t ScaleIdlePcStride(uint32_t baseStride) const;
	bool WantMountSharedPose() const;
	bool WantMobSharedPose() const;
	bool WantMetinFastPath() const;
	bool WantHeavyGearLod() const;
	uint32_t GetMountPoseBankMin() const;
	uint32_t GetMobSharedPoseMin() const;
	float GetHeavyGearDist() const;
	float GetRiderHideDist() const;
	float GetMetinFxShowDist() const;
	uint32_t GetMetinFxCheckMs() const;

private:
	CPerfSystem();
	~CPerfSystem();
	CPerfSystem(const CPerfSystem&) = delete;
	CPerfSystem& operator=(const CPerfSystem&) = delete;

	bool m_bInitialized;
	uint32_t m_frameIndex;
	uint32_t m_lastAlive;

	CPerfFrameTelemetry m_telemetry;
	CPerfFrameBudget m_budget;
	CPerfCrowdDirector m_crowd;
	CPerfAdvisor m_advisor;
	CPerfDeformMonitor m_deformMon;

	CPerfMeshDeformPolicy* m_pMeshDeform;
	CPerfAnimPolicy* m_pAnim;
	CPerfSceneJobs* m_pSceneJobs;
	CPerfResourceWorkingSet* m_pWorkingSet;
	CPerfRenderStats* m_pRenderStats;
	CPerfFxShare* m_pFxShare;
	CPerfMapPerformance* m_pMapPerf;
};

#define PERF_SYSTEM() CPerfSystem::Instance()
#define PERF_SYSTEM_ENABLED_RT() (CPerfSystem::Instance().IsInitialized())

#else

#define PERF_SYSTEM_ENABLED_RT() (false)

#endif
