#pragma once
/*
 * ShaderManagerMeshDeform.h
 * MeshDeform CS batch public API types.
 *
 * Included by ShaderManager.h — do not include directly in most callers.
 * Implementations (BeginMeshDeformBatchFrame / EnqueueMeshDeformBatch /
 * FlushMeshDeformBatch) live in ShaderManagerMeshDeform.cpp as
 * CShaderManager:: methods, following the same pattern as ShaderManagerCB.cpp.
 */

#ifdef ENABLE_MESH_DEFORM_CS
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED

// Enqueue item passed to CShaderManager::EnqueueMeshDeformBatch().
// Caller fills this per entity; Flush() batches same-mesh entries into one Dispatch.
// Invisible-body mitigation: Flush() does UnbindIA() + CopySubresourceRegion into
// pPrivateOutputBuf (private per-instance UAV VB) — draw path stays single-CS safe.
struct MeshDeformBatchEnqueue
{
	void*                     pModelKey;        // CGrannyModel* — same mesh instances batch together
	ID3D11ShaderResourceView* pInputSRV;        // structured SRV with MeshDeformInVert data
	UINT                      vertexCount;
	const Matrix*             pBones;           // bone palette (up to MESH_DEFORM_BATCH_BONES entries)
	int                       boneCount;
	ID3D11Buffer*             pPrivateOutputBuf; // per-instance UAV VB — Flush copies slice here
	ID3D11UnorderedAccessView* pPrivateOutputUAV; // solo-fallback path if mega Flush fails
	ID3D11Buffer**            ppOutBuffer;       // set by Flush to pPrivateOutputBuf (offset 0)
	UINT*                     pOutByteOffset;    // set to 0 after Flush
	UINT*                     pOutGeneration;    // set to current frame gen by Flush
	bool*                     pOutHasValid;      // set true after private UAV has skinned verts
	bool*                     pBonePaletteDirty; // cleared by Flush on success (skip re-queue)
};

#endif // ENABLE_MESH_DEFORM_CS_BATCHED
#endif // ENABLE_MESH_DEFORM_CS
