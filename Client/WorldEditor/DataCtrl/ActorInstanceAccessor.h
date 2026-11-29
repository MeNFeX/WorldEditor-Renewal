#pragma once

#include "../../GameLib/ActorInstance.h"

class CActorInstanceAccessor : public CActorInstance
{
	public:
		CActorInstanceAccessor();
		virtual ~CActorInstanceAccessor();

		void ClearModel();
		void ClearMotion();
		void ClearAttachingEffect();

		BOOL IsModelThing();
		BOOL IsMotionThing();

		BOOL SetAccessorModel (CGraphicThing * pThing);
		BOOL SetAccessorMotion (CGraphicThing * pThing);

		void SetMotion();
		void SetMotionData (CRaceMotionData * pMotionData);
		float GetMotionDuration();

		DWORD GetBoneCount();
		void SetLocalTime (float fLocalTime);
		BOOL GetBoneName (DWORD dwIndex, std::string * pstrBoneName);

		BOOL GetBoneMatrix (DWORD dwBoneIndex, D3DXMATRIX** ppMatrix);
		BOOL GetBoneIndexByName (const char* c_szBoneName, int* pBoneIndex) const;

		void ClearAttachingObject();
		void AttachObject (const char* c_szFileName, const char* c_szBoneName, BOOL bWing = FALSE);
		void SetWingScale (float fX, float fY, float fZ);
		void ClearAttachingHair();
		void AttachHair (const char* c_szFileName, int iSlot);
		void UpdateAttachingObject();
		void PlayModelAnimation(BOOL bPlay);
		BOOL IsGr2AnimationPlaying() const;
		BOOL IsBodyGr2AnimationPlaying() const;
		void RenderAttachingObject();
		void SetAttachingSpecular (BOOL bEnable, float fPower);
		static BYTE SpecularSphereMapIndex (const char * c_szFileName);

	protected:
		CGraphicThing* m_pModelThing;
		CGraphicThing* m_pMotionThing;
		BOOL m_bGr2AnimPlaying;
		BOOL m_bBodyGr2Anim;

		struct SAttachingModelInstance
		{
			std::string strBoneName;
			CGraphicThing* pThing;
			CGrannyModelInstance* pModelInstance;
			BOOL bWing;
		};
		float m_fWingScaleX;
		float m_fWingScaleY;
		float m_fWingScaleZ;
		std::list<SAttachingModelInstance> m_AttachingObjectList;
};