/*********************************************************************
 * ARENA LEAGUE SYSTEM - Client Side
 * Author: SPINU DEV & dracaryS
 * Description: 5v5 Team Arena League System with MMR, Divisions,
 *              Matchmaking, Rankings, Spectate and Rewards
 *********************************************************************/

#pragma once

#ifdef __ARENA_LEAGUE__

#include <string>
#include <vector>
#include <map>

//////////////////////////////////////////////////////////////////////////
// Constants
//////////////////////////////////////////////////////////////////////////

// Division Types
enum EArenaLeagueDivision
{
	DIVISION_BRONZE_I = 0,
	DIVISION_BRONZE_II,
	DIVISION_BRONZE_III,
	DIVISION_SILVER_I,
	DIVISION_SILVER_II,
	DIVISION_SILVER_III,
	DIVISION_GOLD_I,
	DIVISION_GOLD_II,
	DIVISION_GOLD_III,
	DIVISION_PLATINIUM_I,
	DIVISION_PLATINIUM_II,
	DIVISION_PLATINIUM_III,
	DIVISION_DIAMOND_I,
	DIVISION_DIAMOND_II,
	DIVISION_DIAMOND_III,
	DIVISION_MASTER,
	DIVISION_CHALLENGER,
	DIVISION_MAX
};

// Queue Types
enum EArenaLeagueQueueType
{
	TYPE_SOLOQ = 0,
	TYPE_FLEXQ = 1,
	TYPE_MAX
};

// Rank Types
enum EArenaLeagueRankType
{
	RANK_CURRENT_SOLOQ = 0,
	RANK_CURRENT_FLEXQ = 1,
	RANK_REWARD_SOLOQ = 2,
	RANK_REWARD_FLEXQ = 3,
	RANK_TYPE_MAX
};

// Match Stages
enum EArenaLeagueStage
{
	STAGE_NONE = 0,
	STAGE_WAITING,
	STAGE_COUNTDOWN,
	STAGE_MAP_FIGHT,
	STAGE_ROUND_END,
	STAGE_FINISHED,
	STAGE_MAX
};

// Time Constants
static const int ARENA_LEAGUE_QUEUE_TIME = 30;		// Seconds to accept queue
static const int ARENA_LEAGUE_EVENT_TIME = 600;		// 10 minutes per match
static const int ARENA_LEAGUE_REQUIRED_MAX_KILL = 30; // Kills to win
static const int ARENA_LEAGUE_DEFAULT_MMR = 500;	// Default starting MMR

//////////////////////////////////////////////////////////////////////////
// Structures
//////////////////////////////////////////////////////////////////////////

// Player Panel Info (for in-game panel)
struct TArenaLeaguePanelPlayer
{
	std::string strName;
	int			iMMR;
	int			iWins;
	int			iLosses;
	BYTE		bRace;
	int			iKill;
	int			iDeath;
	DWORD		dwDamage;
	DWORD		dwPlayerID;

	TArenaLeaguePanelPlayer() : iMMR(0), iWins(0), iLosses(0), bRace(0), iKill(0), iDeath(0), dwDamage(0), dwPlayerID(0) {}
};

// Match History Entry
struct TArenaLeagueMatchHistory
{
	BYTE		bMode;		// 0 = SoloQ, 1 = FlexQ
	BYTE		bResult;	// 0 = Lose, 1 = Win
	int			iPoints;	// MMR change
	time_t		tTime;		// Time ago in seconds

	TArenaLeagueMatchHistory() : bMode(0), bResult(0), iPoints(0), tTime(0) {}
};

// Rank Entry
struct TArenaLeagueRankEntry
{
	std::string strName;
	BYTE		bKingdom;
	BYTE		bRace;
	int			iMMR;
	int			iWins;
	int			iLosses;

	TArenaLeagueRankEntry() : bKingdom(0), bRace(0), iMMR(0), iWins(0), iLosses(0) {}
};

// Spectate Entry
struct TArenaLeagueSpectateEntry
{
	DWORD		dwMatchID;
	time_t		tLeftTime;
	time_t		tStartTime;
	BYTE		bTeamPlayerCount;
	BYTE		bQueueType;
	int			iMinMMR;
	int			iMaxMMR;
	int			iTeam1Score;
	int			iTeam2Score;

	TArenaLeagueSpectateEntry() : dwMatchID(0), tLeftTime(0), tStartTime(0), bTeamPlayerCount(0), bQueueType(0), iMinMMR(0), iMaxMMR(0), iTeam1Score(0), iTeam2Score(0) {}
};

//////////////////////////////////////////////////////////////////////////
// CPythonArenaLeague - Client-side Manager
//////////////////////////////////////////////////////////////////////////
class CPythonArenaLeague : public CSingleton<CPythonArenaLeague>
{
public:
	CPythonArenaLeague();
	virtual ~CPythonArenaLeague();

	void Clear();
	void Destroy();

	// Queue Status
	void SetQueueStatus(bool bInQueue);
	bool GetQueueStatus() const { return m_bInQueue; }

	void SetQueueQuestion(bool bQuestion);
	bool GetQueueQuestion() const { return m_bQueueQuestion; }

	// MMR & Stats
	void SetMMR(BYTE bType, int iMMR);
	int GetMMR(BYTE bType) const;

	void SetMMREmblem(BYTE bType, bool bShow);
	bool GetMMREmblem(BYTE bType) const;

	void SetTotalWin(BYTE bType, int iWin);
	int GetTotalWin(BYTE bType) const;

	void SetTotalLose(BYTE bType, int iLose);
	int GetTotalLose(BYTE bType) const;

	void SetRankPositionIndex(BYTE bType, int iRank);
	int GetRankPositionIndex(BYTE bType) const;

	// Penalty
	void SetPenaltyTime(BYTE bType, time_t tTime);
	time_t GetPenaltyTime(BYTE bType) const;

	// Season
	void SetSeasonLeftTime(time_t tTime);
	time_t GetSeasonLeftTime() const;

	void SetSeasonEndTime(time_t tTime);
	time_t GetSeasonEndTime() const { return m_tSeasonEndTime; }

	// Reward Status
	void SetRewardStatus(BYTE bType, bool bAvailable);
	bool GetRewardStatus(BYTE bType) const;

	// Match Stage & Time
	void SetStage(BYTE bStage);
	BYTE GetStage() const { return m_bCurrentStage; }

	void SetStageTime(time_t tTime);
	time_t GetStageTime() const { return m_tStageTime; }
	time_t GetElapsedTime() const;

	// Panel Info (5v5 players)
	void SetPanelInfo(BYTE bTeam, BYTE bPlayerIndex, const TArenaLeaguePanelPlayer& rPlayer);
	bool GetPanelInfo(BYTE bTeam, BYTE bPlayerIndex, TArenaLeaguePanelPlayer& rPlayer) const;
	void ClearPanelInfo();
	void ClearPanelInfo(int iMode);
	void AddPanelInfo(int iMode, const TArenaLeaguePanelPlayer& rPlayer);

	// Match History
	void AddMatchHistory(const TArenaLeagueMatchHistory& rHistory);
	void ClearMatchHistory();
	int GetMatchHistoryCount() const { return static_cast<int>(m_vecMatchHistory.size()); }
	bool GetMatchHistoryData(int iIndex, TArenaLeagueMatchHistory& rHistory) const;

	// Ranking
	void ClearRanking(BYTE bRankType);
	void ClearRankData(int iRankType);
	void AddRankEntry(BYTE bRankType, const TArenaLeagueRankEntry& rEntry);
	void AddRankData(int iRankType, const TArenaLeagueRankEntry& rEntry);
	int GetRankSize(BYTE bRankType) const;
	bool GetRankData(BYTE bRankType, int iIndex, TArenaLeagueRankEntry& rEntry) const;

	// Spectate
	void ClearSpectate();
	void ClearSpectateData();
	void AddSpectateEntry(const TArenaLeagueSpectateEntry& rEntry);
	void AddSpectateData(const TArenaLeagueSpectateEntry& rEntry);
	int GetSpectateSize() const { return static_cast<int>(m_vecSpectate.size()); }
	bool GetSpectateInfo(int iIndex, TArenaLeagueSpectateEntry& rEntry) const;

	// Helper Functions
	static int GetDivisionByMMR(int iMMR);
	static int GetDivisionImageIndex(int iDivision);
	static const char* GetDivisionName(int iDivision);
	static int CalculateWinPercentage(int iWin, int iLose);
	static int MinMaxToAverageDivision(int iMinMMR, int iMaxMMR);

private:
	// Queue Status
	bool m_bInQueue;
	bool m_bQueueQuestion;

	// MMR & Stats per type (SoloQ, FlexQ)
	int m_aiMMR[TYPE_MAX];
	bool m_abMMREmblem[TYPE_MAX];
	int m_aiTotalWin[TYPE_MAX];
	int m_aiTotalLose[TYPE_MAX];
	int m_aiRankPosition[TYPE_MAX];
	time_t m_atPenaltyTime[TYPE_MAX];
	bool m_abRewardStatus[TYPE_MAX];

	// Season
	time_t m_tSeasonLeftTime;
	time_t m_tSeasonEndTime;

	// Current Match
	BYTE m_bCurrentStage;
	time_t m_tStageTime;           // Elapsed time in seconds when received
	float m_fStageTimeReceived;    // app.GetTime() when stage time was received

	// Panel Players (2 teams x 5 players)
	TArenaLeaguePanelPlayer m_aPanelPlayers[2][5];

	// Panel Info per mode (for leaderboard tab)
	std::vector<TArenaLeaguePanelPlayer> m_vecPanelInfo[TYPE_MAX];

	// Match History
	std::vector<TArenaLeagueMatchHistory> m_vecMatchHistory;

	// Rankings
	std::vector<TArenaLeagueRankEntry> m_vecRanking[RANK_TYPE_MAX];

	// Spectate List
	std::vector<TArenaLeagueSpectateEntry> m_vecSpectate;
};

#endif // __ARENA_LEAGUE__
