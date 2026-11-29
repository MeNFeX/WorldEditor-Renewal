#pragma once

// Umbrella include for PerformanceLib consumers (UserInterface / GameLib / Eter*).
#include "PerfConfig.h"
#include "PerfTypes.h"

#if PERF_SYSTEM_ENABLED()
#include "PerfSystem.h"
#include "PerfScope.h"
#include "PerfFrameBudget.h"
#include "PerfCrowdDirector.h"
#include "PerfAdvisor.h"
#include "PerfDeformMonitor.h"
#include "PerfFrameTelemetry.h"
#include "PerfMeshDeformPolicy.h"
#include "PerfAnimPolicy.h"
#include "PerfSceneJobs.h"
#include "PerfResourceWorkingSet.h"
#include "PerfRenderStats.h"
#include "PerfFxShare.h"
#include "PerfEffectPerformance.h"
#include "PerfMapPerformance.h"
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
#include "WaitCyclePoseAtlas.h"
#endif
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
#include "CrowdLogicScheduler.h"
#endif
#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE
#include "VsInstBonePaletteCache.h"
#endif
#endif
