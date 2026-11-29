#include "StdAfx.h"

#ifdef ENABLE_ITEM_STICKER_SYSTEM

#include "StickerCatalog.h"
#include "../EterPack/EterPackManager.h"
#include "../EterLib/GrpImage.h"
#include "../EterLib/GrpTexture.h"
#include "../EterLib/ResourceManager.h"
#include "../EterPythonLib/GifCache.h"
#include <json.hpp>

namespace
{
	bool IsGifTexturePath(const std::string& path)
	{
		if (path.length() < 4)
			return false;
		return _stricmp(path.c_str() + path.length() - 4, ".gif") == 0;
	}
}

bool CStickerCatalog::Load()
{
	m_mapEntries.clear();

	const char* c_szPath = "locale/common/sticker_catalog.json";
	CMappedFile file;
	LPCVOID pvData;

	if (!CEterPackManager::Instance().Get(file, c_szPath, &pvData, __FUNCTION__))
	{
		TraceError("StickerCatalog: cannot load %s", c_szPath);
		return false;
	}

	try
	{
		const std::string content(static_cast<const char*>(pvData), file.Size());
		const nlohmann::json root = nlohmann::json::parse(content);

		if (!root.contains("stickers") || !root["stickers"].is_array())
		{
			TraceError("StickerCatalog: invalid json format");
			return false;
		}

		for (const auto& entry : root["stickers"])
		{
			SStickerEntry sticker;
			sticker.dwVnum = entry.value("itemVnum", 0);
			sticker.strTexture = entry.value("texture", std::string());
			sticker.wDefaultScale = STICKER_DEFAULT_SCALE;
			sticker.wMinScale = STICKER_MIN_SCALE;
			sticker.wMaxScale = STICKER_MAX_SCALE;

			if (entry.contains("defaultScale"))
				sticker.wDefaultScale = (WORD)(entry["defaultScale"].get<float>() * 10000.0f);
			if (entry.contains("minScale"))
				sticker.wMinScale = (WORD)(entry["minScale"].get<float>() * 10000.0f);
			if (entry.contains("maxScale"))
				sticker.wMaxScale = (WORD)(entry["maxScale"].get<float>() * 10000.0f);

			if (sticker.dwVnum != 0 && !sticker.strTexture.empty())
				m_mapEntries[sticker.dwVnum] = sticker;
		}
	}
	catch (...)
	{
		TraceError("StickerCatalog: json parse failed");
		return false;
	}

	Tracef("StickerCatalog loaded %u entries from %s\n", m_mapEntries.size(), c_szPath);
	return true;
}

const CStickerCatalog::SStickerEntry* CStickerCatalog::GetEntry(DWORD dwVnum) const
{
	const auto it = m_mapEntries.find(dwVnum);
	if (it == m_mapEntries.end())
		return NULL;
	return &it->second;
}

std::string CStickerCatalog::GetTexturePath(DWORD dwVnum) const
{
	const SStickerEntry* pEntry = GetEntry(dwVnum);
	if (!pEntry)
		return std::string();
	return pEntry->strTexture;
}

CGraphicTexture* CStickerCatalog::GetRenderTexture(DWORD dwVnum) const
{
	const std::string path = GetTexturePath(dwVnum);
	if (path.empty())
		return nullptr;

	if (IsGifTexturePath(path))
		return GifCache_GetAnimatedFrameTexture(path.c_str());

	CResource* pResource = CResourceManager::instance().GetResourcePointer(path.c_str());
	if (!pResource || !pResource->IsType(CGraphicImage::Type()))
		return nullptr;

	CGraphicImage* pImage = static_cast<CGraphicImage*>(pResource);
	if (!pImage->IsData())
		pImage->Load();
	if (!pImage->EnsureTextureReady())
		return nullptr;

	CGraphicTexture* pTexture = pImage->GetTexturePointer();
	if (!pTexture || !pTexture->GetD3DTexture())
		return nullptr;
	return pTexture;
}

#endif
