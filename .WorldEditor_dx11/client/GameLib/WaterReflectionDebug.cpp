#include "StdAfx.h"

#if defined(AET2_WATER_REFLECTION) || defined(AETHERUM2_SYSTEM_GRAFIC)

#include "WaterReflectionDebug.h"

#include "../EterBase/ClientDebugFiles.h"
#include "../EterBase/ClientPath.h"
#include "../eterBase/Timer.h"

#include "../eterlib/GrpBase.h"
#include "../eterlib/StateManager.h"
#include "../SphereLib/frustum.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>

namespace
{
	static const char* WATER_REFLECTION_DEBUG_PATH = CLIENT_LOG_PATH("water_reflection_debug.txt");
	static const char* WATER_REFLECTION_DUMP_PATH = CLIENT_LOG_PATH("water_reflection_dump.png");
	static const char* MODEL_PIPELINE_DEBUG_PATH = CLIENT_LOG_PATH("model_pipeline_debug.txt");
	static bool s_bReflectionPassActive = false;
	static bool s_bHeaderWritten = false;
	static bool s_bPipelineHeaderWritten = false;
	static DWORD s_dwLastDump = 0;
	static int s_nPassCount = 0;

	void AppendLineV(const char* fmt, va_list args)
	{
#if !AMERIA_CLIENT_DEBUG_FILES
		return;
#endif
		FILE* fp = fopen(WATER_REFLECTION_DEBUG_PATH, "a");
		if (!fp)
			return;
		if (!s_bHeaderWritten)
		{
			s_bHeaderWritten = true;
			fprintf(fp,
				"=== AMERIA water_reflection_debug (DX11) ===\n"
				"RT 1024x1024 planar water/puddle reflection\n\n");
		}
		fprintf(fp, "[%u] ", ELTimer_GetMSec());
		vfprintf(fp, fmt, args);
		fprintf(fp, "\n");
		fclose(fp);
	}

	void PipelineAppendLineV(const char* fmt, va_list args)
	{
#if !AMERIA_CLIENT_DEBUG_FILES
		return;
#endif
		FILE* fp = fopen(MODEL_PIPELINE_DEBUG_PATH, "a");
		if (!fp)
			return;
		if (!s_bPipelineHeaderWritten)
		{
			s_bPipelineHeaderWritten = true;
			fprintf(fp, "=== model_pipeline_debug ===\n\n");
		}
		fprintf(fp, "[%u] ", ELTimer_GetMSec());
		vfprintf(fp, fmt, args);
		fprintf(fp, "\n");
		fclose(fp);
	}

	void PipelineAppendLine(const char* fmt, ...)
	{
		va_list args;
		va_start(args, fmt);
		PipelineAppendLineV(fmt, args);
		va_end(args);
	}
}

void WaterReflectionDebugSetReflectionPassActive(bool bActive)
{
	s_bReflectionPassActive = bActive;
	if (bActive)
		++s_nPassCount;
}

bool WaterReflectionDebugIsReflectionPassActive()
{
	return s_bReflectionPassActive;
}

bool WaterReflectionDebugShouldLogPassDetail()
{
	static DWORD s_dwLastDetailLog = 0;
	const DWORD dwNow = ELTimer_GetMSec();
	if (dwNow - s_dwLastDetailLog < 2000)
		return false;
	s_dwLastDetailLog = dwNow;
	return true;
}

void WaterReflectionDebugLog(const char* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	AppendLineV(fmt, args);
	va_end(args);
}

void WaterReflectionDebugLogEvent(const char* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	AppendLineV(fmt, args);
	va_end(args);
}

void WaterReflectionDebugLogStep(const char* step)
{
	WaterReflectionDebugLogEvent("STEP %s pass#%d", step ? step : "?", s_nPassCount);
}

void WaterReflectionDebugLogMatrices(const char* tag,
	const Vector3& eye, const Vector3& target,
	const Matrix& view, const Matrix& proj, float waterLevel)
{
	WaterReflectionDebugLogEvent(
		"%s eye=(%.1f,%.1f,%.1f) target=(%.1f,%.1f,%.1f) waterZ=%.1f "
		"view._43=%.1f proj._34=%.4f",
		tag ? tag : "MAT",
		eye.x, eye.y, eye.z, target.x, target.y, target.z, waterLevel,
		view._43, proj._34);
}

void WaterReflectionDebugLogDeviceState(const char* tag)
{
	WaterReflectionDebugLogEvent("DEV %s clipZ activePass=%d",
		tag ? tag : "?", s_bReflectionPassActive ? 1 : 0);
}

void WaterReflectionDebugDumpTextureOnce()
{
	const DWORD dwNow = ELTimer_GetMSec();
	if (dwNow - s_dwLastDump < 3000)
		return;
	s_dwLastDump = dwNow;
	WaterReflectionDebugLogEvent("DUMP DX11 skip PNG (use RenderDoc); path would be %s", WATER_REFLECTION_DUMP_PATH);
}

void PipelineDebugCheckpoint(const char* tag)
{
	PipelineAppendLine("CHK %s", tag ? tag : "?");
}

void PipelineDebugCheckpointEx(const char* tag, const char* extraFmt, ...)
{
	char extra[256] = {};
	if (extraFmt)
	{
		va_list args;
		va_start(args, extraFmt);
		_vsnprintf(extra, sizeof(extra) - 1, extraFmt, args);
		va_end(args);
	}
	PipelineAppendLine("CHK %s %s", tag ? tag : "?", extra);
}

#endif
