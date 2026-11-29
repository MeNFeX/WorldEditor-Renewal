#include "StdAfx.h"
#include "PythonNetworkStream.h"
#include "Packet.h"

#ifdef ENABLE_ITEM_STICKER_SYSTEM
#include "PythonPlayer.h"
#include "../GameLib/ItemManager.h"
#include "../../share/m2_item_sticker.hpp"

namespace
{
	void ApplyLocalItemStickerPreview(BYTE bStickerWindow, WORD wStickerSlot, BYTE bTargetWindow, WORD wTargetSlot,
		WORD wU, WORD wV, WORD wScale, WORD wRotation, DWORD dwSurfaceId, DWORD dwFlags)
	{
		const TItemPos stickerPos(bStickerWindow, wStickerSlot);
		const TItemPos targetPos(bTargetWindow, wTargetSlot);

		const TItemData* pStickerItem = CPythonPlayer::Instance().GetItemData(stickerPos);
		const TItemData* pTargetItem = CPythonPlayer::Instance().GetItemData(targetPos);
		if (!pStickerItem || !pTargetItem || pStickerItem->vnum == 0 || pTargetItem->vnum == 0)
			return;

		TItemStickerData data;
		data.Clear();
		data.dwStickerVnum = pStickerItem->vnum;
		data.wU = wU;
		data.wV = wV;
		data.wScale = wScale;
		data.wRotation = wRotation;
		data.dwSurfaceId = dwSurfaceId;
		data.dwFlags = dwFlags;

		CItemData* pItemData = nullptr;
		if (CItemManager::Instance().GetItemDataPointer(pTargetItem->vnum, &pItemData) && pItemData)
		{
			if (pItemData->GetType() == CItemData::ITEM_TYPE_COSTUME)
			{
				switch (pItemData->GetSubType())
				{
				case CItemData::COSTUME_BODY:
					data.bTargetType = STICKER_TARGET_COSTUME_BODY;
					break;
				case CItemData::COSTUME_HAIR:
					data.bTargetType = STICKER_TARGET_COSTUME_HAIR;
					break;
				case CItemData::COSTUME_WEAPON:
					data.bTargetType = STICKER_TARGET_COSTUME_WEAPON;
					break;
				default:
					break;
				}
			}
		}

		CPythonPlayer::Instance().SetItemStickerData(targetPos, data);
	}
}

bool CPythonNetworkStream::SendItemStickerApplyPacket(BYTE bStickerWindow, WORD wStickerSlot, BYTE bTargetWindow, WORD wTargetSlot,
	WORD wU, WORD wV, WORD wScale, WORD wRotation, DWORD dwSurfaceId, DWORD dwFlags)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGItemStickerApply pack;
	memset(&pack, 0, sizeof(pack));
	pack.bHeader = HEADER_CG_ITEM_STICKER;
	pack.bSubHeader = ITEM_STICKER_SUBHEADER_CG_APPLY;
	pack.bStickerWindow = bStickerWindow;
	pack.wStickerSlot = wStickerSlot;
	pack.bTargetWindow = bTargetWindow;
	pack.wTargetSlot = wTargetSlot;
	pack.wU = wU;
	pack.wV = wV;
	pack.wScale = wScale;
	pack.wRotation = wRotation;
	pack.dwSurfaceId = dwSurfaceId;
	pack.dwFlags = dwFlags;

	if (!Send(sizeof(pack), &pack))
		return false;

	ApplyLocalItemStickerPreview(bStickerWindow, wStickerSlot, bTargetWindow, wTargetSlot,
		wU, wV, wScale, wRotation, dwSurfaceId, dwFlags);
	__RefreshInventoryWindow();

	return SendSequence();
}

bool CPythonNetworkStream::SendItemStickerScaleLimitsRequestPacket(BYTE bStickerWindow, WORD wStickerSlot, BYTE bTargetWindow, WORD wTargetSlot)
{
	if (!__CanActMainInstance())
		return true;

	TPacketCGItemStickerScaleLimits pack;
	memset(&pack, 0, sizeof(pack));
	pack.bHeader = HEADER_CG_ITEM_STICKER;
	pack.bSubHeader = ITEM_STICKER_SUBHEADER_CG_SCALE_LIMITS;
	pack.bStickerWindow = bStickerWindow;
	pack.wStickerSlot = wStickerSlot;
	pack.bTargetWindow = bTargetWindow;
	pack.wTargetSlot = wTargetSlot;

	if (!Send(sizeof(pack), &pack))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvItemStickerPacket()
{
	TPacketGCItemStickerScaleLimits pack;
	if (!Recv(sizeof(pack), &pack))
		return false;

	if (pack.bSubHeader != ITEM_STICKER_SUBHEADER_GC_SCALE_LIMITS)
		return false;

	PyCallClassMemberFunc(m_apoPhaseWnd[PHASE_WINDOW_GAME], "BINARY_ItemStickerScaleLimits",
		Py_BuildValue("(iiiiiii)",
			pack.bStickerWindow, pack.wStickerSlot, pack.bTargetWindow, pack.wTargetSlot,
			pack.wDefaultScale, pack.wMinScale, pack.wMaxScale));

	return true;
}

#endif
