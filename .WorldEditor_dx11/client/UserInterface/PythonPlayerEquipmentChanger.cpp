#include "StdAfx.h"
#include "PythonPlayer.h"

#ifdef ENABLE_EQUIPMENT_CHANGER

void CPythonPlayer::ClearEquipmentChangerInfo()
{
	m_equipmentChangerPageCount = 1;
	memset(m_equipmentChangerPages, 0, sizeof(m_equipmentChangerPages));

	for (BYTE page = 0; page < EQUIPMENT_CHANGER_PAGE_MAX; ++page)
	{
		for (BYTE slot = 0; slot < EQUIPMENT_CHANGER_SLOT_MAX; ++slot)
		{
			m_equipmentChangerPages[page].cells[slot] = -1;
			m_equipmentChangerPages[page].cellWindows[slot] = 0;
		}
		m_equipmentChangerPages[page].partyBonus = EQUIPMENT_CHANGER_PARTY_BONUS_NONE;
	}
}

void CPythonPlayer::SetEquipmentChangerData(BYTE unlockedPageCount, const void* pageData, WORD pageDataSize)
{
	ClearEquipmentChangerInfo();
	m_equipmentChangerPageCount = unlockedPageCount;

	if (m_equipmentChangerPageCount < 1)
		m_equipmentChangerPageCount = 1;

	if (!pageData || pageDataSize < sizeof(TPacketGCEquipmentChangerPage))
		return;

	const WORD pageCount = pageDataSize / sizeof(TPacketGCEquipmentChangerPage);
	const TPacketGCEquipmentChangerPage* pages = (const TPacketGCEquipmentChangerPage*) pageData;
	const WORD copyCount = MIN(pageCount, EQUIPMENT_CHANGER_PAGE_MAX);

	for (WORD page = 0; page < copyCount; ++page)
	{
		strncpy(m_equipmentChangerPages[page].name, pages[page].name, sizeof(m_equipmentChangerPages[page].name) - 1);
		m_equipmentChangerPages[page].name[sizeof(m_equipmentChangerPages[page].name) - 1] = '\0';
		m_equipmentChangerPages[page].dsDeck = pages[page].dsDeck;
		m_equipmentChangerPages[page].partyBonus = pages[page].partyBonus;
		memcpy(m_equipmentChangerPages[page].cells, pages[page].cells, sizeof(m_equipmentChangerPages[page].cells));
		memcpy(m_equipmentChangerPages[page].cellWindows, pages[page].cellWindows, sizeof(m_equipmentChangerPages[page].cellWindows));
	}
}

const char* CPythonPlayer::GetEquipmentChangerPageName(BYTE pageIndex) const
{
	if (pageIndex >= EQUIPMENT_CHANGER_PAGE_MAX)
		return "";

	return m_equipmentChangerPages[pageIndex].name;
}

int CPythonPlayer::GetEquipmentChangerCell(BYTE pageIndex, BYTE slotIndex) const
{
	if (pageIndex >= EQUIPMENT_CHANGER_PAGE_MAX || slotIndex >= EQUIPMENT_CHANGER_SLOT_MAX)
		return -1;

	return m_equipmentChangerPages[pageIndex].cells[slotIndex];
}

BYTE CPythonPlayer::GetEquipmentChangerCellWindow(BYTE pageIndex, BYTE slotIndex) const
{
	if (pageIndex >= EQUIPMENT_CHANGER_PAGE_MAX || slotIndex >= EQUIPMENT_CHANGER_SLOT_MAX)
		return 0;

	return m_equipmentChangerPages[pageIndex].cellWindows[slotIndex];
}

BYTE CPythonPlayer::GetEquipmentChangerDSDeck(BYTE pageIndex) const
{
	if (pageIndex >= EQUIPMENT_CHANGER_PAGE_MAX)
		return 0;

	return m_equipmentChangerPages[pageIndex].dsDeck;
}

BYTE CPythonPlayer::GetEquipmentChangerPartyBonus(BYTE pageIndex) const
{
	if (pageIndex >= EQUIPMENT_CHANGER_PAGE_MAX)
		return EQUIPMENT_CHANGER_PARTY_BONUS_NONE;

	return m_equipmentChangerPages[pageIndex].partyBonus;
}

#endif
