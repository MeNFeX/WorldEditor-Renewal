#include "StdAfx.h"

#ifdef AET2_CUSTOM_VEGETATION

#include "VegetationGrass.h"
#include "VegetationManager.h"

bool CVegetationGrass::s_bEnabled = true;
float CVegetationGrass::s_densityMul = 1.0f;
float CVegetationGrass::s_radiusMul = 1.0f;

void CVegetationGrass::OnRenderBegin()
{
	if (CVegetationManager::InstancePtr())
		CVegetationManager::Instance().NotifyGrassRenderBegin();
}

void CVegetationGrass::OnRenderEnd()
{
	if (CVegetationManager::InstancePtr())
		CVegetationManager::Instance().NotifyGrassRenderEnd();
}

void CVegetationGrass::SetEnabled(bool enabled)
{
	s_bEnabled = enabled;
	if (CVegetationManager::InstancePtr())
		CVegetationManager::Instance().SetGrassEnabled(enabled);
}

bool CVegetationGrass::IsEnabled()
{
	return s_bEnabled;
}

void CVegetationGrass::ApplyBiomeGrassHints(float densityMul, float radiusMul)
{
	s_densityMul = densityMul;
	s_radiusMul = radiusMul;
}

#endif
