/*********************************************************************
 * ARENA LEAGUE SYSTEM - Python Module
 * Author: SPINU DEV & dracaryS
 * Description: Python bindings for Arena League System
 *********************************************************************/

#include "StdAfx.h"

#ifdef __ARENA_LEAGUE__

#include "PythonArenaLeague.h"
#include "PythonTextTail.h"
#include "PythonCharacterManager.h"

//////////////////////////////////////////////////////////////////////////
// Constants
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetConstant(PyObject* poSelf, PyObject* poArgs)
{
	// This function is not needed, constants are exposed directly
	return Py_BuildValue("i", 0);
}

//////////////////////////////////////////////////////////////////////////
// Queue Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetQueue(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetQueueStatus() ? 1 : 0);
}

PyObject* arenaLeagueGetQueueQuestion(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetQueueQuestion() ? 1 : 0);
}

//////////////////////////////////////////////////////////////////////////
// MMR & Stats Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetMMR(PyObject* poSelf, PyObject* poArgs)
{
	int iType;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetMMR(iType));
}

PyObject* arenaLeagueGetMMREmblem(PyObject* poSelf, PyObject* poArgs)
{
	int iType;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetMMREmblem(iType) ? 1 : 0);
}

PyObject* arenaLeagueGetTotalWin(PyObject* poSelf, PyObject* poArgs)
{
	int iType;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetTotalWin(iType));
}

PyObject* arenaLeagueGetTotalLose(PyObject* poSelf, PyObject* poArgs)
{
	int iType;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetTotalLose(iType));
}

PyObject* arenaLeagueGetRankPositionIndex(PyObject* poSelf, PyObject* poArgs)
{
	int iType;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetRankPositionIndex(iType));
}

//////////////////////////////////////////////////////////////////////////
// Penalty Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetPenaltyTime(PyObject* poSelf, PyObject* poArgs)
{
	int iType;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	
	return Py_BuildValue("i", static_cast<int>(CPythonArenaLeague::Instance().GetPenaltyTime(iType)));
}

//////////////////////////////////////////////////////////////////////////
// Season Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetSeasonLeftTime(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", static_cast<int>(CPythonArenaLeague::Instance().GetSeasonLeftTime()));
}

//////////////////////////////////////////////////////////////////////////
// Reward Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetRewardStatus(PyObject* poSelf, PyObject* poArgs)
{
	int iType;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetRewardStatus(iType) ? 1 : 0);
}

//////////////////////////////////////////////////////////////////////////
// Stage Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetStage(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetStage());
}

PyObject* arenaLeagueGetStageTime(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", static_cast<int>(CPythonArenaLeague::Instance().GetStageTime()));
}

PyObject* arenaLeagueGetElapsedTime(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", static_cast<int>(CPythonArenaLeague::Instance().GetElapsedTime()));
}

PyObject* arenaLeagueSetStage(PyObject* poSelf, PyObject* poArgs)
{
	int iStage;
	if (!PyTuple_GetInteger(poArgs, 0, &iStage))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetStage(static_cast<BYTE>(iStage));
	return Py_BuildNone();
}

PyObject* arenaLeagueSetStageTime(PyObject* poSelf, PyObject* poArgs)
{
	int iTime;
	if (!PyTuple_GetInteger(poArgs, 0, &iTime))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetStageTime(static_cast<time_t>(iTime));
	return Py_BuildNone();
}

//////////////////////////////////////////////////////////////////////////
// Panel Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetPanelInfo(PyObject* poSelf, PyObject* poArgs)
{
	int iTeam, iPlayerIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iTeam))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iPlayerIndex))
		return Py_BadArgument();
	
	TArenaLeaguePanelPlayer player;
	if (!CPythonArenaLeague::Instance().GetPanelInfo(iTeam, iPlayerIndex, player))
	{
		return Py_BuildValue("siiiii", "-", 0, 0, 0, 0, 0);
	}
	
	return Py_BuildValue("siiiii", 
		player.strName.c_str(), 
		player.iMMR, 
		player.bRace, 
		player.iKill, 
		player.iDeath, 
		player.dwDamage);
}

//////////////////////////////////////////////////////////////////////////
// Match History Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetMatchHistoryCount(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetMatchHistoryCount());
}

PyObject* arenaLeagueGetMatchHistoryData(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	
	TArenaLeagueMatchHistory history;
	if (!CPythonArenaLeague::Instance().GetMatchHistoryData(iIndex, history))
	{
		return Py_BuildValue("iiii", 0, 0, 0, 0);
	}
	
	return Py_BuildValue("iiii", 
		history.bMode, 
		history.bResult, 
		history.iPoints, 
		static_cast<int>(history.tTime));
}

//////////////////////////////////////////////////////////////////////////
// Ranking Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetRankSize(PyObject* poSelf, PyObject* poArgs)
{
	int iRankType;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankType))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetRankSize(iRankType));
}

PyObject* arenaLeagueGetRankData(PyObject* poSelf, PyObject* poArgs)
{
	int iRankType, iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankType))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iIndex))
		return Py_BadArgument();
	
	TArenaLeagueRankEntry entry;
	CPythonArenaLeague::Instance().GetRankData(iRankType, iIndex, entry);
	
	return Py_BuildValue("siii", 
		entry.strName.c_str(), 
		entry.bKingdom, 
		entry.bRace, 
		entry.iMMR);
}

//////////////////////////////////////////////////////////////////////////
// Spectate Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetSpectateSize(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetSpectateSize());
}

PyObject* arenaLeagueGetSpectateInfo(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	
	TArenaLeagueSpectateEntry entry;
	if (!CPythonArenaLeague::Instance().GetSpectateInfo(iIndex, entry))
	{
		return Py_BuildValue("iiiii", 0, 0, 0, 0, 0);
	}
	
	return Py_BuildValue("iiiii", 
		entry.dwMatchID, 
		static_cast<int>(entry.tLeftTime), 
		entry.bTeamPlayerCount, 
		entry.iMinMMR, 
		entry.iMaxMMR);
}

//////////////////////////////////////////////////////////////////////////
// Helper Functions
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueGetDivisionByMMR(PyObject* poSelf, PyObject* poArgs)
{
	int iMMR;
	if (!PyTuple_GetInteger(poArgs, 0, &iMMR))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetDivisionByMMR(iMMR));
}

PyObject* arenaLeagueGetDivisionImageIndex(PyObject* poSelf, PyObject* poArgs)
{
	int iDivision;
	if (!PyTuple_GetInteger(poArgs, 0, &iDivision))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().GetDivisionImageIndex(iDivision));
}

PyObject* arenaLeagueCalculateWinPercentage(PyObject* poSelf, PyObject* poArgs)
{
	int iWin, iLose;
	if (!PyTuple_GetInteger(poArgs, 0, &iWin))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iLose))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().CalculateWinPercentage(iWin, iLose));
}

PyObject* arenaLeagueMinMaxToAverageDivision(PyObject* poSelf, PyObject* poArgs)
{
	int iMinMMR, iMaxMMR;
	if (!PyTuple_GetInteger(poArgs, 0, &iMinMMR))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iMaxMMR))
		return Py_BadArgument();
	
	return Py_BuildValue("i", CPythonArenaLeague::Instance().MinMaxToAverageDivision(iMinMMR, iMaxMMR));
}

//////////////////////////////////////////////////////////////////////////
// Clear Function
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueClear(PyObject* poSelf, PyObject* poArgs)
{
	CPythonArenaLeague::Instance().Clear();
	return Py_BuildNone();
}

//////////////////////////////////////////////////////////////////////////
// Setter Functions (for server data)
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueSetQueue(PyObject* poSelf, PyObject* poArgs)
{
	int iQueue;
	if (!PyTuple_GetInteger(poArgs, 0, &iQueue))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetQueueStatus(iQueue != 0);
	return Py_BuildNone();
}

PyObject* arenaLeagueSetQueueQuestion(PyObject* poSelf, PyObject* poArgs)
{
	int iShow;
	if (!PyTuple_GetInteger(poArgs, 0, &iShow))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetQueueQuestion(iShow != 0);
	return Py_BuildNone();
}

PyObject* arenaLeagueSetMMR(PyObject* poSelf, PyObject* poArgs)
{
	int iType, iMMR;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iMMR))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetMMR(iType, iMMR);
	
	// Update the division icon on the main player's text tail if emblem is enabled
	if (CPythonArenaLeague::Instance().GetMMREmblem(iType))
	{
		CInstanceBase * pMainInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (pMainInstance)
		{
			CPythonTextTail::Instance().UpdateArenaLeagueDivision(pMainInstance->GetVirtualID());
		}
	}
	
	return Py_BuildNone();
}

PyObject* arenaLeagueSetMMREmblem(PyObject* poSelf, PyObject* poArgs)
{
	int iType, iEmblem;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iEmblem))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetMMREmblem(iType, iEmblem != 0);
	
	// Update the division icon on the main player's text tail
	CInstanceBase * pMainInstance = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (pMainInstance)
	{
		CPythonTextTail::Instance().UpdateArenaLeagueDivision(pMainInstance->GetVirtualID());
	}
	
	return Py_BuildNone();
}

PyObject* arenaLeagueSetTotalWin(PyObject* poSelf, PyObject* poArgs)
{
	int iType, iWin;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iWin))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetTotalWin(iType, iWin);
	return Py_BuildNone();
}

PyObject* arenaLeagueSetTotalLose(PyObject* poSelf, PyObject* poArgs)
{
	int iType, iLose;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iLose))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetTotalLose(iType, iLose);
	return Py_BuildNone();
}

PyObject* arenaLeagueSetPenalty(PyObject* poSelf, PyObject* poArgs)
{
	int iType, iPenalty;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iPenalty))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetPenaltyTime(iType, static_cast<time_t>(iPenalty));
	return Py_BuildNone();
}

PyObject* arenaLeagueSetRankPositionIndex(PyObject* poSelf, PyObject* poArgs)
{
	int iType, iRank;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iRank))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetRankPositionIndex(iType, iRank);
	return Py_BuildNone();
}

PyObject* arenaLeagueSetSeasonEndTime(PyObject* poSelf, PyObject* poArgs)
{
	int iEndTime;
	if (!PyTuple_GetInteger(poArgs, 0, &iEndTime))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetSeasonEndTime(static_cast<time_t>(iEndTime));
	return Py_BuildNone();
}

PyObject* arenaLeagueSetHasReward(PyObject* poSelf, PyObject* poArgs)
{
	int iType, iHasReward;
	if (!PyTuple_GetInteger(poArgs, 0, &iType))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iHasReward))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().SetRewardStatus(iType, iHasReward != 0);
	return Py_BuildNone();
}

//////////////////////////////////////////////////////////////////////////
// Add/Clear Functions (for collections)
//////////////////////////////////////////////////////////////////////////
PyObject* arenaLeagueClearMatchHistory(PyObject* poSelf, PyObject* poArgs)
{
	CPythonArenaLeague::Instance().ClearMatchHistory();
	return Py_BuildNone();
}

PyObject* arenaLeagueAddMatchHistory(PyObject* poSelf, PyObject* poArgs)
{
	int iMode, iResult, iMMRChange, iMatchTime;
	if (!PyTuple_GetInteger(poArgs, 0, &iMode))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iResult))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 2, &iMMRChange))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 3, &iMatchTime))
		return Py_BadArgument();
	
	TArenaLeagueMatchHistory history;
	history.bMode = static_cast<BYTE>(iMode);
	history.bResult = static_cast<BYTE>(iResult);
	history.iPoints = iMMRChange;
	history.tTime = static_cast<time_t>(iMatchTime);
	
	CPythonArenaLeague::Instance().AddMatchHistory(history);
	return Py_BuildNone();
}

PyObject* arenaLeagueClearRankData(PyObject* poSelf, PyObject* poArgs)
{
	int iQueueType;
	if (!PyTuple_GetInteger(poArgs, 0, &iQueueType))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().ClearRankData(iQueueType);
	return Py_BuildNone();
}

PyObject* arenaLeagueAddRankData(PyObject* poSelf, PyObject* poArgs)
{
	int iQueueType, iMMR, iWins, iLosses, iEmpire, iRace;
	char* szName;
	if (!PyTuple_GetInteger(poArgs, 0, &iQueueType))
		return Py_BadArgument();
	if (!PyTuple_GetString(poArgs, 1, &szName))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 2, &iMMR))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 3, &iWins))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 4, &iLosses))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 5, &iEmpire))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 6, &iRace))
		return Py_BadArgument();
	
	TArenaLeagueRankEntry entry;
	entry.strName = szName;
	entry.iMMR = iMMR;
	entry.iWins = iWins;
	entry.iLosses = iLosses;
	entry.bKingdom = static_cast<BYTE>(iEmpire);
	entry.bRace = static_cast<BYTE>(iRace);
	
	CPythonArenaLeague::Instance().AddRankData(iQueueType, entry);
	return Py_BuildNone();
}

PyObject* arenaLeagueClearSpectateData(PyObject* poSelf, PyObject* poArgs)
{
	CPythonArenaLeague::Instance().ClearSpectateData();
	return Py_BuildNone();
}

PyObject* arenaLeagueAddSpectateData(PyObject* poSelf, PyObject* poArgs)
{
	int iMatchID, iElapsedTime, iTeamPlayerCount, iMinMMR, iMaxMMR;
	if (!PyTuple_GetInteger(poArgs, 0, &iMatchID))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iElapsedTime))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 2, &iTeamPlayerCount))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 3, &iMinMMR))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 4, &iMaxMMR))
		return Py_BadArgument();
	
	TArenaLeagueSpectateEntry entry;
	entry.dwMatchID = static_cast<DWORD>(iMatchID);
	entry.tLeftTime = static_cast<time_t>(iElapsedTime);  // Now stores elapsed time directly
	entry.bTeamPlayerCount = static_cast<BYTE>(iTeamPlayerCount);
	entry.iMinMMR = iMinMMR;
	entry.iMaxMMR = iMaxMMR;
	
	CPythonArenaLeague::Instance().AddSpectateData(entry);
	return Py_BuildNone();
}

PyObject* arenaLeagueClearPanelInfo(PyObject* poSelf, PyObject* poArgs)
{
	int iMode;
	if (!PyTuple_GetInteger(poArgs, 0, &iMode))
		return Py_BadArgument();
	
	CPythonArenaLeague::Instance().ClearPanelInfo(iMode);
	return Py_BuildNone();
}

PyObject* arenaLeagueAddPanelInfo(PyObject* poSelf, PyObject* poArgs)
{
	int iMode, iRank, iMMR, iWins, iLosses, iJob, iPlayerID;
	char* szName;
	if (!PyTuple_GetInteger(poArgs, 0, &iMode))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iRank))
		return Py_BadArgument();
	if (!PyTuple_GetString(poArgs, 2, &szName))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 3, &iMMR))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 4, &iWins))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 5, &iLosses))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 6, &iJob))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 7, &iPlayerID))
		return Py_BadArgument();
	
	TArenaLeaguePanelPlayer player;
	player.strName = szName;
	player.iMMR = iMMR;
	player.iWins = iWins;
	player.iLosses = iLosses;
	player.iKill = iWins;      // For match panel: iWins = kills
	player.iDeath = iLosses;   // For match panel: iLosses = deaths
	player.bRace = static_cast<BYTE>(iJob);
	player.dwDamage = static_cast<DWORD>(iPlayerID);  // For match panel: iPlayerID = damage
	player.dwPlayerID = static_cast<DWORD>(iPlayerID);
	
	// For match panel (mode 0 or 1 = team index), use SetPanelInfo
	// iRank is the player index (0-4)
	if (iMode == 0 || iMode == 1)
	{
		CPythonArenaLeague::Instance().SetPanelInfo(static_cast<BYTE>(iMode), static_cast<BYTE>(iRank), player);
	}
	
	// Also add to vector for ranking display
	CPythonArenaLeague::Instance().AddPanelInfo(iMode, player);
	return Py_BuildNone();
}

//////////////////////////////////////////////////////////////////////////
// Module Methods
//////////////////////////////////////////////////////////////////////////
PyMethodDef arenaLeagueMethods[] =
{
	// Queue
	{ "GetQueue",					arenaLeagueGetQueue,				METH_VARARGS },
	{ "GetQueueQuestion",			arenaLeagueGetQueueQuestion,		METH_VARARGS },
	
	// MMR & Stats
	{ "GetMMR",						arenaLeagueGetMMR,					METH_VARARGS },
	{ "GetMMREmblem",				arenaLeagueGetMMREmblem,			METH_VARARGS },
	{ "GetTotalWin",				arenaLeagueGetTotalWin,				METH_VARARGS },
	{ "GetTotalLose",				arenaLeagueGetTotalLose,			METH_VARARGS },
	{ "GetRankPositionIndex",		arenaLeagueGetRankPositionIndex,	METH_VARARGS },
	
	// Penalty
	{ "GetPenaltyTime",				arenaLeagueGetPenaltyTime,			METH_VARARGS },
	
	// Season
	{ "GetSeasonLeftTime",			arenaLeagueGetSeasonLeftTime,		METH_VARARGS },
	
	// Reward
	{ "GetRewardStatus",			arenaLeagueGetRewardStatus,			METH_VARARGS },
	
	// Stage
	{ "GetStage",					arenaLeagueGetStage,				METH_VARARGS },
	{ "GetStageTime",				arenaLeagueGetStageTime,			METH_VARARGS },
	{ "GetElapsedTime",				arenaLeagueGetElapsedTime,			METH_VARARGS },
	{ "SetStage",					arenaLeagueSetStage,				METH_VARARGS },
	{ "SetStageTime",				arenaLeagueSetStageTime,			METH_VARARGS },
	
	// Panel
	{ "GetPanelInfo",				arenaLeagueGetPanelInfo,			METH_VARARGS },
	
	// Match History
	{ "GetMatchHistoryCount",		arenaLeagueGetMatchHistoryCount,	METH_VARARGS },
	{ "GetMatchHistoryData",		arenaLeagueGetMatchHistoryData,		METH_VARARGS },
	
	// Ranking
	{ "GetRankSize",				arenaLeagueGetRankSize,				METH_VARARGS },
	{ "GetRankData",				arenaLeagueGetRankData,				METH_VARARGS },
	
	// Spectate
	{ "GetSpectateSize",			arenaLeagueGetSpectateSize,			METH_VARARGS },
	{ "GetSpectateInfo",			arenaLeagueGetSpectateInfo,			METH_VARARGS },
	
	// Helper Functions
	{ "GetDivisionByMMR",			arenaLeagueGetDivisionByMMR,		METH_VARARGS },
	{ "GetDivisionImageIndex",		arenaLeagueGetDivisionImageIndex,	METH_VARARGS },
	{ "CalculateWinPercentage",		arenaLeagueCalculateWinPercentage,	METH_VARARGS },
	{ "MinMaxToAverageDivision",	arenaLeagueMinMaxToAverageDivision,	METH_VARARGS },
	
	// Clear
	{ "Clear",						arenaLeagueClear,					METH_VARARGS },
	
	// Setters (for server data)
	{ "SetQueue",					arenaLeagueSetQueue,				METH_VARARGS },
	{ "SetQueueQuestion",			arenaLeagueSetQueueQuestion,		METH_VARARGS },
	{ "SetMMR",						arenaLeagueSetMMR,					METH_VARARGS },
	{ "SetMMREmblem",				arenaLeagueSetMMREmblem,			METH_VARARGS },
	{ "SetTotalWin",				arenaLeagueSetTotalWin,				METH_VARARGS },
	{ "SetTotalLose",				arenaLeagueSetTotalLose,			METH_VARARGS },
	{ "SetPenalty",					arenaLeagueSetPenalty,				METH_VARARGS },
	{ "SetSeasonEndTime",			arenaLeagueSetSeasonEndTime,		METH_VARARGS },
	{ "SetHasReward",				arenaLeagueSetHasReward,			METH_VARARGS },
	{ "SetRankPositionIndex",		arenaLeagueSetRankPositionIndex,	METH_VARARGS },
	
	// Add/Clear (for collections)
	{ "ClearMatchHistory",			arenaLeagueClearMatchHistory,		METH_VARARGS },
	{ "AddMatchHistory",			arenaLeagueAddMatchHistory,			METH_VARARGS },
	{ "ClearRankData",				arenaLeagueClearRankData,			METH_VARARGS },
	{ "AddRankData",				arenaLeagueAddRankData,				METH_VARARGS },
	{ "ClearSpectateData",			arenaLeagueClearSpectateData,		METH_VARARGS },
	{ "AddSpectateData",			arenaLeagueAddSpectateData,			METH_VARARGS },
	{ "ClearPanelInfo",				arenaLeagueClearPanelInfo,			METH_VARARGS },
	{ "AddPanelInfo",				arenaLeagueAddPanelInfo,			METH_VARARGS },
	
	{ NULL, NULL, NULL }
};

PyObject* poArenaLeagueModule;

void initarenaLeague()
{
	poArenaLeagueModule = Py_InitModule("arenaLeague", arenaLeagueMethods);
	
	// Division Constants
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_BRONZE_I",		DIVISION_BRONZE_I);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_BRONZE_II",		DIVISION_BRONZE_II);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_BRONZE_III",		DIVISION_BRONZE_III);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_SILVER_I",		DIVISION_SILVER_I);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_SILVER_II",		DIVISION_SILVER_II);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_SILVER_III",		DIVISION_SILVER_III);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_GOLD_I",			DIVISION_GOLD_I);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_GOLD_II",			DIVISION_GOLD_II);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_GOLD_III",		DIVISION_GOLD_III);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_PLATINIUM_I",		DIVISION_PLATINIUM_I);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_PLATINIUM_II",	DIVISION_PLATINIUM_II);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_PLATINIUM_III",	DIVISION_PLATINIUM_III);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_DIAMOND_I",		DIVISION_DIAMOND_I);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_DIAMOND_II",		DIVISION_DIAMOND_II);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_DIAMOND_III",		DIVISION_DIAMOND_III);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_MASTER",			DIVISION_MASTER);
	PyModule_AddIntConstant(poArenaLeagueModule, "DIVISION_CHALLENGER",		DIVISION_CHALLENGER);
	
	// Queue Type Constants
	PyModule_AddIntConstant(poArenaLeagueModule, "TYPE_SOLOQ",				TYPE_SOLOQ);
	PyModule_AddIntConstant(poArenaLeagueModule, "TYPE_FLEXQ",				TYPE_FLEXQ);
	
	// Rank Type Constants
	PyModule_AddIntConstant(poArenaLeagueModule, "RANK_CURRENT_SOLOQ",		RANK_CURRENT_SOLOQ);
	PyModule_AddIntConstant(poArenaLeagueModule, "RANK_CURRENT_FLEXQ",		RANK_CURRENT_FLEXQ);
	PyModule_AddIntConstant(poArenaLeagueModule, "RANK_REWARD_SOLOQ",		RANK_REWARD_SOLOQ);
	PyModule_AddIntConstant(poArenaLeagueModule, "RANK_REWARD_FLEXQ",		RANK_REWARD_FLEXQ);
	
	// Stage Constants
	PyModule_AddIntConstant(poArenaLeagueModule, "STAGE_NONE",				STAGE_NONE);
	PyModule_AddIntConstant(poArenaLeagueModule, "STAGE_WAITING",			STAGE_WAITING);
	PyModule_AddIntConstant(poArenaLeagueModule, "STAGE_COUNTDOWN",			STAGE_COUNTDOWN);
	PyModule_AddIntConstant(poArenaLeagueModule, "STAGE_MAP_FIGHT",			STAGE_MAP_FIGHT);
	PyModule_AddIntConstant(poArenaLeagueModule, "STAGE_ROUND_END",			STAGE_ROUND_END);
	PyModule_AddIntConstant(poArenaLeagueModule, "STAGE_FINISHED",			STAGE_FINISHED);
	
	// Time Constants
	PyModule_AddIntConstant(poArenaLeagueModule, "QUEUE_TIME",				ARENA_LEAGUE_QUEUE_TIME);
	PyModule_AddIntConstant(poArenaLeagueModule, "EVENT_TIME",				ARENA_LEAGUE_EVENT_TIME);
	PyModule_AddIntConstant(poArenaLeagueModule, "REQUIRED_MAX_KILL",		ARENA_LEAGUE_REQUIRED_MAX_KILL);
}

#endif // __ARENA_LEAGUE__
