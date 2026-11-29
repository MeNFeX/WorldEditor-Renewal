#pragma once

#include "Locale_inc.h"

#if defined(ENABLE_METIN_VIS_DIAG) && ENABLE_METIN_VIS_DIAG

// Always-on diagnostics (no F8 required) → logs/metin_vis.txt
// Use when stones/mobs vanish after spawn (VTF matrices / CS batch mega-buffer).
namespace MetinVisDiag
{
	void ResetSession();
	void Log(const char* szFmt, ...);
	void LogMatrixSample(DWORD dwVID, const char* szTag, const float* m16);
	void LogStoneSnapshot(DWORD dwVID, const char* szStage);
}

#define METIN_VIS_LOG(...) MetinVisDiag::Log(__VA_ARGS__)

#else

namespace MetinVisDiag
{
	inline void ResetSession() {}
	inline void Log(const char*, ...) {}
	inline void LogMatrixSample(DWORD, const char*, const float*) {}
	inline void LogStoneSnapshot(DWORD, const char*) {}
}

#define METIN_VIS_LOG(...) ((void)0)

#endif
