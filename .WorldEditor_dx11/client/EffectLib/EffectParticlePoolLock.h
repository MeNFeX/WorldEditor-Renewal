#pragma once
#include <windows.h>

// All EffectLib DynamicPool Alloc/Free used during EffectInstance::Update
// (particles, PSI, mesh FX, image instances) share this CS so
// ENABLE_FX_PARALLEL_UPDATE workers cannot corrupt free-lists.
class CEffectParticlePoolLock
{
public:
	CEffectParticlePoolLock()
	{
		Ensure();
		EnterCriticalSection(&ms_cs);
	}
	~CEffectParticlePoolLock()
	{
		LeaveCriticalSection(&ms_cs);
	}

	static void Ensure()
	{
		// InitOnce — no spin race on first parallel FX frame.
		InitOnceExecuteOnce(&ms_once, InitCs, NULL, NULL);
	}

private:
	static BOOL CALLBACK InitCs(PINIT_ONCE, PVOID, PVOID*)
	{
		InitializeCriticalSection(&ms_cs);
		return TRUE;
	}

	static CRITICAL_SECTION ms_cs;
	static INIT_ONCE ms_once;
};

#if defined(ATH64_FX_TLS_POOL) && ATH64_FX_TLS_POOL
#include <atomic>
#include <vector>
// v119: per-thread free lists in front of the EffectLib pools. Every particle
// and every particle decorator was allocated / freed under ONE global critical
// section while 12+ FX workers simulate in parallel (thousands of lock round-
// trips per frame, cache-line ping-pong between cores - worst on CPUs with
// split L3 / high core-to-core latency). Now a worker reuses objects it freed
// itself; the global lock is taken only to refill (32) or to spill (256 of 512).
// Same pools, same objects, same simulation - only which free slot is reused
// changes. Pool destruction (shutdown) bumps FxTlsPoolGen(): stale per-thread
// lists are dropped (their objects belong to the destroyed pool).
inline std::atomic<unsigned>& FxTlsPoolGen()
{
	static std::atomic<unsigned> s_gen(1u);
	return s_gen;
}

template <class TTag>
struct SFxTlsFreeList
{
	std::vector<void*> items;
	unsigned gen;
	SFxTlsFreeList() : gen(0u) {}
	static SFxTlsFreeList& Get()
	{
		static thread_local SFxTlsFreeList s_list;
		const unsigned g = FxTlsPoolGen().load(std::memory_order_acquire);
		if (s_list.gen != g)
		{
			s_list.items.clear();
			s_list.gen = g;
		}
		return s_list;
	}
};

enum
{
	FX_TLS_REFILL = 32,
	FX_TLS_MAX = 512,
	FX_TLS_KEEP = 256,
};

// allocLocked(): returns one object from the global pool (caller holds the lock).
template <class TTag, class TAllocLocked>
inline void* FxTlsAlloc(TAllocLocked allocLocked)
{
	SFxTlsFreeList<TTag>& c = SFxTlsFreeList<TTag>::Get();
	if (c.items.empty())
	{
		CEffectParticlePoolLock lock;
		for (int i = 0; i < FX_TLS_REFILL; ++i)
		{
			void* p = allocLocked();
			if (!p)
				break;
			c.items.push_back(p);
		}
		if (c.items.empty())
			return nullptr;
	}
	void* p = c.items.back();
	c.items.pop_back();
	return p;
}

// freeLocked(p): returns one object to the global pool (caller holds the lock).
template <class TTag, class TFreeLocked>
inline void FxTlsFree(void* p, TFreeLocked freeLocked)
{
	if (!p)
		return;
	SFxTlsFreeList<TTag>& c = SFxTlsFreeList<TTag>::Get();
	c.items.push_back(p);
	if (c.items.size() > (size_t)FX_TLS_MAX)
	{
		CEffectParticlePoolLock lock;
		while (c.items.size() > (size_t)FX_TLS_KEEP)
		{
			freeLocked(c.items.back());
			c.items.pop_back();
		}
	}
}
#endif
