#include "StdAfx.h"
#include "PythonNetworkStream.h"
#include "Packet.h"
#include "PythonApplication.h"
#include "NetworkActorManager.h"
#include "PythonCharacterManager.h"
#include "PythonPlayerSettingsModule.h"
#include <PythonPlayerSettingsModuleLib.h>
#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif

#include "AbstractPlayer.h"
#include "AccountConnector.h"


#include "../eterPack/EterPackManager.h"
#include "../eterBase/StartupClientLog.h"
#include <vector>

void CPythonNetworkStream::EnableChatInsultFilter(bool isEnable)
{
	m_isEnableChatInsultFilter=isEnable;
}

void CPythonNetworkStream::__FilterInsult(char* szLine, UINT uLineLen)
{
	m_kInsultChecker.FilterInsult(szLine, uLineLen);
}

bool CPythonNetworkStream::IsChatInsultIn(const char* c_szMsg)
{
	if (m_isEnableChatInsultFilter)
		return false;

	return IsInsultIn(c_szMsg);
}

bool CPythonNetworkStream::IsInsultIn(const char* c_szMsg)
{
	return m_kInsultChecker.IsInsultIn(c_szMsg, strlen(c_szMsg));
}

bool CPythonNetworkStream::LoadInsultList(const char* c_szInsultListFileName)
{
	CMappedFile file;
	const VOID* pvData;
	if (!CEterPackManager::Instance().Get(file, c_szInsultListFileName, &pvData, __FUNCTION__))
		return false;

	CMemoryTextFileLoader kMemTextFileLoader;
	kMemTextFileLoader.Bind(file.Size(), pvData);

	m_kInsultChecker.Clear();
	for (DWORD dwLineIndex=0; dwLineIndex<kMemTextFileLoader.GetLineCount(); ++dwLineIndex)
	{
		const std::string& c_rstLine=kMemTextFileLoader.GetLineString(dwLineIndex);
		m_kInsultChecker.AppendInsult(c_rstLine);
	}
	return true;
}

bool CPythonNetworkStream::LoadConvertTable(DWORD dwEmpireID, const char* c_szFileName)
{
	if (dwEmpireID<1 || dwEmpireID>=4)
		return false;

	CMappedFile file;
	const VOID* pvData;
	if (!CEterPackManager::Instance().Get(file, c_szFileName, &pvData, __FUNCTION__))
		return false;

	DWORD dwEngCount=26;
	DWORD dwHanCount=(0xc8-0xb0+1)*(0xfe-0xa1+1);
	DWORD dwHanSize=dwHanCount*2;
	DWORD dwFileSize=dwEngCount*2+dwHanSize;

	if (file.Size()<dwFileSize)
		return false;

	char* pcData=(char*)pvData;

	STextConvertTable& rkTextConvTable=m_aTextConvTable[dwEmpireID-1];
	memcpy(rkTextConvTable.acUpper, pcData, dwEngCount);pcData+=dwEngCount;
	memcpy(rkTextConvTable.acLower, pcData, dwEngCount);pcData+=dwEngCount;
	memcpy(rkTextConvTable.aacHan, pcData, dwHanSize);

	return true;
}

// Loading ---------------------------------------------------------------------------
namespace
{
	bool gs_bLoadingHwCursorForced = false;
	int gs_iLoadingPrevCursorMode = CPythonApplication::CURSOR_MODE_HARDWARE;
}

void CPythonNetworkStream::__LoadingEnsureSmoothCursor()
{
	if (gs_bLoadingHwCursorForced)
		return;
	auto& app = CPythonApplication::Instance();
	gs_iLoadingPrevCursorMode = app.GetCursorMode();
	// Always force OS hardware cursor on loading — software cursor freezes whenever
	// Net.Process blocks Present (GR2 / map object preload).
	app.SetCursorMode(CPythonApplication::CURSOR_MODE_HARDWARE);
	app.SetCursorVisible(TRUE);
	gs_bLoadingHwCursorForced = true;
}

void CPythonNetworkStream::__LoadingRestoreCursor()
{
	if (!gs_bLoadingHwCursorForced)
		return;
	CPythonApplication::Instance().SetCursorMode(gs_iLoadingPrevCursorMode);
	gs_bLoadingHwCursorForced = false;
}

void CPythonNetworkStream::LoadingPhase()
{
	__LoadingEnsureSmoothCursor();

	TPacketHeader header;

	while (CheckPacket(&header))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		LOAD_FLOW_PKT("Loading", header, "RECV", nullptr);
		WARP_DBG("LOADING", "mainVID=%u hasLoadWnd=%d startGame=%d queue=%u",
			m_dwMainActorVID, HasLoadingPhaseWindow() ? 1 : 0, m_isStartGame ? 1 : 0,
			(unsigned)m_deferredPreloadRaces.size());
#endif

		switch (header)
		{
			case HEADER_GC_PHASE:
				if (RecvPhasePacket())
					return;
				break;

			case HEADER_GC_MAIN_CHARACTER:
				if (RecvMainCharacter())
					continue;
				break;

			// SUPPORT_BGM
			case HEADER_GC_MAIN_CHARACTER2_EMPIRE:
				if (RecvMainCharacter2_EMPIRE())
					continue;
				break;

			case HEADER_GC_MAIN_CHARACTER3_BGM:
				if (RecvMainCharacter3_BGM())
					continue;
				break;

			case HEADER_GC_MAIN_CHARACTER4_BGM_VOL:
				if (RecvMainCharacter4_BGM_VOL())
					continue;
				break;

			// END_OF_SUPPORT_BGM

			case HEADER_GC_CHARACTER_UPDATE:
				if (RecvCharacterUpdatePacket())
					continue;
				break;

			case HEADER_GC_PLAYER_POINTS:
				if (__RecvPlayerPoints())
					continue;
				break;

			case HEADER_GC_PLAYER_POINT_CHANGE:
				if (RecvPointChange())
					continue;
				break;

			case HEADER_GC_ITEM_SET:
				if (RecvItemSetPacket())
					continue;
				break;

			case HEADER_GC_ITEM_DEL:
				if (RecvItemDelPacket())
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

			case HEADER_GC_QUICKSLOT_ADD:
				if (RecvQuickSlotAddPacket())
					continue;
				break;

			case HEADER_GC_SKILL_LEVEL:
				if (RecvSkillLevel())
					continue;
				break;

			case HEADER_GC_SKILL_LEVEL_NEW:
				if (RecvSkillLevelNew())
					continue;
				break;

			case HEADER_GC_SAFEBOX_SIZE:
				if (RecvSafeBoxSizePacket())
					continue;
				break;

#ifdef ENABLE_IKASHOP_RENEWAL
			case HEADER_GC_NEW_OFFLINESHOP:
				RecvOfflineshopPacket();
				continue;
#endif
#ifdef NEW_WORD_BOSS_SYSTEM
			case HEADER_GC_WORLD_BOSS:
				if (RecvWorldBossPacket())
					continue;
				break;
#endif
#ifdef ENABLE_ENTITY_LOADING
			case HEADER_GC_ENTITY:
				if (RecvEntity())
					continue;
				break;
#endif
#ifdef ENABLE_ENTITY_PRELOADING
			case HEADER_GC_PRELOAD_ENTITIES:
				if (RecvPreloadEntitiesPacket())
					continue;
				break;
#endif
			default:
				if (m_dwMainActorVID == 0)
				{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
					WARP_DBG("LOADING", "default BEFORE mainVID header=%u", header);
#endif
					if (SkipLoadingPacket(header))
						continue;
					if (RecvErrorPacket(header))
					{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
						ENTER_DBG("LOADING", "RecvErrorPacket handled header=%u (pre-main)", header);
#endif
						continue;
					}
#ifdef ENABLE_CHANNEL_WARP_DEBUG
					ENTER_DBG("LOADING", "STALL break unhandled header=%u (pre-main) mainVID=0", header);
					WARP_DBG("LOADING", "STALL break after unhandled header=%u (pre-main)", header);
#endif
					break;
				}
				if (!m_isStartGame)
				{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
					WARP_DBG("LOADING", "skip post-main header=%u (startGame=0, waiting LoadData)", header);
#endif
					if (SkipLoadingPacket(header))
						continue;
					break;
				}
#ifdef ENABLE_CHANNEL_WARP_DEBUG
				WARP_DBG("LOADING", "delegate to GamePhase header=%u mainVID=%u", header, m_dwMainActorVID);
#endif
				GamePhase();
				return;
		}

		if (SkipLoadingPacket(header))
			continue;

		if (RecvErrorPacket(header))
			continue;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("LOADING", "STALL break handler failed header=%u", header);
#endif
		break;
	}

	// One race per LoadingPhase tick — 2+ GR2 packs made the software cursor stutter.
	CPythonPlayerSettingsModule::BeginPreloadGameData();
	CPythonPlayerSettingsModule::ProcessPreloadGameData(1);
}

void CPythonNetworkStream::SetLoadingPhase()
{
	STARTUP_LOG_METRICS("SetLoadingPhase ENTER from=%s", m_strPhase.c_str());

	// Always consume deferred leave first — early returns below used to skip it and
	// leave 200 actors + trackers alive across Loading (warp crash / 2–3 FPS hang).
	if (m_bDeferredLeaveGamePhase)
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("PHASE", "Loading: running deferred __LeaveGamePhase (any early path)");
#endif
		__LeaveGamePhase();
		m_bDeferredLeaveGamePhase = FALSE;
	}

	// Use the native OS cursor before synchronous phase setup can stall.
	__LoadingEnsureSmoothCursor();

	if (m_strPhase == "Loading")
	{
		if (HasLoadingPhaseWindow())
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("LOADING", "SetLoadingPhase skipped - already active with window");
#endif
			if (!__DirectEnterMode_IsWarp())
			{
				m_dwMainActorVID = 0;
				m_isStartGame = FALSE;
				m_bPendingMainCharacterLoad = FALSE;
			}
			STARTUP_LOG("SetLoadingPhase SKIP already_active_with_window");
			return;
		}

		// Diamas-style login: EnterGameFromSelect already promoted to Loading without UI.
		if (!__DirectEnterMode_IsWarp())
		{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("LOADING", "SetLoadingPhase skipped - already active (no loading UI)");
#endif
			STARTUP_LOG("SetLoadingPhase SKIP already_active_no_ui");
			// Still clear player item state — Fast Login / Quick Switch otherwise keep
			// stale invent or drop ITEM_SET onto the previous character's slots.
			m_dwMainActorVID = 0;
			m_isStartGame = FALSE;
			m_bPendingMainCharacterLoad = FALSE;
			CPythonPlayer::Instance().Clear();
			if (m_apoPhaseWnd[PHASE_WINDOW_GAME])
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ClearInventorySlotVisuals", Py_BuildValue("()"));
			return;
		}
	}

	const bool bChannelWarp = __DirectEnterMode_IsSet() && __DirectEnterMode_IsWarp();

	if ("Loading"!=m_strPhase)
		m_phaseLeaveFunc.Run();

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	CWarpChannelDebug::LogPhaseEnter("Loading", "C++ only - Python SetLoadingPhase called from Select when directEnter");
#endif

	Tracen("");
	Tracen("## Network - Loading Phase ##");
	Tracen("");

	m_strPhase = "Loading";


	m_dwMainActorVID = 0;
	m_dwMainActorRace = 0;
	m_dwMainActorEmpire = 0;
	m_dwMainActorSkillGroup = 0;
	m_isStartGame = FALSE;
	m_bPendingMainCharacterLoad = FALSE;
	m_lPendingMainCharacterX = 0;
	m_lPendingMainCharacterY = 0;
	m_bAwaitingMapPreloadBeforeStartGame = FALSE;
	m_lMapPreloadGlobalX = 0;
	m_lMapPreloadGlobalY = 0;

	m_dwChangingPhaseTime = ELTimer_GetMSec();
	m_phaseProcessFunc.Set(this, &CPythonNetworkStream::LoadingPhase);
	m_phaseLeaveFunc.Set(this, &CPythonNetworkStream::__LeaveLoadingPhase);

	CPythonPlayer& rkPlayer=CPythonPlayer::Instance();
	rkPlayer.Clear();

	if (m_apoPhaseWnd[PHASE_WINDOW_GAME])
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ClearInventorySlotVisuals", Py_BuildValue("()"));

#if defined(ENABLE_ENTITY_PRELOADING) || defined(ENABLE_ENTITY_LOADING)
	ClearEntityPreloadQueue();
#endif
#ifdef ENABLE_ENTITY_LOADING
	CPythonCharacterManager::Instance().ClearEntityMap();
#endif

	CFlyingManager::Instance().DeleteAllInstances();
	CEffectManager::Instance().DeleteAllInstances();

	if (!bChannelWarp)
	{
		ClearLoginInfo();
		CAccountConnector::Instance().ClearLoginInfo();
	}

	m_bHasWarpReconnectTarget = FALSE;
	m_bWarpReconnectScheduled = FALSE;
	m_dwWarpReconnectAttempt = 0;

	__DirectEnterMode_Initialize();
}

void CPythonNetworkStream::PromoteToLoadingPhaseProcess()
{
	if (m_bDeferredLeaveGamePhase)
	{
		__LeaveGamePhase();
		m_bDeferredLeaveGamePhase = FALSE;
	}

	// Quick-switch can enter loading without SetLoadingPhase().
	__LoadingEnsureSmoothCursor();

	if (m_strPhase == "Loading" && HasLoadingPhaseWindow())
		return;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("LOADING", "PromoteToLoadingPhaseProcess from phase=%s mainVID=%u", m_strPhase.c_str(), m_dwMainActorVID);
#endif

	// Fast Login / Quick Switch: Diamas path never runs full SetLoadingPhase Clear().
	// Wipe player items here so ITEM_SET applies to a clean invent (not visual-only gear).
	if (m_strPhase != "Loading")
	{
		m_dwMainActorVID = 0;
		m_isStartGame = FALSE;
		m_bPendingMainCharacterLoad = FALSE;
		CPythonPlayer::Instance().Clear();
		if (m_apoPhaseWnd[PHASE_WINDOW_GAME])
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ClearInventorySlotVisuals", Py_BuildValue("()"));
	}

	m_strPhase = "Loading";
	m_phaseProcessFunc.Set(this, &CPythonNetworkStream::LoadingPhase);
	m_phaseLeaveFunc.Set(this, &CPythonNetworkStream::__LeaveLoadingPhase);
}

void CPythonNetworkStream::__NotifyMainCharacterLoadData(long lX, long lY)
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "NotifyMainCharacterLoadData x=%ld y=%ld hasLoadWnd=%d pending=%d",
		lX, lY, HasLoadingPhaseWindow() ? 1 : 0, m_bPendingMainCharacterLoad ? 1 : 0);
	WARP_DBG("LOADING", "NotifyMainCharacterLoadData x=%ld y=%ld hasLoadWnd=%d", lX, lY, HasLoadingPhaseWindow() ? 1 : 0);
#endif
	if (m_apoPhaseWnd[PHASE_WINDOW_LOAD])
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "LoadData via loading window");
#endif
		m_bPendingMainCharacterLoad = FALSE;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_LOAD], "LoadData", Py_BuildValue("(ii)", lX, lY));
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "LoadData returned");
#endif
	}
	else
	{
		m_bPendingMainCharacterLoad = FALSE;
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "NO loading window -> Warp(%ld,%ld) mainVID=%u", lX, lY, m_dwMainActorVID);
		WARP_DBG("LOADING", "NO loading window -> Warp (preload deferred) mainVID=%u", m_dwMainActorVID);
#endif
		Warp(lX, lY);
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "Warp returned");
#endif
	}
}

bool CPythonNetworkStream::RecvMainCharacter()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "RecvMainCharacter BEGIN sizeof=%u", (unsigned)sizeof(TPacketGCMainCharacter));
#endif
	TPacketGCMainCharacter mainChrPacket;
	if (!Recv(sizeof(TPacketGCMainCharacter), &mainChrPacket))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "RecvMainCharacter Recv FAILED");
#endif
		return false;
	}

	m_dwMainActorVID = mainChrPacket.dwVID;
	m_dwMainActorRace = mainChrPacket.wRaceNum;
	m_dwMainActorEmpire = 0;
	m_dwMainActorSkillGroup = mainChrPacket.bySkillGroup;

	m_rokNetActorMgr->SetMainActorVID(m_dwMainActorVID);

	CPythonPlayer& rkPlayer=CPythonPlayer::Instance();
	rkPlayer.SetName(mainChrPacket.szName);
	rkPlayer.SetMainCharacterIndex(GetMainActorVID());

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "RecvMainCharacter OK VID=%u race=%u skill=%u name=%s x=%ld y=%ld",
		m_dwMainActorVID, m_dwMainActorRace, m_dwMainActorSkillGroup, mainChrPacket.szName,
		mainChrPacket.lX, mainChrPacket.lY);
	WARP_DBG("LOADING", "RecvMainCharacter -> Warp(%ld,%ld) name=%s", mainChrPacket.lX, mainChrPacket.lY, mainChrPacket.szName);
	WARP_DBG("LOADING", "RecvMainCharacter OK VID=%u race=%u x=%ld y=%ld hasLoadWnd=%d",
		m_dwMainActorVID, m_dwMainActorRace, mainChrPacket.lX, mainChrPacket.lY, HasLoadingPhaseWindow() ? 1 : 0);
#endif
    CPythonPlayerSettingsModule::EnsureRaceGameDataLoaded(mainChrPacket.wRaceNum);
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "EnsureRaceGameDataLoaded done race=%u", mainChrPacket.wRaceNum);
#endif
    RegisterSkill(mainChrPacket.wRaceNum, mainChrPacket.bySkillGroup, m_dwMainActorEmpire);
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "RegisterSkill done");
#endif

    __NotifyMainCharacterLoadData(mainChrPacket.lX, mainChrPacket.lY);

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "SendClientVersionPacket");
#endif
    SendClientVersionPacket();
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "RecvMainCharacter END");
#endif
    return true;
}

// SUPPORT_BGM
bool CPythonNetworkStream::RecvMainCharacter2_EMPIRE()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "RecvMainCharacter2_EMPIRE BEGIN sizeof=%u", (unsigned)sizeof(TPacketGCMainCharacter2_EMPIRE));
#endif
	TPacketGCMainCharacter2_EMPIRE mainChrPacket;
	if (!Recv(sizeof(mainChrPacket), &mainChrPacket))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "RecvMainCharacter2_EMPIRE Recv FAILED");
#endif
		return false;
	}

	m_dwMainActorVID = mainChrPacket.dwVID;
	m_dwMainActorRace = mainChrPacket.wRaceNum;
	m_dwMainActorEmpire = mainChrPacket.byEmpire;
	m_dwMainActorSkillGroup = mainChrPacket.bySkillGroup;

	m_rokNetActorMgr->SetMainActorVID(m_dwMainActorVID);

	CPythonPlayer& rkPlayer=CPythonPlayer::Instance();
	rkPlayer.SetName(mainChrPacket.szName);
	rkPlayer.SetMainCharacterIndex(GetMainActorVID());

    CPythonPlayerSettingsModule::EnsureRaceGameDataLoaded(mainChrPacket.wRaceNum);
    RegisterSkill(mainChrPacket.wRaceNum, mainChrPacket.bySkillGroup, mainChrPacket.byEmpire);

    __NotifyMainCharacterLoadData(mainChrPacket.lX, mainChrPacket.lY);

    SendClientVersionPacket();
    return true;
}

bool CPythonNetworkStream::RecvMainCharacter3_BGM()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "RecvMainCharacter3_BGM BEGIN sizeof=%u", (unsigned)sizeof(TPacketGCMainCharacter3_BGM));
#endif
	TPacketGCMainCharacter3_BGM mainChrPacket;
	if (!Recv(sizeof(mainChrPacket), &mainChrPacket))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "RecvMainCharacter3_BGM Recv FAILED");
#endif
		return false;
	}

	m_dwMainActorVID = mainChrPacket.dwVID;
	m_dwMainActorRace = mainChrPacket.wRaceNum;
	m_dwMainActorEmpire = mainChrPacket.byEmpire;
	m_dwMainActorSkillGroup = mainChrPacket.bySkillGroup;

	m_rokNetActorMgr->SetMainActorVID(m_dwMainActorVID);

	CPythonPlayer& rkPlayer=CPythonPlayer::Instance();
	rkPlayer.SetName(mainChrPacket.szUserName);
	rkPlayer.SetMainCharacterIndex(GetMainActorVID());

    CPythonPlayerSettingsModule::EnsureRaceGameDataLoaded(mainChrPacket.wRaceNum);
    RegisterSkill(mainChrPacket.wRaceNum, mainChrPacket.bySkillGroup, mainChrPacket.byEmpire);

    __SetFieldMusicFileName(mainChrPacket.szBGMName);

    __NotifyMainCharacterLoadData(mainChrPacket.lX, mainChrPacket.lY);

    SendClientVersionPacket();
    return true;
}

bool CPythonNetworkStream::RecvMainCharacter4_BGM_VOL()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "RecvMainCharacter4_BGM_VOL BEGIN sizeof=%u", (unsigned)sizeof(TPacketGCMainCharacter4_BGM_VOL));
#endif
	TPacketGCMainCharacter4_BGM_VOL mainChrPacket;
	if (!Recv(sizeof(mainChrPacket), &mainChrPacket))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "RecvMainCharacter4_BGM_VOL Recv FAILED");
#endif
		return false;
	}

	m_dwMainActorVID = mainChrPacket.dwVID;
	m_dwMainActorRace = mainChrPacket.wRaceNum;
	m_dwMainActorEmpire = mainChrPacket.byEmpire;
	m_dwMainActorSkillGroup = mainChrPacket.bySkillGroup;

	m_rokNetActorMgr->SetMainActorVID(m_dwMainActorVID);

	CPythonPlayer& rkPlayer=CPythonPlayer::Instance();
	rkPlayer.SetName(mainChrPacket.szUserName);
	rkPlayer.SetMainCharacterIndex(GetMainActorVID());

	__SetFieldMusicFileInfo(mainChrPacket.szBGMName, mainChrPacket.fBGMVol);

    CPythonPlayerSettingsModule::EnsureRaceGameDataLoaded(mainChrPacket.wRaceNum);
    RegisterSkill(mainChrPacket.wRaceNum, mainChrPacket.bySkillGroup, mainChrPacket.byEmpire);

    __NotifyMainCharacterLoadData(mainChrPacket.lX, mainChrPacket.lY);

    SendClientVersionPacket();
    return true;
}

#ifdef ENABLE_ENTITY_LOADING
bool CPythonNetworkStream::RecvEntity()
{
	TPacketGCEntity rkPacket;
	if (!Recv(sizeof(rkPacket), &rkPacket))
		return false;

	if (rkPacket.wSize < sizeof(rkPacket))
	{
		TraceError("RecvEntity: invalid packet size %u", rkPacket.wSize);
		return true;
	}

	const UINT entityDataSize = rkPacket.wSize - sizeof(rkPacket);
	if (entityDataSize == 0)
		return true;

	if (entityDataSize % sizeof(TPacketEntityInfo) != 0)
	{
		TraceError("RecvEntity: invalid payload size %u", entityDataSize);
		std::vector<BYTE> junk(entityDataSize);
		Recv(entityDataSize, junk.data());
		return true;
	}

	const UINT entityCount = entityDataSize / sizeof(TPacketEntityInfo);

	for (UINT entityIndex = 0; entityIndex < entityCount; ++entityIndex)
	{
		TPacketEntityInfo rkEntityInfo;
		if (!Recv(sizeof(rkEntityInfo), &rkEntityInfo))
			return false;

		if (rkEntityInfo.dwVID == 0 || rkEntityInfo.dwRaceVNum == 0)
			continue;

		CInstanceBase::SCreateData rkCreateData = {};
		rkCreateData.m_dwVID = rkEntityInfo.dwVID;
		rkCreateData.m_dwRace = rkEntityInfo.dwRaceVNum;
		rkCreateData.m_dwArmor = rkEntityInfo.wPart[CHR_EQUIPPART_ARMOR];
		rkCreateData.m_dwWeapon = rkEntityInfo.wPart[CHR_EQUIPPART_WEAPON];
		rkCreateData.m_dwHair = rkEntityInfo.wPart[CHR_EQUIPPART_HAIR];
		rkCreateData.m_dwSash = rkEntityInfo.wPart[CHR_EQUIPPART_SASH];
		rkCreateData.m_lPosX = rkEntityInfo.xPos;
		rkCreateData.m_lPosY = rkEntityInfo.yPos;
		CPythonCharacterManager::Instance().CreateEntity(rkEntityInfo.dwVID, rkCreateData);
	}

	return true;
}
#endif

static std::string	gs_fieldMusic_fileName;
static float		gs_fieldMusic_volume = 1.0f / 5.0f * 0.1f;

void CPythonNetworkStream::__SetFieldMusicFileName(const char* musicName)
{
	gs_fieldMusic_fileName = musicName;
}

void CPythonNetworkStream::__SetFieldMusicFileInfo(const char* musicName, float vol)
{
	gs_fieldMusic_fileName = musicName;
	gs_fieldMusic_volume = vol;
}

const char* CPythonNetworkStream::GetFieldMusicFileName()
{
	return gs_fieldMusic_fileName.c_str();
}

float CPythonNetworkStream::GetFieldMusicVolume()
{
	return gs_fieldMusic_volume;
}
// END_OF_SUPPORT_BGM


bool CPythonNetworkStream::__RecvPlayerPoints()
{
	TPacketGCPoints PointsPacket;

	if (!Recv(sizeof(TPacketGCPoints), &PointsPacket))
		return false;

	for (DWORD i = 0; i < POINT_MAX_NUM; ++i)
		CPythonPlayer::Instance().SetStatus(i, PointsPacket.points[i]);

	if (m_apoPhaseWnd[PHASE_WINDOW_GAME])
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshStatus", Py_BuildValue("()"));
	return true;
}

void CPythonNetworkStream::StartGame()
{
	if (m_strPhase == "Game")
		return;

	if (HasGamePhaseWindow())
		return;

	if (m_isStartGame)
		return;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "StartGame() defer SetGamePhase mainVID=%u phase=%s", m_dwMainActorVID, m_strPhase.c_str());
	WARP_DBG("LOADING", "StartGame() defer SetGamePhase mainVID=%u phase=%s", m_dwMainActorVID, m_strPhase.c_str());
#endif
	STARTUP_LOG_METRICS("StartGame (defer SetGamePhase) mainVID=%u phase=%s", m_dwMainActorVID, m_strPhase.c_str());
	m_isStartGame = TRUE;
}

bool CPythonNetworkStream::SendEnterGame()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "SendEnterGame BEGIN phase=%s mainVID=%u", m_strPhase.c_str(), m_dwMainActorVID);
#endif
	TPacketCGEnterFrontGame EnterFrontGamePacket;

	EnterFrontGamePacket.header = HEADER_CG_ENTERGAME;
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	// Flag vizual din select (index 0..7) → LOCALE TextTail; altfel limba clientului
	static const BYTE s_visualIndexToLocale[] = {
		CPythonApplication::LOCALE_EN, // 0 UK
		CPythonApplication::LOCALE_DE, // 1
		CPythonApplication::LOCALE_TR, // 2
		CPythonApplication::LOCALE_RO, // 3
		CPythonApplication::LOCALE_PT, // 4
		CPythonApplication::LOCALE_IT, // 5
		CPythonApplication::LOCALE_ES, // 6
		CPythonApplication::LOCALE_PL, // 7
	};
	if (m_bHasVisualLanguage && m_bVisualLanguage < (BYTE)(sizeof(s_visualIndexToLocale) / sizeof(s_visualIndexToLocale[0])))
	{
		EnterFrontGamePacket.lang = s_visualIndexToLocale[m_bVisualLanguage];
	}
	else
	{
		std::string localeName = LocaleService_GetLocaleName();
		if(localeName == "tr")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_TR;
		else if(localeName == "de")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_DE;
		else if(localeName == "en")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_EN;
		else if(localeName == "es")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_ES;
		else if(localeName == "ro")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_RO;
		else if(localeName == "pt")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_PT;
		else if(localeName == "fr")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_FR;
		else if(localeName == "pl")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_PL;
		else if(localeName == "it")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_IT;
		else if(localeName == "cz")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_CZ;
		else if(localeName == "hu")
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_HU;
		else
			EnterFrontGamePacket.lang = CPythonApplication::LOCALE_EN;
	}
#endif

	if (!Send(sizeof(EnterFrontGamePacket), &EnterFrontGamePacket))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "SendEnterGame Send FAILED");
#endif
		Tracen("Send EnterFrontGamePacket");
		return false;
	}

	if (!SendSequence())
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("LOADING", "SendEnterGame SendSequence FAILED");
#endif
		return false;
	}

	__SendInternalBuffer();
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("LOADING", "SendEnterGame OK");
#endif
	return true;
}
