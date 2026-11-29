#pragma once

// Client root layout (clean):
//   gameclient.exe / config.exe / Autopatcher*  (root)
//   pack\      - game packs
//   setting\   - .cfg / .inf / settings
//   logs\      - diagnostics
//   media\     - BGM, mark, upload, sound, data
//   player\    - UserData, lib, shop, wndconf, user, screenshot
//   cache\     - shaders (DX11 CSO); legacy DX9 used shadercache/temp
//   (bin\ optional legacy — NOT created; static build needs no game DLLs)
//
// Relative paths require process CWD = client ROOT.
// When the real exe lives in bin\, ClientPath_SetupDllSearchPath sets CWD to the parent.

#include <windows.h>
#include <stdio.h>
#include <string.h>

#ifndef CLIENT_SETTING_DIR
#define CLIENT_SETTING_DIR "setting"
#endif
#ifndef CLIENT_LOGS_DIR
#define CLIENT_LOGS_DIR "logs"
#endif
#ifndef CLIENT_DLL_DIR
#define CLIENT_DLL_DIR "bin"
#endif
#ifndef CLIENT_MEDIA_DIR
#define CLIENT_MEDIA_DIR "media"
#endif
#ifndef CLIENT_PLAYER_DIR
#define CLIENT_PLAYER_DIR "player"
#endif
#ifndef CLIENT_CACHE_DIR
#define CLIENT_CACHE_DIR "cache"
#endif

#define CLIENT_BGM_DIR CLIENT_MEDIA_DIR "\\BGM"
#define CLIENT_MARK_DIR CLIENT_MEDIA_DIR "\\mark"
#define CLIENT_UPLOAD_DIR CLIENT_MEDIA_DIR "\\upload"
#define CLIENT_SOUND_DIR CLIENT_MEDIA_DIR "\\sound"
#define CLIENT_DATA_DIR CLIENT_MEDIA_DIR "\\data"

#define CLIENT_USERDATA_DIR CLIENT_PLAYER_DIR "\\UserData"
#define CLIENT_LIB_DIR CLIENT_PLAYER_DIR "\\lib"
#define CLIENT_SHOP_DIR CLIENT_PLAYER_DIR "\\shop"
#define CLIENT_WNDCONF_DIR CLIENT_PLAYER_DIR "\\wndconf"
#define CLIENT_USER_DIR CLIENT_PLAYER_DIR "\\user"
#define CLIENT_SCREENSHOT_DIR CLIENT_PLAYER_DIR "\\screenshot"

#define CLIENT_SHADERCACHE_DIR CLIENT_CACHE_DIR "\\shadercache"
#define CLIENT_TEMP_DIR CLIENT_CACHE_DIR "\\temp"
#define CLIENT_SHADERS_DIR CLIENT_CACHE_DIR "\\shaders"
#define CLIENT_MAP_CACHE_DIR CLIENT_CACHE_DIR "\\map"
#define CLIENT_UI_CACHE_DIR CLIENT_CACHE_DIR "\\ui"
#define CLIENT_TERRAIN_CACHE_DIR CLIENT_CACHE_DIR "\\terrain_cache"

#define CLIENT_SETTING_PATH(name) (CLIENT_SETTING_DIR "\\" name)
#define CLIENT_LOG_PATH(name) (CLIENT_LOGS_DIR "\\" name)
#define CLIENT_DLL_PATH(name) (CLIENT_DLL_DIR "\\" name)

inline char* ClientPath_GetCachedRoot()
{
	static char s_clientRoot[MAX_PATH] = {0};
	return s_clientRoot;
}

inline const char* ClientPath_GetClientRoot()
{
	char* root = ClientPath_GetCachedRoot();
	if (root[0])
		return root;

	char modulePath[MAX_PATH];
	if (!GetModuleFileNameA(NULL, modulePath, MAX_PATH))
		return "";

	strncpy(root, modulePath, MAX_PATH - 1);
	root[MAX_PATH - 1] = '\0';

	char* slash = strrchr(root, '\\');
	if (!slash)
		slash = strrchr(root, '/');
	if (slash)
		*slash = '\0';
	else
	{
		root[0] = '\0';
		return root;
	}

	char* leaf = strrchr(root, '\\');
	if (!leaf)
		leaf = strrchr(root, '/');
	const char* folderName = leaf ? (leaf + 1) : root;
	if (_stricmp(folderName, CLIENT_DLL_DIR) == 0 && leaf)
		*leaf = '\0';

	return root;
}

/* Create nested dirs: a\b\c (relative to CWD or absolute). */
inline void ClientPath_EnsureDir(const char* dir)
{
	if (!dir || !dir[0])
		return;

	char tmp[MAX_PATH];
	strncpy(tmp, dir, MAX_PATH - 1);
	tmp[MAX_PATH - 1] = '\0';

	for (char* p = tmp; *p; ++p)
	{
		if (*p == '/')
			*p = '\\';
	}

	char* p = tmp;
	if (p[0] && p[1] == ':' && p[2] == '\\')
		p += 3;
	else if (p[0] == '\\' && p[1] == '\\')
		return; /* UNC skip */

	for (; *p; ++p)
	{
		if (*p == '\\')
		{
			*p = '\0';
			if (tmp[0])
				CreateDirectoryA(tmp, NULL);
			*p = '\\';
		}
	}
	CreateDirectoryA(tmp, NULL);
}

/* Absolute path under client root (handles CWD drift after ClientPath_Initialize). */
inline void ClientPath_MakeUnderRoot(const char* relative, char* outPath, size_t outSize)
{
	if (!outPath || outSize < 8)
		return;
	outPath[0] = '\0';
	if (!relative || !relative[0])
		return;

	if ((relative[0] && relative[1] == ':') || relative[0] == '\\' || relative[0] == '/')
	{
		strncpy(outPath, relative, outSize - 1);
		outPath[outSize - 1] = '\0';
		return;
	}

	const char* root = ClientPath_GetClientRoot();
	if (root && root[0])
		_snprintf(outPath, outSize, "%s\\%s", root, relative);
	else
		_snprintf(outPath, outSize, "%s", relative);
	outPath[outSize - 1] = '\0';
	for (char* p = outPath; *p; ++p)
	{
		if (*p == '/')
			*p = '\\';
	}
}

inline void ClientPath_EnsureDirUnderRoot(const char* relativeDir)
{
	char abs[MAX_PATH];
	ClientPath_MakeUnderRoot(relativeDir, abs, sizeof(abs));
	if (abs[0])
		ClientPath_EnsureDir(abs);
}

/* Build absolute path under client root. Returns true if file exists. */
inline bool ClientPath_ResolveExistingFile(const char* relativeOrAbsolute, char* outPath, size_t outSize)
{
	if (!relativeOrAbsolute || !relativeOrAbsolute[0] || !outPath || outSize < 8)
		return false;

	outPath[0] = '\0';

	/* Already absolute? */
	if ((relativeOrAbsolute[0] && relativeOrAbsolute[1] == ':') ||
		relativeOrAbsolute[0] == '\\' || relativeOrAbsolute[0] == '/')
	{
		strncpy(outPath, relativeOrAbsolute, outSize - 1);
		outPath[outSize - 1] = '\0';
		return GetFileAttributesA(outPath) != INVALID_FILE_ATTRIBUTES;
	}

	/* Try CWD-relative first */
	if (GetFileAttributesA(relativeOrAbsolute) != INVALID_FILE_ATTRIBUTES)
	{
		char cwd[MAX_PATH];
		if (GetCurrentDirectoryA(MAX_PATH, cwd))
		{
			_snprintf(outPath, outSize, "%s\\%s", cwd, relativeOrAbsolute);
			outPath[outSize - 1] = '\0';
			for (char* p = outPath; *p; ++p)
			{
				if (*p == '/')
					*p = '\\';
			}
			if (GetFileAttributesA(outPath) != INVALID_FILE_ATTRIBUTES)
				return true;
		}
		strncpy(outPath, relativeOrAbsolute, outSize - 1);
		outPath[outSize - 1] = '\0';
		return true;
	}

	const char* root = ClientPath_GetClientRoot();
	if (!root || !root[0])
		return false;

	_snprintf(outPath, outSize, "%s\\%s", root, relativeOrAbsolute);
	outPath[outSize - 1] = '\0';
	for (char* p = outPath; *p; ++p)
	{
		if (*p == '/')
			*p = '\\';
	}

	if (GetFileAttributesA(outPath) != INVALID_FILE_ATTRIBUTES)
		return true;

	_snprintf(outPath, outSize, "%s\\..\\%s", root, relativeOrAbsolute);
	outPath[outSize - 1] = '\0';
	for (char* p = outPath; *p; ++p)
	{
		if (*p == '/')
			*p = '\\';
	}
	return GetFileAttributesA(outPath) != INVALID_FILE_ATTRIBUTES;
}

inline void ClientPath_MigrateRootFile(const char* fileName, const char* destDir)
{
	if (!fileName || !fileName[0] || !destDir || !destDir[0])
		return;

	char destPath[MAX_PATH];
	_snprintf(destPath, sizeof(destPath), "%s\\%s", destDir, fileName);
	destPath[sizeof(destPath) - 1] = '\0';

	const DWORD destAttr = GetFileAttributesA(destPath);
	if (destAttr != INVALID_FILE_ATTRIBUTES)
		return;

	const DWORD srcAttr = GetFileAttributesA(fileName);
	if (srcAttr == INVALID_FILE_ATTRIBUTES || (srcAttr & FILE_ATTRIBUTE_DIRECTORY))
		return;

	ClientPath_EnsureDir(destDir);
	MoveFileA(fileName, destPath);
}

/* Move root\<oldName>\ -> <newParent>\<oldName>\ if dest missing.
   If dest already exists, merge loose files from source then remove empty source. */
inline void ClientPath_MigrateRootDir(const char* oldName, const char* newParent)
{
	if (!oldName || !oldName[0] || !newParent || !newParent[0])
		return;

	char destPath[MAX_PATH];
	_snprintf(destPath, sizeof(destPath), "%s\\%s", newParent, oldName);
	destPath[sizeof(destPath) - 1] = '\0';

	const DWORD srcAttr = GetFileAttributesA(oldName);
	if (srcAttr == INVALID_FILE_ATTRIBUTES || !(srcAttr & FILE_ATTRIBUTE_DIRECTORY))
		return;

	ClientPath_EnsureDir(newParent);

	const DWORD destAttr = GetFileAttributesA(destPath);
	if (destAttr == INVALID_FILE_ATTRIBUTES)
	{
		MoveFileA(oldName, destPath);
		return;
	}

	/* Dest exists: copy missing files from root\oldName into dest, then rmdir source if empty. */
	char search[MAX_PATH];
	_snprintf(search, sizeof(search), "%s\\*", oldName);
	search[sizeof(search) - 1] = '\0';

	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(search, &fd);
	if (h != INVALID_HANDLE_VALUE)
	{
		do
		{
			if (fd.cFileName[0] == '.' && (fd.cFileName[1] == '\0' || (fd.cFileName[1] == '.' && fd.cFileName[2] == '\0')))
				continue;
			if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
				continue;

			char srcFile[MAX_PATH];
			char dstFile[MAX_PATH];
			_snprintf(srcFile, sizeof(srcFile), "%s\\%s", oldName, fd.cFileName);
			_snprintf(dstFile, sizeof(dstFile), "%s\\%s", destPath, fd.cFileName);
			srcFile[sizeof(srcFile) - 1] = '\0';
			dstFile[sizeof(dstFile) - 1] = '\0';

			if (GetFileAttributesA(dstFile) == INVALID_FILE_ATTRIBUTES)
				MoveFileA(srcFile, dstFile);
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}

	RemoveDirectoryA(oldName);
}

inline void ClientPath_SetupDllSearchPath()
{
	char modulePath[MAX_PATH];
	char exeDir[MAX_PATH];
	char clientRoot[MAX_PATH];
	char dllDir[MAX_PATH];

	if (!GetModuleFileNameA(NULL, modulePath, MAX_PATH))
		return;

	strncpy(exeDir, modulePath, sizeof(exeDir) - 1);
	exeDir[sizeof(exeDir) - 1] = '\0';

	char* slash = strrchr(exeDir, '\\');
	if (!slash)
		slash = strrchr(exeDir, '/');
	if (slash)
		*slash = '\0';
	else
		return;

	strncpy(clientRoot, exeDir, sizeof(clientRoot) - 1);
	clientRoot[sizeof(clientRoot) - 1] = '\0';

	{
		char* leaf = strrchr(clientRoot, '\\');
		if (!leaf)
			leaf = strrchr(clientRoot, '/');
		const char* folderName = leaf ? (leaf + 1) : clientRoot;
		if (_stricmp(folderName, CLIENT_DLL_DIR) == 0)
		{
			if (leaf)
				*leaf = '\0';
			_snprintf(dllDir, sizeof(dllDir), "%s", exeDir);
		}
		else
		{
			_snprintf(dllDir, sizeof(dllDir), "%s\\%s", clientRoot, CLIENT_DLL_DIR);
		}
		dllDir[sizeof(dllDir) - 1] = '\0';
	}

	SetCurrentDirectoryA(clientRoot);
	strncpy(ClientPath_GetCachedRoot(), clientRoot, MAX_PATH - 1);
	ClientPath_GetCachedRoot()[MAX_PATH - 1] = '\0';
	SetEnvironmentVariableA("AETHEREUM_CLIENT_DIR", clientRoot);

	/* Do NOT create bin\ — client is static (no redistributable game DLLs).
	   Delay-load D3D comes from System32 via ClientDelayLoadHook. */
	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	ClientPath_EnsureDir(CLIENT_SETTING_DIR);
	ClientPath_EnsureDir(CLIENT_MEDIA_DIR);
	ClientPath_EnsureDir(CLIENT_PLAYER_DIR);
	ClientPath_EnsureDir(CLIENT_CACHE_DIR);
	ClientPath_EnsureDir(CLIENT_BGM_DIR);

	const DWORD dllDirAttr = GetFileAttributesA(dllDir);
	const bool dllDirExists = (dllDirAttr != INVALID_FILE_ATTRIBUTES) && (dllDirAttr & FILE_ATTRIBUTE_DIRECTORY);
	if (dllDirExists)
	{
		SetDllDirectoryA(dllDir);

		char oldPath[32768];
		DWORD oldLen = GetEnvironmentVariableA("PATH", oldPath, sizeof(oldPath));
		if (oldLen == 0 || oldLen >= sizeof(oldPath))
			oldPath[0] = '\0';

		char newPath[32768];
		if (oldPath[0])
			_snprintf(newPath, sizeof(newPath), "%s;%s", dllDir, oldPath);
		else
			_snprintf(newPath, sizeof(newPath), "%s", dllDir);
		newPath[sizeof(newPath) - 1] = '\0';
		SetEnvironmentVariableA("PATH", newPath);
	}
	else
	{
		SetDllDirectoryA("");
	}

	SetEnvironmentVariableA("DXVK_LOG_PATH", CLIENT_LOGS_DIR);
}

inline void ClientPath_Initialize()
{
	ClientPath_SetupDllSearchPath();

	ClientPath_EnsureDir(CLIENT_SETTING_DIR);
	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	/* skip CLIENT_DLL_DIR (bin) — not used with static client */
	ClientPath_EnsureDir(CLIENT_MEDIA_DIR);
	ClientPath_EnsureDir(CLIENT_PLAYER_DIR);
	ClientPath_EnsureDir(CLIENT_CACHE_DIR);

	/* Legacy root folders -> nested layout */
	ClientPath_MigrateRootDir("BGM", CLIENT_MEDIA_DIR);
	ClientPath_MigrateRootDir("bgm", CLIENT_MEDIA_DIR);
	ClientPath_MigrateRootDir("mark", CLIENT_MEDIA_DIR);
	ClientPath_MigrateRootDir("upload", CLIENT_MEDIA_DIR);
	ClientPath_MigrateRootDir("sound", CLIENT_MEDIA_DIR);
	ClientPath_MigrateRootDir("data", CLIENT_MEDIA_DIR);

	ClientPath_MigrateRootDir("UserData", CLIENT_PLAYER_DIR);
	ClientPath_MigrateRootDir("lib", CLIENT_PLAYER_DIR);
	ClientPath_MigrateRootDir("shop", CLIENT_PLAYER_DIR);
	ClientPath_MigrateRootDir("wndconf", CLIENT_PLAYER_DIR);
	ClientPath_MigrateRootDir("user", CLIENT_PLAYER_DIR);
	ClientPath_MigrateRootDir("screenshot", CLIENT_PLAYER_DIR);

	ClientPath_MigrateRootDir("shadercache", CLIENT_CACHE_DIR);
	ClientPath_MigrateRootDir("temp", CLIENT_CACHE_DIR);

	ClientPath_EnsureDir(CLIENT_BGM_DIR);
	ClientPath_EnsureDir(CLIENT_MARK_DIR);
	ClientPath_EnsureDir(CLIENT_UPLOAD_DIR);
	ClientPath_EnsureDir(CLIENT_USERDATA_DIR);
	ClientPath_EnsureDir(CLIENT_LIB_DIR);
	ClientPath_EnsureDir(CLIENT_SHOP_DIR);
	ClientPath_EnsureDir(CLIENT_WNDCONF_DIR);
	ClientPath_EnsureDir(CLIENT_USER_DIR);
	ClientPath_EnsureDir(CLIENT_SCREENSHOT_DIR);
	/* DX11 compiles HLSL -> cache/shaders/*.cso (ShaderManager). Do not create
	   empty legacy DX9 folders shadercache/ + temp/ on every boot. */
	ClientPath_EnsureDir(CLIENT_SHADERS_DIR);
	ClientPath_EnsureDir(CLIENT_MAP_CACHE_DIR);
	ClientPath_EnsureDir(CLIENT_UI_CACHE_DIR);
	ClientPath_EnsureDir(CLIENT_TERRAIN_CACHE_DIR);

	ClientPath_MigrateRootFile("metin2.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("locale.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("config.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("mouse.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("interface.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("voicechat.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("font.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("shop.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("channel.inf", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("lastchannel.inf", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("gameoption.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("dxvk.conf", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("worldboss_notify_settings.json", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("patcher_settings", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("atlas_filter.cfg", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("switchbot.pkl", CLIENT_SETTING_DIR);
	ClientPath_MigrateRootFile("visual_flag.cfg", CLIENT_SETTING_DIR);

	ClientPath_MigrateRootFile("syserr.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("ErrorLog.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("log.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("loading_flow_debug.log", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("login_debug.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("autohunt_debug.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("fastlogin_debug.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("shader_debug.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("terrain_normal_debug.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("ui_positions.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("locale.txt", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("gameclient_d3d9.log", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("gameclient_d3d11.log", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("d3d11.log", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("config_d3d9.log", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("d3d8.log", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("d3d9.log", CLIENT_LOGS_DIR);
	ClientPath_MigrateRootFile("debug.log", CLIENT_LOGS_DIR);
}
