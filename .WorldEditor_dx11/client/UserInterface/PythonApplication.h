#pragma once
#include "../EterBase/Timer.h"
#include "../eterLib/MSApplication.h"
#include "../eterLib/Input.h"
#include "../eterLib/Profiler.h"
#include "../eterLib/GrpDevice.h"
#include "../eterLib/NetDevice.h"
#include "../eterLib/GrpLightManager.h"
#include "../EffectLib/EffectManager.h"
#include "../gamelib/RaceManager.h"
#ifdef ENABLE_IKASHOP_RENEWAL
#include "PythonIkarusShop.h"
#endif
#include "../gamelib/ItemManager.h"
#include "../gamelib/FlyingObjectManager.h"
#include "../gamelib/GameEventManager.h"
#include "../AudioLib/SoundManager.h"

#include "PythonEventManager.h"
#include "PythonPlayer.h"
#include "PythonNonPlayer.h"
#include "PythonMiniMap.h"
#ifdef ENABLE_PATH_FINDING
#include "PythonPathFinding.h"
#endif
#include "PythonIME.h"
#include "PythonItem.h"
#include "PythonShop.h"
#include "PythonExchange.h"
#include "PythonChat.h"
#if defined(ENABLE_MAILBOX)
#include "PythonMailBox.h"
#endif
#include "PythonTextTail.h"
#include "PythonSkill.h"
#include "PythonSystem.h"
//#include "PythonNetworkDatagram.h"
#include "PythonNetworkStream.h"
#include "PythonCharacterManager.h"
#include "PythonQuest.h"
#include "PythonMessenger.h"
#include "PythonSafeBox.h"
#include "PythonGuild.h"

#include "GuildMarkDownloader.h"
#include "GuildMarkUploader.h"

#include "AccountConnector.h"

#include "ServerStateChecker.h"
#include "AbstractApplication.h"
#include "MovieMan.h"
#ifdef NEW_PET_SYSTEM
#include "PythonSkillPet.h"
#endif
#ifdef ENABLE_SASH_SYSTEM
#include "PythonSash.h"
#endif
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
#include "BadgeNotificationManager.h"
#endif
#ifdef ENABLE_WIKI
#include "PythonWiki.h"
#endif

#include <shellapi.h>
#ifdef ENABLE_BATTLEPASS
#include "BattlePassSystem.hpp"
#endif
//#include "PythonStackCheck.h"
//#include "CheatQueueManager.h"
#ifdef ENABLE_DUNGEON_INFO
#include "PythonDungeonInfo.h"
#endif

#include "../eterLib/CRenderTarget.h"
#include "../eterLib/CRenderTargetManager.h"
#include "../EterGrnLib/GrannyState.h"

#ifdef ENABLE_DROP_ITEM_WORLDARD
#include "PythonDropItem.h"
#endif

#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
#include "PythonCubeRenewal.h"
#endif

#if defined(GUILD_RANK_SYSTEM)
#include "PythonGuildRanking.h"
#endif

#ifdef ENABLE_GAME_STATISTICS
#include "PythonGameStatistics.h"
#endif

#ifdef ENABLE_STACK_ATTR
#include "PythonItemStackAttr.h"
#endif

#ifdef ENABLE_HORSE_REWORK
#include "PythonHorseMgr.h"
#endif

#if defined(__BL_BATTLE_ROYALE__)
#include "PythonBattleRoyaleManager.h"
#endif
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
#include "MetinstoneSwapManager.h"
#endif

#ifdef __ARENA_LEAGUE__
#include "PythonArenaLeague.h"
#endif

#if defined(__BL_STONE_DOOR__)
#include "../gamelib/DoorManager.h"
#endif

#if defined(ENABLE_VOICE_CHAT)
#include "VoiceChat.h"
#endif

#include "PythonPlayerSettingsModule.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "DebugOverlay.h"
#include "MobTraceDebug.h"
#include "PlayerTraceDebug.h"
#include "GrassDebugOverlay.h"
#include "CsmDebugOverlay.h"
#include "UiTraceDebug.h"
#include "MobVisDiag.h"
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
#include "WaterDebugOverlay.h"
#endif
#endif

#ifdef ENABLE_ENTITY_OUTLINE
#include "../gamelib/EntityOutlineRenderer.h"
#endif

#ifdef __SKILL_COSTUME__
#include "PythonSkillCostume.h"
#endif

class CPythonApplication : public CMSApplication, public CInputKeyboard, public IAbstractApplication
{
	public:
		enum EDeviceState
		{
			DEVICE_STATE_FALSE,
			DEVICE_STATE_SKIP,
			DEVICE_STATE_OK,
		};

		enum ECursorMode
		{
			CURSOR_MODE_HARDWARE,
			CURSOR_MODE_SOFTWARE,
		};

#ifdef ENABLE_MULTILANGUAGE_SYSTEM
		enum ELocales
		{
			LOCALE_YMIR,
			LOCALE_EN,
			LOCALE_DE,
			LOCALE_TR,
			LOCALE_PT,
			LOCALE_ES,
			LOCALE_FR,
			LOCALE_RO,
			LOCALE_PL,
			LOCALE_IT,
			LOCALE_CZ,
			LOCALE_HU,
			LOCALE_MAX_NUM,
			LOCALE_DEFAULT = LOCALE_EN,
		};
#endif

		enum ECursorShape
		{
			CURSOR_SHAPE_NORMAL,
			CURSOR_SHAPE_ATTACK,
			CURSOR_SHAPE_TARGET,
			CURSOR_SHAPE_TALK,
			CURSOR_SHAPE_CANT_GO,
			CURSOR_SHAPE_PICK,

			CURSOR_SHAPE_DOOR,
			CURSOR_SHAPE_CHAIR,
			CURSOR_SHAPE_MAGIC,				// Magic
			CURSOR_SHAPE_BUY,				// Buy
			CURSOR_SHAPE_SELL,				// Sell

			CURSOR_SHAPE_CAMERA_ROTATE,		// Camera Rotate
			CURSOR_SHAPE_HSIZE,				// Horizontal Size
			CURSOR_SHAPE_VSIZE,				// Vertical Size
			CURSOR_SHAPE_HVSIZE,			// Horizontal & Vertical Size
#if defined(ENABLE_FISHING_GAME)
			CURSOR_SHAPE_FISH,
#endif
#ifdef __ORE_GAME_EVENT__
			CURSOR_SHAPE_HAMMER,
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
			CURSOR_SHAPE_COLOR_PICKER,
#endif

			CURSOR_SHAPE_COUNT,

			// �������� ���̹� ��ȯ�� ���� �ӽ� enumerate
			NORMAL = CURSOR_SHAPE_NORMAL,
			ATTACK = CURSOR_SHAPE_ATTACK,
			TARGET = CURSOR_SHAPE_TARGET,
			CAMERA_ROTATE = CURSOR_SHAPE_CAMERA_ROTATE,
			CURSOR_COUNT = CURSOR_SHAPE_COUNT,
		};

		enum EInfo
		{
			INFO_ACTOR,
			INFO_EFFECT,
			INFO_ITEM,
			INFO_TEXTTAIL,
		};

		enum ECameraControlDirection
		{
			CAMERA_TO_POSITIVE = 1,
			CAMERA_TO_NEGITIVE = -1,
			CAMERA_STOP = 0,
		};

		enum
		{
			CAMERA_MODE_NORMAL = 0,
			CAMERA_MODE_STAND = 1,
			CAMERA_MODE_BLEND = 2,
#ifdef ENABLE_MOVIEMODE_CAMERA
			CAMERA_MODE_FREE = 3,
#endif
			EVENT_CAMERA_NUMBER = 101,
		};

		struct SCameraSpeed
		{
			float m_fUpDir;
			float m_fViewDir;
			float m_fCrossDir;

			SCameraSpeed() : m_fUpDir(0.0f), m_fViewDir(0.0f), m_fCrossDir(0.0f) {}
		};

	public:
		CPythonApplication();
		virtual ~CPythonApplication();

	public:
		void NotifyHack(const char* c_szFormat, ...);
		void GetInfo(UINT eInfo, std::string* pstInfo);
		void GetMousePosition(POINT* ppt);

		static CPythonApplication& Instance()
		{
			assert(ms_pInstance != NULL);
			return *ms_pInstance;
		}

		bool IsUserMovingMainWindow() const;
		void SetUserMovingMainWindow(bool flag);
		void UpdateMainWindowPosition();

		void Loop();
		void Destroy();
		void Clear();
		void Exit();
		void Abort();

		void SetMinFog(float fMinFog);
		void SetFrameSkip(bool isEnable);
		void SkipRenderBuffering(DWORD dwSleepMSec);
		void ResetFrameSchedule();
#ifdef ENABLE_FIX_MOBS_LAG
		void RestoreBackgroundViewDistanceFromSettings();
		void OnMapTransition();
		bool IsInMapTransitionGracePeriod() const;
		// Pause deferred entity race loads during first-view (ms).
		void ArmFirstViewGrace(DWORD dwMs);
#endif

#ifdef ENABLE_DISCORD_STUFF
		bool Create(PyObject* poSelf, const char* c_szName, const char* c_szMiniName, int width, int height, int Windowed);
#else
		bool Create(PyObject* poSelf, const char* c_szName, int width, int height, int Windowed);
#endif
		bool CreateDevice(int width, int height, int Windowed, int bit = 32, int frequency = 0);

		void UpdateGame();
		void RenderGame();
		void RestoreGameCameraMatrices();
		// Adaptive near plane — keeps terrain visible at high FOV / flat pitch
		// without locking the camera angle.
		static float ComputeGameNearClip();
#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
		void RenderDamageEffect();
#endif
		void RenderSpecial();
		void RenderUiOnly();
		bool Process();
		bool IsMinimizedWnd() const;
	bool IsRenderBufferingSkipped() const;

		void UpdateClientRect();

		bool CreateCursors();
		void DestroyCursors();

		void SafeSetCapture();
		void SafeReleaseCapture();

		BOOL SetCursorNum(int iCursorNum);
		void SetCursorVisible(BOOL bFlag, bool bLiarCursorOn = false);
		BOOL GetCursorVisible();
		bool GetLiarCursorOn();
		void SetCursorMode(int iMode);
		int GetCursorMode();
		int GetCursorNum() { return m_iCursorNum; }

		void SetMouseHandler(PyObject * poMouseHandler);

		int GetWidth();
		int GetHeight();

#ifdef ENABLE_DEBUG_OVERLAY
		bool ResetGraphicDevice() { return m_grpDevice.Reset(); }
#endif
		void SetVSync(bool bEnable) { m_grpDevice.SetVSync(bEnable); }

		void SetGlobalCenterPosition(long x, long y);
		void SetCenterPosition(float fx, float fy, float fz);
		// Atlas/local warp: hard-snap smooth follow + rebuild camera eye/frustum now.
		void SnapCameraToCenter();
		void GetCenterPosition(TPixelPosition * pPixelPosition);
		void SetCamera(float Distance, float Pitch, float Rotation, float fDestinationHeight);
		void GetCamera(float * Distance, float * Pitch, float * Rotation, float * DestinationHeight);
		void RotateCamera(int iDirection);
		void PitchCamera(int iDirection);
		void ZoomCamera(int iDirection);
		void MovieRotateCamera(int iDirection);
		void MoviePitchCamera(int iDirection);
		void MovieZoomCamera(int iDirection);
		void MovieResetCamera();
		void SetViewDirCameraSpeed(float fSpeed);
		void SetCrossDirCameraSpeed(float fSpeed);
		void SetUpDirCameraSpeed(float fSpeed);
		float GetRotation();
		float GetPitch();
#ifdef ENABLE_MULTI_FARM_BLOCK
		void MultiFarmBlockIcon(BYTE bStatus);
#endif
		float GetCameraZoomSpeed() { return m_fCameraZoomSpeed; }

		void SetFPS(int iFPS);
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		void ApplyTargetFps(unsigned int fps);
		void ResetOriginsFpsClocks();
		unsigned int GetTargetFpsCap() const { return m_iFPS; }
		unsigned int GetMonitorRefreshHz() const;
#endif
		void SetServerTime(time_t tTime);
		time_t GetServerTime();
		time_t GetServerTimeStamp();
		float GetGlobalTime();
		float GetGlobalElapsedTime();

		float GetFaceSpeed()		{ return m_fFaceSpd; }
		float GetAveRenderTime()	{ return m_fAveRenderTime; }
		DWORD GetCurRenderTime()	{ return m_dwCurRenderTime; }
		DWORD GetCurUpdateTime()	{ return m_dwCurUpdateTime; }
		DWORD GetUpdateFPS()		{ return m_dwUpdateFPS; }
		DWORD GetRenderFPS()		{ return m_dwRenderFPS; }
#ifdef ENABLE_PINGTIME
		DWORD GetPingTime();
		void SetGameSocketPing(DWORD dwPing);
#endif
#ifdef ENABLE_TARGET_PING
		void SetConnectionPing(DWORD dwPing);
#endif
		DWORD GetLoad()			{ return m_dwLoad; }
		DWORD GetFaceCount()	{ return m_dwFaceCount; }

		void SetConnectData(const char * c_szIP, int iPort);
		void GetConnectData(std::string & rstIP, int & riPort);

		void RunIMEUpdate();
		void RunIMETabEvent();
		void RunIMEReturnEvent();
		void RunPressExitKey();

		void RunIMEChangeCodePage();
		void RunIMEOpenCandidateListEvent();
		void RunIMECloseCandidateListEvent();
		void RunIMEOpenReadingWndEvent();
		void RunIMECloseReadingWndEvent();

		void EnableSpecialCameraMode();
		void SetCameraSpeed(int iPercentage);

		bool IsLockCurrentCamera();
		void SetEventCamera(const SCameraSetting & c_rCameraSetting);
		void BlendEventCamera(const SCameraSetting & c_rCameraSetting, float fBlendTime);
		void SetDefaultCamera();

		void SetCameraSetting(const SCameraSetting & c_rCameraSetting);
		void GetCameraSetting(SCameraSetting * pCameraSetting);
		void SaveCameraSetting(const char * c_szFileName);
		bool LoadCameraSetting(const char * c_szFileName);

		void SetForceSightRange(int iRange);

#ifdef ENABLE_WHISPER_FLASHING
		void FlashApplication();
#endif
	public:
		int OnLogoOpen(char* szName);
		int OnLogoUpdate();
		void OnLogoRender();
		void OnLogoClose();

#ifdef ENABLE_DISCORD_STUFF
		void SetTitle(const char* szTitle, const char* szMiniTitle);
		void SetMessage(const char* szMsgTitle, const char* szMsgText);
		void ChangeIcon();
#endif

#ifdef ENABLE_WINDOW_RESIZE
		// Options toggle: windowed (title bar) <-> borderless fullscreen pe monitor.
		bool SetWindowedMode(bool bWindowed);
		bool IsWindowedMode() const { return m_isWindowed; }
		// Persist last windowed client size to metin2.cfg (WINDOW_CLIENT_*).
		void PersistWindowedClientSize(bool bWriteFile);
#endif

	protected:
#ifdef ENABLE_DISCORD_STUFF
		NOTIFYICONDATA				NID;
		HICON	oldIcon;
		bool	m_bFarmIsBlocked;
#endif
		IGraphBuilder*			m_pGraphBuilder;			// Graph Builder
		IBaseFilter*			m_pFilterSG;				// Sample Grabber ����
		ISampleGrabber*			m_pSampleGrabber;			// ���� �̹��� ĸó�� ���� ���� �׷���
		IMediaControl*			m_pMediaCtrl;				// Media Control
		IMediaEventEx*			m_pMediaEvent;				// Media Event
		IVideoWindow*			m_pVideoWnd;				// Video Window
		IBasicVideo*			m_pBasicVideo;
		BYTE*					m_pCaptureBuffer;			// ���� �̹����� ĸó�� ����
		long					m_lBufferSize;				// Video ���� ũ�� ����
		CGraphicImageTexture*	m_pLogoTex;					// ����� �ؽ���
		bool					m_bLogoError;				// ���� �б� ����
		bool					m_bLogoPlay;

		int						m_nLeft, m_nRight, m_nTop, m_nBottom;


	protected:
		LRESULT WindowProcedure(HWND hWnd, UINT uiMsg, WPARAM wParam, LPARAM lParam);

		void OnCameraUpdate();

		void OnUIUpdate();
		void OnUIRender();

		void OnMouseUpdate();
		void OnMouseRender();

		void OnMouseWheel(int nLen);
		void OnMouseMove(int x, int y);
		void OnMouseMiddleButtonDown(int x, int y);
		void OnMouseMiddleButtonUp(int x, int y);
		void OnMouseLeftButtonDown(int x, int y);
		void OnMouseLeftButtonUp(int x, int y);
		void OnMouseLeftButtonDoubleClick(int x, int y);
		void OnMouseRightButtonDown(int x, int y);
		void OnMouseRightButtonUp(int x, int y);
#ifdef ENABLE_MOUSEWHEEL_EVENT
		bool OnMouseWheelScroll(long x, long y, short wDelta);
#endif
		void OnSizeChange(int width, int height);
		bool ChangeDeviceSize(int width, int height);
#ifdef ENABLE_WINDOW_RESIZE
		// Title-bar Maximize / caption dbl-click:
		// toggle between work-area fit (no Windows taskbar overlap) and 800x600
		void ToggleWindowedClientSize();
		bool GetWindowedFitClientSize(int* pOutW, int* pOutH) const;
		// Outer frame placement that fills monitor work area (DWM invisible borders).
		bool GetWindowedWorkAreaFrame(int* pX, int* pY, int* pOuterW, int* pOuterH) const;
		// Maximize pe work-area. bShow=false = fara flash la Create (ramane hidden).
		bool ApplyWindowedWorkAreaMaximize(bool bShow);
#endif
		void OnKeyDown(int iIndex);
		void OnKeyUp(int iIndex);
		void OnIMEKeyDown(int iIndex);

		int CheckDeviceState();

		BOOL __IsContinuousChangeTypeCursor(int iCursorNum);

		void __UpdateCamera();

		void __SetFullScreenWindow(HWND hWnd, DWORD dwWidth, DWORD dwHeight, DWORD dwBPP);
		void __MinimizeFullScreenWindow(HWND hWnd, DWORD dwWidth, DWORD dwHeight);


	protected:
#if (defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG) || (defined(ENABLE_MESSI_LOG) && ENABLE_MESSI_LOG)
		void MessiLog_OnFrame(DWORD frameMs);
#endif
		CTimer m_timer;

		CLightManager				m_LightManager;
		CSoundManager				m_SoundManager;
		CFlyingManager				m_FlyingManager;
		CRaceManager				m_RaceManager;
		CGameEventManager			m_GameEventManager;
		CItemManager				m_kItemMgr;
		CMovieMan					m_MovieManager;

		UI::CWindowManager			m_kWndMgr;
		CEffectManager				m_kEftMgr;
		CPythonCharacterManager		m_kChrMgr;

		//CPythonStackController		m_kPyStackController;
		//CCheatDetectQueueMgr		m_kCheatQueueManager;
		CServerStateChecker			m_kServerStateChecker;
		CPythonGraphic				m_pyGraphic;
		CPythonNetworkStream		m_pyNetworkStream;
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
		CBadgeNotificationManager 	m_BadgeNotificationManager;
#endif
		CPythonPlayer				m_pyPlayer;
		CPythonIME					m_pyIme;
		CPythonItem					m_pyItem;
		CPythonShop					m_pyShop;
		CPythonExchange				m_pyExchange;
#if defined(ENABLE_MAILBOX)
		CPythonMailBox				m_pyMailBox;
#endif
		CPythonChat					m_pyChat;
		CPythonTextTail				m_pyTextTail;
		CPythonNonPlayer			m_pyNonPlayer;
		CPythonMiniMap				m_pyMiniMap;
#ifdef ENABLE_PATH_FINDING
		CPythonPathFinding			m_pyPathFinding;
#endif
		CPythonEventManager			m_pyEventManager;
		CPythonBackground			m_pyBackground;
		CPythonSkill				m_pySkill;
#ifdef ENABLE_IKASHOP_RENEWAL
		CPythonIkarusShop			m_pyOfflineshop;
#endif
#ifdef NEW_PET_SYSTEM
		CPythonSkillPet				m_pySkillPet;
#endif

		CPythonResource				m_pyRes;
		CPythonQuest				m_pyQuest;
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
		MetinstoneSwap::Manager		m_MetinStoneSwapManager;
#endif
		CPythonMessenger			m_pyManager;
		CPythonSafeBox				m_pySafeBox;
		CPythonGuild				m_pyGuild;
		#if defined(__BL_BATTLE_ROYALE__)
		PythonBattleRoyaleManager	m_pyBattleRoyaleManager;
#endif
#ifdef ENABLE_WIKI
		CPythonWiki					m_pyWiki;
#endif
#ifdef ENABLE_SWITCHBOT
		CPythonSwitchbot			m_pySwitchbot;
#endif

#if defined(GUILD_RANK_SYSTEM)
		CPythonGuildRanking			m_pyGuildRank;
#endif

#ifdef ENABLE_GAME_STATISTICS
		CPythonGameStatistics			m_pyGameStatistics;
#endif

#ifdef ENABLE_STACK_ATTR
		CPythonItemStackAttr			m_pyItemStackAttr;
#endif

#ifdef __ARENA_LEAGUE__
		CPythonArenaLeague			m_pyArenaLeague;
#endif

#ifdef __SKILL_COSTUME__
		CPythonSkillCostume			m_pySkillCostume;
#endif

		#ifdef ENABLE_SASH_SYSTEM
		CPythonSash	m_pySash;
		#endif
		CGuildMarkManager			m_kGuildMarkManager;
		CGuildMarkDownloader		m_kGuildMarkDownloader;
		CGuildMarkUploader			m_kGuildMarkUploader;
		CAccountConnector			m_kAccountConnector;
		CGraphicDevice				m_grpDevice;
		CNetworkDevice				m_netDevice;

		CPythonSystem				m_pySystem;

#if defined(__BL_STONE_DOOR__)
		CDoorManager				m_DoorManager;
#endif

#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
		CPythonCubeRenewal 			m_pyCubeRenewal;
#endif
		
#ifdef ENABLE_DROP_ITEM_WORLDARD
		CPythonDropItem 			m_pyDropItem;
#endif
#ifdef ENABLE_BATTLEPASS
		BattlePassManager			m_BattlePassMgr;
#endif
#ifdef ENABLE_DUNGEON_INFO
		CPythonDungeonInfo 			m_pyDungeonInfo;
#endif
#ifdef __DUNGEON_INFO__
		CPythonDungeonTrack			m_pyDungeonTrack;
#endif

#ifdef BATTLEPASS_WORLDARD
		CPythonBattlePass			m_pyBattlePass;
#endif

#ifdef ENABLE_HORSE_REWORK
		CPythonHorseMgr				m_pyHorseMgr;
#endif

        CRenderTargetManager        m_kRenderTargetManager;
		GrannyState					m_grannyState;
#ifdef ENABLE_ENTITY_OUTLINE
        CEntityOutlineRenderer      m_EntityOutlineRenderer;
#endif
        CPythonPlayerSettingsModule m_pyPlayerSettingsModule;
#ifdef ENABLE_DEBUG_OVERLAY
        CDebugOverlay m_DebugOverlay;
#endif
#if defined(ENABLE_VOICE_CHAT)
		VoiceChat m_VoiceChat;
#endif
		PyObject *					m_poMouseHandler;
		Vector3					m_v3CenterPosition;
#if defined(ENABLE_CAMERA_MOTION_SMOOTH) && ENABLE_CAMERA_MOTION_SMOOTH
		Vector3					m_v3CenterSmooth;
		bool					m_bCenterSmoothValid;
#endif

		unsigned int				m_iFPS;
		float						m_fAveRenderTime;
		DWORD						m_dwCurRenderTime;
		DWORD						m_dwCurUpdateTime;
		DWORD						m_dwLoad;
		DWORD						m_dwWidth;
		DWORD						m_dwHeight;
#ifdef ENABLE_WINDOW_RESIZE
		// Client-area limits: min 800x600, max = resolution from metin2.cfg at start
		DWORD						m_dwResizeMaxWidth;
		DWORD						m_dwResizeMaxHeight;
		bool						m_bWindowedAtFitMax; // title-bar maximize filled work area
		// Restore size/pos after leaving borderless fullscreen (options toggle).
		bool						m_bHasPreFullscreenRestore;
		bool						m_bPreFullscreenMaximized;
		int							m_iPreFullscreenX;
		int							m_iPreFullscreenY;
		int							m_iPreFullscreenClientW;
		int							m_iPreFullscreenClientH;
		enum { RESIZE_MIN_WIDTH = 800, RESIZE_MIN_HEIGHT = 600 };
#endif

	protected:
		// Time
		DWORD						m_dwLastIdleTime;
		DWORD						m_dwStartLocalTime;
		time_t						m_tServerTime;
		time_t						m_tLocalStartTime;
		float						m_fGlobalTime;
		float						m_fGlobalElapsedTime;

		/////////////////////////////////////////////////////////////
		// Camera
		SCameraSetting				m_DefaultCameraSetting;
		SCameraSetting				m_kEventCameraSetting;

		int							m_iCameraMode;
		float						m_fBlendCameraStartTime;
		float						m_fBlendCameraBlendTime;
		SCameraSetting				m_kEndBlendCameraSetting;

		float						m_fRotationSpeed;
		float						m_fPitchSpeed;
		float						m_fZoomSpeed;
		float						m_fCameraRotateSpeed;
		float						m_fCameraPitchSpeed;
		float						m_fCameraZoomSpeed;

		SCameraPos					m_kCmrPos;
		SCameraSpeed				m_kCmrSpd;

		BOOL						m_isSpecialCameraMode;
		// Camera
		/////////////////////////////////////////////////////////////

		float						m_fFaceSpd;
		DWORD						m_dwFaceSpdSum;
		DWORD						m_dwFaceSpdCount;

		DWORD						m_dwFaceAccCount;
		DWORD						m_dwFaceAccTime;

		DWORD						m_dwUpdateFPS;
		DWORD						m_dwRenderFPS;
		DWORD						m_dwFaceCount;
#ifdef ENABLE_PINGTIME
		DWORD						m_dwGameSocketPing;
		DWORD						m_dwGameSocketPingTime;
#endif
		DWORD						m_dwLButtonDownTime;
		DWORD						m_dwLButtonUpTime;

		typedef std::map<int, HANDLE>		TCursorHandleMap;
		TCursorHandleMap			m_CursorHandleMap;
		HANDLE						m_hCurrentCursor;

		BOOL						m_bCursorVisible;
		bool						m_bLiarCursorOn;
		int							m_iCursorMode;
		bool						m_isWindowed;
		bool						m_isFrameSkipDisable;

		// Connect Data
		std::string					m_strIP;
		int							m_iPort;

		static CPythonApplication*	ms_pInstance;

		bool						m_isMinimizedWnd;
		bool						m_bInSizeMove;
		bool						m_isActivateWnd;
		BOOL						m_isWindowFullScreenEnable;

		DWORD						m_dwStickyKeysFlag;
		DWORD						m_dwBufSleepSkipTime;
		bool						m_bResetFrameSchedule;
		int							m_iForceSightRange;
#ifdef ENABLE_FIX_MOBS_LAG
		DWORD						m_dwMapTransitionGraceUntil;
#endif

	protected:
		int m_iCursorNum;
		int m_iContinuousCursorNum;

	protected:
		bool m_IsMovingMainWindow;
		POINT m_InitialMouseMovingPoint;

#ifdef USE_CAPTCHA_SYSTEM
	public:
		void        SetWindowInvisible(bool bInvisible);
		bool        IsWindowVisisble();
		bool        SaveImage(const char* c_szFileName, uint16_t wPin);
#endif

#ifdef ENABLE_MOVIEMODE_CAMERA
	public:
		void SetFreeCamera();
		void MoveFreeCamera(float fDirRot, bool isBackwards);
		void SetFreeCameraSpeed(int pct);
		void UpdateEventCameraX(float fdx);
		void UpdateEventCameraY(float fdy);
		void UpdateEventCameraZ(float fdz);

	private:
		int m_freeCameraSpeedPct;
#endif
};
