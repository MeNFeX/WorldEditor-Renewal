#include "StdAfx.h"
#include "ParticleProperty.h"
#include "../eterlib/ResourceManager.h"
#include "../UserInterface/Locale_inc.h"

void CParticleProperty::InsertTexture(const char * c_szFileName)
{
	CGraphicImage * pImage = (CGraphicImage *)CResourceManager::Instance().GetResourcePointer(c_szFileName);

	m_ImageVector.push_back(pImage);
#ifdef WORLD_EDITOR
	m_TextureNameVector.push_back(c_szFileName);
#endif
}

#ifdef __SCALE_DAMAGE__
bool CParticleProperty::SetTexture(const char* c_szFileName, float xScale, float yScale)
#else
bool CParticleProperty::SetTexture(const char* c_szFileName)
#endif
{
	if (m_ImageVector.size() > 1)
	{
		assert(false);
		return false;
	}
	m_ImageVector.clear();
#ifdef WORLD_EDITOR
	m_TextureNameVector.clear();
#endif
	m_ImageVectorScale.clear();
	m_ImageVectorScale.emplace_back(xScale, yScale);
	InsertTexture(c_szFileName);
	return true;
}

#ifdef __SCALE_DAMAGE__
void CParticleProperty::SetImageScale(float xScale, float yScale)
{
	if (m_ImageVectorScale.empty())
		m_ImageVectorScale.emplace_back(xScale, yScale);
	else
	{
		m_ImageVectorScale[0].first = xScale;
		m_ImageVectorScale[0].second = yScale;
	}
}
#endif

void CParticleProperty::Clear()
{
	m_byRotationType = 0;
	m_fRotationSpeed = 0.0f;
	m_wRotationRandomStartingBegin = 0;
	m_wRotationRandomStartingEnd = 0;

	m_bAttachFlag = FALSE;
	m_bStretchFlag = FALSE;
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
	m_bEnableFrustum = FALSE;
#else
	m_bEnableFrustum = TRUE;
#endif

	m_bySrcBlendType = BLEND_SRCALPHA;
	m_byDestBlendType = BLEND_ONE;
	m_byColorOperationType = D3DTOP_MODULATE;
	m_byBlendOp = BLENDOP_ADD;

	m_byBillboardType = BILLBOARD_TYPE_NONE;

	m_byTexAniType = TEXTURE_ANIMATION_TYPE_NONE;
	m_fTexAniDelay = 0.05f;
	m_bTexAniRandomStartFrameFlag = FALSE;

	//m_fGravity = 0.0f;
	//m_fAirResistance = 0.0f;

	m_TimeEventGravity.clear();
	m_TimeEventAirResistance.clear();

	m_TimeEventScaleX.clear();
	m_TimeEventScaleY.clear();
	//m_TimeEventScaleXY.clear();
#ifdef WORLD_EDITOR
	m_TimeEventColorRed.clear();
	m_TimeEventColorGreen.clear();
	m_TimeEventColorBlue.clear();
	m_TimeEventAlpha.clear();
	m_TextureNameVector.clear();
#else
	m_TimeEventColor.clear();
#endif
	m_TimeEventRotation.clear();

	m_ImageVector.clear();
	m_ImageVectorScale.clear();
}

CParticleProperty::CParticleProperty()
{
}
CParticleProperty::~CParticleProperty()
{
}

CParticleProperty & CParticleProperty::operator = ( const CParticleProperty& c_ParticleProperty )
{
	m_byTexAniType = c_ParticleProperty.m_byTexAniType;
	m_fTexAniDelay = c_ParticleProperty.m_fTexAniDelay;
	m_bTexAniRandomStartFrameFlag = c_ParticleProperty.m_bTexAniRandomStartFrameFlag;

	m_bySrcBlendType = c_ParticleProperty.m_bySrcBlendType;
	m_byDestBlendType = c_ParticleProperty.m_byDestBlendType;
	m_byColorOperationType = c_ParticleProperty.m_byColorOperationType;
	m_byBlendOp = c_ParticleProperty.m_byBlendOp;

	m_byBillboardType = c_ParticleProperty.m_byBillboardType;

	m_byRotationType = c_ParticleProperty.m_byRotationType;
	m_fRotationSpeed = c_ParticleProperty.m_fRotationSpeed;
	m_wRotationRandomStartingBegin = c_ParticleProperty.m_wRotationRandomStartingBegin;
	m_wRotationRandomStartingEnd = c_ParticleProperty.m_wRotationRandomStartingEnd;

	m_bAttachFlag = c_ParticleProperty.m_bAttachFlag;
	m_bStretchFlag = c_ParticleProperty.m_bStretchFlag;
	m_bEnableFrustum = c_ParticleProperty.m_bEnableFrustum;

	m_TimeEventGravity = c_ParticleProperty.m_TimeEventGravity;
	m_TimeEventAirResistance = c_ParticleProperty.m_TimeEventAirResistance;

	m_TimeEventScaleX = c_ParticleProperty.m_TimeEventScaleX;
	m_TimeEventScaleY = c_ParticleProperty.m_TimeEventScaleY;

#ifdef WORLD_EDITOR
	m_TimeEventColorRed = c_ParticleProperty.m_TimeEventColorRed;
	m_TimeEventColorGreen = c_ParticleProperty.m_TimeEventColorGreen;
	m_TimeEventColorBlue = c_ParticleProperty.m_TimeEventColorBlue;
	m_TimeEventAlpha = c_ParticleProperty.m_TimeEventAlpha;

	m_TextureNameVector = c_ParticleProperty.m_TextureNameVector;
#else
	m_TimeEventColor = c_ParticleProperty.m_TimeEventColor;
#endif
	m_TimeEventRotation = c_ParticleProperty.m_TimeEventRotation;

	m_ImageVector = c_ParticleProperty.m_ImageVector;
	m_ImageVectorScale = c_ParticleProperty.m_ImageVectorScale;


	return *this;
}