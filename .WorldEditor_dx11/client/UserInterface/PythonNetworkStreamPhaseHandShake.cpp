#include "StdAfx.h"

#include "PythonNetworkStream.h"

#include "PythonApplication.h"

#include "Packet.h"

#include "../eterPack/EterPackManager.h"
#include "../eterBase/StepTimer.h"
#include "../eterBase/Timer.h"

#ifdef ENABLE_CHANNEL_WARP_DEBUG

#include "WarpChannelDebug.h"

#endif


void CPythonNetworkStream::__SendHandShakeEcho(bool bIsRetry)
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("HANDSHAKE", "Send CG_HANDSHAKE echo retry=%d secMode=%d pending=%d handshake=%u",
		bIsRetry ? 1 : 0, IsSecurityMode() ? 1 : 0, GetPendingSendSize(), m_HandshakeData.dwHandshake);
#endif

	// Channel warp reconnects with a fresh socket; always drop stale cipher/send state.
	if (bIsRetry || __DirectEnterMode_IsWarp())
	{
		ResetSecurityMode();
		ClearPendingSendBuffer();
	}

	if (!Send(sizeof(m_HandshakeData), &m_HandshakeData))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("HANDSHAKE", "Send failed handshake=%u", m_HandshakeData.dwHandshake);
#endif
		return;
	}

	FlushSendBuffer();
}

void CPythonNetworkStream::__ScheduleWarpConnect(DWORD dwDelayMs)
{
	m_bHandShakeAwaitingReply = FALSE;
	m_dwHandShakeRetryCount = 0;
	m_dwHandShakeEchoTime = 0;
	m_bWarpReconnectScheduled = TRUE;
	m_dwWarpReconnectAt = ELTimer_GetMSec() + dwDelayMs;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("WARP-PKT", "Schedule warp connect in %ums to 0x%08X:%u",
		dwDelayMs, m_dwWarpReconnectAddr, m_wWarpReconnectPort);
#endif
}

bool CPythonNetworkStream::__ScheduleWarpReconnect(DWORD dwDelayMs)
{
	// Dense return can need more TCP retries after LeaveGamePhase wipe + map load.
	if (!m_bHasWarpReconnectTarget || m_dwWarpReconnectAttempt >= 8)
		return false;

	++m_dwWarpReconnectAttempt;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("HANDSHAKE", "Schedule warp reconnect #%u in %ums to 0x%08X:%u",
		m_dwWarpReconnectAttempt, dwDelayMs, m_dwWarpReconnectAddr, m_wWarpReconnectPort);
#endif

	m_bHandShakeAwaitingReply = FALSE;
	m_dwHandShakeRetryCount = 0;
	m_dwHandShakeEchoTime = 0;
	m_bWarpReconnectScheduled = FALSE;

	Disconnect();
	ResetSecurityMode();
	ClearPendingSendBuffer();
	ClearRecvBuffer();

	if (m_strPhase != "HandShake" && m_strPhase != "OffLine")
	{
		m_strPhase = "OffLine";
		m_phaseProcessFunc.Set(this, &CPythonNetworkStream::OffLinePhase);
		m_phaseLeaveFunc.Set(this, &CPythonNetworkStream::__LeaveOfflinePhase);
	}

	m_bWarpReconnectScheduled = TRUE;
	m_dwWarpReconnectAt = ELTimer_GetMSec() + dwDelayMs;
	return true;
}

void CPythonNetworkStream::ProcessWarpReconnectSchedule()
{
	if (!m_bWarpReconnectScheduled)
		return;

	if (ELTimer_GetMSec() < m_dwWarpReconnectAt)
		return;

	m_bWarpReconnectScheduled = FALSE;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("WARP-RECONNECT", "Connect now to 0x%08X:%u",
		m_dwWarpReconnectAddr, m_wWarpReconnectPort);
#endif

	if (__DirectEnterMode_IsWarp() && m_poHandler && !HasLoadingPhaseWindow())
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("WARP-RECONNECT", "SetLoadingPhase(isWarp=1) - no loading window yet");
#endif
		PyCallClassMemberFunc(m_poHandler, "SetLoadingPhase", Py_BuildValue("(i)", 1));
	}
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	else if (__DirectEnterMode_IsWarp())
	{
		WARP_DBG("WARP-RECONNECT", "skip SetLoadingPhase - loading window already active");
	}
#endif

	Connect(m_dwWarpReconnectAddr, m_wWarpReconnectPort);
}

// HandShake ---------------------------------------------------------------------------

void CPythonNetworkStream::HandShakePhase()

{

	TPacketHeader header;



	while (CheckPacket(&header))

	{

#ifdef ENABLE_CHANNEL_WARP_DEBUG

		LOAD_FLOW_PKT("HandShake", header, "RECV", nullptr);

#endif



		switch (header)

		{

			case HEADER_GC_PHASE:

				m_bHandShakeAwaitingReply = FALSE;
				if (!__DirectEnterMode_IsSet())
				{
					m_bHasWarpReconnectTarget = FALSE;
					m_dwWarpReconnectAttempt = 0;
				}

				if (RecvPhasePacket())

					return;

				break;



			case HEADER_GC_BINDUDP:

			{

				TPacketGCBindUDP BindUDP;

				if (!Recv(sizeof(TPacketGCBindUDP), &BindUDP))

					return;

				continue;

			}



			case HEADER_GC_HANDSHAKE:

			{

				// Initial connect: echo HEADER_CG_HANDSHAKE (0xff). CInputHandshake does not

				// accept CG_TIME_SYNC; RecvHandshakePacket() is for Select/Game resync only.

				TPacketGCHandshake kHandshakeData;

				if (!Recv(sizeof(kHandshakeData), &kHandshakeData))

					return;



				Tracenf("HANDSHAKE RECV %u %d handshake=%u", kHandshakeData.dwTime, kHandshakeData.lDelta, kHandshakeData.dwHandshake);



				ELTimer_SetServerMSec(kHandshakeData.dwTime + kHandshakeData.lDelta);



				kHandshakeData.dwTime = kHandshakeData.dwTime + kHandshakeData.lDelta + kHandshakeData.lDelta;

				kHandshakeData.lDelta = 0;

				kHandshakeData.header = HEADER_CG_HANDSHAKE;



				Tracenf("HANDSHAKE SEND %u handshake=%u", kHandshakeData.dwTime, kHandshakeData.dwHandshake);



				m_HandshakeData = kHandshakeData;

				m_bHandShakeAwaitingReply = TRUE;

				m_dwHandShakeEchoTime = ELTimer_GetMSec();

				m_dwHandShakeRetryCount = 0;

				__SendHandShakeEcho(false);

				CTimer::Instance().SetBaseTime();
				DX::StepTimer::instance().ResetElapsedTime();
				CTimer::Instance().SyncFromStepTimer();

#ifdef ENABLE_CHANNEL_WARP_DEBUG
				WARP_DBG("HANDSHAKE", "HandShakePhase -> sent CG_HANDSHAKE echo handshake=%u", m_HandshakeData.dwHandshake);
#endif

				continue;

			}



			case HEADER_GC_HANDSHAKE_OK:

				m_bHandShakeAwaitingReply = FALSE;

				if (RecvHandshakeOKPacket())

					continue;

				break;



			case HEADER_GC_PING:

				if (RecvPingPacket())

					continue;

				break;



#ifdef _IMPROVED_PACKET_ENCRYPTION_

			case HEADER_GC_KEY_AGREEMENT:

				m_bHandShakeAwaitingReply = FALSE;

				if (RecvKeyAgreementPacket())

					continue;

				break;



			case HEADER_GC_KEY_AGREEMENT_COMPLETED:

				if (RecvKeyAgreementCompletedPacket())

					continue;

				break;

#endif

		}



		RecvErrorPacket(header);

#ifdef ENABLE_CHANNEL_WARP_DEBUG

		WARP_DBG("HANDSHAKE", "STALL break unhandled header=%u", header);

#endif

		break;

	}



	if (!m_bHandShakeAwaitingReply)
	{
		// Warp reconnect is online but the destination core never sent a handshake.
		// Without this the loading cover stays up (GamePhase no longer owns the socket).
		if (__DirectEnterMode_IsWarp() && m_bHasWarpReconnectTarget && !m_bWarpReconnectScheduled && IsOnline())
		{
			const DWORD dwAge = ELTimer_GetMSec() - m_dwChangingPhaseTime;
			if (dwAge >= 5000)
			{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
				WARP_DBG("HANDSHAKE", "No GC_HANDSHAKE for %ums after warp connect", dwAge);
#endif
				if (!__ScheduleWarpReconnect(200))
					ClosePhase();
			}
		}
		return;
	}

	if (m_bWarpReconnectScheduled)

		return;



	const DWORD dwNow = ELTimer_GetMSec();

	const DWORD dwElapsed = dwNow - m_dwHandShakeEchoTime;



	const DWORD dwRetryIntervalMs = __DirectEnterMode_IsWarp() ? 200 : 400;
	const DWORD dwMaxRetries = __DirectEnterMode_IsWarp() ? 4 : 16;

	if (dwElapsed >= dwRetryIntervalMs && m_dwHandShakeRetryCount < dwMaxRetries)

	{

		++m_dwHandShakeRetryCount;

		m_dwHandShakeEchoTime = dwNow;



#ifdef ENABLE_CHANNEL_WARP_DEBUG

		WARP_DBG("HANDSHAKE", "Resend CG_HANDSHAKE echo #%u (awaiting %ums) handshake=%u",
			m_dwHandShakeRetryCount, dwElapsed, m_HandshakeData.dwHandshake);
#endif

		__SendHandShakeEcho(true);
	}
	else if (dwElapsed >= 700 && m_dwHandShakeRetryCount >= 1 && __DirectEnterMode_IsWarp() && m_bHasWarpReconnectTarget)
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("HANDSHAKE", "No handshake progress after %ums -> warp reconnect", dwElapsed);
#endif

		m_bHandShakeAwaitingReply = FALSE;

		if (!__ScheduleWarpReconnect(200))
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("HANDSHAKE", "Warp reconnect exhausted -> ClosePhase");
#endif
			ClosePhase();
		}
	}
	else if (dwElapsed >= 2000 && __DirectEnterMode_IsWarp())
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("HANDSHAKE", "STALL timeout 2s awaiting handshake reply");
#endif

		m_bHandShakeAwaitingReply = FALSE;

		if (!__ScheduleWarpReconnect(200))
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("HANDSHAKE", "Warp reconnect exhausted -> ClosePhase");
#endif
			ClosePhase();
		}
	}
}



void CPythonNetworkStream::SetHandShakePhase()

{

	if ("HandShake"!=m_strPhase)

	{

		if (__DirectEnterMode_IsSet() && __DirectEnterMode_IsWarp() && m_strPhase == "Game")
		{
			// RecvWarpPacket already wiped the world. Do NOT re-arm deferred leave
			// (that kept teardown active through Loading entity spawn) and do NOT
			// call LeaveGamePhase again (double Destroy).
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("PHASE", "HandShake: warp from Game — world already left at GC_WARP");
#endif
		}
		else
		{
			m_phaseLeaveFunc.Run();
		}

	}



#ifdef ENABLE_CHANNEL_WARP_DEBUG

	CWarpChannelDebug::LogPhaseEnter("HandShake",

		m_bDeferredLeaveGamePhase ? "channel warp - world kept until Loading" : "normal");

#endif



	Tracen("");

	Tracen("## Network - Hand Shake Phase ##");

	Tracen("");



	m_strPhase = "HandShake";


	ResetSecurityMode();

	m_bHandShakeAwaitingReply = FALSE;

	m_dwHandShakeEchoTime = 0;

	m_dwHandShakeRetryCount = 0;



	m_dwChangingPhaseTime = ELTimer_GetMSec();

	m_phaseProcessFunc.Set(this, &CPythonNetworkStream::HandShakePhase);

	m_phaseLeaveFunc.Set(this, &CPythonNetworkStream::__LeaveHandshakePhase);



	SetGameOnline();



	if (__DirectEnterMode_IsSet())

	{

		// None

	}

	else

	{

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_LOGIN], "OnHandShake", Py_BuildValue("()"));

	}

}



bool CPythonNetworkStream::RecvHandshakePacket()

{

	TPacketGCHandshake kHandshakeData;

	if (!Recv(sizeof(TPacketGCHandshake), &kHandshakeData))

		return false;



	Tracenf("HANDSHAKE RECV %u %d", kHandshakeData.dwTime, kHandshakeData.lDelta);



	m_kServerTimeSync.m_dwChangeServerTime = kHandshakeData.dwTime + kHandshakeData.lDelta;

	m_kServerTimeSync.m_dwChangeClientTime = ELTimer_GetMSec();



	kHandshakeData.dwTime = kHandshakeData.dwTime + kHandshakeData.lDelta + kHandshakeData.lDelta;

	kHandshakeData.lDelta = 0;



	Tracenf("HANDSHAKE SEND %u", kHandshakeData.dwTime);



	kHandshakeData.header = HEADER_CG_TIME_SYNC;

	if (!Send(sizeof(TPacketGCHandshake), &kHandshakeData))

	{

		assert(!"Failed Sending Handshake");

		return false;

	}



	SendSequence();



#ifdef ENABLE_CHANNEL_WARP_DEBUG

	WARP_DBG("HANDSHAKE", "RecvHandshakePacket -> sent CG_TIME_SYNC");

#endif



	return true;

}



bool CPythonNetworkStream::RecvHandshakeOKPacket()

{

	TPacketGCBlank kBlankPacket;

	if (!Recv(sizeof(TPacketGCBlank), &kBlankPacket))

		return false;



	DWORD dwDelta=ELTimer_GetMSec()-m_kServerTimeSync.m_dwChangeClientTime;

	ELTimer_SetServerMSec(m_kServerTimeSync.m_dwChangeServerTime+dwDelta);



	Tracenf("HANDSHAKE OK RECV %u %u", m_kServerTimeSync.m_dwChangeServerTime, dwDelta);



#ifdef ENABLE_CHANNEL_WARP_DEBUG

	WARP_DBG("HANDSHAKE", "RecvHandshakeOKPacket delta=%u", dwDelta);

#endif



#ifdef ENABLE_TARGET_PING

	if (dwDelta > 0 && dwDelta < 10000)

	{

		CPythonApplication::Instance().SetConnectionPing(dwDelta);

		SendReportPingPacket(dwDelta);

	}

#endif



	return true;

}



#ifdef _IMPROVED_PACKET_ENCRYPTION_

bool CPythonNetworkStream::RecvKeyAgreementPacket()

{

	TPacketKeyAgreement packet;

	if (!Recv(sizeof(packet), &packet))

	{

		return false;

	}



	Tracenf("KEY_AGREEMENT RECV %u", packet.wDataLength);



	TPacketKeyAgreement packetToSend;

	size_t dataLength = TPacketKeyAgreement::MAX_DATA_LEN;

	size_t agreedLength = Prepare(packetToSend.data, &dataLength);

	if (agreedLength == 0)

	{

		// 초기화 실패

		Disconnect();

		return false;

	}

	assert(dataLength <= TPacketKeyAgreement::MAX_DATA_LEN);



	if (Activate(packet.wAgreedLength, packet.data, packet.wDataLength))

	{

		// Key agreement 성공, 응답 전송

		packetToSend.bHeader = HEADER_CG_KEY_AGREEMENT;

		packetToSend.wAgreedLength = (WORD)agreedLength;

		packetToSend.wDataLength = (WORD)dataLength;



		if (!Send(sizeof(packetToSend), &packetToSend))

		{

			assert(!"Failed Sending KeyAgreement");

			return false;

		}

		Tracenf("KEY_AGREEMENT SEND %u", packetToSend.wDataLength);

	}

	else

	{

		// 키 협상 실패

		Disconnect();

		return false;

	}

	return true;

}



bool CPythonNetworkStream::RecvKeyAgreementCompletedPacket()

{

	TPacketKeyAgreementCompleted packet;

	if (!Recv(sizeof(packet), &packet))

	{

		return false;

	}



	Tracenf("KEY_AGREEMENT_COMPLETED RECV");



	ActivateCipher();



	return true;

}

#endif // _IMPROVED_PACKET_ENCRYPTION_

