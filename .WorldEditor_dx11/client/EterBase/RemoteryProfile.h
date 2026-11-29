#pragma once

#ifdef ENABLE_REMOTERY
#include "Remotery.h"
#define RMT_SAMPLE(name) rmt_ScopedCPUSample(name, 0)
#define RMT_SAMPLE_AGG(name) rmt_ScopedCPUSample(name, RMTSF_Aggregate)
#define RMT_BEGIN(name) rmt_BeginCPUSample(name, 0)
#define RMT_END() rmt_EndCPUSample()
#else
#define RMT_SAMPLE(name)
#define RMT_SAMPLE_AGG(name)
#define RMT_BEGIN(name)
#define RMT_END()
#endif
