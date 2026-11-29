#include "StdAfx.h"
#include "EffectParticlePoolLock.h"

CRITICAL_SECTION CEffectParticlePoolLock::ms_cs;
INIT_ONCE CEffectParticlePoolLock::ms_once = INIT_ONCE_STATIC_INIT;
