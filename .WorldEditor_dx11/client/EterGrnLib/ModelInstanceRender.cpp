#include "StdAfx.h"
#include "../eterlib/ShaderManager.h"
#include "../eterlib/ShaderInit.h"
#include "ModelInstance.h"
#include "Model.h"
#include <map>

// Returns false when pose/composites are missing — caller must skip skinned draw
// (otherwise SetBoneMatrices memcpy reads freed/mismatched bone memory → AV).
static bool UploadBoneMatricesToGPU(granny_model_instance* pModelInstance, granny_world_pose* pWorldPose, int maxBoneIndexHint = -1)
{
	if (!pModelInstance || !pWorldPose)
		return false;

	granny_matrix_4x4* pgrnCompositeMatrices = GrannyGetWorldPoseComposite4x4Array(pWorldPose);
	if (!pgrnCompositeMatrices)
		return false;

	// Hair/weapon share the parent's world pose. Array size is the POSE bone count,
	// not the attachment's source skeleton (can differ → memcpy AV on logout storms).
	int boneCount = GrannyGetWorldPoseBoneCount(pWorldPose);
	if (boneCount <= 0)
	{
		granny_skeleton* pgrnSkeleton = GrannyGetSourceSkeleton(pModelInstance);
		if (!pgrnSkeleton || pgrnSkeleton->BoneCount <= 0)
			return false;
		boneCount = pgrnSkeleton->BoneCount;
	}

	// Always upload FULL skeleton — truncating with maxHint left high bone
	// indices on identity/stale CB (map trees / VS skin explode).
	(void)maxBoneIndexHint;

	if (boneCount > MAX_BONES)
		boneCount = MAX_BONES;

	SHADERMANAGER.SetBoneMatrices((const Matrix*)pgrnCompositeMatrices, boneCount);
	return true;
}

#ifdef _TEST

#include "../eterlib/GrpScreen.h"

void Granny_RenderBoxBones(const granny_skeleton* pkGrnSkeleton, const granny_world_pose* pkGrnWorldPose, const Matrix& matBase)
{
	Matrix matWorld;
	CScreen screen;
	for (int iBone = 0; iBone != pkGrnSkeleton->BoneCount; ++iBone)
	{
		const granny_bone& rkGrnBone = pkGrnSkeleton->Bones[iBone];
		const Matrix* c_matBone=(const Matrix*)GrannyGetWorldPose4x4(pkGrnWorldPose, iBone);

		MatrixMultiply(&matWorld, c_matBone, &matBase);

		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &matWorld);
		screen.RenderBox3d(-5.0f, -5.0f, -5.0f, 5.0f, 5.0f, 5.0f);
	}
}

#endif

void CGrannyModelInstance::DeformNoSkin(const Matrix * c_pWorldMatrix)
{
	if (IsEmpty() || !m_pgrnModelInstance)
		return;

	UpdateWorldPose();
	UpdateWorldMatrices(c_pWorldMatrix);
}

void CGrannyModelInstance::DeformNoSkinStatic(const Matrix * c_pWorldMatrix)
{
	if (IsEmpty() || !m_pgrnModelInstance)
		return;

	// Sample rest/bind pose once; later frames only rebuild meshMatrices from world.
	// Do NOT SetMotionAtEnd here — it broke spawned metin visibility (wrong bone/world).
	if (!m_bRestWorldPoseReady)
	{
		UpdateWorldPose();
		m_bRestWorldPoseReady = true;
	}
	UpdateWorldMatrices(c_pWorldMatrix);
}

///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////
//// Render - GPU Skinning Only (DX11)
///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

// With One Texture
void CGrannyModelInstance::RenderWithOneTexture()
{
	if (IsEmpty())
		return;

	SHADERMANAGER.SetMeshTextureAlphaEnabled(false);

#ifdef _TEST
	Granny_RenderBoxBones(GrannyGetSourceSkeleton(m_pgrnModelInstance), m_pgrnWorldPose, TEST_matWorld);
	if (GetAsyncKeyState('P'))
		Tracef("render %x", m_pgrnModelInstance);
	return;
#endif

	// Sash ribbon (CS→mesh_ps): cascade receive self-shadows half the cloth
	// depending on camera orbit. Kill receive for the whole MI (spec + diffuse).
	const bool bSashNoCascade = m_bSashMountPoseFix;
	const float fSavedShadowOp = bSashNoCascade ? SHADERMANAGER.GetShadowOpacity() : 0.0f;
	if (bSashNoCascade)
	{
		SHADERMANAGER.SetShadowOpacity(0.0f);
		SHADERMANAGER.CommitChanges();
	}

	ID3D11Buffer* lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
#ifdef ENABLE_MESH_DEFORM_CS
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	ClearStaleMeshDeformBatchIfNeeded();
#endif
#endif
	if (!m_bSkipDeformMeshRender)
	{
#ifdef ENABLE_MESH_DEFORM_CS
		// Solo CS miss (batch flush OOM / SkipCS without VS_INST) → sync deform once.
		// Without this PART_MAIN goes invisible while hair (always solo CS) still draws.
		if (m_bMeshDeformCSReady && !m_bMeshDeformCSHasValidOutput && !m_bSkipMeshDeformCS)
			ForceDispatchMeshDeformCS();
		ID3D11Buffer* lpd3dMeshDeformCSBuf = __GetMeshDeformCSOutputBuffer();
		if (lpd3dMeshDeformCSBuf)
		{
			BeginShaderMeshRender(false);
			SHADERMANAGER.SetVertexBuffer(0, lpd3dMeshDeformCSBuf, sizeof(TPNTVertex)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				, __GetMeshDeformCSVertexByteOffset()
#endif
				);
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			EndShaderMeshRender();
		}
		else
#endif
		{
			ID3D11Buffer* lpd3dSkinnedVtxBuf = __GetSkinnedD3DVertexBuffer();
			if (lpd3dSkinnedVtxBuf &&
				UploadBoneMatricesToGPU(m_pgrnModelInstance, __GetWorldPosePtr(), __GetMaxBoneIndex()))
			{
				SHADERMANAGER.BeginMeshSkinned();
				SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
				SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
				SHADERMANAGER.CommitChanges();

				SHADERMANAGER.SetVertexBuffer(0, lpd3dSkinnedVtxBuf, sizeof(TSkinnedVertex));
				RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);

				SHADERMANAGER.End();
			}
		}
	}

	if (lpd3dRigidPNTVtxBuf && !m_bSkipRigidMeshRender)
	{
		BeginShaderMeshRender(false);
		SHADERMANAGER.SetVertexBuffer(0, lpd3dRigidPNTVtxBuf,
			(m_pModel && m_pModel->GetLayoutType() == INPUT_LAYOUT_PNT2)
				? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex));
		RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		EndShaderMeshRender();
	}

	if (bSashNoCascade)
	{
		SHADERMANAGER.SetShadowOpacity(fSavedShadowOp);
		SHADERMANAGER.CommitChanges();
	}
}

void CGrannyModelInstance::BlendRenderWithOneTexture()
{
	if (IsEmpty())
		return;

	SHADERMANAGER.SetMeshTextureAlphaEnabled(true);

	const bool bSashNoCascade = m_bSashMountPoseFix;
	const float fSavedShadowOp = bSashNoCascade ? SHADERMANAGER.GetShadowOpacity() : 0.0f;
	if (bSashNoCascade)
	{
		SHADERMANAGER.SetShadowOpacity(0.0f);
		SHADERMANAGER.CommitChanges();
	}

	ID3D11Buffer* lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
#ifdef ENABLE_MESH_DEFORM_CS
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	ClearStaleMeshDeformBatchIfNeeded();
#endif
#endif
	if (!m_bSkipDeformMeshRender)
	{
#ifdef ENABLE_MESH_DEFORM_CS
		if (m_bMeshDeformCSReady && !m_bMeshDeformCSHasValidOutput && !m_bSkipMeshDeformCS)
			ForceDispatchMeshDeformCS();
		ID3D11Buffer* lpd3dMeshDeformCSBuf = __GetMeshDeformCSOutputBuffer();
		if (lpd3dMeshDeformCSBuf)
		{
			BeginShaderMeshRender(false);
			if (!SHADERMANAGER.IsWorldPropMeshMode())
				SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
			SHADERMANAGER.SetVertexBuffer(0, lpd3dMeshDeformCSBuf, sizeof(TPNTVertex)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				, __GetMeshDeformCSVertexByteOffset()
#endif
				);
			RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
			EndShaderMeshRender();
		}
		else
#endif
		{
			ID3D11Buffer* lpd3dSkinnedVtxBuf = __GetSkinnedD3DVertexBuffer();
			if (lpd3dSkinnedVtxBuf &&
				UploadBoneMatricesToGPU(m_pgrnModelInstance, __GetWorldPosePtr(), __GetMaxBoneIndex()))
			{
				SHADERMANAGER.BeginMeshSkinned();
				if (!SHADERMANAGER.IsWorldPropMeshMode())
					SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
				SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
				SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
				SHADERMANAGER.CommitChanges();

				SHADERMANAGER.SetVertexBuffer(0, lpd3dSkinnedVtxBuf, sizeof(TSkinnedVertex));
				RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
				SHADERMANAGER.End();
			}
		}
	}

	// Rigid meshes use regular mesh shader
	if (lpd3dRigidPNTVtxBuf && !m_bSkipRigidMeshRender)
	{
		BeginShaderMeshRender(false);
		if (!SHADERMANAGER.IsWorldPropMeshMode())
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
		SHADERMANAGER.SetVertexBuffer(0, lpd3dRigidPNTVtxBuf,
			(m_pModel && m_pModel->GetLayoutType() == INPUT_LAYOUT_PNT2)
				? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex));
		RenderMeshNodeListWithOneTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
		EndShaderMeshRender();
	}

	if (bSashNoCascade)
	{
		SHADERMANAGER.SetShadowOpacity(fSavedShadowOp);
		SHADERMANAGER.CommitChanges();
	}

	SHADERMANAGER.SetMeshTextureAlphaEnabled(false);
}

// With Two Texture (Shadow Receiving)
void CGrannyModelInstance::RenderWithTwoTexture()
{
	if (IsEmpty())
		return;

	const bool bSashNoCascade = m_bSashMountPoseFix;
	const float fSavedShadowOp = bSashNoCascade ? SHADERMANAGER.GetShadowOpacity() : 0.0f;
	if (bSashNoCascade)
	{
		SHADERMANAGER.SetShadowOpacity(0.0f);
		SHADERMANAGER.CommitChanges();
	}

	ID3D11Buffer* lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
#ifdef ENABLE_MESH_DEFORM_CS
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	ClearStaleMeshDeformBatchIfNeeded();
#endif
	ID3D11Buffer* lpd3dMeshDeformCSBuf = __GetMeshDeformCSOutputBuffer();
	if (lpd3dMeshDeformCSBuf)
	{
		BeginShaderMeshRender(false);
		SetShaderTwoTextureBlend(true);
		SHADERMANAGER.SetVertexBuffer(0, lpd3dMeshDeformCSBuf, sizeof(TPNTVertex)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			, __GetMeshDeformCSVertexByteOffset()
#endif
			);
		RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		SetShaderTwoTextureBlend(false);
		EndShaderMeshRender();
	}
	else
#endif
	{
		ID3D11Buffer* lpd3dSkinnedVtxBuf = __GetSkinnedD3DVertexBuffer();
		if (lpd3dSkinnedVtxBuf &&
			UploadBoneMatricesToGPU(m_pgrnModelInstance, __GetWorldPosePtr(), __GetMaxBoneIndex()))
		{
			SHADERMANAGER.BeginMeshSkinned();
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
			SetShaderTwoTextureBlend(true);
			SHADERMANAGER.CommitChanges();

			SHADERMANAGER.SetVertexBuffer(0, lpd3dSkinnedVtxBuf, sizeof(TSkinnedVertex));
			RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);

			SetShaderTwoTextureBlend(false);
			SHADERMANAGER.End();
		}
	}

	// Rigid meshes use regular mesh shader
	if (lpd3dRigidPNTVtxBuf)
	{
		BeginShaderMeshRender(false);
		SetShaderTwoTextureBlend(true);
		SHADERMANAGER.SetVertexBuffer(0, lpd3dRigidPNTVtxBuf,
			(m_pModel && m_pModel->GetLayoutType() == INPUT_LAYOUT_PNT2)
				? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex));
		RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
		SetShaderTwoTextureBlend(false);
		EndShaderMeshRender();
	}

	if (bSashNoCascade)
	{
		SHADERMANAGER.SetShadowOpacity(fSavedShadowOp);
		SHADERMANAGER.CommitChanges();
	}
}

void CGrannyModelInstance::BlendRenderWithTwoTexture()
{
	if (IsEmpty())
		return;

	const bool bSashNoCascade = m_bSashMountPoseFix;
	const float fSavedShadowOp = bSashNoCascade ? SHADERMANAGER.GetShadowOpacity() : 0.0f;
	if (bSashNoCascade)
	{
		SHADERMANAGER.SetShadowOpacity(0.0f);
		SHADERMANAGER.CommitChanges();
	}

	ID3D11Buffer* lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
#ifdef ENABLE_MESH_DEFORM_CS
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	ClearStaleMeshDeformBatchIfNeeded();
#endif
	ID3D11Buffer* lpd3dMeshDeformCSBuf = __GetMeshDeformCSOutputBuffer();
	if (lpd3dMeshDeformCSBuf)
	{
		BeginShaderMeshRender(false);
		SetShaderTwoTextureBlend(true);
		SHADERMANAGER.SetVertexBuffer(0, lpd3dMeshDeformCSBuf, sizeof(TPNTVertex)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			, __GetMeshDeformCSVertexByteOffset()
#endif
			);
		RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
		SetShaderTwoTextureBlend(false);
		EndShaderMeshRender();
	}
	else
#endif
	{
		ID3D11Buffer* lpd3dSkinnedVtxBuf = __GetSkinnedD3DVertexBuffer();
		if (lpd3dSkinnedVtxBuf &&
			UploadBoneMatricesToGPU(m_pgrnModelInstance, __GetWorldPosePtr(), __GetMaxBoneIndex()))
		{
			SHADERMANAGER.BeginMeshSkinned();
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
			SetShaderTwoTextureBlend(true);
			SHADERMANAGER.CommitChanges();

			SHADERMANAGER.SetVertexBuffer(0, lpd3dSkinnedVtxBuf, sizeof(TSkinnedVertex));
			RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);

			SetShaderTwoTextureBlend(false);
			SHADERMANAGER.End();
		}
	}

	// Rigid meshes use regular mesh shader
	if (lpd3dRigidPNTVtxBuf)
	{
		BeginShaderMeshRender(false);
		SetShaderTwoTextureBlend(true);
		SHADERMANAGER.SetVertexBuffer(0, lpd3dRigidPNTVtxBuf,
			(m_pModel && m_pModel->GetLayoutType() == INPUT_LAYOUT_PNT2)
				? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex));
		RenderMeshNodeListWithTwoTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
		SetShaderTwoTextureBlend(false);
		EndShaderMeshRender();
	}

	if (bSashNoCascade)
	{
		SHADERMANAGER.SetShadowOpacity(fSavedShadowOp);
		SHADERMANAGER.CommitChanges();
	}
}

// Without Texture (used for shadow map rendering)
void CGrannyModelInstance::RenderWithoutTexture()
{
	if (IsEmpty())
		return;

	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.SetShaderResource(1, nullptr);

	ID3D11Buffer* lpd3dRigidPNTVtxBuf = m_pModel->GetPNTD3DVertexBuffer();
#ifdef ENABLE_MESH_DEFORM_CS
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	ClearStaleMeshDeformBatchIfNeeded();
#endif
	ID3D11Buffer* lpd3dMeshDeformCSBuf = __GetMeshDeformCSOutputBuffer();
#endif
	ID3D11Buffer* lpd3dSkinnedVtxBuf = __GetSkinnedD3DVertexBuffer();

	EShaderType currentShader = SHADERMANAGER.GetCurrentShader();
	bool bShadowMode = (currentShader == SHADER_SHADOW || currentShader == SHADER_SHADOW_SKINNED || currentShader == SHADER_SHADOW_VTF);
#ifdef ENABLE_ENTITY_OUTLINE
	if (s_bOutlineMaskRender)
	{
#ifdef ENABLE_MESH_DEFORM_CS
		if (lpd3dMeshDeformCSBuf)
		{
			SHADERMANAGER.BeginOutlineMask();
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_PNT);
			SHADERMANAGER.SetVertexBuffer(0, lpd3dMeshDeformCSBuf, sizeof(TPNTVertex)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			, __GetMeshDeformCSVertexByteOffset()
#endif
			);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
			SHADERMANAGER.End();
		}
		else
#endif
		if (lpd3dSkinnedVtxBuf &&
			UploadBoneMatricesToGPU(m_pgrnModelInstance, __GetWorldPosePtr(), __GetMaxBoneIndex()))
		{
			// Same VS/bones as the visible character. shadow_skinned_vs left the
			// body mask in bind-pose / offset space while rigid attachments (weapon) were fine.
			SHADERMANAGER.BeginMeshSkinned();
			SHADERMANAGER.SetOutlineMaskPass(true);
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
			SHADERMANAGER.CommitChanges();
			SHADERMANAGER.SetVertexBuffer(0, lpd3dSkinnedVtxBuf, sizeof(TSkinnedVertex));
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
			SHADERMANAGER.SetOutlineMaskPass(false);
			SHADERMANAGER.End();
		}
		if (lpd3dRigidPNTVtxBuf)
		{
			SHADERMANAGER.BeginOutlineMask();
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_PNT);
			SHADERMANAGER.SetVertexBuffer(0, lpd3dRigidPNTVtxBuf,
			(m_pModel && m_pModel->GetLayoutType() == INPUT_LAYOUT_PNT2)
				? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex));
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
			SHADERMANAGER.End();
		}
		return;
	}
#endif

	if (bShadowMode)
	{
		// NEVER MeshDeform CS into SM — CS UAV can lag rigid meshMatrices by a
		// frame → double silhouette / tip fleas (hooves + sash). One bone palette
		// feeds DEFORM; sash skips DEFORM (plamblica is RIGID).
		// BeginShadow sets CULL_NONE — two-sided ribbon cards need both faces.
		const bool bSashRigidOnlyShadow = m_bSashMountPoseFix;
		if (!bSashRigidOnlyShadow)
		{
			granny_model_instance* pBoneGrn = m_pgrnModelInstance;
			granny_world_pose* pBonePose = __GetWorldPosePtr();
			if (m_bSkipSharedPoseDeform && m_pkSharedPoseDonor && !m_pkSharedPoseDonor->IsEmpty())
			{
				pBoneGrn = m_pkSharedPoseDonor->GetGrannyModelInstancePtr();
				pBonePose = m_pkSharedPoseDonor->GetWorldPosePtr();
			}
			if (lpd3dSkinnedVtxBuf &&
				UploadBoneMatricesToGPU(pBoneGrn, pBonePose, __GetMaxBoneIndex()))
			{
				SHADERMANAGER.BeginShadowSkinned();
				SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
				SHADERMANAGER.SetAlphaTest(false, 0.0f);
				SHADERMANAGER.SetAlphaTestEnabled(false);
				SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
				SHADERMANAGER.CommitChanges();

				SHADERMANAGER.SetVertexBuffer(0, lpd3dSkinnedVtxBuf, sizeof(TSkinnedVertex));
				RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
				RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
			}
		}

		if (lpd3dRigidPNTVtxBuf && !ms_bShadowSkipRigid)
		{
			SHADERMANAGER.BeginShadow();
			SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_PNT);
			SHADERMANAGER.SetAlphaTest(false, 0.0f);
			SHADERMANAGER.SetAlphaTestEnabled(false);
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
			SHADERMANAGER.SetVertexBuffer(0, lpd3dRigidPNTVtxBuf,
			(m_pModel && m_pModel->GetLayoutType() == INPUT_LAYOUT_PNT2)
				? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex));
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
		}
	}
	else
	{
		// Normal rendering (not shadow map)
#ifdef ENABLE_MESH_DEFORM_CS
		if (lpd3dMeshDeformCSBuf)
		{
			BeginShaderMeshRender(false);
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetVertexBuffer(0, lpd3dMeshDeformCSBuf, sizeof(TPNTVertex)
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			, __GetMeshDeformCSVertexByteOffset()
#endif
			);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
			EndShaderMeshRender();
		}
		else
#endif
		if (lpd3dSkinnedVtxBuf &&
			UploadBoneMatricesToGPU(m_pgrnModelInstance, __GetWorldPosePtr(), __GetMaxBoneIndex()))
		{
			SHADERMANAGER.BeginMeshSkinned();
			SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
			SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_SKINNED);
			SHADERMANAGER.CommitChanges();

			SHADERMANAGER.SetVertexBuffer(0, lpd3dSkinnedVtxBuf, sizeof(TSkinnedVertex));
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_DEFORM, CGrannyMaterial::TYPE_BLEND_PNT);
			SHADERMANAGER.End();
		}

		if (lpd3dRigidPNTVtxBuf)
		{
			BeginShaderMeshRender(false);
			SHADERMANAGER.SetVertexBuffer(0, lpd3dRigidPNTVtxBuf,
			(m_pModel && m_pModel->GetLayoutType() == INPUT_LAYOUT_PNT2)
				? (UINT)sizeof(TPNT2Vertex) : (UINT)sizeof(TPNTVertex));
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT);
			RenderMeshNodeListWithoutTexture(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT);
			EndShaderMeshRender();
		}
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////
//// Render Mesh List
///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

// With One Texture
void CGrannyModelInstance::RenderMeshNodeListWithOneTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	ID3D11Buffer* lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode * pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

	SHADERMANAGER.SetIndexBuffer(lpd3dIdxBuf, m_pModel->GetIndexFormat(), 0);

	while (pMeshNode)
	{
		const CGrannyMesh * pMesh = pMeshNode->pMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		SetShaderWorldMatrix(&m_meshMatrices[pMeshNode->iMesh]);

		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();
		// Merge contiguous tri-groups that share the same material — one DrawIndexed
		// instead of N (depth pass already did this; color path was the submit bottleneck).
		while (pTriGroupNode)
		{
			CGrannyMaterial& rkMtrl = m_kMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);
			const DWORD mtrlIndex = pTriGroupNode->mtrlIndex;
			const int startIdx = pTriGroupNode->idxPos;
			int endIdx = pTriGroupNode->idxPos + pTriGroupNode->triCount * 3;
			int faceSum = pTriGroupNode->triCount;

			const CGrannyMesh::TTriGroupNode* pNext = pTriGroupNode->pNextTriGroupNode;
			while (pNext && pNext->idxPos == endIdx && pNext->mtrlIndex == mtrlIndex)
			{
				endIdx = pNext->idxPos + pNext->triCount * 3;
				faceSum += pNext->triCount;
				pNext = pNext->pNextTriGroupNode;
			}

			ms_faceCount += faceSum;
			rkMtrl.ApplyRenderState();
			// Opaque depth + never CULL_BACK on sash/weapon (armor showed through ribbons).
			SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
			SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
			if (rkMtrl.IsSpecularEnable() && !CGrannyMaterial::IsForceDiffuseOnly())
			{
				rkMtrl.BindSphereMap();
				SHADERMANAGER.LockPcMeshSpecular();
				SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
				SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
				SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
				if (!SHADERMANAGER.IsWorldPropMeshMode())
					SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
			}
			else if (rkMtrl.IsSpecularEnable() || rkMtrl.GetType() == CGrannyMaterial::TYPE_BLEND_PNT)
			{
				if (!SHADERMANAGER.IsWorldPropMeshMode())
					SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
			}
			else if (CGrannyMaterial::IsForceDiffuseOnly())
			{
				// Solo CS enemies: re-assert after Apply — BeginMesh can race materials
				// and leave mesh_ps without ForceDiffuseOnly (brown→black vs VS_INST).
				SHADERMANAGER.SetShaderResource(6, NULL);
				SHADERMANAGER.SetSpecularColor(0.0f, 0.0f, 0.0f);
				SHADERMANAGER.SetSpecularTune(0.0f, -1.0f);
				SHADERMANAGER.SetSpecularPower(0.0f);
			}
			SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, vtxCount, startIdx, faceSum, vtxMeshBasePos);
			rkMtrl.RestorePipelineState();

			pTriGroupNode = pNext;
		}

		pMeshNode = pMeshNode->pNextMeshNode;
	}
}

// With Two Texture
void CGrannyModelInstance::RenderMeshNodeListWithTwoTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	ID3D11Buffer* lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode * pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

	bool bShadowMode = SHADERMANAGER.IsTwoTextureBlendEnabled();

	SHADERMANAGER.SetIndexBuffer(lpd3dIdxBuf, m_pModel->GetIndexFormat(), 0);

	while (pMeshNode)
	{
		const CGrannyMesh * pMesh = pMeshNode->pMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		SetShaderWorldMatrix(&m_meshMatrices[pMeshNode->iMesh]);

		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();
		while (pTriGroupNode)
		{
			const CGrannyMaterial& rkMtrl = m_kMtrlPal.GetMaterialRef(pTriGroupNode->mtrlIndex);

			ms_faceCount += pTriGroupNode->triCount;

			rkMtrl.BindBuildingMaps();
			SHADERMANAGER.SetShaderResource(0, rkMtrl.GetD3DTexture(0));
			if (!bShadowMode)
				SHADERMANAGER.SetShaderResource(1, rkMtrl.GetD3DTexture(1));
			SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, vtxCount, pTriGroupNode->idxPos, pTriGroupNode->triCount, vtxMeshBasePos);
			pTriGroupNode = pTriGroupNode->pNextTriGroupNode;
		}

		pMeshNode = pMeshNode->pNextMeshNode;
	}
}

// Without Texture (shadow / outline mask — no material binds)
void CGrannyModelInstance::RenderMeshNodeListWithoutTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType)
{
	assert(m_pModel != NULL);

	ID3D11Buffer* lpd3dIdxBuf = m_pModel->GetD3DIndexBuffer();
	assert(lpd3dIdxBuf != NULL);

	const CGrannyModel::TMeshNode * pMeshNode = m_pModel->GetMeshNodeList(eMeshType, eMtrlType);

	SHADERMANAGER.SetIndexBuffer(lpd3dIdxBuf, m_pModel->GetIndexFormat(), 0);

	while (pMeshNode)
	{
		const CGrannyMesh * pMesh = pMeshNode->pMesh;
		int vtxMeshBasePos = pMesh->GetVertexBasePosition();

		SetShaderWorldMatrix(&m_meshMatrices[pMeshNode->iMesh]);

		const CGrannyMesh::TTriGroupNode* pTriGroupNode = pMesh->GetTriGroupNodeList(eMtrlType);
		int vtxCount = pMesh->GetVertexCount();

		// Merge contiguous tri-groups into one DrawIndexed (depth pass has no per-material state).
		while (pTriGroupNode)
		{
			const int startIdx = pTriGroupNode->idxPos;
			int endIdx = pTriGroupNode->idxPos + pTriGroupNode->triCount * 3;
			int faceSum = pTriGroupNode->triCount;
			const CGrannyMesh::TTriGroupNode* pNext = pTriGroupNode->pNextTriGroupNode;
			while (pNext && pNext->idxPos == endIdx)
			{
				endIdx = pNext->idxPos + pNext->triCount * 3;
				faceSum += pNext->triCount;
				pNext = pNext->pNextTriGroupNode;
			}

			ms_faceCount += faceSum;
			SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, vtxCount, startIdx, faceSum, vtxMeshBasePos);
			pTriGroupNode = pNext;
		}

		pMeshNode = pMeshNode->pNextMeshNode;
	}
}

#ifdef ENABLE_ENTITY_OUTLINE
const Matrix* CGrannyModelInstance::s_pOutlineExtraTransform = nullptr;
bool CGrannyModelInstance::s_bOutlineMaskRender = false;
#endif

