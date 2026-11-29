#pragma once

#include "InstanceBase.h"
#include "Packet.h"

struct SNetworkActorData
{
	std::string m_stName;
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
	BYTE m_stLanguage;
#endif
	CAffectFlagContainer	m_kAffectFlags;

	BYTE	m_bType;
	DWORD	m_dwVID;
	DWORD	m_dwStateFlags;
	DWORD	m_dwEmpireID;
	DWORD	m_dwRace;
	DWORD	m_dwMovSpd;
	DWORD	m_dwAtkSpd;
	FLOAT	m_fRot;
	long	m_lCurX;
	long	m_lCurY;
	long	m_lSrcX;
	long	m_lSrcY;
	long	m_lDstX;
	long	m_lDstY;


	DWORD	m_dwServerSrcTime;
	DWORD	m_dwClientSrcTime;
	DWORD	m_dwDuration;

	DWORD	m_dwArmor;
	DWORD	m_dwWeapon;
	DWORD	m_dwHair;
	#ifdef ENABLE_SASH_SYSTEM
	DWORD	m_dwSash;
	#endif
	DWORD	m_dwArrowType;

	DWORD	m_dwOwnerVID;

#ifdef ENABLE_ALIGNMENT_SYSTEM
	int		m_sAlignment;
#else
	short	m_sAlignment;
#endif
	BYTE	m_byPKMode;
#ifdef ENABLE_PLAYTIME_ICON
	DWORD	m_dwPlayTime;
#endif
	DWORD	m_dwMountVnum;
#if defined(WJ_COMBAT_ZONE)
	BYTE combat_zone_rank;
	DWORD combat_zone_points;
#endif
#ifdef ENABLE_SHINING_SYSTEM
	DWORD	m_dwShining[CHR_SHINING_NUM];
#endif
	DWORD	m_dwGuildID;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	BYTE	m_dwNewIsGuildName;
#endif
	DWORD	m_dwLevel;
#ifdef ENABLE_YOHARA_SYSTEM
	DWORD	m_dwConquerorLevel;
#endif
#ifdef __ACHIEVEMENT__
	WORD	m_wAchievementTitle;
	BYTE	m_bAchievementCustomTitleStatus;
	char	m_szAchievementCustomTitle[ACHIEVEMENT_CUSTOM_TITLE_MAX_LEN + 1];
	BYTE	m_bAchievementCustomTitleText[3];
	BYTE	m_bAchievementCustomTitleOutline[4];
#endif
#ifdef ENABLE_GAME_STATISTICS
	BYTE	m_bRankingTitleIndex;
#endif
#ifdef ENABLE_AURA_SYSTEM
	DWORD	m_dwAura;
#endif

#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD m_dwSkillColor[ESkillColorLength::MAX_SKILL_COUNT + MAX_BUFF_COUNT][ESkillColorLength::MAX_EFFECT_COUNT];
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD m_dwEffectColor[EEffectColorLength::MAX_EFFECT_COLOR_SLOTS][EEffectColorLength::MAX_EFFECT_COLOR_LAYERS];
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	DWORD m_dwWeaponTraceColor;
#endif
#ifdef __SKILL_COSTUME__
	BYTE m_bSkillMotion[ESkillMotionLength::MAX_SKILL_COUNT + ESkillMotionLength::MAX_BUFF_COUNT];
#endif
#ifdef ENABLE_FLY_MOUNT
	long	FlyHeightData;
#endif

	SNetworkActorData();

	void SetDstPosition(DWORD dwServerTime, long lDstX, long lDstY, DWORD dwDuration);
	void SetPosition(long lPosX, long lPosY);
	void UpdatePosition();

	// NETWORK_ACTOR_DATA_COPY
	SNetworkActorData(const SNetworkActorData& src);
	void operator=(const SNetworkActorData& src);
	void __copy__(const SNetworkActorData& src);
	// END_OF_NETWORK_ACTOR_DATA_COPY
};

struct SNetworkMoveActorData
{
	DWORD	m_dwVID;
	DWORD	m_dwTime;
	long	m_lPosX;
	long	m_lPosY;
	float	m_fRot;
	DWORD	m_dwFunc;
	DWORD	m_dwArg;
	DWORD	m_dwDuration;

	SNetworkMoveActorData()
	{
		m_dwVID=0;
		m_dwTime=0;
		m_fRot=0.0f;
		m_lPosX=0;
		m_lPosY=0;
		m_dwFunc=0;
		m_dwArg=0;
		m_dwDuration=0;
	}
};

struct SNetworkAttackActorData
{
	DWORD	m_dwAttackerVID;
	DWORD	m_dwVictimVID;
	long	m_lSX;
	long	m_lSY;
	long	m_lX;
	long	m_lY;
	float	m_fSyncDestX;
	float	m_fSyncDestY;
	DWORD	m_dwBlendDuration;
	DWORD	m_dwComboMotion;
	DWORD	m_dwTime;

	SNetworkAttackActorData()
	{
		m_dwAttackerVID = 0;
		m_dwVictimVID = 0;
		m_lSX = 0;
		m_lSY = 0;
		m_lX = 0;
		m_lY = 0;
		m_fSyncDestX = 0.0f;
		m_fSyncDestY = 0.0f;
		m_dwBlendDuration = 0;
		m_dwComboMotion = 0;
		m_dwTime = 0;
	}
};

struct SNetworkUpdateActorData
{
	DWORD m_dwVID;
	DWORD m_dwGuildID;
	DWORD m_dwArmor;
	DWORD m_dwWeapon;
	DWORD m_dwHair;
	#ifdef ENABLE_SASH_SYSTEM
	DWORD	m_dwSash;
	#endif
	DWORD m_dwArrowType;

	DWORD m_dwMovSpd;
	DWORD m_dwAtkSpd;
#ifdef ENABLE_ALIGNMENT_SYSTEM
	int m_sAlignment;
#else
	short m_sAlignment;
#endif
#ifdef NEW_PET_SYSTEM
	DWORD	m_dwLevel;
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	DWORD	m_dwConquerorLevel;
#endif
	BYTE m_byPKMode;
#ifdef ENABLE_PLAYTIME_ICON
	DWORD m_dwPlayTime;
#endif
	DWORD m_dwMountVnum;
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	BYTE m_dwNewIsGuildName;
#endif
#if defined(WJ_COMBAT_ZONE)
	BYTE combat_zone_rank;
	DWORD combat_zone_points;
#endif
#ifdef ENABLE_SHINING_SYSTEM
	DWORD m_dwShining[CHR_SHINING_NUM];
#endif
#ifdef ENABLE_AURA_SYSTEM
	DWORD m_dwAura;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	DWORD m_dwSkillColor[ESkillColorLength::MAX_SKILL_COUNT + MAX_BUFF_COUNT][ESkillColorLength::MAX_EFFECT_COUNT];
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	DWORD m_dwEffectColor[EEffectColorLength::MAX_EFFECT_COLOR_SLOTS][EEffectColorLength::MAX_EFFECT_COLOR_LAYERS];
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	DWORD m_dwWeaponTraceColor;
#endif
#ifdef __SKILL_COSTUME__
	BYTE m_bSkillMotion[ESkillMotionLength::MAX_SKILL_COUNT + ESkillMotionLength::MAX_BUFF_COUNT];
#endif
#ifdef __ACHIEVEMENT__
	WORD m_wAchievementTitle;
	BYTE m_bAchievementCustomTitleStatus;
	char m_szAchievementCustomTitle[ACHIEVEMENT_CUSTOM_TITLE_MAX_LEN + 1];
	BYTE m_bAchievementCustomTitleText[3];
	BYTE m_bAchievementCustomTitleOutline[4];
#endif
#ifdef ENABLE_GAME_STATISTICS
	BYTE m_bRankingTitleIndex;
#endif
	DWORD m_dwStateFlags; // ���� Create ���� ���̴� ������
	CAffectFlagContainer m_kAffectFlags;

	SNetworkUpdateActorData()
	{
		m_dwGuildID=0;
		m_dwVID=0;
		m_dwArmor=0;
		m_dwWeapon=0;
		m_dwHair=0;
		#ifdef ENABLE_SASH_SYSTEM
		m_dwSash = 0;
		#endif
		m_dwArrowType=0;

		m_dwMovSpd=0;
		m_dwAtkSpd=0;
		m_sAlignment=0;
		m_byPKMode=0;
#ifdef ENABLE_PLAYTIME_ICON
		m_dwPlayTime=0;
#endif
		m_dwMountVnum=0;
#ifdef __ACHIEVEMENT__
		m_wAchievementTitle = 0;
		m_bAchievementCustomTitleStatus = 0;
		memset(m_szAchievementCustomTitle, 0, sizeof(m_szAchievementCustomTitle));
		m_bAchievementCustomTitleText[0] = 255;
		m_bAchievementCustomTitleText[1] = 255;
		m_bAchievementCustomTitleText[2] = 255;
		m_bAchievementCustomTitleOutline[0] = 0;
		m_bAchievementCustomTitleOutline[1] = 0;
		m_bAchievementCustomTitleOutline[2] = 0;
		m_bAchievementCustomTitleOutline[3] = 255;
#endif
#ifdef ENABLE_GAME_STATISTICS
		m_bRankingTitleIndex = 0;
#endif
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
		m_dwNewIsGuildName = 0;
#endif
#if defined(WJ_COMBAT_ZONE)
		combat_zone_rank = 0;
		combat_zone_points = 0;
#endif
#ifdef ENABLE_AURA_SYSTEM
		m_dwAura=0;
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		memset(m_dwSkillColor, 0, sizeof(m_dwSkillColor));
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		memset(m_dwEffectColor, 0, sizeof(m_dwEffectColor));
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
		m_dwWeaponTraceColor = 0;
#endif
		m_dwStateFlags=0;
		m_kAffectFlags.Clear();
	}
};

class CPythonCharacterManager;

class CNetworkActorManager : public CReferenceObject
{
	public:
		CNetworkActorManager();
		virtual ~CNetworkActorManager();

		void Destroy();

		void SetMainActorVID(DWORD dwVID);

		void RemoveActor(DWORD dwVID);
		void AppendActor(const SNetworkActorData& c_rkNetActorData);
		void UpdateActor(const SNetworkUpdateActorData& c_rkNetUpdateActorData);
		void MoveActor(const SNetworkMoveActorData& c_rkNetMoveActorData);
		void AttackActor(const SNetworkAttackActorData& c_rkNetAttackActorData);

		void SyncActor(DWORD dwVID, long lPosX, long lPosY);
		void SetActorOwner(DWORD dwOwnerVID, DWORD dwVictimVID);

		void Update();

		// Same-map / local warp: drop remote entities + ground items, keep main.
		void RemoveRemoteActorsAndGroundItems();
		// Atlas/local warp: purge remote instances AND erase non-main net dict
		// so stale pre-warp VIDs cannot rematerialize at the old spot.
		void ResetRemotesForLocalWarp(bool sameMap);
		// Call after SCRIPT_SetPixelPosition on local warp so visibility
		// rematerialize uses the new coords (not the pre-warp main pos).
		void SyncMainActorPosition();

	protected:
		void __OLD_Update();

		void __UpdateMainActor();

		bool __IsVisiblePos(long lPosX, long lPosY);
		bool __IsVisibleActor(const SNetworkActorData& c_rkNetActorData);
		bool __IsMainActorVID(DWORD dwVID);

		void __RemoveAllGroundItems();
		void __RemoveAllActors();
		void __RemoveDynamicActors();
		void __RemoveCharacterManagerActor(SNetworkActorData& rkNetActorData);

		SNetworkActorData* __FindActorData(DWORD dwVID);

		CInstanceBase* __AppendCharacterManagerActor(SNetworkActorData& rkNetActorData);
		CInstanceBase* __FindActor(SNetworkActorData& rkNetActorData);
		CInstanceBase* __FindActor(SNetworkActorData& rkNetActorData, long lDstX, long lDstY);

		CPythonCharacterManager& __GetCharacterManager();

	protected:
		DWORD m_dwMainVID;

		long m_lMainPosX;
		long m_lMainPosY;

		std::map<DWORD, SNetworkActorData> m_kNetActorDict;
		// CharacterDelete→Add on mount: recreate PC immediately (not budget drip).
		std::map<DWORD, DWORD> m_kRecentRemovedVID;
		// Local-warp grace: the server DELETEs + re-ADDs the whole view on the
		// first steps after a same-map warp. Keep those instances alive ("parked")
		// for a short time so a re-ADD refreshes them in place instead of a
		// destroy + seconds-long re-create (everything vanished when you moved).
		DWORD m_dwLocalWarpMs = 0;
		std::map<DWORD, DWORD> m_kParkedVID;
		bool __IsInLocalWarpWindow() const;
		void __PurgeParkedActors(bool bAll);
};
