#pragma once
#pragma warning(disable:4786)

#include <deque>
#include <memory>
#include "Thing.h"
#include "ModelInstance.h"

class CGrannyLODController : public CGraphicBase
{
	public:
		static void SetMinLODMode(bool isEnable);
		static void SetCrowdAniFPSCap(DWORD dwFps);
		static DWORD GetCrowdAniFPSCap();
		// Perspective (FOV) scale: >1 at wide FOV → mesh LOD bands compress (angular size).
		static void SetViewFovScale(float fScale);
		static float GetViewFovScale();
		// Dense pack: compress character/mob mesh LOD bands (tris killer when LockHighest off).
		static void SetCrowdAliveCount(unsigned alive);
		static unsigned GetCrowdAliveCount();

	public:
		struct FSetLocalTime
		{
			float fLocalTime;
			void operator() (CGrannyLODController * pController)
			{
				pController->SetLocalTime(fLocalTime);
			}
		};

		struct FUpdateTime
		{
			float fElapsedTime;

			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->UpdateTime(fElapsedTime);
			}
		};

		struct FUpdateLODLevel
		{
			float fDistanceFromCenterSq;
			float fDistanceFromCameraSq;

			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->UpdateLODLevel(fDistanceFromCenterSq, fDistanceFromCameraSq);
			}
		};

		struct FRenderWithOneTexture
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->RenderWithOneTexture();
			}
		};

		struct FBlendRenderWithOneTexture
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->BlendRenderWithOneTexture();
			}
		};

		struct FRenderWithTwoTexture
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->RenderWithTwoTexture();
			}
		};

		struct FBlendRenderWithTwoTexture
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->BlendRenderWithTwoTexture();
			}
		};

		struct FRenderToShadowMap
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->RenderToShadowMap();
			}
		};

		struct FRenderShadow
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->RenderShadow();
			}
		};

		struct FDeform
		{
			const Matrix * mc_pWorldMatrix;

			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->Deform(mc_pWorldMatrix);
			}
		};
		struct FDeformNoSkin
		{
			const Matrix * mc_pWorldMatrix;

			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->DeformNoSkin(mc_pWorldMatrix);
			}
		};
		struct FDeformAll
		{
			const Matrix * mc_pWorldMatrix;

			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->DeformAll(mc_pWorldMatrix);
			}
		};

		struct FCreateDeviceObjects
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->CreateDeviceObjects();
			}
		};

		struct FDestroyDeviceObjects
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->DestroyDeviceObjects();
			}
		};

		struct FBoundBox
		{
			Vector3* m_vtMin;
			Vector3* m_vtMax;

			FBoundBox(Vector3 * vtMin, Vector3 * vtMax)
			{
				m_vtMin = vtMin;
				m_vtMax = vtMax;
			}

			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->GetBoundBox(m_vtMin, m_vtMax);
			}
		};

		struct FResetLocalTime
		{
			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->ResetLocalTime();
			}
		};

		struct FReloadTexture
		{
			void operator () (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->ReloadTexture();
			}
		};

		struct FSetMotionPointer
		{
			const CGrannyMotion *	m_pMotion;
			float					m_speedRatio;
			float					m_blendTime;
			int						m_loopCount;

			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->SetMotionPointer(m_pMotion, m_blendTime, m_loopCount, m_speedRatio);
			}
		};

		struct FChangeMotionPointer
		{
			const CGrannyMotion *	m_pMotion;
			float					m_speedRatio;
			int						m_loopCount;

			void operator() (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->ChangeMotionPointer(m_pMotion, m_loopCount, m_speedRatio);
			}
		};

		struct FEndStopMotionPointer
		{
			const CGrannyMotion *	m_pMotion;

			void operator () (CGrannyLODController * pController)
			{
				if (pController->isModelInstance())
					pController->SetMotionAtEnd();
			}
		};

		CGrannyLODController();
		virtual ~CGrannyLODController();

		void	Clear();

		void	CreateDeviceObjects();
		void	DestroyDeviceObjects();

		void	AddModel(CGraphicThing * pThing, int iSrcModel, CGrannyLODController * pSkelLODController=NULL);
		void	AttachModelInstance(CGrannyLODController * pSrcLODController, const char * c_szBoneName);
		void	DetachModelInstance(CGrannyLODController * pSrcLODController);
		void	SetLODLimits(float fNearLOD, float fFarLOD);
		void	SetLODLevel(BYTE bLODLevel);
		BYTE	GetLODLevel() { return m_bLODLevel; }
		// Enemies: keep highest-detail mesh — lower LODs use different DDS (far = all yellow).
		// SetLock switches to .back() immediately (do not wait for UpdateLODLevel).
		void	SetLockHighestMeshLOD(bool bLock);
		bool	IsLockHighestMeshLOD() const { return m_bLockHighestMeshLOD; }
		// SoftLOD: stamp sash pose/no-cascade-receive on every MI in the queue.
		void	SetSashMountPoseFixAll(bool bFix);
		// PC/mount: never apply global crowd AniFPSCap (looked like 2FPS walk replay).
		void	SetCrowdAniCapExempt(bool bExempt) { m_bCrowdAniCapExempt = bExempt; }
		bool	IsCrowdAniCapExempt() const { return m_bCrowdAniCapExempt; }
		void	SetMaterialImagePointer(const char* c_szImageName, CGraphicImage* pImage);
		void	SetMaterialData(const char* c_szImageName, const SMaterialData& c_rkMaterialData);
		void	SetSpecularInfo(const char* c_szMtrlName, BOOL bEnable, float fPower);

		void	RenderWithOneTexture();
		void	RenderWithTwoTexture();
		void	BlendRenderWithOneTexture();
		void	BlendRenderWithTwoTexture();

		void	Update(float fElapsedTime, float fDistanceFromCenter, float fDistanceFromCamera);
		void	UpdateLODLevel(float fDistanceFromCenterSq, float fDistanceFromCameraSq);
		void	UpdateTime(float fElapsedTime);
		void	ForceMaxAniFPS();

		void	UpdateSkeleton(const Matrix * c_pWorldMatrix, float fElapsedTime);
		void	Deform(const Matrix * c_pWorldMatrix);
		void	DeformNoSkin(const Matrix * c_pWorldMatrix);
		void	DeformNoSkinStatic(const Matrix * c_pWorldMatrix);
		void	InvalidateRestWorldPose();
		void	DeformAll(const Matrix * c_pWorldMatrix);

		void	RenderToShadowMap();
		void	RenderShadow();
		void	ReloadTexture();
#ifdef ENABLE_ENTITY_OUTLINE
		void	RenderWithoutTexture();
#endif
		bool	IsAttachedToParent() const { return m_pAttachedParentModel != NULL; }

		void	GetBoundBox(Vector3 * vtMin, Vector3 * vtMax);
		bool	Intersect(const Matrix * c_pMatrix, float * u, float * v, float * t);

		void	SetLocalTime(float fLocalTime);
		void	ResetLocalTime();

		void	SetMotionPointer(const CGrannyMotion * c_pMotion, float fBlendTime, int iLoopCount, float speedRatio);
		void	ChangeMotionPointer(const CGrannyMotion * c_pMotion, int iLoopCount, float speedRatio);
		void	SetMotionPointer(const std::shared_ptr<CGrannyMotion> c_pMotion, float fBlendTime, int iLoopCount, float speedRatio)
		{ SetMotionPointer(c_pMotion.get(), fBlendTime, iLoopCount, speedRatio); }
		void	ChangeMotionPointer(const std::shared_ptr<CGrannyMotion> c_pMotion, int iLoopCount, float speedRatio)
		{ ChangeMotionPointer(c_pMotion.get(), iLoopCount, speedRatio); }
		void	SetMotionAtEnd();

		BOOL	isModelInstance();
		CGrannyModelInstance*	GetModelInstance();
		CGrannyModelInstance*	GetCurrentModelInstance() const { return m_pCurrentModelInstance; }
		CGrannyModelInstance*	GetHighestModelInstance() const
		{
			if (!m_que_pkModelInst.empty() && m_que_pkModelInst.back())
				return m_que_pkModelInst.back();
			return m_pCurrentModelInstance;
		}
		// Number of mesh LOD levels (1 = single GR2, no _lod_XX).
		size_t	GetMeshLODCount() const { return m_que_pkModelInst.size(); }
		// v117 pose bake: applied to every LOD model instance, now and when added.
		void	SetPoseBakeAllowed(bool bAllow)
		{
			m_bPoseBakeAllowed = bAllow;
			for (CGrannyModelInstance* p : m_que_pkModelInst)
				if (p)
					p->SetPoseBakeAllowed(bAllow);
		}
		bool	HaveBlendThing() { return 0 != GetModelInstance() ? GetModelInstance()->HaveBlendThing() : false; }

	protected:
		void	SetCurrentModelInstance(CGrannyModelInstance * pgrnModelInstance);
		void	RefreshAttachedModelInstance();

		void	__ReserveSharedDeformableVertexBuffer(DWORD deformableVertexCount);

	protected:
		float								m_fLODDistance;
		DWORD								m_dwLODAniFPS;

		//// Attaching Link Data
		// Data of Parent Side
		typedef struct SAttachingModelData
		{
			CGrannyLODController *	pkLODController;
			std::string				strBoneName;
		} TAttachingModelData;

		std::vector<TAttachingModelData>	m_AttachedModelDataVector;
		// Data of Child Side
		CGrannyLODController *				m_pAttachedParentModel;

		BYTE								m_bLODLevel;
		bool								m_bLockHighestMeshLOD;
		bool								m_bCrowdAniCapExempt;
		bool								m_bPoseBakeAllowed;
		CGrannyModelInstance *				m_pCurrentModelInstance;

		// WORK
		std::deque<CGrannyModelInstance *>	m_que_pkModelInst;

		CGraphicVertexBuffer*	m_pkSharedDeformableVertexBuffer;
		// END_OF_WORK
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
