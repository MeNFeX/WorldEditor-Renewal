#include "StdAfx.h"

#if defined(ENABLE_DEBUG_OVERLAY) && (defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION))

#include "WaterDebugOverlay.h"
#include "../GameLib/WaterDebug.h"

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
	static const DWORD COL_BG = 0xF0101818;
	static const DWORD COL_HDR = 0xF0142830;
	static const DWORD COL_BORDER = 0xFF3A8AAA;
	static const DWORD COL_TITLE = 0xFF66DDFF;
	static const DWORD COL_LABEL = 0xFFB0C0D0;
	static const DWORD COL_VALUE = 0xFFE8E8F0;
	static const DWORD COL_WARN = 0xFFFFCC44;
	static const DWORD COL_OK = 0xFF60E080;
	static const DWORD COL_BAD = 0xFFFF6060;
	static const DWORD COL_DIM = 0xFF808890;
}

CWaterDebugOverlay gs_WaterDebugOverlay;

CWaterDebugOverlay::CWaterDebugOverlay()
	: m_bInitialized(false)
	, m_pFont(nullptr)
	, m_pFontSmall(nullptr)
{
}

CWaterDebugOverlay::~CWaterDebugOverlay()
{
	Destroy();
}

void CWaterDebugOverlay::Initialize()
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

void CWaterDebugOverlay::Destroy()
{
	if (m_pFont) { CGraphicTextInstance::Delete(m_pFont); m_pFont = nullptr; }
	if (m_pFontSmall) { CGraphicTextInstance::Delete(m_pFontSmall); m_pFontSmall = nullptr; }
	m_bInitialized = false;
}

bool CWaterDebugOverlay::IsEnabled() const
{
	return WaterDebugIsOverlay();
}

void CWaterDebugOverlay::DrawQuad(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderBar2d(x1, y1, x2, y2);
}

void CWaterDebugOverlay::DrawBorder(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderLine2d(x1, y1, x2, y1);
	CPythonGraphic::Instance().RenderLine2d(x2, y1, x2, y2);
	CPythonGraphic::Instance().RenderLine2d(x2, y2, x1, y2);
	CPythonGraphic::Instance().RenderLine2d(x1, y2, x1, y1);
}

void CWaterDebugOverlay::Render()
{
	if (!WaterDebugIsOverlay())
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

	const SWaterDebugSnapshot& s = WaterDebugGetSnapshot();
	const float x = 16.0f;
	const float y0 = 350.0f;
	const float w = 440.0f;
	const float h = 220.0f;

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

	sprintf_s(sz, "WATER DEBUG  [F8]  Ctrl+F8 = cycle mode");
	DrawLine(m_pFont, sz, COL_TITLE, 20.0f);
	ly = 32.0f;

	sprintf_s(sz, "Mode: %s  log=water_debug.txt", WaterDebugModeName(s.mode));
	DrawLine(m_pFontSmall, sz, COL_WARN, 15.0f);

	sprintf_s(sz, "gfx=%d waterQ=%d reflectEn=%.2f shaderEn=%.2f",
		s.graphicsLevel, s.graphicsWaterLevel, s.fReflectEnable, s.fWaterShaderEnable);
	DrawLine(m_pFontSmall, sz, COL_VALUE, 15.0f);

	sprintf_s(sz, "waterZ=%.1f clipZ=%.1f opacity=%.2f patches=%d",
		s.waterLevel, s.clipZ, s.waterOpacity, s.waterPatches);
	DrawLine(m_pFontSmall, sz, COL_LABEL, 15.0f);

	sprintf_s(sz, "reflectPass=%d reflectSRV=%d bound=%d",
		s.reflectPassThisFrame, s.reflectSRV, s.bReflectBound);
	DrawLine(m_pFontSmall, sz, s.bReflectBound ? COL_OK : COL_BAD, 15.0f);

	sprintf_s(sz, "CSM SRV local=%d big=%d  foam=%d normal=%d",
		s.shadowLocal, s.shadowBig, s.foamSRV, s.normalSRV);
	DrawLine(m_pFontSmall, sz, COL_DIM, 15.0f);

	DrawLine(m_pFontSmall, "Modes: AUTO / WSM_NO_REFLECT / WSM_PLANAR / SHOW_UV / SHOW_RAW", COL_DIM, 15.0f);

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
