#pragma once

/*
 * PerfBenchLog - always-on, low-overhead benchmark log for before/after comparisons.
 * Output: client-test/logs/perf_bench.txt (APPEND: every run adds a new "RUN" block,
 * so old builds stay in the file and can be compared line by line).
 *
 * Per frame cost: one QueryPerformanceCounter + one histogram increment.
 * Every 10 s of in-game time one line is written:
 *   - precise frame time (QPC, sub-ms) : avg / p50 / p99 / max, fps, 1% low
 *   - CPU buckets (GraphicsPerfLog scopes) averaged over the same window
 *   - scene: map, PC count range, alive entities, effects, draws, tris, cfg
 * On exit a RUN SUMMARY groups windows by scene (map + PCs rounded to 25), so the
 * same scene from two builds can be compared directly.
 *
 * Windows are discarded (not written) when the phase/map changes or a frame stalls
 * >= 500 ms (loading, alt-tab, window drag), so the numbers are not polluted.
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#pragma comment(lib, "advapi32.lib")

#include "ClientPath.h"
#include "GraphicsPerfLog.h"

#ifndef PERF_BENCH_LOG_FILE
#define PERF_BENCH_LOG_FILE CLIENT_LOG_PATH("perf_bench.txt")
#endif

#ifndef PERF_BENCH_WINDOW_MS
#define PERF_BENCH_WINDOW_MS 10000
#endif

#ifndef PERF_BENCH_BUILD_TAG
#define PERF_BENCH_BUILD_TAG "v120"
#endif

enum
{
	PERF_BENCH_HIST_BINS = 1000,      // 0.1 ms bins: 0 .. 100 ms, last bin = 100 ms+
	PERF_BENCH_MAX_SCENES = 24,
	PERF_BENCH_STALL_MS = 500,
	PERF_BENCH_PC_BUCKET = 25,
};

struct SPerfBenchContext
{
	const char* phase;
	const char* map;
	unsigned alive;
	unsigned pcs;
	unsigned effects;
	unsigned groundItems;
	unsigned deadActors;     // actors fading out / shattering (m_kDeadInstList)
	double gpuMsSum;         // GPU ms summed over gpuSamples frames (timestamp queries)
	unsigned gpuSamples;
	unsigned drawCalls;
	unsigned triangles;
	unsigned targetFps;
	int vsync;
	unsigned width;
	unsigned height;
	int msaa;
};

struct SPerfBenchScene
{
	char map[64];
	unsigned pcBucket;
	unsigned windows;
	double sumAvgMs;
	double sumP99Ms;
	double bestAvgMs;
	double sumCpu[GFXPERF_BUCKET_COUNT];
	double sumGpuMs;
	unsigned gpuWindows;
};

struct SPerfBenchState
{
	FILE* fp;
	bool runHeaderWritten;
	LONGLONG freq;
	LONGLONG lastQpc;
	LONGLONG winStartQpc;

	// current window
	unsigned frames;
	double sumMs;
	double maxMs;
	unsigned hitch33;
	unsigned hist[PERF_BENCH_HIST_BINS + 1];
	double bucketSum[GFXPERF_BUCKET_COUNT];
	unsigned bucketFrames;
	DWORD seenFlushSeq;
	unsigned pcMin, pcMax;
	double aliveSum, efxSum, itemsSum, deadSum, drawsSum, trisSum;
	double gpuMsSum;
	unsigned gpuSamples;
	unsigned ctxSamples;

	// context of the current window
	bool inGame;
	char phase[32];
	char map[64];
	unsigned targetFps;
	int vsync;
	unsigned width, height;
	int msaa;

	unsigned windowIndex;
	unsigned discarded;
	unsigned hitchLines;
	DWORD lastSmallHitchMs;
	SPerfBenchContext lastCtx;
	char systemInfo[384];

	SPerfBenchScene scenes[PERF_BENCH_MAX_SCENES];
	unsigned sceneCount;
};

inline SPerfBenchState& PerfBench_State()
{
	static SPerfBenchState s_state;
	static bool s_init = false;
	if (!s_init)
	{
		ZeroMemory(&s_state, sizeof(s_state));
		s_init = true;
	}
	return s_state;
}

// Optional extra line per window (ATH64 v98: GPU time per render pass). EterBase cannot
// include EterLib, so the GPU timer registers itself here. Called with out==NULL to
// reset its accumulators when a window starts / is discarded.
typedef void (*PerfBenchExtraFn)(char* out, size_t outSize);
inline PerfBenchExtraFn& PerfBench_ExtraProvider()
{
	static PerfBenchExtraFn s_fn = NULL;
	return s_fn;
}

// v108: second extra line (per-window Python callback cost). Same reset
// convention: called with (NULL, 0, 0) when a window starts / is discarded.
typedef void (*PerfBenchExtraFn2)(char* out, size_t outSize, unsigned frames);
inline PerfBenchExtraFn2& PerfBench_ExtraProvider2()
{
	static PerfBenchExtraFn2 s_fn = NULL;
	return s_fn;
}

// v114: third extra line (job-queue / worker-thread statistics, PerformanceLib).
inline PerfBenchExtraFn2& PerfBench_ExtraProvider3()
{
	static PerfBenchExtraFn2 s_fn = NULL;
	return s_fn;
}

// v117: fourth extra line (pose bake statistics, EterGrnLib).
inline PerfBenchExtraFn2& PerfBench_ExtraProvider4()
{
	static PerfBenchExtraFn2 s_fn = NULL;
	return s_fn;
}

// v120: fifth extra line (CPythonCharacterManager::Deform phase split).
inline PerfBenchExtraFn2& PerfBench_ExtraProvider5()
{
	static PerfBenchExtraFn2 s_fn = NULL;
	return s_fn;
}

inline void PerfBench_ResetWindow(SPerfBenchState& s)
{
	if (PerfBench_ExtraProvider())
		PerfBench_ExtraProvider()(NULL, 0);
	if (PerfBench_ExtraProvider2())
		PerfBench_ExtraProvider2()(NULL, 0, 0);
	if (PerfBench_ExtraProvider3())
		PerfBench_ExtraProvider3()(NULL, 0, 0);
	if (PerfBench_ExtraProvider4())
		PerfBench_ExtraProvider4()(NULL, 0, 0);
	if (PerfBench_ExtraProvider5())
		PerfBench_ExtraProvider5()(NULL, 0, 0);
	GraphicsPerfLog_ResetSubmit();
	s.frames = 0;
	s.sumMs = 0.0;
	s.maxMs = 0.0;
	s.hitch33 = 0;
	memset(s.hist, 0, sizeof(s.hist));
	memset(s.bucketSum, 0, sizeof(s.bucketSum));
	s.bucketFrames = 0;
	s.seenFlushSeq = GraphicsPerfLog_FlushSeq();
	s.pcMin = 0xFFFFFFFFu;
	s.pcMax = 0;
	s.aliveSum = s.efxSum = s.itemsSum = s.deadSum = s.drawsSum = s.trisSum = 0.0;
	s.gpuMsSum = 0.0;
	s.gpuSamples = 0;
	s.ctxSamples = 0;
	s.winStartQpc = s.lastQpc;
}

inline void PerfBench_FormatLocalTime(char* out, size_t outSize, time_t t)
{
	struct tm tmv = *localtime(&t);
	_snprintf(out, outSize, "%04d-%02d-%02d %02d:%02d:%02d",
		tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
	out[outSize - 1] = '\0';
}

// Link timestamp of the running exe: identifies exactly which build produced a line.
inline time_t PerfBench_ExeLinkTime()
{
	const BYTE* base = (const BYTE*)GetModuleHandleA(NULL);
	if (!base)
		return 0;
	const IMAGE_DOS_HEADER* dos = (const IMAGE_DOS_HEADER*)base;
	if (dos->e_magic != IMAGE_DOS_SIGNATURE)
		return 0;
	const IMAGE_NT_HEADERS* nt = (const IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
	if (nt->Signature != IMAGE_NT_SIGNATURE)
		return 0;
	return (time_t)nt->FileHeader.TimeDateStamp;
}

inline bool PerfBench_EnsureFile(SPerfBenchState& s)
{
	if (s.fp)
		return true;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	const char* root = ClientPath_GetClientRoot();
	if (root && root[0])
	{
		char absPath[MAX_PATH];
		_snprintf(absPath, sizeof(absPath), "%s\\%s", root, PERF_BENCH_LOG_FILE);
		absPath[sizeof(absPath) - 1] = '\0';
		s.fp = fopen(absPath, "a");
	}
	if (!s.fp)
		s.fp = fopen(PERF_BENCH_LOG_FILE, "a");
	if (!s.fp)
		return false;

	if (!s.runHeaderWritten)
	{
		s.runHeaderWritten = true;
		char nowStr[32], linkStr[32];
		PerfBench_FormatLocalTime(nowStr, sizeof(nowStr), time(NULL));
		const time_t link = PerfBench_ExeLinkTime();
		if (link)
			PerfBench_FormatLocalTime(linkStr, sizeof(linkStr), link);
		else
			strcpy(linkStr, "?");
		fprintf(s.fp,
			"\n==== RUN %s | build=%s exeLink=%s | window=%us ====\n"
			"# system: %s\n"
			"# fps/avg = wall frame (QPC) | p50/p99 = frame-time percentiles (ms) | low1 = 1000/p99 (1%% low fps)\n"
			"# max = worst frame | h33 = frames >= 33 ms | cpu = per-frame ms of GFXPERF scopes in the same window\n"
			"# gpu = GPU ms per frame (timestamps) | bound=GPU when gpu >= 90%% of avg frame, else CPU | dead = actors fading out\n"
			"# cpu buckets are EXCLUSIVE (no double counting): net=packets pyU=Python/UI update pyR=Python/UI render+pick (v107: minus tail/wnd) tail=name tags (C++ TextTail) wnd=UI window tree C++ part pycb=Python window OnUpdate/OnRender (pywin line = top windows) item=ground items\n"
			"# scn = RenderGame rest (cull, grass, water, RT models, map fx, flying, flare, postFX, damage numbers)\n"
			"# HITCH = one frame >= 100 ms in game (all >= 250 ms, smaller ones max 1 per 2 s), with that frame's buckets\n"
			"# acct = sum of cpu buckets, gap = avg - acct (unscoped: camera, input, frame pacing) | pre high => waiting on GPU/Present\n"
			"# compare ONLY lines with the same map + pc range + cap/vsync/res. Uncapped FPS (cap=0 vs=0) for tests.\n",
			nowStr, PERF_BENCH_BUILD_TAG, linkStr, (unsigned)(PERF_BENCH_WINDOW_MS / 1000),
			s.systemInfo[0] ? s.systemInfo : "?");
	}
	return true;
}

inline double PerfBench_Percentile(const SPerfBenchState& s, double fraction)
{
	if (s.frames == 0)
		return 0.0;
	// Count from the slow end so p99 is "the frame time 1% of frames are slower than".
	const unsigned target = (unsigned)((double)s.frames * (1.0 - fraction));
	unsigned acc = 0;
	for (int i = PERF_BENCH_HIST_BINS; i >= 0; --i)
	{
		acc += s.hist[i];
		if (acc > target)
			return ((double)i + 0.5) * 0.1;
	}
	return 0.0;
}

inline SPerfBenchScene* PerfBench_FindScene(SPerfBenchState& s, const char* map, unsigned pcBucket)
{
	for (unsigned i = 0; i < s.sceneCount; ++i)
	{
		if (s.scenes[i].pcBucket == pcBucket && strcmp(s.scenes[i].map, map) == 0)
			return &s.scenes[i];
	}
	if (s.sceneCount >= PERF_BENCH_MAX_SCENES)
		return NULL;
	SPerfBenchScene* sc = &s.scenes[s.sceneCount++];
	ZeroMemory(sc, sizeof(*sc));
	strncpy(sc->map, map, sizeof(sc->map) - 1);
	sc->pcBucket = pcBucket;
	sc->bestAvgMs = 1e9;
	return sc;
}

inline void PerfBench_WriteWindow(SPerfBenchState& s)
{
	if (s.frames < 30)
		return;
	if (!PerfBench_EnsureFile(s))
		return;

	const double avgMs = s.sumMs / (double)s.frames;
	const double fps = avgMs > 0.0001 ? 1000.0 / avgMs : 0.0;
	const double p50 = PerfBench_Percentile(s, 0.50);
	const double p99 = PerfBench_Percentile(s, 0.99);
	const double low1 = p99 > 0.0001 ? 1000.0 / p99 : 0.0;

	double cpu[GFXPERF_BUCKET_COUNT];
	double acct = 0.0;
	for (int i = 0; i < GFXPERF_BUCKET_COUNT; ++i)
	{
		cpu[i] = s.bucketFrames ? s.bucketSum[i] / (double)s.bucketFrames : 0.0;
		if (i != GFXPERF_FRAME_TOTAL)
			acct += cpu[i];
	}
	const double gap = avgMs > acct ? avgMs - acct : 0.0;
	const double gpuMs = s.gpuSamples ? s.gpuMsSum / (double)s.gpuSamples : 0.0;

	const double n = s.ctxSamples ? (double)s.ctxSamples : 1.0;
	const unsigned pcMin = (s.pcMin == 0xFFFFFFFFu) ? 0 : s.pcMin;
	const unsigned pcMax = s.pcMax;

	time_t now = time(NULL);
	struct tm tmv = *localtime(&now);
	++s.windowIndex;

	fprintf(s.fp,
		"%02d:%02d:%02d #%u map=%s pc=%u-%u alive=%.0f dead=%.0f efx=%.0f items=%.0f | "
		"fps=%.1f avg=%.2f p50=%.2f p99=%.2f low1=%.1f max=%.1f h33=%u | gpu=%.2f bound=%s | "
		"cpu updC=%.2f updE=%.2f updO=%.2f def=%.2f shd=%.2f bg=%.2f chr=%.2f efx=%.2f ui=%.2f pre=%.2f "
		"net=%.2f pyU=%.2f pyR=%.2f tail=%.2f wnd=%.2f pycb=%.2f item=%.2f scn=%.2f res=%.2f cull=%.2f acct=%.2f gap=%.2f | "
		"draws=%.0f tris=%.0fk | cap=%u vs=%d %ux%u msaa=%d\n",
		tmv.tm_hour, tmv.tm_min, tmv.tm_sec, s.windowIndex,
		s.map[0] ? s.map : "-", pcMin, pcMax, s.aliveSum / n, s.deadSum / n, s.efxSum / n, s.itemsSum / n,
		fps, avgMs, p50, p99, low1, s.maxMs, s.hitch33, gpuMs, gpuMs <= 0.0 ? "?" : (gpuMs >= avgMs * 0.9 ? "GPU" : "CPU"),
		cpu[GFXPERF_UPD_CHARS], cpu[GFXPERF_UPD_EFFECTS], cpu[GFXPERF_UPD_OTHER],
		cpu[GFXPERF_DEFORM], cpu[GFXPERF_SHADOW], cpu[GFXPERF_BG],
		cpu[GFXPERF_CHARS_RENDER], cpu[GFXPERF_EFFECTS_RENDER], cpu[GFXPERF_UI], cpu[GFXPERF_PRESENT],
		cpu[GFXPERF_NET], cpu[GFXPERF_PY_UPDATE], cpu[GFXPERF_PY_RENDER], cpu[GFXPERF_TEXTTAIL], cpu[GFXPERF_PY_WND], cpu[GFXPERF_PY_CB], cpu[GFXPERF_ITEMS], cpu[GFXPERF_SCENE],
		cpu[GFXPERF_RESOURCE], cpu[GFXPERF_CULL],
		acct, gap,
		s.drawsSum / n, s.trisSum / n / 1000.0,
		s.targetFps, s.vsync, s.width, s.height, s.msaa);
	{
		// v118: draw submission CPU time (commit + CB upload + Draw) inside each bucket.
		const LONGLONG* st = GraphicsPerfLog_SubmitTicks();
		const unsigned* sc = GraphicsPerfLog_SubmitCalls();
		const double fr = (double)(s.frames ? s.frames : 1);
		const double tpm = GraphicsPerfLog_MsFromTicks(1000000) / 1000000.0; // ms per tick
		LONGLONG oT = 0;
		unsigned oC = 0;
		for (int i = 0; i <= (int)GFXPERF_BUCKET_COUNT; ++i)
		{
			if (i == GFXPERF_CHARS_RENDER || i == GFXPERF_EFFECTS_RENDER || i == GFXPERF_BG
				|| i == GFXPERF_SHADOW || i == GFXPERF_UI || i == GFXPERF_SCENE || i == GFXPERF_PY_RENDER
				|| i == GFXPERF_TEXTTAIL || i == GFXPERF_ITEMS || i == GFXPERF_PY_WND)
				continue;
			oT += st[i];
			oC += sc[i];
		}
		fprintf(s.fp, "    submit(ms/frame draw+commit | draws/frame): chr=%.3f|%.0f efx=%.3f|%.0f bg=%.3f|%.0f shd=%.3f|%.0f scn=%.3f|%.0f ui=%.3f|%.0f wnd=%.3f|%.0f pyR=%.3f|%.0f tail=%.3f|%.0f item=%.3f|%.0f other=%.3f|%.0f\n",
			st[GFXPERF_CHARS_RENDER] * tpm / fr, sc[GFXPERF_CHARS_RENDER] / fr,
			st[GFXPERF_EFFECTS_RENDER] * tpm / fr, sc[GFXPERF_EFFECTS_RENDER] / fr,
			st[GFXPERF_BG] * tpm / fr, sc[GFXPERF_BG] / fr,
			st[GFXPERF_SHADOW] * tpm / fr, sc[GFXPERF_SHADOW] / fr,
			st[GFXPERF_SCENE] * tpm / fr, sc[GFXPERF_SCENE] / fr,
			st[GFXPERF_UI] * tpm / fr, sc[GFXPERF_UI] / fr,
			st[GFXPERF_PY_WND] * tpm / fr, sc[GFXPERF_PY_WND] / fr,
			st[GFXPERF_PY_RENDER] * tpm / fr, sc[GFXPERF_PY_RENDER] / fr,
			st[GFXPERF_TEXTTAIL] * tpm / fr, sc[GFXPERF_TEXTTAIL] / fr,
			st[GFXPERF_ITEMS] * tpm / fr, sc[GFXPERF_ITEMS] / fr,
			oT * tpm / fr, oC / fr);
		GraphicsPerfLog_ResetSubmit();
	}
	if (PerfBench_ExtraProvider())
	{
		char extra[640];
		extra[0] = '\0';
		PerfBench_ExtraProvider()(extra, sizeof(extra));
		if (extra[0])
			fprintf(s.fp, "    %s\n", extra);
	}
	if (PerfBench_ExtraProvider2())
	{
		char extra2[1024];
		extra2[0] = '\0';
		PerfBench_ExtraProvider2()(extra2, sizeof(extra2), s.frames);
		if (extra2[0])
			fprintf(s.fp, "    %s\n", extra2);
	}
	if (PerfBench_ExtraProvider3())
	{
		char extra3[1024];
		extra3[0] = '\0';
		PerfBench_ExtraProvider3()(extra3, sizeof(extra3), s.frames);
		if (extra3[0])
			fprintf(s.fp, "    %s\n", extra3);
	}
	if (PerfBench_ExtraProvider4())
	{
		char extra4[512];
		extra4[0] = '\0';
		PerfBench_ExtraProvider4()(extra4, sizeof(extra4), s.frames);
		if (extra4[0])
			fprintf(s.fp, "    %s\n", extra4);
	}
	if (PerfBench_ExtraProvider5())
	{
		char extra5[512];
		extra5[0] = '\0';
		PerfBench_ExtraProvider5()(extra5, sizeof(extra5), s.frames);
		if (extra5[0])
			fprintf(s.fp, "    %s\n", extra5);
	}
	fflush(s.fp);

	const unsigned pcMid = (pcMin + pcMax) / 2;
	const unsigned pcBucket = ((pcMid + PERF_BENCH_PC_BUCKET / 2) / PERF_BENCH_PC_BUCKET) * PERF_BENCH_PC_BUCKET;
	SPerfBenchScene* sc = PerfBench_FindScene(s, s.map[0] ? s.map : "-", pcBucket);
	if (sc)
	{
		++sc->windows;
		sc->sumAvgMs += avgMs;
		sc->sumP99Ms += p99;
		if (avgMs < sc->bestAvgMs)
			sc->bestAvgMs = avgMs;
		for (int i = 0; i < GFXPERF_BUCKET_COUNT; ++i)
			sc->sumCpu[i] += cpu[i];
		if (gpuMs > 0.0)
		{
			sc->sumGpuMs += gpuMs;
			++sc->gpuWindows;
		}
	}
}

// GPU adapter string (from GpuFrameTimer_DescribeAdapter); CPU name and RAM are added here.
inline void PerfBench_SetSystemInfo(const char* adapter)
{
	SPerfBenchState& s = PerfBench_State();
	char cpu[128] = "?";
	HKEY hKey = NULL;
	if (RegOpenKeyExA(HKEY_LOCAL_MACHINE, "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", 0, KEY_READ, &hKey) == ERROR_SUCCESS)
	{
		DWORD type = 0, size = sizeof(cpu) - 1;
		if (RegQueryValueExA(hKey, "ProcessorNameString", NULL, &type, (LPBYTE)cpu, &size) != ERROR_SUCCESS || type != REG_SZ)
			strcpy(cpu, "?");
		cpu[sizeof(cpu) - 1] = '\0';
		RegCloseKey(hKey);
	}
	// trim leading spaces some CPUs report
	const char* c = cpu;
	while (*c == ' ')
		++c;
	MEMORYSTATUSEX ms;
	ms.dwLength = sizeof(ms);
	unsigned ramMB = 0;
	if (GlobalMemoryStatusEx(&ms))
		ramMB = (unsigned)(ms.ullTotalPhys / (1024 * 1024));
	SYSTEM_INFO si;
	GetSystemInfo(&si);
	_snprintf(s.systemInfo, sizeof(s.systemInfo), "gpu=%s | cpu=%s threads=%u ram=%uMB",
		adapter ? adapter : "?", c, (unsigned)si.dwNumberOfProcessors, ramMB);
	s.systemInfo[sizeof(s.systemInfo) - 1] = '\0';
}

// Called once per second with the current scene. Phase/map change discards the window.
inline void PerfBench_SetContext(const SPerfBenchContext& ctx)
{
	SPerfBenchState& s = PerfBench_State();
	const char* phase = ctx.phase ? ctx.phase : "";
	const char* map = ctx.map ? ctx.map : "";

	const bool inGame = (strcmp(phase, "Game") == 0);
	if (inGame != s.inGame || strcmp(map, s.map) != 0 || strcmp(phase, s.phase) != 0 ||
		ctx.targetFps != s.targetFps || ctx.vsync != s.vsync ||
		ctx.width != s.width || ctx.height != s.height || ctx.msaa != s.msaa)
	{
		if (s.frames)
			++s.discarded;
		s.inGame = inGame;
		strncpy(s.phase, phase, sizeof(s.phase) - 1);
		s.phase[sizeof(s.phase) - 1] = '\0';
		strncpy(s.map, map, sizeof(s.map) - 1);
		s.map[sizeof(s.map) - 1] = '\0';
		s.targetFps = ctx.targetFps;
		s.vsync = ctx.vsync;
		s.width = ctx.width;
		s.height = ctx.height;
		s.msaa = ctx.msaa;
		PerfBench_ResetWindow(s);
		return;
	}

	s.lastCtx = ctx;
	s.lastCtx.phase = NULL;
	s.lastCtx.map = NULL;

	if (!s.inGame)
		return;

	if (ctx.pcs < s.pcMin)
		s.pcMin = ctx.pcs;
	if (ctx.pcs > s.pcMax)
		s.pcMax = ctx.pcs;
	s.aliveSum += ctx.alive;
	s.efxSum += ctx.effects;
	s.itemsSum += ctx.groundItems;
	s.deadSum += ctx.deadActors;
	s.gpuMsSum += ctx.gpuMsSum;
	s.gpuSamples += ctx.gpuSamples;
	s.drawsSum += ctx.drawCalls;
	s.trisSum += ctx.triangles;
	++s.ctxSamples;
}

inline void PerfBench_WriteHitch(SPerfBenchState& s, double ms, const double* bucketMs)
{
	if (s.hitchLines >= 400)
		return;
	const DWORD nowMs = GetTickCount();
	if (ms < 250.0)
	{
		if (nowMs - s.lastSmallHitchMs < 2000)
			return;
		s.lastSmallHitchMs = nowMs;
	}
	if (!PerfBench_EnsureFile(s))
		return;
	++s.hitchLines;

	double acct = 0.0;
	for (int i = 0; i < GFXPERF_BUCKET_COUNT; ++i)
		if (i != GFXPERF_FRAME_TOTAL)
			acct += bucketMs[i];
	const double other = ms > acct ? ms - acct : 0.0;

	time_t now = time(NULL);
	struct tm tmv = *localtime(&now);
	fprintf(s.fp,
		"HITCH %02d:%02d:%02d frame=%.0fms | net=%.1f pyU=%.1f pyR=%.1f tail=%.1f wnd=%.1f updC=%.1f updE=%.1f updO=%.1f def=%.1f chr=%.1f "
		"efx=%.1f bg=%.1f shd=%.1f scn=%.1f item=%.1f res=%.1f cull=%.1f ui=%.1f pre=%.1f other=%.1f | alive=%u dead=%u efx=%u pc=%u\n",
		tmv.tm_hour, tmv.tm_min, tmv.tm_sec, ms,
		bucketMs[GFXPERF_NET], bucketMs[GFXPERF_PY_UPDATE], bucketMs[GFXPERF_PY_RENDER],
		bucketMs[GFXPERF_TEXTTAIL], bucketMs[GFXPERF_PY_WND],
		bucketMs[GFXPERF_UPD_CHARS], bucketMs[GFXPERF_UPD_EFFECTS], bucketMs[GFXPERF_UPD_OTHER],
		bucketMs[GFXPERF_DEFORM], bucketMs[GFXPERF_CHARS_RENDER], bucketMs[GFXPERF_EFFECTS_RENDER],
		bucketMs[GFXPERF_BG], bucketMs[GFXPERF_SHADOW], bucketMs[GFXPERF_SCENE], bucketMs[GFXPERF_ITEMS],
		bucketMs[GFXPERF_RESOURCE], bucketMs[GFXPERF_CULL],
		bucketMs[GFXPERF_UI], bucketMs[GFXPERF_PRESENT], other,
		s.lastCtx.alive, s.lastCtx.deadActors, s.lastCtx.effects, s.lastCtx.pcs);
	fflush(s.fp);
}

// Called once at the very end of every frame (after GraphicsPerfLog_FlushIfDue).
inline void PerfBench_OnFrameEnd()
{
	SPerfBenchState& s = PerfBench_State();

	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	if (s.freq == 0)
	{
		LARGE_INTEGER f;
		QueryPerformanceFrequency(&f);
		s.freq = f.QuadPart;
		s.lastQpc = now.QuadPart;
		PerfBench_ResetWindow(s);
		return;
	}

	const double ms = (double)(now.QuadPart - s.lastQpc) * 1000.0 / (double)s.freq;
	s.lastQpc = now.QuadPart;

	// This frame's exclusive bucket times (cleared every frame, independent of the 1 Hz flush).
	{
		LONGLONG* ft = GraphicsPerfLog_FrameTicks();
		if (s.inGame && ms >= 100.0)
		{
			double bucketMs[GFXPERF_BUCKET_COUNT];
			for (int i = 0; i < GFXPERF_BUCKET_COUNT; ++i)
				bucketMs[i] = (double)ft[i] * 1000.0 / (double)s.freq;
			PerfBench_WriteHitch(s, ms, bucketMs);
		}
		memset(ft, 0, sizeof(LONGLONG) * GFXPERF_BUCKET_COUNT);
	}

	if (!s.inGame)
	{
		s.winStartQpc = now.QuadPart;
		return;
	}

	if (ms >= (double)PERF_BENCH_STALL_MS)
	{
		if (s.frames)
			++s.discarded;
		PerfBench_ResetWindow(s);
		return;
	}

	++s.frames;
	s.sumMs += ms;
	if (ms > s.maxMs)
		s.maxMs = ms;
	if (ms >= 33.0)
		++s.hitch33;
	int bin = (int)(ms * 10.0);
	if (bin < 0)
		bin = 0;
	if (bin > PERF_BENCH_HIST_BINS)
		bin = PERF_BENCH_HIST_BINS;
	++s.hist[bin];

	const DWORD seq = GraphicsPerfLog_FlushSeq();
	if (seq != s.seenFlushSeq)
	{
		s.seenFlushSeq = seq;
		const SGraphicsPerfDisplay& d = GraphicsPerfLog_LastDisplay();
		const DWORD n = GraphicsPerfLog_LastFlushFrames();
		if (d.valid && n)
		{
			for (int i = 0; i < GFXPERF_BUCKET_COUNT; ++i)
				s.bucketSum[i] += (double)d.ms[i] * (double)n;
			s.bucketFrames += n;
		}
	}

	const double winMs = (double)(now.QuadPart - s.winStartQpc) * 1000.0 / (double)s.freq;
	if (winMs >= (double)PERF_BENCH_WINDOW_MS)
	{
		PerfBench_WriteWindow(s);
		PerfBench_ResetWindow(s);
	}
}

inline void PerfBench_Shutdown()
{
	SPerfBenchState& s = PerfBench_State();
	if (s.sceneCount && PerfBench_EnsureFile(s))
	{
		fprintf(s.fp, "---- RUN SUMMARY (build=%s, windows discarded=%u) ----\n", PERF_BENCH_BUILD_TAG, s.discarded);
		for (unsigned i = 0; i < s.sceneCount; ++i)
		{
			const SPerfBenchScene& sc = s.scenes[i];
			if (!sc.windows)
				continue;
			const double w = (double)sc.windows;
			const double avg = sc.sumAvgMs / w;
			const double p99 = sc.sumP99Ms / w;
			fprintf(s.fp,
				"SCENE map=%s pc~%u windows=%u | fps=%.1f avg=%.2f best=%.2f p99=%.2f low1=%.1f gpu=%.2f | "
				"cpu updC=%.2f updE=%.2f updO=%.2f def=%.2f shd=%.2f bg=%.2f chr=%.2f efx=%.2f ui=%.2f pre=%.2f "
				"net=%.2f pyU=%.2f pyR=%.2f tail=%.2f wnd=%.2f pycb=%.2f item=%.2f scn=%.2f\n",
				sc.map, sc.pcBucket, sc.windows,
				avg > 0.0001 ? 1000.0 / avg : 0.0, avg, sc.bestAvgMs, p99, p99 > 0.0001 ? 1000.0 / p99 : 0.0,
				sc.gpuWindows ? sc.sumGpuMs / (double)sc.gpuWindows : 0.0,
				sc.sumCpu[GFXPERF_UPD_CHARS] / w, sc.sumCpu[GFXPERF_UPD_EFFECTS] / w, sc.sumCpu[GFXPERF_UPD_OTHER] / w,
				sc.sumCpu[GFXPERF_DEFORM] / w, sc.sumCpu[GFXPERF_SHADOW] / w, sc.sumCpu[GFXPERF_BG] / w,
				sc.sumCpu[GFXPERF_CHARS_RENDER] / w, sc.sumCpu[GFXPERF_EFFECTS_RENDER] / w,
				sc.sumCpu[GFXPERF_UI] / w, sc.sumCpu[GFXPERF_PRESENT] / w,
				sc.sumCpu[GFXPERF_NET] / w, sc.sumCpu[GFXPERF_PY_UPDATE] / w, sc.sumCpu[GFXPERF_PY_RENDER] / w,
				sc.sumCpu[GFXPERF_TEXTTAIL] / w, sc.sumCpu[GFXPERF_PY_WND] / w, sc.sumCpu[GFXPERF_PY_CB] / w,
				sc.sumCpu[GFXPERF_ITEMS] / w, sc.sumCpu[GFXPERF_SCENE] / w);
		}
		fflush(s.fp);
	}
	if (s.fp)
	{
		fclose(s.fp);
		s.fp = NULL;
	}
	s.sceneCount = 0;
}
