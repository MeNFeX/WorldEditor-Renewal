#pragma once

#ifdef ENABLE_CASUAL_MODE_SYSTEM

#include <string>
#include <vector>

#include "../EterBase/Singleton.h"

enum ECasualModeBenefitType
{
	CASUAL_BENEFIT_NONE = 0,
	CASUAL_BENEFIT_DUNGEON_COOLDOWN = 1,
	CASUAL_BENEFIT_APPLY_BONUS = 2,
	CASUAL_BENEFIT_DROP_BONUS = 3,
	CASUAL_BENEFIT_DUNGEON_SKIP = 4,
};

enum ECasualModeRestrictionType
{
	CASUAL_RESTRICTION_NONE = 0,
	CASUAL_RESTRICTION_STONE_LIMIT = 1,
	CASUAL_RESTRICTION_FRAGMENT_LIMIT = 2,
	CASUAL_RESTRICTION_DUNGEON_DECREASE_LIMIT = 3,
};

struct TCasualModeBonusConfig
{
	BYTE bApplyOn;
	long lApplyValue;
};

struct TCasualModeBenefitConfig
{
	BYTE bType;
	int iValue;
	std::vector<TCasualModeBonusConfig> vecBonuses;
};

struct TCasualModeRestrictionConfig
{
	BYTE bType;
	int iLimit;
};

struct TCasualModeCategoryConfig
{
	int iId;
	int iMinLevel;
	std::vector<TCasualModeBenefitConfig> vecBenefits;
	std::vector<TCasualModeRestrictionConfig> vecRestrictions;
};

class CPythonCasualModeConfig : public CSingleton<CPythonCasualModeConfig>
{
public:
	CPythonCasualModeConfig();
	virtual ~CPythonCasualModeConfig();

	bool Load(const char* localePathCommon, const char* localePath);
	void Clear();

	bool IsLoaded() const { return m_bLoaded; }

	DWORD GetFragmentVnumCount() const { return static_cast<DWORD>(m_vecFragmentVnums.size()); }
	DWORD GetFragmentVnum(DWORD dwIndex) const;

	const TCasualModeCategoryConfig* GetCategoryForLevel(int iLevel) const;
	const TCasualModeCategoryConfig* GetCategoryById(int iCategory) const;
	int GetCategoryMinLevel(int iCategory) const;
	int GetDungeonDecrease(int iLevel) const;

private:
	bool m_bLoaded;
	bool m_bEnabled;
	int m_iMinLevel;
	std::vector<DWORD> m_vecFragmentVnums;
	std::vector<TCasualModeCategoryConfig> m_vecCategories;

	void LoadDefaultConfig();
};

#endif
