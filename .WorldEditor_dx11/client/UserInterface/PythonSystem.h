#pragma once

// GameLib includes this without Python.h — forward-declare only when Python isn't loaded yet.
#ifndef PyObject_HEAD
#ifdef __cplusplus
extern "C" {
#endif
struct _object;
typedef struct _object PyObject;
#ifdef __cplusplus
}
#endif
#endif

class CPythonSystem : public CSingleton<CPythonSystem>
{
	public:
		enum EWindow
		{
			WINDOW_STATUS,
			WINDOW_INVENTORY,
			WINDOW_ABILITY,
			WINDOW_SOCIETY,
			WINDOW_JOURNAL,
			WINDOW_COMMAND,

			WINDOW_QUICK,
			WINDOW_GAUGE,
			WINDOW_MINIMAP,
			WINDOW_CHAT,

			WINDOW_MAX_NUM,
		};

		enum InventorySelectState
		{
			INVENTORY_NORMAL,
			INVENTORY_FIRST,
			INVENTORY_SECOND,
		};

		enum
		{
			FREQUENCY_MAX_NUM  = 30,
			RESOLUTION_MAX_NUM = 100
		};

		typedef struct SResolution
		{
			DWORD	width;
			DWORD	height;
			DWORD	bpp;		// bits per pixel (high-color = 16bpp, true-color = 32bpp)

			DWORD	frequency[20];
			BYTE	frequency_count;
		} TResolution;

		typedef struct SWindowStatus
		{
			int		isVisible;
			int		isMinimized;

			int		ixPosition;
			int		iyPosition;
			int		iHeight;
		} TWindowStatus;

		typedef struct SConfig
		{
			DWORD			width;
			DWORD			height;
			DWORD			bpp;
			DWORD			frequency;

			bool			is_software_cursor;
			bool			is_object_culling;
			int				iDistance;

			FLOAT			music_volume;
			BYTE			voice_volume;

			int				gamma;

			int				isSaveID;
			char			SaveID[20];

			bool			bWindowed;
			bool			bDecompressDDS;
			bool			bNoSoundCard;
			bool			bUseDefaultIME;
			BYTE			bSoftwareTiling;
			bool			bViewChat;
#ifdef ENABLE_WINDOW_RESIZE
			// Last windowed client size (separate from WIDTH/HEIGHT = resize max / display res)
			DWORD			windowClientWidth;
			DWORD			windowClientHeight;
#endif
			bool			bViewDropInfo;
			bool			bAlwaysShowName;
			bool			bShowDamage;
			bool			bShowSalesText;
			bool			bShowOutline;
			bool			bFogEnvironment;
			float			fFogDistance;
			bool			bNightEnvironment;
			bool			bSnowingEnvironment;
			bool			bSnowTerrainTexture;
			BYTE			bShadowLevel;
			float			iFOVLevel;
			float			fScaleDamage;
#ifdef ENABLE_UI_SCALE
			float			fUIScale;
#endif
			BYTE			bInventoryChange;

#ifdef ENABLE_SELECT_DAMAGE_TYPE
			BYTE			iDamageType;			// 0=normal, 1=dotted, 2=with letters (K,M,B,T)
			BYTE			bDamageRenewal;			// 0=old design, 1=new design
#endif
#ifdef ENABLE_DAMAGE_TARGET_MODE
			BYTE			bDamageTargetMode;		// 0=selected target only, 1=all targets hit
#endif

#ifdef ENABLE_LOADING_WINDOW_RENEWAL
			bool			bAnimatedLoading;		// false=static bg.png, true=animated loading
#endif

#ifdef ENABLE_HIDE_TOOLTIP_EMOJI
			bool			bEmojiStatus;			// true=show emojis, false=hide emojis
#endif

#ifdef ENABLE_EVENT_MANAGER
			bool			bEventIconShow;			// true=show event icon, false=hide event icon
#endif

#ifdef ENABLE_ANIMATION_SELECT
			BYTE			iAnimation;				// Window animation type (0=off, 1-7=types)
#endif

#ifdef ENABLE_HIDE_HIGHLIGHT
			bool			bShowHighlightEffect;	// true=show highlight on new items, false=hide
#endif

#ifdef ENABLE_ENTITY_OUTLINE
			bool			bEntityOutline;			// true=show entity outline, false=hide
#endif

#ifdef WJ_SHOW_MOB_INFO
#ifdef ENABLE_SHOW_MOBAIFLAG
			bool			bShowMobAIFlag;
#endif
#ifdef ENABLE_SHOW_MOBLEVEL
			bool			bShowMobLevel;
#endif
#endif

#if defined(ENABLE_IKASHOP_RENEWAL) && defined(EXTEND_IKASHOP_PRO)
			float			shopRangeView;
#endif

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
			bool			questLetter;
			bool			countryFlag;
			bool			affectIcons;
#endif

#ifdef ENABLE_GRAPHIC_ON_OFF
			BYTE			iEffectLevel;
			bool			bPetStatus;
			bool			bMountStatus;
			bool			bNpcStatus;
			bool			bShopRender;
#endif

#ifdef AETHERUM2_SYSTEM_GRAFIC
			bool			bGraphicsEnabled;	// true = full custom graphics (ON), false = classic (OFF)
#endif

#ifdef ENABLE_DISCORD_STUFF
			bool			bMessage;
#endif

#ifdef ENABLE_TRACK_WINDOW
			bool			bDungeonTrack;
			bool			bBossTrack;
#endif

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
			float			fobjectDist;
#endif

#ifdef STONE_SCALE
			float			fStoneScale;
#endif
#ifdef BOSS_SCALE_SYSTEM
			float			m_fBossScale;
#endif
#ifdef ENABLE_RAINBOW_WEAPON_TRACE
			bool			bWeaponTraceRainbow;
#endif
			// Skybox Selection
			int				iSkyboxIndex;

			// Sky-Modus (0..7 existing, 8=Starry, 9=Cosmos Rebuilt, 10=Ice Rebuilt)
			int				iSkyModus;

#ifdef ENABLE_SETTING_COLOR
			// Color Settings (Colorizare)
			float			fColorBrightness;	// -0.2 to 0.2, default 0.0
			float			fColorSaturation;	// 0.0 to 2.0, default 1.0
			float			fColorContrast;		// 0.5 to 1.5, default 1.0
			float			fColorHue;			// -180 to 180, default 0.0
			float			fColorVibrance;		// 0.0 to 2.0, default 1.0
			float			fColorSharpness;		// 0.0 to 2.0, default 0.0
#endif

			// Wind Settings
			float			fEnvWindStrength;		// 0.0 to 1.0, default 0.2 (base wind)
			float			fTreeWindMultiplier;		// 0.0 to 2.0, default 1.0 (tree response)

			bool			bWaterShaderEnable;			// water.fx ON/OFF (WATER_SHADER_ENABLE)
			bool			bGlowLightingReflection;	// skill glow on terrain (GLOW_LIGHTING_REFLECTION)
			bool			bTerrainNormalMapEnable;	// terrain tile _n.dds ON/OFF (TERRAIN_NORMAL_MAP_ENABLE)
			float			fTreeNormalStrength;
			float			fTerrainNormalStrength;		// 0.5..1.5 relief strength (TERRAIN_NORMAL_MAP_STRENGTH)
			float			fTerrainLightScale;			// 0.5..1.5 ground light intensity (TERRAIN_LIGHT_INTENSITY)
			float			fSpecularLightPower;		// 0.0..2.0 terrain specular sheen (SPECULAR_LIGHT_POWER)
			float			fShadowOpacity;				// 0.0..1.0 terrain cascade shadow strength (SHADOW_OPACITY)
			float			fLeafShadowOpacity;			// 0.0..1.0 canopy shaded-leaf darkness (LEAF_SHADOW_OPACITY)
			float			fPuddleReflectOpacity;		// 0.0..1.0 puddle reflection opacity (PUDDLE_REFLECT_OPACITY)
			float			fPuddleEnable;				// 0/1 puddle on/off (PUDDLE_ENABLE)
			float			fWaterReflectOpacity;		// 0.0..1.0 water reflection opacity (WATER_REFLECT_OPACITY)
			float			fWaterReflectEnable;		// 0/1 water reflection on/off (WATER_REFLECT_ENABLE)
			float			fWaterWaveIntensity;		// 0.5..2.0 wave height scale (WATER_WAVE_INTENSITY)
			float			fWaterColorContrast;		// 0.5..1.5 water color contrast (WATER_COLOR_CONTRAST)
			float			fWaterColorTint;			// 0..1 blue tint on water (WATER_COLOR_TINT)
			float			fGrassDensity;				// 0.0..1.0 grass placement density
			float			fGrassViewDistance;			// 2000..25600 grass view radius (= object view)
			float			fGrassHeight;				// 0.0..1.0 height slider (0=low/buried, 1=high)
			float			fGrassEnable;				// 0/1 grass on/off
			bool			bBloomEnabled;
			float			fBloomIntensity;
			bool			bGodRaysEnabled;
			float			fGodRaysIntensity;
			bool			bSSAOEnabled;
			float			fSSAOIntensity;
#ifdef AET2_BLOOD_EFFECT
			int				iBloodLevel;				// BLOOD_on/BLOOD_off
#endif
			bool			bUseShaderCache;			// compile .fx to shadercache/*.fxo on disk

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
			BYTE			iMSAALevel;				// 0=off, 1=2x, 2=4x, 3=8x
			BYTE			iSMAAEnable;			// 0=off, 1=on (shader post-process AA)
			BYTE			iDoFEnable;				// 0=off, 1=on (depth of field)
			float			fDoFDensity;			// 0..1 blur density (maxBlur / start)
			BYTE			iGPUSelection;			// 0=dedicated auto, 1=integrated auto
			bool			bVSync;
			BYTE			iAnisotropicLevel;		// 0=off, 1=2x, 2=4x, 3=8x, 4=16x
			BYTE			iTextureFilter;			// base filter when aniso off: 0=bilinear, 1=trilinear
			BYTE			iTextureQuality;		// 0=low, 1=medium, 2=high
			BYTE			iRenderPreset;			// 0=custom, 1=low, 2=high
#endif

#ifdef ENABLE_FONT_SELECT
			BYTE			iFontSelected;			// 0=Tahoma, 1=Arial, 2=Tahoma Big, 3=Verdana
			BYTE			iFontSize;				// 0=12, 1=14, 2=16, 3=18
			BYTE			iFontStyle;				// 0=Normal, 1=Bold, 2=Italic
#endif

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
			int				iTargetFps;				// 0=unlimited, else 30/60/.../240
#endif

#ifdef ENABLE_DROPINFO_REWORK
			BYTE			bDropInfomation;
			bool			bGoldInfomation;
#endif
		} TConfig;

	public:
		CPythonSystem();
		virtual ~CPythonSystem();

		void Clear();
		void SetInterfaceHandler(PyObject * poHandler);
		void DestroyInterfaceHandler();

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		float							GetObjectDistance() { return m_Config.fobjectDist; }
		void							SetObjectDistance(float fDist);
#endif

		// Config
		void							SetDefaultConfig();
		bool							LoadConfig();
		bool							SaveConfig();
		void							ApplyConfig();
		void							SetConfig(TConfig * set_config);
		TConfig *						GetConfig();
		void							ChangeSystem();

		float							GetScaleDamage() { return m_Config.fScaleDamage; }
		void							SetScaleDamage(float fScale) { m_Config.fScaleDamage = fScale; }

#ifdef ENABLE_SELECT_DAMAGE_TYPE
		void							SetDamageType(BYTE iFlag) { m_Config.iDamageType = iFlag; }
		BYTE							GetDamageType() { return m_Config.iDamageType; }
		void							SetDamageTypeRenewal(BYTE iFlag) { m_Config.bDamageRenewal = iFlag; }
		BYTE							GetDamageTypeRenewal() { return m_Config.bDamageRenewal; }
#endif
#ifdef ENABLE_DAMAGE_TARGET_MODE
		void							SetDamageTargetMode(BYTE bMode) { m_Config.bDamageTargetMode = bMode > 0 ? 1 : 0; }
		BYTE							GetDamageTargetMode() { return m_Config.bDamageTargetMode; }
		bool							IsDamageTargetMultiple() { return m_Config.bDamageTargetMode != 0; }
#endif

#ifdef ENABLE_LOADING_WINDOW_RENEWAL
		void							SetLoadingWindowType(bool bAnimated) { m_Config.bAnimatedLoading = bAnimated; }
		bool							IsLoadingAnimated() { return m_Config.bAnimatedLoading; }
#endif
#ifdef ENABLE_HIDE_TOOLTIP_EMOJI
		void								SetEmojiStatus(bool bStatus) { m_Config.bEmojiStatus = bStatus; }
		bool								GetEmojiStatus() { return m_Config.bEmojiStatus; }
#endif

#ifdef ENABLE_EVENT_MANAGER
		void								SetEventIconShow(bool bShow) { m_Config.bEventIconShow = bShow; }
		bool								IsEventIconShow() { return m_Config.bEventIconShow; }
#endif
		// Skybox Selection
		int								GetSkyboxIndex() { return m_Config.iSkyboxIndex; }
		void							SetSkyboxIndex(int iIndex) { m_Config.iSkyboxIndex = iIndex; }

		int								GetSkyModus() { return m_Config.iSkyModus; }
		void							SetSkyModus(int iMode) { m_Config.iSkyModus = iMode; }
#ifdef ENABLE_FONT_SELECT
		// Font Selection
		void								SetFontType(BYTE iFlag);
		BYTE								GetFontType();
		void								SetFontSize(BYTE iSize);
		BYTE								GetFontSize();
		void								SetFontStyle(BYTE iStyle);
		BYTE								GetFontStyle();
#endif
		// Interface
		bool							LoadInterfaceStatus();
		void							SaveInterfaceStatus();
		bool							isInterfaceConfig();
		const TWindowStatus &			GetWindowStatusReference(int iIndex);

		DWORD							GetWidth();
		DWORD							GetHeight();
		DWORD							GetBPP();

		DWORD							GetFrequency();
		bool							IsSoftwareCursor();
		bool							IsWindowed();
		void							SetWindowed(bool bFlag);
#ifdef ENABLE_WINDOW_RESIZE
		DWORD							GetWindowClientWidth() const { return m_Config.windowClientWidth; }
		DWORD							GetWindowClientHeight() const { return m_Config.windowClientHeight; }
		void							SetWindowClientSize(DWORD width, DWORD height);
#endif
		bool							IsViewChat();
		bool							IsAlwaysShowName();
		bool							IsShowDamage();
		bool							IsShowSalesText();
		bool							IsUseDefaultIME();
		bool							IsNoSoundCard();
		bool							IsAutoTiling();
		bool							IsSoftwareTiling();
		void							SetSoftwareTiling(bool isEnable);
		void							SetViewChatFlag(int iFlag);
		bool							IsViewDropInfo();
		void							SetViewDropInfo(int iFlag);
		void							SetAlwaysShowNameFlag(int iFlag);
		void							SetShowDamageFlag(int iFlag);
		void							SetShowSalesTextFlag(int iFlag);

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		int								GetTargetFps() const { return m_Config.iTargetFps; }
		void							SetTargetFps(int fps);
#endif

#ifdef ENABLE_DROPINFO_REWORK
		BYTE							GetDropInfomation() const { return m_Config.bDropInfomation; }
		void							SetDropInfomation(BYTE iFlag) { m_Config.bDropInfomation = iFlag; }
		bool							IsShowYang() const { return m_Config.bGoldInfomation; }
		void							SetShowYang(bool iFlag) { m_Config.bGoldInfomation = iFlag; }
#endif

		BYTE							GetInventoryChange() { return m_Config.bInventoryChange; }
		void							SetInventoryChange(BYTE iLevel) { m_Config.bInventoryChange = iLevel; }

		bool IsShowOutline() const
		{
			return m_Config.bShowOutline;
		}

#ifdef ENABLE_GRAPHIC_ON_OFF
		BYTE							GetEffectLevel() { return m_Config.iEffectLevel; }
		void							SetEffectLevel(BYTE iLevel) { m_Config.iEffectLevel = iLevel; }

		bool							GetPetRender() { return m_Config.bPetStatus; }
		void							SetPetRender(bool bStatus) { m_Config.bPetStatus = bStatus; }

		bool							GetMountRender() { return m_Config.bMountStatus; }
		void							SetMountRender(bool bStatus) { m_Config.bMountStatus = bStatus; }

		bool							GetShopNameStatus() { return m_Config.bNpcStatus; }
		void							SetShopNameStatus(bool bStatus) { m_Config.bNpcStatus = bStatus; }

		bool							GetShopRender() { return m_Config.bShopRender; }
		void							SetShopRender(bool bStatus) { m_Config.bShopRender = bStatus; }
#endif

		void							ApplyGraphicsEnabled();
#ifdef AETHERUM2_SYSTEM_GRAFIC
		bool							IsGraphicsEnabled() const { return m_Config.bGraphicsEnabled; }
		void							SetGraphicsEnabled(bool bEnable);
		void							EnsureGraphicsFrustumSynced();
#endif

		void SetFogEnvironment(const bool bFlag);
		bool IsFogEnvironment() const;

		void SetFogDistance(const float fDist);
		float GetFogDistance() const;
#if defined(__BL_FOG_FIX__)
		void ApplyFogDensityFromConfig();
#endif

		void SetNightEnvironment(const bool bFlag);
		bool IsNightEnvironment() const;

		void SetSnowingEnvironment(const bool bFlag);
		bool IsSnowingEnvironment() const;

		void SetSnowTerrainTexture(const bool bFlag);
		bool IsSnowTerrainTexture() const;

		BYTE GetShadowLevel() const;
		bool SetShadowLevel(const BYTE bLevel);

#ifdef ENABLE_TRACK_WINDOW
		bool							GetDungeonTrack() { return m_Config.bDungeonTrack; }
		void							SetDungeonTrack(bool flag) { m_Config.bDungeonTrack = flag; }

		bool							GetBossTrack() { return m_Config.bBossTrack; }
		void							SetBossTrack(bool flag) { m_Config.bBossTrack = flag; }
#endif

#ifdef ENABLE_ANIMATION_SELECT
		void							SetAnimation(BYTE iFlag);
		BYTE							GetAnimation();
		void							AnimationDataWrite();
		std::pair<std::string, float>	GetCurrentAnimation(bool show);
		std::pair<std::string, float>	m_strAnimations[2];
#endif

#ifdef ENABLE_HIDE_HIGHLIGHT
		bool							IsHighlightShow();
		void							SetHighlightShow(int value);
#endif

#ifdef ENABLE_ENTITY_OUTLINE
		bool							IsEntityOutline() const { return m_Config.bEntityOutline; }
		void							SetEntityOutlineFlag(const bool bShow) { m_Config.bEntityOutline = bShow; }
#endif

		float                           GetFOVLevel() { return  m_Config.iFOVLevel; }
		void                            SetFOVLevel(const float fFOV) { m_Config.iFOVLevel = fMINMAX(30.0f, fFOV, 100.0f); }

#ifdef ENABLE_UI_SCALE
		float                           GetUIScale() { return m_Config.fUIScale; }
		void                            SetUIScale(const float fScale) { m_Config.fUIScale = fMINMAX(1.0f, fScale, 1.5f); }
#endif

		void SetShowOutlineFlag(const bool bShow)
		{
			m_Config.bShowOutline = bShow;
		}

#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
		bool							IsShowMobAIFlag();
		void							SetShowMobAIFlagFlag(int iFlag);
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
		bool							IsShowMobLevel();
		void							SetShowMobLevelFlag(int iFlag);
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
#ifdef EXTEND_IKASHOP_PRO
		void							SetShopRangeView(float distance) { m_Config.shopRangeView = MINMAX(600.0f, distance, 5000.f); }
		float							GetShopRangeView() const {return m_Config.shopRangeView;}
#endif
#endif

		// Window
		void							SaveWindowStatus(int iIndex, int iVisible, int iMinimized, int ix, int iy, int iHeight);

		// SaveID
		int								IsSaveID();
		const char *					GetSaveID();
		void							SetSaveID(int iValue, const char * c_szSaveID);

		/// Display
		void							GetDisplaySettings();

		int								GetResolutionCount();
		int								GetFrequencyCount(int index);
		bool							GetResolution(int index, OUT DWORD *width, OUT DWORD *height, OUT DWORD *bpp);
		bool							GetFrequency(int index, int freq_index, OUT DWORD *frequncy);
		int								GetResolutionIndex(DWORD width, DWORD height, DWORD bpp);
		int								GetFrequencyIndex(int res_index, DWORD frequency);
		bool							isViewCulling();

		// Sound
		float							GetMusicVolume();
		int								GetSoundVolume();
		void							SetMusicVolume(float fVolume);
		void							SetSoundVolumef(float fVolume);

		int								GetDistance();

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		void							SetQuestLetter(bool flag) { m_Config.questLetter = flag; }
		bool							GetQuestLetter() { return m_Config.questLetter; }
		void							SetCountryFlag(bool flag) { m_Config.countryFlag = flag; }
		bool							GetCountryFlag() { return m_Config.countryFlag; }
		void							SetAffectIcons(bool flag) { m_Config.affectIcons = flag; }
		bool							GetAffectIcons() { return m_Config.affectIcons; }
#endif

#ifdef ENABLE_DISCORD_STUFF
		bool							GetStuffMessage() { return m_Config.bMessage; }
		void							SetStuffMessage(bool flag) { m_Config.bMessage = flag; }
#endif

	protected:
		TResolution						m_ResolutionList[RESOLUTION_MAX_NUM];
		int								m_ResolutionCount;

		TConfig							m_Config;
		TConfig							m_OldConfig;

		bool							m_isInterfaceConfig;
		PyObject *						m_poInterfaceHandler;
		TWindowStatus					m_WindowStatus[WINDOW_MAX_NUM];

#ifdef STONE_SCALE
	public:
		float GetStoneScale();
		void  SetStoneScale(float fScaleVal);
#endif

#ifdef BOSS_SCALE_SYSTEM
	public:
		void SetBossScale(float fScale);
		float GetBossScale();
#endif

#ifdef ENABLE_RAINBOW_WEAPON_TRACE
	public:
		bool IsWeaponTraceRainbow() { return m_Config.bWeaponTraceRainbow; }
		void SetWeaponTraceRainbow(bool bFlag) { m_Config.bWeaponTraceRainbow = bFlag; }
#endif

	public:
		// Wind Settings Get/Set
		float GetEnvWindStrength() { return m_Config.fEnvWindStrength; }
		void SetEnvWindStrength(float fValue) { m_Config.fEnvWindStrength = fMINMAX(0.0f, fValue, 1.0f); }
		float GetTreeWindMultiplier() { return m_Config.fTreeWindMultiplier; }
		void SetTreeWindMultiplier(float fValue) { m_Config.fTreeWindMultiplier = fMINMAX(0.0f, fValue, 2.0f); }
		void ApplyWindStrength();

		bool GetWaterShaderEnable() { return m_Config.bWaterShaderEnable; }
		void SetWaterShaderEnable(bool bEnable);

		bool GetGlowLightingReflection() { return m_Config.bGlowLightingReflection; }
		void SetGlowLightingReflection(bool bEnable);

		bool GetShaderCacheEnable() const { return m_Config.bUseShaderCache; }
		void SetShaderCacheEnable(bool bEnable) { m_Config.bUseShaderCache = bEnable; }

		bool GetTerrainNormalMapEnable() { return m_Config.bTerrainNormalMapEnable; }
		void SetTerrainNormalMapEnable(bool bEnable);
		float GetTerrainNormalStrength() { return m_Config.fTerrainNormalStrength; }
		void SetTerrainNormalStrength(float fStrength);
		float GetTreeNormalStrength() const { return m_Config.fTreeNormalStrength; }
		void SetTreeNormalStrength(float strength);
		float GetTerrainLightScale() { return m_Config.fTerrainLightScale; }
		void SetTerrainLightScale(float fScale);
		float GetSpecularLightPower() { return m_Config.fSpecularLightPower; }
		void SetSpecularLightPower(float fPower);
		float GetShadowOpacity() { return m_Config.fShadowOpacity; }
		void SetShadowOpacity(float fOpacity);
		float GetLeafShadowOpacity() { return m_Config.fLeafShadowOpacity; }
		void SetLeafShadowOpacity(float fOpacity);
		float GetPuddleReflectOpacity() { return m_Config.fPuddleReflectOpacity; }
		void SetPuddleReflectOpacity(float fOpacity);
		float GetPuddleEnable() { return m_Config.fPuddleEnable; }
		void SetPuddleEnable(float fEnable);
		float GetWaterReflectOpacity() { return m_Config.fWaterReflectOpacity; }
		void SetWaterReflectOpacity(float fOpacity);
		float GetWaterReflectEnable() { return m_Config.fWaterReflectEnable; }
		void SetWaterReflectEnable(float fEnable);
		float GetWaterWaveIntensity() { return m_Config.fWaterWaveIntensity; }
		void SetWaterWaveIntensity(float fIntensity);
		float GetWaterColorContrast() { return m_Config.fWaterColorContrast; }
		void SetWaterColorContrast(float fContrast);
		float GetWaterColorTint() { return m_Config.fWaterColorTint; }
		void SetWaterColorTint(float fTint);
		float GetGrassDensity() { return m_Config.fGrassDensity; }
		void SetGrassDensity(float fDensity);
		float GetGrassViewDistance() { return m_Config.fGrassViewDistance; }
		void SetGrassViewDistance(float fDistance);
		float GetGrassHeight() { return m_Config.fGrassHeight; }
		void SetGrassHeight(float fHeight);
		float GetGrassEnable() { return m_Config.fGrassEnable; }
		void SetGrassEnable(float fEnable);
		void ApplyGrassSettings();
		// Relogin / SetGamePhase: same end-state as Low→High grass toggle.
		void ForceGrassRebuildOnEnter();
		void ApplyRuntimeGraphicsSettings();
		bool GetBloomEnabled() { return m_Config.bBloomEnabled; }
		void SetBloomEnabled(bool bEnable);
		float GetBloomIntensity() { return m_Config.fBloomIntensity; }
		void SetBloomIntensity(float fIntensity);
		bool GetGodRaysEnabled() { return m_Config.bGodRaysEnabled; }
		void SetGodRaysEnabled(bool bEnable);
		float GetGodRaysIntensity() { return m_Config.fGodRaysIntensity; }
		void SetGodRaysIntensity(float fIntensity);
		bool GetSSAOEnabled() { return m_Config.bSSAOEnabled; }
		void SetSSAOEnabled(bool bEnable);
		float GetSSAOIntensity() { return m_Config.fSSAOIntensity; }
		void SetSSAOIntensity(float fIntensity);

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		BYTE GetMSAALevel() const { return m_Config.iMSAALevel; }
		void SetMSAALevel(BYTE level) { m_Config.iMSAALevel = level > 3 ? 3 : level; }
		void ApplyMSAALive(); // force RecreateMSAAResources from current config level
		BYTE GetSMAAEnable() const { return m_Config.iSMAAEnable; }
		void SetSMAAEnable(BYTE v);
		BYTE GetDoFEnable() const { return m_Config.iDoFEnable; }      // 0=off, 1=on
		void SetDoFEnable(BYTE v) { m_Config.iDoFEnable = v ? 1 : 0; }
		float GetDoFDensity() const { return m_Config.fDoFDensity; }
		void SetDoFDensity(float v);
		BYTE GetGPUSelection() const { return m_Config.iGPUSelection; }
		void SetGPUSelection(BYTE sel) { m_Config.iGPUSelection = sel > 1 ? 1 : sel; }
		bool IsVSync() const { return m_Config.bVSync; }
		void SetVSync(bool bEnable);
		BYTE GetAnisotropicLevel() const { return m_Config.iAnisotropicLevel; }
		void SetAnisotropicLevel(BYTE level) { m_Config.iAnisotropicLevel = level > 4 ? 4 : level; }
		BYTE GetTextureFilter() const { return m_Config.iTextureFilter; }
		void SetTextureFilter(BYTE v) { m_Config.iTextureFilter = v > 1 ? 1 : v; }
		BYTE GetTextureQuality() const { return m_Config.iTextureQuality; }
		void SetTextureQuality(BYTE level)
		{
			m_Config.iTextureQuality = level > 2 ? 2 : level;
			ApplyRuntimeGraphicsSettings();
		}
		BYTE GetRenderPreset() const { return m_Config.iRenderPreset; }
		void SetRenderPreset(BYTE preset);
		UINT GetGPUAdapterCount();
		bool GetGPUAdapterName(UINT index, char* szName, size_t nameLen);
		bool IsGPUAdapterIntegrated(UINT index);
		UINT ResolveGPUAdapterIndex();
		void ApplyAnisotropicFiltering();
		void ApplyAdvancedGraphicsSettings();
#endif

#ifdef AET2_BLOOD_EFFECT
		int GetBloodLevel();
		void SetBloodLevel(unsigned int level);
		void ApplyBloodSettings();
#endif

#ifdef ENABLE_SETTING_COLOR
	public:
		// Color Settings Get/Set
		float GetColorBrightness() { return m_Config.fColorBrightness; }
		void SetColorBrightness(float fValue) { m_Config.fColorBrightness = fMINMAX(-0.2f, fValue, 0.2f); ApplyRuntimeGraphicsSettings(); }
		float GetColorSaturation() { return m_Config.fColorSaturation; }
		void SetColorSaturation(float fValue) { m_Config.fColorSaturation = fMINMAX(0.0f, fValue, 2.0f); ApplyRuntimeGraphicsSettings(); }
		float GetColorContrast() { return m_Config.fColorContrast; }
		void SetColorContrast(float fValue) { m_Config.fColorContrast = fMINMAX(0.5f, fValue, 1.5f); ApplyRuntimeGraphicsSettings(); }
		float GetColorHue() { return m_Config.fColorHue; }
		void SetColorHue(float fValue) { m_Config.fColorHue = fMINMAX(-180.0f, fValue, 180.0f); ApplyRuntimeGraphicsSettings(); }
		float GetColorVibrance() { return m_Config.fColorVibrance; }
		void SetColorVibrance(float fValue) { m_Config.fColorVibrance = fMINMAX(0.0f, fValue, 2.0f); ApplyRuntimeGraphicsSettings(); }
		float GetColorSharpness() { return m_Config.fColorSharpness; }
		void SetColorSharpness(float fValue) { m_Config.fColorSharpness = fMINMAX(0.0f, fValue, 2.0f); ApplyRuntimeGraphicsSettings(); }
#endif
};
