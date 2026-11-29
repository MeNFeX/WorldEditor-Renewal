#pragma once

/*
 * GpuFrameTimer - GPU time per frame (D3D11 timestamp queries), for perf_bench.txt.
 * Begin after the frame's Begin(), End right before Present. Results are read
 * 2-4 frames later without flushing (D3D11_ASYNC_GETDATA_DONOTFLUSH), so the CPU
 * never waits on the GPU. A slot that is not ready is simply skipped (no stall).
 * Cost: 3 queries per frame.
 *
 * Also: adapter description (name, dedicated VRAM, vendor, integrated guess).
 */

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <d3d11.h>
#include <dxgi.h>

enum { GPU_FRAME_TIMER_SLOTS = 5 };

// ATH64 v98: GPU time per render pass. GpuFrameTimer_Mark(ctx, seg) is placed at the END
// of each pass; the GPU time since the previous mark (or frame begin) is billed to `seg`.
// Time from the last mark to End() is billed to GPU_SEG_UI (UI, text, cursor, rest).
enum EGpuSeg
{
	GPU_SEG_PRE = 0,   // frame begin -> RenderGame begin (clear, RT models before game)
	GPU_SEG_CULL,
	GPU_SEG_DEFORM,    // CS mesh deform dispatches
	GPU_SEG_REFL,      // v105: water + puddle planar reflections
	GPU_SEG_SHADOW,    // character shadow maps (CSM / cookie)
	GPU_SEG_SKY,       // v105: sky, lens flare (before), clouds
	GPU_SEG_AREA,      // v105: buildings / props (CMapOutdoor::RenderArea)
	GPU_SEG_TERRAIN,   // v105: terrain
	GPU_SEG_TREE,      // v105: speedtrees
	GPU_SEG_BG,        // rest of background (blend area, env setup)
	GPU_SEG_CHR,       // characters
	GPU_SEG_GRASS,
	GPU_SEG_WATER,
	GPU_SEG_EFX,       // RT models, snow, map fx, effects, items
	GPU_SEG_POST,      // flying, lens flare, screen filter, post FX
	GPU_SEG_END,       // damage numbers etc.
	GPU_SEG_UI,
	// v134: post-FX split (the rest of the old "post" stays in GPU_SEG_POST:
	// flying, PC blockers, lens flare, screen filter).
	GPU_SEG_HIZ,       // shared MSAA depth resolve + Hi-Z pyramid
	GPU_SEG_RSLV,      // MSAA colour resolve to the scene texture
	GPU_SEG_AO,        // ASSAO
	GPU_SEG_BLOOM,     // godrays + bloom / colour-grade composite
	GPU_SEG_DOF,
	GPU_SEG_AA,        // SMAA
	// v134b: finer split of the three biggest High-preset costs.
	GPU_SEG_SHD0C,     // shadow C0: characters / mobs
	GPU_SEG_SHD0P,     // shadow C0: near buildings
	GPU_SEG_SHD1,      // shadow C1 (props + stones + live-wind trees, amortized)
	GPU_SEG_SHD2,      // shadow C2 (static re-bake)
	GPU_SEG_SHD3,      // shadow C3 (static re-bake)
	GPU_SEG_AO_PREP,   // ASSAO: depth deinterleave + normals + depth mips
	GPU_SEG_AO_GEN,    // ASSAO: 4 x generate
	GPU_SEG_AO_BLUR,   // ASSAO: 4 x edge-aware blur
	GPU_SEG_AO_APPLY,  // ASSAO: full-res apply
	GPU_SEG_GCULL,     // grass GPU cull (3 compute passes)
	GPU_SEG_G24,       // grass draw, 24-blade bucket (near)
	GPU_SEG_G16,       // grass draw, 16-blade bucket
	GPU_SEG_G8,        // grass draw, 8-blade bucket (far)
	GPU_SEG_SHD1P,     // v134c: shadow C1 clear + stones + props (shd1 = its trees)
	GPU_SEG_COUNT
};
enum { GPU_FRAME_TIMER_MAX_MARKS = 64 };

inline const char* GpuFrameTimer_SegName(int seg)
{
	static const char* s_names[GPU_SEG_COUNT] = {
		"pre", "cull", "def", "refl", "shd", "sky", "area", "trn", "tree", "bg", "chr", "grass", "water", "efx", "post", "end", "ui",
		"hiz", "rslv", "ao", "bloom", "dof", "aa",
		"shd0c", "shd0p", "shd1", "shd2", "shd3", "aoprep", "aogen", "aoblur", "aoapp", "gcull", "g24", "g16", "g8", "shd1p" };
	return (seg >= 0 && seg < GPU_SEG_COUNT) ? s_names[seg] : "?";
}

struct SGpuFrameTimerSlot
{
	ID3D11Query* disjoint;
	ID3D11Query* tsBegin;
	ID3D11Query* tsEnd;
	ID3D11Query* marks[GPU_FRAME_TIMER_MAX_MARKS];
	int markSeg[GPU_FRAME_TIMER_MAX_MARKS];
	unsigned markCount;
	bool pending;
};

struct SGpuFrameTimerState
{
	SGpuFrameTimerSlot slots[GPU_FRAME_TIMER_SLOTS];
	ID3D11Device* device; // not owned: queries are recreated if the device changes
	unsigned frame;
	bool created;
	bool failed;
	bool inFrame;
	unsigned activeSlot;
	double sumMs;
	unsigned count;
	// Per-pass sums since the last GpuFrameTimer_FormatSegments (perf_bench window).
	double segSumMs[GPU_SEG_COUNT];
	unsigned segFrames;
};

inline SGpuFrameTimerState& GpuFrameTimer_State()
{
	static SGpuFrameTimerState s_state;
	static bool s_init = false;
	if (!s_init)
	{
		ZeroMemory(&s_state, sizeof(s_state));
		s_init = true;
	}
	return s_state;
}

inline void GpuFrameTimer_Release()
{
	SGpuFrameTimerState& s = GpuFrameTimer_State();
	for (int i = 0; i < GPU_FRAME_TIMER_SLOTS; ++i)
	{
		SGpuFrameTimerSlot& sl = s.slots[i];
		if (sl.disjoint) { sl.disjoint->Release(); sl.disjoint = NULL; }
		if (sl.tsBegin) { sl.tsBegin->Release(); sl.tsBegin = NULL; }
		if (sl.tsEnd) { sl.tsEnd->Release(); sl.tsEnd = NULL; }
		for (int m = 0; m < GPU_FRAME_TIMER_MAX_MARKS; ++m)
			if (sl.marks[m]) { sl.marks[m]->Release(); sl.marks[m] = NULL; }
		sl.markCount = 0;
		sl.pending = false;
	}
	s.created = false;
	s.inFrame = false;
	s.device = NULL;
}

inline bool GpuFrameTimer_Create(ID3D11Device* pDevice)
{
	SGpuFrameTimerState& s = GpuFrameTimer_State();
	if (s.created && s.device == pDevice)
		return true;
	if (s.created)
		GpuFrameTimer_Release(); // device recreated (reset / adapter change)
	if (s.failed || !pDevice)
		return false;

	D3D11_QUERY_DESC dj = { D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
	D3D11_QUERY_DESC ts = { D3D11_QUERY_TIMESTAMP, 0 };
	for (int i = 0; i < GPU_FRAME_TIMER_SLOTS; ++i)
	{
		SGpuFrameTimerSlot& sl = s.slots[i];
		if (FAILED(pDevice->CreateQuery(&dj, &sl.disjoint)) ||
			FAILED(pDevice->CreateQuery(&ts, &sl.tsBegin)) ||
			FAILED(pDevice->CreateQuery(&ts, &sl.tsEnd)))
		{
			GpuFrameTimer_Release();
			s.failed = true;
			return false;
		}
		for (int m = 0; m < GPU_FRAME_TIMER_MAX_MARKS; ++m)
		{
			if (FAILED(pDevice->CreateQuery(&ts, &sl.marks[m])))
			{
				GpuFrameTimer_Release();
				s.failed = true;
				return false;
			}
		}
		sl.markCount = 0;
		sl.pending = false;
	}
	s.created = true;
	s.device = pDevice;
	return true;
}

// Returns true when the slot is free (result collected or dropped).
inline bool GpuFrameTimer_Collect(ID3D11DeviceContext* pContext, SGpuFrameTimerSlot& sl)
{
	if (!sl.pending)
		return true;

	D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj;
	if (pContext->GetData(sl.disjoint, &dj, sizeof(dj), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
		return false;
	UINT64 t0 = 0, t1 = 0;
	if (pContext->GetData(sl.tsBegin, &t0, sizeof(t0), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
		return false;
	if (pContext->GetData(sl.tsEnd, &t1, sizeof(t1), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
		return false;
	UINT64 tm[GPU_FRAME_TIMER_MAX_MARKS];
	for (unsigned m = 0; m < sl.markCount; ++m)
	{
		if (pContext->GetData(sl.marks[m], &tm[m], sizeof(UINT64), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
			return false;
	}

	sl.pending = false;
	if (!dj.Disjoint && dj.Frequency && t1 > t0)
	{
		SGpuFrameTimerState& st = GpuFrameTimer_State();
		const double toMs = 1000.0 / (double)dj.Frequency;
		st.sumMs += (double)(t1 - t0) * toMs;
		++st.count;
		UINT64 prev = t0;
		for (unsigned m = 0; m < sl.markCount; ++m)
		{
			const UINT64 cur = tm[m] < prev ? prev : tm[m];
			const int seg = sl.markSeg[m];
			if (seg >= 0 && seg < GPU_SEG_COUNT)
				st.segSumMs[seg] += (double)(cur - prev) * toMs;
			prev = cur;
		}
		if (t1 > prev)
			st.segSumMs[GPU_SEG_UI] += (double)(t1 - prev) * toMs;
		++st.segFrames;
	}
	return true;
}

inline void GpuFrameTimer_Begin(ID3D11Device* pDevice, ID3D11DeviceContext* pContext)
{
	SGpuFrameTimerState& s = GpuFrameTimer_State();
	s.inFrame = false;
	if (!pContext || !GpuFrameTimer_Create(pDevice))
		return;

	// Harvest every finished slot (oldest first is not required: results are summed).
	for (int i = 0; i < GPU_FRAME_TIMER_SLOTS; ++i)
		GpuFrameTimer_Collect(pContext, s.slots[i]);

	const unsigned slot = s.frame % GPU_FRAME_TIMER_SLOTS;
	SGpuFrameTimerSlot& sl = s.slots[slot];
	if (sl.pending)
		return; // GPU more than 5 frames behind: skip measuring this frame, never wait

	pContext->Begin(sl.disjoint);
	pContext->End(sl.tsBegin);
	sl.markCount = 0;
	s.activeSlot = slot;
	s.inFrame = true;
}

// v105: true only while the MAIN-view background renders (not reflections), so
// CMapOutdoor::OnRender can mark area / terrain / tree without splitting other passes.
inline bool& GpuFrameTimer_MainBgPass()
{
	static bool s_bMainBg = false;
	return s_bMainBg;
}

// End of a render pass (see EGpuSeg). No-op outside a measured frame or when full.
inline void GpuFrameTimer_Mark(ID3D11DeviceContext* pContext, int seg)
{
	SGpuFrameTimerState& s = GpuFrameTimer_State();
	if (!s.inFrame || !pContext)
		return;
	SGpuFrameTimerSlot& sl = s.slots[s.activeSlot];
	if (sl.markCount >= GPU_FRAME_TIMER_MAX_MARKS)
		return;
	pContext->End(sl.marks[sl.markCount]);
	sl.markSeg[sl.markCount] = seg;
	++sl.markCount;
}

// perf_bench extra line: "gpu-pass pre=.. shd=.. bg=.. chr=.. ... ui=.." (avg ms/frame).
// out==NULL: reset only.
inline void GpuFrameTimer_FormatSegments(char* out, size_t outSize)
{
	SGpuFrameTimerState& s = GpuFrameTimer_State();
	if (out && outSize && s.segFrames)
	{
		size_t len = (size_t)_snprintf(out, outSize, "gpu-pass(ms/frame, %u frames)", s.segFrames);
		for (int i = 0; i < GPU_SEG_COUNT && len < outSize; ++i)
		{
			const int w = _snprintf(out + len, outSize - len, " %s=%.3f",
				GpuFrameTimer_SegName(i), s.segSumMs[i] / (double)s.segFrames);
			if (w < 0)
				break;
			len += (size_t)w;
		}
		out[outSize - 1] = '\0';
	}
	for (int i = 0; i < GPU_SEG_COUNT; ++i)
		s.segSumMs[i] = 0.0;
	s.segFrames = 0;
}

inline void GpuFrameTimer_End(ID3D11DeviceContext* pContext)
{
	SGpuFrameTimerState& s = GpuFrameTimer_State();
	if (!s.inFrame || !pContext)
		return;
	SGpuFrameTimerSlot& sl = s.slots[s.activeSlot];
	pContext->End(sl.tsEnd);
	pContext->End(sl.disjoint);
	sl.pending = true;
	s.inFrame = false;
	++s.frame;
}

// Average GPU ms per measured frame since the last call; 0 if nothing measured.
inline double GpuFrameTimer_ConsumeAvgMs(unsigned* pCount)
{
	SGpuFrameTimerState& s = GpuFrameTimer_State();
	const double avg = s.count ? s.sumMs / (double)s.count : 0.0;
	if (pCount)
		*pCount = s.count;
	s.sumMs = 0.0;
	s.count = 0;
	return avg;
}

// "NVIDIA GeForce GTX 1070 Ti vram=8192MB shared=16000MB vendor=10DE igpu=0"
inline void GpuFrameTimer_DescribeAdapter(ID3D11Device* pDevice, char* out, size_t outSize, bool* pIntegrated)
{
	if (!out || !outSize)
		return;
	strncpy(out, "unknown", outSize - 1);
	out[outSize - 1] = '\0';
	if (pIntegrated)
		*pIntegrated = false;
	if (!pDevice)
		return;

	IDXGIDevice* pDxgiDevice = NULL;
	if (FAILED(pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&pDxgiDevice)) || !pDxgiDevice)
		return;
	IDXGIAdapter* pAdapter = NULL;
	if (SUCCEEDED(pDxgiDevice->GetAdapter(&pAdapter)) && pAdapter)
	{
		DXGI_ADAPTER_DESC desc;
		if (SUCCEEDED(pAdapter->GetDesc(&desc)))
		{
			char name[128];
			WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, name, sizeof(name), NULL, NULL);
			name[sizeof(name) - 1] = '\0';
			const unsigned vramMB = (unsigned)(desc.DedicatedVideoMemory / (1024 * 1024));
			const unsigned sharedMB = (unsigned)(desc.SharedSystemMemory / (1024 * 1024));
			// Integrated: the driver reports a unified memory architecture (Win10+,
			// D3D11 OPTIONS2). Fallback guess: iGPUs report only a small carve-out as
			// "dedicated" (Intel ~128 MB). Intel Arc (dedicated) has >= 4 GB.
			bool igpu = vramMB < 1024 || (desc.VendorId == 0x8086 && vramMB < 2048);
			D3D11_FEATURE_DATA_D3D11_OPTIONS2 opt2;
			ZeroMemory(&opt2, sizeof(opt2));
			if (SUCCEEDED(pDevice->CheckFeatureSupport(D3D11_FEATURE_D3D11_OPTIONS2, &opt2, sizeof(opt2))))
				igpu = opt2.UnifiedMemoryArchitecture ? true : false;
			if (pIntegrated)
				*pIntegrated = igpu;
			_snprintf(out, outSize, "%s vram=%uMB shared=%uMB vendor=%04X igpu=%d",
				name, vramMB, sharedMB, (unsigned)desc.VendorId, igpu ? 1 : 0);
			out[outSize - 1] = '\0';
		}
		pAdapter->Release();
	}
	pDxgiDevice->Release();
}
