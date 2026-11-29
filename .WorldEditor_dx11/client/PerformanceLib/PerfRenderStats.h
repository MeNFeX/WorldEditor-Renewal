#pragma once

#include "PerfConfig.h"
#include <cstdint>

#if PERF_SYSTEM_ENABLED()

class CPerfRenderStats
{
public:
	CPerfRenderStats();

	void BeginFrame();

	void AddDrawCalls(uint32_t n);
	void AddComputeDispatches(uint32_t n);
	void AddTriangles(uint32_t n);
	void SetTextTailCount(uint32_t n);
	void SetVisibleCharacters(uint32_t n);
	void SetSkinnedInstances(uint32_t n);
	void SetSkinnedBones(uint32_t n);

	uint32_t GetDrawCalls() const { return m_drawCalls; }
	uint32_t GetComputeDispatches() const { return m_computeDispatches; }
	uint32_t GetTriangles() const { return m_triangles; }
	uint32_t GetTextTailCount() const { return m_textTailCount; }
	uint32_t GetVisibleCharacters() const { return m_visibleCharacters; }
	uint32_t GetSkinnedInstances() const { return m_skinnedInstances; }
	uint32_t GetSkinnedBones() const { return m_skinnedBones; }

private:
	uint32_t m_drawCalls;
	uint32_t m_computeDispatches;
	uint32_t m_triangles;
	uint32_t m_textTailCount;
	uint32_t m_visibleCharacters;
	uint32_t m_skinnedInstances;
	uint32_t m_skinnedBones;
};

#endif
