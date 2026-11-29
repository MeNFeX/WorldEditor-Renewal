#include "StdAfx.h"
#include "TerrainNormalDebug.h"
#include "TerrainTextureNormal.h"

#include "../PRTerrainLib/TextureSet.h"
#include "../eterLib/GrpImage.h"
#include "../eterLib/ResourceManager.h"
#include "../eterBase/Filename.h"
#include "../eterBase/Timer.h"
#include "../eterBase/ClientPath.h"
#include "../UserInterface/Locale_inc.h"
#include "TerrainPatch.h"

#include <stdarg.h>
#include <time.h>

#if TERRAIN_NORMAL_DEBUG_LOG

namespace
{
	void AppendLogLine(const char* c_szLine)
	{
		FILE* fp = fopen(TERRAIN_NORMAL_DEBUG_PATH, "a");
		if (!fp)
			return;

		time_t ct = time(0);
		struct tm ctm = *localtime(&ct);
		fprintf(fp, "%02d%02d %02d:%02d:%05d %s\n",
			ctm.tm_mon + 1, ctm.tm_mday, ctm.tm_hour, ctm.tm_min,
			ELTimer_GetMSec() % 60000, c_szLine);
		fflush(fp);
		fclose(fp);
	}

	const char* ResolveAlbedoPath(TTerrainTexture& rTex, std::string& outPath)
	{
		outPath = rTex.stFilename;
		if (!outPath.empty())
			return outPath.c_str();

		CGraphicImage* pAlbedoImage = rTex.ImageInstance.GetGraphicImagePointer();
		if (pAlbedoImage)
		{
			outPath = pAlbedoImage->GetFileName();
			return outPath.c_str();
		}
		return NULL;
	}

	std::string MakeNormalPath(const std::string& albedoPath)
	{
		if (albedoPath.empty())
			return std::string();

		std::string path = albedoPath;
		std::string ext = CFileNameHelper::GetExtension(path);
		std::string noExt = CFileNameHelper::NoExtension(path);
		if (!ext.empty())
			return noExt + "_n." + ext;
		return noExt + "_n.dds";
	}
}

void TerrainNormalDebugClear()
{
	FILE* fp = fopen(TERRAIN_NORMAL_DEBUG_PATH, "w");
	if (!fp)
		return;

	time_t ct = time(0);
	struct tm ctm = *localtime(&ct);
	fprintf(fp, "=== terrain_normal_debug.txt ===\n");
	fprintf(fp, "started %04d-%02d-%02d %02d:%02d:%02d\n",
		ctm.tm_year + 1900, ctm.tm_mon + 1, ctm.tm_mday,
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec);
	fprintf(fp, "log file: %s\n\n", TERRAIN_NORMAL_DEBUG_PATH);
	fclose(fp);
}

void TerrainNormalDebugLog(const char* c_szFormat, ...)
{
	if (!c_szFormat)
		return;

	char buf[2048];
	va_list args;
	va_start(args, c_szFormat);
	_vsnprintf(buf, sizeof(buf) - 1, c_szFormat, args);
	va_end(args);
	buf[sizeof(buf) - 1] = '\0';

	AppendLogLine(buf);
	Tracef("[TerrainNormal] %s\n", buf);
}

void TerrainNormalDebugLogPipelineState(const char* szContext)
{
	TerrainNormalDebugLog("--- PIPELINE [%s] ---", szContext ? szContext : "?");
	TerrainNormalDebugLog("  user enabled (runtime / metin2.cfg)  = n/a (DX11 ShaderManager path)");
#if defined(ENABLE_TERRAIN_NORMAL_MAP)
	TerrainNormalDebugLog("  ENABLE_TERRAIN_NORMAL_MAP (compile)  = %d", ENABLE_TERRAIN_NORMAL_MAP);
#else
	TerrainNormalDebugLog("  ENABLE_TERRAIN_NORMAL_MAP (compile)  = 0");
#endif
#if defined(ENABLE_TERRAIN_FX_RENDER)
	TerrainNormalDebugLog("  ENABLE_TERRAIN_FX_RENDER (compile)   = %d", ENABLE_TERRAIN_FX_RENDER);
#else
	TerrainNormalDebugLog("  ENABLE_TERRAIN_FX_RENDER (compile)   = 0");
#endif
	TerrainNormalDebugLog("  terrain.fx / GrpGameShaders           = removed (native DX11)");
	TerrainNormalDebugLog("  SOFTWARE_TRANSFORM_PATCH_ENABLE      = %d (1=STP, terrain.fx NOT used for draw)",
		CTerrainPatch::SOFTWARE_TRANSFORM_PATCH_ENABLE ? 1 : 0);

	if (!gs.IsTerrainFxRenderActive())
		TerrainNormalDebugLog("  >> BLOCKER: terrain.fx not active — rebuild/repack shader/terrain.fx");
	if (CTerrainPatch::SOFTWARE_TRANSFORM_PATCH_ENABLE)
		TerrainNormalDebugLog("  >> BLOCKER: STP path — normal maps only run on HTP (hardware tiling)");
	if (!gs.GetTerrainNormalMapUserEnabled())
		TerrainNormalDebugLog("  >> BLOCKER: TERRAIN_NORMAL_MAP_ENABLE=0 or UI Inactiv");
#if !defined(ENABLE_TERRAIN_NORMAL_MAP) || !ENABLE_TERRAIN_NORMAL_MAP
	TerrainNormalDebugLog("  >> BLOCKER: ENABLE_TERRAIN_NORMAL_MAP=0 at compile time");
#endif
}

void TerrainNormalDebugLogShaderParams()
{
	TerrainNormalDebugLog("--- SHADER PARAMS ---");
	TerrainNormalDebugLog("  DX11 path: terrain uses HLSL CBs via ShaderManager (no ID3DXEffect)");
}

void TerrainNormalDebugProbeTextureSet(CTextureSet& rTextureSet, const char* szTextureSetFile)
{
	TerrainNormalDebugLog("--- TEXTURE SET PROBE ---");
	TerrainNormalDebugLog("  textureset file: %s", szTextureSetFile ? szTextureSetFile : "(unknown)");
	TerrainNormalDebugLog("  tile count: %u", rTextureSet.GetTextureCount());

	int iWithAlbedo = 0;
	int iWithNormal = 0;
	int iMissingNormal = 0;
	int iNoAlbedoPath = 0;

	for (DWORD i = 0; i < rTextureSet.GetTextureCount(); ++i)
	{
		TTerrainTexture& rTex = rTextureSet.GetTexture(i);
		rTex.bNormalMapLookupDone = false;
		rTex.pd3dNormalTexture = NULL;

		std::string albedoStored;
		const char* pszAlbedo = ResolveAlbedoPath(rTex, albedoStored);
		if (!pszAlbedo || !pszAlbedo[0])
		{
			++iNoAlbedoPath;
			TerrainNormalDebugLog("  [%u] NO albedo path (stFilename empty, ImageInstance null)", i);
			continue;
		}

		++iWithAlbedo;
		const std::string normalPath = MakeNormalPath(albedoStored);

		CResource* pResource = CResourceManager::Instance().GetResourcePointer(normalPath.c_str());
		if (!pResource)
		{
			++iMissingNormal;
			TerrainNormalDebugLog("  [%u] albedo=%s", i, pszAlbedo);
			TerrainNormalDebugLog("       normal=%s -> NOT IN PACK", normalPath.c_str());
			continue;
		}

		if (!pResource->IsType(CGraphicImage::Type()))
		{
			++iMissingNormal;
			TerrainNormalDebugLog("  [%u] normal=%s -> wrong resource type", i, normalPath.c_str());
			continue;
		}

		CGraphicImage* pImage = static_cast<CGraphicImage*>(pResource);
		if (pImage->IsEmpty())
			pImage->Load();

		if (pImage->IsEmpty() || !pImage->EnsureTextureReady())
		{
			++iMissingNormal;
			TerrainNormalDebugLog("  [%u] normal=%s -> load/texture failed", i, normalPath.c_str());
			continue;
		}

		++iWithNormal;
		TerrainNormalDebugLog("  [%u] OK  albedo=%s", i, pszAlbedo);
		TerrainNormalDebugLog("       OK  normal=%s", normalPath.c_str());
	}

	TerrainNormalDebugLog("  summary: albedo_paths=%d  normals_found=%d  normals_missing=%d  no_albedo_path=%d",
		iWithAlbedo, iWithNormal, iMissingNormal, iNoAlbedoPath);

	if (iWithNormal == 0)
		TerrainNormalDebugLog("  >> NO _n.dds files found — add grass_n.dds next to grass.dds in pack");
}

void TerrainNormalDebugLogTextureLookup(TTerrainTexture& rTex, int iTextureIndex,
	const char* szAlbedoPath, const char* szNormalPath, const char* szResult)
{
	TerrainNormalDebugLog("  splat tex[%d] albedo=%s normal=%s => %s tex=%p",
		iTextureIndex,
		szAlbedoPath ? szAlbedoPath : "(null)",
		szNormalPath ? szNormalPath : "(null)",
		szResult ? szResult : "?",
		(void*)rTex.pd3dNormalTexture);
}

void TerrainNormalDebugLogDrawFrame(const char* szPath, int iPatchesDrawn, int iSplatsDrawn,
	int iSplatsWithNormal, int iSplatsMissingNormal, int iSplatsNormalDisabled)
{
	static DWORD s_dwLastLog = 0;
	const DWORD dwNow = ELTimer_GetMSec();
	if (dwNow - s_dwLastLog < 2000)
		return;
	s_dwLastLog = dwNow;

	TerrainNormalDebugLog("--- DRAW FRAME (2s) path=%s patches=%d splats=%d with_normal=%d missing_normal=%d disabled=%d active=%d",
		szPath ? szPath : "?",
		iPatchesDrawn, iSplatsDrawn,
		iSplatsWithNormal, iSplatsMissingNormal, iSplatsNormalDisabled,
		0);
}

#if CHAR_SHADOW_DEBUG_LOG

namespace
{
	static int s_iCharShadowCastPass = 0;
	static int s_iCharShadowCastTotal = 0;

	void CharShadowDebugAppend(const char* c_szLine)
	{
		FILE* fp = fopen(CLIENT_LOG_PATH("char_shadow_debug.txt"), "a");
		if (!fp)
			return;

		time_t ct = time(0);
		struct tm ctm = *localtime(&ct);
		fprintf(fp, "%02d%02d %02d:%02d:%05d %s\n",
			ctm.tm_mon + 1, ctm.tm_mday, ctm.tm_hour, ctm.tm_min,
			(int)(ELTimer_GetMSec() % 100000), c_szLine);
		fclose(fp);
	}

	// DX11 SRVs are not CPU-lockable without a staging copy — skip pixel probe.
	static bool SampleShadowMap(ID3D11ShaderResourceView* /*pSRV*/, WORD /*wSize*/,
		DWORD* pdwCenter, float /*fUvX*/, float /*fUvY*/, DWORD* pdwAtUv)
	{
		if (pdwCenter)
			*pdwCenter = 0xFFFFFFFF;
		if (pdwAtUv)
			*pdwAtUv = 0xFFFFFFFF;
		return false;
	}
}

void CharShadowDebugResetFrameCounters()
{
	s_iCharShadowCastPass = 0;
}

void CharShadowDebugOnShadowCast()
{
	++s_iCharShadowCastPass;
	++s_iCharShadowCastTotal;
}

void CharShadowDebugLogShadowPass(bool bBeginOk, int iCasters, WORD wMapSize,
	const Vector3* pvSunDir, const Vector3* pvPlayer,
	const Matrix* pMatCharShadow, ID3D11ShaderResourceView* pShadowTex)
{
	static DWORD s_dwLastLog = 0;
	const DWORD dwNow = ELTimer_GetMSec();
	if (dwNow - s_dwLastLog < 2000)
		return;
	s_dwLastLog = dwNow;

	Vector3 v3UV(0, 0, 0);
	if (pMatCharShadow && pvPlayer)
		Vec3TransformCoord(&v3UV, pvPlayer, pMatCharShadow);

	DWORD dwCenter = 0xFFFFFFFF;
	DWORD dwAtPlayer = 0xFFFFFFFF;
	if (pShadowTex && wMapSize > 0)
		SampleShadowMap(pShadowTex, wMapSize, &dwCenter, v3UV.x, v3UV.y, &dwAtPlayer);

	CharShadowDebugAppend("--- SHADOW PASS (2s) ---");
	CharShadowDebugAppend(bBeginOk ? "  begin_ok=1" : "  begin_ok=0 FAIL");
	{
		char szBuf[256];
		_snprintf(szBuf, sizeof(szBuf), "  casters_this_pass=%d", iCasters > 0 ? iCasters : s_iCharShadowCastPass);
		CharShadowDebugAppend(szBuf);
	}
	{
		char szBuf[256];
		_snprintf(szBuf, sizeof(szBuf), "  shadow_map_size=%u  texture=%p", (unsigned)wMapSize, (void*)pShadowTex);
		CharShadowDebugAppend(szBuf);
	}
	if (pvSunDir)
	{
		char szBuf[256];
		_snprintf(szBuf, sizeof(szBuf), "  sun_dir=(%.3f %.3f %.3f)", pvSunDir->x, pvSunDir->y, pvSunDir->z);
		CharShadowDebugAppend(szBuf);
	}
	if (pvPlayer)
	{
		char szBuf[256];
		_snprintf(szBuf, sizeof(szBuf), "  player_pos=(%.1f %.1f %.1f)", pvPlayer->x, pvPlayer->y, pvPlayer->z);
		CharShadowDebugAppend(szBuf);
	}
	{
		char szBuf[256];
		_snprintf(szBuf, sizeof(szBuf), "  charShadowUV=(%.4f %.4f)  in_range=%d",
			v3UV.x, v3UV.y,
			(v3UV.x > 0.001f && v3UV.x < 0.999f && v3UV.y > 0.001f && v3UV.y < 0.999f) ? 1 : 0);
		CharShadowDebugAppend(szBuf);
	}
	{
		char szBuf[256];
		_snprintf(szBuf, sizeof(szBuf), "  RT center_px=0x%08X  at_player_uv=0x%08X  (gray~0xFF808080, white=empty)",
			dwCenter, dwAtPlayer);
		CharShadowDebugAppend(szBuf);
	}
	if (dwCenter >= 0xFFFEFEFE && dwAtPlayer >= 0xFFFEFEFE)
		CharShadowDebugAppend("  >> RT looks EMPTY (all white) — character not drawn into shadow map");
	else if ((dwCenter & 0x00FFFFFF) < 0x00CCCCCC)
		CharShadowDebugAppend("  >> RT has dark pixels — silhouette OK");
}

void CharShadowDebugLogHTPFrame(int iPatchesDrawn, int iPatchesWithCharShadow,
	float fNearestPatchDist, bool bMatrixReady)
{
	static DWORD s_dwLastLog = 0;
	const DWORD dwNow = ELTimer_GetMSec();
	if (dwNow - s_dwLastLog < 2000)
		return;
	s_dwLastLog = dwNow;

	char szBuf[256];
	_snprintf(szBuf, sizeof(szBuf),
		"--- HTP CHAR SHADOW (2s) patches=%d with_g_iCharShadow=%d nearest_patch_dist=%.0f matrix_ready=%d casters_total=%d",
		iPatchesDrawn, iPatchesWithCharShadow, fNearestPatchDist, bMatrixReady ? 1 : 0, s_iCharShadowCastTotal);
	CharShadowDebugAppend(szBuf);

	if (iPatchesWithCharShadow == 0 && fNearestPatchDist < 5000.0f)
		CharShadowDebugAppend("  >> g_iCharShadow=0 on ALL patches near player — IsIn() or m_bDrawChrShadow");
}

#else

void CharShadowDebugResetFrameCounters() {}
void CharShadowDebugOnShadowCast() {}
void CharShadowDebugLogShadowPass(bool, int, WORD, const Vector3*, const Vector3*, const Matrix*, ID3D11ShaderResourceView*) {}
void CharShadowDebugLogHTPFrame(int, int, float, bool) {}

#endif

#else

void TerrainNormalDebugClear() {}
void TerrainNormalDebugLog(const char*, ...) {}
void TerrainNormalDebugLogPipelineState(const char*) {}
void TerrainNormalDebugLogShaderParams() {}
void TerrainNormalDebugProbeTextureSet(CTextureSet&, const char*) {}
void TerrainNormalDebugLogTextureLookup(TTerrainTexture&, int, const char*, const char*, const char*) {}
void TerrainNormalDebugLogDrawFrame(const char*, int, int, int, int, int) {}
void CharShadowDebugResetFrameCounters() {}
void CharShadowDebugOnShadowCast() {}
void CharShadowDebugLogShadowPass(bool, int, WORD, const Vector3*, const Vector3*, const Matrix*, ID3D11ShaderResourceView*) {}
void CharShadowDebugLogHTPFrame(int, int, float, bool) {}

#endif
