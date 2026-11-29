#pragma once

#include "PerfConfig.h"
#include <cstdint>

#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER

enum class ECrowdLogicClass : uint8_t
{
	Hot = 0,
	Warm = 1,
	Cold = 2
};

// Dense-pack Update classifier: Hot = full Motion; Warm = every-other Motion;
// Cold = clock-only (atlas covers pose). NOT AniFPS — animation keeps advancing.
class CCrowdLogicScheduler
{
public:
	static CCrowdLogicScheduler& Instance();

	void BeginFrame(uint32_t aliveEntities, uint32_t frameIndex);
	void EndFrame();

	ECrowdLogicClass Classify(
		bool isMain,
		bool isSelected,
		bool isMoving,
		bool isAttacking,
		bool isWaiting,
		bool isPC,
		bool isPet,
		bool isMounting,
		float distToMain) const;

	bool ShouldRunMotionProcess(ECrowdLogicClass cls, uint32_t vid) const;
	bool ShouldRunTransform(ECrowdLogicClass cls, uint32_t vid) const;

	void NoteColdUpdate() { ++m_coldUpdates; }
	void NoteWarmSkip() { ++m_warmSkips; }
	void NoteHot() { ++m_hotCount; }

	uint32_t GetLastColdUpdates() const { return m_lastCold; }
	uint32_t GetLastWarmSkips() const { return m_lastWarmSkip; }
	uint32_t GetLastHot() const { return m_lastHot; }
	bool IsActive() const { return m_bActive; }

#ifndef CROWD_LOGIC_HOT_DIST
#define CROWD_LOGIC_HOT_DIST 2500.0f
#endif
#ifndef CROWD_LOGIC_WARM_DIST
#define CROWD_LOGIC_WARM_DIST 5500.0f
#endif
#ifndef CROWD_LOGIC_ALIVE_MIN
#define CROWD_LOGIC_ALIVE_MIN 200
#endif

private:
	CCrowdLogicScheduler() = default;

	bool m_bActive = false;
	uint32_t m_frameIndex = 0;
	uint32_t m_alive = 0;

	uint32_t m_coldUpdates = 0;
	uint32_t m_warmSkips = 0;
	uint32_t m_hotCount = 0;
	uint32_t m_lastCold = 0;
	uint32_t m_lastWarmSkip = 0;
	uint32_t m_lastHot = 0;
};

#endif
