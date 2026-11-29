#pragma once

#include "Resource.h"
#include "FileLoaderThread.h"
#ifdef ENABLE_BUFFER_POOL
#include "BufferPool.h"
#endif
#ifdef ENABLE_TEXTURE_CACHE
#include "TextureCache.h"
#endif

#include "../EterGrnLib/Thing.h"

#include <set>
#include <map>
#include <string>

class CResourceManager : public CSingleton<CResourceManager>
{
public:
	CResourceManager();
	virtual ~CResourceManager();

	void		LoadStaticCache(const char* c_szFileName);
    void LoadMotionFile(const std::string& c_szFileName);

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
	// Disk preload lists (cache/map/*.txt, cache/ui/interface_images.txt).
	void		BeginResourceListCapture();
	void		EndResourceListCaptureSave(const char* c_szFilePath);
	void		NoteResourcePath(const char* c_szFileName);
	void		NoteUiResourcePath(const char* c_szFileName);
	void		SeedUiResourcePath(const char* c_szFileName); // insert only — no flush (safe while file open)
	void		FlushUiResourceList();
	// Returns true when the whole list was processed within budget.
	bool		PreloadResourceListFile(const char* c_szFilePath, DWORD dwBudgetMs, DWORD dwMaxLoads);
#endif

	void		DestroyDeletingList();
	void		Destroy();

	static void		BeginThreadLoading();
	static void		EndThreadLoading();

	CResource* InsertResourcePointer(const DWORD dwFileCRC, CResource* pResource);
	CResource* FindResourcePointer(const DWORD dwFileCRC);
	CResource* GetResourcePointer(const char* c_szFileName);
	CResource* GetTypeResourcePointer(const char* c_szFileName, const int iType = -1);

	bool		isResourcePointerData(const DWORD dwFileCRC);

	void		RegisterResourceNewFunctionPointer(const char* c_szFileExt, CResource* (*pResNewFunc)(const char* c_szFileName));
	void		RegisterResourceNewFunctionByTypePointer(const int iType, CResource* (*pNewFunc) (const char* c_szFileName));

	void		DumpFileListToTextFile(const char* c_szFileName);
	static bool		IsFileExist(const char* c_szFileName, const char* func);
	void			RestoreDeviceObjects();
	void			ReloadImagesForTextureQuality();

#ifdef ENABLE_BUFFER_POOL
	// Buffer pool for file I/O allocation reuse
	CBufferPool&	GetBufferPool() { return m_bufferPool; }
#endif

#ifdef ENABLE_TEXTURE_CACHE
	// LRU texture cache for decoded texture pixels
	CTextureCache&	GetTextureCache() { return m_textureCache; }
#endif

	void		Update();
	void		ReserveDeletingResource(CResource* pResource);
    bool LoadGraphicThing(CGraphicThing* pResource, int iSize, const void* c_pvBuf, const std::string& sFileName);

#ifdef ENABLE_DEBUG_OVERLAY
	size_t		GetLoadedGR2Count() const { return m_pGrannyCacheMap.size(); }
	size_t		GetTotalResourceCount() const { return m_pResMap.size(); }
#endif

protected:
	void		__DestroyDeletingResourceMap();
	void		__DestroyResourceMap();
	void		__DestroyCacheMap();

	static DWORD	__GetFileCRC(const char* c_szFileName, const char** c_pszLowerFile = nullptr);

protected:
	typedef std::map<DWORD, CResource*>									TResourcePointerMap;
	typedef std::map<std::string, CResource* (*)(const char*)>				TResourceNewFunctionPointerMap;
	typedef std::map<int, CResource* (*)(const char*)>						TResourceNewFunctionByTypePointerMap;
	typedef std::map<CResource*, DWORD>									TResourceDeletingMap;
	typedef std::map<DWORD, std::string>									TResourceRequestMap;
	typedef std::map<long, CResource*>										TResourceRefDecreaseWaitingMap;
    typedef std::map<std::string, granny_file*> TResourceGrannyCacheMap;

protected:
#ifdef ENABLE_BUFFER_POOL
	CBufferPool								m_bufferPool;
#endif
#ifdef ENABLE_TEXTURE_CACHE
	CTextureCache							m_textureCache;
#endif

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
	bool									m_bCapturingResourceList = false;
	std::set<std::string>					m_capturePaths;
	std::set<std::string>					m_uiPaths;
	bool									m_bUiPathsDirty = false;
#endif

	TResourcePointerMap						m_pCacheMap;
	TResourcePointerMap						m_pResMap;
	TResourceNewFunctionPointerMap			m_pResNewFuncMap;
	TResourceNewFunctionByTypePointerMap	m_pResNewFuncByTypeMap;
	TResourceDeletingMap					m_ResourceDeletingMap;
	TResourceRequestMap						m_RequestMap;
	TResourceRequestMap						m_WaitingMap;
	TResourceRefDecreaseWaitingMap			m_pResRefDecreaseWaitingMap;
    TResourceGrannyCacheMap m_pGrannyCacheMap;
};

extern int g_iLoadingDelayTime;
