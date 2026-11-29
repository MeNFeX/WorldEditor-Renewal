#include "StdAfx.h"
#include "InstanceBase.h"
#include "../EterLib/ShaderManager.h"
#include "../SphereLib/frustum.h"
#include "../EterGrnLib/Material.h"
#include "../EterGrnLib/LODController.h"
#include "PythonBackground.h"
#include "PythonNonPlayer.h"
#include "PythonPlayer.h"
#include "PythonCharacterManager.h"
#ifdef ENABLE_WORLD_OCCLUSION_CULL
#include "../EterLib/Camera.h"
#include "../EterLib/CullingManager.h"
#include "../EterLib/Ray.h"
#include "../EterLib/GrpObjectInstance.h"
#endif
#include "MetinInstancedRenderer.h"
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#include "PlayerSkinnedInstancedRenderer.h"
#include "../EterGrnLib/Model.h"
#include "../EterGrnLib/Mesh.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/LODController.h"
#endif
#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM
#include "Aet2PerfSystem.h"
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#endif
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
#include "../PerformanceLib/WaitCyclePoseAtlas.h"
#endif
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
#include "../PerformanceLib/CrowdLogicScheduler.h"
#endif
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
#include "PlayerSkinnedInstancedRenderer.h"
#include "MobSkinnedInstancedRenderer.h"
#endif
#ifdef ENABLE_DEBUG_OVERLAY
#include "MetinTraceDebug.h"
#include "MobTraceDebug.h"
#include "PlayerTraceDebug.h"
#endif
#include "MobVisDiag.h"
#include "MetinVisDiag.h"
#include "PythonNetworkStream.h"
#include "AbstractPlayer.h"
#include "AbstractApplication.h"
#include "packet.h"

#include <algorithm>
#include <vector>
#include <unordered_set>
#include <unordered_map>

#include "../eterlib/StateManager.h"
#include "../eterlib/Camera.h"
#include "../eterlib/CameraColorCull.h"
#include "../eterlib/RenderProfiler.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "../eterlib/DebugFrameStats.h"
#endif
#include "../UserInterface/Locale_inc.h"
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
#include "../GameLib/WaterReflectionDebug.h"
#endif
#ifdef ENABLE_OVERLOAD_PROTECTION
#include "../eterlib/OverloadProtection.h"
#endif
#include "../gamelib/ItemManager.h"
#include "../gamelib/GameLibDefines.h"
#include "../gamelib/TerrainNormalDebug.h"

// Behind→visible amortize set — must erase on DeleteInstance or VID reuse leaks
// forever (warp/plaza churn → unbounded growth + false enter-view skips).
static std::unordered_set<DWORD> s_wasBehindVIDs;
static void InstanceBase_ForgetEnterViewVID(DWORD vid)
{
	if (vid != 0)
		s_wasBehindVIDs.erase(vid);
}
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
#include "MetinstoneSwapManager.h"
#include "../GameLib/RaceManager.h"
#endif
#ifdef ENABLE_ENTITY_OUTLINE
#include "../gamelib/EntityOutlineRenderer.h"
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
#include "StickerCatalog.h"
#include "StickerMeshUtil.h"
#include "GameType.h"
#include "../eterlib/GrpImage.h"
#include "../eterlib/GrpTexture.h"
#include "../eterlib/ResourceManager.h"
#include "../eterlib/Camera.h"
#include "../EterGrnLib/LODController.h"
#endif

#ifdef WJ_SHOW_MOB_INFO
#include "PythonSystem.h"
#include "PythonTextTail.h"
#include "../EffectLib/EffectManager.h"
#endif
#ifdef RACE_HEIGHT
#include "../gamelib/RaceManager.h"
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
#include "PythonApplication.h"
#endif

#if defined(__BL_BATTLE_ROYALE__)
#include "PythonBattleRoyaleManager.h"
#endif

#ifdef __ARENA_LEAGUE__
#include "PythonArenaLeague.h"
#endif

BOOL HAIR_COLOR_ENABLE=FALSE;
BOOL USE_ARMOR_SPECULAR=FALSE;
BOOL RIDE_HORSE_ENABLE=TRUE;
const float c_fDefaultRotationSpeed = 1200.0f;
const float c_fDefaultHorseRotationSpeed = 1000.0f;
// #define ENABLE_NO_MOUNT_CHECK

bool IsWall(unsigned race)
{
	switch (race)
	{
		case 14201:
		case 14202:
		case 14203:
		case 14204:
			return true;
			break;
	}
	return false;
}

//////////////////////////////////////////////////////////////////////////////////////

CInstanceBase::SHORSE::SHORSE()
{
	__Initialize();
}

CInstanceBase::SHORSE::~SHORSE()
{
	assert(m_pkActor==NULL);
}

void CInstanceBase::SHORSE::__Initialize()
{
	m_isMounting=false;
	m_pkActor=NULL;
	m_eRace=0;
	m_dwLastRenderFrame=0;
}
#ifdef RACE_HEIGHT
float CInstanceBase::GetBaseHeight()
{
	CActorInstance* pkHorse = m_kHorse.GetActorPtr();
	if (!m_kHorse.IsMounting() || !pkHorse)
		return 0.0f;

	DWORD dwHorseVnum = m_kHorse.m_pkActor->GetRace();
	if ((dwHorseVnum >= 20101 && dwHorseVnum <= 20109) ||
		(dwHorseVnum == 20029 || dwHorseVnum == 20030))
		return 100.0f;

	float fRaceHeight = CRaceManager::instance().GetRaceHeight(dwHorseVnum);
	if (fRaceHeight == 0.0f)
		return 100.0f;
	else
		return fRaceHeight;
}
#endif
void CInstanceBase::SHORSE::SetAttackSpeed(UINT uAtkSpd)
{
	if (!IsMounting())
		return;

	CActorInstance& rkActor=GetActorRef();
	rkActor.SetAttackSpeed(uAtkSpd/100.0f);
}

void CInstanceBase::SHORSE::SetMoveSpeed(UINT uMovSpd)
{
	if (!IsMounting())
		return;

	CActorInstance& rkActor=GetActorRef();
	rkActor.SetMoveSpeed(uMovSpd/100.0f);
}

void CInstanceBase::SHORSE::Create(const TPixelPosition& c_rkPPos, UINT eRace, UINT eHitEffect)
{
	assert(NULL==m_pkActor && "CInstanceBase::SHORSE::Create - ALREADY MOUNT");

	m_pkActor=new CActorInstance;
	m_eRace=eRace;
	m_dwLastRenderFrame = 0;

	CActorInstance& rkActor=GetActorRef();
	rkActor.SetEventHandler(CActorInstance::IEventHandler::GetEmptyPtr());
	if (!rkActor.SetRace(eRace))
	{
		delete m_pkActor;
		m_pkActor=NULL;
		m_eRace=0;
		return;
	}

	rkActor.SetShape(0);
	rkActor.SetBattleHitEffect(eHitEffect);
	// Instant opaque — WAIT CHARACTER_HIDE otherwise zeros alpha until SHOW (~5–10s).
	rkActor.SetSuppressMotionHide(TRUE);
	rkActor.ForceOpaqueVisible();
	rkActor.ArmCullShowGrace(5000);
	rkActor.SetMoveSpeed(1.0f);
	rkActor.SetAttackSpeed(1.0f);
	rkActor.SetMotionMode(CRaceMotionData::MODE_GENERAL);
	rkActor.Stop();
	// World pos before WAIT — Deform/loop at 0,0 left a ghost horse at summon spot.
	rkActor.SetCurPixelPosition(c_rkPPos);
	// Pin WAIT — mass spawn left some mounts stuck in SPAWN/rear loops.
	rkActor.SetLoopMotion(CRaceMotionData::NAME_WAIT);
	// Pin highest SoftLOD NOW — mid+highest both "hot" looked like twin horses.
	{
		const DWORD n = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < n; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (pLod)
				pLod->SetLockHighestMeshLOD(true);
		}
	}
	rkActor.RefreshActorInstance();
	rkActor.SetSuppressMotionHide(TRUE);
	rkActor.ForceOpaqueVisible();
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	rkActor.SetMeshDeformBatchAllowed(false);
	{
		const DWORD lodCount = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
			pMI->ClearMeshDeformBatchBinding();
			pMI->SetMeshDeformBatchAllowed(false);
			pMI->InvalidateMeshDeformCSOutput();
		}
	}
#endif
	// Ridden mount stays scale 1.0. IsMount() NPC uses 0.5 for ground display only.

	m_isMounting=true;
}

void CInstanceBase::SHORSE::Destroy()
{
	if (m_pkActor)
	{
		// Stop drawing before delete — SoftLOD leftovers looked like a second horse.
		m_pkActor->Hide();
		m_pkActor->Destroy();
		delete m_pkActor;
	}

	__Initialize();
}

CActorInstance& CInstanceBase::SHORSE::GetActorRef()
{
	assert(NULL!=m_pkActor && "CInstanceBase::SHORSE::GetActorRef");
	return *m_pkActor;
}

CActorInstance* CInstanceBase::SHORSE::GetActorPtr()
{
	return m_pkActor;
}

enum eMountType {MOUNT_TYPE_NONE=0, MOUNT_TYPE_NORMAL=1, MOUNT_TYPE_COMBAT=2, MOUNT_TYPE_MILITARY=3};
eMountType GetMountLevelByVnum(DWORD dwMountVnum, bool IsNew)
{
	if (!dwMountVnum)
		return MOUNT_TYPE_NONE;

	switch (dwMountVnum)
	{
		// ### YES SKILL + YES ATK (MILITARY)
		// #MOUNT# ADD HERE - mount nou cu atac+skill: case XXXXX:  (search: #MOUNT#)
		// @fixme116 begin
		case 20107: // normal military horse (no guild)
		case 20108: // normal military horse (guild member)
		//case 20109: // normal military horse (guild master)
			if (IsNew)
				return MOUNT_TYPE_NONE;
		// @fixme116 end
		// Classic
		case 20110: // Classic Boar
		case 20111: // Classic Wolf
		case 20112: // Classic Tiger
		case 20113: // Classic Lion
		case 20114: // White Lion
		// Special Lv2
		case 20115: // Wild Battle Boar
		case 20116: // Fight Wolf
		case 20117: // Storm Tiger
		case 20118: // Battle Lion (bugged)
		case 20205: // Wild Battle Boar (alternative)
		case 20206: // Fight Wolf (alternative)
		case 20207: // Storm Tiger (alternative)
		case 20208: // Battle Lion (bugged) (alternative)
		// Royal Tigers
		case 20120: // blue
		case 20121: // dark red
		case 20122: // gold
		case 20123: // green
		case 20124: // pied
		case 20125: // white
		// Royal mounts (Special Lv3)
		case 20209: // Royal Boar
		case 20210: // Royal Wolf
		case 20211: // Royal Tiger
		case 20212: // Royal Lion
		//
		case 20215: // Rudolph m Lv3 (yes skill, yes atk)
		case 20218: // Rudolph f Lv3 (yes skill, yes atk)
		case 20225: // Dyno Lv3 (yes skill, yes atk)
		case 20230: // Turkey Lv3 (yes skill, yes atk)
		case 20231: // Leopard (no skill, yes atk)
		case 20232: // Black Panther (no skill, yes atk)
		case 20224: // Dyno Lv2 (no skill, yes atk)
		case 20221: // Polar Predator (no skill, yes atk)
		case 20219: // Equus Porphyreus (no skill, yes atk)

		// Custom mounts
		case 32000:
		case 32001:
		case 32002:
		case 32003:
		case 32004:
		case 32005:
		case 32006:
		case 32007:
		case 32009:
		case 32010:
		case 32011:
		case 32012:
		case 32013:
		case 32014:
		case 32015:
		case 32016:
		case 32017:
		case 32018:
		case 32019:
		case 32020:
		case 32021:
		case 32022:
		case 32023:
		case 32024:
		case 32025:
		case 32026:
		case 32027:
		case 32028:
		case 32029:
		case 32030:
		case 32031:
		case 32032:
		case 32033:
		case 32034:
		case 32035:
		case 32036:
		case 65002:
		case 65003:
		case 65004:
		case 65005:
		case 20244:
		case 20245:
		case 20246:
		case 20247:
		case 20109:
		case 20226: // Nightmare (no skill, yes atk)
		case 20227: // Unicorn (no skill, yes atk)
		case 20228: // Turkey Lv1 (no skill, no atk)
		case 20229: // Turkey Lv2 (no skill, yes atk)
		case 20142:
		case 20143:
		case 20144:
		case 20145:
		case 20146:
		case 36000: // halloween_2024_skeleton
		case 36001: // halloween_2024_skeleton_2
		// #MOUNT# <- adauga case-uri noi deasupra acestei linii (MILITARY)
		case 40003: // Turbo Surfboard
		case 40004:
		case 40005:

			return MOUNT_TYPE_MILITARY;
			break;
		// ### NO SKILL YES ATK (COMBAT)
		// @fixme116 begin
		case 20104: // normal combat horse (no guild)
		case 20105: // normal combat horse (guild member)
		case 20106: // normal combat horse (guild master)
			if (IsNew)
				return MOUNT_TYPE_NONE;
		// @fixme116 end
		case 20119: // Black Horse (no skill, yes atk)
		case 20214: // Rudolph m Lv2 (no skill, yes atk)
		case 20217: // Rudolph f Lv2 (no skill, yes atk)
		case 20220: // Comet (no skill, yes atk)
		case 20222: // Armoured Panda (no skill, yes atk)
			return MOUNT_TYPE_COMBAT;
			break;
		// ### NO SKILL NO ATK (NORMAL)
		// @fixme116 begin
		case 20101: // normal beginner horse (no guild)
		case 20102: // normal beginner horse (guild member)
		case 20103: // normal beginner horse (guild master)
			if (IsNew)
				return MOUNT_TYPE_NONE;
		// @fixme116 end
		case 20213: // Rudolph m Lv1 (no skill, no atk)
		case 20216: // Rudolph f Lv1 (no skill, no atk)
		// Special Lv1
		case 20201: // Boar Lv1 (no skill, no atk)
		case 20202: // Wolf Lv1 (no skill, no atk)
		case 20203: // Tiger Lv1 (no skill, no atk)
		case 20204: // Lion Lv1 (no skill, no atk)
		//
		case 20223: // Dyno Lv1 (no skill, no atk)
			return MOUNT_TYPE_NORMAL;
			break;
		default:
			return MOUNT_TYPE_NONE;
			break;
	}
}

UINT CInstanceBase::SHORSE::GetLevel()
{
	if (m_pkActor)
	{
#ifndef ENABLE_NO_MOUNT_CHECK
		return static_cast<UINT>(GetMountLevelByVnum(m_pkActor->GetRace(), false));
#else
		return (m_pkActor->GetRace()) ? MOUNT_TYPE_MILITARY : MOUNT_TYPE_NONE;
#endif
	}
	return 0;
}

bool CInstanceBase::SHORSE::IsNewMount()
{
#ifndef ENABLE_NO_MOUNT_CHECK
	if (m_pkActor)
	{
		DWORD dwMountVnum = m_pkActor->GetRace();
		eMountType mountType = GetMountLevelByVnum(dwMountVnum, true);
		return (mountType != MOUNT_TYPE_NONE) && (mountType != MOUNT_TYPE_NORMAL);
	}
#endif
	return false;
}

#ifdef ENABLE_STANDING_MOUNT
bool CInstanceBase::SHORSE::IsHoverBoard()
{
	if (!m_pkActor)
		return false;
	DWORD mount = m_pkActor->GetRace();
	
	if (IS_SURFBOARD(mount))
		return true;
	
	return false;
}
#endif

bool CInstanceBase::SHORSE::CanUseSkill()
{
	// ����ų�� ���� ������ 3 �̻��̾�߸� ��.
	if (IsMounting())
	{
#ifdef ENABLE_STANDING_MOUNT
		if (IsHoverBoard())
			return true;
#endif
		return 2 < GetLevel();
	}

	return true;
}

bool CInstanceBase::SHORSE::CanAttack()
{
	if (IsMounting())
	{
#ifdef ENABLE_STANDING_MOUNT
		if (IsHoverBoard())
			return true;
#endif
		if (GetLevel()<=1)
			return false;
	}

	return true;
}

bool CInstanceBase::SHORSE::IsMounting()
{
	return m_isMounting;
}

void CInstanceBase::SHORSE::Deform()
{
	if (!IsMounting())
		return;

	CActorInstance& rkActor = GetActorRef();
	// Deform/Render both gate on isShow() — a cull Hide left m_bUpdated false and
	// RenderWithOneTexture no-op'd until something else revived the mount.
	rkActor.ForceOpaqueVisible();
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	// Ridden SHORSE: never mega-batch. Stale batch world + solo Render = twin horse
	// offset 1–2s on mount/dismount (main PC is not BATCH_MOUNT / VS_INST).
	rkActor.SetMeshDeformBatchAllowed(false);
#endif
	const DWORD lodCount = rkActor.GetLODControllerCount();
	for (DWORD i = 0; i < lodCount; ++i)
	{
		CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
		if (!pLod || !pLod->isModelInstance())
			continue;
		CGrannyModelInstance* apMI[2] = {
			pLod->GetModelInstance(),
			pLod->GetHighestModelInstance(),
		};
		for (int mi = 0; mi < 2; ++mi)
		{
			CGrannyModelInstance* pMI = apMI[mi];
			if (!pMI || (mi == 1 && pMI == apMI[0]))
				continue;
			// Always clear — IdlePoseBank OFF; sticky SkipSharedPose froze gallop/"replay".
			if (pMI->IsSkipSharedPoseDeform())
			{
				pMI->SetSkipSharedPoseDeform(false);
				pMI->SetSharedPoseDonor(nullptr);
			}
#ifdef ENABLE_MESH_DEFORM_CS
			// BATCH_MOUNT: keep SkipCS when PreMark/Flush owns the horse mesh.
#if defined(ENABLE_BATCH_MOUNT) && ENABLE_BATCH_MOUNT
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
			CMobSkinnedInstancedRenderer& mob = CMobSkinnedInstancedRenderer::Instance();
			CPlayerSkinnedInstancedRenderer& player = CPlayerSkinnedInstancedRenderer::Instance();
			const bool bVsInstHorse = (mob.IsActive() && mob.ShouldSkipMeshDeformCSForModel(pMI))
				|| (player.IsActive() && player.ShouldSkipMeshDeformCSForModel(pMI));
#else
			const bool bVsInstHorse = false;
#endif
			if (bVsInstHorse)
				continue;
#endif
			if (pMI->IsSkipMeshDeformCS())
				pMI->SetSkipMeshDeformCS(false);
			if (pMI->IsSkipDeformMeshRender())
				pMI->SetSkipDeformMeshRender(false);
			if (pMI->IsSkipRigidMeshRender())
				pMI->SetSkipRigidMeshRender(false);
#endif
		}
	}
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	rkActor.SetMeshDeformBatchAllowed(false);
#endif
	rkActor.INSTANCEBASE_Deform();
}

void CInstanceBase::RenderMount()
{
	m_kHorse.Render();
}

void CInstanceBase::SHORSE::Render()
{
	if (!IsMounting())
		return;

	// One color draw per frame — Render() + RenderMount() both called this and
	// could land with different world matrices → twin horses offset 1–2s.
	// Keyed on the frame INDEX: FrameMSec is 1 ms granular, so at >1000 FPS
	// (close-up / sky-facing camera) the next frame got the same key and the
	// horse was skipped every other frame — "horse vanishes under the rider".
	const DWORD dwFrame = ELTimer_GetFrameIndex();
	if (m_dwLastRenderFrame == dwFrame)
		return;
	m_dwLastRenderFrame = dwFrame;

	CActorInstance& rkActor = GetActorRef();
	// Always opaque + visible — sticky alpha/SkipCS after summon looked like a
	// 10–30s missing horse until something else cleared flags.
	rkActor.ForceOpaqueVisible();
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	rkActor.SetMeshDeformBatchAllowed(false);
#endif
#ifdef ENABLE_MESH_DEFORM_CS
	{
		bool bAnyLeft = false;
		bool bAnySeen = false;
		// Per-controller pack state. The old gate returned as soon as ANY MI of
		// the horse was packed, so a horse whose body controller missed the pack
		// (budget trim / pack reject / LOD swap) while another part made it was
		// never drawn solo: rider on an invisible horse.
		CGrannyModelInstance* apPackedMI[8] = {};
		int nPackedMI = 0;
		const DWORD lodCount = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* apMI[2] = {
				pLod->GetModelInstance(),
				pLod->GetHighestModelInstance(),
			};
			bool bCtrlPacked = false;
#if defined(ENABLE_BATCH_MOUNT) && ENABLE_BATCH_MOUNT \
	&& defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
			{
				CMobSkinnedInstancedRenderer& mobR = CMobSkinnedInstancedRenderer::Instance();
				CPlayerSkinnedInstancedRenderer& playerR = CPlayerSkinnedInstancedRenderer::Instance();
				for (int mi = 0; mi < 2 && !bCtrlPacked; ++mi)
				{
					CGrannyModelInstance* pMI = apMI[mi];
					if (!pMI || pMI->IsEmpty())
						continue;
					if ((mobR.IsActive() && mobR.WasModelInstanced(pMI))
						|| (playerR.IsActive() && playerR.WasModelInstanced(pMI)))
						bCtrlPacked = true;
				}
			}
#endif
			if (bCtrlPacked)
			{
				// Whole controller drawn by the pack: neither its current nor its
				// highest MI may draw solo (current+highest split = twin horses).
				bAnySeen = true;
				for (int mi = 0; mi < 2; ++mi)
				{
					if (apMI[mi] && !apMI[mi]->IsEmpty() && nPackedMI < 8
						&& (mi == 0 || apMI[1] != apMI[0]))
						apPackedMI[nPackedMI++] = apMI[mi];
				}
				continue;
			}
			for (int mi = 0; mi < 2; ++mi)
			{
				CGrannyModelInstance* pMI = apMI[mi];
				if (!pMI || pMI->IsEmpty() || (mi == 1 && pMI == apMI[0]))
					continue;
				bAnyLeft = true;
				if (pMI->IsSkipSharedPoseDeform())
				{
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
				}
				if (pMI->IsSkipMeshDeformCS())
					pMI->SetSkipMeshDeformCS(false);
				if (pMI->IsSkipDeformMeshRender())
					pMI->SetSkipDeformMeshRender(false);
				if (pMI->IsSkipRigidMeshRender())
					pMI->SetSkipRigidMeshRender(false);
			}
		}
		// Every controller packed → nothing left for solo.
		if (bAnySeen && !bAnyLeft)
			return;
		// Mixed: solo draws only the unpacked controllers.
		for (int k = 0; k < nPackedMI; ++k)
			apPackedMI[k]->SetSkipDeformMeshRender(true);
	}
#endif
	// Solo horse whose current MI has no usable deform output this frame. Typical
	// case: approaching a rider swaps the mount LOD (far MI -> highest MI) AFTER
	// the frame's Deform pass and after VS_INST collect, so the new MI was never
	// sampled/skinned: no CS output, no world pose for the GPU-skinned fallback,
	// RenderWithOneTexture draws nothing -> rider sitting on an invisible horse.
	bool bHorseStale = false;
#ifdef ENABLE_MESH_DEFORM_CS
	{
		const DWORD lodCountChk = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCountChk; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI || pMI->IsEmpty() || pMI->IsSkipDeformMeshRender())
				continue;
			if (!pMI->IsMeshDeformCSReady() || !pMI->IsMeshDeformCSHasValidOutput())
				bHorseStale = true;
		}
	}
#endif
	// Show-only after a Hide'd Deform left !m_bUpdated → RenderWithOneTexture no-op.
	if (!rkActor.IsDeformUpdated() || bHorseStale)
		rkActor.INSTANCEBASE_Deform();
#ifdef AMERIA_PROBES_ON // horse_probe.txt logging only
	if (bHorseStale)
	{
		static DWORD s_dwHorseChkLog = 0;
		const DWORD dwNowChk = ELTimer_GetMSec();
		if (dwNowChk - s_dwHorseChkLog >= 250)
		{
			s_dwHorseChkLog = dwNowChk;
			if (FILE* fp = fopen("logs/horse_probe.txt", "a"))
			{
				const DWORD lodCountLog = rkActor.GetLODControllerCount();
				for (DWORD i = 0; i < lodCountLog; ++i)
				{
					CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
					if (!pLod || !pLod->isModelInstance())
						continue;
					CGrannyModelInstance* pMI = pLod->GetModelInstance();
					if (!pMI || pMI->IsEmpty())
						continue;
					fprintf(fp, "[%u] HORSECHK lod=%u mi=%p highest=%d csReady=%d csValid=%d skipCS=%d skipRender=%d deformUpd=%d\n",
						dwNowChk, i, (void*)pMI, pLod->GetHighestModelInstance() == pMI ? 1 : 0,
#ifdef ENABLE_MESH_DEFORM_CS
						pMI->IsMeshDeformCSReady() ? 1 : 0, pMI->IsMeshDeformCSHasValidOutput() ? 1 : 0,
						pMI->IsSkipMeshDeformCS() ? 1 : 0,
#else
						0, 0, 0,
#endif
						pMI->IsSkipDeformMeshRender() ? 1 : 0, rkActor.IsDeformUpdated() ? 1 : 0);
				}
				fclose(fp);
			}
		}
	}
#endif
#ifdef ENABLE_MESH_DEFORM_CS
	{
		const DWORD lodCount = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI || pMI->IsEmpty())
				continue;
			if (pMI->IsMeshDeformCSReady() && !pMI->IsMeshDeformCSHasValidOutput()
				&& !pMI->IsSkipMeshDeformCS())
				pMI->ForceDispatchMeshDeformCS();
		}
	}
#endif
	rkActor.Render();
}

void CInstanceBase::__AttachHorseSaddle()
{
	if (!IsMountingHorse())
		return;
	m_kHorse.m_pkActor->AttachModelInstance(CRaceData::PART_MAIN, "saddle", m_GraphicThingInstance, CRaceData::PART_MAIN);
}

void CInstanceBase::__DetachHorseSaddle()
{
	if (!IsMountingHorse())
		return;
	m_kHorse.m_pkActor->DetachModelInstance(CRaceData::PART_MAIN, m_GraphicThingInstance, CRaceData::PART_MAIN);
}

//////////////////////////////////////////////////////////////////////////////////////

void CInstanceBase::BlockMovement()
{
	m_GraphicThingInstance.BlockMovement();
}

bool CInstanceBase::IsBlockObject(const CGraphicObjectInstance& c_rkBGObj)
{
	return m_GraphicThingInstance.IsBlockObject(c_rkBGObj);
}

bool CInstanceBase::AvoidObject(const CGraphicObjectInstance& c_rkBGObj)
{
	return m_GraphicThingInstance.AvoidObject(c_rkBGObj);
}

///////////////////////////////////////////////////////////////////////////////////

bool __ArmorVnumToShape(int iVnum, DWORD * pdwShape)
{
	*pdwShape = iVnum;

	/////////////////////////////////////////

	if (0 == iVnum || 1 == iVnum)
		return false;

	if (!USE_ARMOR_SPECULAR)
		return false;

	CItemData * pItemData;
	if (!CItemManager::Instance().GetItemDataPointer(iVnum, &pItemData))
		return false;

	enum
	{
		SHAPE_VALUE_SLOT_INDEX = 3,
	};

	*pdwShape = pItemData->GetValue(SHAPE_VALUE_SLOT_INDEX);

	return true;
}

// 2004.07.05.myevan.�ý�ź�� ���̴� ����
class CActorInstanceBackground : public IBackground
{
	public:
		CActorInstanceBackground() {}
		virtual ~CActorInstanceBackground() {}
		bool IsBlock(int x, int y)
		{
			CPythonBackground& rkBG=CPythonBackground::Instance();
			return rkBG.isAttrOn(x, y, CTerrainImpl::ATTRIBUTE_BLOCK);
		}
};

static CActorInstanceBackground gs_kActorInstBG;

bool CInstanceBase::LessRenderOrder(CInstanceBase* pkInst)
{
	return GetRenderOrderKey() < pkInst->GetRenderOrderKey();
}

CInstanceBase::SRenderOrderKey CInstanceBase::GetRenderOrderKey()
{
	SRenderOrderKey k;
	k.alphaBucket = (__GetAlphaValue() < 1.0f) ? 1 : 0;
	k.race = GetRace();
	k.shape = GetShape();
	k.lod = __LessRenderOrder_GetLODLevel();
	k.weapon = m_awPart[CRaceData::PART_WEAPON];
	return k;
}

UINT CInstanceBase::__LessRenderOrder_GetLODLevel()
{
	CGrannyLODController* pLODCtrl=m_GraphicThingInstance.GetLODControllerPointer(0);
	if (!pLODCtrl)
		return 0;

	return pLODCtrl->GetLODLevel();
}

bool CInstanceBase::__Background_GetWaterHeight(const TPixelPosition& c_rkPPos, float* pfHeight)
{
	long lHeight;
	if (!CPythonBackground::Instance().GetWaterHeight(int(c_rkPPos.x), int(c_rkPPos.y), &lHeight))
		return false;

	*pfHeight = float(lHeight);

	return true;
}

bool CInstanceBase::__Background_IsWaterPixelPosition(const TPixelPosition& c_rkPPos)
{
	return CPythonBackground::Instance().isAttrOn(c_rkPPos.x, c_rkPPos.y, CTerrainImpl::ATTRIBUTE_WATER);
}

const float PC_DUST_RANGE = 2000.0f;
const float NPC_DUST_RANGE = 1000.0f;

DWORD CInstanceBase::ms_dwUpdateCounter=0;
DWORD CInstanceBase::ms_dwRenderCounter=0;
DWORD CInstanceBase::ms_dwDeformCounter=0;

CDynamicPool<CInstanceBase> CInstanceBase::ms_kPool;

bool CInstanceBase::__IsInDustRange()
{
	if (!__IsExistMainInstance())
		return false;

	CInstanceBase* pkInstMain=__GetMainInstancePtr();

	float fDistance=NEW_GetDistanceFromDestInstance(*pkInstMain);

	if (IsPC())
	{
		if (fDistance<=PC_DUST_RANGE)
			return true;
	}

	if (fDistance<=NPC_DUST_RANGE)
		return true;

	return false;
}

void CInstanceBase::__EnableSkipCollision()
{
	if (__IsMainInstance())
	{
		TraceError("CInstanceBase::__EnableSkipCollision - You should not skip your own collisions!!");
		return;
	}
	m_GraphicThingInstance.EnableSkipCollision();
}

void CInstanceBase::__DisableSkipCollision()
{
#ifdef __AUTO_HUNT__
	if (HasAffect(AFFECT_AUTO_HUNT))
		return;
	if (__IsMainInstance() && CPythonPlayer::Instance().GetAutoHuntStatus())
		return;
#endif
	m_GraphicThingInstance.DisableSkipCollision();
#ifdef __AUTO_HUNT__
	if (CActorInstance* pkHorse = GetHorseActorPtr())
		pkHorse->DisableSkipCollision();
#endif
}

bool CInstanceBase::__CanSkipCollision()
{
	return m_GraphicThingInstance.CanSkipCollision();
}

DWORD CInstanceBase::__GetShadowMapColor(float x, float y)
{
	CPythonBackground& rkBG=CPythonBackground::Instance();
	return rkBG.GetShadowMapColor(x, y);
}

float CInstanceBase::__GetBackgroundHeight(float x, float y)
{
	CPythonBackground& rkBG=CPythonBackground::Instance();
	if (!rkBG.IsMapReady())
		return 0.0f;
	return rkBG.GetHeight(x, y);
}

#ifdef ENABLE_FLY_MOUNT
bool CInstanceBase::GetFlyingState()
{
	return m_GraphicThingInstance.IsFlyingMode() ? true : false;
}

float CInstanceBase::GetCurrentHeight()
{
	return m_GraphicThingInstance.GetCurrentHeight();
}

void CInstanceBase::SetFlyingHeight(long val)
{
	m_GraphicThingInstance.SetFlyingHeight((float)val);
	m_GraphicThingInstance.SetCurrentHeight((float)val);
}

// Apelat la primirea "flystate 1" de la server: initializeaza zborul local.
void CInstanceBase::StartFly()
{
	TPixelPosition kPos;
	NEW_GetPixelPosition(&kPos);

	const float fStart = __GetBackgroundHeight(kPos.x, kPos.y) + 300.0f;

	m_GraphicThingInstance.SetFlyingMode(TRUE);
	m_GraphicThingInstance.SetFlyingHeight(fStart);
	m_GraphicThingInstance.SetCurrentHeight(fStart);

	kPos.z = fStart;
	NEW_SetPixelPosition(kPos);

	m_iFlyRefreshTime = ELTimer_GetMSec();
	m_fLastFlyingHeight = fStart;

	CPythonNetworkStream::Instance().SendNewMovements(0, fStart, GetVirtualID());
}

void CInstanceBase::StopFly()
{
	m_GraphicThingInstance.SetFlyingMode(FALSE);
}

void CInstanceBase::LandFly()
{
	m_GraphicThingInstance.SetFlyingMode(FALSE);
}

void CInstanceBase::update_fly_cycle(int type)
{
	CPythonNetworkStream::Instance().SendNewMovements(type, m_GraphicThingInstance.GetFlyingHeight(), GetVirtualID());
}

void CInstanceBase::update_land_cycle()
{
	CPythonNetworkStream::Instance().SendNewMovements(5, 1.0f, GetVirtualID());
}

// Per-frame, doar pentru actorul principal: controleaza inaltimea cu LShift/LCtrl
// si trimite update la server la 250ms.
void CInstanceBase::FlyingProcess()
{
	// doar actorul principal: input + trigger zbor
	if (!__IsMainInstance())
		return;

	CPythonApplication& rkApp = CPythonApplication::Instance();
	const bool bUp = rkApp.IsPressed(DIK_LSHIFT);		// urca
	const bool bDown = rkApp.IsPressed(DIK_LCONTROL);	// coboara

	// LShift + LCtrl simultan -> cere serverului pornirea zborului (server valideaza mountul)
	if (!m_GraphicThingInstance.IsFlyingMode())
	{
		if (bUp && bDown)
		{
			const int nowStart = (int)ELTimer_GetMSec();
			if ((nowStart - m_iFlyRefreshTime) >= 1000)		// anti-spam: max o cerere/sec
			{
				m_iFlyRefreshTime = nowStart;
				CPythonNetworkStream::Instance().SendChatPacket("/fly s");
			}
		}
		return;
	}

	TPixelPosition kPos;
	NEW_GetPixelPosition(&kPos);

	const float fGround = __GetBackgroundHeight(kPos.x, kPos.y);
	float fHeight = m_GraphicThingInstance.GetFlyingHeight();

	const float FLY_STEP = 15.0f;	// pas inaltime/cadru (tunabil)

	if (bUp)
		fHeight += FLY_STEP;
	if (bDown)
		fHeight -= FLY_STEP;

	if (fHeight < fGround)
		fHeight = fGround;

	m_GraphicThingInstance.SetFlyingHeight(fHeight);
	m_GraphicThingInstance.SetCurrentHeight(fHeight);

	kPos.z = fHeight;
	NEW_SetPixelPosition(kPos);

	// aterizare cand cobori si esti aproape de sol
	if (bDown && (fHeight - fGround) < 50.0f)
	{
		m_GraphicThingInstance.SetFlyingMode(FALSE);
		update_land_cycle();
		return;
	}

	// update la server la 250ms (anti-flood friendly)
	const int now = (int)ELTimer_GetMSec();
	if ((now - m_iFlyRefreshTime) >= 250)
	{
		m_iFlyRefreshTime = now;
		m_fLastFlyingHeight = fHeight;
		update_fly_cycle(0);
	}
}
#endif

#ifdef __MOVIE_MODE__

BOOL CInstanceBase::IsMovieMode()
{
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
	if (IsAffect(AFFECT_INVISIBILITY) && !__MainCanSeeHiddenThing())
		return true;
#else
	if (IsAffect(AFFECT_INVISIBILITY))
		return true;
#endif

	return false;
}

#endif

BOOL CInstanceBase::IsInvisibility()
{
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
	if (IsAffect(AFFECT_INVISIBILITY) && !__MainCanSeeHiddenThing())
		return true;
#else
	if (IsAffect(AFFECT_INVISIBILITY))
		return true;
#endif
	if (IsAffect(AFFECT_INVISIBILITY) || IsAffect(AFFECT_EUNHYEONG))
		return true;

	return false;
}

BOOL CInstanceBase::IsParalysis()
{
	return m_GraphicThingInstance.IsParalysis();
}

BOOL CInstanceBase::IsGameMaster()
{
	const std::string playerName = GetNameString();
	if (playerName.find("[") != std::string::npos)
		return TRUE;
	if (m_kAffectFlagContainer.IsSet(AFFECT_YMIR))
		return TRUE;
	return FALSE;
}

void CInstanceBase::RenderAllAttachingEffect()
{
	m_GraphicThingInstance.RenderAllAttachingEffect();
}

void CInstanceBase::SetCanSelect(bool value)
{
	m_CanSelect = value;
}


BOOL CInstanceBase::IsSameEmpire(CInstanceBase& rkInstDst)
{
//combat zone vegas
#if defined(WJ_COMBAT_ZONE)
	if (IsCombatZoneMap() || rkInstDst.IsCombatZoneMap())
		return FALSE;
#endif
//combat zone vegas end
	if (0 == rkInstDst.m_dwEmpireID)
		return TRUE;

	if (IsGameMaster())
		return TRUE;

	if (rkInstDst.IsGameMaster())
		return TRUE;

	if (rkInstDst.m_dwEmpireID==m_dwEmpireID)
		return TRUE;

	return FALSE;
}

DWORD CInstanceBase::GetEmpireID()
{
	return m_dwEmpireID;
}

DWORD CInstanceBase::GetGuildID()
{
	return m_dwGuildID;
}

#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
BYTE CInstanceBase::GetNewIsGuildName()
{
	return m_dwNewIsGuildName;
}
#endif

#ifdef ENABLE_SKILL_COLOR_SYSTEM
DWORD* CInstanceBase::GetSkillColor(DWORD dwSkillIndex)
{
	if (dwSkillIndex >= ESkillColorLength::MAX_COLOR_SLOTS)
		return NULL;

	return m_dwSkillColor[dwSkillIndex];
}
#endif

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
DWORD* CInstanceBase::GetEffectColor(DWORD dwSlot)
{
	if (dwSlot >= EEffectColorLength::MAX_EFFECT_COLOR_SLOTS)
		return NULL;

	return m_dwEffectColor[dwSlot];
}
#endif

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
void CInstanceBase::ChangeWeaponTraceColor(DWORD dwColor)
{
	m_dwWeaponTraceColor = dwColor;
	m_GraphicThingInstance.SetWeaponTraceColor(dwColor);
}
#endif


int CInstanceBase::GetAlignment()
{
	return m_sAlignment;
}

UINT CInstanceBase::GetAlignmentGrade()
{
#ifdef ENABLE_ALIGNMENT_SYSTEM
	// Rank titles 0..12 (classic 0..8 + 4 advanced ranks)
	if (m_sAlignment >= 40000)
		return 12;
	if (m_sAlignment >= 35000)
		return 11;
	if (m_sAlignment >= 30000)
		return 10;
	if (m_sAlignment >= 25000)
		return 9;
	if (m_sAlignment >= 12000)
		return 0;
	if (m_sAlignment >= 8000)
		return 1;
	if (m_sAlignment >= 4000)
		return 2;
	if (m_sAlignment >= 1000)
		return 3;
	if (m_sAlignment >= 0)
		return 4;
	if (m_sAlignment > -4000)
		return 5;
	if (m_sAlignment > -8000)
		return 6;
	if (m_sAlignment > -12000)
		return 7;
	return 8;
#else
	if (m_sAlignment >= 12000)
		return 0;
	else if (m_sAlignment >= 8000)
		return 1;
	else if (m_sAlignment >= 4000)
		return 2;
	else if (m_sAlignment >= 1000)
		return 3;
	else if (m_sAlignment >= 0)
		return 4;
	else if (m_sAlignment > -4000)
		return 5;
	else if (m_sAlignment > -8000)
		return 6;
	else if (m_sAlignment > -12000)
		return 7;
	return 8;
#endif
}

int CInstanceBase::GetAlignmentType()
{
#ifdef ENABLE_ALIGNMENT_SYSTEM
	switch (GetAlignmentGrade())
	{
		case 0:
		case 1:
		case 2:
		case 3:
		case 9:
		case 10:
		case 11:
		case 12:
			return ALIGNMENT_TYPE_WHITE;
		case 4:
			return ALIGNMENT_TYPE_NORMAL;
		case 5:
		case 6:
		case 7:
		case 8:
			return ALIGNMENT_TYPE_DARK;
		default:
			return ALIGNMENT_TYPE_NORMAL;
	}
#else
	switch (GetAlignmentGrade())
	{
		case 0:
		case 1:
		case 2:
		case 3:
		case 4:
		{
			return ALIGNMENT_TYPE_WHITE;
			break;
		}

		case 5:
		case 6:
		case 7:
		case 8:
		{
			return ALIGNMENT_TYPE_DARK;
			break;
		}
	}
	return ALIGNMENT_TYPE_NORMAL;
#endif
}

BYTE CInstanceBase::GetPKMode()
{
	return m_byPKMode;
}

bool CInstanceBase::IsKiller()
{
	return m_isKiller;
}

bool CInstanceBase::IsPartyMember()
{
	return m_isPartyMember;
}

BOOL CInstanceBase::IsInSafe()
{
	const TPixelPosition& c_rkPPosCur=m_GraphicThingInstance.NEW_GetCurPixelPositionRef();
	if (CPythonBackground::Instance().isAttrOn(c_rkPPosCur.x, c_rkPPosCur.y, CTerrainImpl::ATTRIBUTE_BANPK))
		return TRUE;

	return FALSE;
}

float CInstanceBase::CalculateDistanceSq3d(const TPixelPosition& c_rkPPosDst)
{
	const TPixelPosition& c_rkPPosSrc=m_GraphicThingInstance.NEW_GetCurPixelPositionRef();
	return SPixelPosition_CalculateDistanceSq3d(c_rkPPosSrc, c_rkPPosDst);
}

void CInstanceBase::OnSelected()
{
#ifdef __MOVIE_MODE__
	if (!__IsExistMainInstance())
		return;
#endif

	if (!m_CanSelect)
		return;

	if (IsStoneDoor())
		return;

	if (IsDead())
		return;

	__AttachSelectEffect();
}

void CInstanceBase::OnUnselected()
{
	__DetachSelectEffect();
}

void CInstanceBase::OnTargeted()
{
#ifdef __MOVIE_MODE__
	if (!__IsExistMainInstance())
		return;
#endif

	if (IsStoneDoor())
		return;

	if (IsDead())
		return;

	__AttachTargetEffect();
}

void CInstanceBase::OnUntargeted()
{
	__DetachTargetEffect();
}

void CInstanceBase::DestroySystem()
{
	ms_kPool.Clear();
}

void CInstanceBase::CreateSystem(UINT uCapacity)
{
	ms_kPool.Create(uCapacity);

	memset(ms_adwCRCAffectEffect, 0, sizeof(ms_adwCRCAffectEffect));

	ms_fDustGap=260.0f;
	// Hoof cadence — denser than walk dust so each step kicks a visible puff.
	ms_fHorseDustGap=300.0f;
}

CInstanceBase* CInstanceBase::New()
{
	return ms_kPool.Alloc();
}

void CInstanceBase::Delete(CInstanceBase* pkInst)
{
	if (pkInst)
		InstanceBase_ForgetEnterViewVID(pkInst->GetVirtualID());
	pkInst->Destroy();
	ms_kPool.Free(pkInst);
}

void CInstanceBase::SetMainInstance()
{
	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();

	DWORD dwVID=GetVirtualID();
	rkChrMgr.SetMainInstance(dwVID);

	m_GraphicThingInstance.SetMainInstance();
}

CInstanceBase* CInstanceBase::__GetMainInstancePtr()
{
	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	return rkChrMgr.GetMainInstancePtr();
}

void CInstanceBase::__ClearMainInstance()
{
	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	rkChrMgr.ClearMainInstance();
}

/* ���� �÷��̾� ĳ�������� ����.*/
bool CInstanceBase::__IsMainInstance()
{
	if (this==__GetMainInstancePtr())
		return true;

	return false;
}

bool CInstanceBase::__IsExistMainInstance()
{
	if(__GetMainInstancePtr())
		return true;
	else
		return false;
}

bool CInstanceBase::__MainCanSeeHiddenThing()
{
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
	CInstanceBase * pInstance = __GetMainInstancePtr();
	return (pInstance) ? TRUE == pInstance->IsGameMaster() : false;
#else
	return false;
#endif
}

float CInstanceBase::__GetBowRange()
{
	float fRange = 2500.0f - 100.0f;

	if (__IsMainInstance())
	{
		IAbstractPlayer& rPlayer=IAbstractPlayer::GetSingleton();
		fRange += float(rPlayer.GetStatus(POINT_BOW_DISTANCE));
	}

	return fRange;
}

CInstanceBase* CInstanceBase::__FindInstancePtr(DWORD dwVID)
{
	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	return rkChrMgr.GetInstancePtr(dwVID);
}

bool CInstanceBase::__FindRaceType(DWORD dwRace, BYTE* pbType)
{
	CPythonNonPlayer& rkNonPlayer=CPythonNonPlayer::Instance();
	return rkNonPlayer.GetInstanceType(dwRace, pbType);
}

#ifdef AMERIA_PROBES_ON
// Appear latency probe -> logs/appear_probe.txt (1 Hz while something spawns).
// Create -> first frame the actor really draws, per category, plus WHY entities
// that already exist are still not drawn (pets-before-riders on map join).
namespace
{
	enum EApCat { AP_PC_MOUNT, AP_PC_FOOT, AP_PET, AP_OTHER, AP_CAT_N };
	enum EApWhy { AP_W_NOT_CALLED, AP_W_CANRENDER, AP_W_BEHIND, AP_W_NODEFORM, AP_W_HORSE_NODEFORM, AP_W_N };
	struct SAppearRec { DWORD t0; BYTE cat; BYTE why; };
	std::unordered_map<DWORD, SAppearRec> g_apPending;
	DWORD g_apSum[AP_CAT_N] = {}, g_apMax[AP_CAT_N] = {}, g_apCnt[AP_CAT_N] = {};
	DWORD g_apLastFlush = 0;

	BYTE AppearCat(CInstanceBase& r)
	{
		if (r.IsPC() && !r.IsPoly())
			return (BYTE)(r.IsMountingHorse() ? AP_PC_MOUNT : AP_PC_FOOT);
		if (r.IsPet() || (r.GetRace() >= 34001 && r.GetRace() <= 34099))
			return AP_PET;
		return AP_OTHER;
	}
	void AppearFlush()
	{
		const DWORD now = ELTimer_GetMSec();
		if (g_apLastFlush == 0) { g_apLastFlush = now; return; }
		if (now - g_apLastFlush < 1000)
			return;
		g_apLastFlush = now;
		DWORD waitN[AP_CAT_N][AP_W_N] = {};
		DWORD waitTot = 0;
		CPythonCharacterManager& rkChr = CPythonCharacterManager::Instance();
		for (auto it = g_apPending.begin(); it != g_apPending.end();)
		{
			if (!rkChr.GetInstancePtr(it->first)) { it = g_apPending.erase(it); continue; }
			if (now - it->second.t0 >= 250)
			{
				++waitN[it->second.cat][it->second.why < AP_W_N ? it->second.why : 0];
				++waitTot;
			}
			++it;
		}
		DWORD cntTot = 0;
		for (int c = 0; c < AP_CAT_N; ++c) cntTot += g_apCnt[c];
		if (cntTot == 0 && waitTot == 0)
			return;
		if (FILE* fp = fopen("logs/appear_probe.txt", "a"))
		{
			static const char* kCat[AP_CAT_N] = { "pcMount", "pcFoot", "pet", "other" };
			fprintf(fp, "==== t=%lu pending=%u\n", (unsigned long)now, (unsigned)g_apPending.size());
			for (int c = 0; c < AP_CAT_N; ++c)
			{
				fprintf(fp, "  %-8s appeared=%4lu avgMs=%6lu maxMs=%6lu | waiting>250ms: notCalled=%lu canRender=%lu behind=%lu noDeform=%lu horseNoDeform=%lu\n",
					kCat[c], (unsigned long)g_apCnt[c],
					(unsigned long)(g_apCnt[c] ? g_apSum[c] / g_apCnt[c] : 0), (unsigned long)g_apMax[c],
					(unsigned long)waitN[c][AP_W_NOT_CALLED], (unsigned long)waitN[c][AP_W_CANRENDER],
					(unsigned long)waitN[c][AP_W_BEHIND], (unsigned long)waitN[c][AP_W_NODEFORM],
					(unsigned long)waitN[c][AP_W_HORSE_NODEFORM]);
			}
			fclose(fp);
		}
		for (int c = 0; c < AP_CAT_N; ++c) { g_apSum[c] = g_apMax[c] = g_apCnt[c] = 0; }
	}
	void AppearOnCreate(CInstanceBase& r)
	{
		const DWORD vid = r.GetVirtualID();
		if (vid == 0)
			return;
		SAppearRec rec{ ELTimer_GetMSec(), AppearCat(r), (BYTE)AP_W_NOT_CALLED };
		g_apPending[vid] = rec;
	}
	void AppearOnRenderSkip(CInstanceBase& r, BYTE why)
	{
		auto it = g_apPending.find(r.GetVirtualID());
		if (it != g_apPending.end())
			it->second.why = why;
		AppearFlush();
	}
	void AppearOnDraw(CInstanceBase& r)
	{
		AppearFlush();
		auto it = g_apPending.find(r.GetVirtualID());
		if (it == g_apPending.end())
			return;
		CActorInstance& rkA = r.GetGraphicThingInstanceRef();
		if (!rkA.IsDeformUpdated())
		{
			it->second.why = AP_W_NODEFORM;
			return;
		}
		if (r.IsMountingHorse())
		{
			CActorInstance* pHorse = r.GetHorseActorPtr();
			if (pHorse && !pHorse->IsDeformUpdated())
			{
				it->second.why = AP_W_HORSE_NODEFORM;
				return;
			}
		}
		// Category re-read: mount state may arrive after Create.
		const BYTE cat = AppearCat(r);
		const DWORD dt = ELTimer_GetMSec() - it->second.t0;
		g_apSum[cat] += dt;
		++g_apCnt[cat];
		if (dt > g_apMax[cat])
			g_apMax[cat] = dt;
		g_apPending.erase(it);
	}
}
#define APPEAR_ON_CREATE(r) AppearOnCreate(r)
#define APPEAR_ON_SKIP(r, w) AppearOnRenderSkip(r, (BYTE)(w))
#define APPEAR_ON_DRAW(r) AppearOnDraw(r)
#else
#define APPEAR_ON_CREATE(r) ((void)0)
#define APPEAR_ON_SKIP(r, w) ((void)0)
#define APPEAR_ON_DRAW(r) ((void)0)
#endif

bool CInstanceBase::Create(const SCreateData& c_rkCreateData)
{
	if (c_rkCreateData.m_isMain)
		IAbstractApplication::GetSingleton().SkipRenderBuffering(300);

	SetInstanceType(c_rkCreateData.m_bType);

#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	m_GraphicThingInstance.SetRaceDataStoneShapeEvent(c_rkCreateData.m_dwRace);
#endif

	const auto npcRaceIndex = CPythonNonPlayer::Instance().GetNPCWear(c_rkCreateData.m_dwRace, NPC_WEAR_RACE);
#ifdef __BUFFI_SUPPORT__
	if (65000 == c_rkCreateData.m_dwRace || 65100 == c_rkCreateData.m_dwRace)
	{
		SetInstanceType(CActorInstance::TYPE_PC);
		SetBuffi(true);

		// 65000 = female shaman (race 3), 65100 = male shaman (race 7)
		if (!SetRace(c_rkCreateData.m_dwRace == 65000 ? 3 : 7))
			return false;
	}
	else
	{
#endif
#ifdef ENABLE_NPC_WEAR_ITEM
		if (npcRaceIndex != -1)
		{
			if (!SetRace(npcRaceIndex))
				return false;
		}
		else
		{
			if (!SetRace(c_rkCreateData.m_dwRace))
				return false;
		}
#else
		if (!SetRace(c_rkCreateData.m_dwRace))
			return false;
#endif
	}

	SetVirtualID(c_rkCreateData.m_dwVID);

	if (c_rkCreateData.m_isMain)
		SetMainInstance();

	if (IsGuildWall())
	{
		unsigned center_x;
		unsigned center_y;

		c_rkCreateData.m_kAffectFlags.ConvertToPosition(&center_x, &center_y);

		float center_z = __GetBackgroundHeight(center_x, center_y);
		NEW_SetPixelPosition(TPixelPosition(float(c_rkCreateData.m_lPosX), float(c_rkCreateData.m_lPosY), center_z));
	}
	else
	{
		SCRIPT_SetPixelPosition(float(c_rkCreateData.m_lPosX), float(c_rkCreateData.m_lPosY));
	}

#ifdef ENABLE_NPC_WEAR_ITEM
	if (npcRaceIndex != -1)
	{
		CPythonNonPlayer& nonPlayer = CPythonNonPlayer::Instance();

		const auto mount = nonPlayer.GetNPCWear(c_rkCreateData.m_dwRace, NPC_WEAR_MOUNT);
		if (mount != 0)
			MountHorse(mount);
		SetArmor(nonPlayer.GetNPCWear(c_rkCreateData.m_dwRace, NPC_WEAR_ARMOR));
		SetWeapon(nonPlayer.GetNPCWear(c_rkCreateData.m_dwRace, NPC_WEAR_WEAPON));
		SetHair(nonPlayer.GetNPCWear(c_rkCreateData.m_dwRace, NPC_WEAR_HAIR));
		SetSash(nonPlayer.GetNPCWear(c_rkCreateData.m_dwRace, NPC_WEAR_ACCE)-85000);
		for (int i = 0; i < CHR_SHINING_NUM; i++)
			SetShining(i, nonPlayer.GetNPCWear(c_rkCreateData.m_dwRace, NPC_WEAR_SHINING_WEAPON1 + i));
	}
	else
	{
		if (0 != c_rkCreateData.m_dwMountVnum)
			MountHorse(c_rkCreateData.m_dwMountVnum);
		SetArmor(c_rkCreateData.m_dwArmor);
	}
#else
	if (0 != c_rkCreateData.m_dwMountVnum)
		MountHorse(c_rkCreateData.m_dwMountVnum);

	SetArmor(c_rkCreateData.m_dwArmor);
#endif

	if (IsPC() || IsBuffi())
	{
		SetHair(c_rkCreateData.m_dwHair);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		ChangeSkillColor(*c_rkCreateData.m_dwSkillColor);
		memcpy(m_dwSkillColor, *c_rkCreateData.m_dwSkillColor, sizeof(m_dwSkillColor));
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		memcpy(m_dwEffectColor, *c_rkCreateData.m_dwEffectColor, sizeof(m_dwEffectColor));
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
		ChangeWeaponTraceColor(c_rkCreateData.m_dwWeaponTraceColor);
#endif
#ifdef ENABLE_SHINING_SYSTEM
		if (IsBuffi())
		{
			//for (int i = 0; i < CHR_SHINING_NUM; i++)
			//	TraceError("BUFFI shining slot %d = %u", i, c_rkCreateData.m_dwShining[i]);
		}

		for (int i = 0; i < CHR_SHINING_NUM; i++)
			SetShining(i, c_rkCreateData.m_dwShining[i]);
#endif
		#ifdef ENABLE_SASH_SYSTEM
		SetSash(c_rkCreateData.m_dwSash);
		#endif
#ifdef ELEMENT_SPELL_WORLDARD
		SetElementEffect(c_rkCreateData.m_dwElementsEffect);
#endif
#ifdef ENABLE_AURA_SYSTEM
		SetAura(c_rkCreateData.m_dwAura);
#endif
		//SetWeapon(c_rkCreateData.m_dwWeapon);
		SetWeapon(c_rkCreateData.m_dwWeapon, c_rkCreateData.m_dwArrowType);

#ifdef ENABLE_SHINING_SYSTEM
		if (IsBuffi())
		{
			// TEST: for??m un shining hardcodat
			// SetShining(0, 65000); // pune un vnum REAL de shining de la tine din item_proto
			AttachShiningEffect(c_rkCreateData.m_dwWeapon);
		}
		else
		{
			for (int i = 0; i < CHR_SHINING_NUM; i++)
				SetShining(i, c_rkCreateData.m_dwShining[i]);
			AttachShiningEffect(c_rkCreateData.m_dwWeapon);
		}
#endif

#ifdef ENABLE_SHINING_SYSTEM
		if (!AttachShiningEffect(c_rkCreateData.m_dwWeapon))
			TraceError("Error on shining attachment!");
#endif

#if defined(WJ_COMBAT_ZONE)	
		SetCombatZoneRank(c_rkCreateData.combat_zone_rank);
		SetCombatZonePoints(c_rkCreateData.combat_zone_points);
#endif
	}

	__Create_SetName(c_rkCreateData);
#ifdef ENABLE_YOHARA_SYSTEM
	if(IsPC())
		m_dwConquerorLevel = c_rkCreateData.m_dwConquerorLevel;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	if(IsPC())
		SetLanguage(c_rkCreateData.m_stLanguage);
#endif

#ifdef __SKILL_COSTUME__
	if(IsPC())
		SetSkillMotion(c_rkCreateData.m_bSkillMotion);
#endif

#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
	if (IsEnemy() && CPythonSystem::Instance().IsShowMobLevel())
		m_dwLevel = CPythonNonPlayer::Instance().GetMonsterLevel(GetRace());
	else
		m_dwLevel = c_rkCreateData.m_dwLevel;
#else
	m_dwLevel = c_rkCreateData.m_dwLevel;
#endif


	

	m_dwGuildID = c_rkCreateData.m_dwGuildID;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	m_dwNewIsGuildName = c_rkCreateData.m_dwNewIsGuildName;
#endif
	m_dwEmpireID = c_rkCreateData.m_dwEmpireID;

	SetVirtualNumber(c_rkCreateData.m_dwRace);
	SetRotation(c_rkCreateData.m_fRot);

	SetAlignment(c_rkCreateData.m_sAlignment);
#ifdef NEW_PET_SYSTEM
	SetLevelText(c_rkCreateData.m_dwLevel);
#endif
	SetPKMode(c_rkCreateData.m_byPKMode);

	SetMoveSpeed(c_rkCreateData.m_dwMovSpd);
	SetAttackSpeed(c_rkCreateData.m_dwAtkSpd);
#ifdef __ACHIEVEMENT__
	SetAchievementTitle(c_rkCreateData.m_wAchievementTitle);
	SetAchievementCustomTitle(
		c_rkCreateData.m_bAchievementCustomTitleStatus,
		c_rkCreateData.m_szAchievementCustomTitle,
		c_rkCreateData.m_bAchievementCustomTitleText,
		c_rkCreateData.m_bAchievementCustomTitleOutline
	);
#endif
#ifdef ENABLE_GAME_STATISTICS
	SetTitleIndex(c_rkCreateData.m_bRankingTitleIndex);
#endif
#ifdef ENABLE_PLAYTIME_ICON
	SetPlayTime(c_rkCreateData.m_dwPlayTime);
#endif
// #ifdef NEW_PET_SYSTEM
	// if(m_dwRace == 34041 ||m_dwRace == 34045 || m_dwRace == 34049 ||m_dwRace == 34053 ||m_dwRace == 34042 ||m_dwRace == 34046 ||m_dwRace == 34050 ||m_dwRace == 34054){
		// float scale = c_rkCreateData.m_dwLevel * 0.005f + 0.75f;
		// m_GraphicThingInstance.SetScaleNew(scale, scale, scale);
	// }
	// else
		// m_GraphicThingInstance.SetScaleNew(1.0f,1.0f,1.0f);
// #endif
	// NOTE : Dress �� �԰� ������ Alpha �� ���� �ʴ´�.
	if (!IsWearingDress())
	{
		// PC/Pet/Mount: always instant alpha. SPAWN fade left bodies invisible while
		// pets (already opaque) showed first for seconds in crowded maps.
		if (IsPC() || IsPet() || IsMount() || IsMountingHorse()
			|| (c_rkCreateData.m_dwMountVnum != 0))
		{
			m_GraphicThingInstance.SetAlphaValue(1.0f);
		}
		else
		{
			float fAppearDuration = 0.5f;
			const unsigned alive = CPythonCharacterManager::Instance().GetAliveEntityCount();
			if (alive >= 40u)
				fAppearDuration = 0.0f;

			if (fAppearDuration <= 0.0f)
			{
				m_GraphicThingInstance.SetAlphaValue(1.0f);
			}
			else
			{
				m_GraphicThingInstance.SetAlphaValue(0.0f);
				m_GraphicThingInstance.BlendAlphaValue(1.0f, fAppearDuration);
			}
		}
	}

#ifdef ENABLE_MOB_SCALE_SYSTEM
	// SetScaleWorld (ca stone/boss): scale pe m_worldMatrix -> model + efecte atasate + coliziuni
	{
		float fx = 1.0f, fy = 1.0f, fz = 1.0f;
		if (!IsPC() && !IsMount() &&
			CPythonNonPlayer::Instance().GetScale(c_rkCreateData.m_dwRace, fx, fy, fz))
		{
			m_GraphicThingInstance.SetScaleWorld(fx, fy, fz);
		}
	}
#endif


	if(IsMount())
	{
		// Use SetScaleWorld instead of SetScale so effects also get scaled via m_worldMatrix
		float fScale = static_cast<float>(50.0 / 100.0f); // 50% scale
		m_GraphicThingInstance.SetScaleWorld(fScale, fScale, fScale);
	}

#if defined(ATH64_POSE_BAKE) && ATH64_POSE_BAKE
	// v117 pose bake prototype: non-PC actors only (mobs, NPC, pets, mounts).
	// Explicit false for PCs: pooled instances / LOD controllers are reused.
	{
		const bool bBake = !IsPC() && !IsBuffi();
		const DWORD nLod = m_GraphicThingInstance.GetLODControllerCount();
		for (DWORD i = 0; i < nLod; ++i)
		{
			CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(i);
			if (pLod)
				pLod->SetPoseBakeAllowed(bBake);
		}
	}
#endif

	if (!IsGuildWall())
	{
		SetAffectFlagContainer(c_rkCreateData.m_kAffectFlags);
	}

	// NOTE : �ݵ�� Affect ���� �Ŀ� �ؾ� ��
#if defined(__BL_BATTLE_ROYALE__)
	if (!CPythonBackground::Instance().IsBattleRoyaleMap() || !PythonBattleRoyaleManager::Instance().IsPCTextTailHided() || !IsPC())
	{
		AttachTextTail();
		RefreshTextTail();
	}
#else
	AttachTextTail();
	RefreshTextTail();
#endif

#ifdef STONE_SCALE
	UpdateStoneScale();
#endif

	if (c_rkCreateData.m_dwStateFlags & ADD_CHARACTER_STATE_SPAWN)
	{
		// if (IsAffect(AFFECT_SPAWN))
			// __AttachEffect(EFFECT_SPAWN_APPEAR);

		if (IsPC())
		{
			Refresh(CRaceMotionData::NAME_WAIT, true);
		}
		else if (IsStone())
		{
			// Play SPAWN once (sky-fall). InterceptOnce → WAIT at end (no loop).
			// Old snap-to-end+SkipEvents killed the fall; SetMotionAtEnd alone
			// with dwcurFrame=0 re-fired every EFFECT (~10–15×) — avoid both.
			Refresh(CRaceMotionData::NAME_SPAWN, false);
			m_bMetinNeedXform = true;
			m_bMetinStaticXformReady = false;
			METIN_VIS_LOG("VID=%u Create SPAWN(once) race=%u", GetVirtualID(), c_rkCreateData.m_dwRace);
			{
				static bool s_bVisSession;
				if (!s_bVisSession)
				{
					s_bVisSession = true;
					MetinVisDiag::ResetSession();
				}
			}
			MetinVisDiag::LogStoneSnapshot(GetVirtualID(), "CREATE_AFTER_SPAWN");
		}
		else
		{
			Refresh(CRaceMotionData::NAME_SPAWN, false);
		}
	}
	else
	{
		Refresh(CRaceMotionData::NAME_WAIT, true);
	}

	__AttachEmpireEffect(c_rkCreateData.m_dwEmpireID);

#ifdef ENABLE_PVP_CAMERA_MODE
	if (CPythonPlayer::Instance().GetCameraMode() && CPythonPlayer::Instance().GetMainCharacterName() == c_rkCreateData.m_stName)
		CPythonPlayer::Instance().SetMainCharacterIndex(GetVirtualID());
#endif

	RegisterBoundingSphere();
	// Spawn visible immediately — ArmCullShowGrace + actor never-Hide in cull.
	m_GraphicThingInstance.ArmCullShowGrace(5000);
	// SPAWN/WAIT fire CHARACTER_HIDE before SHOW. Without this, mobs/metin/horses
	// stay alpha-0 + m_isHiding until a late SHOW keyframe (looks like "missing for minutes").
	// Same fix as SHORSE::Create / MountHorse (see ActorInstance::ForceOpaqueVisible).
	m_GraphicThingInstance.SetSuppressMotionHide(TRUE);
	m_GraphicThingInstance.ForceOpaqueVisible();
	m_GraphicThingInstance.UpdateBoundingSphere();

	auto bossRank = CPythonNonPlayer::Instance().GetMonsterRank(c_rkCreateData.m_dwRace);
	auto bossType = CPythonNonPlayer::Instance().GetMonsterType(c_rkCreateData.m_dwRace);
	if (bossRank >= 4 && bossType == 0)
		__AttachBossEffect();

	if (c_rkCreateData.m_dwStateFlags & ADD_CHARACTER_STATE_DEAD)
		m_GraphicThingInstance.DieEnd();

	SetStateFlags(c_rkCreateData.m_dwStateFlags);

	m_GraphicThingInstance.SetBattleHitEffect(ms_adwCRCAffectEffect[EFFECT_HIT]);

#ifdef ENABLE_NEW_PET_SYSTEM
	RefreshModelScale();
#endif
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	const DWORD dwBodyColor = CPythonNonPlayer::Instance().GetMonsterColor(c_rkCreateData.m_dwRace);
	if (dwBodyColor)
	{
		if (IsStone() && MetinstoneSwap::Manager::Instance().GetEventFlag())
		{
			const MetinstoneSwap::SwapInfo* swapInfo = MetinstoneSwap::Manager::Instance().GetSwapDataByVnum(c_rkCreateData.m_dwRace);
			if (!swapInfo || swapInfo->use_color)
				SetColorOperation(dwBodyColor);
		}
		else
		{
			SetColorOperation(dwBodyColor);
		}
	}

	if (IsStone() && MetinstoneSwap::Manager::Instance().GetEventFlag())
	{
		const MetinstoneSwap::SwapInfo* swapInfo = MetinstoneSwap::Manager::Instance().GetSwapDataByVnum(c_rkCreateData.m_dwRace);
		if (swapInfo)
			ChangeStoneShape(c_rkCreateData.m_dwRace, swapInfo->swap_vnum);
	}
#else
	if (!IsPC())
	{
		DWORD dwBodyColor = CPythonNonPlayer::Instance().GetMonsterColor(c_rkCreateData.m_dwRace);
		if (0 != dwBodyColor)
		{
			SetModulateRenderMode();
			SetAddColor(dwBodyColor);
		}
	}
#endif

	__AttachHorseSaddle();
	// Create mounts BEFORE SetWeapon — MountHorse's RefreshState ran with bare
	// MODE_HORSE (weapon still 0). Re-apply seat WAIT now that gear is attached.
	if (IsMountingHorse())
	{
		m_GraphicThingInstance.SetFreezeModelClock(false);
		RefreshState(CRaceMotionData::NAME_WAIT, true);
	}

	// ��� �ɺ��� ���� �ӽ� �ڵ�, ���� ��ġ�� ã�� ��
	const int c_iGuildSymbolRace = 14200;
	if (c_iGuildSymbolRace == GetRace())
	{
		DWORD dwGuildID = m_dwGuildID;
		if (dwGuildID == 0)
			dwGuildID = CPythonNetworkStream::Instance().GetGuildID();
		std::string strFileName = GetGuildSymbolFileName(dwGuildID);
		if (dwGuildID != 0 && IsFile(strFileName.c_str()))
			m_GraphicThingInstance.ChangeMaterial(strFileName.c_str());
	}

#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
	if (IsAffect(AFFECT_INVISIBILITY) && __MainCanSeeHiddenThing())
		m_GraphicThingInstance.BlendAlphaValue(0.5f, 0.5f);
#endif

	const CPythonNonPlayer::TMobTable* pMobTable = CPythonNonPlayer::Instance().GetTable(GetRace());
	if (pMobTable)
		m_GraphicThingInstance.SetRank(pMobTable->bRank);
	APPEAR_ON_CREATE(*this);
	return true;
}

void CInstanceBase::UpdateGuildSymbolMaterial()
{
	const int c_iGuildSymbolRace = 14200;
	if (c_iGuildSymbolRace != GetRace())
		return;

	DWORD dwGuildID = m_dwGuildID;
	if (dwGuildID == 0)
		dwGuildID = CPythonNetworkStream::Instance().GetGuildID();
	if (dwGuildID == 0)
		return;

	std::string strFileName = GetGuildSymbolFileName(dwGuildID);
	if (IsFile(strFileName.c_str()))
		m_GraphicThingInstance.ChangeMaterial(strFileName.c_str());
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
void CInstanceBase::ChangeSkillColor(const DWORD* c_dwSkillColor)
{
	if (!c_dwSkillColor)
		return;

	memcpy(m_dwSkillColor, c_dwSkillColor, sizeof(m_dwSkillColor));

	unsigned long ulSkillVnumColor[CRaceMotionData::SKILL_NUM][ESkillColorLength::MAX_EFFECT_COUNT];
	memset(ulSkillVnumColor, 0, sizeof(ulSkillVnumColor));

	unsigned long ulSkillColorSlot[ESkillColorLength::MAX_SKILL_COUNT + MAX_BUFF_COUNT][ESkillColorLength::MAX_EFFECT_COUNT];
	memcpy(ulSkillColorSlot, c_dwSkillColor, sizeof(ulSkillColorSlot));

	for (uint16_t byRace = 0; byRace < MAIN_RACE_MAX_NUM; byRace++)
	{
		uint16_t bySkillVnum = 0;
		switch (byRace)
		{
		case MAIN_RACE_WARRIOR_M:
			bySkillVnum = 1;
			break;
		case MAIN_RACE_ASSASSIN_W:
			bySkillVnum = 31;
			break;
		case MAIN_RACE_SURA_M:
			bySkillVnum = 76;
			break;
		case MAIN_RACE_SHAMAN_W:
			bySkillVnum = 111;
			break;
		case MAIN_RACE_WARRIOR_W:
			bySkillVnum = 16;
			break;
		case MAIN_RACE_ASSASSIN_M:
			bySkillVnum = 46;
			break;
		case MAIN_RACE_SURA_W:
			bySkillVnum = 61;
			break;
		case MAIN_RACE_SHAMAN_M:
			bySkillVnum = 91;
			break;
		default:
			continue;
		}
		if (bySkillVnum == 0)
			continue;
		uint16_t byNextSkillVnum = bySkillVnum;

		for (uint16_t bySkillSlot = 0; bySkillSlot < ESkillColorLength::MAX_SKILL_COUNT; bySkillSlot++)
		{
			if (bySkillSlot > 6)
				continue;

			for (uint16_t byLayer = 0; byLayer < ESkillColorLength::MAX_EFFECT_COUNT; ++byLayer)
			{
				ulSkillVnumColor[byNextSkillVnum][byLayer] = ulSkillColorSlot[byNextSkillVnum - bySkillVnum][byLayer];
			}
			++byNextSkillVnum;
		}
	}

	for (uint16_t byBuffSlot = ESkillColorLength::BUFF_BEGIN; byBuffSlot < ESkillColorLength::MAX_COLOR_SLOTS; byBuffSlot++)
	{
		BYTE byBuffSkillVnum = 0;
		switch (byBuffSlot)
		{
		case BUFF_BEGIN + 0:
			byBuffSkillVnum = 94;
			break;
		case BUFF_BEGIN + 1:
			byBuffSkillVnum = 95;
			break;
		case BUFF_BEGIN + 2:
			byBuffSkillVnum = 96;
			break;
		case BUFF_BEGIN + 3:
			byBuffSkillVnum = 110;
			break;
		case BUFF_BEGIN + 4:
			byBuffSkillVnum = 111;
			break;
		case BUFF_BEGIN + 5:
			byBuffSkillVnum = 175;
			break;
		}

		if (byBuffSkillVnum == 0)
			continue;

		// Skill 94/95/96 (shaman) sunt si in zona de skill activ (slot 0-5). Nu suprascrie
		// cu 0 (default) culoarea deja setata acolo - altfel buff-urile nu se mai coloreaza.
		for (uint16_t byLayer = 0; byLayer < ESkillColorLength::MAX_EFFECT_COUNT; ++byLayer)
		{
			const unsigned long ulBuffColor = ulSkillColorSlot[byBuffSlot][byLayer];
			if (ulBuffColor != 0)
				ulSkillVnumColor[byBuffSkillVnum][byLayer] = ulBuffColor;
		}
	}

	// Buffi vnums (164-167): always write, including 0 (default).
	// Skipping 0 left the previous custom tint on the actor table after reset.
	static const struct { uint16_t buffSlot; uint16_t buffiVnum; } s_aBuffiMap[] = {
		{ BUFF_BEGIN + 0, 164 },  // BUFFI HOSIN -> slot 6
		{ BUFF_BEGIN + 2, 165 },  // BUFFI GICHEON -> slot 8
		{ BUFF_BEGIN + 3, 166 },  // BUFFI KWAESOK -> slot 9
		{ BUFF_BEGIN + 4, 167 },  // BUFFI JEUNGRYEOK -> slot 10
	};
	for (int bi = 0; bi < _countof(s_aBuffiMap); ++bi)
	{
		for (uint16_t byLayer = 0; byLayer < ESkillColorLength::MAX_EFFECT_COUNT; ++byLayer)
		{
			ulSkillVnumColor[s_aBuffiMap[bi].buffiVnum][byLayer] =
				ulSkillColorSlot[s_aBuffiMap[bi].buffSlot][byLayer];
		}
	}

	m_GraphicThingInstance.ChangeSkillColor(*ulSkillVnumColor);

	// Particles bake skill tint at attach time — reattach so default (0) shows original MSE colors.
	__RefreshSkillColorAffectEffects();
}

void CInstanceBase::__RefreshSkillColorAffectEffects()
{
	static const UINT s_aSkillColorAffects[] = {
		AFFECT_CHEONGEUN,
		AFFECT_FALLEN_CHEONGEUN,
		AFFECT_GYEONGGONG,
		AFFECT_GWIGEOM,
		AFFECT_GONGPO,
		AFFECT_JUMAGAP,
		AFFECT_HOSIN,
		AFFECT_BOHO,
		AFFECT_KWAESOK,
		AFFECT_HEUKSIN,
		AFFECT_MUYEONG,
		AFFECT_GICHEON,
		AFFECT_JEUNGRYEOK,
		AFFECT_PABEOP,
		AFFECT_BUFFI_HOSIN,
		AFFECT_BUFFI_GICHEON,
		AFFECT_BUFFI_KWAESOK,
		AFFECT_BUFFI_JEUNGRYEO,
		AFFECT_RED_POSSESSION,
		AFFECT_BLUE_POSSESSION,
#ifdef ENABLE_PERFECT_BUFF
		AFFECT_HOSIN_PERFECT,
		AFFECT_BOHO_PERFECT,
		AFFECT_KWAESOK_PERFECT,
		AFFECT_GICHEON_PERFECT,
		AFFECT_JEUNGRYEOK_PERFECT,
#endif
	};

	for (size_t i = 0; i < _countof(s_aSkillColorAffects); ++i)
	{
		const UINT eAffect = s_aSkillColorAffects[i];
		if (eAffect >= AFFECT_NUM)
			continue;
		if (!m_adwCRCAffectEffect[eAffect])
			continue;

		__DetachEffect(m_adwCRCAffectEffect[eAffect]);
		m_adwCRCAffectEffect[eAffect] = 0;
		m_adwCRCAffectEffect[eAffect] = __AttachEffect(EFFECT_AFFECT + eAffect);
	}

	// Sword aura (geomgyeong) also reads skill color slot 4.
	if (m_kWarrior.m_dwGeomgyeongEffect)
	{
		__Warrior_SetGeomgyeongAffect(false);
		__Warrior_SetGeomgyeongAffect(true);
	}
}
#endif

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
void CInstanceBase::ChangeEffectColor(const DWORD* c_dwEffectColor)
{
	if (!c_dwEffectColor)
		return;

	memcpy(m_dwEffectColor, c_dwEffectColor, sizeof(m_dwEffectColor));

#ifdef ENABLE_SHINING_SYSTEM
	if (!AttachShiningEffect(m_awPart[CRaceData::PART_WEAPON]))
		TraceError("Error with shining attachment after effect color change");
#endif
}
#endif


void CInstanceBase::__Create_SetName(const SCreateData& c_rkCreateData)
{
	if (IsGoto())
	{
		SetNameString("", 0);
		return;
	}
	if (IsWarp())
	{
		__Create_SetWarpName(c_rkCreateData);
		return;
	}
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
	if (IsEnemy() && CPythonSystem::Instance().IsShowMobAIFlag() && CPythonNonPlayer::Instance().IsAggressive(GetRace()))
	{
		std::string strName = c_rkCreateData.m_stName;
		strName += "*";
		SetNameString(strName.c_str(), strName.length());
	}
	else
		SetNameString(c_rkCreateData.m_stName.c_str(), c_rkCreateData.m_stName.length());
#else
	SetNameString(c_rkCreateData.m_stName.c_str(), c_rkCreateData.m_stName.length());
#endif
}

void CInstanceBase::__Create_SetWarpName(const SCreateData& c_rkCreateData)
{
	const char * c_szName;
	if (CPythonNonPlayer::Instance().GetName(c_rkCreateData.m_dwRace, &c_szName))
	{
		std::string strName = c_szName;
		int iFindingPos = strName.find_first_of(" ", 0);
		if (iFindingPos > 0)
		{
			strName.resize(iFindingPos);
		}
		SetNameString(strName.c_str(), strName.length());
	}
	else
	{
		SetNameString(c_rkCreateData.m_stName.c_str(), c_rkCreateData.m_stName.length());
	}
}

void CInstanceBase::SetNameString(const char* c_szName, int len)
{
	m_stName.assign(c_szName, len);
}
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
void CInstanceBase::SetLanguage(BYTE c_szLang)
{
	m_stLanguage = c_szLang;
}
#endif

#ifdef __SKILL_COSTUME__
void CInstanceBase::SetSkillMotion(const BYTE* bSkillMotion)
{
	memcpy(m_bSkillMotion, bSkillMotion, sizeof(m_bSkillMotion));
}

BYTE CInstanceBase::GetSkillMotion(BYTE bIndex)
{
	if (bIndex >= ESkillMotionLength::MAX_SKILL_COUNT + ESkillMotionLength::MAX_BUFF_COUNT)
		return 0;
	return m_bSkillMotion[bIndex];
}

static BYTE GetIndexBySkillMotion(UINT uMot)
{
	// Maps grade-3 (max grade) motion offsets to skill slot indices 0-5
	// Grade 3 group 1: offsets 76-81 (NAME_SKILL + 3*GRADEGAP + 1..6)
	// Grade 3 group 2: offsets 91-96 (NAME_SKILL + 3*GRADEGAP + 16..21)
	switch (uMot)
	{
	case 76: case 91: return 0;
	case 77: case 92: return 1;
	case 78: case 93: return 2;
	case 79: case 94: return 3;
	case 80: case 95: return 4;
	case 81: case 96: return 5;
	}
	return 0;
}

UINT CInstanceBase::CheckSkillMotion(UINT uMot)
{
	// Only intercept max-grade skill motions (offsets 76-96)
	if (uMot < 76 || uMot > 96)
		return uMot;

	const BYTE bIndex = GetIndexBySkillMotion(uMot);
	const BYTE bSkillMotionValue = GetSkillMotion(bIndex);
	
	TraceError("CheckSkillMotion: uMot=%u, bIndex=%u, bSkillMotionValue=%u", uMot, bIndex, bSkillMotionValue);
	
	// Doar modificăm dacă avem skin echipat (bSkillMotionValue != 0)
	if (bSkillMotionValue != 0)
	{
		UINT uNewMot = uMot + SKILL_COSTUME_EFFECT_END + (100 * (bSkillMotionValue - 1));
		
		// Verificăm dacă motion-ul modificat există
		CRaceData* pRaceData = nullptr;
		if (CRaceManager::Instance().GetRaceDataPointer(GetRace(), &pRaceData))
		{
			const CRaceData::TMotionVector* pMotionVector = nullptr;
			
			// Verificăm mai întâi în modul curent de mișcare (important pentru surfboard)
			WORD wCurrentMode = m_GraphicThingInstance.GetMotionMode();
			TraceError("CheckSkillMotion: wCurrentMode=%u, checking skill motion %u (NAME_SKILL=%u, total=%u)", 
				wCurrentMode, uNewMot, CRaceMotionData::NAME_SKILL, CRaceMotionData::NAME_SKILL + uNewMot);
			
			if (pRaceData->GetMotionVectorPointer(wCurrentMode, CRaceMotionData::NAME_SKILL + uNewMot, &pMotionVector))
			{
				TraceError("CheckSkillMotion: Found motion in current mode %u, returning %u", wCurrentMode, uNewMot);
				return uNewMot;
			}
			
			// Dacă nu există în modul curent, verificăm în MODE_GENERAL
			if (wCurrentMode != CRaceMotionData::MODE_GENERAL)
			{
				TraceError("CheckSkillMotion: Not found in mode %u, trying MODE_GENERAL", wCurrentMode);
				if (pRaceData->GetMotionVectorPointer(CRaceMotionData::MODE_GENERAL, CRaceMotionData::NAME_SKILL + uNewMot, &pMotionVector))
				{
					TraceError("CheckSkillMotion: Found in MODE_GENERAL, returning %u", uNewMot);
					return uNewMot;
				}
				TraceError("CheckSkillMotion: Not found in MODE_GENERAL either");
			}
		}
	}

	return uMot;
}

BYTE CInstanceBase::GetSkillIndexByID(BYTE bSkillID)
{
	// Maps buff/aura effect IDs to skill slot indices for visual effect swapping
	switch (bSkillID)
	{
	case EFFECT_AFFECT + AFFECT_GWIGEOM:
	case EFFECT_AFFECT + AFFECT_MUYEONG:
	case EFFECT_AFFECT + AFFECT_FIRE:
		return 2;
	case EFFECT_WEAPON + WEAPON_ONEHAND:
	case EFFECT_WEAPON + WEAPON_TWOHAND:
	case EFFECT_AFFECT + AFFECT_HOSIN:
	case EFFECT_AFFECT + AFFECT_HEUKSIN:
	case EFFECT_AFFECT + AFFECT_GONGPO:
	case EFFECT_AFFECT + AFFECT_CHEONGEUN:
	case EFFECT_AFFECT + AFFECT_FALLEN_CHEONGEUN:
	case EFFECT_AFFECT + AFFECT_GYEONGGONG:
		return 3;
	case EFFECT_AFFECT + AFFECT_JUMAGAP:
	case EFFECT_AFFECT + AFFECT_BOHO:
	case EFFECT_AFFECT + AFFECT_KWAESOK:
		return 4;
	case EFFECT_AFFECT + AFFECT_GICHEON:
	case EFFECT_AFFECT + AFFECT_JEUNGRYEOK:
		return 5;
	}
	return 0;
}

// Convertește skill ID în motion offset (pentru grade 3)
static UINT GetMotionIndexBySkillID(UINT uSkill)
{
	switch (uSkill)
	{
	case 1: case 31: case 61: case 91:
		return 76;
	case 2: case 32: case 62: case 92:
		return 77;
	case 3: case 33: case 63: case 93:
		return 78;
	case 4: case 34: case 64: case 94:
		return 79;
	case 5: case 35: case 65: case 95:
		return 80;
	case 6: case 36: case 66: case 96:
		return 81;

	case 16: case 46: case 76: case 106:
		return 91;
	case 17: case 47: case 77: case 107:
		return 92;
	case 18: case 48: case 78: case 108:
		return 93;
	case 19: case 49: case 79: case 109:
		return 94;
	case 20: case 50: case 80: case 110:
		return 95;
	case 21: case 51: case 81: case 111:
		return 96;
	}
	// Fallback pentru skill ID-uri simple 1-6 (slot direct)
	if (uSkill >= 1 && uSkill <= 6)
		return 75 + uSkill;  // 76, 77, 78, 79, 80, 81
	return 76;
}

void CInstanceBase::SetSkillPreview(UINT uSkill, BYTE bSkillSet, BYTE bSkillSlot)
{
	CPythonSkill::SSkillData* pSkillData = nullptr;
	if (!CPythonSkill::Instance().GetSkillData(uSkill, &pSkillData) || !pSkillData)
		return;

	DWORD dwSlot = bSkillSlot;
	if (dwSlot == 0 && !CPythonPlayer::Instance().GetSkillSlotIndex(uSkill, &dwSlot))
		dwSlot = 0;

	int iGrade = 0;
	float fEffPct = 0.0f;
	if (dwSlot > 0)
	{
		iGrade = CPythonPlayer::Instance().GetSkillGrade(dwSlot);
		fEffPct = CPythonPlayer::Instance().GetSkillCurrentEfficientPercentage(dwSlot);
	}

	UINT uMot = pSkillData->GetSkillMotionIndex(iGrade);
	if (uMot >= CRaceMotionData::NAME_SKILL)
		uMot -= CRaceMotionData::NAME_SKILL;

	if (bSkillSet)
		uMot += SKILL_COSTUME_EFFECT_END + (100 * (bSkillSet - 1));

	UINT uLoopCount = pSkillData->GetMotionLoopCount(fEffPct);
	if (uLoopCount == 0)
		uLoopCount = UINT(-1);

	// Render preview: play skill FX in place (no walk/advance out of the frame).
	NEW_UseSkill(uSkill, uMot, uLoopCount, false);
}
#endif

bool CInstanceBase::SetRace(DWORD eRace)
{
	m_dwRace = eRace;

	if (!m_GraphicThingInstance.SetRace(eRace))
	{
#ifdef ENABLE_DEBUG_OVERLAY
		if (CMetinTraceDebug::Instance().IsEnabled())
			CMetinTraceDebug::Instance().OnSetRace(GetVirtualID(), eRace, false, -1);
#endif
		return false;
	}

	if (!__FindRaceType(m_dwRace, &m_eRaceType))
		m_eRaceType=CActorInstance::TYPE_PC;

#ifdef ENABLE_DEBUG_OVERLAY
	if (CMetinTraceDebug::Instance().IsEnabled() && m_eRaceType == CActorInstance::TYPE_STONE)
	{
		const DWORD dwVID = GetVirtualID();
		if (dwVID != 0)
			CMetinTraceDebug::Instance().OnSetRace(dwVID, eRace, true, (int)m_eRaceType);
		else
			CMetinTraceDebug::Instance().Push(0, "SETRACE",
				"race=%u ok=1 type=STONE (before SetVirtualID in Create)", eRace);
	}
#endif

	return true;
}

BOOL CInstanceBase::__IsChangableWeapon(int iWeaponID)
{
	// �巹�� �԰� �������� ���ɿ��� ���� ������ �ʰ�..
	if (IsWearingDress())
	{
		const int c_iBouquets[] =
		{
			50201,	// Bouquet for Assassin
			50202,	// Bouquet for Shaman
			50203,
			50204,
			0, // #0000545: [M2CN] ���� �巹���� ��� ���� ����
		};

		for (int i = 0; c_iBouquets[i] != 0; ++i)
			if (iWeaponID == c_iBouquets[i])
				return true;

		return false;
	}
	else
		return true;
}

BOOL CInstanceBase::IsWearingDress()
{
	const int c_iWeddingDressShape = 201;
	return c_iWeddingDressShape == m_eShape;
}

BOOL CInstanceBase::IsHoldingPickAxe()
{
	const int c_iPickAxeStart = 29101;
	const int c_iPickAxeEnd = 29110;
	return m_awPart[CRaceData::PART_WEAPON] >= c_iPickAxeStart && m_awPart[CRaceData::PART_WEAPON] <= c_iPickAxeEnd;
}

BOOL CInstanceBase::IsNewMount()
{
	return m_kHorse.IsNewMount();
}

BOOL CInstanceBase::IsMountingHorse()
{
	return m_kHorse.IsMounting();
}

#ifdef ENABLE_STANDING_MOUNT
BOOL CInstanceBase::IsMountingHoverBoard()
{
	return m_kHorse.IsHoverBoard();
}
#endif

UINT CInstanceBase::GetMountVnum()
{
	return m_kHorse.GetRace();
}

void CInstanceBase::MountHorse(UINT eRace)
{
	// No seat-ease — AttachEase/world-Z blends floated the rider ~2m then settled,
	// and dismount sank legs into terrain. Saddle attach at ease 0 is correct.
	m_GraphicThingInstance.ClearMountSeatEase();

	// Already on this mount — CharacterUpdate remount was Destroy+Create → ghost twin.
	if (m_kHorse.IsMounting() && m_kHorse.GetRace() == eRace && m_kHorse.GetActorPtr())
	{
		m_GraphicThingInstance.MountHorse(m_kHorse.GetActorPtr());
		__AttachHorseSaddle();
		m_GraphicThingInstance.SetSuppressMotionHide(TRUE);
		m_GraphicThingInstance.ForceOpaqueVisible();
		m_fRefreshMotionBlendTime = 0.0f;
		RefreshState(CRaceMotionData::NAME_WAIT, true);
		m_GraphicThingInstance.INSTANCEBASE_Deform();
		{
			TPixelPosition kPos;
			NEW_GetPixelPosition(&kPos);
			CPythonCharacterManager::Instance().PurgeGroundMountDuplicates(
				eRace, kPos.x, kPos.y, 1200.0f);
		}
		return;
	}

	// Drop VS_INST packs while old horse actor still alive — Destroy-then-Forget
	// left stale pWorldActor/MI in batches → twin ghost horse 1–2s.
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	if (IsPC() && !IsPoly())
	{
		CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(this);
		CMobSkinnedInstancedRenderer::Instance().ForgetInstance(this);
	}
#endif

	// Remount: detach before Destroy — horse Clear() frees saddle parent while
	// rider ModelInstance still pointed at it (UAF / heap trash on next attach).
	if (m_kHorse.IsMounting())
		__DetachHorseSaddle();
	m_GraphicThingInstance.MountHorse(NULL);
	m_kHorse.Destroy();
	m_kHorse.Create(m_GraphicThingInstance.NEW_GetCurPixelPositionRef(), eRace, ms_adwCRCAffectEffect[EFFECT_HIT]);

	SetRotationSpeed(c_fDefaultHorseRotationSpeed);

	// Saddle attach FIRST — seat WAIT samples against the horse bone.
	m_GraphicThingInstance.MountHorse(m_kHorse.GetActorPtr());
	__AttachHorseSaddle();

	// Weapon-specific horse mode + WAIT after attach. Old path set MODE_HORSE
	// then Stop() before saddle: many races have no wait under bare MODE_HORSE
	// (only MODE_HORSE_*_SWORD) → GetMotionKey failed, foot WAIT stayed → frozen
	// arms-out on the horse until Move() loaded RUN under the right mode.
	m_GraphicThingInstance.SetFreezeModelClock(false);

	// Foot→mount: sticky SkipCS/SkipDeform from on-foot VS_INST left rider
	// glass and horse half-drawn. Hard-clear rider + new horse before WAIT.
	auto clearSkips = [](CActorInstance& rkActor)
	{
		const DWORD lodCount = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* apMI[2] = {
				pLod->GetModelInstance(),
				pLod->GetHighestModelInstance(),
			};
			for (int mi = 0; mi < 2; ++mi)
			{
				CGrannyModelInstance* pMI = apMI[mi];
				if (!pMI || (mi == 1 && pMI == apMI[0]))
					continue;
				pMI->SetSkipSharedPoseDeform(false);
				pMI->SetSharedPoseDonor(nullptr);
#ifdef ENABLE_MESH_DEFORM_CS
				pMI->SetSkipMeshDeformCS(false);
				pMI->InvalidateMeshDeformCSOutput();
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				pMI->ClearMeshDeformBatchBinding();
				pMI->SetMeshDeformBatchAllowed(false);
#endif
				pMI->SetSkipDeformMeshRender(false);
				pMI->SetSkipRigidMeshRender(false);
#endif
				pMI->MarkPoseDirty();
			}
		}
		rkActor.SetAlphaValue(1.0f);
	};
	clearSkips(m_GraphicThingInstance);
	m_GraphicThingInstance.ForceOpaqueVisible();
	if (CActorInstance* pHorse = m_kHorse.GetActorPtr())
	{
		clearSkips(*pHorse);
		// Create() / sticky blend left the mount invisible for many seconds.
		pHorse->SetSuppressMotionHide(TRUE);
		pHorse->ForceOpaqueVisible();
		pHorse->ArmCullShowGrace(5000);
		m_GraphicThingInstance.SetSuppressMotionHide(TRUE);
		m_GraphicThingInstance.ArmCullShowGrace(5000);
		// Main PC: pin highest SoftLOD NOW (not next Update). Budget-deferred
		// LockHighest left GetModelInstance on an un-CopyMotion'd .back().
		if (__IsMainInstance() || IsAlwaysRender())
		{
			const DWORD n = pHorse->GetLODControllerCount();
			for (DWORD i = 0; i < n; ++i)
			{
				CGrannyLODController* pLod = pHorse->GetLODControllerPointer(i);
				if (pLod)
					pLod->SetLockHighestMeshLOD(true);
			}
			const DWORD nRider = m_GraphicThingInstance.GetLODControllerCount();
			for (DWORD i = 0; i < nRider; ++i)
			{
				CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(i);
				if (pLod)
					pLod->SetLockHighestMeshLOD(true);
			}
		}
#ifdef ENABLE_MESH_DEFORM_CS
		{
			// Current MI only — dispatching highest+current left SoftLOD twins drawable.
			const DWORD lodCount = pHorse->GetLODControllerCount();
			for (DWORD i = 0; i < lodCount; ++i)
			{
				CGrannyLODController* pLod = pHorse->GetLODControllerPointer(i);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI || pMI->IsEmpty())
					continue;
				pMI->ForceDispatchMeshDeformCS();
			}
		}
#endif
		// First deform so RenderWithOneTexture is not gated on !m_bUpdated.
		pHorse->INSTANCEBASE_Deform();
	}
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Drop sticky hair/body WasInstanced + SkipCS + stale mount packs (twin horse).
	if (IsPC() && !IsPoly())
	{
		CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(this);
		CMobSkinnedInstancedRenderer::Instance().ForgetInstance(this);
	}
#endif
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	{
		const DWORD vid = GetVirtualID();
		if (vid != 0 && IsPC() && !IsPoly())
			CPlayerSkinnedInstancedRenderer::Instance().MarkCollectDirty(vid);
	}
#endif

	// Instant seat WAIT — motion blend foot→horse floated the rider above the saddle.
	m_fRefreshMotionBlendTime = 0.0f;
	RefreshState(CRaceMotionData::NAME_WAIT, true);
	m_GraphicThingInstance.ClearMountSeatEase();
	m_GraphicThingInstance.INSTANCEBASE_Deform();

	// Kill ground summon NPC (alive or mid-fade) of this race — HorseSummon(false)
	// used DeleteInstanceByFade → second horse beside the rider until alpha died.
	{
		TPixelPosition kPos;
		NEW_GetPixelPosition(&kPos);
		CPythonCharacterManager::Instance().PurgeGroundMountDuplicates(
			eRace, kPos.x, kPos.y, 1200.0f);
	}
}

void CInstanceBase::DismountHorse()
{
	// Must detach + clear m_pkHorse BEFORE destroying the mount actor.
	// Old path only Destroy()'d the horse → dangling saddle attach / Transform
	// followed freed memory → rider stayed invisible until full CharacterAdd recreate.
	const bool bWasMounting = m_kHorse.IsMounting() ? true : false;

	// Forget WHILE horse still alive — clears mount MI from VS_INST packs.
	// After Destroy, stale pack pointers drew a second horse for 1–2s.
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	if (bWasMounting && IsPC() && !IsPoly())
	{
		CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(this);
		CMobSkinnedInstancedRenderer::Instance().ForgetInstance(this);
	}
#endif

	if (bWasMounting)
		__DetachHorseSaddle();

	m_GraphicThingInstance.MountHorse(NULL);
	m_kHorse.Destroy();
	m_GraphicThingInstance.ClearMountSeatEase();

	if (!bWasMounting)
		return;

	m_GraphicThingInstance.SetFreezeModelClock(false);
	{
		CActorInstance& rkActor = m_GraphicThingInstance;
		const DWORD lodCount = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* apMI[2] = {
				pLod->GetModelInstance(),
				pLod->GetHighestModelInstance(),
			};
			for (int mi = 0; mi < 2; ++mi)
			{
				CGrannyModelInstance* pMI = apMI[mi];
				if (!pMI || (mi == 1 && pMI == apMI[0]))
					continue;
				pMI->SetAttachEaseZ(0.0f);
				if (pMI->IsSkipSharedPoseDeform())
				{
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
				}
#ifdef ENABLE_MESH_DEFORM_CS
				pMI->SetSkipMeshDeformCS(false);
				pMI->InvalidateMeshDeformCSOutput();
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				pMI->ClearMeshDeformBatchBinding();
				// Never re-allow PC body mega-batch after foot — ALLOW_PC_BODY=0.
				pMI->SetMeshDeformBatchAllowed(false);
#endif
				if (pMI->IsSkipDeformMeshRender())
					pMI->SetSkipDeformMeshRender(false);
				if (pMI->IsSkipRigidMeshRender())
					pMI->SetSkipRigidMeshRender(false);
#endif
				pMI->MarkPoseDirty();
			}
		}
		// Re-bind sash/weapons after saddle detach (all SoftLOD MIs via Attach).
#ifdef ENABLE_SASH_SYSTEM
		if (rkActor.GetPartItemID(CRaceData::PART_SASH) != 0)
			rkActor.AttachModelInstance(CRaceData::PART_MAIN, "Bip01 Spine2", CRaceData::PART_SASH);
#endif
		{
			const char* szBone = nullptr;
			if (rkActor.GetPartItemID(CRaceData::PART_WEAPON) != 0
				&& rkActor.GetAttachingBoneName(CRaceData::PART_WEAPON, &szBone) && szBone)
				rkActor.AttachModelInstance(CRaceData::PART_MAIN, szBone, CRaceData::PART_WEAPON);
			szBone = nullptr;
			if (rkActor.GetPartItemID(CRaceData::PART_WEAPON_LEFT) != 0
				&& rkActor.GetAttachingBoneName(CRaceData::PART_WEAPON_LEFT, &szBone) && szBone)
				rkActor.AttachModelInstance(CRaceData::PART_MAIN, szBone, CRaceData::PART_WEAPON_LEFT);
		}
		// AttachModelInstance marks MAIN as attach-bone donor (no clean-pose skip).
#ifdef ENABLE_MESH_DEFORM_CS
		{
			// MAIN first — sash/weapon Offset samples Spine2/hand from a foot pose.
			// ForceDispatch calls UpdateWorldPose (protected) on MAIN before attach CS.
			CGrannyLODController* pMainLod = rkActor.GetLODControllerPointer((DWORD)CRaceData::PART_MAIN);
			CGrannyModelInstance* pMainMI = (pMainLod && pMainLod->isModelInstance())
				? pMainLod->GetModelInstance() : nullptr;
			if (pMainMI)
			{
				pMainMI->SetSkipMeshDeformCS(false);
				pMainMI->InvalidateMeshDeformCSOutput();
				pMainMI->MarkPoseDirty();
				pMainMI->ForceDispatchMeshDeformCS();
			}
			const int attachParts[] = {
#ifdef ENABLE_SASH_SYSTEM
				(int)CRaceData::PART_SASH,
#endif
				(int)CRaceData::PART_WEAPON,
				(int)CRaceData::PART_WEAPON_LEFT,
			};
			for (int pi = 0; pi < (int)(sizeof(attachParts) / sizeof(attachParts[0])); ++pi)
			{
				const DWORD part = (DWORD)attachParts[pi];
				if (part >= lodCount)
					continue;
				CGrannyLODController* pLod = rkActor.GetLODControllerPointer(part);
				if (!pLod || !pLod->isModelInstance())
					continue;
				// Current + highest — SoftLOD dormant must drop saddle-space UAV too.
				CGrannyModelInstance* apAtt[2] = {
					pLod->GetModelInstance(),
					pLod->GetHighestModelInstance(),
				};
				for (int ai = 0; ai < 2; ++ai)
				{
					CGrannyModelInstance* pMI = apAtt[ai];
					if (!pMI || (ai == 1 && pMI == apAtt[0]))
						continue;
					pMI->SetSkipMeshDeformCS(false);
					pMI->InvalidateMeshDeformCSOutput();
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
					pMI->SetMeshDeformBatchAllowed(false);
					pMI->ClearMeshDeformBatchBinding();
#endif
					pMI->MarkPoseDirty();
					pMI->ForceDispatchMeshDeformCS();
				}
			}
		}
#endif
	}

	__InitializeRotationSpeed();
	m_GraphicThingInstance.Stop();
	m_GraphicThingInstance.SetSuppressMotionHide(TRUE);
	m_GraphicThingInstance.ForceOpaqueVisible();
	m_GraphicThingInstance.ArmCullShowGrace(5000);
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	if (IsPC() && !IsPoly())
	{
		CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(this);
		const DWORD vid = GetVirtualID();
		if (vid != 0)
			CPlayerSkinnedInstancedRenderer::Instance().MarkCollectDirty(vid);
	}
#endif
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	{
		const DWORD vid = GetVirtualID();
		if (vid != 0 && IsPC() && !IsPoly())
			CPlayerSkinnedInstancedRenderer::Instance().MarkCollectDirty(vid);
	}
#endif
	// Instant foot WAIT — blend from saddle pose at ground Z buried legs in terrain.
	m_fRefreshMotionBlendTime = 0.0f;
	Refresh(CRaceMotionData::NAME_WAIT, true);
	m_GraphicThingInstance.ClearMountSeatEase();
	m_GraphicThingInstance.INSTANCEBASE_Deform();
	// WAIT frame-0 HIDE — keep opaque until SHOW / next motion.
	m_GraphicThingInstance.SetSuppressMotionHide(TRUE);
	m_GraphicThingInstance.ForceOpaqueVisible();
}

void CInstanceBase::GetInfo(std::string* pstInfo)
{
	char szInfo[256];
	sprintf(szInfo, "Inst - UC %d, RC %d Pool - %d ",
		ms_dwUpdateCounter,
		ms_dwRenderCounter,
		ms_kPool.GetCapacity()
	);

	pstInfo->append(szInfo);
}

void CInstanceBase::ResetPerformanceCounter()
{
	ms_dwUpdateCounter=0;
	ms_dwRenderCounter=0;
	ms_dwDeformCounter=0;
}

bool CInstanceBase::NEW_IsLastPixelPosition()
{
	return m_GraphicThingInstance.IsPushing();
}

const TPixelPosition& CInstanceBase::NEW_GetLastPixelPositionRef()
{
	return m_GraphicThingInstance.NEW_GetLastPixelPositionRef();
}

void CInstanceBase::NEW_SetDstPixelPositionZ(FLOAT z)
{
	m_GraphicThingInstance.NEW_SetDstPixelPositionZ(z);
}

void CInstanceBase::NEW_SetDstPixelPosition(const TPixelPosition& c_rkPPosDst)
{
	m_GraphicThingInstance.NEW_SetDstPixelPosition(c_rkPPosDst);
}

void CInstanceBase::NEW_SetSrcPixelPosition(const TPixelPosition& c_rkPPosSrc)
{
	m_GraphicThingInstance.NEW_SetSrcPixelPosition(c_rkPPosSrc);
}

const TPixelPosition& CInstanceBase::NEW_GetCurPixelPositionRef()
{
	return m_GraphicThingInstance.NEW_GetCurPixelPositionRef();
}

const TPixelPosition& CInstanceBase::NEW_GetDstPixelPositionRef()
{
	return m_GraphicThingInstance.NEW_GetDstPixelPositionRef();
}

const TPixelPosition& CInstanceBase::NEW_GetSrcPixelPositionRef()
{
	return m_GraphicThingInstance.NEW_GetSrcPixelPositionRef();
}

/////////////////////////////////////////////////////////////////////////////////////////////////
void CInstanceBase::OnSyncing()
{
	m_GraphicThingInstance.__OnSyncing();
}

void CInstanceBase::OnWaiting()
{
	m_GraphicThingInstance.__OnWaiting();
}

void CInstanceBase::OnMoving()
{
	m_GraphicThingInstance.__OnMoving();
}

#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
void CInstanceBase::ChangeGuild(DWORD dwGuildID, DWORD dwNewIsGuildName)
#else
void CInstanceBase::ChangeGuild(DWORD dwGuildID)
#endif
{
	m_dwGuildID=dwGuildID;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	m_dwNewIsGuildName = dwNewIsGuildName;
#endif

	DetachTextTail();
#if defined(__BL_BATTLE_ROYALE__)
	if (!CPythonBackground::Instance().IsBattleRoyaleMap() || !PythonBattleRoyaleManager::Instance().IsPCTextTailHided() || !IsPC())
	{
		AttachTextTail();
		RefreshTextTail();
	}
#else
	AttachTextTail();
	RefreshTextTail();
#endif
}

void CInstanceBase::SetGuildID(DWORD dwGuildID)
{
	m_dwGuildID = dwGuildID;
}

DWORD CInstanceBase::GetPart(CRaceData::EParts part)
{
	assert(part >= 0 && part < CRaceData::PART_MAX_NUM);
	return m_awPart[part];
}

DWORD CInstanceBase::GetShape()
{
	return m_eShape;
}

bool CInstanceBase::CanAct()
{
	return m_GraphicThingInstance.CanAct();
}

bool CInstanceBase::CanMove()
{
	return m_GraphicThingInstance.CanMove();
}

bool CInstanceBase::CanUseSkill()
{
	if (IsPoly())
		return false;

	if (IsWearingDress())
		return false;

	if (IsHoldingPickAxe())
		return false;

	if (!m_kHorse.CanUseSkill())
		return false;

	if (!m_GraphicThingInstance.CanUseSkill())
		return false;

	return true;
}

bool CInstanceBase::CanAttack()
{
	if (!m_kHorse.CanAttack())
		return false;

	if (IsWearingDress())
		return false;

	if (IsHoldingPickAxe())
		return false;

	return m_GraphicThingInstance.CanAttack();
}



bool CInstanceBase::CanFishing()
{
	return m_GraphicThingInstance.CanFishing();
}


BOOL CInstanceBase::IsBowMode()
{
	return m_GraphicThingInstance.IsBowMode();
}

BOOL CInstanceBase::IsHandMode()
{
	return m_GraphicThingInstance.IsHandMode();
}

BOOL CInstanceBase::IsFishingMode()
{
	if (CRaceMotionData::MODE_FISHING == m_GraphicThingInstance.GetMotionMode())
		return true;

	return false;
}

BOOL CInstanceBase::IsFishing()
{
	return m_GraphicThingInstance.IsFishing();
}

BOOL CInstanceBase::IsDead()
{
	return m_GraphicThingInstance.IsDead();
}

BOOL CInstanceBase::IsStun()
{
	return m_GraphicThingInstance.IsStun();
}

BOOL CInstanceBase::IsSleep()
{
	return m_GraphicThingInstance.IsSleep();
}


BOOL CInstanceBase::__IsSyncing()
{
	return m_GraphicThingInstance.__IsSyncing();
}



void CInstanceBase::NEW_SetOwner(DWORD dwVIDOwner)
{
	m_GraphicThingInstance.SetOwner(dwVIDOwner);
}

float CInstanceBase::GetLocalTime()
{
	return m_GraphicThingInstance.GetLocalTime();
}


void CInstanceBase::PushUDPState(DWORD dwCmdTime, const TPixelPosition& c_rkPPosDst, float fDstRot, UINT eFunc, UINT uArg)
{
}

DWORD	ELTimer_GetServerFrameMSec();

void CInstanceBase::PushTCPStateExpanded(DWORD dwCmdTime, const TPixelPosition& c_rkPPosDst, float fDstRot, UINT eFunc, UINT uArg, UINT uTargetVID)
{
	SCommand kCmdNew;
	kCmdNew.m_kPPosDst = c_rkPPosDst;
	kCmdNew.m_dwChkTime = dwCmdTime+100;
	kCmdNew.m_dwCmdTime = dwCmdTime;
	kCmdNew.m_fDstRot = fDstRot;
	kCmdNew.m_eFunc = eFunc;
	kCmdNew.m_uArg = uArg;
	kCmdNew.m_uTargetVID = uTargetVID;
	m_kQue_kCmdNew.push_back(kCmdNew);
}

void CInstanceBase::PushTCPState(DWORD dwCmdTime, const TPixelPosition& c_rkPPosDst, float fDstRot, UINT eFunc, UINT uArg)
{
	if (__IsMainInstance())
	{
		//assert(!"CInstanceBase::PushTCPState 플레이어 자신에게 이동패킷이 오면 안된다!");
		TraceError("CInstanceBase::PushTCPState You can't send move packets to yourself!");
		return;
	}

	int nNetworkGap=ELTimer_GetServerFrameMSec()-dwCmdTime;

	m_nAverageNetworkGap=(m_nAverageNetworkGap*70+nNetworkGap*30)/100;

	/*
	if (m_dwBaseCmdTime == 0)
	{
		m_dwBaseChkTime = ELTimer_GetFrameMSec()-nNetworkGap;
		m_dwBaseCmdTime = dwCmdTime;

		Tracenf("VID[%d] 네트워크 [%d]", GetVirtualID(), nNetworkGap);
	}
	*/

	//m_dwBaseChkTime-m_dwBaseCmdTime+ELTimer_GetServerMSec();

	SCommand kCmdNew;
	kCmdNew.m_kPPosDst = c_rkPPosDst;
	// Mob AI commands describe a server decision that has already happened.
	kCmdNew.m_dwChkTime = IsEnemy() ? ELTimer_GetServerFrameMSec() : dwCmdTime + m_nAverageNetworkGap;
	kCmdNew.m_dwCmdTime = dwCmdTime;
	kCmdNew.m_fDstRot = fDstRot;
	kCmdNew.m_eFunc = eFunc;
	kCmdNew.m_uArg = uArg;
	kCmdNew.m_uTargetVID = 0;
	m_kQue_kCmdNew.push_back(kCmdNew);

	//int nApplyGap=kCmdNew.m_dwChkTime-ELTimer_GetServerFrameMSec();

	//if (nApplyGap<-500 || nApplyGap>500)
	//	Tracenf("VID[%d] NAME[%s] 네트워크 [cur:%d ave:%d] 작동시간 (%d)", GetVirtualID(), GetNameString(), nNetworkGap, m_nAverageNetworkGap, nApplyGap);
}

/*
CInstanceBase::TStateQueue::iterator CInstanceBase::FindSameState(TStateQueue& rkQuekStt, DWORD dwCmdTime, UINT eFunc, UINT uArg)
{
	TStateQueue::iterator i=rkQuekStt.begin();
	while (rkQuekStt.end()!=i)
	{
		SState& rkSttEach=*i;
		if (rkSttEach.m_dwCmdTime==dwCmdTime)
			if (rkSttEach.m_eFunc==eFunc)
				if (rkSttEach.m_uArg==uArg)
					break;
		++i;
	}

	return i;
}
*/

BOOL CInstanceBase::__CanProcessNetworkStatePacket()
{
	if (m_GraphicThingInstance.IsDead())
		return FALSE;
	if (m_GraphicThingInstance.IsKnockDown())
		return FALSE;
	if (m_GraphicThingInstance.IsUsingSkill())
		if (!m_GraphicThingInstance.CanCancelSkill())
			return FALSE;

	return TRUE;
}

BOOL CInstanceBase::__IsEnableTCPProcess(UINT eCurFunc)
{
	if (m_GraphicThingInstance.IsActEmotion())
	{
		return FALSE;
	}

	if (!m_bEnableTCPState)
	{
		if (FUNC_EMOTION != eCurFunc)
		{
			return FALSE;
		}
	}

	return TRUE;
}

void CInstanceBase::StateProcess()
{
	while (1)
	{
		if (m_kQue_kCmdNew.empty())
			return;

		DWORD dwDstChkTime = m_kQue_kCmdNew.front().m_dwChkTime;
		DWORD dwCurChkTime = ELTimer_GetServerFrameMSec();

		if (dwCurChkTime < dwDstChkTime)
			return;

		SCommand kCmdTop = m_kQue_kCmdNew.front();
		m_kQue_kCmdNew.pop_front();

		TPixelPosition kPPosDst = kCmdTop.m_kPPosDst;
		//DWORD dwCmdTime = kCmdTop.m_dwCmdTime;
		FLOAT fRotDst = kCmdTop.m_fDstRot;
		UINT eFunc = kCmdTop.m_eFunc;
		UINT uArg = kCmdTop.m_uArg;
		UINT uVID = GetVirtualID();
		UINT uTargetVID = kCmdTop.m_uTargetVID;

		TPixelPosition kPPosCur;
		NEW_GetPixelPosition(&kPPosCur);

		/*
		if (IsPC())
			Tracenf("%d cmd: vid=%d[%s] func=%d arg=%d  curPos=(%f, %f) dstPos=(%f, %f) rot=%f (time %d)",
			ELTimer_GetMSec(),
			uVID, m_stName.c_str(), eFunc, uArg,
			kPPosCur.x, kPPosCur.y,
			kPPosDst.x, kPPosDst.y, fRotDst, dwCmdTime-m_dwBaseCmdTime);
		*/

		TPixelPosition kPPosDir = kPPosDst - kPPosCur;
		float fDirLen = (float)sqrt(kPPosDir.x * kPPosDir.x + kPPosDir.y * kPPosDir.y);

		//Tracenf("�Ÿ� %f", fDirLen);

		if (!__CanProcessNetworkStatePacket())
		{
			Lognf(0, "vid=%d Skip State as unable to process IsDead=%d, IsKnockDown=%d", uVID, m_GraphicThingInstance.IsDead(), m_GraphicThingInstance.IsKnockDown());
			return;
		}

		if (!__IsEnableTCPProcess(eFunc))
		{
			return;
		}

		switch (eFunc)
		{
			case FUNC_WAIT:
			{
				//Tracenf("%s (%f, %f) -> (%f, %f) �����Ÿ� %f", GetNameString(), kPPosCur.x, kPPosCur.y, kPPosDst.x, kPPosDst.y, fDirLen);
				if (fDirLen > 1.0f)
				{
					//NEW_GetSrcPixelPositionRef() = kPPosCur;
					//NEW_GetDstPixelPositionRef() = kPPosDst;
					NEW_SetSrcPixelPosition(kPPosCur);
					NEW_SetDstPixelPosition(kPPosDst);

					__EnableSkipCollision();

					m_fDstRot = fRotDst;
					m_isGoing = TRUE;

					m_kMovAfterFunc.eFunc = FUNC_WAIT;

					if (!IsWalking())
						StartWalking();

					//Tracen("��ǥ����");
				}
				else
				{
					//Tracen("���� ����");

					m_isGoing = FALSE;

					if (!IsWaiting())
						EndWalking();

					SCRIPT_SetPixelPosition(kPPosDst.x, kPPosDst.y);
					SetAdvancingRotation(fRotDst);
					SetRotation(fRotDst);
				}
				break;
			}

			case FUNC_MOVE:
			{
				//NEW_GetSrcPixelPositionRef() = kPPosCur;
				//NEW_GetDstPixelPositionRef() = kPPosDst;
				NEW_SetSrcPixelPosition(kPPosCur);
				NEW_SetDstPixelPosition(kPPosDst);
				m_fDstRot = fRotDst;
				m_isGoing = TRUE;
				__EnableSkipCollision();
				//m_isSyncMov = TRUE;

				m_kMovAfterFunc.eFunc = FUNC_MOVE;

				if (!IsWalking())
				{
					//Tracen("�Ȱ� ���� �ʾ� �ȱ� ����");
					StartWalking();
				}
				else
				{
					//Tracen("�̹� �ȴ��� ");
				}
				break;
			}

			case FUNC_COMBO:
			{
				if (fDirLen >= 50.0f)
				{
					NEW_SetSrcPixelPosition(kPPosCur);
					NEW_SetDstPixelPosition(kPPosDst);
					m_fDstRot=fRotDst;
					m_isGoing = TRUE;
					__EnableSkipCollision();

					m_kMovAfterFunc.eFunc = FUNC_COMBO;
					m_kMovAfterFunc.uArg = uArg;

					if (!IsWalking())
						StartWalking();
				}
				else
				{
					//Tracen("��� ���� ����");

					m_isGoing = FALSE;

					if (IsWalking())
						EndWalking();

					SCRIPT_SetPixelPosition(kPPosDst.x, kPPosDst.y);
					RunComboAttack(fRotDst, uArg);
				}
				break;
			}

			case FUNC_ATTACK:
			{
				if (fDirLen >= 50.0f)
				{
					//NEW_GetSrcPixelPositionRef() = kPPosCur;
					//NEW_GetDstPixelPositionRef() = kPPosDst;
					NEW_SetSrcPixelPosition(kPPosCur);
					NEW_SetDstPixelPosition(kPPosDst);
					m_fDstRot = fRotDst;
					m_isGoing = TRUE;
					__EnableSkipCollision();
					//m_isSyncMov = TRUE;

					m_kMovAfterFunc.eFunc = FUNC_ATTACK;

					if (!IsWalking())
						StartWalking();

					//Tracen("�ʹ� �־ �̵� �� ����");
				}
				else
				{
					//Tracen("�븻 ���� ����");

					m_isGoing = FALSE;

					if (IsWalking())
						EndWalking();

					SCRIPT_SetPixelPosition(kPPosDst.x, kPPosDst.y);
					BlendRotation(fRotDst);

					RunNormalAttack(fRotDst);

					//Tracen("������ ������ ���� ����");
				}
				break;
			}

			case FUNC_MOB_SKILL:
			{
				if (fDirLen >= 50.0f)
				{
					NEW_SetSrcPixelPosition(kPPosCur);
					NEW_SetDstPixelPosition(kPPosDst);
					m_fDstRot = fRotDst;
					m_isGoing = TRUE;
					__EnableSkipCollision();

					m_kMovAfterFunc.eFunc = FUNC_MOB_SKILL;
					m_kMovAfterFunc.uArg = uArg;

					if (!IsWalking())
						StartWalking();
				}
				else
				{
					m_isGoing = FALSE;

					if (IsWalking())
						EndWalking();

					SCRIPT_SetPixelPosition(kPPosDst.x, kPPosDst.y);
					BlendRotation(fRotDst);

					m_GraphicThingInstance.InterceptOnceMotion(CRaceMotionData::NAME_SPECIAL_1 + uArg);
				}
				break;
			}

			case FUNC_EMOTION:
			{
				if (fDirLen>100.0f)
				{
					NEW_SetSrcPixelPosition(kPPosCur);
					NEW_SetDstPixelPosition(kPPosDst);
					m_fDstRot = fRotDst;
					m_isGoing = TRUE;

					if (__IsMainInstance())
						__EnableSkipCollision();

					m_kMovAfterFunc.eFunc = FUNC_EMOTION;
					m_kMovAfterFunc.uArg = uArg;
					m_kMovAfterFunc.uArgExpanded = uTargetVID;
					m_kMovAfterFunc.kPosDst = kPPosDst;

					if (!IsWalking())
						StartWalking();
				}
				else
				{
					__ProcessFunctionEmotion(uArg, uTargetVID, kPPosDst);
				}
				break;
			}

			default:
			{
				if (eFunc & FUNC_SKILL)
				{
					if (fDirLen >= 50.0f)
					{
						//NEW_GetSrcPixelPositionRef() = kPPosCur;
						//NEW_GetDstPixelPositionRef() = kPPosDst;
						NEW_SetSrcPixelPosition(kPPosCur);
						NEW_SetDstPixelPosition(kPPosDst);
						m_fDstRot = fRotDst;
						m_isGoing = TRUE;
						//m_isSyncMov = TRUE;
						__EnableSkipCollision();

						m_kMovAfterFunc.eFunc = eFunc;
						m_kMovAfterFunc.uArg = uArg;

						if (!IsWalking())
							StartWalking();

						//Tracen("�ʹ� �־ �̵� �� ����");
					}
					else
					{
						//Tracen("��ų ����");

						m_isGoing = FALSE;

						if (IsWalking())
							EndWalking();

						SCRIPT_SetPixelPosition(kPPosDst.x, kPPosDst.y);
						SetAdvancingRotation(fRotDst);
						SetRotation(fRotDst);

						NEW_UseSkill(0, eFunc & 0x7f, uArg&0x0f, (uArg>>4) ? true : false);
						//Tracen("������ ������ ���� ����");
					}
				}
				break;
			}
		}
	}
}


void CInstanceBase::MovementProcess()
{
	TPixelPosition kPPosCur;
	NEW_GetPixelPosition(&kPPosCur);

	// ������ ��ǥ���̹Ƿ� y�� -ȭ�ؼ� ���Ѵ�.

	TPixelPosition kPPosNext;
	{
		const Vector3 & c_rkV3Mov = m_GraphicThingInstance.GetMovementVectorRef();

		kPPosNext.x = kPPosCur.x + (+c_rkV3Mov.x);
		kPPosNext.y = kPPosCur.y + (-c_rkV3Mov.y);
		kPPosNext.z = kPPosCur.z + (+c_rkV3Mov.z);
	}

	TPixelPosition kPPosDeltaSC = kPPosCur - NEW_GetSrcPixelPositionRef();
	TPixelPosition kPPosDeltaSN = kPPosNext - NEW_GetSrcPixelPositionRef();
	TPixelPosition kPPosDeltaSD = NEW_GetDstPixelPositionRef() - NEW_GetSrcPixelPositionRef();

	float fCurLen = sqrtf(kPPosDeltaSC.x * kPPosDeltaSC.x + kPPosDeltaSC.y * kPPosDeltaSC.y);
	float fNextLen = sqrtf(kPPosDeltaSN.x * kPPosDeltaSN.x + kPPosDeltaSN.y * kPPosDeltaSN.y);
	float fTotalLen = sqrtf(kPPosDeltaSD.x * kPPosDeltaSD.x + kPPosDeltaSD.y * kPPosDeltaSD.y);
	float fRestLen = fTotalLen - fCurLen;

	if (__IsMainInstance())
	{
		if (m_isGoing && IsWalking())
		{
			float fDstRot = NEW_GetAdvancingRotationFromPixelPosition(NEW_GetSrcPixelPositionRef(), NEW_GetDstPixelPositionRef());

			SetAdvancingRotation(fDstRot);

			if (fRestLen<=0.0)
			{
				if (IsWalking())
					EndWalking();

				//Tracen("��ǥ ���� ����");

				m_isGoing = FALSE;

				BlockMovement();

				if (FUNC_EMOTION == m_kMovAfterFunc.eFunc)
				{
					DWORD dwMotionNumber = m_kMovAfterFunc.uArg;
					DWORD dwTargetVID = m_kMovAfterFunc.uArgExpanded;
					__ProcessFunctionEmotion(dwMotionNumber, dwTargetVID, m_kMovAfterFunc.kPosDst);
					m_kMovAfterFunc.eFunc = FUNC_WAIT;
					return;
				}
			}
		}
	}
	else
	{
		if (m_isGoing && IsWalking())
		{
			float fDstRot = NEW_GetAdvancingRotationFromPixelPosition(NEW_GetSrcPixelPositionRef(), NEW_GetDstPixelPositionRef());

			SetAdvancingRotation(fDstRot);

			// ���� ���Ͻð� �ʾ� �ʹ� ���� �̵��ߴٸ�..
			if (fRestLen < -100.0f)
			{
				NEW_SetSrcPixelPosition(kPPosCur);

				float fDstRot = NEW_GetAdvancingRotationFromPixelPosition(kPPosCur, NEW_GetDstPixelPositionRef());
				SetAdvancingRotation(fDstRot);
				//Tracenf("VID %d ���� ���⼳�� (%f, %f) %f rest %f", GetVirtualID(), kPPosCur.x, kPPosCur.y, fDstRot, fRestLen);

				// �̵����̶�� �������� ���߰� �Ѵ�
				if (FUNC_MOVE == m_kMovAfterFunc.eFunc)
				{
					m_kMovAfterFunc.eFunc = FUNC_WAIT;
				}
			}
			// �����ߴٸ�...
			else if (fCurLen <= fTotalLen && fTotalLen <= fNextLen)
			{
				if (m_GraphicThingInstance.IsDead() || m_GraphicThingInstance.IsKnockDown())
				{
					__DisableSkipCollision();

					//Tracen("��� ���¶� ���� ��ŵ");

					m_isGoing = FALSE;

					//Tracen("�ൿ �Ҵ� ���¶� ���� ���� ��ŵ");
				}
				else
				{
					switch (m_kMovAfterFunc.eFunc)
					{
						case FUNC_ATTACK:
						{
							if (IsWalking())
								EndWalking();

							__DisableSkipCollision();
							m_isGoing = FALSE;

							BlockMovement();
							SCRIPT_SetPixelPosition(NEW_GetDstPixelPositionRef().x, NEW_GetDstPixelPositionRef().y);
							SetAdvancingRotation(m_fDstRot);
							SetRotation(m_fDstRot);

							RunNormalAttack(m_fDstRot);
							break;
						}

						case FUNC_COMBO:
						{
							if (IsWalking())
								EndWalking();

							__DisableSkipCollision();
							m_isGoing = FALSE;

							BlockMovement();
							SCRIPT_SetPixelPosition(NEW_GetDstPixelPositionRef().x, NEW_GetDstPixelPositionRef().y);
							RunComboAttack(m_fDstRot, m_kMovAfterFunc.uArg);
							break;
						}

						case FUNC_EMOTION:
						{
							m_isGoing = FALSE;
							m_kMovAfterFunc.eFunc = FUNC_WAIT;
							__DisableSkipCollision();
							BlockMovement();

							DWORD dwMotionNumber = m_kMovAfterFunc.uArg;
							DWORD dwTargetVID = m_kMovAfterFunc.uArgExpanded;
							__ProcessFunctionEmotion(dwMotionNumber, dwTargetVID, m_kMovAfterFunc.kPosDst);
							break;
						}

						case FUNC_MOVE:
						{
							break;
						}

						case FUNC_MOB_SKILL:
						{
							if (IsWalking())
								EndWalking();

							__DisableSkipCollision();
							m_isGoing = FALSE;

							BlockMovement();
							SCRIPT_SetPixelPosition(NEW_GetDstPixelPositionRef().x, NEW_GetDstPixelPositionRef().y);
							SetAdvancingRotation(m_fDstRot);
							SetRotation(m_fDstRot);

							m_GraphicThingInstance.InterceptOnceMotion(CRaceMotionData::NAME_SPECIAL_1 + m_kMovAfterFunc.uArg);
							break;
						}

						default:
						{
							if (m_kMovAfterFunc.eFunc & FUNC_SKILL)
							{
								SetAdvancingRotation(m_fDstRot);
								BlendRotation(m_fDstRot);
								NEW_UseSkill(0, m_kMovAfterFunc.eFunc & 0x7f, m_kMovAfterFunc.uArg&0x0f, (m_kMovAfterFunc.uArg>>4) ? true : false);
							}
							else
							{
								//Tracenf("VID %d ��ų ���� (%f, %f) rot %f", GetVirtualID(), NEW_GetDstPixelPositionRef().x, NEW_GetDstPixelPositionRef().y, m_fDstRot);

								__DisableSkipCollision();
								m_isGoing = FALSE;

								BlockMovement();
								SCRIPT_SetPixelPosition(NEW_GetDstPixelPositionRef().x, NEW_GetDstPixelPositionRef().y);
								SetAdvancingRotation(m_fDstRot);
								BlendRotation(m_fDstRot);
								if (!IsWaiting())
								{
									EndWalking();
								}

								//Tracenf("VID %d ���� (%f, %f) rot %f IsWalking %d", GetVirtualID(), NEW_GetDstPixelPositionRef().x, NEW_GetDstPixelPositionRef().y, m_fDstRot, IsWalking());
							}
							break;
						}
					}

				}
			}

		}
	}

	if (IsWalking() || m_GraphicThingInstance.IsUsingMovingSkill())
	{
		float fRotation = m_GraphicThingInstance.GetRotation();
		float fAdvancingRotation = m_GraphicThingInstance.GetAdvancingRotation();
		int iDirection = GetRotatingDirection(fRotation, fAdvancingRotation);

		if (DEGREE_DIRECTION_SAME != m_iRotatingDirection)
		{
			if (DEGREE_DIRECTION_LEFT == iDirection)
			{
				fRotation = fmodf(fRotation + m_fRotSpd*m_GraphicThingInstance.GetSecondElapsed(), 360.0f);
			}
			else if (DEGREE_DIRECTION_RIGHT == iDirection)
			{
				fRotation = fmodf(fRotation - m_fRotSpd*m_GraphicThingInstance.GetSecondElapsed() + 360.0f, 360.0f);
			}

			if (m_iRotatingDirection != GetRotatingDirection(fRotation, fAdvancingRotation))
			{
				m_iRotatingDirection = DEGREE_DIRECTION_SAME;
				fRotation = fAdvancingRotation;
			}

			m_GraphicThingInstance.SetRotation(fRotation);
		}

		if (__IsInDustRange())
		{
			float fDustDistance = NEW_GetDistanceFromDestPixelPosition(m_kPPosDust);
			if (IsMountingHorse())
			{
				// Skip dust effect for surfboard/hoverboard mounts
				UINT dwMountVnum = GetMountVnum();
				bool bIsNoFootstepMount = (dwMountVnum >= 52202 && dwMountVnum <= 52250) || 
				                          (dwMountVnum >= 40003 && dwMountVnum <= 40005);
				
				if (!bIsNoFootstepMount && fDustDistance > ms_fHorseDustGap)
				{
					NEW_GetPixelPosition(&m_kPPosDust);
					__TrackDustEffect(__AttachEffect(EFFECT_HORSE_DUST));
				}
			}
			else
			{
				if (fDustDistance > ms_fDustGap)
				{
					NEW_GetPixelPosition(&m_kPPosDust);
					__TrackDustEffect(__AttachEffect(EFFECT_DUST));
				}
			}
		}
	}
}

void CInstanceBase::__ProcessFunctionEmotion(DWORD dwMotionNumber, DWORD dwTargetVID, const TPixelPosition & c_rkPosDst)
{
	if (IsWalking())
		EndWalkingWithoutBlending();

	__EnableChangingTCPState();
	SCRIPT_SetPixelPosition(c_rkPosDst.x, c_rkPosDst.y);

	CInstanceBase * pTargetInstance = CPythonCharacterManager::Instance().GetInstancePtr(dwTargetVID);
	if (pTargetInstance)
	{
		pTargetInstance->__EnableChangingTCPState();

		if (pTargetInstance->IsWalking())
			pTargetInstance->EndWalkingWithoutBlending();

		WORD wMotionNumber1 = HIWORD(dwMotionNumber);
		WORD wMotionNumber2 = LOWORD(dwMotionNumber);

		int src_job = RaceToJob(GetRace());
		int dst_job = RaceToJob(pTargetInstance->GetRace());

		NEW_LookAtDestInstance(*pTargetInstance);
		m_GraphicThingInstance.InterceptOnceMotion(wMotionNumber1 + dst_job);
		m_GraphicThingInstance.SetRotation(m_GraphicThingInstance.GetTargetRotation());
		m_GraphicThingInstance.SetAdvancingRotation(m_GraphicThingInstance.GetTargetRotation());

		pTargetInstance->NEW_LookAtDestInstance(*this);
		pTargetInstance->m_GraphicThingInstance.InterceptOnceMotion(wMotionNumber2 + src_job);
		pTargetInstance->m_GraphicThingInstance.SetRotation(pTargetInstance->m_GraphicThingInstance.GetTargetRotation());
		pTargetInstance->m_GraphicThingInstance.SetAdvancingRotation(pTargetInstance->m_GraphicThingInstance.GetTargetRotation());

		if (pTargetInstance->__IsMainInstance())
		{
			IAbstractPlayer & rPlayer=IAbstractPlayer::GetSingleton();
			rPlayer.EndEmotionProcess();
		}
	}

	if (__IsMainInstance())
	{
		IAbstractPlayer & rPlayer=IAbstractPlayer::GetSingleton();
		rPlayer.EndEmotionProcess();
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Update & Deform & Render

int g_iAccumulationTime = 0;

float CInstanceBase::GetCachedDistanceToMain()
{
	const DWORD now = ELTimer_GetFrameMSec();
	if (m_dwDistToMainCacheFrame == now)
		return m_fDistToMainCached;

	CInstanceBase* pkInstMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
	const float dist = pkInstMain ? NEW_GetDistanceFromDestInstance(*pkInstMain) : 0.0f;
	m_dwDistToMainCacheFrame = now;
	m_fDistToMainCached = dist;
	return dist;
}

static float InstanceBase_GetDistanceToMain(CInstanceBase& rkSelf)
{
	return rkSelf.GetCachedDistanceToMain();
}

// Alive count changes rarely mid-frame — cache once per frame msec for Update/Deform hot paths.
static unsigned InstanceBase_GetAliveCached()
{
	static DWORD s_dwFrame = 0;
	static unsigned s_alive = 0;
	const DWORD now = ELTimer_GetFrameMSec();
	if (now != s_dwFrame)
	{
		s_dwFrame = now;
		s_alive = CPythonCharacterManager::Instance().GetAliveEntityCount();
	}
	return s_alive;
}

// Phased frame counter for crowd motion/deform stagger (shared across entities).
static DWORD InstanceBase_CrowdFrame()
{
	static DWORD s_dwLastMsec = 0;
	static DWORD s_dwFrame = 0;
	const DWORD now = ELTimer_GetFrameMSec();
	if (now != s_dwLastMsec)
	{
		s_dwLastMsec = now;
		++s_dwFrame;
	}
	return s_dwFrame;
}

// Extreme character CPU cuts are Low-only — High keeps fuller Update/Deform so
// GFX Low↔High actually moves FPS (plaza was flat ~44 on both presets).
static bool InstanceBase_IsGfxLowPreset()
{
#ifdef AETHERUM2_SYSTEM_GRAFIC
	return CPythonSystem::Instance().GetRenderPreset() == 1;
#else
	return false;
#endif
}

// Attack-in-place under crowd: near = every frame; mid = 1/2; far = 1/4 (VID-phased).
// PC never throttled — skipping MotionProcess lets localTime overshoot loop end → hard
// rewind in CurrentMotionProcess ("animation on replay").
static bool InstanceBase_CrowdAttackMotionThisFrame(CInstanceBase& self, float fDist)
{
	if (self.IsPC())
		return true;
	if (fDist <= MOB_CROWD_ATK_MOTION_NEAR_DIST)
		return true;
	const DWORD frame = InstanceBase_CrowdFrame();
	const DWORD phase = (DWORD)(self.GetVirtualID() & 0x3u);
	if (fDist <= MOB_CROWD_ATK_MOTION_MID_DIST)
		return (((frame + phase) & 1u) == 0);
	return (((frame + phase) & 3u) == 0);
}

#if defined(ENABLE_PC_CROWD_GEAR_LOD) && ENABLE_PC_CROWD_GEAR_LOD
// Far/crowd: skip aura/arrow only (sash+hair+weapon stay). Near main = full gear.
#if defined(PC_CROWD_MAX_RENDER) && (PC_CROWD_MAX_RENDER > 0)
namespace
{
	static DWORD s_pcBudgetFrame = 0;
	static bool s_pcBudgetActive = false;
	static std::unordered_set<DWORD> s_pcBudgetAllow;

	static void InstanceBase_RefreshPcCrowdRenderBudget()
	{
		static bool s_bRefreshing = false;
		if (s_bRefreshing)
			return;
		const DWORD now = ELTimer_GetFrameMSec();
		if (s_pcBudgetFrame == now)
			return;
		s_bRefreshing = true;
		s_pcBudgetFrame = now;
		s_pcBudgetAllow.clear();
		s_pcBudgetActive = false;

		CPythonCharacterManager& rkMgr = CPythonCharacterManager::Instance();
		const unsigned alive = rkMgr.GetAliveEntityCount();
		if (alive < (unsigned)PC_GEAR_LOD_CROWD_HARD)
		{
			s_bRefreshing = false;
			return;
		}

		CInstanceBase* pkMain = rkMgr.GetMainInstancePtr();
		if (!pkMain)
		{
			s_bRefreshing = false;
			return;
		}

		s_pcBudgetActive = true;
		struct TCand { float dist; DWORD vid; };
		std::vector<TCand> farList;
		farList.reserve(alive);

		for (CPythonCharacterManager::CharacterIterator it = rkMgr.CharacterInstanceBegin();
			it != rkMgr.CharacterInstanceEnd(); ++it)
		{
			CInstanceBase* p = *it;
			if (!p || p == pkMain || !p->IsPC() || p->IsPoly() || p->IsDead())
				continue;
			const float d = p->NEW_GetDistanceFromDestInstance(*pkMain);
			if (d <= PC_CROWD_MAX_RENDER_ALWAYS_DIST)
				s_pcBudgetAllow.insert(p->GetVirtualID());
			else if (d <= PC_GEAR_LOD_CULL_DIST)
			{
				TCand c;
				c.dist = d;
				c.vid = p->GetVirtualID();
				farList.push_back(c);
			}
		}

		size_t remain = (size_t)PC_CROWD_MAX_RENDER;
		if (s_pcBudgetAllow.size() < remain)
		{
			remain -= s_pcBudgetAllow.size();
			if (!farList.empty() && remain > 0)
			{
				if (farList.size() > remain)
				{
					std::partial_sort(farList.begin(), farList.begin() + (std::ptrdiff_t)remain, farList.end(),
						[](const TCand& a, const TCand& b) { return a.dist < b.dist; });
					farList.resize(remain);
				}
				else
				{
					std::sort(farList.begin(), farList.end(),
						[](const TCand& a, const TCand& b) { return a.dist < b.dist; });
				}
				for (size_t i = 0; i < farList.size(); ++i)
					s_pcBudgetAllow.insert(farList[i].vid);
			}
		}
		s_bRefreshing = false;
	}

	static bool InstanceBase_PcCrowdInRenderBudget(CInstanceBase& self)
	{
		InstanceBase_RefreshPcCrowdRenderBudget();
		if (!s_pcBudgetActive)
			return true;
		CInstanceBase* pkMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (pkMain == &self)
			return true;
		return s_pcBudgetAllow.find(self.GetVirtualID()) != s_pcBudgetAllow.end();
	}
}
#endif

static bool InstanceBase_ShouldSkipPcAttachParts(CInstanceBase& /*self*/)
{
	// NEVER skip aura/wings/costume attach parts — that was the "FX cull at distance".
	return false;
}

static bool InstanceBase_IsIntroSelectPhase();

// Crowd PC gear LOD: far sash (heavy) / aura-attach only — never hair/weapon/body/names.
static void InstanceBase_ApplyPcCrowdGearLod(CInstanceBase& self)
{
	CActorInstance& rk = self.GetGraphicThingInstanceRef();
	if (rk.GetSkipPrimaryModelRender())
		rk.SetSkipPrimaryModelRender(false);
	CInstanceBase* pMainGear = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if ((pMainGear && pMainGear == &self) || InstanceBase_IsIntroSelectPhase())
	{
		rk.SetSkipAttachParts(false);
		rk.SetSkipCrowdHeavyParts(false);
		return;
	}
	const unsigned alive = InstanceBase_GetAliveCached();
	const float d = InstanceBase_GetDistanceToMain(self);
#ifndef PC_GEAR_LOD_HEAVY_DIST
#define PC_GEAR_LOD_HEAVY_DIST 500.0f
#endif
#ifndef PC_GEAR_LOD_DIST
#define PC_GEAR_LOD_DIST 900.0f
#endif
#ifndef PC_GEAR_LOD_CROWD_HARD
#define PC_GEAR_LOD_CROWD_HARD 320
#endif
#ifndef PC_CROWD_EXTREME_ALIVE
#define PC_CROWD_EXTREME_ALIVE 200
#endif
	// Extreme: SkipAttach = aura/arrow; SkipHeavy = shine/secondary FX only.
	// ThingInstance_CrowdSkipPart NEVER hides hair/weapon/sash/body.
	float attachDist = PC_GEAR_LOD_DIST;
	float heavyDist = PC_GEAR_LOD_HEAVY_DIST;
	if (alive >= (unsigned)PC_CROWD_EXTREME_ALIVE)
	{
		attachDist = InstanceBase_IsGfxLowPreset() ? 280.0f : 350.0f;
		heavyDist = InstanceBase_IsGfxLowPreset() ? 220.0f : 280.0f;
	}
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (CPerfSystem::Instance().IsInitialized() && CPerfSystem::Instance().WantHeavyGearLod())
	{
		const float pol = CPerfSystem::Instance().GetHeavyGearDist();
		if (pol > 1.0f)
		{
			attachDist = (std::min)(attachDist, pol + 40.0f);
			heavyDist = (std::min)(heavyDist, pol);
		}
	}
#endif
	const bool bExtreme = (alive >= (unsigned)PC_GEAR_LOD_CROWD_HARD)
		|| (InstanceBase_IsGfxLowPreset() && alive >= (unsigned)PC_CROWD_EXTREME_ALIVE);
	bool bSkipAttach = false;
	bool bSkipHeavy = false;
	if (bExtreme)
	{
		bSkipAttach = (d >= attachDist);
		bSkipHeavy = (d >= heavyDist);
	}
#if defined(PC_CROWD_MAX_RENDER) && (PC_CROWD_MAX_RENDER > 0)
	if (alive >= (unsigned)PC_GEAR_LOD_CROWD_HARD
		&& !InstanceBase_PcCrowdInRenderBudget(self))
	{
		bSkipAttach = true;
		bSkipHeavy = true;
	}
#endif
	rk.SetSkipCrowdHeavyParts(bSkipHeavy);
	rk.SetSkipAttachParts(bSkipAttach);
}

// Always deform every frame — distance /4-/16 looked like 2 FPS walk "replay".
// FPS comes from sash/FX/shadow caps, not pose freeze.
static bool InstanceBase_PcCrowdIdleProcessThisFrame(CInstanceBase& self, DWORD& s_dwLastMsec, DWORD& s_dwFrame)
{
	(void)self;
	(void)s_dwLastMsec;
	(void)s_dwFrame;
	return true;
}
#endif

#ifdef ENABLE_GRAPHIC_ON_OFF
void CInstanceBase::UpdateHideStatus(BOOL isType, BOOL isHide)
{
	if (isType && isHide)
	{
		m_GraphicThingInstance.HideAllAttachingEffectEx();
		if (m_GraphicThingInstance.isShow())
		{
			m_GraphicThingInstance.Hide();
			DetachTextTail();
			Hide();
		}
	}
	else if (isType && !isHide)
	{
		m_GraphicThingInstance.ShowAllAttachingEffectEx();
		if (!m_GraphicThingInstance.isShow())
		{
			m_GraphicThingInstance.Show();
			Show();
			AttachTextTail();
			RefreshTextTail();
		}
	}
}

void CInstanceBase::UpdateOptions()
{
	CPythonSystem& pythonSystem = CPythonSystem::Instance();
	UpdateHideStatus(IsPet(), !pythonSystem.GetPetRender());
	UpdateHideStatus(IsMount(), !pythonSystem.GetMountRender());
	UpdateHideStatus(IsShop(), !pythonSystem.GetShopRender());
}
#endif

// Select/Login/Create intro: own camera via PushState — never crowd-throttle,
// FreezeModelClock, or frustum-gate the preview PC (frozen then invisible).
static bool InstanceBase_IsIntroSelectPhase()
{
	const std::string& phase = CPythonNetworkStream::Instance().GetPhaseName();
	if (phase == "Select" || phase == "Login" || phase == "Create")
		return true;
	return false;
}

// True when the actor cannot appear on screen (behind eye / outside frustum).
// Color/update only — RenderToShadowMap must NOT use this.
// Large sphere pad so screen-edge still keeps deform live (no frozen edge pop).
static bool InstanceBase_IsWellBehindCamera(CInstanceBase& self)
{
#ifndef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
	(void)self;
	return false;
#else
	// Wiki/shop RT + intro select: own camera via PushState — Frustum::Instance
	// stays on the previous game/login volume → false "behind" → invisible body
	// (red ring still draws). Only cull remote PCs in live Game.
	if (self.IsAlwaysRender())
		return false;
	{
		const std::string& phase = CPythonNetworkStream::Instance().GetPhaseName();
		if (phase != "Game")
			return false;
	}

	// Combat + interactive actors must NEVER use this gate — frustum/eye cull
	// made "/m 500" stones invisible and NPC/pet/buffi-mount look like "slow
	// spawn" / missing while enemies+metins still appeared. Remote crowd PCs
	// (fake bots) stay culled for Update/Deform/Render savings.
	if (self.IsStone()
		|| (self.IsEnemy() && !self.IsPC())
		|| self.IsNPC()
		|| self.IsPet()
#ifdef __BUFFI_SUPPORT__
		|| self.IsBuffi()
#endif
		)
		return false;

	// Logical position (m_x/m_y/m_z), NOT GetPosition(): the world position is only
	// written by Transform, and Transform is skipped for idle actors judged
	// behind the camera. A freshly created / pooled / warped remote PC still had
	// GetPosition() = origin or its previous life's spot -> 'behind' -> no
	// Transform -> stale forever (riders appeared seconds after pets on map join,
	// and after a minimap warp everyone vanished until the camera was turned).
	TPixelPosition kLogicPos;
	self.GetGraphicThingInstanceRef().GetPixelPosition(&kLogicPos);
	const Vector3 pos(kLogicPos.x, kLogicPos.y, kLogicPos.z);
	if (CameraColorCull_SphereNotVisible(pos, 140.0f))
		return true;

	// Remote PC: sides + behind. Pad ~mount+rider AABB.
	Vector3d center;
	center.Set(pos.x, pos.y, pos.z);
	return Frustum::Instance().ViewVolumeTestEffects(center, 280.0f) == VS_OUTSIDE;
#endif
}

// Deform-ONLY gate for pets (never used for Render/Collect/visibility, which is why
// pets stay excluded from InstanceBase_IsWellBehindCamera — "slow spawn" history).
// Pets followed their (culled) owners off-screen yet still paid a full Granny
// sample every frame: 400 pets @ 200-player plaza. Same pad as remote PCs, so the
// pose resumes before the pet re-enters the screen; Motion clock keeps running.
static bool InstanceBase_IsPetOffCameraForDeform(CInstanceBase& self)
{
#ifndef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
	(void)self;
	return false;
#else
	if (self.IsAlwaysRender() || self.IsPC() || self.IsPoly() || self.IsStone())
		return false;
	bool bPetLike = self.IsPet() ? true : false;
#ifdef ENABLE_NEW_PET_SYSTEM
	if (self.IsNewPet())
		bPetLike = true;
#endif
	if (!bPetLike)
	{
		const DWORD race = self.GetRace();
		bPetLike = (race >= 34001u && race <= 34099u);
	}
	if (!bPetLike)
		return false;
	if (InstanceBase_IsIntroSelectPhase())
		return false;
	{
		const std::string& phase = CPythonNetworkStream::Instance().GetPhaseName();
		if (phase != "Game")
			return false;
	}

	// Logical position (m_x/m_y/m_z), NOT GetPosition(): the world position is only
	// written by Transform, and Transform is skipped for idle actors judged
	// behind the camera. A freshly created / pooled / warped remote PC still had
	// GetPosition() = origin or its previous life's spot -> 'behind' -> no
	// Transform -> stale forever (riders appeared seconds after pets on map join,
	// and after a minimap warp everyone vanished until the camera was turned).
	TPixelPosition kLogicPos;
	self.GetGraphicThingInstanceRef().GetPixelPosition(&kLogicPos);
	const Vector3 pos(kLogicPos.x, kLogicPos.y, kLogicPos.z);
	if (CameraColorCull_SphereNotVisible(pos, 140.0f))
		return true;
	Vector3d center;
	center.Set(pos.x, pos.y, pos.z);
	return Frustum::Instance().ViewVolumeTestEffects(center, 280.0f) == VS_OUTSIDE;
#endif
}

bool CInstanceBase::IsWellBehindCamera()
{
	return InstanceBase_IsWellBehindCamera(*this);
}

#ifdef ENABLE_WORLD_OCCLUSION_CULL
namespace
{
	struct FWorldOccMeshHit
	{
		CRay	kRay;
		float	fNear;
		float	fFar;
		bool	bHit;

		FWorldOccMeshHit(const Vector3& vEye, const Vector3& vDir, float fRange, float nearD, float farD)
			: kRay(vEye, vDir, fRange), fNear(nearD), fFar(farD), bHit(false)
		{
		}

		void operator()(CGraphicObjectInstance* pObj)
		{
			if (bHit || !pObj || !pObj->isShow())
				return;

			const int iType = pObj->GetType();
			if (iType == ACTOR_OBJECT || iType == EFFECT_OBJECT)
				return;

			Vector3 vCenter;
			float fRadius = 0.0f;
			if (!pObj->GetBoundingSphere(vCenter, fRadius) || fRadius < WORLD_OCCLUSION_MESH_MIN_R)
				return;

			const Vector3& vMin = pObj->GetTBBoxMin();
			const Vector3& vMax = pObj->GetTBBoxMax();
			const float fBoxH = vMax.z - vMin.z;
			// Short props/fences skipped — city walls/buildings are tall.
			if (fBoxH < WORLD_OCCLUSION_MESH_MIN_H && fRadius < (WORLD_OCCLUSION_MESH_MIN_R * 1.6f))
				return;

			float u = 0.0f, v = 0.0f, t = 0.0f;
			if (!pObj->isIntersect(kRay, &u, &v, &t))
				return;
			if (t >= fNear && t <= fFar)
				bHit = true;
		}
	};
}

bool CInstanceBase::IsOccludedByWorld()
{
	if (__IsMainInstance() || IsAlwaysRender())
		return false;
	if (InstanceBase_IsIntroSelectPhase())
		return false;

	const DWORD dwFrame = ELTimer_GetFrameMSec();
	if (m_dwWorldOccFrame == dwFrame)
		return m_bWorldOccSticky;
	m_dwWorldOccFrame = dwFrame;

	// Per-frame budget (count + wall time). Measured: textTail.ShowAllTextTail
	// 31-37 ms/frame @ 2000 mobs, 11-14 ms @ 2000 metins — each raw check is a
	// culling-tree ray + up to 180 ATTR/__GetBackgroundHeight samples, and every
	// on-screen actor re-checked every 100 ms (more checks/frame as FPS fell).
	// VID-phased stride keeps it starvation-free; the time cap bounds worst case.
	// Only name/text-tail visibility uses this result.
#ifndef WORLD_OCCLUSION_CHECKS_PER_FRAME
#define WORLD_OCCLUSION_CHECKS_PER_FRAME 16
#endif
#ifndef WORLD_OCCLUSION_BUDGET_US
#define WORLD_OCCLUSION_BUDGET_US 400
#endif
	static DWORD s_dwOccBudgetFrame = 0;
	static DWORD s_dwOccFrameCounter = 0;
	static unsigned s_uOccCallsThisFrame = 0;
	static unsigned s_uOccCallsLastFrame = 0;
	static LONGLONG s_llOccSpentTicks = 0;
	static LONGLONG s_llOccBudgetTicks = 0;
	if (s_llOccBudgetTicks == 0)
	{
		LARGE_INTEGER liF;
		QueryPerformanceFrequency(&liF);
		s_llOccBudgetTicks = (liF.QuadPart * (LONGLONG)WORLD_OCCLUSION_BUDGET_US) / 1000000LL;
		if (s_llOccBudgetTicks <= 0)
			s_llOccBudgetTicks = 1;
	}
	static unsigned s_uOccRawThisFrame = 0;
	if (s_dwOccBudgetFrame != dwFrame)
	{
#ifdef AMERIA_PROBES_ON
		// 1 Hz probe -> logs/occlusion_probe.txt (calls, raw checks, ms per frame).
		{
			static DWORD s_dwProbeStart = 0;
			static unsigned s_uProbeFrames = 0, s_uProbeCalls = 0, s_uProbeRaw = 0;
			static LONGLONG s_llProbeTicks = 0;
			if (s_dwOccBudgetFrame != 0)
			{
				++s_uProbeFrames;
				s_uProbeCalls += s_uOccCallsThisFrame;
				s_uProbeRaw += s_uOccRawThisFrame;
				s_llProbeTicks += s_llOccSpentTicks;
			}
			const DWORD dwNowProbe = ELTimer_GetMSec();
			if (s_dwProbeStart == 0)
				s_dwProbeStart = dwNowProbe;
			else if (dwNowProbe - s_dwProbeStart >= 1000 && s_uProbeFrames)
			{
				LARGE_INTEGER liF;
				QueryPerformanceFrequency(&liF);
				FILE* fp = fopen("logs/occlusion_probe.txt", "a");
				if (!fp)
					fp = fopen("occlusion_probe.txt", "a");
				if (fp)
				{
					fprintf(fp, "frames=%u calls/frame=%.1f rawChecks/frame=%.2f occMs/frame=%.3f budgetUs=%d\n",
						s_uProbeFrames, (double)s_uProbeCalls / s_uProbeFrames, (double)s_uProbeRaw / s_uProbeFrames,
						(double)s_llProbeTicks * 1000.0 / (double)liF.QuadPart / s_uProbeFrames, (int)WORLD_OCCLUSION_BUDGET_US);
					fclose(fp);
				}
				s_dwProbeStart = dwNowProbe;
				s_uProbeFrames = s_uProbeCalls = s_uProbeRaw = 0;
				s_llProbeTicks = 0;
			}
		}
#endif
		s_dwOccBudgetFrame = dwFrame;
		++s_dwOccFrameCounter;
		s_uOccCallsLastFrame = s_uOccCallsThisFrame;
		s_uOccCallsThisFrame = 0;
		s_uOccRawThisFrame = 0;
		s_llOccSpentTicks = 0;
	}
	++s_uOccCallsThisFrame;
	{
		const unsigned uBudget = (unsigned)WORLD_OCCLUSION_CHECKS_PER_FRAME;
		const unsigned uStride = (s_uOccCallsLastFrame > uBudget)
			? (s_uOccCallsLastFrame + uBudget - 1) / uBudget
			: 1u;
		if (uStride > 1 && m_dwWorldOccLastCheck != 0
			&& ((s_dwOccFrameCounter + GetVirtualID()) % uStride) != 0)
			return m_bWorldOccSticky;
		// Time cap applies to every check (incl. first) — new actors simply
		// show their name until a later frame has budget for them.
		if (s_llOccSpentTicks >= s_llOccBudgetTicks)
			return m_bWorldOccSticky;
	}

	const DWORD dwNow = ELTimer_GetMSec();
	if (m_dwWorldOccLastCheck != 0
		&& (dwNow - m_dwWorldOccLastCheck) < (DWORD)WORLD_OCCLUSION_CHECK_MS)
		return m_bWorldOccSticky;
	m_dwWorldOccLastCheck = dwNow;

	++s_uOccRawThisFrame;
	LARGE_INTEGER liOcc0;
	QueryPerformanceCounter(&liOcc0);
	struct SOccSpend
	{
		LONGLONG t0;
		~SOccSpend()
		{
			LARGE_INTEGER li;
			QueryPerformanceCounter(&li);
			s_llOccSpentTicks += li.QuadPart - t0;
		}
	} kOccSpend = { liOcc0.QuadPart };

	bool bRawBlocked = false;
	do
	{
		CPythonBackground& rkBG = CPythonBackground::Instance();
		if (!rkBG.IsMapReady())
			break;

		CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
		if (!pCam)
			break;

		const Vector3 v3Eye = pCam->GetEye();
		const Vector3& c_rv3Pos = m_GraphicThingInstance.GetPosition();
		float fHeight = float(m_GraphicThingInstance.GetHeight());
		if (fHeight < 80.0f)
			fHeight = 80.0f;

		// Head tip — peek-over short fence stays clear; city wall blocks.
		const Vector3 v3Target(c_rv3Pos.x, c_rv3Pos.y, c_rv3Pos.z + fHeight * 0.85f);
		Vector3 v3Delta = v3Target - v3Eye;
		const float fDist = Vec3Length(&v3Delta);
		if (fDist < 80.0f || fDist > WORLD_OCCLUSION_MAX_DIST)
			break;

		Vector3 v3Dir = v3Delta;
		Vec3Normalize(&v3Dir, &v3Dir);

		const float fNearD = 50.0f;
		const float fFarD = fDist * 0.96f;
		if (fNearD >= fFarD)
			break;

		// 1) Tall mesh ray (walls/buildings in culling tree) — catches ATTR-less props.
		{
			// isIntersect t is world distance along unit ray dir.
			FWorldOccMeshHit kHit(v3Eye, v3Dir, fDist, fNearD, fFarD);
			Vector3d vEye(v3Eye.x, v3Eye.y, v3Eye.z);
			Vector3d vOff(v3Delta.x, v3Delta.y, v3Delta.z);
			CCullingManager::Instance().ForInRayDistance(vEye, vOff, fFarD, &kHit);
			if (kHit.bHit)
			{
				bRawBlocked = true;
				break;
			}
		}

		CMapOutdoor& rkMap = rkBG.GetMapOutdoorRef();
		const float fStep = (fDist > 4000.0f) ? 18.0f : 12.0f;
		int iSteps = (int)(fDist / fStep);
		if (iSteps < 16)
			iSteps = 16;
		if (iSteps > 180)
			iSteps = 180;

		for (int i = 1; i < iSteps; ++i)
		{
			const float t = float(i) / float(iSteps);
			const float fAlong = t * fDist;
			if (fAlong < fNearD || fAlong > fFarD)
				continue;

			const Vector3 s = v3Eye + v3Delta * t;

			// ATTR uses map/pixel Y (>=0). Graphic Y is typically negative.
			const float fAttrY = (s.y < 0.0f) ? -s.y : s.y;
			const bool bAttr = rkBG.isAttrOn(s.x, fAttrY, CTerrainImpl::ATTRIBUTE_BLOCK);
			if (bAttr)
			{
				const float fTerr = rkMap.GetTerrainHeight(s.x, s.y);
				float fTop = __GetBackgroundHeight(s.x, s.y);
				if (fTop < fTerr + WORLD_OCCLUSION_ATTR_WALL_H)
					fTop = fTerr + WORLD_OCCLUSION_ATTR_WALL_H;
				// Old bug: wall top ~220 left high camera rays "above" the wall → leak.
				if (s.z < fTop - WORLD_OCCLUSION_PEEK_CLEAR)
				{
					bRawBlocked = true;
					break;
				}
				continue;
			}

			// Raised walkable/object volume (roofs, thick props with height data).
			if ((i & 1) == 0)
			{
				const float fTerr = rkMap.GetTerrainHeight(s.x, s.y);
				const float fMapH = __GetBackgroundHeight(s.x, s.y);
				if (fMapH > fTerr + 80.0f
					&& s.z < fMapH - WORLD_OCCLUSION_PEEK_CLEAR
					&& s.z > fTerr + 40.0f)
				{
					bRawBlocked = true;
					break;
				}
			}
		}
	} while (false);

	// Hysteresis: hide immediately, need N clear checks before show again (no flicker).
	if (bRawBlocked)
	{
		m_nWorldOccClear = 0;
		if (m_nWorldOccBlock < 255)
			++m_nWorldOccBlock;
		if (m_nWorldOccBlock >= 1)
			m_bWorldOccSticky = true;
	}
	else
	{
		m_nWorldOccBlock = 0;
		if (m_nWorldOccClear < 255)
			++m_nWorldOccClear;
		if (m_nWorldOccClear >= (BYTE)WORLD_OCCLUSION_SHOW_FRAMES)
			m_bWorldOccSticky = false;
	}

	return m_bWorldOccSticky;
}
#endif

#ifdef AMERIA_PROBES_ON
// 1 Hz enemy Update phase split -> logs/mob_update_probe.txt
namespace
{
	enum EMobUpdPhase { MUP_PRE, MUP_STATE, MUP_PHYS, MUP_HEIGHT, MUP_ADV, MUP_MOTION, MUP_TAIL, MUP_COUNT };
	LONGLONG g_mupTicks[MUP_COUNT] = {};
	unsigned g_mupCalls = 0;
	unsigned g_mupFrames = 0;
	DWORD g_mupLastFrameMs = 0;
	DWORD g_mupLastFlush = 0;

	inline LONGLONG MupNow()
	{
		LARGE_INTEGER li;
		QueryPerformanceCounter(&li);
		return li.QuadPart;
	}

	void MupFlushIfDue()
	{
		const DWORD f = ELTimer_GetFrameMSec();
		if (f != g_mupLastFrameMs)
		{
			g_mupLastFrameMs = f;
			++g_mupFrames;
		}
		const DWORD now = GetTickCount();
		if (g_mupLastFlush == 0)
		{
			g_mupLastFlush = now;
			return;
		}
		if (now - g_mupLastFlush < 1000)
			return;
		g_mupLastFlush = now;
		LARGE_INTEGER liF;
		QueryPerformanceFrequency(&liF);
		const double toMs = 1000.0 / (double)liF.QuadPart;
		const unsigned fr = g_mupFrames ? g_mupFrames : 1;
		FILE* fp = fopen("logs/mob_update_probe.txt", "a");
		if (fp)
		{
			static const char* kNames[MUP_COUNT] = { "pre", "state", "phys", "height", "advpts", "motion", "tail" };
			fprintf(fp, "==== frames=%u enemies/frame=%.1f\n", fr, (double)g_mupCalls / fr);
			for (int i = 0; i < MUP_COUNT; ++i)
				fprintf(fp, "  %-7s ms/frame=%7.2f  us/mob=%6.2f\n", kNames[i],
					(double)g_mupTicks[i] * toMs / fr,
					g_mupCalls ? (double)g_mupTicks[i] * toMs * 1000.0 / g_mupCalls : 0.0);
			fclose(fp);
		}
		for (int i = 0; i < MUP_COUNT; ++i)
			g_mupTicks[i] = 0;
		g_mupCalls = 0;
		g_mupFrames = 0;
	}

	struct CMupCursor
	{
		bool bOn;
		LONGLONG t;
		explicit CMupCursor(bool on) : bOn(on), t(on ? MupNow() : 0)
		{
			if (bOn)
			{
				MupFlushIfDue();
				++g_mupCalls;
			}
		}
		void Mark(int phase)
		{
			if (!bOn)
				return;
			const LONGLONG n = MupNow();
			g_mupTicks[phase] += n - t;
			t = n;
		}
		~CMupCursor() { Mark(MUP_TAIL); }
	};
}
#define MUP_MARK(ph) _mup.Mark(ph)
#else
#define MUP_MARK(ph) ((void)0)
#endif

void CInstanceBase::Update()
{
#ifdef AMERIA_PROBES_ON
	CMupCursor _mup(IsEnemy() && !IsPC() && !IsStone());
#endif
	++ms_dwUpdateCounter;

	// Select intro: keep weapon-mode WAIT so 2H/sword grips hands. Forcing GENERAL
	// every frame left intro/unarmed wait with weapon attached (floating sword).
	// Do NOT restart motion every frame — that killed INTRO_SELECTED / froze select.
	// Do NOT Show() every frame — Python owns visibility; forcing Show piled slots.
	if (InstanceBase_IsIntroSelectPhase() && IsPC() && !IsPoly())
	{
		m_GraphicThingInstance.SetFreezeModelClock(false);
		if (!IsWaiting() && m_GraphicThingInstance.GetCurMotionType() != CRaceMotionData::TYPE_EVENT)
		{
			const DWORD dwWpn = m_GraphicThingInstance.GetPartItemID(CRaceData::PART_WEAPON);
			if (dwWpn)
				RefreshState(CRaceMotionData::NAME_WAIT, true);
			else
			{
				SetMotionMode(CRaceMotionData::MODE_GENERAL);
				SetLoopMotion(CRaceMotionData::NAME_INTRO_WAIT);
			}
		}
	}

	// Crowd AniFPSCap (PerfSys Extreme ~24) applies to enemies/NPC only.
	// PC + mount + pet stay exempt so horses never get slow-mo from the cap.
	// One-shot sticky — avoid O(N×LOD) every frame @ 600+.
	{
		const bool bExempt = IsPC() || IsPet() || IsMountingHorse() || __IsMainInstance();
		if (bExempt)
		{
			if (!m_bCrowdAniCapExemptSet)
			{
				auto markExempt = [](CActorInstance& rkActor)
				{
					const DWORD n = rkActor.GetLODControllerCount();
					for (DWORD i = 0; i < n; ++i)
					{
						CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
						if (pLod && !pLod->IsCrowdAniCapExempt())
							pLod->SetCrowdAniCapExempt(true);
					}
				};
				markExempt(m_GraphicThingInstance);
				if (CActorInstance* pHorse = GetHorseActorPtr())
					markExempt(*pHorse);
				m_bCrowdAniCapExemptSet = true;
			}
		}
		else if (!m_bCrowdAniCapEnemyCleared)
		{
			const DWORD n = m_GraphicThingInstance.GetLODControllerCount();
			for (DWORD i = 0; i < n; ++i)
			{
				CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(i);
				if (pLod && pLod->IsCrowdAniCapExempt())
					pLod->SetCrowdAniCapExempt(false);
			}
			m_bCrowdAniCapEnemyCleared = true;
		}
	}

	// PC: never hide primary body. Gear heavy/attach skips come from ApplyPcCrowdGearLod.
	if (IsPC() && !IsPoly())
	{
		if (m_GraphicThingInstance.GetSkipPrimaryModelRender())
			m_GraphicThingInstance.SetSkipPrimaryModelRender(false);
	}

	// One-shot: strip specular_table on mobs. Mesh LOD lock is distance-driven in Collect.
	if (!m_bMobSpecularCleared && IsEnemy() && !IsPC() && !IsStone())
	{
		const DWORD n = m_GraphicThingInstance.GetLODControllerCount();
		for (DWORD i = 0; i < n; ++i)
			m_GraphicThingInstance.SetSpecularInfoForce(FALSE, (int)i, 0.0f);
		m_bMobSpecularCleared = true;
	}

	// Main PC + horse: ALWAYS LockHighest. SoftLOD band flips near the camera
	// (village / map1) reparent sash/weapon mid-orbit → body/edge + blade + mount
	// shadow flame; walking farther settled one LOD and looked "fixed".
	// Remotes stay soft-LOD (pack enter lock/unlock was a hitch).
	if ((__IsMainInstance() || IsAlwaysRender() || InstanceBase_IsIntroSelectPhase())
		&& IsPC() && !IsPoly())
	{
		auto lockHighest = [](CActorInstance& rkActor)
		{
			const DWORD n = rkActor.GetLODControllerCount();
			for (DWORD i = 0; i < n; ++i)
			{
				CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
				if (pLod && !pLod->IsLockHighestMeshLOD())
					pLod->SetLockHighestMeshLOD(true);
			}
		};
		lockHighest(m_GraphicThingInstance);
		if (CActorInstance* pHorse = m_kHorse.m_pkActor)
			lockHighest(*pHorse);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		m_bMountHighestLodLocked = true;
#endif
	}
	else if (IsPC() && !IsPoly() && !__IsMainInstance() && !IsAlwaysRender()
		&& InstanceBase_GetAliveCached() >= 160u)
	{
		// Sticky LockHighest on remotes (main-swap / Collect leftover) froze SoftLOD
		// → F9 "LOD locked high" + 2.6M tris. Unlock under Extreme plaza.
		auto unlockHighest = [](CActorInstance& rkActor)
		{
			const DWORD n = rkActor.GetLODControllerCount();
			for (DWORD i = 0; i < n; ++i)
			{
				CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
				if (pLod && pLod->IsLockHighestMeshLOD())
					pLod->SetLockHighestMeshLOD(false);
			}
		};
		unlockHighest(m_GraphicThingInstance);
		if (CActorInstance* pHorse = m_kHorse.m_pkActor)
			unlockHighest(*pHorse);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		m_bMountHighestLodLocked = false;
#endif
	}
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	else if (IsMountingHorse() && m_kHorse.m_pkActor)
	{
		// Remotes on mount: never lock (pack threshold hitch).
		if (m_bMountHighestLodLocked)
		{
			const DWORD n = m_kHorse.m_pkActor->GetLODControllerCount();
			for (DWORD i = 0; i < n; ++i)
			{
				CGrannyLODController* pLod = m_kHorse.m_pkActor->GetLODControllerPointer(i);
				if (pLod)
					pLod->SetLockHighestMeshLOD(false);
			}
			m_bMountHighestLodLocked = false;
		}
	}
	else
		m_bMountHighestLodLocked = false;
#endif
	// Metin/stones: lock highest mesh — approach used to swap LOD DDS (texture pop).
	if (IsStone())
	{
		const DWORD n = m_GraphicThingInstance.GetLODControllerCount();
		for (DWORD i = 0; i < n; ++i)
		{
			CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(i);
			if (pLod && !pLod->IsLockHighestMeshLOD())
				pLod->SetLockHighestMeshLOD(true);
		}
	}
	// Enemies: LockHighest only NEAR (VS_INST SkipCS + SoftLOD mid = explode).
	// Far remotes SoftLOD down → cut Chars tris / deform verts (F9 LOD locked high).
	else if (!IsPC() && !IsPoly() && IsEnemy()
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
		&& true
#else
		&& false
#endif
		)
	{
#ifndef ENEMY_VS_INST_LOCK_HIGHEST_DIST
#define ENEMY_VS_INST_LOCK_HIGHEST_DIST 1600.0f
#endif
		const float fDist = InstanceBase_GetDistanceToMain(*this);
		const bool bNear = (fDist <= ENEMY_VS_INST_LOCK_HIGHEST_DIST);
		bool bUnlocked = false;
		const DWORD n = m_GraphicThingInstance.GetLODControllerCount();
		for (DWORD i = 0; i < n; ++i)
		{
			CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(i);
			if (!pLod)
				continue;
			// Single-LOD GR2: nothing to step down to. Unlocking far mobs here while
			// IsEligibleForSkinnedInstancedRender re-locks them made bUnlocked true
			// EVERY frame -> ForgetInstance x every far mob x every frame.
			const bool bLock = bNear || pLod->GetMeshLODCount() <= 1;
			if (bLock)
			{
				if (!pLod->IsLockHighestMeshLOD())
					pLod->SetLockHighestMeshLOD(true);
			}
			else if (pLod->IsLockHighestMeshLOD())
			{
				pLod->SetLockHighestMeshLOD(false);
				bUnlocked = true;
			}
		}
		// SoftLOD may step down — drop sticky VS_INST SkipCS / pack pointers.
		if (bUnlocked)
		{
			const DWORD vid = GetVirtualID();
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
			CMobSkinnedInstancedRenderer::Instance().ForgetInstance(this);
#endif
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
			if (vid != 0)
				CPlayerSkinnedInstancedRenderer::Instance().MarkCollectDirty(vid);
#endif
			(void)vid;
		}
	}
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
	else if (!IsPC() && !IsPoly()
		&& (IsPet()
#ifdef ENABLE_NEW_PET_SYSTEM
			|| IsNewPet()
#endif
			|| (GetRace() >= 34001 && GetRace() <= 34099)))
	{
		const DWORD n = m_GraphicThingInstance.GetLODControllerCount();
		for (DWORD i = 0; i < n; ++i)
		{
			CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(i);
			if (pLod && !pLod->IsLockHighestMeshLOD())
				pLod->SetLockHighestMeshLOD(true);
		}
	}
#else
	// Pets off VS_INST: still LockHighest. SoftLOD mid-MI on Fire Phoenix
	// (34001) = exploded wings after atlas warp into dense packs.
	else if (!IsPC() && !IsPoly()
		&& (IsPet()
#ifdef ENABLE_NEW_PET_SYSTEM
			|| IsNewPet()
#endif
			|| (GetRace() >= 34001 && GetRace() <= 34099)))
	{
		const DWORD n = m_GraphicThingInstance.GetLODControllerCount();
		for (DWORD i = 0; i < n; ++i)
		{
			CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(i);
			if (pLod && !pLod->IsLockHighestMeshLOD())
				pLod->SetLockHighestMeshLOD(true);
		}
	}
#endif

#if defined(ENABLE_METIN_INSTANCED_FX) && defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW && defined(METIN_INSTANCED_SKIP_DEFORM) && METIN_INSTANCED_SKIP_DEFORM
	// All static stones: Motion/Physics wasted — use light path even if not VTF-eligible this frame.
	// AlwaysRender = wiki/shop RT — must run full Update so RotationProcess applies SetRotation.
	// SPAWN (sky-fall): never light-skip — needs MotionProcess + skinned Deform.
	if (!RenderProfileBypassGameOptimizations() && IsStone() && !IsDead() && !IsAlwaysRender()
		&& !m_GraphicThingInstance.IsSpawnMotion())
	{
		if (InstanceBase_IsWellBehindCamera(*this))
		{
			if (!m_kQue_kCmdNew.empty())
				StateProcess();
			if (!m_DamageQueue.empty())
			{
				ProcessRemoveOldDamage();
				ProcessDamage();
			}
			if (GetEffectStatus())
			{
				m_GraphicThingInstance.HideAllAttachingEffectEx();
				SetEffectStatus(false);
			}
			return;
		}
#ifdef ENABLE_DEBUG_OVERLAY
		CMetinTraceCostScope _mtCost(GetVirtualID(), CMetinTraceDebug::COST_CPU_UPDATE);
		if (CMetinTraceDebug::Instance().IsEnabled())
		{
			CMetinTraceDebug::Instance().OnUpdate(GetVirtualID(),
				!__CanRender()
					? "LIGHT: offscreen skip heavy"
					: "LIGHT: eligible VTF stone");
		}
#endif
		if (!m_kQue_kCmdNew.empty())
			StateProcess();
		if (!m_DamageQueue.empty())
		{
			ProcessRemoveOldDamage();
			ProcessDamage();
		}
#ifdef STONE_SCALE
		UpdateStoneScale();
#endif
		// If rotation/pos was dirtied (e.g. SetRotation), apply graphic matrix even on light path.
		if (m_bMetinNeedXform)
			m_GraphicThingInstance.RotationProcess();
		// Metin FX: refresh attach matrices on interval. Far stones hide attach FX
		// under Extreme (metinFxShowDist) — dense packs ate Effects ms.
		{
			const DWORD now = ELTimer_GetFrameMSec();
			DWORD fxInterval = 150;
			float fxShowDist = 0.0f;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
			if (CPerfSystem::Instance().IsInitialized() && CPerfSystem::Instance().WantMetinFastPath())
			{
				const uint32_t perfMs = CPerfSystem::Instance().GetMetinFxCheckMs();
				if (perfMs > 0)
					fxInterval = (DWORD)perfMs;
				fxShowDist = CPerfSystem::Instance().GetMetinFxShowDist();
			}
#endif
			if (now - m_dwMetinFxCheckMsec >= fxInterval)
			{
				m_dwMetinFxCheckMsec = now;
				bool bShowFx = true;
				if (fxShowDist > 1.0f)
				{
					const float fDist = InstanceBase_GetDistanceToMain(*this);
					bShowFx = (fDist <= fxShowDist);
				}
				if (bShowFx)
				{
					if (!GetEffectStatus())
					{
						m_GraphicThingInstance.ShowAllAttachingEffectEx();
						SetEffectStatus(true);
					}
					m_GraphicThingInstance.UpdateAttachingInstances();
				}
				else if (GetEffectStatus())
				{
					m_GraphicThingInstance.HideAllAttachingEffectEx();
					SetEffectStatus(false);
				}
			}
		}
		return;
	}
#endif

#ifdef ENABLE_DEBUG_OVERLAY
	CMetinTraceCostScope _mtCostFull(IsStone() ? GetVirtualID() : 0, CMetinTraceDebug::COST_CPU_UPDATE);
	CPlayerTraceCostScope _pcCostUpd(IsPC() && !IsPoly(), CPlayerTraceDebug::COST_CPU_UPDATE);
	if (CMetinTraceDebug::Instance().IsEnabled() && IsStone())
		CMetinTraceDebug::Instance().OnUpdate(GetVirtualID(), "FULL InstanceBase::Update (skinned/heavy path)");
#endif

	MUP_MARK(MUP_PRE);
	if (!RenderProfileBypassGameOptimizations()
		&& !__IsMainInstance()
		&& !IsAlwaysRender()
		&& InstanceBase_IsWellBehindCamera(*this))
	{
		const bool bMoving = IsWalking() || IsAttacking()
			|| m_GraphicThingInstance.IsMovement()
			|| m_GraphicThingInstance.IsUsingMovingSkill();

		// Idle behind camera: no State/Rotation/Advancing waste (empty queue).
		if (!bMoving && m_kQue_kCmdNew.empty() && !m_GraphicThingInstance.IsSpawnMotion())
		{
			if (IsMountingHorse() && m_kHorse.m_pkActor)
			{
				m_kHorse.m_pkActor->SetFreezeModelClock(false);
				m_kHorse.m_pkActor->HORSE_MotionProcess(FALSE);
			}
			if (!m_DamageQueue.empty())
			{
				ProcessRemoveOldDamage();
				ProcessDamage();
			}
			return;
		}

		// Position and walk/run stay live so a mob summoned behind the camera
		// still walks to the player and stays on the server path.
		StateProcess();
		m_GraphicThingInstance.RotationProcess();
		if (bMoving)
			m_GraphicThingInstance.AccumulationMovement();

		if (m_GraphicThingInstance.IsMovement())
		{
			TPixelPosition kPPosCur;
			NEW_GetPixelPosition(&kPPosCur);
			m_dwNextUpdateHeightTime = ELTimer_GetFrameMSec();
#ifdef ENABLE_FLY_MOUNT
			if (m_GraphicThingInstance.IsFlyingMode())
				kPPosCur.z = m_GraphicThingInstance.GetCurrentHeight();
			else
				kPPosCur.z = __GetBackgroundHeight(kPPosCur.x, kPPosCur.y);
#else
			kPPosCur.z = __GetBackgroundHeight(kPPosCur.x, kPPosCur.y);
#endif
			NEW_SetPixelPosition(kPPosCur);
		}

		m_GraphicThingInstance.UpdateAdvancingPointInstance();
		// SPAWN must keep MotionProcess off-frustum — skipping left pet/buffi
		// stuck in intro until they re-enter view ("spawn greu").
		if (bMoving || m_GraphicThingInstance.IsSpawnMotion())
		{
			if (bMoving)
				MovementProcess();
			m_GraphicThingInstance.MotionProcess(IsPC());
		}
		// Mounts ALWAYS full Motion even off-frustum — skipping left ~2 FPS / stuck RUN
		// when they re-enter view.
		if (IsMountingHorse() && m_kHorse.m_pkActor)
		{
			m_kHorse.m_pkActor->SetFreezeModelClock(false);
			m_kHorse.m_pkActor->HORSE_MotionProcess(FALSE);
		}

		if (!m_DamageQueue.empty())
		{
			ProcessRemoveOldDamage();
			ProcessDamage();
		}
		return;
	}

	bool bSkipHeavyMobUpdate = false;
	bool bCrowdLightEnemy = false;
	if (!RenderProfileBypassGameOptimizations())
	{
#if defined(MOB_CROWD_ANI_THRESHOLD)
		// 70+ alive: Physics/Attack/Combo on every unit dominates CPU.
		// Enemies + non-main PCs (fake bots) use the light path.
		// AlwaysRender / Select intro: never throttle (preview camera ≠ game frustum).
		if (!__IsMainInstance()
			&& !IsAlwaysRender()
			&& !InstanceBase_IsIntroSelectPhase()
			&& ((IsEnemy() && !IsPC() && !IsStone())
				|| (IsPC() && !IsPoly())
				|| IsPet()
#ifdef __BUFFI_SUPPORT__
				|| IsBuffi()
#endif
				))
		{
			const unsigned alive = InstanceBase_GetAliveCached();
			if (alive >= (unsigned)MOB_CROWD_ANI_THRESHOLD)
			{
				bSkipHeavyMobUpdate = true;
				bCrowdLightEnemy = true;
#ifdef ENABLE_OVERLOAD_PROTECTION
				OVERLOAD_PROTECT.OnAnimLodEntity();
#endif
			}
		}
#endif
#if defined(ENABLE_OVERLOAD_PROTECTION)
		if (!__IsMainInstance() && !IsAlwaysRender() && !bCrowdLightEnemy)
		{
			if (IsEnemy() || IsStone())
			{
				const float fDist = InstanceBase_GetDistanceToMain(*this);
				if (!OVERLOAD_PROTECT.AllowAnimFullUpdate(fDist, false, IsEnemy(), IsStone()))
				{
					bSkipHeavyMobUpdate = true;
					OVERLOAD_PROTECT.OnAnimLodEntity();
				}
			}
		}
#elif defined(ENABLE_FIX_MOBS_LAG)
		if (!__IsMainInstance() && !IsAlwaysRender() && !bCrowdLightEnemy)
		{
			CInstanceBase* pkInstMain = __GetMainInstancePtr();
			if (pkInstMain && (IsEnemy() || IsStone() || IsNPC()))
			{
				const float fDist = NEW_GetDistanceFromDestInstance(*pkInstMain);
				float fMaxDist = 14000.0f;
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
				fMaxDist = CPythonBackground::Instance().GetObjectDistance();
#endif
				// Low: keep mob anim/physics within a usable near band (was 5500 — pop).
				if (CPythonSystem::Instance().GetRenderPreset() == 1)
					fMaxDist = 10500.0f;
				bSkipHeavyMobUpdate = (fDist > fMaxDist);
			}
		}
#endif
	}

	if (bCrowdLightEnemy)
	{
		const bool bSpawning = m_GraphicThingInstance.IsSpawnMotion() ? true : false;
		const bool bMoving = IsWalking() || IsAttacking()
			|| m_GraphicThingInstance.IsMovement()
			|| m_GraphicThingInstance.IsUsingMovingSkill()
			|| !m_kQue_kCmdNew.empty();

		// Idle remote FOOT PC freeze/stride OFF — FreezeModelClock on WAIT made
		// stop-from-run look like anim reset (same hitch on pets/mobs via GPU pack).

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
		// NEVER skip enemy Motion for SkipSharedPose — that froze whole packs mid-stride
		// (TextTail stayed). Purge sticky flags; Motion continues below.
		if (!IsPC() && (IsEnemy() || IsPet()) && !IsStone())
		{
			CActorInstance& rkActor = m_GraphicThingInstance;
			const DWORD lodCount = rkActor.GetLODControllerCount();
			for (DWORD li = 0; li < lodCount; ++li)
			{
				CGrannyLODController* pLod = rkActor.GetLODControllerPointer(li);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (pMI && pMI->IsSkipSharedPoseDeform())
				{
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
				}
			}
		}
#endif
		// Moving / SPAWN need StateProcess — idle can skip empty queue.
		if (bMoving || bSpawning)
			StateProcess();
	}
	else
		StateProcess();
	MUP_MARK(MUP_STATE);

	if (!bSkipHeavyMobUpdate)
	{
		m_GraphicThingInstance.PhysicsProcess();
		m_GraphicThingInstance.RotationProcess();
		m_GraphicThingInstance.ComboProcess();
		m_GraphicThingInstance.AccumulationMovement();
	}
	else if (bCrowdLightEnemy)
	{
		const bool bMoving = IsWalking() || IsAttacking()
			|| m_GraphicThingInstance.IsMovement()
			|| m_GraphicThingInstance.IsUsingMovingSkill();
		// Idle waiting: RotationProcess is no-op work ×N standing bots.
		if (bMoving || !IsWaiting())
			m_GraphicThingInstance.RotationProcess();
		// Always accumulate when moving — skipping this caused "run in place then skate".
		if (bMoving)
			m_GraphicThingInstance.AccumulationMovement();
	}
	else
	{
		m_GraphicThingInstance.RotationProcess();
		m_GraphicThingInstance.AccumulationMovement();
	}
	MUP_MARK(MUP_PHYS);

	if (m_GraphicThingInstance.IsMovement())
	{
		TPixelPosition kPPosCur;
		NEW_GetPixelPosition(&kPPosCur);

		DWORD dwCurTime=ELTimer_GetFrameMSec();
		//if (m_dwNextUpdateHeightTime<dwCurTime)
		{
			m_dwNextUpdateHeightTime=dwCurTime;
#ifdef ENABLE_FLY_MOUNT
			if (m_GraphicThingInstance.IsFlyingMode())
				kPPosCur.z = m_GraphicThingInstance.GetCurrentHeight();	// in zbor: pastram inaltimea
			else
				kPPosCur.z = __GetBackgroundHeight(kPPosCur.x, kPPosCur.y);
#else
			kPPosCur.z = __GetBackgroundHeight(kPPosCur.x, kPPosCur.y);
#endif
			NEW_SetPixelPosition(kPPosCur);
		}

		if (!bSkipHeavyMobUpdate)
		{
			DWORD dwMtrlColor=__GetShadowMapColor(kPPosCur.x, kPPosCur.y);
			m_GraphicThingInstance.SetMaterialColor(dwMtrlColor);
		}
	}

	MUP_MARK(MUP_HEIGHT);
	// Advancing points only matter while locomoting / colliding — skip for idle crowd.
	const bool bNeedAdvancingPts = !bSkipHeavyMobUpdate
		|| m_GraphicThingInstance.IsMovement()
		|| IsWalking()
		|| m_GraphicThingInstance.IsUsingMovingSkill();
	if (bNeedAdvancingPts)
		m_GraphicThingInstance.UpdateAdvancingPointInstance();
	MUP_MARK(MUP_ADV);

	if (!bSkipHeavyMobUpdate)
	{
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_ATTACK);
			AttackProcess();
		}
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_MOTION);
			MovementProcess();
			m_GraphicThingInstance.SetFreezeModelClock(false);
			m_GraphicThingInstance.MotionProcess(IsPC());
		}
	}
	else if (bCrowdLightEnemy)
	{
		// Locomotion every frame. SPAWN: full Motion only for nearest N (was all×every
		// frame → stutter at 50 metins+/weaken). Far SPAWN half-rate. Idle half-rate.
		const bool bSpawning = m_GraphicThingInstance.IsSpawnMotion() ? true : false;
		const bool bLocomoting = IsWalking()
			|| m_GraphicThingInstance.IsMovement()
			|| m_GraphicThingInstance.IsUsingMovingSkill()
			|| !m_kQue_kCmdNew.empty();
		const bool bAttacking = IsAttacking();
		// PC needs AttackProcess or combo/hit state stalls and motions re-fire ("replay").
		if (IsPC() && bAttacking)
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_ATTACK);
			AttackProcess();
		}
		if (bLocomoting)
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_MOTION);
			MovementProcess();
			m_GraphicThingInstance.SetFreezeModelClock(false);
			m_GraphicThingInstance.MotionProcess(IsPC());
		}
		else if (bSpawning)
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_MOTION);
#ifndef MOB_SPAWN_FULL_MOTION_DIST
#define MOB_SPAWN_FULL_MOTION_DIST 2800.0f
#endif
#ifndef MOB_SPAWN_FULL_MOTION_MAX
#define MOB_SPAWN_FULL_MOTION_MAX 48
#endif
			static DWORD s_dwSpawnBudgetFrame = 0;
			static int s_iSpawnFullLeft = MOB_SPAWN_FULL_MOTION_MAX;
			const DWORD crowdFrame = InstanceBase_CrowdFrame();
			if (crowdFrame != s_dwSpawnBudgetFrame)
			{
				s_dwSpawnBudgetFrame = crowdFrame;
				s_iSpawnFullLeft = MOB_SPAWN_FULL_MOTION_MAX;
			}
			const float fDist = InstanceBase_GetDistanceToMain(*this);
			const bool bFull = (fDist <= MOB_SPAWN_FULL_MOTION_DIST) && (s_iSpawnFullLeft > 0);
			m_GraphicThingInstance.SetFreezeModelClock(false);
			if (bFull)
				--s_iSpawnFullLeft;
			// Always advance SPAWN (even far/over-budget). SetMotionAtEnd killed
			// /mob spawn intros; half-rate is enough to avoid T-pose ghosts.
			if (bFull || (crowdFrame & 1u))
				m_GraphicThingInstance.MotionProcess(FALSE);
		}
		else if (bAttacking)
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_MOTION);
			m_GraphicThingInstance.SetFreezeModelClock(false);
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
			// Full attack Motion under VS_INST — frame-skip made melee giants jitter next to PCs.
			m_GraphicThingInstance.MotionProcess(IsPC());
#else
			const float fDist = InstanceBase_GetDistanceToMain(*this);
			if (InstanceBase_CrowdAttackMotionThisFrame(*this, fDist))
				m_GraphicThingInstance.MotionProcess(IsPC());
#endif
		}
		else
		{
			PROFILE_SCOPE(PROF_UPD_CHARS_MOTION);
			if (IsPC())
			{
#if defined(ENABLE_PC_CROWD_GEAR_LOD) && ENABLE_PC_CROWD_GEAR_LOD
				InstanceBase_ApplyPcCrowdGearLod(*this);
#endif
				m_GraphicThingInstance.SetFreezeModelClock(false);
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
				{
					CCrowdLogicScheduler& sched = CCrowdLogicScheduler::Instance();
					const bool bMovingNow = IsWalking() || IsAttacking()
						|| m_GraphicThingInstance.IsMovement()
						|| m_GraphicThingInstance.IsUsingMovingSkill()
						|| !m_kQue_kCmdNew.empty();
					const float fDistSched = InstanceBase_GetDistanceToMain(*this);
					const ECrowdLogicClass cls = sched.Classify(
						__IsMainInstance() ? true : false,
						false,
						bMovingNow,
						IsAttacking() ? true : false,
						IsWaiting() ? true : false,
						true,
						false,
						IsMountingHorse() ? true : false,
						fDistSched);
					if (cls == ECrowdLogicClass::Hot)
						sched.NoteHot();
					// Always run Motion every frame — AdvanceLocalTimeOnly caused trepida.
					// Warm/Cold WAIT (foot OR mount): NoEvents (skip event work); Hot: full.
					if (cls != ECrowdLogicClass::Hot
						&& IsWaiting() && !IsPoly()
						&& m_kQue_kCmdNew.empty())
					{
						m_GraphicThingInstance.MotionProcessNoEvents();
						if (cls == ECrowdLogicClass::Cold)
							sched.NoteColdUpdate();
						else
							sched.NoteWarmSkip();
					}
					else
						m_GraphicThingInstance.MotionProcess(TRUE);
				}
#else
				// Idle foot remotes: NoEvents only on Low Extreme far — High stays full Motion (fluid).
				if (!__IsMainInstance()
					&& !IsMountingHorse()
					&& !IsPoly()
					&& IsWaiting()
					&& m_kQue_kCmdNew.empty()
					&& InstanceBase_IsGfxLowPreset()
					&& InstanceBase_GetAliveCached() >= (unsigned)PC_CROWD_EXTREME_ALIVE
					&& InstanceBase_GetDistanceToMain(*this) >= PC_POSE_LOD_FAR_DIST)
					m_GraphicThingInstance.MotionProcessNoEvents();
				else
					m_GraphicThingInstance.MotionProcess(TRUE);
#endif
			}
			else
			{
				// Pets/mobs/NPC: ALWAYS full Motion — NoEvents looked like replay/slow-mo.
				m_GraphicThingInstance.SetFreezeModelClock(false);
				m_GraphicThingInstance.MotionProcess(FALSE);
			}
		}
	}
	if (IsMountingHorse() && m_kHorse.m_pkActor)
	{
		// Keep mounts off shared-pose (gallop replay history).
		{
			const DWORD lodN = m_kHorse.m_pkActor->GetLODControllerCount();
			for (DWORD li = 0; li < lodN; ++li)
			{
				CGrannyLODController* pLod = m_kHorse.m_pkActor->GetLODControllerPointer(li);
				if (!pLod)
					continue;
				pLod->SetCrowdAniCapExempt(true);
				if (!pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (pMI && pMI->IsSkipSharedPoseDeform())
				{
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
				}
			}
		}
		m_kHorse.m_pkActor->SetFreezeModelClock(false);
#if defined(ENABLE_CROWD_LOGIC_SCHEDULER) && ENABLE_CROWD_LOGIC_SCHEDULER
		// Far WAIT mounts: NoEvents (same clock advance, skip event scan) — Hot stays full.
		{
			CCrowdLogicScheduler& sched = CCrowdLogicScheduler::Instance();
			const bool bMovingNow = IsWalking() || IsAttacking()
				|| m_GraphicThingInstance.IsMovement()
				|| m_GraphicThingInstance.IsUsingMovingSkill()
				|| !m_kQue_kCmdNew.empty();
			const ECrowdLogicClass clsHorse = sched.Classify(
				__IsMainInstance() ? true : false,
				false,
				bMovingNow,
				IsAttacking() ? true : false,
				IsWaiting() ? true : false,
				true,
				false,
				true,
				InstanceBase_GetDistanceToMain(*this));
			if (clsHorse != ECrowdLogicClass::Hot
				&& IsWaiting()
				&& m_kQue_kCmdNew.empty()
				&& m_kHorse.m_pkActor->IsWaiting())
				m_kHorse.m_pkActor->MotionProcessNoEvents();
			else
				m_kHorse.m_pkActor->HORSE_MotionProcess(FALSE);
		}
#else
		m_kHorse.m_pkActor->HORSE_MotionProcess(FALSE);
#endif
	}

	MUP_MARK(MUP_MOTION);
	// Idle foot-PC remotes: early-out only on Low Extreme far (High = full update, fluid).
	if (bCrowdLightEnemy
		&& IsPC() && !IsPoly()
		&& !IsMountingHorse()
		&& !__IsMainInstance()
		&& !IsAlwaysRender()
		&& IsWaiting()
		&& !IsWalking()
		&& !IsAttacking()
		&& !m_GraphicThingInstance.IsMovement()
		&& !m_GraphicThingInstance.IsUsingMovingSkill()
		&& m_kQue_kCmdNew.empty()
		&& InstanceBase_IsGfxLowPreset()
		&& InstanceBase_GetAliveCached() >= (unsigned)PC_CROWD_EXTREME_ALIVE)
	{
		const float fDistIdle = InstanceBase_GetDistanceToMain(*this);
#ifndef PC_POSE_LOD_FAR_DIST
#define PC_POSE_LOD_FAR_DIST 3200.0f
#endif
		if (fDistIdle >= PC_POSE_LOD_FAR_DIST)
		{
			if (!m_DamageQueue.empty())
			{
				ProcessRemoveOldDamage();
				ProcessDamage();
			}
			return;
		}
	}

	// PC combo must run in crowd light path or attacks re-arm / look like replay.
	if (!bSkipHeavyMobUpdate || (IsPC() && IsAttacking()))
	{
		__ComboProcess();
	}

	if (!m_DamageQueue.empty())
	{
		ProcessRemoveOldDamage();
		ProcessDamage();
	}
#ifdef STONE_SCALE
	UpdateStoneScale();
#endif
#ifdef BOSS_SCALE_SYSTEM
	// AlwaysRender = wiki/shop RT at origin. RefreshBossScale→RefreshActorInstance used to
	// re-attach race FX every scale tick; skip entirely for previews.
	if (IsBoss() && !IsAlwaysRender())
		RefreshBossScale();
#endif

#ifdef ENABLE_GRAPHIC_ON_OFF
	UpdateOptions();
#endif

}

void CInstanceBase::Transform()
{
	if (TransformPrepare())
		m_GraphicThingInstance.INSTANCEBASE_Transform();
}

// Everything of Transform() that must stay on the main thread (state/motion
// switches, LOD flags, attach interval). Returns true when the actor-level
// INSTANCEBASE_Transform still has to run.
bool CInstanceBase::TransformPrepare()
{
#if defined(ENABLE_METIN_INSTANCED_FX) && defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW && defined(METIN_INSTANCED_SKIP_DEFORM) && METIN_INSTANCED_SKIP_DEFORM
	// Static stones: skip INSTANCEBASE_Transform×N once matrices are ready (no WasInstanced gate —
	// UpdateTransform runs before Collect, so previous-frame WasInstanced alone left thousands on full path).
	// AlwaysRender = wiki/shop RT preview — must keep Transform so SetRotation spins the stone.
	// SPAWN sky-fall needs Transform every frame (root motion).
	if (!RenderProfileBypassGameOptimizations()
		&& !IsAlwaysRender()
		&& IsStone()
		&& !IsDead()
		&& !m_GraphicThingInstance.IsSpawnMotion()
		&& !m_bMetinNeedXform
		&& m_bMetinStaticXformReady)
	{
		// ENABLE_FIX_EFFECT_MOVEMENT only updates attaching FX inside INSTANCEBASE_Transform.
		// Static stones skip that path — without this, smoke/aura stay on the pre-Deform
		// matrix (often invisible) while hit FX (world-space) still show on damage.
		// Queue stones always need it; idle stones need it whenever FX are shown.
		if (GetEffectStatus() || m_GraphicThingInstance.GetQueueElement() == 1)
			m_GraphicThingInstance.UpdateAttachingInstances();
		return false;
	}
#endif

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Idle shared-pose followers: world matrix unchanged — skip Transform×N.
	// Enemies only — PC Transform must always run (mount sync + attach + Motion).
	if (!RenderProfileBypassGameOptimizations()
		&& !IsAlwaysRender()
		&& !IsPC()
		&& !IsMountingHorse()
		&& (IsEnemy() && !IsStone())
#if !defined(ENABLE_SKINNED_INSTANCED_ENEMIES) || !ENABLE_SKINNED_INSTANCED_ENEMIES
		&& false
#endif
		&& !IsDead() && IsWaiting()
		&& !IsWalking() && !IsAttacking()
		&& !m_GraphicThingInstance.IsUsingMovingSkill()
		&& CMobSkinnedInstancedRenderer::Instance().IsActive()
		&& CMobSkinnedInstancedRenderer::Instance().WasInstanced(GetVirtualID()))
	{
		bool bSharedFollower = false;
		CActorInstance& rkActor = m_GraphicThingInstance;
		const DWORD lodCount = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (pMI && pMI->IsSkipSharedPoseDeform())
			{
				bSharedFollower = true;
				break;
			}
		}
		if (bSharedFollower)
			return false;
	}
#endif

#if defined(MOB_CROWD_ANI_THRESHOLD)
	// Crowd idle Transform stride — Low Extreme far only. High keeps every-frame Transform.
	if (!RenderProfileBypassGameOptimizations()
		&& !__IsMainInstance()
		&& !IsAlwaysRender()
		&& !IsStone()
		&& !IsMountingHorse()
		&& !IsDead() && IsWaiting()
		&& !IsWalking() && !IsAttacking()
		&& !m_GraphicThingInstance.IsUsingMovingSkill()
		&& !m_GraphicThingInstance.IsMovement()
		&& !IsPushing()
		&& IsPC() && !IsPoly()
		&& InstanceBase_IsGfxLowPreset()
		&& InstanceBase_GetAliveCached() >= (unsigned)PC_CROWD_EXTREME_ALIVE)
	{
		const float fDist = InstanceBase_GetDistanceToMain(*this);
#ifndef PC_POSE_LOD_FAR_DIST
#define PC_POSE_LOD_FAR_DIST 3200.0f
#endif
		if (fDist >= PC_POSE_LOD_FAR_DIST)
		{
			const DWORD frame = InstanceBase_CrowdFrame();
			if (((frame + GetVirtualID()) & 1u) != 0)
				return false;
		}
	}
#endif

#ifdef ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
	// Behind camera + not moving: world matrix/FX already settled — skip Transform×N.
	if (!RenderProfileBypassGameOptimizations()
		&& !__IsMainInstance()
		&& !IsAlwaysRender()
		&& !IsWalking()
		&& !IsAttacking()
		&& !m_GraphicThingInstance.IsUsingMovingSkill()
		&& !m_GraphicThingInstance.IsMovement()
		&& !IsPushing()
		&& InstanceBase_IsWellBehindCamera(*this))
	{
		return false;
	}
#endif

	if (__IsSyncing())
	{
		//OnSyncing();
	}
	else
	{
		if (IsWalking() || m_GraphicThingInstance.IsUsingMovingSkill())
		{
			const Vector3& c_rv3Movment=m_GraphicThingInstance.GetMovementVectorRef();

			float len=(c_rv3Movment.x*c_rv3Movment.x)+(c_rv3Movment.y*c_rv3Movment.y);
			if (len>1.0f)
				OnMoving();
			else
				OnWaiting();
		}
	}

	// Remote idle foot PC/pet/buffi: refresh attach bone matrices on an interval (updC cut).
	// Mounted: NEVER throttle — hair/sash attach must track head every frame (walk→WAIT).
	// Main + moving/attack always every frame — never starve new mount/buff FX.
	{
		DWORD attachMs = 0;
		if (!__IsMainInstance()
			&& !IsAlwaysRender()
			&& !IsDead()
			&& !IsMountingHorse()
			&& IsWaiting()
			&& !IsWalking()
			&& !IsAttacking()
			&& !m_GraphicThingInstance.IsMovement()
			&& !m_GraphicThingInstance.IsUsingMovingSkill()
			&& ((IsPC() && !IsPoly())
				|| IsPet()
#ifdef __BUFFI_SUPPORT__
				|| IsBuffi()
#endif
				))
		{
			const float fDist = InstanceBase_GetDistanceToMain(*this);
#ifndef PC_POSE_LOD_FULL_DIST
#define PC_POSE_LOD_FULL_DIST 900.0f
#endif
#ifndef PC_POSE_LOD_MID_DIST
#define PC_POSE_LOD_MID_DIST 1800.0f
#endif
#ifndef PC_POSE_LOD_FAR_DIST
#define PC_POSE_LOD_FAR_DIST 3200.0f
#endif
			// High: always live attach (sash/hair track). Low Extreme: soft intervals far.
			if (InstanceBase_IsGfxLowPreset()
				&& InstanceBase_GetAliveCached() >= (unsigned)PC_CROWD_EXTREME_ALIVE)
			{
				if (fDist >= PC_POSE_LOD_FAR_DIST)
					attachMs = 100;
				else if (fDist >= PC_POSE_LOD_MID_DIST)
					attachMs = 50;
			}
		}
		m_GraphicThingInstance.SetAttachingUpdateIntervalMs(attachMs);
	}

	return true;
}


void CInstanceBase::Deform()
{
	// Dead non-main: keep deform while DIE anim plays; freeze only after it ends.
	// (Old "2 frames then freeze" left corpses stuck upright until fade.)
	if (!__IsMainInstance() && IsDead() && !IsStone())
	{
		bool bDiePlaying = false;
		CGrannyLODController* pLod = m_GraphicThingInstance.GetLODControllerPointer(0);
		if (pLod && pLod->isModelInstance())
		{
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (pMI)
				bDiePlaying = pMI->IsMotionPlaying();
		}
		if (!bDiePlaying)
		{
			PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
			return;
		}
	}

	// Idle Motion-skip frame: FreezeModelClock held Granny. Skip full Deform
	// (DeformNoSkin×LOD×N here tanked FPS to ~20). Hair stays glued via
	// UpdateAttachingInstances in Transform (always on).
	// Mounted / Select intro: never skip — preview PC froze then vanished.
	if (!RenderProfileBypassGameOptimizations()
		&& !__IsMainInstance()
		&& !IsAlwaysRender()
		&& !IsStone()
		&& !IsMountingHorse()
		&& !InstanceBase_IsIntroSelectPhase()
		&& m_GraphicThingInstance.GetFreezeModelClock()
		&& IsWaiting()
		&& !IsWalking()
		&& !IsAttacking()
		&& !m_GraphicThingInstance.IsUsingMovingSkill()
		&& m_GraphicThingInstance.IsDeformUpdated())
	{
		PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
		return;
	}

#if defined(ENABLE_METIN_INSTANCED_FX) && defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW && defined(METIN_INSTANCED_SKIP_RENDER) && METIN_INSTANCED_SKIP_RENDER && defined(METIN_INSTANCED_SKIP_DEFORM) && METIN_INSTANCED_SKIP_DEFORM
	// VTF reads meshMatrices. Deform only when transform dirty (move/rot/scale).
	// AlwaysRender wiki RT stones must Deform every frame so rotation updates the mesh.
	// SPAWN sky-fall needs full skinned Deform — static NoSkin freezes the fall pose.
	if (!RenderProfileBypassGameOptimizations() && IsStone()
		&& !IsAlwaysRender()
		&& !IsDead()
		&& !m_GraphicThingInstance.IsSpawnMotion()
		&& CMetinInstancedRenderer::Instance().IsActive()
		&& CMetinInstancedRenderer::Instance().WasInstanced(GetVirtualID()))
	{
		if (!m_bMetinNeedXform && m_bMetinStaticXformReady)
		{
#ifdef ENABLE_DEBUG_OVERLAY
			if (CMetinTraceDebug::Instance().IsEnabled())
				CMetinTraceDebug::Instance().OnDeform(GetVirtualID(), "SKIP !xform dirty (reuse matrices)");
#endif
			PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
			return;
		}

#ifdef ENABLE_DEBUG_OVERLAY
		CMetinTraceCostScope _mtDef(GetVirtualID(), CMetinTraceDebug::COST_CPU_DEFORM);
		if (CMetinTraceDebug::Instance().IsEnabled())
		{
#if defined(METIN_INSTANCED_FAST_DEFORM) && METIN_INSTANCED_FAST_DEFORM
			CMetinTraceDebug::Instance().OnDeform(GetVirtualID(), "DeformNoSkinStatic (WasInstanced)");
#else
			CMetinTraceDebug::Instance().OnDeform(GetVirtualID(), "DeformNoSkin (WasInstanced)");
#endif
		}
#endif
#if defined(METIN_INSTANCED_FAST_DEFORM) && METIN_INSTANCED_FAST_DEFORM
		m_GraphicThingInstance.DeformNoSkinStatic();
#else
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		if (CPerfSystem::Instance().IsInitialized() && CPerfSystem::Instance().WantMetinFastPath())
			m_GraphicThingInstance.DeformNoSkinStatic();
		else
#endif
		m_GraphicThingInstance.DeformNoSkin();
#endif
		m_bMetinNeedXform = false;
		m_bMetinStaticXformReady = true;
		// Bones just refreshed — snap attaching aura/smoke to the grounded pose now
		// (Transform early-out would otherwise keep using the pre-Deform matrix).
		if (GetEffectStatus() || m_GraphicThingInstance.GetQueueElement() == 1)
			m_GraphicThingInstance.UpdateAttachingInstances();
		{
			static DWORD s_dwVisDef = 0;
			if (s_dwVisDef < 5)
			{
				++s_dwVisDef;
				MetinVisDiag::LogStoneSnapshot(GetVirtualID(), "DEFORM_AFTER");
			}
		}
		return;
	}
#endif

#if !defined(ENABLE_PC_CROWD_GEAR_LOD) || !ENABLE_PC_CROWD_GEAR_LOD
	// Gear LOD OFF — clear sticky skips. When ON, ApplyPcCrowdGearLod owns flags.
	if (IsPC())
	{
		if (m_GraphicThingInstance.GetSkipAttachParts())
			m_GraphicThingInstance.SetSkipAttachParts(false);
		if (m_GraphicThingInstance.GetSkipCrowdHeavyParts())
			m_GraphicThingInstance.SetSkipCrowdHeavyParts(false);
		if (m_GraphicThingInstance.GetSkipPrimaryModelRender())
			m_GraphicThingInstance.SetSkipPrimaryModelRender(false);
	}
#else
	if (IsPC() && m_GraphicThingInstance.GetSkipPrimaryModelRender())
		m_GraphicThingInstance.SetSkipPrimaryModelRender(false);
#endif

	// Frustum Hide() must NOT freeze enemy/PC deform at screen edge (isShow flicker
	// → stale VS_INST bones). Comfortably outside frustum (pad) may skip; near-edge
	// remote PCs still keep deform via !IsWellBehindCamera.
	const bool bOffCameraComfort = InstanceBase_IsWellBehindCamera(*this)
		|| InstanceBase_IsPetOffCameraForDeform(*this);
#ifndef PC_ENTER_VIEW_DEFORM_PER_FRAME
#define PC_ENTER_VIEW_DEFORM_PER_FRAME 20
#endif
	// Amortize behind→visible resume: ~200 remotes flipping in one pan used to
	// spike Deform the same frame. Cap resumes; leftover stay on last pose 1–N frames.
	{
		static DWORD s_enterViewFrameMs = 0;
		static unsigned s_enterViewLeft = 0;
		const DWORD vid = GetVirtualID();
		const DWORD nowMs = ELTimer_GetFrameMSec();
		if (s_enterViewFrameMs != nowMs)
		{
			s_enterViewFrameMs = nowMs;
			s_enterViewLeft = (unsigned)PC_ENTER_VIEW_DEFORM_PER_FRAME;
			// Safety: set must not outgrow plaza (DeleteInstance prunes; warp storms).
			if (s_wasBehindVIDs.size() > 4096u)
				s_wasBehindVIDs.clear();
		}
		if (IsPC() && !IsPoly() && !__IsMainInstance() && !IsAlwaysRender() && vid != 0)
		{
			if (bOffCameraComfort)
				s_wasBehindVIDs.insert(vid);
			else if (s_wasBehindVIDs.find(vid) != s_wasBehindVIDs.end())
			{
				if (s_enterViewLeft == 0
					&& m_GraphicThingInstance.IsDeformUpdated()
					&& !m_GraphicThingInstance.IsSpawnMotion())
				{
					PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
					return;
				}
				if (s_enterViewLeft > 0)
					--s_enterViewLeft;
				s_wasBehindVIDs.erase(vid);
			}
		}
	}
	const bool bCombatKeepDeform =
		(IsEnemy() && !IsPC() && !IsStone())
		|| ((IsPC() && !IsPoly()) && !bOffCameraComfort);
	if ((!__CanRender() && !bCombatKeepDeform)
		|| (!__IsMainInstance() && !IsAlwaysRender()
			&& m_GraphicThingInstance.IsDeformUpdated()
			&& !m_GraphicThingInstance.IsSpawnMotion()
			&& bOffCameraComfort))
	{
#ifdef ENABLE_DEBUG_OVERLAY
		if (CMetinTraceDebug::Instance().IsEnabled() && IsStone())
			CMetinTraceDebug::Instance().OnDeform(GetVirtualID(), "SKIP !__CanRender");
#endif
		PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
#ifdef ENABLE_OVERLOAD_PROTECTION
		OVERLOAD_PROTECT.OnSkippedDeform();
#endif
		return;
	}

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#if !defined(ENABLE_SKINNED_INSTANCED_ENEMIES) || !ENABLE_SKINNED_INSTANCED_ENEMIES
	// Clear sticky SkipCS only when enemy VS_INST is OFF (leftover from explode-fix).
	// When ENEMIES=1, PreMark/Flush own SkipMeshDeformCS — clearing here forced full CS
	// every frame and killed the metin-like batch win for wolf packs.
	if (IsEnemy() && !IsPC() && !IsStone())
	{
		CActorInstance& rkClr = m_GraphicThingInstance;
		const DWORD lodClr = rkClr.GetLODControllerCount();
		for (DWORD i = 0; i < lodClr; ++i)
		{
			CGrannyLODController* pLod = rkClr.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
			pMI->SetSkipSharedPoseDeform(false);
#ifdef ENABLE_MESH_DEFORM_CS
			pMI->SetSkipMeshDeformCS(false);
#endif
		}
	}
#endif
#if !defined(ENABLE_SKINNED_INSTANCED_PETS) || !ENABLE_SKINNED_INSTANCED_PETS
	// Pets off VS_INST — purge sticky SkipCS left from older phoenix packs.
	if (!IsPC() && !IsStone()
		&& (IsPet()
#ifdef ENABLE_NEW_PET_SYSTEM
			|| IsNewPet()
#endif
			|| (GetRace() >= 34001 && GetRace() <= 34099)))
	{
		CActorInstance& rkClr = m_GraphicThingInstance;
		const DWORD lodClr = rkClr.GetLODControllerCount();
		for (DWORD i = 0; i < lodClr; ++i)
		{
			CGrannyLODController* pLod = rkClr.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
			pMI->SetSkipSharedPoseDeform(false);
			pMI->SetSharedPoseDonor(nullptr);
#ifdef ENABLE_MESH_DEFORM_CS
			pMI->SetSkipMeshDeformCS(false);
#endif
		}
	}
#endif
#endif

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// ALWAYS purge SkipSharedPose on enemy/PC/pet — shared pose froze packs mid-stride
	// and left TextTail-only when SkipCS + no Flush. GPU WAIT bone share stays in Flush only.
	if (!IsStone())
	{
		CActorInstance& rkClr = m_GraphicThingInstance;
		const DWORD lodClr = rkClr.GetLODControllerCount();
		for (DWORD i = 0; i < lodClr; ++i)
		{
			CGrannyLODController* pLod = rkClr.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (pMI && pMI->IsSkipSharedPoseDeform())
			{
				pMI->SetSkipSharedPoseDeform(false);
				pMI->SetSharedPoseDonor(nullptr);
			}
		}
	}
#endif

	// Low only: throttle/skip deform for distant non-PC (freeze last pose). Stones keep full DeformNoSkin.
	// NEVER skip before first real deform / SPAWN — distance skip + Updated flag was
	// rendering bind-pose/garbage bones (tree explode at metin spawn range).
	// AlwaysRender = wiki/shop RT at world origin — distance-to-main is "infinite" and
	// used to freeze mob portraits (no spin/anim) while metins still rotated (!IsStone).
	if (!RenderProfileBypassGameOptimizations()
		&& CPythonSystem::Instance().GetRenderPreset() == 1
		&& !__IsMainInstance()
		&& !IsAlwaysRender()
		&& !IsPC()
		&& !IsStone())
	{
		const bool bNeedFirstPose = !m_GraphicThingInstance.IsDeformUpdated();
		const bool bSpawning = m_GraphicThingInstance.IsSpawnMotion() ? true : false;
		if (!bNeedFirstPose && !bSpawning)
		{
			const float fDist = InstanceBase_GetDistanceToMain(*this);
			if (fDist > 12000.0f)
			{
				PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
				return;
			}
			if (fDist > 6500.0f)
			{
				const DWORD frame = InstanceBase_CrowdFrame();
				const DWORD phase = (DWORD)(((size_t)this >> 4) & 0x3u);
				if (((frame + phase) & 1u) != 0)
				{
					PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
					return;
				}
			}
		}
	}

#if defined(MOB_CROWD_ANI_THRESHOLD)
	// With enemy VS_INST, never stagger-skip enemy deform — far/edge packs looked
	// frozen when leaving the view (stale bone palettes in the batch).
#if !defined(ENABLE_SKINNED_INSTANCED_ENEMIES) || !ENABLE_SKINNED_INSTANCED_ENEMIES
	if (!RenderProfileBypassGameOptimizations()
		&& !__IsMainInstance()
		&& !IsAlwaysRender()
		&& IsEnemy() && !IsPC() && !IsStone() && !IsDead()
		&& InstanceBase_GetAliveCached() >= (unsigned)MOB_CROWD_ANI_THRESHOLD)
	{
		const bool bNeedFirstPose = !m_GraphicThingInstance.IsDeformUpdated();
		const bool bSpawning = m_GraphicThingInstance.IsSpawnMotion() ? true : false;
		const bool bLocomoting = IsWalking()
			|| m_GraphicThingInstance.IsMovement()
			|| m_GraphicThingInstance.IsUsingMovingSkill();
		if (!bNeedFirstPose && !bSpawning && !bLocomoting)
		{
			const float fDist = InstanceBase_GetDistanceToMain(*this);
			if (fDist > MOB_CROWD_ATK_MOTION_NEAR_DIST)
			{
				const DWORD frame = InstanceBase_CrowdFrame();
				const DWORD phase = (DWORD)(GetVirtualID() & 0x3u);
				if (((frame + phase) & 1u) != 0)
				{
					PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
					return;
				}
			}
		}
	}
#endif
#endif

	// Crowd: idle non-main PCs — distance pose freeze (works WITH PC VS_INST).
	// Skip AlwaysRender (costume/wiki RT previews at world origin look "infinitely far").
#if defined(MOB_CROWD_ANI_THRESHOLD)
	if (!RenderProfileBypassGameOptimizations()
		&& !__IsMainInstance()
		&& !IsAlwaysRender()
		&& IsPC() && !IsPoly() && !IsDead())
	{
		const unsigned alive = InstanceBase_GetAliveCached();
		if (alive >= (unsigned)MOB_CROWD_ANI_THRESHOLD)
		{
#if defined(ENABLE_PC_CROWD_GEAR_LOD) && ENABLE_PC_CROWD_GEAR_LOD
			InstanceBase_ApplyPcCrowdGearLod(*this);
#endif
			// Never stagger PC deform while walking/attacking — looked like 2 FPS "replay".
			// Gear LOD (sash) still applied above; Motion/Deform stay full-rate.
		}
#if defined(ENABLE_PC_CROWD_GEAR_LOD) && ENABLE_PC_CROWD_GEAR_LOD
		else
		{
			InstanceBase_ApplyPcCrowdGearLod(*this);
		}
#endif
	}
#if defined(ENABLE_PC_CROWD_GEAR_LOD) && ENABLE_PC_CROWD_GEAR_LOD
	else if (!__IsMainInstance() && IsPC() && !IsPoly())
	{
		InstanceBase_ApplyPcCrowdGearLod(*this);
	}
#endif
#endif

#ifdef ENABLE_OVERLOAD_PROTECTION
	// AlwaysRender = costume/wiki/shop RT previews parked at world origin (0,0,0).
	// Distance-to-main is "infinite" so AllowDeform would freeze them on the first pose.
	// Select intro: never distance-skip Deform (stale main / no main → shard explode clump).
	if (!IsAlwaysRender() && !InstanceBase_IsIntroSelectPhase())
	{
		const float fDist = InstanceBase_GetDistanceToMain(*this);
		// First pose / SPAWN: always deform (distance cull caused explode at metin range).
		const bool bNeedFirstPose = !m_GraphicThingInstance.IsDeformUpdated();
		const bool bSpawning = m_GraphicThingInstance.IsSpawnMotion() ? true : false;
		if (!(bNeedFirstPose || bSpawning)
			&& !OVERLOAD_PROTECT.AllowDeform(fDist, __IsMainInstance(), IsPC(), IsEnemy(), IsStone(), true))
		{
			PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_SKIPPED, 1);
			OVERLOAD_PROTECT.OnSkippedDeform();
			// Still deform mount — SkipCS horses need live Granny pose every frame
			// (rider early-out used to leave horses stale → VS_INST shards).
			{
				PROFILE_SCOPE(PROF_DEFORM_HORSE);
				m_kHorse.Deform();
				PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_HORSE, 1);
			}
			return;
		}
		OVERLOAD_PROTECT.OnVisibleEntity();
	}
#endif

	++ms_dwDeformCounter;

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	if (IsEnemy() && !IsPC() && !IsStone())
	{
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
		// VS_INST groups (>=2): Skip CS. Solo enemies: CS (+ optional mega-buffer).
		ApplySkinnedInstDeformSkip();
#else
		// Enemy VS_INST OFF — purge every sticky flag so solo CS always draws.
		CActorInstance& rkActor = m_GraphicThingInstance;
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		rkActor.SetMeshDeformBatchAllowed(false);
#endif
		const DWORD lodCount = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
			pMI->SetSkipSharedPoseDeform(false);
			pMI->SetSharedPoseDonor(nullptr);
#ifdef ENABLE_MESH_DEFORM_CS
			if (pMI->IsSkipMeshDeformCS())
				pMI->SetSkipMeshDeformCS(false);
			if (pMI->IsSkipDeformMeshRender())
				pMI->SetSkipDeformMeshRender(false);
#endif
		}
#endif
	}
	else
	{
		// Select intro: NEVER VS_INST SkipCS (ForceDispatch + sticky SkipCS = vanish/2FPS).
		// Clear sticky flags only — no Show()/MarkPoseDirty spam (shard-explode clump).
		if (InstanceBase_IsIntroSelectPhase() && IsPC() && !IsPoly())
		{
			CActorInstance& rkActor = m_GraphicThingInstance;
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			rkActor.SetMeshDeformBatchAllowed(false);
#endif
			const DWORD lodCount = rkActor.GetLODControllerCount();
			for (DWORD i = 0; i < lodCount; ++i)
			{
				CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI)
					continue;
				if (pMI->IsSkipSharedPoseDeform())
				{
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
				}
#ifdef ENABLE_MESH_DEFORM_CS
				if (pMI->IsSkipMeshDeformCS())
					pMI->SetSkipMeshDeformCS(false);
				pMI->SetMeshDeformBatchAllowed(false);
				if (pMI->IsSkipDeformMeshRender())
					pMI->SetSkipDeformMeshRender(false);
				if (pMI->IsSkipRigidMeshRender())
					pMI->SetSkipRigidMeshRender(false);
#endif
			}
		}
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
		else
			ApplySkinnedInstDeformSkip();
#else
		else
		{
			CActorInstance& rkActor = m_GraphicThingInstance;
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			rkActor.SetMeshDeformBatchAllowed(false);
#endif
			const DWORD lodCount = rkActor.GetLODControllerCount();
			for (DWORD i = 0; i < lodCount; ++i)
			{
				CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI)
					continue;
				pMI->SetSkipSharedPoseDeform(false);
				pMI->SetSharedPoseDonor(nullptr);
#ifdef ENABLE_MESH_DEFORM_CS
				if (pMI->IsSkipMeshDeformCS())
					pMI->SetSkipMeshDeformCS(false);
				if (pMI->IsSkipDeformMeshRender())
					pMI->SetSkipDeformMeshRender(false);
#endif
			}
		}
#endif
	}
#else
	// VS_INST fully OFF (serverfiles_main_dx11 path): purge sticky SkipCS so solo
	// CS / BeginMeshSkinned never samples an empty UAV (transparent + shadow jitter).
	{
		CActorInstance& rkActor = m_GraphicThingInstance;
		const DWORD lodCount = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
			pMI->SetSkipSharedPoseDeform(false);
#ifdef ENABLE_MESH_DEFORM_CS
			if (pMI->IsSkipMeshDeformCS())
				pMI->SetSkipMeshDeformCS(false);
#endif
		}
	}
#endif

#ifdef ENABLE_DEBUG_OVERLAY
	CMetinTraceCostScope _mtDefFull(IsStone() ? GetVirtualID() : 0, CMetinTraceDebug::COST_CPU_DEFORM);
	CPlayerTraceCostScope _pcDef(IsPC() && !IsPoly(), CPlayerTraceDebug::COST_CPU_DEFORM);
	if (CMetinTraceDebug::Instance().IsEnabled() && IsStone())
		CMetinTraceDebug::Instance().OnDeform(GetVirtualID(), "FULL INSTANCEBASE_Deform (+horse)");
#endif
#ifdef ENABLE_DEBUG_OVERLAY
	if (CMobTraceDebug::Instance().IsEnabled() && IsEnemy() && !IsPC() && !IsStone())
		CMobTraceDebug::Instance().OnDeform(GetVirtualID(), "INSTANCEBASE_Deform (enemy batch path)");
#endif
#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG
	if (IsEnemy() && !IsPC() && !IsStone())
		MobVisDiag::OnEnemyDeform(this, "DEFORM_PRE");
#endif

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	{
		bool bBatch = false;
#if defined(MESH_DEFORM_BATCH_ENEMY_ONLY) && MESH_DEFORM_BATCH_ENEMY_ONLY
		// Bosses/kings stay on solo CS — mega meshes + scale corrupt batched bone slots.
		bBatch = IsEnemy() && !IsPC() && !IsStone() && !IsDead() && !IsBoss();
#endif
#if defined(MESH_DEFORM_BATCH_ALLOW_PC_BODY) && MESH_DEFORM_BATCH_ALLOW_PC_BODY
		// Independent of ENEMY_ONLY — PC PART_MAIN leftovers share CS deform.
		if (!bBatch && IsPC() && !IsPoly() && !IsDead())
		{
#ifndef MESH_DEFORM_BATCH_PC_ALIVE_MIN
#define MESH_DEFORM_BATCH_PC_ALIVE_MIN 80
#endif
			const unsigned alive = CPythonCharacterManager::Instance().GetAliveEntityCount();
			if (alive >= (unsigned)MESH_DEFORM_BATCH_PC_ALIVE_MIN)
				bBatch = true;
		}
#endif
		// npc_pet (Fire Phoenix 34001…) — CS-batch when not VS_INST SkipCS.
		// Skip during map-transition grace: atlas warp into dense packs corrupted
		// batched bone slots → exploded wings until leave/re-enter.
		if (!bBatch && !IsPC() && !IsStone() && !IsDead()
			&& (IsPet()
#ifdef ENABLE_NEW_PET_SYSTEM
				|| IsNewPet()
#endif
				|| (GetRace() >= 34001 && GetRace() <= 34099))
			&& !CPythonApplication::Instance().IsInMapTransitionGracePeriod())
			bBatch = true;
#if defined(ENABLE_MOUNT_MESH_DEFORM_BATCH) && ENABLE_MOUNT_MESH_DEFORM_BATCH
		if (!bBatch && IsMount() && !IsPC() && !IsDead())
			bBatch = true;
#endif
		// Select intro: never MeshDeform batch / SkipCS — solo CS every frame.
		if (InstanceBase_IsIntroSelectPhase() && IsPC() && !IsPoly())
			bBatch = false;
		// Do NOT wipe Allowed when some lod is SkipCS — SetMeshDeformBatchAllowed
		// already gates per lod0 && !SkipCS. Old break cleared PC/pet mega-batch
		// whenever VS_INST marked body → F9 batch=0 / single≈267.
		m_GraphicThingInstance.SetMeshDeformBatchAllowed(bBatch);
	}
#endif

	// Select intro: flags already cleared above — no ForceDispatch spam (was ~2 FPS).

#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
	// WAIT remote foot PC / WAIT horse: enable atlas hint on PART_MAIN only.
	{
		auto clearAtlasOnActor = [](CActorInstance& rkActor)
		{
			const DWORD lodN = rkActor.GetLODControllerCount();
			for (DWORD li = 0; li < lodN; ++li)
			{
				CGrannyLODController* pLod = rkActor.GetLODControllerPointer(li);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (pMI)
					pMI->ClearWaitCycleAtlasHint();
			}
		};
		auto setAtlasOnMain = [](CActorInstance& rkActor, bool isMount)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(0);
			if (!pLod || !pLod->isModelInstance())
				return;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI || pMI->IsEmpty() || !pMI->GetModel())
				return;
			const DWORD motKey = rkActor.GetCurrentMotionKey();
			float cycleLen = rkActor.GetMotionDurationPublic(motKey);
			if (cycleLen < 0.05f)
				cycleLen = 1.0f;
			pMI->SetWaitCycleAtlasHint(
				reinterpret_cast<uintptr_t>(pMI->GetModel()),
				(uint32_t)motKey,
				cycleLen,
				isMount);
		};

		clearAtlasOnActor(m_GraphicThingInstance);
		if (m_kHorse.m_pkActor)
			clearAtlasOnActor(*m_kHorse.m_pkActor);

		const bool bAtlasOk =
			!RenderProfileBypassGameOptimizations()
			&& !__IsMainInstance()
			&& !IsAlwaysRender()
			&& !InstanceBase_IsIntroSelectPhase()
			&& !IsDead()
			&& IsWaiting()
			&& !IsWalking() && !IsAttacking()
			&& !m_GraphicThingInstance.IsUsingMovingSkill()
			&& !m_GraphicThingInstance.IsMovement()
			&& m_kQue_kCmdNew.empty()
			&& InstanceBase_GetAliveCached() >= (unsigned)MOB_CROWD_ANI_THRESHOLD;

		if (bAtlasOk && IsPC() && !IsPoly() && !IsMountingHorse())
			setAtlasOnMain(m_GraphicThingInstance, false);
		if (bAtlasOk && IsMountingHorse() && m_kHorse.m_pkActor
			&& m_kHorse.m_pkActor->IsWaiting())
			setAtlasOnMain(*m_kHorse.m_pkActor, true);
	}
#endif

	// WAIT SkipCS deform-stride REMOVED — Motion every frame + Deform every 5–10
	// frames left bones stale then snap (PC/mount WAIT trepidație). SkipCS still
	// skips mesh CS; UpdateWorldPose must run every frame with the motion clock.

	// Horse BEFORE rider — MAIN is parented to "saddle". Rider UpdateWorldPose
	// reads the horse bone matrix; deforming the rider first used a stale/bind
	// saddle and left the PC in a sunk T-pose with an exploded sash.
	{
		PROFILE_SCOPE(PROF_DEFORM_HORSE);
		m_kHorse.Deform();
		PROFILE_COUNTER_ADD(PROF_COUNTER_DEFORM_HORSE, 1);
	}

	m_GraphicThingInstance.INSTANCEBASE_Deform();

#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG
	if (IsEnemy() && !IsPC() && !IsStone())
		MobVisDiag::OnEnemyDeform(this, "DEFORM_POST");
#endif
}

void CInstanceBase::RenderTrace()
{
	if (!__CanRender())
		return;

	m_GraphicThingInstance.RenderTrace();
}




void CInstanceBase::Render()
{
	// 2004.07.17.levites.isShow�� ViewFrustumCheck�� ����
	if (!__CanRender() || (!__IsMainInstance() && !IsAlwaysRender() && InstanceBase_IsWellBehindCamera(*this)))
	{
#ifdef ENABLE_OVERLOAD_PROTECTION
		OVERLOAD_PROTECT.OnSkippedRender();
#endif
		APPEAR_ON_SKIP(*this, (m_bCanRenderCached ? 2 : 1));
		return;
	}

#ifdef ENABLE_OVERLOAD_PROTECTION
	// AlwaysRender = costume/wiki RT at world origin — AllowRender distance cull
	// would skip the mesh while CRenderTarget still draws attaching effects → "effects only".
	// Select intro: never distance-skip Render (same stale-main path as Deform explode).
	if (!IsAlwaysRender() && !InstanceBase_IsIntroSelectPhase())
	{
		const float fDist = InstanceBase_GetDistanceToMain(*this);
		if (!OVERLOAD_PROTECT.AllowRender(fDist, __IsMainInstance(), IsPC(), IsEnemy(), IsStone(), true))
		{
			OVERLOAD_PROTECT.OnSkippedRender();
			return;
		}
		// Never drop PC / enemy / stone meshes — TryConsumeDrawCalls was hiding mobs
		// while texttails stayed (names floating with no model) on packed maps.
		if (!IsPC() && !IsEnemy() && !IsStone())
		{
			if (!OVERLOAD_PROTECT.TryConsumeDrawCalls(3))
			{
				OVERLOAD_PROTECT.OnSkippedRender();
				OVERLOAD_PROTECT.OnDrawCallsSaved(3);
				return;
			}
		}
	}
#endif

#ifdef ENABLE_DEBUG_OVERLAY
	EOverlayDrawCategory overlayCat = OVERLAY_DRAW_CHARS_NPC;
	if (IsPC())
		overlayCat = OVERLAY_DRAW_CHARS_PC;
	else if (IsEnemy() || IsStone())
		overlayCat = OVERLAY_DRAW_CHARS_MOB;
	CDebugOverlayDrawCategoryScope overlayDrawScope(overlayCat);
#endif

	++ms_dwRenderCounter;
	PROFILE_COUNTER_ADD(PROF_COUNTER_CHARS_RENDERED, 1);
	PROFILE_COUNTER_ADD(PROF_COUNTER_MODELS_RENDERED, 1);

#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG
	if (IsEnemy() && !IsPC() && !IsStone())
		MobVisDiag::OnEnemyRender(this, "RENDER");
#endif

#if defined(ENABLE_PC_CROWD_GEAR_LOD) && ENABLE_PC_CROWD_GEAR_LOD
	if (!__IsMainInstance() && IsPC() && !IsPoly())
		InstanceBase_ApplyPcCrowdGearLod(*this);
#endif

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
	if (IsEnemy() || IsStone())
	{
		static DWORD s_dwMobLogWindow = 0;
		static int s_nMobLogCount = 0;
		const DWORD dwNow = ELTimer_GetMSec();
		if (dwNow - s_dwMobLogWindow >= 2000)
		{
			s_dwMobLogWindow = dwNow;
			s_nMobLogCount = 0;
		}
		if (s_nMobLogCount < 6)
		{
			PipelineDebugCheckpointEx("mob_Render",
				"vnum=%u VID=%u race=%u",
				GetVirtualNumber(), GetVirtualID(), GetRace());
			++s_nMobLogCount;
		}
	}
#endif

	// Specular (DDS alpha = spec mask): PC / NPC / shop / mount / pet.
	// ForceDiffuse: enemies + bosses + metin stones only (no chrome on fur/ore).
	const bool bMobNoSpec = ((IsEnemy() || IsStone() || IsBoss()) && !IsPC());
	const bool bAllowSpec =
		(IsPC() && !IsPoly())
		|| IsNPC()
		|| IsMount()
#ifdef ENABLE_NEW_PET_SYSTEM
		|| IsPet()
		|| IsNewPet()
#endif
#ifdef ENABLE_GRAPHIC_ON_OFF
		|| IsShop()
#endif
		|| ((GetRace() >= 34001u && GetRace() <= 34099u) && !IsEnemy() && !IsStone());
	const bool bKeepMatForce = CGrannyMaterial::IsForceDiffuseOnly();
	const bool bKeepShaderForce = SHADERMANAGER.IsMobForceDiffuseOnly();
	if (bMobNoSpec)
	{
		CGrannyMaterial::SetForceDiffuseOnly(true);
		SHADERMANAGER.SetShaderResource(6, NULL);
		SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetSpecularTune(0.0f, -1.0f); // w < 0 → flat fur, no cascade crush
		SHADERMANAGER.SetSpecularScrollOffset(0.0f, 0.0f);
		SHADERMANAGER.SetSpecularPower(0.0f);
		SHADERMANAGER.CommitChanges();
	}
	else if (bAllowSpec)
	{
		// Mob/pet packs leave ForceDiffuse sticky — clear so sphere + alpha mask work.
		CGrannyMaterial::SetForceDiffuseOnly(false);
		SHADERMANAGER.SetMobForceDiffuseOnly(false);
	}

	m_kHorse.Render();
	// Horse/VS_INST can re-poison ForceDiffuse+b9 — Lock immediately before body
	// leftovers (sash/weapon) so sphere chrome matches select.
	if (bAllowSpec)
	{
		CGrannyMaterial::SetForceDiffuseOnly(false);
		SHADERMANAGER.SetMobForceDiffuseOnly(false);
		SHADERMANAGER.LockPcMeshSpecular();
	}
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// SkipCS without VS_INST Flush → TextTail-only / spike solo. Clear undrawn
	// for enemies, PCs, pets, and mounts (collab GPUs kept stale CS after miss).
	{
		CMobSkinnedInstancedRenderer* pMob = nullptr;
		CPlayerSkinnedInstancedRenderer* pPlayer = nullptr;
		if (IsEnemy() && !IsPC() && !IsStone()
			&& CMobSkinnedInstancedRenderer::Instance().IsActive())
			pMob = &CMobSkinnedInstancedRenderer::Instance();
		else if (((IsPC() && !IsPoly()) || IsPet() || IsMount())
			&& CPlayerSkinnedInstancedRenderer::Instance().IsActive())
			pPlayer = &CPlayerSkinnedInstancedRenderer::Instance();

		if (pMob || pPlayer)
		{
			CActorInstance& rkA = m_GraphicThingInstance;
#if defined(ENABLE_MESH_DEFORM_CS) && defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			if (pPlayer && InstanceBase_IsIntroSelectPhase())
				rkA.SetMeshDeformBatchAllowed(false);
#endif
			const DWORD lodN = rkA.GetLODControllerCount();
			for (DWORD li = 0; li < lodN; ++li)
			{
				CGrannyLODController* pLod = rkA.GetLODControllerPointer(li);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI || pMI->IsEmpty())
					continue;
				if (pMob && pMob->WasModelInstanced(pMI))
					continue;
				if (pPlayer && pPlayer->WasModelInstanced(pMI))
					continue;
#ifdef ENABLE_MESH_DEFORM_CS
				if (pMI->IsSkipMeshDeformCS())
					pMI->SetSkipMeshDeformCS(false);
				if (pPlayer && InstanceBase_IsIntroSelectPhase())
					pMI->SetMeshDeformBatchAllowed(false);
				if (pMI->IsSkipDeformMeshRender())
					pMI->SetSkipDeformMeshRender(false);
				if (pMI->IsSkipRigidMeshRender())
					pMI->SetSkipRigidMeshRender(false);
#endif
				if (pMI->IsSkipSharedPoseDeform())
				{
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
				}
			}
		}
	}
#endif
	m_GraphicThingInstance.Render();
	APPEAR_ON_DRAW(*this);

	// Do NOT restore sticky ForceDiffuse after PC. Re-arming the kill-switch
	// made sword/sash chrome strobe when the next draw inherited b9/PerObject
	// mid-frame; pets/mobs set ForceDiffuse themselves when they render.
	(void)bKeepMatForce;
	(void)bKeepShaderForce;

	if (bMobNoSpec)
	{
		// Keep ForceDiffuseOnly CB until after Restore — then hard-clear for PC/armor.
		CGrannyMaterial::SetForceDiffuseOnly(false);
		SHADERMANAGER.SetShaderResource(6, NULL);
		SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetSpecularTune(0.0f, 0.0f);
		SHADERMANAGER.SetSpecularPower(0.0f);
		SHADERMANAGER.CommitChanges();
	}
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	RenderWeaponSticker();
	RenderBodySticker();
	RenderHairSticker();
#endif

	if (CActorInstance::IsDirLine())
	{
		if (NEW_GetDstPixelPositionRef().x != 0.0f)
		{
			static CScreen s_kScreen;

			STATEMANAGER.SavePipelineState(PSTATE_DEPTHENABLE, FALSE);
			STATEMANAGER.SetFogEnabled(false);
			STATEMANAGER.SetLightingEnabled(false);

			TPixelPosition px;
			m_GraphicThingInstance.GetPixelPosition(&px);
			Vector3 kD3DVt3Cur(px.x, px.y, px.z);
			//Vector3 kD3DVt3Cur(NEW_GetSrcPixelPositionRef().x, -NEW_GetSrcPixelPositionRef().y, NEW_GetSrcPixelPositionRef().z);
			Vector3 kD3DVt3Dest(NEW_GetDstPixelPositionRef().x, -NEW_GetDstPixelPositionRef().y, NEW_GetDstPixelPositionRef().z);

			//printf("%s %f\n", GetNameString(), kD3DVt3Cur.y - kD3DVt3Dest.y);
			//float fdx = NEW_GetDstPixelPositionRef().x - NEW_GetSrcPixelPositionRef().x;
			//float fdy = NEW_GetDstPixelPositionRef().y - NEW_GetSrcPixelPositionRef().y;

			s_kScreen.SetDiffuseColor(0.0f, 0.0f, 1.0f);
			s_kScreen.RenderLine3d(kD3DVt3Cur.x, kD3DVt3Cur.y, px.z, kD3DVt3Dest.x, kD3DVt3Dest.y, px.z);
			STATEMANAGER.RestorePipelineState(PSTATE_DEPTHENABLE);
			STATEMANAGER.SetFogEnabled(true);
			STATEMANAGER.SetLightingEnabled(true);
		}
	}
}

void CInstanceBase::RenderToShadowMap()
{
	if (IsDoor())
		return;

	if (IsBuilding())
		return;

	// Do NOT cull shadow casters with IsWellBehindCamera.
	// Trees/mobs behind the eye still throw long shadows onto the ground you see
	// (low sun + camera pitch-down). That cull made shadows blink on/off.
	// Distance budget below already limits cost.

	// NEVER gate on __CanRender() — that includes camera ViewFrustum / isShow().
	// Shadows must stay complete when the caster is off-screen (beside the frame / zoom).
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
	if (IsAffect(AFFECT_INVISIBILITY) && !__MainCanSeeHiddenThing())
		return;
#else
	if (IsAffect(AFFECT_INVISIBILITY))
		return;
#endif

	if (!__IsExistMainInstance())
		return;

	CInstanceBase* pkInstMain=__GetMainInstancePtr();

	float fDistance=NEW_GetDistanceFromDestInstance(*pkInstMain);
	// Mega /weak packs (thousands of enemies): skip enemy shadow casters — biggest
	// Ultra CSM cost; PC/main/stone keep shadows. Does not change color mesh path.
	if (IsEnemy() && !IsPC() && !IsStone() && !__IsMainInstance())
	{
		const unsigned alive = InstanceBase_GetAliveCached();
		if (alive >= 400u)
		{
#ifdef ENABLE_OVERLOAD_PROTECTION
			OVERLOAD_PROTECT.OnSkippedShadow();
#endif
			return;
		}
		if (alive >= 200u && fDistance > 1200.0f)
		{
#ifdef ENABLE_OVERLOAD_PROTECTION
			OVERLOAD_PROTECT.OnSkippedShadow();
#endif
			return;
		}
	}
	// Near combat: keep shadows. Far swarm PC: respect Overload budget (no 15k floor).
	float shadowMaxDistance = 15000.0f;
#ifdef ENABLE_OVERLOAD_PROTECTION
	shadowMaxDistance = OVERLOAD_PROTECT.GetLimits().shadowMaxDistance;
	if (__IsMainInstance() || fDistance < 1800.0f)
	{
		if (shadowMaxDistance < 3500.0f)
			shadowMaxDistance = 3500.0f;
	}
	// Low classic cookie covers ~5600u — do not cull casters inside that ortho.
	if (Frustum::Instance().shadowType < 2 && shadowMaxDistance < 6000.0f)
		shadowMaxDistance = 6000.0f;
	if (!OVERLOAD_PROTECT.AllowShadow(fDistance, __IsMainInstance(), IsPC()))
	{
		// Overload distance can be 2500 while cookie is 5600 — keep casters in cookie range.
		if (!(Frustum::Instance().shadowType < 2 && fDistance < 5600.0f) && !__IsMainInstance())
		{
			OVERLOAD_PROTECT.OnSkippedShadow();
			return;
		}
	}
#endif
	if (fDistance >= shadowMaxDistance)
	{
#ifdef ENABLE_OVERLOAD_PROTECTION
		OVERLOAD_PROTECT.OnSkippedShadow();
#endif
		return;
	}

	// Active only while a cascade map is being filled. Cookie leaves the planes off.
	// Stones/metin are tall — 400u radius clipped their silhouette out of C0/C1
	// side planes so bridges never received their contact shadow.
	if (SHADERMANAGER.IsShadowCullActive())
	{
		const Vector3& pos = m_GraphicThingInstance.GetPosition();
		const float fCullR = IsStone() ? 1200.0f : 400.0f;
		if (!SHADERMANAGER.IsInShadowCull(pos.x, pos.y, pos.z, fCullR))
			return;
	}

	CharShadowDebugOnShadowCast();
	m_GraphicThingInstance.RenderToShadowMap();
}

void CInstanceBase::RenderCollision()
{
	m_GraphicThingInstance.RenderCollisionData();
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Setting & Getting Data

void CInstanceBase::SetVirtualID(DWORD dwVirtualID)
{
	m_GraphicThingInstance.SetVirtualID(dwVirtualID);
}

void CInstanceBase::SetVirtualNumber(DWORD dwVirtualNumber)
{
	m_dwVirtualNumber = dwVirtualNumber;
}

void CInstanceBase::SetInstanceType(int iInstanceType)
{
	m_GraphicThingInstance.SetActorType(iInstanceType);
}

#ifdef ENABLE_ALIGNMENT_SYSTEM
void CInstanceBase::SetAlignment(int sAlignment)
#else
void CInstanceBase::SetAlignment(short sAlignment)
#endif
{
	m_sAlignment = sAlignment;
	RefreshTextTailTitle();
}

#ifdef __ACHIEVEMENT__
void CInstanceBase::SetAchievementTitle(WORD wIdx)
{
	if (m_wAchievementTitle == wIdx)
		return;

	m_wAchievementTitle = wIdx;
	RefreshTextTail();
}

void CInstanceBase::SetAchievementCustomTitle(BYTE bStatus, const char* c_szName, const BYTE* bTextColor, const BYTE* bOutlineColor)
{
	m_bAchievementCustomTitleStatus = bStatus;

	if (c_szName)
	{
		strncpy(m_szAchievementCustomTitle, c_szName, sizeof(m_szAchievementCustomTitle) - 1);
		m_szAchievementCustomTitle[sizeof(m_szAchievementCustomTitle) - 1] = '\0';
	}
	else
		memset(m_szAchievementCustomTitle, 0, sizeof(m_szAchievementCustomTitle));

	if (bTextColor)
		memcpy(m_bAchievementCustomTitleText, bTextColor, sizeof(m_bAchievementCustomTitleText));
	if (bOutlineColor)
		memcpy(m_bAchievementCustomTitleOutline, bOutlineColor, sizeof(m_bAchievementCustomTitleOutline));

	RefreshTextTail();
}
#endif

#ifdef ENABLE_GAME_STATISTICS
DWORD CInstanceBase::AttachTitleEffect(const char* c_szEffectName, const char* c_szBoneName,
	const Vector3* c_pv3Position, const Vector3* /*c_pv3Rotation*/, float /*fRotationSpeedZ*/)
{
	if (!c_szEffectName || !c_szEffectName[0])
		return 0;

	if (IsAffect(AFFECT_INVISIBILITY))
		return 0;

	CEffectManager::Instance().RegisterEffect(c_szEffectName, false, false);

	if (c_pv3Position)
	{
		std::string str;
		StringPath(c_szEffectName, str);
		const DWORD dwCRC = GetCaseCRC32(str.c_str(), str.length());
		return m_GraphicThingInstance.AttachEffectByID(0, c_szBoneName, dwCRC, c_pv3Position);
	}

	return m_GraphicThingInstance.AttachEffectByName(0, c_szBoneName, c_szEffectName);
}

void CInstanceBase::DetachTitleEffect()
{
	if (m_dwTitleEffectID)
	{
		__DetachEffect(m_dwTitleEffectID);
		m_dwTitleEffectID = 0;
	}
}

void CInstanceBase::SetTitleIndex(BYTE bTitleIndex)
{
	// Ranking rewards: bonuses + top-left affect icons only.
	// No nameplate (.sub / title_cat), no MSE banner, no head VFX.
	if (bTitleIndex > 3)
		bTitleIndex = 0;

	m_bTitleIndex = 0;

	CPythonTextTail::Instance().DetachRankingNamePlate(GetVirtualID());
	DetachTitleEffect();
	StripRankingBannerEffects();
}

void CInstanceBase::StripRankingBannerEffects()
{
	DetachTitleEffect();

	m_GraphicThingInstance.DetachAttachingEffectsMatching("title_06");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("title_07");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("title_08");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("banner_gold");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("banner_red");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("banner_blue");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("/title/");
	// Legacy bug: ranking dwFlag collided with AFF_WAR_FLAG* -> guild war banner MSE
	m_GraphicThingInstance.DetachAttachingEffectsMatching("guild_war_flag");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("flag_blue");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("flag_red");
	m_GraphicThingInstance.DetachAttachingEffectsMatching("flag_yellow");
}
#endif

#ifdef ENABLE_YOHARA_SYSTEM
void CInstanceBase::SetConquerorLevelText(int sLevel)
{
	m_dwConquerorLevel = sLevel;
	UpdateTextTailConquerorLevel(sLevel);
}

DWORD CInstanceBase::GetConquerorLevel()
{
	return m_dwConquerorLevel;
}

void CInstanceBase::SetConquerorLevel(DWORD dwcLevel)
{
	m_dwConquerorLevel = dwcLevel;
}
#endif

void CInstanceBase::SetPKMode(BYTE byPKMode)
{
	if (m_byPKMode == byPKMode)
		return;

	m_byPKMode = byPKMode;

	if (__IsMainInstance())
	{
		IAbstractPlayer& rPlayer=IAbstractPlayer::GetSingleton();
		rPlayer.NotifyChangePKMode();
	}
#ifdef TOURNAMENT_PVP_SYSTEM	
	RefreshTextTail();
#endif
}

void CInstanceBase::SetLevelText(int sLevel)
{
	m_dwLevel = sLevel;
	UpdateTextTailLevel(sLevel);
}

void CInstanceBase::SetKiller(bool bFlag)
{
	if (m_isKiller == bFlag)
		return;

	m_isKiller = bFlag;
	RefreshTextTail();
}

void CInstanceBase::SetPartyMemberFlag(bool bFlag)
{
	m_isPartyMember = bFlag;
}

#ifdef ENABLE_AFK_SYSTEM
void CInstanceBase::SetAfk(bool bFlag)
{
	if (m_isAfk == bFlag)
		return;

	m_isAfk = bFlag;
	RefreshTextTail();

	if (__IsMainInstance())
	{
		CPythonPlayer::Instance().NotifyChangeAfkMode(bFlag);
	}
}

bool CInstanceBase::IsAfk()
{
	return m_isAfk;
}
#endif

void CInstanceBase::SetStateFlags(DWORD dwStateFlags)
{
	if (dwStateFlags & ADD_CHARACTER_STATE_KILLER)
		SetKiller(TRUE);
	else
		SetKiller(FALSE);

	if (dwStateFlags & ADD_CHARACTER_STATE_PARTY)
		SetPartyMemberFlag(TRUE);
	else
		SetPartyMemberFlag(FALSE);

#ifdef ENABLE_AFK_SYSTEM
	if (dwStateFlags & ADD_CHARACTER_STATE_AFK)
		SetAfk(TRUE);
	else
		SetAfk(FALSE);
#endif
}

void CInstanceBase::SetComboType(UINT uComboType)
{
	m_GraphicThingInstance.SetComboType(uComboType);
}
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
BYTE CInstanceBase::GetLanguage()
{
	return m_stLanguage;
}
#endif

const char * CInstanceBase::GetNameString()
{
	return m_stName.c_str();
}

#ifdef ENABLE_TEXT_LEVEL_REFRESH
void CInstanceBase::SetLevel(DWORD dwLevel)
{
	m_dwLevel = dwLevel;
}
#endif

#if defined(WJ_COMBAT_ZONE)
bool CInstanceBase::IsCombatZoneMap()
{
	if (!strcmp(CPythonBackground::Instance().GetWarpMapName(), "metin2_map_battlefied"))
		return true;
	return false;
}

void CInstanceBase::SetCombatZonePoints(DWORD dwValue)
{
	combat_zone_points = dwValue;
}

DWORD CInstanceBase::GetCombatZonePoints()
{
	return combat_zone_points;
}

void CInstanceBase::SetCombatZoneRank(BYTE bValue)
{
	combat_zone_rank = bValue;
}

BYTE CInstanceBase::GetCombatZoneRank()
{
	return combat_zone_rank;
}
#endif
#if defined(ENABLE_LEVEL_IN_TRADE) || defined(ENABLE_NEW_EXCHANGE_WINDOW)
DWORD CInstanceBase::GetLevel()
{
	return m_dwLevel;
}
#endif

#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
void CInstanceBase::MobInfoAiFlagRefresh()
{
	// set
	std::string strName = CPythonNonPlayer::Instance().GetMonsterName(GetRace());
	if (CPythonSystem::Instance().IsShowMobAIFlag() && CPythonNonPlayer::Instance().IsAggressive(GetRace()))
		strName += "*";
	SetNameString(strName.c_str(), strName.length());
	// refresh
	DetachTextTail();
	AttachTextTail();
	RefreshTextTail();
}
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
void CInstanceBase::MobInfoLevelRefresh()
{
	// set
	if (CPythonSystem::Instance().IsShowMobLevel())
		m_dwLevel = CPythonNonPlayer::Instance().GetMonsterLevel(GetRace());
	else
		m_dwLevel = 0;
	// refresh
	if (m_dwLevel)
		UpdateTextTailLevel(m_dwLevel);
	else
		CPythonTextTail::Instance().DetachLevel(GetVirtualID());
}
#endif

DWORD CInstanceBase::GetRace()
{
	return m_dwRace;
}


bool CInstanceBase::IsConflictAlignmentInstance(CInstanceBase& rkInstVictim)
{
	if (PK_MODE_PROTECT == rkInstVictim.GetPKMode())
		return false;

	switch (GetAlignmentType())
	{
		case ALIGNMENT_TYPE_NORMAL:
		case ALIGNMENT_TYPE_WHITE:
			if (ALIGNMENT_TYPE_DARK == rkInstVictim.GetAlignmentType())
				return true;
			break;
		case ALIGNMENT_TYPE_DARK:
			if (GetAlignmentType() != rkInstVictim.GetAlignmentType())
				return true;
			break;
	}

	return false;
}

void CInstanceBase::SetDuelMode(DWORD type)
{
	m_dwDuelMode = type;
}

DWORD CInstanceBase::GetDuelMode()
{
	return m_dwDuelMode;
}
#ifdef TOURNAMENT_PVP_SYSTEM
bool CInstanceBase::IsTournamentMap()
{
	const std::string& c_rstrMapFileName = CPythonBackground::Instance().GetWarpMapName();
	return c_rstrMapFileName == "metin2_map_colosseum";
}
#endif
bool CInstanceBase::IsAttackableInstance(CInstanceBase& rkInstVictim)
{
	if (__IsMainInstance())
	{
		CPythonPlayer& rkPlayer=CPythonPlayer::Instance();
		if(rkPlayer.IsObserverMode())
			return false;
	}

	if (GetVirtualID() == rkInstVictim.GetVirtualID())
		return false;

	if (IsStone())
	{
		if (rkInstVictim.IsPC())
			return true;
	}
	else if (IsPC())
	{
		if (rkInstVictim.IsStone())
			return true;

		if (rkInstVictim.IsPC())
		{
#ifdef ENABLE_ULTIMATE_REGEN
			CPythonPlayer& rkPlayer = CPythonPlayer::Instance();
			if (rkPlayer.CheckBossSafeRange())
				return false;
#endif
			if (GetDuelMode())
			{
				switch(GetDuelMode())
				{
				case DUEL_CANNOTATTACK:
					return false;
				case DUEL_START:
					if(__FindDUELKey(GetVirtualID(),rkInstVictim.GetVirtualID()))
						return true;
					else
						return false;
				}
			}
			
			if (PK_MODE_GUILD == GetPKMode())
				if (GetGuildID() == rkInstVictim.GetGuildID())
					return false;
				
			if (PK_MODE_FEAR == GetPKMode())
				return false;
			
			if (PK_MODE_FEAR == rkInstVictim.GetPKMode())
				return false;

#ifdef TOURNAMENT_PVP_SYSTEM
			if (IsTournamentMap())
			{
				if (GetPKMode() == rkInstVictim.GetPKMode())
					return false;
				
				if (GetPKMode() == PK_MODE_TEAM_A && rkInstVictim.GetPKMode() == PK_MODE_TEAM_B)
					return true;
				
				if (GetPKMode() == PK_MODE_TEAM_B && rkInstVictim.GetPKMode() == PK_MODE_TEAM_A)
					return true;
			}
#endif
			if (rkInstVictim.IsKiller())
				if (!IAbstractPlayer::GetSingleton().IsSamePartyMember(GetVirtualID(), rkInstVictim.GetVirtualID()))
					return true;

			if (PK_MODE_PROTECT != GetPKMode())
			{
				if (PK_MODE_FREE == GetPKMode())
				{
					if (PK_MODE_PROTECT != rkInstVictim.GetPKMode())
						if (!IAbstractPlayer::GetSingleton().IsSamePartyMember(GetVirtualID(), rkInstVictim.GetVirtualID()))
							return true;
				}
				if (PK_MODE_GUILD == GetPKMode())
				{
					if (PK_MODE_PROTECT != rkInstVictim.GetPKMode())
						if (!IAbstractPlayer::GetSingleton().IsSamePartyMember(GetVirtualID(), rkInstVictim.GetVirtualID()))
							if (GetGuildID() != rkInstVictim.GetGuildID())
								return true;
				}
			}

#ifdef TOURNAMENT_PVP_SYSTEM
			if (IsSameEmpire(rkInstVictim) && !IsTournamentMap())
#else
			if (IsSameEmpire(rkInstVictim))	
#endif
			{
				if (IsPVPInstance(rkInstVictim))
					return true;

				if (PK_MODE_REVENGE == GetPKMode())
					if (!IAbstractPlayer::GetSingleton().IsSamePartyMember(GetVirtualID(), rkInstVictim.GetVirtualID()))
						if (IsConflictAlignmentInstance(rkInstVictim))
							return true;
			}
			else
			{
#ifdef __ARENA_LEAGUE__
				// Arena League: use PVP keys instead of party membership check.
				// PVP keys are broadcast to ALL nearby clients, so this works
				// correctly for observers too (IsSamePartyMember only works for
				// the local player's party, causing visual attack bugs).
				if (CPythonArenaLeague::Instance().GetStage() != STAGE_NONE)
				{
					// In arena, different-empire PCs are attackable ONLY if
					// they have PVP keys (enemies via ForceAgreeDuel).
					// Teammates have no PVP key -> returns false -> not attackable.
					return IsPVPInstance(rkInstVictim);
				}
#endif
#ifdef TOURNAMENT_PVP_SYSTEM
				if (!IsTournamentMap())
					return true;
#else
				return true;
#endif
			}
		}

		if (rkInstVictim.IsEnemy())
			return true;

		if (rkInstVictim.IsWoodenDoor())
			return true;
	}
	else if (IsEnemy())
	{
		if (rkInstVictim.IsPC())
			return true;

		if (rkInstVictim.IsBuilding())
			return true;

	}
	else if (IsPoly())
	{
		if (rkInstVictim.IsPC())
			return true;

		if (rkInstVictim.IsEnemy())
			return true;
	}
	return false;
}

bool CInstanceBase::IsTargetableInstance(CInstanceBase& rkInstVictim)
{
	return rkInstVictim.CanPickInstance();
}

// 2004. 07. 07. [levites] - ��ų ����� Ÿ���� �ٲ�� ���� �ذ��� ���� �ڵ�
bool CInstanceBase::CanChangeTarget()
{
	return m_GraphicThingInstance.CanChangeTarget();
}

// 2004.07.17.levites.isShow�� ViewFrustumCheck�� ����
bool CInstanceBase::CanPickInstance()
{
	if (!__IsInViewFrustum())
		return false;

	if (IsDoor())
	{
		if (IsDead())
			return false;
	}

	if (IsPC())
	{
		if (IsAffect(AFFECT_EUNHYEONG))
		{
			if (!__MainCanSeeHiddenThing())
				return false;
		}
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
		if (IsAffect(AFFECT_REVIVE_INVISIBILITY) && !__MainCanSeeHiddenThing())
			return false;
#else
		if (IsAffect(AFFECT_REVIVE_INVISIBILITY))
			return false;
#endif
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
		if (IsAffect(AFFECT_INVISIBILITY) && !__MainCanSeeHiddenThing())
			return false;
#else
		if (IsAffect(AFFECT_INVISIBILITY))
			return false;
#endif

	}

	if (IsDead())
		return false;

	return true;
}

bool CInstanceBase::CanViewTargetHP(CInstanceBase& rkInstVictim)
{
	if (rkInstVictim.IsStone())
		return true;
	if (rkInstVictim.IsWoodenDoor())
		return true;
	if (rkInstVictim.IsEnemy())
		return true;
	if (rkInstVictim.IsPC())
		return true;
#ifdef ENABLE_DEFENSAWESHIP
	if (rkInstVictim.IsHydraNPC())
		return true;
#endif
	return false;
}

BOOL CInstanceBase::IsPoly()
{
	return m_GraphicThingInstance.IsPoly();
}

BOOL CInstanceBase::IsPC()
{
	return m_GraphicThingInstance.IsPC();
}

BOOL CInstanceBase::IsNPC()
{
	return m_GraphicThingInstance.IsNPC();
}

#ifdef ENABLE_GRAPHIC_ON_OFF
bool CInstanceBase::GetRenderStatus()
{
	return m_GraphicThingInstance.GetRenderStatus();
}
void CInstanceBase::SetRenderStatus(bool bStatus)
{
	return m_GraphicThingInstance.SetRenderStatus(bStatus);
}
bool CInstanceBase::GetEffectStatus()
{
	return m_GraphicThingInstance.GetEffectStatus();
}
void CInstanceBase::SetEffectStatus(bool bStatus)
{
	return m_GraphicThingInstance.SetEffectStatus(bStatus);
}
#endif

#ifdef ENABLE_ENTITY_OUTLINE
void CInstanceBase::UpdateOutlineColor()
{
	if (IsNPC())
		m_GraphicThingInstance.SetOutlineColor(OUTLINE_COLOR_TARGET, OUTLINE_SCALE_TARGET);
	else
		m_GraphicThingInstance.ClearOutline();
}

void CInstanceBase::RenderOutline()
{
	if (!__CanRender())
		return;

	CActorInstance& rkActor = m_GraphicThingInstance;
	if (!rkActor.HasOutline())
		return;

	CEntityOutlineRenderer::Instance().RenderGlow(
		rkActor, rkActor.GetOutlineColor(), rkActor.GetOutlineSpread());
}
#endif

BOOL CInstanceBase::IsEnemy()
{
	return m_GraphicThingInstance.IsEnemy();
}
#ifdef NEW_PET_SYSTEM
BOOL CInstanceBase::IsNewPet()
{
	return m_GraphicThingInstance.IsNewPet();
}
#endif
BOOL CInstanceBase::IsStone()
{
	return m_GraphicThingInstance.IsStone();
}

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_BLOOD_EFFECT)
BOOL CInstanceBase::IsIceBlood()
{
	return m_GraphicThingInstance.IsIceBlood();
}

BOOL CInstanceBase::IsTreeBlood()
{
	return m_GraphicThingInstance.IsTreeBlood();
}
#endif

#ifdef ENABLE_METIN_INSTANCED_FX
BOOL CInstanceBase::IsEligibleForMetinInstancedRender()
{
	if (!IsStone() || IsDead())
		return FALSE;
	if (!__CanRender())
		return FALSE;

	CActorInstance& rkActor = m_GraphicThingInstance;
	if (rkActor.GetLODControllerCount() == 0)
		return FALSE;

	CGrannyLODController* pLod = rkActor.GetLODControllerPointer(0);
	if (!pLod)
		return FALSE;

	CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
	if (!pModelInst || pModelInst->IsEmpty())
		return FALSE;

	return TRUE;
}

BOOL CInstanceBase::IsEligibleForMetinInstancedRenderCached()
{
	const DWORD now = ELTimer_GetFrameMSec();
	if (m_dwMetinEligFrame == now)
		return m_bMetinEligCache ? TRUE : FALSE;

	// Re-check at most ~4 Hz when already eligible and not moving (Collect×500).
	DWORD eligHold = 250;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (CPerfSystem::Instance().IsInitialized() && CPerfSystem::Instance().WantMetinFastPath())
		eligHold = 500;
#endif
	if (m_bMetinEligCache && !m_bMetinNeedXform && (now - m_dwMetinEligRefreshMsec) < eligHold)
	{
		m_dwMetinEligFrame = now;
		return TRUE;
	}

	m_dwMetinEligRefreshMsec = now;
	m_dwMetinEligFrame = now;
	m_bMetinEligCache = IsEligibleForMetinInstancedRender() ? true : false;
	return m_bMetinEligCache ? TRUE : FALSE;
}

BOOL CInstanceBase::IsMetinStaticPoseReady()
{
	if (!IsStone() || IsDead() || IsAlwaysRender())
		return FALSE;
	if (m_bMetinNeedXform || !m_bMetinStaticXformReady)
		return FALSE;
	return TRUE;
}
#endif

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
BOOL CInstanceBase::IsEligibleForSkinnedInstancedRender()
{
	if (IsStone())
		return FALSE;

	const bool bEnemy = (IsEnemy() && !IsPC() && !IsStone()) ? true : false;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	const bool bPC = (IsPC() && !IsPoly()) ? true : false;
#else
	const bool bPC = false;
#endif
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
	// npc_pet races (34001 Fire Phoenix) often spawn as TYPE_NPC — IsPet() false.
	const bool bPet = (!IsPC() && !IsStone() && (
		IsPet()
#ifdef ENABLE_NEW_PET_SYSTEM
		|| IsNewPet()
#endif
		|| (GetRace() >= 34001 && GetRace() <= 34099))) ? true : false;
#else
	const bool bPet = false;
#endif
#if !defined(ENABLE_SKINNED_INSTANCED_ENEMIES) || !ENABLE_SKINNED_INSTANCED_ENEMIES
	// Build without enemy VS_INST (PC path still available).
	if (bEnemy)
		return FALSE;
#endif
	if (!bEnemy && !bPC && !bPet)
		return FALSE;

	// Bosses / kings / scaled giants: VS_INST bone palettes spike-explode — keep solo CS.
	// Rank check catches awaken variants (e.g. Razador 6606) missing from the race list.
	if (bEnemy && IsBoss())
		return FALSE;
	if (bEnemy)
	{
		const DWORD rank = CPythonNonPlayer::Instance().GetMonsterRank(GetRace());
		if (rank >= CPythonNonPlayer::MOB_RANK_BOSS)
			return FALSE;
	}

#if !defined(MOB_VS_INST_ALLOW_MOUNTED_PC) || !MOB_VS_INST_ALLOW_MOUNTED_PC
	// Rider body VS_INST while mounted needs rider world matrix (seat baked in).
	// With ALLOW=0: still eligible for ENABLE_BATCH_MOUNT horse-only collect.
	if (bPC && (IsMountingHorse() || GetMountVnum() != 0))
	{
#if !defined(ENABLE_BATCH_MOUNT) || !ENABLE_BATCH_MOUNT
		return FALSE;
#endif
	}
#endif

	if (!__CanRender())
		return FALSE;

	// Belt: isShow can lag Frustum — never Collect remote PCs comfortably off-camera.
	if (!__IsMainInstance() && !IsAlwaysRender() && InstanceBase_IsWellBehindCamera(*this))
		return FALSE;

	CActorInstance& rkActor = m_GraphicThingInstance;

	// Dead enemies stay on VS_INST until despawn. Dropping to CS/mesh_ps after DIE
	// ended flipped lighting (brown→black) on every mob — not just bears.
	if (IsDead())
	{
		if (!bEnemy)
			return FALSE;
	}

	// Enemies: SPAWN stays solo (pose not ready). DIE stays VS_INST (see above).
	if (bEnemy && rkActor.IsSpawnMotion())
		return FALSE;
	// LOD0 = body (instanced). Extra LODs (weapon/hair/attach) batch by same CGrannyModel*.
	if (rkActor.GetLODControllerCount() < 1)
		return FALSE;

	CGrannyLODController* pLod = rkActor.GetLODControllerPointer(0);
	if (!pLod || !pLod->isModelInstance())
		return FALSE;

	// Far enemies: leave VS_INST so SoftLOD can step down (LockHighest only near).
	// Only meaningful when the model HAS lower mesh LODs. Single-LOD GR2 (no
	// _lod_XX, USE_MODELS_LOD off) gains nothing from solo CS: far mobs were
	// drawn 1-by-1 + CS-skinned alone (wolf crowd: ~2950 solo draws, ~4900 CS).
	if (bEnemy && !IsAlwaysRender() && pLod->GetMeshLODCount() > 1)
	{
#ifndef ENEMY_VS_INST_LOCK_HIGHEST_DIST
#define ENEMY_VS_INST_LOCK_HIGHEST_DIST 1600.0f
#endif
		if (InstanceBase_GetDistanceToMain(*this) > ENEMY_VS_INST_LOCK_HIGHEST_DIST)
			return FALSE;
	}

	// Lock before eligibility — SoftLOD mid + VS_INST = pet/mob spike explode (GPU-dependent).
	if ((bEnemy || bPet) && !pLod->IsLockHighestMeshLOD())
		pLod->SetLockHighestMeshLOD(true);

	CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
	if (!pModelInst || pModelInst->IsEmpty())
		return FALSE;
	// SoftLOD budget lag (weak PCs): LockHighest requested but current MI still mid.
	// Refuse VS_INST until current == highest — stay on MeshDeform CS (no SkipCS mid-MI).
	if (bEnemy || bPet)
	{
		CGrannyModelInstance* pHighest = pLod->GetHighestModelInstance();
		if (!pHighest || pHighest != pModelInst)
			return FALSE;
	}

	CGrannyModel* pModel = pModelInst->GetModel();
	if (!pModel || !pModel->GetSkinnedD3DVertexBuffer() || !pModel->GetD3DIndexBuffer())
		return FALSE;

	// Need at least one deform mesh (diffuse OR blend — red-forest trees are often blend-heavy).
	if (!pModel->GetMeshNodeList(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT)
		&& !pModel->GetMeshNodeList(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT))
		return FALSE;

	return TRUE;
}

void CInstanceBase::ApplySkinnedInstDeformSkip()
{
#ifdef ENABLE_MESH_DEFORM_CS
	// Skip CS on every LOD model that will be drawn via VS_PNTSkinnedInst.
	CMobSkinnedInstancedRenderer& mob = CMobSkinnedInstancedRenderer::Instance();
	CPlayerSkinnedInstancedRenderer& player = CPlayerSkinnedInstancedRenderer::Instance();
	auto applyActor = [&](CActorInstance& rkActor)
	{
		const int lodCount = rkActor.GetLODControllerCount();
		for (int i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pModel = pLod->GetModelInstance();
			if (!pModel)
				continue;
			const bool bSkip = mob.ShouldSkipMeshDeformCSForModel(pModel)
				|| player.ShouldSkipMeshDeformCSForModel(pModel);
			pModel->SetSkipMeshDeformCS(bSkip);
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			// Attached sash/weapon never join mega-buffer (private CS only).
			if (i == (int)CRaceData::PART_WEAPON || i == (int)CRaceData::PART_WEAPON_LEFT
#ifdef ENABLE_SASH_SYSTEM
				|| i == (int)CRaceData::PART_SASH
#endif
				)
			{
				pModel->SetMeshDeformBatchAllowed(false);
				pModel->ClearMeshDeformBatchBinding();
			}
#endif
		}
	};
	applyActor(m_GraphicThingInstance);
#if defined(ENABLE_BATCH_MOUNT) && ENABLE_BATCH_MOUNT
	if (CActorInstance* pHorse = GetHorseActorPtr())
		applyActor(*pHorse);
#endif
#endif
}
#endif


BOOL CInstanceBase::IsGuildWall()	//IsBuilding ���ǹ���ü IsGuildWall�� ���庮��(���� ����)
{
	return IsWall(m_dwRace);
}


BOOL CInstanceBase::IsResource()
{
	switch (m_dwVirtualNumber)
	{
		case 20047: // Vein Of Diamond Ore
		case 20048: // Vein Of Amber Ore
		case 20049: // Vein Of Fossil Trunk Ore
		case 20050: // Vein Of Copper Ore
		case 20051: // Vein Of Silver Ore
		case 20052: // Vein Of Gold Ore
		case 20053: // Vein Of Jade Ore
		case 20054: // Vein Of Ebony Ore
		case 20055: // Pile Of Clams
		case 20056: // Vein Of White Gold Ore
		case 20057: // Vein Of Crystal Ore
		case 20058: // Vein Of Amethyst Ore
		case 20059: // Heaven's Tear Vein
		case 30301:
		case 30302:
		case 30303:
		case 30304:
		case 30305:
		case 30306:
			return TRUE;
	}

	return FALSE;
}

BOOL CInstanceBase::IsWarp()
{
	return m_GraphicThingInstance.IsWarp();
}

BOOL CInstanceBase::IsGoto()
{
	return m_GraphicThingInstance.IsGoto();
}

BOOL CInstanceBase::IsObject()
{
	return m_GraphicThingInstance.IsObject();
}

BOOL CInstanceBase::IsBuilding()
{
	return m_GraphicThingInstance.IsBuilding();
}

BOOL CInstanceBase::IsDoor()
{
	return m_GraphicThingInstance.IsDoor();
}

BOOL CInstanceBase::IsWoodenDoor()
{
	if (m_GraphicThingInstance.IsDoor())
	{
		int vnum = GetVirtualNumber();
		if (vnum == 13000) // ������
			return true;
		else if (vnum >= 30111 && vnum <= 30119) // ��͹�
			return true;
		else
			return false;
	}
	else
	{
		return false;
	}
}

BOOL CInstanceBase::IsStoneDoor()
{
	return m_GraphicThingInstance.IsDoor() && 13001 == GetVirtualNumber();
}
#ifdef NAMECOLOR_BOSS_CLIENT
BOOL CInstanceBase::IsBoss()
{
	// mob_proto rank is authoritative — race list below is legacy fallback only.
	{
		const DWORD rank = CPythonNonPlayer::Instance().GetMonsterRank(GetRace());
		if (rank >= CPythonNonPlayer::MOB_RANK_BOSS)
			return TRUE;
	}
    if (GetRace() == 691)
        return TRUE;
    if (GetRace() == 692)
        return TRUE;
    if (GetRace() == 693)
        return TRUE;
    if (GetRace() == 791)
        return TRUE;
    if (GetRace() == 991)
        return TRUE;
    if (GetRace() == 992)
        return TRUE;
    if (GetRace() == 993)
        return TRUE;
    if (GetRace() == 1091)
        return TRUE;
    if (GetRace() == 1092)
        return TRUE;
    if (GetRace() == 1093)
        return TRUE;
    if (GetRace() == 1094)
        return TRUE;
    if (GetRace() == 1095)
        return TRUE;
    if (GetRace() == 2191)
        return TRUE;
    if (GetRace() == 1191)
        return TRUE;
    if (GetRace() == 1192)
        return TRUE;
    if (GetRace() == 1304)
        return TRUE;
    if (GetRace() == 1306)
        return TRUE;
    if (GetRace() == 1307)
        return TRUE;
    if (GetRace() == 1901)
        return TRUE;
    if (GetRace() == 1902)
        return TRUE;
    if (GetRace() == 1903)
        return TRUE;
    if (GetRace() == 2206)
        return TRUE;
    if (GetRace() == 2207)
        return TRUE;
    if (GetRace() == 2291)
        return TRUE;
    if (GetRace() == 2306)
        return TRUE;
    if (GetRace() == 2307)
        return TRUE;
    if (GetRace() == 2492)
        return TRUE;
    if (GetRace() == 2493)
        return TRUE;
    if (GetRace() == 2494)
        return TRUE;
    if (GetRace() == 2598)
        return TRUE;
    if (GetRace() == 3090)
        return TRUE;
    if (GetRace() == 3091)
        return TRUE;
    if (GetRace() == 3190)
        return TRUE;
    if (GetRace() == 3191)
        return TRUE;
    if (GetRace() == 3290)
        return TRUE;
    if (GetRace() == 3291)
        return TRUE;
    if (GetRace() == 3390)
        return TRUE;
    if (GetRace() == 3391)
        return TRUE;
    if (GetRace() == 3490)
        return TRUE;
    if (GetRace() == 3491)
        return TRUE;
    if (GetRace() == 3590)
        return TRUE;
    if (GetRace() == 3591)
        return TRUE;
    if (GetRace() == 3690)
        return TRUE;
    if (GetRace() == 3691)
        return TRUE;
    if (GetRace() == 3790)
        return TRUE;
    if (GetRace() == 3791)
        return TRUE;
    if (GetRace() == 3890)
        return TRUE;
    if (GetRace() == 3891)
        return TRUE;
    if (GetRace() == 5001)
        return TRUE;
    if (GetRace() == 5004)
        return TRUE;
    if (GetRace() == 5002)
        return TRUE;
    if (GetRace() == 5161)
        return TRUE;
    if (GetRace() == 5162)
        return TRUE;
    if (GetRace() == 5163)
        return TRUE;
    if (GetRace() == 6091)
        return TRUE;
    if (GetRace() == 6191)
        return TRUE;
    if (GetRace() == 6606)
        return TRUE;
    if (GetRace() == 2091)
        return TRUE;
    if (GetRace() == 2092)
        return TRUE;
    if (GetRace() == 5127)
        return TRUE;
    if (GetRace() == 6228)
        return TRUE;
    if (GetRace() == 6009)
        return TRUE;
    if (GetRace() == 6109)
        return TRUE;
    if (GetRace() == 6151)
        return TRUE;
    return FALSE;
}
#endif
BOOL CInstanceBase::IsFlag()
{
	if (GetRace() == 20035)
		return TRUE;
	if (GetRace() == 20036)
		return TRUE;
	if (GetRace() == 20037)
		return TRUE;

	return FALSE;
}

BOOL CInstanceBase::IsForceVisible()
{
	if (IsAffect(AFFECT_SHOW_ALWAYS))
		return TRUE;

	if (IsObject() || IsBuilding() || IsDoor() )
		return TRUE;

	return FALSE;
}

int	CInstanceBase::GetInstanceType()
{
	return m_GraphicThingInstance.GetActorType();
}

DWORD CInstanceBase::GetVirtualID()
{
	return m_GraphicThingInstance.GetVirtualID();
}

DWORD CInstanceBase::GetVirtualNumber()
{
	return m_dwVirtualNumber;
}

// 2004.07.17.levites.isShow�� ViewFrustumCheck�� ����
bool CInstanceBase::__IsInViewFrustum()
{
	return m_GraphicThingInstance.isShow();
}

/*
bool CInstanceBase::__CanRender()
{
	if (!__IsInViewFrustum())
		return false;

#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
	if (IsAffect(AFFECT_INVISIBILITY) && !__MainCanSeeHiddenThing())
		return false;
#else
	if (IsAffect(AFFECT_INVISIBILITY))
		return false;
#endif

	return true;
}*/


bool CInstanceBase::__CanRender()
{
	// Cache result per frame — __CanRender is called 4x per entity (Deform, Render, RenderTrace, ShadowMap)
	// Frame index, not FrameMSec: above ~1000 FPS two frames share a millisecond
	// and the cached frustum verdict leaked into the next frame (camera moved).
	DWORD dwCurFrame = ELTimer_GetFrameIndex();
	if (m_dwCanRenderCacheFrame == dwCurFrame)
		return m_bCanRenderCached;
	m_dwCanRenderCacheFrame = dwCurFrame;

	if (IsAlwaysRender())
	{
		m_bCanRenderCached = true;
		return true;
	}
	// Select/Login intro uses PushState camera — game frustum isShow can go false
	// after cull grace → PC vanishes while UI still shows. Always draw intro PCs.
	if (InstanceBase_IsIntroSelectPhase() && IsPC() && !IsPoly())
	{
		m_GraphicThingInstance.Show();
		m_GraphicThingInstance.SetFreezeModelClock(false);
		m_bCanRenderCached = true;
		return true;
	}
	if (!__IsInViewFrustum())
	{
		m_bCanRenderCached = false;
		return false;
	}
	// NEVER distance-cull PCs/mobs by GetObjectDistance — that slider is for map props only.
	// Hiding bodies to "save FPS" is banned; cheapen deform/ani instead (CS + AniFPS LOD).
#ifdef ENABLE_CANSEEHIDDENTHING_FOR_GM
	if (IsAffect(AFFECT_INVISIBILITY) && !__MainCanSeeHiddenThing())
	{
		m_bCanRenderCached = false;
		return false;
	}
#else
	if (IsAffect(AFFECT_INVISIBILITY))
	{
		m_bCanRenderCached = false;
		return false;
	}
#endif
	// Pet distance hide stays OFF (PC_PET_CROWD_HIDE_ALIVE=0) — far pets must render.
#ifdef ENABLE_GRAPHIC_ON_OFF
	{
		CPythonSystem& pythonSystem = CPythonSystem::Instance();
		if (IsPet() && !pythonSystem.GetPetRender())
		{
			m_GraphicThingInstance.HideAllAttachingEffectEx();
			SetRenderStatus(false);
			m_bCanRenderCached = false;
			return false;
		}
		if (IsMount() && !pythonSystem.GetMountRender())
		{
			m_GraphicThingInstance.HideAllAttachingEffectEx();
			SetRenderStatus(false);
			m_bCanRenderCached = false;
			return false;
		}
		if (IsShop() && !pythonSystem.GetShopRender())
		{
			m_GraphicThingInstance.HideAllAttachingEffectEx();
			SetRenderStatus(false);
			m_bCanRenderCached = false;
			return false;
		}
	}
#endif
#ifdef ENABLE_GRAPHIC_ON_OFF
	CPythonSystem& pythonSystem = CPythonSystem::Instance();
	CInstanceBase* pkInstMain = __GetMainInstancePtr();
	const BYTE effectLevelIndex = pythonSystem.GetEffectLevel();
	bool effectShow = true;

	// NO distance/crowd FX culling — all attaching effects stay visible.
	// Only the user's Effect Level option (graphic settings) may hide FX.
	if (pkInstMain != NULL && pkInstMain != this)
	{
		if (effectLevelIndex == 1 && !(IsEnemy() || IsStone()))
			effectShow = false;
		else if (effectLevelIndex == 2 && !IsPC())
			effectShow = false;
		else if (effectLevelIndex == 3)
			effectShow = false;
	}
	if (effectLevelIndex == 4)
		effectShow = false;
	if (effectShow != GetEffectStatus())
	{
		if(effectShow)
			m_GraphicThingInstance.ShowAllAttachingEffectEx();
		else
			m_GraphicThingInstance.HideAllAttachingEffectEx();
	}
	SetRenderStatus(true);
#endif

	m_bCanRenderCached = true;
	return true;
}



///////////////////////////////////////////////////////////////////////////////////////////////////
// Graphic Control

bool CInstanceBase::IntersectBoundingBox()
{
	float u, v, t;
	return m_GraphicThingInstance.Intersect(&u, &v, &t);
}

bool CInstanceBase::IntersectDefendingSphere()
{
	return m_GraphicThingInstance.IntersectDefendingSphere();
}

float CInstanceBase::GetDistance(CInstanceBase * pkTargetInst)
{
	TPixelPosition TargetPixelPosition;
	pkTargetInst->m_GraphicThingInstance.GetPixelPosition(&TargetPixelPosition);
	return GetDistance(TargetPixelPosition);
}

float CInstanceBase::GetDistance(const TPixelPosition & c_rPixelPosition)
{
	TPixelPosition PixelPosition;
	m_GraphicThingInstance.GetPixelPosition(&PixelPosition);

	float fdx = PixelPosition.x - c_rPixelPosition.x;
	float fdy = PixelPosition.y - c_rPixelPosition.y;

	return sqrtf((fdx*fdx) + (fdy*fdy));
}

CActorInstance& CInstanceBase::GetGraphicThingInstanceRef()
{
	return m_GraphicThingInstance;
}

CActorInstance* CInstanceBase::GetGraphicThingInstancePtr()
{
	return &m_GraphicThingInstance;
}

void CInstanceBase::RefreshActorInstance()
{
	m_GraphicThingInstance.RefreshActorInstance();
}

void CInstanceBase::Refresh(DWORD dwMotIndex, bool isLoop)
{
	RefreshState(dwMotIndex, isLoop);
}

void CInstanceBase::RestoreRenderMode()
{
	m_GraphicThingInstance.RestoreRenderMode();
}

void CInstanceBase::SetAddRenderMode()
{
	m_GraphicThingInstance.SetAddRenderMode();
}

void CInstanceBase::SetModulateRenderMode()
{
	m_GraphicThingInstance.SetModulateRenderMode();
}

void CInstanceBase::SetRenderMode(int iRenderMode)
{
	m_GraphicThingInstance.SetRenderMode(iRenderMode);
}

void CInstanceBase::SetAddColor(const Color & c_rColor)
{
	m_GraphicThingInstance.SetAddColor(c_rColor);
}

void CInstanceBase::__SetBlendRenderingMode()
{
	m_GraphicThingInstance.SetBlendRenderMode();
}

void CInstanceBase::__SetAlphaValue(float fAlpha)
{
	m_GraphicThingInstance.SetAlphaValue(fAlpha);
}

float CInstanceBase::__GetAlphaValue()
{
	return m_GraphicThingInstance.GetAlphaValue();
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Part

#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
static void InstanceBase_MarkVsInstCollectDirty(CInstanceBase* pSelf)
{
	if (!pSelf || !pSelf->IsPC() || pSelf->IsPoly())
		return;
	const DWORD vid = pSelf->GetVirtualID();
	if (vid == 0)
		return;
	CPlayerSkinnedInstancedRenderer::Instance().MarkCollectDirty(vid);
}
#else
static void InstanceBase_MarkVsInstCollectDirty(CInstanceBase*) {}
#endif

void CInstanceBase::SetHair(DWORD eHair)
{
	if (!HAIR_COLOR_ENABLE)
		return;

	if (IsPC()==false && GetRace() > 8)
		return;
	
	// if (IsBuffi())
		// return;

	m_awPart[CRaceData::PART_HAIR] = eHair;
	m_GraphicThingInstance.SetHair(eHair);
	InstanceBase_MarkVsInstCollectDirty(this);
}

void CInstanceBase::ChangeHair(DWORD eHair)
{
	if (!HAIR_COLOR_ENABLE)
		return;

	if (IsPC()==false && GetRace() > 8)
		return;
	
	// if (IsBuffi())
		// return;

	if (GetPart(CRaceData::PART_HAIR)==eHair)
		return;

	SetHair(eHair);

	//int type = m_GraphicThingInstance.GetMotionMode();

	RefreshState(CRaceMotionData::NAME_WAIT, true);
	//RefreshState(type, true);
}

void CInstanceBase::SetArmor(DWORD dwArmor)
{
	DWORD dwShape;
	if (__ArmorVnumToShape(dwArmor, &dwShape))
	{
		CItemData * pItemData;
		if (CItemManager::Instance().GetItemDataPointer(dwArmor, &pItemData))
		{
			float fSpecularPower=pItemData->GetSpecularPowerf();
			SetShape(dwShape, fSpecularPower);
			__GetRefinedEffect(pItemData);
#ifdef ENABLE_SHINING_TABLE_SYSTEM
			_GetShiningTableEffect(pItemData);
#endif
			return;
		}
		else
		{
			__ClearArmorRefineEffect();
#ifdef ENABLE_SHINING_TABLE_SYSTEM
			__ClearArmorShiningEffect();
#endif
		}

	}

	SetShape(dwArmor);
	InstanceBase_MarkVsInstCollectDirty(this);
}
#ifdef ENABLE_SASH_SYSTEM
void CInstanceBase::SetSash(DWORD dwSash)
{
	// Always strip current sash mesh + ribbon/effects first (unequip + swap refresh).
	ClearSashEffect();
#ifdef ENABLE_SHINING_TABLE_SYSTEM
	__ClearAcceShiningEffect(true);
#endif
	m_GraphicThingInstance.AttachSash(NULL, 0.0f);
	m_awPart[CRaceData::PART_SASH] = 0;
	InstanceBase_MarkVsInstCollectDirty(this);
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Unequip/equip sash must drop sticky SkipCS — otherwise weapon chrome strobes
	// for a frame (or longer) while Collect still thinks the PC is batched.
	if (IsPC() && !IsPoly())
		CPlayerSkinnedInstancedRenderer::Instance().ForgetInstance(this);
#endif

	if (__IsShapeAnimalWear() || IsPoly() || IsWearingDress() || !dwSash)
		return;

	DWORD sashPartIndex = 0;
	DWORD sashVnum = 0;

	if (IsBuffi())
	{
		sashVnum = dwSash;
		if (sashVnum >= 85000)
			sashPartIndex = sashVnum - 85000;
		else
			sashPartIndex = sashVnum;
	}
	else
	{
		sashPartIndex = dwSash;
		sashVnum = dwSash + 85000;
	}

	CItemData* pItemData = nullptr;
	if (!CItemManager::Instance().GetItemDataPointer(sashVnum, &pItemData) || !pItemData)
		return;

	m_awPart[CRaceData::PART_SASH] = sashPartIndex;

	float fSpecular = 65.0f;
	if (sashVnum > 86000)
	{
		fSpecular += 35.0f;
		m_dwSashEffect = EFFECT_REFINED + EFFECT_SASH;
		__EffectContainer_AttachEffect(m_dwSashEffect);
	}
	fSpecular /= 100.0f;

#ifdef ENABLE_SHINING_TABLE_SYSTEM
	_GetShiningTableEffect(pItemData);
#endif

#ifdef ENABLE_OBJ_SCALLING
	DWORD dwRace = GetRace(), dwPos = RaceToJob(dwRace), dwSex = RaceToSex(dwRace);
	dwPos += 1;
	if (dwSex == 0)
		dwPos += 5;

	float fScaleX = 1.0f, fScaleY = 1.0f, fScaleZ = 1.0f;
	float fPositionX = 0.0f, fPositionY = 0.0f, fPositionZ = 0.0f;
	// Do NOT bump Z while mounted — MAIN is already parented to the saddle;
	// an extra offset stacked with Spine2 and blew the sash into a giant loop.
	pItemData->GetItemScale(dwPos, fScaleX, fScaleY, fScaleZ, fPositionX, fPositionY, fPositionZ);
	m_GraphicThingInstance.AttachSash(pItemData, fSpecular, fScaleX, fScaleY, fScaleZ, fPositionX, fPositionY, fPositionZ);
#else
	m_GraphicThingInstance.AttachSash(pItemData, fSpecular);
#endif
	InstanceBase_MarkVsInstCollectDirty(this);
}

void CInstanceBase::ChangeSash(DWORD dwSash)
{
	if (!IsPC() && !IsBuffi())
		return;

	// Always rebuild — same part index can still mean a different skin/absorbed look.
	SetSash(dwSash);
}

void CInstanceBase::ClearSashEffect()
{
    if (!m_dwSashEffect)
        return;

    __EffectContainer_DetachEffect(m_dwSashEffect);
    m_dwSashEffect = 0;
}
#endif
void CInstanceBase::SetShape(DWORD eShape, float fSpecular)
{
	if (IsPoly())
	{
		m_GraphicThingInstance.SetShape(0);
	}
	else
	{
		m_GraphicThingInstance.SetShape(eShape, fSpecular);
	}

	m_eShape = eShape;
	m_awPart[CRaceData::PART_MAIN] = eShape;
}



DWORD CInstanceBase::GetWeaponType()
{
	DWORD dwWeapon = GetPart(CRaceData::PART_WEAPON);
	CItemData * pItemData;
	if (!CItemManager::Instance().GetItemDataPointer(dwWeapon, &pItemData))
		return CItemData::WEAPON_NONE;

	return pItemData->GetWeaponType();
}

void CInstanceBase::__ClearWeaponRefineEffect()
{
	if (m_swordRefineEffectRight)
	{
		__DetachEffect(m_swordRefineEffectRight);
		m_swordRefineEffectRight = 0;
	}
	if (m_swordRefineEffectLeft)
	{
		__DetachEffect(m_swordRefineEffectLeft);
		m_swordRefineEffectLeft = 0;
	}
}

void CInstanceBase::__ClearArmorRefineEffect()
{
	if (m_armorRefineEffect[0])
	{
		__DetachEffect(m_armorRefineEffect[0]);
		m_armorRefineEffect[0] = 0;
	}

	if (m_armorRefineEffect[1])
	{
		__DetachEffect(m_armorRefineEffect[1]);
		m_armorRefineEffect[1] = 0;
	}
}

// #define USE_WEAPON_COSTUME_WITH_EFFECT
// #define USE_BODY_COSTUME_WITH_EFFECT
UINT CInstanceBase::__GetRefinedEffect(CItemData* pItem)
{
#ifdef ENABLE_SHINING_SYSTEM
	if (pItem->GetType() == CItemData::ITEM_TYPE_WEAPON || pItem->GetType() == CItemData::ITEM_TYPE_COSTUME)
	{
		if (!AttachShiningEffect(pItem->GetIndex()))
			TraceError("Error with Shining attachment");
	}
	else {
		if (!AttachShiningEffect(m_awPart[CRaceData::PART_WEAPON]))
			TraceError("Error with Shining attachment");
	}
#endif

#ifdef ENABLE_SIMPLE_REFINED_EFFECT_CHECK
	DWORD refine = pItem->GetRefine();
#else
	DWORD refine = max(pItem->GetRefine() + pItem->GetSocketCount()+2,CItemData::ITEM_SOCKET_MAX_NUM) - CItemData::ITEM_SOCKET_MAX_NUM;
#endif

	DWORD vnum = pItem->GetIndex();

	switch (pItem->GetType())
	{
		case CItemData::ITEM_TYPE_WEAPON:
		{
			__ClearWeaponRefineEffect();
#ifdef ELEMENT_SPELL_WORLDARD
			AttachElementEffect(pItem);
#endif

			bool enable_refine = true;

			switch (pItem->GetSubType())
			{
				case CItemData::WEAPON_SWORD:
				case CItemData::WEAPON_TWO_HANDED:
				{
					bool default_effect = true;

#ifdef ENABLE_LVL96_WEAPON_EFFECT
					if ((330 <= vnum && vnum <= 335) ||		// Dunkeldrachenschwert
						(350 <= vnum && vnum <= 355) ||		// Dunkeldrachenschneide
						(3240 <= vnum && vnum <= 3245) ||	// Dunkeldrachenklinge
						(370 <= vnum && vnum <= 375) ||		// Schlangenschwert
						(390 <= vnum && vnum <= 395) ||		// Schlangenklinge
						(3260 <= vnum && vnum <= 3265))		// Schlangengro?chwert
					{
						default_effect = false;
						enable_refine = false;
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SWORD_REFINED10;
					}
#endif

					if (default_effect)
					{
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SWORD_REFINED7 + refine - 7;
					}
				}
				break;

				case CItemData::WEAPON_DAGGER:
				{
					bool default_effect = true;

#ifdef ENABLE_LVL96_WEAPON_EFFECT
					if ((1200 <= vnum && vnum <= 1205) ||	// Dunkeldrachendolch
						(1220 <= vnum && vnum <= 1225))		// Schlangendolch
					{
						default_effect = false;
						enable_refine = false;
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED10;
						m_swordRefineEffectLeft = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED10_LEFT;
					}
#endif

					if (default_effect)
					{
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED7 + refine - 7;
						m_swordRefineEffectLeft = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED7_LEFT + refine - 7;
					}
				}
				break;

				case CItemData::WEAPON_BOW:
				{
					bool default_effect = true;

#ifdef ENABLE_LVL96_WEAPON_EFFECT
					if ((2220 <= vnum && vnum <= 2225) ||	// Dunkeldrachenbogen
						(2240 <= vnum && vnum <= 2245))		// Schlangenbogen
					{
						default_effect = false;
						enable_refine = false;
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_BOW_REFINED10;
					}
#endif

					if (default_effect)
					{
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_BOW_REFINED7 + refine - 7;
					}
				}
				break;

				case CItemData::WEAPON_BELL:
				case CItemData::WEAPON_ARROW:
				case CItemData::WEAPON_QUIVER:
				{
					bool default_effect = true;

#ifdef ENABLE_LVL96_WEAPON_EFFECT
					if ((5180 <= vnum && vnum <= 5185) ||	// Dunkeldrachenglocke
						(5210 <= vnum && vnum <= 5215))		// Schlangenglocke
					{
						default_effect = false;
						enable_refine = false;
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED10;
					}
#endif

					if (default_effect)
					{
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED7 + refine - 7;
					}
				}
				break;

				case CItemData::WEAPON_FAN:
				{
					bool default_effect = true;

#ifdef ENABLE_LVL96_WEAPON_EFFECT
					if ((7320 <= vnum && vnum <= 7325) ||	// Dunkeldrachenf?her
						(7340 <= vnum && vnum <= 7345))		// Schlangenf?her
					{
						default_effect = false;
						enable_refine = false;
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_FANBELL_REFINED10;
					}
#endif

					if (default_effect)
					{
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_FANBELL_REFINED7 + refine - 7;
					}
				}
				break;

#ifdef ENABLE_WOLFMAN_CHARACTER
				case CItemData::WEAPON_CLAW:
					m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED7 + refine - 7;
					m_swordRefineEffectLeft = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED7_LEFT + refine - 7;
					break;
#endif

				default:
					TraceError("Weapon set Default!");
					m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SWORD_REFINED7 + refine - 7;
					break;
			}

			if ((refine < 7) && enable_refine)
				return 0;

			if (m_swordRefineEffectRight)
				m_swordRefineEffectRight = __AttachEffect(m_swordRefineEffectRight);
			if (m_swordRefineEffectLeft)
				m_swordRefineEffectLeft = __AttachEffect(m_swordRefineEffectLeft);
		}
		break;

		case CItemData::ITEM_TYPE_ARMOR:
		{
			__ClearArmorRefineEffect();

			if (pItem->GetSubType() == CItemData::ARMOR_BODY)
			{
				bool default_effect = true;
				bool enable_refine = true;

	/*----------Bubble-Armor----------*/
				if ((12010 <= vnum && vnum <= 12019) ||	// Blaustahl-Panzer
					(12020 <= vnum && vnum <= 12029) ||	// Blauer Drachenanzug
					(12030 <= vnum && vnum <= 12039) ||	// Auraplattenpanzer
					(12040 <= vnum && vnum <= 12049)	// Kleidung des Drachen
#ifdef ENABLE_WOLFMAN_CHARACTER
					|| (21080 <= vnum && vnum <= 21089)	// Waldl?ferpanzer
#endif
					)
				{
					default_effect = false;
					m_armorRefineEffect[0] = EFFECT_REFINED + EFFECT_BODYARMOR_SPECIAL;	// Bubbles-Effekt
					m_armorRefineEffect[1] = EFFECT_REFINED + EFFECT_BODYARMOR_SPECIAL2;	// Blue-Shining-Effekt
				}

#ifdef ENABLE_LVL96_ARMOR_EFFECT
	/*----------96-Armor----------*/
				if ((21220 <= vnum && vnum <= 21225) ||	// Dunkeldrachenr?tung		Warrior
					(21240 <= vnum && vnum <= 21245) ||	// Winddrachenr?tung		Assassin
					(21260 <= vnum && vnum <= 21265) ||	// Magiedrachenr?tung		Sura
					(21280 <= vnum && vnum <= 21285)	// G?terdrachenr?tung		Shaman
#	ifdef ENABLE_WOLFMAN_CHARACTER
					|| (21300 <= vnum && vnum <= 21305)	// Himmelsdrachenr?tung	Wolfman
#	endif
					|| (21320 <= vnum && vnum <= 21325)	// Schlangenmantel
					|| (21340 <= vnum && vnum <= 21345)	// Schlangenwams
					|| (21350 <= vnum && vnum <= 21365)	// B?er Schlangenmantel
					|| (21370 <= vnum && vnum <= 21385)	// Rein. Schlangenmantel
					|| (21390 <= vnum && vnum <= 21405)	// Him. Schlangenmantel
					)
				{
					default_effect = false;
					enable_refine = false;
					m_armorRefineEffect[0] = EFFECT_REFINED + EFFECT_BODYARMOR_REFINED10;
				}
#endif

#ifdef ENABLE_LVL115_ARMOR_EFFECT
	/*----------Blitz[105-115]-Armor----------*/
				if (
					// Warrior
					(20760 <= vnum && vnum <= 20769) ||	// Polarlichtpanzer
					(20860 <= vnum && vnum <= 20869) ||	// Walknochenpanzer
					(20810 <= vnum && vnum <= 20819) ||	// Magmaglutpanzer
					(20910 <= vnum && vnum <= 20919) ||	// Ascheregenpanzer

					// Sura
					(20780 <= vnum && vnum <= 20789) ||	// Teufelskrallenpanzer
					(20880 <= vnum && vnum <= 20889) ||	// Irrlichterpanzer
					(20830 <= vnum && vnum <= 20839) ||	// H?lenrittpanzer
					(20930 <= vnum && vnum <= 20930) ||	// Schwarzfeuerpanzer

					// Assassin
					(20770 <= vnum && vnum <= 20770) ||	// Anzug des Hinterhalts
					(20870 <= vnum && vnum <= 20870) ||	// Verwandlungsanzug
					(20820 <= vnum && vnum <= 20820) ||	// Blutmondanzug
					(20920 <= vnum && vnum <= 20920) ||	// Todesnachtanzug

					// Shaman
					(20790 <= vnum && vnum <= 20790) ||	// Kleidung des Glaubens
					(20890 <= vnum && vnum <= 20890) ||	// Kleidung der Harmonie
					(20840 <= vnum && vnum <= 20840) ||	// Kleidung des Feuers
					(20940 <= vnum && vnum <= 20940)	// Kleidung des Mondes

#	ifdef ENABLE_WOLFMAN_CHARACTER
				// Wolfman
					|| (20800 <= vnum && vnum <= 20800)	// Schattenk?pferpanzer
					|| (20900 <= vnum && vnum <= 20900)	// Mondsteinplattenpanzer
					|| (20850 <= vnum && vnum <= 20850)	// Achatplattenpanzer
					|| (20950 <= vnum && vnum <= 20950)	// Onyxplattenpanzer
#	endif
					)
				{
					enable_refine = false;
					default_effect = false;
					m_armorRefineEffect[0] = EFFECT_REFINED + EFFECT_BODYARMOR_SPECIAL3;
					if (refine > 6)
						m_armorRefineEffect[1] = EFFECT_REFINED + EFFECT_BODYARMOR_REFINED7 + refine - 7;
				}
#endif

				if (default_effect)
				{
					m_armorRefineEffect[0] = EFFECT_REFINED + EFFECT_BODYARMOR_REFINED7 + refine - 7;
				}

				if ((refine < 7) && enable_refine)
					return 0;

				if (m_armorRefineEffect[0])
					m_armorRefineEffect[0] = __AttachEffect(m_armorRefineEffect[0]);
				if (m_armorRefineEffect[1])
					m_armorRefineEffect[1] = __AttachEffect(m_armorRefineEffect[1]);
			}

			break;
		}	//END ITEM_TYPE_ARMOR

		case CItemData::ITEM_TYPE_COSTUME:
	#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
			if (pItem->GetSubType() == CItemData::COSTUME_WEAPON)
			{
				__ClearWeaponRefineEffect();

	#ifdef USE_WEAPON_COSTUME_WITH_EFFECT
				switch(pItem->GetValue(3))
				{
					case CItemData::WEAPON_DAGGER:
						m_swordRefineEffectRight = EFFECT_REFINED+EFFECT_SMALLSWORD_REFINED9;
						m_swordRefineEffectLeft = EFFECT_REFINED+EFFECT_SMALLSWORD_REFINED9_LEFT;
						break;
					case CItemData::WEAPON_FAN:
						m_swordRefineEffectRight = EFFECT_REFINED+EFFECT_FANBELL_REFINED9;
						break;
					case CItemData::WEAPON_ARROW:
					case CItemData::WEAPON_QUIVER:
					case CItemData::WEAPON_BELL:
						m_swordRefineEffectRight = EFFECT_REFINED+EFFECT_SMALLSWORD_REFINED9;
						break;
					case CItemData::WEAPON_BOW:
						m_swordRefineEffectRight = EFFECT_REFINED+EFFECT_BOW_REFINED9;
						break;
	#ifdef ENABLE_WOLFMAN_CHARACTER
					case CItemData::WEAPON_CLAW:
						m_swordRefineEffectRight = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED9;
						m_swordRefineEffectLeft = EFFECT_REFINED + EFFECT_SMALLSWORD_REFINED9_LEFT;
						break;
	#endif
					default:
						m_swordRefineEffectRight = EFFECT_REFINED+EFFECT_SWORD_REFINED9;
				}
				if (m_swordRefineEffectRight)
					m_swordRefineEffectRight = __AttachEffect(m_swordRefineEffectRight);
				if (m_swordRefineEffectLeft)
					m_swordRefineEffectLeft = __AttachEffect(m_swordRefineEffectLeft);
	#endif //USE_WEAPON_COSTUME_WITH_EFFECT
				break;
			}
	#endif
	#ifdef USE_BODY_COSTUME_WITH_EFFECT
			if (pItem->GetSubType() == CItemData::COSTUME_BODY)
			{
				__ClearArmorRefineEffect();

				// lvl80 armor's effect (blue smoke+bubbles)
				// {
					// __AttachEffect(EFFECT_REFINED+EFFECT_BODYARMOR_SPECIAL);
					// __AttachEffect(EFFECT_REFINED+EFFECT_BODYARMOR_SPECIAL2);
				// }

				// lvl105 armor's effect (sparkles)
				// {
					// __AttachEffect(EFFECT_REFINED+EFFECT_BODYARMOR_SPECIAL3);
				// }

				m_armorRefineEffect = EFFECT_REFINED+EFFECT_BODYARMOR_REFINED9;
				__AttachEffect(m_armorRefineEffect);
				break;
			}
	#endif //USE_BODY_COSTUME_WITH_EFFECT
			break;
	}
	return 0;
}

bool CInstanceBase::SetWeapon(DWORD eWeapon, DWORD eArrow)
{
	if (IsPoly())
		return false;
	
	if (__IsShapeAnimalWear())
		return false;
	
	m_awPart[CRaceData::PART_ARROW_TYPE] = eArrow;
	if (__IsChangableWeapon(eWeapon) == false)
		eWeapon = 0;
	
	m_GraphicThingInstance.AttachWeapon(eWeapon);
	m_awPart[CRaceData::PART_WEAPON] = eWeapon;

	//Weapon Effect
	CItemData * pItemData;
	if (CItemManager::Instance().GetItemDataPointer(eWeapon, &pItemData))
	{
		__GetRefinedEffect(pItemData);
#ifdef ENABLE_SHINING_TABLE_SYSTEM
		_GetShiningTableEffect(pItemData);
#endif
	}
	else{
		__ClearWeaponRefineEffect();
#ifdef ENABLE_SHINING_TABLE_SYSTEM
		__ClearWeaponShiningEffect();
#endif
#ifdef ENABLE_SHINING_SYSTEM
		if (!AttachShiningEffect(0))
			TraceError("Error with Shining attachment");
#endif	
	}

	return true;
}

void CInstanceBase::ChangeWeapon(DWORD eWeapon, DWORD eArrow)
{
	m_awPart[CRaceData::PART_ARROW_TYPE] = eArrow;
	InstanceBase_MarkVsInstCollectDirty(this);

	// Select intro: always (re)attach mesh, then weapon-mode WAIT for correct grip.
	// InterceptMotion falls back GENERAL if mode lacks WAIT (old FAN=6 ERROR).
	// No weapon → GENERAL + INTRO_WAIT.
	if (InstanceBase_IsIntroSelectPhase())
	{
		SetWeapon(eWeapon, eArrow);
		if (eWeapon)
		{
			RefreshState(CRaceMotionData::NAME_WAIT, true);
			if (!IsWaiting())
			{
				SetMotionMode(CRaceMotionData::MODE_GENERAL);
				SetLoopMotion(CRaceMotionData::NAME_INTRO_WAIT);
			}
		}
		else
		{
			SetMotionMode(CRaceMotionData::MODE_GENERAL);
			SetLoopMotion(CRaceMotionData::NAME_INTRO_WAIT);
		}
		return;
	}

	CItemData * pItemData;
	if (CItemManager::Instance().GetItemDataPointer(eWeapon, &pItemData))
	{
		if (!m_kHorse.IsMounting() && pItemData->GetSubType() == CItemData::WEAPON_BOW)
		{
			if (eArrow == CItemData::WEAPON_QUIVER)
				SetMotionMode(CRaceMotionData::MODE_BOW_SPECIAL);
			else
				SetMotionMode(CRaceMotionData::MODE_BOW);
		}
		else if (!m_kHorse.IsMounting() && pItemData->GetType() == CItemData::ITEM_TYPE_COSTUME && pItemData->GetValue(3) == CItemData::WEAPON_BOW)
		{
			if (eArrow == CItemData::WEAPON_QUIVER)
				SetMotionMode(CRaceMotionData::MODE_BOW_SPECIAL);
			else
				SetMotionMode(CRaceMotionData::MODE_BOW);
		}
	}

	if (eWeapon == m_GraphicThingInstance.GetPartItemID(CRaceData::PART_WEAPON))
		return;
	
	if (SetWeapon(eWeapon, eArrow))
		RefreshState(CRaceMotionData::NAME_WAIT, true);
}

bool CInstanceBase::ChangeArmor(DWORD dwArmor)
{
	DWORD eShape;
	__ArmorVnumToShape(dwArmor, &eShape);

	if (GetShape()==eShape)
		return false;

	CAffectFlagContainer kAffectFlagContainer;
	kAffectFlagContainer.CopyInstance(m_kAffectFlagContainer);

	DWORD dwVID = GetVirtualID();
	DWORD dwRace = GetRace();
	DWORD eHair = GetPart(CRaceData::PART_HAIR);
	#ifdef ENABLE_SASH_SYSTEM
	DWORD dwSash = GetPart(CRaceData::PART_SASH);
	#endif

	DWORD eWeapon = GetPart(CRaceData::PART_WEAPON);
	float fRot = GetRotation();
	float fAdvRot = GetAdvancingRotation();

	if (IsWalking())
		EndWalking();

	// 2004.07.25.myevan.����Ʈ �� �ٴ� ����
	//////////////////////////////////////////////////////
	__ClearAffects();
	//////////////////////////////////////////////////////

	if (!SetRace(dwRace))
	{
		TraceError("CPythonCharacterManager::ChangeArmor - SetRace VID[%d] Race[%d] ERROR", dwVID, dwRace);
		return false;
	}

	SetArmor(dwArmor);
	SetHair(eHair);
	#ifdef ENABLE_SASH_SYSTEM
	SetSash(dwSash);
	#endif
	SetWeapon(eWeapon);
#ifdef ENABLE_AURA_SYSTEM
	DWORD eAura = GetPart(CRaceData::PART_AURA);
	SetAura(eAura);
#endif
	SetRotation(fRot);
	SetAdvancingRotation(fAdvRot);

	__AttachHorseSaddle();

	RefreshState(CRaceMotionData::NAME_WAIT, TRUE);

	// 2004.07.25.myevan.����Ʈ �� �ٴ� ����
	/////////////////////////////////////////////////
	SetAffectFlagContainer(kAffectFlagContainer);
	/////////////////////////////////////////////////

	CActorInstance::IEventHandler& rkEventHandler=GetEventHandlerRef();
	rkEventHandler.OnChangeShape();

	return true;
}

bool CInstanceBase::__IsShapeAnimalWear()
{
	if (100 == GetShape() ||
		101 == GetShape() ||
		102 == GetShape() ||
		103 == GetShape())
		return true;

	return false;
}

DWORD CInstanceBase::__GetRaceType()
{
	return m_eRaceType;
}


void CInstanceBase::RefreshState(DWORD dwMotIndex, bool isLoop)
{
	DWORD dwPartItemID = m_GraphicThingInstance.GetPartItemID(CRaceData::PART_WEAPON);

	BYTE byItemType = 0xff;
	BYTE bySubType = 0xff;

	CItemManager & rkItemMgr = CItemManager::Instance();
	CItemData * pItemData;

	if (rkItemMgr.GetItemDataPointer(dwPartItemID, &pItemData))
	{
		byItemType = pItemData->GetType();
		bySubType = pItemData->GetWeaponType();
#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
		// Costume weapons store the real subtype in value3 — GetWeaponType is wrong
		// and left mounted PCs on bare MODE_HORSE (missing seat WAIT → T-pose).
		if (byItemType == CItemData::ITEM_TYPE_COSTUME
			&& pItemData->GetSubType() == CItemData::COSTUME_WEAPON)
			bySubType = (BYTE)pItemData->GetValue(3);
#endif
	}

	if (IsPoly())
	{
		SetMotionMode(CRaceMotionData::MODE_GENERAL);
	}
	else if (IsWearingDress())
	{
		SetMotionMode(CRaceMotionData::MODE_WEDDING_DRESS);
	}
	else if (IsHoldingPickAxe())
	{
		if (m_kHorse.IsMounting())
		{
			SetMotionMode(CRaceMotionData::MODE_HORSE);
		}
		else
		{
			SetMotionMode(CRaceMotionData::MODE_GENERAL);
		}
	}
	else if (CItemData::ITEM_TYPE_ROD == byItemType)
	{
		if (m_kHorse.IsMounting())
		{
			SetMotionMode(CRaceMotionData::MODE_HORSE);
		}
		else
		{
			SetMotionMode(CRaceMotionData::MODE_FISHING);
		}
	}
#ifdef ENABLE_STANDING_MOUNT
	else if (m_kHorse.IsMounting() && !m_kHorse.IsHoverBoard())
#else
	else if (m_kHorse.IsMounting())
#endif
	{
		switch (bySubType)
		{
			case CItemData::WEAPON_SWORD:
				SetMotionMode(CRaceMotionData::MODE_HORSE_ONEHAND_SWORD);
				break;

			case CItemData::WEAPON_TWO_HANDED:
				SetMotionMode(CRaceMotionData::MODE_HORSE_TWOHAND_SWORD); // Only Warrior
				break;

			case CItemData::WEAPON_DAGGER:
				SetMotionMode(CRaceMotionData::MODE_HORSE_DUALHAND_SWORD); // Only Assassin
				break;

			case CItemData::WEAPON_FAN:
				SetMotionMode(CRaceMotionData::MODE_HORSE_FAN); // Only Shaman
				break;

			case CItemData::WEAPON_BELL:
				SetMotionMode(CRaceMotionData::MODE_HORSE_BELL); // Only Shaman
				break;

			case CItemData::WEAPON_BOW:
				SetMotionMode(CRaceMotionData::MODE_HORSE_BOW); // Only Shaman
				break;
#ifdef ENABLE_WOLFMAN_CHARACTER
			case CItemData::WEAPON_CLAW:
				SetMotionMode(CRaceMotionData::MODE_HORSE_CLAW); // Only Wolfman
				break;
#endif
			default:
				SetMotionMode(CRaceMotionData::MODE_HORSE);
				break;
		}
	}
#ifdef ENABLE_STANDING_MOUNT
	else if (m_kHorse.IsMounting() && m_kHorse.IsHoverBoard())
	{
		switch (bySubType)
		{
			case CItemData::WEAPON_SWORD:
				SetMotionMode(CRaceMotionData::MODE_HORSE_STAND_SWORD);
				break;

			case CItemData::WEAPON_TWO_HANDED:
				SetMotionMode(CRaceMotionData::MODE_HORSE_STAND_TWOHAND_SWORD);
				break;

			case CItemData::WEAPON_DAGGER:
				SetMotionMode(CRaceMotionData::MODE_HORSE_STAND_DUALHAND_SWORD);
				break;

			case CItemData::WEAPON_FAN:
				SetMotionMode(CRaceMotionData::MODE_HORSE_STAND_FAN);
				break;

			case CItemData::WEAPON_BELL:
				SetMotionMode(CRaceMotionData::MODE_HORSE_STAND_BELL);
				break;

			case CItemData::WEAPON_BOW:
				SetMotionMode(CRaceMotionData::MODE_HORSE_STAND_BOW);
				break;

			default:
				SetMotionMode(CRaceMotionData::MODE_HORSE_STAND);
				break;
		}
	}
#endif
	else
	{
		switch (bySubType)
		{
			case CItemData::WEAPON_SWORD:
				SetMotionMode(CRaceMotionData::MODE_ONEHAND_SWORD);
				break;

			case CItemData::WEAPON_TWO_HANDED:
				SetMotionMode(CRaceMotionData::MODE_TWOHAND_SWORD); // Only Warrior
				break;

			case CItemData::WEAPON_DAGGER:
				SetMotionMode(CRaceMotionData::MODE_DUALHAND_SWORD); // Only Assassin
				break;

			case CItemData::WEAPON_BOW:
				if (m_awPart[CRaceData::PART_ARROW_TYPE] == CItemData::WEAPON_QUIVER )
					SetMotionMode(CRaceMotionData::MODE_BOW_SPECIAL);
				else
					SetMotionMode(CRaceMotionData::MODE_BOW);

				//SetMotionMode(CRaceMotionData::MODE_BOW); // Only Assassin
				break;

			case CItemData::WEAPON_FAN:
				SetMotionMode(CRaceMotionData::MODE_FAN); // Only Shaman
				break;

			case CItemData::WEAPON_BELL:
				SetMotionMode(CRaceMotionData::MODE_BELL); // Only Shaman
				break;
#ifdef ENABLE_WOLFMAN_CHARACTER
			case CItemData::WEAPON_CLAW:
				SetMotionMode(CRaceMotionData::MODE_CLAW); // Only Wolfman
				break;
#endif
			case CItemData::WEAPON_ARROW:
			case CItemData::WEAPON_QUIVER:
			default:
				SetMotionMode(CRaceMotionData::MODE_GENERAL);
				break;
		}
	}

	{
		const float fBlend = (m_fRefreshMotionBlendTime >= 0.0f) ? m_fRefreshMotionBlendTime : 0.1f;
		m_fRefreshMotionBlendTime = -1.0f;
		if (isLoop)
			m_GraphicThingInstance.InterceptLoopMotion(dwMotIndex, fBlend);
		else
			m_GraphicThingInstance.InterceptOnceMotion(dwMotIndex, fBlend);
	}

	RefreshActorInstance();
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Device

void CInstanceBase::RegisterBoundingSphere()
{
	// Always deform before cull register - stones used to skip this and kept a
	// stale/empty sphere, then Hide until the camera moved.
	m_GraphicThingInstance.DeformNoSkin();
	m_GraphicThingInstance.RegisterBoundingSphere();
}

bool CInstanceBase::CreateDeviceObjects()
{
	return m_GraphicThingInstance.CreateDeviceObjects();
}

void CInstanceBase::DestroyDeviceObjects()
{
	m_GraphicThingInstance.DestroyDeviceObjects();
}

void CInstanceBase::__AttachBossEffect()
{
	if (!__IsExistMainInstance())
		return;

	CInstanceBase* pkInstMain = __GetMainInstancePtr();

	if (IsWarp())
		return;
	if (IsObject())
		return;
	if (IsFlag())
		return;
	if (IsResource())
		return;

	__EffectContainer_AttachEffect(EFFECT_BOSS);
}

void CInstanceBase::Destroy()
{
	DetachTextTail();
#ifdef ENABLE_GAME_STATISTICS
	DetachTitleEffect();
	m_bTitleIndex = 0;
#endif

	// Light dismount only — full DismountHorse() Refresh is unsafe during teardown.
	if (m_kHorse.IsMounting())
		__DetachHorseSaddle();
	m_GraphicThingInstance.MountHorse(NULL);
	m_kHorse.Destroy();

	m_kQue_kCmdNew.clear();

	__EffectContainer_Destroy();
	__StoneSmoke_Destroy();

	if (__IsMainInstance())
		__ClearMainInstance();

	m_GraphicThingInstance.Destroy();

	__Initialize();
}

void CInstanceBase::__InitializeRotationSpeed()
{
	SetRotationSpeed(c_fDefaultRotationSpeed);
}

void CInstanceBase::__Warrior_Initialize()
{
	m_kWarrior.m_dwGeomgyeongEffect=0;
}

void CInstanceBase::__Initialize()
{
	__Warrior_Initialize();
	__StoneSmoke_Inialize();
	__EffectContainer_Initialize();
	__InitializeRotationSpeed();

#ifdef ENABLE_FLY_MOUNT
	m_iFlyRefreshTime = 0;
	m_fLastFlyingHeight = 0.0f;
#endif
	m_fRefreshMotionBlendTime = -1.0f;

	SetEventHandler(CActorInstance::IEventHandler::GetEmptyPtr());

	m_kAffectFlagContainer.Clear();

	m_dwLevel = 0;
	m_dwGuildID = 0;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	m_dwNewIsGuildName = 0;
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	m_dwConquerorLevel = 0;
#endif
	m_dwEmpireID = 0;
#ifdef ENABLE_AURA_SYSTEM
	m_auraRefineEffect = 0;
#endif
	m_eType = 0;
	m_eRaceType = 0;
	m_eShape = 0;
	m_dwRace = 0;
	m_dwVirtualNumber = 0;
#ifdef __BUFFI_SUPPORT__
	m_bIsBuffi = false;
#endif
	m_dwBaseCmdTime=0;
	m_dwBaseChkTime=0;
	m_dwSkipTime=0;

	m_GraphicThingInstance.Initialize();

	m_bMetinStaticXformReady = false;
	m_bMetinNeedXform = true;
	m_bMobSpecularCleared = false;
	m_bCrowdAniCapEnemyCleared = false;
	m_dwDeadDeformFrames = 0;
#ifdef STONE_SCALE
	m_fLastStoneScale = -1.0f;
#endif

	m_dwAdvActorVID=0;
	m_dwLastDmgActorVID=0;

	m_nAverageNetworkGap=0;
	m_dwNextUpdateHeightTime=0;

	// Moving by keyboard
	m_iRotatingDirection = DEGREE_DIRECTION_SAME;
	m_CanSelect = true;
	// Moving by mouse
	m_isTextTail = FALSE;
	m_isGoing = FALSE;
	NEW_SetSrcPixelPosition(TPixelPosition(0, 0, 0));
	NEW_SetDstPixelPosition(TPixelPosition(0, 0, 0));

	m_kPPosDust = TPixelPosition(0, 0, 0);
	memset(m_adwDustEffectIDs, 0, sizeof(m_adwDustEffectIDs));
	m_bDustEffectCursor = 0;


	m_kQue_kCmdNew.clear();

	m_dwLastComboIndex = 0;

	m_swordRefineEffectRight = 0;
	m_swordRefineEffectLeft = 0;
	m_armorRefineEffect[0] = 0;
	m_armorRefineEffect[1] = 0;
	#ifdef ENABLE_SASH_SYSTEM
	m_dwSashEffect = 0;
	#endif
	m_sAlignment = 0;
	m_byPKMode = 0;
#ifdef ENABLE_PLAYTIME_ICON
	m_dwPlayTime = 0;
#endif
#ifdef __ACHIEVEMENT__
	m_wAchievementTitle = 0;
	m_bAchievementCustomTitleStatus = 0;
	memset(m_szAchievementCustomTitle, 0, sizeof(m_szAchievementCustomTitle));
	m_bAchievementCustomTitleText[0] = 255;
	m_bAchievementCustomTitleText[1] = 255;
	m_bAchievementCustomTitleText[2] = 255;
	m_bAchievementCustomTitleOutline[0] = 0;
	m_bAchievementCustomTitleOutline[1] = 0;
	m_bAchievementCustomTitleOutline[2] = 0;
	m_bAchievementCustomTitleOutline[3] = 255;
#endif
#ifdef ENABLE_GAME_STATISTICS
	m_bTitleIndex = 0;
	m_dwTitleEffectID = 0;
#endif
	m_isKiller = false;
	m_isPartyMember = false;
#ifdef ENABLE_AFK_SYSTEM
	m_isAfk = false;
#endif

	m_bEnableTCPState = TRUE;

	m_stName = "";
#if defined(WJ_COMBAT_ZONE)
	combat_zone_rank = 0;
	combat_zone_points = 0;
#endif
#ifdef __FATAL_FURY__
	m_iFFTeamIndex = 0;
	m_bFFCanAttack = false;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	m_stLanguage = CPythonApplication::LOCALE_DEFAULT;
#endif
	memset(m_awPart, 0, sizeof(m_awPart));
	memset(m_adwCRCAffectEffect, 0, sizeof(m_adwCRCAffectEffect));
	//memset(m_adwCRCEmoticonEffect, 0, sizeof(m_adwCRCEmoticonEffect));
	memset(&m_kMovAfterFunc, 0, sizeof(m_kMovAfterFunc));

	m_bDamageEffectType = false;
	m_dwDuelMode = DUEL_NONE;
	m_dwEmoticonTime = 0;
	m_IsAlwaysRender = false;
#ifdef ELEMENT_SPELL_WORLDARD
	m_dwElementsEffect = 0;
	m_swordElementEffectRight = 0;
	m_swordElementEffectLeft = 0;
#endif
#ifdef ENABLE_SHINING_SYSTEM
	for (int i = 0; i < CHR_SHINING_NUM; i++) {
		m_dwShining[i] = 0;
	}
	m_armorShining = 0;
	m_swordShiningRight = 0;
	m_swordShiningLeft = 0;
	m_specialShining = 0;
#endif

#ifdef ENABLE_SHINING_TABLE_SYSTEM
	__ClearWeaponShiningEffect(false);
	__ClearArmorShiningEffect(false);
	__ClearAcceShiningEffect(false);
#endif

#ifdef ENABLE_SKILL_COLOR_SYSTEM
	memset(m_dwSkillColor, 0, sizeof(m_dwSkillColor));
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	memset(m_dwEffectColor, 0, sizeof(m_dwEffectColor));
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	m_dwWeaponTraceColor = 0;
#endif
#ifdef __SKILL_COSTUME__
	memset(m_bSkillMotion, 0, sizeof(m_bSkillMotion));
#endif

}

CInstanceBase::CInstanceBase()
{
	__Initialize();
}

CInstanceBase::~CInstanceBase()
{
	Destroy();
}


void CInstanceBase::GetBoundBox(Vector3 * vtMin, Vector3 * vtMax)
{
	m_GraphicThingInstance.GetBoundBox(vtMin, vtMax);
}

#ifdef ELEMENT_SPELL_WORLDARD

void CInstanceBase::SetElementEffect(BYTE wElementsEffect)
{
	if (m_dwElementsEffect < 0)
		return;

	m_dwElementsEffect = wElementsEffect;
}

BYTE CInstanceBase::GetElementEffect()
{
	if (m_dwElementsEffect < 0)
		return 0;

	return m_dwElementsEffect;
}

void CInstanceBase::ClearElementEffect()
{
	if (m_swordElementEffectRight)
	{
		__DetachEffect(m_swordElementEffectRight);
		m_swordElementEffectRight = 0;
	}
	if (m_swordElementEffectLeft)
	{
		__DetachEffect(m_swordElementEffectLeft);
		m_swordElementEffectLeft = 0;
	}
}


void CInstanceBase::AttachElementEffect(CItemData* pItem)
{

	ClearElementEffect();


	if (GetElementEffect() != 0){
		switch(pItem->GetSubType())
		{
			case CItemData::WEAPON_DAGGER:
				m_swordElementEffectRight = EFFECT_ELEMENTS_WEAPON+EFFECT_ELEMENTS_SMALLSWORD+GetElementEffect();
				m_swordElementEffectLeft = EFFECT_ELEMENTS_WEAPON+EFFECT_ELEMENTS_SMALLSWORD_LEFT+GetElementEffect();
				break;
			case CItemData::WEAPON_FAN:
				m_swordElementEffectRight = EFFECT_ELEMENTS_WEAPON+EFFECT_ELEMENTS_FANBELL+GetElementEffect();
				break;
			case CItemData::WEAPON_ARROW:
			case CItemData::WEAPON_QUIVER:
			case CItemData::WEAPON_BELL:
				m_swordElementEffectRight = EFFECT_ELEMENTS_WEAPON+EFFECT_ELEMENTS_SMALLSWORD+GetElementEffect();
				break;
			case CItemData::WEAPON_BOW:
				m_swordElementEffectRight = EFFECT_ELEMENTS_WEAPON+EFFECT_ELEMENTS_BOW+GetElementEffect();
				break;
#ifdef ENABLE_WOLFMAN_CHARACTER
			case CItemData::WEAPON_CLAW:
				m_swordElementEffectRight = EFFECT_ELEMENTS_WEAPON + EFFECT_ELEMENTS_CLAW + GetElementEffect();
				m_swordElementEffectLeft = EFFECT_ELEMENTS_WEAPON + EFFECT_ELEMENTS_CLAW_LEFT + GetElementEffect();
				break;
#endif
			default:
				m_swordElementEffectRight = EFFECT_ELEMENTS_WEAPON+EFFECT_ELEMENTS_SWORD+GetElementEffect();
		}

		if (m_swordElementEffectRight)
			m_swordElementEffectRight = __AttachEffect(m_swordElementEffectRight);
		if (m_swordElementEffectLeft)
			m_swordElementEffectLeft = __AttachEffect(m_swordElementEffectLeft);
	}
}


#endif

BOOL CInstanceBase::IsMount()
{
	return m_GraphicThingInstance.IsMount();
}

BOOL CInstanceBase::IsGroundMountEntity()
{
	if (IsPC())
		return FALSE;
	if (m_GraphicThingInstance.IsMount())
		return TRUE;
	if (GetInstanceType() == CActorInstance::TYPE_HORSE)
		return TRUE;
	if (CActorInstance::IsMountRace(GetRace()))
		return TRUE;
	// Costume / proto mounts missing from IsMountRace still twin if faded on ride.
	if (GetMountLevelByVnum(GetRace(), true) != MOUNT_TYPE_NONE)
		return TRUE;
	if (GetMountLevelByVnum(GetRace(), false) != MOUNT_TYPE_NONE)
		return TRUE;
	return FALSE;
}

#ifdef ENABLE_GRAPHIC_ON_OFF
BOOL CInstanceBase::IsShop()
{
	const DWORD dwRace = GetRace();
	return dwRace >= 30000 && dwRace <= 30007;
}
#endif

#ifdef ENABLE_NEW_PET_SYSTEM
BOOL CInstanceBase::IsPet()
{
	return m_GraphicThingInstance.IsPet();
}
BOOL CInstanceBase::IsNewPet()
{
	return m_GraphicThingInstance.IsNewPet();
}
void CInstanceBase::RefreshModelScale()
{
	if (IsNewPet())
	{
		float fScale = static_cast<float>((float(m_dwLevel + 70) * 0.8f) / 100.0f);
		m_GraphicThingInstance.SetScale(fScale, fScale, fScale, true);
		//m_GraphicThingInstance.SetScaleWorld(fScale, fScale, fScale);
	}
}
#endif
#ifdef ENABLE_AURA_SYSTEM
void CInstanceBase::ChangeAura(DWORD eAura)
{
	if (!IsPC()&& !IsBuffi())
		return;
	if (m_GraphicThingInstance.GetPartItemID(CRaceData::PART_AURA) != eAura)
		SetAura(eAura);
}

bool CInstanceBase::SetAura(DWORD eAura)
{
	if ((!IsPC()&& !IsBuffi()) || IsPoly() || __IsShapeAnimalWear())
		return false;

	// schimb?m mesh-ul de aur? (aripile / modelul)
	m_GraphicThingInstance.ChangePart(CRaceData::PART_AURA, eAura);

	// IMPORTANT: la orice schimbare de aur?, scoatem efectul vechi
	if (m_auraRefineEffect)
	{
		__DetachEffect(m_auraRefineEffect);
		m_auraRefineEffect = 0;
	}

	if (!eAura)
	{
		m_awPart[CRaceData::PART_AURA] = 0;
		return true;
	}

	CItemData* pItemData;
	if (!CItemManager::Instance().GetItemDataPointer(eAura, &pItemData))
	{
		m_awPart[CRaceData::PART_AURA] = 0;
		return true;
	}

	BYTE byRace = (BYTE)GetRace();
	BYTE byJob  = (BYTE)RaceToJob(byRace);
	BYTE bySex  = (BYTE)RaceToSex(byRace);

	Vector3 v3MeshScale = pItemData->GetAuraMeshScaleVector(byJob, bySex);
	float fParticleScale    = pItemData->GetAuraParticleScale(byJob, bySex);

	DWORD dwEffectID = pItemData->GetAuraEffectID();
	if (dwEffectID) // dac? itemul are efect setat
	{
		m_auraRefineEffect = m_GraphicThingInstance.AttachEffectByID(
			0, "Bip01 Spine2", dwEffectID, NULL, fParticleScale, &v3MeshScale);
	}

	m_awPart[CRaceData::PART_AURA] = eAura;
	return true;
}
#endif

#ifdef ENABLE_DEFENSAWESHIP
BOOL CInstanceBase::IsHydraNPC()
{
	switch (m_dwVirtualNumber)
	{
		case 6801:
			return TRUE;
	}
	return FALSE;
}
#endif
#ifdef ENABLE_SHINING_SYSTEM
void CInstanceBase::SetShining(BYTE num, DWORD dwShining)
{
	if (m_dwShining[num] == dwShining || dwShining < 0)
		return;

	CItemManager::Instance().SelectItemData(dwShining);
	CItemData* pItemData = CItemManager::Instance().GetSelectedItemDataPointer();

	if (pItemData && pItemData->GetType() == CItemData::ITEM_TYPE_SHINING || dwShining == 0)
	{
		m_dwShining[num] = dwShining;
		if (!AttachShiningEffect(m_awPart[CRaceData::PART_WEAPON]))
			TraceError("Error with shining attachment");
	}
}
INT CInstanceBase::__GetShiningEffect(WORD slot)
{
	if (m_dwShining[slot] == 0)
		return -1;

	CItemManager::Instance().SelectItemData(m_dwShining[slot]);
	CItemData* pItemData = CItemManager::Instance().GetSelectedItemDataPointer();

	if (pItemData && pItemData->GetType() == CItemData::ITEM_TYPE_SHINING)
	{
		return pItemData->GetValue(0);
	}
	return -1;
}

bool CInstanceBase::ClearShiningEffect()
{

	if (m_swordShiningLeft)
		__DetachEffect(m_swordShiningLeft);
	if (m_swordShiningRight)
		__DetachEffect(m_swordShiningRight);
	if (m_armorShining)
		__DetachEffect(m_armorShining);
	if (m_specialShining)
		__DetachEffect(m_specialShining);

	m_swordShiningLeft = 0;
	m_swordShiningRight = 0;
	m_armorShining = 0;
	m_specialShining = 0;
	return true;
}

bool CInstanceBase::AttachShiningEffect(DWORD dwWeapon)
{
	CItemData* pItemData = NULL;
	if (!ClearShiningEffect())
		TraceError("Error while clear shining");

	DWORD weaponVnum = m_awPart[CRaceData::PART_WEAPON];
	CItemData* pItem;
	if (weaponVnum > 0)
	{
		CItemManager::Instance().SelectItemData(weaponVnum);
		pItem = CItemManager::Instance().GetSelectedItemDataPointer();
	}
	else
		pItem = NULL;

	for (int i = 0; i < CHR_SHINING_NUM; i++)
	{
		if (__GetShiningEffect(i) >= 0)
		{
			if (i == 0)
			{
				if (pItem)
				{

					if (pItem->GetType() == CItemData::ITEM_TYPE_WEAPON)
					{
						switch (pItem->GetSubType())
						{
						case CItemData::WEAPON_DAGGER:
						//case CItemData::WEAPON_POLE://elf
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_DAGGER_R + __GetShiningEffect(i);
							m_swordShiningLeft = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_DAGGER_L + __GetShiningEffect(i);
							break;
						//case CItemData::WEAPON_CLAW:
						//	m_swordShiningRight[i] = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_FAN + __GetShiningEffect(i);
						//	m_swordShiningLeft[i] = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_FAN + 10 + __GetShiningEffect(i);
						case CItemData::WEAPON_FAN:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_FAN + __GetShiningEffect(i);
							break;
						case CItemData::WEAPON_BELL:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_BELL + __GetShiningEffect(i);
							break;
						case CItemData::WEAPON_TWO_HANDED:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_TWO_HANDED + __GetShiningEffect(i);
							break;
						case CItemData::WEAPON_BOW:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_BOW + __GetShiningEffect(i);
							break;
						default:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_SWORD + __GetShiningEffect(i);
						}
					}
					else if (pItem->GetType() == CItemData::ITEM_TYPE_COSTUME)
					{
						switch (pItem->GetValue(3))
						{
						case CItemData::WEAPON_DAGGER:
						//case CItemData::WEAPON_POLE://elf
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_DAGGER_R + __GetShiningEffect(i);
							m_swordShiningLeft = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_DAGGER_L + __GetShiningEffect(i);
							break;
						//case CItemData::WEAPON_CLAW:
						//	m_swordShiningRight[i] = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_FAN + __GetShiningEffect(i);
						//	m_swordShiningLeft[i] = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_FAN + 10 + __GetShiningEffect(i);
						case CItemData::WEAPON_FAN:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_FAN + __GetShiningEffect(i);
							break;
						case CItemData::WEAPON_BELL:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_BELL + __GetShiningEffect(i);
							break;
						case CItemData::WEAPON_TWO_HANDED:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_TWO_HANDED + __GetShiningEffect(i);
							break;
						case CItemData::WEAPON_BOW:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_BOW + __GetShiningEffect(i);
							break;
						default:
							m_swordShiningRight = EFFECT_SHINING_WEAPON + EFFECT_SHINING_WEAPON_SWORD + __GetShiningEffect(i);
						}
					}
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
					DWORD* pEffectColor = m_dwEffectColor[i];
#else
					DWORD* pEffectColor = NULL;
#endif
					if (m_swordShiningRight)
						m_swordShiningRight = __AttachEffect(m_swordShiningRight, 1.0f, pEffectColor);

					if (m_swordShiningLeft)
						m_swordShiningLeft = __AttachEffect(m_swordShiningLeft, 1.0f, pEffectColor);
				}

			}
			else if (i == 1)
			{
				m_armorShining = EFFECT_SHINING_ARMOR + __GetShiningEffect(i);
				if (m_armorShining)
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
					m_armorShining = __AttachEffect(m_armorShining, 1.0f, m_dwEffectColor[i]);
#else
					m_armorShining = __AttachEffect(m_armorShining);
#endif
			}
			else if (i == 2)
			{
				m_specialShining = EFFECT_SHINING_SPECIAL + __GetShiningEffect(i);
				if (m_specialShining)
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
					m_specialShining = __AttachEffect(m_specialShining, 1.0f, m_dwEffectColor[i]);
#else
					m_specialShining = __AttachEffect(m_specialShining);
#endif
			}

		}
	}
	return true;
}
#endif


void CInstanceBase::AttachWikiAffect(DWORD effectIndex)
{	
	const DWORD newAffect = __AttachEffect(effectIndex);
	m_vecWikiEffects.push_back(newAffect);
}
#ifdef ENABLE_SHINING_SYSTEM
void CInstanceBase::SetShiningRender(DWORD slot, DWORD itemIndex)
{
	m_dwShining[slot] = itemIndex;
	AttachShiningEffect(m_awPart[CRaceData::PART_WEAPON]);
}
DWORD CInstanceBase::GetShiningData(BYTE slot)
{
	if (slot >= _countof(m_dwShining))
		return 0;
	return m_dwShining[slot];
}
#endif
void CInstanceBase::RemoveWikiAffect(DWORD effectIndex)
{
	const auto it = std::find(m_vecWikiEffects.begin(), m_vecWikiEffects.end(), effectIndex);
	if (it != m_vecWikiEffects.end())
	{
		__DetachEffect(effectIndex);
		m_vecWikiEffects.erase(it);
	}
}
void CInstanceBase::ClearWikiAffect()
{
#ifdef ENABLE_SHINING_SYSTEM
	memset(&m_dwShining, 0, sizeof(m_dwShining));
#endif
	for (const auto& effectIndex : m_vecWikiEffects)
		__DetachEffect(effectIndex);
	m_vecWikiEffects.clear();
}
bool CInstanceBase::SetMotionIndex(DWORD motionIndex)
{
	return m_GraphicThingInstance.InterceptOnceMotion(motionIndex);
}
void CInstanceBase::SetAlwaysRender(bool val)
{
	m_IsAlwaysRender = val;
	m_GraphicThingInstance.SetScale(1.0, 1.0, 1.0, true);
	// RT/wiki previews: keep graphic visible so Deform/Render are not gated by
	// frustum Hide (mesh skipped while attaching FX still paint).
	if (val)
		m_GraphicThingInstance.Show();
}
DWORD CInstanceBase::GetPartData(BYTE partIndex)
{
	if (partIndex >= _countof(m_awPart))
		return 0;
	return m_awPart[partIndex];
}

#ifdef ENABLE_PLAYTIME_ICON
void CInstanceBase::SetPlayTime(DWORD dwPlayTime)
{
	m_dwPlayTime = dwPlayTime;
	if (!m_isTextTail)
		return;

	DetachTextTail();
	AttachTextTail();
	RefreshTextTail();
}

DWORD CInstanceBase::GetPlayTime() const
{
	return m_dwPlayTime;
}

const char* CInstanceBase::GetMyTimeIcon() const
{
	const DWORD pHour = GetPlayTime() / 24;
	DWORD rutbe = pHour / 13;

	if (rutbe >= 54)
		rutbe = 54;

	if (rutbe == 0)
		rutbe = 1;

	char szPath[256];
	sprintf(szPath, "d:/ymir work/effect/etc/rutbeler/rutbe_%u.png", rutbe);
	m_stPlayTimeIcon = szPath;
	return m_stPlayTimeIcon.c_str();
}
#endif

#ifdef STONE_SCALE
void CInstanceBase::UpdateStoneScale()
{
	if (!IsStone())
		return;

	const float StoneScale = CPythonSystem::Instance().GetStoneScale();

	// Only rebuild TextTails if scale actually changed (avoid 300 alloc/free per frame with 100 stones)
	if (StoneScale != m_fLastStoneScale)
	{
		m_fLastStoneScale = StoneScale;
		m_GraphicThingInstance.SetScaleWorld(StoneScale, StoneScale, StoneScale);
		m_bMetinNeedXform = true;
		DetachTextTail();
		AttachTextTail();
		RefreshTextTail();
	}
}
#endif

#ifdef BOSS_SCALE_SYSTEM
void CInstanceBase::RefreshBossScale()
{
	if (IsAlwaysRender())
		return;

	float fRatio = 1 + CPythonSystem::Instance().GetBossScale();
	if (fRatio >= 2.0f)
		fRatio = 2.0f;
	else if (fRatio <= 1.0f)
		fRatio = 1.0f;

	// Only apply if scale actually changed (epsilon — exact == missed float drift and
	// re-ran RefreshActorInstance, stacking race auras).
	Vector3 TempVec = m_GraphicThingInstance.GetScale();
	constexpr float kEps = 0.001f;
	if (fabsf(fRatio - TempVec.x) < kEps
		&& fabsf(fRatio - TempVec.y) < kEps
		&& fabsf(fRatio - TempVec.z) < kEps)
		return;

	m_GraphicThingInstance.SetScaleWorld(fRatio, fRatio, fRatio);
	// Scale only — do NOT RefreshActorInstance (race EFFECT attach has no need to rebuild
	// on scale; that path was the wiki boss FX stack).
	DetachTextTail();
	AttachTextTail();
	RefreshTextTail();
}
#endif

#ifdef ENABLE_SHINING_TABLE_SYSTEM
void CInstanceBase::_GetShiningTableEffect(CItemData* pItem)
{
	bool removeRefineEffect = false; // fixed lightwork shining

	const auto& shiningPath = CItemManager::Instance().GetItemShiningPath(pItem->GetIndex());

	if (!shiningPath.has_value())
		return;

	if (pItem->GetType() == CItemData::ITEM_TYPE_WEAPON)
	{
		__ClearWeaponShiningEffect();

		if (removeRefineEffect)
		{
			__ClearWeaponRefineEffect();
		}

		if (pItem->GetSubType() == CItemData::WEAPON_BOW)
		{
			__AttachWeaponShiningEffect(shiningPath.value().c_str(), "PART_WEAPON_LEFT");
		}

		else
		{
			//Check for double sided weapons or fan which is attached on both sides when mounted.
			bool twoSidedWeapon = pItem->GetSubType() == CItemData::WEAPON_DAGGER || (IsMountingHorse() && pItem->GetSubType() == CItemData::WEAPON_FAN);
			if (twoSidedWeapon)
			{
				__AttachWeaponShiningEffect(shiningPath.value().c_str(), "PART_WEAPON_LEFT");
			}
			__AttachWeaponShiningEffect(shiningPath.value().c_str(), "PART_WEAPON");
		}
	}
#ifdef ENABLE_COSTUME_SYSTEM
	else if (pItem->GetType() == CItemData::ITEM_TYPE_COSTUME)
	{
#ifdef ENABLE_SASH_SYSTEM
		if (pItem->GetSubType() == CItemData::COSTUME_SASH
			|| pItem->GetSubType() == CItemData::COSTUME_NEW_SASH)
		{
			if (pItem->GetIndex() == 86057 || pItem->GetIndex() == 49073 || pItem->GetIndex() == 49074 || pItem->GetIndex() == 49067 || pItem->GetIndex() == 49068 || pItem->GetIndex() == 49069 || pItem->GetIndex() == 49070 || pItem->GetIndex() == 49071 || pItem->GetIndex() == 49072 || 
			pItem->GetIndex() == 49106 || pItem->GetIndex() == 49107 || pItem->GetIndex() == 49100 || pItem->GetIndex() == 49101 || pItem->GetIndex() == 49102 || pItem->GetIndex() == 49103 || pItem->GetIndex() == 49104 || pItem->GetIndex() == 49105
				)
			{
				__AttachAcceShiningEffect(shiningPath.value().c_str(), "Bip01 Spine2");
			}
			else
			{
				__ClearAcceShiningEffect();
			}
		}
#endif
		else if (pItem->GetSubType() == CItemData::COSTUME_BODY)
		{
			if (removeRefineEffect)
			{
				__ClearArmorRefineEffect();
			}

			__AttachArmorShiningEffect(shiningPath.value().c_str());
		}
#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
		else if (pItem->GetSubType() == CItemData::COSTUME_WEAPON)
		{
			__ClearWeaponShiningEffect();
			if (removeRefineEffect)
			{
				__ClearWeaponRefineEffect();
			}

			if (pItem->GetSubType() == CItemData::WEAPON_BOW)
			{
				__AttachWeaponShiningEffect(shiningPath.value().c_str(), "PART_WEAPON_LEFT");
			}
			else
			{
				bool twoSidedWeapon = pItem->GetValue(3) == CItemData::WEAPON_DAGGER || (IsMountingHorse() && pItem->GetValue(3) == CItemData::WEAPON_FAN);
				if (twoSidedWeapon)
				{
					__AttachWeaponShiningEffect(shiningPath.value().c_str(), "PART_WEAPON_LEFT");
				}
				if (pItem->GetValue(3) == CItemData::WEAPON_BOW)
					__AttachWeaponShiningEffect(shiningPath.value().c_str(), "PART_WEAPON_LEFT");
				else
					__AttachWeaponShiningEffect(shiningPath.value().c_str(), "PART_WEAPON");
			}
		}
#endif
	}
#endif
	else
	{
		if (removeRefineEffect)
		{
			__ClearArmorRefineEffect();
		}

		__AttachArmorShiningEffect(shiningPath.value().c_str());
	}
}

void CInstanceBase::__AttachWeaponShiningEffect(const char* effectFileName, const char* boneName)
{
	if (IsAffect(AFFECT_INVISIBILITY))
	{
		return;
	}


	CEffectManager::Instance().RegisterEffect(effectFileName, false, false);

	if (!strcmp(boneName, "PART_WEAPON"))
	{
		const char* c_szRightBoneName;
		m_GraphicThingInstance.GetAttachingBoneName(CRaceData::PART_WEAPON, &c_szRightBoneName);

		if (c_szRightBoneName == NULL)
			return;

		if (strcmp(c_szRightBoneName, ""))
		{
			m_weaponShiningEffects[0] = m_GraphicThingInstance.AttachEffectByName(0, c_szRightBoneName, effectFileName);
		}
	}
	else if (!strcmp(boneName, "PART_WEAPON_LEFT"))
	{
		const char* c_szLeftBoneName;
		m_GraphicThingInstance.GetAttachingBoneName(CRaceData::PART_WEAPON_LEFT, &c_szLeftBoneName);

		if (c_szLeftBoneName == NULL)
			return;

		if (strcmp(c_szLeftBoneName, ""))
		{
			m_weaponShiningEffects[1] = m_GraphicThingInstance.AttachEffectByName(0, c_szLeftBoneName, effectFileName);
		}
	}
	else
	{
		Tracef("Invalid partname for getting attaching bone name. %s - %s", effectFileName, boneName);
	}
}
void CInstanceBase::__AttachArmorShiningEffect(const char* effectFileName, const char* boneName)
{
	if (IsAffect(AFFECT_INVISIBILITY))
	{
		return;
	}

	if (!strcmp(boneName, ""))
	{
		Tracef("Empty bone name for attaching armor shining. Effect Index: %i, EffectFileName: %s", 0, effectFileName);
		return;
	}

	CEffectManager::Instance().RegisterEffect(effectFileName, false, false);
	m_armorShiningEffects = m_GraphicThingInstance.AttachEffectByName(0, boneName, effectFileName);
}

#ifdef ENABLE_SASH_SYSTEM
void CInstanceBase::__AttachAcceShiningEffect(const char* effectFileName, const char* boneName)
{
	if (IsAffect(AFFECT_INVISIBILITY))
	{
		return;
	}

	if (!strcmp(boneName, ""))
	{
		Tracef("Empty bone name for attaching acce shining. Effect Index: %i, EffectFileName: %s", 0, effectFileName);
		return;
	}

	CEffectManager::Instance().RegisterEffect(effectFileName, false, false);
	m_AcceShiningEffects = m_GraphicThingInstance.AttachEffectByName(0, boneName, effectFileName); // maybe related with parent index?
}
#endif

void CInstanceBase::__ClearWeaponShiningEffect(bool detaching)
{
	if (detaching)
	{
		if (m_weaponShiningEffects[0])
		{
			__DetachEffect(m_weaponShiningEffects[0]);
		}
		if (m_weaponShiningEffects[1])
		{
			__DetachEffect(m_weaponShiningEffects[1]);
		}
	}
	memset(&m_weaponShiningEffects, 0, sizeof(m_weaponShiningEffects));
}

void CInstanceBase::__ClearArmorShiningEffect(bool detaching)
{
	if (detaching)
	{
		__DetachEffect(m_armorShiningEffects);
	}
	m_armorShiningEffects = 0;
}

#ifdef ENABLE_SASH_SYSTEM
void CInstanceBase::__ClearAcceShiningEffect(bool detaching)
{
	if (detaching)
	{
		__DetachEffect(m_AcceShiningEffects);
	}

	m_AcceShiningEffects = 0;
}
#endif
#endif

#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
bool CInstanceBase::ChangeStoneShape(DWORD dwRace, int iShape)
{
	m_dwRace = dwRace;

	if (!m_GraphicThingInstance.SetRace(dwRace))
		return false;

	m_GraphicThingInstance.SetShape(iShape);

	DWORD eSmoke;
	if (m_kAffectFlagContainer.IsSet(STONE_SMOKE8))
		eSmoke = 3;
	else if (m_kAffectFlagContainer.IsSet(STONE_SMOKE5) | m_kAffectFlagContainer.IsSet(STONE_SMOKE6) | m_kAffectFlagContainer.IsSet(STONE_SMOKE7))
		eSmoke = 2;
	else if (m_kAffectFlagContainer.IsSet(STONE_SMOKE2) | m_kAffectFlagContainer.IsSet(STONE_SMOKE3) | m_kAffectFlagContainer.IsSet(STONE_SMOKE4))
		eSmoke = 1;
	else
		eSmoke = 0;

	__StoneSmoke_Destroy();
	__StoneSmoke_Create(eSmoke);

	m_GraphicThingInstance.RefreshActorInstance();
	Refresh(CRaceMotionData::NAME_SPAWN, false);
	m_GraphicThingInstance.SetMotionAtEnd();
	m_GraphicThingInstance.SkipMotionEventsToEnd();

	m_GraphicThingInstance.InvalidateRestWorldPose();
	m_bMetinNeedXform = true;
	m_bMetinStaticXformReady = false;

	return true;
}

void CInstanceBase::SetColorOperation(DWORD dwColor)
{
	SetModulateRenderMode();
	SetAddColor(dwColor);
}

void CInstanceBase::ResetRaceDataStoneShapeEvent()
{
	m_GraphicThingInstance.ResetRaceDataStoneShapeEvent();
}

bool CInstanceBase::SetRaceDataStoneShapeEvent(DWORD dwRace)
{
	return m_GraphicThingInstance.SetRaceDataStoneShapeEvent(dwRace);
}
#endif

#ifdef ENABLE_ITEM_STICKER_SYSTEM
namespace
{
	struct SWeaponStickerVertex
	{
		float x, y, z;
		DWORD color;
		float u, v;
	};

	CGrannyModelInstance* GetActorPartModelInstance(CActorInstance& rkActor, DWORD dwPart)
	{
		if (dwPart >= rkActor.GetLODControllerCount())
			return NULL;

		CGrannyLODController* pPartLOD = rkActor.GetLODControllerPointer(dwPart);
		if (!pPartLOD || !pPartLOD->isModelInstance())
			return NULL;

		return pPartLOD->GetModelInstance();
	}

	bool ComputeEquippedPartStickerAnchor(CActorInstance& rkActor, DWORD dwPart, const TItemStickerData& stickerData,
		Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize)
	{
		if (!pAnchor || !pTangent || !pBitangent || !pHalfSize)
			return false;

		CGrannyModelInstance* pPartModel = GetActorPartModelInstance(rkActor, dwPart);
		if (!pPartModel)
			return false;

		bool bOk = false;
		if (StickerMeshUtil::IsMeshSurfaceId(stickerData.dwSurfaceId))
		{
			bOk = StickerMeshUtil::ComputeDecalFrame(pPartModel,
				stickerData.dwSurfaceId,
				stickerData.wU,
				stickerData.wV,
				stickerData.wScale,
				pAnchor, pTangent, pBitangent, pHalfSize);
		}
		else
		{
			Vector3 vOrig;
			Vector3 vDir;
			if (!StickerMeshUtil::BuildPartScreenPickRay(rkActor, dwPart,
				stickerData.wU, stickerData.wV, vOrig, vDir))
			{
				return false;
			}

			bOk = StickerMeshUtil::ComputeDecalFrameFromRay(pPartModel, vOrig, vDir, NULL,
				pAnchor, pTangent, pBitangent, pHalfSize);
		}

		if (!bOk)
			return false;

		// Placement-time flip bit: keep sticker on the clicked face, independent of camera.
		if (StickerFlipNormal(stickerData.dwFlags))
			*pBitangent = -(*pBitangent);

		return true;
	}

	bool ComputeEquippedWeaponStickerAnchor(CActorInstance& rkActor, const TItemStickerData& stickerData,
		Vector3* pAnchor, Vector3* pTangent, Vector3* pBitangent, float* pHalfSize)
	{
		return ComputeEquippedPartStickerAnchor(rkActor, CRaceData::PART_WEAPON, stickerData,
			pAnchor, pTangent, pBitangent, pHalfSize);
	}

	void FillStickerDrawVertices(CGrannyModelInstance* pModelInstance,
		const Vector3& vAnchor,
		const Vector3& vTangent,
		const Vector3& vBitangent,
		const Vector3& vNormal,
		float fHalfSize,
		float fBias,
		DWORD dwFlags,
		DWORD diffuse,
		std::vector<SWeaponStickerVertex>& outVerts)
	{
		outVerts.clear();

		std::vector<StickerMeshUtil::SDecalVertex> decalVerts;
		const bool bMultiTri = StickerUseMultiTriRender(dwFlags);
		if (bMultiTri && pModelInstance && StickerMeshUtil::BuildMeshDecal(pModelInstance,
			vAnchor, vTangent, vBitangent, vNormal, fHalfSize, fBias, decalVerts))
		{
			StickerMeshUtil::ApplyStickerTextureUV(dwFlags, decalVerts);
			outVerts.reserve(decalVerts.size());
			for (size_t i = 0; i < decalVerts.size(); ++i)
			{
				SWeaponStickerVertex v;
				v.x = decalVerts[i].pos.x;
				v.y = decalVerts[i].pos.y;
				v.z = decalVerts[i].pos.z;
				v.color = diffuse;
				v.u = decalVerts[i].u;
				v.v = decalVerts[i].v;
				outVerts.push_back(v);
			}
			return;
		}

		const Vector3 vFlatAnchor = vAnchor + vNormal * fBias;
		StickerMeshUtil::BuildFlatDecalQuad(vFlatAnchor, vTangent, vBitangent, fHalfSize, decalVerts);
		StickerMeshUtil::ApplyStickerTextureUV(dwFlags, decalVerts);
		outVerts.reserve(decalVerts.size());
		for (size_t i = 0; i < decalVerts.size(); ++i)
		{
			SWeaponStickerVertex v;
			v.x = decalVerts[i].pos.x;
			v.y = decalVerts[i].pos.y;
			v.z = decalVerts[i].pos.z;
			v.color = diffuse;
			v.u = decalVerts[i].u;
			v.v = decalVerts[i].v;
			outVerts.push_back(v);
		}
	}

	void DrawStickerVertices(CGraphicTexture* pTexture, const std::vector<SWeaponStickerVertex>& vertices)
	{
		if (!pTexture || !pTexture->GetD3DTexture() || vertices.size() < 3)
			return;

		auto& state_manager = CStateManager::Instance();
		state_manager.SavePipelineState(PSTATE_BLENDENABLE, TRUE);
		state_manager.SavePipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		state_manager.SavePipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		state_manager.SavePipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		// Facing filter in BuildMeshDecal already keeps only the picked side.
		state_manager.SavePipelineState(PSTATE_CULLMODE, CULL_NONE);

		// Outside the sticker UV square: transparent (keeps multi-tri continuous, no clip cracks).
		state_manager.SaveSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_BORDER);
		state_manager.SaveSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_BORDER);
		state_manager.SaveSamplerState(0, SAMPLER_BORDERCOLOR, 0);
		state_manager.SaveSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
		state_manager.SaveSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);

		Matrix matIdentity;
		MatrixIdentity(&matIdentity);
		state_manager.SetMatrix(MATRIX_WORLD, &matIdentity);

		state_manager.SetTexture(0, pTexture->GetD3DTexture());
		state_manager.SetTexture(1, nullptr);

		const UINT primCount = static_cast<UINT>(vertices.size() / 3);
		state_manager.DrawDynamic(TOPOLOGY_TRIANGLELIST, primCount, &vertices[0], sizeof(SWeaponStickerVertex));

		state_manager.RestoreSamplerState(0, SAMPLER_MAGFILTER);
		state_manager.RestoreSamplerState(0, SAMPLER_MINFILTER);
		state_manager.RestoreSamplerState(0, SAMPLER_BORDERCOLOR);
		state_manager.RestoreSamplerState(0, SAMPLER_ADDRESSV);
		state_manager.RestoreSamplerState(0, SAMPLER_ADDRESSU);

		state_manager.RestorePipelineState(PSTATE_CULLMODE);
		state_manager.RestorePipelineState(PSTATE_DEPTHWRITEMASK);
		state_manager.RestorePipelineState(PSTATE_DESTBLEND);
		state_manager.RestorePipelineState(PSTATE_SRCBLEND);
		state_manager.RestorePipelineState(PSTATE_BLENDENABLE);
	}
}

void CInstanceBase::RenderWeaponSticker()
{
	if (!__CanRender())
		return;

	if (!IsPC())
		return;

	TItemStickerData stickerData;
	stickerData.Clear();

	if (__IsMainInstance())
	{
		CPythonPlayer::Instance().GetItemStickerData(TItemPos(INVENTORY, c_Costume_Slot_Weapon), 0, &stickerData);
	}
	else
	{
		return;
	}

	if (!stickerData.HasSticker())
		return;

	if (stickerData.bTargetType != STICKER_TARGET_COSTUME_WEAPON)
		return;

	CGraphicTexture* pTexture = CStickerCatalog::Instance().GetRenderTexture(stickerData.dwStickerVnum);
	if (!pTexture || !pTexture->GetD3DTexture())
		return;

	Vector3 vAnchor;
	Vector3 vTangent;
	Vector3 vBitangent;
	float fHalfSize = 0.0f;
	if (!ComputeEquippedWeaponStickerAnchor(m_GraphicThingInstance, stickerData, &vAnchor, &vTangent, &vBitangent, &fHalfSize))
		return;

	const float fScaleFactor = static_cast<float>(stickerData.wScale) / static_cast<float>(STICKER_DEFAULT_SCALE);
	fHalfSize *= fScaleFactor;

	const float fRotAngle = static_cast<float>(stickerData.wRotation) / static_cast<float>(STICKER_WORD_MAX) * 6.283185307f;
	Vector3 vTangentRot = vTangent;
	Vector3 vBitangentRot = vBitangent;

	Vector3 vNormal;
	Vec3Cross(&vNormal, &vTangent, &vBitangent);
	Vec3Normalize(&vNormal, &vNormal);

	if (fRotAngle != 0.0f)
	{
		Matrix matRot;
		MatrixRotationAxis(&matRot, &vNormal, fRotAngle);
		Vec3TransformNormal(&vTangentRot, &vTangent, &matRot);
		Vec3TransformNormal(&vBitangentRot, &vBitangent, &matRot);
	}

	const float fPitchDeg = StickerDecodePitchDegrees(stickerData.dwFlags);
	if (fPitchDeg != 0.0f)
	{
		Matrix matPitch;
		MatrixRotationAxis(&matPitch, &vTangentRot, fPitchDeg * (3.14159265f / 180.0f));
		Vec3TransformNormal(&vBitangentRot, &vBitangentRot, &matPitch);
	}

	const float fSurfaceBias = StickerDecodeSurfaceBias(stickerData.dwFlags);
	std::vector<SWeaponStickerVertex> vertices;
	FillStickerDrawVertices(GetActorPartModelInstance(m_GraphicThingInstance, CRaceData::PART_WEAPON),
		vAnchor, vTangentRot, vBitangentRot, vNormal, fHalfSize, fSurfaceBias,
		stickerData.dwFlags, D3DCOLOR_ARGB(255, 255, 255, 255), vertices);
	DrawStickerVertices(pTexture, vertices);
}

void CInstanceBase::RenderBodySticker()
{
	if (!__CanRender())
		return;

	if (!IsPC())
		return;

	TItemStickerData stickerData;
	stickerData.Clear();

	if (__IsMainInstance())
	{
		CPythonPlayer::Instance().GetItemStickerData(TItemPos(INVENTORY, c_Costume_Slot_Body), 0, &stickerData);
	}
	else
	{
		return;
	}

	if (!stickerData.HasSticker())
		return;

	if (stickerData.bTargetType != STICKER_TARGET_COSTUME_BODY)
		return;

	CGraphicTexture* pTexture = CStickerCatalog::Instance().GetRenderTexture(stickerData.dwStickerVnum);
	if (!pTexture || !pTexture->GetD3DTexture())
		return;

	Vector3 vAnchor;
	Vector3 vTangent;
	Vector3 vBitangent;
	float fHalfSize = 0.0f;
	if (!ComputeEquippedPartStickerAnchor(m_GraphicThingInstance, CRaceData::PART_MAIN, stickerData,
		&vAnchor, &vTangent, &vBitangent, &fHalfSize))
		return;

	const float fScaleFactor = static_cast<float>(stickerData.wScale) / static_cast<float>(STICKER_DEFAULT_SCALE);
	fHalfSize *= fScaleFactor;

	const float fRotAngle = static_cast<float>(stickerData.wRotation) / static_cast<float>(STICKER_WORD_MAX) * 6.283185307f;
	Vector3 vTangentRot = vTangent;
	Vector3 vBitangentRot = vBitangent;

	Vector3 vNormal;
	Vec3Cross(&vNormal, &vTangent, &vBitangent);
	Vec3Normalize(&vNormal, &vNormal);

	if (fRotAngle != 0.0f)
	{
		Matrix matRot;
		MatrixRotationAxis(&matRot, &vNormal, fRotAngle);
		Vec3TransformNormal(&vTangentRot, &vTangent, &matRot);
		Vec3TransformNormal(&vBitangentRot, &vBitangent, &matRot);
	}

	const float fPitchDeg = StickerDecodePitchDegrees(stickerData.dwFlags);
	if (fPitchDeg != 0.0f)
	{
		Matrix matPitch;
		MatrixRotationAxis(&matPitch, &vTangentRot, fPitchDeg * (3.14159265f / 180.0f));
		Vec3TransformNormal(&vBitangentRot, &vBitangentRot, &matPitch);
	}

	const float fSurfaceBias = StickerDecodeSurfaceBias(stickerData.dwFlags);
	std::vector<SWeaponStickerVertex> vertices;
	FillStickerDrawVertices(GetActorPartModelInstance(m_GraphicThingInstance, CRaceData::PART_MAIN),
		vAnchor, vTangentRot, vBitangentRot, vNormal, fHalfSize, fSurfaceBias,
		stickerData.dwFlags, D3DCOLOR_ARGB(255, 255, 255, 255), vertices);
	DrawStickerVertices(pTexture, vertices);
}

void CInstanceBase::RenderHairSticker()
{
	if (!__CanRender())
		return;

	if (!IsPC())
		return;

	TItemStickerData stickerData;
	stickerData.Clear();

	if (__IsMainInstance())
	{
		CPythonPlayer::Instance().GetItemStickerData(TItemPos(INVENTORY, c_Costume_Slot_Hair), 0, &stickerData);
	}
	else
	{
		return;
	}

	if (!stickerData.HasSticker())
		return;

	if (stickerData.bTargetType != STICKER_TARGET_COSTUME_HAIR)
		return;

	CGraphicTexture* pTexture = CStickerCatalog::Instance().GetRenderTexture(stickerData.dwStickerVnum);
	if (!pTexture || !pTexture->GetD3DTexture())
		return;

	Vector3 vAnchor;
	Vector3 vTangent;
	Vector3 vBitangent;
	float fHalfSize = 0.0f;
	if (!ComputeEquippedPartStickerAnchor(m_GraphicThingInstance, CRaceData::PART_HAIR, stickerData,
		&vAnchor, &vTangent, &vBitangent, &fHalfSize))
		return;

	const float fScaleFactor = static_cast<float>(stickerData.wScale) / static_cast<float>(STICKER_DEFAULT_SCALE);
	fHalfSize *= fScaleFactor;

	const float fRotAngle = static_cast<float>(stickerData.wRotation) / static_cast<float>(STICKER_WORD_MAX) * 6.283185307f;
	Vector3 vTangentRot = vTangent;
	Vector3 vBitangentRot = vBitangent;

	Vector3 vNormal;
	Vec3Cross(&vNormal, &vTangent, &vBitangent);
	Vec3Normalize(&vNormal, &vNormal);

	if (fRotAngle != 0.0f)
	{
		Matrix matRot;
		MatrixRotationAxis(&matRot, &vNormal, fRotAngle);
		Vec3TransformNormal(&vTangentRot, &vTangent, &matRot);
		Vec3TransformNormal(&vBitangentRot, &vBitangent, &matRot);
	}

	const float fPitchDeg = StickerDecodePitchDegrees(stickerData.dwFlags);
	if (fPitchDeg != 0.0f)
	{
		Matrix matPitch;
		MatrixRotationAxis(&matPitch, &vTangentRot, fPitchDeg * (3.14159265f / 180.0f));
		Vec3TransformNormal(&vBitangentRot, &vBitangentRot, &matPitch);
	}

	const float fSurfaceBias = StickerDecodeSurfaceBias(stickerData.dwFlags);
	std::vector<SWeaponStickerVertex> vertices;
	FillStickerDrawVertices(GetActorPartModelInstance(m_GraphicThingInstance, CRaceData::PART_HAIR),
		vAnchor, vTangentRot, vBitangentRot, vNormal, fHalfSize, fSurfaceBias,
		stickerData.dwFlags, D3DCOLOR_ARGB(255, 255, 255, 255), vertices);
	DrawStickerVertices(pTexture, vertices);
}
#endif