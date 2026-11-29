#pragma once

#include "../PRTerrainLib/TextureSet.h"
#include "../EterBase/ClientDebugFiles.h"
#include "../EterBase/ClientPath.h"
#include <d3d11.h>

#ifndef TERRAIN_NORMAL_DEBUG_LOG
#	define TERRAIN_NORMAL_DEBUG_LOG AMERIA_CLIENT_DEBUG_FILES
#endif

#if TERRAIN_NORMAL_DEBUG_LOG
#	define TERRAIN_NORMAL_DEBUG_PATH CLIENT_LOG_PATH("terrain_normal_debug.txt")
#endif

void TerrainNormalDebugClear();
void TerrainNormalDebugLog(const char* c_szFormat, ...);

// Full pipeline snapshot (config, defines, terrain.fx, render path).
void TerrainNormalDebugLogPipelineState(const char* szContext);

// Legacy DX9 effect probe removed — DX11 terrain uses HLSL CBs, not ID3DXEffect.
void TerrainNormalDebugLogShaderParams();

// After textureset load: probe every tile for albedo path + _n.dds availability.
void TerrainNormalDebugProbeTextureSet(CTextureSet& rTextureSet, const char* szTextureSetFile);

// Per-texture first lookup (called from EnsureLoaded).
void TerrainNormalDebugLogTextureLookup(TTerrainTexture& rTex, int iTextureIndex,
	const char* szAlbedoPath, const char* szNormalPath, const char* szResult);

// Per-frame draw stats (HTP splat path); throttled internally.
void TerrainNormalDebugLogDrawFrame(const char* szPath, int iPatchesDrawn, int iSplatsDrawn,
	int iSplatsWithNormal, int iSplatsMissingNormal, int iSplatsNormalDisabled);

#ifndef CHAR_SHADOW_DEBUG_LOG
#	define CHAR_SHADOW_DEBUG_LOG AMERIA_CLIENT_DEBUG_FILES
#endif

void CharShadowDebugResetFrameCounters();
void CharShadowDebugOnShadowCast();
void CharShadowDebugLogShadowPass(bool bBeginOk, int iCasters, WORD wMapSize,
	const Vector3* pvSunDir, const Vector3* pvPlayer,
	const Matrix* pMatCharShadow, ID3D11ShaderResourceView* pShadowSRV);
void CharShadowDebugLogHTPFrame(int iPatchesDrawn, int iPatchesWithCharShadow,
	float fNearestPatchDist, bool bMatrixReady);
