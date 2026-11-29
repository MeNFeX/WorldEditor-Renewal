#include "StdAfx.h"
#include "GrpTextInstance.h"
#include "ShaderManager.h"
#include "StateManager.h"
#include "GrpBase.h"
#include "IME.h"
#include "TextTag.h"
#include "../EterLocale/StringCodec.h"
#include "../EterBase/Utils.h"
#include "../EterBase/Timer.h"
#include "../EterBase/ClientDebugFiles.h"
#include "../EterLocale/Arabic.h"
#include <unordered_map>
#ifdef ENABLE_EMOJI_SYSTEM
#include "ResourceManager.h"

static CGraphicImage* __LoadEmojiImageDX11(const char* pszEmojiPath)
{
	if (!pszEmojiPath || !pszEmojiPath[0])
		return nullptr;

	char szPath[255];
	static const char* iconExtensions[] = { ".tga", ".png", ".jpg", ".dds" };
	for (size_t i = 0; i < sizeof(iconExtensions) / sizeof(iconExtensions[0]); ++i)
	{
		_snprintf(szPath, sizeof(szPath), "icon/%s%s", pszEmojiPath, iconExtensions[i]);
		if (CResourceManager::Instance().IsFileExist(szPath, __FUNCTION__))
			return (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(szPath);
	}

	static const char* whisperEmojiPrefix = "emoji/";
	const size_t whisperEmojiPrefixLen = strlen(whisperEmojiPrefix);
	if (strncmp(pszEmojiPath, whisperEmojiPrefix, whisperEmojiPrefixLen) == 0)
	{
		const char* pszEmojiName = pszEmojiPath + whisperEmojiPrefixLen;
		_snprintf(szPath, sizeof(szPath), "d:/ymir work/ui/game/whisper_new/emoji/%s.png", pszEmojiName);
		if (CResourceManager::Instance().IsFileExist(szPath, __FUNCTION__))
			return (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(szPath);
		_snprintf(szPath, sizeof(szPath), "d:/ymir work/ui/game/whisper_new/emoji/%s.tga", pszEmojiName);
		if (CResourceManager::Instance().IsFileExist(szPath, __FUNCTION__))
			return (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(szPath);
	}
	return nullptr;
}
#endif
#ifdef ENABLE_IMGUI_MANAGER
#include "ImGuiManager.h"
#include <imgui.h>
#endif
#include "../UserInterface/Locale_inc.h"
#include "GrpImageInstance.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "DebugFrameStats.h"
#endif

extern DWORD GetDefaultCodePage();

#ifdef ENABLE_FIX_MOBS_LAG
namespace
{
bool s_bWorldTextBatchActive = false;
std::unordered_map<CGraphicImageTexture*, std::vector<SPDTVertexRaw>> s_worldTextBatch;
std::unordered_map<CGraphicImageTexture*, std::vector<SPDTVertexRaw>> s_uiFontBatch;
Matrix s_uiFontWorld;
bool s_uiFontWorldValid = false;

static void EnsureFontBatchCapacity(std::vector<SPDTVertexRaw>& batch)
{
	// Dense nametags: avoid repeated realloc while accumulating glyphs.
	if (batch.capacity() < 16384)
		batch.reserve(65536);
}
}

void CGraphicTextInstance::BeginWorldTextBatch()
{
	s_bWorldTextBatchActive = true;
	// Keep atlas keys + vector capacity across frames (clear() on the map reallocs every frame).
	for (auto& p : s_worldTextBatch)
		p.second.clear();
	if (s_worldTextBatch.empty())
		s_worldTextBatch.reserve(8);
}

bool CGraphicTextInstance::IsWorldTextBatchActive()
{
	return s_bWorldTextBatchActive;
}

static void SetupWorldTextRenderState()
{
	if (!SHADERMANAGER.IsInitialized())
		return;
	SHADERMANAGER.BeginUI();
	SHADERMANAGER.ApplyInterfaceWorldFromState();
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_POINT);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_POINT);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_NONE);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDOP, BLENDOP_ADD);
	SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
	SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
	SHADERMANAGER.SetAlphaTest(false, 0.0f);
	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetTwoTextureBlend(false);
	SHADERMANAGER.SetShaderResource(1, NULL);
	SHADERMANAGER.SetFogEnabled(false);
	SHADERMANAGER.SetLightingEnabled(false);
	SHADERMANAGER.CommitRenderState();
	SHADERMANAGER.CommitChanges();
}

static void FlushFontVerticesMap(std::unordered_map<CGraphicImageTexture*, std::vector<SPDTVertexRaw>>& verticesMap)
{
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_POINT);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_POINT);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_NONE);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDOP, BLENDOP_ADD);
		SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
		SHADERMANAGER.SetAlphaTest(false, 0.0f);
		SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetShaderResource(1, NULL);
		SHADERMANAGER.CommitRenderState();
		SHADERMANAGER.CommitChanges();
	}
	for (auto& p : verticesMap)
	{
		if (!p.first || p.second.empty())
			continue;

		ID3D11ShaderResourceView* pSRV = p.first->GetD3DTexture();
		if (!pSRV)
			continue;

		SHADERMANAGER.SetShaderResource(0, pSRV);
		SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetShaderResource(1, NULL);

		// Keep first try inside/near XLARGE PDT (2048 verts = 512 quads).
		// Old 8192-quad batches hit assert(vtx<=2048) and froze the client.
		static const size_t MAX_BATCH_QUADS = 512;
		size_t totalQuads = p.second.size() / 4;
		size_t offset = 0;

		while (totalQuads > 0)
		{
			size_t tryQuads = (totalQuads > MAX_BATCH_QUADS) ? MAX_BATCH_QUADS : totalQuads;

			bool bDrawn = false;
			while (tryQuads > 0)
			{
				UINT vtxCount = (UINT)(tryQuads * 4);
				if (CGraphicBase::SetPDTStream(&p.second[offset], vtxCount))
				{
					CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT_MULTI);
					SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, vtxCount, 0, (UINT)(tryQuads * 2));
					offset += vtxCount;
					totalQuads -= tryQuads;
					bDrawn = true;
					break;
				}
				if (tryQuads == 1)
					break;
				tryQuads /= 2;
			}

			if (!bDrawn)
			{
				offset += 4;
				if (totalQuads > 0)
					--totalQuads;
			}
		}
		p.second.clear();
	}
}

void CGraphicTextInstance::FlushWorldTextBatch()
{
	if (!s_bWorldTextBatchActive)
		return;
	SetupWorldTextRenderState();
	FlushFontVerticesMap(s_worldTextBatch);
	s_bWorldTextBatchActive = false;
}

void CGraphicTextInstance::FlushUiFontBatch()
{
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	// Paint order contract: pending HUD images first, then pending glyphs
	// (an image that overlaps a pending glyph is never left pending).
	CGraphicImageInstance::FlushDeferredUIImagesOnly();
#endif
	if (s_uiFontBatch.empty() || !SHADERMANAGER.IsInitialized() || !SHADERMANAGER.IsInterfacePass())
	{
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
		if (s_uiFontBatch.empty())
			CGraphicImageInstance::ClearDeferredUiGlyphRects();
#endif
		return;
	}
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	CGraphicImageInstance::ClearDeferredUiGlyphRects();
#endif

	const bool bFog = SHADERMANAGER.GetFogEnabled();
	const bool bLighting = SHADERMANAGER.GetLightingEnabled();
	SHADERMANAGER.BeginUI();
	if (s_uiFontWorldValid)
		STATEMANAGER.SetMatrix(MATRIX_WORLD, &s_uiFontWorld);
	SHADERMANAGER.ApplyInterfaceWorldFromState();
	SHADERMANAGER.SetFogEnabled(false);
	SHADERMANAGER.SetLightingEnabled(false);
#ifdef ENABLE_DEBUG_OVERLAY
	if (CDebugFrameStats::Instance().IsTracking())
	{
		DWORD glyphs = 0;
		for (auto it = s_uiFontBatch.begin(); it != s_uiFontBatch.end(); ++it)
			glyphs += static_cast<DWORD>(it->second.size() / 4);
		CDebugFrameStats::Instance().AddUiFontDraw(glyphs);
	}
#endif
	FlushFontVerticesMap(s_uiFontBatch);
	s_uiFontWorldValid = false;
	SHADERMANAGER.SetFogEnabled(bFog);
	SHADERMANAGER.SetLightingEnabled(bLighting);
}

static void FillFontQuadDX11(SPDTVertexRaw v[4], float sx, float sy, float ex, float ey, float su, float sv, float eu, float ev, DWORD color, float z)
{
	// Vertex order MUST match DEFAULT_IB_FILL_RECT_MULTI: 0=TL,1=BL,2=TR,3=BR
	// Snap in *physical* pixels when UIScale != 1. Logical floor() destroyed
	// 1.15/1.25 alignment and clipped edge stems (U/D).
#ifdef ENABLE_UI_SCALE
	float raster = CGraphicFontTexture::ms_fDefaultRasterScale;
	if (raster <= 0.0f)
		raster = 1.0f;
	if (raster < 0.995f || raster > 1.005f)
	{
		const float inv = 1.0f / raster;
		sx = floorf(sx * raster + 0.5f) * inv;
		sy = floorf(sy * raster + 0.5f) * inv;
		ex = floorf(ex * raster + 0.5f) * inv;
		ey = floorf(ey * raster + 0.5f) * inv;
		if (ex < sx + inv)
			ex = sx + inv;
		if (ey < sy + inv)
			ey = sy + inv;
	}
	else
#endif
	{
		sx = floorf(sx + 0.5f);
		sy = floorf(sy + 0.5f);
		ex = floorf(ex + 0.5f);
		ey = floorf(ey + 0.5f);
		if (ex < sx + 1.0f)
			ex = sx + 1.0f;
		if (ey < sy + 1.0f)
			ey = sy + 1.0f;
	}
	v[0].px = sx; v[0].py = sy; v[0].pz = z; v[0].u = su; v[0].v = sv; v[0].diffuse = color;
	v[1].px = sx; v[1].py = ey; v[1].pz = z; v[1].u = su; v[1].v = ev; v[1].diffuse = color;
	v[2].px = ex; v[2].py = sy; v[2].pz = z; v[2].u = eu; v[2].v = sv; v[2].diffuse = color;
	v[3].px = ex; v[3].py = ey; v[3].pz = z; v[3].u = eu; v[3].v = ev; v[3].diffuse = color;
}
#endif

#ifdef ENABLE_IMGUI_MANAGER
// Color parsing helper structures for FreeType rendering
struct ColoredTextSegment
{
	std::wstring text;
	DWORD color;
	float offsetX;
};

static std::vector<ColoredTextSegment> ParseColorTags(const std::string& text, DWORD defaultColor, int codePage)
{
	std::vector<ColoredTextSegment> segments;
	std::string currentText;
	DWORD currentColor = defaultColor;

	size_t pos = 0;
	while (pos < text.length())
	{
		// Check for color tag start
		if (text[pos] == '|' && pos + 1 < text.length())
		{
			char nextChar = text[pos + 1];

			// Color tag: |cFFRRGGBB
			if (nextChar == 'c' && pos + 10 <= text.length())
			{
				// Save current segment if any
				if (!currentText.empty())
				{
					int wTextMax = static_cast<int>(currentText.length()) * 2;
					std::vector<wchar_t> wText(wTextMax);
					int wTextLen = MultiByteToWideChar(codePage, 0, currentText.c_str(),
						static_cast<int>(currentText.length()), wText.data(), wTextMax);

					if (wTextLen > 0)
					{
						ColoredTextSegment seg;
						seg.text = std::wstring(wText.data(), wTextLen);
						seg.color = currentColor;
						seg.offsetX = 0.0f;
						segments.push_back(seg);
					}
					currentText.clear();
				}

				// Parse color: |cFFRRGGBB (10 characters total)
				std::string colorStr = text.substr(pos + 2, 8);
				try {
					currentColor = std::stoul(colorStr, nullptr, 16);
				}
				catch (...) {
					currentColor = defaultColor;
				}

				pos += 10;
				continue;
			}
			// Reset tag: |r
			else if (nextChar == 'r')
			{
				if (!currentText.empty())
				{
					int wTextMax = static_cast<int>(currentText.length()) * 2;
					std::vector<wchar_t> wText(wTextMax);
					int wTextLen = MultiByteToWideChar(codePage, 0, currentText.c_str(),
						static_cast<int>(currentText.length()), wText.data(), wTextMax);

					if (wTextLen > 0)
					{
						ColoredTextSegment seg;
						seg.text = std::wstring(wText.data(), wTextLen);
						seg.color = currentColor;
						seg.offsetX = 0.0f;
						segments.push_back(seg);
					}
					currentText.clear();
				}

				currentColor = defaultColor;
				pos += 2;
				continue;
			}
			// Hyperlink tags: |h or |H - just skip
			else if (nextChar == 'h' || nextChar == 'H')
			{
				pos += 2;
				continue;
			}
		}

		// Regular character
		currentText += text[pos];
		pos++;
	}

	// Add final segment
	if (!currentText.empty())
	{
		int wTextMax = static_cast<int>(currentText.length()) * 2;
		std::vector<wchar_t> wText(wTextMax);
		int wTextLen = MultiByteToWideChar(codePage, 0, currentText.c_str(),
			static_cast<int>(currentText.length()), wText.data(), wTextMax);

		if (wTextLen > 0)
		{
			ColoredTextSegment seg;
			seg.text = std::wstring(wText.data(), wTextLen);
			seg.color = currentColor;
			seg.offsetX = 0.0f;
			segments.push_back(seg);
		}
	}

	return segments;
}
#endif // ENABLE_IMGUI_MANAGER

const float c_fFontFeather = 0.5f;

CDynamicPool<CGraphicTextInstance>		CGraphicTextInstance::ms_kPool;

static int gs_mx = 0;
static int gs_my = 0;

static std::wstring gs_hyperlinkText;

void CGraphicTextInstance::Hyperlink_UpdateMousePos(int x, int y)
{
	gs_mx = x;
	gs_my = y;
	gs_hyperlinkText = L"";
}

int CGraphicTextInstance::Hyperlink_GetText(char* buf, int len)
{
	if (gs_hyperlinkText.empty())
		return 0;

	int codePage = GetDefaultCodePage();

	return Ymir_WideCharToMultiByte(codePage, 0, gs_hyperlinkText.c_str(), (int)(gs_hyperlinkText.length()), buf, len, NULL, NULL);
}

int CGraphicTextInstance::__DrawCharacter(CGraphicFontTexture * pFontTexture, WORD codePage, wchar_t text, DWORD dwColor)
{
	CGraphicFontTexture::TCharacterInfomation* pInsCharInfo = pFontTexture->GetCharacterInfomation(codePage, text);

	if (pInsCharInfo)
	{
		m_dwColorInfoVector.push_back(dwColor);
		m_pCharInfoVector.push_back(pInsCharInfo);

		m_textWidth += pInsCharInfo->advance;
		m_textHeight = std::max<WORD>(pInsCharInfo->height, m_textHeight);
		return pInsCharInfo->advance;
	}

	static DWORD s_lastMiss = 0;
	const DWORD now = ELTimer_GetMSec();
#if AMERIA_DEBUG_FILES()
	if (now - s_lastMiss > 1500)
	{
		s_lastMiss = now;
		TraceError("FONTDBG __DrawCharacter MISS ch=U+%04X '%c' cp=%u (glyph not in atlas)",
			(unsigned)text, (text >= 32 && text < 127) ? (char)text : '?', (unsigned)codePage);
	}
#else
	(void)s_lastMiss;
	(void)now;
#endif
	return 0;
}

void CGraphicTextInstance::__GetTextPos(DWORD index, float* x, float* y)
{
	index = std::min<DWORD>(index, (DWORD)(m_pCharInfoVector.size()));

	float sx = 0;
	float sy = 0;
	float fFontMaxHeight = 0;

	for(DWORD i=0; i<index; ++i)
	{
		if (sx+float(m_pCharInfoVector[i]->width) > m_fLimitWidth)
		{
			sx = 0;
			sy += fFontMaxHeight;
		}

		sx += float(m_pCharInfoVector[i]->advance);
		fFontMaxHeight = std::max<float>(float(m_pCharInfoVector[i]->height), fFontMaxHeight);
	}

	*x = sx;
	*y = sy;
}

bool isNumberic(const char chr)
{
	if (chr >= '0' && chr <= '9')
		return true;
	return false;
}

bool IsValidToken(const char* iter)
{
	return	iter[0]=='@' &&
		isNumberic(iter[1]) &&
		isNumberic(iter[2]) &&
		isNumberic(iter[3]) &&
		isNumberic(iter[4]);
}

const char* FindToken(const char* begin, const char* end)
{
	while(begin < end)
	{
		begin = std::find(begin, end, '@');

		if(end-begin>5 && IsValidToken(begin))
		{
			return begin;
		}
		else
		{
			++begin;
		}
	}

	return end;
}

int ReadToken(const char* token)
{
	int nRet = (token[1]-'0')*1000 + (token[2]-'0')*100 + (token[3]-'0')*10 + (token[4]-'0');
	if (nRet == 9999)
		return CP_UTF8;
	return nRet;
}

#ifdef ENABLE_EMOJI_SYSTEM
bool CGraphicTextInstance::EmojiPathProcess(const std::wstring& emojiBuffer, SEmoji & kEmoji, int & x, CGraphicFontTexture::TCharacterInfomation*&pSpaceInfo, CGraphicFontTexture* &pFontTexture, const UINT & dataCodePage, const DWORD & dwColor)
{
	char retBuf[1024];
	const int retLen = Ymir_WideCharToMultiByte(GetDefaultCodePage(), 0, emojiBuffer.c_str(), (int)(emojiBuffer.length()), retBuf, sizeof(retBuf) - 1, nullptr, nullptr);
	retBuf[retLen] = '\0';

	CGraphicImage* pImage = __LoadEmojiImageDX11(retBuf);
	if (!pImage || !pSpaceInfo)
		return false;

	kEmoji.pInstance = CGraphicImageInstance::New();
	kEmoji.pInstance->SetImagePointer(pImage);
	m_emojiVector.push_back(kEmoji);
	memset(&kEmoji, 0, sizeof(SEmoji));

	const int spaceW = max(1, (int)pSpaceInfo->width - 1);
	for (int i = 0; i < pImage->GetWidth() / spaceW; ++i)
		x += __DrawCharacter(pFontTexture, dataCodePage, L' ', dwColor);
	if (pImage->GetWidth() % spaceW > 1)
		x += __DrawCharacter(pFontTexture, dataCodePage, L' ', dwColor);
	return true;
}
#endif

void CGraphicTextInstance::Update()
{
	// Atlas wipe (CleanupCache / UI scale) must rebuild glyph UVs or letters vanish (STAFF -> STA).
	if (m_isUpdate && !m_roText.IsNull())
	{
		CGraphicFontTexture* pCheckFont = m_roText->GetFontTexturePointer();
		if (pCheckFont && pCheckFont->GetAtlasGeneration() != m_dwFontAtlasGeneration)
			m_isUpdate = false;
	}
	if (m_isUpdate)
		return;

	if (m_roText.IsNull())
	{
		Tracef("CGraphicTextInstance::Update - Font has not been set\n");
		return;
	}

	if (m_roText->IsEmpty())
		return;

	CGraphicFontTexture* pFontTexture = m_roText->GetFontTexturePointer();
	if (!pFontTexture)
		return;

#ifdef ENABLE_FIX_MOBS_LAG
	if (pFontTexture->NeedsCacheCleanup())
		pFontTexture->CleanupCache();
#endif

	UINT defCodePage = GetDefaultCodePage();

	UINT dataCodePage = defCodePage;

	CGraphicFontTexture::TCharacterInfomation* pSpaceInfo = pFontTexture->GetCharacterInfomation(dataCodePage, ' ');

	int spaceHeight = pSpaceInfo ? pSpaceInfo->height : 12;

	m_pCharInfoVector.clear();
	m_dwColorInfoVector.clear();
	m_hyperlinkVector.clear();
#ifdef ENABLE_EMOJI_SYSTEM
	for (auto& rEmo : m_emojiVector)
	{
		if (rEmo.pInstance)
			CGraphicImageInstance::Delete(rEmo.pInstance);
	}
	m_emojiVector.clear();
#endif

	m_textWidth = 0;
	m_textHeight = spaceHeight;

	/* wstring begin */

	const char* begin = m_stText.c_str();
	const char* end = begin + m_stText.length();

	const size_t estimatedCharCount = m_stText.length();
	m_pCharInfoVector.reserve(estimatedCharCount);
	m_dwColorInfoVector.reserve(estimatedCharCount);

	int wTextMax = (end - begin) * 2;
	auto wText = (wchar_t*)_alloca(sizeof(wchar_t)*wTextMax);

	DWORD dwColor = m_dwTextColor;

	/* wstring end */
	while (begin < end)
	{
		const char * token = FindToken(begin, end);

		int wTextLen = Ymir_MultiByteToWideChar(dataCodePage, 0, begin, token - begin, wText, wTextMax);

		if (m_isSecret)
		{
			for(int i=0; i<wTextLen; ++i)
				__DrawCharacter(pFontTexture, dataCodePage, '*', dwColor);
		}
		else
		{
			if (defCodePage == CP_ARABIC) // ARABIC
			{
				auto wArabicText = (wchar_t*)_alloca(sizeof(wchar_t) * wTextLen);
				int wArabicTextLen = (int)(Arabic_MakeShape(wText, wTextLen, wArabicText, wTextLen));

				bool isEnglish = true;
				int nEnglishBase = wArabicTextLen - 1;

				int x = 0;

				int len;
				int hyperlinkStep = 0;
				SHyperlink kHyperlink;
				std::wstring hyperlinkBuffer;
				#ifdef ENABLE_EMOJI_SYSTEM
				SEmoji kEmoji;
				int emojiStep = 0;
				std::wstring emojiBuffer;
				#endif
				int no_hyperlink = 0;

				if (Arabic_IsInSymbol(wArabicText[wArabicTextLen - 1]))
				{
					isEnglish = false;
				}

				int i = 0;
				for (i = wArabicTextLen - 1 ; i >= 0; --i)
				{
					wchar_t wArabicChar = wArabicText[i];

					if (isEnglish)
					{
						//	(2)
						//		or

						if (Arabic_IsInSymbol(wArabicChar) && (
								(i == 0) ||
								(i > 0 &&
									!(Arabic_HasPresentation(wArabicText, i - 1) || Arabic_IsInPresentation(wArabicText[i + 1]))  &&
									wArabicText[i+1] != '|'
								) ||
								wArabicText[i] == '|'
							))//if end.
						{
							// pass
							int temptest = 1;
						}
						else if (Arabic_IsInPresentation(wArabicChar) || Arabic_IsInSymbol(wArabicChar))
						{
							for (int e = i + 1; e <= nEnglishBase;) {
								int ret = GetTextTag(&wArabicText[e], wArabicTextLen - e, len, hyperlinkBuffer);

								if (ret == TEXT_TAG_PLAIN || ret == TEXT_TAG_TAG)
								{
									if (hyperlinkStep == 1)
										hyperlinkBuffer.append(1, wArabicText[e]);
									#ifdef ENABLE_EMOJI_SYSTEM
									else if (emojiStep == 1)
										emojiBuffer.append(1, wArabicText[e]);
									#endif
									else
									{
										int charWidth = __DrawCharacter(pFontTexture, dataCodePage, wArabicText[e], dwColor);
										kHyperlink.ex += charWidth;
										//x += charWidth;

										for (int j = 1; j <= no_hyperlink; j++)
										{
											if(m_hyperlinkVector.size() < j)
												break;

											SHyperlink & tempLink = m_hyperlinkVector[m_hyperlinkVector.size() - j];
											tempLink.ex += charWidth;
											tempLink.sx += charWidth;
										}
									}
								}
								else
								{
									if (ret == TEXT_TAG_COLOR)
										dwColor = htoi(hyperlinkBuffer.c_str(), 8);
									else if (ret == TEXT_TAG_RESTORE_COLOR)
										dwColor = m_dwTextColor;
									else if (ret == TEXT_TAG_HYPERLINK_START)
									{
										hyperlinkStep = 1;
										hyperlinkBuffer = L"";
									}
									else if (ret == TEXT_TAG_HYPERLINK_END)
									{
										if (hyperlinkStep == 1)
										{
											++hyperlinkStep;
											kHyperlink.ex = kHyperlink.sx = 0;
										}
										else
										{
											kHyperlink.text = hyperlinkBuffer;
											m_hyperlinkVector.push_back(kHyperlink);
											no_hyperlink++;

											hyperlinkStep = 0;
											hyperlinkBuffer = L"";
										}
									}
									#ifdef ENABLE_EMOJI_SYSTEM
									else if (ret == TEXT_TAG_EMOJI_START)
									{
										emojiStep = 1;
										emojiBuffer = L"";
									}

									else if (ret == TEXT_TAG_EMOJI_END)
									{
										kEmoji.x = kHyperlink.ex+x;

										EmojiPathProcess(emojiBuffer, kEmoji, x, pSpaceInfo, pFontTexture, dataCodePage, dwColor);

										emojiStep = 0;
										emojiBuffer = L"";
									}
									#endif
								}
								e += len;
							}

							int charWidth = __DrawCharacter(pFontTexture, dataCodePage, Arabic_ConvSymbol(wArabicText[i]), dwColor);
							kHyperlink.ex += charWidth;

							for (int j = 1; j <= no_hyperlink; j++)
							{
								if(m_hyperlinkVector.size() < j)
									break;

								SHyperlink & tempLink = m_hyperlinkVector[m_hyperlinkVector.size() - j];
								tempLink.ex += charWidth;
								tempLink.sx += charWidth;
							}

							isEnglish = false;
						}
					}
					else
					{
						if (Arabic_IsInPresentation(wArabicChar) || Arabic_IsInSymbol(wArabicChar))
						{
							int charWidth = __DrawCharacter(pFontTexture, dataCodePage, Arabic_ConvSymbol(wArabicText[i]), dwColor);
							kHyperlink.ex += charWidth;
							x += charWidth;

							for (int j = 1; j <= no_hyperlink; j++)
							{
								if(m_hyperlinkVector.size() < j)
									break;

								SHyperlink & tempLink = m_hyperlinkVector[m_hyperlinkVector.size() - j];
								tempLink.ex += charWidth;
								tempLink.sx += charWidth;
							}
						}
						else
						{
							nEnglishBase = i;
							isEnglish = true;
						}
					}
				}

				if (isEnglish)
				{
					for (int e = i + 1; e <= nEnglishBase;) {
						int ret = GetTextTag(&wArabicText[e], wArabicTextLen - e, len, hyperlinkBuffer);

						if (ret == TEXT_TAG_PLAIN || ret == TEXT_TAG_TAG)
						{
							if (hyperlinkStep == 1)
								hyperlinkBuffer.append(1, wArabicText[e]);
							#ifdef ENABLE_EMOJI_SYSTEM
							else if (emojiStep == 1)
								emojiBuffer.append(1, wArabicText[e]);
							#endif
							else
							{
								int charWidth = __DrawCharacter(pFontTexture, dataCodePage, wArabicText[e], dwColor);
								kHyperlink.ex += charWidth;

								for (int j = 1; j <= no_hyperlink; j++)
								{
									if(m_hyperlinkVector.size() < j)
										break;

									SHyperlink & tempLink = m_hyperlinkVector[m_hyperlinkVector.size() - j];
									tempLink.ex += charWidth;
									tempLink.sx += charWidth;
								}
							}
						}
						else
						{
							if (ret == TEXT_TAG_COLOR)
								dwColor = htoi(hyperlinkBuffer.c_str(), 8);
							else if (ret == TEXT_TAG_RESTORE_COLOR)
								dwColor = m_dwTextColor;
							else if (ret == TEXT_TAG_HYPERLINK_START)
							{
								hyperlinkStep = 1;
								hyperlinkBuffer = L"";
							}
							else if (ret == TEXT_TAG_HYPERLINK_END)
							{
								if (hyperlinkStep == 1)
								{
									++hyperlinkStep;
									kHyperlink.ex = kHyperlink.sx = 0;
								}
								else
								{
									kHyperlink.text = hyperlinkBuffer;
									m_hyperlinkVector.push_back(kHyperlink);
									no_hyperlink++;

									hyperlinkStep = 0;
									hyperlinkBuffer = L"";
								}
							}
							#ifdef ENABLE_EMOJI_SYSTEM
							else if (ret == TEXT_TAG_EMOJI_START)
							{
								emojiStep = 1;
								emojiBuffer = L"";
							}

							else if (ret == TEXT_TAG_EMOJI_END)
							{
								kEmoji.x = kHyperlink.ex+x;

								EmojiPathProcess(emojiBuffer, kEmoji, x, pSpaceInfo, pFontTexture, dataCodePage, dwColor);

								emojiStep = 0;
								emojiBuffer = L"";
							}
						#endif
						}
						e += len;
					}

				}
			}
			else
			{
				int x = 0;
				int len;
				int hyperlinkStep = 0;
				SHyperlink kHyperlink;
				std::wstring hyperlinkBuffer;
#ifdef ENABLE_EMOJI_SYSTEM
				SEmoji kEmoji;
				int emojiStep = 0;
				std::wstring emojiBuffer;
#endif

				for (int i = 0; i < wTextLen; )
				{
					int ret = GetTextTag(&wText[i], wTextLen - i, len, hyperlinkBuffer);

					if (ret == TEXT_TAG_PLAIN || ret == TEXT_TAG_TAG)
					{
						if (hyperlinkStep == 1)
							hyperlinkBuffer.append(1, wText[i]);
#ifdef ENABLE_EMOJI_SYSTEM
						else if (emojiStep == 1)
							emojiBuffer.append(1, wText[i]);
#endif
						else
						{
							int charWidth = __DrawCharacter(pFontTexture, dataCodePage, wText[i], dwColor);
							kHyperlink.ex += charWidth;
							x += charWidth;
						}
					}
					else
					{
						if (ret == TEXT_TAG_COLOR)
							dwColor = htoi(hyperlinkBuffer.c_str(), 8);
						else if (ret == TEXT_TAG_RESTORE_COLOR)
							dwColor = m_dwTextColor;
						else if (ret == TEXT_TAG_HYPERLINK_START)
						{
							hyperlinkStep = 1;
							hyperlinkBuffer = L"";
						}
						else if (ret == TEXT_TAG_HYPERLINK_END)
						{
							if (hyperlinkStep == 1)
							{
								++hyperlinkStep;
								kHyperlink.ex = kHyperlink.sx = x;
							}
							else
							{
								kHyperlink.text = hyperlinkBuffer;
								m_hyperlinkVector.push_back(kHyperlink);

								hyperlinkStep = 0;
								hyperlinkBuffer = L"";
							}
						}
#ifdef ENABLE_EMOJI_SYSTEM
						else if (ret == TEXT_TAG_EMOJI_START)
						{
							emojiStep = 1;
							emojiBuffer = L"";
						}

						else if (ret == TEXT_TAG_EMOJI_END)
						{
							kEmoji.x = x;

							EmojiPathProcess(emojiBuffer, kEmoji, x, pSpaceInfo, pFontTexture, dataCodePage, dwColor);

							emojiStep = 0;
							emojiBuffer = L"";
						}
#endif
					}
					i += len;
				}
			}
		}

		if (token < end)
		{
			int newCodePage = ReadToken(token);
			dataCodePage = newCodePage;
			begin = token + 5;
		}
		else
		{
			begin = token;
		}
	}

	pFontTexture->UpdateTexture();

	m_isUpdate = true;
#ifdef ENABLE_UI_SCALE
	m_dwFontAtlasGeneration = pFontTexture->GetAtlasGeneration();
#endif
}

void CGraphicTextInstance::Render(RECT * pClipRect)
{
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	{
		// Deferred HUD text goes into s_uiFontBatch, which is always drawn after
		// the pending images (FlushUiFontBatch flushes images first), so the
		// images under this line keep their order without a flush here.
		// Immediate text (world batch / offscreen RT / no defer) still flushes.
#ifdef ENABLE_FIX_MOBS_LAG
		const bool bWillDeferUi = !s_bWorldTextBatchActive
			&& SHADERMANAGER.IsInitialized()
			&& SHADERMANAGER.IsInterfacePass()
			&& !CGraphicBase::IsHoldingOffscreenRenderTarget();
#else
		const bool bWillDeferUi = false;
#endif
		if (!bWillDeferUi)
			CGraphicImageInstance::FlushDeferredUIBatch();
	}
#endif

	// Always refresh before draw if font atlas was rebuilt — stale glyph
	// pointers make letters/digits vanish (STAFF→STA, Lv 120→Lv 12).
	if (m_isUpdate && !m_roText.IsNull())
	{
		CGraphicFontTexture* pCheckFont = m_roText->GetFontTexturePointer();
		if (pCheckFont && pCheckFont->GetAtlasGeneration() != m_dwFontAtlasGeneration)
		{
			m_isUpdate = false;
			Update();
		}
	}
	if (!m_isUpdate)
		return;

	// Stale glyph pointers after atlas recreate → missing digits (Lv 120 → Lv 12)
	if (!m_roText.IsNull())
	{
		CGraphicFontTexture* pFontChk = m_roText->GetFontTexturePointer();
		if (pFontChk)
		{
			for (size_t gi = 0; gi < m_pCharInfoVector.size(); ++gi)
			{
				CGraphicFontTexture::TCharacterInfomation* pCI = m_pCharInfoVector[gi];
				if (!pCI || !pFontChk->CheckTextureIndex((DWORD)pCI->index) || pCI->right <= pCI->left)
				{
					m_isUpdate = false;
					Update();
					break;
				}
			}
		}
	}
	if (!m_isUpdate)
		return;

#ifdef ENABLE_IMGUI_MANAGER
	// Use FreeType/ImGui for text rendering
	if (CImGuiManager::Instance().IsInitialized())
	{
		if (m_stText.empty() && !m_isCursor)
			return;

		const int codePage = GetDefaultCodePage();
		const CImGuiManager::ERenderLayer layer = CImGuiManager::ERenderLayer::Background;

		// Parse color tags from text
		std::vector<ColoredTextSegment> segments = ParseColorTags(m_stText, m_dwTextColor, codePage);

		if (segments.empty() && !m_isCursor)
			return;

		// Handle password masking
		if (m_isSecret)
		{
			segments.clear();
			ColoredTextSegment seg;
			int totalChars = 0;
			for (size_t i = 0; i < m_stText.length(); ++i)
			{
				if ((m_stText[i] & 0x80) == 0) totalChars++;
				else if ((m_stText[i] & 0xE0) == 0xC0) { totalChars++; i++; }
				else if ((m_stText[i] & 0xF0) == 0xE0) { totalChars++; i += 2; }
			}
			seg.text = std::wstring(totalChars, L'*');
			seg.color = m_dwTextColor;
			seg.offsetX = 0.0f;
			segments.push_back(seg);
		}

		// Calculate full text width for alignment
		int totalWidth = 0;
		int textHeight = 0;
		for (auto& seg : segments)
		{
			if (!seg.text.empty())
			{
				int segWidth = 0, segHeight = 0;
				CImGuiManager::Instance().GetTextExtentW(seg.text, &segWidth, &segHeight);
				seg.offsetX = static_cast<float>(totalWidth);
				totalWidth += segWidth;
				if (segHeight > textHeight)
					textHeight = segHeight;
			}
		}

		float fStanX = m_v3Position.x;
		float fStanY = m_v3Position.y;

		// Apply horizontal alignment
		if (codePage == CP_ARABIC)
		{
			if (m_hAlign == HORIZONTAL_ALIGN_LEFT)
				fStanX -= totalWidth;
			else if (m_hAlign == HORIZONTAL_ALIGN_CENTER)
				fStanX -= totalWidth / 2.0f;
		}
		else
		{
			if (m_hAlign == HORIZONTAL_ALIGN_RIGHT)
				fStanX -= totalWidth;
			else if (m_hAlign == HORIZONTAL_ALIGN_CENTER)
				fStanX -= totalWidth / 2.0f;
		}

		// Apply vertical alignment
		if (m_vAlign == VERTICAL_ALIGN_CENTER)
			fStanY -= textHeight / 2.0f;
		else if (m_vAlign == VERTICAL_ALIGN_BOTTOM)
			fStanY -= textHeight;

		// Get draw list for clipping
		ImDrawList* drawList = ImGui::GetBackgroundDrawList();

		if (pClipRect)
		{
			drawList->PushClipRect(
				ImVec2(static_cast<float>(pClipRect->left), static_cast<float>(pClipRect->top)),
				ImVec2(static_cast<float>(pClipRect->right), static_cast<float>(pClipRect->bottom)),
				true
			);
		}

		// Render text segments
		for (const auto& seg : segments)
		{
			if (seg.text.empty())
				continue;

			float segX = fStanX + seg.offsetX;
			float segY = fStanY;

			if (m_isOutline)
			{
				CImGuiManager::Instance().RenderTextWithOutlineW(
					seg.text, segX, segY, seg.color, m_dwOutLineColor, layer);
			}
			else
			{
				CImGuiManager::Instance().RenderTextW(
					seg.text, segX, segY, seg.color, false, layer);
			}
		}

		if (pClipRect)
		{
			drawList->PopClipRect();
		}

		// Handle cursor rendering for input fields
		if (m_isCursor && textHeight > 0)
		{
			std::wstring fullText;
			for (const auto& seg : segments)
				fullText += seg.text;

			float sx = fStanX;
			float sy = fStanY;
			float ex = sx + 2;
			float ey = sy + textHeight;

			int curpos = CIME::GetCurPos();
			if (curpos > 0 && static_cast<size_t>(curpos) <= fullText.length())
			{
				std::wstring textBeforeCursor = fullText.substr(0, curpos);
				int cursorX = 0, cursorY = 0;
				CImGuiManager::Instance().GetTextExtentW(textBeforeCursor, &cursorX, &cursorY);
				sx = fStanX + cursorX;
				ex = sx + 2;
			}

			// Draw cursor using ImGui
			drawList->AddRectFilled(
				ImVec2(sx, sy),
				ImVec2(ex, ey),
				IM_COL32(255, 255, 255, 255)
			);
		}

		// Flush to ensure correct render order
		CImGuiManager::Instance().FlushAndRestart();

		return; // Done with ImGui rendering
	}
#endif

	// ===== ORIGINAL RENDERING CODE (fallback) =====
	CGraphicText* pkText=m_roText.GetPointer();
	if (!pkText)
		return;

	CGraphicFontTexture* pFontTexture = pkText->GetFontTexturePointer();
	if (!pFontTexture)
		return;

	float fStanX = m_v3Position.x;
	float fStanY = m_v3Position.y + 1.0f;

	UINT defCodePage = GetDefaultCodePage();

	if (defCodePage == CP_ARABIC)
	{
		switch (m_hAlign)
		{
			case HORIZONTAL_ALIGN_LEFT:
				fStanX -= m_textWidth;
				break;

			case HORIZONTAL_ALIGN_CENTER:
				fStanX -= float(m_textWidth / 2);
				break;
		}
	}
	else
	{
		switch (m_hAlign)
		{
			case HORIZONTAL_ALIGN_RIGHT:
				fStanX -= m_textWidth;
				break;

			case HORIZONTAL_ALIGN_CENTER:
				fStanX -= float(m_textWidth / 2);
				break;
		}
	}

	switch (m_vAlign)
	{
		case VERTICAL_ALIGN_BOTTOM:
			fStanY -= m_textHeight;
			break;

		case VERTICAL_ALIGN_CENTER:
			fStanY -= float(m_textHeight) / 2.0f;
			break;
	}
#ifdef ENABLE_UI_SCALE
	// After align offsets — snap once so centered labels stay on physical pixels.
	{
		float raster = CGraphicFontTexture::ms_fDefaultRasterScale;
		if (raster > 0.0f && (raster < 0.995f || raster > 1.005f))
		{
			const float inv = 1.0f / raster;
			fStanX = floorf(fStanX * raster + 0.5f) * inv;
			fStanY = floorf(fStanY * raster + 0.5f) * inv;
		}
	}
#endif

#ifdef ENABLE_FIX_MOBS_LAG
	const bool bWorldBatch = s_bWorldTextBatchActive;
	// One font draw for every HUD line that shares the atlas. Offscreen RTs stay immediate.
	const bool bDeferUiFont = !bWorldBatch
		&& SHADERMANAGER.IsInterfacePass()
		&& !CGraphicBase::IsHoldingOffscreenRenderTarget();
#ifdef ENABLE_DEBUG_OVERLAY
	if (bDeferUiFont)
		CDebugFrameStats::Instance().AddUiTextLine();
#endif
#else
	const bool bWorldBatch = false;
	const bool bDeferUiFont = false;
#endif
	// World nametag batch only appends vertices here (FlushWorldTextBatch draws once
	// with its own state). PushState/PopState copied ~40 KB of shader state and
	// re-committed every CB per nametag line (~5 lines x 150 players per frame).
	const bool bNoStateWork = bWorldBatch && !m_isCursor;
	const bool bPushed = !bDeferUiFont && !bNoStateWork;
	if (bPushed)
		SHADERMANAGER.PushState();
	bool bFogEnable = SHADERMANAGER.GetFogEnabled();
	bool bLighting = SHADERMANAGER.GetLightingEnabled();
	if (bPushed)
	{
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetFogEnabled(false);
		SHADERMANAGER.SetLightingEnabled(false);
	}

	if (bDeferUiFont && SHADERMANAGER.IsInitialized())
	{
		Matrix matNow;
		STATEMANAGER.GetMatrix(MATRIX_WORLD, &matNow);
		if (s_uiFontWorldValid && memcmp(&s_uiFontWorld, &matNow, sizeof(Matrix)) != 0)
			FlushUiFontBatch();
		if (!s_uiFontWorldValid)
		{
			s_uiFontWorld = matNow;
			s_uiFontWorldValid = true;
		}
	}

	if (!bWorldBatch && !bDeferUiFont && SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.BeginUI();
		SHADERMANAGER.ApplyInterfaceWorldFromState();
		// POINT = crisp Metin2 text. Glyph pad + texel-center UVs keep F/1 visible.
		SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_POINT);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_POINT);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_NONE);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
		// Kill sticky ADD blend / mask from fly/aura (yellow smear on names).
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDOP, BLENDOP_ADD);
		SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
		SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
		SHADERMANAGER.SetAlphaTest(false, 0.0f);
		SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
		SHADERMANAGER.SetTwoTextureBlend(false);
		SHADERMANAGER.SetShaderResource(1, NULL);
		SHADERMANAGER.CommitRenderState();
		SHADERMANAGER.CommitChanges();
	}

	if (bNoStateWork && SHADERMANAGER.IsInitialized())
	{
		// A dirty atlas upload unbinds PS SRVs; PopState used to put them back.
		const UINT kSrvSlots = 8; // STATEMANAGER_MAX_STAGES
		ID3D11ShaderResourceView* aSaved[kSrvSlots];
		for (UINT si = 0; si < kSrvSlots; ++si)
			aSaved[si] = SHADERMANAGER.GetShaderResource(si);
		pFontTexture->UpdateTexture();
		for (UINT si = 0; si < kSrvSlots; ++si)
			if (SHADERMANAGER.GetShaderResource(si) != aSaved[si])
				SHADERMANAGER.SetShaderResource(si, aSaved[si]);
	}
	else
		pFontTexture->UpdateTexture();

#ifdef ENABLE_FIX_MOBS_LAG
	// HUD lines accumulate in s_uiFontBatch. Nametags use the world batch.
	// Immediate path reuses one static map (an unordered_map constructed per call
	// heap-allocates its sentinel on MSVC; FlushFontVerticesMap empties it again).
	static std::unordered_map<CGraphicImageTexture*, std::vector<SPDTVertexRaw>> s_localVerticesMap;
	auto& localVerticesMap = s_localVerticesMap;
	auto& verticesMap = bWorldBatch ? s_worldTextBatch : (bDeferUiFont ? s_uiFontBatch : localVerticesMap);
	// Per-glyph atlas lookup cache: names hit one atlas, so skip the hash per quad.
	CGraphicImageTexture* pCachedBatchTex = nullptr;
	std::vector<SPDTVertexRaw>* pCachedBatch = nullptr;
	auto batchFor = [&](CGraphicImageTexture* t) -> std::vector<SPDTVertexRaw>&
	{
		if (t != pCachedBatchTex || !pCachedBatch)
		{
			pCachedBatch = &verticesMap[t];
			pCachedBatchTex = t;
			EnsureFontBatchCapacity(*pCachedBatch);
		}
		return *pCachedBatch;
	};
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	// Remember where this line's glyphs start so its exact screen rect can be
	// registered for the image/glyph ordering check.
	std::vector<std::pair<CGraphicImageTexture*, size_t>> glyphStarts;
	if (bDeferUiFont)
	{
		glyphStarts.reserve(verticesMap.size());
		for (auto& kv : verticesMap)
			glyphStarts.emplace_back(kv.first, kv.second.size());
	}
#endif
#endif
	{
#ifdef ENABLE_UI_SCALE
		// Snap quads to the physical pixel grid when UIScale != 1.
		// Without this, fractional scales (e.g. 1.37) place glyphs off-pixel → blurry/broken text with POINT filter.
		float fFontHalfWeight = 1.0f;
		float fSnapRaster = pFontTexture->GetRasterScale();
		if (fSnapRaster <= 0.0f)
			fSnapRaster = CGraphicFontTexture::ms_fDefaultRasterScale;
		if (fSnapRaster <= 0.0f)
			fSnapRaster = 1.0f;
		const float fSnapInv = 1.0f / fSnapRaster;
		const bool bPixelSnap = (fSnapRaster < 0.995f || fSnapRaster > 1.005f);
		if (fSnapRaster < 0.995f)
			fFontHalfWeight = 0.5f / fSnapRaster;
		else if (fSnapRaster > 1.005f)
			fFontHalfWeight = 1.0f / fSnapRaster; // 1 physical pixel outline
#else
		const float fFontHalfWeight=1.0f; // classic 1px outline (0.45 vanished after pixel-snap)
#endif

		float fCurX;
		float fCurY;

		float fFontSx;
		float fFontSy;
		float fFontEx;
		float fFontEy;
		float fFontWidth;
		float fFontHeight;
		float fFontMaxHeight;
		float fFontAdvance;

#ifdef ENABLE_FIX_MOBS_LAG
		SPDTVertexRaw akVertex[4];
		akVertex[0].pz=m_v3Position.z;
		akVertex[1].pz=m_v3Position.z;
		akVertex[2].pz=m_v3Position.z;
		akVertex[3].pz=m_v3Position.z;
#else
		SVertex akVertex[4];
		akVertex[0].z=m_v3Position.z;
		akVertex[1].z=m_v3Position.z;
		akVertex[2].z=m_v3Position.z;
		akVertex[3].z=m_v3Position.z;
#endif

		CGraphicFontTexture::TCharacterInfomation* pCurCharInfo;

#ifdef ENABLE_UI_SCALE
		// Outline at fractional scale smears tooltips/taskbar (4 offset quads + POINT).
		const bool bDrawOutline = m_isOutline && !bPixelSnap;
#else
		const bool bDrawOutline = m_isOutline;
#endif

		if (bDrawOutline)
		{
			fCurX=fStanX;
			fCurY=fStanY;
			fFontMaxHeight=0.0f;

			CGraphicFontTexture::TPCharacterInfomationVector::iterator i;
			for (i=m_pCharInfoVector.begin(); i!=m_pCharInfoVector.end(); ++i)
			{
				pCurCharInfo = *i;

				fFontWidth=float(pCurCharInfo->width);
				fFontHeight=float(pCurCharInfo->height);
				fFontAdvance=float(pCurCharInfo->advance);

				if ((fCurX+fFontWidth)-m_v3Position.x > m_fLimitWidth)
				{
					if (m_isMultiLine)
					{
						fCurX=fStanX;
						fCurY+=fFontMaxHeight;
					}
					else
					{
						break;
					}
				}

#if !defined(USE_CLIP_MASK)
				if (pClipRect)
				{
					if (fCurY <= pClipRect->top)
					{
						fCurX += fFontAdvance;
						continue;
					}
				}
#endif

				fFontSx = fCurX;
				fFontSy = fCurY;
				fFontEx = fFontSx + fFontWidth;
				fFontEy = fFontSy + fFontHeight;
#ifdef ENABLE_UI_SCALE
				if (bPixelSnap)
				{
					fFontSx = floorf(fFontSx * fSnapRaster + 0.5f) * fSnapInv;
					fFontSy = floorf(fFontSy * fSnapRaster + 0.5f) * fSnapInv;
					fFontEx = fFontSx + fFontWidth;
					fFontEy = fFontSy + fFontHeight;
				}
#endif

#if defined(USE_CLIP_MASK)
				float su = pCurCharInfo->left;
				float sv = pCurCharInfo->top;
				float eu = pCurCharInfo->right;
				float ev = pCurCharInfo->bottom;

				if (pClipRect)
				{
					const float width = pCurCharInfo->right - pCurCharInfo->left;
					const float height = pCurCharInfo->bottom - pCurCharInfo->top;

					if (fFontEx <= pClipRect->left)
					{
						fCurX += fFontAdvance;
						continue;
					}

					if (fFontSx < pClipRect->left)
					{
						su += (pClipRect->left - fFontSx) / fFontWidth * width;
						fFontSx = pClipRect->left;
					}

					if (fFontEy <= pClipRect->top)
					{
						fCurX += fFontAdvance;
						continue;
					}

					if (fFontSy < pClipRect->top)
					{
						sv += (pClipRect->top - fFontSy) / fFontHeight * height;
						fFontSy = pClipRect->top;
					}

					if (fFontSx >= pClipRect->right)
					{
						fCurX += fFontAdvance;
						continue;
					}

					if (fFontEx > pClipRect->right)
					{
						eu -= (fFontEx - pClipRect->right) / fFontWidth * width;
						fFontEx = pClipRect->right;
					}

					if (fFontSy >= pClipRect->bottom)
					{
						fCurX += fFontAdvance;
						continue;
					}

					if (fFontEy > pClipRect->bottom)
					{
						ev -= (fFontEy - pClipRect->bottom) / fFontHeight * height;
						fFontEy = pClipRect->bottom;
					}
				}

#ifdef ENABLE_FIX_MOBS_LAG
				const auto tex = pFontTexture->GetTexture(pCurCharInfo->index);
				if (!tex)
				{
					fCurX += fFontAdvance;
					continue;
				}
				auto & batchVertices = batchFor(tex);
#else
				pFontTexture->SelectTexture(pCurCharInfo->index);
				SHADERMANAGER.SetShaderResource(0, pFontTexture->GetD3DTexture());
#endif

				akVertex[0].u = su;
				akVertex[0].v = sv;
				akVertex[1].u = su;
				akVertex[1].v = ev;
				akVertex[2].u = eu;
				akVertex[2].v = sv;
				akVertex[3].u = eu;
				akVertex[3].v = ev;
#else
#ifdef ENABLE_FIX_MOBS_LAG
				const auto tex = pFontTexture->GetTexture(pCurCharInfo->index);
				if (!tex)
				{
					fCurX += fFontAdvance;
					continue;
				}
				auto & batchVertices = batchFor(tex);
#else
				pFontTexture->SelectTexture(pCurCharInfo->index);
				SHADERMANAGER.SetShaderResource(0, pFontTexture->GetD3DTexture());
#endif

				akVertex[0].u = pCurCharInfo->left;
				akVertex[0].v = pCurCharInfo->top;
				akVertex[1].u = pCurCharInfo->left;
				akVertex[1].v = pCurCharInfo->bottom;
				akVertex[2].u = pCurCharInfo->right;
				akVertex[2].v = pCurCharInfo->top;
				akVertex[3].u = pCurCharInfo->right;
				akVertex[3].v = pCurCharInfo->bottom;
#endif

#ifdef ENABLE_FIX_MOBS_LAG
				akVertex[3].diffuse = akVertex[2].diffuse = akVertex[1].diffuse = akVertex[0].diffuse = m_dwOutLineColor;
#else
				akVertex[3].color = akVertex[2].color = akVertex[1].color = akVertex[0].color = m_dwOutLineColor;
#endif

				float feather = 0.0f; // m_fFontFeather

#ifdef ENABLE_FIX_MOBS_LAG
				const DWORD outlineColor = m_dwOutLineColor;
				const float z = m_v3Position.z;
				FillFontQuadDX11(akVertex,
					fFontSx - fFontHalfWeight - feather, fFontSy - feather,
					fFontEx - fFontHalfWeight + feather, fFontEy + feather,
					su, sv, eu, ev, outlineColor, z);
				batchVertices.insert(batchVertices.end(), std::begin(akVertex), std::end(akVertex));

				FillFontQuadDX11(akVertex,
					fFontSx + fFontHalfWeight - feather, fFontSy - feather,
					fFontEx + fFontHalfWeight + feather, fFontEy + feather,
					su, sv, eu, ev, outlineColor, z);
				batchVertices.insert(batchVertices.end(), std::begin(akVertex), std::end(akVertex));

				FillFontQuadDX11(akVertex,
					fFontSx - feather, fFontSy - fFontHalfWeight - feather,
					fFontEx + feather, fFontEy - fFontHalfWeight + feather,
					su, sv, eu, ev, outlineColor, z);
				batchVertices.insert(batchVertices.end(), std::begin(akVertex), std::end(akVertex));

				FillFontQuadDX11(akVertex,
					fFontSx - feather, fFontSy + fFontHalfWeight - feather,
					fFontEx + feather, fFontEy + fFontHalfWeight + feather,
					su, sv, eu, ev, outlineColor, z);
				batchVertices.insert(batchVertices.end(), std::begin(akVertex), std::end(akVertex));
#else
				akVertex[0].y=fFontSy-feather;
				akVertex[1].y=fFontEy+feather;
				akVertex[2].y=fFontSy-feather;
				akVertex[3].y=fFontEy+feather;

				akVertex[0].x=fFontSx-fFontHalfWeight-feather;
				akVertex[1].x=fFontSx-fFontHalfWeight-feather;
				akVertex[2].x=fFontEx-fFontHalfWeight+feather;
				akVertex[3].x=fFontEx-fFontHalfWeight+feather;

				if (CGraphicBase::SetPDTStream((SPDTVertex*)akVertex, 4))
					SHADERMANAGER.Draw(TOPOLOGY_TRIANGLESTRIP, 0, 2);

				akVertex[0].x=fFontSx+fFontHalfWeight-feather;
				akVertex[1].x=fFontSx+fFontHalfWeight-feather;
				akVertex[2].x=fFontEx+fFontHalfWeight+feather;
				akVertex[3].x=fFontEx+fFontHalfWeight+feather;

				if (CGraphicBase::SetPDTStream((SPDTVertex*)akVertex, 4))
					SHADERMANAGER.Draw(TOPOLOGY_TRIANGLESTRIP, 0, 2);

				akVertex[0].x=fFontSx-feather;
				akVertex[1].x=fFontSx-feather;
				akVertex[2].x=fFontEx+feather;
				akVertex[3].x=fFontEx+feather;

				akVertex[0].y=fFontSy-fFontHalfWeight-feather;
				akVertex[1].y=fFontEy-fFontHalfWeight+feather;
				akVertex[2].y=fFontSy-fFontHalfWeight-feather;
				akVertex[3].y=fFontEy-fFontHalfWeight+feather;

				// 20041216.myevan.DrawDynamic
				if (CGraphicBase::SetPDTStream((SPDTVertex*)akVertex, 4))
					SHADERMANAGER.Draw(TOPOLOGY_TRIANGLESTRIP, 0, 2);

				akVertex[0].y=fFontSy+fFontHalfWeight-feather;
				akVertex[1].y=fFontEy+fFontHalfWeight+feather;
				akVertex[2].y=fFontSy+fFontHalfWeight-feather;
				akVertex[3].y=fFontEy+fFontHalfWeight+feather;

				// 20041216.myevan.DrawDynamic
				if (CGraphicBase::SetPDTStream((SPDTVertex*)akVertex, 4))
					SHADERMANAGER.Draw(TOPOLOGY_TRIANGLESTRIP, 0, 2);
#endif

				fCurX += fFontAdvance;
#ifdef ENABLE_UI_SCALE
				if (bPixelSnap)
					fCurX = floorf(fCurX * fSnapRaster + 0.5f) * fSnapInv;
#endif
			}
		}

		fCurX=fStanX;
		fCurY=fStanY;
		fFontMaxHeight=0.0f;

		for (int i = 0; i < m_pCharInfoVector.size(); ++i)
		{
			pCurCharInfo = m_pCharInfoVector[i];

			fFontWidth=float(pCurCharInfo->width);
			fFontHeight=float(pCurCharInfo->height);
			fFontMaxHeight=std::max<float>(fFontHeight, pCurCharInfo->height);
			fFontAdvance=float(pCurCharInfo->advance);

			if ((fCurX+fFontWidth)-m_v3Position.x > m_fLimitWidth)
			{
				if (m_isMultiLine)
				{
					fCurX=fStanX;
					fCurY+=fFontMaxHeight;
				}
				else
				{
					break;
				}
			}

#if !defined(USE_CLIP_MASK)
			if (pClipRect)
			{
				if (fCurY <= pClipRect->top)
				{
					fCurX += fFontAdvance;
					continue;
				}
			}
#endif

			fFontSx = fCurX;
			fFontSy = fCurY;
			fFontEx = fFontSx + fFontWidth;
			fFontEy = fFontSy + fFontHeight;
#ifdef ENABLE_UI_SCALE
			if (bPixelSnap)
			{
				fFontSx = floorf(fFontSx * fSnapRaster + 0.5f) * fSnapInv;
				fFontSy = floorf(fFontSy * fSnapRaster + 0.5f) * fSnapInv;
				fFontEx = fFontSx + fFontWidth;
				fFontEy = fFontSy + fFontHeight;
			}
#endif

#if defined(USE_CLIP_MASK)
			float su = pCurCharInfo->left;
			float sv = pCurCharInfo->top;
			float eu = pCurCharInfo->right;
			float ev = pCurCharInfo->bottom;

			if (pClipRect)
			{
				const float width = pCurCharInfo->right - pCurCharInfo->left;
				const float height = pCurCharInfo->bottom - pCurCharInfo->top;

				if (fFontEx <= pClipRect->left)
				{
					fCurX += fFontAdvance;
					continue;
				}

				if (fFontSx < pClipRect->left)
				{
					su += (pClipRect->left - fFontSx) / fFontWidth * width;
					fFontSx = pClipRect->left;
				}

				if (fFontEy <= pClipRect->top)
				{
					fCurX += fFontAdvance;
					continue;
				}

				if (fFontSy < pClipRect->top)
				{
					sv += (pClipRect->top - fFontSy) / fFontHeight * height;
					fFontSy = pClipRect->top;
				}

				if (fFontSx >= pClipRect->right)
				{
					fCurX += fFontAdvance;
					continue;
				}

				if (fFontEx > pClipRect->right)
				{
					eu -= (fFontEx - pClipRect->right) / fFontWidth * width;
					fFontEx = pClipRect->right;
				}

				if (fFontSy >= pClipRect->bottom)
				{
					fCurX += fFontAdvance;
					continue;
				}

				if (fFontEy > pClipRect->bottom)
				{
					ev -= (fFontEy - pClipRect->bottom) / fFontHeight * height;
					fFontEy = pClipRect->bottom;
				}
			}

#ifdef ENABLE_FIX_MOBS_LAG
			const auto tex = pFontTexture->GetTexture(pCurCharInfo->index);
			if (!tex)
			{
				fCurX += fFontAdvance;
				continue;
			}
			auto & batchVertices = batchFor(tex);

			FillFontQuadDX11(akVertex, fFontSx, fFontSy, fFontEx, fFontEy, su, sv, eu, ev,
				m_dwColorInfoVector[i], m_v3Position.z);
			batchVertices.insert(batchVertices.end(), std::begin(akVertex), std::end(akVertex));
#else
			pFontTexture->SelectTexture(pCurCharInfo->index);
			SHADERMANAGER.SetShaderResource(0, pFontTexture->GetD3DTexture());

			akVertex[0].x = fFontSx;
			akVertex[0].y = fFontSy;
			akVertex[0].u = su;
			akVertex[0].v = sv;

			akVertex[1].x = fFontSx;
			akVertex[1].y = fFontEy;
			akVertex[1].u = su;
			akVertex[1].v = ev;

			akVertex[2].x = fFontEx;
			akVertex[2].y = fFontSy;
			akVertex[2].u = eu;
			akVertex[2].v = sv;

			akVertex[3].x = fFontEx;
			akVertex[3].y = fFontEy;
			akVertex[3].u = eu;
			akVertex[3].v = ev;
#endif
#else
#ifdef ENABLE_FIX_MOBS_LAG
			const auto tex = pFontTexture->GetTexture(pCurCharInfo->index);
			if (!tex)
			{
				fCurX += fFontAdvance;
				continue;
			}
			auto & batchVertices = batchFor(tex);

			FillFontQuadDX11(akVertex, fFontSx, fFontSy, fFontEx, fFontEy,
				pCurCharInfo->left, pCurCharInfo->top, pCurCharInfo->right, pCurCharInfo->bottom,
				m_dwColorInfoVector[i], m_v3Position.z);
			batchVertices.insert(batchVertices.end(), std::begin(akVertex), std::end(akVertex));
#else
			pFontTexture->SelectTexture(pCurCharInfo->index);
			SHADERMANAGER.SetShaderResource(0, pFontTexture->GetD3DTexture());

			akVertex[0].x = fFontSx;
			akVertex[0].y = fFontSy;
			akVertex[0].u = pCurCharInfo->left;
			akVertex[0].v = pCurCharInfo->top;

			akVertex[1].x = fFontSx;
			akVertex[1].y = fFontEy;
			akVertex[1].u = pCurCharInfo->left;
			akVertex[1].v = pCurCharInfo->bottom;

			akVertex[2].x = fFontEx;
			akVertex[2].y = fFontSy;
			akVertex[2].u = pCurCharInfo->right;
			akVertex[2].v = pCurCharInfo->top;

			akVertex[3].x = fFontEx;
			akVertex[3].y = fFontEy;
			akVertex[3].u = pCurCharInfo->right;
			akVertex[3].v = pCurCharInfo->bottom;
#endif
#endif

#ifdef ENABLE_FIX_MOBS_LAG
			// color already set in FillFontQuadDX11
#else
			akVertex[0].color = akVertex[1].color = akVertex[2].color = akVertex[3].color = m_dwColorInfoVector[i];

			if (CGraphicBase::SetPDTStream((SPDTVertex*)akVertex, 4))
				SHADERMANAGER.Draw(TOPOLOGY_TRIANGLESTRIP, 0, 2);
#endif

			fCurX += fFontAdvance;
#ifdef ENABLE_UI_SCALE
			if (bPixelSnap)
				fCurX = floorf(fCurX * fSnapRaster + 0.5f) * fSnapInv;
#endif
		}
	}

#if defined(ENABLE_FIX_MOBS_LAG) && defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	if (bDeferUiFont)
	{
		float gl = 1.0e30f, gt = 1.0e30f, gr = -1.0e30f, gb = -1.0e30f;
		for (auto& kv : verticesMap)
		{
			size_t start = 0;
			for (auto& st : glyphStarts)
			{
				if (st.first == kv.first)
				{
					start = st.second;
					break;
				}
			}
			const std::vector<SPDTVertexRaw>& vv = kv.second;
			for (size_t vi = start; vi < vv.size(); ++vi)
			{
				if (vv[vi].px < gl) gl = vv[vi].px;
				if (vv[vi].px > gr) gr = vv[vi].px;
				if (vv[vi].py < gt) gt = vv[vi].py;
				if (vv[vi].py > gb) gb = vv[vi].py;
			}
		}
		if (gr > gl && gb > gt)
			CGraphicImageInstance::NoteDeferredUiGlyphRect(gl, gt, gr, gb, s_uiFontWorld);
	}
#endif
#ifdef ENABLE_FIX_MOBS_LAG
	if (!s_bWorldTextBatchActive && !bDeferUiFont)
		FlushFontVerticesMap(localVerticesMap);
	if (bDeferUiFont && m_isCursor)
		FlushUiFontBatch();
#endif

	if (m_isCursor)
	{
		// Draw Cursor
		float sx, sy, ex, ey;
		TDiffuse diffuse;

		int curpos = CIME::GetCurPos();
		int compend = curpos + CIME::GetCompLen();

		__GetTextPos(curpos, &sx, &sy);

		// If Composition
		if(curpos<compend)
		{
			diffuse = 0x7fffffff;
			__GetTextPos(compend, &ex, &sy);
		}
		else
		{
			diffuse = 0xffffffff;
			ex = sx + 2;
		}

		// FOR_ARABIC_ALIGN
		if (defCodePage == CP_ARABIC)
		{
			sx += m_v3Position.x - m_textWidth;
			ex += m_v3Position.x - m_textWidth;
			sy += m_v3Position.y;
			ey = sy + m_textHeight;
		}
		else
		{
			sx += m_v3Position.x;
			sy += m_v3Position.y;
			ex += m_v3Position.x;
			ey = sy + m_textHeight;
		}

		switch (m_vAlign)
		{
			case VERTICAL_ALIGN_BOTTOM:
				sy -= m_textHeight;
				break;

			case VERTICAL_ALIGN_CENTER:
				sy -= float(m_textHeight) / 2.0f;
				break;
		}

		TPDTVertex vertices[4];
		vertices[0].diffuse = diffuse;
		vertices[1].diffuse = diffuse;
		vertices[2].diffuse = diffuse;
		vertices[3].diffuse = diffuse;
		vertices[0].position = TPosition(sx, sy, 0.0f);
		vertices[1].position = TPosition(ex, sy, 0.0f);
		vertices[2].position = TPosition(sx, ey, 0.0f);
		vertices[3].position = TPosition(ex, ey, 0.0f);

		SHADERMANAGER.SetDefaultTexture(0);

		CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT);
		if (CGraphicBase::SetPDTStream(vertices, 4))
			SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, 4, 0, 2);

		int ulbegin = CIME::GetULBegin();
		int ulend = CIME::GetULEnd();

		if(ulbegin < ulend)
		{
			__GetTextPos(curpos+ulbegin, &sx, &sy);
			__GetTextPos(curpos+ulend, &ex, &sy);

			sx += m_v3Position.x;
			sy += m_v3Position.y + m_textHeight;
			ex += m_v3Position.x;
			ey = sy + 2;

			vertices[0].diffuse = 0xFFFF0000;
			vertices[1].diffuse = 0xFFFF0000;
			vertices[2].diffuse = 0xFFFF0000;
			vertices[3].diffuse = 0xFFFF0000;
			vertices[0].position = TPosition(sx, sy, 0.0f);
			vertices[1].position = TPosition(ex, sy, 0.0f);
			vertices[2].position = TPosition(sx, ey, 0.0f);
			vertices[3].position = TPosition(ex, ey, 0.0f);

			SHADERMANAGER.DrawIndexedDynamic(TOPOLOGY_TRIANGLELIST, 0, 4, 2, c_FillRectIndices, DXGI_FORMAT_R16_UINT, vertices, sizeof(TPDTVertex));
		}
	}

	if (bPushed)
		SHADERMANAGER.PopState();
	if (SHADERMANAGER.IsInterfacePass())
		SHADERMANAGER.ApplyLockedInterfaceViewProj();

	SHADERMANAGER.SetFogEnabled(bFogEnable);
	SHADERMANAGER.SetLightingEnabled(bLighting);

	if (!m_hyperlinkVector.empty())
	{
		int lx = gs_mx - m_v3Position.x;
		int ly = gs_my - m_v3Position.y;

		if (GetDefaultCodePage() == CP_ARABIC)
		{
			lx = -lx;
			ly = -ly + m_textHeight;
		}

		if (lx >= 0 && ly >= 0 && lx < m_textWidth && ly < m_textHeight)
		{
			auto it = m_hyperlinkVector.begin();

			while (it != m_hyperlinkVector.end())
			{
				SHyperlink & link = *it++;
				if (lx >= link.sx && lx < link.ex)
				{
					gs_hyperlinkText = link.text;
					/*
					OutputDebugStringW(link.text.c_str());
					OutputDebugStringW(L"\n");
					*/
					break;
				}
			}
		}
	}

#ifdef ENABLE_EMOJI_SYSTEM
	if (m_emojiVector.empty() == false)
	{
		for(auto& rEmo : m_emojiVector)
		{
			if (rEmo.pInstance)
			{
				rEmo.pInstance->SetPosition(fStanX + rEmo.x, (fStanY + 7.0) - (rEmo.pInstance->GetHeight() / 2));
				// Must pass clip rect — without it key/emoji icons leak outside scroll windows (wiki shortcuts).
				rEmo.pInstance->Render(pClipRect);
			}
		}
	}
#endif
}

void CGraphicTextInstance::CreateSystem(UINT uCapacity)
{
	ms_kPool.Create(uCapacity);
}

void CGraphicTextInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

CGraphicTextInstance* CGraphicTextInstance::New()
{
	return ms_kPool.Alloc();
}

void CGraphicTextInstance::Delete(CGraphicTextInstance* pkInst)
{
	pkInst->Destroy();
	ms_kPool.Free(pkInst);
}

void CGraphicTextInstance::ShowCursor()
{
	m_isCursor = true;
}

void CGraphicTextInstance::HideCursor()
{
	m_isCursor = false;
}

void CGraphicTextInstance::ShowOutLine()
{
	m_isOutline = true;
}

void CGraphicTextInstance::HideOutLine()
{
	m_isOutline = false;
}

void CGraphicTextInstance::SetColor(DWORD color)
{
	if (m_dwTextColor != color)
	{
		for (int i = 0; i < m_pCharInfoVector.size(); ++i)
			if (m_dwColorInfoVector[i] == m_dwTextColor)
				m_dwColorInfoVector[i] = color;

		m_dwTextColor = color;
	}
}

void CGraphicTextInstance::SetColor(float r, float g, float b, float a)
{
	// DirectX::Color DWORD packs ABGR; vertex COLOR needs D3DCOLOR (B,G,R,A bytes).
	BYTE bytes[4] = { (BYTE)(255.0f * b), (BYTE)(255.0f * g), (BYTE)(255.0f * r), (BYTE)(255.0f * a) };
	SetColor(*(DWORD*)bytes);
}

void CGraphicTextInstance::SetOutLineColor(DWORD color)
{
	m_dwOutLineColor=color;
}

void CGraphicTextInstance::SetOutLineColor(float r, float g, float b, float a)
{
	BYTE bytes[4] = { (BYTE)(255.0f * b), (BYTE)(255.0f * g), (BYTE)(255.0f * r), (BYTE)(255.0f * a) };
	m_dwOutLineColor=*(DWORD*)bytes;
}

void CGraphicTextInstance::SetSecret(bool Value)
{
	m_isSecret = Value;
}

void CGraphicTextInstance::SetOutline(bool Value)
{
	m_isOutline = Value;
}

void CGraphicTextInstance::SetFeather(bool Value)
{
	if (Value)
	{
		m_fFontFeather = c_fFontFeather;
	}
	else
	{
		m_fFontFeather = 0.0f;
	}
}

void CGraphicTextInstance::SetMultiLine(bool Value)
{
	m_isMultiLine = Value;
}

void CGraphicTextInstance::SetHorizonalAlign(int hAlign)
{
	m_hAlign = hAlign;
}

void CGraphicTextInstance::SetVerticalAlign(int vAlign)
{
	m_vAlign = vAlign;
}

void CGraphicTextInstance::SetMax(int iMax)
{
	m_iMax = iMax;
}

void CGraphicTextInstance::SetLimitWidth(float fWidth)
{
	m_fLimitWidth = fWidth;
}

void CGraphicTextInstance::DebugFormatGlyphs(char* buf, size_t bufSize) const
{
	if (!buf || bufSize < 8)
		return;
	buf[0] = 0;
	char tmp[96];
	_snprintf(tmp, sizeof(tmp), "n=%u w=%u h=%u |",
		(unsigned)m_pCharInfoVector.size(), (unsigned)m_textWidth, (unsigned)m_textHeight);
	strncat(buf, tmp, bufSize - strlen(buf) - 1);

	const size_t n = m_pCharInfoVector.size();
	const size_t show = (n > 24) ? 24 : n;
	for (size_t i = 0; i < show; ++i)
	{
		const CGraphicFontTexture::TCharacterInfomation* p = m_pCharInfoVector[i];
		if (!p)
		{
			strncat(buf, " NULL", bufSize - strlen(buf) - 1);
			continue;
		}
		_snprintf(tmp, sizeof(tmp), " %d:%.0f", (int)p->width, p->advance);
		strncat(buf, tmp, bufSize - strlen(buf) - 1);
		if (p->right <= p->left || p->bottom <= p->top)
			strncat(buf, "!", bufSize - strlen(buf) - 1);
	}
	if (n > show)
		strncat(buf, " ...", bufSize - strlen(buf) - 1);
}

void CGraphicTextInstance::SetValueString(const std::string& c_stValue)
{
	if (0 == m_stText.compare(c_stValue))
		return;

	m_stText = c_stValue;
	m_isUpdate = false;
}

void CGraphicTextInstance::SetValue(const char* c_szText, size_t len)
{
	if (0 == m_stText.compare(c_szText))
		return;

	m_stText = c_szText;
	m_isUpdate = false;
}

void CGraphicTextInstance::SetPosition(float fx, float fy, float fz)
{
#ifdef ENABLE_UI_SCALE
	// Snap to physical pixels so POINT sampling doesn't drop rows/cols (taskbar/tooltip).
	{
		float raster = CGraphicFontTexture::ms_fDefaultRasterScale;
		if (raster > 0.0f && (raster < 0.995f || raster > 1.005f))
		{
			const float inv = 1.0f / raster;
			fx = floorf(fx * raster + 0.5f) * inv;
			fy = floorf(fy * raster + 0.5f) * inv;
		}
	}
#endif
	m_v3Position.x = fx;
	m_v3Position.y = fy;
	m_v3Position.z = fz;
}

void CGraphicTextInstance::SetTextPointer(CGraphicText* pText)
{
	m_roText = pText;
}

const std::string & CGraphicTextInstance::GetValueStringReference()
{
	return m_stText;
}

WORD CGraphicTextInstance::GetTextLineCount()
{
	CGraphicFontTexture::TCharacterInfomation* pCurCharInfo;
	CGraphicFontTexture::TPCharacterInfomationVector::iterator itor;

	float fx = 0.0f;
	WORD wLineCount = 1;
	for (itor=m_pCharInfoVector.begin(); itor!=m_pCharInfoVector.end(); ++itor)
	{
		pCurCharInfo = *itor;

		float fFontWidth=float(pCurCharInfo->width);
		float fFontAdvance=float(pCurCharInfo->advance);
		//float fFontHeight=float(pCurCharInfo->height);

		if (fx+fFontWidth > m_fLimitWidth)
		{
			fx = 0.0f;
			++wLineCount;
		}

		fx += fFontAdvance;
	}

	return wLineCount;
}

void CGraphicTextInstance::GetTextSize(int* pRetWidth, int* pRetHeight)
{
	*pRetWidth = m_textWidth;
	*pRetHeight = m_textHeight;
}

int CGraphicTextInstance::PixelPositionToCharacterPosition(int iPixelPosition)
{
	int icurPosition = 0;
	for (int i = 0; i < (int)m_pCharInfoVector.size(); ++i)
	{
		CGraphicFontTexture::TCharacterInfomation* pCurCharInfo = m_pCharInfoVector[i];
		icurPosition += pCurCharInfo->width;

		if (iPixelPosition < icurPosition)
			return i;
	}

	return -1;
}

int CGraphicTextInstance::GetHorizontalAlign()
{
	return m_hAlign;
}

#ifdef ENABLE_NEW_EVENT_STRUCT
WORD CGraphicTextInstance::GetLineHeight() const
{
	return m_textHeight;
}
#endif

void CGraphicTextInstance::__Initialize()
{
	m_roText = NULL;

	m_hAlign = HORIZONTAL_ALIGN_LEFT;
	m_vAlign = VERTICAL_ALIGN_TOP;

	m_iMax = 0;
	m_fLimitWidth = 1600.0f;

	m_isCursor = false;
	m_isSecret = false;
	m_isMultiLine = false;

	m_isOutline = false;
	m_fFontFeather = c_fFontFeather;

	m_isUpdate = false;

	m_textWidth = 0;
	m_textHeight = 0;

	m_v3Position.x = m_v3Position.y = m_v3Position.z = 0.0f;

	m_dwOutLineColor=0xff000000;
#ifdef ENABLE_MULTI_TEXTLINE
	m_isEnterToken = true;
	m_iLineHeight = 12;
	m_vLineCutPos.clear();
#endif
#ifdef INSIDE_RENDER
	m_bUseRenderingRect = false;
	memset(&m_RenderingRect, 0, sizeof(m_RenderingRect));
	memset(&m_renderBox, 0, sizeof(m_renderBox));
	m_startPos = m_endPos = 0;
	m_isFixedRenderPos = false;
#endif
}

void CGraphicTextInstance::Destroy()
{
	m_stText="";
	m_pCharInfoVector.clear();
	m_dwColorInfoVector.clear();
	m_hyperlinkVector.clear();
#ifdef ENABLE_EMOJI_SYSTEM
	for (auto & rEmo : m_emojiVector)
	{
		if (rEmo.pInstance)
			CGraphicImageInstance::Delete(rEmo.pInstance);
	}
	m_emojiVector.clear();
#endif

	__Initialize();
}

CGraphicTextInstance::CGraphicTextInstance()
{
	__Initialize();
}

CGraphicTextInstance::~CGraphicTextInstance()
{
	Destroy();
}

#ifdef ENABLE_FIX_MOBS_LAG
std::vector<CGraphicFontTexture*> s_fontTextureList;

void CGraphicTextInstance::CleanupFontCache()
{
	for (size_t i = 0; i < s_fontTextureList.size(); ++i)
	{
		CGraphicFontTexture* pFont = s_fontTextureList[i];
		if (pFont)
			pFont->CleanupCache();
	}
}
#endif

#ifdef INSIDE_RENDER
bool CGraphicTextInstance::IsShowCursor()
{
	return m_isCursor != false;
}

void CGraphicTextInstance::iSetRenderingRect(int iLeft, int iTop, int iRight, int iBottom)
{
	if (m_textWidth == 0 || m_textHeight == 0)
		return;

	m_bUseRenderingRect = true;
	m_RenderingRect.left = iLeft;
	m_RenderingRect.top = iTop;
	m_RenderingRect.right = iRight;
	m_RenderingRect.bottom = iBottom;
}

void CGraphicTextInstance::SetRenderBox(RECT& renderBox)
{
	memcpy(&m_renderBox, &renderBox, sizeof(m_renderBox));
}
#endif

#ifdef ENABLE_SUNG_MAHI_TOWER
void CGraphicTextInstance::GetCharacterWidth(short* sWidth)
{
	*sWidth = 0;
	if (m_pCharInfoVector.empty())
		return;
	*sWidth = m_pCharInfoVector[0]->width;
}
#endif

#ifdef ENABLE_MULTI_TEXTLINE
void CGraphicTextInstance::DisableEnterToken()
{
	m_isEnterToken = false;
}

void CGraphicTextInstance::SetLineHeight(int iHeight)
{
	m_iLineHeight = iHeight;
}

int CGraphicTextInstance::GetLineHeight()
{
	return m_iLineHeight;
}
#endif

//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
