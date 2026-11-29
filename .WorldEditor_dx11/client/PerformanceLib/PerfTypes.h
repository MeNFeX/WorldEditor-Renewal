#pragma once

#include <cstdint>

// ---------------------------------------------------------------------------
// Shared types for PerformanceLib (no DX11 / Granny deps).
// ---------------------------------------------------------------------------

enum class EPerfCrowdTier : uint32_t
{
	Empty = 0,   // 0
	Light,       // 1..79
	Medium,      // 80..159
	Heavy,       // 160..319
	Extreme,     // 320+
	Count
};

enum class EPerfBudgetLane : uint32_t
{
	AnimUpdate = 0,
	Deform,
	GpuSkinSubmit,
	Nameplates,
	ShadowPrep,
	Particles,
	Loading,
	Count
};

struct SPerfCrowdPolicy
{
	EPerfCrowdTier tier;
	uint32_t aliveEntities;

	// Soft scheduling knobs (do NOT hide actors / strip VFX).
	uint32_t crowdAniFpsCap;       // 0 = uncapped; feeds LODController::SetCrowdAniFPSCap
	float deformSkipMidDist;       // hint for existing GRANNY_DEFORM_* paths
	float deformSkipFarDist;
	uint32_t shadowCasterSoftMax;  // soft hint; 0 = leave existing limit
	uint32_t textTailSoftMax;      // soft hint for overlay / future runtime caps
	bool preferShadowCasterCache;
	bool preferDeformListSplit;
	bool preferMeshDeformBatch;
	// Extreme crowd: WAIT mounts share Granny pose by GR2 (followers skip UpdateWorldPose).
	bool preferMountSharedPose;
	uint32_t mountPoseBankMin;     // IdlePoseBank threshold (default 4 → 2 under Extreme)
	// Idle enemy packs: SkipSharedPoseDeform on N-1 (VS_INST still 1 draw, Granny×N cut).
	bool preferMobSharedPose;
	uint32_t mobSharedPoseMin;
	// Metin VTF: coalesce by GR2, fast DeformNoSkinStatic, slower FX refresh.
	bool preferMetinFastPath;
	float metinFxShowDist;         // 0 = leave locale default
	uint32_t metinFxCheckMs;       // 0 = leave default ~150
	// Far PC: skip hair/weapon/sash deform+draw (aura/arrow already soft-skipped).
	bool preferHeavyGearLod;
	float heavyGearDist;
	float riderHideDist;           // 0 = off; mounted far → hide rider body (horse stays)
};

struct SPerfFrameBudgetPlan
{
	float laneMs[(uint32_t)EPerfBudgetLane::Count];
	float frameTargetMs; // usually 16.67 for 60 FPS headroom planning
};

struct SPerfFrameSnapshot
{
	float cpuFrameMs;
	float gpuFrameMs;      // async DX11 pass sum (1–2 frames lag)
	float animUpdateMs;
	float deformMs;
	float gpuSkinMs;
	float particleMs;
	float textMs;
	float shadowPrepMs;
	float loadMs;
	float resourceUploadMs;

	uint32_t drawCalls;
	uint32_t triangles;
	uint32_t computeDispatches;
	uint32_t meshDeformBatchDispatches;
	uint32_t meshDeformSingleDispatches;
	uint32_t meshDeformSkippedClean;
	uint32_t visibleCharacters;
	uint32_t aliveEntities;
	uint32_t animationCount;
	uint32_t effectCount;

	uint32_t cacheHits;
	uint32_t cacheMisses;
	uint64_t memoryBytesApprox;
	uint64_t gpuMemoryBytesApprox;

	uint32_t sceneJobsRan;
	uint32_t shadowCasterCacheHits;
	uint32_t shadowCasterCacheMisses;

	uint32_t deformVerts;
	uint32_t deformFullCount;
	uint32_t deformSkipShared;
	uint32_t idlePcStrideMul;

	uint32_t atlasHits;
	uint32_t atlasMisses;
	uint32_t atlasApplies;
	uint32_t coldUpdates;
	uint32_t warmSkips;
	uint32_t boneCacheHits;

	uint32_t fxShareDonors;
	uint32_t fxShareFollowers;
	uint32_t fxShareFullSims;
	uint32_t fxShareAmortizedSkips;

	EPerfCrowdTier crowdTier;
	float budgetUsedPct; // 0..100 vs frameTargetMs
	float deformPressure; // 0..1

	// Ranked bottleneck: scope name + ms (CPU) for overlay / hub log.
	char topBottleneck[48];
	float topBottleneckMs;
};

struct SPerfHistoryStats
{
	float emaFrameMs;
	float p50FrameMs;
	float p95FrameMs;
	float avgFps;
	float onePercentLowFps;    // 1% low (slowest 1% of frames → FPS)
	float pointOnePercentLowFps; // 0.1% low
	float avgFrameMs;
	float worstFrameMs;
	float emaGpuFrameMs;
	float emaDeformMs;
	float emaAnimMs;
	uint32_t samples;
};

struct SPerfScopeId
{
	enum Type : uint32_t
	{
		kFrame = 0,
		kAnimUpdate,
		kDeform,
		kGpuSkin,
		kParticle,
		kText,
		kShadowPrep,
		kLoad,
		kCount
	};
};

inline const char* PerfCrowdTierName(EPerfCrowdTier t)
{
	switch (t)
	{
	case EPerfCrowdTier::Empty: return "Empty";
	case EPerfCrowdTier::Light: return "Light";
	case EPerfCrowdTier::Medium: return "Medium";
	case EPerfCrowdTier::Heavy: return "Heavy";
	case EPerfCrowdTier::Extreme: return "Extreme";
	default: return "?";
	}
}
