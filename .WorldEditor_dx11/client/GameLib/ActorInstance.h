#pragma once

// class CActorInstance

//		Note : ĳ������ Lighting, Local Point Light, Weapon Trace ���� ȿ���� �޺� ����Ÿ, ���� ����Ÿ,
//             ��� ����Ÿ ���� �߻���, ��ü������ �����ϴ� ���� �Ŵ����� �� ���̴�.

#include "FlyTarget.h"
#include "RaceData.h"
#include "RaceMotionData.h"
#include "PhysicsObject.h"
#include "ActorInstanceInterface.h"
#include "Interface.h"
//#include "../eterGrnLib/ThingInstance.h"
#include "GameLibDefines.h"
#include "../UserInterface/Locale_inc.h"

#ifdef ENABLE_SKILL_COLOR_SYSTEM
#include "../UserInterface/GameType.h"
#endif
class CItemData;
class CWeaponTrace;
class IFlyEventHandler;
class CAthTreeWrapper;
#ifdef AET2_FIX_MEMORY_SPEEDTREE
#include <memory>
typedef std::shared_ptr<CAthTreeWrapper> AthTreeWrapperPtr;
#endif

enum EMainRaceType
{
    MAIN_RACE_WARRIOR_M,
    MAIN_RACE_ASSASSIN_W,
    MAIN_RACE_SURA_M,
    MAIN_RACE_SHAMAN_W,
    MAIN_RACE_WARRIOR_W,
    MAIN_RACE_ASSASSIN_M,
    MAIN_RACE_SURA_W,
    MAIN_RACE_SHAMAN_M,
    MAIN_RACE_MAX_NUM,
};

class IMobProto : public CSingleton<IMobProto>
{
	public:
		IMobProto() {}
		virtual ~IMobProto() {}

		virtual bool FindRaceType(UINT eRace, UINT* puType);
};

class CActorInstance : public IActorInstance, public IFlyTargetableObject
{
	public:
		class IEventHandler
		{
			public:
				static IEventHandler* GetEmptyPtr();

			public:
				struct SState
				{
					TPixelPosition kPPosSelf;
					FLOAT fAdvRotSelf;
				};

			public:
				IEventHandler() {}
				virtual ~IEventHandler() {}

				virtual void OnSyncing(const SState& c_rkState) = 0;
				virtual void OnWaiting(const SState& c_rkState) = 0;
				virtual void OnMoving(const SState& c_rkState) = 0;
				virtual void OnMove(const SState& c_rkState) = 0;
				virtual void OnStop(const SState& c_rkState) = 0;
				virtual void OnWarp(const SState& c_rkState) = 0;
				virtual void OnSetAffect(UINT uAffect) = 0;
				virtual void OnResetAffect(UINT uAffect) = 0;
				virtual void OnClearAffects() = 0;

				virtual void OnAttack(const SState& c_rkState, WORD wMotionIndex) = 0;
				virtual void OnUseSkill(const SState& c_rkState, UINT uMotSkill, UINT uMotLoopCount) = 0;

				virtual void OnHit(UINT uSkill, CActorInstance& rkActorVictim, BOOL isSendPacket) = 0;

				virtual void OnChangeShape() = 0;
		};

	// 2004.07.05.myevan.�ý�ź�� �ʿ� ���̴� �����ذ�
	private:
		static IBackground& GetBackground();

	public:
		static bool IsDirLine();

	public:

		enum EType
		{
			TYPE_ENEMY,
			TYPE_NPC,
			TYPE_STONE,
			TYPE_WARP,
			TYPE_DOOR,
			TYPE_BUILDING,
			TYPE_PC,
			TYPE_POLY,
			TYPE_HORSE,
			TYPE_GOTO,
#ifdef ENABLE_NEW_PET_SYSTEM
			TYPE_PET,
#endif
			TYPE_OBJECT, // Only For Client
		};

		enum ERenderMode
		{
			RENDER_MODE_NORMAL,
			RENDER_MODE_BLEND,
			RENDER_MODE_ADD,
			RENDER_MODE_MODULATE,
		};

		/////////////////////////////////////////////////////////////////////////////////////
		// Motion Queueing System
		enum EMotionPushType
		{
			MOTION_TYPE_NONE,
			MOTION_TYPE_ONCE,
			MOTION_TYPE_LOOP,
		};

		typedef struct SReservingMotionNode
		{
			EMotionPushType	iMotionType;

			float			fStartTime;
			float			fBlendTime;
			float			fDuration;
			float			fSpeedRatio;

			DWORD			dwMotionKey;
		} TReservingMotionNode;

		struct SCurrentMotionNode
		{
			EMotionPushType	iMotionType;
			DWORD			dwMotionKey;

			DWORD			dwcurFrame;
			DWORD			dwFrameCount;

			float			fStartTime;
			float			fEndTime;
			float			fSpeedRatio;

			int				iLoopCount;
			UINT			uSkill;
		};

		typedef std::deque<TReservingMotionNode> TMotionDeque;
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		// Motion Event
		typedef struct SMotionEventInstance
		{
			int iType;
			int iMotionEventIndex;
			float fStartingTime;

			const CRaceMotionData::TMotionEventData * c_pMotionData;
		} TMotionEventInstance;

		typedef std::list<TMotionEventInstance> TMotionEventInstanceList;
		typedef TMotionEventInstanceList::iterator TMotionEventInstanceListIterator;
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		// For Collision Detection
		typedef struct SCollisionPointInstance
		{
			const NRaceData::TCollisionData * c_pCollisionData;
			BOOL isAttached;
			DWORD dwModelIndex;
			DWORD dwBoneIndex;
			CDynamicSphereInstanceVector SphereInstanceVector;
		} TCollisionPointInstance;
		typedef std::list<TCollisionPointInstance> TCollisionPointInstanceList;
		typedef TCollisionPointInstanceList::iterator TCollisionPointInstanceListIterator;

		typedef std::map<CActorInstance*, float> THittedInstanceMap;
		typedef std::map<const NRaceData::THitData *, THittedInstanceMap> THitDataMap;
		struct SSplashArea
		{
			BOOL isEnableHitProcess;
			UINT uSkill;
			MOTION_KEY MotionKey;
			float fDisappearingTime;
			const CRaceMotionData::TMotionAttackingEventData * c_pAttackingEvent;
			CDynamicSphereInstanceVector SphereInstanceVector;

			THittedInstanceMap HittedInstanceMap;
		};

		typedef struct SHittingData
		{
			BYTE byAttackingType;
			DWORD dwMotionKey;
			BYTE byEventIndex;
		} THittingData;
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		// For Attaching
		enum EAttachEffect
		{
			EFFECT_LIFE_NORMAL,
			EFFECT_LIFE_INFINITE,
			EFFECT_LIFE_WITH_MOTION,
		};

		struct TAttachingEffect
		{
			DWORD dwEffectIndex;
			int iBoneIndex;
			DWORD dwModelIndex;
			Matrix matTranslation;
			BOOL isAttaching;

			int iLifeType;
			DWORD dwEndTime;
		};
		/////////////////////////////////////////////////////////////////////////////////////

	public:
		static void ShowDirectionLine(bool isVisible);
		static void DestroySystem();

	public:
		CActorInstance();
		virtual ~CActorInstance();

		// 20041201.myevan.�ν��Ͻ����̽��� �Լ�
		void INSTANCEBASE_Transform();
		// Split of INSTANCEBASE_Transform for the MT path (CPythonCharacterManager::
		// UpdateTransform). Body = per-actor math + Granny clock (CGrannyApiLock);
		// Tail = attached FX + SpherePack + collision (shared state, main thread).
		bool CanTransformParallel() const;
		void INSTANCEBASE_TransformParallelBody();
		void INSTANCEBASE_TransformSerialTail();
		// Mounted rider MT split: Prepare (main: seat ease) → Body (worker: horse
		// body, then rider body reading the horse position) → Tail (main: horse
		// tail, rider tail). Same per-actor order as INSTANCEBASE_Transform.
		bool CanTransformParallelMounted() const;
		void INSTANCEBASE_TransformMountedPrepare();
		void INSTANCEBASE_TransformMountedBody();
		void INSTANCEBASE_TransformMountedTail();
		void INSTANCEBASE_Deform();

		void Destroy();

		void Move();
		void Stop(float fBlendingTime=0.15f);

		void SetMainInstance();
		bool IsMainInstance();

		void SetParalysis(bool isParalysis);
		void SetFaint(bool isFaint);
		void SetSleep(bool isSleep);
		void SetResistFallen(bool isResistFallen);

		void SetAttackSpeed(float fAtkSpd);
		void SetMoveSpeed(float fMovSpd);

		void SetMaterialAlpha(DWORD dwAlpha);
		void SetMaterialColor(DWORD dwColor);

		void SetEventHandler(IEventHandler* pkEventHandler);

		bool SetRace(DWORD eRace);
		void SetHair(DWORD eHair);
		void SetVirtualID(DWORD dwVID);
		#ifdef ENABLE_SASH_SYSTEM
		#ifdef ENABLE_OBJ_SCALLING
		void	AttachSash(CItemData * pItemData, float fSpecular = 0.0f, float fScaleX = 1.0f, float fScaleY = 1.0f, float fScaleZ = 1.0f, float fPosX = 0.0f, float fPosY = 0.0f, float fPosZ = 0.0f);
		#else
		void	AttachSash(CItemData * pItemData, float fSpecular = 0.0f);
		#endif
		#endif
		void SetShape(DWORD eShape, float fSpecular=0.0f);
		void ChangeMaterial(const char * c_szFileName);

#ifdef ENABLE_OBJ_SCALLING
		void SetPartScale(DWORD dwPart, float fX, float fY, float fZ);
		void SetPartScalePosition(DWORD dwPart, float fX, float fY, float fZ);
		bool GetPartTransformMatrix(DWORD dwPart, Matrix* pMatrix);
#endif

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		DWORD* GetSkillColorByMotionID(DWORD dwMotionID)
		{
			if (dwMotionID >= CRaceMotionData::SKILL_NUM)
				return NULL;
			return m_dwSkillColor[dwMotionID];
		};
		DWORD* GetSkillColorByEffectID(DWORD dwEffectID);
		void ChangeSkillColor(const DWORD* c_dwSkillColor);

	protected:
		DWORD m_dwSkillColor[CRaceMotionData::SKILL_NUM][ESkillColorLength::MAX_EFFECT_COUNT];
#endif

	public:
		void SetComboType(WORD wComboType);

		DWORD GetRace();
		DWORD GetVirtualID();

		UINT GetActorType() const;
		void SetActorType(UINT eType);

		bool CanAct();
		bool CanMove();
		bool CanAttack();
		bool CanUseSkill();

		bool IsPC();
		bool IsNPC();
		bool IsEnemy();

#ifdef NEW_PET_SYSTEM
		bool IsNewPet();
#endif
#ifdef ENABLE_NEW_PET_SYSTEM
		bool IsPet();
		bool IsNewPet();
#endif

		bool IsMount();
		static bool IsMountRace(DWORD dwRace);
		bool IsStone();
		bool IsWarp();
		bool IsGoto();
		bool IsObject();
		bool IsDoor();
		bool IsPoly();
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_BLOOD_EFFECT)
		bool IsIceBlood();
		bool IsTreeBlood();
#endif

		bool IsBuilding();

		bool IsHandMode();
		bool IsBowMode();
		bool IsTwoHandMode();

		void AttachWeapon(DWORD dwItemIndex,DWORD dwParentPartIndex = CRaceData::PART_MAIN, DWORD dwPartIndex = CRaceData::PART_WEAPON);
		void AttachWeapon(DWORD dwParentPartIndex, DWORD dwPartIndex, CItemData * pItemData);

		void RefreshActorInstance();
		DWORD GetPartItemID(DWORD dwPartIndex);
		void ChangePart(DWORD dwPartIndex, DWORD dwItemIndex);

		// Attach Effect
		BOOL GetAttachingBoneName(DWORD dwPartIndex, const char ** c_szBoneName);
		void UpdateAttachingInstances();
		// 0 = every Transform; >0 = min ms between attach-matrix refreshes (remote idle).
		void SetAttachingUpdateIntervalMs(DWORD ms) { m_dwAttachingUpdateIntervalMs = ms; }
		void  DettachEffect(DWORD dwEID);
		DWORD AttachEffectByName(DWORD dwParentPartIndex, const char * c_pszBoneName, const char * c_pszEffectFileName);
		// DWORD AttachEffectByID(DWORD dwParentPartIndex, const char * c_pszBoneName, DWORD dwEffectID, const Vector3 * c_pv3Position = NULL);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		DWORD AttachEffectByID(DWORD dwParentPartIndex, const char* c_pszBoneName, DWORD dwEffectID, const Vector3* c_pv3Position = NULL, float fParticleScale = 1.0f, const Vector3* c_pv3MeshScale = NULL, DWORD* dwSkillColor = NULL, bool bEffectColorMask = false);
#else
		DWORD AttachEffectByID(DWORD dwParentPartIndex, const char* c_pszBoneName, DWORD dwEffectID, const Vector3* c_pv3Position = NULL, float fParticleScale = 1.0f, const Vector3* c_pv3MeshScale = NULL);
#endif

		DWORD AttachSmokeEffect(DWORD eSmoke);

		// Debug: list / strip attached MSE rendered on this actor
		int DetachAttachingEffectsMatching(const char* c_szNeedle);

		/////////////////////////////////////////////////////////////////////////////////////
		// Motion Queueing System
		void SetMotionMode(int iMotionMode); // FIXME : ����� �ð��� ������ �����ϰԲ� �Ѵ�.
		int GetMotionMode();
		void SetLoopMotion(DWORD dwMotion, float fBlendTime = 0.1f, float fSpeedRatio=1.0f);
		bool InterceptOnceMotion(DWORD dwMotion, float fBlendTime = 0.1f, UINT uSkill=0, float fSpeedRatio=1.0f);
		bool InterceptLoopMotion(DWORD dwMotion, float fBlendTime = 0.1f);
		// After SetMotionAtEnd: prevent __MotionEventProcess from walking 0→end
		// (re-fires every SPAWN EFFECT keyframe / loop — metin fall smoke ×10–15).
		void SkipMotionEventsToEnd();
		bool PushOnceMotion(DWORD dwMotion, float fBlendTime = 0.1f, float fSpeedRatio=1.0f); // FIXME : ����� �ð��� ������ �����ϰԲ� �Ѵ�.
		bool PushLoopMotion(DWORD dwMotion, float fBlendTime = 0.1f, float fSpeedRatio=1.0f); // FIXME : ����� �ð��� ������ �����ϰԲ� �Ѵ�.
		void SetMotionLoopCount(int iCount);

		bool IsPushing();

		BOOL isLock();
		BOOL IsUsingSkill();
		BOOL CanCheckAttacking();
		BOOL CanCancelSkill();
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		// Collison Detection
		bool CreateCollisionInstancePiece(DWORD dwAttachingModelIndex, const NRaceData::TAttachingData * c_pAttachingData, TCollisionPointInstance * pPointInstance);

		void UpdatePointInstance();
		void UpdatePointInstance(TCollisionPointInstance * pPointInstance);
		bool CheckCollisionDetection(const CDynamicSphereInstanceVector * c_pAttackingSphereVector, Vector3 * pv3Position);

		// Collision Detection Checking
		virtual bool TestCollisionWithDynamicSphere(const CDynamicSphereInstance & dsi);

		void UpdateAdvancingPointInstance();

		BOOL IsClickableDistanceDestInstance(CActorInstance & rkInstDst, float fDistance);

		bool AvoidObject(const CGraphicObjectInstance& c_rkBGObj);
		bool IsBlockObject(const CGraphicObjectInstance& c_rkBGObj);
		void BlockMovement();
#ifdef ENABLE_MOBS_WITHOUT_COLLISIONS
		BOOL IsIgnoreCollision(CActorInstance& rkTarget);
#endif
		/////////////////////////////////////////////////////////////////////////////////////

	protected:
		BOOL __TestObjectCollision(const CGraphicObjectInstance * c_pObjectInstance);

	public:
#ifdef ENABLE_NO_COLLISION
		bool IsInSafeZone(CActorInstance& ptr);
		bool RaceMustHaveCollision(DWORD race);
#endif
		BOOL TestActorCollision(CActorInstance& rVictim
#ifdef ENABLE_NO_COLLISION
			, bool isMyTarget = false
#endif
#ifdef __BUFFI_SUPPORT__
			, bool isBuffi = false
#endif
		);
		BOOL TestPhysicsBlendingCollision(CActorInstance & rVictim);
// #ifdef ENABLE_SAFEZONE_STOP_COLLISION
		BOOL IsInSafe(CActorInstance & ptr);
// #endif
		BOOL AttackingProcess(CActorInstance & rVictim);

		void PreAttack();
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		// Battle
		// Input
		// ������ �ű� ���ɼ��� �ִ� �ڵ��
		// ��Ʈ�� ������ ���� ������ �÷��̾ �����ϰ� �ܼ��� Showing Type�̱� ������
		// ���� �˻簡 �ʿ� ����.
		void		InputNormalAttackCommand(float fDirRot);	// Process input - Only used by player's character
		bool		InputComboAttackCommand(float fDirRot);	// Process input - Only used by player's character

		// Command
		BOOL		isAttacking();
		BOOL		isNormalAttacking();
		BOOL		isComboAttacking();
		BOOL		IsSplashAttacking();
		BOOL		IsUsingMovingSkill();
		BOOL		IsActEmotion();
		DWORD		GetComboIndex();
		float		GetAttackingElapsedTime();
		void		SetBlendingPosition(const TPixelPosition & c_rPosition, float fBlendingTime = 1.0f);
		void		ResetBlendingPosition();
		void		GetBlendingPosition(TPixelPosition * pPosition);
		float		GetBlendingRemainTime();

		BOOL		NormalAttack(float fDirRot, float fBlendTime = 0.1f);
		BOOL		ComboAttack(DWORD wMotionIndex, float fDirRot, float fBlendTime = 0.1f);

		void		Revive();

		BOOL		IsSleep();
		BOOL		IsParalysis();
		BOOL		IsFaint();
		BOOL		IsResistFallen();
		BOOL		IsWaiting();
		BOOL		IsMoving();
		BOOL		IsDead();
		BOOL		IsStun();
		BOOL		IsAttacked();
		BOOL		IsDamage();
		BOOL		IsKnockDown();
		// Public motion-type helpers (VS_INST spawn/death gates + debug).
		UINT		GetCurMotionType();
		DWORD		GetCurrentMotionKey() { return __GetCurrentMotionKey(); }
		float		GetMotionDurationPublic(DWORD dwMotionKey) { return GetMotionDuration(dwMotionKey); }
		BOOL		IsSpawnMotion() const;
		bool		IsSpawnOrEventMotion() const override { return IsSpawnMotion() ? true : false; }
		BOOL		IsDieMotion();
		void		SetWalkMode();
		void		SetRunMode();
		void		Stun();
		void		Die();
		void		DieEnd();

		void		SetBattleHitEffect(DWORD dwID);
		void		SetBattleAttachEffect(DWORD dwID);

		MOTION_KEY	GetNormalAttackIndex();
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		// Position
		const Vector3&	GetMovementVectorRef();
		const Vector3&	GetPositionVectorRef();
#if defined(ENABLE_WIKI) || defined(INSIDE_RENDER)
		std::vector<CGrannyLODController*>& GetLODController() { return m_LODControllerVector; }
#endif
		void		SetCurPixelPosition(const TPixelPosition& c_rkPPosCur);
		void		NEW_SetAtkPixelPosition(const TPixelPosition& c_rkPPosAtk);
		void		NEW_SetSrcPixelPosition(const TPixelPosition& c_rkPPosSrc);
		void		NEW_SetDstPixelPosition(const TPixelPosition& c_rkPPosDst);
		void		NEW_SetDstPixelPositionZ(float z);

		const		TPixelPosition& NEW_GetAtkPixelPositionRef();
		const		TPixelPosition& NEW_GetCurPixelPositionRef();
		const		TPixelPosition& NEW_GetSrcPixelPositionRef();
		const		TPixelPosition& NEW_GetDstPixelPositionRef();

		const		TPixelPosition& NEW_GetLastPixelPositionRef();

		void		GetPixelPosition(TPixelPosition * pPixelPosition);
		void		SetPixelPosition(const TPixelPosition& c_rPixelPos);

		// Rotation Command
		void		LookAt(float fDirRot);
		void		LookAt(float fx, float fy);
		void		LookAt(CActorInstance * pInstance);
		void		LookWith(CActorInstance * pInstance);
		void		LookAtFromXY(float x, float y, CActorInstance * pDestInstance);


		void		SetReachScale(float fScale);
		void		SetOwner(DWORD dwOwnerVID);

		float		GetRotation();
		float		GetTargetRotation();

		float		GetAdvancingRotation();

		float		GetRotatingTime();
		void		SetRotation(float fRot);
		void		SetXYRotation(float fRotX, float fRotY);
		void		BlendRotation(float fRot, float fBlendTime);
		void		SetAdvancingRotation(float fRot);
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		void		MotionEventProcess();
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		void MotionEventProcess(DWORD dwcurTime, int iIndex, const CRaceMotionData::TMotionEventData* c_pData, DWORD* dwSkillColor = NULL);
#else
		void MotionEventProcess(DWORD dwcurTime, int iIndex, const CRaceMotionData::TMotionEventData* c_pData);
#endif
		void		SoundEventProcess(BOOL bCheckFrequency);
		/////////////////////////////////////////////////////////////////////////////////////

		////
		// Rendering Functions - Temporary Place
		BOOL		IsMovement();

		void		RestoreRenderMode();

		void		BeginDiffuseRender();
		void		EndDiffuseRender();
		void		BeginOpacityRender();
		void		EndOpacityRender();

		void		BeginBlendRender();
		void		EndBlendRender();
		void		SetBlendRenderMode();
		void		SetAlphaValue(float fAlpha);
		float		GetAlphaValue();
		void		BlendAlphaValue(float fDstAlpha, float fDuration);
		// Cancel sticky fade/hide so mount mesh can draw on the same frame as Create/Show.
		void		ForceOpaqueVisible();
		// Only ridden mount + rider during mount/dismount — NOT cull-grace (that
		// kept summon IsMount NPCs visible → second horse beside the ridden one).
		void		SetSuppressMotionHide(BOOL b) { m_bSuppressMotionHide = b ? TRUE : FALSE; }
		BOOL		IsSuppressMotionHide() const { return m_bSuppressMotionHide; }
		void		SetSpecularInfo(BOOL bEnable, int iPart, float fAlpha);
		void		SetSpecularInfoForce(BOOL bEnable, int iPart, float fAlpha);

		void		BeginAddRender();
		void		EndAddRender();
		void		SetAddRenderMode();
		void		SetAddColor(const Color & c_rColor);

		void		BeginModulateRender();
		void		EndModulateRender();
		void		SetModulateRenderMode();

		void		SetRenderMode(int iRenderMode);

		void		RenderTrace();
		void		RenderCollisionData();
		void		RenderToShadowMap();

#ifdef ENABLE_ENTITY_OUTLINE
		void		SetOutlineColor(DWORD dwColor, float fScale);
		void		ClearOutline();
		bool		HasOutline() const { return m_bOutlineEnabled; }
		DWORD		GetOutlineColor() const { return m_dwOutlineColor; }
		float		GetOutlineSpread() const { return m_fOutlineScale; }
#endif

	protected:
		void		__AdjustCollisionMovement(const CGraphicObjectInstance * c_pGraphicObjectInstance);

	public:
		void		AdjustDynamicCollisionMovement(const CActorInstance * c_pActorInstance);

		// Weapon Trace
		void		SetWeaponTraceTexture(const char * szTextureName);
		void		UseTextureWeaponTrace();
		void		UseAlphaWeaponTrace();
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
		void		SetWeaponTraceColor(DWORD dwColor);
		DWORD		GetWeaponTraceColor() const { return m_dwWeaponTraceColor; }
#endif
		void		RenderAllAttachingEffect();
#if defined(ENABLE_WIKI) || defined(INSIDE_RENDER)
		void		RenderAllAttachingEffectWiki();
#endif
		// ETC
		void		UpdateAttribute();
		bool		IntersectDefendingSphere();
		float		GetHeight();
		void		ShowAllAttachingEffect();
		void		HideAllAttachingEffect();
		void		ClearAttachingEffect();

		// Fishing
		bool		CanFishing();
		BOOL		IsFishing();
		void		SetFishingPosition(Vector3 & rv3Position);

	// Flying Methods
		// As a Flying Target
	public:
		virtual Vector3 OnGetFlyTargetPosition();

		void OnShootDamage();

		// As a Shooter
		// NOTE : target and target position are exclusive
	public:
		void ClearFlyTarget();
		bool IsFlyTargetObject();
		void AddFlyTarget(const CFlyTarget & cr_FlyTarget);
		void SetFlyTarget(const CFlyTarget & cr_FlyTarget);
		void LookAtFlyTarget();

		float GetFlyTargetDistance();

		void ClearFlyEventHandler();
		void SetFlyEventHandler(IFlyEventHandler * pHandler);

		// 2004. 07. 07. [levites] - ��ų ����� Ÿ���� �ٲ�� ���� �ذ��� ���� �ڵ�
		bool CanChangeTarget();

	protected:
		IFlyEventHandler * m_pFlyEventHandler;

	public:
		void MountHorse(CActorInstance * pkHorse);
		void BeginMountSeatEase(float fStartZ, float fDuration, bool bAttachEase);
		void ClearMountSeatEase();
		float GetMountSeatEaseZ() const { return m_fMountSeatEaseZ; }
		bool IsMountSeatEaseAttach() const { return m_bMountSeatEaseAttach; }
		void HORSE_MotionProcess(BOOL isPC);
		void MotionProcess(BOOL isPC);
		// Crowd far idle: advance loop without __MotionEventProcess (no Freeze/aniCap).
		void MotionProcessNoEvents();
		void RotationProcess();
		void PhysicsProcess();
		void ComboProcess();
		void TransformProcess();
		void AccumulationMovement();
		void ShakeProcess();
		void TraceProcess();
		void __MotionEventProcess(BOOL isPC);
		void __AccumulationMovement(float fRot);
		BOOL __SplashAttackProcess(CActorInstance & rVictim);
		BOOL __NormalAttackProcess(CActorInstance & rVictim);
		bool __CanInputNormalAttackCommand();

	private:
		void __Shake(DWORD dwDuration);

	protected:
		CFlyTarget m_kFlyTarget;
		CFlyTarget m_kBackupFlyTarget;
		std::deque<CFlyTarget> m_kQue_kFlyTarget;

	protected:
		bool		__IsInSplashTime();

		void		OnUpdate();
		void		OnRender();

		BOOL		isValidAttacking();

		void		ReservingMotionProcess();
		void		CurrentMotionProcess();
		MOTION_KEY	GetRandomMotionKey(MOTION_KEY dwMotionKey);

		float GetLastMotionTime(float fBlendTime); // NOTE : �ڵ����� BlendTime��ŭ�� �մ�� �ð��� ����
		float GetMotionDuration(DWORD dwMotionKey);

		bool InterceptMotion(EMotionPushType iMotionType, WORD wMotion, float fBlendTime = 0.1f, UINT uSkill=0, float fSpeedRatio=1.0f);
		void PushMotion(EMotionPushType iMotionType, DWORD dwMotionKey, float fBlendTime, float fSpeedRatio=1.0f);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	public:
		// Skill color preview: cand modelul e in fereastra de preview (fara tinta reala),
		// efectele "effect to target" (ex: skill 93) se ataseaza pe propriul model.
		void SetSkillPreviewMode(bool bPreview) { m_bSkillPreviewMode = bPreview; }
		bool IsSkillPreviewMode() const { return m_bSkillPreviewMode; }
		void ProcessMotionEventEffectToTargetEvent(const CRaceMotionData::TMotionEventData* c_pData, DWORD* dwSkillColor = NULL);
		void ProcessMotionEventEffectEvent(const CRaceMotionData::TMotionEventData* c_pData, DWORD* dwSkillColor = NULL);
#else
		void ProcessMotionEventEffectToTargetEvent(const CRaceMotionData::TMotionEventData* c_pData);
		void ProcessMotionEventEffectEvent(const CRaceMotionData::TMotionEventData* c_pData);
#endif
		void ProcessMotionEventSpecialAttacking(int iMotionEventIndex, const CRaceMotionData::TMotionEventData * c_pData);
		void ProcessMotionEventSound(const CRaceMotionData::TMotionEventData * c_pData);
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		void ProcessMotionEventFly(const CRaceMotionData::TMotionEventData* c_pData, DWORD* dwSkillColor = NULL);
#else
		void ProcessMotionEventFly(const CRaceMotionData::TMotionEventData* c_pData);
#endif
		void ProcessMotionEventWarp(const CRaceMotionData::TMotionEventData * c_pData);
#ifdef ENABLE_WOLFMAN_CHARACTER
		void ProcessMotionEventUnk11(DWORD dwcurFrame, int iIndex, const CRaceMotionData::TMotionEventData * c_pData);
		void ProcessMotionEventUnk12(DWORD dwcurFrame, int iIndex, const CRaceMotionData::TMotionEventData * c_pData);
#endif

		void AddMovement(float fx, float fy, float fz);

		bool __IsLeftHandWeapon(DWORD type);
		bool __IsRightHandWeapon(DWORD type);
		bool __IsWeaponTrace(DWORD weaponType);

	protected:
		void __InitializeMovement();

	protected:
		void __Initialize();

		void __ClearAttachingEffect();
		// Metin SPAWN/DEAD MSE: independent CreateEffect orphans + Attach INFINITE
		// restack. Track IDs and clear on motion change / Destroy.
		void __ClearStoneMotionEffects();
		void __TrackStoneMotionEffect(DWORD dwEffectIndex);

		float __GetOwnerTime();
		DWORD __GetOwnerVID();
		bool __CanPushDestActor(CActorInstance& rkActorDst);

	protected:
		void __RunNextCombo();
		void __ClearCombo();
		void __OnEndCombo();

		void __ProcessDataAttackSuccess(const NRaceData::TAttackData & c_rAttackData, CActorInstance & rVictim, const Vector3 & c_rv3Position, UINT uiSkill = 0, BOOL isSendPacket = TRUE);
		void __ProcessMotionEventAttackSuccess(DWORD dwMotionKey, BYTE byEventIndex, CActorInstance & rVictim);
		void __ProcessMotionAttackSuccess(DWORD dwMotionKey, CActorInstance & rVictim);

#ifdef __ENABLE_SHAMAN_ATTACK_FIX__
        float __GetInvisibleTimeAdjust(const UINT uiSkill, const NRaceData::TAttackData& c_rAttackData);
#endif
		void __HitStone(CActorInstance& rVictim);
		void __HitGood(CActorInstance& rVictim);
		void __HitGreate(CActorInstance& rVictim);

		void __PushDirect(CActorInstance & rVictim);
		void __PushCircle(CActorInstance & rVictim);
		bool __isInvisible();
		void __SetFallingDirection(float fx, float fy);

	protected:
		struct SSetMotionData
		{
			MOTION_KEY	dwMotKey;
			float		fSpeedRatio;
			float		fBlendTime;
			int			iLoopCount;
			UINT		uSkill;

			SSetMotionData()
			{
				iLoopCount=0;
				dwMotKey=0;
				fSpeedRatio=1.0f;
				fBlendTime=0.0f;
				uSkill=0;
			}
		};

	protected:
		float		__GetAttackSpeed();
		DWORD		__SetMotion(const SSetMotionData& c_rkSetMotData, DWORD dwRandMotKey=0); // ��� ������ ����
		void		__ClearMotion();

		bool		__BindMotionData(DWORD dwMotionKey);	// ��� �����͸� ���ε�
		void		__ClearHittedActorInstanceMap();		// ������ ���� �ν��Ͻ� ���� �����

		UINT		__GetMotionType() const;		// ��� Ÿ�� ���

		bool		__IsNeedFlyTargetMotion();	// FlyTarget �� �ʿ��� ����ΰ�?
		bool		__HasMotionFlyEvent();		// ���𰡸� ��°�?
		bool		__IsWaitMotion();			// ��� ��� �ΰ�?
		bool		__IsMoveMotion();			// �̵� ��� �ΰ�?
		bool		__IsAttackMotion();			// ���� ��� �ΰ�?
		bool		__IsComboAttackMotion();	// �޺� ���� ��� �ΰ�?
		bool		__IsDamageMotion();			// ������ ����ΰ�?
		bool		__IsKnockDownMotion();		// �˴ٿ� ����ΰ�?
		bool		__IsDieMotion();			// ��� ��� �ΰ�?
		bool		__IsStandUpMotion();		// �Ͼ�� ����ΰ�?
		bool		__IsMountingHorse();

		bool		__CanAttack();				// ���� �Ҽ� �ִ°�?
		bool		__CanNextComboAttack();		// ���� �޺� ������ �����Ѱ�?

		bool		__IsComboAttacking();	// �޺� �������ΰ�?
		void		__CancelComboAttack();	// �޺� ���� ���

		WORD		__GetCurrentMotionIndex();
		DWORD		__GetCurrentMotionKey();

		int			__GetLoopCount();
		WORD		__GetCurrentComboType();

		void		__ShowEvent();
		void		__HideEvent();
		BOOL		__IsHiding();
		BOOL		__IsMovingSkill(WORD wSkillNumber);

		float		__GetReachScale();

		void		__CreateAttributeInstance(CAttributeData * pData);

		bool		__IsFlyTargetPC();
		bool		__IsSameFlyTarget(CActorInstance * pInstance);
		Vector3	__GetFlyTargetPosition();

	protected:
		void		__DestroyWeaponTrace();	// ���� �ܻ��� �����Ѵ�
		void		__ShowWeaponTrace();	// ���� �ܻ��� ���δ�
		void		__HideWeaponTrace();	// ���� �ܻ��� �����

	protected:
		// collision data
		void			OnUpdateCollisionData(const CStaticCollisionDataVector * pscdVector);
		void			OnUpdateHeighInstance(CAttributeInstance * pAttributeInstance);
		bool			OnGetObjectHeight(float fX, float fY, float * pfHeight);
	public:
		// Matches OnGetObjectHeight: only TYPE_BUILDING actors return a height.
		bool			IsHeightProvider() const override { return TYPE_BUILDING == GetActorType(); }
	protected:

	protected:
		/////////////////////////////////////////////////////////////////////////////////////
		// Motion Queueing System
		TMotionDeque					m_MotionDeque;
		SCurrentMotionNode				m_kCurMotNode;
		WORD							m_wcurMotionMode;
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		// For Collision Detection
		TCollisionPointInstanceList		m_BodyPointInstanceList;
		TCollisionPointInstanceList		m_DefendingPointInstanceList;
		SSplashArea						m_kSplashArea; // TODO : ������ ���� ������ �ؾ��Ѵ� - [levites]
		CAttributeInstance *			m_pAttributeInstance;
		/////////////////////////////////////////////////////////////////////////////////////

		/////////////////////////////////////////////////////////////////////////////////////
		// For Battle System
		std::vector<CWeaponTrace*>	m_WeaponTraceVector;
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
		DWORD						m_dwWeaponTraceColor;
#endif
		CPhysicsObject				m_PhysicsObject;

		DWORD						m_dwcurComboIndex;

		DWORD						m_eActorType;

		DWORD						m_eRace;
		DWORD						m_eShape;
		DWORD						m_eHair;
		BOOL						m_isPreInput;
		BOOL						m_isNextPreInput;
		DWORD						m_dwcurComboBackMotionIndex;

		WORD						m_wcurComboType;

		float						m_fAtkDirRot;

		CRaceData*					m_pkCurRaceData;
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
		CRaceData*					m_pkCurRaceDataStoneShapeEvent;
#endif
		CRaceMotionData*			m_pkCurRaceMotionData;

		// Defender
		float						m_fInvisibleTime;
		BOOL						m_isHiding;
		BOOL						m_bSuppressMotionHide;

		// TODO : State�� ���� ��ų �� �ִ��� ������ ����
		BOOL						m_isResistFallen;
		BOOL						m_isSleep;
		BOOL						m_isFaint;
		BOOL						m_isParalysis;
		BOOL						m_isStun;
		BOOL						m_isRealDead;
		BOOL						m_isWalking;
		BOOL						m_isMain;

#ifdef ENABLE_FLY_MOUNT
	public:
		void						SetFlyingMode(BOOL b)		{ m_isFlying = b; }
		BOOL						IsFlyingMode() const		{ return m_isFlying; }
		void						SetFlyingHeight(float f)	{ m_fFlyingHeight = f; }
		float						GetFlyingHeight() const		{ return m_fFlyingHeight; }
		void						SetCurrentHeight(float f)	{ m_fCurrentHeight = f; }
		float						GetCurrentHeight() const	{ return m_fCurrentHeight; }
		void						SetFlyLower(BOOL b)			{ m_isFlyLower = b; }
		BOOL						IsFlyLower() const			{ return m_isFlyLower; }
	protected:
		BOOL						m_isFlying;
		float						m_fFlyingHeight;
		float						m_fCurrentHeight;
		BOOL						m_isFlyLower;
	protected:
#endif

		// Effect
		DWORD						m_dwBattleHitEffectID;
		DWORD						m_dwBattleAttachEffectID;
		DWORD						m_dwAttachingUpdateIntervalMs;
		DWORD						m_dwLastAttachingUpdateMsec;
		/////////////////////////////////////////////////////////////////////////////////////

		// Fishing
		Vector3					m_v3FishingPosition;
		int							m_iFishingEffectID;

		// Position
		float						m_x;
		float						m_y;
		float						m_z;
		Vector3					m_v3Pos;
		Vector3					m_v3Movement;
		BOOL						m_bNeedUpdateCollision;

		DWORD						m_dwShakeTime;

		float						m_fReachScale;
		float						m_fMovSpd;
		float						m_fAtkSpd;

		// Rotation
		float						m_fcurRotation;
		float						m_rotBegin;
		float						m_rotEnd;
		float						m_rotEndTime;
		float						m_rotBeginTime;
		float						m_rotBlendTime;
		float						m_fAdvancingRotation;
		float						m_rotX;
		float						m_rotY;

		float m_fOwnerBaseTime;

		// Rendering
		int							m_iRenderMode;
		Color					m_AddColor;
		float						m_fAlphaValue;

		// Part
		DWORD						m_adwPartItemID[CRaceData::PART_MAX_NUM];

		// Attached Effect
		std::list<TAttachingEffect> m_AttachingEffectList;
		bool m_bCrowdLodFxHidden;
		bool						m_bEffectInitialized;
		// Stone SPAWN/DEAD motion FX ownership (fire loop + orphan dust).
		DWORD						m_dwStoneMotEvtKey;
		// Last keyframe whose motion events were processed. dwcurFrame is a 60 Hz
		// frame index; at 200+ FPS the same index is seen on several render frames,
		// so an event on that frame fired 3-5x per loop (Flame Ghost body fire:
		// stacked additive copies = white blob + streaks behind moving mobs).
		DWORD						m_dwMotEvtLastFrame = 0xFFFFFFFFu;
		DWORD						m_dwMotEvtLastKey = 0xFFFFFFFFu;
		const void*					m_pMotEvtLastData = nullptr;
		uint64_t					m_uStoneMotEvtFiredMask;
		std::vector<DWORD>			m_vecStoneMotionEftIDs;

		// material color
		DWORD						m_dwMtrlColor;
		DWORD						m_dwMtrlAlpha;

#ifdef ENABLE_ENTITY_OUTLINE
		bool						m_bOutlineEnabled;
		DWORD						m_dwOutlineColor;
		float						m_fOutlineScale;
#endif

		TPixelPosition				m_kPPosCur;
		TPixelPosition				m_kPPosSrc;
		TPixelPosition				m_kPPosDst;
		TPixelPosition				m_kPPosAtk;

		TPixelPosition				m_kPPosLast;

		THitDataMap					m_HitDataMap;

		CActorInstance *			m_pkHorse;
		// Soft seat height on mount/dismount (avoids fly-up / fall snap).
		float						m_fMountSeatEaseZ;
		float						m_fMountSeatEaseStartZ;
		float						m_fMountSeatEaseElapsed;
		float						m_fMountSeatEaseDuration;
		bool						m_bMountSeatEaseAttach;
#ifdef AET2_FIX_MEMORY_SPEEDTREE
		AthTreeWrapperPtr			m_pkTree;
#else
		CAthTreeWrapper *			m_pkTree;
#endif


	protected:
		DWORD m_dwSelfVID;
		DWORD m_dwOwnerVID;


	protected:
		void __InitializeStateData();
		void __InitializeMotionData();
		void __InitializeRotationData();
		void __InitializePositionData();

	public: // InstanceBase ������ �ӽ÷� public
		IEventHandler* __GetEventHandlerPtr();
		IEventHandler& __GetEventHandlerRef();

		void	__OnSyncing();
		void	__OnWaiting();
		void	__OnMoving();
		void	__OnMove();
		void	__OnStop();
		void	__OnWarp();
		void	__OnClearAffects();
		void	__OnSetAffect(UINT uAffect);
		void	__OnResetAffect(UINT uAffect);
		void	__OnAttack(WORD wMotionIndex);
		void	__OnUseSkill(UINT uMotSkill, UINT uLoopCount, bool isMoving);

	protected:
		void	__OnHit(UINT uSkill, CActorInstance& rkInstVictm, BOOL isSendPacket);

	// Attack Sync Tracking System
	public:
		void ClientAttack(DWORD dwVID);
		void ServerAttack(DWORD dwVID);
		bool ProcessingClientAttack(DWORD dwVID);
		bool ServerAttackCameFirst(DWORD dwVID);

	protected:
		std::map<DWORD, int> m_mapAttackSync;

	public:
		void EnableSkipCollision();
		void DisableSkipCollision();
		bool CanSkipCollision();

	protected:
		void __InitializeCollisionData();

		bool m_canSkipCollision;

	protected:
		struct SBlendAlpha
		{
			float m_fBaseTime;
			float m_fBaseAlpha;
			float m_fDuration;
			float m_fDstAlpha;

			DWORD m_iOldRenderMode;
			bool m_isBlending;
		} m_kBlendAlpha;

		void __BlendAlpha_Initialize();
		void __BlendAlpha_Apply(float fDstAlpha, float fDuration);
		void __BlendAlpha_Update();
		void __BlendAlpha_UpdateFadeIn();
		void __BlendAlpha_UpdateFadeOut();
		void __BlendAlpha_UpdateComplete();
		float __BlendAlpha_GetElapsedTime();

		void __Push(int x, int y);

	public:
		void TEMP_Push(int x, int y);
		bool __IsSyncing();

		void __CreateTree(const char * c_szFileName);
		void __DestroyTree();
		void __SetTreePosition(float fx, float fy, float fz);

#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	public:
		void ResetRaceDataStoneShapeEvent();
		bool SetRaceDataStoneShapeEvent(DWORD dwRace);
#endif

	protected:
		IEventHandler* m_pkEventHandler;

	protected:
		static bool ms_isDirLine;

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		bool m_bSkillPreviewMode = false;
#endif

#ifdef ENABLE_GRAPHIC_ON_OFF
	protected:
		bool m_bRenderStatus;
		bool m_bEffectStatus;
	public:
		bool	GetRenderStatus() { return m_bRenderStatus; }
		void	SetRenderStatus(bool bStatus) { m_bRenderStatus = bStatus; }

		bool	GetEffectStatus() { return m_bEffectStatus; }
		void	SetEffectStatus(bool bStatus) { m_bEffectStatus = bStatus; }

		void	ShowAllAttachingEffectEx();
		void	HideAllAttachingEffectEx();
#endif


public:
	bool	IsBoss(){return (m_bRankIndex>=4 ? true : false);}
	BYTE	GetRank(){return m_bRankIndex;}
	void	SetRank(BYTE bNewRank) {m_bRankIndex=bNewRank;}
protected:
	BYTE	m_bRankIndex;

#ifdef ENABLE_OBJ_SCALLING
	// Per-part scale and position (for sash, etc.) - does NOT affect main character
	Vector3 m_v3PartScale[CRaceData::PART_MAX_NUM];
	Vector3 m_v3PartPosition[CRaceData::PART_MAX_NUM];
	bool m_bHasPartScale[CRaceData::PART_MAX_NUM];
	bool m_bHasPartPosition[CRaceData::PART_MAX_NUM];
#endif
};
