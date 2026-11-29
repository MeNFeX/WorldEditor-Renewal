#include "StdAfx.h"
#include "GrpText.h"
#include "GrpDIB.h"
#include "ShaderManager.h"
#include "../eterBase/Stl.h"
#include "../eterBase/Timer.h"
#include "../eterBase/ClientDebugFiles.h"

#include "Util.h"
#include <algorithm>
#include <cmath>

#pragma comment(lib, "dwrite.lib")

#ifdef ENABLE_FIX_MOBS_LAG
extern std::vector<CGraphicFontTexture*> s_fontTextureList;
#endif

#ifdef ENABLE_UI_SCALE
float CGraphicFontTexture::ms_fDefaultRasterScale = 1.0f;
DWORD CGraphicFontTexture::ms_dwAtlasGeneration = 0;
#endif

CGraphicFontTexture::CGraphicFontTexture()
{
#ifdef ENABLE_UI_SCALE
	m_fRasterScale = 0.0f;
#endif
	Initialize();
#ifdef ENABLE_FIX_MOBS_LAG
	s_fontTextureList.push_back(this);
#endif
}

CGraphicFontTexture::~CGraphicFontTexture()
{
#ifdef ENABLE_FIX_MOBS_LAG
	std::vector<CGraphicFontTexture*>::iterator it = std::find(s_fontTextureList.begin(), s_fontTextureList.end(), this);
	if (it != s_fontTextureList.end())
		s_fontTextureList.erase(it);
#endif
	Destroy();
}

void CGraphicFontTexture::Initialize()
{
	CGraphicTexture::Initialize();
	m_pDWriteFactory = NULL;
	m_pGdiInterop = NULL;
	m_hFont = NULL;
	m_hFontOld = NULL;
	m_bBold = false;
	m_atlasWidth = 0;
	m_atlasHeight = 0;
	m_isDirty = false;
	m_bItalic = false;
	m_fontSize = 0;
	memset(m_fontName, 0, sizeof(m_fontName));
}

bool CGraphicFontTexture::IsEmpty() const
{
	return m_fontMap.empty();
}

void CGraphicFontTexture::Destroy()
{
	HDC hDC = m_dib.GetDCHandle();
	if (hDC && m_hFontOld)
		SelectObject(hDC, m_hFontOld);

	m_dib.Destroy();

	m_pSRV = NULL;
	CGraphicTexture::Destroy();
	stl_wipe(m_pFontTextureVector);
	m_charInfoMap.clear();

	for (TFontMap::iterator i = m_fontMap.begin(); i != m_fontMap.end(); ++i)
	{
		if (i->second)
			DeleteObject((HGDIOBJ)i->second);
	}
	m_fontMap.clear();

	for (auto& pair : m_fontFaceMap)
	{
		if (pair.second.pFace)
			pair.second.pFace->Release();
	}
	m_fontFaceMap.clear();

	if (m_pGdiInterop)
	{
		m_pGdiInterop->Release();
		m_pGdiInterop = NULL;
	}

	if (m_pDWriteFactory)
	{
		m_pDWriteFactory->Release();
		m_pDWriteFactory = NULL;
	}

	m_atlasBuffer.clear();

	Initialize();
}

bool CGraphicFontTexture::CreateDeviceObjects()
{
	return true;
}

void CGraphicFontTexture::DestroyDeviceObjects()
{
}

bool CGraphicFontTexture::Create(const char* c_szFontName, int fontSize, bool bItalic)
{
	return Create(c_szFontName, fontSize, bItalic, false);
}

bool CGraphicFontTexture::Create(const char* c_szFontName, int fontSize, bool bItalic, bool bBold)
{
#ifdef ENABLE_UI_SCALE
	float fSavedRaster = m_fRasterScale;
	if (fSavedRaster <= 0.0f)
		fSavedRaster = ms_fDefaultRasterScale;
	if (fSavedRaster <= 0.0f)
		fSavedRaster = 1.0f;
#endif

	Destroy();

#ifdef ENABLE_UI_SCALE
	m_fRasterScale = fSavedRaster;
#endif

	strncpy(m_fontName, c_szFontName, sizeof(m_fontName)-1);
	m_fontSize	= fontSize;
	m_bItalic	= bItalic;
	m_bBold		= bBold;

	m_x = 0;
	m_y = 0;
	m_step = 0;

	DWORD width = 256,height = 256;
	if (GetMaxTextureWidth() > 1024)
		width = 1024;
	else if (GetMaxTextureWidth() > 512)
		width = 512;
	if (GetMaxTextureHeight() > 1024)
		height = 1024;
	else if (GetMaxTextureHeight() > 512)
		height = 512;

#ifdef ENABLE_UI_SCALE
	{
		float fRaster = m_fRasterScale;
		if (fRaster <= 0.0f)
			fRaster = ms_fDefaultRasterScale;
		if (fRaster <= 0.0f)
			fRaster = 1.0f;
		width = (DWORD)floorf((float)width * fRaster + 0.5f);
		height = (DWORD)floorf((float)height * fRaster + 0.5f);
		if (width < 64)
			width = 64;
		if (height < 64)
			height = 64;
	}
#endif

	if (!m_dib.Create(ms_hDC, width, height))
		return false;

	if (void* pDib = m_dib.GetPointer())
		memset(pDib, 0, width * height * sizeof(DWORD));

	m_atlasWidth = (int)width;
	m_atlasHeight = (int)height;
	m_atlasBuffer.resize(width * height, 0);

	HDC hDC = m_dib.GetDCHandle();
	m_hFont = GetFont(GetDefaultCodePage());
	if (!m_hFont)
		return false;

	m_hFontOld = (HFONT)SelectObject(hDC, m_hFont);
	SetTextColor(hDC, RGB(255, 255, 255));
	SetBkColor(hDC, 0);

	if (!AppendTexture())
		return false;

	return true;
}

CGraphicFontTexture::SFontFaceData* CGraphicFontTexture::GetFontFaceData(WORD codePage)
{
	auto it = m_fontFaceMap.find(codePage);
	if (it != m_fontFaceMap.end())
		return &it->second;

	// Build LOGFONTW (DirectWrite requires wide-char version)
	LOGFONTW logFont;
	memset(&logFont, 0, sizeof(LOGFONTW));

#ifdef ENABLE_UI_SCALE
	{
		float fRaster = m_fRasterScale;
		if (fRaster <= 0.0f)
			fRaster = ms_fDefaultRasterScale;
		if (fRaster <= 0.0f)
			fRaster = 1.0f;
		LONG scaledHeight = (LONG)floorf((float)m_fontSize * fRaster + 0.5f);
		if (scaledHeight < 1)
			scaledHeight = 1;
		logFont.lfHeight = scaledHeight;
	}
#else
	logFont.lfHeight			= m_fontSize;
#endif
	logFont.lfEscapement		= 0;
	logFont.lfOrientation		= 0;
	logFont.lfWeight			= FW_NORMAL;
	logFont.lfItalic			= (BYTE) m_bItalic;
	logFont.lfUnderline			= FALSE;
	logFont.lfStrikeOut			= FALSE;
	logFont.lfCharSet			= GetCharsetFromCodePage(codePage);
	logFont.lfOutPrecision		= OUT_DEFAULT_PRECIS;
	logFont.lfClipPrecision		= CLIP_DEFAULT_PRECIS;
	logFont.lfQuality			= ANTIALIASED_QUALITY;
	logFont.lfPitchAndFamily	= DEFAULT_PITCH;
	MultiByteToWideChar(CP_ACP, 0, m_fontName, -1, logFont.lfFaceName, LF_FACESIZE);

	IDWriteFont* pFont = NULL;
	HRESULT hr = m_pGdiInterop->CreateFontFromLOGFONT(&logFont, &pFont);
	if (FAILED(hr) || !pFont)
		return NULL;

	IDWriteFontFace* pFace = NULL;
	hr = pFont->CreateFontFace(&pFace);
	pFont->Release();

	if (FAILED(hr) || !pFace)
		return NULL;

	// Compute em size from LOGFONT height
	DWRITE_FONT_METRICS fm;
	pFace->GetMetrics(&fm);

	float fEmSize;
	if (m_fontSize < 0)
	{
		// Negative lfHeight = em height in pixels
		fEmSize = (float)abs(m_fontSize);
	}
	else if (m_fontSize > 0)
	{
		// Positive lfHeight = cell height in pixels
		fEmSize = (float)m_fontSize * (float)fm.designUnitsPerEm / (float)(fm.ascent + fm.descent);
	}
	else
	{
		fEmSize = 12.0f;
	}

	float scale = fEmSize / (float)fm.designUnitsPerEm;

	SFontFaceData data;
	data.pFace = pFace;
	data.fEmSize = fEmSize;
	data.fAscent = fm.ascent * scale;
	data.fCellHeight = ceilf((fm.ascent + fm.descent) * scale);

	auto result = m_fontFaceMap.insert(TFontFaceMap::value_type(codePage, data));
	return &result.first->second;
}

bool CGraphicFontTexture::AppendTexture()
{
	CGraphicImageTexture * pNewTexture = new CGraphicImageTexture;

	if (!pNewTexture->Create(m_dib.GetWidth(), m_dib.GetHeight(), DXGI_FORMAT_B8G8R8A8_UNORM))
	{
		delete pNewTexture;
		return false;
	}

	m_pFontTextureVector.push_back(pNewTexture);
	return true;
}

bool CGraphicFontTexture::UpdateTexture()
{
	if(!m_isDirty)
		return true;

	m_isDirty = false;

	CGraphicImageTexture * pFontTexture = m_pFontTextureVector.back();

	if (!pFontTexture || !ms_pContext)
		return false;

	ID3D11Texture2D* pTex = pFontTexture->GetTexture();
	DWORD* pdwSrc = (DWORD*)m_dib.GetPointer();
	if (!pTex || !pdwSrc)
		return false;

	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.UnbindPixelShaderResources();

	ms_pContext->UpdateSubresource(pTex, 0, nullptr, pdwSrc, m_dib.GetWidth() * sizeof(DWORD), 0);
	return true;
}

static wchar_t NormalizeDiacriticForRenderDX11(wchar_t c)
{
	switch (c)
	{
		case 0x0218: return 0x015E;
		case 0x0219: return 0x015F;
		case 0x021A: return 0x0162;
		case 0x021B: return 0x0163;
		default:     return c;
	}
}

CGraphicFontTexture::TCharacterInfomation* CGraphicFontTexture::GetCharacterInfomation(WORD codePage, wchar_t keyValue)
{
	keyValue = NormalizeDiacriticForRenderDX11(keyValue);
	TCharacterKey code(codePage, keyValue);

	TCharacterInfomationMap::iterator f = m_charInfoMap.find(code);

	if (m_charInfoMap.end() == f)
	{
		return UpdateCharacterInfomation(code);
	}
	else
	{
		return &f->second;
	}
}

HFONT CGraphicFontTexture::GetFont(WORD codePage)
{
	HFONT hFont = NULL;
	TFontMap::iterator i = m_fontMap.find(codePage);

	if (i != m_fontMap.end())
	{
		hFont = i->second;
	}
	else
	{
		LOGFONT logFont;
		memset(&logFont, 0, sizeof(LOGFONT));

#ifdef ENABLE_UI_SCALE
		{
			float fRaster = m_fRasterScale;
			if (fRaster <= 0.0f)
				fRaster = ms_fDefaultRasterScale;
			if (fRaster <= 0.0f)
				fRaster = 1.0f;
			LONG scaledHeight = (LONG)floorf((float)m_fontSize * fRaster + 0.5f);
			if (scaledHeight < 1)
				scaledHeight = 1;
			logFont.lfHeight = scaledHeight;
		}
#else
		logFont.lfHeight = m_fontSize;
#endif
		logFont.lfEscapement = 0;
		logFont.lfOrientation = 0;
		logFont.lfWeight = m_bBold ? FW_BOLD : FW_NORMAL;
		// Do not boost lfWeight with UI raster scale — it made all text look bold.
		logFont.lfItalic = (BYTE)m_bItalic;
		logFont.lfUnderline = FALSE;
		logFont.lfStrikeOut = FALSE;
		logFont.lfCharSet = GetCharsetFromCodePage(codePage);
		logFont.lfOutPrecision = OUT_DEFAULT_PRECIS;
		logFont.lfClipPrecision = CLIP_DEFAULT_PRECIS;
		logFont.lfQuality = NONANTIALIASED_QUALITY;
#ifdef ENABLE_FIX_MOBS_LAG
		logFont.lfPitchAndFamily = VARIABLE_PITCH;
#else
		logFont.lfPitchAndFamily = DEFAULT_PITCH;
#endif
		strcpy(logFont.lfFaceName, m_fontName);

		hFont = CreateFontIndirect(&logFont);
		m_fontMap.insert(TFontMap::value_type(codePage, hFont));
	}

	return hFont;
}

CGraphicFontTexture::TCharacterInfomation* CGraphicFontTexture::UpdateCharacterInfomation(TCharacterKey code)
{
	HDC hDC = m_dib.GetDCHandle();
	if (!hDC)
		return NULL;

	HFONT hFont = GetFont(code.first);
	if (!hFont)
		return NULL;

	SelectObject(hDC, hFont);

	wchar_t keyValue = code.second;
	if (keyValue == 0x08)
		keyValue = L' ';

	ABCFLOAT stABC;
	SIZE size;
	if (!GetTextExtentPoint32W(hDC, &keyValue, 1, &size) || !GetCharABCWidthsFloatW(hDC, keyValue, keyValue, &stABC))
		return NULL;

	TEXTMETRICW tm;
	if (GetTextMetricsW(hDC, &tm) && tm.tmHeight > 0)
		size.cy = tm.tmHeight;

	size.cx = (LONG)stABC.abcfB;
	if (stABC.abcfA > 0.0f)
		size.cx += (LONG)ceilf(stABC.abcfA);
	if (stABC.abcfC > 0.0f)
		size.cx += (LONG)ceilf(stABC.abcfC);
	// Classic Metin2: +1px pad only (extra pad ate thin glyphs like '/' into stubs).
	size.cx += 1;
	if (size.cx < 2)
		size.cx = 2;

	// Draw origin: GDI TextOut x = glyph origin (A bearing starts here).
	LONG iDrawX = m_x;
	if (stABC.abcfA < 0.0f)
	{
		LONG overhang = (LONG)ceilf(-stABC.abcfA);
		size.cx += overhang;
		iDrawX = m_x + overhang;
	}

	LONG lAdvance = (LONG)ceilf(stABC.abcfA + stABC.abcfB + stABC.abcfC);
	if (lAdvance < 1)
		lAdvance = 1;

	int width = m_dib.GetWidth();
	int height = m_dib.GetHeight();
	if (width < 1 || height < 1)
		return NULL;

	if (m_x + size.cx >= (width - 1))
	{
		m_y += (m_step + 1);
		m_step = 0;
		m_x = 0;
		iDrawX = m_x;
		if (stABC.abcfA < 0.0f)
			iDrawX = m_x + (LONG)ceilf(-stABC.abcfA);

		if (m_y + size.cy >= (height - 1))
		{
			if (!UpdateTexture())
				return NULL;

			if (!AppendTexture())
				return NULL;

			if (void* pDib = m_dib.GetPointer())
				memset(pDib, 0, width * height * sizeof(DWORD));
			if (!m_atlasBuffer.empty())
				memset(&m_atlasBuffer[0], 0, m_atlasBuffer.size() * sizeof(DWORD));
			m_y = 0;
		}
	}

	// Classic solid glyph: transparent TextOut (no opaque wipe that can erase thin strokes).
	::SetBkMode(hDC, TRANSPARENT);
	::SetTextColor(hDC, RGB(255, 255, 255));
	TextOutW(hDC, iDrawX, m_y, &keyValue, 1);

	DWORD* pdwDIBData = (DWORD*)m_dib.GetPointer();
	if (!pdwDIBData)
		return NULL;

	DWORD* pdwDIBRow = pdwDIBData + width * m_y + m_x;
	UINT inkCount = 0;
	for (int nChrY = 0; nChrY < size.cy; ++nChrY, pdwDIBRow += width)
	{
		for (int nChrX = 0; nChrX < size.cx; ++nChrX)
		{
			// Any RGB ink (ClearType puts coverage in R/G). Full white alpha.
			if (pdwDIBRow[nChrX] & 0x00ffffff)
			{
				pdwDIBRow[nChrX] = 0xffffffff;
				++inkCount;
			}
			else
				pdwDIBRow[nChrX] = 0;
		}
	}

	// Retry once at classic origin if still empty (never inject a fake vertical bar —
	// that turned '/' into '|' blocks on the EXP gauge).
	if (inkCount == 0 && keyValue > 0x20)
	{
		TextOutW(hDC, m_x, m_y, &keyValue, 1);
		pdwDIBRow = pdwDIBData + width * m_y + m_x;
		for (int nChrY = 0; nChrY < size.cy; ++nChrY, pdwDIBRow += width)
		{
			for (int nChrX = 0; nChrX < size.cx; ++nChrX)
			{
				if (pdwDIBRow[nChrX] & 0x00ffffff)
				{
					pdwDIBRow[nChrX] = 0xffffffff;
					++inkCount;
				}
				else
					pdwDIBRow[nChrX] = 0;
			}
		}
	}

	static DWORD s_lastFontProbe = 0;
	const DWORD nowProbe = ELTimer_GetMSec();
#if AMERIA_DEBUG_FILES()
	if ((keyValue == L'F' || keyValue == L'f' || keyValue == L'1' || keyValue == L'0')
		&& nowProbe - s_lastFontProbe > 2000)
	{
		s_lastFontProbe = nowProbe;
		TraceError("FONTDBG glyph ch='%c' U+%04X ink=%u cell=%dx%d adv=%ld atlas=(%d,%d) idx=%u",
			(keyValue >= 32 && keyValue < 127) ? (char)keyValue : '?',
			(unsigned)keyValue, inkCount, (int)size.cx, (int)size.cy, (long)lAdvance,
			m_x, m_y, (unsigned)m_pFontTextureVector.size());
	}
#else
	(void)s_lastFontProbe;
	(void)nowProbe;
#endif

	// No morphological dilate — with outline it made every glyph look "boldiut".

	float rhwidth = 1.0f / float(width);
	float rhheight = 1.0f / float(height);

	TCharacterInfomation& rNewCharInfo = m_charInfoMap[code];
	rNewCharInfo.index = (short)(m_pFontTextureVector.size() - 1);
#ifdef ENABLE_UI_SCALE
	{
		float fRaster = m_fRasterScale;
		if (fRaster <= 0.0f)
			fRaster = ms_fDefaultRasterScale;
		if (fRaster <= 0.0f)
			fRaster = 1.0f;
		const float inv = 1.0f / fRaster;
		// ceil: never undersize the quad — round ate edge stems (U/D) at 1.15/1.25.
		short logicalW = (short)ceilf((float)size.cx * inv);
		short logicalH = (short)ceilf((float)size.cy * inv);
		if (logicalW < 2)
			logicalW = 2;
		if (logicalH < 1)
			logicalH = 1;
		rNewCharInfo.width = logicalW;
		rNewCharInfo.height = logicalH;
		rNewCharInfo.advance = (float)lAdvance * inv;
	}
#else
	rNewCharInfo.width = (short)size.cx;
	rNewCharInfo.height = (short)size.cy;
	rNewCharInfo.advance = (float)lAdvance;
#endif
	// Edge UVs when scaled — texel-center inset dropped rows/cols (taskbar "sliced" text).
	// Native 1.0 keeps texel-center for classic POINT crispness.
#ifdef ENABLE_UI_SCALE
	float fUvRaster = m_fRasterScale;
	if (fUvRaster <= 0.0f)
		fUvRaster = ms_fDefaultRasterScale;
	if (fUvRaster <= 0.0f)
		fUvRaster = 1.0f;
	const bool bEdgeUV = (fUvRaster < 0.995f || fUvRaster > 1.005f);
#else
	const bool bEdgeUV = false;
#endif
	if (bEdgeUV)
	{
		rNewCharInfo.left = float(m_x) * rhwidth;
		rNewCharInfo.top = float(m_y) * rhheight;
		rNewCharInfo.right = float(m_x + size.cx) * rhwidth;
		rNewCharInfo.bottom = float(m_y + size.cy) * rhheight;
	}
	else
	{
		const float uHalf = 0.5f * rhwidth;
		const float vHalf = 0.5f * rhheight;
		rNewCharInfo.left = float(m_x) * rhwidth + uHalf;
		rNewCharInfo.top = float(m_y) * rhheight + vHalf;
		rNewCharInfo.right = float(m_x + size.cx) * rhwidth - uHalf;
		rNewCharInfo.bottom = float(m_y + size.cy) * rhheight - vHalf;
		if (rNewCharInfo.right <= rNewCharInfo.left)
		{
			rNewCharInfo.left = float(m_x) * rhwidth;
			rNewCharInfo.right = float(m_x + size.cx) * rhwidth;
		}
		if (rNewCharInfo.bottom <= rNewCharInfo.top)
		{
			rNewCharInfo.top = float(m_y) * rhheight;
			rNewCharInfo.bottom = float(m_y + size.cy) * rhheight;
		}
	}

	m_x += size.cx + 1;
	if (m_step < size.cy + 1)
		m_step = size.cy + 1;

	m_isDirty = true;
	return &rNewCharInfo;
}

bool CGraphicFontTexture::CheckTextureIndex(DWORD dwTexture)
{
	if (dwTexture >= m_pFontTextureVector.size())
		return false;

	return true;
}

void CGraphicFontTexture::SelectTexture(DWORD dwTexture)
{
	assert(CheckTextureIndex(dwTexture));
	m_pSRV = m_pFontTextureVector[dwTexture]->GetD3DTexture();
}

#if defined(ENABLE_FIX_MOBS_LAG) || defined(ENABLE_TEXT_BATCHING)
CGraphicImageTexture* CGraphicFontTexture::GetTexture(DWORD dwTexture)
{
	if (!CheckTextureIndex(dwTexture))
		return NULL;
	return m_pFontTextureVector[dwTexture];
}
#endif

#ifdef ENABLE_FIX_MOBS_LAG
// Do NOT wipe the atlas — other text instances keep dangling glyph pointers
// and letters vanish until Update. Grow atlas pages instead; generation bump only.
static const std::size_t MAX_FONT_CACHE_SIZE = 50000;

void CGraphicFontTexture::CleanupCache()
{
	// no-op: wiping m_charInfoMap / textures breaks live CGraphicTextInstance caches
	TraceError("CGraphicFontTexture::CleanupCache skipped (chars=%u) — wipe disabled to prevent missing glyphs",
		(unsigned)m_charInfoMap.size());
}

bool CGraphicFontTexture::NeedsCacheCleanup() const
{
	return false;
}
#endif

#ifdef ENABLE_UI_SCALE
bool CGraphicFontTexture::RecreateAtScale(float fScale)
{
	if (fScale <= 0.0f)
		fScale = 1.0f;

	if (m_fontName[0] == '\0' || m_fontSize <= 0)
	{
		m_fRasterScale = fScale;
		++ms_dwAtlasGeneration;
		return true;
	}

	char szName[LF_FACESIZE];
	strncpy(szName, m_fontName, LF_FACESIZE - 1);
	szName[LF_FACESIZE - 1] = '\0';
	const LONG fontSize = m_fontSize;
	const bool bItalic = m_bItalic;
	const bool bBold = m_bBold;

	m_fRasterScale = fScale;

	if (!Create(szName, (int)fontSize, bItalic, bBold))
		return false;

	++ms_dwAtlasGeneration;
	return true;
}

void RebuildAllFontAtlases(float fScale)
{
	float v1 = 1.0f;
	if (fScale > 0.0f)
		v1 = fScale;
	CGraphicFontTexture::ms_fDefaultRasterScale = v1;

#ifdef ENABLE_FIX_MOBS_LAG
	for (size_t i = 0; i < s_fontTextureList.size(); ++i)
	{
		CGraphicFontTexture* pFont = s_fontTextureList[i];
		if (!pFont)
			continue;

		float curRaster = pFont->GetRasterScale();
		if (curRaster <= 0.0f)
			curRaster = CGraphicFontTexture::ms_fDefaultRasterScale;
		if (curRaster <= 0.0f)
			curRaster = 1.0f;

		float dRaster = curRaster - v1;
		if (dRaster < 0.0f)
			dRaster = -dRaster;
		if (dRaster < 0.001f)
			continue;

		if (!pFont->RecreateAtScale(v1))
		{
			TraceError("RebuildAllFontAtlases: RecreateAtScale(%.2f) failed; falling back to 1.0", v1);
			pFont->RecreateAtScale(1.0f);
		}
	}
#endif
}
#endif
