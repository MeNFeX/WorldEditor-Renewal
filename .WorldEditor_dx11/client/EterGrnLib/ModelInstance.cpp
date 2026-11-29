#include "StdAfx.h"
#include "ModelInstance.h"
#include "Model.h"
#include "../EterLib/ResourceManager.h"

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
DWORD ANIFPS_MIN = 60;
DWORD ANIFPS_MAX = 120;
#endif

bool CGrannyModelInstance::ms_bShadowSkipRigid = false;

CGrannyModel* CGrannyModelInstance::GetModel()
{
	return m_pModel;
}

void CGrannyModelInstance::SetMaterialImagePointer(const char* c_szImageName, CGraphicImage* pImage)
{
	m_kMtrlPal.SetMaterialImagePointer(c_szImageName, pImage);
}

void CGrannyModelInstance::SetMaterialData(const char* c_szImageName, const SMaterialData& c_rkMaterialData)
{
	m_kMtrlPal.SetMaterialData(c_szImageName, c_rkMaterialData);
}

void CGrannyModelInstance::SetSpecularInfo(const char* c_szMtrlName, BOOL bEnable, float fPower)
{
	m_kMtrlPal.SetSpecularInfo(c_szMtrlName, bEnable, fPower);
}

void CGrannyModelInstance::SetLocalTime(float fLocalTime)
{
	m_fLocalTime = fLocalTime;
}

int CGrannyModelInstance::ResetLocalTime()
{
	m_fLocalTime = 0.0f;
	return 0;
}

float CGrannyModelInstance::GetLocalTime()
{
	return m_fLocalTime;
}

void CGrannyModelInstance::SetParentModelInstance(const CGrannyModelInstance* c_pParentModelInstance, const char * c_szBoneName)
{
	int iBoneIndex;
	if (!c_pParentModelInstance->GetBoneIndexByName(c_szBoneName, &iBoneIndex))
		return;

	SetParentModelInstance(c_pParentModelInstance, iBoneIndex);
}

void CGrannyModelInstance::SetParentModelInstance(const CGrannyModelInstance* c_pParentModelInstance, int iBone)
{
	// Mount saddle attach/detach changes the Granny sample space. Keeping a
	// prior MeshDeform CS UAV (HasValidOutput) skins old saddle-space verts
	// against the new foot world matrix → spike explode on some GPUs after
	// dismount (rigid hair/weapon OK — they don't use that CS buffer).
	if (mc_pParentInstance == c_pParentModelInstance && m_iParentBoneIndex == iBone)
	{
		// Same link — no-op. Dismount/Refresh used to Invalidate+MarkPoseDirty here
		// on every SoftLOD RefreshAttached → CS rebuild ping-pong (foot vibrate).
		// Callers that change attach space must Invalidate explicitly.
		return;
	}

	mc_pParentInstance = c_pParentModelInstance;
	m_iParentBoneIndex = iBone;
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
	MarkPoseDirty();
#endif
#ifdef ENABLE_MESH_DEFORM_CS
	InvalidateMeshDeformCSOutput();
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	// Attached sash/weapon: private CS only — batch ping-pong vs private UAV
	// after saddle detach made meshes vibrate every few frames.
	ClearMeshDeformBatchBinding();
	m_bMeshDeformBatchAllowed = (c_pParentModelInstance == nullptr);
#endif
#endif
}

bool CGrannyModelInstance::IsEmpty()
{
	if (m_pModel)
	{
		// NO_MESH_BUG_FIX
		if (!m_meshMatrices)
			return true;
		// END_OF_NO_MESH_BUG_FIX
		return false;
	}

	return true;
}

bool CGrannyModelInstance::CreateDeviceObjects()
{
	__CreateDynamicVertexBuffer();

	return true;
}

void CGrannyModelInstance::DestroyDeviceObjects()
{
	__DestroyDynamicVertexBuffer();
}

void CGrannyModelInstance::__Initialize()
{
	if (m_pModel)
	{
		m_pModel->Release();
	}
	m_pModel = NULL;
	mc_pParentInstance = NULL;
	m_iParentBoneIndex = 0;
	m_fAttachEaseZ = 0.0f;

	m_pgrnModelInstance = NULL;

	// WORK
	m_pgrnWorldPoseReal = NULL;
	// END_OF_WORK

	// TEST
	// m_pgrnWorldPose = NULL;
	m_ppkSkeletonInst = NULL;
	// END_OF_TEST

	m_bRestWorldPoseReady = false;
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
	m_bPoseDirty = true;
	m_bPoseBakeAllowed = false;
	m_pPoseBakeTable = nullptr;
	m_pPoseBakeKeyModel = nullptr;
	m_pPoseBakeKeyAni = nullptr;
	m_fPoseBakeLocalTime = 0.0f;
	m_bPreSampleFreePending = false;
	m_dwAttachPreSampleFrame = 0;
	m_bBonePaletteDirty = true;
	m_dwBoneUploadPoseFrame = 0xffffffff;
	m_matLastBoneUploadWorld.SetIdentity();
	m_matLastDeformWorld.SetIdentity();
	m_bLastDeformWorldValid = false;
#endif

	m_meshMatrices = NULL;
	m_pgrnCtrl = NULL;
	m_pgrnAni = NULL;

	m_dwOldUpdateFrame=0;

	m_nLocalMaxBoneIndex = 0;
	m_bHasLocalSkinnedVB = false;
	m_bSkipDeformMeshRender = false;
	m_bSkipRigidMeshRender = false;
	m_bSashMountPoseFix = false;
	m_bAttachBoneDonor = false;
	m_bSkipSharedPoseDeform = false;
	m_bWaitAtlasHint = false;
	m_bWaitAtlasMount = false;
	m_uWaitAtlasModelKey = 0;
	m_dwWaitAtlasMotionKey = 0;
	m_fWaitAtlasCycleLen = 0.0f;
	m_pkSharedPoseDonor = nullptr;
#ifdef ENABLE_MESH_DEFORM_CS
	m_pMeshDeformInputBuf = nullptr;
	m_pMeshDeformInputSRV = nullptr;
	m_pMeshDeformOutputBuf = nullptr;
	m_pMeshDeformOutputUAV = nullptr;
	m_uMeshDeformVertexCount = 0;
	m_bMeshDeformCSReady = false;
	m_bMeshDeformCSPending = false;
	m_bMeshDeformCSHasValidOutput = false;
	m_bSkipMeshDeformCS = false;
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT \
	&& defined(ENABLE_PERF_MESH_DEFORM_SHARED_INPUT) && ENABLE_PERF_MESH_DEFORM_SHARED_INPUT
	m_bMeshDeformInputShared = false;
	m_uMeshDeformSharedKey = 0;
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	m_pMeshDeformBatchOutputBuf = nullptr;
	m_uMeshDeformBatchByteOffset = 0;
	m_uMeshDeformBatchGen = 0;
	m_bMeshDeformBatchAllowed = false;
#endif
#endif
}

CGrannyModelInstance::CGrannyModelInstance()
{
	m_pModel = NULL;
	__Initialize();
}

CGrannyModelInstance::~CGrannyModelInstance()
{
	Clear();
}

CDynamicPool<CGrannyModelInstance> CGrannyModelInstance::ms_kPool;

#ifdef ENABLE_MESH_DEFORM_CS
bool CGrannyModelInstance::ms_bDeferMeshDeformCS = false;
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
CGrannyModelInstance::MeshDeformBatchDiagFn CGrannyModelInstance::ms_pfnBatchDiag = nullptr;
#endif
#endif

#ifdef ENABLE_DEBUG_OVERLAY
int CGrannyModelInstance::ms_iActiveInstanceCount = 0;
int CGrannyModelInstance::ms_iDeformVertexSum = 0;
#endif

CGrannyModelInstance* CGrannyModelInstance::New()
{
#ifdef ENABLE_DEBUG_OVERLAY
	++ms_iActiveInstanceCount;
#endif
	return ms_kPool.Alloc();
}

void CGrannyModelInstance::Delete(CGrannyModelInstance* pkInst)
{
#ifdef ENABLE_DEBUG_OVERLAY
	--ms_iActiveInstanceCount;
#endif
	pkInst->Clear();
	ms_kPool.Free(pkInst);
}

void CGrannyModelInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

int CGrannyModelInstance::GetMeshCount() const
{
	if (!m_pModel)
		return 0;
	return m_pModel->GetMeshCount();
}

bool CGrannyModelInstance::HasRigidMeshes() const
{
	if (!m_pModel || !m_pModel->GetPNTD3DVertexBuffer())
		return false;
	// Hybrid skinned+rigid models (Soldat Demon body+scythe) have HasGPUSkinning=true
	// but still own rigid mesh nodes — do NOT require !HasGPUSkinning.
	return m_pModel->GetMeshNodeList(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_DIFFUSE_PNT) != nullptr
		|| m_pModel->GetMeshNodeList(CGrannyMesh::TYPE_RIGID, CGrannyMaterial::TYPE_BLEND_PNT) != nullptr;
}

bool CGrannyModelInstance::GetDeformedMeshWorldMatrix(int iMesh, const Matrix** ppMatrix) const
{
	if (!ppMatrix || !m_meshMatrices || !m_pModel)
		return false;

	if (iMesh < 0 || iMesh >= m_pModel->GetMeshCount())
		return false;

	*ppMatrix = reinterpret_cast<const Matrix*>(&m_meshMatrices[iMesh]);
	return true;
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
