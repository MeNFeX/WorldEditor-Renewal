#include "StdAfx.h"
#include "PerfSystem.h"

#if PERF_SYSTEM_ENABLED()

#include "PerfMeshDeformPolicy.h"
#include "PerfAnimPolicy.h"
#include "PerfSceneJobs.h"
#include "PerfResourceWorkingSet.h"
#include "PerfRenderStats.h"
#include "PerfFxShare.h"
#include "PerfMapPerformance.h"
#include "PerfEffectPerformance.h"
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
#include "WaitCyclePoseAtlas.h"
#endif
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
#include "CrowdLogicScheduler.h"
#endif
#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE
#include "VsInstBonePaletteCache.h"
#endif
#ifdef ENABLE_TEXTURE_CACHE
#include "../EterLib/ResourceManager.h"
#endif
#include "../EterLib/Dx11PassProfiler.h"

CPerfSystem& CPerfSystem::Instance()
{
	static CPerfSystem s;
	return s;
}

CPerfSystem::CPerfSystem()
	: m_bInitialized(false)
	, m_frameIndex(0)
	, m_lastAlive(0)
	, m_pMeshDeform(nullptr)
	, m_pAnim(nullptr)
	, m_pSceneJobs(nullptr)
	, m_pWorkingSet(nullptr)
	, m_pRenderStats(nullptr)
	, m_pFxShare(nullptr)
	, m_pMapPerf(nullptr)
{
}

CPerfSystem::~CPerfSystem()
{
	Shutdown();
}

void CPerfSystem::Initialize()
{
	if (m_bInitialized)
		return;

	m_pMeshDeform = new CPerfMeshDeformPolicy();
	m_pAnim = new CPerfAnimPolicy();
	m_pSceneJobs = new CPerfSceneJobs();
	m_pWorkingSet = new CPerfResourceWorkingSet();
	m_pRenderStats = new CPerfRenderStats();
	m_pFxShare = new CPerfFxShare();
	m_pMapPerf = new CPerfMapPerformance();

	// Spend RAM for hit-rate: keep more textures/GR2-side resources resident (3.5 GB).
	if (m_pWorkingSet)
		m_pWorkingSet->SetBudgetBytes(3584ull * 1024ull * 1024ull);
#ifdef ENABLE_TEXTURE_CACHE
	// Decoded DDS pixel cache in system RAM — fewer GPU texture recreate spikes under Extreme.
	{
#ifndef TEXTURE_CACHE_MAX_MB
#define TEXTURE_CACHE_MAX_MB 1536
#endif
		CResourceManager::Instance().GetTextureCache().SetMaxMemoryMB((size_t)TEXTURE_CACHE_MAX_MB);
	}
#endif

#ifndef MOB_CROWD_ANI_THRESHOLD
#define MOB_CROWD_ANI_THRESHOLD 160
#endif
#if defined(PC_CROWD_EXTREME_ALIVE) && (PC_CROWD_EXTREME_ALIVE > 0)
	m_crowd.ConfigureThresholds(80, (uint32_t)MOB_CROWD_ANI_THRESHOLD, (uint32_t)PC_CROWD_EXTREME_ALIVE);
#else
	m_crowd.ConfigureThresholds(80, (uint32_t)MOB_CROWD_ANI_THRESHOLD, 200);
#endif
	// Profiler opt-in only — force-on every frame costs GPU even on empty maps.
	// F9 GfxPerf / dx11_pass_profile.enable turn it on (DONOTFLUSH resolve).
	CDx11PassProfiler::Instance().SetForceEnabled(false);
	m_bInitialized = true;
}

void CPerfSystem::Shutdown()
{
	if (!m_bInitialized)
		return;

	delete m_pMeshDeform; m_pMeshDeform = nullptr;
	delete m_pAnim; m_pAnim = nullptr;
	delete m_pSceneJobs; m_pSceneJobs = nullptr;
	delete m_pWorkingSet; m_pWorkingSet = nullptr;
	delete m_pRenderStats; m_pRenderStats = nullptr;
	delete m_pFxShare; m_pFxShare = nullptr;
	delete m_pMapPerf; m_pMapPerf = nullptr;
	m_bInitialized = false;
}

void CPerfSystem::BeginFrame()
{
	BeginFrame(m_lastAlive);
}

void CPerfSystem::BeginFrame(uint32_t aliveEntities)
{
	if (!m_bInitialized)
		Initialize();

	++m_frameIndex;
	m_lastAlive = aliveEntities;

	m_crowd.BeginFrame(aliveEntities);
	m_advisor.BeginFrame(
		m_crowd.GetPolicy(),
		m_deformMon.GetLastVerts(),
		m_telemetry.GetLastSnapshot().deformMs);

	m_budget.Reset(m_crowd.BuildBudgetPlan(16.67f));

	m_telemetry.BeginFrame();
	m_telemetry.SetAliveEntities(aliveEntities);
	m_telemetry.SetIdlePcStrideMul(m_advisor.GetAdvice().idlePcStrideMul);

	m_deformMon.BeginFrame();

#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
	CWaitCyclePoseAtlas::Instance().BeginFrame(m_frameIndex);
#endif
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
	CCrowdLogicScheduler::Instance().BeginFrame(aliveEntities, m_frameIndex);
#endif
#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE
	CVsInstBonePaletteCache::Instance().BeginFrame();
#endif

	if (m_pMeshDeform)
		m_pMeshDeform->BeginFrame();
	if (m_pAnim)
		m_pAnim->BeginFrame(m_crowd.GetPolicy());
	if (m_pRenderStats)
		m_pRenderStats->BeginFrame();
	if (m_pSceneJobs)
		m_pSceneJobs->BeginFrame(m_crowd.GetPolicy());
	if (m_pWorkingSet)
		m_pWorkingSet->ResetFrameCounters();
	if (m_pFxShare)
		m_pFxShare->BeginFrame(m_crowd.GetPolicy());
	if (m_pMapPerf)
		m_pMapPerf->BeginFrame(m_crowd.GetPolicy());
}

bool CPerfSystem::WantAttachedFxSimShare() const
{
	if (!m_bInitialized || !m_pFxShare)
		return true;
	return m_pFxShare->WantAttachedSimShare();
}

uint32_t CPerfSystem::GetAttachedFxSimShareMin() const
{
	if (!m_bInitialized || !m_pFxShare)
		return 2;
	return m_pFxShare->GetSimShareMin();
}

uint32_t CPerfSystem::GetAttachedFxUniqueSimStride() const
{
	if (!m_bInitialized || !m_pFxShare)
		return 1;
	return m_pFxShare->GetUniqueSimStride();
}

float CPerfSystem::GetAttachedFxFarAmortizeDistSq() const
{
	if (!m_bInitialized || !m_pFxShare)
		return 1500.0f * 1500.0f;
	return m_pFxShare->GetFarAmortizeDistSq();
}

uint32_t CPerfSystem::GetMapPropNewDeformBudget() const
{
	if (!m_bInitialized || !m_pMapPerf)
	{
#ifndef MAP_PROP_NEW_DEFORM_PER_FRAME
#define MAP_PROP_NEW_DEFORM_PER_FRAME 10
#endif
		return (uint32_t)MAP_PROP_NEW_DEFORM_PER_FRAME;
	}
	return m_pMapPerf->GetPropNewDeformBudget();
}

uint32_t CPerfSystem::GetMapFxDensityMinRatio(uint32_t shownLastFrame) const
{
	if (!m_bInitialized || !m_pMapPerf)
		return 1;
	return m_pMapPerf->GetMapFxDensityMinRatio(shownLastFrame);
}

uint32_t CPerfSystem::GetRecommendedCrowdAniFpsCap() const
{
	// Hard 0 — any positive cap made mounts/PCs move in "replay".
	return 0;
}

uint32_t CPerfSystem::ScaleIdlePcStride(uint32_t baseStride) const
{
	return m_advisor.ScaleIdlePcStride(baseStride);
}

bool CPerfSystem::WantMountSharedPose() const
{
	// WAIT-only mounts (CharacterManager gates IsWaiting). Never for gallop/combat.
	if (!m_bInitialized)
		return false;
	return m_crowd.GetPolicy().preferMountSharedPose;
}

bool CPerfSystem::WantMobSharedPose() const
{
	if (!m_bInitialized)
		return false;
	return m_crowd.GetPolicy().preferMobSharedPose;
}

bool CPerfSystem::WantMetinFastPath() const
{
	if (!m_bInitialized)
		return false;
	return m_crowd.GetPolicy().preferMetinFastPath;
}

bool CPerfSystem::WantHeavyGearLod() const
{
	if (!m_bInitialized)
		return false;
	if (m_advisor.GetAdvice().preferHeavyGearLod)
		return true;
	return m_crowd.GetPolicy().preferHeavyGearLod;
}

uint32_t CPerfSystem::GetMountPoseBankMin() const
{
	if (!m_bInitialized)
		return 0;
	const uint32_t a = m_advisor.GetAdvice().mountPoseBankMin;
	if (a > 0)
		return a;
	return m_crowd.GetPolicy().mountPoseBankMin;
}

uint32_t CPerfSystem::GetMobSharedPoseMin() const
{
	if (!m_bInitialized)
		return 0;
	return m_crowd.GetPolicy().mobSharedPoseMin;
}

float CPerfSystem::GetHeavyGearDist() const
{
	if (!m_bInitialized)
		return 0.0f;
	return m_crowd.GetPolicy().heavyGearDist;
}

float CPerfSystem::GetRiderHideDist() const
{
	if (!m_bInitialized)
		return 0.0f;
	return m_crowd.GetPolicy().riderHideDist;
}

float CPerfSystem::GetMetinFxShowDist() const
{
	if (!m_bInitialized)
		return 0.0f;
	return m_crowd.GetPolicy().metinFxShowDist;
}

uint32_t CPerfSystem::GetMetinFxCheckMs() const
{
	if (!m_bInitialized)
		return 0;
	return m_crowd.GetPolicy().metinFxCheckMs;
}

void CPerfSystem::EndFrame()
{
	if (!m_bInitialized)
		return;

	m_deformMon.EndFrame();
	m_telemetry.SetDeformMonitor(
		m_deformMon.GetLastVerts(),
		m_deformMon.GetLastFullDeforms(),
		m_deformMon.GetLastSkipShared(),
		m_deformMon.GetPressure());

	if (m_pSceneJobs)
	{
		m_pSceneJobs->EndFrame();
		m_telemetry.AddSceneJobsRan(m_pSceneJobs->GetJobsRanLastFrame());
		for (uint32_t i = 0; i < m_pSceneJobs->GetShadowCacheHits(); ++i)
			m_telemetry.NoteShadowCasterCacheHit();
		for (uint32_t i = 0; i < m_pSceneJobs->GetShadowCacheMisses(); ++i)
			m_telemetry.NoteShadowCasterCacheMiss();
	}

	if (m_pRenderStats)
	{
		m_telemetry.AddDrawCalls(m_pRenderStats->GetDrawCalls());
		m_telemetry.AddComputeDispatches(m_pRenderStats->GetComputeDispatches());
		if (m_pRenderStats->GetVisibleCharacters() > 0)
			m_telemetry.SetVisibleCharacters(m_pRenderStats->GetVisibleCharacters());
	}

	{
		CDx11PassProfiler& gpuProf = CDx11PassProfiler::Instance();
		if (gpuProf.GetLastGpuFrameMs() > 0.0f)
			m_telemetry.SetGpuFrameMs(gpuProf.GetLastGpuFrameMs());
		if (gpuProf.GetLastTriangles() > 0)
			m_telemetry.AddTriangles(gpuProf.GetLastTriangles());
		if (gpuProf.GetLastDrawCalls() > 0 && m_telemetry.GetCurrent().drawCalls == 0)
			m_telemetry.AddDrawCalls(gpuProf.GetLastDrawCalls());
	}

	if (m_pWorkingSet)
	{
		m_telemetry.SetMemoryBytesApprox(m_pWorkingSet->GetApproxBytes());
		for (uint32_t i = 0; i < m_pWorkingSet->GetFrameHits(); ++i)
			m_telemetry.NoteCacheHit();
		for (uint32_t i = 0; i < m_pWorkingSet->GetFrameMisses(); ++i)
			m_telemetry.NoteCacheMiss();
	}

	if (m_pFxShare)
		m_telemetry.SetFxShareStats(
			m_pFxShare->GetDonors(),
			m_pFxShare->GetFollowers(),
			m_pFxShare->GetFullSims(),
			m_pFxShare->GetAmortizedSkips());

#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
	CWaitCyclePoseAtlas::Instance().EndFrame();
#endif
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
	CCrowdLogicScheduler::Instance().EndFrame();
#endif
#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE
	CVsInstBonePaletteCache::Instance().EndFrame();
#endif
	{
		uint32_t atlasHits = 0, atlasMisses = 0, atlasApplies = 0;
		uint32_t coldUpdates = 0, warmSkips = 0, boneHits = 0;
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
		atlasHits = CWaitCyclePoseAtlas::Instance().GetLastHits();
		atlasMisses = CWaitCyclePoseAtlas::Instance().GetLastMisses();
		atlasApplies = CWaitCyclePoseAtlas::Instance().GetLastApplies();
#endif
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
		coldUpdates = CCrowdLogicScheduler::Instance().GetLastColdUpdates();
		warmSkips = CCrowdLogicScheduler::Instance().GetLastWarmSkips();
#endif
#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE
		boneHits = CVsInstBonePaletteCache::Instance().GetLastHits();
#endif
		m_telemetry.SetAtlasCrowdStats(atlasHits, atlasMisses, atlasApplies, coldUpdates, warmSkips, boneHits);
	}

	m_budget.ForceConsume(EPerfBudgetLane::AnimUpdate, m_telemetry.GetScopeMs(SPerfScopeId::kAnimUpdate));
	m_budget.ForceConsume(EPerfBudgetLane::Deform, m_telemetry.GetScopeMs(SPerfScopeId::kDeform));
	m_budget.ForceConsume(EPerfBudgetLane::GpuSkinSubmit, m_telemetry.GetScopeMs(SPerfScopeId::kGpuSkin));
	m_budget.ForceConsume(EPerfBudgetLane::Nameplates, m_telemetry.GetScopeMs(SPerfScopeId::kText));
	m_budget.ForceConsume(EPerfBudgetLane::ShadowPrep, m_telemetry.GetScopeMs(SPerfScopeId::kShadowPrep));
	m_budget.ForceConsume(EPerfBudgetLane::Particles, m_telemetry.GetScopeMs(SPerfScopeId::kParticle));

	m_telemetry.EndFrame(m_crowd.GetTier(), m_budget.GetUsedPercent());
}

#endif
