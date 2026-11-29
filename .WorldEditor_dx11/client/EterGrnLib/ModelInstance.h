#pragma once
//#define CACHE_DEFORMED_VERTEX
#include "../eterlib/GrpImage.h"
#include "../eterlib/GrpCollisionObject.h"
#include <cstdint>
#include <memory>

#include "Model.h"
#include "Motion.h"
#include "../UserInterface/Locale_inc.h"

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
extern DWORD ANIFPS_MIN;
extern DWORD ANIFPS_MAX;
#endif

class CGrannyModelInstance : public CGraphicCollisionObject
{
	public:
		enum
		{
			ANIFPS_MIN = 30,
			ANIFPS_MAX = 120,
		};
	public:
		static void DestroySystem();

		static CGrannyModelInstance* New();
		static void Delete(CGrannyModelInstance* pkInst);

		static CDynamicPool<CGrannyModelInstance>		ms_kPool;

	public:
		struct FCreateDeviceObjects
		{
			void operator() (CGrannyModelInstance * pModelInstance)
			{pModelInstance->CreateDeviceObjects();}
		};

		struct FDestroyDeviceObjects
		{
			void operator() (CGrannyModelInstance * pModelInstance)
			{pModelInstance->DestroyDeviceObjects();}
		};

	public:
		CGrannyModelInstance();
		virtual ~CGrannyModelInstance();

		bool	IsEmpty();
		void	Clear();

		bool	CreateDeviceObjects();
		void	DestroyDeviceObjects();

		// Update & Render
		void	Update(DWORD dwAniFPS);
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		void	Update(DWORD dwAniFPS, DWORD minFPS, DWORD maxFPS) { Update(dwAniFPS); }
#else
		void	Update(DWORD dwAniFPS, DWORD maxFPS) { Update(dwAniFPS); }
#endif
		void	UpdateLocalTime(float fElapsedTime);
		void	UpdateTransform(Matrix * pMatrix, float fSecondsElapsed);

		void	UpdateSkeleton(const Matrix * c_pWorldMatrix, float fLocalTime);
		void	DeformNoSkin(const Matrix * c_pWorldMatrix);
		// Rigid VTF stones: sample rest pose once, then only meshMatrices from world.
		void	DeformNoSkinStatic(const Matrix * c_pWorldMatrix);
		void	InvalidateRestWorldPose()
		{
			m_bRestWorldPoseReady = false;
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
			MarkPoseDirty();
#endif
		}
		bool	IsRestWorldPoseReady() const { return m_bRestWorldPoseReady; }
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
		void	MarkPoseDirty()
		{
			m_bPoseDirty = true;
			m_bBonePaletteDirty = true;
		}
		bool	IsPoseDirty() const { return m_bPoseDirty; }
		// MT pre-sample (Granny sample only, no lock, no FreeCompletedControls).
		// Safe ONLY for distinct instances while no Play/Free/SetClock runs on
		// other threads (CPythonCharacterManager::Deform parallel phase).
		bool	CanPreSampleWorldPose() const;
		void	PreSampleWorldPose();
		// MT pre-sample for bone-attached parts (rider body on horse, weapon,
		// sash). Runs in waves after the parent pose is final for this frame;
		// UpdateWorldPose then consumes the result instead of resampling on main.
		static void	BeginAttachPreSampleFrame()
		{
			if (++ms_dwAttachPreSampleFrame == 0)
				ms_dwAttachPreSampleFrame = 1;
		}
		bool	CanPreSampleAttachedPose() const;
		bool	PreSampleAttachedPose();
		bool	IsAttachPreSampledThisFrame() const { return m_dwAttachPreSampleFrame == ms_dwAttachPreSampleFrame; }
		bool	IsBonePaletteDirty() const { return m_bBonePaletteDirty; }
		void	ClearBonePaletteDirty() { m_bBonePaletteDirty = false; }
#endif
		// v117 pose bake (ATH64_POSE_BAKE): set by CGrannyLODController for non-PC actors.
		void	SetPoseBakeAllowed(bool bAllow) { m_bPoseBakeAllowed = bAllow; }
		bool	IsPoseBakeAllowed() const { return m_bPoseBakeAllowed; }
		// Main thread, once per frame before the parallel pre-sample.
		static void	PoseBakeServiceFrame();
		void	Deform(const Matrix * c_pWorldMatrix);

		void	RenderWithOneTexture();
		void	RenderWithTwoTexture();
		void	BlendRenderWithOneTexture();
		void	BlendRenderWithTwoTexture();
		void	RenderWithoutTexture();
		// Body deform already drawn via VS_PNTSkinnedInst — still draw rigid attach meshes.
		void	SetSkipDeformMeshRender(bool bSkip) { m_bSkipDeformMeshRender = bSkip; }
		bool	IsSkipDeformMeshRender() const { return m_bSkipDeformMeshRender; }
		// Rigid already in VTF batch with skinned-instanced mobs.
		void	SetSkipRigidMeshRender(bool bSkip) { m_bSkipRigidMeshRender = bSkip; }
		bool	IsSkipRigidMeshRender() const { return m_bSkipRigidMeshRender; }
		// Sash only — enables solo sphere chrome re-bind after mob ForceDiffuse.
		void	SetSashMountPoseFix(bool bFix) { m_bSashMountPoseFix = bFix; }
		// PART_MAIN (or any parent) with sash/weapon children — must UpdateWorldPose
		// every Deform; clean-pose early-out left Spine2/hand stale → attach flicker.
		void	SetAttachBoneDonor(bool bDonor) { m_bAttachBoneDonor = bDonor; }
		bool	IsAttachBoneDonor() const { return m_bAttachBoneDonor; }
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
		// World matrix passed to the last full Deform (sash compose / part transform
		// included). VS_INST uses it so packed parts match the solo-skinned body exactly.
		bool	GetLastDeformWorld(Matrix* pOut) const
		{
			if (!pOut || !m_bLastDeformWorldValid)
				return false;
			*pOut = m_matLastDeformWorld;
			return true;
		}
#endif

		// Model
		CGrannyModel* GetModel();
		void	SetMaterialImagePointer(const char* c_szImageName, CGraphicImage* pImage);

		// VTF instancing support
		const Matrix* GetMeshMatricesPtr() const { return m_meshMatrices; }
		int GetMeshCount() const;
		CGrannyMaterialPalette& GetMaterialPaletteRef() { return m_kMtrlPal; }
		bool HasRigidMeshes() const;
		// Skinned instancing helpers (public read of pose/bones)
		granny_model_instance* GetGrannyModelInstancePtr() const { return m_pgrnModelInstance; }
		granny_world_pose* GetWorldPosePtr() const { return __GetWorldPosePtr(); }
		int GetMaxBoneIndexHint() const { return __GetMaxBoneIndex(); }
#if defined(AMERIA_DETAIL_SCENE_LOG) && AMERIA_DETAIL_SCENE_LOG
		int GetSkeletonBoneCount() const
		{
			if (!m_pgrnModelInstance)
				return 0;
			granny_skeleton* pSkel = GrannyGetSourceSkeleton(m_pgrnModelInstance);
			if (!pSkel || pSkel->BoneCount <= 0)
				return 0;
			return (int)pSkel->BoneCount;
		}
		const char* GetSkeletonName() const
		{
			if (!m_pgrnModelInstance)
				return "";
			granny_skeleton* pSkel = GrannyGetSourceSkeleton(m_pgrnModelInstance);
			if (!pSkel || !pSkel->Name)
				return "";
			return pSkel->Name;
		}
		const char* GetSkeletonBoneName(int index) const
		{
			if (!m_pgrnModelInstance || index < 0)
				return "";
			granny_skeleton* pSkel = GrannyGetSourceSkeleton(m_pgrnModelInstance);
			if (!pSkel || !pSkel->Bones || index >= pSkel->BoneCount)
				return "";
			return pSkel->Bones[index].Name ? pSkel->Bones[index].Name : "";
		}
#endif
		// Linked parts (hair→MAIN): remapped blend indices. Prefer over model shared VB.
		ID3D11Buffer* GetSkinnedD3DVertexBuffer() const { return __GetSkinnedD3DVertexBuffer(); }
		bool HasLocalSkinnedVertexBuffer() const { return m_bHasLocalSkinnedVB; }

		static bool ms_bShadowSkipRigid;
#ifdef ENABLE_DEBUG_OVERLAY
		static int ms_iActiveInstanceCount;
		static int ms_iDeformVertexSum;
		static int GetActiveInstanceCount() { return ms_iActiveInstanceCount; }
		static int GetDeformVertexSum() { return ms_iDeformVertexSum; }
		static void ResetDeformVertexSum() { ms_iDeformVertexSum = 0; }
#else
		static int GetActiveInstanceCount() { return 0; }
		static DWORD GetDeformVertexSum() { return 0; }
		static void ResetDeformVertexSum() {}
#endif
		void	DeformPNTVertices(void* pvDest);
		void	SetMaterialData(const char* c_szImageName, const SMaterialData& c_rkMaterialData);
		void	SetSpecularInfo(const char* c_szMtrlName, BOOL bEnable, float fPower);

		void	SetMainModelPointer(CGrannyModel* pkModel, CGraphicVertexBuffer* pkSharedDefromableVertexBuffer);
		void	SetLinkedModelPointer(CGrannyModel* pkModel, CGraphicVertexBuffer* pkSharedDefromableVertexBuffer, CGrannyModelInstance** ppkSkeletonInst);

		// Motion
		void	SetMotionPointer(const CGrannyMotion* pMotion, float blendTime=0.0f, int loopCount=0, float speedRatio=1.0f);
		void	ChangeMotionPointer(const CGrannyMotion* pMotion, int loopCount=0, float speedRatio=1.0f);
		void	SetMotionPointer(const std::shared_ptr<CGrannyMotion> pMotion, float blendTime=0.0f, int loopCount=0, float speedRatio=1.0f)
		{ SetMotionPointer(pMotion.get(), blendTime, loopCount, speedRatio); }
		void	ChangeMotionPointer(const std::shared_ptr<CGrannyMotion> pMotion, int loopCount=0, float speedRatio=1.0f)
		{ ChangeMotionPointer(pMotion.get(), loopCount, speedRatio); }
		void	SetMotionAtEnd();
		bool	IsMotionPlaying();

		void	CopyMotion(CGrannyModelInstance * pModelInstance, bool bIsFreeSourceControl=false);

		// Time
		void	SetLocalTime(float fLocalTime);
		int		ResetLocalTime();
		float	GetLocalTime();
		float	GetNextTime();

		// WORK
		DWORD	GetDeformableVertexCount();
		DWORD	GetVertexCount();

		// END_OF_WORK

		// Bone & Attaching
		const float *	GetBoneMatrixPointer(int iBone) const;
		const float *	GetCompositeBoneMatrixPointer(int iBone) const;
		bool			GetMeshMatrixPointer(int iMesh, const Matrix ** c_ppMatrix) const;
		bool			GetBoneIndexByName(const char * c_szBoneName, int * pBoneIndex) const;
		void			SetParentModelInstance(const CGrannyModelInstance* c_pParentModelInstance, const char * c_szBoneName);
		void			SetParentModelInstance(const CGrannyModelInstance* c_pParentModelInstance, int iBone);
		const CGrannyModelInstance* GetParentModelInstance() const { return mc_pParentInstance; }
		bool			IsSashMountPoseFix() const { return m_bSashMountPoseFix; }
		bool			HasAttachGrandparent() const
		{
			return mc_pParentInstance && mc_pParentInstance->mc_pParentInstance != nullptr;
		}
		void			SetAttachEaseZ(float fZ) { m_fAttachEaseZ = fZ; }
		float			GetAttachEaseZ() const { return m_fAttachEaseZ; }

		// Collision Detection
		bool	Intersect(const Matrix * c_pMatrix, float * pu, float * pv, float * pt);
		void	MakeBoundBox(TBoundBox* pBoundBox, const float* mat, const float* OBBMin, const float* OBBMax, Vector3* vtMin, Vector3* vtMax);
		void	GetBoundBox(Vector3 * vtMin, Vector3* vtMax);
		bool	GetDeformedMeshWorldMatrix(int iMesh, const Matrix** ppMatrix) const;
#ifdef ENABLE_ENTITY_OUTLINE
		static void	SetOutlineExtraTransform(const Matrix* pMatrix) { s_pOutlineExtraTransform = pMatrix; }
		static void	SetOutlineMaskRender(bool bEnable) { s_bOutlineMaskRender = bEnable; }
		static bool IsOutlineMaskRender() { return s_bOutlineMaskRender; }
#else
		static void	SetOutlineExtraTransform(const Matrix*) {}
		static void	SetOutlineMaskRender(bool) {}
		static bool IsOutlineMaskRender() { return false; }
#endif

		// Reload Texture
		void	ReloadTexture();

#ifdef ENABLE_MESH_DEFORM_CS
		ID3D11Buffer* __GetMeshDeformCSOutputBuffer() const
		{
			// Never bind an unwritten / skipped UAV (invisible mobs or spike explode).
			if (!m_bMeshDeformCSHasValidOutput || m_bSkipMeshDeformCS)
				return nullptr;
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			if (__IsMeshDeformBatchBindingValid())
				return m_pMeshDeformBatchOutputBuf;
			// Stale batch alias: draw last-good private UAV (same buffer after CopySubresource).
			// Do NOT return nullptr here — that was the floating hair/weapon bug on PC crowd.
#endif
			return m_bMeshDeformCSReady ? m_pMeshDeformOutputBuf : nullptr;
		}
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		UINT __GetMeshDeformCSVertexByteOffset() const
		{
			if (!m_bMeshDeformCSHasValidOutput || m_bSkipMeshDeformCS || !__IsMeshDeformBatchBindingValid())
				return 0;
			return m_uMeshDeformBatchByteOffset;
		}
		bool __IsMeshDeformBatchBindingValid() const;
		void ClearMeshDeformBatchBinding()
		{
			m_pMeshDeformBatchOutputBuf = nullptr;
			m_uMeshDeformBatchByteOffset = 0;
			m_uMeshDeformBatchGen = 0;
		}
#endif
		void InvalidateMeshDeformCSOutput()
		{
			m_bMeshDeformCSHasValidOutput = false;
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
			ClearMeshDeformBatchBinding();
#endif
		}
		// After VS_INST miss: clear SkipCS + rebuild UAV same frame (avoids transparent ghosts).
		// Must be SYNCHRONOUS — deferred batch enqueue after Deform flush never runs → shards.
		void ForceDispatchMeshDeformCS()
		{
			// Sticky shared-pose skip left world-pose unupdated → CS skins garbage → spike explode.
			if (m_bSkipSharedPoseDeform)
			{
				m_bSkipSharedPoseDeform = false;
				m_pkSharedPoseDonor = nullptr;
			}
			m_bSkipMeshDeformCS = false;
			if (!m_bMeshDeformCSReady)
				return;
			// Stale HasValidOutput after saddle detach must NOT early-out — bone
			// palette dirty means composites changed (dismount explode on collab GPUs).
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
			if (m_bMeshDeformCSHasValidOutput && !m_bBonePaletteDirty)
				return;
#else
			if (m_bMeshDeformCSHasValidOutput)
				return;
#endif
			// Ensure a live Granny pose before CS (followers may never have Sample'd this frame).
			UpdateWorldPose();
			const bool bWasDefer = ms_bDeferMeshDeformCS;
			ms_bDeferMeshDeformCS = false;
			__DispatchMeshDeformCS();
			ms_bDeferMeshDeformCS = bWasDefer;
		}
		// Clearing SkipCS after a VS_INST miss must drop stale UAVs — otherwise solo
		// Render skins with last-frame CS verts → spike/shard explode.
		void SetSkipMeshDeformCS(bool bSkip)
		{
			if (m_bSkipMeshDeformCS && !bSkip)
			{
				InvalidateMeshDeformCSOutput();
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
				// Force next Deform/ForceDispatch to resample — stale saddle/pet
				// composites + new foot world = spike explode on collab GPUs.
				MarkPoseDirty();
#endif
			}
			m_bSkipMeshDeformCS = bSkip;
		}
		bool IsSkipMeshDeformCS() const { return m_bSkipMeshDeformCS; }
		bool	IsMeshDeformCSReady() const { return m_bMeshDeformCSReady; }
		bool	IsMeshDeformCSHasValidOutput() const { return m_bMeshDeformCSHasValidOutput; }
		void	FlushDeferredMeshDeformCS();
		static void SetDeferMeshDeformCS(bool bDefer) { ms_bDeferMeshDeformCS = bDefer; }
		static bool IsDeferMeshDeformCS() { return ms_bDeferMeshDeformCS; }
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		void SetMeshDeformBatchAllowed(bool bAllow) { m_bMeshDeformBatchAllowed = bAllow; }
		bool IsMeshDeformBatchAllowed() const { return m_bMeshDeformBatchAllowed; }
		void ClearStaleMeshDeformBatchIfNeeded();
		// event: 1=stale clear, 2=enqueue fail (a=vtx,b=bones), 3=render no CS
		typedef void (*MeshDeformBatchDiagFn)(int event, UINT a, UINT b);
		static void SetMeshDeformBatchDiag(MeshDeformBatchDiagFn pfn) { ms_pfnBatchDiag = pfn; }
		static void NotifyMeshDeformBatchDiag(int event, UINT a = 0, UINT b = 0)
		{
			if (ms_pfnBatchDiag)
				ms_pfnBatchDiag(event, a, b);
		}
#endif
#endif
		// Shared-pose VS_INST: non-donors skip GrannySample; bones come from donor palette on GPU.
		void SetSkipSharedPoseDeform(bool bSkip)
		{
			m_bSkipSharedPoseDeform = bSkip;
			if (!bSkip)
				m_pkSharedPoseDonor = nullptr;
		}
		bool IsSkipSharedPoseDeform() const { return m_bSkipSharedPoseDeform; }
		void SetSharedPoseDonor(CGrannyModelInstance* pDonor) { m_pkSharedPoseDonor = pDonor; }
		CGrannyModelInstance* GetSharedPoseDonor() const { return m_pkSharedPoseDonor; }

		// WaitCyclePoseAtlas hint (InstanceBase sets for WAIT remotes before Deform).
		void SetWaitCycleAtlasHint(uintptr_t modelKey, uint32_t motionKey, float cycleLen, bool isMount)
		{
			m_bWaitAtlasHint = true;
			m_uWaitAtlasModelKey = modelKey;
			m_dwWaitAtlasMotionKey = motionKey;
			m_fWaitAtlasCycleLen = cycleLen;
			m_bWaitAtlasMount = isMount;
		}
		void ClearWaitCycleAtlasHint()
		{
			m_bWaitAtlasHint = false;
			m_uWaitAtlasModelKey = 0;
			m_dwWaitAtlasMotionKey = 0;
			m_fWaitAtlasCycleLen = 0.0f;
			m_bWaitAtlasMount = false;
		}
		bool HasWaitCycleAtlasHint() const { return m_bWaitAtlasHint; }

	protected:
		void	__Initialize();

		void	__DestroyModelInstance();
		void	__DestroyMeshMatrices();
		void	__DestroyDynamicVertexBuffer();

		void	__CreateModelInstance();
		void	__CreateMeshMatrices();
		void	__CreateDynamicVertexBuffer();

		// WORK
		void	__DestroyWorldPose();
		void	__CreateWorldPose(CGrannyModelInstance* pkSrcModelInst);

		bool	__CreateMeshBindingVector(CGrannyModelInstance* pkDstModelInst);
		void	__DestroyMeshBindingVector();

#if GrannyProductMinorVersion==4
		int*	__GetMeshBoneIndices(unsigned int iMeshBinding) const;
#elif GrannyProductMinorVersion==11 || GrannyProductMinorVersion==9 || GrannyProductMinorVersion==8 || GrannyProductMinorVersion==7
		const granny_int32x*	__GetMeshBoneIndices(unsigned int iMeshBinding) const;
#else
#error "unknown granny version"
#endif
#ifdef ENABLE_ENTITY_OUTLINE
		static const Matrix* s_pOutlineExtraTransform;
		static bool s_bOutlineMaskRender;
#endif

		bool	__IsDeformableVertexBuffer();
		void	__SetSharedDeformableVertexBuffer(CGraphicVertexBuffer* pkSharedDeformableVertexBuffer);

		ID3D11Buffer* __GetDeformableD3DVertexBufferPtr();
		CGraphicVertexBuffer&	__GetDeformableVertexBufferRef();

		granny_world_pose* __GetWorldPosePtr() const;

		bool	__CreateLocalSkinnedVertexBuffer();
		void	__DestroyLocalSkinnedVertexBuffer();
		ID3D11Buffer* __GetSkinnedD3DVertexBuffer() const;
		int		__GetMaxBoneIndex() const;
#ifdef ENABLE_MESH_DEFORM_CS
		bool	__CreateMeshDeformCSBuffers();
		void	__DestroyMeshDeformCSBuffers();
		bool	__DispatchMeshDeformCS();
#endif
		// END_OF_WORK

		// Update & Render
		void	UpdateWorldPose();
		void	UpdateWorldMatrices(const Matrix * c_pWorldMatrix);

		void	RenderMeshNodeListWithOneTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType);
		void	RenderMeshNodeListWithTwoTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType);
		void	RenderMeshNodeListWithoutTexture(CGrannyMesh::EType eMeshType, CGrannyMaterial::EType eMtrlType);

	protected:
		// Static Data
		CGrannyModel *					m_pModel;

		// Granny Data
		granny_model_instance *			m_pgrnModelInstance;

		granny_control *				m_pgrnCtrl;
		granny_animation *				m_pgrnAni;

		// Meshes' Transform Data
		Matrix *					m_meshMatrices;

		// Attaching Data
		const CGrannyModelInstance *	mc_pParentInstance;
		int								m_iParentBoneIndex;
		// Mount seat blend: temporary Z on saddle attach matrix (foot→saddle / soft land).
		float							m_fAttachEaseZ;

		// Game Data
		float							m_fLocalTime;
		float							m_fSecondsElapsed;

		DWORD							m_dwOldUpdateFrame;

		CGrannyMaterialPalette			m_kMtrlPal;

		// WORK
		granny_world_pose*					m_pgrnWorldPoseReal;
		std::vector<granny_mesh_binding*>	m_vct_pgrnMeshBinding;

		// Dynamic Vertex Buffer
		CGraphicVertexBuffer*			m_pkSharedDeformableVertexBuffer;
		CGraphicVertexBuffer			m_kLocalDeformableVertexBuffer;
		bool							m_isDeformableVertexBuffer;

		CGraphicVertexBuffer			m_kLocalSkinnedVertexBuffer;
		int								m_nLocalMaxBoneIndex;
		bool							m_bHasLocalSkinnedVB;
		bool							m_bSkipDeformMeshRender;
		bool							m_bSkipRigidMeshRender;
		bool							m_bSashMountPoseFix;
		bool							m_bAttachBoneDonor;
		bool							m_bSkipSharedPoseDeform;
		bool							m_bWaitAtlasHint;
		bool							m_bWaitAtlasMount;
		uintptr_t						m_uWaitAtlasModelKey;
		uint32_t						m_dwWaitAtlasMotionKey;
		float							m_fWaitAtlasCycleLen;
		CGrannyModelInstance*			m_pkSharedPoseDonor; // non-owning; shadow uses donor bones
#ifdef ENABLE_MESH_DEFORM_CS
		ID3D11Buffer*					m_pMeshDeformInputBuf;
		ID3D11ShaderResourceView*		m_pMeshDeformInputSRV;
		ID3D11Buffer*					m_pMeshDeformOutputBuf;
		ID3D11UnorderedAccessView*		m_pMeshDeformOutputUAV;
		UINT							m_uMeshDeformVertexCount;
		bool							m_bMeshDeformCSReady;
		bool							m_bMeshDeformCSPending;
		bool							m_bMeshDeformCSHasValidOutput; // true after at least one successful CS write
		bool							m_bSkipMeshDeformCS;
#if defined(ENABLE_PERF_MESH_DEFORM_OPT) && ENABLE_PERF_MESH_DEFORM_OPT \
	&& defined(ENABLE_PERF_MESH_DEFORM_SHARED_INPUT) && ENABLE_PERF_MESH_DEFORM_SHARED_INPUT
		bool							m_bMeshDeformInputShared; // input SRV from shared model+binding cache
		uint64_t						m_uMeshDeformSharedKey;
#endif
		static bool						ms_bDeferMeshDeformCS;
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		ID3D11Buffer*					m_pMeshDeformBatchOutputBuf; // not owned (ping-pong slot)
		UINT							m_uMeshDeformBatchByteOffset;
		UINT							m_uMeshDeformBatchGen;
		bool							m_bMeshDeformBatchAllowed;
		static MeshDeformBatchDiagFn	ms_pfnBatchDiag;
#endif
#endif
		// END_OF_WORK

		// TEST
		CGrannyModelInstance** m_ppkSkeletonInst;
		// END_OF_TEST
		// Rest/bind world pose already sampled (static rigid deform reuse).
		bool							m_bRestWorldPoseReady;
#ifdef ENABLE_GRANNY2_RUNTIME_REWRITE
		// Granny2 rewrite: skip SampleModelAnimations when clock/motion unchanged.
		bool							m_bPoseDirty;
		// v117 pose bake (members unconditional: identical class layout in every TU).
		int		__PoseBakeTry(granny_world_pose* pPose, granny_skeleton* pSkel);
		void	__PoseBakeVerify(granny_world_pose* pPose);
		bool							m_bPoseBakeAllowed;
		void*							m_pPoseBakeTable;
		const void*						m_pPoseBakeKeyModel;
		const void*						m_pPoseBakeKeyAni;
		float							m_fPoseBakeLocalTime;
		// Pre-sampled on a worker: FreeCompletedModelControls deferred to main thread.
		bool							m_bPreSampleFreePending;
		DWORD							m_dwAttachPreSampleFrame;
		static DWORD					ms_dwAttachPreSampleFrame;
		// Skip CS / GPU bone upload when pose composites unchanged (world handled separately).
		bool							m_bBonePaletteDirty;
		DWORD							m_dwBoneUploadPoseFrame;
		Matrix							m_matLastBoneUploadWorld;
		// Last world used in Deform — skip meshMatrices rebuild when pose+world unchanged.
		Matrix							m_matLastDeformWorld;
		bool							m_bLastDeformWorldValid;
#endif
#ifdef _TEST
		Matrix TEST_matWorld;
#endif
	public:
		bool							HaveBlendThing() { return m_pModel->HaveBlendThing(); }
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
