#include "StdAfx.h"
#include "ActorInstanceAccessor.h"
#include "../../EffectLib/EffectManager.h"
#include "../../GameLib/FlyingObjectManager.h"

void CActorInstanceAccessor::ClearAttachingObject()
{
	for (auto itor = m_AttachingObjectList.begin(); itor != m_AttachingObjectList.end(); ++itor)
	{
		SAttachingModelInstance & rInstance = *itor;
		if (rInstance.pThing)
		{
			rInstance.pThing->Release();
		}
		delete rInstance.pModelInstance;
		rInstance.pModelInstance = nullptr;
	}
	m_AttachingObjectList.clear();
}

void CActorInstanceAccessor::SetWingScale (float fX, float fY, float fZ)
{
	m_fWingScaleX = fX;
	m_fWingScaleY = fY;
	m_fWingScaleZ = fZ;
}

void CActorInstanceAccessor::AttachObject (const char* c_szFileName, const char* c_szBoneName, BOOL bWing)
{
	if (!c_szFileName || !c_szFileName[0])
	{
		return;
	}

	if (!CResourceManager::Instance().IsFileExist (c_szFileName))
	{
		TraceError ("The file [%s] is not a model or doesn't exist", c_szFileName);
		return;
	}

	CGraphicThing * pThing = (CGraphicThing*)CResourceManager::Instance().GetResourcePointer (c_szFileName);
	if (!pThing)
	{
		TraceError ("The file [%s] is not a model or doesn't exist", c_szFileName);
		return;
	}

	// The first reference loads the gr2. Model count is 0 until that load runs.
	pThing->AddReference();
	if (pThing->GetModelCount() < 1 || !pThing->GetModelPointer (0))
	{
		TraceError ("The file [%s] is not a model or doesn't exist", c_szFileName);
		return;
	}

	SAttachingModelInstance ModelInstance;
	ModelInstance.pThing = pThing;
	ModelInstance.strBoneName = c_szBoneName ? c_szBoneName : "";
	ModelInstance.pModelInstance = new CModelInstanceAccessor;
	ModelInstance.pModelInstance->SetMainModelPointer (pThing->GetModelPointer (0), nullptr);
	ModelInstance.bWing = bWing ? TRUE : FALSE;

	m_AttachingObjectList.push_back (ModelInstance);
}

void CActorInstanceAccessor::ClearAttachingHair()
{
	// Slot 0 is the character. Slot 1 is borrowed by the motion hit preview.
	// Hair lives above those and must not wipe either of them.
	for (size_t i = 2; i < m_LODControllerVector.size(); ++i)
	{
		if (m_LODControllerVector[i])
			m_LODControllerVector[i]->Clear();
	}
	for (size_t i = 2; i < m_modelThingSetVector.size(); ++i)
		m_modelThingSetVector[i].Clear();
}

void CActorInstanceAccessor::AttachHair (const char* c_szFileName, int iSlot)
{
	if (!c_szFileName || !c_szFileName[0] || iSlot < 2)
		return;

	// The body has to exist first. The hair mesh is bound onto its skeleton,
	// so a rigid parent on one bone cannot follow the head animation.
	if (m_LODControllerVector.empty() || !m_LODControllerVector[0] || !m_LODControllerVector[0]->isModelInstance())
		return;

	if (!CResourceManager::Instance().IsFileExist (c_szFileName))
	{
		TraceError ("The file [%s] is not a model or doesn't exist", c_szFileName);
		return;
	}

	CGraphicThing * pThing = (CGraphicThing*)CResourceManager::Instance().GetResourcePointer (c_szFileName);
	if (!pThing)
	{
		TraceError ("The file [%s] is not a model or doesn't exist", c_szFileName);
		return;
	}

	// The first reference loads the gr2. Model count is 0 until that load runs.
	pThing->AddReference();
	if (pThing->GetModelCount() < 1 || !pThing->GetModelPointer (0))
	{
		TraceError ("The file [%s] is not a model or doesn't exist", c_szFileName);
		return;
	}

	while ((int) m_modelThingSetVector.size() <= iSlot)
		m_modelThingSetVector.resize (iSlot + 1);
	while ((int) m_LODControllerVector.size() <= iSlot)
		m_LODControllerVector.push_back (new CGrannyLODController);

	CGraphicThingInstance::RegisterModelThing (iSlot, pThing);
	pThing->Release();
	// Skeleton slot 0 is the character. Granny binds the hair bones (Bip01 Head
	// and its children) onto that skeleton, and the hair pose is the body's pose.
	CGraphicThingInstance::SetModelInstance (iSlot, iSlot, 0, 0);
}


static BOOL ModelHasEmbeddedMotion (CGraphicThing * pThing)
{
	return pThing && pThing->GetMotionCount() > 0 && pThing->GetMotionPointer (0);
}

static void StartEmbeddedMotion (CGrannyModelInstance * pInstance, CGraphicThing * pThing)
{
	pInstance->SetLocalTime (0.0f);
	pInstance->SetMotionPointer (pThing->GetMotionPointer (0), 0.0f, 0, 1.0f);
}

void CActorInstanceAccessor::PlayModelAnimation (BOOL bPlay)
{
	struct SGr2Slot
	{
		CGrannyModelInstance * pInstance;
		CGraphicThing * pThing;
		BOOL bAttached;
	};
	std::vector<SGr2Slot> kSlots;

	const size_t nCount = m_LODControllerVector.size();
	for (size_t i = 0; i < nCount; ++i)
	{
		CGrannyLODController * pLOD = m_LODControllerVector[i];
		if (!pLOD || !pLOD->isModelInstance())
			continue;

		CGrannyModelInstance * pInstance = pLOD->GetModelInstance();
		if (!pInstance)
			continue;

		CGraphicThing * pThing = NULL;
		if (i < m_modelThingSetVector.size() && !m_modelThingSetVector[i].m_pLODThingRefVector.empty())
		{
			CGraphicThing::TRef * pRef = m_modelThingSetVector[i].m_pLODThingRefVector[0];
			if (pRef)
				pThing = pRef->GetPointer();
		}

		SGr2Slot kSlot;
		kSlot.pInstance = pInstance;
		kSlot.pThing = pThing;
		kSlot.bAttached = FALSE;
		kSlots.push_back (kSlot);
	}

	for (auto itor = m_AttachingObjectList.begin(); itor != m_AttachingObjectList.end(); ++itor)
	{
		if (!itor->pModelInstance)
			continue;

		SGr2Slot kSlot;
		kSlot.pInstance = itor->pModelInstance;
		kSlot.pThing = itor->pThing;
		kSlot.bAttached = TRUE;
		kSlots.push_back (kSlot);
	}

	if (!bPlay)
	{
		if (!m_bGr2AnimPlaying)
			return;

		m_bGr2AnimPlaying = FALSE;
		m_bBodyGr2Anim = FALSE;
		for (size_t i = 0; i < kSlots.size(); ++i)
		{
			kSlots[i].pInstance->SetHoldRoot(FALSE);
			if (ModelHasEmbeddedMotion (kSlots[i].pThing))
				kSlots[i].pInstance->ClearEmbeddedMotion();
		}
		if (m_pMotionThing)
			SetMotion();
		return;
	}

	BOOL bAny = FALSE;
	for (size_t i = 0; i < kSlots.size(); ++i)
	{
		if (ModelHasEmbeddedMotion (kSlots[i].pThing))
			bAny = TRUE;
	}

	if (!bAny)
	{
		m_bGr2AnimPlaying = FALSE;
		m_bBodyGr2Anim = FALSE;
		return;
	}

	const BOOL bKeepBodyPose = (NULL != m_pMotionThing);
	BOOL bStarted = FALSE;
	m_bBodyGr2Anim = FALSE;
	for (size_t i = 0; i < kSlots.size(); ++i)
	{
		// The MSM wait motion already posed the character. Leave those
		// instances alone so the gr2 clip starts on the attached wings.
		if (!kSlots[i].bAttached && bKeepBodyPose)
		{
			kSlots[i].pInstance->SetHoldRoot(FALSE);
			continue;
		}

		if (ModelHasEmbeddedMotion (kSlots[i].pThing))
		{
			StartEmbeddedMotion (kSlots[i].pInstance, kSlots[i].pThing);
			kSlots[i].pInstance->SetHoldRoot(kSlots[i].bAttached ? FALSE : TRUE);
			bStarted = TRUE;
			if (!kSlots[i].bAttached)
				m_bBodyGr2Anim = TRUE;
		}
		else
		{
			kSlots[i].pInstance->ClearEmbeddedMotion();
			kSlots[i].pInstance->SetHoldRoot(FALSE);
		}
	}

	m_bGr2AnimPlaying = bStarted;
}

BOOL CActorInstanceAccessor::IsGr2AnimationPlaying() const
{
	return m_bGr2AnimPlaying;
}

BOOL CActorInstanceAccessor::IsBodyGr2AnimationPlaying() const
{
	return m_bBodyGr2Anim;
}

void CActorInstanceAccessor::UpdateAttachingObject()
{
	CGrannyLODController * pLODController = CGraphicThingInstance::GetLODControllerPointer (0);
	if (!pLODController)
	{
		return;
	}
	CGrannyModelInstance * pModelInstance = pLODController->GetModelInstance();
	if (!pModelInstance)
	{
		return;
	}

	for (auto itor = m_AttachingObjectList.begin(); itor != m_AttachingObjectList.end(); ++itor)
	{
		SAttachingModelInstance & rInstance = *itor;
		// Parent first, while the character bones from this frame are current.
		// Deform must be the base Granny path. The accessor override samples its
		// own clock, which is never advanced for an attached gr2, so the mesh
		// pose leaves the viewport. The working editor calls this same base deform.
		rInstance.pModelInstance->SetParentModelInstance (pModelInstance, rInstance.strBoneName.c_str());
		rInstance.pModelInstance->Update (CGrannyModelInstance::ANIFPS_MAX);
		if (m_bGr2AnimPlaying)
			rInstance.pModelInstance->UpdateLocalTime (m_fSecondElapsed);
		if (rInstance.bWing)
			rInstance.pModelInstance->SetPoseScale (m_fWingScaleX, m_fWingScaleY, m_fWingScaleZ);
		else
			rInstance.pModelInstance->SetPoseScale (1.0f, 1.0f, 1.0f);
		rInstance.pModelInstance->CGrannyModelInstance::Deform (&GetIdentityMatrix());
	}
}

void CActorInstanceAccessor::RenderAttachingObject()
{
	for (auto itor = m_AttachingObjectList.begin(); itor != m_AttachingObjectList.end(); ++itor)
	{
		SAttachingModelInstance & rInstance = *itor;
		rInstance.pModelInstance->RenderWithOneTexture();
	}
}

BYTE CActorInstanceAccessor::SpecularSphereMapIndex (const char * c_szFileName)
{
	if (!c_szFileName || !c_szFileName[0])
		return 0;

	std::string strPath = c_szFileName;
	for (size_t i = 0; i < strPath.size(); ++i)
	{
		char ch = strPath[i];
		if (ch == '\\')
			ch = '/';
		else if (ch >= 'A' && ch <= 'Z')
			ch = (char) (ch - 'A' + 'a');
		strPath[i] = ch;
	}

	// Client: weapons and sashes use spheremap01.jpg (index 1). Everything else uses spheremap.jpg.
	if (strPath.find ("item/weapon") != std::string::npos)
		return 1;
	if (strPath.find ("item/wing") != std::string::npos)
		return 1;
	if (strPath.find ("item/acce") != std::string::npos)
		return 1;
	return 0;
}

void CActorInstanceAccessor::SetAttachingSpecular (BOOL bEnable, float fPower)
{
	for (auto itor = m_AttachingObjectList.begin(); itor != m_AttachingObjectList.end(); ++itor)
	{
		SAttachingModelInstance & rInstance = *itor;
		if (rInstance.pModelInstance)
		{
			const BYTE bIndex = rInstance.bWing ? 1 : SpecularSphereMapIndex (rInstance.pThing ? rInstance.pThing->GetFileName() : NULL);
			rInstance.pModelInstance->SetBaseSpecular (bEnable, fPower, bIndex);
		}
	}
}

void CActorInstanceAccessor::SetMotion()
{
	m_kCurMotNode.iMotionType = MOTION_TYPE_LOOP;
	m_kCurMotNode.fStartTime = GetLocalTime();
	m_kCurMotNode.dwMotionKey = 0;
	m_kCurMotNode.fEndTime = 0.0f;
	m_kCurMotNode.fSpeedRatio = 1.0f;
	m_kCurMotNode.dwcurFrame = 0;
	m_kCurMotNode.dwFrameCount = CActorInstance::GetMotionDuration (0) / (1.0f / g_fGameFPS);
	CGraphicThingInstance::SetMotion (0, 0.0f, 1);
}

void CActorInstanceAccessor::SetLocalTime (float fLocalTime)
{
	CGraphicThingInstance::__SetLocalTime (fLocalTime);
	m_kCurMotNode.dwcurFrame = fLocalTime * g_fGameFPS;
}

void CActorInstanceAccessor::SetMotionData (CRaceMotionData * pMotionData)
{
	m_pkCurRaceMotionData = pMotionData;

	// RegisterEffect
	for (DWORD i = 0; i < pMotionData->GetMotionEventDataCount(); ++i)
	{
		const CRaceMotionData::TMotionEventData * c_pData;
		if (!pMotionData->GetMotionEventDataPointer (i, &c_pData))
		{
			continue;
		}

		if (CRaceMotionData::MOTION_EVENT_TYPE_EFFECT == c_pData->iType)
		{
			const CRaceMotionData::TMotionEffectEventData * c_pEffectData = (const CRaceMotionData::TMotionEffectEventData*)c_pData;
			CEffectManager::Instance().RegisterEffect (c_pEffectData->strEffectFileName.c_str());
		}
		else if (CRaceMotionData::MOTION_EVENT_TYPE_FLY == c_pData->iType)
		{
			const CRaceMotionData::TMotionFlyEventData * c_pFlyData = (const CRaceMotionData::TMotionFlyEventData*)c_pData;
			CFlyingManager::Instance().RegisterFlyingData (c_pFlyData->strFlyFileName.c_str());
		}
	}
}

float CActorInstanceAccessor::GetMotionDuration()
{
	return CActorInstance::GetMotionDuration (0);
}

DWORD CActorInstanceAccessor::GetBoneCount()
{
	CGrannyModel * pModel = m_pModelThing->GetModelPointer (0);
	granny_model * pgrnModel = pModel->GetGrannyModelPointer();
	return pgrnModel->Skeleton->BoneCount;
}

BOOL CActorInstanceAccessor::GetBoneName (DWORD dwIndex, std::string * pstrBoneName)
{
	CGrannyModel * pModel = m_pModelThing->GetModelPointer (0);
	granny_model * pgrnModel = pModel->GetGrannyModelPointer();

	if (dwIndex >= DWORD (pgrnModel->Skeleton->BoneCount))
	{
		return FALSE;
	}

	*pstrBoneName = pgrnModel->Skeleton->Bones[dwIndex].Name;
	return TRUE;
}

BOOL CActorInstanceAccessor::GetBoneMatrix (DWORD dwBoneIndex, D3DXMATRIX** ppMatrix)
{
	return CGraphicThingInstance::GetBoneMatrix (0, dwBoneIndex, ppMatrix);
}

BOOL CActorInstanceAccessor::GetBoneIndexByName (const char* c_szBoneName, int* pBoneIndex) const
{
	if (m_LODControllerVector.empty())
	{
		return FALSE;
	}

	const CGrannyModelInstance * c_pModelInstance = m_LODControllerVector[0]->GetModelInstance();
	c_pModelInstance->GetBoneIndexByName (c_szBoneName, pBoneIndex);

	return TRUE;
}

BOOL CActorInstanceAccessor::SetAccessorModel (CGraphicThing * pThing)
{
	assert (pThing);
	if (!pThing)
	{
		return FALSE;
	}

	ClearModel();

	pThing->AddReference();

	if (0 == pThing->GetModelCount())
	{
		LogBox ("[ERROR] SetAccessorModel: Not a model file.", "Error");
		pThing->Release();
		return FALSE;
	}

	if (CGrannyModel * pModel = pThing->GetModelPointer (0); !pModel)
	{
		LogBox ("[ERROR] SetAccessorModel: Not a valid model file.", "Error");
		pThing->Release();
		return FALSE;
	}

	CGraphicThingInstance::ReserveModelThing (2);
	CGraphicThingInstance::ReserveModelInstance (2);
	CGraphicThingInstance::RegisterModelThing (0, pThing);
	CGraphicThingInstance::SetModelInstance (0, 0, 0);

	m_pModelThing = pThing;

	return TRUE;
}

BOOL CActorInstanceAccessor::SetAccessorMotion (CGraphicThing * pThing)
{
	if (!pThing)
	{
		return FALSE;
	}

	ClearMotion();

	if (pThing->IsEmpty())
	{
		pThing->AddReference();
	}

	if (0 == pThing->GetMotionCount())
	{
		LogBox ("[ERROR] SetAccessorMotion: Not a motion file.", "Error");
		pThing->Release();
		return FALSE;
	}

	if (CGrannyMotion * pMotion = pThing->GetMotionPointer (0); !pMotion)
	{
		LogBox ("[ERROR] SetAccessorMotion: Not a valid motion file.", "Error");
		pThing->Release();
		return FALSE;
	}

	CGraphicThingInstance::RegisterMotionThing (0, pThing);
	SetMotion();

	m_pMotionThing = pThing;

	return TRUE;
}

BOOL CActorInstanceAccessor::IsModelThing()
{
	return nullptr != m_pModelThing;
}

BOOL CActorInstanceAccessor::IsMotionThing()
{
	return nullptr != m_pMotionThing;
}

void CActorInstanceAccessor::ClearModel()
{
	if (m_pModelThing)
	{
		m_pModelThing->Release();
	}

	m_pModelThing = nullptr;
}

void CActorInstanceAccessor::ClearMotion()
{
	if (m_pMotionThing)
	{
		m_pMotionThing->Release();
	}

	m_pMotionThing = nullptr;
}

void CActorInstanceAccessor::ClearAttachingEffect()
{
	__ClearAttachingEffect();
}

CActorInstanceAccessor::CActorInstanceAccessor()
{
	m_pModelThing = nullptr;
	m_pMotionThing = nullptr;
	m_bGr2AnimPlaying = FALSE;
	m_bBodyGr2Anim = FALSE;
	m_fWingScaleX = 1.0f;
	m_fWingScaleY = 1.0f;
	m_fWingScaleZ = 1.0f;

	m_kCurMotNode.fStartTime = 0.0f;
	m_kCurMotNode.fEndTime = 0.0f;
}
CActorInstanceAccessor::~CActorInstanceAccessor()
{
}
