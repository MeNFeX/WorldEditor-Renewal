#ifndef SHARE_CONSTANTS_HPP
#define SHARE_CONSTANTS_HPP

#if VSTD_HAS_PRAGMA_ONCE
#pragma once
#endif

#include <string>

#ifdef USE_AUTOMATIC_HUNTING_USE_SKILLS_RENEWED
static bool ItIsAllowedSkillFromHorse(uint32_t dwVnum)
{
	switch (dwVnum)
	{
		case SKILL_JEONGWI:// Iures
		case SKILL_GEOMKYUNG:// Aura
		case SKILL_CHUNKEON:// Corp
		case SKILL_GWIGEOM:// Lama
		case SKILL_TERROR:// Teama
		case SKILL_JUMAGAP:// Armura Vrajita
		case SKILL_HOSIN://Binecuvantare
		case SKILL_REFLECT://Reflexie
		case SKILL_GICHEON://Ajutorul Dragonului
		case SKILL_KWAESOK://Accelerare
		case SKILL_JEUNGRYEOK://Atac Fortat
// #ifdef ENABLE_WOLFMAN_CHARACTER
		case SKILL_JEOKRANG://Sufletul Lupului Rosu
		case SKILL_CHEONGRANG://Sufletul Lupului Indigo
// #endif
		{
			return true;
		}
		default:
		{
			return false;
		}
	}
}
#endif

#ifdef USE_DROP_AFFECT_BONUSES
static bool ItIsDropAffectBonus(uint32_t dwItemVnum)
{
	switch (dwItemVnum)
	{
		case 64050:
		case 64051:
		{
			return true;
		}
		default:
		{
			return false;
		}
	}
}
#endif

#ifdef USE_PREMIUM_AFFECT
static bool IsPremiumUserItem(uint32_t dwItemVnum)
{
	switch (dwItemVnum)
	{
		case 64052:
		{
			return true;
		}
		default:
		{
			return false;
		}
	}
}
#endif

#ifdef USE_CAPTCHA_SYSTEM
static uint32_t st_dwActivateCaptchaForMapIndex[] =
{                                         // 
    57,                                             // 
};
#endif

inline std::string arM2ItemUseSubTypes[] = {
												"USE_POTION",
												"USE_TALISMAN",
												"USE_TUNING",
												"USE_MOVE",
												"USE_TREASURE_BOX",
												"USE_MONEYBAG",
												"USE_BAIT",
												"USE_ABILITY_UP",
												"USE_AFFECT",
												"USE_CREATE_STONE",
												"USE_SPECIAL",
												"USE_POTION_NODELAY",
												"USE_CLEAR",
												"USE_INVISIBILITY",
												"USE_DETACHMENT",
												"USE_BUCKET",
												"USE_POTION_CONTINUE",
												"USE_CLEAN_SOCKET",
												"USE_CHANGE_ATTRIBUTE",
												"USE_ADD_ATTRIBUTE",
												"USE_ADD_ACCESSORY_SOCKET",
												"USE_PUT_INTO_ACCESSORY_SOCKET",
												"USE_ADD_ATTRIBUTE2",
												"USE_RECIPE",
												"USE_CHANGE_ATTRIBUTE2",
												"USE_BIND",
												"USE_UNBIND",
												"USE_TIME_CHARGE_PER",
												"USE_TIME_CHARGE_FIX",
												"USE_PUT_INTO_BELT_SOCKET",
												"USE_PUT_INTO_RING_SOCKET",
												"USE_CHANGE_COSTUME_ATTR",
												"USE_RESET_COSTUME_ATTR",
//#ifdef ELEMENT_SPELL_WORLDARD
												"USE_ELEMENT_UPGRADE",
												"USE_ELEMENT_DOWNGRADE",
												"USE_ELEMENT_CHANGE",
//#endif
//#ifdef __AURA_SYSTEM__
												"USE_PUT_INTO_AURA_SOCKET",
//#endif
//#ifdef USE_BOOST_POTIONS
												"USE_SPECIAL_BOOST",
//#endif
												"USE_ADD_BOOSTER_ATTR",
												"USE_CHANGE_BOOSTER_ATTR",
												"USE_ADD_BOOSTER_TIME",
//#ifdef USE_CRYSTAL_SYSTEM
												"USE_ADD_ATTR_CRYSTAL",
												"USE_CHANGE_ATTR_CRYSTAL",
												"USE_RECHARGE_CRYSTAL",
//#endif
//#ifdef ENABLE_LEGENDARY_METIN_STONE
												"USE_LEGENDARY_STONE",
//#endif
												// Must stay index-aligned with EM2UseSubTypes::USE_BORDER_BRUSH (45).
												"USE_BORDER_BRUSH",
												// Must stay index-aligned with USE_ADD/CHANGE_REAL_TIME_ATTRIBUTE (46/47).
												"USE_ADD_REAL_TIME_ATTRIBUTE",
												"USE_CHANGE_REAL_TIME_ATTRIBUTE",
												"USE_REMOVE_REAL_TIME_ATTRIBUTE",
												"USE_STICKER",
												"USE_STICKER_REMOVER",
												"USE_REMOTE_NPC",
};

inline std::string arM2ItemFlag[] = {
										"ITEM_TUNABLE",
										"ITEM_SAVE",
										"ITEM_STACKABLE",
										"COUNT_PER_1GOLD",
										"ITEM_SLOW_QUERY",
										"ITEM_UNUSED01",
										"ITEM_UNIQUE",
										"ITEM_MAKECOUNT",
										"ITEM_IRREMOVABLE",
										"CONFIRM_WHEN_USE",
										"QUEST_USE",
										"QUEST_USE_MULTIPLE",
										"QUEST_GIVE",
										"LOG",
										"ITEM_APPLICABLE",
//#ifdef USE_ITEM_FLAG_TIME_STACKABLE
										"ITEM_TIME_STACKABLE",
//#endif
										"ITEM_FLAG_CI_BOOK",
										"ITEM_FLAG_CI_UPGRADE",
										"ITEM_FLAG_CI_STONE",
										"ITEM_FLAG_CI_USE",
										"ITEM_FLAG_CI_COSTUME",
										"ITEM_FLAG_CI_CHEST",
};

inline std::string arM2ItemAntiFlag[] = {
											"ANTI_FEMALE",
											"ANTI_MALE",
											"ANTI_WARRIOR",
											"ANTI_ASSASSIN",
											"ANTI_SURA",
											"ANTI_SHAMAN",
											"ANTI_GET",
											"ANTI_DROP",
											"ANTI_SELL",
											"ANTI_EMPIRE_A",
											"ANTI_EMPIRE_B",
											"ANTI_EMPIRE_C",
											"ANTI_SAVE",
											"ANTI_GIVE",
											"ANTI_PKDROP",
											"ANTI_STACK",
											"ANTI_MYSHOP",
											"ANTI_SAFEBOX",
//#ifdef ENABLE_WOLFMAN_CHARACTER
											"ANTI_WOLFMAN",
//#endif
//#ifdef __SOULBINDING_SYSTEM__
											"ANTI_BIND",
//#endif
};

#endif // SHARE_CONSTANTS_HPP
