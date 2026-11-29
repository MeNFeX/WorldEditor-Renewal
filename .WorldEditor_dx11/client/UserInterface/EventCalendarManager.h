#pragma once

#ifdef ENABLE_EVENT_CALENDAR_MANAGER

void eventCalendar_Clear();
void eventCalendar_SetTimeOffset(int serverTime);
void eventCalendar_SetEvent(WORD eventID, BYTE eventIndex, int startTime, int endTime, DWORD value0, DWORD value1, DWORD value2, DWORD value3, bool bActivable);
void initeventcalendar();

#endif
