#include "StdAfx.h"
#include "DebugFrameStats.h"

#ifdef ENABLE_DEBUG_OVERLAY

#include "RenderProfiler.h"

CDebugFrameStats gs_DebugFrameStats;

CDebugFrameStats::CDebugFrameStats()
	: m_bTracking(false)
	, m_qpcFrequency(0)
	, m_drawCategory(OVERLAY_DRAW_OTHER)
	, m_cpuScopeDepth(0)
	, m_frameUiPassTicks(0)
	, m_frameUiSceneTicks(0)
	, m_frameUiImageDraws(0)
	, m_frameUiImageQuads(0)
	, m_frameUiFontDraws(0)
	, m_frameUiFontGlyphs(0)
	, m_frameUiTextLines(0)
	, m_displayUiPassMs(0.0f)
	, m_displayUiSceneMs(0.0f)
	, m_displayUiImageDraws(0)
	, m_displayUiImageQuads(0)
	, m_displayUiFontDraws(0)
	, m_displayUiFontGlyphs(0)
	, m_displayUiTextLines(0)
	, m_frameMsgCount(0)
	, m_displayMsgCount(0)
{
	LARGE_INTEGER freq;
	if (QueryPerformanceFrequency(&freq))
		m_qpcFrequency = static_cast<unsigned long long>(freq.QuadPart);

	memset(m_frameDrawCalls, 0, sizeof(m_frameDrawCalls));
	memset(m_frameTriangles, 0, sizeof(m_frameTriangles));
	memset(m_displayDrawCalls, 0, sizeof(m_displayDrawCalls));
	memset(m_displayTriangles, 0, sizeof(m_displayTriangles));
	memset(m_displayCpuMs, 0, sizeof(m_displayCpuMs));
	memset(m_frameCpuTicks, 0, sizeof(m_frameCpuTicks));
	memset(m_cpuScopeStackStart, 0, sizeof(m_cpuScopeStackStart));
	memset(m_frameHoleTicks, 0, sizeof(m_frameHoleTicks));
	memset(m_winHoleTicks, 0, sizeof(m_winHoleTicks));
	memset(m_displayHoleMs, 0, sizeof(m_displayHoleMs));
}

void CDebugFrameStats::SetTracking(bool enabled)
{
	m_bTracking = enabled;
	memset(m_displayDrawCalls, 0, sizeof(m_displayDrawCalls));
	memset(m_displayTriangles, 0, sizeof(m_displayTriangles));
	memset(m_displayCpuMs, 0, sizeof(m_displayCpuMs));
	m_cpuScopeDepth = 0;
	m_displayUiPassMs = 0.0f;
	m_displayUiSceneMs = 0.0f;
	m_displayUiImageDraws = 0;
	m_displayUiImageQuads = 0;
	m_displayUiFontDraws = 0;
	m_displayUiFontGlyphs = 0;
	m_displayUiTextLines = 0;
	memset(m_frameHoleTicks, 0, sizeof(m_frameHoleTicks));
	memset(m_displayHoleMs, 0, sizeof(m_displayHoleMs));
	m_frameMsgCount = 0;
	m_displayMsgCount = 0;
}

void CDebugFrameStats::ConsumeWindowHoleMs(double outMs[HOLE_COUNT])
{
	for (int i = 0; i < HOLE_COUNT; ++i)
	{
		outMs[i] = (m_qpcFrequency > 0)
			? (static_cast<double>(m_winHoleTicks[i]) * 1000.0) / static_cast<double>(m_qpcFrequency)
			: 0.0;
		m_winHoleTicks[i] = 0;
	}
}

void CDebugFrameStats::BeginFrame()
{
	if (!m_bTracking)
		return;

	memset(m_frameDrawCalls, 0, sizeof(m_frameDrawCalls));
	memset(m_frameTriangles, 0, sizeof(m_frameTriangles));
	memset(m_frameCpuTicks, 0, sizeof(m_frameCpuTicks));
	m_drawCategory = OVERLAY_DRAW_OTHER;
	m_cpuScopeDepth = 0;
	m_frameUiPassTicks = 0;
	m_frameUiSceneTicks = 0;
	m_frameUiImageDraws = 0;
	m_frameUiImageQuads = 0;
	m_frameUiFontDraws = 0;
	m_frameUiFontGlyphs = 0;
	m_frameUiTextLines = 0;
}

void CDebugFrameStats::EndFrame()
{
	if (!m_bTracking)
		return;

	while (m_cpuScopeDepth > 0)
		EndCpuScope(m_cpuScopeStack[m_cpuScopeDepth - 1]);

	for (int i = 0; i < OVERLAY_DRAW_CATEGORY_COUNT; ++i)
	{
		const float alpha = 0.15f;
		m_displayDrawCalls[i] = static_cast<DWORD>(m_displayDrawCalls[i] * (1.0f - alpha) + m_frameDrawCalls[i] * alpha);
		m_displayTriangles[i] = static_cast<DWORD>(m_displayTriangles[i] * (1.0f - alpha) + m_frameTriangles[i] * alpha);
	}

	for (int i = 0; i < OVERLAY_CPU_SCOPE_COUNT; ++i)
	{
		const float ms = (m_qpcFrequency > 0)
			? static_cast<float>((static_cast<double>(m_frameCpuTicks[i]) * 1000.0) / static_cast<double>(m_qpcFrequency))
			: 0.0f;
		const float alpha = 0.15f;
		m_displayCpuMs[i] = m_displayCpuMs[i] * (1.0f - alpha) + ms * alpha;
	}

	const float alpha = 0.15f;
	const float passMs = (m_qpcFrequency > 0)
		? static_cast<float>((static_cast<double>(m_frameUiPassTicks) * 1000.0) / static_cast<double>(m_qpcFrequency))
		: 0.0f;
	const float sceneMs = (m_qpcFrequency > 0)
		? static_cast<float>((static_cast<double>(m_frameUiSceneTicks) * 1000.0) / static_cast<double>(m_qpcFrequency))
		: 0.0f;
	m_displayUiPassMs = m_displayUiPassMs * (1.0f - alpha) + passMs * alpha;
	m_displayUiSceneMs = m_displayUiSceneMs * (1.0f - alpha) + sceneMs * alpha;
	m_displayUiImageDraws = static_cast<DWORD>(m_displayUiImageDraws * (1.0f - alpha) + m_frameUiImageDraws * alpha);
	m_displayUiImageQuads = static_cast<DWORD>(m_displayUiImageQuads * (1.0f - alpha) + m_frameUiImageQuads * alpha);
	m_displayUiFontDraws = static_cast<DWORD>(m_displayUiFontDraws * (1.0f - alpha) + m_frameUiFontDraws * alpha);
	m_displayUiFontGlyphs = static_cast<DWORD>(m_displayUiFontGlyphs * (1.0f - alpha) + m_frameUiFontGlyphs * alpha);
	m_displayUiTextLines = static_cast<DWORD>(m_displayUiTextLines * (1.0f - alpha) + m_frameUiTextLines * alpha);

	for (int i = 0; i < HOLE_COUNT; ++i)
	{
		const float ms = (m_qpcFrequency > 0)
			? static_cast<float>((static_cast<double>(m_frameHoleTicks[i]) * 1000.0) / static_cast<double>(m_qpcFrequency))
			: 0.0f;
		m_displayHoleMs[i] = ms;
		m_frameHoleTicks[i] = 0;
	}
	m_displayMsgCount = m_frameMsgCount;
	m_frameMsgCount = 0;
}

void CDebugFrameStats::AddHoleTicks(int hole, unsigned long long ticks)
{
	if (hole < 0 || hole >= HOLE_COUNT)
		return;
	m_winHoleTicks[hole] += ticks; // always: render_cost_log CPU_HOLES
	if (!m_bTracking)
		return;
	m_frameHoleTicks[hole] += ticks;
}

float CDebugFrameStats::GetHoleMs(int hole) const
{
	if (hole < 0 || hole >= HOLE_COUNT)
		return 0.0f;
	return m_displayHoleMs[hole];
}

void CDebugFrameStats::SetMsgCount(unsigned int count)
{
	m_frameMsgCount = count;
}

unsigned long long CDebugFrameStats::NowTicks() const
{
	LARGE_INTEGER now;
	if (!QueryPerformanceCounter(&now))
		return 0;
	return static_cast<unsigned long long>(now.QuadPart);
}

void CDebugFrameStats::AddUiPassTicks(unsigned long long ticks)
{
	if (m_bTracking)
		m_frameUiPassTicks += ticks;
}

void CDebugFrameStats::AddUiSceneTicks(unsigned long long ticks)
{
	if (m_bTracking)
		m_frameUiSceneTicks += ticks;
}

void CDebugFrameStats::AddUiImageDraw(DWORD quads)
{
	if (!m_bTracking)
		return;
	++m_frameUiImageDraws;
	m_frameUiImageQuads += quads;
}

void CDebugFrameStats::AddUiFontDraw(DWORD glyphs)
{
	if (!m_bTracking || glyphs == 0)
		return;
	++m_frameUiFontDraws;
	m_frameUiFontGlyphs += glyphs;
}

void CDebugFrameStats::AddUiTextLine()
{
	if (m_bTracking)
		++m_frameUiTextLines;
}

void CDebugFrameStats::SetDrawCategory(EOverlayDrawCategory category)
{
	if (!m_bTracking || category < 0 || category >= OVERLAY_DRAW_CATEGORY_COUNT)
		return;
	m_drawCategory = category;
}

void CDebugFrameStats::RecordDrawCall(unsigned int triangleCount)
{
	if (!m_bTracking)
		return;

	++m_frameDrawCalls[m_drawCategory];
	m_frameTriangles[m_drawCategory] += triangleCount;
}

void CDebugFrameStats::BeginCpuScope(EOverlayCpuScope scope)
{
	if (!m_bTracking || scope < 0 || scope >= OVERLAY_CPU_SCOPE_COUNT || m_cpuScopeDepth >= 16)
		return;

	const unsigned long long now = QueryTicks();
	// Exclusive timing: bank parent elapsed so far, then pause until child ends.
	if (m_cpuScopeDepth > 0)
	{
		const EOverlayCpuScope parent = m_cpuScopeStack[m_cpuScopeDepth - 1];
		m_frameCpuTicks[parent] += now - m_cpuScopeStackStart[m_cpuScopeDepth - 1];
		m_cpuScopeStackStart[m_cpuScopeDepth - 1] = now;
	}

	m_cpuScopeStack[m_cpuScopeDepth] = scope;
	m_cpuScopeStackStart[m_cpuScopeDepth] = now;
	++m_cpuScopeDepth;
}

void CDebugFrameStats::EndCpuScope(EOverlayCpuScope scope)
{
	if (!m_bTracking || scope < 0 || scope >= OVERLAY_CPU_SCOPE_COUNT || m_cpuScopeDepth <= 0)
		return;

	const unsigned long long now = QueryTicks();
	for (int i = m_cpuScopeDepth - 1; i >= 0; --i)
	{
		if (m_cpuScopeStack[i] != scope)
			continue;

		m_frameCpuTicks[scope] += now - m_cpuScopeStackStart[i];
		m_cpuScopeDepth = i;
		// Resume parent clock after child (exclusive nesting).
		if (m_cpuScopeDepth > 0)
			m_cpuScopeStackStart[m_cpuScopeDepth - 1] = now;
		return;
	}
}

DWORD CDebugFrameStats::GetDrawCalls(EOverlayDrawCategory category) const
{
	if (category < 0 || category >= OVERLAY_DRAW_CATEGORY_COUNT)
		return 0;
	return m_displayDrawCalls[category];
}

DWORD CDebugFrameStats::GetTriangles(EOverlayDrawCategory category) const
{
	if (category < 0 || category >= OVERLAY_DRAW_CATEGORY_COUNT)
		return 0;
	return m_displayTriangles[category];
}

float CDebugFrameStats::GetCpuMs(EOverlayCpuScope scope) const
{
	if (scope < 0 || scope >= OVERLAY_CPU_SCOPE_COUNT)
		return 0.0f;
	return m_displayCpuMs[scope];
}

DWORD CDebugFrameStats::GetTotalDrawCalls() const
{
	DWORD total = 0;
	for (int i = 0; i < OVERLAY_DRAW_CATEGORY_COUNT; ++i)
		total += m_displayDrawCalls[i];
	return total;
}

DWORD CDebugFrameStats::GetTotalTriangles() const
{
	DWORD total = 0;
	for (int i = 0; i < OVERLAY_DRAW_CATEGORY_COUNT; ++i)
		total += m_displayTriangles[i];
	return total;
}

unsigned long long CDebugFrameStats::QueryTicks() const
{
	LARGE_INTEGER counter;
	QueryPerformanceCounter(&counter);
	return static_cast<unsigned long long>(counter.QuadPart);
}

EOverlayDrawCategory CDebugFrameStats::MapLegacyDrawCategory(int legacyCategory)
{
	switch (legacyCategory)
	{
	case PROF_DRAW_TERRAIN: return OVERLAY_DRAW_TERRAIN;
	case PROF_DRAW_SPEEDTREE: return OVERLAY_DRAW_SPEEDTREE;
	case PROF_DRAW_CHARACTERS: return OVERLAY_DRAW_CHARS_NPC;
	case PROF_DRAW_SHADOWS: return OVERLAY_DRAW_SHADOWS;
	case PROF_DRAW_EFFECTS: return OVERLAY_DRAW_EFFECTS;
	case PROF_DRAW_UI: return OVERLAY_DRAW_UI;
	case PROF_DRAW_TEXT: return OVERLAY_DRAW_TEXT;
	default: return OVERLAY_DRAW_OTHER;
	}
}

EOverlayCpuScope CDebugFrameStats::MapProfileScopeToOverlay(int profileScope)
{
	switch (profileScope)
	{
	case PROF_FRAME_UPDATE_TOTAL:
	case PROF_UPD_CHARS:
	case PROF_UPD_EFFECTS:
	case PROF_UPD_OTHER:
	case PROF_PYTHON_UI_UPDATE:
		return OVERLAY_CPU_UPDATE;

	case PROF_RENDER_DEFORM:
	case PROF_DEFORM_VISIBLE_CHARS:
	case PROF_DEFORM_BONE_SAMPLE:
	case PROF_DEFORM_MATRICES:
	case PROF_DEFORM_SKINNING:
	case PROF_DEFORM_VB_LOCK:
	case PROF_DEFORM_HORSE:
		return OVERLAY_CPU_DEFORM;

	case PROF_BG_TERRAIN:
	case PROF_BG_TERRAIN_PATCHES:
	case PROF_BG_OBJECTS:
	case PROF_BG_SPEEDTREE:
	case PROF_BG_SKY:
	case PROF_BG_DUNGEON:
	case PROF_BG_STATIC_SHADOWS:
	case PROF_BG_DYNAMIC_SHADOWS:
	case PROF_BG_BEFORE_LENSFLARE:
	case PROF_BG_AFTER_LENSFLARE:
	case PROF_BG_WATER:
	case PROF_BG_SNOW:
	case PROF_BG_OTHER:
	case PROF_RENDER_CULLING:
	case PROF_RENDER_FLYING:
	case PROF_RENDER_LENSFLARE:
	case PROF_RENDER_POSTPROCESS:
		return OVERLAY_CPU_BG;

	case PROF_SHADOW_SETUP:
	case PROF_SHADOW_RT_BEGIN:
	case PROF_SHADOW_RT_END:
	case PROF_SHADOW_CHAR_RENDER:
	case PROF_SHADOW_OTHER:
		return OVERLAY_CPU_SHADOWS;

	case PROF_RENDER_CHARACTERS:
	case PROF_RENDER_GAME:
		return OVERLAY_CPU_CHARS;

	case PROF_RENDER_EFFECTS:
	case PROF_RENDER_EFFECTS_ATTACHED_RND:
	case PROF_RENDER_EFFECTS_WORLD_RND:
	case PROF_RENDER_EFFECTS_MAP_FLUSH:
		return OVERLAY_CPU_EFFECTS;

	case PROF_TEXTTAILS_RENDER:
	case PROF_TEXTTAILS_UPDATE:
	case PROF_TEXTTAILS_PICKING:
	case PROF_TEXTTAILS_ARRANGE:
		return OVERLAY_CPU_TEXT;

	case PROF_UI_WINDOWS:
	case PROF_PYTHON_UI_RENDER:
	case PROF_PYTHON_UI_PICKING:
	case PROF_PYTHON_UI_TOOLTIP:
	case PROF_PYTHON_UI_SCRIPT:
	case PROF_UI_MOUSE_FLUSH:
	case PROF_FRAME_RENDER_UI_TOTAL:
	case PROF_FRAME_SETUP:
		return OVERLAY_CPU_UI;

	case PROF_PRESENT:
		return OVERLAY_CPU_PRESENT;

	default:
		return OVERLAY_CPU_BG;
	}
}

const char* CDebugFrameStats::GetDrawCategoryLabel(EOverlayDrawCategory category)
{
	switch (category)
	{
	case OVERLAY_DRAW_TERRAIN: return "Terrain";
	case OVERLAY_DRAW_SPEEDTREE: return "Trees";
	case OVERLAY_DRAW_CHARS_PC: return "Chars PC";
	case OVERLAY_DRAW_CHARS_MOB: return "Chars Mob";
	case OVERLAY_DRAW_CHARS_NPC: return "Chars NPC";
	case OVERLAY_DRAW_SHADOWS: return "Shadows";
	case OVERLAY_DRAW_EFFECTS: return "Effects";
	case OVERLAY_DRAW_UI: return "HUD";
	case OVERLAY_DRAW_TEXT: return "Name Text";
	case OVERLAY_DRAW_OTHER: return "Map Objects";
	default: return "Other";
	}
}

const char* CDebugFrameStats::GetCpuScopeLabel(EOverlayCpuScope scope)
{
	switch (scope)
	{
	case OVERLAY_CPU_UPDATE: return "Update";
	case OVERLAY_CPU_DEFORM: return "Deform";
	case OVERLAY_CPU_BG: return "World/BG";
	case OVERLAY_CPU_SHADOWS: return "Shadows";
	case OVERLAY_CPU_CHARS: return "Characters";
	case OVERLAY_CPU_EFFECTS: return "Effects";
	case OVERLAY_CPU_TEXT: return "Name Text";
	case OVERLAY_CPU_UI: return "HUD";
	case OVERLAY_CPU_PRESENT: return "Present";
	default: return "Other";
	}
}

CDebugOverlayScope::CDebugOverlayScope(int profileScope)
	: m_scope(CDebugFrameStats::MapProfileScopeToOverlay(profileScope))
	, m_started(false)
{
	CDebugFrameStats* pStats = CDebugFrameStats::InstancePtr();
	if (pStats && pStats->IsTracking())
	{
		pStats->BeginCpuScope(m_scope);
		m_started = true;
	}
}

CDebugOverlayScope::~CDebugOverlayScope()
{
	if (!m_started)
		return;

	CDebugFrameStats* pStats = CDebugFrameStats::InstancePtr();
	if (pStats)
		pStats->EndCpuScope(m_scope);
}

CDebugOverlayDrawCategoryScope::CDebugOverlayDrawCategoryScope(EOverlayDrawCategory category)
	: m_pStats(nullptr)
	, m_previousCategory(OVERLAY_DRAW_OTHER)
	, m_active(false)
{
	CDebugFrameStats* pStats = CDebugFrameStats::InstancePtr();
	if (!pStats || !pStats->IsTracking())
		return;

	m_pStats = pStats;
	m_previousCategory = pStats->GetDrawCategory();
	pStats->SetDrawCategory(category);
	m_active = true;
}

CDebugOverlayDrawCategoryScope::~CDebugOverlayDrawCategoryScope()
{
	if (!m_active || !m_pStats)
		return;

	m_pStats->SetDrawCategory(m_previousCategory);
}

#endif
