#pragma once

#include <windows.h>
#include "Singleton.h"
#include "../UserInterface/Locale_inc.h"

class CTimer : public CSingleton<CTimer>
{
	public:
		CTimer();
		virtual ~CTimer();

		void	Advance();
		void	Adjust(int iTimeGap);
		void	SetBaseTime();

		float	GetCurrentSecond();
		DWORD	GetCurrentMillisecond();

		float	GetElapsedSecond();
		DWORD	GetElapsedMilliecond();

		void	UseCustomTime();
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		void	UseRealTime();
		void	SetUpdateTime(BYTE first, BYTE second);
		void	SetElapsedMillisecond(DWORD ms);
		// Sub-ms precise (unlimited / 144–360Hz). DWORD ms round-trip zeroes dt and breaks ani/FX.
		void	SetElapsedSeconds(double seconds);
		// Full sync from DX::StepTimer (total + elapsed) — zip StepTimer-main SetStep.
		void	SetStep(DWORD dwCurrentMs, DWORD dwElapsedMs);
		void	SyncFromStepTimer();
		void	ClearElapsedTick();
		void	ResetAdvanceClock();
#endif
	protected:
		bool	m_bUseRealTime;
		DWORD	m_dwBaseTime;
		DWORD	m_dwCurrentTime;
		float	m_fCurrentTime;
		DWORD	m_dwElapsedTime;
		int		m_index;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		bool	m_bHasCustomStep;
		BYTE	m_customStepFirst;
		BYTE	m_customStepSecond;
		bool	m_bQpcBaseSet;
		LARGE_INTEGER m_liQpcLast;
		LARGE_INTEGER m_liQpcFreq;
		float	m_fElapsedSecondExact;
		bool	m_bSyncedFromStepTimer;
#endif
};

BOOL	ELTimer_Init();

DWORD	ELTimer_GetMSec();

VOID	ELTimer_SetServerMSec(DWORD dwServerTime);
DWORD	ELTimer_GetServerMSec();

VOID	ELTimer_SetFrameMSec();
DWORD	ELTimer_GetFrameMSec();
// Monotonic render-frame counter (+1 per ELTimer_SetFrameMSec). Use this for
// "once per frame" guards: FrameMSec has 1 ms resolution, so above ~1000 FPS
// consecutive frames share the same value and a guard keyed on it skips work.
DWORD	ELTimer_GetFrameIndex();