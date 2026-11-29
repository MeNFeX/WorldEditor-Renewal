#pragma once

#if defined(AET2_WATER_REFLECTION) || defined(AETHERUM2_SYSTEM_GRAFIC)

#include "../eterLib/GrpMathType.h"
#include "../eterLib/GrpMathFunc.h"

void WaterReflectionDebugLog(const char* fmt, ...);
void WaterReflectionDebugLogEvent(const char* fmt, ...);
void WaterReflectionDebugLogStep(const char* step);
void WaterReflectionDebugLogMatrices(const char* tag,
	const Vector3& eye, const Vector3& target,
	const Matrix& view, const Matrix& proj, float waterLevel);
void WaterReflectionDebugDumpTextureOnce();
void WaterReflectionDebugSetReflectionPassActive(bool bActive);
bool WaterReflectionDebugIsReflectionPassActive();
void WaterReflectionDebugLogDeviceState(const char* tag);
bool WaterReflectionDebugShouldLogPassDetail();

void PipelineDebugCheckpoint(const char* tag);
void PipelineDebugCheckpointEx(const char* tag, const char* extraFmt, ...);

#endif
