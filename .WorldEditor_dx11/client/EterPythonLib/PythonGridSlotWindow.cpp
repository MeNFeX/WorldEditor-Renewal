#include "StdAfx.h"
#include "../eterBase/CRC32.h"
#include "PythonGridSlotWindow.h"

#ifdef ENABLE_FISH_EVENT
#include "../UserInterface/GameType.h"

namespace
{
	enum
	{
		FISH_EVENT_GRID_COLS = 6,
		FISH_EVENT_GRID_ROWS = 4,
		FISH_EVENT_GRID_SLOTS = 24,
	};

	struct SFishEventShapeInfo
	{
		BYTE bOffsetCount;
		BYTE bOffsets[6];
	};

	static const SFishEventShapeInfo g_aFishEventShapeInfo[FISH_EVENT_SHAPE_MAX_NUM] =
	{
		{ 0, { 0, 0, 0, 0, 0, 0 } },
		{ 3, { 0, 6, 12, 0, 0, 0 } },
		{ 1, { 0, 0, 0, 0, 0, 0 } },
		{ 3, { 0, 6, 7, 0, 0, 0 } },
		{ 3, { 0, 1, 7, 0, 0, 0 } },
		{ 4, { 0, 1, 6, 7, 0, 0 } },
		{ 4, { 0, 1, 7, 8, 0, 0 } },
		{ 6, { 0, 1, 2, 6, 7, 8 } },
	};

	static bool IsFishEventShapeInBounds(DWORD dwAnchorSlot, const SFishEventShapeInfo& rkInfo)
	{
		const int iAnchorCol = int(dwAnchorSlot % FISH_EVENT_GRID_COLS);
		const int iAnchorRow = int(dwAnchorSlot / FISH_EVENT_GRID_COLS);

		for (BYTE i = 0; i < rkInfo.bOffsetCount; ++i)
		{
			const int iOffset = int(rkInfo.bOffsets[i]);
			const int iSlotCol = iAnchorCol + (iOffset % FISH_EVENT_GRID_COLS);
			const int iSlotRow = iAnchorRow + (iOffset / FISH_EVENT_GRID_COLS);

			if (iSlotCol < 0 || iSlotCol >= FISH_EVENT_GRID_COLS)
				return false;
			if (iSlotRow < 0 || iSlotRow >= FISH_EVENT_GRID_ROWS)
				return false;
			if (dwAnchorSlot + rkInfo.bOffsets[i] >= FISH_EVENT_GRID_SLOTS)
				return false;
		}

		return true;
	}

	static DWORD GetFishEventAnchorSlot(const std::list<UI::CSlotWindow::TSlot*>& c_rSlotList)
	{
		DWORD dwAnchorSlot = c_rSlotList.front()->dwSlotNumber;
		for (std::list<UI::CSlotWindow::TSlot*>::const_iterator itor = c_rSlotList.begin(); itor != c_rSlotList.end(); ++itor)
		{
			if ((*itor)->dwSlotNumber < dwAnchorSlot)
				dwAnchorSlot = (*itor)->dwSlotNumber;
		}
		return dwAnchorSlot;
	}
}
#endif

using namespace UI;

void CGridSlotWindow::OnRenderPickingSlot()
{
	if (!UI::CWindowManager::Instance().IsAttaching())
		return;

	BYTE byWidth, byHeight;
	UI::CWindowManager::Instance().GetAttachingIconSize(&byWidth, &byHeight);

	std::list<TSlot*> SlotList;
	if (GetPickedSlotList(byWidth, byHeight, &SlotList))
	{
		DWORD dwSlotNumber = UI::CWindowManager::Instance().GetAttachingSlotNumber();
		DWORD dwItemIndex = UI::CWindowManager::Instance().GetAttachingIndex();

#ifdef ENABLE_FISH_EVENT
		if (SLOT_TYPE_FISH_EVENT == UI::CWindowManager::Instance().GetAttachingType())
		{
			const DWORD dwAnchorSlot = GetFishEventAnchorSlot(SlotList);
			const bool bCanPlace = CheckMoving(dwSlotNumber, dwItemIndex, SlotList);

			if (bCanPlace)
				CPythonGraphic::Instance().SetDiffuseColor(1.0f, 1.0f, 1.0f, 0.5f);
			else
				CPythonGraphic::Instance().SetDiffuseColor(1.0f, 0.0f, 0.0f, 0.5f);

			if (dwItemIndex >= FISH_EVENT_SHAPE_1 && dwItemIndex < FISH_EVENT_SHAPE_MAX_NUM)
			{
				const SFishEventShapeInfo& rkInfo = g_aFishEventShapeInfo[dwItemIndex];
				for (BYTE i = 0; i < rkInfo.bOffsetCount; ++i)
				{
					TSlot* pSlot;
					const DWORD dwSlot = dwAnchorSlot + rkInfo.bOffsets[i];

					if (!GetSlotPointer(dwSlot, &pSlot))
						continue;

					CPythonGraphic::Instance().RenderBar2d(
						m_rect.left + pSlot->ixPosition,
						m_rect.top + pSlot->iyPosition,
						m_rect.left + pSlot->ixPosition + pSlot->ixCellSize,
						m_rect.top + pSlot->iyPosition + pSlot->iyCellSize);
				}
			}

			return;
		}
#endif

		// UseMode ???..
		if (m_isUseMode)
		{
			// Pick ?? ???????? ??????..
			TSlot * pSlot = *SlotList.begin();
			TSlot * pCenterSlot;
			if (GetSlotPointer(pSlot->dwCenterSlotNumber, &pCenterSlot))
			if (pCenterSlot->isItem)
			{
				if (m_isUsableItem)
					CPythonGraphic::Instance().SetDiffuseColor(1.0f, 1.0f, 0.0f, 0.5f);
				else
					CPythonGraphic::Instance().SetDiffuseColor(1.0f, 0.0f, 0.0f, 0.5f);

				CPythonGraphic::Instance().RenderBar2d(	m_rect.left + pCenterSlot->ixPosition,
														m_rect.top + pCenterSlot->iyPosition,
														m_rect.left + pCenterSlot->ixPosition + pCenterSlot->byxPlacedItemSize * ITEM_WIDTH,
														m_rect.top + pCenterSlot->iyPosition + pCenterSlot->byyPlacedItemSize * ITEM_HEIGHT);
				return;
			}
		}

		// ???? ??? ????
		if (CheckMoving(dwSlotNumber, dwItemIndex, SlotList))
			CPythonGraphic::Instance().SetDiffuseColor(1.0f, 1.0f, 1.0f, 0.5f);
		else
			CPythonGraphic::Instance().SetDiffuseColor(1.0f, 0.0f, 0.0f, 0.5f);

		RECT Rect;
		Rect.left = m_rect.right;
		Rect.top = m_rect.bottom;
		Rect.right = 0;
		Rect.bottom = 0;

		for (std::list<TSlot*>::iterator itor = SlotList.begin(); itor != SlotList.end(); ++itor)
		{
			TSlot * pSlot = *itor;
			Rect.left = min(Rect.left, m_rect.left + pSlot->ixPosition);
			Rect.top = min(Rect.top, m_rect.top + pSlot->iyPosition);
			Rect.right = max(Rect.right, m_rect.left + pSlot->ixPosition + pSlot->byxPlacedItemSize*ITEM_WIDTH);
			Rect.bottom = max(Rect.bottom, m_rect.top + pSlot->iyPosition + pSlot->byyPlacedItemSize*ITEM_HEIGHT);
		}

		CPythonGraphic::Instance().RenderBar2d(Rect.left, Rect.top, Rect.right, Rect.bottom);
	}
}

BOOL CGridSlotWindow::GetPickedSlotPointer(TSlot ** ppSlot)
{
	if (!UI::CWindowManager::Instance().IsAttaching())
		return CSlotWindow::GetPickedSlotPointer(ppSlot);

	BYTE byWidth, byHeight;
	UI::CWindowManager::Instance().GetAttachingIconSize(&byWidth, &byHeight);

	std::list<TSlot*> SlotList;
	if (!GetPickedSlotList(byWidth, byHeight, &SlotList))
		return FALSE;

#ifdef ENABLE_FISH_EVENT
	if (SLOT_TYPE_FISH_EVENT == UI::CWindowManager::Instance().GetAttachingType())
	{
		const DWORD dwAnchorSlot = GetFishEventAnchorSlot(SlotList);
		return GetSlotPointer(dwAnchorSlot, ppSlot);
	}
#endif

	TSlot * pMinSlot = NULL;
	//DWORD dwSlotNumber = UI::CWindowManager::Instance().GetAttachingSlotNumber();
	//DWORD dwAttachingItemIndex = UI::CWindowManager::Instance().GetAttachingIndex();

	for (std::list<TSlot*>::iterator itor = SlotList.begin(); itor != SlotList.end(); ++itor)
	{
		TSlot * pSlot = *itor;

		// NOTE : ?? ???? ??? ???????? ???????? ??? ???? ???? ???? ???? ??????? ???????.
		//        ?????????? ???? ???.. ?? ???? ????? ????? - [levites]
		if (!pMinSlot)
		{
			pMinSlot = pSlot;
		}
		else
		{
			if (pSlot->dwSlotNumber < pMinSlot->dwSlotNumber)
			{
				pMinSlot = pSlot;
			}
			else
			{
				if (!pMinSlot->isItem && pSlot->isItem)
				{
					pMinSlot = pSlot;
				}
			}
		}
	}

	if (!pMinSlot)
	{
		return FALSE;
	}
	else
	{
		TSlot * pCenterSlot;
		if (!GetSlotPointer(pMinSlot->dwCenterSlotNumber, &pCenterSlot))
			return FALSE;

		*ppSlot = pCenterSlot;

		// ???? ???????? ??? ??? ?????..
		if (UI::CWindowManager::Instance().IsAttaching())
		{
			DWORD dwSlotNumber = UI::CWindowManager::Instance().GetAttachingSlotNumber();

			if (dwSlotNumber == pCenterSlot->dwSlotNumber)
			{
				*ppSlot = pMinSlot;
			}
		}
	}

	return TRUE;
}

BOOL CGridSlotWindow::GetPickedSlotList(int iWidth, int iHeight, std::list<TSlot*> * pSlotPointerList)
{
	long lx, ly;
	GetMouseLocalPosition(lx, ly);

	if (lx < 0)
		return FALSE;
	if (ly < 0)
		return FALSE;
	if (lx >= GetWidth())
		return FALSE;
	if (ly >= GetHeight())
		return FALSE;

	pSlotPointerList->clear();

		int ix, iy;
	if (GetPickedGridSlotPosition(lx, ly, &ix, &iy))
	{
		int ixStart = 0, ixEnd = 0;

		if (1 == iWidth)
		{
			ixStart = ix;
			ixEnd = ix;
		}
		else if (2 == iWidth)
		{
			ixStart = ix;
			ixEnd = ix + 1;
		}
		else if (3 == iWidth)
		{
			ixStart = ix - 1;
			ixEnd = ix + 1;
		}
		else
		{
			int ixHalfStep = (iWidth / 2);
			ixStart = int(ix) - int(ixHalfStep - (ixHalfStep % 2));
			ixEnd = int(ix) + int(ixHalfStep);
		}

		// FIXME : ????? ?? ??? ?????? ??? - [levites]
		int iyStart = 0, iyEnd = 0;

		if (1 == iHeight)
		{
			iyStart = iy;
			iyEnd = iy;
		}
		else if (2 == iHeight)
		{
			iyStart = iy;
			iyEnd = iy + 1;
		}
		else if (3 == iHeight)
		{
			iyStart = iy - 1;
			iyEnd = iy + 1;
		}

		if (ixStart < 0)
		{
			ixEnd += -ixStart;
			ixStart = 0;
		}

		if (iyStart < 0)
		{
			iyEnd += -iyStart;
			iyStart = 0;
		}

		if (DWORD(ixEnd) >= m_dwxCount)
		{
			int ixTemporary = DWORD(ixEnd) - m_dwxCount + 1;
			ixStart -= ixTemporary;
			ixEnd -= ixTemporary;
		}

		if (DWORD(iyEnd) >= m_dwyCount)
		{
			int iyTemporary = DWORD(iyEnd) - m_dwyCount + 1;
			iyStart -= iyTemporary;
			iyEnd -= iyTemporary;
		}

		for (int i = ixStart; i <= ixEnd; ++i)
		for (int j = iyStart; j <= iyEnd; ++j)
		{
			TSlot * pSlot;
			if (GetGridSlotPointer(DWORD(i), DWORD(j), &pSlot))
			{
				pSlotPointerList->push_back(pSlot);
			}
		}

		// Refine Scroll ???? ???? ???? ???
		if (m_isUseMode && 1 == pSlotPointerList->size())
		{
			TSlot * pMainSlot = *pSlotPointerList->begin();

			std::vector<TSlot *>::iterator itor = m_SlotVector.begin();
			for (; itor != m_SlotVector.end(); ++itor)
			{
				TSlot * pSlot = *itor;
				if (pSlot->dwCenterSlotNumber == pMainSlot->dwCenterSlotNumber)
				if (pSlotPointerList->end() == std::find(pSlotPointerList->begin(), pSlotPointerList->end(), pSlot))
				{
					pSlotPointerList->push_back(pSlot);
				}
			}
		}

		if (!pSlotPointerList->empty())
			return TRUE;
	}

	return FALSE;
}

BOOL CGridSlotWindow::GetGridSlotPointer(int ix, int iy, TSlot ** ppSlot)
{
	DWORD dwSlotIndex = ix + iy*m_dwxCount;
	if (dwSlotIndex >= m_SlotVector.size())
		return FALSE;

	*ppSlot = m_SlotVector[dwSlotIndex];

	return TRUE;
}

BOOL CGridSlotWindow::GetPickedGridSlotPosition(int ixLocal, int iyLocal, int * pix, int * piy)
{
	for (DWORD x = 0; x < m_dwxCount; ++x)
	for (DWORD y = 0; y < m_dwyCount; ++y)
	{
		TSlot * pSlot;
		if (!GetGridSlotPointer(x, y, &pSlot))
			continue;

		if (ixLocal >= pSlot->ixPosition)
		if (iyLocal >= pSlot->iyPosition)
		if (ixLocal <= pSlot->ixPosition + pSlot->ixCellSize)
		if (iyLocal <= pSlot->iyPosition + pSlot->iyCellSize)
		{
			*pix = x;
			*piy = y;
			return TRUE;
		}
	}

	return FALSE;
}

void CGridSlotWindow::ArrangeGridSlot(DWORD dwStartIndex, DWORD dwxCount, DWORD dwyCount, int ixSlotSize, int iySlotSize, int ixTemporarySize, int iyTemporarySize)
{
	Destroy();

	m_dwxCount = dwxCount;
	m_dwyCount = dwyCount;

	m_SlotVector.clear();
	m_SlotVector.resize(dwxCount*dwyCount);

	for (DWORD x = 0; x < dwxCount; ++x)
	for (DWORD y = 0; y < dwyCount; ++y)
	{
		DWORD dwIndex = dwStartIndex + x + y * dwxCount;
		int ixPosition = x * (ixSlotSize + ixTemporarySize);
		int iyPosition = y * (iySlotSize + iyTemporarySize);

		AppendSlot(dwIndex, ixPosition, iyPosition, ixSlotSize, iySlotSize);

		m_SlotVector[x+y*dwxCount] = &(*m_SlotList.rbegin());
	}

	int iWidth = dwxCount * (ixSlotSize + ixTemporarySize);
	int iHeight = dwyCount * (iySlotSize + iyTemporarySize);
	SetSize(iWidth, iHeight);
}

void CGridSlotWindow::OnRefreshSlot()
{
	DWORD x, y;

	for (x = 0; x < m_dwxCount; ++x)
	for (y = 0; y < m_dwyCount; ++y)
	{
		TSlot * pSlot;
		if (!GetGridSlotPointer(x, y, &pSlot))
			continue;

		pSlot->dwCenterSlotNumber = pSlot->dwSlotNumber;
	}

	for (x = 0; x < m_dwxCount; ++x)
	for (y = 0; y < m_dwyCount; ++y)
	{
		TSlot * pSlot;
		if (!GetGridSlotPointer(x, y, &pSlot))
			continue;

		if (pSlot->isItem)
		{
			for (DWORD xSub = 0; xSub < pSlot->byxPlacedItemSize; ++xSub)
			for (DWORD ySub = 0; ySub < pSlot->byyPlacedItemSize; ++ySub)
			{
				TSlot * pSubSlot;
				if (!GetGridSlotPointer(x+xSub, y+ySub, &pSubSlot))
					continue;

				pSubSlot->dwCenterSlotNumber = pSlot->dwSlotNumber;
				pSubSlot->dwItemIndex = pSlot->dwItemIndex;
			}
		}
		else
		{
			pSlot->dwItemIndex = 0;
		}
	}
}

BOOL CGridSlotWindow::CheckMoving(DWORD dwSlotNumber, DWORD dwItemIndex, const std::list<TSlot*> & c_rSlotList)
{
#ifdef ENABLE_FISH_EVENT
	if (SLOT_TYPE_FISH_EVENT == UI::CWindowManager::Instance().GetAttachingType())
	{
		if (dwItemIndex < FISH_EVENT_SHAPE_1 || dwItemIndex >= FISH_EVENT_SHAPE_MAX_NUM)
			return FALSE;

		if (c_rSlotList.empty())
			return FALSE;

		const DWORD dwAnchorSlot = GetFishEventAnchorSlot(c_rSlotList);
		const SFishEventShapeInfo& rkInfo = g_aFishEventShapeInfo[dwItemIndex];

		if (!IsFishEventShapeInBounds(dwAnchorSlot, rkInfo))
			return FALSE;

		for (BYTE i = 0; i < rkInfo.bOffsetCount; ++i)
		{
			TSlot* pSlot;
			const DWORD dwSlot = dwAnchorSlot + rkInfo.bOffsets[i];

			if (!GetSlotPointer(dwSlot, &pSlot))
				return FALSE;

			if (pSlot->dwItemIndex != 0 && dwItemIndex != pSlot->dwItemIndex)
				return FALSE;
		}

		return TRUE;
	}
#endif

	if (m_dwSlotStyle != SLOT_STYLE_PICK_UP)
		return TRUE;

	for (std::list<TSlot*>::const_iterator itor = c_rSlotList.begin(); itor != c_rSlotList.end(); ++itor)
	{
		TSlot * pSlot = *itor;

		if (dwSlotNumber != pSlot->dwCenterSlotNumber) // ????? ????? ??? ??
		{
			if (0 != pSlot->dwItemIndex || pSlot->dwCenterSlotNumber != pSlot->dwSlotNumber) // ???????? ???
			{
				if (dwItemIndex != pSlot->dwItemIndex) // ??? ????????? ?? ???
					return false;
			}
		}
	}

	return true;
}

void CGridSlotWindow::Destroy()
{
	CSlotWindow::Destroy();

	m_SlotVector.clear();

	__Initialize();
}

void CGridSlotWindow::__Initialize()
{
	m_dwxCount = 0;
	m_dwyCount = 0;
}

DWORD CGridSlotWindow::Type()
{
	static int s_Type = GetCRC32("CGridSlotWindow", strlen("CGridSlotWindow"));
	return s_Type;
}

BOOL CGridSlotWindow::OnIsType(DWORD dwType)
{
	if (CGridSlotWindow::Type() == dwType)
		return TRUE;

	return CSlotWindow::OnIsType(dwType);
}

CGridSlotWindow::CGridSlotWindow(PyObject * ppyObject) : CSlotWindow(ppyObject)
{
}

CGridSlotWindow::~CGridSlotWindow()
{
}
