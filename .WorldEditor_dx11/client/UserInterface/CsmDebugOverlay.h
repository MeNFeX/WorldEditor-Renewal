#pragma once

#ifdef ENABLE_DEBUG_OVERLAY

#include "../EterBase/Singleton.h"

class CGraphicTextInstance;

// F7 = CSM overlay | Ctrl+F7 = cycle receive viz
class CCsmDebugOverlay : public CSingleton<CCsmDebugOverlay>
{
public:
	CCsmDebugOverlay();
	~CCsmDebugOverlay();

	void Initialize();
	void Destroy();
	void Render();

	bool IsEnabled() const;

private:
	void DrawQuad(float x1, float y1, float x2, float y2, DWORD color);
	void DrawBorder(float x1, float y1, float x2, float y2, DWORD color);

	bool m_bInitialized;
	CGraphicTextInstance* m_pFont;
	CGraphicTextInstance* m_pFontSmall;
};

#endif
