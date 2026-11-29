#include "StdAfx.h"
#include "GrannyState.h"
#include "../eterlib/StateManager.h"
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
#include "../SphereLib/frustum.h"
#endif

GrannyState::GrannyState()
	: m_outputVertexType(GrannyPNT332VertexType)
	, m_passIndex(MODEL_SHADER_PASS_DIFFUSE)
	, m_bStandaloneCharacterRender(false)
	, m_bIntroPhaseCharacterRender(false)
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	, m_savedGraphicsLevel(0)
#endif
{
}

GrannyState::~GrannyState()
{
	for (std::map<granny_data_type_definition*, granny_mesh_deformer*>::iterator it = m_meshDeformers.begin();
		it != m_meshDeformers.end(); ++it)
	{
		GrannyFreeMeshDeformer(it->second);
	}
	m_meshDeformers.clear();
}

void GrannyState::SetPassIndex(uint8_t passIndex)
{
	m_passIndex = passIndex;
}

void GrannyState::PrepareForStandaloneCharacterRender()
{
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	// Do NOT mutate Frustum::graphicsLevel — that gate controls world terrain/water/object
	// shaders. Standalone/intro/RT preview uses m_bStandaloneCharacterRender only.
	Frustum::Instance().bClassicObjectsShadowMapDraw = false;
#endif

	m_bStandaloneCharacterRender = true;
	SetPassIndex(MODEL_SHADER_PASS_DIFFUSE);

	STATEMANAGER.SetTexture(0, NULL);
	STATEMANAGER.SetTexture(1, NULL);
	STATEMANAGER.SetTexture(2, NULL);
	STATEMANAGER.SetTexture(3, NULL);
	STATEMANAGER.SetTexture(4, NULL);
	STATEMANAGER.SetTexture(9, NULL);
}

void GrannyState::ClearStandaloneCharacterRender()
{
	if (!m_bStandaloneCharacterRender)
		return;

#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	Frustum::Instance().bClassicObjectsShadowMapDraw = false;
#endif

	m_bStandaloneCharacterRender = false;
}


granny_mesh_deformer* GrannyState::GetMeshDeformerByVertexType(granny_data_type_definition* type)
{
	std::map<granny_data_type_definition*, granny_mesh_deformer*>::iterator it = m_meshDeformers.find(type);
	if (it != m_meshDeformers.end())
		return it->second;

	RegisterVertexType(type);

	it = m_meshDeformers.find(type);
	if (it != m_meshDeformers.end())
		return it->second;

	return NULL;
}

void GrannyState::RegisterVertexType(granny_data_type_definition* type)
{
	if (m_meshDeformers.find(type) != m_meshDeformers.end())
		return;

	const granny_mesh_deformer* meshDeformer = GrannyNewMeshDeformer(
		type,
		m_outputVertexType,
		GrannyDeformPositionNormal,
		GrannyDontAllowUncopiedTail);

	m_meshDeformers[type] = const_cast<granny_mesh_deformer*>(meshDeformer);
}
