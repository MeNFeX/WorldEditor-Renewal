#pragma once

class ISceneObserver
{
	public:
		ISceneObserver() {}
		virtual ~ISceneObserver() {}

		virtual void SetLocalTime (float fDuration, float fLocalTime) = 0;
		virtual void Play (bool isLoop) = 0;
		virtual void Stop() = 0;
};

class CSceneObject : public CSceneBase
{
		friend class CSceneEffect;
	public:
		CSceneObject();
		~CSceneObject();

		void Initialize();
		void SetObjectData (CObjectData * pObjectData);

		float GetLocalTime();
		void SetLocalTime (float fTime);
		void SetLocalPercentTime (float fPercentage);
		void Refresh();
		void SetModelSpecular (BOOL bEnable, int iPower);
		void SetPlayGr2Animation (BOOL bPlay);
		void SetSashScale (int iRace, int iX, int iY, int iZ);
		void SetSashScaleRace (int iRace);
		int GetSashScaleRace() const;
		void GetSashScale (int iRace, int * piX, int * piY, int * piZ) const;
		void ApplyModelSpecular();
		void SetColorGrade (float fBrightness, float fSaturation, float fContrast, float fHue, float fVibrance, float fSharpness);

		void SetShowGuides (BOOL bShow);
		void ToggleGuides();
		BOOL IsShowGuides() const;
		void SetBackgroundColor (float fRed, float fGreen, float fBlue);
		void ResetBackgroundColor();
		COLORREF GetBackgroundColor() const;
		void BuildAttachingData();
		void RefreshAttachingData();
		void FitCamera();
		void SetMotionSpeed (float fSpeed);

		bool isPlay();
		void Play (bool isLoop = false);
		void Stop();
		void RegisterObserver (ISceneObserver * pObserver);

		int GetLoopCount();
		void SetLoopCount (int iLoopCount);

		BOOL isModelData();
		BOOL isMotionData();
		float GetMotionDuration();

		DWORD GetBoneCount();
		BOOL GetBoneName (DWORD dwIndex, std::string * pstrBoneName);
		BOOL GetBoneIndex (const char* c_szBoneName, DWORD * pdwIndex);
		void SetCurrentHitDataIndex (DWORD dwIndex);

		void ShowMainCharacter (BOOL bFlag);
		void ShowCollisionData (BOOL bFlag);

		void SelectData (NRaceData::TAttachingData * pAttachingData);

		void BuildTimeHitPosition (NRaceData::TMotionAttackData * pMotionAttackData);

		void UpdateActorInstanceMotion();

		bool SaveTransparentScreenshot (const char* c_szFileName, int iCropLeft, int iCropTop, int iCropRight, int iCropBottom);

		BOOL SaveAttrFile (const char* c_szFileName);

	protected:
		void ClearModelThing();
		void ClearMotionThing();
		BOOL SetModelThing (CGraphicThing * pThing);
		BOOL SetMotionThing (CGraphicThing * pThing);

		void RenderCollisionData();
		void RenderCollisionData (CActorInstanceAccessor * pInstance, const NRaceData::TAttachingData * c_pAttachingData);
		void __RenderHitData();
		void __RenderSplash();

	protected:
		void OnUpdate();
		void OnRender (BOOL bClear);
		void OnRenderUI (float fx, float fy);

		void OnKeyDown (int iChar);
		void OnKeyUp (int iChar);
		void OnMouseMove (long x, long y);
		void OnLButtonDown (UINT nFlags, CPoint point);
		void OnLButtonUp();
		void OnRButtonDown();
		void OnRButtonUp();
		BOOL OnMouseWheel (short zDelat);
		void OnMovePosition (float fx, float fy);

		//void RenderPivots();
		//void ProcessMotionEvent(float fElapsedTime);
		//void CreateEffectInstance(DWORD dwID, const D3DXVECTOR3 & c_rv3Position, const char * c_szBoneName);

		void AddAttachingEffect (const NRaceData::TAttachingData * c_pAttachingData);
		void AddAttachingObject (const NRaceData::TAttachingData * c_pAttachingData);

		void SendLocalTimeToObserver (float fDuration, float fLocalTime);
		void SendPlayToObserver();
		void SendStopToObserver();

	protected:
		typedef std::list<ISceneObserver*> TSceneObserverList;
		typedef std::list<ISceneObserver*>::iterator TSceneObserverIterator;

		TSceneObserverList m_SceneObserverList;

	protected:
		typedef struct SEffectManager
		{
			DWORD dwIndex;
			DWORD dwBoneIndex;
		} TEffectManager;

		typedef struct SAttachingEffect
		{
			DWORD dwIndex;
			DWORD dwBoneIndex;

			D3DXMATRIX mat;

			const NRaceData::TAttachingData* c_pAttachingData;
		} TAttachingEffect;

		typedef struct SAttachingObject
		{
			CModelInstanceAccessor* pModelInstanceAccessor;
			CItemData* pItemData;

			const NRaceData::TAttachingData* c_pAttachingData;
		} TAttachingObject;

	protected:
		void RenderEffectPosition();
		float m_fLocalTime;
		float m_fDuration;
		float m_fMotionStartTime;
		float m_fMotionSpeed;
		bool m_isPlay;
		bool m_isLoop;
		int m_icurLoopCount;

		D3DXCOLOR m_ClearColor;

		NRaceData::TAttachingData* m_pSelectedAttachingData;
		bool m_bMoveSelectedData;
		POINT m_poMoveSelectedData;
		bool m_bMoveZSelectedData;
		POINT m_poMoveZSelectedData;

		// Hit Data
		DWORD m_dwcurHitDataIndex;

		// Data
		CObjectData* m_pObjectData;

		// Instance
		CActorInstanceAccessor m_ActorInstanceAccessor;

		BOOL m_isShowingMainCharacter;
		BOOL m_isShowingCollisionData;
		BOOL m_bModelSpecular;
		BOOL m_bPlayGr2Animation;
		int m_iSashScaleRace;
		int m_aiSashScale[9][3];
		int m_iModelSpecularPower;
		float m_fColorBrightness;
		float m_fColorSaturation;
		float m_fColorContrast;
		float m_fColorHue;
		float m_fColorVibrance;
		float m_fColorSharpness;
		BOOL m_bShowGuides;

		bool HasColorGrade() const;
		void RenderModelsAndEffects();
		void RenderUngradedOverlays();
		void WriteCoverageAlpha (UINT uWidth, UINT uHeight);
		bool PresentColorGrade (UINT uWidth, UINT uHeight);

		// flying
		D3DXVECTOR3 m_v3Target;

		int m_iGrippedDirection;

		D3DXVECTOR3 m_vecGrippedPosition;
		D3DXVECTOR3 m_vecGrippedValue;
};