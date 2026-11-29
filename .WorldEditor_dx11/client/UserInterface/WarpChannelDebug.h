#pragma once

#ifdef ENABLE_CHANNEL_WARP_DEBUG

class CWarpChannelDebug
{
public:
	static void BeginSession(const char* reason);
	static void EndSession(const char* reason);
	static bool IsActive();

	// Always-on enter-game breadcrumbs (even without BeginSession).
	static void BeginEnterGame(const char* reason);
	static void AlwaysLog(const char* tag, const char* fmt, ...);

	static void Log(const char* tag, const char* fmt, ...);
	static void LogPacket(const char* phase, unsigned header, const char* action, const char* detail = nullptr);
	static void LogPhasePacket(BYTE phase, const char* currentPhase, bool directEnter, bool isWarp);
	static void LogPhaseEnter(const char* phaseName, const char* detail = nullptr);
	static void LogPhaseLeave(const char* phaseName);
	static void LogRenderFrame(bool canRender, bool frameSkip, bool inactiveOpt, const char* detail = nullptr);

	static const char* PhaseName(BYTE phase);
	static const char* HeaderName(unsigned header);

private:
	static void WriteLine(const char* line);

	static bool s_bActive;
	static DWORD s_dwStep;
	static DWORD s_dwSessionStartMs;
	static DWORD s_dwLastRenderLogMs;
	static bool s_bLastCanRender;
	static bool s_bLastFrameSkip;
};

#define WARP_DBG(tag, fmt, ...) CWarpChannelDebug::Log(tag, fmt, ##__VA_ARGS__)
#define WARP_DBG_BEGIN(reason) CWarpChannelDebug::BeginSession(reason)
#define WARP_DBG_END(reason) CWarpChannelDebug::EndSession(reason)
#define LOAD_FLOW_PKT(phase, header, action, detail) CWarpChannelDebug::LogPacket(phase, header, action, detail)
#define ENTER_DBG(tag, fmt, ...) CWarpChannelDebug::AlwaysLog(tag, fmt, ##__VA_ARGS__)
#define ENTER_DBG_BEGIN(reason) CWarpChannelDebug::BeginEnterGame(reason)

#else

#define WARP_DBG(tag, fmt, ...) ((void)0)
#define WARP_DBG_BEGIN(reason) ((void)0)
#define WARP_DBG_END(reason) ((void)0)
#define LOAD_FLOW_PKT(phase, header, action, detail) ((void)0)
#define ENTER_DBG(tag, fmt, ...) ((void)0)
#define ENTER_DBG_BEGIN(reason) ((void)0)

#endif
