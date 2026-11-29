#include "StdAfx.h"

#ifdef ENABLE_HANG_WATCHDOG

#include "HangWatchdog.h"
#include "ClientPath.h"
#include "Timer.h"
#include "Debug.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>

namespace
{
	enum
	{
		kMaxDepth = 64,
		kNameLen = 96,
		kStallNormalMs = 3000,
		kStallWarpMs = 1500,
		kWatchIntervalMs = 200,
		kResnapshotMs = 5000,
		kSlowOnUpdateMs = 100,
	};

	struct SFrame
	{
		char section[kNameLen];
		DWORD enterMs;
	};

	volatile LONG g_bStarted = 0;
	volatile LONG g_bStop = 0;
	volatile LONG g_nMapTransition = 0;
	volatile DWORD g_dwLastHeartbeatMs = 0;
	volatile DWORD g_dwLastDumpMs = 0;
	volatile LONG g_nDepth = 0;
	volatile LONG g_nUiUpdateDepth = 0;

	HANDLE g_hThread = NULL;
	DWORD g_dwMainThreadId = 0;
	CRITICAL_SECTION g_cs;
	bool g_bCsInit = false;

	SFrame g_stack[kMaxDepth];
	char g_szPhase[64] = "unknown";
	char g_szLastWhere[64] = "-";
	char g_szLastWindowKind[32] = "-";
	char g_szLastWindowName[kNameLen] = "-";
	char g_szLastOnUpdateName[kNameLen] = "-";
	DWORD g_dwLastWindowMs = 0;
	DWORD g_dwLastOnUpdateMs = 0;

	FILE* g_fp = nullptr;

	void EnsureCs()
	{
		if (!g_bCsInit)
		{
			InitializeCriticalSection(&g_cs);
			g_bCsInit = true;
		}
	}

	void EnsureLog()
	{
		if (g_fp)
			return;
		ClientPath_EnsureDir(CLIENT_LOGS_DIR);
		g_fp = fopen(CLIENT_LOG_PATH("hang_watchdog.log"), "a");
	}

	void WriteRaw(const char* line)
	{
		if (!line || !line[0])
			return;

		EnsureLog();
		const time_t ct = time(nullptr);
		struct tm ctm;
		localtime_s(&ctm, &ct);

		char out[1600];
		_snprintf_s(out, _TRUNCATE, "%02d%02d %02d:%02d:%02d.%03u tid=%u :: %s\n",
			ctm.tm_mon + 1, ctm.tm_mday, ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
			ELTimer_GetMSec() % 1000,
			GetCurrentThreadId(),
			line);

		if (g_fp)
		{
			fputs(out, g_fp);
			fflush(g_fp);
		}
	}

	void WriteStall(const char* line)
	{
		WriteRaw(line);
		if (line && line[0])
			TraceError("%s", line);
	}

	void SnapshotLocked(const char* reason, DWORD stallMs)
	{
		char stackBuf[1200];
		stackBuf[0] = 0;
		const LONG depth = g_nDepth;
		int written = 0;
		for (LONG i = 0; i < depth && i < kMaxDepth; ++i)
		{
			const int n = _snprintf_s(stackBuf + written, sizeof(stackBuf) - written, _TRUNCATE,
				"%s%s(+%ums)",
				(written > 0) ? " > " : "",
				g_stack[i].section,
				ELTimer_GetMSec() - g_stack[i].enterMs);
			if (n < 0)
				break;
			written += n;
		}
		if (written == 0)
			strcpy_s(stackBuf, "(empty)");

		char line[1500];
		_snprintf_s(line, _TRUNCATE,
			"[HANG][%s] stall_ms=%u mapTrans=%d uiDepth=%d phase=%s where=%s lastWnd=%s:%s(+%ums) lastOnUpdate=%s(+%ums) stack=[%s]",
			reason ? reason : "?",
			stallMs,
			(int)g_nMapTransition,
			(int)g_nUiUpdateDepth,
			g_szPhase,
			g_szLastWhere,
			g_szLastWindowKind,
			g_szLastWindowName,
			g_dwLastWindowMs ? (ELTimer_GetMSec() - g_dwLastWindowMs) : 0,
			g_szLastOnUpdateName,
			g_dwLastOnUpdateMs ? (ELTimer_GetMSec() - g_dwLastOnUpdateMs) : 0,
			stackBuf);
		WriteStall(line);
	}

	DWORD WINAPI WatchThread(LPVOID)
	{
		WriteRaw("[HANG] watchdog thread started (normal=3000ms warp=1500ms)");
		while (InterlockedCompareExchange(&g_bStop, 0, 0) == 0)
		{
			Sleep(kWatchIntervalMs);
			if (!g_bStarted)
				continue;

			const DWORD now = ELTimer_GetMSec();
			const DWORD last = g_dwLastHeartbeatMs;
			if (last == 0)
				continue;

			const DWORD stall = now - last;
			const DWORD limit = (g_nMapTransition > 0) ? kStallWarpMs : kStallNormalMs;
			if (stall < limit)
				continue;

			// Dump first stall, then every kResnapshotMs while still stalled.
			const DWORD lastDump = g_dwLastDumpMs;
			if (lastDump != 0 && (now - lastDump) < kResnapshotMs)
				continue;

			EnsureCs();
			EnterCriticalSection(&g_cs);
			g_dwLastDumpMs = now;
			SnapshotLocked((g_nMapTransition > 0) ? "STALL_WARP" : "STALL", stall);
			LeaveCriticalSection(&g_cs);
		}
		WriteRaw("[HANG] watchdog thread exit");
		return 0;
	}
}

void CHangWatchdog::Start()
{
	EnsureCs();
	if (InterlockedCompareExchange(&g_bStarted, 1, 0) != 0)
		return;

	g_bStop = 0;
	g_dwMainThreadId = GetCurrentThreadId();
	g_dwLastHeartbeatMs = ELTimer_GetMSec();
	g_dwLastDumpMs = 0;
	g_nDepth = 0;
	g_nUiUpdateDepth = 0;
	g_nMapTransition = 0;
	strcpy_s(g_szPhase, "boot");
	strcpy_s(g_szLastWhere, "Start");

	EnsureLog();
	WriteRaw("[HANG] === HangWatchdog START === (attach ProcDump -h for mini-dump on hang)");

	g_hThread = CreateThread(nullptr, 0, WatchThread, nullptr, 0, nullptr);
}

void CHangWatchdog::Stop()
{
	if (InterlockedCompareExchange(&g_bStarted, 0, 1) != 1)
		return;

	InterlockedExchange(&g_bStop, 1);
	if (g_hThread)
	{
		WaitForSingleObject(g_hThread, 2000);
		CloseHandle(g_hThread);
		g_hThread = NULL;
	}

	WriteRaw("[HANG] === HangWatchdog STOP ===");
	if (g_fp)
	{
		fclose(g_fp);
		g_fp = nullptr;
	}
}

bool CHangWatchdog::IsStarted()
{
	return InterlockedCompareExchange(&g_bStarted, 0, 0) != 0;
}

void CHangWatchdog::Heartbeat(const char* where)
{
	if (!IsStarted())
		return;

	g_dwLastHeartbeatMs = ELTimer_GetMSec();
	if (where && where[0])
	{
		EnsureCs();
		EnterCriticalSection(&g_cs);
		strncpy_s(g_szLastWhere, where, _TRUNCATE);
		LeaveCriticalSection(&g_cs);
	}
}

void CHangWatchdog::SetMapTransition(bool bOn)
{
	LONG now = 0;
	if (bOn)
		now = InterlockedIncrement(&g_nMapTransition);
	else
	{
		now = InterlockedDecrement(&g_nMapTransition);
		if (now < 0)
		{
			InterlockedExchange(&g_nMapTransition, 0);
			now = 0;
		}
	}
	Note("MAPTRANS", "on=%d depth=%d", bOn ? 1 : 0, (int)now);
}

void CHangWatchdog::SetPhase(const char* phase)
{
	EnsureCs();
	EnterCriticalSection(&g_cs);
	strncpy_s(g_szPhase, phase ? phase : "?", _TRUNCATE);
	LeaveCriticalSection(&g_cs);
	Note("PHASE", "%s", phase ? phase : "?");
}

void CHangWatchdog::Enter(const char* section)
{
	if (!IsStarted() || !section)
		return;

	EnsureCs();
	EnterCriticalSection(&g_cs);
	const LONG d = g_nDepth;
	if (d >= 0 && d < kMaxDepth)
	{
		strncpy_s(g_stack[d].section, section, _TRUNCATE);
		g_stack[d].enterMs = ELTimer_GetMSec();
	}
	InterlockedIncrement(&g_nDepth);
	if (strncmp(section, "UI.Update", 9) == 0)
		InterlockedIncrement(&g_nUiUpdateDepth);
	LeaveCriticalSection(&g_cs);

	if (g_nDepth > 48)
		Note("DEPTH", "warning depth=%d section=%s", (int)g_nDepth, section);
}

void CHangWatchdog::Leave(const char* section)
{
	if (!IsStarted())
		return;

	EnsureCs();
	EnterCriticalSection(&g_cs);
	const LONG cur = g_nDepth - 1;
	DWORD dt = 0;
	bool logSlow = false;
	if (cur >= 0 && cur < kMaxDepth)
	{
		dt = ELTimer_GetMSec() - g_stack[cur].enterMs;
		if (dt >= kSlowOnUpdateMs && section &&
			(strstr(section, "OnUpdate") || strstr(section, "MapTrans") || strstr(section, "Warp") || strstr(section, "CheckDevice") || strstr(section, "UI.Update")))
			logSlow = true;
	}
	if (g_nDepth > 0)
		InterlockedDecrement(&g_nDepth);
	if (section && strncmp(section, "UI.Update", 9) == 0 && g_nUiUpdateDepth > 0)
		InterlockedDecrement(&g_nUiUpdateDepth);
	LeaveCriticalSection(&g_cs);

	if (logSlow)
	{
		char buf[256];
		_snprintf_s(buf, _TRUNCATE, "[HANG][SLOW] section=%s dt=%ums", section, dt);
		WriteRaw(buf);
	}
}
void CHangWatchdog::NoteWindow(const char* kind, const char* name, int depth)
{
	if (!IsStarted())
		return;

	EnsureCs();
	EnterCriticalSection(&g_cs);
	strncpy_s(g_szLastWindowKind, kind ? kind : "?", _TRUNCATE);
	strncpy_s(g_szLastWindowName, (name && name[0]) ? name : "(noname)", _TRUNCATE);
	g_dwLastWindowMs = ELTimer_GetMSec();
	if (kind && strcmp(kind, "OnUpdate") == 0)
	{
		strncpy_s(g_szLastOnUpdateName, (name && name[0]) ? name : "(noname)", _TRUNCATE);
		g_dwLastOnUpdateMs = g_dwLastWindowMs;
	}
	LeaveCriticalSection(&g_cs);

	if (depth >= 40)
		Note("UI", "deep %s name=%s depth=%d", kind ? kind : "?", name ? name : "?", depth);
}

void CHangWatchdog::Note(const char* tag, const char* fmt, ...)
{
	if (!IsStarted())
		return;

	char msg[1024];
	va_list args;
	va_start(args, fmt);
	vsnprintf_s(msg, _TRUNCATE, fmt, args);
	va_end(args);

	char line[1200];
	_snprintf_s(line, _TRUNCATE, "[HANG][%s] %s", tag ? tag : "?", msg);
	WriteRaw(line);
}

void CHangWatchdog::DumpNow(const char* reason)
{
	if (!IsStarted())
		return;

	EnsureCs();
	EnterCriticalSection(&g_cs);
	const DWORD stall = ELTimer_GetMSec() - g_dwLastHeartbeatMs;
	g_dwLastDumpMs = ELTimer_GetMSec();
	SnapshotLocked(reason ? reason : "DUMP", stall);
	LeaveCriticalSection(&g_cs);
}

#endif // ENABLE_HANG_WATCHDOG
