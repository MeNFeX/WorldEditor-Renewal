#pragma once

#include "PerfConfig.h"
#include <cstdint>
#include <unordered_map>
#include <vector>

#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS

// WAIT-only Granny pose cache keyed by (model, motion, quantum).
// Each actor keeps its own localTime — no donor sync (avoids IdlePoseBank snap/freeze).
class CWaitCyclePoseAtlas
{
public:
	struct SKey
	{
		uintptr_t modelPtr = 0;
		uint32_t motionKey = 0;
		uint32_t flags = 0; // bit0 = mount
		// Per ModelInstance — self-reuse only (cross-actor quantum share = tremor).
		uintptr_t instancePtr = 0;

		bool operator==(const SKey& o) const
		{
			return modelPtr == o.modelPtr && motionKey == o.motionKey
				&& flags == o.flags && instancePtr == o.instancePtr;
		}
	};
	struct SKeyHash
	{
		size_t operator()(const SKey& k) const
		{
			size_t h = (size_t)k.modelPtr;
			h ^= (size_t)k.motionKey + 0x9e3779b9u + (h << 6) + (h >> 2);
			h ^= (size_t)k.flags + 0x9e3779b9u + (h << 6) + (h >> 2);
			h ^= (size_t)k.instancePtr + 0x9e3779b9u + (h << 6) + (h >> 2);
			return h;
		}
	};

	static CWaitCyclePoseAtlas& Instance();

	void BeginFrame(uint32_t frameIndex = 0);
	void EndFrame();
	void Clear();
	uint32_t GetFrameIndex() const { return m_frameIndex; }

	static uint32_t QuantaCount();
	static uint32_t TimeToQuantum(float localTime, float cycleLen);

	// Returns true if world+composite arrays were copied into out buffers.
	bool TryGet(const SKey& key, uint32_t quantum, uint32_t boneCount,
		float* outWorld4x4, float* outComposite4x4);
	void Store(const SKey& key, uint32_t quantum, uint32_t boneCount,
		const float* world4x4, const float* composite4x4);

	void InvalidateKey(const SKey& key);
	void InvalidateAll();

	void NoteHit() { ++m_hits; }
	void NoteMiss() { ++m_misses; }
	void NoteApply() { ++m_applies; }

	uint32_t GetLastHits() const { return m_lastHits; }
	uint32_t GetLastMisses() const { return m_lastMisses; }
	uint32_t GetLastApplies() const { return m_lastApplies; }
	uint32_t GetSlotCount() const { return (uint32_t)m_entries.size(); }

private:
	CWaitCyclePoseAtlas() = default;

	struct SSlot
	{
		uint32_t boneCount = 0;
		uint32_t frameIndex = 0; // same-frame hits only — stale quanta = trepida
		std::vector<float> world;      // boneCount * 16
		std::vector<float> composite;  // boneCount * 16
	};

	using SlotMap = std::unordered_map<uint32_t, SSlot>; // quantum → slot
	std::unordered_map<SKey, SlotMap, SKeyHash> m_entries;
	uint32_t m_frameIndex = 0;

	uint32_t m_hits = 0;
	uint32_t m_misses = 0;
	uint32_t m_applies = 0;
	uint32_t m_lastHits = 0;
	uint32_t m_lastMisses = 0;
	uint32_t m_lastApplies = 0;
};

#endif
