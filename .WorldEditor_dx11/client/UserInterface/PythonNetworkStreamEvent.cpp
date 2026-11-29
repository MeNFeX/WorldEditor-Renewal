#include "StdAfx.h"
#include "PythonNetworkStream.h"
#include "../eterBase/Timer.h"
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
#include "BadgeNotificationManager.h"
#endif
#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif

void CPythonNetworkStream::OnConnectSuccess()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	if (!CWarpChannelDebug::IsActive())
		CWarpChannelDebug::BeginSession("connect");
	WARP_DBG("NET", "OnConnectSuccess c++_phase=%s directEnter=%d isWarp=%d",
		m_strPhase.c_str(), __DirectEnterMode_IsSet() ? 1 : 0, __DirectEnterMode_IsWarp() ? 1 : 0);
#endif
	if (__DirectEnterMode_IsWarp())
		m_dwChangingPhaseTime = ELTimer_GetMSec();
	CNetworkStream::OnConnectSuccess();
}

void CPythonNetworkStream::OnConnectFailure()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("NET", "OnConnectFailure c++_phase=%s directEnter=%d isWarp=%d",
		m_strPhase.c_str(), __DirectEnterMode_IsSet() ? 1 : 0, __DirectEnterMode_IsWarp() ? 1 : 0);
#endif
	if (__DirectEnterMode_IsSet() && m_bHasWarpReconnectTarget)
	{
		if (__DirectEnterMode_IsWarp() && __ScheduleWarpReconnect(200))
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("NET", "OnConnectFailure during warp -> scheduled reconnect");
#endif
			return;
		}

		if (!__DirectEnterMode_IsWarp() &&
			(m_strPhase == "Select" || m_strPhase == "Loading" || m_strPhase == "HandShake" || m_strPhase == "Login") &&
			__ScheduleWarpReconnect(300))
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("NET", "OnConnectFailure during directEnter -> scheduled reconnect");
#endif
			return;
		}
	}

	if (__DirectEnterMode_IsSet())
	{
		ClosePhase();
	}
	else
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_LOGIN], "OnConnectFailure", Py_BuildValue("()"));
	}
}

void CPythonNetworkStream::OnRemoteDisconnect()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("NET", "OnRemoteDisconnect c++_phase=%s directEnter=%d isWarp=%d",
		m_strPhase.c_str(), __DirectEnterMode_IsSet() ? 1 : 0, __DirectEnterMode_IsWarp() ? 1 : 0);
#endif

	if (__DirectEnterMode_IsSet() && m_bHasWarpReconnectTarget)
	{
		if (__DirectEnterMode_IsWarp() && __ScheduleWarpReconnect(200))
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("NET", "OnRemoteDisconnect during warp -> scheduled reconnect (no login kick)");
#endif
			return;
		}

		if (!__DirectEnterMode_IsWarp() &&
			(m_strPhase == "Select" || m_strPhase == "Loading" || m_strPhase == "HandShake" || m_strPhase == "Login") &&
			__ScheduleWarpReconnect(300))
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("NET", "OnRemoteDisconnect during directEnter -> scheduled reconnect (no login kick)");
#endif
			return;
		}
	}

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("NET", "OnRemoteDisconnect -> Python SetLoginPhase (calls net.Disconnect!)");
#endif
	if (m_poHandler)
		PyCallClassMemberFunc(m_poHandler, "SetLoginPhase", Py_BuildValue("()"));
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
	static auto& badge_notification_manager = CBadgeNotificationManager::Instance();
	badge_notification_manager.Reset();
#endif
}

void CPythonNetworkStream::OnDisconnect()
{
}

/////////////////////////////////////////////////////////////////////////////////////////////////////////
// Main Game
void CPythonNetworkStream::OnScriptEventStart(int iSkin, int iIndex)
{
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OpenQuestWindow", Py_BuildValue("(ii)", iSkin, iIndex));
}