#pragma once
#include <Windows.h>
#include "../EterBase/Singleton.h"
#include "../EterLib/GrpMathType.h"
#include "AthTreePerfTracker.h"

class CAthTreeWrapper;

// Owns the world tree settings and bridges the existing map placement API to GR2.
class CAthTreeForestDX11 : public CSingleton<CAthTreeForestDX11>
{
public:
	CAthTreeWrapper* CreateInstance(float x, float y, float z, DWORD crc, const char* model);
	void DeleteInstance(CAthTreeWrapper* tree);
	void RenderToShadowMap(int cascade);
	void Render();
	void SetWindStrength(float strength) { m_wind = strength; }
	float GetWindStrength() const { return m_wind; }
	void SetEnvWindOverride(float value) { m_hasOverride = true; m_envWind = value; }
	bool HasEnvWindOverride() const { return m_hasOverride; }
	float GetEnvWindOverride() const { return m_envWind; }
	void SetTreeWindMultiplier(float value) { m_windMultiplier = value; }
	float GetTreeWindMultiplier() const { return m_windMultiplier; }

private:
	void UpdateSystem();
	CAthTreePerfTracker m_treePerf; // owns CAthTreePerfTracker singleton for DebugOverlay
	float m_wind = 0.0f;
	float m_envWind = 0.0f;
	float m_windMultiplier = 1.0f;
	bool m_hasOverride = false;
};
