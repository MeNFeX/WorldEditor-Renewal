#pragma once

#include "PerfConfig.h"
#include "PerfTypes.h"

#if PERF_SYSTEM_ENABLED()

class CPerfFrameTelemetry
{
public:
	// ≥600 frames (~10s @60) for stable 1% / 0.1% lows.
	static const uint32_t kHistorySize = 600;

	CPerfFrameTelemetry();

	void BeginFrame();
	void EndFrame(EPerfCrowdTier tier, float budgetUsedPct);

	void BeginScope(SPerfScopeId::Type scope);
	void EndScope(SPerfScopeId::Type scope);

	void AddDrawCalls(uint32_t n);
	void AddTriangles(uint32_t n);
	void AddComputeDispatches(uint32_t n);
	void SetMeshDeformStats(uint32_t batch, uint32_t single, uint32_t skippedClean);
	void SetVisibleCharacters(uint32_t n);
	void SetAliveEntities(uint32_t n);
	void SetAnimationCount(uint32_t n);
	void SetEffectCount(uint32_t n);
	void SetGpuFrameMs(float ms);
	void SetResourceUploadMs(float ms);
	void SetGpuMemoryBytesApprox(uint64_t bytes);
	void NoteCacheHit();
	void NoteCacheMiss();
	void SetMemoryBytesApprox(uint64_t bytes);
	void AddSceneJobsRan(uint32_t n);
	void NoteShadowCasterCacheHit();
	void NoteShadowCasterCacheMiss();
	void AddLoadMs(float ms);
	void SetDeformMonitor(uint32_t verts, uint32_t fullCount, uint32_t skipShared, float pressure);
	void SetIdlePcStrideMul(uint32_t mul);
	void SetFxShareStats(uint32_t donors, uint32_t followers, uint32_t fullSims, uint32_t amortizedSkips);
	void SetAtlasCrowdStats(uint32_t atlasHits, uint32_t atlasMisses, uint32_t atlasApplies,
		uint32_t coldUpdates, uint32_t warmSkips, uint32_t boneCacheHits);

	const SPerfFrameSnapshot& GetLastSnapshot() const { return m_last; }
	const SPerfFrameSnapshot& GetCurrent() const { return m_cur; }
	const SPerfHistoryStats& GetHistory() const { return m_history; }

	float GetScopeMs(SPerfScopeId::Type scope) const;

	// Dump 1 Hz engine hub log (avg / lows / GPU / bottleneck).
	void FlushHubLogIfDue();

private:
	static double QpcToMs(int64_t delta, int64_t freq);
	void UpdateHistory(const SPerfFrameSnapshot& snap);
	void RankBottleneck(SPerfFrameSnapshot& snap);

	int64_t m_qpcFreq;
	int64_t m_frameStart;
	int64_t m_scopeStart[SPerfScopeId::kCount];
	float m_scopeMs[SPerfScopeId::kCount];

	SPerfFrameSnapshot m_cur;
	SPerfFrameSnapshot m_last;
	SPerfHistoryStats m_history;

	float m_histFrameMs[kHistorySize];
	uint32_t m_histCount;
	uint32_t m_histWrite;
	DWORD m_lastHubLogMs;
};

#endif
