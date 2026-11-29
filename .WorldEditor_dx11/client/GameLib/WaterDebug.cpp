#include "StdAfx.h"

#if defined(AET2_WATER_REFLECTION) || defined(AETHERUM2_SYSTEM_GRAFIC)

#include "WaterDebug.h"
#include "../EterBase/ClientPath.h"
#include "../EterBase/ClientDebugFiles.h"
#include "../eterBase/Timer.h"
#include "../SphereLib/frustum.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>

namespace
{
	static bool s_bOverlay = false;
	static int s_iMode = WATER_DBG_AUTO;
	static SWaterDebugSnapshot s_snap = {};
	static const char* WATER_DEBUG_PATH = CLIENT_LOG_PATH("water_debug.txt");

	void Append(const char* fmt, va_list args)
	{
		// Always write while F8 overlay/cycle is used (independent of AMERIA_CLIENT_DEBUG_FILES).
		FILE* fp = fopen(WATER_DEBUG_PATH, "a");
		if (!fp)
			return;
		static bool s_hdr = false;
		if (!s_hdr)
		{
			s_hdr = true;
			fprintf(fp,
				"=== AMERIA water_debug ===\n"
				"F8 = overlay  |  Ctrl+F8 = cycle mode\n"
				"modes: AUTO / WSM_NO_REFLECT / WSM_PLANAR / SHOW_UV / SHOW_RAW_REFLECT\n\n");
		}
		fprintf(fp, "[%u] ", ELTimer_GetMSec());
		vfprintf(fp, fmt, args);
		fprintf(fp, "\n");
		fclose(fp);
	}
}

void WaterDebugSetOverlay(bool bOn)
{
	s_bOverlay = bOn;
	WaterDebugLog("overlay=%d mode=%s", bOn ? 1 : 0, WaterDebugModeName(s_iMode));
}

bool WaterDebugIsOverlay()
{
	return s_bOverlay;
}

void WaterDebugToggleOverlay()
{
	WaterDebugSetOverlay(!s_bOverlay);
}

void WaterDebugCycleMode()
{
	s_iMode = (s_iMode + 1) % WATER_DBG_MODE_COUNT;
	WaterDebugLog("mode -> %s (%d)", WaterDebugModeName(s_iMode), s_iMode);
	WaterDebugNote("mode=%s", WaterDebugModeName(s_iMode));

	Frustum& F = Frustum::Instance();
	if (s_iMode == WATER_DBG_WSM_NO_REFLECT)
		F.fWaterReflectEnable = 0.0f;
	else if (s_iMode == WATER_DBG_WSM_PLANAR || s_iMode == WATER_DBG_SHOW_UV || s_iMode == WATER_DBG_SHOW_RAW_REFLECT)
		F.fWaterReflectEnable = 1.0f;

	if (!s_bOverlay)
		WaterDebugSetOverlay(true);
}

int WaterDebugGetMode()
{
	return s_iMode;
}

const char* WaterDebugModeName(int mode)
{
	switch (mode)
	{
	case WATER_DBG_AUTO: return "AUTO";
	case WATER_DBG_WSM_NO_REFLECT: return "WSM_NO_REFLECT";
	case WATER_DBG_WSM_PLANAR: return "WSM_PLANAR";
	case WATER_DBG_SHOW_UV: return "SHOW_UV";
	case WATER_DBG_SHOW_RAW_REFLECT: return "SHOW_RAW_REFLECT";
	default: return "?";
	}
}

void WaterDebugSetSnapshot(const SWaterDebugSnapshot& snap)
{
	s_snap = snap;
	s_snap.mode = s_iMode;
}

const SWaterDebugSnapshot& WaterDebugGetSnapshot()
{
	return s_snap;
}

void WaterDebugLog(const char* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	Append(fmt, args);
	va_end(args);
}

void WaterDebugNote(const char* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	vsnprintf(s_snap.lastEvent, sizeof(s_snap.lastEvent), fmt, args);
	va_end(args);

	va_list args2;
	va_start(args2, fmt);
	Append(fmt, args2);
	va_end(args2);
}

bool WaterDebugWantPlanarReflect(float fConfigReflectEnable, int graphicsLevel)
{
	(void)graphicsLevel;
	// Medium+ water can use planar RT. Specular sun path works even without RT.
	if (Frustum::Instance().graphicsWaterLevel < 1)
		return false;

	switch (s_iMode)
	{
	case WATER_DBG_WSM_NO_REFLECT:
		return false;
	case WATER_DBG_WSM_PLANAR:
	case WATER_DBG_SHOW_UV:
	case WATER_DBG_SHOW_RAW_REFLECT:
		return true;
	case WATER_DBG_AUTO:
	default:
		// Default ON for HQ water; config can still force off with 0.
		if (fConfigReflectEnable < 0.0f)
			return true;
		return fConfigReflectEnable >= 0.5f;
	}
}

#endif
