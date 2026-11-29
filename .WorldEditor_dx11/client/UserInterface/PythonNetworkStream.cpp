#include "StdAfx.h"
#include "../eterLib/NetPacketHeaderMap.h"
#include "../eterBase/StartupClientLog.h"
#include "../eterBase/FrameRenderTrace.h"

#include "PythonNetworkStream.h"
#include "Packet.h"
#include <vector>
#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif
#include "NetworkActorManager.h"

#include "GuildMarkDownloader.h"
#include "GuildMarkUploader.h"
#include "MarkManager.h"

#include "ProcessCRC.h"
#include "PythonChat.h"
#include "PythonCharacterManager.h"
#include "PythonMessenger.h"
#include "PythonApplication.h"
#include "PythonBackground.h"
#include "PythonPlayerSettingsModule.h"
#ifdef ENABLE_ENTITY_PRELOADING
#include "../GameLib/RaceManager.h"
#endif
#include "PythonTextTail.h"
#ifdef ENABLE_BATTLEPASS
#include "BattlePassUtils.hpp"
#endif
// MARK_BUG_FIX
static DWORD gs_nextDownloadMarkTime = 0;
// END_OF_MARK_BUG_FIX


#ifdef ENABLE_LARGE_DYNAMIC_PACKETS //@force_add
enum
{
	STATIC_SIZE_PACKET = 0,
	DYNAMIC_SIZE_PACKET,
	LARGE_DYNAMIC_SIZE_PACKET,
};
#else
#define LARGE_DYNAMIC_SIZE_PACKET DYNAMIC_SIZE_PACKET
#endif

// Packet ---------------------------------------------------------------------------
class CMainPacketHeaderMap : public CNetworkPacketHeaderMap
{
	public:
#ifndef ENABLE_LARGE_DYNAMIC_PACKETS
		enum
		{
			STATIC_SIZE_PACKET = false,
			DYNAMIC_SIZE_PACKET = true,
		};
#endif

		CMainPacketHeaderMap()
		{
			Set(HEADER_GC_EMPIRE,					CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCEmpire),				STATIC_SIZE_PACKET));
			Set(HEADER_GC_WARP,						CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCWarp),					STATIC_SIZE_PACKET));
			Set(HEADER_GC_WARP_LOCAL,				CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCWarpLocal),				STATIC_SIZE_PACKET));
#ifdef ENABLE_WARP_KEY
			Set(HEADER_GC_WARP_KEY,					CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCWarpKey),				STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_SKILL_COOLTIME_END,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSkillCoolTimeEnd),		STATIC_SIZE_PACKET));
#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
			Set(HEADER_GC_QUEST_INFO, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCQuestInfo), LARGE_DYNAMIC_SIZE_PACKET));
#else
			Set(HEADER_GC_QUEST_INFO, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCQuestInfo), DYNAMIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_REQUEST_MAKE_GUILD,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCBlank), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PVP,						CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPVP),					STATIC_SIZE_PACKET));
			Set(HEADER_GC_DUEL_START,				CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDuelStart),			STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHARACTER_ADD,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCharacterAdd),			STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHAR_ADDITIONAL_INFO,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCharacterAdditionalInfo), STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHARACTER_ADD2,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCharacterAdd2),			STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHARACTER_UPDATE,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCharacterUpdate),		STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHARACTER_UPDATE2,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCharacterUpdate2),		STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHARACTER_DEL,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCharacterDelete),		STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHARACTER_MOVE,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMove),				STATIC_SIZE_PACKET));
			Set(HEADER_GC_ATTACK,					CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCAttack),				STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHAT,						CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCChat),				DYNAMIC_SIZE_PACKET));
#ifdef ENABLE_SUPPORT_SYSTEM
			Set(HEADER_GC_SUPPORT_SKILL,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSupportUseSkill),			STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_SYNC_POSITION,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCC2C),				DYNAMIC_SIZE_PACKET));

			Set(HEADER_GC_LOGIN_SUCCESS3,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCLoginSuccess3),			STATIC_SIZE_PACKET));
			Set(HEADER_GC_LOGIN_SUCCESS4,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCLoginSuccess4),			STATIC_SIZE_PACKET));
			Set(HEADER_GC_LOGIN_FAILURE,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCLoginFailure),			STATIC_SIZE_PACKET));

			Set(HEADER_GC_PLAYER_CREATE_SUCCESS,		 CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPlayerCreateSuccess), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PLAYER_CREATE_FAILURE,		 CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCreateFailure), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PLAYER_DELETE_SUCCESS,		 CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDestroyCharacterSuccess), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PLAYER_DELETE_WRONG_SOCIAL_ID, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDestroyCharacterFailure), STATIC_SIZE_PACKET));

			Set(HEADER_GC_STUN,					CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCStun),				STATIC_SIZE_PACKET));
			Set(HEADER_GC_DEAD,					CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDead),				STATIC_SIZE_PACKET));

			Set(HEADER_GC_MAIN_CHARACTER,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMainCharacter),			STATIC_SIZE_PACKET));

			// SUPPORT_BGM
			Set(HEADER_GC_MAIN_CHARACTER2_EMPIRE,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMainCharacter2_EMPIRE), STATIC_SIZE_PACKET));
			Set(HEADER_GC_MAIN_CHARACTER3_BGM,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMainCharacter3_BGM), STATIC_SIZE_PACKET));
			Set(HEADER_GC_MAIN_CHARACTER4_BGM_VOL,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMainCharacter4_BGM_VOL), STATIC_SIZE_PACKET));
			// END_OFSUPPORT_BGM

#ifdef ENABLE_SHOW_CHEST_DROP
			Set(HEADER_GC_CHESTDROP, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCChestDrop), DYNAMIC_SIZE_PACKET));
#endif

			Set(HEADER_GC_PLAYER_POINTS,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPoints), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PLAYER_POINT_CHANGE,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPointChange), STATIC_SIZE_PACKET));

			Set(HEADER_GC_ITEM_DEL,				CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemDelDeprecated), STATIC_SIZE_PACKET));
			Set(HEADER_GC_ITEM_SET,				CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemSet), STATIC_SIZE_PACKET));

			Set(HEADER_GC_ITEM_USE,				CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemUse), STATIC_SIZE_PACKET));
			Set(HEADER_GC_ITEM_UPDATE,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemUpdate), STATIC_SIZE_PACKET));
#ifdef USE_EXPANDED_ITEM_REFRESH
            Set(HEADER_GC_ITEM_UPDATE_COUNT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemUpdateCount), STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_ITEM_GROUND_ADD,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemGroundAdd), STATIC_SIZE_PACKET));
			Set(HEADER_GC_ITEM_GROUND_DEL,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemGroundDel), STATIC_SIZE_PACKET));
			Set(HEADER_GC_ITEM_OWNERSHIP,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemOwnership), STATIC_SIZE_PACKET));
#ifdef __ACHIEVEMENT__
			Set(HEADER_GC_ACHIEVEMENT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCAchievement), DYNAMIC_SIZE_PACKET));
#endif

			Set(HEADER_GC_QUICKSLOT_ADD,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCQuickSlotAdd), STATIC_SIZE_PACKET));
			Set(HEADER_GC_QUICKSLOT_DEL,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCQuickSlotDel), STATIC_SIZE_PACKET));
			Set(HEADER_GC_QUICKSLOT_SWAP,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCQuickSlotSwap), STATIC_SIZE_PACKET));

			Set(HEADER_GC_WHISPER,				CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCWhisper), STATIC_SIZE_PACKET));
#ifdef ENABLE_NEW_WHISPER_MESSENGER
			Set(HEADER_GC_WHISPER_DETAILS,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCWhisperDetails), STATIC_SIZE_PACKET));
			Set(HEADER_GC_WHISPER_STATUS,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCWhisperStatus), STATIC_SIZE_PACKET));
#endif
#if defined(__BL_67_ATTR__)
			Set(HEADER_GC_OPEN_67_ATTR, 		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacket67AttrOpenClose), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_EVENT_MANAGER
			Set(HEADER_GC_EVENT_MANAGER, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCEventManager), DYNAMIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_CHARACTER_POSITION,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPosition), STATIC_SIZE_PACKET));
			Set(HEADER_GC_MOTION,				CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMotion), STATIC_SIZE_PACKET));

			Set(HEADER_GC_SHOP,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCShop), DYNAMIC_SIZE_PACKET));
			Set(HEADER_GC_EXCHANGE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketExchange), STATIC_SIZE_PACKET));
#if defined(__BL_BATTLE_ROYALE__)
			Set(HEADER_GC_BATTLE_ROYALE,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCBattleRoyale), DYNAMIC_SIZE_PACKET));
#endif

			Set(HEADER_GC_PING,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPing), STATIC_SIZE_PACKET));
#ifdef ENABLE_PINGTIME
			Set(HEADER_GC_PING_RTT,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPingRtt), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_PVP_TOURNAMENT
		Set(HEADER_GC_PVP_DUEL, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPvPInfo), DYNAMIC_SIZE_PACKET));
#endif
#ifdef ENABLE_EXCHANGE_LOG
			Set(HEADER_GC_EXCHANGE_LOG, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCExchangeLog), DYNAMIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_SCRIPT,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCScript), DYNAMIC_SIZE_PACKET));
			Set(HEADER_GC_QUEST_CONFIRM,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCQuestConfirm), STATIC_SIZE_PACKET));
#ifdef ENABLE_GUILD_MARK_PASS
			Set(HEADER_GC_GUILDMARK_PASS,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketMarkPass), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_SEND_TARGET_INFO
			Set(HEADER_GC_TARGET_INFO, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCTargetInfo), LARGE_DYNAMIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_TARGET,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCTarget), STATIC_SIZE_PACKET));
			Set(HEADER_GC_MOUNT,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMount), STATIC_SIZE_PACKET));
#ifdef ENABLE_MANAGER_BANK_SYSTEM
			Set(HEADER_GC_BANK, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketCGBank), STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_CHANGE_SPEED,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCChangeSpeed), STATIC_SIZE_PACKET));
#if defined(WJ_COMBAT_ZONE)
			Set(HEADER_GC_RANKING_COMBAT_ZONE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCombatZoneRanking), STATIC_SIZE_PACKET));
			Set(HEADER_GC_SEND_COMBAT_ZONE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSendCombatZone), STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_HANDSHAKE,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCHandshake), STATIC_SIZE_PACKET));
			Set(HEADER_GC_HANDSHAKE_OK,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCBlank), STATIC_SIZE_PACKET));
			Set(HEADER_GC_BINDUDP,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCBindUDP), STATIC_SIZE_PACKET));
			Set(HEADER_GC_OWNERSHIP,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCOwnership), STATIC_SIZE_PACKET));
			Set(HEADER_GC_CREATE_FLY,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCreateFly), STATIC_SIZE_PACKET));
#ifdef _IMPROVED_PACKET_ENCRYPTION_
			Set(HEADER_GC_KEY_AGREEMENT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketKeyAgreement), STATIC_SIZE_PACKET));
			Set(HEADER_GC_KEY_AGREEMENT_COMPLETED, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketKeyAgreementCompleted), STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_ADD_FLY_TARGETING, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCFlyTargeting), STATIC_SIZE_PACKET));
			Set(HEADER_GC_FLY_TARGETING, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCFlyTargeting), STATIC_SIZE_PACKET));

			Set(HEADER_GC_PHASE,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPhase), STATIC_SIZE_PACKET));
			Set(HEADER_GC_SKILL_LEVEL,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSkillLevel), STATIC_SIZE_PACKET));
			Set(HEADER_GC_SKILL_LEVEL_NEW,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSkillLevelNew), STATIC_SIZE_PACKET));

			Set(HEADER_GC_MESSENGER,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMessenger), DYNAMIC_SIZE_PACKET));
			Set(HEADER_GC_GUILD,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCGuild), DYNAMIC_SIZE_PACKET));

			Set(HEADER_GC_PARTY_INVITE,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPartyInvite), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PARTY_ADD,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPartyAdd), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PARTY_UPDATE,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPartyUpdate), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PARTY_REMOVE,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPartyRemove), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PARTY_LINK,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPartyLink), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PARTY_UNLINK,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPartyUnlink), STATIC_SIZE_PACKET));
			Set(HEADER_GC_PARTY_PARAMETER,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPartyParameter), STATIC_SIZE_PACKET));

#ifdef TOURNAMENT_PVP_SYSTEM
			Set(HEADER_GC_TOURNAMENT_ADD,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCTournamentAdd), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_ITEMSHOP
#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
			Set(HEADER_GC_ITEMSHOP, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemShop), LARGE_DYNAMIC_SIZE_PACKET));
#else
			Set(HEADER_GC_ITEMSHOP, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemShop), DYNAMIC_SIZE_PACKET));
#endif
#endif
			Set(HEADER_GC_SAFEBOX_SET,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemSet), STATIC_SIZE_PACKET));
			Set(HEADER_GC_SAFEBOX_DEL,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemDel), STATIC_SIZE_PACKET));
			Set(HEADER_GC_SAFEBOX_WRONG_PASSWORD,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSafeboxWrongPassword), STATIC_SIZE_PACKET));
			Set(HEADER_GC_SAFEBOX_SIZE,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSafeboxSize), STATIC_SIZE_PACKET));
			Set(HEADER_GC_SAFEBOX_MONEY_CHANGE,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSafeboxMoneyChange), STATIC_SIZE_PACKET));

			Set(HEADER_GC_FISHING,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCFishing), STATIC_SIZE_PACKET));
			Set(HEADER_GC_DUNGEON, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDungeon), DYNAMIC_SIZE_PACKET));
			//Set(HEADER_GC_SLOW_TIMER, CNetworkPacketHeaderMap::TPacketType(sizeof(BYTE), STATIC_SIZE_PACKET));
			Set(HEADER_GC_TIME, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCTime), STATIC_SIZE_PACKET));
			Set(HEADER_GC_WALK_MODE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCWalkMode), STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHANGE_SKILL_GROUP, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCChangeSkillGroup), STATIC_SIZE_PACKET));
			Set(HEADER_GC_REFINE_INFORMATION, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCRefineInformation), STATIC_SIZE_PACKET));
			Set(HEADER_GC_REFINE_INFORMATION_NEW, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCRefineInformation), STATIC_SIZE_PACKET));
			Set(HEADER_GC_SEPCIAL_EFFECT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSpecialEffect), STATIC_SIZE_PACKET));
#ifdef M2_USE_NPC_POSITION_PACKET
			Set(HEADER_GC_NPC_POSITION, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCNPCPosition), DYNAMIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_CHANGE_NAME, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCChangeName), STATIC_SIZE_PACKET));
			Set(HEADER_GC_LOGIN_KEY, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCLoginKey), STATIC_SIZE_PACKET));

			Set(HEADER_GC_AUTH_SUCCESS, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCAuthSuccess), STATIC_SIZE_PACKET));
			Set(HEADER_GC_CHANNEL, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCChannel), STATIC_SIZE_PACKET));
			Set(HEADER_GC_VIEW_EQUIP, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCViewEquip), STATIC_SIZE_PACKET));
			Set(HEADER_GC_LAND_LIST, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCLandList), DYNAMIC_SIZE_PACKET));

			//Set(HEADER_GC_TARGET_CREATE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCTargetCreate), STATIC_SIZE_PACKET));
			Set(HEADER_GC_TARGET_UPDATE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCTargetUpdate), STATIC_SIZE_PACKET));
			Set(HEADER_GC_TARGET_DELETE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCTargetDelete), STATIC_SIZE_PACKET));
			Set(HEADER_GC_TARGET_CREATE_NEW, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCTargetCreateNew), STATIC_SIZE_PACKET));

			Set(HEADER_GC_AFFECT_ADD, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCAffectAdd), STATIC_SIZE_PACKET));
			Set(HEADER_GC_AFFECT_REMOVE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCAffectRemove), STATIC_SIZE_PACKET));

			Set(HEADER_GC_MALL_OPEN, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMallOpen), STATIC_SIZE_PACKET));
			Set(HEADER_GC_MALL_SET, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemSet), STATIC_SIZE_PACKET));
			Set(HEADER_GC_MALL_DEL, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCItemDel), STATIC_SIZE_PACKET));

			Set(HEADER_GC_LOVER_INFO, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCLoverInfo), STATIC_SIZE_PACKET));
			Set(HEADER_GC_LOVE_POINT_UPDATE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCLovePointUpdate), STATIC_SIZE_PACKET));

Set(HEADER_GC_DIG_MOTION, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDigMotion), STATIC_SIZE_PACKET));
#if defined(GUILD_RANK_SYSTEM)
			Set(HEADER_GC_GUILD_RANKING, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCGuildRankingSend), STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_DAMAGE_INFO, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDamageInfo), STATIC_SIZE_PACKET));

			Set(HEADER_GC_SPECIFIC_EFFECT,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSpecificEffect), STATIC_SIZE_PACKET));
#ifdef __RENEWAL_ADMIN_CHAT__
			Set(HEADER_GC_ADMINCHAT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketAdminChat), STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_CHEAT_BLACKLIST, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCheatBlacklist), STATIC_SIZE_PACKET));

			Set(HEADER_GC_DRAGON_SOUL_REFINE,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDragonSoulRefine), STATIC_SIZE_PACKET));
#ifdef ENABLE_ENTITY_PRELOADING
			Set(HEADER_GC_PRELOAD_ENTITIES, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCPreloadEntities), DYNAMIC_SIZE_PACKET));
#endif
#ifdef ENABLE_FLY_MOUNT
			Set(HEADER_GC_NEW_MOVEMENTS, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketNewMovement), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_ENTITY_LOADING
			Set(HEADER_GC_ENTITY, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCEntity), DYNAMIC_SIZE_PACKET));
#endif
#ifdef ENABLE_NEW_DETAILS_GUI
			Set(HEADER_GC_KILL_LOG, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCKillLOG), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_SWITCHBOT_WORLDARD
			Set(HEADER_GC_SWITCHBOT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSwitchBotReceive),				STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_EQUIPMENT_CHANGER
			Set(HEADER_GC_EQUIPMENT_CHANGER, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCEquipmentChangerGCPacket), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_INVENTORY_VIEWER
			Set(HEADER_GC_INVENTORY_VIEWER, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCInventoryViewer), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_MAILBOX
			Set(HEADER_GC_MAILBOX_PROCESS, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketMailboxProcess), STATIC_SIZE_PACKET));
			Set(HEADER_GC_MAILBOX, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMailBox), DYNAMIC_SIZE_PACKET));
			Set(HEADER_GC_MAILBOX_ADD_DATA, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMailBoxAddData), STATIC_SIZE_PACKET));
			Set(HEADER_GC_MAILBOX_ALL, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMailBox), DYNAMIC_SIZE_PACKET));
			Set(HEADER_GC_MAILBOX_UNREAD, CNetworkPacketHeaderMap::TPacketType(sizeof(TMailBoxRespondUnreadData), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_SWITCHBOT
			Set(HEADER_GC_SWITCHBOT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSwitchbot), DYNAMIC_SIZE_PACKET));
#endif

#ifdef NEW_WORD_BOSS_SYSTEM
			Set(HEADER_GC_WORLD_BOSS, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCWorldBoss), DYNAMIC_SIZE_PACKET));
#endif

			Set(HEADER_GC_UNK_213,			CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCUnk213), STATIC_SIZE_PACKET)); // @fixme007
#ifdef ENABLE_SASH_SYSTEM
			Set(HEADER_GC_SASH, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketSash), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_CALENDAR_SYSTEM
			Set(HEADER_GC_CALENDAR_SYSTEM,		CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCalendarReceive), STATIC_SIZE_PACKET));
			Set(HEADER_GC_CALENDAR_SYSTEM_ADM,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCalendarReceiveADM), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_AURA_SYSTEM
			Set(HEADER_GC_AURA, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCAura), DYNAMIC_SIZE_PACKET));
#endif
#ifdef ENABLE_DUNGEON_INFO
			Set(HEADER_GC_DUNGEON_INFO_SYSTEM,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDungeonInfoReceive), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_ARENA_MATCH
			Set(HEADER_GC_ARENA_KILL_BAR, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCArenaKillBar), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_KINGDOMS_WAR
			Set(HEADER_GC_KINGDOMSWAR, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketKingdomWar), STATIC_SIZE_PACKET));
#endif

#ifdef ENABLE_DROP_ITEM_WORLDARD
			Set(HEADER_GC_DROP_ITEM_SYSTEM,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCDropItemReceive), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
			Set(HEADER_GC_CUBE_RENEWAL,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCubeRenewalReceive), STATIC_SIZE_PACKET));
#endif			

#ifdef BATTLEPASS_WORLDARD
			Set(HEADER_GC_BATTLEPASS,	CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCBattlePass), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_YOHARA_SYSTEM
			Set(HEADER_GC_SUNGMA_ATTR_UPDATE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCSungmaAttrUpdate), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_MINI_GAME_CATCH_KING
		Set(HEADER_GC_MINI_GAME_CATCH_KING, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMiniGameCatchKing), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_FISH_EVENT
		Set(HEADER_GC_FISH_EVENT_INFO, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCFishEventInfo), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_MINIGAME_BNW
		Set(HEADER_GC_MINIGAME_BNW, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCMinigameBnw), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_RANKING
		Set(HEADER_GC_RANKING_SEND, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCRankingTable), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_GAME_STATISTICS
		Set(HEADER_GC_GAME_STATISTICS, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCGameStatistics), STATIC_SIZE_PACKET));
		Set(HEADER_GC_GAME_STATISTICS_PERSONAL, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCGameStatisticsPersonal), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_STACK_ATTR
		Set(HEADER_GC_STACK_ATTR_ITEM, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCStackAttrItem), STATIC_SIZE_PACKET));
#endif
#ifdef __BUFFI_SUPPORT__
		Set(HEADER_GC_BUFFI_SKILL, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCBuffiSkill), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
			Set(HEADER_GC_NEW_OFFLINESHOP, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCNewOfflineshop), LARGE_DYNAMIC_SIZE_PACKET));
#endif
#ifdef USE_CAPTCHA_SYSTEM
            Set(HEADER_GC_CAPTCHA, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCaptcha), STATIC_SIZE_PACKET));
            Set(HEADER_GC_CLOSECLIENT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketEmpty), STATIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_RANK_INFO, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCRankInfo), STATIC_SIZE_PACKET));
#ifdef ENABLE_ACCUMULATE_DAMAGE_DISPLAY
			Set(HEADER_GC_HIT_COUNT_INFO, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCHitCountInfo), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_BATTLEPASS
			Set(net_battlepass::HEADER_GC_BATTLEPASS, TPacketType(sizeof(net_battlepass::packet_battlepass), DYNAMIC_SIZE_PACKET));
#endif
			Set(HEADER_GC_BATTLE_ROYALE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCBattleRoyale), STATIC_SIZE_PACKET));
#if defined(ENABLE_VOICE_CHAT)
			Set(HEADER_GC_VOICE_CHAT, CNetworkPacketHeaderMap::TPacketType(sizeof(TVoiceChatPacket), DYNAMIC_SIZE_PACKET));
#endif
#ifdef USE_CRYSTAL_SYSTEM
			Set(HEADER_GC_SHARD_CRAFT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCShardCraft), DYNAMIC_SIZE_PACKET));
#endif
#ifdef ENABLE_HUNTING_SYSTEM
			Set(HEADER_GC_HUNTING_OPEN_MAIN, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCOpenWindowHuntingMain), STATIC_SIZE_PACKET));
			Set(HEADER_GC_HUNTING_OPEN_SELECT, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCOpenWindowHuntingSelect), STATIC_SIZE_PACKET));
			Set(HEADER_GC_HUNTING_OPEN_REWARD, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCOpenWindowReward), STATIC_SIZE_PACKET));
			Set(HEADER_GC_HUNTING_UPDATE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCUpdateHunting), STATIC_SIZE_PACKET));
			Set(HEADER_GC_HUNTING_RECIVE_RAND_ITEMS, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCReciveRandomItems), STATIC_SIZE_PACKET));
#endif

#ifdef ENABLE_HORSE_REWORK
			Set(HEADER_GC_HORSE_MANAGER, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCHorseManager), STATIC_SIZE_PACKET));
#endif

#ifdef COSTUME_SHOP_RENEWAL
			Set(HEADER_GC_COSTUME_SHOP, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCCostumeShop), STATIC_SIZE_PACKET));
#endif
#ifdef ENABLE_TRACK_FARM
			Set(HEADER_GC_FARMING_SESSION, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCFarmingSession), DYNAMIC_SIZE_PACKET));
#endif
#ifdef ENABLE_LEGENDARY_METIN_STONE
			Set(HEADER_GC_LEGENDARY_STONE, CNetworkPacketHeaderMap::TPacketType(sizeof(TPacketGCLegendaryStone), STATIC_SIZE_PACKET));
#endif
		}
};

int g_iLastPacket[2] = { 0, 0 };
std::deque<int32_t> g_dLastPackets = {};
std::deque<int32_t> g_dLastSizes = {};

void CPythonNetworkStream::ExitApplication()
{
	if (__IsNotPing())
	{
		AbsoluteExitApplication();
	}
	else
	{
		SendChatPacket("/quit");
	}
}

void CPythonNetworkStream::ExitGame()
{
	if (__IsNotPing())
	{
		LogOutGame();
	}
	else
	{
		SendChatPacket("/phase_select");
	}
}


void CPythonNetworkStream::LogOutGame()
{
	if (__IsNotPing())
	{
		AbsoluteExitGame();
	}
	else
	{
		SendChatPacket("/logout");
	}
}

void CPythonNetworkStream::AbsoluteExitGame()
{
	if (!IsOnline())
		return;

	OnRemoteDisconnect();
	Disconnect();
}

void CPythonNetworkStream::AbsoluteExitApplication()
{
	PostQuitMessage(0);
}

bool CPythonNetworkStream::__IsNotPing()
{
	// ������ ���� �ȿö� üũ�̳� ������ ��Ȯ�� ���߾�� �Ѵ�.
	return false;
}

DWORD CPythonNetworkStream::GetGuildID()
{
	return m_dwGuildID;
}

UINT CPythonNetworkStream::UploadMark(const char * c_szImageFileName)
{
	// MARK_BUG_FIX
	if (0 == m_dwGuildID)
		return ERROR_MARK_UPLOAD_NEED_RECONNECT;

	gs_nextDownloadMarkTime = 0;
	// END_OF_MARK_BUG_FIX

	UINT uError=ERROR_UNKNOWN;
	CGuildMarkUploader& rkGuildMarkUploader=CGuildMarkUploader::Instance();
#ifdef ENABLE_GUILD_MARK_PASS
	if (!rkGuildMarkUploader.Connect(m_kMarkAuth.m_kNetAddr, m_kMarkAuth.m_dwHandle, m_kMarkAuth.m_dwRandomKey, m_dwGuildID, m_dwGuildMarkPass, c_szImageFileName, &uError))
#else
	if (!rkGuildMarkUploader.Connect(m_kMarkAuth.m_kNetAddr, m_kMarkAuth.m_dwHandle, m_kMarkAuth.m_dwRandomKey, m_dwGuildID, c_szImageFileName, &uError))
#endif
	{
		switch (uError)
		{
			case CGuildMarkUploader::ERROR_CONNECT:
				return ERROR_CONNECT_MARK_SERVER;
				break;
			case CGuildMarkUploader::ERROR_LOAD:
				return ERROR_LOAD_MARK;
				break;
			case CGuildMarkUploader::ERROR_WIDTH:
				return ERROR_MARK_WIDTH;
				break;
			case CGuildMarkUploader::ERROR_HEIGHT:
				return ERROR_MARK_HEIGHT;
				break;
			default:
				return ERROR_UNKNOWN;
		}
	}

	// Upload is async; local apply + UI refresh happen in GuildMarkUploader after send.
	// Do not force reconnect — mark appears instantly for uploader.
	return ERROR_NONE;
}

#ifdef ENABLE_GUILD_MARK_INSTANT_REFRESH
void CPythonNetworkStream::OnGuildMarkUploaded(DWORD dwGuildID)
{
	if (m_apoPhaseWnd[PHASE_WINDOW_GAME])
		PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_GuildMarkUploaded", Py_BuildValue("(i)", dwGuildID));
}

void CPythonNetworkStream::ForceDownloadMark()
{
	gs_nextDownloadMarkTime = 0;
	__DownloadMark();
}
#endif

UINT CPythonNetworkStream::UploadSymbol(const char* c_szImageFileName)
{
	UINT uError=ERROR_UNKNOWN;
	CGuildMarkUploader& rkGuildMarkUploader=CGuildMarkUploader::Instance();
#ifdef ENABLE_GUILD_MARK_PASS
	if (!rkGuildMarkUploader.ConnectToSendSymbol(m_kMarkAuth.m_kNetAddr, m_kMarkAuth.m_dwHandle, m_kMarkAuth.m_dwRandomKey, m_dwGuildID, m_dwGuildMarkPass, c_szImageFileName, &uError))
#else
	if (!rkGuildMarkUploader.ConnectToSendSymbol(m_kMarkAuth.m_kNetAddr, m_kMarkAuth.m_dwHandle, m_kMarkAuth.m_dwRandomKey, m_dwGuildID, c_szImageFileName, &uError))
#endif
	{
		switch (uError)
		{
			case CGuildMarkUploader::ERROR_CONNECT:
				return ERROR_CONNECT_MARK_SERVER;
				break;
			case CGuildMarkUploader::ERROR_LOAD:
				return ERROR_LOAD_MARK;
				break;
			case CGuildMarkUploader::ERROR_WIDTH:
				return ERROR_MARK_WIDTH;
				break;
			case CGuildMarkUploader::ERROR_HEIGHT:
				return ERROR_MARK_HEIGHT;
				break;
			default:
				return ERROR_UNKNOWN;
		}
	}

	return ERROR_NONE;
}

void CPythonNetworkStream::__DownloadMark()
{
	// 3�� �ȿ��� �ٽ� �������� �ʴ´�.
	DWORD curTime = ELTimer_GetMSec();

	if (curTime < gs_nextDownloadMarkTime)
		return;

	gs_nextDownloadMarkTime = curTime + 60000 * 3; // 3��

	CGuildMarkDownloader& rkGuildMarkDownloader = CGuildMarkDownloader::Instance();
	rkGuildMarkDownloader.Connect(m_kMarkAuth.m_kNetAddr, m_kMarkAuth.m_dwHandle, m_kMarkAuth.m_dwRandomKey);
}

void CPythonNetworkStream::__DownloadSymbol(const std::vector<DWORD> & c_rkVec_dwGuildID)
{
	CGuildMarkDownloader& rkGuildMarkDownloader=CGuildMarkDownloader::Instance();
	rkGuildMarkDownloader.ConnectToRecvSymbol(m_kMarkAuth.m_kNetAddr, m_kMarkAuth.m_dwHandle, m_kMarkAuth.m_dwRandomKey, c_rkVec_dwGuildID);
}

void CPythonNetworkStream::SetPhaseWindow(UINT ePhaseWnd, PyObject* poPhaseWnd)
{
	if (ePhaseWnd>=PHASE_WINDOW_NUM)
		return;

	m_apoPhaseWnd[ePhaseWnd]=poPhaseWnd;

	if (ePhaseWnd == PHASE_WINDOW_LOAD && poPhaseWnd && m_bPendingMainCharacterLoad)
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("LOADING", "SetPhaseWindow LOAD retry LoadData pending mainVID=%u", m_dwMainActorVID);
#endif
		__NotifyMainCharacterLoadData(m_lPendingMainCharacterX, m_lPendingMainCharacterY);
	}
}

void CPythonNetworkStream::ResizeUI()
{
#ifdef ENABLE_UI_SCALE_DEBUG
	TraceError("[UIScale][Net] ResizeUI begin");
#endif
	// Origins: call BINARY_UpdateUI on every registered phase window
	for (int i = 0; i < PHASE_WINDOW_NUM; ++i)
	{
		PyObject* poPhase = m_apoPhaseWnd[i];
		if (!poPhase)
			continue;

		const int hasUpdate = PyObject_HasAttrString(poPhase, "BINARY_UpdateUI") ? 1 : 0;
#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale][Net] phaseWnd[%d]=%p has BINARY_UpdateUI=%d", i, poPhase, hasUpdate);
#endif
		if (!hasUpdate)
			continue;

		PyObject* poArgs = Py_BuildValue("()");
		PyCallClassMemberFunc(poPhase, "BINARY_UpdateUI", poArgs);
		if (PyErr_Occurred())
		{
			TraceError("ResizeUI: BINARY_UpdateUI raised on phase window %d", i);
			PyErr_Print();
		}
#ifdef ENABLE_UI_SCALE_DEBUG
		else
			TraceError("[UIScale][Net] BINARY_UpdateUI OK on phase %d", i);
#endif
	}
#ifdef ENABLE_UI_SCALE_DEBUG
	TraceError("[UIScale][Net] ResizeUI end");
#endif
}

void CPythonNetworkStream::ClearPhaseWindow(UINT ePhaseWnd, PyObject* poPhaseWnd)
{
	if (ePhaseWnd>=PHASE_WINDOW_NUM)
		return;

	if (poPhaseWnd != m_apoPhaseWnd[ePhaseWnd])
		return;

	m_apoPhaseWnd[ePhaseWnd]=0;
}

void CPythonNetworkStream::SetServerCommandParserWindow(PyObject* poWnd)
{
	m_poSerCommandParserWnd = poWnd;
}

bool CPythonNetworkStream::IsSelectedEmpire()
{
	if (m_dwEmpireID)
		return true;

	return false;
}

UINT CPythonNetworkStream::GetAccountCharacterSlotDatau(UINT iSlot, UINT eType)
{
	if (iSlot >= PLAYER_PER_ACCOUNT4)
		return 0;

	TSimplePlayerInformation&	rkSimplePlayerInfo=m_akSimplePlayerInfo[iSlot];

	switch (eType)
	{
		case ACCOUNT_CHARACTER_SLOT_ID:
			return rkSimplePlayerInfo.dwID;
		case ACCOUNT_CHARACTER_SLOT_RACE:
			return rkSimplePlayerInfo.byJob;
		case ACCOUNT_CHARACTER_SLOT_LEVEL:
			return rkSimplePlayerInfo.byLevel;
		case ACCOUNT_CHARACTER_SLOT_STR:
			return rkSimplePlayerInfo.byST;
		case ACCOUNT_CHARACTER_SLOT_DEX:
			return rkSimplePlayerInfo.byDX;
		case ACCOUNT_CHARACTER_SLOT_HTH:
			return rkSimplePlayerInfo.byHT;
		case ACCOUNT_CHARACTER_SLOT_INT:
			return rkSimplePlayerInfo.byIQ;
		case ACCOUNT_CHARACTER_SLOT_PLAYTIME:
			return rkSimplePlayerInfo.dwPlayMinutes;
		case ACCOUNT_CHARACTER_SLOT_FORM:
//			return rkSimplePlayerInfo.wParts[CRaceData::PART_MAIN];
			return rkSimplePlayerInfo.wMainPart;
		case ACCOUNT_CHARACTER_SLOT_PORT:
			return rkSimplePlayerInfo.wPort;
		case ACCOUNT_CHARACTER_SLOT_GUILD_ID:
			return m_adwGuildID[iSlot];
			break;
		case ACCOUNT_CHARACTER_SLOT_CHANGE_NAME_FLAG:
			return rkSimplePlayerInfo.bChangeName;
			break;
		case ACCOUNT_CHARACTER_SLOT_HAIR:
			return rkSimplePlayerInfo.wHairPart;
			break;
		case ACCOUNT_CHARACTER_SLOT_HAIR_BASE:
			return rkSimplePlayerInfo.wHairBasePart;
			break;
		#ifdef ENABLE_SASH_SYSTEM
		case ACCOUNT_CHARACTER_SLOT_SASH:
			return rkSimplePlayerInfo.wSashPart;
			break;
		#endif
#ifdef ENABLE_INTROSELECT_EQUIP
		case ACCOUNT_CHARACTER_SLOT_WEAPON:
			return rkSimplePlayerInfo.wWeaponPart;
			break;
		case ACCOUNT_CHARACTER_SLOT_AURA:
			return rkSimplePlayerInfo.wAuraPart;
			break;
#endif
#ifdef ENABLE_YOHARA_SYSTEM
		case ACCOUNT_CHARACTER_SLOT_CONQUEROR_LEVEL:
			return rkSimplePlayerInfo.byConquerorLevel;
		case ACCOUNT_CHARACTER_SLOT_SUNGMA_ST:
			return rkSimplePlayerInfo.bySungmaST;
		case ACCOUNT_CHARACTER_SLOT_SUNGMA_HP:
			return rkSimplePlayerInfo.bySungmaHP;
		case ACCOUNT_CHARACTER_SLOT_SUNGMA_MOVE:
			return rkSimplePlayerInfo.bySungmaMove;
		case ACCOUNT_CHARACTER_SLOT_SUNGMA_IMMUNE:
			return rkSimplePlayerInfo.bySungmaInmune;
#endif
#ifdef NEW_SELECT_CHARACTER
		case ACCOUNT_CHARACTER_SLOT_LAST_PLAYTIME:
			//return rkSimplePlayerInfo.dwLastPlayTime;
			return 0;
#endif
	}
	return 0;
}

const char* CPythonNetworkStream::GetAccountCharacterSlotDataz(UINT iSlot, UINT eType)
{
	static const char* sc_szEmpty="";

	if (iSlot >= PLAYER_PER_ACCOUNT4)
		return sc_szEmpty;

	TSimplePlayerInformation&	rkSimplePlayerInfo=m_akSimplePlayerInfo[iSlot];

	switch (eType)
	{
		case ACCOUNT_CHARACTER_SLOT_ADDR:
			{
				BYTE ip[4];

				const int LEN = 4;
				for (int i = 0; i < LEN; i++)
				{
					ip[i] = BYTE(rkSimplePlayerInfo.lAddr&0xff);
					rkSimplePlayerInfo.lAddr>>=8;
				}


				static char s_szAddr[256];
				sprintf(s_szAddr, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
				return s_szAddr;
			}
			break;
		case ACCOUNT_CHARACTER_SLOT_NAME:
			return rkSimplePlayerInfo.szName;
			break;
		case ACCOUNT_CHARACTER_SLOT_GUILD_NAME:
			return m_astrGuildName[iSlot].c_str();
			break;
	}
	return sc_szEmpty;
}

void CPythonNetworkStream::UpdateAccountCharacterSlotHair(UINT iHair)
{
}

	void CPythonNetworkStream::ConnectLoginServer(const char* c_szAddr, UINT uPort)
{
	m_wLoginConnectPort = (WORD)uPort;
	CNetworkStream::Connect(c_szAddr, uPort);
}

void CPythonNetworkStream::SetLoginConnectPort(UINT uPort)
{
	m_wLoginConnectPort = (WORD)uPort;
}

void CPythonNetworkStream::SetMarkServer(const char* c_szAddr, UINT uPort)
{
	m_kMarkAuth.m_kNetAddr.Set(c_szAddr, uPort);
}

void CPythonNetworkStream::ConnectGameServer(UINT iChrSlot)
{
	if (iChrSlot >= PLAYER_PER_ACCOUNT4)
		return;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG_BEGIN("ConnectGameServer DirectEnter");
	WARP_DBG("DIRECT", "slot=%u", iChrSlot);
#endif

	m_dwSelectedCharacterIndex = iChrSlot;

	__DirectEnterMode_Set(iChrSlot);

	TSimplePlayerInformation&	rkSimplePlayerInfo=m_akSimplePlayerInfo[iChrSlot];
	DWORD dwAddr = (DWORD)rkSimplePlayerInfo.lAddr;
	WORD wPort = rkSimplePlayerInfo.wPort;

	// Cross-core login: MapLocation port (e.g. CH1 core3) wins over select/login port (core1).
	// Keep login port when MapLocation matches it (same core) or has no entry.
	if (m_wLoginConnectPort != 0)
	{
		if (rkSimplePlayerInfo.wPort != 0 && rkSimplePlayerInfo.wPort != m_wLoginConnectPort)
			wPort = rkSimplePlayerInfo.wPort;
		else
			wPort = m_wLoginConnectPort;
	}
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("DIRECT", "connect addr=0x%08X port=%u (loginPort=%u simplePort=%u)", (DWORD)dwAddr, wPort, m_wLoginConnectPort, rkSimplePlayerInfo.wPort);
#endif
	m_wLoginConnectPort = wPort;
	m_dwWarpReconnectAddr = dwAddr;
	m_wWarpReconnectPort = wPort;
	m_bHasWarpReconnectTarget = TRUE;
	m_dwWarpReconnectAttempt = 0;
	CNetworkStream::Connect(dwAddr, wPort);
}

void CPythonNetworkStream::EnterGameFromSelect(UINT iChrSlot)
{
	if (iChrSlot >= PLAYER_PER_ACCOUNT4)
		return;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG_BEGIN("EnterGameFromSelect");
	ENTER_DBG("SELECT", "EnterGameFromSelect slot=%u phase=%s online=%d hasLoadWnd=%d",
		iChrSlot, m_strPhase.c_str(), IsOnline() ? 1 : 0, HasLoadingPhaseWindow() ? 1 : 0);
	WARP_DBG("SELECT", "EnterGameFromSelect slot=%u phase=%s hasLoadWnd=%d",
		iChrSlot, m_strPhase.c_str(), HasLoadingPhaseWindow() ? 1 : 0);
#endif

	m_dwSelectedCharacterIndex = iChrSlot;
	__DirectEnterMode_Set(iChrSlot, false);

	if (m_strPhase == "Loading" && !m_isStartGame)
	{
		ClearLoadingPhaseWindow();
		m_bPendingMainCharacterLoad = FALSE;
		m_dwMainActorVID = 0;
	}
	else if (m_strPhase == "Select" || m_strPhase == "Game")
	{
		m_dwMainActorVID = 0;
		m_isStartGame = FALSE;
		m_bPendingMainCharacterLoad = FALSE;
		ClearGamePhaseWindow();
	}

	// Create loading UI before PLAYER_SELECT so MAIN_CHARACTER cannot arrive
	// before PHASE_WINDOW_LOAD is registered (race on fast reconnect / 2nd re-select).
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("SELECT", "calling Python SetLoadingPhase(0)");
#endif
	if (m_poHandler)
		PyCallClassMemberFunc(m_poHandler, "SetLoadingPhase", Py_BuildValue("(i)", 0));

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("SELECT", "PromoteToLoadingPhaseProcess");
#endif
	PromoteToLoadingPhaseProcess();

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("SELECT", "SendSelectCharacterPacket slot=%u", iChrSlot);
#endif
	if (!SendSelectCharacterPacket((BYTE)iChrSlot))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("SELECT", "SendSelectCharacterPacket FAILED");
#endif
		Tracen("EnterGameFromSelect - SendSelectCharacterPacket failed");
		return;
	}
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG("SELECT", "PLAYER_SELECT sent OK - waiting MAIN_CHARACTER");
#endif
}

void CPythonNetworkStream::SetLoginInfo(const char* c_szID, const char* c_szPassword)
{
	m_stID=c_szID;
	m_stPassword=c_szPassword;
}

void CPythonNetworkStream::ClearLoginInfo( void )
{
	m_stPassword = "";
}

void CPythonNetworkStream::SetLoginKey(DWORD dwLoginKey)
{
	m_dwLoginKey = dwLoginKey;
}

#ifdef ENABLE_SEPARATE_AUTH_MASTER
void CPythonNetworkStream::SetSessionId(uint64_t qwSessionId)
{
	m_qwSessionId = qwSessionId;
}
#endif

#ifdef ENABLE_WARP_KEY
void CPythonNetworkStream::SetWarpKey(const uint8_t* key)
{
	if (key)
		memcpy(m_warp_key, key, sizeof(m_warp_key));
	else
		memset(m_warp_key, 0, sizeof(m_warp_key));
}

bool CPythonNetworkStream::HasWarpKey() const
{
	for (DWORD i = 0; i < WARP_KEY_MAX_LEN; ++i)
	{
		if (m_warp_key[i] != 0)
			return true;
	}
	return false;
}
#endif

#ifdef NEW_SELECT_CHARACTER
const char* CPythonNetworkStream::GetLoginID()
{
	return m_stID.c_str();
}
#endif

bool CPythonNetworkStream::CheckPacket(TPacketHeader * pRetHeader)
{
	*pRetHeader = 0;

	static CMainPacketHeaderMap s_packetHeaderMap;

	TPacketHeader header;

	if (!Peek(sizeof(TPacketHeader), &header))
		return false;

	if (0 == header)
	{
		if (!Recv(sizeof(TPacketHeader), &header))
			return false;

		while (Peek(sizeof(TPacketHeader), &header))
		{
			if (0 == header)
			{
				if (!Recv(sizeof(TPacketHeader), &header))
					return false;
			}
			else
			{
				break;
			}
		}

		if (0 == header)
			return false;
	}

	CNetworkPacketHeaderMap::TPacketType PacketType;

    if (!s_packetHeaderMap.Get(header, &PacketType))
    {
        TraceError("Unknown packet header: %d, last: %d %d", header, g_iLastPacket[0], g_iLastPacket[1]);

        std::stringstream ss;
        for (size_t i = 0; i < g_dLastPackets.size(); ++i)
        {
            ss << g_dLastPackets[i];
            if (i + 1 < g_dLastPackets.size())
            {
                ss << ", ";
            }
        }

        TraceError("%s", ss.str().c_str());

        // header:size pairs (newest first) so we can spot which packet size drifts
        std::stringstream ss2;
        ss2 << "HDR:SZ ";
        for (size_t i = 0; i < g_dLastPackets.size(); ++i)
        {
            int32_t sz = (i < g_dLastSizes.size()) ? g_dLastSizes[i] : -1;
            ss2 << g_dLastPackets[i] << ":" << sz;
            if (i + 1 < g_dLastPackets.size())
                ss2 << ", ";
        }
        TraceError("%s", ss2.str().c_str());

        // --- DIAGNOSTIC: dump raw recv buffer bytes around the desync point ---
        {
            int avail = GetRecvBufferSize();
            int dumpLen = avail < 256 ? avail : 256;
            if (dumpLen > 0)
            {
                std::vector<BYTE> raw(dumpLen);
                if (Peek(dumpLen, raw.data()))
                {
                    std::stringstream hexss;
                    hexss << "RAWBUF(" << avail << " avail, first " << dumpLen << "): ";
                    char tmp[8];
                    for (int i = 0; i < dumpLen; ++i)
                    {
                        sprintf(tmp, "%02X ", raw[i]);
                        hexss << tmp;
                    }
                    TraceError("%s", hexss.str().c_str());
                }
            }
        }
        // --- END DIAGNOSTIC ---

        ClearRecvBuffer();
        ClosePhase();
        return false;
    }

	unsigned int dbgPktSize = (unsigned int)PacketType.iPacketSize;

	// Code for dynamic size packet
#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	if (PacketType.iPacketType == DYNAMIC_SIZE_PACKET)
#else
	if (PacketType.isDynamicSizePacket)
#endif
	{
		TDynamicSizePacketHeader DynamicSizePacketHeader;

		if (!Peek(sizeof(TDynamicSizePacketHeader), &DynamicSizePacketHeader))
			return false;

		if (DynamicSizePacketHeader.size < sizeof(TDynamicSizePacketHeader) ||
			DynamicSizePacketHeader.size > PACKET_SIZE_MAX_GC_DYNAMIC)
		{
			TraceError("CPythonNetworkStream::CheckPacket - invalid dynamic packet size: header %d size: %d",
				DynamicSizePacketHeader.header,
				DynamicSizePacketHeader.size);
			ClearRecvBuffer();
			ClosePhase();
			return false;
		}

		if (!Peek(DynamicSizePacketHeader.size))
		{
			Tracef("CPythonNetworkStream::CheckPacket - Not enough dynamic packet size: header %d packet size: %d\n",
				DynamicSizePacketHeader.header,
				DynamicSizePacketHeader.size);
			return false;
		}
		dbgPktSize = DynamicSizePacketHeader.size;
	}
#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	else if (PacketType.iPacketType == LARGE_DYNAMIC_SIZE_PACKET) {
		TLargeDynamicSizePacketHeader largeDynamicSizePacketHeader;
		if (!Peek(sizeof(TLargeDynamicSizePacketHeader), &largeDynamicSizePacketHeader))
			return false;

		if (largeDynamicSizePacketHeader.size < sizeof(TLargeDynamicSizePacketHeader) ||
			largeDynamicSizePacketHeader.size > PACKET_SIZE_MAX_GC_DYNAMIC)
		{
			TraceError("CPythonNetworkStream::CheckPacket - invalid LARGE dynamic packet size: header %d size: %d",
				largeDynamicSizePacketHeader.header,
				largeDynamicSizePacketHeader.size);
			ClearRecvBuffer();
			ClosePhase();
			return false;
		}

		if (GetRecvBufferSize() < largeDynamicSizePacketHeader.size)
		{
			Tracef("CPythonNetworkStream::CheckPacket - Not enough LARGE dynamic packet size: header %d packet size: %d\n",
				largeDynamicSizePacketHeader.header,
				largeDynamicSizePacketHeader.size);
			return false;
		}
		dbgPktSize = largeDynamicSizePacketHeader.size;
	}
#endif
	else
	{
		if (!Peek(PacketType.iPacketSize))
		{
			//Tracef("Not enough packet size: header %d packet size: %d, recv buffer size: %d",
			//	header,
			//	PacketType.iPacketSize,
			//	GetRecvBufferSize());
			return false;
		}
	}

	if (!header)
		return false;

	*pRetHeader = header;

    g_dLastPackets.push_front(header);
    if (g_dLastPackets.size() > 40)
    {
        g_dLastPackets.resize(40);
    }
    g_dLastSizes.push_front((int32_t)dbgPktSize);
    if (g_dLastSizes.size() > 40)
    {
        g_dLastSizes.resize(40);
    }

	g_iLastPacket[0] = g_iLastPacket[1];
	g_iLastPacket[1] = header;
	//Tracenf("header %d size %d", header, PacketType.iPacketSize);
	//Tracenf("header %d size %d outputpos[%d] security %u", header, PacketType.iPacketSize, m_recvBufOutputPos, IsSecurityMode());
	return true;
}

bool CPythonNetworkStream::RecvErrorPacket(int header)
{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	LOAD_FLOW_PKT(m_strPhase.c_str(), header, "UNHANDLED_ERROR", "will skip or clear buffer");
#endif
	TraceError("Phase %s does not handle this header (header: %d, last: %d, %d)",
		m_strPhase.c_str(), header, g_iLastPacket[0], g_iLastPacket[1]);

#ifdef ENABLE_PINGTIME
	if (header == HEADER_GC_PING_RTT)
		return RecvPingRttPacket();
#endif

	if (header == HEADER_GC_PING)
		return RecvPingPacket();

	// Never wipe the whole TCP buffer during Loading/Select direct-enter: login bursts
	// can contain MAIN_CHARACTER and inventory packets after an optional/unhandled header.
	if (m_strPhase == "Loading" || m_strPhase == "Select")
	{
		const bool bMaySkip = (m_strPhase == "Loading") || __DirectEnterMode_IsSet();
		if (bMaySkip)
		{
			if (SkipLoadingPacket(header))
			{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
				WARP_DBG("PKT", "RecvErrorPacket skip OK header=%u phase=%s",
					header, m_strPhase.c_str());
#endif
				return true;
			}
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("PKT", "RecvErrorPacket skip failed header=%u phase=%s (no clear)",
				header, m_strPhase.c_str());
#endif
			return true;
		}
	}

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("PKT", "RecvErrorPacket CLEAR_RECV_BUFFER phase=%s header=%u", m_strPhase.c_str(), header);
#endif
	ClearRecvBuffer();
	return false;
}

bool CPythonNetworkStream::RecvPhasePacket()
{
	TPacketGCPhase packet_phase;

	if (!Recv(sizeof(TPacketGCPhase), &packet_phase))
		return false;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("NET-PHASE", "Recv PHASE %s (%u) current=%s directEnter=%d isWarp=%d hasLoadWnd=%d mainVID=%u deferredLeave=%d",
		CWarpChannelDebug::PhaseName(packet_phase.phase), packet_phase.phase, m_strPhase.c_str(),
		__DirectEnterMode_IsSet() ? 1 : 0, __DirectEnterMode_IsWarp() ? 1 : 0,
		HasLoadingPhaseWindow() ? 1 : 0, m_dwMainActorVID, m_bDeferredLeaveGamePhase ? 1 : 0);
#endif

	switch (packet_phase.phase)
	{
		case PHASE_CLOSE:				// ����� ���� (�Ǵ� ���� �� ����)
			ClosePhase();
			break;

		case PHASE_HANDSHAKE:			// �Ǽ�..;;
			SetHandShakePhase();
			break;

		case PHASE_LOGIN:				// �α��� ��
			SetLoginPhase();
			break;

		case PHASE_SELECT:				// ĳ���� ���� ȭ��
			SetSelectPhase();
#if defined(ENABLE_DISCORD_RPC)
			Discord_Update(false);
#endif

			BuildProcessCRC();

			// MARK_BUG_FIX
			__DownloadMark();
			// END_OF_MARK_BUG_FIX
			break;

		case PHASE_LOADING:				// ���� �� �ε� ȭ��
			SetLoadingPhase();
			if (m_poHandler && !HasLoadingPhaseWindow())
			{
				PyCallClassMemberFunc(m_poHandler, "SetLoadingPhase",
					Py_BuildValue("(i)", __DirectEnterMode_IsWarp() ? 1 : 0));
			}
			break;

		case PHASE_GAME:				// ���� ȭ��
			SetGamePhase();
#if defined(ENABLE_DISCORD_RPC)
			Discord_Update(true);
#endif

			break;

		case PHASE_DEAD:				// 죽었을 때.. (마을 안에 있는 동안 죽음..)
#ifdef ENABLE_CHANNEL_WARP_DEBUG
			WARP_DBG("NET-PHASE", "!!! PHASE_DEAD received current=%s directEnter=%d isWarp=%d coverActive - client does NOT switch phase here",
				m_strPhase.c_str(), __DirectEnterMode_IsSet() ? 1 : 0, __DirectEnterMode_IsWarp() ? 1 : 0);
#endif
			break;
	}

	return true;
}

bool CPythonNetworkStream::RecvPingPacket()
{
	Tracef("recv ping packet. (securitymode %u)\n", IsSecurityMode());

	TPacketGCPing kPacketPing;

	if (!Recv(sizeof(TPacketGCPing), &kPacketPing))
		return false;

	m_dwLastGamePingTime = ELTimer_GetMSec();

#ifdef ENABLE_PINGTIME
	if (kPacketPing.dwSendTime > 0)
	{
		const DWORD dwServerNow = ELTimer_GetServerMSec();
		if (dwServerNow >= kPacketPing.dwSendTime)
		{
			const DWORD dwOneWay = dwServerNow - kPacketPing.dwSendTime;
			if (dwOneWay > 0 && dwOneWay < 5000)
				CPythonApplication::Instance().SetGameSocketPing(dwOneWay * 2);
		}
	}
#endif

	TPacketCGPong kPacketPong;
	kPacketPong.bHeader = HEADER_CG_PONG;

	if (!Send(sizeof(TPacketCGPong), &kPacketPong))
		return false;

#ifdef ENABLE_TARGET_PING
	{
		const DWORD dwPing = CPythonApplication::Instance().GetPingTime();
		if (dwPing > 0)
			SendReportPingPacket(dwPing);
	}
#endif

	if (IsSecurityMode())
		return SendSequence();
	else
		return true;
}

#ifdef ENABLE_PINGTIME
bool CPythonNetworkStream::RecvPingRttPacket()
{
	TPacketGCPingRtt kPacketPingRtt;

	if (!Recv(sizeof(TPacketGCPingRtt), &kPacketPingRtt))
		return false;

	CPythonApplication::Instance().SetGameSocketPing(kPacketPingRtt.dwPing);
	return true;
}
#endif

bool CPythonNetworkStream::RecvDefaultPacket(int header)
{
	if (!header)
		return true;

	TraceError("Unprocessed packet header %d, state %s\n", header, m_strPhase.c_str());
	ClearRecvBuffer();
	return true;
}

bool CPythonNetworkStream::ProcessChat()
{
    if (m_ChatQueue.empty())
    {
        return false;
    }

    TRecvChat chat = m_ChatQueue.front();
    m_ChatQueue.pop();

    if (chat.vid == 0)
    {
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
        if (chat.type == CHAT_TYPE_SHOUT)
        {
            char* p = strchr(chat.buf, ':');
            if (p)
            {
                if (m_isEnableChatInsultFilter)
                {
                    __FilterInsult(p, strlen(p));
                }
            }

            CPythonChat::Instance().AppendChat(chat.type, chat.buf);
        }
        else if (CHAT_TYPE_MISSION == chat.type)
        {
            PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_SetMissionMessage", Py_BuildValue("(s)", chat.buf));
        }
        else
        {
            PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "GetLocaleString", Py_BuildValue("(is)", chat.type, chat.buf));
        }
#else
        switch (chat.type)
        {
            case CHAT_TYPE_NOTICE:
            {
                PyCallClassMemberFunc_PrintErr(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_SetTipMessage", Py_BuildValue("(s)", chat.buf));
                break;
            }
            case CHAT_TYPE_BIG_NOTICE:
            {
                PyCallClassMemberFunc_PrintErr(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_SetBigMessage", Py_BuildValue("(s)", chat.buf));
                break;
            }
            case CHAT_TYPE_SHOUT:
            {
                char* p = strchr(chat.buf, ':');
                if (p)
                {
                    if (m_isEnableChatInsultFilter)
                    {
                        __FilterInsult(p, strlen(p));
                    }
                }
                break;
            }
            default:
            {
                break;
            }
        }

        CPythonChat::Instance().AppendChat(chat.type, chat.buf);
#endif
    }
    else
    {
        auto instChatter = CPythonCharacterManager::Instance().GetInstancePtr(chat.vid);
        if (!instChatter)
        {
            return true;
        }

        char line[1024 + 1];

        switch (chat.type)
        {
            case CHAT_TYPE_TALKING:
            case CHAT_TYPE_PARTY:
            case CHAT_TYPE_GUILD:
            case CHAT_TYPE_SHOUT:
            case CHAT_TYPE_WHISPER:
            {
                char* p = strchr(chat.buf, ':');
                if (p)
                {
                    p += 2;
                }
                else
                {
                    p = chat.buf;
                }

                DWORD dwEmoticon;
#ifdef ENABLE_MESSENGER_BLOCK
				if (CPythonMessenger::Instance().IsBlockFriendByName(instChatter->GetNameString()))
					return true;
#endif
                if (ParseEmoticon(p, &dwEmoticon))
                {
                    instChatter->SetEmoticon(dwEmoticon);
                    return true;
                }
                else
                {
/* usefull
                    if (gs_bEmpireLanuageEnable)
                    {
                        CInstanceBase* pkInstMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
                        if (pkInstMain)
                        {
                            if (!pkInstMain->IsSameEmpire(*instChatter))
                            {
                                __ConvertEmpireText(instChatter->GetEmpireID(), p);
                            }
                        }
                    }
*/

                    if (m_isEnableChatInsultFilter)
                    {
                        if (!instChatter->IsNPC() && !instChatter->IsEnemy())
                        {
                            __FilterInsult(p, strlen(p));
                        }
                    }

                    _snprintf(line, sizeof(line), "%s", p);
                }
                break;
            }
            case CHAT_TYPE_COMMAND:
            case CHAT_TYPE_INFO:
            case CHAT_TYPE_NOTICE:
            case CHAT_TYPE_BIG_NOTICE:
            case CHAT_TYPE_MISSION:
#ifdef ENABLE_DICE_SYSTEM
            case CHAT_TYPE_DICE_INFO:
#endif
            case CHAT_TYPE_MAX_NUM:
            default:
            {
                _snprintf(line, sizeof(line), "%s", chat.buf);
                break;
            }
        }

        if (CHAT_TYPE_SHOUT != chat.type)
        {
            CPythonTextTail::Instance().RegisterChatTail(chat.vid, line);
        }

        if (instChatter->IsPC())
        {
#ifdef ENABLE_MESSENGER_BLOCK
			if (CPythonMessenger::Instance().IsBlockFriendByName(instChatter->GetNameString()))
				return true;
#endif

            CPythonChat::Instance().AppendChat(chat.type, chat.buf);
        }
    }

    return true;
}

bool CPythonNetworkStream::HasLoadingPhaseWindow() const
{
	return m_apoPhaseWnd[PHASE_WINDOW_LOAD] != nullptr;
}

bool CPythonNetworkStream::HasGamePhaseWindow() const
{
	return m_apoPhaseWnd[PHASE_WINDOW_GAME] != nullptr;
}

void CPythonNetworkStream::ClearLoadingPhaseWindow()
{
	m_apoPhaseWnd[PHASE_WINDOW_LOAD] = nullptr;
}

void CPythonNetworkStream::ClearGamePhaseWindow()
{
	m_apoPhaseWnd[PHASE_WINDOW_GAME] = nullptr;
}

void CPythonNetworkStream::__LeaveLoadingPhase()
{
	__LoadingRestoreCursor();
	ClearLoadingPhaseWindow();
}

// v68: Loading screen (cover shown) may spend a larger budget so first view does not
// open GR2 models mid-gameplay. 0 = use ENTITY_RACE_PRELOAD_BUDGET_MS.
static DWORD s_dwEntityPreloadBudgetOverrideMs = 0;

bool CPythonNetworkStream::OnProcess()
{
	ProcessWarpReconnectSchedule();

	if (m_bAwaitingMapPreloadBeforeStartGame)
	{
		// Loading: yield the frame after each step so UI pumps.
		// In-game local warp: do one step then fall through to actor/net Update.
		const bool bInGameWarp = (HasGamePhaseWindow() != false);
		bool bYieldFrame = false;
		static BYTE s_objFrames = 0;
		static BYTE s_entFrames = 0;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("LOADING", "Map preload step=%u global=(%ld,%ld) inGame=%d",
			m_bMapPreloadStep, m_lMapPreloadGlobalX, m_lMapPreloadGlobalY, bInGameWarp ? 1 : 0);
#endif
		// Multi-frame preload — never block 2s+ without pumping (Not Responding).
		if (m_bMapPreloadStep == 0)
		{
			s_objFrames = 0;
			s_entFrames = 0;
			const DWORD tPre = GetTickCount();
            FrameRenderTrace::Mark("net.preload.environment.begin");
			__PreloadMapEnvironment(m_lMapPreloadGlobalX, m_lMapPreloadGlobalY);
            FrameRenderTrace::Mark("net.preload.environment.end");
			STARTUP_LOG("PreloadMapEnvironment (+%ums)", GetTickCount() - tPre);
			m_bMapPreloadStep = 1;
			bYieldFrame = true;
		}
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		else if (m_bMapPreloadStep == 1)
		{
			CPythonBackground& rkBgMgr = CPythonBackground::Instance();
			if (rkBgMgr.IsMapReady())
			{
				long lLocalX = m_lMapPreloadGlobalX;
				long lLocalY = m_lMapPreloadGlobalY;
				__GlobalPositionToLocalPosition(lLocalX, lLocalY);
				const DWORD tObj = GetTickCount();
				// Soft per-frame budget — long PreloadAllObjects stalls Present → mouse hitch.
				const DWORD budget = bInGameWarp ? 8 : 10;
				const BYTE objCap = bInGameWarp ? 2 : 4;
				FrameRenderTrace::Mark("net.preload.objects.begin");
                const bool done = rkBgMgr.PreloadAllObjectsStep(float(lLocalX), float(lLocalY), budget);
                FrameRenderTrace::Mark("net.preload.objects.end");
				++s_objFrames;
				STARTUP_LOG("PreloadAllObjects step (+%ums) done=%d frames=%u",
					GetTickCount() - tObj, done ? 1 : 0, (unsigned)s_objFrames);
				if (done || s_objFrames >= objCap)
				{
					if (!done)
						STARTUP_LOG_METRICS("PreloadAllObjects CAP frames=%u — stream rest in Game",
							(unsigned)s_objFrames);
					else
						STARTUP_LOG_METRICS("PreloadAllObjects DONE — multi-frame");
					m_bMapPreloadStep = 2;
					s_objFrames = 0;
				}
			}
			else
			{
				m_bMapPreloadStep = 2;
				s_objFrames = 0;
			}
			bYieldFrame = true;
		}
#else
		else if (m_bMapPreloadStep == 1)
		{
			m_bMapPreloadStep = 2;
			bYieldFrame = true;
		}
#endif
		else if (m_bMapPreloadStep == 2)
		{
			// Main race already EnsureRace'd; do not block StartGame on all 8 PC races.
			CPythonPlayerSettingsModule::BeginPreloadGameData();
			CPythonPlayerSettingsModule::ProcessPreloadGameData(1);
			STARTUP_LOG("Loading: race step early-exit (IsGameDataLoaded=%d) — rest after first view",
				CPythonPlayerSettingsModule::IsGameDataLoaded() ? 1 : 0);
			m_bMapPreloadStep = 3;
			bYieldFrame = true;
		}
#if defined(ENABLE_ENTITY_PRELOADING) || defined(ENABLE_ENTITY_LOADING)
		else if (m_bMapPreloadStep == 3)
		{
			const DWORD tEnt = GetTickCount();
			if (bInGameWarp)
			{
				ProcessDeferredEntityPreload(2);
			}
			else
			{
				// v68: cover is up — drain the mob/NPC model queue with a real budget
				// (was 3 entries x 4 frames => 100+ models opened during first view).
                // 120 ms per frame caused visible mouse and UI hitching.
                // A soft budget cannot preempt one slow GR2 decode.
                s_dwEntityPreloadBudgetOverrideMs = 8;
                FrameRenderTrace::Mark("net.preload.entityBatch.begin");
				ProcessDeferredEntityPreload(static_cast<DWORD>(-1));
                FrameRenderTrace::Mark("net.preload.entityBatch.end");
				s_dwEntityPreloadBudgetOverrideMs = 0;
			}
			++s_entFrames;
			STARTUP_LOG("EntityPreload step (+%ums) left=%u frames=%u",
				GetTickCount() - tEnt, (unsigned)m_deferredPreloadRaces.size(), (unsigned)s_entFrames);
            // Limit time spent in loading via small work slices, not 120 ms frames.
                // Many small loading frames instead of 12 long (120 ms) stalls.
                // The remaining queue is still drained before the first view
                // when possible; the existing fallback handles extreme content.
                const BYTE entCap = bInGameWarp ? 2 : 120;
			if (m_deferredPreloadRaces.empty() || s_entFrames >= entCap)
			{
				if (!m_deferredPreloadRaces.empty())
					STARTUP_LOG_METRICS("EntityPreload CAP left=%u — continue in Game",
						(unsigned)m_deferredPreloadRaces.size());
				m_bMapPreloadStep = 4;
				s_entFrames = 0;
			}
			bYieldFrame = true;
		}
#else
		else if (m_bMapPreloadStep == 3)
		{
			m_bMapPreloadStep = 4;
			bYieldFrame = true;
		}
#endif
		if (m_bMapPreloadStep >= 4)
		{
			m_bAwaitingMapPreloadBeforeStartGame = FALSE;
			m_bMapPreloadStep = 0;
            if (!m_isStartGame && !HasGamePhaseWindow())
            {
                FrameRenderTrace::Mark("net.startGame.begin");
                StartGame();
                FrameRenderTrace::Mark("net.startGame.end");
            }
			bYieldFrame = false;
		}

		if (bYieldFrame && !bInGameWarp)
			return true;
	}

	if (m_isStartGame)
	{
		m_isStartGame = FALSE;

#ifdef ENABLE_CHANNEL_WARP_DEBUG
		WARP_DBG("NET", "OnProcess m_isStartGame -> Python SetGamePhase hasGameWnd=%d", HasGamePhaseWindow() ? 1 : 0);
#endif
		if (!HasGamePhaseWindow() && m_poHandler)
		{
			const DWORD tPy = GetTickCount();
            FrameRenderTrace::Mark("net.python.gamePhase.begin");
			PyCallClassMemberFunc(m_poHandler, "SetGamePhase", Py_BuildValue("()"));
            FrameRenderTrace::Mark("net.python.gamePhase.end");
			STARTUP_LOG("Python SetGamePhase (+%ums)", GetTickCount() - tPy);

			CPythonApplication::Instance().SkipRenderBuffering(2000);
			CPythonApplication::Instance().ResetFrameSchedule();
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
			CPythonApplication::Instance().ResetOriginsFpsClocks();
#endif
#ifdef ENABLE_FIX_MOBS_LAG
			CPythonApplication::Instance().ArmFirstViewGrace(1000);
#endif
		}
		else if (HasGamePhaseWindow() && m_apoPhaseWnd[PHASE_WINDOW_GAME])
		{
			__RefreshStatus();
			m_nFirstViewUiStaggerStep = -8;
#ifdef ENABLE_FIX_MOBS_LAG
			CPythonApplication::Instance().ArmFirstViewGrace(1000);
#endif
		}
	}

	m_rokNetActorMgr->Update();

	// Remaining PC race loads after first-view (main race already EnsureRace'd at enter).

	if ((m_strPhase == "Game" || m_strPhase == "Loading") && !CPythonPlayerSettingsModule::IsGameDataLoaded())
	{
		bool bAllow = (m_strPhase == "Loading");
#ifdef ENABLE_FIX_MOBS_LAG
		if (m_strPhase == "Game" && !CPythonApplication::Instance().IsInMapTransitionGracePeriod()
			&& StartupClientLog_FirstViewLeft() == 0)
			bAllow = true;
#else
		if (m_strPhase == "Game" && StartupClientLog_FirstViewLeft() == 0)
			bAllow = true;
#endif
		if (bAllow)
			CPythonPlayerSettingsModule::ProcessPreloadGameData(1);
	}

#if defined(ENABLE_ENTITY_PRELOADING) || defined(ENABLE_ENTITY_LOADING)
	{
		// Spread race model loads — never dump many GR2s into one explore frame.
		DWORD racePreloadBudget = 0;
#ifdef ENABLE_FIX_MOBS_LAG
		if (CPythonApplication::Instance().IsInMapTransitionGracePeriod() && m_strPhase != "Loading")
		{
			// Was 0 → mobs/objects hitch on first sight after grace. Drain gently instead.
			racePreloadBudget = 1;
		}
		else
#endif
		if (m_strPhase == "Loading")
		{
			// Keep tiny — GR2 open stalls Present + cursor on loading screen.
			racePreloadBudget = 1;
		}
		else if (m_strPhase == "Game")
		{
#ifndef ENTITY_RACE_PRELOAD_GAME
#define ENTITY_RACE_PRELOAD_GAME 2
#endif
#ifndef ENTITY_RACE_PRELOAD_GAME_GRACE
#define ENTITY_RACE_PRELOAD_GAME_GRACE 1
#endif
			if (
#ifdef ENABLE_FIX_MOBS_LAG
				CPythonApplication::Instance().IsInMapTransitionGracePeriod() ||
#endif
				StartupClientLog_FirstViewLeft() > 0)
				racePreloadBudget = ENTITY_RACE_PRELOAD_GAME_GRACE;
			else
				racePreloadBudget = ENTITY_RACE_PRELOAD_GAME;
		}
		else if (m_strPhase == "Select" || m_strPhase == "Login")
		{
			racePreloadBudget = 0;
		}
		else
		{
			racePreloadBudget = 2;
		}

		if (racePreloadBudget > 0)
			ProcessDeferredEntityPreload(racePreloadBudget);
	}
#endif

	if (m_phaseProcessFunc.IsEmpty())
		return true;

    while (ProcessChat());

	//TPacketHeader header;
	//while(CheckPacket(&header))
	{
		m_phaseProcessFunc.Run();
	}

	return true;
}


// Set
void CPythonNetworkStream::SetOffLinePhase()
{
	if ("OffLine" != m_strPhase)
		m_phaseLeaveFunc.Run();

	m_strPhase = "OffLine";

	Tracen("");
	Tracen("## Network - OffLine Phase ##");
	Tracen("");

#if defined(ENABLE_DISCORD_RPC)
	Discord_Update(false);
#endif
	
	m_dwChangingPhaseTime = ELTimer_GetMSec();
	m_phaseProcessFunc.Set(this, &CPythonNetworkStream::OffLinePhase);
	m_phaseLeaveFunc.Set(this, &CPythonNetworkStream::__LeaveOfflinePhase);

	SetGameOffline();

	m_dwSelectedCharacterIndex = 0;

	__DirectEnterMode_Initialize();
	__BettingGuildWar_Initialize();
}


void CPythonNetworkStream::ClosePhase()
{
	PyCallClassMemberFunc(m_poHandler, "SetLoginPhase", Py_BuildValue("()"));
}

void CPythonNetworkStream::ForgetNetActor(DWORD dwVID)
{
	if (m_rokNetActorMgr.IsNull())
		return;
	m_rokNetActorMgr->RemoveActor(dwVID);
}

// Game Online
void CPythonNetworkStream::SetGameOnline()
{
	m_isGameOnline = TRUE;
}

void CPythonNetworkStream::SetGameOffline()
{
	m_isGameOnline = FALSE;
}

BOOL CPythonNetworkStream::IsGameOnline()
{
	return m_isGameOnline;
}

// Handler
void CPythonNetworkStream::SetHandler(PyObject* poHandler)
{
	m_poHandler = poHandler;
}

// ETC
DWORD CPythonNetworkStream::GetMainActorVID()
{
	return m_dwMainActorVID;
}

DWORD CPythonNetworkStream::GetMainActorRace()
{
	return m_dwMainActorRace;
}

DWORD CPythonNetworkStream::GetMainActorEmpire()
{
	return m_dwMainActorEmpire;
}

DWORD CPythonNetworkStream::GetMainActorSkillGroup()
{
	return m_dwMainActorSkillGroup;
}

void CPythonNetworkStream::SetEmpireID(DWORD dwEmpireID)
{
	m_dwEmpireID = dwEmpireID;
}

DWORD CPythonNetworkStream::GetEmpireID()
{
	return m_dwEmpireID;
}

void CPythonNetworkStream::__ClearSelectCharacterData()
{
	NANOBEGIN
	memset(&m_akSimplePlayerInfo, 0, sizeof(m_akSimplePlayerInfo));

	for (int i = 0; i < PLAYER_PER_ACCOUNT4; ++i)
	{
		m_adwGuildID[i] = 0;
		m_astrGuildName[i] = "";
	}
	NANOEND
}

void CPythonNetworkStream::__DirectEnterMode_Initialize()
{
    m_kDirectEnterMode.m_isSet = false;
    m_kDirectEnterMode.m_isWarp = false;
    m_kDirectEnterMode.m_dwChrSlotIndex = 0;
	m_bDeferredLeaveGamePhase = FALSE;
}

void CPythonNetworkStream::MarkDensePackTeardown(DWORD dwHoldMs)
{
	const DWORD now = ELTimer_GetMSec();
	const DWORD until = now + (dwHoldMs ? dwHoldMs : 750);
	if (until > m_dwDensePackTeardownUntilMs)
		m_dwDensePackTeardownUntilMs = until;
}

bool CPythonNetworkStream::IsDensePackTeardownActive() const
{
	// Actors mid-wipe, or socket down waiting to reconnect.
	// Do NOT hold for the whole DirectEnter warp / HasWarpReconnectTarget —
	// that blocked VS_INST for the entire Loading CharacterAdd on return-to-dense.
	if (m_bDeferredLeaveGamePhase)
		return true;
	if (m_bWarpReconnectScheduled)
		return true;
	return ELTimer_GetMSec() < m_dwDensePackTeardownUntilMs;
}

void CPythonNetworkStream::__DirectEnterMode_Set(UINT uChrSlotIndex, bool bIsWarp/* = false*/)
{
    m_kDirectEnterMode.m_isSet = true;
    m_kDirectEnterMode.m_isWarp = bIsWarp;
    m_kDirectEnterMode.m_dwChrSlotIndex = uChrSlotIndex;
}

bool CPythonNetworkStream::__DirectEnterMode_IsWarp()
{
    return m_kDirectEnterMode.m_isWarp;
}

bool CPythonNetworkStream::__DirectEnterMode_IsSet()
{
	return m_kDirectEnterMode.m_isSet;
}

void CPythonNetworkStream::SetDirectEnterMode(UINT uChrSlotIndex, bool bIsWarp)
{
	__DirectEnterMode_Set(uChrSlotIndex, bIsWarp);
}

void CPythonNetworkStream::__InitializeMarkAuth()
{
	m_kMarkAuth.m_dwHandle=0;
	m_kMarkAuth.m_dwRandomKey=0;
}

void CPythonNetworkStream::__BettingGuildWar_Initialize()
{
	m_kBettingGuildWar.m_dwBettingMoney=0;
	m_kBettingGuildWar.m_dwObserverCount=0;
}

void CPythonNetworkStream::__BettingGuildWar_SetObserverCount(UINT uObserverCount)
{
	m_kBettingGuildWar.m_dwObserverCount=uObserverCount;
}

void CPythonNetworkStream::__BettingGuildWar_SetBettingMoney(UINT uBettingMoney)
{
	m_kBettingGuildWar.m_dwBettingMoney=uBettingMoney;
}

DWORD CPythonNetworkStream::EXPORT_GetBettingGuildWarValue(const char* c_szValueName)
{
	if (stricmp(c_szValueName, "OBSERVER_COUNT") == 0)
		return m_kBettingGuildWar.m_dwObserverCount;

	if (stricmp(c_szValueName, "BETTING_MONEY") == 0)
		return m_kBettingGuildWar.m_dwBettingMoney;

	return 0;
}

void CPythonNetworkStream::__ServerTimeSync_Initialize()
{
	m_kServerTimeSync.m_dwChangeClientTime=0;
	m_kServerTimeSync.m_dwChangeServerTime=0;
}

void CPythonNetworkStream::SetWaitFlag()
{
	m_isWaitLoginKey = TRUE;
}

void CPythonNetworkStream::SendEmoticon(UINT eEmoticon)
{
	if(eEmoticon < m_EmoticonStringVector.size())
		SendChatPacket(m_EmoticonStringVector[eEmoticon].c_str());
	else
		assert(false && "SendEmoticon Error");
}

CPythonNetworkStream::CPythonNetworkStream()
{
	StartupClientLog_Write("CPythonNetworkStream ctor");
	m_rokNetActorMgr=new CNetworkActorManager;

	memset(m_akSimplePlayerInfo, 0, sizeof(m_akSimplePlayerInfo));

	m_phaseProcessFunc.Clear();

	m_dwEmpireID = 0;
	m_dwGuildID = 0;
#ifdef ENABLE_GUILD_MARK_PASS
	m_dwGuildMarkPass = 0;
#endif

	m_dwMainActorVID = 0;
	m_dwMainActorRace = 0;
	m_dwMainActorEmpire = 0;
	m_dwMainActorSkillGroup = 0;
	m_poHandler = NULL;

	m_dwLastGamePingTime = 0;

	m_dwLoginKey = 0;
#ifdef ENABLE_SEPARATE_AUTH_MASTER
	m_qwSessionId = 0;
#endif
	m_isWaitLoginKey = FALSE;
#ifdef ENABLE_WARP_KEY
	memset(m_warp_key, 0, sizeof(m_warp_key));
#endif
	m_isStartGame = FALSE;
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	m_bVisualLanguage = 0;
	m_bHasVisualLanguage = FALSE;
#endif
	m_bPendingMainCharacterLoad = FALSE;
	m_nFirstViewUiStaggerStep = 0;
	m_lPendingMainCharacterX = 0;
	m_lPendingMainCharacterY = 0;
	m_bAwaitingMapPreloadBeforeStartGame = FALSE;
	m_bMapPreloadStep = 0;
	m_lMapPreloadGlobalX = 0;
	m_lMapPreloadGlobalY = 0;
	m_isEnableChatInsultFilter = FALSE;
	m_bComboSkillFlag = FALSE;
	m_bDeferredLeaveGamePhase = FALSE;
	m_dwDensePackTeardownUntilMs = 0;
	m_bHandShakeAwaitingReply = FALSE;
	m_dwHandShakeEchoTime = 0;
	m_dwHandShakeRetryCount = 0;
	m_bHasWarpReconnectTarget = FALSE;
	m_dwWarpReconnectAddr = 0;
	m_wWarpReconnectPort = 0;
	m_wLoginConnectPort = 0;
	m_dwWarpReconnectAttempt = 0;
	m_bWarpReconnectScheduled = FALSE;
	m_dwWarpReconnectAt = 0;
	m_strPhase = "OffLine";

	__InitializeGamePhase();
	__InitializeMarkAuth();

	__DirectEnterMode_Initialize();
	__BettingGuildWar_Initialize();

	std::fill(m_apoPhaseWnd, m_apoPhaseWnd+PHASE_WINDOW_NUM, (PyObject*)NULL);
	m_poSerCommandParserWnd = NULL;

	SetOffLinePhase();
}

#if defined(ENABLE_ENTITY_PRELOADING) || defined(ENABLE_ENTITY_LOADING)
void CPythonNetworkStream::QueueEntityRacePreload(DWORD dwRaceVnum)
{
	if (dwRaceVnum == 0)
		return;

	static const size_t MAX_DEFERRED_PRELOADS = 512;
	if (m_deferredPreloadRaces.size() >= MAX_DEFERRED_PRELOADS)
		return;

	if (!m_preloadedRaceSet.insert(dwRaceVnum).second)
		return;

	m_deferredPreloadRaces.push_back(dwRaceVnum);
}

void CPythonNetworkStream::ClearEntityPreloadQueue()
{
	m_preloadedRaceSet.clear();
	m_deferredPreloadRaces.clear();
}

void CPythonNetworkStream::ProcessDeferredEntityPreload(DWORD dwMaxCount)
{
	if (dwMaxCount == 0 || m_deferredPreloadRaces.empty())
		return;

    FrameRenderTrace::Mark("net.preload.raceWork.begin");
	DWORD processed = 0;
	const DWORD t0 = ELTimer_GetMSec();
	// Flat soft budget — never jump to 40ms (that alone made High walk stutter).
#ifndef ENTITY_RACE_PRELOAD_BUDGET_MS
#define ENTITY_RACE_PRELOAD_BUDGET_MS 3
#endif
	const DWORD dwBudgetMs = s_dwEntityPreloadBudgetOverrideMs ? s_dwEntityPreloadBudgetOverrideMs : ENTITY_RACE_PRELOAD_BUDGET_MS;
#ifdef ENABLE_ENTITY_PRELOADING
	CRaceManager& rkRaceMgr = CRaceManager::Instance();
#endif

	while (!m_deferredPreloadRaces.empty() && processed < dwMaxCount)
	{
		if ((ELTimer_GetMSec() - t0) >= dwBudgetMs)
			break;

		const DWORD dwRaceVnum = m_deferredPreloadRaces.front();
		m_deferredPreloadRaces.pop_front();

#ifdef ENABLE_ENTITY_PRELOADING
		if (!rkRaceMgr.IsRaceRegistered(dwRaceVnum))
			continue;

		CRaceData* pRaceData = nullptr;
		if (rkRaceMgr.GetRaceDataPointer(dwRaceVnum, &pRaceData, false) && pRaceData)
		{
			pRaceData->GetBaseModelThing();
			pRaceData->GetLODModelThing();
		}
#endif
		++processed;

        // Do not re-enter Win32 message processing from the resource loader.
        // CPythonApplication::Loop() pumps messages between loading frames;
        // the old nested pump could consume WM_QUIT and dispatch reentrant UI code.

	}
    FrameRenderTrace::Mark("net.preload.raceWork.end");
}

void CPythonNetworkStream::FlushEntityPreloadQueue()
{
	ProcessDeferredEntityPreload(static_cast<DWORD>(-1));
}

bool CPythonNetworkStream::SkipLoadingPacket(TPacketHeader header)
{
	static CMainPacketHeaderMap s_packetHeaderMap;
	CNetworkPacketHeaderMap::TPacketType packetType;

	if (!s_packetHeaderMap.Get(header, &packetType))
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		LOAD_FLOW_PKT(m_strPhase.c_str(), header, "SKIP_FAIL", "unknown header in map");
#endif
		return false;
	}

#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	if (packetType.iPacketType == DYNAMIC_SIZE_PACKET)
#else
	if (packetType.isDynamicSizePacket)
#endif
	{
		TDynamicSizePacketHeader dynamicHeader{};
		if (!Recv(sizeof(dynamicHeader), &dynamicHeader))
			return false;

		const size_t payloadSize = dynamicHeader.size >= sizeof(dynamicHeader)
			? dynamicHeader.size - sizeof(dynamicHeader) : 0;

		if (payloadSize == 0)
			return true;

		std::vector<BYTE> buffer(payloadSize);
		const bool ok = Recv(payloadSize, buffer.data());
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		LOAD_FLOW_PKT(m_strPhase.c_str(), header, ok ? "SKIP_OK_DYN" : "SKIP_FAIL_DYN", nullptr);
#endif
		return ok;
	}

#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	if (packetType.iPacketType == LARGE_DYNAMIC_SIZE_PACKET)
	{
		TLargeDynamicSizePacketHeader largeHeader{};
		if (!Recv(sizeof(largeHeader), &largeHeader))
			return false;

		const size_t payloadSize = largeHeader.size >= (int)sizeof(largeHeader)
			? (size_t)largeHeader.size - sizeof(largeHeader) : 0;

		if (payloadSize == 0)
			return true;

		std::vector<BYTE> buffer(payloadSize);
		const bool ok = Recv(payloadSize, buffer.data());
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		LOAD_FLOW_PKT(m_strPhase.c_str(), header, ok ? "SKIP_OK_LARGE_DYN" : "SKIP_FAIL_LARGE_DYN", nullptr);
#endif
		return ok;
	}
#endif

	if (packetType.iPacketSize == 0)
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		LOAD_FLOW_PKT(m_strPhase.c_str(), header, "SKIP_FAIL", "zero packet size");
#endif
		return false;
	}

	std::vector<BYTE> buffer(packetType.iPacketSize);
	const bool ok = Recv(packetType.iPacketSize, buffer.data());
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	LOAD_FLOW_PKT(m_strPhase.c_str(), header, ok ? "SKIP_OK" : "SKIP_FAIL", nullptr);
#endif
	return ok;
}
#endif

CPythonNetworkStream::~CPythonNetworkStream()
{
	Tracen("PythonNetworkMainStream Clear");
}
