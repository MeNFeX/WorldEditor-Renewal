#pragma once

#include <vector>
#include "../eterlib/GrpImageInstance.h"

#include "Type.h"

class CParticleProperty
{
	friend class CParticleSystemData;
	friend class CParticleSystemInstance;
	public:
		enum
		{
			ROTATION_TYPE_NONE,
			ROTATION_TYPE_TIME_EVENT,
			ROTATION_TYPE_CW,
			ROTATION_TYPE_CCW,
			ROTATION_TYPE_RANDOM_DIRECTION,
		};

		enum
		{
			TEXTURE_ANIMATION_TYPE_NONE,
			TEXTURE_ANIMATION_TYPE_CW,
			TEXTURE_ANIMATION_TYPE_CCW,
			TEXTURE_ANIMATION_TYPE_RANDOM_FRAME,
			TEXTURE_ANIMATION_TYPE_RANDOM_DIRECTION,
		};

	public:
		CParticleProperty();
		virtual ~CParticleProperty();

		void Clear();

		void InsertTexture(const char * c_szFileName);
#ifdef __SCALE_DAMAGE__
		bool SetTexture(const char* c_szFileName, float xScale = 1.0, float yScale = 1.0);
		void SetImageScale(float xScale, float yScale);
#else
		bool SetTexture(const char* c_szFileName);
#endif
		__forceinline BYTE GetTextureAnimationType()
		{
			return m_byTexAniType;
		}

		__forceinline DWORD GetTextureAnimationFrameCount()
		{
			return m_ImageVector.size();
		}

		__forceinline float GetTextureAnimationFrameDelay()
		{
			return m_fTexAniDelay;
		}


		BYTE m_byTexAniType;
		float m_fTexAniDelay;
		BOOL m_bTexAniRandomStartFrameFlag;

		BYTE m_bySrcBlendType;
		BYTE m_byDestBlendType;
		BYTE m_byColorOperationType;
		BYTE m_byBlendOp; // D3DBLENDOP (default ADD, REVSUBTRACT for dark skill colors)
		BYTE m_byBillboardType;

		BYTE m_byRotationType;
		float m_fRotationSpeed;
		WORD m_wRotationRandomStartingBegin;
		WORD m_wRotationRandomStartingEnd;

		BOOL m_bAttachFlag;
		BOOL m_bStretchFlag;
		BOOL m_bEnableFrustum;

		TTimeEventTableFloat m_TimeEventGravity;
		TTimeEventTableFloat m_TimeEventAirResistance;

		TTimeEventTableFloat m_TimeEventScaleX;
		TTimeEventTableFloat m_TimeEventScaleY;
#ifdef WORLD_EDITOR
		TTimeEventTableFloat m_TimeEventColorRed;
		TTimeEventTableFloat m_TimeEventColorGreen;
		TTimeEventTableFloat m_TimeEventColorBlue;
		TTimeEventTableFloat m_TimeEventAlpha;

		std::vector<std::string> m_TextureNameVector;
#else
		TTimeEventTableColor m_TimeEventColor;
#endif
		TTimeEventTableFloat m_TimeEventRotation;

		std::vector<CGraphicImage*> m_ImageVector;

		std::vector<std::pair<float, float>> m_ImageVectorScale;

		CParticleProperty & operator = ( const CParticleProperty& c_ParticleProperty );

		// pre-transformed variables
		Vector3 m_v3ZAxis;
};
