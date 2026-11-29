#include "StdAfx.h"

#ifdef ENABLE_GAME_STATISTICS

#include "PythonGameStatistics.h"
#include "PythonNetworkStream.h"
#include "PythonApplication.h"
#include "Packet.h"

CPythonGameStatistics::CPythonGameStatistics()
	: m_wLastRequestedID(0)
	, m_bHasPersonalStatsCache(false)
{
	memset(&m_personalStatsCache, 0, sizeof(m_personalStatsCache));
}

CPythonGameStatistics::~CPythonGameStatistics()
{
	m_rankingCache.clear();
}

void CPythonGameStatistics::ClearInfo()
{
	m_rankingCache.clear();
	m_wLastRequestedID = 0;
}

void CPythonGameStatistics::ClearPersonalInfo()
{
	m_bHasPersonalStatsCache = false;
	memset(&m_personalStatsCache, 0, sizeof(m_personalStatsCache));
}

void CPythonGameStatistics::InvalidateRankingCache(WORD wRankingID)
{
	m_rankingCache.erase(wRankingID);
}

void CPythonGameStatistics::SendRequestRankingInfo(WORD wRankingID)
{
	m_wLastRequestedID = wRankingID;

	if (0 == wRankingID)
		return;

	CPythonNetworkStream* pNetworkStream = CPythonNetworkStream::InstancePtr();
	if (!pNetworkStream || !pNetworkStream->IsOnline())
		return;

	pNetworkStream->SendGameStatisticsRequest(wRankingID);
}

void CPythonGameStatistics::SendRequestPersonalStatistics()
{
	CPythonNetworkStream* pNetworkStream = CPythonNetworkStream::InstancePtr();
	if (!pNetworkStream || !pNetworkStream->IsOnline())
		return;

	pNetworkStream->SendGameStatisticsPersonalRequest();
}

void CPythonGameStatistics::OnRecvPersonalStatistics(const TPacketGCGameStatisticsPersonal& pack)
{
	m_personalStatsCache.expireTime = pack.dwExpireTime;
	m_personalStatsCache.cachedAt = CPythonApplication::Instance().GetServerTimeStamp();
	m_personalStatsCache.count = pack.bCount;

	for (int i = 0; i < GAME_PERSONAL_STAT_MAX; ++i)
	{
		m_personalStatsCache.allTime[i] = pack.lAllTime[i];
		m_personalStatsCache.weekly[i] = pack.lWeekly[i];
	}

	m_bHasPersonalStatsCache = true;

	CPythonNetworkStream* pNetworkStream = CPythonNetworkStream::InstancePtr();
	if (!pNetworkStream)
		return;

	PyObject* poPhaseWnd = pNetworkStream->GetGamePhaseWindow();
	if (!poPhaseWnd)
		return;

	PyCallClassMemberFunc(
		poPhaseWnd,
		"BINARY_GameStatisticsPersonalRefresh",
		Py_BuildValue("()"));
}

const CPythonGameStatistics::SPersonalStatsCache* CPythonGameStatistics::GetPersonalStatsCache() const
{
	if (!m_bHasPersonalStatsCache)
		return NULL;
	return &m_personalStatsCache;
}

long long CPythonGameStatistics::GetPersonalValue(BYTE bCategory, bool bWeekly) const
{
	if (!m_bHasPersonalStatsCache || bCategory >= m_personalStatsCache.count)
		return 0;

	if (bWeekly)
		return m_personalStatsCache.weekly[bCategory];

	return m_personalStatsCache.allTime[bCategory];
}

DWORD CPythonGameStatistics::GetPersonalExpireTime() const
{
	if (!m_bHasPersonalStatsCache)
		return 0;
	return m_personalStatsCache.expireTime;
}

void CPythonGameStatistics::OnRecvRanking(const TPacketGCGameStatistics& pack)
{
	SRankingCache cache;
	cache.rankingID = pack.wRankingID;
	cache.expireTime = pack.dwExpireTime;
	cache.nextRefresh = pack.dwNextRefresh;
	cache.personalRank = pack.wPersonalRank;
	cache.personalValue = pack.lPersonalValue;
	cache.cachedAt = CPythonApplication::Instance().GetServerTimeStamp();

	cache.entries.clear();
	for (int i = 0; i < GAME_STATISTICS_MAX_RANK; ++i)
	{
		if (!pack.entries[i].szName[0])
			continue;

		SRankingEntry entry;
		entry.bPos = pack.entries[i].bPos;
		entry.name = pack.entries[i].szName;
		entry.guild = pack.entries[i].szGuild;
		entry.empire = pack.entries[i].bEmpire;
		entry.value = pack.entries[i].lValue;
		cache.entries.push_back(entry);
	}

	m_rankingCache[pack.wRankingID] = cache;

	CPythonNetworkStream* pNetworkStream = CPythonNetworkStream::InstancePtr();
	if (!pNetworkStream)
		return;

	PyObject* poPhaseWnd = pNetworkStream->GetGamePhaseWindow();
	if (!poPhaseWnd)
		return;

	PyCallClassMemberFunc(
		poPhaseWnd,
		"BINARY_GameStatisticsRankingRefresh",
		Py_BuildValue("(i)", pack.wRankingID));
}

const CPythonGameStatistics::SRankingCache* CPythonGameStatistics::GetRankingCache(WORD wRankingID) const
{
	std::map<WORD, SRankingCache>::const_iterator it = m_rankingCache.find(wRankingID);
	if (it == m_rankingCache.end())
		return NULL;
	return &it->second;
}

bool CPythonGameStatistics::IsRankingNeedRequest(WORD wRankingID) const
{
	const SRankingCache* cache = GetRankingCache(wRankingID);
	if (!cache)
		return true;

	const DWORD now = CPythonApplication::Instance().GetServerTimeStamp();
	if (cache->nextRefresh > 0 && now >= cache->nextRefresh)
		return true;

	return (now >= cache->cachedAt + 60);
}

DWORD CPythonGameStatistics::GetRankingNextRefresh(WORD wRankingID) const
{
	const SRankingCache* cache = GetRankingCache(wRankingID);
	if (!cache)
		return 0;
	return cache->nextRefresh;
}

DWORD CPythonGameStatistics::GetRankingExpireTime(WORD wRankingID) const
{
	const SRankingCache* cache = GetRankingCache(wRankingID);
	if (!cache)
		return 0;
	return cache->expireTime;
}

WORD CPythonGameStatistics::GetPersonalRank(WORD wRankingID) const
{
	const SRankingCache* cache = GetRankingCache(wRankingID);
	if (!cache)
		return 0;
	return cache->personalRank;
}

long long CPythonGameStatistics::GetPersonalInfo(WORD wRankingID) const
{
	const SRankingCache* cache = GetRankingCache(wRankingID);
	if (!cache)
		return 0;
	return cache->personalValue;
}

PyObject* gameStatisticsSendRequestRankingInfo(PyObject* poSelf, PyObject* poArgs)
{
	int iRankingID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankingID))
		return Py_BadArgument();

	if (!CPythonGameStatistics::InstancePtr())
		return Py_BuildNone();

	CPythonGameStatistics::Instance().SendRequestRankingInfo(static_cast<WORD>(iRankingID));
	return Py_BuildNone();
}

PyObject* gameStatisticsClearInfo(PyObject* poSelf, PyObject* poArgs)
{
	CPythonGameStatistics::Instance().ClearInfo();
	return Py_BuildNone();
}

PyObject* gameStatisticsClearPersonalInfo(PyObject* poSelf, PyObject* poArgs)
{
	CPythonGameStatistics::Instance().ClearPersonalInfo();
	return Py_BuildNone();
}

PyObject* gameStatisticsInvalidateRankingCache(PyObject* poSelf, PyObject* poArgs)
{
	int iRankingID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankingID))
		return Py_BadArgument();

	CPythonGameStatistics::Instance().InvalidateRankingCache(static_cast<WORD>(iRankingID));
	return Py_BuildNone();
}

PyObject* gameStatisticsGetRankingData(PyObject* poSelf, PyObject* poArgs)
{
	int iRankingID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankingID))
		return Py_BadArgument();

	const CPythonGameStatistics::SRankingCache* cache = CPythonGameStatistics::Instance().GetRankingCache(static_cast<WORD>(iRankingID));
	if (!cache)
		return Py_BuildValue("O", Py_None);

	PyObject* pyList = PyList_New(0);
	for (size_t i = 0; i < cache->entries.size(); ++i)
	{
		const CPythonGameStatistics::SRankingEntry& entry = cache->entries[i];
		PyObject* pyTuple = Py_BuildValue(
			"(issil)",
			entry.bPos,
			entry.name.c_str(),
			entry.guild.c_str(),
			entry.empire,
			entry.value);
		PyList_Append(pyList, pyTuple);
		Py_DECREF(pyTuple);
	}

	return pyList;
}

PyObject* gameStatisticsGetPersonalRank(PyObject* poSelf, PyObject* poArgs)
{
	int iRankingID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankingID))
		return Py_BadArgument();

	return Py_BuildValue("i", CPythonGameStatistics::Instance().GetPersonalRank(static_cast<WORD>(iRankingID)));
}

PyObject* gameStatisticsGetPersonalInfo(PyObject* poSelf, PyObject* poArgs)
{
	int iRankingID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankingID))
		return Py_BadArgument();

	return Py_BuildValue("L", CPythonGameStatistics::Instance().GetPersonalInfo(static_cast<WORD>(iRankingID)));
}

PyObject* gameStatisticsSendRequestPersonalStatistics(PyObject* poSelf, PyObject* poArgs)
{
	CPythonGameStatistics::Instance().SendRequestPersonalStatistics();
	return Py_BuildNone();
}

PyObject* gameStatisticsGetPersonalValue(PyObject* poSelf, PyObject* poArgs)
{
	int iCategory = 0;
	int iTimeType = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iCategory))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iTimeType))
		return Py_BadArgument();

	return Py_BuildValue("L", CPythonGameStatistics::Instance().GetPersonalValue(
		static_cast<BYTE>(iCategory), iTimeType != 0));
}

PyObject* gameStatisticsGetPersonalExpireTime(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonGameStatistics::Instance().GetPersonalExpireTime());
}

PyObject* gameStatisticsGetRankingNextRefresh(PyObject* poSelf, PyObject* poArgs)
{
	int iRankingID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankingID))
		return Py_BadArgument();

	return Py_BuildValue("i", CPythonGameStatistics::Instance().GetRankingNextRefresh(static_cast<WORD>(iRankingID)));
}

PyObject* gameStatisticsGetRankingExpireTime(PyObject* poSelf, PyObject* poArgs)
{
	int iRankingID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankingID))
		return Py_BadArgument();

	return Py_BuildValue("i", CPythonGameStatistics::Instance().GetRankingExpireTime(static_cast<WORD>(iRankingID)));
}

PyObject* gameStatisticsIsRankingNeedRequest(PyObject* poSelf, PyObject* poArgs)
{
	int iRankingID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iRankingID))
		return Py_BadArgument();

	return Py_BuildValue("i", CPythonGameStatistics::Instance().IsRankingNeedRequest(static_cast<WORD>(iRankingID)) ? 1 : 0);
}

void initgameStatistics()
{
	static PyMethodDef s_methods[] =
	{
		{ "SendRequestRankingInfo", gameStatisticsSendRequestRankingInfo, METH_VARARGS },
		{ "ClearInfo", gameStatisticsClearInfo, METH_VARARGS },
		{ "ClearPersonalInfo", gameStatisticsClearPersonalInfo, METH_VARARGS },
		{ "InvalidateRankingCache", gameStatisticsInvalidateRankingCache, METH_VARARGS },
		{ "GetRankingData", gameStatisticsGetRankingData, METH_VARARGS },
		{ "GetPersonalRank", gameStatisticsGetPersonalRank, METH_VARARGS },
		{ "GetPersonalInfo", gameStatisticsGetPersonalInfo, METH_VARARGS },
		{ "SendRequestPersonalStatistics", gameStatisticsSendRequestPersonalStatistics, METH_VARARGS },
		{ "GetPersonalValue", gameStatisticsGetPersonalValue, METH_VARARGS },
		{ "GetPersonalExpireTime", gameStatisticsGetPersonalExpireTime, METH_VARARGS },
		{ "GetRankingNextRefresh", gameStatisticsGetRankingNextRefresh, METH_VARARGS },
		{ "GetRankingExpireTime", gameStatisticsGetRankingExpireTime, METH_VARARGS },
		{ "IsRankingNeedRequest", gameStatisticsIsRankingNeedRequest, METH_VARARGS },
		{ NULL, NULL, NULL },
	};

	Py_InitModule("gameStatistics", s_methods);
}

#endif
