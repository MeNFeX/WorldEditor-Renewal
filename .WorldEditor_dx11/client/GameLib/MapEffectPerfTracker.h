#pragma once

#include "../EterBase/Singleton.h"

// Per-frame cost tracker for map/area property effects (.mse on map).
// Used by Debug Overlay before optimizing load/update/render.

struct SMapEffectFrameStats
{
	DWORD instancesLoaded;
	DWORD instancesShown;
	DWORD instancesHidden;
	DWORD updatesThisFrame;
	DWORD renderedThisFrame;

	float msUpdate;
	float msRender;
	float msTotal;

	DWORD gpuDraws;
	DWORD gpuTris;

	DWORD batchMeshElems;
	DWORD batchMeshDraws;
	DWORD batchParticles;
	DWORD batchPartDraws;
	DWORD batchGroups;

	bool batchActive;

	SMapEffectFrameStats()
	{
		Reset();
	}

	void Reset()
	{
		instancesLoaded = 0;
		instancesShown = 0;
		instancesHidden = 0;
		updatesThisFrame = 0;
		renderedThisFrame = 0;
		msUpdate = 0.0f;
		msRender = 0.0f;
		msTotal = 0.0f;
		gpuDraws = 0;
		gpuTris = 0;
		batchMeshElems = 0;
		batchMeshDraws = 0;
		batchParticles = 0;
		batchPartDraws = 0;
		batchGroups = 0;
		batchActive = false;
	}
};

class CMapEffectPerfTracker : public CSingleton<CMapEffectPerfTracker>
{
public:
	CMapEffectPerfTracker();

	// Call once before all areas update map effects (resets frame accum)
	void BeginFrame();

	// Call around CMapOutdoor::RenderEffect
	void BeginRender();
	void EndRender();

	void AddAreaCounts(DWORD loaded, DWORD shown, DWORD updated, DWORD rendered);
	void AddUpdateMs(float ms);

	// Shared per-frame budgets across all areas (BeginFrame / BeginRender reset).
	enum { MAP_FX_UPDATE_BUDGET = 56, MAP_FX_RENDER_CAP = 96 };
	bool TryConsumeUpdate();
	int GetUpdateBudgetLeft() const { return m_iUpdateBudgetLeft; }
	int GetRenderBudgetLeft() const { return m_iRenderBudgetLeft; }
	void ConsumeRenderSlots(int count);

	const SMapEffectFrameStats& GetLastFrame() const { return m_display; }
	bool HasData() const { return m_bHasDisplay; }

private:
	unsigned long long QueryTicks() const;
	float TicksToMs(unsigned long long ticks) const;
	DWORD SnapshotDraws() const;
	DWORD SnapshotTris() const;

	bool m_bEnabled;
	bool m_bRenderActive;
	bool m_bHasDisplay;
	int m_iUpdateBudgetLeft;
	int m_iRenderBudgetLeft;

	unsigned long long m_qpcFrequency;
	unsigned long long m_renderStartTicks;

	DWORD m_renderStartDraws;
	DWORD m_renderStartTris;

	SMapEffectFrameStats m_accum;
	SMapEffectFrameStats m_display;
};
