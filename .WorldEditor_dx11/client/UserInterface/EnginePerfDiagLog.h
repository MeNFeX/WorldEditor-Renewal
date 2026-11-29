#pragma once

/*
 * Always-on 1 Hz engine-perf refactor diagnostic.
 * Output: client-test/logs/engine_perf_diag.txt
 *
 * Shows compile flags (ON/OFF), live crowd policy, VS_INST skinning/batching,
 * CS deform batch, MT workers, FX parallel, pose atlas / mount-share safety.
 */

#include "Locale_inc.h"

#if !defined(ENABLE_ENGINE_PERF_DIAG_LOG)
#define ENABLE_ENGINE_PERF_DIAG_LOG 1
#endif

#if defined(ENABLE_ENGINE_PERF_DIAG_LOG) && ENABLE_ENGINE_PERF_DIAG_LOG

#include <windows.h>
#include <stdio.h>
#include <time.h>

#include "../eterBase/ClientPath.h"
#include "../EterLib/ShaderManager.h"
#include "../EterLib/Dx11PassProfiler.h"
#include "../EterLib/StateManager.h"

#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfSceneJobs.h"
#include "../PerformanceLib/PerfFxShare.h"
#include "../PerformanceLib/PerfConfig.h"
#endif

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#include "PlayerSkinnedInstancedRenderer.h"
#endif

#ifndef ENGINE_PERF_DIAG_LOG_FILE
#define ENGINE_PERF_DIAG_LOG_FILE CLIENT_LOG_PATH("engine_perf_diag.txt")
#endif

namespace EnginePerfDiagDetail
{
	inline const char* OnOff(int v) { return v ? "ON" : "OFF"; }

	inline FILE* OpenLog(bool truncate)
	{
		ClientPath_EnsureDir(CLIENT_LOGS_DIR);
		const char* root = ClientPath_GetClientRoot();
		char absPath[MAX_PATH];
		FILE* fp = NULL;
		if (root && root[0])
		{
			_snprintf(absPath, sizeof(absPath), "%s\\%s", root, ENGINE_PERF_DIAG_LOG_FILE);
			absPath[sizeof(absPath) - 1] = 0;
			fp = fopen(absPath, truncate ? "w" : "a");
		}
		if (!fp)
			fp = fopen(ENGINE_PERF_DIAG_LOG_FILE, truncate ? "w" : "a");
		return fp;
	}

	inline void WriteCompileFlags(FILE* fp)
	{
		fprintf(fp, "---- COMPILE FLAGS (Locale) ----\n");
		fprintf(fp, "PERF_SYSTEM=%s  PERF_JOB_WORKERS=%s  FX_PARALLEL=%s\n",
			OnOff(
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_PERF_JOB_WORKERS) && ENABLE_PERF_JOB_WORKERS
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_FX_PARALLEL_UPDATE) && ENABLE_FX_PARALLEL_UPDATE
				1
#else
				0
#endif
			));
		fprintf(fp, "MT: shadowSort=%s actorSort=%s terrain=%s areaProp=%s cullSphere=%s vsInstCollect=%s sharedPoseDeform=%s\n",
			OnOff(
#if defined(ENABLE_MT_SHADOW_CASTER_SORT) && ENABLE_MT_SHADOW_CASTER_SORT
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MT_ACTOR_SORT_KEYS) && ENABLE_MT_ACTOR_SORT_KEYS
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MT_TERRAIN_PATCH_COLLECT) && ENABLE_MT_TERRAIN_PATCH_COLLECT
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MT_AREA_PROP_COLLECT) && ENABLE_MT_AREA_PROP_COLLECT
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MT_CULL_SPHERE_TESTS) && ENABLE_MT_CULL_SPHERE_TESTS
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MT_VS_INST_COLLECT) && ENABLE_MT_VS_INST_COLLECT
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MT_SHARED_POSE_DEFORM) && ENABLE_MT_SHARED_POSE_DEFORM
				1
#else
				0
#endif
			));
		fprintf(fp, "VS_INST: mobs=%s enemies=%s pcs=%s pets=%s batchMount=%s batchPet=%s size1PC=%s\n",
			OnOff(
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_BATCH_MOUNT) && ENABLE_BATCH_MOUNT
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_BATCH_PET) && ENABLE_BATCH_PET
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_PC_VS_INST_SIZE1) && ENABLE_PC_VS_INST_SIZE1
				1
#else
				0
#endif
			));
		fprintf(fp, "POSE/SAFE: waitAtlas=%s bonePalCache=%s mountShared=%s mobShared=%s mountGpuShare=%s raceGpuShare=%s waitGpuPack=%s idlePoseBank=%s\n",
			OnOff(
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MOUNT_SHARED_POSE) && ENABLE_MOUNT_SHARED_POSE
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MOB_SHARED_POSE) && ENABLE_MOB_SHARED_POSE
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MOUNT_GPU_POSE_SHARE) && ENABLE_MOUNT_GPU_POSE_SHARE
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_PC_RACE_GPU_POSE_SHARE) && ENABLE_PC_RACE_GPU_POSE_SHARE
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_WAIT_GPU_BONE_PACK) && ENABLE_WAIT_GPU_BONE_PACK
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MOUNT_IDLE_POSE_BANK) && ENABLE_MOUNT_IDLE_POSE_BANK
				1
#else
				0
#endif
			));
		fprintf(fp, "CS: meshDeform=%s batched=%s enemyOnly=%s pcBody=%s mountBatch=%s\n",
			OnOff(
#if defined(ENABLE_MESH_DEFORM_CS)
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				1
#else
				0
#endif
			),
			OnOff(
#if defined(MESH_DEFORM_BATCH_ENEMY_ONLY) && MESH_DEFORM_BATCH_ENEMY_ONLY
				1
#else
				0
#endif
			),
			OnOff(
#if defined(MESH_DEFORM_BATCH_ALLOW_PC_BODY) && MESH_DEFORM_BATCH_ALLOW_PC_BODY
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_MOUNT_MESH_DEFORM_BATCH) && ENABLE_MOUNT_MESH_DEFORM_BATCH
				1
#else
				0
#endif
			));
		fprintf(fp, "OTHER: crowdLogic=%s sceneJobs=%s shadowCache=%s animCache=%s\n",
			OnOff(
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_PERF_SCENE_JOBS) && ENABLE_PERF_SCENE_JOBS
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_PERF_SHADOW_CASTER_CACHE) && ENABLE_PERF_SHADOW_CASTER_CACHE
				1
#else
				0
#endif
			),
			OnOff(
#if defined(ENABLE_PERF_ANIM_CACHE) && ENABLE_PERF_ANIM_CACHE
				1
#else
				0
#endif
			));
	}
}

inline void EnginePerfDiagLog_OnFrame()
{
	static DWORD s_lastMs = 0;
	static bool s_wroteHeader = false;
	const DWORD now = GetTickCount();
	if (s_lastMs != 0 && (now - s_lastMs) < 1000)
		return;
	s_lastMs = now;

	FILE* fp = EnginePerfDiagDetail::OpenLog(!s_wroteHeader);
	if (!fp)
		return;

	if (!s_wroteHeader)
	{
		s_wroteHeader = true;
		time_t t = time(NULL);
		struct tm tmLocal;
		localtime_s(&tmLocal, &t);
		char tbuf[64];
		strftime(tbuf, sizeof(tbuf), "%Y-%m-%d %H:%M:%S", &tmLocal);
		fprintf(fp, "==== ENGINE PERF DIAG start %s ====\n", tbuf);
		fprintf(fp, "File: logs/engine_perf_diag.txt  (1 Hz). Pets VS_INST OFF + WaitAtlas OFF = intentional safety.\n\n");
		EnginePerfDiagDetail::WriteCompileFlags(fp);
		fprintf(fp, "\n");
	}

	time_t t = time(NULL);
	struct tm tmLocal;
	localtime_s(&tmLocal, &t);
	char tbuf[32];
	strftime(tbuf, sizeof(tbuf), "%H:%M:%S", &tmLocal);

	fprintf(fp, "==== %s LIVE ====\n", tbuf);

#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (CPerfSystem::Instance().IsInitialized())
	{
		CPerfSystem& perf = CPerfSystem::Instance();
		const SPerfFrameSnapshot& snap = perf.GetLastSnapshot();
		const SPerfHistoryStats& hist = perf.GetHistory();
		const SPerfCrowdPolicy& crowd = perf.GetCrowdPolicy();
		const SPerfAdvice& advice = perf.GetAdvice();
		CPerfDeformMonitor& def = perf.DeformMonitor();

		fprintf(fp,
			"HUB: avgFps=%.1f 1%%=%.1f 0.1%%=%.1f frameMs=%.2f cpu=%.2f gpu=%.2f draw=%u tris=%u bot=%s(%.1f) budget=%.0f%%\n",
			hist.avgFps, hist.onePercentLowFps, hist.pointOnePercentLowFps,
			snap.cpuFrameMs, snap.cpuFrameMs, snap.gpuFrameMs,
			snap.drawCalls, snap.triangles,
			snap.topBottleneck[0] ? snap.topBottleneck : "?",
			snap.topBottleneckMs, snap.budgetUsedPct);

		fprintf(fp,
			"CROWD: alive=%u tier=%s(%u) policy mountShare=%s mobShare=%s heavyGear=%s metinFast=%s shadowCache=%s meshBatch=%s aniCap=%u gearDist=%.0f\n",
			crowd.aliveEntities,
			PerfCrowdTierName(crowd.tier),
			(unsigned)crowd.tier,
			EnginePerfDiagDetail::OnOff(crowd.preferMountSharedPose ? 1 : 0),
			EnginePerfDiagDetail::OnOff(crowd.preferMobSharedPose ? 1 : 0),
			EnginePerfDiagDetail::OnOff(crowd.preferHeavyGearLod ? 1 : 0),
			EnginePerfDiagDetail::OnOff(crowd.preferMetinFastPath ? 1 : 0),
			EnginePerfDiagDetail::OnOff(crowd.preferShadowCasterCache ? 1 : 0),
			EnginePerfDiagDetail::OnOff(crowd.preferMeshDeformBatch ? 1 : 0),
			crowd.crowdAniFpsCap,
			crowd.heavyGearDist);

		fprintf(fp,
			"ADVICE: mountShare=%s heavyGear=%s idleStrideMul=%u press=%s hint=%s\n",
			EnginePerfDiagDetail::OnOff(advice.preferMountSharedPose ? 1 : 0),
			EnginePerfDiagDetail::OnOff(advice.preferHeavyGearLod ? 1 : 0),
			advice.idlePcStrideMul,
			EnginePerfDiagDetail::OnOff(advice.highDeformPressure ? 1 : 0),
			(advice.hint && advice.hint[0]) ? advice.hint : "-");

		fprintf(fp,
			"DEFORM: verts=%u full=%u skipShare=%u skipClean=%u skipCS=%u atlasHit=%u atlasMiss=%u press=%.0f%%\n",
			def.GetLastVerts(), def.GetLastFullDeforms(), def.GetLastSkipShared(),
			def.GetLastSkipClean(), def.GetLastSkipCs(),
			def.GetLastAtlasHits(), def.GetLastAtlasMisses(),
			def.GetPressure() * 100.0f);

		fprintf(fp,
			"RUNTIME_POLICY: WantMountShare=%s WantMobShare=%s WantHeavyGear=%s WantMetin=%s\n",
			EnginePerfDiagDetail::OnOff(perf.WantMountSharedPose() ? 1 : 0),
			EnginePerfDiagDetail::OnOff(perf.WantMobSharedPose() ? 1 : 0),
			EnginePerfDiagDetail::OnOff(perf.WantHeavyGearLod() ? 1 : 0),
			EnginePerfDiagDetail::OnOff(perf.WantMetinFastPath() ? 1 : 0));

		if (perf.SceneJobs())
		{
			CPerfSceneJobs* jobs = perf.SceneJobs();
			fprintf(fp,
				"MT/SCENE: workers=%u jobsRan=%u shadowCache want=%s hits=%u miss=%u flushWaitTicks=%lld\n",
				jobs->Queue().GetWorkerCount(),
				jobs->GetJobsRanLastFrame(),
				EnginePerfDiagDetail::OnOff(jobs->WantShadowCache() ? 1 : 0),
				jobs->GetShadowCacheHits(),
				jobs->GetShadowCacheMisses(),
				(long long)jobs->Queue().GetLastFlushWaitTicks());
		}
		else
		{
			fprintf(fp, "MT/SCENE: SceneJobs=NULL\n");
		}

		if (perf.FxShare())
		{
			CPerfFxShare* fx = perf.FxShare();
			fprintf(fp,
				"FX_SHARE: want=%s donors=%u followers=%u fullSim=%u amortSkip=%u stride=%u\n",
				EnginePerfDiagDetail::OnOff(fx->WantAttachedSimShare() ? 1 : 0),
				fx->GetDonors(), fx->GetFollowers(), fx->GetFullSims(), fx->GetAmortizedSkips(),
				fx->GetUniqueSimStride());
		}

		fprintf(fp,
			"TELEMETRY_ATLAS: hits=%u miss=%u apply=%u cold=%u warmSkip=%u boneCacheHits=%u sceneJobs=%u\n",
			snap.atlasHits, snap.atlasMisses, snap.atlasApplies,
			snap.coldUpdates, snap.warmSkips, snap.boneCacheHits,
			snap.sceneJobsRan);
	}
	else
	{
		fprintf(fp, "PERF_SYSTEM: not initialized\n");
	}
#else
	fprintf(fp, "PERF_SYSTEM: compile OFF\n");
#endif

#ifdef ENABLE_MESH_DEFORM_CS
	{
		const CShaderManager::MeshDeformCSStats& ds = SHADERMANAGER.GetMeshDeformCSStats();
		fprintf(fp,
			"CS_SKIN: avail=%s batchedAvail=%s | single: disp=%u ents=%u verts=%u | batch: enq=%u disp=%u groups=%u ents=%u verts=%u maxEnt=%u skipClean=%u\n",
			EnginePerfDiagDetail::OnOff(SHADERMANAGER.IsMeshDeformCSAvailable() ? 1 : 0),
			EnginePerfDiagDetail::OnOff(
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				SHADERMANAGER.IsMeshDeformCSBatchedAvailable() ? 1 : 0
#else
				0
#endif
			),
			ds.singleDispatches, ds.singleEntities, ds.singleVerts,
			ds.batchEnqueued, ds.batchDispatches, ds.batchGroups,
			ds.batchEntities, ds.batchVerts, ds.maxEntitiesPerDispatch,
			ds.skippedCleanPalette);
	}
#endif

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	{
		CMobSkinnedInstancedRenderer& mob = CMobSkinnedInstancedRenderer::Instance();
		CPlayerSkinnedInstancedRenderer& pc = CPlayerSkinnedInstancedRenderer::Instance();
		fprintf(fp,
			"VS_INST_MOB: active=%s batches=%u inst=%u draws=%u reject=%u rigid=%u sharedPose=%u\n",
			EnginePerfDiagDetail::OnOff(mob.IsActive() ? 1 : 0),
			mob.GetLastBatchCount(), mob.GetLastInstanceCount(), mob.GetLastDrawCount(),
			mob.GetLastRejectCount(), mob.GetLastRigidDeferredCount(),
			mob.GetLastSharedPoseCount());
		fprintf(fp,
			"VS_INST_PC:  active=%s batches=%u inst=%u draws=%u boneUp=%u boneMap=%u sharedPose=%u | pcBat=%u pcInst=%u pcDraw=%u collectOk=%u fail=%u reuse=%u\n",
			EnginePerfDiagDetail::OnOff(pc.IsActive() ? 1 : 0),
			pc.GetLastBatchCount(), pc.GetLastInstanceCount(), pc.GetLastDrawCount(),
			pc.GetLastBoneUploadCount(), pc.GetLastBoneMapCount(), pc.GetLastSharedPoseCount(),
			pc.GetLastPcBatchCount(), pc.GetLastPcInstanceCount(), pc.GetLastPcDrawCount(),
			pc.GetLastPcCollectOk(), pc.GetLastPcCollectFail(), pc.GetLastCollectReuse());
	}
#endif

	{
		CDx11PassProfiler& gp = CDx11PassProfiler::Instance();
		fprintf(fp,
			"GPU_PROF: enabled=%s force=%s lastGpuMs=%.2f draws=%u tris=%u\n",
			EnginePerfDiagDetail::OnOff(gp.IsEnabled() ? 1 : 0),
			EnginePerfDiagDetail::OnOff(gp.IsForceEnabled() ? 1 : 0),
			gp.GetLastGpuFrameMs(),
			gp.GetLastDrawCalls(),
			gp.GetLastTriangles());
	}

	fprintf(fp,
		"STATE: draws=%u tris=%u\n",
		STATEMANAGER.GetDrawCallCount(),
		STATEMANAGER.GetTriangleCount());

	fprintf(fp, "\n");
	fflush(fp);
	fclose(fp);
}

#else

inline void EnginePerfDiagLog_OnFrame() {}

#endif
