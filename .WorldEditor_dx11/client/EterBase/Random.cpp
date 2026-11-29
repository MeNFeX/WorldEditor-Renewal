#include "StdAfx.h"

#include <assert.h>

// thread_local: EffectManager parallel Update emits particles on worker threads.
static thread_local unsigned long randseed = 1;
static thread_local int tls_rand_inited = 0;

static void EffectRandomEnsureSeed()
{
	if (tls_rand_inited)
		return;
	tls_rand_inited = 1;
	randseed = (unsigned long)(GetCurrentThreadId() * 2654435761u) ^ 0xA5A5A5A5u;
	if (randseed == 0)
		randseed = 1;
}

void srandom(unsigned long seed)
{
	randseed = seed ? seed : 1;
	tls_rand_inited = 1;
}

/*
 * Pseudo-random number generator for randomizing the profiling clock,
 * and whatever else we might use it for.  The result is uniform on
 * [0, 2^31 - 1].
 */
unsigned long random()
{
	EffectRandomEnsureSeed();
	register long x, hi, lo, t;

	/*
	* Compute x[n + 1] = (7^5 * x[n]) mod (2^31 - 1).
	* From "Random number generators: good ones are hard to find",
	* Park and Miller, Communications of the ACM, vol. 31, no. 10,
	* October 1988, p. 1195.
	*/
	x = randseed;
	hi = x / 127773;
	lo = x % 127773;
	t = 16807 * lo - 2836 * hi;
	if (t <= 0)
		t += 0x7fffffff;
	randseed = t;
	return (t);
}


float frandom(float flLow, float flHigh)
{
	float fl = float(random()) / float(2147483648.0f); // float in [0,1)
	return (fl * (flHigh - flLow)) + flLow; // float in [low,high)
}

long random_range(long from, long to)
{
	assert(from <= to);
	return ((random() % (to - from + 1)) + from);
}
