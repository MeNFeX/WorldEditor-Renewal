#pragma once

#if defined(ENABLE_DEBUG_OVERLAY) && (defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION))

#include "../EterBase/Singleton.h"

class CGraphicTextInstance;

// F8 = water overlay | Ctrl+F8 = cycle water mode
class CWaterDebugOverlay : public CSingleton<CWaterDebugOverlay>
{
public:
	CWaterDebugOverlay();
	~CWaterDebugOverlay();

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
