#pragma once

#ifdef ENABLE_DEBUG_OVERLAY

#include "../EterBase/Singleton.h"

class CGraphicTextInstance;

// F10: UI perf overlay + logs/ui_trace.txt
class CUiTraceDebug : public CSingleton<CUiTraceDebug>
{
public:
	CUiTraceDebug();
	~CUiTraceDebug();

	void Initialize();
	void Destroy();
	void Toggle();
	void Render();

	bool IsEnabled() const { return m_bEnabled; }

private:
	void DrawQuad(float x1, float y1, float x2, float y2, DWORD color);
	void DrawBorder(float x1, float y1, float x2, float y2, DWORD color);

	bool m_bInitialized;
	bool m_bEnabled;
	float m_fPosX, m_fPosY;
	float m_fPanelWidth, m_fPanelHeight;
	CGraphicTextInstance* m_pFont;
	CGraphicTextInstance* m_pFontSmall;
};

#endif
