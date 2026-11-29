#pragma once

#include "PerfConfig.h"

#if PERF_SYSTEM_ENABLED()

#include "PerfTypes.h"
#include <cstdint>

// Attached FX sim-share + far unique amortize (no hide / no draw caps).
class CPerfFxShare
{
public:
	CPerfFxShare();

	void BeginFrame(const SPerfCrowdPolicy& policy);

	bool WantAttachedSimShare() const { return m_wantShare; }
	uint32_t GetSimShareMin() const { return m_shareMin; }
	uint32_t GetUniqueSimStride() const { return m_uniqueSimStride; }
	float GetFarAmortizeDistSq() const { return m_farAmortizeDistSq; }

	void NoteDonor() { ++m_donors; }
	void NoteFollower() { ++m_followers; }
	void NoteFullSim() { ++m_fullSims; }
	void NoteAmortizedSkip() { ++m_amortizedSkips; }

	uint32_t GetDonors() const { return m_donors; }
	uint32_t GetFollowers() const { return m_followers; }
	uint32_t GetFullSims() const { return m_fullSims; }
	uint32_t GetAmortizedSkips() const { return m_amortizedSkips; }

private:
	bool m_wantShare;
	uint32_t m_shareMin;
	uint32_t m_uniqueSimStride;
	float m_farAmortizeDistSq;
	uint32_t m_donors;
	uint32_t m_followers;
	uint32_t m_fullSims;
	uint32_t m_amortizedSkips;
};

#endif
