#include "StdAfx.h"

#include "PythonApplication.h"
#include "PythonSystem.h"

#include "../GameLib/GameType.h"

#include "../EterGrnLib/ModelInstance.h"

#include "../EterGrnLib/Material.h"
#include "../EffectLib/EffectManager.h"
#include "../EterLib/GrpBase.h"
#include "../eterBase/StepTimer.h"

#ifdef ENABLE_ORIGINS_FPS_SYSTEM



extern double g_specularSpd;



namespace

{

struct SFpsPreset
{
	unsigned int fps;
};

// FPS cap is enforced by DX::StepTimer::WaitForNextFrame (DX11 reference style).
// Nelimitat = SetTargetFPS(0) → WaitForNextFrame no-ops; Present uses ALLOW_TEARING
// when windowed + VSync off. Keep presets in sync with uiscript fps_limit_*.
const SFpsPreset kFpsPresets[] =
{
	{ 60 },
	{ 90 },
	{ 120 },
	{ 144 },
	{ 180 },
	{ 240 },
	{ 360 },
	{ 480 },
	{ 1000 },
};



const unsigned int kFpsPresetCount = sizeof(kFpsPresets) / sizeof(kFpsPresets[0]);



void ApplyAniFpsRange()
{
	ANIFPS_MIN = 60;
	ANIFPS_MAX = 120;
}

unsigned int GetClampedMonitorRefreshHz()
{
	UINT hz = CGraphicBase::GetMonitorRefreshRate();
	if (hz < 60)
		hz = 60;
	if (hz > 360)
		hz = 360;
	return hz;
}

}



unsigned int NormalizeTargetFps(int fps)

{

	if (fps <= 0)

		return 0;



	for (unsigned int i = 0; i < kFpsPresetCount; ++i)

	{

		if (static_cast<int>(kFpsPresets[i].fps) == fps)

			return kFpsPresets[i].fps;

	}



	if (fps < 60)

		return 60;

	// Allow uncapped-style high targets; 0 remains Unlimited (no WaitForNextFrame).
	if (fps > 1000)

		return 1000;



	return static_cast<unsigned int>(fps);

}



void CPythonApplication::ResetOriginsFpsClocks()

{

	const DWORD dwPreserveServerTime = ELTimer_GetServerMSec();

	DX::StepTimer::instance().ResetElapsedTime();
	CTimer::Instance().UseRealTime();
	CTimer::Instance().SyncFromStepTimer();

	CGrannyMaterial::ResetSpecularScrollClock();
	CEffectManager::ResetOriginsEffectClock();

	ELTimer_SetServerMSec(dwPreserveServerTime);

	m_isFrameSkipDisable = true;

}



unsigned int CPythonApplication::GetMonitorRefreshHz() const
{
	return GetClampedMonitorRefreshHz();
}

void CPythonApplication::ApplyTargetFps(unsigned int fps)
{
	fps = NormalizeTargetFps(static_cast<int>(fps));

	ResetFrameSchedule();
	ResetOriginsFpsClocks();

	g_fGameFPS = GAME_LOGIC_FPS;
	ApplyAniFpsRange();
	g_specularSpd = 0.55;
	m_isFrameSkipDisable = true;

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	// Unlimited: Present(0)+tearing so FPS is not locked to display Hz.
	// Numbered caps: honour the user's VSync toggle from cfg.
	if (fps == 0)
		m_grpDevice.SetVSync(false);
	else
		m_grpDevice.SetVSync(CPythonSystem::Instance().IsVSync());
#else
	m_grpDevice.SetVSync(false);
#endif

	// Unlimited (0): no WaitForNextFrame. VSync off so Present does not re-cap to Hz.
	// Numbered caps: pacing only — F9 Update/Deform/Effects ms must stay the same
	// vs Unlimited (Phase 1 validation: uncapping ≠ cheaper frames).
	m_iFPS = fps;
	DX::StepTimer& st = DX::StepTimer::instance();
	st.SetFixedTimeStep(false); // never multi-Update per display frame
	st.SetTargetElapsedSeconds(1.0 / GAME_LOGIC_FPS); // ready if fixed step ever opted in
	st.SetTargetFPS(fps);
	CTimer::Instance().UseRealTime();
	CTimer::Instance().SyncFromStepTimer();
}



void CPythonApplication::SetFPS(int iFPS)
{
	ApplyTargetFps(static_cast<unsigned int>(NormalizeTargetFps(iFPS)));
}



#endif
