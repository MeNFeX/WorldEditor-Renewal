#include "StdAfx.h"
#include "WaitCyclePoseAtlas.h"

#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS

#include <cstring>

#ifndef WAIT_CYCLE_POSE_ATLAS_QUANTA
#define WAIT_CYCLE_POSE_ATLAS_QUANTA 28
#endif

CWaitCyclePoseAtlas& CWaitCyclePoseAtlas::Instance()
{
	static CWaitCyclePoseAtlas s;
	return s;
}

uint32_t CWaitCyclePoseAtlas::QuantaCount()
{
	uint32_t q = (uint32_t)WAIT_CYCLE_POSE_ATLAS_QUANTA;
	if (q < 8u)
		q = 8u;
	if (q > 64u)
		q = 64u;
	return q;
}

uint32_t CWaitCyclePoseAtlas::TimeToQuantum(float localTime, float cycleLen)
{
	const uint32_t n = QuantaCount();
	if (cycleLen <= 1.0e-4f)
		return 0;
	float t = localTime;
	if (t < 0.0f)
		t = 0.0f;
	float phase = t / cycleLen;
	phase -= (float)(int)phase;
	if (phase < 0.0f)
		phase = 0.0f;
	uint32_t q = (uint32_t)(phase * (float)n);
	if (q >= n)
		q = n - 1u;
	return q;
}

void CWaitCyclePoseAtlas::BeginFrame(uint32_t frameIndex)
{
	m_frameIndex = frameIndex;
	m_hits = 0;
	m_misses = 0;
	m_applies = 0;
}

void CWaitCyclePoseAtlas::EndFrame()
{
	m_lastHits = m_hits;
	m_lastMisses = m_misses;
	m_lastApplies = m_applies;
}

void CWaitCyclePoseAtlas::Clear()
{
	m_entries.clear();
	m_hits = m_misses = m_applies = 0;
	m_lastHits = m_lastMisses = m_lastApplies = 0;
}

void CWaitCyclePoseAtlas::InvalidateKey(const SKey& key)
{
	m_entries.erase(key);
}

void CWaitCyclePoseAtlas::InvalidateAll()
{
	m_entries.clear();
}

bool CWaitCyclePoseAtlas::TryGet(const SKey& key, uint32_t quantum, uint32_t boneCount,
	float* outWorld4x4, float* outComposite4x4)
{
	if (!outWorld4x4 || !outComposite4x4 || boneCount == 0 || key.modelPtr == 0)
	{
		NoteMiss();
		return false;
	}

	auto it = m_entries.find(key);
	if (it == m_entries.end())
	{
		NoteMiss();
		return false;
	}
	auto sit = it->second.find(quantum);
	if (sit == it->second.end())
	{
		NoteMiss();
		return false;
	}
	const SSlot& slot = sit->second;
	// SAME FRAME ONLY — cross-frame quantum reuse snapped WAIT horses (trepidație
	// pe stop→WAIT). Same-frame still skips duplicate GrannySample in one Deform.
	if (slot.frameIndex != m_frameIndex)
	{
		NoteMiss();
		return false;
	}
	if (slot.boneCount != boneCount
		|| slot.world.size() < (size_t)boneCount * 16u
		|| slot.composite.size() < (size_t)boneCount * 16u)
	{
		NoteMiss();
		return false;
	}

	const size_t floats = (size_t)boneCount * 16u;
	const size_t bytes = floats * sizeof(float);
	// Guard against freed Granny pose / undersized buffers (memcpy AV / movaps).
	if (slot.world.size() < floats || slot.composite.size() < floats)
	{
		NoteMiss();
		return false;
	}
	memcpy(outWorld4x4, slot.world.data(), bytes);
	memcpy(outComposite4x4, slot.composite.data(), bytes);
	NoteHit();
	NoteApply();
	return true;
}

void CWaitCyclePoseAtlas::Store(const SKey& key, uint32_t quantum, uint32_t boneCount,
	const float* world4x4, const float* composite4x4)
{
	if (!world4x4 || !composite4x4 || boneCount == 0 || key.modelPtr == 0)
		return;
	if (boneCount > 256u)
		boneCount = 256u;

	SSlot& slot = m_entries[key][quantum];
	slot.boneCount = boneCount;
	slot.frameIndex = m_frameIndex;
	const size_t floats = (size_t)boneCount * 16u;
	slot.world.assign(world4x4, world4x4 + floats);
	slot.composite.assign(composite4x4, composite4x4 + floats);
}

#endif
