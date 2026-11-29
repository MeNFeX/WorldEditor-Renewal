#include "StdAfx.h"
#include "Locale_inc.h"
#include "PythonSystem.h"
#include "PythonTextTail.h"
#include "PythonBackground.h"
#include "PythonPlayer.h"
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
#include "PythonApplication.h"
#endif
#include "PythonApplication.h"
#include "../AthVegetation/AthTreeForestDX11.h"
#include "../SphereLib/frustum.h"
#include "../eterBase/ClientPath.h"
#include "../eterBase/ClientDebugFiles.h"
#include "../eterBase/StartupClientLog.h"
#include "../eterlib/GrpBase.h"
#include "../eterlib/ResourceManager.h"
#include "../eterlib/GrpDevice.h"
#include "../eterlib/ShaderManager.h"
#include "../GameLib/MapOutdoor.h"
#ifdef ENABLE_ENTITY_OUTLINE
#include "../GameLib/EntityOutlineRenderer.h"
#endif

#define DEFAULT_VALUE_ALWAYS_SHOW_NAME		true

void CPythonSystem::SetInterfaceHandler(PyObject * poHandler)
{
// NOTE : ï¿½ï¿½ï¿½Û·ï¿½ï¿½ï¿½ Ä«ï¿½ï¿½Æ®ï¿½ï¿½ ï¿½Ù²ï¿½ï¿½ï¿½ ï¿½Ê´Â´ï¿½. ï¿½ï¿½ï¿½Û·ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½Ö¾ï¿½ Pythonï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½Ê±ï¿½ ï¿½ï¿½ï¿½ï¿½.
//        ï¿½ï¿½Å¿ï¿½ __del__ï¿½ï¿½ Destroyï¿½ï¿½ È£ï¿½ï¿½ï¿½ï¿½ Handlerï¿½ï¿½ NULLï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½Ñ´ï¿½. - [levites]
//	if (m_poInterfaceHandler)
//		Py_DECREF(m_poInterfaceHandler);

	m_poInterfaceHandler = poHandler;

//	if (m_poInterfaceHandler)
//		Py_INCREF(m_poInterfaceHandler);
}

void CPythonSystem::DestroyInterfaceHandler()
{
	m_poInterfaceHandler = NULL;
}

void CPythonSystem::SaveWindowStatus(int iIndex, int iVisible, int iMinimized, int ix, int iy, int iHeight)
{
	m_WindowStatus[iIndex].isVisible	= iVisible;
	m_WindowStatus[iIndex].isMinimized	= iMinimized;
	m_WindowStatus[iIndex].ixPosition	= ix;
	m_WindowStatus[iIndex].iyPosition	= iy;
	m_WindowStatus[iIndex].iHeight		= iHeight;
}

void CPythonSystem::GetDisplaySettings()
{
	memset(m_ResolutionList, 0, sizeof(TResolution) * RESOLUTION_MAX_NUM);
	m_ResolutionCount = 0;

	DEVMODE dm;
	ZeroMemory(&dm, sizeof(dm));
	dm.dmSize = sizeof(dm);
	for (DWORD iMode = 0; EnumDisplaySettings(NULL, iMode, &dm); ++iMode)
	{
		if (dm.dmPelsWidth < 800 || dm.dmPelsHeight < 600)
			continue;

		DWORD bpp = dm.dmBitsPerPel;
		if (bpp == 24)
			bpp = 32;
		if (bpp != 16 && bpp != 32)
			continue;

		int check_res = false;
		for (int i = 0; !check_res && i < m_ResolutionCount; ++i)
		{
			if (m_ResolutionList[i].bpp != bpp ||
				m_ResolutionList[i].width != dm.dmPelsWidth ||
				m_ResolutionList[i].height != dm.dmPelsHeight)
				continue;

			int check_fre = false;
			for (int j = 0; j < m_ResolutionList[i].frequency_count; ++j)
			{
				if (m_ResolutionList[i].frequency[j] == dm.dmDisplayFrequency)
				{
					check_fre = true;
					break;
				}
			}

			if (!check_fre)
				if (m_ResolutionList[i].frequency_count < FREQUENCY_MAX_NUM)
					m_ResolutionList[i].frequency[m_ResolutionList[i].frequency_count++] = dm.dmDisplayFrequency;

			check_res = true;
		}

		if (!check_res)
		{
			if (m_ResolutionCount < RESOLUTION_MAX_NUM)
			{
				m_ResolutionList[m_ResolutionCount].width = dm.dmPelsWidth;
				m_ResolutionList[m_ResolutionCount].height = dm.dmPelsHeight;
				m_ResolutionList[m_ResolutionCount].bpp = bpp;
				m_ResolutionList[m_ResolutionCount].frequency[0] = dm.dmDisplayFrequency;
				m_ResolutionList[m_ResolutionCount].frequency_count = 1;
				++m_ResolutionCount;
			}
		}
	}
	return;
}

int	CPythonSystem::GetResolutionCount()
{
	return m_ResolutionCount;
}

int CPythonSystem::GetFrequencyCount(int index)
{
	if (index >= m_ResolutionCount)
		return 0;

    return m_ResolutionList[index].frequency_count;
}

bool CPythonSystem::GetResolution(int index, OUT DWORD *width, OUT DWORD *height, OUT DWORD *bpp)
{
	if (index >= m_ResolutionCount)
		return false;

	*width = m_ResolutionList[index].width;
	*height = m_ResolutionList[index].height;
	*bpp = m_ResolutionList[index].bpp;
	return true;
}

bool CPythonSystem::GetFrequency(int index, int freq_index, OUT DWORD *frequncy)
{
	if (index >= m_ResolutionCount)
		return false;

	if (freq_index >= m_ResolutionList[index].frequency_count)
		return false;

	*frequncy = m_ResolutionList[index].frequency[freq_index];
	return true;
}

int	CPythonSystem::GetResolutionIndex(DWORD width, DWORD height, DWORD bit)
{
	DWORD re_width, re_height, re_bit;
	int i = 0;

	while (GetResolution(i, &re_width, &re_height, &re_bit))
	{
		if (re_width == width)
			if (re_height == height)
				if (re_bit == bit)
					return i;
		i++;
	}

	return 0;
}

int	CPythonSystem::GetFrequencyIndex(int res_index, DWORD frequency)
{
	DWORD re_frequency;
	int i = 0;

	while (GetFrequency(res_index, i, &re_frequency))
	{
		if (re_frequency == frequency)
			return i;

		i++;
	}

	return 0;
}

DWORD CPythonSystem::GetWidth()
{
	return m_Config.width;
}

DWORD CPythonSystem::GetHeight()
{
	return m_Config.height;
}
DWORD CPythonSystem::GetBPP()
{
	return m_Config.bpp;
}
DWORD CPythonSystem::GetFrequency()
{
	return m_Config.frequency;
}

bool CPythonSystem::IsNoSoundCard()
{
	return m_Config.bNoSoundCard;
}

bool CPythonSystem::IsSoftwareCursor()
{
	return m_Config.is_software_cursor;
}

float CPythonSystem::GetMusicVolume()
{
	return m_Config.music_volume;
}

int CPythonSystem::GetSoundVolume()
{
	return m_Config.voice_volume;
}

void CPythonSystem::SetMusicVolume(float fVolume)
{
	m_Config.music_volume = fVolume;
}

void CPythonSystem::SetSoundVolumef(float fVolume)
{
	m_Config.voice_volume = int(5 * fVolume);
}

int CPythonSystem::GetDistance()
{
	return m_Config.iDistance;
}

int CPythonSystem::IsSaveID()
{
	return m_Config.isSaveID;
}

const char * CPythonSystem::GetSaveID()
{
	return m_Config.SaveID;
}

bool CPythonSystem::isViewCulling()
{
	return m_Config.is_object_culling;
}

void CPythonSystem::SetSaveID(int iValue, const char * c_szSaveID)
{
	if (iValue != 1)
		return;

	m_Config.isSaveID = iValue;
	strncpy(m_Config.SaveID, c_szSaveID, sizeof(m_Config.SaveID) - 1);
}

CPythonSystem::TConfig * CPythonSystem::GetConfig()
{
	return &m_Config;
}

void CPythonSystem::SetConfig(TConfig * pNewConfig)
{
	m_Config = *pNewConfig;
}

void CPythonSystem::SetDefaultConfig()
{
	m_Config = {};

	m_Config.width = 1024;
	m_Config.height = 768;
	m_Config.bpp = 32;

	m_Config.bWindowed = false;

#ifdef ENABLE_WINDOW_RESIZE
	m_Config.windowClientWidth = 0;
	m_Config.windowClientHeight = 0;
#endif

	m_Config.frequency = 60;
	m_Config.is_software_cursor = false;
	m_Config.is_object_culling = true;
	m_Config.iDistance = 3;

	m_Config.gamma = 3;
	m_Config.music_volume = 1.0f;
	m_Config.voice_volume = 5;

	m_Config.bDecompressDDS = 0;
	m_Config.bSoftwareTiling = 0;
	m_Config.bViewChat = true;
	m_Config.bViewDropInfo = true;
	m_Config.bAlwaysShowName = DEFAULT_VALUE_ALWAYS_SHOW_NAME;
	m_Config.bShowDamage = true;
	m_Config.bShowSalesText = true;
	m_Config.bShowOutline = true;
#ifdef ENABLE_ENTITY_OUTLINE
	m_Config.bEntityOutline = true;
#endif
	m_Config.bFogEnvironment = true;
	m_Config.fFogDistance = 16384.0f;
	m_Config.bNightEnvironment = false;
	m_Config.bSnowingEnvironment = false;
	m_Config.bSnowTerrainTexture = false;
	m_Config.bShadowLevel = 3;

	m_Config.iFOVLevel = 30.0f;

	m_Config.fScaleDamage = 0.5f;
#ifdef ENABLE_UI_SCALE
	m_Config.fUIScale = 1.0f;
#endif

	m_Config.bInventoryChange = 0;

#ifdef ENABLE_SELECT_DAMAGE_TYPE
	m_Config.iDamageType = 0;
	m_Config.bDamageRenewal = 0;
#endif
#ifdef ENABLE_DAMAGE_TARGET_MODE
	m_Config.bDamageTargetMode = 0;
#endif

#ifdef ENABLE_LOADING_WINDOW_RENEWAL
	m_Config.bAnimatedLoading = false;
#endif

#ifdef ENABLE_HIDE_TOOLTIP_EMOJI
	m_Config.bEmojiStatus = true;
#endif

#ifdef ENABLE_EVENT_MANAGER
	m_Config.bEventIconShow = true;
#endif

#ifdef ENABLE_ANIMATION_SELECT
	m_Config.iAnimation = 5;
#endif

#ifdef WJ_SHOW_MOB_INFO
#ifdef ENABLE_SHOW_MOBAIFLAG
	m_Config.bShowMobAIFlag = true;
#endif
#ifdef ENABLE_SHOW_MOBLEVEL
	m_Config.bShowMobLevel = true;
#endif
#endif

#if defined(ENABLE_IKASHOP_RENEWAL) && defined(EXTEND_IKASHOP_PRO)
	m_Config.shopRangeView = 5000.0f;
#endif

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	m_Config.questLetter = true;
	m_Config.countryFlag = true;
	m_Config.affectIcons = true;
#endif

#ifdef ENABLE_GRAPHIC_ON_OFF
	m_Config.iEffectLevel = 0;
	m_Config.bPetStatus = true;
	m_Config.bMountStatus = true;
	m_Config.bNpcStatus = true;
	m_Config.bShopRender = true;
#endif

#ifdef AETHERUM2_SYSTEM_GRAFIC
	m_Config.bGraphicsEnabled = true;	// default ON (= current full graphics)
#endif

	m_Config.bUseShaderCache = true;

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	m_Config.iMSAALevel = 1;			// default 2x (0=off,1=2x,2=4x,3=8x)
	m_Config.iSMAAEnable = 0;			// default off (shader post-process AA)
	m_Config.iDoFEnable = 0;			// default off (depth of field)
	m_Config.fDoFDensity = 0.45f;		// matches previous fixed maxBlur≈5.5
	m_Config.iGPUSelection = 0;		// dedicated
	m_Config.bVSync = false; // default OFF — match lean DX11 reference feel
	m_Config.iAnisotropicLevel = 2;	// 4x
	m_Config.iTextureFilter = 1;		// trilinear (base filter used when aniso is off)
	m_Config.iTextureQuality = 2;	// high
	m_Config.iRenderPreset = 0;		// custom
#endif

#ifdef ENABLE_DISCORD_STUFF
	m_Config.bMessage = true;
#endif

#ifdef ENABLE_TRACK_WINDOW
	m_Config.bDungeonTrack = false;
	m_Config.bBossTrack = false;
#endif

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	m_Config.fobjectDist = MAP_OBJECT_DIST_DEFAULT;
#endif

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	m_Config.iTargetFps = 60;
#endif

#ifdef ENABLE_DROPINFO_REWORK
	m_Config.bDropInfomation = 0;
	m_Config.bGoldInfomation = true;
#endif

#ifdef STONE_SCALE
	m_Config.fStoneScale = 1.0f;
#endif

#ifdef BOSS_SCALE_SYSTEM
	m_Config.m_fBossScale = 1.0f;
#endif

#ifdef ENABLE_RAINBOW_WEAPON_TRACE
	m_Config.bWeaponTraceRainbow = false;
#endif

#ifdef ENABLE_HIDE_HIGHLIGHT
	m_Config.bShowHighlightEffect = true;	// Default: show highlight on new items
#endif

	// Skybox Selection
	m_Config.iSkyboxIndex = 0;

	// Sky-Modus (0=Standard by default, independent of graphics low/high)
	m_Config.iSkyModus = 0;

	// Wind Settings
	m_Config.fEnvWindStrength = 0.2f;
	m_Config.fTreeWindMultiplier = 1.0f;
	m_Config.bWaterShaderEnable = true;
	m_Config.bGlowLightingReflection = true;
	m_Config.bTerrainNormalMapEnable = true;
	m_Config.fTerrainNormalStrength = 1.0f;
	m_Config.fTreeNormalStrength = 1.0f;
	m_Config.fTerrainLightScale = 1.0f;
	m_Config.fSpecularLightPower = 1.0f;
	m_Config.fShadowOpacity = 0.5f;
	m_Config.fLeafShadowOpacity = 0.15f;
	m_Config.fPuddleReflectOpacity = 0.5f;
	m_Config.fPuddleEnable = 1.0f;
	m_Config.fWaterReflectOpacity = 0.7f;
	m_Config.fWaterReflectEnable = 0.0f; // default OFF — full scene pass is expensive
	m_Config.fWaterWaveIntensity = 1.0f;
	m_Config.fWaterColorContrast = 1.0f;
	m_Config.fWaterColorTint = 0.0f;
	m_Config.fGrassDensity = 0.75f;
	m_Config.fGrassViewDistance = 18000.0f;
	m_Config.fGrassHeight = 0.75f;
	m_Config.fGrassEnable = 1.0f;
	m_Config.bBloomEnabled = false;
	m_Config.fBloomIntensity = 0.35f;
	m_Config.bGodRaysEnabled = false;
	m_Config.fGodRaysIntensity = 0.35f;
	m_Config.bSSAOEnabled = false;
	m_Config.fSSAOIntensity = 0.6f;   // radius/bias come from the CB defaults (view-scale)
#ifdef AET2_BLOOD_EFFECT
	m_Config.iBloodLevel = CPythonBackground::BLOOD_off;
#endif

#ifdef ENABLE_SETTING_COLOR
	// Color Settings defaults
	m_Config.fColorBrightness = 0.0f;
	m_Config.fColorSaturation = 1.0f;
	m_Config.fColorContrast = 1.0f;
	m_Config.fColorHue = 0.0f;
	m_Config.fColorVibrance = 1.0f;
	m_Config.fColorSharpness = 0.0f;
#endif

#ifdef ENABLE_FONT_SELECT
	m_Config.iFontSelected = 0;	// Default to Tahoma
	m_Config.iFontSize = 0;		// Default to 12
	m_Config.iFontStyle = 0;	// Default to Normal
#endif
}

bool CPythonSystem::IsWindowed()
{
	return m_Config.bWindowed;
}

void CPythonSystem::SetWindowed(bool bFlag)
{
	m_Config.bWindowed = bFlag ? true : false;
}

#ifdef ENABLE_WINDOW_RESIZE
void CPythonSystem::SetWindowClientSize(DWORD width, DWORD height)
{
	if (width < 800)
		width = 800;
	if (height < 600)
		height = 600;
	m_Config.windowClientWidth = width;
	m_Config.windowClientHeight = height;
}
#endif

bool CPythonSystem::IsViewChat()
{
	return m_Config.bViewChat;
}

void CPythonSystem::SetViewChatFlag(int iFlag)
{
	m_Config.bViewChat = iFlag == 1 ? true : false;
}

bool CPythonSystem::IsViewDropInfo()
{
	return m_Config.bViewDropInfo;
}

void CPythonSystem::SetViewDropInfo(int iFlag)
{
	m_Config.bViewDropInfo = iFlag == 1;
}

bool CPythonSystem::IsAlwaysShowName()
{
	return m_Config.bAlwaysShowName;
}

void CPythonSystem::SetAlwaysShowNameFlag(int iFlag)
{
	m_Config.bAlwaysShowName = iFlag == 1 ? true : false;
	// Keep TextTail early-out in sync when options toggle AlwaysShowName.
	CPythonTextTail::Instance().SetNamesVisible(m_Config.bAlwaysShowName);
}

bool CPythonSystem::IsShowDamage()
{
	return m_Config.bShowDamage;
}

void CPythonSystem::SetShowDamageFlag(int iFlag)
{
	m_Config.bShowDamage = iFlag == 1 ? true : false;
}

bool CPythonSystem::IsShowSalesText()
{
	return m_Config.bShowSalesText;
}

void CPythonSystem::SetShowSalesTextFlag(int iFlag)
{
	m_Config.bShowSalesText = iFlag == 1 ? true : false;
}

#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
bool CPythonSystem::IsShowMobAIFlag()
{
	return m_Config.bShowMobAIFlag;
}

void CPythonSystem::SetShowMobAIFlagFlag(int iFlag)
{
	m_Config.bShowMobAIFlag = iFlag == 1 ? true : false;
}
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
bool CPythonSystem::IsShowMobLevel()
{
	return m_Config.bShowMobLevel;
}

void CPythonSystem::SetShowMobLevelFlag(int iFlag)
{
	m_Config.bShowMobLevel = iFlag == 1 ? true : false;
}
#endif

bool CPythonSystem::IsAutoTiling()
{
	if (m_Config.bSoftwareTiling == 0)
		return true;

	return false;
}

void CPythonSystem::SetSoftwareTiling(bool isEnable)
{
	if (isEnable)
		m_Config.bSoftwareTiling=1;
	else
		m_Config.bSoftwareTiling=2;
}

bool CPythonSystem::IsSoftwareTiling()
{
	if (m_Config.bSoftwareTiling==1)
		return true;

	return false;
}

bool CPythonSystem::IsUseDefaultIME()
{
	return m_Config.bUseDefaultIME;
}

#ifdef AETHERUM2_SYSTEM_GRAFIC
static void LogGraphicsPresetDebug(const CPythonSystem::TConfig& cfg, const char* szReason);
#endif

bool CPythonSystem::LoadConfig()
{
	FILE* fp = nullptr;
	if (!(fp = fopen(CLIENT_SETTING_PATH("metin2.cfg"), "rt")))
	{
		return false;
	}

	char buf[256];
	char command[256];
	char value[256];

	while (fgets(buf, 256, fp))
	{
		if (sscanf(buf, " %s %s\n", command, value) == EOF)
		{
			break;
		}

		if (!stricmp(command, "WIDTH"))
		{
			m_Config.width = atoi(value);
		}
		else if (!stricmp(command, "HEIGHT"))
		{
			m_Config.height = atoi(value);
		}
		else if (!stricmp(command, "BPP"))
		{
			m_Config.bpp = atoi(value);
		}
		else if (!stricmp(command, "FREQUENCY"))
		{
			m_Config.frequency = atoi(value);
		}
		else if (!stricmp(command, "SOFTWARE_CURSOR"))
		{
			m_Config.is_software_cursor = atoi(value) ? true : false;
		}
		else if (!stricmp(command, "OBJECT_CULLING"))
		{
			m_Config.is_object_culling = atoi(value) ? true : false;
		}
		else if (!stricmp(command, "VISIBILITY"))
		{
			m_Config.iDistance = atoi(value);
		}
		else if (!stricmp(command, "MUSIC_VOLUME"))
		{
			if(strchr(value, '.') == 0)
			{ // Old compatiability
				m_Config.music_volume = pow(10.0f, (-1.0f + (((float) atoi(value)) / 5.0f)));

				if(atoi(value) == 0)
				{
					m_Config.music_volume = 0.0f;
				}
			}
			else
			{
				m_Config.music_volume = atof(value);
			}
		}
		else if (!stricmp(command, "VOICE_VOLUME"))
		{
			m_Config.voice_volume = (char) atoi(value);
		}
		else if (!stricmp(command, "GAMMA"))
		{
			m_Config.gamma = atoi(value);
		}
		else if (!stricmp(command, "IS_SAVE_ID"))
		{
			m_Config.isSaveID = atoi(value);
		}
		else if (!stricmp(command, "SAVE_ID"))
		{
			strncpy(m_Config.SaveID, value, 20);
		}
		else if (!stricmp(command, "PRE_LOADING_DELAY_TIME"))
		{
			g_iLoadingDelayTime = atoi(value);
		}
		else if (!stricmp(command, "WINDOWED"))
		{
			m_Config.bWindowed = atoi(value) == 1 ? true : false;
		}
#ifdef ENABLE_WINDOW_RESIZE
		else if (!stricmp(command, "WINDOW_CLIENT_WIDTH"))
		{
			m_Config.windowClientWidth = (DWORD)atoi(value);
		}
		else if (!stricmp(command, "WINDOW_CLIENT_HEIGHT"))
		{
			m_Config.windowClientHeight = (DWORD)atoi(value);
		}
#endif
		else if (!stricmp(command, "USE_DEFAULT_IME"))
		{
			m_Config.bUseDefaultIME = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "SOFTWARE_TILING"))
		{
			m_Config.bSoftwareTiling = atoi(value);
		}
		else if (!stricmp(command, "DECOMPRESSED_TEXTURE"))
		{
			m_Config.bDecompressDDS = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "NO_SOUND_CARD"))
		{
			m_Config.bNoSoundCard = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "VIEW_CHAT"))
		{
			m_Config.bViewChat = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "VIEW_DROP_INFO"))
		{
			m_Config.bViewDropInfo = atoi(value) == 1;
		}
		else if (!stricmp(command, "ALWAYS_VIEW_NAME"))
		{
			m_Config.bAlwaysShowName = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "SHOW_DAMAGE"))
		{
			m_Config.bShowDamage = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "SHOW_SALESTEXT"))
		{
			m_Config.bShowSalesText = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "FOG_ENVIRONMENT"))
		{
			m_Config.bFogEnvironment = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "FOG_DISTANCE"))
		{
			m_Config.fFogDistance = atof(value);
			if (m_Config.fFogDistance < 0.0f)
				m_Config.fFogDistance = 0.0f;
			if (m_Config.fFogDistance > 25600.0f)
				m_Config.fFogDistance = 25600.0f;
#if !defined(__BL_FOG_FIX__)
			m_Config.fobjectDist = m_Config.fFogDistance;
#endif
		}
#if defined(__BL_FOG_FIX__)
		else if (!stricmp(command, "FOG_MODE_ON"))
		{
			m_Config.bFogEnvironment = atoi(value) == 1 ? true : false;
		}
#endif
		else if (!stricmp(command, "NIGHT_ENVIRONMENT"))
		{
			m_Config.bNightEnvironment = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "SNOWING_ENVIRONMENT"))
		{
			m_Config.bSnowingEnvironment = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "SNOW_TERRAIN_TEXTURE"))
		{
			m_Config.bSnowTerrainTexture = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "SHADOW_LEVEL"))
		{
			m_Config.bShadowLevel = atoi(value);
		}
		else if (!stricmp(command, "SHOW_OUTLINE"))
		{
			m_Config.bShowOutline = atoi(value) == 1 ? true : false;
		}
#ifdef ENABLE_ENTITY_OUTLINE
		else if (!stricmp(command, "ENTITY_OUTLINE"))
		{
			m_Config.bEntityOutline = atoi(value) == 1 ? true : false;
		}
#endif
		else if (!stricmp(command, "perspective"))
		{
			m_Config.iFOVLevel = atof(value);
		}
		else if (!stricmp(command, "DAMAGE_SCALE"))
		{
			m_Config.fScaleDamage = atof(value);
		}
#ifdef ENABLE_UI_SCALE
		else if (!stricmp(command, "UI_SCALE"))
		{
			m_Config.fUIScale = fMINMAX(1.0f, (float)atof(value), 1.5f);
		}
#endif
		else if (!stricmp(command, "INVENTORY_LEVEL"))
		{
			m_Config.bInventoryChange = atoi(value);
		}
#ifdef ENABLE_SELECT_DAMAGE_TYPE
		else if (!stricmp(command, "DAMAGE_TYPE"))
		{
			m_Config.iDamageType = atoi(value);
		}
		else if (!stricmp(command, "DAMAGE_TYPE_RENEWED"))
		{
			m_Config.bDamageRenewal = atoi(value);
		}
#endif
#ifdef ENABLE_DAMAGE_TARGET_MODE
		else if (!stricmp(command, "DAMAGE_TARGET_MODE"))
		{
			m_Config.bDamageTargetMode = atoi(value) > 0 ? 1 : 0;
		}
#endif
#ifdef ENABLE_LOADING_WINDOW_RENEWAL
		else if (!stricmp(command, "ANIMATED_LOADING"))
		{
			m_Config.bAnimatedLoading = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef ENABLE_HIDE_TOOLTIP_EMOJI
		else if (!stricmp(command, "EMOJI_STATUS"))
		{
			m_Config.bEmojiStatus = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef ENABLE_EVENT_MANAGER
		else if (!stricmp(command, "EVENT_ICON_SHOW"))
		{
			m_Config.bEventIconShow = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef ENABLE_ANIMATION_SELECT
		else if (!stricmp(command, "ANIMATION_TYPE"))
		{
			m_Config.iAnimation = atoi(value);
		}
#endif
#ifdef ENABLE_HIDE_HIGHLIGHT
		else if (!stricmp(command, "HIGHLIGHT_NEW_ITEMS"))
		{
			m_Config.bShowHighlightEffect = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef WJ_SHOW_MOB_INFO
#ifdef ENABLE_SHOW_MOBAIFLAG
		else if (!stricmp(command, "SHOW_MOBAIFLAG"))
		{
			m_Config.bShowMobAIFlag = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef ENABLE_SHOW_MOBLEVEL
		else if (!stricmp(command, "SHOW_MOBLEVEL"))
		{
			m_Config.bShowMobLevel = atoi(value) == 1 ? true : false;
		}
#endif
#endif
#if defined(ENABLE_IKASHOP_RENEWAL) && defined(EXTEND_IKASHOP_PRO)
		else if (!stricmp(command, "SHOP_RANGE_VIEW"))
		{
			m_Config.shopRangeView = std::stof(value);
		}
#endif
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		else if (!stricmp(command, "QUEST_LETTER"))
		{
			m_Config.questLetter = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "COUNTRY_FLAG"))
		{
			m_Config.countryFlag = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "AFFECT_ICONS"))
		{
			m_Config.affectIcons = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef ENABLE_GRAPHIC_ON_OFF
		else if (!stricmp(command, "effect_level"))
		{
			m_Config.iEffectLevel = atoi(value);
		}
		else if (!stricmp(command, "pet_status"))
		{
			m_Config.bPetStatus = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "mount_status"))
		{
			m_Config.bMountStatus = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "npc_status"))
		{
			m_Config.bNpcStatus = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "shop_render"))
		{
			m_Config.bShopRender = atoi(value) == 1 ? true : false;
		}
#endif
		else if (!stricmp(command, "SHADER_CACHE"))
		{
			m_Config.bUseShaderCache = atoi(value) == 1 ? true : false;
		}
#ifdef AETHERUM2_SYSTEM_GRAFIC
		else if (!stricmp(command, "graphics_enabled"))
		{
			m_Config.bGraphicsEnabled = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef ENABLE_DISCORD_STUFF
		else if (!stricmp(command, "special_message"))
		{
			m_Config.bMessage = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef ENABLE_TRACK_WINDOW
		else if (!stricmp(command, "DUNGEON_TRACK"))
		{
			m_Config.bDungeonTrack = atoi(value) == 1 ? true : false;
		}
		else if (!stricmp(command, "BOSS_TRACK"))
		{
			m_Config.bBossTrack = atoi(value) == 1 ? true : false;
		}
#endif
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		else if (!stricmp(command, "OBJECT_DIST"))
		{
			float fDist = (float)atof(value);
			if (fDist > MAP_OBJECT_DIST_MAX)
				fDist = MAP_OBJECT_DIST_MAX;
			if (fDist < MAP_OBJECT_DIST_MIN)
				fDist = MAP_OBJECT_DIST_MIN;
			m_Config.fobjectDist = fDist;
		}
#endif
#ifdef STONE_SCALE
		else if (!stricmp(command, "STONE_SCALE"))
		{
			if (strchr(value, '.') == 0)
			{
				m_Config.fStoneScale = pow(10.0f, (-1.0f + (((float)atoi(value)) / 5.0f)));

				if (atoi(value) == 0)
				{
					m_Config.fStoneScale = 0.0f;
				}
			}
			else
			{
				m_Config.fStoneScale = atof(value);
			}
		}
#endif
#ifdef BOSS_SCALE_SYSTEM
		else if (!stricmp(command, "BOSS_SCALE"))
			m_Config.m_fBossScale = atof(value);
#endif
#ifdef ENABLE_RAINBOW_WEAPON_TRACE
		else if (!stricmp(command, "WEAPON_TRACE"))
			m_Config.bWeaponTraceRainbow = atoi(value) == 1;
#endif
		// Skybox Selection
		else if (!stricmp(command, "SKYBOX_INDEX"))
		{
			m_Config.iSkyboxIndex = atoi(value);
		}
		// Sky-Modus (0..7 existing, 8=Starry, 9=Cosmos Rebuilt, 10=Ice Rebuilt)
		else if (!stricmp(command, "SKY_MODUS"))
		{
			m_Config.iSkyModus = atoi(value);
		}
		// Wind Settings
		else if (!stricmp(command, "ENV_WIND_STRENGTH"))
		{
			m_Config.fEnvWindStrength = atof(value);
		}
		else if (!stricmp(command, "TREE_WIND_MULTIPLIER"))
		{
			m_Config.fTreeWindMultiplier = atof(value);
		}
		else if (!stricmp(command, "WATER_SHADER_ENABLE"))
		{
			m_Config.bWaterShaderEnable = (atoi(value) != 0);
		}
		else if (!stricmp(command, "GLOW_LIGHTING_REFLECTION"))
		{
			m_Config.bGlowLightingReflection = (atoi(value) != 0);
		}
		else if (!stricmp(command, "TERRAIN_NORMAL_MAP_ENABLE"))
		{
			m_Config.bTerrainNormalMapEnable = (atoi(value) != 0);
		}
		else if (!strnicmp(command, "SURFACE_TUNE_", 13))
		{
			// F12 "Materiale" / "Copaci - lumina si vant": SURFACE_TUNE_<target>_<channel> <value>
			int t = -1, c = -1;
			if (sscanf(command + 13, "%d_%d", &t, &c) == 2)
				CShaderManager::SetSurfaceTune(t, c, (float)atof(value));
		}
		else if (!stricmp(command, "TREE_NORMAL_MAP_STRENGTH"))
		{
			const float strength = static_cast<float>(atof(value));
			m_Config.fTreeNormalStrength = strength >= 0.0f && strength <= 5.0f ? strength : 1.0f;
		}
		else if (!stricmp(command, "TERRAIN_NORMAL_MAP_STRENGTH"))
		{
			m_Config.fTerrainNormalStrength = (float)atof(value);
		}
		else if (!stricmp(command, "TERRAIN_LIGHT_INTENSITY"))
		{
			m_Config.fTerrainLightScale = (float)atof(value);
		}
		else if (!stricmp(command, "SPECULAR_LIGHT_POWER"))
		{
			m_Config.fSpecularLightPower = (float)atof(value);
		}
		else if (!stricmp(command, "SHADOW_OPACITY"))
		{
			m_Config.fShadowOpacity = (float)atof(value);
		}
		else if (!stricmp(command, "LEAF_SHADOW_OPACITY"))
		{
			m_Config.fLeafShadowOpacity = (float)atof(value);
		}
		else if (!stricmp(command, "PUDDLE_REFLECT_OPACITY"))
		{
			m_Config.fPuddleReflectOpacity = (float)atof(value);
		}
		else if (!stricmp(command, "PUDDLE_ENABLE"))
		{
			m_Config.fPuddleEnable = (float)atof(value);
		}
		else if (!stricmp(command, "WATER_REFLECT_OPACITY"))
		{
			m_Config.fWaterReflectOpacity = (float)atof(value);
		}
		else if (!stricmp(command, "WATER_REFLECT_ENABLE"))
		{
			m_Config.fWaterReflectEnable = (float)atof(value);
		}
		else if (!stricmp(command, "WATER_WAVE_INTENSITY"))
		{
			m_Config.fWaterWaveIntensity = (float)atof(value);
		}
		else if (!stricmp(command, "WATER_COLOR_CONTRAST"))
		{
			m_Config.fWaterColorContrast = (float)atof(value);
		}
		else if (!stricmp(command, "WATER_COLOR_TINT"))
		{
			m_Config.fWaterColorTint = (float)atof(value);
		}
		else if (!stricmp(command, "GRASS_DENSITY"))
		{
			m_Config.fGrassDensity = (float)atof(value);
		}
		else if (!stricmp(command, "GRASS_VIEW_DISTANCE"))
		{
			m_Config.fGrassViewDistance = (float)atof(value);
		}
		else if (!stricmp(command, "GRASS_HEIGHT"))
		{
			m_Config.fGrassHeight = (float)atof(value);
		}
		else if (!stricmp(command, "GRASS_ENABLE"))
		{
			m_Config.fGrassEnable = (float)atof(value);
		}
		else if (!stricmp(command, "BLOOM_ENABLED"))
		{
			m_Config.bBloomEnabled = atoi(value) != 0;
		}
		else if (!stricmp(command, "BLOOM_INTENSITY"))
		{
			m_Config.fBloomIntensity = (float)atof(value);
		}
		else if (!stricmp(command, "GODRAYS_ENABLED"))
		{
			m_Config.bGodRaysEnabled = atoi(value) != 0;
		}
		else if (!stricmp(command, "GODRAYS_INTENSITY"))
		{
			m_Config.fGodRaysIntensity = (float)atof(value);
		}
		else if (!stricmp(command, "SSAO_ENABLED"))
		{
			m_Config.bSSAOEnabled = atoi(value) != 0;
		}
		else if (!stricmp(command, "SSAO_INTENSITY"))
		{
			m_Config.fSSAOIntensity = (float)atof(value);
		}
#ifdef AET2_BLOOD_EFFECT
		else if (!stricmp(command, "BLOOD"))
			m_Config.iBloodLevel = atoi(value);
#endif
#ifdef ENABLE_SETTING_COLOR
		// Color Settings
		else if (!stricmp(command, "COLOR_BRIGHTNESS"))
		{
			m_Config.fColorBrightness = atof(value);
		}
		else if (!stricmp(command, "COLOR_SATURATION"))
		{
			m_Config.fColorSaturation = atof(value);
		}
		else if (!stricmp(command, "COLOR_CONTRAST"))
		{
			m_Config.fColorContrast = atof(value);
		}
		else if (!stricmp(command, "COLOR_HUE"))
		{
			m_Config.fColorHue = atof(value);
		}
		else if (!stricmp(command, "COLOR_VIBRANCE"))
		{
			m_Config.fColorVibrance = atof(value);
		}
		else if (!stricmp(command, "COLOR_SHARPNESS"))
		{
			m_Config.fColorSharpness = atof(value);
		}
#endif
#ifdef ENABLE_FONT_SELECT
		// Font Selection
		else if (!stricmp(command, "FONT_SELECT"))
		{
			m_Config.iFontSelected = atoi(value);
			if (m_Config.iFontSelected > 3)
				m_Config.iFontSelected = 0;
		}
		else if (!stricmp(command, "FONT_SIZE"))
		{
			m_Config.iFontSize = atoi(value);
			if (m_Config.iFontSize > 3)
				m_Config.iFontSize = 0;
		}
		else if (!stricmp(command, "FONT_STYLE"))
		{
			m_Config.iFontStyle = atoi(value);
			if (m_Config.iFontStyle > 2)
				m_Config.iFontStyle = 0;
		}
#endif
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		else if (!stricmp(command, "TARGET_FPS"))
		{
			m_Config.iTargetFps = atoi(value);
			if (m_Config.iTargetFps == 30)
				m_Config.iTargetFps = 60;
		}
#endif
#ifdef ENABLE_DROPINFO_REWORK
		else if (!stricmp(command, "DROP_INFO"))
			m_Config.bDropInfomation = atoi(value);
		else if (!stricmp(command, "GOLD_INFO"))
			m_Config.bGoldInfomation = atoi(value) == 1;
#endif
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		else if (!stricmp(command, "MSAA_LEVEL"))
			m_Config.iMSAALevel = (BYTE)atoi(value);
		else if (!stricmp(command, "SMAA_ENABLE"))
			m_Config.iSMAAEnable = (BYTE)atoi(value);
		else if (!stricmp(command, "DOF_ENABLE"))
			m_Config.iDoFEnable = (BYTE)atoi(value);
		else if (!stricmp(command, "DOF_DENSITY"))
		{
			m_Config.fDoFDensity = (float)atof(value);
			if (m_Config.fDoFDensity < 0.0f) m_Config.fDoFDensity = 0.0f;
			if (m_Config.fDoFDensity > 1.0f) m_Config.fDoFDensity = 1.0f;
		}
		else if (!stricmp(command, "GPU_SELECTION"))
			m_Config.iGPUSelection = (BYTE)atoi(value);
		else if (!stricmp(command, "VSYNC"))
			m_Config.bVSync = atoi(value) != 0;
		else if (!stricmp(command, "ANISOTROPIC_LEVEL"))
			m_Config.iAnisotropicLevel = (BYTE)atoi(value);
		else if (!stricmp(command, "TEXTURE_FILTER"))
			m_Config.iTextureFilter = (BYTE)atoi(value);
		else if (!stricmp(command, "TEXTURE_QUALITY"))
			m_Config.iTextureQuality = (BYTE)atoi(value);
		else if (!stricmp(command, "RENDER_PRESET"))
		{
			// 0=Custom, 1=Low, 2=High. Never remap 2→0 — that turned every saved High
			// into Custom on next boot (High features stayed in cfg, UI felt "same").
			BYTE p = (BYTE)atoi(value);
			if (p > 2)
				p = 2; // old Ultra(4)/High(3) → High
			m_Config.iRenderPreset = p;
		}
#endif
	}

	if (m_Config.bWindowed)
	{
		// SM_CX/CYFULLSCREEN exclude taskbar-ul (ex: 1080 -> 1009).
		// Folosim dimensiunea reala a ecranului ca sa pastrezi rezolutia din config (ex: 1920x1080).
		unsigned screen_width = GetSystemMetrics(SM_CXSCREEN);
		unsigned screen_height = GetSystemMetrics(SM_CYSCREEN);

		if (m_Config.width > screen_width)
			m_Config.width = screen_width;

		if (m_Config.height > screen_height)
			m_Config.height = screen_height;
	}

	m_OldConfig = m_Config;

	fclose(fp);

//	Tracef("LoadConfig: Resolution: %dx%d %dBPP %dHZ Software Cursor: %d, Music/Voice Volume: %d/%d Gamma: %d\n",
//		m_Config.width,
//		m_Config.height,
//		m_Config.bpp,
//		m_Config.frequency,
//		m_Config.is_software_cursor,
//		m_Config.music_volume,
//		m_Config.voice_volume,
//		m_Config.gamma);

	ApplyRuntimeGraphicsSettings();
#ifdef AETHERUM2_SYSTEM_GRAFIC
	LogGraphicsPresetDebug(m_Config, "LoadConfig");
#endif

	return true;
}

#ifdef AETHERUM2_SYSTEM_GRAFIC
void CPythonSystem::SetGraphicsEnabled(bool bEnable)
{
	m_Config.bGraphicsEnabled = bEnable;
	ApplyGraphicsEnabled();
}

static void LogGraphicsPresetDebug(const CPythonSystem::TConfig& cfg, const char* szReason)
{
#if !AMERIA_DEBUG_FILES()
	(void)cfg;
	(void)szReason;
	return;
#else
	const char* presetName = "Custom";
	switch (cfg.iRenderPreset)
	{
	case 1: presetName = "LOW"; break;
	case 2: presetName = "HIGH"; break;
	default: break;
	}

	float fQuality = 1.0f;
	if (!cfg.bGraphicsEnabled)
		fQuality = 0.0f;
	else if (cfg.iRenderPreset == 1)
		fQuality = 1.0f; // Low: classic lighting/shadows (not 0 â€” terrain_ps needs it)
	else if (cfg.iRenderPreset == 2)
		fQuality = 2.0f;
	else
		fQuality = (Frustum::Instance().graphicsLevel >= 2) ? 2.0f : 1.0f;

	char absDir[MAX_PATH];
	char absPath[MAX_PATH];
	_snprintf(absDir, sizeof(absDir), "%s\\%s", ClientPath_GetClientRoot(), CLIENT_LOGS_DIR);
	absDir[MAX_PATH - 1] = '\0';
	ClientPath_EnsureDir(absDir);
	_snprintf(absPath, sizeof(absPath), "%s\\gfx_preset_debug.txt", absDir);
	absPath[MAX_PATH - 1] = '\0';
	FILE* fp = fopen(absPath, "at");
	if (!fp)
	{
		ClientPath_EnsureDir(CLIENT_LOGS_DIR);
		fp = fopen(CLIENT_LOG_PATH("gfx_preset_debug.txt"), "at");
	}
	if (fp)
	{
		SYSTEMTIME st;
		GetLocalTime(&st);
		fprintf(fp,
			"[%02d:%02d:%02d] %s | preset=%s(%d) gfxON=%d graphicsLevel=%d waterLvl=%d "
			"shadowType=%d treeShadow=%d shadowRender=%d terrainDepth=%d shadowRange=%.1f "
			"shadowLevel=%d shadowOpacity=%.2f terrainQ=%.0f normals=%d nStr=%.2f lightScale=%.2f "
			"water=%d waterReflect=%.0f puddle=%.0f grass=%.0f bloom=%d ssao=%d godrays=%d "
			"msaa=%d aniso=%d texQ=%d specular=%.2f\n",
			st.wHour, st.wMinute, st.wSecond, szReason,
			presetName, (int)cfg.iRenderPreset,
			cfg.bGraphicsEnabled ? 1 : 0,
			Frustum::Instance().graphicsLevel,
			Frustum::Instance().graphicsWaterLevel,
			Frustum::Instance().shadowType,
			Frustum::Instance().treeShadow,
			Frustum::Instance().shadowRender,
			Frustum::Instance().terrainDepthLevel,
			Frustum::Instance().increaseShadowRangeFrustum,
			(int)cfg.bShadowLevel,
			cfg.fShadowOpacity,
			fQuality,
			cfg.bTerrainNormalMapEnable ? 1 : 0,
			cfg.fTerrainNormalStrength,
			cfg.fTerrainLightScale,
			cfg.bWaterShaderEnable ? 1 : 0,
			cfg.fWaterReflectEnable,
			cfg.fPuddleEnable,
			cfg.fGrassEnable,
			cfg.bBloomEnabled ? 1 : 0,
			cfg.bSSAOEnabled ? 1 : 0,
			cfg.bGodRaysEnabled ? 1 : 0,
			(int)cfg.iMSAALevel,
			(int)cfg.iAnisotropicLevel,
			(int)cfg.iTextureQuality,
			cfg.fSpecularLightPower);
		fclose(fp);
	}

	TraceError(
		"[GFX] %s preset=%s gfxON=%d lvl=%d waterLvl=%d shadowType=%d tree=%d shadowRender=%d "
		"depth=%d range=%.1f terrainQ=%.0f normals=%d water=%d msaa=%d aniso=%d",
		szReason, presetName,
		cfg.bGraphicsEnabled ? 1 : 0,
		Frustum::Instance().graphicsLevel,
		Frustum::Instance().graphicsWaterLevel,
		Frustum::Instance().shadowType,
		Frustum::Instance().treeShadow,
		Frustum::Instance().shadowRender,
		Frustum::Instance().terrainDepthLevel,
		Frustum::Instance().increaseShadowRangeFrustum,
		fQuality,
		cfg.bTerrainNormalMapEnable ? 1 : 0,
		cfg.bWaterShaderEnable ? 1 : 0,
		(int)cfg.iMSAALevel,
		(int)cfg.iAnisotropicLevel);
#endif
}
#endif

void CPythonSystem::ApplyGraphicsEnabled()
{
	// LOW  = classic Metin2 (no dynamic light / cascade / modern water)
	// HIGH = everything max (SSAO stays off by config)
	// CUSTOM = derive Frustum from individual GameOption values
	const BYTE preset = m_Config.iRenderPreset;
#ifdef AETHERUM2_SYSTEM_GRAFIC
	m_Config.bGraphicsEnabled = true;
#endif

	Frustum& F = Frustum::Instance();
	if (preset == 1)
	{
		// LOW â€” cookie shadows (characters only). Tree/prop cookies were a major
		// every-frame GPU cost while Task Manager stayed ~100% even on Low.
		F.dynamicLight = 0;
		F.shadowType = 1;
		F.treeShadow = 3; // chars + props + trees: weak cookie, tree/prop bake cached (re-bake ~every 18 m)
		F.graphicsLevel = 0;
		F.graphicsWaterLevel = 0;
		F.shadowRender = 1;
		F.terrainDepthLevel = 0;
		F.increaseShadowRangeFrustum = 1.25f; // was 2.0 â€” smaller cookie = cheaper shadows
		F.treeLeafShadow = 1; // canopy in the (cached) tree cookie
		// Low = light shadows (budget look): 0.35..0.60.
		F.shadowOpacity = m_Config.fShadowOpacity;
		if (F.shadowOpacity < 0.35f)
			F.shadowOpacity = 0.35f;
		if (F.shadowOpacity > 0.60f)
			F.shadowOpacity = 0.60f;
		F.renderGrass = 0; // Low = classic Metin2, no GPU grass
		F.fGrassDensity = 0.0f;
		F.fGrassViewRadius = 0.0f;
		F.fWaterShaderEnable = 0.0f;
		F.fWaterReflectEnable = 0.0f;
		F.fWaterReflectOpacity = 0.0f;
		F.fWaterWaveIntensity = 0.0f;
		F.fPuddleEnable = 0.0f;
		F.fTerrainNormalMapEnable = 0.0f;
		F.fGlowLightingEnable = 0.0f;
		F.fLightSpecularPower = 0.0f; // Low: no terrain specular sheen
		// Character/item sphere specular â€” keep normal
		if (F.characterSpecularLightPower < 0.01f)
			F.characterSpecularLightPower = 1.0f;
		F.windLevel = 0.0f;
		m_Config.fEnvWindStrength = 0.0f;
		m_Config.fTreeWindMultiplier = 0.0f;
		m_Config.bWaterShaderEnable = false;
		m_Config.bGlowLightingReflection = false;
		m_Config.bBloomEnabled = false;
		m_Config.bGodRaysEnabled = false;
		m_Config.bSSAOEnabled = false;
		m_Config.iSMAAEnable = 0;
		m_Config.iDoFEnable = 0;
		m_Config.fColorBrightness = 0.0f;
		m_Config.fColorContrast = 1.0f;
		m_Config.fColorSaturation = 1.0f;
		m_Config.fColorHue = 0.0f;
		m_Config.fColorVibrance = 1.0f;
		m_Config.fColorSharpness = 0.0f;
#ifdef ENABLE_ENTITY_OUTLINE
		m_Config.bEntityOutline = false;
#endif
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		// Keep Low sight/object range full — short cull pops trees across water while walking.
		m_Config.fobjectDist = MAP_OBJECT_DIST_DEFAULT;
		SetObjectDistance(m_Config.fobjectDist);
#endif
		if (SHADERMANAGER.IsInitialized())
			SHADERMANAGER.SetGlobalSpecularLightPower(0.0f);
		ApplyWindStrength();
	}
	else if (preset == 2)
	{

		// HIGH / Ultra â€” max quality (no Low wind=0 leftover)

		// HIGH â€” max (restore anything Low may have zeroed in config/Frustum)

		F.dynamicLight = 3;
		F.shadowType = 2;
		F.treeShadow = 3; // chars+props+trees (trees cast on C0 only — see shadow pass)
		F.graphicsLevel = 2;
		F.graphicsWaterLevel = 2;
		F.shadowRender = 2;
		F.terrainDepthLevel = 1;
		F.increaseShadowRangeFrustum = 1.20f;
		F.treeLeafShadow = 2; // full canopy in SM (must match EnsureGraphicsFrustumSynced)
		// High must always look rich vs Low â€” force visual features (VDV-like).
		m_Config.bWaterShaderEnable = true;
		m_Config.bGlowLightingReflection = true;
		m_Config.bTerrainNormalMapEnable = true;
		if (m_Config.fTerrainNormalStrength < 0.5f)
			m_Config.fTerrainNormalStrength = 1.15f;
		if (m_Config.fWaterWaveIntensity < 0.1f)
			m_Config.fWaterWaveIntensity = 1.25f;
		if (m_Config.fWaterReflectEnable < 0.5f)
			m_Config.fWaterReflectEnable = 1.0f;
		if (m_Config.fWaterReflectOpacity < 0.1f)
			m_Config.fWaterReflectOpacity = 0.92f;
		m_Config.fShadowOpacity = 0.62f; // always readable CSM on High
		F.shadowOpacity = m_Config.fShadowOpacity;
		// High = dense knee-tall carpet (reference clump look).
		m_Config.fGrassEnable = 1.0f;
#if !(defined(ATH64_GRASS_STREAM) && ATH64_GRASS_STREAM)
		// (v126: off with the streamed carpet - the High preset snapped the
		// user's Densitate / Inaltime / Distanta sliders back on every apply.)
		if (m_Config.fGrassDensity < 0.75f)
			m_Config.fGrassDensity = 0.92f;
		if (m_Config.fGrassHeight < 0.85f)
			m_Config.fGrassHeight = 1.0f;
#endif
		// Wide visual field (reference road shot) — do not clamp Distansa back to 8.5k.
#if !(defined(ATH64_GRASS_STREAM) && ATH64_GRASS_STREAM)
		if (m_Config.fGrassViewDistance < 12000.0f)
			m_Config.fGrassViewDistance = 18000.0f;
#endif
		if (m_Config.fGrassViewDistance > 25600.0f)
			m_Config.fGrassViewDistance = 25600.0f;
		m_Config.bBloomEnabled = true;
		m_Config.bGodRaysEnabled = true;
		if (m_Config.fGodRaysIntensity < 0.05f)
			m_Config.fGodRaysIntensity = 0.28f;
		F.renderGrass = 1;
		F.fGrassDensity = m_Config.fGrassDensity;
		F.fGrassViewRadius = m_Config.fGrassViewDistance;
		F.fGrassHeightScale = m_Config.fGrassHeight;
		F.fGrassHeightSink = 6.0f;
		// Low preset zeroes wind in cfg — restore a usable default only when BOTH
		// were wiped. Never force treeMult alone (UI "0=nemiscat" must stick).
		if (m_Config.fEnvWindStrength < 0.01f && m_Config.fTreeWindMultiplier < 0.01f)
		{
			m_Config.fEnvWindStrength = 0.2f;
			m_Config.fTreeWindMultiplier = 1.0f;
		}
		else if (m_Config.fEnvWindStrength < 0.0f)
			m_Config.fEnvWindStrength = 0.2f;

		// windLevel is a separate scale (weather); do NOT multiply strength into it again
		F.windLevel = 1.0f;
		if (m_Config.fSpecularLightPower < 0.01f)
			m_Config.fSpecularLightPower = 1.55f;
		F.fLightSpecularPower = m_Config.fSpecularLightPower;
		if (SHADERMANAGER.IsInitialized())
			SHADERMANAGER.SetGlobalSpecularLightPower(m_Config.fSpecularLightPower);

		ApplyWindStrength();
	}
	else
	{
		// CUSTOM â€” follow toggles/sliders
		const bool bModernWater = m_Config.bWaterShaderEnable;
		// UI High (SHADOW_ALL=3) and above: depth cascades, same idea as the clean DX11 client.
		// Low/Medium stay on the classic cookie.
		const bool bCascade = (m_Config.bShadowLevel >= 3);
		const bool bModern = bModernWater || bCascade || m_Config.bBloomEnabled || m_Config.bGodRaysEnabled;
		F.dynamicLight = bModern ? 3 : 0;
		F.shadowType = bCascade ? 2 : 1;
		F.treeShadow = bCascade ? 3 : 1;
		F.graphicsLevel = bModern ? 2 : 0;
		F.graphicsWaterLevel = bModernWater ? 2 : 0;
		F.shadowRender = (m_Config.bShadowLevel >= 1) ? (bCascade ? 2 : 1) : 0;
		F.terrainDepthLevel = bCascade ? 1 : 0;
		F.increaseShadowRangeFrustum = bCascade ? 1.20f : 1.25f;
		F.treeLeafShadow = bCascade ? 2 : 0;
		F.shadowOpacity = m_Config.fShadowOpacity;
		F.renderGrass = (m_Config.fGrassEnable > 0.5f) ? 1 : 0;
		// Custom: Low may have zeroed BOTH wind knobs — restore pair only then.
		if (bModern || bCascade)
		{
			if (m_Config.fEnvWindStrength < 0.01f && m_Config.fTreeWindMultiplier < 0.01f)
			{
				m_Config.fEnvWindStrength = 0.2f;
				m_Config.fTreeWindMultiplier = 1.0f;
			}
			if (F.windLevel < 0.01f)
				F.windLevel = 1.0f;
			ApplyWindStrength();
		}
	}

	if (preset != 1)
	{
		F.fWaterShaderEnable = m_Config.bWaterShaderEnable ? 1.0f : 0.0f;
		F.fGlowLightingEnable = m_Config.bGlowLightingReflection ? 1.0f : 0.0f;
		F.fWaterReflectEnable = m_Config.fWaterReflectEnable;
		F.fWaterWaveIntensity = m_Config.fWaterWaveIntensity;
		F.fWaterColorContrast = m_Config.fWaterColorContrast;
		F.fWaterColorTint = m_Config.fWaterColorTint;
		F.fWaterReflectOpacity = m_Config.fWaterReflectOpacity;
		if (F.fWaterReflectEnable < 0.5f)
			F.fWaterReflectOpacity = 0.0f;
		if (F.fWaterShaderEnable < 0.5f)
		{
			F.fWaterWaveIntensity = 0.0f;
			F.fWaterReflectEnable = 0.0f;
			F.fWaterReflectOpacity = 0.0f;
		}
		if (preset == 2)
		{
			// High: puddles ON (depression basins + reflection). Was forced 0 →
			// UpdatePuddleReflection dried every frame → "bălțile nu se creeaza".
			if (m_Config.fPuddleEnable < 0.5f)
				m_Config.fPuddleEnable = 1.0f;
			if (m_Config.fPuddleReflectOpacity < 0.50f)
				m_Config.fPuddleReflectOpacity = 0.90f;
			F.fPuddleEnable = m_Config.fPuddleEnable;
			F.fPuddleReflectOpacity = m_Config.fPuddleReflectOpacity;
			// Always on for High (do not inherit Low-disabled toggles).
			F.fTerrainNormalMapEnable = 1.0f;
			F.fWaterShaderEnable = 1.0f;
			F.fGlowLightingEnable = 1.0f;
			F.fWaterReflectEnable = m_Config.fWaterReflectEnable;
			F.fWaterWaveIntensity = m_Config.fWaterWaveIntensity;
			F.fWaterReflectOpacity = m_Config.fWaterReflectOpacity;
		}
		else
		{
			F.fPuddleEnable = m_Config.fPuddleEnable;
			F.fPuddleReflectOpacity = m_Config.fPuddleReflectOpacity;
		}
		if (preset != 2)
			F.fTerrainNormalMapEnable = m_Config.bTerrainNormalMapEnable ? 1.0f : 0.0f;
		F.fTerrainNormalStrength = m_Config.fTerrainNormalStrength;
		// Custom also needs wind/specular restored if cfg was saved from Low
		if (preset == 0)
		{
			if (m_Config.fEnvWindStrength < 0.01f && m_Config.fTreeWindMultiplier < 0.01f)
			{
				m_Config.fEnvWindStrength = 0.2f;
				m_Config.fTreeWindMultiplier = 1.0f;
			}
			F.windLevel = 1.0f;
			F.fLightSpecularPower = m_Config.fSpecularLightPower;
			ApplyWindStrength();
		}
	}

#ifdef AETHERUM2_SYSTEM_GRAFIC
	LogGraphicsPresetDebug(m_Config, "ApplyGraphicsEnabled");
#endif

	// File-scope so SetRenderPreset can force a rebuild (Low↔High must realloc SM).
	static int s_lastShadowType = -1;
	static int s_lastTreeShadow = -1;
	static int s_lastShadowRender = -1;
	static int s_lastTreeLeaf = -1;
	static BYTE s_lastAppliedPreset = 255;
	const bool bPresetChanged = (s_lastAppliedPreset != preset);
	s_lastAppliedPreset = preset;
	if (bPresetChanged)
	{
		s_lastShadowType = -1;
		s_lastTreeShadow = -1;
		s_lastShadowRender = -1;
		s_lastTreeLeaf = -1;
	}
	bool bShadowDirty =
		(s_lastShadowType != F.shadowType || s_lastTreeShadow != F.treeShadow || s_lastShadowRender != F.shadowRender);
	// Heal sticky High with no cascade SRVs (Create-before-Refresh left opacity=0 forever
	// while s_last* matched â†’ never rebuilt).
	if (!bShadowDirty && F.shadowType >= 2 && CPythonBackground::Instance().IsMapReady())
	{
		CMapOutdoor& rkMap = CPythonBackground::Instance().GetMapOutdoorRef();
		if (!rkMap.HasCascadeShadowSrv0())
			bShadowDirty = true;
	}
	if (!bShadowDirty && F.shadowType < 2 && CPythonBackground::Instance().IsMapReady())
	{
		CMapOutdoor& rkMap = CPythonBackground::Instance().GetMapOutdoorRef();
		if (!rkMap.HasClassicCookieShadow())
			bShadowDirty = true;
	}
	if (bShadowDirty)
	{
		s_lastShadowType = F.shadowType;
		s_lastTreeShadow = F.treeShadow;
		s_lastShadowRender = F.shadowRender;
		// Size first (Highâ†’2048), then allocate â€” Create used to run on Low's 1024
		// and skip cascades while shadowType was already 2 â†’ opacity kill, no shadows.
		CPythonBackground::Instance().RefreshShadowLevel();
		CPythonBackground::Instance().CreateCharacterShadowTexture();
	}
	if (s_lastTreeLeaf != F.treeLeafShadow)
	{
		s_lastTreeLeaf = F.treeLeafShadow;
		if (CPythonBackground::Instance().IsMapReady())
			CPythonBackground::Instance().GetMapOutdoorRef().InvalidateTreeCookie();
	}
}

#ifdef AETHERUM2_SYSTEM_GRAFIC
void CPythonSystem::EnsureGraphicsFrustumSynced()
{
	const BYTE preset = m_Config.iRenderPreset;
	Frustum& F = Frustum::Instance();
	// Defaults match ApplyGraphicsEnabled() LOW (preset==1)
	int expectGl = 0;
	int expectShadowType = 1;
	int expectTree = 3; // LOW: chars + cached prop/tree cookie
	int expectWater = 0;
	int expectShadowRender = 1;
	float expectRange = 1.25f; // match Low ApplyGraphicsEnabled
	int expectLeaf = 1; // LOW: canopy in cached tree cookie (match ApplyGraphicsEnabled)
	int expectDynLight = 0;

	if (preset == 2)
	{
		expectGl = 2;
		expectShadowType = 2;
		expectTree = 3; // High: restore tree CSM shadows
		expectWater = 2;
		expectShadowRender = 2;
		expectRange = 1.20f;
		expectLeaf = 2;
		expectDynLight = 3;
	}
	else if (preset == 0)
	{
		// Custom drifts freely with sliders â€” only re-apply if clearly broken
		if (F.dynamicLight != 0 && F.dynamicLight != 3)
			ApplyGraphicsEnabled();
		// Relogin left renderGrass=0 while Iarba GPU stayed ON in cfg/UI.
		const int expectCustomGrass = (m_Config.fGrassEnable >= 0.5f) ? 1 : 0;
		if (F.renderGrass != expectCustomGrass)
		{
			ApplyGraphicsEnabled();
			ApplyGrassSettings();
		}
		return;
	}
	// else preset == 1 Low â€” expects above defaults

	const int expectGrass = (preset == 2) ? 1 : 0;
	// Do NOT treat empty carpet as Frustum drift — ApplyGrassSettings→Refresh every
	// Update while soft-fill has not yet marked buildActive races the first plant
	// frames after relogin. SyncGrassForCurrentMap / RenderGrass own bootstrap.
	if (F.graphicsLevel != expectGl
		|| F.shadowType != expectShadowType
		|| F.treeShadow != expectTree
		|| F.graphicsWaterLevel != expectWater
		|| F.shadowRender != expectShadowRender
		|| F.treeLeafShadow != expectLeaf
		|| F.dynamicLight != expectDynLight
		|| F.renderGrass != expectGrass
		|| fabsf(F.increaseShadowRangeFrustum - expectRange) > 0.05f)
	{
		ApplyGraphicsEnabled();
		ApplyGrassSettings();
	}
}
#endif

bool CPythonSystem::SaveConfig()
{
	FILE* fp = nullptr;

	ClientPath_EnsureDir(CLIENT_SETTING_DIR);
	if (!(fp = fopen(CLIENT_SETTING_PATH("metin2.cfg"), "wt")))
	{
		return false;
	}

	fprintf(fp, "WIDTH\t\t\t\t\t%d\n"
				"HEIGHT\t\t\t\t\t%d\n"
				"BPP\t\t\t\t\t%d\n"
				"FREQUENCY\t\t\t\t\t%d\n"
				"SOFTWARE_CURSOR\t\t\t\t\t%d\n"
				"OBJECT_CULLING\t\t\t\t\t%d\n"
				"VISIBILITY\t\t\t\t\t%d\n"
				"MUSIC_VOLUME\t\t\t\t\t%.3f\n"
				"VOICE_VOLUME\t\t\t\t\t%d\n"
				"GAMMA\t\t\t\t\t%d\n"
				"IS_SAVE_ID\t\t\t\t\t%d\n"
				"SAVE_ID\t\t\t\t\t%s\n"
				"PRE_LOADING_DELAY_TIME\t\t\t\t\t%d\n"
				"DECOMPRESSED_TEXTURE\t\t\t\t\t%d\n",
				m_Config.width,
				m_Config.height,
				m_Config.bpp,
				m_Config.frequency,
				m_Config.is_software_cursor,
				m_Config.is_object_culling,
				m_Config.iDistance,
				m_Config.music_volume,
				m_Config.voice_volume,
				m_Config.gamma,
				m_Config.isSaveID,
				m_Config.SaveID,
				g_iLoadingDelayTime,
				m_Config.bDecompressDDS);

	if (m_Config.bWindowed == 1)
	{
		fprintf(fp, "WINDOWED\t\t\t\t\t%d\n", m_Config.bWindowed);
	}

#ifdef ENABLE_WINDOW_RESIZE
	if (m_Config.windowClientWidth >= 800 && m_Config.windowClientHeight >= 600)
	{
		fprintf(fp, "WINDOW_CLIENT_WIDTH\t\t\t\t\t%d\n", m_Config.windowClientWidth);
		fprintf(fp, "WINDOW_CLIENT_HEIGHT\t\t\t\t\t%d\n", m_Config.windowClientHeight);
	}
#endif

	if (m_Config.bViewChat == 0)
	{
		fprintf(fp, "VIEW_CHAT\t\t\t\t\t%d\n", m_Config.bViewChat);
	}

	if (m_Config.bViewDropInfo == 0)
	{
		fprintf(fp, "VIEW_DROP_INFO\t\t\t\t\t%d\n", m_Config.bViewDropInfo);
	}

	if (m_Config.bAlwaysShowName != DEFAULT_VALUE_ALWAYS_SHOW_NAME)
	{
		fprintf(fp, "ALWAYS_VIEW_NAME\t\t\t\t\t%d\n", m_Config.bAlwaysShowName);
	}

	if (m_Config.bShowDamage == 0)
	{
		fprintf(fp, "SHOW_DAMAGE\t\t\t\t\t%d\n", m_Config.bShowDamage);
	}

	if (m_Config.bShowSalesText == 0)
	{
		fprintf(fp, "SHOW_SALESTEXT\t\t\t\t\t%d\n", m_Config.bShowSalesText);
	}

	if (!m_Config.bFogEnvironment)
	{
		fprintf(fp, "FOG_ENVIRONMENT\t\t\t\t\t%d\n", m_Config.bFogEnvironment);
	}

	fprintf(fp, "FOG_DISTANCE\t\t\t\t\t%f\n", m_Config.fFogDistance);

	if (m_Config.bNightEnvironment)
	{
		fprintf(fp, "NIGHT_ENVIRONMENT\t\t\t\t\t%d\n", m_Config.bNightEnvironment);
	}

	if (m_Config.bSnowingEnvironment)
	{
		fprintf(fp, "SNOWING_ENVIRONMENT\t\t\t\t\t%d\n", m_Config.bSnowingEnvironment);
	}

	if (m_Config.bSnowTerrainTexture)
	{
		fprintf(fp, "SNOW_TERRAIN_TEXTURE\t\t\t\t\t%d\n", m_Config.bSnowTerrainTexture);
	}

	fprintf(fp, "SHADOW_LEVEL\t\t\t\t\t%d\n", m_Config.bShadowLevel);

	fprintf(fp, "SHOW_OUTLINE\t\t\t\t\t%d\n", m_Config.bShowOutline);
#ifdef ENABLE_ENTITY_OUTLINE
	fprintf(fp, "ENTITY_OUTLINE\t\t\t\t\t%d\n", m_Config.bEntityOutline);
#endif
	fprintf(fp, "USE_DEFAULT_IME\t\t\t\t\t%d\n", m_Config.bUseDefaultIME);
	fprintf(fp, "SOFTWARE_TILING\t\t\t\t\t%d\n", m_Config.bSoftwareTiling);

	fprintf(fp, "perspective\t\t\t\t\t%.1f\n", m_Config.iFOVLevel);

	fprintf(fp, "DAMAGE_SCALE\t\t\t\t\t%.3f\n", m_Config.fScaleDamage);
#ifdef ENABLE_UI_SCALE
	fprintf(fp, "UI_SCALE\t\t\t\t\t\t%.3f\n", m_Config.fUIScale);
#endif

	fprintf(fp, "INVENTORY_LEVEL\t\t\t\t\t%d\n", m_Config.bInventoryChange);

#ifdef ENABLE_SELECT_DAMAGE_TYPE
	fprintf(fp, "DAMAGE_TYPE\t\t\t\t\t\t%d\n", m_Config.iDamageType);
	fprintf(fp, "DAMAGE_TYPE_RENEWED\t\t\t\t%d\n", m_Config.bDamageRenewal);
#endif
#ifdef ENABLE_DAMAGE_TARGET_MODE
	fprintf(fp, "DAMAGE_TARGET_MODE\t\t\t\t%d\n", m_Config.bDamageTargetMode);
#endif

#ifdef ENABLE_LOADING_WINDOW_RENEWAL
	fprintf(fp, "ANIMATED_LOADING\t\t\t\t%d\n", m_Config.bAnimatedLoading ? 1 : 0);
#endif

#ifdef ENABLE_HIDE_TOOLTIP_EMOJI
	fprintf(fp, "EMOJI_STATUS\t\t\t\t\t%d\n", m_Config.bEmojiStatus ? 1 : 0);
#endif

#ifdef ENABLE_EVENT_MANAGER
	fprintf(fp, "EVENT_ICON_SHOW\t\t\t\t\t%d\n", m_Config.bEventIconShow ? 1 : 0);
#endif

#ifdef ENABLE_ANIMATION_SELECT
	fprintf(fp, "ANIMATION_TYPE\t\t\t\t\t%d\n", m_Config.iAnimation);
#endif

#ifdef ENABLE_HIDE_HIGHLIGHT
	fprintf(fp, "HIGHLIGHT_NEW_ITEMS\t\t\t\t%d\n", m_Config.bShowHighlightEffect ? 1 : 0);
#endif

#ifdef WJ_SHOW_MOB_INFO
#ifdef ENABLE_SHOW_MOBAIFLAG
	if (m_Config.bShowMobAIFlag == 0)
	{
		fprintf(fp, "SHOW_MOBAIFLAG\t\t\t\t\t%d\n", m_Config.bShowMobAIFlag);
	}
#endif

#ifdef ENABLE_SHOW_MOBLEVEL
	if (m_Config.bShowMobLevel == 0)
	{
		fprintf(fp, "SHOW_MOBLEVEL\t\t\t\t\t%d\n", m_Config.bShowMobLevel);
	}
#endif
#endif

#if defined(ENABLE_IKASHOP_RENEWAL) && defined(EXTEND_IKASHOP_PRO)
	fprintf(fp, "SHOP_RANGE_VIEW\t\t\t\t\t%f\n", m_Config.shopRangeView);
#endif

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	fprintf(fp, "QUEST_LETTER\t\t\t\t\t%d\n", m_Config.questLetter);
	fprintf(fp, "COUNTRY_FLAG\t\t\t\t\t%d\n", m_Config.countryFlag);
	fprintf(fp, "AFFECT_ICONS\t\t\t\t\t%d\n", m_Config.affectIcons);
#endif

#ifdef ENABLE_GRAPHIC_ON_OFF
	fprintf(fp, "effect_level\t\t\t\t\t%d\n", m_Config.iEffectLevel);
	fprintf(fp, "pet_status\t\t\t\t\t%d\n", m_Config.bPetStatus);
	fprintf(fp, "mount_status\t\t\t\t\t%d\n", m_Config.bMountStatus);
	fprintf(fp, "npc_status\t\t\t\t\t%d\n", m_Config.bNpcStatus);
	fprintf(fp, "shop_render\t\t\t\t\t%d\n", m_Config.bShopRender);
#endif
#ifdef AETHERUM2_SYSTEM_GRAFIC
	fprintf(fp, "graphics_enabled\t\t\t\t%d\n", m_Config.bGraphicsEnabled);
#endif
	fprintf(fp, "SHADER_CACHE\t\t\t\t\t%d\n", m_Config.bUseShaderCache);
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	fprintf(fp, "MSAA_LEVEL\t\t\t\t\t%d\n", m_Config.iMSAALevel);
	fprintf(fp, "SMAA_ENABLE\t\t\t\t\t%d\n", m_Config.iSMAAEnable);
	fprintf(fp, "DOF_ENABLE\t\t\t\t\t%d\n", m_Config.iDoFEnable);
	fprintf(fp, "DOF_DENSITY\t\t\t\t\t%.2f\n", m_Config.fDoFDensity);
	fprintf(fp, "GPU_SELECTION\t\t\t\t\t%d\n", m_Config.iGPUSelection);
	fprintf(fp, "VSYNC\t\t\t\t\t\t%d\n", m_Config.bVSync ? 1 : 0);
	fprintf(fp, "ANISOTROPIC_LEVEL\t\t\t\t%d\n", m_Config.iAnisotropicLevel);
	fprintf(fp, "TEXTURE_FILTER\t\t\t\t\t%d\n", m_Config.iTextureFilter);
	fprintf(fp, "TEXTURE_QUALITY\t\t\t\t\t%d\n", m_Config.iTextureQuality);
	fprintf(fp, "RENDER_PRESET\t\t\t\t\t%d\n", m_Config.iRenderPreset);
#endif

#ifdef ENABLE_DISCORD_STUFF
	fprintf(fp, "special_message\t\t\t\t\t%d\n", m_Config.bMessage);
#endif

#ifdef ENABLE_TRACK_WINDOW
	fprintf(fp, "DUNGEON_TRACK\t\t\t\t\t%d\n", m_Config.bDungeonTrack);
	fprintf(fp, "BOSS_TRACK\t\t\t\t\t%d\n", m_Config.bBossTrack);
#endif

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	fprintf(fp, "OBJECT_DIST\t\t\t\t\t%.5f\n", m_Config.fobjectDist);
#endif

#ifdef STONE_SCALE
	fprintf(fp, "STONE_SCALE\t\t\t\t\t%.3f\n", m_Config.fStoneScale);
#endif

#ifdef BOSS_SCALE_SYSTEM
	fprintf(fp, "BOSS_SCALE\t\t\t\t\t%f\n", m_Config.m_fBossScale);
#endif

#ifdef ENABLE_RAINBOW_WEAPON_TRACE
	fprintf(fp, "WEAPON_TRACE\t\t\t\t%d\n", m_Config.bWeaponTraceRainbow ? 1 : 0);
#endif

	// Skybox Selection
	fprintf(fp, "SKYBOX_INDEX\t\t\t\t\t%d\n", m_Config.iSkyboxIndex);

	// Sky-Modus (procedural sky selector)
	fprintf(fp, "SKY_MODUS\t\t\t\t\t%d\n", m_Config.iSkyModus);

	// Wind Settings
	fprintf(fp, "ENV_WIND_STRENGTH\t\t\t\t%.3f\n", m_Config.fEnvWindStrength);
	fprintf(fp, "TREE_WIND_MULTIPLIER\t\t\t\t%.3f\n", m_Config.fTreeWindMultiplier);
	fprintf(fp, "WATER_SHADER_ENABLE\t\t\t\t%d\n", m_Config.bWaterShaderEnable ? 1 : 0);
	fprintf(fp, "GLOW_LIGHTING_REFLECTION\t\t\t\t%d\n", m_Config.bGlowLightingReflection ? 1 : 0);
	fprintf(fp, "TERRAIN_NORMAL_MAP_ENABLE\t\t\t\t%d\n", m_Config.bTerrainNormalMapEnable ? 1 : 0);
	fprintf(fp, "TREE_NORMAL_MAP_STRENGTH\t\t\t\t%.2f\n", m_Config.fTreeNormalStrength);
	// F12 surface/tree tuning: only values that differ from the default 1.0.
	for (int t = 0; t < 4; ++t)
		for (int c = 0; c < 12; ++c)
		{
			const float v = CShaderManager::GetSurfaceTune(t, c);
			if (fabsf(v - 1.0f) > 0.001f)
				fprintf(fp, "SURFACE_TUNE_%d_%d\t\t\t\t%.3f\n", t, c, v);
		}
	fprintf(fp, "TERRAIN_NORMAL_MAP_STRENGTH\t\t\t\t%.2f\n", m_Config.fTerrainNormalStrength);
	fprintf(fp, "TERRAIN_LIGHT_INTENSITY\t\t\t\t%.2f\n", m_Config.fTerrainLightScale);
	fprintf(fp, "SPECULAR_LIGHT_POWER\t\t\t\t%.2f\n", m_Config.fSpecularLightPower);
	fprintf(fp, "SHADOW_OPACITY\t\t\t\t%.2f\n", m_Config.fShadowOpacity);
	fprintf(fp, "LEAF_SHADOW_OPACITY\t\t\t\t%.2f\n", m_Config.fLeafShadowOpacity);
	fprintf(fp, "PUDDLE_REFLECT_OPACITY\t\t\t\t%.2f\n", m_Config.fPuddleReflectOpacity);
	fprintf(fp, "PUDDLE_ENABLE\t\t\t\t%.0f\n", m_Config.fPuddleEnable);
	fprintf(fp, "WATER_REFLECT_OPACITY\t\t\t\t%.2f\n", m_Config.fWaterReflectOpacity);
	fprintf(fp, "WATER_REFLECT_ENABLE\t\t\t\t%.0f\n", m_Config.fWaterReflectEnable);
	fprintf(fp, "WATER_WAVE_INTENSITY\t\t\t\t%.2f\n", m_Config.fWaterWaveIntensity);
	fprintf(fp, "WATER_COLOR_CONTRAST\t\t\t\t%.2f\n", m_Config.fWaterColorContrast);
	fprintf(fp, "WATER_COLOR_TINT\t\t\t\t%.2f\n", m_Config.fWaterColorTint);
	fprintf(fp, "GRASS_DENSITY\t\t\t\t\t%.3f\n", m_Config.fGrassDensity);
	fprintf(fp, "GRASS_VIEW_DISTANCE\t\t\t\t%.0f\n", m_Config.fGrassViewDistance);
	fprintf(fp, "GRASS_HEIGHT\t\t\t\t\t%.3f\n", m_Config.fGrassHeight);
	fprintf(fp, "GRASS_ENABLE\t\t\t\t\t%.0f\n", m_Config.fGrassEnable);
	fprintf(fp, "BLOOM_ENABLED\t\t\t\t\t%d\n", m_Config.bBloomEnabled ? 1 : 0);
	fprintf(fp, "BLOOM_INTENSITY\t\t\t\t\t%.2f\n", m_Config.fBloomIntensity);
	fprintf(fp, "GODRAYS_ENABLED\t\t\t\t\t%d\n", m_Config.bGodRaysEnabled ? 1 : 0);
	fprintf(fp, "GODRAYS_INTENSITY\t\t\t\t%.2f\n", m_Config.fGodRaysIntensity);
	fprintf(fp, "SSAO_ENABLED\t\t\t\t\t%d\n", m_Config.bSSAOEnabled ? 1 : 0);
	fprintf(fp, "SSAO_INTENSITY\t\t\t\t\t%.2f\n", m_Config.fSSAOIntensity);
#ifdef AET2_BLOOD_EFFECT
	fprintf(fp, "BLOOD\t\t\t\t\t\t%d\n", m_Config.iBloodLevel);
#endif

#ifdef ENABLE_SETTING_COLOR
	// Color Settings
	fprintf(fp, "COLOR_BRIGHTNESS\t\t\t\t%.3f\n", m_Config.fColorBrightness);
	fprintf(fp, "COLOR_SATURATION\t\t\t\t%.3f\n", m_Config.fColorSaturation);
	fprintf(fp, "COLOR_CONTRAST\t\t\t\t\t%.3f\n", m_Config.fColorContrast);
	fprintf(fp, "COLOR_HUE\t\t\t\t\t%.3f\n", m_Config.fColorHue);
	fprintf(fp, "COLOR_VIBRANCE\t\t\t\t\t%.3f\n", m_Config.fColorVibrance);
	fprintf(fp, "COLOR_SHARPNESS\t\t\t\t\t%.3f\n", m_Config.fColorSharpness);
#endif

#ifdef ENABLE_FONT_SELECT
	// Font Selection
	fprintf(fp, "FONT_SELECT\t\t\t\t\t%d\n", m_Config.iFontSelected);
	fprintf(fp, "FONT_SIZE\t\t\t\t\t%d\n", m_Config.iFontSize);
	fprintf(fp, "FONT_STYLE\t\t\t\t\t%d\n", m_Config.iFontStyle);
#endif

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	fprintf(fp, "TARGET_FPS\t\t\t\t\t%d\n", m_Config.iTargetFps);
#endif
#ifdef ENABLE_DROPINFO_REWORK
	fprintf(fp, "DROP_INFO\t\t\t\t\t%d\n", m_Config.bDropInfomation);
	fprintf(fp, "GOLD_INFO\t\t\t\t\t%d\n", m_Config.bGoldInfomation);
#endif

	fprintf(fp, "\n");

	fclose(fp);

	return true;
}

bool CPythonSystem::LoadInterfaceStatus()
{
	FILE * File;
	File = fopen(CLIENT_SETTING_PATH("interface.cfg"), "rb");

	if (!File)
		return false;

	fread(m_WindowStatus, 1, sizeof(TWindowStatus) * WINDOW_MAX_NUM, File);
	fclose(File);
	return true;
}

void CPythonSystem::SaveInterfaceStatus()
{
	if (!m_poInterfaceHandler)
		return;

	PyCallClassMemberFunc(m_poInterfaceHandler, "OnSaveInterfaceStatus", Py_BuildValue("()"));

	FILE * File;

	ClientPath_EnsureDir(CLIENT_SETTING_DIR);
	File = fopen(CLIENT_SETTING_PATH("interface.cfg"), "wb");

	if (!File)
	{
		TraceError("Cannot open interface.cfg");
		return;
	}

	fwrite(m_WindowStatus, 1, sizeof(TWindowStatus) * WINDOW_MAX_NUM, File);
	fclose(File);
}

bool CPythonSystem::isInterfaceConfig()
{
	return m_isInterfaceConfig;
}

const CPythonSystem::TWindowStatus & CPythonSystem::GetWindowStatusReference(int iIndex)
{
	return m_WindowStatus[iIndex];
}

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
void CPythonSystem::SetTargetFps(int fps)
{
	if (fps == 30)
		fps = 60;
	m_Config.iTargetFps = fps;
	CPythonApplication::Instance().SetFPS(fps);
}
#endif

void CPythonSystem::ApplyConfig() // ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½Ø¼ï¿½ ï¿½Ù²ï¿½ ï¿½ï¿½ï¿½ï¿½ï¿½ï¿½ ï¿½ï¿½ï¿½ï¿½ ï¿½Ñ´ï¿½.
{
	if (m_OldConfig.gamma != m_Config.gamma)
	{
		float val = 1.0f;

		switch (m_Config.gamma)
		{
			case 0: val = 0.4f;	break;
			case 1: val = 0.7f; break;
			case 2: val = 1.0f; break;
			case 3: val = 1.2f; break;
			case 4: val = 1.4f; break;
		}

		CPythonGraphic::Instance().SetGamma(val);
	}

	if (m_OldConfig.is_software_cursor != m_Config.is_software_cursor)
	{
		if (m_Config.is_software_cursor)
			CPythonApplication::Instance().SetCursorMode(CPythonApplication::CURSOR_MODE_SOFTWARE);
		else
			CPythonApplication::Instance().SetCursorMode(CPythonApplication::CURSOR_MODE_HARDWARE);
	}

	m_OldConfig = m_Config;

	ChangeSystem();
}

void CPythonSystem::ChangeSystem()
{
	// Shadow
	/*
	if (m_Config.is_shadow)
		CScreen::SetShadowFlag(true);
	else
		CScreen::SetShadowFlag(false);
	*/
	CSoundManager& rkSndMgr = CSoundManager::Instance();
	/*
	float fMusicVolume;
	if (0 == m_Config.music_volume)
		fMusicVolume = 0.0f;
	else
		fMusicVolume= (float)pow(10.0f, (-1.0f + (float)m_Config.music_volume / 5.0f));
		*/
	rkSndMgr.SetMusicVolume(m_Config.music_volume);

	/*
	float fVoiceVolume;
	if (0 == m_Config.voice_volume)
		fVoiceVolume = 0.0f;
	else
		fVoiceVolume = (float)pow(10.0f, (-1.0f + (float)m_Config.voice_volume / 5.0f));
	*/
	rkSndMgr.SetSoundVolumeGrade(m_Config.voice_volume);

#if defined(__BL_FOG_FIX__)
	CPythonBackground::Instance().SetFogEnvironment(m_Config.bFogEnvironment);
	ApplyFogDensityFromConfig();
#endif
}

#if defined(__BL_FOG_FIX__)
void CPythonSystem::ApplyFogDensityFromConfig()
{
#if defined(ENABLE_MAP_OBJECT_OPTIMIZATION)
	if (IsFogEnvironment())
	{
		const float fObjDist = GetObjectDistance();
		if (m_Config.fFogDistance < fObjDist)
		{
			float fFogDist = fObjDist;
			if (fFogDist > MAP_OBJECT_DIST_MAX)
				fFogDist = MAP_OBJECT_DIST_MAX;
			m_Config.fFogDistance = fFogDist;
		}
	}
#endif
	if (IsFogEnvironment())
		CPythonBackground::Instance().ApplyFogDensityFromSlider(GetFogDistance());
	else
	{
		CPythonBackground::Instance().RestoreFogBaseline();
		CPythonBackground::Instance().ClearShaderFogOverride();
		if (SHADERMANAGER.IsInitialized())
		{
			SHADERMANAGER.DebugLogFog(
				"ApplyFogDensityFromConfig/OFF",
				0, m_Config.fFogDistance);
		}
	}
}
#endif

void CPythonSystem::SetFogEnvironment(const bool bFlag)
{
	m_Config.bFogEnvironment = bFlag;

	CPythonBackground::Instance().SetFogEnvironment(m_Config.bFogEnvironment);
#if defined(__BL_FOG_FIX__)
	ApplyFogDensityFromConfig();
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.DebugLogFog(
			bFlag ? "UI_SetFogEnvironment/ON" : "UI_SetFogEnvironment/OFF",
			bFlag ? 1 : 0,
			m_Config.fFogDistance);
	}
	if (!bFlag)
	{
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		float fDist = GetObjectDistance();
		if (fDist < MAP_OBJECT_DIST_MIN)
			fDist = MAP_OBJECT_DIST_MIN;
		CPythonBackground::Instance().SetViewDistanceSet(0, fDist);
#endif
	}
#endif
}

bool CPythonSystem::IsFogEnvironment() const
{
	return m_Config.bFogEnvironment;
}

void CPythonSystem::SetFogDistance(const float fDist)
{
	float fClampedDist = fDist;
	if (fClampedDist < 0.0f)
		fClampedDist = 0.0f;
	if (fClampedDist > 25600.0f)
		fClampedDist = 25600.0f;

	m_Config.fFogDistance = fClampedDist;
#if defined(__BL_FOG_FIX__)
	if (IsFogEnvironment())
		CPythonBackground::Instance().ApplyFogDensityFromSlider(fClampedDist);
#else
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	SetObjectDistance(fClampedDist);
#else
	m_Config.fobjectDist = fClampedDist;
#endif
#endif
}

float CPythonSystem::GetFogDistance() const
{
	return m_Config.fFogDistance;
}

void CPythonSystem::SetNightEnvironment(const bool bFlag)
{
	m_Config.bNightEnvironment = bFlag;
}

bool CPythonSystem::IsNightEnvironment() const
{
	return m_Config.bNightEnvironment;
}

void CPythonSystem::SetSnowingEnvironment(const bool bFlag)
{
	m_Config.bSnowingEnvironment = bFlag;
}

bool CPythonSystem::IsSnowingEnvironment() const
{
	return m_Config.bSnowingEnvironment;
}

void CPythonSystem::SetSnowTerrainTexture(const bool bFlag)
{
	m_Config.bSnowTerrainTexture = bFlag;

	CPythonBackground::Instance().SetSnowTerrainTexture(m_Config.bSnowTerrainTexture);
}

bool CPythonSystem::IsSnowTerrainTexture() const
{
	return m_Config.bSnowTerrainTexture;
}

BYTE CPythonSystem::GetShadowLevel() const
{
	return m_Config.bShadowLevel;
}

bool CPythonSystem::SetShadowLevel(BYTE bLevel)
{
	if (bLevel > 5)
		return false;

	// Always refresh map flags â€” SetRenderPreset writes bShadowLevel first, so an
	// equality early-return left m_bDrawShadow / m_eShadowLevel stale (Low black square,
	// High with no CSM fill).
	const bool bChanged = (bLevel != m_Config.bShadowLevel);
	m_Config.bShadowLevel = MIN(bLevel, 5);
	// Custom: the slider must switch cookie vs cascade before the map reallocates.
	if (m_Config.iRenderPreset == 0)
		ApplyGraphicsEnabled();
	CPythonBackground::Instance().RefreshShadowLevel();
	return bChanged;
}

void CPythonSystem::ApplyWindStrength()
{
	CAthTreeForestDX11& rkForest = CAthTreeForestDX11::Instance();


	// windLevel: Low preset zeroes it — restore so GPU wind matrices can animate.
	// Do NOT force treeMult/env back to defaults here: UI "0=nemiscat" must stay 0.
	if (m_Config.fEnvWindStrength < 0.0f)
		m_Config.fEnvWindStrength = 0.2f;
	if (m_Config.fTreeWindMultiplier < 0.0f)
		m_Config.fTreeWindMultiplier = 1.0f;
	if (m_Config.iRenderPreset != 1 && Frustum::Instance().windLevel < 0.01f)
		Frustum::Instance().windLevel = 1.0f;

	rkForest.SetEnvWindOverride(m_Config.fEnvWindStrength);
	rkForest.SetTreeWindMultiplier(m_Config.fTreeWindMultiplier);
	// Apply the sliders to the GR2 vegetation shader immediately.
	rkForest.SetWindStrength(m_Config.fEnvWindStrength * m_Config.fTreeWindMultiplier);
}

void CPythonSystem::SetWaterShaderEnable(bool bEnable)
{
	m_Config.bWaterShaderEnable = bEnable;
	Frustum::Instance().fWaterShaderEnable = bEnable ? 1.0f : 0.0f;
	ApplyRuntimeGraphicsSettings();
}

void CPythonSystem::SetGlowLightingReflection(bool bEnable)
{
	m_Config.bGlowLightingReflection = bEnable;
	Frustum::Instance().fGlowLightingEnable = bEnable ? 1.0f : 0.0f;
	ApplyRuntimeGraphicsSettings();
}

void CPythonSystem::SetTerrainNormalMapEnable(bool bEnable)
{
	m_Config.bTerrainNormalMapEnable = bEnable;
	Frustum::Instance().fTerrainNormalMapEnable = bEnable ? 1.0f : 0.0f;
}

void CPythonSystem::SetTreeNormalStrength(float strength)
{
	m_Config.fTreeNormalStrength = strength >= 0.0f && strength <= 5.0f ? strength : 1.0f;
	Frustum::Instance().fTreeNormalStrength = m_Config.fTreeNormalStrength;
}

void CPythonSystem::SetTerrainNormalStrength(float fStrength)
{
	if (fStrength < 0.10f)
		fStrength = 0.10f;
	else if (fStrength > 1.50f)
		fStrength = 1.50f;
	m_Config.fTerrainNormalStrength = fStrength;
	Frustum::Instance().fTerrainNormalStrength = fStrength;
}

void CPythonSystem::SetTerrainLightScale(float fScale)
{
	if (fScale < 0.25f)
		fScale = 0.25f;
	else if (fScale > 1.5f)
		fScale = 1.5f;
	m_Config.fTerrainLightScale = fScale;
	Frustum::Instance().userTerrainLightScale = fScale;
}

void CPythonSystem::SetSpecularLightPower(float fPower)
{
	if (fPower < 0.0f)
		fPower = 0.0f;
	else if (fPower > 2.0f)
		fPower = 2.0f;
	m_Config.fSpecularLightPower = fPower;
	Frustum::Instance().fLightSpecularPower = fPower;
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetGlobalSpecularLightPower(fPower);
		// upload (-1): pbr.w e setat doar la BeginTerrain/splat, nu aici
		SHADERMANAGER.DebugLogSpecularLight("UI_SetSpecularLightPower", fPower, -1.0f);
	}
}

void CPythonSystem::SetShadowOpacity(float fOpacity)
{
	if (fOpacity < 0.0f)
		fOpacity = 0.0f;
	else if (fOpacity > 1.0f)
		fOpacity = 1.0f;
	m_Config.fShadowOpacity = fOpacity;
	Frustum::Instance().shadowOpacity = fOpacity;
}

void CPythonSystem::SetLeafShadowOpacity(float fOpacity)
{
	if (fOpacity < 0.0f)
		fOpacity = 0.0f;
	else if (fOpacity > 1.0f)
		fOpacity = 1.0f;
	m_Config.fLeafShadowOpacity = fOpacity;
	Frustum::Instance().treeAmbientScale = 1.0f - fOpacity;
}

void CPythonSystem::SetPuddleReflectOpacity(float fOpacity)
{
	if (fOpacity < 0.0f)
		fOpacity = 0.0f;
	else if (fOpacity > 1.0f)
		fOpacity = 1.0f;
	m_Config.fPuddleReflectOpacity = fOpacity;
	Frustum::Instance().fPuddleReflectOpacity = fOpacity;
}

void CPythonSystem::SetPuddleEnable(float fEnable)
{
	fEnable = (fEnable >= 0.5f) ? 1.0f : 0.0f;
	m_Config.fPuddleEnable = fEnable;
	Frustum::Instance().fPuddleEnable = fEnable;
	if (fEnable < 0.5f)
	{
		// OFF â†’ dry immediately (no global wet tint)
		Frustum::Instance().puddleThreshold = 1.5f;
	}
	else if (Frustum::Instance().selectRainFrustun > 0)
	{
		// ON + already raining â†’ form puddles now (do NOT wet when clear)
		if (Frustum::Instance().selectRainFrustun >= 25)
			Frustum::Instance().puddleThreshold = 0.20f;
		else if (Frustum::Instance().selectRainFrustun >= 16)
			Frustum::Instance().puddleThreshold = 0.35f;
		else
			Frustum::Instance().puddleThreshold = 0.50f;
	}
	// ON + clear weather: leave threshold dry; UpdatePuddleReflection / SetRainLevel drive wet.
}

void CPythonSystem::SetWaterReflectOpacity(float fOpacity)
{
	if (fOpacity < 0.0f)
		fOpacity = 0.0f;
	else if (fOpacity > 1.0f)
		fOpacity = 1.0f;
	m_Config.fWaterReflectOpacity = fOpacity;
	Frustum::Instance().fWaterReflectOpacity = fOpacity;
}

void CPythonSystem::SetWaterReflectEnable(float fEnable)
{
	fEnable = (fEnable >= 0.5f) ? 1.0f : 0.0f;
	m_Config.fWaterReflectEnable = fEnable;
	Frustum::Instance().fWaterReflectEnable = fEnable;
	if (fEnable < 0.5f)
	{
		m_Config.fWaterReflectOpacity = 0.0f;
		Frustum::Instance().fWaterReflectOpacity = 0.0f;
	}
	else if (m_Config.fWaterReflectOpacity < 0.01f)
	{
		m_Config.fWaterReflectOpacity = 0.7f;
		Frustum::Instance().fWaterReflectOpacity = 0.7f;
	}
}

void CPythonSystem::SetWaterWaveIntensity(float fIntensity)
{
	if (fIntensity < 0.0f)
		fIntensity = 0.0f;
	else if (fIntensity > 2.0f)
		fIntensity = 2.0f;
	m_Config.fWaterWaveIntensity = fIntensity;
	Frustum::Instance().fWaterWaveIntensity = fIntensity;
}

void CPythonSystem::SetWaterColorContrast(float fContrast)
{
	if (fContrast < 0.5f)
		fContrast = 0.5f;
	else if (fContrast > 1.5f)
		fContrast = 1.5f;
	m_Config.fWaterColorContrast = fContrast;
	Frustum::Instance().fWaterColorContrast = fContrast;
}

void CPythonSystem::SetWaterColorTint(float fTint)
{
	if (fTint < 0.0f)
		fTint = 0.0f;
	else if (fTint > 1.0f)
		fTint = 1.0f;
	m_Config.fWaterColorTint = fTint;
	Frustum::Instance().fWaterColorTint = fTint;
}

void CPythonSystem::SetGrassDensity(float fDensity)
{
	if (fDensity < 0.0f) fDensity = 0.0f;
	else if (fDensity > 1.0f) fDensity = 1.0f;
	m_Config.fGrassDensity = fDensity;
	ApplyGrassSettings();
}

void CPythonSystem::SetGrassViewDistance(float fDistance)
{
	if (fDistance < 2000.0f) fDistance = 2000.0f;
	else if (fDistance > 25600.0f) fDistance = 25600.0f;
	m_Config.fGrassViewDistance = fDistance;
	ApplyGrassSettings();
}

void CPythonSystem::SetGrassHeight(float fHeight)
{
	if (fHeight < 0.0f) fHeight = 0.0f;
	else if (fHeight > 1.0f) fHeight = 1.0f;
	m_Config.fGrassHeight = fHeight;
	ApplyGrassSettings();
}

void CPythonSystem::SetGrassEnable(float fEnable)
{
	fEnable = (fEnable >= 0.5f) ? 1.0f : 0.0f;
	m_Config.fGrassEnable = fEnable;
	ApplyGrassSettings();
}

void CPythonSystem::ApplyRuntimeGraphicsSettings()
{
	Frustum::Instance().userTerrainLightScale = m_Config.fTerrainLightScale;
	Frustum::Instance().fLightSpecularPower = m_Config.fSpecularLightPower;
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetGlobalSpecularLightPower(m_Config.fSpecularLightPower);
	Frustum::Instance().shadowOpacity = m_Config.fShadowOpacity;
	Frustum::Instance().treeAmbientScale = 1.0f - m_Config.fLeafShadowOpacity;
	Frustum::Instance().fPuddleReflectOpacity = m_Config.fPuddleReflectOpacity;
	Frustum::Instance().fPuddleEnable = m_Config.fPuddleEnable;
	Frustum::Instance().fWaterShaderEnable = m_Config.bWaterShaderEnable ? 1.0f : 0.0f;
	Frustum::Instance().fGlowLightingEnable = m_Config.bGlowLightingReflection ? 1.0f : 0.0f;
	Frustum::Instance().fTerrainNormalMapEnable = m_Config.bTerrainNormalMapEnable ? 1.0f : 0.0f;
	Frustum::Instance().fTerrainNormalStrength = m_Config.fTerrainNormalStrength;
	Frustum::Instance().fTreeNormalStrength = m_Config.fTreeNormalStrength;
	Frustum::Instance().fWaterReflectOpacity = m_Config.fWaterReflectOpacity;
	Frustum::Instance().fWaterReflectEnable = m_Config.fWaterReflectEnable;
	Frustum::Instance().fWaterWaveIntensity = m_Config.fWaterWaveIntensity;
	Frustum::Instance().fWaterColorContrast = m_Config.fWaterColorContrast;
	Frustum::Instance().fWaterColorTint = m_Config.fWaterColorTint;
#ifdef AET2_BLOOD_EFFECT
	ApplyBloodSettings();
#endif
#ifdef AETHERUM2_SYSTEM_GRAFIC
	// High must force fGrassEnable/renderGrass BEFORE ApplyGrassSettings — otherwise
	// stale cfg grass=0 ReleaseGrass()'s the carpet, then High only flips the flag
	// and relogin never replants until the user toggles Low→High.
	ApplyGraphicsEnabled();
#endif
	ApplyGrassSettings();
	// Upscaler/scale UI must not revive terrain specular on Low (preset may briefly
	// flip to Custom, or config still holds High's SPECULAR_LIGHT_POWER).
	if (m_Config.iRenderPreset == 1)
	{
		Frustum::Instance().fLightSpecularPower = 0.0f;
		if (SHADERMANAGER.IsInitialized())
			SHADERMANAGER.SetGlobalSpecularLightPower(0.0f);
	}

	// Preset switch must rebuild MSAA topology — CreateDevice only runs once at boot.
	// Recreate when the level changes, or when level>0 but resources are still 1x (failed create).
	{
		const BYTE oldLevel = CGraphicBase::GetMSAALevel();
		const UINT oldSamples = CGraphicBase::GetMSAASampleCount();
		CGraphicBase::SetMSAALevel(m_Config.iMSAALevel);
		const bool bNeedMSAA = (m_Config.iMSAALevel > 0);
		const bool bMissingRT = (bNeedMSAA && oldSamples <= 1);
		if ((oldLevel != m_Config.iMSAALevel || bMissingRT)
			&& CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().GetD3D11Device())
			CGraphicDevice::Instance().RecreateMSAAResources();
	}
#ifdef ENABLE_SSAO
	CGraphicBase::SetSSAOEnabled(m_Config.bSSAOEnabled);
#endif
	// Texture quality → mip skip. Already-uploaded world DDS stay at the old
	// size until they are reuploaded; cfg only looked live because it is applied
	// before the first upload.
	{
		static const UINT kMipSkipByQuality[3] = { 2, 1, 0 }; // low / med / high
		const BYTE q = (m_Config.iTextureQuality > 2) ? 2 : m_Config.iTextureQuality;
		const UINT uOldSkip = CGraphicBase::GetTextureMipSkip();
		CGraphicBase::SetTextureMipSkip(kMipSkipByQuality[q]);
		if (uOldSkip != CGraphicBase::GetTextureMipSkip())
		{
			// LoadConfig runs from the CPythonSystem ctor, before other singletons exist.
			if (CResourceManager::InstancePtr())
				CResourceManager::Instance().ReloadImagesForTextureQuality();
			if (CPythonBackground::InstancePtr() && CPythonBackground::Instance().IsMapOutdoor())
				CPythonBackground::Instance().GetMapOutdoorRef().RefreshTextureQualityBindings();
		}
	}
	// Shader AA (SMAA-style): pure runtime flag, no device rebuild needed.
	if (SHADERMANAGER.IsInitialized())
	{
		{
			bool bSmaa = (m_Config.iSMAAEnable != 0);
			SHADERMANAGER.SetSMAAEnabled(bSmaa);
		}
		// Depth of Field: On/Off + density slider (fDoFDensity 0..1).
		SHADERMANAGER.SetDoFEnabled(m_Config.iDoFEnable != 0);
		if (m_Config.iDoFEnable != 0)
		{
			float dens = m_Config.fDoFDensity;
			if (dens < 0.0f) dens = 0.0f;
			if (dens > 1.0f) dens = 1.0f;
			// dens=0 → soft/light blur; dens=0.45 → previous default; dens=1 → heavy.
			const float startMul = 2.60f - dens * 0.80f;
			const float ramp = 2.80f + dens * 2.20f;
			const float maxBlur = 1.50f + dens * 12.50f;
			SHADERMANAGER.SetDoFParams(startMul, ramp, 0.0f, maxBlur);
		}
	}
	// Bloom/PostFX flag set below together with color-grade gate (do not force bloom-only here).

	if (SHADERMANAGER.IsInitialized())
	{
		float fQuality = 1.0f;
#ifdef AETHERUM2_SYSTEM_GRAFIC
		if (!m_Config.bGraphicsEnabled)
			fQuality = 0.0f;
		else
#endif
		if (m_Config.iRenderPreset == 1)
			fQuality = 1.0f;
		else if (m_Config.iRenderPreset == 2)
			fQuality = 2.0f;
		else if (Frustum::Instance().graphicsLevel <= 0)
			fQuality = 1.0f;
		else
			fQuality = 2.0f;
		SHADERMANAGER.SetGraphicsQuality(fQuality);
#if defined(ENABLE_SETTING_COLOR) && defined(ENABLE_BLOOM)
		// Push color grade BEFORE HasColorGrade() — otherwise first slider move is ignored.
		SHADERMANAGER.SetColorGradeParams(
			m_Config.fColorBrightness,
			m_Config.fColorContrast,
			m_Config.fColorSaturation,
			m_Config.fColorHue,
			m_Config.fColorVibrance,
			m_Config.fColorSharpness);
#endif
		const bool bColorGradeActive = SHADERMANAGER.HasColorGrade();
		// Color grade lives in bloom_composite. Keep PostFX alive when bloom/godrays
		// are off but the user moved Luminozitate/Saturatie/etc. (HasColorGrade gate
		// in ApplyWorldPostFX). Do NOT force m_bBloomEnabled just for color grade —
		// that would run an unnecessary bright-pass.
		const bool bBloomOrRays = m_Config.bBloomEnabled || m_Config.bGodRaysEnabled;
		const bool bPostFX = bBloomOrRays || bColorGradeActive;
		SHADERMANAGER.SetBloomEnabled(m_Config.bBloomEnabled);
		CGraphicBase::SetBloomEnabledFlag(bPostFX);
		float fBloomI = m_Config.bBloomEnabled ? m_Config.fBloomIntensity : 0.0f;
		if (m_Config.bBloomEnabled && fBloomI < 0.45f)
			fBloomI = 0.55f;
		if (fBloomI > 0.90f)
			fBloomI = 0.90f;
		// 0.78 sat above this scene's highlights, so On extracted nothing.
		SHADERMANAGER.SetBloomParams(0.38f, fBloomI);
		SHADERMANAGER.SetGodRaysEnabled(m_Config.bGodRaysEnabled);
		SHADERMANAGER.SetShadowOpacity(m_Config.fShadowOpacity * 120.0f);
		SHADERMANAGER.RestoreShadowComparisonSampler();
#if defined(ENABLE_SETTING_COLOR) && defined(ENABLE_BLOOM)
		// already set above
#endif
#ifdef ENABLE_SSAO
		SHADERMANAGER.SetSSAOIntensity(m_Config.fSSAOIntensity);
#endif
		// Allocate PostFX scratch only while something needs it; Low releases it.
		if (CGraphicDevice::InstancePtr())
		{
			const bool bNeedBloomFamily = bPostFX
				|| (m_Config.iSMAAEnable != 0)
				|| (m_Config.iDoFEnable != 0)
				|| m_Config.bGodRaysEnabled;
			// Resolved-depth RT lives in the SSAO resource pack. MSAA + DoF/GodRays
			// need that RT even when Ambient Occlusion is off — otherwise DoF
			// gets a NULL depth SRV and is skipped entirely.
			const bool bNeedResolvedDepth =
				(m_Config.iMSAALevel > 0)
				&& ((m_Config.iDoFEnable != 0) || m_Config.bGodRaysEnabled);
			const bool bNeedSSAO = m_Config.bSSAOEnabled || bNeedResolvedDepth;
			CGraphicDevice::Instance().UpdatePostFXResources(bNeedBloomFamily, bNeedSSAO);
		}
		CGraphicBase::ForceMainBackbufferAndFullscreenViewport();
		SHADERMANAGER.InvalidateLockedInterfaceViewProj();
		// Do NOT SetMaterialParams(0,0,0,0) — w is MiniMap circular mask (black square if cleared).
		if (SHADERMANAGER.IsInterfacePass())
		{
			SHADERMANAGER.LockInterfaceViewProj();
			SHADERMANAGER.BeginUI();
			SHADERMANAGER.SetShaderResource(1, NULL);
			SHADERMANAGER.CommitChanges();
		}
	}
	if (CPythonBackground::Instance().IsMapReady())
	{
		CMapOutdoor& rkMap = CPythonBackground::Instance().GetMapOutdoorRef();
		rkMap.SetGodRaysEnabled(m_Config.bGodRaysEnabled);
		rkMap.SetGodRaysIntensity(m_Config.fGodRaysIntensity);
	}
#ifdef ENABLE_ENTITY_OUTLINE
	// m_EntityOutlineRenderer is constructed AFTER m_pySystem — LoadConfig in
	// CPythonSystem ctor must NOT call Instance() (assert ms_singleton).
	if (!m_Config.bEntityOutline)
	{
		if (CEntityOutlineRenderer* pOutline = CEntityOutlineRenderer::InstancePtr())
		{
			if (pOutline->IsAvailable())
				pOutline->ReleaseTextures();
		}
	}
#endif
}

void CPythonSystem::SetDoFDensity(float v)
{
	if (v < 0.0f) v = 0.0f;
	else if (v > 1.0f) v = 1.0f;
	m_Config.fDoFDensity = v;
	ApplyRuntimeGraphicsSettings();
}

void CPythonSystem::SetBloomEnabled(bool bEnable)
{
	m_Config.bBloomEnabled = bEnable;
	ApplyRuntimeGraphicsSettings();
}

void CPythonSystem::SetBloomIntensity(float fIntensity)
{
	if (fIntensity < 0.0f)
		fIntensity = 0.0f;
	else if (fIntensity > 1.5f)
		fIntensity = 1.5f;
	m_Config.fBloomIntensity = fIntensity;
	ApplyRuntimeGraphicsSettings();
}

void CPythonSystem::SetGodRaysEnabled(bool bEnable)
{
	m_Config.bGodRaysEnabled = bEnable;
	ApplyRuntimeGraphicsSettings();
}

void CPythonSystem::SetGodRaysIntensity(float fIntensity)
{
	if (fIntensity < 0.0f)
		fIntensity = 0.0f;
	else if (fIntensity > 1.5f)
		fIntensity = 1.5f;
	m_Config.fGodRaysIntensity = fIntensity;
	ApplyRuntimeGraphicsSettings();
}

void CPythonSystem::SetSSAOEnabled(bool bEnable)
{
	// DoF from the options or the GM panel can be live in the shader while
	// iDoFEnable is still 0. ApplyRuntimeGraphicsSettings rewrites the shader
	// from that flag and was turning DoF off on every AO click.
	if (SHADERMANAGER.IsInitialized() && SHADERMANAGER.IsDoFEnabled())
		m_Config.iDoFEnable = 1;
	if (SHADERMANAGER.IsInitialized() && SHADERMANAGER.IsGodRaysEnabled())
		m_Config.bGodRaysEnabled = true;

	TraceError("[SSAO] UI toggle requested: old=%d new=%d MSAA=%u DoF=%u Bloom=%d GodRays=%d intensity=%.3f",
		m_Config.bSSAOEnabled ? 1 : 0, bEnable ? 1 : 0,
		(unsigned int)m_Config.iMSAALevel, (unsigned int)m_Config.iDoFEnable,
		m_Config.bBloomEnabled ? 1 : 0, m_Config.bGodRaysEnabled ? 1 : 0,
		m_Config.fSSAOIntensity);
	m_Config.bSSAOEnabled = bEnable;
	ApplyRuntimeGraphicsSettings();
	TraceError("[SSAO] UI toggle applied: config=%d renderer=%d",
		m_Config.bSSAOEnabled ? 1 : 0, CGraphicBase::GetSSAOEnabled() ? 1 : 0);
}

void CPythonSystem::SetSSAOIntensity(float fIntensity)
{
	if (fIntensity < 0.0f)
		fIntensity = 0.0f;
	else if (fIntensity > 2.0f)
		fIntensity = 2.0f;
	m_Config.fSSAOIntensity = fIntensity;
	ApplyRuntimeGraphicsSettings();
}

void CPythonSystem::ApplyGrassSettings()
{
#ifdef AET2_GRASS_GPU
	Frustum& F = Frustum::Instance();
	const int iNewRender = (m_Config.fGrassEnable >= 0.5f) ? 1 : 0;
	// Height only resizes the shared blade mesh (no replant). Density and
	// view distance change the grid, so those still wipe and rebuild.
	const bool bChanged =
		fabsf(F.fGrassDensity - m_Config.fGrassDensity) > 0.0005f
		|| fabsf(F.fGrassViewRadius - m_Config.fGrassViewDistance) > 1.0f
#if defined(ATH64_GRASS_STREAM) && ATH64_GRASS_STREAM
		// v126: blade height is baked per tuft -> the slider needs a re-plant
		// (old carpet stays until the new one swaps in, no blank frames).
		|| fabsf(F.fGrassHeightScale - m_Config.fGrassHeight) > 0.0005f
#endif
		|| F.renderGrass != iNewRender;
	// After logout the carpet can be empty while High knobs already match.
	// NEVER Refresh while soft-fill is running — that aborted plant every frame
	// (syserr: keep=3/attempts=160 forever) until the user toggled Low→High.
	const bool bNeedReplant = (iNewRender == 1)
		&& F.grassMatrices.empty()
		&& !CMapOutdoor::IsGrassBuildInProgress();

	// cfg may still hold old 8500 Distansa — floor so the carpet does not retreat.
#if !(defined(ATH64_GRASS_STREAM) && ATH64_GRASS_STREAM)
	// (v126: off with the streamed carpet - it overrode the Distanta slider.)
	if (m_Config.fGrassEnable >= 0.5f && m_Config.fGrassViewDistance < 14000.0f)
		m_Config.fGrassViewDistance = 18000.0f;
#endif
	F.fGrassDensity = m_Config.fGrassDensity;
	F.fGrassViewRadius = m_Config.fGrassViewDistance;
	F.fGrassHeightScale = m_Config.fGrassHeight;
	F.fGrassHeightSink = 6.0f;
	F.renderGrass = iNewRender;

	if (bChanged || bNeedReplant)
	{
		CMapOutdoor::RefreshGrassPlacement();
		if (iNewRender == 0 && CPythonBackground::Instance().IsMapReady())
			CPythonBackground::Instance().GetMapOutdoorRef().ReleaseGrass();
	}
#endif
}

void CPythonSystem::ForceGrassRebuildOnEnter()
{
#ifdef AET2_GRASS_GPU
	// Match Low→High: Frustum first, wipe stale GPU, then arm soft-fill.
#ifdef AETHERUM2_SYSTEM_GRAFIC
	ApplyGraphicsEnabled();
#endif
	Frustum& F = Frustum::Instance();
	if (m_Config.fGrassEnable < 0.5f)
	{
		F.renderGrass = 0;
		ApplyGrassSettings();
		if (CPythonBackground::Instance().IsMapReady())
			CPythonBackground::Instance().GetMapOutdoorRef().ReleaseGrass();
		F.mapWithGrass = false;
		return;
	}
	// Pulse renderGrass 0→1 so ApplyGrassSettings always sees bChanged (relogin
	// left knobs matching while the carpet stayed empty).
	F.renderGrass = 0;
	if (CPythonBackground::Instance().IsMapReady())
		CPythonBackground::Instance().GetMapOutdoorRef().ReleaseGrass();
	ApplyGrassSettings();
	CPythonBackground::Instance().RenderGrassHelper();
#endif
}

#ifdef AET2_BLOOD_EFFECT
int CPythonSystem::GetBloodLevel()
{
	return MIN(MAX(m_Config.iBloodLevel,
		CPythonBackground::BLOOD_on),
		CPythonBackground::BLOOD_off);
}

void CPythonSystem::SetBloodLevel(unsigned int level)
{
	m_Config.iBloodLevel = MIN(MAX(level,
		CPythonBackground::BLOOD_on),
		CPythonBackground::BLOOD_off);
	ApplyBloodSettings();
}

void CPythonSystem::ApplyBloodSettings()
{
	CPythonBackground::Instance().SetBloodLevel(GetBloodLevel());
}
#endif

void CPythonSystem::Clear()
{
	SetInterfaceHandler(NULL);
}

CPythonSystem::CPythonSystem()
{
	StartupClientLog_Write("CPythonSystem ctor begin");
	memset(&m_Config, 0, sizeof(TConfig));

	m_poInterfaceHandler = NULL;

	SetDefaultConfig();
	StartupClientLog_Write("CPythonSystem after SetDefaultConfig");

	LoadConfig();
	StartupClientLog_Write("CPythonSystem after LoadConfig");

	ChangeSystem();
	StartupClientLog_Write("CPythonSystem after ChangeSystem");

	if (LoadInterfaceStatus())
		m_isInterfaceConfig = true;
	else
		m_isInterfaceConfig = false;
	StartupClientLog_Write("CPythonSystem ctor done");
}

CPythonSystem::~CPythonSystem()
{
	assert(m_poInterfaceHandler==NULL && "CPythonSystem MUST CLEAR!");
}

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
void CPythonSystem::SetObjectDistance(float fDist)
{
	if (fDist > MAP_OBJECT_DIST_MAX)
		fDist = MAP_OBJECT_DIST_MAX;
	if (fDist < MAP_OBJECT_DIST_MIN)
		fDist = MAP_OBJECT_DIST_MIN;
	m_Config.fobjectDist = fDist;
#if !defined(__BL_FOG_FIX__)
	m_Config.fFogDistance = fDist;
#endif
	CPythonBackground::Instance().SetViewDistanceSet(0, fDist);

#if defined(__BL_FOG_FIX__)
	if (IsFogEnvironment() && m_Config.fFogDistance < fDist)
	{
		float fFogDist = fDist;
		if (fFogDist > MAP_OBJECT_DIST_MAX)
			fFogDist = MAP_OBJECT_DIST_MAX;
		m_Config.fFogDistance = fFogDist;
		CPythonBackground::Instance().ApplyFogDensityFromSlider(fFogDist);
	}
#endif

	if (CPythonBackground::Instance().IsMapReady())
	{
		TPixelPosition kPPos;
		CPythonPlayer::Instance().NEW_GetMainActorPosition(&kPPos);
		CPythonBackground::Instance().PreloadAllObjects(kPPos.x, kPPos.y);
	}
}
#endif

#ifdef STONE_SCALE
float CPythonSystem::GetStoneScale()
{
	return m_Config.fStoneScale;
}

void CPythonSystem::SetStoneScale(float fScaleVal)
{
	m_Config.fStoneScale = fScaleVal;
}
#endif

#ifdef BOSS_SCALE_SYSTEM
void CPythonSystem::SetBossScale(float fScale)
{
	m_Config.m_fBossScale = fScale;
}

float CPythonSystem::GetBossScale()
{
	return m_Config.m_fBossScale;
}
#endif

#ifdef ENABLE_ANIMATION_SELECT
void CPythonSystem::SetAnimation(BYTE iFlag)
{
	m_Config.iAnimation = iFlag;
	AnimationDataWrite();
}

BYTE CPythonSystem::GetAnimation()
{
	return m_Config.iAnimation;
}

void CPythonSystem::AnimationDataWrite()
{
	switch (m_Config.iAnimation)
	{
		case 1: { m_strAnimations[0] = std::make_pair("cubicOut", 200); m_strAnimations[1] = std::make_pair("cubicOut", 200); break; }
		case 2: { m_strAnimations[0] = std::make_pair("cubicOut", 180); m_strAnimations[1] = std::make_pair("cubicOut", 180); break; }
		case 3: { m_strAnimations[0] = std::make_pair("exponentialIn", 50); m_strAnimations[1] = std::make_pair("exponentialOut", 50); break; }
		case 4: { m_strAnimations[0] = std::make_pair("elasticIn", 60); m_strAnimations[1] = std::make_pair("elasticOut", 160); break; }
		case 5: { m_strAnimations[0] = std::make_pair("backIn", 70); m_strAnimations[1] = std::make_pair("backOut", 170); break; }
		case 6: { m_strAnimations[0] = std::make_pair("cubicOut", 175); m_strAnimations[1] = std::make_pair("cubicOut", 175); break; }
		default: { m_strAnimations[0] = std::make_pair("cubicOut", 160); m_strAnimations[1] = std::make_pair("cubicOut", 160); break; }
	}
}

std::pair<std::string, float> CPythonSystem::GetCurrentAnimation(bool show)
{
	if (m_strAnimations[0].first.length() < 1 || m_strAnimations[1].first.length() < 1)
	{
		AnimationDataWrite();
	}
	return show ? m_strAnimations[1] : m_strAnimations[0];
}
#endif

#ifdef ENABLE_FONT_SELECT
void CPythonSystem::SetFontType(BYTE iFlag)
{
	m_Config.iFontSelected = iFlag;
}

BYTE CPythonSystem::GetFontType()
{
	if (m_Config.iFontSelected > 3)
		m_Config.iFontSelected = 0;
	return m_Config.iFontSelected;
}

void CPythonSystem::SetFontSize(BYTE iSize)
{
	m_Config.iFontSize = iSize;
}

BYTE CPythonSystem::GetFontSize()
{
	if (m_Config.iFontSize > 3)
		m_Config.iFontSize = 0;
	return m_Config.iFontSize;
}

void CPythonSystem::SetFontStyle(BYTE iStyle)
{
	m_Config.iFontStyle = iStyle;
}

BYTE CPythonSystem::GetFontStyle()
{
	if (m_Config.iFontStyle > 2)
		m_Config.iFontStyle = 0;
	return m_Config.iFontStyle;
}
#endif

#ifdef ENABLE_HIDE_HIGHLIGHT
bool CPythonSystem::IsHighlightShow()
{
	return m_Config.bShowHighlightEffect;
}

void CPythonSystem::SetHighlightShow(int value)
{
	m_Config.bShowHighlightEffect = value == 0 ? false : true;
}
#endif

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
#include "../eterlib/StateManager.h"
#include <dxgi.h>

static bool IsIntegratedDXGIAdapter(const DXGI_ADAPTER_DESC1& desc)
{
	if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
		return true;
	if (desc.VendorId == 0x1414)
		return true;

	char sz[128];
	WideCharToMultiByte(CP_ACP, 0, desc.Description, -1, sz, sizeof(sz), NULL, NULL);
	sz[sizeof(sz) - 1] = 0;

	if (strstr(sz, "Microsoft Basic"))
		return true;
	if (desc.VendorId == 0x8086)
	{
		if (strstr(sz, "Arc"))
			return false;
		return true;
	}
	if (strstr(sz, "Radeon(TM) Graphics") || strstr(sz, "Radeon Graphics"))
		return true;
	if (strstr(sz, "AMD Radeon(TM) Graphics"))
		return true;
	if (strstr(sz, "Vega") && strstr(sz, "Graphics"))
		return true;
	return false;
}

static bool EnumDXGIHardwareAdapter(UINT hwIndex, DXGI_ADAPTER_DESC1* pOut)
{
	IDXGIFactory1* pFactory = NULL;
	if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&pFactory)) || !pFactory)
		return false;

	UINT hw = 0;
	bool found = false;
	for (UINT iAdapter = 0; ; ++iAdapter)
	{
		IDXGIAdapter1* pAdapter = NULL;
		if (pFactory->EnumAdapters1(iAdapter, &pAdapter) == DXGI_ERROR_NOT_FOUND)
			break;

		DXGI_ADAPTER_DESC1 desc = {};
		pAdapter->GetDesc1(&desc);
		pAdapter->Release();
		if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
			continue;
		if (hw == hwIndex)
		{
			if (pOut)
				*pOut = desc;
			found = true;
			break;
		}
		++hw;
	}

	pFactory->Release();
	return found;
}

static UINT CountDXGIHardwareAdapters()
{
	IDXGIFactory1* pFactory = NULL;
	if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&pFactory)) || !pFactory)
		return 0;

	UINT hw = 0;
	for (UINT iAdapter = 0; ; ++iAdapter)
	{
		IDXGIAdapter1* pAdapter = NULL;
		if (pFactory->EnumAdapters1(iAdapter, &pAdapter) == DXGI_ERROR_NOT_FOUND)
			break;

		DXGI_ADAPTER_DESC1 desc = {};
		pAdapter->GetDesc1(&desc);
		pAdapter->Release();
		if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
			continue;
		++hw;
	}

	pFactory->Release();
	return hw;
}


UINT CPythonSystem::GetGPUAdapterCount()
{
	return CountDXGIHardwareAdapters();
}

bool CPythonSystem::GetGPUAdapterName(UINT index, char* szName, size_t nameLen)
{
	if (!szName || nameLen == 0)
		return false;

	szName[0] = '\0';

	DXGI_ADAPTER_DESC1 desc = {};
	if (!EnumDXGIHardwareAdapter(index, &desc))
		return false;
	WideCharToMultiByte(CP_ACP, 0, desc.Description, -1, szName, (int)nameLen, NULL, NULL);
	szName[nameLen - 1] = '\0';
	return true;
}

bool CPythonSystem::IsGPUAdapterIntegrated(UINT index)
{
	DXGI_ADAPTER_DESC1 desc = {};
	if (!EnumDXGIHardwareAdapter(index, &desc))
		return false;
	return IsIntegratedDXGIAdapter(desc);
}

UINT CPythonSystem::ResolveGPUAdapterIndex()
{
	const UINT count = CountDXGIHardwareAdapters();
	int dedicated = -1;
	int integrated = -1;

	for (UINT i = 0; i < count; ++i)
	{
		DXGI_ADAPTER_DESC1 desc = {};
		if (!EnumDXGIHardwareAdapter(i, &desc))
			continue;

		if (IsIntegratedDXGIAdapter(desc))
		{
			if (integrated < 0)
				integrated = (int)i;
		}
		else
		{
			if (dedicated < 0)
				dedicated = (int)i;
		}
	}

	if (m_Config.iGPUSelection == 1)
		return integrated >= 0 ? (UINT)integrated : 0;

	return dedicated >= 0 ? (UINT)dedicated : 0;
}

void CPythonSystem::SetVSync(bool bEnable)
{
	m_Config.bVSync = bEnable;
	CPythonApplication::Instance().SetVSync(bEnable);
	CPythonSystem::Instance().SaveConfig();
}

void CPythonSystem::SetSMAAEnable(BYTE v)
{
	m_Config.iSMAAEnable = v ? 1 : 0;
}


static DWORD AnisotropicLevelToMax(BYTE level)
{
	switch (level)
	{
	case 1: return 2;
	case 2: return 4;
	case 3: return 8;
	case 4: return 16;
	default: return 1;
	}
}

void CPythonSystem::ApplyMSAALive()
{
	CGraphicBase::SetMSAALevel(m_Config.iMSAALevel);
	if (CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().GetD3D11Device())
		CGraphicDevice::Instance().RecreateMSAAResources();
}

void CPythonSystem::ApplyAnisotropicFiltering()
{
	if (!SHADERMANAGER.IsInitialized())
		return;
	DWORD dwMax = AnisotropicLevelToMax(m_Config.iAnisotropicLevel);
	// Base filter used when anisotropic is OFF: 0=bilinear (mip point), 1=trilinear (mip linear).
	const DWORD dwMipFilter = (m_Config.iTextureFilter >= 1) ? FILTER_LINEAR : FILTER_POINT;
	DWORD minF = FILTER_LINEAR;
	DWORD magF = FILTER_LINEAR;
	DWORD mipF = dwMipFilter;
	if (dwMax > 1)
	{
		minF = FILTER_ANISOTROPIC;
		magF = FILTER_ANISOTROPIC;
		mipF = FILTER_LINEAR;
	}
	else
		dwMax = 1;

	// BindShader used to stomp these with hardcoded linear every draw — SetWorldTextureFiltering
	// is what BindShader actually reads for world geometry.
	SHADERMANAGER.SetWorldTextureFiltering(minF, magF, mipF, dwMax);

	// Keep slot state in sync for any code that still reads GetSamplerState.
	const UINT kSlots[] = { 0, 1, 6 };
	for (UINT si = 0; si < 3; ++si)
	{
		UINT i = kSlots[si];
		SHADERMANAGER.SetSamplerState(i, SAMPLER_MINFILTER, minF);
		SHADERMANAGER.SetSamplerState(i, SAMPLER_MAGFILTER, magF);
		SHADERMANAGER.SetSamplerState(i, SAMPLER_MIPFILTER, mipF);
		SHADERMANAGER.SetSamplerState(i, SAMPLER_MAXANISOTROPY, dwMax);
	}
	SHADERMANAGER.RestoreShadowComparisonSampler();
}

void CPythonSystem::ApplyAdvancedGraphicsSettings()
{
	ApplyAnisotropicFiltering();
	CPythonApplication::Instance().SetVSync(m_Config.bVSync);
	ApplyRuntimeGraphicsSettings();
#ifdef AETHERUM2_SYSTEM_GRAFIC
	LogGraphicsPresetDebug(m_Config, "ApplyAdvancedGraphicsSettings");
#endif
}

	void CPythonSystem::SetRenderPreset(BYTE preset)
	{
		if (preset > 2)
			preset = 2;

		m_Config.iRenderPreset = preset;

		if (preset == 0)
		{
			// Custom: keep current tweaks, only re-derive Frustum + save mode
			ApplyGraphicsEnabled();
			SaveConfig();
#ifdef AETHERUM2_SYSTEM_GRAFIC
			LogGraphicsPresetDebug(m_Config, "SetRenderPreset/Custom");
#endif
			return;
		}

		switch (preset)
		{
		case 1: // LOW — classic Metin2 path: cheap cookie, no postFX / modern water / grass
			// Target: same cost class as private-server classic clients (4-digit FPS on modern GPUs).
			m_Config.iMSAALevel = 0;
			// Keep readable character/item skins: mip-skip 1 (not 2) + mild aniso.
			// World cost still drops vs High; pc/item paths are also mip-skip exempt.
			m_Config.iAnisotropicLevel = 2; // 4x
			m_Config.iTextureQuality = 1; // med — was 0 (looked blocky on armor/cloth)
			m_Config.iSMAAEnable = 0;
			m_Config.iDoFEnable = 0;
			m_Config.bShadowLevel = 2; // SHADOW_GROUND_AND_SOLO — player cookie only
#ifdef ENABLE_ENTITY_OUTLINE
			m_Config.bEntityOutline = false;
#endif
			m_Config.fGrassEnable = 0.0f;
			m_Config.fGrassDensity = 0.0f;
			m_Config.bWaterShaderEnable = false;
			m_Config.bGlowLightingReflection = false;
			m_Config.fWaterWaveIntensity = 0.0f;
			m_Config.fWaterReflectEnable = 0.0f;
			m_Config.fWaterReflectOpacity = 0.0f;
			m_Config.bTerrainNormalMapEnable = false;
			m_Config.fTerrainNormalStrength = 0.0f;
			m_Config.fTerrainLightScale = 1.0f;
			if (m_Config.fSpecularLightPower < 0.01f)
				m_Config.fSpecularLightPower = 1.0f;
			m_Config.fShadowOpacity = 0.85f;
			m_Config.bBloomEnabled = false;
			m_Config.bGodRaysEnabled = false;
			m_Config.bSSAOEnabled = false;
			m_Config.fPuddleEnable = 0.0f;
			m_Config.fEnvWindStrength = 0.0f;
			m_Config.fTreeWindMultiplier = 0.0f;
			// Identity color grade — otherwise HasColorGrade keeps a full-screen composite alive.
			m_Config.fColorBrightness = 0.0f;
			m_Config.fColorContrast = 1.0f;
			m_Config.fColorSaturation = 1.0f;
			m_Config.fColorHue = 0.0f;
			m_Config.fColorVibrance = 1.0f;
			m_Config.fColorSharpness = 0.0f;
			// Do NOT force FPS/VSync — efficiency comes from skipping passes, not capping.
#ifdef AETHERUM2_SYSTEM_GRAFIC
			m_Config.bGraphicsEnabled = true;
#endif
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
			m_Config.fobjectDist = MAP_OBJECT_DIST_DEFAULT;
#endif
			break;
		case 2: // HIGH — rich look at native res; FPS comes from cheaper passes
			m_Config.iMSAALevel = 0;
			m_Config.iAnisotropicLevel = 4; // 16x
			m_Config.iTextureQuality = 2;
			m_Config.iTextureFilter = 1;
			m_Config.bShadowLevel = 4;
#ifdef ENABLE_ENTITY_OUTLINE
			m_Config.bEntityOutline = true;
#endif
#ifdef ENABLE_GRAPHIC_ON_OFF
			m_Config.iEffectLevel = 0;
#endif
			m_Config.fGrassEnable = 1.0f;
			m_Config.fGrassDensity = 0.92f;
			m_Config.fGrassHeight = 1.0f;
			m_Config.fGrassViewDistance = 18000.0f;
			m_Config.bWaterShaderEnable = true;
			m_Config.bGlowLightingReflection = true;
			m_Config.fWaterWaveIntensity = 1.25f;
			m_Config.fWaterReflectEnable = 1.0f;
			m_Config.fWaterReflectOpacity = 0.90f;
			m_Config.bTerrainNormalMapEnable = true;
			m_Config.fTreeNormalStrength = 1.0f;
			m_Config.fTerrainNormalStrength = 1.20f;
			m_Config.fTerrainLightScale = 1.05f;
			m_Config.fSpecularLightPower = 1.60f;
			m_Config.fShadowOpacity = 0.58f;
			m_Config.bBloomEnabled = true;
			m_Config.fBloomIntensity = 0.18f;
			m_Config.bGodRaysEnabled = true;
			m_Config.fGodRaysIntensity = 0.32f;
			m_Config.bSSAOEnabled = false;
			m_Config.fSSAOIntensity = 1.0f;
			m_Config.fPuddleEnable = 1.0f;
			m_Config.fPuddleReflectOpacity = 0.90f;
			m_Config.fEnvWindStrength = 0.25f;
			m_Config.fTreeWindMultiplier = 1.0f;
			m_Config.iSMAAEnable = 1;
#ifdef AETHERUM2_SYSTEM_GRAFIC
			m_Config.bGraphicsEnabled = true;
#endif
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
			m_Config.fobjectDist = MAP_OBJECT_DIST_DEFAULT;
#endif
			break;
		}

	// Frustum first, then map shadow flags — SetShadowLevel used to Refresh while
	// Frustum was still on the previous preset (High CSM looked like Low cookie).
#ifdef AETHERUM2_SYSTEM_GRAFIC
	ApplyGraphicsEnabled();
#endif
	ApplyGrassSettings();
	SetShadowLevel(m_Config.bShadowLevel);
	ApplyAdvancedGraphicsSettings();
#ifdef AETHERUM2_SYSTEM_GRAFIC
	ApplyGraphicsEnabled();
	if (CPythonBackground::Instance().IsMapReady())
		CPythonBackground::Instance().GetMapOutdoorRef().InvalidateTreeCookie();
#endif
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	SetObjectDistance(m_Config.fobjectDist);
#endif
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	SetTargetFps(m_Config.iTargetFps);
#endif
#ifdef AET2_GRASS_GPU
	if (m_Config.fGrassEnable < 0.5f && CPythonBackground::Instance().IsMapReady())
		CPythonBackground::Instance().GetMapOutdoorRef().ReleaseGrass();
#endif
	SaveConfig();
#ifdef AETHERUM2_SYSTEM_GRAFIC
	LogGraphicsPresetDebug(m_Config, "SetRenderPreset");
#endif
}
#endif

