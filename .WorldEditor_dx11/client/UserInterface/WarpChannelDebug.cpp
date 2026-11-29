#include "StdAfx.h"

#ifdef ENABLE_CHANNEL_WARP_DEBUG

#include "WarpChannelDebug.h"
#include "Packet.h"
#include "../EterBase/Timer.h"
#include "../EterBase/ClientPath.h"

#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>

bool CWarpChannelDebug::s_bActive = false;
DWORD CWarpChannelDebug::s_dwStep = 0;
DWORD CWarpChannelDebug::s_dwSessionStartMs = 0;
DWORD CWarpChannelDebug::s_dwLastRenderLogMs = 0;
bool CWarpChannelDebug::s_bLastCanRender = true;
bool CWarpChannelDebug::s_bLastFrameSkip = false;

static FILE* gs_pLoadFlowLog = nullptr;
static FILE* gs_pEnterGameLog = nullptr;
static DWORD gs_dwEnterStep = 0;
static DWORD gs_dwEnterStartMs = 0;

static void EnsureLoadFlowLogFile()
{
	if (gs_pLoadFlowLog)
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	gs_pLoadFlowLog = fopen(CLIENT_LOG_PATH("loading_flow_debug.log"), "a");
}

static void EnsureEnterGameLogFile(bool truncate)
{
	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	if (gs_pEnterGameLog)
	{
		if (!truncate)
			return;
		fclose(gs_pEnterGameLog);
		gs_pEnterGameLog = nullptr;
	}
	gs_pEnterGameLog = fopen(CLIENT_LOG_PATH("enter_game_debug.log"), truncate ? "w" : "a");
}

static void WriteEnterGameLine(const char* line)
{
	if (!line || !line[0])
		return;

	EnsureEnterGameLogFile(false);
	if (!gs_pEnterGameLog)
		return;

	const time_t ct = time(nullptr);
	const struct tm ctm = *localtime(&ct);

	fprintf(gs_pEnterGameLog, "%02d%02d %02d:%02d:%05d :: %s\n",
		ctm.tm_mon + 1,
		ctm.tm_mday,
		ctm.tm_hour,
		ctm.tm_min,
		ELTimer_GetMSec() % 60000,
		line);
	fflush(gs_pEnterGameLog);

	// Also to syserr so crash near last line is obvious
	TraceError("%s", line);
}

void CWarpChannelDebug::WriteLine(const char* line)
{
	if (!line || !line[0])
		return;

	EnsureLoadFlowLogFile();
	if (!gs_pLoadFlowLog)
		return;

	const time_t ct = time(nullptr);
	const struct tm ctm = *localtime(&ct);

	fprintf(gs_pLoadFlowLog, "%02d%02d %02d:%02d:%05d :: %s\n",
		ctm.tm_mon + 1,
		ctm.tm_mday,
		ctm.tm_hour,
		ctm.tm_min,
		ELTimer_GetMSec() % 60000,
		line);
	fflush(gs_pLoadFlowLog);
}

void CWarpChannelDebug::BeginSession(const char* reason)
{
	s_bActive = true;
	s_dwStep = 0;
	s_dwSessionStartMs = ELTimer_GetMSec();
	s_dwLastRenderLogMs = 0;
	s_bLastCanRender = true;
	s_bLastFrameSkip = false;

	char header[512];
	snprintf(header, sizeof(header), "=== LOADING FLOW DEBUG (C++) reason=%s start_ms=%u ===",
		reason ? reason : "?", s_dwSessionStartMs);
	WriteLine(header);

	char buf[512];
	snprintf(buf, sizeof(buf), "[LOAD-FLOW][SESSION-BEGIN] reason=%s t=%u", reason ? reason : "?", s_dwSessionStartMs);
	WriteLine(buf);
}

void CWarpChannelDebug::EndSession(const char* reason)
{
	if (!s_bActive)
		return;

	const DWORD elapsed = ELTimer_GetMSec() - s_dwSessionStartMs;
	char buf[512];
	snprintf(buf, sizeof(buf), "[LOAD-FLOW][SESSION-END] reason=%s elapsed_ms=%u steps=%u",
		reason ? reason : "?", elapsed, s_dwStep);
	WriteLine(buf);

	s_bActive = false;
}

bool CWarpChannelDebug::IsActive()
{
	return s_bActive;
}

void CWarpChannelDebug::BeginEnterGame(const char* reason)
{
	gs_dwEnterStep = 0;
	gs_dwEnterStartMs = ELTimer_GetMSec();
	EnsureEnterGameLogFile(true);

	char header[512];
	snprintf(header, sizeof(header), "=== ENTER GAME DEBUG (C++) reason=%s start_ms=%u ===",
		reason ? reason : "?", gs_dwEnterStartMs);
	WriteEnterGameLine(header);

	// Also start the big loading_flow session so WARP_DBG works during enter.
	BeginSession(reason ? reason : "enter_game");
}

void CWarpChannelDebug::AlwaysLog(const char* tag, const char* fmt, ...)
{
	char msg[1024];
	va_list args;
	va_start(args, fmt);
	vsnprintf(msg, sizeof(msg), fmt, args);
	va_end(args);

	++gs_dwEnterStep;
	const DWORD elapsed = (gs_dwEnterStartMs != 0) ? (ELTimer_GetMSec() - gs_dwEnterStartMs) : 0;

	char line[1400];
	snprintf(line, sizeof(line), "[ENTER][#%04u +%ums][%s] %s",
		gs_dwEnterStep, elapsed, tag ? tag : "?", msg);
	WriteEnterGameLine(line);
}

void CWarpChannelDebug::Log(const char* tag, const char* fmt, ...)
{
	// Only log while a loading/warp session is active (see WARP_DBG_BEGIN / BeginSession).
	if (!s_bActive)
		return;

	char msg[1024];
	va_list args;
	va_start(args, fmt);
	vsnprintf(msg, sizeof(msg), fmt, args);
	va_end(args);

	char line[1200];
	++s_dwStep;
	snprintf(line, sizeof(line), "[LOAD-FLOW][#%04u +%ums][%s] %s",
		s_dwStep, ELTimer_GetMSec() - s_dwSessionStartMs, tag ? tag : "?", msg);

	WriteLine(line);
}

const char* CWarpChannelDebug::HeaderName(unsigned header)
{
	switch (header)
	{
	case HEADER_GC_PHASE: return "GC_PHASE";
	case HEADER_GC_MAIN_CHARACTER: return "GC_MAIN_CHARACTER";
	case HEADER_GC_MAIN_CHARACTER2_EMPIRE: return "GC_MAIN_CHARACTER2_EMPIRE";
	case HEADER_GC_MAIN_CHARACTER3_BGM: return "GC_MAIN_CHARACTER3_BGM";
	case HEADER_GC_MAIN_CHARACTER4_BGM_VOL: return "GC_MAIN_CHARACTER4_BGM_VOL";
	case HEADER_GC_PLAYER_POINTS: return "GC_PLAYER_POINTS";
	case HEADER_GC_PLAYER_POINT_CHANGE: return "GC_PLAYER_POINT_CHANGE";
	case HEADER_GC_SKILL_LEVEL: return "GC_SKILL_LEVEL";
	case HEADER_GC_SKILL_LEVEL_NEW: return "GC_SKILL_LEVEL_NEW";
	case HEADER_GC_SAFEBOX_SIZE: return "GC_SAFEBOX_SIZE";
	case HEADER_GC_ITEM_DEL: return "GC_ITEM_DEL";
	case HEADER_GC_ITEM_SET: return "GC_ITEM_SET";
	case HEADER_GC_QUICKSLOT_ADD: return "GC_QUICKSLOT_ADD";
	case HEADER_GC_CHARACTER_UPDATE: return "GC_CHARACTER_UPDATE";
	case HEADER_GC_PING: return "GC_PING";
	case HEADER_GC_WARP: return "GC_WARP";
#ifdef ENABLE_WARP_KEY
	case HEADER_GC_WARP_KEY: return "GC_WARP_KEY";
#endif
	case HEADER_GC_WARP_LOCAL: return "GC_WARP_LOCAL";
	case HEADER_GC_LOGIN_SUCCESS3: return "GC_LOGIN_SUCCESS3";
	case HEADER_GC_LOGIN_SUCCESS4: return "GC_LOGIN_SUCCESS4";
	case HEADER_GC_LOGIN_FAILURE: return "GC_LOGIN_FAILURE";
	case HEADER_GC_EMPIRE: return "GC_EMPIRE";
	case HEADER_GC_HANDSHAKE: return "GC_HANDSHAKE";
	case HEADER_GC_HANDSHAKE_OK: return "GC_HANDSHAKE_OK";
#ifdef ENABLE_ENTITY_PRELOADING
	case HEADER_GC_PRELOAD_ENTITIES: return "GC_PRELOAD_ENTITIES";
#endif
#ifdef ENABLE_ENTITY_LOADING
	case HEADER_GC_ENTITY: return "GC_ENTITY";
#endif
	default: return nullptr;
	}
}

void CWarpChannelDebug::LogPacket(const char* phase, unsigned header, const char* action, const char* detail)
{
	const char* headerName = HeaderName(header);
	if (headerName)
	{
		if (detail && detail[0])
			Log("PKT", "[%s] %s (%u) action=%s | %s", phase ? phase : "?", headerName, header, action ? action : "?", detail);
		else
			Log("PKT", "[%s] %s (%u) action=%s", phase ? phase : "?", headerName, header, action ? action : "?");
	}
	else
	{
		if (detail && detail[0])
			Log("PKT", "[%s] header=%u action=%s | %s", phase ? phase : "?", header, action ? action : "?", detail);
		else
			Log("PKT", "[%s] header=%u action=%s", phase ? phase : "?", header, action ? action : "?");
	}
}

const char* CWarpChannelDebug::PhaseName(BYTE phase)
{
	switch (phase)
	{
	case PHASE_CLOSE: return "PHASE_CLOSE";
	case PHASE_HANDSHAKE: return "PHASE_HANDSHAKE";
	case PHASE_LOGIN: return "PHASE_LOGIN";
	case PHASE_SELECT: return "PHASE_SELECT";
	case PHASE_LOADING: return "PHASE_LOADING";
	case PHASE_GAME: return "PHASE_GAME";
	case PHASE_DEAD: return "PHASE_DEAD";
	case PHASE_DBCLIENT_CONNECTING: return "PHASE_DBCLIENT_CONNECTING";
	case PHASE_DBCLIENT: return "PHASE_DBCLIENT";
	case PHASE_P2P: return "PHASE_P2P";
	case PHASE_AUTH: return "PHASE_AUTH";
	default: return "PHASE_UNKNOWN";
	}
}

void CWarpChannelDebug::LogPhasePacket(BYTE phase, const char* currentPhase, bool directEnter, bool isWarp)
{
	Log("NET-PHASE", "Recv PHASE %s (%u) current=%s directEnter=%d isWarp=%d hasLoadWnd=%d mainVID=%u",
		PhaseName(phase), phase, currentPhase ? currentPhase : "?",
		directEnter ? 1 : 0, isWarp ? 1 : 0, 0, 0);
}

void CWarpChannelDebug::LogPhaseEnter(const char* phaseName, const char* detail)
{
	if (detail && detail[0])
		Log("PHASE-ENTER", "%s | %s", phaseName, detail);
	else
		Log("PHASE-ENTER", "%s", phaseName);
}

void CWarpChannelDebug::LogPhaseLeave(const char* phaseName)
{
	Log("PHASE-LEAVE", "%s", phaseName);
}

void CWarpChannelDebug::LogRenderFrame(bool canRender, bool frameSkip, bool inactiveOpt, const char* detail)
{
	if (!s_bActive)
		return;

	// Steady gameplay after SESSION-END should stay quiet (no render spam).
	if (detail && detail[0] && strstr(detail, "netPhase=Game"))
		return;

	const DWORD now = ELTimer_GetMSec();
	const bool stateChanged = (canRender != s_bLastCanRender) || (frameSkip != s_bLastFrameSkip);
	if (!stateChanged && (now - s_dwLastRenderLogMs) < 250)
		return;

	s_dwLastRenderLogMs = now;
	s_bLastCanRender = canRender;
	s_bLastFrameSkip = frameSkip;

	if (detail && detail[0])
	{
		Log("RENDER", "canRender=%d frameSkip=%d inactiveOpt=%d | %s",
			canRender ? 1 : 0, frameSkip ? 1 : 0, inactiveOpt ? 1 : 0, detail);
	}
	else
	{
		Log("RENDER", "canRender=%d frameSkip=%d inactiveOpt=%d",
			canRender ? 1 : 0, frameSkip ? 1 : 0, inactiveOpt ? 1 : 0);
	}
}

#endif
