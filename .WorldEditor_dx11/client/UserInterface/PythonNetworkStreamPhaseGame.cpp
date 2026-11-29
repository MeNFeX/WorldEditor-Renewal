#include "StdAfx.h"
#include "PythonNetworkStream.h"
#include "Packet.h"
#include <vector>
#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif
#include "../eterBase/HangWatchdog.h"
#include "../eterBase/StartupClientLog.h"

#include "NetworkActorManager.h"
#include "../EterLib/ResourceManager.h"
#include "PythonGuild.h"
#include "PythonCharacterManager.h"
#include "PythonPlayer.h"
#include "PythonBackground.h"
#include "PythonMiniMap.h"
#include "PythonTextTail.h"
#include "PythonItem.h"
#include "../EffectLib/EffectManager.h"
#include "../GameLib/FlyingObjectManager.h"
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#include "PlayerSkinnedInstancedRenderer.h"
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
#include "../EterLib/ShaderManager.h"
#endif
#if defined(ENABLE_METIN_INSTANCED_FX) && ENABLE_METIN_INSTANCED_FX
#include "MetinInstancedRenderer.h"
#endif
#ifdef ENABLE_EVENT_CALENDAR_MANAGER
#include "EventCalendarManager.h"
#endif
#include "PythonChat.h"
#include "PythonShop.h"
#include "PythonExchange.h"
#include "PythonQuest.h"
#include "PythonPlayerEventHandler.h"
#ifdef CRAFTING_SYSTEM
#include "PythonCrafting.h"
#endif
#include "PythonEventManager.h"
#include "PythonMessenger.h"
#include "PythonApplication.h"
#include "PythonSystem.h"
#include "../EterLib/CullingManager.h"
#include <algorithm>

#if defined(GUILD_RANK_SYSTEM)
#include "PythonGuildRanking.h"
#endif

#ifdef BATTLEPASS_WORLDARD
#include "PythonBattlePass.h"
#endif

#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
#include "BadgeNotificationManager.h"
#endif
#ifdef ENABLE_DUNGEON_INFO
#include "PythonDungeonInfo.h"
#endif

#include "../EterPack/EterPackManager.h"
#include "../gamelib/ItemManager.h"

#include "AbstractApplication.h"
#include "AbstractCharacterManager.h"
#include "InstanceBase.h"
#ifdef ENABLE_MANAGER_BANK_SYSTEM
#include "PythonManagerBank.h"
#endif
#include "ProcessCRC.h"


#if defined(WJ_COMBAT_ZONE)
#include "PythonCombatZone.h"
#endif
//#include <XORstr.h>

#ifdef ENABLE_DROP_ITEM_WORLDARD
#include "PythonDropItem.h"
#endif
#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
#include "PythonCubeRenewal.h"
#endif

#ifdef ENABLE_HORSE_REWORK
#include "PythonHorseMgr.h"
#endif

#include <thread>
#include <chrono>
BOOL gs_bEmpireLanuageEnable = TRUE;

#ifdef ENABLE_DISCORD_RPC
#include <discord-rpc-3.4.0/discord_rpc.h>
#include "Discord.h"
#endif

static std::vector <std::string> vWhiteList = //Lista de la carpeta raiz
{
"Protect.dll",
"arrancarstart.bat",
"artpclnt.dll",
"Jugar.exe",
"bdvid32.dll",
"BETA-SERVER.bat",
"BGM",
"media",
"player",
"cache",
"channel.inf",
"config.exe",
"config.ini",
"dll",
"DSETUP.dll",
"errorlog.exe",
"ErrorLog.txt",
"FileArchiver.exe",
"gameclient.exe",
"ijl15.dll",
"is_dev.txt",
"lib",
"locale.cfg",
"log.txt",
"logininfo.xml",
"logs",
"mark",
"metin2.cfg",
"metin2.ico",
"metin2client.exe",
"Metin2EU.ini",
"Microsoft.WindowsAPICodePack.dll",
"Microsoft.WindowsAPICodePack.Shell.dll",
"mouse.cfg",
"mscoree.dll",
"msvcp120.dll",
"msvcp60.dll",
"MSVCRTD.DLL",
"Options.txt",
"pack",
"Modulo1",
"pack_maker",
"patchw32.dll",
"PropertyGen.exe",
"prueba.bat",
"resource.dll",
"screenshot",
"setting",
"shop.cfg",
"shops",
"syserr.txt",
"tbb.dll",
"unicows.dll",
"start.py1",
"upload",
"font.cfg",
"switchbot.pkl",
"bin",
"Autopatcher_NEW.exe"

};

static std::vector <std::string> vWhiteListPack = // Lista de la carpeta pack
{
"BGM",
"Effect",
"ETC",
"Green_dragon_valley",
"guild",
"icon",
"Index",
"indoordeviltower1",
"indoormonkeydungeon1",
"indoormonkeydungeon2",
"indoormonkeydungeon3",
"indoorspiderdungeon1",
"inventory_locked",
"item",
"mt2_patch_pascua",
"locale",
"metin2_map_devilscatacomb",
"metin2_patch_10th",
"metin2_patch_5th_armor",
"metin2_patch_acce",
"metin2_patch_acce_w",
"metin2_patch_attendance",
"metin2_patch_battlefied",
"metin2_patch_calendar",
"metin2_patch_common",
"metin2_patch_costume_soccer",
"metin2_patch_dance",
"metin2_patch_dawnmist_dungeon",
"metin2_patch_dawnmist_dungeon_mob",
"metin2_patch_discord",
"metin2_patch_dragon_rock",
"metin2_patch_dragon_rock_mobs",
"metin2_patch_dragon_rock_mobs_texcache",
"metin2_patch_dragon_rock_texcache",
"metin2_patch_ds",
"metin2_patch_dss_box",
"metin2_patch_dungeon_info",
"metin2_patch_e1",
"metin2_patch_easter1",
"metin2_patch_easter2016",
"metin2_patch_etc",
"metin2_patch_etc_costume1",
"metin2_patch_eu2",
"metin2_patch_eu3",
"metin2_patch_eu4",
"metin2_patch_event",
"metin2_patch_flame",
"metin2_patch_flame_dragonlair",
"metin2_patch_flame_dungeon",
"metin2_patch_guildrenewal",
"metin2_patch_guildwar",
"metin2_patch_guildwar_object",
"metin2_patch_halloween",
"metin2_patch_halloween_2018",
"metin2_patch_hide_costume",
"metin2_patch_kingdoomswar",
"metin2_patch_mineral",
"metin2_patch_minigame_okey",
"metin2_patch_monster_card",
"metin2_patch_mundi",
"metin2_patch_myshop_deco",
"metin2_patch_new_halloween",
"metin2_patch_new_halloween_weapon",
"metin2_patch_new_pet",
"metin2_patch_new_select_ui",
"metin2_patch_party",
"metin2_patch_pc3",
"metin2_patch_pc3_m",
"metin2_patch_pepsi",
"metin2_patch_pet1",
"metin2_patch_pet2",
"metin2_patch_privateshop",
"metin2_patch_public",
"metin2_patch_ramadan",
"metin2_patch_ramadan_costume",
"metin2_patch_sd",
"metin2_patch_search",
"metin2_patch_second_guildrenewal",
"metin2_patch_snow",
"metin2_patch_snow_dungeon",
"metin2_patch_summer",
"metin2_patch_user_situation",
"metin2_patch_valentine_pet",
"metin2_patch_w20_etc",
"metin2_patch_w20_sound",
"metin2_patch_w21_etc",
"metin2_patch_w21_mobs",
"metin2_patch_w21_mobs_m",
"metin2_patch_xmas",
"miki_p",
"Monster",
"monster2",
"new_petsystem",
"NPC",
"npc2",
"Outdoor",
"OutdoorA1",
"OutdoorA2",
"OutdoorA3",
"OutdoorB1",
"OutdoorB3",
"OutdoorC1",
"OutdoorC3",
"outdoordesert1",
"outdoorduel",
"outdoorempirebattle1",
"outdoorfielddungeon1",
"outdoorflame1",
"outdoorgmguildbuild",
"outdoorguild1",
"outdoorguild2",
"outdoorguild3",
"outdoormilgyo1",
"OutdoorSnow1",
"outdoort1",
"outdoort2",
"outdoort3",
"outdoort4",
"outdoortrent",
"outdoortrent02",
"outdoorwedding",
"patch1",
"PC",
"pc2",
"property",
"root",
"season1",
"season2",
"season3_eu",
"select_create",
"skipia_1",
"Sound",
"sound2",
"sound_m",
"Terrain",
"textureset",
"Tree",
"uiloading",
"uiscript",
"WeaponSkin",
"w_m_g",
"zone2",
"patch_arboreal",
"metin2_patch_drop_item",
"Zone",
"metin2_patch_cube_renewal",
"metin2_patch_guias",
"patch_dungeon_new",
"metin2_patch_multi_evolution",
"pack2019",
"pack_2020",
"metin2_patch_ranking_guild",
"metin2_patch_elements",
"metin2_patch_new_maps",
"metin2_patch_d_rework",
"patch_design_wa",
"metin2_patch_01",
"metin2_patch_carcaj",
"patch_desafio",
"metin2_patch_shining",
"metin2_patch_battlepass"

};

static std::vector <std::string> vWhiteListlib = // Lista de la carpeta lib
{
"abc.pyc",
"account_1.cfg",
"account_2.cfg",
"account_3.cfg",
"account_4.cfg",
"bisect.pyc",
"calendar.pyc",
"codecs.pyc",
"collections.pyc",
"copy.pyc",
"copy_reg.pyc",
"encodings",
"fnmatch.pyc",
"font.pyc",
"functools.pyc",
"genericpath.pyc",
"heapq.pyc",
"keyword.pyc",
"linecache.pyc",
"locale.pyc",
"ntpath.pyc",
"os.pyc",
"pyexpat.pyd",
"pyexpat_d.pdb",
"pyexpat_d.pyd",
"re.pyc",
"shutil.pyc",
"site.pyc",
"socket.pyc",
"sre_compile.pyc",
"sre_constants.pyc",
"sre_parse.pyc",
"stat.pyc",
"string.pyc",
"sysconfig.pyc",
"traceback.pyc",
"types.pyc",
"UserDict.pyc",
"warnings.pyc",
"weakref.pyc",
"xml",
"_abcoll.pyc",
"_locale.pyc",
"_socket.pyd",
"_strptime.pyc",
"_weakrefset.pyc",
"__future__.pyc",
"wa_ac.py",
"base64.pyc",
"struct.pyc",
};

static std::string GetRootPath()
{
	char szBuffer[MAX_PATH];
	if (GetModuleFileNameA(NULL, szBuffer, MAX_PATH))
	{
		std::string szPath = std::string(szBuffer);
		size_t nPos = szPath.find_last_of("\\/");
		szPath = szPath.substr(0, nPos);

		DWORD dwAttrib = GetFileAttributesA(szPath.c_str());
		if (szPath.empty() == false && dwAttrib != INVALID_FILE_ATTRIBUTES && (dwAttrib & FILE_ATTRIBUTE_DIRECTORY))
		{
			return szPath;
		}
	}
	return std::string("");
}

static void FileChecks()
{
	std::string szRootPath = GetRootPath();
	if (szRootPath.empty())
	{
		//		printf("Root path not found! Error: %u\n", GetLastError());
		return;
	}
	std::string szSearchPath = szRootPath + "/player/lib/*.*";

	WIN32_FIND_DATAA w32fd;
	HANDLE hFind = FindFirstFileA(szSearchPath.c_str(), &w32fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do {
			std::string szCurrentItem = w32fd.cFileName;
			if (szCurrentItem != "." && szCurrentItem != "..")
			{
				//				printf("\tCurrent %s\n", szCurrentItem.c_str());

				if (std::find(vWhiteListlib.begin(), vWhiteListlib.end(), szCurrentItem) == vWhiteListlib.end()) // not whitelisted item
				{
					const std::string szFullPath = szRootPath + "/player/lib/" + szCurrentItem;

					if (DeleteFileA(szFullPath.c_str()) == FALSE /* can not removed */ || _access(szFullPath.c_str(), 0) == 0 /* removed but still exist */)
					{
						std::string szWarn = "Unknown file detected: " + szCurrentItem + ", Delete this file.";
						MessageBoxA(0, szWarn.c_str(), 0, 0);

						PostQuitMessage(0);
					}
				}
			}
		} while (FindNextFileA(hFind, &w32fd));
		FindClose(hFind);
	}
}

static void FileCheckPack()
{
	std::string szRootPath = GetRootPath();
	if (szRootPath.empty())
	{
		//		printf("Root path not found! Error: %u\n", GetLastError());
		return;
	}
	std::string szSearchPath = szRootPath + "/pack/*.*";

	WIN32_FIND_DATAA w32fd;
	HANDLE hFind = FindFirstFileA(szSearchPath.c_str(), &w32fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do {
			std::string szCurrentItem = w32fd.cFileName;
			if (szCurrentItem != "." && szCurrentItem != "..")
			{
				//				printf("\tCurrent %s\n", szCurrentItem.c_str());

				if (std::find(vWhiteListPack.begin(), vWhiteListPack.end(), szCurrentItem) == vWhiteListPack.end()) // not whitelisted item
				{
					//					printf("\tUnknown file: %s\n", szCurrentItem.c_str());

					if (DeleteFileA(szCurrentItem.c_str()) == FALSE /* can not removed */ || _access(szCurrentItem.c_str(), 0) == 0 /* removed but still exist */)
					{
						std::string szWarn = "Unknown file detected: " + szCurrentItem + ", Delete this file.";
						MessageBoxA(0, szWarn.c_str(), 0, 0);

						PostQuitMessage(0);
					}
				}
			}
		} while (FindNextFileA(hFind, &w32fd));
		FindClose(hFind);
	}
}

static void FileCheckRoutine()
{
	std::string szRootPath = GetRootPath();
	if (szRootPath.empty())
	{
		//		printf("Root path not found! Error: %u\n", GetLastError());
		return;
	}
	//	printf("Root: %s\n", szRootPath.c_str());
	std::string szSearchPath = szRootPath + "/*.*";

	WIN32_FIND_DATAA w32fd;
	HANDLE hFind = FindFirstFileA(szSearchPath.c_str(), &w32fd);
	if (hFind != INVALID_HANDLE_VALUE)
	{
		do {
			std::string szCurrentItem = w32fd.cFileName;
			if (szCurrentItem != "." && szCurrentItem != "..")
			{
				//				printf("\tCurrent %s\n", szCurrentItem.c_str());

				if (std::find(vWhiteList.begin(), vWhiteList.end(), szCurrentItem) == vWhiteList.end()) // not whitelisted item
				{
					//					printf("\tUnknown file: %s\n", szCurrentItem.c_str());

					if (DeleteFileA(szCurrentItem.c_str()) == FALSE /* can not removed */ || _access(szCurrentItem.c_str(), 0) == 0 /* removed but still exist */)
					{
						std::string szWarn = "Unknown file detected: " + szCurrentItem + ", Delete this file.";
						MessageBoxA(0, szWarn.c_str(), 0, 0);

						PostQuitMessage(0);
					}
				}
			}
		} while (FindNextFileA(hFind, &w32fd));
		FindClose(hFind);
	}
}

void CPythonNetworkStream::__RefreshAlignmentWindow()
{
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshAlignment", Py_BuildValue("()"));
}

void CPythonNetworkStream::__RefreshTargetBoardByVID(DWORD dwVID)
{
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshTargetBoardByVID", Py_BuildValue("(i)", dwVID));
}

void CPythonNetworkStream::__RefreshTargetBoardByName(const char* c_szName)
{
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshTargetBoardByName", Py_BuildValue("(s)", c_szName));
}

void CPythonNetworkStream::__RefreshTargetBoard()
{
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshTargetBoard", Py_BuildValue("()"));
}

void CPythonNetworkStream::__RefreshGuildWindowGradePage()
{
	m_isRefreshGuildWndGradePage = true;
}

void CPythonNetworkStream::__RefreshGuildWindowSkillPage()
{
	m_isRefreshGuildWndSkillPage = true;
}

void CPythonNetworkStream::__RefreshGuildWindowMemberPageGradeComboBox()
{
	m_isRefreshGuildWndMemberPageGradeComboBox = true;
}

void CPythonNetworkStream::__RefreshGuildWindowMemberPage()
{
	m_isRefreshGuildWndMemberPage = true;
}

void CPythonNetworkStream::__RefreshGuildWindowBoardPage()
{
	m_isRefreshGuildWndBoardPage = true;
}

void CPythonNetworkStream::__RefreshGuildWindowInfoPage()
{
	m_isRefreshGuildWndInfoPage = true;
}

void CPythonNetworkStream::__RefreshMessengerWindow()
{
	m_isRefreshMessengerWnd = true;
}

void CPythonNetworkStream::__RefreshSafeboxWindow()
{
	m_isRefreshSafeboxWnd = true;
}

void CPythonNetworkStream::__RefreshMallWindow()
{
	m_isRefreshMallWnd = true;
}

void CPythonNetworkStream::__RefreshSkillWindow()
{
	m_isRefreshSkillWnd = true;
}

void CPythonNetworkStream::__RefreshExchangeWindow()
{
	m_isRefreshExchangeWnd = true;
}

void CPythonNetworkStream::__RefreshStatus()
{
	m_isRefreshStatus = true;
}

void CPythonNetworkStream::__RefreshCharacterWindow()
{
	m_isRefreshCharacterWnd = true;
}

void CPythonNetworkStream::__RefreshInventoryWindow()
{
	m_isRefreshInventoryWnd = true;
}

void CPythonNetworkStream::__RefreshEquipmentWindow()
{
	m_isRefreshEquipmentWnd = true;
}

void CPythonNetworkStream::__RefreshAffectWindow()
{
	m_isRefreshAffectWindow = true;
}

#ifdef USE_OFFLINESHOP_SEARCH_V2
void CPythonNetworkStream::__RefreshShopSearchWindow()
{
    m_isRefreshShopSearchWnd = true;
}

void CPythonNetworkStream::RefreshShopSearchNow()
{
    if (m_apoPhaseWnd[PHASE_WINDOW_GAME])
        PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshShopSearch", Py_BuildValue("()"));
}
#endif

void CPythonNetworkStream::__SetGuildID(DWORD id)
{
	if (m_dwGuildID != id)
	{
		m_dwGuildID = id;
		IAbstractPlayer& rkPlayer = IAbstractPlayer::GetSingleton();

		for (int i = 0; i < PLAYER_PER_ACCOUNT4; ++i)
			if (!strncmp(m_akSimplePlayerInfo[i].szName, rkPlayer.GetName(), CHARACTER_NAME_MAX_LEN))
			{
				m_adwGuildID[i] = id;

				std::string  guildName;
				if (CPythonGuild::Instance().GetGuildName(id, &guildName))
				{
					m_astrGuildName[i] = guildName;
				}
				else
				{
					m_astrGuildName[i] = "";
				}
			}
	}
}

struct PERF_PacketInfo
{
	DWORD dwCount;
	DWORD dwTime;

	PERF_PacketInfo()
	{
		dwCount = 0;
		dwTime = 0;
	}
};


#ifdef __PERFORMANCE_CHECK__

class PERF_PacketTimeAnalyzer
{
public:
	~PERF_PacketTimeAnalyzer()
	{
		FILE* fp = fopen("perf_dispatch_packet_result.txt", "w");

		for (std::map<DWORD, PERF_PacketInfo>::iterator i = m_kMap_kPacketInfo.begin(); i != m_kMap_kPacketInfo.end(); ++i)
		{
			if (i->second.dwTime > 0)
				fprintf(fp, "header %d: count %d, time %d, tpc %d\n", i->first, i->second.dwCount, i->second.dwTime, i->second.dwTime / i->second.dwCount);
		}
		fclose(fp);
	}

public:
	std::map<DWORD, PERF_PacketInfo> m_kMap_kPacketInfo;
};

PERF_PacketTimeAnalyzer gs_kPacketTimeAnalyzer;

#endif

// Game Phase ---------------------------------------------------------------------------
void CPythonNetworkStream::GamePhase()
{
if (!m_kQue_stHack.empty())
	{
		__SendHack(m_kQue_stHack.front().c_str());
		m_kQue_stHack.pop_front();
	}

	TPacketHeader header = 0;
	bool ret = true;

#ifdef __PERFORMANCE_CHECK__
	DWORD timeBeginDispatch = timeGetTime();

	static std::map<DWORD, PERF_PacketInfo> kMap_kPacketInfo;
	kMap_kPacketInfo.clear();
#endif

	// Drain many CHARACTER_ADD into the net-actor dict per frame. Visual
	// CreateInstance is budgeted in CNetworkActorManager (no main-thread freeze).
	// Was 256 — 500-mob kill waves left GC backlog that congested TCP and
	// blew the send TEA buffer (CG UNKNOWN HEADER).
	const DWORD MAX_RECV_COUNT = 2048;
	const DWORD SAFE_RECV_BUFSIZE = 8192 * 16;
	DWORD dwRecvCount = 0;

	while (ret)
	{
		if (dwRecvCount++ >= MAX_RECV_COUNT - 1 && GetRecvBufferSize() < SAFE_RECV_BUFSIZE && m_strPhase == "Game")
		{
			break;
		}

        if (!CheckPacket(&header))
        {
            break;
        }

#ifdef _DEBUG
        Tracenf("RECV HEADER: %u (phase: %s)", header, m_strPhase.c_str());
#endif

#ifdef __PERFORMANCE_CHECK__
		DWORD timeBeginPacket = timeGetTime();
#endif

        if (header == HEADER_GC_CLOSECLIENT)
        {
            RecvCloseClient();
            break;
        }

		switch (header)
		{
		case HEADER_GC_OBSERVER_ADD:
			ret = RecvObserverAddPacket();
			break;
		case HEADER_GC_OBSERVER_REMOVE:
			ret = RecvObserverRemovePacket();
			break;
		case HEADER_GC_OBSERVER_MOVE:
			ret = RecvObserverMovePacket();
			break;
		case HEADER_GC_WARP:
			RecvWarpPacket();
			return;
			break;
#ifdef ENABLE_WARP_KEY
		case HEADER_GC_WARP_KEY:
			ret = RecvWarpKeyPacket();
			break;
#endif

		case HEADER_GC_WARP_LOCAL:
			ret = RecvWarpLocalPacket();
			break;

		case HEADER_GC_PHASE:
			ret = RecvPhasePacket();
#ifdef USE_CAPTCHA_SYSTEM
            if (!CPythonApplication::Instance().IsWindowVisisble())
            {
                CPythonApplication::Instance().SetWindowInvisible(false);
            }
#endif
			return; // 도중에 Phase 가 바뀌면 일단 무조건 GamePhase 탈출 - [levites]
			break;
			
		case HEADER_GC_RANK_INFO:
			ret = RecvRankInfo();
			break;

		case HEADER_GC_CHEAT_BLACKLIST:
			ret = RecvCheatBlacklist();
			break;
#ifdef ENABLE_AURA_SYSTEM
			case HEADER_GC_AURA:
				ret = RecvAuraPacket();
				break;
#endif
		case HEADER_GC_PVP:
			ret = RecvPVPPacket();
			break;

		case HEADER_GC_DUEL_START:
			ret = RecvDuelStartPacket();
			break;

		case HEADER_GC_CHARACTER_ADD:
			ret = RecvCharacterAppendPacket();
			break;

		case HEADER_GC_CHAR_ADDITIONAL_INFO:
			ret = RecvCharacterAdditionalInfo();
			break;

		case HEADER_GC_CHARACTER_ADD2:
			ret = RecvCharacterAppendPacketNew();
			break;

		case HEADER_GC_CHARACTER_UPDATE:
			ret = RecvCharacterUpdatePacket();
			break;

		case HEADER_GC_CHARACTER_UPDATE2:
			ret = RecvCharacterUpdatePacketNew();
			break;

		case HEADER_GC_CHARACTER_DEL:
			ret = RecvCharacterDeletePacket();
			break;

        case HEADER_GC_CHAT:
        {
            ret = RecvChatPacket();
            break;
        }

		case HEADER_GC_SYNC_POSITION:
			ret = RecvSyncPositionPacket();
			break;

		case HEADER_GC_OWNERSHIP:
			ret = RecvOwnerShipPacket();
			break;

		case HEADER_GC_WHISPER:
			ret = RecvWhisperPacket();
			break;
#ifdef ENABLE_NEW_WHISPER_MESSENGER
		case HEADER_GC_WHISPER_DETAILS:
			ret = RecvWhisperDetailsPacket();
			break;
		case HEADER_GC_WHISPER_STATUS:
			ret = RecvWhisperStatusPacket();
			break;
#endif
#ifdef ENABLE_SUPPORT_SYSTEM
		case HEADER_GC_SUPPORT_SKILL:
			ret = RecvSupportUseSkill();
			break;
#endif
		case HEADER_GC_CHARACTER_MOVE:
			ret = RecvCharacterMovePacket();
			break;

		case HEADER_GC_ATTACK:
			ret = RecvCharacterAttackPacket();
			break;

			// Position
		case HEADER_GC_CHARACTER_POSITION:
			ret = RecvCharacterPositionPacket();
			break;

			// Battle Packet
		case HEADER_GC_STUN:
			ret = RecvStunPacket();
			break;

		case HEADER_GC_DEAD:
			ret = RecvDeadPacket();
			break;

		case HEADER_GC_PLAYER_POINT_CHANGE:
			ret = RecvPointChange();
			break;

			// item packet.
        case HEADER_GC_ITEM_SET:
            ret = RecvItemSetPacket();
            break;

		case HEADER_GC_ITEM_DEL:
			ret = RecvItemDelPacket();
			break;

		case HEADER_GC_ITEM_USE:
			ret = RecvItemUsePacket();
			break;

		case HEADER_GC_ITEM_UPDATE:
			ret = RecvItemUpdatePacket();
			break;
#ifdef USE_EXPANDED_ITEM_REFRESH
        case HEADER_GC_ITEM_UPDATE_COUNT:
        {
            ret = RecvItemUpdatePacket(true);
            break;
        }
#endif
#ifdef __ACHIEVEMENT__
		case HEADER_GC_ACHIEVEMENT:
			ret = RecvAchievement();
			break;
#endif
		case HEADER_GC_ITEM_GROUND_ADD:
			ret = RecvItemGroundAddPacket();
			break;

		case HEADER_GC_ITEM_GROUND_DEL:
			ret = RecvItemGroundDelPacket();
			break;

		case HEADER_GC_ITEM_OWNERSHIP:
			ret = RecvItemOwnership();
			break;

		case HEADER_GC_QUICKSLOT_ADD:
			ret = RecvQuickSlotAddPacket();
			break;

		case HEADER_GC_QUICKSLOT_DEL:
			ret = RecvQuickSlotDelPacket();
			break;

		case HEADER_GC_QUICKSLOT_SWAP:
			ret = RecvQuickSlotMovePacket();
			break;

		case HEADER_GC_MOTION:
			ret = RecvMotionPacket();
			break;

#if defined(__BL_67_ATTR__)
		case HEADER_GC_OPEN_67_ATTR:
			ret = Recv67AttrOpenPacket();
			break;
#endif

		case HEADER_GC_SHOP:
			ret = RecvShopPacket();
			break;

#ifdef CRAFTING_SYSTEM
		case HEADER_GC_CRAFTING_OPEN:
			ret = RecvCraftingOpenPacket();
			break;
#endif

#if defined(__BL_BATTLE_ROYALE__)
		case HEADER_GC_BATTLE_ROYALE:
			ret = RecvBattleRoyale();
			break;
#endif

		case HEADER_GC_EXCHANGE:
			ret = RecvExchangePacket();
			break;

		case HEADER_GC_QUEST_INFO:
			ret = RecvQuestInfoPacket();
			break;

		case HEADER_GC_REQUEST_MAKE_GUILD:
			ret = RecvRequestMakeGuild();
			break;

		case HEADER_GC_PING:
			ret = RecvPingPacket();
			break;

#ifdef ENABLE_PINGTIME
		case HEADER_GC_PING_RTT:
			ret = RecvPingRttPacket();
			break;
#endif

		case HEADER_GC_SCRIPT:
			ret = RecvScriptPacket();
			break;

		case HEADER_GC_QUEST_CONFIRM:
			ret = RecvQuestConfirmPacket();
			break;

#ifdef ENABLE_GUILD_MARK_PASS
		case HEADER_GC_GUILDMARK_PASS:
			ret = RecvMarkPass();
			break;
#endif

		case HEADER_GC_TARGET:
			ret = RecvTargetPacket();
			break;
#ifdef ENABLE_SEND_TARGET_INFO
		case HEADER_GC_TARGET_INFO:
			ret = RecvTargetInfoPacket();
			break;
#endif
		case HEADER_GC_DAMAGE_INFO:
			ret = RecvDamageInfoPacket();
			break;
#if defined(WJ_COMBAT_ZONE)
		case HEADER_GC_RANKING_COMBAT_ZONE:
			ret = __RecvCombatZoneRankingPacket();
			break;

		case HEADER_GC_SEND_COMBAT_ZONE:
			ret = __RecvCombatZonePacket();
			break;
#endif
		case HEADER_GC_MOUNT:
			ret = RecvMountPacket();
			break;
#ifdef ENABLE_MANAGER_BANK_SYSTEM
		case HEADER_GC_BANK:
			ret = RecvAccountBankPacket();
			break;
#endif		
		case HEADER_GC_CHANGE_SPEED:
			ret = RecvChangeSpeedPacket();
			break;

#ifdef ENABLE_SHOW_CHEST_DROP
		case HEADER_GC_CHESTDROP:
			ret = RecvChestDrop();
			break;
#endif
		case HEADER_GC_PLAYER_POINTS:
			ret = __RecvPlayerPoints();
			break;

		case HEADER_GC_CREATE_FLY:
			ret = RecvCreateFlyPacket();
			break;

		case HEADER_GC_FLY_TARGETING:
			ret = RecvFlyTargetingPacket();
			break;

		case HEADER_GC_ADD_FLY_TARGETING:
			ret = RecvAddFlyTargetingPacket();
			break;

		case HEADER_GC_SKILL_LEVEL:
			ret = RecvSkillLevel();
			break;

		case HEADER_GC_SKILL_LEVEL_NEW:
			ret = RecvSkillLevelNew();
			break;

		case HEADER_GC_MESSENGER:
			ret = RecvMessenger();
			break;

		case HEADER_GC_GUILD:
			ret = RecvGuild();
			break;

		case HEADER_GC_PARTY_INVITE:
			ret = RecvPartyInvite();
			break;

		case HEADER_GC_PARTY_ADD:
			ret = RecvPartyAdd();
			break;

		case HEADER_GC_PARTY_UPDATE:
			ret = RecvPartyUpdate();
			break;

		case HEADER_GC_PARTY_REMOVE:
			ret = RecvPartyRemove();
			break;

		case HEADER_GC_PARTY_LINK:
			ret = RecvPartyLink();
			break;

		case HEADER_GC_PARTY_UNLINK:
			ret = RecvPartyUnlink();
			break;

		case HEADER_GC_PARTY_PARAMETER:
			ret = RecvPartyParameter();
			break;

		case HEADER_GC_SAFEBOX_SET:
			ret = RecvSafeBoxSetPacket();
			break;

		case HEADER_GC_SAFEBOX_DEL:
			ret = RecvSafeBoxDelPacket();
			break;

		case HEADER_GC_SAFEBOX_WRONG_PASSWORD:
			ret = RecvSafeBoxWrongPasswordPacket();
			break;

		case HEADER_GC_SAFEBOX_SIZE:
			ret = RecvSafeBoxSizePacket();
			break;

		case HEADER_GC_SAFEBOX_MONEY_CHANGE:
			ret = RecvSafeBoxMoneyChangePacket();
			break;

		case HEADER_GC_FISHING:
			ret = RecvFishing();
			break;

		case HEADER_GC_DUNGEON:
			ret = RecvDungeon();
			break;

		case HEADER_GC_TIME:
			ret = RecvTimePacket();
			break;

		case HEADER_GC_WALK_MODE:
			ret = RecvWalkModePacket();
			break;

		case HEADER_GC_CHANGE_SKILL_GROUP:
			ret = RecvChangeSkillGroupPacket();
			break;

		case HEADER_GC_REFINE_INFORMATION_NEW:
			ret = RecvRefineInformationPacket();
			break;

#ifdef ENABLE_PVP_TOURNAMENT
		case HEADER_GC_PVP_DUEL:
			ret = RecvPvPDuel();
			break;
#endif

		case HEADER_GC_SEPCIAL_EFFECT:
			ret = RecvSpecialEffect();
			break;
#ifdef M2_USE_NPC_POSITION_PACKET
		case HEADER_GC_NPC_POSITION:
			ret = RecvNPCList();
			break;
#endif
		case HEADER_GC_CHANNEL:
			ret = RecvChannelPacket();
			break;

		case HEADER_GC_VIEW_EQUIP:
			ret = RecvViewEquipPacket();
			break;

		case HEADER_GC_LAND_LIST:
#ifdef ENABLE_GUILD_BUILDING
			ret = RecvLandPacket();
#else
			{
				TPacketGCLandList kLandList;
				if (!Recv(sizeof(kLandList), &kLandList))
					ret = false;
				else
				{
					int iPacketSize = int(kLandList.size) - sizeof(TPacketGCLandList);
					if (iPacketSize > 0)
					{
						std::vector<BYTE> junk(iPacketSize);
						if (!Recv(iPacketSize, junk.data()))
							ret = false;
					}
				}
			}
#endif
			break;

			//case HEADER_GC_TARGET_CREATE:
			//	ret = RecvTargetCreatePacket();
			//	break;

		case HEADER_GC_TARGET_CREATE_NEW:
			ret = RecvTargetCreatePacketNew();
			break;

		case HEADER_GC_TARGET_UPDATE:
			ret = RecvTargetUpdatePacket();
			break;

		case HEADER_GC_TARGET_DELETE:
			ret = RecvTargetDeletePacket();
			break;

		case HEADER_GC_AFFECT_ADD:
			ret = RecvAffectAddPacket();
			break;

		case HEADER_GC_AFFECT_REMOVE:
			ret = RecvAffectRemovePacket();
			break;

		case HEADER_GC_MALL_OPEN:
			ret = RecvMallOpenPacket();
			break;

		case HEADER_GC_MALL_SET:
			ret = RecvMallItemSetPacket();
			break;

		case HEADER_GC_MALL_DEL:
			ret = RecvMallItemDelPacket();
			break;

#ifdef ENABLE_YOHARA_SYSTEM
		case HEADER_GC_SUNGMA_ATTR_UPDATE:
			ret = RecvSungmaAttrUpdatePacket();
			break;
#endif

		case HEADER_GC_LOVER_INFO:
			ret = RecvLoverInfoPacket();
			break;

		case HEADER_GC_LOVE_POINT_UPDATE:
			ret = RecvLovePointUpdatePacket();
			break;

#ifdef __RENEWAL_ADMIN_CHAT__
		case HEADER_GC_ADMINCHAT:
			ret = RecvAdminChat();
			break;
#endif

		case HEADER_GC_DIG_MOTION:
			ret = RecvDigMotionPacket();
			break;

#if defined(GUILD_RANK_SYSTEM)
		case HEADER_GC_GUILD_RANKING:
			ret = RecvGuildRanking();
			break;
#endif

		case HEADER_GC_HANDSHAKE:
			RecvHandshakePacket();
			return;
			break;

		case HEADER_GC_HANDSHAKE_OK:
			RecvHandshakeOKPacket();
			return;
			break;

#ifdef ENABLE_ITEMSHOP
		case HEADER_GC_ITEMSHOP:
		{
			ret = RecvItemShop();
			break;
		}
#endif
#ifdef ENABLE_NEW_DETAILS_GUI
		case HEADER_GC_KILL_LOG:
			ret = RecvKillLOG();
			break;
#endif
#ifdef _IMPROVED_PACKET_ENCRYPTION_
		case HEADER_GC_KEY_AGREEMENT:
			RecvKeyAgreementPacket();
			return;
			break;

		case HEADER_GC_KEY_AGREEMENT_COMPLETED:
			RecvKeyAgreementCompletedPacket();
			return;
			break;
#endif
		case HEADER_GC_SPECIFIC_EFFECT:
			ret = RecvSpecificEffect();
			break;

#ifdef ENABLE_HUNTING_SYSTEM
			case HEADER_GC_HUNTING_OPEN_MAIN:
				ret = RecvHuntingOpenWindowMain();
				break;

			case HEADER_GC_HUNTING_OPEN_SELECT:
				ret = RecvHuntingOpenWindowSelect();
				break;

			case HEADER_GC_HUNTING_OPEN_REWARD:
				ret = RecvHuntingOpenWindowReward();
				break;

			case HEADER_GC_HUNTING_UPDATE:
				ret = RecvHuntingUpdate();
				break;

			case HEADER_GC_HUNTING_RECIVE_RAND_ITEMS:
				ret = RecvHuntingRandomItems();
				break;
#endif

#ifdef ENABLE_HORSE_REWORK
		case HEADER_GC_HORSE_MANAGER:
			ret = RecvHorseManagerPacket();
			break;
#endif

#ifdef __FATAL_FURY__
		case HEADER_GC_FATAL_FURY:
			ret = RecvFatalFuryPacket();
			break;
#endif

#ifdef COSTUME_SHOP_RENEWAL
		case HEADER_GC_COSTUME_SHOP:
			ret = RecvCostumeShopPacket();
			break;
#endif

#ifdef ENABLE_TRACK_FARM
		case HEADER_GC_FARMING_SESSION:
			ret = RecvFarmingSessionPacket();
			break;
#endif

#ifdef ENABLE_LEGENDARY_METIN_STONE
		case HEADER_GC_LEGENDARY_STONE:
			ret = RecvLegendaryStonePacket();
			break;
#endif


		case HEADER_GC_DRAGON_SOUL_REFINE:
			ret = RecvDragonSoulRefine();
			break;

#ifdef ENABLE_ENTITY_PRELOADING
		case HEADER_GC_PRELOAD_ENTITIES:
			ret = RecvPreloadEntitiesPacket();
			break;
#endif
#ifdef ENABLE_FLY_MOUNT
		case HEADER_GC_NEW_MOVEMENTS:
			ret = RecvNewMovementsPacket();
			break;
#endif

#ifdef ENABLE_ENTITY_LOADING
		case HEADER_GC_ENTITY:
			ret = RecvEntity();
			break;
#endif
			
#ifdef ENABLE_SWITCHBOT
			case HEADER_GC_SWITCHBOT:
				ret = RecvSwitchbotPacket();
				break;
#endif
			
#ifdef ENABLE_SWITCHBOT_WORLDARD
		case HEADER_GC_SWITCHBOT:
			ret = RecvSwitchBot();
			break;
#endif

#ifdef ENABLE_EQUIPMENT_CHANGER
		case HEADER_GC_EQUIPMENT_CHANGER:
			ret = RecvEquipmentChanger();
			break;
#endif

#ifdef ENABLE_ITEM_STICKER_SYSTEM
		case HEADER_GC_ITEM_STICKER:
			ret = RecvItemStickerPacket();
			break;
#endif

#ifdef ENABLE_INVENTORY_VIEWER
		case HEADER_GC_INVENTORY_VIEWER:
			ret = RecvInventoryViewerPacket();
			break;
#endif

#ifdef ENABLE_MAILBOX
		case HEADER_GC_MAILBOX_PROCESS:
			ret = RecvMailboxProcess();
			break;

		case HEADER_GC_MAILBOX:
			ret = RecvMailbox();
			break;

		case HEADER_GC_MAILBOX_ADD_DATA:
			ret = RecvMailboxAddData();
			break;

		case HEADER_GC_MAILBOX_ALL:
			ret = RecvMailboxAll();
			break;

		case HEADER_GC_MAILBOX_UNREAD:
			ret = RecvMailboxUnread();
			break;
#endif

#ifdef NEW_WORD_BOSS_SYSTEM
		case HEADER_GC_WORLD_BOSS:
			ret = RecvWorldBossPacket();
			break;
#endif

		case HEADER_GC_UNK_213: // @fixme007
			ret = RecvUnk213();
			break;
#ifdef ENABLE_SASH_SYSTEM
		case HEADER_GC_SASH:
			ret = RecvSashPacket();
			break;
#endif
#ifdef ENABLE_CALENDAR_SYSTEM
		case HEADER_GC_CALENDAR_SYSTEM:
			ret = RecvCalendarSystem();
			break;

		case HEADER_GC_CALENDAR_SYSTEM_ADM:
			ret = RecvCalendarSystemADM();
			break;
#endif


#ifdef ENABLE_DUNGEON_INFO
		case HEADER_GC_DUNGEON_INFO_SYSTEM:
			ret = RecvDungeonInfoPacket();
			break;
#endif
#ifdef ENABLE_ARENA_MATCH
		case HEADER_GC_ARENA_KILL_BAR:
			ret = RecvArenaKillBarPacket();
			break;
#endif
#ifdef ENABLE_BATTLEPASS
		case net_battlepass::HEADER_GC_BATTLEPASS:
			ret = BattlePassManager::RecvBattlePassPacket();
			break;
#endif
#ifdef ENABLE_KINGDOMS_WAR
		case HEADER_GC_KINGDOMSWAR:
			ret = RecvKingdomsWarPacket();
			break;
#endif
#ifdef ENABLE_DROP_ITEM_WORLDARD
		case HEADER_GC_DROP_ITEM_SYSTEM:
			ret = RecvDropItemPacket();
			break;
#endif
#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
		case HEADER_GC_CUBE_RENEWAL:
			ret = RecvCubeRenewalPacket();
			break;
#endif

#ifdef BATTLEPASS_WORLDARD
		case HEADER_GC_BATTLEPASS:
			ret = RecvBattlePassPacket();
			break;
#endif
#ifdef TOURNAMENT_PVP_SYSTEM
		case HEADER_GC_TOURNAMENT_ADD:
			ret = RecvTournamentAdd();
			break;
#endif
#ifdef ENABLE_EVENT_MANAGER
		case HEADER_GC_EVENT_MANAGER:
			ret = RecvEventManager();
			break;
#endif

#ifdef ENABLE_EXCHANGE_LOG
		case HEADER_GC_EXCHANGE_LOG:
			ret = RecvExchangeLog();
			break;
#endif
#ifdef ENABLE_MINI_GAME_CATCH_KING
		case HEADER_GC_MINI_GAME_CATCH_KING:
			ret = RecvMiniGameCatchKingPacket();
			break;
#endif
#ifdef ENABLE_FISH_EVENT
		case HEADER_GC_FISH_EVENT_INFO:
			ret = RecvFishEventInfo();
			break;
#endif
#ifdef ENABLE_MINIGAME_BNW
		case HEADER_GC_MINIGAME_BNW:
			ret = RecvMinigameBnw();
			break;
#endif
#ifdef ENABLE_RANKING
		case HEADER_GC_RANKING_SEND:
			ret = RecvRankingTable();
			break;
#endif
#ifdef ENABLE_GAME_STATISTICS
		case HEADER_GC_GAME_STATISTICS:
			ret = RecvGameStatistics();
			break;
		case HEADER_GC_GAME_STATISTICS_PERSONAL:
			ret = RecvGameStatisticsPersonal();
			break;
#endif
#ifdef ENABLE_STACK_ATTR
		case HEADER_GC_STACK_ATTR_ITEM:
			ret = RecvStackAttrItem();
			break;
#endif
#ifdef __BUFFI_SUPPORT__
		case HEADER_GC_BUFFI_SKILL:
			ret = RecvBuffiSkill();
			break;
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
			case HEADER_GC_NEW_OFFLINESHOP:
				ret = RecvOfflineshopPacket();
				break;
#endif
#ifdef USE_CAPTCHA_SYSTEM
        case HEADER_GC_CAPTCHA:
        {
            ret = RecvCaptcha();
            break;
        }
#endif
#ifdef ENABLE_ACCUMULATE_DAMAGE_DISPLAY
		case HEADER_GC_HIT_COUNT_INFO:
			ret = RecvHitCountInfo();
			break;
#endif
#if defined(ENABLE_VOICE_CHAT)
		case HEADER_GC_VOICE_CHAT:
			ret = RecvVoiceChatPacket();
			break;
#endif
#ifdef USE_CRYSTAL_SYSTEM
		case HEADER_GC_SHARD_CRAFT:
		{
			ret = RecvShardCraft();
			break;
		}
#endif
		default:
			ret = RecvDefaultPacket(header);
			break;
		}
#ifdef __PERFORMANCE_CHECK__
		DWORD timeEndPacket = timeGetTime();

		{
			PERF_PacketInfo& rkPacketInfo = kMap_kPacketInfo[header];
			rkPacketInfo.dwCount++;
			rkPacketInfo.dwTime += timeEndPacket - timeBeginPacket;
		}

		{
			PERF_PacketInfo& rkPacketInfo = gs_kPacketTimeAnalyzer.m_kMap_kPacketInfo[header];
			rkPacketInfo.dwCount++;
			rkPacketInfo.dwTime += timeEndPacket - timeBeginPacket;
		}
#endif
	}

#ifdef __PERFORMANCE_CHECK__
	DWORD timeEndDispatch = timeGetTime();

	if (timeEndDispatch - timeBeginDispatch > 2)
	{
		static FILE* fp = fopen("perf_dispatch_packet.txt", "w");

		fprintf(fp, "delay %d\n", timeEndDispatch - timeBeginDispatch);
		for (std::map<DWORD, PERF_PacketInfo>::iterator i = kMap_kPacketInfo.begin(); i != kMap_kPacketInfo.end(); ++i)
		{
			if (i->second.dwTime > 0)
				fprintf(fp, "header %d: count %d, time %d\n", i->first, i->second.dwCount, i->second.dwTime);
		}
		fputs("====\n", fp);
		fflush(fp);
	}
#endif

	if (!ret)
		RecvErrorPacket(header);

	static DWORD s_nextRefreshTime = ELTimer_GetMSec();
	static DWORD s_nextFileCheckTime = ELTimer_GetMSec();

	DWORD curTime = ELTimer_GetMSec();

	//if (s_nextRefreshTime > curTime)
	//	return;


	if (s_nextFileCheckTime <= curTime)
	{
		// FileCheckRoutine();
		// FileCheckPack();
		// FileChecks();
		s_nextFileCheckTime = curTime + 800;
	}

	// One heavy UI window per frame after SetGamePhase (first-view hitch cut).
	// Negative step = delay frames so first renders are not fighting UI refresh.
	if (m_nFirstViewUiStaggerStep < 0)
	{
		++m_nFirstViewUiStaggerStep;
		if (m_nFirstViewUiStaggerStep == 0)
			m_nFirstViewUiStaggerStep = 1;
	}
	else if (m_nFirstViewUiStaggerStep == 1)
	{
#ifdef AET2_GRASS_GPU
		// After ~20 settle frames terrain height is ready — same moment other
		// first-view graphics re-arm. Enter-time plant often kept=0 (empty forever).
		CPythonSystem::Instance().ForceGrassRebuildOnEnter();
#endif
		__RefreshCharacterWindow();
		m_nFirstViewUiStaggerStep = 2;
	}
	else if (m_nFirstViewUiStaggerStep == 2)
	{
		__RefreshInventoryWindow();
		m_nFirstViewUiStaggerStep = 3;
	}
	else if (m_nFirstViewUiStaggerStep == 3)
	{
		__RefreshEquipmentWindow();
		m_nFirstViewUiStaggerStep = 4;
	}
	else if (m_nFirstViewUiStaggerStep == 4)
	{
		__RefreshSkillWindow();
		m_nFirstViewUiStaggerStep = 0;
		STARTUP_LOG("SetGamePhase: UI stagger DONE");
	}

	if (m_isRefreshCharacterWnd)
	{
		m_isRefreshCharacterWnd = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshCharacter", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshEquipmentWnd)
	{
		m_isRefreshEquipmentWnd = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshEquipment", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshInventoryWnd)
	{
		m_isRefreshInventoryWnd = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshInventory", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshExchangeWnd)
	{
		m_isRefreshExchangeWnd = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshExchange", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshSkillWnd)
	{
		m_isRefreshSkillWnd = false;
		// Tracef("HORSEDBG CLIENT_PYCALL RefreshSkill trigger\n");
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshSkill", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshSafeboxWnd)
	{
		m_isRefreshSafeboxWnd = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshSafebox", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshMallWnd)
	{
		m_isRefreshMallWnd = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshMall", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshStatus)
	{
		m_isRefreshStatus = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshStatus", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshMessengerWnd)
	{
		m_isRefreshMessengerWnd = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshMessenger", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshGuildWndInfoPage)
	{
		m_isRefreshGuildWndInfoPage = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildInfoPage", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshGuildWndBoardPage)
	{
		m_isRefreshGuildWndBoardPage = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildBoardPage", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshGuildWndMemberPage)
	{
		m_isRefreshGuildWndMemberPage = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildMemberPage", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshGuildWndMemberPageGradeComboBox)
	{
		m_isRefreshGuildWndMemberPageGradeComboBox = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildMemberPageGradeComboBox", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshGuildWndSkillPage)
	{
		m_isRefreshGuildWndSkillPage = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildSkillPage", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}

	if (m_isRefreshGuildWndGradePage)
	{
		m_isRefreshGuildWndGradePage = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildGradePage", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}
	if (m_isRefreshAffectWindow)
	{
		m_isRefreshAffectWindow = false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshAffectWindow", Py_BuildValue("()"));
		s_nextRefreshTime = curTime + 300;
	}
#ifdef USE_OFFLINESHOP_SEARCH_V2
    if (m_isRefreshShopSearchWnd)
    {
        m_isRefreshShopSearchWnd = false;
        PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshShopSearch", Py_BuildValue("()"));
        s_nextRefreshTime = curTime + 300;
    }
#endif

	//CHAR szGame[] = { 'G', 'a', 'm', 'e', 0x0 };
	//if (!strcmp(m_strPhase.c_str(), szGame))
	//{
	//	CCheatDetectQueueMgr::Instance().OnTick();
	//}
}

void CPythonNetworkStream::__InitializeGamePhase()
{
	__ServerTimeSync_Initialize();

	m_isRefreshStatus = false;
	m_isRefreshCharacterWnd = false;
	m_isRefreshEquipmentWnd = false;
	m_isRefreshInventoryWnd = false;
	m_isRefreshExchangeWnd = false;
	m_isRefreshSkillWnd = false;
	m_isRefreshSafeboxWnd = false;
	m_isRefreshMallWnd = false;
	m_isRefreshMessengerWnd = false;
	m_isRefreshGuildWndInfoPage = false;
	m_isRefreshGuildWndBoardPage = false;
	m_isRefreshGuildWndMemberPage = false;
	m_isRefreshGuildWndMemberPageGradeComboBox = false;
	m_isRefreshGuildWndSkillPage = false;
	m_isRefreshGuildWndGradePage = false;
	m_isRefreshAffectWindow = false;
#ifdef USE_OFFLINESHOP_SEARCH_V2
    m_isRefreshShopSearchWnd = false;
#endif

	m_EmoticonStringVector.clear();

	m_pInstTarget = NULL;
}

void CPythonNetworkStream::__PreloadMapEnvironment(long lGlobalX, long lGlobalY)
{
	HANG_SCOPE("PreloadMapEnv");
	CPythonBackground& rkBgMgr = CPythonBackground::Instance();
	if (!rkBgMgr.IsMapReady())
		return;

#ifdef ENABLE_FIX_MOBS_LAG
	// Grace period inainte de orice update greu - evita hitch la reveal.
	CPythonApplication::Instance().OnMapTransition();
#endif

	long lLocalX = lGlobalX;
	long lLocalY = lGlobalY;
	__GlobalPositionToLocalPosition(lLocalX, lLocalY);

	const float fLocalX = float(lLocalX);
	const float fLocalY = float(lLocalY);
	const float fHeight = rkBgMgr.GetHeight(fLocalX, fLocalY);

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("LOADING", "PreloadMapEnvironment local=(%.0f,%.0f) map=%s",
		fLocalX, fLocalY, rkBgMgr.GetWarpMapName());
#endif
	HANG_NOTE("Preload", "map=%s local=(%.0f,%.0f)", rkBgMgr.GetWarpMapName(), fLocalX, fLocalY);

	rkBgMgr.Update(fLocalX, fLocalY, fHeight);
	rkBgMgr.UpdateAroundAmbience(fLocalX, fLocalY, fHeight);

	// Entity/map object preload ramane incremental in OnProcess (ProcessDeferredEntityPreload).
	// PreloadAllObjects + FlushEntityPreloadQueue sync blocau loading/warp.
}

void CPythonNetworkStream::Warp(long lGlobalX, long lGlobalY)
{
	HANG_SET_MAP_TRANSITION(true);
	HANG_SET_PHASE("Warp");
	HANG_SCOPE("Warp");
	HANG_NOTE("Warp", "START global=(%ld,%ld) phase=%s map=%s",
		lGlobalX, lGlobalY, m_strPhase.c_str(), CPythonBackground::Instance().GetWarpMapName());
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("WARP", "Warp() START global=(%ld,%ld) c++_phase=%s map=%s",
		lGlobalX, lGlobalY, m_strPhase.c_str(), CPythonBackground::Instance().GetWarpMapName());
#endif
	auto& rkBgMgr = CPythonBackground::Instance();

	// /rewarp same-map: skip Destroy/LoadMap. Cross-map MUST full remount.
	CMapManager::TMapInfo* pkMapInfo = rkBgMgr.GlobalPositionToMapInfo((DWORD)lGlobalX, (DWORD)lGlobalY);
	const bool bSameMapReady = rkBgMgr.IsMapReady()
		&& pkMapInfo
		&& HasGamePhaseWindow()
		&& (0 == stricmp(pkMapInfo->m_strName.c_str(), rkBgMgr.GetWarpMapName()));

	if (bSameMapReady)
	{
		long lLocalX = lGlobalX;
		long lLocalY = lGlobalY;
		__GlobalPositionToLocalPosition(lLocalX, lLocalY);

		const DWORD tLight = GetTickCount();
		STARTUP_LOG_METRICS("Warp LIGHT same-map=%s local=(%ld,%ld) — skip Destroy/LoadMap",
			pkMapInfo->m_strName.c_str(), lLocalX, lLocalY);

		float fHeight = rkBgMgr.GetHeight(float(lLocalX), float(lLocalY));
		IAbstractApplication& rkApp = IAbstractApplication::GetSingleton();
		rkApp.SetCenterPosition(float(lLocalX), float(lLocalY), fHeight);

		rkBgMgr.Update(float(lLocalX), float(lLocalY), fHeight);
		rkBgMgr.UpdateAroundAmbience(float(lLocalX), float(lLocalY), fHeight);
		// Same-map LIGHT (WARP_LOCAL / dungeon floor hops): do NOT ForceGrassRebuild /
		// ApplyRuntimeGraphicsSettings here. ReleaseGrass+replant every hop freezes
		// the client after a few teleports; grass is already live from map enter.
		__ShowMapName(lLocalX, lLocalY);

		m_bAwaitingMapPreloadBeforeStartGame = FALSE;
		m_bMapPreloadStep = 0;

		STARTUP_LOG("Warp LIGHT DONE (+%ums)", GetTickCount() - tLight);
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("WARP", "Warp() LIGHT END local=(%ld,%ld) map=%s (+%ums)",
			lLocalX, lLocalY, rkBgMgr.GetWarpMapName(), GetTickCount() - tLight);
#endif
		HANG_NOTE("Warp", "LIGHT END local=(%ld,%ld) map=%s", lLocalX, lLocalY, rkBgMgr.GetWarpMapName());
		HANG_SET_MAP_TRANSITION(false);
		HANG_SET_PHASE(m_strPhase.c_str());
		return;
	}

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("WARP", "Background::Destroy()");
#endif
	// NOTE: Do NOT Clear TextureCache here. With ENABLE_MAP_INSTANCE_CACHE a
	// cache-hit remount keeps map GPU objects but a wiped decode LRU forces a
	// synchronous re-decode storm → Windows "Not Responding" on the loading
	// splash (village↔spider re-enter). TextureCache::Clear stays in
	// __DetachDensePackTrackers (actor teardown) only.
#ifdef ENABLE_MAP_INSTANCE_CACHE
	// Do not Destroy — that would wipe the map instance cache.
	// LoadMap parks the active map / restores from cache.
	if (!rkBgMgr.IsMapOutdoor())
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("WARP", "Background::Create() (no map shell)");
#endif
		HANG_SCOPE("Warp.BgCreate");
		rkBgMgr.Create();
	}
#else
	{
		HANG_SCOPE("Warp.BgDestroy");
		rkBgMgr.Destroy();
	}
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("WARP", "Background::Create()");
#endif
	{
		HANG_SCOPE("Warp.BgCreate");
		rkBgMgr.Create();
	}
#endif

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("WARP", "Background::Warp(%ld,%ld)", lGlobalX, lGlobalY);
#endif
	{
		HANG_SCOPE("Warp.BgWarp");
		rkBgMgr.Warp(lGlobalX, lGlobalY);
	}
	rkBgMgr.RefreshShadowLevel();
	rkBgMgr.SelectViewDistanceNum(CPythonBackground::DISTANCE0);

	// CRITICAL: convert AFTER LoadMap — map base (m_dwBaseX/Y) is only valid then.
	// Computing local before Destroy/LoadMap put the camera on wrong coords (sky only).
	long lLocalX = lGlobalX;
	long lLocalY = lGlobalY;
	__GlobalPositionToLocalPosition(lLocalX, lLocalY);

	float fHeight = 0.0f;
	if (rkBgMgr.IsMapReady())
		fHeight = rkBgMgr.GetHeight(float(lLocalX), float(lLocalY));

	IAbstractApplication& rkApp = IAbstractApplication::GetSingleton();
	rkApp.SetCenterPosition(float(lLocalX), float(lLocalY), fHeight);

	__ShowMapName(lLocalX, lLocalY);

#ifdef ENABLE_MAP_INSTANCE_CACHE
	if (rkBgMgr.WasLastLoadFromCache())
	{
		m_bAwaitingMapPreloadBeforeStartGame = FALSE;
		m_bMapPreloadStep = 0;
		STARTUP_LOG_METRICS("Warp CACHE HIT — skip PreloadAllObjects await local=(%ld,%ld)",
			lLocalX, lLocalY);
	}
	else
#endif
	{
		m_bAwaitingMapPreloadBeforeStartGame = TRUE;
		m_bMapPreloadStep = 0;
		m_lMapPreloadGlobalX = lGlobalX;
		m_lMapPreloadGlobalY = lGlobalY;
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		CPythonBackground::Instance().ResetPreloadAllObjectsProgress();
#endif
	}
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("WARP", "Warp() END local=(%ld,%ld) map=%s", lLocalX, lLocalY, rkBgMgr.GetWarpMapName());
#endif
	HANG_NOTE("Warp", "END local=(%ld,%ld) map=%s", lLocalX, lLocalY, rkBgMgr.GetWarpMapName());
	HANG_SET_MAP_TRANSITION(false);
	HANG_SET_PHASE(m_strPhase.c_str());
}

void CPythonNetworkStream::__ShowMapName(long lLocalX, long lLocalY)
{
	if (!m_apoPhaseWnd[PHASE_WINDOW_GAME])
		return;

	const std::string& c_rstrMapFileName = CPythonBackground::Instance().GetWarpMapName();
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ShowMapName", Py_BuildValue("(sii)", c_rstrMapFileName.c_str(), lLocalX, lLocalY));

}

void CPythonNetworkStream::__ResetSkinnedInstStickyAfterLocalWarp()
{
	// Same-map atlas goto keeps remotes; still must drop VS_INST trackers and sticky
	// SkipCS/SkipSharedPose or Fire Phoenix packs rematerialize as exploded bones.
	MarkDensePackTeardown(750);
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CMobSkinnedInstancedRenderer::Instance().ResetFrame();
	CPlayerSkinnedInstancedRenderer::Instance().ResetFrame();
	{
		CPythonCharacterManager& rkMgr = CPythonCharacterManager::Instance();
		for (CPythonCharacterManager::CharacterIterator it = rkMgr.CharacterInstanceBegin();
			it != rkMgr.CharacterInstanceEnd(); ++it)
		{
			CInstanceBase* pInst = *it;
			if (!pInst)
				continue;
			CActorInstance& rkA = pInst->GetGraphicThingInstanceRef();
			const DWORD lodN = rkA.GetLODControllerCount();
			for (DWORD li = 0; li < lodN; ++li)
			{
				CGrannyLODController* pLod = rkA.GetLODControllerPointer(li);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI)
					continue;
#ifdef ENABLE_MESH_DEFORM_CS
				pMI->SetSkipMeshDeformCS(false);
				pMI->SetMeshDeformBatchAllowed(false);
				pMI->SetSkipDeformMeshRender(false);
				pMI->SetSkipRigidMeshRender(false);
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				pMI->ClearMeshDeformBatchBinding();
#endif
#endif
				pMI->SetSkipSharedPoseDeform(false);
				pMI->SetSharedPoseDonor(nullptr);
			}
		}
	}
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	SHADERMANAGER.BeginMeshDeformBatchFrame();
#endif
}

void CPythonNetworkStream::__DetachDensePackTrackers(bool bClearTextureCache)
{
	// Hold VS_INST Flush/Collect off while actors are deleted (same-core stays "Game").
	// Longer hold — dense warp still UAFd mid-Flush at 750ms with 200+ actors.
	MarkDensePackTeardown(1500);

	// Warp dumps: AV in CTextureCache hashmap erase during map reload. Drop decoded
	// pixel LRU before FX/actor teardown so Put/Get cannot touch a mid-destroy cache.
	// NEVER clear on same-map WARP_LOCAL: map shell stays mounted (MAP_INSTANCE_CACHE)
	// and a wiped LRU forces a full synchronous re-decode → Not Responding (spider /
	// blue dragon / any multifloor WarpAll hop).
#ifdef ENABLE_TEXTURE_CACHE
	if (bClearTextureCache)
		CResourceManager::Instance().GetTextureCache().Clear();
#endif

	// Order: FX/flying first (attach bones), then VS_INST/Metin trackers, then CS batch.
	CFlyingManager::Instance().DeleteAllInstances();
	CEffectManager::Instance().DeleteAllInstances();
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	// Abandon trackers FIRST — never walk actors then MarkPoseDirty (that forced
	// texture/pose reloads during DeleteInstance and corrupted TextureCache).
	CMobSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CPlayerSkinnedInstancedRenderer::Instance().AbandonAllTracked();
	CMobSkinnedInstancedRenderer::Instance().ResetFrame();
	CPlayerSkinnedInstancedRenderer::Instance().ResetFrame();
	// Purge sticky SkipCS only — no MarkPoseDirty (warp crash / TextureCache AV).
	{
		CPythonCharacterManager& rkMgr = CPythonCharacterManager::Instance();
		for (CPythonCharacterManager::CharacterIterator it = rkMgr.CharacterInstanceBegin();
			it != rkMgr.CharacterInstanceEnd(); ++it)
		{
			CInstanceBase* pInst = *it;
			if (!pInst)
				continue;
			CActorInstance& rkA = pInst->GetGraphicThingInstanceRef();
			const DWORD lodN = rkA.GetLODControllerCount();
			for (DWORD li = 0; li < lodN; ++li)
			{
				CGrannyLODController* pLod = rkA.GetLODControllerPointer(li);
				if (!pLod || !pLod->isModelInstance())
					continue;
				CGrannyModelInstance* pMI = pLod->GetModelInstance();
				if (!pMI)
					continue;
#ifdef ENABLE_MESH_DEFORM_CS
				pMI->SetSkipMeshDeformCS(false);
				pMI->SetMeshDeformBatchAllowed(false);
				pMI->SetSkipDeformMeshRender(false);
				pMI->SetSkipRigidMeshRender(false);
#endif
				pMI->SetSkipSharedPoseDeform(false);
				pMI->SetSharedPoseDonor(nullptr);
			}
			if (CActorInstance* pHorse = pInst->GetHorseActorPtr())
			{
				const DWORD hLod = pHorse->GetLODControllerCount();
				for (DWORD li = 0; li < hLod; ++li)
				{
					CGrannyLODController* pLod = pHorse->GetLODControllerPointer(li);
					if (!pLod || !pLod->isModelInstance())
						continue;
					CGrannyModelInstance* pMI = pLod->GetModelInstance();
					if (!pMI)
						continue;
#ifdef ENABLE_MESH_DEFORM_CS
					pMI->SetSkipMeshDeformCS(false);
					pMI->SetMeshDeformBatchAllowed(false);
					pMI->SetSkipDeformMeshRender(false);
					pMI->SetSkipRigidMeshRender(false);
#endif
					pMI->SetSkipSharedPoseDeform(false);
					pMI->SetSharedPoseDonor(nullptr);
				}
			}
		}
	}
#endif
#if defined(ENABLE_METIN_INSTANCED_FX) && ENABLE_METIN_INSTANCED_FX \
	&& defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
	if (CMetinInstancedRenderer::Instance().IsActive())
		CMetinInstancedRenderer::Instance().ResetFrame();
#endif
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
	SHADERMANAGER.BeginMeshDeformBatchFrame();
#endif
}

void CPythonNetworkStream::__LeaveGamePhase()
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	CWarpChannelDebug::LogPhaseLeave("Game");
#endif
#if defined(ENABLE_ENTITY_PRELOADING) || defined(ENABLE_ENTITY_LOADING)
	ClearEntityPreloadQueue();
#endif
#ifdef ENABLE_ENTITY_LOADING
	CPythonCharacterManager::Instance().ClearEntityMap();
#endif

	CInstanceBase::ClearPVPKeySystem();

	// Drop FX / flying BEFORE actors — sim-share + attach bones UAF on warp.
	__DetachDensePackTrackers();

	__ClearNetworkActorManager();

	m_bComboSkillFlag = FALSE;

#if defined(ENABLE_VOICE_CHAT)
	VoiceChat::Instance().Destroy();
#endif

	IAbstractCharacterManager& rkChrMgr = IAbstractCharacterManager::GetSingleton();
	rkChrMgr.Destroy();

	CPythonItem& rkItemMgr = CPythonItem::Instance();
	rkItemMgr.Destroy();
#ifdef ENABLE_IKASHOP_RENEWAL
#ifdef ENABLE_IKASHOP_ENTITIES
	CPythonIkarusShop::instance().DeleteEntities();
#endif
#endif
}

void CPythonNetworkStream::SetGamePhase()
{
	HANG_SET_PHASE("Game");
	HANG_NOTE("Game", "SetGamePhase from=%s mainVID=%u", m_strPhase.c_str(), m_dwMainActorVID);
	STARTUP_LOG_METRICS("SetGamePhase ENTER from=%s mainVID=%u", m_strPhase.c_str(), m_dwMainActorVID);
	if ("Game" != m_strPhase)
		m_phaseLeaveFunc.Run();

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	CPythonApplication::Instance().ResetOriginsFpsClocks();
#endif

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("GAME", "SetGamePhase ENTER from=%s mainVID=%u", m_strPhase.c_str(), m_dwMainActorVID);
	CWarpChannelDebug::LogPhaseEnter("Game", "Python SetGamePhase will be triggered from OnProcess when m_isStartGame");
	if (CWarpChannelDebug::IsActive())
		WARP_DBG_END("entered Game phase");
#endif

	Tracen("");
	Tracen("## Network - Game Phase ##");
	Tracen("");

	m_strPhase = "Game";

	if (!__DirectEnterMode_IsWarp())
		__DirectEnterMode_Initialize();


#ifdef ENABLE_TARGET_PING
	{
		const DWORD dwPing = CPythonApplication::Instance().GetPingTime();
		if (dwPing > 0)
			SendReportPingPacket(dwPing);
	}
#endif

	m_dwChangingPhaseTime = ELTimer_GetMSec();
	m_phaseProcessFunc.Set(this, &CPythonNetworkStream::GamePhase);
	m_phaseLeaveFunc.Set(this, &CPythonNetworkStream::__LeaveGamePhase);

	STARTUP_LOG_FIRST_VIEW("SetGamePhase");
	CPythonApplication::Instance().SkipRenderBuffering(3000);
	CPythonApplication::Instance().ResetFrameSchedule();
	STARTUP_LOG("SetGamePhase: SkipRenderBuffering(3000) + ResetFrameSchedule");

#if defined(ENABLE_VOICE_CHAT)
	VoiceChat::Instance().Initialize();
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_ReloadVoiceChatVolumes", Py_BuildValue("()"));
#endif

	// Main Character 등록O

	IAbstractPlayer& rkPlayer = IAbstractPlayer::GetSingleton();
	rkPlayer.SetMainCharacterIndex(GetMainActorVID());

#ifdef ENABLE_TRACK_WINDOW
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "TrackWindowUpdate", Py_BuildValue("()"));
#endif

	// Login / re-enter: status sync now; heavy UI delayed past first render frames.
	__RefreshStatus();
	m_nFirstViewUiStaggerStep = -20; // delay frames so first renders stay fluid
	STARTUP_LOG("SetGamePhase: UI stagger delayed 20 frames");
#ifdef ENABLE_FIX_MOBS_LAG
	CPythonApplication::Instance().ArmFirstViewGrace(1000);
#endif

	// Smooth reveal al caracterului principal (fara pop-in + fara preload burst).
	{
		CInstanceBase* pkInstMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (pkInstMain)
			pkInstMain->BeginSmoothWarpAppear(1.0f);
	}

#ifdef AET2_GRASS_GPU
	// Same end-state as toggling Low→High in Options (pulse + Release + soft-fill).
	{
		CPythonSystem::Instance().ApplyRuntimeGraphicsSettings();
		CPythonSystem::Instance().ForceGrassRebuildOnEnter();
	}
#endif

	if (m_poHandler)
		PyCallClassMemberFunc(m_poHandler, "OnCppGamePhaseEntered", Py_BuildValue("()"));
}

bool CPythonNetworkStream::RecvCheatBlacklist()
{
	TPacketGCCheatBlacklist kBlacklistPacket;

	if (!Recv(sizeof(kBlacklistPacket), &kBlacklistPacket))
	{
		return false;
	}

	return true;
}


#ifdef ENABLE_SEND_TARGET_INFO
bool CPythonNetworkStream::SendTargetInfoLoadPacket(DWORD dwVID)
{
	TPacketCGTargetInfoLoad TargetInfoLoadPacket;
	TargetInfoLoadPacket.header = HEADER_CG_TARGET_INFO_LOAD;
	TargetInfoLoadPacket.vid = dwVID;

	if (!Send(sizeof(TargetInfoLoadPacket), &TargetInfoLoadPacket))
		return false;

	return SendSequence();
}
#endif

bool CPythonNetworkStream::RecvObserverAddPacket()
{
	TPacketGCObserverAdd kObserverAddPacket;
	if (!Recv(sizeof(kObserverAddPacket), &kObserverAddPacket))
		return false;

	CPythonMiniMap::Instance().AddObserver(
		kObserverAddPacket.vid,
		kObserverAddPacket.x * 100.0f,
		kObserverAddPacket.y * 100.0f);

	return true;
}

bool CPythonNetworkStream::RecvUnk213() // @fixme007
{
	TPacketGCUnk213 kUnk213Packet;
	if (!Recv(sizeof(TPacketGCUnk213)), &kUnk213Packet)
		return false;
	return true;
}

bool CPythonNetworkStream::RecvObserverRemovePacket()
{
	TPacketGCObserverAdd kObserverRemovePacket;
	if (!Recv(sizeof(kObserverRemovePacket), &kObserverRemovePacket))
		return false;

	CPythonMiniMap::Instance().RemoveObserver(
		kObserverRemovePacket.vid
	);

	return true;
}

bool CPythonNetworkStream::RecvObserverMovePacket()
{
	TPacketGCObserverMove kObserverMovePacket;
	if (!Recv(sizeof(kObserverMovePacket), &kObserverMovePacket))
		return false;

	CPythonMiniMap::Instance().MoveObserver(
		kObserverMovePacket.vid,
		kObserverMovePacket.x * 100.0f,
		kObserverMovePacket.y * 100.0f);

	return true;
}

#ifdef ENABLE_WARP_KEY
bool CPythonNetworkStream::RecvWarpKeyPacket()
{
	TPacketGCWarpKey packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	SetWarpKey(packet.warp_key);
	return true;
}
#endif

bool CPythonNetworkStream::RecvWarpPacket()
{
    TPacketGCWarp kWarpPacket;
    if (!Recv(sizeof(kWarpPacket), &kWarpPacket))
    {
        return false;
    }

#ifdef ENABLE_WARP_KEY
	SetWarpKey(kWarpPacket.warp_key);
#endif

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG_BEGIN("RecvWarpPacket channel teleport");
	WARP_DBG("WARP-PKT", "HEADER_GC_WARP addr=0x%08X port=%u slot=%u",
		(DWORD)kWarpPacket.lAddr, kWarpPacket.wPort, m_dwSelectedCharacterIndex);
#endif
	HANG_NOTE("WarpPkt", "HEADER_GC_WARP addr=0x%08X port=%u", (DWORD)kWarpPacket.lAddr, kWarpPacket.wPort);
	HANG_SET_PHASE("WarpReconnect");

	if ((__DirectEnterMode_IsWarp() || m_bHandShakeAwaitingReply) &&
		(m_strPhase == "HandShake" || m_strPhase == "Login" || m_strPhase == "Select" || m_strPhase == "Loading"))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("WARP-PKT", "Ignored duplicate GC_WARP (warp transition already in progress, phase=%s)",
			m_strPhase.c_str());
#endif
		return true;
	}

    __DirectEnterMode_Set(m_dwSelectedCharacterIndex, true);
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("WARP-PKT", "DirectEnterMode set slot=%u isWarp=1, scheduling connect", m_dwSelectedCharacterIndex);
#endif

	m_dwWarpReconnectAddr = (DWORD)kWarpPacket.lAddr;
	m_wWarpReconnectPort = kWarpPacket.wPort;
	m_bHasWarpReconnectTarget = TRUE;
	m_dwWarpReconnectAttempt = 0;
	m_bWarpReconnectScheduled = FALSE;
	m_bHandShakeAwaitingReply = FALSE;
	m_dwHandShakeRetryCount = 0;
	m_dwHandShakeEchoTime = 0;

	// Cover first so the wipe below never flashes an empty world.
	ClearLoadingPhaseWindow();
	if (m_poHandler)
		PyCallClassMemberFunc(m_poHandler, "ShowLoadingCoverInstant", Py_BuildValue("()"));

	// Dense pack: destroy actors NOW — keeping ~200 PCs alive across Disconnect→
	// HandShake→Login→Select→Loading (~10s) UAFd VS_INST/TextureCache/heap and
	// either crashed or kicked to login when returning to the packed map.
	__DetachDensePackTrackers();
	__LeaveGamePhase();
	m_bDeferredLeaveGamePhase = FALSE;

	ResetSecurityMode();
	ClearPendingSendBuffer();
	ClearRecvBuffer();
	Disconnect();

	CPythonApplication::Instance().SkipRenderBuffering(3000);

	// Leave Game before the new socket exists. Otherwise GamePhase consumes the
	// destination core's GC_HANDSHAKE (TIME_SYNC resync, not the login echo) and
	// the loading cover never advances.
	SetHandShakePhase();

	// Brief delay before reconnect avoids TCP/socket races after rapid consecutive warps.
	__ScheduleWarpConnect(150);
    return true;
}

bool CPythonNetworkStream::RecvWarpLocalPacket()
{
    TPacketGCWarpLocal kWarpLocalPacket;
    if (!Recv(sizeof(kWarpLocalPacket), &kWarpLocalPacket))
    {
        return false;
    }

#ifdef ENABLE_WARP_KEY
	SetWarpKey(kWarpLocalPacket.warp_key);
#endif

	STARTUP_LOG_METRICS("RecvWarpLocal BEGIN global=(%ld,%ld)", kWarpLocalPacket.lX, kWarpLocalPacket.lY);

	CPythonBackground& rkBgMgr = CPythonBackground::Instance();
	CMapManager::TMapInfo* pkMapInfo = rkBgMgr.GlobalPositionToMapInfo(
		(DWORD)kWarpLocalPacket.lX, (DWORD)kWarpLocalPacket.lY);
	const bool bSameMapReady = rkBgMgr.IsMapReady()
		&& pkMapInfo
		&& HasGamePhaseWindow()
		&& (0 == stricmp(pkMapInfo->m_strName.c_str(), rkBgMgr.GetWarpMapName()));

	// Order matters for atlas/GM goto (foot + mount):
	// 1) move main (+horse)  2) sync visibility pos  3) snap camera/frustum
	// 4) hard-reset remotes so server CHARACTER_ADD rebuilds the view.
	// Skipping purge left stale dict + ChrMgr distance-cull → empty town until move.
#if defined(ENABLE_ENTITY_PRELOADING) || defined(ENABLE_ENTITY_LOADING)
	if (!bSameMapReady)
		ClearEntityPreloadQueue();
#endif
#ifdef ENABLE_ENTITY_LOADING
	if (!bSameMapReady)
		CPythonCharacterManager::Instance().ClearEntityMap();
#endif

    Warp(kWarpLocalPacket.lX, kWarpLocalPacket.lY);

	{
		CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
		CInstanceBase* pkInstMain = rkChrMgr.GetMainInstancePtr();
		CPythonApplication& rkApp = CPythonApplication::Instance();
		if (pkInstMain)
		{
			long lLocalX = kWarpLocalPacket.lX;
			long lLocalY = kWarpLocalPacket.lY;
			__GlobalPositionToLocalPosition(lLocalX, lLocalY);
			const float fx = float(lLocalX);
			const float fy = float(lLocalY);
			const float fz = CPythonBackground::Instance().GetHeight(fx, fy);
			const TPixelPosition kPos(fx, fy, fz);

			CPythonPlayer::Instance().ClearLocalWarpActions();
			pkInstMain->SetLocalWarpPosition(kPos);
			pkInstMain->BeginSmoothWarpAppear(0.8f);

			rkApp.SetCenterPosition(fx, fy, fz);
			rkApp.SnapCameraToCenter();
		}
		if (!m_rokNetActorMgr.IsNull())
			m_rokNetActorMgr->SyncMainActorPosition();
	}

	// Same-map dungeon hops (blue dragon islands, spider re-snap): never wipe
	// TextureCache — that was the Not Responding storm after Enter/floor warp.
	// Cross-map WARP_LOCAL: Clear TextureCache at most ONCE. A second Clear after
	// ResetRemotes (old path) re-entered a mid-teardown LRU and froze re-enter
	// on spider 28 / blue dragon 208.
	__DetachDensePackTrackers(!bSameMapReady);
	if (!m_rokNetActorMgr.IsNull())
		m_rokNetActorMgr->ResetRemotesForLocalWarp(bSameMapReady);
	// Destination-view remotes are now kept (fresh ADDs) → drop their sticky
	// VS_INST / shared-pose state too (no second TextureCache::Clear).
	__ResetSkinnedInstStickyAfterLocalWarp();
	if (!bSameMapReady)
		__DetachDensePackTrackers(false);

	if (CPythonCharacterManager::Instance().GetMainInstancePtr())
		CCullingManager::Instance().Process();

    IAbstractPlayer& rkPlayer = IAbstractPlayer::GetSingleton();
    rkPlayer.SetMainCharacterIndex(GetMainActorVID());

    __RefreshStatus();
	// Same-map: skip first-view UI stagger (would ForceGrassRebuild + refresh all
	// windows after every dungeon floor hop → hitch/freeze). Cross-map still needs it.
	if (!bSameMapReady)
		m_nFirstViewUiStaggerStep = -8;
#ifdef ENABLE_FIX_MOBS_LAG
	CPythonApplication::Instance().ArmFirstViewGrace(bSameMapReady ? 200 : 600);
	CPythonApplication::Instance().SkipRenderBuffering(300);
	CPythonApplication::Instance().ResetFrameSchedule();
#endif
	STARTUP_LOG("RecvWarpLocal END sameMap=%d — remotes reset, UI stagger=%d",
		bSameMapReady ? 1 : 0, bSameMapReady ? 0 : 1);
    return true;
}

bool CPythonNetworkStream::RecvDuelStartPacket()
{
	TPacketGCDuelStart kDuelStartPacket;
	if (!Recv(sizeof(kDuelStartPacket), &kDuelStartPacket))
		return false;

	DWORD count = (kDuelStartPacket.wSize - sizeof(kDuelStartPacket)) / sizeof(DWORD);

	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();

	CInstanceBase* pkInstMain = rkChrMgr.GetMainInstancePtr();
	if (!pkInstMain)
	{
		TraceError("CPythonNetworkStream::RecvDuelStartPacket - MainCharacter is NULL");
		return false;
	}
	DWORD dwVIDSrc = pkInstMain->GetVirtualID();
	DWORD dwVIDDest;

	for (DWORD i = 0; i < count; i++)
	{
		Recv(sizeof(dwVIDDest), &dwVIDDest);
		CInstanceBase::InsertDUELKey(dwVIDSrc, dwVIDDest);
	}

	if (count == 0)
		pkInstMain->SetDuelMode(CInstanceBase::DUEL_CANNOTATTACK);
	else
		pkInstMain->SetDuelMode(CInstanceBase::DUEL_START);

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "CloseTargetBoard", Py_BuildValue("()"));

	rkChrMgr.RefreshAllPCTextTail();

	return true;
}

bool CPythonNetworkStream::RecvPVPPacket()
{
	TPacketGCPVP kPVPPacket;
	if (!Recv(sizeof(kPVPPacket), &kPVPPacket))
		return false;

	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	CPythonPlayer& rkPlayer = CPythonPlayer::Instance();

	switch (kPVPPacket.bMode)
	{
	case PVP_MODE_AGREE:
		rkChrMgr.RemovePVPKey(kPVPPacket.dwVIDSrc, kPVPPacket.dwVIDDst);

		// 상대가 나(Dst)에게 동의를 구했을때
		if (rkPlayer.IsMainCharacterIndex(kPVPPacket.dwVIDDst))
			rkPlayer.RememberChallengeInstance(kPVPPacket.dwVIDSrc);

		// 상대에게 동의를 구한 동안에는 대결 불능
		if (rkPlayer.IsMainCharacterIndex(kPVPPacket.dwVIDSrc))
			rkPlayer.RememberCantFightInstance(kPVPPacket.dwVIDDst);
		break;
	case PVP_MODE_REVENGE:
	{
		rkChrMgr.RemovePVPKey(kPVPPacket.dwVIDSrc, kPVPPacket.dwVIDDst);

		DWORD dwKiller = kPVPPacket.dwVIDSrc;
		DWORD dwVictim = kPVPPacket.dwVIDDst;

		// 내(victim)가 상대에게 복수할 수 있을때
		if (rkPlayer.IsMainCharacterIndex(dwVictim))
			rkPlayer.RememberRevengeInstance(dwKiller);

		// 상대(victim)가 나에게 복수하는 동안에는 대결 불능
		if (rkPlayer.IsMainCharacterIndex(dwKiller))
			rkPlayer.RememberCantFightInstance(dwVictim);
		break;
	}

	case PVP_MODE_FIGHT:
		rkChrMgr.InsertPVPKey(kPVPPacket.dwVIDSrc, kPVPPacket.dwVIDDst);
		rkPlayer.ForgetInstance(kPVPPacket.dwVIDSrc);
		rkPlayer.ForgetInstance(kPVPPacket.dwVIDDst);
		break;
	case PVP_MODE_NONE:
		rkChrMgr.RemovePVPKey(kPVPPacket.dwVIDSrc, kPVPPacket.dwVIDDst);
		rkPlayer.ForgetInstance(kPVPPacket.dwVIDSrc);
		rkPlayer.ForgetInstance(kPVPPacket.dwVIDDst);
		break;
	}

	// NOTE : PVP 토글시 TargetBoard 를 업데이트 합니다.
	__RefreshTargetBoardByVID(kPVPPacket.dwVIDSrc);
	__RefreshTargetBoardByVID(kPVPPacket.dwVIDDst);

	return true;
}

// DELETEME
/*
void CPythonNetworkStream::__SendWarpPacket()
{
	TPacketCGWarp kWarpPacket;
	kWarpPacket.bHeader=HEADER_GC_WARP;
	if (!Send(sizeof(kWarpPacket), &kWarpPacket))
	{
		return;
	}
}
*/
void CPythonNetworkStream::NotifyHack(const char* c_szMsg)
{
	if (!m_kQue_stHack.empty())
		if (c_szMsg == m_kQue_stHack.back())
			return;

	m_kQue_stHack.push_back(c_szMsg);
}

bool CPythonNetworkStream::__SendHack(const char* c_szMsg)
{
	Tracen(c_szMsg);

	TPacketCGHack kPacketHack;
	kPacketHack.bHeader = HEADER_CG_HACK;
	strncpy(kPacketHack.szBuf, c_szMsg, sizeof(kPacketHack.szBuf) - 1);

	if (!Send(sizeof(kPacketHack), &kPacketHack))
		return false;

	return SendSequence();
}
#ifdef NEW_PET_SYSTEM
bool CPythonNetworkStream::PetSetNamePacket(const char* petname)
{
	TPacketCGRequestPetName PetSetName;
	PetSetName.byHeader = HEADER_CG_PetSetName;
	strncpy(PetSetName.petname, petname, 12);
	PetSetName.petname[12] = '\0';

	if (!Send(sizeof(PetSetName), &PetSetName))
		return false;

	return SendSequence();
}
#endif
bool CPythonNetworkStream::SendMessengerAddByVIDPacket(DWORD vid)
{
	TPacketCGMessenger packet;
	packet.header = HEADER_CG_MESSENGER;
	packet.subheader = MESSENGER_SUBHEADER_CG_ADD_BY_VID;
	if (!Send(sizeof(packet), &packet))
		return false;
	if (!Send(sizeof(vid), &vid))
		return false;
	return SendSequence();
}

bool CPythonNetworkStream::SendHackNotification(const char* c_szMsg, const char* c_szInfo, const char* c_szHwid)
{
	TPacketCGHack kPacketHack;
	kPacketHack.bHeader = HEADER_CG_HACK;
	strncpy_s(kPacketHack.szBuf, c_szMsg, sizeof(kPacketHack.szBuf) - 1);
	strncpy_s(kPacketHack.szInfo, c_szInfo, sizeof(kPacketHack.szInfo) - 1);
	//	strncpy_s(kPacketHack.szHwid, c_szHwid, sizeof(kPacketHack.szHwid) - 1);

	if (!Send(sizeof(kPacketHack), &kPacketHack))
	{
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendMessengerAddByNamePacket(const char* c_szName)
{
	TPacketCGMessenger packet;
	packet.header = HEADER_CG_MESSENGER;
	packet.subheader = MESSENGER_SUBHEADER_CG_ADD_BY_NAME;
	if (!Send(sizeof(packet), &packet))
		return false;
	char szName[CHARACTER_NAME_MAX_LEN];
	strncpy(szName, c_szName, CHARACTER_NAME_MAX_LEN - 1);
	szName[CHARACTER_NAME_MAX_LEN - 1] = '\0'; // #720: 메신저 이름 관련 버퍼 오버플로우 버그 수정

	if (!Send(sizeof(szName), &szName))
		return false;
	Tracef(" SendMessengerAddByNamePacket : %s\n", c_szName);
	return SendSequence();
}

bool CPythonNetworkStream::SendMessengerRemovePacket(const char* c_szKey, const char* c_szName)
{
	TPacketCGMessenger packet;
	packet.header = HEADER_CG_MESSENGER;
	packet.subheader = MESSENGER_SUBHEADER_CG_REMOVE;
	if (!Send(sizeof(packet), &packet))
		return false;
	char szKey[CHARACTER_NAME_MAX_LEN];
	strncpy(szKey, c_szKey, CHARACTER_NAME_MAX_LEN - 1);
	if (!Send(sizeof(szKey), &szKey))
		return false;
	__RefreshTargetBoardByName(c_szName);
	return SendSequence();
}

#ifdef ENABLE_FRIENDLIST_DETAILS
bool CPythonNetworkStream::SendMessengerSetHideInfoPacket(BYTE byHide)
{
	TPacketCGMessenger packet;
	packet.header = HEADER_CG_MESSENGER;
	packet.subheader = MESSENGER_SUBHEADER_CG_SET_HIDE_INFO;
	if (!Send(sizeof(packet), &packet))
		return false;

	if (!Send(sizeof(byHide), &byHide))
		return false;

	return SendSequence();
}
#endif
#ifdef ENABLE_MESSENGER_BLOCK
bool CPythonNetworkStream::SendMessengerBlockAddByVIDPacket(DWORD vid)
{
	TPacketCGMessenger packet;
	packet.header = HEADER_CG_MESSENGER;
	packet.subheader = MESSENGER_SUBHEADER_CG_BLOCK_ADD_BY_VID;
	if (!Send(sizeof(packet), &packet))
		return false;
	if (!Send(sizeof(vid), &vid))
		return false;
	return SendSequence();
}

bool CPythonNetworkStream::SendMessengerBlockRemoveByVIDPacket(DWORD vid)
{
	TPacketCGMessenger packet;
	packet.header = HEADER_CG_MESSENGER;
	packet.subheader = MESSENGER_SUBHEADER_CG_BLOCK_REMOVE_BY_VID;
	if (!Send(sizeof(packet), &packet))
		return false;
	if (!Send(sizeof(vid), &vid))
		return false;
	return SendSequence();
}

bool CPythonNetworkStream::SendMessengerBlockAddByNamePacket(const char* c_szName)
{
	TPacketCGMessenger packet;
	packet.header = HEADER_CG_MESSENGER;
	packet.subheader = MESSENGER_SUBHEADER_CG_BLOCK_ADD_BY_NAME;
	if (!Send(sizeof(packet), &packet))
		return false;
	char szName[CHARACTER_NAME_MAX_LEN];
	strncpy(szName, c_szName, CHARACTER_NAME_MAX_LEN - 1);
	szName[CHARACTER_NAME_MAX_LEN - 1] = '\0';

	if (!Send(sizeof(szName), &szName))
		return false;
#ifdef _DEBUG
	Tracef(" SendMessengerBlockAddByNamePacket : %s\n", c_szName);
#endif
	return SendSequence();
}

bool CPythonNetworkStream::SendMessengerBlockRemovePacket(const char* c_szKey, const char* c_szName)
{
	TPacketCGMessenger packet;
	packet.header = HEADER_CG_MESSENGER;
	packet.subheader = MESSENGER_SUBHEADER_CG_BLOCK_REMOVE;
	if (!Send(sizeof(packet), &packet))
		return false;
	char szKey[CHARACTER_NAME_MAX_LEN];
	strncpy(szKey, c_szKey, CHARACTER_NAME_MAX_LEN - 1);
	if (!Send(sizeof(szKey), &szKey))
		return false;
	__RefreshTargetBoardByName(c_szName);
	return SendSequence();
}
#endif


bool CPythonNetworkStream::SendCharacterStatePacket(const TPixelPosition& c_rkPPosDst, float fDstRot, UINT eFunc, UINT uArg)
{
	NANOBEGIN
		if (!__CanActMainInstance())
			return true;

CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pkInstMain = rkChrMgr.GetMainInstancePtr();
	if (pkInstMain) {
		if (!pkInstMain->IsGoing() && pkInstMain->__CanSkipCollision()) {
#ifdef __AUTO_HUNT__
			if (!CPythonPlayer::Instance().GetAutoHuntStatus())
#endif
				__SendHack("Hack");
		}
	}

	if (fDstRot < 0.0f)
		fDstRot = 360 + fDstRot;
	else if (fDstRot > 360.0f)
		fDstRot = fmodf(fDstRot, 360.0f);

	// TODO: 나중에 패킷이름을 바꾸자
	TPacketCGMove kStatePacket;
	kStatePacket.bHeader = HEADER_CG_CHARACTER_MOVE;
	kStatePacket.bFunc = static_cast<BYTE>(eFunc);
	kStatePacket.bArg = static_cast<BYTE>(uArg);
	kStatePacket.bRot = static_cast<BYTE>(fDstRot / 5.0f);
	kStatePacket.lX = long(c_rkPPosDst.x);



	kStatePacket.lY = long(c_rkPPosDst.y);
	{
		CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (eFunc == 3 && uArg > 21) { return true; }

		static UINT c_packet = 0;
		static DWORD t_packet = 0;
		DWORD t = timeGetTime();
		if (t_packet + 500 < t) {
			c_packet = 0;
			t_packet = t;
		}
		c_packet++;
		if (c_packet > 8) { return true; }

		static UINT l_func = 0;
		static DWORD t_f = 0;

		static float f_x = 0.0f;
		static float f_y = 0.0f;
		const Vector3& cpos = pkInst->GetGraphicThingInstancePtr()->GetPosition();
		if (f_x == cpos.x && f_y == cpos.y && t - t_f < 1000 && l_func == eFunc && (eFunc < 3)) {
			return true;
		}
		f_x = cpos.x;
		f_y = cpos.y;

		if (l_func == 0 && eFunc == 0 && t_f + 10 > t) { return true; }
		l_func = eFunc;
		t_f = t;
		if (cpos.x == 0.0f && cpos.y == -0.0f) {
			kStatePacket.lX = long(c_rkPPosDst.x);
			kStatePacket.lY = long(c_rkPPosDst.y);
		}
		else {
			kStatePacket.lX = long(cpos.x);
			kStatePacket.lY = long(cpos.y < 0.0f ? cpos.y * -1.0f : cpos.y);
		}
	}

	{
		CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (eFunc == 3 && uArg > 21) { return true; }

		static UINT c_packet = 0;
		static DWORD t_packet = 0;
		DWORD t = timeGetTime();
		if (t_packet + 500 < t) {
			c_packet = 0;
			t_packet = t;
		}
		c_packet++;
		if (c_packet > 8) { return true; }

		static UINT l_func = 0;
		static DWORD t_f = 0;

		static float f_x = 0.0f;
		static float f_y = 0.0f;
		const Vector3& cpos = pkInst->GetGraphicThingInstancePtr()->GetPosition();
		if (f_x == cpos.x && f_y == cpos.y && t - t_f < 1000 && l_func == eFunc && (eFunc < 3)) {
			return true;
		}
		f_x = cpos.x;
		f_y = cpos.y;

		if (l_func == 0 && eFunc == 0 && t_f + 10 > t) { return true; }
		l_func = eFunc;
		t_f = t;
		if (cpos.x == 0.0f && cpos.y == -0.0f) {
			kStatePacket.lX = long(c_rkPPosDst.x);
			kStatePacket.lY = long(c_rkPPosDst.y);
		}
		else {
			kStatePacket.lX = long(cpos.x);
			kStatePacket.lY = long(cpos.y < 0.0f ? cpos.y * -1.0f : cpos.y);
		}
	}

	{
		CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (eFunc == 3 && uArg > 21) { return true; }

		static UINT c_packet = 0;
		static DWORD t_packet = 0;
		DWORD t = timeGetTime();
		if (t_packet + 500 < t) {
			c_packet = 0;
			t_packet = t;
		}
		c_packet++;
		if (c_packet > 8) { return true; }

		static UINT l_func = 0;
		static DWORD t_f = 0;

		static float f_x = 0.0f;
		static float f_y = 0.0f;
		const Vector3& cpos = pkInst->GetGraphicThingInstancePtr()->GetPosition();
		if (f_x == cpos.x && f_y == cpos.y && t - t_f < 1000 && l_func == eFunc && (eFunc < 3)) {
			return true;
		}
		f_x = cpos.x;
		f_y = cpos.y;

		if (l_func == 0 && eFunc == 0 && t_f + 10 > t) { return true; }
		l_func = eFunc;
		t_f = t;
		if (cpos.x == 0.0f && cpos.y == -0.0f) {
			kStatePacket.lX = long(c_rkPPosDst.x);
			kStatePacket.lY = long(c_rkPPosDst.y);
		}
		else {
			kStatePacket.lX = long(cpos.x);
			kStatePacket.lY = long(cpos.y < 0.0f ? cpos.y * -1.0f : cpos.y);
		}
	}

	kStatePacket.dwTime = ELTimer_GetServerMSec();

	assert(kStatePacket.lX >= 0 && kStatePacket.lX < 204800);

	__LocalPositionToGlobalPosition(kStatePacket.lX, kStatePacket.lY);

	if (!Send(sizeof(kStatePacket), &kStatePacket))
	{
		Tracenf("CPythonNetworkStream::SendCharacterStatePacket(dwCmdTime=%u, fDstPos=(%f, %f), fDstRot=%f, eFunc=%d uArg=%d) - PACKET SEND ERROR",
			kStatePacket.dwTime,
			float(kStatePacket.lX),
			float(kStatePacket.lY),
			fDstRot,
			kStatePacket.bFunc,
			kStatePacket.bArg);
		return false;
	}
	NANOEND
		return SendSequence();
}

// NOTE : SlotIndex는 임시
bool CPythonNetworkStream::SendUseSkillPacket(DWORD dwSkillIndex, DWORD dwTargetVID)
{
TPacketCGUseSkill UseSkillPacket;
	UseSkillPacket.bHeader = HEADER_CG_USE_SKILL;
	UseSkillPacket.dwVnum = dwSkillIndex;
	UseSkillPacket.dwTargetVID = dwTargetVID;

	if (!Send(sizeof(TPacketCGUseSkill), &UseSkillPacket))
	{
		Tracen("CPythonNetworkStream::SendUseSkillPacket - SEND PACKET ERROR");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendChatPacket(const char* c_szChat, BYTE byType)
{
	//fix for unkown header chat!
	if (m_strPhase != "Game")
		return false;

	if (strlen(c_szChat) == 0)
		return true;

	if (strlen(c_szChat) >= 512)
		return true;

	if (c_szChat[0] == '/')
	{
		if (1 == strlen(c_szChat))
		{
			if (!m_strLastCommand.empty())
				c_szChat = m_strLastCommand.c_str();
		}
		else
		{
			m_strLastCommand = c_szChat;
		}
	}

	if (ClientCommand(c_szChat))
		return true;

	int iTextLen = strlen(c_szChat) + 1;
	TPacketCGChat ChatPacket;
	ChatPacket.header = HEADER_CG_CHAT;
	ChatPacket.length = sizeof(ChatPacket) + iTextLen;
	ChatPacket.type = byType;

	if (!Send(sizeof(ChatPacket), &ChatPacket))
		return false;

	if (!Send(iTextLen, c_szChat))
		return false;

	return SendSequence();
}

//////////////////////////////////////////////////////////////////////////
// Emoticon
void CPythonNetworkStream::RegisterEmoticonString(const char* pcEmoticonString)
{
	if (m_EmoticonStringVector.size() >= CInstanceBase::EMOTICON_NUM)
	{
		TraceError("Can't register emoticon std::string... vector is full (size:%d)", m_EmoticonStringVector.size());
		return;
	}
	m_EmoticonStringVector.push_back(pcEmoticonString);
}

bool CPythonNetworkStream::ParseEmoticon(const char* pChatMsg, DWORD* pdwEmoticon)
{
	for (DWORD dwEmoticonIndex = 0; dwEmoticonIndex < m_EmoticonStringVector.size(); ++dwEmoticonIndex)
	{
		if (strlen(pChatMsg) > m_EmoticonStringVector[dwEmoticonIndex].size())
			continue;

		const char* pcFind = strstr(pChatMsg, m_EmoticonStringVector[dwEmoticonIndex].c_str());

		if (pcFind != pChatMsg)
			continue;

		*pdwEmoticon = dwEmoticonIndex;

		return true;
	}

	return false;
}
// Emoticon
//////////////////////////////////////////////////////////////////////////

void CPythonNetworkStream::__ConvertEmpireText(DWORD dwEmpireID, char* szText)
{
	if (dwEmpireID < 1 || dwEmpireID>3)
		return;

	UINT uHanPos;

	STextConvertTable& rkTextConvTable = m_aTextConvTable[dwEmpireID - 1];

	BYTE* pbText = (BYTE*)szText;
	while (*pbText)
	{
		if (*pbText & 0x80)
		{
			if (pbText[0] >= 0xb0 && pbText[0] <= 0xc8 && pbText[1] >= 0xa1 && pbText[1] <= 0xfe)
			{
				uHanPos = (pbText[0] - 0xb0) * (0xfe - 0xa1 + 1) + (pbText[1] - 0xa1);
				pbText[0] = rkTextConvTable.aacHan[uHanPos][0];
				pbText[1] = rkTextConvTable.aacHan[uHanPos][1];
			}
			pbText += 2;
		}
		else
		{
			if (*pbText >= 'a' && *pbText <= 'z')
			{
				*pbText = rkTextConvTable.acLower[*pbText - 'a'];
			}
			else if (*pbText >= 'A' && *pbText <= 'Z')
			{
				*pbText = rkTextConvTable.acUpper[*pbText - 'A'];
			}
			pbText++;
		}
	}
}

bool CPythonNetworkStream::RecvChatPacket()
{
    TPacketGCChat p;
    if (!Recv(sizeof(TPacketGCChat), &p))
    {
        return false;
    }

    char buf[1024 + 1];

    uint32_t size = p.size - sizeof(TPacketGCChat);

    if (size >= sizeof(buf))
    {
        TraceError("RecvChatPacket: invalid chat size %u", size);
        return false;
    }

    if (size > 0 && !Recv(size, buf))
    {
        return false;
    }

    buf[size] = '\0';

    if (p.type >= CHAT_TYPE_MAX_NUM)
    {
        return true;
    }

    if (LocaleService_IsEUROPE() && GetDefaultCodePage() == 1256)
    {
        char* p = strchr(buf, ':');
        if (p && p[1] == ' ')
        {
            p[1] = 0x08;
        }
    }

    if (p.type == CHAT_TYPE_COMMAND)
    {
        ServerCommand(buf);
        return true;
    }

#ifdef __GUILD_MEETING__
	if (CHAT_TYPE_WHISPER == p.type)
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "GuildLeaderWhisper", Py_BuildValue("(s)",buf));
		return true;
	}

    TRecvChat tmp;
    tmp.type = p.type;
    tmp.vid = p.dwVID;
    strncpy(tmp.buf, buf, sizeof(tmp.buf));

    m_ChatQueue.push(tmp);

    if (m_ChatQueue.size() > 20)
    {
        m_ChatQueue.pop();
    }
#endif
    return true;
}

bool CPythonNetworkStream::RecvWhisperPacket()
{
	TPacketGCWhisper whisperPacket;
	char buf[512 + 1];

	if (!Recv(sizeof(whisperPacket), &whisperPacket))
		return false;

	const WORD wMsgSize = whisperPacket.wSize - sizeof(whisperPacket);
	if (wMsgSize >= sizeof(buf))
	{
		TraceError("RecvWhisperPacket: invalid whisper size %u", wMsgSize);
		return false;
	}

	if (!Recv(wMsgSize, &buf))
		return false;

	buf[wMsgSize] = '\0';

	static char line[256];
	if (CPythonChat::WHISPER_TYPE_CHAT == whisperPacket.bType || CPythonChat::WHISPER_TYPE_GM == whisperPacket.bType
#ifdef ENABLE_NEW_WHISPER_MESSENGER
		|| CPythonChat::WHISPER_TYPE_OFFLINE == whisperPacket.bType
#endif
		)
	{
#if defined(ENABLE_WHISPER_COUNTER)
		CPythonPlayer & rPL = CPythonPlayer::Instance();
		uint16_t oldCounter = rPL.GetWhisperCounter();
		rPL.SetWhisperCounter(oldCounter + 1);
#endif

		_snprintf(line, sizeof(line), "%s : %s", whisperPacket.szNameFrom, buf);
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnRecvWhisper", Py_BuildValue("(issii)", (int)whisperPacket.bType, whisperPacket.szNameFrom, line, whisperPacket.bLanguage, whisperPacket.bEmpire));
#else
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnRecvWhisper", Py_BuildValue("(iss)", (int)whisperPacket.bType, whisperPacket.szNameFrom, line));
#endif
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
		static auto& badge_notification_manager = CBadgeNotificationManager::Instance();
		badge_notification_manager.ReceiveWhisper(whisperPacket.szNameFrom);
#endif
	}
	else if (CPythonChat::WHISPER_TYPE_SYSTEM == whisperPacket.bType || CPythonChat::WHISPER_TYPE_ERROR == whisperPacket.bType)
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnRecvWhisperSystemMessage", Py_BuildValue("(iss)", (int)whisperPacket.bType, whisperPacket.szNameFrom, buf));
	}
	else
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnRecvWhisperError", Py_BuildValue("(iss)", (int)whisperPacket.bType, whisperPacket.szNameFrom, buf));
	}

	return true;
}

bool CPythonNetworkStream::SendWhisperPacket(const char* name, const char* c_szChat, DWORD dwLocalMessageID)
{
	if (strlen(c_szChat) >= 512)
		return true;

	int iTextLen = strlen(c_szChat) + 1;
	TPacketCGWhisper WhisperPacket;
	memset(&WhisperPacket, 0, sizeof(WhisperPacket));
	WhisperPacket.bHeader = HEADER_CG_WHISPER;
	WhisperPacket.wSize = sizeof(WhisperPacket) + iTextLen;
#ifdef ENABLE_NEW_WHISPER_MESSENGER
	WhisperPacket.dwLocalMessageID = dwLocalMessageID;
#endif

	strncpy(WhisperPacket.szNameTo, name, sizeof(WhisperPacket.szNameTo) - 1);

	if (!Send(sizeof(WhisperPacket), &WhisperPacket))
		return false;

	if (!Send(iTextLen, c_szChat))
		return false;

	return SendSequence();
}

#ifdef ENABLE_NEW_WHISPER_MESSENGER
bool CPythonNetworkStream::RecvWhisperDetailsPacket()
{
	TPacketGCWhisperDetails packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	PyCallClassMemberFunc(
		m_apoPhaseWnd[PHASE_WINDOW_GAME],
		"BINARY_WhisperDetails",
		Py_BuildValue("(siiiis)",
			packet.szName,
			(int)packet.bEmpire,
			(int)packet.bLanguage,
			(int)packet.bOnline,
			(int)packet.dwGuildID,
			packet.szGuildName));
	return true;
}

bool CPythonNetworkStream::RecvWhisperStatusPacket()
{
	TPacketGCWhisperStatus packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	PyCallClassMemberFunc(
		m_apoPhaseWnd[PHASE_WINDOW_GAME],
		"BINARY_WhisperStatus",
		Py_BuildValue("(siii)",
			packet.szName,
			(int)packet.dwLocalMessageID,
			(int)packet.dwGlobalMessageID,
			(int)packet.bStatus));
	return true;
}

bool CPythonNetworkStream::SendWhisperReadPacket(const char* name, DWORD dwMessageID)
{
	TPacketCGWhisperRead packet;
	memset(&packet, 0, sizeof(packet));
	packet.bHeader = HEADER_CG_WHISPER_READ;
	strncpy(packet.szName, name, sizeof(packet.szName) - 1);
	packet.dwMessageID = dwMessageID;
	if (!Send(sizeof(packet), &packet))
		return false;
	return SendSequence();
}

bool CPythonNetworkStream::SendWhisperDetailsPacket(const char* name)
{
	TPacketCGWhisperDetails packet;
	memset(&packet, 0, sizeof(packet));
	packet.bHeader = HEADER_CG_WHISPER_DETAILS;
	strncpy(packet.szName, name, sizeof(packet.szName) - 1);
	if (!Send(sizeof(packet), &packet))
		return false;
	return SendSequence();
}

bool CPythonNetworkStream::SendWhisperAdminPacket(const char* c_szChat, const char* c_szLang, BYTE bColor)
{
	if (!c_szChat || !c_szLang)
		return false;

	const int iTextLen = strlen(c_szChat) + 1;
	if (iTextLen <= 1 || iTextLen >= 512)
		return false;

	TPacketCGWhisperAdmin packet;
	memset(&packet, 0, sizeof(packet));
	packet.bHeader = HEADER_CG_WHISPER_ADMIN;
	packet.wSize = sizeof(packet) + iTextLen;
	packet.bColor = bColor;
	strncpy(packet.szLang, c_szLang, sizeof(packet.szLang) - 1);

	if (!Send(sizeof(packet), &packet))
		return false;
	if (!Send(iTextLen, c_szChat))
		return false;
	return SendSequence();
}
#endif

bool CPythonNetworkStream::RecvPointChange()
{
	TPacketGCPointChange PointChange;

	if (!Recv(sizeof(TPacketGCPointChange), &PointChange))
	{
		Tracen("Recv Point Change Packet Error");
		return false;
	}

	if (PointChange.Type == POINT_ATTBONUS_MONSTER || PointChange.Type == POINT_ATTBONUS_HUMAN)
	{
		// TraceError("[P149150_DBG][BIN] RecvPointChange vid=%u type=%u value=%lld amount=%lld", PointChange.dwVID, PointChange.Type, PointChange.value, PointChange.amount);
		// PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_DebugP149150", Py_BuildValue("(s)",
		// 	(PointChange.Type == POINT_ATTBONUS_MONSTER)
		// 		? "[P149150_DBG][BIN] POINT_ATTBONUS_MONSTER changed"
		// 		: "[P149150_DBG][BIN] POINT_ATTBONUS_HUMAN changed"));
	}

	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	rkChrMgr.ShowPointEffect(PointChange.Type, PointChange.dwVID);

	CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();

	// 자신의 Point가 변경되었을 경우..
	if (pInstance)
		if (PointChange.dwVID == pInstance->GetVirtualID())
		{
			CPythonPlayer& rkPlayer = CPythonPlayer::Instance();
#if defined(REFRESH_MONEY_SLEEP)
			if (PointChange.Type == POINT_GOLD) {
				long long currentMoney = CPythonPlayer::Instance().GetStatus(PointChange.Type);
				long long targetMoney = PointChange.value;
				long long diff = (targetMoney > currentMoney) ? (targetMoney - currentMoney) : (currentMoney - targetMoney);
				
				if (diff > 0) {
					auto DoChanges = [=](long long val, long long target, bool IsGrowing) {
						long long steps = 50;
						long long step = (std::max)(1LL, diff / steps);
						long long waitMs = 10;
						
						if (IsGrowing) {
							while (val < target) {
								val += step;
								if (val > target) val = target;
								CPythonPlayer::Instance().SetStatus(POINT_GOLD, val);
								std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
							}
						} else {
							while (val > target) {
								val -= step;
								if (val < target) val = target;
								CPythonPlayer::Instance().SetStatus(POINT_GOLD, val);
								std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
							}
						}
						CPythonPlayer::Instance().SetStatus(POINT_GOLD, target);
					};
					
					std::thread mythread(DoChanges, currentMoney, targetMoney, currentMoney < targetMoney);
					if (mythread.joinable())
						mythread.detach();
					else
						rkPlayer.SetStatus(PointChange.Type, PointChange.value);
				}
				else {
					rkPlayer.SetStatus(PointChange.Type, PointChange.value);
				}
			}
			else
#endif
			rkPlayer.SetStatus(PointChange.Type, PointChange.value);


			switch (PointChange.Type)
			{
			case POINT_STAT_RESET_COUNT:
				__RefreshStatus();
				break;
			case POINT_LEVEL:
			case POINT_ST:
			case POINT_DX:
			case POINT_HT:
			case POINT_IQ:
#ifdef ENABLE_YOHARA_SYSTEM
			case POINT_CONQUEROR_LEVEL:
			case POINT_SUNGMA_STR:
			case POINT_SUNGMA_HP:
			case POINT_SUNGMA_MOVE:
			case POINT_SUNGMA_IMMUNE:
#endif
				__RefreshStatus();
				__RefreshSkillWindow();
				break;
			case POINT_SKILL:
			case POINT_SUB_SKILL:
			case POINT_HORSE_SKILL:
				__RefreshSkillWindow();
				break;
			case POINT_ENERGY:
				if (PointChange.value == 0)
				{
					rkPlayer.SetStatus(POINT_ENERGY_END_TIME, 0);
				}
				__RefreshStatus();
				break;
#ifdef ENABLE_PLAYTIME_ICON
			case POINT_PLAYTIME:
				rkPlayer.SetPlayTime(PointChange.value);
				if (pInstance)
					pInstance->SetPlayTime(PointChange.value);
				break;
#endif
			default:
				__RefreshStatus();
				break;
			}

			if (POINT_GOLD == PointChange.Type)
			{
				if (PointChange.amount != 0)
				{
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnChangeMoney", Py_BuildValue("(L)", PointChange.amount));
				}
			}
#ifdef ENABLE_TEXT_LEVEL_REFRESH
			else
			{
				// the /advance command will provide no global refresh! it sends the pointchange only to the specific player and not all
				pInstance = CPythonCharacterManager::Instance().GetInstancePtr(PointChange.dwVID);
				if (pInstance && PointChange.Type == POINT_LEVEL)
				{
					pInstance->SetLevel(PointChange.value);
					pInstance->UpdateTextTailLevel(PointChange.value);
				}
			}
#endif
#ifdef ENABLE_GEM_SYSTEM
			if (POINT_GEM == PointChange.Type)
			{
				if (PointChange.amount != 0)
				{
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnChangeGem", Py_BuildValue("(L)", PointChange.amount));
				}
			}
#endif
#ifdef USE_CHEQUE_CURRENCY
			if (POINT_CHEQUE == PointChange.Type)
			{
				if (PointChange.amount != 0)
				{
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnChangeCheque", Py_BuildValue("(L)", PointChange.amount));
				}
			}
#endif
			else if (POINT_EXP == PointChange.Type)
			{
				if (PointChange.amount != 0)
				{
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnChangeExp", Py_BuildValue("(L)", PointChange.amount));
				}
			}
			else if (POINT_LEVEL == PointChange.Type && pInstance != NULL)
			{
				pInstance->UpdateTextTailLevel(PointChange.value);
			}
#if defined(USE_OFFLINESHOP_SEARCH_V2) && defined(USE_PREMIUM_AFFECT)
			else if (PointChange.Type == POINT_PREMIUM_USER)
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshShopSearchAscending", Py_BuildValue("()"));
			}
#endif
		}
		else
		{
			pInstance = rkChrMgr.GetInstancePtr(PointChange.dwVID);
			if (pInstance)
			{
				if (POINT_LEVEL == PointChange.Type)
				{
					pInstance->UpdateTextTailLevel(PointChange.value);
#ifdef ENABLE_NEW_PET_SYSTEM
					pInstance->RefreshModelScale();
#endif
				}
			}
		}
	return true;
}

bool CPythonNetworkStream::RecvStunPacket()
{
	TPacketGCStun StunPacket;

	if (!Recv(sizeof(StunPacket), &StunPacket))
	{
		Tracen("CPythonNetworkStream::RecvStunPacket Error");
		return false;
	}

	//Tracef("RecvStunPacket %d\n", StunPacket.vid);

	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pkInstSel = rkChrMgr.GetInstancePtr(StunPacket.vid);

	if (pkInstSel)
	{
		if (CPythonCharacterManager::Instance().GetMainInstancePtr() == pkInstSel)
			pkInstSel->Die();
		else
			pkInstSel->Stun();
	}

	return true;
}

bool CPythonNetworkStream::RecvDeadPacket()
{
	TPacketGCDead DeadPacket;
	if (!Recv(sizeof(DeadPacket), &DeadPacket))
	{
		Tracen("CPythonNetworkStream::RecvDeadPacket Error");
		return false;
	}

	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pkChrInstSel = rkChrMgr.GetInstancePtr(DeadPacket.vid);
	if (pkChrInstSel)
	{
		CInstanceBase* pkInstMain = rkChrMgr.GetMainInstancePtr();
		if (pkInstMain == pkChrInstSel)
		{
			Tracenf("On MainActor");
			if (false == pkInstMain->GetDuelMode())
			{
#ifndef RENEWAL_DEAD_PACKET
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnGameOver", Py_BuildValue("()"));
#else
				PyObject* times = PyTuple_New(REVIVE_TYPE_MAX);
				for (int i = REVIVE_TYPE_HERE; i < REVIVE_TYPE_MAX; i++)
					PyTuple_SetItem(times, i, PyInt_FromLong(DeadPacket.t_d[i]));
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnGameOver", Py_BuildValue("(O)", times));
#endif
			}
			CPythonPlayer::Instance().NotifyDeadMainCharacter();
		}

		pkChrInstSel->Die(); // stones: play metinstone_blow.msa; Destroy packet removes
	}

	return true;
}

bool CPythonNetworkStream::SendCharacterPositionPacket(BYTE iPosition)
{
	TPacketCGPosition PositionPacket;

	PositionPacket.header = HEADER_CG_CHARACTER_POSITION;
	PositionPacket.position = iPosition;

	if (!Send(sizeof(TPacketCGPosition), &PositionPacket))
	{
		Tracen("Send Character Position Packet Error");
		return false;
	}

	return SendSequence();
}

#if defined(__BL_67_ATTR__)
bool CPythonNetworkStream::Send67AttrPacket(int iMaterialCount, int iSupportCount, int iSupportPos, int iItemPos)
{
	TPacketCG67Attr p =
	{
		static_cast<BYTE>(HEADER_CG_67_ATTR),
		static_cast<BYTE>(iMaterialCount),
		static_cast<BYTE>(iSupportCount),
		static_cast<short>(iSupportPos),
		static_cast<short>(iItemPos),
	};

	if (!Send(sizeof(p), &p))
	{
		Tracef("Send67AttrPacket Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::Send67AttrClosePacket()
{
	TPacket67AttrOpenClose p;
	p.bHeader = HEADER_CG_CLOSE_67_ATTR;

	if (!Send(sizeof(p), &p))
	{
		Tracef("Send67AttrClosePacket Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::Recv67AttrOpenPacket()
{
	TPacket67AttrOpenClose p;

	if (!Recv(sizeof(p), &p))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OpenAttr67AddDlg", Py_BuildValue("()"));

	return true;
}
#endif

bool CPythonNetworkStream::SendOnClickPacket(DWORD vid)
{
	TPacketCGOnClick OnClickPacket;
	OnClickPacket.header = HEADER_CG_ON_CLICK;
	OnClickPacket.vid = vid;

	if (!Send(sizeof(OnClickPacket), &OnClickPacket))
	{
		Tracen("Send On_Click Packet Error");
		return false;
	}

	Tracef("SendOnClickPacket\n");
	return SendSequence();
}

bool CPythonNetworkStream::RecvCharacterPositionPacket()
{
	TPacketGCPosition PositionPacket;

	if (!Recv(sizeof(TPacketGCPosition), &PositionPacket))
		return false;

	CInstanceBase* pChrInstance = CPythonCharacterManager::Instance().GetInstancePtr(PositionPacket.vid);

	if (!pChrInstance)
		return true;

	//pChrInstance->UpdatePosition(PositionPacket.position);

	return true;
}

bool CPythonNetworkStream::RecvMotionPacket()
{
	TPacketGCMotion MotionPacket;

	if (!Recv(sizeof(TPacketGCMotion), &MotionPacket))
		return false;

	CInstanceBase* pMainInstance = CPythonCharacterManager::Instance().GetInstancePtr(MotionPacket.vid);
	CInstanceBase* pVictimInstance = NULL;

	if (0 != MotionPacket.victim_vid)
		pVictimInstance = CPythonCharacterManager::Instance().GetInstancePtr(MotionPacket.victim_vid);

	if (!pMainInstance)
		return false;

	return true;
}

bool CPythonNetworkStream::RecvShopPacket()
{
	std::vector<char> vecBuffer;
	vecBuffer.clear();

	TPacketGCShop  packet_shop;
	if (!Recv(sizeof(packet_shop), &packet_shop))
		return false;

	int iSize = packet_shop.size - sizeof(packet_shop);
	static const int MAX_SHOP_PACKET_SIZE = 65536;
	if (iSize < 0 || iSize > MAX_SHOP_PACKET_SIZE)
	{
		TraceError("RecvShopPacket: invalid size %d", iSize);
		return false;
	}
	if (iSize > 0)
	{
		vecBuffer.resize(iSize);
		if (!Recv(iSize, &vecBuffer[0]))
			return false;
	}

	switch (packet_shop.subheader)
	{
	case SHOP_SUBHEADER_GC_START:
	{
		CPythonShop::Instance().Clear();

		DWORD dwVID = *(DWORD*)&vecBuffer[0];//wtf getgting with in packet..

		TPacketGCShopStart* pShopStartPacket = (TPacketGCShopStart*)&vecBuffer[4];
		for (BYTE iItemIndex = 0; iItemIndex < SHOP_HOST_ITEM_MAX_NUM; ++iItemIndex)
		{
			CPythonShop::Instance().SetItemData(iItemIndex, pShopStartPacket->items[iItemIndex]);
		}

#if defined(WJ_COMBAT_ZONE)
		CPythonShop::instance().SetTabCoinType(0, SHOP_COIN_TYPE_GOLD);
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "StartShop", Py_BuildValue("(iiii)", dwVID, 0, 0, 0));
#else
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "StartShop", Py_BuildValue("(i)", dwVID));
#endif
	}
	break;

	case SHOP_SUBHEADER_GC_START_EX:
	{
		CPythonShop::Instance().Clear();

		TPacketGCShopStartEx* pShopStartPacket = (TPacketGCShopStartEx*)&vecBuffer[0];
		size_t read_point = sizeof(TPacketGCShopStartEx);

		DWORD dwVID = pShopStartPacket->owner_vid;
		BYTE shop_tab_count = pShopStartPacket->shop_tab_count;
		if (shop_tab_count == 0 || shop_tab_count > SHOP_TAB_COUNT_MAX)
		{
			TraceError("RecvShopPacket START_EX: invalid tab count %u", shop_tab_count);
			return false;
		}

		const size_t tabHeaderSize = sizeof(TPacketGCShopStartEx::TPacketGCShopTabHeader);
		const size_t shopItemSize = sizeof(TShopItemData);
#if defined(WJ_COMBAT_ZONE)
		DWORD dwPoints = pShopStartPacket->points;
		DWORD dwCurLimit = pShopStartPacket->curLimit;
		DWORD dwMaxLimit = pShopStartPacket->maxLimit;
#endif
		CPythonShop::instance().SetTabCount(shop_tab_count);

		for (BYTE i = 0; i < shop_tab_count; i++)
		{
			if (read_point + tabHeaderSize > vecBuffer.size())
			{
				TraceError("RecvShopPacket START_EX: tab header buffer too small (tab %u/%u)", i + 1, shop_tab_count);
				return false;
			}

			TPacketGCShopStartEx::TPacketGCShopTabHeader* pPackTab =
				(TPacketGCShopStartEx::TPacketGCShopTabHeader*)&vecBuffer[read_point];
			read_point += tabHeaderSize;

			if (pPackTab->item_count > SHOP_HOST_ITEM_MAX_NUM)
			{
				TraceError("RecvShopPacket START_EX: invalid item_count %u (tab %u)", pPackTab->item_count, i);
				return false;
			}

			const size_t itemBytes = static_cast<size_t>(pPackTab->item_count) * shopItemSize;
			if (read_point + itemBytes > vecBuffer.size())
			{
				TraceError("RecvShopPacket START_EX: item buffer too small (tab %u, items %u, need %u, have %u)",
					i, pPackTab->item_count, read_point + itemBytes, vecBuffer.size());
				return false;
			}

			CPythonShop::instance().SetTabCoinType(i, pPackTab->coin_type);
			CPythonShop::instance().SetTabName(i, pPackTab->name);
			CPythonShop::instance().SetTabIcon(i, pPackTab->icon);
			CPythonShop::instance().SetTabShopVnum(i, pPackTab->shop_vnum);
			CPythonShop::instance().SetTabGrid(i, pPackTab->grid_x, pPackTab->grid_y);

			for (BYTE j = 0; j < SHOP_HOST_ITEM_MAX_NUM; j++)
			{
				TShopItemData emptyItem;
				memset(&emptyItem, 0, sizeof(emptyItem));
				CPythonShop::Instance().SetItemData(i, j, emptyItem);
			}

			if (pPackTab->item_count > 0)
			{
				const TShopItemData* pItems = (const TShopItemData*)&vecBuffer[read_point];
				for (BYTE j = 0; j < pPackTab->item_count; j++)
					CPythonShop::Instance().SetItemData(i, j, pItems[j]);
				read_point += itemBytes;
			}

			CPythonShop::instance().UpdateTabGridMetrics(i);
		}

#if defined(WJ_COMBAT_ZONE)
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "StartShop", Py_BuildValue("(iiii)", dwVID, dwPoints, dwCurLimit, dwMaxLimit));
#else
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "StartShop", Py_BuildValue("(i)", dwVID));
#endif
	}
	break;


	case SHOP_SUBHEADER_GC_END:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "EndShop", Py_BuildValue("()"));
		break;

	case SHOP_SUBHEADER_GC_UPDATE_ITEM:
	{
		TPacketGCShopUpdateItem* pShopUpdateItemPacket = (TPacketGCShopUpdateItem*)&vecBuffer[0];
		CPythonShop::Instance().SetItemData(pShopUpdateItemPacket->pos, pShopUpdateItemPacket->item);
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshShop", Py_BuildValue("()"));
	}
	break;


	case SHOP_SUBHEADER_GC_UPDATE_PRICE:
	{
		PyObject* args = PyTuple_New(1);
		PyTuple_SetItem(args, 0, PyLong_FromLongLong(*(long long*)&vecBuffer[0]));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetShopSellingPrice", args);
	}
	break;

	case SHOP_SUBHEADER_GC_NOT_ENOUGH_MONEY:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "NOT_ENOUGH_MONEY"));
		break;

	case SHOP_SUBHEADER_GC_NOT_ENOUGH_MONEY_EX:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "NOT_ENOUGH_MONEY_EX"));
		break;
#if defined(WJ_COMBAT_ZONE)
	case SHOP_SUBHEADER_GC_NOT_ENOUGH_POINTS:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "NOT_ENOUGH_POINTS"));
		break;

	case SHOP_SUBHEADER_GC_MAX_LIMIT_POINTS:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "MAX_LIMIT_POINTS"));
		break;

	case SHOP_SUBHEADER_GC_OVERFLOW_LIMIT_POINTS:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "OVERFLOW_LIMIT_POINTS"));
		break;
#endif

	case SHOP_SUBHEADER_GC_SOLDOUT:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "SOLDOUT"));
		break;

	case SHOP_SUBHEADER_GC_INVENTORY_FULL:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "INVENTORY_FULL"));
		break;

	case SHOP_SUBHEADER_GC_INVALID_POS:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "INVALID_POS"));
		break;

#if defined(ENABLE_RENEWAL_SHOPEX)
	case SHOP_SUBHEADER_GC_NOT_ENOUGH_ITEM:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "NOT_ENOUGH_ITEM"));
		break;
	case SHOP_SUBHEADER_GC_NOT_ENOUGH_EXP:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnShopError", Py_BuildValue("(s)", "NOT_ENOUGH_EXP"));
		break;
#endif

	default:
		TraceError("CPythonNetworkStream::RecvShopPacket: Unknown subheader\n");
		break;
	}

	return true;
}

#ifdef CRAFTING_SYSTEM
bool CPythonNetworkStream::RecvCraftingOpenPacket()
{
	TPacketGCCraftingOpen packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	int iSize = packet.wSize - sizeof(packet);
	if (iSize <= 0)
		return true;

	std::vector<BYTE> vecBuffer;
	vecBuffer.resize(iSize);
	if (!Recv(iSize, &vecBuffer[0]))
		return false;

	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	TraceError("[CRAFTING] RecvCraftingOpenPacket: Before Clear, category count = %d", rkCrafting.GetCategoryCount());
	rkCrafting.Clear();
	TraceError("[CRAFTING] RecvCraftingOpenPacket: After Clear, category count = %d", rkCrafting.GetCategoryCount());

	BYTE* pData = &vecBuffer[0];
	BYTE* pDataEnd = pData + iSize;

	// Read categories
	BYTE byCategoryCount = *pData;
	pData += sizeof(BYTE);
	
	TraceError("[CRAFTING] RecvCraftingOpenPacket: Server sent %d categories", byCategoryCount);

	for (BYTE i = 0; i < byCategoryCount; ++i)
	{
		if (pData + sizeof(TCraftingCategory) > pDataEnd)
			return false;

		TCraftingCategory* pCategory = (TCraftingCategory*)pData;
		TraceError("[CRAFTING]   Category[%d]: ID=%d, Name=%s", i+1, pCategory->byCategoryID, pCategory->szName);
		rkCrafting.AddCategory(pCategory->byCategoryID, pCategory->szName);
		pData += sizeof(TCraftingCategory);
	}

	// Read recipes
	WORD wRecipeCount = *(WORD*)pData;
	pData += sizeof(WORD);

	for (WORD i = 0; i < wRecipeCount; ++i)
	{
		if (pData + sizeof(TCraftingRecipe) > pDataEnd)
			return false;

		TCraftingRecipe* pRecipePacket = (TCraftingRecipe*)pData;
		pData += sizeof(TCraftingRecipe);

		CPythonCrafting::TCraftingRecipe recipe;
		recipe.dwRecipeID = pRecipePacket->dwRecipeID;
		recipe.byCategoryID = pRecipePacket->byCategoryID;
		recipe.dwResultVnum = pRecipePacket->dwResultVnum;
		recipe.dwCost = pRecipePacket->dwCost;
		recipe.byChance = pRecipePacket->byChance;

		// Read materials
		for (BYTE j = 0; j < pRecipePacket->byMaterialCount; ++j)
		{
			if (pData + sizeof(TCraftingMaterial) > pDataEnd)
				return false;

			TCraftingMaterial* pMaterial = (TCraftingMaterial*)pData;
			pData += sizeof(TCraftingMaterial);

			CPythonCrafting::TCraftingMaterial material;
			material.dwVnum = pMaterial->dwVnum;
			material.dwCount = pMaterial->dwCount;
			recipe.vecMaterials.push_back(material);
		}

		rkCrafting.AddRecipe(recipe);
	}

	// Open crafting window via Python
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OpenCraftingWindow", Py_BuildValue("()"));

	return true;
}
#endif // CRAFTING_SYSTEM

bool CPythonNetworkStream::RecvExchangePacket()
{
	TPacketExchange exchange_packet;

	if (!Recv(sizeof(exchange_packet), &exchange_packet))
		return false;

	switch (exchange_packet.subheader)
	{
	case EXCHANGE_SUBHEADER_START:
		CPythonExchange::Instance().Clear();
		CPythonExchange::Instance().Start();
		CPythonExchange::Instance().SetSelfName(CPythonPlayer::Instance().GetName());
#if defined(ENABLE_LEVEL_IN_TRADE) || defined(ENABLE_NEW_EXCHANGE_WINDOW)
		//CPythonExchange::Instance().SetSelfLevel(CPythonPlayer::Instance().GetLevel());
		CPythonExchange::Instance().SetSelfLevel(CPythonPlayer::Instance().GetStatus(POINT_LEVEL));
#endif
#ifdef ENABLE_NEW_EXCHANGE_WINDOW
		CPythonExchange::Instance().SetSelfRace(CPythonPlayer::Instance().GetRace());
#endif

		{
			CInstanceBase* pCharacterInstance = CPythonCharacterManager::Instance().GetInstancePtr(exchange_packet.arg1);

			if (pCharacterInstance)
			{
				CPythonExchange::Instance().SetTargetName(pCharacterInstance->GetNameString());
#if defined(ENABLE_LEVEL_IN_TRADE) || defined(ENABLE_NEW_EXCHANGE_WINDOW)
				CPythonExchange::Instance().SetTargetLevel(pCharacterInstance->GetLevel());
#endif
#ifdef ENABLE_NEW_EXCHANGE_WINDOW
				CPythonExchange::Instance().SetTargetRace(pCharacterInstance->GetRace());
#endif
			}
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "StartExchange", Py_BuildValue("()"));
		break;

	case EXCHANGE_SUBHEADER_ITEM_ADD:
		if (exchange_packet.is_me)
		{
			int iSlotIndex = exchange_packet.arg2.cell;
			CPythonExchange::Instance().SetItemToSelf(iSlotIndex, exchange_packet.arg1, exchange_packet.arg3);
#ifdef ENABLE_COLOR_SLOT_ITEM
			CPythonExchange::Instance().SetItemColorToSelf(iSlotIndex, exchange_packet.color);
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
			CPythonExchange::Instance().SetItemEffectColorsToSelf(iSlotIndex, exchange_packet.dwEffectColor);
#endif
			for (int i = 0; i < ITEM_SOCKET_SLOT_MAX_NUM; ++i)
				CPythonExchange::Instance().SetItemMetinSocketToSelf(iSlotIndex, i, exchange_packet.alValues[i]);
#ifdef ENABLE_YOHARA_SYSTEM
			for (int s = 0; s < APPLY_RANDOM_SLOT_MAX_NUM; ++s)
				CPythonExchange::Instance().SetItemApplyRandomToSelf(iSlotIndex, s, exchange_packet.aApplyRandom[s].bType, exchange_packet.aApplyRandom[s].sValue);
#endif
			for (int j = 0; j < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++j)
				CPythonExchange::Instance().SetItemAttributeToSelf(iSlotIndex, j, exchange_packet.aAttr[j].bType, exchange_packet.aAttr[j].sValue);
#ifdef ENABLE_NEW_NAME_ITEM
			CPythonExchange::Instance().SetItemNewName(iSlotIndex, exchange_packet.name, true);
#endif
#ifdef WJ_ENABLE_TRADABLE_ICON
			PyObject* args = PyTuple_New(3);
			PyTuple_SetItem(args, 0, PyInt_FromLong(exchange_packet.arg4.window_type));
			PyTuple_SetItem(args, 1, PyInt_FromLong(exchange_packet.arg4.cell));
			PyTuple_SetItem(args, 2, PyInt_FromLong(iSlotIndex));
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AddItemToExchange", args);
#endif

		}
		else
		{
			int iSlotIndex = exchange_packet.arg2.cell;
			CPythonExchange::Instance().SetItemToTarget(iSlotIndex, exchange_packet.arg1, exchange_packet.arg3);
#ifdef ENABLE_COLOR_SLOT_ITEM
			CPythonExchange::Instance().SetItemColorToTarget(iSlotIndex, exchange_packet.color);
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
			CPythonExchange::Instance().SetItemEffectColorsToTarget(iSlotIndex, exchange_packet.dwEffectColor);
#endif
			for (int i = 0; i < ITEM_SOCKET_SLOT_MAX_NUM; ++i)
				CPythonExchange::Instance().SetItemMetinSocketToTarget(iSlotIndex, i, exchange_packet.alValues[i]);
#ifdef ENABLE_YOHARA_SYSTEM
			for (int s = 0; s < APPLY_RANDOM_SLOT_MAX_NUM; ++s)
				CPythonExchange::Instance().SetItemApplyRandomToTarget(iSlotIndex, s, exchange_packet.aApplyRandom[s].bType, exchange_packet.aApplyRandom[s].sValue);
#endif
			for (int j = 0; j < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++j)
				CPythonExchange::Instance().SetItemAttributeToTarget(iSlotIndex, j, exchange_packet.aAttr[j].bType, exchange_packet.aAttr[j].sValue);
#ifdef ENABLE_NEW_NAME_ITEM
			CPythonExchange::Instance().SetItemNewName(iSlotIndex, exchange_packet.name, false);
#endif
		}

		__RefreshExchangeWindow();
		__RefreshInventoryWindow();
		break;

	case EXCHANGE_SUBHEADER_ITEM_DEL:
		if (exchange_packet.is_me)
		{
			CPythonExchange::Instance().DelItemOfSelf(exchange_packet.arg1);
		}
		else
		{
			CPythonExchange::Instance().DelItemOfTarget(exchange_packet.arg1);
		}
		__RefreshExchangeWindow();
		__RefreshInventoryWindow();
		break;
	case EXCHANGE_SUBHEADER_GOLD_ADD:
#ifdef USE_CHEQUE_CURRENCY
	case EXCHANGE_SUBHEADER_CHEQUE_ADD:
#endif
	{
		if (exchange_packet.is_me)
		{
#ifdef USE_CHEQUE_CURRENCY
			CPythonExchange::Instance().SetElkToSelf(exchange_packet.arg1, exchange_packet.subheader);
#else
			CPythonExchange::Instance().SetElkToSelf(exchange_packet.arg1);
#endif
		}
		else
		{
#ifdef USE_CHEQUE_CURRENCY
			CPythonExchange::Instance().SetElkToTarget(exchange_packet.arg1, exchange_packet.subheader);
#else
			CPythonExchange::Instance().SetElkToTarget(exchange_packet.arg1);
#endif
		}

		__RefreshExchangeWindow();
		break;
	}
	case EXCHANGE_SUBHEADER_ACCEPT:
		if (exchange_packet.is_me)
		{
			CPythonExchange::Instance().SetAcceptToSelf((BYTE)exchange_packet.arg1);
		}
		else
		{
			CPythonExchange::Instance().SetAcceptToTarget((BYTE)exchange_packet.arg1);
		}
		__RefreshExchangeWindow();
		break;

	case EXCHANGE_SUBHEADER_END:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "EndExchange", Py_BuildValue("()"));
		__RefreshInventoryWindow();
		CPythonExchange::Instance().End();
		break;

	case EXCHANGE_SUBHEADER_ALREADY:
		Tracef("trade_already");
		break;
	};

	return true;
}

bool CPythonNetworkStream::RecvQuestInfoPacket()
{
	TPacketGCQuestInfo QuestInfo;

	if (!Peek(sizeof(TPacketGCQuestInfo), &QuestInfo))
	{
		Tracen("Recv Quest Info Packet Error #1");
		return false;
	}

	if (!Peek(QuestInfo.size))
	{
		Tracen("Recv Quest Info Packet Error #2");
		return false;
	}

	Recv(sizeof(TPacketGCQuestInfo));

	const BYTE& c_rFlag = QuestInfo.flag;

	enum
	{
		QUEST_PACKET_TYPE_NONE,
		QUEST_PACKET_TYPE_BEGIN,
		QUEST_PACKET_TYPE_UPDATE,
		QUEST_PACKET_TYPE_END,
	};

	BYTE byQuestPacketType = QUEST_PACKET_TYPE_NONE;

	if (0 != (c_rFlag & QUEST_SEND_IS_BEGIN))
	{
		BYTE isBegin;
		if (!Recv(sizeof(isBegin), &isBegin))
			return false;

		if (isBegin)
			byQuestPacketType = QUEST_PACKET_TYPE_BEGIN;
		else
			byQuestPacketType = QUEST_PACKET_TYPE_END;
	}
	else
	{
		byQuestPacketType = QUEST_PACKET_TYPE_UPDATE;
	}

	// Recv Data Start
	char szTitle[30 + 1] = "";
	char szClockName[16 + 1] = "";
	int iClockValue = 0;
	char szCounterName[16 + 1] = "";
	int iCounterValue = 0;
	char szIconFileName[24 + 1] = "";

	if (0 != (c_rFlag & QUEST_SEND_TITLE))
	{
		if (!Recv(sizeof(szTitle), &szTitle))
			return false;

		szTitle[30] = '\0';
	}
	if (0 != (c_rFlag & QUEST_SEND_CLOCK_NAME))
	{
		if (!Recv(sizeof(szClockName), &szClockName))
			return false;

		szClockName[16] = '\0';
	}
	if (0 != (c_rFlag & QUEST_SEND_CLOCK_VALUE))
	{
		if (!Recv(sizeof(iClockValue), &iClockValue))
			return false;
	}
	if (0 != (c_rFlag & QUEST_SEND_COUNTER_NAME))
	{
		if (!Recv(sizeof(szCounterName), &szCounterName))
			return false;

		szCounterName[16] = '\0';
	}
	if (0 != (c_rFlag & QUEST_SEND_COUNTER_VALUE))
	{
		if (!Recv(sizeof(iCounterValue), &iCounterValue))
			return false;
	}
	if (0 != (c_rFlag & QUEST_SEND_ICON_FILE))
	{
		if (!Recv(sizeof(szIconFileName), &szIconFileName))
			return false;

		szIconFileName[24] = '\0';
	}
	// Recv Data End

	CPythonQuest& rkQuest = CPythonQuest::Instance();

	// Process Start
	if (QUEST_PACKET_TYPE_END == byQuestPacketType)
	{
		rkQuest.DeleteQuestInstance(QuestInfo.index);
#if defined(ENABLE_QUEST_RENEWAL)
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "DeleteQuest", Py_BuildValue("(ii)", QuestInfo.type, QuestInfo.index));
#endif
	}
	else if (QUEST_PACKET_TYPE_UPDATE == byQuestPacketType)
	{
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
		std::string text = szTitle;
		if (text.find("^") != -1)
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "GetQuestLetterName", Py_BuildValue("(iiissssii)", byQuestPacketType, QuestInfo.index, c_rFlag, szTitle, szClockName, szCounterName, szIconFileName, iClockValue, iCounterValue));
		else
#endif
		{
			if (!rkQuest.IsQuest(QuestInfo.index))
			{
#if defined(ENABLE_QUEST_RENEWAL)
				rkQuest.MakeQuest(QuestInfo.index, QuestInfo.type, QuestInfo.is_confirmed);
#else
				rkQuest.MakeQuest(QuestInfo.index);
#endif
			}

			if (strlen(szTitle) > 0)
				rkQuest.SetQuestTitle(QuestInfo.index, szTitle);
			if (strlen(szClockName) > 0)
				rkQuest.SetQuestClockName(QuestInfo.index, szClockName);
			if (strlen(szCounterName) > 0)
				rkQuest.SetQuestCounterName(QuestInfo.index, szCounterName);
			if (strlen(szIconFileName) > 0)
				rkQuest.SetQuestIconFileName(QuestInfo.index, szIconFileName);
			if (c_rFlag & QUEST_SEND_CLOCK_VALUE)
				rkQuest.SetQuestClockValue(QuestInfo.index, iClockValue);
			if (c_rFlag & QUEST_SEND_COUNTER_VALUE)
				rkQuest.SetQuestCounterValue(QuestInfo.index, iCounterValue);

#if defined(ENABLE_QUEST_RENEWAL)
			rkQuest.SetQuestIsConfirmed(QuestInfo.index, QuestInfo.is_confirmed);
#endif
		}

	}
	else if (QUEST_PACKET_TYPE_BEGIN == byQuestPacketType)
	{

#ifdef ENABLE_MULTILANGUAGE_SYSTEM
		std::string text = szTitle;
		if (text.find("^") != -1)
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "GetQuestLetterName", Py_BuildValue("(iiissssii)", byQuestPacketType, QuestInfo.index, c_rFlag, szTitle, szClockName, szCounterName, szIconFileName, iClockValue, iCounterValue));
		else
#endif
		{
			CPythonQuest::SQuestInstance QuestInstance;
			QuestInstance.dwIndex = QuestInfo.index;
			QuestInstance.strTitle = szTitle;
			QuestInstance.strClockName = szClockName;
			QuestInstance.iClockValue = iClockValue;
			QuestInstance.strCounterName = szCounterName;
			QuestInstance.iCounterValue = iCounterValue;
			QuestInstance.strIconFileName = szIconFileName;
			CPythonQuest::Instance().RegisterQuestInstance(QuestInstance);
		}

	}
	// Process Start End

#if defined(ENABLE_QUEST_RENEWAL)
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshQuest", Py_BuildValue("(ii)", QuestInfo.type, QuestInfo.index));
#else
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshQuest", Py_BuildValue("()"));
#endif
	return true;
}

bool CPythonNetworkStream::RecvQuestConfirmPacket()
{
	TPacketGCQuestConfirm kQuestConfirmPacket;
	if (!Recv(sizeof(kQuestConfirmPacket), &kQuestConfirmPacket))
	{
		Tracen("RecvQuestConfirmPacket Error");
		return false;
	}

	PyObject* poArg = Py_BuildValue("(sii)", kQuestConfirmPacket.msg, kQuestConfirmPacket.timeout, kQuestConfirmPacket.requestPID);
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_OnQuestConfirm", poArg);
	return true;
}

#ifdef ENABLE_GUILD_MARK_PASS
bool CPythonNetworkStream::RecvMarkPass()
{
	TPacketMarkPass pack;
	if (!Recv(sizeof(pack), &pack))
	{
		Tracen("RecvMarkPass Error");
		return false;
	}

	m_dwGuildMarkPass = pack.markpass;
	Tracenf("RecvMarkPass: %u", m_dwGuildMarkPass);
	return true;
}
#endif

bool CPythonNetworkStream::RecvRequestMakeGuild()
{
	TPacketGCBlank blank;
	if (!Recv(sizeof(blank), &blank))
	{
		Tracen("RecvRequestMakeGuild Packet Error");
		return false;
	}

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AskGuildName", Py_BuildValue("()"));

	return true;
}

void CPythonNetworkStream::ToggleGameDebugInfo()
{
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ToggleDebugInfo", Py_BuildValue("()"));
}

bool CPythonNetworkStream::SendExchangeStartPacket(DWORD vid)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGExchange	packet;

	packet.header = HEADER_CG_EXCHANGE;
	packet.subheader = EXCHANGE_SUBHEADER_START;
	packet.arg1 = vid;

	if (!Send(sizeof(packet), &packet))
	{
		Tracef("send_trade_start_packet Error\n");
		return false;
	}

	Tracef("send_trade_start_packet   vid %d \n", vid);
	return SendSequence();
}

bool CPythonNetworkStream::SendExchangeElkAddPacket(const long long lldValue
#ifdef USE_CHEQUE_CURRENCY
, const BYTE bSubHeader
#endif
)
{
	if (!__CanActMainInstance())
	{
		return true;
	}

	TPacketCGExchange p;
	p.header = HEADER_CG_EXCHANGE;
#ifdef USE_CHEQUE_CURRENCY
	p.subheader = bSubHeader;
#else
	p.subheader = EXCHANGE_SUBHEADER_GOLD_ADD;
#endif
	p.arg1 = lldValue;

	if (!Send(sizeof(TPacketCGExchange), &p))
	{
		TraceError("Cannot send: TPacketCGExchange.");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendExchangeItemAddPacket(TItemPos ItemPos, BYTE byDisplayPos)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGExchange	packet;

	packet.header = HEADER_CG_EXCHANGE;
	packet.subheader = EXCHANGE_SUBHEADER_ITEM_ADD;
	packet.Pos = ItemPos;
	packet.arg2 = byDisplayPos;

	if (!Send(sizeof(packet), &packet))
	{
		Tracef("send_trade_item_add_packet Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendExchangeItemDelPacket(BYTE pos)
{
	assert(!"Can't be called function - CPythonNetworkStream::SendExchangeItemDelPacket");
	return true;

	if (!__CanActMainInstance())
		return true;

	TPacketCGExchange	packet;

	packet.header = HEADER_CG_EXCHANGE;
	packet.subheader = EXCHANGE_SUBHEADER_ITEM_DEL;
	packet.arg1 = pos;

	if (!Send(sizeof(packet), &packet))
	{
		Tracef("send_trade_item_del_packet Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendExchangeAcceptPacket()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGExchange	packet;

	packet.header = HEADER_CG_EXCHANGE;
	packet.subheader = EXCHANGE_SUBHEADER_ACCEPT;

	if (!Send(sizeof(packet), &packet))
	{
		Tracef("send_trade_accept_packet Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendExchangeExitPacket()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGExchange	packet;

	packet.header = HEADER_CG_EXCHANGE;
	packet.subheader = EXCHANGE_SUBHEADER_END;

	if (!Send(sizeof(packet), &packet))
	{
		Tracef("send_trade_exit_packet Error\n");
		return false;
	}

	return SendSequence();
}

#ifdef ENABLE_CALENDAR_SYSTEM

bool CPythonNetworkStream::SendCalendarSystemOpen()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGCalendarSend	packet;

	packet.header = HEADER_CG_CALENDAR_SYSTEM;
	packet.subheader = CALENDAR_SUB_HEADER_OPEN;

	if (!Send(sizeof(TPacketCGCalendarSend), &packet))
	{
		Tracef("SendCalendarSystemOpen Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendCalendarSystemClose()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGCalendarSend	packet;

	packet.header = HEADER_CG_CALENDAR_SYSTEM;
	packet.subheader = CALENDAR_SUB_HEADER_CLOSE;

	if (!Send(sizeof(TPacketCGCalendarSend), &packet))
	{
		Tracef("SendCalendarSystemClose Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendCalendarSystem(int day, int index_event, const char* hora_inicio, const char* hora_final)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGCalendarSend packet;

	packet.header = HEADER_CG_CALENDAR_SYSTEM;
	packet.subheader = CALENDAR_SUB_HEADER_SEND_EVENT;

	packet.day = day;
	packet.index_event = index_event;
	strncpy(packet.hora_inicio, hora_inicio, 6);
	strncpy(packet.hora_final, hora_final, 6);

	if (!Send(sizeof(TPacketCGCalendarSend), &packet))
	{
		Tracef("SendCalendarSystem Error\n");
		return false;
	}

	return SendSequence();

}

#endif

#ifdef ENABLE_DUNGEON_INFO

bool CPythonNetworkStream::SendDungeonInfoOpen()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGDungeonInfoSend	packet;

	packet.header = HEADER_CG_DUNGEON_INFO_SYSTEM;
	packet.subheader = DUNGEON_INFO_SUB_HEADER_OPEN;

	if (!Send(sizeof(TPacketCGDungeonInfoSend), &packet))
	{
		Tracef("SendDungeonInfoOpen Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendDungeonInfoTeleport(int index_teleport)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGDungeonInfoSend	packet;

	packet.header = HEADER_CG_DUNGEON_INFO_SYSTEM;
	packet.subheader = DUNGEON_INFO_SUB_HEADER_TELEPORT;
	packet.index = index_teleport;

	if (!Send(sizeof(TPacketCGDungeonInfoSend), &packet))
	{
		Tracef("SendDungeonInfoTeleport Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendDungeonInfoMision(int index)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGDungeonInfoSend	packet;

	packet.header = HEADER_CG_DUNGEON_INFO_SYSTEM;
	packet.subheader = DUNGEON_INFO_SUB_HEADER_MISION;
	packet.index = index;

	if (!Send(sizeof(TPacketCGDungeonInfoSend), &packet))
	{
		Tracef("SendDungeonInfoMision Error\n");
		return false;
	}

	return SendSequence();
}


bool CPythonNetworkStream::SendDungeonInfoRanking(int index_dungeon)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGDungeonInfoSend	packet;

	packet.header = HEADER_CG_DUNGEON_INFO_SYSTEM;
	packet.subheader = DUNGEON_INFO_SUB_HEADER_RANKING;
	packet.index = index_dungeon;

	if (!Send(sizeof(TPacketCGDungeonInfoSend), &packet))
	{
		Tracef("SendDungeonInfoRanking Error\n");
		return false;
	}

	return SendSequence();
}
#endif

bool CPythonNetworkStream::RecvRankInfo()
{
	TPacketGCRankInfo pack;
	if (!Recv(sizeof(pack), &pack))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_RANK_APPEND", Py_BuildValue("(iiisLiis)", pack.iMode, pack.iMyPos, pack.iPos, pack.szName, pack.lValue, pack.bEmpire, pack.bLevel, pack.szGuildName));
	return true;
}

bool CPythonNetworkStream::SendPointResetPacket()
{
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "StartPointReset", Py_BuildValue("()"));
	return true;
}

bool CPythonNetworkStream::__IsPlayerAttacking()
{
	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pkInstMain = rkChrMgr.GetMainInstancePtr();
	if (!pkInstMain)
		return false;

	if (!pkInstMain->IsAttacking())
		return false;

	return true;
}

bool CPythonNetworkStream::RecvScriptPacket()
{
	TPacketGCScript ScriptPacket;

	if (!Recv(sizeof(TPacketGCScript), &ScriptPacket))
	{
		TraceError("RecvScriptPacket_RecvError");
		return false;
	}

	if (ScriptPacket.size < sizeof(TPacketGCScript))
	{
		TraceError("RecvScriptPacket_SizeError");
		return false;
	}

	ScriptPacket.size -= sizeof(TPacketGCScript);

	static const WORD MAX_SCRIPT_PACKET_SIZE = 8192;
	if (ScriptPacket.size > MAX_SCRIPT_PACKET_SIZE)
	{
		TraceError("RecvScriptPacket_SizeOverflow %u", ScriptPacket.size);
		return false;
	}

	static std::string str;
	str = "";
	str.resize(ScriptPacket.size + 1);

	if (!Recv(ScriptPacket.size, &str[0]))
		return false;

	str[str.size() - 1] = '\0';

	int iIndex = CPythonEventManager::Instance().RegisterEventSetFromString(str);

#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	if (str.find("^") != -1)
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "GetQuestString", Py_BuildValue("(si)", str.c_str(), ScriptPacket.skin));
		return true;
	}
#endif

	if (-1 != iIndex)
	{
		CPythonEventManager::Instance().SetVisibleLineCount(iIndex, 30);
		CPythonNetworkStream::Instance().OnScriptEventStart(ScriptPacket.skin, iIndex);
	}

	return true;
}

bool CPythonNetworkStream::SendScriptAnswerPacket(int iAnswer)
{
	TPacketCGScriptAnswer ScriptAnswer;

	ScriptAnswer.header = HEADER_CG_SCRIPT_ANSWER;
	ScriptAnswer.answer = (BYTE)iAnswer;
	if (!Send(sizeof(TPacketCGScriptAnswer), &ScriptAnswer))
	{
		Tracen("Send Script Answer Packet Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendScriptButtonPacket(unsigned int iIndex)
{
	TPacketCGScriptButton ScriptButton;

	ScriptButton.header = HEADER_CG_SCRIPT_BUTTON;
	ScriptButton.idx = iIndex;
	if (!Send(sizeof(TPacketCGScriptButton), &ScriptButton))
	{
		Tracen("Send Script Button Packet Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendAnswerMakeGuildPacket(const char* c_szName)
{
	TPacketCGAnswerMakeGuild Packet;

	Packet.header = HEADER_CG_ANSWER_MAKE_GUILD;
	strncpy(Packet.guild_name, c_szName, GUILD_NAME_MAX_LEN);
	Packet.guild_name[GUILD_NAME_MAX_LEN] = '\0';

	if (!Send(sizeof(Packet), &Packet))
	{
		Tracen("SendAnswerMakeGuild Packet Error");
		return false;
	}

	// 	Tracef(" SendAnswerMakeGuildPacket : %s", c_szName);
	return SendSequence();
}

bool CPythonNetworkStream::SendQuestInputStringPacket(const char* c_szString)
{
	TPacketCGQuestInputString Packet;
	Packet.bHeader = HEADER_CG_QUEST_INPUT_STRING;
	strncpy(Packet.szString, c_szString, QUEST_INPUT_STRING_MAX_NUM);

	if (!Send(sizeof(Packet), &Packet))
	{
		Tracen("SendQuestInputStringPacket Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendQuestInputStringLongPacket(const char* c_pszString)
{
	TPacketCGQuestInputLongString Packet;
	Packet.bHeader = HEADER_CG_QUEST_INPUT_LONG_STRING;
	strncpy(Packet.szString, c_pszString, QUEST_INPUT_STRING_LONG_MAX_NUM);

	if (!Send(sizeof(Packet), &Packet))
	{
		Tracen("SendQuestInputStringLongPacket Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendQuestConfirmPacket(BYTE byAnswer, DWORD dwPID)
{
	TPacketCGQuestConfirm kPacket;
	kPacket.header = HEADER_CG_QUEST_CONFIRM;
	kPacket.answer = byAnswer;
	kPacket.requestPID = dwPID;

	if (!Send(sizeof(kPacket), &kPacket))
	{
		Tracen("SendQuestConfirmPacket Error");
		return false;
	}

	Tracenf(" SendQuestConfirmPacket : %d, %d", byAnswer, dwPID);
	return SendSequence();
}

bool CPythonNetworkStream::RecvSkillCoolTimeEnd()
{
	TPacketGCSkillCoolTimeEnd kPacketSkillCoolTimeEnd;
	if (!Recv(sizeof(kPacketSkillCoolTimeEnd), &kPacketSkillCoolTimeEnd))
	{
		Tracen("CPythonNetworkStream::RecvSkillCoolTimeEnd - RecvError");
		return false;
	}

	CPythonPlayer::Instance().EndSkillCoolTime(kPacketSkillCoolTimeEnd.bSkill);

	return true;
}

bool CPythonNetworkStream::RecvSkillLevel()
{
	assert(!"CPythonNetworkStream::RecvSkillLevel - Don't use this function");
	TPacketGCSkillLevel packet;
	if (!Recv(sizeof(TPacketGCSkillLevel), &packet))
	{
		Tracen("CPythonNetworkStream::RecvSkillLevel - RecvError");
		return false;
	}

	DWORD dwSlotIndex;

	CPythonPlayer& rkPlayer = CPythonPlayer::Instance();
	for (int i = 0; i < SKILL_MAX_NUM; ++i)
	{
		if (rkPlayer.GetSkillSlotIndex(i, &dwSlotIndex))
			rkPlayer.SetSkillLevel(dwSlotIndex, packet.abSkillLevels[i]);
	}

	__RefreshSkillWindow();
	__RefreshStatus();
	Tracef(" >> RecvSkillLevel\n");
	return true;
}

bool CPythonNetworkStream::RecvSkillLevelNew()
{
	TPacketGCSkillLevelNew packet;

	if (!Recv(sizeof(TPacketGCSkillLevelNew), &packet))
	{
		Tracen("CPythonNetworkStream::RecvSkillLevelNew - RecvError");
		return false;
	}

	// Tracef("HORSEDBG CLIENT_RECV_SKILL_NEW pkt130=%u grade130=%u pkt131=%u grade131=%u pkt137=%u pkt138=%u pkt139=%u\n",
	// 	packet.skills[130].bLevel,
	// 	packet.skills[130].bMasterType,
	// 	packet.skills[131].bLevel,
	// 	packet.skills[131].bMasterType,
	// 	packet.skills[137].bLevel,
	// 	packet.skills[138].bLevel,
	// 	packet.skills[139].bLevel);

	CPythonPlayer& rkPlayer = CPythonPlayer::Instance();

	rkPlayer.SetSkill(7, 0);
	rkPlayer.SetSkill(8, 0);

	for (int i = 0; i < SKILL_MAX_NUM; ++i)
	{
		TPlayerSkill& rPlayerSkill = packet.skills[i];

#ifdef ENABLE_78_SKILLS

#ifdef ENABLE_WOLFMAN_CHARACTER
		if (i >= 221 && i <= 229 && rPlayerSkill.bLevel)
#else
		if (i >= 221 && i <= 228 && rPlayerSkill.bLevel)
#endif
			rkPlayer.SetSkill(7, i);
#ifdef ENABLE_WOLFMAN_CHARACTER
		if (i >= 236 && i <= 244 && rPlayerSkill.bLevel)
#else
		if (i >= 236 && i <= 243 && rPlayerSkill.bLevel)
#endif
			rkPlayer.SetSkill(8, i);
#endif

		if (i >= 112 && i <= 115 && rPlayerSkill.bLevel)
			rkPlayer.SetSkill(7, i);

		if (i >= 116 && i <= 119 && rPlayerSkill.bLevel)
			rkPlayer.SetSkill(8, i);

		rkPlayer.SetSkillLevel_(i, rPlayerSkill.bMasterType, rPlayerSkill.bLevel);
	}

	// Tracef("HORSEDBG CLIENT_RECV_SKILL_NEW_DONE pkt130=%u pkt131=%u\n",
	// 	packet.skills[130].bLevel,
	// 	packet.skills[131].bLevel);

	__RefreshSkillWindow();
	__RefreshStatus();
	//Tracef(" >> RecvSkillLevelNew\n");
	return true;
}


bool CPythonNetworkStream::RecvDamageInfoPacket()
{
	TPacketGCDamageInfo DamageInfoPacket;

	if (!Recv(sizeof(TPacketGCDamageInfo), &DamageInfoPacket))
	{
		Tracen("Recv Target Packet Error");
		return false;
	}
	
	CInstanceBase * pInstTarget = CPythonCharacterManager::Instance().GetInstancePtr(DamageInfoPacket.dwVictimVID);
	CInstanceBase * pInstMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
	bool bSelf = (pInstTarget == pInstMain);
	bool bTarget = (pInstTarget == m_pInstTarget);

#ifdef ENABLE_DAMAGE_TARGET_MODE
	const bool bShowAllTargets = CPythonSystem::Instance().IsDamageTargetMultiple();
#else
	const bool bShowAllTargets = false;
#endif

	const bool bMyAttack = (pInstMain && DamageInfoPacket.dwAttackerVID == pInstMain->GetVirtualID());
	bool bShowAsTarget = bTarget;
	if (bShowAllTargets && bMyAttack)
		bShowAsTarget = true;

	// Single target: only selected victim. Multiple: every victim you hit.
	if (pInstTarget && (bSelf || bShowAsTarget))
	{
		BYTE bFlag = DamageInfoPacket.flag;

		if (DamageInfoPacket.damage > 0)
		{
			bFlag &= ~(CInstanceBase::DAMAGE_BLOCK | CInstanceBase::DAMAGE_DODGE
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
				| CInstanceBase::DAMAGE_MISS
#endif
				);
		}
		else if ((bFlag & CInstanceBase::DAMAGE_BLOCK) || (bFlag & CInstanceBase::DAMAGE_DODGE)
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
			|| (bFlag & CInstanceBase::DAMAGE_MISS)
#endif
			)
		{
			pInstTarget->AddDamageEffect(0, bFlag, bSelf, bShowAsTarget, DamageInfoPacket.dwVictimVID, DamageInfoPacket.dwAttackerVID);
			return true;
		}
		else if (DamageInfoPacket.damage == 0)
		{
			return true;
		}

		pInstTarget->AddDamageEffect(DamageInfoPacket.damage, bFlag, bSelf, bShowAsTarget, DamageInfoPacket.dwVictimVID, DamageInfoPacket.dwAttackerVID);
	}

	return true;
}
bool CPythonNetworkStream::RecvTargetPacket()
{
	TPacketGCTarget TargetPacket;

	if (!Recv(sizeof(TPacketGCTarget), &TargetPacket))
	{
		Tracen("Recv Target Packet Error");
		return false;
	}

	CInstanceBase* pInstPlayer = CPythonCharacterManager::Instance().GetMainInstancePtr();
	CInstanceBase* pInstTarget = CPythonCharacterManager::Instance().GetInstancePtr(TargetPacket.dwVID);
	if (pInstPlayer && pInstTarget)
	{
		if (!pInstTarget->IsDead())
		{
#if defined(WJ_COMBAT_ZONE_HIDE_INFO_USER)
			if (pInstPlayer->IsCombatZoneMap() || pInstTarget->IsCombatZoneMap())
			{
				m_pInstTarget = pInstTarget;
				//return true;
			}
#endif

#ifdef ENABLE_ORE_SELF_DESTROY_TIMER
			if (pInstTarget->IsResource())
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetResourceTargetBoard", Py_BuildValue("(i)", TargetPacket.dwVID));
			}
			else
#endif
#ifdef ENABLE_VIEW_TARGET_PLAYER_HP
			if (pInstTarget->IsBuilding())
#else
			if (pInstTarget->IsPC() || pInstTarget->IsBuilding())
#endif
#ifdef ENABLE_VIEW_TARGET_PLAYER_HP
#ifdef ENABLE_TARGET_PING
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "CloseTargetBoardIfDifferent", Py_BuildValue("(iiiii)", TargetPacket.dwVID, TargetPacket.bHPPercent, TargetPacket.iMinHP, TargetPacket.iMaxHP, TargetPacket.iPing));
#else
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "CloseTargetBoardIfDifferent", Py_BuildValue("(iiii)", TargetPacket.dwVID, TargetPacket.bHPPercent, TargetPacket.iMinHP, TargetPacket.iMaxHP));
#endif
#else
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "CloseTargetBoardIfDifferent", Py_BuildValue("(ii)", TargetPacket.dwVID, TargetPacket.bHPPercent));
#endif
			else if (pInstPlayer->CanViewTargetHP(*pInstTarget))
			{
#ifdef ENABLE_VIEW_TARGET_PLAYER_HP
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetHPTargetBoard", Py_BuildValue(
#ifdef ELEMENT_TARGET
#ifdef ENABLE_TARGET_PING
					"(iiiiii)",
#else
					"(iiiii)",
#endif
#else
#ifdef ENABLE_TARGET_PING
					"(iiiii)",
#else
					"(iii)",
#endif
#endif
					TargetPacket.dwVID, TargetPacket.bHPPercent, TargetPacket.iMinHP, TargetPacket.iMaxHP, TargetPacket.bElement
#ifdef ENABLE_TARGET_PING
					, TargetPacket.iPing
#endif
					));
#else
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetHPTargetBoard", Py_BuildValue(
#ifdef ELEMENT_TARGET
					"(iii)",
#else
					"(ii)",
#endif

					TargetPacket.dwVID, TargetPacket.bHPPercent, TargetPacket.bElement));
#endif
#ifdef ENABLE_HIDE_COSTUME_SYSTEM
				if (pInstTarget->IsPC())
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetHideCostumeTargetBoard", Py_BuildValue("(is)", TargetPacket.dwVID, TargetPacket.dwCostumeHideID));
#endif
			}
			else
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "CloseTargetBoard", Py_BuildValue("()"));

			m_pInstTarget = pInstTarget;
		}
	}
	else
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "CloseTargetBoard", Py_BuildValue("()"));
	}

	return true;
}

#ifdef ENABLE_SEND_TARGET_INFO
bool CPythonNetworkStream::RecvTargetInfoPacket()
{
	TPacketGCTargetInfo pGC;
	if (!Recv(sizeof(pGC), &pGC))
	{
		TraceError("RecvTargetInfoPacket >> cannot recv (1)");
		return false;
	}

	if (pGC.count > 0)
	{
		static const DWORD MAX_TARGET_DROPS = 64;
		if (pGC.count > MAX_TARGET_DROPS)
		{
			TraceError("RecvTargetInfoPacket: invalid count %u", pGC.count);
			return false;
		}

		std::vector<STargetItemInfo> vecRes(static_cast<size_t>(pGC.count));

		if (!Recv(vecRes.size() * sizeof(vecRes[0]), vecRes.data()))
		{
			TraceError("RecvTargetInfoPacket >> cannot recv (2)");
			return false;
		}

		for (const auto& item : vecRes)
		{
#ifdef ENABLE_SEND_TARGET_INFO_EXTENDED
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
									"BINARY_AddTargetMonsterDropInfo",
									Py_BuildValue("(iiii)",
									pGC.race,
									item.vnum,
									item.count,
									item.rarity));
#else
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
									"BINARY_AddTargetMonsterDropInfo",
									Py_BuildValue("(iii)",
									pGC.race,
									item.vnum,
									item.count));
#endif
		}
	}
	else
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
								"BINARY_AddTargetMonsterDropInfo",
								Py_BuildValue("(iii)",
								pGC.race,
								-1,
								-1));
	}

	const auto* pMainInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (pMainInst)
	{
		auto* pTargetInst = CPythonCharacterManager::Instance().GetInstancePtr(pGC.vid);
		if (!pTargetInst || pTargetInst->IsDead())
		{
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "CloseTargetBoard", Py_BuildValue("()"));
			return true;
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
								"BINARY_RefreshTargetMonsterDropInfo",
								Py_BuildValue("(i)",
								pGC.race));
	}

	return true;
}
#endif

bool CPythonNetworkStream::RecvMountPacket()
{
	TPacketGCMount MountPacket;

	if (!Recv(sizeof(TPacketGCMount), &MountPacket))
	{
		Tracen("Recv Mount Packet Error");
		return false;
	}

	CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetInstancePtr(MountPacket.vid);

	if (pInstance)
	{
		// Mount
		if (0 != MountPacket.mount_vid)
		{
			//			pInstance->Ride(MountPacket.pos, MountPacket.mount_vid);
		}
		// Unmount
		else
		{
			//			pInstance->Unride(MountPacket.pos, MountPacket.x, MountPacket.y);
		}
	}

	if (CPythonPlayer::Instance().IsMainCharacterIndex(MountPacket.vid))
	{
		//		CPythonPlayer::Instance().SetRidingVehicleIndex(MountPacket.mount_vid);
	}

	return true;
}
#ifdef ENABLE_SHOW_CHEST_DROP
#include "../GameLib/ItemManager.h"
bool CPythonNetworkStream::RecvChestDrop()
{
	TPacketGCChestDrop p;
	if (!Recv(sizeof(TPacketGCChestDrop), &p))
		return false;

	DWORD chestItemVnum;
	if (!Recv(sizeof(DWORD), &chestItemVnum))
		return false;

	DWORD chestItemCount;
	if (!Recv(sizeof(DWORD), &chestItemCount))
		return false;

	if (chestItemCount > 0)
	{
		CItemManager::TChestDropItemInfoVec drop_vec;
		drop_vec.clear();
		for (DWORD j = 0; j < chestItemCount; ++j)
		{
			DWORD itemVnum;
			if (!Recv(sizeof(DWORD), &itemVnum))
				return false;
			DWORD itemCount;
			if (!Recv(sizeof(DWORD), &itemCount))
				return false;
			CItemManager::SDropItemInfo drop;
			drop.dwDropVnum = itemVnum;
			drop.iCount = itemCount;
			drop_vec.emplace_back(drop);
		}
		CItemManager::Instance().LoadChestDropFromServer(chestItemVnum, drop_vec);

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OpenChestDrop", Py_BuildValue("(i)", chestItemVnum));
	}
	return true;

}
#endif

bool CPythonNetworkStream::RecvChangeSpeedPacket()
{
	TPacketGCChangeSpeed SpeedPacket;

	if (!Recv(sizeof(TPacketGCChangeSpeed), &SpeedPacket))
	{
		Tracen("Recv Speed Packet Error");
		return false;
	}

	CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetInstancePtr(SpeedPacket.vid);

	if (!pInstance)
		return true;

	//	pInstance->SetWalkSpeed(SpeedPacket.walking_speed);
	//	pInstance->SetRunSpeed(SpeedPacket.running_speed);
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////
// Recv

bool CPythonNetworkStream::SendAttackPacket(UINT uMotAttack, DWORD dwVIDVictim)
{
	if (!__CanActMainInstance())
		return true;

#ifdef ATTACK_TIME_LOG
	static DWORD prevTime = timeGetTime();
	DWORD curTime = timeGetTime();
	TraceError("TIME: %.4f(%.4f) ATTACK_PACKET: %d TARGET: %d", curTime / 1000.0f, (curTime - prevTime) / 1000.0f, uMotAttack, dwVIDVictim);
	prevTime = curTime;
#endif

TPacketCGAttack kPacketAtk;

	kPacketAtk.header = HEADER_CG_ATTACK;
	kPacketAtk.bType = static_cast<BYTE>(uMotAttack);
	kPacketAtk.dwVID = dwVIDVictim;
	kPacketAtk.bCRCMagicCubeProcPiece = 0;
	kPacketAtk.bCRCMagicCubeFilePiece = 0;
	kPacketAtk.bPacket = TRUE;
	kPacketAtk.lSX = 0;
	kPacketAtk.lSY = 0;
	kPacketAtk.lX = 0;
	kPacketAtk.lY = 0;
	kPacketAtk.fSyncDestX = 0.0f;
	kPacketAtk.fSyncDestY = 0.0f;
	kPacketAtk.dwBlendDuration = 0;
	kPacketAtk.dwComboMotion = 0;
	kPacketAtk.dwTime = ELTimer_GetServerMSec();

	if (!Send(sizeof(kPacketAtk), &kPacketAtk))
	{
		// Send buf full under splash — flush ciphertext and retry once.
		FlushSendBuffer();
		if (!Send(sizeof(kPacketAtk), &kPacketAtk))
		{
#ifdef _DEBUG
			Tracen("Send Battle Attack Packet Error");
#endif
			return false;
		}
	}

	return SendSequence();
}

// Enhanced SendAttackPacket with blending position data for improved sync
bool CPythonNetworkStream::SendAttackPacket(UINT uMotAttack, DWORD dwVIDVictim, BlendingPosition& sBlending)
{
	if (!__CanActMainInstance())
		return true;

	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pkInstMain = rkChrMgr.GetMainInstancePtr();

	TPacketCGAttack kPacketAtk;

	kPacketAtk.header = HEADER_CG_ATTACK;
	kPacketAtk.bType = static_cast<BYTE>(uMotAttack);
	kPacketAtk.dwVID = dwVIDVictim;
	kPacketAtk.bCRCMagicCubeProcPiece = 0;
	kPacketAtk.bCRCMagicCubeFilePiece = 0;
	kPacketAtk.bPacket = TRUE;
	kPacketAtk.lX = (long)sBlending.dest.x;
	kPacketAtk.lY = (long)sBlending.dest.y;
	kPacketAtk.lSX = (long)sBlending.source.x;
	kPacketAtk.lSY = (long)sBlending.source.y;
	kPacketAtk.fSyncDestX = sBlending.dest.x;
	// Sources and dest are normalized with both coordinates positive
	// Since fSync are meant to be broadcasted to other clients, the Y has to preserve the negative coord
	kPacketAtk.fSyncDestY = -sBlending.dest.y;
	kPacketAtk.dwBlendDuration = (unsigned int)(sBlending.duration * 1000);
	kPacketAtk.dwComboMotion = pkInstMain ? pkInstMain->GetComboIndex() : 0;
	kPacketAtk.dwTime = ELTimer_GetServerMSec();

	if (kPacketAtk.lX && kPacketAtk.lY)
		__LocalPositionToGlobalPosition(kPacketAtk.lX, kPacketAtk.lY);

	__LocalPositionToGlobalPosition(kPacketAtk.lSX, kPacketAtk.lSY);

	if (!Send(sizeof(kPacketAtk), &kPacketAtk))
	{
		FlushSendBuffer();
		if (!Send(sizeof(kPacketAtk), &kPacketAtk))
		{
			Tracen("Send Battle Attack Packet Error");
			return false;
		}
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSpecial(int nLen, void* pvBuf)
{
	// Simply send the packet directly since we no longer use CRC fields
	return Send(nLen, pvBuf);
}

bool CPythonNetworkStream::RecvAddFlyTargetingPacket()
{
	TPacketGCFlyTargeting kPacket;
	if (!Recv(sizeof(kPacket), &kPacket))
		return false;

	__GlobalPositionToLocalPosition(kPacket.lX, kPacket.lY);

	Tracef("VID [%d] Added to target settings\n", kPacket.dwShooterVID);

	CPythonCharacterManager& rpcm = CPythonCharacterManager::Instance();

	CInstanceBase* pShooter = rpcm.GetInstancePtr(kPacket.dwShooterVID);

	if (!pShooter)
	{
#ifndef _DEBUG
		TraceError("CPythonNetworkStream::RecvFlyTargetingPacket() - dwShooterVID[%d] NOT EXIST", kPacket.dwShooterVID);
#endif
		return true;
	}

	CInstanceBase* pTarget = rpcm.GetInstancePtr(kPacket.dwTargetVID);

	if (kPacket.dwTargetVID && pTarget)
	{
		pShooter->GetGraphicThingInstancePtr()->AddFlyTarget(pTarget->GetGraphicThingInstancePtr());
	}
	else
	{
		float h = 60.0f; // TEMPORARY HEIGHT
		if (CPythonBackground::Instance().IsMapReady())
		{
			h = CPythonBackground::Instance().GetHeight(kPacket.lX, kPacket.lY) + 60.0f;
		}
		pShooter->GetGraphicThingInstancePtr()->AddFlyTarget(Vector3(kPacket.lX, kPacket.lY, h));
		//pShooter->GetGraphicThingInstancePtr()->SetFlyTarget(kPacket.kPPosTarget.x,kPacket.kPPosTarget.y,);
	}

	return true;
}

bool CPythonNetworkStream::RecvFlyTargetingPacket()
{
	TPacketGCFlyTargeting kPacket;
	if (!Recv(sizeof(kPacket), &kPacket))
		return false;

	__GlobalPositionToLocalPosition(kPacket.lX, kPacket.lY);

	//Tracef("CPythonNetworkStream::RecvFlyTargetingPacket - VID [%d]\n",kPacket.dwShooterVID);

	CPythonCharacterManager& rpcm = CPythonCharacterManager::Instance();

	CInstanceBase* pShooter = rpcm.GetInstancePtr(kPacket.dwShooterVID);

	if (!pShooter)
	{
#ifdef _DEBUG
		TraceError("CPythonNetworkStream::RecvFlyTargetingPacket() - dwShooterVID[%d] NOT EXIST", kPacket.dwShooterVID);
#endif
		return true;
	}

	CInstanceBase* pTarget = rpcm.GetInstancePtr(kPacket.dwTargetVID);

	if (kPacket.dwTargetVID && pTarget)
	{
		pShooter->GetGraphicThingInstancePtr()->SetFlyTarget(pTarget->GetGraphicThingInstancePtr());
	}
	else
	{
		float h = 60.0f; // TEMPORARY HEIGHT
		if (CPythonBackground::Instance().IsMapReady())
		{
			h = CPythonBackground::Instance().GetHeight(kPacket.lX, kPacket.lY) + 60.0f;
		}
		pShooter->GetGraphicThingInstancePtr()->SetFlyTarget(Vector3(kPacket.lX, kPacket.lY, h));
		//pShooter->GetGraphicThingInstancePtr()->SetFlyTarget(kPacket.kPPosTarget.x,kPacket.kPPosTarget.y,);
	}

	return true;
}

bool CPythonNetworkStream::SendShootPacket(UINT uSkill)
{
	TPacketCGShoot kPacketShoot;
	kPacketShoot.bHeader = HEADER_CG_SHOOT;
	kPacketShoot.bType = static_cast<BYTE>(uSkill);

	if (!Send(sizeof(kPacketShoot), &kPacketShoot))
	{
		Tracen("SendShootPacket Error");
		return false;
	}

	return SendSequence();
}
#ifdef ENABLE_MANAGER_BANK_SYSTEM
bool CPythonNetworkStream::RecvAccountBankPacket()
{
	TPacketCGBank p;
	if (!Recv(sizeof(TPacketCGBank), &p))
	{
		Tracen("RecvAccountBankPacket Error");
		return false;
	}

	CPythonManagerBank::instance()->Append(p);
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_Account_Bank_Logs", Py_BuildValue("()"));
	return true;
}
#endif
bool CPythonNetworkStream::SendAddFlyTargetingPacket(DWORD dwTargetVID, const TPixelPosition& kPPosTarget)
{
	TPacketCGFlyTargeting packet;

	//CPythonCharacterManager & rpcm = CPythonCharacterManager::Instance();

	packet.bHeader = HEADER_CG_ADD_FLY_TARGETING;
	packet.dwTargetVID = dwTargetVID;
	packet.lX = kPPosTarget.x;
	packet.lY = kPPosTarget.y;

	__LocalPositionToGlobalPosition(packet.lX, packet.lY);

	if (!Send(sizeof(packet), &packet))
	{
		Tracen("Send FlyTargeting Packet Error");
		return false;
	}

	return SendSequence();
}


bool CPythonNetworkStream::SendFlyTargetingPacket(DWORD dwTargetVID, const TPixelPosition& kPPosTarget)
{
	TPacketCGFlyTargeting packet;

	//CPythonCharacterManager & rpcm = CPythonCharacterManager::Instance();

	packet.bHeader = HEADER_CG_FLY_TARGETING;
	packet.dwTargetVID = dwTargetVID;
	packet.lX = kPPosTarget.x;
	packet.lY = kPPosTarget.y;

	__LocalPositionToGlobalPosition(packet.lX, packet.lY);

	if (!Send(sizeof(packet), &packet))
	{
		Tracen("Send FlyTargeting Packet Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::RecvCreateFlyPacket()
{
	TPacketGCCreateFly kPacket;
	if (!Recv(sizeof(TPacketGCCreateFly), &kPacket))
		return false;

	CFlyingManager& rkFlyMgr = CFlyingManager::Instance();
	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();

	CInstanceBase* pkStartInst = rkChrMgr.GetInstancePtr(kPacket.dwStartVID);
	CInstanceBase* pkEndInst = rkChrMgr.GetInstancePtr(kPacket.dwEndVID);
	if (!pkStartInst || !pkEndInst)
		return true;

	rkFlyMgr.CreateIndexedFly(kPacket.bType, pkStartInst->GetGraphicThingInstancePtr(), pkEndInst->GetGraphicThingInstancePtr());

	return true;
}

#ifdef ENABLE_TARGET_PING
bool CPythonNetworkStream::SendReportPingPacket(DWORD dwPing)
{
	if (m_strPhase != "Game")
		return false;

	if (dwPing == 0 || dwPing >= 10000)
		return false;

	TPacketCGReportPing packet;
	packet.header = HEADER_CG_REPORT_PING;
	packet.dwPing = dwPing;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}
#endif

bool CPythonNetworkStream::SendTargetPacket(DWORD dwVID)
{
	TPacketCGTarget packet;
	packet.header = HEADER_CG_TARGET;
	packet.dwVID = dwVID;

	if (!Send(sizeof(packet), &packet))
	{
		Tracen("Send Target Packet Error");
		return false;
	}

	return SendSequence();
}

#ifdef ENABLE_SKILL_COLOR_SYSTEM
bool CPythonNetworkStream::SendSkillColorPacket(BYTE bSkillSlot,
	DWORD dwCol1,
	DWORD dwCol2,
	DWORD dwCol3,
	DWORD dwCol4,
	DWORD dwCol5
)
{
	TPacketCGSkillColor CGPacket;
	CGPacket.bHeader = HEADER_CG_SKILL_COLOR;
	CGPacket.bSkillSlot = bSkillSlot;
	CGPacket.dwCol1 = dwCol1;
	CGPacket.dwCol2 = dwCol2;
	CGPacket.dwCol3 = dwCol3;
	CGPacket.dwCol4 = dwCol4;
	CGPacket.dwCol5 = dwCol5;

	if (!Send(sizeof(CGPacket), &CGPacket))
	{
		Tracen("Send Skill Color Packet Error");
		return false;
	}

	return SendSequence();
}
#endif

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
bool CPythonNetworkStream::SendEffectColorPacket(BYTE bSlot,
	DWORD dwCol1,
	DWORD dwCol2,
	DWORD dwCol3,
	DWORD dwCol4,
	DWORD dwCol5
)
{
	TPacketCGEffectColor CGPacket;
	CGPacket.bHeader = HEADER_CG_EFFECT_COLOR;
	CGPacket.bSlot = bSlot;
	CGPacket.dwCol1 = dwCol1;
	CGPacket.dwCol2 = dwCol2;
	CGPacket.dwCol3 = dwCol3;
	CGPacket.dwCol4 = dwCol4;
	CGPacket.dwCol5 = dwCol5;

	if (!Send(sizeof(CGPacket), &CGPacket))
	{
		Tracen("Send Effect Color Packet Error");
		return false;
	}

	return SendSequence();
}
#endif

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
bool CPythonNetworkStream::SendWeaponTraceColorPacket(DWORD dwColor)
{
	TPacketCGWeaponTraceColor CGPacket;
	CGPacket.bHeader = HEADER_CG_WEAPON_TRACE_COLOR;
	CGPacket.dwColor = dwColor;

	if (!Send(sizeof(CGPacket), &CGPacket))
	{
		Tracen("Send Weapon Trace Color Packet Error");
		return false;
	}

	return SendSequence();
}
#endif


bool CPythonNetworkStream::SendSyncPositionElementPacket(DWORD dwVictimVID, DWORD dwVictimX, DWORD dwVictimY)
{
	TPacketCGSyncPositionElement kSyncPos;
	kSyncPos.dwVID = dwVictimVID;
	kSyncPos.lX = dwVictimX;
	kSyncPos.lY = dwVictimY;

	__LocalPositionToGlobalPosition(kSyncPos.lX, kSyncPos.lY);

	if (!Send(sizeof(kSyncPos), &kSyncPos))
	{
		Tracen("CPythonNetworkStream::SendSyncPositionElementPacket - ERROR");
		return false;
	}

	return true;
}

bool CPythonNetworkStream::SendSyncPositionBatch(const DWORD* pVIDs, const long* pXs, const long* pYs, unsigned int uCount)
{
	if (!pVIDs || !pXs || !pYs || uCount == 0)
		return true;

	TPacketCGSyncPosition kHdr;
	kHdr.bHeader = HEADER_CG_SYNC_POSITION;
	kHdr.wSize = static_cast<WORD>(sizeof(kHdr) + sizeof(TPacketCGSyncPositionElement) * uCount);

	std::vector<char> buf(kHdr.wSize);
	memcpy(&buf[0], &kHdr, sizeof(kHdr));
	char* pOut = &buf[0] + sizeof(kHdr);
	for (unsigned int i = 0; i < uCount; ++i)
	{
		TPacketCGSyncPositionElement el;
		el.dwVID = pVIDs[i];
		el.lX = pXs[i];
		el.lY = pYs[i];
		__LocalPositionToGlobalPosition(el.lX, el.lY);
		memcpy(pOut, &el, sizeof(el));
		pOut += sizeof(el);
	}

	if (!Send(kHdr.wSize, &buf[0]))
	{
		Tracen("CPythonNetworkStream::SendSyncPositionBatch - ERROR");
		return false;
	}
	return SendSequence();
}

bool CPythonNetworkStream::RecvMessenger()
{
	TPacketGCMessenger p;
	if (!Recv(sizeof(p), &p))
		return false;

	int iSize = p.size - sizeof(p);
	char char_name[24 + 1];

	switch (p.subheader)
	{
	case MESSENGER_SUBHEADER_GC_LIST:
	{
		TPacketGCMessengerListOnline on;
		while (iSize)
		{
			if (!Recv(sizeof(TPacketGCMessengerListOffline), &on))
				return false;

			if (on.length >= sizeof(char_name))
				return false;

			if (!Recv(on.length, char_name))
				return false;

			char_name[on.length] = '\0';

			if (on.connected & MESSENGER_CONNECTED_STATE_ONLINE)
				CPythonMessenger::Instance().OnFriendLogin(char_name);
			else
				CPythonMessenger::Instance().OnFriendLogout(char_name);

			if (on.connected & MESSENGER_CONNECTED_STATE_MOBILE)
				CPythonMessenger::Instance().SetMobile(char_name, TRUE);

			iSize -= sizeof(TPacketGCMessengerListOffline);
			iSize -= on.length;
		}
		break;
	}

	case MESSENGER_SUBHEADER_GC_LOGIN:
	{
		TPacketGCMessengerLogin p;
		if (!Recv(sizeof(p), &p))
			return false;
		if (!Recv(p.length, char_name))
			return false;
		char_name[p.length] = 0;
		CPythonMessenger::Instance().OnFriendLogin(char_name);
		__RefreshTargetBoardByName(char_name);
		break;
	}

	case MESSENGER_SUBHEADER_GC_LOGOUT:
	{
		TPacketGCMessengerLogout logout;
		if (!Recv(sizeof(logout), &logout))
			return false;
		if (!Recv(logout.length, char_name))
			return false;
		char_name[logout.length] = 0;
		CPythonMessenger::Instance().OnFriendLogout(char_name);
		break;
	}

#ifdef ENABLE_FRIENDLIST_DETAILS
	case MESSENGER_SUBHEADER_GC_INFO:
	{
		TPacketGCMessengerInfo info;
		if (iSize < (int)sizeof(TPacketGCMessengerInfo))
		{
			TraceError("RecvMessenger INFO: iSize=%d sizeof(info)=%u pack.size=%u (rebuild game+binary!)", iSize, (unsigned)sizeof(TPacketGCMessengerInfo), p.size);
			return false;
		}
		if (!Recv(sizeof(info), &info))
		{
			TraceError("RecvMessenger INFO: Recv(info) failed sizeof=%u", (unsigned)sizeof(info));
			return false;
		}
		iSize -= sizeof(info);

		if (info.length > sizeof(char_name) - 1)
		{
			TraceError("RecvMessenger INFO: bad name length=%u", info.length);
			return false;
		}
		if (iSize < (int)info.length)
		{
			TraceError("RecvMessenger INFO: remaining=%d < length=%u", iSize, info.length);
			return false;
		}
		if (!Recv(info.length, char_name))
			return false;
		iSize -= info.length;

		char_name[info.length] = 0;
		info.szMapName[MESSENGER_MAP_NAME_MAX_LEN] = 0;
		CPythonMessenger::Instance().OnFriendInfo(char_name, info.job, info.level, info.channel, info.hidden, info.szMapName, info.dwLastPlay);
		break;
	}

	case MESSENGER_SUBHEADER_GC_HIDE_INFO:
	{
		BYTE byState;
		if (iSize < (int)sizeof(BYTE))
			return false;
		if (!Recv(sizeof(byState), &byState))
			return false;
		iSize -= sizeof(BYTE);

		CPythonMessenger::Instance().OnHideInfo(byState);
		break;
	}

	case MESSENGER_SUBHEADER_GC_AFK:
	{
		BYTE byAfk;
		DWORD dwAfkSince;
		BYTE byLength;

		if (iSize < (int)(sizeof(BYTE) + sizeof(DWORD) + sizeof(BYTE)))
			return false;
		if (!Recv(sizeof(byAfk), &byAfk))
			return false;
		if (!Recv(sizeof(dwAfkSince), &dwAfkSince))
			return false;
		if (!Recv(sizeof(byLength), &byLength))
			return false;
		iSize -= sizeof(BYTE) + sizeof(DWORD) + sizeof(BYTE);

		if (byLength > sizeof(char_name) - 1)
			return false;
		if (iSize < (int)byLength)
			return false;
		if (!Recv(byLength, char_name))
			return false;
		iSize -= byLength;

		char_name[byLength] = 0;
		CPythonMessenger::Instance().OnFriendAfk(char_name, byAfk, dwAfkSince);
		break;
	}
#endif

	case MESSENGER_SUBHEADER_GC_MOBILE:
	{
		BYTE byState; // 모바일 번호가 없어졌는지 플래그
		BYTE byLength;
		if (!Recv(sizeof(byState), &byState))
			return false;
		if (!Recv(sizeof(byLength), &byLength))
			return false;
		if (!Recv(byLength, char_name))
			return false;
		char_name[byLength] = 0;
		CPythonMessenger::Instance().SetMobile(char_name, byState);
		break;
	}
#ifdef ENABLE_MESSENGER_BLOCK
		case MESSENGER_SUBHEADER_GC_BLOCK_LIST:
		{
			TPacketGCMessengerBlockListOnline block_on;
			while (iSize)
			{
				if (!Recv(sizeof(TPacketGCMessengerBlockListOffline), &block_on))
					return false;

				if (!Recv(block_on.length, char_name))
					return false;

				char_name[block_on.length] = 0;

				if (block_on.connected & MESSENGER_CONNECTED_STATE_ONLINE)
					CPythonMessenger::Instance().OnBlockLogin(char_name);
				else
					CPythonMessenger::Instance().OnBlockLogout(char_name);

				iSize -= sizeof(TPacketGCMessengerBlockListOffline);
				iSize -= block_on.length;
			}
			break;
		}

		case MESSENGER_SUBHEADER_GC_BLOCK_LOGIN:
		{
			TPacketGCMessengerLogin block_p;
			if (!Recv(sizeof(block_p), &block_p))
				return false;
			if (!Recv(block_p.length, char_name))
				return false;
			char_name[block_p.length] = 0;
			CPythonMessenger::Instance().OnBlockLogin(char_name);
			__RefreshTargetBoardByName(char_name);
			break;
		}

		case MESSENGER_SUBHEADER_GC_BLOCK_LOGOUT:
		{
			TPacketGCMessengerLogout block_logout;
			if (!Recv(sizeof(block_logout), &block_logout))
				return false;
			if (!Recv(block_logout.length, char_name))
				return false;
			char_name[block_logout.length] = 0;
			CPythonMessenger::Instance().OnBlockLogout(char_name);
			break;
		}

		case MESSENGER_SUBHEADER_GC_REMOVE_BLOCK:
		{
			BYTE bLength;
			if (!Recv(sizeof(bLength), &bLength))
				return false;

			if (!Recv(bLength, char_name))
				return false;

			char_name[bLength] = 0;
			CPythonMessenger::Instance().RemoveBlock(char_name);
			__RefreshTargetBoardByName(char_name);
			break;
		}
#endif

	default:
		{
			TraceError("RecvMessenger: unknown subheader %u size=%u remaining=%d", p.subheader, p.size, iSize);
			if (iSize > 0)
			{
				std::vector<char> skip(iSize);
				if (!Recv(iSize, &skip[0]))
					return false;
			}
			break;
		}
	}
	return true;
}

//////////////////////////////////////////////////////////////////////////
// Party

bool CPythonNetworkStream::SendPartyInvitePacket(DWORD dwVID)
{
	TPacketCGPartyInvite kPartyInvitePacket;
	kPartyInvitePacket.header = HEADER_CG_PARTY_INVITE;
	kPartyInvitePacket.vid = dwVID;

	if (!Send(sizeof(kPartyInvitePacket), &kPartyInvitePacket))
	{
		Tracenf("CPythonNetworkStream::SendPartyInvitePacket [%ud] - PACKET SEND ERROR", dwVID);
		return false;
	}

	Tracef(" << SendPartyInvitePacket : %d\n", dwVID);
	return SendSequence();
}

bool CPythonNetworkStream::SendPartyInviteAnswerPacket(DWORD dwLeaderVID, BYTE byAnswer)
{
	TPacketCGPartyInviteAnswer kPartyInviteAnswerPacket;
	kPartyInviteAnswerPacket.header = HEADER_CG_PARTY_INVITE_ANSWER;
	kPartyInviteAnswerPacket.leader_pid = dwLeaderVID;
	kPartyInviteAnswerPacket.accept = byAnswer;

	if (!Send(sizeof(kPartyInviteAnswerPacket), &kPartyInviteAnswerPacket))
	{
		Tracenf("CPythonNetworkStream::SendPartyInviteAnswerPacket [%ud %ud] - PACKET SEND ERROR", dwLeaderVID, byAnswer);
		return false;
	}

	Tracef(" << SendPartyInviteAnswerPacket : %d, %d\n", dwLeaderVID, byAnswer);
	return SendSequence();
}

bool CPythonNetworkStream::SendPartyRemovePacket(DWORD dwPID)
{
	if (m_strPhase != "Game")
		return false;

	TPacketCGPartyRemove kPartyInviteRemove;
	kPartyInviteRemove.header = HEADER_CG_PARTY_REMOVE;
	kPartyInviteRemove.pid = dwPID;

	if (!Send(sizeof(kPartyInviteRemove), &kPartyInviteRemove))
	{
		Tracenf("CPythonNetworkStream::SendPartyRemovePacket [%ud] - PACKET SEND ERROR", dwPID);
		return false;
	}

	Tracef(" << SendPartyRemovePacket : %d\n", dwPID);
	return SendSequence();
}

bool CPythonNetworkStream::SendPartySetStatePacket(DWORD dwVID, BYTE byState, BYTE byFlag)
{
	TPacketCGPartySetState kPartySetState;
	kPartySetState.byHeader = HEADER_CG_PARTY_SET_STATE;
	kPartySetState.dwVID = dwVID;
	kPartySetState.byState = byState;
	kPartySetState.byFlag = byFlag;

	if (!Send(sizeof(kPartySetState), &kPartySetState))
	{
		Tracenf("CPythonNetworkStream::SendPartySetStatePacket(%ud, %ud) - PACKET SEND ERROR", dwVID, byState);
		return false;
	}

	Tracef(" << SendPartySetStatePacket : %d, %d, %d\n", dwVID, byState, byFlag);
	return SendSequence();
}

bool CPythonNetworkStream::SendPartyUseSkillPacket(BYTE bySkillIndex, DWORD dwVID)
{
	TPacketCGPartyUseSkill kPartyUseSkill;
	kPartyUseSkill.byHeader = HEADER_CG_PARTY_USE_SKILL;
	kPartyUseSkill.bySkillIndex = bySkillIndex;
	kPartyUseSkill.dwTargetVID = dwVID;

	if (!Send(sizeof(kPartyUseSkill), &kPartyUseSkill))
	{
		Tracenf("CPythonNetworkStream::SendPartyUseSkillPacket(%ud, %ud) - PACKET SEND ERROR", bySkillIndex, dwVID);
		return false;
	}

	Tracef(" << SendPartyUseSkillPacket : %d, %d\n", bySkillIndex, dwVID);
	return SendSequence();
}

bool CPythonNetworkStream::SendPartyParameterPacket(BYTE byDistributeMode)
{
	TPacketCGPartyParameter kPartyParameter;
	kPartyParameter.bHeader = HEADER_CG_PARTY_PARAMETER;
	kPartyParameter.bDistributeMode = byDistributeMode;

	if (!Send(sizeof(kPartyParameter), &kPartyParameter))
	{
		Tracenf("CPythonNetworkStream::SendPartyParameterPacket(%d) - PACKET SEND ERROR", byDistributeMode);
		return false;
	}

	Tracef(" << SendPartyParameterPacket : %d\n", byDistributeMode);
	return SendSequence();
}

#ifdef ENABLE_SWITCHBOT
bool CPythonNetworkStream::RecvSwitchbotPacket()
{
	TPacketGCSwitchbot pack;
	if (!Recv(sizeof(pack), &pack))
	{
		return false;
	}

	size_t packet_size = int(pack.size) - sizeof(TPacketGCSwitchbot);
	if (pack.subheader == SUBHEADER_GC_SWITCHBOT_UPDATE)
	{
		if (packet_size != sizeof(CPythonSwitchbot::TSwitchbotTable))
		{
			return false;
		}

		CPythonSwitchbot::TSwitchbotTable table;
		if (!Recv(sizeof(table), &table))
		{
			return false;
		}

		CPythonSwitchbot::Instance().Update(table);
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshSwitchbotWindow", Py_BuildValue("()"));
	}
	else if (pack.subheader == SUBHEADER_GC_SWITCHBOT_UPDATE_ITEM)
	{
		if (packet_size != sizeof(TSwitchbotUpdateItem))
		{
			return false;
		}

		TSwitchbotUpdateItem update;
		if (!Recv(sizeof(update), &update))
		{
			return false;
		}

		TItemPos pos(SWITCHBOT, update.slot);
#if defined(ENABLE_SWITCHBOT) && defined(ENABLE_SWITCHBOT_RENEWAL)
		TItemPos posInven(INVENTORY, update.CellInven);
#endif

		IAbstractPlayer& rkPlayer = IAbstractPlayer::GetSingleton();
		rkPlayer.SetItemCount(pos, update.count);

		for (int i = 0; i < ITEM_SOCKET_SLOT_MAX_NUM; ++i)
		{
			rkPlayer.SetItemMetinSocket(pos, i, update.alSockets[i]);

		}

		for (int j = 0; j < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++j)
		{
			rkPlayer.SetItemAttribute(pos, j, update.aAttr[j].bType, update.aAttr[j].sValue);
#if defined(ENABLE_SWITCHBOT) && defined(ENABLE_SWITCHBOT_RENEWAL)
			rkPlayer.SetItemAttribute(posInven, j, update.aAttr[j].bType, update.aAttr[j].sValue);
#endif
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshSwitchbotItem", Py_BuildValue("(i)", update.slot));
		return true;
	}
	else if (pack.subheader == SUBHEADER_GC_SWITCHBOT_SEND_ATTRIBUTE_INFORMATION)
	{
		CPythonSwitchbot::Instance().ClearAttributeMap();

		size_t table_size = sizeof(CPythonSwitchbot::TSwitchbottAttributeTable);
		while (packet_size >= table_size)
		{
			const int test = sizeof(CPythonSwitchbot::TSwitchbottAttributeTable);

			CPythonSwitchbot::TSwitchbottAttributeTable table;
			if (!Recv(table_size, &table))
			{
				return false;
			}

			CPythonSwitchbot::Instance().AddAttributeToMap(table);
			packet_size -= table_size;
		}
	}
	else if (pack.subheader == SUBHEADER_GC_SWITCHBOT_PENDING_DECISION)
	{
		// Switch Modus: strict exact-size read so no stray bytes are left in the
		// socket buffer (this is the desync guard for header:39-style bugs).
		Tracef("SWITCHMODUS CLIENT recv PENDING_DECISION packet_size=%u expected_sizeof=%u\n",
			(unsigned)packet_size, (unsigned)sizeof(TPacketGCSwitchbotPendingDecision));
		if (packet_size != sizeof(TPacketGCSwitchbotPendingDecision))
		{
			TraceError("SWITCHMODUS CLIENT recv SIZE MISMATCH packet_size=%u != sizeof=%u -> dropping (window will NOT show)",
				(unsigned)packet_size, (unsigned)sizeof(TPacketGCSwitchbotPendingDecision));
			return false;
		}

		TPacketGCSwitchbotPendingDecision dec;
		if (!Recv(sizeof(dec), &dec))
		{
			TraceError("SWITCHMODUS CLIENT recv Recv() failed for dec");
			return false;
		}

		Tracef("SWITCHMODUS CLIENT recv OK slot=%d hasPending=%d itemID=%u revision=%u -> SetPendingDecision + PyCall OnSwitchbotPendingDecision\n",
			dec.slot, dec.hasPending, (unsigned)dec.itemID, (unsigned)dec.revision);
		CPythonSwitchbot::Instance().SetPendingDecision(dec);
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnSwitchbotPendingDecision", Py_BuildValue("(i)", dec.slot));
		return true;
	}

	return true;
}

#ifdef NEW_WORD_BOSS_SYSTEM
bool CPythonNetworkStream::RecvWorldBossPacket()
{
	TPacketGCWorldBoss pack;
	if (!Recv(sizeof(pack), &pack))
		return false;

	size_t packet_size = int(pack.size) - sizeof(TPacketGCWorldBoss);

	if (!m_apoPhaseWnd[PHASE_WINDOW_GAME])
	{
		if (packet_size > 0)
		{
			std::vector<char> junk(packet_size);
			if (!Recv(packet_size, junk.data()))
				return false;
		}
		return true;
	}

	if (pack.subheader == SUBHEADER_GC_WORLD_BOSS_INFO)
	{
		if (packet_size != sizeof(TPacketGCWorldBossInfo))
			return false;

		TPacketGCWorldBossInfo p;
		if (!Recv(sizeof(p), &p))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_WorldBossSetInfo",
			Py_BuildValue("(iiiLiiii)", (int)p.boss, p.limit, p.respawn, (PY_LONG_LONG)p.reqDamage, (int)p.nextPurge, (int)p.nextSpawn, p.x, p.y));
		return true;
	}

	if (pack.subheader == SUBHEADER_GC_WORLD_BOSS_REWARD)
	{
		if (packet_size != sizeof(TPacketGCWorldBossReward))
			return false;

		TPacketGCWorldBossReward p;
		if (!Recv(sizeof(p), &p))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_WorldBossSetReward",
			Py_BuildValue("(iiiii)", (int)p.boss, p.minRanking, p.maxRanking, (int)p.vnum, p.count));
		return true;
	}

	if (pack.subheader == SUBHEADER_GC_WORLD_BOSS_RANKING)
	{
		if (packet_size != sizeof(TPacketGCWorldBossRanking))
			return false;

		TPacketGCWorldBossRanking p;
		if (!Recv(sizeof(p), &p))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_WorldBossSetRanking",
			Py_BuildValue("(iisL)", (int)p.boss, p.position, p.name, (PY_LONG_LONG)p.damage));
		return true;
	}

	if (pack.subheader == SUBHEADER_GC_WORLD_BOSS_WIPE_RANKING)
	{
		if (packet_size != sizeof(TPacketGCWorldBossWipeRanking))
			return false;

		TPacketGCWorldBossWipeRanking p;
		if (!Recv(sizeof(p), &p))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_WorldBossWipeRanking", Py_BuildValue("(i)", (int)p.boss));
		return true;
	}

	if (pack.subheader == SUBHEADER_GC_WORLD_BOSS_OPEN)
	{
		if (packet_size != sizeof(TPacketGCWorldBossOpen))
			return false;

		TPacketGCWorldBossOpen p;
		if (!Recv(sizeof(p), &p))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_WorldBossOpenWindow", Py_BuildValue("(i)", (int)p.boss));
		return true;
	}

	return false;
}
#endif

bool CPythonNetworkStream::SendSwitchbotStartPacket(BYTE slot, std::vector<CPythonSwitchbot::TSwitchbotAttributeAlternativeTable> alternatives)
{
	TPacketCGSwitchbot pack;
	pack.header = HEADER_CG_SWITCHBOT;
	pack.subheader = SUBHEADER_CG_SWITCHBOT_START;
	pack.size = sizeof(TPacketCGSwitchbot) + sizeof(CPythonSwitchbot::TSwitchbotAttributeAlternativeTable) * SWITCHBOT_ALTERNATIVE_COUNT;
	pack.slot = slot;

	if (!Send(sizeof(pack), &pack))
	{
		return false;
	}

	for (const auto& it : alternatives)
	{
		if (!Send(sizeof(it), &it))
		{
			return false;
		}
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSwitchbotStopPacket(BYTE slot)
{
	TPacketCGSwitchbot pack;
	pack.header = HEADER_CG_SWITCHBOT;
	pack.subheader = SUBHEADER_CG_SWITCHBOT_STOP;
	pack.size = sizeof(TPacketCGSwitchbot);
	pack.slot = slot;

	if (!Send(sizeof(pack), &pack))
	{
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSwitchbotInstantPacket(BYTE slot, WORD maxChanges)
{
	std::vector<CPythonSwitchbot::TSwitchbotAttributeAlternativeTable> alternatives;
	CPythonSwitchbot::Instance().GetAlternatives(slot, alternatives);

	TPacketCGSwitchbot pack;
	pack.header = HEADER_CG_SWITCHBOT;
	pack.subheader = SUBHEADER_CG_SWITCHBOT_INSTANT;
	pack.size = sizeof(TPacketCGSwitchbot) + sizeof(CPythonSwitchbot::TSwitchbotAttributeAlternativeTable) * SWITCHBOT_ALTERNATIVE_COUNT + sizeof(WORD);
	pack.slot = slot;

	if (!Send(sizeof(pack), &pack))
	{
		return false;
	}

	for (const auto& it : alternatives)
	{
		if (!Send(sizeof(it), &it))
		{
			return false;
		}
	}

	if (!Send(sizeof(maxChanges), &maxChanges))
	{
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSwitchbotSetProtectorPacket(BYTE slot, BYTE enabled)
{
	TPacketCGSwitchbot pack;
	pack.header = HEADER_CG_SWITCHBOT;
	pack.subheader = SUBHEADER_CG_SWITCHBOT_SET_PROTECTOR;
	pack.size = sizeof(TPacketCGSwitchbot) + sizeof(BYTE);
	pack.slot = slot;

	if (!Send(sizeof(pack), &pack))
	{
		return false;
	}

	if (!Send(sizeof(enabled), &enabled))
	{
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSwitchbotSetChangerMaskPacket(BYTE slot, BYTE mask)
{
	TPacketCGSwitchbot pack;
	pack.header = HEADER_CG_SWITCHBOT;
	pack.subheader = SUBHEADER_CG_SWITCHBOT_SET_CHANGER_MASK;
	pack.size = sizeof(TPacketCGSwitchbot) + sizeof(BYTE);
	pack.slot = slot;

	if (!Send(sizeof(pack), &pack))
	{
		return false;
	}

	if (!Send(sizeof(mask), &mask))
	{
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSwitchbotRestoreInitialPacket(BYTE slot)
{
	TPacketCGSwitchbot pack;
	pack.header = HEADER_CG_SWITCHBOT;
	pack.subheader = SUBHEADER_CG_SWITCHBOT_RESTORE_INITIAL;
	pack.size = sizeof(TPacketCGSwitchbot);
	pack.slot = slot;

	if (!Send(sizeof(pack), &pack))
	{
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSwitchbotSetAttrPacket(BYTE slot, BYTE alternative, BYTE attrIdx, BYTE attrType, short attrValue)
{
	TPacketCGSwitchbot pack;
	pack.header = HEADER_CG_SWITCHBOT;
	pack.subheader = SUBHEADER_CG_SWITCHBOT_SET_ATTR;
	pack.size = sizeof(TPacketCGSwitchbot) + sizeof(BYTE) * 2 + sizeof(BYTE) + sizeof(short);
	pack.slot = slot;

	if (!Send(sizeof(pack), &pack))
		return false;

	if (!Send(sizeof(alternative), &alternative))
		return false;

	if (!Send(sizeof(attrIdx), &attrIdx))
		return false;

	if (!Send(sizeof(attrType), &attrType))
		return false;

	if (!Send(sizeof(attrValue), &attrValue))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendSwitchbotCommitDecisionPacket(BYTE slot, DWORD itemID, BYTE choice, DWORD revision)
{
	TPacketCGSwitchbot pack;
	pack.header = HEADER_CG_SWITCHBOT;
	pack.subheader = SUBHEADER_CG_SWITCHBOT_COMMIT_DECISION;
	pack.size = sizeof(TPacketCGSwitchbot) + sizeof(TPacketCGSwitchbotCommitDecision);
	pack.slot = slot;

	if (!Send(sizeof(pack), &pack))
		return false;

	TPacketCGSwitchbotCommitDecision commit;
	commit.itemID = itemID;
	commit.choice = choice;
	commit.revision = revision;

	if (!Send(sizeof(commit), &commit))
		return false;

	return SendSequence();
}
#endif

bool CPythonNetworkStream::RecvPartyInvite()
{
	TPacketGCPartyInvite kPartyInvitePacket;
	if (!Recv(sizeof(kPartyInvitePacket), &kPartyInvitePacket))
		return false;

	CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetInstancePtr(kPartyInvitePacket.leader_pid);
	if (!pInstance)
	{
		TraceError(" CPythonNetworkStream::RecvPartyInvite - Failed to find leader instance [%d]\n", kPartyInvitePacket.leader_pid);
		return true;
	}

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RecvPartyInviteQuestion", Py_BuildValue("(is)", kPartyInvitePacket.leader_pid, pInstance->GetNameString()));
	Tracef(" >> RecvPartyInvite : %d, %s\n", kPartyInvitePacket.leader_pid, pInstance->GetNameString());

	return true;
}

bool CPythonNetworkStream::RecvPartyAdd()
{
	TPacketGCPartyAdd kPartyAddPacket;
	if (!Recv(sizeof(kPartyAddPacket), &kPartyAddPacket))
		return false;

#ifdef ENABLE_GET_PARTY_LEVEL
	CPythonPlayer::Instance().AppendPartyMember(kPartyAddPacket.pid, kPartyAddPacket.name, kPartyAddPacket.dwLevel);
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AddPartyMember", Py_BuildValue("(isi)", kPartyAddPacket.pid, kPartyAddPacket.name, kPartyAddPacket.dwLevel));
#else
	CPythonPlayer::Instance().AppendPartyMember(kPartyAddPacket.pid, kPartyAddPacket.name);
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AddPartyMember", Py_BuildValue("(is)", kPartyAddPacket.pid, kPartyAddPacket.name));
#endif
	Tracef(" >> RecvPartyAdd : %d, %s\n", kPartyAddPacket.pid, kPartyAddPacket.name);

	return true;
}

bool CPythonNetworkStream::RecvPartyUpdate()
{
	TPacketGCPartyUpdate kPartyUpdatePacket;
	if (!Recv(sizeof(kPartyUpdatePacket), &kPartyUpdatePacket))
		return false;

	CPythonPlayer::TPartyMemberInfo * pPartyMemberInfo;
	if (!CPythonPlayer::Instance().GetPartyMemberPtr(kPartyUpdatePacket.pid, &pPartyMemberInfo))
		return true;

	BYTE byOldState = pPartyMemberInfo->byState;

#ifdef ENABLE_GET_PARTY_LEVEL
	CPythonPlayer::Instance().UpdatePartyMemberInfo(kPartyUpdatePacket.pid, kPartyUpdatePacket.state, kPartyUpdatePacket.percent_hp, kPartyUpdatePacket.dwLevel);
#else
	CPythonPlayer::Instance().UpdatePartyMemberInfo(kPartyUpdatePacket.pid, kPartyUpdatePacket.state, kPartyUpdatePacket.percent_hp);
#endif

	for (int i = 0; i < PARTY_AFFECT_SLOT_MAX_NUM; ++i)
	{
		CPythonPlayer::Instance().UpdatePartyMemberAffect(kPartyUpdatePacket.pid, static_cast<BYTE>(i), kPartyUpdatePacket.affects[i]);
	}

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "UpdatePartyMemberInfo", Py_BuildValue("(i)", kPartyUpdatePacket.pid));

	DWORD dwVID;
	if (CPythonPlayer::Instance().PartyMemberPIDToVID(kPartyUpdatePacket.pid, &dwVID))
	if (byOldState != kPartyUpdatePacket.state)
	{
		__RefreshTargetBoardByVID(dwVID);
	}

// 	Tracef(" >> RecvPartyUpdate : %d, %d, %d\n", kPartyUpdatePacket.pid, kPartyUpdatePacket.state, kPartyUpdatePacket.percent_hp);

	return true;
}

bool CPythonNetworkStream::RecvPartyRemove()
{
	TPacketGCPartyRemove kPartyRemovePacket;
	if (!Recv(sizeof(kPartyRemovePacket), &kPartyRemovePacket))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RemovePartyMember", Py_BuildValue("(i)", kPartyRemovePacket.pid));
	Tracef(" >> RecvPartyRemove : %d\n", kPartyRemovePacket.pid);

	return true;
}

bool CPythonNetworkStream::RecvPartyLink()
{
	TPacketGCPartyLink kPartyLinkPacket;
	if (!Recv(sizeof(kPartyLinkPacket), &kPartyLinkPacket))
		return false;

	CPythonPlayer::Instance().LinkPartyMember(kPartyLinkPacket.pid, kPartyLinkPacket.vid);
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "LinkPartyMember", Py_BuildValue("(ii)", kPartyLinkPacket.pid, kPartyLinkPacket.vid));
	Tracef(" >> RecvPartyLink : %d, %d\n", kPartyLinkPacket.pid, kPartyLinkPacket.vid);

	return true;
}

bool CPythonNetworkStream::RecvPartyUnlink()
{
	TPacketGCPartyUnlink kPartyUnlinkPacket;
	if (!Recv(sizeof(kPartyUnlinkPacket), &kPartyUnlinkPacket))
		return false;

	CPythonPlayer::Instance().UnlinkPartyMember(kPartyUnlinkPacket.pid);

	if (CPythonPlayer::Instance().IsMainCharacterIndex(kPartyUnlinkPacket.vid))
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "UnlinkAllPartyMember", Py_BuildValue("()"));
	}
	else
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "UnlinkPartyMember", Py_BuildValue("(i)", kPartyUnlinkPacket.pid));
	}

	Tracef(" >> RecvPartyUnlink : %d, %d\n", kPartyUnlinkPacket.pid, kPartyUnlinkPacket.vid);

	return true;
}

bool CPythonNetworkStream::RecvPartyParameter()
{
	TPacketGCPartyParameter kPartyParameterPacket;
	if (!Recv(sizeof(kPartyParameterPacket), &kPartyParameterPacket))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ChangePartyParameter", Py_BuildValue("(i)", kPartyParameterPacket.bDistributeMode));
	Tracef(" >> RecvPartyParameter : %d\n", kPartyParameterPacket.bDistributeMode);

	return true;
}

// Party
//////////////////////////////////////////////////////////////////////////


//////////////////////////////////////////////////////////////////////////
// Guild

bool CPythonNetworkStream::SendGuildAddMemberPacket(DWORD dwVID)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_ADD_MEMBER;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;
	if (!Send(sizeof(dwVID), &dwVID))
		return false;

#ifdef _DEBUG
	Tracef(" SendGuildAddMemberPacket\n", dwVID);
#endif
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildRemoveMemberPacket(DWORD dwPID)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_REMOVE_MEMBER;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;
	if (!Send(sizeof(dwPID), &dwPID))
		return false;

	Tracef(" SendGuildRemoveMemberPacket %d\n", dwPID);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildChangeGradeNamePacket(BYTE byGradeNumber, const char* c_szName)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_CHANGE_GRADE_NAME;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;
	if (!Send(sizeof(byGradeNumber), &byGradeNumber))
		return false;

	char szName[GUILD_GRADE_NAME_MAX_LEN + 1];
	strncpy(szName, c_szName, GUILD_GRADE_NAME_MAX_LEN);
	szName[GUILD_GRADE_NAME_MAX_LEN] = '\0';

	if (!Send(sizeof(szName), &szName))
		return false;

	Tracef(" SendGuildChangeGradeNamePacket %d, %s\n", byGradeNumber, c_szName);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildChangeGradeAuthorityPacket(BYTE byGradeNumber, BYTE byAuthority)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_CHANGE_GRADE_AUTHORITY;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;
	if (!Send(sizeof(byGradeNumber), &byGradeNumber))
		return false;
	if (!Send(sizeof(byAuthority), &byAuthority))
		return false;

	Tracef(" SendGuildChangeGradeAuthorityPacket %d, %d\n", byGradeNumber, byAuthority);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildOfferPacket(DWORD dwExperience)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_OFFER;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;
	if (!Send(sizeof(dwExperience), &dwExperience))
		return false;

#ifdef _DEBUG
	Tracef(" SendGuildOfferPacket %d\n", dwExperience);
#endif

	return SendSequence();
}

bool CPythonNetworkStream::SendGuildPostCommentPacket(const char* c_szMessage)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_POST_COMMENT;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	BYTE bySize = BYTE(strlen(c_szMessage)) + 1;
	if (!Send(sizeof(bySize), &bySize))
		return false;
	if (!Send(bySize, c_szMessage))
		return false;

#ifdef _DEBUG
	Tracef(" SendGuildPostCommentPacket %d, %s\n", bySize, c_szMessage);
#endif
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildDeleteCommentPacket(DWORD dwIndex)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_DELETE_COMMENT;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	if (!Send(sizeof(dwIndex), &dwIndex))
		return false;

	Tracef(" SendGuildDeleteCommentPacket %d\n", dwIndex);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildRefreshCommentsPacket(DWORD dwHighestIndex)
{
	static DWORD s_LastTime = timeGetTime() - 1001;

	if (timeGetTime() - s_LastTime < 1000)
		return true;
	s_LastTime = timeGetTime();

	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_REFRESH_COMMENT;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

#ifdef _DEBUG
	Tracef(" SendGuildRefreshCommentPacket %d\n", dwHighestIndex);
#endif
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildChangeMemberGradePacket(DWORD dwPID, BYTE byGrade)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_CHANGE_MEMBER_GRADE;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	if (!Send(sizeof(dwPID), &dwPID))
		return false;
	if (!Send(sizeof(byGrade), &byGrade))
		return false;

	Tracef(" SendGuildChangeMemberGradePacket %d, %d\n", dwPID, byGrade);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildUseSkillPacket(DWORD dwSkillID, DWORD dwTargetVID)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_USE_SKILL;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	if (!Send(sizeof(dwSkillID), &dwSkillID))
		return false;
	if (!Send(sizeof(dwTargetVID), &dwTargetVID))
		return false;

	Tracef(" SendGuildUseSkillPacket %d, %d\n", dwSkillID, dwTargetVID);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildChangeMemberGeneralPacket(DWORD dwPID, BYTE byFlag)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_CHANGE_MEMBER_GENERAL;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	if (!Send(sizeof(dwPID), &dwPID))
		return false;
	if (!Send(sizeof(byFlag), &byFlag))
		return false;

	Tracef(" SendGuildChangeMemberGeneralFlagPacket %d, %d\n", dwPID, byFlag);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildInviteAnswerPacket(DWORD dwGuildID, BYTE byAnswer)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_GUILD_INVITE_ANSWER;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	if (!Send(sizeof(dwGuildID), &dwGuildID))
		return false;
	if (!Send(sizeof(byAnswer), &byAnswer))
		return false;

	Tracef(" SendGuildInviteAnswerPacket %d, %d\n", dwGuildID, byAnswer);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildChargeGSPPacket(DWORD dwMoney)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_CHARGE_GSP;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	if (!Send(sizeof(dwMoney), &dwMoney))
		return false;

	Tracef(" SendGuildChargeGSPPacket %d\n", dwMoney);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildDepositMoneyPacket(DWORD dwMoney)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_DEPOSIT_MONEY;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;
	if (!Send(sizeof(dwMoney), &dwMoney))
		return false;

	Tracef(" SendGuildDepositMoneyPacket %d\n", dwMoney);
	return SendSequence();
}

bool CPythonNetworkStream::SendGuildWithdrawMoneyPacket(DWORD dwMoney)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_WITHDRAW_MONEY;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;
	if (!Send(sizeof(dwMoney), &dwMoney))
		return false;

	Tracef(" SendGuildWithdrawMoneyPacket %d\n", dwMoney);
	return SendSequence();
}

#ifdef __GUILD_NAMECOLOR_SYSTEM__
bool CPythonNetworkStream::SendGuildSetNameColorPacket(BYTE bStatus, const BYTE* bColorsText, const BYTE* bColorsOutline)
{
	TPacketCGGuildSetNameColor kPacket;
	kPacket.byHeader = HEADER_CG_GUILD;
	kPacket.bySubHeader = GUILD_SUBHEADER_CG_SET_GUILD_NAMECOLOR;
	kPacket.bStatus = bStatus;
	
	if (bColorsText)
		memcpy(kPacket.bColorsText, bColorsText, sizeof(kPacket.bColorsText));
	
	if (bColorsOutline)
		memcpy(kPacket.bColorsOutline, bColorsOutline, sizeof(kPacket.bColorsOutline));
	
	if (!Send(sizeof(kPacket), &kPacket))
		return false;

	Tracef(" SendGuildSetNameColorPacket Status=%d\n", bStatus);
	return SendSequence();
}
#endif

#ifdef ENABLE_GUILD_HISTORY
bool CPythonNetworkStream::SendGuildRefreshHistoryPacket()
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_REFRESH_HISTORY;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

#ifdef _DEBUG
	Tracef(" SendGuildRefreshHistoryPacket\n");
#endif
	return SendSequence();
}
#endif

#ifdef ENABLE_GUILD_BUILDING
bool CPythonNetworkStream::SendGuildRefreshBuildingListPacket()
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_REFRESH_BUILDING_LIST;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

#ifdef _DEBUG
	Tracef(" SendGuildRefreshBuildingListPacket\n");
#endif
	return SendSequence();
}
#endif

#ifdef ENABLE_GUILD_PASSIVE_SYSTEM
bool CPythonNetworkStream::SendGuildDelivery(BYTE bySlot, long long llValue)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_PASSIVE_DELIVERY;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	TPacketCGGuildPassiveDelivery deliveryPacket;
	deliveryPacket.slot = bySlot;
	deliveryPacket.value = llValue;
	if (!Send(sizeof(deliveryPacket), &deliveryPacket))
		return false;

#ifdef _DEBUG
	Tracef(" SendGuildDelivery slot=%d value=%lld\n", bySlot, llValue);
#endif
	return SendSequence();
}

#	ifdef ENABLE_GUILD_PASSIVE_TRANSFER_ITEM
bool CPythonNetworkStream::SendGuildPassiveTransferAnswer(BYTE bAnswer, WORD wCell, BYTE bAction, const char* szTargetGuildName)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_PASSIVE_TRANSFER_ANSWER;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	TPacketCGGuildPassiveTransferAnswer answerPacket;
	memset(&answerPacket, 0, sizeof(answerPacket));
	answerPacket.answer = bAnswer;
	answerPacket.cell = wCell;
	answerPacket.action = bAction;
	if (szTargetGuildName)
	{
		strncpy(answerPacket.szTargetGuildName, szTargetGuildName, sizeof(answerPacket.szTargetGuildName) - 1);
		answerPacket.szTargetGuildName[sizeof(answerPacket.szTargetGuildName) - 1] = '\0';
	}
	if (!Send(sizeof(answerPacket), &answerPacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendGuildPassiveTransferOfferAnswer(BYTE bAnswer, DWORD dwItemID)
{
	TPacketCGGuild GuildPacket;
	GuildPacket.byHeader = HEADER_CG_GUILD;
	GuildPacket.bySubHeader = GUILD_SUBHEADER_CG_PASSIVE_TRANSFER_OFFER_ANSWER;
	if (!Send(sizeof(GuildPacket), &GuildPacket))
		return false;

	TPacketCGGuildPassiveTransferOfferAnswer answerPacket;
	memset(&answerPacket, 0, sizeof(answerPacket));
	answerPacket.answer = bAnswer;
	answerPacket.itemID = dwItemID;
	if (!Send(sizeof(answerPacket), &answerPacket))
		return false;

	return SendSequence();
}
#	endif
#endif

bool CPythonNetworkStream::RecvGuild()
{
	TPacketGCGuild GuildPacket;
	if (!Recv(sizeof(GuildPacket), &GuildPacket))
		return false;

	switch (GuildPacket.subheader)
	{
	case GUILD_SUBHEADER_GC_LOGIN:
	{
		DWORD dwPID;
		if (!Recv(sizeof(DWORD), &dwPID))
			return false;

		// Messenger
		CPythonGuild::TGuildMemberData* pGuildMemberData;
		if (CPythonGuild::Instance().GetMemberDataPtrByPID(dwPID, &pGuildMemberData))
			if (0 != pGuildMemberData->strName.compare(CPythonPlayer::Instance().GetName()))
				CPythonMessenger::Instance().LoginGuildMember(pGuildMemberData->strName.c_str());

		//Tracef(" <Login> %d\n", dwPID);
		break;
	}
	case GUILD_SUBHEADER_GC_LOGOUT:
	{
		DWORD dwPID;
		if (!Recv(sizeof(DWORD), &dwPID))
			return false;

		// Messenger
		CPythonGuild::TGuildMemberData* pGuildMemberData;
		if (CPythonGuild::Instance().GetMemberDataPtrByPID(dwPID, &pGuildMemberData))
			if (0 != pGuildMemberData->strName.compare(CPythonPlayer::Instance().GetName()))
				CPythonMessenger::Instance().LogoutGuildMember(pGuildMemberData->strName.c_str());

		//Tracef(" <Logout> %d\n", dwPID);
		break;
	}
	case GUILD_SUBHEADER_GC_REMOVE:
	{
		DWORD dwPID;
		if (!Recv(sizeof(dwPID), &dwPID))
			return false;

		// Main Player 일 경우 DeleteGuild
		if (CPythonGuild::Instance().IsMainPlayer(dwPID))
		{
			CPythonGuild::Instance().Destroy();
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "DeleteGuild", Py_BuildValue("()"));
			CPythonMessenger::Instance().RemoveAllGuildMember();
			__SetGuildID(0);
			__RefreshMessengerWindow();
			__RefreshTargetBoard();
			__RefreshCharacterWindow();
		}
		else
		{
			// Get Member Name
			std::string strMemberName = "";
			CPythonGuild::TGuildMemberData* pData;
			if (CPythonGuild::Instance().GetMemberDataPtrByPID(dwPID, &pData))
			{
				strMemberName = pData->strName;
				CPythonMessenger::Instance().RemoveGuildMember(pData->strName.c_str());
			}

			CPythonGuild::Instance().RemoveMember(dwPID);

			// Refresh
			__RefreshTargetBoardByName(strMemberName.c_str());
			__RefreshGuildWindowMemberPage();
		}

		Tracef(" <Remove> %d\n", dwPID);
		break;
	}
	case GUILD_SUBHEADER_GC_LIST:
	{
		int iPacketSize = int(GuildPacket.size) - sizeof(GuildPacket);

		for (; iPacketSize > 0;)
		{
			TPacketGCGuildSubMember memberPacket;
			if (!Recv(sizeof(memberPacket), &memberPacket))
				return false;

			char szName[CHARACTER_NAME_MAX_LEN + 1] = "";
			if (memberPacket.byNameFlag)
			{
				if (!Recv(sizeof(szName), &szName))
					return false;

				iPacketSize -= CHARACTER_NAME_MAX_LEN + 1;
			}
			else
			{
				CPythonGuild::TGuildMemberData* pMemberData;
				if (CPythonGuild::Instance().GetMemberDataPtrByPID(memberPacket.pid, &pMemberData))
				{
					strncpy(szName, pMemberData->strName.c_str(), CHARACTER_NAME_MAX_LEN);
				}
			}

			//Tracef(" <List> %d : %s, %d (%d, %d, %d)\n", memberPacket.pid, szName, memberPacket.byGrade, memberPacket.byJob, memberPacket.byLevel, memberPacket.dwOffer);

			CPythonGuild::SGuildMemberData GuildMemberData;
			GuildMemberData.dwPID = memberPacket.pid;
			GuildMemberData.byGrade = memberPacket.byGrade;
			GuildMemberData.strName = szName;
			GuildMemberData.byJob = memberPacket.byJob;
			GuildMemberData.byLevel = memberPacket.byLevel;
			GuildMemberData.dwOffer = memberPacket.dwOffer;
			GuildMemberData.byGeneralFlag = memberPacket.byIsGeneral;
#ifdef ENABLE_GUILD_MEMBER_LAST_PLAY
			{
				DWORD dwLastPlay = 0;
				if (!Recv(sizeof(dwLastPlay), &dwLastPlay))
					return false;

				GuildMemberData.dwLastPlay = dwLastPlay;
				iPacketSize -= sizeof(dwLastPlay);
			}
#endif
			CPythonGuild::Instance().RegisterMember(GuildMemberData);

			// Messenger
			if (strcmp(szName, CPythonPlayer::Instance().GetName()))
				CPythonMessenger::Instance().AppendGuildMember(szName);

			__RefreshTargetBoardByName(szName);

			iPacketSize -= sizeof(memberPacket);
		}

		if (iPacketSize > 0)
		{
			std::vector<BYTE> junk(iPacketSize);
			if (!Recv(iPacketSize, junk.data()))
				return false;
		}

		__RefreshGuildWindowInfoPage();
		__RefreshGuildWindowMemberPage();
		__RefreshMessengerWindow();
		__RefreshCharacterWindow();
		break;
	}
	case GUILD_SUBHEADER_GC_GRADE:
	{
		BYTE byCount;
		if (!Recv(sizeof(byCount), &byCount))
			return false;

		for (BYTE i = 0; i < byCount; ++i)
		{
			BYTE byIndex;
			if (!Recv(sizeof(byIndex), &byIndex))
				return false;
			TPacketGCGuildSubGrade GradePacket;
			if (!Recv(sizeof(GradePacket), &GradePacket))
				return false;

			auto data = CPythonGuild::SGuildGradeData(GradePacket.auth_flag, GradePacket.grade_name);
			CPythonGuild::Instance().SetGradeData(byIndex, data);
			//Tracef(" <Grade> [%d/%d] : %s, %d\n", byIndex, byCount, GradePacket.grade_name, GradePacket.auth_flag);
		}
		__RefreshGuildWindowGradePage();
		__RefreshGuildWindowMemberPageGradeComboBox();
		break;
	}
	case GUILD_SUBHEADER_GC_GRADE_NAME:
	{
		BYTE byGradeNumber;
		if (!Recv(sizeof(byGradeNumber), &byGradeNumber))
			return false;

		char szGradeName[GUILD_GRADE_NAME_MAX_LEN + 1] = "";
		if (!Recv(sizeof(szGradeName), &szGradeName))
			return false;

		CPythonGuild::Instance().SetGradeName(byGradeNumber, szGradeName);
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildGrade", Py_BuildValue("()"));

		Tracef(" <Change Grade Name> %d, %s\n", byGradeNumber, szGradeName);
		__RefreshGuildWindowGradePage();
		__RefreshGuildWindowMemberPageGradeComboBox();
		break;
	}
	case GUILD_SUBHEADER_GC_GRADE_AUTH:
	{
		BYTE byGradeNumber;
		if (!Recv(sizeof(byGradeNumber), &byGradeNumber))
			return false;
		BYTE byAuthorityFlag;
		if (!Recv(sizeof(byAuthorityFlag), &byAuthorityFlag))
			return false;

		CPythonGuild::Instance().SetGradeAuthority(byGradeNumber, byAuthorityFlag);
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildGrade", Py_BuildValue("()"));

		Tracef(" <Change Grade Authority> %d, %d\n", byGradeNumber, byAuthorityFlag);
		__RefreshGuildWindowGradePage();
		break;
	}
	case GUILD_SUBHEADER_GC_INFO:
	{
		TPacketGCGuildInfo GuildInfo;
		if (!Recv(sizeof(GuildInfo), &GuildInfo))
			return false;

		CPythonGuild::Instance().EnableGuild();
		CPythonGuild::TGuildInfo& rGuildInfo = CPythonGuild::Instance().GetGuildInfoRef();
		strncpy(rGuildInfo.szGuildName, GuildInfo.name, GUILD_NAME_MAX_LEN);
		rGuildInfo.szGuildName[GUILD_NAME_MAX_LEN] = '\0';

		rGuildInfo.dwGuildID = GuildInfo.guild_id;
		rGuildInfo.dwMasterPID = GuildInfo.master_pid;
		rGuildInfo.dwGuildLevel = GuildInfo.level;
		rGuildInfo.dwCurrentExperience = GuildInfo.exp;
		rGuildInfo.dwCurrentMemberCount = GuildInfo.member_count;
		rGuildInfo.dwMaxMemberCount = GuildInfo.max_member_count;
		rGuildInfo.dwGuildMoney = GuildInfo.gold;
		rGuildInfo.bHasLand = GuildInfo.hasLand;

		//Tracef(" <Info> %s, %d, %d : %d\n", GuildInfo.name, GuildInfo.master_pid, GuildInfo.level, rGuildInfo.bHasLand);
		__RefreshGuildWindowInfoPage();
		break;
	}
	case GUILD_SUBHEADER_GC_COMMENTS:
	{
		BYTE byCount;
		if (!Recv(sizeof(byCount), &byCount))
			return false;

		CPythonGuild::Instance().ClearComment();
		//Tracef(" >>> Comments Count : %d\n", byCount);

		for (BYTE i = 0; i < byCount; ++i)
		{
			DWORD dwCommentID;
			if (!Recv(sizeof(dwCommentID), &dwCommentID))
				return false;

			char szName[CHARACTER_NAME_MAX_LEN + 1] = "";
			if (!Recv(sizeof(szName), &szName))
				return false;

			char szComment[GULID_COMMENT_MAX_LEN + 1] = "";
			if (!Recv(sizeof(szComment), &szComment))
				return false;

			//Tracef(" [Comment-%d] : %s, %s\n", dwCommentID, szName, szComment);
			CPythonGuild::Instance().RegisterComment(dwCommentID, szName, szComment);
		}

		__RefreshGuildWindowBoardPage();
		break;
	}
	case GUILD_SUBHEADER_GC_CHANGE_EXP:
	{
		BYTE byLevel;
		if (!Recv(sizeof(byLevel), &byLevel))
			return false;
		DWORD dwEXP;
		if (!Recv(sizeof(dwEXP), &dwEXP))
			return false;
		CPythonGuild::Instance().SetGuildEXP(byLevel, dwEXP);
		Tracef(" <ChangeEXP> %d, %d\n", byLevel, dwEXP);
		__RefreshGuildWindowInfoPage();
		break;
	}
	case GUILD_SUBHEADER_GC_CHANGE_MEMBER_GRADE:
	{
		DWORD dwPID;
		if (!Recv(sizeof(dwPID), &dwPID))
			return false;
		BYTE byGrade;
		if (!Recv(sizeof(byGrade), &byGrade))
			return false;
		CPythonGuild::Instance().ChangeGuildMemberGrade(dwPID, byGrade);
		Tracef(" <ChangeMemberGrade> %d, %d\n", dwPID, byGrade);
		__RefreshGuildWindowMemberPage();
		break;
	}
	case GUILD_SUBHEADER_GC_SKILL_INFO:
	{
		CPythonGuild::TGuildSkillData& rSkillData = CPythonGuild::Instance().GetGuildSkillDataRef();
		if (!Recv(sizeof(rSkillData.bySkillPoint), &rSkillData.bySkillPoint))
			return false;
		if (!Recv(sizeof(rSkillData.bySkillLevel), rSkillData.bySkillLevel))
			return false;
#ifdef ENABLE_NEW_GUILD_SKILLS
			if (!Recv(sizeof(rSkillData.abySpecialSkill), rSkillData.abySpecialSkill))
				return false;
#endif
		if (!Recv(sizeof(rSkillData.wGuildPoint), &rSkillData.wGuildPoint))
			return false;
		if (!Recv(sizeof(rSkillData.wMaxGuildPoint), &rSkillData.wMaxGuildPoint))
			return false;

		Tracef(" <SkillInfo> %d / %d, %d\n", rSkillData.bySkillPoint, rSkillData.wGuildPoint, rSkillData.wMaxGuildPoint);
		__RefreshGuildWindowSkillPage();
		break;
	}
	case GUILD_SUBHEADER_GC_CHANGE_MEMBER_GENERAL:
	{
		DWORD dwPID;
		if (!Recv(sizeof(dwPID), &dwPID))
			return false;
		BYTE byFlag;
		if (!Recv(sizeof(byFlag), &byFlag))
			return false;

		CPythonGuild::Instance().ChangeGuildMemberGeneralFlag(dwPID, byFlag);
		Tracef(" <ChangeMemberGeneralFlag> %d, %d\n", dwPID, byFlag);
		__RefreshGuildWindowMemberPage();
		break;
	}
	case GUILD_SUBHEADER_GC_GUILD_INVITE:
	{
		DWORD dwGuildID;
		if (!Recv(sizeof(dwGuildID), &dwGuildID))
			return false;
		char szGuildName[GUILD_NAME_MAX_LEN + 1];
		if (!Recv(GUILD_NAME_MAX_LEN, &szGuildName))
			return false;

		szGuildName[GUILD_NAME_MAX_LEN] = 0;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RecvGuildInviteQuestion", Py_BuildValue("(is)", dwGuildID, szGuildName));
		Tracef(" <Guild Invite> %d, %s\n", dwGuildID, szGuildName);
		break;
	}
	case GUILD_SUBHEADER_GC_WAR:
	{
		TPacketGCGuildWar kGuildWar;
		if (!Recv(sizeof(kGuildWar), &kGuildWar))
			return false;

		switch (kGuildWar.bWarState)
		{
		case GUILD_WAR_SEND_DECLARE:
			Tracef(" >> GUILD_SUBHEADER_GC_WAR : GUILD_WAR_SEND_DECLARE\n");
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
				"BINARY_GuildWar_OnSendDeclare",
				Py_BuildValue("(i)", kGuildWar.dwGuildOpp)
			);
			break;
		case GUILD_WAR_RECV_DECLARE:
			Tracef(" >> GUILD_SUBHEADER_GC_WAR : GUILD_WAR_RECV_DECLARE\n");

#ifdef ADVANCED_GUILD_WAR
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
				"BINARY_GuildWar_OnRecvDeclare",
				Py_BuildValue("(iiiiiii)", kGuildWar.dwGuildOpp, kGuildWar.bType, kGuildWar.bScor, kGuildWar.bNivelMinim, kGuildWar.bMaxJucatori, kGuildWar.bBlocheazaMount, kGuildWar.bBlocheazaBuff)
			);
#else
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
				"BINARY_GuildWar_OnRecvDeclare",
				Py_BuildValue("(ii)", kGuildWar.dwGuildOpp, kGuildWar.bType)
			);
#endif
			break;
		case GUILD_WAR_ON_WAR:
			Tracef(" >> GUILD_SUBHEADER_GC_WAR : GUILD_WAR_ON_WAR : %d, %d\n", kGuildWar.dwGuildSelf, kGuildWar.dwGuildOpp);
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
				"BINARY_GuildWar_OnStart",
				Py_BuildValue("(ii)", kGuildWar.dwGuildSelf, kGuildWar.dwGuildOpp)
			);
			CPythonGuild::Instance().StartGuildWar(kGuildWar.dwGuildOpp);
			break;
		case GUILD_WAR_END:
			Tracef(" >> GUILD_SUBHEADER_GC_WAR : GUILD_WAR_END\n");
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
				"BINARY_GuildWar_OnEnd",
				Py_BuildValue("(ii)", kGuildWar.dwGuildSelf, kGuildWar.dwGuildOpp)
			);
			CPythonGuild::Instance().EndGuildWar(kGuildWar.dwGuildOpp);
			break;
		}
		break;
	}
	case GUILD_SUBHEADER_GC_GUILD_NAME:
	{
		DWORD dwID;
		char szGuildName[GUILD_NAME_MAX_LEN + 1];

		int iPacketSize = int(GuildPacket.size) - sizeof(GuildPacket);

		int nItemSize = sizeof(dwID) + GUILD_NAME_MAX_LEN;

		assert(iPacketSize % nItemSize == 0 && "GUILD_SUBHEADER_GC_GUILD_NAME");

		for (; iPacketSize > 0;)
		{
			if (!Recv(sizeof(dwID), &dwID))
				return false;

			if (!Recv(GUILD_NAME_MAX_LEN, &szGuildName))
				return false;

			szGuildName[GUILD_NAME_MAX_LEN] = 0;

			//Tracef(" >> GulidName [%d : %s]\n", dwID, szGuildName);
			CPythonGuild::Instance().RegisterGuildName(dwID, szGuildName);
			iPacketSize -= nItemSize;
		}
		break;
	}
	case GUILD_SUBHEADER_GC_GUILD_WAR_LIST:
	{
		DWORD dwSrcGuildID;
		DWORD dwDstGuildID;

		int iPacketSize = int(GuildPacket.size) - sizeof(GuildPacket);
		int nItemSize = sizeof(dwSrcGuildID) + sizeof(dwDstGuildID);

		assert(iPacketSize % nItemSize == 0 && "GUILD_SUBHEADER_GC_GUILD_WAR_LIST");

		for (; iPacketSize > 0;)
		{
			if (!Recv(sizeof(dwSrcGuildID), &dwSrcGuildID))
				return false;

			if (!Recv(sizeof(dwDstGuildID), &dwDstGuildID))
				return false;

			Tracef(" >> GulidWarList [%d vs %d]\n", dwSrcGuildID, dwDstGuildID);
			CInstanceBase::InsertGVGKey(dwSrcGuildID, dwDstGuildID);
			CPythonCharacterManager::Instance().ChangeGVG(dwSrcGuildID, dwDstGuildID);
			iPacketSize -= nItemSize;
		}
		break;
	}
	case GUILD_SUBHEADER_GC_GUILD_WAR_END_LIST:
	{
		DWORD dwSrcGuildID;
		DWORD dwDstGuildID;

		int iPacketSize = int(GuildPacket.size) - sizeof(GuildPacket);
		int nItemSize = sizeof(dwSrcGuildID) + sizeof(dwDstGuildID);

		assert(iPacketSize % nItemSize == 0 && "GUILD_SUBHEADER_GC_GUILD_WAR_END_LIST");

		for (; iPacketSize > 0;)
		{

			if (!Recv(sizeof(dwSrcGuildID), &dwSrcGuildID))
				return false;

			if (!Recv(sizeof(dwDstGuildID), &dwDstGuildID))
				return false;

			Tracef(" >> GulidWarEndList [%d vs %d]\n", dwSrcGuildID, dwDstGuildID);
			CInstanceBase::RemoveGVGKey(dwSrcGuildID, dwDstGuildID);
			CPythonCharacterManager::Instance().ChangeGVG(dwSrcGuildID, dwDstGuildID);
			iPacketSize -= nItemSize;
		}
		break;
	}
	case GUILD_SUBHEADER_GC_WAR_POINT:
	{
		TPacketGuildWarPoint GuildWarPoint;
		if (!Recv(sizeof(GuildWarPoint), &GuildWarPoint))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
			"BINARY_GuildWar_OnRecvPoint",
			Py_BuildValue("(iii)", GuildWarPoint.dwGainGuildID, GuildWarPoint.dwOpponentGuildID, GuildWarPoint.lPoint)
		);
		break;
	}
	case GUILD_SUBHEADER_GC_MONEY_CHANGE:
	{
		DWORD dwMoney;
		if (!Recv(sizeof(dwMoney), &dwMoney))
			return false;

		CPythonGuild::Instance().SetGuildMoney(dwMoney);

		__RefreshGuildWindowInfoPage();
		Tracef(" >> Guild Money Change : %d\n", dwMoney);
		break;
	}
#ifdef __GUILD_NAMECOLOR_SYSTEM__
	case GUILD_SUBHEADER_GC_GUILD_NAMECOLOR:
	{
		TPacketGCGuildNameColor kPacket;
		if (!Recv(sizeof(kPacket), &kPacket))
			return false;
		CPythonGuild::Instance().SetGuildNameColor(kPacket.dwGuildID, kPacket.bStatus, kPacket.bColorsText, kPacket.bColorsOutline);
		CPythonTextTail::Instance().UpdateGuildNameColor(kPacket.dwGuildID);
		break;
	}
#endif
#ifdef ENABLE_GUILD_HISTORY
	case GUILD_SUBHEADER_GC_HISTORY:
	{
		int iPacketSize = int(GuildPacket.size) - sizeof(GuildPacket);
		CPythonGuild::Instance().ClearGuildHistory();

		while (iPacketSize >= int(sizeof(TPacketGCGuildHistoryEntry)))
		{
			TPacketGCGuildHistoryEntry historyEntry;
			if (!Recv(sizeof(historyEntry), &historyEntry))
				return false;

			CPythonGuild::Instance().RegisterGuildHistory(
				historyEntry.type,
				historyEntry.name,
				historyEntry.content,
				historyEntry.time);

			iPacketSize -= sizeof(historyEntry);
		}

		if (iPacketSize > 0)
		{
			std::vector<BYTE> junk(iPacketSize);
			if (!Recv(iPacketSize, junk.data()))
				return false;
		}

		__RefreshGuildWindowBoardPage();
		break;
	}
#endif
#ifdef ENABLE_GUILD_BUILDING
	case GUILD_SUBHEADER_GC_BUILDING_LIST:
	{
		BYTE bCount = 0;
		if (!Recv(sizeof(bCount), &bCount))
			return false;

		CPythonGuild::Instance().ClearLandBuildingList();

		for (BYTE i = 0; i < bCount; ++i)
		{
			TPacketGCGuildBuildingEntry entry;
			if (!Recv(sizeof(entry), &entry))
				return false;

			CPythonGuild::Instance().RegisterLandBuilding(entry.dwVID, entry.dwVnum);
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildBaseInfoPageFromServer", Py_BuildValue("()"));
		break;
	}
#endif
#ifdef ENABLE_GUILD_PASSIVE_SYSTEM
	case GUILD_SUBHEADER_GC_PASSIVE_INFO:
	{
		TPacketGCGuildPassiveInfo passivePacket;
		if (!Recv(sizeof(passivePacket), &passivePacket))
			return false;

		CPythonGuild::TGuildPassiveInfo passiveInfo;
		passiveInfo.bySkillLevel = passivePacket.skillLevel;
		passiveInfo.dwExpireTime = passivePacket.expireTime;
		memcpy(passiveInfo.adwTaskProgress, passivePacket.taskProgress, sizeof(passiveInfo.adwTaskProgress));
		memcpy(passiveInfo.adwTaskDelivery, passivePacket.taskDelivery, sizeof(passiveInfo.adwTaskDelivery));
		memcpy(passiveInfo.adwRefillDelivery, passivePacket.refillDelivery, sizeof(passiveInfo.adwRefillDelivery));
		passiveInfo.llDeliveryYang = passivePacket.deliveryYang;
		CPythonGuild::Instance().SetGuildPassiveInfo(passiveInfo);

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshGuildPassiveInfoPage", Py_BuildValue("()"));
		break;
	}
#	ifdef ENABLE_GUILD_PASSIVE_TRANSFER_ITEM
	case GUILD_SUBHEADER_GC_PASSIVE_TRANSFER_QUESTION:
	{
		TPacketGCGuildPassiveTransferQuestion questionPacket;
		if (!Recv(sizeof(questionPacket), &questionPacket))
			return false;

		PyCallClassMemberFunc(
			m_apoPhaseWnd[PHASE_WINDOW_GAME],
			"OpenGuildPassiveTransferQuestion",
			Py_BuildValue("(iis)", questionPacket.action, questionPacket.cell, questionPacket.sourceGuildName));
		break;
	}
	case GUILD_SUBHEADER_GC_PASSIVE_TRANSFER_OFFER:
	{
		TPacketGCGuildPassiveTransferOffer offerPacket;
		if (!Recv(sizeof(offerPacket), &offerPacket))
			return false;

		PyCallClassMemberFunc(
			m_apoPhaseWnd[PHASE_WINDOW_GAME],
			"OpenGuildPassiveTransferOffer",
			Py_BuildValue("(iss)", offerPacket.itemID, offerPacket.sourceGuildName, offerPacket.requesterName));
		break;
	}
#	endif
#endif
	default:
	{
		const int iRemain = int(GuildPacket.size) - int(sizeof(GuildPacket));
		if (iRemain > 0)
		{
			std::vector<BYTE> junk(iRemain);
			if (!Recv(iRemain, junk.data()))
				return false;
		}
		TraceError("RecvGuild: unknown subheader %u size=%u", GuildPacket.subheader, GuildPacket.size);
		break;
	}
	}

	return true;
}

// Guild
//////////////////////////////////////////////////////////////////////////


/////////////////////////////////////////////////////////////////////////
// Fishing

bool CPythonNetworkStream::SendFishingPacket(int iRotation)
{
	TPacketCGFishing Packet;
	Packet.header = HEADER_CG_FISHING;
	Packet.dir = iRotation / 5;
	Packet.bFishingGame = true;
	Packet.fishing_key = 0;

	if (!Send(sizeof(Packet), &Packet))
		return false;

	return SendSequence();
}
#if defined(ENABLE_FISHING_GAME)
bool CPythonNetworkStream::SendFishingGamePacket(BYTE bSubHeader, BYTE bGoals, uint32_t fishing_key)
{
	CPythonPlayer& rkPlayer = CPythonPlayer::Instance();
	if (!rkPlayer.GetFishingGameWindowOpen())
		return false;

	TPacketCGFishingGame Packet;
	Packet.bHeader = HEADER_CG_FISHING_GAME;
	Packet.bSubHeader = bSubHeader;
	Packet.bGoals = bGoals;
	Packet.fishing_key = fishing_key;

	if (!Send(sizeof(Packet), &Packet))
		return false;

	return SendSequence();
}
#endif

bool CPythonNetworkStream::SendGiveItemPacket(DWORD dwTargetVID, TItemPos ItemPos, int iItemCount)
{
	TPacketCGGiveItem GiveItemPacket;
	GiveItemPacket.byHeader = HEADER_CG_GIVE_ITEM;
	GiveItemPacket.dwTargetVID = dwTargetVID;
	GiveItemPacket.ItemPos = ItemPos;
	GiveItemPacket.byItemCount = iItemCount;

	if (!Send(sizeof(GiveItemPacket), &GiveItemPacket))
		return false;

	return SendSequence();
}
#if defined(WJ_COMBAT_ZONE)
bool CPythonNetworkStream::__RecvCombatZoneRankingPacket()
{
	TPacketGCCombatZoneRankingData p;
	if (!Recv(sizeof(TPacketGCCombatZoneRankingData), &p))
	{
		Tracen("Recv PacketGCCombatZoneRankingData Error");
		return false;
	}

	CPythonCombatZone::instance()->Initialize(p);
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CombatZone_Manager", Py_BuildValue("(s)", "RegisterRank"));
	return true;
}

bool CPythonNetworkStream::SendCombatZoneRequestActionPacket(int iAction, int iValue)
{
	TPacketCGCombatZoneRequestAction p;
	p.header = HEADER_CG_COMBAT_ZONE_REQUEST_ACTION;
	p.action = iAction;
	p.value = iValue;

	if (!Send(sizeof(p), &p))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::__RecvCombatZonePacket()
{
	TPacketGCSendCombatZone p;

	if (!Recv(sizeof(TPacketGCSendCombatZone), &p))
	{
		Tracen("Recv CombatZone Packet Error");
		return false;
	}

	switch (p.sub_header)
	{
		/*
		case COMBAT_ZONE_SUB_HEADER_ADD_LEAVING_TARGET:
			CPythonBackground::Instance().CreateCombatZoneTargetsLeaving(p.m_pInfoData[0], p.m_pInfoData[1]);
			break;

		case COMBAT_ZONE_SUB_HEADER_REMOVE_LEAVING_TARGET:
			CPythonBackground::Instance().DeleteCombatZoneTargetsLeaving(0);
			break;
		*/

	case COMBAT_ZONE_SUB_HEADER_BONUS: {
		DWORD dwBonusType = p.m_pInfoData[0];
		DWORD dwBonusValue = p.m_pInfoData[1];
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CombatZone_Manager", Py_BuildValue("(sii)", "Bonus", dwBonusType, dwBonusValue));
	}
									 break;

	case COMBAT_ZONE_SUB_HEADER_TIME:
	{
		DWORD dwTime = p.m_pInfoData[0];
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CombatZone_Manager", Py_BuildValue("(si)", "Time", dwTime));

	}
	break;

	case COMBAT_ZONE_SUB_HEADER_BONUS_CLEAR:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CombatZone_Manager", Py_BuildValue("(s)", "BonusClear"));
		break;

	case COMBAT_ZONE_SUB_HEADER_MP:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CombatZone_Manager", Py_BuildValue("(s)", "StartMp"));
		break;

	case COMBAT_ZONE_SUB_HEADER_FLASH_ON_MINIMAP:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CombatZone_Manager", Py_BuildValue("(s)", "StartFlashing"));
		break;


	case COMBAT_ZONE_SUB_HEADER_OPEN_RANKING:
	{
		DWORD dwPoints = p.m_pInfoData[0];
		DWORD dwTimeRemaining = p.m_pInfoData[1];
		DWORD dwCurMobsKills = p.m_pInfoData[2];
		DWORD dwMaxMobsKills = p.m_pInfoData[3];

		CPythonCombatZone::instance()->SendDataDays(p.m_pDataDays, p.m_pDataDaysCheck, p.isRunning);
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CombatZone_Manager", Py_BuildValue("(siiii)", "OpenWindow", dwPoints, dwTimeRemaining, dwCurMobsKills, dwMaxMobsKills));
	}
	break;

	case COMBAT_ZONE_SUB_HEADER_REFRESH_SHOP:
	{
		DWORD dwPoints = p.m_pInfoData[0];
		DWORD dwCurLimit = p.m_pInfoData[1];
		DWORD dwMaxLimit = p.m_pInfoData[2];
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CombatZone_Manager", Py_BuildValue("(siii)", "RefreshShop", dwPoints, dwCurLimit, dwMaxLimit));
	}
	break;
	default:
		return false;
	}
	return true;
}
#endif
bool CPythonNetworkStream::RecvFishing()
{
	TPacketGCFishing FishingPacket;
	if (!Recv(sizeof(FishingPacket), &FishingPacket))
		return false;

#if defined(ENABLE_FISHING_GAME)
	CPythonPlayer& rkPlayer = CPythonPlayer::Instance();
#endif

	CInstanceBase * pFishingInstance = NULL;
	if (FISHING_SUBHEADER_GC_FISH != FishingPacket.subheader)
	{
		pFishingInstance = CPythonCharacterManager::Instance().GetInstancePtr(FishingPacket.info);
		if (!pFishingInstance)
			return true;
	}

	switch (FishingPacket.subheader)
	{
		case FISHING_SUBHEADER_GC_START:
#if defined(ENABLE_FISHING_GAME)
			if (FishingPacket.bFishingGame)
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnFishingGameStart", Py_BuildValue("(ii)", FishingPacket.bFishingGame, FishingPacket.fishing_key));
				rkPlayer.SetFishingGameWindowOpen(true);
			}
#endif
			break;
		case FISHING_SUBHEADER_GC_STOP:
			{
#if defined(ENABLE_FISHING_GAME)
				if (FishingPacket.bFishingGame)
				{
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnFishingStopGame", Py_BuildValue("()"));
					rkPlayer.SetFishingGameWindowOpen(false);
				}
#endif
			}
			break;
		case FISHING_SUBHEADER_GC_REACT:
			if (pFishingInstance->IsFishing())
			{
				pFishingInstance->SetFishEmoticon(); // Fish Emoticon
				pFishingInstance->ReactFishing();
			}
			break;
		case FISHING_SUBHEADER_GC_SUCCESS:
#if defined(ENABLE_FISHING_GAME)
			if (FishingPacket.bFishingGame)
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnFishingStopGame", Py_BuildValue("()"));
				rkPlayer.SetFishingGameWindowOpen(false);
			}
#endif
			break;
		case FISHING_SUBHEADER_GC_FAIL:
#if defined(ENABLE_FISHING_GAME)
			if (FishingPacket.bFishingGame)
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnFishingStopGame", Py_BuildValue("()"));
				rkPlayer.SetFishingGameWindowOpen(false);
			}
#endif

			if (pFishingInstance == CPythonCharacterManager::Instance().GetMainInstancePtr())
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnFishingFailure", Py_BuildValue("()"));
			}
			break;
		case FISHING_SUBHEADER_GC_FISH:
		{
			DWORD dwFishID = FishingPacket.info;

			if (0 == FishingPacket.info)
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnFishingNotifyUnknown", Py_BuildValue("()"));
				return true;
			}

			CItemData * pItemData;
			if (!CItemManager::Instance().GetItemDataPointer(dwFishID, &pItemData))
				return true;

			CInstanceBase * pMainInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
			if (!pMainInstance)
				return true;

			if (pMainInstance->IsFishing())
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnFishingNotify", Py_BuildValue("(is)", CItemData::ITEM_TYPE_FISH == pItemData->GetType(), pItemData->GetName()));
			}
			else
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OnFishingSuccess", Py_BuildValue("(is)", CItemData::ITEM_TYPE_FISH == pItemData->GetType(), pItemData->GetName()));
			}
			break;
		}
		case FISHING_SUBHEADER_GC_START_ANIM:
			if (pFishingInstance)
				pFishingInstance->StartFishing(float(FishingPacket.dir) * 5.0f);
			break;
		case FISHING_SUBHEADER_GC_START_ANIM_END:
			if (pFishingInstance && pFishingInstance->IsFishing())
				pFishingInstance->StopFishing();
			break;
		case FISHING_SUBHEADER_GC_SUCCESS_ANIM:
			if (pFishingInstance)
				pFishingInstance->CatchSuccess();
			break;
		case FISHING_SUBHEADER_GC_FAIL_ANIM:
			if (pFishingInstance)
				pFishingInstance->CatchFail();
	}

	return true;
}
// Fishing
/////////////////////////////////////////////////////////////////////////

/////////////////////////////////////////////////////////////////////////
// Dungeon
bool CPythonNetworkStream::RecvDungeon()
{
	TPacketGCDungeon DungeonPacket;
	if (!Recv(sizeof(DungeonPacket), &DungeonPacket))
		return false;

	switch (DungeonPacket.subheader)
	{
	case DUNGEON_SUBHEADER_GC_TIME_ATTACK_START:
	{
		break;
	}
	case DUNGEON_SUBHEADER_GC_DESTINATION_POSITION:
	{
		unsigned long ulx, uly;
		if (!Recv(sizeof(ulx), &ulx))
			return false;
		if (!Recv(sizeof(uly), &uly))
			return false;

		CPythonPlayer::Instance().SetDungeonDestinationPosition(ulx, uly);
		break;
	}
	}

	return true;
}
// Dungeon
/////////////////////////////////////////////////////////////////////////

bool CPythonNetworkStream::RecvTimePacket()
{
	TPacketGCTime TimePacket;
	if (!Recv(sizeof(TimePacket), &TimePacket))
		return false;

	IAbstractApplication& rkApp = IAbstractApplication::GetSingleton();
	rkApp.SetServerTime(TimePacket.time);

	return true;
}

bool CPythonNetworkStream::RecvWalkModePacket()
{
	TPacketGCWalkMode WalkModePacket;
	if (!Recv(sizeof(WalkModePacket), &WalkModePacket))
		return false;

	CInstanceBase* pInstance = CPythonCharacterManager::Instance().GetInstancePtr(WalkModePacket.vid);
	if (pInstance)
	{
		if (WALKMODE_RUN == WalkModePacket.mode)
		{
			pInstance->SetRunMode();
		}
		else
		{
			pInstance->SetWalkMode();
		}
	}

	return true;
}

#ifdef ENABLE_GAME_STATISTICS
#include "PythonGameStatistics.h"

bool CPythonNetworkStream::SendGameStatisticsRequest(WORD wRankingID)
{
	TPacketCGGameStatisticsRequest pack;
	pack.bHeader = HEADER_CG_GAME_STATISTICS;
	pack.wRankingID = wRankingID;
	if (!Send(sizeof(pack), &pack))
		return false;
	return true;
}

bool CPythonNetworkStream::RecvGameStatistics()
{
	TPacketGCGameStatistics pack;
	if (!Recv(sizeof(pack), &pack))
		return false;

	CPythonGameStatistics::Instance().OnRecvRanking(pack);
	return true;
}

bool CPythonNetworkStream::SendGameStatisticsPersonalRequest()
{
	TPacketCGGameStatisticsPersonalRequest pack;
	pack.bHeader = HEADER_CG_GAME_STATISTICS_PERSONAL;
	if (!Send(sizeof(pack), &pack))
		return false;
	return true;
}

bool CPythonNetworkStream::RecvGameStatisticsPersonal()
{
	TPacketGCGameStatisticsPersonal pack;
	if (!Recv(sizeof(pack), &pack))
		return false;

	CPythonGameStatistics::Instance().OnRecvPersonalStatistics(pack);
	return true;
}

PyObject* CPythonNetworkStream::GetGamePhaseWindow()
{
	return m_apoPhaseWnd[PHASE_WINDOW_GAME];
}
#endif

#ifdef ENABLE_STACK_ATTR
#include "PythonItemStackAttr.h"

bool CPythonNetworkStream::RecvStackAttrItem()
{
	TPacketGCStackAttrItem packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	if (packet.bSubHeader != STACK_ATTR_GC_SUBHEADER_ITEM)
		return true;

	if (packet.dwItemVnum == 0)
	{
		CPythonItemStackAttr::Instance().Clear();
		return true;
	}

	TStackAttrItem itemData;
	memset(&itemData, 0, sizeof(itemData));
	itemData.dwItemVnum = packet.dwItemVnum;

	for (int i = 0; i < 3; ++i)
	{
		itemData.bMissionType[i] = packet.bMissionType[i];
		itemData.dwFilterVnum[i] = packet.dwFilterVnum[i];
		itemData.bApplyType[i] = packet.bApplyType[i];
		itemData.iProgressStep[i] = packet.iProgressStep[i];
		itemData.iMaxProgress[i] = packet.iMaxProgress[i];
		itemData.iMaxBonus[i] = packet.iMaxBonus[i];
	}

	CPythonItemStackAttr::Instance().LoadItem(itemData);
	return true;
}
#endif

#ifdef ENABLE_FISH_EVENT
bool CPythonNetworkStream::SendUseFishBox(BYTE bWindow, WORD wCell, BYTE bPlayCount)
{
	TPacketCGFishEventUseBox packet;
	packet.bHeader = HEADER_CG_FISH_EVENT_SEND;
	packet.bSubheader = FISH_EVENT_SUBHEADER_BOX_USE;
	packet.bWindow = bWindow;
	packet.wCell = wCell;
	packet.bPlayCount = bPlayCount;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendAddFishBox(BYTE shapePos)
{
	TPacketCGFishEventAddShape packet;
	packet.bHeader = HEADER_CG_FISH_EVENT_SEND;
	packet.bSubheader = FISH_EVENT_SUBHEADER_SHAPE_ADD;
	packet.bShapePos = shapePos;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendMiniGameFishStart()
{
	return true;
}

bool CPythonNetworkStream::SendMiniGameFishChangePlayCount(int playCount)
{
	TPacketCGFishEventChangePlayCount packet;
	packet.bHeader = HEADER_CG_FISH_EVENT_SEND;
	packet.bSubheader = FISH_EVENT_SUBHEADER_CHANGE_PLAY_COUNT;
	packet.bPlayCount = (BYTE) playCount;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendFishEventReset()
{
	TPacketCGFishEvent packet;
	packet.bHeader = HEADER_CG_FISH_EVENT_SEND;
	packet.bSubheader = FISH_EVENT_SUBHEADER_RESET;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvFishEventInfo()
{
	TPacketGCFishEventInfo packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	switch (packet.bSubheader)
	{
	case FISH_EVENT_SUBHEADER_GC_ENABLE:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameFishEvent", Py_BuildValue("(i)", packet.dwSecondArg));
		break;

	case FISH_EVENT_SUBHEADER_BOX_USE:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameFishUse", Py_BuildValue("(ii)", packet.dwFirstArg, packet.dwSecondArg));
		break;

	case FISH_EVENT_SUBHEADER_SHAPE_ADD:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameFishAdd", Py_BuildValue("(ii)", packet.dwFirstArg, packet.dwSecondArg));
		break;

	case FISH_EVENT_SUBHEADER_GC_REWARD:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameFishReward", Py_BuildValue("(i)", packet.dwFirstArg));
		break;

	case FISH_EVENT_SUBHEADER_GC_RESET:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameFishReset", Py_BuildValue("()"));
		break;

	case FISH_EVENT_SUBHEADER_GC_CLEAR_GRID:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameFishClearGrid", Py_BuildValue("()"));
		break;

	case FISH_EVENT_SUBHEADER_CHANGE_PLAY_COUNT:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameFishChangePlayCount", Py_BuildValue("(i)", packet.dwFirstArg));
		break;

	default:
		TraceError("RecvFishEventInfo: unknown subheader %d", packet.bSubheader);
		break;
	}

	return true;
}
#endif

#ifdef ENABLE_MINIGAME_BNW
bool CPythonNetworkStream::SendMinigameBnwStart()
{
	TPacketCGMinigameBnw packet;
	packet.header = HEADER_CG_MINIGAME_BNW;
	packet.subheader = MINIGAME_BNW_SUBHEADER_CG_START;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendMinigameBnwCardSelected(BYTE bCard)
{
	TPacketCGMinigameBnw packet;
	packet.header = HEADER_CG_MINIGAME_BNW;
	packet.subheader = MINIGAME_BNW_SUBHEADER_CG_SELECTED_CARD;

	if (!Send(sizeof(packet), &packet))
		return false;

	if (!Send(sizeof(BYTE), &bCard))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendMinigameBnwFinished()
{
	TPacketCGMinigameBnw packet;
	packet.header = HEADER_CG_MINIGAME_BNW;
	packet.subheader = MINIGAME_BNW_SUBHEADER_CG_FINISHED;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendMinigameBnwAbandon()
{
	TPacketCGMinigameBnw packet;
	packet.header = HEADER_CG_MINIGAME_BNW;
	packet.subheader = MINIGAME_BNW_SUBHEADER_CG_ABANDON;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvMinigameBnw()
{
	TPacketGCMinigameBnw p;
	if (!Recv(sizeof(p), &p))
		return false;

	switch (p.subheader)
	{
		case MINIGAME_BNW_SUBHEADER_GC_START:
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_MinigameBnwStart", Py_BuildValue("()"));
			break;

		case MINIGAME_BNW_SUBHEADER_GC_DRAW_RESULT:
		{
			TPacketGCMinigameBnwDrawResult result;
			if (!Recv(sizeof(result), &result))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_MinigameBnwDrawResult",
				Py_BuildValue("(iii)", result.result, result.playerPoints, result.enemyPoints));
			break;
		}

		default:
			TraceError("RecvMinigameBnw: unknown subheader %d", p.subheader);
			break;
	}

	return true;
}
#endif

#ifdef ENABLE_RANKING
bool CPythonNetworkStream::RecvRankingTable()
{
	TPacketGCRankingTable p;
	if (!Recv(sizeof(p), &p))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RankingClearData", Py_BuildValue("()"));
	for (int i = 0; i < MAX_RANKING_LIST; i++) {
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RankingAddRank", Py_BuildValue("(iiisi)", p.list[i].iPosition, p.list[i].iLevel, p.list[i].iPoints, p.list[i].szName, p.list[i].iRealPosition));
	}

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RankingRefresh", Py_BuildValue("()"));
	return true;
}
#endif

bool CPythonNetworkStream::RecvChangeSkillGroupPacket()
{
	TPacketGCChangeSkillGroup ChangeSkillGroup;
	if (!Recv(sizeof(ChangeSkillGroup), &ChangeSkillGroup))
		return false;

	m_dwMainActorSkillGroup = ChangeSkillGroup.skill_group;

	CPythonPlayer::Instance().NEW_ClearSkillData();
	__RefreshCharacterWindow();
	return true;
}
#ifdef TOURNAMENT_PVP_SYSTEM
bool CPythonNetworkStream::RecvTournamentAdd()
{
	TPacketGCTournamentAdd dwPacket;
	if (!Recv(sizeof(dwPacket), &dwPacket))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_Tournament_OnRecvData", Py_BuildValue("(iiiiii)", dwPacket.dwTimeRemained, dwPacket.membersOnline_A, dwPacket.membersOnline_B, dwPacket.membersDead_A, dwPacket.membersDead_B, dwPacket.memberLives));
	return true;
}
#endif
void CPythonNetworkStream::__TEST_SetSkillGroupFake(int iIndex)
{
	m_dwMainActorSkillGroup = DWORD(iIndex);

	CPythonPlayer::Instance().NEW_ClearSkillData();
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshCharacter", Py_BuildValue("()"));
}

#ifdef ENABLE_MULTILANGUAGE_SYSTEM
bool CPythonNetworkStream::RequestFlag(const char* szName)
{
	TPacketCGRequestFlag kRequestFlagPacket;
	kRequestFlagPacket.header = HEADER_CG_REQUEST_FLAG;
	strncpy(kRequestFlagPacket.name, szName, sizeof(kRequestFlagPacket.name));

	if (!Send(sizeof(kRequestFlagPacket), &kRequestFlagPacket))
		return false;

	return SendSequence();
}

void CPythonNetworkStream::SetVisualLanguage(BYTE bIndex)
{
	m_bVisualLanguage = bIndex;
	m_bHasVisualLanguage = TRUE;
}

BYTE CPythonNetworkStream::GetVisualLanguage() const
{
	return m_bVisualLanguage;
}

bool CPythonNetworkStream::HasVisualLanguage() const
{
	return m_bHasVisualLanguage ? true : false;
}
#endif

bool CPythonNetworkStream::SendRefinePacket(WORD wPos, BYTE byType, BYTE bySpecialStorage
#ifdef ENABLE_PITTY_REFINE
, bool bUseSealOfGod
#endif
)
{
	TPacketCGRefine p;
	p.header = HEADER_CG_REFINE;
	p.pos = wPos;
	p.type = byType;
	p.special_storage = bySpecialStorage;
#ifdef ENABLE_PITTY_REFINE
	p.seal_of_god = bUseSealOfGod;
#endif

	if (!Send(sizeof(p), &p))
	{
		Tracef(">> SendRefinePacket: cannot be sended.\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSelectItemPacket(DWORD dwItemPos)
{
	TPacketCGScriptSelectItem kScriptSelectItem;
	kScriptSelectItem.header = HEADER_CG_SCRIPT_SELECT_ITEM;
	kScriptSelectItem.selection = dwItemPos;

	if (!Send(sizeof(kScriptSelectItem), &kScriptSelectItem))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvRefineInformationPacket()
{
	TPacketGCRefineInformation p;
	if (!Recv(sizeof(p), &p))
	{
		Tracef("RecvRefineInformationPacket -> cannot recv: TPacketGCRefineInformation.\n");
		return false;
	}

	auto& rkRefineTable = p.refine_table;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
							"OpenRefineDialog",
							Py_BuildValue("(iiiiii)",
							p.pos,
							p.refine_table.result_vnum,
							rkRefineTable.cost,
							rkRefineTable.prob,
							p.refine_table.special_storage,
							p.type)
	);

	for (int i = 0; i < rkRefineTable.material_count; ++i)
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AppendMaterialToRefineDialog", Py_BuildValue("(ii)", rkRefineTable.materials[i].vnum, rkRefineTable.materials[i].count));
	}

#ifdef _DEBUG
	Tracef(" >> RecvRefineInformationPacket(pos=%d, result_vnum=%d, cost=%d, prob=%d, type=%d)\n",
		p.pos,
		p.refine_table.result_vnum,
		rkRefineTable.cost,
		rkRefineTable.prob,
		p.type);
#endif

	return true;
}

#ifdef M2_USE_NPC_POSITION_PACKET
bool CPythonNetworkStream::RecvNPCList()
{
	TPacketGCNPCPosition kNPCPosition;
	if (!Recv(sizeof(kNPCPosition), &kNPCPosition))
		return false;

	const int payloadSize = static_cast<int>(kNPCPosition.size) - static_cast<int>(sizeof(kNPCPosition));
	const int expectedPayload = static_cast<int>(kNPCPosition.count) * static_cast<int>(sizeof(TNPCPosition));

	if (payloadSize < 0 || expectedPayload != payloadSize)
	{
		TraceError("RecvNPCList: size/count mismatch size=%u count=%u", kNPCPosition.size, kNPCPosition.count);

		if (payloadSize > 0)
		{
			std::vector<BYTE> junk(payloadSize);
			if (!Recv(payloadSize, junk.data()))
				return false;
		}

		return true;
	}

#if defined(USE_MARK_ATLAS_BINARY) && defined(ENABLE_DUNGEON_BOSS_ICON_IN_MAP)
	// Keep static boss.txt marks; server packet updates timer/state per position.
#else
	CPythonMiniMap::Instance().ClearAtlasMarkInfo();
#endif

	std::vector<TNPCPosition> vecNPCPosition(kNPCPosition.count);
	for (int i = 0; i < kNPCPosition.count; ++i)
	{
		if (!Recv(sizeof(TNPCPosition), &vecNPCPosition[i]))
			return false;
	}

	std::sort(vecNPCPosition.begin(), vecNPCPosition.end(),
		[](const TNPCPosition& left, const TNPCPosition& right)
		{
			return left.regenTime < right.regenTime;
		});

#ifdef ENABLE_ATLAS_BOSS_DEBUG
	{
		int iDeadCount = 0;
		for (int i = 0; i < kNPCPosition.count; ++i)
			if (vecNPCPosition[i].regenTime > 0)
				++iDeadCount;
		TraceError("[ATLAS_BOSS] RecvNPCList count=%u dead=%d", kNPCPosition.count, iDeadCount);
	}
#endif

	for (int i = 0; i < kNPCPosition.count; ++i)
	{
		const TNPCPosition& NPCPosition = vecNPCPosition[i];

		const char* c_szName;
		CPythonNonPlayer& rkNonPlayer = CPythonNonPlayer::Instance();
		rkNonPlayer.GetName(NPCPosition.mobVnum, &c_szName);

		CPythonMiniMap::Instance().RegisterAtlasMark(NPCPosition.bType, NPCPosition.mobVnum, c_szName, NPCPosition.x, NPCPosition.y, NPCPosition.regenInterval, NPCPosition.regenTime);
	}

	return true;
}
#endif

bool CPythonNetworkStream::__SendCRCReportPacket()
{
	/*
	DWORD dwProcessCRC = 0;
	DWORD dwFileCRC = 0;
	CFilename exeFileName;
	//LPCVOID c_pvBaseAddress = NULL;

	GetExeCRC(dwProcessCRC, dwFileCRC);

	CFilename strRootPackFileName = CEterPackManager::Instance().GetRootPacketFileName();
	strRootPackFileName.ChangeDosPath();

	TPacketCGCRCReport kReportPacket;

	kReportPacket.header = HEADER_CG_CRC_REPORT;
	kReportPacket.byPackMode = CEterPackManager::Instance().GetSearchMode();
	kReportPacket.dwBinaryCRC32 = dwFileCRC;
	kReportPacket.dwProcessCRC32 = dwProcessCRC;
	kReportPacket.dwRootPackCRC32 = GetFileCRC32(strRootPackFileName.c_str());

	if (!Send(sizeof(kReportPacket), &kReportPacket))
		Tracef("SendClientReportPacket Error");

	return SendSequence();
	*/
	return true;
}

bool CPythonNetworkStream::SendClientVersionPacket()
{
	std::string filename;

	GetExcutedFileName(filename);

	filename = CFileNameHelper::NoPath(filename);
	CFileNameHelper::ChangeDosPath(filename);

	if (LocaleService_IsEUROPE() && false == LocaleService_IsYMIR())
	{
		TPacketCGClientVersion2 kVersionPacket;
		kVersionPacket.header = HEADER_CG_CLIENT_VERSION2;
		strncpy(kVersionPacket.filename, filename.c_str(), sizeof(kVersionPacket.filename) - 1);
		strncpy(kVersionPacket.timestamp, "1215955205", sizeof(kVersionPacket.timestamp) - 1); // # python time.time 앞자리
		//strncpy(kVersionPacket.timestamp, __TIMESTAMP__, sizeof(kVersionPacket.timestamp)-1); // old_string_ver
		//strncpy(kVersionPacket.timestamp, "1218055205", sizeof(kVersionPacket.timestamp)-1); // new_future
		//strncpy(kVersionPacket.timestamp, "1214055205", sizeof(kVersionPacket.timestamp)-1); // old_past

		if (!Send(sizeof(kVersionPacket), &kVersionPacket))
			Tracef("SendClientReportPacket Error");
	}
	else
	{
		TPacketCGClientVersion kVersionPacket;
		kVersionPacket.header = HEADER_CG_CLIENT_VERSION;
		strncpy(kVersionPacket.filename, filename.c_str(), sizeof(kVersionPacket.filename) - 1);
		strncpy(kVersionPacket.timestamp, __TIMESTAMP__, sizeof(kVersionPacket.timestamp) - 1);

		if (!Send(sizeof(kVersionPacket), &kVersionPacket))
			Tracef("SendClientReportPacket Error");
	}
	return SendSequence();
}

bool CPythonNetworkStream::RecvAffectAddPacket()
{
	TPacketGCAffectAdd p;
	if (!Recv(sizeof(TPacketGCAffectAdd), &p))
	{
		TraceError("Cannot recv: TPacketGCAffectAdd.");
		return false;
	}

	TPacketAffectElement& rkElement = p.elem;
	if (rkElement.dwType == 810 || rkElement.dwType == 811)
	{
		// TraceError("[P149150_DBG][BIN] RecvAffectAdd type=%u applyOn=%d value=%ld duration=%ld flag2=%u", rkElement.dwType, rkElement.bApplyOn, rkElement.lApplyValue, rkElement.lDuration, rkElement.dwFlag2);
		// PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_DebugP149150", Py_BuildValue("(s)",
		// 	(rkElement.dwType == 810)
		// 		? "[P149150_DBG][BIN] ADD affect 810 from server"
		// 		: "[P149150_DBG][BIN] ADD affect 811 from server"));
	}
	if (rkElement.bApplyOn == POINT_ENERGY)
	{
		CPythonPlayer::instance().SetStatus(POINT_ENERGY_END_TIME, CPythonApplication::Instance().GetServerTimeStamp() + rkElement.lDuration);
		__RefreshStatus();
	}

#if defined(__BL_BATTLE_ROYALE__)
	if (rkElement.dwType == CInstanceBase::NEW_AFFECT_BATTLE_ROYALE_FIELD_DAMAGE)
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OpenElectricFieldOnScreenImage", Py_BuildValue("(b)", true));
	}
#endif

	CPythonPlayer::Instance().AddAffect(rkElement.dwType, rkElement);
	// Always send dwFlag2 to Python for skill stat display feature
	// Commented debug - uncomment to enable
	// if (rkElement.dwType == 94 || rkElement.dwType == 95 || rkElement.dwType == 96)
	// {
	//	TraceError("CLIENT_RECV_AFFECT: Type=%u, ApplyOn=%d, Value=%ld, dwFlag=%u, dwFlag2=%u", 
	//		rkElement.dwType, rkElement.bApplyOn, rkElement.lApplyValue, rkElement.dwFlag, rkElement.dwFlag2);
	// }
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_NEW_AddAffect", Py_BuildValue("(iiiii)", rkElement.dwType, rkElement.bApplyOn, rkElement.lApplyValue, rkElement.lDuration, rkElement.dwFlag2));
	__RefreshAffectWindow();
	return true;
}

bool CPythonNetworkStream::RecvAffectRemovePacket()
{
	TPacketGCAffectRemove p;
	if (!Recv(sizeof(p), &p))
	{
		return false;
	}

	if (p.dwType == 810 || p.dwType == 811)
	{
		// TraceError("[P149150_DBG][BIN] RecvAffectRemove type=%u applyOn=%d", p.dwType, p.bApplyOn);
		// PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_DebugP149150", Py_BuildValue("(s)",
		// 	(p.dwType == 810)
		// 		? "[P149150_DBG][BIN] REMOVE affect 810 from server"
		// 		: "[P149150_DBG][BIN] REMOVE affect 811 from server"));
	}

#if defined(__BL_BATTLE_ROYALE__)
	if (p.dwType == CInstanceBase::NEW_AFFECT_BATTLE_ROYALE_FIELD_DAMAGE)
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OpenElectricFieldOnScreenImage", Py_BuildValue("(b)", false));
	}
#endif

	CPythonPlayer::Instance().RemoveAffect(p.dwType, p.bApplyOn);
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_NEW_RemoveAffect", Py_BuildValue("(ii)", p.dwType, p.bApplyOn));
	__RefreshAffectWindow();
	return true;
}

bool CPythonNetworkStream::RecvChannelPacket()
{
	TPacketGCChannel kChannelPacket;
	if (!Recv(sizeof(kChannelPacket), &kChannelPacket))
		return false;
#ifdef ENABLE_CHANNEL_CHANGE
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetChannelIndex", Py_BuildValue("(i)", kChannelPacket.channel));
#endif
	//Tracef(" >> CPythonNetworkStream::RecvChannelPacket(channel=%d)\n", kChannelPacket.channel);
#ifdef ENABLE_ANTI_EXP
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetAntiExp", Py_BuildValue("(i)", kChannelPacket.anti_exp));
#endif
	return true;
}

bool CPythonNetworkStream::RecvViewEquipPacket()
{
	TPacketGCViewEquip kViewEquipPacket;
	if (!Recv(sizeof(kViewEquipPacket), &kViewEquipPacket))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "OpenEquipmentDialog", Py_BuildValue("(i)", kViewEquipPacket.dwVID));

	for (int i = 0; i < WEAR_MAX_NUM; ++i)
	{
		TEquipmentItemSet& rItemSet = kViewEquipPacket.equips[i];
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetEquipmentDialogItem", Py_BuildValue("(iiii)", kViewEquipPacket.dwVID, i, rItemSet.vnum, rItemSet.count));

		for (int j = 0; j < ITEM_SOCKET_SLOT_MAX_NUM; ++j)
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetEquipmentDialogSocket", Py_BuildValue("(iiii)", kViewEquipPacket.dwVID, i, j, rItemSet.alSockets[j]));

		for (int k = 0; k < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++k)
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetEquipmentDialogAttr", Py_BuildValue("(iiiii)", kViewEquipPacket.dwVID, i, k, rItemSet.aAttr[k].bType, rItemSet.aAttr[k].sValue));

#ifdef ENABLE_YOHARA_SYSTEM
		// for (int s = 0; s < APPLY_RANDOM_SLOT_MAX_NUM; ++s)
			// PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetEquipmentDialogApplyRandom", Py_BuildValue("(iiiii)", kViewEquipPacket.dwVID, i, s, rItemSet.aApplyRandom[s].bType, rItemSet.aApplyRandom[s].sValue));
#endif
	}

	return true;
}

bool CPythonNetworkStream::RecvLandPacket()
{
#ifdef ENABLE_GUILD_BUILDING
	TPacketGCLandList kLandList;
	if (!Recv(sizeof(kLandList), &kLandList))
		return false;

	std::vector<DWORD> kVec_dwGuildID;

	CPythonMiniMap& rkMiniMap = CPythonMiniMap::Instance();
	CPythonBackground& rkBG = CPythonBackground::Instance();
	CInstanceBase* pMainInstance = CPythonPlayer::Instance().NEW_GetMainActorPtr();

	rkMiniMap.ClearGuildArea();
	rkBG.ClearGuildArea();

	int iPacketSize = (kLandList.size - sizeof(TPacketGCLandList));
	for (; iPacketSize > 0; iPacketSize -= sizeof(TLandPacketElement))
	{
		TLandPacketElement kElement;
		if (!Recv(sizeof(TLandPacketElement), &kElement))
			return false;

		rkMiniMap.RegisterGuildArea(kElement.dwID,
			kElement.dwGuildID,
			kElement.x,
			kElement.y,
			kElement.width,
			kElement.height);

		//TraceError("[GUILD_BUILD] RecvLandPacket: land id=%u guild=%u pos=(%d,%d) size=%dx%d mainActor=%s myGuild=%u",
		//	kElement.dwID, kElement.dwGuildID, kElement.x, kElement.y, kElement.width, kElement.height,
		//	pMainInstance ? "yes" : "NO",
		//	pMainInstance ? pMainInstance->GetGuildID() : 0);

		if (pMainInstance)
		if (kElement.dwGuildID == pMainInstance->GetGuildID())
		{
			rkBG.RegisterGuildArea(kElement.x,
				kElement.y,
				kElement.x + kElement.width,
				kElement.y + kElement.height);
		}

		if (0 != kElement.dwGuildID)
			kVec_dwGuildID.push_back(kElement.dwGuildID);
	}

	// The area list changed (e.g. land bought while standing on it): let the
	// enter/exit guild-area notification fire again with the new owner data.
	CPythonPlayer::Instance().ResetGuildAreaEventState();

	// Register all guild-building models now, before the building objects arrive via
	// the sectree view, so they have a model to render (otherwise they stay invisible
	// after relog until the build window is opened).
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RegisterGuildBuildingRaces", Py_BuildValue("()"));

	// @fixme006
	if (kVec_dwGuildID.size() > 0)
		__DownloadSymbol(kVec_dwGuildID);

	return true;
#else
	return true;
#endif
}

bool CPythonNetworkStream::RecvTargetCreatePacket()
{
	TPacketGCTargetCreate kTargetCreate;
	if (!Recv(sizeof(kTargetCreate), &kTargetCreate))
		return false;

	CPythonMiniMap& rkpyMiniMap = CPythonMiniMap::Instance();
	rkpyMiniMap.CreateTarget(kTargetCreate.lID, kTargetCreate.szTargetName);

	//#ifdef _DEBUG
	//	char szBuf[256+1];
	//	_snprintf(szBuf, sizeof(szBuf), "타겟이 생성 되었습니다 [%d:%s]", kTargetCreate.lID, kTargetCreate.szTargetName);
	//	CPythonChat::Instance().AppendChat(CHAT_TYPE_NOTICE, szBuf);
	//	Tracef(" >> RecvTargetCreatePacket %d : %s\n", kTargetCreate.lID, kTargetCreate.szTargetName);
	//#endif

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_OpenAtlasWindow", Py_BuildValue("()"));
	return true;
}

bool CPythonNetworkStream::RecvTargetCreatePacketNew()
{
	TPacketGCTargetCreateNew kTargetCreate;
	if (!Recv(sizeof(kTargetCreate), &kTargetCreate))
		return false;

	CPythonMiniMap& rkpyMiniMap = CPythonMiniMap::Instance();
	CPythonBackground& rkpyBG = CPythonBackground::Instance();
	if (CREATE_TARGET_TYPE_LOCATION == kTargetCreate.byType)
	{
		rkpyMiniMap.CreateTarget(kTargetCreate.lID, kTargetCreate.szTargetName);
	}
#if defined(WJ_COMBAT_ZONE)
	else if (CREATE_TARGET_TYPE_COMBAT_ZONE == kTargetCreate.byType)
	{
		rkpyBG.CreateCombatZoneTargetsLeaving(kTargetCreate.lID, kTargetCreate.dwVID);
		rkpyMiniMap.CreateTarget(kTargetCreate.lID,
#if defined(WJ_COMBAT_ZONE_HIDE_INFO_USER)
			""
#else
			kTargetCreate.szTargetName
#endif
			, kTargetCreate.dwVID);
	}
#endif
	else
	{
		rkpyMiniMap.CreateTarget(kTargetCreate.lID, kTargetCreate.szTargetName, kTargetCreate.dwVID);
		rkpyBG.CreateTargetEffect(kTargetCreate.lID, kTargetCreate.dwVID);
	}

	//#ifdef _DEBUG
	//	char szBuf[256+1];
	//	_snprintf(szBuf, sizeof(szBuf), "캐릭터 타겟이 생성 되었습니다 [%d:%s:%d]", kTargetCreate.lID, kTargetCreate.szTargetName, kTargetCreate.dwVID);
	//	CPythonChat::Instance().AppendChat(CHAT_TYPE_NOTICE, szBuf);
	//	Tracef(" >> RecvTargetCreatePacketNew %d : %d/%d\n", kTargetCreate.lID, kTargetCreate.byType, kTargetCreate.dwVID);
	//#endif

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_OpenAtlasWindow", Py_BuildValue("()"));
	return true;
}
//search offline remplace
bool CPythonNetworkStream::RecvTargetUpdatePacket()
{
	TPacketGCTargetUpdate kTargetUpdate;
	if (!Recv(sizeof(kTargetUpdate), &kTargetUpdate))
		return false;


	CPythonMiniMap& rkpyMiniMap = CPythonMiniMap::Instance();
	CPythonBackground& rkpyBG = CPythonBackground::Instance();

	rkpyMiniMap.UpdateTarget(kTargetUpdate.lID, kTargetUpdate.lX, kTargetUpdate.lY);



	if (5 == kTargetUpdate.lType) {
		rkpyBG.CreateTargetEffectShop(kTargetUpdate.lID, kTargetUpdate.lX, kTargetUpdate.lY);
	}
	else {
		rkpyBG.CreateTargetEffect(kTargetUpdate.lID, kTargetUpdate.lX, kTargetUpdate.lY);
	}

	return true;
}
//search offline end

bool CPythonNetworkStream::RecvTargetDeletePacket()
{
	TPacketGCTargetDelete kTargetDelete;
	if (!Recv(sizeof(kTargetDelete), &kTargetDelete))
		return false;

	CPythonMiniMap& rkpyMiniMap = CPythonMiniMap::Instance();
	rkpyMiniMap.DeleteTarget(kTargetDelete.lID);

	CPythonBackground& rkpyBG = CPythonBackground::Instance();
	rkpyBG.DeleteTargetEffect(kTargetDelete.lID);

	//#ifdef _DEBUG
	//	Tracef(" >> RecvTargetDeletePacket %d\n", kTargetDelete.lID);
	//#endif

	return true;
}

#ifdef ENABLE_YOHARA_SYSTEM
bool CPythonNetworkStream::RecvSungmaAttrUpdatePacket()
{
	TPacketGCSungmaAttrUpdate kSungmaAttrUpdate;
	if (!Recv(sizeof(kSungmaAttrUpdate), &kSungmaAttrUpdate))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_SungMaAttr", Py_BuildValue("(iiii)", kSungmaAttrUpdate.bSTR, kSungmaAttrUpdate.bHP, kSungmaAttrUpdate.bMOVE, kSungmaAttrUpdate.bINMUNE));
#ifdef _DEBUG
	Tracef("RECV SUNGMA ATTR UPDATE : %d\n", kSungmaAttrUpdate.bSTR, kSungmaAttrUpdate.bHP, kSungmaAttrUpdate.bMOVE, kSungmaAttrUpdate.bINMUNE);
#endif
	return true;
}
#endif


bool CPythonNetworkStream::RecvLoverInfoPacket()
{
	TPacketGCLoverInfo kLoverInfo;
	if (!Recv(sizeof(kLoverInfo), &kLoverInfo))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_LoverInfo", Py_BuildValue("(si)", kLoverInfo.szName, kLoverInfo.byLovePoint));
#ifdef _DEBUG
	Tracef("RECV LOVER INFO : %s, %d\n", kLoverInfo.szName, kLoverInfo.byLovePoint);
#endif
	return true;
}

bool CPythonNetworkStream::RecvLovePointUpdatePacket()
{
	TPacketGCLovePointUpdate kLovePointUpdate;
	if (!Recv(sizeof(kLovePointUpdate), &kLovePointUpdate))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_UpdateLovePoint", Py_BuildValue("(i)", kLovePointUpdate.byLovePoint));
#ifdef _DEBUG
	Tracef("RECV LOVE POINT UPDATE : %d\n", kLovePointUpdate.byLovePoint);
#endif
	return true;
}

bool CPythonNetworkStream::RecvDigMotionPacket()
{
	TPacketGCDigMotion kDigMotion;
	if (!Recv(sizeof(kDigMotion), &kDigMotion))
		return false;

#ifdef _DEBUG
	Tracef(" Dig Motion [%d/%d]\n", kDigMotion.vid, kDigMotion.count);
#endif

	IAbstractCharacterManager& rkChrMgr = IAbstractCharacterManager::GetSingleton();
	CInstanceBase* pkInstMain = rkChrMgr.GetInstancePtr(kDigMotion.vid);
	CInstanceBase* pkInstTarget = rkChrMgr.GetInstancePtr(kDigMotion.target_vid);
	if (NULL == pkInstMain)
		return true;

	if (pkInstTarget)
		pkInstMain->NEW_LookAtDestInstance(*pkInstTarget);

#ifndef ENABLE_MINING_RENEWAL
	for (int i = 0; i < kDigMotion.count; ++i)
#endif
	pkInstMain->PushOnceMotion(CRaceMotionData::NAME_DIG);

	return true;
}

#if defined(GUILD_RANK_SYSTEM)
bool CPythonNetworkStream::RecvGuildRanking()
{
	TPacketGCGuildRankingSend Packet;

	if (!Recv(sizeof(TPacketGCGuildRankingSend), &Packet))
	{
		Tracen("RecvGuildRanking Error");
		return false;
	}

	switch (Packet.subheader)
	{
	case GUILD_RANK::SUBHEADER_GUILD_RANKING_SEND:
		CPythonGuildRanking::Instance().RegisterRankingData(Packet.id, Packet.szGuildName, Packet.szOwnerName, Packet.level, Packet.point, Packet.win, Packet.draw, Packet.loss);
		break;
	case GUILD_RANK::SUBHEADER_GUILD_RANKING_OPEN:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_GUILD_RANK_OPEN", Py_BuildValue("()"));
		break;
	}

	return true;
}
#endif

#ifdef ENABLE_KINGDOMS_WAR
bool CPythonNetworkStream::RecvKingdomsWarPacket(bool bReturn)
{
	TPacketKingdomWar sPacket;
	if (!Recv(sizeof(sPacket), &sPacket))
		return bReturn;

	bReturn = true;
	switch (sPacket.bSubHeader)
	{
	case KINGDOMSWAR_SUBHEADER_GC_OPEN:
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ActKingdomsWar", Py_BuildValue("(iiiiiiii)", 1, sPacket.iKills[0], sPacket.iKills[1], sPacket.iKills[2], sPacket.iLimitKills, sPacket.iDeads, sPacket.iLimitDeads, sPacket.dwTimeRemained));
	}
	break;
	case KINGDOMSWAR_SUBHEADER_GC_REFRESH:
	{
		if (sPacket.iLimitDeads > 0)
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ActKingdomsWar", Py_BuildValue("(iiiiiiii)", 3, sPacket.iKills[0], sPacket.iKills[1], sPacket.iKills[2], sPacket.iLimitKills, sPacket.iDeads, sPacket.iLimitDeads, sPacket.dwTimeRemained));
		else
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ActKingdomsWar", Py_BuildValue("(iiiiiiii)", 2, sPacket.iKills[0], sPacket.iKills[1], sPacket.iKills[2], sPacket.iLimitKills, sPacket.iDeads, sPacket.iLimitDeads, sPacket.dwTimeRemained));
	}
	break;
	default:
		TraceError("CPythonNetworkStream::RecvKingdomsWarPacket: unknown subheader %d\n.", sPacket.bSubHeader);
		break;
	}

	return bReturn;
}
#endif

// 용혼석 강화
bool CPythonNetworkStream::SendDragonSoulRefinePacket(BYTE bRefineType, TItemPos* pos)
{
	TPacketCGDragonSoulRefine pk;
	pk.header = HEADER_CG_DRAGON_SOUL_REFINE;
	pk.bSubType = bRefineType;
	memcpy(pk.ItemGrid, pos, sizeof(TItemPos) * DS_REFINE_WINDOW_MAX_NUM);
	if (!Send(sizeof(pk), &pk))
	{
		return false;
	}
	return true;
}
#ifdef ENABLE_SASH_SYSTEM
bool CPythonNetworkStream::RecvSashPacket(bool bReturn)
{
	TPacketSash sPacket;
	if (!Recv(sizeof(sPacket), &sPacket))
		return bReturn;

	bReturn = true;
	switch (sPacket.subheader)
	{
	case SASH_SUBHEADER_GC_OPEN:
	{
		CPythonSash::Instance().Clear();
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ActSash", Py_BuildValue("(ib)", 1, sPacket.bWindow));
	}
	break;
	case SASH_SUBHEADER_GC_CLOSE:
	{
		CPythonSash::Instance().Clear();
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ActSash", Py_BuildValue("(ib)", 2, sPacket.bWindow));
	}
	break;
	case SASH_SUBHEADER_GC_ADDED:
	{
		CPythonSash::Instance().AddMaterial(sPacket.dwPrice, sPacket.bPos, sPacket.tPos);
		if (sPacket.bPos == 1)
		{
			CPythonSash::Instance().AddResult(sPacket.dwItemVnum, sPacket.dwMinAbs, sPacket.dwMaxAbs);
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AlertSash", Py_BuildValue("(b)", sPacket.bWindow));
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ActSash", Py_BuildValue("(ib)", 3, sPacket.bWindow));
	}
	break;
	case SASH_SUBHEADER_GC_REMOVED:
	{
		CPythonSash::Instance().RemoveMaterial(sPacket.dwPrice, sPacket.bPos);
		if (sPacket.bPos == 0)
			CPythonSash::Instance().RemoveMaterial(sPacket.dwPrice, 1);

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ActSash", Py_BuildValue("(ib)", 4, sPacket.bWindow));
	}
	break;
	case SASH_SUBHEADER_CG_REFINED:
	{
		if (sPacket.dwMaxAbs == 0)
			CPythonSash::Instance().RemoveMaterial(sPacket.dwPrice, 1);
		else
		{
			CPythonSash::Instance().RemoveMaterial(sPacket.dwPrice, 0);
			CPythonSash::Instance().RemoveMaterial(sPacket.dwPrice, 1);
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ActSash", Py_BuildValue("(ib)", 4, sPacket.bWindow));
	}
	break;
	default:
		TraceError("CPythonNetworkStream::RecvSashPacket: unknown subheader %d\n.", sPacket.subheader);
		break;
	}

	return bReturn;
}

bool CPythonNetworkStream::SendSashClosePacket()
{
	if (!__CanActMainInstance())
		return true;

	TItemPos tPos;
	tPos.window_type = INVENTORY;
	tPos.cell = 0;

	TPacketSash sPacket;
	sPacket.header = HEADER_CG_SASH;
	sPacket.subheader = SASH_SUBHEADER_CG_CLOSE;
	sPacket.dwPrice = 0;
	sPacket.bPos = 0;
	sPacket.tPos = tPos;
	sPacket.dwItemVnum = 0;
	sPacket.dwMinAbs = 0;
	sPacket.dwMaxAbs = 0;
	if (!Send(sizeof(sPacket), &sPacket))
		return false;
	return SendSequence();
}

bool CPythonNetworkStream::SendSashAddPacket(TItemPos tPos, BYTE bPos)
{
	if (!__CanActMainInstance())
		return true;

	TPacketSash sPacket;
	sPacket.header = HEADER_CG_SASH;
	sPacket.subheader = SASH_SUBHEADER_CG_ADD;
	sPacket.dwPrice = 0;
	sPacket.bPos = bPos;
	sPacket.tPos = tPos;
	sPacket.dwItemVnum = 0;
	sPacket.dwMinAbs = 0;
	sPacket.dwMaxAbs = 0;
	if (!Send(sizeof(sPacket), &sPacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendSashRemovePacket(BYTE bPos)
{
	if (!__CanActMainInstance())
		return true;

	TItemPos tPos;
	tPos.window_type = INVENTORY;
	tPos.cell = 0;

	TPacketSash sPacket;
	sPacket.header = HEADER_CG_SASH;
	sPacket.subheader = SASH_SUBHEADER_CG_REMOVE;
	sPacket.dwPrice = 0;
	sPacket.bPos = bPos;
	sPacket.tPos = tPos;
	sPacket.dwItemVnum = 0;
	sPacket.dwMinAbs = 0;
	sPacket.dwMaxAbs = 0;
	if (!Send(sizeof(sPacket), &sPacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendSashRefinePacket()
{
	if (!__CanActMainInstance())
		return true;

	TItemPos tPos;
	tPos.window_type = INVENTORY;
	tPos.cell = 0;

	TPacketSash sPacket;
	sPacket.header = HEADER_CG_SASH;
	sPacket.subheader = SASH_SUBHEADER_CG_REFINE;
	sPacket.dwPrice = 0;
	sPacket.bPos = 0;
	sPacket.tPos = tPos;
	sPacket.dwItemVnum = 0;
	sPacket.dwMinAbs = 0;
	sPacket.dwMaxAbs = 0;
	if (!Send(sizeof(sPacket), &sPacket))
		return false;

	return SendSequence();
}
#endif


#ifdef ENABLE_DUNGEON_INFO
bool CPythonNetworkStream::RecvDungeonInfoPacket()
{

	TPacketGCDungeonInfoReceive KDungeonInfo;

	if (!Recv(sizeof(KDungeonInfo), &KDungeonInfo))
		return false;

	switch (KDungeonInfo.bSubType)
	{

	case DUNGEON_INFO_SUB_HEADER_OPEN_SEND:
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_TABLE_DUNGEON_INFO_OPEN", Py_BuildValue("()"));
	}
	break;

	case DUNGEON_INFO_SUB_HEADER_DATES_CLEAR:
	{
		CPythonDungeonInfo::Instance().Clear();
	}
	break;

	case DUNGEON_INFO_SUB_HEADER_DATES_MISION_CLEAR:
	{
		CPythonDungeonInfo::Instance().ClearMision();

	}
	break;

	case DUNGEON_INFO_SUB_HEADER_DATES_SEND:
	{

		CPythonDungeonInfo::Instance().DateInfoList(KDungeonInfo.dateinfo);
	}
	break;

	case DUNGEON_INFO_SUB_HEADER_DATES_MISION_SEND:
	{
		CPythonDungeonInfo::Instance().DateInfoMisionList(KDungeonInfo.dateinfom);
	}

	case DUNGEON_INFO_SUB_HEADER_DATES_RANKING_CLEAR:
	{
		CPythonDungeonInfo::Instance().ClearRanking();
	}
	break;

	case DUNGEON_INFO_SUB_HEADER_DATES_RANKING_SEND:
	{

		CPythonDungeonInfo::Instance().DateInfoRankingList(KDungeonInfo.dateinfo_ranking);
	}
	break;
	case DUNGEON_INFO_SUB_HEADER_DATES_RANKING_LOAD:
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_TABLE_DUNGEON_RANKING_LOAD", Py_BuildValue("()"));
	}
	break;
	case DUNGEON_INFO_SUB_HEADER_DATES_MISION_LOAD:
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_TABLE_DUNGEON_MISION_LOAD", Py_BuildValue("()"));
	}
	break;
	}

	return true;
}
#endif

#ifdef ENABLE_ARENA_MATCH
bool CPythonNetworkStream::RecvArenaKillBarPacket()
{
	TPacketGCArenaKillBar kPacket;
	
	if (!Recv(sizeof(kPacket), &kPacket))
		return false;
	
	// Call Python function: AddArenaKillInfo(killer, victim, killer_race, victim_race, weapon_type)
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AddArenaKillInfo",
		Py_BuildValue("(ssiib)",
			kPacket.szKiller,
			kPacket.szVictim,
			kPacket.bKillerRace,
			kPacket.bVictimRace,
			kPacket.bKillerWeaponType));
	
	return true;
}
#endif


#ifdef ENABLE_DROP_ITEM_WORLDARD

bool CPythonNetworkStream::SendDropItemOpen()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGDropItemSend	packet;

	packet.header = HEADER_CG_DROP_ITEM_SYSTEM;
	packet.subheader = DROP_ITEM_SUB_HEADER_OPEN;

	if (!Send(sizeof(TPacketCGDropItemSend), &packet))
	{
		Tracef("SendDropItemOpen Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SearchDropItem(int vnum_item)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGDropItemSend	packet;

	packet.header = HEADER_CG_DROP_ITEM_SYSTEM;
	packet.subheader = DROP_ITEM_SUB_HEADER_SEARCH;
	packet.vnum_item = vnum_item;

	if (!Send(sizeof(TPacketCGDropItemSend), &packet))
	{
		Tracef("SearchDropItem Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::RecvDropItemPacket()
{

	TPacketGCDropItemReceive WDropItem;

	if (!Recv(sizeof(WDropItem), &WDropItem))
		return false;

	switch (WDropItem.subheader)
	{

	case DROP_ITEM_SUB_HEADER_OPEN_RECEIVE:
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_DROP_ITEM_OPEN", Py_BuildValue("()"));
	}
	break;

	case DROP_ITEM_SUB_HEADER_DATES_RECEIVE:
	{
		CPythonDropItem::Instance().ReceiveList(WDropItem.info_drop);
	}
	break;


	case DROP_ITEM_SUB_HEADER_DATES_LOADING:
	{
		CPythonDropItem::Instance().LoadingList();
	}
	break;

	case DROP_ITEM_SUB_HEADER_DATES_CLEAR_RECEIVE:
	{
		CPythonDropItem::Instance().ClearList();
	}
	break;
	}

	return true;
}

#endif

#ifdef ENABLE_CUBE_RENEWAL_WORLDARD

bool CPythonNetworkStream::CubeRenewalMakeItem(int index_item, int count_item)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGCubeRenewalSend	packet;

	packet.header = HEADER_CG_CUBE_RENEWAL;
	packet.subheader = CUBE_RENEWAL_SUB_HEADER_MAKE_ITEM;
	packet.index_item = index_item;
	packet.count_item = count_item;

	if (!Send(sizeof(TPacketCGCubeRenewalSend), &packet))
	{
		Tracef("CPythonNetworkStream::CubeRenewalMakeItem Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::CubeRenewalClose()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGCubeRenewalSend	packet;

	packet.header = HEADER_CG_CUBE_RENEWAL;
	packet.subheader = CUBE_RENEWAL_SUB_HEADER_CLOSE;

	if (!Send(sizeof(TPacketCGCubeRenewalSend), &packet))
	{
		Tracef("CPythonNetworkStream::CubeRenewalClose Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::RecvCubeRenewalPacket()
{

	TPacketGCCubeRenewalReceive CubeRenewalPacket;

	if (!Recv(sizeof(CubeRenewalPacket), &CubeRenewalPacket))
		return false;

	switch (CubeRenewalPacket.subheader)
	{

	case CUBE_RENEWAL_SUB_HEADER_OPEN_RECEIVE:
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CUBE_RENEWAL_OPEN", Py_BuildValue("()"));
	}
	break;

	case CUBE_RENEWAL_SUB_HEADER_DATES_RECEIVE:
	{
		CPythonCubeRenewal::Instance().ReceiveList(CubeRenewalPacket.date_cube_renewal);
	}
	break;

	case CUBE_RENEWAL_SUB_HEADER_DATES_LOADING:
	{
		CPythonCubeRenewal::Instance().LoadingList();
	}
	break;

	case CUBE_RENEWAL_SUB_HEADER_CLEAR_DATES_RECEIVE:
	{
		CPythonCubeRenewal::Instance().ClearList();
	}
	break;
	}

	return true;
}

#endif

#ifdef ENABLE_SWITCHBOT_WORLDARD

bool CPythonNetworkStream::SendSwitchBotOpen()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGSwitchBotSend	packet;

	packet.header = HEADER_CG_SWITCHBOT;
	packet.subheader = SWITCH_SUB_HEADER_OPEN;

	if (!Send(sizeof(TPacketCGSwitchBotSend), &packet))
	{
		Tracef("SendSwitchBotOpen Error\n");
		return false;
	}

	return SendSequence();
}


bool CPythonNetworkStream::SendSwitchBotClose()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGSwitchBotSend	packet;

	packet.header = HEADER_CG_SWITCHBOT;
	packet.subheader = SWITCH_SUB_HEADER_CLOSE;

	if (!Send(sizeof(TPacketCGSwitchBotSend), &packet))
	{
		Tracef("SendSwitchBotClose Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendSwitchBotChange(PyObject* attr)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGSwitchBotSend	packet;

	packet.header = HEADER_CG_SWITCHBOT;
	packet.subheader = SWITCH_SUB_HEADER_CHANGE;


	PyObject* w0;
	PyObject* wa_type;
	PyObject* wa_value;

	int size_list = PyList_Size(attr);

	if (size_list < 0 || size_list > 5)
	{
		return true;
	}

	for (int i = 0; i < size_list; ++i)
	{
		w0 = PyList_GetItem(attr, i);
		wa_type = PyList_GetItem(w0, 0);
		wa_value = PyList_GetItem(w0, 1);

		packet.aAttr[i].bType = PyInt_AsLong(wa_type);
		packet.aAttr[i].sValue = PyInt_AsLong(wa_value);
	}

	if (!Send(sizeof(TPacketCGSwitchBotSend), &packet))
	{
		Tracef("SendSwitchBotChange Error\n");
		return false;
	}

	return SendSequence();
}


#endif

#ifdef ENABLE_DISCORD_RPC
static int64_t StartTime;

void CPythonNetworkStream::Discord_Start()
{
	StartTime = time(0);
	DiscordEventHandlers handlers;
	memset(&handlers, 0, sizeof(handlers));
	Discord_Initialize(Discord::DiscordClientID, &handlers, 1, nullptr);
	Discord_Update(false);
}
void CPythonNetworkStream::Discord_Update(const bool ingame)
{
	DiscordRichPresence discordPresence;
	memset(&discordPresence, 0, sizeof(discordPresence));
	discordPresence.startTimestamp = StartTime;


	discordPresence.state = "Aetherum";
	discordPresence.details = "The new Era";
	discordPresence.largeImageKey = "dracarwe";
	discordPresence.largeImageText = "Aetherum";
	//discordPresence.partyId = "ae488379-351d-4a4f-ad32-2b9b01c91657";
	//discordPresence.joinSecret = "MTI4NzM0OjFpMmhuZToxMjMxMjM= ";


	if (!ingame) {
		Discord_UpdatePresence(&discordPresence);
		return;
	}

	/*Name*/
	//auto NameData = Discord::GetNameData();
	//discordPresence.state = std::get<0>(NameData).c_str();
	//discordPresence.details = std::get<1>(NameData).c_str();

	/*Race*/
	//auto RaceData = Discord::GetRaceData();
	//discordPresence.largeImageKey = std::get<0>(RaceData).c_str();
	//discordPresence.largeImageText = std::get<1>(RaceData).c_str();

	///*Empire*/
	//auto EmpireData = Discord::GetEmpireData();
	//discordPresence.smallImageKey = std::get<0>(EmpireData).c_str();
	//discordPresence.smallImageText = std::get<1>(EmpireData).c_str();

	Discord_UpdatePresence(&discordPresence);
}
void CPythonNetworkStream::Discord_Close()
{
	Discord_Shutdown();
}
#endif



#ifdef BATTLEPASS_WORLDARD

bool CPythonNetworkStream::BattlePassOpen()
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGBattlePass	packet;

	packet.header = HEADER_CG_BATTLEPASS;
	packet.subheader = BATTLEPASS_SUB_HEADER_OPEN;

	if (!Send(sizeof(TPacketCGBattlePass), &packet))
	{
		Tracef("CPythonNetworkStream::BattlePassOpen Error\n");
		return false;
	}

	return SendSequence();
}


bool CPythonNetworkStream::BattlePassReceiveReward(int index)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGBattlePass	packet;

	packet.header = HEADER_CG_BATTLEPASS;
	packet.subheader = BATTLEPASS_SUB_HEADER_REWARD;
	packet.index = index;

	if (!Send(sizeof(TPacketCGBattlePass), &packet))
	{
		Tracef("CPythonNetworkStream::BattlePassReceiveReward Error\n");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::RecvBattlePassPacket()
{

	TPacketGCBattlePass packet;

	if (!Recv(sizeof(packet), &packet))
		return false;

	switch (packet.subheader)
	{

	case BATTLEPASS_SUB_HEADER_OPEN:
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_BATTLEPASS_OPEN", Py_BuildValue("()"));
	}
	break;

	case BATTLEPASS_SUB_HEADER_MP:
	{
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_BATTLEPASS_MP", Py_BuildValue("()"));
	}
	break;

	case BATTLEPASS_SUB_HEADER_INFO_EXTRA:
	{
		CPythonBattlePass::Instance().ReceiveDataExtra(packet.time);
	}
	break;

	case BATTLEPASS_SUB_HEADER_UPDATE:
	case BATTLEPASS_SUB_HEADER_INFO:
	{
		CPythonBattlePass::Instance().ReceiveData(packet.subheader, packet.data);
	}
	break;

	case BATTLEPASS_SUB_HEADER_UPDATE_LOADING:
	case BATTLEPASS_SUB_HEADER_LOADING:
	{
		CPythonBattlePass::Instance().LoadingData(packet.subheader);
	}
	break;

	case BATTLEPASS_SUB_HEADER_UPDATE_CLEAR:
	case BATTLEPASS_SUB_HEADER_CLEAR:
	{
		CPythonBattlePass::Instance().ClearData(packet.subheader);
	}
	break;



	}

	return true;
}

#endif

#ifdef ENABLE_ITEMSHOP
bool CPythonNetworkStream::RecvItemShop()
{
	TPacketGCItemShop p;
	if (!Recv(sizeof(p), &p))
	{
#ifdef _DEBUG
		Tracenf("RecvItemShop -> cannot recv: TPacketGCItemShop.");
#endif
		return false;
	}

	BYTE subHeader;
	if (!Recv(sizeof(subHeader), &subHeader))
	{
#ifdef _DEBUG
		Tracenf("RecvItemShop -> cannot recv: subHeader.");
#endif
		return false;
	}

	switch (subHeader)
	{
		case ITEMSHOP_DRAGONCOIN:
		{
			long long act_lldCoins;
			if (!Recv(sizeof(act_lldCoins), &act_lldCoins))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: act_lldCoins (subHeader: %u).", subHeader);
#endif
				return false;
			}

#ifdef USE_ITEMSHOP_RENEWED
			long long act_lldJCoins;
			if (!Recv(sizeof(act_lldJCoins), &act_lldJCoins))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: act_lldJCoins (subHeader: %u).", subHeader);
#endif
				return false;
			}
#endif

			bool isLogOpen;
			if (!Recv(sizeof(isLogOpen), &isLogOpen))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: isLogOpen (subHeader: %u).", subHeader);
#endif
				return false;
			}

			if (isLogOpen)
			{
				TIShopLogData logData;
				if (!Recv(sizeof(logData), &logData))
				{
#ifdef _DEBUG
					Tracenf("RecvItemShop -> cannot recv: logData (subHeader: %u).", subHeader);
#endif
					return false;
				}

#ifdef USE_ITEMSHOP_RENEWED
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopAppendLog",
										Py_BuildValue("(sissiiLL)",
										logData.buyDate,
										logData.buyTime,
										logData.playerName,
										logData.ipAdress,
										logData.itemVnum,
										logData.itemCount,
										logData.itemPrice,
										logData.itemPriceJD));
#else
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopAppendLog",
										Py_BuildValue("(sissiiL)",
										logData.buyDate,
										logData.buyTime,
										logData.playerName,
										logData.ipAdress,
										logData.itemVnum,
										logData.itemCount,
										logData.itemPrice));
#endif
			}

#ifdef USE_ITEMSHOP_RENEWED
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopSetDragonCoin",
									Py_BuildValue("(LL)",
									act_lldCoins,
									act_lldJCoins));
#else
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopSetDragonCoin",
									Py_BuildValue("(L)",
									act_lldCoins));
#endif

			return true;
		}
		case ITEMSHOP_LOG:
		{
			int logCount;
			if (!Recv(sizeof(int), &logCount))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: logCount (subHeader: %u).", subHeader);
#endif
				return false;
			}

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopHideLoading",
									Py_BuildValue("()"));

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopLogClear",
									Py_BuildValue("()"));

			if (logCount > 0)
			{
				static const int MAX_ITEMSHOP_LOG_COUNT = 500;
				if (logCount > MAX_ITEMSHOP_LOG_COUNT)
				{
					TraceError("RecvItemShop: logCount overflow %d", logCount);
					return false;
				}

				std::vector<TIShopLogData> m_vec;
				m_vec.resize(logCount);

				if (!Recv(sizeof(TIShopLogData) * logCount, &m_vec[0]))
				{
#ifdef _DEBUG
					Tracenf("RecvItemShop -> cannot recv: m_vec (subHeader: %u).", subHeader);
#endif
					return false;
				}

				for (auto j = 0; j < m_vec.size(); ++j)
				{
#ifdef USE_ITEMSHOP_RENEWED
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopAppendLog",
											Py_BuildValue("(sissiiLL)",
											m_vec[j].buyDate,
											m_vec[j].buyTime,
											m_vec[j].playerName,
											m_vec[j].ipAdress,
											m_vec[j].itemVnum,
											m_vec[j].itemCount,
											m_vec[j].itemPrice,
											m_vec[j].itemPriceJD));
#else
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopAppendLog",
											Py_BuildValue("(sissiiL)",
											m_vec[j].buyDate,
											m_vec[j].buyTime,
											m_vec[j].playerName,
											m_vec[j].ipAdress,
											m_vec[j].itemVnum,
											m_vec[j].itemCount,
											m_vec[j].itemPrice));
#endif
				}
			}

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopPurchasesWindow",
									Py_BuildValue("()"));

			return true;
		}
		case ITEMSHOP_UPDATE_ITEM:
		{
			TIShopData updateItem;
			if (!Recv(sizeof(updateItem), &updateItem))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: updateItem (subHeader: %u).", subHeader);
#endif
				return false;
			}

#ifdef USE_ITEMSHOP_RENEWED
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopUpdateItem",
									Py_BuildValue("(iiLiiiiLiL)",
									updateItem.id,
									updateItem.itemVnum,
									updateItem.itemPrice,
									updateItem.discount,
									updateItem.offerTime,
									updateItem.topSellingIndex,
									updateItem.addedTime,
									updateItem.sellCount,
									updateItem.maxSellCount,
									updateItem.itemPriceJD));
#else
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopUpdateItem",
									Py_BuildValue("(iiLiiiiLi)",
									updateItem.id,
									updateItem.itemVnum,
									updateItem.itemPrice,
									updateItem.discount,
									updateItem.offerTime,
									updateItem.topSellingIndex,
									updateItem.addedTime,
									updateItem.sellCount,
									updateItem.maxSellCount));
#endif

			return true;
		}
		case ITEMSHOP_LOAD:
		{
			long long act_lldCoins;
			if (!Recv(sizeof(act_lldCoins), &act_lldCoins))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: act_lldCoins (subHeader: %u).", subHeader);
#endif
				return false;
			}

#ifdef USE_ITEMSHOP_RENEWED
			long long act_lldJCoins;
			if (!Recv(sizeof(act_lldJCoins), &act_lldJCoins))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: act_lldJCoins (subHeader: %u).", subHeader);
#endif
				return false;
			}
#endif

			int updateTime;
			if (!Recv(sizeof(updateTime), &updateTime))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: updateTime (subHeader: %u).", subHeader);
#endif
				return false;
			}

#ifdef USE_ITEMSHOP_RENEWED
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopSetDragonCoin",
									Py_BuildValue("(LL)",
									act_lldCoins,
									act_lldJCoins));
#else
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopSetDragonCoin",
									Py_BuildValue("(L)",
									act_lldCoins));
#endif

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopHideLoading",
									Py_BuildValue("()"));

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopClear",
									Py_BuildValue("(i)", updateTime));

			int categoryTotalSize;
			if (!Recv(sizeof(categoryTotalSize), &categoryTotalSize))
			{
#ifdef _DEBUG
				Tracenf("RecvItemShop -> cannot recv: categoryTotalSize (subHeader: %u).", subHeader);
#endif
				return false;
			}

			if (categoryTotalSize == 9999)
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopOpenMainPage",
										Py_BuildValue("()"));

				return true;
			}


			for (auto j = 0; j < categoryTotalSize; ++j)
			{
				BYTE categoryIndex;
				if (!Recv(sizeof(categoryIndex), &categoryIndex))
				{
#ifdef _DEBUG
					Tracenf("RecvItemShop -> cannot recv: categoryIndex (subHeader: %u).", subHeader);
#endif
					return false;
				}

				BYTE categorySize;
				if (!Recv(sizeof(categorySize), &categorySize))
				{
#ifdef _DEBUG
					Tracenf("RecvItemShop -> cannot recv: categorySize (subHeader: %u).", subHeader);
#endif
					return false;
				}

				for (auto x = 0; x < categorySize; ++x)
				{
					BYTE categorySubHeader;
					if (!Recv(sizeof(categorySubHeader), &categorySubHeader))
					{
#ifdef _DEBUG
						Tracenf("RecvItemShop -> cannot recv: categorySubHeader (subHeader: %u).", subHeader);
#endif
						return false;
					}

					BYTE categorySubSize;
					if (!Recv(sizeof(categorySubSize), &categorySubSize))
					{
#ifdef _DEBUG
						Tracenf("RecvItemShop -> cannot recv: categorySubSize (subHeader: %u).", subHeader);
#endif
						return false;
					}

					if (categorySubSize > 0)
					{
						for (auto k = 0; k < categorySubSize; ++k)
						{
							TIShopData shopData;
							if (!Recv(sizeof(shopData), &shopData))
							{
#ifdef _DEBUG
								Tracenf("RecvItemShop -> cannot recv: shopData (subHeader: %u).", subHeader);
#endif
								return false;
							}

#ifdef USE_ITEMSHOP_RENEWED
							PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopAppendItem",
													Py_BuildValue("(iiiiLiiiiLiL)",
													categoryIndex,
													categorySubHeader,
													shopData.id,
													shopData.itemVnum,
													shopData.itemPrice,
													shopData.discount,
													shopData.offerTime,
													shopData.topSellingIndex,
													shopData.addedTime,
													shopData.sellCount,
													shopData.maxSellCount,
													shopData.itemPriceJD));
#else
							PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopAppendItem",
													Py_BuildValue("(iiiiLiiiiLi)",
													categoryIndex,
													categorySubHeader,
													shopData.id,
													shopData.itemVnum,
													shopData.itemPrice,
													shopData.discount,
													shopData.offerTime,
													shopData.topSellingIndex,
													shopData.addedTime,
													shopData.sellCount,
													shopData.maxSellCount));
#endif
						}
					}
				}

				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ItemShopOpenMainPage",
										Py_BuildValue("()"));
			}

			return true;
		}
		default:
		{
#ifdef _DEBUG
			TraceError("RecvItemShop -> invalid subHeader: %u.", subHeader);
#endif
			return false;
		}
	}
}
#endif

#ifdef ENABLE_EVENT_MANAGER
bool CPythonNetworkStream::SendEventActivate(WORD eventID, bool bConfirm)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGEventManager packet;
	packet.header = HEADER_CG_EVENT_MANAGER;
	packet.subHeader = EVENT_MANAGER_ACTIVATE_REQUEST;
	packet.eventID = eventID;
	packet.bConfirm = bConfirm ? 1 : 0;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendEventPause(WORD eventID)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGEventManager packet;
	packet.header = HEADER_CG_EVENT_MANAGER;
	packet.subHeader = EVENT_MANAGER_PAUSE_REQUEST;
	packet.eventID = eventID;
	packet.bConfirm = 0;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendEventResume(WORD eventID)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGEventManager packet;
	packet.header = HEADER_CG_EVENT_MANAGER;
	packet.subHeader = EVENT_MANAGER_RESUME_REQUEST;
	packet.eventID = eventID;
	packet.bConfirm = 0;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvEventManager()
{
	TPacketGCEventManager p;
	if (!Recv(sizeof(TPacketGCEventManager), &p))
		return false;
	BYTE subHeader;
	if (!Recv(sizeof(BYTE), &subHeader))
		return false;
	if (subHeader == EVENT_MANAGER_LOAD)
	{
		BYTE dayCount;
		if (!Recv(sizeof(BYTE), &dayCount))
			return false;
		int serverTime;
		if (!Recv(sizeof(int), &serverTime))
			return false;
#ifdef ENABLE_EVENT_CALENDAR_MANAGER
		eventCalendar_Clear();
		eventCalendar_SetTimeOffset(serverTime);
#endif
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ClearEventManager", Py_BuildValue("()"));
		for (BYTE j = 0; j < dayCount; ++j)
		{
			BYTE dayIndex;
			if (!Recv(sizeof(BYTE), &dayIndex))
				return false;
			BYTE dayEventCount;
			if (!Recv(sizeof(BYTE), &dayEventCount))
				return false;
			if (dayEventCount > 0)
			{
				std::vector<TEventManagerData> m_vec;
				m_vec.resize(dayEventCount);
				if (!Recv(dayEventCount * sizeof(TEventManagerData), &m_vec[0]))
					return false;
				for (const auto& eventPtr : m_vec)
				{
#ifdef ENABLE_EVENT_CALENDAR_MANAGER
					eventCalendar_SetEvent(
						eventPtr.eventID,
						eventPtr.eventIndex,
						eventPtr.startTime,
						eventPtr.endTime,
						eventPtr.value[0],
						eventPtr.value[1],
						eventPtr.value[2],
						eventPtr.value[3],
						eventPtr.bActivable);
#endif
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AppendEvent", Py_BuildValue("(iiissiiiiiiiiiiis)", dayIndex, eventPtr.eventID, eventPtr.eventIndex, eventPtr.startTimeText, eventPtr.endTimeText, eventPtr.empireFlag, eventPtr.channelFlag, eventPtr.value[0], eventPtr.value[1], eventPtr.value[2], eventPtr.value[3], eventPtr.startTime - serverTime, eventPtr.endTime == 0 ? 0 : eventPtr.endTime - serverTime, eventPtr.eventStatus, eventPtr.bActivable ? 1 : 0, eventPtr.dwDuration, eventPtr.szExtraConfig));
				}
			}
		}
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshEventManager", Py_BuildValue("()"));
	}
	else if (subHeader == EVENT_MANAGER_EVENT_STATUS)
	{
		WORD eventID;
		if (!Recv(sizeof(WORD), &eventID))
			return false;
		bool eventStatus;
		if (!Recv(sizeof(bool), &eventStatus))
			return false;
		int endTime;
		if (!Recv(sizeof(int), &endTime))
			return false;
		char endTimeText[25];
		if (!Recv(sizeof(endTimeText), &endTimeText))
			return false;
		int serverTime;
		if (!Recv(sizeof(int), &serverTime))
			return false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshEventStatus", Py_BuildValue("(iiis)", eventID, eventStatus, endTime == 0 ? 0 : endTime - serverTime, endTimeText));
	}
	else if (subHeader == EVENT_MANAGER_ACTIVATE_CONFIRM)
	{
		WORD eventID;
		if (!Recv(sizeof(WORD), &eventID))
			return false;
		int eventDuration;
		if (!Recv(sizeof(int), &eventDuration))
			return false;
		int timeUntilReset;
		if (!Recv(sizeof(int), &timeUntilReset))
			return false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "EventActivateConfirm", Py_BuildValue("(iii)", eventID, eventDuration, timeUntilReset));
	}
	else if (subHeader == EVENT_MANAGER_ACTIVATE_RESULT)
	{
		BYTE result;
		if (!Recv(sizeof(BYTE), &result))
			return false;
		WORD eventID;
		if (!Recv(sizeof(WORD), &eventID))
			return false;
		int endTime;
		if (!Recv(sizeof(int), &endTime))
			return false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "EventActivateResult", Py_BuildValue("(iii)", result, eventID, endTime));
	}
	else if (subHeader == EVENT_MANAGER_ACCOUNT_ACTIVATIONS)
	{
		BYTE activationCount;
		if (!Recv(sizeof(BYTE), &activationCount))
			return false;
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ClearAccountEventActivations", Py_BuildValue("()"));
		for (BYTE i = 0; i < activationCount; ++i)
		{
			TAccountEventActivation activation;
			if (!Recv(sizeof(activation), &activation))
				return false;
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetAccountEventActivation", Py_BuildValue("(iiiii)", activation.eventID, activation.endTime, activation.duration, activation.bPaused ? 1 : 0, activation.remainingSeconds));
		}
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshEventManager", Py_BuildValue("()"));
	}
	return true;
}
#endif

#ifdef ENABLE_NEW_DETAILS_GUI
bool CPythonNetworkStream::RecvKillLOG()
{
	TPacketGCKillLOG log;
	if (!Recv(sizeof(TPacketGCKillLOG), &log))
		return false;
	CPythonPlayer::Instance().SetKillLOG(log.kill_log);
	//PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshCharacter", Py_BuildValue("()"));
	return true;
}
#endif

#ifdef ENABLE_EXCHANGE_LOG
bool CPythonNetworkStream::RecvExchangeLog()
{
	TPacketGCExchangeLog p;
	if (!Recv(sizeof(TPacketGCExchangeLog), &p))
		return false;
	BYTE subHeader;
	if (!Recv(sizeof(BYTE), &subHeader))
		return false;

	if (subHeader == SUB_EXCHANGELOG_LOAD)
	{

		char playerCode[19];
		if (!Recv(sizeof(playerCode), &playerCode))
			return false;


		bool isNeedClean;
		if (!Recv(sizeof(bool), &isNeedClean))
			return false;


		WORD logCount;
		if (!Recv(sizeof(WORD), &logCount))
			return false;


		if (isNeedClean)
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ExchangeLogClear", Py_BuildValue("(s)", playerCode));


		for (DWORD j = 0; j < logCount; ++j)
		{
			DWORD logID;
			if (!Recv(sizeof(DWORD), &logID))
				return false;
			TExchangeLog logData;
			if (!Recv(sizeof(TExchangeLog), &logData))
				return false;
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ExchangeLogAppend", Py_BuildValue("(isLssLss)", logID, logData.owner, logData.ownerGold, logData.ownerIP, logData.target, logData.targetGold, logData.targetIP, logData.date));
		}
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ExchangeLogRefresh", Py_BuildValue("(i)", 0));
	}
	else if (subHeader == SUB_EXCHANGELOG_LOAD_ITEM)
	{
		WORD logItemCount;
		if (!Recv(sizeof(WORD), &logItemCount))
			return false;
		DWORD logID;
		if (!Recv(sizeof(DWORD), &logID))
			return false;
		if (logItemCount)
		{
			std::vector<TExchangeLogItem> m_vecLogItems;
			m_vecLogItems.resize(logItemCount);
			if (!Recv(logItemCount * sizeof(TExchangeLogItem), m_vecLogItems.data()))
				return false;
			for (DWORD j = 0; j < m_vecLogItems.size(); ++j)
			{
				const TExchangeLogItem& logItem = m_vecLogItems[j];
				PyObject* poSockets = PyList_New(0);
				for (DWORD x = 0; x < ITEM_SOCKET_SLOT_MAX_NUM; ++x)
					PyList_Append(poSockets, PyInt_FromLong(logItem.alSockets[x]));
				PyObject* poAttrType = PyList_New(0);
				PyObject* poAttrValue = PyList_New(0);
				for (DWORD x = 0; x < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++x)
				{
					PyList_Append(poAttrType, PyInt_FromLong(logItem.aAttr[x].bType));
					PyList_Append(poAttrValue, PyInt_FromLong(logItem.aAttr[x].sValue));
				}
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ExchangeLogItemAppend", Py_BuildValue("(iiiiOOOi)", logID, logItem.pos, logItem.vnum, logItem.count, poSockets, poAttrType, poAttrValue, logItem.isOwnerItem));

				Py_DECREF(poSockets);
				Py_DECREF(poAttrType);
				Py_DECREF(poAttrValue);
			}
		}
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "ExchangeLogRefresh", Py_BuildValue("(i)", logID));
	}
	return true;
}
#endif

#ifdef ENABLE_MINI_GAME_CATCH_KING
bool CPythonNetworkStream::SendMiniGameCatchKingStart(int ibetNumber)
{
	TPacketCGMiniGameCatchKing kMiniGamePacket;
	kMiniGamePacket.wSize = sizeof(TPacketCGMiniGameCatchKing) + sizeof(TSubPacketCGMiniGameCatchKingStart);
	kMiniGamePacket.bSubheader = SUBHEADER_CG_CATCH_KING_START;

	TSubPacketCGMiniGameCatchKingStart kMiniGameSubPacket;
	kMiniGameSubPacket.betNumber = static_cast<uint8_t>(ibetNumber);

	if (!Send(sizeof(TPacketCGMiniGameCatchKing), &kMiniGamePacket))
		return false;

	if (!Send(sizeof(TSubPacketCGMiniGameCatchKingStart), &kMiniGameSubPacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendMiniGameCatchKingDeckCardClick()
{
	TPacketCGMiniGameCatchKing kMiniGamePacket;
	kMiniGamePacket.wSize = sizeof(TPacketCGMiniGameCatchKing);
	kMiniGamePacket.bSubheader = SUBHEADER_CG_CATCH_KING_DECKCARD_CLICK;

	if (!Send(sizeof(TPacketCGMiniGameCatchKing), &kMiniGamePacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendMiniGameCatchKingFieldCardClick(int icardNumber)
{
	TPacketCGMiniGameCatchKing kMiniGamePacket;
	kMiniGamePacket.wSize = sizeof(TPacketCGMiniGameCatchKing) + sizeof(TSubPacketCGMiniGameCatchKingFieldCardClick);
	kMiniGamePacket.bSubheader = SUBHEADER_CG_CATCH_KING_FIELDCARD_CLICK;

	TSubPacketCGMiniGameCatchKingFieldCardClick kMiniGameSubPacket;
	kMiniGameSubPacket.cardNumber = static_cast<uint8_t>(icardNumber);

	if (!Send(sizeof(TPacketCGMiniGameCatchKing), &kMiniGamePacket))
		return false;

	if (!Send(sizeof(TSubPacketCGMiniGameCatchKingFieldCardClick), &kMiniGameSubPacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendMiniGameCatchKingReward()
{
	TPacketCGMiniGameCatchKing kMiniGamePacket;
	kMiniGamePacket.wSize = sizeof(TPacketCGMiniGameCatchKing);
	kMiniGamePacket.bSubheader = SUBHEADER_CG_CATCH_KING_REWARD;

	if (!Send(sizeof(TPacketCGMiniGameCatchKing), &kMiniGamePacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvMiniGameCatchKingPacket()
{
	TPacketGCMiniGameCatchKing kMiniGamePacket;
	if (!Recv(sizeof(TPacketGCMiniGameCatchKing), &kMiniGamePacket))
	{
		Tracef("MiniGame Packet Error SubHeader %u\n", kMiniGamePacket.bSubheader);
		return false;
	}

	int iPacketSize = int(kMiniGamePacket.wSize) - sizeof(TPacketGCMiniGameCatchKing);

	switch (kMiniGamePacket.bSubheader)
	{
	case SUBHEADER_GC_CATCH_KING_EVENT_INFO:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCCatchKingEventInfo kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCCatchKingEventInfo) == 0 && "MINI_GAME_RUMI_CARD_REWARD");
			if (!Recv(sizeof(TSubPacketGCCatchKingEventInfo), &kSubPacket))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameCatchKingEvent", Py_BuildValue("(b)", kSubPacket.bIsEnable));
		}
		else
			TraceError(" RecvMiniGamePacket Error 0x040%uBEBC1", kMiniGamePacket.bSubheader);
		break;
	}

	case SUBHEADER_GC_CATCH_KING_START:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCCatchKingStart kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCCatchKingStart) == 0 && "MINI_GAME_RUMI_CARD_REWARD");
			if (!Recv(sizeof(TSubPacketGCCatchKingStart), &kSubPacket))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameCatchKingEventStart", Py_BuildValue("(i)", kSubPacket.dwBigScore));
		}
		else
			TraceError(" RecvMiniGamePacket Error 0x040%uBEBC2", kMiniGamePacket.bSubheader);
		break;
	}

	case SUBHEADER_GC_CATCH_KING_SET_CARD:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCCatchKingSetCard kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCCatchKingSetCard) == 0 && "MINI_GAME_RUMI_CARD_REWARD");
			if (!Recv(sizeof(TSubPacketGCCatchKingSetCard), &kSubPacket))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameCatchKingSetHandCard", Py_BuildValue("(i)", kSubPacket.bCardInHand));
		}
		else
			TraceError(" RecvMiniGamePacket Error 0x040%uBEBC3", kMiniGamePacket.bSubheader);
		break;
	}

	case SUBHEADER_GC_CATCH_KING_RESULT_FIELD:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCCatchKingResult kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCCatchKingResult) == 0 && "MINI_GAME_RUMI_CARD_REWARD");
			if (!Recv(sizeof(TSubPacketGCCatchKingResult), &kSubPacket))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameCatchKingResultField", Py_BuildValue("(iiiibbbb)",
				kSubPacket.dwPoints, kSubPacket.bRowType, kSubPacket.bCardPos, kSubPacket.bCardValue,
				kSubPacket.bKeepFieldCard, kSubPacket.bDestroyHandCard, kSubPacket.bGetReward, kSubPacket.bIsFiveNearBy));
		}
		else
			TraceError(" RecvMiniGamePacket Error 0x040%uBEBC4", kMiniGamePacket.bSubheader);
		break;
	}

	case SUBHEADER_GC_CATCH_KING_SET_END_CARD:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCCatchKingSetEndCard kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCCatchKingSetEndCard) == 0 && "MINI_GAME_RUMI_CARD_REWARD");
			if (!Recv(sizeof(TSubPacketGCCatchKingSetEndCard), &kSubPacket))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameCatchKingSetEndCard", Py_BuildValue("(ii)", kSubPacket.bCardPos, kSubPacket.bCardValue));
		}
		else
			TraceError(" RecvMiniGamePacket Error 0x040%uBEBC5", kMiniGamePacket.bSubheader);
		break;
	}

	case SUBHEADER_GC_CATCH_KING_REWARD:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCCatchKingReward kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCCatchKingReward) == 0 && "MINI_GAME_RUMI_CARD_REWARD");
			if (!Recv(sizeof(TSubPacketGCCatchKingReward), &kSubPacket))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "MiniGameCatchKingReward", Py_BuildValue("(i)", kSubPacket.bReturnCode));
		}
		else
			TraceError(" RecvMiniGamePacket Error 0x040%uBEBC6", kMiniGamePacket.bSubheader);
		break;
	}
	}

	return true;
}

bool CPythonNetworkStream::SendOpenCatchKing()
{
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "StartCatchKing", Py_BuildValue("()"));
	return true;
}
#endif

#ifdef __BUFFI_SUPPORT__
bool CPythonNetworkStream::RecvBuffiSkill()
{
	TPacketGCBuffiSkill p;
	if (!Recv(sizeof(TPacketGCBuffiSkill), &p))
	{
		Tracen("CPythonNetworkStream::RecvBuffiSkill - PACKET READ ERROR");
		return false;
	}
	CInstanceBase* pkTarget = CPythonCharacterManager::Instance().GetInstancePtr(p.dwTargetVID);
	CInstanceBase* pkInstance = CPythonCharacterManager::Instance().GetInstancePtr(p.dwVID);
	if (pkInstance && pkTarget)
	{
		const DWORD dwSkillIndex = p.dwSkillIdx;
		CPythonSkill::TSkillData* pSkillData;
		if (CPythonSkill::Instance().GetSkillData(dwSkillIndex, &pSkillData))
		{
			DWORD value = 0;
			if (p.bLevel > 39)
				value = 3;
			else if (p.bLevel > 30)
				value = 2;
			else if (p.bLevel > 17)
				value = 1;
			//CPythonPlayer::Instance().__ProcessEnemySkillTargetRange(*pkInstance, *pkTarget, *pSkillData, dwSkillIndex);//
			pkInstance->NEW_LookAtDestInstance(*pkTarget);
			if (!pkInstance->NEW_UseSkill(dwSkillIndex, pSkillData->GetSkillMotionIndex(value), 1, false))
				Tracenf("CPythonNetworkStream::RecvBuffiSkill(%d) - pkInstance->NEW_UseSkill - ERROR", dwSkillIndex);
		}
	}
	return true;
}
#endif

#ifdef USE_CAPTCHA_SYSTEM
bool CPythonNetworkStream::RecvCaptcha()
{
    TPacketGCCaptcha p;
    if (!Recv(sizeof(p), &p))
    {
        return false;
    }

    if (p.code == 0 && p.limit == 0)
    {
        CPythonApplication::Instance().SetWindowInvisible(false);
    }
    else
    {
        if (p.code > 0 && CPythonApplication::Instance().SaveImage("c.bmp", p.code) == true)
        {
            CPythonApplication::Instance().SetWindowInvisible(true);
        }
    }

    PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
                            "BINARY_RecvCaptcha",
                            Py_BuildValue("(ii)",
                            p.code > 0 ? -1 : 0,
                            p.limit));

    return true;
}

bool CPythonNetworkStream::SendCaptcha(uint16_t code)
{
    TPacketCGCaptcha p;
    p.bHeader = HEADER_CG_CAPTCHA;
    p.code = code;

    if (!Send(sizeof(p), &p))
    {
        return false;
    }

    return SendSequence();
}

void CPythonNetworkStream::RecvCloseClient()
{
    SetOffLinePhase();
    Disconnect();

    CPythonApplication::Instance().Exit();
}
#endif
#ifdef ENABLE_AURA_SYSTEM
bool CPythonNetworkStream::RecvAuraPacket()
{
	TPacketGCAura kAuraPacket;
	if (!Recv(sizeof(TPacketGCAura), &kAuraPacket))
	{
		Tracef("Aura Packet Error SubHeader %u\n", kAuraPacket.bSubHeader);
		return false;
	}

	int iPacketSize = int(kAuraPacket.wSize) - sizeof(TPacketGCAura);

	switch (kAuraPacket.bSubHeader)
	{
	case AURA_SUBHEADER_GC_OPEN:
	case AURA_SUBHEADER_GC_CLOSE:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCAuraOpenClose kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCAuraOpenClose) == 0 && "AURA_SUBHEADER_GC_OPENCLOSE");
			if (!Recv(sizeof(TSubPacketGCAuraOpenClose), &kSubPacket))
				return false;

			if (kAuraPacket.bSubHeader == AURA_SUBHEADER_GC_OPEN)
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AuraWindowOpen", Py_BuildValue("(i)", kSubPacket.bAuraWindowType));

			else if (kAuraPacket.bSubHeader == AURA_SUBHEADER_GC_CLOSE)
			{
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "AuraWindowClose", Py_BuildValue("()"));
				CPythonPlayer::instance().DelAuraItemData(AURA_SLOT_MAIN);
				CPythonPlayer::instance().DelAuraItemData(AURA_SLOT_SUB);
				CPythonPlayer::instance().DelAuraItemData(AURA_SLOT_RESULT);
			}

			CPythonPlayer::instance().SetAuraRefineWindowOpen(kSubPacket.bAuraWindowType);
		}
		else
			TraceError(" RecvAuraPacket Error 0x04100%u0F", kAuraPacket.bSubHeader);

		break;
	}
	case AURA_SUBHEADER_GC_SET_ITEM:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCAuraSetItem kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCAuraSetItem) == 0 && "AURA_SUBHEADER_GC_SET_ITEM");
			if (!Recv(sizeof(TSubPacketGCAuraSetItem), &kSubPacket))
				return false;

			TItemData kItemData;
			kItemData.vnum = kSubPacket.pItem.vnum;
			kItemData.count = kSubPacket.pItem.count;
			for (int iSocket = 0; iSocket < ITEM_SOCKET_SLOT_MAX_NUM; ++iSocket)
				kItemData.alSockets[iSocket] = kSubPacket.pItem.alSockets[iSocket];
			for (int iAttr = 0; iAttr < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++iAttr)
				kItemData.aAttr[iAttr] = kSubPacket.pItem.aAttr[iAttr];

			if (kSubPacket.Cell.IsValidCell() && !kSubPacket.Cell.IsEquipCell())
				CPythonPlayer::instance().SetActivatedAuraSlot(BYTE(kSubPacket.AuraCell.cell), kSubPacket.Cell);

			CPythonPlayer::instance().SetAuraItemData(BYTE(kSubPacket.AuraCell.cell), kItemData);
		}
		else
			TraceError(" RecvAuraPacket Error 0x040%uBABE", kAuraPacket.bSubHeader);

		break;
	}
	case AURA_SUBHEADER_GC_CLEAR_SLOT:
	{
		if (iPacketSize > 0)
		{
			TSubPacketGCAuraClearSlot kSubPacket;
			assert(iPacketSize % sizeof(TSubPacketGCAuraClearSlot) == 0 && "AURA_SUBHEADER_GC_CLEAR_SLOT");
			if (!Recv(sizeof(TSubPacketGCAuraClearSlot), &kSubPacket))
				return false;

			CPythonPlayer::instance().DelAuraItemData(kSubPacket.bAuraSlotPos);
		}
		else
			TraceError(" RecvAuraPacket Error 0x04FF0%uAA", kAuraPacket.bSubHeader);

		break;
	}
	case AURA_SUBHEADER_GC_CLEAR_ALL:
	{
		CPythonPlayer::instance().DelAuraItemData(AURA_SLOT_MAIN);
		CPythonPlayer::instance().DelAuraItemData(AURA_SLOT_SUB);
		CPythonPlayer::instance().DelAuraItemData(AURA_SLOT_RESULT);
		break;
	}
	case AURA_SUBHEADER_GC_CLEAR_RIGHT:
	{
		if (iPacketSize == 0)
			CPythonPlayer::instance().DelAuraItemData(AURA_SLOT_SUB);
		else
			TraceError("invalid packet size %d", iPacketSize);
		break;
	}
	case AURA_SUBHEADER_GC_REFINE_INFO:
	{
		if (iPacketSize > 0)
		{
			for (size_t i = 0; iPacketSize > 0; ++i)
			{
				assert(iPacketSize % sizeof(TSubPacketGCAuraRefineInfo) == 0 && "AURA_SUBHEADER_GC_REFINE_INFO");
				TSubPacketGCAuraRefineInfo kSubPacket;
				if (!Recv(sizeof(TSubPacketGCAuraRefineInfo), &kSubPacket))
					return false;

				CPythonPlayer::instance().SetAuraRefineInfo(kSubPacket.bAuraRefineInfoType, kSubPacket.bAuraRefineInfoLevel, kSubPacket.bAuraRefineInfoExpPercent);
				iPacketSize -= sizeof(TSubPacketGCAuraRefineInfo);
			}

		}
		else
			TraceError(" RecvAuraPacket Error 0x04000%FF", kAuraPacket.bSubHeader);

		break;
	}
	}

	__RefreshInventoryWindow();

	return true;
}

bool CPythonNetworkStream::SendAuraRefineCheckIn(TItemPos InventoryCell, TItemPos AuraCell, BYTE byAuraRefineWindowType)
{
	__PlayInventoryItemDropSound(InventoryCell);

	TPacketCGAura kAuraPacket;
	kAuraPacket.wSize = sizeof(TPacketCGAura) + sizeof(TSubPacketCGAuraRefineCheckIn);
	kAuraPacket.bSubHeader = AURA_SUBHEADER_CG_REFINE_CHECKIN;

	TSubPacketCGAuraRefineCheckIn kAuraSubPacket;
	kAuraSubPacket.ItemCell = InventoryCell;
	kAuraSubPacket.AuraCell = AuraCell;
	kAuraSubPacket.byAuraRefineWindowType = byAuraRefineWindowType;

	if (!Send(sizeof(TPacketCGAura), &kAuraPacket))
		return false;

	if (!Send(sizeof(TSubPacketCGAuraRefineCheckIn), &kAuraSubPacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendAuraRefineCheckOut(TItemPos AuraCell, BYTE byAuraRefineWindowType)
{
	TPacketCGAura kAuraPacket;
	kAuraPacket.wSize = sizeof(TPacketCGAura) + sizeof(TSubPacketCGAuraRefineCheckOut);
	kAuraPacket.bSubHeader = AURA_SUBHEADER_CG_REFINE_CHECKOUT;

	TSubPacketCGAuraRefineCheckOut kAuraSubPacket;
	kAuraSubPacket.AuraCell = AuraCell;
	kAuraSubPacket.byAuraRefineWindowType = byAuraRefineWindowType;

	if (!Send(sizeof(TPacketCGAura), &kAuraPacket))
		return false;

	if (!Send(sizeof(TSubPacketCGAuraRefineCheckOut), &kAuraSubPacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendAuraRefineAccept(BYTE byAuraRefineWindowType)
{
	TPacketCGAura kAuraPacket;
	kAuraPacket.wSize = sizeof(TPacketCGAura) + sizeof(TSubPacketCGAuraRefineAccept);
	kAuraPacket.bSubHeader = AURA_SUBHEADER_CG_REFINE_ACCEPT;

	TSubPacketCGAuraRefineAccept kAuraSubPacket;
	kAuraSubPacket.byAuraRefineWindowType = byAuraRefineWindowType;

	if (!Send(sizeof(TPacketCGAura), &kAuraPacket))
		return false;

	if (!Send(sizeof(TSubPacketCGAuraRefineAccept), &kAuraSubPacket))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendAuraRefineCancel()
{
	TPacketCGAura kAuraPacket;
	kAuraPacket.wSize = sizeof(TPacketCGAura);
	kAuraPacket.bSubHeader = AURA_SUBHEADER_CG_REFINE_CANCEL;

	if (!Send(sizeof(TPacketCGAura), &kAuraPacket))
		return false;

	return SendSequence();
}
#endif

#ifdef USE_CURRENCY_EXCHANGE
bool CPythonNetworkStream::SendCurrencyExchange(const long long exchangeAmount, const uint8_t exchangeType)
{
	if (!__CanActMainInstance(true))
	{
		return true;
	}

	if (exchangeType >= SUBHEADER_CURRENCY_EXCHANGE_MAX)
	{
		return true;
	}

	TPacketCGCurrencyExchange p;
	p.bHeader = HEADER_CG_CURRENCY_EXCHANGE;
	p.bSubHeader = exchangeType;
	p.llAmount = exchangeAmount;

	if (!Send(sizeof(TPacketCGCurrencyExchange), &p))
	{
		TraceError("Cannot send: TPacketCGCurrencyExchange.");
		return false;
	}

	return SendSequence();
}
#endif

#ifdef ENABLE_ACCUMULATE_DAMAGE_DISPLAY
bool CPythonNetworkStream::RecvHitCountInfo()
{
	TPacketGCHitCountInfo hitCountPacket;
	if (!Recv(sizeof(hitCountPacket), &hitCountPacket))
		return false;

	CPythonPlayer::Instance().SetAccumulateDamage(hitCountPacket.dwVid, hitCountPacket.dwCount);

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshAccumulateCount", Py_BuildValue("(i)", hitCountPacket.dwVid));

	return true;
}
#endif

#if defined(__BL_BATTLE_ROYALE__)
bool CPythonNetworkStream::RecvBattleRoyale()
{
	TPacketGCBattleRoyale p;

	if (!Peek(sizeof(p), &p))
		return false;

	if (!Peek(p.size))
		return false;

	Recv(sizeof(p));

	switch (p.subheader)
	{
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_INSERT_APPLICANT:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii)", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_MINI_GAME, p.subheader));
		return true;
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_REMOVE_APPLICANT:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii)", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_MINI_GAME, p.subheader));
		return true;
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_STARTABLE:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii)", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_MINI_GAME, p.subheader));
		return true;
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_ENTRY_CLOSED:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii)", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_MINI_GAME, p.subheader));
		return true;
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_START:
		PythonBattleRoyaleManager::Instance().SetPlaying(true);
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii)", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_MINI_GAME, p.subheader));
		return true;
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_EXIT:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii)", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_MINI_GAME, p.subheader));
		PythonBattleRoyaleManager::Instance().BATTLE_ROYALE_Unknown_6();
		return true;
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_OPEN_KILL_INFO:
	{
		bool bOpen;
		if (!Recv(sizeof(bOpen), &bOpen))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii(b))", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_BATTLE_ROYALE_INTERFACE, p.subheader, bOpen));
		return true;
	}
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_KILL_INFO:
	{
		uint32_t uAliveCount;
		if (!Recv(sizeof(uAliveCount), &uAliveCount))
			return false;

		uint32_t uKillCount;
		if (!Recv(sizeof(uKillCount), &uKillCount))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii(ii))", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_BATTLE_ROYALE_INTERFACE, p.subheader, uAliveCount, uKillCount));
		return true;
	}
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_DEAD:
	{
		uint8_t bPersonalRank;
		if (!Recv(sizeof(bPersonalRank), &bPersonalRank))
			return false;
		
		char szKillerName[CHARACTER_NAME_MAX_LEN + 1];
		if (!Recv(sizeof(szKillerName), &szKillerName))
			return false;
		
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii(si))", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_BATTLE_ROYALE_INTERFACE, p.subheader, szKillerName, bPersonalRank));
		return true;
	}
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_WHITE_CIRCLE:
	{
		int iX;
		if (!Recv(sizeof(iX), &iX))
			return false;

		int iY;
		if (!Recv(sizeof(iY), &iY))
			return false;

		int iRadius;
		if (!Recv(sizeof(iRadius), &iRadius))
			return false;

		PythonBattleRoyaleManager::Instance().SetWhiteCirclePos(iX, iY, iRadius);
		return true;
	}
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_RED_CIRCLE:
	{
		int iX;
		if (!Recv(sizeof(iX), &iX))
			return false;

		int iY;
		if (!Recv(sizeof(iY), &iY))
			return false;

		int iRadius;
		if (!Recv(sizeof(iRadius), &iRadius))
			return false;

		PythonBattleRoyaleManager::Instance().SetRedCirclePos(iX, iY, iRadius);
		return true;
	}
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_SHRINK:
	{
		int iTime;
		if (!Recv(sizeof(iTime), &iTime))
			return false;

		PythonBattleRoyaleManager::Instance().Shrink(iTime);
		return true;
	}
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_UNKNOWN:
		PythonBattleRoyaleManager::Instance().BATTLE_ROYALE_Unknown_5();
		return true;
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_WINNER:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii)", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_BATTLE_ROYALE_INTERFACE, p.subheader));
		return true;
	case PythonBattleRoyaleManager::BATTLE_ROYALE_GC_HAS_REWARD:
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BattleRoyaleProcess", Py_BuildValue("(ii)", PythonBattleRoyaleManager::BATTLE_ROYALE_GC_PROCESS_CATEGORY_MINI_GAME, p.subheader));
		return true;
	}

	return false;
}

bool CPythonNetworkStream::SendBattleRoyaleApplication()
{
	TPacketCGBattleRoyale p;
	p.header = HEADER_CG_BATTLE_ROYALE;
	p.subheader = PythonBattleRoyaleManager::BATTLE_ROYALE_CG_APPLICATION;
	p.arg = false;

	if (!Send(sizeof(p), &p))
	{
		Tracen("CPythonNetworkStream::SendBattleRoyaleApplication Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendBattleRoyaleApplicationCancel()
{
	TPacketCGBattleRoyale p;
	p.header = HEADER_CG_BATTLE_ROYALE;
	p.subheader = PythonBattleRoyaleManager::BATTLE_ROYALE_CG_APPLICATION_CANCEL;
	p.arg = false;

	if (!Send(sizeof(p), &p))
	{
		Tracen("CPythonNetworkStream::SendBattleRoyaleApplicationCancel Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendBattleRoyaleExit()
{
	TPacketCGBattleRoyale p;
	p.header = HEADER_CG_BATTLE_ROYALE;
	p.subheader = PythonBattleRoyaleManager::BATTLE_ROYALE_CG_EXIT;
	p.arg = false;

	if (!Send(sizeof(p), &p))
	{
		Tracen("CPythonNetworkStream::SendBattleRoyaleExit Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendBattleRoyaleRanking()
{
	TPacketCGBattleRoyale p;
	p.header = HEADER_CG_BATTLE_ROYALE;
	p.subheader = PythonBattleRoyaleManager::BATTLE_ROYALE_CG_RANKING;
	p.arg = false;

	if (!Send(sizeof(p), &p))
	{
		Tracen("CPythonNetworkStream::SendBattleRoyaleRanking Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendBattleRoyaleStart(bool bUseSpecialItem)
{
	TPacketCGBattleRoyale p;
	p.header = HEADER_CG_BATTLE_ROYALE;
	p.subheader = PythonBattleRoyaleManager::BATTLE_ROYALE_CG_START;
	p.arg = bUseSpecialItem;

	if (!Send(sizeof(p), &p))
	{
		Tracen("CPythonNetworkStream::SendBattleRoyaleStart Error");
		return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendBattleRoyaleClaimReward()
{
	TPacketCGBattleRoyale p;
	p.header = HEADER_CG_BATTLE_ROYALE;
	p.subheader = PythonBattleRoyaleManager::BATTLE_ROYALE_CG_CLAIM_REWARD;
	p.arg = 0;

	if (!Send(sizeof(p), &p))
	{
		TraceError("CPythonNetworkStream::SendBattleRoyaleClaimReward Error");
		return false;
	}

	return SendSequence();
}
#endif

#ifdef ENABLE_AFK_SYSTEM
bool CPythonNetworkStream::SendAfkPacket(BYTE bSubHeader, BYTE bValue)
{
	TPacketCGAfk p;
	p.bHeader = HEADER_CG_AFK;
	p.bSubHeader = bSubHeader;
	p.bValue = bValue;

	if (!Send(sizeof(p), &p))
	{
		Tracen("CPythonNetworkStream::SendAfkPacket Error");
		return false;
	}

	return SendSequence();
}
#endif

#if defined(ENABLE_VOICE_CHAT)
bool CPythonNetworkStream::RecvVoiceChatPacket()
{
	static auto& rkVoice = VoiceChat::Instance();
	TVoiceChatPacket packet{};

	if (!Recv(sizeof(packet), &packet))
	{
		TraceError("FAILED TO RECEIVE VOICE CHAT PACKET");
		return false;
	}

	if (packet.dataSize > VOICE_CHAT_MAX_DATA_SIZE)
	{
		TraceError("RecvVoiceChatPacket: invalid dataSize %u", packet.dataSize);
		return false;
	}

	const uint32_t bufSize = VOICE_CHAT_MAX_DATA_SIZE;
	static std::vector<char> buf(bufSize, 0/*silence*/);
	if (packet.dataSize > buf.size())
	{
		TraceError("RecvVoiceChatPacket: invalid dataSize %u", packet.dataSize);
		return false;
	}

	if (!Recv(packet.dataSize, buf.data()))
	{
		TraceError("FAILED TO RECEIVE AUDIO DATA! size %u, recvBufSize %d(out %d, in %d, max %d)",
			packet.dataSize, GetRecvBufferSize(), m_recvBufOutputPos, m_recvBufInputPos, m_recvBufSize);
		return false;
	}

	if (auto inst = CPythonCharacterManager::Instance().GetInstancePtr(packet.vid))
	{
		inst->AttachSpecialEffect(CInstanceBase::EFFECT_VOICE_CHAT);
	}

	rkVoice.OnRecvVoiceChatPacket(packet, buf.data());
	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_OnVoice",
		Py_BuildValue("(si)", packet.name, packet.type));

	return true;
}
#endif

#ifdef USE_CRYSTAL_SYSTEM
bool CPythonNetworkStream::SendShardCraft(const uint8_t bSubHeader,
					int32_t iSourceSlot/* = -1*/,
					int32_t iTargetSlot/* = -1*/)
{
	switch (bSubHeader)
	{
		case SUBHEADER_SHARD_CRAFT_CLOSE:
		case SUBHEADER_SHARD_CRAFT_REFINE:
		{
			TPacketCGShardCraft p;
			p.bHeader = HEADER_CG_SHARD_CRAFT;
			p.bSubHeader = bSubHeader;

			if (!Send(sizeof(p), &p))
			{
				TraceError("SendShardCraft >> cannot be sended: subHeader (%u).", bSubHeader);
				return false;
			}

			return SendSequence();
		}
		case SUBHEADER_SHARD_CRAFT_ADD:
		{
			TPacketCGShardCraft p;
			p.bHeader = HEADER_CG_SHARD_CRAFT;
			p.bSubHeader = bSubHeader;

			TShardCraftAdd p2;
			p2.iSourceSlot = iSourceSlot;
			p2.iTargetSlot = iTargetSlot;

			if (!Send(sizeof(p), &p))
			{
				TraceError("SendShardCraft >> cannot be sended: subHeader (%u) (1).", bSubHeader);
				return false;
			}

			if (!Send(sizeof(p2), &p2))
			{
				TraceError("SendShardCraft >> cannot be sended: subHeader (%u) (2).", bSubHeader);
				return false;
			}

			return SendSequence();
		}
		case SUBHEADER_SHARD_CRAFT_OUT:
		{
			TPacketCGShardCraft p;
			p.bHeader = HEADER_CG_SHARD_CRAFT;
			p.bSubHeader = bSubHeader;

			TShardCraftOut p2;
			p2.iTargetSlot = iTargetSlot;

			if (!Send(sizeof(p), &p))
			{
				TraceError("SendShardCraft >> cannot be sended: subHeader (%u) (1).", bSubHeader);
				return false;
			}

			if (!Send(sizeof(p2), &p2))
			{
				TraceError("SendShardCraft >> cannot be sended: subHeader (%u) (2).", bSubHeader);
				return false;
			}

			return SendSequence();
		}
		default:
		{
			TraceError("SendShardCraft >> invalid subHeader (%u).", bSubHeader);
			return false;
		}
	}
}

bool CPythonNetworkStream::RecvShardCraft()
{
	TPacketGCShardCraft p;

	if (!Recv(sizeof(p), &p))
	{
		TraceError("RecvShardCraft >> cannot recv TPacketGCShardCraft.");
		return false;
	}

	switch (p.bSubHeader)
	{
		case SUBHEADER_SHARD_CRAFT_OPEN:
		{
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
									"BINARY_OpenShardCraft",
									Py_BuildValue("()"));

			break;
		}
		case SUBHEADER_SHARD_CRAFT_CLOSE:
		{
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
									"BINARY_CloseShardCraft",
									Py_BuildValue("()"));

			break;
		}
		case SUBHEADER_SHARD_CRAFT_ADD:
		{
			WORD wSize = p.wSize;
			wSize -= sizeof(p);

			if (wSize < sizeof(TShardCraftAdd))
			{
				TraceError("RecvShardCraft >> invalid size: left %u, total %u.", p.wSize, wSize);
				return false;
			}

			TShardCraftAdd p2;

			if (!Recv(sizeof(p2), &p2))
			{
				TraceError("RecvShardCraft >> cannot recv TShardCraftAdd.");
				return false;
			}

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
									"BINARY_AddShardCraft",
									Py_BuildValue("(ii)",
									p2.iSourceSlot,
									p2.iTargetSlot));

			break;
		}
		case SUBHEADER_SHARD_CRAFT_OUT:
		{
			WORD wSize = p.wSize;
			wSize -= sizeof(p);

			if (wSize < sizeof(TShardCraftOut))
			{
				TraceError("RecvShardCraft >> invalid size: left %u, total %u.", p.wSize, wSize);
				return false;
			}

			TShardCraftOut p2;

			if (!Recv(sizeof(p2), &p2))
			{
				TraceError("RecvShardCraft >> cannot recv TShardCraftOut.");
				return false;
			}

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
									"BINARY_OutShardCraft",
									Py_BuildValue("(i)",
									p2.iTargetSlot));

			break;
		}
		case SUBHEADER_SHARD_CRAFT_OUT_ALL:
		{
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME],
									"BINARY_OutAllShardCraft",
									Py_BuildValue("()"));

			break;
		}
		default:
		{
			TraceError("RecvShardCraft >> invalid subHeader %u.", p.bSubHeader);
			return false;
		}
	}

	return true;
}
#endif

#ifdef ENABLE_HUNTING_SYSTEM
bool CPythonNetworkStream::SendHuntingAction(BYTE bAction, DWORD dValue)
{
	if (!__CanActMainInstance())
		return true;

	TPacketGCHuntingAction packet;
	packet.bHeader = HEADER_CG_SEND_HUNTING_ACTION;
	packet.bAction = bAction;
	packet.dValue = dValue;

	if (!Send(sizeof(TPacketGCHuntingAction), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvHuntingOpenWindowMain()
{
	TPacketGCOpenWindowHuntingMain packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_OpenHuntingWindowMain", Py_BuildValue("(iiiiiiiiiiiiii)", 
		packet.dLevel, packet.dMonster, packet.dCurCount, packet.dDestCount, packet.dMoneyMin, packet.dMoneyMax, packet.dExpMin, packet.dExpMax, 
		packet.dItem1, packet.dItemCount1, packet.dItem2, packet.dItemCount2, packet.dItem3, packet.dItemCount3
	));

	return true;
}

bool CPythonNetworkStream::RecvHuntingOpenWindowSelect()
{
	TPacketGCOpenWindowHuntingSelect packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_OpenHuntingWindowSelect", Py_BuildValue("(iiiiiiiiii)",
		packet.dLevel, packet.bType, packet.dMonster, packet.dCount, packet.dMoneyMin, packet.dMoneyMax, packet.dExpMin, packet.dExpMax, packet.dRaceItem, packet.dRaceItemCount
	));

	return true;
}

bool CPythonNetworkStream::RecvHuntingOpenWindowReward()
{
	TPacketGCOpenWindowReward packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_OpenHuntingWindowReward", Py_BuildValue("(iiiiiii)", packet.dLevel, packet.dReward, packet.dRewardCount, packet.dRandomReward, packet.dRandomRewardCount, packet.dMoney, packet.bExp ));

	return true;
}

bool CPythonNetworkStream::RecvHuntingUpdate()
{
	TPacketGCUpdateHunting packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_UpdateHuntingMission", Py_BuildValue("(i)", packet.dCount));

	return true;
}

bool CPythonNetworkStream::RecvHuntingRandomItems()
{
	TPacketGCReciveRandomItems packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_HuntingReciveRandomItem", Py_BuildValue("(iii)", packet.bWindow, packet.dItemVnum, packet.dItemCount));

	return true;
}
#endif

#ifdef ENABLE_HORSE_REWORK
bool CPythonNetworkStream::RecvHorseManagerPacket()
{
	TPacketGCHorseManager packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	CPythonHorseMgr::Instance().RecvHorsePacket(&packet);

	switch (packet.bSubHeader)
	{
		case HORSE_SUBHEADER_GC_OPEN:
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_HorseManagerOpen", Py_BuildValue("()"));
			break;

		case HORSE_SUBHEADER_GC_UPDATE:
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_HorseManagerUpdate", Py_BuildValue("()"));
			break;

		case HORSE_SUBHEADER_GC_CLOSE:
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_HorseManagerClose", Py_BuildValue("()"));
			break;
	}

	return true;
}
#endif

#ifdef ENABLE_LEGENDARY_METIN_STONE
bool CPythonNetworkStream::RecvLegendaryStonePacket()
{
	TPacketGCLegendaryStone packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	CPythonTextTail::Instance().AttachStoneTimer(packet.dwVID, packet.dwEndTimestamp);
	return true;
}
#endif

#ifdef ENABLE_AUTONAME_SYSTEM
bool CPythonNetworkStream::SendAutoNamePacket(const char* name)
{
	TPacketCGSetAutoName pack;
	pack.header = HEADER_CG_AUTONAME;
	strcpy(pack.szName, name);

	if (!Send(sizeof(pack), &pack))
	{
		Tracen("CPythonNetworkStream::SendAutoNamePacket - ERROR");
		return false;
	}
	
	return true;
}
#endif

#ifdef ENABLE_PVP_TOURNAMENT
bool CPythonNetworkStream::RecvPvPDuel()
{
	TPacketGCPvPInfo pvpInfo;
	if (!Recv(sizeof(pvpInfo), &pvpInfo))
		return false;

	BYTE subHeader;
	if (!Recv(sizeof(BYTE), &subHeader))
		return false;

	switch (subHeader)
	{
		case PVP_DATA_UPDATE_HP:
		{
			BYTE arenaIndex;
			if (!Recv(sizeof(BYTE), &arenaIndex))
				return false;
			arenaIndex -= 1;
			for (BYTE j = 0; j < 2; ++j)
			{
				BYTE hpPercent;
				if (!Recv(sizeof(BYTE), &hpPercent))
					return false;
				int playerMinHP;
				if (!Recv(sizeof(int), &playerMinHP))
					return false;
				int playerMaxHP;
				if (!Recv(sizeof(int), &playerMaxHP))
					return false;
				bool playerIsPoisoned;
				if (!Recv(sizeof(bool), &playerIsPoisoned))
					return false;
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentHP", Py_BuildValue("(iiiiii)", arenaIndex, j, hpPercent, playerMinHP, playerMaxHP, playerIsPoisoned));
			}
		}
		break;

		case PVP_DATA_START_TIME:
		{
			BYTE arenaIndex;
			if (!Recv(sizeof(BYTE), &arenaIndex))
				return false;
			int startTime;
			if (!Recv(sizeof(int), &startTime))
				return false;
			arenaIndex -= 1;
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentStartTime", Py_BuildValue("(ii)", arenaIndex, startTime));
		}
		break;

		case PVP_DATA_UPDATE_SCORE:
		{
			BYTE arenaIndex;
			if (!Recv(sizeof(BYTE), &arenaIndex))
				return false;
			BYTE player0Score;
			if (!Recv(sizeof(BYTE), &player0Score))
				return false;
			BYTE player1Score;
			if (!Recv(sizeof(BYTE), &player1Score))
				return false;
			arenaIndex -= 1;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentScore", Py_BuildValue("(iii)", arenaIndex, 0, player0Score));
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentScore", Py_BuildValue("(iii)", arenaIndex, 1, player1Score));
		}
		break;

		case PVP_DATA_DELETE:
		{
			BYTE arenaIndex;
			if (!Recv(sizeof(BYTE), &arenaIndex))
				return false;
			if (arenaIndex == 0)
			{
				for (BYTE j = 0; j < 8; ++j)
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentClear", Py_BuildValue("(i)", j));
			}
			else
			{
				arenaIndex -= 1;
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentClear", Py_BuildValue("(i)", arenaIndex));
			}
			
		}
		break;

		case PVP_DATA_CLEAR_TARGET:
		{
			CPythonPlayer::Instance().ClearTargetProcess();
			CPythonApplication::Instance().SetDefaultCamera();
		}
		break;

		case PVP_DATA_UPDATE:
		{
			BYTE dataSize;
			if (!Recv(sizeof(BYTE), &dataSize))
				return false;

			if (dataSize == 0 || dataSize > 1)
				for(BYTE j=0;j<8;++j)
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentClear", Py_BuildValue("(i)",j));

			for (BYTE j = 0; j < dataSize; ++j)
			{

				BYTE arenaIndex;
				if (!Recv(sizeof(BYTE), &arenaIndex))
					return false;

				arenaIndex -= 1;

				int startTime;
				if (!Recv(sizeof(int), &startTime))
					return false;

				TPvPDuelData player0;
				if (!Recv(sizeof(TPvPDuelData), &player0))
					return false;

				TPvPDuelData player1;
				if (!Recv(sizeof(TPvPDuelData), &player1))
					return false;

				if (player0.id == 0 || player1.id == 0)
				{
					PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentClear", Py_BuildValue("(i)", arenaIndex));
					continue;
				}

				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentStartTime", Py_BuildValue("(ii)", arenaIndex, startTime));

				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentRace", Py_BuildValue("(iii)", arenaIndex, 0, player0.race));
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentRace", Py_BuildValue("(iii)", arenaIndex, 1, player1.race));

				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentScore", Py_BuildValue("(iii)", arenaIndex, 0, player0.score));
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentScore", Py_BuildValue("(iii)", arenaIndex, 1, player1.score));

				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentName", Py_BuildValue("(iis)", arenaIndex, 0, player0.name));
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentName", Py_BuildValue("(iis)", arenaIndex, 1, player1.name));

				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentHP", Py_BuildValue("(iiiiii)", arenaIndex, 0, player0.percent, player0.minHP, player0.maxHP,player0.isPoisoned));
				PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "SetPvPTournamentHP", Py_BuildValue("(iiiiii)", arenaIndex, 1, player1.percent, player1.minHP, player1.maxHP, player1.isPoisoned));

			}
		}
		break;

	}
	return true;
}
#endif

#ifdef __RENEWAL_ADMIN_CHAT__
bool CPythonNetworkStream::RecvAdminChat()
{
	TPacketAdminChat p;
	if (!Recv(sizeof(TPacketAdminChat), &p))
		return false;

	if(p.chatIdx == CHAT_TYPE_WHISPER)
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_OnRecvBulkWhisper", Py_BuildValue("(s)", p.chat));
	return true;
}
#endif

#ifdef __FATAL_FURY__
bool CPythonNetworkStream::RecvFatalFuryPacket()
{
	TPacketGCFatalFury basePacket;
	if (!Recv(sizeof(TPacketGCFatalFury), &basePacket))
		return false;

	switch (basePacket.bSubHeader)
	{
		case FATAL_FURY_GC_SUB_QUEUE_INFO:
		{
			TPacketGCFatalFuryQueueInfo packet;
			if (!Recv(sizeof(TPacketGCFatalFuryQueueInfo) - sizeof(TPacketGCFatalFury), &packet.bPlayersInQueue))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_QueueInfo",
				Py_BuildValue("(iii)", packet.bPlayersInQueue, packet.bRequiredPlayers, packet.dwQueueTime));
		}
		break;

		case FATAL_FURY_GC_SUB_MATCH_FOUND:
		{
			TPacketGCFatalFuryMatchFound packet;
			if (!Recv(sizeof(TPacketGCFatalFuryMatchFound) - sizeof(TPacketGCFatalFury), &packet.dwMatchID))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_MatchFound",
				Py_BuildValue("(ii)", packet.dwMatchID, packet.bAcceptTimeout));
		}
		break;

		case FATAL_FURY_GC_SUB_MATCH_START:
		{
			TPacketGCFatalFuryMatchStart packet;
			if (!Recv(sizeof(TPacketGCFatalFuryMatchStart) - sizeof(TPacketGCFatalFury), &packet.dwMatchID))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_MatchStart",
				Py_BuildValue("(iiill)", packet.dwMatchID, packet.bYourTeam, packet.lMapIndex, packet.lStartX, packet.lStartY));
		}
		break;

		case FATAL_FURY_GC_SUB_MATCH_INFO:
		{
			TPacketGCFatalFuryMatchInfo packet;
			if (!Recv(sizeof(TPacketGCFatalFuryMatchInfo) - sizeof(TPacketGCFatalFury), &packet.dwMatchID))
				return false;
			
			// Build teams info
			PyObject* teamsDict = PyDict_New();
			for (int i = 0; i < FATAL_FURY_TEAM_MAX; ++i)
			{
				PyObject* teamDict = PyDict_New();
				PyDict_SetItemString(teamDict, "kills", PyLong_FromLong(packet.aTeams[i].wTotalKills));
				PyDict_SetItemString(teamDict, "deaths", PyLong_FromLong(packet.aTeams[i].wTotalDeaths));
				PyDict_SetItemString(teamDict, "points", PyLong_FromLong(packet.aTeams[i].wTotalPoints));
				PyDict_SetItemString(teamDict, "alive", PyLong_FromLong(packet.aTeams[i].bPlayersAlive));
				PyDict_SetItem(teamsDict, PyLong_FromLong(i), teamDict);
			}
			
			// Receive players
			PyObject* playersList = PyList_New(0);
			for (BYTE i = 0; i < packet.bPlayerCount; ++i)
			{
				TFatalFuryPlayerInfo playerInfo;
				if (!Recv(sizeof(TFatalFuryPlayerInfo), &playerInfo))
					return false;
				
				PyObject* playerDict = PyDict_New();
				PyDict_SetItemString(playerDict, "pid", PyLong_FromLong(playerInfo.dwPID));
				PyDict_SetItemString(playerDict, "name", PyUnicode_FromString(playerInfo.szName));
				PyDict_SetItemString(playerDict, "team", PyLong_FromLong(playerInfo.bTeam));
				PyDict_SetItemString(playerDict, "level", PyLong_FromLong(playerInfo.bLevel));
				PyDict_SetItemString(playerDict, "race", PyLong_FromLong(playerInfo.bRace));
				PyDict_SetItemString(playerDict, "kills", PyLong_FromLong(playerInfo.wKills));
				PyDict_SetItemString(playerDict, "deaths", PyLong_FromLong(playerInfo.wDeaths));
				PyDict_SetItemString(playerDict, "points", PyLong_FromLong(playerInfo.wPoints));
				PyDict_SetItemString(playerDict, "alive", PyBool_FromLong(playerInfo.bIsAlive));
				PyDict_SetItemString(playerDict, "marked", PyBool_FromLong(playerInfo.bIsMarked));
				PyList_Append(playersList, playerDict);
			}
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_MatchInfo",
				Py_BuildValue("(iiiOO)", packet.dwMatchID, packet.bPhase, packet.dwMatchTimeRemaining, teamsDict, playersList));
		}
		break;

		case FATAL_FURY_GC_SUB_PHASE_CHANGE:
		{
			TPacketGCFatalFuryPhaseChange packet;
			if (!Recv(sizeof(TPacketGCFatalFuryPhaseChange) - sizeof(TPacketGCFatalFury), &packet.bNewPhase))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_PhaseChange",
				Py_BuildValue("(iis)", packet.bNewPhase, packet.dwPhaseDuration, packet.szPhaseMessage));
		}
		break;

		case FATAL_FURY_GC_SUB_KILL_INFO:
		{
			TPacketGCFatalFuryKillInfo packet;
			if (!Recv(sizeof(TPacketGCFatalFuryKillInfo) - sizeof(TPacketGCFatalFury), &packet.dwKillerPID))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_KillInfo",
				Py_BuildValue("(iissiiib)", packet.dwKillerPID, packet.dwVictimPID, packet.szKillerName, packet.szVictimName,
					packet.bKillerTeam, packet.bVictimTeam, packet.wPointsAwarded, packet.bWasMarkedKill));
		}
		break;

		case FATAL_FURY_GC_SUB_SCORE_UPDATE:
		{
			TPacketGCFatalFuryScoreUpdate packet;
			if (!Recv(sizeof(TPacketGCFatalFuryScoreUpdate) - sizeof(TPacketGCFatalFury), &packet.aTeams))
				return false;
			
			PyObject* scoresDict = PyDict_New();
			for (int i = 0; i < FATAL_FURY_TEAM_MAX; ++i)
			{
				PyObject* teamDict = PyDict_New();
				PyDict_SetItemString(teamDict, "kills", PyLong_FromLong(packet.aTeams[i].wTotalKills));
				PyDict_SetItemString(teamDict, "points", PyLong_FromLong(packet.aTeams[i].wTotalPoints));
				PyDict_SetItemString(teamDict, "alive", PyLong_FromLong(packet.aTeams[i].bPlayersAlive));
				PyDict_SetItem(scoresDict, PyLong_FromLong(i), teamDict);
			}
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_ScoreUpdate", Py_BuildValue("(O)", scoresDict));
		}
		break;

		case FATAL_FURY_GC_SUB_PLAYER_MARKED:
		{
			TPacketGCFatalFuryPlayerMarked packet;
			if (!Recv(sizeof(TPacketGCFatalFuryPlayerMarked) - sizeof(TPacketGCFatalFury), &packet.dwMarkedPID))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_PlayerMarked",
				Py_BuildValue("(isii)", packet.dwMarkedPID, packet.szMarkedName, packet.bMarkedTeam, packet.dwMarkDuration));
		}
		break;

		case FATAL_FURY_GC_SUB_MATCH_END:
		{
			TPacketGCFatalFuryMatchEnd packet;
			if (!Recv(sizeof(TPacketGCFatalFuryMatchEnd) - sizeof(TPacketGCFatalFury), &packet.bWinnerTeam))
				return false;
			
			PyObject* finalScores = PyDict_New();
			for (int i = 0; i < FATAL_FURY_TEAM_MAX; ++i)
			{
				PyObject* teamDict = PyDict_New();
				PyDict_SetItemString(teamDict, "kills", PyLong_FromLong(packet.aTeams[i].wTotalKills));
				PyDict_SetItemString(teamDict, "points", PyLong_FromLong(packet.aTeams[i].wTotalPoints));
				PyDict_SetItem(finalScores, PyLong_FromLong(i), teamDict);
			}
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_MatchEnd",
				Py_BuildValue("(iO)", packet.bWinnerTeam, finalScores));
		}
		break;

		case FATAL_FURY_GC_SUB_RANKING:
		{
			TPacketGCFatalFuryRanking packet;
			if (!Recv(sizeof(TPacketGCFatalFuryRanking) - sizeof(TPacketGCFatalFury), &packet.bEntryCount))
				return false;
			
			PyObject* rankingList = PyList_New(0);
			for (BYTE i = 0; i < packet.bEntryCount; ++i)
			{
				TFatalFuryRankEntry entry;
				if (!Recv(sizeof(TFatalFuryRankEntry), &entry))
					return false;
				
				PyObject* entryDict = PyDict_New();
				PyDict_SetItemString(entryDict, "rank", PyLong_FromLong(entry.dwRank));
				PyDict_SetItemString(entryDict, "name", PyUnicode_FromString(entry.szName));
				PyDict_SetItemString(entryDict, "wins", PyLong_FromLong(entry.dwWins));
				PyDict_SetItemString(entryDict, "losses", PyLong_FromLong(entry.dwLosses));
				PyDict_SetItemString(entryDict, "kills", PyLong_FromLong(entry.dwKills));
				PyDict_SetItemString(entryDict, "deaths", PyLong_FromLong(entry.dwDeaths));
				PyDict_SetItemString(entryDict, "points", PyLong_FromLong(entry.dwPoints));
				PyList_Append(rankingList, entryDict);
			}
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_Ranking",
				Py_BuildValue("(iO)", packet.dwYourRank, rankingList));
		}
		break;

		case FATAL_FURY_GC_SUB_PLAYER_DIED:
		{
			TPacketGCFatalFuryPlayerDied packet;
			if (!Recv(sizeof(TPacketGCFatalFuryPlayerDied) - sizeof(TPacketGCFatalFury), &packet.dwPlayerPID))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_PlayerDied",
				Py_BuildValue("(ii)", packet.dwPlayerPID, packet.dwRespawnTime));
		}
		break;

		case FATAL_FURY_GC_SUB_TIME_UPDATE:
		{
			TPacketGCFatalFuryTimeUpdate packet;
			if (!Recv(sizeof(TPacketGCFatalFuryTimeUpdate) - sizeof(TPacketGCFatalFury), &packet.bPhase))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_TimeUpdate",
				Py_BuildValue("(iii)", packet.bPhase, packet.dwPhaseTimeRemaining, packet.dwMatchTimeRemaining));
		}
		break;

		case FATAL_FURY_GC_SUB_QUEUE_LEFT:
		{
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_QueueLeft", Py_BuildValue("()"));
		}
		break;

		case FATAL_FURY_GC_SUB_ERROR:
		{
			char szErrorMsg[128];
			if (!Recv(sizeof(szErrorMsg), szErrorMsg))
				return false;
			
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FatalFury_Error",
				Py_BuildValue("(s)", szErrorMsg));
		}
		break;

		default:
			TraceError("CPythonNetworkStream::RecvFatalFuryPacket - Unknown subheader %d", basePacket.bSubHeader);
			break;
	}

	return true;
}

bool CPythonNetworkStream::SendFatalFuryPacket(BYTE bSubHeader)
{
	TPacketCGFatalFury packet;
	packet.bHeader = HEADER_CG_FATAL_FURY;
	packet.bSubHeader = bSubHeader;

	if (!Send(sizeof(TPacketCGFatalFury), &packet))
		return false;

	return SendSequence();
}
#endif

#ifdef COSTUME_SHOP_RENEWAL
bool CPythonNetworkStream::RecvCostumeShopPacket()
{
	TPacketGCCostumeShop packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	switch (packet.bSubHeader)
	{
		case COSTUME_SHOP_SUBHEADER_GC_OPEN:
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CostumeShopOpen", Py_BuildValue("()"));
			break;

		case COSTUME_SHOP_SUBHEADER_GC_BUY_SUCCESS:
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CostumeShopBuySuccess", Py_BuildValue("(L)", packet.llTotalPrice));
			break;

		case COSTUME_SHOP_SUBHEADER_GC_BUY_FAIL:
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CostumeShopBuyFail", Py_BuildValue("(iL)", packet.bResult, packet.llTotalPrice));
			break;

		case COSTUME_SHOP_SUBHEADER_GC_CLOSE:
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_CostumeShopClose", Py_BuildValue("()"));
			break;

		default:
			TraceError("CPythonNetworkStream::RecvCostumeShopPacket - Unknown subheader %d", packet.bSubHeader);
			break;
	}

	return true;
}

bool CPythonNetworkStream::SendCostumeShopBuyPacket(const std::vector<DWORD>& itemVnums)
{
	TPacketCGCostumeShop packet;
	memset(&packet, 0, sizeof(packet));
	packet.bHeader = HEADER_CG_COSTUME_SHOP;
	packet.bSubHeader = COSTUME_SHOP_SUBHEADER_CG_BUY;
	packet.bItemCount = min((BYTE)itemVnums.size(), (BYTE)COSTUME_SHOP_MAX_ITEMS);

	for (BYTE i = 0; i < packet.bItemCount; ++i)
	{
		packet.dwItemVnums[i] = itemVnums[i];
	}

	if (!Send(sizeof(TPacketCGCostumeShop), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendCostumeShopOpenPacket()
{
	TPacketCGCostumeShop packet;
	memset(&packet, 0, sizeof(packet));
	packet.bHeader = HEADER_CG_COSTUME_SHOP;
	packet.bSubHeader = COSTUME_SHOP_SUBHEADER_CG_OPEN;
	packet.bItemCount = 0;

	if (!Send(sizeof(TPacketCGCostumeShop), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::SendCostumeShopClosePacket()
{
	TPacketCGCostumeShop packet;
	memset(&packet, 0, sizeof(packet));
	packet.bHeader = HEADER_CG_COSTUME_SHOP;
	packet.bSubHeader = COSTUME_SHOP_SUBHEADER_CG_CLOSE;
	packet.bItemCount = 0;

	if (!Send(sizeof(TPacketCGCostumeShop), &packet))
		return false;

	return SendSequence();
}
#endif

#ifdef ENABLE_ENTITY_PRELOADING
bool CPythonNetworkStream::RecvPreloadEntitiesPacket()
{
	TPacketGCPreloadEntities pack{};
	if (!Recv(sizeof(pack), &pack))
		return false;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("ENTITY", "RecvPreloadEntities count=%u size=%u phase=%s",
		pack.count, pack.size, m_strPhase.c_str());
#endif

	enum { kMaxPreloadCount = 256 };
	const int payloadSize = static_cast<int>(pack.size) - static_cast<int>(sizeof(pack));
	const int expectedPayload = static_cast<int>(pack.count) * static_cast<int>(sizeof(DWORD));

	if (payloadSize < 0 ||
		pack.count > kMaxPreloadCount ||
		expectedPayload != payloadSize)
	{
		TraceError("RecvPreloadEntitiesPacket: size/count mismatch size=%u count=%u", pack.size, pack.count);

		if (payloadSize > 0)
		{
			std::vector<BYTE> junk(payloadSize);
			if (!Recv(payloadSize, junk.data()))
				return false;
		}

		return true;
	}

	for (WORD i = 0; i < pack.count; ++i)
	{
		DWORD dwEntityRace = 0;
		if (!Recv(sizeof(DWORD), &dwEntityRace))
			return false;

		QueueEntityRacePreload(dwEntityRace);
	}

	return true;
}
#endif

#ifdef ENABLE_FLY_MOUNT
bool CPythonNetworkStream::SendNewMovements(int type, float val, DWORD vid)
{
	TPacketNewMovement packet;
	packet.header = HEADER_CG_NEW_MOVEMENTS;
	packet.type = type;
	packet.vid = vid;
	packet.val = (int)val * 100;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvNewMovementsPacket()
{
	TPacketNewMovement packet;
	if (!Recv(sizeof(packet), &packet))
		return false;

	CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
	CInstanceBase* pInstance = rkChrMgr.GetInstancePtr(packet.vid);
	if (!pInstance)
		return true;

	CActorInstance* pActor = pInstance->GetGraphicThingInstancePtr();
	if (!pActor)
		return true;

	if (packet.type == 0)			// fly height update / start
	{
		pActor->SetFlyingMode(TRUE);
		pActor->SetFlyingHeight((float)packet.val / 100.0f);
		pActor->SetCurrentHeight((float)packet.val / 100.0f);
	}
	else if (packet.type == 1 || packet.type == 5)	// fly off / land
	{
		pActor->SetFlyingMode(FALSE);
	}

	return true;
}
#endif

#ifdef __ACHIEVEMENT__
static bool AchievementPayloadRead(const char*& cur, const char* end, void* out, size_t size)
{
	if (size_t(end - cur) < size)
		return false;

	memcpy(out, cur, size);
	cur += size;
	return true;
}

bool CPythonNetworkStream::RecvAchievement()
{
	TPacketGCAchievement p;
	if (!Recv(sizeof(p), &p))
		return false;

	if (p.wSize < sizeof(p))
	{
		TraceError("RecvAchievement: invalid wSize %u (subheader %u)", p.wSize, p.bSubHeader);
		return false;
	}

	const int iPayloadSize = int(p.wSize) - int(sizeof(p));
	std::vector<char> payload;

	if (iPayloadSize > 0)
	{
		payload.resize(iPayloadSize);
		if (!Recv(iPayloadSize, payload.data()))
			return false;
	}

	const char* cur = payload.data();
	const char* end = payload.data() + payload.size();

	switch (p.bSubHeader)
	{
	case ACHIEVEMENT_PACKET_LOAD_MISSION:
	{
		DWORD dwPoint = 0;
		WORD wTitle = 0;
		WORD wBonusSlot0 = 0;
		WORD wBonusSlot1 = 0;
		BYTE bCustomTitleStatus = 0;
		char szCustomTitle[ACHIEVEMENT_CUSTOM_TITLE_MAX_LEN + 1] = { 0 };
		BYTE bCustomTextColor[3] = { 255, 255, 255 };
		BYTE bCustomOutlineColor[4] = { 0, 0, 0, 255 };
		WORD wMissionCount = 0;

		if (!AchievementPayloadRead(cur, end, &dwPoint, sizeof(dwPoint)))
			return false;
		if (!AchievementPayloadRead(cur, end, &wTitle, sizeof(wTitle)))
			return false;
		if (!AchievementPayloadRead(cur, end, &wBonusSlot0, sizeof(wBonusSlot0)))
			return false;
		if (!AchievementPayloadRead(cur, end, &wBonusSlot1, sizeof(wBonusSlot1)))
			return false;
		if (!AchievementPayloadRead(cur, end, &bCustomTitleStatus, sizeof(bCustomTitleStatus)))
			return false;
		if (!AchievementPayloadRead(cur, end, szCustomTitle, sizeof(szCustomTitle)))
			return false;
		if (!AchievementPayloadRead(cur, end, bCustomTextColor, sizeof(bCustomTextColor)))
			return false;
		if (!AchievementPayloadRead(cur, end, bCustomOutlineColor, sizeof(bCustomOutlineColor)))
			return false;
		if (!AchievementPayloadRead(cur, end, &wMissionCount, sizeof(wMissionCount)))
			return false;

		for (WORD j = 0; j < wMissionCount; ++j)
		{
			TAchievementMissionPacket missionItem;
			if (!AchievementPayloadRead(cur, end, &missionItem, sizeof(missionItem)))
				return false;

			std::string szValue(std::to_string(missionItem.lluValue));
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementMission",
				Py_BuildValue("(isi)", missionItem.wID, szValue.c_str(), missionItem.iTime));
		}

		BYTE bRankCount = 0;
		if (!AchievementPayloadRead(cur, end, &bRankCount, sizeof(bRankCount)))
			return false;

		for (BYTE j = 0; j < bRankCount; ++j)
		{
			TAchievementRank rankItem;
			if (!AchievementPayloadRead(cur, end, &rankItem, sizeof(rankItem)))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRank",
				Py_BuildValue("(issiii)", rankItem.bIdx, rankItem.name, rankItem.guildName, rankItem.bEmpire, rankItem.bLevel, rankItem.dwCount));
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementPoint", Py_BuildValue("(i)", dwPoint));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementTitle", Py_BuildValue("(i)", wTitle));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementBonusSlot", Py_BuildValue("(ii)", 0, wBonusSlot0));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementBonusSlot", Py_BuildValue("(ii)", 1, wBonusSlot1));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementCustomTitle",
			Py_BuildValue("(isiiiiiii)", bCustomTitleStatus, szCustomTitle,
				bCustomTextColor[0], bCustomTextColor[1], bCustomTextColor[2],
				bCustomOutlineColor[0], bCustomOutlineColor[1], bCustomOutlineColor[2], bCustomOutlineColor[3]));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRefresh", Py_BuildValue("()"));

		if (cur != end)
			TraceError("RecvAchievement LOAD_MISSION trailing bytes %d", int(end - cur));
		break;
	}
	case ACHIEVEMENT_PACKET_UPDATE_MISSION:
	{
		TAchievementMissionPacket missionItem;
		if (!AchievementPayloadRead(cur, end, &missionItem, sizeof(missionItem)))
			return false;

		std::string szValue(std::to_string(missionItem.lluValue));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementMission",
			Py_BuildValue("(isi)", missionItem.wID, szValue.c_str(), missionItem.iTime));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRefresh", Py_BuildValue("()"));
		break;
	}
	case ACHIEVEMENT_PACKET_UPDATE_POINT:
	{
		DWORD dwPoint = 0;
		if (!AchievementPayloadRead(cur, end, &dwPoint, sizeof(dwPoint)))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementPoint", Py_BuildValue("(i)", dwPoint));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRefresh", Py_BuildValue("()"));
		break;
	}
	case ACHIEVEMENT_PACKET_UPDATE_TITLE:
	{
		WORD wTitle = 0;
		if (!AchievementPayloadRead(cur, end, &wTitle, sizeof(wTitle)))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementTitle", Py_BuildValue("(i)", wTitle));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRefresh", Py_BuildValue("()"));
		break;
	}
	case ACHIEVEMENT_PACKET_UPDATE_RANK:
	{
		BYTE bRankCount = 0;
		if (!AchievementPayloadRead(cur, end, &bRankCount, sizeof(bRankCount)))
			return false;

		for (BYTE j = 0; j < bRankCount; ++j)
		{
			TAchievementRank rankItem;
			if (!AchievementPayloadRead(cur, end, &rankItem, sizeof(rankItem)))
				return false;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRank",
				Py_BuildValue("(issiii)", rankItem.bIdx, rankItem.name, rankItem.guildName, rankItem.bEmpire, rankItem.bLevel, rankItem.dwCount));
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRefreshRank", Py_BuildValue("()"));
		break;
	}
	case ACHIEVEMENT_PACKET_UPDATE_BONUS_SLOT:
	{
		BYTE bSlot = 0;
		WORD wBonus = 0;
		if (!AchievementPayloadRead(cur, end, &bSlot, sizeof(bSlot)))
			return false;
		if (!AchievementPayloadRead(cur, end, &wBonus, sizeof(wBonus)))
			return false;

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementBonusSlot", Py_BuildValue("(ii)", bSlot, wBonus));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRefresh", Py_BuildValue("()"));
		break;
	}
	case ACHIEVEMENT_PACKET_UPDATE_CUSTOM_TITLE:
	{
		BYTE bCustomTitleStatus = 0;
		char szCustomTitle[ACHIEVEMENT_CUSTOM_TITLE_MAX_LEN + 1] = { 0 };
		BYTE bCustomTextColor[3] = { 255, 255, 255 };
		BYTE bCustomOutlineColor[4] = { 0, 0, 0, 255 };

		if (!AchievementPayloadRead(cur, end, &bCustomTitleStatus, sizeof(bCustomTitleStatus)))
			return false;
		if (!AchievementPayloadRead(cur, end, szCustomTitle, sizeof(szCustomTitle)))
			return false;
		if (!AchievementPayloadRead(cur, end, bCustomTextColor, sizeof(bCustomTextColor)))
			return false;
		if (!AchievementPayloadRead(cur, end, bCustomOutlineColor, sizeof(bCustomOutlineColor)))
			return false;

		CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (pkInst)
		{
			pkInst->SetAchievementCustomTitle(
				bCustomTitleStatus,
				szCustomTitle,
				bCustomTextColor,
				bCustomOutlineColor
			);
		}

		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementCustomTitle",
			Py_BuildValue("(isiiiiiii)", bCustomTitleStatus, szCustomTitle,
				bCustomTextColor[0], bCustomTextColor[1], bCustomTextColor[2],
				bCustomOutlineColor[0], bCustomOutlineColor[1], bCustomOutlineColor[2], bCustomOutlineColor[3]));
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_AchievementRefresh", Py_BuildValue("()"));
		break;
	}
	default:
		TraceError("RecvAchievement: unknown subheader %u size %u", p.bSubHeader, p.wSize);
		break;
	}

	return true;
}
#endif

#ifdef ENABLE_TRACK_FARM
bool CPythonNetworkStream::SendFarmingSessionPacket(BYTE subheader)
{
	// Tracking UI must work even when CanAct() is false (dead/stun/etc).
	if (m_strPhase != "Game")
		return true;

	TPacketCGFarmingSession packet;
	packet.header = HEADER_CG_FARMING_SESSION;
	packet.subheader = subheader;

	if (!Send(sizeof(packet), &packet))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvFarmingSessionPacket()
{
	TPacketGCFarmingSession pack;
	if (!Recv(sizeof(pack), &pack))
		return false;

	if (pack.size < sizeof(TPacketGCFarmingSession))
	{
		TraceError("RecvFarmingSessionPacket: invalid size %u (hdr sizeof %u)", pack.size, (unsigned)sizeof(TPacketGCFarmingSession));
		return false;
	}

	const size_t payloadSize = pack.size - sizeof(TPacketGCFarmingSession);
	std::vector<char> payload;
	if (payloadSize > 0)
	{
		payload.resize(payloadSize);
		if (!Recv(payloadSize, &payload[0]))
			return false;
	}

	if (!m_apoPhaseWnd[PHASE_WINDOW_GAME])
	{
		TraceError("RecvFarmingSessionPacket: no GAME phase window (sub %u)", pack.subheader);
		return true;
	}

	const char* cur = payload.empty() ? NULL : &payload[0];
	const char* end = cur ? cur + payload.size() : NULL;

	switch (pack.subheader)
	{
	case FARMING_SESSION_GC_STATE:
	{
		if (payloadSize != sizeof(TPacketGCFarmingSessionState))
		{
			TraceError("RecvFarmingSessionPacket STATE size mismatch: got %u expect %u",
				(unsigned)payloadSize, (unsigned)sizeof(TPacketGCFarmingSessionState));
			return true; // consume already done; do not desync stream
		}

		TPacketGCFarmingSessionState statePack;
		memcpy(&statePack, cur, sizeof(statePack));

		if (!PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FarmingSessionState",
			Py_BuildValue("(iii)", (int)statePack.state, (int)statePack.reason, (int)statePack.elapsedSec)))
		{
			TraceError("RecvFarmingSessionPacket: BINARY_FarmingSessionState failed (state=%u reason=%u elapsed=%u)",
				statePack.state, statePack.reason, statePack.elapsedSec);
		}
		break;
	}
	case FARMING_SESSION_GC_COUNTERS:
	{
		if (payloadSize != sizeof(TPacketGCFarmingSessionCounters))
		{
			TraceError("RecvFarmingSessionPacket COUNTERS size mismatch: got %u expect %u",
				(unsigned)payloadSize, (unsigned)sizeof(TPacketGCFarmingSessionCounters));
			return true;
		}

		TPacketGCFarmingSessionCounters countersPack;
		memcpy(&countersPack, cur, sizeof(countersPack));

		if (!PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FarmingSessionCounters",
			Py_BuildValue("(iiiL)", (int)countersPack.stones, (int)countersPack.bosses, (int)countersPack.monsters, (PY_LONG_LONG)countersPack.yangDelta)))
		{
			TraceError("RecvFarmingSessionPacket: BINARY_FarmingSessionCounters failed");
		}
		break;
	}
	case FARMING_SESSION_GC_ITEMS:
	{
		if (payloadSize < sizeof(TPacketGCFarmingSessionItems))
		{
			TraceError("RecvFarmingSessionPacket ITEMS header too small: %u", (unsigned)payloadSize);
			return true;
		}

		TPacketGCFarmingSessionItems itemsHeader;
		memcpy(&itemsHeader, cur, sizeof(itemsHeader));
		cur += sizeof(itemsHeader);

		const size_t expected = sizeof(TPacketGCFarmingSessionItems) + (size_t)itemsHeader.count * sizeof(TFarmingSessionItem);
		if (payloadSize != expected)
		{
			TraceError("RecvFarmingSessionPacket ITEMS size mismatch: got %u expect %u count %u",
				(unsigned)payloadSize, (unsigned)expected, itemsHeader.count);
			return true;
		}

		PyObject* poList = PyList_New(itemsHeader.count);
		if (!poList)
			return true;

		for (WORD i = 0; i < itemsHeader.count; ++i)
		{
			TFarmingSessionItem itemEntry;
			memcpy(&itemEntry, cur, sizeof(itemEntry));
			cur += sizeof(itemEntry);
			PyList_SetItem(poList, i, Py_BuildValue("(iiL)", (int)itemEntry.vnum, (int)itemEntry.totalCount, (PY_LONG_LONG)itemEntry.unitPrice));
		}

		if (!PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FarmingSessionItems",
			Py_BuildValue("(iiO)", (int)itemsHeader.isFull, (int)itemsHeader.overflowTypes, poList)))
		{
			TraceError("RecvFarmingSessionPacket: BINARY_FarmingSessionItems failed");
		}
		Py_DECREF(poList);
		break;
	}
	case FARMING_SESSION_GC_SYSTEM_STATE:
	{
		if (payloadSize != sizeof(TPacketGCFarmingSessionSystemState))
		{
			TraceError("RecvFarmingSessionPacket SYSTEM size mismatch: got %u expect %u",
				(unsigned)payloadSize, (unsigned)sizeof(TPacketGCFarmingSessionSystemState));
			return true;
		}

		TPacketGCFarmingSessionSystemState systemPack;
		memcpy(&systemPack, cur, sizeof(systemPack));

		if (!PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_FarmingSessionSystemState",
			Py_BuildValue("(i)", (int)systemPack.enabled)))
		{
			TraceError("RecvFarmingSessionPacket: BINARY_FarmingSessionSystemState failed");
		}
		break;
	}
	default:
		TraceError("RecvFarmingSessionPacket: unknown subheader %u size %u", pack.subheader, pack.size);
		break;
	}

	(void)end;
	return true;
}
#endif
