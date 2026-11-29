#pragma once
/*
 * VTFInstanceManager.h
 * Vertex Texture Fetch (VTF) Instance Data Manager
 *
 * Packs per-instance data (world matrices, material params, texture indices)
 * into GPU textures that vertex shaders can sample via SV_InstanceID.
 * This enables batched rendering of many objects with a single draw call,
 * eliminating per-object state changes and constant buffer updates.
 *
 * DX11 / Shader Model 5.0 - Full vertex texture fetch support.
 */

#include <d3d11.h>
#include <DirectXMath.h>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include "GrpBase.h"
#include "../eterBase/Singleton.h"

// Forward declarations for deferred batch system
class CGrannyModel;
class CGrannyModelInstance;

using namespace DirectX;

static const UINT VTF_TEXELS_PER_INSTANCE = 4;

static const UINT VTF_MAX_INSTANCES = 2048;
static const UINT VTF_TEXTURE_WIDTH = VTF_MAX_INSTANCES * VTF_TEXELS_PER_INSTANCE;  // 8192
static const UINT VTF_TEXTURE_HEIGHT = 1;  // Single row texture

// Instance data structure (CPU side) — must match mesh_vtf_vs (InstanceID * 4)
struct SVTFInstanceData
{
	XMFLOAT4 matWorldRow0;   // World matrix row 0
	XMFLOAT4 matWorldRow1;   // World matrix row 1
	XMFLOAT4 matWorldRow2;   // World matrix row 2
	XMFLOAT4 matWorldRow3;   // World matrix row 3 (translation)
};

class CVTFInstanceManager : public CSingleton<CVTFInstanceManager>
{
public:
	CVTFInstanceManager();
	~CVTFInstanceManager();

	bool Initialize(ID3D11Device* pDevice, ID3D11DeviceContext* pContext);
	void Shutdown();
	bool IsInitialized() const { return m_bInitialized; }

	// Begin a new batch - clears instance data
	void BeginBatch();

	int AddInstance(const Matrix* pWorld, float fDiffuseR = 1.0f, float fDiffuseG = 1.0f,
		float fDiffuseB = 1.0f, float fDiffuseA = 1.0f);

	// Add an instance with custom params
	int AddInstance(const Matrix* pWorld, const XMFLOAT4& vParams);

	bool CommitAndBind(UINT vsSlot = 8);

	UINT GetInstanceCount() const { return s_batchState.uInstanceCount; }

	// Get the SRV for external binding
	ID3D11ShaderResourceView* GetSRV() const { return m_pSRV; }

	// Draw all instances using DrawIndexedInstanced
	void DrawIndexedInstanced(D3D11_PRIMITIVE_TOPOLOGY topology,
		UINT indexCountPerInstance, UINT startIndexLocation = 0,
		INT baseVertexLocation = 0);

	// Draw all instances using DrawInstanced (non-indexed)
	void DrawInstanced(D3D11_PRIMITIVE_TOPOLOGY topology,
		UINT vertexCountPerInstance, UINT startVertexLocation = 0);

	// Unbind the VTF texture from vertex shader
	void Unbind(UINT vsSlot = 8);


	// Info for a deferred rigid mesh instance
	struct SDeferredRigidInstance
	{
		CGrannyModelInstance* pModelInst;  // For accessing mesh matrices and material palette
		// Shared-pose crowd: remap rigid attachment from donor pose into this actor world.
		CGrannyModelInstance* pPoseDonor;
		Matrix instActorWorld;
		Matrix donorActorWorld;
		// Metin VID — mark WasInstanced only after a successful VTF/fallback draw.
		DWORD dwVID;
		SDeferredRigidInstance()
			: pModelInst(nullptr)
			, pPoseDonor(nullptr)
			, instActorWorld(XMMatrixIdentity())
			, donorActorWorld(XMMatrixIdentity())
			, dwVID(0)
		{
		}
	};

	struct SDeferredBatchKey
	{
		CGrannyModel* pModel;
		ID3D11ShaderResourceView* pFirstTexture;  // First diffuse texture as material fingerprint

		bool operator==(const SDeferredBatchKey& other) const
		{
			return pModel == other.pModel && pFirstTexture == other.pFirstTexture;
		}
	};

	struct SDeferredBatchKeyHash
	{
		size_t operator()(const SDeferredBatchKey& key) const
		{
			size_t h1 = std::hash<void*>()(key.pModel);
			size_t h2 = std::hash<void*>()(key.pFirstTexture);
			return h1 ^ (h2 << 1);
		}
	};

	struct RigidBatchStats
	{
		UINT groups;              // unique model groups this frame
		UINT deferredInstances;   // instances queued at flush
		UINT maxGroupSize;        // largest group (duplicates coalesced)
		UINT vtfBatchedInstances; // instances rendered via VTF path
		UINT fallbackInstances;   // instances rendered one-by-one
		UINT vtfDraws;            // instanced draws issued
		UINT deformCalls;         // static deform actually run
		UINT deformSkipped;       // matrix cache hits (no deform)
		UINT frustumCulled;       // skipped before deform (off-screen)
		float deformMs;           // CPU time in EnsureStaticDeformCached path
	};

	// Call at the start of the character render pass
	void ClearDeferredRigidBatches();

	// Add a rigid model instance to the deferred batch
	// Returns true if successfully deferred. dwVID (metin) enables post-Flush WasInstanced.
	bool DeferRigidModelInstance(CGrannyModel* pModel, CGrannyModelInstance* pModelInst, DWORD dwVID = 0);

	// VIDs that actually received a VTF matrix or fallback draw this flush.
	const std::unordered_set<DWORD>& GetDrawnRigidVIDs() const { return m_drawnRigidVIDs; }

	// Area props: key by model only (ignore per-instance palette SRV) so duplicates coalesce.
	// dwVID optional — metin WasInstanced needs it after Flush.
	bool DeferRigidModelInstanceByModel(CGrannyModel* pModel, CGrannyModelInstance* pModelInst, DWORD dwVID = 0);

	// Shared-pose: rigid mats from donor, placed at instActorWorld (crowd weapons).
	bool DeferRigidModelInstanceByModelSharedPose(CGrannyModel* pModel,
		CGrannyModelInstance* pModelInst,
		CGrannyModelInstance* pPoseDonor,
		const Matrix& instActorWorld,
		const Matrix& donorActorWorld);

	// Check if there are any deferred batches to flush
	bool HasDeferredRigidBatches() const { return !m_deferredRigidBatches.empty(); }

	void FlushDeferredRigidBatches();

	// Dungeon blocks: same GR2 + same lightmap textures share one instanced draw.
	bool CanDeferDungeonInstance(CGrannyModelInstance* pModelInst) const;
	void DeferDungeonInstance(CGrannyModelInstance* pModelInst);
	void FlushDeferredDungeonBatches();

	// Snapshot after outdoor Area flush (Metin ResetFrame clears live stats afterward).
	void SnapshotAreaFrameStats() { m_areaFrameStats = m_frameStats; }
	const RigidBatchStats& GetAreaFrameStats() const { return m_areaFrameStats; }

	void NoteAreaDeformStats(UINT calls, UINT skipped, UINT frustumCulled, float deformMs)
	{
		m_frameStats.deformCalls += calls;
		m_frameStats.deformSkipped += skipped;
		m_frameStats.frustumCulled += frustumCulled;
		m_frameStats.deformMs += deformMs;
	}

	// Drop every deferred entry that points at this model instance. The batches hold RAW
	// CGrannyModelInstance* and are only cleared inside CPythonCharacterManager::Render(), so an
	// instance destroyed on any other screen (notably the create-character gender switch) could
	// stay referenced and be drawn again at its last transform — the "hair floating in the air".
	// Instances come from a CDynamicPool and are recycled, so a stale pointer can also resolve to a
	// DIFFERENT live instance. Called from CGrannyModelInstance::Clear() so it holds everywhere.
	void InvalidateModelInstance(const CGrannyModelInstance* pModelInst);

	size_t GetDeferredRigidCount() const;
	size_t GetDeferredShadowCount() const;

	void ClearDeferredShadowBatches();
	bool DeferRigidModelInstanceForShadow(CGrannyModel* pModel, CGrannyModelInstance* pModelInst);
	bool HasDeferredShadowBatches() const { return !m_deferredShadowBatches.empty(); }
	void FlushDeferredShadowBatches();

	// Thread-safe context accessor
	ID3D11DeviceContext* GetActiveContext() const;

	const RigidBatchStats& GetFrameStats() const { return m_frameStats; }
	void ResetFrameStats() { m_frameStats = {}; }

	struct ShadowBatchStats
	{
		UINT groups;
		UINT vtfBatchedInstances;
		UINT vtfDraws;
	};
	const ShadowBatchStats& GetShadowFrameStats() const { return m_shadowFrameStats; }
	void ResetShadowFrameStats() { m_shadowFrameStats = {}; }

	struct SBatchState
	{
		std::vector<SVTFInstanceData> instanceData;
		UINT uInstanceCount;
		SBatchState() : uInstanceCount(0) { instanceData.reserve(VTF_MAX_INSTANCES); }
	};
	static thread_local SBatchState s_batchState;

private:
	ID3D11Device*             m_pDevice;
	ID3D11DeviceContext*      m_pContext;
	bool                      m_bInitialized;

	// GPU resources
	ID3D11Texture2D*          m_pTexture;   // full-size (VTF_MAX_INSTANCES) fallback
	ID3D11ShaderResourceView* m_pSRV;       // SRV of m_pTexture

	// Size-classed upload pool. Map(WRITE_DISCARD) on a texture re-uploads the WHOLE
	// subresource: the old single 8192x1 RGBA32F (128 KB) texture cost ~20 us of GPU
	// per batch (render_draw_cost: every first VTF draw ~20 us, independent of tris).
	// Batches are mostly 1-16 instances, so they now go to a texture just big enough.
	enum { kVtfPoolClasses = 4, kVtfPoolRing = 8 };
	ID3D11Texture2D*          m_apPoolTex[kVtfPoolClasses][kVtfPoolRing];
	ID3D11ShaderResourceView* m_apPoolSRV[kVtfPoolClasses][kVtfPoolRing];
	UINT                      m_auPoolNext[kVtfPoolClasses];
	bool                      m_bPoolReady;
	void                      CreateUploadPool();
	void                      DestroyUploadPool();

	// Deferred rigid mesh batch data — keyed by (model + first texture) to prevent
	// different-textured instances from being batched together
	std::unordered_map<SDeferredBatchKey, std::vector<SDeferredRigidInstance>, SDeferredBatchKeyHash> m_deferredRigidBatches;
	std::unordered_set<DWORD> m_drawnRigidVIDs;

	struct SDungeonBatchKey
	{
		CGrannyModel* pModel;
		unsigned long long texHash;
		bool operator==(const SDungeonBatchKey& other) const
		{
			return pModel == other.pModel && texHash == other.texHash;
		}
	};
	struct SDungeonBatchKeyHash
	{
		size_t operator()(const SDungeonBatchKey& key) const
		{
			size_t h1 = std::hash<void*>()(key.pModel);
			size_t h2 = std::hash<unsigned long long>()(key.texHash);
			return h1 ^ (h2 << 1);
		}
	};
	std::unordered_map<SDungeonBatchKey, std::vector<CGrannyModelInstance*>, SDungeonBatchKeyHash> m_deferredDungeonBatches;

	std::unordered_map<CGrannyModel*, std::vector<SDeferredRigidInstance>> m_deferredShadowBatches;

	RigidBatchStats m_frameStats = {};
	RigidBatchStats m_areaFrameStats = {};
	ShadowBatchStats m_shadowFrameStats = {};
};

#define VTFMANAGER CVTFInstanceManager::Instance()
