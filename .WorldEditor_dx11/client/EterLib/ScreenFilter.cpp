#include "StdAfx.h"
#include "ScreenFilter.h"
#include "StateManager.h"

void CScreenFilter::Render()
{
	if (!m_bEnable)
		return;

	STATEMANAGER.SaveTransform(MATRIX_PROJECTION, &ms_matIdentity);
	STATEMANAGER.SaveTransform(MATRIX_VIEW, &ms_matIdentity);
 	STATEMANAGER.SetMatrix(MATRIX_WORLD, &ms_matIdentity);
	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, TRUE);
	STATEMANAGER.SavePipelineState(PSTATE_SRCBLEND, m_bySrcType);
	STATEMANAGER.SavePipelineState(PSTATE_DESTBLEND, m_byDestType);

	SetOrtho2D(CScreen::ms_iWidth, CScreen::ms_iHeight, 400.0f);
	SetDiffuseColor(m_Color.r, m_Color.g, m_Color.b, m_Color.a);
	RenderBar2d(0, 0, CScreen::ms_iWidth, CScreen::ms_iHeight);

	STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);
	STATEMANAGER.RestorePipelineState(PSTATE_SRCBLEND);
	STATEMANAGER.RestorePipelineState(PSTATE_DESTBLEND);
 	STATEMANAGER.RestoreTransform(MATRIX_VIEW);
	STATEMANAGER.RestoreTransform(MATRIX_PROJECTION);
}

void CScreenFilter::SetEnable(BOOL /*bFlag*/)
{
	m_bEnable = FALSE;
}

void CScreenFilter::SetBlendType(BYTE bySrcType, BYTE byDestType)
{
	m_bySrcType = bySrcType;
	m_byDestType = byDestType;
}
void CScreenFilter::SetColor(const Color & c_rColor)
{
	m_Color = c_rColor;
}

CScreenFilter::CScreenFilter()
{
	m_bEnable = FALSE;
	m_bySrcType = BLEND_SRCALPHA;
	m_byDestType = BLEND_INVSRCALPHA;
	m_Color = Color(0.0f, 0.0f, 0.0f, 0.0f);
}
CScreenFilter::~CScreenFilter()
{
}
