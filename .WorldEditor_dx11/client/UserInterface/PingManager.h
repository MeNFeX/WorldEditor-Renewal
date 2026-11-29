#pragma once
#include "StdAfx.h"

#ifdef ENABLE_PINGTIME
class CPingManager
{
public:
	int __cdecl PingTimeRev();

	// Thread-safe: citeste ultimul ping masurat in background thread.
	// Nu blocheaza niciodata main thread-ul.
	static DWORD GetLastPing() { return s_dwLastPing; }
	static void  StartBackgroundPing();

private:
	static DWORD s_dwLastPing;
	static DWORD WINAPI PingThreadProc(LPVOID);
};
#endif
