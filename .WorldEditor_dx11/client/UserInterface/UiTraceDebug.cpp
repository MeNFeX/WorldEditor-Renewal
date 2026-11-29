#include "StdAfx.h"

#ifdef ENABLE_DEBUG_OVERLAY

#include "UiTraceDebug.h"
#include "../EterPythonLib/UiPerfDiag.h"
#include "../EterLib/ResourceManager.h"
#include "../EterLib/StateManager.h"

#include "../eterLib/ShaderManager.h"
#include "../eterLib/GrpTextInstance.h"
#include "../eterLib/GrpText.h"
#include "../eterPythonLib/PythonGraphic.h"

#include <cstdio>
#include <cstring>

namespace
{
	static const DWORD COL_BG = 0xF0101018;
	static const DWORD COL_HDR = 0xF0181828;
	static const DWORD COL_BORDER = 0xFF3A4A6A;
	static const DWORD COL_TITLE = 0xFFFFCC66;
	static const DWORD COL_LABEL = 0xFFB0C0D0;
	static const DWORD COL_VALUE = 0xFFE8E8F0;
	static const DWORD COL_OK = 0xFF60E080;
	static const DWORD COL_WARN = 0xFFFFCC44;
	static const DWORD COL_BAD = 0xFFFF6060;
	static const DWORD COL_DIM = 0xFF808890;
	static const DWORD COL_CPU = 0xFFFFAA66;
}

CUiTraceDebug gs_UiTraceDebug;

CUiTraceDebug::CUiTraceDebug()
	: m_bInitialized(false)
	, m_bEnabled(false)
	, m_fPosX(40.0f), m_fPosY(40.0f)
	, m_fPanelWidth(480.0f), m_fPanelHeight(440.0f)
	, m_pFont(nullptr), m_pFontSmall(nullptr)
{
}

CUiTraceDebug::~CUiTraceDebug()
{
	Destroy();
}

void CUiTraceDebug::Initialize()
{
	if (m_bInitialized)
		return;
	CGraphicText* pFontRes = NULL;
	static const char* kFonts[] = { "Tahoma:16b.fnt", "Tahoma:12.fnt", "Tahoma:14.fnt" };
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
	m_pFontSmall->SetColor(0.85f, 0.9f, 0.95f);
	m_bInitialized = true;
}

void CUiTraceDebug::Destroy()
{
	if (m_bEnabled)
	{
		UiPerfDiag::SetEnabled(false);
		m_bEnabled = false;
	}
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

void CUiTraceDebug::Toggle()
{
	if (!m_bInitialized)
		Initialize();
	m_bEnabled = !m_bEnabled;
	UiPerfDiag::SetEnabled(m_bEnabled);
}

void CUiTraceDebug::DrawQuad(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderBar2d(x1, y1, x2, y2);
}

void CUiTraceDebug::DrawBorder(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderLine2d(x1, y1, x2, y1);
	CPythonGraphic::Instance().RenderLine2d(x2, y1, x2, y2);
	CPythonGraphic::Instance().RenderLine2d(x2, y2, x1, y2);
	CPythonGraphic::Instance().RenderLine2d(x1, y2, x1, y1);
}

void CUiTraceDebug::Render()
{
	if (!m_bEnabled || !m_bInitialized)
		return;

	if (!m_pFont || !m_pFontSmall)
		return;

	SHADERMANAGER.BeginUI();

	const float x = m_fPosX;
	const float y = m_fPosY;
	const float w = m_fPanelWidth;
	const float h = m_fPanelHeight;

	DrawQuad(x, y, x + w, y + h, COL_BG);
	DrawQuad(x, y, x + w, y + 28, COL_HDR);
	DrawBorder(x, y, x + w, y + h, COL_BORDER);

	auto Draw = [&](CGraphicTextInstance* pf, const char* text, DWORD col, float lineY)
	{
		const float r = ((col >> 16) & 0xFF) / 255.f;
		const float g = ((col >> 8) & 0xFF) / 255.f;
		const float b = (col & 0xFF) / 255.f;
		pf->SetColor(r, g, b);
		pf->SetValue(text);
		pf->Update();
		pf->SetPosition(x + 10.f, y + lineY);
		pf->Render();
	};

	const UiPerfDiag::SFrameStats& st = UiPerfDiag::GetDisplayStats();
	char sz[192];
	float ly = 8.f;

	Draw(m_pFont, "UI TRACE  (F10)  → logs/ui_trace.txt", COL_TITLE, ly);
	ly = 36.f;

	sprintf_s(sz, "CPU  Update %.2f ms   Render %.2f ms   sum %.2f",
		st.msUpdate, st.msRender, st.msUpdate + st.msRender);
	Draw(m_pFontSmall, sz, COL_CPU, ly); ly += 16.f;

	sprintf_s(sz, "UPDATE visit=%u  skipHidden=%u  pyCall=%u  pySkip=%u",
		st.updateVisit, st.updateSkipHidden, st.updatePythonCall, st.updatePythonSkip);
	Draw(m_pFontSmall, sz, COL_LABEL, ly); ly += 15.f;

	sprintf_s(sz, "RENDER visit=%u  skipHidden=%u  pyCall=%u  pySkip=%u",
		st.renderVisit, st.renderSkipHidden, st.renderPythonCall, st.renderPythonSkip);
	Draw(m_pFontSmall, sz, COL_LABEL, ly); ly += 18.f;

	Draw(m_pFontSmall, "LEAF draws (per frame):", COL_TITLE, ly); ly += 15.f;
	sprintf_s(sz, "  Image=%u  ExpImage=%u  Text=%u  Button=%u",
		st.leaf[UiPerfDiag::LEAF_IMAGE], st.leaf[UiPerfDiag::LEAF_EXPANDED_IMAGE],
		st.leaf[UiPerfDiag::LEAF_TEXT], st.leaf[UiPerfDiag::LEAF_BUTTON]);
	Draw(m_pFontSmall, sz, COL_VALUE, ly); ly += 15.f;
	sprintf_s(sz, "  Ani=%u  Slot=%u  Other=%u   TOTAL=%u",
		st.leaf[UiPerfDiag::LEAF_ANI_IMAGE], st.leaf[UiPerfDiag::LEAF_SLOT],
		st.leaf[UiPerfDiag::LEAF_OTHER], st.leafTotal);
	Draw(m_pFontSmall, sz,
		st.leafTotal > 100 ? COL_WARN : COL_OK, ly); ly += 18.f;

	Draw(m_pFontSmall, "TOP leaf names (batch candidates):", COL_TITLE, ly); ly += 15.f;
	if (st.topCount == 0)
	{
		Draw(m_pFontSmall, "  (no data yet — wait 1 frame)", COL_DIM, ly); ly += 15.f;
	}
	else
	{
		for (unsigned i = 0; i < st.topCount && i < 12; ++i)
		{
			sprintf_s(sz, "  %2u. %-28s %u", i + 1, st.top[i].szName, st.top[i].count);
			Draw(m_pFontSmall, sz, st.top[i].count >= 8 ? COL_WARN : COL_VALUE, ly);
			ly += 14.f;
		}
	}

	ly += 6.f;
	Draw(m_pFontSmall, "Hints: many same name → batch that image.", COL_DIM, ly); ly += 14.f;
	Draw(m_pFontSmall, "High Text → dirty-only Update. High pyCall → more cache.", COL_DIM, ly); ly += 14.f;
	Draw(m_pFontSmall, "F10 off when measuring FPS (overlay costs).", COL_DIM, ly);
}

#endif // ENABLE_DEBUG_OVERLAY
