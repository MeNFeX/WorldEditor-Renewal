/*********************************************************************
 * ARENA LEAGUE SYSTEM - Client Side Implementation
 * Author: SPINU DEV & dracaryS
 *********************************************************************/

#include "StdAfx.h"

#ifdef __ARENA_LEAGUE__

#include "PythonArenaLeague.h"
#include "../EterBase/Timer.h"

//////////////////////////////////////////////////////////////////////////
// MMR Thresholds for Divisions
//////////////////////////////////////////////////////////////////////////
static const int s_aDivisionMMRThresholds[] = {
	0,		// DIVISION_BRONZE_I
	100,	// DIVISION_BRONZE_II
	200,	// DIVISION_BRONZE_III
	300,	// DIVISION_SILVER_I
	400,	// DIVISION_SILVER_II
	500,	// DIVISION_SILVER_III
	600,	// DIVISION_GOLD_I
	700,	// DIVISION_GOLD_II
	800,	// DIVISION_GOLD_III
	900,	// DIVISION_PLATINIUM_I
	1000,	// DIVISION_PLATINIUM_II
	1100,	// DIVISION_PLATINIUM_III
	1200,	// DIVISION_DIAMOND_I
	1300,	// DIVISION_DIAMOND_II
	1400,	// DIVISION_DIAMOND_III
	1500,	// DIVISION_MASTER
	1700,	// DIVISION_CHALLENGER
};

//////////////////////////////////////////////////////////////////////////
// Constructor & Destructor
//////////////////////////////////////////////////////////////////////////
CPythonArenaLeague::CPythonArenaLeague()
{
	Clear();
}

CPythonArenaLeague::~CPythonArenaLeague()
{
	Destroy();
}

void CPythonArenaLeague::Clear()
{
	m_bInQueue = false;
	m_bQueueQuestion = false;

	for (int i = 0; i < TYPE_MAX; ++i)
	{
		m_aiMMR[i] = 0;
		m_abMMREmblem[i] = false;
		m_aiTotalWin[i] = 0;
		m_aiTotalLose[i] = 0;
		m_aiRankPosition[i] = 0;
		m_atPenaltyTime[i] = 0;
		m_abRewardStatus[i] = false;
	}

	m_tSeasonLeftTime = 0;
	m_tSeasonEndTime = 0;
	m_bCurrentStage = STAGE_NONE;
	m_tStageTime = 0;
	m_fStageTimeReceived = 0.0f;

	ClearPanelInfo();
	ClearMatchHistory();

	for (int i = 0; i < RANK_TYPE_MAX; ++i)
		ClearRanking(i);

	ClearSpectate();
}

void CPythonArenaLeague::Destroy()
{
	Clear();
}

//////////////////////////////////////////////////////////////////////////
// Queue Status
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::SetQueueStatus(bool bInQueue)
{
	m_bInQueue = bInQueue;
}

void CPythonArenaLeague::SetQueueQuestion(bool bQuestion)
{
	m_bQueueQuestion = bQuestion;
}

//////////////////////////////////////////////////////////////////////////
// MMR & Stats
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::SetMMR(BYTE bType, int iMMR)
{
	if (bType >= TYPE_MAX)
		return;
	m_aiMMR[bType] = iMMR;
}

int CPythonArenaLeague::GetMMR(BYTE bType) const
{
	if (bType >= TYPE_MAX)
		return 0;
	return m_aiMMR[bType];
}

void CPythonArenaLeague::SetMMREmblem(BYTE bType, bool bShow)
{
	if (bType >= TYPE_MAX)
		return;
	m_abMMREmblem[bType] = bShow;
}

bool CPythonArenaLeague::GetMMREmblem(BYTE bType) const
{
	if (bType >= TYPE_MAX)
		return false;
	return m_abMMREmblem[bType];
}

void CPythonArenaLeague::SetTotalWin(BYTE bType, int iWin)
{
	if (bType >= TYPE_MAX)
		return;
	m_aiTotalWin[bType] = iWin;
}

int CPythonArenaLeague::GetTotalWin(BYTE bType) const
{
	if (bType >= TYPE_MAX)
		return 0;
	return m_aiTotalWin[bType];
}

void CPythonArenaLeague::SetTotalLose(BYTE bType, int iLose)
{
	if (bType >= TYPE_MAX)
		return;
	m_aiTotalLose[bType] = iLose;
}

int CPythonArenaLeague::GetTotalLose(BYTE bType) const
{
	if (bType >= TYPE_MAX)
		return 0;
	return m_aiTotalLose[bType];
}

void CPythonArenaLeague::SetRankPositionIndex(BYTE bType, int iRank)
{
	if (bType >= TYPE_MAX)
		return;
	m_aiRankPosition[bType] = iRank;
}

int CPythonArenaLeague::GetRankPositionIndex(BYTE bType) const
{
	if (bType >= TYPE_MAX)
		return 0;
	return m_aiRankPosition[bType];
}

//////////////////////////////////////////////////////////////////////////
// Penalty
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::SetPenaltyTime(BYTE bType, time_t tTime)
{
	if (bType >= TYPE_MAX)
		return;
	m_atPenaltyTime[bType] = tTime;
}

time_t CPythonArenaLeague::GetPenaltyTime(BYTE bType) const
{
	if (bType >= TYPE_MAX)
		return 0;
	return m_atPenaltyTime[bType];
}

//////////////////////////////////////////////////////////////////////////
// Season
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::SetSeasonLeftTime(time_t tTime)
{
	m_tSeasonLeftTime = tTime;
}

time_t CPythonArenaLeague::GetSeasonLeftTime() const
{
	// Calculate dynamically based on end time
	if (m_tSeasonEndTime > 0)
	{
		time_t tCurrentTime = time(NULL);
		if (m_tSeasonEndTime > tCurrentTime)
			return m_tSeasonEndTime - tCurrentTime;
	}
	return 0;
}

void CPythonArenaLeague::SetSeasonEndTime(time_t tTime)
{
	m_tSeasonEndTime = tTime;
	// Calculate left time based on current time
	time_t tCurrentTime = time(NULL);
	if (tTime > tCurrentTime)
		m_tSeasonLeftTime = tTime - tCurrentTime;
	else
		m_tSeasonLeftTime = 0;
}

//////////////////////////////////////////////////////////////////////////
// Reward Status
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::SetRewardStatus(BYTE bType, bool bAvailable)
{
	if (bType >= TYPE_MAX)
		return;
	m_abRewardStatus[bType] = bAvailable;
}

bool CPythonArenaLeague::GetRewardStatus(BYTE bType) const
{
	if (bType >= TYPE_MAX)
		return false;
	return m_abRewardStatus[bType];
}

//////////////////////////////////////////////////////////////////////////
// Match Stage & Time
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::SetStage(BYTE bStage)
{
	m_bCurrentStage = bStage;
}

void CPythonArenaLeague::SetStageTime(time_t tTime)
{
	// tTime is now elapsed time in seconds (0 to EVENT_TIME)
	m_tStageTime = tTime;
	// Store the client time when we received this
	m_fStageTimeReceived = CTimer::Instance().GetCurrentSecond();
}

time_t CPythonArenaLeague::GetElapsedTime() const
{
	// Calculate current elapsed time based on stored elapsed + time since received
	float fCurrentTime = CTimer::Instance().GetCurrentSecond();
	float fDelta = fCurrentTime - m_fStageTimeReceived;
	return m_tStageTime + static_cast<time_t>(fDelta);
}

//////////////////////////////////////////////////////////////////////////
// Panel Info
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::SetPanelInfo(BYTE bTeam, BYTE bPlayerIndex, const TArenaLeaguePanelPlayer& rPlayer)
{
	if (bTeam >= 2 || bPlayerIndex >= 5)
		return;
	m_aPanelPlayers[bTeam][bPlayerIndex] = rPlayer;
}

bool CPythonArenaLeague::GetPanelInfo(BYTE bTeam, BYTE bPlayerIndex, TArenaLeaguePanelPlayer& rPlayer) const
{
	if (bTeam >= 2 || bPlayerIndex >= 5)
		return false;
	rPlayer = m_aPanelPlayers[bTeam][bPlayerIndex];
	return true;
}

void CPythonArenaLeague::ClearPanelInfo()
{
	for (int t = 0; t < 2; ++t)
	{
		for (int p = 0; p < 5; ++p)
		{
			m_aPanelPlayers[t][p] = TArenaLeaguePanelPlayer();
			m_aPanelPlayers[t][p].strName = "-";
		}
	}
	for (int i = 0; i < TYPE_MAX; ++i)
		m_vecPanelInfo[i].clear();
}

void CPythonArenaLeague::ClearPanelInfo(int iMode)
{
	// For match panel (mode 0 or 1 = team index), clear m_aPanelPlayers
	if (iMode == 0 || iMode == 1)
	{
		for (int p = 0; p < 5; ++p)
		{
			m_aPanelPlayers[iMode][p] = TArenaLeaguePanelPlayer();
			m_aPanelPlayers[iMode][p].strName = "-";
		}
	}
	
	// Also clear vector
	if (iMode >= 0 && iMode < TYPE_MAX)
		m_vecPanelInfo[iMode].clear();
}

void CPythonArenaLeague::AddPanelInfo(int iMode, const TArenaLeaguePanelPlayer& rPlayer)
{
	if (iMode >= 0 && iMode < TYPE_MAX)
		m_vecPanelInfo[iMode].push_back(rPlayer);
}

//////////////////////////////////////////////////////////////////////////
// Match History
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::AddMatchHistory(const TArenaLeagueMatchHistory& rHistory)
{
	m_vecMatchHistory.push_back(rHistory);
}

void CPythonArenaLeague::ClearMatchHistory()
{
	m_vecMatchHistory.clear();
}

bool CPythonArenaLeague::GetMatchHistoryData(int iIndex, TArenaLeagueMatchHistory& rHistory) const
{
	if (iIndex < 0 || iIndex >= static_cast<int>(m_vecMatchHistory.size()))
		return false;
	rHistory = m_vecMatchHistory[iIndex];
	return true;
}

//////////////////////////////////////////////////////////////////////////
// Ranking
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::ClearRanking(BYTE bRankType)
{
	if (bRankType >= RANK_TYPE_MAX)
		return;
	m_vecRanking[bRankType].clear();
}

void CPythonArenaLeague::ClearRankData(int iRankType)
{
	ClearRanking(static_cast<BYTE>(iRankType));
}

void CPythonArenaLeague::AddRankEntry(BYTE bRankType, const TArenaLeagueRankEntry& rEntry)
{
	if (bRankType >= RANK_TYPE_MAX)
		return;
	m_vecRanking[bRankType].push_back(rEntry);
}

void CPythonArenaLeague::AddRankData(int iRankType, const TArenaLeagueRankEntry& rEntry)
{
	AddRankEntry(static_cast<BYTE>(iRankType), rEntry);
}

int CPythonArenaLeague::GetRankSize(BYTE bRankType) const
{
	if (bRankType >= RANK_TYPE_MAX)
		return 0;
	return static_cast<int>(m_vecRanking[bRankType].size());
}

bool CPythonArenaLeague::GetRankData(BYTE bRankType, int iIndex, TArenaLeagueRankEntry& rEntry) const
{
	if (bRankType >= RANK_TYPE_MAX)
		return false;
	if (iIndex < 0 || iIndex >= static_cast<int>(m_vecRanking[bRankType].size()))
	{
		rEntry.strName = "-";
		return false;
	}
	rEntry = m_vecRanking[bRankType][iIndex];
	return true;
}

//////////////////////////////////////////////////////////////////////////
// Spectate
//////////////////////////////////////////////////////////////////////////
void CPythonArenaLeague::ClearSpectate()
{
	m_vecSpectate.clear();
}

void CPythonArenaLeague::ClearSpectateData()
{
	ClearSpectate();
}

void CPythonArenaLeague::AddSpectateEntry(const TArenaLeagueSpectateEntry& rEntry)
{
	m_vecSpectate.push_back(rEntry);
}

void CPythonArenaLeague::AddSpectateData(const TArenaLeagueSpectateEntry& rEntry)
{
	AddSpectateEntry(rEntry);
}

bool CPythonArenaLeague::GetSpectateInfo(int iIndex, TArenaLeagueSpectateEntry& rEntry) const
{
	if (iIndex < 0 || iIndex >= static_cast<int>(m_vecSpectate.size()))
		return false;
	rEntry = m_vecSpectate[iIndex];
	return true;
}

//////////////////////////////////////////////////////////////////////////
// Helper Functions
//////////////////////////////////////////////////////////////////////////
int CPythonArenaLeague::GetDivisionByMMR(int iMMR)
{
	for (int i = DIVISION_MAX - 1; i >= 0; --i)
	{
		if (iMMR >= s_aDivisionMMRThresholds[i])
			return i;
	}
	return DIVISION_BRONZE_I;
}

int CPythonArenaLeague::GetDivisionImageIndex(int iDivision)
{
	// Group divisions by tier (3 per tier, except Master and Challenger)
	if (iDivision <= DIVISION_BRONZE_III)
		return 0; // Bronze image
	else if (iDivision <= DIVISION_SILVER_III)
		return 1; // Silver image
	else if (iDivision <= DIVISION_GOLD_III)
		return 2; // Gold image
	else if (iDivision <= DIVISION_PLATINIUM_III)
		return 3; // Platinum image
	else if (iDivision <= DIVISION_DIAMOND_III)
		return 4; // Diamond image
	else if (iDivision == DIVISION_MASTER)
		return 5; // Master image
	else if (iDivision == DIVISION_CHALLENGER)
		return 6; // Challenger image
	return 0;
}

const char* CPythonArenaLeague::GetDivisionName(int iDivision)
{
	static const char* s_aDivisionNames[DIVISION_MAX] = {
		"Bronze I",
		"Bronze II",
		"Bronze III",
		"Silver I",
		"Silver II",
		"Silver III",
		"Gold I",
		"Gold II",
		"Gold III",
		"Platinum I",
		"Platinum II",
		"Platinum III",
		"Diamond I",
		"Diamond II",
		"Diamond III",
		"Master",
		"Challenger"
	};
	
	if (iDivision < 0 || iDivision >= DIVISION_MAX)
		return "Unranked";
	
	return s_aDivisionNames[iDivision];
}

int CPythonArenaLeague::CalculateWinPercentage(int iWin, int iLose)
{
	int iTotal = iWin + iLose;
	if (iTotal <= 0)
		return 0;
	return (iWin * 100) / iTotal;
}

int CPythonArenaLeague::MinMaxToAverageDivision(int iMinMMR, int iMaxMMR)
{
	int iAverageMMR = (iMinMMR + iMaxMMR) / 2;
	return GetDivisionByMMR(iAverageMMR);
}

#endif // __ARENA_LEAGUE__
