// stdafx.cpp : source file that includes just the standard includes
//	UserInterface.pch will be the pre-compiled header
//	stdafx.obj will contain the pre-compiled type information

#include "stdafx.h"
#include <windows.h>
#include <wininet.h>
#pragma comment(lib, "wininet.lib")

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
#include "PythonNonPlayer.h"

bool IsBoss(DWORD race)
{
#ifdef NAMECOLOR_BOSS_CLIENT
	if (race == 691 || race == 692 || race == 693)
		return true;
#endif
	const CPythonNonPlayer::TMobTable* pMobTable = CPythonNonPlayer::Instance().GetTable(race);
	if (!pMobTable)
		return false;
	return pMobTable->bRank >= CPythonNonPlayer::MOB_RANK_BOSS && pMobTable->bType == 0;
}

bool GetDungeonNPC(DWORD mobIndex)
{
	if (mobIndex >= 9860 && mobIndex <= 9871)
		return true;

	switch (mobIndex)
	{
		case 20371:
		case 20367:
		case 9023:
		case 20348:
		case 30121:
		case 9043:
		case 20394:
		case 9045:
		case 20412:
		case 9042:
		case 20419:
		case 20173:
		case 9032:
		case 20395:
		case 9044:
		case 9025:
		case 20423:
		case 9038:
		case 9046:
		case 90009:
			return true;
	}
	return false;
}
#endif

std::string httpGet(const std::string& url) {
	HINTERNET hInternet = InternetOpen(TEXT("MyApp"), INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
	if (hInternet == NULL) {
		return "empty";
	}
	HINTERNET hUrl = InternetOpenUrl(hInternet, TEXT(url.c_str()), NULL, 0, INTERNET_FLAG_RELOAD, 0);
	if (hUrl == NULL) {
		InternetCloseHandle(hInternet);
		return "empty";
	}
	std::string contents;
	char buffer[4096];
	DWORD bytesRead = 0;
	while (InternetReadFile(hUrl, buffer, sizeof(buffer), &bytesRead) && bytesRead > 0) {
		contents.append(buffer, bytesRead);
	}
	InternetCloseHandle(hUrl);
	InternetCloseHandle(hInternet);
	return contents;
}