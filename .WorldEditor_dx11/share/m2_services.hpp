#ifndef SHARE_SERVICES_HPP
#define SHARE_SERVICES_HPP

#if VSTD_HAS_PRAGMA_ONCE
#pragma once
#endif

//////////////////////////////////////////////////////////////////////////
/// Server & Client //////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
#define USE_BOOST_POTIONS												// 
#define USE_ITEM_FLAG_TIME_STACKABLE									// @USE_BOOST_POTIONS
#define USE_MARK_ATLAS_BINARY											// 
#define USE_BOSS_MARK_ON_ATLAS											// 

#ifndef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
#define ENABLE_DUNGEON_BOSS_ICON_IN_MAP
#endif

#if !defined(USE_MARK_ATLAS_BINARY) || defined(ENABLE_DUNGEON_BOSS_ICON_IN_MAP)
#define M2_USE_NPC_POSITION_PACKET
#endif
#define USE_DUNGEON_COOLDOWN_MANAGER									// 
#define USE_PASSIVE_ABILITY_TAMER										// 
#define USE_CRYSTAL_SYSTEM												// 
#define USE_BUGFIX_BOUQUET_ATTACKING									// 
#define USE_DROP_AFFECT_BONUSES											// 
#define USE_PREMIUM_AFFECT												// 
#define USE_DAY_CHANGE_MGR												// 
#define USE_AUTOMATIC_HUNTING_RENEWED									// @USE_DAY_CHANGE_MGR
#define USE_AUTOMATIC_HUNTING_USE_SKILLS_RENEWED						// 
#define USE_BL_67_ATTR_RENEWED											// 
#define USE_BRAVE_CAPE_RENEWED											// 
#define ENABLE_PLAYTIME_ICON											// Playtime rank icon on nametag + rank window
#define __PLAYTIME_GRADE__												// @ENABLE_PLAYTIME_ICON - AffectShower + bonuses
#define __ARENA_LEAGUE__												// Arena League System (LoL-style ranked)




//////////////////////////////////////////////////////////////////////////
/// Server ///////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
#ifndef ENABLE_WARP_KEY
#define ENABLE_WARP_KEY
#endif
#define USE_REWARD_AT_START												// 




//////////////////////////////////////////////////////////////////////////
/// Client ///////////////////////////////////////////////////////////////
//////////////////////////////////////////////////////////////////////////
#ifndef APP_NAME
#define APP_NAME "Aetherum"
#endif
//#define USE_EFFECTS_LOD                                                 // 
#define USE_EXPANDED_ITEM_REFRESH                                       // 
#define USE_CAPTCHA_SYSTEM                                              // 
#define __SCALE_DAMAGE__                                                // 
#define USE_CLIP_MASK                                                   // 
#define USE_OFFLINESHOP_SEARCH_V2                                       // @dep: USE_CLIP_MASK
#define USE_OFFLINESHOP_FIXES                                           // 
#define USE_DELAY_MGR													// 
#define USE_CHEQUE_CURRENCY												// 
#ifdef USE_CHEQUE_CURRENCY												// 
#define USE_CURRENCY_EXCHANGE											// @USE_DELAY_MGR
#endif
#define USE_BUGFIX_DS_REFINE_STRENGTH									// 
//#define USE_EFFECTS_LOD                                               // LOD culling for distant effects (disabled — increases frame time)
//#define ENABLE_EFFECT_RENDER_CAP                                      // Effect render cap (disabled — sorting overhead + stutter)
#define ENABLE_SSE2_GRANNY_DEFORM										// SSE2-optimized Granny mesh skinning (~2-4x faster)
#define ENABLE_TEXTURE_CACHE											// LRU texture cache (256MB) — reduces stutter on map change
#define ENABLE_BUFFER_POOL												// Reusable buffer pool for file I/O
#endif // SHARE_SERVICES_HPP
