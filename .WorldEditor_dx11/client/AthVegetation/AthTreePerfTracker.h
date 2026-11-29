#pragma once

#include "../EterBase/Singleton.h"

// Lightweight per-frame SpeedTree cost tracker (color + shadow).
// Used by Debug Overlay to see what hurts before optimizing.

struct SSpeedTreePassBucket
{
	float msAdvance;
	float msBranches;
	float msFronds;
	float msLeaves;
	float msBillboards;
	float msSetup; // setup + misc inside Render()
	float msTotal;

	DWORD drawsBranches;
	DWORD drawsFronds;
	DWORD drawsLeaves;
	DWORD drawsBillboards;
	DWORD drawsTotal;

	DWORD trisBranches;
	DWORD trisFronds;
	DWORD trisLeaves;
	DWORD trisBillboards;
	DWORD trisTotal;

	DWORD instancesTotal;   // all instances of all main types
	DWORD instancesVisible; // passed SpeedTreeDrawThis (branches loop)
	DWORD instancesCulled;  // total - visible
	DWORD mainTreeTypes;

	SSpeedTreePassBucket()
	{
		Reset();
	}

	void Reset()
	{
		msAdvance = 0.0f;
		msBranches = 0.0f;
		msFronds = 0.0f;
		msLeaves = 0.0f;
		msBillboards = 0.0f;
		msSetup = 0.0f;
		msTotal = 0.0f;

		drawsBranches = 0;
		drawsFronds = 0;
		drawsLeaves = 0;
		drawsBillboards = 0;
		drawsTotal = 0;

		trisBranches = 0;
		trisFronds = 0;
		trisLeaves = 0;
		trisBillboards = 0;
		trisTotal = 0;

		instancesTotal = 0;
		instancesVisible = 0;
		instancesCulled = 0;
		mainTreeTypes = 0;
	}
};

struct SSpeedTreeFrameStats
{
	SSpeedTreePassBucket color;
	SSpeedTreePassBucket shadow;
	float msGrandTotal;

	SSpeedTreeFrameStats()
		: msGrandTotal(0.0f)
	{
	}

	void Reset()
	{
		color.Reset();
		shadow.Reset();
		msGrandTotal = 0.0f;
	}
};

class CAthTreePerfTracker : public CSingleton<CAthTreePerfTracker>
{
public:
	enum ESection
	{
		SECTION_ADVANCE = 0,
		SECTION_BRANCHES,
		SECTION_FRONDS,
		SECTION_LEAVES,
		SECTION_BILLBOARDS,
		SECTION_COUNT
	};

	CAthTreePerfTracker();

	// Call at start/end of CAthTreeForestDX11::Render
	void BeginPass(bool bShadowPass, bool bMiniMapPass);
	void EndPass();

	void BeginSection(ESection section);
	void EndSection(ESection section);

	void SetInstanceCounts(DWORD mainTypes, DWORD total, DWORD visible);

	const SSpeedTreeFrameStats& GetLastFrame() const { return m_display; }
	bool HasData() const { return m_bHasDisplay; }

private:
	unsigned long long QueryTicks() const;
	float TicksToMs(unsigned long long ticks) const;
	DWORD SnapshotDraws() const;
	DWORD SnapshotTris() const;

	void AddSectionToBucket(SSpeedTreePassBucket& bucket, ESection section,
		float ms, DWORD draws, DWORD tris);
	void FinalizeBucket(SSpeedTreePassBucket& bucket);

	bool m_bEnabled;
	bool m_bPassActive;
	bool m_bShadowPass;
	bool m_bNeedNewFrame;
	bool m_bHasDisplay;

	unsigned long long m_qpcFrequency;
	unsigned long long m_passStartTicks;
	unsigned long long m_sectionStartTicks;
	ESection m_activeSection;
	bool m_bSectionActive;

	DWORD m_sectionStartDraws;
	DWORD m_sectionStartTris;

	SSpeedTreeFrameStats m_accum;
	SSpeedTreeFrameStats m_display;
};
