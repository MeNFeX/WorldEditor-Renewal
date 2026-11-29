#pragma once

#ifdef ENABLE_ITEM_STICKER_SYSTEM

#include "../../share/m2_item_sticker.hpp"
#include <string>
#include <map>

class CGraphicTexture;

class CStickerCatalog : public CSingleton<CStickerCatalog>
{
public:
	struct SStickerEntry
	{
		DWORD dwVnum;
		std::string strTexture;
		WORD wDefaultScale;
		WORD wMinScale;
		WORD wMaxScale;
	};

	bool Load();
	const SStickerEntry* GetEntry(DWORD dwVnum) const;
	std::string GetTexturePath(DWORD dwVnum) const;
	// DDS/static via ResourceManager, GIF via GifCache animated frame.
	CGraphicTexture* GetRenderTexture(DWORD dwVnum) const;

private:
	std::map<DWORD, SStickerEntry> m_mapEntries;
};

#endif
