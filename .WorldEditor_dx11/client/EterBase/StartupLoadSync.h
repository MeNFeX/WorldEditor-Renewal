#pragma once

/*
 * Shared lock for multi-core startup load (race preload).
 * Hold ONLY around shared maps/pools/Granny — FoxFS I/O stays outside.
 */

#include <windows.h>

inline CRITICAL_SECTION& StartupLoad_CS()
{
	static CRITICAL_SECTION s_cs;
	static volatile LONG s_init = 0;
	if (s_init != 2)
	{
		if (InterlockedCompareExchange(&s_init, 1, 0) == 0)
		{
			InitializeCriticalSection(&s_cs);
			InterlockedExchange(&s_init, 2);
		}
		else
		{
			while (s_init != 2)
				Sleep(0);
		}
	}
	return s_cs;
}

struct StartupLoadLock
{
	StartupLoadLock() { EnterCriticalSection(&StartupLoad_CS()); }
	~StartupLoadLock() { LeaveCriticalSection(&StartupLoad_CS()); }
};
