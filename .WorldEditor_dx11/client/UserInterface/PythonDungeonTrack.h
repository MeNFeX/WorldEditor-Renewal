#pragma once

#ifdef __DUNGEON_INFO__

#include <string>
#include <vector>

struct SDungeonTrackEntry
{
	std::string stId;
	std::string stDisplayName;
	std::string stQuestFlagName;
	std::string stHandler;

	DWORD dwBossVnum;
	DWORD dwTrackBossVnum;
	DWORD dwBossMobVnum;
	DWORD dwNpcVnum;
	DWORD dwTicketVnum;
	int iTicketCount;

	int iLevelMin;
	int iLevelMax;
	int iCooldownSec;

	bool bEnabled;
	bool bShowInTrack;
	bool bGroup;

	// ticket list (vnum, count) pairs
	std::vector<std::pair<DWORD, int>> vecTickets;
};

class CPythonDungeonTrack : public CSingleton<CPythonDungeonTrack>
{
public:
	CPythonDungeonTrack();
	virtual ~CPythonDungeonTrack();

	bool LoadFromPack(const char* pszPath);
	bool IsLoaded() const { return m_bLoaded; }
	void Clear();

	const std::vector<SDungeonTrackEntry>& GetEntries() const { return m_vecEntries; }
	int GetEntryCount() const { return (int)m_vecEntries.size(); }
	const SDungeonTrackEntry* GetEntryByIndex(int iIdx) const;
	const SDungeonTrackEntry* GetEntryByTrackBoss(DWORD dwVnum) const;

private:
	bool m_bLoaded;
	std::vector<SDungeonTrackEntry> m_vecEntries;
};

#endif // __DUNGEON_INFO__
