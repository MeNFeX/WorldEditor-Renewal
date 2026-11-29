#include "StdAfx.h"
#include "../UserInterface/Locale_inc.h"

#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE

#include "../eterbase/Debug.h"
#include "ModelInstance.h"
#include "Model.h"
#include "GrannyApiLock.h"
#include <cstring>
#if defined(ATH64_POSE_BAKE) && ATH64_POSE_BAKE
#include <atomic>
#include <vector>
#include <unordered_map>
#include <algorithm>
#include <cmath>
#include <stdio.h>
#include "../EterBase/PerfBenchLog.h"
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#endif
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
#include "../PerformanceLib/WaitCyclePoseAtlas.h"
#endif

//////////////////////////////////////////////////////
class CGrannyLocalPoseGranny2
{
public:
	CGrannyLocalPoseGranny2()
		: m_pgrnLocalPose(NULL)
		, m_boneCount(0)
	{
	}

	~CGrannyLocalPoseGranny2()
	{
		if (m_pgrnLocalPose)
			GrannyFreeLocalPose(m_pgrnLocalPose);
	}

	granny_local_pose* Get(int boneCount)
	{
		if (m_pgrnLocalPose)
		{
			if (m_boneCount >= boneCount)
				return m_pgrnLocalPose;
			GrannyFreeLocalPose(m_pgrnLocalPose);
		}

		m_boneCount = boneCount;
		m_pgrnLocalPose = GrannyNewLocalPose(m_boneCount);
		return m_pgrnLocalPose;
	}

private:
	granny_local_pose* m_pgrnLocalPose;
	int m_boneCount;
};
//////////////////////////////////////////////////////

void CGrannyModelInstance::Update(DWORD dwAniFPS)
{
	if (!dwAniFPS)
		return;

	if (IsEmpty() || !m_pgrnModelInstance)
		return;

	DWORD dwFps = dwAniFPS;
	if (dwFps < 1u)
		dwFps = 1u;
	if (dwFps > (DWORD)ANIFPS_MAX)
		dwFps = (DWORD)ANIFPS_MAX;
	const DWORD c_dwCurUpdateFrame = (DWORD)(GetLocalTime() * (float)ANIFPS_MAX);
	DWORD ANIFPS_STEP = (DWORD)ANIFPS_MAX / dwFps;
	if (ANIFPS_STEP < 1u)
		ANIFPS_STEP = 1u;
	if (c_dwCurUpdateFrame > ANIFPS_STEP &&
		c_dwCurUpdateFrame / ANIFPS_STEP == m_dwOldUpdateFrame / ANIFPS_STEP)
		return;

	m_dwOldUpdateFrame = c_dwCurUpdateFrame;

#if defined(ATH64_GRANNY_CLOCK_NOLOCK) && ATH64_GRANNY_CLOCK_NOLOCK
	// Read-only scan of THIS model's control list (no other thread mutates it during
	// the transform phase). Only freeing touches shared Granny state -> lock only then.
	bool bAnyComplete = false;
	{
		granny_model_control_binding* const pEnd = GrannyModelControlsEnd(m_pgrnModelInstance);
		for (granny_model_control_binding* pB = GrannyModelControlsBegin(m_pgrnModelInstance);
			pB != pEnd; pB = GrannyModelControlsNext(pB))
		{
			granny_control* pCtl = GrannyGetControlFromBinding(pB);
			if (pCtl && GrannyControlIsComplete(pCtl))
			{
				bAnyComplete = true;
				break;
			}
		}
	}
	if (bAnyComplete)
	{
		CGrannyApiLock grannyLock;
		GrannyFreeCompletedModelControls(m_pgrnModelInstance);
	}
	GrannySetModelClock(m_pgrnModelInstance, GetLocalTime());
#else
	CGrannyApiLock grannyLock;
	GrannyFreeCompletedModelControls(m_pgrnModelInstance);
	GrannySetModelClock(m_pgrnModelInstance, GetLocalTime());
#endif
	MarkPoseDirty();
}

void CGrannyModelInstance::UpdateSkeleton(const Matrix* c_pWorldMatrix, float /*fLocalTime*/)
{
	UpdateWorldPose();
	UpdateWorldMatrices(c_pWorldMatrix);
}

bool CGrannyModelInstance::CanPreSampleWorldPose() const
{
	if (!m_pgrnModelInstance || !m_bPoseDirty || m_bSkipSharedPoseDeform)
		return false;
	// Shared-skeleton parts and bone-attached parts depend on another instance.
	if (m_ppkSkeletonInst && *m_ppkSkeletonInst != this)
		return false;
	if (mc_pParentInstance != NULL)
		return false;
#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
	if (m_bWaitAtlasHint)
		return false; // atlas path touches a shared cache
#endif
	return true;
}

void CGrannyModelInstance::PreSampleWorldPose()
{
	if (!CanPreSampleWorldPose())
		return;
	granny_world_pose* pWorldPose = __GetWorldPosePtr();
	if (!pWorldPose)
		return;
	granny_skeleton* pgrnSkeleton = GrannyGetSourceSkeleton(m_pgrnModelInstance);
	if (!pgrnSkeleton || pgrnSkeleton->BoneCount <= 0)
		return;

	// Per-thread scratch; same call UpdateWorldPose makes (no attach matrix).
#if defined(ATH64_POSE_BAKE) && ATH64_POSE_BAKE
	const int iBake = __PoseBakeTry(pWorldPose, pgrnSkeleton);
	if (iBake == 1)
	{
		m_bPoseDirty = false;
		m_bBonePaletteDirty = true;
		m_bPreSampleFreePending = false;
		return;
	}
#endif
	static thread_local CGrannyLocalPoseGranny2 s_PreLocalPose;
	granny_local_pose* pgrnLocalPose = s_PreLocalPose.Get(pgrnSkeleton->BoneCount);
	if (!pgrnLocalPose)
		return;
	GrannySampleModelAnimationsAccelerated(
		m_pgrnModelInstance,
		pgrnSkeleton->BoneCount,
		NULL,
		pgrnLocalPose,
		pWorldPose);
#if defined(ATH64_POSE_BAKE) && ATH64_POSE_BAKE
	if (iBake == 2)
		__PoseBakeVerify(pWorldPose);
#endif

	m_bPoseDirty = false;
	m_bBonePaletteDirty = true;
	// No deferred FreeCompletedModelControls: Update() already frees completed
	// controls under CGrannyApiLock right before every SetModelClock (the only
	// thing that dirties the pose), so the extra lock+free x every actor on the
	// main thread was redundant.
	m_bPreSampleFreePending = false;
}

DWORD CGrannyModelInstance::ms_dwAttachPreSampleFrame = 1;

bool CGrannyModelInstance::CanPreSampleAttachedPose() const
{
	if (!m_pgrnModelInstance || m_bSkipSharedPoseDeform || !mc_pParentInstance)
		return false;
	if (m_ppkSkeletonInst && *m_ppkSkeletonInst != this)
		return false; // shared-skeleton part: UpdateWorldPose never samples it
	if (!__GetWorldPosePtr())
		return false;
	// Sash (Spine2 ribbon, sphere chrome): keep the original main-thread sample.
	if (m_bSashMountPoseFix)
		return false;

	// Parent pose must already be final for this frame and never resampled on
	// main afterwards: clean, not a shared-pose follower, own skeleton, and if
	// it is itself attached, pre-sampled in an earlier wave of this frame.
	const CGrannyModelInstance* p = mc_pParentInstance;
	if (!p->m_pgrnModelInstance || p->m_bPoseDirty || p->m_bSkipSharedPoseDeform)
		return false;
	if (p->m_ppkSkeletonInst && *p->m_ppkSkeletonInst != p)
		return false;
	if (p->mc_pParentInstance && p->m_dwAttachPreSampleFrame != ms_dwAttachPreSampleFrame)
		return false;
	return true;
}

bool CGrannyModelInstance::PreSampleAttachedPose()
{
	if (!CanPreSampleAttachedPose())
		return false;
	granny_skeleton* pgrnSkeleton = GrannyGetSourceSkeleton(m_pgrnModelInstance);
	if (!pgrnSkeleton || pgrnSkeleton->BoneCount <= 0)
		return false;
	const float* pAttachBoneMatrix = mc_pParentInstance->GetBoneMatrixPointer(m_iParentBoneIndex);
	if (!pAttachBoneMatrix)
		return false; // main thread keeps its exact NULL-offset behaviour

	// Same soft mount seat ease as UpdateWorldPose (EaseZ is set in Transform,
	// which already ran this frame).
	alignas(16) Matrix matAttachEase;
	if (m_fAttachEaseZ != 0.0f)
	{
		memcpy(&matAttachEase, pAttachBoneMatrix, sizeof(Matrix));
		matAttachEase._43 += m_fAttachEaseZ;
		pAttachBoneMatrix = reinterpret_cast<const float*>(&matAttachEase);
	}

	static thread_local CGrannyLocalPoseGranny2 s_AttachLocalPose;
	granny_local_pose* pgrnLocalPose = s_AttachLocalPose.Get(pgrnSkeleton->BoneCount);
	if (!pgrnLocalPose)
		return false;
	GrannySampleModelAnimationsAccelerated(
		m_pgrnModelInstance,
		pgrnSkeleton->BoneCount,
		pAttachBoneMatrix,
		pgrnLocalPose,
		__GetWorldPosePtr());

	m_bPoseDirty = false;
	m_bBonePaletteDirty = true;
	// Main path frees completed controls right after sampling — keep that, on main.
	m_bPreSampleFreePending = true;
	m_dwAttachPreSampleFrame = ms_dwAttachPreSampleFrame;
	return true;
}

void CGrannyModelInstance::UpdateWorldPose()
{
	// Attached parts (hair/weapon) follow parent bones — always resample.
	if (m_ppkSkeletonInst)
		if (*m_ppkSkeletonInst != this)
			return;

	// Worker pre-sample skipped this (mutates control list) — do it on main.
	if (m_bPreSampleFreePending)
	{
		m_bPreSampleFreePending = false;
		if (m_pgrnModelInstance)
		{
			CGrannyApiLock grannyLock;
			GrannyFreeCompletedModelControls(m_pgrnModelInstance);
		}
	}

	const bool bAttached = (mc_pParentInstance != NULL);
	// Attached part already sampled on a worker against this frame's parent pose.
	// Consume once: a second Deform in the same frame resamples like before.
	if (bAttached && m_dwAttachPreSampleFrame == ms_dwAttachPreSampleFrame)
	{
		m_dwAttachPreSampleFrame = 0;
		return;
	}
	if (!m_bPoseDirty && !bAttached)
		return;

	if (!m_pgrnModelInstance)
		return;

#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
	// WAIT remotes: try quantized pose atlas before GrannySample (own clock, no donor).
	if (m_bWaitAtlasHint && !bAttached && m_fWaitAtlasCycleLen > 1.0e-4f && m_uWaitAtlasModelKey != 0)
	{
		granny_world_pose* pPose = __GetWorldPosePtr();
		granny_skeleton* pSkel = GrannyGetSourceSkeleton(m_pgrnModelInstance);
		if (pPose && pSkel && pSkel->BoneCount > 0)
		{
			const int boneCount = pSkel->BoneCount;
			granny_matrix_4x4* pWorldArr = GrannyGetWorldPose4x4Array(pPose);
			granny_matrix_4x4* pCompArr = GrannyGetWorldPoseComposite4x4Array(pPose);
			if (pWorldArr && pCompArr)
			{
				CWaitCyclePoseAtlas::SKey key;
				key.modelPtr = m_uWaitAtlasModelKey;
				key.motionKey = m_dwWaitAtlasMotionKey;
				key.flags = m_bWaitAtlasMount ? 1u : 0u;
				key.instancePtr = reinterpret_cast<uintptr_t>(this);
				const uint32_t quantum = CWaitCyclePoseAtlas::TimeToQuantum(GetLocalTime(), m_fWaitAtlasCycleLen);
				if (CWaitCyclePoseAtlas::Instance().TryGet(key, quantum, (uint32_t)boneCount,
					reinterpret_cast<float*>(pWorldArr), reinterpret_cast<float*>(pCompArr)))
				{
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
					if (CPerfSystem::Instance().IsInitialized())
						CPerfSystem::Instance().DeformMonitor().NoteAtlasHit();
#endif
					m_bPoseDirty = false;
					m_bBonePaletteDirty = true;
					return;
				}
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
				if (CPerfSystem::Instance().IsInitialized())
					CPerfSystem::Instance().DeformMonitor().NoteAtlasMiss();
#endif
			}
		}
	}
#endif

#if defined(ATH64_POSE_BAKE) && ATH64_POSE_BAKE
	int iBake = 0;
	if (!bAttached && m_pgrnModelInstance && __GetWorldPosePtr())
	{
		granny_skeleton* pBakeSkel = GrannyGetSourceSkeleton(m_pgrnModelInstance);
		iBake = __PoseBakeTry(__GetWorldPosePtr(), pBakeSkel);
		if (iBake == 1)
		{
			// Single looping control: nothing to free (FreeCompletedModelControls).
			m_bPoseDirty = false;
			m_bBonePaletteDirty = true;
			return;
		}
	}
#endif
	CGrannyApiLock grannyLock;
	static thread_local CGrannyLocalPoseGranny2 s_SharedLocalPose;

	granny_skeleton* pgrnSkeleton = GrannyGetSourceSkeleton(m_pgrnModelInstance);
	if (!pgrnSkeleton)
		return;

	granny_local_pose* pgrnLocalPose = s_SharedLocalPose.Get(pgrnSkeleton->BoneCount);
	const float* pAttachBoneMatrix =
		bAttached ? mc_pParentInstance->GetBoneMatrixPointer(m_iParentBoneIndex) : NULL;

	// Soft mount seat ease — per-instance scratch (never thread_local shared:
	// sash/weapon/MAIN would overwrite each other's Offset mid-Deform → jitter).
	alignas(16) Matrix matAttachEase;
	if (pAttachBoneMatrix && m_fAttachEaseZ != 0.0f)
	{
		memcpy(&matAttachEase, pAttachBoneMatrix, sizeof(Matrix));
		matAttachEase._43 += m_fAttachEaseZ;
		pAttachBoneMatrix = reinterpret_cast<const float*>(&matAttachEase);
	}

	if (!m_pgrnModelInstance || !__GetWorldPosePtr())
		return;

	GrannySampleModelAnimationsAccelerated(
		m_pgrnModelInstance,
		pgrnSkeleton->BoneCount,
		pAttachBoneMatrix,
		pgrnLocalPose,
		__GetWorldPosePtr());

#if defined(ATH64_POSE_BAKE) && ATH64_POSE_BAKE
	if (iBake == 2)
		__PoseBakeVerify(__GetWorldPosePtr());
#endif
	if (m_pgrnModelInstance)
		GrannyFreeCompletedModelControls(m_pgrnModelInstance);

	m_bPoseDirty = false;
	m_bBonePaletteDirty = true;

#if defined(ENABLE_WAIT_CYCLE_POSE_ATLAS) && ENABLE_WAIT_CYCLE_POSE_ATLAS
	if (m_bWaitAtlasHint && !bAttached && m_fWaitAtlasCycleLen > 1.0e-4f && m_uWaitAtlasModelKey != 0)
	{
		granny_world_pose* pPose = __GetWorldPosePtr();
		if (pPose && pgrnSkeleton->BoneCount > 0)
		{
			granny_matrix_4x4* pWorldArr = GrannyGetWorldPose4x4Array(pPose);
			granny_matrix_4x4* pCompArr = GrannyGetWorldPoseComposite4x4Array(pPose);
			if (pWorldArr && pCompArr)
			{
				CWaitCyclePoseAtlas::SKey key;
				key.modelPtr = m_uWaitAtlasModelKey;
				key.motionKey = m_dwWaitAtlasMotionKey;
				key.flags = m_bWaitAtlasMount ? 1u : 0u;
				key.instancePtr = reinterpret_cast<uintptr_t>(this);
				const uint32_t quantum = CWaitCyclePoseAtlas::TimeToQuantum(GetLocalTime(), m_fWaitAtlasCycleLen);
				CWaitCyclePoseAtlas::Instance().Store(key, quantum, (uint32_t)pgrnSkeleton->BoneCount,
					reinterpret_cast<const float*>(pWorldArr), reinterpret_cast<const float*>(pCompArr));
			}
		}
	}
#endif
}

void CGrannyModelInstance::UpdateWorldMatrices(const Matrix* c_pWorldMatrix)
{
	if (!m_meshMatrices)
		return;

	assert(m_pModel != NULL);

	int meshCount = m_pModel->GetMeshCount();

	granny_matrix_4x4* pgrnMatCompositeBuffer =
		GrannyGetWorldPoseComposite4x4Array(__GetWorldPosePtr());
	Matrix* boneMatrices = (Matrix*)pgrnMatCompositeBuffer;

	for (int i = 0; i < meshCount; ++i)
	{
		Matrix& rWorldMatrix = m_meshMatrices[i];
		const CGrannyMesh* pMesh = m_pModel->GetMeshPointer(i);

#if GrannyProductMinorVersion==4
		int* boneIndices = __GetMeshBoneIndices(i);
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
		const granny_int32x* boneIndices = __GetMeshBoneIndices(i);
#else
#error "unknown granny version"
#endif

		if (!GrannyMeshIsRigid(pMesh->GetGrannyMeshPointer()))
		{
			rWorldMatrix = *c_pWorldMatrix;
		}
		else
		{
#if GrannyProductMinorVersion==4
			int iBone = *boneIndices;
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
			const granny_int32x iBone = *boneIndices;
#else
#error "unknown granny version"
#endif
			MatrixMultiply(&rWorldMatrix, &boneMatrices[iBone], c_pWorldMatrix);
		}
	}

#ifdef _TEST
	TEST_matWorld = *c_pWorldMatrix;
#endif
}

void CGrannyModelInstance::Deform(const Matrix* c_pWorldMatrix)
{
	if (IsEmpty() || !m_pgrnModelInstance)
		return;

	// Crowd shared-pose: skip GrannySample + CS (VS_INST color uses donor bones).
	// Only refresh mesh world matrices from actor world — do NOT UpdateWorldPose here
	// (follower animation is desynced → frozen/squashed silhouettes). Shadow cast uploads
	// donor bones via GetSharedPoseDonor() in RenderWithoutTexture.
	if (m_bSkipSharedPoseDeform)
	{
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		if (CPerfSystem::Instance().IsInitialized())
			CPerfSystem::Instance().DeformMonitor().NoteSkipSharedPose();
#endif
		UpdateWorldMatrices(c_pWorldMatrix);
		return;
	}

	// No clean-pose early-out: Select Samples every frame. Skipping MAIN left
	// Spine2/hand stale while sash/weapon resampled → mesh+shadow flame (Gyazo).

#ifdef ENABLE_DEBUG_OVERLAY
	if (m_pModel)
		ms_iDeformVertexSum += static_cast<int>(m_pModel->GetDeformVertexCount());
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	if (m_pModel && CPerfSystem::Instance().IsInitialized())
	{
		const uint32_t vc = (uint32_t)m_pModel->GetDeformVertexCount();
		CPerfSystem::Instance().DeformMonitor().NoteFullDeform(vc);
#ifdef ENABLE_MESH_DEFORM_CS
		if (m_bSkipMeshDeformCS)
			CPerfSystem::Instance().DeformMonitor().NoteSkipCsPath();
#endif
	}
#endif

	UpdateWorldPose();
	UpdateWorldMatrices(c_pWorldMatrix);
	if (c_pWorldMatrix)
	{
		m_matLastDeformWorld = *c_pWorldMatrix;
		m_bLastDeformWorldValid = true;
	}

#ifdef ENABLE_MESH_DEFORM_CS
	// VS_INST PreMark SkipCS: don't mark pending — FlushDeferred would no-op ×N.
	if (m_bMeshDeformCSReady && !m_bSkipMeshDeformCS)
	{
		if (ms_bDeferMeshDeformCS)
			m_bMeshDeformCSPending = true;
		else
			__DispatchMeshDeformCS();
	}
#endif
}


#if defined(ATH64_POSE_BAKE) && ATH64_POSE_BAKE
// ============================================================================
// v117 pose bake (prototype, non-PC actors only: mobs / NPC / pets / mounts).
// For an instance that plays exactly ONE looping motion at full weight (no
// blend / ease in progress), its model-space world pose is a pure function of
// (model, animation, local clock). Each (model, animation) pair is sampled ONCE
// through Granny at 120 Hz into a table of bone world matrices; instances then
// lerp two neighbouring samples instead of running the B-spline sampler.
// Composites are rebuilt with Granny's own GrannyBuildWorldPoseComposites.
// Safety:
//  - a table is only used after a full validation pass: Granny is sampled at
//    every midpoint between two samples and compared with the lerp; if any bone
//    moves more than kBakeErrMax (translation + 60 x rotation-element error, in
//    model units ~ cm) the table is disabled for good (fallback = Granny);
//  - the first 8 uses of every table and then 1 of 64 are VERIFIED at runtime
//    (Granny sample kept, baked pose compared); a mismatch disables the table;
//  - any ineligible state (blend, second control, finite loop, attached part,
//    shared skeleton, different duration) -> normal Granny path.
// Tables are never freed while the game runs (dead ones are only unlinked), so
// no worker can read freed memory; total size is capped (kBakeBudgetBytes).
// ============================================================================
namespace
{
	constexpr float kBakeHz = 120.0f;
	constexpr float kBakeErrMax = 0.30f;
	constexpr float kBakeVerifyMax = 0.60f;
	constexpr float kBakeArm = 60.0f;
	constexpr size_t kBakeBudgetBytes = 96u * 1024u * 1024u;
	constexpr UINT kBakeMaxFrames = 120u * 30u; // motions up to 30 s

	enum EBakeState { BAKE_QUEUED = 0, BAKE_READY = 1, BAKE_BAD = 2, BAKE_DEAD = 3 };

	struct SPoseBakeTableImpl
	{
		CGrannyModel* model = nullptr;
		granny_animation* ani = nullptr;
		int bones = 0;
		float duration = 0.0f;
		UINT frames = 0;              // samples 0..frames-1, last one at t = duration
		std::vector<float> world;     // frames * bones * 16
		std::atomic<int> state;
		std::atomic<UINT> uses;
		// bake progress (main thread only)
		UINT nextSample = 0;
		UINT nextCheck = 0;
		float maxErr = 0.0f;
		granny_model_instance* scratch = nullptr;
		granny_control* scratchCtrl = nullptr;
		granny_world_pose* scratchPose = nullptr;
		granny_local_pose* scratchLocal = nullptr;
		SPoseBakeTableImpl() : state(BAKE_QUEUED), uses(0) {}
	};

	struct SBakeKey
	{
		const void* model;
		const void* ani;
		bool operator==(const SBakeKey& o) const { return model == o.model && ani == o.ani; }
	};
	struct SBakeKeyHash
	{
		size_t operator()(const SBakeKey& k) const
		{
			return std::hash<const void*>()(k.model) ^ (std::hash<const void*>()(k.ani) * 31u);
		}
	};

	SRWLOCK g_bakeLock = SRWLOCK_INIT;
	// Heap-allocated, never destroyed (instances may be cleared at static teardown).
	std::unordered_map<SBakeKey, SPoseBakeTableImpl*, SBakeKeyHash>& BakeMap()
	{
		static auto* p = new std::unordered_map<SBakeKey, SPoseBakeTableImpl*, SBakeKeyHash>();
		return *p;
	}
	std::vector<SPoseBakeTableImpl*>& BakeQueue()
	{
		static auto* p = new std::vector<SPoseBakeTableImpl*>();
		return *p;
	}
	size_t g_bakeBytes = 0;             // under g_bakeLock (exclusive)

	struct SBakeStats
	{
		std::atomic<UINT> hit, verify, verifyFail, notReady, ineligible, tablesReady, tablesBad, samples;
	};
	SBakeStats g_bakeStats;

	inline float BakeErr(const float* a, const float* b, int bones)
	{
		float e = 0.0f;
		for (int i = 0; i < bones; ++i, a += 16, b += 16)
		{
			float dt = 0.0f, dr = 0.0f;
			for (int k = 12; k < 15; ++k)
			{
				const float d = fabsf(a[k] - b[k]);
				if (d > dt) dt = d;
			}
			for (int k = 0; k < 11; ++k)
			{
				if (k == 3 || k == 7)
					continue;
				const float d = fabsf(a[k] - b[k]);
				if (d > dr) dr = d;
			}
			const float v = dt + kBakeArm * dr;
			if (v > e) e = v;
		}
		return e;
	}

	inline float BakeSampleTime(const SPoseBakeTableImpl& t, UINT i)
	{
		const float s = (float)i / kBakeHz;
		return s < t.duration ? s : t.duration;
	}

	// Lerp the table at local time `lt` into out (bones * 16 floats).
	inline void BakeEval(const SPoseBakeTableImpl& t, float lt, float* out)
	{
		float f = lt * kBakeHz;
		if (f < 0.0f) f = 0.0f;
		UINT i0 = (UINT)f;
		if (i0 >= t.frames - 1)
			i0 = t.frames - 2;
		const float t0 = BakeSampleTime(t, i0);
		const float t1 = BakeSampleTime(t, i0 + 1);
		float a = (t1 > t0) ? (lt - t0) / (t1 - t0) : 0.0f;
		if (a < 0.0f) a = 0.0f;
		if (a > 1.0f) a = 1.0f;
		const size_t stride = (size_t)t.bones * 16u;
		const float* p0 = t.world.data() + (size_t)i0 * stride;
		const float* p1 = p0 + stride;
		const float b = 1.0f - a;
		for (size_t k = 0; k < stride; ++k)
			out[k] = p0[k] * b + p1[k] * a;
	}

	void BakeFreeScratch(SPoseBakeTableImpl& t)
	{
		if (t.scratchCtrl) { GrannyFreeControl(t.scratchCtrl); t.scratchCtrl = nullptr; }
		if (t.scratch) { GrannyFreeModelInstance(t.scratch); t.scratch = nullptr; }
		if (t.scratchPose) { GrannyFreeWorldPose(t.scratchPose); t.scratchPose = nullptr; }
		if (t.scratchLocal) { GrannyFreeLocalPose(t.scratchLocal); t.scratchLocal = nullptr; }
	}

	void BakeKill(SPoseBakeTableImpl* t, int newState)
	{
		t->state.store(newState, std::memory_order_release);
		BakeFreeScratch(*t);
	}

	// One Granny sample of the scratch instance at local time `lt`.
	bool BakeSample(SPoseBakeTableImpl& t, float lt)
	{
		GrannySetModelClock(t.scratch, lt);
		GrannySampleModelAnimationsAccelerated(t.scratch, t.bones, NULL, t.scratchLocal, t.scratchPose);
		g_bakeStats.samples.fetch_add(1, std::memory_order_relaxed);
		return GrannyGetWorldPose4x4Array(t.scratchPose) != nullptr;
	}

	void BakeReport(char* out, size_t outSize, unsigned frames)
	{
		if (!out || outSize == 0)
		{
			g_bakeStats.hit = 0; g_bakeStats.verify = 0; g_bakeStats.notReady = 0;
			g_bakeStats.ineligible = 0; g_bakeStats.samples = 0;
			return;
		}
		if (frames == 0)
			frames = 1;
		const double fr = (double)frames;
		_snprintf(out, outSize,
			"posebake(per frame): hit=%.1f verify=%.2f granny_notready=%.1f granny_inelig=%.1f bakeSamples=%.1f | tables ready=%u bad=%u verifyFail=%u mem=%.1fMB",
			g_bakeStats.hit.load() / fr, g_bakeStats.verify.load() / fr,
			g_bakeStats.notReady.load() / fr, g_bakeStats.ineligible.load() / fr,
			g_bakeStats.samples.load() / fr,
			g_bakeStats.tablesReady.load(), g_bakeStats.tablesBad.load(), g_bakeStats.verifyFail.load(),
			(double)g_bakeBytes / (1024.0 * 1024.0));
		out[outSize - 1] = '\0';
		g_bakeStats.hit = 0; g_bakeStats.verify = 0; g_bakeStats.notReady = 0;
		g_bakeStats.ineligible = 0; g_bakeStats.samples = 0;
	}
	const bool g_bakeReportReg = (PerfBench_ExtraProvider4() = &BakeReport, true);
}

void PoseBake_ForgetModel(const void* pModel)
{
	AcquireSRWLockExclusive(&g_bakeLock);
	auto& m = BakeMap();
	for (auto it = m.begin(); it != m.end();)
	{
		if (it->first.model == pModel)
		{
			BakeKill(it->second, BAKE_DEAD);
			it = m.erase(it);
		}
		else
			++it;
	}
	auto& q = BakeQueue();
	q.erase(std::remove_if(q.begin(), q.end(), [](SPoseBakeTableImpl* t) { return t->state.load() == BAKE_DEAD; }), q.end());
	ReleaseSRWLockExclusive(&g_bakeLock);
}

void PoseBake_ForgetAnimation(const void* pAni)
{
	AcquireSRWLockExclusive(&g_bakeLock);
	auto& m = BakeMap();
	for (auto it = m.begin(); it != m.end();)
	{
		if (it->first.ani == pAni)
		{
			BakeKill(it->second, BAKE_DEAD);
			it = m.erase(it);
		}
		else
			++it;
	}
	auto& q = BakeQueue();
	q.erase(std::remove_if(q.begin(), q.end(), [](SPoseBakeTableImpl* t) { return t->state.load() == BAKE_DEAD; }), q.end());
	ReleaseSRWLockExclusive(&g_bakeLock);
}

// 0 = use Granny, 1 = baked pose written, 2 = use Granny then call __PoseBakeVerify.
int CGrannyModelInstance::__PoseBakeTry(granny_world_pose* pPose, granny_skeleton* pSkel)
{
	(void)g_bakeReportReg;
	if (!m_bPoseBakeAllowed || !m_pModel || !m_pgrnCtrl || !m_pgrnAni || !m_pgrnModelInstance || !pPose || !pSkel)
		return 0;
	if (m_ppkSkeletonInst && *m_ppkSkeletonInst != this)
		return 0;
	if (mc_pParentInstance != NULL)
		return 0;

	// Exactly one control, it is ours, looping forever, at full effective weight.
	granny_model_control_binding* b = GrannyModelControlsBegin(m_pgrnModelInstance);
	granny_model_control_binding* e = GrannyModelControlsEnd(m_pgrnModelInstance);
	if (b == e || GrannyModelControlsNext(b) != e)
	{
		g_bakeStats.ineligible.fetch_add(1, std::memory_order_relaxed);
		return 0;
	}
	granny_control* pCtrl = GrannyGetControlFromBinding(b);
	if (!pCtrl || pCtrl != m_pgrnCtrl || !GrannyControlIsActive(pCtrl)
		|| GrannyGetControlLoopCount(pCtrl) != 0
		|| GrannyGetControlEffectiveWeight(pCtrl) < 0.99999f)
	{
		g_bakeStats.ineligible.fetch_add(1, std::memory_order_relaxed);
		return 0;
	}

	SPoseBakeTableImpl* t = static_cast<SPoseBakeTableImpl*>(m_pPoseBakeTable);
	if (!t || m_pPoseBakeKeyModel != m_pModel || m_pPoseBakeKeyAni != m_pgrnAni || t->state.load(std::memory_order_acquire) == BAKE_DEAD)
	{
		const SBakeKey key = { m_pModel, m_pgrnAni };
		t = nullptr;
		AcquireSRWLockShared(&g_bakeLock);
		{
			auto& m = BakeMap();
			auto it = m.find(key);
			if (it != m.end())
				t = it->second;
		}
		ReleaseSRWLockShared(&g_bakeLock);
		if (!t)
		{
			const float dur = GrannyGetControlLocalDuration(pCtrl);
			const int bones = pSkel->BoneCount;
			const UINT frames = (UINT)ceilf(dur * kBakeHz) + 1u;
			const size_t bytes = (size_t)frames * (size_t)bones * 16u * sizeof(float);
			AcquireSRWLockExclusive(&g_bakeLock);
			auto& m = BakeMap();
			auto it = m.find(key);
			if (it != m.end())
				t = it->second;
			else
			{
				t = new SPoseBakeTableImpl();
				t->model = m_pModel;
				t->ani = m_pgrnAni;
				t->bones = bones;
				t->duration = dur;
				t->frames = frames;
				const bool okSize = dur > 1.0e-3f && bones > 0 && bones <= 512 && frames >= 2 && frames <= kBakeMaxFrames;
				if (!okSize || g_bakeBytes + bytes > kBakeBudgetBytes)
				{
					t->state.store(BAKE_BAD);
				}
				else
				{
					g_bakeBytes += bytes;
					BakeQueue().push_back(t);
				}
				m.emplace(key, t);
			}
			ReleaseSRWLockExclusive(&g_bakeLock);
		}
		m_pPoseBakeTable = t;
		m_pPoseBakeKeyModel = m_pModel;
		m_pPoseBakeKeyAni = m_pgrnAni;
	}

	const int st = t->state.load(std::memory_order_acquire);
	if (st != BAKE_READY)
	{
		if (st == BAKE_QUEUED)
			g_bakeStats.notReady.fetch_add(1, std::memory_order_relaxed);
		else
			g_bakeStats.ineligible.fetch_add(1, std::memory_order_relaxed);
		return 0;
	}
	if (t->bones != pSkel->BoneCount || GrannyGetWorldPoseBoneCount(pPose) < t->bones)
		return 0;
	const float dur = GrannyGetControlLocalDuration(pCtrl);
	if (fabsf(dur - t->duration) > 1.0e-4f)
		return 0;
	float lt = fmodf(GrannyGetControlRawLocalClock(pCtrl), dur);
	if (lt < 0.0f)
		lt += dur;
	m_fPoseBakeLocalTime = lt;

	const UINT n = t->uses.fetch_add(1, std::memory_order_relaxed);
	if (n < 8u || (n & 63u) == 0u)
		return 2;

	granny_matrix_4x4* pWorld = GrannyGetWorldPose4x4Array(pPose);
	if (!pWorld)
		return 0;
	BakeEval(*t, lt, reinterpret_cast<float*>(pWorld));
	GrannyBuildWorldPoseComposites(pSkel, 0, t->bones, pPose);
	g_bakeStats.hit.fetch_add(1, std::memory_order_relaxed);
	return 1;
}

// Granny already wrote the exact pose: compare with the table at the same time.
void CGrannyModelInstance::__PoseBakeVerify(granny_world_pose* pPose)
{
	SPoseBakeTableImpl* t = static_cast<SPoseBakeTableImpl*>(m_pPoseBakeTable);
	if (!t || !pPose || t->state.load(std::memory_order_acquire) != BAKE_READY)
		return;
	const granny_matrix_4x4* pWorld = GrannyGetWorldPose4x4Array(pPose);
	if (!pWorld)
		return;
	static thread_local std::vector<float> s_tmp;
	s_tmp.resize((size_t)t->bones * 16u);
	BakeEval(*t, m_fPoseBakeLocalTime, s_tmp.data());
	g_bakeStats.verify.fetch_add(1, std::memory_order_relaxed);
	const float err = BakeErr(s_tmp.data(), reinterpret_cast<const float*>(pWorld), t->bones);
	if (err > kBakeVerifyMax)
	{
		int expected = BAKE_READY;
		if (t->state.compare_exchange_strong(expected, BAKE_BAD))
		{
			g_bakeStats.verifyFail.fetch_add(1, std::memory_order_relaxed);
			g_bakeStats.tablesBad.fetch_add(1, std::memory_order_relaxed);
			if (g_bakeStats.tablesReady.load() > 0)
				g_bakeStats.tablesReady.fetch_sub(1, std::memory_order_relaxed);
		}
	}
}

// Main thread, once per frame BEFORE the parallel pre-sample: bake / validate
// queued tables within a small time budget (no hitch; Granny cost spread out).
void CGrannyModelInstance::PoseBakeServiceFrame()
{
	LARGE_INTEGER f, t0, now;
	QueryPerformanceFrequency(&f);
	QueryPerformanceCounter(&t0);
	const LONGLONG budget = f.QuadPart / 2500; // 0.4 ms

	for (;;)
	{
		SPoseBakeTableImpl* t = nullptr;
		AcquireSRWLockShared(&g_bakeLock);
		if (!BakeQueue().empty())
			t = BakeQueue().front();
		ReleaseSRWLockShared(&g_bakeLock);
		if (!t)
			return;

		CGrannyApiLock grannyLock;
		bool bDone = false;
		if (!t->scratch)
		{
			granny_model* pgrnModel = t->model ? t->model->GetGrannyModelPointer() : nullptr;
			t->scratch = pgrnModel ? GrannyInstantiateModel(pgrnModel) : nullptr;
			if (t->scratch)
			{
				granny_skeleton* pSk = GrannyGetSourceSkeleton(t->scratch);
				if (!pSk || pSk->BoneCount != t->bones)
				{
					BakeKill(t, BAKE_BAD);
					bDone = true;
				}
				else
				{
					t->scratchCtrl = GrannyPlayControlledAnimation(0.0f, t->ani, t->scratch);
					t->scratchPose = GrannyNewWorldPose(t->bones);
					t->scratchLocal = GrannyNewLocalPose(t->bones);
					if (!t->scratchCtrl || !t->scratchPose || !t->scratchLocal)
					{
						BakeKill(t, BAKE_BAD);
						bDone = true;
					}
					else
					{
						GrannySetControlLoopCount(t->scratchCtrl, 0);
						GrannySetControlSpeed(t->scratchCtrl, 1.0f);
						GrannySetControlEaseIn(t->scratchCtrl, false);
						GrannySetControlEaseOut(t->scratchCtrl, false);
						if (fabsf(GrannyGetControlLocalDuration(t->scratchCtrl) - t->duration) > 1.0e-4f)
						{
							BakeKill(t, BAKE_BAD);
							bDone = true;
						}
						else
						{
							t->world.resize((size_t)t->frames * (size_t)t->bones * 16u);
						}
					}
				}
			}
			else
			{
				BakeKill(t, BAKE_BAD);
				bDone = true;
			}
		}

		const size_t stride = (size_t)t->bones * 16u;
		while (!bDone)
		{
			if (t->nextSample < t->frames)
			{
				// Phase 1: the 120 Hz samples (last one at t = duration).
				if (!BakeSample(*t, BakeSampleTime(*t, t->nextSample)))
				{
					BakeKill(t, BAKE_BAD);
					bDone = true;
					break;
				}
				memcpy(t->world.data() + (size_t)t->nextSample * stride,
					GrannyGetWorldPose4x4Array(t->scratchPose), stride * sizeof(float));
				++t->nextSample;
			}
			else if (t->nextCheck < t->frames - 1)
			{
				// Phase 2: Granny at every midpoint vs. the lerp the runtime will use.
				const float a = BakeSampleTime(*t, t->nextCheck);
				const float b = BakeSampleTime(*t, t->nextCheck + 1);
				const float mid = 0.5f * (a + b);
				if (!BakeSample(*t, mid))
				{
					BakeKill(t, BAKE_BAD);
					bDone = true;
					break;
				}
				static std::vector<float> s_eval;
				s_eval.resize(stride);
				BakeEval(*t, mid, s_eval.data());
				const float err = BakeErr(s_eval.data(),
					reinterpret_cast<const float*>(GrannyGetWorldPose4x4Array(t->scratchPose)), t->bones);
				if (err > t->maxErr)
					t->maxErr = err;
				if (err > kBakeErrMax)
				{
					BakeKill(t, BAKE_BAD);
					g_bakeStats.tablesBad.fetch_add(1, std::memory_order_relaxed);
					bDone = true;
					break;
				}
				// Composites: our rebuild must equal Granny's own (checked once).
				if (t->nextCheck == 0)
				{
					static std::vector<float> s_comp;
					const float* pGrannyComp = reinterpret_cast<const float*>(GrannyGetWorldPoseComposite4x4Array(t->scratchPose));
					s_comp.assign(pGrannyComp, pGrannyComp + stride);
					GrannyBuildWorldPoseComposites(GrannyGetSourceSkeleton(t->scratch), 0, t->bones, t->scratchPose);
					const float* pRe = reinterpret_cast<const float*>(GrannyGetWorldPoseComposite4x4Array(t->scratchPose));
					float cmax = 0.0f;
					for (size_t k = 0; k < stride; ++k)
					{
						const float d = fabsf(pRe[k] - s_comp[k]);
						if (d > cmax) cmax = d;
					}
					if (cmax > 1.0e-3f)
					{
						BakeKill(t, BAKE_BAD);
						g_bakeStats.tablesBad.fetch_add(1, std::memory_order_relaxed);
						bDone = true;
						break;
					}
				}
				++t->nextCheck;
			}
			else
			{
				BakeFreeScratch(*t);
				t->state.store(BAKE_READY, std::memory_order_release);
				g_bakeStats.tablesReady.fetch_add(1, std::memory_order_relaxed);
				bDone = true;
				break;
			}
			QueryPerformanceCounter(&now);
			if (now.QuadPart - t0.QuadPart > budget)
				return; // continue next frame
		}

		AcquireSRWLockExclusive(&g_bakeLock);
		auto& q = BakeQueue();
		auto it = std::find(q.begin(), q.end(), t);
		if (it != q.end())
			q.erase(it);
		ReleaseSRWLockExclusive(&g_bakeLock);

		QueryPerformanceCounter(&now);
		if (now.QuadPart - t0.QuadPart > budget)
			return;
	}
}
#endif

#endif // ENABLE_GRANNY2_RUNTIME_REWRITE
