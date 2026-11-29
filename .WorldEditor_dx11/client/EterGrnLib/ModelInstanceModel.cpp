#include "StdAfx.h"
#include "ModelInstance.h"
#include "Model.h"
#include "Mesh.h"
#include "../EterLib/VTFInstanceManager.h"
#include "../EterLib/ShaderManager.h"
#include <vector>
#include <unordered_map>
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT
#include "../PerformanceLib/PerfMeshDeformPolicy.h"
#include "../PerformanceLib/PerfConfig.h"
#endif

void CGrannyModelInstance::Clear()
{
	// This instance may still be sitting in the VTF deferred-rigid/shadow batches as a raw pointer.
	// Those are only cleared inside CPythonCharacterManager::Render(), so anything torn down on a
	// different screen would otherwise be drawn again at its last transform — and because these
	// instances come from a CDynamicPool, the recycled address can later belong to a live instance.
	VTFMANAGER.InvalidateModelInstance(this);

	m_kMtrlPal.Clear();

	DestroyDeviceObjects();
	// WORK
#ifdef ENABLE_MESH_DEFORM_CS
	__DestroyMeshDeformCSBuffers();
#endif
	__DestroyLocalSkinnedVertexBuffer();
	__DestroyMeshBindingVector();
	// END_OF_WORK
	__DestroyMeshMatrices();
	__DestroyModelInstance();
	__DestroyWorldPose();

	__Initialize();
}

void CGrannyModelInstance::SetMainModelPointer(CGrannyModel* pModel, CGraphicVertexBuffer* pkSharedDeformableVertexBuffer)
{
	SetLinkedModelPointer(pModel, pkSharedDeformableVertexBuffer, NULL);
}

void CGrannyModelInstance::SetLinkedModelPointer(CGrannyModel* pkModel, CGraphicVertexBuffer* pkSharedDeformableVertexBuffer, CGrannyModelInstance** ppkSkeletonInst)
{
	Clear();

	if (m_pModel)
		m_pModel->Release();

	m_pModel = pkModel;

	m_pModel->AddReference();

	if (pkSharedDeformableVertexBuffer)
		__SetSharedDeformableVertexBuffer(pkSharedDeformableVertexBuffer);
	else
		__CreateDynamicVertexBuffer();

	__CreateModelInstance();

	// WORK
	if (ppkSkeletonInst && *ppkSkeletonInst)
	{
		m_ppkSkeletonInst = ppkSkeletonInst;
		__CreateWorldPose(*ppkSkeletonInst);
		__CreateMeshBindingVector(*ppkSkeletonInst);
		__CreateLocalSkinnedVertexBuffer();
	}
	else
	{
		__CreateWorldPose(NULL);
		__CreateMeshBindingVector(NULL);
	}
	// END_OF_WORK

#ifdef ENABLE_MESH_DEFORM_CS
	__CreateMeshDeformCSBuffers();
#endif

	__CreateMeshMatrices();

	ResetLocalTime();

	m_kMtrlPal.Copy(pkModel->GetMaterialPalette());
}

// WORK
granny_world_pose* CGrannyModelInstance::__GetWorldPosePtr() const
{
	if (m_pgrnWorldPoseReal)
		return m_pgrnWorldPoseReal;

	if (m_ppkSkeletonInst && *m_ppkSkeletonInst)
		return (*m_ppkSkeletonInst)->m_pgrnWorldPoseReal;

	assert(m_ppkSkeletonInst!=NULL && "__GetWorldPosePtr - NO HAVE SKELETON");
	return NULL;
}

#if GrannyProductMinorVersion==4
int* CGrannyModelInstance::__GetMeshBoneIndices(unsigned int iMeshBinding) const
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
const granny_int32x* CGrannyModelInstance::__GetMeshBoneIndices(unsigned int iMeshBinding) const
#else
#error "unknown granny version"
#endif
{
	assert(iMeshBinding<m_vct_pgrnMeshBinding.size());
	return GrannyGetMeshBindingToBoneIndices(m_vct_pgrnMeshBinding[iMeshBinding]);
}

bool CGrannyModelInstance::__CreateMeshBindingVector(CGrannyModelInstance* pkDstModelInst)
{
	assert(m_vct_pgrnMeshBinding.empty());

	if (!m_pModel)
		return false;

	granny_model* pgrnModel = m_pModel->GetGrannyModelPointer();
	if (!pgrnModel)
		return false;

	granny_skeleton* pgrnDstSkeleton = pgrnModel->Skeleton;
	if (pkDstModelInst && pkDstModelInst->m_pModel && pkDstModelInst->m_pModel->GetGrannyModelPointer())
		pgrnDstSkeleton = pkDstModelInst->m_pModel->GetGrannyModelPointer()->Skeleton;

	m_vct_pgrnMeshBinding.reserve(pgrnModel->MeshBindingCount);

	granny_int32 iMeshBinding;
	for (iMeshBinding = 0; iMeshBinding != pgrnModel->MeshBindingCount; ++iMeshBinding)
		m_vct_pgrnMeshBinding.push_back(GrannyNewMeshBinding(pgrnModel->MeshBindings[iMeshBinding].Mesh, pgrnModel->Skeleton, pgrnDstSkeleton));

	return true;
}

void CGrannyModelInstance::__DestroyMeshBindingVector()
{
	std::for_each(m_vct_pgrnMeshBinding.begin(), m_vct_pgrnMeshBinding.end(), GrannyFreeMeshBinding);
	m_vct_pgrnMeshBinding.clear();
}

// END_OF_WORK

void CGrannyModelInstance::__CreateWorldPose(CGrannyModelInstance* pkSkeletonInst)
{
	assert(m_pgrnModelInstance != NULL);
	assert(m_pgrnWorldPoseReal == NULL);

	// WORK
	if (pkSkeletonInst)
		return;
	// END_OF_WORK

	granny_skeleton * pgrnSkeleton = GrannyGetSourceSkeleton(m_pgrnModelInstance);

	// WORK
	m_pgrnWorldPoseReal = GrannyNewWorldPose(pgrnSkeleton->BoneCount);
	// END_OF_WORK
}

void CGrannyModelInstance::__DestroyWorldPose()
{
	if (!m_pgrnWorldPoseReal)
		return;

	GrannyFreeWorldPose(m_pgrnWorldPoseReal);
	m_pgrnWorldPoseReal = NULL;
}

void CGrannyModelInstance::__CreateModelInstance()
{
	assert(m_pModel != NULL);
	assert(m_pgrnModelInstance == NULL);

	const granny_model * pgrnModel = m_pModel->GetGrannyModelPointer();
	m_pgrnModelInstance = GrannyInstantiateModel(pgrnModel);
}

void CGrannyModelInstance::__DestroyModelInstance()
{
	if (!m_pgrnModelInstance)
		return;

	GrannyFreeModelInstance(m_pgrnModelInstance);
	m_pgrnModelInstance = NULL;
}

void CGrannyModelInstance::__CreateMeshMatrices()
{
	assert(m_pModel != NULL);

	if (m_pModel->GetMeshCount() <= 0)
		return;

	int meshCount = m_pModel->GetMeshCount();
	m_meshMatrices = new Matrix[meshCount];
}

void CGrannyModelInstance::__DestroyMeshMatrices()
{
	if (!m_meshMatrices)
		return;

	delete [] m_meshMatrices;
	m_meshMatrices = NULL;
}

DWORD CGrannyModelInstance::GetDeformableVertexCount()
{
	if (!m_pModel)
		return 0;

	return m_pModel->GetDeformVertexCount();
}

DWORD CGrannyModelInstance::GetVertexCount()
{
	if (!m_pModel)
		return 0;

	return m_pModel->GetVertexCount();
}

// WORK

void CGrannyModelInstance::__SetSharedDeformableVertexBuffer(CGraphicVertexBuffer* pkSharedDeformableVertexBuffer)
{
	m_pkSharedDeformableVertexBuffer = pkSharedDeformableVertexBuffer;
}

bool CGrannyModelInstance::__IsDeformableVertexBuffer()
{
	if (m_pkSharedDeformableVertexBuffer)
		return true;

	return m_kLocalDeformableVertexBuffer.IsEmpty();
}

ID3D11Buffer* CGrannyModelInstance::__GetDeformableD3DVertexBufferPtr()
{
	return __GetDeformableVertexBufferRef().GetBuffer();
}

CGraphicVertexBuffer& CGrannyModelInstance::__GetDeformableVertexBufferRef()
{
	if (m_pkSharedDeformableVertexBuffer)
		return *m_pkSharedDeformableVertexBuffer;

	return m_kLocalDeformableVertexBuffer;
}

bool CGrannyModelInstance::__CreateLocalSkinnedVertexBuffer()
{
	assert(!m_bHasLocalSkinnedVB);

	if (!m_pModel)
		return false;

	int deformVtxCount = m_pModel->GetDeformVertexCount();
	if (deformVtxCount <= 0)
		return true;

	if (m_vct_pgrnMeshBinding.empty())
		return false;

	size_t bufferSize = (size_t)deformVtxCount * sizeof(TSkinnedVertex);
	void* tempVertices = malloc(bufferSize);
	if (!tempVertices)
	{
		TraceError("CGrannyModelInstance::__CreateLocalSkinnedVertexBuffer - alloc failed (%u bytes)", (unsigned)bufferSize);
		return false;
	}
	memset(tempVertices, 0, bufferSize);

	int maxBone = 0;
	int meshCount = m_pModel->GetMeshCount();
	for (int m = 0; m < meshCount; ++m)
	{
		if ((size_t)m >= m_vct_pgrnMeshBinding.size())
			break;

		CGrannyMesh* pMesh = m_pModel->GetMeshPointer(m);
		granny_mesh_binding* pBinding = m_vct_pgrnMeshBinding[m];
		if (!pBinding)
			continue;

		int meshMax = 0;
		pMesh->LoadSkinnedVerticesWithBinding(tempVertices, pBinding, meshMax);
		if (meshMax > maxBone)
			maxBone = meshMax;
	}

	bool success = m_kLocalSkinnedVertexBuffer.Create(deformVtxCount, INPUT_LAYOUT_SKINNED, D3D11_USAGE_IMMUTABLE, tempVertices);
	free(tempVertices);

	if (!success)
	{
		TraceError("CGrannyModelInstance::__CreateLocalSkinnedVertexBuffer - VB create failed");
		return false;
	}

	m_nLocalMaxBoneIndex = maxBone;
	m_bHasLocalSkinnedVB = true;
	return true;
}

void CGrannyModelInstance::__DestroyLocalSkinnedVertexBuffer()
{
	m_kLocalSkinnedVertexBuffer.Destroy();
	m_bHasLocalSkinnedVB = false;
	m_nLocalMaxBoneIndex = 0;
}

#ifdef ENABLE_MESH_DEFORM_CS
static UINT __PackBoneBytes(BYTE a, BYTE b, BYTE c, BYTE d)
{
	return (UINT)a | ((UINT)b << 8) | ((UINT)c << 16) | ((UINT)d << 24);
}

static BYTE __WeightToByte(float w)
{
	if (w <= 0.0f) return 0;
	if (w >= 1.0f) return 255;
	return (BYTE)(w * 255.0f + 0.5f);
}

#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT \
	&& defined(ENABLE_PERF_MESH_DEFORM_SHARED_INPUT) && ENABLE_PERF_MESH_DEFORM_SHARED_INPUT
namespace
{
	struct SSharedMeshDeformInput
	{
		ID3D11Buffer* pBuf;
		ID3D11ShaderResourceView* pSRV;
		UINT vertexCount;
		LONG refCount;
	};

	static std::unordered_map<uint64_t, SSharedMeshDeformInput> s_sharedMeshDeformInputs;

	static uint32_t __HashMeshBindings(const std::vector<granny_mesh_binding*>& bindings)
	{
		uint32_t h = 2166136261u;
		for (size_t i = 0; i < bindings.size(); ++i)
		{
			granny_mesh_binding* pBinding = bindings[i];
			h ^= (uint32_t)(i + 1) * 0x9e3779b9u;
			h *= 16777619u;
			if (!pBinding)
				continue;
			const granny_int32x boneCount = GrannyGetMeshBindingBoneCount(pBinding);
			const granny_int32x* toBones = GrannyGetMeshBindingToBoneIndices(pBinding);
			h ^= (uint32_t)boneCount;
			h *= 16777619u;
			if (!toBones || boneCount <= 0)
				continue;
			// Full remap — partial 32-bone sample collided across parent races → wrong shared SRV.
			for (granny_int32x b = 0; b < boneCount; ++b)
			{
				h ^= (uint32_t)toBones[b];
				h *= 16777619u;
			}
		}
		return h;
	}

	static void __ReleaseSharedMeshDeformInput(uint64_t key, ID3D11Buffer*& pBuf, ID3D11ShaderResourceView*& pSRV)
	{
		if (pSRV) { pSRV->Release(); pSRV = nullptr; }
		if (pBuf) { pBuf->Release(); pBuf = nullptr; }

		auto it = s_sharedMeshDeformInputs.find(key);
		if (it == s_sharedMeshDeformInputs.end())
			return;
		if (--it->second.refCount > 0)
			return;
		if (it->second.pSRV) { it->second.pSRV->Release(); it->second.pSRV = nullptr; }
		if (it->second.pBuf) { it->second.pBuf->Release(); it->second.pBuf = nullptr; }
		s_sharedMeshDeformInputs.erase(it);
	}
}
#endif

bool CGrannyModelInstance::__CreateMeshDeformCSBuffers()
{
	__DestroyMeshDeformCSBuffers();

	if (!SHADERMANAGER.IsMeshDeformCSAvailable() || !m_pModel)
		return false;

	const int deformVtxCount = m_pModel->GetDeformVertexCount();
	if (deformVtxCount <= 0)
		return true;

	if (m_vct_pgrnMeshBinding.empty())
		return false;

#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT \
	&& defined(ENABLE_PERF_MESH_DEFORM_SHARED_INPUT) && ENABLE_PERF_MESH_DEFORM_SHARED_INPUT
	// Share input SRV for same GR2+binding (+ parent skel for hair/weapon). Without
	// this every MI had a private SRV → Flush PreferPrivate size-1 → F9 batch=0 always.
	uint64_t sharedKey = 0;
	{
		const uint32_t bindingHash = __HashMeshBindings(m_vct_pgrnMeshBinding);
		sharedKey = CPerfMeshDeformPolicy::MakeSharedInputKey(
			m_pModel, bindingHash, (uint32_t)deformVtxCount);
		if (m_ppkSkeletonInst && *m_ppkSkeletonInst && *m_ppkSkeletonInst != this)
		{
			// Parent-specific remap — fold parent model* into key (not blanket ban).
			CGrannyModelInstance* pParent = *m_ppkSkeletonInst;
			const void* pParentModel = pParent ? (const void*)pParent->GetModel() : nullptr;
			sharedKey ^= ((uint64_t)(uintptr_t)pParentModel * 0x9E3779B97F4A7C15ULL);
		}

		auto sharedIt = s_sharedMeshDeformInputs.find(sharedKey);
		if (sharedIt != s_sharedMeshDeformInputs.end()
			&& sharedIt->second.pBuf && sharedIt->second.pSRV
			&& sharedIt->second.vertexCount == (UINT)deformVtxCount)
		{
			GpuBuffer outBuf{};
			if (!SHADERMANAGER.CreateRawVertexUAVBuffer((UINT)deformVtxCount * sizeof(TPNTVertex), outBuf))
			{
				TraceError("MeshDeformCS: output UAV VB create failed (%d verts)", deformVtxCount);
				return false;
			}

			sharedIt->second.pBuf->AddRef();
			sharedIt->second.pSRV->AddRef();
			++sharedIt->second.refCount;

			m_pMeshDeformInputBuf = sharedIt->second.pBuf;
			m_pMeshDeformInputSRV = sharedIt->second.pSRV;
			m_pMeshDeformOutputBuf = outBuf.pBuffer;
			m_pMeshDeformOutputUAV = outBuf.pUAV;
			m_uMeshDeformVertexCount = (UINT)deformVtxCount;
			m_bMeshDeformInputShared = true;
			m_uMeshDeformSharedKey = sharedKey;
			m_bMeshDeformCSReady = true;
			return true;
		}
	}
#endif

	std::vector<TSkinnedVertex> skinned((size_t)deformVtxCount);
	memset(skinned.data(), 0, skinned.size() * sizeof(TSkinnedVertex));

	int maxBone = 0;
	const int meshCount = m_pModel->GetMeshCount();
	for (int m = 0; m < meshCount; ++m)
	{
		if ((size_t)m >= m_vct_pgrnMeshBinding.size())
			break;

		CGrannyMesh* pMesh = m_pModel->GetMeshPointer(m);
		granny_mesh_binding* pBinding = m_vct_pgrnMeshBinding[m];
		if (!pMesh || !pBinding)
			continue;

		int meshMax = 0;
		pMesh->LoadSkinnedVerticesWithBinding(skinned.data(), pBinding, meshMax);
		if (meshMax > maxBone)
			maxBone = meshMax;
	}

	std::vector<MeshDeformInVert> input((size_t)deformVtxCount);
	memset(input.data(), 0, input.size() * sizeof(MeshDeformInVert));
	for (int i = 0; i < deformVtxCount; ++i)
	{
		const TSkinnedVertex& s = skinned[i];
		MeshDeformInVert& d = input[i];
		d.posX = s.position.x; d.posY = s.position.y; d.posZ = s.position.z;
		d.nrmX = s.normal.x; d.nrmY = s.normal.y; d.nrmZ = s.normal.z;
		d.u = s.texCoord.x; d.v = s.texCoord.y;
		d.boneIndices = __PackBoneBytes(s.blendIndices[0], s.blendIndices[1], s.blendIndices[2], s.blendIndices[3]);
		d.boneWeights = __PackBoneBytes(
			__WeightToByte(s.blendWeights[0]),
			__WeightToByte(s.blendWeights[1]),
			__WeightToByte(s.blendWeights[2]),
			__WeightToByte(s.blendWeights[3]));
	}

	GpuBuffer inBuf{};
	if (!SHADERMANAGER.CreateStructuredBufferWithData(sizeof(MeshDeformInVert), (UINT)deformVtxCount, input.data(), inBuf))
	{
		TraceError("MeshDeformCS: input buffer create failed (%d verts)", deformVtxCount);
		return false;
	}

	GpuBuffer outBuf{};
	if (!SHADERMANAGER.CreateRawVertexUAVBuffer((UINT)deformVtxCount * sizeof(TPNTVertex), outBuf))
	{
		SHADERMANAGER.ReleaseGpuBuffer(inBuf);
		TraceError("MeshDeformCS: output UAV VB create failed (%d verts)", deformVtxCount);
		return false;
	}

	m_pMeshDeformInputBuf = inBuf.pBuffer;
	m_pMeshDeformInputSRV = inBuf.pSRV;
	m_pMeshDeformOutputBuf = outBuf.pBuffer;
	m_pMeshDeformOutputUAV = outBuf.pUAV;
	m_uMeshDeformVertexCount = (UINT)deformVtxCount;
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT \
	&& defined(ENABLE_PERF_MESH_DEFORM_SHARED_INPUT) && ENABLE_PERF_MESH_DEFORM_SHARED_INPUT
	if (sharedKey != 0)
	{
		SSharedMeshDeformInput entry{};
		entry.pBuf = inBuf.pBuffer;
		entry.pSRV = inBuf.pSRV;
		entry.vertexCount = (UINT)deformVtxCount;
		entry.refCount = 1;
		if (entry.pBuf) entry.pBuf->AddRef();
		if (entry.pSRV) entry.pSRV->AddRef();
		s_sharedMeshDeformInputs[sharedKey] = entry;
		m_bMeshDeformInputShared = true;
		m_uMeshDeformSharedKey = sharedKey;
	}
#endif
	m_bMeshDeformCSReady = true;
	return true;
}

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED \
	&& defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
// v116: defined in EterLib/ShaderManagerMeshDeform.cpp (no header change).
void MeshDeformAlias_Forget(ID3D11Buffer** ppOut);
#endif

void CGrannyModelInstance::__DestroyMeshDeformCSBuffers()
{
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
#if defined(ATH64_MESH_DEFORM_ALIAS_OUT) && ATH64_MESH_DEFORM_ALIAS_OUT
	// The batch may bind this instance into its output pool and fill the private
	// buffer lazily: drop that pending entry before the instance goes away.
	MeshDeformAlias_Forget(&m_pMeshDeformBatchOutputBuf);
#endif
	ClearMeshDeformBatchBinding();
#endif
	if (m_pMeshDeformOutputUAV) { m_pMeshDeformOutputUAV->Release(); m_pMeshDeformOutputUAV = nullptr; }
	if (m_pMeshDeformOutputBuf) { m_pMeshDeformOutputBuf->Release(); m_pMeshDeformOutputBuf = nullptr; }
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT \
	&& defined(ENABLE_PERF_MESH_DEFORM_SHARED_INPUT) && ENABLE_PERF_MESH_DEFORM_SHARED_INPUT
	if (m_bMeshDeformInputShared)
	{
		__ReleaseSharedMeshDeformInput(m_uMeshDeformSharedKey, m_pMeshDeformInputBuf, m_pMeshDeformInputSRV);
		m_bMeshDeformInputShared = false;
		m_uMeshDeformSharedKey = 0;
	}
	else
#endif
	{
		if (m_pMeshDeformInputSRV) { m_pMeshDeformInputSRV->Release(); m_pMeshDeformInputSRV = nullptr; }
		if (m_pMeshDeformInputBuf) { m_pMeshDeformInputBuf->Release(); m_pMeshDeformInputBuf = nullptr; }
	}
	m_uMeshDeformVertexCount = 0;
	m_bMeshDeformCSReady = false;
	m_bMeshDeformCSHasValidOutput = false;
}

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
bool CGrannyModelInstance::__IsMeshDeformBatchBindingValid() const
{
	if (!m_pMeshDeformBatchOutputBuf)
		return false;
	// Ping-pong: keep last-good private VB for several skip-deform frames (crowd stagger).
	const UINT cur = SHADERMANAGER.GetMeshDeformBatchFrameGen();
	return (cur - m_uMeshDeformBatchGen) <= 4u;
}
#endif

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
void CGrannyModelInstance::ClearStaleMeshDeformBatchIfNeeded()
{
	if (!m_pMeshDeformBatchOutputBuf)
		return;
	if (__IsMeshDeformBatchBindingValid())
		return;
	// Drop only the batch alias. Keep m_bMeshDeformCSHasValidOutput — private UAV
	// still holds last-good verts (CopySubresourceRegion). Clearing hasValid made
	// PART_MAIN invisible while hair/weapon (single-CS) kept drawing.
	ClearMeshDeformBatchBinding();
	NotifyMeshDeformBatchDiag(1, 0, 0);
}
#endif

bool CGrannyModelInstance::__DispatchMeshDeformCS()
{
	if (m_bSkipMeshDeformCS)
	{
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		ClearMeshDeformBatchBinding();
#endif
		return false;
	}
	if (!m_bMeshDeformCSReady || !m_pMeshDeformInputSRV || !m_pMeshDeformOutputUAV)
		return false;
	if (!m_pgrnModelInstance)
		return false;

	granny_world_pose* pWorldPose = __GetWorldPosePtr();
	if (!pWorldPose)
		return false;

	granny_matrix_4x4* pComposite = GrannyGetWorldPoseComposite4x4Array(pWorldPose);
	granny_skeleton* pSkeleton = GrannyGetSourceSkeleton(m_pgrnModelInstance);
	if (!pComposite || !pSkeleton)
		return false;

	// Upload FULL skeleton pose (same as UploadBoneMatricesToGPU / VS path).
	// Use world-pose bone count — linked hair/weapon share parent pose whose size
	// can differ from the attachment source skeleton (memcpy AV on mass despawn).
	int boneCount = GrannyGetWorldPoseBoneCount(pWorldPose);
	if (boneCount <= 0)
		boneCount = pSkeleton->BoneCount;
	if (boneCount <= 0)
		return false;
	if (boneCount > MAX_BONES)
		boneCount = MAX_BONES;

#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
	// Pose composites unchanged and we already have valid CS output — skip enqueue/dispatch.
	// (Previously only solo path checked this; batch always re-queued clean skeletons.)
	if (!m_bBonePaletteDirty && m_bMeshDeformCSHasValidOutput)
	{
		SHADERMANAGER.NoteMeshDeformSkippedCleanPalette();
		return true;
	}
#endif

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	ClearStaleMeshDeformBatchIfNeeded();
	// Already queued this batch frame (e.g. shadow Deform after colour) — don't double-enqueue.
	if (ms_bDeferMeshDeformCS && m_bMeshDeformBatchAllowed
		&& m_uMeshDeformBatchGen == SHADERMANAGER.GetMeshDeformBatchFrameGen()
		&& m_uMeshDeformBatchGen != 0)
		return true;
	// Batch only when caller opts in (CharacterManager / InstanceBase for enemies).
	if (SHADERMANAGER.IsMeshDeformCSBatchedAvailable() && ms_bDeferMeshDeformCS && m_bMeshDeformBatchAllowed)
	{
		MeshDeformBatchEnqueue item{};
		item.pModelKey = m_pModel;
		item.pInputSRV = m_pMeshDeformInputSRV;
		item.vertexCount = m_uMeshDeformVertexCount;
		item.pBones = reinterpret_cast<const Matrix*>(pComposite);
		item.boneCount = boneCount;
		item.pPrivateOutputBuf = m_pMeshDeformOutputBuf;
		item.pPrivateOutputUAV = m_pMeshDeformOutputUAV;
		item.ppOutBuffer = &m_pMeshDeformBatchOutputBuf;
		item.pOutByteOffset = &m_uMeshDeformBatchByteOffset;
		item.pOutGeneration = &m_uMeshDeformBatchGen;
		item.pOutHasValid = &m_bMeshDeformCSHasValidOutput;
		item.pBonePaletteDirty = &m_bBonePaletteDirty;
		if (SHADERMANAGER.EnqueueMeshDeformBatch(item))
		{
			// Mark queued for this frame gen so shadow/2nd Deform won't double-enqueue.
			m_uMeshDeformBatchGen = SHADERMANAGER.GetMeshDeformBatchFrameGen();
			return true;
		}
		NotifyMeshDeformBatchDiag(2, m_uMeshDeformVertexCount, (UINT)boneCount);
	}
	else
	{
		// Aggressive skip reasons for mob_vis / F8 (throttled in callback).
		UINT why = 0;
		if (!SHADERMANAGER.IsMeshDeformCSBatchedAvailable())
			why = 10;
		else if (!ms_bDeferMeshDeformCS)
			why = 11;
		else if (!m_bMeshDeformBatchAllowed)
			why = 12;
		NotifyMeshDeformBatchDiag(4, why, m_uMeshDeformVertexCount);
	}
	ClearMeshDeformBatchBinding();
#endif

	SHADERMANAGER.SetBoneMatrices(reinterpret_cast<const Matrix*>(pComposite), boneCount);
	if (SHADERMANAGER.DispatchMeshDeformCS(m_pMeshDeformInputSRV, m_pMeshDeformOutputUAV, m_uMeshDeformVertexCount))
	{
		m_bMeshDeformCSHasValidOutput = true;
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
		ClearBonePaletteDirty();
#endif
		return true;
	}
	return false;
}
#endif

ID3D11Buffer* CGrannyModelInstance::__GetSkinnedD3DVertexBuffer() const
{
	if (m_bHasLocalSkinnedVB)
		return m_kLocalSkinnedVertexBuffer.GetBuffer();
	return m_pModel ? m_pModel->GetSkinnedD3DVertexBuffer() : nullptr;
}

int CGrannyModelInstance::__GetMaxBoneIndex() const
{
	if (m_bHasLocalSkinnedVB)
		return m_nLocalMaxBoneIndex;
	return m_pModel ? m_pModel->GetMaxBoneIndex() : 0;
}

void CGrannyModelInstance::__CreateDynamicVertexBuffer()
{
	assert(m_pModel != NULL);
	assert(m_kLocalDeformableVertexBuffer.IsEmpty());

	int vtxCount = m_pModel->GetDeformVertexCount();

	if (0 != vtxCount)
	{
		if (!m_kLocalDeformableVertexBuffer.Create(vtxCount,
			INPUT_LAYOUT_PNT,
			D3D11_USAGE_DEFAULT))
			return;
	}
}

void CGrannyModelInstance::__DestroyDynamicVertexBuffer()
{
	m_kLocalDeformableVertexBuffer.Destroy();
	m_pkSharedDeformableVertexBuffer = NULL;
}

// END_OF_WORK

bool CGrannyModelInstance::GetBoneIndexByName(const char * c_szBoneName, int * pBoneIndex) const
{
	assert(m_pgrnModelInstance != NULL);

	granny_skeleton * pgrnSkeleton = GrannyGetSourceSkeleton(m_pgrnModelInstance);

	if (!GrannyFindBoneByName(pgrnSkeleton, c_szBoneName, pBoneIndex))
		return false;

	return true;
}

const float * CGrannyModelInstance::GetBoneMatrixPointer(int iBone) const
{
	const float* bones = GrannyGetWorldPose4x4(__GetWorldPosePtr(), iBone);
	if (!bones)
	{
		granny_model* pModel = m_pModel->GetGrannyModelPointer();
		//TraceError("GrannyModelInstance(%s).GetBoneMatrixPointer(boneIndex(%d)).NOT_FOUND_BONE", pModel->Name, iBone);
		return NULL;
	}
	return bones;
}

const float * CGrannyModelInstance::GetCompositeBoneMatrixPointer(int iBone) const
{
	return GrannyGetWorldPoseComposite4x4(__GetWorldPosePtr(), iBone);
}

void CGrannyModelInstance::ReloadTexture()
{
	assert("Not currently used - CGrannyModelInstance::ReloadTexture()");
/*
	assert(m_pModel != NULL);
	const CGrannyMaterialPalette & c_rGrannyMaterialPalette = m_pModel->GetMaterialPalette();
	DWORD dwMaterialCount = c_rGrannyMaterialPalette.GetMaterialCount();
	for (DWORD dwMtrIndex = 0; dwMtrIndex < dwMaterialCount; ++dwMtrIndex)
	{
		const CGrannyMaterial & c_rGrannyMaterial = c_rGrannyMaterialPalette.GetMaterialRef(dwMtrIndex);
		CGraphicImage * pImageStage0 = c_rGrannyMaterial.GetImagePointer(0);
		if (pImageStage0)
			pImageStage0->Reload();
		CGraphicImage * pImageStage1 = c_rGrannyMaterial.GetImagePointer(1);
		if (pImageStage1)
			pImageStage1->Reload();
	}
*/
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
