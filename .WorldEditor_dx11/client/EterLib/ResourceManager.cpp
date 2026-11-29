#include "StdAfx.h"
#include <io.h>
#include <stdio.h>
#include "../EterBase/CRC32.h"
#include "../EterBase/Stl.h"
#include "../EterBase/Timer.h"
#include "../EterBase/StartupLoadSync.h"
#include "../EterBase/ClientPath.h"
#include "../EterPack/EterPackManager.h"
#include "../UserInterface/Locale_inc.h"

#include "ResourceManager.h"
#include "GrpImage.h"
#include "GrpSubImage.h"

int g_iLoadingDelayTime = 1;

const long c_Deleting_Wait_Time = 30000;
const long c_DeletingCountPerFrame = 30;
const long c_Reference_Decrease_Wait_Time = 30000;

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
void CResourceManager::BeginResourceListCapture()
{
	m_bCapturingResourceList = true;
	m_capturePaths.clear();
}

void CResourceManager::NoteResourcePath(const char* c_szFileName)
{
	if (!m_bCapturingResourceList || !c_szFileName || !*c_szFileName)
		return;
	m_capturePaths.insert(c_szFileName);
}

void CResourceManager::SeedUiResourcePath(const char* c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
		return;
	// Do not mark dirty — seeding from the same file we might flush must not reopen it.
	m_uiPaths.insert(c_szFileName);
}

void CResourceManager::NoteUiResourcePath(const char* c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
		return;
	if (m_uiPaths.insert(c_szFileName).second)
	{
		m_bUiPathsDirty = true;
		// Throttled flush — avoid fopen spam while UI loads hundreds of images.
		static DWORD s_lastFlushTry = 0;
		const DWORD now = GetTickCount();
		if (m_uiPaths.size() >= 8 && (now - s_lastFlushTry) >= 2000)
		{
			s_lastFlushTry = now;
			FlushUiResourceList();
		}
	}
}

void CResourceManager::EndResourceListCaptureSave(const char* c_szFilePath)
{
	m_bCapturingResourceList = false;
	if (!c_szFilePath || !*c_szFilePath || m_capturePaths.empty())
	{
		m_capturePaths.clear();
		return;
	}

	char szAbs[MAX_PATH];
	ClientPath_MakeUnderRoot(c_szFilePath, szAbs, sizeof(szAbs));
	{
		char szDir[MAX_PATH];
		strncpy(szDir, szAbs, MAX_PATH - 1);
		szDir[MAX_PATH - 1] = '\0';
		char* slash = strrchr(szDir, '\\');
		if (slash)
		{
			*slash = '\0';
			ClientPath_EnsureDir(szDir);
		}
	}

	FILE* fp = nullptr;
	if (fopen_s(&fp, szAbs, "w") != 0 || !fp)
	{
		m_capturePaths.clear();
		return;
	}
	for (const auto& path : m_capturePaths)
		fprintf(fp, "%s\n", path.c_str());
	fclose(fp);
	m_capturePaths.clear();
}

void CResourceManager::FlushUiResourceList()
{
	if (!m_bUiPathsDirty || m_uiPaths.empty())
		return;

	static DWORD s_nextRetryMs = 0;
	static bool s_loggedFail = false;
	const DWORD now = GetTickCount();
	if (s_nextRetryMs && now < s_nextRetryMs)
		return;

	ClientPath_EnsureDirUnderRoot(CLIENT_CACHE_DIR);
	ClientPath_EnsureDirUnderRoot(CLIENT_UI_CACHE_DIR);

	char szPath[MAX_PATH];
	char szTmp[MAX_PATH];
	ClientPath_MakeUnderRoot(CLIENT_UI_CACHE_DIR "\\interface_images.txt", szPath, sizeof(szPath));
	ClientPath_MakeUnderRoot(CLIENT_UI_CACHE_DIR "\\interface_images.tmp", szTmp, sizeof(szTmp));

	// Write temp then rename — avoids ERROR_SHARING_VIOLATION (32) if list is open for read.
	FILE* fp = nullptr;
	const errno_t err = fopen_s(&fp, szTmp, "w");
	if (err != 0 || !fp)
	{
		s_nextRetryMs = now + 10000;
		if (!s_loggedFail)
		{
			TraceError("FlushUiResourceList: cannot write %s (err=%d GetLastError=%lu)",
				szTmp, (int)err, GetLastError());
			s_loggedFail = true;
		}
		return;
	}
	for (const auto& path : m_uiPaths)
		fprintf(fp, "%s\n", path.c_str());
	fclose(fp);

	if (!MoveFileExA(szTmp, szPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
	{
		const DWORD gle = GetLastError();
		DeleteFileA(szTmp);
		s_nextRetryMs = now + 10000;
		if (!s_loggedFail)
		{
			TraceError("FlushUiResourceList: cannot replace %s (GetLastError=%lu)", szPath, gle);
			s_loggedFail = true;
		}
		return;
	}

	m_bUiPathsDirty = false;
	s_nextRetryMs = 0;
	s_loggedFail = false;
}

bool CResourceManager::PreloadResourceListFile(const char* c_szFilePath, DWORD dwBudgetMs, DWORD dwMaxLoads)
{
	if (!c_szFilePath || !*c_szFilePath)
		return true;

	char szAbs[MAX_PATH];
	ClientPath_MakeUnderRoot(c_szFilePath, szAbs, sizeof(szAbs));

	FILE* fp = nullptr;
	if (fopen_s(&fp, szAbs, "r") != 0 || !fp)
		return true;

	const DWORD t0 = ELTimer_GetMSec();
	DWORD loads = 0;
	char line[1024];
	bool done = true;
	while (fgets(line, sizeof(line), fp))
	{
		size_t len = strlen(line);
		while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r' || line[len - 1] == ' '))
			line[--len] = '\0';
		if (len == 0 || line[0] == '#')
			continue;

		GetResourcePointer(line);
		++loads;
		if (loads >= dwMaxLoads || (ELTimer_GetMSec() - t0) >= dwBudgetMs)
		{
			done = false;
			break;
		}
	}
	fclose(fp);
	return done;
}
#endif

void CResourceManager::LoadStaticCache(const char* c_szFileName)
{
	auto pkRes = GetResourcePointer(c_szFileName);
	if (!pkRes)
	{
		Lognf(1, "CResourceManager::LoadStaticCache %s - FAILED", c_szFileName);
		return;
	}

	const auto& dwCacheKey = GetCRC32(c_szFileName, strlen(c_szFileName));
	if (m_pCacheMap.end() != m_pCacheMap.find(dwCacheKey))
		return;

	pkRes->AddReference();
	m_pCacheMap.insert(TResourcePointerMap::value_type(dwCacheKey, pkRes));
}

void CResourceManager::LoadMotionFile(const std::string& stMotionFileName)
{
    if (stMotionFileName.empty())
    {
        return;
    }

    const char* c_pszMotionFileName = nullptr;
    const auto& dwFileCRC = __GetFileCRC(stMotionFileName.c_str(), &c_pszMotionFileName);

    const auto& dwMotionCacheKey = GetCRC32(stMotionFileName.c_str(), strlen(stMotionFileName.c_str()));
    if (m_pCacheMap.end() != m_pCacheMap.find(dwMotionCacheKey))
    {
        return;
    }

    auto pkResourcePtr = FindResourcePointer(dwFileCRC);
    if (pkResourcePtr)
    {
        pkResourcePtr->AddReference();
        m_pCacheMap.insert(TResourcePointerMap::value_type(dwMotionCacheKey, pkResourcePtr));
    }
    else
    {
        CResource* (*pResource) (const char*) = nullptr;
        const auto& c_pszExt = strrchr(c_pszMotionFileName, '.');
        if (c_pszExt)
        {
            static char s_szFileExt[8 + 1];
            strncpy(s_szFileExt, c_pszExt + 1, 8);

            const auto& f = m_pResNewFuncMap.find(s_szFileExt);
            if (m_pResNewFuncMap.end() != f)
            {
                pResource = f->second;
            }
        }

        if (pResource)
        {
            pkResourcePtr = InsertResourcePointer(dwFileCRC, pResource(c_pszMotionFileName));
            pkResourcePtr->AddReference();
            m_pCacheMap.insert(TResourcePointerMap::value_type(dwMotionCacheKey, pkResourcePtr));
        }
    }
}

void CResourceManager::__DestroyCacheMap()
{
	for (auto& i : m_pCacheMap)
		i.second->Release();

	m_pCacheMap.clear();
}

void CResourceManager::__DestroyDeletingResourceMap()
{
	Tracenf("CResourceManager::__DestroyDeletingResourceMap %d", m_ResourceDeletingMap.size());
	for (auto& i : m_ResourceDeletingMap)
		(i.first)->Clear();

	m_ResourceDeletingMap.clear();
}

void CResourceManager::__DestroyResourceMap()
{
	Tracenf("CResourceManager::__DestroyResourceMap %d", m_pResMap.size());
	for (auto i : m_pResMap)
		i.second->Clear();

	stl_wipe_second(m_pResMap);
}

void CResourceManager::DestroyDeletingList()
{
	CResource::SetDeleteImmediately(true);

	__DestroyCacheMap();
	__DestroyDeletingResourceMap();
}

void CResourceManager::Destroy()
{
	assert(m_ResourceDeletingMap.empty() && "CResourceManager::Destroy - YOU MUST CALL DestroyDeletingList");
	__DestroyResourceMap();
}

void CResourceManager::RegisterResourceNewFunctionPointer(const char* c_szFileExt, CResource* (*pNewFunc)(const char* c_szFileName))
{
	m_pResNewFuncMap[c_szFileExt] = pNewFunc;
}

void CResourceManager::RegisterResourceNewFunctionByTypePointer(const int iType, CResource* (*pNewFunc) (const char* c_szFileName))
{
	assert(iType >= 0);
	m_pResNewFuncByTypeMap[iType] = pNewFunc;
}

CResource* CResourceManager::InsertResourcePointer(const DWORD dwFileCRC, CResource* pResource)
{
	StartupLoadLock lock;
	const auto& itor = m_pResMap.find(dwFileCRC);
	if (m_pResMap.end() != itor)
	{
		TraceError("CResource::InsertResourcePointer: %s is already registered\n", pResource->GetFileName());
		assert(!"CResource::InsertResourcePointer: Resource already resistered");
		delete pResource;
		return itor->second;
	}

	m_pResMap.insert(TResourcePointerMap::value_type(dwFileCRC, pResource));
	return pResource;
}

int __ConvertPathName(const char* c_szPathName, char* pszRetPathName, int retLen)
{
	int len = 0;
	for (auto pc = c_szPathName; *pc && len < retLen; ++pc, ++len)
	{
		if (*pc == '/')
			*(pszRetPathName++) = '\\';
		else
			*(pszRetPathName++) = static_cast<char>(korean_tolower(*pc));
	}

	*pszRetPathName = '\0';
	return len;
}

CResource* CResourceManager::GetTypeResourcePointer(const char* c_szFileName, const int iType)
{
	if (!c_szFileName || !*c_szFileName)
	{
		assert(c_szFileName != nullptr && *c_szFileName != '\0');
		return nullptr;
	}

	const char* c_pszFile = nullptr;
	const auto& dwFileCRC = __GetFileCRC(c_szFileName, &c_pszFile);

	const auto& pResource = FindResourcePointer(dwFileCRC);
	if (pResource)
		return pResource;

	CResource* (*newFunc) (const char*) = nullptr;
	if (iType != -1)
	{
		const auto& f = m_pResNewFuncByTypeMap.find(iType);
		if (m_pResNewFuncByTypeMap.end() != f)
			newFunc = f->second;
	}
	else
	{
		const char* pcFileExt = strrchr(c_pszFile, '.');
		if (pcFileExt)
		{
			static char s_szFileExt[8 + 1];
			strncpy(s_szFileExt, pcFileExt + 1, 8);

			const auto& f = m_pResNewFuncMap.find(s_szFileExt);
			if (m_pResNewFuncMap.end() != f)
				newFunc = f->second;
		}
	}

	if (!newFunc)
	{
		TraceError("ResourceManager::GetResourcePointer: NOT SUPPORT FILE %s", c_pszFile);
		return nullptr;
	}

	return InsertResourcePointer(dwFileCRC, newFunc(c_pszFile));
}

CResource* CResourceManager::GetResourcePointer(const char* c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
	{
		TraceError("CResourceManager::GetResourcePointer: filename error!");
		return nullptr;
	}

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
	NoteResourcePath(c_szFileName);
#endif

	const char* c_pszFile = nullptr;
	const auto& dwFileCRC = __GetFileCRC(c_szFileName, &c_pszFile);

	{
		StartupLoadLock lock;
		auto pResource = FindResourcePointer(dwFileCRC);
		if (pResource)
			return pResource;
	}

	const auto pcFileExt = strrchr(c_pszFile, '.');

	// Release too: missing textures/effects must appear in syserr.txt
	if (!IsFileExist(c_szFileName, __FUNCTION__))
	{
		if (pcFileExt == nullptr || (stricmp(pcFileExt, ".fnt") != 0)) {
			TraceError("CResourceManager::GetResourcePointer: File not exist %s", c_szFileName);
		}
	}

	CResource* (*newFunc) (const char*) = nullptr;
	if (pcFileExt)
	{
		char s_szFileExt[8 + 1];
		strncpy(s_szFileExt, pcFileExt + 1, 8);
		s_szFileExt[8] = '\0';

		StartupLoadLock lock;
		const auto& f = m_pResNewFuncMap.find(s_szFileExt);
		if (m_pResNewFuncMap.end() != f)
			newFunc = f->second;
	}

	if (!newFunc)
	{
		TraceError("ResourceManager::GetResourcePointer: NOT SUPPORT FILE %s", c_pszFile);
		return nullptr;
	}

	// InsertResourcePointer locks internally; double-check race between threads.
	{
		StartupLoadLock lock;
		auto pExisting = FindResourcePointer(dwFileCRC);
		if (pExisting)
			return pExisting;
	}

	return InsertResourcePointer(dwFileCRC, newFunc(c_pszFile));
}

CResource* CResourceManager::FindResourcePointer(const DWORD dwFileCRC)
{
	StartupLoadLock lock;
	const auto& itor = m_pResMap.find(dwFileCRC);
	if (m_pResMap.end() == itor)
		return nullptr;

	return itor->second;
}

bool CResourceManager::isResourcePointerData(const DWORD dwFileCRC)
{
	const auto& itor = m_pResMap.find(dwFileCRC);
	if (m_pResMap.end() == itor)
		return false;

	return (itor->second)->IsData();
}

DWORD CResourceManager::__GetFileCRC(const char* c_szFileName, const char** c_ppszLowerFileName)
{
	// thread_local: safe for parallel race preload (was process-static).
	static thread_local char s_szFullPathFileName[MAX_PATH];
	const auto src = c_szFileName;
	auto dst = s_szFullPathFileName;
	auto len = 0;

	while (src[len] && len < MAX_PATH - 1)
	{
		if (src[len] == '/')
			dst[len] = '\\';
		else
			dst[len] = static_cast<char>(korean_tolower(src[len]));

		++len;
	}

	dst[len] = '\0';

	if (c_ppszLowerFileName)
		*c_ppszLowerFileName = &s_szFullPathFileName[0];

	return (GetCRC32(s_szFullPathFileName, len));
}

typedef struct SDumpData
{
	const char* filename;
	float			KB;
	DWORD			cost;
} TDumpData;

bool DumpKBCompare(const TDumpData& lhs, const TDumpData& rhs)
{
	return (lhs.KB > rhs.KB);
}

bool DumpCostCompare(const TDumpData& lhs, const TDumpData& rhs)
{
	return (lhs.cost > rhs.cost);
}

struct FDumpPrint
{
	FILE* m_fp;
	static float m_totalKB;

	void operator () (const TDumpData& data) const
	{
		m_totalKB += data.KB;
		fprintf(m_fp, "%6.1f %s\n", data.KB, data.filename);
	}
};

float FDumpPrint::m_totalKB;

struct FDumpCostPrint
{
	FILE* m_fp;
	void operator() (const TDumpData& data) const
	{
		fprintf(m_fp, "%-4d %s\n", data.cost, data.filename);
	}
};

void CResourceManager::DumpFileListToTextFile(const char* c_szFileName)
{
	std::vector<TDumpData> dumpVector;
	for (auto& i : m_pResMap)
	{
		const auto& pResource = i.second;
		if (pResource->IsEmpty())
			continue;

		TDumpData data;
		data.filename = pResource->GetFileName();

		int iFileSize;
		const char* ext = strrchr(data.filename, '.');
		if (pResource->IsType(CGraphicImage::Type()) && strnicmp(ext, ".sub", 4))
			iFileSize = dynamic_cast<CGraphicImage*>(pResource)->GetWidth() * dynamic_cast<CGraphicImage*>(pResource)->GetHeight() * 4;
		else
		{
			const auto fp2 = fopen(data.filename, "rb");
			if (fp2)
			{
				fseek(fp2, 0L, SEEK_END);
				iFileSize = ftell(fp2);
				fclose(fp2);
			}
			else
				iFileSize = 0;
		}

		data.KB = static_cast<float>(iFileSize) / static_cast<float>(1024);
		data.cost = pResource->GetLoadCostMilliSecond();

		dumpVector.push_back(data);
	}

	const auto fp = fopen(c_szFileName, "w");
	if (fp)
	{
		std::sort(dumpVector.begin(), dumpVector.end(), DumpKBCompare);

		FDumpPrint DumpPrint{};
		DumpPrint.m_fp = fp;
		FDumpPrint::m_totalKB = 0;

		std::for_each(dumpVector.begin(), dumpVector.end(), DumpPrint);
		fprintf(fp, "total: %.2fmb", FDumpPrint::m_totalKB / 1024.0f);

		FDumpCostPrint DumpCostPrint{};
		DumpCostPrint.m_fp = fp;

		std::sort(dumpVector.begin(), dumpVector.end(), DumpCostCompare);
		std::for_each(dumpVector.begin(), dumpVector.end(), DumpCostPrint);
		fprintf(fp, "total: %.2fmb", FDumpPrint::m_totalKB / 1024.0f);

		fclose(fp);
	}
}

bool CResourceManager::IsFileExist(const char* c_szFileName, const char* func)
{
	return CEterPackManager::Instance().isExist(c_szFileName, func, false);
}

void CResourceManager::RestoreDeviceObjects()
{
	// Do NOT DestroyDeviceObjects() everything first.
	// That wiped healthy GPU textures and forced a second pack Get that fails
	// for many absolute "d:\ymir work\..." DDS paths → black meshes/effects.
	// CreateDeviceObjects is idempotent: uploads deferred data / recreates only if missing.
	// Skip STATE_EMPTY: GetResourcePointer inserts before first CRef Load/OnLoad.
	std::set<CResource*> processed;

	auto recreateMap = [&](TResourcePointerMap& resourceMap, bool subImagesOnly)
	{
		for (auto& entry : resourceMap)
		{
			CResource* pResource = entry.second;
			if (!pResource || processed.count(pResource))
				continue;

			if (!pResource->IsData())
				continue;

			const bool isSubImage = pResource->IsType(CGraphicSubImage::Type());
			if (subImagesOnly != isSubImage)
				continue;

			processed.insert(pResource);
			if (!pResource->CreateDeviceObjects())
				TraceError("CResourceManager::RestoreDeviceObjects failed: %s", pResource->GetFileName());
		}
	};

	recreateMap(m_pResMap, false);
	recreateMap(m_pCacheMap, false);

	processed.clear();

	recreateMap(m_pResMap, true);
	recreateMap(m_pCacheMap, true);
}

void CResourceManager::ReloadImagesForTextureQuality()
{
	std::set<CResource*> processed;

	auto visit = [&](TResourcePointerMap& resourceMap, bool subImagesOnly)
	{
		for (auto& entry : resourceMap)
		{
			CResource* pResource = entry.second;
			if (!pResource || processed.count(pResource))
				continue;
			if (!pResource->IsData())
				continue;

			const bool isSubImage = pResource->IsType(CGraphicSubImage::Type());
			if (subImagesOnly != isSubImage)
				continue;
			if (!isSubImage && !pResource->IsType(CGraphicImage::Type()))
				continue;

			processed.insert(pResource);
			if (isSubImage)
			{
				// Sub-images keep their own AddRef of the parent SRV. Rebind after the parent upload.
				static_cast<CGraphicSubImage*>(pResource)->CreateDeviceObjects();
			}
			else
			{
				static_cast<CGraphicImage*>(pResource)->ReloadForTextureQuality();
			}
		}
	};

	visit(m_pResMap, false);
	visit(m_pCacheMap, false);
	processed.clear();
	visit(m_pResMap, true);
	visit(m_pCacheMap, true);
}

void CResourceManager::Update()
{
#ifdef ENABLE_TEXTURE_STREAMING
	CGraphicImage::ProcessTextureUploadQueue(TEXTURE_STREAM_BUDGET_MS, TEXTURE_STREAM_MAX_UPLOADS);
#endif
#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
	// Throttled flush — login UI loads many buttons before Destroy ever runs.
	{
		static DWORD s_dwLastUiFlush = 0;
		const DWORD now = ELTimer_GetMSec();
		if (m_bUiPathsDirty && m_uiPaths.size() > 0 && (now - s_dwLastUiFlush) >= 2000)
		{
			FlushUiResourceList();
			s_dwLastUiFlush = now;
		}
	}
#endif

	const auto& dwCurrentTime = ELTimer_GetMSec();
	auto iCount = 0;

	auto itor = m_ResourceDeletingMap.begin();
	while (itor != m_ResourceDeletingMap.end())
	{
		const auto& pResource = itor->first;
		if (dwCurrentTime >= itor->second)
		{
			if (pResource->canDestroy())
				pResource->Clear();

			itor = m_ResourceDeletingMap.erase(itor);
			if (++iCount >= c_DeletingCountPerFrame)
				break;
		}
		else
			++itor;
	}
}

void CResourceManager::ReserveDeletingResource(CResource* pResource)
{
	m_ResourceDeletingMap.insert(TResourceDeletingMap::value_type(pResource, ELTimer_GetMSec() + c_Deleting_Wait_Time));
}

bool CResourceManager::LoadGraphicThing(CGraphicThing* pResource, int iSize, const void* c_pvBuf, const std::string& sFileName)
{
    if (!pResource)
    {
        return false;
    }

    if (!c_pvBuf)
    {
        return false;
    }

    TResourceGrannyCacheMap::const_iterator it = m_pGrannyCacheMap.find(sFileName);
    if (it != m_pGrannyCacheMap.end())
    {
        pResource->LoadNew(it->second, true);
        return true;
    }

    const DWORD dwCurrentTime = ELTimer_GetMSec();

    granny_file* pgrnFile = GrannyReadEntireFileFromMemory(iSize, (void*)c_pvBuf);
    if (!pgrnFile)
    {
        return false;
    }

    if ((ELTimer_GetMSec() - dwCurrentTime) < 2)
    {
        pResource->LoadNew(pgrnFile, false);
    }
    else
    {
        pResource->LoadNew(pgrnFile, true);
        m_pGrannyCacheMap.insert(TResourceGrannyCacheMap::value_type(sFileName, pgrnFile));
    }

    return true;
}

void CResourceManager::BeginThreadLoading()
{
}

void CResourceManager::EndThreadLoading()
{
}

CResourceManager::CResourceManager()
= default;

CResourceManager::~CResourceManager()
{
    for (TResourceGrannyCacheMap::const_iterator it = m_pGrannyCacheMap.begin(); it != m_pGrannyCacheMap.end(); ++it)
    {
        granny_file* grnFile = it->second;
        if (!grnFile)
        {
            continue;
        }

        GrannyFreeFileSection(grnFile, GrannyStandardRigidVertexSection);
        GrannyFreeFileSection(grnFile, GrannyStandardRigidIndexSection);
        GrannyFreeFileSection(grnFile, GrannyStandardDeformableIndexSection);
        GrannyFreeFileSection(grnFile, GrannyStandardTextureSection);
        GrannyFreeFile(grnFile);
    }

    m_pGrannyCacheMap.clear();

    Destroy();
}
