#include "StdAfx.h"
#include <chrono>
#include <stb_image.h>
#include <future>
#include <thread>
#include <atomic>
#include <atomic>
#include <vector>
#include "PythonApplication.h"
#include "Metin2Whitelist.h"   // IP whitelist via wl.php (libcurl, fire & forget)
//#include "ProcessScanner.h"
#include "PythonExceptionSender.h"
#include "resource.h"
#include "Version.h"
#include "Locale_inc.h"

#ifdef _DEBUG
#include <crtdbg.h>
#endif

#include "../eterPack/EterPackManager.h"
#include "../eterLib/Util.h"
#include "../eterBase/CPostIt.h"
#include "../eterBase/RemoteryProfile.h"
#include "../eterBase/ClientPath.h"
#include "../eterBase/StartupClientLog.h"
#include "../eterBase/Singleton.h"

#include <windows.h>
#include <delayimp.h>
#include <cstdint>
#include <stdlib.h>


#include <curl/curl.h>
#include <curl/easy.h>
#include <curl/curlbuild.h>
#pragma comment(lib, "gif.lib")
#if !defined(_WIN64)
#pragma comment(lib, "vpx.lib")
#endif
#ifdef ENABLE_CONFIG_MODULE
#include "PythonConfig.h"
#endif

#ifdef CRAFTING_SYSTEM
// Forward declaration for crafting Python module initializer
void initcrafting();
#endif

#ifdef ENABLE_HORSE_REWORK
// Forward declaration for horse manager Python module initializer
void inithorsemgr();
#endif

#ifdef __ARENA_LEAGUE__
// Forward declaration for Arena League Python module initializer
void initarenaLeague();
#endif

extern "C" {
extern int _fltused;
volatile int _AVOID_FLOATING_POINT_LIBRARY_BUG = _fltused;
};

extern "C" { FILE __iob_func[3] = { *stdin,*stdout,*stderr }; }

extern "C"
{
	__declspec(dllexport) DWORD NvOptimusEnablement = 0x00000001;
	__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

#pragma comment(lib, "legacy_stdio_definitions.lib")
#pragma comment( lib, "version.lib" )
#pragma comment( lib, "imagehlp.lib" )
#pragma comment( lib, "granny2_static.lib" )
#pragma comment( lib, "winmm.lib" )
#pragma comment( lib, "imm32.lib" )
#pragma comment( lib, "oldnames.lib" )
#if !defined(_WIN64)
#pragma comment(lib, "vpx.lib")
#else
#pragma comment(lib, "libvpx.lib")
#endif
#pragma comment(lib, "devil.lib")
#pragma comment( lib, "dinput8.lib" )
#pragma comment( lib, "dxguid.lib" )
#pragma comment( lib, "ws2_32.lib" )
#pragma comment( lib, "strmiids.lib" )
#pragma comment( lib, "ddraw.lib" )
#pragma comment( lib, "dmoguids.lib" )
#pragma comment( lib, "resource.lib" )
#pragma comment(lib, "cryptlib.lib")
#pragma comment( lib, "liblz4_static.lib" )
#ifdef ENABLE_DISCORD_RPC
#pragma comment(lib, "discord-rpc.lib")
#endif

/* Static libs: granny2_static, python27_static, voice_chat_core_*, FLAC.
   x64 also: speedtree_static(d), devil static, libvpx.
   Win32: SpeedTreeRT/vpx still import until static x86 libs exist. */
#pragma comment(lib, "delayimp.lib")

/* Delay-load hook: game DLLs from bin\<name>, Windows D3D from System32.
   bin\d3d11.dll / dxgi.dll are DXVK — they break native DX11 (factory mismatch). */
static bool IsWindowsGraphicsDll(LPCSTR dllName)
{
	if (!dllName || !dllName[0])
		return false;
	return (_stricmp(dllName, "d3d11.dll") == 0)
		|| (_stricmp(dllName, "dxgi.dll") == 0)
		|| (_stricmp(dllName, "d3dcompiler_47.dll") == 0)
		|| (_stricmp(dllName, "d3dcompiler.dll") == 0)
		|| (_stricmp(dllName, "dwrite.dll") == 0);
}

static HMODULE ClientDelayLoadSystemDll(LPCSTR dllName)
{
	char sysDir[MAX_PATH];
	char fullPath[MAX_PATH];

	if (GetSystemDirectoryA(sysDir, MAX_PATH))
	{
		_snprintf(fullPath, sizeof(fullPath), "%s\\%s", sysDir, dllName);
		fullPath[sizeof(fullPath) - 1] = '\0';
		HMODULE h = LoadLibraryA(fullPath);
		if (h)
			return h;
	}

	return LoadLibraryA(dllName);
}

static HMODULE ClientDelayLoadFromBin(LPCSTR dllName)
{
	if (!dllName || !dllName[0])
		return NULL;

	char modulePath[MAX_PATH];
	char exeDir[MAX_PATH];
	char fullPath[MAX_PATH];

	if (!GetModuleFileNameA(NULL, modulePath, MAX_PATH))
		return NULL;

	strncpy(exeDir, modulePath, sizeof(exeDir) - 1);
	exeDir[sizeof(exeDir) - 1] = '\0';
	{
		char* slash = strrchr(exeDir, '\\');
		if (!slash)
			slash = strrchr(exeDir, '/');
		if (slash)
			*slash = '\0';
	}

	_snprintf(fullPath, sizeof(fullPath), "%s\\%s\\%s", exeDir, CLIENT_DLL_DIR, dllName);
	fullPath[sizeof(fullPath) - 1] = '\0';

	HMODULE h = LoadLibraryA(fullPath);
	if (h)
		return h;

	_snprintf(fullPath, sizeof(fullPath), "%s\\%s", exeDir, dllName);
	fullPath[sizeof(fullPath) - 1] = '\0';
	return LoadLibraryA(fullPath);
}

static FARPROC WINAPI ClientDelayLoadHook(unsigned dliNotify, PDelayLoadInfo pdli)
{
	if (dliNotify == dliNotePreLoadLibrary && pdli && pdli->szDll)
	{
		if (IsWindowsGraphicsDll(pdli->szDll))
			return (FARPROC)ClientDelayLoadSystemDll(pdli->szDll);
		return (FARPROC)ClientDelayLoadFromBin(pdli->szDll);
	}
	return NULL;
}

ExternC const PfnDliHook __pfnDliNotifyHook2 = ClientDelayLoadHook;

#pragma comment (lib, "libcurl_a.lib")
#pragma comment (lib, "crypt32.lib")
#pragma comment (lib, "wldap32.lib")
#pragma comment (lib, "normaliz.lib")
#pragma comment (lib, "ws2_32.lib")
#if defined(ENABLE_VOICE_CHAT)
#pragma comment(lib, VOICE_CHAT_LIB_NAME)
#endif

bool __IS_TEST_SERVER_MODE__=false;

//#include "antibob.h"
//#include "antilalaker.h"

extern bool SetDefaultCodePage(DWORD codePage);

static const char * sc_apszPythonLibraryFilenames[] =
{
	"UserDict.pyc",
	"__future__.pyc",
	"copy_reg.pyc",
	"linecache.pyc",
	"ntpath.pyc",
	"os.pyc",
	"site.pyc",
	"stat.pyc",
	"string.pyc",
	"traceback.pyc",
	"types.pyc",
	"\n",
};

char gs_szErrorString[512] = "";

void ApplicationSetErrorString(const char* szErrorString)
{
	strcpy(gs_szErrorString, szErrorString);
}

struct ApplicationStringTable
{
	HINSTANCE m_hInstance;
	std::map<DWORD, std::string> m_kMap_dwID_stLocale;
} gs_kAppStrTable;

void ApplicationStringTable_Initialize(HINSTANCE hInstance)
{
	gs_kAppStrTable.m_hInstance=hInstance;
}

const std::string& ApplicationStringTable_GetString(DWORD dwID, LPCSTR szKey)
{
	char szBuffer[512];
	char szIniFileName[256];
	char szLocale[256];

	::GetCurrentDirectory(sizeof(szIniFileName), szIniFileName);
	if(szIniFileName[lstrlen(szIniFileName)-1] != '\\')
		strcat(szIniFileName, "\\");
	strcat(szIniFileName, "metin2client.dat");

	strcpy(szLocale, LocaleService_GetLocalePath());
	if(strnicmp(szLocale, "locale/", strlen("locale/")) == 0)
		strcpy(szLocale, LocaleService_GetLocalePath() + strlen("locale/"));
	::GetPrivateProfileString(szLocale, szKey, NULL, szBuffer, sizeof(szBuffer)-1, szIniFileName);
	if(szBuffer[0] == '\0')
		LoadString(gs_kAppStrTable.m_hInstance, dwID, szBuffer, sizeof(szBuffer)-1);
	if(szBuffer[0] == '\0')
		::GetPrivateProfileString("en", szKey, NULL, szBuffer, sizeof(szBuffer)-1, szIniFileName);
	if(szBuffer[0] == '\0')
		strcpy(szBuffer, szKey);

	std::string& rstLocale=gs_kAppStrTable.m_kMap_dwID_stLocale[dwID];
	rstLocale=szBuffer;

	return rstLocale;
}

const std::string& ApplicationStringTable_GetString(DWORD dwID)
{
	char szBuffer[512];

	LoadString(gs_kAppStrTable.m_hInstance, dwID, szBuffer, sizeof(szBuffer)-1);
	std::string& rstLocale=gs_kAppStrTable.m_kMap_dwID_stLocale[dwID];
	rstLocale=szBuffer;

	return rstLocale;
}

const char* ApplicationStringTable_GetStringz(DWORD dwID, LPCSTR szKey)
{
	return ApplicationStringTable_GetString(dwID, szKey).c_str();
}

const char* ApplicationStringTable_GetStringz(DWORD dwID)
{
	return ApplicationStringTable_GetString(dwID).c_str();
}

////////////////////////////////////////////

int Setup(LPSTR lpCmdLine); // Internal function forward

std::vector<std::wstring> packFiles =
{
    L"pack/newmarkt",
    L"pack/newui",
    L"pack/effect",
    L"pack/environment",
    L"pack/etc",
    L"pack/guild",
    L"pack/icon",
    L"pack/item",
    L"pack/locale",
    L"pack/map",
    L"pack/monster",
    L"pack/monster2",
    L"pack/npc",
    L"pack/npc_mount",
    L"pack/npc_pet",
    L"pack/npc2",
    L"pack/pc",
    L"pack/pc2",
    L"pack/property",
    L"pack/season",
    L"pack/sound",
    L"pack/terrain",
    L"pack/textureset",
    L"pack/tree",
    L"pack/ui",
    L"pack/zone",
    L"pack/root",
    L"pack/dungeon"
};

void PackUninitialize()
{
    for (const auto& packname : packFiles)
    {
        CEterPackManager::Instance().UnloadArchive(packname);
    }
}

bool PackInitialize(const char * c_pszFolder)
{
    NANOBEGIN
	STARTUP_LOG_SCOPE("PackInitialize");

#ifdef DEV_MODE
    Tracenf("DEV_MODE: Skipping pack loading, using source folder only");
	STARTUP_LOG("PackInitialize: DEV_MODE skip packs");
    CTextFileLoader::SetCacheMode();
    CSoundData::SetPackMode();
    return true;
#else
    if (_access(c_pszFolder, 0) != 0)
    {
		STARTUP_LOG("PackInitialize: folder missing '%s'", c_pszFolder ? c_pszFolder : "?");
        return false;
    }

    CTextFileLoader::SetCacheMode();
    CSoundData::SetPackMode();

	const DWORD tPackAll = GetTickCount();
	const size_t packCount = packFiles.size();
	SYSTEM_INFO si = {};
	GetSystemInfo(&si);
	unsigned workerCount = si.dwNumberOfProcessors ? si.dwNumberOfProcessors : 4;
	if (workerCount < 2)
		workerCount = 2;
	if (workerCount > 8)
		workerCount = 8;
	if (workerCount > packCount)
		workerCount = static_cast<unsigned>(packCount ? packCount : 1);

	STARTUP_LOG("PackInitialize: parallel LoadArchive packs=%u workers=%u",
		(unsigned)packCount, workerCount);

	std::vector<DWORD> packMs(packCount, 0);
	std::atomic<size_t> nextIndex(0);
	std::atomic<DWORD> lastStartMs(0);

	auto workerFn = [&]()
	{
		{
			const DWORD dtStart = GetTickCount() - tPackAll;
			DWORD cur = lastStartMs.load();
			while (dtStart > cur && !lastStartMs.compare_exchange_weak(cur, dtStart)) {}
		}
		for (;;)
		{
			const size_t i = nextIndex.fetch_add(1);
			if (i >= packCount)
				break;

			const std::wstring& packname = packFiles[i];
			const DWORD t0 = GetTickCount();
			CEterPackManager::Instance().LoadArchive(packname);
			packMs[i] = GetTickCount() - t0;
		}
	};

	// v70: real threads (std::async went through the CRT/ConcRT pool, whose thread
	// injection can delay workers by ~500ms) + the main thread works too.
	std::vector<std::thread> workers;
	workers.reserve(workerCount);
	for (unsigned w = 1; w < workerCount; ++w)
		workers.emplace_back(workerFn);
	workerFn();
	for (auto& t : workers)
		t.join();
	STARTUP_LOG("PackInitialize: last worker started after %ums", (unsigned)lastStartMs.load());

	for (size_t i = 0; i < packCount; ++i)
	{
		char packUtf8[MAX_PATH];
		packUtf8[0] = '\0';
		WideCharToMultiByte(CP_UTF8, 0, packFiles[i].c_str(), -1, packUtf8, sizeof(packUtf8), NULL, NULL);
		STARTUP_LOG("LoadArchive %s (+%ums)", packUtf8[0] ? packUtf8 : "?", packMs[i]);
	}
	STARTUP_LOG("PackInitialize: DONE wall=%ums workers=%u", GetTickCount() - tPackAll, workerCount);

    NANOEND
    return true;
#endif
}


bool RunMainScript(CPythonLauncher& pyLauncher, const char* lpCmdLine)
{
	STARTUP_LOG_SCOPE("RunMainScript");

	{
		STARTUP_LOG_SCOPE("init Python modules");
		initpack();
		initjson();
		initdbg();
		initime();
		initgrp();
		initgrpImage();
		initgrpText();
		initwndMgr();
		/////////////////////////////////////////////
		initudp();
		initapp();
		initsystemSetting();
		initchr();
		initchrmgr();
		initPlayer();
		initItem();
		initNonPlayer();
		initTrade();
#ifdef ENABLE_IKASHOP_RENEWAL
		initikashop();
#endif
		initChat();
		initTextTail();
		initnet();
		initMiniMap();
#ifdef ENABLE_PATH_FINDING
		initPathFinding();
#endif
		initProfiler();
		initEvent();
		initeffect();
		initfly();
		initsnd();
		initeventmgr();
#ifdef ENABLE_EVENT_CALENDAR_MANAGER
		initeventcalendar();
#endif
		initshop();
#ifdef CRAFTING_SYSTEM
		initcrafting();
#endif

#ifdef ENABLE_HORSE_REWORK
		inithorsemgr();
#endif

		initskill();
#ifdef NEW_PET_SYSTEM
		initskillpet();
#endif
		initquest();
		initBackground();
		initMessenger();
		#ifdef ENABLE_SASH_SYSTEM
		initSash();
		#endif
		initServerStateChecker();
#if defined(ENABLE_SETTING_COLOR)
		initshadermgr();
#endif
#if defined(__BL_BATTLE_ROYALE__)
		initbattleRoyaleMgr();
#endif
#ifdef ENABLE_WIKI
		initWiki();
#endif
#ifdef ENABLE_SWITCHBOT
		initSwitchbot();
#endif
#if defined(WJ_COMBAT_ZONE)
		initCombatZoneSystem();
#endif
#ifdef ENABLE_MANAGER_BANK_SYSTEM
		initBankManager();
#endif
#ifdef ENABLE_DROP_ITEM_WORLDARD
		intdropitem();
#endif

		initsafebox();
		initguild();
#ifdef ENABLE_CONFIG_MODULE
		initcfg();
#endif
#ifdef ENABLE_DUNGEON_INFO
		intdungeoninfo();
#endif
#ifdef __DUNGEON_INFO__
		initDungeonTrack();
#endif
		initRenderTarget();		
#ifdef ENABLE_CUBE_RENEWAL_WORLDARD
		intcuberenewal();
#endif
#ifdef ENABLE_BATTLEPASS
		initBattlePass();
#endif
#if defined(GUILD_RANK_SYSTEM)
		initguildranking();
#endif

#ifdef ENABLE_GAME_STATISTICS
		initgameStatistics();
#endif

#ifdef __ARENA_LEAGUE__
		initarenaLeague();
#endif

#ifdef ENABLE_MAILBOX
		initmail();
#endif

		initPlayerSettingsModule();
	}

    NANOBEGIN

    PyObject * builtins = PyImport_ImportModule("__builtin__");
#ifdef NDEBUG // @warme601 _DISTRIBUTE -> NDEBUG
	PyModule_AddIntConstant(builtins, "__DEBUG__", 1);
#else
	PyModule_AddIntConstant(builtins, "__DEBUG__", 0);
#endif

	// RegisterCommandLine
	{
		std::string stRegisterCmdLine;

		const char * loginMark = "-cs";
		const char * loginMark_NonEncode = "-ncs";
		const char * seperator = " ";

		std::string stCmdLine;
		const int CmdSize = 3;
		std::vector<std::string> stVec;
		SplitLine(lpCmdLine,seperator,&stVec);
		if (CmdSize == stVec.size() && stVec[0]==loginMark)
		{
			char buf[MAX_PATH];	//TODO ¾Æ·¡ ÇÔ¼ö std::string ÇüÅÂ·Î ¼öÁ¤
			base64_decode(stVec[2].c_str(),buf);
			stVec[2] = buf;
			string_join(seperator,stVec,&stCmdLine);
		}
		else if (CmdSize <= stVec.size() && stVec[0]==loginMark_NonEncode)
		{
			stVec[0] = loginMark;
			string_join(" ",stVec,&stCmdLine);
		}
		else
			stCmdLine = lpCmdLine;

		PyModule_AddStringConstant(builtins, "__COMMAND_LINE__", stCmdLine.c_str());
	}
	{
		std::vector<std::string> stVec;
		SplitLine(lpCmdLine," " ,&stVec);

		if (stVec.size() != 0 && "--pause-before-create-window" == stVec[0])
		{
			system("pause");
		}

		// TraceError("Attempting to run system.py...");
		STARTUP_LOG("RunFile system.py BEGIN");
		const DWORD tSys = GetTickCount();
		if (!pyLauncher.RunFile("system.py"))
		{
			STARTUP_LOG("RunFile system.py FAILED (+%ums)", GetTickCount() - tSys);
			TraceError("RunMain Error - system.py failed to execute");
			
			// Get Python error info
			PyObject *ptype, *pvalue, *ptraceback;
			PyErr_Fetch(&ptype, &pvalue, &ptraceback);
			if (pvalue)
			{
				PyObject* pStr = PyObject_Str(pvalue);
				if (pStr)
				{
					TraceError("Python Error: %s", PyString_AsString(pStr));
					Py_DECREF(pStr);
				}
			}
			if (ptype)
			{
				PyObject* pStr = PyObject_Str(ptype);
				if (pStr)
				{
					TraceError("Python Error Type: %s", PyString_AsString(pStr));
					Py_DECREF(pStr);
				}
			}
			PyErr_Clear();
			
			return false;
		}
		STARTUP_LOG("RunFile system.py OK (+%ums)", GetTickCount() - tSys);
		TraceError("system.py executed successfully");
	}

	NANOEND
	return true;
}



using WriteProcessMemoryFn = BOOL(__stdcall*)(HANDLE, LPVOID, LPCVOID, SIZE_T, SIZE_T*);
WriteProcessMemoryFn oWriteProcessMemory;
BOOL __stdcall hkWriteProcessMemory(HANDLE hProcess, LPVOID lpBaseAddress, LPCVOID lpBuffer, SIZE_T nSize, SIZE_T *lpNumberOfBytesWritten)
{
	return oWriteProcessMemory(nullptr, lpBaseAddress, lpBuffer, nSize, lpNumberOfBytesWritten);
}


PVOID* find(const char *szFunc, HMODULE hModule)
{
	if (!hModule)
		hModule = GetModuleHandle(0);

	BYTE* base = (BYTE*)hModule;
	PIMAGE_DOS_HEADER img_dos_headers = (PIMAGE_DOS_HEADER)base;

	if (img_dos_headers->e_magic != IMAGE_DOS_SIGNATURE)
		printf("e_magic dos sig\n");

	PIMAGE_NT_HEADERS img_nt_headers = (PIMAGE_NT_HEADERS)(base + img_dos_headers->e_lfanew);
	PIMAGE_IMPORT_DESCRIPTOR img_import_desc = (PIMAGE_IMPORT_DESCRIPTOR)(base +
		img_nt_headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT].VirtualAddress);

	for (PIMAGE_IMPORT_DESCRIPTOR iid = img_import_desc; iid->Name != 0; iid++)
	{
		PIMAGE_THUNK_DATA pThunk = (PIMAGE_THUNK_DATA)(base + iid->FirstThunk);
		PIMAGE_THUNK_DATA pOrigThunk = (PIMAGE_THUNK_DATA)(base + iid->OriginalFirstThunk);

		for (; pOrigThunk->u1.AddressOfData != 0; ++pThunk, ++pOrigThunk)
		{
			if (IMAGE_SNAP_BY_ORDINAL(pOrigThunk->u1.Ordinal))
				continue;

			PIMAGE_IMPORT_BY_NAME pImport = (PIMAGE_IMPORT_BY_NAME)(base + pOrigThunk->u1.AddressOfData);
			const char* mod_func_name = (const char*)pImport->Name;

			if (!::strcmp(szFunc, mod_func_name))
				return (PVOID*)&pThunk->u1.Function;
		}
	}
	return 0;
}

std::uintptr_t detour_ptr(const char *szFunc, PVOID newfunction, HMODULE module)
{
	void **func_ptr = find(szFunc, module);

	if (!func_ptr || *func_ptr == newfunction || *func_ptr == nullptr)
		return 0;

	DWORD old_rights;
	DWORD new_rights = PAGE_READWRITE;

	VirtualProtect(func_ptr, sizeof(uintptr_t), new_rights, &old_rights);

	uintptr_t ret = (uintptr_t)*func_ptr;

	*func_ptr = newfunction;

	VirtualProtect(func_ptr, sizeof(uintptr_t), old_rights, &new_rights);

	return ret;
}

bool Main(HINSTANCE hInstance, LPSTR lpCmdLine)
{
	STARTUP_LOG_SCOPE("Main");
	STARTUP_LOG("Main: after scope");

#ifdef LOCALE_SERVICE_YMIR
	extern bool g_isScreenShotKey;
	g_isScreenShotKey = true;
#endif

	STARTUP_LOG("Main: before detour WriteProcessMemory");
#if !defined(_WIN64)
	oWriteProcessMemory= (WriteProcessMemoryFn)detour_ptr("WriteProcessMemory", (PVOID)hkWriteProcessMemory, GetModuleHandleA("Kernel32.dll"));
#else
	oWriteProcessMemory = WriteProcessMemory;
#endif
	STARTUP_LOG("Main: after detour WriteProcessMemory");

	DWORD dwRandSeed=time(NULL)+(DWORD)(DWORD_PTR)GetCurrentProcess();
	srandom(dwRandSeed);
	srand(random());

	SetLogLevel(1);

#ifdef LOCALE_SERVICE_VIETNAM_MILD
	extern BOOL USE_VIETNAM_CONVERT_WEAPON_VNUM;
	USE_VIETNAM_CONVERT_WEAPON_VNUM = true;
#endif

	if (_access("perf_game_update.txt", 0)==0)
	{
		DeleteFile("perf_game_update.txt");
	}

	if (_access("newpatch.exe", 0)==0)
	{
		system("patchupdater.exe");
		return false;
	}
	// Notifica serverul anti-DDoS sa whitelistuiasca IP-ul jucatorului (thread fundal)
	{
		STARTUP_LOG_SCOPE("Metin2_RegisterIP");
		Metin2_RegisterIP();
	}

#ifndef __VTUNE__
	{
		STARTUP_LOG_SCOPE("ilInit (DevIL)");
		ilInit();
	}
#endif
	if (!Setup(lpCmdLine))
	{
		STARTUP_LOG("Setup(lpCmdLine) FAILED");
		return false;
	}
	STARTUP_LOG("Setup(lpCmdLine) OK");

#ifdef _DEBUG
	OpenLogFile(true); // true == uses syserr.txt and log.txt
#else
	OpenLogFile(false); // false == uses syserr.txt only
#endif

	static CLZO				lzo;
	static CEterPackManager	EterPackManager;

	if (!PackInitialize("pack"))
	{
		STARTUP_LOG("PackInitialize FAILED");
		LogBox("Pack Initialization failed. Check log.txt file..");
		return false;
	}

	if(LocaleService_LoadGlobal(hInstance))
		SetDefaultCodePage(LocaleService_GetCodePage());
	STARTUP_LOG("LocaleService_LoadGlobal done");

#ifdef ENABLE_CONFIG_MODULE
	STARTUP_LOG("Main: CPythonConfig init");
	static CPythonConfig m_pyConfig;
	m_pyConfig.Initialize(CLIENT_SETTING_PATH("config.cfg"));
	STARTUP_LOG("Main: CPythonConfig OK");
#endif

#ifdef ENABLE_CASUAL_MODE_SYSTEM
	static CPythonCasualModeConfig gs_kPythonCasualModeConfig;
#endif
#ifdef ENABLE_DAILY_DELIVERY_SYSTEM
	static CPythonDailyDeliveryConfig gs_kPythonDailyDeliveryConfig;
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	static CStickerCatalog gs_kStickerCatalog;
#endif

	STARTUP_LOG("Main: new CPythonApplication");
	CPythonApplication * app = new CPythonApplication;
	STARTUP_LOG("Main: CPythonApplication constructed");

	{
		STARTUP_LOG_SCOPE("CPythonApplication::Initialize");
		app->Initialize(hInstance);
	}
	STARTUP_LOG("Main: Initialize done");
	//CCheatDetectQueueMgr::Instance().Initialize();

	bool ret=false;
	{
		CPythonLauncher pyLauncher;
		CPythonExceptionSender pyExceptionSender;
		SetExceptionSender(&pyExceptionSender);

		{
			STARTUP_LOG_SCOPE("CPythonLauncher::Create");
			if (pyLauncher.Create())
			{
				ret=RunMainScript(pyLauncher, lpCmdLine);	//°ÔÀÓ ½ÇÇàÁß¿£ ÇÔ¼ö°¡ ³¡³ªÁö ¾Ê´Â´Ù.
			}
			else
			{
				STARTUP_LOG("CPythonLauncher::Create FAILED");
			}
		}

		//ProcessScanner_ReleaseQuitEvent();

		//°ÔÀÓ Á¾·á½Ã.
		STARTUP_LOG("app->Clear BEGIN");
		app->Clear();

		timeEndPeriod(1);
		pyLauncher.Clear();
	}

	STARTUP_LOG("app->Destroy BEGIN");
	g_bSingletonQuietShutdown = 1;
	app->Destroy();
	delete app;
	app = NULL;

	STARTUP_LOG("Main DONE ret=%d", ret ? 1 : 0);
	return ret;
}

HANDLE CreateMetin2GameMutex()
{
	SECURITY_ATTRIBUTES sa;
	ZeroMemory(&sa, sizeof(SECURITY_ATTRIBUTES));
	sa.nLength				= sizeof(sa);
	sa.lpSecurityDescriptor	= NULL;
	sa.bInheritHandle		= FALSE;

	return CreateMutex(&sa, FALSE, "Metin2GameMutex");
}

void DestroyMetin2GameMutex(HANDLE hMutex)
{
	if (hMutex)
	{
		ReleaseMutex(hMutex);
		hMutex = NULL;
	}
}

void __ErrorPythonLibraryIsNotExist()
{
	LogBoxf("FATAL ERROR!! Python Library file not exist!");
}

bool __IsTimeStampOption(LPSTR lpCmdLine)
{
	const char* TIMESTAMP = "/timestamp";
	return (strncmp(lpCmdLine, TIMESTAMP, strlen(TIMESTAMP))==0);
}

void __PrintTimeStamp()
{
#ifdef	_DEBUG
	if (__IS_TEST_SERVER_MODE__)
		LogBoxf("METIN2 BINARY TEST DEBUG VERSION %s  ( MS C++ %d Compiled )", __TIMESTAMP__, _MSC_VER);
	else
		LogBoxf("METIN2 BINARY DEBUG VERSION %s ( MS C++ %d Compiled )", __TIMESTAMP__, _MSC_VER);

#else
	if (__IS_TEST_SERVER_MODE__)
		LogBoxf("METIN2 BINARY TEST VERSION %s  ( MS C++ %d Compiled )", __TIMESTAMP__, _MSC_VER);
	else
		LogBoxf("METIN2 BINARY DISTRIBUTE VERSION %s ( MS C++ %d Compiled )", __TIMESTAMP__, _MSC_VER);
#endif
}

bool __IsLocaleOption(LPSTR lpCmdLine)
{
	return (strcmp(lpCmdLine, "--locale") == 0);
}

bool __IsLocaleVersion(LPSTR lpCmdLine)
{
	return (strcmp(lpCmdLine, "--perforce-revision") == 0);
}


static std::wstring WURL = L"http://94.23.77.86:56452/";


static HWND startupLogoWindow = nullptr;

void CloseStartupLogo()
{
	if (startupLogoWindow)
	{
		if (GetWindowThreadProcessId(startupLogoWindow, nullptr) != GetCurrentThreadId())
		{
			PostMessage(startupLogoWindow, WM_CLOSE, 0, 0);
			return;
		}
		DestroyWindow(startupLogoWindow);
		startupLogoWindow = nullptr;
	}
}

static void ShowStartupLogo(HINSTANCE instance)
{
	HRSRC resource = FindResourceA(instance, "AETHERUM_SPLASH", MAKEINTRESOURCEA(10));
	if (!resource)
		return;
	const auto data = static_cast<const stbi_uc*>(LockResource(LoadResource(instance, resource)));
	int width, height, channels;
	auto pixels = data ? stbi_load_from_memory(data, SizeofResource(instance, resource),
		&width, &height, &channels, 4) : nullptr;
	if (!pixels)
		return;

	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	info.bmiHeader.biWidth = width;
	info.bmiHeader.biHeight = -height;
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	HDC dc = CreateCompatibleDC(nullptr);
	void* bits = nullptr;
	HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
	if (dc && bitmap)
	{
		auto dst = static_cast<BYTE*>(bits);
		for (int i = 0; i < width * height * 4; i += 4)
		{
			BYTE alpha = pixels[i + 3];
			dst[i] = pixels[i + 2] * alpha / 255;
			dst[i + 1] = pixels[i + 1] * alpha / 255;
			dst[i + 2] = pixels[i] * alpha / 255;
			dst[i + 3] = alpha;
		}
		POINT cursor = {};
		GetCursorPos(&cursor);
		MONITORINFO monitor = { sizeof(MONITORINFO) };
		if (GetMonitorInfo(MonitorFromPoint(cursor, MONITOR_DEFAULTTOPRIMARY), &monitor))
		{
			const RECT& rect = monitor.rcMonitor;
			POINT pos = { rect.left + (rect.right - rect.left - width) / 2,
				rect.top + (rect.bottom - rect.top - height) / 2 };
			SIZE size = { width, height };
			POINT origin = {};
			BLENDFUNCTION blend = { AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
			startupLogoWindow = CreateWindowExA(WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE,
				"STATIC", "", WS_POPUP, pos.x, pos.y, width, height, nullptr, nullptr, instance, nullptr);
			HGDIOBJ old = SelectObject(dc, bitmap);
			if (startupLogoWindow && UpdateLayeredWindow(startupLogoWindow, nullptr, &pos, &size,
				dc, &origin, 0, &blend, ULW_ALPHA))
				ShowWindow(startupLogoWindow, SW_SHOWNOACTIVATE);
			SelectObject(dc, old);
		}
	}
	DeleteObject(bitmap);
	DeleteDC(dc);
	stbi_image_free(pixels);
}

int APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow)
{
#ifdef AMERIA_CLIENT_DEBUG
	OpenConsoleWindow();
	freopen("CONOUT$", "a", stderr);
#endif
	/* First thing: setting/logs dirs + DLL search path (bin\) before any delay-loaded DLL use */
	ClientPath_Initialize();
	StartupClientLog_Ensure();
	STARTUP_LOG("WinMain BEGIN cmdline='%s'", lpCmdLine ? lpCmdLine : "");

#ifdef ENABLE_REMOTERY
	Remotery* g_pRemotery = NULL;
	rmt_CreateGlobalInstance(&g_pRemotery);
#endif

	STARTUP_LOG("WinMain after Remotery");

/*
    curl_global_init(CURL_GLOBAL_ALL);

    CURL* curl = curl_easy_init();
    if (curl)
    {
        std::wstring strUrl = WURL;
        std::string url(strUrl.begin(), strUrl.end());

        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        // curl_easy_setopt(curl, CURLOPT_USERAGENT, "blabla");
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, false);

        CURLcode res = curl_easy_perform(curl);
        if (res == CURLE_OK)
        {
            // all right
        }
        else
        {
            // may contact support
        }

        curl_easy_cleanup(curl);
    }

    curl_global_cleanup();
*/

#ifdef START_WITH_ARGUMENT
	if (strstr(lpCmdLine, "--OPEN_REALM2_CLIENT") == 0)
	{
		MessageBox(NULL, " Debes abrir el juego con el archivo Jugar.exe.", "Realm2", MB_ICONSTOP);
		return 0;
	}
#endif

	
#ifdef _DEBUG
	_CrtSetDbgFlag( _CRTDBG_ALLOC_MEM_DF | _CRTDBG_CHECK_CRT_DF | _CRTDBG_LEAK_CHECK_DF );
	//_CrtSetBreakAlloc( 110247 );
#endif

	ApplicationStringTable_Initialize(hInstance);
	STARTUP_LOG("WinMain after ApplicationStringTable_Initialize");

	LocaleService_LoadConfig(CLIENT_SETTING_PATH("locale.cfg"));
	STARTUP_LOG("WinMain after LocaleService_LoadConfig");
	SetDefaultCodePage(LocaleService_GetCodePage());
	STARTUP_LOG("WinMain after SetDefaultCodePage");

	bool bQuit = false;
	bool bAuthKeyChecked = false;
	int nArgc = 0;
	PCHAR* szArgv = CommandLineToArgv( lpCmdLine, &nArgc );
	STARTUP_LOG("WinMain after CommandLineToArgv argc=%d", nArgc);

	for( int i=0; i < nArgc; i++ ) {
		if(szArgv[i] == 0)
			continue;
		if (__IsLocaleVersion(szArgv[i])) // #0000829: [M2EU] ¹öÀü ÆÄÀÏÀÌ Ç×»ó »ý±âÁö ¾Êµµ·Ï ¼öÁ¤
		{
			char szModuleName[MAX_PATH];
			char szVersionPath[MAX_PATH];
			GetModuleFileName(NULL, szModuleName, sizeof(szModuleName));
			sprintf(szVersionPath, "%s.version", szModuleName);
			FILE* fp = fopen(szVersionPath, "wt");
			if (fp)
			{
				extern int METIN2_GET_VERSION();
				fprintf(fp, "r%d\n", METIN2_GET_VERSION());
				fclose(fp);
			}
			bQuit = true;
		} else if (__IsLocaleOption(szArgv[i]))
		{
			FILE* fp=fopen(CLIENT_LOG_PATH("locale.txt"), "wt");
			fprintf(fp, "service[%s] code_page[%d]",
				LocaleService_GetName(), LocaleService_GetCodePage());
			fclose(fp);
			bQuit = true;
		} else if (__IsTimeStampOption(szArgv[i]))
		{
			__PrintTimeStamp();
			bQuit = true;
		} else if ((strcmp(szArgv[i], "--force-set-locale") == 0))
		{
			if (nArgc <= i + 2)
			{
				MessageBox(NULL, "Invalid arguments", ApplicationStringTable_GetStringz(IDS_APP_NAME, "APP_NAME"), MB_ICONSTOP);
				goto Clean;
			}

			const char* localeName = szArgv[++i];
			const char* localePath = szArgv[++i];

			LocaleService_ForceSetLocale(localeName, localePath);
		}
	}

	if(bQuit)
		goto Clean;

#if defined(NEEDED_COMMAND_ARGUMENT)
	if (strstr(lpCmdLine, NEEDED_COMMAND_ARGUMENT) == 0) {
		MessageBox(NULL, ApplicationStringTable_GetStringz(IDS_ERR_MUST_LAUNCH_FROM_PATCHER, "ERR_MUST_LAUNCH_FROM_PATCHER"), ApplicationStringTable_GetStringz(IDS_APP_NAME, "APP_NAME"), MB_ICONSTOP);
			goto Clean;
	}
#endif

#if defined(NEEDED_COMMAND_CLIPBOARD)
	{
		CHAR szSecKey[256];
		CPostIt cPostIt( "VOLUME1" );

		if( cPostIt.Get( "SEC_KEY", szSecKey, sizeof(szSecKey) ) == FALSE ) {
			MessageBox(NULL, ApplicationStringTable_GetStringz(IDS_ERR_MUST_LAUNCH_FROM_PATCHER, "ERR_MUST_LAUNCH_FROM_PATCHER"), ApplicationStringTable_GetStringz(IDS_APP_NAME, "APP_NAME"), MB_ICONSTOP);
			goto Clean;
		}
		if( strstr(szSecKey, NEEDED_COMMAND_CLIPBOARD) == 0 ) {
			MessageBox(NULL, ApplicationStringTable_GetStringz(IDS_ERR_MUST_LAUNCH_FROM_PATCHER, "ERR_MUST_LAUNCH_FROM_PATCHER"), ApplicationStringTable_GetStringz(IDS_APP_NAME, "APP_NAME"), MB_ICONSTOP);
			goto Clean;
		}
		cPostIt.Empty();
	}
#endif

	STARTUP_LOG("WinMain before Main()");
	ShowStartupLogo(hInstance);
	Main(hInstance, lpCmdLine);
	CloseStartupLogo();
	STARTUP_LOG("WinMain AFTER Main");

	::CoUninitialize();

	if(gs_szErrorString[0])
		MessageBox(NULL, gs_szErrorString, ApplicationStringTable_GetStringz(IDS_APP_NAME, "APP_NAME"), MB_ICONSTOP);
Clean:
#ifdef ENABLE_REMOTERY
	if (g_pRemotery)
		rmt_DestroyGlobalInstance(g_pRemotery);
#endif
	SAFE_FREE_GLOBAL(szArgv);

	return 0;
}

static void GrannyError(granny_log_message_type Type, granny_log_message_origin Origin, char const* File, granny_int32x Line, char const* Error, void* UserData)
{
	if (Origin == GrannyFileReadingLogMessage || Origin == GrannyControlLogMessage || Origin == GrannyMeshBindingLogMessage)
		return;
	//TraceError("GRANNY: %s(%d): ERROR: %s --- [%d] %s --- [%d] %s", File, Line, Error, Type, GrannyGetLogMessageTypeString(Type), Origin, GrannyGetLogMessageOriginString(Origin));
}

int Setup(LPSTR lpCmdLine)
{
	TIMECAPS tc;

	if (timeGetDevCaps(&tc, sizeof(TIMECAPS)) != TIMERR_NOERROR)
		return 0;

	const UINT wTimerRes = MINMAX(tc.wPeriodMin, 1, tc.wPeriodMax);
	timeBeginPeriod(wTimerRes);

	granny_log_callback Callback;
    Callback.Function = GrannyError;
    Callback.UserData = 0;
    GrannySetLogCallback(&Callback);
	return 1;
}

