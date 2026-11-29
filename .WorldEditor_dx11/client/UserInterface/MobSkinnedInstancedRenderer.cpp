#include "StdAfx.h"

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS

#include "MobSkinnedInstancedRenderer.h"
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
#include "../EterLib/Camera.h"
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
#ifndef MOB_SHARED_POSE_MIN
#define MOB_SHARED_POSE_MIN 8
#endif
// Per-frame VS_INST bone palette budget (matrices). Matches the GPU palette
// buffer's initial capacity (ShaderManager kMinBoneCapacity = 131072) so a
// 2000-wolf swarm (~76k bones) fits without the buffer growing.
#ifndef MOB_VS_INST_MAX_FRAME_BONES
#define MOB_VS_INST_MAX_FRAME_BONES 131072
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
		CGrannyModel* pModel = nullptr;
		CGrannyModelInstance* pMtrlSrc = nullptr;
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

	// PC VS_INST collect gate — same GR2 coalesce; sash batched when BATCH_PC_ACCE.
	bool PcLodKeepNormalRender(int lod)
	{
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
#endif
}

CMobSkinnedInstancedRenderer& CMobSkinnedInstancedRenderer::Instance()
{
	static CMobSkinnedInstancedRenderer inst;
	return inst;
}

CMobSkinnedInstancedRenderer::CMobSkinnedInstancedRenderer()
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
{
}

CMobSkinnedInstancedRenderer::~CMobSkinnedInstancedRenderer()
{
}

bool CMobSkinnedInstancedRenderer::IsActive() const
{
	return SHADERMANAGER.IsMeshSkinnedInstAvailable();
}

void CMobSkinnedInstancedRenderer::AbandonAllTracked()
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
}

void CMobSkinnedInstancedRenderer::ForgetInstance(CInstanceBase* pkInst)
{
	if (!pkInst)
		return;
	const DWORD vid = pkInst->GetVirtualID();
	if (vid)
	{
		m_instancedVIDs.erase(vid);
		m_skipDeformCSVIDs.erase(vid);
		m_rigidDeferredVIDs.erase(vid);
		m_vsInstBanUntilTick.erase(vid);
	}
	CActorInstance& rkA = pkInst->GetGraphicThingInstanceRef();
	const DWORD lodCount = rkA.GetLODControllerCount();
	for (DWORD i = 0; i < lodCount; ++i)
	{
		CGrannyLODController* pLod = rkA.GetLODControllerPointer(i);
		if (!pLod || !pLod->isModelInstance())
			continue;
		CGrannyModelInstance* pMI = pLod->GetModelInstance();
		if (!pMI)
			continue;
		// Pool reuse: sticky SkipCS → invisible mesh after warp/select.
#ifdef ENABLE_MESH_DEFORM_CS
		pMI->SetSkipMeshDeformCS(false);
		pMI->SetSkipDeformMeshRender(false);
		pMI->SetSkipRigidMeshRender(false);
#endif
		pMI->SetSkipSharedPoseDeform(false);
		pMI->SetSharedPoseDonor(nullptr);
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
	// Drop pending batch entries that point at this actor (mid-frame warp/delete).
	for (SBatch& batch : m_batches)
	{
		batch.items.erase(
			std::remove_if(batch.items.begin(), batch.items.end(),
				[pkInst](const SPending& p) { return p.pInst == pkInst; }),
			batch.items.end());
	}
}

void CMobSkinnedInstancedRenderer::ResetFrame()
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

void CMobSkinnedInstancedRenderer::PrepareFlushFromDeform()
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

bool CMobSkinnedInstancedRenderer::BatchContainsPC(const SBatch& batch)
{
	for (const SPending& pend : batch.items)
	{
		if (pend.pInst && pend.pInst->IsPC())
			return true;
	}
	return false;
}

bool CMobSkinnedInstancedRenderer::IsSkinnedInstModel(CGrannyModel* pModel)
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

std::uintptr_t CMobSkinnedInstancedRenderer::SkinKey(CGrannyModelInstance* pModelInst)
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

void CMobSkinnedInstancedRenderer::PreMarkSkipDeformCS()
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

	// Frame bone budget, decided BEFORE anything is marked SkipCS.
	// Old flow: every pack item got SkipCS here, then Flush dropped whole chunks
	// past MOB_VS_INST_MAX_FRAME_BONES (PACK_CAP) — those mobs had neither CS
	// deform nor a VS_INST draw that frame = invisible ("apar/dispar").
	// Now: items that would not fit the budget leave the pack (collect order kept —
	// a camera-distance sort here made packs reshuffle every camera move), so they
	// stay on the normal CS path.
	{
		auto batchBones = [](const SBatch& batch, bool bPCBatch) -> int
		{
			if (batch.items.empty())
				return MAX_BONES;
			CGrannyModelInstance* pMetaSrc = batch.items[0].pModelInst;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			if (bPCBatch && batch.items[0].pInst && !batch.items[0].pWorldActor)
			{
#ifdef ENABLE_SASH_SYSTEM
				if (batch.items[0].lodIndex != (int)CRaceData::PART_SASH)
#endif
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
				return MAX_BONES;
			granny_model_instance* pGrn = pMetaSrc->GetGrannyModelInstancePtr();
			granny_skeleton* pSkel = pGrn ? GrannyGetSourceSkeleton(pGrn) : nullptr;
			int n = (pSkel && pSkel->BoneCount > 0) ? pSkel->BoneCount : MAX_BONES;
			if (n > MAX_BONES)
				n = MAX_BONES;
			return n;
		};

		size_t budgetUsed = 0;
		const size_t budget = (size_t)MOB_VS_INST_MAX_FRAME_BONES;

		// Same order as Flush: enemy/pet packs first, then PC/mount packs.
		for (int pass = 0; pass < 2; ++pass)
		{
			for (SBatch& batch : m_batches)
			{
				if (batch.items.size() < 2 || !batch.pModel)
					continue;
				const bool bPCBatch = batch.bHasPC || BatchContainsPC(batch);
				if ((pass == 0) == bPCBatch)
					continue;

				const size_t bones = (size_t)batchBones(batch, bPCBatch);
				const size_t room = (budgetUsed < budget) ? (budget - budgetUsed) : 0;
				size_t fit = bones ? (room / bones) : batch.items.size();
				if (fit < batch.items.size())
				{
					MobVsInstLog("BUDGET trim items=%u fit=%u bones=%u used=%u",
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
		// Idle-only shared pose: followers SkipSharedPoseDeform; donor keeps Motion.
		// Movers stay on own bones (avoids mid-stride freeze / TextTail-only).
		// Pets NEVER share — mixed phoenix/wolf packs + wrong donor bones explode.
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
					if (pend.pInst->IsPet())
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
					if (pend.pInst->IsPet())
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

	// Mark SkipCS for VS_INST packs (>=2). Granny pose still runs; MeshDeform CS skipped.
	// Size-1 NEVER SkipCS — solo MeshDeform batch/CS keeps unique wolves visible.
	for (SBatch& batch : m_batches)
	{
		if (batch.items.empty() || !batch.pModel)
			continue;
		if (batch.items.size() < 2)
			continue;
#if !(defined(ENABLE_PC_VS_INST_SIZE1) && ENABLE_PC_VS_INST_SIZE1)
		const bool bPCBatch = batch.bHasPC || BatchContainsPC(batch);
		if (bPCBatch && batch.items.size() < 2)
			continue;
#endif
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
			const bool bPet = pend.pInst->IsPet() && !pend.pInst->IsPC() && !pend.pInst->IsStone();
#else
			const bool bPet = false;
#endif
			// Pets: never SkipCS (Phoenix spike when SoftLOD pose ≠ collected MI).
			if (!bEnemy && !bPC)
				continue;
			if (bPet)
				continue;
#ifdef ENABLE_MESH_DEFORM_CS
			pend.pModelInst->SetSkipMeshDeformCS(true);
			// VS_INST owns skin — keep MeshDeform batch off for this model.
			pend.pModelInst->SetMeshDeformBatchAllowed(false);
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

bool CMobSkinnedInstancedRenderer::ShouldSkipMeshDeformCS(DWORD dwVID) const
{
	return m_skipDeformCSVIDs.find(dwVID) != m_skipDeformCSVIDs.end();
}

bool CMobSkinnedInstancedRenderer::ShouldSkipMeshDeformCSForModel(CGrannyModelInstance* pModelInst) const
{
	if (!pModelInst)
		return false;
	return m_skipDeformModelInsts.find(pModelInst) != m_skipDeformModelInsts.end();
}

bool CMobSkinnedInstancedRenderer::WasModelInstanced(CGrannyModelInstance* pModelInst) const
{
	if (!pModelInst)
		return false;
	return m_instancedModelInsts.find(pModelInst) != m_instancedModelInsts.end();
}

bool CMobSkinnedInstancedRenderer::WasModelRigidDeferred(CGrannyModelInstance* pModelInst) const
{
	if (!pModelInst)
		return false;
	return m_rigidDeferredModelInsts.find(pModelInst) != m_rigidDeferredModelInsts.end();
}

bool CMobSkinnedInstancedRenderer::IsEligible(CInstanceBase* pkInst) const
{
	if (!IsActive() || !pkInst)
		return false;
	// Enemies only — PC/pet/mount → CPlayerSkinnedInstancedRenderer.
	if (!pkInst->IsEnemy() || pkInst->IsPC() || pkInst->IsStone())
		return false;
	return pkInst->IsEligibleForSkinnedInstancedRender() ? true : false;
}

namespace
{
	thread_local std::vector<CMobSkinnedInstancedRenderer::SCollectDigest>* g_mobGatherOut = nullptr;
}

bool CMobSkinnedInstancedRenderer::GatherCollectDigests(CInstanceBase* pkInst, std::vector<SCollectDigest>& out)
{
	g_mobGatherOut = &out;
	const bool ok = Collect(pkInst);
	g_mobGatherOut = nullptr;
	return ok;
}

void CMobSkinnedInstancedRenderer::CommitCollectDigests(const std::vector<SCollectDigest>& items)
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

bool CMobSkinnedInstancedRenderer::Collect(CInstanceBase* pkInst)
{
	if (!pkInst)
		return false;

	// PC/pet handled by CPlayerSkinnedInstancedRenderer.
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	if (pkInst->IsPC() && !pkInst->IsPoly())
		return false;
#endif
#if defined(ENABLE_SKINNED_INSTANCED_PETS) && ENABLE_SKINNED_INSTANCED_PETS
	// PetLike (Fire Phoenix 34001 TYPE_NPC) — Player path only, not enemy VS_INST.
	if (!pkInst->IsPC() && !pkInst->IsStone()
		&& (pkInst->IsPet()
#ifdef ENABLE_NEW_PET_SYSTEM
			|| pkInst->IsNewPet()
#endif
			|| (pkInst->GetRace() >= 34001u && pkInst->GetRace() <= 34099u)))
		return false;
#endif

#if !defined(ENABLE_SKINNED_INSTANCED_ENEMIES) || !ENABLE_SKINNED_INSTANCED_ENEMIES
	// Enemy VS_INST off — force CS deform path.
	if (pkInst->IsEnemy() && !pkInst->IsPC() && !pkInst->IsStone())
	{
		if (g_mobGatherOut)
			return false;
		CActorInstance& rkA = pkInst->GetGraphicThingInstanceRef();
		const DWORD lodCount = rkA.GetLODControllerCount();
		for (DWORD i = 0; i < lodCount; ++i)
		{
			CGrannyLODController* pLod = rkA.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
			pMI->SetSkipSharedPoseDeform(false);
#ifdef ENABLE_MESH_DEFORM_CS
			pMI->SetSkipMeshDeformCS(false);
#endif
			m_skipDeformModelInsts.erase(pMI);
			m_skipSharedPoseModelInsts.erase(pMI);
		}
		const DWORD vid = pkInst->GetVirtualID();
		if (vid)
			m_skipDeformCSVIDs.erase(vid);
		++m_dwLastRejectCount;

		static DWORD s_dwLastEnemyOffLog = 0;
		if (GetTickCount() - s_dwLastEnemyOffLog > 2000)
		{
			MobVsInstLog("ENEMY_OFF vid=%u race=%u mot=%s (forced CS path)",
				vid, pkInst->GetRace(),
				MotTypeName(rkA.GetCurMotionType()));
			s_dwLastEnemyOffLog = GetTickCount();
		}
		return false;
	}
#endif

	if (!IsEligible(pkInst))
	{
		// Gather path is MT — never touch shared counters/maps from workers.
		if (!g_mobGatherOut && pkInst && (pkInst->IsEnemy()
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			|| (pkInst->IsPC() && !pkInst->IsPoly())
#endif
			))
		{
			++m_dwLastRejectCount;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			if (pkInst->IsPC())
				++m_dwLastPcCollectFail;
#endif
		}
		return false;
	}

	CActorInstance& rkActor = pkInst->GetGraphicThingInstanceRef();
	const DWORD vid = pkInst->GetVirtualID();

	// /weak + many metins: VS_INST↔solo flip every SPAWN/DIE = flicker + shards.
	// Above alive cap, enemies stay on solo CS (stable). PC path unchanged.
	if (pkInst->IsEnemy() && !pkInst->IsPC() && !pkInst->IsStone())
	{
#ifndef MOB_VS_INST_ENEMY_ALIVE_CAP
#define MOB_VS_INST_ENEMY_ALIVE_CAP 320
#endif
		const unsigned alive = CPythonCharacterManager::Instance().GetAliveEntityCount();
		if (alive >= (unsigned)MOB_VS_INST_ENEMY_ALIVE_CAP)
		{
			if (g_mobGatherOut)
				return false;
			// Purge sticky SkipCS from prior VS_INST frames — solo CS must draw.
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
				pMI->SetSkipMeshDeformCS(false);
				pMI->SetMeshDeformBatchAllowed(false);
#endif
				m_skipDeformModelInsts.erase(pMI);
				m_skipSharedPoseModelInsts.erase(pMI);
			}
			if (vid)
				m_skipDeformCSVIDs.erase(vid);
			return false;
		}
	}

	// Do NOT clear SkipCS here — PreMark/Flush own it. Clearing mid-Collect caused
	// Deform to re-run MeshDeform CS on every instanced mob (double skin → hitch).

#ifndef MOB_VS_INST_SPAWN_GRACE_FRAMES
#define MOB_VS_INST_SPAWN_GRACE_FRAMES 2
#endif
	// Short grace only — old path re-armed the ban every frame while TYPE_EVENT
	// SPAWN stuck (LIGHT Update skipped Motion) → Collect never succeeded.
	// MT gather: skip unordered_map find/insert (not thread-safe) — spawn grace
	// is enforced on the serial Collect path / Commit side.
	const DWORD spawnGraceMs = (DWORD)MOB_VS_INST_SPAWN_GRACE_FRAMES * 16u;
	const DWORD nowTick = GetTickCount();
	if (!g_mobGatherOut && vid != 0)
	{
		const auto itBan = m_vsInstBanUntilTick.find(vid);
		if (itBan != m_vsInstBanUntilTick.end() && itBan->second > nowTick)
			return false;
	}
	if (rkActor.IsSpawnMotion())
	{
		if (!g_mobGatherOut && vid != 0 && m_vsInstBanUntilTick.find(vid) == m_vsInstBanUntilTick.end())
			m_vsInstBanUntilTick[vid] = nowTick + spawnGraceMs;
		return false;
	}

#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
	const bool bPC = (pkInst->IsPC() && !pkInst->IsPoly());
	const bool bMountedPC = bPC && (pkInst->IsMountingHorse() || pkInst->GetMountVnum() != 0);
	const bool bSkipAttach = bPC && rkActor.GetSkipAttachParts();
	const bool bSkipHeavy = bPC && rkActor.GetSkipCrowdHeavyParts();
#else
	const bool bPC = false;
	const bool bMountedPC = false;
	const bool bSkipAttach = false;
	const bool bSkipHeavy = false;
	(void)bSkipAttach;
	(void)bSkipHeavy;
#endif

	const bool riderPoseOk = rkActor.IsDeformUpdated();
	// On-foot / enemy / pet: need actor pose. Mounted: horse path gates on horse pose;
	// rider parts (when ALLOW_MOUNTED_PC) still need riderPoseOk.
	if (!bMountedPC && !riderPoseOk)
		return false;

	const int lodCount = (int)rkActor.GetLODControllerCount();
	bool any = false;

	const bool bCollectRiderLods =
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
		!bMountedPC || (
#if defined(MOB_VS_INST_ALLOW_MOUNTED_PC) && MOB_VS_INST_ALLOW_MOUNTED_PC
			true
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
#endif

			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(lod);
			if (!pLod || !pLod->isModelInstance())
				continue;
			// Enemy/stone: ALWAYS highest mesh LOD — SoftLOD mid + VS_INST = spike explode.
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
			if ((pkInst->IsEnemy() || pkInst->IsStone()) && !pkInst->IsPC())
			{
				if (!pLod->IsLockHighestMeshLOD())
					pLod->SetLockHighestMeshLOD(true);
			}
#endif
			CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
			if (!pModelInst || pModelInst->IsEmpty())
				continue;
			// SoftLOD budget lag: LockHighest set but current still mid → solo CS.
			if ((pkInst->IsEnemy() || pkInst->IsStone()) && !pkInst->IsPC())
			{
				CGrannyModelInstance* pHighest = pLod->GetHighestModelInstance();
				if (!pHighest || pHighest != pModelInst)
					continue;
			}
			CGrannyModel* pModel = pModelInst->GetModel();
			if (!IsSkinnedInstModel(pModel))
				continue;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			// Attach-bone donor MAIN stays solo (sash/weapon Select parity).
			if (bPC && lod == (int)CRaceData::PART_MAIN && pModelInst->IsAttachBoneDonor())
				continue;
#endif
#if defined(ENABLE_BATCH_PC_HAIR) && ENABLE_BATCH_PC_HAIR
			// Need remapped local VB (hair→MAIN); see Player Collect.
			if (bPC && lod == (int)CRaceData::PART_HAIR && !pModelInst->HasLocalSkinnedVertexBuffer())
				continue;
#endif

			// PC same-GR2 coalesce (SkinKey DDS noise split packs into size-1 draws).
			bool bPcModelKey = false;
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
			const std::uintptr_t skin = bPcModelKey ? 0 : SkinKey(pModelInst);
			if (g_mobGatherOut)
			{
				SCollectDigest dig{};
				dig.pModel = pModel;
				dig.skin = skin;
				dig.pInst = pkInst;
				dig.pModelInst = pModelInst;
				dig.lodIndex = lod;
				dig.pWorldActor = nullptr;
				dig.bHasPC = bPC;
				g_mobGatherOut->push_back(dig);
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
				// InstanceBase owns near/far mount LockHighest (no Collect force).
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
				if (g_mobGatherOut)
				{
					SCollectDigest dig{};
					dig.pModel = pModel;
					dig.skin = skin;
					dig.pInst = pkInst;
					dig.pModelInst = pModelInst;
					dig.lodIndex = lod;
					dig.pWorldActor = pHorse;
					dig.bHasPC = true;
					g_mobGatherOut->push_back(dig);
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
	if (bPC && !g_mobGatherOut)
	{
		if (any)
			++m_dwLastPcCollectOk;
		else
			++m_dwLastPcCollectFail;
	}
#endif
	return any;
}

bool CMobSkinnedInstancedRenderer::WasInstanced(DWORD dwVID) const
{
	return m_instancedVIDs.find(dwVID) != m_instancedVIDs.end();
}

bool CMobSkinnedInstancedRenderer::WasRigidDeferred(DWORD dwVID) const
{
	return m_rigidDeferredVIDs.find(dwVID) != m_rigidDeferredVIDs.end();
}

void CMobSkinnedInstancedRenderer::ClearUndrawnBatchSkipCS(SBatch& batch)
{
	for (const SPending& pend : batch.items)
	{
		if (!pend.pModelInst || !pend.pInst)
			continue;
		if (WasModelInstanced(pend.pModelInst))
			continue;
		const DWORD vid = pend.pInst->GetVirtualID();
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

bool CMobSkinnedInstancedRenderer::FlushBatch(SBatch& batch)
{
	if (!batch.pModel || batch.items.empty())
		return false;

	const bool bPCBatch = batch.bHasPC || BatchContainsPC(batch);
	// Size-1: never VS_INST — SkipCS without a pack → invisible mesh (TextTail stays).
#if !(defined(ENABLE_PC_VS_INST_SIZE1) && ENABLE_PC_VS_INST_SIZE1)
	if (batch.items.size() < 2)
	{
		ClearUndrawnBatchSkipCS(batch);
		return false;
	}
#else
	if (batch.items.size() < 2 && !bPCBatch)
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
	static std::vector<Matrix> s_bones;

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
	// Granny SkipSharedPose OFF always — frozen packs / TextTail-only. Idle GPU
	// palette share below (sharedSinglePose) keeps Motion live per mob.
	(void)bLocaleMobShareFlush;
	(void)bPerfMobShareFlush;
	(void)mobShareMinFlush;
	const bool bShared = false;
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
		// Hair/weapon share PART_MAIN skeleton — bone count from rider body.
		// Sash keeps own attach skeleton. Mount batches keep horse skeleton.
		if (bPCBatch && batch.items[0].pInst && !batch.items[0].pWorldActor)
		{
			const int lod0 = batch.items[0].lodIndex;
#ifdef ENABLE_SASH_SYSTEM
			if (lod0 == (int)CRaceData::PART_SASH && batch.items[0].pModelInst)
				pMetaSrc = batch.items[0].pModelInst;
			else
#endif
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
				const int hint = pMetaSrc->GetMaxBoneIndexHint();
				if (hint >= boneCount)
				{
					MobVsInstLog("BONE_HINT skip VS_INST hint=%d bones=%d", hint, boneCount);
					ClearUndrawnBatchSkipCS(batch);
					return false;
				}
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
		// Pack WAIT enemies with 1 GPU bone palette (FPS). OFF by default —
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
		Matrix world = pend.pWorldActor
			? pend.pWorldActor->GetMatrix()
			: pend.pInst->GetGraphicThingInstanceRef().GetMatrix();
		if (useSharedLocal && bHaveSharedMeshLocal)
			return XMMatrixMultiply(sharedMeshLocal, world);
		return world;
	};

	auto drawIndexList = [&](const std::vector<size_t>& indices, bool sharedSinglePose) -> void
	{
		if (indices.empty())
			return;
		if (sharedSinglePose && !pDonorComposite)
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

		size_t base = 0;
		while (base < indices.size())
		{
			// Allow live==1: leftover after SKINNED_INST_MAX chunk must still draw.
			const UINT chunk = (UINT)((indices.size() - base) < (size_t)maxInst
				? (indices.size() - base) : (size_t)maxInst);
			if (chunk < 1)
				break;

			s_worlds.clear();
			s_bones.clear();
			// Per-instance palettes are written straight into s_frameBones (no
			// s_bones staging + second full copy: ~2.4 KB x every instanced mob).
			const size_t frameBase = s_frameBones.size();
			if (s_frameBones.capacity() < 65536)
				s_frameBones.reserve(65536);
			std::vector<DWORD> liveVIDs;
			std::vector<CGrannyModelInstance*> liveModels;
			liveVIDs.reserve(chunk);
			liveModels.reserve(chunk);
			// Fur comes from this batch only. Shared-pose donor is another skin of the same GR2.
			CGrannyModelInstance* pMtrlSrc = nullptr;

			if (sharedSinglePose)
			{
				if (!pDonorComposite)
				{
					base += chunk;
					continue;
				}
				s_bones.assign((size_t)boneCount, XMMatrixIdentity());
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
							memcpy(s_bones.data(), pCached->bones.data(),
								sizeof(XMMATRIX) * (size_t)boneCount);
						}
						else
						{
							granny_world_pose* pDonorPose = pSharedDonor ? pSharedDonor->GetWorldPosePtr() : nullptr;
							const int donorBones = pDonorPose ? GrannyGetWorldPoseBoneCount(pDonorPose) : 0;
							const int copyN = (donorBones > 0 && donorBones < boneCount) ? donorBones : boneCount;
							if (copyN > 0)
								memcpy(s_bones.data(), pDonorComposite, sizeof(XMMATRIX) * (size_t)copyN);
							StoreRacePoseCache(raceKey, boneCount, s_bones.data());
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
							memcpy(s_bones.data(), pDonorComposite, sizeof(XMMATRIX) * (size_t)copyN);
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
					// Spawn frame: no Granny pose yet — leave to normal Render (avoids explode/flicker).
					if (!pend.pInst->GetGraphicThingInstanceRef().IsDeformUpdated())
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
					// Hair/weapon share PART_MAIN bones. Sash keeps own attach pose.
					// Mount mesh keeps own skeleton (pWorldActor set — skip remap).
					if (bPCBatch && !pend.pWorldActor && pend.pInst
						&& pend.lodIndex != (int)CRaceData::PART_MAIN
#ifdef ENABLE_SASH_SYSTEM
						&& pend.lodIndex != (int)CRaceData::PART_SASH
#endif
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
					// Validate bone 0 BEFORE copying (no rollback write).
					{
						const float* b0 = reinterpret_cast<const float*>(&pComposite[0]);
						const float bt = fabsf(b0[12]) + fabsf(b0[13]) + fabsf(b0[14]);
						if (!std::isfinite(bt) || bt > 1.0e7f)
						{
							MobVsInstLog("BAD_BONE0 vid=%u skip VS_INST", pend.pInst->GetVirtualID());
							// Not packed this frame: drop SkipCS so solo Render force-deforms
							// (was the only miss path that left the mob with no skin at all).
							clearPendSkipCS(pend);
							continue;
						}
					}
					const size_t boneOff = s_frameBones.size();
					// Copy live pose, identity-fill only the tail.
					s_frameBones.resize(boneOff + (size_t)boneCount);
					memcpy(s_frameBones.data() + boneOff, pComposite, sizeof(XMMATRIX) * (size_t)copyN);
					for (int bi = copyN; bi < boneCount; ++bi)
						s_frameBones[boneOff + (size_t)bi] = XMMatrixIdentity();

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
				s_frameBones.resize(frameBase);
				continue;
			}

			const UINT boneUploadCount = sharedSinglePose
				? (UINT)boneCount
				: live * (UINT)boneCount;
			const UINT bonesPerPoseUpload = (UINT)boneCount;
			const size_t stagedBones = sharedSinglePose
				? s_bones.size() : (s_frameBones.size() - frameBase);
			if (stagedBones < (size_t)boneUploadCount)
			{
				s_frameBones.resize(frameBase);
				continue;
			}

			// Hard cap: mega-swarm (~490k bones) Map/garbage → transparent shards.
			// Overflow stays UNMARKED → SkipCS cleared below → solo Render (correct mesh).
#ifndef MOB_VS_INST_MAX_FRAME_BONES
#define MOB_VS_INST_MAX_FRAME_BONES 65536
#endif
			if (frameBase + (size_t)boneUploadCount > (size_t)MOB_VS_INST_MAX_FRAME_BONES)
			{
				MobVsInstLog("PACK_CAP skip live=%u bones=%u frameBones=%u",
					live, boneUploadCount, (UINT)frameBase);
				s_frameBones.resize(frameBase);
				continue;
			}

			SPackedSkinnedDraw packed;
			packed.worlds.assign(s_worlds.begin(), s_worlds.end());
			packed.bonesPerPose = bonesPerPoseUpload;
			packed.paletteBase = (UINT)frameBase;
			packed.sharedSinglePose = sharedSinglePose;
			packed.bPCBatch = bPCBatch;
			packed.pModel = batch.pModel;
			packed.pMtrlSrc = pMtrlSrc;
			packed.liveVIDs = liveVIDs;
			packed.liveModels = liveModels;
			if (sharedSinglePose)
				s_frameBones.insert(s_frameBones.end(), s_bones.begin(), s_bones.begin() + (size_t)boneUploadCount);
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
	const bool bIdleShareOk =
		(!bPCBatch && (bLocaleMobShareFlush || bPerfMobShareFlush) && idleIdx.size() >= 2)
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

void CMobSkinnedInstancedRenderer::DrawPackedFrame()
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

		ID3D11Buffer* pVB = packed.pModel->GetSkinnedD3DVertexBuffer();
		ID3D11Buffer* pIB = packed.pModel->GetD3DIndexBuffer();
		if (!pVB || !pIB)
			continue;

		const UINT live = (UINT)packed.worlds.size();
		if (!SHADERMANAGER.BindSkinnedInstanceDraw(
				packed.worlds.data(), live,
				packed.bonesPerPose, packed.paletteBase,
				packed.sharedSinglePose, !packed.bPCBatch))
		{
			// Bind fail: must not keep WasInstanced / SkipCS or leftovers go invisible.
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
				m_skipDeformModelInsts.erase(pMI);
			}
			continue;
		}

#ifdef ENABLE_DEBUG_OVERLAY
		CDebugOverlayDrawCategoryScope _drawCat(packed.bPCBatch ? OVERLAY_DRAW_CHARS_PC : OVERLAY_DRAW_CHARS_MOB);
#endif
		SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
		SHADERMANAGER.SetVertexBuffer(0, pVB, sizeof(TSkinnedVertex), 0);
		SHADERMANAGER.SetIndexBuffer(pIB, packed.pModel->GetIndexFormat(), 0);
		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &CGraphicBase::GetIdentityMatrix());

		if (packed.bPCBatch)
		{
			if (CGrannyMaterial::IsForceDiffuseOnly())
			{
				CGrannyMaterial::SetForceDiffuseOnly(false);
				SHADERMANAGER.SetShaderResource(6, NULL);
				SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
				SHADERMANAGER.SetSpecularTune(0.0f, 0.0f);
				SHADERMANAGER.SetSpecularScrollOffset(0.0f, 0.0f);
				SHADERMANAGER.SetSpecularPower(0.0f);
			}
			SHADERMANAGER.CommitChanges();
		}
		else
		{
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
						rkMtrl.ApplyRenderState();
						if (!packed.bPCBatch)
						{
							SHADERMANAGER.SetShaderResource(6, NULL);
							SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
							SHADERMANAGER.SetSpecularTune(0.0f, -1.0f);
							SHADERMANAGER.SetSpecularPower(0.0f);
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

	ClearPackedSkinnedFrame();
}

void CMobSkinnedInstancedRenderer::Flush()
{
	if (!IsActive())
		return;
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
			if (CInstanceBase* pLive = CPythonCharacterManager::Instance().GetInstancePtr(vid))
			{
				CActorInstance& rkA = pLive->GetGraphicThingInstanceRef();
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
			}
			m_skipDeformCSVIDs.erase(vid);
			MobVsInstLog("SKIP_LEFTOVER_VID vid=%u cleared after Flush", vid);
		}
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
			if (!seenVID.insert(vid).second)
				continue;

			CActorInstance& rkActor = pend.pInst->GetGraphicThingInstanceRef();
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
			const bool bPC = pend.pInst->IsPC() && !pend.pInst->IsPoly();
			const bool bSkipAttach = bPC && rkActor.GetSkipAttachParts();
			const bool bSkipHeavy = bPC && rkActor.GetSkipCrowdHeavyParts();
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
			const DWORD lodCount = rkActor.GetLODControllerCount();
			const Matrix instWorld = rkActor.GetMatrix();
			for (DWORD i = 0; i < lodCount; ++i)
			{
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
				// Crowd LOD: do not VTF-draw parts soft/heavy gear LOD hides.
				if (PcLodBlockedByCrowdLod((int)i, bSkipAttach, bSkipHeavy))
					continue;
				// PART_HEAD rigid → VTF defer (was solo hybrid draws ×N faces).
#endif
				CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI || pMI->IsEmpty() || !pMI->HasRigidMeshes())
					continue;
				// Already drawn via VS_INST deform path — skip rigid defer for that model.
				if (WasModelInstanced(pMI))
					continue;
				CGrannyModel* pModel = pMI->GetModel();
				if (!pModel)
					continue;

				bool ok = false;
				// PC: always per-instance rigid matrices (no shared-pose).
				if (!bPC && bShared && pDonor && IsIdleForSharedPose(pend.pInst))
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
