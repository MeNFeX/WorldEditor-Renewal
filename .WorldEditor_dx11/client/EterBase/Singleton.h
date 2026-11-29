#ifndef __INC_ETERLIB_SINGLETON_H__
#define __INC_ETERLIB_SINGLETON_H__

#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <windows.h>

// Set to 1 in Main() before app->Destroy()/delete so late Instance() during
// reverse member-dtor order does not show the CRT Assertion dialog.
extern int g_bSingletonQuietShutdown;

template <typename T> class CSingleton
{
	static T * ms_singleton;

public:
	CSingleton()
	{
		assert(!ms_singleton);
		ptrdiff_t offset = (intptr_t) (T*) 1 - (intptr_t) (CSingleton <T>*) (T*) 1;
		ms_singleton = (T*) ((intptr_t) this + offset);
	}

	virtual ~CSingleton()
	{
		ms_singleton = 0;
	}

	__forceinline static T & Instance()
	{
		if (!ms_singleton)
		{
			if (g_bSingletonQuietShutdown)
				ExitProcess(0);
			assert(ms_singleton);
		}
		return (*ms_singleton);
	}

	__forceinline static T * InstancePtr()
	{
		return (ms_singleton);
	}

	__forceinline static T & instance()
	{
		return Instance();
	}
};

template <typename T> T * CSingleton <T>::ms_singleton = 0;

template <typename T> class singleton
{
	static T * ms_singleton;

public:
	singleton()
	{
		assert(!ms_singleton);
		ptrdiff_t offset = (intptr_t) (T*) 1 - (intptr_t) (singleton <T>*) (T*) 1;
		ms_singleton = (T*) ((intptr_t) this + offset);
	}

	virtual ~singleton()
	{
		ms_singleton = 0;
	}

	__forceinline static T & Instance()
	{
		if (!ms_singleton)
		{
			if (g_bSingletonQuietShutdown)
				ExitProcess(0);
			assert(ms_singleton);
		}
		return (*ms_singleton);
	}

	__forceinline static T * InstancePtr()
	{
		return (ms_singleton);
	}

	__forceinline static T & instance()
	{
		return Instance();
	}
};

template <typename T> T * singleton <T>::ms_singleton = 0;

#endif
