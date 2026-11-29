#include "StdAfx.h"
#include "LODController.h"
#if defined(ENABLE_PERF_ANIM_CACHE) && ENABLE_PERF_ANIM_CACHE
#include "../PerformanceLib/PerfAnimPolicy.h"
#endif

static float LODHEIGHT_ACTOR		=	500.0f;
static float LODDISTANCE_ACTOR		=	5000.0f;
static float LODDISTANCE_BUILDING	=	16000.0f;

static const float c_fNearLodScale = 3.0f;
static const float c_fFarLodScale = 25.0f;
static const float LOD_APPLY_MAX = 2000.0f;
static const float LOD_APPLY_MIN = 350.0f;

bool ms_isMinLODModeEnable=false;
static DWORD ms_dwCrowdAniFPSCap = 0;
static float ms_fViewFovScale = 1.0f;
static unsigned ms_uCrowdAliveCount = 0;
// Cap CopyMotion storms when many actors cross LOD bands the same frame (enter pack hitch).
static DWORD ms_dwLodSwitchFrame = 0;
static unsigned ms_uLodSwitchesThisFrame = 0;
#ifndef LOD_SWITCH_BUDGET_PER_FRAME
// Enter-plaza hitch: CopyMotion×parts on ~200 remotes. Scale with crowd so SoftLOD
// can leave highest within ~1s (F9 stuck 3.0M tris / locked high under Extreme).
#define LOD_SWITCH_BUDGET_PER_FRAME 160u
#endif
static bool LodSwitchBudgetAllow()
{
	const DWORD now = timeGetTime();
	if (now != ms_dwLodSwitchFrame)
	{
		ms_dwLodSwitchFrame = now;
		ms_uLodSwitchesThisFrame = 0;
	}
	unsigned budget = LOD_SWITCH_BUDGET_PER_FRAME;
	if (ms_uCrowdAliveCount >= 400u)
		budget = 280u;
	else if (ms_uCrowdAliveCount >= 200u)
		budget = 220u;
	if (ms_uLodSwitchesThisFrame >= budget)
		return false;
	++ms_uLodSwitchesThisFrame;
	return true;
}

enum
{
	SHARED_VB_500	= 0,
	SHARED_VB_1000	= 1,
	SHARED_VB_1500	= 2,
	SHARED_VB_2000	= 3,
	SHARED_VB_2500	= 4,
	SHARED_VB_3000	= 5,
	SHARED_VB_3500	= 6,
	SHARED_VB_4000	= 7,
	SHARED_VB_NUM	= 9,
};

static std::vector<CGraphicVertexBuffer*> gs_vbs[SHARED_VB_NUM];

static CGraphicVertexBuffer gs_emptyVB;

#include <time.h>

static CGraphicVertexBuffer* __AllocDeformVertexBuffer(unsigned deformableVertexCount)
{
	if (deformableVertexCount == 0)
		return &gs_emptyVB;

	unsigned capacity	= (((deformableVertexCount-1) / 500) + 1) * 500;
	unsigned index		= (deformableVertexCount-1) / 500;
	if (index < SHARED_VB_NUM)
	{
		std::vector<CGraphicVertexBuffer*>& vbs = gs_vbs[index];
		if (!vbs.empty())
		{
			//TraceError("REUSE %d(%d)", capacity, deformableVertexCount);

			CGraphicVertexBuffer* pkRetVB = vbs.back();
			vbs.pop_back();
			return pkRetVB;
		}
	}

	static time_t base = time(NULL);
	//TraceError("NEW %8d: %d(%d)", time(NULL) - base, capacity, deformableVertexCount);

	CGraphicVertexBuffer* pkNewVB = new CGraphicVertexBuffer;

	if (!pkNewVB->Create(
		capacity,
		INPUT_LAYOUT_PNT,
		D3D11_USAGE_DYNAMIC))
	{
		TraceError("NEW_ERROR %8d: %d(%d)", time(NULL) - base, capacity, deformableVertexCount);
	}

	return pkNewVB;
}

void __FreeDeformVertexBuffer(CGraphicVertexBuffer* pkDelVB)
{
	if (pkDelVB)
	{
		if (pkDelVB == &gs_emptyVB)
			return;

		unsigned index = (pkDelVB->GetVertexCount() - 1) / 500;
		if (index < SHARED_VB_NUM)
		{
			gs_vbs[index].push_back(pkDelVB);
		}
		else
		{
			pkDelVB->Destroy();
			delete pkDelVB;
		}
	}
}

void __ReserveSharedVertexBuffers(unsigned index, unsigned count)
{
	if (index >= SHARED_VB_NUM)
		return;

	unsigned capacity = (index + 1) * 500;

	for (unsigned i = 0; i != count; ++i)
	{
		CGraphicVertexBuffer* pkNewVB = new CGraphicVertexBuffer;
			pkNewVB->Create(
			capacity,
			INPUT_LAYOUT_PNT,
			D3D11_USAGE_DYNAMIC);
		gs_vbs[index].push_back(pkNewVB);
	}
}

void GrannyCreateSharedDeformBuffer()
{
	__ReserveSharedVertexBuffers(SHARED_VB_500, 40);
	__ReserveSharedVertexBuffers(SHARED_VB_1000, 20);
	__ReserveSharedVertexBuffers(SHARED_VB_1500, 20);
	__ReserveSharedVertexBuffers(SHARED_VB_2000, 40);
	__ReserveSharedVertexBuffers(SHARED_VB_3000, 20);
}

void GrannyDestroySharedDeformBuffer()
{
#ifdef _DEBUG
	TraceError("granny_shared_vbs:");
#endif
	for (int i = 0; i != SHARED_VB_NUM; ++i)
	{
		std::vector<CGraphicVertexBuffer*>& vbs = gs_vbs[i];
#ifdef _DEBUG
		TraceError("\t%d: %d", i, vbs.size());
#endif

		std::vector<CGraphicVertexBuffer*>::iterator v;
		for (v = vbs.begin(); v != vbs.end(); ++v)
		{
			CGraphicVertexBuffer* pkEachVB = (*v);
			pkEachVB->Destroy();
			delete pkEachVB;
		}
		vbs.clear();
	}
}

void CGrannyLODController::SetMinLODMode(bool isEnable)
{
	ms_isMinLODModeEnable=isEnable;
}

void CGrannyLODController::SetCrowdAniFPSCap(DWORD dwFps)
{
	ms_dwCrowdAniFPSCap = dwFps;
}

DWORD CGrannyLODController::GetCrowdAniFPSCap()
{
	return ms_dwCrowdAniFPSCap;
}

void CGrannyLODController::SetViewFovScale(float fScale)
{
	if (fScale < 1.0f)
		fScale = 1.0f;
	if (fScale > 4.0f)
		fScale = 4.0f;
	ms_fViewFovScale = fScale;
}

float CGrannyLODController::GetViewFovScale()
{
	return ms_fViewFovScale;
}

void CGrannyLODController::SetCrowdAliveCount(unsigned alive)
{
	ms_uCrowdAliveCount = alive;
}

unsigned CGrannyLODController::GetCrowdAliveCount()
{
	return ms_uCrowdAliveCount;
}

void CGrannyLODController::SetMaterialImagePointer(const char* c_szImageName, CGraphicImage* pImage)
{
	std::deque<CGrannyModelInstance *>::iterator i;
	for (i=m_que_pkModelInst.begin(); i!=m_que_pkModelInst.end(); ++i)
	{
		CGrannyModelInstance* pkModelInst=(*i);
		pkModelInst->SetMaterialImagePointer(c_szImageName, pImage);
	}
}

void CGrannyLODController::SetMaterialData(const char* c_szImageName, const SMaterialData& c_rkMaterialData)
{
	std::deque<CGrannyModelInstance *>::iterator i;
	for (i=m_que_pkModelInst.begin(); i!=m_que_pkModelInst.end(); ++i)
	{
		CGrannyModelInstance* pkModelInst=(*i);
		pkModelInst->SetMaterialData(c_szImageName, c_rkMaterialData);
	}
}

void CGrannyLODController::SetSpecularInfo(const char* c_szMtrlName, BOOL bEnable, float fPower)
{
	std::deque<CGrannyModelInstance *>::iterator i;
	for (i=m_que_pkModelInst.begin(); i!=m_que_pkModelInst.end(); ++i)
	{
		CGrannyModelInstance* pkModelInst=(*i);
		pkModelInst->SetSpecularInfo(c_szMtrlName, bEnable, fPower);
	}
}

CGrannyLODController::CGrannyLODController() :
	m_pCurrentModelInstance(NULL),
	m_bLODLevel(0),
	m_bLockHighestMeshLOD(false),
	m_bCrowdAniCapExempt(false),
	m_bPoseBakeAllowed(false),
	m_pAttachedParentModel(NULL),
	m_fLODDistance(0.0f),
	m_dwLODAniFPS(CGrannyModelInstance::ANIFPS_MAX),
	m_pkSharedDeformableVertexBuffer(NULL)
	/////////////////////////////////////////////////////
{
}

CGrannyLODController::~CGrannyLODController()
{
	__FreeDeformVertexBuffer(m_pkSharedDeformableVertexBuffer);

	Clear();
}

void CGrannyLODController::Clear()
{
	if (m_pAttachedParentModel)
	{
		m_pAttachedParentModel->DetachModelInstance(this);
	}

	m_pCurrentModelInstance = NULL;
	m_pAttachedParentModel = NULL;
	m_bPoseBakeAllowed = false; // re-granted by CInstanceBase::Create for non-PC actors

	std::for_each(m_que_pkModelInst.begin(), m_que_pkModelInst.end(), CGrannyModelInstance::Delete);
	m_que_pkModelInst.clear();

	std::vector<TAttachingModelData>::iterator itor = m_AttachedModelDataVector.begin();
	for (; m_AttachedModelDataVector.end() != itor; ++itor)
	{
		TAttachingModelData & rData = *itor;
		rData.pkLODController->m_pAttachedParentModel = NULL;
	}

	m_AttachedModelDataVector.clear();
}

void CGrannyLODController::AddModel(CGraphicThing * pThing, int iSrcModel, CGrannyLODController * pSkelLODController)
{
	if (!pThing)
		return;

	if (pSkelLODController && pSkelLODController->m_que_pkModelInst.empty())
	{
		assert(!"EMPTY SKELETON(CANNON LINK)");
		return;
	}

	assert(pThing->GetReferenceCount()>=1);

	pThing->AddReference();

	if (pThing->GetModelCount() <= iSrcModel)
	{
		pThing->Release();
		return;
	}
	CGrannyModel * pModel = pThing->GetModelPointer(iSrcModel);
	if (!pModel)
	{
		pThing->Release();
		return;
	}

	CGrannyModelInstance * pModelInstance = CGrannyModelInstance::New();

	__ReserveSharedDeformableVertexBuffer(pModel->GetDeformVertexCount());

	if (pSkelLODController)
	{
		pModelInstance->SetLinkedModelPointer(pModel, m_pkSharedDeformableVertexBuffer, &pSkelLODController->m_pCurrentModelInstance);
	}
	else
	{
		pModelInstance->SetLinkedModelPointer(pModel, m_pkSharedDeformableVertexBuffer, NULL);
	}

	// END_OF_WORK

	if (!m_pCurrentModelInstance)
	{
		m_pCurrentModelInstance = pModelInstance;
		pModelInstance->DeformNoSkin(&ms_matIdentity);

		Vector3 vtMin, vtMax;
		pModelInstance->GetBoundBox(&vtMin, &vtMax);

		float fSize = 0.0f;
		fSize = fMAX(fSize, fabs(vtMin.x - vtMax.x));
		fSize = fMAX(fSize, fabs(vtMin.y - vtMax.y));
		fSize = fMAX(fSize, fabs(vtMin.z - vtMax.z));

		if (fSize<LODHEIGHT_ACTOR)
			SetLODLimits(0.0f, LODDISTANCE_ACTOR);
		else

			SetLODLimits(0.0f, LODDISTANCE_BUILDING);
	}
	else
	{
 		pModelInstance->DeformNoSkin(&ms_matIdentity);
	}

	pThing->Release();

	pModelInstance->SetPoseBakeAllowed(m_bPoseBakeAllowed);
	m_que_pkModelInst.push_front(pModelInstance);
}

void CGrannyLODController::__ReserveSharedDeformableVertexBuffer(DWORD deformableVertexCount)
{
	if (m_pkSharedDeformableVertexBuffer &&
		m_pkSharedDeformableVertexBuffer->GetVertexCount() >= deformableVertexCount)
		return;

	__FreeDeformVertexBuffer(m_pkSharedDeformableVertexBuffer);

	m_pkSharedDeformableVertexBuffer = __AllocDeformVertexBuffer(deformableVertexCount);
}

void CGrannyLODController::AttachModelInstance(CGrannyLODController * pSrcLODController, const char * c_szBoneName)
{
	if (!pSrcLODController)
		return;

	CGrannyModelInstance * pDestInstance = GetModelInstance();
	if (!pDestInstance)
		return;

	// SoftLOD: bind EVERY child MI to current parent. Old path only set
	// GetModelInstance() — dormant sash/weapon LODs kept a stale MAIN/saddle
	// parent and flickered after dismount when the queue rotated.
	bool bAny = false;
	for (std::deque<CGrannyModelInstance*>::iterator it = pSrcLODController->m_que_pkModelInst.begin();
		it != pSrcLODController->m_que_pkModelInst.end(); ++it)
	{
		CGrannyModelInstance* pSrcInstance = *it;
		if (!pSrcInstance)
			continue;
		pSrcInstance->SetParentModelInstance(pDestInstance, c_szBoneName);
		bAny = true;
	}
	if (!bAny)
	{
		CGrannyModelInstance* pSrcInstance = pSrcLODController->GetModelInstance();
		if (!pSrcInstance)
			return;
		pSrcInstance->SetParentModelInstance(pDestInstance, c_szBoneName);
	}

	// Link Parent Data
	pSrcLODController->m_pAttachedParentModel = this;

	// Link Child Data
	std::vector<TAttachingModelData>::iterator itor = m_AttachedModelDataVector.begin();
	for (; m_AttachedModelDataVector.end() != itor;)
	{
		TAttachingModelData & rData = *itor;
		if (pSrcLODController == rData.pkLODController)
		{
			itor = m_AttachedModelDataVector.erase(itor);
		}
		else
		{
			++itor;
		}
	}

	TAttachingModelData AttachingModelData;
	AttachingModelData.pkLODController = pSrcLODController;
	AttachingModelData.strBoneName = c_szBoneName;
	m_AttachedModelDataVector.push_back(AttachingModelData);

	// Parent must resample every Deform — sash/weapon read Spine2/hand live.
	for (std::deque<CGrannyModelInstance*>::iterator it = m_que_pkModelInst.begin();
		it != m_que_pkModelInst.end(); ++it)
	{
		if (*it)
			(*it)->SetAttachBoneDonor(true);
	}
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->SetAttachBoneDonor(true);
}

void CGrannyLODController::DetachModelInstance(CGrannyLODController * pSrcLODController)
{
	if (!pSrcLODController)
		return;

	// SoftLOD keeps multiple ModelInstances in the queue. Only clearing the
	// *current* parent left dormant LODs still saddle-attached — DeformAll
	// then skinned those with a freed/stale horse bone → spike explode on
	// dismount (rigid hair/weapon OK; skinned body uses CS/VS bone path).
	std::deque<CGrannyModelInstance*>::iterator itInst = pSrcLODController->m_que_pkModelInst.begin();
	for (; itInst != pSrcLODController->m_que_pkModelInst.end(); ++itInst)
	{
		CGrannyModelInstance* pSrcInstance = *itInst;
		if (pSrcInstance)
			pSrcInstance->SetParentModelInstance(NULL, 0);
	}

	// Unlink Child Data
	std::vector<TAttachingModelData>::iterator itor = m_AttachedModelDataVector.begin();
	for (; m_AttachedModelDataVector.end() != itor;)
	{
		TAttachingModelData & rData = *itor;
		if (pSrcLODController == rData.pkLODController)
		{
			itor = m_AttachedModelDataVector.erase(itor);
		}
		else
		{
			++itor;
		}
	}

	// Unlink Parent Data
	pSrcLODController->m_pAttachedParentModel = NULL;

	const bool bStillDonor = !m_AttachedModelDataVector.empty();
	for (std::deque<CGrannyModelInstance*>::iterator it = m_que_pkModelInst.begin();
		it != m_que_pkModelInst.end(); ++it)
	{
		if (*it)
			(*it)->SetAttachBoneDonor(bStillDonor);
	}
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->SetAttachBoneDonor(bStillDonor);
}

void CGrannyLODController::SetLODLimits(float /*fNearLOD*/, float fFarLOD)
{
	m_fLODDistance = fFarLOD;
}

void CGrannyLODController::SetLODLevel(BYTE bLodLevel)
{
	assert(m_que_pkModelInst.size() > 0);

	if (m_que_pkModelInst.size() > 0)
		m_bLODLevel	= (BYTE) MIN((int)(m_que_pkModelInst.size() - 1), bLodLevel);
}

void CGrannyLODController::CreateDeviceObjects()
{
	std::for_each(m_que_pkModelInst.begin(),
				  m_que_pkModelInst.end(),
				  CGrannyModelInstance::FCreateDeviceObjects());
}

void CGrannyLODController::DestroyDeviceObjects()
{
	std::for_each(m_que_pkModelInst.begin(),
				  m_que_pkModelInst.end(),
				  CGrannyModelInstance::FDestroyDeviceObjects());
}

void CGrannyLODController::RenderWithOneTexture()
{
	assert(m_pCurrentModelInstance != NULL);

//#define CHECK_LOD
#ifdef CHECK_LOD
	if (m_que_pkModelInst.size() > 0 && m_pCurrentModelInstance == m_que_pkModelInst[0])
		m_pCurrentModelInstance->RenderWithoutTexture();

	if (m_que_pkModelInst.size() > 1 && m_pCurrentModelInstance == m_que_pkModelInst[1])
		m_pCurrentModelInstance->RenderWithOneTexture();

	if (m_que_pkModelInst.size() > 2 && m_pCurrentModelInstance == m_que_pkModelInst[2])
		m_pCurrentModelInstance->RenderWithOneTexture();

	if (m_que_pkModelInst.size() > 3 && m_pCurrentModelInstance == m_que_pkModelInst[3])
		m_pCurrentModelInstance->RenderWithOneTexture();

#else
	m_pCurrentModelInstance->RenderWithOneTexture();
#endif
}

void CGrannyLODController::BlendRenderWithOneTexture()
{
	assert(m_pCurrentModelInstance != NULL);
	m_pCurrentModelInstance->BlendRenderWithOneTexture();
}

void CGrannyLODController::RenderWithTwoTexture()
{
	assert(m_pCurrentModelInstance != NULL);
	m_pCurrentModelInstance->RenderWithTwoTexture();
}

void CGrannyLODController::BlendRenderWithTwoTexture()
{
	assert(m_pCurrentModelInstance != NULL);
	m_pCurrentModelInstance->BlendRenderWithTwoTexture();
}

void CGrannyLODController::Update(float fElapsedTime, float fDistanceFromCenter, float fDistanceFromCamera)
{
	UpdateLODLevel(fDistanceFromCenter * fDistanceFromCenter, fDistanceFromCamera * fDistanceFromCamera);
	UpdateTime(fElapsedTime);
}

void CGrannyLODController::UpdateLODLevel(float fDistanceFromCenterSq, float fDistanceFromCameraSq)
{
	assert(m_pCurrentModelInstance != NULL);

	const float fDistanceFromCenter = sqrtf(fDistanceFromCenterSq);
	(void)fDistanceFromCameraSq;

	// AniFPS by look-at distance — always, including single-LOD models (old code
	// returned early when size<=1 and left everyone at ANIFPS_MAX forever).
#if defined(ENABLE_GRANNY_DISTANCE_ANI_LOD) && ENABLE_GRANNY_DISTANCE_ANI_LOD
	{
		DWORD dwAni = CGrannyModelInstance::ANIFPS_MAX;
		if (fDistanceFromCenter >= GRANNY_ANI_LOD_FAR_DIST)
			dwAni = (DWORD)GRANNY_ANI_LOD_VERYFAR_FPS;
		else if (fDistanceFromCenter >= GRANNY_ANI_LOD_MID_DIST)
			dwAni = (DWORD)GRANNY_ANI_LOD_FAR_FPS;
		else if (fDistanceFromCenter >= GRANNY_ANI_LOD_FULL_DIST)
			dwAni = (DWORD)GRANNY_ANI_LOD_MID_FPS;
		else
			dwAni = CGrannyModelInstance::ANIFPS_MAX;

		if (dwAni > (DWORD)CGrannyModelInstance::ANIFPS_MAX)
			dwAni = (DWORD)CGrannyModelInstance::ANIFPS_MAX;
		if (dwAni < 5u)
			dwAni = 5u;
		// Quantize to 5 FPS steps (stable buckets for Update() frame skip).
		dwAni = (dwAni / 5u) * 5u;
		if (dwAni == 0)
			dwAni = 5u;
		m_dwLODAniFPS = dwAni;
	}
#else
	// No distance AniFPS cap — always full sample rate (avoids walk "replay").
	(void)fDistanceFromCenter;
	m_dwLODAniFPS = CGrannyModelInstance::ANIFPS_MAX;
#endif

	// Mesh LOD switching needs multiple LOD instances.
	if (m_que_pkModelInst.size() <= 1)
	{
#if defined(DEBUG_GR2_STATIC_LOD_LOG) && DEBUG_GR2_STATIC_LOD_LOG
		if (m_fLODDistance > 5000.0f)
		{
			static DWORD s_dwLastSingle = 0;
			const DWORD now = timeGetTime();
			if (now - s_dwLastSingle > 2000u)
			{
				s_dwLastSingle = now;
				Tracef("[GR2LOD] building SINGLE-LOD (n=1) dist=%.0f cur=%p — USE_MODELS_LOD off / no _lod_XX.gr2; mesh LOD cannot cause brightness pop\n",
					fDistanceFromCenter, m_pCurrentModelInstance);
			}
		}
#endif
		return;
	}

	// Highest detail is .back() (AddModel push_front). Lock for enemies/VS_INST so
	// far packs don't swap LOD GR2 (CopyMotion restart = walk "replay" on horses;
	// low LOD DDS = yellow fur). Never step-down while locked.
	if (m_bLockHighestMeshLOD)
	{
		if (m_pCurrentModelInstance != m_que_pkModelInst.back())
			SetCurrentModelInstance(m_que_pkModelInst.back());
		return;
	}

	// Buildings (LODDISTANCE > 5000): keep highest until ~2.2k (approach flicker).
	// Characters use LODDISTANCE_ACTOR==5000 — the old ">=5000 → 2200" gate froze
	// plaza remotes on highest mesh (F9: LOD locked high, 2.6M+ tris).
	const bool bBuildingLod = (m_fLODDistance > 5000.0f);

#if defined(FORCE_HIGHEST_LOD_FOR_STATIC_OBJECTS) && FORCE_HIGHEST_LOD_FOR_STATIC_OBJECTS
	// Test 1 — static GR2 stay on highest mesh (no material/texture/shader change).
	if (bBuildingLod)
	{
		if (m_pCurrentModelInstance != m_que_pkModelInst.back())
			SetCurrentModelInstance(m_que_pkModelInst.back());
#if defined(DEBUG_GR2_STATIC_LOD_LOG) && DEBUG_GR2_STATIC_LOD_LOG
		{
			static DWORD s_dwLastLog = 0;
			const DWORD now = timeGetTime();
			if (now - s_dwLastLog > 500u)
			{
				s_dwLastLog = now;
				Tracef("[GR2LOD] FORCE_HIGHEST dist=%.0f lodIdx=%u cur=%p high=%p nLod=%u\n",
					fDistanceFromCenter,
					(unsigned)m_bLODLevel,
					m_pCurrentModelInstance,
					m_que_pkModelInst.back(),
					(unsigned)m_que_pkModelInst.size());
			}
		}
#endif
		return;
	}
#endif
	float fApplyMin = bBuildingLod ? 2200.0f : LOD_APPLY_MIN;
	if (!bBuildingLod && !m_bLockHighestMeshLOD && ms_uCrowdAliveCount >= 160u)
		fApplyMin = 50.0f; // remotes enter SoftLOD bands immediately under Extreme

	if (fDistanceFromCenter > fApplyMin)
	{
		// Use look-at distance — camera eye explodes at zoom-out and froze AniFPS ~30.
		float fLODFactor = fMINMAX(0.0f, (m_fLODDistance - fDistanceFromCenter), m_fLODDistance);

#if !defined(ENABLE_GRANNY_DISTANCE_ANI_LOD) || !ENABLE_GRANNY_DISTANCE_ANI_LOD
		// Mesh LOD may still switch; AniFPS stays full (no distance throttle).
		m_dwLODAniFPS = CGrannyModelInstance::ANIFPS_MAX;
#endif

		float fLODStep = m_fLODDistance / m_que_pkModelInst.size();
		BYTE bLODLevel = BYTE(fLODFactor / fLODStep);

		if (m_fLODDistance <= 5000.0f)
		{
			// Character/mob bands — compress with perspective FOV so FOV=100% does not
			// keep mid-screen actors on high-poly (same angular size → lower mesh sooner).
			const float fovS = (ms_fViewFovScale > 0.01f) ? ms_fViewFovScale : 1.0f;
			// Soft mesh LOD (when not LockHighest). Dense pack: pull bands in hard —
			// solo rider parts + pets still need distance step-down under Extreme.
			// NVIDIA crowd guidance: lower mesh LOD sooner by distance (not hide parts).
			float crowdPull = 1.0f;
			if (ms_uCrowdAliveCount >= 500u)
				crowdPull = 5.0f;
			else if (ms_uCrowdAliveCount >= 400u)
				crowdPull = 4.2f;
			else if (ms_uCrowdAliveCount >= 200u)
				// Extreme plaza: pull SoftLOD in — F9 "LOD locked high" + 3.5M tris.
				crowdPull = 3.5f;
			else if (ms_uCrowdAliveCount >= 120u)
				crowdPull = 2.2f;
			const float d0 = (180.0f / fovS) / crowdPull;
			const float d1 = (450.0f / fovS) / crowdPull;
			const float d2 = (850.0f / fovS) / crowdPull;
			BYTE bBand = 3;
			if (fDistanceFromCenter < d0)
				bBand = 0;
			else if (fDistanceFromCenter < d1)
				bBand = 1;
			else if (fDistanceFromCenter < d2)
				bBand = 2;

			// Band hysteresis — camera pitch alone used to flip edges.
			if (!m_que_pkModelInst.empty())
			{
				const BYTE nLod = (BYTE)m_que_pkModelInst.size();
				const BYTE curIdx = min(m_bLODLevel, (BYTE)(nLod - 1));
				const BYTE curBand = (BYTE)(nLod - 1 - curIdx); // inverse of size-band-1
				if (bBand != curBand)
				{
					const float fBandHyst = 120.0f / fovS;
					float fLo = 0.0f, fHi = 1.0e9f;
					if (curBand == 0) { fLo = 0.0f; fHi = d0 + fBandHyst; }
					else if (curBand == 1) { fLo = d0 - fBandHyst; fHi = d1 + fBandHyst; }
					else if (curBand == 2) { fLo = d1 - fBandHyst; fHi = d2 + fBandHyst; }
					else { fLo = d2 - fBandHyst; fHi = 1.0e9f; }
					if (fDistanceFromCenter >= fLo && fDistanceFromCenter <= fHi)
						bBand = curBand;
				}
			}

			bLODLevel = (BYTE)(m_que_pkModelInst.size() - min(bBand, (BYTE)m_que_pkModelInst.size()) - 1);
		}

		if (ms_isMinLODModeEnable)
			bLODLevel = 0;

		// Building hysteresis only — actors use LODDISTANCE_ACTOR==5000; the old
		// ">=5000" gate kept plaza remotes stuck on highest (F9 LOD locked high).
		if (bLODLevel != m_bLODLevel && bBuildingLod && fLODStep > 1.0f)
		{
			const float fCurCenter = m_fLODDistance - ((float)m_bLODLevel + 0.5f) * fLODStep;
			const float fHyst = min(400.0f, fLODStep * 0.35f);
			if (fabsf(fDistanceFromCenter - fCurCenter) < fHyst)
				bLODLevel = m_bLODLevel;
		}

		SetLODLevel(bLODLevel);

		if (m_pCurrentModelInstance != m_que_pkModelInst[m_bLODLevel])
			SetCurrentModelInstance(m_que_pkModelInst[m_bLODLevel]);

#if defined(DEBUG_GR2_STATIC_LOD_LOG) && DEBUG_GR2_STATIC_LOD_LOG
		if (bBuildingLod)
		{
			static DWORD s_dwLastBldgLog = 0;
			const DWORD now = timeGetTime();
			if (now - s_dwLastBldgLog > 400u)
			{
				s_dwLastBldgLog = now;
				CGrannyModelInstance* pHigh = m_que_pkModelInst.empty() ? NULL : m_que_pkModelInst.back();
				Tracef("[GR2LOD] dist=%.0f applyMin=%.0f lodIdx=%u/%u cur=%p high=%p same=%d\n",
					fDistanceFromCenter, fApplyMin,
					(unsigned)m_bLODLevel, (unsigned)m_que_pkModelInst.size(),
					m_pCurrentModelInstance, pHigh,
					(m_pCurrentModelInstance == pHigh) ? 1 : 0);
			}
		}
#endif
	}
	else
	{
#if !defined(ENABLE_GRANNY_DISTANCE_ANI_LOD) || !ENABLE_GRANNY_DISTANCE_ANI_LOD
		m_dwLODAniFPS = CGrannyModelInstance::ANIFPS_MAX;
#endif
		if (!m_que_pkModelInst.empty())
		{
			if (m_pCurrentModelInstance != m_que_pkModelInst.back())
				SetCurrentModelInstance(m_que_pkModelInst.back());
		}
	}
}

void CGrannyLODController::UpdateTime(float fElapsedTime)
{
	assert(m_pCurrentModelInstance != NULL);
	if (m_bLockHighestMeshLOD && !m_que_pkModelInst.empty()
		&& m_pCurrentModelInstance != m_que_pkModelInst.back())
		SetCurrentModelInstance(m_que_pkModelInst.back());
	if (!m_pCurrentModelInstance)
		return;

	DWORD dwAni = m_dwLODAniFPS;
	// NEVER punch ANIFPS_MAX down — that made mounts/PCs walk in "replay"
	// (position every frame, Granny clock every N). Cap only tightens an already
	// distance-reduced AniFPS; PC/mount stay CrowdAniCapExempt as belt-and-suspenders.
	if (ms_dwCrowdAniFPSCap > 0
		&& !m_bCrowdAniCapExempt
		&& dwAni > ms_dwCrowdAniFPSCap
		&& dwAni < (DWORD)CGrannyModelInstance::ANIFPS_MAX)
	{
		dwAni = ms_dwCrowdAniFPSCap;
		if (dwAni < 12u)
			dwAni = 12u;
	}
	m_pCurrentModelInstance->Update(dwAni);

	//DWORD t3=timeGetTime();
	m_pCurrentModelInstance->UpdateLocalTime(fElapsedTime);

	//DWORD t4=timeGetTime();

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_lod_update.txt", "w");

		if (t4-t1>3)
		{
			fprintf(fp, "LOD.Total %d (Time %f)\n", t4-t1, timeGetTime()/1000.0f);
			fprintf(fp, "LOD.SMI %d\n", t2-t1);
			fprintf(fp, "LOD.UP %d\n", t3-t2);
			fprintf(fp, "LOD.UL %d\n", t4-t3);
			fprintf(fp, "-------------------------------- \n");
			fflush(fp);
		}
		fflush(fp);
	}
#endif
}

void CGrannyLODController::ForceMaxAniFPS()
{
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	m_dwLODAniFPS = ANIFPS_MAX;
#else
	m_dwLODAniFPS = CGrannyModelInstance::ANIFPS_MAX;
#endif
}

void CGrannyLODController::SetCurrentModelInstance(CGrannyModelInstance * pgrnModelInstance)
{
	if (!pgrnModelInstance || pgrnModelInstance == m_pCurrentModelInstance)
		return;
	// LockHighest → .back() must never wait on the pack budget. GetModelInstance()
	// already returns .back() while m_pCurrent stays mid-LOD without CopyMotion →
	// mount/PC invisible for seconds ("apare greu calul" after spawn/dismount).
	const bool bLockForceHighest = m_bLockHighestMeshLOD
		&& !m_que_pkModelInst.empty()
		&& pgrnModelInstance == m_que_pkModelInst.back();
	// Defer excess LOD swaps — enter-crowd used to CopyMotion×600 in one frame (seconds hitch).
	if (m_pCurrentModelInstance && !bLockForceHighest && !LodSwitchBudgetAllow())
		return;

	pgrnModelInstance->CopyMotion(m_pCurrentModelInstance, true);
	m_pCurrentModelInstance = pgrnModelInstance;
	// SoftLOD swap: keep donor bit on the live MAIN (sash still attached).
	m_pCurrentModelInstance->SetAttachBoneDonor(!m_AttachedModelDataVector.empty());

	RefreshAttachedModelInstance();

	if (m_pAttachedParentModel)
		m_pAttachedParentModel->RefreshAttachedModelInstance();
}

void CGrannyLODController::RefreshAttachedModelInstance()
{
	if (!m_pCurrentModelInstance)
		return;

	for (DWORD i = 0; i < m_AttachedModelDataVector.size(); ++i)
	{
		TAttachingModelData & rModelData = m_AttachedModelDataVector[i];
		CGrannyLODController* pChildLod = rModelData.pkLODController;
		if (!pChildLod)
		{
			Tracenf("CGrannyLODController::RefreshAttachedModelInstance : m_AttachedModelDataVector[%d]->pkLODController==NULL", i);
			continue;
		}

		// Rebind all SoftLOD MIs — current-only left dormant sash/weapon on the
		// previous MAIN pose → vibrate after mount/dismount LOD swaps.
		bool bAny = false;
		for (std::deque<CGrannyModelInstance*>::iterator it = pChildLod->m_que_pkModelInst.begin();
			it != pChildLod->m_que_pkModelInst.end(); ++it)
		{
			CGrannyModelInstance* pSrcInstance = *it;
			if (!pSrcInstance)
				continue;
			pSrcInstance->SetParentModelInstance(m_pCurrentModelInstance, rModelData.strBoneName.c_str());
			bAny = true;
		}
		if (!bAny)
		{
			CGrannyModelInstance* pSrcInstance = pChildLod->GetModelInstance();
			if (!pSrcInstance)
			{
				Tracenf("CGrannyLODController::RefreshAttachedModelInstance : child GetModelInstance()==NULL [%d]", i);
				continue;
			}
			pSrcInstance->SetParentModelInstance(m_pCurrentModelInstance, rModelData.strBoneName.c_str());
		}
	}
}

void CGrannyLODController::UpdateSkeleton(const Matrix * c_pWorldMatrix, float fElapsedTime)
{
	// LockHighest: pose the displayed highest MI (not a stale mid-LOD current).
	if (m_bLockHighestMeshLOD && !m_que_pkModelInst.empty()
		&& m_pCurrentModelInstance != m_que_pkModelInst.back())
		SetCurrentModelInstance(m_que_pkModelInst.back());
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->UpdateSkeleton(c_pWorldMatrix, fElapsedTime);
}

void CGrannyLODController::DeformAll(const Matrix * c_pWorldMatrix)
{
#if defined(ENABLE_PERF_ANIM_CACHE) && ENABLE_PERF_ANIM_CACHE
	// Skip inactive mid-LODs (same intent as DeformNoSkinStatic). Current + optional high for shadows.
	if (CPerfAnimPolicy::ShouldSkipInactiveLodDeform())
	{
		if (m_pCurrentModelInstance)
			m_pCurrentModelInstance->Deform(c_pWorldMatrix);
		if (CPerfAnimPolicy::ShouldDeformHighLodForShadow() && !m_que_pkModelInst.empty())
		{
			CGrannyModelInstance* pHigh = m_que_pkModelInst.back();
			if (pHigh && pHigh != m_pCurrentModelInstance)
				pHigh->Deform(c_pWorldMatrix);
		}
		return;
	}
#endif
	std::deque<CGrannyModelInstance *>::iterator i;
	for (i=m_que_pkModelInst.begin(); i!=m_que_pkModelInst.end(); ++i)
	{
		CGrannyModelInstance* pkModelInst=(*i);
		pkModelInst->Deform(c_pWorldMatrix);
	}
}

void CGrannyLODController::DeformNoSkin(const Matrix * c_pWorldMatrix)
{
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->DeformNoSkin(c_pWorldMatrix);
}

void CGrannyLODController::DeformNoSkinStatic(const Matrix * c_pWorldMatrix)
{
	// Match RenderToShadowMap: cast CURRENT mesh LOD (same as color).
	// Previously also deformed .back() "for shadow" into the SHARED deformable VB,
	// overwriting current verts — Color LOD ≠ Shadow LOD mismatch / flicker when
	// USE_MODELS_LOD multi-GR2 queues are active.
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->DeformNoSkinStatic(c_pWorldMatrix);
}

void CGrannyLODController::InvalidateRestWorldPose()
{
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->InvalidateRestWorldPose();
}

void CGrannyLODController::Deform(const Matrix * c_pWorldMatrix)
{
	// LockHighest: VS_INST Collect + color both need the highest GR2 posed.
	// Mid-current + high Collect = Amazon/pet spike explode.
	if (m_bLockHighestMeshLOD && !m_que_pkModelInst.empty()
		&& m_pCurrentModelInstance != m_que_pkModelInst.back())
		SetCurrentModelInstance(m_que_pkModelInst.back());
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->Deform(c_pWorldMatrix);
}

void CGrannyLODController::RenderToShadowMap()
{
	// Cast CURRENT mesh LOD (same as color). Forcing .back() highest made every far
	// crowd actor upload high-poly SM tris even after distance LOD stepped down.
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->RenderWithoutTexture();

	// Do NOT recurse AttachedModelDataVector here. ThingInstance::OnRenderToShadowMap
	// already walks every part LOD (sash/weapon/hair). Recursing drew sash/weapon
	// twice into the SM → flaming attach shadows (Gyazo). Horse→rider attach is
	// covered by the rider's own RenderToShadowMap.
}

void CGrannyLODController::RenderShadow()
{
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->RenderWithOneTexture();
}

void CGrannyLODController::ReloadTexture()
{
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->ReloadTexture();
}

void CGrannyLODController::GetBoundBox(Vector3 * vtMin, Vector3 * vtMax)
{
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->GetBoundBox(vtMin, vtMax);
}

bool CGrannyLODController::Intersect(const Matrix * c_pMatrix, float * u, float * v, float * t)
{
	if (!m_pCurrentModelInstance)
		return false;
	return m_pCurrentModelInstance->Intersect(c_pMatrix, u, v, t);
}

void CGrannyLODController::SetLocalTime(float fLocalTime)
{
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->SetLocalTime(fLocalTime);
}

void CGrannyLODController::ResetLocalTime()
{
	assert(m_pCurrentModelInstance != NULL);
	m_pCurrentModelInstance->ResetLocalTime();
}

void CGrannyLODController::SetMotionPointer(const CGrannyMotion * c_pMotion, float fBlendTime, int iLoopCount, float speedRatio)
{
	assert(m_pCurrentModelInstance != NULL);
	m_pCurrentModelInstance->SetMotionPointer(c_pMotion, fBlendTime, iLoopCount, speedRatio);
}

void CGrannyLODController::ChangeMotionPointer(const CGrannyMotion * c_pMotion, int iLoopCount, float speedRatio)
{
	assert(m_pCurrentModelInstance != NULL);
	m_pCurrentModelInstance->ChangeMotionPointer(c_pMotion, iLoopCount, speedRatio);
}

void CGrannyLODController::SetMotionAtEnd()
{
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->SetMotionAtEnd();
}

BOOL CGrannyLODController::isModelInstance()
{
	if (!m_pCurrentModelInstance)
		return FALSE;

	return TRUE;
}

void CGrannyLODController::SetLockHighestMeshLOD(bool bLock)
{
	m_bLockHighestMeshLOD = bLock;
	// Do not return when the flag is already set. The first lock often runs
	// before the high GR2 is in the queue; a later lock must still CopyMotion
	// onto .back(), otherwise the mount stays on an empty mid-LOD for seconds.
	if (bLock && !m_que_pkModelInst.empty()
		&& m_pCurrentModelInstance != m_que_pkModelInst.back())
		SetCurrentModelInstance(m_que_pkModelInst.back());
}

void CGrannyLODController::SetSashMountPoseFixAll(bool bFix)
{
	for (std::deque<CGrannyModelInstance*>::iterator it = m_que_pkModelInst.begin();
		it != m_que_pkModelInst.end(); ++it)
	{
		if (*it)
			(*it)->SetSashMountPoseFix(bFix);
	}
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->SetSashMountPoseFix(bFix);
}

CGrannyModelInstance * CGrannyLODController::GetModelInstance()
{
	// ALWAYS the live current MI. Returning SoftLOD .back() while current was
	// still mid-LOD made VS_INST Collect the high GR2 with mid/empty bones →
	// pet/mob spike-explode, and metin Collect rejected "meshMatrices not ready"
	// for a minute until CopyMotion finally landed.
	// LockHighest must switch current→back via SetLockHighestMeshLOD / UpdateLODLevel
	// (budget-bypassed) — never lie about which MI is posed.
	return m_pCurrentModelInstance;
}

#ifdef ENABLE_ENTITY_OUTLINE
void CGrannyLODController::RenderWithoutTexture()
{
	if (m_pCurrentModelInstance)
		m_pCurrentModelInstance->RenderWithoutTexture();
	// No attached recurse — same double-draw as RenderToShadowMap (ThingInstance
	// already visits every part LOD).
}
#endif
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
