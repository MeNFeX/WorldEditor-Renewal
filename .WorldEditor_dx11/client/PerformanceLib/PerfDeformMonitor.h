#pragma once

#include "PerfConfig.h"
#include <cstdint>

#if PERF_SYSTEM_ENABLED()

// Tracks Granny deform pressure for the current / last frame.
class CPerfDeformMonitor
{
public:
	CPerfDeformMonitor();

	void BeginFrame();
	void EndFrame();

	void NoteFullDeform(uint32_t vertexCount);
	void NoteSkipSharedPose();
	void NoteSkipCleanPose();
	void NoteSkipCsPath(); // VS_INST SkipCS but still UpdateWorldPose
	void NoteAtlasHit();
	void NoteAtlasMiss();

	uint32_t GetVerts() const { return m_verts; }
	uint32_t GetFullDeforms() const { return m_fullDeforms; }
	uint32_t GetSkipShared() const { return m_skipShared; }
	uint32_t GetSkipClean() const { return m_skipClean; }
	uint32_t GetSkipCs() const { return m_skipCs; }
	uint32_t GetAtlasHits() const { return m_atlasHits; }
	uint32_t GetAtlasMisses() const { return m_atlasMisses; }

	uint32_t GetLastVerts() const { return m_lastVerts; }
	uint32_t GetLastFullDeforms() const { return m_lastFull; }
	uint32_t GetLastSkipShared() const { return m_lastSkipShared; }
	uint32_t GetLastSkipClean() const { return m_lastSkipClean; }
	uint32_t GetLastSkipCs() const { return m_lastSkipCs; }
	uint32_t GetLastAtlasHits() const { return m_lastAtlasHits; }
	uint32_t GetLastAtlasMisses() const { return m_lastAtlasMisses; }

	float GetPressure() const; // 0..1 heuristic vs 1.5M verts

private:
	uint32_t m_verts;
	uint32_t m_fullDeforms;
	uint32_t m_skipShared;
	uint32_t m_skipClean;
	uint32_t m_skipCs;
	uint32_t m_atlasHits;
	uint32_t m_atlasMisses;

	uint32_t m_lastVerts;
	uint32_t m_lastFull;
	uint32_t m_lastSkipShared;
	uint32_t m_lastSkipClean;
	uint32_t m_lastSkipCs;
	uint32_t m_lastAtlasHits;
	uint32_t m_lastAtlasMisses;
};

#endif
