#pragma once

/*
 * Granular DX11 pass profiler (CPU QPC + GPU timestamp queries).
 * Enable: metin2.cfg  DX11_PASS_PROFILE  1
 *      or: create empty file client-test/logs/dx11_pass_profile.enable
 * Log:    client-test/logs/dx11-pass-profile.txt  (1 Hz table)
 *
 * GPU times resolve 1–2 frames late (async queries). CPU/draws are same-frame.
 */


#include <windows.h>
#include <d3d11.h>

/*
 * Per-draw GPU capture (render_draw_cost.txt):
 *   While the profiler is enabled, one frame every DX11_DRAW_CAPTURE_MS (metin2.cfg,
 *   default 2000, 0 = off) gets a GPU timestamp after EVERY hooked draw and at every
 *   pass begin/end. Each draw is labelled with pass stack, VS/PS file, t0/t1 texture
 *   file, viewport size and blend state. Results are written 2-4 frames later
 *   (non-blocking GetData) as TOP draws + aggregates by pass / shader / texture /
 *   material group (EMA over captures). The capture frame is excluded from the
 *   regular 1 Hz pass averages.
 */

enum EDx11Pass
{
	DX11PASS_SHADOW_TOTAL = 0,
	DX11PASS_SHADOW_C0,
	DX11PASS_SHADOW_C1,
	DX11PASS_SHADOW_C2,
	DX11PASS_SHADOW_C3,
	DX11PASS_SHADOW_COOKIE,
	DX11PASS_WATER_REFLECT,
	DX11PASS_WATER_REFRACT,   // reserved (often unused)
	DX11PASS_PUDDLE_REFLECT,
	DX11PASS_WATER_SURFACE,
	DX11PASS_MAIN_TERRAIN,
	DX11PASS_MAIN_AREA,
	DX11PASS_MAIN_TREES,
	DX11PASS_MAIN_GRASS,
	DX11PASS_MAIN_CHARS,
	DX11PASS_MAIN_EFFECTS,
	DX11PASS_POSTFX_TOTAL,
	DX11PASS_POSTFX_RESOLVE,
	DX11PASS_POSTFX_SSAO,
	DX11PASS_POSTFX_GODRAYS,
	DX11PASS_POSTFX_BLOOM,
	DX11PASS_POSTFX_DOF,
	DX11PASS_POSTFX_SMAA,
	DX11PASS_UI,
	DX11PASS_PRESENT,
	// Nested inside DX11PASS_MAIN_TREES (not summed into the frame total).
	DX11PASS_TREES_VEG,        // custom vegetation (bush/plant meshes)
	DX11PASS_TREES_SPEEDTREE,  // SpeedTree branches + fronds + leaves
	// Top-level: character skinning (CPU Granny + mesh-deform compute dispatch).
	// Its GPU work used to be unstamped and landed on the next pass (C0 / sky).
	DX11PASS_MESH_DEFORM,
	// Top-level: back-buffer color+depth clear at frame start (GPU waits for a
	// free swap-chain buffer show up here).
	DX11PASS_FRAME_CLEAR,
	DX11PASS_COUNT
};

class CDx11PassProfiler
{
public:
	static CDx11PassProfiler& Instance();

	void SetDevice(ID3D11Device* pDevice, ID3D11DeviceContext* pContext);
	void Release();

	void SetEnabled(bool b);
	bool IsEnabled() const { return m_bEnabled; }
	void PollEnableFromConfig(); // file flag + cached cfg

	void BeginFrame();
	void EndFrameAndResolve();

	void BeginPass(EDx11Pass pass);
	void EndPass(EDx11Pass pass);

	// src: short static label of the submit path ("SHM" = ShaderManager, "SM" = StateManager).
	void RecordDraw(UINT triangles, const char* src = NULL);
	void RecordShaderChange();
	void RecordTextureChange();
	void SetPassRTSize(EDx11Pass pass, UINT w, UINT h);

	void SetVSyncHint(bool bVSync);
	void SetFpsLimitHint(bool bUnlimited);

	// Active pass for automatic draw attribution (nested = innermost)
	EDx11Pass GetActivePass() const;

	// Last 1 Hz window averages (async GPU). Used by Engine Perf Hub.
	float GetLastGpuFrameMs() const { return m_lastGpuFrameMs; }
	float GetLastCpuPassesMs() const { return m_lastCpuFrameMs; }
	UINT GetLastDrawCalls() const { return m_lastDrawCalls; }
	UINT GetLastTriangles() const { return m_lastTriangles; }
	void SetForceEnabled(bool b); // F9 / hub — keep GPU timestamps on for stress
	bool IsForceEnabled() const { return m_bForceEnabled; }

	struct SPassWindowAvg
	{
		float cpuMs;
		float gpuMs;
		float draws;
		float tris;
		float shaderChanges;
		float textureChanges;
		UINT rtW;
		UINT rtH;
		UINT frames;
		UINT gpuSamples;
	};
	bool HasLastWindow() const { return m_lastWindowFrames > 0; }
	UINT GetLastWindowFrames() const { return m_lastWindowFrames; }
	const SPassWindowAvg& GetLastWindowPass(EDx11Pass pass) const;
	static const char* PassDisplayName(EDx11Pass pass);

	// Debug name (WKPDID_D3DDebugObjectName) - read back by the per-draw capture and
	// shown by PIX/RenderDoc. Safe to call with NULL / empty.
	static void SetDebugName(ID3D11DeviceChild* pObj, const char* name);
	bool IsCapturingDraws() const { return m_capState == CAP_RECORDING; }

private:
	CDx11PassProfiler();
	~CDx11PassProfiler();

	enum { kRing = 3 };

	struct PassFrame
	{
		LONGLONG cpuTicks;
		UINT draws;
		UINT tris;
		UINT shaderChanges;
		UINT textureChanges;
		UINT rtW, rtH;
		bool used;
		bool gpuBegun;
		bool gpuEnded;
	};

	struct FrameSlot
	{
		ID3D11Query* pDisjoint;
		ID3D11Query* pTsBegin[DX11PASS_COUNT];
		ID3D11Query* pTsEnd[DX11PASS_COUNT];
		PassFrame pass[DX11PASS_COUNT];
		bool issued;
		bool resolved;
		bool captureFrame; // per-draw capture ran in this frame (excluded from averages)
	};

	struct Accum
	{
		double cpuMs;
		double gpuMs;
		UINT64 draws;
		UINT64 tris;
		UINT64 shaderChanges;
		UINT64 textureChanges;
		UINT frames;
		UINT rtW, rtH;
		UINT gpuSamples;
	};

	bool CreateQueries();
	void DestroyQueries();
	void ResolveSlot(int slot);
	void FlushLogIfDue();
	void ResetAccum();

	// ---- per-draw capture ----
	enum ECapState { CAP_IDLE = 0, CAP_RECORDING, CAP_WAIT };
	enum { kCapMax = 8192 };
	enum ECapKind { CAPK_DRAW = 0, CAPK_PASS_BEGIN, CAPK_PASS_END, CAPK_FRAME_END };
	struct SCapRec
	{
		unsigned char kind;
		signed char pass;      // innermost pass (or marker pass), -1 = none
		unsigned char blend;   // RT0 blend enabled
		unsigned char srvCount;
		UINT passMask;         // all active passes (inclusive attribution)
		UINT tris;
		float cpuUs;           // CPU time since the previous stamp (QPC) - bubble detection
		UINT64 psInv;          // pipeline stats: pixel-shader invocations (real shaded pixels)
		UINT64 vsInv;          // pipeline stats: vertex-shader invocations
		USHORT vpW, vpH;
		USHORT t0W, t0H;
		const char* src;
		char vs[28];
		char ps[32];
		char t0[72];
		char t1[56];
	};
	bool CapEnsurePool();
	void CapDestroyPool();
	void CapStart();
	void CapPush(ECapKind kind, int pass, UINT tris, const char* src);
	void CapFinishFrame();
	void CapTryResolve();
	void CapWriteReport(const UINT64* ts, UINT n, UINT64 freq);
	void CapLabelDraw(SCapRec& r);

	ECapState m_capState;
	ID3D11Query* m_pCapDisjoint;
	ID3D11Query** m_ppCapTs;      // kCapMax
	ID3D11Query** m_ppCapStats;   // kCapMax pipeline-statistics (optional)
	bool m_capStatsOk;
	bool m_capThisStats;          // this capture collects pixel counts (not timings)
	UINT m_capStarted;
	SCapRec* m_pCapRec;           // kCapMax
	UINT m_capCount;
	UINT m_capOverflow;
	UINT m_capWaitFrames;
	UINT m_capSerial;
	DWORD m_capLastStartMs;
	DWORD m_capIntervalMs;
	bool m_capPoolFailed;
	DWORD m_capThreadId;      // only the render thread stamps (immediate context)
	LONGLONG m_capLastQpc;

	bool m_bEnabled;
	bool m_bDeviceOk;
	bool m_bVSync;
	bool m_bUnlimited;
	ID3D11Device* m_pDevice;
	ID3D11DeviceContext* m_pContext;

	FrameSlot m_ring[kRing];
	int m_writeSlot;
	int m_activePassStack[16];
	int m_stackDepth;
	LONGLONG m_cpuPassStart[DX11PASS_COUNT];

	Accum m_accum[DX11PASS_COUNT];
	DWORD m_lastFlushMs;
	DWORD m_frameCountWindow;
	DWORD m_sumFrameMs;
	unsigned long long m_qpcFreq;

	bool m_bCfgChecked;
	bool m_bCfgWantEnable;
	bool m_bForceEnabled;
	float m_lastGpuFrameMs;
	float m_lastCpuFrameMs;
	UINT m_lastDrawCalls;
	UINT m_lastTriangles;
	SPassWindowAvg m_lastWindow[DX11PASS_COUNT];
	UINT m_lastWindowFrames;
};

class CDx11PassScope
{
public:
	explicit CDx11PassScope(EDx11Pass pass)
		: m_pass(pass)
		, m_active(CDx11PassProfiler::Instance().IsEnabled())
	{
		if (m_active)
			CDx11PassProfiler::Instance().BeginPass(m_pass);
	}
	~CDx11PassScope()
	{
		if (m_active)
			CDx11PassProfiler::Instance().EndPass(m_pass);
	}
private:
	EDx11Pass m_pass;
	bool m_active;
	CDx11PassScope(const CDx11PassScope&);
	CDx11PassScope& operator=(const CDx11PassScope&);
};

#define DX11PASS_SCOPE(pass) CDx11PassScope _dx11PassScope_##__LINE__(pass)

