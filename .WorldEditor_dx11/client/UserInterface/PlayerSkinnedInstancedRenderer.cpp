#include "StdAfx.h"

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS

#include "PlayerSkinnedInstancedRenderer.h"
#include "InstanceBase.h"
#include "Locale_inc.h"
#include "PythonCharacterManager.h"
#include "PythonNetworkStream.h"
#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM
#include "Aet2PerfSystem.h"
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#endif
#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE
#include "../PerformanceLib/VsInstBonePaletteCache.h"
#endif
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
#include "../PerformanceLib/WaitCyclePoseAtlas.h"
#endif

#include "../GameLib/ActorInstance.h"
#include "../GameLib/RaceData.h"
#include "../GameLib/RaceMotionData.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/Model.h"
#include "../EterGrnLib/Mesh.h"
#include "../EterGrnLib/Material.h"
#include "../EterGrnLib/LODController.h"
#include "../EterLib/ShaderManager.h"
#include "../EterLib/GrpBase.h"
#include "../EterLib/VTFInstanceManager.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "../EterLib/DebugFrameStats.h"
#include "MobTraceDebug.h"
#endif

#include <algorithm>
#include <direct.h>
#include <stdio.h>
#include <cmath>
#include "../EterLib/Camera.h"

#if defined(ENABLE_BATCH_MOUNT) && ENABLE_BATCH_MOUNT
// Horses near the camera always render solo (CS deform, own draw). horse_probe:
// riders ~850u from the player flipped packed<->solo between frames (pack budget /
// visibility near the eye); the first solo frame had no valid CS output, the pack
// no longer owned the mesh -> rider on an invisible horse at some camera angles.
// Near riders are few; far crowds keep the 1-draw horse batch.
#ifndef BATCH_MOUNT_NEAR_SOLO_TARGET_DIST
#define BATCH_MOUNT_NEAR_SOLO_TARGET_DIST 1000.0f
#endif
#ifndef BATCH_MOUNT_NEAR_SOLO_EYE_DIST
#define BATCH_MOUNT_NEAR_SOLO_EYE_DIST 1300.0f
#endif
static bool __IsHorseNearCameraSolo(CActorInstance* pHorse)
{
	// v66: OFF. The near-camera solo switch changed the horse's look (solo shader
	// path vs pack) when the camera came close. The vanishing it worked around
	// was SKINNED_INST_MAX 512 vs shader MAX_INSTANCES 256 (fixed v61): horse
	// packs > 256 drew instances 256+ at instance 0. Horses stay packed always.
	if (pHorse)
		return false;
	if (!pHorse)
		return false;
	CCamera* pCam = CCameraManager::Instance().GetCurrentCamera();
	if (!pCam)
		return false;
	const Vector3& p = pHorse->GetPosition();
	const Vector3& eye = pCam->GetEye();
	const Vector3& tgt = pCam->GetTarget();
	const float ex = p.x - eye.x, ey = p.y - eye.y, ez = p.z - eye.z;
	const float tx = p.x - tgt.x, ty = p.y - tgt.y, tz = p.z - tgt.z;
	const float fEye = BATCH_MOUNT_NEAR_SOLO_EYE_DIST;
	const float fTgt = BATCH_MOUNT_NEAR_SOLO_TARGET_DIST;
	return (ex * ex + ey * ey + ez * ez) < fEye * fEye
		|| (tx * tx + ty * ty + tz * tz) < fTgt * fTgt;
}
#endif

#ifndef SKINNED_INST_MAX
#define SKINNED_INST_MAX 256
#endif
// Frame VS_INST bone palette cap. Was the 65536 default: a 500-rider plaza needs
// ~150k bones (rider 74 + hair + horse 36 + 2 pets per player). Packs past the
// cap were dropped in Flush AFTER PreMark had set SkipCS → no CS deform and no
// VS_INST draw = invisible horses/riders. The GPU palette buffer grows on demand.
#ifndef MOB_VS_INST_MAX_FRAME_BONES
#define MOB_VS_INST_MAX_FRAME_BONES 196608
#endif
#ifndef MOB_SHARED_POSE_MIN
#define MOB_SHARED_POSE_MIN 8
#endif

namespace
{
	// Frame-coalesced VS_INST: all batches append here → 1 Map/Discard → draw with paletteBase.
	struct SPackedSkinnedDraw
	{
		std::vector<Matrix> worlds;
		UINT bonesPerPose = 0;
		UINT paletteBase = 0;
		bool sharedSinglePose = false;
		bool bPCBatch = false;
		// Specular on alpha channel (sphere) — PC + NPC/shop/pet/mount packs.
		bool bSpecularAllowed = false;
		CGrannyModel* pModel = nullptr;
		CGrannyModelInstance* pMtrlSrc = nullptr;
		// Hair linked to MAIN: remapped local VB (model shared VB = hair skeleton indices → float).
		ID3D11Buffer* pSkinnedVB = nullptr;
		std::vector<DWORD> liveVIDs;
		std::vector<CGrannyModelInstance*> liveModels;
	};

	std::vector<Matrix> s_frameBones;
	std::vector<SPackedSkinnedDraw> s_frameDraws;

	// Per-frame race → idle WAIT bone palette (warrior/sura/ninja/shaman × sex).
	// Different costumes (GR2 batches) of the same race reuse one upload source.
	struct SRacePoseCache
	{
		int boneCount = 0;
		std::vector<Matrix> bones;
	};
	std::unordered_map<DWORD, SRacePoseCache> s_racePoseBones;

	void ClearPackedSkinnedFrame()
	{
		s_frameBones.clear();
		s_frameDraws.clear();
		s_racePoseBones.clear();
	}

	SRacePoseCache* FindRacePoseCache(DWORD race, int boneCount)
	{
		if (race == 0 || boneCount <= 0)
			return nullptr;
		auto it = s_racePoseBones.find(race);
		if (it == s_racePoseBones.end())
			return nullptr;
		if (it->second.boneCount != boneCount || (int)it->second.bones.size() < boneCount)
			return nullptr;
		return &it->second;
	}

	void StoreRacePoseCache(DWORD race, int boneCount, const Matrix* pBones)
	{
		if (race == 0 || boneCount <= 0 || !pBones)
			return;
		SRacePoseCache& e = s_racePoseBones[race];
		e.boneCount = boneCount;
		e.bones.assign(pBones, pBones + boneCount);
	}

	// Always-on spawn/death VS_INST diagnostics → logs/mob_vs_inst.txt
	void MobVsInstLog(const char* szFmt, ...)
	{
#if !defined(ENABLE_MOB_VS_INST_LOG) || !ENABLE_MOB_VS_INST_LOG
		(void)szFmt;
		return;
#else
		static bool s_bInit = false;
		static DWORD s_dwLastFlush = 0;
		static char s_buf[1 << 15];
		static size_t s_n = 0;

		char line[384];
		va_list ap;
		va_start(ap, szFmt);
		_vsnprintf_s(line, _TRUNCATE, szFmt, ap);
		va_end(ap);

		char out[420];
		_snprintf_s(out, _TRUNCATE, "[%u] %s\n", GetTickCount(), line);
		const size_t n = strlen(out);

		if (!s_bInit)
		{
			_mkdir("logs");
			FILE* fp = nullptr;
			if (fopen_s(&fp, "logs/mob_vs_inst.txt", "w") == 0 && fp)
			{
				SYSTEMTIME st;
				GetLocalTime(&st);
				fprintf(fp,
					"=== MOB VS_INST spawn/death debug ===\n"
					"Started %04d-%02d-%02d %02d:%02d:%02d\n"
					"Watch REJECT_SPAWN/DIE, FLUSH_SIZE1, SKIP_CLEAR, DEFORM_GATE\n\n",
					(int)st.wYear, (int)st.wMonth, (int)st.wDay,
					(int)st.wHour, (int)st.wMinute, (int)st.wSecond);
				fclose(fp);
			}
			s_bInit = true;
			s_n = 0;
			s_buf[0] = 0;
		}

		if (s_n + n >= sizeof(s_buf))
		{
			FILE* fp = nullptr;
			if (fopen_s(&fp, "logs/mob_vs_inst.txt", "a") == 0 && fp)
			{
				fwrite(s_buf, 1, s_n, fp);
				fclose(fp);
			}
			s_n = 0;
			s_buf[0] = 0;
		}
		if (s_n + n < sizeof(s_buf))
		{
			memcpy(s_buf + s_n, out, n);
			s_n += n;
			s_buf[s_n] = 0;
		}

		const DWORD now = GetTickCount();
		if (s_n > 0 && (now - s_dwLastFlush > 500 || s_n > 12000))
		{
			FILE* fp = nullptr;
			if (fopen_s(&fp, "logs/mob_vs_inst.txt", "a") == 0 && fp)
			{
				fwrite(s_buf, 1, s_n, fp);
				fclose(fp);
			}
			s_n = 0;
			s_buf[0] = 0;
			s_dwLastFlush = now;
		}

#ifdef ENABLE_DEBUG_OVERLAY
		if (CMobTraceDebug::Instance().IsEnabled())
			CMobTraceDebug::Instance().Push(0, "VS_INST", "%s", line);
#endif
#endif
	}

	const char* MotTypeName(UINT t)
	{
		switch (t)
		{
		case CRaceMotionData::TYPE_NONE: return "NONE";
		case CRaceMotionData::TYPE_WAIT: return "WAIT";
		case CRaceMotionData::TYPE_MOVE: return "MOVE";
		case CRaceMotionData::TYPE_ATTACK: return "ATTACK";
		case CRaceMotionData::TYPE_COMBO: return "COMBO";
		case CRaceMotionData::TYPE_DAMAGE: return "DAMAGE";
		case CRaceMotionData::TYPE_KNOCKDOWN: return "KNOCKDOWN";
		case CRaceMotionData::TYPE_DIE: return "DIE";
		case CRaceMotionData::TYPE_STANDUP: return "STANDUP";
		case CRaceMotionData::TYPE_EVENT: return "EVENT/SPAWN";
		default: return "OTHER";
		}
	}

	// Idle WAIT only — walk/attack keep own Granny pose (no skate).
	// Enemies ON: dense /weak packs (trees, wolves) upload 1 bone palette for all
	// idle instances of the same GR2 instead of N. Must stay WAIT-only.
	bool IsIdleForSharedPose(CInstanceBase* pInst)
	{
		if (!pInst || pInst->IsDead())
			return false;
		if (pInst->IsWalking() || pInst->IsAttacking())
			return false;
		if (pInst->GetGraphicThingInstanceRef().IsUsingMovingSkill())
			return false;
		if (!pInst->IsWaiting())
			return false;
		// SPAWN/DIE never share — pose not stable.
		if (pInst->GetGraphicThingInstanceRef().IsSpawnMotion())
			return false;
		// Mount: rider WAIT can land a frame before horse leaves RUN — sharing then
		// freezes the gallop pose forever (Motion skipped). Require horse TYPE_WAIT too.
		if (pInst->IsMountingHorse())
		{
			CActorInstance* pHorse = pInst->GetHorseActorPtr();
			if (!pHorse || !pHorse->IsWaiting())
				return false;
		}
		return true;
	}

	bool IsSharedPoseSlot(CInstanceBase* pInst, CGrannyModelInstance* pModelInst, CGrannyModelInstance* pDonor)
	{
		if (!pInst || !pModelInst)
			return false;
		if (pDonor && pModelInst == pDonor)
			return true;
		if (pModelInst->IsSkipSharedPoseDeform())
			return true;
		return IsIdleForSharedPose(pInst);
	}

#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	// Crowd LOD: SkipAttach=aura/arrow only. Never block weapon/sash/hair.
	bool PcLodBlockedByCrowdLod(int lod, bool bSkipAttach, bool bSkipHeavy = false)
	{
		(void)bSkipHeavy;
		if (!bSkipAttach)
			return false;
#ifdef ENABLE_AURA_SYSTEM
		if (lod == (int)CRaceData::PART_AURA)
			return true;
#endif
		if (lod == (int)CRaceData::PART_ARROW_TYPE)
			return true;
		return false;
	}

	// PC VS_INST collect gate — same GR2 (+ SkinKey) coalesce to 1 draw in Flush.
	// Hair→MAIN bones; sash uses own attach pose + ComposeSash world (BATCH_PC_ACCE).
	bool PcLodKeepNormalRender(int lod)
	{
#if defined(ATH64_PC_GEAR_SOLO) && ATH64_PC_GEAR_SOLO
		// Weapon/sash: solo only (pack material = first instance's -> chrome flicker).
		// v104: weapons pack again, but keyed by the full material state
		// (PcWeaponMatKey) so every instance of a pack has the SAME material.
#if !(defined(ATH64_PC_WEAPON_MATKEY_PACK) && ATH64_PC_WEAPON_MATKEY_PACK)
		if (lod == (int)CRaceData::PART_WEAPON || lod == (int)CRaceData::PART_WEAPON_LEFT)
			return true;
#endif
#ifdef ENABLE_SASH_SYSTEM
		if (lod == (int)CRaceData::PART_SASH)
			return true;
#endif
#endif
#if defined(ENABLE_BATCH_PC_BODY) && ENABLE_BATCH_PC_BODY
		if (lod == (int)CRaceData::PART_MAIN)
			return false;
#endif
#if defined(ENABLE_BATCH_PC_HAIR) && ENABLE_BATCH_PC_HAIR
		if (lod == (int)CRaceData::PART_HAIR)
			return false;
#endif
#if defined(ENABLE_BATCH_PC_ACCE) && ENABLE_BATCH_PC_ACCE && defined(ENABLE_SASH_SYSTEM)
		if (lod == (int)CRaceData::PART_SASH)
			return false;
#endif
#if defined(ENABLE_BATCH_PC_WEAPON) && ENABLE_BATCH_PC_WEAPON
		if (lod == (int)CRaceData::PART_WEAPON || lod == (int)CRaceData::PART_WEAPON_LEFT)
			return false;
#endif
		if (lod == (int)CRaceData::PART_WEAPON || lod == (int)CRaceData::PART_WEAPON_LEFT)
			return true;
#ifdef ENABLE_SASH_SYSTEM
		if (lod == (int)CRaceData::PART_SASH)
			return true;
#endif
		return true;
	}

#ifdef ENABLE_SASH_SYSTEM
	// Equipped sash → full solo like character Select. VS_INST PART_MAIN + Spine2
	// attach desyncs deform normals → DX11 sphere specular flat/strobe in Game only;
	// sash shadow also flips when MAIN SkipCS leaves attach bones one frame stale.
	bool PcHasEquippedSash(CActorInstance& rkActor)
	{
		if (!rkActor.CheckModelInstanceIndex((int)CRaceData::PART_SASH))
			return false;
		CGrannyLODController* pLod = rkActor.GetLODControllerPointer((DWORD)CRaceData::PART_SASH);
		if (!pLod || !pLod->isModelInstance())
			return false;
		CGrannyModelInstance* pMI = pLod->GetModelInstance();
		return pMI && !pMI->IsEmpty();
	}

	void PcClearVsInstSkipFlags(CActorInstance& rkActor)
	{
		const DWORD lodN = rkActor.GetLODControllerCount();
		for (DWORD i = 0; i < lodN; ++i)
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
			pMI->SetSkipMeshDeformCS(false);
			pMI->SetSkipDeformMeshRender(false);
			pMI->SetSkipRigidMeshRender(false);
#endif
		}
	}
#endif

#if defined(ENABLE_OBJ_SCALLING) && defined(ENABLE_SASH_SYSTEM)
	// Match ThingInstance_ComposeSashAttachWorldMatrix — VS_INST sash world must
	// equal solo deform (local XY scale * actor world; never Spine2 bake).
	void ComposeSashAttachWorldMatrix(
		const Vector3& vScale,
		const Vector3& vPosXY,
		const Matrix& matWorld,
		Matrix* pOut)
	{
		const float sx = (vScale.x > 0.0f) ? vScale.x : 1.0f;
		const float sy = (vScale.y > 0.0f) ? vScale.y : 1.0f;
		const float px = vPosXY.x;
		const float py = vPosXY.y;
		if (fabsf(sx - 1.0f) < 1.0e-4f && fabsf(sy - 1.0f) < 1.0e-4f
			&& fabsf(px) < 1.0e-4f && fabsf(py) < 1.0e-4f)
		{
			*pOut = matWorld;
			return;
		}
		Matrix matS, matT, matLocal;
		MatrixScaling(&matS, sx, sy, 1.0f);
		MatrixTranslation(&matT, px, py, 0.0f);
		MatrixMultiply(&matLocal, &matS, &matT);
		MatrixMultiply(pOut, &matLocal, &matWorld);
	}
#endif
#endif
}

CPlayerSkinnedInstancedRenderer& CPlayerSkinnedInstancedRenderer::Instance()
{
	static CPlayerSkinnedInstancedRenderer inst;
	return inst;
}

CPlayerSkinnedInstancedRenderer::CPlayerSkinnedInstancedRenderer()
	: m_dwLastBatchCount(0)
	, m_dwLastInstanceCount(0)
	, m_dwLastDrawCount(0)
	, m_dwLastRejectCount(0)
	, m_dwLastRigidDeferredCount(0)
	, m_dwLastSharedPoseCount(0)
	, m_dwLastBoneUploadCount(0)
	, m_dwLastBoneMapCount(0)
	, m_dwLastPcBatchCount(0)
	, m_dwLastPcInstanceCount(0)
	, m_dwLastPcDrawCount(0)
	, m_dwLastPcSharedBlocked(0)
	, m_dwLastPcCollectOk(0)
	, m_dwLastPcCollectFail(0)
	, m_bDeformBatchesReady(false)
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	, m_bForceFullCollect(true)
	, m_bReuseCollectThisFrame(false)
	, m_bPartialCollectThisFrame(false)
	, m_framesSinceFullCollect(0)
	, m_dwLastCollectReuse(0)
	, m_cachedAliveCount(0)
#endif
{
}

CPlayerSkinnedInstancedRenderer::~CPlayerSkinnedInstancedRenderer()
{
}

bool CPlayerSkinnedInstancedRenderer::IsActive() const
{
	return SHADERMANAGER.IsMeshSkinnedInstAvailable();
}

void CPlayerSkinnedInstancedRenderer::AbandonAllTracked()
{
	// NEVER dereference — callers use this around DeleteAllInstances / warp.
	m_batches.clear();
	m_batchLookup.clear();
	m_instancedVIDs.clear();
	m_instancedModelInsts.clear();
	m_rigidDeferredVIDs.clear();
	m_rigidDeferredModelInsts.clear();
	m_skipDeformCSVIDs.clear();
	m_skipDeformModelInsts.clear();
	m_skipSharedPoseModelInsts.clear();
	m_sharedPoseDonors.clear();
	m_vsInstBanUntilTick.clear();
	m_bDeformBatchesReady = false;
	m_dwLastBatchCount = 0;
	m_dwLastInstanceCount = 0;
	m_dwLastDrawCount = 0;
	m_dwLastRejectCount = 0;
	m_dwLastRigidDeferredCount = 0;
	m_dwLastBoneUploadCount = 0;
	m_dwLastBoneMapCount = 0;
	m_dwLastPcBatchCount = 0;
	m_dwLastPcInstanceCount = 0;
	m_dwLastPcDrawCount = 0;
	m_dwLastPcSharedBlocked = 0;
	m_dwLastPcCollectOk = 0;
	m_dwLastPcCollectFail = 0;
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	MarkCollectDirtyAll();
#endif
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
	CWaitCyclePoseAtlas::Instance().InvalidateAll();
#endif
}

void CPlayerSkinnedInstancedRenderer::BanVsInstFor(DWORD dwVID, DWORD dwMs)
{
	if (dwVID == 0 || dwMs == 0)
		return;
	m_vsInstBanUntilTick[dwVID] = GetTickCount() + dwMs;
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	MarkCollectDirty(dwVID);
#endif
}

void CPlayerSkinnedInstancedRenderer::ForgetInstance(CInstanceBase* pkInst)
{
	if (!pkInst)
		return;
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	MarkCollectDirty(pkInst->GetVirtualID());
#endif
	const DWORD vid = pkInst->GetVirtualID();
	if (vid)
	{
		m_instancedVIDs.erase(vid);
		m_skipDeformCSVIDs.erase(vid);
		m_rigidDeferredVIDs.erase(vid);
		// Drop mount ban too — sticky ban left horses SkipCS/undrawn for seconds.
		m_vsInstBanUntilTick.erase(vid);
	}

	auto clearActor = [this](CActorInstance& rkA)
	{
		const DWORD lodCount = rkA.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkA.GetLODControllerPointer(i);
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
#ifdef ENABLE_MESH_DEFORM_CS
				pMI->SetSkipMeshDeformCS(false);
				pMI->InvalidateMeshDeformCSOutput();
				pMI->SetSkipDeformMeshRender(false);
				pMI->SetSkipRigidMeshRender(false);
#endif
				pMI->SetSkipSharedPoseDeform(false);
				pMI->SetSharedPoseDonor(nullptr);
				pMI->MarkPoseDirty();
				m_skipDeformModelInsts.erase(pMI);
				m_skipSharedPoseModelInsts.erase(pMI);
				m_instancedModelInsts.erase(pMI);
				m_rigidDeferredModelInsts.erase(pMI);
				for (auto it = m_sharedPoseDonors.begin(); it != m_sharedPoseDonors.end(); )
				{
					if (it->second == pMI)
						it = m_sharedPoseDonors.erase(it);
					else
						++it;
				}
			}
		}
		rkA.SetAlphaValue(1.0f);
	};

	clearActor(pkInst->GetGraphicThingInstanceRef());
	// MountHorse/Dismount used to clear only the rider — sticky SkipCS on the
	// horse MI left the mount invisible for many seconds after summon/dismount.
	if (CActorInstance* pHorse = pkInst->GetHorseActorPtr())
		clearActor(*pHorse);

	for (SBatch& batch : m_batches)
	{
		batch.items.erase(
			std::remove_if(batch.items.begin(), batch.items.end(),
				[pkInst](const SPending& p) { return p.pInst == pkInst; }),
			batch.items.end());
	}
}

#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
void CPlayerSkinnedInstancedRenderer::MarkCollectDirty(DWORD dwVID)
{
	if (dwVID != 0)
		m_dirtyCollectVIDs.insert(dwVID);
}

void CPlayerSkinnedInstancedRenderer::MarkCollectDirtyAll()
{
	m_bForceFullCollect = true;
	m_dirtyCollectVIDs.clear();
	m_cachedBatches.clear();
	m_framesSinceFullCollect = 0;
}

#if defined(ATH64_PC_WEAPON_MATKEY_PACK) && ATH64_PC_WEAPON_MATKEY_PACK
namespace
{
	// v104 (NETESTAT LA RUNTIME): pack key for PC weapons = full material state of
	// every palette entry (images + specular power / enable / sphere map / calm /
	// two-side / type). The v94 flicker came from packing weapons by GR2 only, so
	// a +0 and a +9 of the same model shared the first instance's material. With
	// this key a pack only ever holds weapons whose materials render identically.
	std::uintptr_t PcWeaponMatKey(CGrannyModelInstance* pModelInst)
	{
		unsigned long long h = 0xcbf29ce484222325ull ^ 0x57454150ull; // "WEAP"
		if (!pModelInst)
			return (std::uintptr_t)h;
		CGrannyMaterialPalette& pal = pModelInst->GetMaterialPaletteRef();
		const DWORD n = pal.GetMaterialCount();
		h ^= (unsigned long long)n;
		h *= 1099511628211ull;
		for (DWORD i = 0; i < n; ++i)
		{
			h ^= pal.GetMaterialRef(i).GetRenderStateKey();
			h *= 1099511628211ull;
		}
		if (h == 0)
			h = 1;
		return (std::uintptr_t)h;
	}

	inline bool IsPcWeaponPend(CInstanceBase* pInst, int lod, const CActorInstance* pWorldActor)
	{
		return pInst && !pWorldActor && pInst->IsPC() && !pInst->IsPoly()
			&& (lod == (int)CRaceData::PART_WEAPON || lod == (int)CRaceData::PART_WEAPON_LEFT);
	}
}
#endif

void CPlayerSkinnedInstancedRenderer::RebuildBatchLookupFromBatches()
{
	m_batchLookup.clear();
	for (size_t i = 0; i < m_batches.size(); ++i)
	{
		SBatchKey key;
		key.pModel = m_batches[i].pModel;
		key.skin = 0;
		if (!m_batches[i].items.empty() && m_batches[i].items[0].pModelInst)
		{
#if defined(ATH64_PC_WEAPON_MATKEY_PACK) && ATH64_PC_WEAPON_MATKEY_PACK
			const SPending& p0 = m_batches[i].items[0];
			if (IsPcWeaponPend(p0.pInst, p0.lodIndex, p0.pWorldActor))
				key.skin = PcWeaponMatKey(p0.pModelInst); // same key Collect used
			else
#endif
			key.skin = SkinKey(m_batches[i].items[0].pModelInst);
		}
		m_batchLookup[key] = i;
	}
}

void CPlayerSkinnedInstancedRenderer::StripVIDsFromBatches(const std::unordered_set<DWORD>& vids)
{
	if (vids.empty())
		return;
	// SoftLOD / gear dirty: drop from VS_INST packs AND clear SkipCS immediately.
	// Old path only stripped the 24 VIDs Collect'd this frame — the rest stayed
	// SkipCS with a stale mid-LOD MI → Fire Phoenix / mob spikes on slower PCs.
	for (SBatch& batch : m_batches)
	{
		for (const SPending& p : batch.items)
		{
			if (!p.pInst)
				continue;
			const DWORD vid = p.pInst->GetVirtualID();
			if (vid == 0 || vids.find(vid) == vids.end())
				continue;
#ifdef ENABLE_MESH_DEFORM_CS
			if (p.pModelInst)
			{
				p.pModelInst->SetSkipMeshDeformCS(false);
				m_skipDeformModelInsts.erase(p.pModelInst);
			}
#endif
			m_skipDeformCSVIDs.erase(vid);
		}
		batch.items.erase(
			std::remove_if(batch.items.begin(), batch.items.end(),
				[&vids](const SPending& p)
				{
					if (!p.pInst)
						return true;
					const DWORD vid = p.pInst->GetVirtualID();
					return vid != 0 && vids.find(vid) != vids.end();
				}),
			batch.items.end());
		batch.bHasPC = BatchContainsPC(batch);
	}
	m_batches.erase(
		std::remove_if(m_batches.begin(), m_batches.end(),
			[](const SBatch& b) { return b.items.empty(); }),
		m_batches.end());
	RebuildBatchLookupFromBatches();
}

bool CPlayerSkinnedInstancedRenderer::BeginCollectPass()
{
	m_bReuseCollectThisFrame = false;
	m_bPartialCollectThisFrame = false;
	m_collectThisFrameVIDs.clear();
	m_dwLastCollectReuse = 0;
#ifndef INCREMENTAL_VS_INST_FULL_EVERY
#define INCREMENTAL_VS_INST_FULL_EVERY 8
#endif
#ifndef VS_INST_DIRTY_COLLECT_PER_FRAME
#define VS_INST_DIRTY_COLLECT_PER_FRAME 64
#endif
	// Warp/select teardown: never touch cached actor pointers (UAF crash).
	if (CPythonNetworkStream::Instance().GetPhaseName() != "Game"
		|| CPythonNetworkStream::Instance().IsDensePackTeardownActive())
	{
		MarkCollectDirtyAll();
		return true;
	}

	// Full rebuild: warp force, empty cache, or periodic cadence.
	// alive-count alone no longer nukes cache (creates MarkCollectDirty).
	if (m_bForceFullCollect
		|| m_cachedBatches.empty()
		|| m_framesSinceFullCollect >= (uint32_t)INCREMENTAL_VS_INST_FULL_EVERY)
	{
		if (m_bForceFullCollect || m_cachedBatches.empty())
			m_cachedBatches.clear();
		return true;
	}

	// Dirty storm (create / mount / gear / enter FOV): keep clean packs cached,
	// Collect only a capped VID slice — avoids O(N) Collect on plaza approach.
	if (!m_dirtyCollectVIDs.empty())
	{
		m_batches = m_cachedBatches;
		RebuildBatchLookupFromBatches();

		// Always strip every dirty VID from live packs (solo CS until re-Collect).
		StripVIDsFromBatches(m_dirtyCollectVIDs);

		size_t cap = (size_t)VS_INST_DIRTY_COLLECT_PER_FRAME;
#ifndef VS_INST_DIRTY_COLLECT_STORM
#define VS_INST_DIRTY_COLLECT_STORM 128
#endif
#ifndef VS_INST_DIRTY_COLLECT_STORM_MIN
#define VS_INST_DIRTY_COLLECT_STORM_MIN 96
#endif
		if (m_dirtyCollectVIDs.size() >= (size_t)VS_INST_DIRTY_COLLECT_STORM_MIN
			&& (size_t)VS_INST_DIRTY_COLLECT_STORM > cap)
			cap = (size_t)VS_INST_DIRTY_COLLECT_STORM;
		size_t taken = 0;
		for (auto it = m_dirtyCollectVIDs.begin();
			it != m_dirtyCollectVIDs.end() && taken < cap; )
		{
			m_collectThisFrameVIDs.insert(*it);
			it = m_dirtyCollectVIDs.erase(it);
			++taken;
		}
		m_bPartialCollectThisFrame = true;
		++m_framesSinceFullCollect;
		return true;
	}

	// Validate via VID lookup. SoftLOD swaps used to MarkCollectDirtyAll → full
	// O(N) Collect the frame after enter-FOV upgrades. Mark only bad VIDs dirty
	// and amortize via the partial path below.
	bool bAnyStale = false;
	for (const SBatch& batch : m_cachedBatches)
	{
		for (const SPending& pend : batch.items)
		{
			auto markVid = [&](DWORD vid)
			{
				if (vid != 0)
				{
					m_dirtyCollectVIDs.insert(vid);
					bAnyStale = true;
				}
				else
					bAnyStale = true;
			};
			if (!pend.pModelInst || !pend.pInst)
			{
				bAnyStale = true;
				continue;
			}
			const DWORD vid = pend.pInst->GetVirtualID();
			if (vid == 0 || CPythonCharacterManager::Instance().GetInstancePtr(vid) != pend.pInst)
			{
				markVid(vid);
				continue;
			}
			CActorInstance* pWorld = pend.pWorldActor
				? pend.pWorldActor
				: &pend.pInst->GetGraphicThingInstanceRef();
			if (!pWorld || pend.lodIndex < 0
				|| (DWORD)pend.lodIndex >= pWorld->GetLODControllerCount())
			{
				markVid(vid);
				continue;
			}
			CGrannyLODController* pLod = pWorld->GetLODControllerPointer((DWORD)pend.lodIndex);
			if (!pLod || !pLod->isModelInstance() || pLod->GetModelInstance() != pend.pModelInst)
			{
				markVid(vid);
				continue;
			}
#if defined(ENABLE_SASH_SYSTEM) && !(defined(ENABLE_BATCH_PC_ACCE) && ENABLE_BATCH_PC_ACCE)
			if (pend.pInst->IsPC() && !pend.pInst->IsPoly()
				&& PcHasEquippedSash(pend.pInst->GetGraphicThingInstanceRef()))
			{
				markVid(vid);
				continue;
			}
#endif
		}
	}

	if (bAnyStale)
	{
		// Dead/dangling entries → full rebuild once. SoftLOD-only dirties → partial.
		if (m_dirtyCollectVIDs.empty())
		{
			MarkCollectDirtyAll();
			return true;
		}
		m_batches = m_cachedBatches;
		RebuildBatchLookupFromBatches();
		// SoftLOD MI swap: strip ALL stale VIDs now (not only the Collect slice).
		StripVIDsFromBatches(m_dirtyCollectVIDs);
		size_t cap = (size_t)VS_INST_DIRTY_COLLECT_PER_FRAME;
#ifndef VS_INST_DIRTY_COLLECT_STORM
#define VS_INST_DIRTY_COLLECT_STORM 128
#endif
#ifndef VS_INST_DIRTY_COLLECT_STORM_MIN
#define VS_INST_DIRTY_COLLECT_STORM_MIN 96
#endif
		if (m_dirtyCollectVIDs.size() >= (size_t)VS_INST_DIRTY_COLLECT_STORM_MIN
			&& (size_t)VS_INST_DIRTY_COLLECT_STORM > cap)
			cap = (size_t)VS_INST_DIRTY_COLLECT_STORM;
		size_t taken = 0;
		for (auto it = m_dirtyCollectVIDs.begin();
			it != m_dirtyCollectVIDs.end() && taken < cap; )
		{
			m_collectThisFrameVIDs.insert(*it);
			it = m_dirtyCollectVIDs.erase(it);
			++taken;
		}
		m_bPartialCollectThisFrame = true;
		++m_framesSinceFullCollect;
		return true;
	}

	m_batches = m_cachedBatches;
	RebuildBatchLookupFromBatches();
	m_bReuseCollectThisFrame = true;
	m_dwLastCollectReuse = 1;
	++m_framesSinceFullCollect;
	return false;
}

bool CPlayerSkinnedInstancedRenderer::ShouldCollectInstance(CInstanceBase* pkInst) const
{
	if (!m_bPartialCollectThisFrame)
		return true;
	if (!pkInst)
		return false;
	const DWORD vid = pkInst->GetVirtualID();
	if (vid == 0)
		return false;
	return m_collectThisFrameVIDs.find(vid) != m_collectThisFrameVIDs.end();
}

void CPlayerSkinnedInstancedRenderer::EndCollectPass()
{
	if (!m_bReuseCollectThisFrame)
	{
		m_cachedBatches = m_batches;
		m_cachedAliveCount = CPythonCharacterManager::Instance().GetAliveCharacterCount();
		if (!m_bPartialCollectThisFrame)
		{
			m_bForceFullCollect = false;
			m_framesSinceFullCollect = 0;
			m_dirtyCollectVIDs.clear();
		}
		// Partial: remainder of m_dirtyCollectVIDs stays for next frames.
	}
	m_collectThisFrameVIDs.clear();
	m_bPartialCollectThisFrame = false;
}
#endif

void CPlayerSkinnedInstancedRenderer::ResetFrame()
{
	// Keep SkipSharedPoseDeform + donors until next PreMark — Flush still needs them.
	m_batches.clear();
	m_batchLookup.clear();
	m_instancedVIDs.clear();
	m_instancedModelInsts.clear();
	m_rigidDeferredVIDs.clear();
	m_rigidDeferredModelInsts.clear();
	m_bDeformBatchesReady = false;
	m_dwLastBatchCount = 0;
	m_dwLastInstanceCount = 0;
	m_dwLastDrawCount = 0;
	m_dwLastRejectCount = 0;
	m_dwLastRigidDeferredCount = 0;
	m_dwLastBoneUploadCount = 0;
	m_dwLastBoneMapCount = 0;
	{
		static DWORD s_dwLastBanScrub = 0;
		const DWORD nowTick = GetTickCount();
		if (nowTick - s_dwLastBanScrub > 1000u)
		{
			s_dwLastBanScrub = nowTick;
			for (auto it = m_vsInstBanUntilTick.begin(); it != m_vsInstBanUntilTick.end(); )
			{
				if (it->second <= nowTick)
					it = m_vsInstBanUntilTick.erase(it);
				else
					++it;
			}
		}
	}
	m_dwLastPcBatchCount = 0;
	m_dwLastPcInstanceCount = 0;
	m_dwLastPcDrawCount = 0;
	m_dwLastPcSharedBlocked = 0;
	m_dwLastPcCollectOk = 0;
	m_dwLastPcCollectFail = 0;
}

void CPlayerSkinnedInstancedRenderer::PrepareFlushFromDeform()
{
	// Deform already Collect'd + PreMark'd. Only reset draw bookkeeping for Flush.
	m_instancedVIDs.clear();
	m_instancedModelInsts.clear();
	m_rigidDeferredVIDs.clear();
	m_rigidDeferredModelInsts.clear();
	m_dwLastBatchCount = 0;
	m_dwLastInstanceCount = 0;
	m_dwLastDrawCount = 0;
	m_dwLastRejectCount = 0;
	m_dwLastRigidDeferredCount = 0;
	m_dwLastBoneUploadCount = 0;
	m_dwLastBoneMapCount = 0;
	m_dwLastPcBatchCount = 0;
	m_dwLastPcInstanceCount = 0;
	m_dwLastPcDrawCount = 0;
	m_dwLastPcSharedBlocked = 0;
	// Keep m_dwLastPcCollectOk/Fail from Deform Collect (no second Collect).
}

bool CPlayerSkinnedInstancedRenderer::BatchContainsPC(const SBatch& batch)
{
	for (const SPending& pend : batch.items)
	{
		if (pend.pInst && pend.pInst->IsPC())
			return true;
	}
	return false;
}

bool CPlayerSkinnedInstancedRenderer::IsSkinnedInstModel(CGrannyModel* pModel)
{
	if (!pModel)
		return false;
	if (!pModel->GetSkinnedD3DVertexBuffer() || !pModel->GetD3DIndexBuffer())
		return false;
	if (!pModel->GetMeshNodeList(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT)
		&& !pModel->GetMeshNodeList(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT))
		return false;
	return true;
}

std::uintptr_t CPlayerSkinnedInstancedRenderer::SkinKey(CGrannyModelInstance* pModelInst)
{
	// FNV-1a over every palette image. Same GR2 + different DDS (bear types) → different batch.
	std::uintptr_t h = 1469598103934665603ull;
	if (!pModelInst)
		return h;
	CGrannyMaterialPalette& pal = pModelInst->GetMaterialPaletteRef();
	const DWORD n = pal.GetMaterialCount();
	for (DWORD i = 0; i < n; ++i)
	{
		CGrannyMaterial& mtrl = pal.GetMaterialRef(i);
		h ^= reinterpret_cast<std::uintptr_t>(mtrl.GetImagePointer(0));
		h *= 1099511628211ull;
		h ^= reinterpret_cast<std::uintptr_t>(mtrl.GetImagePointer(1));
		h *= 1099511628211ull;
	}
	return h;
}

namespace
{
	// messi_log: ~200× "Bot - Fire Phoenix" race 34001 as kind=other (TYPE_NPC),
	// not TYPE_PET — IsPet() false → never Collect'd → solo CS + 1.3M deformVerts.
	bool PlayerVsInst_IsPetLike(CInstanceBase* pkInst)
	{
		if (!pkInst || pkInst->IsPC() || pkInst->IsPoly() || pkInst->IsStone())
			return false;
		if (pkInst->IsPet())
			return true;
#ifdef ENABLE_NEW_PET_SYSTEM
		if (pkInst->IsNewPet())
			return true;
#endif
		const DWORD race = pkInst->GetRace();
		return (race >= 34001u && race <= 34099u);
	}

	// Specular (DDS alpha mask + sphere): PC, NPC, shop, mount, pet — never enemy/stone/boss.
	bool PlayerVsInst_AllowsSpecular(CInstanceBase* pkInst)
	{
		if (!pkInst || pkInst->IsPoly())
			return false;
		if (pkInst->IsEnemy() || pkInst->IsStone() || pkInst->IsBoss())
			return false;
		if (pkInst->IsPC())
			return true;
		if (pkInst->IsNPC())
			return true;
		if (pkInst->IsMount())
			return true;
#ifdef ENABLE_GRAPHIC_ON_OFF
		if (pkInst->IsShop())
			return true;
#endif
		return PlayerVsInst_IsPetLike(pkInst);
	}
}

#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
// Pet CS skip (v60): a pet that was VS_INST-packed last frame with the SAME model
// instance (no SoftLOD switch) skips the MeshDeform CS this frame — the pack skins
// on the GPU from Granny bones, the CS output was never drawn. Near pets (< 1500u,
// shadow/solo range) keep CS. If the pet drops out of the pack at Flush, it gets a
// synchronous CS dispatch before its solo Render (no stale pose / shard explode).
// Kill switch: logs/off_pet_skipcs.flag
namespace
{
	std::unordered_set<CGrannyModelInstance*> s_petPackedPrev;
	std::unordered_set<CGrannyModelInstance*> s_petPackedNow;
	std::vector<std::pair<DWORD, CGrannyModelInstance*>> s_petPreSkip;
	bool s_bPetSkipCsOn = true;
	DWORD s_dwPetSkipCsPoll = 0;
	const float kPetSkipCsMinDist = 1500.0f;
}
#endif

void CPlayerSkinnedInstancedRenderer::PreMarkSkipDeformCS()
{
	for (CGrannyModelInstance* pMI : m_skipSharedPoseModelInsts)
	{
		if (pMI)
			pMI->SetSkipSharedPoseDeform(false);
	}
	// Drop sticky SkipCS from prior frames — ApplySkinnedInstDeformSkip used to leave
	// SkipCS=true while hasValid UAV stale → solo Render shard-explode.
	for (CGrannyModelInstance* pMI : m_skipDeformModelInsts)
	{
		if (pMI)
			pMI->SetSkipMeshDeformCS(false);
	}
	m_skipDeformCSVIDs.clear();
	m_skipDeformModelInsts.clear();
	m_skipSharedPoseModelInsts.clear();
	m_sharedPoseDonors.clear();

#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
	// Pet VS_INST packs ON (v61). Root cause of the invisible remote pets was
	// SKINNED_INST_MAX 512 vs shader MAX_INSTANCES 256: pack instances >= 256
	// read instanceWorlds[0]. Fixed in Locale_inc.h (256). Kill switch for
	// testing: logs/off_pet_pack.flag -> pets solo. Polled here (PreMark runs
	// every frame; Collect may be reused from cache).
	{
		static bool s_bPetPackOn = true;
		static DWORD s_dwPetPackPoll = 0;
		const DWORD nowPP = GetTickCount();
		if (nowPP - s_dwPetPackPoll > 1000u)
		{
			s_dwPetPackPoll = nowPP;
			const bool bOn = true; // runtime flag-file toggle removed (compile-time only)
			if (bOn != s_bPetPackOn)
			{
				s_bPetPackOn = bOn;
				MarkCollectDirtyAll();
			}
		}
		if (!s_bPetPackOn)
		{
			for (SBatch& batch : m_batches)
			{
				if (batch.items.empty())
					continue;
				batch.items.erase(std::remove_if(batch.items.begin(), batch.items.end(),
					[](const SPending& pend)
					{
						return pend.pInst && PlayerVsInst_IsPetLike(pend.pInst);
					}), batch.items.end());
			}
		}
	}
#endif

	// Frame bone budget, decided BEFORE shared-pose / SkipCS marking: items that
	// would not fit the Flush palette leave the pack and stay on the normal CS
	// path (collect order kept; no camera sort — packs must not reshuffle).
	{
		auto batchBones = [](const SBatch& batch, bool bPCBatch) -> size_t
		{
			if (batch.items.empty())
				return (size_t)MAX_BONES;
			CGrannyModelInstance* pMetaSrc = batch.items[0].pModelInst;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			if (bPCBatch && batch.items[0].pInst && !batch.items[0].pWorldActor)
			{
				const int lod0 = batch.items[0].lodIndex;
				const bool bOwnSkel =
#ifdef ENABLE_SASH_SYSTEM
					(lod0 == (int)CRaceData::PART_SASH) ||
#endif
					(lod0 == (int)CRaceData::PART_WEAPON) ||
					(lod0 == (int)CRaceData::PART_WEAPON_LEFT);
				if (!bOwnSkel)
				{
					CActorInstance& rkA = batch.items[0].pInst->GetGraphicThingInstanceRef();
					CGrannyLODController* pMainLod = rkA.GetLODControllerPointer((DWORD)CRaceData::PART_MAIN);
					if (pMainLod && pMainLod->isModelInstance() && pMainLod->GetModelInstance())
						pMetaSrc = pMainLod->GetModelInstance();
				}
			}
#else
			(void)bPCBatch;
#endif
			if (!pMetaSrc)
				return (size_t)MAX_BONES;
			granny_model_instance* pGrn = pMetaSrc->GetGrannyModelInstancePtr();
			granny_skeleton* pSkel = pGrn ? GrannyGetSourceSkeleton(pGrn) : nullptr;
			int n = (pSkel && pSkel->BoneCount > 0) ? pSkel->BoneCount : MAX_BONES;
			if (n > MAX_BONES)
				n = MAX_BONES;
			return (size_t)n;
		};

		size_t budgetUsed = 0;
		const size_t budget = (size_t)MOB_VS_INST_MAX_FRAME_BONES;
		// Same order as Flush: non-PC (pets/NPC) packs first, then PC/mount packs.
		for (int pass = 0; pass < 2; ++pass)
		{
			for (SBatch& batch : m_batches)
			{
				if (batch.items.empty() || !batch.pModel)
					continue;
				const bool bPCBatch = batch.bHasPC || BatchContainsPC(batch);
				if ((pass == 0) == bPCBatch)
					continue;
				const size_t bones = batchBones(batch, bPCBatch);
				const size_t room = (budgetUsed < budget) ? (budget - budgetUsed) : 0;
				size_t fit = bones ? (room / bones) : batch.items.size();
				if (fit < batch.items.size())
				{
					MobVsInstLog("PC BUDGET trim items=%u fit=%u bones=%u used=%u",
						(UINT)batch.items.size(), (UINT)fit, (UINT)bones, (UINT)budgetUsed);
					if (fit < 2)
						fit = 0;
					batch.items.resize(fit);
				}
				budgetUsed += batch.items.size() * bones;
			}
		}
	}

#if (defined(ENABLE_MOB_SHARED_POSE) && ENABLE_MOB_SHARED_POSE) \
	|| (defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM)
	{
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		const bool bPerfMobShare = CPerfSystem::Instance().IsInitialized()
			&& CPerfSystem::Instance().WantMobSharedPose();
#else
		const bool bPerfMobShare = false;
#endif
#if defined(ENABLE_MOB_SHARED_POSE) && ENABLE_MOB_SHARED_POSE
		const bool bLocaleMobShare = true;
#else
		const bool bLocaleMobShare = false;
#endif
#ifndef MOB_SHARED_POSE_MIN
#define MOB_SHARED_POSE_MIN 8
#endif
		unsigned mobShareMin = (unsigned)MOB_SHARED_POSE_MIN;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		if (bPerfMobShare)
		{
			const uint32_t pm = CPerfSystem::Instance().GetMobSharedPoseMin();
			if (pm > 0)
				mobShareMin = (unsigned)pm;
		}
#endif
		if (bLocaleMobShare || bPerfMobShare)
		{
			for (SBatch& batch : m_batches)
			{
				batch.bSharedPose = false;
				batch.pSharedPoseDonor = nullptr;
				if (batch.items.size() < (size_t)mobShareMin || !batch.pModel)
					continue;

#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
#if !defined(MOB_SHARED_POSE_ALLOW_PC) || !MOB_SHARED_POSE_ALLOW_PC
				if (BatchContainsPC(batch))
					continue;
#endif
#endif

				CGrannyModelInstance* pDonor = nullptr;
				int idleCount = 0;
				for (const SPending& pend : batch.items)
				{
					if (!pend.pModelInst || !pend.pInst)
						continue;
					if (!IsIdleForSharedPose(pend.pInst))
						continue;
					++idleCount;
					if (!pDonor)
						pDonor = pend.pModelInst;
				}
				if (!pDonor || idleCount < (int)mobShareMin)
					continue;

				batch.bSharedPose = true;
				batch.pSharedPoseDonor = pDonor;
				m_sharedPoseDonors[batch.pModel] = pDonor;
				++m_dwLastSharedPoseCount;

				for (const SPending& pend : batch.items)
				{
					if (!pend.pModelInst || !pend.pInst || pend.pModelInst == pDonor)
						continue;
					if (!IsIdleForSharedPose(pend.pInst))
						continue;
					pend.pModelInst->SetSkipSharedPoseDeform(true);
					pend.pModelInst->SetSharedPoseDonor(pDonor);
					m_skipSharedPoseModelInsts.insert(pend.pModelInst);
				}
			}
		}
		else
		{
			for (SBatch& batch : m_batches)
			{
				batch.bSharedPose = false;
				batch.pSharedPoseDonor = nullptr;
			}
		}
	}
#else
	// Shared pose OFF — each enemy keeps own bones (fixes giant spike/explode packs).
	for (SBatch& batch : m_batches)
	{
		batch.bSharedPose = false;
		batch.pSharedPoseDonor = nullptr;
	}
#endif

#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM \
	&& defined(ENABLE_MOUNT_IDLE_POSE_BANK) && ENABLE_MOUNT_IDLE_POSE_BANK
	// IdlePoseBank PreMark: WAIT mount meshes → one donor samples Granny, followers
	// SkipSharedPoseDeform (UpdateWorldMatrices only). Rider bodies never marked.
#ifndef MOUNT_IDLE_POSE_BANK_MIN
#define MOUNT_IDLE_POSE_BANK_MIN 4
#endif
	{
		unsigned bankMin = (unsigned)MOUNT_IDLE_POSE_BANK_MIN;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		if (CPerfSystem::Instance().IsInitialized())
		{
			const uint32_t perfMin = CPerfSystem::Instance().GetMountPoseBankMin();
			if (perfMin > 0 && perfMin < bankMin)
				bankMin = (unsigned)perfMin;
		}
#endif
		unsigned bankFollowers = 0;
		unsigned bankDonors = 0;
		for (SBatch& batch : m_batches)
		{
			if (!batch.bHasPC || !batch.pModel || batch.items.size() < (size_t)bankMin)
				continue;

			CGrannyModelInstance* pDonor = nullptr;
			int idleMounts = 0;
			for (const SPending& pend : batch.items)
			{
				if (!pend.pModelInst || !pend.pInst || !pend.pWorldActor)
					continue;
				if (!IsIdleForSharedPose(pend.pInst))
					continue;
				++idleMounts;
				if (!pDonor)
					pDonor = pend.pModelInst;
			}
			if (!pDonor || idleMounts < (int)bankMin)
				continue;

			batch.bSharedPose = true;
			batch.pSharedPoseDonor = pDonor;
			++bankDonors;

			for (const SPending& pend : batch.items)
			{
				if (!pend.pModelInst || !pend.pInst || !pend.pWorldActor)
					continue;
				if (pend.pModelInst == pDonor)
					continue;
				if (!IsIdleForSharedPose(pend.pInst))
					continue;
				pend.pModelInst->SetSkipSharedPoseDeform(true);
				pend.pModelInst->SetSharedPoseDonor(pDonor);
				m_skipSharedPoseModelInsts.insert(pend.pModelInst);
				++bankFollowers;
			}
		}
#ifdef ENABLE_AET2_PERF_SYSTEM
		CAet2PerfSystem::Instance().NotePoseBankDonors(bankDonors);
		CAet2PerfSystem::Instance().NotePoseBankFollowers(bankFollowers);
#endif
	}
#endif

#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
	s_petPreSkip.clear();
	{
		const DWORD nowPoll = GetTickCount();
		if (nowPoll - s_dwPetSkipCsPoll > 1000u)
		{
			s_dwPetSkipCsPoll = nowPoll;
			s_bPetSkipCsOn = true; // runtime flag-file toggle removed (compile-time only)
			if (!s_bPetSkipCsOn)
				s_petPackedPrev.clear();
		}
	}
#endif
	// Mark SkipCS for VS_INST batches (enemy + PC/mount). Granny pose still runs;
	// MeshDeform CS skipped (VS_INST skins on GPU). Miss → ForceDispatch in FlushBatch.
	for (SBatch& batch : m_batches)
	{
		if (batch.items.empty() || !batch.pModel)
			continue;
		const bool bPCBatch = batch.bHasPC || BatchContainsPC(batch);
#if !(defined(ENABLE_PC_VS_INST_SIZE1) && ENABLE_PC_VS_INST_SIZE1)
		// Without size-1 VS_INST, PreMark must not SkipCS unique PCs (Flush rejects them).
		if (bPCBatch && batch.items.size() < 2)
			continue;
#endif
		// Pets: NEVER SkipCS in PreMark (SoftLOD mid + SkipCS = Fire Phoenix spike).
		// MeshDeform CS always runs; Flush sets SkipCS on liveModels only after pack OK.
		for (const SPending& pend : batch.items)
		{
			if (!pend.pModelInst || !pend.pInst)
				continue;
			const bool bEnemy = pend.pInst->IsEnemy() && !pend.pInst->IsPC() && !pend.pInst->IsStone();
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			const bool bPC = pend.pInst->IsPC() && !pend.pInst->IsPoly();
#else
			const bool bPC = false;
#endif
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
			if (PlayerVsInst_IsPetLike(pend.pInst))
			{
				if (!s_bPetSkipCsOn
					|| s_petPackedPrev.find(pend.pModelInst) == s_petPackedPrev.end()
					|| pend.pInst->GetCachedDistanceToMain() < kPetSkipCsMinDist
					|| !pend.pModelInst->IsMeshDeformCSHasValidOutput())
					continue;
#ifdef ENABLE_MESH_DEFORM_CS
				pend.pModelInst->SetSkipMeshDeformCS(true);
#endif
				m_skipDeformModelInsts.insert(pend.pModelInst);
				const DWORD petVid = pend.pInst->GetVirtualID();
				if (petVid)
					m_skipDeformCSVIDs.insert(petVid);
				s_petPreSkip.emplace_back(petVid, pend.pModelInst);
				continue;
			}
#endif
			if (!bEnemy && !bPC)
				continue;
#if !(defined(ENABLE_PC_VS_INST_SIZE1) && ENABLE_PC_VS_INST_SIZE1)
			(void)bPCBatch;
#endif
#ifdef ENABLE_MESH_DEFORM_CS
			pend.pModelInst->SetSkipMeshDeformCS(true);
#endif
			m_skipDeformModelInsts.insert(pend.pModelInst);
			if (pend.pInst->GetVirtualID())
				m_skipDeformCSVIDs.insert(pend.pInst->GetVirtualID());
		}
	}

	// Keep m_batches for Render Flush — previously cleared here forced a second
	// full Collect over every alive actor the same frame (O(N) waste ×2).
	m_instancedVIDs.clear();
	m_instancedModelInsts.clear();
	m_dwLastBatchCount = 0;
	m_dwLastInstanceCount = 0;
	m_dwLastDrawCount = 0;
	m_bDeformBatchesReady = !m_batches.empty();
}

bool CPlayerSkinnedInstancedRenderer::ShouldSkipMeshDeformCS(DWORD dwVID) const
{
	return m_skipDeformCSVIDs.find(dwVID) != m_skipDeformCSVIDs.end();
}

bool CPlayerSkinnedInstancedRenderer::ShouldSkipMeshDeformCSForModel(CGrannyModelInstance* pModelInst) const
{
	if (!pModelInst)
		return false;
	return m_skipDeformModelInsts.find(pModelInst) != m_skipDeformModelInsts.end();
}

bool CPlayerSkinnedInstancedRenderer::WasModelInstanced(CGrannyModelInstance* pModelInst) const
{
	if (!pModelInst)
		return false;
	return m_instancedModelInsts.find(pModelInst) != m_instancedModelInsts.end();
}

bool CPlayerSkinnedInstancedRenderer::WasModelRigidDeferred(CGrannyModelInstance* pModelInst) const
{
	if (!pModelInst)
		return false;
	return m_rigidDeferredModelInsts.find(pModelInst) != m_rigidDeferredModelInsts.end();
}

bool CPlayerSkinnedInstancedRenderer::IsEligible(CInstanceBase* pkInst) const
{
	if (!IsActive() || !pkInst)
		return false;
	// PC + pet/npc_pet — enemies go to CMobSkinnedInstancedRenderer.
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	const bool bPC = (pkInst->IsPC() && !pkInst->IsPoly());
#else
	const bool bPC = false;
#endif
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
	const bool bPet = PlayerVsInst_IsPetLike(pkInst);
#else
	const bool bPet = false;
#endif
	// Pets: VS_INST OK with per-instance bones. Shared-pose packs (MOB_SHARED_POSE)
	// were the Fire Phoenix spike — that path stays OFF in Locale.
	if (!bPC && !bPet)
		return false;
	return pkInst->IsEligibleForSkinnedInstancedRender() ? true : false;
}

namespace
{
	thread_local std::vector<CPlayerSkinnedInstancedRenderer::SCollectDigest>* g_playerGatherOut = nullptr;
}

bool CPlayerSkinnedInstancedRenderer::GatherCollectDigests(CInstanceBase* pkInst, std::vector<SCollectDigest>& out)
{
	g_playerGatherOut = &out;
	const bool ok = Collect(pkInst);
	g_playerGatherOut = nullptr;
	return ok;
}

void CPlayerSkinnedInstancedRenderer::CommitCollectDigests(const std::vector<SCollectDigest>& items)
{
	for (const SCollectDigest& d : items)
	{
		if (!d.pModel || !d.pInst || !d.pModelInst)
			continue;
		const SBatchKey key{ d.pModel, d.skin };
		auto it = m_batchLookup.find(key);
		size_t idx;
		if (it == m_batchLookup.end())
		{
			idx = m_batches.size();
			m_batches.push_back(SBatch());
			m_batches.back().pModel = d.pModel;
			m_batches.back().pSharedPoseDonor = nullptr;
			m_batches.back().bSharedPose = false;
			m_batches.back().bHasPC = false;
			m_batchLookup[key] = idx;
		}
		else
			idx = it->second;

		SPending pend{};
		pend.pInst = d.pInst;
		pend.pModelInst = d.pModelInst;
		pend.pModel = d.pModel;
		pend.lodIndex = d.lodIndex;
		pend.pWorldActor = d.pWorldActor;
		m_batches[idx].items.push_back(pend);
		if (d.bHasPC)
			m_batches[idx].bHasPC = true;
	}
}

bool CPlayerSkinnedInstancedRenderer::Collect(CInstanceBase* pkInst)
{
	if (!pkInst)
		return false;

	// Never collect enemies here.
	if (pkInst->IsEnemy() && !pkInst->IsPC() && !pkInst->IsStone())
		return false;

	if (!IsEligible(pkInst))
	{
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
		if (pkInst->IsPC() && !pkInst->IsPoly())
		{
			++m_dwLastRejectCount;
			++m_dwLastPcCollectFail;
		}
#endif
		return false;
	}

	CActorInstance& rkActor = pkInst->GetGraphicThingInstanceRef();
	const DWORD vid = pkInst->GetVirtualID();

	// Do NOT clear SkipCS here — PreMark/Flush own it. Clearing mid-Collect caused
	// Deform to re-run MeshDeform CS on every instanced mob (double skin → hitch).

#ifndef MOB_VS_INST_SPAWN_GRACE_FRAMES
#define MOB_VS_INST_SPAWN_GRACE_FRAMES 2
#endif
	const DWORD spawnGraceMs = (DWORD)MOB_VS_INST_SPAWN_GRACE_FRAMES * 16u;
	const DWORD nowTick = GetTickCount();
	// MT gather: never touch shared unordered_map from workers.
	if (!g_playerGatherOut && vid != 0)
	{
		const auto itBan = m_vsInstBanUntilTick.find(vid);
		if (itBan != m_vsInstBanUntilTick.end() && itBan->second > nowTick)
			return false;
	}
	if (rkActor.IsSpawnMotion())
	{
		if (!g_playerGatherOut && vid != 0 && m_vsInstBanUntilTick.find(vid) == m_vsInstBanUntilTick.end())
			m_vsInstBanUntilTick[vid] = nowTick + spawnGraceMs;
		return false;
	}

#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	const bool bPC = (pkInst->IsPC() && !pkInst->IsPoly());
	const bool bMountedPC = bPC && (pkInst->IsMountingHorse() || pkInst->GetMountVnum() != 0);
	const bool bSkipAttach = bPC && rkActor.GetSkipAttachParts();
	const bool bSkipHeavy = bPC && rkActor.GetSkipCrowdHeavyParts();
	// Main PC: always solo like Select. Unequipping sash used to flip MAIN into
	// VS_INST SkipCS → weapon sphere chrome strobed (Gyazo) while body stayed
	// instanced. Remotes may still batch; local player chrome/shadow stay stable.
	// (__IsMainInstance is protected — compare via CharacterManager.)
	if (bPC && pkInst == CPythonCharacterManager::Instance().GetMainInstancePtr())
	{
		if (g_playerGatherOut)
			return false;
#ifdef ENABLE_SASH_SYSTEM
		PcClearVsInstSkipFlags(rkActor);
#endif
		if (vid != 0)
		{
			m_skipDeformCSVIDs.erase(vid);
			m_instancedVIDs.erase(vid);
		}
		return false;
	}
#if defined(ENABLE_SASH_SYSTEM) && !(defined(ENABLE_BATCH_PC_ACCE) && ENABLE_BATCH_PC_ACCE)
	// Without ACCE batch: sash remotes stay full solo (Spine2 chrome). With ACCE=1, MAIN+sash VS_INST.
	if (bPC && PcHasEquippedSash(rkActor))
	{
		if (g_playerGatherOut)
			return false;
		PcClearVsInstSkipFlags(rkActor);
		if (vid != 0)
		{
			m_skipDeformCSVIDs.erase(vid);
			m_instancedVIDs.erase(vid);
		}
		return false;
	}
#endif
#else
	const bool bPC = false;
	const bool bMountedPC = false;
	const bool bSkipAttach = false;
	const bool bSkipHeavy = false;
	(void)bSkipAttach;
	(void)bSkipHeavy;
#endif
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
	const bool bPet = PlayerVsInst_IsPetLike(pkInst);
#else
	const bool bPet = false;
#endif

	const bool riderPoseOk = rkActor.IsDeformUpdated();
	// On-foot / enemy / pet: need actor pose. Mounted: horse path gates on horse pose;
	// rider parts (when ALLOW_MOUNTED_PC) still need riderPoseOk.
	if (!bMountedPC && !riderPoseOk)
		return false;

	const int lodCount = (int)rkActor.GetLODControllerCount();
	bool any = false;

#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	// Crowd only: mounted remote riders pack hair/weapon/sash (NOT body — body stays
	// solo like before, it is also the attach-bone donor). 500 riders were ~1500
	// solo draws + CS deforms. Normal play (< threshold) keeps the old solo path.
#ifndef MOB_VS_INST_MOUNTED_PARTS_CROWD_ALIVE
#define MOB_VS_INST_MOUNTED_PARTS_CROWD_ALIVE 300
#endif
	// Runtime flag-file toggle (logs/off_crowd_parts.flag) removed — compile-time only.
	const bool s_bCrowdPartsOff = false;
#if defined(ATH64_MOUNTED_SASH_BATCH) && ATH64_MOUNTED_SASH_BATCH
	// Sash riders pack hair/weapon/sash too. The historic strobe came from the
	// render loop drawing VS_INST'd weapon/sash a second time solo (fixed there).
	const bool s_bSashCrowdPackOn = true;
#else
	// OFF: packing hair/weapon of sash riders strobes the sash (user-confirmed
	// twice). Sash riders stay fully solo.
	const bool s_bSashCrowdPackOn = false;
#endif
	// Sash wearers stay FULL solo (same rule as the main PC / Select): mixing a
	// solo body+sash with VS_INST hair/weapon on one rider strobed the sash/weapon
	// sphere chrome on remote riders only ("palpaie ca o umbra"). Sash-less riders
	// keep the crowd pack.
	const bool bMountedPartsCrowd = bMountedPC && !s_bCrowdPartsOff
#ifdef ENABLE_SASH_SYSTEM
		&& (s_bSashCrowdPackOn || !PcHasEquippedSash(rkActor))
#endif
		&& MOB_VS_INST_MOUNTED_PARTS_CROWD_ALIVE > 0
		&& CPythonCharacterManager::Instance().GetAliveEntityCount()
			>= (unsigned)MOB_VS_INST_MOUNTED_PARTS_CROWD_ALIVE;
#else
	const bool bMountedPartsCrowd = false;
#endif
	const bool bCollectRiderLods =
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
		!bMountedPC || bMountedPartsCrowd || (
#if defined(MOB_VS_INST_ALLOW_MOUNTED_PC) && MOB_VS_INST_ALLOW_MOUNTED_PC
			// Sash riders keep the full solo path: mixing solo body+sash with
			// VS_INST hair/weapon strobed the sphere chrome (see bMountedPartsCrowd).
#ifdef ENABLE_SASH_SYSTEM
			(s_bSashCrowdPackOn || !PcHasEquippedSash(rkActor))
#else
			true
#endif
#else
			false
#endif
		);
#else
		true;
#endif

	if (bCollectRiderLods && riderPoseOk)
	{
		for (int lod = 0; lod < lodCount; ++lod)
		{
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			if (bPC && PcLodBlockedByCrowdLod(lod, bSkipAttach, bSkipHeavy))
				continue;
			if (bPC && PcLodKeepNormalRender(lod))
				continue;
#if !(defined(MOB_VS_INST_ALLOW_MOUNTED_PC) && MOB_VS_INST_ALLOW_MOUNTED_PC)
			if (bMountedPC && lod == (int)CRaceData::PART_MAIN)
				continue; // crowd mounted path: body stays solo
#endif
#if defined(ENABLE_SASH_SYSTEM) && !(defined(ATH64_MOUNTED_SASH_BATCH) && ATH64_MOUNTED_SASH_BATCH)
			// Mounted sash jittered in VS_INST (Spine2 attach on a horse-attached
			// body + ComposeSash world). Keep it on the solo path like before.
			// ATH64: VS_INST now uses the sash's own deform-time world (FlushBatch).
			if (bMountedPC && lod == (int)CRaceData::PART_SASH)
				continue;
#endif
#endif

			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(lod);
			if (!pLod || !pLod->isModelInstance())
				continue;
			// Enemy/stone/pet: always highest mesh — SoftLOD mid + VS_INST SkipCS
			// spike-explodes Fire Phoenix / Jak-To on some GPUs.
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
			if ((pkInst->IsEnemy() || pkInst->IsStone()) && !pkInst->IsPC())
			{
				if (!pLod->IsLockHighestMeshLOD())
					pLod->SetLockHighestMeshLOD(true);
			}
#endif
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
			if (bPet)
			{
				if (!pLod->IsLockHighestMeshLOD())
					pLod->SetLockHighestMeshLOD(true);
			}
#endif
			CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
			if (!pModelInst || pModelInst->IsEmpty())
				continue;
			// Pet/enemy: never pack SoftLOD mid-MI (budget lag on weak PCs).
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
			if (bPet)
			{
				CGrannyModelInstance* pHighest = pLod->GetHighestModelInstance();
				if (!pHighest || pHighest != pModelInst)
					continue;
			}
#endif
			CGrannyModel* pModel = pModelInst->GetModel();
			if (!IsSkinnedInstModel(pModel))
				continue;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			// Sash/weapon bone donors: keep MAIN solo so body + attaches share live
			// Sample (Select parity). VS_INST SkipCS on MAIN desynced attach bones.
			if (bPC && lod == (int)CRaceData::PART_MAIN && pModelInst->IsAttachBoneDonor())
				continue;
#endif
#if defined(ENABLE_BATCH_PC_HAIR) && ENABLE_BATCH_PC_HAIR
			// Hair SetModelInstance(..., PART_MAIN) builds remapped local skinned VB.
			// Without it, VS_INST would bind the GR2 shared VB (hair-skel indices) against
			// the MAIN palette → floating / detached hair. Keep on solo until remapped.
			if (bPC && lod == (int)CRaceData::PART_HAIR && !pModelInst->HasLocalSkinnedVertexBuffer())
				continue;
#endif

			// PC same-GR2 coalesce (SkinKey DDS noise split packs into size-1 draws).
			bool bPcModelKey = false;
			std::uintptr_t hairRaceSkin = 0;
#if defined(ENABLE_PC_BODY_BATCH_MODEL_KEY) && ENABLE_PC_BODY_BATCH_MODEL_KEY
			if (bPC && lod == (int)CRaceData::PART_MAIN)
				bPcModelKey = true;
#endif
#if defined(ENABLE_PC_WEAPON_BATCH_MODEL_KEY) && ENABLE_PC_WEAPON_BATCH_MODEL_KEY
			if (bPC && (lod == (int)CRaceData::PART_WEAPON || lod == (int)CRaceData::PART_WEAPON_LEFT))
				bPcModelKey = true;
#endif
#if defined(ENABLE_PC_ACCE_BATCH_MODEL_KEY) && ENABLE_PC_ACCE_BATCH_MODEL_KEY
			if (bPC && lod == (int)CRaceData::PART_SASH)
				bPcModelKey = true;
#endif
#if defined(ENABLE_BATCH_PC_HAIR) && ENABLE_BATCH_PC_HAIR
			// Remap targets race MAIN skeleton — never coalesce warrior+sura same hair GR2.
			if (bPC && lod == (int)CRaceData::PART_HAIR && pkInst)
			{
				hairRaceSkin = (std::uintptr_t)pkInst->GetRace();
				if (hairRaceSkin == 0)
					hairRaceSkin = 1;
			}
#endif
			std::uintptr_t skin =
				hairRaceSkin ? hairRaceSkin : (bPcModelKey ? 0 : SkinKey(pModelInst));
#if defined(ATH64_PC_WEAPON_MATKEY_PACK) && ATH64_PC_WEAPON_MATKEY_PACK
			if (IsPcWeaponPend(pkInst, lod, nullptr))
				skin = PcWeaponMatKey(pModelInst);
#endif
			if (g_playerGatherOut)
			{
				SCollectDigest dig{};
				dig.pModel = pModel;
				dig.skin = skin;
				dig.pInst = pkInst;
				dig.pModelInst = pModelInst;
				dig.lodIndex = lod;
				dig.pWorldActor = nullptr;
				dig.bHasPC = bPC;
				g_playerGatherOut->push_back(dig);
				any = true;
				continue;
			}

			const SBatchKey key{ pModel, skin };
			auto it = m_batchLookup.find(key);
			size_t idx;
			if (it == m_batchLookup.end())
			{
				idx = m_batches.size();
				m_batches.push_back(SBatch());
				m_batches.back().pModel = pModel;
				m_batches.back().pSharedPoseDonor = nullptr;
				m_batches.back().bSharedPose = false;
				m_batches.back().bHasPC = false;
				m_batchLookup[key] = idx;
			}
			else
				idx = it->second;

			SPending pend{};
			pend.pInst = pkInst;
			pend.pModelInst = pModelInst;
			pend.pModel = pModel;
			pend.lodIndex = lod;
			// Rider world matrix (seat already baked into actor) — never horse matrix.
			pend.pWorldActor = nullptr;
			m_batches[idx].items.push_back(pend);
			if (bPC)
				m_batches[idx].bHasPC = true;
			any = true;
		}
	}

#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	// Horse VS_INST (ENABLE_BATCH_MOUNT): same mount GR2/skin → 1 draw.
	// Rider body uses rider matrix above when MOB_VS_INST_ALLOW_MOUNTED_PC=1.
#if defined(ENABLE_BATCH_MOUNT) && ENABLE_BATCH_MOUNT
	if (bMountedPC)
	{
		CActorInstance* pHorse = pkInst->GetHorseActorPtr();
		if (pHorse && pHorse->IsDeformUpdated() && !__IsHorseNearCameraSolo(pHorse))
		{
			const int horseLodCount = (int)pHorse->GetLODControllerCount();
			for (int lod = 0; lod < horseLodCount; ++lod)
			{
				CGrannyLODController* pLod = pHorse->GetLODControllerPointer(lod);
				if (!pLod || !pLod->isModelInstance())
					continue;
				// Do NOT force LockHighest here — InstanceBase owns near/far mount LOD
				// (forced lock every Collect kept 600 horses on high-poly → 3M tris).
				CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
				if (!pModelInst || pModelInst->IsEmpty())
					continue;
				CGrannyModel* pModel = pModelInst->GetModel();
				if (!IsSkinnedInstModel(pModel))
					continue;

				// Aet2Perf: same horse GR2 → one batch (SkinKey DDS noise split packs).
#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM \
	&& defined(ENABLE_MOUNT_BATCH_MODEL_KEY) && ENABLE_MOUNT_BATCH_MODEL_KEY
				const std::uintptr_t skin = 0;
#else
				const std::uintptr_t skin = SkinKey(pModelInst);
#endif
				if (g_playerGatherOut)
				{
					SCollectDigest dig{};
					dig.pModel = pModel;
					dig.skin = skin;
					dig.pInst = pkInst;
					dig.pModelInst = pModelInst;
					dig.lodIndex = lod;
					dig.pWorldActor = pHorse;
					dig.bHasPC = true;
					g_playerGatherOut->push_back(dig);
					any = true;
					continue;
				}

				const SBatchKey key{ pModel, skin };
				auto it = m_batchLookup.find(key);
				size_t idx;
				if (it == m_batchLookup.end())
				{
					idx = m_batches.size();
					m_batches.push_back(SBatch());
					m_batches.back().pModel = pModel;
					m_batches.back().pSharedPoseDonor = nullptr;
					m_batches.back().bSharedPose = false;
					m_batches.back().bHasPC = true;
					m_batchLookup[key] = idx;
				}
				else
					idx = it->second;

				SPending pend{};
				pend.pInst = pkInst;
				pend.pModelInst = pModelInst;
				pend.pModel = pModel;
				pend.lodIndex = lod;
				pend.pWorldActor = pHorse;
				m_batches[idx].items.push_back(pend);
				m_batches[idx].bHasPC = true;
				any = true;
			}
		}
	}
#endif
#endif

#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	if (bPC)
	{
		if (any)
			++m_dwLastPcCollectOk;
		else
			++m_dwLastPcCollectFail;
	}
#endif
	return any;
}

bool CPlayerSkinnedInstancedRenderer::WasInstanced(DWORD dwVID) const
{
	return m_instancedVIDs.find(dwVID) != m_instancedVIDs.end();
}

bool CPlayerSkinnedInstancedRenderer::WasRigidDeferred(DWORD dwVID) const
{
	return m_rigidDeferredVIDs.find(dwVID) != m_rigidDeferredVIDs.end();
}

void CPlayerSkinnedInstancedRenderer::ClearUndrawnBatchSkipCS(SBatch& batch)
{
	for (const SPending& pend : batch.items)
	{
		if (!pend.pModelInst || !pend.pInst)
			continue;
		if (WasModelInstanced(pend.pModelInst))
			continue;
		const DWORD vid = pend.pInst->GetVirtualID();
		// Warp/delete mid-frame: ptr may be freed — never touch MI unless VID still maps here.
		if (CPythonCharacterManager::Instance().GetInstancePtr(vid) != pend.pInst)
		{
			m_skipDeformModelInsts.erase(pend.pModelInst);
			m_skipDeformCSVIDs.erase(vid);
			m_skipSharedPoseModelInsts.erase(pend.pModelInst);
			continue;
		}
#ifdef ENABLE_MESH_DEFORM_CS
		pend.pModelInst->SetSkipMeshDeformCS(false);
		pend.pModelInst->SetMeshDeformBatchAllowed(false);
		pend.pModelInst->SetSkipDeformMeshRender(false);
		pend.pModelInst->SetSkipRigidMeshRender(false);
#endif
		m_skipDeformModelInsts.erase(pend.pModelInst);
		m_skipDeformCSVIDs.erase(vid);
		if (pend.pModelInst->IsSkipSharedPoseDeform())
		{
			pend.pModelInst->SetSkipSharedPoseDeform(false);
			pend.pModelInst->SetSharedPoseDonor(nullptr);
			m_skipSharedPoseModelInsts.erase(pend.pModelInst);
		}
	}
}

bool CPlayerSkinnedInstancedRenderer::FlushBatch(SBatch& batch)
{
	if (!batch.pModel || batch.items.empty())
		return false;

	const bool bPCBatch = batch.bHasPC || BatchContainsPC(batch);
	// Enemies: allow size==1 so a lone wolf/bear matches pack VS_INST look.
	// PC size-1: optional VS_INST (cuts solo CS+draw that pegs GPU 3D at 100%).
#if !(defined(ENABLE_PC_VS_INST_SIZE1) && ENABLE_PC_VS_INST_SIZE1)
	if (batch.items.size() < 2 && bPCBatch)
	{
		ClearUndrawnBatchSkipCS(batch);
		return false;
	}
#endif

	ID3D11Buffer* pVB = batch.pModel->GetSkinnedD3DVertexBuffer();
	ID3D11Buffer* pIB = batch.pModel->GetD3DIndexBuffer();
	if (!pVB || !pIB)
	{
		ClearUndrawnBatchSkipCS(batch);
		return false;
	}

	static std::vector<Matrix> s_worlds;

	// Shader mesh_skinned_inst_vs.hlsl holds MAX_INSTANCES = 256 worlds; never exceed.
	const UINT maxInst = (UINT)((SKINNED_INST_MAX < 256) ? SKINNED_INST_MAX : 256);
	const size_t total = batch.items.size();
	bool anyDrawn = false;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	if (bPCBatch)
		++m_dwLastPcSharedBlocked;
#endif

	// PC batches: never shared-pose. Enemy shared-pose: locale OR PerfSys Heavy/Extreme.
	unsigned mobShareMinFlush = 8;
#if defined(ENABLE_MOB_SHARED_POSE) && ENABLE_MOB_SHARED_POSE
#ifndef MOB_SHARED_POSE_MIN
#define MOB_SHARED_POSE_MIN 8
#endif
	mobShareMinFlush = (unsigned)MOB_SHARED_POSE_MIN;
	const bool bLocaleMobShareFlush = true;
#else
	const bool bLocaleMobShareFlush = false;
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	const bool bPerfMobShareFlush = CPerfSystem::Instance().IsInitialized()
		&& CPerfSystem::Instance().WantMobSharedPose();
	if (bPerfMobShareFlush)
	{
		const uint32_t pm = CPerfSystem::Instance().GetMobSharedPoseMin();
		if (pm > 0)
			mobShareMinFlush = (unsigned)pm;
	}
#else
	const bool bPerfMobShareFlush = false;
#endif
	const bool bShared =
		!bPCBatch && (bLocaleMobShareFlush || bPerfMobShareFlush)
		&& (batch.items.size() >= (size_t)mobShareMinFlush);
	CGrannyModelInstance* pSharedDonor = nullptr;
	if (bShared)
	{
		auto itDonor = m_sharedPoseDonors.find(batch.pModel);
		if (itDonor != m_sharedPoseDonors.end())
			pSharedDonor = itDonor->second;
		if (!pSharedDonor)
		{
			for (const SPending& pend : batch.items)
			{
				if (pend.pModelInst && !pend.pModelInst->IsSkipSharedPoseDeform())
				{
					pSharedDonor = pend.pModelInst;
					break;
				}
			}
		}
		if (!pSharedDonor && !batch.items.empty())
			pSharedDonor = batch.items[0].pModelInst;
	}

	// Resolve bone count once from donor / first valid instance.
	int boneCount = MAX_BONES;
	int deformMeshIdx = -1;
	{
		CGrannyModelInstance* pMetaSrc = pSharedDonor ? pSharedDonor : batch.items[0].pModelInst;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
		// Hair → PART_MAIN skeleton. Weapon/sash → own attach skeleton (MAIN = strobe).
		// Mount batches (pWorldActor) keep horse skeleton — remapping to rider
		// BoneCount made memcpy read past horse world-pose → AV in FlushBatch.
		if (bPCBatch && batch.items[0].pInst && !batch.items[0].pWorldActor)
		{
			const int lod0 = batch.items[0].lodIndex;
			const bool bOwnSkel =
#ifdef ENABLE_SASH_SYSTEM
				(lod0 == (int)CRaceData::PART_SASH) ||
#endif
				(lod0 == (int)CRaceData::PART_WEAPON) ||
				(lod0 == (int)CRaceData::PART_WEAPON_LEFT);
			if (bOwnSkel && batch.items[0].pModelInst)
				pMetaSrc = batch.items[0].pModelInst;
			else
			{
				CActorInstance& rkA = batch.items[0].pInst->GetGraphicThingInstanceRef();
				CGrannyLODController* pMainLod = rkA.GetLODControllerPointer((DWORD)CRaceData::PART_MAIN);
				if (pMainLod && pMainLod->isModelInstance() && pMainLod->GetModelInstance())
					pMetaSrc = pMainLod->GetModelInstance();
			}
		}
		else if (bPCBatch && batch.items[0].pWorldActor && batch.items[0].pModelInst)
		{
			pMetaSrc = batch.items[0].pModelInst;
		}
#endif
		if (pMetaSrc)
		{
			granny_model_instance* pGrn = pMetaSrc->GetGrannyModelInstancePtr();
			granny_skeleton* pSkeleton = pGrn ? GrannyGetSourceSkeleton(pGrn) : nullptr;
			if (pSkeleton && pSkeleton->BoneCount > 0)
			{
				// FULL skeleton — same as UploadBoneMatricesToGPU / CS deform.
				// If mesh blend indices exceed skeleton, VS_INST would sample empty
				// palette slots → transparent shards. Leave those on solo CS/GPU skin.
				boneCount = pSkeleton->BoneCount;
				if (boneCount > MAX_BONES)
					boneCount = MAX_BONES;
				// Hair remapped blend indices live on the hair instance, not MAIN body meshes.
				CGrannyModelInstance* pHintSrc = pMetaSrc;
#if defined(ENABLE_BATCH_PC_HAIR) && ENABLE_BATCH_PC_HAIR
				if (bPCBatch && batch.items[0].lodIndex == (int)CRaceData::PART_HAIR
					&& batch.items[0].pModelInst)
					pHintSrc = batch.items[0].pModelInst;
#endif
				const int hint = pHintSrc ? pHintSrc->GetMaxBoneIndexHint() : 0;
				if (hint >= boneCount)
				{
					MobVsInstLog("BONE_HINT skip VS_INST hint=%d bones=%d", hint, boneCount);
					ClearUndrawnBatchSkipCS(batch);
					return false;
				}
#if defined(ENABLE_BATCH_PC_HAIR) && ENABLE_BATCH_PC_HAIR
				// Hair MUST use remapped local VB (indices → MAIN skeleton). Shared model
				// VB keeps hair-skel indices → glass/shards when skinned with MAIN bones.
				if (bPCBatch && batch.items[0].lodIndex == (int)CRaceData::PART_HAIR)
				{
					for (const SPending& hp : batch.items)
					{
						if (!hp.pModelInst || !hp.pModelInst->HasLocalSkinnedVertexBuffer())
						{
							MobVsInstLog("HAIR_NO_LOCAL_VB skip VS_INST");
							ClearUndrawnBatchSkipCS(batch);
							return false;
						}
					}
				}
#endif
			}
			else
			{
				// No valid skeleton — cannot instance this batch safely.
				ClearUndrawnBatchSkipCS(batch);
				return false;
			}
			const int meshCount = batch.pModel->GetMeshCount();
			for (int mi = 0; mi < meshCount; ++mi)
			{
				const CGrannyMesh* pMesh = batch.pModel->GetMeshPointer(mi);
				if (pMesh && !GrannyMeshIsRigid(pMesh->GetGrannyMeshPointer()))
				{
					deformMeshIdx = mi;
					break;
				}
			}
		}
		else
		{
			ClearUndrawnBatchSkipCS(batch);
			return false;
		}
	}

	Matrix sharedMeshLocal = XMMatrixIdentity();
	bool bHaveSharedMeshLocal = false;
	if (bShared && pSharedDonor)
	{
		const Matrix* pDonorMats = pSharedDonor->GetMeshMatricesPtr();
		CInstanceBase* pDonorInst = nullptr;
		for (const SPending& pend : batch.items)
		{
			if (pend.pModelInst == pSharedDonor)
			{
				pDonorInst = pend.pInst;
				break;
			}
		}
		if (pDonorMats && pDonorInst && deformMeshIdx >= 0)
		{
			const Matrix donorActor = pDonorInst->GetGraphicThingInstanceRef().GetMatrix();
			XMMATRIX invDonor = XMMatrixInverse(nullptr, donorActor);
			sharedMeshLocal = XMMatrixMultiply(pDonorMats[deformMeshIdx], invDonor);
			bHaveSharedMeshLocal = true;
		}
	}

	// Split idle (1 palette) vs movers (per-instance). One walker in a 256-chunk
	// used to force boneUpload = live*bones for everyone (31500 @ 500).
	std::vector<size_t> idleIdx;
	std::vector<size_t> moveIdx;
	idleIdx.reserve(total);
	moveIdx.reserve(total);
	if (bShared && pSharedDonor && !bPCBatch)
	{
		for (size_t i = 0; i < total; ++i)
		{
			const SPending& pend = batch.items[i];
			if (!pend.pModelInst || !pend.pInst || !pend.pModel)
				continue;
			if (IsSharedPoseSlot(pend.pInst, pend.pModelInst, pSharedDonor))
				idleIdx.push_back(i);
			else
				moveIdx.push_back(i);
		}
	}
	else if (!bPCBatch && total >= 2)
	{
#if defined(ENABLE_WAIT_GPU_BONE_PACK) && ENABLE_WAIT_GPU_BONE_PACK
		// Pack WAIT pets/mobs with 1 GPU bone palette (FPS). OFF by default —
		// RUN→WAIT snap to donor looked like anim reset on stop.
		for (size_t i = 0; i < total; ++i)
		{
			const SPending& pend = batch.items[i];
			if (!pend.pModelInst || !pend.pInst || !pend.pModel)
				continue;
			if (IsIdleForSharedPose(pend.pInst))
				idleIdx.push_back(i);
			else
				moveIdx.push_back(i);
		}
		if (idleIdx.size() < 2)
		{
			moveIdx.insert(moveIdx.end(), idleIdx.begin(), idleIdx.end());
			idleIdx.clear();
		}
		else if (!pSharedDonor)
		{
			for (size_t ii : idleIdx)
			{
				CGrannyModelInstance* pCand = batch.items[ii].pModelInst;
				if (pCand && !pCand->IsEmpty())
				{
					pSharedDonor = pCand;
					break;
				}
			}
		}
#else
		for (size_t i = 0; i < total; ++i)
		{
			const SPending& pend = batch.items[i];
			if (!pend.pModelInst || !pend.pInst || !pend.pModel)
				continue;
			moveIdx.push_back(i);
		}
#endif
	}
#if (defined(ENABLE_MOUNT_GPU_POSE_SHARE) && ENABLE_MOUNT_GPU_POSE_SHARE) \
	|| (defined(ENABLE_PC_RACE_GPU_POSE_SHARE) && ENABLE_PC_RACE_GPU_POSE_SHARE)
	else if (bPCBatch && total >= 2)
	{
		// WAIT mounts + idle foot PART_MAIN (same race pack): 1 GPU bone palette.
		// Motion/Deform stay live — NEVER SkipSharedPoseDeform (that froze gallop/seat).
#ifndef MOUNT_GPU_POSE_SHARE_MIN
#define MOUNT_GPU_POSE_SHARE_MIN 2
#endif
#ifndef PC_RACE_GPU_POSE_SHARE_MIN
#define PC_RACE_GPU_POSE_SHARE_MIN 2
#endif
		unsigned bankMinFlush = 2;
#if defined(ENABLE_MOUNT_GPU_POSE_SHARE) && ENABLE_MOUNT_GPU_POSE_SHARE
		bankMinFlush = (unsigned)MOUNT_GPU_POSE_SHARE_MIN;
#endif
#if defined(ENABLE_PC_RACE_GPU_POSE_SHARE) && ENABLE_PC_RACE_GPU_POSE_SHARE
		if ((unsigned)PC_RACE_GPU_POSE_SHARE_MIN > bankMinFlush)
			bankMinFlush = (unsigned)PC_RACE_GPU_POSE_SHARE_MIN;
#endif
		for (size_t i = 0; i < total; ++i)
		{
			const SPending& pend = batch.items[i];
			if (!pend.pModelInst || !pend.pInst || !pend.pModel)
				continue;
			const bool bMountMesh = (pend.pWorldActor != nullptr);
			bool bShareIdle = false;
#if defined(ENABLE_MOUNT_GPU_POSE_SHARE) && ENABLE_MOUNT_GPU_POSE_SHARE
			if (bMountMesh && IsIdleForSharedPose(pend.pInst))
				bShareIdle = true;
#endif
#if defined(ENABLE_PC_RACE_GPU_POSE_SHARE) && ENABLE_PC_RACE_GPU_POSE_SHARE
			// Foot PART_MAIN only — mounted riders keep per-instance bones (seat/hair sync).
			if (!bShareIdle && !bMountMesh
				&& pend.lodIndex == (int)CRaceData::PART_MAIN
				&& !pend.pInst->IsMountingHorse()
				&& IsIdleForSharedPose(pend.pInst))
				bShareIdle = true;
#endif
			if (bShareIdle)
				idleIdx.push_back(i);
			else
				moveIdx.push_back(i);
		}
		if (idleIdx.size() < (size_t)bankMinFlush)
		{
			moveIdx.insert(moveIdx.end(), idleIdx.begin(), idleIdx.end());
			idleIdx.clear();
		}
		else if (!pSharedDonor)
		{
			for (size_t ii : idleIdx)
			{
				CGrannyModelInstance* pCand = batch.items[ii].pModelInst;
				if (pCand && !pCand->IsEmpty())
				{
					pSharedDonor = pCand;
					break;
				}
			}
		}
	}
#endif
	else
	{
		// PC riders / size-1 / moving mounts: per-instance bone palette (seat sync).
		for (size_t i = 0; i < total; ++i)
		{
			const SPending& pend = batch.items[i];
			if (!pend.pModelInst || !pend.pInst || !pend.pModel)
				continue;
			moveIdx.push_back(i);
		}
	}

	granny_matrix_4x4* pDonorComposite = nullptr;
	if (pSharedDonor && (!idleIdx.empty() || bShared))
	{
		granny_world_pose* pDonorPose = pSharedDonor->GetWorldPosePtr();
		pDonorComposite = pDonorPose ? GrannyGetWorldPoseComposite4x4Array(pDonorPose) : nullptr;
	}

	auto resolveWorld = [&](const SPending& pend, bool useSharedLocal) -> Matrix
	{
		// Deform meshes: UpdateWorldMatrices sets meshMatrices = actor m_worldMatrix.
		// Mount parts use horse actor matrix (not rider) — otherwise horse draws at rider origin.
		CActorInstance& rkActorWorld = pend.pWorldActor
			? *pend.pWorldActor
			: pend.pInst->GetGraphicThingInstanceRef();
#if defined(ATH64_MOUNTED_SASH_BATCH) && ATH64_MOUNTED_SASH_BATCH && defined(ENABLE_GRANNY2_RUNTIME_REWRITE)
		// Mounted rider parts (hair/weapon/sash): the solo body was skinned with the
		// world matrix of THIS frame's Deform. Use that exact matrix (sash compose and
		// part transforms already applied) so packed parts never drift from the body.
		if (!pend.pWorldActor && pend.pModelInst
			&& pend.lodIndex == (int)CRaceData::PART_SASH
			&& (pend.pInst->IsMountingHorse() || pend.pInst->GetMountVnum() != 0))
		{
			Matrix deformWorld;
			if (pend.pModelInst->GetLastDeformWorld(&deformWorld))
			{
				if (useSharedLocal && bHaveSharedMeshLocal)
					return XMMatrixMultiply(sharedMeshLocal, deformWorld);
				return deformWorld;
			}
		}
#endif
		Matrix world = rkActorWorld.GetMatrix();
#if defined(ENABLE_OBJ_SCALLING) && defined(ENABLE_SASH_SYSTEM)
		// Sash solo deform uses ComposeSashAttachWorldMatrix — match here for VS_INST.
		if (!pend.pWorldActor && pend.lodIndex == (int)CRaceData::PART_SASH)
		{
			Matrix matSash;
			ComposeSashAttachWorldMatrix(
				rkActorWorld.GetScale(), rkActorWorld.GetScalePosition(), world, &matSash);
			world = matSash;
		}
#endif
		if (useSharedLocal && bHaveSharedMeshLocal)
			return XMMatrixMultiply(sharedMeshLocal, world);
		return world;
	};

	auto drawIndexList = [&](const std::vector<size_t>& indices, bool sharedSinglePose) -> void
	{
		if (indices.empty())
			return;

		auto alivePend = [](const SPending& pend) -> bool
		{
			if (!pend.pInst || !pend.pModelInst)
				return false;
			const DWORD vid = pend.pInst->GetVirtualID();
			return CPythonCharacterManager::Instance().GetInstancePtr(vid) == pend.pInst;
		};

		auto clearPendSkipCS = [&](const SPending& pend)
		{
			if (!pend.pModelInst || !pend.pInst)
				return;
#ifdef ENABLE_MESH_DEFORM_CS
			pend.pModelInst->SetSkipMeshDeformCS(false);
			pend.pModelInst->SetSkipDeformMeshRender(false);
			pend.pModelInst->SetSkipRigidMeshRender(false);
#endif
			m_skipDeformModelInsts.erase(pend.pModelInst);
			const DWORD vid = pend.pInst->GetVirtualID();
			if (vid)
				m_skipDeformCSVIDs.erase(vid);
		};

		auto lodMiMatches = [](const SPending& pend) -> bool
		{
			if (!pend.pInst || !pend.pModelInst || pend.lodIndex < 0)
				return false;
			CActorInstance* pWorld = pend.pWorldActor
				? pend.pWorldActor
				: &pend.pInst->GetGraphicThingInstanceRef();
			if (!pWorld || (DWORD)pend.lodIndex >= pWorld->GetLODControllerCount())
				return false;
			CGrannyLODController* pLod = pWorld->GetLODControllerPointer((DWORD)pend.lodIndex);
			if (!pLod || !pLod->isModelInstance())
				return false;
			return pLod->GetModelInstance() == pend.pModelInst;
		};

		// A pack item that is NOT drawn here must go back to CS deform, otherwise
		// PreMark's SkipCS leaves it with no draw at all (invisible horse/rider).
		auto clearChunkSkipCS = [&](size_t from, size_t count)
		{
			for (size_t k = from; k < from + count && k < indices.size(); ++k)
				clearPendSkipCS(batch.items[indices[k]]);
		};

		if (sharedSinglePose && !pDonorComposite)
		{
			clearChunkSkipCS(0, indices.size());
			return;
		}

		size_t base = 0;
		while (base < indices.size())
		{
			// Allow live==1: leftover after SKINNED_INST_MAX chunk must still draw.
			const UINT chunk = (UINT)((indices.size() - base) < (size_t)maxInst
				? (indices.size() - base) : (size_t)maxInst);
			if (chunk < 1)
				break;

			s_worlds.clear();
			s_worlds.reserve(chunk);
			std::vector<DWORD> liveVIDs;
			std::vector<CGrannyModelInstance*> liveModels;
			liveVIDs.reserve(chunk);
			liveModels.reserve(chunk);
			// Fur comes from this batch only. Shared-pose donor is another skin of the same GR2.
			CGrannyModelInstance* pMtrlSrc = nullptr;
			const size_t paletteBase = s_frameBones.size();

			if (sharedSinglePose)
			{
				if (!pDonorComposite)
				{
					clearChunkSkipCS(base, chunk);
					base += chunk;
					continue;
				}
				if (paletteBase + (size_t)boneCount > (size_t)MOB_VS_INST_MAX_FRAME_BONES)
				{
					clearChunkSkipCS(base, chunk);
					base += chunk;
					continue;
				}
				// Direct into frame buffer — no s_bones staging copy.
				s_frameBones.resize(paletteBase + (size_t)boneCount, XMMatrixIdentity());
				Matrix* pSharedBones = s_frameBones.data() + paletteBase;
				{
					DWORD raceKey = 0;
#if defined(ENABLE_PC_RACE_GPU_POSE_SHARE) && ENABLE_PC_RACE_GPU_POSE_SHARE
					// Foot PART_MAIN packs: reuse race palette across costume GR2 batches.
					if (bPCBatch && !indices.empty())
					{
						const SPending& pend0 = batch.items[indices[base]];
						if (alivePend(pend0) && !pend0.pWorldActor
							&& pend0.lodIndex == (int)CRaceData::PART_MAIN
							&& !pend0.pInst->IsMountingHorse())
							raceKey = pend0.pInst->GetRace();
					}
					if (raceKey != 0)
					{
						if (SRacePoseCache* pCached = FindRacePoseCache(raceKey, boneCount))
						{
							memcpy(pSharedBones, pCached->bones.data(),
								sizeof(XMMATRIX) * (size_t)boneCount);
						}
						else
						{
							granny_world_pose* pDonorPose = pSharedDonor ? pSharedDonor->GetWorldPosePtr() : nullptr;
							const int donorBones = pDonorPose ? GrannyGetWorldPoseBoneCount(pDonorPose) : 0;
							const int copyN = (donorBones > 0 && donorBones < boneCount) ? donorBones : boneCount;
							if (copyN > 0)
								memcpy(pSharedBones, pDonorComposite, sizeof(XMMATRIX) * (size_t)copyN);
							StoreRacePoseCache(raceKey, boneCount, pSharedBones);
						}
						if (pSharedDonor)
							pSharedDonor->ClearBonePaletteDirty();
					}
					else
#endif
					{
						granny_world_pose* pDonorPose = pSharedDonor ? pSharedDonor->GetWorldPosePtr() : nullptr;
						const int donorBones = pDonorPose ? GrannyGetWorldPoseBoneCount(pDonorPose) : 0;
						const int copyN = (donorBones > 0 && donorBones < boneCount) ? donorBones : boneCount;
						if (copyN > 0)
							memcpy(pSharedBones, pDonorComposite, sizeof(XMMATRIX) * (size_t)copyN);
						if (pSharedDonor)
							pSharedDonor->ClearBonePaletteDirty();
					}
				}
				for (UINT u = 0; u < chunk; ++u)
				{
					const SPending& pend = batch.items[indices[base + u]];
					if (!alivePend(pend))
						continue;
					if (!lodMiMatches(pend))
					{
						clearPendSkipCS(pend);
						continue;
					}
					// Mount meshes: gate on horse deform (rider stride-freeze must not drop shared palette).
					CActorInstance& rkGate = pend.pWorldActor
						? *pend.pWorldActor
						: pend.pInst->GetGraphicThingInstanceRef();
					if (!rkGate.IsDeformUpdated())
					{
						if (pend.pInst->IsEnemy() && !pend.pInst->IsPC())
							MobVsInstLog("DEFORM_GATE vid=%u shared=1 mot=%s",
								pend.pInst->GetVirtualID(),
								MotTypeName(pend.pInst->GetGraphicThingInstanceRef().GetCurMotionType()));
						clearPendSkipCS(pend);
						continue;
					}
					s_worlds.push_back(resolveWorld(pend, true));
					liveVIDs.push_back(pend.pInst->GetVirtualID());
					liveModels.push_back(pend.pModelInst);
					if (!pMtrlSrc)
						pMtrlSrc = pend.pModelInst;
				}
			}
			else
			{
				for (UINT u = 0; u < chunk; ++u)
				{
					const SPending& pend = batch.items[indices[base + u]];
					if (!alivePend(pend))
						continue;
					if (!lodMiMatches(pend))
					{
						clearPendSkipCS(pend);
						continue;
					}
					CActorInstance& rkDeformActor = pend.pWorldActor
						? *pend.pWorldActor
						: pend.pInst->GetGraphicThingInstanceRef();
					if (!rkDeformActor.IsDeformUpdated())
					{
						if (pend.pInst->IsEnemy() && !pend.pInst->IsPC())
							MobVsInstLog("DEFORM_GATE vid=%u shared=0 mot=%s",
								pend.pInst->GetVirtualID(),
								MotTypeName(pend.pInst->GetGraphicThingInstanceRef().GetCurMotionType()));
						clearPendSkipCS(pend);
						continue;
					}
					CGrannyModelInstance* pBoneSrc = pend.pModelInst;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
					// Hair shares PART_MAIN bones (remapped VB). Weapon/sash keep own
					// attach pose — MAIN palette thrash → specular strobe/flicker.
					// Mount mesh keeps own skeleton (pWorldActor set — skip remap).
					if (bPCBatch && !pend.pWorldActor && pend.pInst
						&& pend.lodIndex != (int)CRaceData::PART_MAIN
#ifdef ENABLE_SASH_SYSTEM
						&& pend.lodIndex != (int)CRaceData::PART_SASH
#endif
						&& pend.lodIndex != (int)CRaceData::PART_WEAPON
						&& pend.lodIndex != (int)CRaceData::PART_WEAPON_LEFT
						)
					{
						CActorInstance& rkA = pend.pInst->GetGraphicThingInstanceRef();
						CGrannyLODController* pMainLod = rkA.GetLODControllerPointer((DWORD)CRaceData::PART_MAIN);
						if (pMainLod && pMainLod->isModelInstance() && pMainLod->GetModelInstance())
							pBoneSrc = pMainLod->GetModelInstance();
					}
#endif
					// Donor bones only when a shared-pose soft-opt is actually ON.
					// Sticky SkipSharedPose with stale/own pose → spike explode (horses/pets/mobs).
					// Hair/weapon/sash (no pWorldActor) must NEVER take mount/enemy donor bones.
					const bool bAllowSharedDonor =
						((pend.pWorldActor != nullptr) && (
#if defined(ENABLE_MOUNT_SHARED_POSE) && ENABLE_MOUNT_SHARED_POSE
						bPCBatch ||
#endif
#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM \
	&& defined(ENABLE_MOUNT_IDLE_POSE_BANK) && ENABLE_MOUNT_IDLE_POSE_BANK
						bPCBatch ||
#endif
						false))
						|| (!bPCBatch && (bLocaleMobShareFlush || bPerfMobShareFlush));
					if (pend.pModelInst && pend.pModelInst->IsSkipSharedPoseDeform())
					{
						if (!bAllowSharedDonor)
						{
							pend.pModelInst->SetSkipSharedPoseDeform(false);
							pend.pModelInst->SetSharedPoseDonor(nullptr);
						}
						else
						{
							// Walk donor chain with cycle guard (bad donor links → stack overflow).
							CGrannyModelInstance* pDonor = pend.pModelInst->GetSharedPoseDonor();
							for (int guard = 0; pDonor && guard < 4; ++guard)
							{
								if (pDonor->IsEmpty() || pDonor == pend.pModelInst)
									break;
								if (!pDonor->IsSkipSharedPoseDeform())
								{
									pBoneSrc = pDonor;
									break;
								}
								CGrannyModelInstance* pNext = pDonor->GetSharedPoseDonor();
								if (!pNext || pNext == pDonor)
								{
									pBoneSrc = pDonor;
									break;
								}
								pDonor = pNext;
							}
						}
					}
					granny_world_pose* pWorldPose = pBoneSrc ? pBoneSrc->GetWorldPosePtr() : nullptr;
					granny_matrix_4x4* pComposite = pWorldPose
						? GrannyGetWorldPoseComposite4x4Array(pWorldPose) : nullptr;
					if (!pComposite || !pBoneSrc)
					{
						clearPendSkipCS(pend);
						continue;
					}
					const int srcBones = GrannyGetWorldPoseBoneCount(pWorldPose);
					if (srcBones <= 0)
					{
						clearPendSkipCS(pend);
						continue;
					}
					// Incomplete skeleton + pad → spike on pets/mobs (weak GPUs). Solo CS.
					if (!bPCBatch && srcBones < boneCount)
					{
						clearPendSkipCS(pend);
						continue;
					}
					// Never memcpy past the live pose (mount vs rider skeleton mismatch).
					const int copyN = (srcBones < boneCount) ? srcBones : boneCount;

					// CRITICAL: same as mesh_skinned_vs + CS deform —
					// bones = Granny composites ONLY, instance world = actor matrix.
					const Matrix actorWorld = resolveWorld(pend, false);
					{
						XMFLOAT4X4 w;
						XMStoreFloat4x4(&w, actorWorld);
						const float ax = fabsf(w._41) + fabsf(w._42) + fabsf(w._43);
						if (!std::isfinite(ax) || ax > 1.0e7f)
						{
							MobVsInstLog("BAD_WORLD vid=%u skip VS_INST", pend.pInst->GetVirtualID());
							clearPendSkipCS(pend);
							continue;
						}
					}
					const size_t boneOff = s_frameBones.size();
					if (boneOff + (size_t)boneCount > (size_t)MOB_VS_INST_MAX_FRAME_BONES)
					{
						clearPendSkipCS(pend);
						continue;
					}
					s_frameBones.resize(boneOff + (size_t)boneCount, XMMatrixIdentity());
					bool bBonesCopied = false;
#if defined(ENABLE_VSINST_BONE_PALETTE_CACHE) && ENABLE_VSINST_BONE_PALETTE_CACHE
					// Foot WAIT only — mounted riders need live horse-seat composites
					// (cache + skipped MODE_HORSE SetMotion → standing/spike on saddle).
					if (bPCBatch && pend.pInst && pend.pInst->IsWaiting()
						&& !pend.pInst->IsMountingHorse()
						&& !pend.pWorldActor && pend.pModel
						&& pend.lodIndex == (int)CRaceData::PART_MAIN)
					{
						CVsInstBonePaletteCache::SKey ck;
						ck.modelPtr = reinterpret_cast<uintptr_t>(pend.pModel);
						ck.motionKey = (uint32_t)pend.pInst->GetGraphicThingInstanceRef().GetCurrentMotionKey();
						ck.vid = pend.pInst->GetVirtualID();
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
						float cycleLen = pend.pInst->GetGraphicThingInstanceRef().GetMotionDurationPublic(ck.motionKey);
						if (cycleLen < 0.05f)
							cycleLen = 1.0f;
						ck.quantum = CWaitCyclePoseAtlas::TimeToQuantum(
							pend.pInst->GetGraphicThingInstanceRef().GetLocalTime(), cycleLen);
#else
						ck.quantum = 0;
#endif
						if (CVsInstBonePaletteCache::Instance().TryGet(ck, (uint32_t)copyN,
							reinterpret_cast<float*>(s_frameBones.data() + boneOff)))
						{
							bBonesCopied = true;
						}
						else
						{
							memcpy(s_frameBones.data() + boneOff, pComposite, sizeof(XMMATRIX) * (size_t)copyN);
							CVsInstBonePaletteCache::Instance().Store(ck, (uint32_t)copyN,
								reinterpret_cast<const float*>(s_frameBones.data() + boneOff));
							bBonesCopied = true;
						}
					}
#endif
					if (!bBonesCopied)
					{
						if (!pComposite || copyN <= 0)
						{
							s_frameBones.resize(boneOff);
							clearPendSkipCS(pend);
							continue;
						}
						memcpy(s_frameBones.data() + boneOff, pComposite, sizeof(XMMATRIX) * (size_t)copyN);
						// Pad missing slots with root — Identity pulls weighted verts to
						// model origin → spike explode on horses/pets (collab GPUs).
						for (int bi = copyN; bi < boneCount; ++bi)
							s_frameBones[boneOff + (size_t)bi] = s_frameBones[boneOff];
					}

#ifdef AMERIA_PROBES_ON
					// Pet pack probe -> logs/pet_pack_probe.txt (first pet per batch, 2 s).
					// Bone 0 / mid bone vs actor world: tells whether a pack is drawn at the
					// wrong place (double world), collapsed (zero bones) or stale.
					if (!bPCBatch && pend.pInst && PlayerVsInst_IsPetLike(pend.pInst) && liveVIDs.empty())
					{
						static DWORD s_dwPetProbe = 0;
						static DWORD s_dwPetProbeBatchFrame = 0;
						const DWORD nowP = GetTickCount();
						if (nowP - s_dwPetProbe > 2000u || s_dwPetProbeBatchFrame == nowP)
						{
							if (nowP - s_dwPetProbe > 2000u)
								s_dwPetProbe = nowP;
							s_dwPetProbeBatchFrame = nowP;
							if (FILE* fp = fopen("logs/pet_pack_probe.txt", "a"))
							{
								XMFLOAT4X4 aw, b0f, bm;
								XMStoreFloat4x4(&aw, actorWorld);
								XMStoreFloat4x4(&b0f, s_frameBones[boneOff]);
								const int mid = boneCount / 2;
								XMStoreFloat4x4(&bm, s_frameBones[boneOff + (size_t)mid]);
								CActorInstance& rkPA = pend.pInst->GetGraphicThingInstanceRef();
								fprintf(fp, "t=%lu race=%u vid=%u items=%u bones=%d src=%d copy=%d spec=%d deformUpd=%d "
									"actorT=(%.0f %.0f %.0f) b0T=(%.1f %.1f %.1f) b0diag=(%.2f %.2f %.2f) bMidT=(%.1f %.1f %.1f) frameBones=%u\n",
									(unsigned long)nowP, (unsigned)pend.pInst->GetRace(), (unsigned)pend.pInst->GetVirtualID(),
									(unsigned)indices.size(), boneCount, srcBones, copyN,
									PlayerVsInst_AllowsSpecular(pend.pInst) ? 1 : 0,
									rkPA.IsDeformUpdated() ? 1 : 0,
									aw._41, aw._42, aw._43, b0f._41, b0f._42, b0f._43,
									b0f._11, b0f._22, b0f._33, bm._41, bm._42, bm._43,
									(unsigned)s_frameBones.size());
								fclose(fp);
							}
						}
					}
#endif
					{
						XMFLOAT4X4 b0;
						XMStoreFloat4x4(&b0, s_frameBones[boneOff]);
						const float bt = fabsf(b0._41) + fabsf(b0._42) + fabsf(b0._43);
						if (!std::isfinite(bt) || bt > 1.0e7f)
						{
							MobVsInstLog("BAD_BONE0 vid=%u skip VS_INST", pend.pInst->GetVirtualID());
							s_frameBones.resize(boneOff);
							clearPendSkipCS(pend);
							continue;
						}
					}

					s_worlds.push_back(actorWorld);
					liveVIDs.push_back(pend.pInst->GetVirtualID());
					liveModels.push_back(pend.pModelInst);
					if (pBoneSrc)
						pBoneSrc->ClearBonePaletteDirty();
					if (!pMtrlSrc)
						pMtrlSrc = pend.pModelInst;
				}
			}

			const UINT live = (UINT)liveVIDs.size();
			base += chunk;
			if (live < 1)
			{
				// Roll back speculative shared palette if no live instances.
				if (sharedSinglePose && s_frameBones.size() > paletteBase)
					s_frameBones.resize(paletteBase);
				continue;
			}

			const UINT boneUploadCount = sharedSinglePose
				? (UINT)boneCount
				: live * (UINT)boneCount;
			const UINT bonesPerPoseUpload = (UINT)boneCount;
			// Bones already appended into s_frameBones (zero-copy pack).
			if (s_frameBones.size() < paletteBase + (size_t)boneUploadCount)
			{
				s_frameBones.resize(paletteBase);
				clearChunkSkipCS(base - chunk, chunk);
				continue;
			}
			// Truncate any overshoot if live < chunk (per-instance path grows one-by-one).
			if (!sharedSinglePose && s_frameBones.size() > paletteBase + (size_t)boneUploadCount)
				s_frameBones.resize(paletteBase + (size_t)boneUploadCount);

			SPackedSkinnedDraw packed;
			packed.worlds = s_worlds;
			packed.bonesPerPose = bonesPerPoseUpload;
			packed.paletteBase = (UINT)paletteBase;
			packed.sharedSinglePose = sharedSinglePose;
			packed.bPCBatch = bPCBatch;
			packed.bSpecularAllowed = bPCBatch;
			if (!packed.bSpecularAllowed && !batch.items.empty() && batch.items[0].pInst)
				packed.bSpecularAllowed = PlayerVsInst_AllowsSpecular(batch.items[0].pInst);
			packed.pModel = batch.pModel;
			packed.pMtrlSrc = pMtrlSrc;
			// Linked hair: bind remapped local VB (same race batch → identical remap).
			// Never fall back to model shared VB for hair — wrong blend indices = glass.
			if (!liveModels.empty() && liveModels[0] && liveModels[0]->HasLocalSkinnedVertexBuffer())
				packed.pSkinnedVB = liveModels[0]->GetSkinnedD3DVertexBuffer();
#if defined(ENABLE_BATCH_PC_HAIR) && ENABLE_BATCH_PC_HAIR
			// Use batch.items[0] — base was already advanced (base += chunk) so
			// indices[base] is past this chunk / OOB → AV 0xFFFFFFFFFFFFFFFF.
			if (bPCBatch && !packed.pSkinnedVB
				&& !batch.items.empty()
				&& batch.items[0].lodIndex == (int)CRaceData::PART_HAIR)
			{
				s_frameBones.resize(paletteBase);
				clearChunkSkipCS(base - chunk, chunk);
				continue;
			}
#endif
			packed.liveVIDs = liveVIDs;
			packed.liveModels = liveModels;
			s_frameDraws.push_back(std::move(packed));
			m_dwLastBoneUploadCount += boneUploadCount;

			static DWORD s_dwLastDrawLog = 0;
			if (GetTickCount() - s_dwLastDrawLog > 1000)
			{
				MobVsInstLog("PACK live=%u bones=%u shared=%d pc=%d boneCount=%d base=%u",
					live, boneUploadCount, sharedSinglePose ? 1 : 0, bPCBatch ? 1 : 0, boneCount,
					(UINT)(s_frameBones.size() - boneUploadCount));
				s_dwLastDrawLog = GetTickCount();
			}

			for (DWORD vid : liveVIDs)
			{
				if (vid != 0)
					m_instancedVIDs.insert(vid);
			}
			for (CGrannyModelInstance* pMI : liveModels)
				m_instancedModelInsts.insert(pMI);
			// Pets: SkipCS only after pack OK (PreMark never marks pets).
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
			if (!bPCBatch && !liveModels.empty() && !batch.items.empty()
				&& batch.items[0].pInst && PlayerVsInst_IsPetLike(batch.items[0].pInst))
			{
				for (size_t li = 0; li < liveModels.size(); ++li)
				{
					CGrannyModelInstance* pMI = liveModels[li];
					if (!pMI)
						continue;
#ifdef ENABLE_MESH_DEFORM_CS
					pMI->SetSkipMeshDeformCS(true);
#endif
					s_petPackedNow.insert(pMI);
					m_skipDeformModelInsts.insert(pMI);
					if (li < liveVIDs.size() && liveVIDs[li] != 0)
						m_skipDeformCSVIDs.insert(liveVIDs[li]);
				}
			}
#endif
			m_dwLastInstanceCount += live;
			if (bPCBatch)
				m_dwLastPcInstanceCount += live;
			anyDrawn = true;
		}
	};

	// Idle first (1 palette), then movers with own palettes.
	// PC: mount GPU share + race PART_MAIN share (Motion live — no SkipSharedPoseDeform).
#ifndef MOUNT_GPU_POSE_SHARE_MIN
#define MOUNT_GPU_POSE_SHARE_MIN 2
#endif
#ifndef PC_RACE_GPU_POSE_SHARE_MIN
#define PC_RACE_GPU_POSE_SHARE_MIN 2
#endif
	unsigned idleShareMin = 2;
#if defined(ENABLE_MOUNT_GPU_POSE_SHARE) && ENABLE_MOUNT_GPU_POSE_SHARE
	idleShareMin = (unsigned)MOUNT_GPU_POSE_SHARE_MIN;
#endif
#if defined(ENABLE_PC_RACE_GPU_POSE_SHARE) && ENABLE_PC_RACE_GPU_POSE_SHARE
	if ((unsigned)PC_RACE_GPU_POSE_SHARE_MIN < idleShareMin)
		idleShareMin = (unsigned)PC_RACE_GPU_POSE_SHARE_MIN;
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (CPerfSystem::Instance().IsInitialized())
	{
		const uint32_t perfMin = CPerfSystem::Instance().GetMountPoseBankMin();
		if (perfMin > 0 && perfMin < idleShareMin)
			idleShareMin = (unsigned)perfMin;
	}
#endif
	const bool bPcGpuPoseShare =
#if (defined(ENABLE_MOUNT_GPU_POSE_SHARE) && ENABLE_MOUNT_GPU_POSE_SHARE) \
	|| (defined(ENABLE_MOUNT_IDLE_POSE_BANK) && ENABLE_MOUNT_IDLE_POSE_BANK) \
	|| (defined(ENABLE_PC_RACE_GPU_POSE_SHARE) && ENABLE_PC_RACE_GPU_POSE_SHARE)
		true;
#else
		false;
#endif
	// Must honor MOB_SHARED_POSE / Perf flags. Bare (!bPCBatch && idle>=2) shared one
	// palette across Fire Phoenix pets → spike-explode meshes in crowds.
	// Use PetLike — race 34001 is often TYPE_NPC (IsPet() false).
	bool bPetBatch = false;
	if (!bPCBatch && !batch.items.empty() && batch.items[0].pInst
		&& PlayerVsInst_IsPetLike(batch.items[0].pInst))
		bPetBatch = true;
	const bool bIdleShareOk =
		(!bPCBatch && !bPetBatch && (bLocaleMobShareFlush || bPerfMobShareFlush) && idleIdx.size() >= 2)
		|| (bPCBatch && bPcGpuPoseShare && idleIdx.size() >= (size_t)idleShareMin);
	if (bIdleShareOk && pDonorComposite)
		drawIndexList(idleIdx, true);
	else if (!idleIdx.empty())
	{
		moveIdx.insert(moveIdx.end(), idleIdx.begin(), idleIdx.end());
		idleIdx.clear();
	}

	if (!moveIdx.empty())
		drawIndexList(moveIdx, false);

	// Safety: anything Collect'd but not packed must not keep SkipMeshDeformCS
	// (otherwise Render uses garbage CS/GPU skin → exploded/transparent mesh).
	ClearUndrawnBatchSkipCS(batch);
	for (const SPending& pend : batch.items)
	{
		if (!pend.pModelInst || !pend.pInst)
			continue;
		if (WasModelInstanced(pend.pModelInst))
			continue;
		if (pend.pInst->IsEnemy() && !pend.pInst->IsPC())
			MobVsInstLog("SKIP_CLEAR vid=%u (batch undrawn)", pend.pInst->GetVirtualID());
	}

	if (anyDrawn)
	{
		++m_dwLastBatchCount;
		if (bPCBatch)
			++m_dwLastPcBatchCount;
	}
	return anyDrawn;
}

void CPlayerSkinnedInstancedRenderer::DrawPackedFrame()
{
	if (s_frameDraws.empty() || s_frameBones.empty())
	{
		ClearPackedSkinnedFrame();
		return;
	}

	if (!SHADERMANAGER.UploadSkinnedBonePalettes(s_frameBones.data(), (UINT)s_frameBones.size()))
	{
		MobVsInstLog("PACK_UPLOAD_FAIL bones=%u draws=%u",
			(UINT)s_frameBones.size(), (UINT)s_frameDraws.size());
		// Fail-safe: packed VIDs must not keep SkipCS — fall back to individual Render.
		for (const SPackedSkinnedDraw& packed : s_frameDraws)
		{
			for (DWORD vid : packed.liveVIDs)
				m_instancedVIDs.erase(vid);
			for (CGrannyModelInstance* pMI : packed.liveModels)
			{
				m_instancedModelInsts.erase(pMI);
#ifdef ENABLE_MESH_DEFORM_CS
				if (pMI)
				{
					pMI->SetSkipMeshDeformCS(false);
					pMI->SetSkipDeformMeshRender(false);
				}
#endif
			}
		}
		ClearPackedSkinnedFrame();
		return;
	}
	// Coalesced path: exactly one Map/Discard for the whole VS_INST frame.
	m_dwLastBoneMapCount = 1;

	SHADERMANAGER.BeginMeshSkinnedInst();
	// Pack draws inherit the GPU blend state of whatever ran before (occlusion /
	// RT / raw-context passes). A depth-only blend (write mask 0) left in the
	// context while the cache says "ALL" made non-specular packs (pets) write
	// depth only: invisible pet + the effect behind it cut by its depth.
	// Force a real blend-state rebind with full colour writes once per frame.
	SHADERMANAGER.SetPipelineState(PSTATE_RTWRITEMASK, D3D11_COLOR_WRITE_ENABLE_ALL);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SHADERMANAGER.CommitRenderState();

	for (const SPackedSkinnedDraw& packed : s_frameDraws)
	{
		if (!packed.pModel || packed.worlds.empty() || !packed.pMtrlSrc)
			continue;

		ID3D11Buffer* pVB = packed.pSkinnedVB
			? packed.pSkinnedVB
			: packed.pModel->GetSkinnedD3DVertexBuffer();
		ID3D11Buffer* pIB = packed.pModel->GetD3DIndexBuffer();
		auto clearPackedSkip = [&]()
		{
			// Must not keep WasInstanced / SkipCS or hair/face go glass (solo never draws).
			for (DWORD vid : packed.liveVIDs)
				m_instancedVIDs.erase(vid);
			for (CGrannyModelInstance* pMI : packed.liveModels)
			{
				m_instancedModelInsts.erase(pMI);
#ifdef ENABLE_MESH_DEFORM_CS
				if (pMI)
				{
					pMI->SetSkipMeshDeformCS(false);
					pMI->SetSkipDeformMeshRender(false);
					pMI->SetSkipRigidMeshRender(false);
				}
#endif
				m_skipDeformModelInsts.erase(pMI);
			}
		};
		if (!pVB || !pIB)
		{
			clearPackedSkip();
			continue;
		}

		const UINT live = (UINT)packed.worlds.size();
		if (!SHADERMANAGER.BindSkinnedInstanceDraw(
				packed.worlds.data(), live,
				packed.bonesPerPose, packed.paletteBase,
				packed.sharedSinglePose, !packed.bSpecularAllowed))
		{
			clearPackedSkip();
			continue;
		}

#ifdef ENABLE_DEBUG_OVERLAY
		CDebugOverlayDrawCategoryScope _drawCat(packed.bPCBatch ? OVERLAY_DRAW_CHARS_PC : OVERLAY_DRAW_CHARS_MOB);
#endif
		SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
		SHADERMANAGER.SetVertexBuffer(0, pVB, sizeof(TSkinnedVertex), 0);
		SHADERMANAGER.SetIndexBuffer(pIB, packed.pModel->GetIndexFormat(), 0);
		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &CGraphicBase::GetIdentityMatrix());

		if (packed.bSpecularAllowed)
		{
			// Mob Flush leaves ForceDiffuse sticky — clear for PC/NPC/pet/mount chrome
			// (DDS alpha = spec mask in mesh_skinned_ps).
			CGrannyMaterial::SetForceDiffuseOnly(false);
			SHADERMANAGER.SetMobForceDiffuseOnly(false);
			// Opaque: FX blend leftover + mesh-tex-alpha → glass horses/freza.
			SHADERMANAGER.SetMeshTextureAlphaEnabled(false);
			SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
			SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
			SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetParticleColor(0xFFFFFFFFu);
			SHADERMANAGER.CommitChanges();
			SHADERMANAGER.CommitRenderState();
		}
		else
		{
			// Same opaque baseline as the specular branch / solo RenderWithOneTexture.
			SHADERMANAGER.SetMeshTextureAlphaEnabled(false);
			SHADERMANAGER.SetPipelineState(PSTATE_RTWRITEMASK, D3D11_COLOR_WRITE_ENABLE_ALL);
			SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetParticleColor(0xFFFFFFFFu);
			SHADERMANAGER.CommitRenderState();
			CGrannyMaterial::SetForceDiffuseOnly(true);
			SHADERMANAGER.SetShaderResource(6, NULL);
			SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
			SHADERMANAGER.SetSpecularTune(0.0f, -1.0f);
			SHADERMANAGER.SetSpecularScrollOffset(0.0f, 0.0f);
			SHADERMANAGER.SetSpecularPower(0.0f);
			SHADERMANAGER.CommitChanges();
		}

		const DWORD drawsBefore = m_dwLastDrawCount;
		auto drawDeformList = [&](const CGrannyModel::TMeshNode* pNode, CGrannyMaterial::EType eMtrl)
		{
			while (pNode)
			{
				const CGrannyMesh* pMesh = pNode->pMesh;
				const int vtxMeshBasePos = pMesh->GetVertexBasePosition();
				const CGrannyMesh::TTriGroupNode* pTri = pMesh->GetTriGroupNodeList(eMtrl);
				while (pTri)
				{
					const DWORD mtrlIndex = pTri->mtrlIndex;
					const UINT startIdx = (UINT)pTri->idxPos;
					UINT endIdx = (UINT)(pTri->idxPos + pTri->triCount * 3);
					UINT faceSum = (UINT)pTri->triCount;
					const CGrannyMesh::TTriGroupNode* pNext = pTri->pNextTriGroupNode;
					while (pNext && (UINT)pNext->idxPos == endIdx && pNext->mtrlIndex == mtrlIndex)
					{
						endIdx = (UINT)(pNext->idxPos + pNext->triCount * 3);
						faceSum += (UINT)pNext->triCount;
						pNext = pNext->pNextTriGroupNode;
					}
					{
						CGrannyMaterial& rkMtrl = packed.pMtrlSrc->GetMaterialPaletteRef().GetMaterialRef(mtrlIndex);
						if (packed.bSpecularAllowed && rkMtrl.IsSpecularEnable())
						{
							// Clear the mob gate BEFORE Apply so the sphere bind is not skipped.
							CGrannyMaterial::SetForceDiffuseOnly(false);
							rkMtrl.ApplyRenderState();
							rkMtrl.BindSphereMap();
							SHADERMANAGER.LockPcMeshSpecular();
						}
						else
						{
							rkMtrl.ApplyRenderState();
							if (!packed.bSpecularAllowed)
							{
								SHADERMANAGER.SetShaderResource(6, NULL);
								SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
								SHADERMANAGER.SetSpecularTune(0.0f, -1.0f);
								SHADERMANAGER.SetSpecularPower(0.0f);
							}
						}
						if (packed.bSpecularAllowed)
						{
							// Re-assert every tri — Apply/Restore must not leave horse/hair glass.
							SHADERMANAGER.SetMeshTextureAlphaEnabled(false);
							SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
							SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
							SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
							SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
							SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
							if (rkMtrl.IsSpecularEnable() || eMtrl == CGrannyMaterial::TYPE_BLEND_PNT)
								SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
						}
						SHADERMANAGER.DrawIndexedInstanced(
							TOPOLOGY_TRIANGLELIST,
							faceSum * 3,
							live,
							startIdx,
							vtxMeshBasePos,
							0);
						rkMtrl.RestorePipelineState();
					}
					++m_dwLastDrawCount;
					pTri = pNext;
				}
				pNode = pNode->pNextMeshNode;
			}
		};

		drawDeformList(
			packed.pModel->GetMeshNodeList(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT),
			CGrannyMaterial::TYPE_DIFFUSE_PNT);
		drawDeformList(
			packed.pModel->GetMeshNodeList(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT),
			CGrannyMaterial::TYPE_BLEND_PNT);

		if (packed.bPCBatch)
			m_dwLastPcDrawCount += (m_dwLastDrawCount - drawsBefore);
	}

	// Pet/mob packs leave ForceDiffuse + b9 sticky. Solo PC sword/sash Render
	// that follows must see a clean chrome gate (collab GPUs strobed otherwise).
	CGrannyMaterial::SetForceDiffuseOnly(false);
	SHADERMANAGER.SetMobForceDiffuseOnly(false);
	SHADERMANAGER.LockPcMeshSpecular();

	ClearPackedSkinnedFrame();
}

void CPlayerSkinnedInstancedRenderer::Flush()
{
	if (!IsActive())
		return;
	// Warp/Select/Loading: never touch batch actor/model ptrs mid-teardown.
	if (CPythonNetworkStream::Instance().GetPhaseName() != "Game"
		|| CPythonNetworkStream::Instance().IsDensePackTeardownActive())
	{
		AbandonAllTracked();
		ClearPackedSkinnedFrame();
		return;
	}

	m_bDeformBatchesReady = false;
	ClearPackedSkinnedFrame();

	// Re-detect idle shared-pose donors after Collect (PreMark already set skip flags).
	m_dwLastSharedPoseCount = 0;
	m_sharedPoseDonors.clear();
	{
#ifndef MOB_SHARED_POSE_MIN
#define MOB_SHARED_POSE_MIN 8
#endif
		unsigned mobShareMinPrep = (unsigned)MOB_SHARED_POSE_MIN;
		bool bDoMobSharePrep = false;
#if defined(ENABLE_MOB_SHARED_POSE) && ENABLE_MOB_SHARED_POSE
		bDoMobSharePrep = true;
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		if (CPerfSystem::Instance().IsInitialized() && CPerfSystem::Instance().WantMobSharedPose())
		{
			bDoMobSharePrep = true;
			const uint32_t pm = CPerfSystem::Instance().GetMobSharedPoseMin();
			if (pm > 0)
				mobShareMinPrep = (unsigned)pm;
		}
#endif
		if (bDoMobSharePrep)
		{
			for (SBatch& batch : m_batches)
			{
				batch.bSharedPose = false;
				batch.pSharedPoseDonor = nullptr;
				if (batch.items.size() < (size_t)mobShareMinPrep)
					continue;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
				if (BatchContainsPC(batch))
					continue;
#endif
				CGrannyModelInstance* pDonor = nullptr;
				int idleCount = 0;
				for (const SPending& pend : batch.items)
				{
					if (!pend.pModelInst || !pend.pInst || !IsIdleForSharedPose(pend.pInst))
						continue;
					++idleCount;
					if (!pDonor && !pend.pModelInst->IsSkipSharedPoseDeform())
						pDonor = pend.pModelInst;
					else if (!pDonor)
						pDonor = pend.pModelInst;
				}
				if (!pDonor || idleCount < (int)mobShareMinPrep)
					continue;
				batch.bSharedPose = true;
				batch.pSharedPoseDonor = pDonor;
				m_sharedPoseDonors[batch.pModel] = pDonor;
				++m_dwLastSharedPoseCount;
			}
		}
		else
		{
			for (SBatch& batch : m_batches)
			{
				batch.bSharedPose = false;
				batch.pSharedPoseDonor = nullptr;
			}
		}
	}

	bool any = false;
	// Enemies/pets first, then PC/mount — PC hair/weapon/mount bones must not starve
	// giant packs (PACK_CAP → VS_INST↔solo flip = tremble).
	std::vector<size_t> flushOrder;
	flushOrder.reserve(m_batches.size());
	for (size_t i = 0; i < m_batches.size(); ++i)
	{
		if (!(m_batches[i].bHasPC || BatchContainsPC(m_batches[i])))
			flushOrder.push_back(i);
	}
	for (size_t i = 0; i < m_batches.size(); ++i)
	{
		if (m_batches[i].bHasPC || BatchContainsPC(m_batches[i]))
			flushOrder.push_back(i);
	}
	for (size_t bi : flushOrder)
	{
		SBatch& batch = m_batches[bi];
		const bool bPCBatch = batch.bHasPC || BatchContainsPC(batch);
#if !(defined(ENABLE_PC_VS_INST_SIZE1) && ENABLE_PC_VS_INST_SIZE1)
		// PC size==1: clear SkipCS and fall through to normal Render.
		if (batch.items.size() < 2 && bPCBatch)
		{
			ClearUndrawnBatchSkipCS(batch);
			continue;
		}
#endif
		if (FlushBatch(batch))
			any = true;
		else
		{
			// FlushBatch failed (BONE_HINT / VB / size1) — clear SkipCS for solo Render.
			// Also covers bPCBatch size>=2 early-fail (ClearUndrawn already ran inside).
			ClearUndrawnBatchSkipCS(batch);
		}
	}

	// One Map/Discard for all packed bone palettes, then DrawIndexedInstanced.
	if (!s_frameDraws.empty())
	{
		DrawPackedFrame();
		any = true;
	}

#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
	// Pets that skipped CS in PreMark but were NOT drawn by a pack this frame:
	// synchronous CS now (before the solo Render loop) — never a stale UAV.
	for (const auto& pr : s_petPreSkip)
	{
		CGrannyModelInstance* pMI = pr.second;
		if (!pMI || WasModelInstanced(pMI))
			continue;
		CInstanceBase* pLive = pr.first ? CPythonCharacterManager::Instance().GetInstancePtr(pr.first) : nullptr;
		if (!pLive)
			continue;
		CActorInstance& rkA = pLive->GetGraphicThingInstanceRef();
		bool bOwned = false;
		const DWORD lodN = rkA.GetLODControllerCount();
		for (DWORD li = 0; li < lodN && !bOwned; ++li)
		{
			CGrannyLODController* pLod = rkA.GetLODControllerPointer(li);
			bOwned = pLod && pLod->isModelInstance() && pLod->GetModelInstance() == pMI;
		}
		if (!bOwned || pMI->IsEmpty())
			continue;
#ifdef ENABLE_MESH_DEFORM_CS
		pMI->SetSkipMeshDeformCS(false);
		pMI->SetSkipDeformMeshRender(false);
		pMI->SetSkipRigidMeshRender(false);
		pMI->ForceDispatchMeshDeformCS();
#endif
		m_skipDeformModelInsts.erase(pMI);
	}
	s_petPreSkip.clear();
	// Next frame may skip CS only for pets that really drew from a pack now.
	s_petPackedPrev.clear();
	if (s_bPetSkipCsOn)
	{
		for (CGrannyModelInstance* pMI : s_petPackedNow)
		{
			if (pMI && WasModelInstanced(pMI))
				s_petPackedPrev.insert(pMI);
		}
	}
	s_petPackedNow.clear();
#endif
	// Leftover PreMark skips that never made it into a drawn instance.
	if (!m_skipDeformCSVIDs.empty())
	{
		std::vector<DWORD> leftover;
		leftover.reserve(m_skipDeformCSVIDs.size());
		for (DWORD vid : m_skipDeformCSVIDs)
		{
			if (m_instancedVIDs.find(vid) == m_instancedVIDs.end())
				leftover.push_back(vid);
		}
		for (DWORD vid : leftover)
		{
			// Clear SkipCS only via live VID — never raw MI* (warp UAF).
			auto clearActorSkips = [&](CActorInstance& rkA)
			{
				const DWORD lodN = rkA.GetLODControllerCount();
				for (DWORD li = 0; li < lodN; ++li)
				{
					CGrannyLODController* pLod = rkA.GetLODControllerPointer(li);
					if (!pLod || !pLod->isModelInstance())
						continue;
					CGrannyModelInstance* pMI = pLod->GetModelInstance();
					if (!pMI)
						continue;
#ifdef ENABLE_MESH_DEFORM_CS
					pMI->SetSkipMeshDeformCS(false);
					pMI->SetSkipDeformMeshRender(false);
					pMI->SetSkipRigidMeshRender(false);
#endif
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
					m_skipDeformModelInsts.erase(pMI);
					m_skipSharedPoseModelInsts.erase(pMI);
				}
			};
			if (CInstanceBase* pLive = CPythonCharacterManager::Instance().GetInstancePtr(vid))
			{
				clearActorSkips(pLive->GetGraphicThingInstanceRef());
				// Mount-only VS_INST marks rider VID — horse MI skips must clear too.
				if (CActorInstance* pHorse = pLive->GetHorseActorPtr())
					clearActorSkips(*pHorse);
			}
			m_skipDeformCSVIDs.erase(vid);
			MobVsInstLog("SKIP_LEFTOVER_VID vid=%u cleared after Flush", vid);
		}
		// Drop non-instanced tracking entries without dereferencing stale MI*.
		for (auto it = m_skipDeformModelInsts.begin(); it != m_skipDeformModelInsts.end(); )
		{
			if (*it && WasModelInstanced(*it))
				++it;
			else
				it = m_skipDeformModelInsts.erase(it);
		}
	}

	if (any)
	{
		SHADERMANAGER.End();
		SHADERMANAGER.SetVertexShaderResource(7, nullptr);
	}

	CVTFInstanceManager& vtf = CVTFInstanceManager::Instance();
	std::unordered_set<DWORD> seenVID;
	for (const SBatch& batch : m_batches)
	{
		CGrannyModelInstance* pDonor = nullptr;
		Matrix donorActorWorld = XMMatrixIdentity();
#if defined(ENABLE_MOB_SHARED_POSE) && ENABLE_MOB_SHARED_POSE
		const bool bShared = (batch.items.size() >= (size_t)MOB_SHARED_POSE_MIN);
#else
		const bool bShared = false;
#endif
		if (bShared)
		{
			auto it = m_sharedPoseDonors.find(batch.pModel);
			if (it != m_sharedPoseDonors.end())
				pDonor = it->second;
			if (pDonor)
			{
				for (const SPending& pend : batch.items)
				{
					if (pend.pModelInst == pDonor && pend.pInst)
					{
						donorActorWorld = pend.pInst->GetGraphicThingInstanceRef().GetMatrix();
						break;
					}
				}
			}
		}

		for (const SPending& pend : batch.items)
		{
			if (!pend.pInst || !WasInstanced(pend.pInst->GetVirtualID()))
				continue;
			const DWORD vid = pend.pInst->GetVirtualID();
			// Mount batch: rigid lives on horse actor (pWorldActor), not rider.
			CActorInstance& rkRigidActor = pend.pWorldActor
				? *pend.pWorldActor
				: pend.pInst->GetGraphicThingInstanceRef();
			const DWORD rigidKey = pend.pWorldActor
				? (vid ^ 0x4d4f554eu) // distinct from rider-only pass
				: vid;
			if (!seenVID.insert(rigidKey).second)
				continue;

#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			const bool bPC = pend.pInst->IsPC() && !pend.pInst->IsPoly();
			const bool bSkipAttach = bPC && !pend.pWorldActor
				&& pend.pInst->GetGraphicThingInstanceRef().GetSkipAttachParts();
			const bool bSkipHeavy = bPC && !pend.pWorldActor
				&& pend.pInst->GetGraphicThingInstanceRef().GetSkipCrowdHeavyParts();
#else
			const bool bPC = false;
			const bool bSkipAttach = false;
			const bool bSkipHeavy = false;
			(void)bPC;
			(void)bSkipAttach;
			(void)bSkipHeavy;
#endif
			// Enemies: no rigid VTF — ghost paws/poses under VS_INST deform body.
			if (!bPC && pend.pInst->IsEnemy() && !pend.pInst->IsStone())
				continue;

			bool anyRigid = false;
			const DWORD lodCount = rkRigidActor.GetLODControllerCount();
			const Matrix instWorld = rkRigidActor.GetMatrix();
			for (DWORD i = 0; i < lodCount; ++i)
			{
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
				if (!pend.pWorldActor && PcLodBlockedByCrowdLod((int)i, bSkipAttach, bSkipHeavy))
					continue;
				// Weapon/sash: the hybrid Render (PythonCharacterManager) always draws
				// them solo unless far-gear-culled. Deferring their rigid to VTF too
				// drew every sword/sash TWICE (mesh_vtf + mesh_vs, same tris) ->
				// z-fight = the sash/weapon strobe. Only VTF them when hybrid skips.
				if (bPC && !pend.pWorldActor
					&& ((int)i == (int)CRaceData::PART_WEAPON
						|| (int)i == (int)CRaceData::PART_WEAPON_LEFT
#ifdef ENABLE_SASH_SYSTEM
						|| (int)i == (int)CRaceData::PART_SASH
#endif
						))
				{
#ifndef PC_GEAR_LOD_DIST_NEAR
#define PC_GEAR_LOD_DIST_NEAR 450.0f
#endif
					CPythonCharacterManager& rkChrV = CPythonCharacterManager::Instance();
#if defined(ATH64_MOUNTED_SASH_BATCH) && ATH64_MOUNTED_SASH_BATCH
					// ATH64: hybrid never far-culls gear any more -> it always draws
					// weapon/sash rigid solo. VTF here too = double draw (z-fight).
					(void)rkChrV;
					continue;
#else
					const bool bFarGearCullV = (rkChrV.GetAliveCharacterCount() >= 200u)
						&& pend.pInst != rkChrV.GetMainInstancePtr()
						&& !pend.pInst->IsAlwaysRender()
						&& !pend.pInst->IsPoly()
						&& (pend.pInst->GetCachedDistanceToMain() >= PC_GEAR_LOD_DIST_NEAR);
					if (!bFarGearCullV)
						continue;
#endif
				}
#endif
				CGrannyLODController* pLod = rkRigidActor.GetLODControllerPointer(i);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI || pMI->IsEmpty() || !pMI->HasRigidMeshes())
					continue;
				// VS_INST draws DEFORM only — still VTF-defer RIGID on the same MI
				// (old WasModelInstanced continue left horse faces glass-holed).
				CGrannyModel* pModel = pMI->GetModel();
				if (!pModel)
					continue;

				bool ok = false;
				if (!bPC && !pend.pWorldActor && bShared && pDonor && IsIdleForSharedPose(pend.pInst))
					ok = vtf.DeferRigidModelInstanceByModelSharedPose(
						pModel, pMI, pDonor, instWorld, donorActorWorld);
				else
					ok = vtf.DeferRigidModelInstanceByModel(pModel, pMI);
				if (ok)
				{
					anyRigid = true;
					m_rigidDeferredModelInsts.insert(pMI);
				}
			}
			if (anyRigid)
			{
				m_rigidDeferredVIDs.insert(vid);
				++m_dwLastRigidDeferredCount;
			}
		}
	}
	if (vtf.HasDeferredRigidBatches())
		vtf.FlushDeferredRigidBatches();

	// Match InstanceBase::Render — clean clear after all enemy / rigid draws.
	if (CGrannyMaterial::IsForceDiffuseOnly())
	{
		CGrannyMaterial::SetForceDiffuseOnly(false);
		SHADERMANAGER.SetShaderResource(6, NULL);
		SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetSpecularTune(0.0f, 0.0f);
		SHADERMANAGER.SetSpecularScrollOffset(0.0f, 0.0f);
		SHADERMANAGER.SetSpecularPower(0.0f);
		SHADERMANAGER.CommitChanges();
	}
}

#endif // ENABLE_SKINNED_INSTANCED_MOBS
