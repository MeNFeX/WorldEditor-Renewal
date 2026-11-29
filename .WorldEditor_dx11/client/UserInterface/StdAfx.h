#pragma once

#pragma warning(disable:4702)
#pragma warning(disable:4100)
#pragma warning(disable:4201)
#pragma warning(disable:4511)
#pragma warning(disable:4663)
#pragma warning(disable:4018)
#pragma warning(disable:4245)
#pragma warning(disable:5033)
#pragma warning(disable:4838)
#pragma warning(disable:4309)
#pragma warning(disable:4190)
#pragma warning(disable:4005)
#pragma warning(disable:4603)
#pragma warning(disable:4242)
#pragma warning(disable:4838)

#if _MSC_VER >= 1400 && !defined(_WIN64)
//if don't use below, time_t is 64bit (Win32 only)
#define _USE_32BIT_TIME_T
#endif

/* DevIL linked statically (devil.lib) — no DevIL.dll */
#ifndef IL_STATIC_LIB
#define IL_STATIC_LIB
#endif

#include <m2_services.hpp>
#include <m2_length.hpp>
#include <m2_itemlength.hpp>
#include <m2_tables.hpp>
#include <m2_constants.hpp>

#include <iterator>
#include "../eterLib/StdAfx.h"
#include "../eterPythonLib/StdAfx.h"
#include "../gameLib/StdAfx.h"
#include "../scriptLib/StdAfx.h"
#include "../EffectLib/StdAfx.h"
#include "../PRTerrainLib/StdAfx.h"
#include "../AthVegetation/StdAfx.h"

#ifndef __D3DRM_H__
#define __D3DRM_H__
#endif

#include <dshow.h>
// Windows SDK dropped qedit.h; use the vendored DirectShow grabber headers.
#include "../../extern/include/d3d9/qedit.h"

#include "Locale.h"

#ifdef ENABLE_CASUAL_MODE_SYSTEM
#include "PythonCasualModeConfig.h"
#endif
#ifdef ENABLE_DAILY_DELIVERY_SYSTEM
#include "PythonDailyDeliveryConfig.h"
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
#include "StickerCatalog.h"
#endif
#ifdef __DUNGEON_INFO__
#include "PythonDungeonTrack.h"
#endif

#include "GameType.h"
extern DWORD __DEFAULT_CODE_PAGE__;

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
extern bool GetDungeonNPC(DWORD v);
extern bool IsBoss(DWORD race);
#endif

#define APP_NAME	"Metin 2"


enum
{
	POINT_MAX_NUM = 300,
	CHARACTER_NAME_MAX_LEN = 24,
#if defined(LOCALE_SERVICE_JAPAN)
	PLAYER_NAME_MAX_LEN = 16,
#else
	PLAYER_NAME_MAX_LEN = 12,
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
	OFFLINE_SHOP_NAME_MAX_LEN = 15 + CHARACTER_NAME_MAX_LEN +1,
#ifdef ENABLE_CHEQUE_SYSTEM
	YANG_PER_CHEQUE = 100'000'000,
#endif
#ifdef EXTEND_IKASHOP_PRO
	OFFLINESHOP_NOTIFICATION_FORMAT_LEN = 40,
#endif
#endif
};

void initudp();
void initapp();
void initime();
void initsystemSetting();
void initchr();
void initchrmgr();
void initChat();
void initTextTail();
void initime();
void initItem();
void initNonPlayer();
void initnet();
void initPlayer();
void initSectionDisplayer();
void initServerStateChecker();
void initTrade();
void initMiniMap();
#ifdef ENABLE_PATH_FINDING
void initPathFinding();
#endif
void initProfiler();
void initEvent();
void initeffect();
void initsnd();
void initeventmgr();
#ifdef ENABLE_EVENT_CALENDAR_MANAGER
void initeventcalendar();
#endif
void initBackground();
void initwndMgr();
void initshop();
void initpack();
void initjson();
void initskill();
void initfly();
void initquest();
void initsafebox();
void initguild();
#ifdef ENABLE_CONFIG_MODULE
void initcfg();
#endif
#ifdef ENABLE_WIKI
void initWiki();
#endif
#ifdef NEW_PET_SYSTEM
void initskillpet();
#endif
void initMessenger();
#if defined(__BL_BATTLE_ROYALE__)
void initbattleRoyaleMgr();
#endif
#ifdef ENABLE_SWITCHBOT
void initSwitchbot();
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
void initikashop();
#endif

#ifdef ENABLE_SASH_SYSTEM
void	initSash();
#endif
#if defined(WJ_COMBAT_ZONE)
void initCombatZoneSystem();
#endif
#ifdef ENABLE_MANAGER_BANK_SYSTEM
void initBankManager();
#endif

#ifdef ENABLE_DUNGEON_INFO
void intdungeoninfo();
#endif
#ifdef __DUNGEON_INFO__
void initDungeonTrack();
#endif
void initRenderTarget();
#ifdef ENABLE_DROP_ITEM_WORLDARD
void intdropitem();
#endif
#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
void intcuberenewal();
#endif
#ifdef ENABLE_BATTLEPASS
void initBattlePass();
#endif
#if defined(ENABLE_SETTING_COLOR)
void initshadermgr();
#endif
void initPlayerSettingsModule();

#if defined(GUILD_RANK_SYSTEM)
void initguildranking();
#endif

#ifdef ENABLE_GAME_STATISTICS
void initgameStatistics();
#endif

#ifdef ENABLE_MAILBOX
void initmail();
#endif

extern const std::string& ApplicationStringTable_GetString(DWORD dwID);
extern const std::string& ApplicationStringTable_GetString(DWORD dwID, LPCSTR szKey);

extern const char* ApplicationStringTable_GetStringz(DWORD dwID);
extern const char* ApplicationStringTable_GetStringz(DWORD dwID, LPCSTR szKey);

extern void ApplicationSetErrorString(const char* szErrorString);
extern std::string httpGet(const std::string& url);

#ifdef __AUTO_HUNT__
extern float GetDistanceNew(const TPixelPosition& PixelPosition, const TPixelPosition& c_rPixelPosition);
extern void split_argument(const char* argument, std::vector<std::string>& vecArgs, const char* arg = " ");
#endif