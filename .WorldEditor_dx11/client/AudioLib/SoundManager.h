#pragma once

#include "../eterBase/Singleton.h"
#include "SoundEngine.h"
#include "Type.h"

/* Minimal loop handle used by SnowEnvironment (blizzard). */
class ISoundInstance
{
public:
	virtual ~ISoundInstance() {}
	virtual void Stop() = 0;
};

/* Compatibility no-op: Miles used pack-mode for ASI codecs; AudioLib reads via EterPack. */
class CSoundData
{
public:
	static void SetPackMode() {}
};

class CSoundManager : public CSingleton<CSoundManager>
{
public:
	CSoundManager();
	virtual ~CSoundManager();

	BOOL Create();
	void Destroy();
	void SetDirectSoundWindow(HWND hWnd);

	void SetPosition(float fx, float fy, float fz);
	void SetDirection(float fxDir, float fyDir, float fzDir, float fxUp, float fyUp, float fzUp);
	void Update();

	float GetSoundScale();
	void SetSoundScale(float fScale);
	void SetAmbienceSoundScale(float fScale);
	void SetSoundVolume(float fVolume);
	void SetSoundVolumeRatio(float fRatio);
	void SetMusicVolume(float fVolume);
	void SetMusicVolumeRatio(float fRatio);
	void SetSoundVolumeGrade(int iGrade);
	void SetMusicVolumeGrade(int iGrade);
	void SaveVolume();
	void RestoreVolume();
	float GetSoundVolume();
	float GetMusicVolume();

	void PlaySound2D(const char* c_szFileName);
	ISoundInstance* PlaySound2DLoop(const char* c_szFileName);
	void PlaySound3D(float fx, float fy, float fz, const char* c_szFileName, int iPlayCount = 1);
	void StopSound3D(int iIndex);
	int PlayAmbienceSound3D(float fx, float fy, float fz, const char* c_szFileName, int iPlayCount = 1);
	void PlayCharacterSound3D(float fx, float fy, float fz, const char* c_szFileName, BOOL bCheckFrequency = FALSE);
	void SetSoundVolume3D(int iIndex, float fVolume);
	void StopAllSound3D();

	void PlayMusic(const char* c_szFileName);
	void FadeInMusic(const char* c_szFileName, float fVolumeSpeed = 0.016f);
	void FadeOutMusic(const char* c_szFileName, float fVolumeSpeed = 0.016f);
	void FadeLimitOutMusic(const char* c_szFileName, float fLimitVolume, float fVolumeSpeed = 0.016f);
	void FadeOutAllMusic();
	void FadeAll();

	void UpdateSoundData(DWORD dwcurFrame, const NSound::TSoundDataVector* c_pSoundDataVector);
	void UpdateSoundData(float fx, float fy, float fz, DWORD dwcurFrame, const NSound::TSoundDataVector* c_pSoundDataVector);
	void UpdateSoundInstance(float fx, float fy, float fz, DWORD dwcurFrame, const NSound::TSoundInstanceVector* c_pSoundInstanceVector, BOOL bCheckFrequency = FALSE);
	void UpdateSoundInstance(DWORD dwcurFrame, const NSound::TSoundInstanceVector* c_pSoundInstanceVector);

private:
	float __ConvertGradeVolumeToApplyVolume(int nVolumeGrade);
	float __ConvertRatioVolumeToApplyVolume(float fVolumeRatio);

	BOOL m_bInitialized;
	float m_fSoundScale;
	float m_fAmbienceSoundScale;
	float m_fSoundVolume;
	float m_fMusicVolume;
};
