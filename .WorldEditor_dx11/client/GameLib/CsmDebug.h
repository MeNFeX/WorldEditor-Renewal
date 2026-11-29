#pragma once

// Runtime CSM diagnostics: F7 overlay, Ctrl+F7 cycle receive viz.
// File log: csm_debug.txt (AMERIA_CLIENT_DEBUG_FILES).

enum ECsmReceiveDebugMode
{
	CSM_RCV_DBG_OFF = 0,
	CSM_RCV_DBG_CASCADE_COVERAGE = 1,
	CSM_RCV_DBG_NO_SHADOW = 2,
	CSM_RCV_DBG_SHADOW_ONLY = 3,
	CSM_RCV_DBG_MODE_COUNT
};

struct SCsmDebugSnapshot
{
	int mode;
	int shadowType;
	int shadowLevel;
	int cascadeCount;
	float shadowRange;
	float shadowOpacity;
	float camDistance;
	float camPitch;
	float camNearClip;
	float fov;
	float anchorX, anchorY, anchorZ;
	float sunDirX, sunDirY, sunDirZ;
	int sunStepped;
	float splits[4];
	unsigned short cascadeMapSize[4];
	float cascadeBase[4];
	float cascadeOrtho[4];
	int cascadeValid[4];
	int cascadeAmortized[4];
	int cascadeLightReuse[4];
	char lastEvent[128];
};

void CsmDebugSetOverlay(bool bOn);
bool CsmDebugIsOverlay();
void CsmDebugToggleOverlay();

void CsmDebugCycleMode();
int CsmDebugGetMode();
const char* CsmDebugModeName(int mode);

void CsmDebugSetSnapshot(const SCsmDebugSnapshot& snap);
const SCsmDebugSnapshot& CsmDebugGetSnapshot();

void CsmDebugLog(const char* fmt, ...);
void CsmDebugNote(const char* fmt, ...);
void CsmDebugApplyToShaders();
