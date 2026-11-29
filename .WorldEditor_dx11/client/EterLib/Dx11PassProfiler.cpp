#include "StdAfx.h"
#include "Dx11PassProfiler.h"


#include "../eterBase/ClientPath.h"
#include "../eterBase/Timer.h"
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <string>
#include <vector>
#include <unordered_map>
#include <algorithm>

#ifndef SAFE_RELEASE
#define SAFE_RELEASE(p) { if (p) { (p)->Release(); (p) = NULL; } }
#endif

#ifndef DX11_PASS_PROFILE_LOG
#define DX11_PASS_PROFILE_LOG CLIENT_LOG_PATH("dx11-pass-profile.txt")
#endif

#ifndef DX11_DRAW_COST_LOG
#define DX11_DRAW_COST_LOG CLIENT_LOG_PATH("render_draw_cost.txt")
#endif

// Same value as WKPDID_D3DDebugObjectName (d3dcommon.h) - defined locally so no
// dxguid.lib dependency. PIX / RenderDoc show these names too.
static const GUID kDx11ProfDebugNameGuid =
	{ 0x429b8c22, 0x9188, 0x4b0c, { 0x87, 0x42, 0xac, 0xb0, 0xbf, 0x85, 0xc2, 0x00 } };

void CDx11PassProfiler::SetDebugName(ID3D11DeviceChild* pObj, const char* name)
{
	if (!pObj || !name || !name[0])
		return;
	const UINT len = (UINT)strlen(name);
	pObj->SetPrivateData(kDx11ProfDebugNameGuid, len, name);
}

// Copies the TAIL of the object's debug name (paths: the end is the useful part).
static bool Dx11Prof_GetName(ID3D11DeviceChild* pObj, char* out, size_t cap)
{
	out[0] = 0;
	if (!pObj || cap < 2)
		return false;
	char buf[512];
	UINT sz = sizeof(buf) - 1;
	if (FAILED(pObj->GetPrivateData(kDx11ProfDebugNameGuid, &sz, buf)) || sz == 0)
		return false;
	if (sz > sizeof(buf) - 1)
		sz = sizeof(buf) - 1;
	buf[sz] = 0;
	const char* src = buf;
	if (sz > cap - 1)
		src = buf + (sz - (cap - 1));
	strncpy(out, src, cap - 1);
	out[cap - 1] = 0;
	return true;
}

const char* CDx11PassProfiler::PassDisplayName(EDx11Pass p)
{
	switch (p)
	{
	case DX11PASS_SHADOW_TOTAL: return "Shadow Total";
	case DX11PASS_SHADOW_C0: return "Cascade 0";
	case DX11PASS_SHADOW_C1: return "Cascade 1";
	case DX11PASS_SHADOW_C2: return "Cascade 2";
	case DX11PASS_SHADOW_C3: return "Cascade 3";
	case DX11PASS_SHADOW_COOKIE: return "Shadow Cookie";
	case DX11PASS_WATER_REFLECT: return "Water Reflection";
	case DX11PASS_WATER_REFRACT: return "Water Refraction";
	case DX11PASS_PUDDLE_REFLECT: return "Puddle Reflection";
	case DX11PASS_WATER_SURFACE: return "Water Surface";
	case DX11PASS_MAIN_TERRAIN: return "Main Terrain";
	case DX11PASS_MAIN_AREA: return "Main Area/Buildings";
	case DX11PASS_MAIN_TREES: return "Main Trees/Foliage";
	case DX11PASS_MAIN_GRASS: return "Main Grass";
	case DX11PASS_MAIN_CHARS: return "Main Characters";
	case DX11PASS_MAIN_EFFECTS: return "Main Effects";
	case DX11PASS_POSTFX_TOTAL: return "PostFX Total";
	case DX11PASS_POSTFX_RESOLVE: return "PostFX ResolveMSAA";
	case DX11PASS_POSTFX_SSAO: return "PostFX SSAO";
	case DX11PASS_POSTFX_GODRAYS: return "PostFX GodRays";
	case DX11PASS_POSTFX_BLOOM: return "PostFX Bloom";
	case DX11PASS_POSTFX_DOF: return "PostFX DoF";
	case DX11PASS_POSTFX_SMAA: return "PostFX SMAA";
	case DX11PASS_UI: return "UI";
	case DX11PASS_PRESENT: return "Present";
	case DX11PASS_TREES_VEG: return "  Trees: CustomVeg";
	case DX11PASS_TREES_SPEEDTREE: return "  Trees: SpeedTree";
	case DX11PASS_MESH_DEFORM: return "Char Deform (CS skin)";
	case DX11PASS_FRAME_CLEAR: return "Frame Clear (backbuffer)";
	default: return "?";
	}
}

static const char* PassName(EDx11Pass p)
{
	return CDx11PassProfiler::PassDisplayName(p);
}

const CDx11PassProfiler::SPassWindowAvg& CDx11PassProfiler::GetLastWindowPass(EDx11Pass pass) const
{
	static SPassWindowAvg s_empty;
	const int idx = (int)pass;
	if (idx < 0 || idx >= DX11PASS_COUNT)
		return s_empty;
	return m_lastWindow[idx];
}

CDx11PassProfiler& CDx11PassProfiler::Instance()
{
	static CDx11PassProfiler s;
	return s;
}

CDx11PassProfiler::CDx11PassProfiler()
	: m_capState(CAP_IDLE)
	, m_pCapDisjoint(NULL)
	, m_ppCapTs(NULL)
	, m_ppCapStats(NULL)
	, m_capStatsOk(false)
	, m_capThisStats(false)
	, m_capStarted(0)
	, m_pCapRec(NULL)
	, m_capCount(0)
	, m_capOverflow(0)
	, m_capWaitFrames(0)
	, m_capSerial(0)
	, m_capLastStartMs(0)
#ifdef AMERIA_PROBES_ON
	, m_capIntervalMs(2000)
#else
	, m_capIntervalMs(0) // per-draw GPU capture off (probes disabled)
#endif
	, m_capPoolFailed(false)
	, m_capThreadId(0)
	, m_capLastQpc(0)
	, m_bEnabled(false)
	, m_bDeviceOk(false)
	, m_bVSync(false)
	, m_bUnlimited(true)
	, m_pDevice(NULL)
	, m_pContext(NULL)
	, m_writeSlot(0)
	, m_stackDepth(0)
	, m_lastFlushMs(0)
	, m_frameCountWindow(0)
	, m_sumFrameMs(0)
	, m_qpcFreq(0)
	, m_bCfgChecked(false)
	, m_bCfgWantEnable(false)
	, m_bForceEnabled(false)
	, m_lastGpuFrameMs(0.0f)
	, m_lastCpuFrameMs(0.0f)
	, m_lastDrawCalls(0)
	, m_lastTriangles(0)
	, m_lastWindowFrames(0)
{
	ZeroMemory(m_ring, sizeof(m_ring));
	ZeroMemory(m_activePassStack, sizeof(m_activePassStack));
	ZeroMemory(m_cpuPassStart, sizeof(m_cpuPassStart));
	ZeroMemory(m_lastWindow, sizeof(m_lastWindow));
	ResetAccum();
	LARGE_INTEGER f;
	QueryPerformanceFrequency(&f);
	m_qpcFreq = (unsigned long long)f.QuadPart;
}

CDx11PassProfiler::~CDx11PassProfiler()
{
	Release();
}

void CDx11PassProfiler::ResetAccum()
{
	ZeroMemory(m_accum, sizeof(m_accum));
}

void CDx11PassProfiler::SetDevice(ID3D11Device* pDevice, ID3D11DeviceContext* pContext)
{
	Release();
	m_pDevice = pDevice;
	m_pContext = pContext;
	if (m_pDevice && m_pContext)
		m_bDeviceOk = CreateQueries();
	else
		m_bDeviceOk = false;
}

void CDx11PassProfiler::Release()
{
	CapDestroyPool();
	DestroyQueries();
	m_pDevice = NULL;
	m_pContext = NULL;
	m_bDeviceOk = false;
}

bool CDx11PassProfiler::CreateQueries()
{
	if (!m_pDevice)
		return false;

	D3D11_QUERY_DESC qd = {};
	for (int s = 0; s < kRing; ++s)
	{
		qd.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
		qd.MiscFlags = 0;
		if (FAILED(m_pDevice->CreateQuery(&qd, &m_ring[s].pDisjoint)))
			return false;

		qd.Query = D3D11_QUERY_TIMESTAMP;
		for (int p = 0; p < DX11PASS_COUNT; ++p)
		{
			if (FAILED(m_pDevice->CreateQuery(&qd, &m_ring[s].pTsBegin[p])))
				return false;
			if (FAILED(m_pDevice->CreateQuery(&qd, &m_ring[s].pTsEnd[p])))
				return false;
		}
		m_ring[s].issued = false;
		m_ring[s].resolved = true;
	}
	return true;
}

void CDx11PassProfiler::DestroyQueries()
{
	for (int s = 0; s < kRing; ++s)
	{
		SAFE_RELEASE(m_ring[s].pDisjoint);
		for (int p = 0; p < DX11PASS_COUNT; ++p)
		{
			SAFE_RELEASE(m_ring[s].pTsBegin[p]);
			SAFE_RELEASE(m_ring[s].pTsEnd[p]);
		}
		m_ring[s].issued = false;
	}
}

void CDx11PassProfiler::SetEnabled(bool b)
{
	m_bCfgWantEnable = b;
	m_bEnabled = (b || m_bForceEnabled) && m_bDeviceOk;
}

void CDx11PassProfiler::SetForceEnabled(bool b)
{
	m_bForceEnabled = b;
	m_bEnabled = (m_bCfgWantEnable || m_bForceEnabled) && m_bDeviceOk;
}

void CDx11PassProfiler::PollEnableFromConfig()
{
	// Cheap: check enable-file once, then every ~2s
	static DWORD s_lastPoll = 0;
	const DWORD now = ELTimer_GetMSec();
	if (m_bCfgChecked && (now - s_lastPoll) < 2000)
	{
		m_bEnabled = (m_bCfgWantEnable || m_bForceEnabled) && m_bDeviceOk;
		return;
	}
	s_lastPoll = now;
	m_bCfgChecked = true;

	bool want = false;
	const char* root = ClientPath_GetClientRoot();
	char path[MAX_PATH];
	if (root && root[0])
	{
		_snprintf(path, sizeof(path), "%s\\logs\\dx11_pass_profile.enable", root);
		path[sizeof(path) - 1] = 0;
		FILE* f = fopen(path, "r");
		if (f) { want = true; fclose(f); }
	}
	if (!want)
	{
		FILE* f = fopen("logs\\dx11_pass_profile.enable", "r");
		if (f) { want = true; fclose(f); }
	}
	// metin2.cfg line: DX11_PASS_PROFILE\t1
	if (!want)
	{
		FILE* cfg = fopen(CLIENT_SETTING_PATH("metin2.cfg"), "rt");
		if (cfg)
		{
			char line[256];
			while (fgets(line, sizeof(line), cfg))
			{
				char cmd[64], val[64];
				if (sscanf(line, "%63s %63s", cmd, val) >= 2)
				{
					if (_stricmp(cmd, "DX11_PASS_PROFILE") == 0 && atoi(val) != 0)
						want = true;
#ifdef AMERIA_PROBES_ON
					// Per-draw GPU timestamp capture (render_draw_cost.txt): probes builds only.
					else if (_stricmp(cmd, "DX11_DRAW_CAPTURE_MS") == 0)
					{
						const int ms = atoi(val);
						m_capIntervalMs = (ms <= 0) ? 0u : (DWORD)((ms < 500) ? 500 : ms);
					}
#endif
				}
			}
			fclose(cfg);
		}
	}
	m_bCfgWantEnable = want;
	m_bEnabled = (want || m_bForceEnabled) && m_bDeviceOk;
}

void CDx11PassProfiler::SetVSyncHint(bool bVSync) { m_bVSync = bVSync; }
void CDx11PassProfiler::SetFpsLimitHint(bool bUnlimited) { m_bUnlimited = bUnlimited; }

EDx11Pass CDx11PassProfiler::GetActivePass() const
{
	if (m_stackDepth <= 0)
		return (EDx11Pass)(-1);
	return (EDx11Pass)m_activePassStack[m_stackDepth - 1];
}

void CDx11PassProfiler::BeginFrame()
{
	PollEnableFromConfig();
	if (!m_bEnabled || !m_pContext)
		return;

	m_writeSlot = (m_writeSlot + 1) % kRing;
	FrameSlot& slot = m_ring[m_writeSlot];

	// Resolve oldest pending if ready
	for (int i = 0; i < kRing; ++i)
	{
		int s = (m_writeSlot + 1 + i) % kRing;
		if (m_ring[s].issued && !m_ring[s].resolved)
			ResolveSlot(s);
	}

	ZeroMemory(slot.pass, sizeof(slot.pass));
	slot.issued = false;
	slot.resolved = false;
	slot.captureFrame = false;
	m_stackDepth = 0;

	m_pContext->Begin(slot.pDisjoint);

	CapTryResolve();
	if (m_capState == CAP_IDLE && m_capIntervalMs > 0 && !m_capPoolFailed)
	{
		const DWORD now = ELTimer_GetMSec();
		if (m_capLastStartMs == 0 || now - m_capLastStartMs >= m_capIntervalMs)
		{
			m_capLastStartMs = now;
			CapStart();
			// Stats frame: let the timing frame follow ~200 ms later.
			if (m_capThisStats && m_capIntervalMs > 250)
				m_capLastStartMs = now - (m_capIntervalMs - 200);
		}
	}
}

void CDx11PassProfiler::BeginPass(EDx11Pass pass)
{
	if (!m_bEnabled || !m_pContext || pass < 0 || pass >= DX11PASS_COUNT)
		return;
	if (m_stackDepth >= 16)
		return;

	FrameSlot& slot = m_ring[m_writeSlot];
	if (m_capState == CAP_RECORDING)
		CapPush(CAPK_PASS_BEGIN, (int)pass, 0, NULL); // mask still excludes `pass`
	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	m_cpuPassStart[pass] = t.QuadPart;
	m_activePassStack[m_stackDepth++] = (int)pass;

	if (!slot.pass[pass].gpuBegun)
	{
		slot.pass[pass].used = true;
		slot.pass[pass].gpuBegun = true;
		m_pContext->End(slot.pTsBegin[pass]);
	}
}

void CDx11PassProfiler::EndPass(EDx11Pass pass)
{
	if (!m_bEnabled || !m_pContext || pass < 0 || pass >= DX11PASS_COUNT)
		return;

	LARGE_INTEGER t;
	QueryPerformanceCounter(&t);
	FrameSlot& slot = m_ring[m_writeSlot];
	if (m_cpuPassStart[pass] > 0)
		slot.pass[pass].cpuTicks += (t.QuadPart - m_cpuPassStart[pass]);
	m_cpuPassStart[pass] = 0;

	if (slot.pass[pass].gpuBegun && !slot.pass[pass].gpuEnded)
	{
		m_pContext->End(slot.pTsEnd[pass]);
		slot.pass[pass].gpuEnded = true;
	}
	if (m_capState == CAP_RECORDING)
		CapPush(CAPK_PASS_END, (int)pass, 0, NULL); // mask still includes `pass`

	if (m_stackDepth > 0 && m_activePassStack[m_stackDepth - 1] == (int)pass)
		--m_stackDepth;
	else
	{
		for (int i = m_stackDepth - 1; i >= 0; --i)
		{
			if (m_activePassStack[i] == (int)pass)
			{
				m_stackDepth = i;
				break;
			}
		}
	}
}

void CDx11PassProfiler::RecordDraw(UINT triangles, const char* src)
{
	if (!m_bEnabled)
		return;
	if (m_capState == CAP_RECORDING)
		CapPush(CAPK_DRAW, (m_stackDepth > 0) ? m_activePassStack[m_stackDepth - 1] : -1, triangles, src);
	if (m_stackDepth <= 0)
		return;
	EDx11Pass pass = (EDx11Pass)m_activePassStack[m_stackDepth - 1];
	FrameSlot& slot = m_ring[m_writeSlot];
	slot.pass[pass].draws += 1;
	slot.pass[pass].tris += triangles;
}

void CDx11PassProfiler::RecordShaderChange()
{
	if (!m_bEnabled || m_stackDepth <= 0)
		return;
	m_ring[m_writeSlot].pass[m_activePassStack[m_stackDepth - 1]].shaderChanges += 1;
}

void CDx11PassProfiler::RecordTextureChange()
{
	if (!m_bEnabled || m_stackDepth <= 0)
		return;
	m_ring[m_writeSlot].pass[m_activePassStack[m_stackDepth - 1]].textureChanges += 1;
}

void CDx11PassProfiler::SetPassRTSize(EDx11Pass pass, UINT w, UINT h)
{
	if (!m_bEnabled || pass < 0 || pass >= DX11PASS_COUNT)
		return;
	m_ring[m_writeSlot].pass[pass].rtW = w;
	m_ring[m_writeSlot].pass[pass].rtH = h;
}

void CDx11PassProfiler::EndFrameAndResolve()
{
	if (!m_bEnabled || !m_pContext)
		return;

	FrameSlot& slot = m_ring[m_writeSlot];
	if (m_capState == CAP_RECORDING)
	{
		CapFinishFrame();
		slot.captureFrame = true;
	}
	m_pContext->End(slot.pDisjoint);
	slot.issued = true;
	slot.resolved = false;

	// Try resolve previous slots
	for (int i = 0; i < kRing; ++i)
	{
		int s = (m_writeSlot + 1 + i) % kRing;
		if (m_ring[s].issued && !m_ring[s].resolved)
			ResolveSlot(s);
	}

	CapTryResolve();

	// Capture frame: thousands of timestamps + state reads inflate it - keep it
	// out of the 1 Hz averages (ResolveSlot skips it too).
	if (!slot.captureFrame)
		++m_frameCountWindow;
	FlushLogIfDue();
}

void CDx11PassProfiler::ResolveSlot(int s)
{
	FrameSlot& slot = m_ring[s];
	if (!slot.issued || slot.resolved || !m_pContext)
		return;
	if (slot.captureFrame)
	{
		slot.resolved = true;
		slot.issued = false;
		return;
	}

	// NEVER GetData(flags=0) — that flushes the GPU and can freeze the UI
	// thread (Not Responding) for seconds under map load / Extreme.
	D3D11_QUERY_DATA_TIMESTAMP_DISJOINT disjoint = {};
	HRESULT hr = m_pContext->GetData(slot.pDisjoint, &disjoint, sizeof(disjoint),
		D3D11_ASYNC_GETDATA_DONOTFLUSH);
	if (hr == S_FALSE)
		return; // not ready — try next frame
	if (FAILED(hr))
	{
		slot.resolved = true;
		slot.issued = false;
		return;
	}

	const bool gpuOk = (disjoint.Disjoint == FALSE && disjoint.Frequency > 0);

	for (int p = 0; p < DX11PASS_COUNT; ++p)
	{
		PassFrame& pf = slot.pass[p];
		if (!pf.used)
			continue;

		Accum& a = m_accum[p];
		const double cpuMs = (m_qpcFreq > 0)
			? ((double)pf.cpuTicks * 1000.0 / (double)m_qpcFreq)
			: 0.0;
		a.cpuMs += cpuMs;
		a.draws += pf.draws;
		a.tris += pf.tris;
		a.shaderChanges += pf.shaderChanges;
		a.textureChanges += pf.textureChanges;
		a.frames += 1;
		if (pf.rtW) a.rtW = pf.rtW;
		if (pf.rtH) a.rtH = pf.rtH;

		if (gpuOk)
		{
			UINT64 t0 = 0, t1 = 0;
			if (m_pContext->GetData(slot.pTsBegin[p], &t0, sizeof(t0), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
				m_pContext->GetData(slot.pTsEnd[p], &t1, sizeof(t1), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK &&
				t1 >= t0)
			{
				a.gpuMs += (double)(t1 - t0) * 1000.0 / (double)disjoint.Frequency;
				a.gpuSamples += 1;
			}
		}
	}

	slot.resolved = true;
	slot.issued = false;
}

void CDx11PassProfiler::FlushLogIfDue()
{
	const DWORD now = ELTimer_GetMSec();
	if (m_lastFlushMs == 0)
		m_lastFlushMs = now;
	if (now - m_lastFlushMs < 1000)
		return;
	if (m_frameCountWindow == 0)
	{
		m_lastFlushMs = now;
		return;
	}

	const double inv = 1.0 / (double)m_frameCountWindow;
	ZeroMemory(m_lastWindow, sizeof(m_lastWindow));
	m_lastWindowFrames = m_frameCountWindow;

	double sumCpu = 0.0, sumGpu = 0.0;
	UINT64 sumDraws = 0, sumTris = 0;
	for (int p = 0; p < DX11PASS_COUNT; ++p)
	{
		const Accum& a = m_accum[p];
		SPassWindowAvg& w = m_lastWindow[p];
		w.cpuMs = (float)(a.cpuMs * inv);
		w.gpuMs = (a.gpuSamples > 0) ? (float)(a.gpuMs / (double)a.gpuSamples) : 0.0f;
		w.draws = (float)((double)a.draws * inv);
		w.tris = (float)((double)a.tris * inv);
		w.shaderChanges = (float)((double)a.shaderChanges * inv);
		w.textureChanges = (float)((double)a.textureChanges * inv);
		w.rtW = a.rtW;
		w.rtH = a.rtH;
		w.frames = a.frames;
		w.gpuSamples = a.gpuSamples;
		sumDraws += a.draws;
		sumTris += a.tris;

		if (p == DX11PASS_SHADOW_TOTAL || p == DX11PASS_POSTFX_TOTAL ||
			p == DX11PASS_WATER_REFLECT || p == DX11PASS_PUDDLE_REFLECT ||
			p == DX11PASS_WATER_SURFACE || p == DX11PASS_MAIN_TERRAIN ||
			p == DX11PASS_MAIN_AREA || p == DX11PASS_MAIN_TREES ||
			p == DX11PASS_MAIN_CHARS || p == DX11PASS_MESH_DEFORM || p == DX11PASS_FRAME_CLEAR ||
			p == DX11PASS_MAIN_EFFECTS || p == DX11PASS_UI || p == DX11PASS_PRESENT)
		{
			sumCpu += w.cpuMs;
			sumGpu += w.gpuMs;
		}
	}

	m_lastGpuFrameMs = (float)sumGpu;
	m_lastCpuFrameMs = (float)sumCpu;
	m_lastDrawCalls = (UINT)((double)sumDraws * inv + 0.5);
	m_lastTriangles = (UINT)((double)sumTris * inv + 0.5);

	// File only when explicitly enabled (cfg / .enable). ForceEnabled alone feeds render_cost_log.
	if (m_bCfgWantEnable)
	{
		ClientPath_EnsureDir(CLIENT_LOGS_DIR);
		const char* root = ClientPath_GetClientRoot();
		char absPath[MAX_PATH];
		FILE* fp = NULL;
		if (root && root[0])
		{
			_snprintf(absPath, sizeof(absPath), "%s\\%s", root, DX11_PASS_PROFILE_LOG);
			absPath[sizeof(absPath) - 1] = 0;
			fp = fopen(absPath, "a");
		}
		if (!fp)
			fp = fopen(DX11_PASS_PROFILE_LOG, "a");
		if (fp)
		{
			const time_t ct = time(NULL);
			struct tm ctm = *localtime(&ct);
			fprintf(fp,
				"\n=== DX11 PASS PROFILE %02d:%02d:%02d | frames=%u | vsync=%d unlimited=%d | deviceOk=%d ===\n",
				ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
				m_frameCountWindow, m_bVSync ? 1 : 0, m_bUnlimited ? 1 : 0, m_bDeviceOk ? 1 : 0);
			fprintf(fp,
				"%-22s %8s %8s %8s %10s %7s %7s %8s\n",
				"PASS", "CPU_ms", "GPU_ms", "DRAWS", "TRIANGLES", "ShdChg", "TexChg", "RT");
			fprintf(fp,
				"%-22s %8s %8s %8s %10s %7s %7s %8s\n",
				"----------------------", "--------", "--------", "--------", "----------", "-------", "-------", "--------");
			for (int p = 0; p < DX11PASS_COUNT; ++p)
			{
				const SPassWindowAvg& w = m_lastWindow[p];
				if (w.frames == 0 && w.draws < 0.01f && w.cpuMs < 0.0001f && w.gpuMs < 0.0001f)
					continue;
				char rtBuf[32];
				if (w.rtW && w.rtH)
					_snprintf(rtBuf, sizeof(rtBuf), "%ux%u", w.rtW, w.rtH);
				else
					_snprintf(rtBuf, sizeof(rtBuf), "-");
				fprintf(fp, "%-22s %8.2f %8.2f %8.1f %10.0f %7.1f %7.1f %8s\n",
					PassName((EDx11Pass)p), w.cpuMs, w.gpuMs, w.draws, w.tris,
					w.shaderChanges, w.textureChanges, rtBuf);
			}
			fprintf(fp, "%-22s %8.2f %8.2f\n", "SUM(selected)", sumCpu, sumGpu);
			fprintf(fp, "Note: GPU ms async (1-2 frames lag). Nested Cascade inside Shadow Total — do not add both.\n");
			fprintf(fp, "If GPU Present ~ wall frame and CPU scopes small → GPU-bound fillrate.\n");
			fflush(fp);
			fclose(fp);
		}
	}

	ResetAccum();
	m_frameCountWindow = 0;
	m_lastFlushMs = now;
}


//////////////////////////////////////////////////////////////////////////
// Per-draw GPU capture
//////////////////////////////////////////////////////////////////////////

bool CDx11PassProfiler::CapEnsurePool()
{
	if (m_ppCapTs && m_pCapRec && m_pCapDisjoint)
		return true;
	if (!m_pDevice || m_capPoolFailed)
		return false;

	D3D11_QUERY_DESC qd = {};
	qd.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
	if (FAILED(m_pDevice->CreateQuery(&qd, &m_pCapDisjoint)))
	{
		m_capPoolFailed = true;
		return false;
	}
	m_ppCapTs = new ID3D11Query*[kCapMax];
	ZeroMemory(m_ppCapTs, sizeof(ID3D11Query*) * kCapMax);
	qd.Query = D3D11_QUERY_TIMESTAMP;
	for (UINT i = 0; i < kCapMax; ++i)
	{
		if (FAILED(m_pDevice->CreateQuery(&qd, &m_ppCapTs[i])))
		{
			CapDestroyPool();
			m_capPoolFailed = true;
			return false;
		}
	}
	m_pCapRec = new SCapRec[kCapMax];
	ZeroMemory(m_pCapRec, sizeof(SCapRec) * kCapMax);

	// Pipeline statistics per event: how many pixels/vertices each draw really shaded.
	m_ppCapStats = new ID3D11Query*[kCapMax];
	ZeroMemory(m_ppCapStats, sizeof(ID3D11Query*) * kCapMax);
	m_capStatsOk = true;
	qd.Query = D3D11_QUERY_PIPELINE_STATISTICS;
	for (UINT i = 0; i < kCapMax; ++i)
	{
		if (FAILED(m_pDevice->CreateQuery(&qd, &m_ppCapStats[i])))
		{
			m_capStatsOk = false;
			break;
		}
	}
	return true;
}

void CDx11PassProfiler::CapDestroyPool()
{
	if (m_ppCapTs)
	{
		for (UINT i = 0; i < kCapMax; ++i)
			SAFE_RELEASE(m_ppCapTs[i]);
		delete[] m_ppCapTs;
		m_ppCapTs = NULL;
	}
	if (m_ppCapStats)
	{
		for (UINT i = 0; i < kCapMax; ++i)
			SAFE_RELEASE(m_ppCapStats[i]);
		delete[] m_ppCapStats;
		m_ppCapStats = NULL;
	}
	m_capStatsOk = false;
	SAFE_RELEASE(m_pCapDisjoint);
	delete[] m_pCapRec;
	m_pCapRec = NULL;
	m_capState = CAP_IDLE;
	m_capCount = 0;
}

void CDx11PassProfiler::CapStart()
{
	if (!m_pContext || !CapEnsurePool())
		return;
	m_capCount = 0;
	m_capOverflow = 0;
	m_capWaitFrames = 0;
	m_capThreadId = GetCurrentThreadId();
	{
		LARGE_INTEGER q;
		QueryPerformanceCounter(&q);
		m_capLastQpc = q.QuadPart;
	}
	// Pipeline-statistics Begin/End around every draw serializes the GPU (+5 us per
	// draw), so pixel counts and timings come from two different frames: a stats frame,
	// then ~0.2 s later the timing frame that writes the report.
	m_capThisStats = m_capStatsOk && ((m_capStarted++ & 1u) == 0u);
	m_pContext->Begin(m_pCapDisjoint);
	m_pContext->End(m_ppCapTs[0]);
	if (m_capThisStats)
		m_pContext->Begin(m_ppCapStats[0]);
	SCapRec& r = m_pCapRec[0];
	ZeroMemory(&r, sizeof(r));
	r.kind = CAPK_FRAME_END;
	r.pass = -1;
	m_capState = CAP_RECORDING;
}

void CDx11PassProfiler::CapPush(ECapKind kind, int pass, UINT tris, const char* src)
{
	if (GetCurrentThreadId() != m_capThreadId)
		return;
	// Last slot is reserved for the frame-end stamp.
	if (kind != CAPK_FRAME_END && m_capCount + 2 >= (UINT)kCapMax)
	{
		++m_capOverflow;
		return;
	}
	if (m_capCount + 1 >= (UINT)kCapMax)
		return;
	const UINT idx = ++m_capCount;
	m_pContext->End(m_ppCapTs[idx]);
	if (m_capThisStats)
	{
		// stats[idx-1] spans the work between the previous event and this one.
		m_pContext->End(m_ppCapStats[idx - 1]);
		if (kind != CAPK_FRAME_END)
			m_pContext->Begin(m_ppCapStats[idx]);
	}

	SCapRec& r = m_pCapRec[idx];
	ZeroMemory(&r, sizeof(r));
	r.kind = (unsigned char)kind;
	r.pass = (signed char)pass;
	r.tris = tris;
	r.src = src;
	{
		LARGE_INTEGER q;
		QueryPerformanceCounter(&q);
		r.cpuUs = (m_qpcFreq > 0) ? (float)((double)(q.QuadPart - m_capLastQpc) * 1.0e6 / (double)m_qpcFreq) : 0.0f;
		m_capLastQpc = q.QuadPart;
	}
	UINT mask = 0;
	for (int i = 0; i < m_stackDepth; ++i)
		mask |= (1u << (UINT)m_activePassStack[i]);
	r.passMask = mask;
	if (kind == CAPK_DRAW)
		CapLabelDraw(r);
}

static void Dx11Prof_ShaderTail(ID3D11DeviceChild* p, char* out, size_t cap)
{
	if (!p)
	{
		strncpy(out, "-", cap);
		return;
	}
	char tmp[128];
	if (!Dx11Prof_GetName(p, tmp, sizeof(tmp)))
	{
		_snprintf(out, cap, "<sh %p>", (void*)p);
		out[cap - 1] = 0;
		return;
	}
	const char* base = tmp;
	for (const char* q = tmp; *q; ++q)
		if (*q == '/' || *q == '\\')
			base = q + 1;
	strncpy(out, base, cap - 1);
	out[cap - 1] = 0;
	char* dot = strstr(out, ".hlsl");
	if (dot)
		*dot = 0;
}

static void Dx11Prof_SrvLabel(ID3D11ShaderResourceView* srv, char* out, size_t cap, USHORT* pW, USHORT* pH)
{
	out[0] = 0;
	if (!srv)
	{
		strncpy(out, "-", cap);
		return;
	}
	UINT w = 0, h = 0, fmt = 0, bind = 0;
	bool tex2d = false;
	ID3D11Resource* res = NULL;
	srv->GetResource(&res);
	if (res)
	{
		ID3D11Texture2D* t2 = NULL;
		if (SUCCEEDED(res->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&t2)) && t2)
		{
			D3D11_TEXTURE2D_DESC d;
			t2->GetDesc(&d);
			w = d.Width; h = d.Height; fmt = (UINT)d.Format; bind = d.BindFlags;
			tex2d = true;
			t2->Release();
		}
	}
	if (pW) *pW = (USHORT)((w > 65535) ? 65535 : w);
	if (pH) *pH = (USHORT)((h > 65535) ? 65535 : h);

	if (!Dx11Prof_GetName(srv, out, cap) && !(res && Dx11Prof_GetName(res, out, cap)))
	{
		if (!tex2d)
			_snprintf(out, cap, "<buffer/other srv>");
		else if (bind & D3D11_BIND_DEPTH_STENCIL)
			_snprintf(out, cap, "<DEPTH %ux%u f%u>", w, h, fmt);
		else if (bind & D3D11_BIND_RENDER_TARGET)
			_snprintf(out, cap, "<RT %ux%u f%u>", w, h, fmt);
		else
			_snprintf(out, cap, "<unnamed tex %ux%u f%u>", w, h, fmt);
		out[cap - 1] = 0;
	}
	if (res)
		res->Release();
}

void CDx11PassProfiler::CapLabelDraw(SCapRec& r)
{
	ID3D11ShaderResourceView* srv[8] = {};
	m_pContext->PSGetShaderResources(0, 8, srv);
	UINT n = 0;
	for (int i = 0; i < 8; ++i)
		if (srv[i]) ++n;
	r.srvCount = (unsigned char)n;
	USHORT dummyW = 0, dummyH = 0;
	Dx11Prof_SrvLabel(srv[0], r.t0, sizeof(r.t0), &r.t0W, &r.t0H);
	Dx11Prof_SrvLabel(srv[1], r.t1, sizeof(r.t1), &dummyW, &dummyH);
	for (int i = 0; i < 8; ++i)
		SAFE_RELEASE(srv[i]);

	ID3D11PixelShader* ps = NULL;
	m_pContext->PSGetShader(&ps, NULL, NULL);
	Dx11Prof_ShaderTail(ps, r.ps, sizeof(r.ps));
	SAFE_RELEASE(ps);
	ID3D11VertexShader* vs = NULL;
	m_pContext->VSGetShader(&vs, NULL, NULL);
	Dx11Prof_ShaderTail(vs, r.vs, sizeof(r.vs));
	SAFE_RELEASE(vs);

	D3D11_VIEWPORT vp;
	UINT nvp = 1;
	m_pContext->RSGetViewports(&nvp, &vp);
	if (nvp >= 1)
	{
		r.vpW = (USHORT)((vp.Width > 65535.0f) ? 65535 : (vp.Width > 0.0f ? vp.Width : 0));
		r.vpH = (USHORT)((vp.Height > 65535.0f) ? 65535 : (vp.Height > 0.0f ? vp.Height : 0));
	}

	ID3D11BlendState* bs = NULL;
	FLOAT bf[4];
	UINT sm = 0;
	m_pContext->OMGetBlendState(&bs, bf, &sm);
	if (bs)
	{
		D3D11_BLEND_DESC bd;
		bs->GetDesc(&bd);
		r.blend = bd.RenderTarget[0].BlendEnable ? 1 : 0;
		bs->Release();
	}
}

void CDx11PassProfiler::CapFinishFrame()
{
	if (m_capState != CAP_RECORDING)
		return;
	CapPush(CAPK_FRAME_END, -1, 0, NULL);
	m_pContext->End(m_pCapDisjoint);
	m_capState = CAP_WAIT;
	m_capWaitFrames = 0;
}

void CDx11PassProfiler::CapTryResolve()
{
	if (m_capState != CAP_WAIT || !m_pContext)
		return;
	if (++m_capWaitFrames > 240)
	{
		m_capState = CAP_IDLE; // driver never returned - drop this capture
		return;
	}
	D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj = {};
	if (m_pContext->GetData(m_pCapDisjoint, &dj, sizeof(dj), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
		return;
	if (dj.Disjoint || dj.Frequency == 0)
	{
		m_capState = CAP_IDLE;
		return;
	}
	static std::vector<UINT64> s_ts;
	s_ts.resize(m_capCount + 1);
	for (UINT i = 0; i <= m_capCount; ++i)
	{
		if (m_pContext->GetData(m_ppCapTs[i], &s_ts[i], sizeof(UINT64), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK)
			return; // not all ready yet - retry next call
	}
	if (m_capThisStats)
	{
		for (UINT i = 1; i <= m_capCount; ++i)
		{
			D3D11_QUERY_DATA_PIPELINE_STATISTICS st = {};
			const HRESULT hr = m_pContext->GetData(m_ppCapStats[i - 1], &st, sizeof(st), D3D11_ASYNC_GETDATA_DONOTFLUSH);
			if (hr == S_FALSE)
				return; // retry next call (timestamps are cheap to re-read)
			m_pCapRec[i].psInv = SUCCEEDED(hr) ? st.PSInvocations : 0;
			m_pCapRec[i].vsInv = SUCCEEDED(hr) ? st.VSInvocations : 0;
		}
	}
	++m_capSerial;
	CapWriteReport(&s_ts[0], m_capCount, dj.Frequency);
	m_capState = CAP_IDLE;
}

namespace
{
	struct SCapAgg
	{
		double us;
		UINT draws;
		UINT64 tris;
		UINT64 px;     // pixel-shader invocations (pipeline stats; 0 if unsupported)
		UINT blendDraws;
		double cpuUs;  // CPU time spent before/for these events
		SCapAgg() : us(0.0), draws(0), tris(0), px(0), blendDraws(0), cpuUs(0.0) {}
	};
	struct SCapEma
	{
		double us, draws, tris, px, cpuUs;
		UINT lastSeen;
		SCapEma() : us(0.0), draws(0.0), tris(0.0), px(0.0), cpuUs(0.0), lastSeen(0) {}
	};
	typedef std::unordered_map<std::string, SCapAgg> TCapAggMap;
	typedef std::unordered_map<std::string, SCapEma> TCapEmaMap;

	static TCapEmaMap s_emaGroup;
	static TCapEmaMap s_emaShader;
	static TCapEmaMap s_emaTexture;
	static double s_emaPassUs[DX11PASS_COUNT + 1];
	static double s_emaPassDraws[DX11PASS_COUNT + 1];
	static double s_emaFrameUs = 0.0;
	static UINT s_emaCaptures = 0;

	static void CapEmaMerge(TCapEmaMap& ema, const TCapAggMap& cur, UINT serial)
	{
		const double a = (s_emaCaptures <= 1) ? 1.0 : 0.30;
		for (TCapEmaMap::iterator it = ema.begin(); it != ema.end(); ++it)
		{
			it->second.us *= (1.0 - a);
			it->second.draws *= (1.0 - a);
			it->second.tris *= (1.0 - a);
			it->second.px *= (1.0 - a);
			it->second.cpuUs *= (1.0 - a);
		}
		for (TCapAggMap::const_iterator it = cur.begin(); it != cur.end(); ++it)
		{
			SCapEma& e = ema[it->first];
			e.us += a * it->second.us;
			e.draws += a * (double)it->second.draws;
			e.tris += a * (double)it->second.tris;
			e.px += a * (double)it->second.px;
			e.cpuUs += a * it->second.cpuUs;
			e.lastSeen = serial;
		}
		for (TCapEmaMap::iterator it = ema.begin(); it != ema.end();)
		{
			if (it->second.us < 0.5 && serial - it->second.lastSeen > 15)
				it = ema.erase(it);
			else
				++it;
		}
	}

	static void CapPrintAgg(FILE* fp, const char* title, const TCapAggMap& m, double frameUs, int maxRows, bool byCpu = false)
	{
		std::vector<std::pair<double, const std::string*> > v;
		v.reserve(m.size());
		for (TCapAggMap::const_iterator it = m.begin(); it != m.end(); ++it)
			v.push_back(std::make_pair(byCpu ? it->second.cpuUs : it->second.us, &it->first));
		std::sort(v.begin(), v.end(), [](const std::pair<double, const std::string*>& a,
			const std::pair<double, const std::string*>& b) { return a.first > b.first; });
		fprintf(fp, "\n-- %s (this capture, %u keys) --\n", title, (unsigned)v.size());
		fprintf(fp, "  %9s %6s %6s %9s %8s %9s %8s %8s %6s  %s\n",
			"GPU_us", "%frm", "draws", "tris", "us/draw", "PSkpix", "us/Mpix", "CPU_us", "blend", "KEY");
		for (int i = 0; i < (int)v.size() && i < maxRows; ++i)
		{
			const SCapAgg& a = m.find(*v[i].second)->second;
			const double mpix = (double)a.px / 1.0e6;
			fprintf(fp, "  %9.1f %5.1f%% %6u %9llu %8.2f %9.1f %8.1f %8.1f %6u  %s\n",
				a.us, frameUs > 0.0 ? a.us * 100.0 / frameUs : 0.0, a.draws,
				(unsigned long long)a.tris, a.draws ? a.us / (double)a.draws : 0.0,
				(double)a.px / 1000.0, mpix > 0.001 ? a.us / mpix : 0.0, a.cpuUs, a.blendDraws, v[i].second->c_str());
		}
	}

	static void CapPrintEma(FILE* fp, const char* title, const TCapEmaMap& m, int maxRows)
	{
		std::vector<std::pair<double, const std::string*> > v;
		v.reserve(m.size());
		for (TCapEmaMap::const_iterator it = m.begin(); it != m.end(); ++it)
			v.push_back(std::make_pair(it->second.us, &it->first));
		std::sort(v.begin(), v.end(), [](const std::pair<double, const std::string*>& a,
			const std::pair<double, const std::string*>& b) { return a.first > b.first; });
		fprintf(fp, "\n-- %s (EMA over %u captures - stable ranking) --\n", title, s_emaCaptures);
		fprintf(fp, "  %9s %6s %8s %10s %8s %9s %8s %8s  %s\n",
			"GPU_us", "%frm", "draws", "tris", "us/draw", "PSkpix", "us/Mpix", "CPU_us", "KEY");
		for (int i = 0; i < (int)v.size() && i < maxRows; ++i)
		{
			const SCapEma& e = m.find(*v[i].second)->second;
			const double mpix = e.px / 1.0e6;
			fprintf(fp, "  %9.1f %5.1f%% %8.1f %10.0f %8.2f %9.1f %8.1f %8.1f  %s\n",
				e.us, s_emaFrameUs > 0.0 ? e.us * 100.0 / s_emaFrameUs : 0.0, e.draws, e.tris,
				e.draws > 0.01 ? e.us / e.draws : 0.0, e.px / 1000.0, mpix > 0.001 ? e.us / mpix : 0.0,
				e.cpuUs, v[i].second->c_str());
		}
	}
}

namespace
{
	struct SPxSnap { UINT64 px; UINT64 vs; UINT draws; };
	static std::unordered_map<std::string, SPxSnap> s_pxSnap;
	static bool s_pxSnapValid = false;
}

static void Dx11Prof_GroupKey(const char* passName, const char* vs, const char* ps, const char* t0, char* key, size_t cap)
{
	while (*passName == ' ') ++passName;
	_snprintf(key, cap, "%s | %s+%s | %s", passName, vs, ps, t0);
	key[cap - 1] = 0;
}

void CDx11PassProfiler::CapWriteReport(const UINT64* ts, UINT n, UINT64 freq)
{
	if (!m_pCapRec || n == 0 || freq == 0)
		return;

	{
		char gk[256];
		if (m_capThisStats)
		{
			// Pixel/vertex counts per material group; the next timing frame uses them.
			s_pxSnap.clear();
			for (UINT i = 1; i <= n; ++i)
			{
				const SCapRec& r = m_pCapRec[i];
				if (r.kind != CAPK_DRAW)
					continue;
				Dx11Prof_GroupKey((r.pass >= 0 && r.pass < DX11PASS_COUNT) ? PassDisplayName((EDx11Pass)r.pass) : "(no pass)",
					r.vs, r.ps, r.t0, gk, sizeof(gk));
				SPxSnap& s = s_pxSnap[gk];
				s.px += r.psInv;
				s.vs += r.vsInv;
				++s.draws;
			}
			s_pxSnapValid = true;
			return;
		}
		// Timing frame: per-draw pixels = average of its group in the last stats frame.
		for (UINT i = 1; i <= n; ++i)
		{
			SCapRec& r = m_pCapRec[i];
			r.psInv = 0;
			r.vsInv = 0;
			if (r.kind != CAPK_DRAW || !s_pxSnapValid)
				continue;
			Dx11Prof_GroupKey((r.pass >= 0 && r.pass < DX11PASS_COUNT) ? PassDisplayName((EDx11Pass)r.pass) : "(no pass)",
				r.vs, r.ps, r.t0, gk, sizeof(gk));
			std::unordered_map<std::string, SPxSnap>::const_iterator it = s_pxSnap.find(gk);
			if (it != s_pxSnap.end() && it->second.draws)
			{
				r.psInv = it->second.px / it->second.draws;
				r.vsInv = it->second.vs / it->second.draws;
			}
		}
	}

	const double toUs = 1.0e6 / (double)freq;
	static std::vector<double> s_cost;
	s_cost.assign(n + 1, 0.0);
	for (UINT i = 1; i <= n; ++i)
		s_cost[i] = (ts[i] > ts[i - 1]) ? (double)(ts[i] - ts[i - 1]) * toUs : 0.0;
	const double frameUs = (ts[n] > ts[0]) ? (double)(ts[n] - ts[0]) * toUs : 0.0;

	double passUs[DX11PASS_COUNT + 1] = {};
	UINT passDraws[DX11PASS_COUNT + 1] = {};
	UINT64 passTris[DX11PASS_COUNT + 1] = {};
	double passNonDrawUs[DX11PASS_COUNT + 1] = {};
	double passCpuUs[DX11PASS_COUNT + 1] = {};
	UINT64 passPx[DX11PASS_COUNT + 1] = {};
	UINT64 framePx = 0, frameVs = 0, screenPx = 0;
	double frameCpuUs = 0.0;
	TCapAggMap byGroup, byShader, byTexture, byNonDraw;
	double drawUs = 0.0, nonDrawUs = 0.0;
	// GPU waiting for the CPU: the GPU delta of an event cannot be "work" when the CPU
	// needed about as long to submit it. Such deltas are idle bubbles (CPU-bound frame).
	double idleUs = 0.0;
	static std::vector<unsigned char> s_idle;
	s_idle.assign(n + 1, 0);
	for (UINT i = 1; i <= n; ++i)
	{
		const double c = s_cost[i];
		if (c >= 30.0 && (double)m_pCapRec[i].cpuUs >= c * 0.7)
		{
			s_idle[i] = 1;
			idleUs += c;
		}
	}
	UINT draws = 0;
	UINT hist[5] = {}; // <2us, 2-10, 10-50, 50-200, >=200
	double histUs[5] = {};

	for (UINT i = 1; i <= n; ++i)
	{
		const SCapRec& r = m_pCapRec[i];
		framePx += r.psInv;
		frameVs += r.vsInv;
		frameCpuUs += r.cpuUs;
		{
			const UINT64 vpa = (UINT64)r.vpW * (UINT64)r.vpH;
			if (vpa > screenPx) screenPx = vpa;
		}
		if (s_idle[i])
		{
			SCapAgg& g = byNonDraw["[GPU IDLE: waited for the CPU to submit - CPU-bound, not GPU work]"];
			g.us += s_cost[i]; ++g.draws; g.cpuUs += r.cpuUs;
			SCapAgg& gg = byGroup["[GPU IDLE: waited for the CPU to submit]"];
			gg.us += s_cost[i]; gg.cpuUs += r.cpuUs;
			nonDrawUs += s_cost[i];
			if (r.kind == CAPK_DRAW)
				++draws;
			continue;
		}
		const double c = s_cost[i];
		const bool isDraw = (r.kind == CAPK_DRAW);
		if (r.passMask == 0)
		{
			passCpuUs[DX11PASS_COUNT] += r.cpuUs;
			passPx[DX11PASS_COUNT] += r.psInv;
			passUs[DX11PASS_COUNT] += c;
			if (isDraw) { ++passDraws[DX11PASS_COUNT]; passTris[DX11PASS_COUNT] += r.tris; }
			else passNonDrawUs[DX11PASS_COUNT] += c;
		}
		for (int p = 0; p < DX11PASS_COUNT; ++p)
		{
			if (!(r.passMask & (1u << (UINT)p)))
				continue;
			passUs[p] += c;
			passCpuUs[p] += r.cpuUs;
			passPx[p] += r.psInv;
			if (isDraw) { ++passDraws[p]; passTris[p] += r.tris; }
			else passNonDrawUs[p] += c;
		}

		const char* pn = (r.pass >= 0 && r.pass < DX11PASS_COUNT) ? PassDisplayName((EDx11Pass)r.pass) : "(no pass)";
		while (*pn == ' ') ++pn;
		char key[256];
		if (isDraw)
		{
			++draws;
			drawUs += c;
			const int hb = (c < 2.0) ? 0 : (c < 10.0) ? 1 : (c < 50.0) ? 2 : (c < 200.0) ? 3 : 4;
			++hist[hb];
			histUs[hb] += c;
			const UINT64 px = r.psInv;
			const double cu = r.cpuUs;

			_snprintf(key, sizeof(key), "%s | %s+%s | %s", pn, r.vs, r.ps, r.t0);
			key[sizeof(key) - 1] = 0;
			SCapAgg& g = byGroup[key];
			g.us += c; ++g.draws; g.tris += r.tris; g.px += px; g.blendDraws += r.blend; g.cpuUs += cu;

			_snprintf(key, sizeof(key), "%s+%s", r.vs, r.ps);
			key[sizeof(key) - 1] = 0;
			SCapAgg& s = byShader[key];
			s.us += c; ++s.draws; s.tris += r.tris; s.px += px; s.blendDraws += r.blend; s.cpuUs += cu;

			_snprintf(key, sizeof(key), "%s (%ux%u)", r.t0, (UINT)r.t0W, (UINT)r.t0H);
			key[sizeof(key) - 1] = 0;
			SCapAgg& t = byTexture[key];
			t.us += c; ++t.draws; t.tris += r.tris; t.px += px; t.blendDraws += r.blend; t.cpuUs += cu;
		}
		else
		{
			nonDrawUs += c;
			if (r.kind == CAPK_PASS_BEGIN)
				_snprintf(key, sizeof(key), "[clear/copy/unhooked work BEFORE begin of %s]", pn);
			else if (r.kind == CAPK_PASS_END)
				_snprintf(key, sizeof(key), "[unhooked draws/dispatch/resolve INSIDE %s after last hooked draw]", pn);
			else
				_snprintf(key, sizeof(key), "[frame tail: work after last pass/draw]");
			key[sizeof(key) - 1] = 0;
			SCapAgg& g = byNonDraw[key];
			g.us += c; ++g.draws; g.px += r.psInv; g.cpuUs += r.cpuUs;
			SCapAgg& gg = byGroup[key];
			gg.us += c; gg.px += r.psInv; gg.cpuUs += r.cpuUs;
		}
	}

	// EMA
	++s_emaCaptures;
	{
		const double a = (s_emaCaptures <= 1) ? 1.0 : 0.30;
		for (int p = 0; p <= DX11PASS_COUNT; ++p)
		{
			s_emaPassUs[p] = s_emaPassUs[p] * (1.0 - a) + passUs[p] * a;
			s_emaPassDraws[p] = s_emaPassDraws[p] * (1.0 - a) + (double)passDraws[p] * a;
		}
		s_emaFrameUs = s_emaFrameUs * (1.0 - a) + frameUs * a;
	}
	CapEmaMerge(s_emaGroup, byGroup, m_capSerial);
	CapEmaMerge(s_emaShader, byShader, m_capSerial);
	CapEmaMerge(s_emaTexture, byTexture, m_capSerial);

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	const char* root = ClientPath_GetClientRoot();
	char absPath[MAX_PATH];
	FILE* fp = NULL;
	if (root && root[0])
	{
		_snprintf(absPath, sizeof(absPath), "%s\\%s", root, DX11_DRAW_COST_LOG);
		absPath[sizeof(absPath) - 1] = 0;
		fp = fopen(absPath, "w");
	}
	if (!fp)
		fp = fopen(DX11_DRAW_COST_LOG, "w");
	if (!fp)
		return;

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);
	fprintf(fp,
		"=== RENDER DRAW COST (per-draw GPU timestamps) %02d:%02d:%02d capture #%u ===\n"
		"Rewritten every capture (DX11_DRAW_CAPTURE_MS=%u in metin2.cfg, 0=off). One frame is captured,\n"
		"each hooked draw gets a GPU timestamp; cost(draw) = ts(draw) - ts(previous event).\n"
		"NOTES: GPUs overlap work, so a cheap draw after an expensive one can absorb part of its cost and a\n"
		"draw that only waits shows ~0. Groups / EMA are reliable, single draws are indicative.\n"
		"Draws issued directly on the context (not via ShaderManager/StateManager) are not stamped: their\n"
		"cost lands in the next event - see NON_DRAW rows ([unhooked ... INSIDE pass]).\n"
		"PSkpix = pixel-shader invocations (thousands, D3D11 pipeline statistics) = pixels really shaded,\n"
		"         measured in a separate stats frame ~0.2 s earlier (per material-group average);\n"
		"us/Mpix = GPU cost per million shaded pixels (high = expensive pixel shader, many = overdraw/fill).\n"
		"CPU_us = CPU time spent on the render thread between the previous stamp and this one (submit cost).\n"
		"blend = draws with alpha blending.\n\n",
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec, m_capSerial, (unsigned)m_capIntervalMs);

	fprintf(fp, "FRAME gpu=%.1f us (%.2f ms) | events=%u hooked draws=%u overflow=%u | drawUs=%.1f nonDrawUs=%.1f\n",
		frameUs, frameUs / 1000.0, n, draws, m_capOverflow, drawUs, nonDrawUs);
	fprintf(fp, "IDLE gpu waiting for CPU ~%.1f us -> GPU busy ~%.1f us (%.2f ms). Rows marked IDLE: cpu_us >= 0.7*gpu_us,\n"
		"     i.e. the GPU finished early and waited for the CPU to submit = CPU-bound, not a GPU cost.\n",
		idleUs, frameUs - idleUs, (frameUs - idleUs) / 1000.0);
	fprintf(fp, "PIXELS shaded=%.2f Mpix vs screen=%.2f Mpix -> overdraw x%.2f | VS invocations=%.2f M | statsOk=%d\n",
		(double)framePx / 1.0e6, (double)screenPx / 1.0e6, screenPx ? (double)framePx / (double)screenPx : 0.0,
		(double)frameVs / 1.0e6, m_capStatsOk ? 1 : 0);
	fprintf(fp, "CPU render-thread time covered by this capture: %.1f us (submit + culling between stamps)\n", frameCpuUs);
	fprintf(fp, "HIST draws <2us:%u (%.0fus) 2-10:%u (%.0fus) 10-50:%u (%.0fus) 50-200:%u (%.0fus) >=200:%u (%.0fus)\n",
		hist[0], histUs[0], hist[1], histUs[1], hist[2], histUs[2], hist[3], histUs[3], hist[4], histUs[4]);
	fprintf(fp, "  -> many draws <2us = submit/CPU-bound (batch them); few draws >=200us = pixel/vertex heavy (shader/fill).\n");

	fprintf(fp, "\n-- BY_PASS (inclusive: nested passes are also inside their parent) --\n");
	fprintf(fp, "  %-24s %9s %6s %6s %10s %9s %9s %9s %9s %9s\n", "PASS", "GPU_us", "%frm", "draws", "tris", "nonDraw", "PSkpix", "CPU_us", "EMA_us", "EMA_drw");
	for (int p = 0; p <= DX11PASS_COUNT; ++p)
	{
		if (passUs[p] <= 0.0 && passDraws[p] == 0 && s_emaPassUs[p] < 0.5)
			continue;
		const char* pn = (p < DX11PASS_COUNT) ? PassDisplayName((EDx11Pass)p) : "(no pass)";
		fprintf(fp, "  %-24s %9.1f %5.1f%% %6u %10llu %9.1f %9.1f %9.1f %9.1f %9.1f\n",
			pn, passUs[p], frameUs > 0.0 ? passUs[p] * 100.0 / frameUs : 0.0, passDraws[p],
			(unsigned long long)passTris[p], passNonDrawUs[p], (double)passPx[p] / 1000.0, passCpuUs[p],
			s_emaPassUs[p], s_emaPassDraws[p]);
	}

	CapPrintEma(fp, "EMA BY_GROUP (pass | VS+PS | texture t0)", s_emaGroup, 60);
	CapPrintEma(fp, "EMA BY_SHADER (VS+PS)", s_emaShader, 30);
	CapPrintEma(fp, "EMA BY_TEXTURE (t0)", s_emaTexture, 40);

	CapPrintAgg(fp, "BY_GROUP (pass | VS+PS | texture t0)", byGroup, frameUs, 60);
	CapPrintAgg(fp, "BY_SHADER (VS+PS)", byShader, frameUs, 30);
	CapPrintAgg(fp, "BY_TEXTURE (t0)", byTexture, frameUs, 40);
	CapPrintAgg(fp, "NON_DRAW (clears, copies, resolves, compute, unhooked draws)", byNonDraw, frameUs, 30);
	CapPrintAgg(fp, "BY_GROUP ranked by CPU_us (render-thread submit cost)", byGroup, frameUs, 40, true);

	// Top single draws
	static std::vector<UINT> s_idx;
	s_idx.clear();
	for (UINT i = 1; i <= n; ++i)
		if (m_pCapRec[i].kind == CAPK_DRAW)
			s_idx.push_back(i);
	std::sort(s_idx.begin(), s_idx.end(), [](UINT a, UINT b) { return s_cost[a] > s_cost[b]; });
	fprintf(fp, "\n-- TOP_DRAWS (this capture) --\n");
	fprintf(fp, "  %5s %8s %8s %-4s %8s %-20s %-4s %8s %9s %2s %3s  %-28s  %s\n",
		"#", "GPU_us", "CPU_us", "", "PSkpix", "PASS", "SRC", "tris", "viewport", "B", "srv", "VS+PS", "t0 (WxH) | t1");
	for (size_t k = 0; k < s_idx.size() && k < 60; ++k)
	{
		const UINT i = s_idx[k];
		const SCapRec& r = m_pCapRec[i];
		const char* pn = (r.pass >= 0 && r.pass < DX11PASS_COUNT) ? PassDisplayName((EDx11Pass)r.pass) : "(no pass)";
		while (*pn == ' ') ++pn;
		char sh[80], vpb[24];
		_snprintf(sh, sizeof(sh), "%s+%s", r.vs, r.ps); sh[sizeof(sh) - 1] = 0;
		_snprintf(vpb, sizeof(vpb), "%ux%u", (UINT)r.vpW, (UINT)r.vpH); vpb[sizeof(vpb) - 1] = 0;
		fprintf(fp, "  %5u %8.1f %8.1f %-4s %8.1f %-20.20s %-4s %8u %9s %2u %3u  %-28s  %s (%ux%u) | %s\n",
			i, s_cost[i], (double)r.cpuUs, s_idle[i] ? "IDLE" : "", (double)r.psInv / 1000.0, pn, r.src ? r.src : "?", r.tris, vpb,
			(UINT)r.blend, (UINT)r.srvCount, sh, r.t0, (UINT)r.t0W, (UINT)r.t0H, r.t1);
	}

	// Timeline condensed: consecutive draws with same pass+shader+t0 collapsed.
	fprintf(fp, "\n-- TIMELINE (submission order, runs of identical pass|shader|t0 collapsed; max 400 rows) --\n");
	{
		int rows = 0;
		UINT i = 1;
		while (i <= n && rows < 400)
		{
			const SCapRec& r = m_pCapRec[i];
			double us = s_cost[i];
			UINT cnt = 1;
			UINT64 tris = r.tris;
			UINT64 px = r.psInv;
			double cpu = r.cpuUs;
			UINT j = i + 1;
			if (r.kind == CAPK_DRAW)
			{
				while (j <= n)
				{
					const SCapRec& q = m_pCapRec[j];
					if (q.kind != CAPK_DRAW || q.pass != r.pass || strcmp(q.ps, r.ps) != 0 ||
						strcmp(q.vs, r.vs) != 0 || strcmp(q.t0, r.t0) != 0)
						break;
					us += s_cost[j];
					tris += q.tris;
					px += q.psInv;
					cpu += q.cpuUs;
					++cnt;
					++j;
				}
				const char* pn = (r.pass >= 0 && r.pass < DX11PASS_COUNT) ? PassDisplayName((EDx11Pass)r.pass) : "(no pass)";
				while (*pn == ' ') ++pn;
				fprintf(fp, "  %5u %8.1f%s cpu=%7.1f px=%8.1fk x%-4u %-20.20s %s+%s | %s | tris=%llu vp=%ux%u B=%u\n",
					i, us, s_idle[i] ? " IDLE" : "     ", cpu, (double)px / 1000.0, cnt, pn, r.vs, r.ps, r.t0,
					(unsigned long long)tris, (UINT)r.vpW, (UINT)r.vpH, (UINT)r.blend);
			}
			else
			{
				const char* pn = (r.pass >= 0 && r.pass < DX11PASS_COUNT) ? PassDisplayName((EDx11Pass)r.pass) : "frame";
				while (*pn == ' ') ++pn;
				fprintf(fp, "  %5u %8.1f%s cpu=%7.1f px=%8.1fk %s %s\n", i, us, s_idle[i] ? " IDLE" : "     ", cpu, (double)px / 1000.0,
					r.kind == CAPK_PASS_BEGIN ? ">> begin" : (r.kind == CAPK_PASS_END ? "<< end  " : "== end  "), pn);
			}
			++rows;
			i = j;
		}
	}

	fflush(fp);
	fclose(fp);
}
