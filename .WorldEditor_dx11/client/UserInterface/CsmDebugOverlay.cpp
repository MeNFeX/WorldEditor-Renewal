#include "StdAfx.h"

#ifdef ENABLE_DEBUG_OVERLAY

#include "CsmDebugOverlay.h"
#include "../GameLib/CsmDebug.h"

#include "../eterLib/GrpTextInstance.h"
#include "../eterLib/GrpText.h"
#include "../eterLib/ResourceManager.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/StateManager.h"
#include "../eterPythonLib/PythonGraphic.h"

#include <cstdio>
#include <cstring>

namespace
{
	static const DWORD COL_BG = 0xF0101018;
	static const DWORD COL_HDR = 0xF0181428;
	static const DWORD COL_BORDER = 0xFF8A4A3A;
	static const DWORD COL_TITLE = 0xFFFFAA66;
	static const DWORD COL_LABEL = 0xFFB0C0D0;
	static const DWORD COL_VALUE = 0xFFE8E8F0;
	static const DWORD COL_WARN = 0xFFFFCC44;
	static const DWORD COL_BAD = 0xFFFF6060;
	static const DWORD COL_DIM = 0xFF808890;
	static const DWORD COL_RED = 0xFFFF6060;
	static const DWORD COL_GREEN = 0xFF60E080;
	static const DWORD COL_MAGENTA = 0xFFFF60FF;
	static const DWORD COL_BLUE = 0xFF6090FF;
	static const DWORD COL_YELLOW = 0xFFFFFF60;
}

CCsmDebugOverlay gs_CsmDebugOverlay;

CCsmDebugOverlay::CCsmDebugOverlay()
	: m_bInitialized(false)
	, m_pFont(nullptr)
	, m_pFontSmall(nullptr)
{
}

CCsmDebugOverlay::~CCsmDebugOverlay()
{
	Destroy();
}

void CCsmDebugOverlay::Initialize()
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

void CCsmDebugOverlay::Destroy()
{
	if (m_pFont) { CGraphicTextInstance::Delete(m_pFont); m_pFont = nullptr; }
	if (m_pFontSmall) { CGraphicTextInstance::Delete(m_pFontSmall); m_pFontSmall = nullptr; }
	m_bInitialized = false;
}

bool CCsmDebugOverlay::IsEnabled() const
{
	return CsmDebugIsOverlay();
}

void CCsmDebugOverlay::DrawQuad(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderBar2d(x1, y1, x2, y2);
}

void CCsmDebugOverlay::DrawBorder(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderLine2d(x1, y1, x2, y1);
	CPythonGraphic::Instance().RenderLine2d(x2, y1, x2, y2);
	CPythonGraphic::Instance().RenderLine2d(x2, y2, x1, y2);
	CPythonGraphic::Instance().RenderLine2d(x1, y2, x1, y1);
}

void CCsmDebugOverlay::Render()
{
	if (!CsmDebugIsOverlay())
		return;
	if (!m_bInitialized)
		Initialize();
	if (!m_bInitialized || !m_pFont || !m_pFontSmall)
		return;

	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.BeginUI();
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SHADERMANAGER.CommitChanges();
	}

	const SCsmDebugSnapshot& s = CsmDebugGetSnapshot();
	const float x = 16.0f;
	const float y0 = 36.0f;
	const float w = 470.0f;
	const float h = 300.0f;

	DrawQuad(x, y0, x + w, y0 + h, COL_BG);
	DrawQuad(x, y0, x + w, y0 + 26.0f, COL_HDR);
	DrawBorder(x, y0, x + w, y0 + h, COL_BORDER);

	char sz[256];
	float ly = 6.0f;

	auto DrawLine = [&](CGraphicTextInstance* font, const char* text, DWORD col, float step)
	{
		font->SetColor(((col >> 16) & 0xFF) / 255.f, ((col >> 8) & 0xFF) / 255.f, (col & 0xFF) / 255.f);
		font->SetValue(text);
		font->Update();
		font->SetPosition(x + 10.0f, y0 + ly);
		font->Render();
		ly += step;
	};

	sprintf_s(sz, "CSM DEBUG  [F7]  Ctrl+F7 = cycle viz");
	DrawLine(m_pFont, sz, COL_TITLE, 20.0f);
	ly = 32.0f;

	sprintf_s(sz, "Viz: %s  log=csm_debug.txt", CsmDebugModeName(s.mode));
	DrawLine(m_pFontSmall, sz, (s.mode != 0) ? COL_WARN : COL_DIM, 15.0f);

	sprintf_s(sz, "shType=%d level=%d range=%.2f opac=%.1f sunStep=%d",
		s.shadowType, s.shadowLevel, s.shadowRange, s.shadowOpacity, s.sunStepped ? 1 : 0);
	DrawLine(m_pFontSmall, sz, COL_VALUE, 15.0f);

	sprintf_s(sz, "Cam dist=%.0f pitch=%.1f fov=%.0f",
		s.camDistance, s.camPitch, s.fov);
	DrawLine(m_pFontSmall, sz, COL_LABEL, 15.0f);

	sprintf_s(sz, "Anchor (%.0f, %.0f, %.0f)  sun=(%.2f,%.2f,%.2f)",
		s.anchorX, s.anchorY, s.anchorZ, s.sunDirX, s.sunDirY, s.sunDirZ);
	DrawLine(m_pFontSmall, sz, COL_DIM, 15.0f);

	sprintf_s(sz, "Splits: %.0f / %.0f / %.0f / %.0f",
		s.splits[0], s.splits[1], s.splits[2], s.splits[3]);
	DrawLine(m_pFontSmall, sz, COL_DIM, 15.0f);

	static const char* kNames[4] = { "C0 Local", "C1 Mid  ", "C2 Far  ", "C3 Big  " };
	static const DWORD kCols[4] = { COL_RED, COL_GREEN, COL_MAGENTA, COL_BLUE };
	for (int i = 0; i < 4; ++i)
	{
		const char* st = "!";
		DWORD col = COL_BAD;
		if (i >= s.cascadeCount)
		{
			st = "off";
			col = COL_DIM;
		}
		else if (s.cascadeAmortized[i])
		{
			st = "AMORT";
			col = COL_WARN;
		}
		else if (s.cascadeValid[i])
		{
			st = s.cascadeLightReuse[i] ? "reuse" : "draw";
			col = kCols[i];
		}
		else
		{
			st = "inv";
			col = COL_BAD;
		}
		sprintf_s(sz, "%s  map=%4u  base=%6.0f  ortho=%6.0f  %s",
			kNames[i], (unsigned)s.cascadeMapSize[i], s.cascadeBase[i], s.cascadeOrtho[i], st);
		DrawLine(m_pFontSmall, sz, col, 15.0f);
	}

	DrawLine(m_pFontSmall, "Coverage: red=C0 green=C1 mag=C2 blue=C3 yellow=UV rim", COL_YELLOW, 15.0f);

	if (s.lastEvent[0])
	{
		sprintf_s(sz, "Note: %s", s.lastEvent);
		DrawLine(m_pFontSmall, sz, COL_WARN, 15.0f);
	}

#ifdef ENABLE_FIX_MOBS_LAG
	CGraphicTextInstance::FlushUiFontBatch();
#endif
}

#endif
