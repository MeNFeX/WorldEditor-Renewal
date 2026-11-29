#pragma once

//////////////////////////////////////////////////////////////////////////
// ### Development Mode ###
// When enabled, client searches for files in local folders FIRST before packs
// This allows live editing of Python/resource files without recompiling packs
//#define DEV_MODE	// ENABLED - comment to disable

//////////////////////////////////////////////////////////////////////////
// ### GM Panel - Game Master Administration Panel ###
// Opens with F10 key for administrators
#define GM_PANEL

//////////////////////////////////////////////////////////////////////////
// ### Teleport GUI System ###
// Opens with F10 key - interactive map teleport system
#define __TELEPORT_GUI__

//////////////////////////////////////////////////////////////////////////
// ### Default Ymir Macros ###

//#define ENABLE_NEW_GAMEOPTION
#define ENABLE_ADVANCED_GAME_OPTIONS
#define ENABLE_COLOR_SLOT_ITEM
#define ENABLE_ITEM_STICKER_SYSTEM
#define ENABLE_FLY_MOUNT			// Mount-uri zburatoare (server decide eligibilitatea din fly_mount.txt)
#define ENABLE_BELT_RENEWAL
#define ENABLE_SAVE_LAST_WINDOW_POSITION
#define ENABLE_UI_SCALE					// UI Scale (2K/4K) - Origins-style logical viewport
//#define ENABLE_UI_SCALE_DEBUG			// TraceError detaliat pentru UI Scale / resize / select (reactivare la nevoie)
#define __RENEWAL_NOTICE__
#define __RENEWAL_ADMIN_CHAT__
#define GUILD_RANK_SYSTEM
#define ENABLE_SHOW_LIDER_AND_GENERAL_GUILD // __Show_Leader_Coleader_Guild_System__
#define ENABLE_SHOW_LIDER_AND_GENERAL_GUILD_VALUE1 "Leader - " // __Show_Leader_Coleader_Guild_System__
#define ENABLE_SHOW_LIDER_AND_GENERAL_GUILD_VALUE2 "Co-Leader - " // __Show_Leader_Coleader_Guild_System__
#define ENABLE_ARENA_MATCH
#define __ARENA_LEAGUE__
#define ENABLE_WHISPER_COUNTER
#define ENABLE_NEW_WHISPER_MESSENGER
#define ENABLE_FIX_EFFECT_MOVEMENT
#define ENABLE_STABLE_PC_TEXTTAIL_HEIGHT
#define ENABLE_FIX_GUILD_NONAME
#define ENABLE_TEXT_LEVEL_REFRESH
#define ENABLE_GET_PARTY_LEVEL
#define ENABLE_RAINBOW_WEAPON_TRACE
#define ENABLE_NEW_STONE_DETACH
#define REFRESH_MONEY_SLEEP
#define ENABLE_UI_DEBUGGER

#define ENABLE_KEYCHANGE_SYSTEM /*
* Trebuie adaptat si la noile siteme daca e nevoie
* https://metin2.forum/system-setari-tastatura-t807.html
* Author: Owsap
*/

/*		Discord - Defines		*/
/*	https://discord.com/developers/applications	*/
#define ENABLE_MAILBOX

#define ENABLE_AET_AC

#define ENABLE_FAST_MOB_MOVE_SPEED

#define __BL_BATTLE_ROYALE__
#define ENABLE_AFK_SYSTEM

// Out of combat: daca nu ai atacat / nu ai primit damage / nu te-ai miscat 2 minute,
// durata rouă / boost potions / crystal / skill tree se opreste (nu se sterg affect-urile).
// Nu e legat inca de ENABLE_AFK_SYSTEM; se leaga dupa ce pauza e functionala.
#define ENABLE_OUT_OF_COMBAT_TIMER_PAUSE
#ifdef ENABLE_OUT_OF_COMBAT_TIMER_PAUSE
	#define OUT_OF_COMBAT_TIMER_PAUSE_SECONDS	120
#endif
#define __BL_MINIMAP_SMOOTH_ZOOM__
#define __BL_HIT__
#define __BL_SLOT_TIME_INFO__
#define __BL_HYPERLINK_ITEM_ICON__
#define __BL_WINDOW_AUTO_HIDE__
#define ENABLE_SLOT_TOOLTIP					// Slot Tooltip (tooltip for empty slots)
#define ENABLE_GLASS_TOOLTIP				// Frosted-glass item tooltips (backdrop blur)
#define __BL_STONE_DOOR__
#define __BL_EVENT_STONE_SHAPE_CHANGE__
#define __BL_FOG_FIX__
#define ENABLE_MINIMAP_TELEPORT				// Teleport to a Location Via Minimap

#define ENABLE_STANDING_MOUNT				// Hoverboard/Surfboard mount with attack support
#ifdef ENABLE_STANDING_MOUNT
	#define SURFBOARD_1 40003
	#define SURFBOARD_2 40004
	#define SURFBOARD_3 40005
	#define IS_SURFBOARD(vnum) ((vnum) == SURFBOARD_1 || (vnum) == SURFBOARD_2 || (vnum) == SURFBOARD_3)
#endif

#define ENABLE_FONT_SELECT				// Font Selection System (Default/Arial/Verdana)

#define ENABLE_LOCK_ATTR
#define ENABLE_CHANGE_BONUS_NEW
#define ENABLE_COPY_ATTR_ITEM
#define ENABLE_STACK_ATTR
#	define ENABLE_MINI_GAME_CATCH_KING					// Schnapp den K�nig
#define ENABLE_VOTE4BUFF
#define ENABLE_DISCORD_RPC
#ifdef ENABLE_DISCORD_RPC
#define DISCORD_CLIENT_ID 0
#define DISCORD_IMAGE_KEY "dracarys_image"
#define DISCORD_HOMEPAGE_LINK "dracarys.work"
#endif
/*		Discord - Defines		*/

#define RENEWAL_MISSION_BOOKS
#define ENABLE_MESSENGER_BLOCK
#define ENABLE_FRIENDLIST_DETAILS

// #define ENABLE_GEM_SYSTEM
#define ENABLE_CLIENT_OPTIMIZATION
#define ENABLE_TEXTURE_CACHE
// Deferred GPU upload: OnLoad keeps CPU bytes; Update drains a priority queue.
// World materials use EnsureTextureReady(false). UI ImageInstance SetImagePointer
// forces sync so SetSize/hitboxes stay valid (login clickable).
#define ENABLE_TEXTURE_STREAMING
#ifndef TEXTURE_STREAM_BUDGET_MS
#define TEXTURE_STREAM_BUDGET_MS 3
#endif
#ifndef TEXTURE_STREAM_MAX_UPLOADS
#define TEXTURE_STREAM_MAX_UPLOADS 6
#endif
#define ENABLE_RESOURCE_PRELOAD_LISTS
#ifndef RESOURCE_PRELOAD_BUDGET_MS
#define RESOURCE_PRELOAD_BUDGET_MS 16
#endif
#ifndef RESOURCE_PRELOAD_MAX_LOADS
#define RESOURCE_PRELOAD_MAX_LOADS 24
#endif
#define ENABLE_MAP_OBJECT_OPTIMIZATION //test
#define MAP_OBJECT_DIST_MIN		4096.0f
#define MAP_OBJECT_DIST_MAX		40000.0f
#define MAP_OBJECT_DIST_DEFAULT	25600.0f
// Color-pass hard cull MUST sit past fog end — otherwise props/trees pop "dintr-o bucata".
#ifndef MAP_PROP_COLOR_CULL_DIST
#define MAP_PROP_COLOR_CULL_DIST	34000.0f
#endif
// Trees: hard cull after fog; Low still keeps a long soft band via fog.
#ifndef MAP_TREE_COLOR_CULL_DIST
#define MAP_TREE_COLOR_CULL_DIST	32000.0f
#endif
#ifndef MAP_TREE_COLOR_CULL_DIST_LOW
#define MAP_TREE_COLOR_CULL_DIST_LOW	28000.0f
#endif
// Fade starts at this fraction of cull dist (draw continues; fog + LOD dissolve).
#ifndef MAP_COLOR_CULL_FADE_START_RATIO
#define MAP_COLOR_CULL_FADE_START_RATIO	0.52f
#endif
#ifndef MAP_TERRAIN_FAR_DIST_LOW
#define MAP_TERRAIN_FAR_DIST_LOW	32000.0f
#endif
#ifndef MAP_TERRAIN_FAR_DIST_HIGH
#define MAP_TERRAIN_FAR_DIST_HIGH	34000.0f
#endif
// Map FX density Update stagger thresholds (still Show/Render — never Hide for load).
#ifndef MAP_FX_DENSITY_STAGGER_MED
#define MAP_FX_DENSITY_STAGGER_MED	100
#endif
#ifndef MAP_FX_DENSITY_STAGGER_HIGH
#define MAP_FX_DENSITY_STAGGER_HIGH	200
#endif
// Cap first-hit EnsureStaticDeformCached bursts when many props enter the frustum at once.
#ifndef MAP_PROP_NEW_DEFORM_PER_FRAME
#define MAP_PROP_NEW_DEFORM_PER_FRAME	10
#endif
// PC-blocker ray range (camera→player transparency). Wide zoom used to RangeTest the whole city.
#ifndef MAP_PC_BLOCKER_RANGE_MAX
#define MAP_PC_BLOCKER_RANGE_MAX	5500.0f
#endif
// Map park/resume across warps (skip full LoadMap on return). Fixed: detach
// restore candidate before park (MAX=1 UAF), unregister cull + park veg, force
// height-cache/sector remount, FOV reset after cache hit.
#define ENABLE_MAP_INSTANCE_CACHE
#ifdef ENABLE_MAP_INSTANCE_CACHE
#	define MAP_INSTANCE_CACHE_MAX		3
#endif
#define ENABLE_EXCHANGE_LOG
#define ENABLE_USER_REPORT_SYSTEM
// #define ENABLE_FISH_GAME
#define ENABLE_FISHING_GAME
#define ENABLE_BLACKJACK_GAME
#define ENABLE_FISH_EVENT
#define ENABLE_MINIGAME_BNW
#define ENABLE_SPECIAL_CARDS_EVENT
#define ENABLE_MINIGAME_WORLDCUP
#define ENABLE_MINIGAME_EASTER_CUPS
#define ENABLE_MINIGAME_SUMMER_SCOOPS
#define ENABLE_MINIGAME_DICE_EVENT

#define ENABLE_ULTIMATE_REGEN
#define ENABLE_TRACK_WINDOW
#define ENABLE_TRACK_FARM
#define ENABLE_MELEY_LAIR_DUNGEON
#ifdef ENABLE_MELEY_LAIR_DUNGEON
	#define MELEY_LAIR_DUNGEON_STATUE 6230
#endif
#define ENABLE_ZODIAC_MISSION
#define ENABLE_MOUNT_SKIN
// #define ENABLE_DISCORD_STUFF
#define ENABLE_GRAPHIC_ON_OFF
#define ENABLE_SPECIAL_COSTUME_ATTR
#define LOCALE_SERVICE_EUROPE
#define ENABLE_COSTUME_SYSTEM
#define ENABLE_ENERGY_SYSTEM
#define ENABLE_DRAGON_SOUL_SYSTEM
#define ENABLE_NEW_EQUIPMENT_SYSTEM
#define ENABLE_DEFENSAWESHIP
#define CLOSE_ATTACK_DEFENSE_DECREASE_VALUE

// #define ENABLE_ANIMATED_WINDOW // DISABLED - replaced by ENABLE_WINDOW_ANIMATION
#define ENABLE_QUEST_PAGE_SCROLLING


#define __AUTO_QUQUE_ATTACK__
#define ENABLE_METIN_QUEUE_AREA_SELECTION // CTRL+drag selection for Metin Queue
#define VOTE_BUFF_RENEWAL

#define ENABLE_NEW_DETAILS_GUI
#define ENABLE_ANTI_EXP
#define ENABLE_BADGE_NOTIFICATION_MANAGER	// New notifications for the game.

#define ENABLE_SELECT_DAMAGE_TYPE			// Damage type selection (normal, dotted, with letters)
#define ENABLE_DAMAGE_TARGET_MODE			// Damage display: single target vs all targets hit
#define ENABLE_DAMAGE_PRINT_IMPROVE
#define ENABLE_LOADING_WINDOW_RENEWAL
#define ENABLE_EMOJI_SYSTEM
#define ENABLE_HIDE_TOOLTIP_EMOJI
#define ENABLE_EVENT_MANAGER		// Loading screen option (static vs animated)
#define ENABLE_WINDOW_ANIMATION		// Window Animation
#define ENABLE_WINDOW_RESIZE		// Dynamic UI resize + maximize windowed (Origins-style)
#ifdef ENABLE_WINDOW_RESIZE
#define ENABLE_WINDOW_START_CENTER_FRATELLO	// Start windowed fit pe work-area (fara taskbar overlap)
#endif
#define ENABLE_ANIMATION_SELECT		// Change Animation Window
#define ENABLE_HIDE_HIGHLIGHT		// Toggle new item highlight effect in inventory
#define ENABLE_HIGHLIGHT_SYSTEM		// Highlight system for new items
#define ENABLE_MOVIEMODE_CAMERA		// Free camera mode for GM (F11)

#define ENABLE_ENTITY_OUTLINE
#ifdef ENABLE_ENTITY_OUTLINE
	#define OUTLINE_COLOR_TARGET	D3DCOLOR_ARGB(180, 255, 210, 60)
	#define OUTLINE_COLOR_ENEMY		D3DCOLOR_ARGB(150, 0, 255, 0)
	#define OUTLINE_COLOR_STONE		D3DCOLOR_ARGB(150, 255, 200, 0)
	#define OUTLINE_COLOR_BOSS		D3DCOLOR_ARGB(150, 255, 0, 200)
	// Metin queue area-select preview (CTRL+drag add / CTRL+SHIFT+drag remove)
	#define OUTLINE_COLOR_METIN_QUEUE_ADD		D3DCOLOR_ARGB(200, 80, 180, 255)
	#define OUTLINE_COLOR_METIN_QUEUE_REMOVE	D3DCOLOR_ARGB(200, 255, 55, 45)
	#define OUTLINE_SCALE_TARGET	1.0f
	#define OUTLINE_SCALE_ENEMY		1.0f
	#define OUTLINE_SCALE_STONE		1.1f
	#define OUTLINE_SCALE_BOSS		1.1f
	#define OUTLINE_SCALE_METIN_QUEUE	1.15f
	#define OUTLINE_GLOW_BLUR_PASSES	1
	#define OUTLINE_GLOW_SPREAD		2.5f
	#define OUTLINE_MAX_DISTANCE_SQ	(3000.0f * 3000.0f)
	// F1: was 15 — each outline = mesh + 2*blurPasses fullscreen; keep small hard cap
	#define OUTLINE_MAX_COUNT		3
#endif

#define ENABLE_NPC_WEAR_ITEM
#define ENABLE_RENDER_TARGET

#define ENABLE_WIKI

#define ENABLE_AUTO_SELECT_SKILL
#define ENABLE_ITEMSHOP
#ifdef ENABLE_ITEMSHOP
#define USE_ITEMSHOP_RENEWED
#endif
#define ENABLE_EVENT_MANAGER
#define ENABLE_EVENT_CALENDAR_MANAGER
#define ENABLE_DRAGONSOUL_THINGS

#define ENABLE_EMOTICONS
#define ENABLE_DS_GRADE_MYTH
#define DISABLE_OLD_MINUS
#define ENABLE_CHANNEL_CHANGE
#define FAST_CH_TELEPORT
// #define ENABLE_CHANNEL_WARP_DEBUG  // loading/login/warp debug -> loading_flow_debug.log (client folder)
#define ENABLE_HANG_WATCHDOG		// Not Responding detector -> logs/hang_watchdog.log (+ TraceError)

// F0 baseline (optimizare FPS): profilare pe-frame + raport in profile\render_profile_*.txt
// GM Panel → Render Profile Start/Stop, sau Ctrl+F6. Overlay: F6 / F9 (gfx perf).
// Oprește după ce ai baseline pe scenele A/C/D (cost CPU extra în build-ul de măsură).
#define ENABLE_RENDER_PROFILE
// #define ENABLE_REMOTERY  // disabled: rmt_CreateGlobalInstance AV on x64 startup

#ifdef ENABLE_RENDER_PROFILE
	#define ENABLE_RENDER_PROFILE_TEXT_OUTPUT
	#define ENABLE_RENDER_PROFILE_RAW
#endif

#define ENABLE_FAST_LOGIN

#define ENABLE_NEW_NAME_ITEM
#define ENABLE_NEW_PET_SYSTEM
#define ENABLE_BATTLEPASS
#define ENABLE_SKILL_TREE
#define NEW_WORD_BOSS_SYSTEM

#define __CHAT_SETTINGS__

#define ENABLE_BIOLOG
#define ENABLE_OVERPOWER_PASSIVE_SKILL
#define PVM_DMG_BALANCE

// RGB Animated Name for Game Masters (color cycling + movement animation)
//\\\\#define RGB_ANIMATED_NAME

#define ENABLE_MULTILANGUAGE_SYSTEM
#define NEW_BONUS

// Windows title bar dark mode (follows system AppsUseLightTheme)
#define ENABLE_WIN_DARKMODE

//////////////////////////////////////////////////////////////////////////
// DirectX 11 only — DX9 paths removed. HLSL lives in pack root (shaders/*.hlsl).
// Runtime cache: client-test/cache/shaders/shader_N_*.cso
// Runtime: d3dcompiler_47.dll (x86) next to gameclient.exe
//////////////////////////////////////////////////////////////////////////
#define USE_D3D11

#define ENABLE_MSAA
#define MSAA_DEFAULT_SAMPLE_COUNT 2
// Cap default; runtime uses CGraphicBase::ms_iMSAALevel (0=off,1=2x,2=4x,3=8x)

#define ENABLE_BLOOM
#define BLOOM_DEFAULT_THRESHOLD 0.8f
#define BLOOM_DEFAULT_INTENSITY 1.0f

#define ENABLE_GODRAYS
#define ENABLE_SSAO
#define ENABLE_CELESTIAL_BODY
#define ENABLE_HEIGHT_FOG

#define MAX_LIGHTS 8
#define DX11_CSM_NUM_CASCADES 4
// CSM casters selected around the player (not the camera frustum) + bounds-aware
// building radius test. Comment out to restore the previous caster selection.
// Receive-side cascade skipping is toggled per shader with CSM_LAZY_RECEIVE (HLSL).
#define ENABLE_CSM_STABLE_CASTERS

// =============================================================================
// GR2 static object lighting/shadow investigation (buildings / walls / bridges)
// =============================================================================
// Test 1: force building-sized LOD controllers onto highest mesh. Compare 1 vs 0.
// NOTE: USE_MODELS_LOD is OFF in premake5.lua — outdoor buildings usually have
// a single GR2 (queue size 1), so this flag is a no-op for them until LOD GR2s
// are registered. Still useful if _lod_XX.gr2 registration is re-enabled.
#ifndef FORCE_HIGHEST_LOD_FOR_STATIC_OBJECTS
#define FORCE_HIGHEST_LOD_FOR_STATIC_OBJECTS 0
#endif
// Test 5: throttle-log look-at distance / LOD index / current vs highest MI for
// building controllers (m_fLODDistance > 5000). Watch OutputDebugString / console.
#ifndef DEBUG_GR2_STATIC_LOD_LOG
#define DEBUG_GR2_STATIC_LOD_LOG 0
#endif
// Test 4.5: set in mesh_ps.hlsl DEBUG_MESH_CSM_RECEIVE_MODE (0/1/2) — pack HLSL.
// Locale value is documentation only; HLSL has its own #ifndef default 0.
#ifndef DEBUG_MESH_CSM_RECEIVE_MODE
#define DEBUG_MESH_CSM_RECEIVE_MODE 0
#endif

// Cookie + cascade shadow passes (the per-frame redraw). Comment out to measure FPS without them.
#define ENABLE_DX11_SHADOW_RENDER

#define SHADOW_PROJECTION_SIZE          4500.0f
#define SHADOW_LIGHT_OFFSET             1250.0f
#define SHADOW_NEAR_PLANE               1.0f
#define SHADOW_FAR_PLANE                15000.0f
#define SHADOW_BIG_MAP_SIZE             5000.0f
#define SHADOW_LOCAL_MAP_SIZE           600.0f
#define SHADOW_OPACITY_DEFAULT          80.0f
#define SHADOW_LIGHT_DIR_X              1.732f
#define SHADOW_LIGHT_DIR_Z              (2.0f * 1.732f)

// Grafica JTX 1.7+ pe DX11. ACTIVAT — CSM 4-cascade înlocuiește complet AET2_DYNAMIC_LIGHT din DX9.
// GPU grass, water reflections, custom vegetation, wind, death camera și restul subsistemelor active.
#define AETHERUM2_SYSTEM_GRAFIC
#ifdef AETHERUM2_SYSTEM_GRAFIC
	#define AET2_GPU_LEAF
	#define AET2_GPU_WIND
	#define AET2_TREE_DYNAMIC_LIGHT
	#define AET2_DEATH_CAMERA
	#define AET2_WATER_REFLECTION
	#define AET2_UNDERWATER_CAMERA
	#define AET2_GRASS_GPU
	#define AET2_CUSTOM_VEGETATION
	#define AET2_BLOOD_EFFECT
	#define AET2_TRANSPARENCY_BUILDING_FIX
	// AET2_MODEL_SHADER — DX9 Diamas FX only; mesh DX11 folosește mesh_skinned (nu se activează)
	// AET2_DYNAMIC_LIGHT — DX9 depth-pass; pe DX11 = CSM 4 cascade (înlocuit complet de ShaderManager)
	// AET2_FIX_MEMORY_SPEEDTREE — DEZACTIVAT: incompatibil cu DX11 SpeedTree raw pointers
#endif

// ### Default Ymir Macros ###
//////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////
// ### New From LocaleInc ###
#define ENABLE_PACK_GET_CHECK
//#define ENABLE_CANSEEHIDDENTHING_FOR_GM

#define ENABLE_PLAYER_PER_ACCOUNT5
#define ENABLE_LEVEL_IN_TRADE
#define ENABLE_DICE_SYSTEM
#define ENABLE_EXTEND_INVEN_SYSTEM
#define ENABLE_LVL115_ARMOR_EFFECT
#define ENABLE_STONEMINIMAP
// #define __BL_67_ATTR__

#define WJ_SHOW_MOB_INFO
#ifdef WJ_SHOW_MOB_INFO
#define ENABLE_SHOW_MOBAIFLAG
#define ENABLE_SHOW_MOBLEVEL
#endif

//#define ENABLE_ENVIRONMENT_EFFECT_OPTION
//#define WJ_COMBAT_ZONE
//#define WJ_COMBAT_ZONE_HIDE_INFO_USER // Disable if you want for people can see names of players, align, level in map, target, minimap name etc.

//#define ENABLE_OFFLINE_SHOP
#define ENABLE_HIGHLIGHT_SYSTEM 
#define ENABLE_SOULBIND_SYSTEM
// ### New From LocaleInc ###
//////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////
// ### From GameLib ###
//#define ENABLE_WOLFMAN_CHARACTER

#define dracaryS_DUNGEON_LIB
#define ENABLE_SIMPLE_REFINED_EFFECT_CHECK

// #define ENABLE_MAGIC_REDUCTION_SYSTEM
#define ENABLE_MOUNT_COSTUME_SYSTEM
#define ENABLE_WEAPON_COSTUME_SYSTEM
// ### From GameLib ###
#define ENABLE_SEND_TARGET_INFO
#ifdef ENABLE_SEND_TARGET_INFO
#define ENABLE_SEND_TARGET_INFO_EXTENDED
#endif
#define ENABLE_EXTENDED_ITEMNAME_ON_GROUND
#define NAMECOLOR_BOSS_CLIENT
//#define NEW_PET_SYSTEM
#define ENABLE_SASH_SYSTEM
#define ENABLE_WHISPER_FLASHING
#define RACE_HEIGHT
//#define START_WITH_ARGUMENT
#define ENABLE_REFINE_RENEWAL
#define ENABLE_MANAGER_BANK_SYSTEM
#define ENABLE_SPECIAL_STORAGE
#define ENABLE_SHOW_CHEST_DROP
#define ENABLE_WARP_KEY			// Secure cross-channel warp (anti-dupe)
#define ENABLE_SEPARATE_AUTH_MASTER	// Auth + Master session login
#define ENABLE_DROPINFO_REWORK
#ifndef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
#define ENABLE_DUNGEON_BOSS_ICON_IN_MAP
#endif
#define WJ_ENABLE_TRADABLE_ICON
//#define ENABLE_SUPPORT_SYSTEM
#define ENABLE_MULTI_TEXTLINE
//////////////////////////////////////////////////////////////////////////
#define ENABLE_CALENDAR_SYSTEM
#define LINK_IN_CHAT //testing
#define HIDE_OBJECTS
// #define ENABLE_DUNGEON_INFO
#define VERSION_162_ENABLED
#define ENABLE_FULL_YANG
#define ENABLE_DRAGON_SOUL_CHANGE_BONUS_WORLDARD
#define ENABLE_NEW_EVENTS
#ifdef ENABLE_NEW_EVENTS
	#define ENABLE_KINGDOMS_WAR
#endif

#define ENABLE_AUTOMATIC_PICK_UP_SYSTEM
#define ENABLE_HIDE_COSTUME_SYSTEM
#define ENABLE_HIDE_COSTUME_SYSTEM_ACCE
#define ENABLE_HIDE_COSTUME_SYSTEM_WEAPON_COSTUME
#define ENABLE_NEW_BONUS_WORLDARD
//#define ENABLE_AUTOMATIC_HUNTING_SYSTEM // OLD System - DO NOT USE (using __AUTO_HUNT__ instead)
#define ENABLE_NEW_TARGET_UI
//////////////////////////////////////////////////////////////////////////
#define LSS_SECURITY_KEY		"1234abcd5678efgh"
//////////////////////////////////////////////////////////////////////////


#define ENABLE_DROP_ITEM_WORLDARD
#define ENABLE_CUBE_RENEWAL_WORLDARD
#define ENABLE_MOB_SCALE_SYSTEM
// #define ENABLE_SWITCHBOT_WORLDARD
#define ELEMENT_NEW_BONUSES
#define ENABLE_MINIMAP_WHITEMARK_NEW
#define ENABLE_QUIVER_SYSTEM
#define __ENABLE_SHAMAN_ATTACK_FIX__
// #define ENABLE_DISCORD_RPC
#define ENABLE_SHINING_SYSTEM			// Enable/Disable ITEM_SHINING
// Timed attribute bonuses on ITEM_SHINING (weapon/armor). Adapted from Origins ENABLE_REAL_TIME_ATTRIBUTE.
#define ENABLE_REAL_TIME_ATTRIBUTE
#define ADD_NEW_BONUS_INTO_COSTUME
#define ENABLE_NEW_RINGS
// #define ENABLE_MAINTENANCE_SYSTEM // Disabled - using __SHUTDOWN__ instead
#define __SHUTDOWN__
// #define ENABLE_GOD_RAYS_SHADER																								// WIP – god rays disabled for now (re-enable later)
#define ENABLE_SETTING_COLOR																								// Color Settings Shader (Brightness, Saturation, Contrast, Hue, Vibrance, Sharpness)
#define ENABLE_SASH_COSTUME_SYSTEM
#define RENEWAL_DEAD_PACKET
#define ENABLE_DSS_ACTIVE_EFFECT_BUTTON // Enable dragon soul effect button when enabled
//#define BATTLEPASS_WORLDARD
#define ENABLE_EQUIPMENT_CHANGER
#define ENABLE_INVENTORY_VIEWER
#define ENABLE_MAILBOX
//#define TOURNAMENT_PVP_SYSTEM

//Installed systems
#define ITEM_TALISMAN_EQUIPMENT
#define ELEMENT_TARGET
#define ENABLE_78_SKILLS

// if you want use SetMouseWheelScrollEvent or you want use mouse wheel to move the scrollbar
#define ENABLE_MOUSEWHEEL_EVENT
#define ENABLE_MULTI_FARM_BLOCK
#define ENABLE_OBJ_SCALLING

#define ENABLE_MOBS_WITHOUT_COLLISIONS
#define __RENEWAL_BRAVE_CAPE__
#define ENABLE_SELL_ITEM
#define ENABLE_VIEW_TARGET_PLAYER_HP
#define ENABLE_VIEW_TARGET_DECIMAL_HP
#define ENABLE_TARGET_PING
//#define ENABLE_RANKING
#define ENABLE_GAME_STATISTICS
#define __BUFFI_SUPPORT__
#ifdef __BUFFI_SUPPORT__
	#define __BUFFI_SHINING__
#endif
#define __SKILL_COSTUME__
#ifdef __SKILL_COSTUME__
	#define SKILL_COSTUME_EFFECT_COUNT 1		// Number of skill skin variants (skin_1, skin_2, etc.)
#endif
#define ENABLE_NEWEQ
#define ENABLE_DS_SET_RENEWAL // Renewal Alchemy Set
#define ENABLE_NO_COLLISION
#define ENABLE_NEW_EXCHANGE_WINDOW
// Dungeon system — trebuie sa fie identic cu server CommonDefines.h
#define __DUNGEON_INFO__
#ifdef __DUNGEON_INFO__
	#define __DUNGEON_SEARCH__
	#define __DUNGEON_RUNTIME_ENGINE__
#endif
#define __ACHIEVEMENT__
#ifdef __ACHIEVEMENT__
enum
{
	ACHIEVEMENT_BONUS_SLOT_MAX_NUM = 2,
	ACHIEVEMENT_CUSTOM_TITLE_MAX_LEN = 24,
	ACHIEVEMENT_CUSTOM_TITLE_TICKET = 50157,
};
#endif
#define ENABLE_CASUAL_MODE_SYSTEM
#define ENABLE_DAILY_DELIVERY_SYSTEM
// #define ENABLE_DUNGEON_INFO   // UI tabel vechi (uitabledungeon) — separat de track
#define INSIDE_RENDER
#define __AUTO_SKILL_READER__
#define ENABLE_ATLASINFO_FROM_ROOT

// Systems by @JaZ
#define ENABLE_YOHARA_SYSTEM
#ifdef ENABLE_YOHARA_SYSTEM
#	define ENABLE_YOHARA_PROTO_EXT			// sungma-exp
#	define ENABLE_REFINE_OVER_9				// Possible Refine over +9 [+15]
#	define ENABLE_LVL96_ARMOR_EFFECT		// Official High Armor Effect
#	define ENABLE_LVL96_WEAPON_EFFECT		// Official High Weapon Effect

// Dungeons
// #	define ENABLE_QUEEN_NETHIS
#endif
#define NEW_SELECT_CHARACTER
#define ENABLE_AFFECT_BUFF_REMOVE

#define ENABLE_PERFECT_BUFF
#define RENEWAL_HWID_BLOCK
//#define __AUTO_HUNT__
#define __ROULETTE__
#define __SPIN_WHEEL__

#define ENABLE_IKASHOP_RENEWAL
#ifdef ENABLE_IKASHOP_RENEWAL
#define USE_IKASHOP_UI_RENEWED
#endif
#define ENABLE_IKASHOP_ENTITIES
#define EXTEND_IKASHOP_PRO
#define EXTEND_IKASHOP_ULTIMATE
#define ENABLE_LARGE_DYNAMIC_PACKETS

#define __ENABLE_STEALTH_FIX__
#define STONE_SCALE
#define BOSS_SCALE_SYSTEM
#define ENABLE_SUNG_MAHI_TOWER
#define ENABLE_AURA_SYSTEM
#ifdef ENABLE_AURA_SYSTEM
#define USE_AURA_SYSTEM_RENEWED
#endif
#define ENABLE_GAME_OPTION_ESCAPE
#define ENABLE_PITTY_REFINE
#define ENABLE_BUY_WITH_ITEM
#ifdef ENABLE_BUY_WITH_ITEM
#define MAX_SHOP_PRICES 10
#endif
#define ENABLE_ACCUMULATE_DAMAGE_DISPLAY

#define ENABLE_SWITCHBOT
#define ENABLE_SWITCHBOT_RENEWAL
#define __NEW_SET_BONUS__
#define ENABLE_QUEST_RENEWAL

#define ENABLE_WHISPER_CLOSE_SHORTCUT
#define ENABLE_ACCE_ABSORBED_ITEM_PREVIEW
#define ENABLE_VOICE_CHAT
#ifdef ENABLE_VOICE_CHAT
#	define FLAC__NO_DLL
#endif

#define ENABLE_SHINING_TABLE_SYSTEM																// Shining Table

/* SPINU DEV */
#define ENABLE_RENEWAL_SHOPEX
#define ENABLE_REWARD_SYSTEM
//#define ENABLE_NEW_GUILD_SKILLS // dezactivat: skill-uri pasive vechi cu carti (50340+)
#define ENABLE_GUILD_HISTORY
#define ENABLE_GUILD_BUILDING
#define ENABLE_GUILD_MEMBER_LAST_PLAY
#define ENABLE_GUILD_MARK_PASS
#define ENABLE_GUILD_MARK_INSTANT_REFRESH
#define ENABLE_GUILD_PASSIVE_SYSTEM
#ifdef ENABLE_GUILD_PASSIVE_SYSTEM
#	define ENABLE_GUILD_PASSIVE_RESTRICTIONS
#	define ENABLE_GUILD_PASSIVE_TRANSFER_ITEM
#endif
#define ENABLE_SKILL_COLOR_SYSTEM
#define ENABLE_EFFECT_COLOR_SYSTEM
#define ENABLE_WEAPON_TRACE_COLOR_SYSTEM
#define ENABLE_CONFIG_MODULE
#define __GUILD_MEETING__
#define ENABLE_FIX_MOBS_LAG
#if defined(ENABLE_FIX_MOBS_LAG)
#define FIX_MOBS_LAG_FIX
#define ENABLE_CLIP_MASK
#define USE_CLIP_MASK	// Required for advanced game options slider/scroll rendering
// #define ENABLE_OVERLOAD_PROTECTION
#define ENABLE_OVERLOAD_PROTECTION
#endif


#define ENABLE_AURA_SKIN
// ON: specular_table for NPCs only (ActorInstanceData gates IsNPC). Enemies stay matte.
#define ENABLE_MONSTER_SPECULAR
#define ENABLE_PET_SKIN
#define ENABLE_ALIGNMENT_SYSTEM
#define __ORE_GAME_EVENT__
#define __STAGE_EVENT__
#define ENABLE_MINING_RENEWAL
#define ENABLE_EXTRA_APPLY_BONUS
#define ENABLE_INTROSELECT_EQUIP
#define CRAFTING_SYSTEM
#define ENABLE_HUNTING_SYSTEM
#define ENABLE_MULTIPLE_BUY_ITEMS
#ifdef ENABLE_MULTIPLE_BUY_ITEMS
#define MULTIPLE_BUY_MAX_COUNT 100
#else
#define MULTIPLE_BUY_MAX_COUNT 0
#endif
#define __GUILD_NAMECOLOR_SYSTEM__
#define ENABLE_AUTONAME_SYSTEM
#define ADVANCED_GUILD_WAR
#define LIDER_GUILD_PM
#define ENABLE_PVP_TOURNAMENT
#define ENABLE_PVP_CAMERA_MODE
#define REFERRAL_SYSTEM_REWORK

/* HORSE REWORK SYSTEM - by SPINU DEV */
#define ENABLE_HORSE_REWORK
#ifdef ENABLE_HORSE_REWORK
	#define HORSE_REWORK_MAX_LEVEL		30
#endif

/* FATAL FURY 5v5v5v5 SYSTEM  */
#define __FATAL_FURY__

// QuickSell System
#define QUICK_SELL_SYSTEM

// Preview Costume System
#define ENABLE_PREVIEW_COSTUME

// Costume Shop Renewal System
#define COSTUME_SHOP_RENEWAL

// Atlas Scale System
#define ENABLE_ATLAS_SCALE

// Patchnotes Window System
#define ENABLE_PATCHNOTE_WINDOW

// FPS & Ping Panel System
#define ENABLE_PINGTIME
#define ENABLE_FPS_BOARD

// Origins-style FPS cap (timer + g_fGameFPS + Advanced Options UI)
#define ENABLE_ORIGINS_FPS_SYSTEM
// Smooth third-person follow + mouse damp at uneven 30–45 FPS (no soft “drag” lag).
#ifndef ENABLE_CAMERA_MOTION_SMOOTH
#define ENABLE_CAMERA_MOTION_SMOOTH 1
#endif
#ifndef CAMERA_CENTER_SMOOTH_RATE
#define CAMERA_CENTER_SMOOTH_RATE 72.0f
#endif
#ifndef CAMERA_CENTER_SNAP_DIST
#define CAMERA_CENTER_SNAP_DIST 280.0f
#endif

// Auto Hunt System - dracaryS v3
#define __AUTO_HUNT__
#ifdef __AUTO_HUNT__
#define __AUTO_HUNT_DISABLE_COLLISION__
#endif

// Perfect Skill Set Bonus System - Bonus when all 6 active skills are Perfect Master (P)
#define ENABLE_PERFECT_SKILL_SET_BONUS

// Permanent Potion Set Bonus System - Bonus when all permanent potions (roua) are activated
#define ENABLE_BONUS_SET_POTIONS

// Legendary Metin Stone System - Scroll spawns personal metin stone with timer
#define ENABLE_LEGENDARY_METIN_STONE

// Ore vein nameplate timer ( "X min. Y sec.")
#define ENABLE_ORE_SELF_DESTROY_TIMER

// Saryong Story (Buch-System) - GLOBAL + SINGLE chapters, ranking, rewards
#define ENABLE_SARYONG_STORY

// Atlas CTRL+click auto-walk with A* (ATTR block/water + mdatr objects)
#define ENABLE_PATH_FINDING
//#define ENABLE_PATH_FINDING_DEBUG // confirmat: FAKE_2D_STAMP + REOPEN underpass; activeaza doar la debug

/* SPINU DEV */

// Debug Overlay - Allows viewing draw calls, FPS, VRAM, etc.
#define ENABLE_DEBUG_OVERLAY
#ifdef ENABLE_DEBUG_OVERLAY
	#define ENABLE_CHAR_COUNT
#endif

// Perf probes (per-frame QPC timing + 1 Hz files in logs/): char_update_probe,
// xform_probe, deform_probe, fx_probe, horse_probe, appear_probe, occlusion_probe,
// mob_update_probe, pet_pack_probe, rendergame_split, ui_hotspots, ui_toplevel,
// render_draw_cost (per-draw GPU timestamp capture). 0 = OFF for normal play/measure.
// Set to 1 only while profiling. The F9/F10 overlay keeps working either way.
#ifndef AMERIA_PERF_PROBES
#define AMERIA_PERF_PROBES 0
#endif
#if defined(ENABLE_DEBUG_OVERLAY) && AMERIA_PERF_PROBES
#define AMERIA_PROBES_ON 1
#endif


// =============================================================================
// DX11 PERFORMANCE / BATCHING (SPINU) — keep categories; do not dump dead OFF flags
// Target: 500+ PC/NPC/pet/mount @ ~60 FPS with full visuals (effects + TextTail)
// =============================================================================

// ---------------------------------------------------------------------------
// 1) SYSTEMS — culling / loading / shadow / entity stream
// ---------------------------------------------------------------------------
// Cull-by-hide OFF — FPS from cheaper deform/draw, not dropping people.
// #define ENABLE_FRUSTUM_CULLING
// #define ENABLE_CHAR_RENDER_LIMIT
// #define CHAR_RENDER_LIMIT_DEFAULT       0
// #define ENABLE_UPDATE_CULLING
#define UPDATE_CULLING_DISTANCE_FAR     15000.0f
#define UPDATE_CULLING_DISTANCE_MID     8000.0f
#define UPDATE_CULLING_FRAME_SKIP_FAR   8
#define UPDATE_CULLING_FRAME_SKIP_MID   4

#define ENABLE_SHADOW_RENDER_LIMIT
#define SHADOW_RENDER_LIMIT_DEFAULT     12

#define ENABLE_ENTITY_LOADING
#define ENABLE_ENTITY_PRELOADING
#ifndef ENTITY_RACE_PRELOAD_GAME
#define ENTITY_RACE_PRELOAD_GAME 8
#endif
#ifndef ENTITY_RACE_PRELOAD_GAME_GRACE
#define ENTITY_RACE_PRELOAD_GAME_GRACE 4
#endif
#ifndef ENTITY_RACE_PRELOAD_BUDGET_MS
#define ENTITY_RACE_PRELOAD_BUDGET_MS 6
#endif

#ifndef MAP_OBJECT_STREAM_BUDGET_MS
#define MAP_OBJECT_STREAM_BUDGET_MS 5
#endif
#ifndef MAP_OBJECT_STREAM_MAX_LOADS
#define MAP_OBJECT_STREAM_MAX_LOADS 3
#endif

#define ENABLE_MOB_STACK_NAME
#define ENABLE_MAP_PERFORMANCE

// Hide stones/FX/trees/grass/props well behind camera (movers keep walking).
#define ENABLE_HIDE_OBJECTS_BEHIND_CAMERA
// TextTail: skip draw when a wall/building blocks camera→entity (CPU only).
// No depth capture / PostFX split / shader discard — cheap + hysteresis (no flicker).
#define ENABLE_WORLD_OCCLUSION_CULL
#ifndef WORLD_OCCLUSION_CHECK_MS
#define WORLD_OCCLUSION_CHECK_MS 100
#endif
#ifndef WORLD_OCCLUSION_SHOW_FRAMES
#define WORLD_OCCLUSION_SHOW_FRAMES 3
#endif
#ifndef WORLD_OCCLUSION_MAX_DIST
#define WORLD_OCCLUSION_MAX_DIST 20000.0f
#endif
// Assumed ATTR wall height when object-height is missing (city walls >> short fence).
#ifndef WORLD_OCCLUSION_ATTR_WALL_H
#define WORLD_OCCLUSION_ATTR_WALL_H 700.0f
#endif
// Ray must clear wall top by this to count as peek-over.
#ifndef WORLD_OCCLUSION_PEEK_CLEAR
#define WORLD_OCCLUSION_PEEK_CLEAR 50.0f
#endif
// Min TBBox height / sphere radius for mesh ray occluders (skip lamps/props).
#ifndef WORLD_OCCLUSION_MESH_MIN_H
#define WORLD_OCCLUSION_MESH_MIN_H 220.0f
#endif
#ifndef WORLD_OCCLUSION_MESH_MIN_R
#define WORLD_OCCLUSION_MESH_MIN_R 140.0f
#endif
// DX11 grass: resident GPU buffer + instanced draw.
#define ENABLE_GRASS_INSTANCED_BATCH

// ---------------------------------------------------------------------------
// 2) BATCHING — same GR2/MSE/skin → 1 draw; same bone count → same palette path
//    Key = CGrannyModel* + material palette hash (SkinKey). Flush groups by key.
// ---------------------------------------------------------------------------
// Master VS_INST (GPU skinned instance draw)
#ifndef ENABLE_SKINNED_INSTANCED_MOBS
#define ENABLE_SKINNED_INSTANCED_MOBS 1
#endif
// VS_INST ON for enemies/PC/pets. Mounts ON — messi_log @640 alive had ~200 horses
// solo (Deform 5–6ms + 3M tris). ClearUndrawnBatchSkipCS recovers Flush misses.
// Riders stay solo while mounted (ALLOW_MOUNTED_PC=0).
#ifndef ENABLE_SKINNED_INSTANCED_ENEMIES
#define ENABLE_SKINNED_INSTANCED_ENEMIES 1
#endif
#ifndef ENABLE_SKINNED_INSTANCED_PCS
#define ENABLE_SKINNED_INSTANCED_PCS 1
#endif
// ON — pets VS_INST after highest-MI eligibility + Flush MI guard + PreMark no pet SkipCS.
// (Was OFF: SoftLOD mid-MI + SkipCS = Fire Phoenix spike on weak PCs.)
#ifdef ENABLE_SKINNED_INSTANCED_PETS
#undef ENABLE_SKINNED_INSTANCED_PETS
#endif
#define ENABLE_SKINNED_INSTANCED_PETS 1
#ifndef SKINNED_INST_MAX
// MUST equal MAX_INSTANCES in mesh_skinned_inst_vs.hlsl (256). 512 here made
// instances 256..511 of a pack read instanceWorlds[0] (shader clamp) -> every pet
// past the 256th drawn stacked on the first one = 'invisible' remote pets.
#define SKINNED_INST_MAX 256
#endif

// Per-subsystem batch switches (aliases over VS_INST collect rules)
#ifndef ENABLE_BATCH_PC_BODY
#define ENABLE_BATCH_PC_BODY 1          // PART_MAIN — on-foot packs
#endif
#ifndef ENABLE_BATCH_PC_HAIR
// ON — same hair GR2 (+ race key) → 1 draw. Requires remapped local VB (hair→MAIN);
// Flush refuses shared-VB fallback (that left freza/face glass after dismount).
#define ENABLE_BATCH_PC_HAIR 1
#endif
#ifndef ENABLE_BATCH_PC_WEAPON
// ON — same weapon GR2 → 1 VS_INST draw (cuts Chars PC ~1k draws / deform verts).
// Main PC stays solo Collect; remotes batch. Watch dismount chrome if vibrate returns.
#define ENABLE_BATCH_PC_WEAPON 1
#endif
#ifndef ENABLE_BATCH_PC_ACCE
// ON — same sash GR2 → 1 VS_INST draw (ComposeSash world in Flush). Remotes keep sash visible.
#define ENABLE_BATCH_PC_ACCE 1
#endif
#ifndef ENABLE_BATCH_NPC
#define ENABLE_BATCH_NPC ENABLE_SKINNED_INSTANCED_ENEMIES
#endif
#ifndef ENABLE_BATCH_PET
#define ENABLE_BATCH_PET ENABLE_SKINNED_INSTANCED_PETS
#endif
// Horse VS_INST ON — same Fire Phoenix GR2 → few draws (messi: 200 horses solo).
// Flush miss → ClearUndrawnBatchSkipCS (no sticky invisible mounts).
#ifndef ENABLE_BATCH_MOUNT
#define ENABLE_BATCH_MOUNT 1
#endif
#ifndef MOB_VS_INST_ALLOW_MOUNTED_PC
#define MOB_VS_INST_ALLOW_MOUNTED_PC 1
#endif
// ATH64 (v94): mounted riders WITH sash join VS_INST for hair/weapon/sash (body stays
// solo = attach-bone donor, same as sash-less riders). Two fixes make this safe:
//  - a part VS_INST already drew is never drawn a 2nd time solo (the old weapon/sash
//    double draw = VS_INST + solo CS on the same pixels -> sphere chrome z-fight/strobe);
//  - mounted rider parts use the exact world matrix of this frame's Deform (same one the
//    solo body was skinned with) -> VS_INST hair/weapon/sash cannot drift from the body.
// Nothing is hidden or culled: far remote gear that used to be skipped is drawn again.
// 0 = old behaviour (sash riders fully solo).
#ifndef ATH64_MOUNTED_SASH_BATCH
#define ATH64_MOUNTED_SASH_BATCH 1
#endif
// ATH64 (v95): PC weapon + sash are drawn ONCE, on the solo path (exact pre-v94 look).
// Root cause of the v94 sash/weapon chrome flicker: weapon/sash VS_INST packs coalesce by
// GR2 (ENABLE_PC_*_BATCH_MODEL_KEY) and the whole pack uses the material/texture/specular
// of its FIRST live instance (packed.pMtrlSrc). That instance changes as actors enter /
// leave / reorder -> every packed sash/weapon swaps texture + sphere chrome frame to frame.
// Before v94 the solo redraw on top hid it (at the cost of drawing them twice).
// 1 = weapon/sash never enter VS_INST (solo once, no double draw). 0 = v94 behaviour.
#ifndef ATH64_PC_GEAR_SOLO
#define ATH64_PC_GEAR_SOLO 1
#endif
// ATH64 (v101): CGrannyModelInstance::Update (Granny clock) no longer takes the ONE
// global CGrannyApiLock for every actor. It runs inside the parallel actor transform
// (INSTANCEBASE_TransformParallelBody, ~1500 actors on 12 workers) and the global lock
// serialized all workers (profile: CGrannyModelInstance::Update 8.4% + ntdll lock spin,
// main thread waiting in FlushParallel). Now:
//  - GrannySetModelClock: per-model state only -> no lock (same as the existing
//    lock-free PreSampleWorldPose on workers);
//  - GrannyFreeCompletedModelControls (frees memory + binding cache refs): still under
//    the lock, but only when a lock-free scan finds a completed control.
// Same calls, same order, same results. 0 = old behaviour (lock every call).
#ifndef ATH64_GRANNY_CLOCK_NOLOCK
#define ATH64_GRANNY_CLOCK_NOLOCK 1
#endif

// v102 (NETESTAT LA RUNTIME): particle batch flush (CShaderManager::FlushParticleBatches)
// runs all billboard Dispatches first into one frame-wide buffer (page per chunk),
// then all Draws in the same order/state. Removes the GPU dispatch->draw->wait chain
// on the shared m_particleCSOutput. Same quads, same order. 0 = old per-bucket loop.
#ifndef ATH64_PARTICLE_CS_PREPASS
#define ATH64_PARTICLE_CS_PREPASS 1
#endif

// v103 (NETESTAT LA RUNTIME): batched mesh-deform CS chunks rotate over a ring of
// 3 scratch output buffers (ShaderManagerMeshDeform.cpp) instead of all chunks reusing
// one, so chunk k+1's Dispatch no longer waits for chunk k's copies on the GPU.
// Same dispatches, same copies, same private-buffer bytes. 0 = old single buffer.
#ifndef ATH64_MESH_DEFORM_OUT_RING
#define ATH64_MESH_DEFORM_OUT_RING 1
#endif

// v104 (NETESTAT LA RUNTIME): PC weapons (PART_WEAPON / PART_WEAPON_LEFT) go back into
// the VS_INST packs, keyed by the full material state of the weapon (textures +
// specular power/enable/sphere map/calm/two-side). v94 flicker = packs keyed by GR2
// only (first instance's material for all). Sash stays solo. Rigid weapon meshes
// stay solo. 0 = v95 behaviour (weapons fully solo).
#ifndef ATH64_PC_WEAPON_MATKEY_PACK
#define ATH64_PC_WEAPON_MATKEY_PACK 1
#endif

// v106: CPythonCharacterManager::GetInstancePtr uses an unordered_map mirror of
// m_kAliveInstMap (O(1) instead of std::map O(log n) pointer-chasing). Called per
// network actor per frame (NetworkActorManager) and from many per-frame paths.
// Pure lookup change, zero visual/gameplay effect. NETESTATA LA RUNTIME.
// Rollback: set to 0 (old std::map::find path).
#ifndef ATH64_ALIVE_HASH_INDEX
#define ATH64_ALIVE_HASH_INDEX 1
#endif

// v106: animated map props (flags, wheels, windmills...) were Deform()ed twice
// per frame: once in CArea::__UpdateAniThingList BEFORE UpdateTime (same clock as
// the previous render -> identical pose, pure waste) and again in each render pass
// (RenderVTFBatched / Render, incl. extra OnRender passes). Now: update-site
// Deform only for a never-deformed prop; render-site once per clock step.
// Pose sampled is identical -> zero visual change. NETESTATA LA RUNTIME.
// Rollback: 0.
#ifndef ATH64_ANITHING_SINGLE_DEFORM
#define ATH64_ANITHING_SINGLE_DEFORM 1
#endif

// v109: ground-item names (ENABLE_EXTENDED_ITEMNAME_ON_GROUND). With ~580 items
// on screen perf_bench showed tail=6-8 ms/frame.
//  - FAST_SHOW: ShowItemTextTail used std::find over the shown list per item per
//    frame (O(N^2)); now an unordered_set mirror. Same list, same order.
//  - GRID_ARRANGE: ArrangeTextTail item overlap layout (O(20*N^2)) now finds the
//    same "first overlapping tail in list order" through a screen grid. Result is
//    bit-identical (verified offline on 1.4M tails incl. piles/NaN/edges).
// NETESTATA LA RUNTIME. Rollback: 0.
#ifndef ATH64_ITEMTAIL_FAST_SHOW
#define ATH64_ITEMTAIL_FAST_SHOW 1
#endif
#ifndef ATH64_ITEMTAIL_GRID_ARRANGE
#define ATH64_ITEMTAIL_GRID_ARRANGE 1
#endif

// v110: ground-item name boxes (black outline + 30% black bar) batched into a few
// draws instead of 2 immediate draws per item (~1150 draws with 573 items). All
// boxes are black -> order-independent blend -> identical pixels. Rollback: 0.
// NETESTATA LA RUNTIME.
#ifndef ATH64_ITEMTAIL_BATCH_BOX
#define ATH64_ITEMTAIL_BATCH_BOX 1
#endif

// v113: mesh-deform batch bone palettes are written straight into ONE frame-wide
// mapped GPU buffer at enqueue (was: CPU staging vector, then a 2nd full copy into
// a per-chunk mapped buffer; ~5-8 MB of palettes copied twice per frame in crowds).
// Same bytes, same per-entity slot layout -> identical skinning. Any failure
// falls back to the old staging path for the whole frame. Rollback: 0.
// NETESTATA LA RUNTIME.
#ifndef ATH64_MESH_DEFORM_DIRECT_BONES
#define ATH64_MESH_DEFORM_DIRECT_BONES 1
#endif

// v114: perf_bench "jobs(per frame)" line = worker-pool statistics per queue
// (scene / fx): batches, jobs, main-thread help/wait ms, % run by workers,
// wake latency avg/max, workers entering per batch. Always on, measurement only.
// v115: low-latency job queue (PerfJobQueue): one semaphore wakes exactly the
// workers a batch can use, workers spin ~40 us after a batch (back-to-back
// ParallelFor waves find them awake), the flusher never waits for workers that
// did not take part, ParallelFor without per-chunk std::function allocations.
// Same chunks, same work, same results. Rollback: 0 (v96 mutex/condvar queue;
// the jobs line stays, so 0 vs 1 can be compared). NETESTATA LA RUNTIME.
#ifndef ATH64_JOBQ_FAST
#define ATH64_JOBQ_FAST 1
#endif

// v116: mesh-deform batch without per-entity CopySubresourceRegion. Each batch
// chunk writes into its own persistent output buffer and every entity draws
// straight from (chunk buffer, byte offset). The private buffer is filled lazily,
// only for entities NOT deformed again in the next flush (copied before that
// flush overwrites the chunk buffer). Same vertices on screen; ~900 copies/frame
// fewer in crowds (CPU driver calls + GPU bandwidth). Failed re-deform -> binding
// dropped -> render re-deforms solo (existing safety net). Replaces the v103 ring
// when on. Rollback: 0. NETESTATA LA RUNTIME.
#ifndef ATH64_MESH_DEFORM_ALIAS_OUT
#define ATH64_MESH_DEFORM_ALIAS_OUT 1
#endif

// v117: pose bake PROTOTYPE (non-PC actors: mobs, NPC, pets, mounts). An
// instance playing ONE looping motion at full weight (no blend in progress)
// reads its bone pose from a per-(model, motion) table sampled once through
// Granny at 120 Hz and lerped, instead of running Granny's sampler. Tables are
// validated against Granny at every midpoint (max 0.3 model units) before use,
// and the first 8 + 1 of 64 runtime uses are re-checked against Granny (any
// mismatch disables that table). Blends, attached parts, PCs -> Granny as before.
// perf_bench line "posebake(per frame)". Rollback: 0. NETESTATA LA RUNTIME.
#ifndef ATH64_POSE_BAKE
#define ATH64_POSE_BAKE 1
#endif

// v119: per-thread free lists in front of the EffectLib particle / decorator
// pools. Before: every particle + decorator alloc/free during the parallel FX
// update took ONE global critical section (12+ workers contending; fx job wall
// 1.2-2.7 ms/frame on Ryzen 2700X). Same pools and objects, only the reused
// free slot differs. Rollback: 0. NETESTATA LA RUNTIME.
#ifndef ATH64_FX_TLS_POOL
#define ATH64_FX_TLS_POOL 1
#endif

// v121: procedural 3D grass. Each grass instance is a tuft of 12 real blades
// (geometry, bent + tapered, wind + character push, distance LOD) instead of 2
// alpha-tested cards. Roots take the average colour of the terrain tile they
// grow on and blades get shorter / fewer towards a grass-tile border, so the
// carpet fades into the ground without a visible edge. Needs the matching
// shaders/grass_vs.hlsl + grass_ps.hlsl (pack root). Rollback: 0 (old cards;
// the shaders keep the old path). NETESTATA LA RUNTIME.
#ifndef ATH64_GRASS_BLADES
#define ATH64_GRASS_BLADES 1
#endif

// v125: grass carpet streaming (no load hitch, wider seamless range).
//  - placed tufts are written to a back GPU buffer a few hundred per frame and
//    the finished carpet goes live by swapping buffers (was: one-frame 3-4 MB
//    map + sort + upload on every re-plant = the walk hitch);
//  - per-cell tuft cache: a re-plant copies the cells it already computed and
//    only computes the new crescent, so re-plants are ~4x shorter and start
//    earlier (refill every ~10 m instead of ~21 m);
//  - terrain tile colour readback is asynchronous (was a GPU stall per new
//    tile texture);
//  - every tuft fades out towards the edge of its own carpet (no hard cut when
//    the player walks ahead of the planted disc).
// Same tufts, same density, same look. Needs ATH64_GRASS_BLADES and the
// matching grass_vs.hlsl. Rollback: 0. NETESTATA LA RUNTIME.
#ifndef ATH64_GRASS_STREAM
#define ATH64_GRASS_STREAM 1
#endif

// v125: shadow range / stability.
//  - character cascade C0 6000u -> 8000u with a 5504 map: same texel size
//    (1.45u), characters keep their shadow out to ~40 m instead of ~25 m;
//  - character casters: no 28 m overload distance, 40 nearest instead of 12,
//    no stale camera-cell caster cache (newcomers cast at once);
//  - C3 1024 -> 2048, C2/C3 accept smaller props (no prop shadow pop at the
//    C1 rim). Visual quality unchanged or better; cost: more caster draws.
// Rollback: 0. NETESTATA LA RUNTIME.
#ifndef ATH64_SHADOW_RANGE
#define ATH64_SHADOW_RANGE 1
#endif

// v128: procedural 3D leaves on the nearest trees (LOD 0, main pass only).
// Leaf seeds are scattered once per tree type over its foliage cards (where
// the card texture has foliage) and drawn as real bent / cupped leaf geometry
// in one instanced draw per foliage group; farther trees and every shadow pass
// keep the cards. Needs the matching vegetation_vs.hlsl + mesh_vtf_ps.hlsl.
// Rollback: 0. NETESTATA LA RUNTIME.
#ifndef ATH64_TREE_LEAVES
#define ATH64_TREE_LEAVES 0 // v128b: OFF at the user's request (trees back to the original look)
#endif

// Enemy shared-pose OFF — identical giants shared one palette → bone spikes + 3-frame anim.
#ifndef ENABLE_MOB_SHARED_POSE
#define ENABLE_MOB_SHARED_POSE 0
#endif
#ifndef MOB_SHARED_POSE_MIN
#define MOB_SHARED_POSE_MIN 8
#endif
#ifndef MOB_SHARED_POSE_ALLOW_PC
#define MOB_SHARED_POSE_ALLOW_PC 0
#endif

#ifndef MOB_VS_INST_MAX_FRAME_BONES
#define MOB_VS_INST_MAX_FRAME_BONES 524288
#endif
#ifndef MOB_VS_INST_ENEMY_ALIVE_CAP
#define MOB_VS_INST_ENEMY_ALIVE_CAP 8000
#endif
// Minimal grace — longer bans delayed pet/buffi-mount VS_INST after SPAWN.
#ifndef MOB_VS_INST_SPAWN_GRACE_FRAMES
#define MOB_VS_INST_SPAWN_GRACE_FRAMES 2
#endif

// Metin rigid stones (separate instancer)
#ifndef ENABLE_METIN_INSTANCED_FX
#define ENABLE_METIN_INSTANCED_FX 1
#endif
#ifndef METIN_INSTANCED_DRAW
#define METIN_INSTANCED_DRAW 1
#endif
#ifndef METIN_INSTANCED_SKIP_RENDER
// 1: skip solo when VTF drew (WasInstanced). SKIP=0 + DRAW=1 double-drew stones
// → z-fight / specular trepidație (same look as sash chrome flicker).
// SKIP_DEFORM=0 keeps matrices so Collect succeeds → stones stay visible.
#define METIN_INSTANCED_SKIP_RENDER 1
#endif
#ifndef METIN_INSTANCED_FAST_WORLD
#define METIN_INSTANCED_FAST_WORLD 0
#endif
#ifndef METIN_INSTANCED_MAX_PARTS_PER_STONE
#define METIN_INSTANCED_MAX_PARTS_PER_STONE 0
#endif
#ifndef METIN_INSTANCED_SKIP_DEFORM
// 1: static stones use light Update. Collect uses DeformNoSkinStatic if needed.
// Create plays SPAWN once (sky-fall); light Update/Deform skip while !IsSpawnMotion.
#define METIN_INSTANCED_SKIP_DEFORM 1
#endif
#ifndef METIN_INSTANCED_FAST_DEFORM
#define METIN_INSTANCED_FAST_DEFORM 0
#endif

// TextTail: world font batch (same atlas/color → MULTI draw) + image defer (marks/flags)
#ifndef ENABLE_BATCH_TEXTTAIL
#define ENABLE_BATCH_TEXTTAIL 1
#endif
#ifndef TEXTTAIL_CROWD_NO_OUTLINE_ALIVE
#define TEXTTAIL_CROWD_NO_OUTLINE_ALIVE 80
#endif
#ifdef TEXTTAIL_CULL_DIST
#undef TEXTTAIL_CULL_DIST
#endif
#define TEXTTAIL_CULL_DIST 2800.0f
#ifdef TEXTTAIL_PC_CULL_DIST
#undef TEXTTAIL_PC_CULL_DIST
#endif
#define TEXTTAIL_PC_CULL_DIST 2800.0f

// Effects: keep nearby costume/aura; hard unlimited caps melted FPS on metin
// spawn smoke + hit VFX (2–3 FPS). Soft budgets below — near FX still full quality.
#ifdef ENABLE_EFFECT_RENDER_CAP
#undef ENABLE_EFFECT_RENDER_CAP
#endif
#ifndef ENABLE_BATCH_EFFECT
#define ENABLE_BATCH_EFFECT 1
#endif
#ifdef MAP_FX_DRAW_CAP
#undef MAP_FX_DRAW_CAP
#endif
#define MAP_FX_DRAW_CAP 96
#ifndef MAP_FX_FAR_SCALE
#define MAP_FX_FAR_SCALE 0.95f
#endif
#ifndef MAP_FX_FAR_SCALE_CLOSE_CAM
#define MAP_FX_FAR_SCALE_CLOSE_CAM 0.55f
#endif
#ifdef METIN_FX_SHOW_DIST
#undef METIN_FX_SHOW_DIST
#endif
#define METIN_FX_SHOW_DIST 9000.0f
#ifdef METIN_FX_ATTACH_UPDATE_DIST
#undef METIN_FX_ATTACH_UPDATE_DIST
#endif
#define METIN_FX_ATTACH_UPDATE_DIST 9000.0f
#ifdef MSE_SIM_BUDGET_ATTACHED
#undef MSE_SIM_BUDGET_ATTACHED
#endif
#define MSE_SIM_BUDGET_ATTACHED 120
#ifdef MSE_SIM_BUDGET_WORLD
#undef MSE_SIM_BUDGET_WORLD
#endif
// v92: was 56 - after a metin farm each of thousands of hit/death FX was simulated
// once every ~100 frames and lingered frozen 30+ s. World FX now use the parallel sim
// every frame; the round-robin budget only applies above this count.
#define MSE_SIM_BUDGET_WORLD 4096
#ifdef MOB_ATTACH_FX_SHOW_DIST
#undef MOB_ATTACH_FX_SHOW_DIST
#endif
#define MOB_ATTACH_FX_SHOW_DIST 4500.0f
#ifdef CROWD_ATTACHED_FX_UPDATE_CAP
#undef CROWD_ATTACHED_FX_UPDATE_CAP
#endif
// Extreme plaza: efx~5ms was dominated by nearAlways=1200 (almost all auras "near").
// Tighter gate — nearest cap only; far TransformOnly / no stale Render.
#define CROWD_ATTACHED_FX_UPDATE_CAP 28
#ifdef CROWD_ATTACHED_FX_ENTITY_GATE
#undef CROWD_ATTACHED_FX_ENTITY_GATE
#endif
#define CROWD_ATTACHED_FX_ENTITY_GATE 40
#ifndef CROWD_ATTACHED_FX_STARVE_DELETE
#define CROWD_ATTACHED_FX_STARVE_DELETE 0
#endif
#ifndef CROWD_ATTACHED_FX_METIN_BIAS
#define CROWD_ATTACHED_FX_METIN_BIAS 0.25f
#endif
#ifdef CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST
#undef CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST
#endif
#define CROWD_ATTACHED_FX_NEAR_ALWAYS_DIST 250.0f
#ifdef CROWD_ATTACHED_FX_RENDER_DIST
#undef CROWD_ATTACHED_FX_RENDER_DIST
#endif
#define CROWD_ATTACHED_FX_RENDER_DIST 1800.0f
// Identical attached auras (same MSE): 1 particle sim, N bone-local renders.
#ifndef ENABLE_ATTACHED_FX_SIM_SHARE
#define ENABLE_ATTACHED_FX_SIM_SHARE 1
#endif
#ifndef ATTACHED_FX_SIM_SHARE_MIN
#define ATTACHED_FX_SIM_SHARE_MIN 2
#endif

// UI image/font defer batch
#ifndef ENABLE_UI_IMAGE_DEFER_BATCH
#define ENABLE_UI_IMAGE_DEFER_BATCH 1
#endif
#ifndef ENABLE_UI_ONUPDATE_CACHE
#define ENABLE_UI_ONUPDATE_CACHE 1
#endif
#ifndef ENABLE_UI_SUBTREE_IDLE
#define ENABLE_UI_SUBTREE_IDLE 1
#endif

// ---------------------------------------------------------------------------
// 3) SKINNING / DEFORM — CS + GPU skin (PC body mega-batch stays OFF — hang/float hair)
// ---------------------------------------------------------------------------
#define ENABLE_GPU_SKINNING
#ifndef ENABLE_GRANNY2_RUNTIME_REWRITE
#define ENABLE_GRANNY2_RUNTIME_REWRITE
#endif
#ifndef ENABLE_MODEL_SKINNED_FX_RENDER
#define ENABLE_MODEL_SKINNED_FX_RENDER 1
#endif

#define ENABLE_MESH_DEFORM_CS
// MeshDeform batch ON only for mounts (SHORSE). Enemies/PC use VS_INST or solo CS —
// enemy mega-batch caused flat-shard wolves (ENEMY_ONLY stays 0).
#define ENABLE_MESH_DEFORM_CS_BATCHED 1
#ifndef MESH_DEFORM_BATCH_BONES
#define MESH_DEFORM_BATCH_BONES 256
#endif
// ON — enemy CS leftovers (non-VS_INST) share MeshDeform batch.
// VS_INST packs keep SkipCS + BatchAllowed=false (InstanceBase::Deform).
#ifndef MESH_DEFORM_BATCH_ENEMY_ONLY
#define MESH_DEFORM_BATCH_ENEMY_ONLY 1
#endif
// ON — PC PART_MAIN leftovers join MeshDeform batch (F9: batch=0 single=800+ @ crowd
// was the skin deform killer). Empty-town Map thrash is gated in InstanceBase (alive>=80).
#ifndef MESH_DEFORM_BATCH_ALLOW_PC_BODY
#define MESH_DEFORM_BATCH_ALLOW_PC_BODY 1
#endif
#ifndef MESH_DEFORM_BATCH_PC_ALIVE_MIN
#define MESH_DEFORM_BATCH_PC_ALIVE_MIN 80
#endif
// PC weapon/sash: same GR2 → one VS_INST batch (SkinKey DDS split killed merges).
#ifndef ENABLE_PC_WEAPON_BATCH_MODEL_KEY
#define ENABLE_PC_WEAPON_BATCH_MODEL_KEY 1
#endif
#ifndef ENABLE_PC_ACCE_BATCH_MODEL_KEY
#define ENABLE_PC_ACCE_BATCH_MODEL_KEY 1
#endif
// ON — unique PCs VS_INST (FlushBatch now VID-guards; teardown holds Flush).
#ifndef ENABLE_PC_VS_INST_SIZE1
#define ENABLE_PC_VS_INST_SIZE1 1
#endif
#ifndef TEXTURE_CACHE_MAX_MB
#define TEXTURE_CACHE_MAX_MB 1024
#endif

#ifndef ENABLE_CHAR_DEFORM_BUDGET
#define ENABLE_CHAR_DEFORM_BUDGET 1
#endif
#ifndef GRANNY_DEFORM_BUDGET_PER_FRAME
#define GRANNY_DEFORM_BUDGET_PER_FRAME 4096
#endif
// No frame-skip on deform (1 = every frame) — /2-/3 looked like slideshow walk.
#ifndef GRANNY_DEFORM_SKIP_MID
#define GRANNY_DEFORM_SKIP_MID 1
#endif
#ifndef GRANNY_DEFORM_SKIP_FAR
#define GRANNY_DEFORM_SKIP_FAR 1
#endif
#ifndef GRANNY_DEFORM_SKIP_VERYFAR
#define GRANNY_DEFORM_SKIP_VERYFAR 1
#endif

// Granny AniFPS by distance OFF — any cap looked like walk "replay"/reluare on mobs+PCs.
#ifndef ENABLE_GRANNY_DISTANCE_ANI_LOD
#define ENABLE_GRANNY_DISTANCE_ANI_LOD 0
#endif
#ifndef PC_POSE_LOD_FULL_DIST
#define PC_POSE_LOD_FULL_DIST 900.0f
#endif
#ifndef PC_POSE_LOD_MID_DIST
#define PC_POSE_LOD_MID_DIST 1800.0f
#endif
#ifndef PC_POSE_LOD_FAR_DIST
#define PC_POSE_LOD_FAR_DIST 3200.0f
#endif
#ifndef GRANNY_ANI_LOD_FULL_DIST
#define GRANNY_ANI_LOD_FULL_DIST PC_POSE_LOD_FULL_DIST
#endif
#ifndef GRANNY_ANI_LOD_MID_DIST
#define GRANNY_ANI_LOD_MID_DIST PC_POSE_LOD_MID_DIST
#endif
#ifndef GRANNY_ANI_LOD_FAR_DIST
#define GRANNY_ANI_LOD_FAR_DIST PC_POSE_LOD_FAR_DIST
#endif
#ifndef GRANNY_DEFORM_BUDGET_CUT_DIST
#define GRANNY_DEFORM_BUDGET_CUT_DIST GRANNY_ANI_LOD_MID_DIST
#endif
// Floors unused while ENABLE_GRANNY_DISTANCE_ANI_LOD=0; keep at full if re-enabled.
#ifndef GRANNY_ANI_LOD_MID_FPS
#define GRANNY_ANI_LOD_MID_FPS 60
#endif
#ifndef GRANNY_ANI_LOD_FAR_FPS
#define GRANNY_ANI_LOD_FAR_FPS 60
#endif
#ifndef GRANNY_ANI_LOD_VERYFAR_FPS
#define GRANNY_ANI_LOD_VERYFAR_FPS 60
#endif

// Crowd light Update path (Motion stays; no AniFPS hard-cap — that caused 2FPS far walk)
#ifndef MOB_CROWD_ANI_THRESHOLD
#define MOB_CROWD_ANI_THRESHOLD 160
#endif
// Low Extreme character cuts (Update/Deform/TextTail outline) kick in at this alive count.
#ifndef PC_CROWD_EXTREME_ALIVE
#define PC_CROWD_EXTREME_ALIVE 200
#endif
#ifndef MOB_CROWD_ATK_MOTION_NEAR_DIST
#define MOB_CROWD_ATK_MOTION_NEAR_DIST 1200.0f
#endif
#ifndef MOB_CROWD_ATK_MOTION_MID_DIST
#define MOB_CROWD_ATK_MOTION_MID_DIST 2200.0f
#endif
#ifndef MOB_SPAWN_FULL_MOTION_DIST
#define MOB_SPAWN_FULL_MOTION_DIST 2800.0f
#endif
#ifndef MOB_SPAWN_FULL_MOTION_MAX
#define MOB_SPAWN_FULL_MOTION_MAX 48
#endif

// ---------------------------------------------------------------------------
// 4) TERRAIN / SHADERS
// ---------------------------------------------------------------------------
#ifndef ENABLE_TERRAIN_FX_RENDER
#define ENABLE_TERRAIN_FX_RENDER 1
#endif
#ifndef ENABLE_TERRAIN_NORMAL_MAP
#define ENABLE_TERRAIN_NORMAL_MAP 1
#endif

// ---------------------------------------------------------------------------
// 5) SOFT OPTS — ALL ON + repaired (FPS without hide/sink/hang/replay)
// ---------------------------------------------------------------------------
// Effects LOD OFF — no screen-space / distance hide of costume FX.
#ifdef USE_EFFECTS_LOD
#undef USE_EFFECTS_LOD
#endif
#ifdef EFFECT_SCREEN_LOD_HIDE
#undef EFFECT_SCREEN_LOD_HIDE
#endif
#define EFFECT_SCREEN_LOD_HIDE 1.0e9f
#ifdef EFFECT_LOD_ALWAYS_SHOW_DIST
#undef EFFECT_LOD_ALWAYS_SHOW_DIST
#endif
#define EFFECT_LOD_ALWAYS_SHOW_DIST 1.0e9f

// Gear LOD ON — Extreme crowd: far sash/aura skip only (hair/weapon/body stay).
#ifdef ENABLE_PC_CROWD_GEAR_LOD
#undef ENABLE_PC_CROWD_GEAR_LOD
#endif
#define ENABLE_PC_CROWD_GEAR_LOD 1
#ifndef PC_GEAR_LOD_CROWD
#define PC_GEAR_LOD_CROWD 160
#endif
// Extreme plaza (~600 alive): attach aura skip kicks in sooner → fewer alone draws.
#ifndef PC_GEAR_LOD_CROWD_HARD
#define PC_GEAR_LOD_CROWD_HARD 200
#endif
#ifndef PC_GEAR_LOD_DIST
#define PC_GEAR_LOD_DIST 700.0f
#endif
#ifndef PC_GEAR_LOD_DIST_NEAR
#define PC_GEAR_LOD_DIST_NEAR 450.0f
#endif
#ifndef PC_GEAR_LOD_HEAVY_DIST
#define PC_GEAR_LOD_HEAVY_DIST 500.0f
#endif
#ifndef PC_GEAR_LOD_RIDER_HIDE_DIST
#define PC_GEAR_LOD_RIDER_HIDE_DIST 0
#endif
#ifndef PC_GEAR_LOD_CULL_DIST
#define PC_GEAR_LOD_CULL_DIST 50000.0f
#endif
// Pet distance hide OFF (0) — far pets must stay visible.
#ifndef PC_PET_CROWD_HIDE_DIST
#define PC_PET_CROWD_HIDE_DIST 0
#endif
#ifndef PC_PET_CROWD_HIDE_ALIVE
#define PC_PET_CROWD_HIDE_ALIVE 0
#endif
// Soft PC budget ON — outside nearest N → aura/arrow skip ONLY (hair/sash stay).
#ifndef PC_CROWD_MAX_RENDER
#define PC_CROWD_MAX_RENDER 96
#endif
#ifndef PC_CROWD_MAX_RENDER_ALWAYS_DIST
#define PC_CROWD_MAX_RENDER_ALWAYS_DIST 400.0f
#endif

// Crowd AniFPS OFF for enemies too — stacked caps looked like ~3-frame mob walk.
// Distance AniLOD (60/60/45) is enough; PC/enemy/mount all exempt below.
#ifndef MOB_CROWD_ANI_FPS
#define MOB_CROWD_ANI_FPS 0
#endif
#ifndef MOB_CROWD_ANI_FPS_DENSE
#define MOB_CROWD_ANI_FPS_DENSE 0
#endif
#ifndef MOB_CROWD_ANI_FPS_MEGA
#define MOB_CROWD_ANI_FPS_MEGA 0
#endif
#ifndef MOB_CROWD_ANI_MEGA_ALIVE
#define MOB_CROWD_ANI_MEGA_ALIVE 800
#endif

// Mount shared pose OFF — SkipSharedPoseDeform on horses → spike/explode.
#ifndef ENABLE_MOUNT_SHARED_POSE
#define ENABLE_MOUNT_SHARED_POSE 0
#endif
#ifndef MOUNT_SHARED_POSE_MIN
#define MOUNT_SHARED_POSE_MIN 8
#endif
// ---------------------------------------------------------------------------
// PERFORMANCE SYSTEM 2026 — master umbrella (PerformanceLib)
// Child modules default ON when master ON. Existing DX11/AET2 flags stay.
// ---------------------------------------------------------------------------
#ifndef ENABLE_PERFORMANCE_SYSTEM
#define ENABLE_PERFORMANCE_SYSTEM 1
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	#ifndef ENABLE_PERF_TELEMETRY
	#define ENABLE_PERF_TELEMETRY 1
	#endif
	#ifndef ENABLE_PERF_MESH_DEFORM_OPT
	#define ENABLE_PERF_MESH_DEFORM_OPT 1
	#endif
	// Shared Input SRV ON — required for CS deform batch>0 (same GR2 → one SRV).
	// Key includes binding hash + parent skel; linked hair/weapon only share when remap matches.
	#ifndef ENABLE_PERF_MESH_DEFORM_SHARED_INPUT
	#define ENABLE_PERF_MESH_DEFORM_SHARED_INPUT 1
	#endif
	#ifndef ENABLE_PERF_ANIM_CACHE
	#define ENABLE_PERF_ANIM_CACHE 1
	#endif
	#ifndef ENABLE_PERF_SCENE_JOBS
	#define ENABLE_PERF_SCENE_JOBS 1
	#endif
	// Persistent pool (no per-frame thread spawn). Short queues stay serial.
	#ifndef ENABLE_PERF_JOB_WORKERS
	#define ENABLE_PERF_JOB_WORKERS 1
	#endif
	#ifndef ENABLE_MT_SHADOW_CASTER_SORT
	#define ENABLE_MT_SHADOW_CASTER_SORT 1
	#endif
	// Worker-thread GrannySample before serial Deform (1 = on, 0 = off if crash).
	#ifndef ENABLE_MT_GRANNY_PRESAMPLE
	#define ENABLE_MT_GRANNY_PRESAMPLE 1
	#endif
	// Parallel actor transform (plain enemies): 1 = on, 0 = off if crash.
	#ifndef ENABLE_MT_ACTOR_TRANSFORM
	#define ENABLE_MT_ACTOR_TRANSFORM 1
	#endif
	#ifndef ENABLE_MT_ACTOR_SORT_KEYS
	#define ENABLE_MT_ACTOR_SORT_KEYS 1
	#endif
	#ifndef ENABLE_MT_TERRAIN_PATCH_COLLECT
	#define ENABLE_MT_TERRAIN_PATCH_COLLECT 1
	#endif
	#ifndef ENABLE_MT_AREA_PROP_COLLECT
	#define ENABLE_MT_AREA_PROP_COLLECT 1
	#endif
	#ifndef ENABLE_MT_CULL_SPHERE_TESTS
	#define ENABLE_MT_CULL_SPHERE_TESTS 1
	#endif
	// OFF: Collect is not MT-safe (LOD lock + maps). Keep serial; pool used for cull/shadow/sort.
	#ifndef ENABLE_MT_VS_INST_COLLECT
	#define ENABLE_MT_VS_INST_COLLECT 0
	#endif
	// ON — dedicated FX job queue + pool CS (see EffectManager / EffectParticlePoolLock).
	#ifndef ENABLE_FX_PARALLEL_UPDATE
	#define ENABLE_FX_PARALLEL_UPDATE 1
	#endif
	// Phase 4: MT shared-pose Deform. DEFAULT OFF — InstanceBase purges SkipSharedPose
	// every Deform (freeze/replay history); enabling would hit Granny Sample on workers.
	#ifndef ENABLE_MT_SHARED_POSE_DEFORM
	#define ENABLE_MT_SHARED_POSE_DEFORM 0
	#endif
	#ifndef ENABLE_PERF_RESOURCE_WORKING_SET
	#define ENABLE_PERF_RESOURCE_WORKING_SET 1
	#endif
	#ifndef ENABLE_PERF_SHADOW_CASTER_CACHE
	#define ENABLE_PERF_SHADOW_CASTER_CACHE 1
	#endif
	#ifndef ENABLE_PERF_TEXTURE_CACHE_WIRE
	#define ENABLE_PERF_TEXTURE_CACHE_WIRE 1
	#endif
#else
	#ifndef ENABLE_PERF_TELEMETRY
	#define ENABLE_PERF_TELEMETRY 0
	#endif
	#ifndef ENABLE_PERF_MESH_DEFORM_OPT
	#define ENABLE_PERF_MESH_DEFORM_OPT 0
	#endif
	#ifndef ENABLE_PERF_MESH_DEFORM_SHARED_INPUT
	#define ENABLE_PERF_MESH_DEFORM_SHARED_INPUT 0
	#endif
	#ifndef ENABLE_PERF_ANIM_CACHE
	#define ENABLE_PERF_ANIM_CACHE 0
	#endif
	#ifndef ENABLE_PERF_SCENE_JOBS
	#define ENABLE_PERF_SCENE_JOBS 0
	#endif
	#ifndef ENABLE_PERF_JOB_WORKERS
	#define ENABLE_PERF_JOB_WORKERS 0
	#endif
	#ifndef ENABLE_MT_SHADOW_CASTER_SORT
	#define ENABLE_MT_SHADOW_CASTER_SORT 0
	#endif
	#ifndef ENABLE_MT_ACTOR_SORT_KEYS
	#define ENABLE_MT_ACTOR_SORT_KEYS 0
	#endif
	#ifndef ENABLE_MT_TERRAIN_PATCH_COLLECT
	#define ENABLE_MT_TERRAIN_PATCH_COLLECT 0
	#endif
	#ifndef ENABLE_MT_AREA_PROP_COLLECT
	#define ENABLE_MT_AREA_PROP_COLLECT 0
	#endif
	#ifndef ENABLE_MT_CULL_SPHERE_TESTS
	#define ENABLE_MT_CULL_SPHERE_TESTS 0
	#endif
	#ifndef ENABLE_MT_VS_INST_COLLECT
	#define ENABLE_MT_VS_INST_COLLECT 0
	#endif
	#ifndef ENABLE_FX_PARALLEL_UPDATE
	#define ENABLE_FX_PARALLEL_UPDATE 0
	#endif
	#ifndef ENABLE_MT_SHARED_POSE_DEFORM
	#define ENABLE_MT_SHARED_POSE_DEFORM 0
	#endif
	#ifndef ENABLE_PERF_RESOURCE_WORKING_SET
	#define ENABLE_PERF_RESOURCE_WORKING_SET 0
	#endif
	#ifndef ENABLE_PERF_SHADOW_CASTER_CACHE
	#define ENABLE_PERF_SHADOW_CASTER_CACHE 0
	#endif
	#ifndef ENABLE_PERF_TEXTURE_CACHE_WIRE
	#define ENABLE_PERF_TEXTURE_CACHE_WIRE 0
	#endif
#endif

// ---------------------------------------------------------------------------
// AETHERUM2 PERF SYSTEM 2026 — crowd-policy submodule (mount IdlePoseBank)
// ---------------------------------------------------------------------------
#ifndef ENABLE_AET2_PERF_SYSTEM
#define ENABLE_AET2_PERF_SYSTEM 1
#endif
// OFF — even per-instance + same-frame still quantized WAIT (trepidație pe stop).
#ifdef ENABLE_WAIT_CYCLE_POSE_ATLAS
#undef ENABLE_WAIT_CYCLE_POSE_ATLAS
#endif
#define ENABLE_WAIT_CYCLE_POSE_ATLAS 0
#ifndef WAIT_CYCLE_POSE_ATLAS_QUANTA
#define WAIT_CYCLE_POSE_ATLAS_QUANTA 28
#endif
// CrowdLogic ON — Warm/Cold use MotionProcessNoEvents every frame (never clock-skip).
#ifndef ENABLE_CROWD_LOGIC_SCHEDULER
#define ENABLE_CROWD_LOGIC_SCHEDULER 1
#endif
#ifndef CROWD_LOGIC_ALIVE_MIN
#define CROWD_LOGIC_ALIVE_MIN 200
#endif
// Tighter Hot/Warm — plaza packs were all Hot at 2500 (cold=0) so CrowdLogic did nothing.
#ifndef CROWD_LOGIC_HOT_DIST
#define CROWD_LOGIC_HOT_DIST 450.0f
#endif
#ifndef CROWD_LOGIC_WARM_DIST
#define CROWD_LOGIC_WARM_DIST 1100.0f
#endif
// ON — per-VID keys (no cross-actor share).
#ifndef ENABLE_VSINST_BONE_PALETTE_CACHE
#define ENABLE_VSINST_BONE_PALETTE_CACHE 1
#endif
// Incremental Collect — cleared on warp/select; never dereference stale cache.
#ifndef ENABLE_INCREMENTAL_VS_INST_COLLECT
#define ENABLE_INCREMENTAL_VS_INST_COLLECT 1
#endif
// Full rebuild cadence — higher = less Collect storms while plaza packs grow.
#ifndef INCREMENTAL_VS_INST_FULL_EVERY
#define INCREMENTAL_VS_INST_FULL_EVERY 8
#endif
// Dirty VID Collect slice per frame (enter FOV / create wave hitch amortize).
#ifndef VS_INST_DIRTY_COLLECT_PER_FRAME
// SoftLOD / enter-FOV dirties — was 24; slower PCs queued SoftLOD swaps for
// seconds while SkipCS kept stale mid-MI → pet/mob spikes.
#define VS_INST_DIRTY_COLLECT_PER_FRAME 64
#endif
#ifndef VS_INST_DIRTY_COLLECT_STORM
// When dirty queue is large (plaza SoftLOD wave), drain faster on weak PCs.
#define VS_INST_DIRTY_COLLECT_STORM 128
#endif
#ifndef VS_INST_DIRTY_COLLECT_STORM_MIN
#define VS_INST_DIRTY_COLLECT_STORM_MIN 96
#endif
// Remotes flipping behind→visible: max full Deform resumes per frame.
#ifndef PC_ENTER_VIEW_DEFORM_PER_FRAME
#define PC_ENTER_VIEW_DEFORM_PER_FRAME 20
#endif
#ifndef LOD_SWITCH_BUDGET_PER_FRAME
// SoftLOD must catch up under Extreme crowdPull (2.2) — 48 left high-poly sticky.
#define LOD_SWITCH_BUDGET_PER_FRAME 96u
#endif
#ifndef ENABLE_GRASS_DISTANCE_TAPER
#define ENABLE_GRASS_DISTANCE_TAPER 1
#endif
// IdlePoseBank: WAIT mounts share 1 GPU palette + skip Granny on followers.
// FORCE OFF — SkipSharedPose + skip Motion froze / "replay" gallop on mounts.
#ifdef ENABLE_MOUNT_IDLE_POSE_BANK
#undef ENABLE_MOUNT_IDLE_POSE_BANK
#endif
#define ENABLE_MOUNT_IDLE_POSE_BANK 0
#ifndef MOUNT_IDLE_POSE_BANK_MIN
#define MOUNT_IDLE_POSE_BANK_MIN 4
#endif
// GPU WAIT bone-share OFF — on RUN→WAIT, Flush snapped all idle same-GR2
// mounts/PCs to one donor pose (looked like anim reset / stop-lag).
#ifdef ENABLE_MOUNT_GPU_POSE_SHARE
#undef ENABLE_MOUNT_GPU_POSE_SHARE
#endif
#define ENABLE_MOUNT_GPU_POSE_SHARE 0
#ifndef MOUNT_GPU_POSE_SHARE_MIN
#define MOUNT_GPU_POSE_SHARE_MIN 2
#endif
#ifdef ENABLE_PC_RACE_GPU_POSE_SHARE
#undef ENABLE_PC_RACE_GPU_POSE_SHARE
#endif
#define ENABLE_PC_RACE_GPU_POSE_SHARE 0
#ifndef PC_RACE_GPU_POSE_SHARE_MIN
#define PC_RACE_GPU_POSE_SHARE_MIN 2
#endif
// Enemy/pet WAIT GPU palette pack (MOB_SHARED_POSE already 0) — same snap on stop.
#ifndef ENABLE_WAIT_GPU_BONE_PACK
#define ENABLE_WAIT_GPU_BONE_PACK 0
#endif
// Coalesce all same-GR2 horses into one VS_INST batch (ignore per-instance DDS noise).
#ifndef ENABLE_MOUNT_BATCH_MODEL_KEY
#define ENABLE_MOUNT_BATCH_MODEL_KEY 1
#endif
// Same for PC PART_MAIN — SkinKey DDS splits every unique costume into size-1 batches.
#ifndef ENABLE_PC_BODY_BATCH_MODEL_KEY
#define ENABLE_PC_BODY_BATCH_MODEL_KEY 1
#endif
// Mount MeshDeform batch OFF — caused invisible horses. Solo CS only (stable).
// ON — ridden horse leftovers (!VS_INST SkipCS) join MeshDeform mega-batch.
// F9 FULL STRESS: batch=0 while single≈267 — SHORSE forced Allowed=false.
#ifndef ENABLE_MOUNT_MESH_DEFORM_BATCH
#define ENABLE_MOUNT_MESH_DEFORM_BATCH 1
#endif
#ifndef MESH_DEFORM_BATCH_MAX_ENTS
#define MESH_DEFORM_BATCH_MAX_ENTS 512
#endif
#ifndef MESH_DEFORM_BATCH_MAX_OUTPUT_BYTES
#define MESH_DEFORM_BATCH_MAX_OUTPUT_BYTES (128u * 1024u * 1024u)
#endif

// Crowd split lists ON — Update/Deform run SERIAL (Granny binding_cache not MT-safe).
// CGrannyApiLock guards PlayControlledAnimation / Sample / SetModelClock.
// Dead work: shared-pose followers purged — partition+dual list scanned every frame
// at 600+ alive for almost nothing. Keep serial Update only.
#ifndef ENABLE_CHAR_PARALLEL_UPDATE
#define ENABLE_CHAR_PARALLEL_UPDATE 0
#endif
#ifndef ENABLE_CHAR_PARALLEL_DEFORM
#define ENABLE_CHAR_PARALLEL_DEFORM 1
#endif

// TextTail: outline soft only. NEVER name-only / guild / title / grade strip for PC.
#ifdef ENABLE_TEXTTAIL_CROWD_SOFT
#undef ENABLE_TEXTTAIL_CROWD_SOFT
#endif
#define ENABLE_TEXTTAIL_CROWD_SOFT 1
#ifdef TEXTTAIL_CROWD_NAME_ONLY_ALIVE
#undef TEXTTAIL_CROWD_NAME_ONLY_ALIVE
#endif
#define TEXTTAIL_CROWD_NAME_ONLY_ALIVE 280
#ifndef TEXTTAIL_NEAR_PC_MAX
#define TEXTTAIL_NEAR_PC_MAX 64
#endif
#ifndef TEXTTAIL_NEAR_ENEMY_MAX
#define TEXTTAIL_NEAR_ENEMY_MAX 48
#endif
#ifndef TEXTTAIL_NEAR_STONE_MAX
#define TEXTTAIL_NEAR_STONE_MAX 24
#endif
#ifndef TEXTTAIL_RENDER_MAX
#define TEXTTAIL_RENDER_MAX 140
#endif
#ifndef CROWD_TEXTTAIL_MAX
#define CROWD_TEXTTAIL_MAX 110
#endif
#ifndef CROWD_TEXTTAIL_ALIVE
#define CROWD_TEXTTAIL_ALIVE 280
#endif

// Mounted horse/rider VS_INST OFF until palette path is bone-safe (shards in stress packs).

// ---------------------------------------------------------------------------
// 6) DIAGNOSTICS — default OFF (disk I/O spikes under stress)
// ---------------------------------------------------------------------------
#undef ENABLE_MOB_VIS_DIAG
#define ENABLE_MOB_VIS_DIAG 0
#undef ENABLE_MOB_MESH_EXPLODE_DIAG
#define ENABLE_MOB_MESH_EXPLODE_DIAG 0
#ifndef ENABLE_MOB_VS_INST_LOG
#define ENABLE_MOB_VS_INST_LOG 0
#endif
#ifndef ENABLE_METIN_VIS_DIAG
#define ENABLE_METIN_VIS_DIAG 0
#endif
#ifndef ENABLE_FPS_BOTTLENECK_LOG
#define ENABLE_FPS_BOTTLENECK_LOG 0
#endif
#ifndef ENABLE_PLAYER_FPSLAG_LOG
#define ENABLE_PLAYER_FPSLAG_LOG 0
#endif
// Engine perf refactor diag → logs/engine_perf_diag.txt (flags + batch + MT + skin 1Hz).
#ifndef ENABLE_ENGINE_PERF_DIAG_LOG
#define ENABLE_ENGINE_PERF_DIAG_LOG 0
#endif
// Legacy messi_log.txt — replaced by ENABLE_RENDER_COST_LOG.
#ifndef ENABLE_MESSI_LOG
#define ENABLE_MESSI_LOG 0
#endif
// Detailed render cost inventory → logs/render_cost_log.txt (1 Hz).
#ifndef ENABLE_RENDER_COST_LOG
#define ENABLE_RENDER_COST_LOG 0 // v87: off (3.8 MB/min + GPU pass queries); 1 only while profiling
#endif
// Shared inventory helpers (VisitLiveEffects, bone counts, water RT sizes, …).
#if (defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG) || (defined(ENABLE_MESSI_LOG) && ENABLE_MESSI_LOG)
#define AMERIA_DETAIL_SCENE_LOG 1
#else
#define AMERIA_DETAIL_SCENE_LOG 0
#endif
// engine_perf_hub.txt one-liner (off — covered by render_cost_log).
#ifndef ENABLE_ENGINE_PERF_HUB_LOG
#define ENABLE_ENGINE_PERF_HUB_LOG 0
#endif
#define ENABLE_PLAYER_TRACE_FILE_LOG 0
#define ENABLE_METIN_TRACE_FILE_LOG 0
#define ENABLE_MOB_TRACE_FILE_LOG 0
#define ENABLE_PIPELINE_DEBUG_FILE_LOG 0
