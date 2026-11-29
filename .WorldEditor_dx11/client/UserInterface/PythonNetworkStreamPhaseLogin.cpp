#include "StdAfx.h"
#include "PythonNetworkStream.h"
#include "Packet.h"
#include "Test.h"
#include "AccountConnector.h"
#include "PythonPlayerSettingsModule.h"
#include "../eterBase/StartupClientLog.h"
#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif

// Login ---------------------------------------------------------------------------
void CPythonNetworkStream::LoginPhase()
{
	TPacketHeader header;

	while (CheckPacket(&header))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		LOAD_FLOW_PKT("Login", header, "RECV", nullptr);
		WARP_DBG("LOGIN", "directEnter=%d isWarp=%d", __DirectEnterMode_IsSet() ? 1 : 0, __DirectEnterMode_IsWarp() ? 1 : 0);
#endif

		switch (header)
		{
			case HEADER_GC_PHASE:
				if (RecvPhasePacket())
					return;
				break;

			case HEADER_GC_LOGIN_SUCCESS3:
				if (__RecvLoginSuccessPacket3())
					continue;
				break;
			case HEADER_GC_LOGIN_SUCCESS4:
				if (__RecvLoginSuccessPacket4())
					continue;
				break;


			case HEADER_GC_LOGIN_FAILURE:
				if (__RecvLoginFailurePacket())
					return;
				break;

			case HEADER_GC_EMPIRE:
				if (__RecvEmpirePacket())
					continue;
				break;

			case HEADER_GC_LOGIN_KEY:
				if (__RecvLoginKeyPacket())
					continue;
				break;

			case HEADER_GC_PING:
				if (RecvPingPacket())
					continue;
				break;

#ifdef ENABLE_PINGTIME
			case HEADER_GC_PING_RTT:
				if (RecvPingRttPacket())
					continue;
				break;
#endif

			default:
				if (RecvDefaultPacket(header))
					continue;
				break;
		}

#if defined(ENABLE_ENTITY_PRELOADING) || defined(ENABLE_ENTITY_LOADING)
		if (__DirectEnterMode_IsSet() && SkipLoadingPacket(header))
			continue;
#endif

		if (RecvErrorPacket(header))
			continue;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("LOGIN", "STALL break unhandled header=%u", header);
#endif
		break;
	}

#if defined(ENABLE_CLIENT_OPTIMIZATION)
	// Continue full game-race load while user is on login (1 race/frame, with pumps inside).
	CPythonPlayerSettingsModule::ProcessPreloadGameData(1);
#else
	CPythonPlayerSettingsModule::ProcessInitData(1);
	CPythonPlayerSettingsModule::ProcessPreloadGameData(1);
#endif
}

void CPythonNetworkStream::SetLoginPhase()
{
	const char* key = LocaleService_GetSecurityKey();
#ifndef _IMPROVED_PACKET_ENCRYPTION_
	SetSecurityMode(true, key);
#endif

	if ("Login" != m_strPhase)
		m_phaseLeaveFunc.Run();

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	CWarpChannelDebug::LogPhaseEnter("Login",
		__DirectEnterMode_IsSet() ? (__DirectEnterMode_IsWarp() ? "directEnter+warp" : "directEnter") : "normal");
#endif

	Tracen("");
	Tracen("## Network - Login Phase ##");
	Tracen("");

	m_strPhase = "Login";
	STARTUP_LOG_METRICS("SetLoginPhase (client ready — waiting user login/select; NOT engine load)");


	m_phaseProcessFunc.Set(this, &CPythonNetworkStream::LoginPhase);
	m_phaseLeaveFunc.Set(this, &CPythonNetworkStream::__LeaveLoginPhase);

#if !defined(ENABLE_CLIENT_OPTIMIZATION)
	CPythonPlayerSettingsModule::BeginPreloadGameData();
#endif

	m_dwChangingPhaseTime = ELTimer_GetMSec();

	if (__DirectEnterMode_IsSet())
	{
		// Warp reconnect TEA pitfall:
		// Server decrypts the WHOLE TCP read with the current key, then parses.
		// Login2 is handshake-keyed; LoginByKey then SetSecurityKey(client).
		// If DirectEnter (client-keyed) shares that same read, it is decrypted with
		// the handshake key → UNKNOWN HEADER 46 after LAST HEADER 109(56) → PHASE_CLOSE.
		// Never send DirectEnter on warp. SetSelectPhase sends CharacterSelect after
		// PHASE_SELECT, when only client-keyed packets remain on the wire.
		const bool bWarpReconnect = __DirectEnterMode_IsWarp();

#ifdef ENABLE_SEPARATE_AUTH_MASTER
		Tracenf("SetLoginPhase DirectEnter session=%llu login=%s warp=%d",
			(unsigned long long)m_qwSessionId, m_stID.c_str(), bWarpReconnect ? 1 : 0);
		SendLoginPacketNew(m_stID.c_str(), m_stPassword.c_str(), !bWarpReconnect);
#else
		if (0 != m_dwLoginKey)
			SendLoginPacketNew(m_stID.c_str(), m_stPassword.c_str(), !bWarpReconnect);
		else
			SendLoginPacket(m_stID.c_str(), m_stPassword.c_str());
#endif

		if (bWarpReconnect)
			ApplyLoginClientSecurityKeys();

#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("LOGIN", "DirectEnter login sent (warp=%d — no CG_DIRECT_ENTER on warp)",
			bWarpReconnect ? 1 : 0);
#endif

#ifdef FAST_CH_TELEPORT
		// Non-warp DirectEnter (ConnectGameServer) may still hint the slot under the
		// same TEA key Login2 already switched to inside SendLoginPacketNew.
		if (!bWarpReconnect)
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("LOGIN", "FAST_CH_TELEPORT SendDirectEnterPacket slot=%u",
				m_kDirectEnterMode.m_dwChrSlotIndex);
#endif
			if (!SendDirectEnterPacket(m_stID.c_str(), m_stPassword.c_str(), (UINT)m_kDirectEnterMode.m_dwChrSlotIndex))
				Tracen("FAST_CH_TELEPORT: direct-enter hint failed, fallback to legacy select flow");
			__SendInternalBuffer();
		}
#endif

		// Password is kept in memory until warp completes so reconnect can re-login.
		if (!bWarpReconnect)
		{
			ClearLoginInfo();
			CAccountConnector & rkAccountConnector = CAccountConnector::Instance();
			rkAccountConnector.ClearLoginInfo();
		}
	}
	else
	{
#ifdef ENABLE_SEPARATE_AUTH_MASTER
		Tracenf("SetLoginPhase session=%llu login=%s", (unsigned long long)m_qwSessionId, m_stID.c_str());
		SendLoginPacketNew(m_stID.c_str(), m_stPassword.c_str());
#else
		if (0 != m_dwLoginKey)
			SendLoginPacketNew(m_stID.c_str(), m_stPassword.c_str());
		else
			SendLoginPacket(m_stID.c_str(), m_stPassword.c_str());
#endif

		// ��й�ȣ�� �޸𸮿� ��� ���� �ִ� ������ �־, ��� ��� ������ ������ ����
		ClearLoginInfo();
		CAccountConnector & rkAccountConnector = CAccountConnector::Instance();
		rkAccountConnector.ClearLoginInfo();

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_LOGIN], "OnLoginStart", Py_BuildValue("()"));

		__ClearSelectCharacterData();
	}
}

bool CPythonNetworkStream::__RecvEmpirePacket()
{
	TPacketGCEmpire kPacketEmpire;
	if (!Recv(sizeof(kPacketEmpire), &kPacketEmpire))
		return false;

	m_dwEmpireID=kPacketEmpire.bEmpire;
	return true;
}

bool CPythonNetworkStream::__RecvLoginSuccessPacket3()
{
	TPacketGCLoginSuccess3 kPacketLoginSuccess;

	if (!Recv(sizeof(kPacketLoginSuccess), &kPacketLoginSuccess))
		return false;

	for (int i = 0; i<PLAYER_PER_ACCOUNT3; ++i)
	{
		m_akSimplePlayerInfo[i]=kPacketLoginSuccess.akSimplePlayerInformation[i];
		m_adwGuildID[i]=kPacketLoginSuccess.guild_id[i];
		m_astrGuildName[i]=kPacketLoginSuccess.guild_name[i];
	}

	m_kMarkAuth.m_dwHandle=kPacketLoginSuccess.handle;
	m_kMarkAuth.m_dwRandomKey=kPacketLoginSuccess.random_key;
#ifdef ENABLE_WARP_KEY
	SetWarpKey(kPacketLoginSuccess.warp_key);
#endif

	if (__DirectEnterMode_IsSet())
	{
	}
	else
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_SELECT], "Refresh", Py_BuildValue("()"));
	}

	return true;
}

bool CPythonNetworkStream::__RecvLoginSuccessPacket4()
{
	TPacketGCLoginSuccess4 kPacketLoginSuccess;

	if (!Recv(sizeof(kPacketLoginSuccess), &kPacketLoginSuccess))
		return false;

	for (int i = 0; i<PLAYER_PER_ACCOUNT4; ++i)
	{
		m_akSimplePlayerInfo[i]=kPacketLoginSuccess.akSimplePlayerInformation[i];
		m_adwGuildID[i]=kPacketLoginSuccess.guild_id[i];
		m_astrGuildName[i]=kPacketLoginSuccess.guild_name[i];
	}

	m_kMarkAuth.m_dwHandle=kPacketLoginSuccess.handle;
	m_kMarkAuth.m_dwRandomKey=kPacketLoginSuccess.random_key;
#ifdef ENABLE_WARP_KEY
	SetWarpKey(kPacketLoginSuccess.warp_key);
#endif

	if (__DirectEnterMode_IsSet())
	{
	}
	else
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_SELECT], "Refresh", Py_BuildValue("()"));
	}

	return true;
}


bool CPythonNetworkStream::__RecvLoginFailurePacket()
{
	TPacketGCLoginFailure packet_failure;
	if (!Recv(sizeof(TPacketGCLoginFailure), &packet_failure))
		return false;

	if (__DirectEnterMode_IsWarp())
	{
		m_bHasWarpReconnectTarget = FALSE;
		m_bWarpReconnectScheduled = FALSE;
		m_dwWarpReconnectAttempt = 0;
		m_bDeferredLeaveGamePhase = FALSE;
		__DirectEnterMode_Initialize();

		if (m_poHandler)
		{
			PyCallClassMemberFunc(m_poHandler, "HideLoadingCoverInstant", Py_BuildValue("(i)", 1));
			PyCallClassMemberFunc(m_poHandler, "_ResetLoginTransitionFlags", Py_BuildValue("()"));
		}
	}

	if (m_poHandler)
		PyCallClassMemberFunc(m_poHandler, "OnLoginFailure", Py_BuildValue("(s)", packet_failure.szStatus));
	else if (m_apoPhaseWnd[PHASE_WINDOW_LOGIN])
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_LOGIN], "OnLoginFailure", Py_BuildValue("(s)", packet_failure.szStatus));

#ifdef _DEBUG
	Tracef(" RecvLoginFailurePacket : [%s]\n", packet_failure.szStatus);
#endif
	return true;
}

bool CPythonNetworkStream::SendDirectEnterPacket(const char* c_szID, const char* c_szPassword, UINT uChrSlot)
{
	TPacketCGDirectEnter kPacketDirectEnter;
	kPacketDirectEnter.bHeader=HEADER_CG_DIRECT_ENTER;
	kPacketDirectEnter.index=uChrSlot;
	strncpy(kPacketDirectEnter.login, c_szID, ID_MAX_NUM);
	strncpy(kPacketDirectEnter.passwd, c_szPassword, PASS_MAX_NUM);

	if (!Send(sizeof(kPacketDirectEnter), &kPacketDirectEnter))
	{
		Tracen("SendDirectEnter");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendLoginPacket(const char* c_szName, const char* c_szPassword)
{
	TPacketCGLogin LoginPacket;
	LoginPacket.header = HEADER_CG_LOGIN;

	strncpy(LoginPacket.name, c_szName, sizeof(LoginPacket.name)-1);
	strncpy(LoginPacket.pwd, c_szPassword, sizeof(LoginPacket.pwd)-1);

	LoginPacket.name[ID_MAX_NUM]='\0';
	LoginPacket.pwd[PASS_MAX_NUM]='\0';

	if (!Send(sizeof(LoginPacket), &LoginPacket))
	{
		Tracen("SendLogin Error");
		return false;
	}

	return SendSequence();
}

void CPythonNetworkStream::ApplyLoginClientSecurityKeys()
{
#ifndef _IMPROVED_PACKET_ENCRYPTION_
	extern DWORD g_adwEncryptKey[4];
	extern DWORD g_adwDecryptKey[4];
	SetSecurityMode(true, (const char *) g_adwEncryptKey, (const char *) g_adwDecryptKey);
#endif
}

bool CPythonNetworkStream::SendLoginPacketNew(const char * c_szName, const char * c_szPassword, bool bSwitchToClientKeys)
{
	TPacketCGLogin2 LoginPacket;
	LoginPacket.header = HEADER_CG_LOGIN2;
#ifdef ENABLE_SEPARATE_AUTH_MASTER
	LoginPacket.qwSessionId = m_qwSessionId;
#else
	LoginPacket.login_key = m_dwLoginKey;
#endif

	strncpy(LoginPacket.name, c_szName, sizeof(LoginPacket.name)-1);
	LoginPacket.name[ID_MAX_NUM]='\0';

#ifndef ENABLE_SEPARATE_AUTH_MASTER
#ifdef ENABLE_WARP_KEY
	if (!HasWarpKey())
	{
		Tracen("SendLoginPacketNew: missing warp_key");
		return false;
	}

	{
		TPacketCGWarpKey kWarpKeyPacket;
		kWarpKeyPacket.header = HEADER_CG_WARP_KEY;
		memcpy(kWarpKeyPacket.warp_key, m_warp_key, sizeof(kWarpKeyPacket.warp_key));

		if (!Send(sizeof(kWarpKeyPacket), &kWarpKeyPacket))
		{
			Tracen("SendLogin WarpKey Error");
			return false;
		}
	}
#endif
#endif

	extern DWORD g_adwEncryptKey[4];
	extern DWORD g_adwDecryptKey[4];
	for (DWORD i = 0; i < 4; ++i)
		LoginPacket.adwClientKey[i] = g_adwEncryptKey[i];

	if (!Send(sizeof(LoginPacket), &LoginPacket))
	{
		Tracen("SendLogin Error");
		return false;
	}

	if (!SendSequence())
	{
		Tracen("SendLogin Error");
		return false;
	}

	__SendInternalBuffer();

	if (bSwitchToClientKeys)
		ApplyLoginClientSecurityKeys();
	return true;
}

bool CPythonNetworkStream::__RecvLoginKeyPacket()
{
	TPacketGCLoginKey kLoginKeyPacket;
	if (!Recv(sizeof(TPacketGCLoginKey), &kLoginKeyPacket))
		return false;

	m_dwLoginKey = kLoginKeyPacket.dwLoginKey;
	m_isWaitLoginKey = FALSE;

	return true;
}
