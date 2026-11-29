/**
 * @file PythonHorseMgr.cpp
 * @brief Horse Rework System - Client Side Implementation
 * @author SPINU DEV
 * @date 2026
 */

#include "StdAfx.h"

#ifdef ENABLE_HORSE_REWORK

#include "PythonHorseMgr.h"
#include "PythonNetworkStream.h"
#include "Packet.h"

CPythonHorseMgr::CPythonHorseMgr()
{
	Clear();
}

CPythonHorseMgr::~CPythonHorseMgr()
{
	Destroy();
}

void CPythonHorseMgr::Clear()
{
	m_bHorseLevel = 0;
	m_dwRequiredYang = 0;
	m_dwCooldownEnd = 0;
	m_dwCooldownDuration = 0;
	m_vecRequiredItems.clear();
}

void CPythonHorseMgr::Destroy()
{
	Clear();
}

bool CPythonHorseMgr::RecvHorsePacket(const TPacketGCHorseManager* p)
{
	if (!p)
		return false;

	m_bHorseLevel = p->bHorseLevel;
	m_dwRequiredYang = p->dwRequiredYang;
	m_dwCooldownEnd = p->dwCooldownEnd;
	m_dwCooldownDuration = p->dwCooldownDuration;

	m_vecRequiredItems.clear();
	for (int i = 0; i < 3; ++i)
	{
		if (p->aRequiredItems[i].dwVnum > 0)
		{
			SRequiredItem item;
			item.dwVnum = p->aRequiredItems[i].dwVnum;
			item.dwCount = p->aRequiredItems[i].dwCount;
			m_vecRequiredItems.push_back(item);
		}
	}

	return true;
}

void CPythonHorseMgr::SendOpenPacket()
{
	TPacketCGHorseManager packet;
	packet.bHeader = HEADER_CG_HORSE_MANAGER;
	packet.bAction = HORSE_MANAGER_OPEN;
	
	CPythonNetworkStream::Instance().Send(sizeof(packet), &packet);
}

void CPythonHorseMgr::SendUpgradePacket()
{
	TPacketCGHorseManager packet;
	packet.bHeader = HEADER_CG_HORSE_MANAGER;
	packet.bAction = HORSE_MANAGER_UPGRADE;
	
	CPythonNetworkStream::Instance().Send(sizeof(packet), &packet);
}

#endif // ENABLE_HORSE_REWORK
