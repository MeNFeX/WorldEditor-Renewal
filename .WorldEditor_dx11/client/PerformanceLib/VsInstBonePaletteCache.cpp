#include "StdAfx.h"
#include "VsInstBonePaletteCache.h"

#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE

#include <cstring>

CVsInstBonePaletteCache& CVsInstBonePaletteCache::Instance()
{
	static CVsInstBonePaletteCache s;
	return s;
}

void CVsInstBonePaletteCache::BeginFrame()
{
	m_hits = 0;
	m_misses = 0;
	// Per-frame map — avoids stale RUN→WAIT palettes across frames.
	m_map.clear();
}

void CVsInstBonePaletteCache::EndFrame()
{
	m_lastHits = m_hits;
	m_lastMisses = m_misses;
}

void CVsInstBonePaletteCache::Clear()
{
	m_map.clear();
	m_hits = m_misses = 0;
	m_lastHits = m_lastMisses = 0;
}

bool CVsInstBonePaletteCache::TryGet(const SKey& key, uint32_t boneCount, float* outBones)
{
	if (!outBones || boneCount == 0 || key.modelPtr == 0)
	{
		++m_misses;
		return false;
	}
	auto it = m_map.find(key);
	if (it == m_map.end() || it->second.boneCount != boneCount
		|| it->second.bones.size() < (size_t)boneCount * 16u)
	{
		++m_misses;
		return false;
	}
	const size_t floats = (size_t)boneCount * 16u;
	if (it->second.bones.size() < floats)
	{
		++m_misses;
		return false;
	}
	memcpy(outBones, it->second.bones.data(), floats * sizeof(float));
	++m_hits;
	return true;
}

void CVsInstBonePaletteCache::Store(const SKey& key, uint32_t boneCount, const float* bones)
{
	if (!bones || boneCount == 0 || key.modelPtr == 0)
		return;
	if (boneCount > 256u)
		boneCount = 256u;
	SEntry& e = m_map[key];
	e.boneCount = boneCount;
	const size_t floats = (size_t)boneCount * 16u;
	e.bones.assign(bones, bones + floats);
}

#endif
