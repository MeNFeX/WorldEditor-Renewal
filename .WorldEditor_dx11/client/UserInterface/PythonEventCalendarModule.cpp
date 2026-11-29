#include "StdAfx.h"
#include "EventCalendarManager.h"

#ifdef ENABLE_EVENT_CALENDAR_MANAGER

#include <map>

struct SEventCalendarEntry
{
	BYTE eventIndex;
	int startTime;
	int endTime;
	DWORD value0;
	DWORD value1;
	DWORD value2;
	DWORD value3;
	bool bActivable;
};

static std::map<WORD, SEventCalendarEntry> s_eventMap;
static int s_iTimeOffset = 0;

void eventCalendar_Clear()
{
	s_eventMap.clear();
}

void eventCalendar_SetTimeOffset(int serverTime)
{
	s_iTimeOffset = static_cast<int>(time(NULL)) - serverTime;
}

void eventCalendar_SetEvent(WORD eventID, BYTE eventIndex, int startTime, int endTime, DWORD value0, DWORD value1, DWORD value2, DWORD value3, bool bActivable)
{
	if (eventID == 0)
		return;

	SEventCalendarEntry entry;
	entry.eventIndex = eventIndex;
	entry.startTime = startTime;
	entry.endTime = endTime;
	entry.value0 = value0;
	entry.value1 = value1;
	entry.value2 = value2;
	entry.value3 = value3;
	entry.bActivable = bActivable;
	s_eventMap[eventID] = entry;
}

PyObject* eventCalendarGetEventID(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poList = PyList_New(0);
	for (std::map<WORD, SEventCalendarEntry>::const_iterator it = s_eventMap.begin(); it != s_eventMap.end(); ++it)
		PyList_Append(poList, PyInt_FromLong(it->first));
	return poList;
}

PyObject* eventCalendarGetEventInfo(PyObject* poSelf, PyObject* poArgs)
{
	int eventID = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &eventID))
		return Py_BuildException();

	std::map<WORD, SEventCalendarEntry>::const_iterator it = s_eventMap.find(static_cast<WORD>(eventID));
	if (it == s_eventMap.end())
		return Py_BuildValue("()");

	const SEventCalendarEntry& entry = it->second;
	return Py_BuildValue("(iiiiiiii)",
		entry.eventIndex,
		entry.startTime,
		entry.endTime,
		entry.value0,
		entry.value1,
		entry.value2,
		entry.value3,
		entry.bActivable ? 1 : 0);
}

PyObject* eventCalendarToLocalTimeStamp(PyObject* poSelf, PyObject* poArgs)
{
	int timestamp = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &timestamp))
		return Py_BuildException();
	return PyInt_FromLong(timestamp + s_iTimeOffset);
}

PyObject* eventCalendarToServerTimeStamp(PyObject* poSelf, PyObject* poArgs)
{
	int timestamp = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &timestamp))
		return Py_BuildException();
	return PyInt_FromLong(timestamp - s_iTimeOffset);
}

void initeventcalendar()
{
	static PyMethodDef s_methods[] =
	{
		{ "GetEventID", eventCalendarGetEventID, METH_VARARGS },
		{ "GetEventInfo", eventCalendarGetEventInfo, METH_VARARGS },
		{ "ToLocalTimeStamp", eventCalendarToLocalTimeStamp, METH_VARARGS },
		{ "ToServerTimeStamp", eventCalendarToServerTimeStamp, METH_VARARGS },
		{ NULL, NULL, NULL },
	};

	Py_InitModule("eventCalendar", s_methods);
}

#endif
