#pragma once

// Aggressive hang detector for UI freeze / Not Responding (CPU spin).
// Logs: logs/hang_watchdog.log (breadcrumbs). Stall dumps also go to TraceError/syserr.
// Enable: #define ENABLE_HANG_WATCHDOG in Locale_inc.h
//
// For a minidump when Windows marks the window Not Responding, run:
//   tools/procdump_hang_watch.bat   (Sysinternals ProcDump -h -ma)
// VS debugger does NOT break on hang — only on exceptions.

#ifdef ENABLE_HANG_WATCHDOG

#include <windows.h>

class CHangWatchdog
{
public:
	static void Start();
	static void Stop();

	// Call once per main-thread frame (Process).
	static void Heartbeat(const char* where = nullptr);

	// Sticky flags for dump context.
	static void SetMapTransition(bool bOn);
	static void SetPhase(const char* phase);

	// Named section enter/leave (nested). Prefer HANG_SCOPE macro.
	static void Enter(const char* section);
	static void Leave(const char* section);

	// Last UI window touched by Update/OnUpdate.
	static void NoteWindow(const char* kind, const char* name, int depth);

	// Always-flushed breadcrumb (safe during warp).
	static void Note(const char* tag, const char* fmt, ...);

	// Force immediate snapshot (optional).
	static void DumpNow(const char* reason);

	static bool IsStarted();
};

class CHangScope
{
public:
	explicit CHangScope(const char* section) : m_section(section) { CHangWatchdog::Enter(section); }
	~CHangScope() { CHangWatchdog::Leave(m_section); }
private:
	const char* m_section;
};

#define HANG_WATCHDOG_START() CHangWatchdog::Start()
#define HANG_WATCHDOG_STOP() CHangWatchdog::Stop()
#define HANG_HEARTBEAT(where) CHangWatchdog::Heartbeat(where)
#define HANG_NOTE(tag, fmt, ...) CHangWatchdog::Note(tag, fmt, ##__VA_ARGS__)
#define HANG_SCOPE(name) CHangScope _hangScope_##__LINE__(name)
#define HANG_NOTE_WINDOW(kind, name, depth) CHangWatchdog::NoteWindow(kind, name, depth)
#define HANG_SET_MAP_TRANSITION(on) CHangWatchdog::SetMapTransition(on)
#define HANG_SET_PHASE(phase) CHangWatchdog::SetPhase(phase)
#define HANG_DUMP(reason) CHangWatchdog::DumpNow(reason)

#else

#define HANG_WATCHDOG_START() ((void)0)
#define HANG_WATCHDOG_STOP() ((void)0)
#define HANG_HEARTBEAT(where) ((void)0)
#define HANG_NOTE(tag, fmt, ...) ((void)0)
#define HANG_SCOPE(name) ((void)0)
#define HANG_NOTE_WINDOW(kind, name, depth) ((void)0)
#define HANG_SET_MAP_TRANSITION(on) ((void)0)
#define HANG_SET_PHASE(phase) ((void)0)
#define HANG_DUMP(reason) ((void)0)

#endif
