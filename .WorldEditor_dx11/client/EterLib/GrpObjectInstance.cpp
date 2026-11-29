#include "StdAfx.h"
#include "GrpObjectInstance.h"
#include "../eterBase/Timer.h"
#include "ShaderManager.h"

void CGraphicObjectInstance::OnInitialize()
{
	ZeroMemory(m_abyPortalID, sizeof(m_abyPortalID));
}

void CGraphicObjectInstance::Clear()
{
	if (m_CullingHandle)
	{
		CCullingManager::Instance().Unregister(m_CullingHandle);
		m_CullingHandle = NULL;
	}

	ClearHeightInstance();

#ifdef __ENABLE_STEALTH_FIX__
	m_isAlwaysHidden = false;
#endif

	m_isVisible = TRUE;
	m_dwCullShowGraceUntil = 0;

	m_v3Position.x = m_v3Position.y = m_v3Position.z = 0.0f;
	m_v3Scale.x = m_v3Scale.y = m_v3Scale.z = 0.0f;
	//m_fRotation = 0.0f;
	m_fYaw = m_fPitch = m_fRoll = 0.0f;
	MatrixIdentity(&m_worldMatrix);
#ifdef ENABLE_OBJ_SCALLING
	m_v3ScalePosition.x = m_v3ScalePosition.y = m_v3ScalePosition.z = 0.0f;
	MatrixIdentity(&m_ScaleMatrix);
	MatrixIdentity(&m_PositionMatrix);
	MatrixIdentity(&m_TransformMatrix);
	MatrixIdentity(&m_matScaleWorld);
	m_v3ScaleAcce.x = m_v3ScaleAcce.y = m_v3ScaleAcce.z = 0.0f;
	m_bAttachedAcceRace = 0;
#endif
	m_vecScalePos.x = m_vecScalePos.y = m_vecScalePos.z = 0.0f;
	m_vecScaleNew.x = m_vecScaleNew.y = m_vecScaleNew.z = 0.0f;

	MatrixIdentity(&m_matAbsoluteTrans);
	MatrixIdentity(&m_matScale);
	MatrixIdentity(&m_matPositon);
	
	ZeroMemory(m_abyPortalID, sizeof(m_abyPortalID));

	OnClear();
	
#if defined(__BL_BATTLE_ROYALE__)
	m_bIsAlwaysRender = false;
#endif
}

bool CGraphicObjectInstance::Render()
{
	/*
	if (m_CullingHandle)
	{
		SpherePack * ps = m_CullingHandle->GetParent();
		CScreen s;
		s.SetColorOperation();
		//s.SetDiffuseColor(1,isShow()?1:0,0);
		//s.RenderCircle2d(m_CullingHandle->GetCenter().x,m_CullingHandle->GetCenter().y,m_CullingHandle->GetCenter().z,m_CullingHandle->GetRadius());
		s.SetDiffuseColor(1,isShow()?1:0,ps->HasSpherePackFlag(SPF_PARTIAL)?1:0);
		s.RenderCircle2d(ps->GetCenter().x,ps->GetCenter().y,ps->GetCenter().z,ps->GetRadius());
	}
	//*/
	if (!isShow())
		return false;

	OnRender();
	return true;
}

void CGraphicObjectInstance::BlendRender()
{
	if (!isShow())
		return;

	OnBlendRender();
}

void CGraphicObjectInstance::RenderToShadowMap()
{
	// Never gate on isShow(). Camera frustum Hide() was dropping buildings/piers
	// from the shadow map whenever you looked away — shadows blinked with orbit.
	// Area.cpp already distance-culls casters from the player (not GetTarget).

	OnRenderToShadowMap();
}

void CGraphicObjectInstance::RenderShadow()
{
	if (!isShow())
		return;

	OnRenderShadow();
}

void CGraphicObjectInstance::RenderPCBlocker()
{
	if (!isShow())
		return;

	OnRenderPCBlocker();
}

void CGraphicObjectInstance::Update()
{
	OnUpdate();

	UpdateBoundingSphere();
}

void CGraphicObjectInstance::Deform()
{
	if (!isShow())
		return;

	OnDeform();
}


void CGraphicObjectInstance::Transform()
{
#ifndef ENABLE_OBJ_SCALLING
	m_worldMatrix = m_mRotation;
	m_worldMatrix._41 += m_v3Position.x;
	m_worldMatrix._42 += m_v3Position.y;
	m_worldMatrix._43 += m_v3Position.z;
#else
	// Use m_matScaleWorld for global scaling (affects attached effects too)
	m_worldMatrix = m_matScaleWorld * m_mRotation;
	m_worldMatrix._41 += m_v3Position.x;
	m_worldMatrix._42 += m_v3Position.y;
	m_worldMatrix._43 += m_v3Position.z;
	
	Matrix tmp1;
	MatrixMultiply(&tmp1, &m_PositionMatrix, &m_ScaleMatrix);
	
	Matrix tmp2;
	MatrixMultiply(&tmp2, &tmp1, &m_mRotation);
	
	m_TransformMatrix = tmp2;
	m_TransformMatrix._41 = m_v3ScalePosition.x + m_v3Position.x + m_TransformMatrix._41;
	m_TransformMatrix._42 = m_v3ScalePosition.y + m_v3Position.y + m_TransformMatrix._42;
	m_TransformMatrix._43 = m_v3ScalePosition.z + m_v3Position.z + m_TransformMatrix._43;
#endif

}

const Vector3 & CGraphicObjectInstance::GetPosition() const
{
	return m_v3Position;
}

const Vector3 & CGraphicObjectInstance::GetScale() const
{
	return m_v3Scale;
}

const Vector3 & CGraphicObjectInstance::GetScalePosition() const
{
	return m_v3ScalePosition;
}

float CGraphicObjectInstance::GetRotation()
{
	return GetRoll();
}

float CGraphicObjectInstance::GetYaw()
{
	return m_fYaw;
}

float CGraphicObjectInstance::GetPitch()
{
	return m_fPitch;
}

float CGraphicObjectInstance::GetRoll()
{
	return m_fRoll;
}

Matrix & CGraphicObjectInstance::GetTransform()
{
	return m_worldMatrix;
}

void CGraphicObjectInstance::SetRotationQuaternion(const Quaternion &q)
{
	MatrixRotationQuaternion(&m_mRotation, &q);
}

void CGraphicObjectInstance::SetRotationMatrix(const Matrix & m)
{
	m_mRotation = m;
}

void CGraphicObjectInstance::SetRotation(float fRotation)
{
	m_fYaw = 0;
	m_fPitch = 0;
	m_fRoll = fRotation;

	MatrixRotationZ(&m_mRotation, ToRadian(fRotation));
}

void CGraphicObjectInstance::SetRotation(float fYaw, float fPitch, float fRoll)
{
	//m_fRotation = fRotation;
	m_fYaw = fYaw;
	m_fPitch = fPitch;
	m_fRoll = fRoll;

	MatrixRotationYawPitchRoll(&m_mRotation, ToRadian(fYaw), ToRadian(fPitch), ToRadian(fRoll));
}

void CGraphicObjectInstance::SetPosition(float x, float y, float z)
{
	m_v3Position.x = x;
	m_v3Position.y = y;
	m_v3Position.z = z;
}

void CGraphicObjectInstance::SetPosition(const Vector3 & newposition)
{
	m_v3Position = newposition;
}

#ifdef ENABLE_OBJ_SCALLING
void CGraphicObjectInstance::SetScale(float x, float y, float z, bool bScaleNow)
{
	m_v3Scale.x = x;
	m_v3Scale.y = y;
	m_v3Scale.z = z;
	if (bScaleNow)
		MatrixScaling(&m_ScaleMatrix, m_v3Scale.x, m_v3Scale.y, m_v3Scale.z);
}

void CGraphicObjectInstance::SetScaleWorld(float x, float y, float z)
{
	m_v3Scale.x = x;
	m_v3Scale.y = y;
	m_v3Scale.z = z;
	MatrixScaling(&m_ScaleMatrix, x, y, z);
	MatrixScaling(&m_matScaleWorld, x, y, z);
}

void CGraphicObjectInstance::SetAcceScale(float x, float y, float z)
{
	m_v3ScaleAcce.x = x;
	m_v3ScaleAcce.y = y;
	m_v3ScaleAcce.z = z;
}

void CGraphicObjectInstance::SetAcceScale(const Vector3& rv3Scale, uint8_t bRace)
{
	m_v3ScaleAcce = rv3Scale;
	m_bAttachedAcceRace = bRace;
}
#else
void CGraphicObjectInstance::SetScale(float x, float y, float z)
{
	m_v3Scale.x = x;
	m_v3Scale.y = y;
	m_v3Scale.z = z;
}
#endif

void CGraphicObjectInstance::SetScaleNew(float x, float y, float z)
{
	m_vecScaleNew.x = x;
	m_vecScaleNew.y = y;
	m_vecScaleNew.z = z;
	MatrixScaling(&m_matScale, x, y, z);
}

void CGraphicObjectInstance::SetScaleNew(const Vector3 & newscale)
{
	m_vecScaleNew = newscale;
	MatrixScaling(&m_matScale, m_vecScaleNew.x, m_vecScaleNew.y, m_vecScaleNew.z);
}

void CGraphicObjectInstance::SetScalePosition(float x, float y, float z)
{
	m_vecScalePos.x = x;
	m_vecScalePos.y = y;
	m_vecScalePos.z = z;
#ifdef ENABLE_OBJ_SCALLING
	// Transform() builds m_TransformMatrix from m_v3ScalePosition (item_scale sash/pet).
	m_v3ScalePosition.x = x;
	m_v3ScalePosition.y = y;
	m_v3ScalePosition.z = z;
#endif
}

void CGraphicObjectInstance::SetScalePosition(const Vector3 & newposition)
{
	m_vecScalePos = newposition;
#ifdef ENABLE_OBJ_SCALLING
	m_v3ScalePosition = newposition;
#endif
}
void CGraphicObjectInstance::Show()
{
	m_isVisible = true;
}

void CGraphicObjectInstance::Hide()
{
	m_isVisible = false;
}

void CGraphicObjectInstance::ArmCullShowGrace(DWORD dwMs)
{
	m_dwCullShowGraceUntil = ELTimer_GetMSec() + dwMs;
	m_isVisible = true;
}

bool CGraphicObjectInstance::HasCullShowGrace() const
{
	return ELTimer_GetMSec() < m_dwCullShowGraceUntil;
}
bool CGraphicObjectInstance::isShow()
{
#if defined(__BL_BATTLE_ROYALE__)
	if (m_bIsAlwaysRender)
		return true;
#endif
#ifdef __ENABLE_STEALTH_FIX__
	return m_isVisible && !m_isAlwaysHidden;
#else
	return m_isVisible;
#endif
}

#ifdef __ENABLE_STEALTH_FIX__
void CGraphicObjectInstance::ApplyAlwaysHidden()
{
	m_isAlwaysHidden = true;
}

void CGraphicObjectInstance::ReleaseAlwaysHidden()
{
	m_isAlwaysHidden = false;
}
#endif

//

//////////////////////////////////////////////////////////////////////////

Vector4 & CGraphicObjectInstance::GetWTBBoxVertex(const unsigned char & c_rucNumTBBoxVertex)
{
	return m_v4TBBox[c_rucNumTBBoxVertex];
}

bool CGraphicObjectInstance::isIntersect(const CRay & c_rRay, float * pu, float * pv, float * pt)
{
	Vector3 v3Start, v3Dir;
	float fRayRange;
	c_rRay.GetStartPoint(&v3Start);
	c_rRay.GetDirection(&v3Dir, &fRayRange);

	TPosition posVertices[8];

	posVertices[0] = TPosition(m_v3TBBoxMin.x, m_v3TBBoxMin.y, m_v3TBBoxMin.z);
	posVertices[1] = TPosition(m_v3TBBoxMax.x, m_v3TBBoxMin.y, m_v3TBBoxMin.z);
	posVertices[2] = TPosition(m_v3TBBoxMin.x, m_v3TBBoxMax.y, m_v3TBBoxMin.z);
	posVertices[3] = TPosition(m_v3TBBoxMax.x, m_v3TBBoxMax.y, m_v3TBBoxMin.z);
	posVertices[4] = TPosition(m_v3TBBoxMin.x, m_v3TBBoxMin.y, m_v3TBBoxMax.z);
	posVertices[5] = TPosition(m_v3TBBoxMax.x, m_v3TBBoxMin.y, m_v3TBBoxMax.z);
	posVertices[6] = TPosition(m_v3TBBoxMin.x, m_v3TBBoxMax.y, m_v3TBBoxMax.z);
	posVertices[7] = TPosition(m_v3TBBoxMax.x, m_v3TBBoxMax.y, m_v3TBBoxMax.z);

	TIndex Indices[36] = {0, 1, 2, 1, 3, 2,
						  2, 0, 6, 0, 4, 6,
						  0, 1, 4, 1, 5, 4,
						  1, 3, 5, 3, 7, 5,
						  3, 2, 7, 2, 6, 7,
						  4, 5, 6, 5, 7, 6};

	int triCount = 12;
	TIndex* pcurIdx = Indices;

	while (triCount--)
	{
		if (IntersectTriangle(v3Start, v3Dir,
			posVertices[pcurIdx[0]],
			posVertices[pcurIdx[1]],
			posVertices[pcurIdx[2]],
			pu, pv, pt))
		{
			return true;
		}

		pcurIdx += 3;
	}

	return false;
}

CGraphicObjectInstance::CGraphicObjectInstance()
{
	m_CullingHandle = 0;
	#if defined(__BL_BATTLE_ROYALE__)
	m_bIsAlwaysRender = false;
#endif
	Initialize();
}

void CGraphicObjectInstance::Initialize()
{
	if (m_CullingHandle)
		CCullingManager::Instance().Unregister(m_CullingHandle);
	m_CullingHandle = 0;

	m_pHeightAttributeInstance = NULL;

	m_isVisible = TRUE;
	m_dwCullShowGraceUntil = 0;

	m_BlockCamera = false;

	m_v3Position.x = m_v3Position.y = m_v3Position.z = 0.0f;
	#ifdef ENABLE_OBJ_SCALLING
	m_v3Scale.x = m_v3Scale.y = m_v3Scale.z = 0.0f;
	#else
	m_v3Scale.x = m_v3Scale.y = m_v3Scale.z = 1.0f;
	#endif

	m_fYaw = m_fPitch = m_fRoll = 0.0f;
#ifdef __ENABLE_STEALTH_FIX__
	m_isAlwaysHidden = false;
#endif
	MatrixIdentity(&m_worldMatrix);
	MatrixIdentity(&m_mRotation);
#ifdef ENABLE_OBJ_SCALLING
	m_v3ScalePosition.x = m_v3ScalePosition.y = m_v3ScalePosition.z = 0.0f;
	
	MatrixIdentity(&m_ScaleMatrix);
	MatrixIdentity(&m_PositionMatrix);
	MatrixIdentity(&m_TransformMatrix);
	MatrixIdentity(&m_matScaleWorld);
#endif
	m_vecScalePos.x = m_vecScalePos.y = m_vecScalePos.z = 0.0f;
	m_vecScaleNew.x = m_vecScaleNew.y = m_vecScaleNew.z = 0.0f;

	MatrixIdentity(&m_matAbsoluteTrans);
	MatrixIdentity(&m_matScale);
	MatrixIdentity(&m_matPositon);
	
	OnInitialize();
}

CGraphicObjectInstance::~CGraphicObjectInstance()
{
	Initialize();
}

void CGraphicObjectInstance::UpdateBoundingSphere()
{
	if (m_CullingHandle)
	{
		Vector3d center;
		float radius;
		GetBoundingSphere(center,radius);
		if (radius < 180.0f)
			radius = 180.0f;
		if (radius != m_CullingHandle->GetRadius())
			m_CullingHandle->NewPosRadius(center,radius);
		else
			m_CullingHandle->NewPos(center);
	}
}

void CGraphicObjectInstance::RegisterBoundingSphere()
{
	if (m_CullingHandle)
		CCullingManager::Instance().Unregister(m_CullingHandle);

	m_CullingHandle = CCullingManager::Instance().Register(this);
}

void CGraphicObjectInstance::UnregisterBoundingSphere()
{
	if (!m_CullingHandle)
		return;
	CCullingManager::Instance().Unregister(m_CullingHandle);
	m_CullingHandle = NULL;
}

void CGraphicObjectInstance::AddCollision(const CStaticCollisionData * pscd, const Matrix* pMat)
{
	m_StaticCollisionInstanceVector.push_back(CBaseCollisionInstance::BuildCollisionInstance(pscd, pMat));
}

void CGraphicObjectInstance::ClearCollision()
{
	CCollisionInstanceVector::iterator it;
	for(it = m_StaticCollisionInstanceVector.begin();it!=m_StaticCollisionInstanceVector.end();++it)
	{
		(*it)->Destroy();
	}
	m_StaticCollisionInstanceVector.clear();
}

bool CGraphicObjectInstance::CollisionDynamicSphere(const CDynamicSphereInstance & s) const
{
	CCollisionInstanceVector::const_iterator it;
	for(it = m_StaticCollisionInstanceVector.begin();it!=m_StaticCollisionInstanceVector.end();++it)
	{
		if ((*it)->CollisionDynamicSphere(s))
			return true;
	}
	return false;
}

bool CGraphicObjectInstance::MovementCollisionDynamicSphere(const CDynamicSphereInstance & s) const
{
	CCollisionInstanceVector::const_iterator it;
	for(it = m_StaticCollisionInstanceVector.begin();it!=m_StaticCollisionInstanceVector.end();++it)
	{
		if ((*it)->MovementCollisionDynamicSphere(s))
			return true;
	}
	return false;
}

Vector3 CGraphicObjectInstance::GetCollisionMovementAdjust(const CDynamicSphereInstance & s) const
{
	CCollisionInstanceVector::const_iterator it;
	for(it = m_StaticCollisionInstanceVector.begin();it!=m_StaticCollisionInstanceVector.end();++it)
	{
		if ((*it)->MovementCollisionDynamicSphere(s))
			return (*it)->GetCollisionMovementAdjust(s);
	}

	return Vector3(0.0f,0.0f,0.0f);
}

void CGraphicObjectInstance::UpdateCollisionData(const CStaticCollisionDataVector * pscdVector)
{
	ClearCollision();
	OnUpdateCollisionData(pscdVector);
}

DWORD CGraphicObjectInstance::GetCollisionInstanceCount()
{
	return m_StaticCollisionInstanceVector.size();
}

CBaseCollisionInstance * CGraphicObjectInstance::GetCollisionInstanceData(DWORD dwIndex)
{
	if (dwIndex>m_StaticCollisionInstanceVector.size())
	{
		return 0;
	}
	return m_StaticCollisionInstanceVector[dwIndex];
}

//////////////////////////////////////////////////////////////////////////
// Height

volatile long CGraphicObjectInstance::ms_lObjectHeightEpoch = 0;
static thread_local int s_iHeightUpdateDepth = 0;

void CGraphicObjectInstance::SetHeightInstance(CAttributeInstance * pAttributeInstance)
{
	if (s_iHeightUpdateDepth == 0 && m_pHeightAttributeInstance != pAttributeInstance && IsHeightProvider())
		InterlockedIncrement(&ms_lObjectHeightEpoch);
	m_pHeightAttributeInstance = pAttributeInstance;
}

void CGraphicObjectInstance::ClearHeightInstance()
{
	if (s_iHeightUpdateDepth == 0 && m_pHeightAttributeInstance && IsHeightProvider())
		InterlockedIncrement(&ms_lObjectHeightEpoch);
	m_pHeightAttributeInstance = NULL;
}

void CGraphicObjectInstance::UpdateHeightInstance(CAttributeInstance * pAttributeInstance)
{
	// Moving actors refresh collision every frame through here; only a real
	// height provider (map object / building actor) invalidates height caches.
	++s_iHeightUpdateDepth;
	ClearHeightInstance();
	OnUpdateHeighInstance(pAttributeInstance);
	--s_iHeightUpdateDepth;
	if (m_pHeightAttributeInstance && IsHeightProvider())
		InterlockedIncrement(&ms_lObjectHeightEpoch);
}

bool CGraphicObjectInstance::IsObjectHeight()
{
	if (m_pHeightAttributeInstance)
		return true;

	return false;
}

bool CGraphicObjectInstance::GetObjectHeight(float fX, float fY, float * pfHeight)
{
	if (!m_pHeightAttributeInstance)
		return false;

	return OnGetObjectHeight(fX, fY, pfHeight);
}

void CGraphicObjectInstance::SetPortal(DWORD dwIndex, int iID)
{
	if (dwIndex >= PORTAL_ID_MAX_NUM)
	{
		assert(dwIndex < PORTAL_ID_MAX_NUM);
		return;
	}

	m_abyPortalID[dwIndex] = iID;
}

int CGraphicObjectInstance::GetPortal(DWORD dwIndex)
{
	if (dwIndex >= PORTAL_ID_MAX_NUM)
	{
		assert(dwIndex < PORTAL_ID_MAX_NUM);
		return 0;
	}

	return m_abyPortalID[dwIndex];
}

#if defined(__BL_BATTLE_ROYALE__)
void CGraphicObjectInstance::SetAlwaysRender(bool val)
{
	m_bIsAlwaysRender = val;
}
#endif