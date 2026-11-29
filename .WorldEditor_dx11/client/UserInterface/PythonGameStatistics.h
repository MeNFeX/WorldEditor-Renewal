#pragma once

#ifdef ENABLE_GAME_STATISTICS

#include "Packet.h"
#include <map>
#include <string>
#include <vector>

class CPythonGameStatistics : public CSingleton<CPythonGameStatistics>
{
public:
	struct SRankingEntry
	{
		BYTE bPos;
		std::string name;
		std::string guild;
		BYTE empire;
		long long value;
	};

	struct SRankingCache
	{
		WORD rankingID;
		DWORD expireTime;
		DWORD nextRefresh;
		WORD personalRank;
		long long personalValue;
		std::vector<SRankingEntry> entries;
		DWORD cachedAt;
	};

	struct SPersonalStatsCache
	{
		DWORD expireTime;
		DWORD cachedAt;
		BYTE count;
		long long allTime[GAME_PERSONAL_STAT_MAX];
		long long weekly[GAME_PERSONAL_STAT_MAX];
	};

	CPythonGameStatistics();
	virtual ~CPythonGameStatistics();

	void ClearInfo();
	void ClearPersonalInfo();
	void InvalidateRankingCache(WORD wRankingID);
	void SendRequestRankingInfo(WORD wRankingID);
	void SendRequestPersonalStatistics();
	void OnRecvRanking(const TPacketGCGameStatistics& pack);
	void OnRecvPersonalStatistics(const TPacketGCGameStatisticsPersonal& pack);

	const SRankingCache* GetRankingCache(WORD wRankingID) const;
	const SPersonalStatsCache* GetPersonalStatsCache() const;
	bool IsRankingNeedRequest(WORD wRankingID) const;
	DWORD GetRankingNextRefresh(WORD wRankingID) const;
	DWORD GetRankingExpireTime(WORD wRankingID) const;
	WORD GetPersonalRank(WORD wRankingID) const;
	long long GetPersonalInfo(WORD wRankingID) const;
	long long GetPersonalValue(BYTE bCategory, bool bWeekly) const;
	DWORD GetPersonalExpireTime() const;

private:
	std::map<WORD, SRankingCache> m_rankingCache;
	SPersonalStatsCache m_personalStatsCache;
	bool m_bHasPersonalStatsCache;
	WORD m_wLastRequestedID;
};

#endif
