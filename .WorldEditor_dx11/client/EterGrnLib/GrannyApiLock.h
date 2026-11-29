#pragma once
#include <windows.h>

// Granny 2.x binding_cache / PlayControlledAnimation are NOT thread-safe.
// All Granny sample/play/free-control paths must take this lock.
class CGrannyApiLock
{
public:
	CGrannyApiLock()
	{
		Ensure();
		EnterCriticalSection(&ms_cs);
	}
	~CGrannyApiLock()
	{
		LeaveCriticalSection(&ms_cs);
	}

	static void Ensure()
	{
		static LONG s_once = 0;
		if (InterlockedCompareExchange(&s_once, 1, 0) == 0)
			InitializeCriticalSection(&ms_cs);
		else
		{
			while (!ms_bInit)
				Sleep(0);
		}
		ms_bInit = true;
	}

private:
	static CRITICAL_SECTION ms_cs;
	static volatile bool ms_bInit;
};
