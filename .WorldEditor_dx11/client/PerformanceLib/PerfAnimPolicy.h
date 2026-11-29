#pragma once

#include "PerfConfig.h"
#include "PerfTypes.h"

#if PERF_SYSTEM_ENABLED()

class CPerfAnimPolicy
{
public:
	CPerfAnimPolicy();

	void BeginFrame(const SPerfCrowdPolicy& crowd);

	static inline bool ShouldSkipInactiveLodDeform()
	{
#if PERF_ANIM_CACHE()
		return true;
#else
		return false;
#endif
	}

	// Color LOD == Shadow LOD: deforming .back() into shared VB overwrote current
	// verts (flicker / lost contact shadows when SoftLOD pulled). Keep false.
	static inline bool ShouldDeformHighLodForShadow()
	{
		return false;
	}

	uint32_t GetRecommendedCrowdAniFpsCap() const { return m_aniFpsCap; }
	bool WantDeformListSplit() const { return m_wantDeformSplit; }

private:
	uint32_t m_aniFpsCap;
	bool m_wantDeformSplit;
};

#endif
