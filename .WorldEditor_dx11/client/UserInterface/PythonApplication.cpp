#include "StdAfx.h"
#include <algorithm>
#include "../eterBase/ClientPath.h"

#include "../eterPack/EterPackManager.h"

#include "../eterBase/StartupClientLog.h"
#include "../eterBase/GraphicsPerfLog.h"
#include "../eterBase/FrameRenderTrace.h"
#include "../eterBase/PerfBenchLog.h"
#include "../eterlib/GpuFrameTimer.h"
#include "../eterBase/UsageRamGpuLog.h"
#include "Locale_inc.h"
#if defined(ENABLE_PLAYER_FPSLAG_LOG) && ENABLE_PLAYER_FPSLAG_LOG
#include "../eterBase/PlayerFpsLagLog.h"
#endif
#if defined(ENABLE_FPS_BOTTLENECK_LOG) && ENABLE_FPS_BOTTLENECK_LOG
#include "../eterBase/FpsBottleneckLog.h"
#endif
#if defined(ENABLE_ENGINE_PERF_DIAG_LOG) && ENABLE_ENGINE_PERF_DIAG_LOG
#include "EnginePerfDiagLog.h"
#endif

#include "../eterlib/RenderProfiler.h"
#include "../eterBase/RemoteryProfile.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "../eterlib/DebugFrameStats.h"
#endif
#ifdef ENABLE_OVERLOAD_PROTECTION
#include "../eterlib/OverloadProtection.h"
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfRenderStats.h"
#endif
#include "../eterBase/Error.h"
#include <psapi.h>
#pragma comment(lib, "psapi.lib")
#include "../eterlib/Camera.h"
#include "../eterlib/GrpBase.h"
#include "../eterlib/ShaderManager.h"
#include "../eterlib/Dx11PassProfiler.h"
#include "../eterlib/GrpImageInstance.h"
#include "../eterlib/GrpTextInstance.h"
#include "../eterlib/AttributeInstance.h"
#include "../gamelib/AreaTerrain.h"
#include "../EterGrnLib/Material.h"
#include "../eterBase/StepTimer.h"

#ifdef ENABLE_RAINBOW_WEAPON_TRACE
#include "../GameLib/WeaponTrace.h"
#endif
#ifdef ENABLE_ENTITY_OUTLINE
#include "../GameLib/EntityOutlineRenderer.h"
#endif

#ifdef ENABLE_SWITCHBOT
#include "PythonSwitchbot.h"
#endif

#ifdef ENABLE_FIX_MOBS_LAG
#include "PythonPlayer.h"
#ifdef ENABLE_PATH_FINDING
#include "PythonPathFinding.h"
#endif
#endif

#ifdef __SKILL_COSTUME__
#include "PythonSkillCostume.h"
#endif

#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif
#include "../eterBase/HangWatchdog.h"
#if defined(ENABLE_ORIGINS_FPS_SYSTEM) || defined(ENABLE_TARGET_PING)
#include "PythonNetworkStream.h"
#endif

#include "resource.h"
#include "PythonApplication.h"
#include "PythonPlayerSettingsModule.h"
#ifdef ENABLE_ITEM_STICKER_SYSTEM
#include "StickerCatalog.h"
#endif
#include "../EterPythonLib/PythonWindowManager.h"
#if defined(__BL_FOG_FIX__)
#include "PythonSystem.h"
#include "PythonBackground.h"
#endif
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
#include "MetinstoneSwapManager.h"
#endif
#include "PythonCharacterManager.h"
#include "InstanceBase.h"
#ifdef ENABLE_METIN_INSTANCED_FX
#include "MetinInstancedRenderer.h"
#endif
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#include "PlayerSkinnedInstancedRenderer.h"
#include "../EterGrnLib/LODController.h"
#include "../EterGrnLib/ModelInstance.h"
#endif
#include "../SphereLib/frustum.h"
#include "../GameLib/WaterReflectionDebug.h"
#include "../GameLib/WaterDebug.h"
#include "../GameLib/CsmDebug.h"
#include "../EterLib/StateManager.h"

#ifdef CRAFTING_SYSTEM
#include "PythonCrafting.h"
#endif
#ifdef ENABLE_CASUAL_MODE_SYSTEM
#include "PythonCasualModeConfig.h"
#endif

//#include "ProcessScanner.h"

#ifdef ENABLE_PINGTIME
#include "PingManager.h"
#endif
#ifdef USE_CAPTCHA_SYSTEM
#define cimg_display 0
#include <CImg.h>
#endif

extern void GrannyCreateSharedDeformBuffer();
extern void GrannyDestroySharedDeformBuffer();

float MIN_FOG = 2400.0f;
// Classic Metin2 ~0.007/16ms ? 0.44 UV/s. Keep FPS-independent UV/s near that.
// Sash "speed of light" was VS_INST PART_MAIN bone palette (ENABLE_BATCH_PC_ACCE),
// not this scroll ? do not starve armor/weapon shine to paper over that.
double g_specularSpd = 0.55;
CPythonApplication * CPythonApplication::ms_pInstance;

namespace
{
float GetConfiguredSightDistance()
{
#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
	float fDist = CPythonSystem::Instance().GetObjectDistance();
#else
	const float fDist = 25600.0f;
#endif
#if !defined(__BL_FOG_FIX__)
	if (fDist < MIN_FOG)
		fDist = MIN_FOG;
#endif
	return fDist;
}
}

constexpr float c_fDefaultCameraRotateSpeed = 1.5f;
constexpr float c_fDefaultCameraPitchSpeed = 1.5f;
constexpr float c_fDefaultCameraZoomSpeed = 0.05f;

#ifdef ENABLE_FIX_MOBS_LAG
constexpr DWORD kMapTransitionGraceMs = 2500;

inline bool IsInactiveButVisible(const CPythonApplication& app)
{
	return !app.IsActive() && !app.IsMinimizedWnd();
}

inline bool ShouldApplyInactiveBackgroundOptimizations(const CPythonApplication& app)
{
	if (app.IsMinimizedWnd())
		return false;
	if (app.IsInMapTransitionGracePeriod())
		return false;
	if (CPythonPlayer::Instance().IsBackgroundAutomationActive())
		return false;
	return IsInactiveButVisible(app);
}
#endif




CPythonApplication::CPythonApplication() :
m_bCursorVisible(TRUE),
m_bLiarCursorOn(false),
m_iCursorMode(CURSOR_MODE_HARDWARE),
m_isWindowed(false),
	m_isFrameSkipDisable(false),
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
#endif
m_poMouseHandler(NULL),
m_dwUpdateFPS(0),
m_dwRenderFPS(0),
#ifdef ENABLE_PINGTIME
m_dwGameSocketPing(0),
m_dwGameSocketPingTime(0),
#endif
m_fAveRenderTime(0.0f),
m_dwFaceCount(0),
m_fGlobalTime(0.0f),
m_fGlobalElapsedTime(0.0f),
m_dwLButtonDownTime(0),
m_dwLastIdleTime(0)
{
	STARTUP_LOG("CPythonApplication ctor BEGIN");
#ifndef _DEBUG
	SetEterExceptionHandler();
#endif
	STARTUP_LOG("CPythonApplication ctor after SetEterExceptionHandler");
m_InitialMouseMovingPoint = {};
#ifdef USE_CAPTCHA_SYSTEM
	ClientPath_EnsureDir(CLIENT_USERDATA_DIR);
#endif
	m_dwWidth = 800;
	m_dwHeight = 600;
	m_bInSizeMove = false;
#ifdef ENABLE_WINDOW_RESIZE
	m_dwResizeMaxWidth = 800;
	m_dwResizeMaxHeight = 600;
	m_bWindowedAtFitMax = false;
	m_bHasPreFullscreenRestore = false;
	m_bPreFullscreenMaximized = false;
	m_iPreFullscreenX = 0;
	m_iPreFullscreenY = 0;
	m_iPreFullscreenClientW = 800;
	m_iPreFullscreenClientH = 600;
#endif
#ifdef ENABLE_DISCORD_STUFF
	m_bFarmIsBlocked = false;
	oldIcon = NULL;
	ZeroMemory(&NID, sizeof(NOTIFYICONDATA));
#endif
	ms_pInstance = this;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	CTimer::Instance().UseRealTime();
#else
	CTimer::Instance().UseCustomTime();
#endif
	m_isWindowFullScreenEnable = FALSE;

	m_v3CenterPosition = Vector3(0.0f, 0.0f, 0.0f);
	m_dwStartLocalTime = ELTimer_GetMSec();
	m_tServerTime = 0;
	m_tLocalStartTime = 0;

	m_iPort = 0;
	m_iFPS = 60;

	m_isActivateWnd = false;
	m_isMinimizedWnd = true;

	m_fRotationSpeed = 0.0f;
	m_fPitchSpeed = 0.0f;
	m_fZoomSpeed = 0.0f;

	m_fFaceSpd=0.0f;

	m_dwFaceAccCount=0;
	m_dwFaceAccTime=0;

	m_dwFaceSpdSum=0;
	m_dwFaceSpdCount=0;

	m_FlyingManager.SetMapManagerPtr(&m_pyBackground);

	m_iCursorNum = CURSOR_SHAPE_NORMAL;
	m_iContinuousCursorNum = CURSOR_SHAPE_NORMAL;

	m_isSpecialCameraMode = FALSE;
	m_fCameraRotateSpeed = c_fDefaultCameraRotateSpeed;
	m_fCameraPitchSpeed = c_fDefaultCameraPitchSpeed;
	m_fCameraZoomSpeed = c_fDefaultCameraZoomSpeed;

	m_iCameraMode = CAMERA_MODE_NORMAL;
	m_fBlendCameraStartTime = 0.0f;
	m_fBlendCameraBlendTime = 0.0f;
#if defined(ENABLE_CAMERA_MOTION_SMOOTH) && ENABLE_CAMERA_MOTION_SMOOTH
	m_v3CenterSmooth = Vector3(0.0f, 0.0f, 0.0f);
	m_bCenterSmoothValid = false;
#endif

	m_iForceSightRange = -1;
	m_bResetFrameSchedule = false;
#ifdef ENABLE_FIX_MOBS_LAG
	m_dwMapTransitionGraceUntil = 0;
#endif
	STARTUP_LOG("CPythonApplication ctor before AddCamera");
	CCameraManager::Instance().AddCamera(EVENT_CAMERA_NUMBER);
	STARTUP_LOG("CPythonApplication ctor END");
}

CPythonApplication::~CPythonApplication()
{
}

void CPythonApplication::GetMousePosition(POINT* ppt)
{
	CMSApplication::GetMousePosition(ppt);
}

void CPythonApplication::SetMinFog(float fMinFog)
{
	MIN_FOG = fMinFog;
}

void CPythonApplication::SetFrameSkip(bool isEnable)
{
	if (isEnable)
		m_isFrameSkipDisable=false;
	else
		m_isFrameSkipDisable=true;
}

void CPythonApplication::NotifyHack(const char* c_szFormat, ...)
{
	char szBuf[1024];

	va_list args;
	va_start(args, c_szFormat);
	_vsnprintf(szBuf, sizeof(szBuf), c_szFormat, args);
	va_end(args);
	m_pyNetworkStream.NotifyHack(szBuf);
}

void CPythonApplication::GetInfo(UINT eInfo, std::string* pstInfo)
{
	switch (eInfo)
	{
	case INFO_ACTOR:
		m_kChrMgr.GetInfo(pstInfo);
		break;
	case INFO_EFFECT:
		m_kEftMgr.GetInfo(pstInfo);
		break;
	case INFO_ITEM:
		m_pyItem.GetInfo(pstInfo);
		break;
	case INFO_TEXTTAIL:
		m_pyTextTail.GetInfo(pstInfo);
		break;
	}
}

void CPythonApplication::Abort()
{
	TraceError("===");
	TraceError("Abort!!!!\n\n");

	PostQuitMessage(0);
}

void CPythonApplication::Exit()
{
	PostQuitMessage(0);
}

bool PERF_CHECKER_RENDER_GAME = false;

#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG
// Extra CPU slices for render_cost_log CPU_FRAME (the old "gap"): QPC ticks summed
// over the 1 Hz window. Two QPC reads per scope per frame - negligible.
enum ERenderCostCpu
{
	RCCPU_UI_RENDER = 0,   // OnUIRender(): python OnRender = RenderGame + all UI windows/text
	RCCPU_RENDER_GAME,     // CPythonApplication::RenderGame (3D scene submit)
	RCCPU_GFX_END,         // overlay counters + m_pyGraphic.End()
	RCCPU_FRAME,           // whole Process() iteration (wall, QPC precise)
	RCCPU_COUNT
};
static LONGLONG s_rcCpuTicks[RCCPU_COUNT] = {};
static inline LONGLONG RenderCost_Now()
{
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	return t.QuadPart;
}
struct SRenderCostCpuScope
{
	ERenderCostCpu id;
	LONGLONG t0;
	explicit SRenderCostCpuScope(ERenderCostCpu i) : id(i), t0(RenderCost_Now()) {}
	~SRenderCostCpuScope() { s_rcCpuTicks[id] += RenderCost_Now() - t0; }
};
#define RENDER_COST_CPU_SCOPE(id) SRenderCostCpuScope _rcCpuScope_##id(id)

// Hitch recorder: worst Process() frame of the 1 Hz window with its breakdown
// (holes + render slices + actor create/destroy), so a 200 ms spike is named
// instead of disappearing into the per-second average.
struct SRenderCostHitch
{
	double frameMs = 0.0;
	double holeMs[HOLE_COUNT] = {};
	double rcMs[RCCPU_COUNT] = {};
	double createMs = 0.0, deleteMs = 0.0;
	unsigned creates = 0, deletes = 0, alive = 0;
};
static SRenderCostHitch s_rcHitch;
static unsigned s_rcHitchOver33 = 0, s_rcHitchOver50 = 0;
struct SRenderCostHitchScope
{
	LONGLONG t0;
	LONGLONG rc0[RCCPU_COUNT];
	unsigned long long hole0[HOLE_COUNT];
	LONGLONG cT0, dT0;
	unsigned c0, d0;
	SRenderCostHitchScope()
	{
		t0 = RenderCost_Now();
		for (int i = 0; i < RCCPU_COUNT; ++i)
			rc0[i] = s_rcCpuTicks[i];
		CDebugFrameStats::Instance().PeekWindowHoleTicks(hole0);
		CPythonCharacterManager::LifetimeStats_Get(&cT0, &c0, &dT0, &d0);
	}
	~SRenderCostHitchScope()
	{
		LARGE_INTEGER f;
		QueryPerformanceFrequency(&f);
		const double toMs = 1000.0 / (double)(f.QuadPart ? f.QuadPart : 1);
		const double ms = (double)(RenderCost_Now() - t0) * toMs;
		if (ms >= 33.0) ++s_rcHitchOver33;
		if (ms >= 50.0) ++s_rcHitchOver50;
		if (ms <= s_rcHitch.frameMs)
			return;
		SRenderCostHitch h;
		h.frameMs = ms;
		for (int i = 0; i < RCCPU_COUNT; ++i)
		{
			const LONGLONG d = s_rcCpuTicks[i] - rc0[i];
			h.rcMs[i] = (d > 0) ? (double)d * toMs : 0.0; // window reset mid-frame -> 0
		}
		unsigned long long hole1[HOLE_COUNT];
		CDebugFrameStats::Instance().PeekWindowHoleTicks(hole1);
		for (int i = 0; i < HOLE_COUNT; ++i)
			h.holeMs[i] = (hole1[i] >= hole0[i]) ? (double)(hole1[i] - hole0[i]) * toMs : 0.0;
		LONGLONG cT1, dT1;
		unsigned c1, d1;
		CPythonCharacterManager::LifetimeStats_Get(&cT1, &c1, &dT1, &d1);
		h.createMs = (double)(cT1 - cT0) * toMs;
		h.deleteMs = (double)(dT1 - dT0) * toMs;
		h.creates = c1 - c0;
		h.deletes = d1 - d0;
		h.alive = (unsigned)CPythonCharacterManager::Instance().GetAliveEntityCount();
		s_rcHitch = h;
	}
};
#else
#define RENDER_COST_CPU_SCOPE(id)
#endif

#ifdef ENABLE_DEBUG_OVERLAY
// v72 diag: fine-grained CPU split of RenderGame + UI pass (ms/frame, 1 Hz) ->
// logs/rendergame_split.txt. Finds the "UNSCOPED" part of render_cost_log.
namespace RgSplit
{
	enum
	{
		CULL, DEFORM, WATER_REFL, PUDDLE, SHADOW_TEX, STATE_PUSH, SKY, FLARE_BEFORE, CLOUD,
		BG_RENDER, CHARS, GRASS, WATER, RT_MODELS, SNOW_MAPFX, EFFECTS, FLYING, FLARE_AFTER,
		POSTFX, DAMAGE_END,
		UI_ONRENDER_EXCL_GAME, UI_FLUSH_AFTER, UI_MOUSE,
		COUNT
	};
	static const char* kNames[COUNT] = {
		"rg.cull+perspective", "rg.deform", "rg.waterReflection", "rg.puddle", "rg.shadowToTexture",
		"rg.setRenderState", "rg.sky", "rg.beforeLensFlare", "rg.cloud",
		"rg.background.Render (terrain/area/trees)", "rg.characters", "rg.grass", "rg.waterSurface",
		"rg.renderTargetModels", "rg.snow+mapEffects", "rg.effects+items", "rg.flying",
		"rg.pcBlocker+afterLensFlare", "rg.postFX", "rg.damage+end",
		"ui.windows (OnUIRender minus RenderGame)", "ui.flushBatches", "ui.mouse",
	};
	static LONGLONG s_acc[COUNT] = {};
	static LONGLONG s_last = 0;
	static LONGLONG s_rgStart = 0;
	static LONGLONG s_rgLastDur = 0;
	static DWORD s_rgCount = 0;
	static DWORD s_frames = 0;
	static DWORD s_lastDump = 0;
	static FILE* s_fp = nullptr;
#ifdef AMERIA_PROBES_ON
	inline LONGLONG Now() { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart; }
#else
	inline LONGLONG Now() { return 0; } // probes off: no QPC, no file
#endif
	inline void Begin() { s_last = Now(); s_rgStart = s_last; }
	inline void Mark(int i) { const LONGLONG n = Now(); s_acc[i] += n - s_last; s_last = n; }
	inline void Add(int i, LONGLONG d) { s_acc[i] += d; }
	static void FrameEnd()
	{
#ifdef AMERIA_PROBES_ON
		++s_frames;
		const DWORD now = ELTimer_GetMSec();
		if (s_lastDump == 0) { s_lastDump = now; return; }
		if (now - s_lastDump < 1000 || s_frames == 0)
			return;
		s_lastDump = now;
		if (!s_fp)
		{
			ClientPath_EnsureDir(CLIENT_LOGS_DIR);
			const char* root = ClientPath_GetClientRoot();
			char absPath[MAX_PATH] = {};
			if (root && root[0])
			{
				_snprintf(absPath, sizeof(absPath) - 1, "%s\\%s", root, CLIENT_LOG_PATH("rendergame_split.txt"));
				s_fp = fopen(absPath, "w");
			}
			if (!s_fp)
				s_fp = fopen(CLIENT_LOG_PATH("rendergame_split.txt"), "w");
			if (!s_fp)
				return;
		}
		LARGE_INTEGER f; QueryPerformanceFrequency(&f);
		const double toMs = 1000.0 / (double)(f.QuadPart ? f.QuadPart : 1) / (double)s_frames;
		int order[COUNT];
		for (int i = 0; i < COUNT; ++i) order[i] = i;
		std::sort(order, order + COUNT, [](int a, int b) { return s_acc[a] > s_acc[b]; });
		double sum = 0.0;
		for (int i = 0; i < COUNT; ++i) sum += (double)s_acc[i] * toMs;
		SYSTEMTIME st; GetLocalTime(&st);
		fprintf(s_fp, "==== %02d:%02d:%02d frames=%u fps=%u sum=%.3f ms/frame phase=%s\n",
			st.wHour, st.wMinute, st.wSecond, (unsigned)s_frames, (unsigned)s_frames,
			sum, CPythonNetworkStream::Instance().GetPhaseName().c_str());
		for (int k = 0; k < COUNT; ++k)
		{
			const int i = order[k];
			const double ms = (double)s_acc[i] * toMs;
			if (ms < 0.005) continue;
			fprintf(s_fp, "  %7.3f ms  %s\n", ms, kNames[i]);
		}
		fflush(s_fp);
		memset(s_acc, 0, sizeof(s_acc));
		s_frames = 0;
#endif
	}
}
#define RGS_BEGIN() RgSplit::Begin()
#define RGS_MARK(x) RgSplit::Mark(RgSplit::x)
#else
#define RGS_BEGIN() ((void)0)
#define RGS_MARK(x) ((void)0)
#endif

void CPythonApplication::RenderGame()
{
	RENDER_COST_CPU_SCOPE(RCCPU_RENDER_GAME);
#ifdef ENABLE_DEBUG_OVERLAY
	struct SUiSceneTimer
	{
		unsigned long long t0;
		SUiSceneTimer() : t0(CDebugFrameStats::Instance().NowTicks()) {}
		~SUiSceneTimer()
		{
			CDebugFrameStats::Instance().AddUiSceneTicks(CDebugFrameStats::Instance().NowTicks() - t0);
		}
	} uiSceneTimer;
#endif
	RMT_SAMPLE(RenderGame);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_PRE);
	FrameRenderTrace::Mark("renderGame.begin");
	// v133: occlusion tests only inside the main camera pass (reflection / RT previews run outside it).
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetOcclusionPassActive(false);
	PROFILE_SCOPE(PROF_RENDER_GAME);
	GFXPERF_SCOPE(GFXPERF_SCENE);
	RGS_BEGIN();

#ifdef ENABLE_GLASS_TOOLTIP
	CGraphicBase::NotifyUIGlassNewFrame();
#endif

	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetInterfacePass(false);
		// Previous frame's FlyTrace/MSF can leave a linear sampler on s2. Terrain
		// is drawn before this frame's flies ? restore here so cascade SampleCmp
		// is valid for the whole ground pass (EXP orb "screen split").
		SHADERMANAGER.RestoreShadowComparisonSampler();
	}

	// RenderBackgrounds() removed from the frame: CRenderTarget::RenderModel()
	// (same frame, same m_visible/m_bProcessThisFrame gates) binds the RT, CLEARS
	// it and repaints the background before the model, so the earlier background
	// pass was always overwritten. It still cost an extra RT bind + clear + draw
	// per visible preview (draw_cost: ~4.7 ms GPU on the battle-pass preview).

	const auto fAspect = m_kWndMgr.GetAspect();
	const auto fFarClip = m_pyBackground.GetFarClip();
	const auto fFOV = CPythonSystem::Instance().GetFOVLevel();
	m_pyGraphic.SetPerspective(fFOV, fAspect, ComputeGameNearClip(), fFarClip);

	{
		PROFILE_SCOPE(PROF_RENDER_CULLING);
		CCullingManager::Instance().Process();
	}
	RGS_MARK(CULL);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_CULL);
	FrameRenderTrace::Mark("renderGame.culling");
	// Re-evaluate here too: Python may call RenderGame without UpdateGame on a
	// phase switch frame — never side-cull FX against a stale/intro frustum.
	CEffectManager::SetAttachedFrustumCull(
		m_pyBackground.IsMapReady()
		&& CPythonNetworkStream::Instance().GetPhaseName() == "Game");

	PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_CHARACTERS);
	{
		GFXPERF_SCOPE(GFXPERF_DEFORM);
		PROFILE_SCOPE(PROF_RENDER_DEFORM);
		DX11PASS_SCOPE(DX11PASS_MESH_DEFORM);
		{
			PROFILE_SCOPE(PROF_DEFORM_VISIBLE_CHARS);
			m_kChrMgr.Deform();
		}
		m_kRenderTargetManager.DeformModels();
	}
	RGS_MARK(DEFORM);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_DEFORM);
	FrameRenderTrace::Mark("renderGame.deform");

	CMapOutdoor *pMap = nullptr;
	if (m_pyBackground.IsMapReady())
	{
		pMap = &m_pyBackground.GetMapOutdoorRef();
	}

	if (pMap)
	{
		PROFILE_SCOPE(PROF_SHADOW_SETUP);
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_DYNAMIC_LIGHT)
		m_pyBackground.SkyUtilBackground();
#endif
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
		// DX11 planar water reflection (clip Z flushed in DisableClipPlane).
		// Counted in GFXPERF_BG (not SHADOW) so F9 SHADOW/CSM stays cast-only.
		{
			GFXPERF_SCOPE(GFXPERF_BG);
			const bool bWantReflect = WaterDebugWantPlanarReflect(
				Frustum::Instance().fWaterReflectEnable,
				Frustum::Instance().graphicsLevel);
			if (bWantReflect)
			{
				m_pyBackground.GetUnderwaterCamera();
				m_pyBackground.RenderWaterReflection();
				static DWORD s_dwLastReflOk = 0;
				const DWORD dwReflNow = ELTimer_GetMSec();
				if (dwReflNow - s_dwLastReflOk >= 2000)
				{
					s_dwLastReflOk = dwReflNow;
					WaterDebugNote("RenderWaterReflection OK gfx=%d reflect=%.2f mode=%s",
						Frustum::Instance().graphicsLevel,
						Frustum::Instance().fWaterReflectEnable,
						WaterDebugModeName(WaterDebugGetMode()));
				}
			}
			else
			{
				if (pMap)
					pMap->ClearWaterReflectVP();
				STATEMANAGER.DisableClipPlane(0);
				static DWORD s_dwLastReflSkip = 0;
				const DWORD dwSkipNow = ELTimer_GetMSec();
				if (dwSkipNow - s_dwLastReflSkip >= 2000)
				{
					s_dwLastReflSkip = dwSkipNow;
					WaterDebugNote("SKIP planar reflect mode=%s cfg=%.2f gfx=%d",
						WaterDebugModeName(WaterDebugGetMode()),
						Frustum::Instance().fWaterReflectEnable,
						Frustum::Instance().graphicsLevel);
				}
			}
		}
		STATEMANAGER.DisableClipPlane(0);
#endif
		RGS_MARK(WATER_REFL);
		// Puddles: advance growth, then render the planar reflection into the puddle texture. Must run HERE --
		// before the shadow-to-texture passes (which overwrite the device VIEW/PROJ transforms) and before the
		// main scene -- exactly like Nidavelir (RenderPuddleReflection before RenderCharacterShadowToTexture).
		{
			GFXPERF_SCOPE(GFXPERF_BG);
			pMap->UpdatePuddleReflection();
#if defined(__BL_FOG_FIX__)
			const bool bRenderPuddleReflection = !CPythonSystem::Instance().IsFogEnvironment();
#else
			const bool bRenderPuddleReflection = true;
#endif
			if (bRenderPuddleReflection
				&& Frustum::Instance().fPuddleEnable >= 0.5f
				&& (Frustum::Instance().puddleThreshold < 1.15f
					|| Frustum::Instance().icyDungeonReflection
					|| Frustum::Instance().iceSohanTexture)
				)
			{
				// Always bake puddle RT when bal?i are ON � gating on water-reflect
				// left terrain puddles as a matte film with no mirror on High/Ultra.
				m_pyBackground.RenderPuddleReflection();
			}
		}

		STATEMANAGER.DisableClipPlane(0);
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
		PipelineDebugCheckpoint("after_ReflectionBlock_ResetFFP");
#endif
		RGS_MARK(PUDDLE);

		GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_REFL);
		// Draw category ONLY for real CSM cast (not water/puddle reflection draws).
		{
			GFXPERF_SCOPE(GFXPERF_SHADOW);
			PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_SHADOWS);
			m_pyBackground.RenderCharacterShadowToTexture();
		}
		RGS_MARK(SHADOW_TEX);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_SHADOW);
	FrameRenderTrace::Mark("renderGame.shadow");
		// Clear SHADOWS category � otherwise sky/terrain inherit it (DX11 terrain had no tag).
		PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_OTHER);
	}


	m_pyGraphic.SetGameRenderState();
	m_pyGraphic.PushState();

	{
		long lx, ly;
		m_kWndMgr.GetMousePosition(lx, ly);
		m_pyGraphic.SetCursorPosition(lx, ly);
	}
	RGS_MARK(STATE_PUSH);

	if (pMap)
	{
		GFXPERF_SCOPE(GFXPERF_BG);
		{
			PROFILE_SCOPE(PROF_BG_SKY);
			pMap->RenderSky();
			// SkyMode shares vRenderFlags.x with CharacterShadowPass � clear after sky
			// so pitching up (more sky) cannot kill beach shadows for the rest of the frame.
			if (SHADERMANAGER.IsInitialized())
			{
				SHADERMANAGER.SetCharacterShadowPass(false);
				if (Frustum::Instance().shadowType < 2)
					SHADERMANAGER.SetClassicCookieShadow(true);
			}
		}
		RGS_MARK(SKY);
		{
			PROFILE_SCOPE(PROF_BG_BEFORE_LENSFLARE);
			if (CPythonNetworkStream::Instance().GetPhaseName() == "Game")
				pMap->RenderBeforeLensFlare();
			// Flare BeginUI can leave wrong samplers; terrain follows immediately.
			if (SHADERMANAGER.IsInitialized())
			{
				SHADERMANAGER.SetCharacterShadowPass(false);
				SHADERMANAGER.RestoreShadowComparisonSampler();
				if (Frustum::Instance().shadowType < 2)
					SHADERMANAGER.SetClassicCookieShadow(true);
				else
					SHADERMANAGER.SetClassicCookieShadow(false);
			}
		}
		RGS_MARK(FLARE_BEFORE);
		{
			PROFILE_SCOPE(PROF_BG_OTHER);
			pMap->RenderCloud();
		}
		RGS_MARK(CLOUD);
		GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_SKY);

		m_pyBackground.BeginEnvironment();
		// v133 Hi-Z: remember the main camera of this frame's depth.
		if (SHADERMANAGER.IsInitialized())
			SHADERMANAGER.CaptureHiZViewProj();
		GpuFrameTimer_MainBgPass() = true;
		m_pyBackground.Render();
		GpuFrameTimer_MainBgPass() = false;
		m_pyBackground.SetCharacterDirLight();
		RGS_MARK(BG_RENDER);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_BG);
	FrameRenderTrace::Mark("renderGame.background");
	}

	{
		GFXPERF_SCOPE(GFXPERF_CHARS_RENDER);
		DX11PASS_SCOPE(DX11PASS_MAIN_CHARS);
		PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_CHARACTERS);
		PROFILE_SCOPE(PROF_RENDER_CHARACTERS);
		m_kChrMgr.Render();
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
		PipelineDebugCheckpoint("after_Characters_Render");
#endif
		RGS_MARK(CHARS);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_CHR);
	FrameRenderTrace::Mark("renderGame.characters");
#ifdef AET2_GRASS_GPU
		// Grass AFTER characters + depth write: blades cover legs/paws (not "standing on top").
		// renderGrass==1 is enough ? do not also require graphicsLevel (can drift to 0 after logout).
		if (pMap
			&& Frustum::Instance().renderGrass == 1
			&& m_pyBackground.IsGrassMapAllowed())
		{
			Frustum::Instance().mapWithGrass = true;
			DX11PASS_SCOPE(DX11PASS_MAIN_GRASS);
			STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
			m_pyBackground.renderGrass();
			STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_FRONT);
		}
#endif
		RGS_MARK(GRASS);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_GRASS);
	FrameRenderTrace::Mark("renderGame.grass");
		// Water AFTER characters so the sheet covers submerged legs/hooves
		// (was drawn in map OnRender before chars ? "walking on water").
		if (pMap)
		{
			DX11PASS_SCOPE(DX11PASS_WATER_SURFACE);
			m_pyBackground.SetBackgroundDirLight();
			m_pyBackground.RenderWater();
		}
		RGS_MARK(WATER);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_WATER);
	FrameRenderTrace::Mark("renderGame.water");
		SHADERMANAGER.ResetPipelineAfter3DEffects();
		CGraphicBase::RestoreMainRenderTarget();
		m_kRenderTargetManager.RenderModels();
		if (SHADERMANAGER.IsInitialized())
		{
			SHADERMANAGER.SetInterfacePass(false);
			RestoreGameCameraMatrices();
		}
	}
	RGS_MARK(RT_MODELS);

	if (pMap)
	{
		m_pyBackground.SetBackgroundDirLight();
		{
			PROFILE_SCOPE(PROF_BG_SNOW);
			m_pyBackground.RenderSnow();
		}
		{
			PROFILE_SCOPE(PROF_RENDER_EFFECTS_MAP_FLUSH);
			pMap->RenderEffect();
		}
		m_pyBackground.EndEnvironment();
	}
	RGS_MARK(SNOW_MAPFX);

	PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_EFFECTS);
	{
		GFXPERF_SCOPE(GFXPERF_EFFECTS_RENDER);
		DX11PASS_SCOPE(DX11PASS_MAIN_EFFECTS);
		PROFILE_SCOPE(PROF_RENDER_EFFECTS);
		m_kEftMgr.Render();
		{
			GFXPERF_SCOPE(GFXPERF_ITEMS);
			m_pyItem.Render();
		}

#ifdef ENABLE_IKASHOP_RENEWAL
		m_pyOfflineshop.RenderEntities();
#endif
	}
	RGS_MARK(EFFECTS);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_EFX);
	FrameRenderTrace::Mark("renderGame.effects");

	{
		PROFILE_SCOPE(PROF_RENDER_FLYING);
		m_FlyingManager.Render();
	}
	RGS_MARK(FLYING);

	// FLY_EXP / FlyTrace leave PARTICLE_PCT + DESTBLEND_ONE and can unbind OM.
	// RestoreAfterParticlePass already ForceMain's - do not call ForceMain again.
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.RestoreAfterParticlePass();
	else
		CGraphicBase::ForceMainBackbufferAndFullscreenViewport(0, 0);
	CGraphicBase::RestoreMainRenderTarget();

#ifdef ENABLE_SSAO
	// v133 Hi-Z occlusion: farthest-depth pyramid of this frame's world for the
	// grass / tree culling of the next frame. Depth must not be bound while read.
	if (pMap && SHADERMANAGER.IsInitialized())
	{
		GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_POST);
		ID3D11DeviceContext* pHiZCtx = SHADERMANAGER.GetActiveContext();
		ID3D11RenderTargetView* pHiZRTV = nullptr;
		ID3D11DepthStencilView* pHiZDSV = nullptr;
		if (pHiZCtx)
			pHiZCtx->OMGetRenderTargets(1, &pHiZRTV, &pHiZDSV);
		if (ID3D11ShaderResourceView* pHiZDepth = CGraphicBase::ResolveAndGetDepthSRV())
		{
			if (pHiZCtx)
				pHiZCtx->OMSetRenderTargets(pHiZRTV ? 1u : 0u, pHiZRTV ? &pHiZRTV : nullptr, nullptr);
			SHADERMANAGER.BuildHiZ(pHiZDepth);
		}
		if (pHiZCtx)
			pHiZCtx->OMSetRenderTargets(pHiZRTV ? 1u : 0u, pHiZRTV ? &pHiZRTV : nullptr, pHiZDSV);
		if (pHiZRTV)
			pHiZRTV->Release();
		if (pHiZDSV)
			pHiZDSV->Release();
		GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_HIZ);
	}
#endif

	if (pMap)
	{
		PROFILE_SCOPE(PROF_RENDER_LENSFLARE);
		m_pyBackground.BeginEnvironment();
		pMap->RenderPCBlocker();
		m_pyBackground.EndEnvironment();

		{
			PROFILE_SCOPE(PROF_BG_AFTER_LENSFLARE);
			if (CPythonNetworkStream::Instance().GetPhaseName() == "Game")
				pMap->RenderAfterLensFlare();
			else
				SHADERMANAGER.SetGodRaysEnabled(false);
			pMap->RenderScreenFiltering();
		}
	}
	RGS_MARK(FLARE_AFTER);


#ifdef ENABLE_BLOOM
	if (m_pyBackground.IsMapReady()
		&& CPythonNetworkStream::Instance().GetPhaseName() == "Game")
	{
		CGraphicBase::ApplyWorldPostFX();
	}
	else
	{
		SHADERMANAGER.SetGodRaysEnabled(false);
	}
#endif
	RGS_MARK(POSTFX);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_POST);
	FrameRenderTrace::Mark("renderGame.postfx");
	// PostFX ResolveMSAA unbinds OM. One heal for damage/UI.
	// RenderDamageEffect() already restores after it draws - no third heal.
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.RestoreAfterParticlePass();
	else
		CGraphicBase::ForceMainBackbufferAndFullscreenViewport(0, 0);

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
	RenderDamageEffect();
#endif
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetHudDebugRtVisibleCount(m_kRenderTargetManager.CountVisible());
	RGS_MARK(DAMAGE_END);
	GpuFrameTimer_Mark(CGraphicBase::GetContext(), GPU_SEG_END);
	FrameRenderTrace::Mark("renderGame.end");
#ifdef ENABLE_DEBUG_OVERLAY
	RgSplit::s_rgLastDur = RgSplit::Now() - RgSplit::s_rgStart;
	++RgSplit::s_rgCount;
#endif
}

void CPythonApplication::RestoreGameCameraMatrices()
{
	CGraphicBase::RestoreMainRenderTarget();
	SHADERMANAGER.ResetPipelineAfter3DEffects();
	SHADERMANAGER.SetReflectionClipZ(0.0f);
	const float fAspect = m_kWndMgr.GetAspect();
	const float fFarClip = m_pyBackground.IsMapReady() ? m_pyBackground.GetFarClip() : 58000.0f;
	const float fFOV = CPythonSystem::Instance().GetFOVLevel();
	m_pyGraphic.SetPerspective(fFOV, fAspect, ComputeGameNearClip(), fFarClip);
	m_pyGraphic.UpdateViewMatrix();
}

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
void CPythonApplication::RenderDamageEffect()
{
	m_kEftMgr.UpdateDamageEffect();

	if (m_kEftMgr.IsDamageEffectSetEmpty())
	{
		SHADERMANAGER.HudDebugNoteDamage(true, false);
		return;
	}

	SHADERMANAGER.HudDebugNoteDamage(false, true);

	// Isolate camera: do not leave perspective/particle blend on the HUD.
	// Do not call SetGameRenderState() � it disables blending (opaque black UI).
	m_pyGraphic.PushState();
	RestoreGameCameraMatrices();
	STATEMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	STATEMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	STATEMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	STATEMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	// Damage digits must draw over metin/mob meshes � depth OFF.
	STATEMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	STATEMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.BeginParticle();
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
	SHADERMANAGER.CommitRenderState();

	m_kEftMgr.RenderDamageEffect();
	m_kEftMgr.CleanupDamageEffect();

	m_pyGraphic.PopState();
	// Reference: End() after particle/damage so HUD never keeps PARTICLE bound.
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.RestoreAfterParticlePass();
	m_pyGraphic.SetInterfaceRenderState();
	CGraphicBase::RestoreMainRenderTarget();
}
#endif

#ifdef ENABLE_DEBUG_OVERLAY
static unsigned long long HoleNow()
{
	return CDebugFrameStats::Instance().NowTicks();
}

static void HoleAdd(int hole, unsigned long long t0)
{
	CDebugFrameStats::Instance().AddHoleTicks(hole, HoleNow() - t0);
}
#endif

float CPythonApplication::ComputeGameNearClip()
{
	const float fFOV = CPythonSystem::Instance().GetFOVLevel();
	float fPitch = 30.0f;
	float fDistance = 1500.0f;
	if (CCamera* pkCam = CCameraManager::Instance().GetCurrentCamera())
	{
		fPitch = pkCam->GetPitch();
		fDistance = pkCam->GetDistance();
	}

	// Stock Metin2 near=100 punches a hole through the ground when FOV is wide
	// or the camera is nearly flat ? that reads as "under the map". Pull the
	// near plane in so the terrain mesh keeps covering the view.
	float fNear = 100.0f;
	if (fFOV > 40.0f)
		fNear -= (fFOV - 40.0f) * 1.20f;
	if (fPitch < 28.0f)
		fNear -= (28.0f - fPitch) * 2.20f;
	if (fDistance > 1800.0f)
		fNear -= fMIN(35.0f, (fDistance - 1800.0f) * 0.012f);

	if (fNear < 8.0f)
		fNear = 8.0f;
	if (fNear > 100.0f)
		fNear = 100.0f;
	return fNear;
}

void CPythonApplication::UpdateGame()
{
	HANG_SCOPE("UpdateGame");
	m_kEftMgr.BeginUpdateFrame();

	// Perspective 30?100 widens the frustum a lot ? compress mesh LOD bands by FOV
	// so mid-screen actors drop poly sooner (angular size), without hiding FX/names.
	{
		const float fFOV = CPythonSystem::Instance().GetFOVLevel();
		const float fScale = fFOV / 30.0f; // 1.0 @30�, ~3.3 @100�
		CGrannyLODController::SetViewFovScale(fScale);
	}

#ifdef AETHERUM2_SYSTEM_GRAFIC
	// Keep Frustum locked to Low/High � drift (grass/CSM/water) made presets feel identical.
	CPythonSystem::Instance().EnsureGraphicsFrustumSynced();
#endif
#ifdef AET2_GRASS_GPU
	// Relogin can leave an empty carpet while High is still selected ? re-arm each frame.
	m_pyBackground.SyncGrassForCurrentMap();
#endif

	POINT ptMouse;
	GetMousePosition(&ptMouse);

	CGraphicTextInstance::Hyperlink_UpdateMousePos(ptMouse.x, ptMouse.y);

	//if (m_isActivateWnd)
	{
		CScreen s;
		float fAspect = UI::CWindowManager::Instance().GetAspect();
		float fFarClip = CPythonBackground::Instance().GetFarClip();

		float fFOV = CPythonSystem::Instance().GetFOVLevel();
		s.SetPerspective(fFOV, fAspect, ComputeGameNearClip(), fFarClip);
		s.BuildViewFrustum();
	}
	// Frustum above = live game camera → attached FX may use it for side culling.
	// Select/Login/Loading use PushState cameras: keep eye-plane-only culling there.
	CEffectManager::SetAttachedFrustumCull(
		m_pyBackground.IsMapReady()
		&& CPythonNetworkStream::Instance().GetPhaseName() == "Game");

	TPixelPosition kPPosMainActor;
	m_pyPlayer.NEW_GetMainActorPosition(&kPPosMainActor);

	{
		GFXPERF_SCOPE(GFXPERF_UPD_CHARS);
		PROFILE_SCOPE(PROF_UPD_CHARS);
#ifdef ENABLE_DEBUG_OVERLAY
		const unsigned long long tChars = HoleNow();
#endif
		m_kChrMgr.Update();
#ifdef ENABLE_DEBUG_OVERLAY
		HoleAdd(HOLE_CHARS, tChars);
#endif
	}

	{
		GFXPERF_SCOPE(GFXPERF_UPD_OTHER);
		PROFILE_SCOPE(PROF_UPD_OTHER);
#ifdef ENABLE_IKASHOP_RENEWAL
		m_pyOfflineshop.UpdateEntities();
#endif

		m_kRenderTargetManager.UpdateModels();

		m_pyBackground.Update(kPPosMainActor.x, kPPosMainActor.y, kPPosMainActor.z);

		m_GameEventManager.SetCenterPosition(kPPosMainActor.x, kPPosMainActor.y, kPPosMainActor.z);
		m_GameEventManager.Update();

		m_pyPlayer.Update();

#ifdef ENABLE_PATH_FINDING
		CPythonPathFinding::Instance().Update();
#endif

		m_pyPlayer.NEW_GetMainActorPosition(&kPPosMainActor);
		SetCenterPosition(kPPosMainActor.x, kPPosMainActor.y, kPPosMainActor.z);
		
#if defined(__BL_BATTLE_ROYALE__)
		PythonBattleRoyaleManager::Instance().Update();
#endif
	}

	{
		GFXPERF_SCOPE(GFXPERF_UPD_EFFECTS);
		PROFILE_SCOPE(PROF_UPD_EFFECTS);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		CPerfSystem::Instance().Telemetry().BeginScope(SPerfScopeId::kParticle);
#endif
		// Fly first so UpdateAttachInstance writes the effect matrix before
		// EffectManager sims FLY_EXP/HP/SP particles (was 1-frame stale / empty).
		m_FlyingManager.Update();
		m_kEftMgr.Update();
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		CPerfSystem::Instance().Telemetry().EndScope(SPerfScopeId::kParticle);
#endif
		{
			GFXPERF_SCOPE(GFXPERF_ITEMS);
			m_pyItem.Update(ptMouse);
		}
	}
}

void CPythonApplication::SkipRenderBuffering(DWORD dwSleepMSec)
{
	m_dwBufSleepSkipTime=ELTimer_GetMSec()+dwSleepMSec;
}

void CPythonApplication::ResetFrameSchedule()
{
	m_bResetFrameSchedule = true;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	ResetOriginsFpsClocks();
#endif
}

bool CPythonApplication::IsMinimizedWnd() const
{
	return m_isMinimizedWnd;
}

bool CPythonApplication::IsRenderBufferingSkipped() const
{
	return ELTimer_GetMSec() <= m_dwBufSleepSkipTime;
}

void CPythonApplication::RenderSpecial() 
{
	m_kChrMgr.Render();
	m_pyItem.Render();
	m_FlyingManager.Render();
}

void CPythonApplication::RenderUiOnly()
{
	if (!m_pyGraphic.Begin())
		return;

	m_pyGraphic.SetInterfaceRenderState();
	OnUIRender();
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	CGraphicImageInstance::FlushDeferredUIBatch();
#endif
#ifdef ENABLE_FIX_MOBS_LAG
	CGraphicTextInstance::FlushUiFontBatch();
#endif
	OnMouseRender();
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	CGraphicImageInstance::FlushDeferredUIBatch();
#endif
#ifdef ENABLE_FIX_MOBS_LAG
	CGraphicTextInstance::FlushUiFontBatch();
#endif
	m_pyGraphic.End();
	m_pyGraphic.Show();
}

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
static bool ShouldRenderUiWhileDeviceUnavailable(const CPythonApplication& app)
{
	if (CPythonNetworkStream::Instance().HasLoadingPhaseWindow())
		return true;

	const std::string& phase = CPythonNetworkStream::Instance().GetPhaseName();
	if (phase == "Loading" || phase == "HandShake" || phase == "Login" || phase == "Select")
		return true;

#ifdef ENABLE_FIX_MOBS_LAG
	if (app.IsInMapTransitionGracePeriod())
		return true;
#endif

	return false;
}
#endif

bool CPythonApplication::Process()
{
	FrameRenderTrace::FrameScope frameRenderTraceScope;
	RENDER_COST_CPU_SCOPE(RCCPU_FRAME);
#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG
	SRenderCostHitchScope _rcHitchScope;
#endif
	HANG_HEARTBEAT("Process");
#ifdef ENABLE_FIX_MOBS_LAG
	{
		static bool s_hangGrace = false;
		const bool grace = IsInMapTransitionGracePeriod();
		if (grace && !s_hangGrace)
		{
			HANG_SET_MAP_TRANSITION(true);
			s_hangGrace = true;
		}
		else if (!grace && s_hangGrace)
		{
			HANG_SET_MAP_TRANSITION(false);
			s_hangGrace = false;
		}
	}
#endif
	// 	m_Profiler.Clear();
	FrameRenderTrace::Mark("process.setup");
	DWORD dwStart = ELTimer_GetMSec();
	// GFXPERF scopes are always on (~12 scopes = ~24 QPC reads/frame, well under 1 us):
	// they feed perf_bench.txt, the F9 GFX panel and usage-ram-gpu log.
	if (!GraphicsPerfLog_IsCaptureEnabled())
		GraphicsPerfLog_SetCaptureEnabled(true);
#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG
	CDx11PassProfiler::Instance().SetForceEnabled(true);
#endif
#if defined(ENABLE_FPS_BOTTLENECK_LOG) && ENABLE_FPS_BOTTLENECK_LOG
	LARGE_INTEGER fpsBnFrameStart;
	QueryPerformanceCounter(&fpsBnFrameStart);
#endif

	///////////////////////////////////////////////////////////////////////////////////////////////////
	static DWORD	s_dwUpdateFrameCount = 0;
	static DWORD	s_dwRenderFrameCount = 0;
	static DWORD	s_dwFaceCount = 0;
	static UINT		s_uiLoad = 0;
	static DWORD	s_dwCheckTime = ELTimer_GetMSec();

	if (ELTimer_GetMSec() - s_dwCheckTime > 1000)
	{
		m_dwUpdateFPS		= s_dwUpdateFrameCount;
		m_dwRenderFPS		= s_dwRenderFrameCount;
		m_dwLoad			= s_uiLoad;
		m_dwFaceCount		= s_dwFaceCount / max(1, s_dwRenderFrameCount);
#ifdef ENABLE_TARGET_PING
		{
			static DWORD s_dwLastReportPingTime = 0;
			const DWORD dwNow = ELTimer_GetMSec();
			if (dwNow - s_dwLastReportPingTime >= 1000)
			{
				const DWORD dwPing = GetPingTime();
				if (dwPing > 0)
					CPythonNetworkStream::Instance().SendReportPingPacket(dwPing);
				s_dwLastReportPingTime = dwNow;
			}
		}
#endif

		s_dwCheckTime		= ELTimer_GetMSec();

		s_uiLoad = s_dwFaceCount = s_dwUpdateFrameCount = s_dwRenderFrameCount = 0;
	}

	// ---------------------------------------------------------------------------
	// Timing contract (Phase 1 — Origins / DX::StepTimer):
	//   Tick([]{}): sample QPC only. Empty callback on purpose — do NOT put
	//   UpdateGame / Render inside Tick (zip StepTimer-main would imply that).
	//   After Tick: SyncFromStepTimer → CTimer + m_fGlobalElapsedTime drive ani/FX.
	//   End of frame: WaitForNextFrame paces to SetTargetFPS (0 = Unlimited).
	//   FrameSkip schedule is permanently off; FPS comes from cost + pacing, not skip.
	//   SetFixedTimeStep stays OFF globally (multi-Update per display frame hurts stress).
	//   GAME_LOGIC_FPS (60) remains for motion-event / FX substeps only.
	// ---------------------------------------------------------------------------
	static BOOL s_bFrameSkip = false;

	if (m_bResetFrameSchedule)
	{
		s_bFrameSkip = false;
		m_bResetFrameSchedule = false;
	}

#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime1=ELTimer_GetMSec();
#endif
	DX::StepTimer& rkStepTimer = DX::StepTimer::instance();
	rkStepTimer.Tick([]() {});

	ELTimer_SetFrameMSec();

	m_fGlobalTime = static_cast<float>(rkStepTimer.GetTotalSeconds());
	m_fGlobalElapsedTime = static_cast<float>(rkStepTimer.GetElapsedSeconds());

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	CTimer::Instance().SyncFromStepTimer();
#else
	CTimer::Instance().Advance();
#endif

	DWORD updatestart = ELTimer_GetMSec();
#ifdef ENABLE_RENDER_PROFILE
	if (CRenderProfiler::Instance().IsRunning())
		CRenderProfiler::Instance().MarkWallFrameStart();
#endif
	{
#if defined(ENABLE_RENDER_PROFILE) || defined(ENABLE_DEBUG_OVERLAY)
		PROFILE_SCOPE(PROF_FRAME_UPDATE_TOTAL);
#endif
#ifdef ENABLE_DEBUG_OVERLAY
		const unsigned long long tUpdate = HoleNow();
#endif
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime2=ELTimer_GetMSec();
#endif
	// Network I/O
    FrameRenderTrace::Mark("net.process.begin");
	{
		HANG_SCOPE("Net.Process");
		GFXPERF_SCOPE(GFXPERF_NET);
#ifdef ENABLE_DEBUG_OVERLAY
		const unsigned long long tNet = HoleNow();
#endif
        FrameRenderTrace::Mark("net.stream.begin");
		m_pyNetworkStream.Process();
        FrameRenderTrace::Mark("net.stream.end");
		//m_pyNetworkDatagram.Process();

		m_kGuildMarkUploader.Process();

		m_kGuildMarkDownloader.Process();
		m_kAccountConnector.Process();
        FrameRenderTrace::Mark("net.process.end");
#if defined(ENABLE_VOICE_CHAT)
		m_VoiceChat.Process();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
		HoleAdd(HOLE_NET, tNet);
#endif
	}
#if defined(ENABLE_CLIENT_OPTIMIZATION)
	// v68: login/select screen is idle for seconds — preload PC race game data there
	// (one sub-step per frame) instead of after the login click. Loading/Game keep
	// their own paths in CPythonNetworkStream::OnProcess.
	if (!CPythonPlayerSettingsModule::IsGameDataLoaded())
	{
		const std::string& rstrPhase = m_pyNetworkStream.GetPhaseName();
		if (rstrPhase != "Loading" && rstrPhase != "Game")
			CPythonPlayerSettingsModule::ProcessIdlePreloadStep();
	}
#endif
	HANG_HEARTBEAT("AfterNet");
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime3=ELTimer_GetMSec();
#endif
	//////////////////////
	// Input Process
	// Keyboard
    FrameRenderTrace::Mark("input.keyboard.begin");
	UpdateKeyboard();
    FrameRenderTrace::Mark("input.keyboard.end");
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime4=ELTimer_GetMSec();
#endif
	// Mouse. Skip the UI pick when the cursor has not moved � that walk ran
	// every frame even while AFK, and camera-drag recenters the cursor so the
	// stored point is read back after OnMouseMove.
	POINT Point;
	if (GetCursorPos(&Point))
	{
		ScreenToClient(m_hWnd, &Point);
#ifdef ENABLE_DEBUG_OVERLAY
		const unsigned long long tMouse = HoleNow();
#endif
		static long s_lastMouseX = -100000;
		static long s_lastMouseY = -100000;
		if (Point.x != s_lastMouseX || Point.y != s_lastMouseY)
			OnMouseMove(Point.x, Point.y);
		POINT pointAfter;
		if (GetCursorPos(&pointAfter))
		{
			ScreenToClient(m_hWnd, &pointAfter);
			s_lastMouseX = pointAfter.x;
			s_lastMouseY = pointAfter.y;
		}
		else
		{
			s_lastMouseX = Point.x;
			s_lastMouseY = Point.y;
		}
#ifdef ENABLE_DEBUG_OVERLAY
		HoleAdd(HOLE_MOUSE, tMouse);
#endif
	}
	//////////////////////
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime5=ELTimer_GetMSec();
#endif
	//!@# Alt+Tab ?? SetTransfor ???? ??? ???? ????? ???? - [levites]
	//if (m_isActivateWnd)
	// Camera AFTER character update � see second call below OnUIUpdate.
#ifdef ENABLE_DEBUG_OVERLAY
	const unsigned long long tRes = HoleNow();
#endif
	{
		GFXPERF_SCOPE(GFXPERF_RESOURCE);
        FrameRenderTrace::Mark("resource.update.begin");
		CResourceManager::Instance().Update();
        FrameRenderTrace::Mark("resource.update.end");
	}
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime7=ELTimer_GetMSec();
#endif
    FrameRenderTrace::Mark("input.mouse.update.begin");
	OnMouseUpdate();
    FrameRenderTrace::Mark("input.mouse.update.end");
#ifdef ENABLE_DEBUG_OVERLAY
	HoleAdd(HOLE_RES, tRes);
#endif
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime9=ELTimer_GetMSec();
#endif
	{
		HANG_SCOPE("OnUIUpdate");
		GFXPERF_SCOPE(GFXPERF_PY_UPDATE);
#ifdef ENABLE_DEBUG_OVERLAY
		const unsigned long long tUi = HoleNow();
#endif
		FrameRenderTrace::Mark("python.OnUIUpdate.begin");
		OnUIUpdate();
		FrameRenderTrace::Mark("python.OnUIUpdate.end");
#ifdef ENABLE_DEBUG_OVERLAY
		HoleAdd(HOLE_UI, tUi);
#endif
	}
	// Sync camera to SetCenterPosition from UpdateGame in this same frame.
	// Old order (camera before UI) lagged 1 frame: at FPS<40 / zoom-out the
	// character visibly trepidates on screen; at 40+ the lag is small enough to hide.
	// Late Drag-only sample while MMB dragging (not full OnMouseMove — that fought warp).
	{
		CCamera* pkCmr = CCameraManager::Instance().GetCurrentCamera();
		POINT ptCam;
		if (pkCmr && pkCmr->IsDraging() && GetCursorPos(&ptCam))
		{
			ScreenToClient(m_hWnd, &ptCam);
			POINT ptWarp;
			if (pkCmr->Drag(ptCam.x, ptCam.y, &ptWarp))
			{
				ClientToScreen(m_hWnd, &ptWarp);
				SetCursorPos(ptWarp.x, ptWarp.y);
			}
		}
	}
#ifdef ENABLE_DEBUG_OVERLAY
	const unsigned long long tCam = HoleNow();
#endif
	__UpdateCamera();
	OnCameraUpdate();
#ifdef ENABLE_DEBUG_OVERLAY
	HoleAdd(HOLE_CAMERA, tCam);
	HoleAdd(HOLE_UPDATE, tUpdate);
#endif
	HANG_HEARTBEAT("AfterUI");
	}
#ifdef __PERFORMANCE_CHECK__
	DWORD dwUpdateTime10=ELTimer_GetMSec();

	if (dwUpdateTime10-dwUpdateTime1>10)
	{
		static FILE* fp=fopen("perf_app_update.txt", "w");

		fprintf(fp, "AU.Total %d (Time %d)\n", dwUpdateTime10-dwUpdateTime1, ELTimer_GetMSec());
		fprintf(fp, "AU.TU %d\n", dwUpdateTime2-dwUpdateTime1);
		fprintf(fp, "AU.NU %d\n", dwUpdateTime3-dwUpdateTime2);
		fprintf(fp, "AU.KU %d\n", dwUpdateTime4-dwUpdateTime3);
		fprintf(fp, "AU.MP %d\n", dwUpdateTime5-dwUpdateTime4);
		fprintf(fp, "AU.RU %d\n", dwUpdateTime7-dwUpdateTime5);
		fprintf(fp, "AU.MU %d\n", dwUpdateTime9-dwUpdateTime7);
		fprintf(fp, "AU.UU %d\n", dwUpdateTime10-dwUpdateTime9);
		fprintf(fp, "----------------------------------\n");
		fflush(fp);
	}
#endif

	m_dwCurUpdateTime = ELTimer_GetMSec() - updatestart;

	// DX11 reference: never skip Present via schedule; FPS is capped by WaitForNextFrame.
	s_bFrameSkip = false;

	if (!s_bFrameSkip)
	{
#ifdef ENABLE_DEBUG_OVERLAY
		const unsigned long long tDev = HoleNow();
#endif
#ifdef ENABLE_OVERLOAD_PROTECTION
		if (!RenderProfileBypassGameOptimizations())
			OVERLOAD_PROTECT.BeginFrame(m_kChrMgr.GetAliveEntityCount());
#endif
#ifdef ENABLE_RENDER_PROFILE
		CRenderProfiler::Instance().BeginFrame();
#endif
		{
			// One scroll step per frame (UV/s * dt). Do not also call
			// AdvanceSpecularScroll in CharacterManager - that doubles the speed.
			float fSpecularMove = static_cast<float>(g_specularSpd * m_fGlobalElapsedTime);
			// Hitch clamp ? keep scroll readable at 0.55 UV/s.
			if (fSpecularMove > 0.12f)
				fSpecularMove = 0.12f;
			CGrannyMaterial::TranslateSpecularMatrix(fSpecularMove, fSpecularMove, 0.0f);
		}
#ifdef ENABLE_RAINBOW_WEAPON_TRACE
		CWeaponTrace::SetRainbowMode(CPythonSystem::Instance().IsWeaponTraceRainbow());
		if (CWeaponTrace::IsRainbowMode())
			CWeaponTrace::ProcessRainbowColor();
#endif
		DWORD dwRenderStartTime = ELTimer_GetMSec();
		bool canRender = true;
		CPythonBackground& rkBG = CPythonBackground::Instance();
		// Never Present while minimized � otherwise client can hang (Not Responding).
		if (m_isMinimizedWnd)
		{
			canRender = false;
		}
		else
		{
#ifdef ENABLE_FIX_MOBS_LAG
			// Do not Reset() D3D while unfocused (Discord etc.) � it drops sky/textures and stutters
			if (ShouldApplyInactiveBackgroundOptimizations(*this))
			{
				if (m_pyGraphic.IsLostDevice())
				{
					rkBG.ReleaseCharacterShadowTexture();
#ifdef ENABLE_ENTITY_OUTLINE
					CEntityOutlineRenderer::Instance().ReleaseTextures();
#endif
					if (m_pyGraphic.RestoreDevice())
					{
						CResourceManager::Instance().RestoreDeviceObjects();
						rkBG.CreateCharacterShadowTexture();
#ifdef ENABLE_ENTITY_OUTLINE
						CEntityOutlineRenderer::Instance().CreateTextures();
#endif
					}
					else
						canRender = false;
				}
			}
			else if (DEVICE_STATE_OK != CheckDeviceState())
			{
				canRender = false;

				if (m_pyGraphic.RestoreDevice())
				{
					CResourceManager::Instance().RestoreDeviceObjects();
					rkBG.CreateCharacterShadowTexture();
#ifdef ENABLE_ENTITY_OUTLINE
					CEntityOutlineRenderer::Instance().CreateTextures();
#endif
				}
				else
				{
					canRender = false;
				}
			}
#else
			if (m_pyGraphic.IsLostDevice())
			{
				CPythonBackground& rkBG = CPythonBackground::Instance();
				rkBG.ReleaseCharacterShadowTexture();
#ifdef ENABLE_ENTITY_OUTLINE
				CEntityOutlineRenderer::Instance().ReleaseTextures();
#endif

				if (m_pyGraphic.RestoreDevice())
				{
					CResourceManager::Instance().RestoreDeviceObjects();
					rkBG.CreateCharacterShadowTexture();
#ifdef ENABLE_ENTITY_OUTLINE
					CEntityOutlineRenderer::Instance().CreateTextures();
#endif
				}
				else
				{
					canRender = false;
				}
			}
#endif
		}

		if (!IsActive())
			SkipRenderBuffering(3000);

#ifdef ENABLE_DEBUG_OVERLAY
		HoleAdd(HOLE_DEV, tDev);
#endif
		// ??????? �?????? ?????? ???? ?�??????? ??????? ???? ??�?
		if (!canRender)
		{
			// Skip any D3D work while minimized (device/HWND invalid for Present).
			if (!m_isMinimizedWnd)
			{
#ifdef ENABLE_FIX_MOBS_LAG
				// Unfocused: keep last full frame on screen instead of a stripped-down pass
				if (!ShouldApplyInactiveBackgroundOptimizations(*this))
#endif
				{
					RenderSpecial();
				}

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
				// RenderUiOnly() calls Show()/Present — count it so GetRenderFPS matches NVIDIA/RTSS.
				if (ShouldRenderUiWhileDeviceUnavailable(*this))
				{
					RenderUiOnly();
					++s_dwRenderFrameCount;
				}
#endif
			}

			SkipRenderBuffering(3000);
		}
		else
		{
			bool graphicFrameBegun = false;
			{
#ifdef ENABLE_RENDER_PROFILE
				PROFILE_SCOPE(PROF_FRAME_RENDER_UI_TOTAL);
#endif
				{
					PROFILE_SCOPE(PROF_FRAME_SETUP);
#ifdef ENABLE_DEBUG_OVERLAY
					const unsigned long long tCull = HoleNow();
#endif
					{
						GFXPERF_SCOPE(GFXPERF_CULL);
						CCullingManager::Instance().Update();
					}
#ifdef ENABLE_DEBUG_OVERLAY
					HoleAdd(HOLE_CULL, tCull);
#endif
				}
#ifdef ENABLE_DEBUG_OVERLAY
				const unsigned long long tBegin = HoleNow();
#endif
				const bool bFrameBegan = m_pyGraphic.Begin();
#ifdef ENABLE_DEBUG_OVERLAY
				HoleAdd(HOLE_BEGIN, tBegin);
#endif
				if (bFrameBegan)
				{
					graphicFrameBegun = true;
					GpuFrameTimer_Begin(CGraphicBase::GetDevice(), CGraphicBase::GetContext());
#if defined(ENABLE_RENDER_PROFILE) || defined(ENABLE_DEBUG_OVERLAY)
				STATEMANAGER.ResetDrawCallCount();
				STATEMANAGER.ResetTriangleCount();
				CEffectInstance::ResetRenderingEffectCount();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
				// Deform vertex sum only needed while overlay/GfxPerf capture is live.
				if (CDebugFrameStats::Instance().IsTracking()
					|| CDebugOverlay::Instance().IsVisible()
					|| CDebugOverlay::Instance().IsGfxPerfVisible())
					CGrannyModelInstance::ResetDeformVertexSum();
				if (CDebugFrameStats::Instance().IsTracking())
					CDebugFrameStats::Instance().BeginFrame();
#endif

				// Always clear color+depth (Release used to clear depth only ? UI trail / hall-of-mirrors).
#ifdef ENABLE_DEBUG_OVERLAY
				const unsigned long long tClear = HoleNow();
#endif
				m_pyGraphic.SetClearColor(0.0f, 0.0f, 0.0f);
				{
					DX11PASS_SCOPE(DX11PASS_FRAME_CLEAR);
					m_pyGraphic.Clear();
				}
#ifdef ENABLE_DEBUG_OVERLAY
				HoleAdd(HOLE_BEGIN, tClear);
#endif

#ifdef ENABLE_GLASS_TOOLTIP
				// Select/login never call RenderGame — without this, glass latches the
				// first capture forever (black after minimize/resize recreate).
				CGraphicBase::NotifyUIGlassNewFrame();
#endif

				/////////////////////
				// Interface
				m_pyGraphic.SetInterfaceRenderState();

#ifdef ENABLE_DEBUG_OVERLAY
				DWORD dwPreUIDrawCalls = STATEMANAGER.GetDrawCallCount();
#endif
				{
					PROFILE_SCOPE(PROF_UI_WINDOWS);
					GFXPERF_SCOPE(GFXPERF_PY_RENDER);
#ifdef ENABLE_DEBUG_OVERLAY
					const unsigned long long tUiPass = CDebugFrameStats::Instance().NowTicks();
#endif
					RENDER_COST_CPU_SCOPE(RCCPU_UI_RENDER);
#ifdef ENABLE_DEBUG_OVERLAY
					const LONGLONG rgsUi0 = RgSplit::Now();
					const DWORD rgsCount0 = RgSplit::s_rgCount;
#endif
					FrameRenderTrace::Mark("python.OnUIRender.begin");
					OnUIRender();
					FrameRenderTrace::Mark("python.OnUIRender.end");
#ifdef ENABLE_DEBUG_OVERLAY
					{
						const LONGLONG rgsUi1 = RgSplit::Now();
						const LONGLONG dGame = (RgSplit::s_rgCount != rgsCount0) ? RgSplit::s_rgLastDur : 0;
						const LONGLONG dUi = (rgsUi1 - rgsUi0) - dGame;
						RgSplit::Add(RgSplit::UI_ONRENDER_EXCL_GAME, dUi > 0 ? dUi : 0);
					}
					const LONGLONG rgsFl0 = RgSplit::Now();
#endif
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
					CGraphicImageInstance::FlushDeferredUIBatch();
#endif
#ifdef ENABLE_FIX_MOBS_LAG
					CGraphicTextInstance::FlushUiFontBatch();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
					RgSplit::Add(RgSplit::UI_FLUSH_AFTER, RgSplit::Now() - rgsFl0);
#endif
#ifdef ENABLE_DEBUG_OVERLAY
					CDebugFrameStats::Instance().AddUiPassTicks(CDebugFrameStats::Instance().NowTicks() - tUiPass);
#endif
				}
				if (SHADERMANAGER.IsInitialized())
					SHADERMANAGER.HudDebugEndFrame();
				// PROF_UI_WINDOWS: single scope (CWindowManager::Render), no duplicate in OnUIRender()
#ifdef ENABLE_DEBUG_OVERLAY
				DWORD dwUIDrawCalls = STATEMANAGER.GetDrawCallCount() - dwPreUIDrawCalls;
#endif
				{
					PROFILE_SCOPE(PROF_UI_MOUSE_FLUSH);
					DX11PASS_SCOPE(DX11PASS_UI);
					GFXPERF_SCOPE(GFXPERF_UI);
#ifdef ENABLE_DEBUG_OVERLAY
					struct SRgsMouse { LONGLONG t0 = RgSplit::Now(); ~SRgsMouse() { RgSplit::Add(RgSplit::UI_MOUSE, RgSplit::Now() - t0); RgSplit::FrameEnd(); } } rgsMouse;
#endif
					FrameRenderTrace::Mark("ui.mouse.begin");
					OnMouseRender();
					FrameRenderTrace::Mark("ui.mouse.end");
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
					CGraphicImageInstance::FlushDeferredUIBatch();
#endif
#ifdef ENABLE_FIX_MOBS_LAG
					CGraphicTextInstance::FlushUiFontBatch();
#endif
				}

				// Debug Overlay � skip counters/panels when all overlays are OFF
				RENDER_COST_CPU_SCOPE(RCCPU_GFX_END);
#ifdef ENABLE_DEBUG_OVERLAY
				if (CDebugFrameStats::Instance().IsTracking())
					CDebugFrameStats::Instance().EndFrame();
				if (CDebugOverlay::Instance().IsVisible() || CDebugOverlay::Instance().IsGfxPerfVisible()
					|| CPlayerTraceDebug::Instance().IsEnabled()
					|| CGrassDebugOverlay::Instance().IsEnabled()
					|| CCsmDebugOverlay::Instance().IsEnabled()
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
					|| CWaterDebugOverlay::Instance().IsEnabled()
#endif
					|| CMobTraceDebug::Instance().IsEnabled()
					|| CUiTraceDebug::Instance().IsEnabled())
				{
					if (CsmDebugIsOverlay() || CsmDebugGetMode() != 0)
					{
						SCsmDebugSnapshot csmSnap = {};
						csmSnap.mode = CsmDebugGetMode();
						csmSnap.shadowType = Frustum::Instance().shadowType;
						csmSnap.shadowLevel = (int)CPythonSystem::Instance().GetShadowLevel();
						csmSnap.shadowRange = Frustum::Instance().increaseShadowRangeFrustum;
						csmSnap.shadowOpacity = Frustum::Instance().shadowOpacity;
						{
							CCamera* pkCmr = CCameraManager::Instance().GetCurrentCamera();
							if (pkCmr)
							{
								csmSnap.camDistance = pkCmr->GetDistance();
								csmSnap.camPitch = pkCmr->GetPitch();
							}
						}
						if (CPythonBackground::Instance().IsMapReady())
						{
							CMapOutdoor& rkMap = CPythonBackground::Instance().GetMapOutdoorRef();
							csmSnap.cascadeCount = rkMap.GetShadowCascadeCount();
							const Vector3& sun = rkMap.GetShadowSunDir();
							csmSnap.sunDirX = sun.x;
							csmSnap.sunDirY = sun.y;
							csmSnap.sunDirZ = sun.z;
							for (int ci = 0; ci < 4; ++ci)
							{
								csmSnap.cascadeMapSize[ci] = rkMap.GetCascadeMapSize(ci);
								csmSnap.cascadeBase[ci] = rkMap.GetCascadeBaseSize(ci);
								csmSnap.cascadeOrtho[ci] = rkMap.GetCascadeBaseSize(ci);
								csmSnap.cascadeValid[ci] = rkMap.IsShadowCascadeValid(ci) ? 1 : 0;
							}
							const Vector3& anc = rkMap.GetShadowCascadeCenter(0);
							csmSnap.anchorX = anc.x;
							csmSnap.anchorY = anc.y;
							csmSnap.anchorZ = anc.z;
						}
						csmSnap.splits[0] = SHADERMANAGER.GetPerFrameData().vCascadeSplits.x;
						csmSnap.splits[1] = SHADERMANAGER.GetPerFrameData().vCascadeSplits.y;
						csmSnap.splits[2] = SHADERMANAGER.GetPerFrameData().vCascadeSplits.z;
						csmSnap.splits[3] = SHADERMANAGER.GetPerFrameData().vCascadeSplits.w;
						CsmDebugSetSnapshot(csmSnap);
						CsmDebugApplyToShaders();
						{
							static DWORD s_dwCsmLog = 0;
							const DWORD now = ELTimer_GetMSec();
							if (now - s_dwCsmLog >= 1000)
							{
								s_dwCsmLog = now;
								CsmDebugLog("frame map=%u/%u/%u/%u splits=%.0f/%.0f/%.0f/%.0f mode=%s",
									(unsigned)csmSnap.cascadeMapSize[0], (unsigned)csmSnap.cascadeMapSize[1],
									(unsigned)csmSnap.cascadeMapSize[2], (unsigned)csmSnap.cascadeMapSize[3],
									csmSnap.splits[0], csmSnap.splits[1], csmSnap.splits[2], csmSnap.splits[3],
									CsmDebugModeName(csmSnap.mode));
							}
						}
					}
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
					if (WaterDebugIsOverlay())
					{
						SWaterDebugSnapshot wSnap = WaterDebugGetSnapshot();
						wSnap.mode = WaterDebugGetMode();
						wSnap.graphicsLevel = Frustum::Instance().graphicsLevel;
						wSnap.graphicsWaterLevel = Frustum::Instance().graphicsWaterLevel;
						wSnap.fReflectEnable = Frustum::Instance().fWaterReflectEnable;
						wSnap.fWaterShaderEnable = Frustum::Instance().fWaterShaderEnable;
						wSnap.waterLevel = Frustum::Instance().waterLevel;
						WaterDebugSetSnapshot(wSnap);
						{
							static DWORD s_dwWaterLog = 0;
							const DWORD now = ELTimer_GetMSec();
							if (now - s_dwWaterLog >= 1000)
							{
								s_dwWaterLog = now;
								WaterDebugLog("frame mode=%s waterZ=%.1f reflect=%.2f gfx=%d",
									WaterDebugModeName(wSnap.mode), wSnap.waterLevel, wSnap.fReflectEnable, wSnap.graphicsLevel);
							}
						}
					}
#endif
					CDebugOverlay::Instance().SetDrawCallCount(STATEMANAGER.GetDrawCallCount());
					CDebugOverlay::Instance().SetTriangleCount(STATEMANAGER.GetTriangleCount());
					CDebugOverlay::Instance().SetUIDrawCalls(dwUIDrawCalls);
					CDebugOverlay::Instance().Render();
					CPlayerTraceDebug::Instance().Render();
					CGrassDebugOverlay::Instance().Render();
					CCsmDebugOverlay::Instance().Render();
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
					CWaterDebugOverlay::Instance().Render();
#endif
					CMobTraceDebug::Instance().Render();
					CUiTraceDebug::Instance().Render();
				}
#endif
				/////////////////////

				m_pyGraphic.End();
				}
			}

			if (graphicFrameBegun)
			{
				//DWORD t1 = ELTimer_GetMSec();
				{
					PROFILE_SCOPE(PROF_PRESENT);
					GFXPERF_SCOPE(GFXPERF_PRESENT);
#ifdef ENABLE_DEBUG_OVERLAY
					const unsigned long long tPresent = HoleNow();
#endif
					GpuFrameTimer_End(CGraphicBase::GetContext());
					FrameRenderTrace::Mark("dx11.present.begin");
					m_pyGraphic.Show();
					FrameRenderTrace::Mark("dx11.present.end");
					if (FrameRenderTrace::Enabled()) {
						FrameRenderTrace::Value("drawcalls.when_instrumented", (double)STATEMANAGER.GetDrawCallCount());
						FrameRenderTrace::Value("triangles.when_instrumented", (double)STATEMANAGER.GetTriangleCount());
					}
#ifdef ENABLE_DEBUG_OVERLAY
					HoleAdd(HOLE_PRESENT, tPresent);
#endif
#if defined(ENABLE_FPS_BOTTLENECK_LOG) && ENABLE_FPS_BOTTLENECK_LOG
					if (CGraphicDevice::InstancePtr())
						FpsBn_AddTicks(FPSBN_PRESENT, CGraphicDevice::Instance().GetLastPresentTicks());
#endif
				}
				//DWORD t2 = ELTimer_GetMSec();

#ifdef ENABLE_OVERLOAD_PROTECTION
				OVERLOAD_PROTECT.EndFrame();
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
				{
					CPerfSystem& perf = CPerfSystem::Instance();
#ifdef ENABLE_MESH_DEFORM_CS
					const CShaderManager::MeshDeformCSStats& ds = SHADERMANAGER.GetMeshDeformCSStats();
					perf.Telemetry().SetMeshDeformStats(ds.batchDispatches, ds.singleDispatches, ds.skippedCleanPalette);
					perf.Telemetry().AddComputeDispatches(ds.batchDispatches + ds.singleDispatches);
#endif
					if (perf.RenderStats())
						perf.RenderStats()->AddDrawCalls((uint32_t)STATEMANAGER.GetDrawCallCount());
					perf.Telemetry().SetVisibleCharacters(
						(uint32_t)CPythonCharacterManager::Instance().GetAliveEntityCount());
					perf.EndFrame();
#if defined(ENABLE_ENGINE_PERF_DIAG_LOG) && ENABLE_ENGINE_PERF_DIAG_LOG
					EnginePerfDiagLog_OnFrame();
#endif
				}
#endif
#if defined(ENABLE_ENGINE_PERF_DIAG_LOG) && ENABLE_ENGINE_PERF_DIAG_LOG \
	&& !(defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM)
				EnginePerfDiagLog_OnFrame();
#endif
#ifdef ENABLE_RENDER_PROFILE
				if (CRenderProfiler::Instance().IsRunning())
				{
					PROFILE_COUNTER_SET(PROF_COUNTER_DRAW_CALLS, STATEMANAGER.GetDrawCallCount());
					PROFILE_COUNTER_SET(PROF_COUNTER_TRIANGLES, STATEMANAGER.GetTriangleCount());
					PROFILE_COUNTER_SET(PROF_COUNTER_EFFECTS_RENDERED, CEffectInstance::GetRenderingEffectCount());
				}
				CRenderProfiler::Instance().EndFrame();
#endif

				DWORD dwRenderEndTime = ELTimer_GetMSec();

				static DWORD s_dwRenderCheckTime = dwRenderEndTime;
				static DWORD s_dwRenderRangeTime = 0;
				static DWORD s_dwRenderRangeFrame = 0;

				m_dwCurRenderTime = dwRenderEndTime - dwRenderStartTime;
				s_dwRenderRangeTime += m_dwCurRenderTime;
				++s_dwRenderRangeFrame;

				if (dwRenderEndTime-s_dwRenderCheckTime>1000)
				{
					m_fAveRenderTime=float(double(s_dwRenderRangeTime)/double(s_dwRenderRangeFrame));

					s_dwRenderCheckTime=ELTimer_GetMSec();
					s_dwRenderRangeTime=0;
					s_dwRenderRangeFrame=0;
				}

				DWORD dwCurFaceCount=m_pyGraphic.GetFaceCount();
				m_pyGraphic.ResetFaceCount();
				s_dwFaceCount += dwCurFaceCount;

				if (dwRenderEndTime <= m_dwBufSleepSkipTime)
				{
					if (-1 == m_iForceSightRange)
					{
#ifdef ENABLE_FIX_MOBS_LAG
						if (!ShouldApplyInactiveBackgroundOptimizations(*this))
#endif
							m_pyBackground.SetViewDistanceSet(0, GetConfiguredSightDistance());
					}
					else
						m_pyBackground.SetViewDistanceSet(0, float(m_iForceSightRange));
				}
				else if (dwCurFaceCount > 5000)
				{
					// ?????? ???? �??
					static float s_fBufRenderTime = 0.0f;

					float fCurRenderTime = m_dwCurRenderTime;

					if (fCurRenderTime > s_fBufRenderTime)
					{
						float fRatio = fMAX(0.5f, (fCurRenderTime - s_fBufRenderTime) / 30.0f);
						s_fBufRenderTime = (s_fBufRenderTime * (100.0f - fRatio) + (fCurRenderTime + 5) * fRatio) / 100.0f;
					}
					else
					{
						float fRatio = 0.5f;
						s_fBufRenderTime = (s_fBufRenderTime * (100.0f - fRatio) + fCurRenderTime * fRatio) / 100.0f;
					}

					// ???g?? ?????
					if (s_fBufRenderTime > 100.0f)
						s_fBufRenderTime = 100.0f;

					DWORD dwBufRenderTime = s_fBufRenderTime;

					if (m_isWindowed)
					{
						if (dwBufRenderTime>58)
							dwBufRenderTime=64;
						else if (dwBufRenderTime>42)
							dwBufRenderTime=48;
						else if (dwBufRenderTime>26)
							dwBufRenderTime=32;
						else if (dwBufRenderTime>10)
							dwBufRenderTime=16;
						else
							dwBufRenderTime=8;
					}

					// ???? ?????? ????? ??????????? ???? ?????
					// ??????? ??? ??? ???
					//if (m_dwCurRenderTime<dwBufRenderTime)
					//	Sleep(dwBufRenderTime-m_dwCurRenderTime);

					m_fAveRenderTime=s_fBufRenderTime;

					m_dwFaceAccCount += dwCurFaceCount;
					m_dwFaceAccTime += m_dwCurRenderTime;

					if (0 != m_dwFaceAccTime)
						m_fFaceSpd = (m_dwFaceAccCount / m_dwFaceAccTime);
					else
						m_fFaceSpd = 0.0f;

					// ?�? ??? ????
					if (-1 == m_iForceSightRange)
					{
#ifdef ENABLE_FIX_MOBS_LAG
						if (!ShouldApplyInactiveBackgroundOptimizations(*this))
#endif
						{
#if defined(__BL_FOG_FIX__)
							m_pyBackground.SetViewDistanceSet(0, GetConfiguredSightDistance());
#else
							static float s_fAveRenderTime = 16.0f;
							float fRatio=0.3f;
							s_fAveRenderTime=(s_fAveRenderTime*(100.0f-fRatio)+max(16.0f, m_dwCurRenderTime)*fRatio)/100.0f;

							const float fFar = GetConfiguredSightDistance();
							const float fNear = MIN_FOG;
							double dbAvePow=double(1000.0f/s_fAveRenderTime);
							double dbMaxPow=60.0;
							float fDistance=max(fNear+(fFar-fNear)*(dbAvePow)/dbMaxPow, fNear);
							if (fDistance > fFar)
								fDistance = fFar;
							m_pyBackground.SetViewDistanceSet(0, fDistance);
#endif
						}
					}
					// ?�? ???? ??????
					else
					{
						m_pyBackground.SetViewDistanceSet(0, float(m_iForceSightRange));
					}
				}
				else
				{
					// 10000 ?????? ???? ???????? ???? ??? ????? ???
#ifdef ENABLE_FIX_MOBS_LAG
					if (!ShouldApplyInactiveBackgroundOptimizations(*this))
#endif
						m_pyBackground.SetViewDistanceSet(0, GetConfiguredSightDistance());
				}

				++s_dwRenderFrameCount;
			}
		}
	}

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	if (CWarpChannelDebug::IsActive())
	{
		const bool inactiveOpt =
#ifdef ENABLE_FIX_MOBS_LAG
			ShouldApplyInactiveBackgroundOptimizations(*this);
#else
			false;
#endif
		char detail[128];
		snprintf(detail, sizeof(detail), "netPhase=%s", CPythonNetworkStream::Instance().GetPhaseName().c_str());
		CWarpChannelDebug::LogRenderFrame(!s_bFrameSkip, s_bFrameSkip != FALSE, inactiveOpt, detail);
	}
#endif

	{
#ifdef ENABLE_RENDER_PROFILE
		PROFILE_SCOPE(PROF_SLEEP_WAIT_OTHER);
#endif
#ifdef ENABLE_DEBUG_OVERLAY
		const unsigned long long tWait = HoleNow();
#endif
		// Phase 1 pacing: sleeps only when frame finished early vs SetTargetFPS.
		// HOLE_WAIT / FpsBn wait ticks rise under a high cap with spare GPU/CPU —
		// work buckets (upd/def/efx) must not; that proves real cost vs artificial cap.
		rkStepTimer.WaitForNextFrame();
#ifdef ENABLE_DEBUG_OVERLAY
		HoleAdd(HOLE_WAIT, tWait);
#endif
#if defined(ENABLE_FPS_BOTTLENECK_LOG) && ENABLE_FPS_BOTTLENECK_LOG
		FpsBn_AddTicks(FPSBN_WAIT, rkStepTimer.GetLastWaitTicks());
#endif
	}

	++s_dwUpdateFrameCount;

#ifdef ENABLE_RENDER_PROFILE
	if (CRenderProfiler::Instance().IsRunning())
	{
		if (s_bFrameSkip)
			CRenderProfiler::Instance().DiscardWallFrame();
		else
		{
			CRenderProfiler::Instance().CommitWallFrameIfPending();
			CRenderProfiler::Instance().DiscardWallFrame();
		}
	}
#endif

	s_uiLoad += ELTimer_GetMSec() - dwStart;
	STARTUP_LOG_FRAME(ELTimer_GetMSec() - dwStart);
#if ENABLE_STARTUP_CLIENT_FILE_LOG
	// v69 diag: phase transitions + slow frames on login / select / loading screens
	// (FIRST_VIEW only covers Game). Capped so it can never flood the log.
	{
		static std::string s_strLastPhase;
		static DWORD s_dwPhaseDropLines = 0;
		const std::string& rstrPh = m_pyNetworkStream.GetPhaseName();
		if (rstrPh != s_strLastPhase)
		{
			STARTUP_LOG("PHASE %s -> %s", s_strLastPhase.empty() ? "-" : s_strLastPhase.c_str(), rstrPh.c_str());
			s_strLastPhase = rstrPh;
		}
		const DWORD dwPhFrameMs = ELTimer_GetMSec() - dwStart;
		if (dwPhFrameMs >= 33 && rstrPh != "Game" && s_dwPhaseDropLines < 300)
		{
			++s_dwPhaseDropLines;
			STARTUP_LOG("PHASE_DROP phase=%s frameMs=%u", rstrPh.c_str(), dwPhFrameMs);
		}
	}
#endif

	{
		const DWORD frameMs = ELTimer_GetMSec() - dwStart;
#if defined(ENABLE_FPS_BOTTLENECK_LOG) && ENABLE_FPS_BOTTLENECK_LOG
		{
			LARGE_INTEGER fpsBnFrameEnd;
			QueryPerformanceCounter(&fpsBnFrameEnd);
			FpsBn_AddTicks(FPSBN_FRAME, fpsBnFrameEnd.QuadPart - fpsBnFrameStart.QuadPart);
			FpsBn_OnFrameEnd(frameMs);

			unsigned targetFps = 0;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
			targetFps = DX::StepTimer::instance().GetTargetFPS();
#else
			targetFps = m_iFPS;
#endif
			const int vsync = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().GetVSync() ? 1 : 0;
			const int tearSupp = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().IsTearingSupported() ? 1 : 0;
			const int tearUsed = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().WasLastPresentTearing() ? 1 : 0;
			const int windowed = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().IsWindowed() ? 1 : 0;
			float uiMs = 0.f, deformMs = 0.f, charsMs = 0.f, bgMs = 0.f;
#ifdef ENABLE_DEBUG_OVERLAY
			if (CDebugFrameStats::Instance().IsTracking())
			{
				uiMs = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_UI);
				deformMs = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_DEFORM);
				charsMs = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_CHARS);
				bgMs = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_BG);
			}
#endif
			unsigned draws = 0, tris = 0;
#if defined(ENABLE_RENDER_PROFILE) || defined(ENABLE_DEBUG_OVERLAY)
			draws = (unsigned)STATEMANAGER.GetDrawCallCount();
			tris = (unsigned)STATEMANAGER.GetTriangleCount();
#endif
			FpsBn_SetContext(targetFps, m_dwUpdateFPS, m_dwRenderFPS,
				vsync, tearSupp, tearUsed, windowed,
				m_kChrMgr.GetAliveEntityCount(),
				(unsigned)m_kEftMgr.GetEffectInstanceMapSize(),
				draws, tris, uiMs, deformMs, charsMs, bgMs,
				CPythonNetworkStream::Instance().GetPhaseName().c_str());
			FpsBn_FlushIfDue((float)DX::StepTimer::instance().GetFramesPerSecond());
		}
#endif
		if (GraphicsPerfLog_IsCaptureEnabled())
		{
			GraphicsPerfLog_OnFrameEnd(frameMs);

			static DWORD s_dwLastSnapMs = 0;
			const DWORD nowSnap = ELTimer_GetMSec();
			if (nowSnap - s_dwLastSnapMs >= 1000)
			{
				s_dwLastSnapMs = nowSnap;
				SGraphicsPerfSnapshot snap;
				ZeroMemory(&snap, sizeof(snap));
				snap.alive = m_kChrMgr.GetAliveEntityCount();
				snap.effects = (unsigned)m_kEftMgr.GetEffectInstanceMapSize();
				unsigned stones = 0;
				unsigned pcs = 0;
				for (CPythonCharacterManager::CharacterIterator it = m_kChrMgr.CharacterInstanceBegin();
					it != m_kChrMgr.CharacterInstanceEnd(); ++it)
				{
					CInstanceBase* p = *it;
					if (!p)
						continue;
					if (p->IsStone())
						++stones;
					else if (p->IsPC() && !p->IsPoly())
						++pcs;
				}
				snap.stones = stones;
#ifdef ENABLE_METIN_INSTANCED_FX
				{
					CMetinInstancedRenderer& metin = CMetinInstancedRenderer::Instance();
					snap.metinBatched = metin.GetLastInstanceCount();
					snap.metinReject = metin.GetLastRejectCount();
					snap.metinShadow = metin.GetLastShadowInstanceCount();
				}
#endif
				if (m_pyBackground.IsMapReady())
				{
					CMapOutdoor& rkMap = m_pyBackground.GetMapOutdoorRef();
					snap.shadowMapSize = rkMap.GetShadowMapSize();
					for (int ci = 0; ci < 4; ++ci)
						snap.cascadeSize[ci] = rkMap.GetCascadeMapSize(ci);
				}
				snap.shadowType = Frustum::Instance().shadowType;
				snap.treeShadow = Frustum::Instance().treeShadow;
				snap.shadowRange = Frustum::Instance().increaseShadowRangeFrustum;
				snap.targetFps = DX::StepTimer::instance().GetTargetFPS();
				snap.vsync = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().GetVSync() ? 1 : 0;
				snap.tearing = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().IsTearingSupported() ? 1 : 0;
				snap.msaa = (int)CGraphicBase::GetMSAALevel();
				snap.width = (unsigned)CPythonSystem::Instance().GetWidth();
				snap.height = (unsigned)CPythonSystem::Instance().GetHeight();
#if defined(ENABLE_RENDER_PROFILE) || defined(ENABLE_DEBUG_OVERLAY)
				snap.drawCalls = (unsigned)STATEMANAGER.GetDrawCallCount();
				snap.triangles = (unsigned)STATEMANAGER.GetTriangleCount();
#endif
				GraphicsPerfLog_SetSnapshot(snap);

				SPerfBenchContext bench;
				bench.phase = CPythonNetworkStream::Instance().GetPhaseName().c_str();
				bench.map = m_pyBackground.GetWarpMapName();
				bench.alive = snap.alive;
				bench.pcs = pcs;
				bench.effects = snap.effects;
				bench.groundItems = m_pyItem.GetGroundItemCount();
				bench.deadActors = m_kChrMgr.GetDeadInstanceCount();
				{
					static bool s_benchSysInfo = false;
					if (!s_benchSysInfo && CGraphicBase::GetDevice())
					{
						s_benchSysInfo = true;
						char adapter[256];
						GpuFrameTimer_DescribeAdapter(CGraphicBase::GetDevice(), adapter, sizeof(adapter), NULL);
						PerfBench_SetSystemInfo(adapter);
						PerfBench_ExtraProvider() = &GpuFrameTimer_FormatSegments;
					}
					unsigned gpuN = 0;
					const double gpuAvg = GpuFrameTimer_ConsumeAvgMs(&gpuN);
					bench.gpuMsSum = gpuAvg * (double)gpuN;
					bench.gpuSamples = gpuN;
				}
				bench.drawCalls = snap.drawCalls;
				bench.triangles = snap.triangles;
				bench.targetFps = snap.targetFps;
				bench.vsync = snap.vsync;
				bench.width = snap.width;
				bench.height = snap.height;
				bench.msaa = snap.msaa;
				PerfBench_SetContext(bench);
			}
			GraphicsPerfLog_FlushIfDue();
		}
		PerfBench_OnFrameEnd();

#if defined(ENABLE_PLAYER_FPSLAG_LOG) && ENABLE_PLAYER_FPSLAG_LOG
		// Always-on player/fake-player FPS lag dump ? logs/player-fpslag.txt
		{
			PlayerFpsLagLog_OnFrameEnd(frameMs);

			static DWORD s_dwPlayerLagMs = 0;
			const DWORD nowLag = ELTimer_GetMSec();
			if (nowLag - s_dwPlayerLagMs >= 1000)
			{
				s_dwPlayerLagMs = nowLag;

				SPlayerFpsLagSnapshot lag;
				ZeroMemory(&lag, sizeof(lag));
				lag.frameMs = (float)frameMs;
				lag.alive = m_kChrMgr.GetAliveEntityCount();
				lag.dead = m_kChrMgr.GetDeadInstanceCount();
				lag.effects = (unsigned)m_kEftMgr.GetEffectInstanceMapSize();
				lag.targetFps = DX::StepTimer::instance().GetTargetFPS();
				lag.vsync = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().GetVSync() ? 1 : 0;
				lag.width = (unsigned)CPythonSystem::Instance().GetWidth();
				lag.height = (unsigned)CPythonSystem::Instance().GetHeight();
				lag.renderPreset = CPythonSystem::Instance().GetRenderPreset();
#ifdef ENABLE_OVERLOAD_PROTECTION
				lag.overloadLevel = OVERLOAD_PROTECT.GetLevel();
#endif
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
				lag.flagPcs = 1;
#else
				lag.flagPcs = 0;
#endif
#if defined(MESH_DEFORM_BATCH_ALLOW_PC_BODY) && MESH_DEFORM_BATCH_ALLOW_PC_BODY
				lag.flagPcBodyBatch = 1;
#else
				lag.flagPcBodyBatch = 0;
#endif
#if defined(ENABLE_PC_CROWD_GEAR_LOD) && ENABLE_PC_CROWD_GEAR_LOD
				lag.flagGearLod = 1;
#else
				lag.flagGearLod = 0;
#endif
#if defined(MOB_SHARED_POSE_ALLOW_PC) && MOB_SHARED_POSE_ALLOW_PC
				lag.flagSharedPosePc = 1;
#else
				lag.flagSharedPosePc = 0;
#endif

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
				CMobSkinnedInstancedRenderer* pMob = nullptr;
				CPlayerSkinnedInstancedRenderer* pPlayer = nullptr;
				if (CMobSkinnedInstancedRenderer::Instance().IsActive())
					pMob = &CMobSkinnedInstancedRenderer::Instance();
				if (CPlayerSkinnedInstancedRenderer::Instance().IsActive())
					pPlayer = &CPlayerSkinnedInstancedRenderer::Instance();
				if (pMob)
				{
					lag.vsBatches = pMob->GetLastBatchCount();
					lag.vsInstances = pMob->GetLastInstanceCount();
					lag.vsDraws = pMob->GetLastDrawCount();
				}
				if (pPlayer)
				{
					lag.pcVsBatches = pPlayer->GetLastPcBatchCount();
					lag.pcVsInstances = pPlayer->GetLastPcInstanceCount();
					lag.pcVsDraws = pPlayer->GetLastPcDrawCount();
					lag.pcVsCollectOk = pPlayer->GetLastPcCollectOk();
					lag.pcVsCollectFail = pPlayer->GetLastPcCollectFail();
					lag.pcVsSharedBlocked = pPlayer->GetLastPcSharedBlocked();
					lag.vsBatches += pPlayer->GetLastBatchCount();
					lag.vsInstances += pPlayer->GetLastInstanceCount();
					lag.vsDraws += pPlayer->GetLastDrawCount();
				}
#endif
#ifdef ENABLE_MESH_DEFORM_CS
				{
					const auto& st = SHADERMANAGER.GetMeshDeformCSStats();
					lag.deformSingle = st.singleEntities;
					lag.deformBatch = st.batchEntities;
					lag.deformBatchDispatches = st.batchDispatches;
					lag.deformBatchEnqueued = st.batchEnqueued;
				}
#endif
#if defined(ENABLE_RENDER_PROFILE) || defined(ENABLE_DEBUG_OVERLAY)
				lag.drawsTotal = (unsigned)STATEMANAGER.GetDrawCallCount();
				lag.trisTotal = (unsigned)STATEMANAGER.GetTriangleCount();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
				if (CDebugFrameStats::Instance().IsTracking())
				{
					lag.drawsPC = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_PC);
					lag.trisPC = CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_PC);
					lag.drawsMob = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_MOB);
					lag.trisMob = CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_MOB);
					lag.drawsNpc = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_NPC);
					lag.trisNpc = CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_NPC);
					lag.drawsEfx = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_EFFECTS);
					lag.trisEfx = CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_EFFECTS);
					lag.msUpdChars = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_UPDATE);
					lag.msDeform = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_DEFORM);
					lag.msCharsRender = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_CHARS);
					lag.msEffectsRender = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_EFFECTS);
					lag.msText = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_TEXT);
					lag.msBg = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_BG);
					lag.msUi = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_UI);
					lag.msPresent = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_PRESENT);
				}
#endif
				{
					const SGraphicsPerfDisplay& gp = GraphicsPerfLog_LastDisplay();
					if (gp.valid)
					{
						lag.msEffectsUpdate = gp.ms[GFXPERF_UPD_EFFECTS];
						if (lag.msUpdChars <= 0.01f)
							lag.msUpdChars = gp.ms[GFXPERF_UPD_CHARS];
						if (lag.msDeform <= 0.01f)
							lag.msDeform = gp.ms[GFXPERF_DEFORM];
						if (lag.msCharsRender <= 0.01f)
							lag.msCharsRender = gp.ms[GFXPERF_CHARS_RENDER];
						if (lag.msEffectsRender <= 0.01f)
							lag.msEffectsRender = gp.ms[GFXPERF_EFFECTS_RENDER];
						if (lag.msPresent <= 0.01f)
							lag.msPresent = gp.ms[GFXPERF_PRESENT];
					}
				}

				for (CPythonCharacterManager::CharacterIterator it = m_kChrMgr.CharacterInstanceBegin();
					it != m_kChrMgr.CharacterInstanceEnd(); ++it)
				{
					CInstanceBase* p = *it;
					if (!p)
						continue;
					if (p->IsStone())
						++lag.stones;
					else if (p->IsEnemy() && !p->IsPC())
						++lag.enemies;
					if (!p->IsPC() || p->IsPoly())
						continue;
					++lag.pc;
					if (p->IsMountingHorse() || p->GetMountVnum() != 0)
						++lag.pcMounted;
					else
						++lag.pcOnFoot;

					CActorInstance& rkActor = p->GetGraphicThingInstanceRef();
					const unsigned lod = (unsigned)rkActor.GetLODControllerCount();
					lag.modelParts += lod;
					for (unsigned i = 0; i < lod; ++i)
					{
						CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
						if (!pLod || !pLod->isModelInstance())
							continue;
						CGrannyModelInstance* pMI = pLod->GetModelInstance();
						if (!pMI)
							continue;
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
						if (pMob && pMob->WasModelInstanced(pMI))
							++lag.partsInstanced;
						else
#endif
							++lag.partsSingle;
					}
				}

				PlayerFpsLagLog_FlushIfDue(lag);
			}
		}
#endif // ENABLE_PLAYER_FPSLAG_LOG

		{
			const SGraphicsPerfDisplay& disp = GraphicsPerfLog_LastDisplay();
			if (disp.valid)
				UsageRamGpuLog_SetFps(disp.fps);
			else
				UsageRamGpuLog_SetFps(DX::StepTimer::instance().GetFramesPerSecond());
			{
				unsigned int fpsCap = 0;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
				fpsCap = DX::StepTimer::instance().GetTargetFPS();
#else
				fpsCap = m_iFPS;
#endif
				const int vsync = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().GetVSync() ? 1 : 0;
				UsageRamGpuLog_SetContext(fpsCap, vsync, CPythonNetworkStream::Instance().GetPhaseName().c_str());
			}
			UsageRamGpuLog_FlushIfDue(CGraphicBase::GetDevice());
		}
#if (defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG) || (defined(ENABLE_MESSI_LOG) && ENABLE_MESSI_LOG)
		MessiLog_OnFrame(frameMs);
#endif
	}
	//m_Profiler.ProfileByScreen();
	return true;
}

#if (defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG) || (defined(ENABLE_MESSI_LOG) && ENABLE_MESSI_LOG)

struct SMessiFxAcc
{
	struct SRow
	{
		const char* file;
		int count;
		int particles;
		int meshes;
		int lights;
	};
	SRow rows[192];
	int nRows;
	int droppedUnique;
	int total;
	int particles;
	int meshes;
	int lights;
	struct SInst
	{
		DWORD id;
		const char* file;
		float x, y, z;
		int particles;
		int meshes;
		int lights;
	};
	SInst inst[240];
	int nInst;
	int instDropped;
};

static void MessiFxVisit(DWORD dwId, CEffectInstance* pEff, void* pUser)
{
	SMessiFxAcc* pAcc = (SMessiFxAcc*)pUser;
	if (!pAcc || !pEff)
		return;
	++pAcc->total;
	const int nPart = pEff->GetLiveParticleCount();
	const int nMesh = pEff->GetLiveMeshCount();
	const int nLight = pEff->GetLiveLightCount();
	pAcc->particles += nPart;
	pAcc->meshes += nMesh;
	pAcc->lights += nLight;

	const char* file = "?";
	CEffectData* pData = pEff->GetEffectData();
	if (pData && pData->GetFileName() && pData->GetFileName()[0])
		file = pData->GetFileName();

	int found = -1;
	for (int i = 0; i < pAcc->nRows; ++i)
	{
		if (pAcc->rows[i].file == file)
		{
			found = i;
			break;
		}
	}
	if (found >= 0)
	{
		++pAcc->rows[found].count;
		pAcc->rows[found].particles += nPart;
		pAcc->rows[found].meshes += nMesh;
		pAcc->rows[found].lights += nLight;
	}
	else if (pAcc->nRows < 192)
	{
		SMessiFxAcc::SRow& row = pAcc->rows[pAcc->nRows++];
		row.file = file;
		row.count = 1;
		row.particles = nPart;
		row.meshes = nMesh;
		row.lights = nLight;
	}
	else
	{
		++pAcc->droppedUnique;
	}

	if (pAcc->nInst < 240)
	{
		const Matrix& mat = pEff->GetGlobalMatrix();
		SMessiFxAcc::SInst& inst = pAcc->inst[pAcc->nInst++];
		inst.id = dwId;
		inst.file = file;
		inst.x = mat._41;
		inst.y = mat._42;
		inst.z = mat._43;
		inst.particles = nPart;
		inst.meshes = nMesh;
		inst.lights = nLight;
	}
	else
	{
		++pAcc->instDropped;
	}
}

static void MessiWriteSkeletonOnce(FILE* fp, CGrannyModelInstance* pMI)
{
	if (!fp || !pMI)
		return;
	const int boneCount = pMI->GetSkeletonBoneCount();
	if (boneCount <= 0)
		return;
	const char* skel = pMI->GetSkeletonName();
	if (!skel)
		skel = "";

	static const char* s_seen[96];
	static int s_seenN = 0;
	for (int i = 0; i < s_seenN; ++i)
	{
		if (s_seen[i] == skel)
			return;
	}
	if (s_seenN < 96)
		s_seen[s_seenN++] = skel;

	fprintf(fp, "  BONEDEF skel=%s count=%d names=", skel[0] ? skel : "-", boneCount);
	const int limit = (boneCount > 120) ? 120 : boneCount;
	for (int b = 0; b < limit; ++b)
	{
		const char* boneName = pMI->GetSkeletonBoneName(b);
		fprintf(fp, "%s%s", b ? "," : "", (boneName && boneName[0]) ? boneName : "-");
	}
	if (boneCount > limit)
		fprintf(fp, ",...+%d", boneCount - limit);
	fprintf(fp, "\n");
}

static int MessiActorBones(FILE* fp, CActorInstance& rkActor, bool bDetail, const char* tag, int* pSkelParts, int* pRigidParts)
{
	int sum = 0;
	int skelParts = 0;
	int rigidParts = 0;
	const DWORD lodCount = rkActor.GetLODControllerCount();
	for (DWORD i = 0; i < lodCount; ++i)
	{
		CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
		if (!pLod || !pLod->isModelInstance())
		{
			++rigidParts;
			continue;
		}
		CGrannyModelInstance* pMI = pLod->GetModelInstance();
		if (!pMI)
		{
			++rigidParts;
			continue;
		}
		const int bones = pMI->GetSkeletonBoneCount();
		sum += bones;
		if (bones > 0)
			++skelParts;
		else
			++rigidParts;
		if (bDetail && bones > 0)
		{
			MessiWriteSkeletonOnce(fp, pMI);
			const char* skel = pMI->GetSkeletonName();
			fprintf(fp, "    PART %s i=%u bones=%d mesh=%d skel=%s\n",
				(tag && tag[0]) ? tag : "body",
				i, bones, pMI->GetMeshCount(), (skel && skel[0]) ? skel : "-");
		}
	}
	if (pSkelParts)
		*pSkelParts = skelParts;
	if (pRigidParts)
		*pRigidParts = rigidParts;
	return sum;
}

static const char* RenderCostPassWhy(EDx11Pass pass, const CDx11PassProfiler::SPassWindowAvg& w)
{
	(void)w;
	switch (pass)
	{
	case DX11PASS_SHADOW_TOTAL:
	case DX11PASS_SHADOW_C0:
	case DX11PASS_SHADOW_C1:
	case DX11PASS_SHADOW_C2:
	case DX11PASS_SHADOW_C3:
		return "depth fill pe shadow map/cascade (RT*casters); crescut de shadowType/range/treeShadow";
	case DX11PASS_SHADOW_COOKIE:
		return "cookie/light mask extra pass";
	case DX11PASS_WATER_REFLECT:
		return "reflectie apa: re-draw scene in RT reflect (fillrate + scene submit)";
	case DX11PASS_WATER_REFRACT:
		return "refractie apa (daca e activ)";
	case DX11PASS_PUDDLE_REFLECT:
		return "reflectie baltoace: RT suplimentar";
	case DX11PASS_WATER_SURFACE:
		return "suprafata apei (shader + sample reflect/refract)";
	case DX11PASS_MAIN_TERRAIN:
		return "terrain splat/patches: fill ecran + texture blends";
	case DX11PASS_MAIN_AREA:
		return "cladiri/props area: draws + materials";
	case DX11PASS_MAIN_TREES:
		return "copaci/foliage (AthVeg/SpeedTree): vertex + alpha overdraw";
	case DX11PASS_MAIN_GRASS:
		return "iarba instanced: densitate * raza vizibila * overdraw";
	case DX11PASS_MAIN_CHARS:
		return "character meshes: skinning/deform + gear parts + draws";
	case DX11PASS_MAIN_EFFECTS:
		return "VFX: particles/meshes/lights live pe ecran";
	case DX11PASS_POSTFX_TOTAL:
	case DX11PASS_POSTFX_RESOLVE:
		return "resolve MSAA / full-screen pass pe backbuffer";
	case DX11PASS_POSTFX_SSAO:
		return "SSAO full-screen (depth sample cost)";
	case DX11PASS_POSTFX_GODRAYS:
		return "god rays full-screen";
	case DX11PASS_POSTFX_BLOOM:
		return "bloom blur pyramid";
	case DX11PASS_POSTFX_DOF:
		return "depth of field full-screen";
	case DX11PASS_POSTFX_SMAA:
		return "SMAA edge detect + blend";
	case DX11PASS_UI:
		return "UI widgets / text";
	case DX11PASS_PRESENT:
		return "Present/vsync wait sau compositor GPU";
	case DX11PASS_MESH_DEFORM:
		return "skinning caractere: Granny CPU + compute shader deform (GPU)";
	case DX11PASS_FRAME_CLEAR:
		return "clear backbuffer+depth; mare = GPU asteapta buffer liber din swapchain";
	default:
		return "pass necunoscut";
	}
}

void CPythonApplication::MessiLog_OnFrame(DWORD frameMs)
{
	static DWORD s_lastMs = 0;
	static DWORD s_frames = 0;
	static DWORD s_sumMs = 0;
	static DWORD s_worstMs = 0;
	static FILE* s_fp = NULL;

	++s_frames;
	s_sumMs += frameMs;
	if (frameMs > s_worstMs)
		s_worstMs = frameMs;

	const DWORD now = ELTimer_GetMSec();
	if (s_lastMs != 0 && now - s_lastMs < 1000)
		return;

#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG
	const char* kLogRel = CLIENT_LOG_PATH("render_cost_log.txt");
#else
	const char* kLogRel = CLIENT_LOG_PATH("messi_log.txt");
#endif

	if (!s_fp)
	{
		ClientPath_EnsureDir(CLIENT_LOGS_DIR);
		const char* root = ClientPath_GetClientRoot();
		char absPath[MAX_PATH];
		absPath[0] = '\0';
		if (root && root[0])
		{
			_snprintf(absPath, sizeof(absPath), "%s\\%s", root, kLogRel);
			absPath[sizeof(absPath) - 1] = '\0';
			s_fp = fopen(absPath, "w");
		}
		if (!s_fp)
			s_fp = fopen(kLogRel, "w");
		if (!s_fp)
			return;
#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG
		fprintf(s_fp,
			"=== RENDER COST LOG (1 Hz, VERY DETAILED) ===\n"
			"ENABLE_RENDER_COST_LOG in Locale_inc.h. Set to 0 to stop this file.\n"
			"Other graphics debug files are OFF (AMERIA_CLIENT_DEBUG_FILES=0).\n"
			"Only this + syserr.txt + ErrorLog.txt should appear in logs/ for graphics.\n"
			"\n"
			"SECTIONS:\n"
			"  FRAME      — FPS / wall ms / resolution / MSAA / vsync\n"
			"  MEM        — process RAM + GPU local/shared budgets\n"
			"  CPU_BUCKET — CPU time: update/deform/shadow/bg/chars/fx/ui/present\n"
			"  GPU_PASS   — per pass: CPU/GPU ms, draws, tris, RT, WHY\n"
			"  PIXELS     — texel fill of each RT (fillrate cost)\n"
			"  MAP/CFG    — terrain footprint + graphics knobs\n"
			"  ACT/PART   — actors: bones, parts, relative cost + why\n"
			"  EFFECTS    — live VFX by type + instance\n"
			"  RANK/WHY   — top consumers + primary bottleneck\n"
			"GPU pass times are async (1-2 frames lag). Nested Cascade is inside Shadow Total.\n"
			"====\n");
#else
		fprintf(s_fp,
			"=== MESSI LOG (1 Hz) ===\n"
			"ENABLE_MESSI_LOG in Locale_inc.h. Set it to 0 to stop this file.\n"
			"====\n");
#endif
	}

	const DWORD frames = s_frames ? s_frames : 1;
	const float avgMs = (float)s_sumMs / (float)frames;
	const float fps = (avgMs > 0.01f) ? (1000.0f / avgMs) : 0.0f;
	unsigned targetFps = 0;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
	targetFps = DX::StepTimer::instance().GetTargetFPS();
#else
	targetFps = (unsigned)m_iFPS;
#endif
	const int vsync = CGraphicDevice::InstancePtr() && CGraphicDevice::Instance().GetVSync() ? 1 : 0;
	const D3D11_VIEWPORT& vp = CGraphicBase::GetViewport();
	const int viewW = (vp.Width > 1.0f) ? (int)vp.Width : 0;
	const int viewH = (vp.Height > 1.0f) ? (int)vp.Height : 0;
	int msaa = (int)CGraphicBase::GetMSAALevel();
	if (msaa < 1)
		msaa = 1;

	SUsageMemSnap mem = UsageRamGpuLog_Sample(CGraphicBase::GetDevice());
	SUsageGpuMem gpu = UsageRamGpuLog_SampleGpu(CGraphicBase::GetDevice());
	const double gpuBudgetMB = (double)gpu.localBudget / (1024.0 * 1024.0);
	const double gpuSharedBudgetMB = (double)gpu.sharedBudget / (1024.0 * 1024.0);

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);
	fprintf(s_fp, "\n==== %02d:%02d:%02d fps=%.1f avg=%.2fms worst=%ums frame=%ums cap=%u vsync=%d res=%dx%d msaa=%d phase=%s ====\n",
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		fps, avgMs, s_worstMs, frameMs, targetFps, vsync, viewW, viewH, msaa,
		m_pyNetworkStream.GetPhaseName().c_str());

	fprintf(s_fp, "RAM ws=%.0fMB priv=%.0fMB | gpuLocal=%.0f/%.0fMB gpuShared=%.0f/%.0fMB%s | draws=%u tris=%u\n",
		mem.ramWsMB, mem.ramPrivMB,
		mem.gpuLocalMB, gpuBudgetMB, mem.gpuSharedMB, gpuSharedBudgetMB,
		mem.gpuValid ? "" : " gpu=n/a",
		(unsigned)STATEMANAGER.GetDrawCallCount(),
		(unsigned)STATEMANAGER.GetTriangleCount());

	const SGraphicsPerfDisplay& gfx = GraphicsPerfLog_LastDisplay();
	if (gfx.valid)
	{
		const double cpuAccounted =
			gfx.ms[GFXPERF_UPD_CHARS] + gfx.ms[GFXPERF_UPD_EFFECTS] + gfx.ms[GFXPERF_UPD_OTHER] +
			gfx.ms[GFXPERF_DEFORM] + gfx.ms[GFXPERF_SHADOW] + gfx.ms[GFXPERF_BG] +
			gfx.ms[GFXPERF_CHARS_RENDER] + gfx.ms[GFXPERF_EFFECTS_RENDER] +
			gfx.ms[GFXPERF_UI] + gfx.ms[GFXPERF_PRESENT];
		const double cpuGap = (avgMs > cpuAccounted) ? (avgMs - cpuAccounted) : 0.0;
		fprintf(s_fp, "CPU_BUCKET ms updC=%.2f updE=%.2f updO=%.2f def=%.2f shd=%.2f bg=%.2f chr=%.2f efx=%.2f ui=%.2f pre=%.2f | accounted=%.2f gap=%.2f\n",
			gfx.ms[GFXPERF_UPD_CHARS], gfx.ms[GFXPERF_UPD_EFFECTS], gfx.ms[GFXPERF_UPD_OTHER],
			gfx.ms[GFXPERF_DEFORM], gfx.ms[GFXPERF_SHADOW], gfx.ms[GFXPERF_BG],
			gfx.ms[GFXPERF_CHARS_RENDER], gfx.ms[GFXPERF_EFFECTS_RENDER], gfx.ms[GFXPERF_UI],
			gfx.ms[GFXPERF_PRESENT], cpuAccounted, cpuGap);
		fprintf(s_fp,
			"  CPU_WHY updC=char AI/anim | updE=effect sim | def=Granny/CS skin | "
			"shd=shadow submit | bg=terrain/area/trees/water | chr=char draw | efx=VFX draw | "
			"ui=UI | pre=Present/vsync | gap=Python/net/unscoped sau GPU wait\n");
	}

#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG && defined(ENABLE_DEBUG_OVERLAY)
	// CPU_FRAME: the whole frame split into top-level slices (sum ~= wall), so the old
	// "gap" is explained: python UI update / UI render / RenderGame unscoped / wait...
	{
		static LONGLONG s_rcWinStart = 0;
		static LONGLONG s_rcFreq = 0;
		if (!s_rcFreq)
		{
			LARGE_INTEGER f;
			QueryPerformanceFrequency(&f);
			s_rcFreq = f.QuadPart ? f.QuadPart : 1;
		}
		const LONGLONG nowT = RenderCost_Now();
		const double inv = 1.0 / (double)frames;
		const double wallMs = s_rcWinStart
			? (double)(nowT - s_rcWinStart) * 1000.0 / (double)s_rcFreq * inv
			: (double)avgMs;
		s_rcWinStart = nowT;

		double rc[RCCPU_COUNT];
		for (int i = 0; i < RCCPU_COUNT; ++i)
		{
			rc[i] = (double)s_rcCpuTicks[i] * 1000.0 / (double)s_rcFreq * inv;
			s_rcCpuTicks[i] = 0;
		}
		double hole[HOLE_COUNT] = {};
		CDebugFrameStats::Instance().ConsumeWindowHoleMs(hole);
		for (int i = 0; i < HOLE_COUNT; ++i)
			hole[i] *= inv;
		const double updGame = gfx.valid
			? (gfx.ms[GFXPERF_UPD_CHARS] + gfx.ms[GFXPERF_UPD_EFFECTS] + gfx.ms[GFXPERF_UPD_OTHER]) : 0.0;
		const double sceneScoped = gfx.valid
			? (gfx.ms[GFXPERF_DEFORM] + gfx.ms[GFXPERF_SHADOW] + gfx.ms[GFXPERF_BG] +
				gfx.ms[GFXPERF_CHARS_RENDER] + gfx.ms[GFXPERF_EFFECTS_RENDER]) : 0.0;
		const double mouseUi = gfx.valid ? gfx.ms[GFXPERF_UI] : 0.0;
		const double uiUpdPy = (hole[HOLE_UI] > updGame) ? (hole[HOLE_UI] - updGame) : 0.0;
		const double rgUnscoped = (rc[RCCPU_RENDER_GAME] > sceneScoped) ? (rc[RCCPU_RENDER_GAME] - sceneScoped) : 0.0;
		const double uiWindows = (rc[RCCPU_UI_RENDER] > rc[RCCPU_RENDER_GAME]) ? (rc[RCCPU_UI_RENDER] - rc[RCCPU_RENDER_GAME]) : 0.0;
		const double topSum = hole[HOLE_MSG] + hole[HOLE_UPDATE] + hole[HOLE_DEV] + hole[HOLE_CULL] +
			hole[HOLE_BEGIN] + rc[RCCPU_UI_RENDER] + mouseUi + rc[RCCPU_GFX_END] + hole[HOLE_PRESENT] + hole[HOLE_WAIT];
		const double other = wallMs - topSum;

		fprintf(s_fp, "CPU_FRAME ms/frame wall=%.3f process=%.3f | top-level sum=%.3f unexplained=%.3f\n",
			wallMs, rc[RCCPU_FRAME], topSum, other);
		fprintf(s_fp, "  msgPump=%.3f update=%.3f [net=%.3f mouse=%.3f res=%.3f uiUpdate=%.3f (game upd %.3f + python/UI %.3f) camera=%.3f] chars(in upd)=%.3f\n",
			hole[HOLE_MSG], hole[HOLE_UPDATE], hole[HOLE_NET], hole[HOLE_MOUSE], hole[HOLE_RES],
			hole[HOLE_UI], updGame, uiUpdPy, hole[HOLE_CAMERA], hole[HOLE_CHARS]);
		fprintf(s_fp, "  devChecks=%.3f cull=%.3f begin+clear=%.3f | OnUIRender=%.3f [RenderGame=%.3f (scoped %.3f + UNSCOPED %.3f) + UI windows/text/python=%.3f]\n",
			hole[HOLE_DEV], hole[HOLE_CULL], hole[HOLE_BEGIN], rc[RCCPU_UI_RENDER],
			rc[RCCPU_RENDER_GAME], sceneScoped, rgUnscoped, uiWindows);
		fprintf(s_fp, "  mouseUI=%.3f overlay+End=%.3f present=%.3f frameWait(limiter)=%.3f\n",
			mouseUi, rc[RCCPU_GFX_END], hole[HOLE_PRESENT], hole[HOLE_WAIT]);
		fprintf(s_fp, "  CPU_FRAME_WHY: present mare = GPU-bound (CPU asteapta GPU) | frameWait mare = cap FPS | "
			"UI windows mare = python/text UI | RenderGame UNSCOPED = submit 3D nescopat (terrain/area/trees pregatire)\n");
	}
#endif

#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG
	{
		CDx11PassProfiler& prof = CDx11PassProfiler::Instance();
		fprintf(s_fp, "GPU_PASS enabled=%d force=%d windowFrames=%u lastGpuSum=%.2fms lastCpuSum=%.2fms avgDraws=%u avgTris=%u\n",
			prof.IsEnabled() ? 1 : 0, prof.IsForceEnabled() ? 1 : 0, prof.GetLastWindowFrames(),
			prof.GetLastGpuFrameMs(), prof.GetLastCpuPassesMs(),
			prof.GetLastDrawCalls(), prof.GetLastTriangles());
		fprintf(s_fp, "  DRAW_DETAIL per-draw GPU cost (shader/texture/material/top draws): logs/render_draw_cost.txt (refresh ~2s)\n");
		{
			// Growth check: compare these between "fresh login in town" and
			// "town after long farming". Anything that only grows is a leak.
			PROCESS_MEMORY_COUNTERS_EX pmc = {};
			pmc.cb = sizeof(pmc);
			unsigned workMB = 0, privMB = 0;
			if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
			{
				workMB = (unsigned)(pmc.WorkingSetSize / (1024 * 1024));
				privMB = (unsigned)(pmc.PrivateUsage / (1024 * 1024));
			}
			CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
			CPythonTextTail& rkTail = CPythonTextTail::Instance();
			fprintf(s_fp, "LEAKCHK alive=%u dead=%u eftInst=%u particleKeys=%u meshKeys=%u tailChr=%u tailItem=%u tailChat=%u workMB=%u privMB=%u\n",
				(unsigned)rkChrMgr.GetAliveCharacterCount(), (unsigned)rkChrMgr.GetDeadInstanceCount(),
				(unsigned)CEffectManager::Instance().GetEffectInstanceMapSize(),
				(unsigned)SHADERMANAGER.GetParticleBatchKeyCount(), (unsigned)SHADERMANAGER.GetEffectMeshBatchKeyCount(),
				(unsigned)rkTail.GetCharacterTailCount(), (unsigned)rkTail.GetItemTailCount(), (unsigned)rkTail.GetChatTailCount(),
				workMB, privMB);
			unsigned delN = 0, delMaxFrame = 0;
			double delMs = 0.0;
			CPythonCharacterManager::DeleteStats_Consume(&delN, &delMs, &delMaxFrame);
			if (s_rcHitch.frameMs > 0.0)
			{
				const SRenderCostHitch& h = s_rcHitch;
				fprintf(s_fp, "HITCH worst=%.1fms frames>=33ms:%u >=50ms:%u | net=%.1f update=%.1f chars=%.1f uiUpd=%.1f msg=%.1f res=%.1f cam=%.1f | cull=%.1f begin=%.1f renderGame=%.1f uiRender=%.1f gfxEnd=%.1f present=%.1f wait=%.1f | create n=%u %.1fms destroy n=%u %.1fms alive=%u\n",
					h.frameMs, s_rcHitchOver33, s_rcHitchOver50,
					h.holeMs[HOLE_NET], h.holeMs[HOLE_UPDATE], h.holeMs[HOLE_CHARS], h.holeMs[HOLE_UI], h.holeMs[HOLE_MSG], h.holeMs[HOLE_RES], h.holeMs[HOLE_CAMERA],
					h.holeMs[HOLE_CULL], h.holeMs[HOLE_BEGIN], h.rcMs[RCCPU_RENDER_GAME], h.rcMs[RCCPU_UI_RENDER], h.rcMs[RCCPU_GFX_END], h.holeMs[HOLE_PRESENT], h.holeMs[HOLE_WAIT],
					h.creates, h.createMs, h.deletes, h.deleteMs, h.alive);
				fprintf(s_fp, "  HITCH_WHY net=packets(+create/destroy/python callbacks) | update=game update total | chars=anim/motion | renderGame=3D submit | uiRender=python UI+text | present=GPU/driver wait\n");
			}
			s_rcHitch = SRenderCostHitch();
			s_rcHitchOver33 = s_rcHitchOver50 = 0;
			if (delN)
				fprintf(s_fp, "DELCHK destroyed=%u teardown=%.2fms avg=%.1fus maxPerFrame=%u (budget 2ms parked + 1.5ms faded per frame)\n",
					delN, delMs, delMs * 1000.0 / (double)delN, delMaxFrame);
		}
		if (prof.HasLastWindow())
		{
			fprintf(s_fp, "  %-22s %8s %8s %8s %10s %7s %7s %10s  %s\n",
				"PASS", "CPU_ms", "GPU_ms", "DRAWS", "TRIANGLES", "ShdChg", "TexChg", "RT", "WHY_CONSUMES");
			struct SRank { int pass; float cost; };
			SRank ranks[DX11PASS_COUNT];
			int nRank = 0;
			float costSum = 0.0f;
			for (int p = 0; p < DX11PASS_COUNT; ++p)
			{
				const CDx11PassProfiler::SPassWindowAvg& w = prof.GetLastWindowPass((EDx11Pass)p);
				if (w.frames == 0 && w.draws < 0.01f && w.cpuMs < 0.0001f && w.gpuMs < 0.0001f)
					continue;
				char rtBuf[32];
				if (w.rtW && w.rtH)
					_snprintf(rtBuf, sizeof(rtBuf), "%ux%u", w.rtW, w.rtH);
				else
					_snprintf(rtBuf, sizeof(rtBuf), "-");
				const float cost = (w.gpuMs > w.cpuMs) ? w.gpuMs : w.cpuMs;
				fprintf(s_fp, "  %-22s %8.2f %8.2f %8.1f %10.0f %7.1f %7.1f %10s  %s\n",
					CDx11PassProfiler::PassDisplayName((EDx11Pass)p),
					w.cpuMs, w.gpuMs, w.draws, w.tris, w.shaderChanges, w.textureChanges, rtBuf,
					RenderCostPassWhy((EDx11Pass)p, w));
				ranks[nRank].pass = p;
				ranks[nRank].cost = cost;
				++nRank;
			}
			for (int i = 0; i < nRank; ++i)
			{
				for (int j = i + 1; j < nRank; ++j)
				{
					if (ranks[j].cost > ranks[i].cost)
					{
						SRank tmp = ranks[i];
						ranks[i] = ranks[j];
						ranks[j] = tmp;
					}
				}
			}
			for (int i = 0; i < nRank; ++i)
			{
				const int p = ranks[i].pass;
				if (p == DX11PASS_SHADOW_TOTAL || p == DX11PASS_POSTFX_TOTAL ||
					p == DX11PASS_WATER_REFLECT || p == DX11PASS_PUDDLE_REFLECT ||
					p == DX11PASS_WATER_SURFACE || p == DX11PASS_MAIN_TERRAIN ||
					p == DX11PASS_MAIN_AREA || p == DX11PASS_MAIN_TREES ||
					p == DX11PASS_MAIN_CHARS || p == DX11PASS_MESH_DEFORM ||
					p == DX11PASS_MAIN_EFFECTS || p == DX11PASS_UI || p == DX11PASS_PRESENT)
					costSum += ranks[i].cost;
			}
			fprintf(s_fp, "  RANK top consumers (max(cpu,gpu) ms):\n");
			int printed = 0;
			for (int i = 0; i < nRank && printed < 12; ++i)
			{
				const int p = ranks[i].pass;
				if (p == DX11PASS_SHADOW_C0 || p == DX11PASS_SHADOW_C1 ||
					p == DX11PASS_SHADOW_C2 || p == DX11PASS_SHADOW_C3)
					continue;
				const float pct = (costSum > 0.01f) ? (ranks[i].cost * 100.0f / costSum) : 0.0f;
				const CDx11PassProfiler::SPassWindowAvg& w = prof.GetLastWindowPass((EDx11Pass)p);
				fprintf(s_fp, "    #%d %s cost=%.2fms (~%.0f%%) draws=%.0f tris=%.0f — %s\n",
					printed + 1, CDx11PassProfiler::PassDisplayName((EDx11Pass)p),
					ranks[i].cost, pct, w.draws, w.tris, RenderCostPassWhy((EDx11Pass)p, w));
				++printed;
			}
		}
		else
		{
			fprintf(s_fp, "  GPU_PASS waiting for first 1s window (timestamps async)...\n");
		}
	}
#endif

	unsigned long long fillTexels = 0;
	const unsigned long long bbTexels = (unsigned long long)viewW * (unsigned long long)viewH;
	const unsigned long long bbSamples = bbTexels * (unsigned long long)msaa;
	fillTexels += bbSamples;
	fprintf(s_fp, "PIXELS backbuffer %dx%d msaa=%d texels=%llu colorMB=%.1f depthMB=%.1f\n",
		viewW, viewH, msaa, bbSamples,
		(double)bbSamples * 4.0 / (1024.0 * 1024.0),
		(double)bbSamples * 4.0 / (1024.0 * 1024.0));

	unsigned shadowPx = 0;
	int waterW = 0, waterH = 0, puddleW = 0, puddleH = 0;
	if (m_pyBackground.IsMapReady())
	{
		CMapOutdoor& rkMap = m_pyBackground.GetMapOutdoorRef();
		const unsigned sh = rkMap.GetShadowMapSize();
		shadowPx = sh * sh;
		fillTexels += shadowPx;
		fprintf(s_fp, "PIXELS shadow %ux%u texels=%u depthMB=%.1f type=%d\n",
			sh, sh, shadowPx, (double)shadowPx * 4.0 / (1024.0 * 1024.0),
			Frustum::Instance().shadowType);
		for (int ci = 0; ci < 4; ++ci)
		{
			const unsigned csz = rkMap.GetCascadeMapSize(ci);
			if (!csz)
				continue;
			const unsigned cpx = csz * csz;
			fillTexels += cpx;
			fprintf(s_fp, "PIXELS csm%d %ux%u texels=%u depthMB=%.1f\n",
				ci, csz, csz, cpx, (double)cpx * 4.0 / (1024.0 * 1024.0));
		}
		waterW = rkMap.GetWaterReflectionTexWidth();
		waterH = rkMap.GetWaterReflectionTexHeight();
		if (waterW > 0 && waterH > 0)
		{
			const unsigned wpx = (unsigned)waterW * (unsigned)waterH;
			fillTexels += wpx;
			fprintf(s_fp, "PIXELS waterReflect %dx%d texels=%u color+depthMB=%.1f waterQ=%d\n",
				waterW, waterH, wpx, (double)wpx * 8.0 / (1024.0 * 1024.0),
				Frustum::Instance().graphicsWaterLevel);
		}
		puddleW = (int)rkMap.GetPuddleRTWidth();
		puddleH = (int)rkMap.GetPuddleRTHeight();
		if (puddleW > 0 && puddleH > 0)
		{
			const unsigned ppx = (unsigned)puddleW * (unsigned)puddleH;
			fillTexels += ppx;
			fprintf(s_fp, "PIXELS puddle %dx%d texels=%u color+depthMB=%.1f\n",
				puddleW, puddleH, ppx, (double)ppx * 8.0 / (1024.0 * 1024.0));
		}

		short tx = 0, ty = 0;
		rkMap.GetTerrainCount(&tx, &ty);
		if (tx < 0) tx = 0;
		if (ty < 0) ty = 0;
		const int tiles = (int)tx * (int)ty;
		const unsigned hmBytes = (unsigned)CTerrainImpl::HEIGHTMAP_RAW_XSIZE * (unsigned)CTerrainImpl::HEIGHTMAP_RAW_YSIZE * (unsigned)sizeof(WORD);
		const unsigned tileBytes = (unsigned)CTerrainImpl::TILEMAP_RAW_XSIZE * (unsigned)CTerrainImpl::TILEMAP_RAW_YSIZE;
		const unsigned attrBytes = (unsigned)CTerrainImpl::ATTRMAP_XSIZE * (unsigned)CTerrainImpl::ATTRMAP_YSIZE;
		const unsigned waterBytes = (unsigned)CTerrainImpl::WATERMAP_XSIZE * (unsigned)CTerrainImpl::WATERMAP_YSIZE;
		const unsigned nrmBytes = (unsigned)CTerrainImpl::NORMALMAP_XSIZE * (unsigned)CTerrainImpl::NORMALMAP_YSIZE * 3u;
		const unsigned shBytes = (unsigned)CTerrainImpl::SHADOWMAP_XSIZE * (unsigned)CTerrainImpl::SHADOWMAP_YSIZE * (unsigned)sizeof(WORD);
		const unsigned perTerrain = hmBytes + tileBytes + attrBytes + waterBytes + nrmBytes + shBytes;
		const double mapMB = (double)perTerrain * (double)tiles / (1024.0 * 1024.0);
		const float metersX = (float)tx * (float)CTerrainImpl::XSIZE * (float)CTerrainImpl::CELLSCALE_IN_METER;
		const float metersY = (float)ty * (float)CTerrainImpl::YSIZE * (float)CTerrainImpl::CELLSCALE_IN_METER;
		const char* mapName = m_pyBackground.GetWarpMapName();
		fprintf(s_fp, "MAP name=%s grid=%dx%d terrains=%d world=%.0fx%.0fm cpuTerrain=%.1fMB (%.2fMB each: height+tile+attr+water+normal+shadow)\n",
			(mapName && mapName[0]) ? mapName : "-",
			(int)tx, (int)ty, tiles, metersX, metersY, mapMB,
			(double)perTerrain / (1024.0 * 1024.0));
	}
	else
	{
		fprintf(s_fp, "MAP none (not in world)\n");
	}
	fprintf(s_fp, "PIXELS fillSum texels=%llu (~%.1f Mpx of targets above)\n",
		fillTexels, (double)fillTexels / 1000000.0);
	fprintf(s_fp,
		"  PIXELS_WHY fiecare RT se umple aproape complet pe frame; shadow/CSM > ecran => fillrate GPU; "
		"waterReflect re-deseneaza scena; MSAA inmulteste backbuffer\n");
	fprintf(s_fp,
		"CFG shadowType=%d treeShadow=%d shadowRange=%.2f grass=%d gfxLevel=%d waterQ=%d mapGrass=%d\n",
		Frustum::Instance().shadowType,
		Frustum::Instance().treeShadow,
		Frustum::Instance().increaseShadowRangeFrustum,
		Frustum::Instance().renderGrass,
		Frustum::Instance().graphicsLevel,
		Frustum::Instance().graphicsWaterLevel,
		Frustum::Instance().mapWithGrass ? 1 : 0);

	SMessiFxAcc fx;
	memset(&fx, 0, sizeof(fx));
	m_kEftMgr.VisitLiveEffects(&MessiFxVisit, &fx);
	for (int i = 0; i < fx.nRows; ++i)
	{
		for (int j = i + 1; j < fx.nRows; ++j)
		{
			if (fx.rows[j].count > fx.rows[i].count)
			{
				SMessiFxAcc::SRow tmp = fx.rows[i];
				fx.rows[i] = fx.rows[j];
				fx.rows[j] = tmp;
			}
		}
	}

	unsigned pc = 0, mob = 0, npc = 0, stone = 0, horse = 0;
	int boneSum = 0;
	int actorShown = 0;
	int actorTotal = 0;
	const int kActorCap = 160;
	for (CPythonCharacterManager::CharacterIterator it = m_kChrMgr.CharacterInstanceBegin();
		it != m_kChrMgr.CharacterInstanceEnd(); ++it)
	{
		CInstanceBase* pInst = *it;
		if (!pInst)
			continue;
		++actorTotal;
		const bool bDetail = (actorShown < kActorCap);
		int skelParts = 0, rigidParts = 0;
		CActorInstance& rkActor = pInst->GetGraphicThingInstanceRef();
		const int bones = MessiActorBones(s_fp, rkActor, false, "body", &skelParts, &rigidParts);
		boneSum += bones;
		int horseBones = 0;
		CActorInstance* pHorse = NULL;
		if (pInst->IsMountingHorse())
			pHorse = pInst->GetHorseActorPtr();
		if (pHorse)
		{
			++horse;
			int horseSkel = 0, horseRigid = 0;
			horseBones = MessiActorBones(s_fp, *pHorse, false, "horse", &horseSkel, &horseRigid);
			boneSum += horseBones;
			skelParts += horseSkel;
			rigidParts += horseRigid;
		}

		if (pInst->IsPC())
			++pc;
		else if (pInst->IsStone())
			++stone;
		else if (pInst->IsEnemy())
			++mob;
		else if (pInst->IsNPC())
			++npc;

		if (!bDetail)
			continue;
		++actorShown;
		const char* kind = "other";
		if (pInst->IsPC())
			kind = pHorse ? "pc+horse" : "pc";
		else if (pInst->IsStone())
			kind = "stone";
		else if (pInst->IsEnemy())
			kind = "mob";
		else if (pInst->IsNPC())
			kind = "npc";
		const char* name = pInst->GetNameString();
		TPixelPosition pix;
		pix.x = pix.y = pix.z = 0.0f;
		pInst->NEW_GetPixelPosition(&pix);
		const int totalBones = bones + horseBones;
		const float deformCostU = (float)totalBones + (float)skelParts * 8.0f;
		const float drawCostU = (float)skelParts * 12.0f + (float)rigidParts * 4.0f;
		fprintf(s_fp,
			"  ACT vid=%u race=%u kind=%s name=%s pix=%.0f,%.0f,%.0f bones=%d horseBones=%d skelParts=%d rigidParts=%d "
			"costU_deform=%.0f costU_draw=%.0f why=%s\n",
			pInst->GetVirtualID(), pInst->GetRace(), kind,
			(name && name[0]) ? name : "-",
			pix.x, pix.y, pix.z, bones, horseBones, skelParts, rigidParts,
			deformCostU, drawCostU,
			(totalBones >= 120) ? "schelet greu (multe oase -> deform/skin)" :
			(skelParts >= 6) ? "multe parti skinned (gear/hair/weapon)" :
			(pHorse ? "cal+rider = dublu mesh/deform" : "actor standard"));
		MessiActorBones(s_fp, rkActor, true, "body", NULL, NULL);
		if (pHorse)
			MessiActorBones(s_fp, *pHorse, true, "horse", NULL, NULL);
	}

	fprintf(s_fp, "ENT alive=%u dead=%u shown=%d actors=%d pc=%u horse=%u mob=%u npc=%u stone=%u bones=%d\n",
		m_kChrMgr.GetAliveEntityCount(), m_kChrMgr.GetDeadInstanceCount(),
		actorShown, actorTotal, pc, horse, mob, npc, stone, boneSum);
	fprintf(s_fp,
		"  ENT_WHY bones totale=%d -> cost deform CPU/CS; skinned parts pe ACT -> draw calls in Main Characters; "
		"PC+horse dubleaza; crowd mare creste Shadow+Chars+Effects\n",
		boneSum);
	if (actorTotal > actorShown)
		fprintf(s_fp, "  ACT truncated printed=%d total=%d (bones above still include everyone)\n", actorShown, actorTotal);

	fprintf(s_fp, "EFFECTS live=%d unique=%d particles=%d meshes=%d lights=%d rendered=%d\n",
		fx.total, fx.nRows, fx.particles, fx.meshes, fx.lights,
		CEffectInstance::GetRenderingEffectCount());
	fprintf(s_fp,
		"  EFX_WHY particles=CPU sim + GPU quads/overdraw; meshes=extra draws; lights=lighting work; "
		"multe instante aceluiasi file = spam VFX pe ecran\n");
	for (int i = 0; i < fx.nRows; ++i)
	{
		const int loadU = fx.rows[i].particles * 2 + fx.rows[i].meshes * 20 + fx.rows[i].lights * 5;
		fprintf(s_fp, "  EFXTYPE n=%d particles=%d meshes=%d lights=%d costU=%d file=%s why=%s\n",
			fx.rows[i].count, fx.rows[i].particles, fx.rows[i].meshes, fx.rows[i].lights, loadU,
			fx.rows[i].file ? fx.rows[i].file : "?",
			(fx.rows[i].particles > 400) ? "particle heavy" :
			(fx.rows[i].meshes > 20) ? "mesh-effect heavy" :
			(fx.rows[i].count > 40) ? "many instances of same FX" : "moderate");
	}
	if (fx.droppedUnique)
		fprintf(s_fp, "  EFXTYPE truncated extraUnique=%d\n", fx.droppedUnique);
	for (int i = 0; i < fx.nInst; ++i)
	{
		fprintf(s_fp, "  EFX id=%u pos=%.0f,%.0f,%.0f particles=%d meshes=%d lights=%d file=%s\n",
			fx.inst[i].id, fx.inst[i].x, fx.inst[i].y, fx.inst[i].z,
			fx.inst[i].particles, fx.inst[i].meshes, fx.inst[i].lights,
			fx.inst[i].file ? fx.inst[i].file : "?");
	}
	if (fx.instDropped)
		fprintf(s_fp, "  EFX truncated extraInstances=%d\n", fx.instDropped);

#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	{
		const SPerfFrameSnapshot& snap = CPerfSystem::Instance().GetLastSnapshot();
		fprintf(s_fp,
			"PERF_HUB cpu=%.2f gpu=%.2f anim=%.2f def=%.2f skin=%.2f fx=%.2f shadow=%.2f "
			"draw=%u tris=%u alive=%u vis=%u efx=%u tier=%u bot=%s(%.2f) budget=%.0f%% "
			"deformBatch=%u deformSingle=%u deformSkip=%u\n",
			snap.cpuFrameMs, snap.gpuFrameMs, snap.animUpdateMs, snap.deformMs, snap.gpuSkinMs,
			snap.particleMs, snap.shadowPrepMs, snap.drawCalls, snap.triangles,
			snap.aliveEntities, snap.visibleCharacters, snap.effectCount,
			(unsigned)snap.crowdTier,
			snap.topBottleneck[0] ? snap.topBottleneck : "?",
			snap.topBottleneckMs, snap.budgetUsedPct,
			snap.meshDeformBatchDispatches, snap.meshDeformSingleDispatches, snap.meshDeformSkippedClean);
	}
#endif

	const char* why = "nimic nu sare peste bugetul unui frame";
	if (fps > 0.0f && fps < 45.0f && fx.total > 800)
		why = "efectele: prea multe instante (particles/meshes de mai sus)";
	else if (fps > 0.0f && fps < 45.0f && boneSum > 8000)
		why = "oasele: deform pe schelete (vezi ACT cu bones mari si BONEDEF)";
	else if (bbTexels > 0 && shadowPx > bbTexels)
		why = "pixelii de umbra/CSM: fillrate mai mare decat ecranul";
	else if (STATEMANAGER.GetTriangleCount() > 3000000u)
		why = "triunghiurile: prea multe draw-uri de mesh";
	else if (m_kChrMgr.GetAliveEntityCount() > 250)
		why = "entitatile vii: mult PC/mob pe ecran";
	else if (mem.ramPrivMB > 2800.0)
		why = "RAM privata a procesului e mare";
	else if (s_worstMs >= 50)
		why = "un frame hitch (worst ms), nu media";
#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG
	{
		CDx11PassProfiler& prof = CDx11PassProfiler::Instance();
		if (prof.HasLastWindow())
		{
			float best = 0.0f;
			int bestPass = -1;
			const int kLeaf[] = {
				DX11PASS_SHADOW_TOTAL, DX11PASS_WATER_REFLECT, DX11PASS_PUDDLE_REFLECT,
				DX11PASS_WATER_SURFACE, DX11PASS_MAIN_TERRAIN, DX11PASS_MAIN_AREA,
				DX11PASS_MAIN_TREES, DX11PASS_MAIN_GRASS, DX11PASS_MAIN_CHARS, DX11PASS_MESH_DEFORM,
				DX11PASS_MAIN_EFFECTS, DX11PASS_POSTFX_TOTAL, DX11PASS_UI, DX11PASS_PRESENT
			};
			for (int i = 0; i < (int)(sizeof(kLeaf) / sizeof(kLeaf[0])); ++i)
			{
				const CDx11PassProfiler::SPassWindowAvg& w = prof.GetLastWindowPass((EDx11Pass)kLeaf[i]);
				const float c = (w.gpuMs > w.cpuMs) ? w.gpuMs : w.cpuMs;
				if (c > best)
				{
					best = c;
					bestPass = kLeaf[i];
				}
			}
			if (bestPass >= 0 && best >= 1.0f)
			{
				fprintf(s_fp, "PRIMARY_PASS %s cost=%.2fms — %s\n",
					CDx11PassProfiler::PassDisplayName((EDx11Pass)bestPass), best,
					RenderCostPassWhy((EDx11Pass)bestPass, prof.GetLastWindowPass((EDx11Pass)bestPass)));
			}
		}
	}
#endif
	fprintf(s_fp, "WHY %s\n", why);

	fflush(s_fp);
	s_frames = 0;
	s_sumMs = 0;
	s_worstMs = 0;
	s_lastMs = now;
}

#endif

void CPythonApplication::UpdateClientRect()
{
	RECT rcApp;
	GetClientRect(&rcApp);
	OnSizeChange(rcApp.right - rcApp.left, rcApp.bottom - rcApp.top);
}

void CPythonApplication::SetMouseHandler(PyObject* poMouseHandler)
{
	m_poMouseHandler = poMouseHandler;
}

#ifdef ENABLE_FIX_MOBS_LAG
void CPythonApplication::RestoreBackgroundViewDistanceFromSettings()
{
	float fDist = CPythonSystem::Instance().GetObjectDistance();
#if !defined(__BL_FOG_FIX__)
	if (fDist < MIN_FOG)
		fDist = MIN_FOG;
#endif
	m_pyBackground.SetViewDistanceSet(0, fDist);
}

void CPythonApplication::OnMapTransition()
{
	HANG_SET_MAP_TRANSITION(true);
	HANG_SCOPE("MapTrans");
	HANG_NOTE("MapTrans", "START active=%d minimized=%d", IsActive() ? 1 : 0, IsMinimizedWnd() ? 1 : 0);
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("APP", "OnMapTransition() START active=%d minimized=%d grace_until=%u",
		IsActive() ? 1 : 0, IsMinimizedWnd() ? 1 : 0, m_dwMapTransitionGraceUntil);
#endif
	m_dwMapTransitionGraceUntil = ELTimer_GetMSec() + kMapTransitionGraceMs;
	RestoreBackgroundViewDistanceFromSettings();
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("APP", "RestoreBackgroundViewDistanceFromSettings done");
#endif
	ResetFrameSchedule();
	SkipRenderBuffering(3000);
	int deviceState = DEVICE_STATE_OK;
	{
		HANG_SCOPE("CheckDevice");
		deviceState = CheckDeviceState();
	}
	HANG_NOTE("MapTrans", "END CheckDeviceState=%d", deviceState);
	HANG_SET_MAP_TRANSITION(false);
#ifdef ENABLE_CHANNEL_WARP_DEBUG
	WARP_DBG("APP", "OnMapTransition() END CheckDeviceState=%d (0=OK 1=FALSE 2=SKIP)", deviceState);
#endif
}

bool CPythonApplication::IsInMapTransitionGracePeriod() const
{
	return ELTimer_GetMSec() < m_dwMapTransitionGraceUntil;
}

void CPythonApplication::ArmFirstViewGrace(DWORD dwMs)
{
	const DWORD until = ELTimer_GetMSec() + (dwMs ? dwMs : kMapTransitionGraceMs);
	if (until > m_dwMapTransitionGraceUntil)
		m_dwMapTransitionGraceUntil = until;
	STARTUP_LOG("ArmFirstViewGrace %ums (entity race preload paused)", dwMs ? dwMs : kMapTransitionGraceMs);
}
#endif

int CPythonApplication::CheckDeviceState()
{
	CGraphicDevice::EDeviceState e_deviceState = m_grpDevice.GetDeviceState();

	switch (e_deviceState)
	{
	case CGraphicDevice::DEVICESTATE_NULL:
		return DEVICE_STATE_FALSE;

	case CGraphicDevice::DEVICESTATE_BROKEN:
		return DEVICE_STATE_SKIP;

#ifdef ENABLE_FIX_MOBS_LAG
	case CGraphicDevice::DEVICESTATE_NEEDS_RESET:
	{
		HANG_SCOPE("DeviceReset");
		HANG_NOTE("Device", "DEVICESTATE_NEEDS_RESET begin");
		m_pyBackground.ReleaseCharacterShadowTexture();
		Trace("DEVICESTATE_NEEDS_RESET - attempting");
		if (!m_grpDevice.Reset())
		{
			HANG_NOTE("Device", "Reset FAILED");
			return DEVICE_STATE_SKIP;
		}

		CResourceManager::Instance().RestoreDeviceObjects();
		m_pyBackground.CreateCharacterShadowTexture();
#ifdef ENABLE_ENTITY_OUTLINE
		CEntityOutlineRenderer::Instance().CreateTextures();
#endif
		HANG_NOTE("Device", "DEVICESTATE_NEEDS_RESET ok");
		break;
	}

	case CGraphicDevice::DEVICESTATE_OK: break;
	default:;
#else
	case CGraphicDevice::DEVICESTATE_NEEDS_RESET:
		if (!m_grpDevice.Reset())
		{
			return DEVICE_STATE_SKIP;
		}

		break;
#endif
	}

	return DEVICE_STATE_OK;
}

bool CPythonApplication::CreateDevice(int width, int height, int Windowed, int bit /* = 32*/, int frequency /* = 0*/)
{

	int iRet;

	m_grpDevice.InitBackBufferCount(3); // triple-buffer flip: CPU can race ahead of GPU Present
	m_grpDevice.RegisterWarningString(CGraphicDevice::CREATE_BAD_DRIVER, ApplicationStringTable_GetStringz(IDS_WARN_BAD_DRIVER, "WARN_BAD_DRIVER"));
	m_grpDevice.RegisterWarningString(CGraphicDevice::CREATE_NO_TNL, ApplicationStringTable_GetStringz(IDS_WARN_NO_TNL, "WARN_NO_TNL"));

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	CGraphicBase::SetD3DAdapterInfo(m_pySystem.ResolveGPUAdapterIndex());
	CGraphicBase::SetMSAALevel(m_pySystem.GetMSAALevel());
#endif
	// Always apply MSAA from config on DX11 (stub SetMSAALevel used to ignore this ? forced 4x)
	CGraphicBase::SetMSAALevel(m_pySystem.GetMSAALevel());

	iRet = m_grpDevice.Create(GetWindowHandle(), width, height, Windowed ? true : false, bit,frequency);

	switch (iRet)
	{
	case CGraphicDevice::CREATE_OK:
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		m_pySystem.ApplyAdvancedGraphicsSettings();
#endif
		return true;

	case CGraphicDevice::CREATE_REFRESHRATE:
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		m_pySystem.ApplyAdvancedGraphicsSettings();
#endif
		return true;

	case CGraphicDevice::CREATE_ENUM:
	case CGraphicDevice::CREATE_DETECT:
		SET_EXCEPTION(CREATE_NO_APPROPRIATE_DEVICE);
		TraceError("CreateDevice: Enum & Detect failed");
		return false;

	case CGraphicDevice::CREATE_NO_DIRECTX:
		//PyErr_SetString(PyExc_RuntimeError, "DirectX 8.1 or greater required to run game");
		SET_EXCEPTION(CREATE_NO_DIRECTX);
		TraceError("CreateDevice: DirectX 8.1 or greater required to run game");
		return false;

	case CGraphicDevice::CREATE_DEVICE:
		//PyErr_SetString(PyExc_RuntimeError, "GraphicDevice create failed");
		SET_EXCEPTION(CREATE_DEVICE);
		TraceError("CreateDevice: GraphicDevice create failed");
		return false;

	case CGraphicDevice::CREATE_FORMAT:
		SET_EXCEPTION(CREATE_FORMAT);
		TraceError("CreateDevice: Change the screen format");
		return false;

		/*case CGraphicDevice::CREATE_GET_ADAPTER_DISPLAY_MODE:
		//PyErr_SetString(PyExc_RuntimeError, "GetAdapterDisplayMode failed");
		SET_EXCEPTION(CREATE_GET_ADAPTER_DISPLAY_MODE);
		TraceError("CreateDevice: GetAdapterDisplayMode failed");
		return false;*/

	case CGraphicDevice::CREATE_GET_DEVICE_CAPS:
		PyErr_SetString(PyExc_RuntimeError, "GetDevCaps failed");
		TraceError("CreateDevice: GetDevCaps failed");
		return false;

	case CGraphicDevice::CREATE_GET_DEVICE_CAPS2:
		PyErr_SetString(PyExc_RuntimeError, "GetDevCaps2 failed");
		TraceError("CreateDevice: GetDevCaps2 failed");
		return false;

	default:
		if (iRet & CGraphicDevice::CREATE_OK)
		{
			//if (iRet & CGraphicDevice::CREATE_BAD_DRIVER)
			//{
			//	LogBox(ApplicationStringTable_GetStringz(IDS_WARN_BAD_DRIVER), NULL, GetWindowHandle());
			//}
			if (iRet & CGraphicDevice::CREATE_NO_TNL)
			{
				CGrannyLODController::SetMinLODMode(true);
				//LogBox(ApplicationStringTable_GetStringz(IDS_WARN_NO_TNL), NULL, GetWindowHandle());
			}
			return true;
		}

		//PyErr_SetString(PyExc_RuntimeError, "Unknown Error!");
		SET_EXCEPTION(UNKNOWN_ERROR);
		TraceError("CreateDevice: Unknown Error!");
		return false;
	}
}

void CPythonApplication::SetUserMovingMainWindow(bool flag)
{
	if (flag && !GetCursorPos(&m_InitialMouseMovingPoint))
		return;

	m_IsMovingMainWindow = flag;
}
bool CPythonApplication::IsUserMovingMainWindow() const
{
	return m_IsMovingMainWindow;
}
void CPythonApplication::UpdateMainWindowPosition()
{
	POINT finalPoint{};
	if (GetCursorPos(&finalPoint))
	{
		LONG xDiff = finalPoint.x - m_InitialMouseMovingPoint.x;
		LONG yDiff = finalPoint.y - m_InitialMouseMovingPoint.y;

		RECT r{};
		GetWindowRect(&r);

		SetPosition(r.left + xDiff, r.top + yDiff);
		m_InitialMouseMovingPoint = finalPoint;
	}
}

void CPythonApplication::Loop()
{
	while (1)
	{
		// CPythonNetworkStream::Instance().ProcessDelayedChats();

		if (IsUserMovingMainWindow())
			UpdateMainWindowPosition();

		// Drain the queue, then always render. The old loop handled one message
		// and skipped Process, so a cursor/input storm stretched the frame with
		// no draw in between. Cap the drain so a handler that posts more messages
		// cannot stall the frame.
#ifdef ENABLE_DEBUG_OVERLAY
		const unsigned long long tMsg = HoleNow();
#endif
		unsigned int msgCount = 0;
		bool quit = false;
		while (msgCount < 64 && IsMessage())
		{
			++msgCount;
			if (!MessageProcess())
			{
				quit = true;
				break;
			}
		}
#ifdef ENABLE_DEBUG_OVERLAY
		if (msgCount > 0)
			HoleAdd(HOLE_MSG, tMsg);
		CDebugFrameStats::Instance().SetMsgCount(msgCount);
#endif
		if (quit)
			break;

		if (!Process())
			break;

		m_dwLastIdleTime = ELTimer_GetMSec();
	}
}

// SUPPORT_NEW_KOREA_SERVER
bool LoadLocaleData(const char* localePath)
{
	NANOBEGIN
		CPythonNonPlayer&	rkNPCMgr	= CPythonNonPlayer::Instance();
	CItemManager&		rkItemMgr	= CItemManager::Instance();
	CPythonSkill&		rkSkillMgr	= CPythonSkill::Instance();
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
#ifdef CRAFTING_SYSTEM
	CPythonCrafting&   rkCrafting = CPythonCrafting::Instance();
#endif
#ifdef NEW_PET_SYSTEM
	CPythonSkillPet&    rkSkillPetMgr = CPythonSkillPet::Instance();
#endif
 

	char szItemList[256];
	char szItemProto[256];
	char szItemDesc[256];
#ifdef NEW_PET_SYSTEM
	char szSkillPetFileName[256];
#endif

	char szMobProto[256];
	char szSkillDescFileName[256];
	char szSkillTableFileName[256];
	char szInsultList[256];
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	char szMetinStoneSwap[256];
#endif
#ifdef ENABLE_MOB_SCALE_SYSTEM
	char szMobScale[256];
#endif
#ifdef ENABLE_MONSTER_SPECULAR
	char szSpecularTable[256];
#endif
	const char* localePathCommon = "locale/common";

	snprintf(szItemList,	sizeof(szItemList) ,	"%s/item_list.txt", localePathCommon);
	snprintf(szItemProto,	sizeof(szItemProto),	"%s/item_proto",	localePath);
	snprintf(szItemDesc,	sizeof(szItemDesc),	"%s/itemdesc.txt",	localePath);
	snprintf(szMobProto,	sizeof(szMobProto),	"%s/mob_proto",		localePath);
	// FoxFS indexes paths lowercased � use lowercase names matching pack (skilldesc.txt).
	snprintf(szSkillDescFileName, sizeof(szSkillDescFileName),	"%s/skilldesc.txt", localePath);
	snprintf(szSkillTableFileName, sizeof(szSkillTableFileName),	"%s/skilltable.txt", localePath);
	snprintf(szInsultList,	sizeof(szInsultList),	"%s/insult.txt", localePath);
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	snprintf(szMetinStoneSwap, sizeof(szMetinStoneSwap), "%s/metinstone_swap.txt", localePath);
#endif
#ifdef NEW_PET_SYSTEM
	snprintf(szSkillPetFileName, sizeof(szSkillPetFileName), "%s/pet_skill.txt", localePath);
#endif
#ifdef ENABLE_MONSTER_SPECULAR
	snprintf(szSpecularTable, sizeof(szSpecularTable), "locale/common/specular_table.txt");
#endif
#ifdef ENABLE_MOB_SCALE_SYSTEM
	snprintf(szMobScale, sizeof(szMobScale), "%s/mob_scale.txt", localePathCommon);
#endif
#ifdef ENABLE_SHINING_TABLE_SYSTEM
	char szShiningTable[256];
	snprintf(szShiningTable, sizeof(szShiningTable), "%s/shining_table.txt", localePathCommon);
	if (!rkItemMgr.LoadShiningTable(szShiningTable))
	{
		Tracenf("LoadLocaleData - LoadShiningTable(%s) Error", szShiningTable);
	}
#endif

	// Probe critical locale files BEFORE Destroy � otherwise a failed reload leaves empty skill/item maps
	// and the game continues (Python ignored the return), causing GetSkillType / FIND ERROR crashes.
	if (!CEterPackManager::Instance().isExist(szItemProto))
	{
		TraceError("LoadLocaleData - missing item_proto: %s (repack locale)", szItemProto);
		return false;
	}
	if (!CEterPackManager::Instance().isExist(szSkillDescFileName))
	{
		TraceError("LoadLocaleData - missing skilldesc: %s (repack locale)", szSkillDescFileName);
		return false;
	}
	if (!CEterPackManager::Instance().isExist(szSkillTableFileName))
	{
		TraceError("LoadLocaleData - missing skilltable: %s (repack locale)", szSkillTableFileName);
		return false;
	}

	rkNPCMgr.Destroy();
	rkItemMgr.Destroy();
	rkSkillMgr.Destroy();
#ifdef NEW_PET_SYSTEM
	rkSkillPetMgr.Destroy();
#endif
#ifdef ENABLE_AURA_SYSTEM
	char szAuraScale[256];
	snprintf(szAuraScale, sizeof(szAuraScale), "%s/aura_scale.txt", localePathCommon);
	if (!rkItemMgr.LoadAuraScale(szAuraScale))
	{
		TraceError("LoadLocaleData - LoadAuraScale(%s) Error", szAuraScale);
	}
#endif

	if (!rkItemMgr.LoadItemList(szItemList))
	{
		TraceError("LoadLocaleData - LoadItemList(%s) Error", szItemList);
	}

	if (!rkItemMgr.LoadItemTable(szItemProto))
	{
		TraceError("LoadLocaleData - LoadItemProto(%s) Error", szItemProto);
		return false;
	}

#ifdef ENABLE_ITEM_STICKER_SYSTEM
	CStickerCatalog::Instance().Load();
#endif

	if (!rkItemMgr.LoadItemDesc(szItemDesc))
	{
		Tracenf("LoadLocaleData - LoadItemDesc(%s) Error", szItemDesc);
	}

	if (!rkNPCMgr.LoadNonPlayerData(szMobProto))
	{
		TraceError("LoadLocaleData - LoadMobProto(%s) Error", szMobProto);
		return false;
	}

	if (!rkSkillMgr.RegisterSkillDesc(szSkillDescFileName))
	{
		TraceError("LoadLocaleData - RegisterSkillDesc(%s) Error", szSkillDescFileName);
		return false;
	}

	{
		CPythonSkill::TSkillData* pProbe = NULL;
		if (!rkSkillMgr.GetSkillData(1, &pProbe) || !rkSkillMgr.GetSkillData(2, &pProbe))
		{
			TraceError("LoadLocaleData - skilldesc missing core warrior skills 1/2 (file incomplete in pack)");
			return false;
		}
	}

#ifdef ENABLE_MONSTER_SPECULAR
	if (!rkNPCMgr.LoadSpecularTable(szSpecularTable))
		TraceError("LoadSpecularTable: error while loading %s.", szSpecularTable);
#endif
#ifdef ENABLE_ALIGNMENT_SYSTEM
	// Hard-coded alignment bonuses � optional legacy JSON load skipped.
#endif
	if (!rkSkillMgr.RegisterSkillTable(szSkillTableFileName))
	{
		TraceError("LoadLocaleData - RegisterSkillTable(%s) Error", szSkillTableFileName);
		return false;
	}
#ifdef NEW_PET_SYSTEM
	if (!rkSkillPetMgr.RegisterSkillPet(szSkillPetFileName))
	{
		TraceError("LoadLocaleData - RegisterSkillPet(%s) Error", szSkillPetFileName);
		return false;
	}
#endif
	if (!rkNetStream.LoadInsultList(szInsultList))
	{
		Tracenf("CPythonApplication - CPythonNetworkStream::LoadInsultList(%s)", szInsultList);
	}
#if defined(__BL_EVENT_STONE_SHAPE_CHANGE__)
	if (!MetinstoneSwap::Manager::Instance().Load(szMetinStoneSwap))
	{
		Tracenf("LoadLocaleData - LoadData(%s) Error", szMetinStoneSwap);
		return false;
	}
#endif
#ifdef ENABLE_NPC_WEAR_ITEM
	if (!rkNPCMgr.LoadNPCWear("locale/common/npc_wear.txt"))
		Tracenf("CPythonApplication - CPythonNonPlayer::LoadNPCWear()");
#endif

	// NOTA: skill_costume.txt este �ncarcat �n CPythonPlayerSettingsModule::LoadGameData()
	// �nainte de procesarea race-urilor pentru a asigura ordinea corecta

	if (LocaleService_IsYMIR())
	{
		char szEmpireTextConvFile[256];
		for (DWORD dwEmpireID=1; dwEmpireID<=3; ++dwEmpireID)
		{
			sprintf(szEmpireTextConvFile, "%s/lang%d.cvt", localePath, dwEmpireID);
			if (!rkNetStream.LoadConvertTable(dwEmpireID, szEmpireTextConvFile))
			{
				TraceError("LoadLocaleData - CPythonNetworkStream::LoadConvertTable(%d, %s) FAILURE", dwEmpireID, szEmpireTextConvFile);
			}
		}
	}

#ifdef ENABLE_MOB_SCALE_SYSTEM
	if (!rkNPCMgr.LoadMobScale(szMobScale))
	{
		TraceError("LoadMobScale Error(%s) - file missing or empty, using default scale 1.0", szMobScale);
	}
#endif
	
	#ifdef ENABLE_SASH_SYSTEM
	char szItemScale[256];
	snprintf(szItemScale, sizeof(szItemScale), "%s/item_scale.txt", localePath);
	if (!rkItemMgr.LoadItemScale(szItemScale))
		Tracenf("LoadLocaleData: error while loading %s.", szItemScale);
	#endif
	/*
#if defined(ENABLE_SHOW_CHEST_DROP)
	char szChestDrop[256];
	snprintf(szChestDrop, sizeof(szChestDrop), "locale/en/chest_drop", localePath);
	if (!rkItemMgr.LoadChestDropInfo(szChestDrop))
	{
		TraceError("LoadLocaleData - LoadChestDropInfo(%s) Error", szChestDrop);
		return false;
	}
#endif
	*/

#ifdef ENABLE_WIKI
	CPythonWiki::Instance().ReadData(localePath);
#endif
#ifdef CRAFTING_SYSTEM
	// Load crafting categories with locale-specific names
	{
		char szCraftingCategories[256];
		bool bLoaded = false;
		_snprintf(szCraftingCategories, sizeof(szCraftingCategories), "%s/crafting_categories.txt", localePath);
		bLoaded = rkCrafting.LoadCategoriesFromPack(szCraftingCategories);
		if (!bLoaded)
		{
			_snprintf(szCraftingCategories, sizeof(szCraftingCategories), "%s/crafting_categories.txt", "locale/common");
			bLoaded = rkCrafting.LoadCategoriesFromPack(szCraftingCategories);
		}
		if (!bLoaded)
		{
			// Fallback: add default English categories if no locale file found
			TraceError("LoadLocaleData - Crafting categories not found, using defaults");
			rkCrafting.EnsureDefaultCategories();
		}
	}
	// Load crafting recipes once during locale data load.
	// Prefer per-locale path; fallback to common and root if missing.
	{
		char szCraftingRecipes[256];
		bool bLoaded = false;
		_snprintf(szCraftingRecipes, sizeof(szCraftingRecipes), "%s/crafting_recipes.txt", localePath);
		bLoaded = rkCrafting.LoadRecipesFromPack(szCraftingRecipes);
		if (!bLoaded)
		{
			_snprintf(szCraftingRecipes, sizeof(szCraftingRecipes), "%s/crafting_recipes.txt", "locale/common");
			bLoaded = rkCrafting.LoadRecipesFromPack(szCraftingRecipes);
		}
		if (!bLoaded)
		{
			// Last resort: try root path (packed in client) if available
			_snprintf(szCraftingRecipes, sizeof(szCraftingRecipes), "%s", "crafting_recipes.txt");
			bLoaded = rkCrafting.LoadRecipesFromPack(szCraftingRecipes);
		}
		if (!bLoaded)
		{
			TraceError("LoadLocaleData - Crafting recipes not found for locale (%s)", localePath);
		}
	}
#endif
#ifdef ENABLE_CASUAL_MODE_SYSTEM
	if (!CPythonCasualModeConfig::Instance().Load(localePathCommon, localePath))
	{
		Tracenf("LoadLocaleData - CasualModeConfig not loaded");
	}
#endif
#ifdef ENABLE_DAILY_DELIVERY_SYSTEM
	if (!CPythonDailyDeliveryConfig::Instance().Load(localePathCommon, localePath))
	{
		Tracenf("LoadLocaleData - DailyDeliveryConfig not loaded");
	}
#endif
#ifdef ENABLE_BATTLEPASS
	BattlePassManager::Instance().LoadBattlePass();
#endif
	NANOEND
	return true;
}
// END_OF_SUPPORT_NEW_KOREA_SERVER

unsigned __GetWindowMode(bool windowed)
{
	if (windowed)
	{
#ifdef ENABLE_WINDOW_RESIZE
		// Origins-style: WS_OVERLAPPEDWINDOW includes WS_THICKFRAME so Windows
		// shows the edge/corner resize cursor without custom NCHITTEST.
		return WS_OVERLAPPEDWINDOW;
#else
		return WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
#endif
	}

	return WS_POPUP;
}

#ifdef ENABLE_DISCORD_STUFF
bool CPythonApplication::Create(PyObject* poSelf, const char* c_szName, const char* c_szMiniName, int width, int height, int Windowed)
#else
bool CPythonApplication::Create(PyObject* poSelf, const char* c_szName, int width, int height, int Windowed)
#endif
{
	NANOBEGIN
	STARTUP_LOG_SCOPE("CPythonApplication::Create");
		Windowed = CPythonSystem::Instance().IsWindowed() ? 1 : 0;

	bool bAnotherWindow = false;

	if (FindWindow(NULL, c_szName))
		bAnotherWindow = true;

	m_dwWidth = width;
	m_dwHeight = height;

#ifdef ENABLE_WINDOW_RESIZE
	// Max resize = resolution from metin2.cfg (passed into Create). Never below min.
	m_dwResizeMaxWidth = (DWORD)width;
	m_dwResizeMaxHeight = (DWORD)height;
	if (m_dwResizeMaxWidth < RESIZE_MIN_WIDTH)
		m_dwResizeMaxWidth = RESIZE_MIN_WIDTH;
	if (m_dwResizeMaxHeight < RESIZE_MIN_HEIGHT)
		m_dwResizeMaxHeight = RESIZE_MIN_HEIGHT;
	// WINDOW_CLIENT can exceed WIDTH after maximize on a larger monitor (2K/4K).
	// Keep resize ceiling at least as large as the last client size.
	{
		const DWORD cw = m_pySystem.GetWindowClientWidth();
		const DWORD ch = m_pySystem.GetWindowClientHeight();
		if (cw > m_dwResizeMaxWidth)
			m_dwResizeMaxWidth = cw;
		if (ch > m_dwResizeMaxHeight)
			m_dwResizeMaxHeight = ch;
	}
#endif

	// Window
	UINT WindowMode = __GetWindowMode(Windowed ? true : false);

#ifdef ENABLE_DISCORD_STUFF
	oldIcon = LoadIcon(GetInstance(), MAKEINTRESOURCE(IDI_METIN2));
	{
		STARTUP_LOG_SCOPE("CMSWindow::Create");
		if (!CMSWindow::Create(c_szName, 4, 0, WindowMode, oldIcon, IDC_CURSOR_NORMAL))
#else
	{
		STARTUP_LOG_SCOPE("CMSWindow::Create");
		if (!CMSWindow::Create(c_szName, 4, 0, WindowMode, ::LoadIcon(GetInstance(), MAKEINTRESOURCE(IDI_METIN2)), IDC_CURSOR_NORMAL))
#endif
	{
		//PyErr_SetString(PyExc_RuntimeError, "CMSWindow::Create failed");
		TraceError("CMSWindow::Create failed");
		SET_EXCEPTION(CREATE_WINDOW);
		return false;
	}
	}

	if (m_pySystem.IsUseDefaultIME())
	{
		CPythonIME::Instance().UseDefaultIME();
	}
#if defined(ENABLE_DISCORD_RPC)
	m_pyNetworkStream.Discord_Start();
#endif

	// ???u?? ??????
	// ????T IME ?? ?????u? ???? ???????
	// ?????? ???u?? ??? ??????
	if (!m_pySystem.IsWindowed() && (m_pySystem.IsUseDefaultIME() || LocaleService_IsEUROPE()))
	{
		m_isWindowed = false;
		m_isWindowFullScreenEnable = TRUE;
		__SetFullScreenWindow(GetWindowHandle(), width, height, m_pySystem.GetBPP());

		Windowed = true;
	}
	else
	{
		int fitWidth = static_cast<int>(m_pySystem.GetWidth());
		int fitHeight = static_cast<int>(m_pySystem.GetHeight());

#ifdef ENABLE_WINDOW_RESIZE
		// Startup windowed size from WINDOW_CLIENT_* (last session), not WIDTH/HEIGHT (max).
		if (Windowed)
		{
			const DWORD cw = m_pySystem.GetWindowClientWidth();
			const DWORD ch = m_pySystem.GetWindowClientHeight();
			if (cw >= RESIZE_MIN_WIDTH && ch >= RESIZE_MIN_HEIGHT)
			{
				fitWidth = (int)cw;
				fitHeight = (int)ch;
				if (fitWidth > (int)m_dwResizeMaxWidth)
					fitWidth = (int)m_dwResizeMaxWidth;
				if (fitHeight > (int)m_dwResizeMaxHeight)
					fitHeight = (int)m_dwResizeMaxHeight;
			}
		}
#endif

#ifdef ENABLE_WINDOW_START_CENTER_FRATELLO
		if (Windowed)
		{
			// 1) Citeste rezolutia din metin2.cfg (ex: 1920x1080 = plafon fullscreen/maximize).
			// 2) Windowed: daca nu incap pe work-area, maximize silent (fara Show) �
			//    altfel SW_MAXIMIZE face flash 1s apoi Hide din CLIENT_OPTIMIZATION.
			bool placedOnWorkArea = false;
#ifdef ENABLE_WINDOW_RESIZE
			// Probe size (hidden) ca DWM/chrome metrics sa fie valide
			{
				RECT rcProbe = { 0, 0, fitWidth, fitHeight };
				const DWORD style = (DWORD)::GetWindowLong(GetWindowHandle(), GWL_STYLE);
				const DWORD exStyle = (DWORD)::GetWindowLong(GetWindowHandle(), GWL_EXSTYLE);
				::AdjustWindowRectEx(&rcProbe, style, ::GetMenu(GetWindowHandle()) != NULL, exStyle);
				::SetWindowPos(GetWindowHandle(), NULL, 0, 0,
					(int)(rcProbe.right - rcProbe.left), (int)(rcProbe.bottom - rcProbe.top),
					SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOREDRAW);
			}

			int fitClientW = 0, fitClientH = 0;
			if (GetWindowedFitClientSize(&fitClientW, &fitClientH) &&
				(fitWidth > fitClientW || fitHeight > fitClientH))
			{
				if (ApplyWindowedWorkAreaMaximize(false))
				{
					RECT rcClient;
					::GetClientRect(GetWindowHandle(), &rcClient);
					fitWidth = (int)(rcClient.right - rcClient.left);
					fitHeight = (int)(rcClient.bottom - rcClient.top);
					if (fitWidth < 800)
						fitWidth = 800;
					if (fitHeight < 600)
						fitHeight = 600;

					m_dwWidth = (DWORD)fitWidth;
					m_dwHeight = (DWORD)fitHeight;
					placedOnWorkArea = true;

					UI::CWindowManager::Instance().SetScreenSize(fitWidth, fitHeight);
				}
			}
#endif
			if (!placedOnWorkArea)
			{
				AdjustSize(fitWidth, fitHeight);
				m_dwWidth = (DWORD)fitWidth;
				m_dwHeight = (DWORD)fitHeight;
#ifdef ENABLE_WINDOW_RESIZE
				m_bWindowedAtFitMax = false;
#endif
				UI::CWindowManager::Instance().SetScreenSize(fitWidth, fitHeight);

				RECT rcWork;
				::SystemParametersInfo(SPI_GETWORKAREA, 0, &rcWork, 0);

				const int workW = rcWork.right - rcWork.left;
				const int workH = rcWork.bottom - rcWork.top;

				RECT rcWindow;
				::GetWindowRect(GetWindowHandle(), &rcWindow);

				const int windowW = rcWindow.right - rcWindow.left;
				const int windowH = rcWindow.bottom - rcWindow.top;

				int posX = rcWork.left + (workW - windowW) / 2;
				int posY = rcWork.top + (workH - windowH) / 2;

				if (posX < rcWork.left)
					posX = rcWork.left;
				if (posY < rcWork.top)
					posY = rcWork.top;
				if (posX + windowW > rcWork.right)
					posX = rcWork.right - windowW;
				if (posY + windowH > rcWork.bottom)
					posY = rcWork.bottom - windowH;

				SetPosition(posX, posY);
			}
		}
		else
		{
			AdjustSize(fitWidth, fitHeight);
			m_dwWidth = (DWORD)fitWidth;
			m_dwHeight = (DWORD)fitHeight;
		}
#else
		AdjustSize(fitWidth, fitHeight);
		m_dwWidth = fitWidth;
		m_dwHeight = fitHeight;
#endif

		if (Windowed)
		{
			m_isWindowed = true;

#ifndef ENABLE_WINDOW_START_CENTER_FRATELLO
			if (bAnotherWindow)
			{
				RECT rc;

				GetClientRect(&rc);

				int windowWidth = rc.right - rc.left;
				int windowHeight = (rc.bottom - rc.top);

				CMSApplication::SetPosition(GetScreenWidth() - windowWidth, GetScreenHeight() - 60 - windowHeight);
			}
#endif
		}
		else
		{
			m_isWindowed = false;
			SetPosition(0, 0);
		}
	}

	NANOEND
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////////
		///////////////////////////////////////////////////////////////////////////////////////////////////////////////////

		// Cursor
		{
			STARTUP_LOG_SCOPE("CreateCursors");
			if (!CreateCursors())
			{
				//PyErr_SetString(PyExc_RuntimeError, "CMSWindow::Cursors Create Error");
				TraceError("CMSWindow::Cursors Create Error");
				SET_EXCEPTION("CREATE_CURSOR");
				return false;
			}
		}

		if (!m_pySystem.IsNoSoundCard())
		{
			// Sound
			STARTUP_LOG_SCOPE("SoundManager.Create");
			if (!m_SoundManager.Create())
			{
				// NOTE : ??????? ??�???? ????
				//		LogBox(ApplicationStringTable_GetStringz(IDS_WARN_NO_SOUND_DEVICE));
			}
			else
			{
				// AudioLib (miniaudio) � HWND optional; pastrat pentru compat API.
				m_SoundManager.SetDirectSoundWindow(GetWindowHandle());
			}
		}

		extern bool GRAPHICS_CAPS_SOFTWARE_TILING;

		if (!m_pySystem.IsAutoTiling())
			GRAPHICS_CAPS_SOFTWARE_TILING = m_pySystem.IsSoftwareTiling();

		// Device
		{
			STARTUP_LOG_SCOPE("CreateDevice");
			if (!CreateDevice(m_dwWidth, m_dwHeight, Windowed, m_pySystem.GetBPP(), m_pySystem.GetFrequency()))
				return false;

			// Upload textures registered before D3D11 existed (effect/UI preload in system.py).
			CResourceManager::Instance().RestoreDeviceObjects();
			STARTUP_LOG("CreateDevice: RestoreDeviceObjects (deferred textures)");
#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
			{
				char szUiList[MAX_PATH];
				ClientPath_MakeUnderRoot(CLIENT_UI_CACHE_DIR "\\interface_images.txt", szUiList, sizeof(szUiList));
				CResourceManager::Instance().PreloadResourceListFile(
					szUiList, RESOURCE_PRELOAD_BUDGET_MS, RESOURCE_PRELOAD_MAX_LOADS);
				// Seed UI set from disk (Seed = no flush while this file is open for read).
				FILE* fpUi = nullptr;
				if (fopen_s(&fpUi, szUiList, "r") == 0 && fpUi)
				{
					char line[1024];
					while (fgets(line, sizeof(line), fpUi))
					{
						size_t len = strlen(line);
						while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' '))
							line[--len] = '\0';
						if (len && line[0] != '#')
							CResourceManager::Instance().SeedUiResourcePath(line);
					}
					fclose(fpUi);
				}
				STARTUP_LOG("CreateDevice: UI preload list");
			}
#endif
		}

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		ApplyTargetFps(static_cast<unsigned int>(CPythonSystem::Instance().GetTargetFps()));
#else
		// Auto-detect monitor refresh rate and set FPS cap accordingly
		{
			extern float g_fGameFPS;
			UINT uRefreshRate = CGraphicBase::GetMonitorRefreshRate();
			if (uRefreshRate >= 60 && uRefreshRate <= 360)
			{
				m_iFPS = static_cast<int>(uRefreshRate);
				g_fGameFPS = static_cast<float>(uRefreshRate);
			}
			else
			{
				m_iFPS = 60;
				g_fGameFPS = 60.0f;
			}
		}
#endif

		GrannyCreateSharedDeformBuffer();

		if (m_pySystem.IsAutoTiling())
		{
			if (m_grpDevice.IsFastTNL())
			{
				m_pyBackground.ReserveSoftwareTilingEnable(false);
			}
			else
			{
				m_pyBackground.ReserveSoftwareTilingEnable(true);
			}
		}
		else
		{
			m_pyBackground.ReserveSoftwareTilingEnable(m_pySystem.IsSoftwareTiling());
		}

#if defined(ENABLE_CLIENT_OPTIMIZATION)
		SetVisibleMode(false);
#else
		SetVisibleMode(true);
#endif

		if (m_isWindowFullScreenEnable) //m_pySystem.IsUseDefaultIME() && !m_pySystem.IsWindowed())
		{
#if defined(ENABLE_CLIENT_OPTIMIZATION)
			SetWindowPos(GetWindowHandle(), HWND_NOTOPMOST, 0, 0, width, height, SWP_NOACTIVATE);
			SetVisibleMode(false);
#else
			SetWindowPos(GetWindowHandle(), HWND_TOP, 0, 0, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
#endif
		}

		if (!InitializeKeyboard(GetWindowHandle()))
			return false;

		m_pySystem.GetDisplaySettings();

		// Mouse
		if (m_pySystem.IsSoftwareCursor())
			SetCursorMode(CURSOR_MODE_SOFTWARE);
		else
			SetCursorMode(CURSOR_MODE_HARDWARE);

		// Network
		if (!m_netDevice.Create())
		{
			//PyErr_SetString(PyExc_RuntimeError, "NetDevice::Create failed");
			TraceError("NetDevice::Create failed");
			SET_EXCEPTION("CREATE_NETWORK");
			return false;
		}

		if (!m_grpDevice.IsFastTNL())
			CGrannyLODController::SetMinLODMode(true);

		m_pyItem.Create();

		// Other Modules
		{
			STARTUP_LOG_SCOPE("DefaultFont_Startup + IME + TextTail");
			DefaultFont_Startup();

			CPythonIME::Instance().Create(GetWindowHandle());
			CPythonIME::Instance().SetText("", 0);
			CPythonTextTail::Instance().Initialize();
		}
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
		if (!m_BadgeNotificationManager.Create())
		{
			TraceError("CBadgeNotificationManager::Create - FAILURE");
			return false;
		}
#endif
		// Light Manager
		m_LightManager.Initialize();

		CGraphicImageInstance::CreateSystem(32);
#ifdef ENABLE_DISCORD_STUFF
		NID.cbSize = sizeof(NID);
		NID.hIcon = oldIcon;
		NID.hWnd = GetWindowHandle();
		NID.uFlags = NIF_ICON | NIF_TIP;
		strcpy(NID.szTip, c_szMiniName);
		NID.uCallbackMessage = WM_APP + 1;
		NID.hBalloonIcon = NID.hIcon;
		Shell_NotifyIcon(NIM_ADD, &NID);
#endif
		// ???
		STICKYKEYS sStickKeys;
		memset(&sStickKeys, 0, sizeof(sStickKeys));
		sStickKeys.cbSize = sizeof(sStickKeys);
		SystemParametersInfo( SPI_GETSTICKYKEYS, sizeof(sStickKeys), &sStickKeys, 0 );
		m_dwStickyKeysFlag = sStickKeys.dwFlags;

		// ????
		sStickKeys.dwFlags &= ~(SKF_AVAILABLE|SKF_HOTKEYACTIVE);
		SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(sStickKeys), &sStickKeys, 0 );

		// SphereMap
		{
			STARTUP_LOG_SCOPE("CreateSphereMap");
			CGrannyMaterial::CreateSphereMap(0, "d:/ymir work/special/spheremap.jpg");
			CGrannyMaterial::CreateSphereMap(1, "d:/ymir work/special/spheremap01.jpg");
		}

#ifdef ENABLE_DEBUG_OVERLAY
		CDebugOverlay::Instance().Initialize();
		CPlayerTraceDebug::Instance().Initialize();
		CGrassDebugOverlay::Instance().Initialize();
		CCsmDebugOverlay::Instance().Initialize();
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
		CWaterDebugOverlay::Instance().Initialize();
#endif
		CMobTraceDebug::Instance().Initialize();
		CUiTraceDebug::Instance().Initialize();
#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG
		MobVisDiag::ResetSession();
#endif
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
		CPerfSystem::Instance().Initialize();
#endif
		HANG_WATCHDOG_START();
		HANG_SET_PHASE("CreateDone");
		STARTUP_LOG("CPythonApplication::Create DONE");
		return true;
}

void CPythonApplication::SetGlobalCenterPosition(long x, long y)
{
	CPythonBackground& rkBG=CPythonBackground::Instance();
	rkBG.GlobalPositionToLocalPosition(x, y);

	float z = CPythonBackground::Instance().GetHeight(x, y);

	CPythonApplication::Instance().SetCenterPosition(x, y, z);
}

void CPythonApplication::SetCenterPosition(float fx, float fy, float fz)
{
	const float nx = +fx;
	const float ny = -fy;
	const float nz = +fz;
#if defined(ENABLE_CAMERA_MOTION_SMOOTH) && ENABLE_CAMERA_MOTION_SMOOTH
#ifndef CAMERA_CENTER_SNAP_DIST
#define CAMERA_CENTER_SNAP_DIST 280.0f
#endif
	// Warp / huge step: snap smooth target so follow never "drags the world".
	// Compare against the smooth eye (not only center) — after atlas goto the
	// center was already updated while smooth lagged → no snap → empty frustum.
	if (m_bCenterSmoothValid)
	{
		const float dx = nx - m_v3CenterSmooth.x;
		const float dy = ny - m_v3CenterSmooth.y;
		const float dz = nz - m_v3CenterSmooth.z;
		if ((dx * dx + dy * dy + dz * dz) >= (CAMERA_CENTER_SNAP_DIST * CAMERA_CENTER_SNAP_DIST))
		{
			m_v3CenterSmooth.x = nx;
			m_v3CenterSmooth.y = ny;
			m_v3CenterSmooth.z = nz;
		}
	}
#endif
	m_v3CenterPosition.x = nx;
	m_v3CenterPosition.y = ny;
	m_v3CenterPosition.z = nz;
}

void CPythonApplication::SnapCameraToCenter()
{
#if defined(ENABLE_CAMERA_MOTION_SMOOTH) && ENABLE_CAMERA_MOTION_SMOOTH
	m_v3CenterSmooth = m_v3CenterPosition;
	m_bCenterSmoothValid = true;
#endif
	__UpdateCamera();
	OnCameraUpdate();
}

void CPythonApplication::GetCenterPosition(TPixelPosition * pPixelPosition)
{
	pPixelPosition->x = +m_v3CenterPosition.x;
	pPixelPosition->y = -m_v3CenterPosition.y;
	pPixelPosition->z = +m_v3CenterPosition.z;
}


void CPythonApplication::SetServerTime(time_t tTime)
{
	m_dwStartLocalTime	= ELTimer_GetMSec();
	m_tServerTime		= tTime;
	m_tLocalStartTime	= time(0);
}

time_t CPythonApplication::GetServerTime()
{
	return (ELTimer_GetMSec() - m_dwStartLocalTime) + m_tServerTime;
}

// 2005.03.28 - MALL ??????? ?????? ?�??? ?????? ???????? time(0) ???? ?????????
//              ???_? ?????? ?????? ????? ???? ?�? ???? �???? ?????? ???
time_t CPythonApplication::GetServerTimeStamp()
{
	return (time(0) - m_tLocalStartTime) + m_tServerTime;
}

float CPythonApplication::GetGlobalTime()
{
	return m_fGlobalTime;
}

float CPythonApplication::GetGlobalElapsedTime()
{
	return m_fGlobalElapsedTime;
}

#ifndef ENABLE_ORIGINS_FPS_SYSTEM
void CPythonApplication::SetFPS(int iFPS)
{
	m_iFPS = iFPS;
	DX::StepTimer::instance().SetTargetFPS(static_cast<uint32_t>(iFPS > 0 ? iFPS : 0));
}
#endif

int CPythonApplication::GetWidth()
{
	return m_dwWidth;
}

int CPythonApplication::GetHeight()
{
	return m_dwHeight;
}

void CPythonApplication::SetConnectData(const char * c_szIP, int iPort)
{
	m_strIP = c_szIP;
	m_iPort = iPort;
}

void CPythonApplication::GetConnectData(std::string & rstIP, int & riPort)
{
	rstIP	= m_strIP;
	riPort	= m_iPort;
}

void CPythonApplication::EnableSpecialCameraMode()
{
	m_isSpecialCameraMode = TRUE;
}

void CPythonApplication::SetCameraSpeed(int iPercentage)
{
	m_fCameraRotateSpeed = c_fDefaultCameraRotateSpeed * float(iPercentage) / 100.0f;
	m_fCameraPitchSpeed = c_fDefaultCameraPitchSpeed * float(iPercentage) / 100.0f;
	m_fCameraZoomSpeed = c_fDefaultCameraZoomSpeed * float(iPercentage) / 100.0f;
}

void CPythonApplication::SetForceSightRange(int iRange)
{
	m_iForceSightRange = iRange;
}

#ifdef USE_CAPTCHA_SYSTEM
void CPythonApplication::SetWindowInvisible(bool invisible)
{
	if (invisible)
	{
		SetWindowDisplayAffinity(GetWindowHandle(), WDA_MONITOR);
	}
	else
	{
		SetWindowDisplayAffinity(GetWindowHandle(), WDA_NONE);
	}
}

bool CPythonApplication::IsWindowVisisble()
{
	DWORD affinity = 0;
	if (GetWindowDisplayAffinity(GetWindowHandle(), &affinity))
	{
		if (affinity & WDA_NONE)
		{
			return true;
		}
	}

	return false;
}

bool CPythonApplication::SaveImage(const char* c_szFileName, uint16_t wPin)
{
	cimg_library::CImg<unsigned char> image(62, 27, 1, 3);

	cimg_forXY(image, x, y)
	{
		image(x, y, 0, 0) = 0;
		image(x, y, 0, 1) = 0;
		image(x, y, 0, 2) = 0;
	}

	unsigned char static s_blackColor[]    = { 0,      0,      0   };
	unsigned char static s_whiteColor[]    = { 255,    255,    255 };

	image.draw_text(5, 1, std::to_string(wPin).c_str(), s_whiteColor, s_blackColor, 1, 26);

	char szPath[256];
	snprintf(szPath, sizeof(szPath), "UserData//%s", c_szFileName);

	image.save(szPath);

	return true;
}
#endif

void CPythonApplication::Clear()
{
	m_pySystem.Clear();
}
#ifdef ENABLE_WHISPER_FLASHING
#include <Windows.h>
void CPythonApplication::FlashApplication()
{
	HWND hWnd = GetWindowHandle();
	FLASHWINFO fi;
	fi.cbSize = sizeof(FLASHWINFO);
	fi.hwnd = hWnd;
	fi.dwFlags = FLASHW_ALL | FLASHW_TIMERNOFG;
	fi.uCount = 0;
	fi.dwTimeout = 0;
	FlashWindowEx(&fi);
}
#endif
void CPythonApplication::Destroy()
{
	HANG_WATCHDOG_STOP();
	PerfBench_Shutdown();
	GpuFrameTimer_Release();
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	CPerfSystem::Instance().Shutdown();
#endif
#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
	CResourceManager::Instance().FlushUiResourceList();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
	CDebugOverlay::Instance().Destroy();
	UsageRamGpuLog_Shutdown();
#if defined(ENABLE_FPS_BOTTLENECK_LOG) && ENABLE_FPS_BOTTLENECK_LOG
	FpsBn_Shutdown();
#endif
	CPlayerTraceDebug::Instance().Destroy();
	CGrassDebugOverlay::Instance().Destroy();
	CCsmDebugOverlay::Instance().Destroy();
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
	CWaterDebugOverlay::Instance().Destroy();
#endif
	CMobTraceDebug::Instance().Destroy();
	CUiTraceDebug::Instance().Destroy();
#endif
	// SphereMap
	CGrannyMaterial::DestroySphereMap();
#ifdef ENABLE_DISCORD_STUFF
	if (oldIcon != NULL)
		DestroyIcon(oldIcon);
	oldIcon = NULL;

	if (NID.hIcon != NULL)
		DestroyIcon(NID.hIcon);
	NID.hIcon = NULL;
	Shell_NotifyIcon(NIM_DELETE, &NID);
	ZeroMemory(&NID, sizeof(NOTIFYICONDATA));
#endif

#ifdef ENABLE_IKASHOP_RENEWAL
	// Before WndMgr/Python UI teardown — title boards + shop MSE cleanup.
	CPythonIkarusShop::instance().DeleteEntities();
#endif
	m_kWndMgr.Destroy();

#ifdef ENABLE_WINDOW_RESIZE
	PersistWindowedClientSize(false);
#endif
	CPythonSystem::Instance().SaveConfig();

	m_kRenderTargetManager.Destroy();
	
	DestroyCollisionInstanceSystem();
#ifdef ENABLE_ENTITY_OUTLINE
	CEntityOutlineRenderer::Instance().Destroy();
#endif

	m_pySystem.SaveInterfaceStatus();

	m_pyEventManager.Destroy();
	m_FlyingManager.Destroy();

	m_pyMiniMap.Destroy();

	m_pyTextTail.Destroy();
	m_pyChat.Destroy();
	m_kChrMgr.Destroy();
	m_RaceManager.Destroy();

	m_pyItem.Destroy();
	m_kItemMgr.Destroy();

	m_pyBackground.Destroy();

	m_kEftMgr.Destroy();
	m_LightManager.Destroy();
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
	m_BadgeNotificationManager.Destroy();
#endif
	// DEFAULT_FONT
	DefaultFont_Cleanup();
	// END_OF_DEFAULT_FONT

	GrannyDestroySharedDeformBuffer();

	m_pyGraphic.Destroy();
	//m_pyNetworkDatagram.Destroy();

#if defined(ENABLE_DISCORD_RPC)
	m_pyNetworkStream.Discord_Close();
#endif
	
	m_pyRes.Destroy();

	m_kGuildMarkDownloader.Disconnect();

	CGrannyModelInstance::DestroySystem();
	CGraphicImageInstance::DestroySystem();


	m_SoundManager.Destroy();
	m_grpDevice.Destroy();

	// FIXME : ??????? ???? ???? - [levites]
	//CAthTreeForestDX11::Instance().Clear();

	CAttributeInstance::DestroySystem();
	CTextFileLoader::DestroySystem();
	DestroyCursors();

	CMSApplication::Destroy();

	STICKYKEYS sStickKeys;
	memset(&sStickKeys, 0, sizeof(sStickKeys));
	sStickKeys.cbSize = sizeof(sStickKeys);
	sStickKeys.dwFlags = m_dwStickyKeysFlag;
	SystemParametersInfo( SPI_SETSTICKYKEYS, sizeof(sStickKeys), &sStickKeys, 0 );
}

#ifdef ENABLE_MULTI_FARM_BLOCK
void CPythonApplication::MultiFarmBlockIcon(BYTE bStatus)
{
#ifdef ENABLE_DISCORD_STUFF
	m_bFarmIsBlocked = !bStatus;
	ChangeIcon();
#else
	HICON exeIcon = bStatus ? LoadIcon(ms_hInstance, MAKEINTRESOURCE(IDI_METIN2)) : LoadIcon(ms_hInstance, MAKEINTRESOURCE(BLOCK_METIN2));
	SendMessage(GetWindowHandle(), WM_SETICON, ICON_BIG, (LPARAM)exeIcon);
#endif
}
#endif

#ifdef ENABLE_DISCORD_STUFF
void CPythonApplication::ChangeIcon()
{
	if (oldIcon != NULL)
		DestroyIcon(oldIcon);
	oldIcon = NULL;

	const DWORD count = CPythonChat::Instance().GetNewChatCount();
	if (count == 0)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2 : IDI_METIN2));
	else if (count == 1)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_1 : IDI_METIN2_1));
	else if (count == 2)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_2 :IDI_METIN2_2));
	else if (count == 3)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_3 :IDI_METIN2_3));
	else if (count == 4)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_4 :IDI_METIN2_4));
	else if (count == 5)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_5 :IDI_METIN2_5));
	else if (count == 6)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_6 :IDI_METIN2_6));
	else if (count == 7)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_7 :IDI_METIN2_7));
	else if (count == 8)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_8 :IDI_METIN2_8));
	else if (count == 9)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_9 :IDI_METIN2_9));
	else if (count > 9)
		oldIcon = LoadIcon(ms_hInstance, MAKEINTRESOURCE(m_bFarmIsBlocked ? BLOCK_METIN2_10 :IDI_METIN2_10));
	if (oldIcon == NULL)
		return;
	NID.uFlags = NIF_ICON;
	NID.hIcon = oldIcon;
	Shell_NotifyIcon(NIM_MODIFY, &NID);

	SendMessage(GetWindowHandle(), WM_SETICON, ICON_BIG, (LPARAM)oldIcon);
}
void CPythonApplication::SetTitle(const char* szTitle, const char* szMiniTitle)
{
	CMSWindow::SetText(szTitle);
	NID.uFlags = NIF_ICON | NIF_TIP;
	strcpy(NID.szTip, szMiniTitle);
	Shell_NotifyIcon(NIM_MODIFY, &NID);
}
void CPythonApplication::SetMessage(const char* szMsgTitle, const char* szMsgText)
{
	if (!CPythonSystem::Instance().GetStuffMessage())
		return;
	NID.uFlags = NIF_ICON | NIF_MESSAGE | NIF_INFO | NIF_TIP;
	strcpy(NID.szInfoTitle, szMsgTitle);
	strcpy(NID.szInfo, szMsgText);
	Shell_NotifyIconA(NIM_MODIFY, &NID);
}
#endif

#ifdef ENABLE_TARGET_PING
void CPythonApplication::SetConnectionPing(DWORD dwPing)
{
#ifdef ENABLE_PINGTIME
	SetGameSocketPing(dwPing);
#else
	(void)dwPing;
#endif
}
#endif

#ifdef ENABLE_PINGTIME
void CPythonApplication::SetGameSocketPing(DWORD dwPing)
{
	if (dwPing == 0 || dwPing >= 10000)
		return;

	m_dwGameSocketPing = dwPing;
	m_dwGameSocketPingTime = ELTimer_GetMSec();
}

DWORD CPythonApplication::GetPingTime()
{
	const DWORD dwNow = ELTimer_GetMSec();

	if (m_dwGameSocketPing > 0 && m_dwGameSocketPingTime > 0
		&& dwNow - m_dwGameSocketPingTime <= 15000)
		return m_dwGameSocketPing;

	return CPingManager::GetLastPing();
}
#endif
