#include "StdAfx.h"
#include "PythonNetworkStream.h"
#include "PythonPlayer.h"
#include "Packet.h"

#ifdef ENABLE_EQUIPMENT_CHANGER

bool CPythonNetworkStream::SendEquipmentChanger(BYTE subheader, const void* data, int size)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGEquipmentChanger pack;
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = subheader;

	if (!Send(sizeof(pack), &pack))
		return false;

	if (data && size > 0)
	{
		if (!Send(size, data))
			return false;
	}

	return SendSequence();
}

bool CPythonNetworkStream::SendEquipmentChangerRequestOpen()
{
	return SendEquipmentChanger(EC_SUBHEADER_CG_OPEN, NULL, 0);
}

bool CPythonNetworkStream::SendEquipmentChangerAttachItem(BYTE pageIndex, BYTE slotIndex, BYTE invWindow, int invPos)
{
	TPacketCGEquipmentChangerAttach pack;
	memset(&pack, 0, sizeof(pack));
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = EC_SUBHEADER_CG_ATTACH_ITEM;
	pack.pageIndex = pageIndex;
	pack.slotIndex = slotIndex;
	pack.invWindow = invWindow;
	pack.invPos = invPos;
	return Send(sizeof(pack), &pack) && SendSequence();
}

bool CPythonNetworkStream::SendEquipmentChangerEquip(BYTE pageIndex)
{
	TPacketCGEquipmentChangerPage pack;
	memset(&pack, 0, sizeof(pack));
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = EC_SUBHEADER_CG_EQUIP;
	pack.pageIndex = pageIndex;
	return Send(sizeof(pack), &pack) && SendSequence();
}

bool CPythonNetworkStream::SendEquipmentChangerResetPage(BYTE pageIndex)
{
	TPacketCGEquipmentChangerPage pack;
	memset(&pack, 0, sizeof(pack));
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = EC_SUBHEADER_CG_RESET_PAGE;
	pack.pageIndex = pageIndex;
	return Send(sizeof(pack), &pack) && SendSequence();
}

bool CPythonNetworkStream::SendEquipmentChangerPageName(BYTE pageIndex, const char* name)
{
	TPacketCGEquipmentChangerPageName pack;
	memset(&pack, 0, sizeof(pack));
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = EC_SUBHEADER_CG_SET_PAGE_NAME;
	pack.pageIndex = pageIndex;
	if (name)
	{
		strncpy(pack.name, name, sizeof(pack.name) - 1);
		pack.name[sizeof(pack.name) - 1] = '\0';
	}
	return Send(sizeof(pack), &pack) && SendSequence();
}

bool CPythonNetworkStream::SendEquipmentChangerSelectDragonSoulDeck(BYTE pageIndex, BYTE deckIndex)
{
	TPacketCGEquipmentChangerByte pack;
	memset(&pack, 0, sizeof(pack));
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = EC_SUBHEADER_CG_SET_DS_DECK;
	pack.pageIndex = pageIndex;
	pack.value = deckIndex;
	return Send(sizeof(pack), &pack) && SendSequence();
}

bool CPythonNetworkStream::SendEquipmentChangerPartyBonus(BYTE pageIndex, BYTE bonusIndex)
{
	TPacketCGEquipmentChangerByte pack;
	memset(&pack, 0, sizeof(pack));
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = EC_SUBHEADER_CG_SET_PARTY_BONUS;
	pack.pageIndex = pageIndex;
	pack.value = bonusIndex;
	return Send(sizeof(pack), &pack) && SendSequence();
}

bool CPythonNetworkStream::SendEquipmentChangerRequestPageUnlock(BYTE pageIndex)
{
	TPacketCGEquipmentChangerPage pack;
	memset(&pack, 0, sizeof(pack));
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = EC_SUBHEADER_CG_REQUEST_UNLOCK;
	pack.pageIndex = pageIndex;
	return Send(sizeof(pack), &pack) && SendSequence();
}

bool CPythonNetworkStream::SendEquipmentChangerPageUnlock(BYTE pageIndex)
{
	TPacketCGEquipmentChangerPage pack;
	memset(&pack, 0, sizeof(pack));
	pack.header = HEADER_CG_EQUIPMENT_CHANGER;
	pack.subheader = EC_SUBHEADER_CG_CONFIRM_UNLOCK;
	pack.pageIndex = pageIndex;
	return Send(sizeof(pack), &pack) && SendSequence();
}

bool CPythonNetworkStream::RecvEquipmentChanger()
{
	TPacketGCEquipmentChangerGCPacket pack;
	memset(&pack, 0, sizeof(pack));

	if (!Recv(sizeof(pack), &pack))
		return false;

	if (pack.header != HEADER_GC_EQUIPMENT_CHANGER)
	{
		TraceError("RecvEquipmentChanger: unexpected header %u", pack.header);
		return true;
	}

	switch (pack.subheader)
	{
		case EC_SUBHEADER_GC_OPEN:
		case EC_SUBHEADER_GC_REFRESH:
		{
			CPythonPlayer::Instance().SetEquipmentChangerData(
				pack.data0,
				pack.data.pages,
				sizeof(pack.data.pages));
			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "RefreshEquipmentChanger", Py_BuildValue("()"));
			return true;
		}

		case EC_SUBHEADER_GC_UNLOCK_REQUEST:
		{
			long long unlockCost = pack.data.unlock.cost;
			if (unlockCost <= 0 || unlockCost > 10000000000LL)
				unlockCost = 1000000LL;

			PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "EquipmentChangerUnlockPage",
				Py_BuildValue("(i()L)", pack.data0, unlockCost));
			return true;
		}
	}

	TraceError("RecvEquipmentChanger: unknown subheader %u", pack.subheader);
	return true;
}

#endif
