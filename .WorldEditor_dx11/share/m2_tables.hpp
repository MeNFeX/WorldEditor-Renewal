#ifndef SHARE_TABLES_HPP
#define SHARE_TABLES_HPP

#if VSTD_HAS_PRAGMA_ONCE
#pragma once
#endif

enum EM2CGHeaders
{
#ifdef USE_CAPTCHA_SYSTEM
    HEADER_CG_CAPTCHA                       = 49,
#endif
#ifdef USE_CURRENCY_EXCHANGE
	HEADER_CG_CURRENCY_EXCHANGE				= 56,
#endif
#ifdef USE_CRYSTAL_SYSTEM
	HEADER_CG_SHARD_CRAFT					= 57,
#endif
};

enum EM2GCHeaders
{
#ifdef USE_CAPTCHA_SYSTEM
	/* NOT 50: conflicts with HEADER_GC_GUILDMARK_PASS in Packet.h */
    HEADER_GC_CAPTCHA                       = 53,
    HEADER_GC_CLOSECLIENT                   = 51,
#endif
#ifdef USE_CRYSTAL_SYSTEM
	HEADER_GC_SHARD_CRAFT					= 52,
#endif
};

enum EM2GDHeaders
{
//#ifdef USE_DUNGEON_COOLDOWN_MANAGER
	HEADER_GD_DUNGEON_COOLDOWN_MGR_SET		= 58,
	HEADER_GD_DUNGEON_COOLDOWN_MGR_EXPIRE	= 59,
//#endif
};

enum EM2DGHeaders
{
//#ifdef USE_DUNGEON_COOLDOWN_MANAGER
	HEADER_DG_DUNGEON_COOLDOWN_MGR_ADD		= 67,
	HEADER_DG_DUNGEON_COOLDOWN_MGR_EXPIRE	= 68,
//#endif
};

#ifdef USE_CURRENCY_EXCHANGE
enum ECurrencyExchangeSubHeaders : uint8_t
{
	SUBHEADER_CURRENCY_EXCHANGE_YANG		= 0,
	SUBHEADER_CURRENCY_EXCHANGE_WON			= 1,
	SUBHEADER_CURRENCY_EXCHANGE_MAX
};
#endif

#ifdef USE_CRYSTAL_SYSTEM
enum EShardCraftSubTypes : uint8_t
{
	SUBHEADER_SHARD_CRAFT_OPEN				= 0,
	SUBHEADER_SHARD_CRAFT_CLOSE				= 1,
	SUBHEADER_SHARD_CRAFT_ADD				= 2,
	SUBHEADER_SHARD_CRAFT_OUT				= 3,
	SUBHEADER_SHARD_CRAFT_OUT_ALL			= 4,
	SUBHEADER_SHARD_CRAFT_REFINE			= 5,
};
#endif

#pragma pack(1)
////////////////////////////////////////////////////////////////
/// COMMON                                                  ////
////////////////////////////////////////////////////////////////
enum EExchangeSubHeaders: uint8_t
{
	EXCHANGE_SUBHEADER_START = 10
	, EXCHANGE_SUBHEADER_ITEM_ADD
	, EXCHANGE_SUBHEADER_ITEM_DEL
	, EXCHANGE_SUBHEADER_GOLD_ADD
	, EXCHANGE_SUBHEADER_ACCEPT
	, EXCHANGE_SUBHEADER_END
	, EXCHANGE_SUBHEADER_ALREADY
#ifdef USE_CHEQUE_CURRENCY
	, EXCHANGE_SUBHEADER_CHEQUE_ADD
#endif
};

#ifdef USE_CAPTCHA_SYSTEM
typedef struct SPacketEmpty
{
    uint8_t     bHeader;
} TPacketEmpty;
#endif

#ifdef USE_DUNGEON_COOLDOWN_MANAGER
typedef struct SPacketDungeonCooldownMgr
{
	char		hwid[64 + 1];
	int32_t		map_index;
	uint32_t	cooldown;
	int			slot;
	uint32_t	pid;
} TPacketDungeonCooldownMgr;

typedef struct SPacketDungeonCooldownMgrSet
{
	char						key[32 + 1];
	TPacketDungeonCooldownMgr	info;
} TPacketDungeonCooldownMgrSet;

typedef struct SPacketDungeonCooldownMgrExpire
{
	char	key[32 + 1];
} TPacketDungeonCooldownMgrExpire;
#endif

#ifdef USE_CRYSTAL_SYSTEM
typedef struct SShardCraftAdd
{
	int32_t		iSourceSlot;
	int32_t		iTargetSlot;
} TShardCraftAdd;

typedef struct SShardCraftOut
{
	int32_t		iTargetSlot;
} TShardCraftOut;
#endif




////////////////////////////////////////////////////////////////
/// CLIENT TO GAME                                          ////
////////////////////////////////////////////////////////////////
#ifdef USE_CAPTCHA_SYSTEM
typedef struct SPacketCGCaptcha
{
    uint8_t     bHeader;
    uint16_t    code;
} TPacketCGCaptcha;
#endif

#ifdef USE_CURRENCY_EXCHANGE
typedef struct SPacketCGCurrencyExchange
{
	uint8_t		bHeader;
	uint8_t		bSubHeader;
	long long	llAmount;
} TPacketCGCurrencyExchange;
#endif

#ifdef USE_CRYSTAL_SYSTEM
typedef struct SPacketCGShardCraft
{
	uint8_t		bHeader;
	uint8_t		bSubHeader;
} TPacketCGShardCraft;
#endif




////////////////////////////////////////////////////////////////
/// GAME TO CLIENT                                          ////
////////////////////////////////////////////////////////////////
#ifdef USE_CAPTCHA_SYSTEM
typedef struct SPacketGCCaptcha
{
    uint8_t     bHeader;
    uint16_t    code;
    uint8_t     limit;
} TPacketGCCaptcha;
#endif

#ifdef USE_CRYSTAL_SYSTEM
typedef struct SPacketGCShardCraft
{
	uint8_t		bHeader;
	uint16_t	wSize;
	uint8_t		bSubHeader;
} TPacketGCShardCraft;
#endif




////////////////////////////////////////////////////////////////
/// GAME TO GAME                                             ////
////////////////////////////////////////////////////////////////




////////////////////////////////////////////////////////////////
/// GAME TO DB                                              ////
////////////////////////////////////////////////////////////////




////////////////////////////////////////////////////////////////
/// DB TO GAME                                              ////
////////////////////////////////////////////////////////////////
#pragma pack()

#endif // _COMMON_TABLES_H
