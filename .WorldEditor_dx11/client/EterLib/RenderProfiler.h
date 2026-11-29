#pragma once

#include "../EterBase/Singleton.h"

#ifdef ENABLE_DEBUG_OVERLAY
#include "DebugFrameStats.h"
#endif

#if defined(ENABLE_RENDER_PROFILE) || defined(ENABLE_DEBUG_OVERLAY)

enum EProfileScope
{
	PROF_UPD_CHARS = 0,
	PROF_UPD_CHARS_PER_ENTITY,
	PROF_UPD_CHARS_ATTACK,
	PROF_UPD_CHARS_MOTION,
	PROF_UPD_CHARS_TRANSFORM,
	PROF_UPD_CHARS_PICK,
	PROF_UPD_EFFECTS,
	PROF_UPD_EFFECTS_ATTACHED_UPD,
	PROF_UPD_EFFECTS_WORLD_UPD,
	PROF_UPD_OTHER,

	PROF_FRAME_SETUP,
	PROF_RENDER_CULLING,
	PROF_RENDER_DEFORM,
	PROF_DEFORM_VISIBLE_CHARS,
	PROF_DEFORM_BONE_SAMPLE,
	PROF_DEFORM_MATRICES,
	PROF_DEFORM_SKINNING,
	PROF_DEFORM_VB_LOCK,
	PROF_DEFORM_HORSE,
	PROF_DEFORM_SKIPPED,

	PROF_SHADOW_SETUP,
	PROF_SHADOW_RT_BEGIN,
	PROF_SHADOW_RT_END,
	PROF_SHADOW_CHAR_RENDER,
	PROF_SHADOW_OTHER,

	PROF_BG_TERRAIN,
	PROF_BG_TERRAIN_PATCHES,
	PROF_BG_OBJECTS,
	PROF_BG_SPEEDTREE,
	PROF_BG_SKY,
	PROF_BG_DUNGEON,
	PROF_BG_STATIC_SHADOWS,
	PROF_BG_DYNAMIC_SHADOWS,
	PROF_BG_BEFORE_LENSFLARE,
	PROF_BG_AFTER_LENSFLARE,
	PROF_BG_WATER,
	PROF_BG_SNOW,
	PROF_BG_OTHER,

	PROF_RENDER_CHARACTERS,
	PROF_RENDER_EFFECTS,
	PROF_RENDER_EFFECTS_ATTACHED_RND,
	PROF_RENDER_EFFECTS_WORLD_RND,
	PROF_RENDER_EFFECTS_MAP_FLUSH,
	PROF_RENDER_POSTPROCESS,
	PROF_RENDER_FLYING,
	PROF_RENDER_LENSFLARE,

	PROF_UI_WINDOWS,
	PROF_RENDER_GAME,
	PROF_TEXTTAILS_UPDATE,
	PROF_TEXTTAILS_RENDER,
	PROF_TEXTTAILS_PICKING,
	PROF_TEXTTAILS_ARRANGE,
	PROF_PYTHON_UI_UPDATE,
	PROF_PYTHON_UI_PICKING,
	PROF_PYTHON_UI_TOOLTIP,
	PROF_PYTHON_UI_SCRIPT,
	PROF_UI_MOUSE_FLUSH,
	PROF_PRESENT,

	PROF_FRAME_UPDATE_TOTAL,
	PROF_FRAME_RENDER_UI_TOTAL,
	PROF_SLEEP_WAIT_OTHER,
	PROF_PYTHON_UI_RENDER,

	PROF_SCOPE_COUNT
};

#endif

#if defined(ENABLE_RENDER_PROFILE) || defined(ENABLE_DEBUG_OVERLAY)

enum EProfileDrawCategory
{
	PROF_DRAW_TERRAIN = 0,
	PROF_DRAW_SPEEDTREE,
	PROF_DRAW_CHARACTERS,
	PROF_DRAW_SHADOWS,
	PROF_DRAW_EFFECTS,
	PROF_DRAW_UI,
	PROF_DRAW_TEXT,
	PROF_DRAW_OTHER,
	PROF_DRAW_CATEGORY_COUNT
};

#endif

#ifdef ENABLE_RENDER_PROFILE

enum EProfileCounter
{
	PROF_COUNTER_FRAMES = 0,
	PROF_COUNTER_DEFORM_CALLS,
	PROF_COUNTER_GPU_SKIN_CALLS,
	PROF_COUNTER_CPU_SKIN_CALLS,
	PROF_COUNTER_VB_LOCK,
	PROF_COUNTER_DEFORM_SKIPPED,
	PROF_COUNTER_DEFORM_HORSE,
	PROF_COUNTER_VISIBLE_DEFORM_CHARS,
	PROF_COUNTER_TEXTTAIL_VISIBLE,
	PROF_COUNTER_DRAW_CALLS,
	PROF_COUNTER_TRIANGLES,
	PROF_COUNTER_TERRAIN_PATCHES,
	PROF_COUNTER_OBJECTS_RENDERED,
	PROF_COUNTER_CHARS_RENDERED,
	PROF_COUNTER_EFFECTS_RENDERED,
	PROF_COUNTER_OVERLOAD_LEVEL,
	PROF_COUNTER_OVERLOAD_VISIBLE_ENTITIES,
	PROF_COUNTER_OVERLOAD_SKIPPED_DEFORM,
	PROF_COUNTER_OVERLOAD_SKIPPED_RENDER,
	PROF_COUNTER_OVERLOAD_SKIPPED_SHADOWS,
	PROF_COUNTER_OVERLOAD_SKIPPED_TEXTTAILS,
	PROF_COUNTER_OVERLOAD_SKIPPED_EFFECTS,
	PROF_COUNTER_OVERLOAD_ANIM_LOD,
	PROF_COUNTER_OVERLOAD_DRAW_CALLS_SAVED,
	PROF_COUNTER_MODELS_RENDERED,
	PROF_COUNTER_MATERIAL_CHANGES,
	PROF_COUNTER_TEXTURE_CHANGES,
	PROF_COUNTER_BONES_SAMPLED,
	PROF_COUNTER_ANIMATIONS_SAMPLED,
	PROF_COUNTER_COUNT
};

#ifdef ENABLE_RENDER_PROFILE
#ifdef ENABLE_RENDER_PROFILE_RAW
bool RenderProfileBypassGameOptimizations();
#else
inline bool RenderProfileBypassGameOptimizations() { return false; }
#endif
#endif

struct SProfileMetric
{
	unsigned long long totalTicks;
	unsigned long long callCount;
	bool available;
	bool instrumented;

	SProfileMetric()
		: totalTicks(0)
		, callCount(0)
		, available(false)
		, instrumented(false)
	{
	}
};

class CRenderProfiler : public CSingleton<CRenderProfiler>
{
public:
	CRenderProfiler();
	virtual ~CRenderProfiler();

	void Start();
	void StopAndWriteReport();
	void Toggle();

	bool IsRunning() const { return m_bRunning; }
	bool IsRawMode() const { return m_bRawMode; }
	bool WasRawSession() const { return m_sessionWasRaw; }

	void MarkWallFrameStart();
	void DiscardWallFrame();
	void NotifyFrameRendered();
	void CommitWallFrameIfPending();

	void BeginFrame();
	void EndFrame();

	void BeginScope(EProfileScope scope);
	void EndScope(EProfileScope scope);

	void AddCounter(EProfileCounter counter, unsigned long long value);
	void SetCounter(EProfileCounter counter, unsigned long long value);

	void SetDrawCategory(EProfileDrawCategory category);
	void RecordDrawCall(unsigned int triangleCount);

private:
	void ResetSession();
	void MarkInstrumentedScopes();
	const char* GetScopeLabel(EProfileScope scope) const;
	bool IsScopeInstrumented(EProfileScope scope) const;
	bool IsCounterInstrumented(EProfileCounter counter) const;
	void WriteScopeMs(FILE* fp, const char* label, EProfileScope scope, double parentMs, unsigned long long frames, const char* pctLabel) const;
	double TicksToMs(unsigned long long ticks) const;
	unsigned long long QueryTicks() const;
	double AvgScopeMs(EProfileScope scope, unsigned long long frames) const;

	bool m_bRunning;
	bool m_bRawMode;
	bool m_sessionWasRaw;
	unsigned long long m_qpcFrequency;
	unsigned long long m_sessionStartTicks;
	unsigned long long m_frameCounterAccum;
	unsigned long long m_totalFrameRealTicks;
	unsigned long long m_wallFrameStartTicks;
	bool m_wallFramePending;
	bool m_frameRenderedThisProcess;

	SProfileMetric m_metrics[PROF_SCOPE_COUNT];
	unsigned long long m_counters[PROF_COUNTER_COUNT];
	unsigned long long m_frameCounters[PROF_COUNTER_COUNT];
	unsigned long long m_drawCallsByCategory[PROF_DRAW_CATEGORY_COUNT];
	unsigned long long m_trianglesByCategory[PROF_DRAW_CATEGORY_COUNT];
	unsigned long long m_frameDrawCallsByCategory[PROF_DRAW_CATEGORY_COUNT];
	unsigned long long m_frameTrianglesByCategory[PROF_DRAW_CATEGORY_COUNT];
	EProfileDrawCategory m_drawCategory;

	enum { MAX_SCOPE_DEPTH = 32 };
	EProfileScope m_scopeStack[MAX_SCOPE_DEPTH];
	unsigned long long m_scopeStackStartTicks[MAX_SCOPE_DEPTH];
	int m_scopeDepth;
};

class CRenderProfileScope
{
public:
	explicit CRenderProfileScope(EProfileScope scope);
	~CRenderProfileScope();

private:
	EProfileScope m_scope;
	bool m_started;
};

#define PROFILE_SCOPE(name) CRenderProfileScope __profileScope_##__LINE__(name)
#ifdef ENABLE_DEBUG_OVERLAY
#undef PROFILE_SCOPE
#define PROFILE_SCOPE(name) \
	CRenderProfileScope __profileScope_##__LINE__(name); \
	CDebugOverlayScope __debugOverlayScope_##__LINE__(name)
#endif
#define PROFILE_BEGIN(name) do { if (CRenderProfiler::InstancePtr() && CRenderProfiler::Instance().IsRunning()) CRenderProfiler::Instance().BeginScope(name); } while (0)
#define PROFILE_END(name) do { if (CRenderProfiler::InstancePtr() && CRenderProfiler::Instance().IsRunning()) CRenderProfiler::Instance().EndScope(name); } while (0)
#define PROFILE_COUNTER_ADD(name, v) do { if (CRenderProfiler::InstancePtr() && CRenderProfiler::Instance().IsRunning()) CRenderProfiler::Instance().AddCounter(name, v); } while (0)
#define PROFILE_COUNTER_SET(name, v) do { if (CRenderProfiler::InstancePtr() && CRenderProfiler::Instance().IsRunning()) CRenderProfiler::Instance().SetCounter(name, v); } while (0)
#define PROFILE_SET_DRAW_CATEGORY(cat) \
	do { \
		if (CRenderProfiler::InstancePtr() && CRenderProfiler::Instance().IsRunning()) \
			CRenderProfiler::Instance().SetDrawCategory(cat); \
		DEBUG_OVERLAY_SET_DRAW_CATEGORY(cat); \
	} while (0)

#else

#ifdef ENABLE_DEBUG_OVERLAY
#include "DebugFrameStats.h"
#endif

inline bool RenderProfileBypassGameOptimizations() { return false; }

#ifdef ENABLE_DEBUG_OVERLAY
#define PROFILE_SCOPE(name) DEBUG_OVERLAY_PROFILE_SCOPE(name)
#define PROFILE_SET_DRAW_CATEGORY(cat) DEBUG_OVERLAY_SET_DRAW_CATEGORY(cat)
#else
#define PROFILE_SCOPE(name)
#define PROFILE_SET_DRAW_CATEGORY(cat)
#endif

#define PROFILE_BEGIN(name)
#define PROFILE_END(name)
#define PROFILE_COUNTER_ADD(name, v)
#define PROFILE_COUNTER_SET(name, v)

#endif
