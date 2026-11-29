#pragma once
#include "../GameLib/ItemData.h"
#include "../../share/m2_item_sticker.hpp"

struct SAffects
{
	enum
	{
		AFFECT_MAX_NUM = 32,
	};

	SAffects() : dwAffects(0) {}
	SAffects(const DWORD & c_rAffects)
	{
		__SetAffects(c_rAffects);
	}
	int operator = (const DWORD & c_rAffects)
	{
		__SetAffects(c_rAffects);
	}

	BOOL IsAffect(BYTE byIndex)
	{
		return dwAffects & (1 << byIndex);
	}

	void __SetAffects(const DWORD & c_rAffects)
	{
		dwAffects = c_rAffects;
	}

	DWORD dwAffects;
};

extern std::string g_strGuildSymbolPathName;

const DWORD c_Name_Max_Length = 64;
const DWORD c_FileName_Max_Length = 128;
const DWORD c_Short_Name_Max_Length = 32;

const DWORD c_Inventory_Page_Column = 5;
const DWORD c_Inventory_Page_Row = 9;
const DWORD c_Inventory_Page_Size = c_Inventory_Page_Column*c_Inventory_Page_Row; // x*y
#ifdef ENABLE_EXTEND_INVEN_SYSTEM
const DWORD c_Inventory_Page_Count = 4;
#else
const DWORD c_Inventory_Page_Count = 2;
#endif
const DWORD c_ItemSlot_Count = c_Inventory_Page_Size * c_Inventory_Page_Count;
const DWORD c_Equipment_Count = 12;

const DWORD c_Equipment_Start = c_ItemSlot_Count;

const DWORD c_Equipment_Body	= c_Equipment_Start + 0;
const DWORD c_Equipment_Head	= c_Equipment_Start + 1;
const DWORD c_Equipment_Shoes	= c_Equipment_Start + 2;
const DWORD c_Equipment_Wrist	= c_Equipment_Start + 3;
const DWORD c_Equipment_Weapon	= c_Equipment_Start + 4;
const DWORD c_Equipment_Neck	= c_Equipment_Start + 5;
const DWORD c_Equipment_Ear		= c_Equipment_Start + 6;
const DWORD c_Equipment_Unique1	= c_Equipment_Start + 7;
const DWORD c_Equipment_Unique2	= c_Equipment_Start + 8;
const DWORD c_Equipment_Arrow	= c_Equipment_Start + 9;
const DWORD c_Equipment_Shield	= c_Equipment_Start + 10;

// ���� �߰��� �ű� ���� & ��Ʈ
// ������ �����ۿ� �Ҵ��� �� �ִ� ��ġ�� ���� ���, ä��� ����Ʈ ����, �ڽ�Ƭ �ý��� ������ ���ؼ� ������ �߷��ִ�.
// �̰� �� ä��� ���� ������ ����������ó�� ������ ���� ������ ��������... ����
//
// �����ϸ�, ���� ���â���� ����DB�� ������ �������� 90 ~ 102 �̰�,
// 2013�� �ʿ� ���� �߰��Ǵ� ���Ե��� 111 ~ ���� �����Ѵ�. ���� ��񿡼� �ִ�� ����� �� �ִ� ���� 121 �����̰�, 122���ʹ� ��ȥ������ ����Ѵ�.
#ifdef ENABLE_NEW_EQUIPMENT_SYSTEM
#ifdef ENABLE_SASH_SYSTEM
	const DWORD c_New_Equipment_Start = c_Equipment_Start + 21 + 1;
#else
	const DWORD c_New_Equipment_Start = c_Equipment_Start + 21+1;
#endif
	const DWORD c_New_Equipment_Count = 10;
	const DWORD c_Equipment_Ring1 = c_New_Equipment_Start + 0;
	const DWORD c_Equipment_Ring2 = c_New_Equipment_Start + 1;
	const DWORD c_Equipment_Belt  = c_New_Equipment_Start + 2;
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	const DWORD c_Equipment_Glove = c_New_Equipment_Start + 6; //In my example this number = 27, because it's 21 + 6 = 27, you will need check what is your number. 
#endif

#ifdef ITEM_TALISMAN_EQUIPMENT
	const DWORD c_Equipment_Pendant = c_Equipment_Start + CItemData::WEAR_PENDANT;
#endif
#ifdef ENABLE_NEW_PET_SYSTEM
	const DWORD c_Equipment_OldPet = c_New_Equipment_Start + 8;
	const DWORD c_Equipment_Pet = c_New_Equipment_Start + 9;
#endif
const DWORD c_Equipment_New_Ring1 = c_Equipment_Start + CItemData::WEAR_RING_SLOT1;
const DWORD c_Equipment_New_Ring2 = c_Equipment_Start + CItemData::WEAR_RING_SLOT2;
const DWORD c_Equipment_New_Ring3 = c_Equipment_Start + CItemData::WEAR_RING_SLOT3;
const DWORD c_Equipment_New_Ring4 = c_Equipment_Start + CItemData::WEAR_RING_SLOT4;
const DWORD c_Equipment_New_Ring5 = c_Equipment_Start + CItemData::WEAR_RING_SLOT5;
const DWORD c_Equipment_New_Ring6 = c_Equipment_Start + CItemData::WEAR_RING_SLOT6;
const DWORD c_Equipment_New_Ring7 = c_Equipment_Start + CItemData::WEAR_RING_SLOT7;
#ifdef ENABLE_SHINING_SYSTEM
const DWORD c_Shining_Slot_Start = c_New_Equipment_Start+c_New_Equipment_Count;
const DWORD c_Shining_Slot_Count = 3;
const DWORD c_Shining_Slot_End = c_Shining_Slot_Start + c_Shining_Slot_Count;
const DWORD c_Shining_Weapon = c_Equipment_Start + CItemData::WEAR_SHINING_WEAPON_1;
const DWORD c_Shining_Armor = c_Equipment_Start + CItemData::WEAR_SHINING_ARMOR_1;
const DWORD c_Shining_Special = c_Equipment_Start + CItemData::WEAR_SHINING_SPECIAL;
#endif

const DWORD	c_EquipmentPendantFirst = c_Equipment_Start + CItemData::WEAR_PENDANT_SOUL_FIRST;
const DWORD	c_EquipmentPendantSecond = c_Equipment_Start + CItemData::WEAR_PENDANT_SOUL_SECOND;
#ifdef ENABLE_MOUNT_SKIN
const DWORD c_Equipment_MountSkin = c_Shining_Slot_End;
#endif

enum EDragonSoulDeckType
{
	DS_DECK_1,
	DS_DECK_2,
	DS_DECK_MAX_NUM = 2,
};

enum EDragonSoulGradeTypes
{
	DRAGON_SOUL_GRADE_NORMAL,
	DRAGON_SOUL_GRADE_BRILLIANT,
	DRAGON_SOUL_GRADE_RARE,
	DRAGON_SOUL_GRADE_ANCIENT,
	DRAGON_SOUL_GRADE_LEGENDARY,
#ifdef ENABLE_DS_GRADE_MYTH
	DRAGON_SOUL_GRADE_MYTH,
#endif
	DRAGON_SOUL_GRADE_MAX,

};

#ifdef ENABLE_SKILL_COLOR_SYSTEM
enum ESkillColorLength
{
	MAX_SKILL_COUNT = 6,
	MAX_EFFECT_COUNT = 5,
	BUFF_BEGIN = MAX_SKILL_COUNT,
	MAX_BUFF_COUNT = 6,
	MAX_COLOR_SLOTS = MAX_SKILL_COUNT + MAX_BUFF_COUNT,
};
#endif

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
enum EEffectColorLength
{
	MAX_EFFECT_COLOR_SLOTS = 3,   // weapon, armor, special
	MAX_EFFECT_COLOR_LAYERS = 5,
};
#endif

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
enum EWeaponTraceColorLength
{
	MAX_WEAPON_TRACE_COLOR = 1, // single RGB tint for swing trail
};
#endif

#ifdef __SKILL_COSTUME__
namespace ESkillMotionLength
{
	const int MAX_SKILL_COUNT = 6;
	const int MAX_BUFF_COUNT = 5;
};
#endif

#ifdef ENABLE_AUTOMATIC_PICK_UP_SYSTEM
enum eAutomaticPickUP
{
	AUTOMATIC_PICK_UP_ACTIVATE = (1 << 0),

	AUTOMATIC_PICK_UP_WEAPON = (1 << 1),
	AUTOMATIC_PICK_UP_ARMOR = (1 << 2),
	AUTOMATIC_PICK_UP_SHIELD = (1 << 3),
	AUTOMATIC_PICK_UP_RINGS = (1 << 4),
	AUTOMATIC_PICK_UP_HELMETS = (1 << 5),
	AUTOMATIC_PICK_UP_BRACELETS = (1 << 6),
	AUTOMATIC_PICK_UP_NECKLACE = (1 << 7),
	AUTOMATIC_PICK_UP_EARRINGS = (1 << 8),
	AUTOMATIC_PICK_UP_COSTUMES = (1 << 9),
	AUTOMATIC_PICK_UP_PET_MOUNT = (1 << 10),
	AUTOMATIC_PICK_UP_SASH = (1 << 11),
	AUTOMATIC_PICK_UP_TALISMAN = (1 << 12),
	AUTOMATIC_PICK_UP_BOOKS = (1 << 13),
	AUTOMATIC_PICK_UP_STONES = (1 << 14),
	AUTOMATIC_PICK_UP_YANG = (1 << 15),
	AUTOMATIC_PICK_UP_CHESTS = (1 << 16),
};
#endif

enum EDragonSoulStepTypes
{
	DRAGON_SOUL_STEP_LOWEST,
	DRAGON_SOUL_STEP_LOW,
	DRAGON_SOUL_STEP_MID,
	DRAGON_SOUL_STEP_HIGH,
	DRAGON_SOUL_STEP_HIGHEST,
	DRAGON_SOUL_STEP_MAX,
};

#ifdef WJ_ENABLE_TRADABLE_ICON
enum ETopWindowTypes
{
	ON_TOP_WND_NONE,
	ON_TOP_WND_SHOP,
	ON_TOP_WND_EXCHANGE,
	ON_TOP_WND_SAFEBOX,
	ON_TOP_WND_PRIVATE_SHOP,
	ON_TOP_WND_ITEM_COMB,
	ON_TOP_WND_PET_FEED,
#if defined(__BL_67_ATTR__)
	ON_TOP_WND_ATTR_67,
#endif
#ifdef ENABLE_MAILBOX
	ON_TOP_WND_MAILBOX,
#endif
	ON_TOP_WND_MAX,
};
#endif

#ifdef ENABLE_EQUIPMENT_CHANGER
enum EEquipmentChangerSlot
{
	EQUIPMENT_CHANGER_WEAR_BODY = 0,
	EQUIPMENT_CHANGER_WEAR_HEAD,
	EQUIPMENT_CHANGER_WEAR_FOOTS,
	EQUIPMENT_CHANGER_WEAR_WRIST,
	EQUIPMENT_CHANGER_WEAR_WEAPON,
	EQUIPMENT_CHANGER_WEAR_NECK,
	EQUIPMENT_CHANGER_WEAR_EAR,
	EQUIPMENT_CHANGER_WEAR_SHIELD,
	EQUIPMENT_CHANGER_WEAR_BELT,
	EQUIPMENT_CHANGER_WEAR_PENDANT,
	EQUIPMENT_CHANGER_WEAR_RING1,
	EQUIPMENT_CHANGER_WEAR_RING2,
	EQUIPMENT_CHANGER_WEAR_COSTUME_SASH,
	EQUIPMENT_CHANGER_PET,
	EQUIPMENT_CHANGER_ALCHEMY,
	EQUIPMENT_CHANGER_ENERGY_CRYSTAL,
	EQUIPMENT_CHANGER_WEAR_COSTUME_BODY,
	EQUIPMENT_CHANGER_WEAR_COSTUME_HAIR,
	EQUIPMENT_CHANGER_WEAR_COSTUME_WEAPON,
	EQUIPMENT_CHANGER_WEAR_SASH_SKIN,
	EQUIPMENT_CHANGER_WEAR_MOUNT_SKIN,
	EQUIPMENT_CHANGER_WEAR_PET_SKIN,
	EQUIPMENT_CHANGER_WEAR_AURA_SKIN,
	EQUIPMENT_CHANGER_WEAR_COSTUME_AURA,
	EQUIPMENT_CHANGER_WEAR_EFFECT_ARMOR,
	EQUIPMENT_CHANGER_WEAR_EFFECT_WEAPON,
	EQUIPMENT_CHANGER_WEAR_COSTUME_PET,
	EQUIPMENT_CHANGER_WEAR_COSTUME_MOUNT_SKIN,
	EQUIPMENT_CHANGER_SLOT_MAX,
};

enum
{
	EQUIPMENT_CHANGER_PAGE_MAX = 5,
	EQUIPMENT_CHANGER_PAGE_NAME_MAX = 20,
	EQUIPMENT_CHANGER_PARTY_BONUS_NONE = 255,
};
#endif

#ifdef ENABLE_COSTUME_SYSTEM

const DWORD c_Costume_Slot_Body  = c_Equipment_Start + CItemData::WEAR_COSTUME_BODY;
const DWORD c_Costume_Slot_Hair  = c_Equipment_Start + CItemData::WEAR_COSTUME_HAIR;

#ifdef ENABLE_MOUNT_COSTUME_SYSTEM
const DWORD c_Costume_Slot_Mount = c_Equipment_Start + CItemData::WEAR_COSTUME_MOUNT;
#endif

#ifdef ENABLE_SASH_SYSTEM
const DWORD c_Costume_Slot_Sash  = c_Equipment_Start + CItemData::WEAR_COSTUME_SASH;
#endif

#ifdef ENABLE_AURA_SYSTEM
const DWORD c_Costume_Slot_Aura  = c_Equipment_Start + CItemData::WEAR_COSTUME_AURA;
#endif
#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
const DWORD c_Costume_Slot_Weapon = c_Equipment_Start + CItemData::WEAR_COSTUME_WEAPON;
#endif

const DWORD c_Costume_Slot_Start = c_Costume_Slot_Body;
const DWORD c_Costume_Slot_Count = 5;
const DWORD c_Costume_Slot_End   = c_Costume_Slot_Start + c_Costume_Slot_Count;

#endif


const DWORD c_Rings_Slot_Start = c_Equipment_Start + CItemData::WEAR_RINGS_1;
const DWORD c_Rings_Slot_Count = 2;
const DWORD c_Rings_Slot_End   = c_Rings_Slot_Start + c_Rings_Slot_Count;

const DWORD c_Equipment_Special_Ring1 = c_Equipment_Start + CItemData::WEAR_SPECIAL_RING1;
const DWORD c_Equipment_Special_Ring2 = c_Equipment_Start + CItemData::WEAR_SPECIAL_RING2;

#ifdef ENABLE_AURA_SKIN
const DWORD c_Equipment_AuraSkin_Slot_Start = c_Equipment_Start + CItemData::WEAR_COSTUME_AURA_SKIN;
const DWORD c_Equipment_AuraSkin_Slot_Count  = 1;
const DWORD c_Equipment_AuraSkin_Slot_End    = c_Equipment_AuraSkin_Slot_Start + c_Equipment_AuraSkin_Slot_Count;
#endif

#ifdef ENABLE_PET_SKIN
const DWORD c_Equipment_PetSkin_Slot_Start = c_Equipment_Start + CItemData::WEAR_COSTUME_PET_SKIN;
const DWORD c_Equipment_PetSkin_Slot_Count  = 1;
const DWORD c_Equipment_PetSkin_Slot_End    = c_Equipment_PetSkin_Slot_Start + c_Equipment_PetSkin_Slot_Count;
#endif

#ifdef ENABLE_SASH_COSTUME_SYSTEM
const DWORD c_sash_skin_Slot_Start   = c_Equipment_Start + CItemData::WEAR_COSTUME_NEW_SASH;
const DWORD c_sash_sking_Slot_Count  = 1;
const DWORD c_sash_sking_Slot_End    = c_sash_skin_Slot_Start + c_sash_sking_Slot_Count;
#endif


const DWORD c_Wear_Max = CItemData::WEAR_MAX_NUM;
const DWORD c_DragonSoul_Equip_Start = c_ItemSlot_Count + c_Wear_Max;
const DWORD c_DragonSoul_Equip_Slot_Max = 6;
const DWORD c_DragonSoul_Equip_End = c_DragonSoul_Equip_Start + c_DragonSoul_Equip_Slot_Max * DS_DECK_MAX_NUM;

const DWORD c_DragonSoul_Equip_Reserved_Count = c_DragonSoul_Equip_Slot_Max * 3;

#ifdef __BUFFI_SUPPORT__
const DWORD	c_Buffi_Slot_Body = c_Equipment_Start + CItemData::WEAR_BUFFI_BODY;
const DWORD	c_Buffi_Slot_Head = c_Equipment_Start + CItemData::WEAR_BUFFI_HEAD;
const DWORD	c_Buffi_Slot_Weapon = c_Equipment_Start + CItemData::WEAR_BUFFI_WEAPON;
const DWORD	c_Buffi_Slot_Sash = c_Equipment_Start + CItemData::WEAR_BUFFI_SASH;
const DWORD	c_Buffi_Slot_Aura = c_Equipment_Start + CItemData::WEAR_BUFFI_AURA;
#ifdef __BUFFI_SHINING__
const DWORD	c_Buffi_Slot_ShiningWeapon = c_Equipment_Start + CItemData::WEAR_BUFFI_SHINING_WEAPON;
const DWORD	c_Buffi_Slot_ShiningArmor = c_Equipment_Start + CItemData::WEAR_BUFFI_SHINING_ARMOR;
#endif
const DWORD	c_Buffi_Slot_Ring0 = c_Equipment_Start + CItemData::WEAR_BUFFI_RING_0;
const DWORD	c_Buffi_Slot_Ring1 = c_Equipment_Start + CItemData::WEAR_BUFFI_RING_1;
const DWORD	c_Buffi_Slot_Ring2 = c_Equipment_Start + CItemData::WEAR_BUFFI_RING_2;
#endif

#ifdef __SKILL_COSTUME__
const DWORD	c_SkillCostume_Slot_1 = c_Equipment_Start + CItemData::WEAR_SKILL_COSTUME_1;
const DWORD	c_SkillCostume_Slot_2 = c_Equipment_Start + CItemData::WEAR_SKILL_COSTUME_2;
const DWORD	c_SkillCostume_Slot_3 = c_Equipment_Start + CItemData::WEAR_SKILL_COSTUME_3;
const DWORD	c_SkillCostume_Slot_4 = c_Equipment_Start + CItemData::WEAR_SKILL_COSTUME_4;
const DWORD	c_SkillCostume_Slot_5 = c_Equipment_Start + CItemData::WEAR_SKILL_COSTUME_5;
const DWORD	c_SkillCostume_Slot_6 = c_Equipment_Start + CItemData::WEAR_SKILL_COSTUME_6;
#endif

#ifdef ENABLE_NEW_EQUIPMENT_SYSTEM
	// ��Ʈ �������� �����ϴ� �κ��丮
	const DWORD c_Belt_Inventory_Slot_Start = c_DragonSoul_Equip_End + c_DragonSoul_Equip_Reserved_Count;
#ifdef ENABLE_BELT_RENEWAL
	const DWORD c_Belt_Inventory_Width = 6;
	const DWORD c_Belt_Inventory_Height = 6;
#else
	const DWORD c_Belt_Inventory_Width = 4;
	const DWORD c_Belt_Inventory_Height= 4;
#endif
	const DWORD c_Belt_Inventory_Slot_Count = c_Belt_Inventory_Width * c_Belt_Inventory_Height;
	const DWORD c_Belt_Inventory_Slot_End = c_Belt_Inventory_Slot_Start + c_Belt_Inventory_Slot_Count;

	const DWORD c_Inventory_Count	= c_Belt_Inventory_Slot_End;
#else
	const DWORD c_Inventory_Count	= c_DragonSoul_Equip_End;
#endif

// ��ȥ�� ���� �κ��丮
const DWORD c_DragonSoul_Inventory_Start = 0;
const DWORD c_DragonSoul_Inventory_Box_Size = 32;
const DWORD c_DragonSoul_Inventory_Count = CItemData::DS_SLOT_NUM_TYPES * DRAGON_SOUL_GRADE_MAX * c_DragonSoul_Inventory_Box_Size;
const DWORD c_DragonSoul_Inventory_End = c_DragonSoul_Inventory_Start + c_DragonSoul_Inventory_Count;
#ifdef ENABLE_SPECIAL_STORAGE
const DWORD c_Special_Inventory_Page_Size = 5*9;
const DWORD c_Special_Inventory_Page_Count = 4;
const DWORD c_Special_ItemSlot_Count = c_Special_Inventory_Page_Size * c_Special_Inventory_Page_Count;
#endif

enum ESlotType
{
	SLOT_TYPE_NONE,
	SLOT_TYPE_INVENTORY,
	SLOT_TYPE_SKILL,
	SLOT_TYPE_EMOTION,
	SLOT_TYPE_SHOP,
	SLOT_TYPE_EXCHANGE_OWNER,
	SLOT_TYPE_EXCHANGE_TARGET,
	SLOT_TYPE_QUICK_SLOT,
	SLOT_TYPE_SAFEBOX,
	SLOT_TYPE_PRIVATE_SHOP,
	SLOT_TYPE_MALL,
	SLOT_TYPE_DRAGON_SOUL_INVENTORY,
#ifdef ENABLE_SPECIAL_STORAGE
	SLOT_TYPE_UPGRADE_INVENTORY,
	SLOT_TYPE_BOOK_INVENTORY,
	SLOT_TYPE_STONE_INVENTORY,
	SLOT_TYPE_CHANGE_INVENTORY,
	SLOT_TYPE_COSTUME_INVENTORY,
	SLOT_TYPE_CHEST_INVENTORY,
#endif
#ifdef ENABLE_SWITCHBOT_WORLDARD
	SLOT_TYPE_SWITCHBOT,
#endif
#ifdef ENABLE_SWITCHBOT
	SLOT_TYPE_SWITCHBOT,
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
#ifdef EXTEND_IKASHOP_ULTIMATE
	SLOT_TYPE_OFFLINESHOP,
#endif
#endif
#ifdef ENABLE_AURA_SYSTEM
	SLOT_TYPE_AURA,
#endif
#ifdef ENABLE_FISH_EVENT
	SLOT_TYPE_FISH_EVENT,
#endif
	SLOT_TYPE_MAX,
};
#ifdef ENABLE_AURA_SYSTEM
const BYTE c_AuraMaxLevel = 250;
#endif

#ifdef ENABLE_FISH_EVENT
enum EFishEventShape
{
	FISH_EVENT_SHAPE_NONE,
	FISH_EVENT_SHAPE_1,
	FISH_EVENT_SHAPE_2,
	FISH_EVENT_SHAPE_3,
	FISH_EVENT_SHAPE_4,
	FISH_EVENT_SHAPE_5,
	FISH_EVENT_SHAPE_6,
	FISH_EVENT_SHAPE_7,
	FISH_EVENT_SHAPE_MAX_NUM,
};
#endif

#ifdef ENABLE_AURA_SYSTEM

enum EAuraRefineInfoSlot
{
	AURA_REFINE_INFO_SLOT_CURRENT,
	AURA_REFINE_INFO_SLOT_NEXT,
	AURA_REFINE_INFO_SLOT_EVOLVED,
	AURA_REFINE_INFO_SLOT_MAX
};

enum EAuraWindowType
{
	AURA_WINDOW_TYPE_ABSORB,
	AURA_WINDOW_TYPE_GROWTH,
	AURA_WINDOW_TYPE_EVOLVE,
	AURA_WINDOW_TYPE_MAX,
};

enum EAuraSlotType
{
	AURA_SLOT_MAIN,
	AURA_SLOT_SUB,
	AURA_SLOT_RESULT,
	AURA_SLOT_MAX
};

enum EAuraRefineInfoType
{
	AURA_REFINE_INFO_STEP,
	AURA_REFINE_INFO_LEVEL_MIN,
	AURA_REFINE_INFO_LEVEL_MAX,
	AURA_REFINE_INFO_NEED_EXP,
	AURA_REFINE_INFO_MATERIAL_VNUM,
	AURA_REFINE_INFO_MATERIAL_COUNT,
	AURA_REFINE_INFO_NEED_GOLD,
	AURA_REFINE_INFO_EVOLVE_PCT,
	AURA_REFINE_INFO_MAX
};
#endif


#if defined(ENABLE_KEYCHANGE_SYSTEM)
enum EKeySettings
{
	KEY_NONE,
	KEY_MOVE_UP_1,
	KEY_MOVE_DOWN_1,
	KEY_MOVE_LEFT_1,
	KEY_MOVE_RIGHT_1,
	KEY_MOVE_UP_2,
	KEY_MOVE_DOWN_2,
	KEY_MOVE_LEFT_2,
	KEY_MOVE_RIGHT_2,
	KEY_CAMERA_ROTATE_POSITIVE_1,
	KEY_CAMERA_ROTATE_NEGATIVE_1,
	KEY_CAMERA_ZOOM_POSITIVE_1,
	KEY_CAMERA_ZOOM_NEGATIVE_1,
	KEY_CAMERA_PITCH_POSITIVE_1,
	KEY_CAMERA_PITCH_NEGATIVE_1,
	KEY_CAMERA_ROTATE_POSITIVE_2,
	KEY_CAMERA_ROTATE_NEGATIVE_2,
	KEY_CAMERA_ZOOM_POSITIVE_2,
	KEY_CAMERA_ZOOM_NEGATIVE_2,
	KEY_CAMERA_PITCH_POSITIVE_2,
	KEY_CAMERA_PITCH_NEGATIVE_2,
	KEY_ROOTING_1,
	KEY_ROOTING_2,
	KEY_ATTACK,
	KEY_RIDEMYHORS,
	KEY_FEEDMYHORS,
	KEY_BYEMYHORS,
	KEY_RIDEHORS,
	KEY_EMOTION1,
	KEY_EMOTION2,
	KEY_EMOTION3,
	KEY_EMOTION4,
	KEY_EMOTION5,
	KEY_EMOTION6,
	KEY_EMOTION7,
	KEY_EMOTION8,
	KEY_EMOTION9,
	KEY_SLOT_1,
	KEY_SLOT_2,
	KEY_SLOT_3,
	KEY_SLOT_4,
	KEY_SLOT_5,
	KEY_SLOT_6,
	KEY_SLOT_7,
	KEY_SLOT_8,
	KEY_SLOT_CHANGE_1,
	KEY_SLOT_CHANGE_2,
	KEY_SLOT_CHANGE_3,
	KEY_SLOT_CHANGE_4,
	KEY_OPEN_STATE,
	KEY_OPEN_SKILL,
	KEY_OPEN_QUEST,
	KEY_OPEN_INVENTORY,
	KEY_OPEN_DDS,
	KEY_OPEN_MINIMAP,
	KEY_OPEN_LOGCHAT,
	KEY_OPEN_PET,
	KEY_OPEN_GUILD,
	KEY_OPEN_MESSENGER,
	KEY_OPEN_HELP,
	KEY_OPEN_ACTION,
	KEY_SCROLL_ONOFF,
	KEY_PLUS_MINIMAP,
	KEY_MIN_MINIMAP,
	KEY_SCREENSHOT,
	KEY_SHOW_NAME,
	KEY_OPEN_AUTO,
	KEY_AUTO_RUN,
	KEY_NEXT_TARGET,
	KEY_MONSTER_CARD,
	KEY_PARTY_MATCH,
	KEY_SELECT_DSS_1,
	KEY_SELECT_DSS_2,
	KEY_PASSIVE_ATTR1,
	KEY_PASSIVE_ATTR2,

	KEY_ADDKEYBUFFERCONTROL = 100,
	KEY_ADDKEYBUFFERALT = 300,
	KEY_ADDKEYBUFFERSHIFT = 500,
};
#endif

enum EWindows
{
	RESERVED_WINDOW,
	INVENTORY,				// �⺻ �κ��丮. (45ĭ ¥���� 2������ ���� = 90ĭ)
	EQUIPMENT,
	SAFEBOX,
	MALL,
	DRAGON_SOUL_INVENTORY,
#ifdef ENABLE_SPECIAL_STORAGE
	UPGRADE_INVENTORY,
	BOOK_INVENTORY,
	STONE_INVENTORY,
	CHANGE_INVENTORY,
	COSTUME_INVENTORY,
	CHEST_INVENTORY,
#endif
#ifdef ENABLE_SWITCHBOT_WORLDARD
	SWITCHBOT,
#endif
#ifdef ENABLE_SWITCHBOT
	SWITCHBOT,
#endif
	GROUND,					// NOTE: 2013�� 2��5�� ������� unused.. �� �ִ°���???
	BELT_INVENTORY,			// NOTE: W2.1 ������ ���� �߰��Ǵ� ��Ʈ ���� �������� �����ϴ� ��Ʈ �κ��丮
#ifdef ENABLE_IKASHOP_RENEWAL
	IKASHOP_OFFLINESHOP,
	IKASHOP_SAFEBOX,
	IKASHOP_AUCTION,
#endif
#ifdef ENABLE_AURA_SYSTEM
	AURA_REFINE,
#endif
	WINDOW_TYPE_MAX,
};

enum EDSInventoryMaxNum
{
	DS_INVENTORY_MAX_NUM = c_DragonSoul_Inventory_Count,
	DS_REFINE_WINDOW_MAX_NUM = 15,
};

#if defined(ENABLE_RENEWAL_SHOPEX)
enum STableExTypes
{
	SHOPEX_GOLD = 1,
	SHOPEX_SECONDARY,
	SHOPEX_ITEM,
	SHOPEX_EXP,
	SHOPEX_MAX,
};
#endif

#pragma pack (push, 1)
#define WORD_MAX 0xffff

#ifdef ENABLE_SWITCHBOT
enum ESwitchbotValues
{
	SWITCHBOT_SLOT_COUNT = 5,
	SWITCHBOT_ALTERNATIVE_COUNT = 5,
	MAX_NORM_ATTR_NUM = 5,
};

enum EAttributeSet
{
	ATTRIBUTE_SET_WEAPON,
	ATTRIBUTE_SET_BODY,
	ATTRIBUTE_SET_WRIST,
	ATTRIBUTE_SET_FOOTS,
	ATTRIBUTE_SET_NECK,
	ATTRIBUTE_SET_HEAD,
	ATTRIBUTE_SET_SHIELD,
	ATTRIBUTE_SET_EAR,
#ifdef ADD_NEW_BONUS_INTO_COSTUME
	ATTRIBUTE_SET_COSTUME_BODY,
	ATTRIBUTE_SET_COSTUME_HEAD,
	ATTRIBUTE_SET_COSTUME_WEAPON,
#endif
	ATTRIBUTE_SET_NEW_RINGS,
#ifdef ENABLE_YOHARA_SYSTEM
	ATTRIBUTE_SET_GLOVE,
#endif
#ifdef ITEM_TALISMAN_EQUIPMENT
	ATTRIBUTE_SET_PENDANT,
#endif
	ATTRIBUTE_SET_BOOSTER,
	ATTRIBUTE_SET_PENDANT_SOUL,
	ATTRIBUTE_SET_COSTUME_AURA,
	ATTRIBUTE_SET_MAX_NUM,
};

#endif

#ifdef ENABLE_SWITCHBOT_WORLDARD
enum SwitchBotMaxNum
{
	SWITCHBOT_COUNT = 1,
};
#endif

typedef struct SItemPos
{
	BYTE window_type;
	WORD cell;
    SItemPos ()
    {
		window_type =     INVENTORY;
		cell = WORD_MAX;
    }
	SItemPos (BYTE _window_type, WORD _cell)
    {
        window_type = _window_type;
        cell = _cell;
    }

	// ������ cell�� ���� ���� BYTE�� ��κ�������, oi
	// � �κ��� int, � �κ��� WORD�� �Ǿ��־�,
	// ���� ū �ڷ����� int�� �޴´�.
  //  int operator=(const int _cell)
  //  {
		//window_type = INVENTORY;
  //      cell = _cell;
  //      return cell;
  //  }
	bool IsValidCell()
	{
		switch (window_type)
		{
		case INVENTORY:
			return cell < c_Inventory_Count;
			break;
		case EQUIPMENT:
			return cell < c_DragonSoul_Equip_End;
			break;
		case DRAGON_SOUL_INVENTORY:
			return cell < (DS_INVENTORY_MAX_NUM);
			break;
			
#ifdef ENABLE_SWITCHBOT
		case SWITCHBOT:
			return cell < SWITCHBOT_SLOT_COUNT;
			break;
#endif
			
#ifdef ENABLE_SPECIAL_STORAGE
		case UPGRADE_INVENTORY:
			return cell < c_Special_ItemSlot_Count;
			break;
		case BOOK_INVENTORY:
			return cell < c_Special_ItemSlot_Count;
			break;
		case STONE_INVENTORY:
			return cell < c_Special_ItemSlot_Count;
			break;
		case CHANGE_INVENTORY:
			return cell < c_Special_ItemSlot_Count;
			break;
		case COSTUME_INVENTORY:
			return cell < c_Special_ItemSlot_Count;
			break;
		case CHEST_INVENTORY:
			return cell < c_Special_ItemSlot_Count;
			break;
#endif
#ifdef ENABLE_SWITCHBOT_WORLDARD
		case SWITCHBOT:
			return cell < SWITCHBOT_COUNT;
			break;
#endif

		default:
			return false;
		}
	}
	bool IsEquipCell()
	{
		switch (window_type)
		{
		case INVENTORY:
		case EQUIPMENT:
			return (c_Equipment_Start + c_Wear_Max > cell) && (c_Equipment_Start <= cell);
			break;

		case BELT_INVENTORY:
		case DRAGON_SOUL_INVENTORY:
#ifdef ENABLE_SPECIAL_STORAGE
		case UPGRADE_INVENTORY:
		case BOOK_INVENTORY:
		case STONE_INVENTORY:
		case CHANGE_INVENTORY:
		case COSTUME_INVENTORY:
		case CHEST_INVENTORY:
#endif

			return false;
			break;

		default:
			return false;
		}
	}

#ifdef ENABLE_NEW_EQUIPMENT_SYSTEM
	bool IsBeltInventoryCell()
	{
		bool bResult = c_Belt_Inventory_Slot_Start <= cell && c_Belt_Inventory_Slot_End > cell;
		return bResult;
	}
#endif
	bool IsNPOS()
	{
		return (window_type == RESERVED_WINDOW && cell == WORD_MAX);
	}
	bool operator==(const struct SItemPos& rhs) const
	{
		return (window_type == rhs.window_type) && (cell == rhs.cell);
	}

	bool operator<(const struct SItemPos& rhs) const
	{
		return (window_type < rhs.window_type) || ((window_type == rhs.window_type) && (cell < rhs.cell));
	}
} TItemPos;
const TItemPos NPOS(RESERVED_WINDOW, WORD_MAX);

#pragma pack(pop)

const DWORD c_QuickBar_Line_Count = 3;
const DWORD c_QuickBar_Slot_Count = 12;

const float c_Idle_WaitTime = 5.0f;

const int c_Monster_Race_Start_Number = 6;
const int c_Monster_Model_Start_Number = 20001;

const float c_fAttack_Delay_Time = 0.2f;
const float c_fHit_Delay_Time = 0.1f;
const float c_fCrash_Wave_Time = 0.2f;
const float c_fCrash_Wave_Distance = 3.0f;

const float c_fHeight_Step_Distance = 50.0f;

enum
{
	DISTANCE_TYPE_FOUR_WAY,
	DISTANCE_TYPE_EIGHT_WAY,
	DISTANCE_TYPE_ONE_WAY,
	DISTANCE_TYPE_MAX_NUM,
};

const float c_fMagic_Script_Version = 1.0f;
const float c_fSkill_Script_Version = 1.0f;
const float c_fMagicSoundInformation_Version = 1.0f;
const float c_fBattleCommand_Script_Version = 1.0f;
const float c_fEmotionCommand_Script_Version = 1.0f;
const float c_fActive_Script_Version = 1.0f;
const float c_fPassive_Script_Version = 1.0f;

// Used by PushMove
const float c_fWalkDistance = 175.0f;
const float c_fRunDistance = 310.0f;

#define FILE_MAX_LEN 128

enum
{
	ITEM_SOCKET_SLOT_MAX_NUM = 8,
	// refactored attribute slot begin
	ITEM_ATTRIBUTE_SLOT_NORM_NUM	= 5,
	ITEM_ATTRIBUTE_SLOT_RARE_NUM	= 2,
	ITEM_ATTRIBUTE_SLOT_NORM_START	= 0,
	ITEM_ATTRIBUTE_SLOT_NORM_END	= ITEM_ATTRIBUTE_SLOT_NORM_START + ITEM_ATTRIBUTE_SLOT_NORM_NUM,

	ITEM_ATTRIBUTE_SLOT_RARE_START	= ITEM_ATTRIBUTE_SLOT_NORM_END,
	ITEM_ATTRIBUTE_SLOT_RARE_END	= ITEM_ATTRIBUTE_SLOT_RARE_START + ITEM_ATTRIBUTE_SLOT_RARE_NUM,

	ITEM_ATTRIBUTE_SLOT_MAX_NUM		= 15, // 7
#ifdef ENABLE_YOHARA_SYSTEM
	APPLY_RANDOM_SLOT_MAX_NUM = 3,
#endif
};

#pragma pack(push)
#pragma pack(1)

typedef struct SQuickSlot
{
	BYTE Type;
	WORD Position;
} TQuickSlot;

typedef struct TPlayerItemAttribute
{
    BYTE        bType;
    short       sValue;
} TPlayerItemAttribute;

#ifdef ENABLE_YOHARA_SYSTEM
typedef struct TPlayerItemApplyRandom
{
	BYTE bType;
	short sValue;
	BYTE row;
} TPlayerItemApplyRandom;
#endif

typedef struct packet_item
{
    DWORD       vnum;
    DWORD        count;
	DWORD		flags;
	DWORD		anti_flags;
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
	long	bind;
#endif
#ifdef ENABLE_NEW_NAME_ITEM
	char		name[CItemData::ITEM_NAME_MAX_LEN+1];
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	TItemStickerData sticker;
#endif
} TItemData;

#ifdef ENABLE_BUY_WITH_ITEM
typedef struct SShopItemPriceData
{
	DWORD		vnum;
	DWORD		count;
} TShopItemPriceData;
#endif

typedef struct packet_shop_item
{
	DWORD       vnum;
#ifdef ENABLE_FULL_YANG
	long long	price;			// PC �������� �̿�
#else
	DWORD		price;
#endif
	DWORD        count;
#ifdef ENABLE_BUY_WITH_ITEM
	TShopItemPriceData	itemprice[MAX_SHOP_PRICES];
#endif
	BYTE		display_pos;
#ifdef ENABLE_COLOR_SLOT_ITEM
	DWORD		color;
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD		dwEffectColor[5];
#endif

	long		alSockets[ITEM_SOCKET_SLOT_MAX_NUM];
	TPlayerItemAttribute aAttr[ITEM_ATTRIBUTE_SLOT_MAX_NUM];

#ifdef ENABLE_YOHARA_SYSTEM
	TPlayerItemApplyRandom aApplyRandom[APPLY_RANDOM_SLOT_MAX_NUM];
#endif
#if defined(ENABLE_RENEWAL_SHOPEX)
	BYTE 	price_type;
	DWORD 	price_vnum;
#endif
} TShopItemData;


#pragma pack(pop)

inline float GetSqrtDistance(int ix1, int iy1, int ix2, int iy2) // By sqrt
{
	float dx, dy;

	dx = float(ix1 - ix2);
	dy = float(iy1 - iy2);

	return sqrtf(dx*dx + dy*dy);
}

// DEFAULT_FONT
void DefaultFont_Startup();
void DefaultFont_Cleanup();
void DefaultFont_SetName(const char * c_szFontName);
CResource* DefaultFont_GetResource();
CResource* DefaultItalicFont_GetResource();
// END_OF_DEFAULT_FONT

void SetGuildSymbolPath(const char * c_szPathName);
const char * GetGuildSymbolFileName(DWORD dwGuildID);
BYTE SlotTypeToInvenType(BYTE bSlotType);
#ifdef ENABLE_ALIGNMENT_SYSTEM
std::pair<BYTE, BYTE> StringApplyToPoint(const char* apply_type_string);
#endif
BYTE ApplyTypeToPointType(BYTE bType);
BYTE PointTypeToApplyType(BYTE bType);

#ifdef ENABLE_AURA_SYSTEM
int* GetAuraRefineInfo(BYTE bLevel);
#endif
