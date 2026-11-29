#pragma once

#include "PerfConfig.h"
#include "PerfTypes.h"
#include <cstdint>

#if PERF_SYSTEM_ENABLED()

struct SPerfAdvice
{
	uint32_t aniFpsCap;          // 0 = leave existing
	uint32_t idlePcStrideMul;    // 100 = 1.0x, 150 = 1.5x, 200 = 2.0x
	uint32_t shadowSoftMax;      // 0 = leave
	uint32_t mountPoseBankMin;   // 0 = leave locale default
	bool preferShadowCache;
	bool preferMountSharedPose;
	bool preferHeavyGearLod;
	bool highDeformPressure;
	const char* hint;            // static string for overlay
};

// Turns last-frame metrics into next-frame scheduling advice.
class CPerfAdvisor
{
public:
	CPerfAdvisor();

	void BeginFrame(const SPerfCrowdPolicy& crowd, uint32_t lastDeformVerts, float lastDeformMs);
	const SPerfAdvice& GetAdvice() const { return m_advice; }

	// Idle remote-PC update stride (from InstanceBase distance bands).
	uint32_t ScaleIdlePcStride(uint32_t baseStride) const;

private:
	SPerfAdvice m_advice;
};

#endif
