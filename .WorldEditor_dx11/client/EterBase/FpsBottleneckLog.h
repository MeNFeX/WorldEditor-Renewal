#pragma once

/*
 * Always-on 1 Hz FPS bottleneck diagnostic.
 * Output: logs/fps_bottleneck.txt
 *
 * Use with Options → FPS = Nelimitat, VSync OFF, Debug Overlay OFF.
 * LoL/GTA are different engines — Metin2 is CPU + UI + Present/DWM bound.
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "ClientPath.h"
#include "Timer.h"

#ifndef FPS_BOTTLENECK_LOG_FILE
#define FPS_BOTTLENECK_LOG_FILE CLIENT_LOG_PATH("fps_bottleneck.txt")
#endif

enum EFpsBnBucket
{
	FPSBN_FRAME = 0,
	FPSBN_PRESENT,
	FPSBN_WAIT,
	FPSBN_UPDATE,
	FPSBN_RENDER,
	FPSBN_UI,
	FPSBN_COUNT
};

inline FILE*& FpsBn_File()
{
	static FILE* s_fp = NULL;
	return s_fp;
}

inline unsigned long long& FpsBn_QpcFreq()
{
	static unsigned long long s_freq = 0;
	return s_freq;
}

inline LONGLONG* FpsBn_Accum()
{
	static LONGLONG s_a[FPSBN_COUNT];
	return s_a;
}

inline DWORD& FpsBn_Frames()
{
	static DWORD s_n = 0;
	return s_n;
}

inline DWORD& FpsBn_LastFlushMs()
{
	static DWORD s_ms = 0;
	return s_ms;
}

inline DWORD& FpsBn_WorstMs()
{
	static DWORD s_w = 0;
	return s_w;
}

struct SFpsBnContext
{
	unsigned targetFps;
	unsigned updateFps;
	unsigned renderFps;
	int vsync;
	int tearingSupported;
	int tearingUsed;
	int windowed;
	unsigned alive;
	unsigned effects;
	unsigned draws;
	unsigned tris;
	float uiMs;
	float deformMs;
	float charsMs;
	float bgMs;
	char phase[32];
	char bottleneck[96];
};

inline SFpsBnContext& FpsBn_Ctx()
{
	static SFpsBnContext s;
	return s;
}

inline void FpsBn_Ensure()
{
	FILE*& fp = FpsBn_File();
	if (fp)
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	if (FpsBn_QpcFreq() == 0)
	{
		LARGE_INTEGER f;
		QueryPerformanceFrequency(&f);
		FpsBn_QpcFreq() = (unsigned long long)f.QuadPart;
	}

	const char* root = ClientPath_GetClientRoot();
	char absPath[MAX_PATH];
	if (root && root[0])
	{
		_snprintf(absPath, sizeof(absPath), "%s\\%s", root, FPS_BOTTLENECK_LOG_FILE);
		absPath[sizeof(absPath) - 1] = '\0';
		fp = fopen(absPath, "w");
	}
	if (!fp)
		fp = fopen(FPS_BOTTLENECK_LOG_FILE, "w");
	if (!fp)
		return;

	time_t now = time(NULL);
	struct tm ctm;
	localtime_s(&ctm, &now);
	fprintf(fp,
		"==== FPS BOTTLENECK LOG ====\n"
		"started %04d-%02d-%02d %02d:%02d:%02d\n"
		"file=%s\n"
		"measure: Nelimitat + VSync OFF + overlay OFF for peak\n"
		"note: NVIDIA/RTSS count DXGI Present — compare to renderFps (not updateFps)\n"
		"note: Present 1-2ms+ is normal DWM/GPU queue (not Granny)\n"
		"note: LoL/GTA != Metin2 architecture (CPU UI + many draws)\n"
		"====\n",
		ctm.tm_year + 1900, ctm.tm_mon + 1, ctm.tm_mday,
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		FPS_BOTTLENECK_LOG_FILE);
	fflush(fp);
	FpsBn_LastFlushMs() = ELTimer_GetMSec();
}

inline void FpsBn_AddTicks(EFpsBnBucket b, LONGLONG ticks)
{
	if (b < 0 || b >= FPSBN_COUNT || ticks <= 0)
		return;
	FpsBn_Accum()[b] += ticks;
}

inline void FpsBn_OnFrameEnd(DWORD frameMs)
{
	FpsBn_Ensure();
	++FpsBn_Frames();
	if (frameMs > FpsBn_WorstMs())
		FpsBn_WorstMs() = frameMs;
}

inline double FpsBn_Ms(LONGLONG ticks)
{
	const unsigned long long freq = FpsBn_QpcFreq();
	if (freq == 0 || ticks <= 0)
		return 0.0;
	return (double)ticks * 1000.0 / (double)freq;
}

inline void FpsBn_SetContext(unsigned targetFps, unsigned updateFps, unsigned renderFps,
	int vsync, int tearSupp, int tearUsed, int windowed,
	unsigned alive, unsigned effects, unsigned draws, unsigned tris,
	float uiMs, float deformMs, float charsMs, float bgMs, const char* phase)
{
	SFpsBnContext& c = FpsBn_Ctx();
	c.targetFps = targetFps;
	c.updateFps = updateFps;
	c.renderFps = renderFps;
	c.vsync = vsync;
	c.tearingSupported = tearSupp;
	c.tearingUsed = tearUsed;
	c.windowed = windowed;
	c.alive = alive;
	c.effects = effects;
	c.draws = draws;
	c.tris = tris;
	c.uiMs = uiMs;
	c.deformMs = deformMs;
	c.charsMs = charsMs;
	c.bgMs = bgMs;
	if (phase && phase[0])
	{
		strncpy(c.phase, phase, 31);
		c.phase[31] = '\0';
	}
}

inline void FpsBn_Diagnose(char* out, size_t outLen, double msFrame, double msPresent, double msWait,
	double msUpdate, double msRender, double msUi)
{
	if (!out || outLen == 0)
		return;
	out[0] = '\0';

	const SFpsBnContext& c = FpsBn_Ctx();
	if (c.vsync)
	{
		_snprintf(out, outLen, "VSYNC ON — capped to monitor Hz (turn OFF for peak)");
		return;
	}
	if (c.targetFps > 0 && msWait > 0.5)
	{
		_snprintf(out, outLen, "FPS CAP %u — WaitForNextFrame Sleep (set Nelimitat=0)", c.targetFps);
		return;
	}
	if (c.targetFps == 0 && !c.tearingUsed && c.tearingSupported && c.windowed)
	{
		_snprintf(out, outLen, "TEARING NOT USED — Present may still DWM-queue");
		return;
	}
	if (c.targetFps == 0 && !c.tearingSupported)
	{
		_snprintf(out, outLen, "NO ALLOW_TEARING — Present(0) still waits DWM (driver/OS)");
		return;
	}

	const double msCpu = msFrame - msPresent - msWait;
	const double sharePresent = (msFrame > 0.01) ? (msPresent * 100.0 / msFrame) : 0.0;
	const double shareCpu = (msFrame > 0.01) ? (msCpu * 100.0 / msFrame) : 0.0;

	// Prefer real wall split: Present vs everything else (CPU submit/update/UI).
	if (msWait > 0.5 && msWait >= msPresent && msWait >= msCpu)
	{
		_snprintf(out, outLen, "WAIT/SLEEP %.2fms — FPS cap active (set Nelimitat)", msWait);
		return;
	}
	if (c.uiMs >= 1.0f && c.uiMs >= msPresent)
	{
		_snprintf(out, outLen, "UI CPU %.1fms — HUD/Python; keep overlay OFF for peak", c.uiMs);
		return;
	}
	if (msCpu > msPresent * 1.25 && msCpu >= 0.8)
	{
		_snprintf(out, outLen,
			"CPU WORK %.2fms (%.0f%%) draws=%u tris=%u alive=%u fx=%u — submit/world/chars (not Present)",
			msCpu, shareCpu, c.draws, c.tris, c.alive, c.effects);
		return;
	}
	if (msPresent >= 0.8)
	{
		_snprintf(out, outLen,
			"PRESENT/DWM %.2fms (%.0f%%) — normal DX11 windowed floor",
			msPresent, sharePresent);
		return;
	}
	_snprintf(out, outLen, "BALANCED cpu=%.2fms present=%.2fms draws=%u", msCpu, msPresent, c.draws);
}

inline void FpsBn_FlushIfDue(float fps)
{
	FILE* fp = FpsBn_File();
	if (!fp)
	{
		FpsBn_Ensure();
		fp = FpsBn_File();
		if (!fp)
			return;
	}

	const DWORD now = ELTimer_GetMSec();
	if (now - FpsBn_LastFlushMs() < 1000)
		return;

	const DWORD n = FpsBn_Frames();
	if (n == 0)
	{
		FpsBn_LastFlushMs() = now;
		return;
	}

	LONGLONG* a = FpsBn_Accum();
	const double invN = 1.0 / (double)n;
	const double msFrame = FpsBn_Ms(a[FPSBN_FRAME]) * invN;
	const double msPresent = FpsBn_Ms(a[FPSBN_PRESENT]) * invN;
	const double msWait = FpsBn_Ms(a[FPSBN_WAIT]) * invN;
	const double msUpdate = FpsBn_Ms(a[FPSBN_UPDATE]) * invN;
	const double msRender = FpsBn_Ms(a[FPSBN_RENDER]) * invN;
	const double msUi = FpsBn_Ms(a[FPSBN_UI]) * invN;
	const double msCpu = msFrame - msPresent - msWait;
	const float fpsSafe = (fps > 0.f) ? fps : (msFrame > 0.01 ? (float)(1000.0 / msFrame) : 0.f);

	char diag[128];
	FpsBn_Diagnose(diag, sizeof(diag), msFrame, msPresent, msWait, msUpdate, msRender, msUi);
	strncpy(FpsBn_Ctx().bottleneck, diag, sizeof(FpsBn_Ctx().bottleneck) - 1);

	const SFpsBnContext& c = FpsBn_Ctx();
	fprintf(fp,
		"fps=%.0f updateFps=%u renderFps=%u (NVIDIA/RTSS~renderFps) worstFrame=%ums | target=%u%s vsync=%d tearSupp=%d tearUsed=%d windowed=%d phase=%s\n"
		"  frame=%.2fms present=%.2fms wait=%.2fms cpuWork=%.2fms (upd=%.2f rnd=%.2f ui=%.2f)\n"
		"  entities alive=%u fx=%u draws=%u tris=%u | overlayUi=%.1f deform=%.1f chars=%.1f bg=%.1f\n"
		"  BOTTLENECK: %s\n",
		fpsSafe, c.updateFps, c.renderFps, FpsBn_WorstMs(),
		c.targetFps, c.targetFps == 0 ? "(Unlimited)" : "",
		c.vsync, c.tearingSupported, c.tearingUsed, c.windowed,
		c.phase[0] ? c.phase : "?",
		msFrame, msPresent, msWait, msCpu > 0.0 ? msCpu : 0.0,
		msUpdate, msRender, msUi,
		c.alive, c.effects, c.draws, c.tris,
		c.uiMs, c.deformMs, c.charsMs, c.bgMs,
		diag);
	fflush(fp);

	memset(a, 0, sizeof(LONGLONG) * FPSBN_COUNT);
	FpsBn_Frames() = 0;
	FpsBn_WorstMs() = 0;
	FpsBn_LastFlushMs() = now;
}

inline void FpsBn_Shutdown()
{
	FILE*& fp = FpsBn_File();
	if (fp)
	{
		fclose(fp);
		fp = NULL;
	}
}

class CFpsBnScope
{
public:
	explicit CFpsBnScope(EFpsBnBucket bucket)
		: m_bucket(bucket)
		, m_start(0)
		, m_active(true)
	{
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		m_start = t.QuadPart;
	}

	~CFpsBnScope()
	{
		if (!m_active)
			return;
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		FpsBn_AddTicks(m_bucket, t.QuadPart - m_start);
	}

private:
	EFpsBnBucket m_bucket;
	LONGLONG m_start;
	bool m_active;
};

#define FPSBN_SCOPE(bucket) CFpsBnScope _fpsBnScope_##__LINE__(bucket)
