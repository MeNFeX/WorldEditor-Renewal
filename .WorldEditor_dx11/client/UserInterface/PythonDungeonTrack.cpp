#include "StdAfx.h"

#ifdef __DUNGEON_INFO__

#ifdef snprintf
#undef snprintf
#endif

#include <json.hpp>

#include "PythonDungeonTrack.h"
#include "Locale.h"
#include "../EterPack/EterPackManager.h"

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

	int SafeInt(const nlohmann::json& jv, int def = 0)
	{
		if (jv.is_number_integer())
			return jv.get<int>();
		if (jv.is_number())
			return static_cast<int>(jv.get<double>());
		return def;
	}
}

CPythonDungeonTrack::CPythonDungeonTrack()
	: m_bLoaded(false)
{
}

CPythonDungeonTrack::~CPythonDungeonTrack()
{
	Clear();
}

void CPythonDungeonTrack::Clear()
{
	m_vecEntries.clear();
	m_bLoaded = false;
}

bool CPythonDungeonTrack::LoadFromPack(const char* pszPath)
{
	Clear();

	std::string stText;
	if (!LoadTextFromPack(pszPath, stText))
	{
		TraceError("CPythonDungeonTrack::LoadFromPack: cannot read '%s'", pszPath);
		return false;
	}

	using js = nlohmann::json;

	js jf;
	try
	{
		jf = js::parse(stText.begin(), stText.end());
	}
	catch (const std::exception& e)
	{
		TraceError("CPythonDungeonTrack::LoadFromPack: parse error in '%s': %s", pszPath, e.what());
		return false;
	}

	if (!jf.value("enabled", true))
	{
		m_bLoaded = true;
		return true;
	}

	if (!jf.contains("dungeons") || !jf["dungeons"].is_object())
	{
		TraceError("CPythonDungeonTrack::LoadFromPack: missing 'dungeons' object in '%s'", pszPath);
		return false;
	}

	for (const auto& it : jf["dungeons"].items())
	{
		const js& entry = it.value();
		if (!entry.is_object())
			continue;

		if (!entry.value("enabled", true))
			continue;

		if (!entry.value("show_in_track", true))
			continue;

		DWORD dwBossVnum = 0;
		if (entry.contains("boss_vnum") && entry["boss_vnum"].is_number())
			dwBossVnum = static_cast<DWORD>(SafeInt(entry["boss_vnum"]));

		if (dwBossVnum == 0)
			continue;

		SDungeonTrackEntry e;
		e.stId = entry.value("id", it.key());
		e.stDisplayName = entry.value("display_name", it.key());
		e.stQuestFlagName = entry.value("quest_flag_name", it.key() + "_zone");
		e.stHandler = entry.value("handler", "");
		e.dwBossVnum = dwBossVnum;
		e.dwBossMobVnum = static_cast<DWORD>(SafeInt(entry.value("boss_mob_vnum", (int)dwBossVnum)));
		e.dwNpcVnum = static_cast<DWORD>(SafeInt(entry.value("npc_vnum", 0)));
		e.bEnabled = true;
		e.bShowInTrack = true;

		e.dwTrackBossVnum = static_cast<DWORD>(SafeInt(entry.value("track_boss_vnum", 0)));
		if (e.dwTrackBossVnum == 0)
			e.dwTrackBossVnum = dwBossVnum;

		if (entry.contains("level") && entry["level"].is_object())
		{
			e.iLevelMin = SafeInt(entry["level"].value("min", 0));
			e.iLevelMax = SafeInt(entry["level"].value("max", 0));
		}
		else
		{
			e.iLevelMin = 0;
			e.iLevelMax = 0;
		}

		if (entry.contains("timers") && entry["timers"].is_object())
			e.iCooldownSec = SafeInt(entry["timers"].value("cooldown_sec", 0));
		else
			e.iCooldownSec = 0;

		e.bGroup = false;
		if (entry.contains("options") && entry["options"].is_object())
			e.bGroup = entry["options"].value("party_enter", false);
		else if (entry.contains("party"))
			e.bGroup = true;

		e.dwTicketVnum = 0;
		e.iTicketCount = 1;
		e.vecTickets.clear();

		if (entry.contains("ticket"))
		{
			const js& ticket = entry["ticket"];
			if (ticket.is_object())
			{
				e.dwTicketVnum = static_cast<DWORD>(SafeInt(ticket.value("vnum", 0)));
				e.iTicketCount = SafeInt(ticket.value("count", 1));
				if (e.dwTicketVnum > 0)
					e.vecTickets.emplace_back(e.dwTicketVnum, e.iTicketCount);
			}
			else if (ticket.is_array())
			{
				for (const auto& t : ticket)
				{
					DWORD vnum = 0;
					int count = 1;
					if (t.is_object())
					{
						vnum = static_cast<DWORD>(SafeInt(t.value("vnum", 0)));
						count = SafeInt(t.value("count", 1));
					}
					else if (t.is_array() && t.size() >= 2)
					{
						vnum = static_cast<DWORD>(SafeInt(t[0]));
						count = SafeInt(t[1]);
					}
					if (vnum > 0)
						e.vecTickets.emplace_back(vnum, count);
				}
				if (!e.vecTickets.empty())
				{
					e.dwTicketVnum = e.vecTickets[0].first;
					e.iTicketCount = e.vecTickets[0].second;
				}
			}
		}

		m_vecEntries.push_back(std::move(e));
	}

	m_bLoaded = true;
	return true;
}

const SDungeonTrackEntry* CPythonDungeonTrack::GetEntryByIndex(int iIdx) const
{
	if (iIdx < 0 || iIdx >= (int)m_vecEntries.size())
		return nullptr;
	return &m_vecEntries[iIdx];
}

const SDungeonTrackEntry* CPythonDungeonTrack::GetEntryByTrackBoss(DWORD dwVnum) const
{
	for (const auto& e : m_vecEntries)
	{
		if (e.dwTrackBossVnum == dwVnum || e.dwBossVnum == dwVnum)
			return &e;
	}
	return nullptr;
}

// ─── Python module functions ──────────────────────────────────────────────────

PyObject* appDungeonTrackLoad(PyObject* poSelf, PyObject* poArgs)
{
	CPythonDungeonTrack* pInst = CPythonDungeonTrack::InstancePtr();
	if (!pInst)
		return Py_BuildValue("i", 0);

	char szPath[256];
	snprintf(szPath, sizeof(szPath), "%s/dungeons.json", LocaleService_GetLocalePath());

	bool ok = pInst->LoadFromPack(szPath);
	return Py_BuildValue("i", ok ? 1 : 0);
}

PyObject* appDungeonTrackIsLoaded(PyObject* poSelf, PyObject* poArgs)
{
	CPythonDungeonTrack* pInst = CPythonDungeonTrack::InstancePtr();
	if (!pInst)
		return Py_BuildValue("i", 0);
	return Py_BuildValue("i", pInst->IsLoaded() ? 1 : 0);
}

PyObject* appDungeonTrackGetCount(PyObject* poSelf, PyObject* poArgs)
{
	CPythonDungeonTrack* pInst = CPythonDungeonTrack::InstancePtr();
	if (!pInst)
		return Py_BuildValue("i", 0);
	return Py_BuildValue("i", pInst->GetEntryCount());
}

PyObject* appDungeonTrackGetEntry(PyObject* poSelf, PyObject* poArgs)
{
	CPythonDungeonTrack* pInst = CPythonDungeonTrack::InstancePtr();
	if (!pInst)
		return Py_BuildNone();

	int iIdx = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iIdx))
		return Py_BuildException();

	const SDungeonTrackEntry* pE = pInst->GetEntryByIndex(iIdx);
	if (!pE)
		return Py_BuildNone();

	PyObject* poTickets = PyList_New(0);
	for (const auto& t : pE->vecTickets)
	{
		PyObject* poTick = Py_BuildValue("(ii)", (int)t.first, t.second);
		PyList_Append(poTickets, poTick);
		Py_DECREF(poTick);
	}

	PyObject* poEntry = Py_BuildValue("{s:i,s:i,s:i,s:s,s:s,s:i,s:i,s:i,s:i,s:i,s:i,s:O,s:s}",
		"track_boss_vnum",	(int)pE->dwTrackBossVnum,
		"boss_vnum",		(int)pE->dwBossVnum,
		"boss_mob_vnum",	(int)pE->dwBossMobVnum,
		"display_name",		pE->stDisplayName.c_str(),
		"quest_flag",		pE->stQuestFlagName.c_str(),
		"level_min",		pE->iLevelMin,
		"level_max",		pE->iLevelMax,
		"cooldown_sec",		pE->iCooldownSec,
		"is_group",			pE->bGroup ? 1 : 0,
		"ticket_vnum",		(int)pE->dwTicketVnum,
		"ticket_count",		pE->iTicketCount,
		"tickets",			poTickets,
		"id",				pE->stId.c_str()
	);

	Py_DECREF(poTickets);
	return poEntry;
}

PyObject* appDungeonTrackGetAll(PyObject* poSelf, PyObject* poArgs)
{
	CPythonDungeonTrack* pInst = CPythonDungeonTrack::InstancePtr();
	if (!pInst)
		return PyList_New(0);

	const auto& vec = pInst->GetEntries();
	PyObject* poList = PyList_New((int)vec.size());

	for (int i = 0; i < (int)vec.size(); ++i)
	{
		const SDungeonTrackEntry& e = vec[i];

		PyObject* poTickets = PyList_New(0);
		for (const auto& t : e.vecTickets)
		{
			PyObject* poTick = Py_BuildValue("(ii)", (int)t.first, t.second);
			PyList_Append(poTickets, poTick);
			Py_DECREF(poTick);
		}

		PyObject* poEntry = Py_BuildValue("{s:i,s:i,s:i,s:s,s:s,s:i,s:i,s:i,s:i,s:i,s:i,s:O,s:s}",
			"track_boss_vnum",	(int)e.dwTrackBossVnum,
			"boss_vnum",		(int)e.dwBossVnum,
			"boss_mob_vnum",	(int)e.dwBossMobVnum,
			"display_name",		e.stDisplayName.c_str(),
			"quest_flag",		e.stQuestFlagName.c_str(),
			"level_min",		e.iLevelMin,
			"level_max",		e.iLevelMax,
			"cooldown_sec",		e.iCooldownSec,
			"is_group",			e.bGroup ? 1 : 0,
			"ticket_vnum",		(int)e.dwTicketVnum,
			"ticket_count",		e.iTicketCount,
			"tickets",			poTickets,
			"id",				e.stId.c_str()
		);

		Py_DECREF(poTickets);
		PyList_SetItem(poList, i, poEntry);
	}

	return poList;
}

void initDungeonTrack()
{
	static PyMethodDef s_methods[] =
	{
		{ "DungeonTrackLoad",		appDungeonTrackLoad,		METH_VARARGS },
		{ "DungeonTrackIsLoaded",	appDungeonTrackIsLoaded,	METH_VARARGS },
		{ "DungeonTrackGetCount",	appDungeonTrackGetCount,	METH_VARARGS },
		{ "DungeonTrackGetEntry",	appDungeonTrackGetEntry,	METH_VARARGS },
		{ "DungeonTrackGetAll",		appDungeonTrackGetAll,		METH_VARARGS },
		{ nullptr, nullptr, 0 },
	};

	PyObject* poModule = PyImport_ImportModule("app");
	if (poModule)
	{
		for (PyMethodDef* m = s_methods; m->ml_name; ++m)
		{
			PyObject* poFunc = PyCFunction_New(m, nullptr);
			PyObject_SetAttrString(poModule, m->ml_name, poFunc);
			Py_DECREF(poFunc);
		}
		Py_DECREF(poModule);
	}
}

#endif // __DUNGEON_INFO__
