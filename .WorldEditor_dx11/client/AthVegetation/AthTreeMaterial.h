#pragma once

#include "StdAfx.h"
#include "../eterLib/GrpLightType.h"

///////////////////////////////////////////////////////////////////////
// class CAthTreeMaterial — DX11 (TMaterial / Color, no D3D9)

class CAthTreeMaterial
{
public:
	CAthTreeMaterial()
	{
		m_cMaterial.Ambient.r = m_cMaterial.Diffuse.r = m_cMaterial.Specular.r = m_cMaterial.Emissive.r = 1.0f;
		m_cMaterial.Ambient.g = m_cMaterial.Diffuse.g = m_cMaterial.Specular.g = m_cMaterial.Emissive.g = 1.0f;
		m_cMaterial.Ambient.b = m_cMaterial.Diffuse.b = m_cMaterial.Specular.b = m_cMaterial.Emissive.b = 1.0f;
		m_cMaterial.Ambient.a = m_cMaterial.Diffuse.a = m_cMaterial.Specular.a = m_cMaterial.Emissive.a = 1.0f;
		m_cMaterial.Power = 5.0f;
	}

	void Set(const float* pMaterialArray)
	{
		m_cMaterial.Diffuse.r = pMaterialArray[0];
		m_cMaterial.Diffuse.g = pMaterialArray[1];
		m_cMaterial.Diffuse.b = pMaterialArray[2];
		m_cMaterial.Diffuse.a = 1.0f;

		m_cMaterial.Ambient.r = pMaterialArray[3];
		m_cMaterial.Ambient.g = pMaterialArray[4];
		m_cMaterial.Ambient.b = pMaterialArray[5];
		m_cMaterial.Ambient.a = 1.0f;

		m_cMaterial.Specular.r = pMaterialArray[6];
		m_cMaterial.Specular.g = pMaterialArray[7];
		m_cMaterial.Specular.b = pMaterialArray[8];
		m_cMaterial.Specular.a = 1.0f;

		m_cMaterial.Emissive.r = pMaterialArray[9];
		m_cMaterial.Emissive.g = pMaterialArray[10];
		m_cMaterial.Emissive.b = pMaterialArray[11];
		m_cMaterial.Emissive.a = 1.0f;

		m_cMaterial.Power = pMaterialArray[12];
	}

	TMaterial* Get()
	{
		return &m_cMaterial;
	}

	const TMaterial* Get() const
	{
		return &m_cMaterial;
	}

private:
	TMaterial m_cMaterial;
};
