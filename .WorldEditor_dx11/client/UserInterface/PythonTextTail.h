#pragma once

#include "../eterBase/Singleton.h"
#include <unordered_set>
#include <unordered_map>
#include <vector>
#include <string>
#define ENABLE_MOB_STACK_NAME
#ifdef ENABLE_MOB_STACK_NAME
#define MOB_STACK_NAME_WORLD_DIST 100.0f
#define MOB_STACK_GRID_CELL 700.0f
#define MOB_STACK_MAX_GROUP_SIZE 64
#define MOB_STACK_MIN_MERGE_COUNT 3
#define MOB_STACK_NAME_ANCHOR_SMOOTH 0.15f
// Same cell+name with many mobs: skip O(n²) union-find (crowd FPS).
#ifndef MOB_STACK_FAST_CROWD_N
#define MOB_STACK_FAST_CROWD_N 40
#endif

struct SMobStackWorldAnchor
{
	float x, y, z;
};
#endif

class CPythonTextTail : public CSingleton<CPythonTextTail>
{
	public:
		typedef struct STextTail
		{
			CGraphicTextInstance*			pTextInstance;
			CGraphicTextInstance*			pOwnerTextInstance;

			CGraphicMarkInstance*			pMarkInstance;
			CGraphicTextInstance*			pGuildNameTextInstance;

			CGraphicTextInstance*			pTitleTextInstance;
			bool							bForceTitleOutline;
			DWORD							dwTitleOutlineColor;

#if defined(WJ_COMBAT_ZONE)
			CGraphicImageInstance*			pCombatZoneRankInstance;
#endif
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
			CGraphicImageInstance*			pLanguageInstance;
#endif
#ifdef ENABLE_PLAYTIME_ICON
			CGraphicImageInstance*			pPlayTimeInstance;
#endif
#ifdef __ARENA_LEAGUE__
			CGraphicImageInstance*			pArenaLeagueDivisionInstance;
			CGraphicTextInstance*			pArenaLeagueDivisionTitleInstance;
#endif
#ifdef __ACHIEVEMENT__
			CGraphicTextInstance*			pAchievementTitleTextInstance;
#endif
#ifdef ENABLE_GAME_STATISTICS
			CGraphicImageInstance*			pRankingNamePlateBgInstance;
			CGraphicImageInstance*			pRankingNamePlateInstance;
			CGraphicTextInstance*			pRankingNamePlateTextInstance;
			BYTE							bRankingTitlePlace;
			BYTE							bRankingSpriteFrame;
			DWORD							dwRankingSpriteTime;
#endif
#ifdef ENABLE_AFK_SYSTEM
			CGraphicTextInstance*			pAfkTextInstance;
#endif
			CGraphicTextInstance*			pLevelTextInstance;
#if defined(__BL_BATTLE_ROYALE__)
			CGraphicImageInstance*			pBattleRoyaleCrownImageInstance;
#endif
#ifdef ENABLE_LEGENDARY_METIN_STONE
			CGraphicTextInstance*			pTimerTextInstance;
			DWORD							dwTimerEndTime;
#endif

			CGraphicObjectInstance *		pOwner;

			DWORD							dwVirtualID;
#ifdef ENABLE_FIX_GUILD_NONAME
			DWORD							dwGuildID;
#endif

			float							x, y, z;
			float							fDistanceFromPlayer;
			Color						Color;
			BOOL							bNameFlag;

			float							xStart, yStart;
			float							xEnd, yEnd;

			DWORD							LivingTime;

			float							fHeight;

			// Last screen pos that had Arrange (SetPosition+Text::Update). Skip rearrange if unchanged.
			float							xArranged, yArranged, zArranged;
			bool							bArrangeValid;
			// Chrome (guild/title/lv/icons) laid out — position-only updates reuse it.
			bool							bChromeLayoutValid;
			bool							bIsStone;
			bool							bIsEnemy;
			bool							bIsPC;
			bool							bStoneNameActive; // LOD gate for stone + enemy + PC names

#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
			int								ownerTime;
			std::string						ownerName;
			bool							isMineItem;
#endif
			bool							ownerOnlyCanSee = false;
			STextTail() {}
			virtual ~STextTail() {}
		} TTextTail;

		typedef std::map<DWORD, TTextTail*>		TTextTailMap;
		typedef std::list<TTextTail*>			TTextTailList;
		typedef TTextTailMap					TChatTailMap;

	public:
		CPythonTextTail(void);
		virtual ~CPythonTextTail(void);

		void GetInfo(std::string* pstInfo);
		size_t GetCharacterTailCount() const { return m_CharacterTextTailMap.size(); }
		size_t GetItemTailCount() const { return m_ItemTextTailMap.size(); }
		size_t GetChatTailCount() const { return m_ChatTailMap.size(); }

		void Initialize();
		void Destroy();
		void Clear();

		void UpdateAllTextTail();
		void UpdateShowingTextTail();
		void Render();

		void ArrangeTextTail();
		void HideAllTextTail();
		void ShowAllTextTail();
		void ShowCharacterTextTail(DWORD VirtualID);
		void ShowItemTextTail(DWORD VirtualID);

		// Python AlwaysShowName / Alt ShowName — when false, skip full-map TextTail work.
		void SetNamesVisible(bool visible) { m_bNamesVisible = visible; }
		bool IsNamesVisible() const { return m_bNamesVisible; }

#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
		bool RegisterCharacterTextTail(DWORD dwGuildID, BYTE dwNewIsGuildName, DWORD dwVirtualID, const Color & c_rColor, float fAddHeight=10.0f);
#else
		bool RegisterCharacterTextTail(DWORD dwGuildID, DWORD dwVirtualID, const Color & c_rColor, float fAddHeight=10.0f);
#endif
#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
		void RegisterItemTextTail(DWORD VirtualID, const char * c_szText, int ownerTime, CGraphicObjectInstance * pOwner, const Color itemColor = Color(1.0f, 1.0f, 1.0f, 1.0f));
#else
		void RegisterItemTextTail(DWORD VirtualID, const char * c_szText, CGraphicObjectInstance * pOwner);
#endif

		void RegisterChatTail(DWORD VirtualID, const char * c_szChat);
		void RegisterInfoTail(DWORD VirtualID, const char * c_szChat);
		void SetCharacterTextTailColor(DWORD VirtualID, const Color & c_rColor);
#ifdef __GUILD_NAMECOLOR_SYSTEM__
		void SetGuildNameColor(DWORD VirtualID);
#endif
#ifdef ENABLE_EXTENDED_ITEMNAME_ON_GROUND
		void SetItemTextTailOwner(DWORD dwVID, const char * c_szName, bool isRealName = false);
#else
		void SetItemTextTailOwner(DWORD dwVID, const char * c_szName);
#endif
		void DeleteCharacterTextTail(DWORD VirtualID);
		void DeleteItemTextTail(DWORD VirtualID);

		int Pick(int ixMouse, int iyMouse);
		void SelectItemName(DWORD dwVirtualID);

		bool GetTextTailPosition(DWORD dwVID, float* px, float* py, float* pz);
		bool IsChatTextTail(DWORD dwVID);

		void EnablePKTitle(BOOL bFlag);
		void AttachTitle(DWORD dwVID, const char * c_szName, const Color& c_rColor, DWORD dwOutlineColor = 0);
		void DetachTitle(DWORD dwVID);

#ifdef ENABLE_AFK_SYSTEM
		void SetAfkTag(const char * c_szText);
		void AttachAfk(DWORD dwVID);
		void DetachAfk(DWORD dwVID);
#endif

		void AttachLevel(DWORD dwVID, const char* c_szText, const Color& c_rColor);
		void DetachLevel(DWORD dwVID);
		void SetShadowBanMark(DWORD dwVID, bool bMark);

#ifdef ENABLE_LEGENDARY_METIN_STONE
		void AttachStoneTimer(DWORD dwVID, DWORD dwEndTimestamp);
		void DetachStoneTimer(DWORD dwVID);
		void ApplyPendingStoneTimer(DWORD dwVID);
		DWORD GetStoneTimerEndTime(DWORD dwVID) const;
#endif
#ifdef ENABLE_YOHARA_SYSTEM
		void AttachConquerorLevel(DWORD dwVID, const char* c_szText);
#endif

#ifdef __ARENA_LEAGUE__
		void AttachArenaLeagueDivision(DWORD dwVID, int iDivision);
		void DetachArenaLeagueDivision(DWORD dwVID);
		void UpdateArenaLeagueDivision(DWORD dwVID);
#endif

#ifdef __ACHIEVEMENT__
		void AttachAchievementTitle(DWORD dwVID, const char* c_szName, const Color& c_rColor, const Color* pOutlineColor = NULL);
		void DetachAchievementTitle(DWORD dwVID);
#endif

#ifdef ENABLE_GAME_STATISTICS
		void AttachRankingNamePlate(DWORD dwVID, BYTE bPlace, const char* c_szText, const Color& c_rColor);
		void DetachRankingNamePlate(DWORD dwVID);
#endif

#ifdef ENABLE_DEBUG_OVERLAY
		DWORD GetLastNameActiveCount() const { return m_dwLastNameActive; }
		DWORD GetLastNameCulledCount() const { return m_dwLastNameCulled; }
		DWORD GetLastNameRenderedCount() const { return m_dwLastNameRendered; }
		DWORD GetLastNameRenderSkippedCount() const { return m_dwLastNameRenderSkipped; }
		DWORD GetCharacterTextTailCount() const { return static_cast<DWORD>(m_CharacterTextTailList.size()); }
		DWORD GetItemTextTailCount() const { return static_cast<DWORD>(m_ItemTextTailList.size()); }
		DWORD GetChatTextTailCount() const { return static_cast<DWORD>(m_ChatTailMap.size()); }
#endif

#ifdef __GUILD_NAMECOLOR_SYSTEM__
		void UpdateGuildNameColor(DWORD dwGuildID);
#endif
#ifdef ENABLE_FIX_GUILD_NONAME
		void UpdateGuildNameByID(DWORD dwGuildID, const char* c_szName);
#endif

	protected:
		TTextTail * RegisterTextTail(DWORD dwVirtualID, const char * c_szText, CGraphicObjectInstance * pOwner, float fHeight, const Color & c_rColor, const char* displayName= nullptr);
		
		void DeleteTextTail(TTextTail * pTextTail);

		void UpdateTextTail(TTextTail * pTextTail);
		void RenderTextTailBox(TTextTail * pTextTail);
		void RenderTextTailName(TTextTail * pTextTail);
		void UpdateDistance(const TPixelPosition & c_rCenterPosition, TTextTail * pTextTail);

		bool isIn(TTextTail * pSource, TTextTail * pTarget);

#ifdef ENABLE_MOB_STACK_NAME
		std::string GetBaseNameFromTextTail(TTextTail* pTextTail);
		void RefreshMobNameStacks();
		void ProjectTextTailAtWorldPoint(TTextTail* pTextTail, const SMobStackWorldAnchor& worldPos);
#endif

	protected:
#ifdef ENABLE_AFK_SYSTEM
		std::string					m_strAfkTag;
#endif
		TTextTailMap				m_CharacterTextTailMap;
		TTextTailMap				m_ItemTextTailMap;
		TChatTailMap				m_ChatTailMap;

		TTextTailList				m_CharacterTextTailList;
		TTextTailList				m_ItemTextTailList;
		// v109 (ATH64_ITEMTAIL_FAST_SHOW): O(1) membership mirror of m_ItemTextTailList
		// (ShowItemTextTail did std::find over the list for every item, every frame).
		// Unconditional member -> identical class layout in every TU.
		std::unordered_set<TTextTail*>	m_ItemTextTailShownSet;
		std::unordered_set<TTextTail*>	m_CharacterTextTailSet;

#ifdef ENABLE_LEGENDARY_METIN_STONE
		std::map<DWORD, DWORD>	m_PendingStoneTimerMap;
		std::map<DWORD, DWORD>	m_StoneTimerMap;
		std::map<DWORD, std::string>	m_StoneOrigNameMap;
#endif

	private:
		bool						m_bNamesVisible;
		CDynamicPool<STextTail>		m_TextTailPool;
#ifdef ENABLE_MOB_STACK_NAME
		// Hash maps: rebuilt every frame for thousands of mob/metin tails (std::map
		// node churn + log N compares was most of the 5 ms "Nameplates" bucket).
		std::unordered_map<DWORD, std::string>	m_OriginalNameMap;
		std::unordered_map<DWORD, std::string>	m_kLastStackLabelMap;
		std::unordered_map<TTextTail*, int>		m_kStackCountMap;
		std::unordered_map<TTextTail*, TTextTail*>	m_kMemberToLeaderMap;
		std::unordered_map<DWORD, SMobStackWorldAnchor>	m_kStackAnchorWorldMap;
		std::vector<TTextTail*>			m_kStackTargets;
#endif
#ifdef ENABLE_DEBUG_OVERLAY
		DWORD						m_dwLastNameActive;
		DWORD						m_dwLastNameCulled;
		DWORD						m_dwLastNameRendered;
		DWORD						m_dwLastNameRenderSkipped;
#endif
};
