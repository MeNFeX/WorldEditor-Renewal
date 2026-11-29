/**
 * @file PythonHorseMgr.h
 * @brief Horse Rework System - Client Side
 * @author SPINU DEV
 * @date 2026
 */

#pragma once

#ifdef ENABLE_HORSE_REWORK

#include "Packet.h"
#include <vector>

class CPythonHorseMgr : public CSingleton<CPythonHorseMgr>
{
public:
	struct SRequiredItem
	{
		DWORD dwVnum;
		DWORD dwCount;
	};

public:
	CPythonHorseMgr();
	virtual ~CPythonHorseMgr();

	void	Clear();
	void	Destroy();

	// Packet handling
	bool	RecvHorsePacket(const TPacketGCHorseManager* p);
	void	SendOpenPacket();
	void	SendUpgradePacket();

	// Getters for Python
	BYTE	GetHorseLevel() const { return m_bHorseLevel; }
	DWORD	GetRequiredYang() const { return m_dwRequiredYang; }
	DWORD	GetCooldownEnd() const { return m_dwCooldownEnd; }
	DWORD	GetCooldownDuration() const { return m_dwCooldownDuration; }
	
	const std::vector<SRequiredItem>& GetRequiredItems() const { return m_vecRequiredItems; }

private:
	BYTE	m_bHorseLevel;
	DWORD	m_dwRequiredYang;
	DWORD	m_dwCooldownEnd;
	DWORD	m_dwCooldownDuration;
	std::vector<SRequiredItem> m_vecRequiredItems;
};

#endif // ENABLE_HORSE_REWORK
