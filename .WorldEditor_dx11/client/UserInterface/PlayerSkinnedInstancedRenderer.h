#pragma once

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS

#include <cstdint>
#include <unordered_set>
#include <unordered_map>
#include <vector>

class CInstanceBase;
class CActorInstance;
class CGrannyModel;
class CGrannyModelInstance;

// PC / pet / mount VS_INST path (separate from CMobSkinnedInstancedRenderer).
// PART_MAIN + hair/weapon; idle race GPU pose-share; WAIT mount GPU palette.
// Enemies stay on CMobSkinnedInstancedRenderer.
class CPlayerSkinnedInstancedRenderer
{
public:
	static CPlayerSkinnedInstancedRenderer& Instance();

	bool IsActive() const;
	void ResetFrame();
	// Warp / DeleteAllInstances: drop all tracked model/actor pointers WITHOUT
	// touching them (objects may already be freed or about to be).
	void AbandonAllTracked();
	// Single-actor delete: erase this instance's model pointers while still valid.
	void ForgetInstance(CInstanceBase* pkInst);
	// Brief Collect ban (dismount settle) — solo CS until attach/world stabilizes.
	void BanVsInstFor(DWORD dwVID, DWORD dwMs);
	// Call before CharacterManager::Deform — marks CS skip + shared-pose non-donors.
	// Keeps m_batches for Flush (avoids a second full Collect in Render).
	void PreMarkSkipDeformCS();
	// True after Deform Collect+PreMark when batches were kept for this frame's Flush.
	bool HasDeformBatches() const { return m_bDeformBatchesReady && !m_batches.empty(); }
	// Clear draw-result sets only — keep deform-time batches for Flush.
	void PrepareFlushFromDeform();
	bool ShouldSkipMeshDeformCS(DWORD dwVID) const;
	bool ShouldSkipMeshDeformCSForModel(CGrannyModelInstance* pModelInst) const;
	bool WasModelInstanced(CGrannyModelInstance* pModelInst) const;
	bool WasModelRigidDeferred(CGrannyModelInstance* pModelInst) const;

	bool IsEligible(CInstanceBase* pkInst) const;
	bool Collect(CInstanceBase* pkInst);

	// Granny/D3D-free Collect digests for MT prep (Phase 2).
	struct SCollectDigest
	{
		CGrannyModel* pModel;
		std::uintptr_t skin;
		CInstanceBase* pInst;
		CGrannyModelInstance* pModelInst;
		int lodIndex;
		CActorInstance* pWorldActor;
		bool bHasPC;
	};
	bool GatherCollectDigests(CInstanceBase* pkInst, std::vector<SCollectDigest>& out);
	void CommitCollectDigests(const std::vector<SCollectDigest>& items);

	void Flush();
	bool WasInstanced(DWORD dwVID) const;
	bool WasRigidDeferred(DWORD dwVID) const;

#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	void MarkCollectDirty(DWORD dwVID);
	void MarkCollectDirtyAll();
	// After ResetFrame: true = run Collect loop; false = reused cached batches.
	bool BeginCollectPass();
	void EndCollectPass();
	// Partial dirty pass: only Collect VIDs in this frame's slice.
	bool ShouldCollectInstance(CInstanceBase* pkInst) const;
	DWORD GetLastCollectReuse() const { return m_dwLastCollectReuse; }
#endif

	DWORD GetLastBatchCount() const { return m_dwLastBatchCount; }
	DWORD GetLastInstanceCount() const { return m_dwLastInstanceCount; }
	DWORD GetLastDrawCount() const { return m_dwLastDrawCount; }
	DWORD GetLastRejectCount() const { return m_dwLastRejectCount; }
	DWORD GetLastRigidDeferredCount() const { return m_dwLastRigidDeferredCount; }
	DWORD GetLastSharedPoseCount() const { return m_dwLastSharedPoseCount; }
	DWORD GetLastBoneUploadCount() const { return m_dwLastBoneUploadCount; }
	DWORD GetLastBoneMapCount() const { return m_dwLastBoneMapCount; }
	// PC-specific (F8 / pipeline debug)
	DWORD GetLastPcBatchCount() const { return m_dwLastPcBatchCount; }
	DWORD GetLastPcInstanceCount() const { return m_dwLastPcInstanceCount; }
	DWORD GetLastPcDrawCount() const { return m_dwLastPcDrawCount; }
	DWORD GetLastPcSharedBlocked() const { return m_dwLastPcSharedBlocked; }
	DWORD GetLastPcCollectOk() const { return m_dwLastPcCollectOk; }
	DWORD GetLastPcCollectFail() const { return m_dwLastPcCollectFail; }

private:
	CPlayerSkinnedInstancedRenderer();
	~CPlayerSkinnedInstancedRenderer();

	struct SPending
	{
		CInstanceBase* pInst;
		CGrannyModelInstance* pModelInst;
		CGrannyModel* pModel;
		int lodIndex;
		// Non-null = mount actor world (horse). Null = PC/enemy GraphicThingInstance.
		CActorInstance* pWorldActor;
	};

	struct SBatch
	{
		CGrannyModel* pModel;
		std::vector<SPending> items;
		CGrannyModelInstance* pSharedPoseDonor;
		bool bSharedPose;
		bool bHasPC;
	};

	// Same GR2, different fur (bear types) must not share one DrawIndexedInstanced.
	struct SBatchKey
	{
		CGrannyModel* pModel;
		std::uintptr_t skin;
		bool operator==(const SBatchKey& o) const
		{
			return pModel == o.pModel && skin == o.skin;
		}
	};
	struct SBatchKeyHash
	{
		size_t operator()(const SBatchKey& k) const
		{
			const size_t a = std::hash<std::uintptr_t>{}(reinterpret_cast<std::uintptr_t>(k.pModel));
			const size_t b = std::hash<std::uintptr_t>{}(k.skin);
			return a ^ (b + 0x9e3779b97f4a7c15ull + (a << 6) + (a >> 2));
		}
	};

	bool FlushBatch(SBatch& batch);
	void ClearUndrawnBatchSkipCS(SBatch& batch);
	void DrawPackedFrame();
	static bool IsSkinnedInstModel(CGrannyModel* pModel);
	static bool BatchContainsPC(const SBatch& batch);
	static std::uintptr_t SkinKey(CGrannyModelInstance* pModelInst);

	std::vector<SBatch> m_batches;
	std::unordered_map<SBatchKey, size_t, SBatchKeyHash> m_batchLookup;
	std::unordered_set<DWORD> m_instancedVIDs;
	std::unordered_set<DWORD> m_skipDeformCSVIDs;
	std::unordered_set<CGrannyModelInstance*> m_skipDeformModelInsts;
	std::unordered_set<CGrannyModelInstance*> m_skipSharedPoseModelInsts;
	std::unordered_set<CGrannyModelInstance*> m_instancedModelInsts;
	std::unordered_set<DWORD> m_rigidDeferredVIDs;
	std::unordered_set<CGrannyModelInstance*> m_rigidDeferredModelInsts;
	std::unordered_map<CGrannyModel*, CGrannyModelInstance*> m_sharedPoseDonors;
	// VID → GetTickCount() until which Collect must reject (SPAWN grace / anti-flicker).
	std::unordered_map<DWORD, DWORD> m_vsInstBanUntilTick;

	DWORD m_dwLastBatchCount;
	DWORD m_dwLastInstanceCount;
	DWORD m_dwLastDrawCount;
	DWORD m_dwLastRejectCount;
	DWORD m_dwLastRigidDeferredCount;
	DWORD m_dwLastSharedPoseCount;
	DWORD m_dwLastBoneUploadCount;
	DWORD m_dwLastBoneMapCount;
	DWORD m_dwLastPcBatchCount;
	DWORD m_dwLastPcInstanceCount;
	DWORD m_dwLastPcDrawCount;
	DWORD m_dwLastPcSharedBlocked;
	DWORD m_dwLastPcCollectOk;
	DWORD m_dwLastPcCollectFail;
	bool m_bDeformBatchesReady;
#if defined(ENABLE_INCREMENTAL_VS_INST_COLLECT) && ENABLE_INCREMENTAL_VS_INST_COLLECT
	std::vector<SBatch> m_cachedBatches;
	std::unordered_set<DWORD> m_dirtyCollectVIDs;
	std::unordered_set<DWORD> m_collectThisFrameVIDs;
	bool m_bForceFullCollect;
	bool m_bReuseCollectThisFrame;
	bool m_bPartialCollectThisFrame;
	uint32_t m_framesSinceFullCollect;
	DWORD m_dwLastCollectReuse;
	uint32_t m_cachedAliveCount;

	void RebuildBatchLookupFromBatches();
	void StripVIDsFromBatches(const std::unordered_set<DWORD>& vids);
#endif
};

#endif // ENABLE_SKINNED_INSTANCED_MOBS
