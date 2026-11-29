#pragma once

#include <map>
#include <stdint.h>

#include "../eterBase/Singleton.h"
#include <granny.h>

enum EModelShaderPass
{
	MODEL_SHADER_PASS_DIFFUSE = 0,
	MODEL_SHADER_PASS_SHADOW,
	MODEL_SHADER_PASS_BLEND,
	MODEL_SHADER_PASS_OPACITY,
	MODEL_SHADER_PASS_DIFFUSE_OBJECT,
};


class GrannyState : public CSingleton<GrannyState>
{
public:
	GrannyState();
	~GrannyState();


	granny_mesh_deformer* GetMeshDeformerByVertexType(granny_data_type_definition* type);
	void RegisterVertexType(granny_data_type_definition* type);

	uint8_t GetPassIndex() const { return m_passIndex; }
	void SetPassIndex(uint8_t passIndex);
	bool IsShadowPass() const { return m_passIndex == MODEL_SHADER_PASS_SHADOW; }

	// Select/create character screens render models without the outdoor map shadow pipeline.
	void PrepareForStandaloneCharacterRender();
	void ClearStandaloneCharacterRender();
	bool IsStandaloneCharacterRender() const { return m_bStandaloneCharacterRender; }
	void SetIntroPhaseCharacterRender(bool bEnable) { m_bIntroPhaseCharacterRender = bEnable; }
	bool IsIntroPhaseCharacterRender() const { return m_bIntroPhaseCharacterRender; }

private:
	std::map<granny_data_type_definition*, granny_mesh_deformer*> m_meshDeformers;
	const granny_data_type_definition* m_outputVertexType;


	uint8_t m_passIndex;
	bool m_bStandaloneCharacterRender;
	bool m_bIntroPhaseCharacterRender;
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
	int m_savedGraphicsLevel;
#endif
};
