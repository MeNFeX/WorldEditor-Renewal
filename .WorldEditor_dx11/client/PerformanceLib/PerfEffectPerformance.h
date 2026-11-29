#pragma once

// Clean name for effect policy — same type as CPerfFxShare.
#include "PerfFxShare.h"

#if PERF_SYSTEM_ENABLED()
using CPerfEffectPerformance = CPerfFxShare;
#endif
