#pragma once

#if defined(AET2_WATER_REFLECTION) || defined(AETHERUM2_SYSTEM_GRAFIC)

// Runtime water diagnostics (F8 overlay / Ctrl+F8 cycle). File log: water_debug.txt.

enum EWaterDebugMode
{
	WATER_DBG_AUTO = 0,          // follow config (High/Ultra reflect flag)
	WATER_DBG_WSM_NO_REFLECT,    // WaterShadowMap, sky tint, no planar RT
	WATER_DBG_WSM_PLANAR,        // WaterShadowMap + planar reflection RT
	WATER_DBG_SHOW_UV,           // visualize reflection UV as RG
	WATER_DBG_SHOW_RAW_REFLECT,  // show raw reflection sample
	WATER_DBG_MODE_COUNT
};

struct SWaterDebugSnapshot
{
	int mode;
	int graphicsLevel;
	int graphicsWaterLevel;
	float fReflectEnable;
	float fWaterShaderEnable;
	float waterLevel;
	float clipZ;
	float waterOpacity;
	int waterPatches;
	int reflectPassThisFrame;
	int reflectSRV;
	int shadowBig;
	int shadowLocal;
	int foamSRV;
	int normalSRV;
	int bReflectBound;
	char lastEvent[128];
};

void WaterDebugSetOverlay(bool bOn);
bool WaterDebugIsOverlay();
void WaterDebugToggleOverlay();

void WaterDebugCycleMode();
int WaterDebugGetMode();
const char* WaterDebugModeName(int mode);

void WaterDebugSetSnapshot(const SWaterDebugSnapshot& snap);
const SWaterDebugSnapshot& WaterDebugGetSnapshot();

void WaterDebugLog(const char* fmt, ...);
void WaterDebugNote(const char* fmt, ...);

// Effective planar reflect for this frame (respects debug mode override).
bool WaterDebugWantPlanarReflect(float fConfigReflectEnable, int graphicsLevel);

#endif
