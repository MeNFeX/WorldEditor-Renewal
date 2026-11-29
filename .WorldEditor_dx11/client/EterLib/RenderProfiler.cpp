#include "StdAfx.h"
#include "RenderProfiler.h"

#ifdef ENABLE_RENDER_PROFILE

#include <stdio.h>
#include <windows.h>
#include "../UserInterface/Locale_inc.h"

CRenderProfiler gs_RenderProfiler;

bool RenderProfileBypassGameOptimizations()
{
#ifdef ENABLE_RENDER_PROFILE_RAW
	CRenderProfiler* pProfiler = CRenderProfiler::InstancePtr();
	if (pProfiler && pProfiler->IsRunning() && pProfiler->IsRawMode())
		return true;
#endif
	return false;
}

CRenderProfiler::CRenderProfiler()
	: m_bRunning(false)
	, m_bRawMode(false)
	, m_sessionWasRaw(false)
	, m_qpcFrequency(0)
	, m_sessionStartTicks(0)
	, m_frameCounterAccum(0)
	, m_totalFrameRealTicks(0)
	, m_wallFrameStartTicks(0)
	, m_wallFramePending(false)
	, m_frameRenderedThisProcess(false)
	, m_drawCategory(PROF_DRAW_OTHER)
	, m_scopeDepth(0)
{
	LARGE_INTEGER freq;
	if (QueryPerformanceFrequency(&freq))
		m_qpcFrequency = static_cast<unsigned long long>(freq.QuadPart);
	ResetSession();
	MarkInstrumentedScopes();
}

CRenderProfiler::~CRenderProfiler()
{
}

void CRenderProfiler::MarkInstrumentedScopes()
{
	for (int i = 0; i < PROF_SCOPE_COUNT; ++i)
		m_metrics[i].instrumented = false;

	const EProfileScope kScopes[] = {
		PROF_UPD_CHARS, PROF_UPD_CHARS_PER_ENTITY, PROF_UPD_CHARS_ATTACK, PROF_UPD_CHARS_MOTION,
		PROF_UPD_CHARS_TRANSFORM, PROF_UPD_CHARS_PICK, PROF_UPD_EFFECTS,
		PROF_UPD_EFFECTS_ATTACHED_UPD, PROF_UPD_EFFECTS_WORLD_UPD, PROF_UPD_OTHER,
		PROF_FRAME_SETUP, PROF_RENDER_CULLING, PROF_RENDER_DEFORM,
		PROF_DEFORM_VISIBLE_CHARS, PROF_DEFORM_BONE_SAMPLE, PROF_DEFORM_MATRICES,
		PROF_DEFORM_SKINNING, PROF_DEFORM_VB_LOCK, PROF_DEFORM_HORSE,
		PROF_SHADOW_SETUP, PROF_SHADOW_RT_BEGIN, PROF_SHADOW_RT_END, PROF_SHADOW_CHAR_RENDER,
		PROF_BG_TERRAIN, PROF_BG_TERRAIN_PATCHES, PROF_BG_OBJECTS, PROF_BG_SPEEDTREE,
		PROF_BG_SKY, PROF_BG_DUNGEON, PROF_BG_STATIC_SHADOWS, PROF_BG_DYNAMIC_SHADOWS,
		PROF_BG_BEFORE_LENSFLARE, PROF_BG_AFTER_LENSFLARE, PROF_BG_WATER, PROF_BG_SNOW, PROF_BG_OTHER,
		PROF_RENDER_CHARACTERS, PROF_RENDER_EFFECTS,
		PROF_RENDER_EFFECTS_ATTACHED_RND, PROF_RENDER_EFFECTS_WORLD_RND, PROF_RENDER_EFFECTS_MAP_FLUSH,
		PROF_RENDER_FLYING, PROF_RENDER_LENSFLARE, PROF_RENDER_POSTPROCESS, PROF_RENDER_GAME,
		PROF_UI_WINDOWS, PROF_UI_MOUSE_FLUSH, PROF_PRESENT,
		PROF_TEXTTAILS_UPDATE, PROF_TEXTTAILS_RENDER, PROF_TEXTTAILS_PICKING, PROF_TEXTTAILS_ARRANGE,
		PROF_PYTHON_UI_UPDATE, PROF_PYTHON_UI_PICKING, PROF_PYTHON_UI_TOOLTIP, PROF_PYTHON_UI_SCRIPT,
		PROF_FRAME_UPDATE_TOTAL, PROF_FRAME_RENDER_UI_TOTAL, PROF_SLEEP_WAIT_OTHER, PROF_PYTHON_UI_RENDER,
	};
	for (EProfileScope scope : kScopes)
		m_metrics[scope].instrumented = true;
}

void CRenderProfiler::ResetSession()
{
	for (int i = 0; i < PROF_SCOPE_COUNT; ++i)
	{
		m_metrics[i].totalTicks = 0;
		m_metrics[i].callCount = 0;
		m_metrics[i].available = false;
	}
	for (int i = 0; i < PROF_COUNTER_COUNT; ++i)
	{
		m_counters[i] = 0;
		m_frameCounters[i] = 0;
	}
	for (int i = 0; i < PROF_DRAW_CATEGORY_COUNT; ++i)
	{
		m_drawCallsByCategory[i] = 0;
		m_trianglesByCategory[i] = 0;
	}
	m_frameCounterAccum = 0;
	m_totalFrameRealTicks = 0;
	m_wallFramePending = false;
	m_frameRenderedThisProcess = false;
	m_scopeDepth = 0;
}

void CRenderProfiler::Start()
{
	if (m_bRunning)
		return;
	ResetSession();
	MarkInstrumentedScopes();
	m_sessionStartTicks = QueryTicks();
	m_bRawMode = false;
#ifdef ENABLE_RENDER_PROFILE_RAW
	m_bRawMode = true;
#endif
	m_sessionWasRaw = m_bRawMode;
	m_bRunning = true;
}

void CRenderProfiler::Toggle()
{
	if (m_bRunning)
		StopAndWriteReport();
	else
		Start();
}

unsigned long long CRenderProfiler::QueryTicks() const
{
	LARGE_INTEGER counter;
	QueryPerformanceCounter(&counter);
	return static_cast<unsigned long long>(counter.QuadPart);
}

double CRenderProfiler::TicksToMs(unsigned long long ticks) const
{
	if (!m_qpcFrequency)
		return 0.0;
	return (static_cast<double>(ticks) * 1000.0) / static_cast<double>(m_qpcFrequency);
}

double CRenderProfiler::AvgScopeMs(EProfileScope scope, unsigned long long frames) const
{
	if (!frames || scope < 0 || scope >= PROF_SCOPE_COUNT || !m_metrics[scope].available)
		return 0.0;
	return TicksToMs(m_metrics[scope].totalTicks) / static_cast<double>(frames);
}

void CRenderProfiler::MarkWallFrameStart()
{
	if (!m_bRunning)
		return;
	m_wallFrameStartTicks = QueryTicks();
	m_wallFramePending = true;
	m_frameRenderedThisProcess = false;
}

void CRenderProfiler::DiscardWallFrame()
{
	m_wallFramePending = false;
	m_wallFrameStartTicks = 0;
}

void CRenderProfiler::NotifyFrameRendered()
{
	m_frameRenderedThisProcess = true;
}

void CRenderProfiler::CommitWallFrameIfPending()
{
	if (!m_bRunning || !m_wallFramePending || !m_wallFrameStartTicks)
		return;
	if (!m_frameRenderedThisProcess)
		return;
	m_totalFrameRealTicks += QueryTicks() - m_wallFrameStartTicks;
	m_wallFramePending = false;
	m_wallFrameStartTicks = 0;
	m_frameRenderedThisProcess = false;
}

void CRenderProfiler::BeginFrame()
{
	if (!m_bRunning)
		return;
	while (m_scopeDepth > 0)
		EndScope(m_scopeStack[m_scopeDepth - 1]);
	for (int i = 0; i < PROF_COUNTER_COUNT; ++i)
		m_frameCounters[i] = 0;
	for (int i = 0; i < PROF_DRAW_CATEGORY_COUNT; ++i)
	{
		m_frameDrawCallsByCategory[i] = 0;
		m_frameTrianglesByCategory[i] = 0;
	}
}

void CRenderProfiler::EndFrame()
{
	if (!m_bRunning)
		return;
	NotifyFrameRendered();
	++m_frameCounterAccum;
	for (int i = 0; i < PROF_COUNTER_COUNT; ++i)
		m_counters[i] += m_frameCounters[i];
	for (int i = 0; i < PROF_DRAW_CATEGORY_COUNT; ++i)
	{
		m_drawCallsByCategory[i] += m_frameDrawCallsByCategory[i];
		m_trianglesByCategory[i] += m_frameTrianglesByCategory[i];
	}
}

void CRenderProfiler::BeginScope(EProfileScope scope)
{
	if (!m_bRunning || scope < 0 || scope >= PROF_SCOPE_COUNT || m_scopeDepth >= MAX_SCOPE_DEPTH)
		return;
	m_scopeStack[m_scopeDepth] = scope;
	m_scopeStackStartTicks[m_scopeDepth] = QueryTicks();
	++m_scopeDepth;
}

void CRenderProfiler::EndScope(EProfileScope scope)
{
	if (!m_bRunning || scope < 0 || scope >= PROF_SCOPE_COUNT || m_scopeDepth <= 0)
		return;
	for (int i = m_scopeDepth - 1; i >= 0; --i)
	{
		if (m_scopeStack[i] != scope)
			continue;
		const unsigned long long delta = QueryTicks() - m_scopeStackStartTicks[i];
		m_metrics[scope].totalTicks += delta;
		++m_metrics[scope].callCount;
		m_metrics[scope].available = true;
		m_scopeDepth = i;
		return;
	}
}

void CRenderProfiler::AddCounter(EProfileCounter counter, unsigned long long value)
{
	if (!m_bRunning || counter < 0 || counter >= PROF_COUNTER_COUNT)
		return;
	m_frameCounters[counter] += value;
}

void CRenderProfiler::SetCounter(EProfileCounter counter, unsigned long long value)
{
	if (!m_bRunning || counter < 0 || counter >= PROF_COUNTER_COUNT)
		return;
	m_frameCounters[counter] = value;
}

void CRenderProfiler::SetDrawCategory(EProfileDrawCategory category)
{
	if (category >= 0 && category < PROF_DRAW_CATEGORY_COUNT)
		m_drawCategory = category;
}

void CRenderProfiler::RecordDrawCall(unsigned int triangleCount)
{
	if (!m_bRunning)
		return;
	++m_frameDrawCallsByCategory[m_drawCategory];
	m_frameTrianglesByCategory[m_drawCategory] += triangleCount;
}

bool CRenderProfiler::IsScopeInstrumented(EProfileScope scope) const
{
	if (scope < 0 || scope >= PROF_SCOPE_COUNT)
		return false;
	return m_metrics[scope].instrumented;
}

bool CRenderProfiler::IsCounterInstrumented(EProfileCounter counter) const
{
	return counter >= 0 && counter < PROF_COUNTER_COUNT;
}

const char* CRenderProfiler::GetScopeLabel(EProfileScope scope) const
{
	switch (scope)
	{
	case PROF_UPD_CHARS: return "Upd.Chars";
	case PROF_UPD_CHARS_PER_ENTITY: return "  PerEntity";
	case PROF_UPD_CHARS_ATTACK: return "  Attack";
	case PROF_UPD_CHARS_MOTION: return "  Motion";
	case PROF_UPD_CHARS_TRANSFORM: return "  Transform";
	case PROF_UPD_CHARS_PICK: return "  Pick";
	case PROF_UPD_EFFECTS: return "Upd.Effects";
	case PROF_UPD_EFFECTS_ATTACHED_UPD: return "  Attached Update";
	case PROF_UPD_EFFECTS_WORLD_UPD: return "  World Update";
	case PROF_UPD_OTHER: return "Upd.Other";
	case PROF_FRAME_SETUP: return "Frame Setup";
	case PROF_RENDER_CULLING: return "Culling";
	case PROF_RENDER_DEFORM: return "Deform";
	case PROF_DEFORM_VISIBLE_CHARS: return "  Visible Chars";
	case PROF_DEFORM_BONE_SAMPLE: return "  BoneSample";
	case PROF_DEFORM_MATRICES: return "  UpdateWorldMatrices";
	case PROF_DEFORM_SKINNING: return "  CPU Skin";
	case PROF_DEFORM_VB_LOCK: return "  VB Lock";
	case PROF_DEFORM_HORSE: return "  Horse Deform";
	case PROF_SHADOW_SETUP: return "Shadow Setup";
	case PROF_SHADOW_RT_BEGIN: return "  RT Begin";
	case PROF_SHADOW_RT_END: return "  RT End/Restore";
	case PROF_SHADOW_CHAR_RENDER: return "  Character Shadow";
	case PROF_SHADOW_OTHER: return "  Other";
	case PROF_BG_TERRAIN: return "  Terrain";
	case PROF_BG_TERRAIN_PATCHES: return "  Terrain Patches";
	case PROF_BG_OBJECTS: return "  Objects";
	case PROF_BG_SPEEDTREE: return "  SpeedTree";
	case PROF_BG_SKY: return "  Sky";
	case PROF_BG_DUNGEON: return "  Dungeon/Map Objects";
	case PROF_BG_STATIC_SHADOWS: return "  Static Shadows";
	case PROF_BG_DYNAMIC_SHADOWS: return "  Dynamic Shadows";
	case PROF_BG_BEFORE_LENSFLARE: return "  BeforeLensFlare";
	case PROF_BG_AFTER_LENSFLARE: return "  AfterLensFlare";
	case PROF_BG_WATER: return "  Water";
	case PROF_BG_SNOW: return "  Snow";
	case PROF_BG_OTHER: return "  Other";
	case PROF_RENDER_CHARACTERS: return "Characters";
	case PROF_RENDER_EFFECTS: return "Effects";
	case PROF_RENDER_EFFECTS_ATTACHED_RND: return "  Attached Render";
	case PROF_RENDER_EFFECTS_WORLD_RND: return "  World Render";
	case PROF_RENDER_EFFECTS_MAP_FLUSH: return "  Map Flush";
	case PROF_RENDER_FLYING: return "Flying";
	case PROF_RENDER_LENSFLARE: return "LensFlare";
	case PROF_RENDER_POSTPROCESS: return "PostProcess";
	case PROF_RENDER_GAME: return "  RenderGame";
	case PROF_UI_WINDOWS: return "UI Windows Total";
	case PROF_TEXTTAILS_UPDATE: return "  TextTails Update";
	case PROF_TEXTTAILS_RENDER: return "  TextTails Render";
	case PROF_TEXTTAILS_PICKING: return "  TextTails Picking";
	case PROF_TEXTTAILS_ARRANGE: return "  TextTails Arrange";
	case PROF_PYTHON_UI_UPDATE: return "Upd.PythonUI";
	case PROF_PYTHON_UI_RENDER: return "  PythonUI Render";
	case PROF_PYTHON_UI_PICKING: return "  PythonUI Picking";
	case PROF_PYTHON_UI_TOOLTIP: return "  PythonUI Tooltip";
	case PROF_PYTHON_UI_SCRIPT: return "  PythonUI Script";
	case PROF_UI_MOUSE_FLUSH: return "UI Mouse+Flush";
	case PROF_PRESENT: return "Present";
	case PROF_FRAME_UPDATE_TOTAL: return "Update Total";
	case PROF_FRAME_RENDER_UI_TOTAL: return "Render/UI Total";
	case PROF_SLEEP_WAIT_OTHER: return "Sleep/Wait/Other";
	default: return nullptr;
	}
}

void CRenderProfiler::WriteScopeMs(FILE* fp, const char* label, EProfileScope scope, double parentMs, unsigned long long frames, const char* pctLabel) const
{
	if (!label)
		label = "Unknown";

	if (!IsScopeInstrumented(scope) || !m_metrics[scope].available)
	{
		fprintf(fp, "%s: N/A\n", label);
		return;
	}

	const double ms = AvgScopeMs(scope, frames);
	if (parentMs > 0.0 && pctLabel)
		fprintf(fp, "%s: %.2f ms (%.1f%% %s)\n", label, ms, (ms / parentMs) * 100.0, pctLabel);
	else
		fprintf(fp, "%s: %.2f ms\n", label, ms);
}

void CRenderProfiler::StopAndWriteReport()
{
	if (!m_bRunning)
		return;

	CommitWallFrameIfPending();
	m_bRunning = false;

	while (m_scopeDepth > 0)
		EndScope(m_scopeStack[m_scopeDepth - 1]);

	const unsigned long long frames = m_frameCounterAccum;
	const unsigned long long sessionTicks = QueryTicks() - m_sessionStartTicks;
	const double sessionSec = TicksToMs(sessionTicks) / 1000.0;
	const double avgFps = (sessionSec > 0.0 && frames) ? static_cast<double>(frames) / sessionSec : 0.0;
	const double avgFrameFromFps = (avgFps > 0.0) ? 1000.0 / avgFps : 0.0;
	const double frameTotalReal = frames ? TicksToMs(m_totalFrameRealTicks) / static_cast<double>(frames) : 0.0;

	const double updateTop = AvgScopeMs(PROF_FRAME_UPDATE_TOTAL, frames);
	const double renderUiTop = AvgScopeMs(PROF_FRAME_RENDER_UI_TOTAL, frames);
	const double sleepWait = AvgScopeMs(PROF_SLEEP_WAIT_OTHER, frames);
	const double pyUpdate = AvgScopeMs(PROF_PYTHON_UI_UPDATE, frames);
	const double updateBreakdownSum =
		AvgScopeMs(PROF_UPD_CHARS, frames) + AvgScopeMs(PROF_UPD_EFFECTS, frames) +
		AvgScopeMs(PROF_UPD_OTHER, frames) + pyUpdate;
	const double bgTotal =
		AvgScopeMs(PROF_BG_SKY, frames) + AvgScopeMs(PROF_BG_BEFORE_LENSFLARE, frames) +
		AvgScopeMs(PROF_BG_TERRAIN, frames) + AvgScopeMs(PROF_BG_OBJECTS, frames) +
		AvgScopeMs(PROF_BG_SPEEDTREE, frames) + AvgScopeMs(PROF_BG_DUNGEON, frames) +
		AvgScopeMs(PROF_BG_STATIC_SHADOWS, frames) + AvgScopeMs(PROF_BG_DYNAMIC_SHADOWS, frames) +
		AvgScopeMs(PROF_BG_WATER, frames) + AvgScopeMs(PROF_BG_SNOW, frames) +
		AvgScopeMs(PROF_BG_AFTER_LENSFLARE, frames) + AvgScopeMs(PROF_BG_OTHER, frames);
	const double renderGameTotal =
		AvgScopeMs(PROF_RENDER_CULLING, frames) + AvgScopeMs(PROF_RENDER_DEFORM, frames) +
		AvgScopeMs(PROF_SHADOW_SETUP, frames) + bgTotal +
		AvgScopeMs(PROF_RENDER_CHARACTERS, frames) + AvgScopeMs(PROF_RENDER_EFFECTS, frames) +
		AvgScopeMs(PROF_RENDER_FLYING, frames) + AvgScopeMs(PROF_RENDER_LENSFLARE, frames) +
		AvgScopeMs(PROF_RENDER_POSTPROCESS, frames);
	const double uiWindows = AvgScopeMs(PROF_UI_WINDOWS, frames);
	const double renderGameInUi = AvgScopeMs(PROF_RENDER_GAME, frames);
	const double ttUpdate = AvgScopeMs(PROF_TEXTTAILS_UPDATE, frames);
	const double ttRender = AvgScopeMs(PROF_TEXTTAILS_RENDER, frames);
	const double ttPicking = AvgScopeMs(PROF_TEXTTAILS_PICKING, frames);
	const double ttArrange = AvgScopeMs(PROF_TEXTTAILS_ARRANGE, frames);
	const double pyRender = AvgScopeMs(PROF_PYTHON_UI_RENDER, frames);
	const double pyPicking = AvgScopeMs(PROF_PYTHON_UI_PICKING, frames);
	const double pyScript = AvgScopeMs(PROF_PYTHON_UI_SCRIPT, frames);
	const double uiMouseFlush = AvgScopeMs(PROF_UI_MOUSE_FLUSH, frames);
	const double presentMs = AvgScopeMs(PROF_PRESENT, frames);
	const double frameSetup = AvgScopeMs(PROF_FRAME_SETUP, frames);
	const double deformMs = AvgScopeMs(PROF_RENDER_DEFORM, frames);
	const double effectsMs = AvgScopeMs(PROF_RENDER_EFFECTS, frames);
	const double shadowMs = AvgScopeMs(PROF_SHADOW_SETUP, frames);

	const double grandTotal = avgFrameFromFps;
	const double accountedTotal = updateTop + renderUiTop + presentMs + sleepWait;
	const double untracked = grandTotal - accountedTotal;
	const bool doubleCountWarning = (accountedTotal > grandTotal + 0.05);

	const double textTailsInRender = ttUpdate + ttPicking + ttArrange + ttRender;
	const double uiBreakdownSum = renderGameInUi + textTailsInRender + pyRender;
	double uiOther = uiWindows - uiBreakdownSum;
	if (uiOther < 0.0)
		uiOther = 0.0;

	auto counterPerFrame = [&](EProfileCounter counter) -> double
	{
		if (!frames)
			return -1.0;
		return static_cast<double>(m_counters[counter]) / static_cast<double>(frames);
	};

	auto drawPerFrame = [&](EProfileDrawCategory cat) -> double
	{
		if (!frames)
			return -1.0;
		return static_cast<double>(m_drawCallsByCategory[cat]) / static_cast<double>(frames);
	};

	auto triPerFrame = [&](EProfileDrawCategory cat) -> double
	{
		if (!frames)
			return -1.0;
		return static_cast<double>(m_trianglesByCategory[cat]) / static_cast<double>(frames);
	};

	CreateDirectoryA("profile", NULL);
	SYSTEMTIME st;
	GetLocalTime(&st);
	char path[MAX_PATH];
	sprintf(path, "profile\\render_profile_%04d%02d%02d_%02d%02d%02d.txt",
		st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);

	FILE* fp = fopen(path, "w");
	if (!fp)
		return;

	fprintf(fp, "=== RENDER PROFILE RESULTS ===\n");
#ifdef ENABLE_RENDER_PROFILE_RAW
	fprintf(fp, "Profile Mode: %s\n", m_sessionWasRaw ? "RAW" : "NORMAL");
#else
	fprintf(fp, "Profile Mode: NORMAL\n");
#endif
#ifdef ENABLE_OVERLOAD_PROTECTION
	fprintf(fp, "Overload Protection: %s\n", m_sessionWasRaw ? "OFF" : "ON (when level>0)");
	if (m_sessionWasRaw)
		fprintf(fp, "Would-have-skipped: N/A\n");
#endif
	fprintf(fp, "Duration: %.2f seconds\n", sessionSec);
	fprintf(fp, "Frames: %llu\n", frames);
	fprintf(fp, "Average FPS: %.1f\n", avgFps);
	fprintf(fp, "Avg Frame From FPS: %.2f ms/frame\n", avgFrameFromFps);
	fprintf(fp, "Frame Total Real: %.2f ms/frame (Process start -> end, incl. sleep)\n", frameTotalReal);
	fprintf(fp, "GRAND TOTAL (budget): %.2f ms/frame (= Avg Frame From FPS)\n", grandTotal);
	fprintf(fp, "Accounted Total: %.2f ms/frame (top-level non-overlapping scopes only)\n", accountedTotal);
	fprintf(fp, "Untracked Time: %.2f ms/frame (= GRAND TOTAL - Accounted)\n", untracked);
	if (doubleCountWarning)
		fprintf(fp, "WARNING: Accounted > GRAND TOTAL (%.2f ms overlap / bad scopes)\n", accountedTotal - grandTotal);
	if (untracked < -0.05)
		fprintf(fp, "WARNING: negative untracked (%.2f ms) — scopes likely overlap or double-count\n", untracked);
	fprintf(fp, "\n");

	fprintf(fp, "--- TOP-LEVEL FRAME (%% of GRAND TOTAL, used for Accounted Total) ---\n");
	WriteScopeMs(fp, "Update Total", PROF_FRAME_UPDATE_TOTAL, grandTotal, frames, "of GRAND TOTAL");
	WriteScopeMs(fp, "Render/UI Total", PROF_FRAME_RENDER_UI_TOTAL, grandTotal, frames, "of GRAND TOTAL");
	WriteScopeMs(fp, "Present", PROF_PRESENT, grandTotal, frames, "of GRAND TOTAL");
	WriteScopeMs(fp, "Sleep/Wait/Other", PROF_SLEEP_WAIT_OTHER, grandTotal, frames, "of GRAND TOTAL");
	fprintf(fp, "Accounted sum check: %.2f ms\n\n", accountedTotal);

	fprintf(fp, "--- TOP COSTS (top-level accounted buckets) ---\n");
	struct SCost { const char* n; double ms; };
	SCost top[] = {
		{ "Render/UI Total", renderUiTop },
		{ "Update Total", updateTop },
		{ "Present", presentMs },
		{ "Sleep/Wait/Other", sleepWait },
		{ "Untracked", untracked },
	};
	for (int i = 0; i < 4; ++i)
		for (int j = i + 1; j < 5; ++j)
			if (fabs(top[j].ms) > fabs(top[i].ms)) { SCost t = top[i]; top[i] = top[j]; top[j] = t; }
	for (int i = 0; i < 5; ++i)
	{
		if (strcmp(top[i].n, "Untracked") == 0)
			fprintf(fp, "  %s: %.2f ms\n", top[i].n, top[i].ms);
		else if (top[i].ms > 0.001)
			fprintf(fp, "  %s: %.2f ms\n", top[i].n, top[i].ms);
	}
	fprintf(fp, "\n");

	fprintf(fp, "--- UPDATE BREAKDOWN (inside Update Total, reference only) ---\n");
	WriteScopeMs(fp, "Upd.Chars", PROF_UPD_CHARS, grandTotal, frames, "of GRAND TOTAL");
	WriteScopeMs(fp, "  PerEntity", PROF_UPD_CHARS_PER_ENTITY, AvgScopeMs(PROF_UPD_CHARS, frames), frames, "of Upd.Chars");
	WriteScopeMs(fp, "  Attack", PROF_UPD_CHARS_ATTACK, AvgScopeMs(PROF_UPD_CHARS, frames), frames, "of Upd.Chars");
	WriteScopeMs(fp, "  Motion", PROF_UPD_CHARS_MOTION, AvgScopeMs(PROF_UPD_CHARS, frames), frames, "of Upd.Chars");
	WriteScopeMs(fp, "  Transform", PROF_UPD_CHARS_TRANSFORM, AvgScopeMs(PROF_UPD_CHARS, frames), frames, "of Upd.Chars");
	WriteScopeMs(fp, "  Pick", PROF_UPD_CHARS_PICK, AvgScopeMs(PROF_UPD_CHARS, frames), frames, "of Upd.Chars");
	WriteScopeMs(fp, "Upd.Effects", PROF_UPD_EFFECTS, grandTotal, frames, "of GRAND TOTAL");
	WriteScopeMs(fp, "  Attached Update", PROF_UPD_EFFECTS_ATTACHED_UPD, AvgScopeMs(PROF_UPD_EFFECTS, frames), frames, "of Upd.Effects");
	WriteScopeMs(fp, "  World Update", PROF_UPD_EFFECTS_WORLD_UPD, AvgScopeMs(PROF_UPD_EFFECTS, frames), frames, "of Upd.Effects");
	WriteScopeMs(fp, "Upd.Other", PROF_UPD_OTHER, grandTotal, frames, "of GRAND TOTAL");
	WriteScopeMs(fp, "Upd.PythonUI", PROF_PYTHON_UI_UPDATE, grandTotal, frames, "of GRAND TOTAL");
	fprintf(fp, "Update breakdown sum (reference): %.2f ms (measured Update Total: %.2f ms)\n\n",
		updateBreakdownSum, updateTop);

	fprintf(fp, "--- RENDER/UI BREAKDOWN (inside Render/UI Total, reference only) ---\n");
	WriteScopeMs(fp, "Frame Setup", PROF_FRAME_SETUP, renderUiTop, frames, "of Render/UI Total");
	WriteScopeMs(fp, "UI Windows Total", PROF_UI_WINDOWS, renderUiTop, frames, "of Render/UI Total");
	WriteScopeMs(fp, "UI Mouse+Flush", PROF_UI_MOUSE_FLUSH, renderUiTop, frames, "of Render/UI Total");
	fprintf(fp, "\n");

	fprintf(fp, "--- RENDER GAME (inside UI Windows, reference only) ---\n");
	fprintf(fp, "Render Total (sum of scopes): %.2f ms\n", renderGameTotal);
	WriteScopeMs(fp, "Frame Setup", PROF_FRAME_SETUP, renderGameTotal, frames, "of Render Total");
	WriteScopeMs(fp, "Culling", PROF_RENDER_CULLING, renderGameTotal, frames, "of Render Total");
	fprintf(fp, "Deform: %.2f ms (%.1f%% of Render Total)\n", deformMs, renderGameTotal > 0 ? (deformMs / renderGameTotal) * 100.0 : 0.0);
	WriteScopeMs(fp, "  BoneSample", PROF_DEFORM_BONE_SAMPLE, deformMs, frames, "of Deform");
	WriteScopeMs(fp, "  UpdateWorldMatrices", PROF_DEFORM_MATRICES, deformMs, frames, "of Deform");
	WriteScopeMs(fp, "  CPU Skin", PROF_DEFORM_SKINNING, deformMs, frames, "of Deform");
	WriteScopeMs(fp, "  VB Lock", PROF_DEFORM_VB_LOCK, deformMs, frames, "of Deform");
	WriteScopeMs(fp, "  Horse Deform", PROF_DEFORM_HORSE, deformMs, frames, "of Deform");
	if (frames)
	{
		fprintf(fp, "  Deform Calls/frame: %.1f\n", counterPerFrame(PROF_COUNTER_DEFORM_CALLS));
		fprintf(fp, "  GPU Skin/frame: %.1f\n", counterPerFrame(PROF_COUNTER_GPU_SKIN_CALLS));
		fprintf(fp, "  CPU Skin/frame: %.1f\n", counterPerFrame(PROF_COUNTER_CPU_SKIN_CALLS));
		fprintf(fp, "  Skipped deform/frame: %.1f\n", counterPerFrame(PROF_COUNTER_DEFORM_SKIPPED));
		fprintf(fp, "  Visible chars/frame: %.1f\n", counterPerFrame(PROF_COUNTER_VISIBLE_DEFORM_CHARS));
	}
	fprintf(fp, "Shadow Setup: %.2f ms (%.1f%% of Render Total)\n", shadowMs, renderGameTotal > 0 ? (shadowMs / renderGameTotal) * 100.0 : 0.0);
	WriteScopeMs(fp, "  RT Begin", PROF_SHADOW_RT_BEGIN, shadowMs, frames, "of Shadow Setup");
	WriteScopeMs(fp, "  Character Shadow", PROF_SHADOW_CHAR_RENDER, shadowMs, frames, "of Shadow Setup");
	WriteScopeMs(fp, "  RT End/Restore", PROF_SHADOW_RT_END, shadowMs, frames, "of Shadow Setup");
	fprintf(fp, "  Light/view matrix setup: N/A\n");
	fprintf(fp, "  Terrain shadow pass: N/A\n");
	fprintf(fp, "Background: %.2f ms (%.1f%% of Render Total)\n", bgTotal, renderGameTotal > 0 ? (bgTotal / renderGameTotal) * 100.0 : 0.0);
	WriteScopeMs(fp, "  Terrain", PROF_BG_TERRAIN, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  Terrain Patches", PROF_BG_TERRAIN_PATCHES, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  Objects", PROF_BG_OBJECTS, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  SpeedTree", PROF_BG_SPEEDTREE, bgTotal, frames, "of Background");
	fprintf(fp, "    Trees visible/frame: N/A\n");
	fprintf(fp, "    Trees rendered/frame: N/A\n");
	fprintf(fp, "    Draw calls/frame: %.1f\n", drawPerFrame(PROF_DRAW_SPEEDTREE));
	fprintf(fp, "    Triangles/frame: %.1f\n", triPerFrame(PROF_DRAW_SPEEDTREE));
	fprintf(fp, "    Branch/Leaf/Billboard/LOD: N/A\n");
	WriteScopeMs(fp, "  Sky", PROF_BG_SKY, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  Dungeon/Map Objects", PROF_BG_DUNGEON, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  Static Shadows", PROF_BG_STATIC_SHADOWS, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  Dynamic Shadows", PROF_BG_DYNAMIC_SHADOWS, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  BeforeLensFlare", PROF_BG_BEFORE_LENSFLARE, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  AfterLensFlare", PROF_BG_AFTER_LENSFLARE, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  Water", PROF_BG_WATER, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  Snow", PROF_BG_SNOW, bgTotal, frames, "of Background");
	WriteScopeMs(fp, "  Other", PROF_BG_OTHER, bgTotal, frames, "of Background");
	fprintf(fp, "Characters: %.2f ms (%.1f%% of Render Total)\n", AvgScopeMs(PROF_RENDER_CHARACTERS, frames),
		renderGameTotal > 0 ? (AvgScopeMs(PROF_RENDER_CHARACTERS, frames) / renderGameTotal) * 100.0 : 0.0);
	if (frames)
		fprintf(fp, "  Characters rendered/frame: %.1f\n", counterPerFrame(PROF_COUNTER_CHARS_RENDERED));
	fprintf(fp, "  Render normal/attachments/shadows/state: N/A\n");
	fprintf(fp, "  Draw calls/frame: %.1f\n", drawPerFrame(PROF_DRAW_CHARACTERS));
	fprintf(fp, "  Triangles/frame: %.1f\n", triPerFrame(PROF_DRAW_CHARACTERS));
	fprintf(fp, "Effects: %.2f ms (%.1f%% of Render Total)\n", effectsMs, renderGameTotal > 0 ? (effectsMs / renderGameTotal) * 100.0 : 0.0);
	WriteScopeMs(fp, "  Attached Render", PROF_RENDER_EFFECTS_ATTACHED_RND, effectsMs, frames, "of Effects");
	WriteScopeMs(fp, "  World Render", PROF_RENDER_EFFECTS_WORLD_RND, effectsMs, frames, "of Effects");
	fprintf(fp, "  Particles: N/A\n");
	fprintf(fp, "  Mesh Effects: N/A\n");
	WriteScopeMs(fp, "  Map Flush", PROF_RENDER_EFFECTS_MAP_FLUSH, effectsMs, frames, "of Effects");
	WriteScopeMs(fp, "Flying", PROF_RENDER_FLYING, renderGameTotal, frames, "of Render Total");
	WriteScopeMs(fp, "LensFlare", PROF_RENDER_LENSFLARE, renderGameTotal, frames, "of Render Total");
	WriteScopeMs(fp, "PostProcess", PROF_RENDER_POSTPROCESS, renderGameTotal, frames, "of Render Total");
	fprintf(fp, "Render Total: %.2f ms\n\n", renderGameTotal);

	fprintf(fp, "--- UI WINDOWS BREAKDOWN (inside UI Windows Total, reference only) ---\n");
	fprintf(fp, "UI Windows Total: %.2f ms (%.1f%% of Render/UI Total)\n",
		uiWindows, renderUiTop > 0.0 ? (uiWindows / renderUiTop) * 100.0 : 0.0);
	fprintf(fp, "  (nested scopes; not added again to Accounted Total)\n");
	WriteScopeMs(fp, "  RenderGame", PROF_RENDER_GAME, uiWindows, frames, "of UI Windows Total");
	fprintf(fp, "  TextTails: %.2f ms (%.1f%% of UI Windows Total)\n",
		textTailsInRender, uiWindows > 0.0 ? (textTailsInRender / uiWindows) * 100.0 : 0.0);
	WriteScopeMs(fp, "    TT Update", PROF_TEXTTAILS_UPDATE, textTailsInRender, frames, "of TextTails");
	WriteScopeMs(fp, "    TT Picking", PROF_TEXTTAILS_PICKING, textTailsInRender, frames, "of TextTails");
	WriteScopeMs(fp, "    TT Arrange", PROF_TEXTTAILS_ARRANGE, textTailsInRender, frames, "of TextTails");
	WriteScopeMs(fp, "    TT Render", PROF_TEXTTAILS_RENDER, textTailsInRender, frames, "of TextTails");
	WriteScopeMs(fp, "  PythonUI Render", PROF_PYTHON_UI_RENDER, uiWindows, frames, "of UI Windows Total");
	WriteScopeMs(fp, "    PythonUI Picking", PROF_PYTHON_UI_PICKING, pyRender, frames, "of PythonUI Render");
	if (pyScript > 0.001)
		fprintf(fp, "    PythonUI Script (mouse handler): %.2f ms (not in PythonUI Render scope)\n", pyScript);
	fprintf(fp, "  UI Other (residual): %.2f ms (%.1f%% of UI Windows Total)\n",
		uiOther, uiWindows > 0.0 ? (uiOther / uiWindows) * 100.0 : 0.0);
	fprintf(fp, "  Breakdown sum (RenderGame+TextTails+PythonUI Render): %.2f ms (UI measured: %.2f ms)\n",
		uiBreakdownSum, uiWindows);
	fprintf(fp, "\n");

	fprintf(fp, "--- CHARACTER / GRANNY (per frame) ---\n");
	fprintf(fp, "Characters rendered/frame: %.1f\n", counterPerFrame(PROF_COUNTER_CHARS_RENDERED));
	fprintf(fp, "Models rendered/frame: %.1f\n", counterPerFrame(PROF_COUNTER_MODELS_RENDERED));
	fprintf(fp, "Deform Calls/frame: %.1f\n", counterPerFrame(PROF_COUNTER_DEFORM_CALLS));
	fprintf(fp, "Bones sampled/frame: %.1f\n", counterPerFrame(PROF_COUNTER_BONES_SAMPLED));
	fprintf(fp, "Animations sampled/frame: %.1f\n", counterPerFrame(PROF_COUNTER_ANIMATIONS_SAMPLED));
	fprintf(fp, "GPU Skin/frame: %.1f\n", counterPerFrame(PROF_COUNTER_GPU_SKIN_CALLS));
	fprintf(fp, "CPU Skin/frame: %.1f\n", counterPerFrame(PROF_COUNTER_CPU_SKIN_CALLS));
	fprintf(fp, "VB locks/frame: %.1f\n", counterPerFrame(PROF_COUNTER_VB_LOCK));
	fprintf(fp, "Characters Draw Calls/frame: %.1f\n", drawPerFrame(PROF_DRAW_CHARACTERS));
	fprintf(fp, "Characters Triangles/frame: %.1f\n", triPerFrame(PROF_DRAW_CHARACTERS));
	if (counterPerFrame(PROF_COUNTER_CHARS_RENDERED) > 0.0 &&
		drawPerFrame(PROF_DRAW_CHARACTERS) <= 0.0)
		fprintf(fp, "WARNING: Characters rendered but Draw Calls category is 0 (check PROFILE_SET_DRAW_CATEGORY)\n");
	if (counterPerFrame(PROF_COUNTER_CHARS_RENDERED) > 0.0 &&
		triPerFrame(PROF_DRAW_CHARACTERS) <= 0.0)
		fprintf(fp, "WARNING: Characters rendered but Triangles category is 0\n");
	fprintf(fp, "Material changes/frame: %.1f\n", counterPerFrame(PROF_COUNTER_MATERIAL_CHANGES));
	fprintf(fp, "Texture changes/frame: %.1f\n", counterPerFrame(PROF_COUNTER_TEXTURE_CHANGES));
	fprintf(fp, "Skipped deform/frame (frustum+overload): %.1f\n", counterPerFrame(PROF_COUNTER_DEFORM_SKIPPED));
	fprintf(fp, "\n");

	fprintf(fp, "--- DRAW CALLS BY CATEGORY (per frame) ---\n");
	fprintf(fp, "Draw Calls/frame: %.1f\n", counterPerFrame(PROF_COUNTER_DRAW_CALLS));
	fprintf(fp, "  Terrain: %.1f\n", drawPerFrame(PROF_DRAW_TERRAIN));
	fprintf(fp, "  SpeedTree: %.1f\n", drawPerFrame(PROF_DRAW_SPEEDTREE));
	fprintf(fp, "  Characters: %.1f\n", drawPerFrame(PROF_DRAW_CHARACTERS));
	fprintf(fp, "  Shadows: %.1f\n", drawPerFrame(PROF_DRAW_SHADOWS));
	fprintf(fp, "  Effects: %.1f\n", drawPerFrame(PROF_DRAW_EFFECTS));
	fprintf(fp, "  UI: %.1f\n", drawPerFrame(PROF_DRAW_UI));
	fprintf(fp, "  Text: %.1f\n", drawPerFrame(PROF_DRAW_TEXT));
	fprintf(fp, "  Other: %.1f\n", drawPerFrame(PROF_DRAW_OTHER));
	fprintf(fp, "Triangles/frame: %.1f\n", counterPerFrame(PROF_COUNTER_TRIANGLES));
	fprintf(fp, "  Terrain: %.1f\n", triPerFrame(PROF_DRAW_TERRAIN));
	fprintf(fp, "  SpeedTree: %.1f\n", triPerFrame(PROF_DRAW_SPEEDTREE));
	fprintf(fp, "  Characters: %.1f\n", triPerFrame(PROF_DRAW_CHARACTERS));
	fprintf(fp, "  Effects: %.1f\n", triPerFrame(PROF_DRAW_EFFECTS));
	fprintf(fp, "  UI: %.1f\n", triPerFrame(PROF_DRAW_UI));
	fprintf(fp, "  Other: %.1f\n", triPerFrame(PROF_DRAW_OTHER));
	fprintf(fp, "Terrain patches/frame: %.1f\n", counterPerFrame(PROF_COUNTER_TERRAIN_PATCHES));
	fprintf(fp, "Objects rendered/frame: %.1f\n", counterPerFrame(PROF_COUNTER_OBJECTS_RENDERED));
	fprintf(fp, "Effects rendered/frame: %.1f\n", counterPerFrame(PROF_COUNTER_EFFECTS_RENDERED));
	fprintf(fp, "TextTails visible/frame: %.1f\n", counterPerFrame(PROF_COUNTER_TEXTTAIL_VISIBLE));
	fprintf(fp, "\n");

#ifdef ENABLE_OVERLOAD_PROTECTION
	if (!m_sessionWasRaw)
	{
		fprintf(fp, "--- OVERLOAD PROTECTION (per frame avg) ---\n");
		fprintf(fp, "Overload Level: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_LEVEL));
		fprintf(fp, "Visible Entities: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_VISIBLE_ENTITIES));
		fprintf(fp, "Skipped Deform: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_SKIPPED_DEFORM));
		fprintf(fp, "Skipped Render: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_SKIPPED_RENDER));
		fprintf(fp, "Skipped Shadows: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_SKIPPED_SHADOWS));
		fprintf(fp, "Skipped TextTails: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_SKIPPED_TEXTTAILS));
		fprintf(fp, "Skipped Effects: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_SKIPPED_EFFECTS));
		fprintf(fp, "Animation LOD entities: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_ANIM_LOD));
		fprintf(fp, "Draw Calls saved estimate: %.1f\n", counterPerFrame(PROF_COUNTER_OVERLOAD_DRAW_CALLS_SAVED));
		fprintf(fp, "(Level 0=off, 1=100+ mobs, 2=200+, 3=350+, 4=500+ stress)\n\n");
	}
#endif

	fprintf(fp, "--- PROFILE SANITY CHECK ---\n");
	fprintf(fp, "Avg frame from FPS: %.2f ms\n", avgFrameFromFps);
	fprintf(fp, "Frame Total Real: %.2f ms\n", frameTotalReal);
	fprintf(fp, "GRAND TOTAL (budget): %.2f ms\n", grandTotal);
	fprintf(fp, "Accounted Total: %.2f ms\n", accountedTotal);
	fprintf(fp, "Untracked: %.2f ms\n", untracked);
	fprintf(fp, "Accounted > GRAND TOTAL warning: %s\n", doubleCountWarning ? "YES" : "NO");
	if (untracked < -0.05)
		fprintf(fp, "Negative untracked: %.2f ms (overlap/double-count in scopes)\n", untracked);
	if (fabs(frameTotalReal - avgFrameFromFps) > 0.5)
		fprintf(fp, "WARNING: Frame Total Real vs Avg Frame From FPS differ by %.2f ms\n", fabs(frameTotalReal - avgFrameFromFps));
	fprintf(fp, "\nReport file: %s\n", path);

	fclose(fp);
	Tracef("Render profile saved: %s\n", path);
}

CRenderProfileScope::CRenderProfileScope(EProfileScope scope)
	: m_scope(scope)
	, m_started(false)
{
	CRenderProfiler* pProfiler = CRenderProfiler::InstancePtr();
	if (pProfiler && pProfiler->IsRunning())
	{
		pProfiler->BeginScope(scope);
		m_started = true;
	}
}

CRenderProfileScope::~CRenderProfileScope()
{
	if (!m_started)
		return;
	CRenderProfiler* pProfiler = CRenderProfiler::InstancePtr();
	if (pProfiler)
		pProfiler->EndScope(m_scope);
}

#endif
