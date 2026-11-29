#pragma once
// Aetherum2 Performance System (2026) — crowd FPS without cutting visible quality.
// Master switch: ENABLE_AET2_PERF_SYSTEM in Locale_inc.h

#include "../UserInterface/Locale_inc.h"

#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM

class CInstanceBase;
class CGrannyModelInstance;

class CAet2PerfSystem
{
public:
	static CAet2PerfSystem& Instance();

	void BeginFrame();
	void EndFrame();

	bool IsEnabled() const { return true; }

	// Mount IdlePoseBank: follower horses skip Motion + Granny sample.
	bool ShouldSkipMountMotion(CInstanceBase& rider) const;
	bool ShouldSkipMountGrannySample(CGrannyModelInstance* pHorseMI) const;

	// Overlay counters (reset each BeginFrame).
	void NotePoseBankFollowers(unsigned n) { m_dwPoseBankFollowers += n; }
	void NotePoseBankDonors(unsigned n) { m_dwPoseBankDonors += n; }
	void NoteMountMotionSkipped() { ++m_dwMountMotionSkipped; }
	void NoteMountDeformLite() { ++m_dwMountDeformLite; }

	DWORD GetPoseBankFollowers() const { return m_dwPoseBankFollowers; }
	DWORD GetPoseBankDonors() const { return m_dwPoseBankDonors; }
	DWORD GetMountMotionSkipped() const { return m_dwMountMotionSkipped; }
	DWORD GetMountDeformLite() const { return m_dwMountDeformLite; }
	DWORD GetAlive() const { return m_dwAlive; }

private:
	CAet2PerfSystem();
	DWORD m_dwFrame;
	DWORD m_dwAlive;
	DWORD m_dwPoseBankFollowers;
	DWORD m_dwPoseBankDonors;
	DWORD m_dwMountMotionSkipped;
	DWORD m_dwMountDeformLite;
};

#define AET2_PERF_ENABLED() (true)
#define AET2_PERF() CAet2PerfSystem::Instance()

#else

#define AET2_PERF_ENABLED() (false)

#endif
