#pragma once

#include "PerfConfig.h"

#if PERF_SYSTEM_ENABLED()

#include <cstdint>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// Map-aware resource working set: epoch, per-map path sets, LRU eviction.
class CPerfResourceWorkingSet
{
public:
	// Prefer RAM over thrashing: dense PC packs keep textures/effects hot.
	static const uint64_t kDefaultBudgetBytes = 3ull * 1024ull * 1024ull * 1024ull;

	CPerfResourceWorkingSet();

	void SetBudgetBytes(uint64_t bytes) { m_budgetBytes = bytes; }
	uint64_t GetBudgetBytes() const { return m_budgetBytes; }

	uint32_t BeginMapEpoch(const char* mapName);
	uint32_t GetCurrentEpoch() const { return m_epoch; }
	const std::string& GetCurrentMap() const { return m_currentMap; }

	void NoteResourceLoad(const char* path, uint64_t approxBytes);
	void NoteCacheHit();
	void NoteCacheMiss();

	// Paths belonging to an evicted/parked map (for ResourceManager trim).
	void OnMapEvicted(const char* mapName, std::vector<std::string>& outPathsToTrim);

	uint32_t GetCacheHits() const { return m_hits; }
	uint32_t GetCacheMisses() const { return m_misses; }
	uint32_t GetFrameHits() const { return m_frameHits; }
	uint32_t GetFrameMisses() const { return m_frameMisses; }
	uint64_t GetApproxBytes() const { return m_approxBytes; }
	float GetHitRate() const;

	void ResetFrameCounters();

private:
	struct MapSet
	{
		std::unordered_set<std::string> paths;
		uint64_t approxBytes;
		uint32_t lastUsedEpoch;
	};

	void TouchMap(const std::string& map);
	void EvictUntilUnderBudget(std::vector<std::string>* outTrimmed);

	uint32_t m_epoch;
	std::string m_currentMap;
	uint64_t m_budgetBytes;
	uint64_t m_approxBytes;
	uint32_t m_hits;
	uint32_t m_misses;
	uint32_t m_frameHits;
	uint32_t m_frameMisses;

	std::unordered_map<std::string, MapSet> m_maps;
};

#endif
