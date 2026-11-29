#pragma once

/*
 * Always-on RAM + GPU memory usage log (1 Hz).
 * Output: logs/usage_ram_gpu.txt
 *
 * RAM: process WorkingSet + Private bytes (psapi).
 * GPU: DXGI QueryVideoMemoryInfo LOCAL (dedicated VRAM) + NONLOCAL (shared).
 * Note: Task Manager "GPU %" is engine util — use F9 GfxPerf / dx11-pass-profile for that.
 *       gpuLocal% = VRAM fill only (often 3–5% on 16GB cards even when GPU% is ~100%).
 */

#include <windows.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <psapi.h>

#include "ClientPath.h"
#include "Timer.h"

#pragma comment(lib, "psapi.lib")

#include <d3d11.h>
#include <dxgi1_4.h>
#pragma comment(lib, "dxgi.lib")

#ifndef USAGE_RAM_GPU_LOG_FILE
#define USAGE_RAM_GPU_LOG_FILE CLIENT_LOG_PATH("usage_ram_gpu.txt")
#endif

// File output off. RAM/GPU sampling for the UI still goes through UsageRamGpuLog_Sample.
#ifndef ENABLE_USAGE_RAM_GPU_LOG
#define ENABLE_USAGE_RAM_GPU_LOG 0
#endif

inline FILE*& UsageRamGpuLog_File()
{
	static FILE* s_fp = NULL;
	return s_fp;
}

inline DWORD& UsageRamGpuLog_LastFlushMs()
{
	static DWORD s_ms = 0;
	return s_ms;
}

inline float& UsageRamGpuLog_LastFps()
{
	static float s_fps = 0.0f;
	return s_fps;
}

inline unsigned int& UsageRamGpuLog_LastFpsCap()
{
	static unsigned int s_cap = 0;
	return s_cap;
}

inline int& UsageRamGpuLog_LastVSync()
{
	static int s_vs = -1;
	return s_vs;
}

inline char* UsageRamGpuLog_LastPhase()
{
	static char s_phase[32] = "n/a";
	return s_phase;
}

inline char* UsageRamGpuLog_LastUi()
{
	static char s_ui[48] = "-";
	return s_ui;
}

inline void UsageRamGpuLog_SetFps(float fps)
{
	UsageRamGpuLog_LastFps() = fps;
}

inline void UsageRamGpuLog_SetUiOpen(const char* uiName)
{
	if (uiName && uiName[0])
	{
		strncpy(UsageRamGpuLog_LastUi(), uiName, 47);
		UsageRamGpuLog_LastUi()[47] = '\0';
	}
	else
	{
		strncpy(UsageRamGpuLog_LastUi(), "-", 47);
		UsageRamGpuLog_LastUi()[47] = '\0';
	}
}

inline void UsageRamGpuLog_SetContext(unsigned int fpsCap, int vsync, const char* phase)
{
	UsageRamGpuLog_LastFpsCap() = fpsCap;
	UsageRamGpuLog_LastVSync() = vsync ? 1 : 0;
	if (phase && phase[0])
	{
		strncpy(UsageRamGpuLog_LastPhase(), phase, 31);
		UsageRamGpuLog_LastPhase()[31] = '\0';
	}
}

inline void UsageRamGpuLog_Ensure()
{
	FILE*& fp = UsageRamGpuLog_File();
	if (fp)
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);

	const char* root = ClientPath_GetClientRoot();
	char absPath[MAX_PATH];
	if (root && root[0])
	{
		_snprintf(absPath, sizeof(absPath), "%s\\%s", root, USAGE_RAM_GPU_LOG_FILE);
		absPath[sizeof(absPath) - 1] = '\0';
		fp = fopen(absPath, "w");
	}
	if (!fp)
		fp = fopen(USAGE_RAM_GPU_LOG_FILE, "w");

	UsageRamGpuLog_LastFlushMs() = ELTimer_GetMSec();
	if (!fp)
		return;

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);
	fprintf(fp,
		"=== USAGE RAM + GPU LOG (1Hz) ===\n"
		"time=%04d-%02d-%02d %02d:%02d:%02d\n"
		"file=%s\n"
		"columns: HH:MM:SS | fps | fpsCap | vsync | phase | ui | ramWS_MB | ramPriv_MB | "
		"gpuLocalUsed/Budget_MB | gpuSharedUsed/Budget_MB | gpuLocal%%\n"
		"note: ramWS/ramPriv = PC system RAM (process WorkingSet / Private). gpuLocal = VRAM only.\n"
		"note: ui = currently open profiled UI (wiki / game options / ...), or '-' when none.\n"
		"note: Task Manager GPU%% ~100%% with high fpsCap + VSync off = engine busy (not VRAM full).\n"
		"====\n",
		ctm.tm_year + 1900, ctm.tm_mon + 1, ctm.tm_mday,
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		USAGE_RAM_GPU_LOG_FILE);
	fflush(fp);
}

struct SUsageGpuMem
{
	unsigned long long localUsed;
	unsigned long long localBudget;
	unsigned long long sharedUsed;
	unsigned long long sharedBudget;
	bool valid;
};

inline SUsageGpuMem UsageRamGpuLog_SampleGpu(void* pDeviceVoid)
{
	SUsageGpuMem g = {};
	ID3D11Device* pDevice = (ID3D11Device*)pDeviceVoid;
	if (!pDevice)
		return g;

	IDXGIDevice* pDXGIDevice = nullptr;
	if (FAILED(pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&pDXGIDevice)) || !pDXGIDevice)
		return g;

	IDXGIAdapter* pAdapter = nullptr;
	if (FAILED(pDXGIDevice->GetAdapter(&pAdapter)) || !pAdapter)
	{
		pDXGIDevice->Release();
		return g;
	}

	IDXGIAdapter3* pAdapter3 = nullptr;
	if (SUCCEEDED(pAdapter->QueryInterface(__uuidof(IDXGIAdapter3), (void**)&pAdapter3)) && pAdapter3)
	{
		DXGI_QUERY_VIDEO_MEMORY_INFO localInfo = {};
		DXGI_QUERY_VIDEO_MEMORY_INFO sharedInfo = {};
		if (SUCCEEDED(pAdapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &localInfo)))
		{
			g.localUsed = localInfo.CurrentUsage;
			g.localBudget = localInfo.Budget;
			g.valid = true;
		}
		if (SUCCEEDED(pAdapter3->QueryVideoMemoryInfo(0, ((DXGI_MEMORY_SEGMENT_GROUP)1), &sharedInfo)))
		{
			g.sharedUsed = sharedInfo.CurrentUsage;
			g.sharedBudget = sharedInfo.Budget;
			g.valid = true;
		}
		pAdapter3->Release();
	}
	pAdapter->Release();
	pDXGIDevice->Release();
	return g;
}

struct SUsageMemSnap
{
	double ramWsMB;
	double ramPrivMB;
	double gpuLocalMB;
	double gpuSharedMB;
	bool gpuValid;
};

inline SUsageMemSnap UsageRamGpuLog_Sample(void* pDeviceVoid)
{
	SUsageMemSnap s = {};
	PROCESS_MEMORY_COUNTERS_EX pmc;
	ZeroMemory(&pmc, sizeof(pmc));
	pmc.cb = sizeof(pmc);
	if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
	{
		s.ramWsMB = (double)pmc.WorkingSetSize / (1024.0 * 1024.0);
		s.ramPrivMB = (double)(pmc.PrivateUsage ? pmc.PrivateUsage : pmc.PagefileUsage) / (1024.0 * 1024.0);
	}
	SUsageGpuMem gpu = UsageRamGpuLog_SampleGpu(pDeviceVoid);
	s.gpuLocalMB = (double)gpu.localUsed / (1024.0 * 1024.0);
	s.gpuSharedMB = (double)gpu.sharedUsed / (1024.0 * 1024.0);
	s.gpuValid = gpu.valid;
	return s;
}

// Pass D3D11 device pointer (or nullptr). Always logs RAM; GPU when device available.
inline void UsageRamGpuLog_FlushIfDue(void* pDeviceVoid)
{
#if ENABLE_USAGE_RAM_GPU_LOG
	UsageRamGpuLog_Ensure();
	FILE* fp = UsageRamGpuLog_File();
	if (!fp)
		return;

	const DWORD now = ELTimer_GetMSec();
	if (now - UsageRamGpuLog_LastFlushMs() < 1000)
		return;
	UsageRamGpuLog_LastFlushMs() = now;

	SUsageMemSnap snap = UsageRamGpuLog_Sample(pDeviceVoid);
	SUsageGpuMem gpu = UsageRamGpuLog_SampleGpu(pDeviceVoid);
	const double localBudgetMB = (double)gpu.localBudget / (1024.0 * 1024.0);
	const double sharedBudgetMB = (double)gpu.sharedBudget / (1024.0 * 1024.0);
	const double localPct = (localBudgetMB > 1.0) ? (100.0 * snap.gpuLocalMB / localBudgetMB) : 0.0;

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);

	const unsigned int fpsCap = UsageRamGpuLog_LastFpsCap();
	const char* capLabel = (fpsCap == 0) ? "uncapped" : NULL;
	char capBuf[16];
	if (!capLabel)
	{
		_snprintf(capBuf, sizeof(capBuf), "%u", fpsCap);
		capBuf[sizeof(capBuf) - 1] = '\0';
		capLabel = capBuf;
	}

	fprintf(fp,
		"%02d:%02d:%02d | fps=%.1f | fpsCap=%s | vsync=%d | phase=%s | ui=%s | "
		"ramWS=%.0fMB ramPriv=%.0fMB | "
		"gpuLocal=%.0f/%.0fMB (%.0f%%) | gpuShared=%.0f/%.0fMB%s\n",
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		UsageRamGpuLog_LastFps(),
		capLabel,
		UsageRamGpuLog_LastVSync() < 0 ? 0 : UsageRamGpuLog_LastVSync(),
		UsageRamGpuLog_LastPhase(),
		UsageRamGpuLog_LastUi(),
		snap.ramWsMB, snap.ramPrivMB,
		snap.gpuLocalMB, localBudgetMB, localPct,
		snap.gpuSharedMB, sharedBudgetMB,
		snap.gpuValid ? "" : " | gpu=n/a");
	fflush(fp);
#else
	(void)pDeviceVoid;
#endif
}

inline void UsageRamGpuLog_Shutdown()
{
	FILE*& fp = UsageRamGpuLog_File();
	if (fp)
	{
		fprintf(fp, "==== END ====\n");
		fclose(fp);
		fp = NULL;
	}
}
