#pragma once

#include "PerfConfig.h"

#if PERF_SYSTEM_ENABLED()

#include "PerfTypes.h"
#include <cstdint>

// ---------------------------------------------------------------------------
// Map outdoor performance policy (PerformanceLib).
//
// Rules (hard):
//   - NEVER Hide() map FX under load
//   - NEVER draw/update hard caps that strip visible content near the player
//
// Allowed:
//   - Soft far tree color cull + distance SpeedTree LOD (billboards, not Hide)
//   - Tighter tree shadow cast radius by preset/tier
//   - Amortize first-hit static prop deform across frames (all still drawn)
//   - Stagger map FX Update() by density/distance (still Show + Render)
//   - Prefer rigid VTF batching / telemetry
// ---------------------------------------------------------------------------
class CPerfMapPerformance
{
public:
	CPerfMapPerformance();

	void BeginFrame(const SPerfCrowdPolicy& policy);

	// First-hit EnsureStaticDeformCached budget this frame (spread hitch).
	uint32_t GetPropNewDeformBudget() const { return m_propNewDeformBudget; }

	// Minimum Update stride for map FX when many are shown (1 = every frame).
	uint32_t GetMapFxDensityMinRatio(uint32_t shownLastFrame) const;

	// Phase gate for staggered Update — false means skip Update only (keep Show).
	bool ShouldUpdateMapFx(uint32_t updateCount, uint32_t phaseSeed, uint32_t densityRatio) const;

	bool PreferDeferredRigidBatch() const { return m_preferRigidBatch; }

	// SpeedTree distance LOD bands (player-relative XY). Empty-map FPS lives here.
	float GetTreeLodNearDist(bool lowGfx) const { return lowGfx ? m_treeLodNearLow : m_treeLodNearHigh; }
	float GetTreeLodMidDist(bool lowGfx) const { return lowGfx ? m_treeLodMidLow : m_treeLodMidHigh; }
	float GetTreeLodFarDist(bool lowGfx) const { return lowGfx ? m_treeLodFarLow : m_treeLodFarHigh; }
	float GetTreeColorCullDist(bool lowGfx) const { return lowGfx ? m_treeColorCullLow : m_treeColorCullHigh; }
	float GetTreeShadowCastRadius(bool highShadow) const { return highShadow ? m_treeShadowHigh : m_treeShadowLow; }

	void NotePropDeform() { ++m_propDeforms; }
	void NotePropDeformDeferred() { ++m_propDeformDeferred; }
	void NoteMapFxUpdate() { ++m_mapFxUpdates; }
	void NoteMapFxStaggerSkip() { ++m_mapFxStaggerSkips; }

	uint32_t GetPropDeforms() const { return m_propDeforms; }
	uint32_t GetPropDeformDeferred() const { return m_propDeformDeferred; }
	uint32_t GetMapFxUpdates() const { return m_mapFxUpdates; }
	uint32_t GetMapFxStaggerSkips() const { return m_mapFxStaggerSkips; }

private:
	EPerfCrowdTier m_tier;
	uint32_t m_propNewDeformBudget;
	bool m_preferRigidBatch;

	float m_treeLodNearLow;
	float m_treeLodMidLow;
	float m_treeLodFarLow;
	float m_treeLodNearHigh;
	float m_treeLodMidHigh;
	float m_treeLodFarHigh;
	float m_treeColorCullLow;
	float m_treeColorCullHigh;
	float m_treeShadowLow;
	float m_treeShadowHigh;

	uint32_t m_propDeforms;
	uint32_t m_propDeformDeferred;
	uint32_t m_mapFxUpdates;
	uint32_t m_mapFxStaggerSkips;
};

#endif
