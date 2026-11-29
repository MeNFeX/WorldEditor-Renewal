#include "StdAfx.h"

#ifdef ENABLE_CASUAL_MODE_SYSTEM

#ifdef snprintf
#undef snprintf
#endif

#include <json.hpp>

#include "PythonCasualModeConfig.h"
#include "../EterPack/EterPackManager.h"
#include "../GameLib/ItemData.h"

namespace
{
	bool LoadTextFromPack(const char* pszPath, std::string& outText)
	{
		if (!pszPath || !*pszPath)
			return false;

		CMappedFile kFile;
		LPCVOID pvData = nullptr;
		if (!CEterPackManager::Instance().Get(kFile, pszPath, &pvData, __FUNCTION__))
			return false;

		if (!pvData || kFile.Size() == 0)
			return false;

		outText.assign(static_cast<const char*>(pvData), kFile.Size());
		return true;
	}

	void MergeJson(nlohmann::json& base, const nlohmann::json& overlay)
	{
		if (!overlay.is_object())
			return;

		for (const auto& it : overlay.items())
		{
			if (it.key().front() == '_')
				continue;
			if (it.key() == "fragment_vnums" && it.value().is_array() && it.value().empty())
				continue;
			if (it.key() == "fragment_items" && it.value().is_array() && it.value().empty())
				continue;
			if (it.key() == "categories" && it.value().is_array() && it.value().empty())
				continue;

			base[it.key()] = it.value();
		}
	}

	bool ParseJsonText(const std::string& stText, nlohmann::json& outJson)
	{
		if (stText.empty())
			return false;

		try
		{
			outJson = nlohmann::json::parse(stText.begin(), stText.end());
			return true;
		}
		catch (const std::exception& e)
		{
			TraceError("CPythonCasualModeConfig: parse error: %s", e.what());
			return false;
		}
	}

	void ParseFragmentItems(const nlohmann::json& jf, std::vector<DWORD>& outVnums)
	{
		outVnums.clear();

		if (jf.contains("fragment_items") && jf["fragment_items"].is_array())
		{
			for (const auto& itemJson : jf["fragment_items"])
			{
				if (itemJson.is_object())
				{
					const DWORD dwVnum = itemJson.value("vnum", 0);
					if (dwVnum)
						outVnums.push_back(dwVnum);
				}
				else if (itemJson.is_number_unsigned() || itemJson.is_number_integer())
				{
					outVnums.push_back(itemJson.get<DWORD>());
				}
			}
		}

		if (outVnums.empty() && jf.contains("fragment_vnums") && jf["fragment_vnums"].is_array())
		{
			for (const auto& v : jf["fragment_vnums"])
				outVnums.push_back(v.get<DWORD>());
		}
	}

	bool ParseApplyEntry(const nlohmann::json& applyJson, TCasualModeBonusConfig& outBonus)
	{
		if (applyJson.is_array() && applyJson.size() >= 2)
		{
			outBonus.bApplyOn = applyJson[0].get<BYTE>();
			outBonus.lApplyValue = applyJson[1].get<long>();
			return true;
		}

		if (applyJson.is_object())
		{
			outBonus.bApplyOn = applyJson.value("apply_on", static_cast<BYTE>(0));
			outBonus.lApplyValue = applyJson.value("value", 0L);
			return outBonus.bApplyOn != 0 || outBonus.lApplyValue != 0;
		}

		return false;
	}
}

CPythonCasualModeConfig::CPythonCasualModeConfig()
	: m_bLoaded(false)
	, m_bEnabled(false)
	, m_iMinLevel(30)
{
}

CPythonCasualModeConfig::~CPythonCasualModeConfig()
{
}

void CPythonCasualModeConfig::Clear()
{
	m_bLoaded = false;
	m_bEnabled = false;
	m_iMinLevel = 30;
	m_vecFragmentVnums.clear();
	m_vecCategories.clear();
}

DWORD CPythonCasualModeConfig::GetFragmentVnum(DWORD dwIndex) const
{
	if (dwIndex >= m_vecFragmentVnums.size())
		return 0;

	return m_vecFragmentVnums[dwIndex];
}

const TCasualModeCategoryConfig* CPythonCasualModeConfig::GetCategoryForLevel(int iLevel) const
{
	const TCasualModeCategoryConfig* pBest = nullptr;

	for (size_t i = 0; i < m_vecCategories.size(); ++i)
	{
		const TCasualModeCategoryConfig& category = m_vecCategories[i];
		if (iLevel >= category.iMinLevel)
		{
			if (!pBest || category.iId > pBest->iId)
				pBest = &m_vecCategories[i];
		}
	}

	return pBest;
}

const TCasualModeCategoryConfig* CPythonCasualModeConfig::GetCategoryById(int iCategory) const
{
	if (iCategory <= 0)
		return nullptr;

	for (size_t i = 0; i < m_vecCategories.size(); ++i)
	{
		if (m_vecCategories[i].iId == iCategory)
			return &m_vecCategories[i];
	}

	return nullptr;
}

int CPythonCasualModeConfig::GetCategoryMinLevel(int iCategory) const
{
	const TCasualModeCategoryConfig* pCategory = GetCategoryById(iCategory);
	return pCategory ? pCategory->iMinLevel : 0;
}

int CPythonCasualModeConfig::GetDungeonDecrease(int iLevel) const
{
	const TCasualModeCategoryConfig* pCategory = GetCategoryForLevel(iLevel);
	if (!pCategory)
		return 0;

	for (size_t i = 0; i < pCategory->vecRestrictions.size(); ++i)
	{
		const TCasualModeRestrictionConfig& restriction = pCategory->vecRestrictions[i];
		if (restriction.bType == CASUAL_RESTRICTION_DUNGEON_DECREASE_LIMIT)
			return restriction.iLimit;
	}

	return 0;
}

void CPythonCasualModeConfig::LoadDefaultConfig()
{
	m_bEnabled = true;
	m_iMinLevel = 30;
	m_vecFragmentVnums.clear();
	m_vecFragmentVnums.push_back(76806);
	m_vecFragmentVnums.push_back(76807);
	m_vecFragmentVnums.push_back(76808);
	m_vecFragmentVnums.push_back(76809);
	m_vecFragmentVnums.push_back(76810);
	m_vecFragmentVnums.push_back(35642);
	m_vecFragmentVnums.push_back(30760);
	m_vecCategories.clear();

	TCasualModeCategoryConfig cat1;
	cat1.iId = 1;
	cat1.iMinLevel = 30;

	TCasualModeBenefitConfig benefitCd;
	benefitCd.bType = CASUAL_BENEFIT_DUNGEON_COOLDOWN;
	benefitCd.iValue = 30;
	cat1.vecBenefits.push_back(benefitCd);

	TCasualModeBenefitConfig benefitSkip;
	benefitSkip.bType = CASUAL_BENEFIT_DUNGEON_SKIP;
	benefitSkip.iValue = 1;
	cat1.vecBenefits.push_back(benefitSkip);

	TCasualModeBenefitConfig benefitApply;
	benefitApply.bType = CASUAL_BENEFIT_APPLY_BONUS;
	benefitApply.iValue = 0;
	TCasualModeBonusConfig bonusDrop;
	bonusDrop.bApplyOn = CItemData::APPLY_ITEM_DROP_BONUS;
	bonusDrop.lApplyValue = 20;
	benefitApply.vecBonuses.push_back(bonusDrop);
	TCasualModeBonusConfig bonusExp;
	bonusExp.bApplyOn = CItemData::APPLY_EXP_DOUBLE_BONUS;
	bonusExp.lApplyValue = 10;
	benefitApply.vecBonuses.push_back(bonusExp);
	cat1.vecBenefits.push_back(benefitApply);

	TCasualModeBenefitConfig benefitDrop;
	benefitDrop.bType = CASUAL_BENEFIT_DROP_BONUS;
	benefitDrop.iValue = 20;
	cat1.vecBenefits.push_back(benefitDrop);

	TCasualModeRestrictionConfig restStone;
	restStone.bType = CASUAL_RESTRICTION_STONE_LIMIT;
	restStone.iLimit = 1250;
	cat1.vecRestrictions.push_back(restStone);

	TCasualModeRestrictionConfig restFragment;
	restFragment.bType = CASUAL_RESTRICTION_FRAGMENT_LIMIT;
	restFragment.iLimit = 125;
	cat1.vecRestrictions.push_back(restFragment);

	TCasualModeRestrictionConfig restDungeon;
	restDungeon.bType = CASUAL_RESTRICTION_DUNGEON_DECREASE_LIMIT;
	restDungeon.iLimit = 1;
	cat1.vecRestrictions.push_back(restDungeon);

	m_vecCategories.push_back(cat1);
}

bool CPythonCasualModeConfig::Load(const char* localePathCommon, const char* localePath)
{
	Clear();

	nlohmann::json jMerged;
	std::string stCommonText;
	std::string stLocaleText;
	char szPath[256];
	bool bLoadedAny = false;

	if (localePathCommon && *localePathCommon)
	{
		snprintf(szPath, sizeof(szPath), "%s/casual_mode.json", localePathCommon);
		if (LoadTextFromPack(szPath, stCommonText))
		{
			nlohmann::json jCommon;
			if (ParseJsonText(stCommonText, jCommon))
			{
				jMerged = jCommon;
				bLoadedAny = true;
				Tracenf("LoadLocaleData - CasualModeConfig loaded %s", szPath);
			}
		}
	}

	if (localePath && *localePath)
	{
		snprintf(szPath, sizeof(szPath), "%s/casual_mode.json", localePath);
		if (LoadTextFromPack(szPath, stLocaleText))
		{
			nlohmann::json jLocale;
			if (ParseJsonText(stLocaleText, jLocale))
			{
				if (jMerged.is_null() || jMerged.empty())
					jMerged = jLocale;
				else
					MergeJson(jMerged, jLocale);

				bLoadedAny = true;
				Tracenf("LoadLocaleData - CasualModeConfig merged %s", szPath);
			}
		}
	}

	if (!bLoadedAny || jMerged.is_null() || jMerged.empty())
	{
		Tracenf("LoadLocaleData - CasualModeConfig not found, using defaults");
		LoadDefaultConfig();
		m_bLoaded = true;
		return true;
	}

	m_bEnabled = jMerged.value("enabled", true);
	m_iMinLevel = jMerged.value("min_level", 30);

	m_vecFragmentVnums.clear();
	ParseFragmentItems(jMerged, m_vecFragmentVnums);

	m_vecCategories.clear();
	if (jMerged.contains("categories") && jMerged["categories"].is_array())
	{
		for (const auto& catJson : jMerged["categories"])
		{
			TCasualModeCategoryConfig cat;
			cat.iId = catJson.value("id", 0);
			cat.iMinLevel = catJson.value("min_level", m_iMinLevel);

			if (catJson.contains("benefits") && catJson["benefits"].is_array())
			{
				for (const auto& benJson : catJson["benefits"])
				{
					TCasualModeBenefitConfig benefit;
					benefit.bType = benJson.value("type", CASUAL_BENEFIT_NONE);
					benefit.iValue = benJson.value("value", 0);

					if (benJson.contains("apply") && benJson["apply"].is_array())
					{
						for (const auto& applyJson : benJson["apply"])
						{
							TCasualModeBonusConfig bonus;
							if (ParseApplyEntry(applyJson, bonus))
								benefit.vecBonuses.push_back(bonus);
						}
					}

					cat.vecBenefits.push_back(benefit);
				}
			}

			if (catJson.contains("restrictions") && catJson["restrictions"].is_array())
			{
				for (const auto& resJson : catJson["restrictions"])
				{
					TCasualModeRestrictionConfig restriction;
					restriction.bType = resJson.value("type", CASUAL_RESTRICTION_NONE);
					restriction.iLimit = resJson.value("limit", 0);
					cat.vecRestrictions.push_back(restriction);
				}
			}

			m_vecCategories.push_back(cat);
		}
	}

	if (m_vecCategories.empty())
	{
		Tracenf("CPythonCasualModeConfig: categories empty, using defaults");
		LoadDefaultConfig();
	}

	m_bLoaded = true;
	return true;
}

#endif
