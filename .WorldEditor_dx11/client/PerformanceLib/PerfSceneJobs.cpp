#include "StdAfx.h"
#include "PerfSceneJobs.h"

#if PERF_SYSTEM_ENABLED()

CPerfSceneJobs::CPerfSceneJobs()
	: m_jobsRanLast(0)
	, m_shadowCacheHits(0)
	, m_shadowCacheMisses(0)
	, m_wantShadowCache(false)
	, m_shadowDigest(0)
	, m_shadowLimit(0)
	, m_shadowValid(false)
{
	m_queue.SetStatsName("scene"); // v114 perf_bench jobs line
}

void CPerfSceneJobs::BeginFrame(const SPerfCrowdPolicy& crowd)
{
	m_jobsRanLast = 0;
	m_shadowCacheHits = 0;
	m_shadowCacheMisses = 0;
	m_wantShadowCache = crowd.preferShadowCasterCache;
	m_queue.Clear();
}

void CPerfSceneJobs::EndFrame()
{
#if PERF_SCENE_JOBS()
#if PERF_JOB_WORKERS()
	m_jobsRanLast = m_queue.FlushParallel();
#else
	m_jobsRanLast = m_queue.FlushSerial();
#endif
#else
	m_queue.Clear();
	m_jobsRanLast = 0;
#endif
}

bool CPerfSceneJobs::TryGetCachedShadowCasters(uint64_t digest, uint32_t limit,
	std::vector<uint32_t>& outVids)
{
#if PERF_SHADOW_CASTER_CACHE()
	if (!m_wantShadowCache)
	{
		++m_shadowCacheMisses;
		return false;
	}
	if (!m_shadowValid || digest != m_shadowDigest || limit != m_shadowLimit)
	{
		++m_shadowCacheMisses;
		return false;
	}
	outVids = m_shadowVids;
	++m_shadowCacheHits;
	return true;
#else
	(void)digest; (void)limit; (void)outVids;
	++m_shadowCacheMisses;
	return false;
#endif
}

void CPerfSceneJobs::StoreShadowCasters(uint64_t digest, uint32_t limit,
	const std::vector<uint32_t>& vids)
{
#if PERF_SHADOW_CASTER_CACHE()
	m_shadowDigest = digest;
	m_shadowLimit = limit;
	m_shadowVids = vids;
	m_shadowValid = true;
#else
	(void)digest; (void)limit; (void)vids;
#endif
}

void CPerfSceneJobs::InvalidateShadowCache()
{
	m_shadowValid = false;
	m_shadowVids.clear();
}

uint64_t CPerfSceneJobs::HashVids(const uint32_t* vids, size_t count, uint32_t limit)
{
	uint64_t h = 14695981039346656037ULL;
	h ^= (uint64_t)limit;
	h *= 1099511628211ULL;
	if (!vids)
		return h;
	for (size_t i = 0; i < count; ++i)
	{
		h ^= (uint64_t)vids[i];
		h *= 1099511628211ULL;
	}
	return h;
}

void CPerfSceneJobs::BuildDistanceOrder(const float* distances, uint32_t count,
	std::vector<uint32_t>& outOrderNearestFirst)
{
	outOrderNearestFirst.resize(count);
	for (uint32_t i = 0; i < count; ++i)
		outOrderNearestFirst[i] = i;

	if (!distances || count < 2)
		return;

	std::sort(outOrderNearestFirst.begin(), outOrderNearestFirst.end(),
		[distances](uint32_t a, uint32_t b)
		{
			return distances[a] < distances[b];
		});
}

#endif
