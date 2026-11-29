#pragma once

#include "Locale.h"
#include "../gamelib/RaceData.h"
#include "../gamelib/ItemData.h"
#include "StdAfx.h"
#include "../../share/m2_item_sticker.hpp"
#include "../../server/common/packet_limits.h"
typedef BYTE TPacketHeader;

/* ======
 * PACKET HEADERS - Client
 * Enum-uri separate: EPacketCG / EPacketGC / EPacketGG
 * Sortate numeric. Valorile protocol NU s-au schimbat.
 * ====== */


enum EPacketCG
{
	/* Client -> Server (CG) - sortat numeric; fiecare intrare isi pastreaza #ifdef-ul */
	HEADER_CG_LOGIN                             = 1,
	HEADER_CG_PLAYER_CREATE                     = 4, // ï¿½ï¿½ï¿½Î¿ï¿½ ï¿½Ã·ï¿½ï¿½Ì¾î¸¦ ï¿½ï¿½ï¿½ï¿½
	HEADER_CG_PLAYER_DESTROY                    = 5, // ï¿½Ã·ï¿½ï¿½Ì¾î¸¦ ï¿½ï¿½ï¿½ï¿½.
	HEADER_CG_PLAYER_SELECT                     = 6,
	HEADER_CG_CHARACTER_MOVE                    = 7,
	HEADER_CG_SYNC_POSITION                     = 8,
	HEADER_CG_DIRECT_ENTER                      = 9,
	HEADER_CG_ENTERGAME                         = 10,
	HEADER_CG_ITEM_USE                          = 11,
	HEADER_CG_ITEM_MOVE                         = 13,
	HEADER_CG_ITEM_PICKUP                       = 15,
	HEADER_CG_QUICKSLOT_ADD                     = 16,
	HEADER_CG_QUICKSLOT_DEL                     = 17,
	HEADER_CG_QUICKSLOT_SWAP                    = 18,
	HEADER_CG_WHISPER                           = 19,
	HEADER_CG_ITEM_DROP2                        = 20,
	HEADER_CG_PLAYER_HAIR_CHANGE                = 21,
	HEADER_CG_ON_CLICK                          = 26,
	HEADER_CG_EXCHANGE                          = 27,
	HEADER_CG_CHARACTER_POSITION                = 28,
	HEADER_CG_SCRIPT_ANSWER                     = 29,
	HEADER_CG_QUEST_INPUT_STRING                = 30,
	HEADER_CG_QUEST_CONFIRM                     = 31,
	HEADER_CG_PVP                               = 41,
	HEADER_CG_SHOP                              = 50,
	HEADER_CG_FLY_TARGETING                     = 51,
	HEADER_CG_ADD_FLY_TARGETING                 = 53,
	HEADER_CG_SHOOT                             = 54,
#ifdef ENABLE_SEND_TARGET_INFO
	HEADER_CG_TARGET_INFO_LOAD                  = 59,
#endif
	HEADER_CG_ITEM_USE_TO_ITEM                  = 60,
	HEADER_CG_TARGET                            = 61,
	HEADER_CG_WARP                              = 65,
	HEADER_CG_SCRIPT_BUTTON                     = 66,
	HEADER_CG_MESSENGER                         = 67,
	HEADER_CG_MALL_CHECKOUT                     = 69,
	HEADER_CG_SAFEBOX_CHECKIN                   = 70, // ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ Ã¢ï¿½ï¿½ï¿½ï¿½ ï¿½Ö´Â´ï¿½.
	HEADER_CG_SAFEBOX_CHECKOUT                  = 71, // ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ Ã¢ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½Â´ï¿½.
	HEADER_CG_PARTY_INVITE                      = 72,
	HEADER_CG_PARTY_INVITE_ANSWER               = 73,
	HEADER_CG_PARTY_REMOVE                      = 74,
	HEADER_CG_PARTY_SET_STATE                   = 75,
	HEADER_CG_PARTY_USE_SKILL                   = 76,
	HEADER_CG_SAFEBOX_ITEM_MOVE                 = 77,
	HEADER_CG_PARTY_PARAMETER                   = 78,
	HEADER_CG_GUILD                             = 80,
	HEADER_CG_ANSWER_MAKE_GUILD                 = 81,
	HEADER_CG_GIVE_ITEM                         = 83,
#if defined(ENABLE_FISHING_GAME)
	HEADER_CG_FISHING_GAME                      = 85,
#endif
	HEADER_CG_EMPIRE                            = 90,
	HEADER_CG_STATE_CHECKER                     = 94,
	HEADER_CG_REFINE                            = 96,
#ifdef ENABLE_AURA_SYSTEM
	HEADER_CG_AURA                              = 97,
#endif
#ifdef ENABLE_HUNTING_SYSTEM
	HEADER_CG_SEND_HUNTING_ACTION               = 99,
#endif
	HEADER_CG_MARK_LOGIN                        = 100,
	HEADER_CG_MARK_CRCLIST                      = 101,
	HEADER_CG_MARK_UPLOAD                       = 102,
	HEADER_CG_CRC_REPORT                        = 103,
	HEADER_CG_MARK_IDXLIST                      = 104,
	HEADER_CG_HACK                              = 105,
	HEADER_CG_CHANGE_NAME                       = 106,
#ifdef ENABLE_WARP_KEY
	HEADER_CG_WARP_KEY                          = 107,
#endif
	HEADER_CG_LOGIN2                            = 109,
	HEADER_CG_DUNGEON                           = 110,
	HEADER_CG_LOGIN3                            = 111,
	HEADER_CG_GUILD_SYMBOL_UPLOAD               = 112,
	HEADER_CG_GUILD_SYMBOL_CRC                  = 113,
	HEADER_CG_SCRIPT_SELECT_ITEM                = 114,
	HEADER_CG_LOGIN4                            = 115,
#ifdef __RENEWAL_ADMIN_CHAT__
	HEADER_CG_ADMINCHAT                         = 116,
#endif
#if defined(WJ_COMBAT_ZONE)
	HEADER_CG_COMBAT_ZONE_REQUEST_ACTION        = 117,
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	HEADER_CG_REQUEST_FLAG                      = 118,
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
	HEADER_CG_NEW_OFFLINESHOP                   = 119,
#endif
#ifdef ENABLE_AUTONAME_SYSTEM
	HEADER_CG_AUTONAME                          = 120,
#endif
#ifdef NEW_PET_SYSTEM
	HEADER_CG_PetSetName                        = 147,
#endif
#ifdef ENABLE_MINI_GAME_CATCH_KING
	HEADER_CG_MINI_GAME_CATCH_KING              = 163,
#endif
#ifdef ENABLE_SWITCHBOT
	HEADER_CG_SWITCHBOT                         = 170,
#endif
#ifdef ENABLE_SWITCHBOT_WORLDARD
	HEADER_CG_SWITCHBOT                         = 171,
#endif
#ifdef ENABLE_GAME_STATISTICS
	HEADER_CG_GAME_STATISTICS_PERSONAL          = 190,
#endif
#ifdef ENABLE_NEW_WHISPER_MESSENGER
	HEADER_CG_WHISPER_READ                      = 203,
#endif
#ifdef ENABLE_NEW_WHISPER_MESSENGER
	HEADER_CG_WHISPER_DETAILS                   = 204,
#endif
	HEADER_CG_DRAGON_SOUL_REFINE                = 205,
#ifdef ENABLE_NEW_WHISPER_MESSENGER
	HEADER_CG_WHISPER_ADMIN                     = 206,
#endif
#if defined(ENABLE_VOICE_CHAT)
	HEADER_CG_VOICE_CHAT                        = 207,
#endif
#if defined(__BL_67_ATTR__)
	HEADER_CG_67_ATTR                           = 208,
#endif
#if defined(__BL_67_ATTR__)
	HEADER_CG_CLOSE_67_ATTR                     = 209,
#endif
#ifdef ENABLE_SELL_ITEM
	HEADER_CG_ITEM_SELL                         = 210,
#endif
#ifdef ENABLE_FLY_MOUNT
	HEADER_CG_NEW_MOVEMENTS                     = 212,
#endif
#ifdef ENABLE_DUNGEON_INFO
	HEADER_CG_DUNGEON_INFO_SYSTEM               = 213,
#endif
	HEADER_CG_QUEST_INPUT_LONG_STRING           = 214,
#ifdef ENABLE_DROP_ITEM_WORLDARD
	HEADER_CG_DROP_ITEM_SYSTEM                  = 215,
#endif
#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
	HEADER_CG_CUBE_RENEWAL                      = 216,
#endif
#ifdef ENABLE_MAILBOX
	HEADER_CG_MAILBOX_WRITE                     = 217,
#endif
#ifdef ENABLE_MAILBOX
	HEADER_CG_MAILBOX_WRITE_CONFIRM             = 218,
#endif
#ifdef ENABLE_MAILBOX
	HEADER_CG_MAILBOX_PROCESS                   = 219,
#endif
#ifdef ENABLE_CALENDAR_SYSTEM
	HEADER_CG_CALENDAR_SYSTEM                   = 220,
#endif
#ifdef CRAFTING_SYSTEM
	HEADER_CG_CRAFTING_MAKE                     = 221,
#endif
	HEADER_CG_FISHING                           = 222,
#ifdef ENABLE_CASUAL_MODE_SYSTEM
	HEADER_CG_CASUAL_MODE                       = 223,
#endif
	HEADER_CG_ITEM_DROP                         = 224,
	HEADER_CG_ATTACK                            = 225,
#ifdef ENABLE_EQUIPMENT_CHANGER
	HEADER_CG_EQUIPMENT_CHANGER                 = 228,
#endif
#ifdef ENABLE_INVENTORY_VIEWER
	HEADER_CG_INVENTORY_VIEWER                  = 240,
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	HEADER_CG_ITEM_STICKER                      = 243,
#endif
#ifdef BATTLEPASS_WORLDARD
	HEADER_CG_BATTLEPASS                        = 230,
#endif
	HEADER_CG_CHAT                              = 231,
HEADER_CG_USE_SKILL                         = 233,
#ifdef ENABLE_AFK_SYSTEM
	HEADER_CG_AFK                               = 227,
#endif
#ifdef ENABLE_AUTOMATIC_PICK_UP_SYSTEM
	HEADER_CG_ITEMS_PICKUP                      = 235,
#endif
#if defined(__BL_BATTLE_ROYALE__)
	HEADER_CG_BATTLE_ROYALE                     = 236,
#endif
#ifdef ENABLE_HORSE_REWORK
	HEADER_CG_HORSE_MANAGER                     = 237,
#endif
#ifdef __FATAL_FURY__
	HEADER_CG_FATAL_FURY                        = 238,
#endif
#ifdef ENABLE_EVENT_MANAGER
	HEADER_CG_EVENT_MANAGER                     = 239,
#endif
#ifdef ENABLE_TRACK_FARM
	HEADER_CG_FARMING_SESSION                   = 226,
#endif
	HEADER_CG_CLIENT_VERSION2                   = 0xf1,
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	HEADER_CG_SKILL_COLOR                       = 247,
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	HEADER_CG_EFFECT_COLOR                      = 248,
#endif
#ifdef ENABLE_TARGET_PING
	HEADER_CG_REPORT_PING                       = 249,
#endif
#ifdef COSTUME_SHOP_RENEWAL
	HEADER_CG_COSTUME_SHOP                      = 250,
#endif
#ifdef ENABLE_GAME_STATISTICS
	HEADER_CG_GAME_STATISTICS                   = 251,
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	HEADER_CG_WEAPON_TRACE_COLOR                = 246, // not 252: that is HEADER_CG_TIME_SYNC (0xfc)
#endif
#ifdef ENABLE_FISH_EVENT
	HEADER_CG_FISH_EVENT_SEND                   = 232,
#endif
#ifdef ENABLE_MINIGAME_BNW
	HEADER_CG_MINIGAME_BNW                      = 234,
#endif
	HEADER_CG_KEY_AGREEMENT                     = 0xfb, // _IMPROVED_PACKET_ENCRYPTION_
	HEADER_CG_TIME_SYNC                         = 0xfc,
	HEADER_CG_CLIENT_VERSION                    = 0xfd,
	HEADER_CG_PONG                              = 0xfe,
	HEADER_CG_HANDSHAKE                         = 0xff,
};

enum EPacketGC
{
	/* Server -> Client (GC) - sortat numeric; fiecare intrare isi pastreaza #ifdef-ul */
	HEADER_GC_CHARACTER_ADD                     = 1,
	HEADER_GC_CHARACTER_DEL                     = 2,
	HEADER_GC_CHARACTER_MOVE                    = 3,
	HEADER_GC_CHAT                              = 4,
	HEADER_GC_SYNC_POSITION                     = 5,
	HEADER_GC_LOGIN_SUCCESS3                    = 6,
	HEADER_GC_LOGIN_FAILURE                     = 7,
	HEADER_GC_PLAYER_CREATE_SUCCESS             = 8,
	HEADER_GC_PLAYER_CREATE_FAILURE             = 9,
	HEADER_GC_PLAYER_DELETE_SUCCESS             = 10,
	HEADER_GC_PLAYER_DELETE_WRONG_SOCIAL_ID     = 11,
	HEADER_GC_ATTACK                            = 12, // Attack broadcast packet (improved sync)
	HEADER_GC_STUN                              = 13,
	HEADER_GC_DEAD                              = 14,
	HEADER_GC_MAIN_CHARACTER                    = 15,
	HEADER_GC_PLAYER_POINTS                     = 16,
	HEADER_GC_PLAYER_POINT_CHANGE               = 17,
	HEADER_GC_CHANGE_SPEED                      = 18,
	HEADER_GC_CHARACTER_UPDATE                  = 19,
	HEADER_GC_ITEM_DEL                          = 20,
	HEADER_GC_ITEM_SET                          = 21,
	HEADER_GC_ITEM_USE                          = 22, // ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ (ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½é¿¡ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½Ö±ï¿½ ï¿½ï¿½ï¿½ï¿½)
	HEADER_GC_ITEM_DROP                         = 23, // ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	HEADER_GC_CHARACTER_UPDATE_NEW              = 24,
	HEADER_GC_ITEM_UPDATE                       = 25, // ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½Ä¡ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½Æ®
	HEADER_GC_ITEM_GROUND_ADD                   = 26, // ï¿½Ù´Ú¿ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ß°ï¿½
	HEADER_GC_ITEM_GROUND_DEL                   = 27, // ï¿½Ù´Ú¿ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	HEADER_GC_QUICKSLOT_ADD                     = 28,
	HEADER_GC_QUICKSLOT_DEL                     = 29,
	HEADER_GC_QUICKSLOT_SWAP                    = 30,
	HEADER_GC_ITEM_OWNERSHIP                    = 31,
	HEADER_GC_LOGIN_SUCCESS4                    = 32,
	HEADER_GC_ITEM_UNBIND_TIME                  = 33,
	HEADER_GC_WHISPER                           = 34,
	HEADER_GC_ALERT                             = 35,
	HEADER_GC_MOTION                            = 36,
	HEADER_GC_SHOP                              = 38,
#ifdef ENABLE_EVENT_MANAGER
	HEADER_GC_EVENT_MANAGER                     = 39,
#endif
	HEADER_GC_DUEL_START                        = 40,
	HEADER_GC_PVP                               = 41,
	HEADER_GC_EXCHANGE                          = 42,
	HEADER_GC_CHARACTER_POSITION                = 43,
	HEADER_GC_PING                              = 44,
#ifdef ENABLE_PINGTIME
	HEADER_GC_PING_RTT                          = 47,
#endif
	HEADER_GC_SCRIPT                            = 45,
	HEADER_GC_QUEST_CONFIRM                     = 46,
#ifdef ENABLE_GUILD_MARK_PASS
	// NOT 47: conflicts with HEADER_GC_PING_RTT when ENABLE_PINGTIME
	HEADER_GC_GUILDMARK_PASS                    = 50,
#endif
#ifdef __ACHIEVEMENT__
	HEADER_GC_ACHIEVEMENT                       = 48,
#endif
#ifdef USE_EXPANDED_ITEM_REFRESH
	HEADER_GC_ITEM_UPDATE_COUNT                 = 49,
#endif
#ifdef ENABLE_SEND_TARGET_INFO
	HEADER_GC_TARGET_INFO                       = 58,
#endif
	HEADER_GC_MOUNT                             = 61,
	HEADER_GC_OWNERSHIP                         = 62,
	HEADER_GC_TARGET                            = 63,
	HEADER_GC_WARP_LOCAL                        = 64, // Instant warp on same core (no loading screen)
	HEADER_GC_WARP                              = 65,
#ifdef ENABLE_SHOW_CHEST_DROP
	HEADER_GC_CHESTDROP                         = 66,
#endif
#ifdef ENABLE_WARP_KEY
	HEADER_GC_WARP_KEY                          = 67,
#endif
#ifdef ENABLE_NEW_DETAILS_GUI
	HEADER_GC_KILL_LOG                          = 68,
#endif
	HEADER_GC_ADD_FLY_TARGETING                 = 69,
	HEADER_GC_CREATE_FLY                        = 70,
	HEADER_GC_FLY_TARGETING                     = 71,
	HEADER_GC_SKILL_LEVEL                       = 72,
	HEADER_GC_SKILL_COOLTIME_END                = 73,
	HEADER_GC_MESSENGER                         = 74,
	HEADER_GC_GUILD                             = 75,
	HEADER_GC_SKILL_LEVEL_NEW                   = 76,
	HEADER_GC_PARTY_INVITE                      = 77,
	HEADER_GC_PARTY_ADD                         = 78,
	HEADER_GC_PARTY_UPDATE                      = 79,
	HEADER_GC_PARTY_REMOVE                      = 80,
	HEADER_GC_QUEST_INFO                        = 81,
	HEADER_GC_REQUEST_MAKE_GUILD                = 82,
	HEADER_GC_PARTY_PARAMETER                   = 83,
	HEADER_GC_SAFEBOX_MONEY_CHANGE              = 84,
	HEADER_GC_SAFEBOX_SET                       = 85,
	HEADER_GC_SAFEBOX_DEL                       = 86,
	HEADER_GC_SAFEBOX_WRONG_PASSWORD            = 87,
	HEADER_GC_SAFEBOX_SIZE                      = 88,
	HEADER_GC_FISHING                           = 89,
	HEADER_GC_EMPIRE                            = 90,
	HEADER_GC_PARTY_LINK                        = 91,
	HEADER_GC_PARTY_UNLINK                      = 92,
#ifdef ENABLE_ITEMSHOP
	HEADER_GC_ITEMSHOP                          = 93,
#endif
	HEADER_GC_REFINE_INFORMATION                = 95,
	HEADER_GC_OBSERVER_ADD                      = 96,
	HEADER_GC_OBSERVER_REMOVE                   = 97,
	HEADER_GC_OBSERVER_MOVE                     = 98,
	HEADER_GC_VIEW_EQUIP                        = 99,
	HEADER_GC_MARK_BLOCK                        = 100,
	HEADER_GC_MARK_DIFF_DATA                    = 101,
	HEADER_GC_MARK_IDXLIST                      = 102,
	HEADER_GC_TIME                              = 106,
	HEADER_GC_CHANGE_NAME                       = 107,
	HEADER_GC_DUNGEON                           = 110,
	HEADER_GC_WALK_MODE                         = 111,
	HEADER_GC_CHANGE_SKILL_GROUP                = 112,
#if defined(GAIDEN)
	HEADER_GC_MAIN_CHARACTER                    = 113,
	HEADER_GC_MAIN_CHARACTER3_BGM               = 137,
	HEADER_GC_MAIN_CHARACTER4_BGM_VOL           = 138,
#else
	HEADER_GC_MAIN_CHARACTER2_EMPIRE            = 113,
#endif
	HEADER_GC_SEPCIAL_EFFECT                    = 114,
	HEADER_GC_NPC_POSITION                      = 115,
#ifdef __RENEWAL_ADMIN_CHAT__
	HEADER_GC_ADMINCHAT                         = 116,
#endif
	HEADER_GC_CHARACTER_UPDATE2                 = 117,
	HEADER_GC_LOGIN_KEY                         = 118,
	HEADER_GC_REFINE_INFORMATION_NEW            = 119,
	HEADER_GC_CHARACTER_ADD2                    = 120,
	HEADER_GC_CHANNEL                           = 121,
	HEADER_GC_MALL_OPEN                         = 122,
	HEADER_GC_TARGET_UPDATE                     = 123,
	HEADER_GC_TARGET_DELETE                     = 124,
	HEADER_GC_TARGET_CREATE_NEW                 = 125,
	HEADER_GC_AFFECT_ADD                        = 126,
	HEADER_GC_AFFECT_REMOVE                     = 127,
	HEADER_GC_MALL_SET                          = 128,
	HEADER_GC_MALL_DEL                          = 129,
	HEADER_GC_LAND_LIST                         = 130,
	HEADER_GC_LOVER_INFO                        = 131,
	HEADER_GC_LOVE_POINT_UPDATE                 = 132,
	HEADER_GC_GUILD_SYMBOL_DATA                 = 133,
	HEADER_GC_DIG_MOTION                        = 134,
	HEADER_GC_DAMAGE_INFO                       = 135,
	HEADER_GC_CHAR_ADDITIONAL_INFO              = 136,
	HEADER_GC_MAIN_CHARACTER3_BGM               = 137,
	HEADER_GC_MAIN_CHARACTER4_BGM_VOL           = 138,
#if defined(WJ_COMBAT_ZONE)
	HEADER_GC_RANKING_COMBAT_ZONE               = 139,
#endif
#if defined(WJ_COMBAT_ZONE)
	HEADER_GC_SEND_COMBAT_ZONE                  = 140,
#endif
#ifdef ENABLE_MANAGER_BANK_SYSTEM
	HEADER_GC_BANK                              = 141,
#endif
#ifdef TOURNAMENT_PVP_SYSTEM
	HEADER_GC_TOURNAMENT_ADD                    = 142,
#endif
#ifdef ENABLE_AURA_SYSTEM
	HEADER_GC_AURA                              = 143,
#endif
#ifdef ENABLE_PVP_TOURNAMENT
	HEADER_GC_PVP_DUEL                          = 144,
#endif
#ifdef ENABLE_SUPPORT_SYSTEM
	HEADER_GC_SUPPORT_SKILL                     = 148,
#endif
	HEADER_GC_AUTH_SUCCESS                      = 150,
#ifdef ENABLE_SWITCHBOT_WORLDARD
	HEADER_GC_SWITCHBOT                         = 171,
#endif
#ifdef ENABLE_SWITCHBOT
	HEADER_GC_SWITCHBOT                         = 171,
#endif
#ifdef ENABLE_CASUAL_MODE_SYSTEM
	HEADER_GC_CASUAL_MODE                       = 174,
#endif
#if defined(ENABLE_VOICE_CHAT)
	HEADER_GC_VOICE_CHAT                        = 182,
#endif
#ifdef ENABLE_HUNTING_SYSTEM
	HEADER_GC_HUNTING_OPEN_MAIN                 = 183,
#endif
#ifdef ENABLE_HUNTING_SYSTEM
	HEADER_GC_HUNTING_OPEN_SELECT               = 184,
#endif
#ifdef ENABLE_HUNTING_SYSTEM
	HEADER_GC_HUNTING_OPEN_REWARD               = 185,
#endif
#ifdef ENABLE_HUNTING_SYSTEM
	HEADER_GC_HUNTING_UPDATE                    = 186,
#endif
#ifdef ENABLE_HUNTING_SYSTEM
	HEADER_GC_HUNTING_RECIVE_RAND_ITEMS         = 187,
#endif
#ifdef ENABLE_NEW_WHISPER_MESSENGER
	HEADER_GC_WHISPER_DETAILS                   = 203,
#endif
#if defined(GAIDEN)
	HEADER_GC_ONTIME                            = 204,
#endif
#if defined(GAIDEN)
	HEADER_GC_RESET_ONTIME                      = 205,
#endif
#if defined(GAIDEN)
	HEADER_GC_AUTOBAN_QUIZ                      = 206,
#endif
#ifdef ENABLE_NEW_WHISPER_MESSENGER
	HEADER_GC_WHISPER_STATUS                    = 207,
#endif
	HEADER_GC_SPECIFIC_EFFECT                   = 208,
	HEADER_GC_DRAGON_SOUL_REFINE                = 209,
	HEADER_GC_RESPOND_CHANNELSTATUS             = 210,
#ifdef ENABLE_ENTITY_PRELOADING
	HEADER_GC_PRELOAD_ENTITIES                  = 211,
#endif
#ifdef ENABLE_FLY_MOUNT
	HEADER_GC_NEW_MOVEMENTS                     = 212,
#endif
	HEADER_GC_UNK_213                           = 213,
#ifdef ENABLE_CALENDAR_SYSTEM
	HEADER_GC_CALENDAR_SYSTEM                   = 214,
#endif
#ifdef ENABLE_CALENDAR_SYSTEM
	HEADER_GC_CALENDAR_SYSTEM_ADM               = 216,
#endif
#ifdef ENABLE_DUNGEON_INFO
	HEADER_GC_DUNGEON_INFO_SYSTEM               = 217,
#endif
#ifdef ENABLE_ARENA_MATCH
	HEADER_GC_ARENA_KILL_BAR                    = 219,
#endif
#ifdef ENABLE_DROP_ITEM_WORLDARD
	HEADER_GC_DROP_ITEM_SYSTEM                  = 220,
#endif
#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
	HEADER_GC_CUBE_RENEWAL                      = 221,
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
	HEADER_GC_NEW_OFFLINESHOP                   = 222,
#endif
	HEADER_GC_RANK_INFO                         = 223,
#ifdef NEW_WORD_BOSS_SYSTEM
	HEADER_GC_WORLD_BOSS                        = 224,
#endif
#ifdef ENABLE_MAILBOX
	HEADER_GC_MAILBOX_PROCESS                   = 225,
#endif
#ifdef ENABLE_MAILBOX
	HEADER_GC_MAILBOX                           = 226,
#endif
#ifdef ENABLE_MAILBOX
	HEADER_GC_MAILBOX_ADD_DATA                  = 227,
#endif
#ifdef ENABLE_EQUIPMENT_CHANGER
	HEADER_GC_EQUIPMENT_CHANGER                 = 228,
#endif
#ifdef ENABLE_MAILBOX
	HEADER_GC_MAILBOX_ALL                       = 229,
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	HEADER_GC_SUNGMA_ATTR_UPDATE                = 231,
#endif
#ifdef ENABLE_MAILBOX
	HEADER_GC_MAILBOX_UNREAD                    = 233,
#endif
#ifdef CRAFTING_SYSTEM
	HEADER_GC_CRAFTING_OPEN                     = 234,
#endif
#ifdef ENABLE_EXCHANGE_LOG
	HEADER_GC_EXCHANGE_LOG                      = 235,
#endif
#ifdef ENABLE_TRACK_FARM
	HEADER_GC_FARMING_SESSION                   = 201, // free on client+server (252=HANDSHAKE_OK, 236=RANKING)
#endif
#ifdef ENABLE_GAME_STATISTICS
	HEADER_GC_GAME_STATISTICS                   = 237,
	HEADER_GC_GAME_STATISTICS_PERSONAL          = 238,
#endif
#ifdef ENABLE_STACK_ATTR
	HEADER_GC_STACK_ATTR_ITEM                   = 239,
#endif
#ifdef __BUFFI_SUPPORT__
	HEADER_GC_BUFFI_SKILL                       = 240,
#endif
#ifdef ENABLE_MINI_GAME_CATCH_KING
	HEADER_GC_MINI_GAME_CATCH_KING              = 241,
#endif
#if defined(__BL_67_ATTR__)
	HEADER_GC_OPEN_67_ATTR                      = 242,
#endif
#ifdef ENABLE_ACCUMULATE_DAMAGE_DISPLAY
	HEADER_GC_HIT_COUNT_INFO                    = 243,
#endif
#if defined(__BL_BATTLE_ROYALE__)
	HEADER_GC_BATTLE_ROYALE                     = 244,
#endif
	HEADER_GC_ENTITY                            = 245,
#ifdef ENABLE_HORSE_REWORK
	HEADER_GC_HORSE_MANAGER                     = 246,
#endif
#ifdef ENABLE_LEGENDARY_METIN_STONE
	HEADER_GC_LEGENDARY_STONE                   = 247,
#endif
#ifdef __FATAL_FURY__
	HEADER_GC_FATAL_FURY                        = 248,
#endif
	HEADER_GC_CHEAT_BLACKLIST                   = 249,
	HEADER_GC_KEY_AGREEMENT_COMPLETED           = 0xfa, // _IMPROVED_PACKET_ENCRYPTION_
#ifdef COSTUME_SHOP_RENEWAL
	HEADER_GC_COSTUME_SHOP                      = 251,
#endif
#ifdef ENABLE_INVENTORY_VIEWER
	HEADER_GC_INVENTORY_VIEWER                  = 250,
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	HEADER_GC_ITEM_STICKER                      = 254,
#endif
#ifdef ENABLE_FISH_EVENT
	HEADER_GC_FISH_EVENT_INFO                   = 232,
#endif
#ifdef ENABLE_MINIGAME_BNW
	HEADER_GC_MINIGAME_BNW                      = 145,
#endif
	HEADER_GC_KEY_AGREEMENT                     = 0xfb, // _IMPROVED_PACKET_ENCRYPTION_
	HEADER_GC_HANDSHAKE_OK                      = 0xfc, // 252
	HEADER_GC_PHASE                             = 0xfd, // 253
	HEADER_GC_BINDUDP                           = 0xfe, // 254
	HEADER_GC_HANDSHAKE                         = 0xff, // 255
};


enum
{
	ID_MAX_NUM = 30,
	PASS_MAX_NUM = 16,
	CHAT_MAX_NUM = 128,
	PATH_NODE_MAX_NUM = 64,
	

	PLAYER_PER_ACCOUNT3 = 3,
#ifndef ENABLE_PLAYER_PER_ACCOUNT5
	PLAYER_PER_ACCOUNT4 = 4,
#else
	PLAYER_PER_ACCOUNT4 = 5,
	PLAYER_PER_ACCOUNT5 = 5,
#endif
#ifdef ENABLE_WARP_KEY
	WARP_KEY_MAX_LEN = 16,
#endif

	PLAYER_ITEM_SLOT_MAX_NUM = 20,		// ï¿½Ã·ï¿½ï¿½Ì¾ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½Ô´ï¿½ ï¿½ï¿½î°¡ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½.

	QUICKSLOT_MAX_LINE = 4,
	QUICKSLOT_MAX_COUNT_PER_LINE = 8, // Å¬ï¿½ï¿½ï¿½Ì¾ï¿½Æ® ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	QUICKSLOT_MAX_COUNT = QUICKSLOT_MAX_LINE * QUICKSLOT_MAX_COUNT_PER_LINE,

	QUICKSLOT_MAX_NUM = 36, // ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ö´ï¿½ ï¿½ï¿½

	SHOP_HOST_ITEM_MAX_NUM = 200,
	SHOP_SIGN_MAX_LEN = 32,
	METIN_SOCKET_COUNT = 6,

	PARTY_AFFECT_SLOT_MAX_NUM = 7,

	GUILD_GRADE_NAME_MAX_LEN = 8,
	GUILD_NAME_MAX_LEN = 12,
	GUILD_GRADE_COUNT = 15,
	GULID_COMMENT_MAX_LEN = 50,

	MARK_CRC_NUM = 8*8,
	MARK_DATA_SIZE = 16*12,
	SYMBOL_DATA_SIZE = 128*256,
	QUEST_INPUT_STRING_MAX_NUM = 64,
	QUEST_INPUT_STRING_LONG_MAX_NUM = 512,

	PRIVATE_CODE_LENGTH = 8,

	REFINE_MATERIAL_MAX_NUM = 5,

	WEAR_MAX_NUM = CItemData::WEAR_MAX_NUM,

	SHOP_TAB_NAME_MAX = 32,
	SHOP_TAB_COUNT_MAX = 9,
};

#pragma pack(push)
#pragma pack(1)

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Mark

#ifdef ENABLE_SWITCHBOT
enum ECGSwitchbotSubheader
{
	SUBHEADER_CG_SWITCHBOT_START,
	SUBHEADER_CG_SWITCHBOT_STOP,
	SUBHEADER_CG_SWITCHBOT_INSTANT,
	SUBHEADER_CG_SWITCHBOT_SET_ATTR,
	SUBHEADER_CG_SWITCHBOT_SET_PROTECTOR,
	SUBHEADER_CG_SWITCHBOT_SET_CHANGER_MASK,
	SUBHEADER_CG_SWITCHBOT_RESTORE_INITIAL,
	// Switch Modus: appended at the end so existing subheader values stay fixed.
	SUBHEADER_CG_SWITCHBOT_COMMIT_DECISION,
};

struct TPacketCGSwitchbot
{
	BYTE header;
	int size;
	BYTE subheader;
	BYTE slot;
};

enum EGCSwitchbotSubheader
{
	SUBHEADER_GC_SWITCHBOT_UPDATE,
	SUBHEADER_GC_SWITCHBOT_UPDATE_ITEM,
	SUBHEADER_GC_SWITCHBOT_SEND_ATTRIBUTE_INFORMATION,
	// Switch Modus: appended at the end so existing subheader values stay fixed.
	SUBHEADER_GC_SWITCHBOT_PENDING_DECISION,
};

struct TPacketGCSwitchbot
{
	BYTE header;
	int size;
	BYTE subheader;
	BYTE slot;
};

struct TSwitchbotUpdateItem
{
	BYTE	slot;
	BYTE	vnum;
	BYTE	count;
	long	alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
	#if defined(ENABLE_SWITCHBOT) && defined(ENABLE_SWITCHBOT_RENEWAL)
	WORD	CellInven;
#endif
};

// --- Switch Modus (new dedicated wire structs) -----------------------------
// Mirror of the server-side definitions. Fixed-width integer types only so the
// layout matches byte-for-byte between the 32-bit client and 64-bit server.
enum { SWITCHBOT_DECISION_ATTR_NUM = 5 };

struct TSwitchbotDecisionAttr
{
	uint8_t  bType;
	int16_t  sValue;
};

struct TPacketGCSwitchbotPendingDecision
{
	uint8_t  slot;
	uint8_t  hasPending;
	uint32_t itemID;
	uint32_t revision;
	TSwitchbotDecisionAttr oldAttr[SWITCHBOT_DECISION_ATTR_NUM];
	TSwitchbotDecisionAttr newAttr[SWITCHBOT_DECISION_ATTR_NUM];
};

struct TPacketCGSwitchbotCommitDecision
{
	uint32_t itemID;
	uint8_t  choice;
	uint32_t revision;
};

static_assert(sizeof(TSwitchbotDecisionAttr) == 3, "TSwitchbotDecisionAttr must be 3 bytes");
static_assert(sizeof(TPacketGCSwitchbotPendingDecision) == 2 + 4 + 4 + 2 * SWITCHBOT_DECISION_ATTR_NUM * 3, "TPacketGCSwitchbotPendingDecision size mismatch");
static_assert(sizeof(TPacketGCSwitchbotPendingDecision) == 40, "TPacketGCSwitchbotPendingDecision must be 40 bytes");
static_assert(sizeof(TPacketCGSwitchbotCommitDecision) == 9, "TPacketCGSwitchbotCommitDecision must be 9 bytes");
#endif

#ifdef NEW_WORD_BOSS_SYSTEM
enum EGCWorldBossSubheader
{
	SUBHEADER_GC_WORLD_BOSS_INFO,
	SUBHEADER_GC_WORLD_BOSS_REWARD,
	SUBHEADER_GC_WORLD_BOSS_RANKING,
	SUBHEADER_GC_WORLD_BOSS_WIPE_RANKING,
	SUBHEADER_GC_WORLD_BOSS_OPEN,
};

struct TPacketGCWorldBoss
{
	BYTE header;
	int size;
	BYTE subheader;
};

struct TPacketGCWorldBossInfo
{
	uint32_t boss;
	int32_t limit;
	int32_t respawn;
	int64_t reqDamage;
	uint32_t nextPurge;
	uint32_t nextSpawn;
	int32_t x;
	int32_t y;
};

struct TPacketGCWorldBossReward
{
	uint32_t boss;
	int32_t minRanking;
	int32_t maxRanking;
	uint32_t vnum;
	int32_t count;
};

struct TPacketGCWorldBossRanking
{
	uint32_t boss;
	int32_t position;
	char name[CHARACTER_NAME_MAX_LEN + 1];
	int64_t damage;
};

struct TPacketGCWorldBossWipeRanking
{
	uint32_t boss;
};

struct TPacketGCWorldBossOpen
{
	uint32_t boss;
};
#endif

#ifdef ENABLE_CASUAL_MODE_SYSTEM
enum ECasualModeCGSubheader
{
	CASUAL_MODE_CG_SUBHEADER_REQUEST_INFO = 0,
	CASUAL_MODE_CG_SUBHEADER_ACTIVATE = 1,
	CASUAL_MODE_CG_SUBHEADER_DEACTIVATE = 2,
};

enum ECasualModeGCSubheader
{
	CASUAL_MODE_GC_SUBHEADER_STATUS = 0,
	CASUAL_MODE_GC_SUBHEADER_OPEN = 1,
	CASUAL_MODE_GC_SUBHEADER_UPDATE_PROGRESS = 2,
};

typedef struct SPacketCGCasualMode
{
	BYTE bHeader;
	BYTE bSubheader;
} TPacketCGCasualMode;

typedef struct SPacketGCCasualMode
{
	BYTE header;
	BYTE subheader;
	int size;
} TPacketGCCasualMode;

typedef struct SPacketGCCasualModeStatus
{
	BYTE bIsActive;
	BYTE bCategory;
	DWORD dwLastActionTime;
	DWORD dwCooldownEnd;
	DWORD dwStoneCount;
	DWORD dwFragmentCount;
} TPacketGCCasualModeStatus;

typedef struct SPacketGCCasualModeUpdateProgress
{
	BYTE bRestrictionType;
	int iCurrent;
} TPacketGCCasualModeUpdateProgress;
#endif


typedef struct command_mark_login
{
	BYTE	header;
	DWORD   handle;
	DWORD   random_key;
} TPacketCGMarkLogin;

typedef struct command_mark_upload
{
	BYTE	header;
	DWORD   gid;
#ifdef ENABLE_GUILD_MARK_PASS
	DWORD	markpass;
#endif
	BYTE	image[16*12*4];
} TPacketCGMarkUpload;

typedef struct command_mark_idxlist
{
	BYTE	header;
} TPacketCGMarkIDXList;

typedef struct command_mark_crclist
{
	BYTE	header;
	BYTE	imgIdx;
	DWORD   crclist[80];
} TPacketCGMarkCRCList;

typedef struct packet_mark_idxlist
{
	BYTE	header;
	DWORD	bufSize;
	WORD	count;
	//ï¿½Ú¿ï¿½ size * (WORD + WORD)ï¿½ï¿½Å­ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
} TPacketGCMarkIDXList;

typedef struct packet_mark_block
{
	BYTE	header;
	DWORD   bufSize;
	BYTE	imgIdx;
	DWORD   count;
	// ï¿½Ú¿ï¿½ 64 x 48 x ï¿½È¼ï¿½Å©ï¿½ï¿½(4ï¿½ï¿½ï¿½ï¿½Æ®) = 12288ï¿½ï¿½Å­ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
} TPacketGCMarkBlock;

typedef struct command_symbol_upload
{
	BYTE	header;
	WORD	size;
	DWORD	handle;
#ifdef ENABLE_GUILD_MARK_PASS
	DWORD	markpass;
#endif
} TPacketCGSymbolUpload;

typedef struct command_symbol_crc
{
	BYTE	header;
	DWORD	dwGuildID;
	DWORD	dwCRC;
	DWORD	dwSize;
} TPacketCGSymbolCRC;

typedef struct packet_symbol_data
{
	BYTE header;
	WORD size;
	DWORD guild_id;
} TPacketGCGuildSymbolData;

//
//
//
typedef struct packet_observer_add
{
	BYTE	header;
	DWORD	vid;
	WORD	x;
	WORD	y;
} TPacketGCObserverAdd;

typedef struct packet_observer_move
{
	BYTE	header;
	DWORD	vid;
	WORD	x;
	WORD	y;
} TPacketGCObserverMove;


typedef struct packet_observer_remove
{
	BYTE	header;
	DWORD	vid;
} TPacketGCObserverRemove;


/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// To Server

typedef struct command_checkin
{
	BYTE header;
	char name[ID_MAX_NUM+1];
	char pwd[PASS_MAX_NUM+1];
} TPacketCGCheckin;

typedef struct command_login
{
	BYTE header;
	char name[ID_MAX_NUM + 1];
	char pwd[PASS_MAX_NUM + 1];
} TPacketCGLogin;

// start - ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½Å¶ï¿½ï¿½
typedef struct command_login2
{
	BYTE	header;
	char	name[ID_MAX_NUM + 1];
#ifdef ENABLE_SEPARATE_AUTH_MASTER
	uint64_t	qwSessionId;
#else
	DWORD	login_key;
#endif
	DWORD	adwClientKey[4];
} TPacketCGLogin2;

#ifdef ENABLE_WARP_KEY
typedef struct command_cg_warp_key
{
	BYTE	header;
	uint8_t	warp_key[WARP_KEY_MAX_LEN];
} TPacketCGWarpKey;
#endif

typedef struct command_login3
{
	BYTE	header;
	char	name[ID_MAX_NUM + 1];
	char	pwd[PASS_MAX_NUM + 1];
	DWORD	adwClientKey[4];
#ifdef ENABLE_VERSION_SYSTEM
	WORD	versionKey;
#endif
#ifdef RENEWAL_HWID_BLOCK
	char	hwid_router[18+1];
#endif
} TPacketCGLogin3;

typedef struct command_direct_enter
{
	BYTE		bHeader;
	char		login[ID_MAX_NUM + 1];
	char		passwd[PASS_MAX_NUM + 1];
	BYTE		index;
} TPacketCGDirectEnter;
#ifdef NEW_PET_SYSTEM
typedef struct packet_RequestPetName
{
	BYTE byHeader;
	char petname[13];
} TPacketCGRequestPetName;
#endif

typedef struct command_player_select
{
	BYTE	header;
	BYTE	player_index;
} TPacketCGSelectCharacter;

typedef struct command_attack
{
	BYTE	header;
	BYTE	bType;			// Attack type
	DWORD	dwVID;			// Target VID
	BYTE	bCRCMagicCubeProcPiece;
	BYTE	bCRCMagicCubeFilePiece;
	BOOL	bPacket;
	LONG	lSX;			// Source X position
	LONG	lSY;			// Source Y position
	LONG	lX;				// Destination X position
	LONG	lY;				// Destination Y position
	float	fSyncDestX;		// Sync destination X (high precision)
	float	fSyncDestY;		// Sync destination Y (high precision)
	DWORD	dwBlendDuration; // Movement blend duration in ms
	DWORD	dwComboMotion;	// Combo motion index
	DWORD	dwTime;			// Timestamp
} TPacketCGAttack;

// Server -> Client Attack packet (broadcast)
typedef struct packet_attack
{
	BYTE	bHeader;
	BYTE	bType;
	DWORD	dwAttackerVID;
	DWORD	dwVID;
	BOOL	bPacket;
	LONG	lSX;
	LONG	lSY;
	LONG	lX;
	LONG	lY;
	float	fSyncDestX;
	float	fSyncDestY;
	DWORD	dwBlendDuration;
	DWORD	dwComboMotion;
	DWORD	dwTime;
} TPacketGCAttack;

typedef struct command_chat
{
	BYTE	header;
	WORD	length;
	BYTE	type;
} TPacketCGChat;

typedef struct command_whisper
{
	BYTE		bHeader;
	WORD		wSize;
	char		szNameTo[CHARACTER_NAME_MAX_LEN + 1];
#ifdef ENABLE_NEW_WHISPER_MESSENGER
	DWORD		dwLocalMessageID;
#endif
} TPacketCGWhisper;

#ifdef ENABLE_NEW_WHISPER_MESSENGER
typedef struct command_whisper_read
{
	BYTE		bHeader;
	char		szName[CHARACTER_NAME_MAX_LEN + 1];
	DWORD		dwMessageID;
} TPacketCGWhisperRead;

typedef struct command_whisper_details
{
	BYTE		bHeader;
	char		szName[CHARACTER_NAME_MAX_LEN + 1];
} TPacketCGWhisperDetails;

typedef struct command_whisper_admin
{
	BYTE		bHeader;
	WORD		wSize;
	BYTE		bColor;
	char		szLang[3];
} TPacketCGWhisperAdmin;

typedef struct packet_whisper_details
{
	BYTE		bHeader;
	char		szName[CHARACTER_NAME_MAX_LEN + 1];
	BYTE		bEmpire;
	BYTE		bLanguage;
	BYTE		bOnline;
	DWORD		dwGuildID;
	char		szGuildName[GUILD_NAME_MAX_LEN + 1];
} TPacketGCWhisperDetails;

typedef struct packet_whisper_status
{
	BYTE		bHeader;
	char		szName[CHARACTER_NAME_MAX_LEN + 1];
	DWORD		dwLocalMessageID;
	DWORD		dwGlobalMessageID;
	BYTE		bStatus;
} TPacketGCWhisperStatus;
#endif


enum EBattleMode
{
	BATTLEMODE_ATTACK = 0,
	BATTLEMODE_DEFENSE = 1,
};

typedef struct command_EnterFrontGame
{
	BYTE header;
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	BYTE lang;
#endif
} TPacketCGEnterFrontGame;

typedef struct command_item_use
{
	BYTE header;
	TItemPos pos;
} TPacketCGItemUse;

typedef struct command_item_use_to_item
{
	BYTE header;
	TItemPos source_pos;
	TItemPos target_pos;
#ifdef ENABLE_REAL_TIME_ATTRIBUTE
	// 0 = unused (legacy), 1..3 = attr slot+1, 255 = all timed bonuses
	BYTE bExtra;
#endif
} TPacketCGItemUseToItem;

typedef struct command_item_drop
{
	BYTE  header;
	TItemPos pos;
	DWORD elk;
} TPacketCGItemDrop;

typedef struct command_item_drop2
{
	BYTE		header;
	TItemPos pos;
	DWORD	   gold;
	DWORD		count;
} TPacketCGItemDrop2;

typedef struct command_item_move
{
	BYTE header;
	TItemPos pos;
	TItemPos change_pos;
	DWORD num;
} TPacketCGItemMove;

#ifdef ENABLE_SELL_ITEM
typedef struct command_item_sell
{
	BYTE		header;
	TItemPos	pos;
	DWORD		gold;
} TPacketCGItemSell;
#endif

typedef struct command_item_pickup
{
	BYTE header;
	DWORD vid;
} TPacketCGItemPickUp;

#ifdef ENABLE_AUTOMATIC_PICK_UP_SYSTEM
typedef struct command_items_pickup
{
	BYTE header;
	DWORD count;
} TPacketCGItemsPickUp;
#endif

typedef struct command_quickslot_add
{
	BYTE		header;
	BYTE		pos;
	TQuickSlot	slot;
}TPacketCGQuickSlotAdd;

typedef struct command_quickslot_del
{
	BYTE		header;
	BYTE		pos;
}TPacketCGQuickSlotDel;

typedef struct command_quickslot_swap
{
	BYTE		header;
	BYTE		pos;
	BYTE		change_pos;
}TPacketCGQuickSlotSwap;

typedef struct command_on_click
{
	BYTE		header;
	DWORD		vid;
} TPacketCGOnClick;


enum
{
	SHOP_SUBHEADER_CG_END,
	SHOP_SUBHEADER_CG_BUY,
	SHOP_SUBHEADER_CG_SELL,
	SHOP_SUBHEADER_CG_SELL2,
#ifdef ENABLE_MULTIPLE_BUY_ITEMS
	SHOP_SUBHEADER_CG_MULTIBUY,
#endif
};

typedef struct command_shop
{
	BYTE		header;
	BYTE		subheader;
} TPacketCGShop;

typedef struct command_exchange
{
	BYTE		header;
	BYTE		subheader;
	long long	arg1;
	BYTE		arg2;
	TItemPos	Pos;
} TPacketCGExchange;

typedef struct command_position
{
	BYTE		header;
	BYTE		position;
} TPacketCGPosition;

typedef struct command_script_answer
{
	BYTE		header;
	BYTE		answer;
} TPacketCGScriptAnswer;

typedef struct command_script_button
{
	BYTE		header;
	unsigned int			idx;
} TPacketCGScriptButton;

typedef struct command_target
{
	BYTE		header;
	DWORD	   dwVID;
} TPacketCGTarget;

typedef struct command_move
{
	BYTE		bHeader;
	BYTE		bFunc;
	BYTE		bArg;
	BYTE		bRot;
	long		lX;
	long		lY;
	DWORD		dwTime;
} TPacketCGMove;

typedef struct command_sync_position_element
{
	DWORD	   dwVID;
	long		lX;
	long		lY;
} TPacketCGSyncPositionElement;

typedef struct command_sync_position
{
	BYTE		bHeader;
	WORD		wSize;
} TPacketCGSyncPosition;

typedef struct command_fly_targeting
{
	BYTE		bHeader;
	DWORD		dwTargetVID;
	long		lX;
	long		lY;
} TPacketCGFlyTargeting;

typedef struct packet_fly_targeting
{
	BYTE		bHeader;
	DWORD		dwShooterVID;
	DWORD		dwTargetVID;
	long		lX;
	long		lY;
} TPacketGCFlyTargeting;

typedef struct packet_shoot
{
	BYTE		bHeader;
	BYTE		bType;
} TPacketCGShoot;

typedef struct command_warp
{
	BYTE			bHeader;
} TPacketCGWarp;

enum
{
	MESSENGER_SUBHEADER_GC_LIST,
	MESSENGER_SUBHEADER_GC_LOGIN,
	MESSENGER_SUBHEADER_GC_LOGOUT,
	MESSENGER_SUBHEADER_GC_INVITE,
	MESSENGER_SUBHEADER_GC_MOBILE,
#ifdef ENABLE_MESSENGER_BLOCK
	MESSENGER_SUBHEADER_GC_BLOCK_LIST,
	MESSENGER_SUBHEADER_GC_BLOCK_LOGIN,
	MESSENGER_SUBHEADER_GC_BLOCK_LOGOUT,
	MESSENGER_SUBHEADER_GC_REMOVE_BLOCK,
#endif
#ifdef ENABLE_FRIENDLIST_DETAILS
	MESSENGER_SUBHEADER_GC_INFO = 50,
	MESSENGER_SUBHEADER_GC_HIDE_INFO = 51,
	MESSENGER_SUBHEADER_GC_AFK = 52,
#endif
};

typedef struct packet_messenger
{
	BYTE header;
	WORD size;
	BYTE subheader;
} TPacketGCMessenger;

typedef struct packet_messenger_list_offline
{
	BYTE connected; // always 0
	BYTE length;
} TPacketGCMessengerListOffline;

#ifdef ENABLE_MESSENGER_BLOCK
typedef struct packet_messenger_block_list_offline
{
	BYTE connected; // always 0
	BYTE length;
} TPacketGCMessengerBlockListOffline;

typedef struct packet_messenger_block_list_online
{
	BYTE connected; // always 1
	BYTE length;
} TPacketGCMessengerBlockListOnline;
#endif

enum
{
	MESSENGER_CONNECTED_STATE_OFFLINE,
	MESSENGER_CONNECTED_STATE_ONLINE,
	MESSENGER_CONNECTED_STATE_MOBILE,
};

typedef struct packet_messenger_list_online
{
	BYTE connected;
	BYTE length;
	//BYTE length_char_name;
} TPacketGCMessengerListOnline;

typedef struct packet_messenger_login
{
	//BYTE length_login;
	//BYTE length_char_name;
	BYTE length;
} TPacketGCMessengerLogin;

typedef struct packet_messenger_logout
{
	BYTE length;
} TPacketGCMessengerLogout;

#ifdef ENABLE_FRIENDLIST_DETAILS
enum { MESSENGER_MAP_NAME_MAX_LEN = 40 };

typedef struct packet_messenger_info
{
	BYTE job;
	BYTE level;
	BYTE channel;
	BYTE hidden;
	DWORD dwLastPlay;
	char szMapName[MESSENGER_MAP_NAME_MAX_LEN + 1];
	BYTE length;
} TPacketGCMessengerInfo;
#endif

enum
{
	MESSENGER_SUBHEADER_CG_ADD_BY_VID,
	MESSENGER_SUBHEADER_CG_ADD_BY_NAME,
	MESSENGER_SUBHEADER_CG_REMOVE,
	MESSENGER_SUBHEADER_CG_INVITE_ANSWER,

#ifdef ENABLE_MESSENGER_BLOCK
	MESSENGER_SUBHEADER_CG_BLOCK_ADD_BY_VID,
	MESSENGER_SUBHEADER_CG_BLOCK_ADD_BY_NAME,
	MESSENGER_SUBHEADER_CG_BLOCK_REMOVE,
	MESSENGER_SUBHEADER_CG_BLOCK_REMOVE_BY_VID,
#endif
#ifdef ENABLE_FRIENDLIST_DETAILS
	MESSENGER_SUBHEADER_CG_SET_HIDE_INFO = 50,
#endif
};

typedef struct command_messenger
{
	BYTE header;
	BYTE subheader;
} TPacketCGMessenger;

typedef struct command_messenger_remove
{
	BYTE length;
} TPacketCGMessengerRemove;

enum
{
	SAFEBOX_MONEY_STATE_SAVE,
	SAFEBOX_MONEY_STATE_WITHDRAW,
};

typedef struct command_safebox_money
{
	BYTE		bHeader;
	BYTE		bState;
	DWORD	   dwMoney;
} TPacketCGSafeboxMoney;

typedef struct command_safebox_checkout
{
	BYTE		bHeader;
	BYTE		bSafePos;
	TItemPos	ItemPos;
} TPacketCGSafeboxCheckout;

typedef struct command_safebox_checkin
{
	BYTE		bHeader;
	BYTE		bSafePos;
	TItemPos	ItemPos;
} TPacketCGSafeboxCheckin;

typedef struct command_mall_checkout
{
	BYTE		bHeader;
	BYTE		bMallPos;
	TItemPos	ItemPos;
} TPacketCGMallCheckout;

///////////////////////////////////////////////////////////////////////////////////
// Party

typedef struct command_use_skill
{
	BYTE	bHeader;
	DWORD	dwVnum;
	DWORD	dwTargetVID;
} TPacketCGUseSkill;

typedef struct command_party_invite
{
	BYTE header;
	DWORD vid;
} TPacketCGPartyInvite;

typedef struct command_party_invite_answer
{
	BYTE header;
	DWORD leader_pid;
	BYTE accept;
} TPacketCGPartyInviteAnswer;

typedef struct command_party_remove
{
	BYTE header;
	DWORD pid;
} TPacketCGPartyRemove;

typedef struct command_party_set_state
{
	BYTE byHeader;
	DWORD dwVID;
	BYTE byState;
	BYTE byFlag;
} TPacketCGPartySetState;

typedef struct packet_party_link
{
	BYTE header;
	DWORD pid;
	DWORD vid;
} TPacketGCPartyLink;

typedef struct packet_party_unlink
{
	BYTE header;
	DWORD pid;
	DWORD vid;
} TPacketGCPartyUnlink;

typedef struct command_party_use_skill
{
	BYTE byHeader;
	BYTE bySkillIndex;
	DWORD dwTargetVID;
} TPacketCGPartyUseSkill;

enum
{
	GUILD_SUBHEADER_CG_ADD_MEMBER,
	GUILD_SUBHEADER_CG_REMOVE_MEMBER,
	GUILD_SUBHEADER_CG_CHANGE_GRADE_NAME,
	GUILD_SUBHEADER_CG_CHANGE_GRADE_AUTHORITY,
	GUILD_SUBHEADER_CG_OFFER,
	GUILD_SUBHEADER_CG_POST_COMMENT,
	GUILD_SUBHEADER_CG_DELETE_COMMENT,
	GUILD_SUBHEADER_CG_REFRESH_COMMENT,
	GUILD_SUBHEADER_CG_CHANGE_MEMBER_GRADE,
	GUILD_SUBHEADER_CG_USE_SKILL,
	GUILD_SUBHEADER_CG_CHANGE_MEMBER_GENERAL,
	GUILD_SUBHEADER_CG_GUILD_INVITE_ANSWER,
	GUILD_SUBHEADER_CG_CHARGE_GSP,
	GUILD_SUBHEADER_CG_DEPOSIT_MONEY,
	GUILD_SUBHEADER_CG_WITHDRAW_MONEY,
#ifdef __GUILD_NAMECOLOR_SYSTEM__
	GUILD_SUBHEADER_CG_SET_GUILD_NAMECOLOR,
#endif
#ifdef ENABLE_GUILD_HISTORY
	GUILD_SUBHEADER_CG_REFRESH_HISTORY,
#endif
#ifdef ENABLE_GUILD_BUILDING
	GUILD_SUBHEADER_CG_REFRESH_BUILDING_LIST,
#endif
#ifdef ENABLE_GUILD_PASSIVE_SYSTEM
	GUILD_SUBHEADER_CG_PASSIVE_DELIVERY,
#	ifdef ENABLE_GUILD_PASSIVE_TRANSFER_ITEM
	GUILD_SUBHEADER_CG_PASSIVE_TRANSFER_ANSWER,
	GUILD_SUBHEADER_CG_PASSIVE_TRANSFER_OFFER_ANSWER,
#	endif
#endif
};

typedef struct command_guild
{
	BYTE byHeader;
	BYTE bySubHeader;
} TPacketCGGuild;
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
typedef struct SPacketCGRequestFlag
{
	BYTE	header;
	char	name[CHARACTER_NAME_MAX_LEN + 1];
} TPacketCGRequestFlag;
#endif
typedef struct command_guild_answer_make_guild
{
	BYTE header;
	char guild_name[GUILD_NAME_MAX_LEN+1];
} TPacketCGAnswerMakeGuild;

typedef struct command_give_item
{
	BYTE byHeader;
	DWORD dwTargetVID;
	TItemPos ItemPos;
	DWORD byItemCount;
} TPacketCGGiveItem;

typedef struct SPacketCGHack
{
	BYTE		bHeader;
	char		szBuf[255 + 1];
	char		szInfo[255 + 1];
} TPacketCGHack;

typedef struct packet_cheat_blacklist
{
	BYTE	header;
	char	content[1024];
} TPacketGCCheatBlacklist;

typedef struct command_dungeon
{
	BYTE		bHeader;
	WORD		size;
} TPacketCGDungeon;

#ifdef ENABLE_BUY_WITH_ITEM
typedef struct SShopItemPrice
{
	DWORD		vnum;
	DWORD		count;
} TShopItemPrice;
#endif

// Private Shop
typedef struct SShopItemTable
{
	DWORD		vnum;
	DWORD		count;

#ifdef ENABLE_BUY_WITH_ITEM
	TShopItemPrice	itemprice[MAX_SHOP_PRICES];
#endif

	TItemPos	pos;			// PC ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ì¿ï¿½
#ifdef ENABLE_FULL_YANG
	long long	price;			// PC ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ì¿ï¿½
#else
	DWORD		price;
#endif
	BYTE		display_pos;	//	PC ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ì¿ï¿½, ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½Ä¡.
#if defined(ENABLE_RENEWAL_SHOPEX)
	long alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
	BYTE 	price_type;
	DWORD 	price_vnum;
	SShopItemTable() : price_type(SHOPEX_GOLD), price_vnum(0) {
		memset(&alSockets, 0, sizeof(alSockets));
		memset(&aAttr, 0, sizeof(aAttr));
	}
#endif
} TShopItemTable;

typedef struct SPacketCGRefine
{
	BYTE	header;
	WORD	pos;
	BYTE	type;
	BYTE	special_storage;
#ifdef ENABLE_PITTY_REFINE
	bool	seal_of_god;
#endif
} TPacketCGRefine;

typedef struct SPacketCGChangeName
{
	BYTE header;
	BYTE index;
	char name[CHARACTER_NAME_MAX_LEN+1];
} TPacketCGChangeName;

typedef struct command_client_version
{
	BYTE header;
	char filename[32+1];
	char timestamp[32+1];
} TPacketCGClientVersion;

typedef struct command_client_version2
{
	BYTE header;
	char filename[32+1];
	char timestamp[32+1];
} TPacketCGClientVersion2;

typedef struct command_crc_report
{
	BYTE header;
	BYTE byPackMode;
	DWORD dwBinaryCRC32;
	DWORD dwProcessCRC32;
	DWORD dwRootPackCRC32;
} TPacketCGCRCReport;

enum EPartyExpDistributionType
{
	PARTY_EXP_DISTRIBUTION_NON_PARITY,
	PARTY_EXP_DISTRIBUTION_PARITY,
};

typedef struct command_party_parameter
{
	BYTE		bHeader;
	BYTE		bDistributeMode;
} TPacketCGPartyParameter;

typedef struct command_quest_input_string
{
	BYTE		bHeader;
	char		szString[QUEST_INPUT_STRING_MAX_NUM+1];
} TPacketCGQuestInputString;

typedef struct command_quest_input_long_string
{
	BYTE		bHeader;
	char		szString[QUEST_INPUT_STRING_LONG_MAX_NUM];
} TPacketCGQuestInputLongString;

typedef struct command_quest_confirm
{
	BYTE header;
	BYTE answer;
	DWORD requestPID;
} TPacketCGQuestConfirm;

typedef struct command_script_select_item
{
	BYTE header;
	DWORD selection;
} TPacketCGScriptSelectItem;

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// From Server
enum EPhase
{
	PHASE_CLOSE,				// ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ (ï¿½Ç´ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½)
	PHASE_HANDSHAKE,			// ï¿½Ç¼ï¿½..;;
	PHASE_LOGIN,				// ï¿½Î±ï¿½ï¿½ï¿½ ï¿½ï¿½
	PHASE_SELECT,				// Ä³ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ È­ï¿½ï¿½
	PHASE_LOADING,				// ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ ï¿½Îµï¿½ È­ï¿½ï¿½
	PHASE_GAME,					// ï¿½ï¿½ï¿½ï¿½ È­ï¿½ï¿½
	PHASE_DEAD,					// ï¿½×¾ï¿½ï¿½ï¿½ ï¿½ï¿½.. (ï¿½ï¿½ï¿½ï¿½ ï¿½È¿ï¿½ ï¿½Ö´ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½..)

	PHASE_DBCLIENT_CONNECTING,	// ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	PHASE_DBCLIENT,				// ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	PHASE_P2P,					// ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	PHASE_AUTH,					// ï¿½Î±ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½
};

typedef struct packet_phase
{
	BYTE		header;
	BYTE		phase;
} TPacketGCPhase;

typedef struct packet_blank		// ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½Å¶.
{
	BYTE		header;
} TPacketGCBlank;

typedef struct packet_blank_dynamic
{
	BYTE		header;
	WORD		size;
} TPacketGCBlankDynamic;

typedef struct packet_header_handshake
{
	BYTE		header;
	DWORD		dwHandshake;
	DWORD		dwTime;
	int32_t		lDelta;
} TPacketGCHandshake;

typedef struct packet_header_bindudp
{
	BYTE		header;
	DWORD		addr;
	WORD		port;
} TPacketGCBindUDP;

typedef struct packet_header_dynamic_size
{
	BYTE		header;
	WORD		size;
} TDynamicSizePacketHeader;

#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
typedef struct packet_header_large_dynamic_size
{
	BYTE		header;
	int			size;
} TLargeDynamicSizePacketHeader;
#endif

typedef struct SSimplePlayerInformation
{
	DWORD				dwID;
	char				szName[CHARACTER_NAME_MAX_LEN + 1];
	BYTE				byJob;
	BYTE				byLevel;
	DWORD				dwPlayMinutes;
	BYTE				byST, byHT, byDX, byIQ;
//	DWORD				wParts[CRaceData::PART_MAX_NUM];
	uint32_t			wMainPart;
	BYTE				bChangeName;
	uint32_t			wHairPart;
	#ifdef ENABLE_SASH_SYSTEM
	uint32_t			wSashPart;
	#endif
#ifdef ENABLE_INTROSELECT_EQUIP
	uint32_t			wWeaponPart;
	uint32_t			wAuraPart;
#endif
	// Select: wHairPart = visual (costume), wHairBasePart = base (part_hair). Same size as old bDummy[4].
	uint32_t			wHairBasePart;
	int32_t				x, y;
	int32_t				lAddr;
	WORD				wPort;
	BYTE				bySkillGroup;
#ifdef ENABLE_YOHARA_SYSTEM
	BYTE				byConquerorLevel;
	BYTE				bySungmaST, bySungmaHP, bySungmaMove, bySungmaInmune;
#endif

} TSimplePlayerInformation;

typedef struct packet_login_success3
{
	BYTE						header;
	TSimplePlayerInformation	akSimplePlayerInformation[PLAYER_PER_ACCOUNT3];
	DWORD						guild_id[PLAYER_PER_ACCOUNT3];
	char						guild_name[PLAYER_PER_ACCOUNT3][GUILD_NAME_MAX_LEN+1];
	DWORD handle;
	DWORD random_key;
#ifdef ENABLE_WARP_KEY
	uint8_t	warp_key[WARP_KEY_MAX_LEN];
#endif
} TPacketGCLoginSuccess3;

typedef struct packet_login_success4
{
	BYTE						header;
	TSimplePlayerInformation	akSimplePlayerInformation[PLAYER_PER_ACCOUNT4];
	DWORD						guild_id[PLAYER_PER_ACCOUNT4];
	char						guild_name[PLAYER_PER_ACCOUNT4][GUILD_NAME_MAX_LEN+1];
	DWORD handle;
	DWORD random_key;
#ifdef ENABLE_WARP_KEY
	uint8_t	warp_key[WARP_KEY_MAX_LEN];
#endif
} TPacketGCLoginSuccess4;
#ifdef ENABLE_PLAYER_PER_ACCOUNT5
typedef struct packet_login_success5
{
	BYTE						header;
	TSimplePlayerInformation	akSimplePlayerInformation[PLAYER_PER_ACCOUNT5];
	DWORD						guild_id[PLAYER_PER_ACCOUNT5];
	char						guild_name[PLAYER_PER_ACCOUNT5][GUILD_NAME_MAX_LEN+1];
	DWORD handle;
	DWORD random_key;
#ifdef ENABLE_WARP_KEY
	uint8_t	warp_key[WARP_KEY_MAX_LEN];
#endif
} TPacketGCLoginSuccess5;
#endif

enum { LOGIN_STATUS_MAX_LEN = 8 };
typedef struct packet_login_failure
{
	BYTE	header;
	char	szStatus[LOGIN_STATUS_MAX_LEN + 1];
} TPacketGCLoginFailure;

typedef struct command_player_create
{
	BYTE		header;
	BYTE		index;
	char		name[CHARACTER_NAME_MAX_LEN + 1];
	WORD		job;
	BYTE		shape;
	BYTE		CON;
	BYTE		INT;
	BYTE		STR;
	BYTE		DEX;
} TPacketCGCreateCharacter;
#ifdef ENABLE_SUPPORT_SYSTEM
typedef struct support_use_skill
{
	BYTE	bHeader;
	DWORD	dwVnum;
	DWORD	dwVid;
	DWORD	dwLevel;
}TPacketGCSupportUseSkill;
#endif
typedef struct command_player_create_success
{
	BYTE						header;
	BYTE						bAccountCharacterSlot;
	TSimplePlayerInformation	kSimplePlayerInfomation;
} TPacketGCPlayerCreateSuccess;

typedef struct command_create_failure
{
	BYTE	header;
	BYTE	bType;
} TPacketGCCreateFailure;

typedef struct command_player_delete
{
	BYTE		header;
	BYTE		index;
	char		szPrivateCode[PRIVATE_CODE_LENGTH];
} TPacketCGDestroyCharacter;

typedef struct command_player_hair_change
{
	BYTE		header;
	BYTE		index;
	int			hairIndex;
} TPacketCGChangeCharacterHair;

typedef struct packet_player_delete_success
{
	BYTE		header;
	BYTE		account_index;
} TPacketGCDestroyCharacterSuccess;

typedef struct packet_player_delete_failure
{
	BYTE		header;
	BYTE		reason;		// 0 = nu se poate sterge, 1 = cod/parola gresita
} TPacketGCDestroyCharacterFailure;

enum
{
	ADD_CHARACTER_STATE_DEAD   = (1 << 0),
	ADD_CHARACTER_STATE_SPAWN  = (1 << 1),
	ADD_CHARACTER_STATE_GUNGON = (1 << 2),
	ADD_CHARACTER_STATE_KILLER = (1 << 3),
	ADD_CHARACTER_STATE_PARTY  = (1 << 4),
#ifdef ENABLE_AFK_SYSTEM
	ADD_CHARACTER_STATE_AFK    = (1 << 5),
#endif
};

enum EPKModes
{
	PK_MODE_PEACE,
	PK_MODE_REVENGE,
	PK_MODE_FREE,
	PK_MODE_PROTECT,
	PK_MODE_GUILD,
#ifdef TOURNAMENT_PVP_SYSTEM
	PK_MODE_TEAM_A,
	PK_MODE_TEAM_B,
#endif
	PK_MODE_FEAR,

	PK_MODE_MAX_NUM,
};

// 2004.11.20.myevan.CRaceData::PART_MAX_NUM ï¿½ï¿½ï¿½ï¿½ï¿½Ï°ï¿½ ï¿½ï¿½ï¿½ï¿½ - ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½Ï´Â°Í°ï¿½ ï¿½ï¿½Ä¡ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
enum ECharacterEquipmentPart
{
	CHR_EQUIPPART_ARMOR,
	CHR_EQUIPPART_WEAPON,
	CHR_EQUIPPART_HEAD,
	CHR_EQUIPPART_HAIR,
	#ifdef ENABLE_SASH_SYSTEM
	CHR_EQUIPPART_SASH,
	#endif
	CHR_PART_ARROW_TYPE,
#ifdef ENABLE_AURA_SYSTEM
	CHR_EQUIPPART_AURA,
#endif
	CHR_EQUIPPART_NUM,
};

#ifdef ENABLE_SHINING_SYSTEM
enum EShiningParts
{
	CHR_SHINING_WEAPON_1,
	// CHR_SHINING_WEAPON_2,
	// CHR_SHINING_WEAPON_3,
	CHR_SHINING_ARMOR_1,
	// CHR_SHINING_ARMOR_2,
	// CHR_SHINING_ARMOR_3,
	CHR_SHINING_SPECIAL,
	CHR_SHINING_NUM,
};
#endif

typedef struct packet_char_additional_info
{
	BYTE	header;
	DWORD   dwVID;
	char	name[CHARACTER_NAME_MAX_LEN + 1];
	DWORD	awPart[CHR_EQUIPPART_NUM];
	BYTE	bEmpire;
	DWORD   dwGuildID;
	DWORD   dwLevel;
#ifdef ENABLE_YOHARA_SYSTEM
	DWORD	dwConquerorLevel;
#endif

#ifdef ENABLE_ALIGNMENT_SYSTEM
	int		sAlignment;
#else
	short	sAlignment;
#endif
	BYTE	bPKMode;
	DWORD   dwMountVnum;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	BYTE	dwNewIsGuildName;
#endif
#if defined(WJ_COMBAT_ZONE)
	BYTE	combat_zone_rank;
	DWORD	combat_zone_points;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	BYTE	language;
#endif
#ifdef ENABLE_SHINING_SYSTEM
	DWORD	adwShining[CHR_SHINING_NUM];
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD dwSkillColor[ESkillColorLength::MAX_SKILL_COUNT + MAX_BUFF_COUNT][ESkillColorLength::MAX_EFFECT_COUNT];
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD dwEffectColor[EEffectColorLength::MAX_EFFECT_COLOR_SLOTS][EEffectColorLength::MAX_EFFECT_COLOR_LAYERS];
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	DWORD dwWeaponTraceColor;
#endif
#ifdef __SKILL_COSTUME__
	BYTE bSkillMotion[ESkillMotionLength::MAX_SKILL_COUNT + ESkillMotionLength::MAX_BUFF_COUNT];
#endif
#ifdef __ACHIEVEMENT__
	WORD wAchievementTitle;
	BYTE bAchievementCustomTitleStatus;
	char szAchievementCustomTitle[ACHIEVEMENT_CUSTOM_TITLE_MAX_LEN + 1];
	BYTE bAchievementCustomTitleText[3];
	BYTE bAchievementCustomTitleOutline[4];
#endif
#ifdef ENABLE_GAME_STATISTICS
	// 0=none, 1=gold(title_1000), 2=red(title_1001), 3=blue(title_1002)
	BYTE bRankingTitleIndex;
#endif
#ifdef ENABLE_PLAYTIME_ICON
	DWORD	dwPlayTime;
#endif
} TPacketGCCharacterAdditionalInfo;

typedef struct packet_add_char
{
	BYTE		header;
	DWORD		dwVID;
	float		angle;
	long		x;
	long		y;
	long		z;
	BYTE		bType;
	DWORD		wRaceNum;
	WORD		bMovingSpeed;
	BYTE		bAttackSpeed;
	BYTE		bStateFlag;
	DWORD		dwAffectFlag[3];
} TPacketGCCharacterAdd;

typedef struct packet_add_char2
{
	BYTE		header;

	DWORD	   dwVID;

	char		name[CHARACTER_NAME_MAX_LEN + 1];

	float	   angle;
	long		x;
	long		y;
	long		z;

	BYTE		bType;
	WORD		wRaceNum;
	DWORD		awPart[CHR_EQUIPPART_NUM];
	WORD		bMovingSpeed;
	BYTE		bAttackSpeed;

	BYTE		bStateFlag;
	DWORD	   dwAffectFlag[3];		// ??
	BYTE		bEmpire;

	DWORD	   dwGuild;
	short	   sAlignment;
	BYTE		bPKMode;
	DWORD		dwMountVnum;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	BYTE		dwNewIsGuildName;
#endif
} TPacketGCCharacterAdd2;

typedef struct packet_update_char
{
	BYTE		header;
	DWORD	   dwVID;

	DWORD		awPart[CHR_EQUIPPART_NUM];
	short		bMovingSpeed;
	BYTE		bAttackSpeed;

	BYTE		bStateFlag;
	DWORD	   dwAffectFlag[3];

	DWORD		dwGuildID;
#ifdef ENABLE_ALIGNMENT_SYSTEM
	int			sAlignment;
#else
	short		sAlignment;
#endif
#ifdef NEW_PET_SYSTEM
	DWORD		dwLevel;
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	DWORD	dwConquerorLevel;
#endif

	BYTE		bPKMode;
	DWORD		dwMountVnum;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	BYTE		dwNewIsGuildName;
#endif
#if defined(WJ_COMBAT_ZONE)
	BYTE	combat_zone_rank;
	DWORD	combat_zone_points;
#endif
#ifdef ENABLE_SHINING_SYSTEM
	DWORD	adwShining[CHR_SHINING_NUM];
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD dwSkillColor[ESkillColorLength::MAX_SKILL_COUNT + MAX_BUFF_COUNT][ESkillColorLength::MAX_EFFECT_COUNT];
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD dwEffectColor[EEffectColorLength::MAX_EFFECT_COLOR_SLOTS][EEffectColorLength::MAX_EFFECT_COLOR_LAYERS];
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	DWORD dwWeaponTraceColor;
#endif
#ifdef __SKILL_COSTUME__
	BYTE bSkillMotion[ESkillMotionLength::MAX_SKILL_COUNT + ESkillMotionLength::MAX_BUFF_COUNT];
#endif
#ifdef __ACHIEVEMENT__
	WORD wAchievementTitle;
	BYTE bAchievementCustomTitleStatus;
	char szAchievementCustomTitle[ACHIEVEMENT_CUSTOM_TITLE_MAX_LEN + 1];
	BYTE bAchievementCustomTitleText[3];
	BYTE bAchievementCustomTitleOutline[4];
#endif
#ifdef ENABLE_GAME_STATISTICS
	BYTE bRankingTitleIndex;
#endif
#ifdef ENABLE_PLAYTIME_ICON
	DWORD	dwPlayTime;
#endif
} TPacketGCCharacterUpdate;

typedef struct packet_update_char2
{
	BYTE		header;
	DWORD	   dwVID;

	DWORD		awPart[CHR_EQUIPPART_NUM];
	short		bMovingSpeed;
	BYTE		bAttackSpeed;

	BYTE		bStateFlag;
	DWORD	   dwAffectFlag[3];

	DWORD		dwGuildID;
	short	   sAlignment;
	BYTE		bPKMode;
	DWORD		dwMountVnum;

#ifdef ENABLE_SHINING_SYSTEM
	DWORD	adwShining[CHR_SHINING_NUM];
#endif
	
} TPacketGCCharacterUpdate2;

typedef struct packet_del_char
{
	BYTE	header;
	DWORD	dwVID;
} TPacketGCCharacterDelete;

#ifdef ENABLE_ENTITY_LOADING
using TPacketGCEntity = struct SPacketGCEntity
{
	BYTE bHeader;
	WORD wSize;
};

using TPacketEntityInfo = struct SPacketEntityInfo
{
	DWORD dwVID;
	DWORD dwRaceVNum;
	DWORD wPart[CHR_EQUIPPART_NUM];
	long xPos, yPos;
};
#endif

#ifdef ENABLE_TRACK_FARM
enum EFarmingSessionCGSubHeader
{
	FARMING_SESSION_CG_START = 0,
	FARMING_SESSION_CG_STOP = 1,
	FARMING_SESSION_CG_RESET = 2,
	FARMING_SESSION_CG_REQUEST_SYNC = 3,
};

enum EFarmingSessionGCSubHeader
{
	FARMING_SESSION_GC_STATE = 0,
	FARMING_SESSION_GC_COUNTERS = 1,
	FARMING_SESSION_GC_ITEMS = 2,
	FARMING_SESSION_GC_SYSTEM_STATE = 3,
};

enum EFarmingSessionState
{
	FARMING_SESSION_STATE_IDLE = 0,
	FARMING_SESSION_STATE_RUNNING = 1,
	FARMING_SESSION_STATE_PAUSED = 2,
};

enum EFarmingSessionReason
{
	FARMING_SESSION_REASON_START_ACK = 0,
	FARMING_SESSION_REASON_STOP_ACK = 1,
	FARMING_SESSION_REASON_RESET_ACK = 2,
	FARMING_SESSION_REASON_SYNC_FOUND = 3,
	FARMING_SESSION_REASON_SYNC_MISSING = 4,
	FARMING_SESSION_REASON_NOOP_ACK = 5,
	FARMING_SESSION_REASON_AUTO_PAUSED = 6,
};

typedef struct SPacketCGFarmingSession
{
	BYTE	header;
	BYTE	subheader;
} TPacketCGFarmingSession;

typedef struct SPacketGCFarmingSession
{
	BYTE	header;
	WORD	size;
	BYTE	subheader;
} TPacketGCFarmingSession;

typedef struct SPacketGCFarmingSessionState
{
	BYTE	state;
	BYTE	reason;
	DWORD	elapsedSec;
} TPacketGCFarmingSessionState;

typedef struct SPacketGCFarmingSessionCounters
{
	DWORD	stones;
	DWORD	bosses;
	DWORD	monsters;
	long long yangDelta;
} TPacketGCFarmingSessionCounters;

typedef struct SFarmingSessionItem
{
	DWORD	vnum;
	DWORD	totalCount;
	long long unitPrice;
} TFarmingSessionItem;

typedef struct SPacketGCFarmingSessionItems
{
	BYTE	isFull;
	WORD	overflowTypes;
	WORD	count;
} TPacketGCFarmingSessionItems;

typedef struct SPacketGCFarmingSessionSystemState
{
	BYTE	enabled;
} TPacketGCFarmingSessionSystemState;
#endif

typedef struct packet_GlobalTime
{
	BYTE	header;
	float	GlobalTime;
} TPacketGCGlobalTime;

enum EChatType
{
	CHAT_TYPE_TALKING,  /* ï¿½×³ï¿½ Ã¤ï¿½ï¿½ */
	CHAT_TYPE_INFO,	 /* ï¿½ï¿½ï¿½ï¿½ (ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½, ï¿½ï¿½ï¿½ï¿½Ä¡ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½. ï¿½ï¿½) */
	CHAT_TYPE_NOTICE,   /* ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ */
	CHAT_TYPE_PARTY,	/* ï¿½ï¿½Æ¼ï¿½ï¿½ */
	CHAT_TYPE_GUILD,	/* ï¿½ï¿½å¸» */
	CHAT_TYPE_COMMAND,	/* ï¿½ï¿½ï¿½ï¿½ */
	CHAT_TYPE_SHOUT,	/* ï¿½ï¿½Ä¡ï¿½ï¿½ */
	CHAT_TYPE_WHISPER,	// ï¿½ï¿½ï¿½ï¿½ï¿½Í´ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ê´ï¿½ Only Client Enum
	CHAT_TYPE_BIG_NOTICE,
	CHAT_TYPE_UNUSED_9,
	// CHAT_TYPE_UNK_10,
#ifdef ENABLE_DICE_SYSTEM
	CHAT_TYPE_DICE_INFO, //11
#endif
#if defined(__CHAT_SETTINGS__)
	CHAT_TYPE_EXP_INFO,
	CHAT_TYPE_ITEM_INFO,
	CHAT_TYPE_MONEY_INFO,
#endif
#ifdef dracaryS_DUNGEON_LIB
	CHAT_TYPE_MISSION,
#endif
	CHAT_TYPE_MAX_NUM,
};

typedef struct packet_chatting
{
	BYTE	header;
	WORD	size;
	BYTE	type;
	DWORD	dwVID;
	BYTE	bEmpire;
} TPacketGCChat;

typedef struct packet_whisper   // ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½Å¶
{
	BYTE		bHeader;
	WORD		wSize;
	BYTE		bType;
	char		szNameFrom[CHARACTER_NAME_MAX_LEN + 1];
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	BYTE		bLanguage;
	BYTE		bEmpire;
#endif
} TPacketGCWhisper;

typedef struct packet_stun
{
	BYTE		header;
	DWORD		vid;
} TPacketGCStun;
#if defined(WJ_COMBAT_ZONE)
enum EPacketCGCombatZoneSubHeaderType
{
	COMBAT_ZONE_SUB_HEADER_NONE,
	COMBAT_ZONE_SUB_HEADER_ADD_LEAVING_TARGET,
	COMBAT_ZONE_SUB_HEADER_REMOVE_LEAVING_TARGET,	
	COMBAT_ZONE_SUB_HEADER_FLASH_ON_MINIMAP,
	COMBAT_ZONE_SUB_HEADER_OPEN_RANKING,
	COMBAT_ZONE_SUB_HEADER_REFRESH_SHOP,
	COMBAT_ZONE_SUB_HEADER_MP,
	COMBAT_ZONE_SUB_HEADER_BONUS_CLEAR,
	COMBAT_ZONE_SUB_HEADER_BONUS,
	COMBAT_ZONE_SUB_HEADER_TIME,

};

typedef struct SPacketCGCombatZoneRequestAction
{
	BYTE	header;
	int		action;
	int		value;
} TPacketCGCombatZoneRequestAction;

typedef struct SPacketGCCombatZoneRanking
{
	int		rank;
	char	name[12 + 1];
	int		empire;
	int		points;
} TPacketGCCombatZoneRanking;

typedef struct SPacketGCCombatZoneRankingData
{
	BYTE header;
	TPacketGCCombatZoneRanking rankingData[11];
} TPacketGCCombatZoneRankingData;

typedef struct SPacketGCSendCombatZone
{
	BYTE	header;
	DWORD	sub_header;
	DWORD	m_pInfoData[4];
	DWORD	m_pDataDays[7][8];
	bool	m_pDataDaysCheck[7];
	bool	isRunning;
} TPacketGCSendCombatZone;
#endif

#ifdef RENEWAL_DEAD_PACKET
enum EReviveTypes
{
	REVIVE_TYPE_HERE,
	REVIVE_TYPE_TOWN,
	REVIVE_TYPE_AUTO_TOWN,
	REVIVE_TYPE_MAX
};
#endif
typedef struct packet_dead
{
#ifdef RENEWAL_DEAD_PACKET
	packet_dead() {	memset(&t_d, 0, sizeof(t_d)); }
#endif
	BYTE	header;
	DWORD	vid;
#ifdef RENEWAL_DEAD_PACKET
	BYTE	t_d[REVIVE_TYPE_MAX];
#endif
} TPacketGCDead;

#if defined(GUILD_RANK_SYSTEM)
enum GUILD_RANK
{
	SUBHEADER_GUILD_RANKING_SEND,
	SUBHEADER_GUILD_RANKING_OPEN,
	HEADER_GC_GUILD_RANKING = 161,
};
typedef struct packet_guild_ranking_send
{
	BYTE	header;
	BYTE	subheader;
	int	id;
	char	szGuildName[GUILD_NAME_MAX_LEN + 1];
	char	szOwnerName[CHARACTER_NAME_MAX_LEN + 1];
	int	level;
	int	point;
	int	win;
	int draw;
	int loss;
} TPacketGCGuildRankingSend;
#endif

typedef struct packet_main_character
{
	BYTE		header;
	DWORD	   dwVID;
	WORD		wRaceNum;
	char		szName[CHARACTER_NAME_MAX_LEN + 1];
	long		lX, lY, lZ;
	BYTE		bySkillGroup;
} TPacketGCMainCharacter;

// SUPPORT_BGM
typedef struct packet_main_character2_empire
{
	BYTE		header;
	DWORD	   dwVID;
	WORD		wRaceNum;
	char		szName[CHARACTER_NAME_MAX_LEN + 1];
	long		lX, lY, lZ;
	BYTE		byEmpire;
	BYTE		bySkillGroup;
} TPacketGCMainCharacter2_EMPIRE;

typedef struct packet_main_character3_bgm
{
	enum
	{
		MUSIC_NAME_MAX_LEN = 24,
	};
	BYTE		header;
	DWORD	   dwVID;
	WORD		wRaceNum;
	char		szUserName[CHARACTER_NAME_MAX_LEN + 1];
	char		szBGMName[MUSIC_NAME_MAX_LEN + 1];
	long		lX, lY, lZ;
	BYTE		byEmpire;
	BYTE		bySkillGroup;
} TPacketGCMainCharacter3_BGM;

typedef struct packet_main_character4_bgm_vol
{
	enum
	{
		MUSIC_NAME_MAX_LEN = 24,
	};
	BYTE		header;
	DWORD	   dwVID;
	WORD		wRaceNum;
	char		szUserName[CHARACTER_NAME_MAX_LEN + 1];
	char		szBGMName[MUSIC_NAME_MAX_LEN + 1];
	float		fBGMVol;
	long		lX, lY, lZ;
	BYTE		byEmpire;
	BYTE		bySkillGroup;
} TPacketGCMainCharacter4_BGM_VOL;
// END_OF_SUPPORT_BGM

enum EPointTypes
{
	POINT_NONE,				 // 0
	POINT_LEVEL,				// 1
	POINT_VOICE,				// 2
	POINT_EXP,				  // 3
	POINT_NEXT_EXP,			 // 4
	POINT_HP,				   // 5
	POINT_MAX_HP,			   // 6
	POINT_SP,				   // 7
	POINT_MAX_SP,			   // 8
	POINT_STAMINA,			  // 9  ï¿½ï¿½ï¿½×¹Ì³ï¿½
	POINT_MAX_STAMINA,		  // 10 ï¿½Ö´ï¿½ ï¿½ï¿½ï¿½×¹Ì³ï¿½

	POINT_GOLD,				 // 11
	POINT_ST,				   // 12 ï¿½Ù·ï¿½
	POINT_HT,				   // 13 Ã¼ï¿½ï¿½
	POINT_DX,				   // 14 ï¿½ï¿½Ã¸ï¿½ï¿½
	POINT_IQ,				   // 15 ï¿½ï¿½ï¿½Å·ï¿½
	POINT_ATT_POWER,			// 16 ï¿½ï¿½ï¿½Ý·ï¿½
	POINT_ATT_SPEED,			// 17 ï¿½ï¿½ï¿½Ý¼Óµï¿½
	POINT_EVADE_RATE,		   // 18 È¸ï¿½ï¿½ï¿½ï¿½
	POINT_MOV_SPEED,			// 19 ï¿½Ìµï¿½ï¿½Óµï¿½
	POINT_DEF_GRADE,			// 20 ï¿½ï¿½ï¿½ï¿½ï¿½
	POINT_CASTING_SPEED,		// 21 ï¿½Ö¹ï¿½ï¿½Óµï¿½ (ï¿½ï¿½Ù¿ï¿½Å¸ï¿½ï¿½*100) / (100 + ï¿½Ì°ï¿½) = ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½Ù¿ï¿½ Å¸ï¿½ï¿½
	POINT_MAGIC_ATT_GRADE,	  // 22 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½Ý·ï¿½
	POINT_MAGIC_DEF_GRADE,	  // 23 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	POINT_EMPIRE_POINT,		 // 24 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	POINT_LEVEL_STEP,		   // 25 ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ü°ï¿½.. (1 2 3 ï¿½ï¿½ ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½, 4 ï¿½Ç¸ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½)
	POINT_STAT,				 // 26 ï¿½É·ï¿½Ä¡ ï¿½Ã¸ï¿½ ï¿½ï¿½ ï¿½Ö´ï¿½ ï¿½ï¿½ï¿½ï¿½
	POINT_SUB_SKILL,			// 27 ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½Å³ ï¿½ï¿½ï¿½ï¿½Æ®
	POINT_SKILL,				// 28 ï¿½ï¿½Æ¼ï¿½ï¿½ ï¿½ï¿½Å³ ï¿½ï¿½ï¿½ï¿½Æ®
//	POINT_SKILL_PASV,		   // 27 ï¿½Ð½Ãºï¿½ ï¿½ï¿½ï¿½ ï¿½Ã¸ï¿½ ï¿½ï¿½ ï¿½Ö´ï¿½ ï¿½ï¿½ï¿½ï¿½
//	POINT_SKILL_ACTIVE,		 // 28 ï¿½ï¿½Æ¼ï¿½ï¿½ ï¿½ï¿½Å³ ï¿½ï¿½ï¿½ï¿½Æ®
	POINT_MIN_ATK,				// 29 ï¿½Ö¼ï¿½ ï¿½Ä±ï¿½ï¿½ï¿½
	POINT_MAX_ATK,				// 30 ï¿½Ö´ï¿½ ï¿½Ä±ï¿½ï¿½ï¿½
	POINT_PLAYTIME,			 // 31 ï¿½Ã·ï¿½ï¿½Ì½Ã°ï¿½
	POINT_HP_REGEN,			 // 32 HP È¸ï¿½ï¿½ï¿½ï¿½
	POINT_SP_REGEN,			 // 33 SP È¸ï¿½ï¿½ï¿½ï¿½

	POINT_BOW_DISTANCE,		 // 34 È° ï¿½ï¿½ï¿½ï¿½ï¿½Å¸ï¿½ ï¿½ï¿½ï¿½ï¿½Ä¡ (meter)

	POINT_HP_RECOVERY,		  // 35 Ã¼ï¿½ï¿½ È¸ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	POINT_SP_RECOVERY,		  // 36 ï¿½ï¿½ï¿½Å·ï¿½ È¸ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½

	POINT_POISON_PCT,		   // 37 ï¿½ï¿½ È®ï¿½ï¿½
	POINT_STUN_PCT,			 // 38 ï¿½ï¿½ï¿½ï¿½ È®ï¿½ï¿½
	POINT_SLOW_PCT,			 // 39 ï¿½ï¿½ï¿½Î¿ï¿½ È®ï¿½ï¿½
	POINT_CRITICAL_PCT,		 // 40 Å©ï¿½ï¿½Æ¼ï¿½ï¿½ È®ï¿½ï¿½
	POINT_PENETRATE_PCT,		// 41 ï¿½ï¿½ï¿½ï¿½Å¸ï¿½ï¿½ È®ï¿½ï¿½
	POINT_CURSE_PCT,			// 42 ï¿½ï¿½ï¿½ï¿½ È®ï¿½ï¿½

	POINT_ATTBONUS_HUMAN,	   // 43 ï¿½Î°ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_ANIMAL,	  // 44 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ % ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_ORC,		 // 45 ï¿½ï¿½ï¿½Í¿ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ % ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_MILGYO,	  // 46 ï¿½Ð±ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ % ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_UNDEAD,	  // 47 ï¿½ï¿½Ã¼ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ % ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_DEVIL,	   // 48 ï¿½ï¿½ï¿½ï¿½(ï¿½Ç¸ï¿½)ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ % ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_INSECT,	  // 49 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_FIRE,		// 50 È­ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_ICE,		 // 51 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	POINT_ATTBONUS_DESERT,	  // 52 ï¿½ç¸·ï¿½ï¿½
	POINT_ATTBONUS_MONSTER,	 // 53 UNUSED0
	POINT_ATTBONUS_WARRIOR,	 // 54 UNUSED1
	POINT_ATTBONUS_ASSASSIN,	 // 55 UNUSED2
	POINT_ATTBONUS_SURA,	 // 56 UNUSED3
	POINT_ATTBONUS_SHAMAN,	 // 57 UNUSED4
	POINT_ATTBONUS_TREE,	 // 58 UNUSED5
	POINT_RESIST_WARRIOR,	 // 59 UNUSED6
	POINT_RESIST_ASSASSIN,	 // 60 UNUSED7
	POINT_RESIST_SURA,	 // 61 UNUSED8
	POINT_RESIST_SHAMAN,	 // 62 UNUSED9

	POINT_STEAL_HP,			 // 63 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	POINT_STEAL_SP,			 // 64 ï¿½ï¿½ï¿½Å·ï¿½ ï¿½ï¿½ï¿½ï¿½

	POINT_MANA_BURN_PCT,		// 65 ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½

	/// ï¿½ï¿½ï¿½Ø½ï¿½ ï¿½ï¿½ï¿½Ê½ï¿½ ///

	POINT_DAMAGE_SP_RECOVER,	// 66 ï¿½ï¿½ï¿½Ý´ï¿½ï¿½ï¿½ ï¿½ï¿½ ï¿½ï¿½ï¿½Å·ï¿½ È¸ï¿½ï¿½ È®ï¿½ï¿½

	POINT_BLOCK,				// 67 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	POINT_DODGE,				// 68 È¸ï¿½ï¿½ï¿½ï¿½

	POINT_RESIST_SWORD,		 // 69
	POINT_RESIST_TWOHAND,	   // 70
	POINT_RESIST_DAGGER,		// 71
	POINT_RESIST_BELL,		  // 72
	POINT_RESIST_FAN,		   // 73
	POINT_RESIST_BOW,		   // 74  È­ï¿½ï¿½   ï¿½ï¿½ï¿½ï¿½   : ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	POINT_RESIST_FIRE,		  // 75  È­ï¿½ï¿½   ï¿½ï¿½ï¿½ï¿½   : È­ï¿½ï¿½ï¿½ï¿½ï¿½Ý¿ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	POINT_RESIST_ELEC,		  // 76  ï¿½ï¿½ï¿½ï¿½   ï¿½ï¿½ï¿½ï¿½   : ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½Ý¿ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	POINT_RESIST_MAGIC,		 // 77  ï¿½ï¿½ï¿½ï¿½   ï¿½ï¿½ï¿½ï¿½   : ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	POINT_RESIST_WIND,		  // 78  ï¿½Ù¶ï¿½   ï¿½ï¿½ï¿½ï¿½   : ï¿½Ù¶ï¿½ï¿½ï¿½ï¿½Ý¿ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½

	POINT_REFLECT_MELEE,		// 79 ï¿½ï¿½ï¿½ï¿½ ï¿½Ý»ï¿½

	/// Æ¯ï¿½ï¿½ ï¿½ï¿½ï¿½Ø½ï¿½ ///
	POINT_REFLECT_CURSE,		// 80 ï¿½ï¿½ï¿½ï¿½ ï¿½Ý»ï¿½
	POINT_POISON_REDUCE,		// 81 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½

	/// ï¿½ï¿½ ï¿½Ò¸ï¿½ï¿½ ///
	POINT_KILL_SP_RECOVER,	  // 82 ï¿½ï¿½ ï¿½Ò¸ï¿½ï¿½ MP È¸ï¿½ï¿½
	POINT_EXP_DOUBLE_BONUS,	 // 83
	POINT_GOLD_DOUBLE_BONUS,	// 84
	POINT_ITEM_DROP_BONUS,	  // 85

	/// È¸ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ///
	POINT_POTION_BONUS,		 // 86
	POINT_KILL_HP_RECOVERY,	  // 87

	POINT_IMMUNE_STUN,		  // 88
	POINT_IMMUNE_SLOW,		  // 89
	POINT_IMMUNE_FALL,		  // 90
	//////////////////

	POINT_PARTY_ATT_GRADE,	  // 91
	POINT_PARTY_DEF_GRADE,	  // 92

	POINT_ATT_BONUS,			// 93
	POINT_DEF_BONUS,			// 94

	POINT_ATT_GRADE_BONUS,			// 95
	POINT_DEF_GRADE_BONUS,			// 96
	POINT_MAGIC_ATT_GRADE_BONUS,	// 97
	POINT_MAGIC_DEF_GRADE_BONUS,	// 98

	POINT_RESIST_NORMAL_DAMAGE,		// 99

	POINT_STAT_RESET_COUNT = 112,
	POINT_HORSE_SKILL = 113,

	POINT_MALL_ATTBONUS,		// 114 ï¿½ï¿½ï¿½Ý·ï¿½ +x%
	POINT_MALL_DEFBONUS,		// 115 ï¿½ï¿½ï¿½ï¿½ +x%
	POINT_MALL_EXPBONUS,		// 116 ï¿½ï¿½ï¿½ï¿½Ä¡ +x%
	POINT_MALL_ITEMBONUS,		// 117 ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ x/10ï¿½ï¿½
	POINT_MALL_GOLDBONUS,		// 118 ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ x/10ï¿½ï¿½
	POINT_MAX_HP_PCT,			// 119 ï¿½Ö´ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ +x%
	POINT_MAX_SP_PCT,			// 120 ï¿½Ö´ï¿½ï¿½ï¿½ï¿½Å·ï¿½ +x%

	POINT_SKILL_DAMAGE_BONUS,	   // 121 ï¿½ï¿½Å³ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ *(100+x)%
	POINT_NORMAL_HIT_DAMAGE_BONUS,  // 122 ï¿½ï¿½Å¸ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ *(100+x)%

	POINT_SKILL_DEFEND_BONUS,	   // 123 ï¿½ï¿½Å³ ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½
	POINT_NORMAL_HIT_DEFEND_BONUS,  // 124

	POINT_ENERGY = 128,				// 128 ï¿½ï¿½ï¿½

	// ï¿½ï¿½ï¿½ ui ï¿½ï¿½.
	// ï¿½Ì·ï¿½ï¿½ï¿½ ï¿½Ï°ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½Ê¾ï¿½ï¿½ï¿½ï¿½ï¿½,
	// uiTaskBarï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ affectï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½,
	// ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ Å¬ï¿½ó¸®¾ï¿½Æ®ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ blend_affectï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ê¾ï¿½,
	// ï¿½Ó½Ã·ï¿½ ï¿½Ì·ï¿½ï¿½ï¿½ ï¿½Ð´ï¿½.
	POINT_ENERGY_END_TIME = 129,	// 129 ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½Ã°ï¿½
	POINT_COSTUME_ATTR_BONUS = 130,
	POINT_MAGIC_ATT_BONUS_PER = 131,
	POINT_MELEE_MAGIC_ATT_BONUS_PER = 132,

	POINT_RESIST_ICE = 133,
	POINT_RESIST_EARTH = 134,
	POINT_RESIST_DARK = 135,

	POINT_RESIST_CRITICAL = 136,
	POINT_RESIST_PENETRATE = 137,

#ifdef ELEMENT_NEW_BONUSES
	// Must match server char.h: after POINT_ATTBONUS_DARK=179 with BATTLEPASS_WORLDARD off
	// ENCHANT starts at 180 (not 182). Wrong IDs map Ice->Lightning and create +equip/-skill ghosts.
	POINT_ENCHANT_ELEC = 180,
	POINT_ENCHANT_FIRE,
	POINT_ENCHANT_ICE,
	POINT_ENCHANT_WIND,
	POINT_ENCHANT_EARTH,
	POINT_ENCHANT_DARK,

	POINT_ATTBONUS_SWORD,		
	POINT_ATTBONUS_TWOHAND,	
	POINT_ATTBONUS_DAGGER,	
	POINT_ATTBONUS_BELL,		
	POINT_ATTBONUS_FAN,		
	POINT_ATTBONUS_BOW,

	POINT_ATTBONUS_ZODIAC,
//#ifdef ENABLE_WOLFMAN_CHARACTER
	POINT_ATTBONUS_CLAW,
//#endif
#endif
#ifdef NEW_BONUS
	POINT_ATTBONUS_STONE = 196,
	POINT_ATTBONUS_BOSS = 197,
#endif
	// Å¬ï¿½ï¿½ï¿½Ì¾ï¿½Æ® ï¿½ï¿½ï¿½ï¿½Æ®
	POINT_MIN_WEP = 200,
	POINT_MAX_WEP,
	POINT_MIN_MAGIC_WEP,
	POINT_MAX_MAGIC_WEP,
	POINT_HIT_RATE,
#ifdef ENABLE_YOHARA_SYSTEM	
	POINT_CONQUEROR_LEVEL,
	POINT_CONQUEROR_LEVEL_STEP,
	POINT_SUNGMA_STR,
	POINT_SUNGMA_HP,
	POINT_SUNGMA_MOVE,
	POINT_SUNGMA_IMMUNE,
	POINT_CONQUEROR_POINT,
	POINT_CONQUEROR_EXP,
	POINT_CONQUEROR_NEXT_EXP,
	POINT_HIT_PCT,
	POINT_RESIST_MOUNT_FALL,
	POINT_MONSTER_DEFEND_BONUS,
#endif
#ifdef ENABLE_NEW_BONUS_WORLDARD
	POINT_RESIST_HUMAN = 220,
#endif
	POINT_FISHING_SUCCESS = 217,
	POINT_DOUBLE_FISSING_DROP_CHANCE = 218,
	POINT_MINING_SUCCESS = 219,
	POINT_DOUBLE_MININIG_DROP_CHANCE = 221,
#ifdef ELEMENT_NEW_BONUSES
	POINT_ATTBONUS_ELEC = 176,
	POINT_ATTBONUS_WIND = 177,
	POINT_ATTBONUS_EARTH  = 178,
	POINT_ATTBONUS_DARK  = 179,
#endif

#ifdef ENABLE_GEM_SYSTEM
	POINT_GEM = 240,
#endif
#ifdef VOTE_BUFF_RENEWAL
	POINT_VCOINS = 241,
#endif
#ifdef USE_CHEQUE_CURRENCY
	POINT_CHEQUE = 242,
#endif
// #ifdef USE_DROP_AFFECT_BONUSES
	POINT_DOUBLE_DROP_METIN = 243,
	POINT_DOUBLE_DROP_BOSS = 244,
// #endif
// #ifdef USE_PREMIUM_AFFECT
	POINT_PREMIUM_USER = 245,
// #endif
	//POINT_MAX_NUM = 255,=>stdafx.h ï¿½ï¿½/
#ifdef ENABLE_EXTRA_APPLY_BONUS
	POINT_ATTBONUS_PVM_STR		= 246,
	POINT_ATTBONUS_PVM_AVG		= 247,
	POINT_ATTBONUS_PVM_BERSERKER= 248,
	POINT_ATTBONUS_ELEMENT		= 249,
	POINT_DEFBONUS_PVM			= 250,
	POINT_DEFBONUS_ELEMENT		= 251,
	POINT_ATTBONUS_PVP			= 252,
	POINT_DEFBONUS_PVP			= 253,
#endif
#ifdef __AUTO_QUQUE_ATTACK__
	POINT_METIN_QUEUE = 254,
#endif
	POINT_DOUBLE_DAMAGE_CHANCE = 255,
};

typedef struct packet_points
{
	BYTE		header;
   	long long	points[POINT_MAX_NUM];

} TPacketGCPoints;

typedef struct packet_point_change
{
	BYTE		header;
	DWORD		dwVID;
	BYTE		Type;
	long long	amount;
	long long	value;
} TPacketGCPointChange;

typedef struct packet_motion
{
	BYTE		header;
	DWORD		vid;
	DWORD		victim_vid;
	WORD		motion;
} TPacketGCMotion;

#if defined(GAIDEN)
struct TPacketGCItemDelDeprecate
{
	TPacketGCItemDelDeprecate() :
		header(HEADER_GC_ITEM_DEL),
		pos(0),
		vnum(0),
		count(0)
	{
		memset(&alSockets, 0, sizeof(alSockets));
		memset(&aAttr, 0, sizeof(aAttr));
#ifdef ENABLE_YOHARA_SYSTEM
	memset(&randomAttr, 0, sizeof(randomAttr));
#endif

	}

	BYTE	header;
	WORD	pos;
	DWORD   vnum;
	BYTE	count;
	long	alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemAttribute randomAttr[GLOVE_ATTR_MAX_NUM];
#endif
};

typedef struct packet_set_item
{
	BYTE		header;
	WORD		pos;
	DWORD		vnum;
	BYTE		count;
	DWORD		flags;	// ï¿½Ã·ï¿½ï¿½ï¿½ ï¿½ß°ï¿½
	long		alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemAttribute randomAttr[GLOVE_ATTR_MAX_NUM];
#endif
#ifdef ENABLE_SOULBIND_SYSTEM
	long		bind;
#endif
} TPacketGCItemSet;

typedef struct packet_item_del
{
	BYTE		header;
	BYTE		pos;
} TPacketGCItemDel;
#else
typedef struct packet_set_item
{
	BYTE		header;
	TItemPos	Cell;
	DWORD		vnum;
	DWORD		count;
#ifdef ENABLE_COLOR_SLOT_ITEM
	DWORD		color;
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	DWORD		weaponTraceColor;
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD		dwEffectColor[5];
#endif
	DWORD		flags;
	DWORD		anti_flags;
	bool		highlight;
	long		alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemApplyRandom aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif
#ifdef ENABLE_SOULBIND_SYSTEM
	long		bind;
#endif
#ifdef ENABLE_NEW_NAME_ITEM
	char		name[CItemData::ITEM_NAME_MAX_LEN+1];
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	TItemStickerData sticker;
#endif
} TPacketGCItemSet;

#ifdef ENABLE_ITEM_STICKER_SYSTEM
typedef struct packet_cg_item_sticker_apply
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bStickerWindow;
	WORD	wStickerSlot;
	BYTE	bTargetWindow;
	WORD	wTargetSlot;
	WORD	wU;
	WORD	wV;
	WORD	wScale;
	WORD	wRotation;
	DWORD	dwSurfaceId;
	DWORD	dwFlags;
} TPacketCGItemStickerApply;

typedef struct packet_cg_item_sticker_scale_limits
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bStickerWindow;
	WORD	wStickerSlot;
	BYTE	bTargetWindow;
	WORD	wTargetSlot;
} TPacketCGItemStickerScaleLimits;

typedef struct packet_gc_item_sticker_scale_limits
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bStickerWindow;
	WORD	wStickerSlot;
	BYTE	bTargetWindow;
	WORD	wTargetSlot;
	WORD	wDefaultScale;
	WORD	wMinScale;
	WORD	wMaxScale;
} TPacketGCItemStickerScaleLimits;
#endif

typedef struct packet_set_item2
{
	BYTE		header;
	TItemPos	Cell;
	DWORD		vnum;
	DWORD		count;
#ifdef ENABLE_COLOR_SLOT_ITEM
	DWORD		color;
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	DWORD		weaponTraceColor;
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD		dwEffectColor[5];
#endif
	DWORD		flags;
	DWORD		anti_flags;
	bool		highlight;
	long		alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemApplyRandom aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif
#ifdef ENABLE_SOULBIND_SYSTEM
	long		bind;
#endif
#ifdef ENABLE_NEW_NAME_ITEM
	char		name[CItemData::ITEM_NAME_MAX_LEN+1];
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	TItemStickerData sticker;
#endif
} TPacketGCItemSet2;

struct TPacketGCItemDelDeprecated
{
	BYTE	header;
	TItemPos Cell;
	DWORD	vnum;
	DWORD	count;
	long	alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemApplyRandom aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif
#ifdef ENABLE_SOULBIND_SYSTEM
	long	bind;
#endif
#ifdef ENABLE_NEW_NAME_ITEM
	char	name[CItemData::ITEM_NAME_MAX_LEN+1];
#endif
};
#endif

typedef struct packet_item_del
{
	BYTE		header;
	BYTE		pos;
} TPacketGCItemDel;

typedef struct packet_use_item
{
	BYTE		header;
	TItemPos	Cell;
	DWORD		ch_vid;
	DWORD		victim_vid;

	DWORD		vnum;
} TPacketGCItemUse;
#ifdef ENABLE_MANAGER_BANK_SYSTEM
typedef struct packet_bankmanager
{
	int user_action;
	long long user_money;
	char user_datetime[19 + 1];
	char user_ip[29 + 1];
	char user_recvmoney[16 + 1];
} TAccountBank;

typedef struct packet_bankmanager_logs
{
	BYTE header;
	TAccountBank logs[1000];
} TPacketCGBank;
#endif
typedef struct packet_update_item
{
	BYTE		header;
	TItemPos	Cell;
	DWORD		count;
#ifdef ENABLE_COLOR_SLOT_ITEM
	DWORD		color;
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	DWORD		weaponTraceColor;
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD		dwEffectColor[5];
#endif
	long		alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemApplyRandom aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif
#ifdef ENABLE_SOULBIND_SYSTEM
	long		bind;
#endif
#ifdef ENABLE_NEW_NAME_ITEM
	char		name[CItemData::ITEM_NAME_MAX_LEN+1];
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	TItemStickerData sticker;
#endif
} TPacketGCItemUpdate;

#ifdef USE_EXPANDED_ITEM_REFRESH
typedef struct SPacketGCItemUpdateCount
{
	BYTE		header;
	TItemPos	pos;
	DWORD	   count;
} TPacketGCItemUpdateCount;
#endif

typedef struct packet_ground_add_item
{
	BYTE	bHeader;
	long	lX;
	long	lY;
	long	lZ;
	DWORD	dwVID;
	DWORD	dwVnum;
#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
	long	alSockets[ITEM_SOCKET_SLOT_MAX_NUM];//3 
	TPlayerItemAttribute aAttrs[ITEM_ATTRIBUTE_SLOT_MAX_NUM];//7
	unsigned short itemCount;
	int		ownerTime;
#endif
	
#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
	packet_ground_add_item()
	{
		memset(&alSockets, 0, sizeof(alSockets));
		memset(&aAttrs, 0, sizeof(aAttrs));
	}
#endif
} TPacketGCItemGroundAdd;

typedef struct packet_ground_del_item
{
	BYTE		header;
	DWORD		vid;
} TPacketGCItemGroundDel;

typedef struct packet_item_ownership
{
	BYTE		bHeader;
	DWORD	   dwVID;
	char		szName[CHARACTER_NAME_MAX_LEN + 1];
} TPacketGCItemOwnership;

typedef struct packet_quickslot_add
{
	BYTE		header;
	BYTE		pos;
	TQuickSlot	slot;
} TPacketGCQuickSlotAdd;

typedef struct packet_quickslot_del
{
	BYTE		header;
	BYTE		pos;
} TPacketGCQuickSlotDel;

typedef struct packet_quickslot_swap
{
	BYTE		header;
	BYTE		pos;
	BYTE		change_pos;
} TPacketGCQuickSlotSwap;

typedef struct packet_shop_start
{
	//DWORD   owner_vid;//missing variable.
	struct packet_shop_item		items[SHOP_HOST_ITEM_MAX_NUM];
} TPacketGCShopStart;

typedef struct packet_shop_start_ex // urmeaza TPacketGCShopTabHeader + iteme variabile per tab
{
	typedef struct packet_shop_tab_header
	{
		char name[SHOP_TAB_NAME_MAX];
		char icon[32];
		DWORD shop_vnum;
		BYTE grid_x;
		BYTE grid_y;
		BYTE coin_type;
		BYTE item_count;
	} TPacketGCShopTabHeader;
	DWORD owner_vid;
	BYTE shop_tab_count;
#if defined(WJ_COMBAT_ZONE)
	DWORD points;
	DWORD curLimit;
	DWORD maxLimit;
#endif
} TPacketGCShopStartEx;


typedef struct packet_shop_update_item
{
	BYTE						pos;
	struct packet_shop_item		item;
} TPacketGCShopUpdateItem;

typedef struct packet_shop_update_price
{
	long long iElkAmount;	

} TPacketGCShopUpdatePrice;

enum EPacketShopSubHeaders
{
	SHOP_SUBHEADER_GC_START,
	SHOP_SUBHEADER_GC_END,
	SHOP_SUBHEADER_GC_UPDATE_ITEM,
	SHOP_SUBHEADER_GC_UPDATE_PRICE,
	SHOP_SUBHEADER_GC_OK,
	SHOP_SUBHEADER_GC_NOT_ENOUGH_MONEY,
	SHOP_SUBHEADER_GC_SOLDOUT,
	SHOP_SUBHEADER_GC_INVENTORY_FULL,
	SHOP_SUBHEADER_GC_INVALID_POS,
	SHOP_SUBHEADER_GC_SOLD_OUT,
	SHOP_SUBHEADER_GC_START_EX,
	SHOP_SUBHEADER_GC_NOT_ENOUGH_MONEY_EX,
#if defined(WJ_COMBAT_ZONE)
	SHOP_SUBHEADER_GC_NOT_ENOUGH_POINTS,
	SHOP_SUBHEADER_GC_MAX_LIMIT_POINTS,
	SHOP_SUBHEADER_GC_OVERFLOW_LIMIT_POINTS,
#endif

#ifdef ENABLE_SPECIAL_STORAGE
	SHOP_SUBHEADER_GC_NOT_ENOUGH_COUNT,
#endif
#ifdef ENABLE_ZODIAC_MISSION
	SHOP_SUBHEADER_GC_NOT_ENOUGH_LUCKY,
#endif
#if defined(ENABLE_RENEWAL_SHOPEX)
	SHOP_SUBHEADER_GC_NOT_ENOUGH_ITEM,
	SHOP_SUBHEADER_GC_NOT_ENOUGH_EXP,
#endif
};

typedef struct packet_shop
{
	BYTE		header;
	WORD		size;
	BYTE		subheader;
} TPacketGCShop;

typedef struct SPacketExchange
{
	BYTE					header;
	BYTE					subheader;
	BYTE					is_me;
	long long				arg1;
	TItemPos				arg2;
	DWORD					arg3;
#ifdef WJ_ENABLE_TRADABLE_ICON
	TItemPos				arg4;
#endif
	long					alValues[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute	aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemApplyRandom	aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif
#ifdef ENABLE_NEW_NAME_ITEM
	char					name[CItemData::ITEM_NAME_MAX_LEN+1];
#endif
#ifdef ENABLE_COLOR_SLOT_ITEM
	DWORD					color;
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD					dwEffectColor[5];
#endif
} TPacketExchange;

typedef struct packet_position
{
	BYTE		header;
	DWORD		vid;
	BYTE		position;
} TPacketGCPosition;

typedef struct packet_ping
{
	BYTE		header;
#ifdef ENABLE_PINGTIME
	DWORD		dwSendTime;
#endif
} TPacketGCPing;

#ifdef ENABLE_PINGTIME
typedef struct packet_ping_rtt
{
	BYTE		header;
	DWORD		dwPing;
} TPacketGCPingRtt;
#endif

typedef struct packet_pong
{
	BYTE		bHeader;
} TPacketCGPong;

#ifdef ENABLE_TARGET_PING
typedef struct packet_report_ping
{
	BYTE	header;
	DWORD	dwPing;
} TPacketCGReportPing;
#endif

typedef struct packet_script
{
	BYTE		header;
	WORD		size;
	BYTE		skin;
	WORD		src_size;
} TPacketGCScript;

typedef struct packet_target
{
	BYTE		header;
	DWORD	   dwVID;
	BYTE		bHPPercent;
#ifdef ENABLE_HIDE_COSTUME_SYSTEM
	char		dwCostumeHideID[255 + 1];
#endif
#ifdef ENABLE_VIEW_TARGET_DECIMAL_HP
	int		iMinHP;
	int		iMaxHP;
#endif
#ifdef ELEMENT_TARGET
	BYTE	bElement;
#endif
#ifdef ENABLE_TARGET_PING
	DWORD	iPing;
#endif

} TPacketGCTarget;

#ifdef ENABLE_SEND_TARGET_INFO
struct STargetItemInfo
{
	DWORD	vnum;
	DWORD	count;
#ifdef ENABLE_SEND_TARGET_INFO_EXTENDED
	DWORD	rarity;
#endif
};

typedef struct SPacketGCTargetInfo
{
	BYTE	header;
#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	int		size;
#else
	WORD	size;
#endif
	WORD	race;
	DWORD	vid;
	int		count;
} TPacketGCTargetInfo;

typedef struct SPacketCGTargetInfoLoad
{
	BYTE	header;
	DWORD	vid;
} TPacketCGTargetInfoLoad;
#endif

typedef struct packet_damage_info
{
	BYTE header;
	DWORD dwVictimVID;
	DWORD dwAttackerVID; // ENABLE_DAMAGE_PRINT_IMPROVE (deja prezent)
	BYTE flag;
	long long damage;
} TPacketGCDamageInfo;

typedef struct packet_mount
{
	BYTE		header;
	DWORD	   vid;
	DWORD	   mount_vid;
	BYTE		pos;
	DWORD		_x, _y;
} TPacketGCMount;

typedef struct packet_change_speed
{
	BYTE		header;
	DWORD		vid;
	WORD		moving_speed;
} TPacketGCChangeSpeed;

typedef struct packet_move
{
	BYTE		bHeader;
	BYTE		bFunc;
	BYTE		bArg;
	BYTE		bRot;
	DWORD		dwVID;
	long		lX;
	long		lY;
	DWORD		dwTime;
	DWORD		dwDuration;
} TPacketGCMove;

enum
{
	QUEST_SEND_IS_BEGIN		 = 1 << 0,
	QUEST_SEND_TITLE			= 1 << 1,  // 28ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	QUEST_SEND_CLOCK_NAME	   = 1 << 2,  // 16ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	QUEST_SEND_CLOCK_VALUE	  = 1 << 3,
	QUEST_SEND_COUNTER_NAME	 = 1 << 4,  // 16ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
	QUEST_SEND_COUNTER_VALUE	= 1 << 5,
	QUEST_SEND_ICON_FILE		= 1 << 6,  // 24ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½
};

typedef struct SPacketGCQuestInfo
{
	BYTE header;
#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	int size;
#else
	WORD size;
#endif
	WORD index;
	BYTE flag;
#ifdef ENABLE_QUEST_RENEWAL
	BYTE type;
	bool is_confirmed;
#endif
} TPacketGCQuestInfo;

typedef struct packet_quest_confirm
{
	BYTE header;
	char msg[64+1];
	long timeout;
	DWORD requestPID;
} TPacketGCQuestConfirm;

#ifdef ENABLE_GUILD_MARK_PASS
typedef struct packet_markpass
{
	BYTE	header;
	DWORD	markpass;
} TPacketMarkPass;
#endif

typedef struct packet_c2c
{
	BYTE		header;
	WORD		wSize;
} TPacketGCC2C;

typedef struct packetd_sync_position_element
{
	DWORD	   dwVID;
	long		lX;
	long		lY;
} TPacketGCSyncPositionElement;

typedef struct packetd_sync_position
{
	BYTE		bHeader;
	WORD		wSize;
} TPacketGCSyncPosition;

typedef struct packet_ownership
{
	BYTE				bHeader;
	DWORD			   dwOwnerVID;
	DWORD			   dwVictimVID;
} TPacketGCOwnership;

#define	SKILL_MAX_NUM 255

typedef struct packet_skill_level
{
	BYTE		bHeader;
	BYTE		abSkillLevels[SKILL_MAX_NUM];
} TPacketGCSkillLevel;

typedef struct SPlayerSkill
{
	BYTE bMasterType;
	BYTE bLevel;
	int32_t tNextRead; /* wire: was time_t (8 on MSVC x64) — must match server int32_t */
} TPlayerSkill;

typedef struct packet_skill_level_new
{
	BYTE bHeader;
	TPlayerSkill skills[SKILL_MAX_NUM];
} TPacketGCSkillLevelNew;

/* 1 + 255*(1+1+4) = 1531 — must match server TPacketGCSkillLevel */
static_assert(sizeof(TPacketGCSkillLevelNew) == 1531, "TPacketGCSkillLevelNew wire size mismatch (check TPlayerSkill.tNextRead)");


// fly
typedef struct packet_fly
{
	BYTE		bHeader;
	BYTE		bType;
	DWORD	   dwStartVID;
	DWORD	   dwEndVID;
} TPacketGCCreateFly;

enum EPVPModes
{
	PVP_MODE_NONE,
	PVP_MODE_AGREE,
	PVP_MODE_FIGHT,
	PVP_MODE_REVENGE,
};

typedef struct packet_duel_start
{
	BYTE	header ;
	WORD	wSize ;	// DWORDï¿½ï¿½ ï¿½î°³? ï¿½ï¿½ï¿½ï¿½ = (wSize - sizeof(TPacketGCPVPList)) / 4
} TPacketGCDuelStart ;

typedef struct packet_pvp
{
	BYTE		header;
	DWORD		dwVIDSrc;
	DWORD		dwVIDDst;
	BYTE		bMode;
} TPacketGCPVP;

typedef struct packet_skill_cooltime_end
{
	BYTE		header;
	BYTE		bSkill;
} TPacketGCSkillCoolTimeEnd;

typedef struct packet_warp
{
	BYTE			bHeader;
	int32_t			lX;
	int32_t			lY;
	int32_t			lAddr;
	WORD			wPort;
#ifdef ENABLE_WARP_KEY
	uint8_t			warp_key[WARP_KEY_MAX_LEN];
#endif
} TPacketGCWarp;

#ifdef ENABLE_WARP_KEY
typedef struct packet_gc_warp_key
{
	BYTE	header;
	uint8_t	warp_key[WARP_KEY_MAX_LEN];
} TPacketGCWarpKey;
#endif

// Instant warp on same core (no loading screen)
typedef struct packet_warp_local
{
	BYTE			bHeader;
	int32_t			lX;
	int32_t			lY;
	int32_t			lMapIndex;
#ifdef ENABLE_WARP_KEY
	uint8_t			warp_key[WARP_KEY_MAX_LEN];
#endif
} TPacketGCWarpLocal;

typedef struct packet_party_invite
{
	BYTE header;
	DWORD leader_pid;
} TPacketGCPartyInvite;

typedef struct packet_party_add
{
    BYTE header;
    DWORD pid;
    char name[CHARACTER_NAME_MAX_LEN+1];
#ifdef ENABLE_GET_PARTY_LEVEL
	DWORD	dwLevel;
#endif
} TPacketGCPartyAdd;

typedef struct packet_party_update
{
    BYTE header;
    DWORD pid;
    BYTE state;
    BYTE percent_hp;
    short affects[PARTY_AFFECT_SLOT_MAX_NUM];
#ifdef ENABLE_GET_PARTY_LEVEL
	DWORD dwLevel;
#endif
} TPacketGCPartyUpdate;

typedef struct packet_party_remove
{
	BYTE header;
	DWORD pid;
} TPacketGCPartyRemove;

typedef TPacketCGSafeboxCheckout TPacketGCSafeboxCheckout;
typedef TPacketCGSafeboxCheckin TPacketGCSafeboxCheckin;

typedef struct packet_safebox_wrong_password
{
	BYTE		bHeader;
} TPacketGCSafeboxWrongPassword;

typedef struct packet_safebox_size
{
	BYTE bHeader;
	BYTE bSize;
} TPacketGCSafeboxSize;

typedef struct packet_safebox_money_change
{
	BYTE bHeader;
	DWORD dwMoney;
} TPacketGCSafeboxMoneyChange;

typedef struct command_empire
{
	BYTE		bHeader;
	BYTE		bEmpire;
} TPacketCGEmpire;

typedef struct packet_empire
{
	BYTE		bHeader;
	BYTE		bEmpire;
} TPacketGCEmpire;

enum
{
	FISHING_SUBHEADER_GC_START,
	FISHING_SUBHEADER_GC_STOP,
	FISHING_SUBHEADER_GC_REACT,
	FISHING_SUBHEADER_GC_SUCCESS,
	FISHING_SUBHEADER_GC_FAIL,
	FISHING_SUBHEADER_GC_FISH,
	FISHING_SUBHEADER_GC_START_ANIM,
	FISHING_SUBHEADER_GC_START_ANIM_END,
	FISHING_SUBHEADER_GC_SUCCESS_ANIM,
	FISHING_SUBHEADER_GC_FAIL_ANIM,

};

typedef struct command_fishing
{
	BYTE header;
	BYTE dir;
#if defined(ENABLE_FISHING_GAME)
	BOOL bFishingGame;
#endif
	uint32_t fishing_key;
} TPacketCGFishing;

typedef struct packet_fishing
{
	BYTE header;
	BYTE subheader;
	DWORD info;
	BYTE dir;
#if defined(ENABLE_FISHING_GAME)
	BOOL bFishingGame;
#endif
	uint32_t fishing_key;

} TPacketGCFishing;

#if defined(ENABLE_FISHING_GAME)
enum EFishingGameSubHeader
{
	FISHING_GAME_SUBHEADER_GOAL,
	FISHING_GAME_SUBHEADER_QUIT,
};
using TPacketCGFishingGame = struct SPacketCGFishingGame
{
	BYTE bHeader;
	BYTE bSubHeader;
	BYTE bGoals;
	uint32_t fishing_key;
};
#endif

typedef struct paryt_parameter
{
	BYTE		bHeader;
	BYTE		bDistributeMode;
} TPacketGCPartyParameter;

//////////////////////////////////////////////////////////////////////////
// Guild

enum
{
	GUILD_SUBHEADER_GC_LOGIN,
	GUILD_SUBHEADER_GC_LOGOUT,
	GUILD_SUBHEADER_GC_LIST,
	GUILD_SUBHEADER_GC_GRADE,
	GUILD_SUBHEADER_GC_ADD,
	GUILD_SUBHEADER_GC_REMOVE,
	GUILD_SUBHEADER_GC_GRADE_NAME,
	GUILD_SUBHEADER_GC_GRADE_AUTH,
	GUILD_SUBHEADER_GC_INFO,
	GUILD_SUBHEADER_GC_COMMENTS,
	GUILD_SUBHEADER_GC_CHANGE_EXP,
	GUILD_SUBHEADER_GC_CHANGE_MEMBER_GRADE,
	GUILD_SUBHEADER_GC_SKILL_INFO,
	GUILD_SUBHEADER_GC_CHANGE_MEMBER_GENERAL,
	GUILD_SUBHEADER_GC_GUILD_INVITE,
	GUILD_SUBHEADER_GC_WAR,
	GUILD_SUBHEADER_GC_GUILD_NAME,
	GUILD_SUBHEADER_GC_GUILD_WAR_LIST,
	GUILD_SUBHEADER_GC_GUILD_WAR_END_LIST,
	GUILD_SUBHEADER_GC_WAR_POINT,
	GUILD_SUBHEADER_GC_MONEY_CHANGE,
#ifdef __GUILD_NAMECOLOR_SYSTEM__
	GUILD_SUBHEADER_GC_GUILD_NAMECOLOR,
#endif
#ifdef ENABLE_GUILD_HISTORY
	GUILD_SUBHEADER_GC_HISTORY,
#endif
#ifdef ENABLE_GUILD_BUILDING
	GUILD_SUBHEADER_GC_BUILDING_LIST,
#endif
#ifdef ENABLE_GUILD_PASSIVE_SYSTEM
	GUILD_SUBHEADER_GC_PASSIVE_INFO,
#	ifdef ENABLE_GUILD_PASSIVE_TRANSFER_ITEM
	GUILD_SUBHEADER_GC_PASSIVE_TRANSFER_QUESTION,
	GUILD_SUBHEADER_GC_PASSIVE_TRANSFER_OFFER,
#	endif
#endif
};

typedef struct packet_guild
{
	BYTE header;
	WORD size;
	BYTE subheader;
} TPacketGCGuild;

#ifdef __GUILD_NAMECOLOR_SYSTEM__
enum
{
	GUILD_NAMECOLOR_TEXT_MAX_NUM = 3,
	GUILD_NAMECOLOR_OUTLINE_MAX_NUM = 4,
};

typedef struct SPacketGuildNameColor
{
	BYTE	bStatus;
	BYTE	bColorsText[4];
	BYTE	bColorsOutline[5];
} TGuildNameColor;

typedef struct SPacketCGGuildSetNameColor
{
	BYTE	byHeader;
	BYTE	bySubHeader;
	BYTE	bStatus;
	BYTE	bColorsText[4];
	BYTE	bColorsOutline[5];
} TPacketCGGuildSetNameColor;

typedef struct SPacketGCGuildNameColor
{
	DWORD	dwGuildID;
	BYTE	bStatus;
	BYTE	bColorsText[4];
	BYTE	bColorsOutline[5];
} TPacketGCGuildNameColor;
#endif

// SubHeader - Grade
enum
{
	GUILD_AUTH_ADD_MEMBER	   = (1 << 0),
	GUILD_AUTH_REMOVE_MEMBER	= (1 << 1),
	GUILD_AUTH_NOTICE		   = (1 << 2),
	GUILD_AUTH_SKILL			= (1 << 3),
};

typedef struct packet_guild_sub_grade
{
	char grade_name[GUILD_GRADE_NAME_MAX_LEN+1]; // 8+1 ï¿½ï¿½ï¿½ï¿½ï¿½, ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½Ì¸ï¿½
	BYTE auth_flag;
} TPacketGCGuildSubGrade;

typedef struct packet_guild_sub_member
{
	DWORD pid;
	BYTE byGrade;
	BYTE byIsGeneral;
	BYTE byJob;
	BYTE byLevel;
	DWORD dwOffer;
	BYTE byNameFlag;
// if NameFlag is TRUE, name is sent from server.
//	char szName[CHARACTER_ME_MAX_LEN+1];
// if ENABLE_GUILD_MEMBER_LAST_PLAY, DWORD lastPlay follows.
} TPacketGCGuildSubMember;

#ifdef ENABLE_GUILD_HISTORY
#define GUILD_HISTORY_CONTENT_MAX_LEN 128
typedef struct packet_guild_history_entry
{
	BYTE type;
	char name[CHARACTER_NAME_MAX_LEN + 1];
	char content[GUILD_HISTORY_CONTENT_MAX_LEN + 1];
	DWORD time;
} TPacketGCGuildHistoryEntry;
#endif

#ifdef ENABLE_GUILD_BUILDING
enum
{
	GUILD_BUILDING_LIST_MAX_NUM = 7,
};

typedef struct SPacketGCGuildBuildingEntry
{
	DWORD dwVID;
	DWORD dwVnum;
} TPacketGCGuildBuildingEntry;
#endif

#ifdef ENABLE_GUILD_PASSIVE_SYSTEM
typedef struct packet_guild_passive_info
{
	BYTE skillLevel;
	DWORD expireTime;
	DWORD taskProgress[2];
	DWORD taskDelivery[5];
	DWORD refillDelivery[5];
	long long deliveryYang;
} TPacketGCGuildPassiveInfo;

typedef struct command_guild_passive_delivery
{
	BYTE slot;
	long long value;
} TPacketCGGuildPassiveDelivery;

#	ifdef ENABLE_GUILD_PASSIVE_TRANSFER_ITEM
typedef struct packet_guild_passive_transfer_question
{
	BYTE action;
	WORD cell;
	char sourceGuildName[GUILD_NAME_MAX_LEN + 1];
} TPacketGCGuildPassiveTransferQuestion;

typedef struct command_guild_passive_transfer_answer
{
	BYTE answer;
	WORD cell;
	BYTE action;
	char szTargetGuildName[GUILD_NAME_MAX_LEN + 1];
} TPacketCGGuildPassiveTransferAnswer;

typedef struct packet_guild_passive_transfer_offer
{
	DWORD itemID;
	char sourceGuildName[GUILD_NAME_MAX_LEN + 1];
	char requesterName[CHARACTER_NAME_MAX_LEN + 1];
} TPacketGCGuildPassiveTransferOffer;

typedef struct command_guild_passive_transfer_offer_answer
{
	BYTE answer;
	DWORD itemID;
} TPacketCGGuildPassiveTransferOfferAnswer;
#	endif
#endif

typedef struct packet_guild_sub_info
{
	WORD member_count;
	WORD max_member_count;
	DWORD guild_id;
	DWORD master_pid;
	DWORD exp;
	BYTE level;
	char name[GUILD_NAME_MAX_LEN+1];
	DWORD gold;
	BYTE hasLand;
} TPacketGCGuildInfo;

enum EGuildWarState
{
	GUILD_WAR_NONE,
	GUILD_WAR_SEND_DECLARE,
	GUILD_WAR_REFUSE,
	GUILD_WAR_RECV_DECLARE,
	GUILD_WAR_WAIT_START,
	GUILD_WAR_CANCEL,
	GUILD_WAR_ON_WAR,
	GUILD_WAR_END,

	GUILD_WAR_DURATION = 2*60*60, // 2ï¿½Ã°ï¿½
};

typedef struct packet_guild_war
{
	DWORD	   dwGuildSelf;
	DWORD	   dwGuildOpp;
	BYTE		bType;
#ifdef ADVANCED_GUILD_WAR
	int		bScor;
	BYTE	bNivelMinim;
	BYTE	bMaxJucatori;
	BYTE	bBlocheazaMount;
	BYTE	bBlocheazaBuff;
#endif
	BYTE		bWarState;
} TPacketGCGuildWar;

typedef struct SPacketGuildWarPoint
{
	DWORD dwGainGuildID;
	DWORD dwOpponentGuildID;
	long lPoint;
} TPacketGuildWarPoint;

// SubHeader - Dungeon
enum
{
	DUNGEON_SUBHEADER_GC_TIME_ATTACK_START = 0,
	DUNGEON_SUBHEADER_GC_DESTINATION_POSITION = 1,
};

typedef struct packet_dungeon
{
	BYTE		bHeader;
	WORD		size;
	BYTE		subheader;
} TPacketGCDungeon;



typedef struct SPacketGCTime
{
	BYTE		bHeader;
	int32_t		time; /* wire: was time_t — must match server int32_t */
} TPacketGCTime;

static_assert(sizeof(TPacketGCTime) == 5, "TPacketGCTime wire size mismatch");

enum
{
	WALKMODE_RUN,
	WALKMODE_WALK,
};

typedef struct SPacketGCWalkMode
{
	BYTE		header;
	DWORD	   vid;
	BYTE		mode;
} TPacketGCWalkMode;

typedef struct SPacketGCChangeSkillGroup
{
	BYTE		header;
	BYTE		skill_group;
} TPacketGCChangeSkillGroup;

struct TRefineMaterial
{
	DWORD vnum;
	int count;
};

typedef struct SRefineTable
{
	DWORD		src_vnum;
	DWORD		result_vnum;
	BYTE		material_count;
	int			cost;
	int			prob;
	BYTE		special_storage;
	TRefineMaterial	materials[REFINE_MATERIAL_MAX_NUM];
} TRefineTable;

typedef struct STPacketGCRefineInformation
{
	BYTE			header;
	BYTE			type;
	WORD			pos;
	TRefineTable	refine_table;
} TPacketGCRefineInformation;

enum SPECIAL_EFFECT
{
	SE_NONE,
	SE_HPUP_RED,
	SE_SPUP_BLUE,
	SE_SPEEDUP_GREEN,
	SE_DXUP_PURPLE,
	SE_CRITICAL,
	SE_PENETRATE,
	SE_BLOCK,
	SE_DODGE,
	SE_CHINA_FIREWORK,
	SE_SPIN_TOP,
	SE_SUCCESS,
	SE_FAIL,
	SE_FR_SUCCESS,
	SE_LEVELUP_ON_14_FOR_GERMANY,	//ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ 14ï¿½Ï¶ï¿½ ( ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ )
	SE_LEVELUP_UNDER_15_FOR_GERMANY,//ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ 15ï¿½Ï¶ï¿½ ( ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ )
	SE_PERCENT_DAMAGE1,
	SE_PERCENT_DAMAGE2,
	SE_PERCENT_DAMAGE3,
	SE_AUTO_HPUP,
	SE_AUTO_SPUP,
	SE_EQUIP_RAMADAN_RING,			// ï¿½Ê½Â´ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½Ï´ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ßµï¿½ï¿½Ï´ï¿½ ï¿½ï¿½ï¿½ï¿½Æ®
	SE_EQUIP_HALLOWEEN_CANDY,		// ï¿½Ò·ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½(-_-;)ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ßµï¿½ï¿½Ï´ï¿½ ï¿½ï¿½ï¿½ï¿½Æ®
	SE_EQUIP_HAPPINESS_RING,		// Å©ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½àº¹ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½Ï´ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ßµï¿½ï¿½Ï´ï¿½ ï¿½ï¿½ï¿½ï¿½Æ®
	SE_EQUIP_LOVE_PENDANT,		// ï¿½ß·ï¿½Å¸ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ò´ï¿½Æ®(71145) ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½Æ® (ï¿½ßµï¿½ï¿½ï¿½ï¿½ï¿½Æ®ï¿½ï¿½, ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½Æ® ï¿½Æ´ï¿½)
#if defined(WJ_COMBAT_ZONE)
	SE_COMBAT_ZONE_POTION,
#endif
	#ifdef ENABLE_SASH_SYSTEM
	SE_EFFECT_SASH_SUCCEDED,
	SE_EFFECT_SASH_EQUIP,
	#endif
#ifdef VERSION_162_ENABLED
	SE_EFFECT_HEALER,
#endif
#ifdef ENABLE_ZODIAC_MISSION
	EFFECT_SKILL_DAMAGE_ZONE,
	EFFECT_SKILL_DAMAGE_ZONE_BUYUK,
	EFFECT_SKILL_DAMAGE_ZONE_ORTA,
	EFFECT_SKILL_DAMAGE_ZONE_KUCUK,
	EFFECT_SKILL_SAFE_ZONE,
	EFFECT_SKILL_SAFE_ZONE_BUYUK,
	EFFECT_SKILL_SAFE_ZONE_ORTA,
	EFFECT_SKILL_SAFE_ZONE_KUCUK,
	EFFECT_METEOR,
	EFFECT_BEAD_RAIN,
	EFFECT_FALL_ROCK,
	EFFECT_ARROW_RAIN,
	EFFECT_HORSE_DROP,
	EFFECT_EGG_DROP,
	EFFECT_DEAPO_BOOM,
#endif
#ifdef ENABLE_QUEEN_NETHIS
	SE_EFFECT_SNAKE_REGEN,
#endif
#ifdef ENABLE_VOICE_CHAT
	SE_VOICE_CHAT,
#endif
};

typedef struct SPacketGCSpecialEffect
{
	BYTE header;
	BYTE type;
	DWORD vid;
} TPacketGCSpecialEffect;

#ifdef M2_USE_NPC_POSITION_PACKET
typedef struct SPacketGCNPCPosition
{
	BYTE header;
	WORD size;
	WORD count;
} TPacketGCNPCPosition;

struct TNPCPosition
{
	BYTE bType;
	DWORD mobVnum;
	long x;
	long y;
	int regenInterval;
	int regenTime;
};
#endif

typedef struct SPacketGCChangeName
{
	BYTE header;
	DWORD pid;
	char name[CHARACTER_NAME_MAX_LEN+1];
} TPacketGCChangeName;

enum EBlockAction
{
	BLOCK_EXCHANGE			  = (1 << 0),
	BLOCK_PARTY_INVITE		  = (1 << 1),
	BLOCK_GUILD_INVITE		  = (1 << 2),
	BLOCK_WHISPER			   = (1 << 3),
	BLOCK_MESSENGER_INVITE	  = (1 << 4),
	BLOCK_PARTY_REQUEST		 = (1 << 5),
};

typedef struct packet_login_key
{
	BYTE	bHeader;
	DWORD	dwLoginKey;
} TPacketGCLoginKey;

typedef struct packet_auth_success
{
	BYTE		bHeader;
#ifdef ENABLE_SEPARATE_AUTH_MASTER
	BYTE		bResult;
	uint64_t	qwSessionId;
#else
	DWORD	   dwLoginKey;
	BYTE		bResult;
#endif
} TPacketGCAuthSuccess;

typedef struct packet_channel
{
	BYTE header;
	BYTE channel;
#ifdef ENABLE_ANTI_EXP
	bool anti_exp;
#endif
} TPacketGCChannel;

typedef struct SEquipmentItemSet
{
	DWORD   vnum;
	DWORD	count;
	long	alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemApplyRandom aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif
} TEquipmentItemSet;

typedef struct pakcet_view_equip
{
	BYTE header;
	DWORD dwVID;
	TEquipmentItemSet equips[WEAR_MAX_NUM];
} TPacketGCViewEquip;

typedef struct
{
	DWORD	   dwID;
	long		x, y;
	long		width, height;
	DWORD	   dwGuildID;
} TLandPacketElement;

typedef struct packet_land_list
{
	BYTE		header;
	WORD		size;
} TPacketGCLandList;

typedef struct
{
	BYTE		bHeader;
	long		lID;
	char		szTargetName[32+1];
} TPacketGCTargetCreate;

enum
{
	CREATE_TARGET_TYPE_NONE,
	CREATE_TARGET_TYPE_LOCATION,
	CREATE_TARGET_TYPE_CHARACTER,
#if defined(WJ_COMBAT_ZONE)	
	CREATE_TARGET_TYPE_COMBAT_ZONE = 4,
#endif
};

typedef struct
{
	BYTE		bHeader;
	long		lID;
	char		szTargetName[32+1];
	DWORD		dwVID;
	BYTE		byType;
} TPacketGCTargetCreateNew;

typedef struct
{
	BYTE		bHeader;
	long		lID;
	long		lX, lY;
	BYTE		lType;
} TPacketGCTargetUpdate;

typedef struct
{
	BYTE		bHeader;
	long		lID;
} TPacketGCTargetDelete;

#if defined(__BL_67_ATTR__)
typedef struct command_67_attr
{
	BYTE			bHeader;
	BYTE			bMaterialCount;
	BYTE			bSupportCount;
	short			sSupportPos;
	short			sItemPos;
} TPacketCG67Attr;

typedef struct command_67_attr_open_close
{
	BYTE			bHeader;
} TPacket67AttrOpenClose;
#endif

typedef struct SPacketAffectElement
{
	DWORD	dwType;
	BYTE	bApplyOn;
	long	lApplyValue;
	DWORD	dwFlag;
//#if defined(USE_BOOST_POTIONS) || defined(USE_CRYSTAL_SYSTEM)
	DWORD	dwFlag2;
//#endif
	long	lDuration;
	long	lSPCost;
} TPacketAffectElement;

typedef struct SPacketGCAffectAdd
{
	BYTE 					bHeader;
	TPacketAffectElement	elem;
} TPacketGCAffectAdd;

typedef struct SPacketGCAffectRemove
{
	BYTE	bHeader;
	DWORD	dwType;
	BYTE	bApplyOn;
} TPacketGCAffectRemove;

typedef struct packet_mall_open
{
	BYTE bHeader;
	BYTE bSize;
} TPacketGCMallOpen;

#ifdef ENABLE_YOHARA_SYSTEM
typedef struct packet_sungma_attr_update
{
	BYTE bHeader;
	BYTE bSTR;
	BYTE bHP;
	BYTE bMOVE;
	BYTE bINMUNE;
} TPacketGCSungmaAttrUpdate;
#endif

typedef struct packet_lover_info
{
	BYTE bHeader;
	char szName[CHARACTER_NAME_MAX_LEN + 1];
	BYTE byLovePoint;
} TPacketGCLoverInfo;

typedef struct packet_love_point_update
{
	BYTE bHeader;
	BYTE byLovePoint;
} TPacketGCLovePointUpdate;

typedef struct packet_dig_motion
{
	BYTE header;
	DWORD vid;
	DWORD target_vid;
	BYTE count;
} TPacketGCDigMotion;

typedef struct SPacketGCOnTime
{
	BYTE header;
	int ontime;	 // sec
} TPacketGCOnTime;

typedef struct SPacketGCResetOnTime
{
	BYTE header;
} TPacketGCResetOnTime;

/////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Client To Client

typedef struct packet_state
{
	BYTE			bHeader;
	BYTE			bFunc;
	BYTE			bArg;
	BYTE			bRot;
	DWORD			dwVID;
	DWORD			dwTime;
	TPixelPosition	kPPos;
} TPacketCCState;

// AUTOBAN
typedef struct packet_autoban_quiz
{
	BYTE bHeader;
	BYTE bDuration;
	BYTE bCaptcha[64*32];
	char szQuiz[256];
} TPacketGCAutoBanQuiz;
// END_OF_AUTOBAN

#ifdef _IMPROVED_PACKET_ENCRYPTION_
struct TPacketKeyAgreement
{
	static const int MAX_DATA_LEN = 256;
	BYTE bHeader;
	WORD wAgreedLength;
	WORD wDataLength;
	BYTE data[MAX_DATA_LEN];
};

struct TPacketKeyAgreementCompleted
{
	BYTE bHeader;
	BYTE data[3]; // dummy (not used)
};
#endif // _IMPROVED_PACKET_ENCRYPTION_

typedef struct SPacketGCSpecificEffect
{
	BYTE header;
	DWORD vid;
	char effect_file[128];
} TPacketGCSpecificEffect;

// ï¿½ï¿½È¥ï¿½ï¿½
enum EDragonSoulRefineWindowRefineType
{
	DragonSoulRefineWindow_UPGRADE,
	DragonSoulRefineWindow_IMPROVEMENT,
	DragonSoulRefineWindow_REFINE,
};

enum EPacketCGDragonSoulSubHeaderType
{
	DS_SUB_HEADER_OPEN,
	DS_SUB_HEADER_CLOSE,
	DS_SUB_HEADER_DO_UPGRADE,
	DS_SUB_HEADER_DO_IMPROVEMENT,
	DS_SUB_HEADER_DO_REFINE,
	DS_SUB_HEADER_DO_CHANGE_ATTR,
	DS_SUB_HEADER_REFINE_FAIL,
	DS_SUB_HEADER_REFINE_FAIL_MAX_REFINE,
	DS_SUB_HEADER_REFINE_FAIL_INVALID_MATERIAL,
	DS_SUB_HEADER_REFINE_FAIL_NOT_ENOUGH_MONEY,
	DS_SUB_HEADER_REFINE_FAIL_NOT_ENOUGH_MATERIAL,
	DS_SUB_HEADER_REFINE_FAIL_TOO_MUCH_MATERIAL,
	DS_SUB_HEADER_REFINE_SUCCEED,
};

typedef struct SPacketCGDragonSoulRefine
{
	SPacketCGDragonSoulRefine() : header (HEADER_CG_DRAGON_SOUL_REFINE)
	{}
	BYTE header;
	BYTE bSubType;
	TItemPos ItemGrid[DS_REFINE_WINDOW_MAX_NUM];
} TPacketCGDragonSoulRefine;

typedef struct SPacketGCDragonSoulRefine
{
	SPacketGCDragonSoulRefine() : header(HEADER_GC_DRAGON_SOUL_REFINE)
	{}
	BYTE header;
	BYTE bSubType;
	TItemPos Pos;
} TPacketGCDragonSoulRefine;

typedef struct SChannelStatus
{
	short nPort;
	BYTE bStatus;
} TChannelStatus;

#ifdef ENABLE_NEW_GUILD_SKILLS
enum gNewSpecialSkills
{
	GUILD_NONE,
	GUILD_MAX_HP,
	GUILD_ATT_GRADE,
	GUILD_ATT_MONSTER,
	GUILD_ATT_WARRIOR,
	GUILD_ATT_SURA,
	GUILD_ATT_ASSASSIN,
	GUILD_ATT_SHAMAN,
	GUILD_SKILL_MAX
};

const DWORD getGuildSpecialSkills[GUILD_SKILL_MAX][7] = {
	// point & max_value & max_level & lucky
	{POINT_NONE, 0,0,0},
	{POINT_MAX_HP, 2000,15,50},
	{POINT_ATT_GRADE_BONUS, 50,10,80},
	{POINT_ATTBONUS_MONSTER, 15,10,80},
	{POINT_ATTBONUS_WARRIOR, 15,10,80},
	{POINT_ATTBONUS_SURA, 15,10,80},
	{POINT_ATTBONUS_ASSASSIN, 15,10,80},
	{POINT_ATTBONUS_SHAMAN, 15,10,80},
};

#endif

#ifdef ENABLE_SASH_SYSTEM
enum ESashInfo
{
	SASH_ABSORPTION_SOCKET = 0,
	SASH_ABSORBED_SOCKET = 1,
	SASH_CLEAN_ATTR_VALUE0 = 7,
	SASH_EXTRACT_ABSORBED_VALUE0 = 8,
	SASH_EXTRACT_ABSORBED_VNUM = 85010,
	SASH_WINDOW_MAX_MATERIALS = 2,
};

enum
{
	HEADER_CG_SASH = 211,
	HEADER_GC_SASH = 215,
	SASH_SUBHEADER_GC_OPEN = 0,
	SASH_SUBHEADER_GC_CLOSE,
	SASH_SUBHEADER_GC_ADDED,
	SASH_SUBHEADER_GC_REMOVED,
	SASH_SUBHEADER_CG_REFINED,
	SASH_SUBHEADER_CG_CLOSE = 0,
	SASH_SUBHEADER_CG_ADD,
	SASH_SUBHEADER_CG_REMOVE,
	SASH_SUBHEADER_CG_REFINE,
};

typedef struct SPacketSash
{
	BYTE	header;
	BYTE	subheader;
	bool	bWindow;
	DWORD	dwPrice;
	BYTE	bPos;
	TItemPos	tPos;
	DWORD	dwItemVnum;
	DWORD	dwMinAbs;
	DWORD	dwMaxAbs;
} TPacketSash;

typedef struct SSashMaterial
{
	BYTE	bHere;
	WORD	wCell;
} TSashMaterial;

typedef struct SSashResult
{
	DWORD	dwItemVnum;
	DWORD	dwMinAbs;
	DWORD	dwMaxAbs;
} TSashResult;
#endif
// @fixme007 length 2
typedef struct packet_unk_213
{
	BYTE bHeader;
	BYTE bUnk2;
} TPacketGCUnk213;

#ifdef ENABLE_CALENDAR_SYSTEM

enum
{
	CALENDAR_SUB_HEADER_OPEN,
	CALENDAR_SUB_HEADER_CLOSE,
	CALENDAR_SUB_HEADER_SEND_EVENT,

	CALENDAR_RECEIVE_EVENTS,
	CALENDAR_RECEIVE_OPEN,
	CALENDAR_RECEIVE_CLEAR_EVENTS,
	CALENDAR_RECEIVE_LOAD_EVENTS,
	CALENDAR_RECEIVE_LOADING_EVENTS,

	CALENDAR_RECEIVE_OPEN_ADM,
	CALENDAR_RECEIVE_CLEAR_EVENTS_ADM,
	CALENDAR_RECEIVE_LOAD_EVENTS_ADM,
	CALENDAR_RECEIVE_LOADING_EVENTS_ADM,
};

typedef struct packet_send_calendar_system
{
	BYTE header;
	BYTE subheader;
	int  day;
	int  index_event;
	char hora_inicio[6];
	char hora_final[6];

} TPacketCGCalendarSend;

typedef struct SPacketGCCalendarReceive
{
	SPacketGCCalendarReceive() : header(HEADER_GC_CALENDAR_SYSTEM)
	{}
	BYTE header;
	BYTE bSubType;
	/*int  day;
	char event[100];
	char event_descript[250];
	char hora_inicio[6];
	char hora_final[6];
	char hora_inicio_2[6];
	char hora_final_2[6];
	char banner[100];*/

	BYTE bDay;
	char szName[100];
	char szImage[100];
	char szStartAt[100];
	char szEndAt[100];
	DWORD dwDuration;

	DWORD dwCurrentTimeStamp;
} TPacketGCCalendarReceive;

typedef struct SPacketGCCalendarReceiveADM
{
	SPacketGCCalendarReceiveADM() : header(HEADER_GC_CALENDAR_SYSTEM_ADM)
	{}
	BYTE header;
	BYTE bSubType;
	int  index_event;
	char event[100];
	char event_descript[100];

} TPacketGCCalendarReceiveADM;
#endif

#ifdef ENABLE_DUNGEON_INFO
enum 
{
	DUNGEON_INFO_SUB_HEADER_OPEN,
	DUNGEON_INFO_SUB_HEADER_TELEPORT,
	DUNGEON_INFO_SUB_HEADER_MISION,
	DUNGEON_INFO_SUB_HEADER_OPEN_SEND,
	DUNGEON_INFO_SUB_HEADER_DATES_SEND,
	DUNGEON_INFO_SUB_HEADER_DATES_CLEAR,
	DUNGEON_INFO_SUB_HEADER_DATES_RANKING_CLEAR,
	DUNGEON_INFO_SUB_HEADER_DATES_RANKING_SEND,
	DUNGEON_INFO_SUB_HEADER_DATES_RANKING_LOAD,
	DUNGEON_INFO_SUB_HEADER_RANKING,

	DUNGEON_INFO_SUB_HEADER_DATES_MISION_CLEAR,
	DUNGEON_INFO_SUB_HEADER_DATES_MISION_SEND,
	DUNGEON_INFO_SUB_HEADER_DATES_MISION_LOAD,


};

typedef struct packet_send_dungeon_info_system
{
	BYTE header;
	BYTE subheader;
	int  index;

} TPacketCGDungeonInfoSend;

typedef struct SFDateInfoPacket
{
	int 	id_dungeon;
	char 	name[100];
	char 	img[100];
	int 	lv_min;
	int 	lv_max;
	int 	party_max;
	DWORD 	respawn;
	DWORD 	time_room;
	int   	time_respawn_dungeon;
	int 	time_room_dungeon;
	char 	entrance[100];
	char 	resistance[100];
	char 	force[100];
	int 	vnum_item;
	int 	count_item;
	int 	count_finish;
	int 	time_finish;
	int 	difficulty;
	int 	damage_done;
	int 	damage_received;
	int 	id_boss;

}TFDateInfoPacket;

typedef struct  SFDateRanking
{
	int 	vnum_mob_r;
	int 	type;
	char 	name_r[24];
	int 	extra_r;

}TFDateInfoRanking;

typedef struct SFDateMision
{
	
	int 	vnum_mob_mision;
	int 	count_mob_mision;
	int 	count_mob_a_mision;
	int 	status_mision;
}TFDateMision;

typedef struct SPacketGCDungeonInfoReceive
{
	SPacketGCDungeonInfoReceive() : header(HEADER_GC_DUNGEON_INFO_SYSTEM)
	{}
	BYTE header;
	BYTE bSubType;

	SFDateInfoPacket dateinfo;
	SFDateRanking dateinfo_ranking;
	SFDateMision		dateinfom;

} TPacketGCDungeonInfoReceive;
#endif

#ifdef ENABLE_KINGDOMS_WAR
enum
{
	KW_EMPIRE_MAX_NUM = 4,
	HEADER_GC_KINGDOMSWAR = 218,
	KINGDOMSWAR_SUBHEADER_GC_OPEN = 0,
	KINGDOMSWAR_SUBHEADER_GC_REFRESH,
};

typedef struct SPacketKingdomWar
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	int		iKills[KW_EMPIRE_MAX_NUM - 1];
	int		iLimitKills;
	int		iDeads;
	int		iLimitDeads;
	DWORD	dwTimeRemained;
} TPacketKingdomWar;
#endif

#ifdef ENABLE_DROP_ITEM_WORLDARD
enum
{
	DROP_ITEM_SUB_HEADER_OPEN,
	DROP_ITEM_SUB_HEADER_SEARCH,
	DROP_ITEM_SUB_HEADER_OPEN_RECEIVE,
	DROP_ITEM_SUB_HEADER_DATES_RECEIVE,
	DROP_ITEM_SUB_HEADER_DATES_CLEAR_RECEIVE,
	DROP_ITEM_SUB_HEADER_DATES_LOADING,
};

typedef struct packet_send_drop_item_system
{
	BYTE header;
	BYTE subheader;
	int vnum_item;

}TPacketCGDropItemSend;

typedef struct info_drop_item_system
{
	char name_mob[100];
	DWORD id_mob;
	DWORD prob_item;
	int count_item;
	
}TInfoDropItemSystem;

typedef struct packet_receive_drop_item_system
{
	packet_receive_drop_item_system(): header(HEADER_GC_DROP_ITEM_SYSTEM)
	{}
	BYTE header;
	BYTE subheader;
	TInfoDropItemSystem info_drop;

}TPacketGCDropItemReceive;
#endif

#ifdef ENABLE_CUBE_RENEWAL_WORLDARD

enum
{
	CUBE_RENEWAL_SUB_HEADER_OPEN_RECEIVE,
	CUBE_RENEWAL_SUB_HEADER_CLEAR_DATES_RECEIVE,
	CUBE_RENEWAL_SUB_HEADER_DATES_RECEIVE,
	CUBE_RENEWAL_SUB_HEADER_DATES_LOADING,

	CUBE_RENEWAL_SUB_HEADER_MAKE_ITEM,
	CUBE_RENEWAL_SUB_HEADER_CLOSE,
};

typedef struct  packet_send_cube_renewal
{
	BYTE header;
	BYTE subheader;
	DWORD index_item;
	DWORD count_item;

}TPacketCGCubeRenewalSend;


typedef struct dates_cube_renewal
{
	DWORD npc_vnum;
	DWORD index;

	DWORD	vnum_reward;
	int		count_reward;

	bool 	item_reward_stackable;

	DWORD	vnum_material_1;
	int		count_material_1;

	DWORD	vnum_material_2;
	int		count_material_2;

	DWORD	vnum_material_3;
	int		count_material_3;

	DWORD	vnum_material_4;
	int		count_material_4;

	DWORD	vnum_material_5;
	int		count_material_5;

	int 	gold;
	int 	percent;

	char 	category[100];
}TInfoDateCubeRenewal;

typedef struct packet_receive_cube_renewal
{
	packet_receive_cube_renewal(): header(HEADER_GC_CUBE_RENEWAL)
	{}

	BYTE header;
	BYTE subheader;
	TInfoDateCubeRenewal	date_cube_renewal;
}TPacketGCCubeRenewalReceive;
#endif

#ifdef ENABLE_SWITCHBOT_WORLDARD
enum
{
	SWITCH_SUB_HEADER_CHANGE,
	SWITCH_SUB_HEADER_CLOSE,
	SWITCH_SUB_HEADER_OPEN,

	SWITCH_RECEIVE_OPEN,
	SWITCH_RECEIVE_CLEAR_INFO,
	SWITCH_RECEIVE_INFO_BONUS_ITEM,
	SWITCH_RECEIVE_INFO_EXTRA,
};

typedef struct packet_send_switchbot
{
	BYTE header;
	BYTE subheader;
	TPlayerItemAttribute aAttr[5];

} TPacketCGSwitchBotSend;

typedef struct SPacketGCSwitchBotReceive
{
	SPacketGCSwitchBotReceive() : header(HEADER_GC_SWITCHBOT)
	{}
	BYTE header;
	BYTE bSubType;
	int  id_bonus;
	int  value_bonus_0;
	int  value_bonus_1;
	int  value_bonus_2;
	int  value_bonus_3;
	int  value_bonus_4;

} TPacketGCSwitchBotReceive;
#endif

#ifdef BATTLEPASS_WORLDARD
enum
{
	BATTLEPASS_SUB_HEADER_OPEN,
	BATTLEPASS_SUB_HEADER_CLEAR,
	BATTLEPASS_SUB_HEADER_INFO,
	BATTLEPASS_SUB_HEADER_INFO_EXTRA,
	BATTLEPASS_SUB_HEADER_LOADING,
	BATTLEPASS_SUB_HEADER_REWARD,
	BATTLEPASS_SUB_HEADER_UPDATE_CLEAR,
	BATTLEPASS_SUB_HEADER_UPDATE,
	BATTLEPASS_SUB_HEADER_UPDATE_LOADING,
	BATTLEPASS_SUB_HEADER_MP,

};



typedef struct info_item_battlepass
{
	DWORD	vnum;
	DWORD	count;
}TInfoBattlePassItem;

typedef struct info_battlepass
{
	DWORD 	type;
	DWORD 	vnum;
	int 	count;
	int 	count_actual;
	DWORD   reward_status;
	TInfoBattlePassItem data_item[4];

}TInfoBattlePass;

typedef struct  packet_cg_battlepass
{
	BYTE header;
	BYTE subheader;
	int  index;
}TPacketCGBattlePass;

typedef struct packet_gc_battlepass
{
	packet_gc_battlepass(): header(HEADER_GC_BATTLEPASS)
	{}
	BYTE header;
	BYTE subheader;
	int time;
	TInfoBattlePass data;

}TPacketGCBattlePass;
#endif

#ifdef TOURNAMENT_PVP_SYSTEM
typedef struct packet_tournament_add
{
	BYTE	header;
	int		membersOnline_A;
	int		membersOnline_B;
	int		membersDead_A;
	int		membersDead_B;
	int		memberLives;
	int		dwTimeRemained;
} TPacketGCTournamentAdd;
#endif

typedef struct SPacketGCShopSign
{
	BYTE		bHeader;
	DWORD	   dwVID;
	char		szSign[SHOP_SIGN_MAX_LEN + 1];
} TPacketGCShopSign;

#ifdef ENABLE_ITEMSHOP
enum EItemShopSubheaders : uint8_t
{
	ITEMSHOP_LOAD			= 0,
	ITEMSHOP_LOG			= 1,
	ITEMSHOP_BUY			= 2,
	ITEMSHOP_DRAGONCOIN		= 3,
	ITEMSHOP_RELOAD			= 4,
	ITEMSHOP_UPDATE_ITEM	= 5,
};

typedef struct SIShopData
{
	DWORD		id;
	DWORD		itemVnum;
	long long	itemPrice;
#ifdef USE_ITEMSHOP_RENEWED
	long long	itemPriceJD;
#endif
	int			topSellingIndex;
	BYTE		discount;
	int			offerTime;
	int			addedTime;
	long long	sellCount;
	int			week_limit;
	int			month_limit;
	int 		maxSellCount;
} TIShopData;

typedef struct SIShopLogData
{
	DWORD		accountID;
	char		playerName[CHARACTER_NAME_MAX_LEN + 1];
	char		buyDate[21];
	int			buyTime;
	char		ipAdress[16];
	DWORD		itemID;
	DWORD		itemVnum;
	int			itemCount;
	long long	itemPrice;
#ifdef USE_ITEMSHOP_RENEWED
	long long	itemPriceJD;
#endif
} TIShopLogData;

typedef struct SPacketGCItemShop
{
	BYTE	header;
#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	int		size;
#else
	WORD	size;
#endif
} TPacketGCItemShop;
#endif

#ifdef ENABLE_EVENT_MANAGER
typedef struct SPacketGCEventManager
{
	BYTE	header;
	WORD	size;
} TPacketGCEventManager;

typedef struct SPacketCGEventManager
{
	BYTE	header;
	BYTE	subHeader;
	WORD	eventID;
	BYTE	bConfirm;
} TPacketCGEventManager;

typedef struct event_struct_
{
	WORD	eventID;
	BYTE	eventIndex;
	int		startTime;
	int		endTime;
	BYTE	empireFlag;
	BYTE	channelFlag;
	DWORD	value[4];
	bool	eventStatus;
	bool	eventTypeOnlyStart;
	char	startTimeText[25];
	char	endTimeText[25];
	bool	bActivable;
	DWORD	dwDuration;
	char	szExtraConfig[256];
}TEventManagerData;

typedef struct SAccountEventActivation
{
	WORD	eventID;
	int		endTime;
	int		duration;
	bool	bPaused;
	int		remainingSeconds;
} TAccountEventActivation;

#ifdef ENABLE_EVENT_CALENDAR_MANAGER
typedef struct SEventManagerSavePacket
{
	WORD	eventID;
	BYTE	eventIndex;
	int		startTime;
	int		endTime;
	DWORD	value0;
	DWORD	value1;
	DWORD	value2;
	DWORD	value3;
	bool	bActivable;
	DWORD	dwDuration;
	char	szExtraConfig[256];
} TEventManagerSavePacket;
#endif

enum
{
	EVENT_MANAGER_LOAD,
	EVENT_MANAGER_EVENT_STATUS,
	EVENT_MANAGER_REMOVE_EVENT,
	EVENT_MANAGER_UPDATE,
	EVENT_MANAGER_ACTIVATE_REQUEST,
	EVENT_MANAGER_ACTIVATE_CONFIRM,
	EVENT_MANAGER_ACTIVATE_RESULT,
	EVENT_MANAGER_ACCOUNT_ACTIVATIONS,
	EVENT_MANAGER_PAUSE_REQUEST,
	EVENT_MANAGER_RESUME_REQUEST,
#ifdef ENABLE_EVENT_CALENDAR_MANAGER
	EVENT_MANAGER_SAVE,
	EVENT_MANAGER_DELETE,
#endif

	BONUS_EVENT = 1,
	DOUBLE_BOSS_LOOT_EVENT = 2,
	DOUBLE_METIN_LOOT_EVENT = 3,
	DOUBLE_MISSION_BOOK_EVENT = 4,
	DUNGEON_COOLDOWN_EVENT = 5,
	DUNGEON_TICKET_LOOT_EVENT = 6,
	EMPIRE_WAR_EVENT = 7,
	MOONLIGHT_EVENT = 8,
	TOURNAMENT_EVENT = 9,
	WHELL_OF_FORTUNE_EVENT = 10,
	HALLOWEEN_EVENT = 11,
	NPC_SEARCH_EVENT = 12,
	EXP_EVENT = 13,
	ITEM_DROP_EVENT = 14,
	YANG_DROP_EVENT = 15,
	CARD_EVENT = 16,
	CATCH_KING_EVENT = 17,
	TREASURE_KEY = 18,
	BEGGINER_EVENT = 19,
	EVENT_BATTLEROYALE = 20,
	BLACKJACK_EVENT = 21,
	FISH_JIGSAW_EVENT = 22,
	SEER_DUEL_EVENT = 23,
	SPECIAL_CARDS_EVENT = 24,
	BATTLE_PASS_EVENT = 25,
	PENALTY_SHOOTOUT_EVENT = 26,
	EASTER_DICE_DROP_EVENT = 27,
	EASTER_CUPS_DROP_EVENT = 28,
	SUMMER_SCOOPS_EVENT = 29,
#ifdef __STAGE_EVENT__
	STAGE_EVENT = 30,
#endif
};
#endif
#ifdef ENABLE_SHOW_CHEST_DROP
typedef struct SPacketGCChestDrop
{
	BYTE	header;
	DWORD	size;
} TPacketGCChestDrop;
#endif

#ifdef ENABLE_NEW_DETAILS_GUI
enum
{
	KILL_SHINSO,
	KILL_JINNO,
	KILL_CHUNJO,
	KILL_ALLPLAYER,
	KILL_DUELWON,
	KILL_DUELLOST,
	KILL_MONSTER,
	KILL_METINSTONE,
	KILL_BOSSES,
	KILL_MAX_NUM,
};
typedef struct SPacketGCKillLOG
{
	BYTE	header;
	long	kill_log[KILL_MAX_NUM];
} TPacketGCKillLOG;
#endif

#ifdef ENABLE_ULTIMATE_REGEN
typedef struct SNewRegen
{
	long x, y;
	BYTE day, hour, minute, second;
	long safeRange;
	DWORD mob_vnum;
	BYTE hours_range;
	BYTE minute_range;
	int leftTime;
} TNewRegen;
#endif

#ifdef ENABLE_EXCHANGE_LOG
typedef struct SPacketGCExchangeLog
{
	BYTE	header;
	WORD	size;
} TPacketGCExchangeLog;
enum
{
	SUB_EXCHANGELOG_LOAD,
	SUB_EXCHANGELOG_LOAD_ITEM,
};
typedef struct SExchangeLog
{
	char	owner[CHARACTER_NAME_MAX_LEN + 1];
	DWORD	ownerPID;
	long long	ownerGold;
	char	ownerIP[15 + 1];
	char	target[CHARACTER_NAME_MAX_LEN + 1];
	DWORD	targetPID;
	long long	targetGold;
	char	targetIP[15 + 1];
	char	date[25];
	bool	itemsLoaded;
}TExchangeLog;
typedef struct SExchangeLogItem
{
	WORD	pos;
	DWORD	vnum;
	WORD	count;
	long	alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
	bool	isOwnerItem;
}TExchangeLogItem;
#endif

#ifdef ENABLE_MINI_GAME_CATCH_KING
/*Client -> Server*/
enum EPacketCGMiniGameSubHeaderCatchKing
{
	SUBHEADER_CG_CATCH_KING_START,
	SUBHEADER_CG_CATCH_KING_DECKCARD_CLICK,
	SUBHEADER_CG_CATCH_KING_FIELDCARD_CLICK,
	SUBHEADER_CG_CATCH_KING_REWARD,
};

typedef struct SPacketCGMiniGameCatchKing
{
	SPacketCGMiniGameCatchKing() : bHeader(HEADER_CG_MINI_GAME_CATCH_KING) {}
	uint8_t bHeader;
	uint16_t wSize;
	uint8_t bSubheader;
} TPacketCGMiniGameCatchKing;

typedef struct SSubPacketCGMiniGameCatchKingStart {
	uint8_t betNumber;
} TSubPacketCGMiniGameCatchKingStart;

typedef struct SSubPacketCGMiniGameCatchKingFieldCardClick {
	uint8_t cardNumber;
} TSubPacketCGMiniGameCatchKingFieldCardClick;

/*Server -> Client*/
enum EPacketGCMiniGameSubHeaderCatchKing
{
	SUBHEADER_GC_CATCH_KING_EVENT_INFO,
	SUBHEADER_GC_CATCH_KING_START,
	SUBHEADER_GC_CATCH_KING_SET_CARD,
	SUBHEADER_GC_CATCH_KING_RESULT_FIELD,
	SUBHEADER_GC_CATCH_KING_SET_END_CARD,
	SUBHEADER_GC_CATCH_KING_REWARD,
};

typedef struct SPacketGCMiniGameCatchKing
{
	SPacketGCMiniGameCatchKing() : bHeader(HEADER_GC_MINI_GAME_CATCH_KING) {}
	uint8_t bHeader;
	uint16_t wSize;
	uint8_t bSubheader;
} TPacketGCMiniGameCatchKing;

typedef struct SSubPacketGCCatchKingStart
{
	uint32_t dwBigScore;
} TSubPacketGCCatchKingStart;

typedef struct SSubPacketGCCatchKingSetCard
{
	uint8_t bCardInHand;
} TSubPacketGCCatchKingSetCard;

typedef struct SSubPacketGCCatchKingResult
{
	uint32_t dwPoints;
	uint8_t bRowType;
	uint8_t bCardPos;
	uint8_t bCardValue;
	bool bKeepFieldCard;
	bool bDestroyHandCard;
	bool bGetReward;
	bool bIsFiveNearBy;
} TSubPacketGCCatchKingResult;

typedef struct SSubPacketGCCatchKingSetEndCard
{
	uint8_t bCardPos;
	uint8_t bCardValue;
} TSubPacketGCCatchKingSetEndCard;

typedef struct SSubPacketGCCatchKingReward
{
	uint8_t bReturnCode;
} TSubPacketGCCatchKingReward;

typedef struct SSubPacketGCCatchKingEventInfo
{
	uint8_t bIsEnable;
} TSubPacketGCCatchKingEventInfo;
#endif

#ifdef ENABLE_FISH_EVENT
enum EFishEventSubHeader
{
	FISH_EVENT_SUBHEADER_BOX_USE,
	FISH_EVENT_SUBHEADER_SHAPE_ADD,
	FISH_EVENT_SUBHEADER_GC_REWARD,
	FISH_EVENT_SUBHEADER_GC_ENABLE,
	FISH_EVENT_SUBHEADER_RESET,
	FISH_EVENT_SUBHEADER_GC_RESET,
	FISH_EVENT_SUBHEADER_CHANGE_PLAY_COUNT,
	FISH_EVENT_SUBHEADER_GC_CLEAR_GRID,
};

typedef struct SPacketCGFishEvent
{
	BYTE	bHeader;
	BYTE	bSubheader;
} TPacketCGFishEvent;

typedef struct SPacketCGFishEventUseBox
{
	BYTE	bHeader;
	BYTE	bSubheader;
	BYTE	bWindow;
	WORD	wCell;
	BYTE	bPlayCount;
} TPacketCGFishEventUseBox;

typedef struct SPacketCGFishEventAddShape
{
	BYTE	bHeader;
	BYTE	bSubheader;
	BYTE	bShapePos;
} TPacketCGFishEventAddShape;

typedef struct SPacketCGFishEventChangePlayCount
{
	BYTE	bHeader;
	BYTE	bSubheader;
	BYTE	bPlayCount;
} TPacketCGFishEventChangePlayCount;

typedef struct SPacketGCFishEventInfo
{
	BYTE	bHeader;
	BYTE	bSubheader;
	DWORD	dwFirstArg;
	DWORD	dwSecondArg;
} TPacketGCFishEventInfo;
#endif

#ifdef ENABLE_MINIGAME_BNW
typedef struct SPacketCGMinigameBnw
{
	BYTE header;
	BYTE subheader;
} TPacketCGMinigameBnw;

enum
{
	MINIGAME_BNW_SUBHEADER_CG_START,
	MINIGAME_BNW_SUBHEADER_CG_SELECTED_CARD,
	MINIGAME_BNW_SUBHEADER_CG_FINISHED,
	MINIGAME_BNW_SUBHEADER_CG_ABANDON,
};

typedef struct SPacketGCMinigameBnw
{
	BYTE header;
	BYTE subheader;
} TPacketGCMinigameBnw;

enum
{
	MINIGAME_BNW_SUBHEADER_GC_START,
	MINIGAME_BNW_SUBHEADER_GC_DRAW_RESULT,
};

typedef struct SPacketGCMinigameBnwDrawResult
{
	BYTE result;
	BYTE playerPoints;
	BYTE enemyPoints;
} TPacketGCMinigameBnwDrawResult;
#endif

#ifdef ENABLE_GAME_STATISTICS
enum
{
	GAME_STATISTICS_MAX_RANK = 10,
};

typedef struct SPacketCGGameStatisticsRequest
{
	BYTE bHeader;
	WORD wRankingID;
} TPacketCGGameStatisticsRequest;

typedef struct SPacketGCGameStatisticsEntry
{
	BYTE bPos;
	char szName[CHARACTER_NAME_MAX_LEN + 1];
	char szGuild[GUILD_NAME_MAX_LEN + 1];
	BYTE bEmpire;
	long long lValue;
} TPacketGCGameStatisticsEntry;

typedef struct SPacketGCGameStatistics
{
	BYTE bHeader;
	WORD wRankingID;
	DWORD dwExpireTime;
	DWORD dwNextRefresh;
	WORD wPersonalRank;
	long long lPersonalValue;
	TPacketGCGameStatisticsEntry entries[GAME_STATISTICS_MAX_RANK];
} TPacketGCGameStatistics;

enum
{
	GAME_PERSONAL_STAT_MAX = 18,
};

typedef struct SPacketCGGameStatisticsPersonalRequest
{
	BYTE bHeader;
} TPacketCGGameStatisticsPersonalRequest;

typedef struct SPacketGCGameStatisticsPersonal
{
	BYTE bHeader;
	DWORD dwExpireTime;
	BYTE bCount;
	long long lAllTime[GAME_PERSONAL_STAT_MAX];
	long long lWeekly[GAME_PERSONAL_STAT_MAX];
} TPacketGCGameStatisticsPersonal;
#endif

#ifdef ENABLE_STACK_ATTR
enum EStackAttrGCSubHeader
{
	STACK_ATTR_GC_SUBHEADER_ITEM = 1,
};

typedef struct SStackAttrItem
{
	DWORD	dwItemVnum;
	BYTE	bMissionType[3];
	DWORD	dwFilterVnum[3];
	BYTE	bApplyType[3];
	int		iProgressStep[3];
	int		iMaxProgress[3];
	int		iMaxBonus[3];
} TStackAttrItem;

typedef struct SPacketGCStackAttrItem
{
	BYTE	header;
	BYTE	bSubHeader;
	DWORD	dwItemVnum;
	BYTE	bMissionType[3];
	DWORD	dwFilterVnum[3];
	BYTE	bApplyType[3];
	int		iProgressStep[3];
	int		iMaxProgress[3];
	int		iMaxBonus[3];
} TPacketGCStackAttrItem;
#endif

#ifdef ENABLE_RANKING
enum
{
	MAX_RANKING_LIST = 51,
	HEADER_GC_RANKING_SEND = 236,
};

typedef struct SPacketGCList
{
	int		iPosition, iRealPosition, iLevel, iPoints;
	char	szName[CHARACTER_NAME_MAX_LEN + 1];
} TPacketGCList;

typedef struct SPacketGCRankingTable {
	SPacketGCRankingTable() : bHeader(HEADER_GC_RANKING_SEND)
	{}
	BYTE 			bHeader;
	TPacketGCList	list[MAX_RANKING_LIST];
} TPacketGCRankingTable;
#endif

#ifdef __BUFFI_SUPPORT__
typedef struct SPacketGCBuffiSkill
{
	BYTE	header;
	DWORD	dwSkillIdx;
	DWORD	dwVID;
	DWORD	dwTargetVID;
	DWORD	bLevel;
}TPacketGCBuffiSkill;
#endif

#ifdef ENABLE_IKASHOP_RENEWAL
//ACTIONS PACKETS
typedef struct
{
	BYTE header;
#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	int size;
#else
	WORD size;
#endif
	BYTE subheader;
} TPacketGCNewOfflineshop;

typedef struct {
	BYTE header;
	WORD size;
	BYTE subheader;
} TPacketCGNewOfflineShop;

namespace ikashop
{
	typedef struct SPlayerItem
	{
		DWORD	id;
		BYTE	window;
		WORD	pos;
		DWORD	count;

		DWORD	vnum;
		long	alSockets[ITEM_SOCKET_SLOT_MAX_NUM];

		TPlayerItemAttribute	aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
		TPlayerItemApplyRandom aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif


		DWORD	owner;

		// Always present — layout must match server/common/tables.h TPlayerItem.
		DWORD	dwBorderColor;

		// Always present — matches server dwWeaponTraceColor (even when feature is off).
		DWORD	dwWeaponTraceColor;

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		DWORD	dwEffectColor[5];
#endif

#ifdef ENABLE_ITEM_ICON_RARITY_GLOW
		DWORD	dwRarity;
#endif

#if defined(__SOULBINDING_SYSTEM__) || defined(ENABLE_SOULBIND_SYSTEM)
		long	bind;
#endif

#ifdef ENABLE_ITEM_STICKER_SYSTEM
		TItemStickerData sticker;
#endif

#ifdef ENABLE_NEW_NAME_ITEM
		char	name[CItemData::ITEM_NAME_MAX_LEN + 1];
#endif
	} TPlayerItem;

	//patch 08-03-2020
	enum class ExpirationType
	{
		EXPIRE_NONE,
		EXPIRE_REAL_TIME,
		EXPIRE_REAL_TIME_FIRST_USE,
	};

	struct TPriceInfo
	{
		long long yang = 0;
#ifdef ENABLE_CHEQUE_SYSTEM
		int cheque = 0;
#endif
		long long GetTotalYangAmount() const {
			return yang
#ifdef ENABLE_CHEQUE_SYSTEM
				+ static_cast<long long>(cheque) * YANG_PER_CHEQUE
#endif
				;
		}
	};

	struct TShopPlayerItem : public TPlayerItem
	{
		ExpirationType expiration;
	};

	struct TShopItem : public TShopPlayerItem
	{
		TPriceInfo price;
	};

	struct TOfferInfo
	{
		DWORD offerid;
		DWORD ownerid;
		DWORD itemid;
		DWORD buyerid;
		TPriceInfo price;
		bool notified;
		bool accepted;
		char buyername[CHARACTER_NAME_MAX_LEN + 1];
		int64_t datetime;
	};

#ifdef ENABLE_IKASHOP_ENTITIES
	struct TShopSpawn
	{
		int x;
		int y;
		int map;
	};
#endif

	//AUCTION
	struct TAuctionInfo : public TShopItem
	{
		char  ownername[CHARACTER_NAME_MAX_LEN + 1];
		DWORD duration;
#ifdef ENABLE_IKASHOP_ENTITIES
#ifdef EXTEND_IKASHOP_ULTIMATE
		TShopSpawn spawn;
#endif
#endif
	};


	struct TAuctionOfferInfo
	{
		TPriceInfo	price;
		DWORD ownerid;
		DWORD buyerid;
		char buyername[CHARACTER_NAME_MAX_LEN + 1];
		bool seenflag;
		int64_t datetime;
	};

	struct TValutesInfo
	{
		long long yang = 0;

		void operator +=(const TValutesInfo& r)
		{
			yang += r.yang;
		}

		void operator -=(const TValutesInfo& r)
		{
			yang -= r.yang;
		}
	};


	struct TShopInfo
	{
		DWORD ownerid;
		DWORD duration;
		char name[OFFLINE_SHOP_NAME_MAX_LEN];
		DWORD count;
#ifdef ENABLE_IKASHOP_ENTITIES
		TShopSpawn spawn;
#endif
#ifdef EXTEND_IKASHOP_ULTIMATE
		int decoration;
		int decoration_time;
		int lock_index;
#endif
	};

#ifdef EXTEND_IKASHOP_ULTIMATE
	enum
	{
		IKASHOP_MAX_SHOP_TYPE = 8,
		IKASHOP_MAX_SHOP_TITLE = 6,
	};
	inline int ShopDecoModel(int decoration) { return decoration & 0xFF; }
	inline int ShopDecoTitle(int decoration) { return (decoration >> 8) & 0xFF; }
	inline int ShopDecoPack(int shopVnum, int shopTitle) { return (shopVnum & 0xFF) | ((shopTitle & 0xFF) << 8); }
	inline DWORD ShopDecoRace(int shopVnum)
	{
		static const DWORD kRaces[IKASHOP_MAX_SHOP_TYPE] = {
			30000, 30002, 30003, 30004, 30005, 30006, 30007, 30008
		};
		if (shopVnum < 0 || shopVnum >= IKASHOP_MAX_SHOP_TYPE)
			return kRaces[0];
		return kRaces[shopVnum];
	}
#endif

	struct TFilterInfo
	{
#ifdef USE_OFFLINESHOP_SEARCH_V2
		int32_t type;
		int32_t subtype;
		char name[CItemData::ITEM_NAME_MAX_LEN];
		bool exact;
		uint32_t vnum;
		bool player;
		uint32_t pid;
		uint32_t antiflags;
#else
		BYTE type;
		BYTE subtype;
		char name[CItemData::ITEM_NAME_MAX_LEN];
#endif
		TPriceInfo pricestart;
		TPriceInfo pricend;
		int levelstart;
		int levelend;
		TPlayerItemAttribute attrs[ITEM_ATTRIBUTE_SLOT_NORM_NUM];
		int sashGrade;
		int alchemyGrade;
	};

	struct TShopItemInfo
	{
		TItemPos pos;
		int destpos;
		TPriceInfo price;
	};

#ifdef EXTEND_IKASHOP_ULTIMATE
	struct TShopItemView : public ikashop::TShopItem
	{
		long long priceavg;
	};
#endif

#ifdef EXTEND_IKASHOP_ULTIMATE
	struct TSearchResultInfo : public ikashop::TShopItemView
#else
	struct TSearchResultInfo : public ikashop::TShopItem
#endif
	{
		bool auction;
		char seller_name[OFFLINE_SHOP_NAME_MAX_LEN];
		int duration;
	};

	//AUCTION
	struct TAuctionListElement
	{
		TAuctionInfo auction;
		TPriceInfo actual_best;
		DWORD offercount;
#ifdef EXTEND_IKASHOP_ULTIMATE
		long long priceavg;
#endif
	};

	struct TOfferListElement : public TOfferInfo
	{
		TShopItem item;
		char shopname[OFFLINE_SHOP_NAME_MAX_LEN];
		bool incoming;
#ifdef EXTEND_IKASHOP_ULTIMATE
		long long priceavg;
#endif
	};


#ifdef EXTEND_IKASHOP_PRO
	enum class ENotificationType : uint8_t
	{
		SELLER_SOLD_ITEM,
		SELLER_NEW_OFFER_ON_ITEM,
		SELLER_SHOP_EXPIRED,
		SELLER_ITEM_EXPIRED,
		SELLER_AUCTION_NEW_OFFER,
		SELLER_AUCTION_EXPIRED,
		SELLER_AUCTION_SOLD,
		SELLER_OFFER_CANCELLED,
		BUYER_OFFER_DENIED,
		BUYER_OFFER_ACCEPTED,
		BUYER_OFFER_EXPIRED,
		BUYER_AUCTION_BUY,
		BUYER_AUCTION_RAISE,
		BUYER_AUCTION_LOST,
#ifdef EXTEND_IKASHOP_ULTIMATE
		SELLER_DECORATION_EXPIRED,
#endif
	};

	struct TNotificationInfo
	{
		DWORD id;
		ENotificationType type;
		DWORD what;
		char who[OFFLINE_SHOP_NAME_MAX_LEN];
		char format[OFFLINESHOP_NOTIFICATION_FORMAT_LEN];
		int64_t datetime;
		bool seenflag;
	};
#endif


	//GAME TO CLIENT
	enum eSubHeaderGC
	{
		SUBHEADER_GC_SHOP_OPEN,
		SUBHEADER_GC_SHOP_OPEN_OWNER,
		SUBHEADER_GC_SHOP_OPEN_OWNER_NO_SHOP,
		SUBHEADER_GC_SHOP_EXPIRED_GUESTING,
		SUBHEADER_GC_SHOP_REMOVE_ITEM_OWNER,
		SUBHEADER_GC_SHOP_REMOVE_ITEM_GUEST,
		SUBHEADER_GC_SHOP_EDIT_ITEM_OWNER,
		SUBHEADER_GC_SHOP_EDIT_ITEM_GUEST,

		SUBHEADER_GC_OFFER_LIST,

		SUBHEADER_GC_SHOP_FILTER_RESULT,
		SUBHEADER_GC_SHOP_SAFEBOX_REFRESH,
#ifdef USE_IKASHOP_UI_RENEWED
		SUBHEADER_GC_SHOP_SAFEBOX_REFRESH_VALUTES,
#endif
		SUBHEADER_GC_SHOP_SAFEBOX_REMOVE_ITEM,
		SUBHEADER_GC_SHOP_SAFEBOX_ADD_ITEM,

		//AUCTION
		SUBHEADER_GC_AUCTION_LIST,
		SUBHEADER_GC_OPEN_MY_AUCTION,
		SUBHEADER_GC_OPEN_MY_AUCTION_NO_AUCTION,
		SUBHEADER_GC_OPEN_AUCTION,

		SUBHEDAER_GC_POPUP_MESSAGE,

#ifdef ENABLE_IKASHOP_ENTITIES
		SUBHEADER_GC_INSERT_SHOP_ENTITY,
		SUBHEADER_GC_REMOVE_SHOP_ENTITY,
#endif
		SUBHEADER_GC_BOARD_COUNTERS,
#ifdef EXTEND_IKASHOP_PRO
		SUBHEADER_GC_NOTIFICATION_LIST,
		SUBHEADER_GC_NOTIFICATION_PUSH,
#endif
#ifdef EXTEND_IKASHOP_ULTIMATE
		SUBHEADER_GC_PRICE_AVERAGE_RESPONSE,
#endif

		SUBHEADER_GC_SEARCH_RESULT_DELETE,
#ifdef USE_OFFLINESHOP_SEARCH_V2
		SUBHEADER_GC_SHOP_SEARCH_RESULT,
#endif
	};

#ifdef USE_OFFLINESHOP_SEARCH_V2
	typedef struct SGCShopSearchPacket
	{
		int32_t	 page;
		uint32_t  itemcount;
		uint32_t  pagecount;
	} TGCShopSearchPacket;
#endif

	struct TSubPacketGCShopOpen
	{
		TShopInfo shop;
	};

	struct TSubPacketGCShopOpenOwner
	{
		TShopInfo shop;
#ifdef USE_IKASHOP_UI_RENEWED
		TValutesInfo valute;
#endif
	};

	struct TSubPacketGCShopExpiredGuesting
	{
		DWORD ownerid;
	};

	struct TSubPacketGCShopRemoveItem
	{
		DWORD itemid;
	};

	struct TSubPacketGCShopEditItem
	{
		DWORD itemid;
		TPriceInfo price;
	};

	struct TSubPacketGCShopFilterResult
	{
		DWORD count;
	};

	struct TSubPacketGCShopOfferList
	{
		DWORD offercount;
	};

	struct TSubPacketGCShopSafeboxRefresh
	{
		TValutesInfo valute;
		DWORD itemcount;
	};

#ifdef USE_IKASHOP_UI_RENEWED
	struct TSubPacketGCShopSafeboxRefreshValutes
	{
		TValutesInfo valute;
	};
#endif

	struct TSubPacketGCShopSafeboxRemoveItem
	{
		DWORD itemid;
	};

	struct TSubPacketGCShoppingSafeboxAddItem
	{
		TShopPlayerItem item;
	};

	//AUCTION
	struct TSubPacketGCAuctionList
	{
		DWORD count;
	};

	struct TSubPacketGCAuctionOpen
	{
		TAuctionInfo auction;
		DWORD offercount;
#ifdef EXTEND_IKASHOP_ULTIMATE
		long long priceavg;
#endif
	};

	struct TSubPacketGCPopupMessage
	{
		static constexpr inline auto MESSAGE_LEN = 80;
		char localeString[MESSAGE_LEN];
	};

#ifdef ENABLE_IKASHOP_ENTITIES
	struct TSubPacketGCInsertShopEntity
	{
		DWORD vid;
		char name[OFFLINE_SHOP_NAME_MAX_LEN];
		int type;
		int x, y, z;
	};

	struct TSubPacketGCRemoveShopEntity
	{
		DWORD vid;
	};
#endif

	struct TSubPacketGCBoardCounters
	{
		int safebox;
		int offers;
		int auction;
#ifdef EXTEND_IKASHOP_PRO
		int notification;
#endif
	};

#ifdef EXTEND_IKASHOP_PRO
	struct TSubPacketGCNotificationList
	{
		DWORD count;
	};
#endif

	// CLIENT TO GAME
	enum eSubHeaderCG
	{
		SUBHEADER_CG_SHOP_CREATE_NEW,
		SUBHEADER_CG_SHOP_FORCE_CLOSE,
		SUBHEADER_CG_SHOP_REQUEST_SHOPLIST,
		SUBHEADER_CG_SHOP_OPEN,
		SUBHEADER_CG_SHOP_OPEN_OWNER,
		SUBHEADER_CG_SHOP_BUY_ITEM,

		SUBHEADER_CG_SHOP_ADD_ITEM,
		SUBHEADER_CG_SHOP_REMOVE_ITEM,
		SUBHEADER_CG_SHOP_EDIT_ITEM,

		SUBHEADER_CG_SHOP_FILTER_REQUEST,
		SUBHEADER_CG_SHOP_SEARCH_FILL_REQUEST,

		SUBHEADER_CG_SHOP_OFFER_CREATE,
		SUBHEADER_CG_SHOP_OFFER_ACCEPT,
		SUBHEADER_CG_SHOP_OFFER_CANCEL,
		SUBHEADER_CG_SHOP_REQUEST_OFFER_LIST,

		SUBHEADER_CG_SHOP_SAFEBOX_OPEN,
		SUBHEADER_CG_SHOP_SAFEBOX_GET_ITEM,
		SUBHEADER_CG_SHOP_SAFEBOX_GET_VALUTES,
		SUBHEADER_CG_SHOP_SAFEBOX_CLOSE,

		//AUCTION
		SUBHEADER_CG_AUCTION_LIST_REQUEST,
		SUBHEADER_CG_AUCTION_OPEN_REQUEST,
		SUBHEADER_CG_MY_AUCTION_OPEN_REQUEST,
		SUBHEADER_CG_MY_AUCTION_CLOSE,
		SUBHEADER_CG_MY_AUCTION_CANCEL,
		SUBHEADER_CG_CREATE_AUCTION,
		SUBHEADER_CG_AUCTION_ADD_OFFER,
		SUBHEADER_CG_EXIT_FROM_AUCTION,

		SUBHEADER_CG_CLOSE_MY_SHOP_BOARD,
		SUBHEADER_CG_CLOSE_OFFER_LIST,
		SUBHEADER_CG_CLOSE_SHOP_GUEST,
#ifdef ENABLE_IKASHOP_ENTITIES
		SUBHEADER_CG_CLICK_ENTITY,
#if defined(ENABLE_IKASHOP_ENTITIES) && !defined(USE_IKASHOP_UI_RENEWED)
		SUBHEADER_CG_MOVE_SHOP_ENTITY,
#endif
#ifdef USE_IKASHOP_UI_RENEWED
		SUBHEADER_CG_TELEPORT_TO_SHOP_ENTITY,
#endif
#endif

#ifdef EXTEND_IKASHOP_PRO
		SUBHEADER_CG_NOTIFICATION_LIST_REQUEST,
		SUBHEADER_CG_NOTIFICATION_LIST_CLOSE,
#endif
#ifdef EXTEND_IKASHOP_ULTIMATE
		SUBHEADER_CG_PRICE_AVERAGE_REQUEST,
		SUBHEADER_CG_SHOP_DECORATION_USE,
		SUBHEADER_CG_SHOP_MOVE_ITEM,
#endif
#ifdef USE_OFFLINESHOP_SEARCH_V2
		SUBHEADER_CG_SHOP_SEARCH_OPEN,
		SUBHEADER_CG_SHOP_SEARCH_CHANGE_PAGE,
		SUBHEADER_CG_SHOP_SEARCH_BUY_ITEM,
#endif
	};

#ifdef USE_OFFLINESHOP_SEARCH_V2
	typedef struct SCGShopSearchPacket
	{
		int32_t itemType;
		int32_t itemSubType;
	} TCGShopSearchPacket;
#endif

	struct TSubPacketCGShopCreateNew
	{
		char name[OFFLINE_SHOP_NAME_MAX_LEN];
		int shopVnum;   // 0..7 Ares2 shop_deco model index
		int shopTitle;  // 0..5 myshop ThinBoardNorm style
	};

	struct TSubPacketCGShopOpen
	{
		DWORD ownerid;
	};

	struct TSubPacketCGAddItem
	{
		TItemPos pos;
		TPriceInfo price;
		int destpos;
	};

	struct TSubPacketCGRemoveItem
	{
		DWORD itemid;
	};

	struct TSubPacketCGEditItem
	{
		DWORD itemid;
		TPriceInfo price;
	};

	struct TSubPacketCGFilterRequest
	{
		TFilterInfo filter;
	};

	struct TSubPacketCGOfferCreate
	{
		TOfferInfo offer;
	};

	struct TSubPacketCGOfferAccept
	{
		DWORD offerid;
	};

	struct TSubPacketCGOfferCancel
	{
		DWORD offerid;
		DWORD ownerid;
	};

	struct TSubPacketCGShopSafeboxGetItem
	{
		DWORD itemid;
	};

	struct TSubPacketCGShopBuyItem
	{
		DWORD ownerid;
		DWORD itemid;
		bool searching;
		long long seenprice;
	};

	//AUCTION
	struct TSubPacketCGAuctionOpenRequest
	{
		DWORD ownerid;
	};

	struct TSubPacketCGAuctionCreate
	{
		TItemPos pos;
		TPriceInfo startprice;
	};

	struct TSubPacketCGAuctionAddOffer
	{
		DWORD ownerid;
		TPriceInfo price;
	};

	struct TSubPacketCGAuctionExitFrom
	{
		DWORD ownerid;
	};

#ifdef ENABLE_IKASHOP_ENTITIES
	struct TSubPacketCGShopClickEntity
	{
		DWORD vid;
#ifdef EXTEND_IKASHOP_ULTIMATE
		bool isAuction = false;
#endif
	};
#endif

#ifdef EXTEND_IKASHOP_ULTIMATE
	struct TSubPacketCGPriceAverageRequest
	{
		DWORD vnum;
		DWORD count;
	};

	struct TSubPacketCGShopDecorationUse
	{
		int index;
		char name[OFFLINE_SHOP_NAME_MAX_LEN];
	};

	struct TSubPacketCGShopMoveItem
	{
		int srcPos;
		int destPos;
	};
#endif
}
#endif

typedef struct SGCRankInfo
{
	BYTE	bHeader;
	char 	szName[CHARACTER_NAME_MAX_LEN + 1];
	int		iMode, iPos, bEmpire, iMyPos;
	int64_t	lValue;
	BYTE	bLevel;
	char	szGuildName[GUILD_NAME_MAX_LEN + 1];
} TPacketGCRankInfo;

#ifdef ENABLE_AURA_SYSTEM
enum EPacketGCAuraSubHeader
{
	AURA_SUBHEADER_GC_OPEN,
	AURA_SUBHEADER_GC_CLOSE,
	AURA_SUBHEADER_GC_SET_ITEM,
	AURA_SUBHEADER_GC_CLEAR_SLOT,
	AURA_SUBHEADER_GC_CLEAR_ALL,
	AURA_SUBHEADER_GC_CLEAR_RIGHT,
	AURA_SUBHEADER_GC_REFINE_INFO,
};

typedef struct SSubPacketGCAuraOpenClose
{
	BYTE	bAuraWindowType;
} TSubPacketGCAuraOpenClose;

typedef struct SSubPacketGCAuraSetItem
{
	TItemPos	Cell;
	TItemPos	AuraCell;
	TItemData	pItem;
} TSubPacketGCAuraSetItem;

typedef struct SSubPacketGCAuraClearSlot
{
	BYTE	bAuraSlotPos;
} TSubPacketGCAuraClearSlot;

typedef struct SSubPacketGCAuraRefineInfo
{
	BYTE	bAuraRefineInfoType;
	BYTE	bAuraRefineInfoLevel;
	BYTE	bAuraRefineInfoExpPercent;
} TSubPacketGCAuraRefineInfo;

enum EPacketCGAuraSubHeader
{
	AURA_SUBHEADER_CG_REFINE_CHECKIN,
	AURA_SUBHEADER_CG_REFINE_CHECKOUT,
	AURA_SUBHEADER_CG_REFINE_ACCEPT,
	AURA_SUBHEADER_CG_REFINE_CANCEL,
};

typedef struct SSubPacketCGAuraRefineCheckIn
{
	TItemPos	ItemCell;
	TItemPos	AuraCell;
	BYTE		byAuraRefineWindowType;
} TSubPacketCGAuraRefineCheckIn;

typedef struct SSubPacketCGAuraRefineCheckOut
{
	TItemPos	AuraCell;
	BYTE		byAuraRefineWindowType;
} TSubPacketCGAuraRefineCheckOut;

typedef struct SSubPacketCGAuraRefineAccept
{
	BYTE		byAuraRefineWindowType;
} TSubPacketCGAuraRefineAccept;

typedef struct SPacketGCAura
{
	SPacketGCAura() : bHeader(HEADER_GC_AURA) {}
	BYTE bHeader;
	WORD wSize;
	BYTE bSubHeader;
} TPacketGCAura;

typedef struct SPacketCGAura
{
	SPacketCGAura() : bHeader(HEADER_CG_AURA) {}
	BYTE bHeader;
	WORD wSize;
	BYTE bSubHeader;
} TPacketCGAura;
#endif

#ifdef ENABLE_ACCUMULATE_DAMAGE_DISPLAY
typedef struct SHitCountInfo
{
	SHitCountInfo() { dwVid = dwCount = 0; }
	SHitCountInfo(uint32_t vid, uint32_t count)
	{
		dwVid = vid;
		dwCount = count;
	}
	uint32_t dwVid;
	uint32_t dwCount;
} THitCountInfo;

typedef struct SPacketGCHitCountInfo {
	uint8_t bHeader;
	uint32_t dwVid;
	uint32_t dwCount;
} TPacketGCHitCountInfo;
#endif

#if defined(__BL_BATTLE_ROYALE__)
typedef struct SPacketGCBattleRoyale
{
	uint8_t		header;
	uint16_t	size;
	uint8_t		subheader;
} TPacketGCBattleRoyale;

typedef struct SPacketCGBattleRoyale
{
	uint8_t		header;
	uint8_t		subheader;
	bool		arg;
} TPacketCGBattleRoyale;
#endif

#ifdef ENABLE_AFK_SYSTEM
enum EAfkCGSubHeader
{
	AFK_CG_WAIT_INDEX = 0,
	AFK_CG_LOGOUT_INDEX = 1,
	AFK_CG_OFF = 2,
};

typedef struct SPacketCGAfk
{
	BYTE bHeader;
	BYTE bSubHeader;
	BYTE bValue;
} TPacketCGAfk;
#endif

#if defined(ENABLE_VOICE_CHAT)
enum EVoiceChatTypes : uint8_t
{
	VOICE_CHAT_TYPE_NONE,
	VOICE_CHAT_TYPE_LOCAL,
	VOICE_CHAT_TYPE_PARTY,
	VOICE_CHAT_TYPE_GUILD,
	VOICE_CHAT_TYPE_MAX_NUM,
};

enum
{
	VOICE_CHAT_MAX_DATA_SIZE = 8192,
};

typedef struct SVoiceChatPacket
{
	uint8_t header;
	uint16_t size;
	uint16_t dataSize;
	uint16_t distance;
	uint8_t type;
	char name[CHARACTER_NAME_MAX_LEN + 1];
	uint32_t vid;
} TVoiceChatPacket;
#endif

#ifdef ENABLE_REWARD_SYSTEM
enum
{
	REWARD_MISSION_LEVEL_UP,
	REWARD_MISSION_LEVEL_UP_PET,
	REWARD_MISSION_SKILL_UPGRADE,
	REWARD_MISSION_KILL_MONSTER,
	REWARD_MISSION_KILL_STONE,
	REWARD_MISSION_KILL_BOSS,
	REWARD_MISSION_INVENTORY_SLOT,
	REWARD_MISSION_OFFLINESHOP_SLOT,
	REWARD_MISSION_AVERAGE_BONUS,
	REWARD_MISSION_BATTLEPASS,
	REWARD_MISSION_FIRST_ITEM,
	REWARD_MISSION_CUSTOM_SASH,
	REWARD_MISSION_BIOLOG,
	REWARD_MISSION_PASSIVE_SKILL_COMPLETE,
	REWARD_MISSION_DUNGEON,
	REWARD_MISSION_USE_ITEM,
	REWARD_MISSION_SELL_ITEM,
	REWARD_MISSION_BUY_ITEM,
	REWARD_MISSION_PLAYTIME,
	REWARD_MISSION_COMPLETE_SKILL,
};
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
typedef struct packet_skill_color
{
	BYTE bHeader;
	BYTE bSkillSlot;
	DWORD dwCol1;
	DWORD dwCol2;
	DWORD dwCol3;
	DWORD dwCol4;
	DWORD dwCol5;
}TPacketCGSkillColor;
#endif

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
typedef struct packet_effect_color
{
	BYTE bHeader;
	BYTE bSlot;
	DWORD dwCol1;
	DWORD dwCol2;
	DWORD dwCol3;
	DWORD dwCol4;
	DWORD dwCol5;
} TPacketCGEffectColor;
#endif

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
typedef struct packet_weapon_trace_color
{
	BYTE bHeader;
	DWORD dwColor;
} TPacketCGWeaponTraceColor;
#endif

#ifdef CRAFTING_SYSTEM
// Client to server packet for crafting
typedef struct SPacketCGCraftingMake
{
	BYTE header;
	BYTE bPadding[3];
	DWORD dwRecipeID;
	DWORD dwCount;
	DWORD dwImproveItemVnum;
} TPacketCGCraftingMake;

// Server to client packet for opening crafting window
typedef struct SPacketGCCraftingOpen
{
	BYTE header;
	WORD wSize;
} TPacketGCCraftingOpen;

// Category info sub-packet
typedef struct SCraftingCategory
{
	BYTE byCategoryID;
	char szName[64];
} TCraftingCategory;

// Recipe info sub-packet
typedef struct SCraftingRecipe
{
	DWORD dwRecipeID;
	BYTE byCategoryID;
	DWORD dwResultVnum;
	DWORD dwCost;
	BYTE byMaterialCount;
	// Followed by byMaterialCount * (DWORD vnum, DWORD count)
	BYTE byChance;
} TCraftingRecipe;

// Material info
typedef struct SCraftingMaterial
{
	DWORD dwVnum;
	DWORD dwCount;
} TCraftingMaterial;
#endif

#ifdef ENABLE_HUNTING_SYSTEM
typedef struct SPacketCGHuntingAction
{
	BYTE	bHeader;
	BYTE	bAction;
	DWORD	dValue;
} TPacketGCHuntingAction;

typedef struct SPacketCGOpenWindowHuntingMain
{
	BYTE	bHeader;
	DWORD	dLevel;
	DWORD	dMonster;
	DWORD	dCurCount;
	DWORD	dDestCount;
	DWORD	dMoneyMin;
	DWORD	dMoneyMax;
	DWORD	dExpMin;
	DWORD	dExpMax;
	DWORD	dItem1;
	DWORD	dItemCount1;
	DWORD	dItem2;
	DWORD	dItemCount2;
	DWORD	dItem3;
	DWORD	dItemCount3;
} TPacketGCOpenWindowHuntingMain;

typedef struct SPacketCGOpenWindowHuntingSelect
{
	BYTE	bHeader;
	DWORD	dLevel;
	BYTE	bType;
	DWORD	dMonster;
	DWORD	dCount;
	DWORD	dMoneyMin;
	DWORD	dMoneyMax;
	DWORD	dExpMin;
	DWORD	dExpMax;
	DWORD	dRaceItem;
	DWORD	dRaceItemCount;
} TPacketGCOpenWindowHuntingSelect;

typedef struct SPacketGCOpenWindowReward
{
	BYTE	bHeader;
	DWORD	dLevel;
	DWORD	dReward;
	DWORD	dRewardCount;
	DWORD	dRandomReward;
	DWORD	dRandomRewardCount;
	DWORD	dMoney;
	BYTE	bExp;
} TPacketGCOpenWindowReward;

typedef struct SPacketGCUpdateHunting
{
	BYTE	bHeader;
	DWORD	dCount;
} TPacketGCUpdateHunting;

typedef struct SPacketGCReciveRandomItems
{
	BYTE	bHeader;
	BYTE	bWindow;
	DWORD	dItemVnum;
	DWORD	dItemCount;
} TPacketGCReciveRandomItems;
#endif

#ifdef ENABLE_AUTONAME_SYSTEM
typedef struct packet_set_autoname
{
	BYTE	header;
	char	szName[CHARACTER_NAME_MAX_LEN + 1];
} TPacketCGSetAutoName;
#endif

#ifdef ENABLE_PVP_TOURNAMENT
typedef struct SPacketGCPvPInfo
{
	BYTE	header;
	DWORD	size;
} TPacketGCPvPInfo;

typedef struct SPvPDuelData
{
	DWORD	id;
	BYTE	race;
	char	name[CHARACTER_NAME_MAX_LEN + 1];
	BYTE	percent;
	unsigned int minHP;
	unsigned int maxHP;
	BYTE	score;
	bool	isPoisoned;
} TPvPDuelData;

enum
{
	PVP_DATA_UPDATE,
	PVP_DATA_UPDATE_HP,
	PVP_DATA_UPDATE_SCORE,
	PVP_DATA_DELETE,
	PVP_DATA_START_TIME,
	PVP_DATA_CLEAR_TARGET,
};
#endif

#ifdef __RENEWAL_ADMIN_CHAT__
typedef struct SPacketCGAdminChat
{
	BYTE	header;
	int		chatIdx;
	char	chatLang[90];
	char	chat[512];
} TPacketAdminChat;
#endif

#ifdef ENABLE_ARENA_MATCH
typedef struct packet_arena_kill_bar
{
	BYTE	bHeader;
	BYTE	bKillerRace;
	BYTE	bKillerWeaponType;
	BYTE	bVictimRace;
	char	szKiller[CHARACTER_NAME_MAX_LEN + 1];
	char	szVictim[CHARACTER_NAME_MAX_LEN + 1];
} TPacketGCArenaKillBar;
#endif

/* =====
   HORSE REWORK SYSTEM - by SPINU DEV
   ===== */
#ifdef ENABLE_HORSE_REWORK
enum EHorseManagerAction
{
	HORSE_MANAGER_OPEN = 0,
	HORSE_MANAGER_UPGRADE = 1,
	HORSE_MANAGER_RESET_COOLDOWN = 2,
};

enum EHorseManagerSubHeader
{
	HORSE_SUBHEADER_GC_OPEN = 0,
	HORSE_SUBHEADER_GC_UPDATE = 1,
	HORSE_SUBHEADER_GC_CLOSE = 2,
};

typedef struct SPacketCGHorseManager
{
	BYTE	bHeader;
	BYTE	bAction;
} TPacketCGHorseManager;

typedef struct SHorseRequiredItem
{
	DWORD	dwVnum;
	DWORD	dwCount;
} THorseRequiredItem;

typedef struct SPacketGCHorseManager
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bHorseLevel;
	DWORD	dwRequiredYang;
	DWORD	dwCooldownEnd;		// Timestamp cÃ¢nd expirÄƒ cooldown-ul
	DWORD	dwCooldownDuration;	// Durata totalÄƒ a cooldown-ului
	THorseRequiredItem aRequiredItems[3];	// Maxim 3 iteme necesare
} TPacketGCHorseManager;
#endif
/* END HORSE REWORK SYSTEM */

/* =====
   LEGENDARY METIN STONE SYSTEM
   ===== */
#ifdef ENABLE_LEGENDARY_METIN_STONE
typedef struct SPacketGCLegendaryStone
{
	BYTE	bHeader;
	DWORD	dwVID;				// VID of the legendary stone
	DWORD	dwEndTimestamp;		// Unix timestamp when stone expires (0 = remove timer)
} TPacketGCLegendaryStone;
#endif
/* END LEGENDARY METIN STONE SYSTEM */

/* =====
   FATAL FURY 5v5v5v5 PVP SYSTEM
   ===== */
#ifdef __FATAL_FURY__
// Sub-headers pentru pachete GC (server -> client)
enum EFatalFuryGCSubHeader
{
	FATAL_FURY_GC_SUB_QUEUE_INFO = 0,		// Info coadÄƒ
	FATAL_FURY_GC_SUB_MATCH_FOUND,			// Meci gÄƒsit
	FATAL_FURY_GC_SUB_MATCH_START,			// ÃŽncepe meciul
	FATAL_FURY_GC_SUB_MATCH_INFO,			// Info meci complet
	FATAL_FURY_GC_SUB_PHASE_CHANGE,			// Schimbare fazÄƒ
	FATAL_FURY_GC_SUB_KILL_INFO,			// Info kill
	FATAL_FURY_GC_SUB_SCORE_UPDATE,			// Update scor
	FATAL_FURY_GC_SUB_PLAYER_MARKED,		// JucÄƒtor marcat
	FATAL_FURY_GC_SUB_MATCH_END,			// SfÃ¢rÈ™it meci
	FATAL_FURY_GC_SUB_RANKING,				// Ranking
	FATAL_FURY_GC_SUB_PLAYER_DIED,			// JucÄƒtor mort
	FATAL_FURY_GC_SUB_TIME_UPDATE,			// Update timp
	FATAL_FURY_GC_SUB_QUEUE_LEFT,			// IeÈ™it din coadÄƒ
	FATAL_FURY_GC_SUB_ERROR,				// Eroare
};

// Sub-headers pentru pachete CG (client -> server)
enum EFatalFuryCGSubHeader
{
	FATAL_FURY_CG_SUB_REQUEST_QUEUE = 0,		// Cerere intrare coadÄƒ
	FATAL_FURY_CG_SUB_CANCEL_QUEUE,			// Anulare coadÄƒ
	FATAL_FURY_CG_SUB_ACCEPT_MATCH,			// Accept meci
	FATAL_FURY_CG_SUB_DECLINE_MATCH,		// Refuz meci
	FATAL_FURY_CG_SUB_REQUEST_RANKING,		// Cerere ranking
	FATAL_FURY_CG_SUB_REQUEST_STATUS,		// Cerere status
};

// Enum pentru culori echipe
enum EFatalFuryTeamColor
{
	FATAL_FURY_TEAM_RED = 0,
	FATAL_FURY_TEAM_BLUE = 1,
	FATAL_FURY_TEAM_GREEN = 2,
	FATAL_FURY_TEAM_YELLOW = 3,
	FATAL_FURY_TEAM_MAX = 4,
};

// StructurÄƒ jucÄƒtor
typedef struct SFatalFuryPlayerInfo
{
	DWORD	dwPID;
	char	szName[CHARACTER_NAME_MAX_LEN + 1];
	BYTE	bTeam;
	BYTE	bLevel;
	BYTE	bRace;
	WORD	wKills;
	WORD	wDeaths;
	WORD	wPoints;
	bool	bIsAlive;
	bool	bIsMarked;
} TFatalFuryPlayerInfo;

// StructurÄƒ echipÄƒ
typedef struct SFatalFuryTeamInfo
{
	BYTE	bTeamIndex;
	WORD	wTotalKills;
	WORD	wTotalDeaths;
	WORD	wTotalPoints;
	BYTE	bPlayersAlive;
} TFatalFuryTeamInfo;

// Pachet principal GC
typedef struct SPacketGCFatalFury
{
	BYTE	bHeader;
	BYTE	bSubHeader;
} TPacketGCFatalFury;

// Info coadÄƒ
typedef struct SPacketGCFatalFuryQueueInfo
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bPlayersInQueue;
	BYTE	bRequiredPlayers;
	DWORD	dwQueueTime;
} TPacketGCFatalFuryQueueInfo;

// Meci gÄƒsit
typedef struct SPacketGCFatalFuryMatchFound
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	DWORD	dwMatchID;
	BYTE	bAcceptTimeout;
} TPacketGCFatalFuryMatchFound;

// Start meci
typedef struct SPacketGCFatalFuryMatchStart
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	DWORD	dwMatchID;
	BYTE	bYourTeam;
	long	lMapIndex;
	long	lStartX;
	long	lStartY;
} TPacketGCFatalFuryMatchStart;

// Info meci complet
typedef struct SPacketGCFatalFuryMatchInfo
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	DWORD	dwMatchID;
	BYTE	bPhase;
	DWORD	dwPhaseTimeRemaining;
	DWORD	dwMatchTimeRemaining;
	TFatalFuryTeamInfo aTeams[FATAL_FURY_TEAM_MAX];
	BYTE	bPlayerCount;
	// urmat de bPlayerCount * TFatalFuryPlayerInfo
} TPacketGCFatalFuryMatchInfo;

// Schimbare fazÄƒ
typedef struct SPacketGCFatalFuryPhaseChange
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bNewPhase;
	DWORD	dwPhaseDuration;
	char	szPhaseMessage[64];
} TPacketGCFatalFuryPhaseChange;

// Info kill
typedef struct SPacketGCFatalFuryKillInfo
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	DWORD	dwKillerPID;
	DWORD	dwVictimPID;
	char	szKillerName[CHARACTER_NAME_MAX_LEN + 1];
	char	szVictimName[CHARACTER_NAME_MAX_LEN + 1];
	BYTE	bKillerTeam;
	BYTE	bVictimTeam;
	WORD	wPointsAwarded;
	bool	bWasMarkedKill;
} TPacketGCFatalFuryKillInfo;

// Update scor
typedef struct SPacketGCFatalFuryScoreUpdate
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	TFatalFuryTeamInfo aTeams[FATAL_FURY_TEAM_MAX];
} TPacketGCFatalFuryScoreUpdate;

// JucÄƒtor marcat
typedef struct SPacketGCFatalFuryPlayerMarked
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	DWORD	dwMarkedPID;
	char	szMarkedName[CHARACTER_NAME_MAX_LEN + 1];
	BYTE	bMarkedTeam;
	DWORD	dwMarkDuration;
} TPacketGCFatalFuryPlayerMarked;

// SfÃ¢rÈ™it meci
typedef struct SPacketGCFatalFuryMatchEnd
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bWinnerTeam;
	TFatalFuryTeamInfo aTeams[FATAL_FURY_TEAM_MAX];
	BYTE	bMVP_PID_Count;
	// urmat de MVP info
} TPacketGCFatalFuryMatchEnd;

// Ranking entry
typedef struct SFatalFuryRankEntry
{
	DWORD	dwRank;
	char	szName[CHARACTER_NAME_MAX_LEN + 1];
	DWORD	dwWins;
	DWORD	dwLosses;
	DWORD	dwKills;
	DWORD	dwDeaths;
	DWORD	dwPoints;
} TFatalFuryRankEntry;

// Ranking
typedef struct SPacketGCFatalFuryRanking
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bEntryCount;
	DWORD	dwYourRank;
	// urmat de bEntryCount * TFatalFuryRankEntry
} TPacketGCFatalFuryRanking;

// JucÄƒtor mort
typedef struct SPacketGCFatalFuryPlayerDied
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	DWORD	dwPlayerPID;
	DWORD	dwRespawnTime;
} TPacketGCFatalFuryPlayerDied;

// Update timp
typedef struct SPacketGCFatalFuryTimeUpdate
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bPhase;
	DWORD	dwPhaseTimeRemaining;
	DWORD	dwMatchTimeRemaining;
} TPacketGCFatalFuryTimeUpdate;

// Pachet CG (client -> server)
typedef struct SPacketCGFatalFury
{
	BYTE	bHeader;
	BYTE	bSubHeader;
} TPacketCGFatalFury;
#endif
/* END FATAL FURY SYSTEM */

/* COSTUME SHOP RENEWAL SYSTEM */
#ifdef COSTUME_SHOP_RENEWAL

enum ECostumeShopSubHeader
{
	COSTUME_SHOP_SUBHEADER_CG_BUY = 0,			// Client requests to buy items
	COSTUME_SHOP_SUBHEADER_CG_OPEN = 1,			// Client requests to open shop
	COSTUME_SHOP_SUBHEADER_CG_CLOSE = 2,		// Client closes shop

	COSTUME_SHOP_SUBHEADER_GC_OPEN = 0,			// Server opens shop
	COSTUME_SHOP_SUBHEADER_GC_BUY_SUCCESS = 1,	// Server confirms purchase
	COSTUME_SHOP_SUBHEADER_GC_BUY_FAIL = 2,		// Server denies purchase
	COSTUME_SHOP_SUBHEADER_GC_CLOSE = 3,		// Server closes shop
};

enum ECostumeShopBuyFailReason
{
	COSTUME_SHOP_BUY_FAIL_NOT_ENOUGH_MONEY = 0,
	COSTUME_SHOP_BUY_FAIL_INVENTORY_FULL = 1,
	COSTUME_SHOP_BUY_FAIL_INVALID_ITEM = 2,
	COSTUME_SHOP_BUY_FAIL_SHOP_CLOSED = 3,
	COSTUME_SHOP_BUY_FAIL_BUSY = 4,			// Player is busy (trade, shop, safebox, etc.)
	COSTUME_SHOP_BUY_FAIL_NOT_ENOUGH_TICKETS = 5,	// Player lacks required ticket item
};

#define COSTUME_SHOP_MAX_ITEMS 8	// Maximum items that can be bought at once

// Client to Server: Buy request
typedef struct SPacketCGCostumeShop
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	DWORD	dwItemVnums[COSTUME_SHOP_MAX_ITEMS];	// Item vnums to buy (0 = empty slot)
	BYTE	bItemCount;							// Number of items
} TPacketCGCostumeShop;

// Server to Client: Response
typedef struct SPacketGCCostumeShop
{
	BYTE	bHeader;
	BYTE	bSubHeader;
	BYTE	bResult;			// Result code (fail reason if failed)
	long long	llTotalPrice;	// Total price paid (for success) or required (for fail)
} TPacketGCCostumeShop;

#endif
/* END COSTUME SHOP RENEWAL SYSTEM */

#ifdef ENABLE_EQUIPMENT_CHANGER
enum EEquipmentChangerSubHeaderCG
{
	EC_SUBHEADER_CG_OPEN = 0,
	EC_SUBHEADER_CG_ATTACH_ITEM,
	EC_SUBHEADER_CG_EQUIP,
	EC_SUBHEADER_CG_RESET_PAGE,
	EC_SUBHEADER_CG_SET_PAGE_NAME,
	EC_SUBHEADER_CG_SET_DS_DECK,
	EC_SUBHEADER_CG_SET_PARTY_BONUS,
	EC_SUBHEADER_CG_REQUEST_UNLOCK,
	EC_SUBHEADER_CG_CONFIRM_UNLOCK,
};

enum EEquipmentChangerSubHeaderGC
{
	EC_SUBHEADER_GC_OPEN = 0,
	EC_SUBHEADER_GC_REFRESH,
	EC_SUBHEADER_GC_UNLOCK_REQUEST,
};

typedef struct SPacketCGEquipmentChanger
{
	BYTE header;
	BYTE subheader;
} TPacketCGEquipmentChanger;

typedef struct SPacketCGEquipmentChangerAttach
{
	BYTE header;
	BYTE subheader;
	BYTE pageIndex;
	BYTE slotIndex;
	BYTE invWindow;
	int invPos;
} TPacketCGEquipmentChangerAttach;

typedef struct SPacketCGEquipmentChangerPage
{
	BYTE header;
	BYTE subheader;
	BYTE pageIndex;
} TPacketCGEquipmentChangerPage;

typedef struct SPacketCGEquipmentChangerPageName
{
	BYTE header;
	BYTE subheader;
	BYTE pageIndex;
	char name[EQUIPMENT_CHANGER_PAGE_NAME_MAX + 1];
} TPacketCGEquipmentChangerPageName;

typedef struct SPacketCGEquipmentChangerByte
{
	BYTE header;
	BYTE subheader;
	BYTE pageIndex;
	BYTE value;
} TPacketCGEquipmentChangerByte;

typedef struct SPacketGCEquipmentChanger
{
	BYTE header;
	BYTE subheader;
	BYTE unlockedPageCount;
} TPacketGCEquipmentChanger;

typedef struct SPacketGCEquipmentChangerPage
{
	char name[EQUIPMENT_CHANGER_PAGE_NAME_MAX + 1];
	BYTE dsDeck;
	BYTE partyBonus;
	short cells[EQUIPMENT_CHANGER_SLOT_MAX];
	BYTE cellWindows[EQUIPMENT_CHANGER_SLOT_MAX];
} TPacketGCEquipmentChangerPage;

typedef struct SPacketGCEquipmentChangerUnlock
{
	BYTE header;
	BYTE subheader;
	BYTE pageIndex;
	long long cost;
} TPacketGCEquipmentChangerUnlock;

typedef struct SPacketGCEquipmentChangerGCPacket
{
	BYTE header;
	WORD size;
	BYTE subheader;
	BYTE data0;
	union
	{
		TPacketGCEquipmentChangerPage pages[EQUIPMENT_CHANGER_PAGE_MAX];
		struct
		{
			long long cost;
			BYTE padding[sizeof(TPacketGCEquipmentChangerPage) * EQUIPMENT_CHANGER_PAGE_MAX - sizeof(long long)];
		} unlock;
	} data;
} TPacketGCEquipmentChangerGCPacket;
#endif

#ifdef ENABLE_MAILBOX
typedef struct packet_mailbox_process
{
	packet_mailbox_process()
		: bArg1(0), bArg2(0) {}
	BYTE bHeader;
	BYTE bSubHeader;
	BYTE bArg1;
	BYTE bArg2;
} TPacketMailboxProcess;

typedef struct SMailBoxRespondUnreadData
{
	BYTE bHeader;
	BYTE bItemMessageCount;
	BYTE bCommonMessageCount;
	bool bGMVisible;
} TMailBoxRespondUnreadData;

typedef struct packet_mailbox_process_all
{
	BYTE Index;
} TPacketGCMailboxProcessAll;

typedef struct packet_mailbox_add_data
{
	BYTE bHeader;
	BYTE Index;
	char szFrom[CHARACTER_NAME_MAX_LEN + 1];
	char szMessage[100 + 1];
	long long iYang;
	int iWon;
	DWORD ItemVnum;
	DWORD ItemCount;
	long alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
	DWORD dwTransmutationVnum;
#ifdef ENABLE_COLOR_SLOT_ITEM
	DWORD color;
#endif
} TPacketGCMailBoxAddData;

typedef struct packet_mailbox_message
{
	int32_t SendTime;   /* wire: was time_t — must match server int32_t */
	int32_t DeleteTime;
	char szTitle[25 + 1];
	bool bIsGMPost;
	bool bIsItemExist;
	bool bIsConfirm;
} TPacketGCMailBoxMessage;

typedef struct packet_mailbox
{
	BYTE bHeader;
	WORD wSize;
} TPacketGCMailBox;

typedef struct packet_mailbox_write
{
	BYTE bHeader;
	char szName[CHARACTER_NAME_MAX_LEN + 1];
	char szTitle[25 + 1];
	char szMessage[100 + 1];
	TItemPos pos;
	long long iYang;
	int iWon;
} TPacketCGMailboxWrite;

typedef struct packet_mailbox_write_confirm
{
	BYTE bHeader;
	char szName[CHARACTER_NAME_MAX_LEN + 1];
} TPacketCGMailboxWriteConfirm;
#endif

#ifdef __ACHIEVEMENT__
enum EAchievement
{
	ACHIEVEMENT_MISSION_MOB,
	ACHIEVEMENT_MISSION_STONE,
	ACHIEVEMENT_MISSION_BOSS,

	ACHIEVEMENT_MISSION_REACH_LEVEL,
	ACHIEVEMENT_MISSION_REACH_MOVESPEED,
	ACHIEVEMENT_MISSION_PLAYTIME,

	ACHIEVEMENT_MISSION_RIDE_MOUNT,

	ACHIEVEMENT_MISSION_PET_TIME,
	ACHIEVEMENT_MISSION_SUMMON_PET,

	ACHIEVEMENT_MISSION_FISHING,
	ACHIEVEMENT_MISSION_FISHING_USE,

	ACHIEVEMENT_MISSION_PLAYER,

	ACHIEVEMENT_MISSION_PLAYER_DAMAGE,
	ACHIEVEMENT_MISSION_PLAYER_GET_DAMAGE,

	ACHIEVEMENT_MISSION_PLAYER_DIE,

	ACHIEVEMENT_MISSION_WIN_DUEL,
	ACHIEVEMENT_MISSION_WIN_GUILDWAR,

	ACHIEVEMENT_MISSION_COLLECT_ITEM,
	ACHIEVEMENT_MISSION_COLLECT_YANG,
	ACHIEVEMENT_MISSION_COLLECT_ALIGNMENT,

	ACHIEVEMENT_MISSION_VISIT_MAP,

	ACHIEVEMENT_MISSION_SPEND_SEARCH_SHOP,

	ACHIEVEMENT_MISSION_SPEND_SHOP,
	ACHIEVEMENT_MISSION_SPEND_REFINE,
	ACHIEVEMENT_MISSION_UPGRADE_9,
	ACHIEVEMENT_MISSION_WITHDRAW_SHOP_YANG,
	ACHIEVEMENT_MISSION_TRADE_EXCHANGE,

	ACHIEVEMENT_MISSION_JOIN_GUILD,
	ACHIEVEMENT_MISSION_FRIENDLIST,
	ACHIEVEMENT_MISSION_WHISPER_CHAT,
	ACHIEVEMENT_MISSION_SHOUT_CHAT,
	ACHIEVEMENT_MISSION_PARTY,

	ACHIEVEMENT_MISSION_SKILL_REACH_M,
	ACHIEVEMENT_MISSION_SKILL_REACH_G,
	ACHIEVEMENT_MISSION_SKILL_REACH_P,
	ACHIEVEMENT_MISSION_SKILL_REACH_L,

	ACHIEVEMENT_MISSION_DUNGEON,
	ACHIEVEMENT_MISSION_DUNGEON_TIME,

	ACHIEVEMENT_MISSION_MAX,

	ACHIEVEMENT_PACKET_LOAD_MISSION = 0,
	ACHIEVEMENT_PACKET_UPDATE_MISSION,
	ACHIEVEMENT_PACKET_UPDATE_POINT,
	ACHIEVEMENT_PACKET_UPDATE_TITLE,
	ACHIEVEMENT_PACKET_UPDATE_RANK,
	ACHIEVEMENT_PACKET_UPDATE_BONUS_SLOT,
	ACHIEVEMENT_PACKET_UPDATE_CUSTOM_TITLE,

	ACHIEVEMENT_SUB_BY_NONE = 0,
	ACHIEVEMENT_SUB_BY_RACE,
	ACHIEVEMENT_SUB_BY_TYPE,
	ACHIEVEMENT_SUB_BY_MAP_INDEX,
	ACHIEVEMENT_SUB_BY_EMPIRE,
	ACHIEVEMENT_SUB_BY_JOB,
	ACHIEVEMENT_SUB_ITEM,
	ACHIEVEMENT_SUB_MAX,
};
typedef struct packet_achievement
{
	BYTE		bHeader;
	WORD		wSize;
	BYTE		bSubHeader;
} TPacketGCAchievement;
typedef struct SAchievementRank
{
	BYTE bIdx, bEmpire, bLevel;
	char name[CHARACTER_NAME_MAX_LEN + 1];
	char guildName[GUILD_NAME_MAX_LEN + 1];
	DWORD dwCount;
} TAchievementRank;
typedef struct SAchievementMissionPacket
{
	WORD	wID;
	unsigned long long	lluValue;
	int		iTime;
} TAchievementMissionPacket;
#endif

#pragma pack(pop)

#ifdef ENABLE_ENTITY_PRELOADING
#pragma pack(push, 1)
/*** HEADER_GC_PRELOAD_ENTITIES ***/
typedef struct packet_preload_entities
{
	BYTE header;
	WORD size;
	WORD count;
} TPacketGCPreloadEntities;
#pragma pack(pop)
#endif

#ifdef ENABLE_FLY_MOUNT
#pragma pack(push, 1)
typedef struct command_new_movements_packet
{
	BYTE	header;
	DWORD	vid;
	int		type;	// 0 = fly height update, 1 = fly off, 5 = land
	int		val;	// inaltime * 100
} TPacketNewMovement;
#pragma pack(pop)
#endif

#ifdef ENABLE_INVENTORY_VIEWER
#pragma pack(push, 1)
enum EInventoryViewerSubHeaderCG
{
	IV_SUBHEADER_CG_REQUEST = 0,
};

enum EInventoryViewerSubHeaderGC
{
	IV_SUBHEADER_GC_OPEN = 0,
	IV_SUBHEADER_GC_ITEM = 1,
	IV_SUBHEADER_GC_END = 2,
};

typedef struct SInventoryViewerItemData
{
	BYTE window_type;
	WORD cell;
	DWORD vnum;
	DWORD count;
	long alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];
#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemApplyRandom aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif
} TInventoryViewerItemData;

typedef struct SPacketCGInventoryViewer
{
	BYTE header;
	BYTE subheader;
	DWORD vid;
} TPacketCGInventoryViewer;

typedef struct SPacketGCInventoryViewerOpen
{
	BYTE header;
	BYTE subheader;
	DWORD vid;
	long long gold;
} TPacketGCInventoryViewerOpen;

typedef struct SPacketGCInventoryViewerItem
{
	BYTE header;
	BYTE subheader;
	TInventoryViewerItemData item;
} TPacketGCInventoryViewerItem;

typedef struct SPacketGCInventoryViewerEnd
{
	BYTE header;
	BYTE subheader;
} TPacketGCInventoryViewerEnd;

typedef struct SPacketGCInventoryViewer
{
	BYTE header;
	BYTE subheader;
	DWORD vid;
	long long gold;
	TInventoryViewerItemData item;
} TPacketGCInventoryViewer;
#pragma pack(pop)
#endif
