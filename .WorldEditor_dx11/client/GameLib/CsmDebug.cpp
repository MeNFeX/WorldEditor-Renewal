#include "StdAfx.h"
#include "CsmDebug.h"

#include "../EterBase/ClientPath.h"
#include "../EterBase/ClientDebugFiles.h"
#include "../eterBase/Timer.h"
#include "../eterLib/ShaderManager.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>

namespace
{
	static bool s_bOverlay = false;
	static int s_iMode = CSM_RCV_DBG_OFF;
	static SCsmDebugSnapshot s_snap = {};
	static const char* CSM_DEBUG_PATH = CLIENT_LOG_PATH("csm_debug.txt");

	void Append(const char* fmt, va_list args)
	{
		// Always write while F7 overlay/cycle is used (independent of AMERIA_CLIENT_DEBUG_FILES).
		FILE* fp = fopen(CSM_DEBUG_PATH, "a");
		if (!fp)
			return;
		static bool s_hdr = false;
		if (!s_hdr)
		{
			s_hdr = true;
			fprintf(fp,
				"=== AMERIA csm_debug ===\n"
				"F7 = overlay  |  Ctrl+F7 = cycle receive viz\n"
				"modes: OFF / CASCADE_COVERAGE / NO_SHADOW / SHADOW_ONLY\n\n");
		}
		fprintf(fp, "[%u] ", ELTimer_GetMSec());
		vfprintf(fp, fmt, args);
		fprintf(fp, "\n");
		fclose(fp);
	}
}

void CsmDebugSetOverlay(bool bOn)
{
	s_bOverlay = bOn;
	CsmDebugLog("overlay=%d mode=%s", bOn ? 1 : 0, CsmDebugModeName(s_iMode));
	CsmDebugApplyToShaders();
}

bool CsmDebugIsOverlay()
{
	return s_bOverlay;
}

void CsmDebugToggleOverlay()
{
	CsmDebugSetOverlay(!s_bOverlay);
}

void CsmDebugCycleMode()
{
	s_iMode = (s_iMode + 1) % CSM_RCV_DBG_MODE_COUNT;
	CsmDebugLog("mode -> %s (%d)", CsmDebugModeName(s_iMode), s_iMode);
	CsmDebugNote("viz=%s", CsmDebugModeName(s_iMode));
	CsmDebugApplyToShaders();
	if (!s_bOverlay && s_iMode != CSM_RCV_DBG_OFF)
		CsmDebugSetOverlay(true);
}

int CsmDebugGetMode()
{
	return s_iMode;
}

const char* CsmDebugModeName(int mode)
{
	switch (mode)
	{
	case CSM_RCV_DBG_OFF: return "OFF";
	case CSM_RCV_DBG_CASCADE_COVERAGE: return "CASCADE_COVERAGE";
	case CSM_RCV_DBG_NO_SHADOW: return "NO_SHADOW";
	case CSM_RCV_DBG_SHADOW_ONLY: return "SHADOW_ONLY";
	default: return "?";
	}
}

void CsmDebugSetSnapshot(const SCsmDebugSnapshot& snap)
{
	s_snap = snap;
	s_snap.mode = s_iMode;
}

const SCsmDebugSnapshot& CsmDebugGetSnapshot()
{
	return s_snap;
}

void CsmDebugLog(const char* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	Append(fmt, args);
	va_end(args);
}

void CsmDebugNote(const char* fmt, ...)
{
	va_list args;
	va_start(args, fmt);
	vsnprintf(s_snap.lastEvent, sizeof(s_snap.lastEvent), fmt, args);
	va_end(args);
}

void CsmDebugApplyToShaders()
{
	// Optional viz hook — no-op if ShaderManager has no receive-debug API.
#ifdef SHADERMANAGER_HAS_CSM_RCV_DBG
	SHADERMANAGER.SetCsmReceiveDebugMode(s_iMode);
#else
	(void)s_iMode;
#endif
}
