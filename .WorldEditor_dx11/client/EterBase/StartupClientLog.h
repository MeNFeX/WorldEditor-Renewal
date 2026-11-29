#pragma once

/*
 * Client performance / load log.
 * Output: client-test/logs/startup-client-log.txt
 * Covers: boot, pack load, shaders, races, map loading, first-view frames.
 */

#include <windows.h>
#include <tlhelp32.h>
#include <stdio.h>
#include <stdarg.h>
#include <time.h>
#include <string.h>
#include <psapi.h>

#include "ClientPath.h"
#include "ClientDebugFiles.h"

#pragma comment(lib, "psapi.lib")

#ifndef STARTUP_CLIENT_LOG_FILE
#define STARTUP_CLIENT_LOG_FILE CLIENT_LOG_PATH("startup-client-log.txt")
#endif

// File output off. First-view counters stay, so race preload timing is unchanged.
#ifndef ENABLE_STARTUP_CLIENT_FILE_LOG
#define ENABLE_STARTUP_CLIENT_FILE_LOG 1
#endif

inline FILE*& StartupClientLog_File()
{
	static FILE* s_fp = NULL;
	return s_fp;
}

inline DWORD& StartupClientLog_StartMs()
{
	static DWORD s_start = 0;
	return s_start;
}

inline DWORD& StartupClientLog_Step()
{
	static DWORD s_step = 0;
	return s_step;
}

inline DWORD& StartupClientLog_FirstViewLeft()
{
	static DWORD s_left = 0;
	return s_left;
}

inline DWORD& StartupClientLog_FirstViewStartMs()
{
	static DWORD s_ms = 0;
	return s_ms;
}

inline DWORD& StartupClientLog_FirstViewWorstMs()
{
	static DWORD s_worst = 0;
	return s_worst;
}

inline DWORD& StartupClientLog_FirstViewSumMs()
{
	static DWORD s_sum = 0;
	return s_sum;
}

inline DWORD& StartupClientLog_FirstViewCount()
{
	static DWORD s_count = 0;
	return s_count;
}

inline void StartupClientLog_WriteRaw(FILE* fp, const char* msg)
{
	if (!fp || !msg)
		return;

	const DWORD step = ++StartupClientLog_Step();
	const DWORD elapsed = GetTickCount() - StartupClientLog_StartMs();
	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);

	fprintf(fp, "%02d:%02d:%02d | #%04u +%6ums | %s\n",
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		step, elapsed, msg);
	fflush(fp);
}

inline void StartupClientLog_MemSnapshot(char* out, size_t outSize)
{
	if (!out || outSize < 8)
		return;
	out[0] = '\0';

	PROCESS_MEMORY_COUNTERS_EX pmc;
	ZeroMemory(&pmc, sizeof(pmc));
	pmc.cb = sizeof(pmc);
	SIZE_T ws = 0;
	SIZE_T priv = 0;
	if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
	{
		ws = pmc.WorkingSetSize;
		priv = pmc.PrivateUsage ? pmc.PrivateUsage : pmc.PagefileUsage;
	}

	MEMORYSTATUSEX mex;
	ZeroMemory(&mex, sizeof(mex));
	mex.dwLength = sizeof(mex);
	DWORDLONG availPhys = 0;
	DWORDLONG totalPhys = 0;
	if (GlobalMemoryStatusEx(&mex))
	{
		availPhys = mex.ullAvailPhys;
		totalPhys = mex.ullTotalPhys;
	}

	_snprintf(out, outSize,
		"memWS=%.1fMB priv=%.1fMB sysRAM=%.1f/%.1fGB",
		(double)ws / (1024.0 * 1024.0),
		(double)priv / (1024.0 * 1024.0),
		(double)availPhys / (1024.0 * 1024.0 * 1024.0),
		(double)totalPhys / (1024.0 * 1024.0 * 1024.0));
	out[outSize - 1] = '\0';
}

inline void StartupClientLog_CpuSnapshot(char* out, size_t outSize)
{
	if (!out || outSize < 8)
		return;

	SYSTEM_INFO si;
	GetSystemInfo(&si);
	const DWORD logical = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 1;

	DWORD_PTR processMask = 0;
	DWORD_PTR systemMask = 0;
	DWORD affinityBits = 0;
	if (GetProcessAffinityMask(GetCurrentProcess(), &processMask, &systemMask))
	{
		DWORD_PTR m = processMask;
		while (m)
		{
			affinityBits += (DWORD)(m & 1);
			m >>= 1;
		}
	}
	if (affinityBits == 0)
		affinityBits = logical;

	// v69: removed CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD) — it snapshots every
	// thread of the whole OS on each metrics line (~15-30ms x ~45 lines at startup,
	// ~500ms the first time). The log itself was slowing the client down.
	_snprintf(out, outSize,
		"cpuLogical=%u affinityCores=%u",
		logical, affinityBits);
	out[outSize - 1] = '\0';
}

inline void StartupClientLog_Ensure()
{
#if !ENABLE_STARTUP_CLIENT_FILE_LOG
	return;
#else
	FILE*& fp = StartupClientLog_File();
	if (fp)
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);

	const char* root = ClientPath_GetClientRoot();
	char absPath[MAX_PATH];
	if (root && root[0])
	{
		_snprintf(absPath, sizeof(absPath), "%s\\%s", root, STARTUP_CLIENT_LOG_FILE);
		absPath[sizeof(absPath) - 1] = '\0';
		fp = fopen(absPath, "w");
	}
	if (!fp)
		fp = fopen(STARTUP_CLIENT_LOG_FILE, "w");

	StartupClientLog_StartMs() = GetTickCount();
	StartupClientLog_Step() = 0;
	StartupClientLog_FirstViewLeft() = 0;

	if (!fp)
		return;

	// v69: time spent BEFORE WinMain (exe load, DLLs, static constructors, protector,
	// antivirus scan of a fresh build). Not visible in any other line of this log.
	{
		FILETIME ftCreate, ftExit, ftKernel, ftUser, ftNow;
		DWORD dwAgeMs = 0;
		if (GetProcessTimes(GetCurrentProcess(), &ftCreate, &ftExit, &ftKernel, &ftUser))
		{
			GetSystemTimeAsFileTime(&ftNow);
			ULARGE_INTEGER c, n;
			c.LowPart = ftCreate.dwLowDateTime; c.HighPart = ftCreate.dwHighDateTime;
			n.LowPart = ftNow.dwLowDateTime; n.HighPart = ftNow.dwHighDateTime;
			if (n.QuadPart > c.QuadPart)
				dwAgeMs = (DWORD)((n.QuadPart - c.QuadPart) / 10000ULL);
		}
		fprintf(fp, "PRE_WINMAIN processAgeMs=%u (process created -> log opened)\n", dwAgeMs);
	}

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);

	char cpuBuf[256];
	char memBuf[256];
	StartupClientLog_CpuSnapshot(cpuBuf, sizeof(cpuBuf));
	StartupClientLog_MemSnapshot(memBuf, sizeof(memBuf));

	fprintf(fp,
		"=== CLIENT PERF / LOAD LOG ===\n"
		"time=%04d-%02d-%02d %02d:%02d:%02d\n"
		"cwd/root=%s\n"
		"file=%s\n"
		"%s\n"
		"%s\n"
		"NOTE: Pack LoadArchive pe thread pool (pana la 8 core-uri).\n"
		"      Loading: StartGame early (cap objects/entities); rest of races after first view.\n"
		"      Race/Granny ramane pe main thread (nu e thread-safe — crash daca paralel).\n"
		"      Map/UI remain pe main thread.\n"
		"====\n",
		ctm.tm_year + 1900, ctm.tm_mon + 1, ctm.tm_mday,
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		(root && root[0]) ? root : "(unknown)",
		STARTUP_CLIENT_LOG_FILE,
		cpuBuf,
		memBuf);
	fflush(fp);
#endif
}

inline void StartupClientLog_Write(const char* fmt, ...)
{
	if (!fmt || !fmt[0])
		return;

	StartupClientLog_Ensure();
	FILE* fp = StartupClientLog_File();
	if (!fp)
		return;

	char msg[1280];
	va_list args;
	va_start(args, fmt);
	_vsnprintf(msg, sizeof(msg), fmt, args);
	va_end(args);
	msg[sizeof(msg) - 1] = '\0';

	StartupClientLog_WriteRaw(fp, msg);
}

inline void StartupClientLog_WriteWithMetrics(const char* fmt, ...)
{
	if (!fmt || !fmt[0])
		return;

	StartupClientLog_Ensure();
	FILE* fp = StartupClientLog_File();
	if (!fp)
		return;

	char userMsg[768];
	va_list args;
	va_start(args, fmt);
	_vsnprintf(userMsg, sizeof(userMsg), fmt, args);
	va_end(args);
	userMsg[sizeof(userMsg) - 1] = '\0';

	char cpuBuf[256];
	char memBuf[256];
	StartupClientLog_CpuSnapshot(cpuBuf, sizeof(cpuBuf));
	StartupClientLog_MemSnapshot(memBuf, sizeof(memBuf));

	char msg[1400];
	_snprintf(msg, sizeof(msg), "%s | %s | %s", userMsg, cpuBuf, memBuf);
	msg[sizeof(msg) - 1] = '\0';
	StartupClientLog_WriteRaw(fp, msg);
}

inline void StartupClientLog_BeginFirstView(const char* reason)
{
	StartupClientLog_FirstViewLeft() = 120; // ~2s @60fps
	StartupClientLog_FirstViewStartMs() = GetTickCount();
	StartupClientLog_FirstViewWorstMs() = 0;
	StartupClientLog_FirstViewSumMs() = 0;
	StartupClientLog_FirstViewCount() = 0;
	StartupClientLog_WriteWithMetrics("FIRST_VIEW BEGIN reason=%s (next ~120 frames)", reason ? reason : "?");
}

inline void StartupClientLog_OnFrame(DWORD frameMs)
{
	DWORD& left = StartupClientLog_FirstViewLeft();
	if (left == 0)
		return;

	++StartupClientLog_FirstViewCount();
	StartupClientLog_FirstViewSumMs() += frameMs;
	if (frameMs > StartupClientLog_FirstViewWorstMs())
		StartupClientLog_FirstViewWorstMs() = frameMs;

	if (frameMs >= 33) // <30 FPS
	{
		StartupClientLog_Write("FIRST_VIEW DROP frameMs=%u (~%.1ffps) idx=%u",
			frameMs,
			frameMs > 0 ? 1000.0f / (float)frameMs : 0.0f,
			StartupClientLog_FirstViewCount());
	}

	--left;
	if (left == 0)
	{
		const DWORD n = StartupClientLog_FirstViewCount();
		const DWORD sum = StartupClientLog_FirstViewSumMs();
		const DWORD avg = n ? (sum / n) : 0;
		const DWORD span = GetTickCount() - StartupClientLog_FirstViewStartMs();
		StartupClientLog_WriteWithMetrics(
			"FIRST_VIEW END frames=%u span=%ums avgFrame=%ums worst=%ums",
			n, span, avg, StartupClientLog_FirstViewWorstMs());
	}
}

class CStartupLogScope
{
public:
	explicit CStartupLogScope(const char* name)
		: m_name(name ? name : "?")
		, m_start(GetTickCount())
	{
		StartupClientLog_WriteWithMetrics("BEGIN %s", m_name);
	}

	~CStartupLogScope()
	{
		StartupClientLog_WriteWithMetrics("END   %s (+%ums)", m_name, GetTickCount() - m_start);
	}

private:
	const char* m_name;
	DWORD m_start;

	CStartupLogScope(const CStartupLogScope&);
	CStartupLogScope& operator=(const CStartupLogScope&);
};

#if AMERIA_DEBUG_FILES() || ENABLE_STARTUP_CLIENT_FILE_LOG
#define STARTUP_LOG(...) StartupClientLog_Write(__VA_ARGS__)
#define STARTUP_LOG_METRICS(...) StartupClientLog_WriteWithMetrics(__VA_ARGS__)
#define STARTUP_LOG_SCOPE(name) CStartupLogScope _startupLogScope(name)
#define STARTUP_LOG_FIRST_VIEW(reason) StartupClientLog_BeginFirstView(reason)
#define STARTUP_LOG_FRAME(ms) StartupClientLog_OnFrame(ms)
#else
#define STARTUP_LOG(...) ((void)0)
#define STARTUP_LOG_METRICS(...) ((void)0)
#define STARTUP_LOG_SCOPE(name) ((void)0)
#define STARTUP_LOG_FIRST_VIEW(reason) ((void)0)
#define STARTUP_LOG_FRAME(ms) ((void)0)
#endif
