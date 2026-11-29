#include "StdAfx.h"
#include "../eterbase/Debug.h"
#include "../eterlib/Camera.h"
#include "../eterBase/Timer.h"
#include "../eterBase/StartupLoadSync.h"
#include "ThingInstance.h"
#include "Thing.h"
#include "ModelInstance.h"
#include "../eterlib/ShaderManager.h"
#include "..\GameLib\GameType.h"
#include "..\GameLib\RaceData.h"
#include "..\GameLib\ActorInstanceInterface.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfDeformMonitor.h"
#endif

#include "../EterBase/StepTimer.h"
#include <atomic>
#include <cmath>

// Crowd PC LOD (visual-safe Extreme):
// SkipAttach → aura/arrow only.
// SkipHeavy → same attach FX set only (shine is FX path, not a mesh part).
// NEVER hide weapon/sash/hair/head/body — gear stays on BATCH_PC_* + VS_INST.
static inline bool ThingInstance_CrowdSkipPart(bool bSkipAttach, bool bSkipHeavy, std::size_t i)
{
	const bool bSkipFx = bSkipAttach || bSkipHeavy;
	if (!bSkipFx)
		return false;
#ifdef ENABLE_AURA_SYSTEM
	if (i == (std::size_t)CRaceData::PART_AURA)
		return true;
#endif
	if (i == (std::size_t)CRaceData::PART_ARROW_TYPE)
		return true;
	return false;
}

#ifdef ENABLE_OBJ_SCALLING
// Part scale/pos in local space, then world scale+rotation, then character translation.
// Never multiply into m_worldMatrix — that scales character translation and detaches
// sash ribbons (pamblica) from Bip01 Spine2 when sash scale != 1.
static inline void ThingInstance_ComposePartWorldMatrix(
	const Matrix& matPart,
	const Matrix& matScaleWorld,
	const Matrix& matRotation,
	const Vector3& v3Position,
	Matrix* pOut)
{
	Matrix matRotScaled;
	MatrixMultiply(&matRotScaled, &matScaleWorld, &matRotation);
	MatrixMultiply(pOut, &matPart, &matRotScaled);
	pOut->_41 += v3Position.x;
	pOut->_42 += v3Position.y;
	pOut->_43 += v3Position.z;
}
#endif

#if defined(ENABLE_OBJ_SCALLING) && defined(ENABLE_SASH_SYSTEM)
// Sash is Granny-attached to Bip01 Spine2. Deform world must match weapons
// (actor m_worldMatrix + optional local scale) — NEVER bake Spine2 translation
// again. The old ComposeSashSpineWorldMatrix double-parented the mesh, thrashed
// normals every frame, and made DX11 sphere specular strobe ("palpaie").
// item_scale Z is LeNnT feet compensation for m_TransformMatrix — skip on sash.
static inline void ThingInstance_ComposeSashAttachWorldMatrix(
	const Vector3& vScale,
	const Vector3& vPosXY,
	const Matrix& matWorld,
	Matrix* pOut)
{
	const float sx = (vScale.x > 0.0f) ? vScale.x : 1.0f;
	const float sy = (vScale.y > 0.0f) ? vScale.y : 1.0f;
	const float px = vPosXY.x;
	const float py = vPosXY.y;

	if (fabsf(sx - 1.0f) < 1.0e-4f && fabsf(sy - 1.0f) < 1.0e-4f
		&& fabsf(px) < 1.0e-4f && fabsf(py) < 1.0e-4f)
	{
		*pOut = matWorld;
		return;
	}

	Matrix matS, matT, matLocal;
	MatrixScaling(&matS, sx, sy, 1.0f);
	MatrixTranslation(&matT, px, py, 0.0f);
	MatrixMultiply(&matLocal, &matS, &matT);
	MatrixMultiply(pOut, &matLocal, &matWorld);
}

#endif

CDynamicPool<CGraphicThingInstance>		CGraphicThingInstance::ms_kPool;

CGraphicThing* CGraphicThingInstance::GetBaseThingPtr()
{
	if (m_modelThingSetVector.empty())
		return NULL;

	TModelThingSet& rkModelThingSet=m_modelThingSetVector[0];
	if (rkModelThingSet.m_pLODThingRefVector.empty())
		return NULL;

	CGraphicThing::TRef* proThing=rkModelThingSet.m_pLODThingRefVector[0];
	if (!proThing)
		return NULL;

	CGraphicThing::TRef roThing=*proThing;
	return roThing.GetPointer();
}

bool CGraphicThingInstance::LessRenderOrder(CGraphicThingInstance* pkThingInst)
{
	return (GetBaseThingPtr()<pkThingInst->GetBaseThingPtr());
}

void CGraphicThingInstance::CreateSystem(UINT uCapacity)
{
	ms_kPool.Create(uCapacity);
}

void CGraphicThingInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

CGraphicThingInstance* CGraphicThingInstance::New()
{
	return ms_kPool.Alloc();
}

void CGraphicThingInstance::Delete(CGraphicThingInstance* pkThingInst)
{
	pkThingInst->Clear();
	ms_kPool.Free(pkThingInst);
}

void CGraphicThingInstance::SetMotionAtEnd()
{
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), std::mem_fn(&CGrannyLODController::SetMotionAtEnd));
}

bool CGraphicThingInstance::Picking(const Vector3 & v, const Vector3 & dir, float & out_x, float & out_y)
{
	if (!m_pHeightAttributeInstance)
		return false;
	return m_pHeightAttributeInstance->Picking(v,dir,out_x,out_y);
}

void CGraphicThingInstance::OnUpdateCollisionData(const CStaticCollisionDataVector * pscdVector)
{
	assert(pscdVector);
	CStaticCollisionDataVector::const_iterator it;
	for(it = pscdVector->begin();it!=pscdVector->end();++it)
	{
		AddCollision(&(*it),&GetMatrix());
	}
}

void CGraphicThingInstance::OnUpdateHeighInstance(CAttributeInstance * pAttributeInstance)
{
	assert(pAttributeInstance);
	SetHeightInstance(pAttributeInstance);
}

bool CGraphicThingInstance::OnGetObjectHeight(float fX, float fY, float * pfHeight)
{
	if (m_pHeightAttributeInstance && m_pHeightAttributeInstance->GetHeight(fX, fY, pfHeight))
		return true;
	return false;
}

void CGraphicThingInstance::BuildBoundingSphere()
{
	Vector3 v3Min, v3Max;
	GetBoundBox(0, &v3Min, &v3Max);

#ifdef ENABLE_SASH_SYSTEM
	// Union sash mesh bounds so long carpa is not frustum-culled mid-ribbon.
	if (CheckModelInstanceIndex((int)CRaceData::PART_SASH))
	{
		Vector3 vSashMin, vSashMax;
		if (GetBoundBox((DWORD)CRaceData::PART_SASH, &vSashMin, &vSashMax))
		{
			v3Min.x = fMIN(v3Min.x, vSashMin.x);
			v3Min.y = fMIN(v3Min.y, vSashMin.y);
			v3Min.z = fMIN(v3Min.z, vSashMin.z);
			v3Max.x = fMAX(v3Max.x, vSashMax.x);
			v3Max.y = fMAX(v3Max.y, vSashMax.y);
			v3Max.z = fMAX(v3Max.z, vSashMax.z);
		}
	}
#endif

	m_v3Center = (v3Min + v3Max) * 0.5f;
	Vector3 vDelta = (v3Max - v3Min);
	m_fRadius = Vec3Length(&vDelta) * 0.5f + 80.0f;
}

bool CGraphicThingInstance::GetBoundingSphere(Vector3 & v3Center, float & fRadius)
{
	if (m_fRadius <= 0)
	{
		BuildBoundingSphere();

		fRadius = m_fRadius;
		v3Center = m_v3Center;
	}
	else
	{
		fRadius = m_fRadius;
		v3Center = m_v3Center;
	}

	Vec3TransformCoord(&v3Center, &v3Center, &GetMatrix());
	return true;
}

void CGraphicThingInstance::BuildBoundingAABB()
{
	Vector3 v3Min, v3Max;
	GetBoundBox(0, &v3Min, &v3Max);
	m_v3Center = (v3Min + v3Max) * 0.5f;
	m_v3Min = v3Min;
	m_v3Max = v3Max;
}

bool CGraphicThingInstance::GetBoundingAABB(Vector3 & v3Min, Vector3 & v3Max)
{
	BuildBoundingAABB();

	v3Min = m_v3Min;
	v3Max = m_v3Max;

	Vec3TransformCoord(&m_v3Center, &m_v3Center, &GetMatrix());
	return true;
}

void CGraphicThingInstance::CalculateBBox()
{
	GetBoundBox(&m_v3BBoxMin, &m_v3BBoxMax);

	m_v4TBBox[0] = Vector4(m_v3BBoxMin.x, m_v3BBoxMin.y, m_v3BBoxMin.z, 1.0f);
	m_v4TBBox[1] = Vector4(m_v3BBoxMin.x, m_v3BBoxMax.y, m_v3BBoxMin.z, 1.0f);
	m_v4TBBox[2] = Vector4(m_v3BBoxMax.x, m_v3BBoxMin.y, m_v3BBoxMin.z, 1.0f);
	m_v4TBBox[3] = Vector4(m_v3BBoxMax.x, m_v3BBoxMax.y, m_v3BBoxMin.z, 1.0f);
	m_v4TBBox[4] = Vector4(m_v3BBoxMin.x, m_v3BBoxMin.y, m_v3BBoxMax.z, 1.0f);
	m_v4TBBox[5] = Vector4(m_v3BBoxMin.x, m_v3BBoxMax.y, m_v3BBoxMax.z, 1.0f);
	m_v4TBBox[6] = Vector4(m_v3BBoxMax.x, m_v3BBoxMin.y, m_v3BBoxMax.z, 1.0f);
	m_v4TBBox[7] = Vector4(m_v3BBoxMax.x, m_v3BBoxMax.y, m_v3BBoxMax.z, 1.0f);

	const Matrix & c_rmatTransform = GetMatrix();

	for (DWORD i = 0; i < 8; ++i)
	{
		Vec4Transform(&m_v4TBBox[i], &m_v4TBBox[i], &c_rmatTransform);
		if (0 == i)
		{
			m_v3TBBoxMin.x = m_v4TBBox[i].x;
			m_v3TBBoxMin.y = m_v4TBBox[i].y;
			m_v3TBBoxMin.z = m_v4TBBox[i].z;
			m_v3TBBoxMax.x = m_v4TBBox[i].x;
			m_v3TBBoxMax.y = m_v4TBBox[i].y;
			m_v3TBBoxMax.z = m_v4TBBox[i].z;
		}
		else
		{
			if (m_v3TBBoxMin.x > m_v4TBBox[i].x)
				m_v3TBBoxMin.x = m_v4TBBox[i].x;
			if (m_v3TBBoxMax.x < m_v4TBBox[i].x)
				m_v3TBBoxMax.x = m_v4TBBox[i].x;
			if (m_v3TBBoxMin.y > m_v4TBBox[i].y)
				m_v3TBBoxMin.y = m_v4TBBox[i].y;
			if (m_v3TBBoxMax.y < m_v4TBBox[i].y)
				m_v3TBBoxMax.y = m_v4TBBox[i].y;
			if (m_v3TBBoxMin.z > m_v4TBBox[i].z)
				m_v3TBBoxMin.z = m_v4TBBox[i].z;
			if (m_v3TBBoxMax.z < m_v4TBBox[i].z)
				m_v3TBBoxMax.z = m_v4TBBox[i].z;
		}
	}
}

bool CGraphicThingInstance::CreateDeviceObjects()
{
	CGrannyLODController::FCreateDeviceObjects createDeviceObjects;
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), createDeviceObjects);
	return true;
}

void CGraphicThingInstance::DestroyDeviceObjects()
{
	CGrannyLODController::FDestroyDeviceObjects destroyDeviceObjects;
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), destroyDeviceObjects);
}

bool CGraphicThingInstance::CheckModelInstanceIndex(int iModelInstance)
{
	if (iModelInstance < 0)
		return false;

	int max = (int)(m_LODControllerVector.size());

	if (iModelInstance >= max)
		return false;

	return true;
}

bool CGraphicThingInstance::CheckModelThingIndex(int iModelThing)
{
	if (iModelThing < 0)
		return false;

	int max = (int)(m_modelThingSetVector.size());

	if (iModelThing >= max)
		return false;

	return true;
}

bool CGraphicThingInstance::CheckMotionThingIndex(DWORD dwMotionKey)
{
	if (m_roMotionThingMap.find(dwMotionKey) != m_roMotionThingMap.end())
		return true;

	std::unordered_map<DWORD, std::map<DWORD, CGraphicThing::TRef *> >::iterator itRace = ms_roMotionThingMap.find(GetMotionIndex());
	if (itRace == ms_roMotionThingMap.end())
		return false;

	return itRace->second.find(dwMotionKey) != itRace->second.end();
}

bool CGraphicThingInstance::GetMotionThingPointer(DWORD dwKey, CGraphicThing ** ppMotion)
{
	std::map<DWORD, CGraphicThing::TRef *>::iterator itor = m_roMotionThingMap.find(dwKey);
	if (itor != m_roMotionThingMap.end())
	{
		*ppMotion = itor->second->GetPointer();
		return true;
	}

	std::unordered_map<DWORD, std::map<DWORD, CGraphicThing::TRef *> >::iterator itRace = ms_roMotionThingMap.find(GetMotionIndex());
	if (itRace == ms_roMotionThingMap.end())
		return false;

	std::map<DWORD, CGraphicThing::TRef *>::iterator itKey = itRace->second.find(dwKey);
	if (itKey == itRace->second.end())
		return false;

	*ppMotion = itKey->second->GetPointer();
	return true;
}

bool CGraphicThingInstance::IsMotionThing()
{
	if (!m_roMotionThingMap.empty())
		return true;
	return ms_roMotionThingMap.find(GetMotionIndex()) != ms_roMotionThingMap.end();
}

void CGraphicThingInstance::ReserveModelInstance(int iCount)
{
	stl_wipe(m_LODControllerVector);

	for (int i = 0; i < iCount; ++i)
	{
		CGrannyLODController * pInstance = new CGrannyLODController;
		m_LODControllerVector.push_back(pInstance);
	}
}

void CGraphicThingInstance::ReserveModelThing(int iCount)
{
	m_modelThingSetVector.resize(iCount);
}

bool CGraphicThingInstance::FindBoneIndex(int iModelInstance, const char* c_szBoneName, int* iRetBone)
{
	assert(CheckModelInstanceIndex(iModelInstance));

	CGrannyModelInstance * pModelInstance = m_LODControllerVector[iModelInstance]->GetModelInstance();

	if (!pModelInstance)
		return false;

	return pModelInstance->GetBoneIndexByName(c_szBoneName, iRetBone);
}

void CGraphicThingInstance::AttachModelInstance(int iDstModelInstance, const char * c_szBoneName, int iSrcModelInstance)
{
	if (!CheckModelInstanceIndex(iSrcModelInstance))
	{
		TraceError("CGraphicThingInstance::AttachModelInstance(iDstModelInstance=%d, c_szBoneName=%s, iSrcModelInstance=%d)", iDstModelInstance, c_szBoneName, iSrcModelInstance);
		return;
	}
	if (!CheckModelInstanceIndex(iDstModelInstance))
	{
		TraceError("CGraphicThingInstance::AttachModelInstance(iDstModelInstance=%d, c_szBoneName=%s, iSrcModelInstance=%d)", iDstModelInstance, c_szBoneName, iSrcModelInstance);
		return;
	}

	CGrannyLODController * pSrcLODController = m_LODControllerVector[iSrcModelInstance];
	CGrannyLODController * pDstLODController = m_LODControllerVector[iDstModelInstance];
	pDstLODController->AttachModelInstance(pSrcLODController, c_szBoneName);
}

void CGraphicThingInstance::AttachModelInstance(int iDstModelInstance, const char * c_szBoneName, CGraphicThingInstance & rSrcInstance, int iSrcModelInstance)
{
	if (!CheckModelInstanceIndex(iDstModelInstance))
	{
		TraceError("CGraphicThingInstance::AttachModelInstance(iDstModelInstance=%d, c_szBoneName=%s, iSrcModelInstance=%d)", iDstModelInstance, c_szBoneName, iSrcModelInstance);
		return;
	}
	if (!rSrcInstance.CheckModelInstanceIndex(iSrcModelInstance))
	{
		TraceError("CGraphicThingInstance::AttachModelInstance(iDstModelInstance=%d, c_szBoneName=%s, iSrcModelInstance=%d)", iDstModelInstance, c_szBoneName, iSrcModelInstance);
		return;
	}

	CGrannyLODController * pDstLODController = m_LODControllerVector[iDstModelInstance];
	CGrannyLODController * pSrcLODController = rSrcInstance.m_LODControllerVector[iSrcModelInstance];
	pDstLODController->AttachModelInstance(pSrcLODController, c_szBoneName);
}

void CGraphicThingInstance::DetachModelInstance(int iDstModelInstance, CGraphicThingInstance & rSrcInstance, int iSrcModelInstance)
{
	if (!CheckModelInstanceIndex(iDstModelInstance))
	{
		TraceError("CGraphicThingInstance::AttachModelInstance(iDstModelInstance=%d, iSrcModelInstance=%d)", iDstModelInstance, iSrcModelInstance);
		return;
	}
	if (!rSrcInstance.CheckModelInstanceIndex(iSrcModelInstance))
	{
		TraceError("CGraphicThingInstance::AttachModelInstance(iDstModelInstance=%d, iSrcModelInstance=%d)", iDstModelInstance, iSrcModelInstance);
		return;
	}

	CGrannyLODController * pDstLODController = m_LODControllerVector[iDstModelInstance];
	CGrannyLODController * pSrcLODController = rSrcInstance.m_LODControllerVector[iSrcModelInstance];
	pDstLODController->DetachModelInstance(pSrcLODController);
}

bool CGraphicThingInstance::GetBonePosition(int iModelIndex, int iBoneIndex, float * pfx, float * pfy, float * pfz)
{
	assert(CheckModelInstanceIndex(iModelIndex));

	CGrannyModelInstance * pModelInstance = m_LODControllerVector[iModelIndex]->GetModelInstance();

	if (!pModelInstance)
		return false;

	const float * pfMatrix = pModelInstance->GetBoneMatrixPointer(iBoneIndex);

	*pfx = pfMatrix[12];
	*pfy = pfMatrix[13];
	*pfz = pfMatrix[14];
	return true;
}
bool CGraphicThingInstance::SetModelInstance(int iDstModelInstance, int iSrcModelThing, int iSrcModel,int iSkelInstance)
{
	if (!CheckModelInstanceIndex(iDstModelInstance))
	{
		TraceError("CGraphicThingInstance::SetModelInstance(iDstModelInstance=%d, pModelThing=%d, iSrcModel=%d)\n", iDstModelInstance, iSrcModelThing, iSrcModel);
		return false;
	}
	if (!CheckModelThingIndex(iSrcModelThing))
	{
		TraceError("CGraphicThingInstance::SetModelInstance(iDstModelInstance=%d, pModelThing=%d, iSrcModel=%d)\n", iDstModelInstance, iSrcModelThing, iSrcModel);
		return false;
	}

	CGrannyLODController * pController = m_LODControllerVector[iDstModelInstance];
	if (!pController)
		return false;

	// HAIR_LINK
	CGrannyLODController * pSkelController = NULL;
	if (iSkelInstance != DONTUSEVALUE)
	{
		if (!CheckModelInstanceIndex(iSkelInstance))
		{
			TraceError("CGraphicThingInstance::SetModelInstanceByOtherSkeletonInstance(iSkelInstance=%d, iDstModelInstance=%d, pModelThing=%d, iSrcModel=%d)\n", iSkelInstance, iDstModelInstance, iSrcModelThing, iSrcModel);
			return false;
		}
		pSkelController = m_LODControllerVector[iSkelInstance];
		if (!pSkelController)
			return false;
	}
	// END_OF_HAIR_LINK

	TModelThingSet & rModelThingSet = m_modelThingSetVector[iSrcModelThing];

	pController->Clear();

	for (DWORD i = 0; i < rModelThingSet.m_pLODThingRefVector.size(); ++i)
	{
		if (rModelThingSet.m_pLODThingRefVector[i]->IsNull())
			return false;

		pController->AddModel(rModelThingSet.m_pLODThingRefVector[i]->GetPointer(), iSrcModel, pSkelController);
	}
	return true;
}

void CGraphicThingInstance::SetMaterialImagePointer(UINT ePart, const char* c_szImageName, CGraphicImage* pImage)
{
	if (ePart>=m_LODControllerVector.size())
	{
		TraceError("CGraphicThingInstance::SetMaterialImagePointer(ePart(%d)<uPartCount(%d), c_szImageName=%s, pImage=%s) - ePart OUT OF RANGE",
			ePart, m_LODControllerVector.size(), c_szImageName, pImage->GetFileName());

		return;
	}

	if (!m_LODControllerVector[ePart])
	{
		TraceError("CGraphicThingInstance::SetMaterialImagePointer(ePart(%d), c_szImageName=%s, pImage=%s) - ePart Data is NULL",
			ePart, m_LODControllerVector.size(), c_szImageName, pImage->GetFileName());

		return;
	}

	m_LODControllerVector[ePart]->SetMaterialImagePointer(c_szImageName, pImage);
}

void CGraphicThingInstance::SetMaterialData(UINT ePart, const char* c_szImageName, SMaterialData kMaterialData)
{
	if (ePart>=m_LODControllerVector.size())
	{
		TraceError("CGraphicThingInstance::SetMaterialData(ePart(%d)<uPartCount(%d)) - ePart OUT OF RANGE",
			ePart, m_LODControllerVector.size());

		return;
	}

	if (!m_LODControllerVector[ePart])
	{
		TraceError("CGraphicThingInstance::SetMaterialData(ePart(%d)) - ePart Data is NULL",
			ePart, m_LODControllerVector.size());

		return;
	}

	m_LODControllerVector[ePart]->SetMaterialData(c_szImageName, kMaterialData);
}

void CGraphicThingInstance::SetSpecularInfo(UINT ePart, const char* c_szMtrlName, BOOL bEnable, float fPower)
{
	if (ePart>=m_LODControllerVector.size())
	{
		TraceError("CGraphicThingInstance::SetSpecularInfo(ePart(%d)<uPartCount(%d)) - ePart OUT OF RANGE",
			ePart, m_LODControllerVector.size());

		return;
	}

	if (!m_LODControllerVector[ePart])
	{
		TraceError("CGraphicThingInstance::SetSpecularInfo(ePart(%d)) - ePart Data is NULL",
			ePart, m_LODControllerVector.size());

		return;
	}

	m_LODControllerVector[ePart]->SetSpecularInfo(c_szMtrlName, bEnable, fPower);
}

bool CGraphicThingInstance::SetMotion(DWORD dwMotionKey, float blendTime, int loopCount, float speedRatio)
{
	CGraphicThing * pMotionThing = NULL;
	if (!GetMotionThingPointer(dwMotionKey, &pMotionThing) || !pMotionThing)
		return false;

	if (!pMotionThing->CheckMotionIndex(0))
		return false;

	// Body motion belongs on PART_MAIN only. Applying warrior WAIT to sash/weapon
	// LODs overwrote their own GR2 clip and exploded the acce on mounts.
	if (m_LODControllerVector.empty())
		return false;
	CGrannyLODController* pMain = m_LODControllerVector[0];
	if (!pMain || !pMain->isModelInstance())
		return false;
	pMain->SetMotionPointer(
		pMotionThing->GetMotionPointer(0).get(),
		blendTime,
		loopCount,
		speedRatio);
	return true;
}

bool CGraphicThingInstance::ChangeMotion(DWORD dwMotionKey, int loopCount, float speedRatio)
{
	CGraphicThing * pMotionThing = NULL;
	if (!GetMotionThingPointer(dwMotionKey, &pMotionThing) || !pMotionThing)
		return false;

	if (!pMotionThing->CheckMotionIndex(0))
		return false;

	if (m_LODControllerVector.empty())
		return false;
	CGrannyLODController* pMain = m_LODControllerVector[0];
	if (!pMain || !pMain->isModelInstance())
		return false;
	pMain->ChangeMotionPointer(
		pMotionThing->GetMotionPointer(0).get(),
		loopCount,
		speedRatio);
	return true;
}

void CGraphicThingInstance::SetEndStopMotion()
{
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), CGrannyLODController::FEndStopMotionPointer());
}

void CGraphicThingInstance::RegisterModelThing(int iModelThing, CGraphicThing * pModelThing)
{
	if (!CheckModelThingIndex(iModelThing))
	{
		TraceError("CGraphicThingInstance::RegisterModelThing(iModelThing=%d, pModelThing=%s)\n", iModelThing, pModelThing->GetFileName());
		return;
	}

	m_modelThingSetVector[iModelThing].Clear();

	if (pModelThing)
		RegisterLODThing(iModelThing, pModelThing);
}

void CGraphicThingInstance::RegisterLODThing(int iModelThing, CGraphicThing * pModelThing)
{
	assert(CheckModelThingIndex(iModelThing));
	CGraphicThing::TRef * pModelRef = new CGraphicThing::TRef;
	pModelRef->SetPointer(pModelThing);
	m_modelThingSetVector[iModelThing].m_pLODThingRefVector.push_back(pModelRef);
}

void CGraphicThingInstance::RegisterMotionThing(DWORD dwMotionKey, CGraphicThing* pMotionThing)
{
	CGraphicThing::TRef * pMotionRef = new CGraphicThing::TRef;
	pMotionRef->SetPointer(pMotionThing);
	m_roMotionThingMap.insert(std::map<DWORD, CGraphicThing::TRef *>::value_type(dwMotionKey, pMotionRef));
}

void CGraphicThingInstance::ResetLocalTime()
{
	//m_clockLast = GrannyGetSystemSeconds();
	m_fLastLocalTime = 0.0f;
	m_fLocalTime = 0.0f;

	CGrannyLODController::FResetLocalTime resetLocalTime;
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), resetLocalTime);
}

/*
void CGraphicThingInstance::SetMotionSpeed(float fRate)
{
	m_fMotionTimeSpeed = fRate;
}
*/
void CGraphicThingInstance::InsertDelay(float fDelay)
{
	m_fDelay = fDelay;
}

float CGraphicThingInstance::GetLastLocalTime()
{
	return m_fLastLocalTime;
}

float CGraphicThingInstance::GetLocalTime()
{
	return m_fLocalTime;
}

float CGraphicThingInstance::GetSecondElapsed()
{
	return m_fSecondElapsed;
}

float CGraphicThingInstance::GetAverageSecondElapsed()
{
	return m_fAverageSecondElapsed;
}

bool CGraphicThingInstance::Intersect(float* pu, float* pv, float* pt)
{
	if (!CGraphicObjectInstance::isShow())
		return false;
	if (!m_bUpdated)
		return false;

	if (m_LODControllerVector.empty())
	{
		//TraceError("CGraphicThingInstance::Intersect - m_LODControllerVector is empty");
		return false;
	}

	return m_LODControllerVector[0]->Intersect(&GetMatrix(), pu, pv, pt);
}

void CGraphicThingInstance::GetBoundBox(Vector3* vtMin, Vector3* vtMax)
{
	vtMin->x = vtMin->y = vtMin->z = 100000.0f;
	vtMax->x = vtMax->y = vtMax->z = -100000.0f;
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), CGrannyLODController::FBoundBox(vtMin, vtMax));
}

BOOL CGraphicThingInstance::GetBoundBox(DWORD dwModelInstanceIndex, Vector3 * vtMin, Vector3 * vtMax)
{
	if (!CheckModelInstanceIndex(dwModelInstanceIndex))
		return FALSE;

	vtMin->x = vtMin->y = vtMin->z = 100000.0f;
	vtMax->x = vtMax->y = vtMax->z = -100000.0f;

	CGrannyLODController * pController = m_LODControllerVector[dwModelInstanceIndex];
	if (!pController->isModelInstance())
		return FALSE;

	CGrannyModelInstance * pModelInstance = pController->GetModelInstance();
	pModelInstance->GetBoundBox(vtMin, vtMax);
	return TRUE;
}

BOOL CGraphicThingInstance::GetBoneMatrix(DWORD dwModelInstanceIndex, DWORD dwBoneIndex, Matrix ** ppMatrix)
{
	if (!CheckModelInstanceIndex(dwModelInstanceIndex))
		return FALSE;

	CGrannyModelInstance * pModelInstance = m_LODControllerVector[dwModelInstanceIndex]->GetModelInstance();
	if (!pModelInstance)
		return FALSE;

	*ppMatrix = (Matrix *)pModelInstance->GetBoneMatrixPointer(dwBoneIndex);
	if (!*ppMatrix)
		return FALSE;

	return TRUE;
}

BOOL CGraphicThingInstance::GetCompositeBoneMatrix(DWORD dwModelInstanceIndex, DWORD dwBoneIndex, Matrix ** ppMatrix)
{
	if (!CheckModelInstanceIndex(dwModelInstanceIndex))
		return FALSE;

	CGrannyModelInstance * pModelInstance = m_LODControllerVector[dwModelInstanceIndex]->GetModelInstance();
	if (!pModelInstance)
	{
		//TraceError("CGraphicThingInstance::GetCompositeBoneMatrix(dwModelInstanceIndex=%d, dwBoneIndex=%d, Matrix ** ppMatrix)", dwModelInstanceIndex, dwBoneIndex);
		return FALSE;
	}

	*ppMatrix = (Matrix *)pModelInstance->GetCompositeBoneMatrixPointer(dwBoneIndex);

	return *ppMatrix != NULL;
}

void CGraphicThingInstance::UpdateTransform(Matrix * pMatrix, float fSecondsElapsed, int iModelInstanceIndex)
{
	//TraceError("%s",GetBaseThingPtr()->GetFileName());
	int nLODCount=(int)(m_LODControllerVector.size());
	if (iModelInstanceIndex>=nLODCount)
	{
		//TraceError("void CGraphicThingInstance::UpdateTransform(pMatrix, fSecondsElapsed=%f, iModelInstanceIndex=%d/nLODCount=%d)",
		//	fSecondsElapsed, iModelInstanceIndex, nLODCount);
		return;
	}

	CGrannyLODController* pkLODCtrl=m_LODControllerVector[iModelInstanceIndex];
	if (!pkLODCtrl)
	{
		//TraceError("void CGraphicThingInstance::UpdateTransform(pMatrix, fSecondsElapsed=%f, iModelInstanceIndex=%d/nLODCount=%d) - m_LODControllerVector[iModelInstanceIndex] == NULL",
		//	fSecondsElapsed, iModelInstanceIndex, nLODCount);
		return;
	}

	CGrannyModelInstance * pModelInstance = pkLODCtrl->GetModelInstance();
	if (!pModelInstance)
	{
	/*	TraceError("void CGraphicThingInstance::UpdateTransform(pMatrix, fSecondsElapsed=%f, iModelInstanceIndex=%d/nLODCount=%d) - pkLODCtrl->GetModelInstance() == NULL",
			fSecondsElapsed, iModelInstanceIndex, nLODCount);*/
		return;
	}

	pModelInstance->UpdateTransform(pMatrix, fSecondsElapsed);
}

#ifdef ENABLE_ACCE_COSTUME_SYSTEM
void CGraphicThingInstance::RecalcAccePositionMatrixFromBoneMatrix()
{
	if (m_LODControllerVector.empty())
		return;

	const CGrannyModelInstance* pModelInstance = m_LODControllerVector[0]->GetModelInstance();
	if (!pModelInstance)
		return;

	int iBoneIndex = 0;
	pModelInstance->GetBoneIndexByName("Bip01 Spine2", &iBoneIndex);
	auto cmatBoneMatrix = reinterpret_cast<const Matrix*>(pModelInstance->GetBoneMatrixPointer(iBoneIndex));
	if (cmatBoneMatrix)
	{
		Vector3 v3ScaleCenter = Vector3(0.0f, 0.0f, 0.0f);
		const float fAccePosX = cmatBoneMatrix->_41;
		const float fAccePosY = cmatBoneMatrix->_42;
		const float fAccePosZ = cmatBoneMatrix->_43;
		MatrixIdentity(&m_matScale);
		if (m_bAttachedAcceRace)
		{
			v3ScaleCenter.x = fAccePosX;
			v3ScaleCenter.y = fAccePosY;
		}
		else
		{
			v3ScaleCenter.x = fAccePosX - 18.0f;
			v3ScaleCenter.y = -40.0f;
		}
		v3ScaleCenter.z = fAccePosZ;
		const Quaternion qRot = Quaternion(0.0f, 0.0f, 0.0f, 0.0f);
		MatrixTransformation(&m_matScale, &v3ScaleCenter, &qRot, &m_v3ScaleAcce, NULL, NULL, NULL);
	}

	Matrix matTemp;
	MatrixMultiply(&matTemp, &m_matScaleWorld, &m_matScale);
	m_matAbsoluteTrans = matTemp * m_mRotation;
	m_matAbsoluteTrans._41 += m_v3Position.x;
	m_matAbsoluteTrans._42 += m_v3Position.y;
	m_matAbsoluteTrans._43 += m_v3Position.z;
}
#endif

void CGraphicThingInstance::DeformAll()
{
	m_bUpdated = true;

	for (auto i = 0; i != m_LODControllerVector.size(); i++)
	{
		if (m_bSkipPrimaryModelRender && i == 0)
			continue;
		if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, (std::size_t)i))
			continue;
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (pkLOD && pkLOD->isModelInstance())
		{
			#ifdef ENABLE_ACCE_COSTUME_SYSTEM
			if (i == CRaceData::PART_ACCE)
			{
				RecalcAccePositionMatrixFromBoneMatrix();
				pkLOD->DeformAll(&m_matAbsoluteTrans);
				continue;
			}
			#endif
#ifdef ENABLE_SASH_SYSTEM
			if (i == (int)CRaceData::PART_SASH)
			{
#if defined(ENABLE_OBJ_SCALLING)
				Matrix matSash;
				ThingInstance_ComposeSashAttachWorldMatrix(
					m_v3Scale, m_v3ScalePosition, m_worldMatrix,
					&matSash);
				pkLOD->DeformAll(&matSash);
#else
				pkLOD->DeformAll(&m_worldMatrix);
#endif
				continue;
			}
#endif
#ifdef ENABLE_OBJ_SCALLING
			{
				auto it = m_mapPartTransforms.find(i);
				if (it != m_mapPartTransforms.end())
				{
					Matrix matCombined;
					ThingInstance_ComposePartWorldMatrix(it->second, m_matScaleWorld, m_mRotation, m_v3Position, &matCombined);
					pkLOD->DeformAll(&matCombined);
					continue;
				}
			}
#endif
			pkLOD->DeformAll(&m_worldMatrix);
		}
	}
}

void CGraphicThingInstance::DeformNoSkin()
{
	m_bUpdated = true;

	for (auto i = 0; i != m_LODControllerVector.size(); i++)
	{
		if (m_bSkipPrimaryModelRender && i == 0)
			continue;
		if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, (std::size_t)i))
			continue;
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (pkLOD && pkLOD->isModelInstance())
		{
			#ifdef ENABLE_ACCE_COSTUME_SYSTEM
			if (i == CRaceData::PART_ACCE)
			{
				RecalcAccePositionMatrixFromBoneMatrix();
				pkLOD->DeformNoSkin(&m_matAbsoluteTrans);
				continue;
			}
			#endif
#ifdef ENABLE_SASH_SYSTEM
			if (i == (int)CRaceData::PART_SASH)
			{
#if defined(ENABLE_OBJ_SCALLING)
				Matrix matSash;
				ThingInstance_ComposeSashAttachWorldMatrix(
					m_v3Scale, m_v3ScalePosition, m_worldMatrix,
					&matSash);
				pkLOD->DeformNoSkin(&matSash);
#else
				pkLOD->DeformNoSkin(&m_worldMatrix);
#endif
				continue;
			}
#endif
#ifdef ENABLE_OBJ_SCALLING
			{
				auto it = m_mapPartTransforms.find(i);
				if (it != m_mapPartTransforms.end())
				{
					Matrix matCombined;
					ThingInstance_ComposePartWorldMatrix(it->second, m_matScaleWorld, m_mRotation, m_v3Position, &matCombined);
					pkLOD->DeformNoSkin(&matCombined);
					continue;
				}
			}
#endif
			pkLOD->DeformNoSkin(&m_worldMatrix);
		}
	}
}

void CGraphicThingInstance::DeformNoSkinStatic()
{
	m_bUpdated = true;

	for (auto i = 0; i != m_LODControllerVector.size(); i++)
	{
		if (m_bSkipPrimaryModelRender && i == 0)
			continue;
		if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, (std::size_t)i))
			continue;
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (!pkLOD || !pkLOD->isModelInstance())
			continue;
#ifdef ENABLE_SASH_SYSTEM
		// Shadow path must match Deform/DeformNoSkin sash world — plain worldMatrix
		// made the ribbon shadow jump when OnRenderToShadowMap forced a static deform.
		if (i == (int)CRaceData::PART_SASH)
		{
#if defined(ENABLE_OBJ_SCALLING)
			Matrix matSash;
			ThingInstance_ComposeSashAttachWorldMatrix(
				m_v3Scale, m_v3ScalePosition, m_worldMatrix,
				&matSash);
			pkLOD->DeformNoSkinStatic(&matSash);
#else
			pkLOD->DeformNoSkinStatic(&m_worldMatrix);
#endif
			continue;
		}
#endif
#ifdef ENABLE_OBJ_SCALLING
		{
			auto it = m_mapPartTransforms.find(i);
			if (it != m_mapPartTransforms.end())
			{
				Matrix matCombined;
				ThingInstance_ComposePartWorldMatrix(it->second, m_matScaleWorld, m_mRotation, m_v3Position, &matCombined);
				pkLOD->DeformNoSkinStatic(&matCombined);
				continue;
			}
		}
#endif
		pkLOD->DeformNoSkinStatic(&m_worldMatrix);
	}
}

bool CGraphicThingInstance::EnsureStaticDeformCached()
{
	if (m_bStaticDeformValid &&
		memcmp(&m_matLastStaticDeform, &m_worldMatrix, sizeof(Matrix)) == 0)
		return false;

	DeformNoSkinStatic();
	m_matLastStaticDeform = m_worldMatrix;
	m_bStaticDeformValid = true;
	return true;
}

void CGraphicThingInstance::InvalidateRestWorldPose()
{
	for (auto i = 0; i != m_LODControllerVector.size(); i++)
	{
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (pkLOD && pkLOD->isModelInstance())
			pkLOD->InvalidateRestWorldPose();
	}
}

#ifdef ENABLE_MESH_DEFORM_CS
void CGraphicThingInstance::FlushDeferredMeshDeformCS()
{
	for (auto i = 0; i != m_LODControllerVector.size(); i++)
	{
		if (m_bSkipPrimaryModelRender && i == 0)
			continue;
		if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, (std::size_t)i))
			continue;
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (!pkLOD || !pkLOD->isModelInstance())
			continue;
		CGrannyModelInstance* pModel = pkLOD->GetModelInstance();
		if (pModel)
			pModel->FlushDeferredMeshDeformCS();
	}
}

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
void CGraphicThingInstance::SetMeshDeformBatchAllowed(bool bAllow)
{
	for (auto i = 0; i != m_LODControllerVector.size(); i++)
	{
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (!pkLOD || !pkLOD->isModelInstance())
			continue;
		CGrannyModelInstance* pModel = pkLOD->GetModelInstance();
		if (!pModel)
			continue;
		// Same-SRV groups only (Flush splits by input SRV). Body+hair+weapon+sash
		// leftovers that share a GR2 can mega-batch — F9 batch=0 was weapon/sash
		// forced solo (PreferPrivate size-1) while plaza had 700+ unique CS.
		// SkipCS meshes skin in VS_INST — never Allowed (stale batch gen / empty UAV).
		// Part indices match CRaceData::EParts (EterGrnLib cannot include RaceData).
		const bool bLodOk = (i == 0)   // PART_MAIN
			|| (i == 1)               // PART_WEAPON
			|| (i == 3)               // PART_WEAPON_LEFT
#if defined(ENABLE_BATCH_PC_HAIR) && ENABLE_BATCH_PC_HAIR
			|| (i == 4)               // PART_HAIR
#endif
#ifdef ENABLE_SASH_SYSTEM
			|| (i == 5)               // PART_SASH
#endif
			;
		const bool bPartOk = bAllow && bLodOk && !pModel->IsSkipMeshDeformCS();
		pModel->SetMeshDeformBatchAllowed(bPartOk);
	}
}
#endif
#endif

void CGraphicThingInstance::OnDeform()
{
	// NEVER set m_bUpdated before work — budget/distance early-return left
	// Updated=true with zero bones/CS → spawn-at-distance mesh explode.

	// Idle FreezeModelClock: Granny pose unchanged — VS_INST reuses last composites.
	// InstanceBase usually returns before this; keep as safety for SkipCS pack paths.
	if (m_bFreezeModelClock && m_bUpdated)
	{
#ifdef ENABLE_MESH_DEFORM_CS
		// Frozen idle without a valid CS skin → still deform once (else invisible mesh).
		bool bNeedCs = false;
		for (auto i = 0; i != m_LODControllerVector.size(); i++)
		{
			CGrannyLODController* pkLOD = m_LODControllerVector[i];
			if (!pkLOD || !pkLOD->isModelInstance())
				continue;
			CGrannyModelInstance* pModel = pkLOD->GetModelInstance();
			if (!pModel || pModel->IsEmpty())
				continue;
			if (pModel->IsSkipMeshDeformCS())
				continue;
			if (pModel->IsMeshDeformCSReady() && !pModel->IsMeshDeformCSHasValidOutput())
			{
				bNeedCs = true;
				break;
			}
		}
		if (!bNeedCs)
			return;
#else
		return;
#endif
	}

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Shared-pose crowd: if every LOD skips Granny, leave budget for donors only.
	{
		bool anyNeedDeform = false;
		bool anyModel = false;
		for (auto i = 0; i != m_LODControllerVector.size(); i++)
		{
			CGrannyLODController* pkLOD = m_LODControllerVector[i];
			if (!pkLOD || !pkLOD->isModelInstance())
				continue;
			CGrannyModelInstance* pModel = pkLOD->GetModelInstance();
			if (!pModel)
				continue;
			anyModel = true;
			if (!pModel->IsSkipSharedPoseDeform())
			{
				anyNeedDeform = true;
				break;
			}
		}
		if (anyModel && !anyNeedDeform)
		{
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
			// Followers still need UpdateWorldMatrices + m_bUpdated — early return
			// left RenderWithOneTexture no-op (invisible mount/mob for seconds).
			if (CPerfSystem::Instance().IsInitialized())
				CPerfSystem::Instance().DeformMonitor().NoteSkipSharedPose();
#endif
			// Fall through — ModelInstance::Deform handles SkipSharedPose cheaply.
		}
	}
#endif

#if defined(ENABLE_CHAR_DEFORM_BUDGET) && ENABLE_CHAR_DEFORM_BUDGET
	// First deform after create/spawn must always run (no budget/stagger).
	// SPAWN/EVENT: always deform — budget skip left metin-exit mobs T-pose/transparent
	// for seconds until a later frame finally updated bones.
	// SkipLod = RT/wiki preview — never distance-throttle (DeformNoSkin already
	// sets m_bUpdated, so bMustDeformOnce alone is not enough).
	// SPAWN/EVENT actors override IsSpawnOrEventMotion() — map props stay false.
	bool bSpawnMotion = false;
	if (GetType() == IActorInstance::ID)
		bSpawnMotion = static_cast<const IActorInstance*>(this)->IsSpawnOrEventMotion();
	const bool bMustDeformOnce = !m_bUpdated || bSpawnMotion;
	const bool bSkipLodPreview = m_bSkipLod;
	bool bNeedsLiveBonesForVsInst = false;
	bool bNeedsLiveMeshDeformCS = false;
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	for (auto i = 0; i != m_LODControllerVector.size(); i++)
	{
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (!pkLOD || !pkLOD->isModelInstance())
			continue;
		CGrannyModelInstance* pModel = pkLOD->GetModelInstance();
		if (!pModel)
			continue;
		if (pModel->IsSkipMeshDeformCS())
		{
			bNeedsLiveBonesForVsInst = true;
			break;
		}
#ifdef ENABLE_MESH_DEFORM_CS
		// Only force CS deform until first valid UAV — after that stagger/budget OK.
		// (Forever-bypass caused spawn-wave FPS spikes with many trees.)
		if (pModel->IsMeshDeformCSReady() && !pModel->IsMeshDeformCSHasValidOutput())
			bNeedsLiveMeshDeformCS = true;
#endif
	}
#endif
	// VS_INST SkipCS MUST keep live Granny composites every frame.
	// Mid/far budget stagger here caused metin-exit transparent/shard meshes
	// (Flush still drew with stale/empty palettes). Do NOT reintroduce that.
	if (!bMustDeformOnce && !bSkipLodPreview && !bNeedsLiveBonesForVsInst && !bNeedsLiveMeshDeformCS)
	{
		static DWORD s_dwLastBudgetMs = 0;
#ifndef GRANNY_DEFORM_BUDGET_PER_FRAME
#define GRANNY_DEFORM_BUDGET_PER_FRAME 220
#endif
		static std::atomic<int> s_iDeformBudget{GRANNY_DEFORM_BUDGET_PER_FRAME};
		const DWORD dwNowMs = CTimer::Instance().GetCurrentMillisecond();
		if (s_dwLastBudgetMs != dwNowMs)
		{
			s_dwLastBudgetMs = dwNowMs;
			s_iDeformBudget.store(GRANNY_DEFORM_BUDGET_PER_FRAME, std::memory_order_relaxed);
		}

		++m_dwDeformFrameCounter;
		DWORD dwDeformSkip = 1;
		// m_fLastCameraDistance = look-at distance (player), NOT camera eye.
#if defined(ENABLE_GRANNY_DISTANCE_ANI_LOD) && ENABLE_GRANNY_DISTANCE_ANI_LOD
		if (m_fLastCameraDistance >= GRANNY_ANI_LOD_FAR_DIST)
			dwDeformSkip = (DWORD)GRANNY_DEFORM_SKIP_VERYFAR;
		else if (m_fLastCameraDistance >= GRANNY_ANI_LOD_MID_DIST)
			dwDeformSkip = (DWORD)GRANNY_DEFORM_SKIP_FAR;
		else if (m_fLastCameraDistance >= GRANNY_ANI_LOD_FULL_DIST)
			dwDeformSkip = (DWORD)GRANNY_DEFORM_SKIP_MID;
#else
		// Distance AniLOD OFF — never stagger deform (looked like ~3 FPS far walk).
		dwDeformSkip = 1;
#endif

		const DWORD dwDeformPhase = (DWORD)(((size_t)this >> 4) & 0x7u);
		if (dwDeformSkip > 1 && ((m_dwDeformFrameCounter + dwDeformPhase) % dwDeformSkip) != 0)
			return;

		const int prev = s_iDeformBudget.fetch_sub(1, std::memory_order_relaxed);
#if defined(ENABLE_GRANNY_DISTANCE_ANI_LOD) && ENABLE_GRANNY_DISTANCE_ANI_LOD
		if (prev <= 0 && m_fLastCameraDistance > GRANNY_DEFORM_BUDGET_CUT_DIST)
			return;
#else
		// Budget soft only — do not freeze mid/far bodies when AniLOD is OFF.
		(void)prev;
#endif
	}
#endif

	for (auto i = 0; i != m_LODControllerVector.size(); i++)
	{
		if (m_bSkipPrimaryModelRender && i == 0)
			continue;
		if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, (std::size_t)i))
			continue;
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (pkLOD && pkLOD->isModelInstance())
		{
			#ifdef ENABLE_ACCE_COSTUME_SYSTEM
			if (i == CRaceData::PART_ACCE)
			{
				RecalcAccePositionMatrixFromBoneMatrix();
				pkLOD->Deform(&m_matAbsoluteTrans);
				continue;
			}
			#endif
#ifdef ENABLE_SASH_SYSTEM
			if (i == (int)CRaceData::PART_SASH)
			{
#if defined(ENABLE_OBJ_SCALLING)
				Matrix matSash;
				ThingInstance_ComposeSashAttachWorldMatrix(
					m_v3Scale, m_v3ScalePosition, m_worldMatrix,
					&matSash);
				pkLOD->Deform(&matSash);
#else
				pkLOD->Deform(&m_worldMatrix);
#endif
				continue;
			}
#endif
#ifdef ENABLE_OBJ_SCALLING
			{
				auto it = m_mapPartTransforms.find(i);
				if (it != m_mapPartTransforms.end())
				{
					Matrix matCombined;
					ThingInstance_ComposePartWorldMatrix(it->second, m_matScaleWorld, m_mRotation, m_v3Position, &matCombined);
					pkLOD->Deform(&matCombined);
					continue;
				}
			}
#endif
			pkLOD->Deform(&m_worldMatrix);
		}
	}

	m_bUpdated = true;
}

void CGraphicThingInstance::__SetLocalTime(float fLocalTime)
{
	m_fLastLocalTime = m_fLocalTime;
	m_fLocalTime = fLocalTime;

	CGrannyLODController::FSetLocalTime SetLocalTime;
	SetLocalTime.fLocalTime = fLocalTime;
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), SetLocalTime);
}

void CGraphicThingInstance::AdvanceLocalTimeOnly(float fDeltaSec)
{
	if (fDeltaSec < 0.0f)
		fDeltaSec = 0.0f;
	if (fDeltaSec > 0.1f)
		fDeltaSec = 0.1f;
	__SetLocalTime(m_fLocalTime + fDeltaSec);
	const DWORD lodN = GetLODControllerCount();
	for (DWORD li = 0; li < lodN; ++li)
	{
		CGrannyLODController* pLod = GetLODControllerPointer(li);
		if (!pLod || !pLod->isModelInstance())
			continue;
		CGrannyModelInstance* pMI = pLod->GetModelInstance();
		if (pMI)
			pMI->MarkPoseDirty();
	}
}

void CGraphicThingInstance::UpdateLODLevel()
{
	if (!isShow())
		return;

	// Wiki / shop / quick-switch RT previews park at (0,0,0). Without this, look-at
	// distance is "infinite", AniFPS collapses, and CHAR_DEFORM_BUDGET skips the mesh
	// while attaching FX still draw → black slots with sparks.
	if (m_bSkipLod)
	{
		m_fLastCameraDistance = 0.0f;
		std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(),
			[](CGrannyLODController* pkLOD)
			{
				if (pkLOD)
					pkLOD->ForceMaxAniFPS();
			});
		return;
	}

	CCamera * pcurCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pcurCamera)
	{
		TraceError("CGraphicThingInstance::UpdateLODLevel - GetCurrentCamera() == NULL");
		return;
	}

	const Vector3 & c_rv3TargetPosition = pcurCamera->GetTarget();
	const Vector3 & c_rv3CameraPosition = pcurCamera->GetEye();
	const Vector3 & c_v3Position = GetPosition();

	float dx = c_rv3TargetPosition.x - c_v3Position.x;
	float dy = c_rv3TargetPosition.y - c_v3Position.y;
	float cx = c_rv3CameraPosition.x - c_v3Position.x;
	float cy = c_rv3CameraPosition.y - c_v3Position.y;
	float cz = c_rv3CameraPosition.z - c_v3Position.z;

	m_fLastCameraDistance = sqrtf(dx * dx + dy * dy);

	// Camera zoom may change mesh LOD — invalidate static deform cache so
	// color+shadow (both CURRENT LOD) rebuild world matrices.
	DWORD dwLodBefore = 0;
	for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
	{
		CGrannyLODController* pk = m_LODControllerVector[i];
		if (pk)
			dwLodBefore = dwLodBefore * 33u + (DWORD)pk->GetLODLevel() + 1u;
	}

	CGrannyLODController::FUpdateLODLevel update;
	update.fDistanceFromCenterSq = dx * dx + dy * dy;
	update.fDistanceFromCameraSq = cx * cx + cy * cy + cz * cz;

	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), update);

	DWORD dwLodAfter = 0;
	for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
	{
		CGrannyLODController* pk = m_LODControllerVector[i];
		if (pk)
			dwLodAfter = dwLodAfter * 33u + (DWORD)pk->GetLODLevel() + 1u;
	}
	if (dwLodBefore != dwLodAfter)
		m_bStaticDeformValid = false;
}

void CGraphicThingInstance::UpdateTime()
{
	// Direct StepTimer dt (zip StepTimer-main) — same clock as Process() Tick.
	m_fSecondElapsed = static_cast<float>(DX::StepTimer::Instance().GetElapsedSeconds());
	if (m_fSecondElapsed <= 0.0f)
		m_fSecondElapsed = CTimer::Instance().GetElapsedSecond();

	if (m_fDelay > m_fSecondElapsed)
	{
		m_fDelay -= m_fSecondElapsed;
		m_fSecondElapsed = 0.0f;
	}
	else
	{
		m_fSecondElapsed -= m_fDelay;
		m_fDelay = 0.0f;
	}

	// Freeze: keep local clock + Granny pose stable (idle half-rate). Advancing
	// m_fLocalTime without ModelInstance::Update would desync Motion loops.
	if (m_bFreezeModelClock)
	{
		m_fSecondElapsed = 0.0f;
		return;
	}

	m_fLastLocalTime = m_fLocalTime;
	m_fLocalTime += m_fSecondElapsed;
	m_fAverageSecondElapsed = m_fAverageSecondElapsed + (m_fSecondElapsed - m_fAverageSecondElapsed) / 4.0f;

	CGrannyLODController::FUpdateTime update;
	update.fElapsedTime = m_fSecondElapsed;
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), update);
}

void CGraphicThingInstance::OnUpdate()
{
#ifdef __PERFORMANCE_CHECKER__
	DWORD t1=timeGetTime();
#endif
	UpdateLODLevel();
#ifdef __PERFORMANCE_CHECKER__
	DWORD t2=timeGetTime();
#endif
	UpdateTime();
#ifdef __PERFORMANCE_CHECKER__
	DWORD t3=timeGetTime();
#endif

#ifdef __PERFORMANCE_CHECKER__
	{
		static FILE* fp=fopen("perf_thing_onupdate.txt", "w");

		if (t3-t1>3)
		{
			fprintf(fp, "GTU.Total %d (Time %f)\n",
				t3-t1, ELTimer_GetMSec()/1000.0f);
			fprintf(fp, "GTU.CAL %d\n", t2-t1);
			fprintf(fp, "GTU.UP %d\n", t3-t2);
			fprintf(fp, "-------------------------------- \n");
			fflush(fp);
		}
		fflush(fp);
	}
#endif
}

void CGraphicThingInstance::OnRender()
{
	RenderWithOneTexture();
}

void CGraphicThingInstance::OnBlendRender()
{
	BlendRenderWithOneTexture();
}

void CGraphicThingInstance::RenderWithOneTexture()
{
	//assert(m_bUpdated);
	if (!m_bUpdated)
		return;
	CShaderMeshPartScope meshPartScope; // parts of one actor reuse the bound mesh shader

	CGrannyLODController::FRenderWithOneTexture render;
	if (m_bSkipAttachParts || m_bSkipCrowdHeavyParts)
	{
		// Crowd: all parts except sash (hair+weapon stay).
		for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
		{
			if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, i))
				continue;
			if (m_bSkipPrimaryModelRender && i == 0)
				continue;
			if (m_LODControllerVector[i])
				render(m_LODControllerVector[i]);
		}
		return;
	}
	if (!m_bSkipPrimaryModelRender)
	{
		std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), render);
		return;
	}
	// Body (LOD0) already drawn instanced — only attach / weapon LODs.
	for (size_t i = 1; i < m_LODControllerVector.size(); ++i)
	{
		if (m_LODControllerVector[i])
			render(m_LODControllerVector[i]);
	}
}

void CGraphicThingInstance::RenderWithOneTexture_SkinnedOnly()
{
	if (!m_bUpdated)
		return;
	CShaderMeshPartScope meshPartScope;

	for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
	{
		if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, i))
			continue;
		CGrannyLODController* pController = m_LODControllerVector[i];
		if (!pController || !pController->isModelInstance())
			continue;
		CGrannyModelInstance* pModelInst = pController->GetCurrentModelInstance();
		if (!pModelInst || pModelInst->IsEmpty())
			continue;
		CGrannyModel* pModel = pModelInst->GetModel();
		if (!pModel)
			continue;

		if (pModel->HasGPUSkinning())
		{
			pController->RenderWithOneTexture();
		}
		else if (pModel->GetPNTD3DVertexBuffer())
		{
			// Pure rigid model - skip, will be batched via VTF
			// (handled by CPythonCharacterManager's deferred batch)
		}
	}
}

void CGraphicThingInstance::BlendRenderWithOneTexture()
{
	//assert(m_bUpdated);
	if (!m_bUpdated)
		return;
	CShaderMeshPartScope meshPartScope; // parts of one actor reuse the bound mesh shader

	CGrannyLODController::FBlendRenderWithOneTexture blendRender;
	if (m_bSkipAttachParts || m_bSkipCrowdHeavyParts)
	{
		for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
		{
			if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, i))
				continue;
			if (m_bSkipPrimaryModelRender && i == 0)
				continue;
			if (m_LODControllerVector[i])
				blendRender(m_LODControllerVector[i]);
		}
		return;
	}
	if (!m_bSkipPrimaryModelRender)
	{
		std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), blendRender);
		return;
	}
	for (size_t i = 1; i < m_LODControllerVector.size(); ++i)
	{
		if (m_LODControllerVector[i])
			blendRender(m_LODControllerVector[i]);
	}
}

void CGraphicThingInstance::RenderWithTwoTexture()
{
	//assert(m_bUpdated);
	if (!m_bUpdated)
		return;
	CShaderMeshPartScope meshPartScope; // parts of one actor reuse the bound mesh shader

	CGrannyLODController::FRenderWithTwoTexture render;
	if (m_bSkipAttachParts || m_bSkipCrowdHeavyParts)
	{
		for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
		{
			if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, i))
				continue;
			if (m_LODControllerVector[i])
				render(m_LODControllerVector[i]);
		}
		return;
	}
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), render);
}

void CGraphicThingInstance::BlendRenderWithTwoTexture()
{
	//assert(m_bUpdated);
	if (!m_bUpdated)
		return;
	CShaderMeshPartScope meshPartScope; // parts of one actor reuse the bound mesh shader

	CGrannyLODController::FRenderWithTwoTexture blendRender;
	if (m_bSkipAttachParts || m_bSkipCrowdHeavyParts)
	{
		for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
		{
			if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, i))
				continue;
			if (m_LODControllerVector[i])
				blendRender(m_LODControllerVector[i]);
		}
		return;
	}
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), blendRender);
}

void CGraphicThingInstance::OnRenderToShadowMap()
{
	// Camera Hide()/LOD budget can leave m_bUpdated false while the mesh still
	// must cast — force a static deform so houses/bridges never skip the SM.
	// Safe with bone-palette shadow DEFORM (no MeshDeform CS in SM): one Sample
	// feeds both skinned DEFORM and rigid meshMatrices (weapon/sash/horse).
	if (!m_bUpdated)
		DeformNoSkinStatic();

	CGrannyLODController::FRenderToShadowMap RenderToShadowMap;
	if (m_bSkipAttachParts || m_bSkipCrowdHeavyParts)
	{
		for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
		{
			if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, i))
				continue;
			if (m_LODControllerVector[i])
				RenderToShadowMap(m_LODControllerVector[i]);
		}
		return;
	}
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), RenderToShadowMap);
}

void CGraphicThingInstance::OnRenderShadow()
{
	CGrannyLODController::FRenderShadow RenderShadow;
	if (m_bSkipAttachParts || m_bSkipCrowdHeavyParts)
	{
		for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
		{
			if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, i))
				continue;
			if (m_LODControllerVector[i])
				RenderShadow(m_LODControllerVector[i]);
		}
		return;
	}
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), RenderShadow);
}

void CGraphicThingInstance::OnRenderPCBlocker()
{
	CGrannyLODController::FRenderWithOneTexture RenderPCBlocker;
	if (m_bSkipAttachParts || m_bSkipCrowdHeavyParts)
	{
		for (size_t i = 0; i < m_LODControllerVector.size(); ++i)
		{
			if (ThingInstance_CrowdSkipPart(m_bSkipAttachParts, m_bSkipCrowdHeavyParts, i))
				continue;
			if (m_LODControllerVector[i])
				RenderPCBlocker(m_LODControllerVector[i]);
		}
		return;
	}
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), RenderPCBlocker);
}

DWORD CGraphicThingInstance::GetLODControllerCount() const
{
	return (DWORD)(m_LODControllerVector.size());
}

CGrannyLODController * CGraphicThingInstance::GetLODControllerPointer(DWORD dwModelIndex) const
{
	assert(dwModelIndex < m_LODControllerVector.size());
	return m_LODControllerVector[dwModelIndex];
}

CGrannyLODController * CGraphicThingInstance::GetLODControllerPointer(DWORD dwModelIndex)
{
	assert(dwModelIndex < m_LODControllerVector.size());
	return m_LODControllerVector[dwModelIndex];
}

BYTE CGraphicThingInstance::GetLODLevel(DWORD dwModelInstance)
{
	assert(dwModelInstance < m_LODControllerVector.size());
	return (m_LODControllerVector[dwModelInstance]->GetLODLevel());
}

#ifdef ENABLE_OBJ_SCALLING
float CGraphicThingInstance::GetHeight(bool bApplyScale)
#else
float CGraphicThingInstance::GetHeight()
#endif
{
	if (m_LODControllerVector.empty())
		return 0.0f;

	CGrannyModelInstance * pModelInstance = m_LODControllerVector[0]->GetModelInstance();
	if (!pModelInstance)
		return 0.0f;

#ifdef ENABLE_OBJ_SCALLING
	Vector3 vtMin, vtMax;
	Vector3 vtScale = GetScale();
	pModelInstance->GetBoundBox(&vtMin, &vtMax);
	float fHeight = fabs(vtMin.z - vtMax.z);
	if (bApplyScale && vtScale.z > 0.0f)
		fHeight *= vtScale.z;
	return fHeight;
#else
	Vector3 vtMin, vtMax;
	pModelInstance->GetBoundBox(&vtMin, &vtMax);
	return fabs(vtMin.z - vtMax.z);
#endif
}

void CGraphicThingInstance::ReloadTexture()
{
	CGrannyLODController::FReloadTexture ReloadTexture;
	std::for_each(m_LODControllerVector.begin(), m_LODControllerVector.end(), ReloadTexture);
}

bool CGraphicThingInstance::HaveBlendThing()
{
	for (int i = 0; i < m_LODControllerVector.size(); i++)
	{
		if (m_LODControllerVector[i]->HaveBlendThing())
			return true;
	}
	return false;
}

void CGraphicThingInstance::OnClear()
{
	stl_wipe(m_LODControllerVector);
	stl_wipe_second(m_roMotionThingMap);

	for (DWORD d = 0; d < m_modelThingSetVector.size(); ++d)
		m_modelThingSetVector[d].Clear();
}

void CGraphicThingInstance::OnInitialize()
{
	m_bUpdated = false;
	m_fLastLocalTime = 0.0f;
	m_fLocalTime = 0.0f;
	m_fDelay = 0.0;
	m_fSecondElapsed = 0.0f;
	m_fAverageSecondElapsed = 0.03f;
	m_fRadius = -1.0f;
	m_v3Center = Vector3(0.0f, 0.0f, 0.0f);
	m_bSkipLod = false;
	m_bFreezeModelClock = false;
	m_bSkipPrimaryModelRender = false;
	m_bSkipAttachParts = false;
	m_bSkipCrowdHeavyParts = false;
	m_dwMotionIndex = 0;
	m_fLastCameraDistance = 0.0f;
	m_dwDeformFrameCounter = 0;
	m_bStaticDeformValid = false;
	MatrixIdentity(&m_matLastStaticDeform);
#ifdef ENABLE_OBJ_SCALLING
	m_mapPartTransforms.clear();
#endif

	ResetLocalTime();
}

#ifdef ENABLE_ENTITY_OUTLINE
void CGraphicThingInstance::RenderWithoutTexture()
{
	if (!m_bUpdated)
		return;

	for (DWORD i = 0; i < m_LODControllerVector.size(); ++i)
	{
		CGrannyLODController* pkLOD = m_LODControllerVector[i];
		if (pkLOD && pkLOD->isModelInstance() && !pkLOD->IsAttachedToParent())
			pkLOD->RenderWithoutTexture();
	}
}
#endif

#ifdef ENABLE_OBJ_SCALLING
void CGraphicThingInstance::SetPartTransform(DWORD dwPart, const Matrix& matTransform)
{
	m_mapPartTransforms[dwPart] = matTransform;
}

void CGraphicThingInstance::ClearPartTransform(DWORD dwPart)
{
	auto it = m_mapPartTransforms.find(dwPart);
	if (it != m_mapPartTransforms.end())
		m_mapPartTransforms.erase(it);
}
#endif

CGraphicThingInstance::CGraphicThingInstance()
{
	Initialize();
}

CGraphicThingInstance::~CGraphicThingInstance()
{
}

std::unordered_map<DWORD, std::map<DWORD, CGraphicThing::TRef *> > CGraphicThingInstance::ms_roMotionThingMap;

void CGraphicThingInstance::RegisterMotionThing(const DWORD& dwMotionIndex, const DWORD& dwMotionKey, CGraphicThing* pMotionThing)
{
	StartupLoadLock lock;
	CGraphicThing::TRef* pMotionRef = new CGraphicThing::TRef;
	pMotionRef->SetPointer(pMotionThing);
	CGraphicThing::TRef*& slot = ms_roMotionThingMap[dwMotionIndex][dwMotionKey];
	if (slot)
		delete slot;
	slot = pMotionRef;
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
