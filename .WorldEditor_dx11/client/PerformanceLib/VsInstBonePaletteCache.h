#pragma once

#include "PerfConfig.h"
#include <cstdint>
#include <unordered_map>
#include <vector>

#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE

// Per-quantum WAIT bone palette reuse for VS_INST Flush.
// Unlike ENABLE_PC_RACE_GPU_POSE_SHARE: keys include quantum so RUN→WAIT
// actors keep their own phase — no single-donor snap.
class CVsInstBonePaletteCache
{
public:
	struct SKey
	{
		uintptr_t modelPtr = 0;
		uint32_t motionKey = 0;
		uint32_t quantum = 0;
		// Per-actor — never share WAIT palettes across VIDs (idle shake).
		uint32_t vid = 0;

		bool operator==(const SKey& o) const
		{
			return modelPtr == o.modelPtr && motionKey == o.motionKey
				&& quantum == o.quantum && vid == o.vid;
		}
	};
	struct SKeyHash
	{
		size_t operator()(const SKey& k) const
		{
			size_t h = (size_t)k.modelPtr;
			h ^= (size_t)k.motionKey + 0x9e3779b9u + (h << 6) + (h >> 2);
			h ^= (size_t)k.quantum + 0x9e3779b9u + (h << 6) + (h >> 2);
			h ^= (size_t)k.vid + 0x9e3779b9u + (h << 6) + (h >> 2);
			return h;
		}
	};

	static CVsInstBonePaletteCache& Instance();

	void BeginFrame();
	void EndFrame();
	void Clear();

	// outBones: boneCount matrices (16 floats each). Returns true on hit.
	bool TryGet(const SKey& key, uint32_t boneCount, float* outBones);
	void Store(const SKey& key, uint32_t boneCount, const float* bones);

	uint32_t GetLastHits() const { return m_lastHits; }
	uint32_t GetLastMisses() const { return m_lastMisses; }

private:
	CVsInstBonePaletteCache() = default;

	struct SEntry
	{
		uint32_t boneCount = 0;
		std::vector<float> bones;
	};

	std::unordered_map<SKey, SEntry, SKeyHash> m_map;
	uint32_t m_hits = 0;
	uint32_t m_misses = 0;
	uint32_t m_lastHits = 0;
	uint32_t m_lastMisses = 0;
};

#endif
