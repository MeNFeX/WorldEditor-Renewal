#pragma once

#ifdef ENABLE_DEBUG_OVERLAY

#include "../EterBase/Singleton.h"

class CGraphicTextInstance;

// F10: grass GPU cost (draws, batches, CPU place/cull/upload) + grass_debug.txt.
// Alt+F8 = player trace. Shift+F8 = mob trace. Ctrl+Shift+F8 = grass (legacy).
class CGrassDebugOverlay : public CSingleton<CGrassDebugOverlay>
{
public:
	CGrassDebugOverlay();
	~CGrassDebugOverlay();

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
	float m_fPeakMs;
	int m_iPeakAge;
	CGraphicTextInstance* m_pFont;
	CGraphicTextInstance* m_pFontSmall;
};

#endif
