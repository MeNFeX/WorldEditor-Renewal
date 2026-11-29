#pragma once

/*
 * Always-on graphics / frame cost log (1 Hz).
 * Output: client-test/logs/graphics-perf-log.txt
 *
 * Use while FPS drops / character hitch: see which bucket eats the frame
 * (updChars / shadow / deform / effects) + entity counts + memory.
 */

#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <string.h>
#include <psapi.h>

#include "ClientPath.h"
#include "Timer.h"

#pragma comment(lib, "psapi.lib")

#ifndef GRAPHICS_PERF_LOG_FILE
#define GRAPHICS_PERF_LOG_FILE CLIENT_LOG_PATH("graphics-perf-log.txt")
#endif

// F9 overlay still fills in-memory stats. This only controls graphics-perf-log.txt.
#ifndef ENABLE_GRAPHICS_PERF_FILE_LOG
#define ENABLE_GRAPHICS_PERF_FILE_LOG 0
#endif

enum EGfxPerfBucket
{
	GFXPERF_UPD_CHARS = 0,
	GFXPERF_UPD_EFFECTS,
	GFXPERF_UPD_OTHER,
	GFXPERF_DEFORM,
	GFXPERF_SHADOW,
	GFXPERF_BG,
	GFXPERF_CHARS_RENDER,
	GFXPERF_EFFECTS_RENDER,
	GFXPERF_UI,
	GFXPERF_PRESENT,
	// v89: buckets for the former "gap" (exclusive time, see CGraphicsPerfScope).
	GFXPERF_NET,          // CPythonNetworkStream::Process (packet handling)
	GFXPERF_PY_UPDATE,    // OnUIUpdate minus UpdateGame (Python OnUpdate + UI windows update)
	GFXPERF_PY_RENDER,    // OnUIRender minus RenderGame (Python OnRender, text tails, UI windows draw)
	GFXPERF_ITEMS,        // ground items: update + pick + render
	GFXPERF_RESOURCE,     // v92: CResourceManager::Update (deferred loads / GC on main thread)
	GFXPERF_CULL,         // v92: CCullingManager::Update + mouse/camera update
	GFXPERF_SCENE,        // v91: RenderGame parts not in another bucket (cull, grass, water, RT models, map fx, flying, flare, postFX, damage numbers)
	GFXPERF_TEXTTAIL,     // v107: CPythonTextTail update/showing/arrange/render (name tags), carved out of pyU/pyR
	GFXPERF_PY_WND,       // v107: CWindowManager::Update/Render (UI window tree incl. Python window callbacks), carved out of pyU/pyR
	GFXPERF_PY_CB,        // v108: Python OnUpdate/OnRender window callbacks (exclusive of nested C++ buckets), carved out of wnd
	GFXPERF_FRAME_TOTAL,
	GFXPERF_BUCKET_COUNT
};

inline FILE*& GraphicsPerfLog_File()
{
	static FILE* s_fp = NULL;
	return s_fp;
}

inline unsigned long long& GraphicsPerfLog_QpcFreq()
{
	static unsigned long long s_freq = 0;
	return s_freq;
}

inline LONGLONG* GraphicsPerfLog_AccumTicks()
{
	static LONGLONG s_accum[GFXPERF_BUCKET_COUNT];
	return s_accum;
}

inline DWORD& GraphicsPerfLog_FrameCount()
{
	static DWORD s_n = 0;
	return s_n;
}

inline DWORD& GraphicsPerfLog_LastFlushMs()
{
	static DWORD s_ms = 0;
	return s_ms;
}

inline DWORD& GraphicsPerfLog_WorstFrameMs()
{
	static DWORD s_w = 0;
	return s_w;
}

// Incremented on every 1 Hz flush; PerfBenchLog uses it to pick up each new
// per-frame bucket average exactly once (weighted by LastFlushFrames).
inline DWORD& GraphicsPerfLog_FlushSeq()
{
	static DWORD s_seq = 0;
	return s_seq;
}

inline DWORD& GraphicsPerfLog_LastFlushFrames()
{
	static DWORD s_n = 0;
	return s_n;
}

inline DWORD& GraphicsPerfLog_SumFrameMs()
{
	static DWORD s_s = 0;
	return s_s;
}

inline void GraphicsPerfLog_Ensure()
{
	if (GraphicsPerfLog_QpcFreq() == 0)
	{
		LARGE_INTEGER f;
		QueryPerformanceFrequency(&f);
		GraphicsPerfLog_QpcFreq() = (unsigned long long)f.QuadPart;
	}

#if !ENABLE_GRAPHICS_PERF_FILE_LOG
	return;
#endif

	FILE*& fp = GraphicsPerfLog_File();
	if (fp)
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);

	const char* root = ClientPath_GetClientRoot();
	char absPath[MAX_PATH];
	if (root && root[0])
	{
		_snprintf(absPath, sizeof(absPath), "%s\\%s", root, GRAPHICS_PERF_LOG_FILE);
		absPath[sizeof(absPath) - 1] = '\0';
		fp = fopen(absPath, "w");
	}
	if (!fp)
		fp = fopen(GRAPHICS_PERF_LOG_FILE, "w");

	GraphicsPerfLog_LastFlushMs() = ELTimer_GetMSec();
	if (!fp)
		return;

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);
	fprintf(fp,
		"=== GRAPHICS PERF LOG (1Hz) ===\n"
		"time=%04d-%02d-%02d %02d:%02d:%02d\n"
		"file=%s\n"
		"legend: tot=wall frame | accounted=sum scopes | gap=tot-accounted\n"
		"  gap large + pre high  => GPU/Present (vsync or fillrate)\n"
		"  gap large + pre low   => Python/net/unscoped CPU\n"
		"  shd/bg high CPU       => submit cost (draw calls / SpeedTree)\n"
		"columns: fps avg worst | mem | entities | shadow+csm | cfg | ms buckets | gap\n"
		"====\n",
		ctm.tm_year + 1900, ctm.tm_mon + 1, ctm.tm_mday,
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		GRAPHICS_PERF_LOG_FILE);
	fflush(fp);
}

// Capture is OFF by default so Unlimited peak FPS is not taxed by QPC scopes + 1 Hz file I/O.
// Debug overlay (F9) / GfxPerf panel turns it on; set true for always-on file logging.
inline bool& GraphicsPerfLog_CaptureEnabledRef()
{
	static bool s_enabled = false;
	return s_enabled;
}

inline bool GraphicsPerfLog_IsCaptureEnabled()
{
	return GraphicsPerfLog_CaptureEnabledRef();
}

inline void GraphicsPerfLog_SetCaptureEnabled(bool enabled)
{
	GraphicsPerfLog_CaptureEnabledRef() = enabled;
	if (!enabled)
	{
		memset(GraphicsPerfLog_AccumTicks(), 0, sizeof(LONGLONG) * GFXPERF_BUCKET_COUNT);
		GraphicsPerfLog_FrameCount() = 0;
		GraphicsPerfLog_SumFrameMs() = 0;
		GraphicsPerfLog_WorstFrameMs() = 0;
	}
}

// Per-frame copy of the bucket ticks (never reset by the 1 Hz flush): PerfBenchLog
// reads and clears it every frame to explain hitches (HITCH lines).
inline LONGLONG* GraphicsPerfLog_FrameTicks()
{
	static LONGLONG s_frame[GFXPERF_BUCKET_COUNT];
	return s_frame;
}

inline void GraphicsPerfLog_AddTicks(EGfxPerfBucket bucket, LONGLONG ticks)
{
	if (!GraphicsPerfLog_IsCaptureEnabled())
		return;
	if (bucket < 0 || bucket >= GFXPERF_BUCKET_COUNT || ticks <= 0)
		return;
	GraphicsPerfLog_AccumTicks()[bucket] += ticks;
	GraphicsPerfLog_FrameTicks()[bucket] += ticks;
}

inline void GraphicsPerfLog_OnFrameEnd(DWORD frameMs)
{
	if (!GraphicsPerfLog_IsCaptureEnabled())
		return;
	GraphicsPerfLog_Ensure();
	++GraphicsPerfLog_FrameCount();
	GraphicsPerfLog_SumFrameMs() += frameMs;
	if (frameMs > GraphicsPerfLog_WorstFrameMs())
		GraphicsPerfLog_WorstFrameMs() = frameMs;
}

inline double GraphicsPerfLog_MsFromTicks(LONGLONG ticks)
{
	const unsigned long long freq = GraphicsPerfLog_QpcFreq();
	if (freq == 0 || ticks <= 0)
		return 0.0;
	return (double)ticks * 1000.0 / (double)freq;
}

struct SGraphicsPerfSnapshot
{
	unsigned alive;
	unsigned stones;
	unsigned effects;
	unsigned metinBatched;
	unsigned metinReject;
	unsigned metinShadow;
	unsigned shadowMapSize;
	unsigned cascadeSize[4];
	int shadowType;
	int treeShadow;
	float shadowRange;
	unsigned targetFps;
	int vsync;
	int tearing;
	int msaa;
	unsigned width;
	unsigned height;
	unsigned drawCalls;
	unsigned triangles;
};

// Filled by caller (PythonApplication) once per flush.
inline SGraphicsPerfSnapshot& GraphicsPerfLog_PendingSnap()
{
	static SGraphicsPerfSnapshot s;
	return s;
}

inline void GraphicsPerfLog_SetSnapshot(const SGraphicsPerfSnapshot& snap)
{
	if (!GraphicsPerfLog_IsCaptureEnabled())
		return;
	GraphicsPerfLog_PendingSnap() = snap;
}

struct SGraphicsPerfDisplay
{
	float fps;
	float avgMs;
	float worstMs;
	float ms[GFXPERF_BUCKET_COUNT];
	SGraphicsPerfSnapshot snap;
	bool valid;

	SGraphicsPerfDisplay()
		: fps(0.0f)
		, avgMs(0.0f)
		, worstMs(0.0f)
		, valid(false)
	{
		memset(ms, 0, sizeof(ms));
		ZeroMemory(&snap, sizeof(snap));
	}
};

inline SGraphicsPerfDisplay& GraphicsPerfLog_LastDisplay()
{
	static SGraphicsPerfDisplay s;
	return s;
}

inline void GraphicsPerfLog_FlushIfDue()
{
	if (!GraphicsPerfLog_IsCaptureEnabled())
		return;

	const DWORD now = ELTimer_GetMSec();
	if (now - GraphicsPerfLog_LastFlushMs() < 1000)
		return;

	const DWORD n = GraphicsPerfLog_FrameCount();
	if (n == 0)
	{
		GraphicsPerfLog_LastFlushMs() = now;
		return;
	}

	const DWORD sumMs = GraphicsPerfLog_SumFrameMs();
	const DWORD worst = GraphicsPerfLog_WorstFrameMs();
	const float avgMs = (float)sumMs / (float)n;
	const float fps = (avgMs > 0.01f) ? (1000.0f / avgMs) : 0.0f;

	LONGLONG* a = GraphicsPerfLog_AccumTicks();
	const double invN = 1.0 / (double)n;
	const SGraphicsPerfSnapshot& s = GraphicsPerfLog_PendingSnap();

	SGraphicsPerfDisplay& disp = GraphicsPerfLog_LastDisplay();
	disp.fps = fps;
	disp.avgMs = avgMs;
	disp.worstMs = (float)worst;
	disp.snap = s;
	for (int i = 0; i < GFXPERF_BUCKET_COUNT; ++i)
		disp.ms[i] = (float)(GraphicsPerfLog_MsFromTicks(a[i]) * invN);
	disp.valid = true;
	GraphicsPerfLog_LastFlushFrames() = n;
	++GraphicsPerfLog_FlushSeq();

	FILE* fp = GraphicsPerfLog_File();
	if (!fp)
	{
		memset(a, 0, sizeof(LONGLONG) * GFXPERF_BUCKET_COUNT);
		GraphicsPerfLog_FrameCount() = 0;
		GraphicsPerfLog_SumFrameMs() = 0;
		GraphicsPerfLog_WorstFrameMs() = 0;
		GraphicsPerfLog_LastFlushMs() = now;
		return;
	}

	PROCESS_MEMORY_COUNTERS_EX pmc;
	ZeroMemory(&pmc, sizeof(pmc));
	pmc.cb = sizeof(pmc);
	double wsMB = 0.0, privMB = 0.0;
	if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
	{
		wsMB = (double)pmc.WorkingSetSize / (1024.0 * 1024.0);
		privMB = (double)(pmc.PrivateUsage ? pmc.PrivateUsage : pmc.PagefileUsage) / (1024.0 * 1024.0);
	}

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);

	const double accounted =
		disp.ms[GFXPERF_UPD_CHARS] + disp.ms[GFXPERF_UPD_EFFECTS] + disp.ms[GFXPERF_UPD_OTHER] +
		disp.ms[GFXPERF_DEFORM] + disp.ms[GFXPERF_SHADOW] + disp.ms[GFXPERF_BG] +
		disp.ms[GFXPERF_CHARS_RENDER] + disp.ms[GFXPERF_EFFECTS_RENDER] +
		disp.ms[GFXPERF_UI] + disp.ms[GFXPERF_PRESENT];
	const double gap = (avgMs > accounted) ? (avgMs - accounted) : 0.0;
	const char* bindHint = "mixed";
	if (gap >= avgMs * 0.45 && disp.ms[GFXPERF_PRESENT] >= gap * 0.35)
		bindHint = "GPU/Present";
	else if (gap >= avgMs * 0.45)
		bindHint = "unscoped/CPU";
	else if (disp.ms[GFXPERF_SHADOW] + disp.ms[GFXPERF_BG] >= accounted * 0.55)
		bindHint = "submit/shadow+bg";

	fprintf(fp,
		"%02d:%02d:%02d | fps=%.1f avg=%.1fms worst=%ums | memWS=%.0fMB priv=%.0fMB | "
		"alive=%u stones=%u efx=%u | metin bat=%u rej=%u sh=%u | "
		"shadowMap=%u type=%d treeSh=%d range=%.2f csm=%u/%u/%u/%u | "
		"cfg: tgtFps=%u vsync=%d tear=%d msaa=%d res=%ux%u draws=%u tris=%u | "
		"ms: updC=%.2f updE=%.2f updO=%.2f def=%.2f shd=%.2f bg=%.2f chr=%.2f efxR=%.2f ui=%.2f pre=%.2f | "
		"tot=%.1f acct=%.2f gap=%.2f (%s)\n",
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		fps, avgMs, worst,
		wsMB, privMB,
		s.alive, s.stones, s.effects,
		s.metinBatched, s.metinReject, s.metinShadow,
		s.shadowMapSize, s.shadowType, s.treeShadow, s.shadowRange,
		s.cascadeSize[0], s.cascadeSize[1], s.cascadeSize[2], s.cascadeSize[3],
		s.targetFps, s.vsync, s.tearing, s.msaa, s.width, s.height, s.drawCalls, s.triangles,
		disp.ms[GFXPERF_UPD_CHARS],
		disp.ms[GFXPERF_UPD_EFFECTS],
		disp.ms[GFXPERF_UPD_OTHER],
		disp.ms[GFXPERF_DEFORM],
		disp.ms[GFXPERF_SHADOW],
		disp.ms[GFXPERF_BG],
		disp.ms[GFXPERF_CHARS_RENDER],
		disp.ms[GFXPERF_EFFECTS_RENDER],
		disp.ms[GFXPERF_UI],
		disp.ms[GFXPERF_PRESENT],
		avgMs, accounted, gap, bindHint);

	if (worst >= 33)
	{
		fprintf(fp,
			"  !! hitch: worst>=33ms (~30fps) — check shadow/deform/updChars/pre above; "
			"if privMB climbs every second → alloc churn/leak\n");
	}
	if (s.vsync && fps < 200.0f && gap >= 2.0)
	{
		fprintf(fp,
			"  tip: vsync=ON — Present waits on refresh; disable VSYNC for uncapped FPS tests\n");
	}
	fflush(fp);

	memset(a, 0, sizeof(LONGLONG) * GFXPERF_BUCKET_COUNT);
	GraphicsPerfLog_FrameCount() = 0;
	GraphicsPerfLog_SumFrameMs() = 0;
	GraphicsPerfLog_WorstFrameMs() = 0;
	GraphicsPerfLog_LastFlushMs() = now;
}

// Scopes nest: every bucket gets EXCLUSIVE time (a child scope's time is removed
// from its parent), so the buckets add up without double counting.
// Main-thread only by design; thread_local keeps a stray worker call harmless.
class CGraphicsPerfScope
{
public:
	explicit CGraphicsPerfScope(EGfxPerfBucket bucket)
		: m_bucket(bucket)
		, m_start(0)
		, m_childTicks(0)
		, m_parent(NULL)
		, m_active(false)
	{
		if (!GraphicsPerfLog_IsCaptureEnabled())
			return;
		CGraphicsPerfScope*& cur = Current();
		m_parent = cur;
		cur = this;
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		m_start = t.QuadPart;
		m_active = true;
	}

	~CGraphicsPerfScope()
	{
		if (!m_active)
			return;
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		const LONGLONG elapsed = t.QuadPart - m_start;
		GraphicsPerfLog_AddTicks(m_bucket, elapsed - m_childTicks);
		if (m_parent)
			m_parent->m_childTicks += elapsed;
		Current() = m_parent;
	}

public:
	// v118: bucket of the innermost open scope on this thread (-1 = none).
	static int CurrentBucketIndex()
	{
		const CGraphicsPerfScope* c = Current();
		return c ? (int)c->m_bucket : -1;
	}

private:
	static CGraphicsPerfScope*& Current()
	{
		static thread_local CGraphicsPerfScope* s_cur = NULL;
		return s_cur;
	}

	EGfxPerfBucket m_bucket;
	LONGLONG m_start;
	LONGLONG m_childTicks;
	CGraphicsPerfScope* m_parent;
	bool m_active;

	CGraphicsPerfScope(const CGraphicsPerfScope&);
	CGraphicsPerfScope& operator=(const CGraphicsPerfScope&);
};

#define GFXPERF_SCOPE_CAT2(a, b) a##b
#define GFXPERF_SCOPE_CAT(a, b) GFXPERF_SCOPE_CAT2(a, b)
#define GFXPERF_SCOPE(bucket) CGraphicsPerfScope GFXPERF_SCOPE_CAT(_gfxPerfScope_, __LINE__)(bucket)

// v118: CPU time of draw submission (state commit + CB upload + Draw call) per
// CPU bucket. Overlay only: it does NOT change the exclusive bucket totals. Tells
// how much of chr/efx/bg/shd is D3D11 submission (what deferred contexts could
// move to other cores) vs. engine-side work. Slot GFXPERF_BUCKET_COUNT = no scope.
inline LONGLONG* GraphicsPerfLog_SubmitTicks()
{
	static LONGLONG s_ticks[GFXPERF_BUCKET_COUNT + 1] = {};
	return s_ticks;
}
inline unsigned* GraphicsPerfLog_SubmitCalls()
{
	static unsigned s_calls[GFXPERF_BUCKET_COUNT + 1] = {};
	return s_calls;
}
inline void GraphicsPerfLog_ResetSubmit()
{
	memset(GraphicsPerfLog_SubmitTicks(), 0, sizeof(LONGLONG) * (GFXPERF_BUCKET_COUNT + 1));
	memset(GraphicsPerfLog_SubmitCalls(), 0, sizeof(unsigned) * (GFXPERF_BUCKET_COUNT + 1));
}
class CGraphicsSubmitScope
{
public:
	CGraphicsSubmitScope() : m_start(0), m_active(false)
	{
		int& depth = Depth();
		if (depth++ != 0 || !GraphicsPerfLog_IsCaptureEnabled())
			return;
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		m_start = t.QuadPart;
		m_active = true;
	}
	~CGraphicsSubmitScope()
	{
		--Depth();
		if (!m_active)
			return;
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		int b = CGraphicsPerfScope::CurrentBucketIndex();
		if (b < 0 || b >= (int)GFXPERF_BUCKET_COUNT)
			b = (int)GFXPERF_BUCKET_COUNT;
		GraphicsPerfLog_SubmitTicks()[b] += t.QuadPart - m_start;
		++GraphicsPerfLog_SubmitCalls()[b];
	}
private:
	static int& Depth()
	{
		static thread_local int s_depth = 0;
		return s_depth;
	}
	LONGLONG m_start;
	bool m_active;
	CGraphicsSubmitScope(const CGraphicsSubmitScope&);
	CGraphicsSubmitScope& operator=(const CGraphicsSubmitScope&);
};
#define GFXPERF_SUBMIT_SCOPE() CGraphicsSubmitScope GFXPERF_SCOPE_CAT(_gfxSubmit_, __LINE__)
