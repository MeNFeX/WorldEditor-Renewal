#include "StdAfx.h"
#include "DebugOverlay.h"

#include "../EterLib/GrpBase.h"
#include "../EterLib/StateManager.h"
#include "../EffectLib/EffectManager.h"
#include "../EffectLib/EffectInstance.h"
#include "PythonApplication.h"
#include "PythonSystem.h"
#include "PythonCharacterManager.h"
#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM
#include "Aet2PerfSystem.h"
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#endif
#include "InstanceBase.h"
#include "PythonTextTail.h"
#include "PythonBackground.h"
#include "../SphereLib/frustum.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/LODController.h"
#include "../EterLib/ResourceManager.h"
#include "../EterLib/DebugFrameStats.h"
#include "../EterBase/GraphicsPerfLog.h"
#include "../EterBase/StepTimer.h"
#include "Locale_inc.h"
#ifdef ENABLE_METIN_INSTANCED_FX
#include "MetinInstancedRenderer.h"
#endif
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#include "PlayerSkinnedInstancedRenderer.h"
#endif
#include "../eterLib/ShaderManager.h"
#include "../eterLib/Dx11PassProfiler.h"
#include "../eterLib/GrpTextInstance.h"
#include "../eterLib/GrpText.h"
#include "../eterLib/VTFInstanceManager.h"
#include "../eterPythonLib/PythonGraphic.h"
#include "../AthVegetation/AthTreePerfTracker.h"
#include "../GameLib/MapEffectPerfTracker.h"
#include <dxgi1_4.h>

#include <intrin.h>
#include <cstdio>
#include <direct.h>
#include <psapi.h>
#include <algorithm>
#pragma comment(lib, "psapi.lib")
#pragma comment(lib, "dxgi.lib")

typedef CGraphicTextInstance* OverlayFontPtr;

// ─── Color palette (thinboard style) ───
static const DWORD COL_BG_MAIN       = 0xF0101018;
static const DWORD COL_BG_HEADER     = 0xF0181828;
static const DWORD COL_BG_SECTION    = 0xF0141420;
static const DWORD COL_BORDER        = 0xFF3A3A50;
static const DWORD COL_BORDER_INNER  = 0xFF2A2A3A;

static const DWORD COL_TITLE         = 0xFFE8C840; // gold
static const DWORD COL_HEADER        = 0xFFD4A020; // dark gold
static const DWORD COL_LABEL         = 0xFFAAAAAA; // light gray
static const DWORD COL_VALUE         = 0xFFFFFFFF; // white
static const DWORD COL_SEPARATOR     = 0xFF3A3A50;

static const DWORD COL_FPS_GOOD      = 0xFF44FF44;
static const DWORD COL_FPS_MEDIUM    = 0xFFFFDD44;
static const DWORD COL_FPS_LOW       = 0xFFFF4444;

static const DWORD COL_BTN_BG        = 0xE0202038; // button background
static const DWORD COL_BTN_ON        = 0xFF44DD44; // green ON
static const DWORD COL_BTN_OFF       = 0xFFDD4444; // red OFF
static const DWORD COL_BTN_BORDER    = 0xFF4A4A60;
static const DWORD COL_YELLOW        = 0xFFFFCC44;
static const DWORD COL_BREAKDOWN_BG  = 0xF0181828;
static const DWORD COL_BREAKDOWN_HDR = 0xFFFFE066;
static const DWORD COL_BREAKDOWN_TXT = 0xFFF0F0F0;
static const DWORD COL_BREAKDOWN_DIM = 0xFFCCCCCC;
static const DWORD COL_BREAKDOWN_GPU = 0xFF88DDFF;
static const DWORD COL_BREAKDOWN_CPU = 0xFFAAFFAA;


CDebugOverlay::CDebugOverlay()
	: m_bVisible(false)
	, m_bShowBreakdown(false)
	, m_bShowGfxPerf(false)
	, m_bInitialized(false)
	, m_bDragging(false)
	, m_iDragOffsetX(0)
	, m_iDragOffsetY(0)
	, m_fPosX(10.0f)
	, m_fPosY(10.0f)
	, m_pFont(nullptr)
	, m_pFontSmall(nullptr)
	, m_dwLastCacheUpdate(0)
	, m_dwLastPipelineLog(0)
	, m_dwVRAMAvailable(0)
	, m_dwVRAMTotal(0)
	, m_dwVRAMUsed(0)
	, m_dwVRAMSharedUsed(0)
	, m_dwVRAMSharedBudget(0)
	, m_dwPrivateMB(0)
	, m_dwDrawCalls(0)
	, m_dwTriangles(0)
	, m_dwUIDrawCalls(0)
	, m_dwFrameCount(0)
	, m_dwLastFPSTime(0)
	, m_dwRealFPS(0)
	, m_fRenderTimeMs(0.0f)
	, m_fOverlayDrawMs(0.0f)
	, m_fAvgFrameTime(0.0f)
	, m_dwFPS1PctLow(0)
	, m_dwWorkingSetMB(0)
	, m_iFrameTimeIdx(0)
	, m_iFrameTimeFilled(0)
	, m_fCpuUsage(0.0f)
	, m_ullLastCpuTime(0)
	, m_ullLastSysTime(0)
	, m_iTexFilterMode(0)
	, m_bVSync(false)
	, m_dwGR2FileCount(0)
	, m_dwGR2ActiveInstances(0)
	, m_dwGR2DeformVerts(0)
	, m_dwTotalResources(0)
	, m_dwMetinCollected(0)
	, m_dwMetinRejected(0)
	, m_dwMetinGroups(0)
	, m_dwMetinVtfDraws(0)
	, m_dwMetinVtfInst(0)
	, m_dwMetinFallback(0)
	, m_dwMetinShadowInst(0)
	, m_dwMetinShadowDraws(0)
	, m_dwMetinShadowReject(0)
	, m_dwMetinShadowSkipCascade(0)
	, m_dwMetinShadowAttempts(0)
	, m_dwMetinShadowPass(0)
	, m_dwAreaVtfGroups(0)
	, m_dwAreaVtfDraws(0)
	, m_dwAreaVtfInst(0)
	, m_dwAreaVtfFallback(0)
	, m_dwAreaVtfDeferred(0)
	, m_dwAreaVtfMaxGroup(0)
	, m_dwAreaDeformCalls(0)
	, m_dwAreaDeformSkipped(0)
	, m_dwAreaFrustumCulled(0)
	, m_fAreaDeformMs(0.0f)
	, m_dwMapFxLoaded(0)
	, m_dwMapFxShown(0)
	, m_dwMapFxHidden(0)
	, m_dwMapFxUpdated(0)
	, m_dwMapFxRendered(0)
	, m_fMapFxUpdateMs(0.0f)
	, m_fMapFxRenderMs(0.0f)
	, m_fMapFxTotalMs(0.0f)
	, m_dwMapFxGpuDraws(0)
	, m_dwMapFxBatchMeshElems(0)
	, m_dwMapFxBatchMeshDraws(0)
	, m_dwMapFxBatchParticles(0)
	, m_dwMapFxBatchPartDraws(0)
	, m_bMapFxBatchActive(false)
	, m_fTreeColorMs(0.0f)
	, m_fTreeShadowMs(0.0f)
	, m_fTreeTotalMs(0.0f)
	, m_fTreeAdvanceMs(0.0f)
	, m_fTreeBranchMs(0.0f)
	, m_fTreeFrondMs(0.0f)
	, m_fTreeLeafMs(0.0f)
	, m_fTreeBillboardMs(0.0f)
	, m_dwTreeTypes(0)
	, m_dwTreeInstTotal(0)
	, m_dwTreeInstVisible(0)
	, m_dwTreeInstCulled(0)
	, m_dwTreeDrawsColor(0)
	, m_dwTreeDrawsShadow(0)
	, m_dwTreeDrawsBranch(0)
	, m_dwTreeDrawsFrond(0)
	, m_dwTreeDrawsLeaf(0)
	, m_dwTreeDrawsBillboard(0)
	, m_dwTreeTrisColor(0)
	, m_dwTreeTrisShadow(0)
	, m_dwCharRenderList(0)
	, m_dwCharRenderIndividual(0)
	, m_dwCharRenderMetinVtfSkip(0)
	, m_dwCharRenderSkinnedInstSkip(0)
	, m_dwCharRenderHybridLeftover(0)
	, m_dwNameActive(0)
	, m_dwNameCulled(0)
	, m_dwNameRendered(0)
	, m_dwNameRenderSkipped(0)
	, m_dwNameCharTails(0)
	, m_dwNameItemTails(0)
	, m_dwNameChatTails(0)
	, m_fPanelWidth(330.0f)
	, m_fPanelHeight(560.0f)
{
	memset(m_szGPUName, 0, sizeof(m_szGPUName));
	memset(m_szCPUName, 0, sizeof(m_szCPUName));
	memset(m_aFrameTimes, 0, sizeof(m_aFrameTimes));
	memset(m_btnRect, 0, sizeof(m_btnRect));
	m_liLastFrameTime.QuadPart = 0;
	m_liFrequency.QuadPart = 0;
}

CDebugOverlay::~CDebugOverlay()
{
	Destroy();
}

void CDebugOverlay::Initialize()
{
	if (m_bInitialized)
		return;

	CGraphicText* pFontRes = NULL;
	static const char* kOverlayFonts[] = {
		"Tahoma:16b.fnt",
		"Tahoma:12.fnt",
		"Tahoma:14.fnt"
	};
	for (int i = 0; i < 3; ++i)
	{
		CResource* pRes = CResourceManager::Instance().GetResourcePointer(kOverlayFonts[i]);
		if (pRes && !pRes->IsEmpty())
		{
			pFontRes = (CGraphicText*)pRes;
			break;
		}
	}
	if (!pFontRes)
		return;

	m_pFont = CGraphicTextInstance::New();
	m_pFont->SetTextPointer(pFontRes);
	m_pFont->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
	m_pFont->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_TOP);

	m_pFontSmall = CGraphicTextInstance::New();
	m_pFontSmall->SetTextPointer(pFontRes);
	m_pFontSmall->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
	m_pFontSmall->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_TOP);

	QueryGPUName();
	QueryCPUName();
	m_dwVRAMTotal = CGraphicBase::GetAvailableTextureMemory() / (1024 * 1024);
	m_dwVRAMAvailable = m_dwVRAMTotal;
	m_dwLastCacheUpdate = GetTickCount();
	m_dwLastFPSTime = GetTickCount();
	m_dwFrameCount = 0;
	QueryPerformanceFrequency(&m_liFrequency);
	QueryPerformanceCounter(&m_liLastFrameTime);
	m_bVSync = false;
	m_iTexFilterMode = 0;
	m_bInitialized = true;
	return;
}

void CDebugOverlay::Destroy()
{
	if (m_pFont)
	{
		CGraphicTextInstance::Delete(m_pFont);
		m_pFont = nullptr;
	}
	if (m_pFontSmall)
	{
		CGraphicTextInstance::Delete(m_pFontSmall);
		m_pFontSmall = nullptr;
	}

	m_bInitialized = false;
}

void CDebugOverlay::Toggle()
{
	if (!m_bInitialized)
		Initialize();
	m_bVisible = !m_bVisible;
	m_bShowBreakdown = m_bVisible;
	CDebugFrameStats::Instance().SetTracking(m_bVisible || m_bShowGfxPerf);
	// GFXPERF capture is always on (PerfBenchLog); toggling the overlay must not reset it.
	GraphicsPerfLog_SetCaptureEnabled(true);
	if (!m_bVisible)
		m_bShowBreakdown = false;
}

void CDebugOverlay::ToggleBreakdown()
{
	if (!m_bVisible)
		return;
	m_bShowBreakdown = !m_bShowBreakdown;
}

void CDebugOverlay::ToggleGfxPerf()
{
	if (!m_bInitialized)
		Initialize();
	m_bShowGfxPerf = !m_bShowGfxPerf;
	CDebugFrameStats::Instance().SetTracking(m_bVisible || m_bShowGfxPerf);
	// GFXPERF capture is always on (PerfBenchLog); toggling the overlay must not reset it.
	GraphicsPerfLog_SetCaptureEnabled(true);
#if defined(ENABLE_RENDER_COST_LOG) && ENABLE_RENDER_COST_LOG
	CDx11PassProfiler::Instance().SetForceEnabled(true);
#else
	CDx11PassProfiler::Instance().SetForceEnabled(m_bShowGfxPerf);
#endif
	if (m_bShowGfxPerf)
		m_dwLastCacheUpdate = 0; // force refresh on open
}

void CDebugOverlay::Render()
{
	if ((!m_bVisible && !m_bShowGfxPerf) || !m_bInitialized)
		return;


	// ── Measure real frame time with QPC ──
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	if (m_liLastFrameTime.QuadPart > 0 && m_liFrequency.QuadPart > 0)
	{
		double delta = (double)(now.QuadPart - m_liLastFrameTime.QuadPart) / (double)m_liFrequency.QuadPart;
		m_fRenderTimeMs = (float)(delta * 1000.0);
	}
	m_liLastFrameTime = now;

	// ── Frame time history for avg / 1% low ──
	if (m_fRenderTimeMs > 0.0f && m_fRenderTimeMs < 1000.0f)
	{
		m_aFrameTimes[m_iFrameTimeIdx] = m_fRenderTimeMs;
		m_iFrameTimeIdx = (m_iFrameTimeIdx + 1) % 128;
		if (m_iFrameTimeFilled < 128)
			++m_iFrameTimeFilled;

		// Exponential moving average (alpha = 0.05)
		m_fAvgFrameTime = m_fAvgFrameTime * 0.95f + m_fRenderTimeMs * 0.05f;
	}

	// ── Real FPS counter ──
	m_dwFrameCount++;
	DWORD dwNow = GetTickCount();
	DWORD dwElapsed = dwNow - m_dwLastFPSTime;
	if (dwElapsed >= 500)
	{
		m_dwRealFPS = (m_dwFrameCount * 1000) / dwElapsed;
		m_dwFrameCount = 0;
		m_dwLastFPSTime = dwNow;

		// Calculate 1% low: sort frame times, take 99th percentile
		float sorted[128];
		memcpy(sorted, m_aFrameTimes, sizeof(sorted));
		std::sort(sorted, sorted + 128, std::greater<float>());
		// Top 1% = longest frame time → lowest FPS
		float worst1pct = sorted[1]; // index 1 ≈ top 1%
		if (worst1pct > 0.01f)
			m_dwFPS1PctLow = (DWORD)(1000.0f / worst1pct);
		else
			m_dwFPS1PctLow = m_dwRealFPS;
	}

	// Update cached info every 500ms
	if (dwNow - m_dwLastCacheUpdate >= 500)
	{
		UpdateCachedInfo();
		m_dwLastCacheUpdate = dwNow;
	}

	// Pipeline debug TXT every 1s while main overlay is open
	if (m_bVisible && dwNow - m_dwLastPipelineLog >= 1000)
	{
		WritePipelineDebugLog();
		m_dwLastPipelineLog = dwNow;
	}

	// Use STATEMANAGER save/restore so the state cache stays in sync (fixes warp/relog black screen).
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.BeginUI();
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
		SHADERMANAGER.CommitChanges();
	}

	if (m_bVisible)
	{
		RenderBackground();
		RenderText();
		if (m_bShowBreakdown)
		{
			RenderGpuUsagePanel();
			RenderBreakdown();
		}
	}
	if (m_bShowGfxPerf)
		RenderGfxPerf();

#ifdef ENABLE_FIX_MOBS_LAG
	CGraphicTextInstance::FlushUiFontBatch();
#endif

	LARGE_INTEGER overlayEnd;
	if (QueryPerformanceCounter(&overlayEnd) && m_liFrequency.QuadPart > 0)
	{
		const double overlayMs = (double)(overlayEnd.QuadPart - now.QuadPart) * 1000.0 / (double)m_liFrequency.QuadPart;
		m_fOverlayDrawMs = (float)overlayMs;
	}
}

bool CDebugOverlay::OnMouseDown(int x, int y)
{
	if (!m_bVisible)
		return false;

	float fx = static_cast<float>(x);
	float fy = static_cast<float>(y);

	// Check button clicks first
	POINT pt = { x, y };
	if (PtInRect(&m_btnRect[BTN_VSYNC], pt))
	{
		ToggleVSync();
		return true;
	}
	if (PtInRect(&m_btnRect[BTN_TEXFILTER], pt))
	{
		CycleTexFilter();
		return true;
	}
	if (PtInRect(&m_btnRect[BTN_SHADOW], pt))
	{
		CycleShadowLevel();
		return true;
	}
	if (PtInRect(&m_btnRect[BTN_BREAKDOWN], pt))
	{
		ToggleBreakdown();
		return true;
	}

	if (fx >= m_fPosX && fx <= m_fPosX + m_fPanelWidth &&
		fy >= m_fPosY && fy <= m_fPosY + m_fPanelHeight)
	{
		m_bDragging = true;
		m_iDragOffsetX = x - static_cast<int>(m_fPosX);
		m_iDragOffsetY = y - static_cast<int>(m_fPosY);
		return true;
	}

	return false;
}

bool CDebugOverlay::OnMouseUp()
{
	if (m_bDragging)
	{
		m_bDragging = false;
		return true;
	}
	return false;
}

bool CDebugOverlay::OnMouseMove(int x, int y)
{
	if (!m_bDragging)
		return false;

	m_fPosX = static_cast<float>(x - m_iDragOffsetX);
	m_fPosY = static_cast<float>(y - m_iDragOffsetY);

	// Clamp to screen bounds
	if (m_fPosX < 0.0f)
		m_fPosX = 0.0f;
	if (m_fPosY < 0.0f)
		m_fPosY = 0.0f;

	return true;
}

// ─── Drawing helpers ───

void CDebugOverlay::DrawQuad(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderBar2d(x1, y1, x2, y2);
}

void CDebugOverlay::DrawBorder(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderLine2d(x1, y1, x2, y1);
	CPythonGraphic::Instance().RenderLine2d(x2, y1, x2, y2);
	CPythonGraphic::Instance().RenderLine2d(x2, y2, x1, y2);
	CPythonGraphic::Instance().RenderLine2d(x1, y2, x1, y1);
}

void CDebugOverlay::RenderBackground()
{
	float x1 = m_fPosX;
	float y1 = m_fPosY;
	float x2 = m_fPosX + m_fPanelWidth;
	float y2 = m_fPosY + m_fPanelHeight;

	// Main panel background
	DrawQuad(x1, y1, x2, y2, COL_BG_MAIN);

	// Header bar (top 22px)
	DrawQuad(x1, y1, x2, y1 + 22.0f, COL_BG_HEADER);

	// Outer border
	DrawBorder(x1, y1, x2, y2, COL_BORDER);

	// Inner border (1px inset)
	DrawBorder(x1 + 1.0f, y1 + 1.0f, x2 - 1.0f, y2 - 1.0f, COL_BORDER_INNER);

	CPythonGraphic::Instance().SetDiffuseColor(COL_BORDER);
	CPythonGraphic::Instance().RenderLine2d(x1 + 2.0f, y1 + 22.0f, x2 - 2.0f, y1 + 22.0f);
}

void CDebugOverlay::RenderFrameGraph(float gx, float gy, float gw, float gh)
{
	if (m_iFrameTimeFilled < 2)
		return;

	// Background
	DrawQuad(gx, gy, gx + gw, gy + gh, 0xC0000000);
	DrawBorder(gx, gy, gx + gw, gy + gh, COL_BORDER_INNER);

	// Find max frame time for scaling (clamp to at least 16ms)
	float fMax = 16.0f;
	int count = (m_iFrameTimeFilled < 128) ? m_iFrameTimeFilled : 128;
	for (int i = 0; i < count; ++i)
	{
		if (m_aFrameTimes[i] > fMax)
			fMax = m_aFrameTimes[i];
	}

	// Draw 33ms (30fps) and 16ms (60fps) reference lines
	float line60 = gy + gh - (16.67f / fMax) * gh;
	float line30 = gy + gh - (33.33f / fMax) * gh;

	if (line60 > gy && line60 < gy + gh)
	{
		CPythonGraphic::Instance().SetDiffuseColor(0x4044FF44);
		CPythonGraphic::Instance().RenderLine2d(gx, line60, gx + gw, line60);
	}
	if (line30 > gy && line30 < gy + gh)
	{
		CPythonGraphic::Instance().SetDiffuseColor(0x40FFDD44);
		CPythonGraphic::Instance().RenderLine2d(gx, line30, gx + gw, line30);
	}

	// Draw bars from newest (right) to oldest (left)
	float barW = gw / 128.0f;
	for (int i = 0; i < count; ++i)
	{
		int idx = ((m_iFrameTimeIdx - 1 - i) + 128) % 128;
		float ft = m_aFrameTimes[idx];
		float h = (ft / fMax) * gh;
		if (h > gh) h = gh;
		if (h < 1.0f) h = 1.0f;

		float bx = gx + gw - (float)(i + 1) * barW;
		float by = gy + gh - h;

		DWORD barColor = COL_FPS_GOOD;
		if (ft > 33.3f)
			barColor = COL_FPS_LOW;
		else if (ft > 16.7f)
			barColor = COL_FPS_MEDIUM;

		barColor = (barColor & 0x00FFFFFF) | 0xB0000000;

		DrawQuad(bx, by, bx + barW - 0.5f, gy + gh, barColor);
	}
}

void CDebugOverlay::RenderText()
{
	if (!m_pFont || !m_pFontSmall)
		return;


	char szLine[512];
	const int PAD = 10;
	int iX = static_cast<int>(m_fPosX) + PAD;
	int iY = static_cast<int>(m_fPosY) + 4;
	int iLineHeight = 16;
	int iSmallHeight = 14;
	int iPanelRight = iX + static_cast<int>(m_fPanelWidth) - PAD * 2;

	auto DrawLine = [&](OverlayFontPtr pFont, const char* text, DWORD color, int height)
	{
		if (pFont)
		{
			pFont->SetValue(text);
			pFont->SetPosition((float)iX, (float)iY);
			pFont->SetColor(color);
			pFont->Update();
			pFont->Render();
		}
		iY += height;
	};

	// Draw text right-aligned on the same line (doesn't advance iY)
	auto DrawRight = [&](OverlayFontPtr pFont, const char* text, DWORD color, int yOfs)
	{
		if (pFont)
		{
			pFont->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_RIGHT);
			pFont->SetValue(text);
			pFont->SetPosition((float)iPanelRight, (float)yOfs);
			pFont->SetColor(color);
			pFont->Update();
			pFont->Render();
			pFont->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
		}
	};

	auto DrawSeparator = [&]()
	{
		iY += 3;
		float sx = m_fPosX + 4.0f;
		float ex = m_fPosX + m_fPanelWidth - 4.0f;
		float sy = static_cast<float>(iY);
		CPythonGraphic::Instance().SetDiffuseColor(COL_SEPARATOR);
		CPythonGraphic::Instance().RenderLine2d(sx, sy, ex, sy);
		iY += 4;
	};

	// Draw a clickable button [text] and store its rect
	auto DrawButton = [&](int btnIdx, const char* label, const char* value, DWORD valColor)
	{
		// Draw label
		sprintf_s(szLine, sizeof(szLine), "%s", label);
		m_pFontSmall->SetValue(szLine);
		m_pFontSmall->SetPosition((float)iX, (float)iY);
		m_pFontSmall->SetColor(COL_LABEL);
		m_pFontSmall->Update();
		m_pFontSmall->Render();

		// Draw clickable value with button background
		float bx1 = m_fPosX + 120.0f;
		float by1 = static_cast<float>(iY) - 1.0f;
		float bx2 = m_fPosX + m_fPanelWidth - 6.0f;
		float by2 = by1 + static_cast<float>(iSmallHeight) + 1.0f;

		DrawQuad(bx1, by1, bx2, by2, COL_BTN_BG);
		DrawBorder(bx1, by1, bx2, by2, COL_BTN_BORDER);

		m_pFontSmall->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
		m_pFontSmall->SetValue(value);
		m_pFontSmall->SetPosition((bx1 + bx2) * 0.5f, (float)iY);
		m_pFontSmall->SetColor(valColor);
		m_pFontSmall->Update();
		m_pFontSmall->Render();
		m_pFontSmall->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);

		// Store hit rect
		SetRect(&m_btnRect[btnIdx], (int)bx1, (int)by1, (int)bx2, (int)by2);

		iY += iSmallHeight + 2;
	};

	// ────────── Title ──────────
	DrawLine(m_pFont, "  DEBUG OVERLAY", COL_TITLE, 18);
	iY += 2;

	// ────────── Performance ──────────
	DrawSeparator();

	// Target band 100 FPS — green only when we clear it; bar scales to 100.
	DWORD fpsColor = COL_FPS_GOOD;
	if (m_dwRealFPS < 60)
		fpsColor = COL_FPS_LOW;
	else if (m_dwRealFPS < 100)
		fpsColor = COL_FPS_MEDIUM;

	sprintf_s(szLine, sizeof(szLine), "FPS: %u / 100", m_dwRealFPS);
	int fpsY = iY;
	DrawLine(m_pFont, szLine, fpsColor, iLineHeight);

	// FPS bar — full at 100 (goal); still grows past 100 up to 200 for headroom.
	{
		float barX = m_fPosX + 110.0f;
		float barY = static_cast<float>(fpsY) + 2.0f;
		float barMaxW = m_fPanelWidth - 120.0f;
		float barH = 10.0f;
		float pct = (float)m_dwRealFPS / 100.0f;
		if (pct > 2.0f) pct = 2.0f;
		const float fillW = barMaxW * (pct > 1.0f ? 1.0f : pct);

		DrawQuad(barX, barY, barX + barMaxW, barY + barH, 0x40000000);
		DrawQuad(barX, barY, barX + fillW, barY + barH, (fpsColor & 0x00FFFFFF) | 0x80000000);
		if (pct > 1.0f)
		{
			const float over = barMaxW * (pct - 1.0f);
			DrawQuad(barX, barY, barX + (over > barMaxW ? barMaxW : over), barY + barH,
				(COL_FPS_GOOD & 0x00FFFFFF) | 0xA0000000);
		}
	}

	sprintf_s(szLine, sizeof(szLine), "Frame: %.1f ms  |  Avg: %.1f ms", m_fRenderTimeMs, m_fAvgFrameTime);
	DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);

	sprintf_s(szLine, sizeof(szLine), "1%% Low: %u FPS", m_dwFPS1PctLow);
	DrawLine(m_pFontSmall, szLine, COL_YELLOW, iSmallHeight);

	// Frame time graph
	{
		float graphX = m_fPosX + 6.0f;
		float graphY = static_cast<float>(iY) + 2.0f;
		float graphW = m_fPanelWidth - 12.0f;
		float graphH = 40.0f;
		RenderFrameGraph(graphX, graphY, graphW, graphH);
		iY += 44;
	}

	// CPU usage
	sprintf_s(szLine, sizeof(szLine), "CPU Usage: %.1f%%", m_fCpuUsage);
	DrawLine(m_pFontSmall, szLine, m_fCpuUsage > 80.0f ? COL_FPS_LOW : (m_fCpuUsage > 50.0f ? COL_FPS_MEDIUM : COL_VALUE), iSmallHeight);

	// ────────── Settings (interactive) ──────────
	DrawSeparator();

	// VSync toggle button
	DrawButton(BTN_VSYNC, "VSync:", m_bVSync ? "  ON " : " OFF ", m_bVSync ? COL_BTN_ON : COL_BTN_OFF);

	// Texture Filter toggle button
	{
		const char* filterName = "Default";
		switch (m_iTexFilterMode)
		{
		case 1: filterName = " Point "; break;
		case 2: filterName = "Bilinear"; break;
		case 3: filterName = " Aniso "; break;
		}
		DrawButton(BTN_TEXFILTER, "Tex Filter:", filterName,
			m_iTexFilterMode == 0 ? COL_LABEL : COL_YELLOW);
	}

	// Anti-Aliasing (read-only)
	{
		sprintf_s(szLine, sizeof(szLine), "Anti-Aliasing: DX11");
		DrawLine(m_pFontSmall, szLine, COL_LABEL, iSmallHeight);
	}

	// Shadows (interactive button) — this is SHADOW_LEVEL only, NOT Low/Ultra graphics preset
	{
		int s = CPythonSystem::Instance().GetShadowLevel();
		const char* n = "  OFF  ";
		DWORD col = COL_BTN_OFF;
		if (s == 1) { n = "  Low  "; col = COL_YELLOW; }
		else if (s == 2) { n = "Medium"; col = COL_YELLOW; }
		else if (s == 3) { n = " High "; col = COL_BTN_ON; }
		else if (s == 4) { n = " Ultra "; col = COL_BTN_ON; }
		else if (s >= 5) { n = "  Max  "; col = COL_BTN_ON; }
		DrawButton(BTN_SHADOW, "Shadows:", n, col);
	}

	// Graphics preset (Low cookie vs Ultra CSM) — critical for shadow opt testing
	{
		const BYTE preset = CPythonSystem::Instance().GetRenderPreset();
		const char* pn = "Custom";
		if (preset == 1) pn = "LOW";
		else if (preset == 2) pn = "HIGH";
		sprintf_s(szLine, sizeof(szLine), "GFX Preset: %s  shType=%d treeSh=%d",
			pn, Frustum::Instance().shadowType, Frustum::Instance().treeShadow);
		DrawLine(m_pFontSmall, szLine, (preset == 1) ? COL_YELLOW : COL_BTN_ON, iSmallHeight);
	}

	DrawButton(BTN_BREAKDOWN, "Panels:", m_bShowBreakdown ? "  ON " : " OFF ", m_bShowBreakdown ? COL_BTN_ON : COL_BTN_OFF);

	// ────────── Draw Calls / Counts ──────────
	DrawSeparator();

	const DWORD dwTrackedDrawCalls = CDebugFrameStats::Instance().GetTotalDrawCalls();
	const DWORD dwDisplayDrawCalls = dwTrackedDrawCalls > 0 ? dwTrackedDrawCalls : m_dwDrawCalls;
	sprintf_s(szLine, sizeof(szLine), "Draw Calls: %u", dwDisplayDrawCalls);
	DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);

	// Triangles
	{
		const DWORD dwDisplayTriangles = CDebugFrameStats::Instance().GetTotalTriangles() > 0
			? CDebugFrameStats::Instance().GetTotalTriangles()
			: m_dwTriangles;
		float triK = dwDisplayTriangles / 1000.0f;
		if (triK >= 1000.0f)
			sprintf_s(szLine, sizeof(szLine), "Triangles: %.1fM", triK / 1000.0f);
		else
			sprintf_s(szLine, sizeof(szLine), "Triangles: %.1fK", triK);
		DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);
	}

	{
		DWORD c = 0;
#ifdef ENABLE_CHAR_COUNT
		c = CPythonCharacterManager::Instance().GetAliveCharacterCount();
#endif
		int e = CEffectInstance::GetRenderingEffectCount();
		sprintf_s(szLine, sizeof(szLine), "Characters: %u (dead %u)    Effects: %d",
			c, CPythonCharacterManager::Instance().GetDeadInstanceCount(), e);
		DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);
	}

	{
		const DWORD uiDrawCalls = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_UI);
		sprintf_s(szLine, sizeof(szLine), "HUD draws: %u (taskbar/minimap/chat)",
			uiDrawCalls > 0 ? uiDrawCalls : m_dwUIDrawCalls);
		DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);
	}

	DrawSeparator();
	sprintf_s(szLine, sizeof(szLine), "Metin: %u collected, %u draws",
		m_dwMetinCollected, m_dwMetinVtfDraws);
	DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);

	sprintf_s(szLine, sizeof(szLine), "Objects: %u waiting, %u draws",
		m_dwAreaVtfDeferred, m_dwAreaVtfDraws);
	DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);

	sprintf_s(szLine, sizeof(szLine), "Trees: %u visible, %u draws, %.1f ms",
		m_dwTreeInstVisible, m_dwTreeDrawsColor + m_dwTreeDrawsShadow, m_fTreeTotalMs);
	DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	{
		CMobSkinnedInstancedRenderer& mob = CMobSkinnedInstancedRenderer::Instance();
		CPlayerSkinnedInstancedRenderer& player = CPlayerSkinnedInstancedRenderer::Instance();
		sprintf_s(szLine, sizeof(szLine), "Skin mob: %u inst, %u draws, %u bones",
			mob.GetLastInstanceCount(), mob.GetLastDrawCount(),
			mob.GetLastBoneUploadCount());
		DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);
		sprintf_s(szLine, sizeof(szLine), "Skin PC: %u inst, %u draws, %u bones",
			player.GetLastInstanceCount(), player.GetLastDrawCount(),
			player.GetLastBoneUploadCount());
		DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);
	}
#endif

	sprintf_s(szLine, sizeof(szLine), "Chars: %u on list, %u drawn alone",
		m_dwCharRenderList, m_dwCharRenderIndividual);
	DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);
	{
		CPythonCharacterManager& chars = CPythonCharacterManager::Instance();
		sprintf_s(szLine, sizeof(szLine), "Alone: pc=%u pet=%u mount=%u other=%u",
			chars.GetLastAlonePcCount(), chars.GetLastAlonePetCount(),
			chars.GetLastAloneMountCount(), chars.GetLastAloneOtherCount());
		DrawLine(m_pFontSmall, szLine,
			(m_dwCharRenderIndividual >= 150) ? COL_FPS_MEDIUM : COL_BREAKDOWN_DIM, iSmallHeight);
	}
#ifdef ENABLE_MESH_DEFORM_CS
	{
		// Skin PC/Mob lines above = VS_INST batch (real char batch). CS line = leftovers
		// only (sash/hair/weapon). Body SkipCS never enters this queue.
		const CShaderManager::MeshDeformCSStats& ds = SHADERMANAGER.GetMeshDeformCSStats();
		sprintf_s(szLine, sizeof(szLine), "CS deform: enq=%u batch=%u single=%u verts=%u",
			ds.batchEnqueued, ds.batchDispatches, ds.singleDispatches,
			ds.batchVerts + ds.singleVerts);
		DrawLine(m_pFontSmall, szLine,
			(ds.batchDispatches == 0 && ds.batchEnqueued >= 32 && ds.singleDispatches >= 100)
				? COL_FPS_LOW : COL_BREAKDOWN_DIM,
			iSmallHeight);
	}
#endif

	sprintf_s(szLine, sizeof(szLine), "RAM %u MB, VRAM %u MB",
		m_dwWorkingSetMB, m_dwVRAMUsed);
	DrawLine(m_pFontSmall, szLine, COL_VALUE, iSmallHeight);

	// ── Update panel height to fit ──
	m_fPanelHeight = static_cast<float>(iY - static_cast<int>(m_fPosY) + 8);
}

static void FormatCpuMs(float ms, char* buf, size_t bufSize)
{
	if (ms > 999.9f)
		sprintf_s(buf, bufSize, "  >1s  ");
	else
		sprintf_s(buf, bufSize, "%5.1fms", ms);
}

void CDebugOverlay::RenderGpuUsagePanel()
{
	if (!m_pFont || !m_pFontSmall)
		return;

	const float panelW = 270.0f;
	float panelX = m_fPosX + m_fPanelWidth + 6.0f;
	float panelY = m_fPosY;

	int screenWInt = CPythonApplication::Instance().GetWidth();
	if (screenWInt <= 0)
		screenWInt = 1920;
	const float screenW = static_cast<float>(screenWInt);
	if (panelX + panelW > screenW - 4.0f)
		panelX = m_fPosX - panelW - 6.0f;
	if (panelX < 4.0f)
		panelX = 4.0f;

	char szLine[512];
	const int PAD = 10;
	const int iSmallHeight = 15;
	const int iTitleHeight = 18;
	const float panelH = static_cast<float>(iTitleHeight * 2 + iSmallHeight * 15 + 30);

	DrawQuad(panelX, panelY, panelX + panelW, panelY + panelH, COL_BREAKDOWN_BG);
	DrawBorder(panelX, panelY, panelX + panelW, panelY + panelH, COL_BORDER);
	DrawQuad(panelX + 1.0f, panelY + 1.0f, panelX + panelW - 1.0f, panelY + 24.0f, COL_BG_HEADER);

	int iX = static_cast<int>(panelX) + PAD;
	int iY = static_cast<int>(panelY) + 4;
	const int iPanelRight = iX + static_cast<int>(panelW) - PAD * 2;

	auto DrawLine = [&](OverlayFontPtr pFont, const char* text, DWORD color, int height)
	{
		if (pFont)
		{
			pFont->SetValue(text);
			pFont->SetPosition((float)iX, (float)iY);
			pFont->SetColor(color);
			pFont->Update();
			pFont->Render();
		}
		iY += height;
	};

	auto FormatTriCount = [](DWORD tris, char* out, size_t outSize)
	{
		if (tris >= 1000000)
			sprintf_s(out, outSize, "%.1fM", static_cast<float>(tris) / 1000000.0f);
		else if (tris >= 1000)
			sprintf_s(out, outSize, "%.1fK", static_cast<float>(tris) / 1000.0f);
		else
			sprintf_s(out, outSize, "%u", tris);
	};

	DWORD totalDraws = CDebugFrameStats::Instance().GetTotalDrawCalls();
	DWORD totalTris = CDebugFrameStats::Instance().GetTotalTriangles();
	const float presentMs = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_PRESENT);
	const DWORD usedVRAM = (m_dwVRAMTotal > m_dwVRAMAvailable) ? (m_dwVRAMTotal - m_dwVRAMAvailable) : 0;
	const float vramPct = (m_dwVRAMTotal > 0) ? (100.0f * (float)usedVRAM / (float)m_dwVRAMTotal) : 0.0f;

	auto MinFloat = [](float a, float b) { return a < b ? a : b; };
	// Heuristic only — NOT DXGI/GPU-Z utilization. Dominated by triangle count.
	float pressure = 0.0f;
	pressure += MinFloat(45.0f, presentMs * 4.0f);
	pressure += MinFloat(30.0f, (float)totalDraws / 12.0f);
	pressure += MinFloat(35.0f, (float)totalTris / 60000.0f);
	pressure += MinFloat(20.0f, vramPct * 0.2f);
	if (pressure > 100.0f)
		pressure = 100.0f;

	DWORD pressureColor = COL_BTN_ON;
	const char* pressureName = "LOW";
	if (pressure >= 75.0f)
	{
		pressureColor = COL_FPS_LOW;
		pressureName = "HIGH";
	}
	else if (pressure >= 45.0f)
	{
		pressureColor = COL_FPS_MEDIUM;
		pressureName = "MED";
	}

	char szTris[32];
	DrawLine(m_pFont, "GPU USAGE  (proxy — not real GPU%)", COL_BREAKDOWN_HDR, iTitleHeight);
	iY += 2;

	sprintf_s(szLine, sizeof(szLine), "Tris-pressure: %s  %.0f%%  (draws+tris heuristic)", pressureName, pressure);
	DrawLine(m_pFontSmall, szLine, pressureColor, iSmallHeight);

	sprintf_s(szLine, sizeof(szLine), "Frame %.1fms  Present %.1fms  (wait=0 => FPS cap NOT limiting)", m_fRenderTimeMs, presentMs);
	DrawLine(m_pFontSmall, szLine, presentMs >= 4.0f ? COL_FPS_MEDIUM : COL_BREAKDOWN_TXT, iSmallHeight);
	DrawLine(m_pFontSmall, "Present floor: DWM/GPU (OK)", COL_BREAKDOWN_TXT, iSmallHeight);

	sprintf_s(szLine, sizeof(szLine), "VRAM used: %u / %u MB  %.0f%%  (NOT full 16GB)", usedVRAM, m_dwVRAMTotal, vramPct);
	DrawLine(m_pFontSmall, szLine, vramPct >= 85.0f ? COL_FPS_LOW : (vramPct >= 70.0f ? COL_FPS_MEDIUM : COL_BREAKDOWN_TXT), iSmallHeight);

	FormatTriCount(totalTris, szTris, sizeof(szTris));
	sprintf_s(szLine, sizeof(szLine), "Draws %u  Tris %s%s", totalDraws, szTris,
		totalTris >= 2500000 ? "  << FPS killer (LOD locked high)" : "");
	DrawLine(m_pFontSmall, szLine, (totalDraws >= 700 || totalTris >= 2500000) ? COL_FPS_LOW : COL_BREAKDOWN_TXT, iSmallHeight);

	iY += 4;
	DrawLine(m_pFont, "Draw pressure:", COL_BREAKDOWN_HDR, iTitleHeight);

	const struct
	{
		const char* label;
		EOverlayDrawCategory category;
	} rows[] = {
		{ "Terrain", OVERLAY_DRAW_TERRAIN },
		{ "Trees", OVERLAY_DRAW_SPEEDTREE },
		{ "Map Obj", OVERLAY_DRAW_OTHER },
		{ "Chars", OVERLAY_DRAW_CHARS_PC },
		{ "Mobs", OVERLAY_DRAW_CHARS_MOB },
		{ "Shadows", OVERLAY_DRAW_SHADOWS },
		{ "Effects", OVERLAY_DRAW_EFFECTS },
		{ "HUD", OVERLAY_DRAW_UI },
	};

	for (int i = 0; i < 8; ++i)
	{
		DWORD draws = CDebugFrameStats::Instance().GetDrawCalls(rows[i].category);
		DWORD tris = CDebugFrameStats::Instance().GetTriangles(rows[i].category);
		if (rows[i].category == OVERLAY_DRAW_CHARS_PC)
		{
			draws += CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_NPC);
			tris += CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_NPC);
		}
		else if (rows[i].category == OVERLAY_DRAW_UI)
		{
			draws += CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_TEXT);
			tris += CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_TEXT);
		}

		FormatTriCount(tris, szTris, sizeof(szTris));
		sprintf_s(szLine, sizeof(szLine), "  %-8s %4u  %7s", rows[i].label, draws, szTris);
		DWORD col = COL_BREAKDOWN_TXT;
		if (draws >= 300 || tris >= 1000000)
			col = COL_FPS_LOW;
		else if (draws >= 120 || tris >= 350000)
			col = COL_FPS_MEDIUM;
		DrawLine(m_pFontSmall, szLine, col, iSmallHeight);
	}

	iY += 4;
	FormatTriCount(m_dwTreeTrisColor + m_dwTreeTrisShadow, szTris, sizeof(szTris));
	sprintf_s(szLine, sizeof(szLine), "Tree tris C/S: %s", szTris);
	DrawLine(m_pFontSmall, szLine, (m_dwTreeTrisColor + m_dwTreeTrisShadow) >= 800000 ? COL_FPS_MEDIUM : COL_BREAKDOWN_DIM, iSmallHeight);
}

void CDebugOverlay::RenderBreakdown()
{
	if (!m_pFont || !m_pFontSmall)
		return;

	const int PAD = 10;
	const int iSmallHeight = 16;
	const int iTitleHeight = 18;
	const float panelW = 340.0f;
	const float gpuPanelW = 270.0f;
	const float sideX = m_fPosX + m_fPanelWidth + 6.0f;
	float panelX = sideX + gpuPanelW + 6.0f;
	float panelY = m_fPosY;

	int screenW = CPythonApplication::Instance().GetWidth();
	int screenH = CPythonApplication::Instance().GetHeight();
	if (screenW <= 0)
		screenW = 1920;
	if (screenH <= 0)
		screenH = 1080;

	const int lineCount = 22;
	const float panelH = 28.0f + 4.0f * iTitleHeight + static_cast<float>(lineCount * iSmallHeight);
	if (panelX + panelW > static_cast<float>(screenW) - 8.0f)
		panelX = sideX;
	if (panelX + panelW > static_cast<float>(screenW) - 8.0f)
		panelX = 8.0f;
	if (panelY + panelH > static_cast<float>(screenH) - 8.0f)
		panelY = static_cast<float>(screenH) - panelH - 8.0f;
	if (panelY < 4.0f)
		panelY = 4.0f;

	DrawQuad(panelX, panelY, panelX + panelW, panelY + panelH, COL_BREAKDOWN_BG);
	DrawBorder(panelX, panelY, panelX + panelW, panelY + panelH, COL_BORDER);
	DrawQuad(panelX + 1.0f, panelY + 1.0f, panelX + panelW - 1.0f, panelY + 22.0f, COL_BG_HEADER);

	int iX = static_cast<int>(panelX) + PAD;
	int iY = static_cast<int>(panelY) + 4;
	char szLine[256];

	auto DrawLine = [&](OverlayFontPtr pFont, const char* text, DWORD color, int height)
	{
		if (!pFont)
			return;
		pFont->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
		pFont->SetValue(text);
		pFont->SetPosition(static_cast<float>(iX), static_cast<float>(iY));
		pFont->SetColor(color);
		pFont->Update();
		pFont->Render();
		iY += height;
	};

	auto MsColor = [](float ms) -> DWORD
	{
		if (ms >= 4.0f)
			return COL_FPS_LOW;
		if (ms >= 2.0f)
			return COL_FPS_MEDIUM;
		return COL_BREAKDOWN_TXT;
	};

	CDebugFrameStats& stats = CDebugFrameStats::Instance();
	const float windowMs = stats.GetUiPassMs();
	const float sceneMs = stats.GetUiSceneMs();
	const float nameMs = stats.GetCpuMs(OVERLAY_CPU_TEXT);
	float hudMs = windowMs - sceneMs - nameMs;
	if (hudMs < 0.0f)
		hudMs = 0.0f;

	DrawLine(m_pFont, "TIME", COL_BREAKDOWN_HDR, iTitleHeight);
	// Window pass is INCLUSIVE of 3D scene + nameplates (UI tree wraps RenderGame).
	sprintf_s(szLine, sizeof(szLine), "UI+Scene incl %.1f ms  (excl HUD %.1f)", windowMs, hudMs);
	DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_DIM, iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "3D scene      %.1f ms", sceneMs);
	DrawLine(m_pFontSmall, szLine, MsColor(sceneMs), iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "Nameplates    %.1f ms", nameMs);
	DrawLine(m_pFontSmall, szLine, MsColor(nameMs), iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "HUD widgets   %.1f ms", hudMs);
	DrawLine(m_pFontSmall, szLine, MsColor(hudMs), iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "Effects       %.1f ms", stats.GetCpuMs(OVERLAY_CPU_EFFECTS));
	DrawLine(m_pFontSmall, szLine, MsColor(stats.GetCpuMs(OVERLAY_CPU_EFFECTS)), iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "World         %.1f ms", stats.GetCpuMs(OVERLAY_CPU_BG));
	DrawLine(m_pFontSmall, szLine, MsColor(stats.GetCpuMs(OVERLAY_CPU_BG)), iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "Deform        %.1f ms", stats.GetCpuMs(OVERLAY_CPU_DEFORM));
	DrawLine(m_pFontSmall, szLine, MsColor(stats.GetCpuMs(OVERLAY_CPU_DEFORM)), iSmallHeight);

	const float msgMs = stats.GetHoleMs(HOLE_MSG);
	const float updMs = stats.GetHoleMs(HOLE_UPDATE);
	const float netMs = stats.GetHoleMs(HOLE_NET);
	const float mouseMs = stats.GetHoleMs(HOLE_MOUSE);
	const float uiUpdMs = stats.GetHoleMs(HOLE_UI);
	const float charsMs = stats.GetHoleMs(HOLE_CHARS);
	const float devMs = stats.GetHoleMs(HOLE_DEV);
	const float cullMs = stats.GetHoleMs(HOLE_CULL);
	const float beginMs = stats.GetHoleMs(HOLE_BEGIN);
	const float presentMs = stats.GetHoleMs(HOLE_PRESENT);
	const float waitMs = stats.GetHoleMs(HOLE_WAIT);
	char szCap[16];
	{
		DX::StepTimer& rkStep = DX::StepTimer::instance();
		if (!rkStep.IsFrameLimitEnabled() || rkStep.GetTargetFPS() == 0)
			sprintf_s(szCap, sizeof(szCap), "off");
		else
			sprintf_s(szCap, sizeof(szCap), "%u", rkStep.GetTargetFPS());
	}

	float accounted = msgMs + updMs + devMs + cullMs + beginMs + windowMs + presentMs + waitMs + m_fOverlayDrawMs;
	float gapMs = m_fRenderTimeMs - accounted;
	if (gapMs < 0.0f)
		gapMs = 0.0f;

	const char* szAfk = "off";
#ifdef ENABLE_AFK_SYSTEM
	{
		CInstanceBase* pMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (pMain && pMain->IsAfk())
			szAfk = "ON";
	}
#endif
	const float line1 = updMs > gapMs ? updMs : gapMs;
	const float line2 = uiUpdMs > charsMs ? uiUpdMs : charsMs;
	const float line3 = presentMs > waitMs ? presentMs : (waitMs > m_fOverlayDrawMs ? waitMs : m_fOverlayDrawMs);
	const float line4 = netMs > mouseMs ? netMs : (mouseMs > cullMs ? mouseMs : (cullMs > beginMs ? cullMs : beginMs));

	DrawLine(m_pFont, "OUTSIDE WINDOW", COL_BREAKDOWN_HDR, iTitleHeight);
	sprintf_s(szLine, sizeof(szLine), "AFK %s    upd %.1f   gap %.1f", szAfk, updMs, gapMs);
	DrawLine(m_pFontSmall, szLine, (szAfk[0] == 'O') ? COL_FPS_MEDIUM : MsColor(line1), iSmallHeight);
	// HOLE_UI = OnUIUpdate (game.OnUpdate→UpdateGame + visible HUD OnUpdate). Not inventory.
	sprintf_s(szLine, sizeof(szLine), "updUI %.1f (game+HUD)  chr %.1f  msg %u %.1f",
		uiUpdMs, charsMs, stats.GetMsgCount(), msgMs);
	DrawLine(m_pFontSmall, szLine, MsColor(line2 > msgMs ? line2 : msgMs), iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "pres %.1f  wait %.1f %s  ovl %.1f", presentMs, waitMs, szCap, m_fOverlayDrawMs);
	DrawLine(m_pFontSmall, szLine, MsColor(line3), iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "net %.1f mouse %.1f cull %.1f begin %.1f", netMs, mouseMs, cullMs, beginMs);
	DrawLine(m_pFontSmall, szLine, MsColor(line4 > devMs ? line4 : devMs), iSmallHeight);

	DrawLine(m_pFont, "HUD", COL_BREAKDOWN_HDR, iTitleHeight);
	sprintf_s(szLine, sizeof(szLine), "Images   %u draws, %u quads",
		stats.GetUiImageDraws(), stats.GetUiImageQuads());
	DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_TXT, iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "Text     %u lines, %u draws, %u glyphs",
		stats.GetUiTextLines(), stats.GetUiFontDraws(), stats.GetUiFontGlyphs());
	DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_TXT, iSmallHeight);

	DrawLine(m_pFont, "DRAWS", COL_BREAKDOWN_HDR, iTitleHeight);
	const EOverlayDrawCategory cats[] = {
		OVERLAY_DRAW_TERRAIN,
		OVERLAY_DRAW_SPEEDTREE,
		OVERLAY_DRAW_OTHER,
		OVERLAY_DRAW_CHARS_PC,
		OVERLAY_DRAW_CHARS_NPC,
		OVERLAY_DRAW_EFFECTS,
		OVERLAY_DRAW_UI,
		OVERLAY_DRAW_SHADOWS,
	};
	for (EOverlayDrawCategory cat : cats)
	{
		const DWORD draws = stats.GetDrawCalls(cat);
		const DWORD tris = stats.GetTriangles(cat);
		char szTri[32];
		if (tris >= 1000000)
			sprintf_s(szTri, sizeof(szTri), "%.1fM", static_cast<float>(tris) / 1000000.0f);
		else if (tris >= 1000)
			sprintf_s(szTri, sizeof(szTri), "%.1fK", static_cast<float>(tris) / 1000.0f);
		else
			sprintf_s(szTri, sizeof(szTri), "%u", tris);
		sprintf_s(szLine, sizeof(szLine), "%-10s %4u   %s",
			CDebugFrameStats::GetDrawCategoryLabel(cat), draws, szTri);
		DWORD col = COL_BREAKDOWN_TXT;
		if (draws >= 200)
			col = COL_FPS_MEDIUM;
		if (draws >= 400)
			col = COL_FPS_LOW;
		DrawLine(m_pFontSmall, szLine, col, iSmallHeight);
	}

	sprintf_s(szLine, sizeof(szLine), "Actors  list %u, alone %u, names %u",
		m_dwCharRenderList, m_dwCharRenderIndividual, m_dwNameRendered);
	DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_TXT, iSmallHeight);
}

void CDebugOverlay::RenderGfxPerf()
{
	if (!m_pFont || !m_pFontSmall)
		return;

	char szLine[512];
	char szMs[32];
	const int PAD = 10;
	const int iSmallHeight = 15;
	const int iTitleHeight = 18;
	const float panelW = 420.0f;

	// Place right of main overlay if open, else top-left.
	float panelX = 10.0f;
	float panelY = 10.0f;
	if (m_bVisible)
	{
		panelX = m_fPosX + m_fPanelWidth + 6.0f;
		panelY = m_fPosY;
		if (m_bShowBreakdown)
			panelX += m_fPanelWidth + 40.0f;
	}

	int screenWInt = CPythonApplication::Instance().GetWidth();
	int screenHInt = CPythonApplication::Instance().GetHeight();
	if (screenWInt <= 0) screenWInt = 1920;
	if (screenHInt <= 0) screenHInt = 1080;
	if (panelX + panelW > (float)screenWInt - 4.0f)
		panelX = 4.0f;
	if (panelY < 4.0f)
		panelY = 4.0f;

	struct SCostRow
	{
		const char* name;
		float ms;
		DWORD draws;
		DWORD tris;
	};

	SCostRow rows[16];
	int rowCount = 0;

	auto AddRow = [&](const char* name, float ms, DWORD draws = 0, DWORD tris = 0)
	{
		if (rowCount >= 16)
			return;
		rows[rowCount].name = name;
		rows[rowCount].ms = ms;
		rows[rowCount].draws = draws;
		rows[rowCount].tris = tris;
		++rowCount;
	};

	// Prefer 1Hz GraphicsPerfLog averages (always-on), fall back to live overlay scopes.
	const SGraphicsPerfDisplay& gp = GraphicsPerfLog_LastDisplay();
	float msShadow = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_SHADOWS);
	float msDeform = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_DEFORM);
	float msBg = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_BG);
	float msChars = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_CHARS);
	float msEffects = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_EFFECTS);
	// HUD time: exclusive OVERLAY_CPU_UI (not GFXPERF_UI — that only wraps mouse flush ≈0ms).
	float msUi = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_UI);
	{
		const float hudEst = CDebugFrameStats::Instance().GetUiPassMs()
			- CDebugFrameStats::Instance().GetUiSceneMs()
			- CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_TEXT);
		if (hudEst > msUi)
			msUi = hudEst;
	}
	float msPresent = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_PRESENT);
	float msUpd = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_UPDATE);
	if (gp.valid)
	{
		msShadow = gp.ms[GFXPERF_SHADOW];
		msDeform = gp.ms[GFXPERF_DEFORM];
		msBg = gp.ms[GFXPERF_BG];
		msChars = gp.ms[GFXPERF_CHARS_RENDER];
		msEffects = gp.ms[GFXPERF_EFFECTS_RENDER];
		msPresent = gp.ms[GFXPERF_PRESENT];
		msUpd = gp.ms[GFXPERF_UPD_CHARS] + gp.ms[GFXPERF_UPD_EFFECTS] + gp.ms[GFXPERF_UPD_OTHER];
	}

	AddRow("SHADOW/CSM", msShadow,
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_SHADOWS),
		CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_SHADOWS));
	AddRow("Trees color", m_fTreeColorMs, m_dwTreeDrawsColor, m_dwTreeTrisColor);
	AddRow("Trees shadow", m_fTreeShadowMs, m_dwTreeDrawsShadow, m_dwTreeTrisShadow);
	AddRow("Trees Adv", m_fTreeAdvanceMs);
	AddRow("Deform/skin", msDeform);
	AddRow("BG/terrain", msBg,
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_TERRAIN),
		CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_TERRAIN));
	AddRow("Chars draw", msChars,
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_PC)
			+ CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_MOB)
			+ CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_NPC),
		CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_PC)
			+ CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_MOB)
			+ CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_NPC));
	AddRow("Effects", msEffects + m_fMapFxTotalMs,
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_EFFECTS) + m_dwMapFxGpuDraws,
		CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_EFFECTS));
	AddRow("Area deform", m_fAreaDeformMs);
	AddRow("Update", msUpd);
	AddRow("HUD", msUi, CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_UI), 0);
	AddRow("Present", msPresent);

	// Sort descending by ms (simple insertion)
	for (int i = 1; i < rowCount; ++i)
	{
		SCostRow key = rows[i];
		int j = i - 1;
		while (j >= 0 && rows[j].ms < key.ms)
		{
			rows[j + 1] = rows[j];
			--j;
		}
		rows[j + 1] = key;
	}

	const int headerLines = 9;
	const float panelH = (float)((headerLines + rowCount + 4) * iSmallHeight + iTitleHeight * 2 + 20);
	if (panelY + panelH > (float)screenHInt - 4.0f)
		panelY = (float)screenHInt - panelH - 4.0f;
	if (panelY < 4.0f)
		panelY = 4.0f;

	DrawQuad(panelX, panelY, panelX + panelW, panelY + panelH, COL_BREAKDOWN_BG);
	DrawBorder(panelX, panelY, panelX + panelW, panelY + panelH, COL_BORDER);
	DrawQuad(panelX + 1.0f, panelY + 1.0f, panelX + panelW - 1.0f, panelY + 24.0f, COL_BG_HEADER);

	int iX = (int)panelX + PAD;
	int iY = (int)panelY + 4;
	const int iPanelRight = iX + (int)panelW - PAD * 2;

	auto DrawLine = [&](OverlayFontPtr pFont, const char* text, DWORD color, int height)
	{
		if (pFont)
		{
			pFont->SetValue(text);
			pFont->SetPosition((float)iX, (float)iY);
			pFont->SetColor(color);
			pFont->Update();
			pFont->Render();
		}
		iY += height;
	};

	DrawLine(m_pFont, "GFX PERF  (F9)  — HOTSPOTS", COL_BREAKDOWN_HDR, iTitleHeight);
	iY += 2;

	DWORD fpsColor = COL_FPS_GOOD;
	if (m_dwRealFPS < 30)
		fpsColor = COL_FPS_LOW;
	else if (m_dwRealFPS < 60)
		fpsColor = COL_FPS_MEDIUM;

	sprintf_s(szLine, sizeof(szLine), "FPS %u  frame %.1fms  avg %.1f  1%%low %u",
		m_dwRealFPS, m_fRenderTimeMs, m_fAvgFrameTime, m_dwFPS1PctLow);
	DrawLine(m_pFontSmall, szLine, fpsColor, iSmallHeight);

	if (gp.valid)
	{
		sprintf_s(szLine, sizeof(szLine), "1Hz log: fps=%.0f avg=%.1fms worst=%.0f  (graphics-perf-log)",
			gp.fps, gp.avgMs, gp.worstMs);
		DrawLine(m_pFontSmall, szLine, COL_YELLOW, iSmallHeight);
	}
	else
	{
		DrawLine(m_pFontSmall, "1Hz log: waiting first flush...", COL_BREAKDOWN_DIM, iSmallHeight);
	}

	{
		const BYTE preset = CPythonSystem::Instance().GetRenderPreset();
		const char* pn = "Custom";
		if (preset == 1) pn = "LOW";
		else if (preset == 2) pn = "HIGH";

		unsigned shadowMap = 0;
		if (CPythonBackground::Instance().IsMapReady())
			shadowMap = CPythonBackground::Instance().GetMapOutdoorRef().GetShadowMapSize();

		sprintf_s(szLine, sizeof(szLine),
			"Preset=%s  shadowMap=%u  shType=%d treeSh=%d leafSh=%d",
			pn, shadowMap,
			Frustum::Instance().shadowType,
			Frustum::Instance().treeShadow,
			Frustum::Instance().treeLeafShadow);
		DrawLine(m_pFontSmall, szLine, (preset == 2) ? COL_BTN_ON : COL_YELLOW, iSmallHeight);
	}

	sprintf_s(szLine, sizeof(szLine),
		"Trees: types=%u inst=%u vis=%u cull=%u  Adv=%.2f Br=%.2f Lf=%.2f",
		m_dwTreeTypes, m_dwTreeInstTotal, m_dwTreeInstVisible, m_dwTreeInstCulled,
		m_fTreeAdvanceMs, m_fTreeBranchMs, m_fTreeLeafMs);
	{
		DWORD col = COL_VALUE;
		if (m_fTreeTotalMs >= 5.0f || m_dwTreeInstTotal >= 800)
			col = COL_FPS_LOW;
		else if (m_fTreeTotalMs >= 2.0f || m_dwTreeInstTotal >= 200)
			col = COL_FPS_MEDIUM;
		DrawLine(m_pFontSmall, szLine, col, iSmallHeight);
	}

	sprintf_s(szLine, sizeof(szLine),
		"Area deform %.2fms calls=%u skip=%u | MapFx %.2fms rnd=%u | GR2 deformVerts=%u",
		m_fAreaDeformMs, m_dwAreaDeformCalls, m_dwAreaDeformSkipped,
		m_fMapFxTotalMs, m_dwMapFxRendered, m_dwGR2DeformVerts);
	DrawLine(m_pFontSmall, szLine,
		(msShadow >= 10.0f || m_fTreeTotalMs >= 8.0f || msDeform >= 8.0f) ? COL_FPS_LOW : COL_VALUE,
		iSmallHeight);
#ifdef ENABLE_MESH_DEFORM_CS
	{
		const CShaderManager::MeshDeformCSStats& ds = SHADERMANAGER.GetMeshDeformCSStats();
		sprintf_s(szLine, sizeof(szLine),
			"CS deform: enq=%u batch=%u single=%u verts=%u skipClean=%u submit=%.2fms",
			ds.batchEnqueued, ds.batchDispatches, ds.singleDispatches,
			ds.batchVerts + ds.singleVerts,
			ds.skippedCleanPalette,
			ds.cpuSubmitUs * 0.001f);
		DrawLine(m_pFontSmall, szLine,
			(ds.cpuSubmitUs >= 3000 || ds.batchVerts + ds.singleVerts >= 500000) ? COL_FPS_LOW : COL_BREAKDOWN_DIM,
			iSmallHeight);
	}
#endif
#if defined(ENABLE_AET2_PERF_SYSTEM) && ENABLE_AET2_PERF_SYSTEM
	{
		CAet2PerfSystem& perf = CAet2PerfSystem::Instance();
		sprintf_s(szLine, sizeof(szLine),
			"Aet2Perf: poseBank donor=%u follow=%u skipMot=%u",
			perf.GetPoseBankDonors(), perf.GetPoseBankFollowers(), perf.GetMountMotionSkipped());
		DrawLine(m_pFontSmall, szLine,
			(perf.GetPoseBankFollowers() > 0) ? COL_BREAKDOWN_TXT : COL_BREAKDOWN_DIM,
			iSmallHeight);
	}
#endif
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	{
		CPerfSystem& perf = CPerfSystem::Instance();
		const SPerfFrameSnapshot& snap = perf.GetLastSnapshot();
		const SPerfHistoryStats& hist = perf.GetHistory();
		const SPerfCrowdPolicy& crowd = perf.GetCrowdPolicy();
		const SPerfAdvice& advice = perf.GetAdvice();
		sprintf_s(szLine, sizeof(szLine),
			"PerfHub: avg=%.0f 1%%=%.0f 0.1%%=%.0f | cpu=%.1f gpu=%.1f p95=%.1f worst=%.1f",
			hist.avgFps, hist.onePercentLowFps, hist.pointOnePercentLowFps,
			snap.cpuFrameMs, snap.gpuFrameMs, hist.p95FrameMs, hist.worstFrameMs);
		DrawLine(m_pFontSmall, szLine,
			(snap.cpuFrameMs >= 16.0f || crowd.tier >= EPerfCrowdTier::Heavy) ? COL_FPS_LOW : COL_BREAKDOWN_DIM,
			iSmallHeight);
		sprintf_s(szLine, sizeof(szLine),
			"PerfSys: tier=%s alive=%u vis=%u | bot=%s(%.1f) budget=%.0f%% | draw=%u tris=%u",
			PerfCrowdTierName(crowd.tier), crowd.aliveEntities, snap.visibleCharacters,
			snap.topBottleneck[0] ? snap.topBottleneck : "?", snap.topBottleneckMs,
			snap.budgetUsedPct, snap.drawCalls, snap.triangles);
		DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_DIM, iSmallHeight);
		sprintf_s(szLine, sizeof(szLine),
			"PerfSys deform: verts=%u full=%u skipShare=%u press=%.0f%% | ani=%.1f def=%.1f skin=%.1f",
			snap.deformVerts, snap.deformFullCount, snap.deformSkipShared,
			snap.deformPressure * 100.0f,
			snap.animUpdateMs, snap.deformMs, snap.gpuSkinMs);
		DrawLine(m_pFontSmall, szLine,
			(snap.deformVerts >= 1000000u || snap.deformMs >= 5.0f) ? COL_FPS_LOW : COL_BREAKDOWN_DIM,
			iSmallHeight);
		sprintf_s(szLine, sizeof(szLine),
			"PoseAtlas: hit=%u miss=%u apply=%u | cold=%u warmSkip=%u boneCache=%u",
			snap.atlasHits, snap.atlasMisses, snap.atlasApplies,
			snap.coldUpdates, snap.warmSkips, snap.boneCacheHits);
		DrawLine(m_pFontSmall, szLine,
			(snap.atlasApplies > 0 || snap.coldUpdates > 0) ? COL_BREAKDOWN_TXT : COL_BREAKDOWN_DIM,
			iSmallHeight);
		sprintf_s(szLine, sizeof(szLine),
			"PerfSys: shCache=%u/%u jobs=%u draw=%u | %s",
			snap.shadowCasterCacheHits, snap.shadowCasterCacheMisses,
			snap.sceneJobsRan, snap.drawCalls,
			(advice.hint && advice.hint[0]) ? advice.hint : "ok");
		DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_DIM, iSmallHeight);
		sprintf_s(szLine, sizeof(szLine),
			"PerfSys FX share: donor=%u follow=%u full=%u amortSkip=%u | RAM~%.0fMB",
			snap.fxShareDonors, snap.fxShareFollowers,
			snap.fxShareFullSims, snap.fxShareAmortizedSkips,
			snap.memoryBytesApprox / (1024.0f * 1024.0f));
		DrawLine(m_pFontSmall, szLine,
			(snap.fxShareFollowers > 0) ? COL_BREAKDOWN_TXT : COL_FPS_LOW,
			iSmallHeight);
	}
#endif

	{
		// bat=0 with stone=0 is expected (not a broken path). Spawn stones to validate.
		const char* szMetinNote = (m_dwMetinVtfInst == 0) ? " (0=no stones or reject)" : "";
		sprintf_s(szLine, sizeof(szLine),
			"Metin VTF: bat=%u sh=%u%s | Area VTF draws=%u inst=%u",
			m_dwMetinVtfInst, m_dwMetinShadowInst, szMetinNote,
			m_dwAreaVtfDraws, m_dwAreaVtfInst);
		DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_DIM, iSmallHeight);
	}

	iY += 2;
	DrawLine(m_pFontSmall, "RANKED COST (ms desc) — red = suspect", COL_BREAKDOWN_HDR, iSmallHeight);
	sprintf_s(szLine, sizeof(szLine), "%-14s %7s %7s %8s", "Bucket", "ms", "Draws", "Tris");
	DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_DIM, iSmallHeight);

	float sumMs = 0.0f;
	for (int i = 0; i < rowCount; ++i)
	{
		sumMs += rows[i].ms;
		FormatCpuMs(rows[i].ms, szMs, sizeof(szMs));
		if (rows[i].tris >= 1000000)
			sprintf_s(szLine, sizeof(szLine), "%-14s %7s %7u %7.1fM",
				rows[i].name, szMs, rows[i].draws, rows[i].tris / 1000000.0f);
		else if (rows[i].tris >= 1000)
			sprintf_s(szLine, sizeof(szLine), "%-14s %7s %7u %7.1fK",
				rows[i].name, szMs, rows[i].draws, rows[i].tris / 1000.0f);
		else
			sprintf_s(szLine, sizeof(szLine), "%-14s %7s %7u %8u",
				rows[i].name, szMs, rows[i].draws, rows[i].tris);

		DWORD col = COL_BREAKDOWN_TXT;
		if (rows[i].ms >= 8.0f)
			col = COL_FPS_LOW;
		else if (rows[i].ms >= 3.0f)
			col = COL_FPS_MEDIUM;
		else if (i == 0 && rows[i].ms >= 1.5f)
			col = COL_YELLOW;
		DrawLine(m_pFontSmall, szLine, col, iSmallHeight);
	}

	FormatCpuMs(sumMs, szMs, sizeof(szMs));
	sprintf_s(szLine, sizeof(szLine), "%-14s %7s", "SUM tracked", szMs);
	DrawLine(m_pFontSmall, szLine, COL_BREAKDOWN_HDR, iSmallHeight);

	iY += 2;
	if (msShadow >= 10.0f || m_fTreeShadowMs >= 5.0f)
		DrawLine(m_pFontSmall, "HINT: High CSM @2048/1024/512 + water/normals (VDV look)", COL_FPS_LOW, iSmallHeight);
	else if (msDeform >= 8.0f || m_dwGR2DeformVerts > 100000)
		DrawLine(m_pFontSmall, "HINT: skin deform heavy — many GR2 verts / CS off?", COL_FPS_MEDIUM, iSmallHeight);
	else if (m_fTreeTotalMs >= 5.0f)
		DrawLine(m_pFontSmall, "HINT: SpeedTree Advance/Leaves — check tree density", COL_FPS_MEDIUM, iSmallHeight);
	else
		DrawLine(m_pFontSmall, "HINT: top row = primary cost. Toggle High vs Low to compare.", COL_BREAKDOWN_DIM, iSmallHeight);
}

void CDebugOverlay::ToggleVSync()
{
	m_bVSync = !m_bVSync;
	CPythonSystem::Instance().SetVSync(m_bVSync);
	CPythonSystem::Instance().SaveConfig();
}

void CDebugOverlay::CycleTexFilter()
{
	m_iTexFilterMode = (m_iTexFilterMode + 1) % 4; // 0=default, 1=point, 2=bilinear, 3=aniso
	STATEMANAGER.SetForceTexFilter(m_iTexFilterMode);
}

void CDebugOverlay::CycleShadowLevel()
{
	int s = CPythonSystem::Instance().GetShadowLevel();
	s = (s + 1) % 6; // 0-5 cycle
	CPythonSystem::Instance().SetShadowLevel(static_cast<BYTE>(s));
}

void CDebugOverlay::UpdateCachedInfo()
{
	m_dwVRAMTotal = CGraphicBase::GetAvailableTextureMemory() / (1024 * 1024);
	m_dwVRAMAvailable = m_dwVRAMTotal;

	ID3D11Device* pDevice = STATEMANAGER.GetDevice();
	if (pDevice)
	{
		IDXGIDevice* pDXGIDevice = nullptr;
		if (SUCCEEDED(pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&pDXGIDevice)) && pDXGIDevice)
		{
			IDXGIAdapter* pAdapter = nullptr;
			if (SUCCEEDED(pDXGIDevice->GetAdapter(&pAdapter)) && pAdapter)
			{
				IDXGIAdapter3* pAdapter3 = nullptr;
				if (SUCCEEDED(pAdapter->QueryInterface(__uuidof(IDXGIAdapter3), (void**)&pAdapter3)) && pAdapter3)
				{
					DXGI_QUERY_VIDEO_MEMORY_INFO memInfo = {};
					if (SUCCEEDED(pAdapter3->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &memInfo)))
					{
						const DWORD budgetMB = static_cast<DWORD>(memInfo.Budget / (1024ull * 1024ull));
						const DWORD usedMB = static_cast<DWORD>(memInfo.CurrentUsage / (1024ull * 1024ull));
						if (budgetMB > 0)
							m_dwVRAMTotal = budgetMB;
						m_dwVRAMUsed = usedMB;
						m_dwVRAMAvailable = (usedMB < m_dwVRAMTotal) ? (m_dwVRAMTotal - usedMB) : 0;
					}
					DXGI_QUERY_VIDEO_MEMORY_INFO sharedInfo = {};
					if (SUCCEEDED(pAdapter3->QueryVideoMemoryInfo(0, ((DXGI_MEMORY_SEGMENT_GROUP)1), &sharedInfo)))
					{
						m_dwVRAMSharedBudget = static_cast<DWORD>(sharedInfo.Budget / (1024ull * 1024ull));
						m_dwVRAMSharedUsed = static_cast<DWORD>(sharedInfo.CurrentUsage / (1024ull * 1024ull));
					}
					pAdapter3->Release();
				}
				pAdapter->Release();
			}
			pDXGIDevice->Release();
		}
	}

	// RAM working set + private
	PROCESS_MEMORY_COUNTERS_EX pmc;
	ZeroMemory(&pmc, sizeof(pmc));
	pmc.cb = sizeof(pmc);
	if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
	{
		m_dwWorkingSetMB = static_cast<DWORD>(pmc.WorkingSetSize / (1024 * 1024));
		m_dwPrivateMB = static_cast<DWORD>((pmc.PrivateUsage ? pmc.PrivateUsage : pmc.PagefileUsage) / (1024 * 1024));
	}

	// Granny GR2 stats
#ifdef ENABLE_DEBUG_OVERLAY
	m_dwGR2FileCount = static_cast<DWORD>(CResourceManager::Instance().GetLoadedGR2Count());
	m_dwTotalResources = static_cast<DWORD>(CResourceManager::Instance().GetTotalResourceCount());
	m_dwGR2ActiveInstances = static_cast<DWORD>(CGrannyModelInstance::GetActiveInstanceCount());
	m_dwGR2DeformVerts = static_cast<DWORD>(CGrannyModelInstance::GetDeformVertexSum());

	{
		CPythonCharacterManager& chars = CPythonCharacterManager::Instance();
		m_dwCharRenderList = chars.GetLastRenderListCount();
		m_dwCharRenderIndividual = chars.GetLastRenderIndividualCount();
		m_dwCharRenderMetinVtfSkip = chars.GetLastRenderMetinVtfSkipCount();
		m_dwCharRenderSkinnedInstSkip = chars.GetLastRenderSkinnedInstSkipCount();
		m_dwCharRenderHybridLeftover = chars.GetLastRenderHybridLeftoverCount();
	}

	{
		CPythonTextTail& names = CPythonTextTail::Instance();
		m_dwNameActive = names.GetLastNameActiveCount();
		m_dwNameCulled = names.GetLastNameCulledCount();
		m_dwNameRendered = names.GetLastNameRenderedCount();
		m_dwNameRenderSkipped = names.GetLastNameRenderSkippedCount();
		m_dwNameCharTails = names.GetCharacterTextTailCount();
		m_dwNameItemTails = names.GetItemTextTailCount();
		m_dwNameChatTails = names.GetChatTextTailCount();
	}
#endif

#ifdef ENABLE_METIN_INSTANCED_FX
	{
		CMetinInstancedRenderer& metin = CMetinInstancedRenderer::Instance();
		m_dwMetinCollected = metin.GetLastInstanceCount();
		m_dwMetinRejected = metin.GetLastRejectCount();
		m_dwMetinGroups = metin.GetLastGroupCount();
		m_dwMetinVtfDraws = metin.GetLastVtfDraws();
		m_dwMetinVtfInst = metin.GetLastVtfBatchedInstances();
		m_dwMetinFallback = metin.GetLastFallbackInstances();
		m_dwMetinShadowInst = metin.GetLastShadowInstanceCount();
		m_dwMetinShadowDraws = metin.GetLastShadowVtfDraws();
		m_dwMetinShadowReject = metin.GetLastShadowRejectCount();
		m_dwMetinShadowSkipCascade = metin.GetLastShadowSkippedCascade();
		m_dwMetinShadowAttempts = metin.GetLastShadowAttemptCount();
		m_dwMetinShadowPass = metin.GetLastShadowPassCount();
	}
#else
	m_dwMetinCollected = 0;
	m_dwMetinRejected = 0;
	m_dwMetinGroups = 0;
	m_dwMetinVtfDraws = 0;
	m_dwMetinVtfInst = 0;
	m_dwMetinFallback = 0;
	m_dwMetinShadowInst = 0;
	m_dwMetinShadowDraws = 0;
	m_dwMetinShadowReject = 0;
	m_dwMetinShadowSkipCascade = 0;
	m_dwMetinShadowAttempts = 0;
	m_dwMetinShadowPass = 0;
#endif

	{
		const CVTFInstanceManager::RigidBatchStats& area = CVTFInstanceManager::Instance().GetAreaFrameStats();
		m_dwAreaVtfGroups = area.groups;
		m_dwAreaVtfDraws = area.vtfDraws;
		m_dwAreaVtfInst = area.vtfBatchedInstances;
		m_dwAreaVtfFallback = area.fallbackInstances;
		m_dwAreaVtfDeferred = area.deferredInstances;
		m_dwAreaVtfMaxGroup = area.maxGroupSize;
		m_dwAreaDeformCalls = area.deformCalls;
		m_dwAreaDeformSkipped = area.deformSkipped;
		m_dwAreaFrustumCulled = area.frustumCulled;
		m_fAreaDeformMs = area.deformMs;
	}

	if (CAthTreePerfTracker* pTreePerf = CAthTreePerfTracker::InstancePtr())
	{
		const SSpeedTreeFrameStats& tree = pTreePerf->GetLastFrame();
		m_fTreeColorMs = tree.color.msTotal;
		m_fTreeShadowMs = tree.shadow.msTotal;
		m_fTreeTotalMs = tree.msGrandTotal;
		m_fTreeAdvanceMs = tree.color.msAdvance;
		m_fTreeBranchMs = tree.color.msBranches;
		m_fTreeFrondMs = tree.color.msFronds;
		m_fTreeLeafMs = tree.color.msLeaves;
		m_fTreeBillboardMs = tree.color.msBillboards;
		m_dwTreeTypes = tree.color.mainTreeTypes ? tree.color.mainTreeTypes : tree.shadow.mainTreeTypes;
		m_dwTreeInstTotal = tree.color.instancesTotal ? tree.color.instancesTotal : tree.shadow.instancesTotal;
		m_dwTreeInstVisible = tree.color.instancesVisible ? tree.color.instancesVisible : tree.shadow.instancesVisible;
		m_dwTreeInstCulled = tree.color.instancesCulled ? tree.color.instancesCulled : tree.shadow.instancesCulled;
		m_dwTreeDrawsColor = tree.color.drawsTotal;
		m_dwTreeDrawsShadow = tree.shadow.drawsTotal;
		m_dwTreeDrawsBranch = tree.color.drawsBranches;
		m_dwTreeDrawsFrond = tree.color.drawsFronds;
		m_dwTreeDrawsLeaf = tree.color.drawsLeaves;
		m_dwTreeDrawsBillboard = tree.color.drawsBillboards;
		m_dwTreeTrisColor = tree.color.trisTotal;
		m_dwTreeTrisShadow = tree.shadow.trisTotal;
	}

	{
		const SMapEffectFrameStats& mapFx = CMapEffectPerfTracker::Instance().GetLastFrame();
		m_dwMapFxLoaded = mapFx.instancesLoaded;
		m_dwMapFxShown = mapFx.instancesShown;
		m_dwMapFxHidden = mapFx.instancesHidden;
		m_dwMapFxUpdated = mapFx.updatesThisFrame;
		m_dwMapFxRendered = mapFx.renderedThisFrame;
		m_fMapFxUpdateMs = mapFx.msUpdate;
		m_fMapFxRenderMs = mapFx.msRender;
		m_fMapFxTotalMs = mapFx.msTotal;
		m_dwMapFxGpuDraws = mapFx.gpuDraws;
		m_dwMapFxBatchMeshElems = mapFx.batchMeshElems;
		m_dwMapFxBatchMeshDraws = mapFx.batchMeshDraws;
		m_dwMapFxBatchParticles = mapFx.batchParticles;
		m_dwMapFxBatchPartDraws = mapFx.batchPartDraws;
		m_bMapFxBatchActive = mapFx.batchActive;
	}

	// CPU usage for this process (normalized per logical core → 0..100%)
	{
		FILETIME ftCreation, ftExit, ftKernel, ftUser;
		if (GetProcessTimes(GetCurrentProcess(), &ftCreation, &ftExit, &ftKernel, &ftUser))
		{
			ULONGLONG ullKernel = ((ULONGLONG)ftKernel.dwHighDateTime << 32) | ftKernel.dwLowDateTime;
			ULONGLONG ullUser = ((ULONGLONG)ftUser.dwHighDateTime << 32) | ftUser.dwLowDateTime;
			ULONGLONG ullCpuNow = ullKernel + ullUser;

			FILETIME ftNow;
			GetSystemTimeAsFileTime(&ftNow);
			ULONGLONG ullSysNow = ((ULONGLONG)ftNow.dwHighDateTime << 32) | ftNow.dwLowDateTime;

			if (m_ullLastCpuTime > 0 && m_ullLastSysTime > 0)
			{
				ULONGLONG cpuDelta = ullCpuNow - m_ullLastCpuTime;
				ULONGLONG sysDelta = ullSysNow - m_ullLastSysTime;
				if (sysDelta > 0)
				{
					SYSTEM_INFO si;
					GetSystemInfo(&si);
					const DWORD nCpu = si.dwNumberOfProcessors > 0 ? si.dwNumberOfProcessors : 1;
					m_fCpuUsage = static_cast<float>(cpuDelta * 100.0 / (sysDelta * nCpu));
					if (m_fCpuUsage < 0.0f)
						m_fCpuUsage = 0.0f;
					if (m_fCpuUsage > 100.0f)
						m_fCpuUsage = 100.0f;
				}
			}
			m_ullLastCpuTime = ullCpuNow;
			m_ullLastSysTime = ullSysNow;
		}
	}
}

void CDebugOverlay::QueryGPUName()
{
	strcpy_s(m_szGPUName, "Direct3D 11");
	ID3D11Device* pDevice = STATEMANAGER.GetDevice();
	if (!pDevice)
		return;

	IDXGIDevice* pDXGIDevice = nullptr;
	if (FAILED(pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&pDXGIDevice)) || !pDXGIDevice)
		return;

	IDXGIAdapter* pAdapter = nullptr;
	if (SUCCEEDED(pDXGIDevice->GetAdapter(&pAdapter)) && pAdapter)
	{
		DXGI_ADAPTER_DESC desc;
		if (SUCCEEDED(pAdapter->GetDesc(&desc)))
		{
			char szUtf8[256] = {};
			WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, szUtf8, sizeof(szUtf8) - 1, NULL, NULL);
			if (szUtf8[0])
				strcpy_s(m_szGPUName, sizeof(m_szGPUName), szUtf8);
		}
		pAdapter->Release();
	}
	pDXGIDevice->Release();
}

void CDebugOverlay::QueryCPUName()
{
	int cpuInfo[4] = { -1 };
	char cpuBrand[49] = { 0 };

	__cpuid(cpuInfo, 0x80000000);
	unsigned int nExIds = cpuInfo[0];

	if (nExIds >= 0x80000004)
	{
		__cpuid(cpuInfo, 0x80000002);
		memcpy(cpuBrand, cpuInfo, sizeof(cpuInfo));

		__cpuid(cpuInfo, 0x80000003);
		memcpy(cpuBrand + 16, cpuInfo, sizeof(cpuInfo));

		__cpuid(cpuInfo, 0x80000004);
		memcpy(cpuBrand + 32, cpuInfo, sizeof(cpuInfo));

		cpuBrand[48] = '\0';

		// Trim leading spaces
		const char* pStart = cpuBrand;
		while (*pStart == ' ')
			pStart++;

		strcpy_s(m_szCPUName, sizeof(m_szCPUName), pStart);

		// Trim trailing spaces
		size_t len = strlen(m_szCPUName);
		while (len > 0 && m_szCPUName[len - 1] == ' ')
		{
			m_szCPUName[len - 1] = '\0';
			len--;
		}
	}
	else
	{
		strcpy_s(m_szCPUName, "Unknown CPU");
	}
}

void CDebugOverlay::WritePipelineDebugLog()
{
#if !defined(ENABLE_PIPELINE_DEBUG_FILE_LOG) || !ENABLE_PIPELINE_DEBUG_FILE_LOG
	return;
#else
	if (!m_bVisible)
		return;

	_mkdir("logs");

	FILE* fp = nullptr;
	if (fopen_s(&fp, "logs/pipeline_debug.txt", "a") != 0 || !fp)
		return;

	SYSTEMTIME st;
	GetLocalTime(&st);

	const DWORD dwTrackedDrawCalls = CDebugFrameStats::Instance().GetTotalDrawCalls();
	const DWORD dwDisplayDrawCalls = dwTrackedDrawCalls > 0 ? dwTrackedDrawCalls : m_dwDrawCalls;
	const DWORD dwDisplayTriangles = CDebugFrameStats::Instance().GetTotalTriangles() > 0
		? CDebugFrameStats::Instance().GetTotalTriangles()
		: m_dwTriangles;

	fprintf(fp,
		"[%04d-%02d-%02d %02d:%02d:%02d] FPS=%u frame=%.2fms draws=%u tris=%u chars=%u\n"
		"  METIN: collected=%u rejected=%u groups=%u vtf_draws=%u vtf_inst=%u fallback_1x1=%u\n"
		"  METIN_SHADOW: inst=%u draws=%u reject=%u skip_far_cascade=%u\n",
		(int)st.wYear, (int)st.wMonth, (int)st.wDay,
		(int)st.wHour, (int)st.wMinute, (int)st.wSecond,
		m_dwRealFPS, m_fRenderTimeMs, dwDisplayDrawCalls, dwDisplayTriangles,
#ifdef ENABLE_CHAR_COUNT
		CPythonCharacterManager::Instance().GetAliveCharacterCount(),
#else
		0u,
#endif
		m_dwMetinCollected, m_dwMetinRejected, m_dwMetinGroups,
		m_dwMetinVtfDraws, m_dwMetinVtfInst, m_dwMetinFallback,
		m_dwMetinShadowInst, m_dwMetinShadowDraws, m_dwMetinShadowReject, m_dwMetinShadowSkipCascade);

	// keep attempts in log too
	fprintf(fp, "  METIN_SHADOW_TRY: pass=%u attempts=%u\n", m_dwMetinShadowPass, m_dwMetinShadowAttempts);
	fprintf(fp, "  GFX: preset=%u shadowType=%d treeShadow=%d treeLeaf=%d\n",
		(unsigned)CPythonSystem::Instance().GetRenderPreset(),
		Frustum::Instance().shadowType,
		Frustum::Instance().treeShadow,
		Frustum::Instance().treeLeafShadow);

	fprintf(fp,
		"  AREA_VTF: deferred=%u groups=%u max_grp=%u vtf_draws=%u vtf_inst=%u fallback=%u\n"
		"  AREA_VTF_DEFORM: ms=%.2f calls=%u skipped=%u frustum_culled=%u\n",
		m_dwAreaVtfDeferred, m_dwAreaVtfGroups, m_dwAreaVtfMaxGroup,
		m_dwAreaVtfDraws, m_dwAreaVtfInst, m_dwAreaVtfFallback,
		m_fAreaDeformMs, m_dwAreaDeformCalls, m_dwAreaDeformSkipped, m_dwAreaFrustumCulled);

	fprintf(fp,
		"  SPEEDTREE: types=%u inst=%u vis=%u cull=%u total=%.2fms color=%.2f shadow=%.2f\n"
		"  SPEEDTREE_CPU: adv=%.2f br=%.2f fr=%.2f lf=%.2f bb=%.2f\n"
		"  SPEEDTREE_DRAW: color=%u shadow=%u br=%u fr=%u lf=%u bb=%u tris_c=%u tris_s=%u\n",
		m_dwTreeTypes, m_dwTreeInstTotal, m_dwTreeInstVisible, m_dwTreeInstCulled,
		m_fTreeTotalMs, m_fTreeColorMs, m_fTreeShadowMs,
		m_fTreeAdvanceMs, m_fTreeBranchMs, m_fTreeFrondMs, m_fTreeLeafMs, m_fTreeBillboardMs,
		m_dwTreeDrawsColor, m_dwTreeDrawsShadow,
		m_dwTreeDrawsBranch, m_dwTreeDrawsFrond, m_dwTreeDrawsLeaf, m_dwTreeDrawsBillboard,
		m_dwTreeTrisColor, m_dwTreeTrisShadow);

	fprintf(fp,
		"  MAP_FX: loaded=%u shown=%u hidden=%u updated=%u rendered=%u\n"
		"  MAP_FX_CPU: total=%.2fms upd=%.2f rnd=%.2f\n"
		"  MAP_FX_GPU: draws=%u batch=%d mesh=%u->%u part=%u->%u\n",
		m_dwMapFxLoaded, m_dwMapFxShown, m_dwMapFxHidden, m_dwMapFxUpdated, m_dwMapFxRendered,
		m_fMapFxTotalMs, m_fMapFxUpdateMs, m_fMapFxRenderMs,
		m_dwMapFxGpuDraws, m_bMapFxBatchActive ? 1 : 0,
		m_dwMapFxBatchMeshElems, m_dwMapFxBatchMeshDraws,
		m_dwMapFxBatchParticles, m_dwMapFxBatchPartDraws);

	{
		const CVTFInstanceManager::ShadowBatchStats& sh = CVTFInstanceManager::Instance().GetShadowFrameStats();
		fprintf(fp,
			"  AREA_SHADOW_VTF: groups=%u vtf_draws=%u vtf_inst=%u\n",
			sh.groups, sh.vtfDraws, sh.vtfBatchedInstances);
	}

	{
		const CShaderManager::ParticleBatchStats& fx = SHADERMANAGER.GetParticleBatchStats();
		fprintf(fp,
			"  FX_BATCH: psi=%u particles=%u groups=%u draws=%u cs=%d | mesh_elems=%u mesh_groups=%u mesh_draws=%u mesh_verts=%u\n",
			fx.psisContributed, fx.particlesBatched, fx.batchGroups, fx.drawsIssued,
			SHADERMANAGER.IsComputeParticlesAvailable() ? 1 : 0,
			fx.meshElemsDrawn, fx.meshBatchGroups, fx.meshBatchDraws, fx.meshBatchVerts);
	}
#ifdef ENABLE_MESH_DEFORM_CS
	{
		const CShaderManager::MeshDeformCSStats& ds = SHADERMANAGER.GetMeshDeformCSStats();
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		const int batchedOn = SHADERMANAGER.IsMeshDeformCSBatchedAvailable() ? 1 : 0;
#else
		const int batchedOn = 0;
#endif
		fprintf(fp,
			"  MESH_DEFORM_CS: avail=%d batched=%d | single_disp=%u single_ents=%u single_verts=%u\n"
			"  MESH_DEFORM_BATCH: enq=%u disp=%u groups=%u ents=%u verts=%u max_ents_per_disp=%u\n",
			SHADERMANAGER.IsMeshDeformCSAvailable() ? 1 : 0, batchedOn,
			ds.singleDispatches, ds.singleEntities, ds.singleVerts,
			ds.batchEnqueued, ds.batchDispatches, ds.batchGroups,
			ds.batchEntities, ds.batchVerts, ds.maxEntitiesPerDispatch);

		if (batchedOn && ds.batchEnqueued >= 8 && ds.batchDispatches > 0 && ds.maxEntitiesPerDispatch >= 4)
			fprintf(fp, "  MESH_DEFORM_RESULT: OK batched CS active (merged same-mesh entities)\n");
		else if (batchedOn && ds.batchEnqueued >= 8 && ds.maxEntitiesPerDispatch <= 1)
			fprintf(fp, "  MESH_DEFORM_RESULT: WARN enqueue ok but no merge (different models / keys)\n");
		else if (SHADERMANAGER.IsMeshDeformCSAvailable() && ds.singleDispatches > 0 && ds.batchDispatches == 0)
			fprintf(fp, "  MESH_DEFORM_RESULT: INFO single CS path only (no batch this frame)\n");
		else if (!SHADERMANAGER.IsMeshDeformCSAvailable())
			fprintf(fp, "  MESH_DEFORM_RESULT: FAIL mesh_deform_cs not compiled/loaded\n");
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		else if (!SHADERMANAGER.IsMeshDeformCSBatchedAvailable())
			fprintf(fp, "  MESH_DEFORM_RESULT: FAIL mesh_deform_batched_cs not compiled/loaded\n");
#endif
	}
#endif
	fprintf(fp,
		"  CPU_MS: chars=%.2f effects=%.2f text=%.2f ui=%.2f shadows=%.2f present=%.2f\n",
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_CHARS),
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_EFFECTS),
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_TEXT),
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_UI),
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_SHADOWS),
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_PRESENT));

	if (m_dwMetinCollected >= 50 && m_dwMetinVtfDraws > 0 && m_dwMetinVtfInst >= m_dwMetinCollected / 2)
	{
		fprintf(fp, "  RESULT: OK hardware instancing path active (many stones / few draws)\n");
	}
	else if (m_dwMetinCollected >= 3 && m_dwMetinVtfDraws == 0)
	{
		fprintf(fp, "  RESULT: FAIL no VTF draws (rigid missing? groups <3?)\n");
	}
	else if (m_dwMetinFallback > 0 && m_dwMetinFallback >= m_dwMetinVtfInst)
	{
		fprintf(fp, "  RESULT: WARN mostly fallback 1-draw-per-stone (need >=2 same model+texture)\n");
	}

	fprintf(fp,
		"  DRAW CAT: terrain=%u trees=%u pc=%u mob=%u npc=%u shadows=%u fx=%u ui=%u text=%u other=%u\n\n",
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_TERRAIN),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_SPEEDTREE),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_PC),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_MOB),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_NPC),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_SHADOWS),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_EFFECTS),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_UI),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_TEXT),
		CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_OTHER));

	fclose(fp);
#endif
}
