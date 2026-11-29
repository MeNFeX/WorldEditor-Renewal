#pragma once

#include "../EterBase/Singleton.h"

#ifdef ENABLE_DEBUG_OVERLAY

enum EOverlayDrawCategory
{
	OVERLAY_DRAW_TERRAIN = 0,
	OVERLAY_DRAW_SPEEDTREE,
	OVERLAY_DRAW_CHARS_PC,
	OVERLAY_DRAW_CHARS_MOB,
	OVERLAY_DRAW_CHARS_NPC,
	OVERLAY_DRAW_SHADOWS,
	OVERLAY_DRAW_EFFECTS,
	OVERLAY_DRAW_UI,
	OVERLAY_DRAW_TEXT,
	OVERLAY_DRAW_OTHER,
	OVERLAY_DRAW_CATEGORY_COUNT
};

enum EOverlayCpuScope
{
	OVERLAY_CPU_UPDATE = 0,
	OVERLAY_CPU_DEFORM,
	OVERLAY_CPU_BG,
	OVERLAY_CPU_SHADOWS,
	OVERLAY_CPU_CHARS,
	OVERLAY_CPU_EFFECTS,
	OVERLAY_CPU_TEXT,
	OVERLAY_CPU_UI,
	OVERLAY_CPU_PRESENT,
	OVERLAY_CPU_SCOPE_COUNT
};

// Wall-clock slices of the interval between overlay frames.
// These are the milliseconds the TIME panel does not attribute to the window pass.
enum EOverlayHole
{
	HOLE_MSG = 0,
	HOLE_UPDATE,
	HOLE_NET,
	HOLE_MOUSE,
	HOLE_RES,
	HOLE_UI,
	HOLE_CAMERA,
	HOLE_CHARS,
	HOLE_DEV,
	HOLE_CULL,
	HOLE_BEGIN,
	HOLE_PRESENT,
	HOLE_WAIT,
	HOLE_COUNT
};

class CDebugFrameStats : public CSingleton<CDebugFrameStats>
{
public:
	CDebugFrameStats();

	void SetTracking(bool enabled);
	bool IsTracking() const { return m_bTracking; }

	void BeginFrame();
	void EndFrame();

	void SetDrawCategory(EOverlayDrawCategory category);
	EOverlayDrawCategory GetDrawCategory() const { return m_drawCategory; }
	void RecordDrawCall(unsigned int triangleCount);

	void BeginCpuScope(EOverlayCpuScope scope);
	void EndCpuScope(EOverlayCpuScope scope);

	DWORD GetDrawCalls(EOverlayDrawCategory category) const;
	DWORD GetTriangles(EOverlayDrawCategory category) const;
	float GetCpuMs(EOverlayCpuScope scope) const;
	DWORD GetTotalDrawCalls() const;
	DWORD GetTotalTriangles() const;

	unsigned long long NowTicks() const;
	void AddUiPassTicks(unsigned long long ticks);
	void AddUiSceneTicks(unsigned long long ticks);
	void AddUiImageDraw(DWORD quads);
	void AddUiFontDraw(DWORD glyphs);
	void AddUiTextLine();

	float GetUiPassMs() const { return m_displayUiPassMs; }
	float GetUiSceneMs() const { return m_displayUiSceneMs; }
	DWORD GetUiImageDraws() const { return m_displayUiImageDraws; }
	DWORD GetUiImageQuads() const { return m_displayUiImageQuads; }
	DWORD GetUiFontDraws() const { return m_displayUiFontDraws; }
	DWORD GetUiFontGlyphs() const { return m_displayUiFontGlyphs; }
	DWORD GetUiTextLines() const { return m_displayUiTextLines; }

	void AddHoleTicks(int hole, unsigned long long ticks);
	float GetHoleMs(int hole) const;
	// Window totals (ms) since the previous call - collected even when the overlay
	// is hidden (render_cost_log CPU_HOLES). Resets the window.
	void ConsumeWindowHoleMs(double outMs[HOLE_COUNT]);
	// Non-destructive copy of the window accumulators (per-frame hitch diff).
	void PeekWindowHoleTicks(unsigned long long outTicks[HOLE_COUNT]) const
	{
		for (int i = 0; i < HOLE_COUNT; ++i)
			outTicks[i] = m_winHoleTicks[i];
	}
	unsigned long long GetQpcFrequency() const { return m_qpcFrequency; }
	void SetMsgCount(unsigned int count);
	unsigned int GetMsgCount() const { return m_displayMsgCount; }

	static EOverlayDrawCategory MapLegacyDrawCategory(int legacyCategory);
	static EOverlayCpuScope MapProfileScopeToOverlay(int profileScope);
	static const char* GetDrawCategoryLabel(EOverlayDrawCategory category);
	static const char* GetCpuScopeLabel(EOverlayCpuScope scope);

private:
	unsigned long long QueryTicks() const;

	bool m_bTracking;
	unsigned long long m_qpcFrequency;
	EOverlayDrawCategory m_drawCategory;

	DWORD m_frameDrawCalls[OVERLAY_DRAW_CATEGORY_COUNT];
	DWORD m_frameTriangles[OVERLAY_DRAW_CATEGORY_COUNT];
	DWORD m_displayDrawCalls[OVERLAY_DRAW_CATEGORY_COUNT];
	DWORD m_displayTriangles[OVERLAY_DRAW_CATEGORY_COUNT];
	float m_displayCpuMs[OVERLAY_CPU_SCOPE_COUNT];

	unsigned long long m_frameCpuTicks[OVERLAY_CPU_SCOPE_COUNT];
	int m_cpuScopeDepth;
	EOverlayCpuScope m_cpuScopeStack[16];
	unsigned long long m_cpuScopeStackStart[16];

	unsigned long long m_frameUiPassTicks;
	unsigned long long m_frameUiSceneTicks;
	DWORD m_frameUiImageDraws;
	DWORD m_frameUiImageQuads;
	DWORD m_frameUiFontDraws;
	DWORD m_frameUiFontGlyphs;
	DWORD m_frameUiTextLines;
	float m_displayUiPassMs;
	float m_displayUiSceneMs;
	DWORD m_displayUiImageDraws;
	DWORD m_displayUiImageQuads;
	DWORD m_displayUiFontDraws;
	DWORD m_displayUiFontGlyphs;
	DWORD m_displayUiTextLines;

	unsigned long long m_frameHoleTicks[HOLE_COUNT];
	unsigned long long m_winHoleTicks[HOLE_COUNT];
	float m_displayHoleMs[HOLE_COUNT];
	unsigned int m_frameMsgCount;
	unsigned int m_displayMsgCount;
};

class CDebugOverlayScope
{
public:
	explicit CDebugOverlayScope(int profileScope);
	~CDebugOverlayScope();

private:
	EOverlayCpuScope m_scope;
	bool m_started;
};

class CDebugOverlayDrawCategoryScope
{
public:
	explicit CDebugOverlayDrawCategoryScope(EOverlayDrawCategory category);
	~CDebugOverlayDrawCategoryScope();

private:
	CDebugFrameStats* m_pStats;
	EOverlayDrawCategory m_previousCategory;
	bool m_active;
};

#define DEBUG_OVERLAY_SET_DRAW_CATEGORY(cat) \
	do { \
		if (CDebugFrameStats::InstancePtr()) \
			CDebugFrameStats::Instance().SetDrawCategory(CDebugFrameStats::MapLegacyDrawCategory(cat)); \
	} while (0)

#define DEBUG_OVERLAY_PROFILE_SCOPE(name) CDebugOverlayScope __debugOverlayScope_##__LINE__(name)

#else

#define DEBUG_OVERLAY_SET_DRAW_CATEGORY(cat)
#define DEBUG_OVERLAY_PROFILE_SCOPE(name)

#endif
