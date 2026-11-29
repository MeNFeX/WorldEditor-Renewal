#include "stdafx.h"
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <execution>
#include "../eterBase/RemoteryProfile.h"
#include "pythoncharactermanager.h"
#include "PythonBackground.h"
#include "PythonNonPlayer.h"
#include "PythonNetworkStream.h"
#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM
#include "Aet2PerfSystem.h"
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfSceneJobs.h"
#include "../PerformanceLib/PerfJobQueue.h"
#include <algorithm>
#endif
#if defined(ENABLE_PVP_CAMERA_MODE) || defined(ENABLE_FIX_MOBS_LAG) || defined(ENABLE_ENTITY_OUTLINE)
#include "PythonPlayer.h"
#endif
#ifdef ENABLE_ENTITY_OUTLINE
#include "PythonSystem.h"
#include "../GameLib/EntityOutlineRenderer.h"
#endif
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
#include "../GameLib/WaterReflectionDebug.h"
#endif
#include "AbstractPlayer.h"
#include "packet.h"
#include "PythonItem.h"
#ifdef ENABLE_UI_SCALE
#include "../EterPythonLib/PythonWindowManager.h"
#endif

#ifdef __AUTO_HUNT__
#include "PythonChat.h"
inline float GetDistanceNew(const Vector3& v1, const Vector3& v2)
{
	Vector3 vDiff = v1 - v2;
	return Vec3Length(&vDiff);
}
#endif

#include "../eterLib/Camera.h"
#include "../eterlib/RenderProfiler.h"
#include "../eterlib/ShaderManager.h"
#include "../UserInterface/Locale_inc.h"
#include "../EterBase/PerfBenchLog.h"
#include "MobVisDiag.h"
#include "../EterGrnLib/ModelInstance.h"
#ifdef ENABLE_OVERLOAD_PROTECTION
#include "../eterlib/OverloadProtection.h"
#endif
#include "../SphereLib/frustum.h"
#ifdef ENABLE_METIN_INSTANCED_FX
#include "MetinInstancedRenderer.h"
#endif
#ifdef ENABLE_DEBUG_OVERLAY
#include "MetinTraceDebug.h"
#include "MobTraceDebug.h"
#endif
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#include "PlayerSkinnedInstancedRenderer.h"
#include "../EterGrnLib/LODController.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/Material.h"
#endif
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
#include "../EterGrnLib/Material.h"
#include "../EterGrnLib/ModelInstance.h"
#endif

#if defined(__BL_BATTLE_ROYALE__)
#include "PythonBattleRoyaleManager.h"
#endif

///////////////////////////////////////////////////////////////////////////////////////////////////
// Frame Process

// Match long fog band — 20000 made mobs/NPC vanish as a hard cut before fog finished.
int CHAR_STAGE_VIEW_BOUND = 280 * 100;

struct FCharacterManagerCharacterInstanceUpdate
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->Update();
	}
};

void CPythonCharacterManager::AdjustCollisionWithOtherObjects(CActorInstance* pInst )
{
	if( !pInst->IsPC() )
		return;

	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	for(CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd();++i)
	{
		CInstanceBase*  pkInstEach=*i;
		CActorInstance* rkActorEach=pkInstEach->GetGraphicThingInstancePtr();

		if (rkActorEach==pInst)
			continue;

		if( rkActorEach->IsPC() || rkActorEach->IsNPC() || rkActorEach->IsEnemy() )
			continue;

		if(pInst->TestPhysicsBlendingCollision(*rkActorEach) )
		{
			// NOTE : �ϴ� ������ġ�� ����
			// TODO : ���� ���ݴ� �� ó���Ѵٸ� physic movement�Ÿ��� steping�ؼ� iterationó���ؾ� ��.
			TPixelPosition curPos;
			pInst->GetPixelPosition(&curPos);
			pInst->SetBlendingPosition(curPos);
			//Tracef("!!!!!! Collision Adjusted\n");
			break;
		}
	}
}


void CPythonCharacterManager::EnableSortRendering(bool isEnable)
{
}

void CPythonCharacterManager::InsertPVPKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	CInstanceBase::InsertPVPKey(dwVIDSrc, dwVIDDst);

	CInstanceBase* pkInstSrc=GetInstancePtr(dwVIDSrc);
	if (pkInstSrc)
		pkInstSrc->RefreshTextTail();

	CInstanceBase* pkInstDst=GetInstancePtr(dwVIDDst);
	if (pkInstDst)
		pkInstDst->RefreshTextTail();
}

void CPythonCharacterManager::RemovePVPKey(DWORD dwVIDSrc, DWORD dwVIDDst)
{
	CInstanceBase::RemovePVPKey(dwVIDSrc, dwVIDDst);

	CInstanceBase* pkInstSrc=GetInstancePtr(dwVIDSrc);
	if (pkInstSrc)
		pkInstSrc->RefreshTextTail();

	CInstanceBase* pkInstDst=GetInstancePtr(dwVIDDst);
	if (pkInstDst)
		pkInstDst->RefreshTextTail();
}

void CPythonCharacterManager::ChangeGVG(DWORD dwSrcGuildID, DWORD dwDstGuildID)
{
	TCharacterInstanceMap::iterator itor;
	for (itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); itor++)
	{
		CInstanceBase * pInstance = itor->second;

		DWORD dwInstanceGuildID = pInstance->GetGuildID();
		if (dwSrcGuildID == dwInstanceGuildID || dwDstGuildID == dwInstanceGuildID)
		{
			pInstance->RefreshTextTail();
		}
	}
}

void CPythonCharacterManager::ClearMainInstance()
{
	m_pkInstMain=NULL;
}

bool CPythonCharacterManager::SetMainInstance(DWORD dwVID)
{
	m_pkInstMain=GetInstancePtr(dwVID);

	if (!m_pkInstMain)
		return false;

	return true;
}

CInstanceBase* CPythonCharacterManager::GetMainInstancePtr()
{
	return m_pkInstMain;
}

void CPythonCharacterManager::GetInfo(std::string* pstInfo)
{
	pstInfo->append("Actor: ");

	CInstanceBase::GetInfo(pstInfo);

	char szInfo[256];
	sprintf(szInfo, "Container - Live %u, Dead %u", (unsigned)m_kAliveInstMap.size(), (unsigned)m_kDeadInstList.size());
	pstInfo->append(szInfo);
}


bool CPythonCharacterManager::IsCacheMode()
{
	static bool s_isOldCacheMode=false;

	bool isCacheMode=s_isOldCacheMode;
	if (s_isOldCacheMode)
	{
		if (m_kAliveInstMap.size()<30)
			isCacheMode=false;
	}
	else
	{
		if (m_kAliveInstMap.size()>40)
			isCacheMode=true;
	}
	s_isOldCacheMode=isCacheMode;

	return isCacheMode;
}

#ifdef AMERIA_PROBES_ON
// 1 Hz per-category CInstanceBase::Update cost -> logs/char_update_probe.txt
static LONGLONG s_llCharUpdTicks[8] = {};
static LONGLONG s_llCharUpdMax[8] = {};
static unsigned s_uCharUpdCount[8] = {};
static unsigned s_uCharUpdFrames = 0;
static DWORD s_dwCharUpdProbeStart = 0;
static inline void CharUpdProbeAdd(int cat, LONGLONG t0)
{
	LARGE_INTEGER li;
	QueryPerformanceCounter(&li);
	const LONGLONG d = li.QuadPart - t0;
	s_llCharUpdTicks[cat] += d;
	++s_uCharUpdCount[cat];
	if (d > s_llCharUpdMax[cat])
		s_llCharUpdMax[cat] = d;
}
static inline LONGLONG CharUpdProbeNow()
{
	LARGE_INTEGER li;
	QueryPerformanceCounter(&li);
	return li.QuadPart;
}
static void CharUpdProbeFlush()
{
	++s_uCharUpdFrames;
	const DWORD now = ELTimer_GetMSec();
	if (s_dwCharUpdProbeStart == 0)
	{
		s_dwCharUpdProbeStart = now;
		return;
	}
	if (now - s_dwCharUpdProbeStart < 1000)
		return;
	LARGE_INTEGER liF;
	QueryPerformanceFrequency(&liF);
	const double toMs = 1000.0 / (double)liF.QuadPart;
	FILE* fp = fopen("logs/char_update_probe.txt", "a");
	if (!fp)
		fp = fopen("char_update_probe.txt", "a");
	if (fp)
	{
		static const char* kNames[8] = { "stone", "pc", "enemy", "pet/npc", "other", "XFORM", "DELETE", "PICK" };
		const unsigned f = s_uCharUpdFrames ? s_uCharUpdFrames : 1;
		fprintf(fp, "==== frames=%u\n", f);
		for (int i = 0; i < 8; ++i)
		{
			const unsigned n = s_uCharUpdCount[i];
			fprintf(fp, "  %-8s ms/frame=%7.2f  count/frame=%7.1f  us/actor=%6.2f  maxOne=%.2fms\n",
				kNames[i], (double)s_llCharUpdTicks[i] * toMs / f, (double)n / f,
				n ? (double)s_llCharUpdTicks[i] * toMs * 1000.0 / n : 0.0,
				(double)s_llCharUpdMax[i] * toMs);
		}
		fclose(fp);
	}
	for (int i = 0; i < 8; ++i)
	{
		s_llCharUpdTicks[i] = 0;
		s_llCharUpdMax[i] = 0;
		s_uCharUpdCount[i] = 0;
	}
	s_uCharUpdFrames = 0;
	s_dwCharUpdProbeStart = now;
}
#endif

void CPythonCharacterManager::Update()
{
#ifdef AMERIA_PROBES_ON
	CharUpdProbeFlush();
#endif
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=timeGetTime();
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	{
		CPerfSystem& perf = CPerfSystem::Instance();
		perf.BeginFrame((uint32_t)GetAliveEntityCount());
		perf.Telemetry().BeginScope(SPerfScopeId::kAnimUpdate);
	}
#endif
#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM
	CAet2PerfSystem::Instance().BeginFrame();
#endif
	CInstanceBase::ResetPerformanceCounter();

#if defined(MOB_CROWD_ANI_THRESHOLD)
	{
		// Hard OFF: Extreme aniCap (20–24) punched Granny sample rate while
		// world move stayed full-rate → mounts/PCs "stuck in replay". Locale
		// MOB_CROWD_ANI_FPS* are already 0; do not re-enable via PerfSys.
		CGrannyLODController::SetCrowdAniFPSCap(0);
		CGrannyLODController::SetCrowdAliveCount(GetAliveEntityCount());
	}
#else
	CGrannyLODController::SetCrowdAliveCount(GetAliveEntityCount());
#endif

	CInstanceBase* pkInstMain=GetMainInstancePtr();
	const bool bPreviewTimeScale = (pkInstMain == NULL);
	const float fPreviewElapsed = CTimer::Instance().GetElapsedSecond();
	if (bPreviewTimeScale)
		CTimer::Instance().SetElapsedSeconds(fPreviewElapsed);
#ifdef __PERFORMANCE_CHECKER__
	DWORD t2=timeGetTime();
#endif

#if defined(ENABLE_CHAR_PARALLEL_UPDATE) && ENABLE_CHAR_PARALLEL_UPDATE && defined(MOB_CROWD_ANI_THRESHOLD)
	const unsigned aliveForPar = GetAliveEntityCount();
	if (aliveForPar >= (unsigned)MOB_CROWD_ANI_THRESHOLD)
	{
		static std::vector<CInstanceBase*> s_serialUpd;
		static std::vector<CInstanceBase*> s_parallelUpd;
		s_serialUpd.clear();
		s_parallelUpd.clear();
		s_serialUpd.reserve(m_kAliveInstMap.size());
		s_parallelUpd.reserve(m_kAliveInstMap.size());

		for (const auto& entry : m_kAliveInstMap)
		{
			CInstanceBase* pkInstEach = entry.second;
			if (!pkInstEach)
				continue;

			// Only shared-pose idle mob followers — they skip MotionProcess/Granny.
			// Never parallel PC Update (Granny MotionProcess is not thread-safe).
			bool bSharedPoseFollower = false;
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
			if (CMobSkinnedInstancedRenderer::Instance().IsActive()
				&& pkInstEach->IsEnemy() && !pkInstEach->IsPC() && !pkInstEach->IsStone())
			{
				CActorInstance& rkActor = pkInstEach->GetGraphicThingInstanceRef();
				const DWORD lodCount = rkActor.GetLODControllerCount();
				for (DWORD li = 0; li < lodCount; ++li)
				{
					CGrannyLODController* pLod = rkActor.GetLODControllerPointer(li);
					if (!pLod || !pLod->isModelInstance())
						continue;
					CGrannyModelInstance* pMI = pLod->GetModelInstance();
					if (pMI && pMI->IsSkipSharedPoseDeform())
					{
						bSharedPoseFollower = true;
						break;
					}
				}
			}
#endif
			const bool bParallelSafe =
				(pkInstEach != pkInstMain)
				&& bSharedPoseFollower
				&& !pkInstEach->IsWalking()
				&& !pkInstEach->IsAttacking()
				&& !pkInstEach->IsUsingMovingSkill()
				&& !pkInstEach->IsGoing();

			if (bParallelSafe)
				s_parallelUpd.push_back(pkInstEach);
			else
				s_serialUpd.push_back(pkInstEach);
		}

		{
			PROFILE_SCOPE(PROF_UPD_CHARS_PER_ENTITY);
			for (CInstanceBase* pkInstEach : s_serialUpd)
			{
				pkInstEach->Update();
#ifdef ENABLE_FLY_MOUNT
				pkInstEach->FlyingProcess();
#endif
			}
		}

		// Serial Update — Granny binding_cache is process-global; par Update Motions
		// raced SetMotionPointer (AV @ 0x58). CGrannyApiLock covers API; keep order serial.
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_PER_ENTITY);
			for (CInstanceBase* pkInstEach : s_parallelUpd)
			{
				pkInstEach->Update();
#ifdef ENABLE_FLY_MOUNT
				pkInstEach->FlyingProcess();
#endif
			}
		}

		if (pkInstMain)
		{
			TCharacterInstanceMap::iterator i = m_kAliveInstMap.begin();
			while (m_kAliveInstMap.end() != i)
			{
				TCharacterInstanceMap::iterator c = i++;
				CInstanceBase* pkInstEach = c->second;
				if (!pkInstEach)
					continue;
				int nDistance = int(pkInstEach->NEW_GetDistanceFromDestInstance(*pkInstMain));
				if (nDistance > CHAR_STAGE_VIEW_BOUND + 10)
				{
					if (pkInstEach->IsStone())
						CInstanceBase::Delete(pkInstEach);
					else
						__DeleteBlendOutInstance(pkInstEach);
#if defined(ATH64_ALIVE_HASH_INDEX) && ATH64_ALIVE_HASH_INDEX
					m_kAliveInstIndex.erase(c->first);
#endif
					m_kAliveInstMap.erase(c);
				}
			}
		}

		{
			PROFILE_SCOPE(PROF_UPD_CHARS_TRANSFORM);
			UpdateTransform();
		}
		UpdateDeleting();
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_PICK);
			__NEW_Pick();
		}
		if (bPreviewTimeScale)
			CTimer::Instance().SetElapsedSeconds(fPreviewElapsed);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		{
			CPerfSystem& perf = CPerfSystem::Instance();
			perf.Telemetry().EndScope(SPerfScopeId::kAnimUpdate);
			perf.Telemetry().SetAliveEntities((uint32_t)m_kAliveInstMap.size());
			if (perf.SceneJobs() && perf.GetCrowdPolicy().preferShadowCasterCache)
			{
#if defined(ENABLE_PERF_JOB_WORKERS) && ENABLE_PERF_JOB_WORKERS
				perf.SceneJobs()->Queue().FlushParallel();
#else
				perf.SceneJobs()->Queue().FlushSerial();
#endif
			}
		}
#endif
		return;
	}
#endif

	TCharacterInstanceMap::iterator i=m_kAliveInstMap.begin();
	while (m_kAliveInstMap.end()!=i)
	{
		TCharacterInstanceMap::iterator c=i++;

		CInstanceBase* pkInstEach=c->second;
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_PER_ENTITY);
#ifdef AMERIA_PROBES_ON
			LARGE_INTEGER liUpd0;
			QueryPerformanceCounter(&liUpd0);
#endif
			pkInstEach->Update();
#ifdef AMERIA_PROBES_ON
			{
				LARGE_INTEGER liUpd1;
				QueryPerformanceCounter(&liUpd1);
				int cat = 4; // other
				if (pkInstEach->IsStone()) cat = 0;
				else if (pkInstEach->IsPC()) cat = 1;
				else if (pkInstEach->IsEnemy()) cat = 2;
				else if (pkInstEach->IsPet() || pkInstEach->IsNPC()) cat = 3;
				s_llCharUpdTicks[cat] += liUpd1.QuadPart - liUpd0.QuadPart;
				++s_uCharUpdCount[cat];
				const LONGLONG one = liUpd1.QuadPart - liUpd0.QuadPart;
				if (one > s_llCharUpdMax[cat])
					s_llCharUpdMax[cat] = one;
			}
#endif
		}

#ifdef ENABLE_FLY_MOUNT
		// trigger start zbor (main actor) + control inaltime per-frame
		pkInstEach->FlyingProcess();
#endif

		if (pkInstMain)
		{
			int nDistance = int(pkInstEach->NEW_GetDistanceFromDestInstance(*pkInstMain));
			if (nDistance > CHAR_STAGE_VIEW_BOUND + 10)
			{
				// Stones: hard delete (no fade queue). Same reason as network RemoveActor.
				if (pkInstEach->IsStone())
				{
					CInstanceBase::Delete(pkInstEach);
				}
				else
				{
					__DeleteBlendOutInstance(pkInstEach);
				}
#if defined(ATH64_ALIVE_HASH_INDEX) && ATH64_ALIVE_HASH_INDEX
				m_kAliveInstIndex.erase(c->first);
#endif
				m_kAliveInstMap.erase(c);
			}
		}
	}
#ifdef __PERFORMANCE_CHECKER__
	DWORD t3=timeGetTime();
#endif
	{
		PROFILE_SCOPE(PROF_UPD_CHARS_TRANSFORM);
#ifdef AMERIA_PROBES_ON
		const LONGLONG llX0 = CharUpdProbeNow();
#endif
		UpdateTransform();
#ifdef AMERIA_PROBES_ON
		CharUpdProbeAdd(5, llX0);
#endif
	}
#ifdef __PERFORMANCE_CHECKER__
	DWORD t4=timeGetTime();
#endif

#ifdef AMERIA_PROBES_ON
	const LONGLONG llD0 = CharUpdProbeNow();
#endif
	UpdateDeleting();
#ifdef AMERIA_PROBES_ON
	CharUpdProbeAdd(6, llD0);
#endif
#ifdef __PERFORMANCE_CHECKER__
	DWORD t5=timeGetTime();
#endif

	{
		PROFILE_SCOPE(PROF_UPD_CHARS_PICK);
#ifdef AMERIA_PROBES_ON
		const LONGLONG llP0 = CharUpdProbeNow();
#endif
		__NEW_Pick();
#ifdef AMERIA_PROBES_ON
		CharUpdProbeAdd(7, llP0);
#endif
	}
	if (bPreviewTimeScale)
		CTimer::Instance().SetElapsedSeconds(fPreviewElapsed);
#ifdef __PERFORMANCE_CHECKER__
	DWORD t6=timeGetTime();
#endif

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_chrmgr_update.txt", "w");

		if (t6-t1>1)
		{
			fprintf(fp, "CU.Total %d (Time %d, Alive %d, Dead %d)\n",
				t6-t1, ELTimer_GetMSec(),
				m_kAliveInstMap.size(),
				m_kDeadInstList.size());
			fprintf(fp, "CU.Counter %d\n", t2-t1);
			fprintf(fp, "CU.ForEach %d\n", t3-t2);
			fprintf(fp, "CU.Trans %d\n", t4-t3);
			fprintf(fp, "CU.Del %d\n", t5-t4);
			fprintf(fp, "CU.Pick %d\n", t6-t5);
			fprintf(fp, "CU.AI %u\n", (unsigned)m_kAliveInstMap.size());
			fprintf(fp, "CU.DI %d\n", dwDeadInstCount);
			fprintf(fp, "CU.FVI %d\n", dwForceVisibleInstCount);
			fprintf(fp, "-------------------------------- \n");
			fflush(fp);
		}
	}
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	{
		CPerfSystem& perf = CPerfSystem::Instance();
		perf.Telemetry().EndScope(SPerfScopeId::kAnimUpdate);
		perf.Telemetry().SetAliveEntities((uint32_t)m_kAliveInstMap.size());
		// Removed: per-frame VID copy + sort job whose result was never read
		// (m_kAliveInstMap is already key-ordered). Only drain jobs queued by others.
		if (perf.SceneJobs() && perf.GetCrowdPolicy().preferShadowCasterCache)
		{
#if defined(ENABLE_PERF_JOB_WORKERS) && ENABLE_PERF_JOB_WORKERS
			perf.SceneJobs()->Queue().FlushParallel();
#else
			perf.SceneJobs()->Queue().FlushSerial();
#endif
		}
	}
#endif
}

void CPythonCharacterManager::ShowPointEffect(DWORD ePoint, DWORD dwVID)
{
	CInstanceBase * pkInstSel = (dwVID == 0xffffffff) ? GetMainInstancePtr() : GetInstancePtr(dwVID);

	if (!pkInstSel)
		return;

	switch (ePoint)
	{
		case POINT_LEVEL:
#ifdef ENABLE_YOHARA_SYSTEM
		case POINT_CONQUEROR_LEVEL:
#endif
			pkInstSel->LevelUp();
			break;
		case POINT_LEVEL_STEP:
#ifdef ENABLE_YOHARA_SYSTEM
		case POINT_CONQUEROR_LEVEL_STEP:
#endif
			pkInstSel->SkillUp();
			break;
	}
}

bool CPythonCharacterManager::RegisterPointEffect(DWORD ePoint, const char* c_szFileName)
{
	if (ePoint>=POINT_MAX_NUM)
		return false;

	CEffectManager& rkEftMgr=CEffectManager::Instance();
	rkEftMgr.RegisterEffect2(c_szFileName, &m_adwPointEffect[ePoint]);

	return true;
}

#ifdef AMERIA_PROBES_ON
// 1 Hz split of CPythonCharacterManager::UpdateTransform -> logs/xform_probe.txt
namespace
{
	enum EXfPhase { XF_ADV, XF_SERIAL, XF_PAR, XF_TAIL, XF_COUNT };
	LONGLONG g_xfTicks[XF_COUNT] = {};
	unsigned g_xfFrames = 0, g_xfPar = 0, g_xfSerFallback = 0, g_xfFull = 0, g_xfSkip = 0;
	DWORD g_xfLastFlush = 0;

	inline LONGLONG XfNow() { LARGE_INTEGER li; QueryPerformanceCounter(&li); return li.QuadPart; }

	struct CXfProbe
	{
		LONGLONG t;
		CXfProbe() : t(XfNow())
		{
			++g_xfFrames;
			const DWORD now = GetTickCount();
			if (g_xfLastFlush == 0)
				g_xfLastFlush = now;
			else if (now - g_xfLastFlush >= 1000)
			{
				g_xfLastFlush = now;
				LARGE_INTEGER liF; QueryPerformanceFrequency(&liF);
				const double toMs = 1000.0 / (double)liF.QuadPart;
				const unsigned fr = g_xfFrames ? g_xfFrames : 1;
				if (FILE* fp = fopen("logs/xform_probe.txt", "a"))
				{
					static const char* kNames[XF_COUNT] = { "advancing", "serial", "parallel", "tail" };
					fprintf(fp, "==== frames=%u par/frame=%.1f serFallback/frame=%.1f full/frame=%.1f skip/frame=%.1f\n",
						fr, (double)g_xfPar / fr, (double)g_xfSerFallback / fr, (double)g_xfFull / fr, (double)g_xfSkip / fr);
					for (int i = 0; i < XF_COUNT; ++i)
						fprintf(fp, "  %-9s ms/frame=%7.2f\n", kNames[i], (double)g_xfTicks[i] * toMs / fr);
					fclose(fp);
				}
				for (int i = 0; i < XF_COUNT; ++i) g_xfTicks[i] = 0;
				g_xfFrames = g_xfPar = g_xfSerFallback = g_xfFull = g_xfSkip = 0;
			}
		}
		void Mark(int ph) { const LONGLONG n = XfNow(); g_xfTicks[ph] += n - t; t = n; }
	};
}
#define XF_MARK(ph) _xf.Mark(ph)
#define XF_COUNT_INC(v) (++(v))
#else
#define XF_MARK(ph) ((void)0)
#define XF_COUNT_INC(v) ((void)0)
#endif


// Runtime bisect switches (no rebuild): create the empty file to turn a crowd
// optimization OFF while the game runs, delete it to turn it back on.
// Checked once per second.
// ATH64: runtime flag files removed — compile-time switches only. Kept as a
// constant so the call sites stay unchanged (always "flag absent").
static inline bool PerfDbgFlagFile(const char*, DWORD&, bool&)
{
	return false;
}

void CPythonCharacterManager::UpdateTransform()
{
#ifdef AMERIA_PROBES_ON
	CXfProbe _xf;
#endif
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=timeGetTime();
	DWORD t2=timeGetTime();
#endif

	CInstanceBase * pMainInstance = GetMainInstancePtr();
	if (pMainInstance)
	{
		CPythonBackground& rkBG=CPythonBackground::Instance();
		for (TCharacterInstanceMap::iterator i = m_kAliveInstMap.begin(); i != m_kAliveInstMap.end(); ++i)
		{
			CInstanceBase * pSrcInstance = i->second;

#ifdef ENABLE_FIX_MOBS_LAG
			// PvP: CheckAdvancing pentru PC doar cand ataca (altfel treci prin playeri).
			if (pSrcInstance != pMainInstance && !pSrcInstance->IsPushing() && !(pSrcInstance->IsPC() && pSrcInstance->IsAttacking()))
				continue;
#endif
			pSrcInstance->CheckAdvancing();

			// 2004.08.02.myevan.IsAttacked �� ��� �׾������� üũ�ϹǷ�,
			// ���������� �Ÿ��� ����Ǵ� IsPushing�϶��� üũ�ϵ��� �Ѵ�
			if (pSrcInstance->IsPushing())
				rkBG.CheckAdvancing(pSrcInstance);
		}
#ifdef __PERFORMANCE_CHECKER__
		t2=timeGetTime();
#endif

#ifdef __MOVIE_MODE__
		if (!m_pkInstMain->IsMovieMode())
		{
			rkBG.CheckAdvancing(m_pkInstMain);
		}
#else
		rkBG.CheckAdvancing(m_pkInstMain);
#endif
	}

#ifdef __PERFORMANCE_CHECKER__
	DWORD t3=timeGetTime();
#endif
	XF_MARK(XF_ADV);

	{
		// Mounted PCs / giant attaches / multi-LOD stay fully serial (stack + CopyMotion
		// history). Plain enemies (no horse, single-LOD GR2) split into:
		//   serial  TransformPrepare (state, motion switches, LOD flags)
		//   PARALLEL INSTANCEBASE_TransformParallelBody (LOD AniFPS, Granny clock
		//           under CGrannyApiLock, position/world matrix, collision points)
		//   serial  INSTANCEBASE_TransformSerialTail (attached FX, SpherePack, attr)
#if defined(ENABLE_MT_ACTOR_TRANSFORM) && ENABLE_MT_ACTOR_TRANSFORM \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		static std::vector<CActorInstance*> s_kParXform;
		s_kParXform.clear();
		s_kParXform.reserve(m_kAliveInstMap.size());
		// Mounted remote PCs: horse+rider body on one worker (was 100% serial —
		// ~2.4 ms for 500 riders). Prepare (seat ease) and tails stay on main.
		static std::vector<CActorInstance*> s_kParMounted;
		s_kParMounted.clear();
#endif
		for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
		{
			CInstanceBase * pInstance = itor->second;
			if (!pInstance)
				continue;
#if defined(ENABLE_METIN_INSTANCED_FX) && defined(METIN_INSTANCED_SKIP_DEFORM) && METIN_INSTANCED_SKIP_DEFORM
			// Static stones: Transform early-outs; skip call when FX not shown.
			if (pInstance->IsMetinStaticPoseReady()
				&& !pInstance->GetEffectStatus()
				&& pInstance->GetGraphicThingInstanceRef().GetQueueElement() != 1)
				continue;
#endif
#if defined(ENABLE_MT_ACTOR_TRANSFORM) && ENABLE_MT_ACTOR_TRANSFORM \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
			if (pInstance != pMainInstance
				&& (pInstance->IsEnemy() || pInstance->IsPet()
					|| (pInstance->GetRace() >= 34001 && pInstance->GetRace() <= 34099))
				&& !pInstance->IsPC() && !pInstance->IsStone() && !pInstance->IsPoly()
				&& !pInstance->IsMountingHorse() && !pInstance->IsAlwaysRender())
			{
				if (!pInstance->TransformPrepare())
				{
					XF_COUNT_INC(g_xfSkip);
					continue;
				}
				CActorInstance& rkActor = pInstance->GetGraphicThingInstanceRef();
				if (rkActor.CanTransformParallel())
				{
					XF_COUNT_INC(g_xfPar);
					s_kParXform.push_back(&rkActor);
				}
				else
				{
					XF_COUNT_INC(g_xfSerFallback);
					rkActor.INSTANCEBASE_Transform();
				}
				continue;
			}
#ifndef ENABLE_MT_MOUNTED_PC_TRANSFORM
#define ENABLE_MT_MOUNTED_PC_TRANSFORM 1
#endif
#if ENABLE_MT_MOUNTED_PC_TRANSFORM
			static DWORD s_dwMtMountFlagT = 0;
			static bool s_bMtMountOff = false;
			if (!PerfDbgFlagFile("logs/off_mt_mount.flag", s_dwMtMountFlagT, s_bMtMountOff)
				&& pInstance != pMainInstance
				&& pInstance->IsPC() && !pInstance->IsPoly()
				&& pInstance->IsMountingHorse()
				&& !pInstance->IsAlwaysRender())
			{
				if (!pInstance->TransformPrepare())
				{
					XF_COUNT_INC(g_xfSkip);
					continue;
				}
				CActorInstance& rkActor = pInstance->GetGraphicThingInstanceRef();
				if (rkActor.CanTransformParallelMounted())
				{
					XF_COUNT_INC(g_xfPar);
					rkActor.INSTANCEBASE_TransformMountedPrepare();
					s_kParMounted.push_back(&rkActor);
				}
				else
				{
					XF_COUNT_INC(g_xfSerFallback);
					rkActor.INSTANCEBASE_Transform();
				}
				continue;
			}
#endif
#endif
			XF_COUNT_INC(g_xfFull);
			pInstance->Transform();
		}
		XF_MARK(XF_SERIAL);
#if defined(ENABLE_MT_ACTOR_TRANSFORM) && ENABLE_MT_ACTOR_TRANSFORM \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		if (!s_kParXform.empty() || !s_kParMounted.empty())
		{
			CActorInstance** pp = s_kParXform.data();
			CActorInstance** pm = s_kParMounted.data();
			const uint32_t n = (uint32_t)s_kParXform.size();
			const uint32_t nm = (uint32_t)s_kParMounted.size();
			CPerfSceneJobs* pJobs = CPerfSystem::Instance().IsInitialized()
				? CPerfSystem::Instance().SceneJobs() : nullptr;
			// One index space: [0,n) plain actors, [n,n+nm) mounted riders.
			auto body = [pp, pm, n](uint32_t begin, uint32_t end)
			{
				for (uint32_t i = begin; i < end; ++i)
				{
					if (i < n)
						pp[i]->INSTANCEBASE_TransformParallelBody();
					else
						pm[i - n]->INSTANCEBASE_TransformMountedBody();
				}
			};
			const uint32_t total = n + nm;
			if (pJobs && total >= 64)
				pJobs->Queue().ParallelFor(total, 32, body);
			else
				body(0, total);
			XF_MARK(XF_PAR);
			for (uint32_t i = 0; i < n; ++i)
				pp[i]->INSTANCEBASE_TransformSerialTail();
			for (uint32_t i = 0; i < nm; ++i)
				pm[i]->INSTANCEBASE_TransformMountedTail();
		}
#endif
		XF_MARK(XF_TAIL);
	}

#ifdef __PERFORMANCE_CHECKER__
	DWORD t4=timeGetTime();
#endif

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_chrmgr_updatetransform.txt", "w");

		if (t4-t1>5)
		{
			fprintf(fp, "CUT.Total %d (Time %f, Alive %d, Dead %d)\n",
				t4-t1, ELTimer_GetMSec()/1000.0f,
				m_kAliveInstMap.size(),
				m_kDeadInstList.size());
			fprintf(fp, "CUT.ChkAdvInst %d\n", t2-t1);
			fprintf(fp, "CUT.ChkAdvBG %d\n", t3-t2);
			fprintf(fp, "CUT.Trans %d\n", t4-t3);

			fprintf(fp, "-------------------------------- \n");
			fflush(fp);
		}

		fflush(fp);
	}
#endif
}
namespace
{
	LONGLONG s_delStatTicks = 0;
	unsigned s_delStatCount = 0;
	unsigned s_delStatFrameMax = 0;
	LONGLONG s_qpcFreq = 0;
	LONGLONG s_lifeCreateTicks = 0;
	unsigned s_lifeCreates = 0;
	LONGLONG s_lifeDeleteTicks = 0;
	unsigned s_lifeDeletes = 0;

	inline LONGLONG DelQpcFreq()
	{
		if (!s_qpcFreq)
		{
			LARGE_INTEGER f;
			QueryPerformanceFrequency(&f);
			s_qpcFreq = f.QuadPart ? f.QuadPart : 1;
		}
		return s_qpcFreq;
	}

	inline void DelStatAdd(LONGLONG ticks)
	{
		s_delStatTicks += ticks;
		++s_delStatCount;
		s_lifeDeleteTicks += ticks;
		++s_lifeDeletes;
	}
}

LONGLONG CPythonCharacterManager::DeleteBudget_Now()
{
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return t.QuadPart;
}

bool CPythonCharacterManager::DeleteBudget_Over(LONGLONG qpcStart, double ms)
{
	return (double)(DeleteBudget_Now() - qpcStart) * 1000.0 / (double)DelQpcFreq() >= ms;
}

void CPythonCharacterManager::LifetimeStats_Get(LONGLONG* pCreateTicks, unsigned* pCreates, LONGLONG* pDeleteTicks, unsigned* pDeletes)
{
	if (pCreateTicks) *pCreateTicks = s_lifeCreateTicks;
	if (pCreates) *pCreates = s_lifeCreates;
	if (pDeleteTicks) *pDeleteTicks = s_lifeDeleteTicks;
	if (pDeletes) *pDeletes = s_lifeDeletes;
}

void CPythonCharacterManager::DeleteStats_NoteBatch(unsigned n)
{
	if (n > s_delStatFrameMax)
		s_delStatFrameMax = n;
}

void CPythonCharacterManager::DeleteStats_Consume(unsigned* pCount, double* pMs, unsigned* pMaxFrame)
{
	if (pCount) *pCount = s_delStatCount;
	if (pMs) *pMs = (double)s_delStatTicks * 1000.0 / (double)DelQpcFreq();
	if (pMaxFrame) *pMaxFrame = s_delStatFrameMax;
	s_delStatTicks = 0;
	s_delStatCount = 0;
	s_delStatFrameMax = 0;
}

void CPythonCharacterManager::UpdateDeleting()
{
	// Faded-out instances are destroyed at most ~1.5 ms per frame (min 2): a
	// crowd leaving at once used to tear down hundreds of actors in one frame.
	const LONGLONG qpcStart = DeleteBudget_Now();
	unsigned nDeleted = 0;
	TCharacterInstanceList::iterator itor = m_kDeadInstList.begin();
	for (; itor != m_kDeadInstList.end();)
	{
		CInstanceBase * pInstance = *itor;

		if (pInstance->UpdateDeleting())
		{
			++itor;
		}
		else
		{
			if (nDeleted >= 2 && DeleteBudget_Over(qpcStart, 1.5))
			{
				++itor; // fully faded: stays invisible, destroyed next frame
				continue;
			}
			const LONGLONG t0 = DeleteBudget_Now();
			CInstanceBase::Delete(pInstance);
			DelStatAdd(DeleteBudget_Now() - t0);
			++nDeleted;
			itor = m_kDeadInstList.erase(itor);
		}
	}
	DeleteStats_NoteBatch(nDeleted);
}

struct FCharacterManagerCharacterInstanceDeform
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->Deform();
		//pInstance->Update();
	}
};
struct FCharacterManagerCharacterInstanceListDeform
{
	inline void operator () (CInstanceBase * pInstance)
	{
		pInstance->Deform();
	}
};

unsigned CPythonCharacterManager::GetAliveEntityCount() const
{
	return static_cast<unsigned>(m_kAliveInstMap.size());
}

#ifdef AMERIA_PROBES_ON
// 1 Hz split of CPythonCharacterManager::Deform -> logs/deform_probe.txt
namespace
{
	enum EDefPhase { DP_COLLECT, DP_MOUNT, DP_PREP, DP_PRESAMPLE, DP_SERIAL, DP_FLUSH, DP_COUNT };
	LONGLONG g_dpTicks[DP_COUNT] = {};
	unsigned g_dpFrames = 0;
	unsigned g_dpPresampled = 0;
	DWORD g_dpLastFlush = 0;

	inline LONGLONG DpNow()
	{
		LARGE_INTEGER li;
		QueryPerformanceCounter(&li);
		return li.QuadPart;
	}

	struct CDefProbe
	{
		LONGLONG t;
		CDefProbe() : t(DpNow())
		{
			++g_dpFrames;
			const DWORD now = GetTickCount();
			if (g_dpLastFlush == 0)
				g_dpLastFlush = now;
			else if (now - g_dpLastFlush >= 1000)
			{
				g_dpLastFlush = now;
				LARGE_INTEGER liF;
				QueryPerformanceFrequency(&liF);
				const double toMs = 1000.0 / (double)liF.QuadPart;
				const unsigned fr = g_dpFrames ? g_dpFrames : 1;
				FILE* fp = fopen("logs/deform_probe.txt", "a");
				if (fp)
				{
					static const char* kNames[DP_COUNT] = { "collect", "mount", "prep", "presample", "serial", "flush" };
					fprintf(fp, "==== frames=%u presampled/frame=%.1f\n", fr, (double)g_dpPresampled / fr);
					for (int i = 0; i < DP_COUNT; ++i)
						fprintf(fp, "  %-9s ms/frame=%7.2f\n", kNames[i], (double)g_dpTicks[i] * toMs / fr);
					fclose(fp);
				}
				for (int i = 0; i < DP_COUNT; ++i)
					g_dpTicks[i] = 0;
				g_dpFrames = 0;
				g_dpPresampled = 0;
			}
		}
		void Mark(int ph)
		{
			const LONGLONG n = DpNow();
			g_dpTicks[ph] += n - t;
			t = n;
		}
		~CDefProbe() { Mark(DP_FLUSH); }
	};
}
#define DP_MARK(ph) _dp.Mark(ph)
#else
#define DP_MARK(ph) ((void)0)
#endif

// v120: always-on split of CPythonCharacterManager::Deform for perf_bench
// ("defsplit" line). Cheap (7 QPC per frame). Phases = the old probe phases.
namespace
{
	struct SDefSplitAcc
	{
		LONGLONG ticks[6];
		unsigned frames;
		unsigned presampled;
		unsigned serialInst;
	};
	SDefSplitAcc g_defSplit = {};

	void DefSplitReport(char* out, size_t outSize, unsigned frames)
	{
		if (out && outSize && g_defSplit.frames)
		{
			LARGE_INTEGER f;
			QueryPerformanceFrequency(&f);
			const double fr = (double)g_defSplit.frames;
			const double k = f.QuadPart > 0 ? 1000.0 / (double)f.QuadPart / fr : 0.0;
			_snprintf(out, outSize,
				"defsplit(ms/frame): collect=%.3f mount=%.3f prep=%.3f presample=%.3f serial=%.3f flush=%.3f | presampled=%.0f deformCalls=%.0f",
				g_defSplit.ticks[0] * k, g_defSplit.ticks[1] * k, g_defSplit.ticks[2] * k,
				g_defSplit.ticks[3] * k, g_defSplit.ticks[4] * k, g_defSplit.ticks[5] * k,
				g_defSplit.presampled / fr, g_defSplit.serialInst / fr);
			out[outSize - 1] = '\0';
		}
		(void)frames;
		g_defSplit = SDefSplitAcc();
	}
	const bool g_defSplitReg = (PerfBench_ExtraProvider5() = &DefSplitReport, true);

	struct CDefSplitScope
	{
		LONGLONG last;
		int seg;
		CDefSplitScope() : seg(0)
		{
			(void)g_defSplitReg;
			LARGE_INTEGER t;
			QueryPerformanceCounter(&t);
			last = t.QuadPart;
			++g_defSplit.frames;
		}
		// Closes every phase up to `toSeg` (phases skipped by #if get 0).
		void Mark(int toSeg)
		{
			LARGE_INTEGER t;
			QueryPerformanceCounter(&t);
			if (toSeg >= 0 && toSeg < 6)
				g_defSplit.ticks[toSeg] += t.QuadPart - last;
			last = t.QuadPart;
			seg = toSeg + 1;
		}
		~CDefSplitScope()
		{
			Mark(5);
		}
	};
}
#define DS_MARK(seg) _ds.Mark(seg)

void CPythonCharacterManager::Deform()
{
	CDefSplitScope _ds;
	PROFILE_COUNTER_ADD(PROF_COUNTER_VISIBLE_DEFORM_CHARS, m_kAliveInstMap.size() + m_kDeadInstList.size());
#ifdef AMERIA_PROBES_ON
	CDefProbe _dp;
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	CPerfSystem::Instance().Telemetry().BeginScope(SPerfScopeId::kDeform);
#endif

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Pre-mark same-mesh groups (>=2) so Deform skips CS (VS instanced path).
	// Select/Login/Loading: intro camera ≠ game Frustum — skip VS_INST so solo
	// CS/Render draws the select PC (WasInstanced + WellBehind hid the body).
	const bool bGamePhaseVS =
		(CPythonNetworkStream::Instance().GetPhaseName() == "Game")
		&& !CPythonNetworkStream::Instance().IsDensePackTeardownActive();
	// Sticky SkipCS purge once when leaving Game (Select/Login/Loading). Do NOT
	// Show()+MarkPoseDirty every frame — that forced leftover PCs visible and
	// shard-exploded the intro mesh.
	static bool s_bIntroSkipCSPurged = false;
	if (!bGamePhaseVS)
	{
		CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
		CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
		if (!s_bIntroSkipCSPurged)
		{
			s_bIntroSkipCSPurged = true;
			for (const auto& entry : m_kAliveInstMap)
			{
				CInstanceBase* pInst = entry.second;
				if (!pInst || !pInst->IsPC() || pInst->IsPoly())
					continue;
				CActorInstance& rkA = pInst->GetGraphicThingInstanceRef();
				const DWORD lodN = rkA.GetLODControllerCount();
				for (DWORD i = 0; i < lodN; ++i)
				{
					CGrannyLODController* pLod = rkA.GetLODControllerPointer(i);
					if (!pLod || !pLod->isModelInstance())
						continue;
					CGrannyModelInstance* pMI = pLod->GetModelInstance();
					if (!pMI)
						continue;
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
#ifdef ENABLE_MESH_DEFORM_CS
					pMI->SetSkipMeshDeformCS(false);
					pMI->SetSkipDeformMeshRender(false);
					pMI->SetSkipRigidMeshRender(false);
#endif
					pMI->MarkPoseDirty();
				}
			}
		}
	}
	else
	{
		s_bIntroSkipCSPurged = false;
	}
	{
		CMobSkinnedInstancedRenderer* pMob = nullptr;
		CPlayerSkinnedInstancedRenderer* pPlayer = nullptr;
		if (bGamePhaseVS && CMobSkinnedInstancedRenderer::Instance().IsActive())
		{
			pMob = &CMobSkinnedInstancedRenderer::Instance();
			pMob->ResetFrame();
		}
		if (bGamePhaseVS && CPlayerSkinnedInstancedRenderer::Instance().IsActive())
		{
			pPlayer = &CPlayerSkinnedInstancedRenderer::Instance();
			pPlayer->ResetFrame();
		}
		if (pMob || pPlayer)
		{
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
			const bool bNeedPlayerCollect = pPlayer ? pPlayer->BeginCollectPass() : false;
			const bool bNeedMobCollect = true; // mob packs change often — always Collect
#else
			const bool bNeedPlayerCollect = true;
			const bool bNeedMobCollect = true;
#endif
			if (bNeedPlayerCollect || bNeedMobCollect)
			{
				// VS_INST Collect MUST stay serial: Collect/SetLockHighestMeshLOD touch
				// shared maps + LOD state. MT GatherCollectDigests→Collect hung when mobs
				// entered view (Not Responding). Cull/shadow/sort still use the job pool.
				for (const auto& entry : m_kAliveInstMap)
				{
					if (!entry.second)
						continue;
					const bool bPC =
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
						(entry.second->IsPC() && !entry.second->IsPoly());
#else
						false;
#endif
					const bool bEnemy =
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
						(entry.second->IsEnemy() && !entry.second->IsPC() && !entry.second->IsStone());
#else
						false;
#endif
					const bool bPet =
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
						// Include npc_pet races (34001 Fire Phoenix) — IsPet() alone
						// misses TYPE_NPC pets → Collect never ran (solo deform storm).
						((entry.second->IsPet()
#ifdef ENABLE_NEW_PET_SYSTEM
							|| entry.second->IsNewPet()
#endif
							|| (entry.second->GetRace() >= 34001 && entry.second->GetRace() <= 34099))
							&& !entry.second->IsPC() && !entry.second->IsStone());
#else
						false;
#endif
					if (bEnemy && pMob && bNeedMobCollect)
						pMob->Collect(entry.second);
					else if ((bPC || bPet) && pPlayer && bNeedPlayerCollect
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
						&& pPlayer->ShouldCollectInstance(entry.second)
#endif
						)
						pPlayer->Collect(entry.second);
				}
			}
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
			if (pPlayer)
				pPlayer->EndCollectPass();
#endif
			// Do NOT Collect m_kDeadInstList here — Render Flush only sees alive.
			if (pMob)
				pMob->PreMarkSkipDeformCS();
			if (pPlayer)
				pPlayer->PreMarkSkipDeformCS();
		}
	}
#endif

	DP_MARK(DP_COLLECT);
	DS_MARK(0);
	// Idle identical mounts → 1 Granny donor pose (horse body only). Riders never share.
	// Locale ENABLE_MOUNT_SHARED_POSE=0 (spike history); PerfSys Extreme/Heavy re-enables
	// WAIT-only path — same as IdlePoseBank but by GR2 across all SkinKeys.
#if (defined(ENABLE_MOUNT_SHARED_POSE) && ENABLE_MOUNT_SHARED_POSE) \
	|| (defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM)
	{
		// Always clear sticky SkipSharedPose — leaving marks when policy turns OFF
		// froze WAIT horses (trepidație) and spiked meshes on leave.
		static std::vector<CGrannyModelInstance*> s_mountSharedMarked;
		for (CGrannyModelInstance* pMI : s_mountSharedMarked)
		{
			if (!pMI)
				continue;
			pMI->SetSkipSharedPoseDeform(false);
			pMI->SetSharedPoseDonor(nullptr);
		}
		s_mountSharedMarked.clear();

#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		const bool bPerfMountShare = CPerfSystem::Instance().IsInitialized()
			&& CPerfSystem::Instance().WantMountSharedPose();
#else
		const bool bPerfMountShare = false;
#endif
#if defined(ENABLE_MOUNT_SHARED_POSE) && ENABLE_MOUNT_SHARED_POSE
		const bool bLocaleMountShare = true;
#else
		const bool bLocaleMountShare = false;
#endif
		if (bLocaleMountShare || bPerfMountShare)
		{
#ifndef MOUNT_SHARED_POSE_MIN
#define MOUNT_SHARED_POSE_MIN 8
#endif
			uint32_t mountShareMin = (uint32_t)MOUNT_SHARED_POSE_MIN;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
			if (bPerfMountShare)
			{
				const uint32_t bankMin = CPerfSystem::Instance().GetMountPoseBankMin();
				mountShareMin = (bankMin > 0) ? bankMin : 3u;
			}
#endif
			struct SMountPoseCand
			{
				CActorInstance* pHorse;
				CGrannyModelInstance* pMainMI;
			};
			std::unordered_map<CGrannyModel*, std::vector<SMountPoseCand>> byModel;
			byModel.reserve(64);

			for (const auto& entry : m_kAliveInstMap)
			{
				CInstanceBase* pInst = entry.second;
				if (!pInst || !pInst->IsMountingHorse())
					continue;
				if (!pInst->IsWaiting() || pInst->IsWalking() || pInst->IsAttacking() || pInst->IsDead())
					continue;
				CActorInstance* pHorse = pInst->GetHorseActorPtr();
				if (!pHorse || !pHorse->IsWaiting())
					continue;
				CGrannyLODController* pLod = pHorse->GetLODControllerPointer((DWORD)CRaceData::PART_MAIN);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI || !pMI->GetModel() || pMI->IsEmpty())
					continue;
				byModel[pMI->GetModel()].push_back(SMountPoseCand{ pHorse, pMI });
			}

			for (auto& kv : byModel)
			{
				auto& cands = kv.second;
				if (cands.size() < (size_t)mountShareMin)
					continue;
				// Donor must be a live pose source — never a SkipSharedPose follower (cycle → SO).
				CGrannyModelInstance* pDonor = nullptr;
				CActorInstance* pDonorHorse = nullptr;
				for (const SMountPoseCand& c : cands)
				{
					if (c.pMainMI && !c.pMainMI->IsSkipSharedPoseDeform())
					{
						pDonor = c.pMainMI;
						pDonorHorse = c.pHorse;
						break;
					}
				}
				if (!pDonor)
				{
					pDonor = cands[0].pMainMI;
					pDonorHorse = cands[0].pHorse;
				}
				if (!pDonor)
					continue;
				pDonor->SetSkipSharedPoseDeform(false);
				pDonor->SetSharedPoseDonor(nullptr);
				for (size_t i = 0; i < cands.size(); ++i)
				{
					if (cands[i].pMainMI == pDonor || cands[i].pHorse == pDonorHorse)
						continue;
					CActorInstance* pHorse = cands[i].pHorse;
					if (!pHorse)
						continue;
					// Mark every horse mesh LOD so Deform/Motion both skip (not only PART_MAIN).
					const DWORD lodN = pHorse->GetLODControllerCount();
					for (DWORD li = 0; li < lodN; ++li)
					{
						CGrannyLODController* pLod = pHorse->GetLODControllerPointer(li);
						if (!pLod || !pLod->isModelInstance())
							continue;
						CGrannyModelInstance* pMI = pLod->GetModelInstance();
						if (!pMI || pMI->IsEmpty())
							continue;
						pMI->SetSkipSharedPoseDeform(true);
						pMI->SetSharedPoseDonor(pDonor);
						s_mountSharedMarked.push_back(pMI);
					}
				}
			}
		}
	}
#endif
	DP_MARK(DP_MOUNT);
	DS_MARK(1);

#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	const bool bBatchCS = SHADERMANAGER.IsMeshDeformCSBatchedAvailable();
	SHADERMANAGER.ResetMeshDeformCSStats();
	if (bBatchCS)
	{
		static bool s_bMobVisDiagHooked = false;
		if (!s_bMobVisDiagHooked)
		{
			s_bMobVisDiagHooked = true;
#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG
			CGrannyModelInstance::SetMeshDeformBatchDiag(
				[](int event, UINT a, UINT b)
				{
					if (event == 1)
						MobVisDiag::OnStaleBatchBind(a);
					else if (event == 2)
						MobVisDiag::OnBatchEnqueue(false, a, (int)b, false);
					else if (event == 3)
						MobVisDiag::OnRenderNoCS(a, "no_valid_cs");
					else if (event == 4)
						MobVisDiag::OnBatchSkip(a, b);
				});
			MobVisDiag::ResetSession();
#endif
		}
		CGrannyModelInstance::SetDeferMeshDeformCS(true);
		SHADERMANAGER.BeginMeshDeformBatchFrame();
	}
#elif defined(ENABLE_MESH_DEFORM_CS)
	SHADERMANAGER.ResetMeshDeformCSStats();
#endif

#if defined(ENABLE_CHAR_PARALLEL_DEFORM) && ENABLE_CHAR_PARALLEL_DEFORM
	// Partition kept for telemetry / future ENABLE_MT_SHARED_POSE_DEFORM.
	// IMPORTANT (Phase 4): InstanceBase::Deform ALWAYS purges SkipSharedPoseDeform for
	// non-stones (freeze/replay history). So canParallelPoseOnly is usually empty by the
	// time Deform runs, and enabling worker Deform would hit Granny Sample — UNSAFE.
	// ENABLE_MT_SHARED_POSE_DEFORM stays 0 until that purge has a stable idle exception.
	static std::vector<CInstanceBase*> s_kDeformPar;
	static std::vector<CInstanceBase*> s_kDeformSer;
	s_kDeformPar.clear();
	s_kDeformSer.clear();
	s_kDeformPar.reserve(m_kAliveInstMap.size());
	s_kDeformSer.reserve(m_kAliveInstMap.size());

	// ONLY shared-pose followers (Deform = UpdateWorldMatrices, no Granny) — in theory.
	// SkipCS still runs UpdateWorldPose — Granny is NOT MT-safe (corrupts model
	// instance to 0x1 → AV in GrannyPlayControlledAnimation).
	auto canParallelPoseOnly = [](CInstanceBase* pInst) -> bool
	{
		if (!pInst)
			return false;
		if (!((pInst->IsEnemy() || pInst->IsPet()) && !pInst->IsPC() && !pInst->IsPoly() && !pInst->IsStone()))
			return false;
		CActorInstance& rkActor = pInst->GetGraphicThingInstanceRef();
		const DWORD lodCount = rkActor.GetLODControllerCount();
		bool any = false;
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI || pMI->IsEmpty())
				continue;
			any = true;
			if (!pMI->IsSkipSharedPoseDeform())
				return false;
		}
		return any;
	};

	auto pushDeformTarget = [&](CInstanceBase* pInst)
	{
		if (!pInst)
			return;
#if defined(ENABLE_METIN_INSTANCED_FX) && defined(METIN_INSTANCED_SKIP_DEFORM) && METIN_INSTANCED_SKIP_DEFORM
		if (pInst->IsStone())
		{
			// Static VTF stones: Deform is a pure early-out — skip the call ×500.
			if (pInst->IsMetinStaticPoseReady())
				return;
			pInst->Deform();
			return;
		}
#endif
		if (canParallelPoseOnly(pInst))
			s_kDeformPar.push_back(pInst);
		else
			s_kDeformSer.push_back(pInst);
	};

	for (const auto& entry : m_kAliveInstMap)
		pushDeformTarget(entry.second);
	for (CInstanceBase* pInst : m_kDeadInstList)
	{
		if (pInst && pInst->IsStone())
			continue;
		pushDeformTarget(pInst);
	}
	DP_MARK(DP_PREP);
	DS_MARK(2);

#if defined(ENABLE_MT_GRANNY_PRESAMPLE) && ENABLE_MT_GRANNY_PRESAMPLE \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	// MT Granny pre-sample: GrannySampleModelAnimationsAccelerated for every
	// dirty, self-owned (no parent bone, no shared skeleton/pose) model instance
	// on the job pool. Nothing else touches Granny during this blocking phase
	// (Update/Play/SetClock already ran). Main-thread Deform then finds the pose
	// clean and only frees completed controls under CGrannyApiLock.
	// Full animation rate kept — no Hz throttling.
	{
		static std::vector<CGrannyModelInstance*> s_kPreSample;
		s_kPreSample.clear();
		auto gatherActor = [](CActorInstance* pActor)
		{
			if (!pActor || pActor->GetFreezeModelClock())
				return;
			const DWORD lodN = pActor->GetLODControllerCount();
			for (DWORD li = 0; li < lodN; ++li)
			{
				CGrannyLODController* pLod = pActor->GetLODControllerPointer(li);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI || pMI->IsEmpty() || !pMI->CanPreSampleWorldPose())
					continue;
				s_kPreSample.push_back(pMI);
			}
		};
		auto gatherInst = [&](CInstanceBase* pInst)
		{
			if (!pInst || pInst->IsStone() || pInst->IsWellBehindCamera())
				return;
			gatherActor(&pInst->GetGraphicThingInstanceRef());
			gatherActor(pInst->GetHorseActorPtr());
		};
		for (CInstanceBase* pInst : s_kDeformPar)
			gatherInst(pInst);
		for (CInstanceBase* pInst : s_kDeformSer)
			gatherInst(pInst);

		// Dedup (shared LOD controllers / same MI reachable twice) — two workers
		// must never sample one instance.
		if (s_kPreSample.size() > 1)
		{
			std::sort(s_kPreSample.begin(), s_kPreSample.end());
			s_kPreSample.erase(std::unique(s_kPreSample.begin(), s_kPreSample.end()), s_kPreSample.end());
		}

		CPerfSceneJobs* pJobs = CPerfSystem::Instance().IsInitialized()
			? CPerfSystem::Instance().SceneJobs() : nullptr;
		const uint32_t n = (uint32_t)s_kPreSample.size();
		g_defSplit.presampled += n;
#ifdef AMERIA_PROBES_ON
		g_dpPresampled += n;
#endif
		// New stamp EVERY Deform frame (also when no waves run) so a pre-sample
		// left unconsumed by a skipped Deform can never be reused next frame.
		CGrannyModelInstance::BeginAttachPreSampleFrame();
#if defined(ATH64_POSE_BAKE) && ATH64_POSE_BAKE
		// v117: bake/validate queued pose tables (main thread, 0.4 ms budget)
		// BEFORE workers read them in PreSampleWorldPose.
		CGrannyModelInstance::PoseBakeServiceFrame();
#endif
		if (pJobs && n >= 32)
		{
			CGrannyModelInstance** pp = s_kPreSample.data();
			pJobs->Queue().ParallelFor(n, 32,
				[pp](uint32_t begin, uint32_t end)
				{
					for (uint32_t i = begin; i < end; ++i)
						pp[i]->PreSampleWorldPose();
				});

			// Bone-attached parts (rider body on horse, weapon, sash) were always
			// sampled serially on main (UpdateWorldPose: attached → resample).
			// 500 riders × body+weapon+sash was most of the "serial" bucket.
			// Sample them in dependency waves once each parent pose is final;
			// UpdateWorldPose consumes the result. Same inputs, same pose.
			static std::vector<CGrannyModelInstance*> s_kAttachCand;
			static std::vector<CGrannyModelInstance*> s_kAttachWave;
			s_kAttachCand.clear();
			auto gatherAttachActor = [](CActorInstance* pActor)
			{
				if (!pActor || pActor->GetFreezeModelClock())
					return;
				const DWORD lodN = pActor->GetLODControllerCount();
				for (DWORD li = 0; li < lodN; ++li)
				{
					CGrannyLODController* pLod = pActor->GetLODControllerPointer(li);
					if (!pLod || !pLod->isModelInstance())
						continue;
					CGrannyModelInstance* pMI = pLod->GetModelInstance();
					if (!pMI || pMI->IsEmpty() || !pMI->GetParentModelInstance())
						continue;
					s_kAttachCand.push_back(pMI);
				}
			};
			auto gatherAttachInst = [&](CInstanceBase* pInst)
			{
				if (!pInst || pInst->IsStone() || pInst->IsWellBehindCamera())
					return;
				gatherAttachActor(&pInst->GetGraphicThingInstanceRef());
				gatherAttachActor(pInst->GetHorseActorPtr());
			};
			for (CInstanceBase* pInst : s_kDeformPar)
				gatherAttachInst(pInst);
			for (CInstanceBase* pInst : s_kDeformSer)
				gatherAttachInst(pInst);
			if (s_kAttachCand.size() > 1)
			{
				std::sort(s_kAttachCand.begin(), s_kAttachCand.end());
				s_kAttachCand.erase(std::unique(s_kAttachCand.begin(), s_kAttachCand.end()), s_kAttachCand.end());
			}
			// rider body → weapon/sash → (rare) third level
			static DWORD s_dwAttachFlagT = 0;
			static bool s_bAttachPreOff = false;
			if (PerfDbgFlagFile("logs/off_attach_presample.flag", s_dwAttachFlagT, s_bAttachPreOff))
				s_kAttachCand.clear();
			for (int wave = 0; wave < 3 && !s_kAttachCand.empty(); ++wave)
			{
				s_kAttachWave.clear();
				size_t keep = 0;
				for (size_t i = 0; i < s_kAttachCand.size(); ++i)
				{
					CGrannyModelInstance* pMI = s_kAttachCand[i];
					if (pMI->CanPreSampleAttachedPose())
						s_kAttachWave.push_back(pMI);
					else
						s_kAttachCand[keep++] = pMI; // parent not final yet → next wave
				}
				s_kAttachCand.resize(keep);
				const uint32_t w = (uint32_t)s_kAttachWave.size();
				if (w == 0)
					break;
#ifdef AMERIA_PROBES_ON
				g_dpPresampled += w;
#endif
				CGrannyModelInstance** pw = s_kAttachWave.data();
				pJobs->Queue().ParallelFor(w, 32,
					[pw](uint32_t begin, uint32_t end)
					{
						for (uint32_t i = begin; i < end; ++i)
							pw[i]->PreSampleAttachedPose();
					});
			}
		}
	}
#endif

	DP_MARK(DP_PRESAMPLE);
	DS_MARK(3);
	if (!s_kDeformPar.empty() || !s_kDeformSer.empty())
	{
#ifdef ENABLE_MESH_DEFORM_CS
		CGrannyModelInstance::SetDeferMeshDeformCS(true);
#endif
		// Always serial Deform. ENABLE_MT_SHARED_POSE_DEFORM is intentionally OFF:
		// InstanceBase clears SkipSharedPose before OnDeform, so "par" list is not a
		// real UpdateWorldMatrices-only path; parallel would race Granny binding_cache.
#if defined(ENABLE_MT_SHARED_POSE_DEFORM) && ENABLE_MT_SHARED_POSE_DEFORM
#error "ENABLE_MT_SHARED_POSE_DEFORM requires a stable SkipSharedPose keep-path in InstanceBase::Deform before enabling worker Deform"
#endif
		for (CInstanceBase* pInst : s_kDeformPar)
			pInst->Deform();
		for (CInstanceBase* pInst : s_kDeformSer)
			pInst->Deform();
		DP_MARK(DP_SERIAL);
		DS_MARK(4);
		g_defSplit.serialInst += (unsigned)(s_kDeformPar.size() + s_kDeformSer.size());

#ifdef ENABLE_MESH_DEFORM_CS
		auto flushInst = [](CInstanceBase* pInst)
		{
			if (!pInst)
				return;
			pInst->GetGraphicThingInstanceRef().FlushDeferredMeshDeformCS();
			if (CActorInstance* pHorse = pInst->GetHorseActorPtr())
				pHorse->FlushDeferredMeshDeformCS();
		};
		for (CInstanceBase* pInst : s_kDeformPar)
			flushInst(pInst);
		for (CInstanceBase* pInst : s_kDeformSer)
			flushInst(pInst);
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		if (SHADERMANAGER.IsMeshDeformCSBatchedAvailable())
		{
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
			CPerfSystem::Instance().Telemetry().BeginScope(SPerfScopeId::kGpuSkin);
#endif
			SHADERMANAGER.FlushMeshDeformBatch();
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
			CPerfSystem::Instance().Telemetry().EndScope(SPerfScopeId::kGpuSkin);
#endif
#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG
			{
				const auto& st = SHADERMANAGER.GetMeshDeformCSStats();
				MobVisDiag::OnBatchFlush(st.batchEntities, st.batchDispatches, st.batchGroups);
			}
#endif
		}
#endif
		CGrannyModelInstance::SetDeferMeshDeformCS(false);
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		CPerfSystem::Instance().Telemetry().EndScope(SPerfScopeId::kDeform);
#endif
		return;
	}
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	CPerfSystem::Instance().Telemetry().EndScope(SPerfScopeId::kDeform);
#endif
	return;
#endif

	std::for_each(m_kAliveInstMap.begin(), m_kAliveInstMap.end(), FCharacterManagerCharacterInstanceDeform());
	std::for_each(m_kDeadInstList.begin(), m_kDeadInstList.end(), FCharacterManagerCharacterInstanceListDeform());

#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	if (bBatchCS)
	{
		for (const auto& entry : m_kAliveInstMap)
		{
			if (!entry.second)
				continue;
			entry.second->GetGraphicThingInstanceRef().FlushDeferredMeshDeformCS();
			if (CActorInstance* pHorse = entry.second->GetHorseActorPtr())
				pHorse->FlushDeferredMeshDeformCS();
		}
		for (CInstanceBase* pInst : m_kDeadInstList)
		{
			if (!pInst)
				continue;
			pInst->GetGraphicThingInstanceRef().FlushDeferredMeshDeformCS();
			if (CActorInstance* pHorse = pInst->GetHorseActorPtr())
				pHorse->FlushDeferredMeshDeformCS();
		}
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		CPerfSystem::Instance().Telemetry().BeginScope(SPerfScopeId::kGpuSkin);
#endif
		SHADERMANAGER.FlushMeshDeformBatch();
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		CPerfSystem::Instance().Telemetry().EndScope(SPerfScopeId::kGpuSkin);
#endif
#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG
		{
			const auto& st = SHADERMANAGER.GetMeshDeformCSStats();
			MobVisDiag::OnBatchFlush(st.batchEntities, st.batchDispatches, st.batchGroups);
		}
#endif
		CGrannyModelInstance::SetDeferMeshDeformCS(false);
		for (const auto& entry : m_kAliveInstMap)
		{
			if (entry.second)
				entry.second->GetGraphicThingInstanceRef().SetMeshDeformBatchAllowed(false);
		}
		for (CInstanceBase* pInst : m_kDeadInstList)
		{
			if (pInst)
				pInst->GetGraphicThingInstanceRef().SetMeshDeformBatchAllowed(false);
		}
	}
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	CPerfSystem::Instance().Telemetry().EndScope(SPerfScopeId::kDeform);
#endif
}




bool CPythonCharacterManager::OLD_GetPickedInstanceVID(DWORD* pdwPickedActorID)
{
	if (!m_pkInstPick)
		return false;

	*pdwPickedActorID=m_pkInstPick->GetVirtualID();
	return true;
}

CInstanceBase * CPythonCharacterManager::OLD_GetPickedInstancePtr()
{
	return m_pkInstPick;
}

Vector2 & CPythonCharacterManager::OLD_GetPickedInstPosReference()
{
	return m_v2PickedInstProjPos;
}

bool CPythonCharacterManager::IsRegisteredVID(DWORD dwVID)
{
	if (m_kAliveInstMap.end()==m_kAliveInstMap.find(dwVID))
		return false;

	return true;
}

bool CPythonCharacterManager::IsAliveVID(DWORD dwVID)
{
	return m_kAliveInstMap.find(dwVID)!=m_kAliveInstMap.end();
}

bool CPythonCharacterManager::IsDeadVID(DWORD dwVID)
{
	for (TCharacterInstanceList::iterator f=m_kDeadInstList.begin(); f!=m_kDeadInstList.end(); ++f)
	{
		if ((*f)->GetVirtualID()==dwVID)
			return true;
	}

	return false;
}

struct FCharacterInstanceRender
{
	inline void operator () (CInstanceBase * pInstance)
	{
		pInstance->Render();
	}
};
struct FCharacterInstanceRenderTrace
{
	inline void operator () (CInstanceBase * pInstance)
	{
		pInstance->RenderTrace();
	}
};


namespace
{
	void SortInstancesByRenderOrder(std::vector<CInstanceBase*>& rkList)
	{
		if (rkList.size() < 2)
			return;

#if defined(ENABLE_MT_ACTOR_SORT_KEYS) && ENABLE_MT_ACTOR_SORT_KEYS \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		struct SKeyed
		{
			CInstanceBase::SRenderOrderKey key;
			uint32_t idx;
		};
		static std::vector<SKeyed> s_keys;
		static std::vector<CInstanceBase*> s_sorted;
		const uint32_t n = (uint32_t)rkList.size();
		s_keys.resize(n);

		CInstanceBase** pp = rkList.data();
		SKeyed* pKeys = s_keys.data();
		CPerfSceneJobs* pJobs = CPerfSystem::Instance().SceneJobs();
		if (pJobs)
		{
			pJobs->Queue().ParallelFor(n, 64,
				[pp, pKeys](uint32_t begin, uint32_t end)
				{
					for (uint32_t i = begin; i < end; ++i)
					{
						CInstanceBase* pInst = pp[i];
						pKeys[i].idx = i;
						if (pInst)
							pKeys[i].key = pInst->GetRenderOrderKey();
						else
							pKeys[i].key = CInstanceBase::SRenderOrderKey{};
					}
				});
		}
		else
		{
			for (uint32_t i = 0; i < n; ++i)
			{
				pKeys[i].idx = i;
				pKeys[i].key = pp[i] ? pp[i]->GetRenderOrderKey() : CInstanceBase::SRenderOrderKey{};
			}
		}

		// Serial sort on POD keys — never par-sort CInstanceBase* (known AV under dense packs).
		std::sort(s_keys.begin(), s_keys.end(),
			[](const SKeyed& a, const SKeyed& b)
			{
				if (a.key < b.key)
					return true;
				if (b.key < a.key)
					return false;
				return a.idx < b.idx;
			});

		s_sorted.resize(n);
		for (uint32_t i = 0; i < n; ++i)
			s_sorted[i] = rkList[s_keys[i].idx];
		rkList.swap(s_sorted);
#else
		std::sort(rkList.begin(), rkList.end(),
			[](CInstanceBase* pkLeft, CInstanceBase* pkRight)
			{
				if (!pkLeft)
					return true;
				if (!pkRight)
					return false;
				return pkLeft->LessRenderOrder(pkRight);
			});
#endif
	}
}

// HORSEVIS probe: which render branch each NEAR mounted PC took this frame and
// whether its horse MIs were drawn by a VS_INST pack. logs/horse_probe.txt, 4 Hz.
static void HorseVisProbe(CInstanceBase* pInstance, const char* szBranch)
{
#ifdef AMERIA_PROBES_ON
	if (!pInstance || !pInstance->IsPC() || !pInstance->IsMountingHorse())
		return;
	if (pInstance->GetCachedDistanceToMain() > 900.0f)
		return;
	static DWORD s_dwWindow = 0;
	static int s_iLines = 0;
	const DWORD now = ELTimer_GetMSec();
	if (now - s_dwWindow >= 250)
	{
		s_dwWindow = now;
		s_iLines = 0;
	}
	if (++s_iLines > 12)
		return;
	CActorInstance* pHorse = pInstance->GetHorseActorPtr();
	FILE* fp = fopen("logs/horse_probe.txt", "a");
	if (!fp)
		return;
	fprintf(fp, "[%u] HORSEVIS vid=%u dist=%.0f branch=%s horse=%p", now, pInstance->GetVirtualID(),
		pInstance->GetCachedDistanceToMain(), szBranch, (void*)pHorse);
	if (pHorse)
	{
		CPlayerSkinnedInstancedRenderer& pr = CPlayerSkinnedInstancedRenderer::Instance();
		CMobSkinnedInstancedRenderer& mr = CMobSkinnedInstancedRenderer::Instance();
		fprintf(fp, " deformUpd=%d", pHorse->IsDeformUpdated() ? 1 : 0);
		const DWORD n = pHorse->GetLODControllerCount();
		for (DWORD i = 0; i < n; ++i)
		{
			CGrannyLODController* pLod = pHorse->GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
			fprintf(fp, " | lod%u mi=%p hi=%d packed=%d skipRen=%d"
#ifdef ENABLE_MESH_DEFORM_CS
				" skipCS=%d csOk=%d"
#endif
				, i, (void*)pMI, pLod->GetHighestModelInstance() == pMI ? 1 : 0,
				(pr.IsActive() && pr.WasModelInstanced(pMI)) || (mr.IsActive() && mr.WasModelInstanced(pMI)) ? 1 : 0,
				pMI->IsSkipDeformMeshRender() ? 1 : 0
#ifdef ENABLE_MESH_DEFORM_CS
				, pMI->IsSkipMeshDeformCS() ? 1 : 0,
				(pMI->IsMeshDeformCSReady() && pMI->IsMeshDeformCSHasValidOutput()) ? 1 : 0
#endif
				);
		}
		const Matrix& mh = pHorse->GetMatrix();
		const Matrix& mr2 = pInstance->GetGraphicThingInstanceRef().GetMatrix();
		fprintf(fp, " | horsePos=(%.0f,%.0f,%.0f) riderPos=(%.0f,%.0f,%.0f)",
			mh._41, mh._42, mh._43, mr2._41, mr2._42, mr2._43);
	}
	fprintf(fp, "\n");
	fclose(fp);
#else
	(void)pInstance;
	(void)szBranch;
#endif
}

// v133 Hi-Z occlusion (main camera pass only) for actors drawn solo: hidden two
// tests in a row behind buildings / hills. Never the own character, the target,
// party members or "always render" actors.
static bool __IsActorOcclusionCulled(CInstanceBase* pInstance)
{
	if (!pInstance || !SHADERMANAGER.IsInitialized() || !SHADERMANAGER.IsOcclusionPassActive())
		return false;
	if (pInstance == CPythonCharacterManager::Instance().GetMainInstancePtr() || pInstance->IsAlwaysRender())
		return false;
	const DWORD vid = pInstance->GetVirtualID();
	if (vid != 0 && vid == CPythonPlayer::Instance().GetTargetVID())
		return false;
	if (pInstance->IsPartyMember())
		return false;
	Vector3 v3Center;
	float fRadius = 0.0f;
	if (!pInstance->GetGraphicThingInstanceRef().GetBoundingSphere(v3Center, fRadius))
		return false;
	fRadius = (std::max)(fRadius * 1.3f, 120.0f);
	return SHADERMANAGER.IsOccludedCached(pInstance, v3Center.x, v3Center.y, v3Center.z, fRadius);
}

void CPythonCharacterManager::__RenderSortedAliveActorList()
{
    static std::vector<CInstanceBase*> s_kVct_pkInstAliveSort;
    s_kVct_pkInstAliveSort.clear();
    s_kVct_pkInstAliveSort.reserve(m_kAliveInstMap.size());

#ifdef ENABLE_METIN_INSTANCED_FX
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
	// Collect metin for VTF without sorting them (opaque batch — order irrelevant).
	static std::vector<CInstanceBase*> s_kVct_pkInstSortOnly;
	s_kVct_pkInstSortOnly.clear();
	s_kVct_pkInstSortOnly.reserve(m_kAliveInstMap.size());

	CMetinInstancedRenderer* pMetinInst = nullptr;
	if (CMetinInstancedRenderer::Instance().IsActive())
	{
		pMetinInst = &CMetinInstancedRenderer::Instance();
		pMetinInst->ResetFrame();
	}

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	CMobSkinnedInstancedRenderer* pMobInst = nullptr;
	CPlayerSkinnedInstancedRenderer* pPlayerInst = nullptr;
	// Select/Login intro: no VS_INST — solo Render (see Deform game-phase gate).
	const bool bGamePhaseVSRender =
		(CPythonNetworkStream::Instance().GetPhaseName() == "Game")
		&& !CPythonNetworkStream::Instance().IsDensePackTeardownActive();
	if (!bGamePhaseVSRender)
	{
		CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
		CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	}
	const bool bMobReuseDeformBatches =
		bGamePhaseVSRender
		&& CMobSkinnedInstancedRenderer::Instance().IsActive()
		&& CMobSkinnedInstancedRenderer::Instance().HasDeformBatches();
	const bool bPlayerReuseDeformBatches =
		bGamePhaseVSRender
		&& CPlayerSkinnedInstancedRenderer::Instance().IsActive()
		&& CPlayerSkinnedInstancedRenderer::Instance().HasDeformBatches();
	if (bGamePhaseVSRender && CMobSkinnedInstancedRenderer::Instance().IsActive())
	{
		pMobInst = &CMobSkinnedInstancedRenderer::Instance();
		if (bMobReuseDeformBatches)
			pMobInst->PrepareFlushFromDeform();
		else
			pMobInst->ResetFrame();
	}
	if (bGamePhaseVSRender && CPlayerSkinnedInstancedRenderer::Instance().IsActive())
	{
		pPlayerInst = &CPlayerSkinnedInstancedRenderer::Instance();
		if (bPlayerReuseDeformBatches)
			pPlayerInst->PrepareFlushFromDeform();
		else
			pPlayerInst->ResetFrame();
	}
#endif

	for (const auto& [k, v] : m_kAliveInstMap)
	{
		if (!v)
			continue;
		if (pMetinInst && v->IsStone())
		{
			pMetinInst->Collect(v);
			s_kVct_pkInstAliveSort.emplace_back(v); // still need for RenderTrace skip path
		}
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
		else if (pMobInst && (
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
				(v->IsEnemy() && !v->IsPC() && !v->IsStone())
#else
				false
#endif
				))
		{
			if (bMobReuseDeformBatches)
				s_kVct_pkInstAliveSort.emplace_back(v);
			else if (pMobInst->Collect(v))
				s_kVct_pkInstAliveSort.emplace_back(v);
			else
				s_kVct_pkInstSortOnly.emplace_back(v);
		}
		else if (pPlayerInst && (
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
				(v->IsPC() && !v->IsPoly())
#else
				false
#endif
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
				|| (v->IsPet() && !v->IsPC() && !v->IsStone())
#endif
				))
		{
			if (bPlayerReuseDeformBatches)
				s_kVct_pkInstAliveSort.emplace_back(v);
			else if (pPlayerInst->Collect(v))
				s_kVct_pkInstAliveSort.emplace_back(v);
			else
				s_kVct_pkInstSortOnly.emplace_back(v);
		}
#endif
		else
			s_kVct_pkInstSortOnly.emplace_back(v);
	}
	if (pMetinInst)
		pMetinInst->Flush();
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	if (pMobInst)
		pMobInst->Flush();
	if (pPlayerInst)
		pPlayerInst->Flush();
#endif

	// Key fill may be MT; pointer buffer sort stays serial (par on CInstanceBase* AV'd).
	SortInstancesByRenderOrder(s_kVct_pkInstSortOnly);
	// Append stones after sorted non-stones (traces / outline iteration).
	s_kVct_pkInstAliveSort.insert(s_kVct_pkInstAliveSort.begin(),
		s_kVct_pkInstSortOnly.begin(), s_kVct_pkInstSortOnly.end());
#else
    for (const auto& [k, v] : m_kAliveInstMap)
        s_kVct_pkInstAliveSort.emplace_back(v);

	SortInstancesByRenderOrder(s_kVct_pkInstAliveSort);

	if (CMetinInstancedRenderer::Instance().IsActive())
	{
		CMetinInstancedRenderer& rkMetinInst = CMetinInstancedRenderer::Instance();
		rkMetinInst.ResetFrame();
		for (CInstanceBase* pInstance : s_kVct_pkInstAliveSort)
		{
			if (pInstance && pInstance->IsStone())
				rkMetinInst.Collect(pInstance);
		}
		rkMetinInst.Flush();
	}
#endif
#else
    for (const auto& [k, v] : m_kAliveInstMap)
        s_kVct_pkInstAliveSort.emplace_back(v);

	SortInstancesByRenderOrder(s_kVct_pkInstAliveSort);
#endif

#ifdef ENABLE_DEBUG_OVERLAY
	DWORD dwRenderListCount = static_cast<DWORD>(s_kVct_pkInstAliveSort.size());
	DWORD dwRenderIndividualCount = 0;
	DWORD dwRenderMetinVtfSkipCount = 0;
	DWORD dwRenderSkinnedInstSkipCount = 0;
	DWORD dwRenderHybridLeftoverCount = 0;
	DWORD dwAlonePc = 0, dwAlonePet = 0, dwAloneMount = 0, dwAloneOther = 0;
#endif

    std::for_each(s_kVct_pkInstAliveSort.begin(),
                    s_kVct_pkInstAliveSort.end(),
                    [&](CInstanceBase* pInstance)
                    {
						// v133: actors drawn solo here (NPCs, mounts, non-batched mobs)
						// hidden behind buildings / hills are skipped. Batched actors
						// (body already drawn by VS_INST / VTF) are never split.
						{
							bool bBatched = false;
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
							const DWORD vidOcc = pInstance->GetVirtualID();
							bBatched = vidOcc != 0
								&& ((CMobSkinnedInstancedRenderer::Instance().IsActive() && CMobSkinnedInstancedRenderer::Instance().WasInstanced(vidOcc))
									|| (CPlayerSkinnedInstancedRenderer::Instance().IsActive() && CPlayerSkinnedInstancedRenderer::Instance().WasInstanced(vidOcc)));
#endif
#if defined(ENABLE_METIN_INSTANCED_FX) && defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW && defined(METIN_INSTANCED_SKIP_RENDER) && METIN_INSTANCED_SKIP_RENDER
							bBatched = bBatched || (CMetinInstancedRenderer::Instance().IsActive()
								&& CMetinInstancedRenderer::Instance().WasInstanced(pInstance->GetVirtualID()));
#endif
							if (!bBatched && __IsActorOcclusionCulled(pInstance))
								return;
						}
#ifdef ENABLE_METIN_INSTANCED_FX
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW && defined(METIN_INSTANCED_SKIP_RENDER) && METIN_INSTANCED_SKIP_RENDER
						if (CMetinInstancedRenderer::Instance().IsActive() &&
							CMetinInstancedRenderer::Instance().WasInstanced(pInstance->GetVirtualID()))
						{
#ifdef ENABLE_DEBUG_OVERLAY
							++dwRenderMetinVtfSkipCount;
							if (CMetinTraceDebug::Instance().IsEnabled() && pInstance->IsStone())
								CMetinTraceDebug::Instance().OnRender(pInstance->GetVirtualID(),
									"SKIP_INDIVIDUAL → VTF batch (RenderTrace only)");
#endif
							pInstance->RenderTrace();
							return;
						}
#endif
#endif
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
						// Skip individual draw when VS_INST Flush already drew this VID.
						{
							const DWORD vidSkip = pInstance->GetVirtualID();
							CMobSkinnedInstancedRenderer& mobInst = CMobSkinnedInstancedRenderer::Instance();
							CPlayerSkinnedInstancedRenderer& playerInst = CPlayerSkinnedInstancedRenderer::Instance();
							const bool bMobHit = mobInst.IsActive() && vidSkip != 0
#if !defined(ENABLE_SKINNED_INSTANCED_ENEMIES) || !ENABLE_SKINNED_INSTANCED_ENEMIES
								&& !(pInstance->IsEnemy() && !pInstance->IsPC() && !pInstance->IsStone())
#endif
								&& mobInst.WasInstanced(vidSkip);
							const bool bPlayerHit = playerInst.IsActive() && vidSkip != 0
								&& playerInst.WasInstanced(vidSkip);
							if (bMobHit || bPlayerHit)
							{
							const bool bRigidOk = bPlayerHit
								? playerInst.WasRigidDeferred(vidSkip)
								: mobInst.WasRigidDeferred(vidSkip);
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
							// PC: body VS_INST + hair/weapon rigid VTF when possible.
							if (pInstance->IsPC())
							{
								CActorInstance& rkActor = pInstance->GetGraphicThingInstanceRef();
								const DWORD lodCount = rkActor.GetLODControllerCount();
								const bool bSkipAttach = rkActor.GetSkipAttachParts();
								const unsigned aliveHybrid = GetAliveCharacterCount();
								const bool bRemoteExtreme = (aliveHybrid >= 200u)
									&& pInstance != GetMainInstancePtr()
									&& !pInstance->IsAlwaysRender()
									&& !pInstance->IsPoly();
#ifndef PC_GEAR_LOD_DIST_NEAR
#define PC_GEAR_LOD_DIST_NEAR 450.0f
#endif
								const float distHybrid = bRemoteExtreme
									? pInstance->GetCachedDistanceToMain() : 0.0f;
								// Far remotes under Extreme: body VS_INST only — skip sash/weapon/hair
								// hybrid that made alone≈200 / Chars 1k+ draws (chrome kept near).
								const bool bFarGearCull = bRemoteExtreme
									&& (distHybrid >= PC_GEAR_LOD_DIST_NEAR);
#if defined(ATH64_MOUNTED_SASH_BATCH) && ATH64_MOUNTED_SASH_BATCH
								// No hiding: far remote gear is drawn (VS_INST pack or solo).
								(void)bFarGearCull;
#endif
								bool anyLeft = false;
								for (DWORD i = 0; i < lodCount; ++i)
								{
									CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
									if (!pLod || !pLod->isModelInstance())
										continue;
									CGrannyModelInstance* pMI = pLod->GetModelInstance();
									if (!pMI || pMI->IsEmpty())
										continue;
									if (mobInst.WasModelInstanced(pMI) || playerInst.WasModelInstanced(pMI))
									{
#if defined(ATH64_MOUNTED_SASH_BATCH) && ATH64_MOUNTED_SASH_BATCH
										// VS_INST already drew this part's skinned meshes this frame.
										// Never draw them a 2nd time solo: weapon/sash double draw
										// (VS_INST + solo CS, same pixels) z-fought the sphere chrome
										// = the old strobe, and cost a render-time CS dispatch + draws.
										// Nothing is hidden: rigid meshes still go through solo Render.
										pMI->SetSkipDeformMeshRender(true);
										// Rigid that VTF already queued must not be drawn again solo.
										if (mobInst.WasModelRigidDeferred(pMI) || playerInst.WasModelRigidDeferred(pMI))
										{
											pMI->SetSkipRigidMeshRender(true);
											continue;
										}
										pMI->SetSkipRigidMeshRender(false);
										if (pMI->HasRigidMeshes())
											anyLeft = true;
										continue;
#else
										// VS_INST draws DEFORM only. Keep rigid for hybrid face/hair.
										// Sash/weapon are Collect-gated (solo CS) — if wrongly marked
										// WasInstanced, still force full hybrid draw (never SkipDeform).
										const bool bAttachPart =
											(int)i == (int)CRaceData::PART_WEAPON
											|| (int)i == (int)CRaceData::PART_WEAPON_LEFT
#ifdef ENABLE_SASH_SYSTEM
											|| (int)i == (int)CRaceData::PART_SASH
#endif
											;
										if (bAttachPart)
										{
											if (bFarGearCull)
											{
												pMI->SetSkipDeformMeshRender(true);
												pMI->SetSkipRigidMeshRender(true);
												continue;
											}
#ifdef ENABLE_MESH_DEFORM_CS
											if (pMI->IsSkipMeshDeformCS())
												pMI->SetSkipMeshDeformCS(false);
											if (!pMI->IsMeshDeformCSHasValidOutput())
												pMI->ForceDispatchMeshDeformCS();
#endif
											pMI->SetSkipDeformMeshRender(false);
											pMI->SetSkipRigidMeshRender(false);
											anyLeft = true;
											continue;
										}
										pMI->SetSkipDeformMeshRender(true);
										// Extreme: skip MAIN/HEAD rigid-only hybrid (face cards).
										if (bRemoteExtreme
											&& ((int)i == (int)CRaceData::PART_MAIN
												|| (int)i == (int)CRaceData::PART_HEAD))
										{
											pMI->SetSkipRigidMeshRender(true);
											continue;
										}
										if (bFarGearCull && (int)i == (int)CRaceData::PART_HAIR)
										{
											pMI->SetSkipRigidMeshRender(true);
											continue;
										}
										pMI->SetSkipRigidMeshRender(false);
										if (pMI->HasRigidMeshes()
											|| (int)i == (int)CRaceData::PART_HAIR
											|| (int)i == (int)CRaceData::PART_MAIN
											|| (int)i == (int)CRaceData::PART_HEAD)
											anyLeft = true;
										continue;
#endif
									}
									// Hair/sash/weapon not instanced — solo hybrid.
									if ((int)i == (int)CRaceData::PART_HAIR
#ifdef ENABLE_SASH_SYSTEM
										|| (int)i == (int)CRaceData::PART_SASH
#endif
										|| (int)i == (int)CRaceData::PART_WEAPON
										|| (int)i == (int)CRaceData::PART_WEAPON_LEFT)
									{
#if !(defined(ATH64_MOUNTED_SASH_BATCH) && ATH64_MOUNTED_SASH_BATCH)
										if (bFarGearCull)
										{
											pMI->SetSkipDeformMeshRender(true);
											pMI->SetSkipRigidMeshRender(true);
											continue;
										}
#endif
#ifdef ENABLE_MESH_DEFORM_CS
										if (pMI->IsSkipMeshDeformCS())
											pMI->SetSkipMeshDeformCS(false);
#endif
										pMI->SetSkipDeformMeshRender(false);
										pMI->SetSkipRigidMeshRender(false);
										anyLeft = true;
										continue;
									}
									// Only skip rigid that VTF actually queued (not all HasRigidMeshes).
									if (mobInst.WasModelRigidDeferred(pMI) || playerInst.WasModelRigidDeferred(pMI))
									{
										pMI->SetSkipRigidMeshRender(true);
										continue;
									}
#ifdef ENABLE_AURA_SYSTEM
									if (bSkipAttach && (int)i == (int)CRaceData::PART_AURA)
										continue;
#endif
									if (bSkipAttach && (int)i == (int)CRaceData::PART_ARROW_TYPE)
										continue;
									// Sash/hair/weapon/head/body always draw — never crowd-cull sash.
									anyLeft = true;
								}
								if (anyLeft)
								{
#ifdef ENABLE_DEBUG_OVERLAY
									++dwRenderHybridLeftoverCount;
#endif
									// Avoid double-draw only when BATCH_MOUNT actually drew the horse.
									// With BATCH_MOUNT=0, WasModelInstanced pointer-reuse left SkipDeform
									// stuck and the mount invisible for many seconds.
									std::vector<CGrannyModelInstance*> horseSkipClear;
#if defined(ENABLE_BATCH_MOUNT) && ENABLE_BATCH_MOUNT
									if (CActorInstance* pHorse = pInstance->GetHorseActorPtr())
									{
										const DWORD hLod = pHorse->GetLODControllerCount();
										for (DWORD hi = 0; hi < hLod; ++hi)
										{
											CGrannyLODController* pHLod = pHorse->GetLODControllerPointer(hi);
											if (!pHLod || !pHLod->isModelInstance())
												continue;
											CGrannyModelInstance* pHMI = pHLod->GetModelInstance();
											if (!pHMI || pHMI->IsEmpty())
												continue;
											if (mobInst.WasModelInstanced(pHMI) || playerInst.WasModelInstanced(pHMI))
											{
												pHMI->SetSkipDeformMeshRender(true);
												horseSkipClear.push_back(pHMI);
											}
										}
									}
#endif
									// Pet/mob VS_INST Flush leaves ForceDiffuse + b9 sticky —
									// hybrid sash/weapon solo must see a clean chrome gate.
									CGrannyMaterial::SetForceDiffuseOnly(false);
									SHADERMANAGER.SetMobForceDiffuseOnly(false);
									SHADERMANAGER.SetMeshTextureAlphaEnabled(false);
									SHADERMANAGER.SetParticleColor(0xFFFFFFFFu);
									SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
									// Force GPU blend rebind before hybrid freza/face/weapon/sash.
									SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
									SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
									SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
									SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
									SHADERMANAGER.CommitRenderState();
									// Lock after opaque setup so sash/weapon ApplySpecular keeps chrome.
									SHADERMANAGER.LockPcMeshSpecular();
									HorseVisProbe(pInstance, "hybridLeft");
									pInstance->Render();
									for (CGrannyModelInstance* pHMI : horseSkipClear)
										pHMI->SetSkipDeformMeshRender(false);
								}
								else if (pInstance->IsMountingHorse() || pInstance->GetMountVnum() != 0)
								{
									// Rider LODs not collected when mounted (ALLOW_MOUNTED_PC=0).
									// If anyLeft stayed false, still hybrid-draw sash/weapon/hair.
									bool bNeedRiderHybrid = false;
									{
										CActorInstance& rkA = pInstance->GetGraphicThingInstanceRef();
										const DWORD n = rkA.GetLODControllerCount();
										for (DWORD li = 0; li < n; ++li)
										{
											if ((int)li != (int)CRaceData::PART_HAIR
#ifdef ENABLE_SASH_SYSTEM
												&& (int)li != (int)CRaceData::PART_SASH
#endif
												&& (int)li != (int)CRaceData::PART_WEAPON
												&& (int)li != (int)CRaceData::PART_WEAPON_LEFT
												&& (int)li != (int)CRaceData::PART_MAIN)
												continue;
											CGrannyLODController* pLod = rkA.GetLODControllerPointer(li);
											if (!pLod || !pLod->isModelInstance())
												continue;
											CGrannyModelInstance* pMI = pLod->GetModelInstance();
											if (!pMI || pMI->IsEmpty())
												continue;
											if (mobInst.WasModelInstanced(pMI) || playerInst.WasModelInstanced(pMI))
												continue;
#ifdef ENABLE_MESH_DEFORM_CS
											if (pMI->IsSkipMeshDeformCS())
												pMI->SetSkipMeshDeformCS(false);
#endif
											pMI->SetSkipDeformMeshRender(false);
											pMI->SetSkipRigidMeshRender(false);
											bNeedRiderHybrid = true;
										}
									}
									if (bNeedRiderHybrid)
									{
										CGrannyMaterial::SetForceDiffuseOnly(false);
										SHADERMANAGER.SetMobForceDiffuseOnly(false);
										SHADERMANAGER.SetMeshTextureAlphaEnabled(false);
										SHADERMANAGER.SetParticleColor(0xFFFFFFFFu);
										SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
										SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
										SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
										SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
										SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
										SHADERMANAGER.CommitRenderState();
										SHADERMANAGER.LockPcMeshSpecular();
										HorseVisProbe(pInstance, "riderHybrid");
										pInstance->Render();
									}
									else
									{
										// Body fully VS_INST'd — always solo-draw horse when
										// BATCH_MOUNT=0. WasModelInstanced(pointer) reused MI*
										// from a prior PC/mob batch → horse skipped for minutes.
										CActorInstance* pHorse = pInstance->GetHorseActorPtr();
										if (pHorse)
										{
#if !defined(ENABLE_BATCH_MOUNT) || !ENABLE_BATCH_MOUNT
											pInstance->RenderMount();
#else
											bool bHorseLeft = false;
											const DWORD hLod = pHorse->GetLODControllerCount();
											for (DWORD hi = 0; hi < hLod; ++hi)
											{
												CGrannyLODController* pHLod = pHorse->GetLODControllerPointer(hi);
												if (!pHLod || !pHLod->isModelInstance())
													continue;
												CGrannyModelInstance* pHMI = pHLod->GetModelInstance();
												if (!pHMI || pHMI->IsEmpty())
													continue;
												if (!mobInst.WasModelInstanced(pHMI) && !playerInst.WasModelInstanced(pHMI))
												{
													bHorseLeft = true;
													break;
												}
											}
											HorseVisProbe(pInstance, bHorseLeft ? "bodyPacked+mountSolo" : "bodyPacked+mountPacked");
											if (bHorseLeft)
												pInstance->RenderMount();
#endif
										}
									}
								}
#ifdef ENABLE_DEBUG_OVERLAY
								++dwRenderSkinnedInstSkipCount;
#endif
								for (DWORD i = 0; i < lodCount; ++i)
								{
									CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
									if (!pLod || !pLod->isModelInstance())
										continue;
									CGrannyModelInstance* pMI = pLod->GetModelInstance();
									if (pMI)
									{
										pMI->SetSkipDeformMeshRender(false);
										pMI->SetSkipRigidMeshRender(false);
									}
								}
								pInstance->RenderTrace();
								return;
							}
#endif
							// Enemies/pets: NEVER hybrid Render after VS_INST — HasRigidMeshes on
							// bear/wolf/phoenix GR2 caused second deform/rigid draw (ghost poses).
							// Rigid stays on VTF from Flush only.
							if ((pInstance->IsEnemy() || pInstance->IsPet())
								&& !pInstance->IsPC() && !pInstance->IsStone())
							{
#ifdef ENABLE_DEBUG_OVERLAY
								++dwRenderSkinnedInstSkipCount;
#endif
								pInstance->RenderTrace();
								return;
							}

							if (bRigidOk)
							{
#ifdef ENABLE_DEBUG_OVERLAY
								++dwRenderSkinnedInstSkipCount;
#endif
								pInstance->RenderTrace();
								return;
							}

							// Hybrid fallback (non-enemy leftovers only): body instanced but
							// rigid VTF missed — skip deform only.
							CActorInstance& rkActor = pInstance->GetGraphicThingInstanceRef();
							const DWORD lodCount = rkActor.GetLODControllerCount();
							bool anyRigidLeft = false;
							for (DWORD i = 0; i < lodCount; ++i)
							{
								CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
								if (!pLod || !pLod->isModelInstance())
									continue;
								CGrannyModelInstance* pMI = pLod->GetModelInstance();
								if (!pMI)
									continue;
								if (mobInst.WasModelInstanced(pMI) || playerInst.WasModelInstanced(pMI))
									pMI->SetSkipDeformMeshRender(true);
								if (pMI->HasRigidMeshes())
									anyRigidLeft = true;
							}
							if (!anyRigidLeft)
							{
#ifdef ENABLE_DEBUG_OVERLAY
								++dwRenderSkinnedInstSkipCount;
#endif
								for (DWORD i = 0; i < lodCount; ++i)
								{
									CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
									if (!pLod || !pLod->isModelInstance())
										continue;
									CGrannyModelInstance* pMI = pLod->GetModelInstance();
									if (pMI)
										pMI->SetSkipDeformMeshRender(false);
								}
								pInstance->RenderTrace();
								return;
							}
							pInstance->Render();
#ifdef ENABLE_DEBUG_OVERLAY
							++dwRenderHybridLeftoverCount;
							++dwRenderSkinnedInstSkipCount;
#endif
							for (DWORD i = 0; i < lodCount; ++i)
							{
								CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
								if (!pLod || !pLod->isModelInstance())
									continue;
								CGrannyModelInstance* pMI = pLod->GetModelInstance();
								if (pMI)
									pMI->SetSkipDeformMeshRender(false);
							}
							pInstance->RenderTrace();
							return;
							} // if (bMobHit || bPlayerHit)
						} // skip-individual scope
#endif
#ifdef ENABLE_DEBUG_OVERLAY
						++dwRenderIndividualCount;
						if (pInstance)
						{
							if (pInstance->IsPC() && !pInstance->IsPoly())
								++dwAlonePc;
							else if (pInstance->IsMount())
								++dwAloneMount;
							else if (pInstance->IsPet()
#ifdef ENABLE_NEW_PET_SYSTEM
								|| pInstance->IsNewPet()
#endif
								|| (pInstance->GetRace() >= 34001 && pInstance->GetRace() <= 34099))
								++dwAlonePet;
							else
								++dwAloneOther;
						}
						if (CMetinTraceDebug::Instance().IsEnabled() && pInstance && pInstance->IsStone())
							CMetinTraceDebug::Instance().OnRender(pInstance->GetVirtualID(),
								"InstanceBase::Render (non-instanced / fallback)");
#endif
                        HorseVisProbe(pInstance, "normal");
                        pInstance->Render();
                        pInstance->RenderTrace();
                    }
    );

#ifdef ENABLE_DEBUG_OVERLAY
	m_dwLastRenderListCount = dwRenderListCount;
	m_dwLastRenderIndividualCount = dwRenderIndividualCount;
	m_dwLastRenderMetinVtfSkipCount = dwRenderMetinVtfSkipCount;
	m_dwLastRenderSkinnedInstSkipCount = dwRenderSkinnedInstSkipCount;
	m_dwLastRenderHybridLeftoverCount = dwRenderHybridLeftoverCount;
	m_dwLastAlonePc = dwAlonePc;
	m_dwLastAlonePet = dwAlonePet;
	m_dwLastAloneMount = dwAloneMount;
	m_dwLastAloneOther = dwAloneOther;
#endif

#ifdef ENABLE_ENTITY_OUTLINE
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
	const bool bSkipOutlinePass = WaterReflectionDebugIsReflectionPassActive();
#else
	const bool bSkipOutlinePass = false;
#endif
	CPythonPlayer& rkPlayer = CPythonPlayer::Instance();
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
	const bool bQueuePreviewActive = !rkPlayer.IsMetinQueuePreviewEmpty();
#else
	const bool bQueuePreviewActive = false;
#endif
	if (!bSkipOutlinePass && (CPythonSystem::Instance().IsEntityOutline() || bQueuePreviewActive))
	{
		const DWORD dwMainVID = rkPlayer.GetMainCharacterIndex();
		const DWORD dwTargetVID = rkPlayer.GetTargetVID();
		CInstanceBase* pHoveredInstance = OLD_GetPickedInstancePtr();
		const DWORD dwHoverVID = pHoveredInstance ? pHoveredInstance->GetVirtualID() : 0;
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
		const bool bQueueRemovePreview = rkPlayer.IsMetinQueuePreviewRemoveMode();
#endif
		const int iOutlineLimit = bQueuePreviewActive ? 64 : OUTLINE_MAX_COUNT;

		int iOutlineCount = 0;
		for (CInstanceBase* pInstance : s_kVct_pkInstAliveSort)
		{
			if (!pInstance || iOutlineCount >= iOutlineLimit)
				break;

			const DWORD dwVID = pInstance->GetVirtualID();
			CActorInstance& rkActor = pInstance->GetGraphicThingInstanceRef();
			if (dwVID == dwMainVID)
			{
				rkActor.ClearOutline();
				continue;
			}

#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
			if (rkPlayer.IsMetinQueuePreviewVID(dwVID))
			{
				rkActor.SetOutlineColor(
					bQueueRemovePreview ? OUTLINE_COLOR_METIN_QUEUE_REMOVE : OUTLINE_COLOR_METIN_QUEUE_ADD,
					OUTLINE_SCALE_METIN_QUEUE);
				pInstance->RenderOutline();
				++iOutlineCount;
				continue;
			}
#endif

			const bool bFocus = (dwHoverVID && dwVID == dwHoverVID) || (dwTargetVID && dwVID == dwTargetVID);
			if (!CPythonSystem::Instance().IsEntityOutline() || !bFocus || !pInstance->IsNPC())
			{
				rkActor.ClearOutline();
				continue;
			}

			rkActor.SetOutlineColor(OUTLINE_COLOR_TARGET, OUTLINE_SCALE_TARGET);
			pInstance->RenderOutline();
			++iOutlineCount;
		}
	}
#endif
}

void CPythonCharacterManager::__RenderSortedDeadActorList()
{
    static std::vector<CInstanceBase*> s_kVct_pkInstDeadSort;
    s_kVct_pkInstDeadSort.clear();
    s_kVct_pkInstDeadSort.reserve(m_kDeadInstList.size());

    for (auto& i : m_kDeadInstList)
    {
        s_kVct_pkInstDeadSort.push_back(i);
    }

	SortInstancesByRenderOrder(s_kVct_pkInstDeadSort);

    std::for_each(s_kVct_pkInstDeadSort.begin(),
                    s_kVct_pkInstDeadSort.end(),
                    [](CInstanceBase* pInstance)
                    {
						if (pInstance && pInstance->IsStone())
							return;
                        pInstance->Render();
                    }
    );
}

void CPythonCharacterManager::Render()
{
	RMT_SAMPLE_AGG(RenderCharacters);

	// Flare/UI BeginUI can leave cascade SRVs NULL on GPU — rebind before skinned
	// receive so combat chars don't SampleCmp garbage (red/green noise).
	// Also restore opacity — shadow cast pass zeros it; without this PC stays lit under trees.
	if (CPythonBackground::Instance().IsMapReady())
	{
		CMapOutdoor& rkMap = CPythonBackground::Instance().GetMapOutdoorRef();
		rkMap.BindDx11CascadeShadows();
		if (SHADERMANAGER.IsInitialized())
		{
			float fOp = Frustum::Instance().shadowOpacity;
			if (Frustum::Instance().shadowType < 2)
				fOp = max(fOp, 0.88f);
			if (fOp < 0.05f)
				fOp = 0.05f;
			SHADERMANAGER.SetShadowOpacity(fOp * 120.0f);
			SHADERMANAGER.SetCharacterShadowPass(false);
			SHADERMANAGER.RestoreShadowComparisonSampler();
		}
	}

	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);
	{
		DWORD dwMainVID = CPythonPlayer::Instance().GetMainCharacterIndex();
		for (auto& [vid, pkInst] : m_kAliveInstMap)
		{
			if (pkInst && vid != dwMainVID)
			{
				if (pkInst->IsAffect(CInstanceBase::AFFECT_EUNHYEONG) || pkInst->IsAffect(CInstanceBase::AFFECT_INVISIBILITY))
					pkInst->GetGraphicThingInstanceRef().HideAllAttachingEffect();
			}
		}
	}

	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetActorMeshPass(true);
	__RenderSortedAliveActorList();
#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
	// Must run during world render — ProjectPosition needs valid 3D view/proj matrices.
	__UpdateMetinQueueScreenBounds();
#endif
	__RenderSortedDeadActorList();
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetActorMeshPass(false);

	CInstanceBase * pkPickedInst = OLD_GetPickedInstancePtr();
	if (pkPickedInst)
	{
		const Vector3 & c_rv3Position = pkPickedInst->GetGraphicThingInstanceRef().GetPosition();
		CPythonGraphic::Instance().ProjectPosition(c_rv3Position.x, c_rv3Position.y, c_rv3Position.z, &m_v2PickedInstProjPos.x, &m_v2PickedInstProjPos.y);
	}
}

#ifdef ENABLE_METIN_QUEUE_AREA_SELECTION
void CPythonCharacterManager::__UpdateMetinQueueScreenBounds()
{
	m_kMetinQueueScreenBounds.clear();

	// ProjectPosition = physical pixels; mouse/UI = logical when UIScale != 1.
	float fUIScale = 1.0f;
#ifdef ENABLE_UI_SCALE
	fUIScale = UI::CWindowManager::Instance().GetUIScale();
	if (fUIScale < 0.001f)
		fUIScale = 1.0f;
#endif

	for (TCharacterInstanceMap::const_iterator it = m_kAliveInstMap.begin(); it != m_kAliveInstMap.end(); ++it)
	{
		CInstanceBase* pkInstance = it->second;
		if (!pkInstance || !pkInstance->IsStone() || pkInstance->IsDead())
			continue;

		const Vector3& c_rPosition = pkInstance->GetGraphicThingInstanceRef().GetPosition();
		float fHeight = float(pkInstance->GetGraphicThingInstanceRef().GetHeight());
		if (fHeight < 80.0f)
			fHeight = 80.0f;

		float fBaseX, fBaseY, fCenterX, fCenterY, fTopX, fTopY;
		CPythonGraphic::Instance().ProjectPosition(c_rPosition.x, c_rPosition.y, c_rPosition.z, &fBaseX, &fBaseY);
		CPythonGraphic::Instance().ProjectPosition(c_rPosition.x, c_rPosition.y, c_rPosition.z + fHeight * 0.5f, &fCenterX, &fCenterY);
		CPythonGraphic::Instance().ProjectPosition(c_rPosition.x, c_rPosition.y, c_rPosition.z + fHeight, &fTopX, &fTopY);

#ifdef ENABLE_UI_SCALE
		if (fabsf(fUIScale - 1.0f) > 0.001f)
		{
			fBaseX /= fUIScale; fBaseY /= fUIScale;
			fCenterX /= fUIScale; fCenterY /= fUIScale;
			fTopX /= fUIScale; fTopY /= fUIScale;
		}
#endif

		const float fProjectedHeight = fabsf(fBaseY - fTopY);
		const float fRawHalfWidth = fProjectedHeight * 0.35f;
		const float fHalfWidth = fRawHalfWidth < 20.0f ? 20.0f : (fRawHalfWidth > 80.0f ? 80.0f : fRawHalfWidth);
		RECT kRect;
		kRect.left = long(fCenterX - fHalfWidth);
		kRect.right = long(fCenterX + fHalfWidth);
		kRect.top = long(fTopY < fBaseY ? fTopY : fBaseY);
		kRect.bottom = long(fTopY > fBaseY ? fTopY : fBaseY);
		m_kMetinQueueScreenBounds[it->first] = kRect;
	}
}

bool CPythonCharacterManager::GetMetinQueueScreenBounds(DWORD dwVID, RECT& rkRect) const
{
	std::map<DWORD, RECT>::const_iterator it = m_kMetinQueueScreenBounds.find(dwVID);
	if (it == m_kMetinQueueScreenBounds.end())
		return false;
	rkRect = it->second;
	return true;
}
#endif

void CPythonCharacterManager::RenderShadowMainInstance()
{
	CInstanceBase* pkInstMain=GetMainInstancePtr();
	if (pkInstMain)
		pkInstMain->RenderToShadowMap();
}

DWORD CPythonCharacterManager::GetStoneShadowSignature()
{
	DWORD dwCount = 0;
	DWORD dwHash = 0x811C9DC5u;
	for (const auto& entry : m_kAliveInstMap)
	{
		CInstanceBase* pkInst = entry.second;
		if (!pkInst || !pkInst->IsStone() || pkInst->IsDead())
			continue;
		++dwCount;
		dwHash += pkInst->GetVirtualID() * 2654435761u; // order-independent
	}
	return dwHash ^ (dwCount * 0x9E3779B1u);
}

void CPythonCharacterManager::RenderShadowStoneInstances()
{
#ifdef ENABLE_METIN_INSTANCED_FX
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
	if (Frustum::Instance().shadowType < 2)
		return;
	CMetinInstancedRenderer& rkMetinShadow = CMetinInstancedRenderer::Instance();
	rkMetinShadow.NoteShadowPassEntered();
	rkMetinShadow.BeginShadowCascade();
	CInstanceBase* pkMain = GetMainInstancePtr();
	for (const auto& entry : m_kAliveInstMap)
	{
		CInstanceBase* pkInst = entry.second;
		if (pkInst && pkInst != pkMain && pkInst->IsStone())
			rkMetinShadow.CollectShadow(pkInst);
	}
	rkMetinShadow.FlushShadow();
	for (const auto& entry : m_kAliveInstMap)
	{
		CInstanceBase* pkInst = entry.second;
		if (!pkInst || pkInst == pkMain || !pkInst->IsStone())
			continue;
		if (rkMetinShadow.WasShadowInstanced(pkInst->GetVirtualID()))
			continue;
		pkInst->RenderToShadowMap();
	}
#endif
#endif
}

struct FCharacterManagerCharacterInstanceRenderToShadowMap
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->RenderToShadowMap();
	}
};

// v125 (ATH64_SHADOW_RANGE): the caster list cache was keyed on the camera
// cell only, so people walking in while the camera stood still never cast.
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM && defined(ENABLE_PERF_SHADOW_CASTER_CACHE) && ENABLE_PERF_SHADOW_CASTER_CACHE \
	&& !(defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE)
#define ATH64_SHADOW_CASTER_CACHE_USE 1
#else
#define ATH64_SHADOW_CASTER_CACHE_USE 0
#endif

void CPythonCharacterManager::RenderShadowAllInstances()
{
	// Main player shadow must always be cast (cookie pass); overload culling applies to others only.
	CInstanceBase* pkMainAlways = GetMainInstancePtr();
	if (pkMainAlways)
		pkMainAlways->RenderToShadowMap();

#ifdef ENABLE_METIN_INSTANCED_FX
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
	// Always mark that character shadow pass ran (even if VTF not ready).
	CMetinInstancedRenderer& rkMetinShadow = CMetinInstancedRenderer::Instance();
	rkMetinShadow.NoteShadowPassEntered();
	// Low cookie: skip metin shadow VTF entirely (~9 draws) — stones remain lit without blob.
	if (Frustum::Instance().shadowType >= 2)
	{
		rkMetinShadow.BeginShadowCascade();
		for (const auto& entry : m_kAliveInstMap)
		{
			CInstanceBase* pkInst = entry.second;
			if (pkInst && pkInst != pkMainAlways && pkInst->IsStone())
				rkMetinShadow.CollectShadow(pkInst);
		}
		rkMetinShadow.FlushShadow();
	}
#endif
#endif

	if (RenderProfileBypassGameOptimizations())
	{
		for (const auto& entry : m_kAliveInstMap)
		{
			if (!entry.second || entry.second == pkMainAlways)
				continue;
			if (Frustum::Instance().shadowType < 2 && entry.second->IsStone())
				continue;
#ifdef ENABLE_METIN_INSTANCED_FX
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
			if (entry.second->IsStone() &&
				CMetinInstancedRenderer::Instance().WasShadowInstanced(entry.second->GetVirtualID()))
				continue;
#endif
#endif
			entry.second->RenderToShadowMap();
		}
		return;
	}

	// Always distance-sort casters. ENABLE_OVERLOAD_PROTECTION is optional extra filtering —
	// Low cookie caps MUST work even when overload is compiled out (current Locale_inc).
	CInstanceBase* pkMain = GetMainInstancePtr();
	if (!pkMain)
	{
		for (const auto& entry : m_kAliveInstMap)
		{
			if (!entry.second || entry.second == pkMainAlways)
				continue;
			if (Frustum::Instance().shadowType < 2 && entry.second->IsStone())
				continue;
#ifdef ENABLE_METIN_INSTANCED_FX
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
			if (entry.second->IsStone() &&
				CMetinInstancedRenderer::Instance().WasShadowInstanced(entry.second->GetVirtualID()))
				continue;
#endif
#endif
			entry.second->RenderToShadowMap();
		}
		return;
	}

	static std::vector<std::pair<float, CInstanceBase*>> s_shadowCandidates;
	s_shadowCandidates.clear();
	s_shadowCandidates.reserve(m_kAliveInstMap.size());

	const bool bLowCookie = (Frustum::Instance().shadowType < 2);
	// Casters outside the map they draw into only cost submit time:
	// Low char cookie is 8000u (half 4000), High C0 is 6000u (half 3000) + sun lean.
	const float kLowCookieCasterDist = 4400.0f;
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
	// v125: C0 is 8000u now (half 4000) - cast out to its soft rim.
	const float kCsmC0CasterDist = 4300.0f;
#else
	const float kCsmC0CasterDist = 3500.0f;
#endif

	int maxShadows = 0x7fffffff;
#ifdef ENABLE_OVERLOAD_PROTECTION
	maxShadows = OVERLOAD_PROTECT.GetMaxShadowCasters();
#endif
	if (bLowCookie)
	{
		if (maxShadows < 16)
			maxShadows = 16;
		if (maxShadows > 24)
			maxShadows = 24;
	}
	else
	{
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
		// v125: 12 nearest made shadows of people around you switch on/off
		// whenever the nearest-12 ranking changed (walking in a crowd).
		if (maxShadows > 40)
			maxShadows = 40;
#elif defined(SHADOW_RENDER_LIMIT_DEFAULT)
		if (maxShadows > SHADOW_RENDER_LIMIT_DEFAULT)
			maxShadows = SHADOW_RENDER_LIMIT_DEFAULT;
#else
		if (maxShadows > 96)
			maxShadows = 96;
#endif
	}
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	{
		const SPerfAdvice& adv = CPerfSystem::Instance().GetAdvice();
		uint32_t soft = adv.shadowSoftMax;
		if (soft == 0)
			soft = CPerfSystem::Instance().GetCrowdPolicy().shadowCasterSoftMax;
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
		// v125: crowd tiers (16/12/6) flipped as people came and went, so the
		// same person's shadow switched on/off. CSM keeps one fixed budget.
		if (!bLowCookie)
			soft = 0;
#endif
		if (soft > 0 && maxShadows > (int)soft)
			maxShadows = (int)soft;
	}
#endif

#if ATH64_SHADOW_CASTER_CACHE_USE
	CPerfSystem::Instance().Telemetry().BeginScope(SPerfScopeId::kShadowPrep);
	// Stable digest: full VID-list hash always missed in plazas (spawn/move every frame).
	// Camera cell + alive bucket → reuse nearest caster VID list across quiet frames.
	uint32_t shadowDigestParts[4] = {
		(uint32_t)maxShadows ^ (bLowCookie ? 1u : 0u),
		(uint32_t)((m_kAliveInstMap.size() / 16u) * 16u),
		0u,
		0u
	};
	if (CCamera* pCam = CCameraManager::Instance().GetCurrentCamera())
	{
		const Vector3& eye = pCam->GetEye();
		shadowDigestParts[2] = (uint32_t)((int)(eye.x / 200.0f));
		shadowDigestParts[3] = (uint32_t)((int)(eye.y / 200.0f));
	}
	const uint64_t shadowDigest = CPerfSceneJobs::HashVids(shadowDigestParts, 4, shadowDigestParts[0]);

	static std::vector<uint32_t> s_cachedShadowVids;
	CPerfSceneJobs* pSceneJobs = CPerfSystem::Instance().SceneJobs();
	if (pSceneJobs && pSceneJobs->TryGetCachedShadowCasters(shadowDigest, (uint32_t)maxShadows, s_cachedShadowVids))
	{
		int castCached = 0;
		for (uint32_t vid : s_cachedShadowVids)
		{
			if (castCached >= maxShadows)
				break;
			CInstanceBase* pkInst = GetInstancePtr(vid);
			if (!pkInst || pkInst == pkMain)
				continue;
			pkInst->RenderToShadowMap();
			++castCached;
		}
		CPerfSystem::Instance().Telemetry().EndScope(SPerfScopeId::kShadowPrep);
		return;
	}
#endif

#if defined(ENABLE_MT_SHADOW_CASTER_SORT) && ENABLE_MT_SHADOW_CASTER_SORT \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	// Phase 1A: main filters eligibility; workers fill distances; main applies cull + sort + draw.
	static std::vector<CInstanceBase*> s_shadowEligible;
	static std::vector<float> s_shadowDist;
	s_shadowEligible.clear();
	s_shadowEligible.reserve(m_kAliveInstMap.size());

	for (const auto& entry : m_kAliveInstMap)
	{
		CInstanceBase* pkInst = entry.second;
		if (!pkInst || pkInst == pkMain)
			continue;
		if (pkInst->IsStone())
		{
			if (bLowCookie)
				continue;
#ifdef ENABLE_METIN_INSTANCED_FX
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
			if (CMetinInstancedRenderer::Instance().WasShadowInstanced(pkInst->GetVirtualID()))
				continue;
#endif
#endif
		}
		s_shadowEligible.push_back(pkInst);
	}

	s_shadowDist.assign(s_shadowEligible.size(), 0.0f);
	CPerfSceneJobs* pJobsForDist = CPerfSystem::Instance().SceneJobs();
	if (pJobsForDist && !s_shadowEligible.empty())
	{
		CInstanceBase* pkMainDist = pkMain;
		CInstanceBase** ppElig = s_shadowEligible.data();
		float* pDist = s_shadowDist.data();
		const uint32_t nElig = (uint32_t)s_shadowEligible.size();
		pJobsForDist->Queue().ParallelFor(nElig, 32,
			[ppElig, pDist, pkMainDist](uint32_t begin, uint32_t end)
			{
				for (uint32_t i = begin; i < end; ++i)
				{
					CInstanceBase* pkInst = ppElig[i];
					pDist[i] = pkInst
						? pkInst->NEW_GetDistanceFromDestInstance(*pkMainDist)
						: 1.0e10f;
				}
			});
	}
	else
	{
		for (size_t i = 0; i < s_shadowEligible.size(); ++i)
		{
			CInstanceBase* pkInst = s_shadowEligible[i];
			s_shadowDist[i] = pkInst
				? pkInst->NEW_GetDistanceFromDestInstance(*pkMain)
				: 1.0e10f;
		}
	}

	for (size_t i = 0; i < s_shadowEligible.size(); ++i)
	{
		CInstanceBase* pkInst = s_shadowEligible[i];
		const float dist = s_shadowDist[i];
		if (bLowCookie && dist > kLowCookieCasterDist)
			continue;
		if (!bLowCookie && dist > kCsmC0CasterDist)
			continue;
#ifdef ENABLE_OVERLOAD_PROTECTION
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
		// v125: CSM range is kCsmC0CasterDist; the 28 m overload budget cut it short.
		if (bLowCookie && !OVERLOAD_PROTECT.AllowShadow(dist, false, pkInst->IsPC()))
#else
		if (!OVERLOAD_PROTECT.AllowShadow(dist, false, pkInst->IsPC()))
#endif
		{
			if (!(bLowCookie && dist < kLowCookieCasterDist))
			{
				OVERLOAD_PROTECT.OnSkippedShadow();
				continue;
			}
		}
#endif
		s_shadowCandidates.emplace_back(dist, pkInst);
	}
#else
	for (const auto& entry : m_kAliveInstMap)
	{
		CInstanceBase* pkInst = entry.second;
		if (!pkInst || pkInst == pkMain)
			continue;
		// Stones: Low cookie never casts them (VTF shadow also skipped). Ultra: skip if VTF batched.
		if (pkInst->IsStone())
		{
			if (bLowCookie)
				continue;
#ifdef ENABLE_METIN_INSTANCED_FX
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
			if (CMetinInstancedRenderer::Instance().WasShadowInstanced(pkInst->GetVirtualID()))
				continue;
#endif
#endif
		}
		const float dist = pkInst->NEW_GetDistanceFromDestInstance(*pkMain);
		// Char cookie ~5600u — keep cull in sync (was 1800 → empty beach).
		if (bLowCookie && dist > kLowCookieCasterDist)
			continue;
		// High CSM: keep mob/NPC contact shadows in the near field.
		if (!bLowCookie && dist > kCsmC0CasterDist)
			continue;
#ifdef ENABLE_OVERLOAD_PROTECTION
#if defined(ATH64_SHADOW_RANGE) && ATH64_SHADOW_RANGE
		// v125: CSM range is kCsmC0CasterDist; the 28 m overload budget cut it short.
		if (bLowCookie && !OVERLOAD_PROTECT.AllowShadow(dist, false, pkInst->IsPC()))
#else
		if (!OVERLOAD_PROTECT.AllowShadow(dist, false, pkInst->IsPC()))
#endif
		{
			// Low cookie range can exceed overload shadowMaxDistance (2500).
			if (!(bLowCookie && dist < kLowCookieCasterDist))
			{
				OVERLOAD_PROTECT.OnSkippedShadow();
				continue;
			}
		}
#endif
		s_shadowCandidates.emplace_back(dist, pkInst);
	}
#endif

	// partial_sort only the casters we will draw — O(N log K) instead of O(N log N) at 1000 bots.
	const size_t take = (std::min)(s_shadowCandidates.size(), (size_t)((std::max)(maxShadows, 0)));
	if (take > 0 && s_shadowCandidates.size() > take)
	{
		std::partial_sort(s_shadowCandidates.begin(),
			s_shadowCandidates.begin() + (std::ptrdiff_t)take,
			s_shadowCandidates.end(),
			[](const std::pair<float, CInstanceBase*>& a, const std::pair<float, CInstanceBase*>& b)
			{
				return a.first < b.first;
			});
	}
	else if (s_shadowCandidates.size() > 1)
	{
		std::sort(s_shadowCandidates.begin(), s_shadowCandidates.end(),
			[](const std::pair<float, CInstanceBase*>& a, const std::pair<float, CInstanceBase*>& b)
			{
				return a.first < b.first;
			});
	}

	int cast = 0;
#if ATH64_SHADOW_CASTER_CACHE_USE
	static std::vector<uint32_t> s_storeShadowVids;
	s_storeShadowVids.clear();
#endif
	for (size_t i = 0; i < s_shadowCandidates.size(); ++i)
	{
		if (cast >= maxShadows)
		{
#ifdef ENABLE_OVERLOAD_PROTECTION
			for (size_t j = i; j < s_shadowCandidates.size(); ++j)
				OVERLOAD_PROTECT.OnSkippedShadow();
#endif
			break;
		}
		s_shadowCandidates[i].second->RenderToShadowMap();
#if ATH64_SHADOW_CASTER_CACHE_USE
		s_storeShadowVids.push_back((uint32_t)s_shadowCandidates[i].second->GetVirtualID());
#endif
		++cast;
	}
#if ATH64_SHADOW_CASTER_CACHE_USE
	if (pSceneJobs)
		pSceneJobs->StoreShadowCasters(shadowDigest, (uint32_t)maxShadows, s_storeShadowVids);
	CPerfSystem::Instance().Telemetry().EndScope(SPerfScopeId::kShadowPrep);
#endif
}

struct FCharacterManagerCharacterInstanceRenderCollision
{
	inline void operator () (const std::pair<DWORD,CInstanceBase *>& cr_Pair)
	{
		cr_Pair.second->RenderCollision();
	}
};

void CPythonCharacterManager::RenderCollision()
{
 	std::for_each(m_kAliveInstMap.begin(), m_kAliveInstMap.end(), FCharacterManagerCharacterInstanceRenderCollision());
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Managing Process

CInstanceBase * CPythonCharacterManager::CreateInstance(const CInstanceBase::SCreateData& c_rkCreateData)
{
#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled() &&
		c_rkCreateData.m_bType == CActorInstance::TYPE_STONE)
	{
		CMetinTraceDebug::Instance().OnCreateBegin(
			c_rkCreateData.m_dwVID, c_rkCreateData.m_dwRace, c_rkCreateData.m_bType);
	}
#endif

	CInstanceBase * pCharacterInstance = RegisterInstance(c_rkCreateData.m_dwVID);
	if (!pCharacterInstance)
	{
		TraceError("CPythonCharacterManager::CreateInstance: VID[%d] - duplicate VID (already in map)\n", c_rkCreateData.m_dwVID);
#ifdef ENABLE_DEBUG_OVERLAY
		if (CMetinTraceDebug::Instance().IsEnabled() &&
			c_rkCreateData.m_bType == CActorInstance::TYPE_STONE)
		{
			CMetinTraceDebug::Instance().Push(c_rkCreateData.m_dwVID, "CREATE_END",
				"FAIL RegisterInstance duplicate VID");
		}
#endif
		return NULL;
	}

	const LONGLONG qpcCreate0 = DeleteBudget_Now();
	const bool bCreated = pCharacterInstance->Create(c_rkCreateData) ? true : false;
	s_lifeCreateTicks += DeleteBudget_Now() - qpcCreate0;
	++s_lifeCreates;
	if (!bCreated)
	{
		TraceError("CPythonCharacterManager::CreateInstance VID[%d] Race[%d]", c_rkCreateData.m_dwVID, c_rkCreateData.m_dwRace);
#ifdef ENABLE_DEBUG_OVERLAY
		if (CMetinTraceDebug::Instance().IsEnabled() &&
			c_rkCreateData.m_bType == CActorInstance::TYPE_STONE)
		{
			CMetinTraceDebug::Instance().OnCreateEnd(
				c_rkCreateData.m_dwVID, c_rkCreateData.m_dwRace, false, true, "?");
		}
#endif
		DeleteInstance(c_rkCreateData.m_dwVID);
		return NULL;
	}

#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled())
	{
		const bool bStone = pCharacterInstance->IsStone() ? true : false;
		if (bStone || c_rkCreateData.m_bType == CActorInstance::TYPE_STONE)
		{
			CMetinTraceDebug::Instance().OnCreateEnd(
				c_rkCreateData.m_dwVID,
				c_rkCreateData.m_dwRace,
				true,
				bStone,
				pCharacterInstance->GetNameString());
		}
	}
	if (CMobTraceDebug::Instance().IsEnabled() && pCharacterInstance->IsEnemy()
		&& !pCharacterInstance->IsPC() && !pCharacterInstance->IsStone())
	{
		CMobTraceDebug::Instance().OnCreateEnd(
			c_rkCreateData.m_dwVID,
			c_rkCreateData.m_dwRace,
			true,
			true,
			pCharacterInstance->GetNameString());
	}
#endif

	if (c_rkCreateData.m_isMain)
		SelectInstance(c_rkCreateData.m_dwVID);

#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	CPlayerSkinnedInstancedRenderer::Instance().MarkCollectDirty(c_rkCreateData.m_dwVID);
#endif
	return (pCharacterInstance);
}

CInstanceBase * CPythonCharacterManager::RegisterInstance(DWORD VirtualID)
{
	// No cap on alive instances — map grows with server spawns (mob/NPC/PC/metin).
	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.find(VirtualID);

	if (m_kAliveInstMap.end() != itor)
	{
		return NULL;
	}

	CInstanceBase * pCharacterInstance = CInstanceBase::New();
	m_kAliveInstMap.insert(TCharacterInstanceMap::value_type(VirtualID, pCharacterInstance));
#if defined(ATH64_ALIVE_HASH_INDEX) && ATH64_ALIVE_HASH_INDEX
	m_kAliveInstIndex[VirtualID] = pCharacterInstance; // key was absent in the map (checked above)
#endif

	return (pCharacterInstance);
}

void CPythonCharacterManager::PurgeGroundMountDuplicates(DWORD dwMountRace, float fNearX, float fNearY, float fMaxDist)
{
	if (dwMountRace == 0)
		return;

	const float fMaxDistSq = fMaxDist * fMaxDist;
	std::vector<DWORD> deleteAlive;
	deleteAlive.reserve(8);

	for (TCharacterInstanceMap::iterator it = m_kAliveInstMap.begin(); it != m_kAliveInstMap.end(); ++it)
	{
		CInstanceBase* pkInst = it->second;
		if (!pkInst || pkInst->IsPC())
			continue;
		// Only the ground summon of this mount race (SHORSE is not in CharacterManager).
		if (pkInst->GetRace() != dwMountRace)
			continue;

		TPixelPosition kPos;
		pkInst->NEW_GetPixelPosition(&kPos);
		const float dx = kPos.x - fNearX;
		const float dy = kPos.y - fNearY;
		if ((dx * dx + dy * dy) > fMaxDistSq)
			continue;
		deleteAlive.push_back(it->first);
	}

	for (size_t i = 0; i < deleteAlive.size(); ++i)
		DeleteInstance(deleteAlive[i]);

	// Fade-queue summon horses stay fully drawn until alpha hits 0 — hard-kill them.
	for (TCharacterInstanceList::iterator it = m_kDeadInstList.begin(); it != m_kDeadInstList.end();)
	{
		CInstanceBase* pkInst = *it;
		if (pkInst && !pkInst->IsPC() && pkInst->GetRace() == dwMountRace)
		{
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
			CMobSkinnedInstancedRenderer::Instance().ForgetInstance(pkInst);
			CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(pkInst);
#endif
			CInstanceBase::Delete(pkInst);
			it = m_kDeadInstList.erase(it);
		}
		else
			++it;
	}
}

void CPythonCharacterManager::DeleteInstance(DWORD dwDelVID)
{
	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.find(dwDelVID);

	if (m_kAliveInstMap.end() == itor)
	{
		Tracef("DeleteCharacterInstance: no vid by %d\n", dwDelVID);
		return;
	}

	CInstanceBase * pkInstDel = itor->second;

#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled() && pkInstDel && pkInstDel->IsStone())
		CMetinTraceDebug::Instance().OnDelete(dwDelVID);
	if (CMobTraceDebug::Instance().IsEnabled() && pkInstDel && pkInstDel->IsEnemy()
		&& !pkInstDel->IsPC() && !pkInstDel->IsStone())
		CMobTraceDebug::Instance().OnDelete(dwDelVID);
#endif

	if (pkInstDel == m_pkInstBind)
		m_pkInstBind = NULL;

	if (pkInstDel == m_pkInstMain)
		m_pkInstMain = NULL;

	if (pkInstDel == m_pkInstPick)
		m_pkInstPick = NULL;

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Unregister model pointers while still valid (actor leave mid-frame).
	CMobSkinnedInstancedRenderer::Instance().ForgetInstance(pkInstDel);
	CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(pkInstDel);
#endif

	{
		const LONGLONG t0 = DeleteBudget_Now();
		CInstanceBase::Delete(pkInstDel);
		DelStatAdd(DeleteBudget_Now() - t0);
	}

#if defined(ATH64_ALIVE_HASH_INDEX) && ATH64_ALIVE_HASH_INDEX
	m_kAliveInstIndex.erase(itor->first);
#endif
	m_kAliveInstMap.erase(itor);
}

void CPythonCharacterManager::PurgeShadowBanView()
{
	CInstanceBase* pkMain = GetMainInstancePtr();
	if (!pkMain)
		return;

	const DWORD dwMainVID = pkMain->GetVirtualID();
	std::vector<DWORD> deleteList;
	deleteList.reserve(m_kAliveInstMap.size());

	for (TCharacterInstanceMap::iterator it = m_kAliveInstMap.begin(); it != m_kAliveInstMap.end(); ++it)
	{
		if (it->first == dwMainVID)
			continue;

		CInstanceBase* pkInst = it->second;
		if (pkInst && pkInst->IsPC() && pkInst->IsGameMaster())
			continue;

		deleteList.push_back(it->first);
	}

	for (size_t i = 0; i < deleteList.size(); ++i)
		DeleteInstance(deleteList[i]);

	CPythonItem::Instance().DeleteAllItems();
}

#ifdef HIDE_OBJECTS
void CPythonCharacterManager::SetVisibleShops(bool visible)
{
	CPythonCharacterManager::CharacterIterator itor = CharacterInstanceBegin();
	CPythonCharacterManager::CharacterIterator itorEnd = CharacterInstanceEnd();
	CInstanceBase * pMainInstance = GetMainInstancePtr();
	int shop_vnum_count = 7;///30007
	for (; itor != itorEnd; ++itor) {
		CInstanceBase * pInstance = *itor;
		if (pInstance && pMainInstance != pInstance)
		{
			for (int i = 0; i <= shop_vnum_count; i++)
			{
				if (pInstance->GetRace() == 30000 + i)
				{
					if (visible)
						pInstance->Hide();
					else
						pInstance->Show();
				}
			}

			SCRIPT_SetAffect(pInstance->GetVirtualID(), 1, visible);
		}
	}
}
#endif

void CPythonCharacterManager::__DeleteBlendOutInstance(CInstanceBase* pkInstDel)
{
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	if (pkInstDel)
	{
		CMobSkinnedInstancedRenderer::Instance().ForgetInstance(pkInstDel);
		CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(pkInstDel);
	}
#endif
	pkInstDel->DeleteBlendOut();
	m_kDeadInstList.push_back(pkInstDel);

	IAbstractPlayer& rkPlayer=IAbstractPlayer::GetSingleton();
	rkPlayer.NotifyCharacterDead(pkInstDel->GetVirtualID());
}

void CPythonCharacterManager::DeleteInstanceByFade(DWORD dwVID)
{
	TCharacterInstanceMap::iterator f = m_kAliveInstMap.find(dwVID);
	if (m_kAliveInstMap.end() == f)
	{
		return;
	}
	__DeleteBlendOutInstance(f->second);
#if defined(ATH64_ALIVE_HASH_INDEX) && ATH64_ALIVE_HASH_INDEX
	m_kAliveInstIndex.erase(f->first);
#endif
	m_kAliveInstMap.erase(f);
}

void CPythonCharacterManager::SelectInstance(DWORD VirtualID)
{
	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.find(VirtualID);

	if (m_kAliveInstMap.end() == itor)
	{
		Tracef("SelectCharacterInstance: no vid by %d\n", VirtualID);
		return;
	}

	m_pkInstBind = itor->second;
}

CInstanceBase * CPythonCharacterManager::GetInstancePtr(DWORD VirtualID)
{
#if defined(ATH64_ALIVE_HASH_INDEX) && ATH64_ALIVE_HASH_INDEX
	auto it = m_kAliveInstIndex.find(VirtualID);
	return (it == m_kAliveInstIndex.end()) ? NULL : it->second;
#else
	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.find(VirtualID);

	if (m_kAliveInstMap.end() == itor)
		return NULL;

	return itor->second;
#endif
}

CInstanceBase * CPythonCharacterManager::GetInstancePtrByName(const char *name)
{
	TCharacterInstanceMap::iterator itor;

	for (itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); itor++)
	{
		CInstanceBase * pInstance = itor->second;

		if (!strcmp(pInstance->GetNameString(), name))
			return pInstance;
	}

	return NULL;
}

CInstanceBase * CPythonCharacterManager::GetSelectedInstancePtr()
{
	return m_pkInstBind;
}

CInstanceBase* CPythonCharacterManager::FindClickableInstancePtr()
{
	return NULL;
}

void CPythonCharacterManager::__UpdateSortPickedActorList()
{
	__UpdatePickedActorList();
	__SortPickedActorList();
}

void CPythonCharacterManager::__UpdatePickedActorList()
{
	m_kVct_pkInstPicked.clear();

	TCharacterInstanceMap::iterator i;
	for (i=m_kAliveInstMap.begin(); i!=m_kAliveInstMap.end(); ++i)
	{
		CInstanceBase* pkInstEach=i->second;
		// 2004.07.17.levites.isShow / ViewFrustumCheck
		if (pkInstEach->CanPickInstance())
		{
			if (pkInstEach->IsDead())
			{
				if (pkInstEach->IntersectBoundingBox())
					m_kVct_pkInstPicked.push_back(pkInstEach);
			}
			else
			{
				if (pkInstEach->IntersectDefendingSphere())
					m_kVct_pkInstPicked.push_back(pkInstEach);
			}
		}
	}
}

struct CInstanceBase_SLessCameraDistance
{
	TPixelPosition m_kPPosEye;

	bool operator() (CInstanceBase* pkInstLeft, CInstanceBase* pkInstRight)
	{
		int nLeftDeadPoint=pkInstLeft->IsDead();
		int nRightDeadPoint=pkInstRight->IsDead();

		if (nLeftDeadPoint<nRightDeadPoint)
			return true;

		if (pkInstLeft->CalculateDistanceSq3d(m_kPPosEye)<pkInstRight->CalculateDistanceSq3d(m_kPPosEye))
			return true;

		return false;
	}
};

void CPythonCharacterManager::__SortPickedActorList()
{
    CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
    const Vector3& c_rv3EyePos = pCamera->GetEye();

    CInstanceBase_SLessCameraDistance kLess;
    kLess.m_kPPosEye=TPixelPosition(+c_rv3EyePos.x, -c_rv3EyePos.y, +c_rv3EyePos.z);

    std::sort(m_kVct_pkInstPicked.begin(), m_kVct_pkInstPicked.end(), kLess);
}

void CPythonCharacterManager::__NEW_Pick()
{
	__UpdateSortPickedActorList();

	CInstanceBase* pkInstMain=GetMainInstancePtr();

#ifdef __MOVIE_MODE
	if (pkInstMain)
		if (pkInstMain->IsMovieMode())
		{
			if (m_pkInstPick)
				m_pkInstPick->OnUnselected();
			return;
		}
#endif

	// ������ üũ
	{
		std::vector<CInstanceBase*>::iterator f;
		for (f=m_kVct_pkInstPicked.begin(); f!=m_kVct_pkInstPicked.end(); ++f)
		{
			CInstanceBase* pkInstEach=*f;
			if (pkInstEach!=pkInstMain && pkInstEach->IntersectBoundingBox())
			{
				if (m_pkInstPick)
					if (m_pkInstPick!=pkInstEach)
						m_pkInstPick->OnUnselected();

				if (pkInstEach->CanPickInstance())
				{
					m_pkInstPick = pkInstEach;
					m_pkInstPick->OnSelected();
					return;
				}
			}
		}
	}

	// ��ã������ �� �������
	{
		std::vector<CInstanceBase*>::iterator f;
		for (f=m_kVct_pkInstPicked.begin(); f!=m_kVct_pkInstPicked.end(); ++f)
		{
			CInstanceBase* pkInstEach=*f;
			if (pkInstEach!=pkInstMain)
			{
				if (m_pkInstPick)
					if (m_pkInstPick!=pkInstEach)
						m_pkInstPick->OnUnselected();

				if (pkInstEach->CanPickInstance())
				{
					m_pkInstPick = pkInstEach;
					m_pkInstPick->OnSelected();
					return;
				}
			}
		}
	}

	if (pkInstMain)
	if (pkInstMain->CanPickInstance())
	if (m_kVct_pkInstPicked.end() != std::find(m_kVct_pkInstPicked.begin(), m_kVct_pkInstPicked.end(), pkInstMain))
	{
		if (m_pkInstPick)
			if (m_pkInstPick!=pkInstMain)
				m_pkInstPick->OnUnselected();

		m_pkInstPick = pkInstMain;
		m_pkInstPick->OnSelected();
		return;
	}

	if (m_pkInstPick)
	{
		m_pkInstPick->OnUnselected();
		m_pkInstPick=NULL;
	}
}

void CPythonCharacterManager::__OLD_Pick()
{
	for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase * pkInstEach = itor->second;

		if (pkInstEach == m_pkInstMain)
			continue;

		if (pkInstEach->IntersectDefendingSphere())
		{
			if (m_pkInstPick)
				if (m_pkInstPick!=pkInstEach)
					m_pkInstPick->OnUnselected();

			m_pkInstPick = pkInstEach;
			m_pkInstPick->OnSelected();

			return;
		}
	}

	if (m_pkInstPick)
	{
		m_pkInstPick->OnUnselected();
		m_pkInstPick=NULL;
	}
}

int CPythonCharacterManager::PickAll()
{
	for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase * pInstance = itor->second;

		if (pInstance->IntersectDefendingSphere())
			return pInstance->GetVirtualID();
	}

	return -1;
}

CInstanceBase * CPythonCharacterManager::GetCloseInstance(CInstanceBase * pInstance)
{
	float fMinDistance = 10000.0f;
	CInstanceBase * pCloseInstance = NULL;

	TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin();
	for (; itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase * pTargetInstance = itor->second;

		if (pTargetInstance == pInstance)
			continue;

		DWORD dwVirtualNumber = pTargetInstance->GetVirtualNumber();
		if (CPythonNonPlayer::ON_CLICK_EVENT_BATTLE != CPythonNonPlayer::Instance().GetEventType(dwVirtualNumber))
			continue;

		float fDistance = pInstance->GetDistance(pTargetInstance);
		if (fDistance < fMinDistance)
		{
			fMinDistance = fDistance;
			pCloseInstance = pTargetInstance;
		}
	}

	return pCloseInstance;
}

void CPythonCharacterManager::RefreshAllPCTextTail()
{
	#if defined(__BL_BATTLE_ROYALE__)
	if (CPythonBackground::Instance().IsBattleRoyaleMap() && PythonBattleRoyaleManager::Instance().IsPCTextTailHided())
		return;
#endif
	CPythonCharacterManager::CharacterIterator itor = CharacterInstanceBegin();
	CPythonCharacterManager::CharacterIterator itorEnd = CharacterInstanceEnd();
	for (; itor != itorEnd; ++itor)
	{
		CInstanceBase * pInstance = *itor;
		if (!pInstance->IsPC())
			continue;

		pInstance->RefreshTextTail();
	}
}

void CPythonCharacterManager::RefreshAllInstanceTextTail()
{
	CPythonCharacterManager::CharacterIterator itor = CharacterInstanceBegin();
	CPythonCharacterManager::CharacterIterator itorEnd = CharacterInstanceEnd();
	for (; itor != itorEnd; ++itor)
	{
		CInstanceBase* pInstance = *itor;
		if (!pInstance || pInstance->IsPC())
			continue;

		pInstance->DetachTextTail();
		pInstance->AttachTextTail();
		pInstance->RefreshTextTail();
	}
}

void CPythonCharacterManager::RefreshAllGuildMark()
{
	#if defined(__BL_BATTLE_ROYALE__)
	if (CPythonBackground::Instance().IsBattleRoyaleMap() && PythonBattleRoyaleManager::Instance().IsPCTextTailHided())
		return;
#endif
	CPythonCharacterManager::CharacterIterator itor = CharacterInstanceBegin();
	CPythonCharacterManager::CharacterIterator itorEnd = CharacterInstanceEnd();
	for (; itor != itorEnd; ++itor)
	{
		CInstanceBase * pInstance = *itor;
		if (!pInstance->IsPC())
			continue;

#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
		pInstance->ChangeGuild(pInstance->GetGuildID(), pInstance->GetNewIsGuildName());
#else
		pInstance->ChangeGuild(pInstance->GetGuildID());
#endif
		pInstance->RefreshTextTail();
	}
}

void CPythonCharacterManager::RefreshGuildSymbol(DWORD dwGuildID)
{
	const int c_iGuildSymbolRace = 14200;
	CPythonCharacterManager::CharacterIterator itor = CharacterInstanceBegin();
	CPythonCharacterManager::CharacterIterator itorEnd = CharacterInstanceEnd();
	for (; itor != itorEnd; ++itor)
	{
		CInstanceBase * pInstance = *itor;
		if (!pInstance)
			continue;
		if (pInstance->GetRace() != c_iGuildSymbolRace)
			continue;
		// Apply even if instance still has guild 0 (old spawn before AdditionalInfo fix)
		if (dwGuildID != 0 && pInstance->GetGuildID() != 0 && pInstance->GetGuildID() != dwGuildID)
			continue;
		if (dwGuildID != 0 && pInstance->GetGuildID() == 0)
			pInstance->SetGuildID(dwGuildID);
		pInstance->UpdateGuildSymbolMaterial();
	}
}

void CPythonCharacterManager::DeleteAllInstances()
{
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Drop VS_INST skip/donor/batch pointers BEFORE freeing actors — otherwise
	// next PreMark/Flush (or mid-warp Flush) UAF → crash on map teleport.
	CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	// Pending batch items hold private UAV / model output pointers.
	SHADERMANAGER.BeginMeshDeformBatchFrame();
#endif
	// Null main/bind/pick BEFORE free — leftover ptrs → UAF on dist/Deform/warp.
	m_pkInstMain = NULL;
	m_pkInstBind = NULL;
	m_pkInstPick = NULL;
	DestroyAliveInstanceMap();
	DestroyDeadInstanceList();
}


void CPythonCharacterManager::DestroyAliveInstanceMap()
{
	for (TCharacterInstanceMap::iterator i = m_kAliveInstMap.begin(); i != m_kAliveInstMap.end(); ++i)
		CInstanceBase::Delete(i->second);

	m_kAliveInstMap.clear();
#if defined(ATH64_ALIVE_HASH_INDEX) && ATH64_ALIVE_HASH_INDEX
	m_kAliveInstIndex.clear();
#endif
}

void CPythonCharacterManager::DestroyDeadInstanceList()
{
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	for (CInstanceBase* pDead : m_kDeadInstList)
	{
		if (!pDead)
			continue;
		CMobSkinnedInstancedRenderer::Instance().ForgetInstance(pDead);
		CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(pDead);
	}
#endif
	std::for_each(m_kDeadInstList.begin(), m_kDeadInstList.end(), CInstanceBase::Delete);
	m_kDeadInstList.clear();
}

#ifdef ENABLE_ENTITY_LOADING
#include "PythonNetworkStream.h"
#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif

void CPythonCharacterManager::CreateEntity(const DWORD c_dwVID, CInstanceBase::SCreateData& c_rkCreateData)
{
	if (c_dwVID == 0 || c_rkCreateData.m_dwRace == 0)
		return;

	EntityMap::const_iterator it = m_kEntityMap.find(c_dwVID);
	if (it != m_kEntityMap.end())
		return;

	m_kEntityMap.emplace(c_dwVID, c_rkCreateData);
	CPythonNetworkStream::Instance().QueueEntityRacePreload(c_rkCreateData.m_dwRace);
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("ENTITY", "CreateEntity VID=%u race=%u mapSize=%u",
		c_dwVID, c_rkCreateData.m_dwRace, (unsigned)m_kEntityMap.size());
#endif
}

void CPythonCharacterManager::ClearEntityMap()
{
	m_kEntityMap.clear();
}
#endif

void CPythonCharacterManager::Destroy()
{
	DeleteAllInstances();

	CInstanceBase::DestroySystem();

	__Initialize();
}

void CPythonCharacterManager::__Initialize()
{
	memset(m_adwPointEffect, 0, sizeof(m_adwPointEffect));
	m_pkInstMain = NULL;
	m_pkInstBind = NULL;
	m_pkInstPick = NULL;
	m_v2PickedInstProjPos = Vector2(0.0f, 0.0f);
#ifdef ENABLE_ENTITY_LOADING
	m_kEntityMap.clear();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
	m_dwLastRenderListCount = 0;
	m_dwLastRenderIndividualCount = 0;
	m_dwLastRenderMetinVtfSkipCount = 0;
	m_dwLastRenderSkinnedInstSkipCount = 0;
	m_dwLastRenderHybridLeftoverCount = 0;
	m_dwLastAlonePc = 0;
	m_dwLastAlonePet = 0;
	m_dwLastAloneMount = 0;
	m_dwLastAloneOther = 0;
#endif
}


CPythonCharacterManager::CPythonCharacterManager()
{
	__Initialize();
}

CPythonCharacterManager::~CPythonCharacterManager()
{
	Destroy();
}

#ifdef ENABLE_ULTIMATE_REGEN
void CPythonCharacterManager::GetMobWithVnum(DWORD bossVnum, std::vector<CInstanceBase*>& m_Data)
{
	m_Data.clear();
	for (auto& it : m_kAliveInstMap) {
		CInstanceBase* pInstance = it.second;
		if (pInstance->GetRace() == bossVnum)
			m_Data.emplace_back(pInstance);
	}
}
#endif

#ifdef __AUTO_HUNT__
#include "PythonPlayer.h"

bool FindLowerDistance(const std::pair<CInstanceBase*, float>& i, const std::pair<CInstanceBase*, float>& j)
{
	return i.second < j.second;
}

bool CPythonCharacterManager::CanAttackToTarget(CInstanceBase* pkInstMain, CInstanceBase* pkInstInstance)
{
	if (!pkInstInstance)
		return true;
	else if (pkInstInstance->IsDead())
		return true;
	for (TCharacterInstanceMap::iterator itEx = m_kAliveInstMap.begin(); itEx != m_kAliveInstMap.end(); ++itEx)
	{
		CInstanceBase* nearInstance = itEx->second;
		if (nearInstance->IsPC() && !nearInstance->IsDead() && nearInstance != pkInstMain)
		{
			const float fDistanceCheck = nearInstance->GetDistance(pkInstInstance);
			if (fDistanceCheck < 200.0)
				return true;
		}
	}
	return false;
}

CInstanceBase* CPythonCharacterManager::FindVictim(CInstanceBase* pkInstMain, float fMaxDistance, TPixelPosition* startPoint, const bool m_bAutoHuntMob, const bool m_bAutoHuntStone, DWORD dwSkipVID)
{
	// DEBUG
	static DWORD dwLastFindVictimDebug = 0;
	DWORD dwNow = timeGetTime();
	bool bShowDebug = (dwNow - dwLastFindVictimDebug > 5000);
	if (bShowDebug) dwLastFindVictimDebug = dwNow;
	
	// if (bShowDebug)
	// {
	// 	char szDebug[256];
	// 	snprintf(szDebug, sizeof(szDebug), "[DEBUG] FindVictim: MaxDist=%.1f, HuntMob=%d, HuntStone=%d, AliveCount=%d", 
	// 		fMaxDistance, m_bAutoHuntMob, m_bAutoHuntStone, (int)m_kAliveInstMap.size());
	// 	CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, szDebug);
	// }
	
	if (!pkInstMain)
		return NULL;
	const DWORD targetPlayerVID = CPythonPlayer::Instance().GetTargetVID();
	TPixelPosition targetPos;
	std::vector<std::pair<CInstanceBase*, float>> m_vecVictimList;

	int iCheckedCount = 0;
	int iEnemyCount = 0;
	int iStoneCount = 0;
	int iSkippedMob = 0;
	int iSkippedStone = 0;

	for (TCharacterInstanceMap::iterator itor = m_kAliveInstMap.begin(); itor != m_kAliveInstMap.end(); ++itor)
	{
		CInstanceBase* pkVictim = itor->second;
		iCheckedCount++;
		
		if (pkVictim == pkInstMain || pkVictim->IsDead() || pkVictim->GetVirtualID() == targetPlayerVID || !pkInstMain->IsAttackableInstance(*pkVictim))
			continue;
		else if (dwSkipVID && pkVictim->GetVirtualID() == dwSkipVID)
			continue;
		else if (pkVictim->IsEnemy())
		{
			iEnemyCount++;
			if (!m_bAutoHuntMob)
			{
				iSkippedMob++;
				continue;
			}
		}
		else if (pkVictim->IsStone())
		{
			iStoneCount++;
			if (!m_bAutoHuntStone)
			{
				iSkippedStone++;
				continue;
			}
		}
		pkVictim->NEW_GetPixelPosition(&targetPos);
		if (CanAttackToTarget(pkInstMain, pkVictim))
			continue;
		const float fDistance = GetDistanceNew(*startPoint, targetPos);
		if (fDistance < fMaxDistance)
			m_vecVictimList.emplace_back(pkVictim, fDistance);
	}
	
	// if (bShowDebug)
	// {
	// 	char szDebug[256];
	// 	snprintf(szDebug, sizeof(szDebug), "[DEBUG] FindVictim: Checked=%d, Enemies=%d, Stones=%d, SkipMob=%d, SkipStone=%d, Found=%d", 
	// 		iCheckedCount, iEnemyCount, iStoneCount, iSkippedMob, iSkippedStone, (int)m_vecVictimList.size());
	// 	CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, szDebug);
	// }
	
	if (m_vecVictimList.size())
	{
		if (m_vecVictimList.size() > 1)
			std::sort(m_vecVictimList.begin(), m_vecVictimList.end(), FindLowerDistance);
		return m_vecVictimList[0].first;
	}
	return NULL;
}
#endif
