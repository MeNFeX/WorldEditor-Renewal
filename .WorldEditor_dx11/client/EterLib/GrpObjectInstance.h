#pragma once

#include "GrpColorInstance.h"
#include "GrpScreen.h"
#include "CullingManager.h"
#include "CollisionData.h"
#include "AttributeInstance.h"
#define ENABLE_OBJ_SCALLING

#include "../UserInterface/Locale_inc.h"

enum
{
	THING_OBJECT   = 0xadf21f13,
	TREE_OBJECT    = 0x8ac9f7a6,
	ACTOR_OBJECT   = 0x29a76c24,
	EFFECT_OBJECT  = 0x1cfa97c6,
	DUNGEON_OBJECT = 0x18326035,
};

enum
{
	PORTAL_ID_MAX_NUM = 8,
};

class CGraphicObjectInstance : public CGraphicCollisionObject
{
	public:
		CGraphicObjectInstance();
		virtual ~CGraphicObjectInstance();
		virtual int GetType() const = 0;

	public:
		const Vector3 &		GetPosition() const;
		const Vector3 &		GetScale() const;
		const Vector3 &		GetScalePosition() const;
		float					GetRotation();
		float					GetYaw();
		float					GetPitch();
		float					GetRoll();

		void					SetPosition(float x, float y, float z);
		void					SetPosition(const Vector3 & newposition);
		#ifdef ENABLE_OBJ_SCALLING
		void	SetScale(float x, float y, float z, bool bScale = false);
		void	SetScaleWorld(float x, float y, float z);
		void	SetAcceScale(float x, float y, float z);
		void	SetAcceScale(const Vector3& rv3Scale, uint8_t bRace);
		#else
		void	SetScale(float x, float y, float z);
		#endif
		void					SetRotation(float fRotation);
		void					SetRotation(float fYaw, float fPitch, float fRoll);
		void					SetRotationQuaternion(const Quaternion &q);
		void					SetRotationMatrix(const Matrix & m);
		void					SetScaleNew(float x, float y, float z);
		void					SetScaleNew(const Vector3 & newscale);
		void					SetScalePosition(float x, float y, float z);
		void					SetScalePosition(const Vector3 & newposition);

#ifdef __ENABLE_STEALTH_FIX__
		void					ApplyAlwaysHidden();
		void					ReleaseAlwaysHidden();
#endif

		void					Clear();
		void					Update();
		bool					Render();
		void					BlendRender();
		void					RenderToShadowMap();
		void					RenderShadow();
		void					RenderPCBlocker();
		void					Deform();
		void					Transform();

		void					Show();
		void					Hide();
		bool					isShow();
		// After Register: ignore one-frame OUTSIDE cull so /m spawn stays visible.
		void					ArmCullShowGrace(DWORD dwMs = 2500);
		bool					HasCullShowGrace() const;

		// Camera Block
		void					BlockCamera(bool bBlock) {m_BlockCamera = bBlock;}
		bool					BlockCamera() { return m_BlockCamera; }

		// Ray Test
		bool					isIntersect(const CRay & c_rRay, float * pu, float * pv, float * pt);

		// Bounding Box
		Vector4 &			GetWTBBoxVertex(const unsigned char & c_rucNumTBBoxVertex);
		Vector3 &			GetTBBoxMin() { return m_v3TBBoxMin; }
		Vector3 &			GetTBBoxMax() { return m_v3TBBoxMax; }
		Vector3 &			GetBBoxMin() { return m_v3BBoxMin; }
		Vector3 &			GetBBoxMax() { return m_v3BBoxMax; }

		// Matrix
 		Matrix &			GetTransform();
		const Matrix&		GetWorldMatrix() { return m_worldMatrix; }
		const Matrix&			GetMatrix() const
		{
			return *reinterpret_cast<const Matrix*>(&const_cast<CGraphicObjectInstance*>(this)->GetTransform());
		}

		// Portal
		void					SetPortal(DWORD dwIndex, int iID);
		int						GetPortal(DWORD dwIndex);

		// Initialize
		void					Initialize();
		virtual void			OnInitialize();

	// Bounding Sphere
	public:
		void					UpdateBoundingSphere();
		void					RegisterBoundingSphere();
		void					UnregisterBoundingSphere();
		virtual bool			GetBoundingSphere(Vector3 & v3Center, float & fRadius) = 0;

		virtual void			OnRender() = 0;
		virtual void			OnBlendRender() = 0;
		virtual void			OnRenderToShadowMap() = 0;
		virtual void			OnRenderShadow() = 0;
		virtual void			OnRenderPCBlocker() = 0;
		virtual void			OnClear(){}
		virtual void			OnUpdate(){}
		virtual void			OnDeform(){}
		void					SetQueueElement(DWORD state) { m_queueTarget = state; }
		DWORD					GetQueueElement() { return m_queueTarget; }

	protected:
		Vector3				m_v3Position;
		Vector3				m_v3Scale;
		DWORD					m_queueTarget;

		float					m_fYaw;
		float					m_fPitch;
		float					m_fRoll;

		Matrix				m_mRotation;

		bool					m_isVisible;
		DWORD					m_dwCullShowGraceUntil;
		Matrix				m_worldMatrix;

		// Camera Block
		bool					m_BlockCamera;

		// Bounding Box
		Vector4				m_v4TBBox[8];
		Vector3				m_v3TBBoxMin, m_v3TBBoxMax;
		Vector3				m_v3BBoxMin, m_v3BBoxMax;

		// Portal
		BYTE					m_abyPortalID[PORTAL_ID_MAX_NUM];
		Vector3				m_vecScalePos;
		Vector3				m_vecScaleNew;
		Matrix				m_matAbsoluteTrans;
		Matrix				m_matScale;
		Matrix				m_matPositon;
		// Culling
		CCullingManager::CullingHandle	m_CullingHandle;
#ifdef ENABLE_OBJ_SCALLING
		Vector3	m_v3ScalePosition;
		Matrix	m_ScaleMatrix, m_PositionMatrix, m_TransformMatrix;
		Matrix	m_matScaleWorld;
		uint8_t		m_bAttachedAcceRace;
		Vector3	m_v3ScaleAcce;
#endif

#ifdef __ENABLE_STEALTH_FIX__
		bool					m_isAlwaysHidden = false;
#endif
	// Static Collision Data
	public:
		void					AddCollision(const CStaticCollisionData * pscd, const Matrix * pMat);
		void					ClearCollision();
		bool					CollisionDynamicSphere(const CDynamicSphereInstance & s) const;
		bool					MovementCollisionDynamicSphere(const CDynamicSphereInstance & s) const;
		Vector3				GetCollisionMovementAdjust(const CDynamicSphereInstance & s) const;

		void					UpdateCollisionData(const CStaticCollisionDataVector * pscdVector = 0);

	protected:
		CCollisionInstanceVector	m_StaticCollisionInstanceVector;
		virtual void				OnUpdateCollisionData(const CStaticCollisionDataVector * pscdVector) = 0;

	// using in WorldEditor
	public:
		DWORD						GetCollisionInstanceCount();
		CBaseCollisionInstance *	GetCollisionInstanceData(DWORD dwIndex);

	// Height Data
	public:
		void					SetHeightInstance(CAttributeInstance * pAttributeInstance);
		void					ClearHeightInstance();

		void					UpdateHeightInstance(CAttributeInstance * pAttributeInstance = 0);

		bool					IsObjectHeight();
		// Bumped whenever any object gains/loses a height attribute. Height caches
		// (CMapOutdoor object-height cells) compare against it to invalidate.
		static volatile long	ms_lObjectHeightEpoch;
		static long				GetObjectHeightEpoch() { return ms_lObjectHeightEpoch; }
		// False for objects whose height attribute never yields a height
		// (non-building actors). Height caches ignore those.
		virtual bool			IsHeightProvider() const { return true; }
		bool					GetObjectHeight(float fX, float fY, float * pfHeight);

	protected:
		CAttributeInstance *		m_pHeightAttributeInstance;
		virtual void				OnUpdateHeighInstance(CAttributeInstance * pAttributeInstance) = 0;
		virtual bool				OnGetObjectHeight(float fX, float fY, float * pfHeight) = 0;
#if defined(__BL_BATTLE_ROYALE__)
	public:
		void					SetAlwaysRender(bool val);
	private:
		bool					m_bIsAlwaysRender;
#endif
};
