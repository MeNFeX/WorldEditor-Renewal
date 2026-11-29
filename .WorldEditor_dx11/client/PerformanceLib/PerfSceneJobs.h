#pragma once

#include "PerfConfig.h"
#include "PerfTypes.h"

#if PERF_SYSTEM_ENABLED()

#include "PerfJobQueue.h"
#include <cstdint>
#include <vector>

class CPerfSceneJobs
{
public:
	CPerfSceneJobs();

	void BeginFrame(const SPerfCrowdPolicy& crowd);
	void EndFrame();

	CPerfJobQueue& Queue() { return m_queue; }

	bool TryGetCachedShadowCasters(uint64_t digest, uint32_t limit,
		std::vector<uint32_t>& outVids);
	void StoreShadowCasters(uint64_t digest, uint32_t limit,
		const std::vector<uint32_t>& vids);
	void InvalidateShadowCache();

	static uint64_t HashVids(const uint32_t* vids, size_t count, uint32_t limit);

	// Distance bucket helper for Granny-free prep (caller fills distances).
	void BuildDistanceOrder(const float* distances, uint32_t count,
		std::vector<uint32_t>& outOrderNearestFirst);

	uint32_t GetJobsRanLastFrame() const { return m_jobsRanLast; }
	uint32_t GetShadowCacheHits() const { return m_shadowCacheHits; }
	uint32_t GetShadowCacheMisses() const { return m_shadowCacheMisses; }
	bool WantShadowCache() const { return m_wantShadowCache; }

private:
	CPerfJobQueue m_queue;
	uint32_t m_jobsRanLast;
	uint32_t m_shadowCacheHits;
	uint32_t m_shadowCacheMisses;
	bool m_wantShadowCache;

	uint64_t m_shadowDigest;
	uint32_t m_shadowLimit;
	std::vector<uint32_t> m_shadowVids;
	bool m_shadowValid;
};

#endif
