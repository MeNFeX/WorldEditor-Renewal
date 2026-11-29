#include "StdAfx.h"
#include "CrowdLogicScheduler.h"

#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER

CCrowdLogicScheduler& CCrowdLogicScheduler::Instance()
{
	static CCrowdLogicScheduler s;
	return s;
}

void CCrowdLogicScheduler::BeginFrame(uint32_t aliveEntities, uint32_t frameIndex)
{
	m_alive = aliveEntities;
	m_frameIndex = frameIndex;
	m_bActive = (aliveEntities >= (uint32_t)CROWD_LOGIC_ALIVE_MIN);
	m_coldUpdates = 0;
	m_warmSkips = 0;
	m_hotCount = 0;
}

void CCrowdLogicScheduler::EndFrame()
{
	m_lastCold = m_coldUpdates;
	m_lastWarmSkip = m_warmSkips;
	m_lastHot = m_hotCount;
}

ECrowdLogicClass CCrowdLogicScheduler::Classify(
	bool isMain,
	bool isSelected,
	bool isMoving,
	bool isAttacking,
	bool isWaiting,
	bool isPC,
	bool isPet,
	bool isMounting,
	float distToMain) const
{
	if (!m_bActive)
		return ECrowdLogicClass::Hot;

	if (isMain || isSelected || isMoving || isAttacking || !isWaiting)
		return ECrowdLogicClass::Hot;

	// Owned pet near player stays Hot for seat/FX sync.
	if (isPet && distToMain < CROWD_LOGIC_HOT_DIST)
		return ECrowdLogicClass::Hot;

	// Mounted WAIT remotes: Warm at mid range (horse seat), Cold only when far.
	if (isMounting)
	{
		if (distToMain < CROWD_LOGIC_HOT_DIST)
			return ECrowdLogicClass::Hot;
		if (distToMain < CROWD_LOGIC_WARM_DIST)
			return ECrowdLogicClass::Warm;
		return ECrowdLogicClass::Cold;
	}

	if (!isPC && !isPet)
		return ECrowdLogicClass::Hot;

	if (distToMain < CROWD_LOGIC_HOT_DIST)
		return ECrowdLogicClass::Hot;
	if (distToMain < CROWD_LOGIC_WARM_DIST)
		return ECrowdLogicClass::Warm;
	return ECrowdLogicClass::Cold;
}

bool CCrowdLogicScheduler::ShouldRunMotionProcess(ECrowdLogicClass cls, uint32_t vid) const
{
	if (!m_bActive || cls == ECrowdLogicClass::Hot)
		return true;
	if (cls == ECrowdLogicClass::Warm)
		return ((m_frameIndex + vid) & 1u) == 0u;
	// Cold: MotionProcess only every 4th frame (clock advanced separately).
	return ((m_frameIndex + vid) & 3u) == 0u;
}

bool CCrowdLogicScheduler::ShouldRunTransform(ECrowdLogicClass cls, uint32_t vid) const
{
	if (!m_bActive || cls == ECrowdLogicClass::Hot)
		return true;
	if (cls == ECrowdLogicClass::Warm)
		return true;
	// Cold WAIT: transform every other frame (standing).
	return ((m_frameIndex + vid) & 1u) == 0u;
}

#endif
