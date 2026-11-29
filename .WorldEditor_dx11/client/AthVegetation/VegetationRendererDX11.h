#pragma once

#ifdef AET2_CUSTOM_VEGETATION
#include "VegetationTypes.h"
#include "../EterLib/GrpImage.h"
#include <unordered_map>

class CVegetationManager;

class CVegetationRendererDX11
{
public:
	bool Initialize(ID3D11Device* device) { return m_ready = device != nullptr; }
	void Shutdown() { ReleaseLeaves(); ReleaseWind(); ReleaseImpostors(); m_normals.clear(); m_ready = false; }
	bool IsReady() const { return m_ready; }
	void SetWindStrength(float value) { m_wind = value; }
	void SetTime(float value) { m_time = value; }
	void RenderPass(CVegetationManager& manager, EVegetationPass pass, int cascadeIndex);
	// v128: procedural 3D leaves for the nearest trees (see .cpp).
	void ReleaseLeaves();

private:
	ID3D11ShaderResourceView* GetMaterialMap(CGraphicImage* diffuse, const char* suffix);
	// ATH64: SpeedTree Games wind (vegetation_wind_vs, b12).
	void UpdateWindState();
	void BindWind(ID3D11DeviceContext* context, const SVegetationTypeDesc& type, bool still);
	void ReleaseWind();
	// v133: impostors - far SpeedTree wind trees (bucket LOD 3, camera pass) are
	// drawn as one quad from an atlas of baked views (impostor_vs.hlsl).
	struct SImpostor
	{
		ID3D11Texture2D* tex[2] = {};             // 0 = albedo + coverage, 1 = view-tangent normal
		ID3D11ShaderResourceView* srv[2] = {};
		float halfSize = 0.0f, cx = 0.0f, cy = 0.0f, cz = 0.0f;
		bool ready = false;
		bool failed = false;
	};
	bool BakeImpostor(CVegetationManager& manager, int typeIndex, SImpostor& imp);
	void ReleaseImpostors();
	std::unordered_map<int, SImpostor> m_impostors;
	ID3D11Buffer* m_pImpostorVB = nullptr;
	ID3D11Buffer* m_pImpostorCB = nullptr;
	ID3D11Buffer* m_pWindCB = nullptr;
	float m_windTime = -1.0f;
	float m_windAngle = 0.6f;
	float m_windGust = 0.5f;
	float m_windTurbulence = 0.5f;
	float m_windClock = 0.0f; // wind time, advanced by dt * F12 wind speed (no phase jump when it changes)
	std::unordered_map<std::string, CGraphicImage::TRef> m_normals;
	bool m_ready = false;
	float m_wind = 0.0f;
	float m_time = 0.0f;
};
#endif
