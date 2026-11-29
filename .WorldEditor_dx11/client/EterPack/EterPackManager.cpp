#include "StdAfx.h"

#include <io.h>

#include "EterPackManager.h"

#include "../eterBase/Debug.h"
#include "../eterBase/ClientPath.h"
#include "FileSystem.h"
#include "../UserInterface/Locale_inc.h"


const char* white_file_list[] = {"logininfo.xml", "media\\mark\\10_0.tga"};

bool isWhiteFile (std::string stFilename)
{
	for (auto whiteFile : white_file_list)
	{
		if (stricmp (stFilename.c_str(), whiteFile) == 0)
		{
			return true;
		}
	}

	return false;
}

/* Extensions allowed from disk (outside pack) when pack mode is on */
const char* white_file_list_ext[] = {"xml", "tga", "png", "bmp", "mp3", "jpg", "fnt"};

bool isWhiteFileExt (std::string stFilename)
{
	for (auto whiteFileExt : white_file_list_ext)
	{
		std::string ext = CFileNameHelper::GetExtension (stFilename);
		std::transform (ext.begin(), ext.end(), ext.begin(), ::tolower);
		std::string whiteExt = std::string (whiteFileExt);

		if (ext == whiteExt)
		{
			return true;
		}
	}

	return false;
}

// DEV_MODE path prefix - change this to your development source folder
#ifdef DEV_MODE
static const char* DEV_MODE_PATH = "D:/.m2_project_pvm/ameria-prj-2025/tools/FoxFSArchiver/source/";

std::string GetDevModePath(const char* c_szFileName)
{
	std::string path(c_szFileName);
	
	// Normalize slashes
	for (size_t i = 0; i < path.length(); i++)
	{
		if (path[i] == '\\')
			path[i] = '/';
	}
	
	// Remove drive letter if present (e.g., "d:/")
	if (path.length() > 2 && path[1] == ':')
	{
		path = path.substr(2);
		if (path[0] == '/')
			path = path.substr(1);
	}
	
	// ===== YMIR WORK paths =====
	// Check if path contains "ymir work/"
	size_t ymirPos = path.find("ymir work/");
	
	if (ymirPos != std::string::npos)
	{
		// Extract folder name after "ymir work/" (e.g., "zone", "pc", "npc", "special")
		size_t afterYmir = ymirPos + 10; // length of "ymir work/"
		size_t nextSlash = path.find('/', afterYmir);
		std::string ymirSubFolder = (nextSlash != std::string::npos) 
			? path.substr(afterYmir, nextSlash - afterYmir) 
			: path.substr(afterYmir);
		
		// Special case: "ymir work/special" goes to "etc" pack folder
		// "ymir work" without known subfolder also goes to "etc"
		if (ymirSubFolder == "special" || ymirSubFolder.empty())
		{
			return std::string(DEV_MODE_PATH) + "etc/" + path;
		}
		
		// Special case: "terrainmaps" goes to "terrain" pack folder
		if (ymirSubFolder == "terrainmaps")
		{
			return std::string(DEV_MODE_PATH) + "terrain/" + path;
		}
		
		// All other ymir work subfolders: effect, environment, guild, item, monster, etc.
		// Build path: source/[ymirSubFolder]/[original_path]
		// e.g., "ymir work/zone/file.txt" -> "source/zone/ymir work/zone/file.txt"
		return std::string(DEV_MODE_PATH) + ymirSubFolder + "/" + path;
	}
	
	// ===== NON-YMIR WORK paths =====
	
	// Get first folder in path (if any)
	size_t slashPos = path.find('/');
	std::string firstFolder = (slashPos != std::string::npos) ? path.substr(0, slashPos) : "";
	
	// Folders that go directly to source/[folder]/...
	// These are pack folders that don't have "ymir work" inside
	if (firstFolder == "icon" ||
		firstFolder == "locale" ||
		firstFolder == "map" ||
		firstFolder == "property" ||
		firstFolder == "season" ||
		firstFolder == "sound" ||
		firstFolder == "textureset" ||
		firstFolder == "BGM" ||   // legacy
		firstFolder == "media")   // media/BGM, media/mark, ...
	{
		return std::string(DEV_MODE_PATH) + path;
	}
	
	// season1, season2, etc. go to season/ folder
	if (path.find("season1/") == 0 || path.find("season2/") == 0 || path.find("season3/") == 0)
	{
		return std::string(DEV_MODE_PATH) + "season/" + path;
	}
	
	// Map folders (metin2_map_*) go to map/ folder
	if (path.find("metin2_map_") == 0 || path.find("metin2_guild_") == 0)
	{
		return std::string(DEV_MODE_PATH) + "map/" + path;
	}
	
	// Paths that start with "locale_" (like locale_ro, locale_en)
	if (path.find("locale_") == 0)
	{
		return std::string(DEV_MODE_PATH) + path;
	}
	
	// Path already starts with "root/"
	if (path.find("root/") == 0)
	{
		return std::string(DEV_MODE_PATH) + path;
	}
	
	// ===== Everything else goes to root/ =====
	// This includes: system.py, stdlib/xxx.py, uiscript/xxx.py, etc.
	return std::string(DEV_MODE_PATH) + "root/" + path;
}
#endif

// Check if file is optional (don't log error if not found)
static bool IsOptionalFile(const char* c_szFileName)
{
	if (!c_szFileName || !*c_szFileName)
		return true;

	std::string path(c_szFileName);
	
	// .fnt files are generated from code, not physical files
	if (path.find(".fnt") != std::string::npos)
		return true;
	
	// Some sound files may be optional
	if (path.find("sound/") == 0 && path.find(".mss") != std::string::npos)
		return true;
	
	return false;
}
bool CEterPackManager::Get (CMappedFile& rMappedFile, const char* c_szFileName, LPCVOID* pData, const char* func, bool ignoreChecks)
{
#ifdef DEV_MODE
	// DEV_MODE: Read ONLY from source folder, NO packs, NO fallback
	std::string devPath = GetDevModePath(c_szFileName);
	
	if (_access(devPath.c_str(), 0) == 0)
	{
		return GetFromFile(rMappedFile, devPath.c_str(), pData);
	}
	
	// File not found - only log error for non-optional files
	if (!IsOptionalFile(c_szFileName))
	{
		TraceError("DEV_MODE: NOT FOUND: %s (expected at: %s)", c_szFileName, devPath.c_str());
	}
	return false;
#else
	// Normal mode: Search packs first
	if (isExistInPack (c_szFileName, func))
	{
		return GetFromPack (rMappedFile, c_szFileName, pData);
	}


	if (isExist (c_szFileName, func, ignoreChecks))
	{
		// Whitelist (mp3/BGM etc.): rezolva path absolut fata de client root
		// (exe in bin\ -> CWD gresit facea BGM/login_window.mp3 sa esueze).
		char resolved[MAX_PATH];
		if (ClientPath_ResolveExistingFile(c_szFileName, resolved, sizeof(resolved)))
			return GetFromFile(rMappedFile, resolved, pData);

		return GetFromFile (rMappedFile, c_szFileName, pData);
	}

	return false;
#endif
}

void CEterPackManager::OutputError(int32_t errorCode, bool showAsError, const std::string & stFilename, const char* func)
{
	std::wstring ws;
	ws.assign(stFilename.begin(), stFilename.end());
	OutputError(errorCode, showAsError, ws, func);
}
void CEterPackManager::OutputError (int32_t errorCode, bool showAsError, const std::wstring & stFilename, const char* func)
{
	if (showAsError)
		TraceError("FileSystem :: Error for file %ls in function %s", stFilename.c_str(), func);
	else
		Tracenf ("FileSystem :: Error for file %ls in function %s", stFilename.c_str(), func);
	std::string error = "(null)";

	error = "Code: " + std::to_string(errorCode);
	/*
	switch (errorCode)
	{
		case FoxFS::ERROR_FILE_WAS_NOT_FOUND:
			error = ("FileSystem :: File not found");
			break;
		case FoxFS::ERROR_CORRUPTED_FILE:
			error = ("FileSystem :: File is corrupted");
			break;
		case FoxFS::ERROR_MISSING_KEY:
			error = ("FileSystem :: Missing key");
			break;
		case FoxFS::ERROR_MISSING_IV:
			error = ("FileSystem :: Missing IV");
			break;
		case FoxFS::ERROR_DECRYPTION_HAS_FAILED:
			error = ("FileSystem :: Could not decrypt");
			break;
		case FoxFS::ERROR_DECOMPRESSION_FAILED:
			error = ("FileSystem :: Could not decompress");
			break;
		case FoxFS::ERROR_ARCHIVE_NOT_FOUND:
			error = ("FileSystem :: Archive not found");
			break;
		case FoxFS::ERROR_ARCHIVE_NOT_READABLE:
			error = ("FileSystem :: Archive not readable");
			break;
		case FoxFS::ERROR_ARCHIVE_INVALID:
			error = ("FileSystem :: Archive invalid");
			break;
		case FoxFS::ERROR_ARCHIVE_ACCESS_DENIED:
			error = ("FileSystem :: Archive access denied");
			break;
		case FoxFS::ERROR_KEYSERVER_SOCKET:
			error = ("FileSystem :: Keyserver could not open socket");
			break;
		case FoxFS::ERROR_KEYSERVER_CONNECTION:
			error = ("FileSystem :: Keyserver could not connect");
			break;
		case FoxFS::ERROR_KEYSERVER_RESPONSE:
			error = ("FileSystem :: Keyserver invalid response");
			break;
		case FoxFS::ERROR_KEYSERVER_TIMEOUT:
			error = ("FileSystem :: Keyserver Timeout");
			break;

	}
	*/

	if (showAsError)
	{
		TraceError (error.c_str());
	}
	else
	{
		Tracenf (error.c_str());
	}

}

bool CEterPackManager::GetFromPack (CMappedFile& rMappedFile, const char* c_szFileName, LPCVOID* pData)
{
	assert (c_szFileName);


	if (m_pFoxFS)
	{
		int32_t errorCodeSize = 0;

		if ((errorCodeSize = m_pFoxFS->exists(c_szFileName)) == 0)
		{
			uint32_t dwSize = m_pFoxFS->size(c_szFileName), dwReadSize = 0;
			uint8_t* pbData = new uint8_t[dwSize + 1];
			int32_t errorCode;

			if ((errorCode = m_pFoxFS->get(c_szFileName, pbData, dwSize, &dwReadSize)) == 0)
			{
				pbData[dwReadSize] = 0;
				*pData = pbData;
				rMappedFile.Link (dwReadSize, pbData, true);
				return true;
			}
			OutputError (errorCode, true, c_szFileName, __FUNCTION__);
			delete [] pbData;
		}
		else
		{
			OutputError (errorCodeSize, false, c_szFileName, __FUNCTION__);

		}
	}
	else
	{
		TraceError ("FileSystem :: Not initialized!");
	}

	return false;
}


bool CEterPackManager::GetFromFile (CMappedFile& rMappedFile, const char* c_szFileName, LPCVOID* pData)
{
	return rMappedFile.Create (c_szFileName, pData, 0, 0) ? true : false;
}

bool CEterPackManager::isExistInPack (const char* c_szFileName, const char* func) const
{
	assert (c_szFileName);

	if (m_pFoxFS)
	{
		int32_t errorCodeSize = 0;
		if ((errorCodeSize = m_pFoxFS->exists(c_szFileName)) == 0)
		{
			return true;
		}

		//OutputError (errorCodeSize, false, std::string(c_szFileName), func);
	}
	else
	{
		TraceError ("FileSystem :: Not initialized!");
	}

	return false;
}

bool CEterPackManager::isExist (const char* c_szFileName, const char* func, bool ignoreChecks) const
{
#ifdef DEV_MODE
	// DEV_MODE: Check ONLY in source folder, NO packs, NO fallback
	std::string devPath = GetDevModePath(c_szFileName);
	return (_access(devPath.c_str(), 0) == 0);
#else
	// Normal mode: Search packs first, then local files (only for whitelisted)
	if (isWhiteFile (c_szFileName) || isWhiteFileExt (c_szFileName) || ignoreChecks)
	{
		if (isExistInPack (c_szFileName, func) || (_access (c_szFileName, 0) == 0))
			return true;

		char resolved[MAX_PATH];
		return ClientPath_ResolveExistingFile(c_szFileName, resolved, sizeof(resolved));
	}
	return isExistInPack (c_szFileName, func);
#endif
}



bool CEterPackManager::LoadArchive (const std::wstring & stName) const
{
	if (m_pFoxFS)
	{
		int32_t errorCode;
		if ((errorCode = m_pFoxFS->load(stName.c_str())) == 0)
			return true;

#ifdef DEV_MODE
		// In DEV_MODE, don't show error if pack doesn't exist - we read from source folder instead
		// Just trace info message
		Tracenf("DEV_MODE: Pack %ls not found, will use source folder", stName.c_str());
#else
		OutputError (errorCode, true, stName, __FUNCTION__);
#endif
	}
	else
		TraceError ("FileSystem :: Not initialized!");

	return false;
}

bool CEterPackManager::UnloadArchive (const std::wstring & stName) const
{
	if (m_pFoxFS)
	{
		int32_t errorCode;
		if ((errorCode = m_pFoxFS->unload(stName.c_str())) == 0)
			return true;

		OutputError(errorCode, true, stName, __FUNCTION__);
	}
	else
		TraceError("FileSystem :: Not initialized!");

	return false;
}



CEterPackManager::CEterPackManager() : m_pFoxFS (nullptr)
{

	m_pFoxFS = new FoxFS::FileSystem;
}

CEterPackManager::~CEterPackManager()
{
	if (m_pFoxFS)
	{
		delete m_pFoxFS;
		m_pFoxFS = nullptr;
	}
}

