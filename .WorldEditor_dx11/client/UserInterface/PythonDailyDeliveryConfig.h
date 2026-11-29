#pragma once

#ifdef ENABLE_DAILY_DELIVERY_SYSTEM

#include <string>
#include <vector>

#include "../EterBase/Singleton.h"

struct TDailyDeliveryClientApply
{
	std::string stApply;
	long lValue;
};

struct TDailyDeliveryClientBonus
{
	BYTE bId;
	std::string stTitleLocaleKey;
	std::vector<TDailyDeliveryClientApply> vecApplies;
};

struct TDailyDeliveryClientSettings
{
	bool bEnabled;
	bool bElementEnabled;
	int iMinLevel;
	int iCooldownSeconds;
	int iBonusDurationSeconds;
	int iChangeCostPercent;
	int iChangeCooldownSeconds;
};

class CPythonDailyDeliveryConfig : public CSingleton<CPythonDailyDeliveryConfig>
{
public:
	CPythonDailyDeliveryConfig();
	virtual ~CPythonDailyDeliveryConfig();

	bool Load(const char* localePathCommon, const char* localePath);
	void Clear();

	bool IsLoaded() const { return m_bLoaded; }
	bool IsEnabled() const { return m_settings.bEnabled; }
	bool IsElementEnabled() const { return m_settings.bElementEnabled; }

	int GetBonusCount() const { return static_cast<int>(m_vecBonuses.size()); }
	const TDailyDeliveryClientBonus* GetBonusByIndex(int iIndex) const;
	const TDailyDeliveryClientBonus* GetBonusById(BYTE bId) const;

	const TDailyDeliveryClientSettings& GetSettings() const { return m_settings; }

private:
	bool m_bLoaded;
	TDailyDeliveryClientSettings m_settings;
	std::vector<TDailyDeliveryClientBonus> m_vecBonuses;
};

#endif
