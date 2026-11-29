#include "StdAfx.h"
#include "Timer.h"
#include "StepTimer.h"
#include "../UserInterface/Locale_inc.h"
#include "StartupClientLog.h"
static LARGE_INTEGER gs_liTickCountPerSec;
static DWORD gs_dwBaseTime=0;
static DWORD gs_dwServerTime=0;
static DWORD gs_dwClientTime=0;
static DWORD gs_dwFrameTime=0;
static DWORD gs_dwFrameIndex=0;

#pragma comment(lib, "winmm.lib")

BOOL ELTimer_Init()
{
	/*
	gs_liTickCountPerSec.QuadPart=0;

	if (!QueryPerformanceFrequency(&gs_liTickCountPerSec))
		return 0;

	LARGE_INTEGER liTickCount;
	QueryPerformanceCounter(&liTickCount);
	gs_dwBaseTime= (liTickCount.QuadPart*1000  / gs_liTickCountPerSec.QuadPart);
	*/
	gs_dwBaseTime = timeGetTime();
	return 1;
}

DWORD ELTimer_GetMSec()
{
	//assert(gs_dwBaseTime!=0 && "ELTimer_Init ╕ª ╕╒└· ╜╟╟α╟╧╝╝┐Σ");
	//LARGE_INTEGER liTickCount;
	//QueryPerformanceCounter(&liTickCount);
	return timeGetTime() - gs_dwBaseTime; //(liTickCount.QuadPart*1000  / gs_liTickCountPerSec.QuadPart)-gs_dwBaseTime;
}

VOID	ELTimer_SetServerMSec(DWORD dwServerTime)
{
	NANOBEGIN
	if (0 != dwServerTime) // nanomite╕ª └º╟╤ ┤⌡╣╠ if
	{
		gs_dwServerTime = dwServerTime;
		// Align with DX11 StepTimer clock (same as reference client).
		gs_dwClientTime = static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds());
	}
	NANOEND
}

DWORD	ELTimer_GetServerMSec()
{
	return static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds()) - gs_dwClientTime + gs_dwServerTime;
}

DWORD	ELTimer_GetFrameMSec()
{
	return gs_dwFrameTime;
}

DWORD	ELTimer_GetServerFrameMSec()
{
	return ELTimer_GetFrameMSec() - gs_dwClientTime + gs_dwServerTime;
}

VOID	ELTimer_SetFrameMSec()
{
	gs_dwFrameTime = static_cast<DWORD>(DX::StepTimer::instance().GetTotalMillieSeconds());
	if (++gs_dwFrameIndex == 0)
		gs_dwFrameIndex = 1;
}

DWORD	ELTimer_GetFrameIndex()
{
	return gs_dwFrameIndex;
}

CTimer::CTimer()
{
	StartupClientLog_Write("CTimer ctor");
	ELTimer_Init();

	NANOBEGIN
	if (this) // nanomite╕ª └º╟╤ ┤⌡╣╠ if
	{
		m_dwCurrentTime = 0;
		m_bUseRealTime = true;
		m_index = 0;

		m_dwElapsedTime = 0;

		m_fCurrentTime = 0.0f;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		m_bHasCustomStep = false;
		m_customStepFirst = 16;
		m_customStepSecond = 1;
		m_bQpcBaseSet = false;
		m_liQpcLast.QuadPart = 0;
		m_liQpcFreq.QuadPart = 0;
		m_fElapsedSecondExact = 0.0f;
		m_bSyncedFromStepTimer = false;
#endif
	}
	NANOEND
}

CTimer::~CTimer()
{
}

void CTimer::SetBaseTime()
{
	m_dwCurrentTime = 0;
}

void CTimer::Advance()
{
	if (!m_bUseRealTime)
	{
		++m_index;

		if (m_index == 1)
			m_index = -1;

		m_dwElapsedTime = 16 + (m_index & 1);
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		if (m_bHasCustomStep)
			m_dwElapsedTime = m_customStepFirst + (m_index & m_customStepSecond);
#endif
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		m_fElapsedSecondExact = static_cast<float>(m_dwElapsedTime) / 1000.0f;
#endif
		m_dwCurrentTime += m_dwElapsedTime;
		m_fCurrentTime = m_dwCurrentTime / 1000.0f;
	}
	else
	{
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		if (m_liQpcFreq.QuadPart == 0)
			QueryPerformanceFrequency(&m_liQpcFreq);

		LARGE_INTEGER liNow;
		QueryPerformanceCounter(&liNow);

		if (!m_bQpcBaseSet)
		{
			m_bQpcBaseSet = true;
			m_liQpcLast = liNow;
			m_dwCurrentTime = ELTimer_GetMSec();
			m_dwElapsedTime = 0;
		}
		else
		{
			const LONGLONG deltaTicks = liNow.QuadPart - m_liQpcLast.QuadPart;
			m_liQpcLast = liNow;

			m_dwElapsedTime = 0;
			m_fElapsedSecondExact = 0.0f;
			if (deltaTicks > 0 && m_liQpcFreq.QuadPart > 0)
			{
				m_fElapsedSecondExact = static_cast<float>(
					static_cast<double>(deltaTicks) / static_cast<double>(m_liQpcFreq.QuadPart));
				if (m_fElapsedSecondExact > 0.1f)
					m_fElapsedSecondExact = 0.1f;
				m_dwElapsedTime = static_cast<DWORD>(m_fElapsedSecondExact * 1000.0f + 0.5f);
			}

			m_dwCurrentTime += m_dwElapsedTime;
		}
#else
		DWORD currentTime = ELTimer_GetMSec();

		if (m_dwCurrentTime == 0)
			m_dwCurrentTime = currentTime;

		m_dwElapsedTime = currentTime - m_dwCurrentTime;
		m_dwCurrentTime = currentTime;
#endif
	}
}

void CTimer::Adjust(int iTimeGap)
{
	m_dwCurrentTime += iTimeGap;
}

float CTimer::GetCurrentSecond()
{
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	// Prefer StepTimer-synced clock (QPC). Wall timeGetTime() was 1ms coarse and
	// desynced from SetElapsedSeconds → FX/skill/cooldown jitter at 144–360Hz.
	if (m_bSyncedFromStepTimer)
		return m_fCurrentTime;
#endif
	if (m_bUseRealTime)
		return ELTimer_GetMSec() / 1000.0f;

	return m_fCurrentTime;
}

DWORD CTimer::GetCurrentMillisecond()
{
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	if (m_bSyncedFromStepTimer)
		return m_dwCurrentTime;
#endif
	if (m_bUseRealTime)
		return ELTimer_GetMSec();

	return m_dwCurrentTime;
}

float CTimer::GetElapsedSecond()
{
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	if (m_bUseRealTime && m_fElapsedSecondExact > 0.0f)
		return m_fElapsedSecondExact;
#endif
	return GetElapsedMilliecond() / 1000.0f;
}

DWORD CTimer::GetElapsedMilliecond()
{
	if (!m_bUseRealTime)
		return m_dwElapsedTime;

	return m_dwElapsedTime;
}

void CTimer::UseCustomTime()
{
	m_bUseRealTime = false;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	m_bHasCustomStep = false;
	m_fElapsedSecondExact = 0.0f;
	m_bSyncedFromStepTimer = false;
	ResetAdvanceClock();
#endif
}

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
void CTimer::UseRealTime()
{
	m_bUseRealTime = true;
	m_bHasCustomStep = false;
	m_dwCurrentTime = 0;
	m_dwElapsedTime = 0;
	m_index = 0;
	m_bSyncedFromStepTimer = false;
	ResetAdvanceClock();
}

void CTimer::SetUpdateTime(BYTE first, BYTE second)
{
	m_bUseRealTime = false;
	m_bHasCustomStep = true;
	m_customStepFirst = first;
	m_customStepSecond = second;
	m_index = 0;
	m_fElapsedSecondExact = 0.0f;
}

void CTimer::ResetAdvanceClock()
{
	m_bQpcBaseSet = false;
	m_liQpcLast.QuadPart = 0;
	m_dwElapsedTime = 0;
	m_fElapsedSecondExact = 0.0f;
}

void CTimer::SetElapsedMillisecond(DWORD ms)
{
	m_dwElapsedTime = ms;
	m_fElapsedSecondExact = static_cast<float>(ms) / 1000.0f;
}

void CTimer::SetElapsedSeconds(double seconds)
{
	if (seconds < 0.0)
		seconds = 0.0;
	// Hitch clamp (same spirit as StepTimer / EffectManager)
	if (seconds > 0.1)
		seconds = 0.1;

	m_fElapsedSecondExact = static_cast<float>(seconds);
	// Keep ms for legacy callers; allow 0 when sub-ms (exact float still drives ani/FX).
	m_dwElapsedTime = static_cast<DWORD>(seconds * 1000.0 + 0.5);
	if (m_dwElapsedTime == 0 && seconds > 0.0)
		m_dwElapsedTime = 1; // non-zero for code paths that only read DWORD ms
}

void CTimer::SetStep(DWORD dwCurrentMs, DWORD dwElapsedMs)
{
	m_dwCurrentTime = dwCurrentMs;
	m_dwElapsedTime = dwElapsedMs;
	m_fCurrentTime = dwCurrentMs / 1000.0f;
	m_fElapsedSecondExact = dwElapsedMs / 1000.0f;
	m_bSyncedFromStepTimer = true;
}

void CTimer::SyncFromStepTimer()
{
	// StepTimer is the master clock (ORIGINS). CTimer mirrors QPC elapsed for
	// gameplay/camera; FrameSkip schedule stays permanently off.
	DX::StepTimer& st = DX::StepTimer::instance();
	double elapsed = st.GetElapsedSeconds();
	if (elapsed < 0.0)
		elapsed = 0.0;
	if (elapsed > 0.1)
		elapsed = 0.1;

	m_fElapsedSecondExact = static_cast<float>(elapsed);
	m_dwElapsedTime = static_cast<DWORD>(elapsed * 1000.0 + 0.5);
	if (m_dwElapsedTime == 0 && elapsed > 0.0)
		m_dwElapsedTime = 1;

	m_dwCurrentTime = static_cast<DWORD>(st.GetTotalMillieSeconds());
	m_fCurrentTime = static_cast<float>(st.GetTotalSeconds());
	m_bSyncedFromStepTimer = true;
}

void CTimer::ClearElapsedTick()
{
	m_dwElapsedTime = 0;
	m_fElapsedSecondExact = 0.0f;
}
#endif
