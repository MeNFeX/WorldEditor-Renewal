#include "StdAfx.h"
#include "PerfResourceWorkingSet.h"

#if PERF_SYSTEM_ENABLED()

CPerfResourceWorkingSet::CPerfResourceWorkingSet()
	: m_epoch(0)
	, m_budgetBytes(kDefaultBudgetBytes)
	, m_approxBytes(0)
	, m_hits(0)
	, m_misses(0)
	, m_frameHits(0)
	, m_frameMisses(0)
{
}

uint32_t CPerfResourceWorkingSet::BeginMapEpoch(const char* mapName)
{
	++m_epoch;
	m_currentMap = mapName ? mapName : "";
	if (!m_currentMap.empty())
		TouchMap(m_currentMap);
	return m_epoch;
}

void CPerfResourceWorkingSet::TouchMap(const std::string& map)
{
	MapSet& ms = m_maps[map];
	ms.lastUsedEpoch = m_epoch;
}

void CPerfResourceWorkingSet::NoteResourceLoad(const char* path, uint64_t approxBytes)
{
#if PERF_RESOURCE_WORKING_SET()
	if (!path || !*path)
		return;
	if (m_currentMap.empty())
		return;

	MapSet& ms = m_maps[m_currentMap];
	ms.lastUsedEpoch = m_epoch;
	if (ms.paths.insert(path).second)
	{
		ms.approxBytes += approxBytes;
		m_approxBytes += approxBytes;
	}
	EvictUntilUnderBudget(nullptr);
#else
	(void)path; (void)approxBytes;
#endif
}

void CPerfResourceWorkingSet::NoteCacheHit()
{
#if PERF_RESOURCE_WORKING_SET()
	++m_hits;
	++m_frameHits;
#endif
}

void CPerfResourceWorkingSet::NoteCacheMiss()
{
#if PERF_RESOURCE_WORKING_SET()
	++m_misses;
	++m_frameMisses;
#endif
}

void CPerfResourceWorkingSet::OnMapEvicted(const char* mapName, std::vector<std::string>& outPathsToTrim)
{
#if PERF_RESOURCE_WORKING_SET()
	outPathsToTrim.clear();
	if (!mapName || !*mapName)
		return;
	auto it = m_maps.find(mapName);
	if (it == m_maps.end())
		return;
	outPathsToTrim.assign(it->second.paths.begin(), it->second.paths.end());
	if (m_approxBytes >= it->second.approxBytes)
		m_approxBytes -= it->second.approxBytes;
	else
		m_approxBytes = 0;
	m_maps.erase(it);
#else
	(void)mapName;
	outPathsToTrim.clear();
#endif
}

float CPerfResourceWorkingSet::GetHitRate() const
{
	const uint32_t total = m_hits + m_misses;
	if (total == 0)
		return 0.0f;
	return (float)m_hits * 100.0f / (float)total;
}

void CPerfResourceWorkingSet::ResetFrameCounters()
{
	m_frameHits = 0;
	m_frameMisses = 0;
}

void CPerfResourceWorkingSet::EvictUntilUnderBudget(std::vector<std::string>* outTrimmed)
{
	if (m_approxBytes <= m_budgetBytes)
		return;

	while (m_approxBytes > m_budgetBytes && m_maps.size() > 1)
	{
		auto oldest = m_maps.end();
		for (auto it = m_maps.begin(); it != m_maps.end(); ++it)
		{
			if (it->first == m_currentMap)
				continue;
			if (oldest == m_maps.end() || it->second.lastUsedEpoch < oldest->second.lastUsedEpoch)
				oldest = it;
		}
		if (oldest == m_maps.end())
			break;

		if (outTrimmed)
		{
			outTrimmed->insert(outTrimmed->end(),
				oldest->second.paths.begin(), oldest->second.paths.end());
		}
		if (m_approxBytes >= oldest->second.approxBytes)
			m_approxBytes -= oldest->second.approxBytes;
		else
			m_approxBytes = 0;
		m_maps.erase(oldest);
	}
}

#endif
