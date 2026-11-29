#include "StdAfx.h"
#include "PythonNetworkStream.h"
#include "Packet.h"
#include "PythonPlayerSettingsModule.h"
#include "PythonCharacterManager.h"
#include "../EffectLib/EffectManager.h"
#include "../GameLib/FlyingObjectManager.h"
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
#include "BadgeNotificationManager.h"
#endif
#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif
#include "../EterGrnLib/GrannyState.h"
extern DWORD g_adwEncryptKey[4];
extern DWORD g_adwDecryptKey[4];

// Select Character ---------------------------------------------------------------------------
void CPythonNetworkStream::SetSelectPhase()
{
	if ("Select" != m_strPhase)
		m_phaseLeaveFunc.Run();

	// Keep DirectEnter for cross-core enter from character select (ConnectGameServer, isWarp=0).
	// Old code cleared ALL non-warp DirectEnter here → first Start showed loading then
	// bounced back to select; second Start worked because loginPort already matched mapPort.
	// Only clear when arriving from Game (logout / phase_select) so we don't auto-reenter.
	if (("Game" == m_strPhase) && !__DirectEnterMode_IsWarp())
		__DirectEnterMode_Initialize();

	// Change-character / logout→select: leftover VS_INST SkipCS made intro PC vanish.
	__DetachDensePackTrackers();
	if (m_bDeferredLeaveGamePhase)
	{
		__LeaveGamePhase();
		m_bDeferredLeaveGamePhase = FALSE;
	}
	else
	{
		// Always wipe actors on Select enter — Game leftovers at origin pile into
		// the intro preview (multi-mesh clump) and dangling main → warp/select AV.
		CPythonCharacterManager::Instance().DeleteAllInstances();
#ifdef ENABLE_ENTITY_LOADING
		CPythonCharacterManager::Instance().ClearEntityMap();
#endif
		CFlyingManager::Instance().DeleteAllInstances();
		CEffectManager::Instance().DeleteAllInstances();
	}

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	CWarpChannelDebug::LogPhaseEnter("Select",
		__DirectEnterMode_IsSet() ? "will call Python SetLoadingPhase if directEnter" : "normal select UI");
#endif

	Tracen("");
	Tracen("## Network - Select Phase ##");
	Tracen("");

	m_strPhase = "Select";

	m_dwMainActorVID = 0;
	m_isStartGame = FALSE;
	m_bPendingMainCharacterLoad = FALSE;
	m_lPendingMainCharacterX = 0;
	m_lPendingMainCharacterY = 0;
	ClearLoadingPhaseWindow();

#ifndef _IMPROVED_PACKET_ENCRYPTION_
	SetSecurityMode(true, (const char *) g_adwEncryptKey, (const char *) g_adwDecryptKey);
#endif

	m_dwChangingPhaseTime = ELTimer_GetMSec();
	m_phaseProcessFunc.Set(this, &CPythonNetworkStream::SelectPhase);
	m_phaseLeaveFunc.Set(this, &CPythonNetworkStream::__LeaveSelectPhase);

	// Select: intro motions + name colors sunt deja in Load() din appCreate.
	// Nu mai bloca thread-ul cu LoadInitData sync aici.
	
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
	static auto& badge_notification_manager = CBadgeNotificationManager::Instance();
	badge_notification_manager.Reset();
#endif

	if (__DirectEnterMode_IsSet())
	{
		if (__DirectEnterMode_IsWarp())
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("SELECT", "DirectEnter channel warp: ensure LoadingWindow slot=%u hasLoadWnd=%d",
				m_kDirectEnterMode.m_dwChrSlotIndex, HasLoadingPhaseWindow() ? 1 : 0);
#endif
			if (m_poHandler)
				PyCallClassMemberFunc(m_poHandler, "SetLoadingPhase", Py_BuildValue("(i)", 1));
		}
		else
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("SELECT", "DirectEnter -> Python SetLoadingPhase(isWarp=0) + SendSelectCharacter slot=%u",
				m_kDirectEnterMode.m_dwChrSlotIndex);
#endif
			PyCallClassMemberFunc(m_poHandler, "SetLoadingPhase", Py_BuildValue("(i)", 0));
		}

		BYTE bySelectedChar = (BYTE)m_kDirectEnterMode.m_dwChrSlotIndex;
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("SELECT", "SendSelectCharacterPacket slot=%u isWarp=%d", bySelectedChar, __DirectEnterMode_IsWarp() ? 1 : 0);
#endif
		SendSelectCharacterPacket(bySelectedChar);
	}
	else
	{
		if (IsSelectedEmpire())
		{
			PyCallClassMemberFunc(m_poHandler, "SetSelectCharacterPhase", Py_BuildValue("()"));
			GrannyState::Instance().SetIntroPhaseCharacterRender(true);
			GrannyState::Instance().PrepareForStandaloneCharacterRender();
			if (m_apoPhaseWnd[PHASE_WINDOW_SELECT])
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_SELECT], "Refresh", Py_BuildValue("()"));
		}
		else
			PyCallClassMemberFunc(m_poHandler, "SetSelectEmpirePhase", Py_BuildValue("()"));
	}
}

void CPythonNetworkStream::SelectPhase()
{
	TPacketHeader header;

	while (CheckPacket(&header))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		LOAD_FLOW_PKT("Select", header, "RECV", nullptr);
		WARP_DBG("SELECT", "directEnter=%d isWarp=%d mainVID=%u",
			__DirectEnterMode_IsSet() ? 1 : 0, __DirectEnterMode_IsWarp() ? 1 : 0, m_dwMainActorVID);
#endif

		switch (header)
		{
			case HEADER_GC_PHASE:
				if (RecvPhasePacket())
					return;
				break;

			case HEADER_GC_EMPIRE:
				if (__RecvEmpirePacket())
					continue;
				break;

			case HEADER_GC_LOGIN_SUCCESS3:
				if (__RecvLoginSuccessPacket3())
					continue;
				break;

			case HEADER_GC_LOGIN_SUCCESS4:
				if (__RecvLoginSuccessPacket4())
					continue;
				break;


			case HEADER_GC_PLAYER_CREATE_SUCCESS:
				if (__RecvPlayerCreateSuccessPacket())
					continue;
				break;

			case HEADER_GC_PLAYER_CREATE_FAILURE:
				if (__RecvPlayerCreateFailurePacket())
					continue;
				break;

			case HEADER_GC_PLAYER_DELETE_WRONG_SOCIAL_ID:
				if (__RecvPlayerDestroyFailurePacket())
					continue;
				break;

			case HEADER_GC_PLAYER_DELETE_SUCCESS:
				if (__RecvPlayerDestroySuccessPacket())
					continue;
				break;

			case HEADER_GC_CHANGE_NAME:
				if (__RecvChangeName())
					continue;
				break;

			case HEADER_GC_HANDSHAKE:
				RecvHandshakePacket();
				continue;

			case HEADER_GC_HANDSHAKE_OK:
				RecvHandshakeOKPacket();
				continue;

#ifdef _IMPROVED_PACKET_ENCRYPTION_
			case HEADER_GC_KEY_AGREEMENT:
				RecvKeyAgreementPacket();
				continue;

			case HEADER_GC_KEY_AGREEMENT_COMPLETED:
				RecvKeyAgreementCompletedPacket();
				continue;
#endif

			case HEADER_GC_PLAYER_POINT_CHANGE:
			{
				TPacketGCPointChange PointChange;
				Recv(sizeof(TPacketGCPointChange), &PointChange);
				continue;
			}

			///////////////////////////////////////////////////////////////////////////////////////////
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

			case HEADER_GC_MAIN_CHARACTER:
				if (__DirectEnterMode_IsSet())
				{
					PromoteToLoadingPhaseProcess();
					if (RecvMainCharacter())
						return;
				}
				break;

			case HEADER_GC_MAIN_CHARACTER2_EMPIRE:
				if (__DirectEnterMode_IsSet())
				{
					PromoteToLoadingPhaseProcess();
					if (RecvMainCharacter2_EMPIRE())
						return;
				}
				break;

			case HEADER_GC_MAIN_CHARACTER3_BGM:
				if (__DirectEnterMode_IsSet())
				{
					PromoteToLoadingPhaseProcess();
					if (RecvMainCharacter3_BGM())
						return;
				}
				break;

			case HEADER_GC_MAIN_CHARACTER4_BGM_VOL:
				if (__DirectEnterMode_IsSet())
				{
					PromoteToLoadingPhaseProcess();
					if (RecvMainCharacter4_BGM_VOL())
						return;
				}
				break;

#ifdef ENABLE_ENTITY_PRELOADING
			case HEADER_GC_PRELOAD_ENTITIES:
				if (__DirectEnterMode_IsSet())
				{
					PromoteToLoadingPhaseProcess();
					if (RecvPreloadEntitiesPacket())
						continue;
				}
				break;
#endif
#ifdef ENABLE_ENTITY_LOADING
			case HEADER_GC_ENTITY:
				if (__DirectEnterMode_IsSet())
				{
					PromoteToLoadingPhaseProcess();
					if (RecvEntity())
						continue;
				}
				break;
#endif
		}

#if defined(ENABLE_ENTITY_PRELOADING) || defined(ENABLE_ENTITY_LOADING)
		if (__DirectEnterMode_IsSet() && SkipLoadingPacket(header))
			continue;
#endif

		if (RecvErrorPacket(header))
			continue;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("SELECT", "STALL break unhandled header=%u", header);
#endif
		break;
	}

	// Nu ProcessPreloadGameData pe Select - blocheaza animatiile caracterelor.
}

bool CPythonNetworkStream::SendSelectEmpirePacket(DWORD dwEmpireID)
{
	TPacketCGEmpire kPacketEmpire;
	kPacketEmpire.bHeader=HEADER_CG_EMPIRE;
	kPacketEmpire.bEmpire=dwEmpireID;

	if (!Send(sizeof(kPacketEmpire), &kPacketEmpire))
	{
		Tracen("SendSelectEmpirePacket - Error");
		return false;
	}

	SetEmpireID(dwEmpireID);
	return SendSequence();
}

bool CPythonNetworkStream::SendSelectCharacterPacket(BYTE Index)
{
	TPacketCGSelectCharacter SelectCharacterPacket;

	SelectCharacterPacket.header = HEADER_CG_PLAYER_SELECT;
	SelectCharacterPacket.player_index = Index;

	if (!Send(sizeof(TPacketCGSelectCharacter), &SelectCharacterPacket))
	{
		Tracen("SendSelectCharacterPacket - Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendDestroyCharacterPacket(BYTE index, const char * szPrivateCode)
{
    TPacketCGDestroyCharacter DestroyCharacterPacket;

	DestroyCharacterPacket.header = HEADER_CG_PLAYER_DESTROY;
	DestroyCharacterPacket.index = index;
	strncpy(DestroyCharacterPacket.szPrivateCode, szPrivateCode, PRIVATE_CODE_LENGTH-1);

	if (!Send(sizeof(TPacketCGDestroyCharacter), &DestroyCharacterPacket))
	{
		Tracen("SendDestroyCharacterPacket");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendChangeCharacterHairPacket(BYTE index, int hairIndex)
{
	TPacketCGChangeCharacterHair packet{};
	packet.header = HEADER_CG_PLAYER_HAIR_CHANGE;
	packet.index = index;
	packet.hairIndex = hairIndex;

	// Pastreaza frizura local pe slot — altfel la re-select in aceeasi sesiune revine la vechea valoare.
	if (index < PLAYER_PER_ACCOUNT4)
		m_akSimplePlayerInfo[index].wHairPart = (DWORD)hairIndex;
		m_akSimplePlayerInfo[index].wHairBasePart = (DWORD)hairIndex;

	if (!Send(sizeof(TPacketCGChangeCharacterHair), &packet))
	{
		Tracen("SendChangeCharacterHairPacket");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendCreateCharacterPacket(BYTE index, const char *name, BYTE job, BYTE shape, BYTE byCON, BYTE byINT, BYTE bySTR, BYTE byDEX)
{
	TPacketCGCreateCharacter createCharacterPacket;

	createCharacterPacket.header = HEADER_CG_PLAYER_CREATE;
	createCharacterPacket.index = index;
	strncpy(createCharacterPacket.name, name, CHARACTER_NAME_MAX_LEN);
	createCharacterPacket.job = job;
	createCharacterPacket.shape = shape;
	createCharacterPacket.CON = byCON;
	createCharacterPacket.INT = byINT;
	createCharacterPacket.STR = bySTR;
	createCharacterPacket.DEX = byDEX;

	if (!Send(sizeof(TPacketCGCreateCharacter), &createCharacterPacket))
	{
		Tracen("Failed to SendCreateCharacterPacket");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendChangeNamePacket(BYTE index, const char *name)
{
	TPacketCGChangeName ChangeNamePacket;
	ChangeNamePacket.header = HEADER_CG_CHANGE_NAME;
	ChangeNamePacket.index = index;
	strncpy(ChangeNamePacket.name, name, CHARACTER_NAME_MAX_LEN);

	if (!Send(sizeof(TPacketCGChangeName), &ChangeNamePacket))
	{
		Tracen("Failed to SendChangeNamePacket");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::__RecvPlayerCreateSuccessPacket()
{
	TPacketGCPlayerCreateSuccess kCreateSuccessPacket;

	if (!Recv(sizeof(kCreateSuccessPacket), &kCreateSuccessPacket))
		return false;

	if (kCreateSuccessPacket.bAccountCharacterSlot>=PLAYER_PER_ACCOUNT4)
	{
		TraceError("CPythonNetworkStream::RecvPlayerCreateSuccessPacket - OUT OF RANGE SLOT(%d) > PLATER_PER_ACCOUNT(%d)",
			kCreateSuccessPacket.bAccountCharacterSlot, PLAYER_PER_ACCOUNT4);
		return true;
	}

	m_akSimplePlayerInfo[kCreateSuccessPacket.bAccountCharacterSlot]=kCreateSuccessPacket.kSimplePlayerInfomation;
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_CREATE], "OnCreateSuccess", Py_BuildValue("()"));
	return true;
}

bool CPythonNetworkStream::__RecvPlayerCreateFailurePacket()
{
	TPacketGCCreateFailure packet;

	if (!Recv(sizeof(TPacketGCCreateFailure), &packet))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_CREATE], "OnCreateFailure", Py_BuildValue("(i)", packet.bType));
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_SELECT], "OnCreateFailure", Py_BuildValue("(i)", packet.bType));
	return true;
}

bool CPythonNetworkStream::__RecvPlayerDestroySuccessPacket()
{
	TPacketGCDestroyCharacterSuccess packet;
	if (!Recv(sizeof(TPacketGCDestroyCharacterSuccess), &packet))
		return false;

	memset(&m_akSimplePlayerInfo[packet.account_index], 0, sizeof(m_akSimplePlayerInfo[packet.account_index]));
	m_adwGuildID[packet.account_index] = 0;
	m_astrGuildName[packet.account_index] = "";

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_SELECT], "OnDeleteSuccess", Py_BuildValue("(i)", packet.account_index));
	return true;
}

bool CPythonNetworkStream::__RecvPlayerDestroyFailurePacket()
{
	TPacketGCDestroyCharacterFailure packet;
	if (!Recv(sizeof(TPacketGCDestroyCharacterFailure), &packet))
		return false;

	// reason: 0 = cannot delete, 1 = wrong delete code
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_SELECT], "OnDeleteFailure",
		Py_BuildValue("(ii)", (int)packet.reason, 0));
	return true;
}

bool CPythonNetworkStream::__RecvChangeName()
{
	TPacketGCChangeName ChangeNamePacket;
	if (!Recv(sizeof(TPacketGCChangeName), &ChangeNamePacket))
		return false;

	for (int i = 0; i < PLAYER_PER_ACCOUNT4; ++i)
	{
		if (ChangeNamePacket.pid == m_akSimplePlayerInfo[i].dwID)
		{
			m_akSimplePlayerInfo[i].bChangeName = FALSE;
			strncpy(m_akSimplePlayerInfo[i].szName, ChangeNamePacket.name, CHARACTER_NAME_MAX_LEN);

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_SELECT], "OnChangeName", Py_BuildValue("(is)", i, ChangeNamePacket.name));
			return true;
		}
	}

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_SELECT], "OnCreateFailure", Py_BuildValue("(i)", 100));
	return true;
}
