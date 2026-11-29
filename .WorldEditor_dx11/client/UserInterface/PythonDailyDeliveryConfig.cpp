#include "StdAfx.h"

#ifdef ENABLE_DAILY_DELIVERY_SYSTEM

#ifdef snprintf
#undef snprintf
#endif

#include <json.hpp>

#include "PythonDailyDeliveryConfig.h"
#include "../EterPack/EterPackManager.h"

namespace
{
	using js = nlohmann::json;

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

	void MergeJson(js& base, const js& overlay)
	{
		if (!overlay.is_object())
			return;

		for (const auto& it : overlay.items())
		{
			if (it.key().front() == '_')
				continue;

			base[it.key()] = it.value();
		}
	}

	bool ParseJsonText(const std::string& stText, js& outJson)
	{
		if (stText.empty())
			return false;

		try
		{
			outJson = js::parse(stText.begin(), stText.end());
			return true;
		}
		catch (const std::exception& e)
		{
			TraceError("CPythonDailyDeliveryConfig: parse error: %s", e.what());
			return false;
		}
	}

	bool ParseConfigJson(const js& jf, TDailyDeliveryClientSettings& settings, std::vector<TDailyDeliveryClientBonus>& bonuses)
	{
		if (jf.contains("settings") && jf["settings"].is_object())
		{
			const js& jsSettings = jf["settings"];
			settings.bEnabled = jsSettings.value("enabled", true);
			settings.bElementEnabled = jsSettings.value("element_enabled", false);
			settings.iMinLevel = jsSettings.value("min_level", 1);
			settings.iCooldownSeconds = jsSettings.value("cooldown_seconds", 86400);
			settings.iBonusDurationSeconds = jsSettings.value("bonus_duration_seconds", 86400);
			settings.iChangeCostPercent = jsSettings.value("change_cost_percent", 10);
			settings.iChangeCooldownSeconds = jsSettings.value("change_cooldown_seconds", 3600);
		}

		bonuses.clear();
		if (jf.contains("bonuses") && jf["bonuses"].is_array())
		{
			for (const auto& bonusJson : jf["bonuses"])
			{
				TDailyDeliveryClientBonus bonus;
				bonus.bId = static_cast<BYTE>(bonusJson.value("id", 0));
				bonus.stTitleLocaleKey = bonusJson.value("title_locale_key", std::string());

				if (bonusJson.contains("applies") && bonusJson["applies"].is_array())
				{
					for (const auto& applyJson : bonusJson["applies"])
					{
						if (!applyJson.is_object() || !applyJson.contains("apply"))
							continue;

						TDailyDeliveryClientApply applyEntry;
						applyEntry.stApply = applyJson["apply"].get<std::string>();
						applyEntry.lValue = applyJson.value("value", 0);
						bonus.vecApplies.push_back(applyEntry);
					}
				}

				if (bonus.bId > 0 && !bonus.vecApplies.empty())
					bonuses.push_back(bonus);
			}
		}

		return !bonuses.empty();
	}
}

CPythonDailyDeliveryConfig::CPythonDailyDeliveryConfig()
{
	Clear();
}

CPythonDailyDeliveryConfig::~CPythonDailyDeliveryConfig()
{
}

void CPythonDailyDeliveryConfig::Clear()
{
	m_bLoaded = false;
	m_settings.bEnabled = true;
	m_settings.bElementEnabled = false;
	m_settings.iMinLevel = 1;
	m_settings.iCooldownSeconds = 86400;
	m_settings.iBonusDurationSeconds = 86400;
	m_settings.iChangeCostPercent = 10;
	m_settings.iChangeCooldownSeconds = 3600;
	m_vecBonuses.clear();
}

bool CPythonDailyDeliveryConfig::Load(const char* localePathCommon, const char* localePath)
{
	Clear();

	js jMerged;
	std::string stCommonText;
	std::string stLocaleText;
	char szPath[256];
	bool bLoadedAny = false;

	if (localePathCommon && *localePathCommon)
	{
		snprintf(szPath, sizeof(szPath), "%s/daily_delivery.json", localePathCommon);
		if (LoadTextFromPack(szPath, stCommonText))
		{
			js jCommon;
			if (ParseJsonText(stCommonText, jCommon))
			{
				jMerged = jCommon;
				bLoadedAny = true;
				Tracenf("LoadLocaleData - DailyDeliveryConfig loaded %s", szPath);
			}
		}
	}

	if (localePath && *localePath)
	{
		snprintf(szPath, sizeof(szPath), "%s/daily_delivery.json", localePath);
		if (LoadTextFromPack(szPath, stLocaleText))
		{
			js jLocale;
			if (ParseJsonText(stLocaleText, jLocale))
			{
				if (jMerged.is_null() || jMerged.empty())
					jMerged = jLocale;
				else
					MergeJson(jMerged, jLocale);

				bLoadedAny = true;
				Tracenf("LoadLocaleData - DailyDeliveryConfig merged %s", szPath);
			}
		}
	}

	if (!bLoadedAny || jMerged.is_null() || jMerged.empty())
	{
		TraceError("LoadLocaleData - DailyDeliveryConfig not found");
		return false;
	}

	if (!ParseConfigJson(jMerged, m_settings, m_vecBonuses))
	{
		TraceError("LoadLocaleData - DailyDeliveryConfig parse failed");
		return false;
	}

	m_bLoaded = true;
	return true;
}

const TDailyDeliveryClientBonus* CPythonDailyDeliveryConfig::GetBonusByIndex(int iIndex) const
{
	if (iIndex < 0 || iIndex >= static_cast<int>(m_vecBonuses.size()))
		return NULL;

	return &m_vecBonuses[iIndex];
}

const TDailyDeliveryClientBonus* CPythonDailyDeliveryConfig::GetBonusById(BYTE bId) const
{
	for (size_t i = 0; i < m_vecBonuses.size(); ++i)
	{
		if (m_vecBonuses[i].bId == bId)
			return &m_vecBonuses[i];
	}

	return NULL;
}

#endif
