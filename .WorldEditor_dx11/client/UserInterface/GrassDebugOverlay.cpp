#include "StdAfx.h"

#ifdef ENABLE_DEBUG_OVERLAY

#include "GrassDebugOverlay.h"
#include "../GameLib/GrassGpuDebug.h"

#include "../eterLib/GrpTextInstance.h"
#include "../eterLib/GrpText.h"
#include "../eterLib/ResourceManager.h"
#include "../eterLib/ShaderManager.h"
#include "../eterPythonLib/PythonGraphic.h"

#include <cstdio>
#include <cstring>

namespace
{
	static const DWORD COL_BG = 0xF0101018;
	static const DWORD COL_HDR = 0xF0142818;
	static const DWORD COL_BORDER = 0xFF3A8A4A;
	static const DWORD COL_TITLE = 0xFF88FF88;
	static const DWORD COL_LABEL = 0xFFB0C0D0;
	static const DWORD COL_VALUE = 0xFFE8E8F0;
	static const DWORD COL_OK = 0xFF60E080;
	static const DWORD COL_WARN = 0xFFFFCC44;
	static const DWORD COL_BAD = 0xFFFF6060;
	static const DWORD COL_DIM = 0xFF808890;
	static const DWORD COL_CPU = 0xFFFFAA66;
}

CGrassDebugOverlay gs_GrassDebugOverlay;

CGrassDebugOverlay::CGrassDebugOverlay()
	: m_bInitialized(false)
	, m_bEnabled(false)
	, m_fPeakMs(0.f)
	, m_iPeakAge(0)
	, m_pFont(nullptr)
	, m_pFontSmall(nullptr)
{
}

CGrassDebugOverlay::~CGrassDebugOverlay()
{
	Destroy();
}

void CGrassDebugOverlay::Initialize()
{
	if (m_bInitialized)
		return;
	CGraphicText* pFontRes = NULL;
	static const char* kFonts[] = { "Tahoma:12.fnt", "Tahoma:14.fnt", "Tahoma:16b.fnt" };
	for (int i = 0; i < 3; ++i)
	{
		CResource* pRes = CResourceManager::Instance().GetResourcePointer(kFonts[i]);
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
	m_pFont->SetColor(1.f, 1.f, 1.f);
	m_pFontSmall = CGraphicTextInstance::New();
	m_pFontSmall->SetTextPointer(pFontRes);
	m_pFontSmall->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
	m_pFontSmall->SetColor(0.9f, 0.9f, 0.95f);
	m_bInitialized = true;
}

void CGrassDebugOverlay::Destroy()
{
	if (m_pFont) { CGraphicTextInstance::Delete(m_pFont); m_pFont = nullptr; }
	if (m_pFontSmall) { CGraphicTextInstance::Delete(m_pFontSmall); m_pFontSmall = nullptr; }
	m_bEnabled = false;
	m_bInitialized = false;
}

void CGrassDebugOverlay::Toggle()
{
	if (!m_bInitialized)
		Initialize();
	m_bEnabled = !m_bEnabled;
	if (m_bEnabled)
	{
		m_fPeakMs = 0.f;
		m_iPeakAge = 0;
	}
}

void CGrassDebugOverlay::DrawQuad(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderBar2d(x1, y1, x2, y2);
}

void CGrassDebugOverlay::DrawBorder(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderLine2d(x1, y1, x2, y1);
	CPythonGraphic::Instance().RenderLine2d(x2, y1, x2, y2);
	CPythonGraphic::Instance().RenderLine2d(x2, y2, x1, y2);
	CPythonGraphic::Instance().RenderLine2d(x1, y2, x1, y1);
}

void CGrassDebugOverlay::Render()
{
	if (!m_bEnabled || !m_bInitialized)
		return;

	if (!m_pFont || !m_pFontSmall)
		return;

	const SGrassGpuFrame& g = GrassGpuDebugFrame();
	const float total = g.placeMs + g.cullMs + g.uploadMs + g.drawMs;
	if (total > m_fPeakMs)
	{
		m_fPeakMs = total;
		m_iPeakAge = 0;
	}
	else if (m_iPeakAge < 180)
		++m_iPeakAge;
	else
		m_fPeakMs = total;

	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.BeginUI();
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SHADERMANAGER.CommitChanges();
	}

	const float x = 16.f;
	const float y = 36.f;
	const float w = 640.f;
	const float h = 430.f;
	DrawQuad(x, y, x + w, y + h, COL_BG);
	DrawQuad(x, y, x + w, y + 26, COL_HDR);
	DrawBorder(x, y, x + w, y + h, COL_BORDER);

	auto Draw = [&](CGraphicTextInstance* pf, const char* text, DWORD col, float lineY)
	{
		pf->SetColor(((col >> 16) & 0xFF) / 255.f, ((col >> 8) & 0xFF) / 255.f, (col & 0xFF) / 255.f);
		pf->SetValue(text);
		pf->Update();
		pf->SetPosition(x + 10.f, y + lineY);
		pf->Render();
	};

	char sz[240];
	float ly = 6.f;
	Draw(m_pFont, "GRASS GPU  [F10]  log=grass_debug.txt   Alt+F8 player  Shift+F8 mob", COL_TITLE, ly);
	ly = 32.f;

	const char* mapName = g.mapName[0] ? g.mapName : "-";
	sprintf_s(sz, "map=%s  cfg=%d  shader=%d  iarba=%d  gfx=%d  wind=%d",
		mapName, g.mapInConfig, g.shaderBound, g.renderGrass, g.graphicsLevel, g.wind);
	Draw(m_pFontSmall, sz, COL_VALUE, ly); ly += 15.f;

	if (g.skip[0])
	{
		sprintf_s(sz, "SKIP: %s", g.skip);
		Draw(m_pFontSmall, sz, COL_BAD, ly); ly += 15.f;
	}
	else
	{
		Draw(m_pFontSmall, g.didRefill ? "REFILL this frame (moved / empty)" : "steady frame (no placement)",
			g.didRefill ? COL_WARN : COL_OK, ly); ly += 15.f;
	}

	sprintf_s(sz, "STORED %u   IN DRAW %u   clip distanta in VS   cap %u",
		g.stored, g.visible, g.maxStored);
	Draw(m_pFontSmall, sz, g.visible > 6000 ? COL_WARN : COL_VALUE, ly); ly += 15.f;

	sprintf_s(sz, "TEX %u   DRAWS %u   MAP fails %u   GPU buffer %u",
		g.texBatches, g.draws, g.mapFails, g.instCap);
	Draw(m_pFontSmall, sz, g.draws > 6 ? COL_WARN : COL_OK, ly); ly += 15.f;

	Draw(m_pFontSmall, g.gpuResident ? "GPU RESIDENT  upload doar la refill / mutare" : "GPU UPLOAD  frame asta (refill)",
		g.gpuResident ? COL_OK : COL_WARN, ly); ly += 15.f;

	sprintf_s(sz, "TRIS %u   upload %.1f KB   (4 tris / blade, 2 crossed cards)",
		g.tris, g.uploadBytes / 1024.f);
	Draw(m_pFontSmall, sz, COL_LABEL, ly); ly += 15.f;

	sprintf_s(sz, "density %.2f   radius %.0f   near %.0f",
		g.density, g.radius, g.nearRadius);
	Draw(m_pFontSmall, sz, COL_DIM, ly); ly += 18.f;

	Draw(m_pFontSmall, "CPU ms this frame", COL_TITLE, ly); ly += 14.f;
	sprintf_s(sz, "  place %6.2f   cull %6.2f   upload %6.2f   draw %6.2f",
		g.placeMs, g.cullMs, g.uploadMs, g.drawMs);
	Draw(m_pFontSmall, sz, COL_CPU, ly); ly += 14.f;

	const float budget = 16.6f;
	const float pct = (total / budget) * 100.f;
	DWORD totalCol = COL_OK;
	if (total > 5.f) totalCol = COL_BAD;
	else if (total > 1.5f) totalCol = COL_WARN;
	sprintf_s(sz, "  TOTAL %6.2f   peak %6.2f   = %.1f%% of 16.6ms (60 fps)",
		total, m_fPeakMs, pct);
	Draw(m_pFontSmall, sz, totalCol, ly); ly += 16.f;

	sprintf_s(sz, "last refill %.2f ms   attempts %u  keep %u  far-drop %u",
		g.lastRefillMs, g.placeAttempts, g.placeKeep, g.placeFar);
	Draw(m_pFontSmall, sz, g.lastRefillMs > 4.f ? COL_BAD : COL_LABEL, ly); ly += 14.f;

	sprintf_s(sz, "reject  water %u  block %u  noTerr %u  notGrass %u",
		g.placeWater, g.placeBlock, g.placeNoTerrain, g.placeNotGrass);
	Draw(m_pFontSmall, sz, COL_DIM, ly); ly += 14.f;

	sprintf_s(sz, "        noRule %u  noConfig %u  texFail %u",
		g.placeNoRule, g.placeNoConfig, g.placeNoGpuTex);
	Draw(m_pFontSmall, sz, (g.placeNoConfig > 0 && g.placeKeep == 0) ? COL_BAD : COL_DIM, ly); ly += 16.f;

	Draw(m_pFontSmall, "batches (one draw per 4096 blades / texture)", COL_TITLE, ly); ly += 14.f;
	const unsigned nShow = g.texBatches < (unsigned)GRASS_GPU_DBG_BATCHES ? g.texBatches : (unsigned)GRASS_GPU_DBG_BATCHES;
	if (nShow == 0)
	{
		Draw(m_pFontSmall, "  (none)", COL_DIM, ly); ly += 14.f;
	}
	for (unsigned i = 0; i < nShow; ++i)
	{
		sprintf_s(sz, "  #%u  %dx%d  inst %u  draws %u",
			i, g.batchW[i], g.batchH[i], g.batchInst[i], g.batchDraws[i]);
		Draw(m_pFontSmall, sz, g.batchDraws[i] > 1 ? COL_WARN : COL_VALUE, ly); ly += 13.f;
	}
	if (g.texBatches > nShow)
	{
		sprintf_s(sz, "  +%u textures not listed", g.texBatches - nShow);
		Draw(m_pFontSmall, sz, COL_DIM, ly); ly += 13.f;
	}

	Draw(m_pFontSmall, "steady = doar draw. place+upload doar cand te misti.", COL_DIM, ly);

#ifdef ENABLE_FIX_MOBS_LAG
	CGraphicTextInstance::FlushUiFontBatch();
#endif
}

#endif
