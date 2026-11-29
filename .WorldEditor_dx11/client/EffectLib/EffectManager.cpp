#include "StdAfx.h"
#include "../eterBase/Timer.h"
#include "../eterBase/StepTimer.h"
#include "../eterBase/Random.h"
#include "../eterBase/StartupLoadSync.h"
#include "../eterlib/StateManager.h"
#include "../eterlib/Camera.h"
#include "../eterlib/CameraColorCull.h"
#include "../eterLib/ShaderManager.h"
#include "EffectManager.h"
#include "ParticleSystemInstance.h"
#include "../GameLib/GameType.h"
#include "../UserInterface/Locale_inc.h"
#include "../eterlib/RenderProfiler.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfFxShare.h"
#include "../PerformanceLib/PerfSceneJobs.h"
#include "../PerformanceLib/PerfJobQueue.h"
#endif
#ifdef ENABLE_OVERLOAD_PROTECTION
#include "../eterlib/OverloadProtection.h"
#endif
#include "../SphereLib/frustum.h"
#include <algorithm>
#include <execution>
#include <map>
#include <memory>
#include <unordered_set>
#include <unordered_map>
#include <vector>

bool CEffectManager::ms_bAttachedFrustumCull = false;

#ifdef AMERIA_PROBES_ON
// 1 Hz split of CEffectManager::Update / Render -> logs/fx_probe.txt
namespace
{
	enum EFxPhase
	{
		FXP_U_GATHER, FXP_U_GROUP, FXP_U_SHARE, FXP_U_UNIQUE_SPLIT, FXP_U_UNIQUE_FULL,
		FXP_U_UNIQUE_XFORM, FXP_U_ERASE, FXP_U_WORLD,
		FXP_R_COLLECT, FXP_R_PARTICLES, FXP_R_MERGE, FXP_R_MESH, FXP_R_FLUSH,
		FXP_COUNT
	};
	LONGLONG g_fxpTicks[FXP_COUNT] = {};
	unsigned g_fxpCnt[8] = {}; // 0 attached 1 world 2 donors 3 followers 4 xformFollow 5 uniqueFull 6 uniqueXform 7 rendered
	unsigned g_fxpFrames = 0;
	DWORD g_fxpLastFlush = 0;

	inline LONGLONG FxpNow()
	{
		LARGE_INTEGER li;
		QueryPerformanceCounter(&li);
		return li.QuadPart;
	}
	struct CFxProbe
	{
		LONGLONG t;
		CFxProbe() : t(FxpNow()) {}
		void Mark(int ph)
		{
			const LONGLONG n = FxpNow();
			g_fxpTicks[ph] += n - t;
			t = n;
		}
	};
	void FxpFrameTick()
	{
		++g_fxpFrames;
		const DWORD now = GetTickCount();
		if (g_fxpLastFlush == 0)
		{
			g_fxpLastFlush = now;
			return;
		}
		if (now - g_fxpLastFlush < 1000)
			return;
		g_fxpLastFlush = now;
		LARGE_INTEGER liF;
		QueryPerformanceFrequency(&liF);
		const double toMs = 1000.0 / (double)liF.QuadPart;
		const unsigned fr = g_fxpFrames ? g_fxpFrames : 1;
		FILE* fp = fopen("logs/fx_probe.txt", "a");
		if (fp)
		{
			static const char* kNames[FXP_COUNT] = {
				"U.gather", "U.group", "U.share", "U.uniqSplit", "U.uniqFull",
				"U.uniqXform", "U.erase", "U.world",
				"R.collect", "R.particles", "R.merge", "R.mesh", "R.flush" };
			fprintf(fp, "==== frames=%u attached=%.0f world=%.0f donors=%.0f follow=%.0f followXf=%.0f uniqFull=%.0f uniqXf=%.0f rendered=%.0f\n",
				fr, (double)g_fxpCnt[0] / fr, (double)g_fxpCnt[1] / fr, (double)g_fxpCnt[2] / fr,
				(double)g_fxpCnt[3] / fr, (double)g_fxpCnt[4] / fr, (double)g_fxpCnt[5] / fr,
				(double)g_fxpCnt[6] / fr, (double)g_fxpCnt[7] / fr);
			for (int i = 0; i < FXP_COUNT; ++i)
				fprintf(fp, "  %-12s ms/frame=%7.2f\n", kNames[i], (double)g_fxpTicks[i] * toMs / fr);
			fclose(fp);
		}
		for (int i = 0; i < FXP_COUNT; ++i)
			g_fxpTicks[i] = 0;
		for (int i = 0; i < 8; ++i)
			g_fxpCnt[i] = 0;
		g_fxpFrames = 0;
	}
}
#define FXP_DECL() CFxProbe _fxp
#define FXP_RESET() (_fxp.t = FxpNow())
#define FXP_MARK(ph) _fxp.Mark(ph)
#define FXP_ADD(i, n) (g_fxpCnt[(i)] += (unsigned)(n))
#define FXP_TICK() FxpFrameTick()
#else
#define FXP_DECL() ((void)0)
#define FXP_RESET() ((void)0)
#define FXP_MARK(ph) ((void)0)
#define FXP_ADD(i, n) ((void)0)
#define FXP_TICK() ((void)0)
#endif

// Extra sphere pad for the side/top/bottom attached-FX cull. Bounding radii in
// MSE data are often 0 / too small (auras, wings) and the frustum is built in
// UpdateGame, so keep a generous margin to avoid edge pop.
#ifndef EFFECT_ATTACHED_FRUSTUM_PAD
#define EFFECT_ATTACHED_FRUSTUM_PAD 300.0f
#endif

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
namespace
{
float gs_fAttachedEffectAccum = 0.0f;
// MSE/MDE (+7 armor, aura): max logic ticks applied per rendered frame.
const int kMaxAttachedLogicStepsPerFrame = 4;
}
#endif

namespace
{
	enum EFxSimMode
	{
		kFxSimFull = 0,
		kFxSimFollower = 1,
		kFxSimTransformOnly = 2,
		// Unique attached FX full sim on workers: OnUpdate on the worker,
		// UpdateBoundingSphere (SpherePack tree) back on main, in list order.
		// Effects with lights / map props stay serial.
		kFxSimFullMT = 3,
	};

	void FxApplySim(CEffectInstance* p, EFxSimMode mode)
	{
		if (!p)
			return;
		switch (mode)
		{
		case kFxSimFollower:
#if ENABLE_ATTACHED_FX_SIM_SHARE
			p->UpdateAsSimFollower();
#else
			p->Update();
#endif
			break;
		case kFxSimTransformOnly:
#if ENABLE_ATTACHED_FX_SIM_SHARE
			p->UpdateAsTransformOnly();
#else
			p->Update();
#endif
			break;
		case kFxSimFull:
		case kFxSimFullMT:
		default:
			p->Update();
			break;
		}
	}

#if defined(ENABLE_FX_PARALLEL_UPDATE) && ENABLE_FX_PARALLEL_UPDATE \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM \
	&& PERF_JOB_WORKERS()
#define FX_HAS_JOB_QUEUE 1
	// One worker pool for FX sim + FX render collection (no second thread set).
	CPerfJobQueue& FxJobQueue()
	{
		static CPerfJobQueue s_q;
		static const bool s_bNamed = (s_q.SetStatsName("fx"), true); // v114 perf_bench jobs line
		(void)s_bNamed;
		return s_q;
	}
#else
#define FX_HAS_JOB_QUEUE 0
#endif

	// Batched effect render. Particle collection (frustum test, matrix remap,
	// colour bake, GPU input fill) is read-only on effect data, so it runs on the
	// FX workers into per-job sinks. The main thread then merges the sinks in
	// list order (bucket contents identical to the serial path), contributes the
	// few PSIs whose texture is still streaming, and renders effect meshes.
	void FxRenderBatchedList(std::vector<CEffectInstance*>& list)
	{
		if (list.empty())
			return;
		FXP_DECL();
		FXP_ADD(7, list.size());
#if FX_HAS_JOB_QUEUE
#ifndef FX_RENDER_PARALLEL_MIN
#define FX_RENDER_PARALLEL_MIN 192
#endif
		const bool bCanParallel = list.size() >= FX_RENDER_PARALLEL_MIN
			&& CEffectInstance::ms_bBatchRenderState
			&& SHADERMANAGER.IsInitialized()
			&& SHADERMANAGER.IsParticleBatchingActive()
			&& SHADERMANAGER.IsComputeParticlesAvailable();
		if (bCanParallel)
		{
			typedef CParticleSystemInstance::SBatchSink TSink;
			static std::vector<std::unique_ptr<TSink> > s_sinks;
			static std::vector<unsigned char> s_shown;

			CPerfJobQueue& q = FxJobQueue();
			const uint32_t n = (uint32_t)list.size();
			const uint32_t helpers = q.GetWorkerCount() + 1;
			// ~4 jobs per thread: effect cost varies a lot (aura vs. 1-particle buff).
			uint32_t grain = (n + helpers * 4 - 1) / (helpers * 4);
			if (grain < 32)
				grain = 32;
			const uint32_t jobCount = (n + grain - 1) / grain;
			while (s_sinks.size() < jobCount)
				s_sinks.emplace_back(new TSink());
			s_shown.assign(n, 0);

			q.Clear();
			CEffectInstance** pp = list.data();
			unsigned char* pShown = s_shown.data();
			for (uint32_t j = 0; j < jobCount; ++j)
			{
				const uint32_t begin = j * grain;
				const uint32_t end = (std::min)(begin + grain, n);
				TSink* pSink = s_sinks[j].get();
				pSink->Reset();
				q.Enqueue([pp, pShown, begin, end, pSink]()
				{
					CParticleSystemInstance::tls_pBatchSink = pSink;
					for (uint32_t i = begin; i < end; ++i)
					{
						CEffectInstance* p = pp[i];
						if (p && p->RenderBatchedParticlesOnly())
							pShown[i] = 1;
					}
					CParticleSystemInstance::tls_pBatchSink = nullptr;
				});
			}
			q.FlushParallel();
			FXP_MARK(FXP_R_PARTICLES);

			// Merge in job order == list order.
			for (uint32_t j = 0; j < jobCount; ++j)
			{
				TSink* pSink = s_sinks[j].get();
				for (UINT k = 0; k < pSink->psis; ++k)
					SHADERMANAGER.StatsNotePSIContribution();
				for (const CShaderManager::ParticleBatchKey& key : pSink->keyOrder)
				{
					auto it = pSink->buckets.find(key);
					if (it == pSink->buckets.end() || it->second.empty())
						continue;
					std::vector<ParticleGPUInput>& src = it->second;
					std::vector<ParticleGPUInput>& dst = SHADERMANAGER.GetParticleBatchBucket(key);
					dst.insert(dst.end(), src.begin(), src.end());
					src.clear();
				}
				if (pSink->particles)
					SHADERMANAGER.NoteParticlesBatched(pSink->particles);
			}
			// Streaming textures: main thread may upload now (EnsureTextureReady).
			for (uint32_t j = 0; j < jobCount; ++j)
			{
				TSink* pSink = s_sinks[j].get();
				for (CParticleSystemInstance* psi : pSink->deferred)
					psi->ContributeToBatch();
				pSink->deferred.clear();
			}
			FXP_MARK(FXP_R_MERGE);
			for (uint32_t i = 0; i < n; ++i)
			{
				if (pShown[i])
					pp[i]->FinishBatchedRender();
			}
			FXP_MARK(FXP_R_MESH);
			return;
		}
#endif
		for (CEffectInstance* p : list)
		{
			if (p)
				p->Render();
		}
		FXP_MARK(FXP_R_PARTICLES);
	}

	// Parallel only for follower / transform-only (no particle emit / pool Alloc).
	// kFxSimFull stays serial — emit+vector grow+Random from workers = memcpy AV.
	void FxParallelSimList(std::vector<CEffectInstance*>& list,
		std::vector<CEffectInstance*>& outDead,
		EFxSimMode mode)
	{
		outDead.clear();
		if (list.empty())
			return;

#if defined(ENABLE_FX_PARALLEL_UPDATE) && ENABLE_FX_PARALLEL_UPDATE \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM \
	&& PERF_JOB_WORKERS()
		const bool bSafeParallel = (mode == kFxSimFollower || mode == kFxSimTransformOnly);
		CPerfJobQueue& s_fxQueue = FxJobQueue();
		// Pools (particles, PSI, mesh, decorators) are locked, Random is
		// thread_local, positional sound is skipped under FX MT. Lights (light
		// manager) and SpherePack updates are the only shared writes left: lights
		// run serial, bounding spheres are refreshed on main after the join.
#ifndef ENABLE_FX_PARALLEL_FULL_SIM
#define ENABLE_FX_PARALLEL_FULL_SIM 1
#endif
		if (ENABLE_FX_PARALLEL_FULL_SIM && mode == kFxSimFullMT && list.size() >= 32)
		{
			static std::vector<CEffectInstance*> s_mt;
			static std::vector<unsigned char> s_mtDead;
			s_mt.clear();
			for (CEffectInstance* p : list)
			{
				if (!p)
					continue;
				if (p->GetLiveLightCount() > 0 || p->IsMapPropEffect())
				{
					p->Update();
					if (!p->isAlive())
						outDead.push_back(p);
				}
				else
					s_mt.push_back(p);
			}
			const uint32_t n = (uint32_t)s_mt.size();
			if (n)
			{
				s_mtDead.assign(n, 0);
				CEffectInstance** pp = s_mt.data();
				unsigned char* pd = s_mtDead.data();
				const uint32_t helpers = s_fxQueue.GetWorkerCount() + 1;
				uint32_t grain = (n + helpers * 4 - 1) / (helpers * 4);
				if (grain < 8)
					grain = 8;
				const uint32_t jobCount = (n + grain - 1) / grain;
				s_fxQueue.Clear();
				for (uint32_t j = 0; j < jobCount; ++j)
				{
					const uint32_t begin = j * grain;
					const uint32_t end = (std::min)(begin + grain, n);
					s_fxQueue.Enqueue([pp, pd, begin, end]()
					{
						for (uint32_t i = begin; i < end; ++i)
						{
							pp[i]->OnUpdate();
							pd[i] = pp[i]->isAlive() ? 0 : 1;
						}
					});
				}
				s_fxQueue.FlushParallel();
				for (uint32_t i = 0; i < n; ++i)
				{
					pp[i]->UpdateBoundingSphere();
					if (pd[i])
						outDead.push_back(pp[i]);
				}
			}
			return;
		}
		if (bSafeParallel && list.size() >= 32)
		{
			static std::vector<std::vector<CEffectInstance*> > s_deadBuckets;
			const uint32_t n = (uint32_t)list.size();
			const uint32_t helpers = s_fxQueue.GetWorkerCount() + 1;
			uint32_t grain = (n + helpers - 1) / helpers;
			if (grain < 8)
				grain = 8;
			const uint32_t jobCount = (n + grain - 1) / grain;
			s_deadBuckets.resize(jobCount);
			for (uint32_t j = 0; j < jobCount; ++j)
				s_deadBuckets[j].clear();

			s_fxQueue.Clear();
			CEffectInstance** pp = list.data();
			for (uint32_t j = 0; j < jobCount; ++j)
			{
				const uint32_t begin = j * grain;
				const uint32_t end = (std::min)(begin + grain, n);
				auto& deadBucket = s_deadBuckets[j];
				s_fxQueue.Enqueue([pp, begin, end, mode, &deadBucket]()
				{
					deadBucket.reserve(end - begin);
					for (uint32_t i = begin; i < end; ++i)
					{
						CEffectInstance* p = pp[i];
						if (!p)
							continue;
						FxApplySim(p, mode);
						if (!p->isAlive())
							deadBucket.push_back(p);
					}
				});
			}
			s_fxQueue.FlushParallel();
			size_t deadTotal = 0;
			for (uint32_t j = 0; j < jobCount; ++j)
				deadTotal += s_deadBuckets[j].size();
			outDead.reserve(deadTotal);
			for (uint32_t j = 0; j < jobCount; ++j)
			{
				if (!s_deadBuckets[j].empty())
					outDead.insert(outDead.end(), s_deadBuckets[j].begin(), s_deadBuckets[j].end());
			}
			return;
		}
#endif
		for (CEffectInstance* p : list)
		{
			if (!p)
				continue;
			FxApplySim(p, mode);
			if (!p->isAlive())
				outDead.push_back(p);
		}
	}

	// Same as FxParallelSimList but every item carries its own SAFE mode
	// (kFxSimFollower / kFxSimTransformOnly). Lets all share-group followers and
	// all transform-only uniques run in ONE worker join per frame instead of two
	// joins per share group (each FlushParallel is a full wake/sleep round-trip).
	void FxParallelSimSafeMixed(std::vector<CEffectInstance*>& list,
		const std::vector<unsigned char>& modes,
		std::vector<CEffectInstance*>& outDead)
	{
		outDead.clear();
		const uint32_t n = (uint32_t)list.size();
		if (n == 0 || modes.size() != list.size())
			return;
#if defined(ENABLE_FX_PARALLEL_UPDATE) && ENABLE_FX_PARALLEL_UPDATE \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM \
	&& PERF_JOB_WORKERS()
		if (n >= 32)
		{
			static std::vector<unsigned char> s_dead;
			s_dead.assign(n, 0);
			CPerfJobQueue& q = FxJobQueue();
			const uint32_t helpers = q.GetWorkerCount() + 1;
			uint32_t grain = (n + helpers * 2 - 1) / (helpers * 2);
			if (grain < 8)
				grain = 8;
			const uint32_t jobCount = (n + grain - 1) / grain;
			CEffectInstance** pp = list.data();
			const unsigned char* pm = modes.data();
			unsigned char* pd = s_dead.data();
			q.Clear();
			for (uint32_t j = 0; j < jobCount; ++j)
			{
				const uint32_t begin = j * grain;
				const uint32_t end = (std::min)(begin + grain, n);
				q.Enqueue([pp, pm, pd, begin, end]()
				{
					for (uint32_t i = begin; i < end; ++i)
					{
						CEffectInstance* p = pp[i];
						if (!p)
							continue;
						FxApplySim(p, (EFxSimMode)pm[i]);
						pd[i] = p->isAlive() ? 0 : 1;
					}
				});
			}
			q.FlushParallel();
			for (uint32_t i = 0; i < n; ++i)
				if (pd[i])
					outDead.push_back(pp[i]);
			return;
		}
#endif
		for (uint32_t i = 0; i < n; ++i)
		{
			CEffectInstance* p = list[i];
			if (!p)
				continue;
			FxApplySim(p, (EFxSimMode)modes[i]);
			if (!p->isAlive())
				outDead.push_back(p);
		}
	}
}

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
void CEffectManager::ResetOriginsEffectClock()
{
	gs_fAttachedEffectAccum = 0.0f;
}
#endif

static float __EffectDistanceSqFromCamera(const Vector3& v3Pos)
{
	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCamera)
		return 0.0f;

	const Vector3& c_rv3Eye = pCamera->GetEye();
	const float dx = v3Pos.x - c_rv3Eye.x;
	const float dy = v3Pos.y - c_rv3Eye.y;
	const float dz = v3Pos.z - c_rv3Eye.z;
	return dx * dx + dy * dy + dz * dz;
}

static bool __EffectIsWellBehindCamera(const Vector3& v3Pos)
{
#ifndef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
	(void)v3Pos;
	return false;
#else
	return CameraColorCull_PointNotVisible(v3Pos, 100.0f);
#endif
}

static bool __EffectInstanceWellBehind(CEffectInstance* pInst)
{
	if (!pInst)
		return false;
	Vector3 v3Center;
	float fRadius = 0.0f;
	if (!pInst->GetBoundingSphere(v3Center, fRadius))
		return false;
	if (fRadius < 40.0f)
		fRadius = 40.0f;
	if (CameraColorCull_SphereNotVisible(v3Center, fRadius))
		return true;

	// Eye-plane test above only rejects FX behind the camera. In crowds most
	// attached FX (armor/weapon glow, aura, empire flag) are off the screen
	// sides yet were still simulated + batched every frame (~7 ms CPU @ 644
	// actors). Same gate remote PCs already use for Deform (ViewVolumeTestEffects).
	if (!CEffectManager::IsAttachedFrustumCull() || !pInst->IsAttachedEffect())
		return false;
	const Vector3d kCenter(v3Center.x, v3Center.y, v3Center.z);
	return Frustum::Instance().ViewVolumeTestEffects(kCenter, fRadius + EFFECT_ATTACHED_FRUSTUM_PAD) == VS_OUTSIDE;
}

// v133 Hi-Z occlusion (main camera pass only): world / attached FX completely
// behind hills or buildings in the last frames are not drawn (simulation keeps
// running, so they reappear in the right state). MSE bounds are often 0 or too
// small (auras, wings) -> generous sphere.
static bool __EffectInstanceOccluded(CEffectInstance* pInst)
{
	if (!pInst || !SHADERMANAGER.IsInitialized() || !SHADERMANAGER.IsOcclusionPassActive())
		return false;
	Vector3 v3Center;
	float fRadius = 0.0f;
	if (!pInst->GetBoundingSphere(v3Center, fRadius))
		return false;
	fRadius = (std::max)(fRadius * 1.5f, 250.0f);
	return SHADERMANAGER.IsOccludedCached(pInst, v3Center.x, v3Center.y, v3Center.z, fRadius);
}

// Costume/wiki/shop RT parks models at world origin. Their attached FX must still
// Update (not world-camera-culled) and must NOT draw in the world pass — RT draws
// them via RenderAllAttachingEffectWiki / RenderOneWiki.
static bool __IsPreviewOwnedAttachedEffect(CEffectInstance* pInst)
{
	if (!pInst || !pInst->IsAttachedEffect())
		return false;
	if (pInst->IsIgnoreFrustum())
		return true;
#ifdef ENABLE_WIKI
	if (pInst->IsWikiIgnoreFrustum())
		return true;
#endif
	return false;
}

#ifdef ENABLE_EFFECT_RENDER_CAP
static int GetMaxEffectsRenderedPerFrame()
{
	if (RenderProfileBypassGameOptimizations())
		return 0x7fffffff;
#ifdef ENABLE_OVERLOAD_PROTECTION
	return OVERLOAD_PROTECT.GetMaxEffects();
#else
	return 150;
#endif
}
// Balanced ceilings — 420/320 stuttered at ~50 metins; nearest+metin-bias keeps smoke.
static const int MAX_EFFECTS_RENDERED_PER_FRAME = 220;
static const int MAX_ACTIVE_EFFECT_INSTANCES = 400;
static const int MAX_EFFECT_UPDATES_PER_FRAME = 180;
static const float EFFECT_UPDATE_SKIP_DIST = 12000.0f;
static const float EFFECT_UPDATE_SKIP_DIST_SQ = EFFECT_UPDATE_SKIP_DIST * EFFECT_UPDATE_SKIP_DIST;

static bool __CanSpawnMoreEffects(int iActiveCount)
{
	return iActiveCount < MAX_ACTIVE_EFFECT_INSTANCES;
}
#endif

#ifdef ENABLE_FIX_MOBS_LAG
static DWORD s_dwCombatFxFrame = 0;
static int s_iCombatFxCount = 0;

static float __AdjustEffectScaleByDistance(const Vector3& v3Pos, float fParticleScale)
{
	const float fDistSq = __EffectDistanceSqFromCamera(v3Pos);
	if (fDistSq > 4500.0f * 4500.0f)
		return fParticleScale * 0.35f;
	if (fDistSq > 2500.0f * 2500.0f)
		return fParticleScale * 0.6f;
	return fParticleScale;
}

bool CEffectManager::AcquireCombatEffectSpawn(const Vector3& v3Pos, bool bHighPriority, float* pfScale)
{
	const DWORD dwFrame = ELTimer_GetFrameMSec();
	if (s_dwCombatFxFrame != dwFrame)
	{
		s_dwCombatFxFrame = dwFrame;
		s_iCombatFxCount = 0;
	}

	const float fDistSq = __EffectDistanceSqFromCamera(v3Pos);
	const float CLOSE_DIST_SQ = 2500.0f * 2500.0f;
	const float MID_DIST_SQ = 4500.0f * 4500.0f;

	if (pfScale)
	{
		if (fDistSq <= CLOSE_DIST_SQ)
				*pfScale = 1.0f;
		else if (fDistSq <= MID_DIST_SQ)
			*pfScale = 0.6f;
		else
			*pfScale = 0.35f;
	}

	// Hit/spawn combat one-shots — keep a few near the camera, drop the rest.
	// Unlimited stacks of hit MSE + blood dropped packs to 2–3 FPS.
	static const int GLOBAL_COMBAT_FX_MAX = 6;

	if (s_iCombatFxCount >= GLOBAL_COMBAT_FX_MAX)
		return false;

	if (bHighPriority)
	{
		if (s_iCombatFxCount >= 3)
			return false;
	}
	else
	{
		if (fDistSq > MID_DIST_SQ)
			return false;

		if (s_iCombatFxCount >= 2)
			return false;
	}

	++s_iCombatFxCount;
	return true;
}
#endif

void CEffectManager::GetInfo(std::string* pstInfo)
{
	char szInfo[256];

	sprintf(szInfo, "Effect: Inst - ED %u, EI %u Pool - PSI %u, MI %u, LI %u, PI %u, EI %u, ED %u, PSD %u, EM %u, LD %u",
		(unsigned)m_kEftDataMap.size(),
		(unsigned)m_kEftInstMap.size(),
		(unsigned)CParticleSystemInstance::ms_kPool.GetCapacity(),
		(unsigned)CEffectMeshInstance::ms_kPool.GetCapacity(),
		(unsigned)CLightInstance::ms_kPool.GetCapacity(),
		(unsigned)CParticleInstance::ms_kPool.GetCapacity(),
		//CRayParticleInstance::ms_kPool.GetCapacity(),
		(unsigned)CEffectInstance::ms_kPool.GetCapacity(),
		(unsigned)CEffectData::ms_kPool.GetCapacity(),
		(unsigned)CParticleSystemData::ms_kPool.GetCapacity(),
		(unsigned)CEffectMeshScript::ms_kPool.GetCapacity(),
		(unsigned)CLightData::ms_kPool.GetCapacity()
	);
	pstInfo->append(szInfo);
}

bool CEffectManager::IsAliveEffect(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator f = m_kEftInstMap.find(dwInstanceIndex);
	if (m_kEftInstMap.end()==f)
		return false;

	return f->second->isAlive() ? true : false;
}

#ifdef __ENABLE_STEALTH_FIX__
void CEffectManager::ApplyAlwaysHidden()
{
	if (!m_pSelectedEffectInstance)
		return;
	m_pSelectedEffectInstance->ApplyAlwaysHidden();
}

void CEffectManager::ReleaseAlwaysHidden()
{
	if (!m_pSelectedEffectInstance)
		return;
	m_pSelectedEffectInstance->ReleaseAlwaysHidden();
}
#endif

int CEffectManager::CreateEffectWithScale(DWORD dwID, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale)
{
#ifdef ENABLE_FIX_MOBS_LAG
	fParticleScale = __AdjustEffectScaleByDistance(c_rv3Position, fParticleScale);
#endif

	int iInstanceIndex = GetEmptyIndex();

	CreateEffectInstanceWithScale(iInstanceIndex, dwID, fParticleScale);
	if (!SelectEffectInstance(iInstanceIndex))
		return 0;

	Matrix mat;
	MatrixRotationYawPitchRoll(&mat, ToRadian(c_rv3Rotation.x), ToRadian(c_rv3Rotation.y), ToRadian(c_rv3Rotation.z));
	mat._41 = c_rv3Position.x;
	mat._42 = c_rv3Position.y;
	mat._43 = c_rv3Position.z;
	SetEffectInstanceGlobalMatrix(mat);

	return iInstanceIndex;
}

void CEffectManager::CreateEffectInstanceWithScale(DWORD dwInstanceIndex, DWORD dwID, float fParticleScale, const Vector3* c_pv3MeshScale, bool bAttachedEffect)
{
	if (!dwID)
		return;

#ifdef ENABLE_EFFECT_RENDER_CAP
	if (!bAttachedEffect && !__CanSpawnMoreEffects((int)m_kEftInstMap.size()))
		return;
#endif

	CEffectData* pEffect;
	if (!GetEffectData(dwID, &pEffect))
	{
		Tracef("CEffectManager::CreateEffectInstance - NO DATA :%d\n", dwID);
		return;
	}

	CEffectInstance* pEffectInstance = CEffectInstance::New();
	pEffectInstance->SetParticleScale(fParticleScale);
	if (c_pv3MeshScale)
		pEffectInstance->SetMeshScale(*c_pv3MeshScale);
	pEffectInstance->SetEffectDataPointer(pEffect);
	pEffectInstance->SetAttachedEffect(bAttachedEffect);
#if ENABLE_ATTACHED_FX_SIM_SHARE
	pEffectInstance->SetEffectDataCRC(dwID);
#endif

	m_kEftInstMap.insert(TEffectInstanceMap::value_type(dwInstanceIndex, pEffectInstance));
}

void CEffectManager::BeginUpdateFrame()
{
	const DWORD dwFrame = DX::StepTimer::Instance().GetFrameCount();
	if (m_dwUpdateFrameId == dwFrame)
		return;

	m_dwUpdateFrameMs = ELTimer_GetFrameMSec();
	m_dwUpdateFrameId = dwFrame;
	m_bEffectsUpdatedThisFrame = false;

	const float fLogicStep = 1.0f / GAME_LOGIC_FPS;

	float fRealElapsed = CTimer::Instance().GetElapsedSecond();
	// Never invent 1/60 when dt==0 — at unlimited FPS that spun select/armor FX ~N/60x.
	if (fRealElapsed < 0.0f)
		fRealElapsed = 0.0f;

	// Do NOT hard-clamp to 1/60 every frame — at 30fps that halves world FX / feels like "replay".
	// Only clamp hitch spikes; allow up to 3 logic steps of catch-up.
	m_fFrameUpdateElapsed = fRealElapsed;
	const float fMaxWorldStep = fLogicStep * 3.0f;
	if (m_fFrameUpdateElapsed > fMaxWorldStep)
		m_fFrameUpdateElapsed = fMaxWorldStep;

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	// Attached MSE/MDE are authored for 60 logic ticks/s — not per render frame.
	m_fAttachedEffectUpdateElapsed = 0.0f;
	gs_fAttachedEffectAccum += fRealElapsed;

	const float fMaxAccum = fLogicStep * static_cast<float>(kMaxAttachedLogicStepsPerFrame);
	if (gs_fAttachedEffectAccum > fMaxAccum)
		gs_fAttachedEffectAccum = fMaxAccum;

	int iAttachedSteps = 0;
	while (gs_fAttachedEffectAccum >= fLogicStep && iAttachedSteps < kMaxAttachedLogicStepsPerFrame)
	{
		gs_fAttachedEffectAccum -= fLogicStep;
		m_fAttachedEffectUpdateElapsed += fLogicStep;
		++iAttachedSteps;
	}
#endif
}

// Single pass over m_kEftInstMap: clears sim-donor links to any dead effect and
// deletes/erases the dead ones. Pointers are only compared, never dereferenced,
// after Delete, so order inside the pass does not matter.
void CEffectManager::__EraseDeadEffectsBatch(std::vector<CEffectInstance*>& rkDead)
{
	if (rkDead.empty())
		return;

	static std::unordered_set<CEffectInstance*> s_deadSet;
	s_deadSet.clear();
	for (CEffectInstance* p : rkDead)
		if (p && !p->isAlive())
			s_deadSet.insert(p);
	rkDead.clear();
	if (s_deadSet.empty())
		return;

	for (auto itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end(); )
	{
		CEffectInstance* p = itor->second;
		if (p && s_deadSet.find(p) != s_deadSet.end())
		{
			p->ClearSimDonor();
			CEffectInstance::Delete(p);
			itor = m_kEftInstMap.erase(itor);
			continue;
		}
		if (p)
		{
			CEffectInstance* pDonor = p->GetSimDonor();
			if (pDonor && s_deadSet.find(pDonor) != s_deadSet.end())
				p->ClearSimDonor();
		}
		++itor;
	}
	s_deadSet.clear();
}

void CEffectManager::Update()
{
	BeginUpdateFrame();

	if (m_bEffectsUpdatedThisFrame)
		return;

	m_bEffectsUpdatedThisFrame = true;

#ifdef ENABLE_EFFECT_RENDER_CAP
	static DWORD s_dwEffectUpdateFrame = 0;
	++s_dwEffectUpdateFrame;
	int iFarUpdateCount = 0;

	{
		PROFILE_SCOPE(PROF_UPD_EFFECTS_ATTACHED_UPD);
		// Nearest-N attached Update. Metin/smoke get distance bias so smoke stays
		// when mob weapon FX flood the farm — without updating 200+ every frame.
		static std::vector<std::pair<float, CEffectInstance*> > s_attachedByDist;
		s_attachedByDist.clear();
		s_attachedByDist.reserve(m_kEftInstMap.size());

#ifndef CROWD_ATTACHED_FX_METIN_BIAS
#define CROWD_ATTACHED_FX_METIN_BIAS 0.25f
#endif
		// v71: same per-pointer cache as the render path (was uncached here).
		static std::unordered_map<const char*, bool> s_metinKeepUpdCache;
		if (s_metinKeepUpdCache.size() > 8192)
			s_metinKeepUpdCache.clear();
		auto isMetinKeepPath = [](CEffectInstance* p) -> bool
		{
			const char* path = p ? p->GetEffectFileName() : nullptr;
			if (!path || !path[0] || path[0] == '(')
				return false;
			auto itC = s_metinKeepUpdCache.find(path);
			if (itC != s_metinKeepUpdCache.end())
				return itC->second;
			char lower[512];
			size_t n = 0;
			for (; path[n] && n + 1 < sizeof(lower); ++n)
			{
				const char c = path[n];
				lower[n] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
			}
			lower[n] = 0;
			const bool b = strstr(lower, "metin") || strstr(lower, "ore_stone") || strstr(lower, "smoke");
			s_metinKeepUpdCache[path] = b;
			return b;
		};

#ifndef CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST
#define CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST 1200.0f
#endif
		const float nearAlwaysDistSq = CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST * CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST;

		for (auto& entry : m_kEftInstMap)
		{
			CEffectInstance* pEffectInstance = entry.second;
			if (!pEffectInstance->IsAttachedEffect())
				continue;

			// RT/wiki FX: bone matrices + Update are owned by the preview path
			// (CActorInstance::UpdateAttachingInstances when SkipLod). World camera
			// would cull origin-parked FX; world Render must not draw them either.
			if (__IsPreviewOwnedAttachedEffect(pEffectInstance))
				continue;

			if (__EffectInstanceWellBehind(pEffectInstance))
				continue;
			Vector3 v3Center;
			float fRadius = 0.0f;
			pEffectInstance->GetBoundingSphere(v3Center, fRadius);
			const float realDistSq = __EffectDistanceSqFromCamera(v3Center);
			float distKey = realDistSq;
			// Near camera (player hit/fly FX): NEVER apply metin bias — otherwise 50
			// stone smokes starve Update and hit flares freeze forever on the PC.
			if (realDistSq <= nearAlwaysDistSq)
				distKey = realDistSq * 0.08f;
			else if (isMetinKeepPath(pEffectInstance))
				distKey = realDistSq * CROWD_ATTACHED_FX_METIN_BIAS;
			s_attachedByDist.push_back(std::make_pair(distKey, pEffectInstance));
		}

		int maxAttachedUpdate = GetMaxEffectsRenderedPerFrame();
#ifndef CROWD_ATTACHED_FX_UPDATE_CAP
#define CROWD_ATTACHED_FX_UPDATE_CAP 112
#endif
#ifndef CROWD_ATTACHED_FX_ENTITY_GATE
#define CROWD_ATTACHED_FX_ENTITY_GATE 160
#endif
		// Soft cap once packs get dense — always (not only overload L≥1).
		// FULL STRESS: ~1600 attached live; nearest UPDATE_CAP still sims near auras.
		if ((int)m_kEftInstMap.size() >= CROWD_ATTACHED_FX_ENTITY_GATE
			&& maxAttachedUpdate > CROWD_ATTACHED_FX_UPDATE_CAP)
			maxAttachedUpdate = CROWD_ATTACHED_FX_UPDATE_CAP;
#ifdef ENABLE_OVERLOAD_PROTECTION
		if (OVERLOAD_PROTECT.GetLevel() >= 1
			&& maxAttachedUpdate > CROWD_ATTACHED_FX_UPDATE_CAP)
			maxAttachedUpdate = CROWD_ATTACHED_FX_UPDATE_CAP;
#endif
		if (s_attachedByDist.size() > static_cast<size_t>(maxAttachedUpdate))
		{
			std::nth_element(s_attachedByDist.begin(),
				s_attachedByDist.begin() + maxAttachedUpdate,
				s_attachedByDist.end(),
				[](const std::pair<float, CEffectInstance*>& a, const std::pair<float, CEffectInstance*>& b)
				{
					return a.first < b.first;
				});
		}

		const size_t updateCount = (std::min)(s_attachedByDist.size(), static_cast<size_t>(maxAttachedUpdate));
		for (size_t i = 0; i < updateCount; ++i)
		{
			CEffectInstance* pEffectInstance = s_attachedByDist[i].second;
			pEffectInstance->Update();
			if (!pEffectInstance->isAlive())
			{
				for (auto itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end(); ++itor)
				{
					if (itor->second != pEffectInstance)
						continue;
					CEffectInstance::Delete(pEffectInstance);
					m_kEftInstMap.erase(itor);
					break;
				}
			}
		}

		// Beyond UPDATE_CAP: still refresh bone/world matrix every frame.
		// Skipping Transform left hit flares / auras frozen in world space on
		// slower PCs (crowd amortize) — "efectele raman in urma".
		for (size_t i = updateCount; i < s_attachedByDist.size(); ++i)
		{
			CEffectInstance* pEffectInstance = s_attachedByDist[i].second;
			if (pEffectInstance && pEffectInstance->isAlive())
				pEffectInstance->UpdateAsTransformOnly();
		}

		// Starved attached FX: optional. OFF keeps shining/aura drawn with last sim
		// (player-fpslag: efxU was killing FPS; deleting far FX felt like hide/cull).
#if defined(CROWD_ATTACHED_FX_STARVE_DELETE) && CROWD_ATTACHED_FX_STARVE_DELETE
		{
			const float nowSec = CTimer::Instance().GetCurrentSecond();
			static const float kStarveSec = 1.25f;
			for (size_t i = updateCount; i < s_attachedByDist.size(); ++i)
			{
				CEffectInstance* pEffectInstance = s_attachedByDist[i].second;
				const float last = pEffectInstance->GetLastUpdateSecond();
				const bool starved = (last > 0.0f) && ((nowSec - last) > kStarveSec);
				if (!starved && pEffectInstance->isAlive())
					continue;
				for (auto itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end(); ++itor)
				{
					if (itor->second != pEffectInstance)
						continue;
					CEffectInstance::Delete(pEffectInstance);
					m_kEftInstMap.erase(itor);
					break;
				}
			}
		}
#endif
	}

	{
		PROFILE_SCOPE(PROF_UPD_EFFECTS_WORLD_UPD);
		static std::vector<CEffectInstance*> s_worldEffects;
		s_worldEffects.clear();
		s_worldEffects.reserve(m_kEftInstMap.size());

		for (auto& entry : m_kEftInstMap)
		{
			if (!entry.second->IsAttachedEffect())
				s_worldEffects.push_back(entry.second);
		}

		const size_t worldCount = s_worldEffects.size();
		if (worldCount > 0)
		{
			const size_t updateBudget = (worldCount < static_cast<size_t>(MAX_EFFECT_UPDATES_PER_FRAME))
				? worldCount
				: static_cast<size_t>(MAX_EFFECT_UPDATES_PER_FRAME);
			const size_t startIdx = m_dwWorldEffectUpdateOffset % worldCount;

			size_t scanned = 0;
			while (iFarUpdateCount < static_cast<int>(updateBudget) && scanned < worldCount)
			{
				CEffectInstance* pEffectInstance = s_worldEffects[(startIdx + scanned) % worldCount];
				++scanned;

				Vector3 v3Center;
				float fRadius = 0.0f;
				if (pEffectInstance->GetBoundingSphere(v3Center, fRadius))
				{
					const float fDistSq = __EffectDistanceSqFromCamera(v3Center);
					if (fDistSq > EFFECT_UPDATE_SKIP_DIST_SQ && (s_dwEffectUpdateFrame & 1))
						continue;
					if (__EffectIsWellBehindCamera(v3Center) && (s_dwEffectUpdateFrame & 7))
						continue;
				}

				pEffectInstance->Update();
				++iFarUpdateCount;

				if (!pEffectInstance->isAlive())
				{
					for (auto itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end(); ++itor)
					{
						if (itor->second != pEffectInstance)
							continue;

						CEffectInstance::Delete(pEffectInstance);
						m_kEftInstMap.erase(itor);
						break;
					}
				}
			}

			m_dwWorldEffectUpdateOffset = (startIdx + scanned) % worldCount;
		}
	}
#else
	// No EFFECT_RENDER_CAP: update EVERY attached FX every frame (no hide / no starve).
	// Parallel particle sim is the FPS path — pool Alloc/Free + TLS random are MT-safe.
	{
#ifndef MSE_SIM_BUDGET_WORLD
#define MSE_SIM_BUDGET_WORLD 0x7fffffff
#endif
		FXP_TICK();
		FXP_DECL();
		static DWORD s_dwMseSimFrame = 0;
		++s_dwMseSimFrame;
		static std::vector<CEffectInstance*> s_attached;
		static std::vector<CEffectInstance*> s_worldEffects;
		s_attached.clear();
		s_worldEffects.clear();
		s_attached.reserve(m_kEftInstMap.size());
		s_worldEffects.reserve(m_kEftInstMap.size());

		for (auto& entry : m_kEftInstMap)
		{
			CEffectInstance* p = entry.second;
			if (!p)
				continue;
			if (__IsPreviewOwnedAttachedEffect(p))
				continue;
			if (p->IsAttachedEffect())
			{
				if (__EffectInstanceWellBehind(p))
					continue;
				s_attached.push_back(p);
			}
			else
			{
				s_worldEffects.push_back(p);
			}
		}
		FXP_ADD(0, s_attached.size());
		FXP_ADD(1, s_worldEffects.size());
		FXP_MARK(FXP_U_GATHER);

		// Sim update: optional ENABLE_FX_PARALLEL_UPDATE (default OFF). When on,
		// workers only call Update* on disjoint instances; map Delete/erase stays main.
		// History: std::execution::par here raced pools/Transform → heap AV.
#if ENABLE_ATTACHED_FX_SIM_SHARE
		// Identical attached auras: one particle sim (donor), N bone-local renders.
		// PerformanceLib drives min group size + unique-FX amortize stride.
		uint32_t shareMin = (uint32_t)ATTACHED_FX_SIM_SHARE_MIN;
		uint32_t uniqueStride = 1;
		bool wantShare = true;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		CPerfSystem& perfSys = CPerfSystem::Instance();
		if (!perfSys.IsInitialized())
			perfSys.Initialize();
		wantShare = perfSys.WantAttachedFxSimShare();
		shareMin = perfSys.GetAttachedFxSimShareMin();
		if (shareMin < 2)
			shareMin = 2;
		uniqueStride = perfSys.GetAttachedFxUniqueSimStride();
		if (uniqueStride < 1)
			uniqueStride = 1;
		CPerfFxShare* pFxShare = perfSys.FxShare();
#endif

		// Persistent buckets: clearing a std::map every frame freed + re-allocated
		// one vector per share key (U.group ~0.5-1 ms @ 2.5k attached FX).
		// Keep the vectors, only empty them; prune keys unused for ~10 s.
		static std::unordered_map<DWORD, std::vector<CEffectInstance*> > s_simGroups;
		static std::unordered_map<DWORD, DWORD> s_simGroupLastUse;
		{
			static DWORD s_dwPruneFrame = 0;
			if (++s_dwPruneFrame >= 600)
			{
				s_dwPruneFrame = 0;
				for (auto it = s_simGroups.begin(); it != s_simGroups.end();)
				{
					auto itUse = s_simGroupLastUse.find(it->first);
					if (itUse == s_simGroupLastUse.end() || s_dwMseSimFrame - itUse->second > 600)
					{
						if (itUse != s_simGroupLastUse.end())
							s_simGroupLastUse.erase(itUse);
						it = s_simGroups.erase(it);
					}
					else
						++it;
				}
			}
			for (auto& kv : s_simGroups)
				kv.second.clear();
		}
		static DWORD s_dwShareStamp = 0;
		if (++s_dwShareStamp == 0)
			s_dwShareStamp = 1;
		const DWORD dwShareStamp = s_dwShareStamp;

		if (wantShare)
		{
			for (CEffectInstance* p : s_attached)
			{
				if (!p || !p->CanShareAttachedSim())
					continue;
				// New mounts/buffs must full-sim a few frames before joining a share group.
				if (!p->IsSimShareWarmedUp())
					continue;
				const DWORD dwKey = p->GetSimShareKeyCached();
				std::vector<CEffectInstance*>& rGroup = s_simGroups[dwKey];
				if (rGroup.empty())
					s_simGroupLastUse[dwKey] = s_dwMseSimFrame; // once per group, not per FX
				rGroup.push_back(p);
			}
		}

		// Dead attached FX are collected and erased in ONE map pass at the end
		// (old lambda: linear find + full donor scan per dead effect = O(N^2)).
		static std::vector<CEffectInstance*> s_pendingDead;
		s_pendingDead.clear();
		auto eraseDeadAttached = [](CEffectInstance* p) -> bool
		{
			if (!p || p->isAlive())
				return false;
			s_pendingDead.push_back(p);
			return true;
		};

		float fFarSq = 1500.0f * 1500.0f;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		if (CPerfSystem::Instance().IsInitialized())
			fFarSq = CPerfSystem::Instance().GetAttachedFxFarAmortizeDistSq();
#endif
		// Stride must be >1 for amortize; policy may still report 1 on Light maps.
		const uint32_t amortizeStride = (uniqueStride > 1) ? uniqueStride : 0;

		auto shouldAmortizeFar = [&](CEffectInstance* pInst) -> bool
		{
			if (!pInst || amortizeStride == 0 || !pInst->IsSimShareWarmedUp())
				return false;
			if (fFarSq <= 0.0f)
				return false; // never global stride (slow-mo plaza bug)
			Vector3 v3Center;
			float fRadius = 0.0f;
			if (!pInst->GetBoundingSphere(v3Center, fRadius))
				return false;
			// Eye distance includes the player: the camera sits 2–4k behind the
			// target, so crit/penetrate on the hand were "far" and only simulated
			// every 2nd–4th frame (crowd Extreme). That is the 2–3 fps replay.
			// Keep full rate for anything near the character the camera looks at.
			CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
			if (pCam)
			{
				const Vector3& tgt = pCam->GetTarget();
				const float tx = v3Center.x - tgt.x;
				const float ty = v3Center.y - tgt.y;
				const float tz = v3Center.z - tgt.z;
				if (tx * tx + ty * ty + tz * tz < (2500.0f * 2500.0f))
					return false;
			}
			if (__EffectDistanceSqFromCamera(v3Center) < fFarSq)
				return false;
			return (((DWORD)(uintptr_t)pInst + m_dwUpdateFrameId) % amortizeStride) != 0;
		};

		FXP_MARK(FXP_U_GROUP);
		// All safe-mode work (followers, far followers, far uniques) is collected
		// and simulated in ONE worker join after the serial donor pass.
		static std::vector<CEffectInstance*> s_safeSim;
		static std::vector<unsigned char> s_safeMode;
		s_safeSim.clear();
		s_safeMode.clear();
		for (auto& kv : s_simGroups)
		{
			std::vector<CEffectInstance*>& members = kv.second;
			if (members.size() < (size_t)shareMin)
				continue;
			FXP_ADD(2, 1);

			CEffectInstance* donor = members[0];
			donor->ClearSimDonor();
			donor->Update();
			donor->SetShareStamp(dwShareStamp);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
			if (pFxShare)
				pFxShare->NoteDonor();
#endif
			if (eraseDeadAttached(donor))
			{
				for (CEffectInstance* f : members)
				{
					if (f == donor)
						continue;
					f->ClearSimDonor();
				}
				continue;
			}

			for (CEffectInstance* f : members)
			{
				if (f == donor)
					continue;
				f->SetSimDonor(donor);
				f->SetShareStamp(dwShareStamp);
				if (shouldAmortizeFar(f))
				{
					s_safeSim.push_back(f);
					s_safeMode.push_back((unsigned char)kFxSimTransformOnly);
					FXP_ADD(4, 1);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
					if (pFxShare)
						pFxShare->NoteAmortizedSkip();
#endif
				}
				else
				{
					s_safeSim.push_back(f);
					s_safeMode.push_back((unsigned char)kFxSimFollower);
					FXP_ADD(3, 1);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
					if (pFxShare)
						pFxShare->NoteFollower();
#endif
				}
			}
		}

		{
			static std::vector<CEffectInstance*> s_uniqueFull;
			static std::vector<CEffectInstance*> s_uniqueXform;
			s_uniqueFull.clear();
			s_uniqueXform.clear();
			for (CEffectInstance* p : s_attached)
			{
				if (!p || p->GetShareStamp() == dwShareStamp)
					continue;
				p->ClearSimDonor();
				if (shouldAmortizeFar(p))
				{
					s_uniqueXform.push_back(p);
					s_safeSim.push_back(p);
					s_safeMode.push_back((unsigned char)kFxSimTransformOnly);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
					if (pFxShare)
						pFxShare->NoteAmortizedSkip();
#endif
				}
				else
				{
					s_uniqueFull.push_back(p);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
					if (pFxShare)
						pFxShare->NoteFullSim();
#endif
				}
			}
			static std::vector<CEffectInstance*> s_deadUnique;
			FXP_ADD(5, s_uniqueFull.size());
			FXP_ADD(6, s_uniqueXform.size());
			FXP_MARK(FXP_U_UNIQUE_SPLIT);
			// Followers + far followers + far uniques: one join (was 2 per share group + 1).
			{
				static std::vector<CEffectInstance*> s_deadSafe;
				FxParallelSimSafeMixed(s_safeSim, s_safeMode, s_deadSafe);
				for (CEffectInstance* pDead : s_deadSafe)
					eraseDeadAttached(pDead);
			}
			FXP_MARK(FXP_U_SHARE);
			FxParallelSimList(s_uniqueFull, s_deadUnique, kFxSimFullMT);
			for (CEffectInstance* pDead : s_deadUnique)
				eraseDeadAttached(pDead);
			FXP_MARK(FXP_U_UNIQUE_FULL);
			FXP_MARK(FXP_U_UNIQUE_XFORM);
		}
		__EraseDeadEffectsBatch(s_pendingDead);
		FXP_MARK(FXP_U_ERASE);
#else
		{
			static std::vector<CEffectInstance*> s_deadAttached;
			FxParallelSimList(s_attached, s_deadAttached, kFxSimFull);
			__EraseDeadEffectsBatch(s_deadAttached);
		}
#endif

		const size_t worldCount = s_worldEffects.size();
		if (worldCount > 0)
		{
			const size_t worldBudget = (worldCount < static_cast<size_t>(MSE_SIM_BUDGET_WORLD))
				? worldCount
				: static_cast<size_t>(MSE_SIM_BUDGET_WORLD);
			if (worldBudget >= worldCount)
			{
				static std::vector<CEffectInstance*> s_deadWorld;
				FxParallelSimList(s_worldEffects, s_deadWorld, kFxSimFull);
				__EraseDeadEffectsBatch(s_deadWorld);
			}
			else
			{
				const size_t startIdx = (size_t)(s_dwMseSimFrame) % worldCount;
				size_t updated = 0;
				size_t scanned = 0;
				while (updated < worldBudget && scanned < worldCount)
				{
					CEffectInstance* p = s_worldEffects[(startIdx + scanned) % worldCount];
					++scanned;
					Vector3 v3Center;
					float fRadius = 0.0f;
					if (p->GetBoundingSphere(v3Center, fRadius))
					{
						const float fDistSq = __EffectDistanceSqFromCamera(v3Center);
						if (fDistSq > (12000.0f * 12000.0f) && (s_dwMseSimFrame & 1))
							continue;
						if (__EffectIsWellBehindCamera(v3Center) && (s_dwMseSimFrame & 7))
							continue;
					}
					p->Update();
					++updated;
					if (!p->isAlive())
					{
						for (auto itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end(); ++itor)
						{
							if (itor->second != p)
								continue;
							CEffectInstance::Delete(p);
							m_kEftInstMap.erase(itor);
							break;
						}
					}
				}
			}
		}
		FXP_MARK(FXP_U_WORLD);
	}
#endif
}

struct CEffectManager_LessEffectInstancePtrRenderOrder
{
	bool operator() (CEffectInstance* pkLeft, CEffectInstance* pkRight)
	{
		return pkLeft->LessRenderOrder(pkRight);
	}
};

struct CEffectManager_FEffectInstanceRender
{
	inline void operator () (CEffectInstance * pkEftInst)
	{
		pkEftInst->Render();
	}
};

void CEffectManager::Render()
{
	FXP_DECL();
	CEffectInstance::ResetRenderingEffectCount();

	// Character pass wrote depth. Effects must Z-test (no Z-write) or aura/refine
	// punches through the body when DEPTHENABLE was left FALSE by UI/FlyTrace.
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		// Metin MODULATE/ADD leaves vParticleColor as monster tint (often green).
		// Reset before any effect draw so leftover CB tint cannot bleed into FX.
		SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
		SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
		SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
		SHADERMANAGER.CommitRenderState();
		SHADERMANAGER.ResetParticleBatcher();
		SHADERMANAGER.SetParticleBatchingActive(true);
		SHADERMANAGER.ResetParticleBatchStats();
	}
	const bool bOldBatch = CEffectInstance::ms_bBatchRenderState;
	CEffectInstance::ms_bBatchRenderState = true;

	STATEMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	STATEMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
    STATEMANAGER.SetTexture(0, NULL);
    STATEMANAGER.SetTexture(1, NULL);

#ifdef ENABLE_EFFECT_RENDER_CAP
	int iRenderedCount = 0;

	auto renderAttached = [&]()
	{
		PROFILE_SCOPE(PROF_RENDER_EFFECTS_ATTACHED_RND);
		static std::vector<std::pair<float, CEffectInstance*> > s_kVct_pkAttachedEftInst;
		s_kVct_pkAttachedEftInst.clear();
		s_kVct_pkAttachedEftInst.reserve(m_kEftInstMap.size());

		// Path classification cached per file-name pointer (one string per effect
		// data): was lowercase-copy + 3x strstr for EVERY attached FX EVERY frame.
		static std::unordered_map<const char*, bool> s_metinKeepPathCache;
		if (s_metinKeepPathCache.size() > 8192)
			s_metinKeepPathCache.clear();
		auto isMetinKeepPathRnd = [](CEffectInstance* p) -> bool
		{
			const char* path = p ? p->GetEffectFileName() : nullptr;
			if (!path || !path[0] || path[0] == '(')
				return false;
			auto itCache = s_metinKeepPathCache.find(path);
			if (itCache != s_metinKeepPathCache.end())
				return itCache->second;
			char lower[512];
			size_t n = 0;
			for (; path[n] && n + 1 < sizeof(lower); ++n)
			{
				const char c = path[n];
				lower[n] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
			}
			lower[n] = 0;
			const bool bKeep = strstr(lower, "metin") || strstr(lower, "ore_stone") || strstr(lower, "smoke");
			s_metinKeepPathCache[path] = bKeep;
			return bKeep;
		};
#ifndef CROWD_ATTACHED_FX_METIN_BIAS
#define CROWD_ATTACHED_FX_METIN_BIAS 0.25f
#endif
#ifndef CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST
#define CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST 1200.0f
#endif
		const float nearAlwaysDistSqRnd = CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST * CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST;
		for (auto& entry : m_kEftInstMap)
		{
			CEffectInstance* pEffectInstance = entry.second;
			if (!pEffectInstance->IsAttachedEffect())
				continue;
			Vector3 v3Center;
			float fRadius = 0.0f;
			pEffectInstance->GetBoundingSphere(v3Center, fRadius);
			const float realDistSq = __EffectDistanceSqFromCamera(v3Center);
			float distKey = realDistSq;
			if (realDistSq <= nearAlwaysDistSqRnd)
				distKey = realDistSq * 0.08f;
			else if (isMetinKeepPathRnd(pEffectInstance))
				distKey = realDistSq * CROWD_ATTACHED_FX_METIN_BIAS;
			s_kVct_pkAttachedEftInst.push_back(std::make_pair(distKey, pEffectInstance));
		}

		int maxAttachedEffects = GetMaxEffectsRenderedPerFrame();
#ifdef ENABLE_OVERLOAD_PROTECTION
		// Level 2+: keep nearby metin smoke via sort bias; hard ceiling stops stutter.
		if (OVERLOAD_PROTECT.GetLevel() >= 2 && maxAttachedEffects > 160)
			maxAttachedEffects = 160;
#endif
		if (s_kVct_pkAttachedEftInst.size() > static_cast<size_t>(maxAttachedEffects))
		{
			std::sort(s_kVct_pkAttachedEftInst.begin(), s_kVct_pkAttachedEftInst.end(),
				[](const std::pair<float, CEffectInstance*>& pkLeft, const std::pair<float, CEffectInstance*>& pkRight)
				{
					return pkLeft.first < pkRight.first;
				});
		}

		int iAttachedRenderedCount = 0;
		for (const auto& attachedEffect : s_kVct_pkAttachedEftInst)
		{
			if (iAttachedRenderedCount >= maxAttachedEffects)
				break;
			// Drawn into UI render-targets via RenderOneWiki — skip world pass.
			if (__IsPreviewOwnedAttachedEffect(attachedEffect.second))
				continue;
			if (__EffectInstanceWellBehind(attachedEffect.second) || __EffectInstanceOccluded(attachedEffect.second))
				continue;
			// Budget starve: Update skipped but Render used last particle world
			// positions → auras/trails frozen on the map. Never draw stale sim.
			if (!attachedEffect.second->IsSimulatedThisUpdateFrame())
				continue;
			attachedEffect.second->Render();
			++iAttachedRenderedCount;
		}
		// Shared budget: world FX fill only the remaining slots (was 2× independent caps).
		iRenderedCount = iAttachedRenderedCount;

#ifdef ENABLE_OVERLOAD_PROTECTION
		if (!RenderProfileBypassGameOptimizations() &&
			s_kVct_pkAttachedEftInst.size() > static_cast<size_t>(iAttachedRenderedCount))
			OVERLOAD_PROTECT.OnSkippedEffect(static_cast<unsigned>(s_kVct_pkAttachedEftInst.size() - iAttachedRenderedCount));
#endif
	};

	auto renderWorldCapped = [&]()
	{
		PROFILE_SCOPE(PROF_RENDER_EFFECTS_WORLD_RND);
		const int iAttachedAlready = iRenderedCount;

		if (m_isDisableSortRendering)
		{
			for (auto& entry : m_kEftInstMap)
			{
				CEffectInstance* pEffectInstance = entry.second;
				if (pEffectInstance->IsAttachedEffect())
					continue;
				if (__EffectInstanceWellBehind(pEffectInstance) || __EffectInstanceOccluded(pEffectInstance))
					continue;
				if (iRenderedCount >= GetMaxEffectsRenderedPerFrame())
					break;
				pEffectInstance->Render();
				++iRenderedCount;
			}
#ifdef ENABLE_OVERLOAD_PROTECTION
			if (!RenderProfileBypassGameOptimizations())
			{
				int worldCount = 0;
				for (auto& entry : m_kEftInstMap)
					if (!entry.second->IsAttachedEffect())
						++worldCount;
				const int worldRendered = iRenderedCount - iAttachedAlready;
				if (worldCount > worldRendered)
					OVERLOAD_PROTECT.OnSkippedEffect(static_cast<unsigned>(worldCount - worldRendered));
			}
#endif
			return;
		}

		static std::vector<CEffectInstance*> s_kVct_pkEftInstSort;
		s_kVct_pkEftInstSort.clear();
		s_kVct_pkEftInstSort.reserve(m_kEftInstMap.size());

		for (auto& entry : m_kEftInstMap)
		{
			if (!entry.second->IsAttachedEffect())
				s_kVct_pkEftInstSort.push_back(entry.second);
		}

		if (s_kVct_pkEftInstSort.size() >= 64)
			std::sort(std::execution::par, s_kVct_pkEftInstSort.begin(), s_kVct_pkEftInstSort.end(),
				[](CEffectInstance* pkLeft, CEffectInstance* pkRight)
				{
					return pkLeft->LessRenderOrder(pkRight);
				});
		else
			std::sort(s_kVct_pkEftInstSort.begin(), s_kVct_pkEftInstSort.end(),
				[](CEffectInstance* pkLeft, CEffectInstance* pkRight)
				{
					return pkLeft->LessRenderOrder(pkRight);
				});

		for (CEffectInstance* pEffectInstance : s_kVct_pkEftInstSort)
		{
			if (iRenderedCount >= GetMaxEffectsRenderedPerFrame())
				break;
			if (__EffectInstanceWellBehind(pEffectInstance) || __EffectInstanceOccluded(pEffectInstance))
				continue;
			pEffectInstance->Render();
			++iRenderedCount;
		}
#ifdef ENABLE_OVERLOAD_PROTECTION
		{
			const int worldRendered = iRenderedCount - iAttachedAlready;
			if (!RenderProfileBypassGameOptimizations() &&
				s_kVct_pkEftInstSort.size() > static_cast<size_t>(worldRendered))
				OVERLOAD_PROTECT.OnSkippedEffect(static_cast<unsigned>(s_kVct_pkEftInstSort.size() - worldRendered));
		}
#endif
	};

	renderAttached();
	renderWorldCapped();
#else
	{
		PROFILE_SCOPE(PROF_RENDER_EFFECTS_WORLD_RND);
		static std::vector<CEffectInstance*> s_kVct_pkEftInstDraw;
		s_kVct_pkEftInstDraw.clear();
		s_kVct_pkEftInstDraw.reserve(m_kEftInstMap.size());
		if (m_isDisableSortRendering)
		{
			for (auto itor = m_kEftInstMap.begin(); itor != m_kEftInstMap.end();)
			{
				if (!__EffectInstanceWellBehind(itor->second) && !__EffectInstanceOccluded(itor->second))
					s_kVct_pkEftInstDraw.push_back(itor->second);
				++itor;
			}
			FXP_MARK(FXP_R_COLLECT);
			FxRenderBatchedList(s_kVct_pkEftInstDraw);
			FXP_RESET();
		}
		else
		{
			static std::vector<CEffectInstance*> s_kVct_pkEftInstSort;
			s_kVct_pkEftInstSort.reserve(m_kEftInstMap.size());
			s_kVct_pkEftInstSort.clear();

			for (auto &i : m_kEftInstMap)
				s_kVct_pkEftInstSort.push_back(i.second);

			// Serial sort: the key is one pointer compare, ~1k items sort in a few
			// microseconds; std::execution::par paid a PPL hand-off every frame.
			std::sort(s_kVct_pkEftInstSort.begin(), s_kVct_pkEftInstSort.end(),
				[](CEffectInstance *pkLeft, CEffectInstance *pkRight)
				{
					return pkLeft->LessRenderOrder(pkRight);
				});

			for (CEffectInstance* pEffectInstance : s_kVct_pkEftInstSort)
			{
				if (__EffectInstanceWellBehind(pEffectInstance) || __EffectInstanceOccluded(pEffectInstance))
					continue;
				if (__IsPreviewOwnedAttachedEffect(pEffectInstance))
					continue;
				// No distance cull on attached FX — draw every costume/aura in frustum.
				s_kVct_pkEftInstDraw.push_back(pEffectInstance);
			}
			FXP_MARK(FXP_R_COLLECT);
			FxRenderBatchedList(s_kVct_pkEftInstDraw);
			FXP_RESET();
		}
	}
#endif

	CEffectInstance::ms_bBatchRenderState = bOldBatch;
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.FlushParticleBatches();
		FXP_MARK(FXP_R_FLUSH);
		SHADERMANAGER.SetParticleBatchingActive(false);
		// Gathering FLY_EXP particles (IgnoreDepth) share this pass. Ensure light0
		// + SampleCmp survive until FlyingManager::Render / RestoreAfterParticlePass.
		SHADERMANAGER.SetLightingEnabled(true);
		SHADERMANAGER.SetCharacterShadowPass(false);
		SHADERMANAGER.RestoreShadowComparisonSampler();
	}

	// Reference EffectManager: no End() here — particle unbind is once after FlyingManager::Render.
}

void CEffectManager::RenderOne(DWORD id)
{
	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);

	
	const auto& pEffectInstance = m_kEftInstMap.find(id);

	if (pEffectInstance != m_kEftInstMap.end())
	{
		pEffectInstance->second->SetIgnoreFrustum(true);
		pEffectInstance->second->Show();
		pEffectInstance->second->Render();
	}
	else
		TraceError("!RenderOne, not found");
}



#ifdef ENABLE_SKILL_COLOR_SYSTEM
BOOL CEffectManager::RegisterEffect(const char* c_szFileName, bool isExistDelete, bool isNeedCache, const char* name)
#else
BOOL CEffectManager::RegisterEffect(const char* c_szFileName, bool isExistDelete, bool isNeedCache)
#endif
{
	std::string strFileName;
	StringPath(c_szFileName, strFileName);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD dwCRC = GetCaseCRC32(strFileName.c_str(), strFileName.length(), name);
#else
	DWORD dwCRC = GetCaseCRC32(strFileName.c_str(), strFileName.length());
#endif

	TEffectDataMap::iterator itor = m_kEftDataMap.find(dwCRC);
	if (m_kEftDataMap.end() != itor)
	{
		if (isExistDelete)
		{
			CEffectData* pkEftData=itor->second;
			CEffectData::Delete(pkEftData);
			m_kEftDataMap.erase(itor);
		}
		else
		{
			//TraceError("CEffectManager::RegisterEffect - m_kEftDataMap.find [%s] Already Exist", c_szFileName);
			return TRUE;
		}
	}

	CEffectData * pkEftData = CEffectData::New();

	if (!pkEftData->LoadScript(c_szFileName))
	{
		TraceError("CEffectManager::RegisterEffect - LoadScript(%s) Error", c_szFileName);
		CEffectData::Delete(pkEftData);
		return FALSE;
	}

	m_kEftDataMap.insert(TEffectDataMap::value_type(dwCRC, pkEftData));

	if (isNeedCache)
	{
		if (m_kEftCacheMap.find(dwCRC)==m_kEftCacheMap.end())
		{
			CEffectInstance* pkNewEftInst=CEffectInstance::New();
			pkNewEftInst->SetEffectDataPointer(pkEftData);
			m_kEftCacheMap.insert(TEffectInstanceMap::value_type(dwCRC, pkNewEftInst));
		}
	}

	return TRUE;
}
// CEffectData �� ������������ �����ϰ� �ϰ�..
// CEffectData���� CRC�� ������ �ְ� �Ѵ�
#ifdef ENABLE_SKILL_COLOR_SYSTEM
BOOL CEffectManager::RegisterEffect2(const char* c_szFileName, DWORD* pdwRetCRC, bool isNeedCache, const char* name)
#else
BOOL CEffectManager::RegisterEffect2(const char* c_szFileName, DWORD* pdwRetCRC, bool isNeedCache)
#endif
{
	StartupLoadLock lock;
	std::string strFileName;
	StringPath(c_szFileName, strFileName);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD dwCRC = GetCaseCRC32(strFileName.c_str(), strFileName.length(), name);
#else
	DWORD dwCRC = GetCaseCRC32(strFileName.c_str(), strFileName.length());
#endif
	* pdwRetCRC = dwCRC;

#ifdef ENABLE_SKILL_COLOR_SYSTEM
	return RegisterEffect(c_szFileName, false, isNeedCache, name);
#else
	return RegisterEffect(c_szFileName, false, isNeedCache);
#endif
}

int CEffectManager::CreateEffect(const char* c_szFileName, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale)
{
	DWORD dwID = GetCaseCRC32(c_szFileName, strlen(c_szFileName));
	return CreateEffect(dwID, c_rv3Position, c_rv3Rotation, fParticleScale);
}


#ifdef ENABLE_SKILL_COLOR_SYSTEM
int CEffectManager::CreateEffect(DWORD dwID, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale, DWORD* dwSkillColor)
#else
int CEffectManager::CreateEffect(DWORD dwID, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale)
#endif
{
#ifdef ENABLE_FIX_MOBS_LAG
	fParticleScale = __AdjustEffectScaleByDistance(c_rv3Position, fParticleScale);
#endif

	int iInstanceIndex = GetEmptyIndex();

#ifdef ENABLE_SKILL_COLOR_SYSTEM
	CreateEffectInstance(iInstanceIndex, dwID, fParticleScale, NULL, dwSkillColor);
#else
	CreateEffectInstance(iInstanceIndex, dwID, fParticleScale);
#endif
	if (!SelectEffectInstance(iInstanceIndex))
		return 0;

	Matrix mat;
	MatrixRotationYawPitchRoll(&mat, ToRadian(c_rv3Rotation.x), ToRadian(c_rv3Rotation.y), ToRadian(c_rv3Rotation.z));
	mat._41 = c_rv3Position.x;
	mat._42 = c_rv3Position.y;
	mat._43 = c_rv3Position.z;
	SetEffectInstanceGlobalMatrix(mat);

	return iInstanceIndex;
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CEffectManager::CreateEffectInstance(DWORD dwInstanceIndex, DWORD dwID, float fParticleScale, const Vector3* c_pv3MeshScale, DWORD* dwSkillColor, bool bAttachedEffect, bool bEffectColorMask)
#else
void CEffectManager::CreateEffectInstance(DWORD dwInstanceIndex, DWORD dwID, float fParticleScale, const Vector3* c_pv3MeshScale, bool bAttachedEffect)
#endif
{
	if (!dwID)
		return;

#ifdef ENABLE_EFFECT_RENDER_CAP
	if (!bAttachedEffect && !__CanSpawnMoreEffects((int)m_kEftInstMap.size()))
		return;
#endif

	CEffectData* pEffect;
	if (!GetEffectData(dwID, &pEffect))
	{
		Tracef("CEffectManager::CreateEffectInstance - NO DATA :%d\n", dwID);
		return;
	}

	CEffectInstance* pEffectInstance = CEffectInstance::New();
	pEffectInstance->SetParticleScale(fParticleScale);
	if (c_pv3MeshScale)
		pEffectInstance->SetMeshScale(*c_pv3MeshScale);

#ifdef ENABLE_SKILL_COLOR_SYSTEM
	pEffectInstance->SetEffectDataPointer(pEffect, dwSkillColor, dwID, bEffectColorMask);
#else
	pEffectInstance->SetEffectDataPointer(pEffect);
#endif

	pEffectInstance->SetAttachedEffect(bAttachedEffect);
#if ENABLE_ATTACHED_FX_SIM_SHARE
	pEffectInstance->SetEffectDataCRC(dwID);
#endif
	m_kEftInstMap.insert(TEffectInstanceMap::value_type(dwInstanceIndex, pEffectInstance));
}

bool CEffectManager::DestroyEffectInstance(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);

	if (itor == m_kEftInstMap.end())
		return false;

	CEffectInstance * pEffectInstance = itor->second;

	m_kEftInstMap.erase(itor);

#if ENABLE_ATTACHED_FX_SIM_SHARE
	// Was a full walk of ~2000 live FX for EVERY destroy (actor leave = dozens of
	// attached FX -> O(N^2) hitch when crowds / areas stream). Only donors have
	// followers to unlink.
	if (pEffectInstance->GetSimFollowerCount() > 0)
	{
		for (auto& entry : m_kEftInstMap)
		{
			CEffectInstance* pOther = entry.second;
			if (pOther && pOther->GetSimDonor() == pEffectInstance)
				pOther->ClearSimDonor();
		}
	}
	pEffectInstance->ClearSimDonor();
#endif

	CEffectInstance::Delete(pEffectInstance);

	return true;
}

void CEffectManager::DeactiveEffectInstance(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);

	if (itor == m_kEftInstMap.end())
		return;

	CEffectInstance * pEffectInstance = itor->second;
	pEffectInstance->SetDeactive();
}

void CEffectManager::CreateUnsafeEffectInstance(DWORD dwEffectDataID, CEffectInstance ** ppEffectInstance)
{
	CEffectData * pEffect;
	if (!GetEffectData(dwEffectDataID, &pEffect))
	{
		Tracef("CEffectManager::CreateEffectInstance - NO DATA :%d\n", dwEffectDataID);
		return;
	}

	CEffectInstance* pkEftInstNew=CEffectInstance::New();
	pkEftInstNew->SetEffectDataPointer(pEffect);
#if ENABLE_ATTACHED_FX_SIM_SHARE
	pkEftInstNew->SetEffectDataCRC(dwEffectDataID);
#endif

	*ppEffectInstance = pkEftInstNew;
}

bool CEffectManager::DestroyUnsafeEffectInstance(CEffectInstance * pEffectInstance)
{
	if (!pEffectInstance)
		return false;

#if ENABLE_ATTACHED_FX_SIM_SHARE
	// Was a full walk of ~2000 live FX for EVERY destroy (actor leave = dozens of
	// attached FX -> O(N^2) hitch when crowds / areas stream). Only donors have
	// followers to unlink.
	if (pEffectInstance->GetSimFollowerCount() > 0)
	{
		for (auto& entry : m_kEftInstMap)
		{
			CEffectInstance* pOther = entry.second;
			if (pOther && pOther->GetSimDonor() == pEffectInstance)
				pOther->ClearSimDonor();
		}
	}
	pEffectInstance->ClearSimDonor();
#endif

	CEffectInstance::Delete(pEffectInstance);

	return true;
}

BOOL CEffectManager::SelectEffectInstance(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);

	m_pSelectedEffectInstance = NULL;

	if (m_kEftInstMap.end() == itor)
		return FALSE;

	m_pSelectedEffectInstance = itor->second;

	return TRUE;
}

#ifdef __SCALE_DAMAGE__
void CEffectManager::SetEffectTextures(DWORD dwID, const std::vector<std::string> textures, float xScale, float yScale)
#else
void CEffectManager::SetEffectTextures(DWORD dwID, const std::vector<std::string> textures)
#endif
{
	CEffectData * pEffectData;
	if (!GetEffectData(dwID, &pEffectData))
	{
		Tracef("CEffectManager::CreateEffectInstance - NO DATA :%d\n", dwID);
		return;
	}

	for(DWORD i = 0; i < textures.size(); i++)
	{
		CParticleSystemData * pParticle = pEffectData->GetParticlePointer(i);
#ifdef __SCALE_DAMAGE__
		pParticle->ChangeTexture(textures[i].c_str(), xScale , yScale);
#else
		pParticle->ChangeTexture(textures[i].c_str());
#endif
	}
}

#ifdef __SCALE_DAMAGE__
void CEffectManager::SetEffectParticleScale(DWORD dwID, float xScale, float yScale)
{
	CEffectData* pEffectData;
	if (!GetEffectData(dwID, &pEffectData))
	{
		Tracef("CEffectManager::SetEffectParticleScale - NO DATA :%d\n", dwID);
		return;
	}

	for (DWORD i = 0; i < pEffectData->GetParticleCount(); ++i)
	{
		CParticleSystemData* pParticle = pEffectData->GetParticlePointer(i);
		if (pParticle)
			pParticle->SetImageScale(xScale, yScale);
	}
}
#endif

void CEffectManager::SetEffectInstancePosition(const Vector3 & c_rv3Position)
{
	if (!m_pSelectedEffectInstance)
	{
//		assert(!"Instance to use is not yet set!");
		return;
	}

	m_pSelectedEffectInstance->SetPosition(c_rv3Position);
}

void CEffectManager::SetEffectInstanceRotation(const Vector3 & c_rv3Rotation)
{
	if (!m_pSelectedEffectInstance)
	{
//		assert(!"Instance to use is not yet set!");
		return;
	}

	m_pSelectedEffectInstance->SetRotation(c_rv3Rotation.x,c_rv3Rotation.y,c_rv3Rotation.z);
}

void CEffectManager::SetEffectInstanceGlobalMatrix(const Matrix & c_rmatGlobal)
{
	if (!m_pSelectedEffectInstance)
		return;

	m_pSelectedEffectInstance->SetGlobalMatrix(c_rmatGlobal);
}

void CEffectManager::ShowEffect()
{
	if (!m_pSelectedEffectInstance)
		return;

	m_pSelectedEffectInstance->Show();
}

void CEffectManager::HideEffect()
{
	if (!m_pSelectedEffectInstance)
		return;

	m_pSelectedEffectInstance->Hide();
}

bool CEffectManager::GetEffectData(DWORD dwID, CEffectData ** ppEffect)
{
	TEffectDataMap::iterator itor = m_kEftDataMap.find(dwID);

	if (itor == m_kEftDataMap.end())
		return false;

	*ppEffect = itor->second;

	return true;
}

bool CEffectManager::GetEffectData(DWORD dwID, const CEffectData ** c_ppEffect)
{
	TEffectDataMap::iterator itor = m_kEftDataMap.find(dwID);

	if (itor == m_kEftDataMap.end())
		return false;

	*c_ppEffect = itor->second;

	return true;
}

bool CEffectManager::GetEffectInstance(DWORD dwInstanceIndex, CEffectInstance** ppEffectInstance)
{
	if (!ppEffectInstance)
		return false;

	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);
	if (itor == m_kEftInstMap.end())
		return false;

	*ppEffectInstance = itor->second;
	return true;
}

const char* CEffectManager::GetEffectInstanceFileName(DWORD dwInstanceIndex)
{
	CEffectInstance* pInst = NULL;
	if (!GetEffectInstance(dwInstanceIndex, &pInst) || !pInst)
		return "(missing-instance)";
	return pInst->GetEffectFileName();
}

static bool IsGlowEffectBlacklisted(const char* path)
{
	if (!path || !path[0] || path[0] == '(')
		return true;

	char lower[512];
	size_t n = 0;
	for (; path[n] && n + 1 < sizeof(lower); ++n)
	{
		const char c = path[n];
		lower[n] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
	}
	lower[n] = 0;

	// Permanent attach / UI / ambient — never underfoot idle glow
	static const char* kSkip[] = {
		"metin", "ore_stone", "select", "target", "empire", "emoticon",
		"login", "logout", "warp", "levelup", "skillup", "stun",
		"smoke", "dust", "rain", "snow", "firewood", "torch",
		"yang", "money", "fish", "gather", "mining", "drop",
		"/zone/", "minimap", "guild_mark", "shop",
		"ready", "click", "cursor", "pickup", "damage_number",
		"emotion", "weapon", "armor", "attaching", "attach_",
		"affect", "buff", "sash", "wing", "horse", "pet", "mount",
		"geomgyeong", "geomkyeong", "gyeong", "electric_attach", "flame_attach",
		"equip", "costume", "acce", "shoulder", "spark", "glow_loop",
		// Hit/death/ambient VFX stamped as "glow" -> noisy blue/cyan patches on terrain
		"hit_effect", "damage_effect", "die", "death", "dead", "kill",
		"explode", "blood", "bleed", "corpse", "disappear", "vanish",
		"poison", "critical", "miss", "crush", "stun_hit", "damage_",
		"fly", "flying", "absorb", "soul", "orb", "exp_", "damage_fly", "hit_", "attack_", "mob_die", "monster_die", "blood_",
		"penetration", "penetrate", "critical", "crit_",
		NULL
	};
	for (int i = 0; kSkip[i]; ++i)
	{
		if (strstr(lower, kSkip[i]))
			return true;
	}
	return false;
}

static bool IsLikelySkillEffectPath(const char* pathLower)
{
	if (!pathLower)
		return false;
	// Only real skill FX light the ground — not hit/death/fly trails (those caused
	// speckled cyan "texture" blobs underfoot when mobs die or you attack).
	static const char* kSkill[] = {
		"/skill/", "\\skill\\", "skills/", "skill/",
		"warrior", "assassin", "sura", "shaman", "wolfman",
		"slash", "blow", "combo", "magic", "spell",
		NULL
	};
	for (int i = 0; kSkill[i]; ++i)
	{
		if (strstr(pathLower, kSkill[i]))
			return true;
	}
	return false;
}

int CEffectManager::CollectGlowBlobs(TGlowBlob* outBlobs, int maxCount, float centerX, float centerY, float maxDistSq)
{
	if (!outBlobs || maxCount <= 0)
		return 0;

	int n = 0;
	float tmpXY[160 * 2];
	float tmpZ[160];
	float tmpRGB[160 * 3];
	float tmpI[160];
	float tmpDir[160 * 2];
	float tmpAlong[160];
	float tmpAcross[160];

	for (TEffectInstanceMap::iterator it = m_kEftInstMap.begin(); it != m_kEftInstMap.end() && n < maxCount; ++it)
	{
		CEffectInstance* pInst = it->second;
		if (!pInst || !pInst->isShow())
			continue;

		const char* szFile = pInst->GetEffectFileName();
		// Gathering flies (EXP/SP/HP) set ignore-depth. Their particles must not
		// stamp the glow blob — a filled blob's world-square edge is the diagonal
		// light/dark split until the orb finishes.
		if (pInst->IsIgnoreDepthTest())
			continue;
		if (IsGlowEffectBlacklisted(szFile))
			continue;

		char lower[512];
		size_t ln = 0;
		for (; szFile[ln] && ln + 1 < sizeof(lower); ++ln)
		{
			const char c = szFile[ln];
			lower[ln] = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
		}
		lower[ln] = 0;

		float skillR = 0.0f, skillG = 0.0f, skillB = 0.0f;
		const bool hasSkillTint = pInst->GetGlowTint(skillR, skillG, skillB);
		const bool skillPath = IsLikelySkillEffectPath(lower);
		// Ground glow ONLY for real skill FX paths — hit/death/attack trails excluded.
		if (!skillPath)
			continue;

		Vector3 vCenter;
		float fRadius = 0.0f;
		if (!pInst->GetBoundingSphere(vCenter, fRadius))
			continue;

		const float dx = vCenter.x - centerX;
		const float dy = vCenter.y - centerY;
		if (dx * dx + dy * dy > maxDistSq)
			continue;
		if (fRadius > 600.0f)
			continue;

		const int budget = min(160, maxCount - n);
		int got = 0;

		const std::vector<CParticleSystemInstance*>& systems = pInst->GetParticleSystems();
		for (size_t pi = 0; pi < systems.size() && got < budget; ++pi)
		{
			CParticleSystemInstance* pPS = systems[pi];
			if (!pPS)
				continue;
			got += pPS->CollectGlowGroundSamples(
				tmpXY + got * 2, tmpZ + got, tmpRGB + got * 3, tmpI + got,
				tmpDir + got * 2, tmpAlong + got, tmpAcross + got, budget - got,
				!skillPath /* stricter motion if only skill-color, not skill path */);
		}

		// Force effect-wide skill tint so untinted layers don't stamp white under black skills
		if (hasSkillTint)
		{
			for (int i = 0; i < got; ++i)
			{
				tmpRGB[i * 3 + 0] = skillR;
				tmpRGB[i * 3 + 1] = skillG;
				tmpRGB[i * 3 + 2] = skillB;
			}
		}

		for (int i = 0; i < got && n < maxCount; ++i)
		{
			TGlowBlob& blob = outBlobs[n++];
			blob.x = tmpXY[i * 2 + 0];
			blob.y = tmpXY[i * 2 + 1];
			blob.z = tmpZ[i];
			blob.dirX = tmpDir[i * 2 + 0];
			blob.dirY = tmpDir[i * 2 + 1];
			blob.halfAlong = tmpAlong[i];
			blob.halfAcross = tmpAcross[i];
			blob.r = tmpRGB[i * 3 + 0];
			blob.g = tmpRGB[i * 3 + 1];
			blob.b = tmpRGB[i * 3 + 2];
			blob.intensity = tmpI[i];
		}
	}
	return n;
}

DWORD CEffectManager::GetRandomEffect()
{
	int iIndex = random() % m_kEftDataMap.size();

	TEffectDataMap::iterator itor = m_kEftDataMap.begin();
	for (int i = 0; i < iIndex; ++i, ++itor);

	return itor->first;
}

int CEffectManager::GetEmptyIndex()
{
	static int iMaxIndex=1;

	if (iMaxIndex>2100000000)
		iMaxIndex = 1;

	int iNextIndex = iMaxIndex++;
	while(m_kEftInstMap.find(iNextIndex) != m_kEftInstMap.end())
		iNextIndex++;

	return iNextIndex;
}

void CEffectManager::DeleteAllInstances()
{
	__DestroyEffectInstanceMap();
}

void CEffectManager::__DestroyEffectInstanceMap()
{
	for (TEffectInstanceMap::iterator i = m_kEftInstMap.begin(); i != m_kEftInstMap.end(); ++i)
	{
		CEffectInstance * pkEftInst = i->second;
		CEffectInstance::Delete(pkEftInst);
	}

	m_kEftInstMap.clear();
}

void CEffectManager::__DestroyEffectCacheMap()
{
	for (TEffectInstanceMap::iterator i = m_kEftCacheMap.begin(); i != m_kEftCacheMap.end(); ++i)
	{
		CEffectInstance * pkEftInst = i->second;
		CEffectInstance::Delete(pkEftInst);
	}

	m_kEftCacheMap.clear();
}

void CEffectManager::__DestroyEffectDataMap()
{
	for (TEffectDataMap::iterator i = m_kEftDataMap.begin(); i != m_kEftDataMap.end(); ++i)
	{
		CEffectData * pData = i->second;
		CEffectData::Delete(pData);
	}

	m_kEftDataMap.clear();
}

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
void CEffectManager::__DestroyDamageEffectDataMap()
{
	for (std::set<CEffectInstance*>::iterator it = m_DamageEffectSet.begin(); it != m_DamageEffectSet.end(); ++it)
	{
		CEffectInstance::Delete(*it);
	}

	m_DamageEffectSet.clear();
}

void CEffectManager::CreateDamageEffect(DWORD dwID, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale, DWORD dwColor)
{
	CEffectData* pEffectData = NULL;

	if (!GetEffectData(dwID, &pEffectData))
	{
		Tracef("CEffectManager::CreateDamageEffect - NO DATA :%d\n", dwID);
		return;
	}

#ifdef ENABLE_FIX_MOBS_LAG
	fParticleScale = __AdjustEffectScaleByDistance(c_rv3Position, fParticleScale);
#endif

	CEffectInstance* pEffectInstance = CEffectInstance::New();
	if (!pEffectInstance)
		return;

	pEffectInstance->SetParticleScale(fParticleScale);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	if (dwColor != 0)
	{
		DWORD adwColor[5] = { dwColor, dwColor, dwColor, dwColor, dwColor };
		pEffectInstance->SetEffectDataPointer(pEffectData, adwColor);
	}
	else
#endif
	pEffectInstance->SetEffectDataPointer(pEffectData);
	pEffectInstance->SetIgnoreDepthTest(true);

	m_DamageEffectSet.insert(pEffectInstance);

	m_pSelectedEffectInstance = pEffectInstance;

	Matrix mat;
	MatrixRotationYawPitchRoll(&mat, ToRadian(c_rv3Rotation.x), ToRadian(c_rv3Rotation.y), ToRadian(c_rv3Rotation.z));

	mat._41 = c_rv3Position.x;
	mat._42 = c_rv3Position.y;
	mat._43 = c_rv3Position.z;
	SetEffectInstanceGlobalMatrix(mat);

	pEffectInstance->Show();
}

void CEffectManager::SetSingleParticleTexture(DWORD dwID, const char* szTexturePath)
{
	if (!szTexturePath)
		return;

	CEffectData* pEffect = NULL;
	if (!GetEffectData(dwID, &pEffect))
	{
		Tracef("CEffectManager::SetSingleParticleTexture - NO DATA :%d\n", dwID);
		return;
	}

	if (pEffect->GetParticleCount() == 1)
	{
		CParticleSystemData* pParticle = pEffect->GetParticlePointer(0);
		if (pParticle)
			pParticle->ChangeTexture(szTexturePath);
	}
}

bool CEffectManager::IsDamageEffectSetEmpty()
{
	return m_DamageEffectSet.empty();
}

void CEffectManager::UpdateDamageEffect()
{
	for (std::set<CEffectInstance*>::iterator it = m_DamageEffectSet.begin(); it != m_DamageEffectSet.end(); ++it)
	{
		CEffectInstance* pInstance = *it;
		if (pInstance)
			pInstance->Update();
	}
}

void CEffectManager::CleanupDamageEffect()
{
	for (std::set<CEffectInstance*>::iterator it = m_DamageEffectSet.begin(); it != m_DamageEffectSet.end(); )
	{
		CEffectInstance* pInstance = *it;

		if (!pInstance)
		{
			it = m_DamageEffectSet.erase(it);
			continue;
		}

		if (!pInstance->isAlive())
		{
			it = m_DamageEffectSet.erase(it);
			CEffectInstance::Delete(pInstance);
		}
		else
		{
			++it;
		}
	}
}

void CEffectManager::RenderDamageEffect()
{
	static std::vector<CEffectInstance*> s_vecDamageEffects;

	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);

	s_vecDamageEffects.clear();

	for (std::set<CEffectInstance*>::iterator it = m_DamageEffectSet.begin(); it != m_DamageEffectSet.end(); ++it)
	{
		CEffectInstance* pInstance = *it;
		if (!pInstance)
			continue;

		s_vecDamageEffects.push_back(pInstance);
	}

	if (s_vecDamageEffects.empty())
		return;

	STATEMANAGER.SavePipelineState(PSTATE_DEPTHENABLE, TRUE);
	STATEMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.CommitRenderState();

	std::sort(s_vecDamageEffects.begin(), s_vecDamageEffects.end(), CEffectManager_LessEffectInstancePtrRenderOrder());
	std::for_each(s_vecDamageEffects.begin(), s_vecDamageEffects.end(), CEffectManager_FEffectInstanceRender());

	STATEMANAGER.RestorePipelineState(PSTATE_DEPTHENABLE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.CommitRenderState();
}
#endif

#if defined(AMERIA_DETAIL_SCENE_LOG) && AMERIA_DETAIL_SCENE_LOG
void CEffectManager::VisitLiveEffects(void (*pfn)(DWORD dwInstance, CEffectInstance* pEffect, void* pUser), void* pUser)
{
	if (!pfn)
		return;
	for (TEffectInstanceMap::iterator it = m_kEftInstMap.begin(); it != m_kEftInstMap.end(); ++it)
	{
		if (it->second)
			pfn(it->first, it->second, pUser);
	}
}
#endif

void CEffectManager::Destroy()
{
	__DestroyEffectInstanceMap();
	__DestroyEffectCacheMap();
	__DestroyEffectDataMap();
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
	__DestroyDamageEffectDataMap();
#endif

	__Initialize();
}

void CEffectManager::__Initialize()
{
	m_pSelectedEffectInstance = NULL;
	m_isDisableSortRendering = false;
	m_dwUpdateFrameMs = 0;
	m_dwUpdateFrameId = 0;
	m_fFrameUpdateElapsed = 0.0f;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	m_fAttachedEffectUpdateElapsed = 0.0f;
#endif
	m_bEffectsUpdatedThisFrame = false;
#ifdef ENABLE_EFFECT_RENDER_CAP
	m_dwWorldEffectUpdateOffset = 0;
#endif
}

CEffectManager::CEffectManager()
{
	__Initialize();
	// Prefill particle pool for dense PC packs (trade RAM for less per-frame new[]).
	CParticleInstance::ms_kPool.Create(65536);
}

CEffectManager::~CEffectManager()
{
	Destroy();
}

// just for map effect


#ifdef ENABLE_WIKI
void CEffectManager::RenderOneWiki(DWORD id)
{
	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);
	const auto& pEffectInstance = m_kEftInstMap.find(id);
	if (pEffectInstance != m_kEftInstMap.end())
	{
		pEffectInstance->second->SetIgnoreFrustum(true);
		pEffectInstance->second->SetWikiIgnoreFrustum(true);
		pEffectInstance->second->Show();
		pEffectInstance->second->SetActive();
		pEffectInstance->second->Render();
	}
}
#endif

#ifdef ENABLE_GRAPHIC_ON_OFF
void CEffectManager::ActiveEffectInstance(DWORD dwInstanceIndex)
{
	TEffectInstanceMap::iterator itor = m_kEftInstMap.find(dwInstanceIndex);
	if (itor == m_kEftInstMap.end())
		return;
	CEffectInstance* pEffectInstance = itor->second;
	pEffectInstance->SetActive();
}
#endif

#if defined(__BL_BATTLE_ROYALE__)
void CEffectManager::SetEffectInstanceAlwaysRender(bool bAlwaysRender)
{
	if (!m_pSelectedEffectInstance)
		return;

	m_pSelectedEffectInstance->SetAlwaysRender(bAlwaysRender);
}

void CEffectManager::SetEffectInstanceMeshScale(const Vector3& v3Scale)
{
	if (!m_pSelectedEffectInstance)
		return;

	m_pSelectedEffectInstance->SetMeshScale(v3Scale);
}

void CEffectManager::SetEffectInstanceGlobalMatrixPosition(const Vector3& c_rv3Position)
{
	if (!m_pSelectedEffectInstance)
		return;

	Matrix global = m_pSelectedEffectInstance->GetGlobalMatrix();
	global._41 = c_rv3Position.x;
	global._42 = c_rv3Position.y;
	global._43 = c_rv3Position.z;

	m_pSelectedEffectInstance->SetGlobalMatrix(global);
}
#endif
