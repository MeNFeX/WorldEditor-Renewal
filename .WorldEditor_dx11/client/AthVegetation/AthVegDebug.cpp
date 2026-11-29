#include "StdAfx.h"
#include "AthVegDebug.h"
#include "../EterBase/ClientDebugFiles.h"
#include "../EterBase/ClientPath.h"
#include "AthVegConfig.h"
#include "VertexShaders.h"

#include <stdio.h>
#include <stdarg.h>
#include <time.h>

static FILE* gs_fpAthVegDebug = NULL;
static int gs_iAthVegDebugLines = 0;
static const int gs_iAthVegDebugMaxLines = 8000;

void AthVegDebugOpen(void)
{
#if !AMERIA_CLIENT_DEBUG_FILES
	return;
#endif
	if (gs_fpAthVegDebug)
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	gs_fpAthVegDebug = fopen(CLIENT_LOG_PATH("athveg_debug.txt"), "w");
	if (!gs_fpAthVegDebug)
		return;

	time_t ct = time(0);
	fprintf(gs_fpAthVegDebug, "=== SpeedTree Debug Log ===\n");
	fprintf(gs_fpAthVegDebug, "Started: %s", ctime(&ct));
	fflush(gs_fpAthVegDebug);
	AthVegDebugLogDefines();
}

void AthVegDebugLogDefines(void)
{
	AthVegDebugLog("--- compile defines ---");
#ifdef AETHERUM2_SYSTEM_GRAFIC
	AthVegDebugLog("AETHERUM2_SYSTEM_GRAFIC=1");
#endif
#ifdef AET2_GPU_WIND
	AthVegDebugLog("AET2_GPU_WIND=1");
#endif
#ifdef AET2_GPU_LEAF
	AthVegDebugLog("AET2_GPU_LEAF=1");
#endif
#ifdef AET2_TREE_DYNAMIC_LIGHT
	AthVegDebugLog("AET2_TREE_DYNAMIC_LIGHT=1");
#endif
#ifdef AET2_DYNAMIC_LIGHT
	AthVegDebugLog("AET2_DYNAMIC_LIGHT=1");
#endif
#ifdef WRAPPER_RENDER_SELF_SHADOWS
	AthVegDebugLog("WRAPPER_RENDER_SELF_SHADOWS=1");
#else
	AthVegDebugLog("WRAPPER_RENDER_SELF_SHADOWS=0");
#endif
#ifdef AET2_FIX_MEMORY_SPEEDTREE
	AthVegDebugLog("AET2_FIX_MEMORY_SPEEDTREE=1");
#endif
}

void AthVegDebugLog(const char* fmt, ...)
{
#if !AMERIA_CLIENT_DEBUG_FILES
	return;
#endif
	if (!gs_fpAthVegDebug)
		AthVegDebugOpen();
	if (!gs_fpAthVegDebug)
		return;
	if (gs_iAthVegDebugLines >= gs_iAthVegDebugMaxLines)
		return;

	char buf[2048];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);

	fprintf(gs_fpAthVegDebug, "%s\n", buf);
	fflush(gs_fpAthVegDebug);
	++gs_iAthVegDebugLines;
}

void AthVegDebugLogMatrix(const char* label, const Matrix* pMat)
{
	if (!pMat)
		return;
	AthVegDebugLog("%s: [%.4f %.4f %.4f %.4f] [%.4f %.4f %.4f %.4f] [%.4f %.4f %.4f %.4f] [%.4f %.4f %.4f %.4f]",
		label,
		pMat->_11, pMat->_12, pMat->_13, pMat->_14,
		pMat->_21, pMat->_22, pMat->_23, pMat->_24,
		pMat->_31, pMat->_32, pMat->_33, pMat->_34,
		pMat->_41, pMat->_42, pMat->_43, pMat->_44);
}

void AthVegDebugLogMaterial(const char* label, const float* pMaterial)
{
	if (!label || !pMaterial)
		return;
	AthVegDebugLog("%s ambient=(%.3f %.3f %.3f) diffuse=(%.3f %.3f %.3f)",
		label, pMaterial[0], pMaterial[1], pMaterial[2], pMaterial[3], pMaterial[4], pMaterial[5]);
}

void AthVegDebugLogLeafTableSample(const char* label, const float* pTable, UINT uiFloatCount)
{
	if (!label || !pTable || uiFloatCount < 8)
		return;
	AthVegDebugLog("%s table[0..7]=[%.3f %.3f %.3f %.3f | %.3f %.3f %.3f %.3f]",
		label, pTable[0], pTable[1], pTable[2], pTable[3], pTable[4], pTable[5], pTable[6], pTable[7]);
}

void AthVegDebugLogWindState(float fStrength, float fBaseAngle, float fMatrixTime0, float fDeltaTime, const float* pMatrix16)
{
	if (!pMatrix16)
		return;
	AthVegDebugLog("WindState strength=%.3f baseAngle=%.3f matTime0=%.3f delta=%.4f mat[0,5,10,15]=[%.3f %.3f %.3f %.3f]",
		fStrength, fBaseAngle, fMatrixTime0, fDeltaTime,
		pMatrix16[0], pMatrix16[5], pMatrix16[10], pMatrix16[15]);
}

bool AthVegDebugShouldLogFrame(unsigned int uEveryNFrames)
{
	static unsigned int s_uFrame = 0;
	++s_uFrame;
	return (0 == (s_uFrame % uEveryNFrames));
}
