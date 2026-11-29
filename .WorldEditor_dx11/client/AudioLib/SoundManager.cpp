#include "stdafx.h"
#include "SoundManager.h"
#include "../eterBase/StartupClientLog.h"

/* SoundEngine is a CSingleton — must exist before CSoundManager::Create / ChangeSystem. */
namespace
{
	SoundEngine g_soundEngine;
}

namespace
{
	class CMaLoopSoundInstance : public ISoundInstance
	{
	public:
		explicit CMaLoopSoundInstance(MaSoundInstance* pInst)
			: m_pInst(pInst)
		{
		}

		virtual void Stop()
		{
			if (m_pInst)
				m_pInst->Stop();
		}

	private:
		MaSoundInstance* m_pInst;
	};

	/* Persistent adapters keyed by path (same 2D slot as SoundEngine). */
	std::unordered_map<std::string, CMaLoopSoundInstance*> s_loopAdapters;
}

CSoundManager::CSoundManager()
	: m_bInitialized(FALSE)
	, m_fSoundScale(1.0f)
	, m_fAmbienceSoundScale(1.0f)
	, m_fSoundVolume(1.0f)
	, m_fMusicVolume(1.0f)
{
	StartupClientLog_Write("CSoundManager ctor");
}

CSoundManager::~CSoundManager()
{
	Destroy();
}

BOOL CSoundManager::Create()
{
	if (m_bInitialized)
		return TRUE;
	m_bInitialized = SoundEngine::Instance().Initialize() ? TRUE : FALSE;
	return m_bInitialized;
}

void CSoundManager::Destroy()
{
	for (auto& kv : s_loopAdapters)
		delete kv.second;
	s_loopAdapters.clear();
	m_bInitialized = FALSE;
}

void CSoundManager::SetDirectSoundWindow(HWND)
{
}

void CSoundManager::SetPosition(float fx, float fy, float fz)
{
	SoundEngine::Instance().SetListenerPosition(fx, fy, fz);
}

void CSoundManager::SetDirection(float fxDir, float fyDir, float fzDir, float fxUp, float fyUp, float fzUp)
{
	SoundEngine::Instance().SetListenerOrientation(fxDir, fyDir, fzDir, fxUp, fyUp, fzUp);
}

void CSoundManager::Update()
{
	SoundEngine::Instance().Update();
}

float CSoundManager::GetSoundScale() { return m_fSoundScale; }
void CSoundManager::SetSoundScale(float fScale) { m_fSoundScale = fScale; }
void CSoundManager::SetAmbienceSoundScale(float fScale) { m_fAmbienceSoundScale = fScale; }

void CSoundManager::SetSoundVolume(float fVolume)
{
	m_fSoundVolume = fVolume;
	SoundEngine::Instance().SetSoundVolume(fVolume);
}

void CSoundManager::SetSoundVolumeRatio(float fRatio)
{
	SetSoundVolume(__ConvertRatioVolumeToApplyVolume(fRatio));
}

void CSoundManager::SetMusicVolume(float fVolume)
{
	m_fMusicVolume = fVolume;
	SoundEngine::Instance().SetMusicVolume(fVolume);
}

void CSoundManager::SetMusicVolumeRatio(float fRatio)
{
	SetMusicVolume(__ConvertRatioVolumeToApplyVolume(fRatio));
}

void CSoundManager::SetSoundVolumeGrade(int iGrade)
{
	SetSoundVolume(__ConvertGradeVolumeToApplyVolume(iGrade));
}

void CSoundManager::SetMusicVolumeGrade(int iGrade)
{
	SetMusicVolume(__ConvertGradeVolumeToApplyVolume(iGrade));
}

void CSoundManager::SaveVolume()
{
	SoundEngine::Instance().SaveVolume(true);
}

void CSoundManager::RestoreVolume()
{
	SoundEngine::Instance().RestoreVolume();
}

float CSoundManager::GetSoundVolume() { return m_fSoundVolume; }
float CSoundManager::GetMusicVolume() { return m_fMusicVolume; }

void CSoundManager::PlaySound2D(const char* c_szFileName)
{
	if (c_szFileName && *c_szFileName)
		SoundEngine::Instance().PlaySound2D(c_szFileName);
}

ISoundInstance* CSoundManager::PlaySound2DLoop(const char* c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
		return NULL;

	MaSoundInstance* pInst = SoundEngine::Instance().PlaySound2DLoop(c_szFileName);
	if (!pInst)
		return NULL;

	std::string key(c_szFileName);
	auto it = s_loopAdapters.find(key);
	if (it != s_loopAdapters.end())
	{
		delete it->second;
		s_loopAdapters.erase(it);
	}

	CMaLoopSoundInstance* pAdapter = new CMaLoopSoundInstance(pInst);
	s_loopAdapters[key] = pAdapter;
	return pAdapter;
}

void CSoundManager::PlaySound3D(float fx, float fy, float fz, const char* c_szFileName, int)
{
	if (c_szFileName && *c_szFileName)
		SoundEngine::Instance().PlaySound3D(c_szFileName, fx, fy, fz);
}

void CSoundManager::StopSound3D(int)
{
}

int CSoundManager::PlayAmbienceSound3D(float fx, float fy, float fz, const char* c_szFileName, int iPlayCount)
{
	if (c_szFileName && *c_szFileName)
		SoundEngine::Instance().PlayAmbienceSound3D(fx, fy, fz, c_szFileName, iPlayCount);
	return 0;
}

void CSoundManager::PlayCharacterSound3D(float fx, float fy, float fz, const char* c_szFileName, BOOL)
{
	PlaySound3D(fx, fy, fz, c_szFileName);
}

void CSoundManager::SetSoundVolume3D(int, float)
{
}

void CSoundManager::StopAllSound3D()
{
	SoundEngine::Instance().StopAllSound3D();
}

void CSoundManager::PlayMusic(const char* c_szFileName)
{
	if (c_szFileName && *c_szFileName)
		SoundEngine::Instance().FadeInMusic(c_szFileName, m_fMusicVolume, 0.1f);
}

void CSoundManager::FadeInMusic(const char* c_szFileName, float)
{
	if (c_szFileName && *c_szFileName)
		SoundEngine::Instance().FadeInMusic(c_szFileName, m_fMusicVolume);
}

void CSoundManager::FadeOutMusic(const char* c_szFileName, float)
{
	if (c_szFileName && *c_szFileName)
		SoundEngine::Instance().FadeOutMusic(c_szFileName);
}

void CSoundManager::FadeLimitOutMusic(const char* c_szFileName, float fLimitVolume, float)
{
	if (c_szFileName && *c_szFileName)
		SoundEngine::Instance().FadeOutMusic(c_szFileName, fLimitVolume);
}

void CSoundManager::FadeOutAllMusic()
{
	SoundEngine::Instance().FadeOutAllMusic();
}

void CSoundManager::FadeAll()
{
	FadeOutAllMusic();
	StopAllSound3D();
}

void CSoundManager::UpdateSoundData(DWORD, const NSound::TSoundDataVector*)
{
}

void CSoundManager::UpdateSoundData(float, float, float, DWORD, const NSound::TSoundDataVector*)
{
}

void CSoundManager::UpdateSoundInstance(float fx, float fy, float fz, DWORD dwcurFrame, const NSound::TSoundInstanceVector* c_pSoundInstanceVector, BOOL bCheckFrequency)
{
	SoundEngine::Instance().UpdateSoundInstance(fx, fy, fz, dwcurFrame, c_pSoundInstanceVector, bCheckFrequency ? true : false);
}

void CSoundManager::UpdateSoundInstance(DWORD dwcurFrame, const NSound::TSoundInstanceVector* c_pSoundInstanceVector)
{
	SoundEngine::Instance().UpdateSoundInstance(0.0f, 0.0f, 0.0f, dwcurFrame, c_pSoundInstanceVector, false);
}

float CSoundManager::__ConvertGradeVolumeToApplyVolume(int nVolumeGrade)
{
	if (nVolumeGrade < 0) nVolumeGrade = 0;
	if (nVolumeGrade > 5) nVolumeGrade = 5;
	return float(nVolumeGrade) / 5.0f;
}

float CSoundManager::__ConvertRatioVolumeToApplyVolume(float fVolumeRatio)
{
	if (fVolumeRatio < 0.0f) fVolumeRatio = 0.0f;
	if (fVolumeRatio > 1.0f) fVolumeRatio = 1.0f;
	return fVolumeRatio;
}
