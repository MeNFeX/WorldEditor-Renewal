#include "StdAfx.h"
#include "../eterBase/CRC32.h"
#include "../eterBase/Filename.h"
#include "PythonWindow.h"
#include "PythonSlotWindow.h"
#include "PythonWindowManager.h"
#include "../eterLib/ShaderManager.h"
//#define __RENDER_SLOT_AREA__
#ifdef ENABLE_DEBUG_OVERLAY
#include "UiPerfDiag.h"
#endif

#ifdef ENABLE_FISH_EVENT
#include "../UserInterface/GameType.h"
#endif

#if defined(__BL_SLOT_TIME_INFO__)
const Color c_Slot_Time_Info_Cooltime_Color = Color(168.0f / 255.0f, 168.0f / 255.0f, 168.0f / 255.0f, 0.5f);
const Color c_Slot_Time_Info_Instance_Color = Color(1.0f, 1.0f, 1.0f, 0.5f);
#endif

using namespace UI;

class UI::CSlotWindow::CSlotButton : public CButton
{
public:
	enum ESlotButtonType
	{
		SLOT_BUTTON_TYPE_PLUS,
		SLOT_BUTTON_TYPE_COVER,
	};

public:
	CSlotButton(ESlotButtonType dwType, DWORD dwSlotNumber, CSlotWindow* pParent) : CButton(NULL)
	{
		m_dwSlotButtonType = dwType;
		m_dwSlotNumber = dwSlotNumber;
		m_pParent = pParent;
	}
	virtual ~CSlotButton()
	{
	}

	BOOL OnMouseLeftButtonDown()
	{
		if (!IsEnable())
			return TRUE;
		if (UI::CWindowManager::Instance().IsAttaching())
			return TRUE;

		m_isPressed = TRUE;
		Down();

		return TRUE;
	}
	BOOL OnMouseLeftButtonUp()
	{
		if (!IsEnable())
			return TRUE;
		if (!IsPressed())
			return TRUE;

		if (IsIn())
			SetCurrentVisual(&m_overVisual);
		else
			SetCurrentVisual(&m_upVisual);

		m_pParent->OnPressedSlotButton(m_dwSlotButtonType, m_dwSlotNumber);

		return TRUE;
	}

	void OnMouseOverIn()
	{
		if (IsEnable())
			SetCurrentVisual(&m_overVisual);

#ifdef ENABLE_SLOT_TOOLTIP
		TSlot* pSlot;
		if (m_pParent->GetSlotPointer(m_dwSlotNumber, &pSlot))
		{
			if (pSlot->isItem)
				m_pParent->OnOverInItem(m_dwSlotNumber);
			else
				m_pParent->OnOverInSlot(m_dwSlotNumber);
		}
#else
		m_pParent->OnOverInItem(m_dwSlotNumber);
#endif
	}

	void OnMouseOverOut()
	{
		if (IsEnable())
		{
			SetUp();
			SetCurrentVisual(&m_upVisual);
		}

#ifdef ENABLE_SLOT_TOOLTIP
		TSlot* pSlot;
		if (m_pParent->GetSlotPointer(m_dwSlotNumber, &pSlot))
		{
			if (pSlot->isItem)
				m_pParent->OnOverOutItem();
			else
				m_pParent->OnOverOutSlot();
		}
#else
		m_pParent->OnOverOutItem();
#endif
	}

protected:
	ESlotButtonType m_dwSlotButtonType;
	DWORD m_dwSlotNumber;
	CSlotWindow* m_pParent;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

class UI::CSlotWindow::CCoverButton : public CSlotButton
{
public:
	CCoverButton(ESlotButtonType dwType, DWORD dwSlotNumber, CSlotWindow* pParent) : CSlotButton(dwType, dwSlotNumber, pParent)
	{
		m_bLeftButtonEnable = TRUE;
		m_bRightButtonEnable = TRUE;
	}
	virtual ~CCoverButton()
	{
	}

	void SetLeftButtonEnable(BOOL bEnable)
	{
		m_bLeftButtonEnable = bEnable;
	}
	void SetRightButtonEnable(BOOL bEnable)
	{
		m_bRightButtonEnable = bEnable;
	}

	void OnRender()
	{
	}

	void RenderButton()
	{
		CButton::OnRender();
	}

	BOOL OnMouseLeftButtonDown()
	{
		if (!IsEnable())
			return TRUE;
		if (m_bLeftButtonEnable)
		{
			CButton::OnMouseLeftButtonDown();
		}
		else
		{
			m_pParent->OnMouseLeftButtonDown();
		}
		return TRUE;
	}
	BOOL OnMouseLeftButtonUp()
	{
		if (!IsEnable())
			return TRUE;
		if (m_bLeftButtonEnable)
		{
			CButton::OnMouseLeftButtonUp();
			m_pParent->OnMouseLeftButtonDown();
		}
		else
		{
			m_pParent->OnMouseLeftButtonUp();
		}
		return TRUE;
	}

	BOOL OnMouseRightButtonDown()
	{
		if (!IsEnable())
			return TRUE;
		if (m_bRightButtonEnable)
			CButton::OnMouseLeftButtonDown();
		return TRUE;
	}
	BOOL OnMouseRightButtonUp()
	{
		if (!IsEnable())
			return TRUE;
		m_pParent->OnMouseRightButtonDown();
		if (m_bRightButtonEnable)
			CButton::OnMouseLeftButtonUp();
		return TRUE;
	}

protected:
	BOOL m_bLeftButtonEnable;
	BOOL m_bRightButtonEnable;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

class UI::CSlotWindow::CCoolTimeFinishEffect : public CAniImageBox
{
public:
	CCoolTimeFinishEffect(CSlotWindow* pParent, DWORD dwSlotIndex) : CAniImageBox(NULL)
	{
		m_pParent = pParent;
		m_dwSlotIndex = dwSlotIndex;
	}
	virtual ~CCoolTimeFinishEffect()
	{
	}

	void OnEndFrame()
	{
		((CSlotWindow*)m_pParent)->ReserveDestroyCoolTimeFinishEffect(m_dwSlotIndex);
	}

protected:
	DWORD m_dwSlotIndex;
};

///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////////////////////////

// Set & Append

#ifdef WJ_ENABLE_TRADABLE_ICON
void CSlotWindow::SetCanMouseEventSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	REMOVE_BIT(pSlot->dwState, SLOT_STATE_CANT_MOUSE_EVENT);
	//pSlot->dwState |= SLOT_STATE_CANT_MOUSE_EVENT;
}

void CSlotWindow::SetCantMouseEventSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	SET_BIT(pSlot->dwState, SLOT_STATE_CANT_MOUSE_EVENT);
	//pSlot->dwState ^= SLOT_STATE_CANT_MOUSE_EVENT;
}

void CSlotWindow::SetUsableSlotOnTopWnd(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	REMOVE_BIT(pSlot->dwState, SLOT_STATE_UNUSABLE);
	//pSlot->dwState |= SLOT_STATE_UNUSABLE;
}

void CSlotWindow::SetUnusableSlotOnTopWnd(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	SET_BIT(pSlot->dwState, SLOT_STATE_UNUSABLE);
	//pSlot->dwState ^= SLOT_STATE_UNUSABLE;
}
#endif

void CSlotWindow::SetSlotType(DWORD dwType)
{
	m_dwSlotType = dwType;
}

void CSlotWindow::SetSlotStyle(DWORD dwStyle)
{
	m_dwSlotStyle = dwStyle;
}

void CSlotWindow::AppendSlot(DWORD dwIndex, int ixPosition, int iyPosition, int ixCellSize, int iyCellSize)
{
	TSlot Slot;
	Slot.pInstance = NULL;
	Slot.pNumberLine = NULL;
	Slot.pCoverButton = NULL;
	Slot.pSlotButton = NULL;
	Slot.pSignImage = NULL;
	Slot.pCoverImage = NULL;
	Slot.pFinishCoolTimeEffect = NULL;
#ifdef ENABLE_SASH_SYSTEM
	for (int i = 0; i < 3; ++i)
	{
		Slot.pActiveSlotEffect[i] = NULL;
	}
#endif
	Slot.bFlashEffect = false;
	Slot.bQuickSellActive = FALSE;

	ClearSlot(&Slot);
	Slot.dwSlotNumber = dwIndex;
	Slot.dwCenterSlotNumber = dwIndex;
	Slot.ixPosition = ixPosition;
	Slot.iyPosition = iyPosition;
	Slot.ixCellSize = ixCellSize;
	Slot.iyCellSize = iyCellSize;
	m_SlotList.push_back(Slot);
}

void CSlotWindow::SetNewSlotFlashEffect(const DWORD dwSlotIndex, const bool bActive)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwSlotIndex, &pSlot))
		return;

	pSlot->bFlashEffect = bActive;
}

void CSlotWindow::SetCoverButton(DWORD dwIndex, const char* c_szUpImageName, const char* c_szOverImageName, const char* c_szDownImageName, const char* c_szDisableImageName, BOOL bLeftButtonEnable, BOOL bRightButtonEnable)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	CCoverButton*& rpCoverButton = pSlot->pCoverButton;

	if (!rpCoverButton)
	{
		rpCoverButton = new CCoverButton(CSlotButton::SLOT_BUTTON_TYPE_COVER, pSlot->dwSlotNumber, this);
		CWindowManager::Instance().SetParent(rpCoverButton, this);
	}

	rpCoverButton->SetLeftButtonEnable(bLeftButtonEnable);
	rpCoverButton->SetRightButtonEnable(bRightButtonEnable);
	rpCoverButton->SetUpVisual(c_szUpImageName);
	rpCoverButton->SetOverVisual(c_szOverImageName);
	rpCoverButton->SetDownVisual(c_szDownImageName);
	rpCoverButton->SetDisableVisual(c_szDisableImageName);
	rpCoverButton->Enable();
	rpCoverButton->Show();

	// NOTE : Cover ��ư�� Plus ��ư�� ���������� �ӽ� �ڵ带..
	if (pSlot->pSlotButton)
	{
		SetTop(pSlot->pSlotButton);
	}
}

void CSlotWindow::EnableCoverButton(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (!pSlot->pCoverButton)
		return;

	pSlot->pCoverButton->Enable();
}

void CSlotWindow::DisableCoverButton(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (!pSlot->pCoverButton)
		return;

	pSlot->pCoverButton->Disable();
}

void CSlotWindow::DeleteCoverButton(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	REMOVE_BIT(pSlot->dwState, SLOT_STATE_ALWAYS_RENDER_COVER);

	if (pSlot->pCoverButton)
	{
		CWindowManager::Instance().DestroyWindow(pSlot->pCoverButton);
		pSlot->pCoverButton = NULL;
	}
}

void CSlotWindow::SetAlwaysRenderCoverButton(DWORD dwIndex, bool bAlwaysRender)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (bAlwaysRender)
		SET_BIT(pSlot->dwState, SLOT_STATE_ALWAYS_RENDER_COVER);
	else
		REMOVE_BIT(pSlot->dwState, SLOT_STATE_ALWAYS_RENDER_COVER);
}

void CSlotWindow::ShowSlotBaseImage(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->bRenderBaseSlotImage = true;
}

void CSlotWindow::HideSlotBaseImage(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->bRenderBaseSlotImage = false;
}

BOOL CSlotWindow::IsDisableCoverButton(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return FALSE;

	if (!pSlot->pCoverButton)
		return FALSE;

	return pSlot->pCoverButton->IsDisable();
}

void CSlotWindow::SetSlotBaseImage(const char* c_szFileName, float fr, float fg, float fb, float fa)
{
	__CreateBaseImage(c_szFileName, fr, fg, fb, fa);
}
void CSlotWindow::SetSlotBaseImageScale(const char* c_szFileName, float fr, float fg, float fb, float fa, float sx, float sy)
{
	__CreateBaseImageScale(c_szFileName, fr, fg, fb, fa, sx, sy);
}
void CSlotWindow::AppendSlotButton(const char* c_szUpImageName, const char* c_szOverImageName, const char* c_szDownImageName)
{
	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;
		CSlotButton*& rpSlotButton = rSlot.pSlotButton;

		if (!rpSlotButton)
		{
			rpSlotButton = new CSlotButton(CSlotButton::SLOT_BUTTON_TYPE_PLUS, rSlot.dwSlotNumber, this);
			rpSlotButton->AddFlag(FLAG_FLOAT);
			CWindowManager::Instance().SetParent(rpSlotButton, this);
		}

		rpSlotButton->SetUpVisual(c_szUpImageName);
		rpSlotButton->SetOverVisual(c_szOverImageName);
		rpSlotButton->SetDownVisual(c_szDownImageName);
		rpSlotButton->SetPosition(rSlot.ixPosition + 1, rSlot.iyPosition + 19);
		rpSlotButton->Hide();
	}
}

void CSlotWindow::AppendRequirementSignImage(const char* c_szImageName)
{
	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;
		CImageBox*& rpSignImage = rSlot.pSignImage;

		if (!rpSignImage)
		{
			rpSignImage = new CImageBox(NULL);
			CWindowManager::Instance().SetParent(rpSignImage, this);
		}
		rpSignImage->LoadImage(c_szImageName);
		rpSignImage->Hide();
	}
}

int CSlotWindow::FindEmptyGrid(BYTE bSizeItem)
{
	if (!m_pGrid)
		return 0;

	return m_pGrid->FindBlank(1, bSizeItem);
}

void CSlotWindow::PutItemGrid(int iPos, BYTE bSizeItem)
{
	if (!m_pGrid)
		return;

	m_pGrid->Put(iPos, 1, bSizeItem);
}

void CSlotWindow::RemoveItemGrid(int iPos, BYTE bSizeItem)
{
	if (!m_pGrid)
		return;

	m_pGrid->Get(iPos, 1, bSizeItem);
}

void CSlotWindow::ClearItemGrid()
{
	if (!m_pGrid)
		return;

	m_pGrid->Clear();
}

void CSlotWindow::SetGridWindow(int w, int h)
{
	if (m_pGrid)
	{
		m_pGrid.release();
		m_pGrid = nullptr;
	}

	m_pGrid = std::make_unique<CGrid>(w, h);

}
BOOL CSlotWindow::HasSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return FALSE;

	return TRUE;
}

void CSlotWindow::SetSlot(DWORD dwIndex, DWORD dwVirtualNumber, BYTE byWidth, BYTE byHeight, CGraphicImage* pImage, Color& diffuseColor)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (pSlot->isItem)
		if (pSlot->dwItemIndex == dwVirtualNumber)
		{
			pSlot->dwState = 0;
			pSlot->isItem = (dwVirtualNumber > 0) ? TRUE : FALSE;
			if (pImage && pSlot->pInstance)
			{
				pSlot->pInstance->SetImagePointer(pImage);
			}
			return;
		}

	ClearSlot(pSlot);
	pSlot->dwState = 0;
	pSlot->isItem = (dwVirtualNumber > 0) ? TRUE : FALSE;
	pSlot->dwItemIndex = dwVirtualNumber;

	if (pImage)
	{
		assert(NULL == pSlot->pInstance);
		pSlot->pInstance = CGraphicImageInstance::New();
		pSlot->pInstance->SetDiffuseColor(diffuseColor.r, diffuseColor.g, diffuseColor.b, diffuseColor.a);
		pSlot->pInstance->SetImagePointer(pImage);
	}

#if defined(__BL_SLOT_TIME_INFO__)
	pSlot->d3InstanceColor = diffuseColor;
#endif

	pSlot->byxPlacedItemSize = byWidth;
	pSlot->byyPlacedItemSize = byHeight;

	if (pSlot->pCoverButton)
	{
		pSlot->pCoverButton->Show();
	}
}
void CSlotWindow::SetSlotScale(DWORD dwIndex, DWORD dwVirtualNumber, BYTE byWidth, BYTE byHeight, CGraphicImage* pImage, float sx, float sy, Color& diffuseColor)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (pSlot->isItem)
		if (pSlot->dwItemIndex == dwVirtualNumber)
		{
			pSlot->dwState = 0;
			pSlot->isItem = TRUE;
			if (pImage && pSlot->pInstance)
			{
				pSlot->pInstance->SetImagePointer(pImage);
			}
			return;
		}

	ClearSlot(pSlot);
	pSlot->dwState = 0;
	pSlot->isItem = TRUE;
	pSlot->dwItemIndex = dwVirtualNumber;

	if (pImage)
	{
		assert(NULL == pSlot->pInstance);
		pSlot->pInstance = CGraphicImageInstance::New();
		pSlot->pInstance->SetDiffuseColor(diffuseColor.r, diffuseColor.g, diffuseColor.b, diffuseColor.a);
		pSlot->pInstance->SetImagePointer(pImage);
		pSlot->pInstance->SetScale(sx, sy);
	}

	pSlot->byxPlacedItemSize = byWidth;
	pSlot->byyPlacedItemSize = byHeight;

	if (pSlot->pCoverButton)
	{
		pSlot->pCoverButton->Show();
	}
}
void CSlotWindow::SetCardSlot(DWORD dwIndex, DWORD dwVirtualNumber, BYTE byWidth, BYTE byHeight, const char* c_szFileName, Color& diffuseColor)
{
	CGraphicImage* pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(c_szFileName);
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (pSlot->isItem)
		if (pSlot->dwItemIndex == dwVirtualNumber)
		{
			pSlot->dwState = 0;
			pSlot->isItem = TRUE;
			if (pImage && pSlot->pInstance)
			{
				pSlot->pInstance->SetImagePointer(pImage);
			}
			return;
		}

	ClearSlot(pSlot);
	pSlot->dwState = 0;
	pSlot->isItem = TRUE;
	pSlot->dwItemIndex = dwVirtualNumber;

	if (pImage)
	{
		assert(NULL == pSlot->pInstance);
		pSlot->pInstance = CGraphicImageInstance::New();
		pSlot->pInstance->SetImagePointer(pImage);
		pSlot->pInstance->SetDiffuseColor(diffuseColor.r, diffuseColor.g, diffuseColor.b, diffuseColor.a);
	}

	pSlot->byxPlacedItemSize = byWidth;
	pSlot->byyPlacedItemSize = byHeight;

	if (pSlot->pCoverButton)
	{
		pSlot->pCoverButton->Show();
	}
}
void CSlotWindow::SetSlotCount(DWORD dwIndex, DWORD dwCount)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (dwCount <= 0)
	{
		if (pSlot->pNumberLine)
		{
			delete pSlot->pNumberLine;
			pSlot->pNumberLine = NULL;
		}
	}
	else
	{
		char szCount[16 + 1];
		_snprintf(szCount, sizeof(szCount), "%d", dwCount);

		if (!pSlot->pNumberLine)
		{
			CNumberLine* pNumberLine = new UI::CNumberLine(this);
			pNumberLine->SetHorizontalAlign(CNumberLine::HORIZONTAL_ALIGN_RIGHT);
			pNumberLine->Show();
			pSlot->pNumberLine = pNumberLine;
		}

		pSlot->pNumberLine->SetNumber(szCount);
	}
}

void CSlotWindow::SetSlotCountNew(DWORD dwIndex, DWORD dwGrade, DWORD dwCount)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (dwCount <= 0)
	{
		if (pSlot->pNumberLine)
		{
			delete pSlot->pNumberLine;
			pSlot->pNumberLine = NULL;
		}
	}
	else
	{
		char szCount[16 + 1];

		switch (dwGrade)
		{
		case 0:
			_snprintf(szCount, sizeof(szCount), "%d", dwCount);
			break;
		case 1:
			_snprintf(szCount, sizeof(szCount), "m%d", dwCount);
			break;
		case 2:
			_snprintf(szCount, sizeof(szCount), "g%d", dwCount);
			break;
		case 3:
			_snprintf(szCount, sizeof(szCount), "p");
			break;
		}

		if (!pSlot->pNumberLine)
		{
			CNumberLine* pNumberLine = new UI::CNumberLine(this);
			pNumberLine->SetHorizontalAlign(CNumberLine::HORIZONTAL_ALIGN_RIGHT);
			pNumberLine->Show();
			pSlot->pNumberLine = pNumberLine;
		}

		pSlot->pNumberLine->SetNumber(szCount);
	}
}

void CSlotWindow::SetSlotCoverImage(DWORD dwIndex, const char* FileName)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (!pSlot->pCoverImage)
	{
		pSlot->pCoverImage = new CImageBox(NULL);
		CWindowManager::Instance().SetParent(pSlot->pCoverImage, this);
	}

	pSlot->pCoverImage->LoadImage(FileName);
	pSlot->pCoverImage->Show();
}

void CSlotWindow::EnableSlotCoverImage(DWORD dwIndex, bool bEnable)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (!pSlot->pCoverImage)
		return;

	if (bEnable)
		pSlot->pCoverImage->Show();
	else
		pSlot->pCoverImage->Hide();
}

void CSlotWindow::SetSlotCoolTime(DWORD dwIndex, float fCoolTime, float fElapsedTime)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->fCoolTime = fCoolTime;
	pSlot->fStartCoolTime = CTimer::Instance().GetCurrentSecond() - fElapsedTime;
}

void CSlotWindow::StoreSlotCoolTime(DWORD dwKey, DWORD dwSlotIndex, float fCoolTime, float fElapsedTime)
{
	std::map<DWORD, SStoreCoolDown>::iterator it = m_CoolDownStore[dwKey].find(dwSlotIndex);
	if (it != m_CoolDownStore[dwKey].end())
	{
		it->second.fCoolTime = fCoolTime;
		it->second.fElapsedTime = CTimer::Instance().GetCurrentSecond() - fElapsedTime;
		it->second.bActive = false;
	}
	else
	{
		SStoreCoolDown m_storeCoolDown;
		m_storeCoolDown.fCoolTime = fCoolTime;
		m_storeCoolDown.fElapsedTime = CTimer::Instance().GetCurrentSecond() - fElapsedTime;
		m_storeCoolDown.bActive = false;
		m_CoolDownStore[dwKey].insert(std::map<DWORD, SStoreCoolDown>::value_type(dwSlotIndex, m_storeCoolDown));
	}
}

void CSlotWindow::RestoreSlotCoolTime(DWORD dwKey)
{
	for (std::map<DWORD, SStoreCoolDown>::iterator it = m_CoolDownStore[dwKey].begin(); it != m_CoolDownStore[dwKey].end(); it++)
	{
		TSlot* pSlot;
		if (!GetSlotPointer(it->first, &pSlot))
			return;

		pSlot->fCoolTime = it->second.fCoolTime;
		pSlot->fStartCoolTime = it->second.fElapsedTime;
		if (it->second.bActive)
			ActivateSlot(it->first);
		else
			DeactivateSlot(it->first);
	}
}

void CSlotWindow::ActivateSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->bActive = TRUE;

	if (!m_pSlotActiveEffect
		|| !m_pSlotActiveEffectSlot2 || !m_pSlotActiveEffectSlot3
		)
	{
		__CreateSlotEnableEffect();
	}
}

void CSlotWindow::DeactivateSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->bActive = FALSE;
	SetNewSlotFlashEffect(dwIndex, false);
}

void CSlotWindow::ClearSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	ClearSlot(pSlot);
}

void CSlotWindow::ClearSlot(TSlot* pSlot)
{
	pSlot->bActive = FALSE;
	pSlot->byxPlacedItemSize = 1;
	pSlot->byyPlacedItemSize = 1;

	pSlot->isItem = FALSE;
	pSlot->dwState = 0;
	pSlot->fCoolTime = 0.0f;
	pSlot->fStartCoolTime = 0.0f;
	pSlot->dwCenterSlotNumber = 0xffffffff;

	pSlot->dwItemIndex = 0;
	pSlot->bRenderBaseSlotImage = true;

#if defined(__BL_SLOT_TIME_INFO__)
	pSlot->bEnableTimeInfoText = false;
	pSlot->d3InstanceColor = Color(1.0f, 1.0f, 1.0f, 1.0f);
#endif

	if (pSlot->pInstance)
	{
		CGraphicImageInstance::Delete(pSlot->pInstance);
		pSlot->pInstance = NULL;
	}
	if (pSlot->pCoverButton)
	{
		pSlot->pCoverButton->Hide();
	}
	if (pSlot->pSlotButton)
	{
		pSlot->pSlotButton->Hide();
	}
	if (pSlot->pSignImage)
	{
		pSlot->pSignImage->Hide();
	}
	if (pSlot->pCoverImage)
	{
		pSlot->pCoverImage->Hide();
	}
	if (pSlot->pFinishCoolTimeEffect)
	{
		pSlot->pFinishCoolTimeEffect->Hide();
	}
#ifdef ENABLE_SASH_SYSTEM
	for (int i = 0; i < 3; ++i)
	{
		if (pSlot->pActiveSlotEffect[i])
			pSlot->pActiveSlotEffect[i]->Hide();
	}
#endif
	pSlot->bFlashEffect = false;

}

void CSlotWindow::ClearAllSlot()
{
	Destroy();
}

void CSlotWindow::RefreshSlot()
{
	OnRefreshSlot();

	// NOTE : Refresh ��E�ҡ� ToolTip ��� �ơ���? C?��?��? - [levites]
	if (IsRendering())
	{
		TSlot* pSlot;
		if (GetPickedSlotPointer(&pSlot))
		{
			if (pSlot->isItem)
			{
				OnOverOutItem();
				OnOverInItem(pSlot->dwSlotNumber);
			}
#ifdef ENABLE_SLOT_TOOLTIP
			else
			{
				OnOverOutSlot();
				OnOverInSlot(pSlot->dwSlotNumber);
			}
#endif
		}
	}
}

void CSlotWindow::OnRefreshSlot()
{
}

DWORD CSlotWindow::GetSlotCount()
{
	return m_SlotList.size();
}

void CSlotWindow::LockSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	SET_BIT(pSlot->dwState, SLOT_STATE_LOCK);
}
void CSlotWindow::UnlockSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	REMOVE_BIT(pSlot->dwState, SLOT_STATE_LOCK);
}
void CSlotWindow::SetCantUseSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->dwState |= SLOT_STATE_CANT_USE;
}
void CSlotWindow::SetUseSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->dwState ^= SLOT_STATE_CANT_USE;
}
void CSlotWindow::EnableSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	REMOVE_BIT(pSlot->dwState, SLOT_STATE_DISABLE);
	//pSlot->dwState |= SLOT_STATE_DISABLE;
}
void CSlotWindow::DisableSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;
	SET_BIT(pSlot->dwState, SLOT_STATE_DISABLE);
	//pSlot->dwState ^= SLOT_STATE_DISABLE;
}

// Select

void CSlotWindow::SelectSlot(DWORD dwSelectingIndex)
{
	std::list<DWORD>::iterator itor = m_dwSelectedSlotIndexList.begin();
	for (; itor != m_dwSelectedSlotIndexList.end();)
	{
		if (dwSelectingIndex == *itor)
		{
			itor = m_dwSelectedSlotIndexList.erase(itor);
			return;
		}
		else
		{
			++itor;
		}
	}

	TSlot* pSlot;
	if (GetSlotPointer(dwSelectingIndex, &pSlot))
	{
		if (!pSlot->isItem)
			return;

		m_dwSelectedSlotIndexList.push_back(dwSelectingIndex);
	}
}

BOOL CSlotWindow::isSelectedSlot(DWORD dwIndex)
{
	std::list<DWORD>::iterator itor = m_dwSelectedSlotIndexList.begin();
	for (; itor != m_dwSelectedSlotIndexList.end(); ++itor)
	{
		if (dwIndex == *itor)
			return TRUE;
	}

	return FALSE;
}

void CSlotWindow::ClearSelected()
{
	m_dwSelectedSlotIndexList.clear();
}

DWORD CSlotWindow::GetSelectedSlotCount()
{
	return m_dwSelectedSlotIndexList.size();
}

DWORD CSlotWindow::GetSelectedSlotNumber(DWORD dwIndex)
{
	if (dwIndex >= m_dwSelectedSlotIndexList.size())
		return DWORD(-1);

	DWORD dwCount = 0;
	std::list<DWORD>::iterator itor = m_dwSelectedSlotIndexList.begin();
	for (; itor != m_dwSelectedSlotIndexList.end(); ++itor)
	{
		if (dwIndex == dwCount)
			break;

		++dwCount;
	}

	return *itor;
}

void CSlotWindow::ShowSlotButton(DWORD dwSlotNumber)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwSlotNumber, &pSlot))
		return;

	if (pSlot->pSlotButton)
	{
		pSlot->pSlotButton->Show();
	}
}

void CSlotWindow::HideAllSlotButton()
{
	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;

		if (rSlot.pSlotButton)
		{
			rSlot.pSlotButton->Hide();
		}
	}
}

void CSlotWindow::ShowRequirementSign(DWORD dwSlotNumber)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwSlotNumber, &pSlot))
		return;

	if (!pSlot->pSignImage)
		return;

	pSlot->pSignImage->Show();
}

void CSlotWindow::HideRequirementSign(DWORD dwSlotNumber)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwSlotNumber, &pSlot))
		return;

	if (!pSlot->pSignImage)
		return;

	pSlot->pSignImage->Hide();
}

// Event

BOOL CSlotWindow::OnMouseLeftButtonDown()
{
	TSlot* pSlot;
	if (!GetPickedSlotPointer(&pSlot))
	{
		UI::CWindowManager::Instance().DeattachIcon();
		return TRUE;
	}

#ifdef WJ_ENABLE_TRADABLE_ICON
	if (!(pSlot->dwState & SLOT_STATE_CANT_MOUSE_EVENT))
		if (pSlot->isItem && !(pSlot->dwState & SLOT_STATE_LOCK))
			OnSelectItemSlot(pSlot->dwSlotNumber);
		else
			OnSelectEmptySlot(pSlot->dwSlotNumber);
#else
	if (pSlot->isItem && !(pSlot->dwState & SLOT_STATE_LOCK))
		OnSelectItemSlot(pSlot->dwSlotNumber);
	else
		OnSelectEmptySlot(pSlot->dwSlotNumber);
#endif

	return TRUE;
}

void CSlotWindow::SetSlotID(DWORD dwIndex, DWORD dwID)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	if (dwID <= 0)
	{
		return;
	}
	else
	{

		pSlot->dwItemID = dwID;
	}
}
BOOL CSlotWindow::OnMouseLeftButtonUp()
{
	if (UI::CWindowManager::Instance().IsAttaching())
		if (UI::CWindowManager::Instance().IsDragging())
			if (IsIn())
			{
				UI::CWindow* pWin = UI::CWindowManager::Instance().GetPointWindow();

				if (pWin)
					if (pWin->IsType(UI::CSlotWindow::Type()))
					{
						UI::CSlotWindow* pSlotWin = (UI::CSlotWindow*)pWin;

						TSlot* pSlot;
						if (!pSlotWin->GetPickedSlotPointer(&pSlot))
						{
							UI::CWindowManager::Instance().DeattachIcon();
							return TRUE;
						}

#ifdef ENABLE_FISH_EVENT
						if (SLOT_TYPE_FISH_EVENT == UI::CWindowManager::Instance().GetAttachingType())
						{
							pSlotWin->OnSelectEmptySlot(pSlot->dwSlotNumber);
							return TRUE;
						}
#endif

#ifdef WJ_ENABLE_TRADABLE_ICON
						if (!(pSlot->dwState & SLOT_STATE_CANT_MOUSE_EVENT))
							if (pSlot->isItem)
								pSlotWin->OnSelectItemSlot(pSlot->dwSlotNumber);
							else
								pSlotWin->OnSelectEmptySlot(pSlot->dwSlotNumber);
#else
						if (pSlot->isItem)
							pSlotWin->OnSelectItemSlot(pSlot->dwSlotNumber);
						else
							pSlotWin->OnSelectEmptySlot(pSlot->dwSlotNumber);
#endif

						return TRUE;
					}

				return FALSE;
			}

	return FALSE;
}

BOOL CSlotWindow::OnMouseRightButtonDown()
{
	TSlot* pSlot;
	if (!GetPickedSlotPointer(&pSlot))
		return TRUE;

#ifdef WJ_ENABLE_TRADABLE_ICON
	if (!(pSlot->dwState & SLOT_STATE_CANT_MOUSE_EVENT))
		if (pSlot->isItem)
			OnUnselectItemSlot(pSlot->dwSlotNumber);
		else
			OnUnselectEmptySlot(pSlot->dwSlotNumber);
#else
	if (pSlot->isItem)
		OnUnselectItemSlot(pSlot->dwSlotNumber);
	else
		OnUnselectEmptySlot(pSlot->dwSlotNumber);
#endif

	return TRUE;
}

BOOL CSlotWindow::OnMouseLeftButtonDoubleClick()
{
	TSlot* pSlot;
#ifdef WJ_ENABLE_TRADABLE_ICON
	if (GetPickedSlotPointer(&pSlot))
		if (!(pSlot->dwState & SLOT_STATE_CANT_MOUSE_EVENT))
			OnUseSlot();
#else
	if (GetPickedSlotPointer(&pSlot))
		OnUseSlot();
#endif

	return TRUE;
}
void CSlotWindow::OnMouseOverOut()
{
	OnOverOutItem();
#ifdef ENABLE_SLOT_TOOLTIP
	OnOverOutSlot();
#endif
}

void CSlotWindow::OnMouseOver()
{
	// FIXME : ?�ϥ��??��| ��?������e C?��A ���A��?�� SetTop?? ��C?i?o���碬e Capture�Ƣ� C��?iA�� ?o���Ƣ�?. ������I?C ??Ao AU��?.
	//         A�� ��? ��??��???I C?��a???�� ?��???�� C? ��i - [levites]
//	if (UI::CWindowManager::Instance().IsCapture())
//	if (!UI::CWindowManager::Instance().IsAttaching())
//		return;

	TSlot* pSlot;
	CWindow* pPointWindow = UI::CWindowManager::Instance().GetPointWindow();
	if (this == pPointWindow)
	{
		if (GetPickedSlotPointer(&pSlot))
		{
			if (OnOverInItem(pSlot->dwSlotNumber))
				return;
			else
				OnOverOutItem();

#ifdef ENABLE_SLOT_TOOLTIP
			if (OnOverInSlot(pSlot->dwSlotNumber))
				return;
			else
				OnOverOutSlot();
#endif

			return;
		}
	}

	OnOverOutItem();
#ifdef ENABLE_SLOT_TOOLTIP
	OnOverOutSlot();
#endif
}

void CSlotWindow::OnSelectEmptySlot(int iSlotNumber)
{
	PyCallClassMemberFunc(m_poHandler, "OnSelectEmptySlot", Py_BuildValue("(i)", iSlotNumber));
}
void CSlotWindow::OnSelectItemSlot(int iSlotNumber)
{
	//	OnOverOutItem();
	PyCallClassMemberFunc(m_poHandler, "OnSelectItemSlot", Py_BuildValue("(i)", iSlotNumber));

	if (UI::CWindowManager::Instance().IsAttaching())
		OnOverOutItem();
}
void CSlotWindow::OnUnselectEmptySlot(int iSlotNumber)
{
	PyCallClassMemberFunc(m_poHandler, "OnUnselectEmptySlot", Py_BuildValue("(i)", iSlotNumber));
}
void CSlotWindow::OnUnselectItemSlot(int iSlotNumber)
{
	PyCallClassMemberFunc(m_poHandler, "OnUnselectItemSlot", Py_BuildValue("(i)", iSlotNumber));
}
void CSlotWindow::OnUseSlot()
{
	TSlot* pSlot;
	if (GetPickedSlotPointer(&pSlot))
		if (pSlot->isItem)
		{
			PyCallClassMemberFunc(m_poHandler, "OnUseSlot", Py_BuildValue("(i)", pSlot->dwSlotNumber));
		}
}

DWORD CSlotWindow::GetItemIndex(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return 0;

	return pSlot->dwItemIndex;
}

#ifdef ENABLE_SLOT_TOOLTIP
BOOL CSlotWindow::OnOverInSlot(DWORD dwSlotNumber)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwSlotNumber, &pSlot))
		return FALSE;

	if (pSlot->isItem)
		return FALSE;

	if (pSlot->dwSlotNumber == m_dwOverInSlotNumber)
		return TRUE;

	m_dwOverInSlotNumber = dwSlotNumber;
	PyCallClassMemberFunc(m_poHandler, "OnOverIn", Py_BuildValue("(i)", dwSlotNumber));
	return TRUE;
}

void CSlotWindow::OnOverOutSlot()
{
	if (SLOT_NUMBER_NONE == m_dwOverInSlotNumber)
		return;

	m_dwOverInSlotNumber = SLOT_NUMBER_NONE;
	PyCallClassMemberFunc(m_poHandler, "OnOverOut", Py_BuildValue("()"));
}
#endif

BOOL CSlotWindow::OnOverInItem(DWORD dwSlotNumber)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwSlotNumber, &pSlot))
		return FALSE;

	if (!pSlot->isItem)
		return FALSE;

	if (pSlot->dwSlotNumber == m_dwToolTipSlotNumber)
		return TRUE;

	m_dwToolTipSlotNumber = dwSlotNumber;
	PyCallClassMemberFunc(m_poHandler, "OnOverInItem", Py_BuildValue("(iii)", dwSlotNumber, pSlot->dwItemIndex, pSlot->dwItemID));

	return TRUE;
}

void CSlotWindow::OnOverOutItem()
{
	if (SLOT_NUMBER_NONE == m_dwToolTipSlotNumber)
		return;

	m_dwToolTipSlotNumber = SLOT_NUMBER_NONE;
	PyCallClassMemberFunc(m_poHandler, "OnOverOutItem", Py_BuildValue("()"));
}

void CSlotWindow::OnPressedSlotButton(DWORD dwType, DWORD dwSlotNumber, BOOL isLeft)
{
	if (CSlotButton::SLOT_BUTTON_TYPE_PLUS == dwType)
	{
		PyCallClassMemberFunc(m_poHandler, "OnPressedSlotButton", Py_BuildValue("(i)", dwSlotNumber));
	}
	else if (CSlotButton::SLOT_BUTTON_TYPE_COVER == dwType)
	{
		if (isLeft)
		{
			OnMouseLeftButtonDown();
		}
	}
}

void CSlotWindow::SetUnusableSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	SET_BIT(pSlot->dwState, SLOT_STATE_REDSLOT);
}

void CSlotWindow::OnUpdate()
{
#ifdef USE_CLIP_MASK
	if (IsShow() && m_bEnableMask && m_pMaskWindow)
		m_rMaskRect = m_pMaskWindow->GetRect();
#endif

	for (std::deque<DWORD>::iterator itor = m_ReserveDestroyEffectDeque.begin(); itor != m_ReserveDestroyEffectDeque.end(); ++itor)
	{
		DWORD dwSlotIndex = *itor;
		TSlot* pSlot;
		if (!GetSlotPointer(dwSlotIndex, &pSlot))
			continue;

		__DestroyFinishCoolTimeEffect(pSlot);
#ifdef ENABLE_SASH_SYSTEM
		for (int i = 0; i < 3; ++i)
		{
			if (pSlot->pActiveSlotEffect[i])
			{
				delete pSlot->pActiveSlotEffect[i];
				pSlot->pActiveSlotEffect[i] = NULL;
			}
		}
#endif
	}
	m_ReserveDestroyEffectDeque.clear();

	if (m_pSlotActiveEffect)
		m_pSlotActiveEffect->Update();
	if (m_pSlotActiveEffectSlot2)
		m_pSlotActiveEffectSlot2->Update();
	if (m_pSlotActiveEffectSlot3)
		m_pSlotActiveEffectSlot3->Update();
}

void CSlotWindow::OnRender()
{
#ifdef ENABLE_DEBUG_OVERLAY
	if (UiPerfDiag::IsEnabled())
		UiPerfDiag::NoteLeaf(UiPerfDiag::LEAF_SLOT, GetName() && GetName()[0] ? GetName() : "SlotWindow");
#endif
#ifdef USE_CLIP_MASK
	// Refresh every frame — count NumberLine digits ignore stale mask rects.
	if (IsShow() && m_bEnableMask && m_pMaskWindow)
		m_rMaskRect = m_pMaskWindow->GetRect();
#endif
	RenderSlotBaseImage();

	switch (m_dwSlotStyle)
	{
	case SLOT_STYLE_PICK_UP:
		OnRenderPickingSlot();
		break;
	case SLOT_STYLE_SELECT:
		OnRenderSelectedSlot();
		break;
	}

	std::for_each(m_pChildList.begin(), m_pChildList.end(), std::mem_fn(&CWindow::OnRender));

	TSlotListIterator itor;

	//
	// ��� ���� ���� �׸���
	//////////////////////////////////////////////////////////////////////////
#ifdef __RENDER_SLOT_AREA__
	CPythonGraphic::Instance().SetDiffuseColor(0.5f, 0.5f, 0.5f);
	for (itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;
		CPythonGraphic::Instance().RenderBox2d(m_rect.left + rSlot.ixPosition,
			m_rect.top + rSlot.iyPosition,
			m_rect.left + rSlot.ixPosition + rSlot.ixCellSize,
			m_rect.top + rSlot.iyPosition + rSlot.iyCellSize);
	}
	CPythonGraphic::Instance().SetDiffuseColor(1.0f, 0.0f, 0.0f, 1.0f);
	CPythonGraphic::Instance().RenderBox2d(m_rect.left, m_rect.top, m_rect.right, m_rect.bottom);
#endif
	//////////////////////////////////////////////////////////////////////////

	const float fTime = CTimer::Instance().GetCurrentSecond();
	const float __fAlpha = 0.5f + 0.5f * sinf(fTime * 4.0f);

	for (itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;

		if (rSlot.pSlotButton)
		{
			rSlot.pSlotButton->SetPosition(rSlot.ixPosition + 1, rSlot.iyPosition + 19);
		}
		if (rSlot.pSignImage)
		{
			rSlot.pSignImage->SetPosition(rSlot.ixPosition - 7, rSlot.iyPosition + 10);
		}

		if (rSlot.pInstance)
		{
			rSlot.pInstance->SetPosition(m_rect.left + rSlot.ixPosition, m_rect.top + rSlot.iyPosition);
#if defined(__BL_SLOT_TIME_INFO__)
			if (rSlot.bEnableTimeInfoText && rSlot.fCoolTime != 0.0f)
				rSlot.pInstance->SetDiffuseColor(c_Slot_Time_Info_Instance_Color.r, c_Slot_Time_Info_Instance_Color.g, c_Slot_Time_Info_Instance_Color.b, c_Slot_Time_Info_Instance_Color.a);
			else
				rSlot.pInstance->SetDiffuseColor(rSlot.d3InstanceColor.r, rSlot.d3InstanceColor.g, rSlot.d3InstanceColor.b, rSlot.d3InstanceColor.a);
#endif
			rSlot.pInstance->GetDiffuseColor().a = rSlot.bFlashEffect ? __fAlpha : 1.0f;
#ifdef USE_CLIP_MASK
			rSlot.pInstance->Render(m_bEnableMask ? &m_rMaskRect : NULL);
#else
			rSlot.pInstance->Render();
#endif
		}

		if (!rSlot.isItem)
		{
			if (IS_SET(rSlot.dwState, SLOT_STATE_ALWAYS_RENDER_COVER))
			{
				rSlot.pCoverButton->Show();
				rSlot.pCoverButton->SetPosition(rSlot.ixPosition, rSlot.iyPosition);
				rSlot.pCoverButton->RenderButton();
			}

			continue;
		}

#ifdef WJ_ENABLE_TRADABLE_ICON
		if (IS_SET(rSlot.dwState, SLOT_STATE_CANT_MOUSE_EVENT))
		{
			CPythonGraphic::Instance().SetDiffuseColor(1.0f, 0.0f, 0.0f, 0.3f);
			CPythonGraphic::Instance().RenderBar2d(m_rect.left + rSlot.ixPosition,
				m_rect.top + rSlot.iyPosition,
				m_rect.left + rSlot.ixPosition + rSlot.byxPlacedItemSize * ITEM_WIDTH,
				m_rect.top + rSlot.iyPosition + rSlot.byyPlacedItemSize * ITEM_HEIGHT);
		}

		if (IS_SET(rSlot.dwState, SLOT_STATE_UNUSABLE))
		{
			CPythonGraphic::Instance().SetDiffuseColor(1.0f, 1.0f, 1.0f, 0.3f);
			CPythonGraphic::Instance().RenderBar2d(m_rect.left + rSlot.ixPosition,
				m_rect.top + rSlot.iyPosition,
				m_rect.left + rSlot.ixPosition + rSlot.byxPlacedItemSize * ITEM_WIDTH,
				m_rect.top + rSlot.iyPosition + rSlot.byyPlacedItemSize * ITEM_HEIGHT);
		}
#endif
		if (IS_SET(rSlot.dwState, SLOT_STATE_REDSLOT))
		{
			CPythonGraphic::Instance().SetDiffuseColor(1.0f, 0.0f, 0.0f, 0.3f);
			CPythonGraphic::Instance().RenderBar2d(m_rect.left + rSlot.ixPosition,
				m_rect.top + rSlot.iyPosition,
				m_rect.left + rSlot.ixPosition + rSlot.byxPlacedItemSize * ITEM_WIDTH,
				m_rect.top + rSlot.iyPosition + rSlot.byyPlacedItemSize * ITEM_HEIGHT);
		}

		if (rSlot.fCoolTime != 0.0f)
		{
			float fcurTime = CTimer::Instance().GetCurrentSecond();
			float fPercentage = (fcurTime - rSlot.fStartCoolTime) / rSlot.fCoolTime;
			
			CPythonGraphic::Instance().RenderCoolTimeBox(m_rect.left + rSlot.ixPosition + 16.0f, m_rect.top + rSlot.iyPosition + 16.0f, 16.0f, fPercentage);

			if (fcurTime - rSlot.fStartCoolTime >= rSlot.fCoolTime)
			{
				// ��Ÿ���� ������ 1�� �̳����..
				if ((fcurTime - rSlot.fStartCoolTime) - rSlot.fCoolTime < 1.0f)
					__CreateFinishCoolTimeEffect(&rSlot);

				rSlot.fCoolTime = 0.0f;
				rSlot.fStartCoolTime = 0.0f;
			}
#if defined(__BL_SLOT_TIME_INFO__)
			else if (rSlot.bEnableTimeInfoText && pTimeInfoTextInstance)
			{
				const float fRemainSec = rSlot.fCoolTime - (fcurTime - rSlot.fStartCoolTime);
				float fxCenter = m_rect.left + rSlot.ixPosition + 16.0f;
				float fyCenter = m_rect.top + rSlot.iyPosition + 16.0f;

				char szBuffer[8];
				if (fRemainSec > 1.0f)
					snprintf(szBuffer, sizeof(szBuffer), "%d", static_cast<int>(fRemainSec));
				else
					snprintf(szBuffer, sizeof(szBuffer), "%.1f", fRemainSec);

				pTimeInfoTextInstance->SetPosition(fxCenter + 1.0f, fyCenter - 1.0f);
				pTimeInfoTextInstance->SetValue(szBuffer);
				pTimeInfoTextInstance->Update();
				pTimeInfoTextInstance->Render();
			}
#endif
		}

		if (rSlot.pCoverButton)
		{
			rSlot.pCoverButton->SetPosition(rSlot.ixPosition, rSlot.iyPosition);
			rSlot.pCoverButton->RenderButton();
		}

		if (rSlot.pNumberLine)
		{
			int ix = rSlot.byxPlacedItemSize * ITEM_WIDTH + rSlot.ixPosition - 4;
			int iy = rSlot.iyPosition + rSlot.byyPlacedItemSize * ITEM_HEIGHT - 12 + 2;

			rSlot.pNumberLine->SetPosition(ix, iy);
			rSlot.pNumberLine->Update();

#ifdef ENABLE_UI_SCALE
			float uiScale = CWindowManager::Instance().GetUIScale();
			const bool bScaledNums = (uiScale < 0.995f || uiScale > 1.005f);
			if (bScaledNums && SHADERMANAGER.IsInitialized())
			{
				SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
				SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);
				SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_NONE);
			}
#endif
			for (const auto& NumberImage : rSlot.pNumberLine->GetImageVector())
			{
				if (NumberImage)
				{
					NumberImage->GetDiffuseColor().a = rSlot.bFlashEffect ? __fAlpha : 1.0f;
#ifdef USE_CLIP_MASK
					NumberImage->Render(m_bEnableMask ? &m_rMaskRect : NULL);
#else
					NumberImage->Render();
#endif
				}
			}
#ifdef ENABLE_UI_SCALE
			if (bScaledNums && SHADERMANAGER.IsInitialized())
			{
				SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_POINT);
				SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_POINT);
			}
#endif
		}

		if (rSlot.pCoverImage)
		{
			rSlot.pCoverImage->SetPosition(m_rect.left + rSlot.ixPosition, m_rect.top + rSlot.iyPosition);
			rSlot.pCoverImage->Render();
		}

		if (rSlot.pFinishCoolTimeEffect)
		{
			rSlot.pFinishCoolTimeEffect->SetPosition(rSlot.ixPosition, rSlot.iyPosition);
			rSlot.pFinishCoolTimeEffect->Update();
			rSlot.pFinishCoolTimeEffect->Render();
		}
		if (rSlot.bActive)
		{
			if (m_pSlotActiveEffect && rSlot.byyPlacedItemSize == 1)
			{
				int ix = m_rect.left + rSlot.ixPosition;
				int iy = m_rect.top + rSlot.iyPosition;
				m_pSlotActiveEffect->SetPosition(ix, iy);
				m_pSlotActiveEffect->Render();
			}
			else if (m_pSlotActiveEffectSlot2 && rSlot.byyPlacedItemSize == 2)
			{
				int ix = m_rect.left + rSlot.ixPosition;
				int iy = m_rect.top + rSlot.iyPosition;
				m_pSlotActiveEffectSlot2->SetPosition(ix, iy);
				m_pSlotActiveEffectSlot2->Render();
			}
			else if (m_pSlotActiveEffectSlot3 && rSlot.byyPlacedItemSize == 3)
			{
				int ix = m_rect.left + rSlot.ixPosition;
				int iy = m_rect.top + rSlot.iyPosition;
				m_pSlotActiveEffectSlot3->SetPosition(ix, iy);
				m_pSlotActiveEffectSlot3->Render();
			}
		}
		else
		{
			bool bUsedEffect = false;

#ifdef ENABLE_SASH_SYSTEM
			{
				int iX = m_rect.left + rSlot.ixPosition, iY = m_rect.top + rSlot.iyPosition, iItemYSize = rSlot.byyPlacedItemSize;
				for (int i = 0; i < 3; ++i)
				{
					if ((rSlot.pActiveSlotEffect[i]) && (iItemYSize == i + 1) && rSlot.pActiveSlotEffect[i]->IsShow())
					{
						rSlot.pActiveSlotEffect[i]->SetPosition(iX, iY);
						rSlot.pActiveSlotEffect[i]->Update();
						rSlot.pActiveSlotEffect[i]->Render();

						bUsedEffect = true;
					}
				}
			}
#endif
		}

		// QuickSell Effect
		if (rSlot.bQuickSellActive)
		{
			int ix = m_rect.left + rSlot.ixPosition;
			int iy = m_rect.top + rSlot.iyPosition;
			
			if (m_pQuickSellSlotEffect && rSlot.byyPlacedItemSize == 1)
			{
				m_pQuickSellSlotEffect->SetPosition(ix, iy);
				m_pQuickSellSlotEffect->Update();
				m_pQuickSellSlotEffect->Render();
			}
			else if (m_pQuickSellSlotEffectSlot2 && rSlot.byyPlacedItemSize == 2)
			{
				m_pQuickSellSlotEffectSlot2->SetPosition(ix, iy);
				m_pQuickSellSlotEffectSlot2->Update();
				m_pQuickSellSlotEffectSlot2->Render();
			}
			else if (m_pQuickSellSlotEffectSlot3 && rSlot.byyPlacedItemSize == 3)
			{
				m_pQuickSellSlotEffectSlot3->SetPosition(ix, iy);
				m_pQuickSellSlotEffectSlot3->Update();
				m_pQuickSellSlotEffectSlot3->Render();
			}
		}

		if (IS_SET(rSlot.dwState, SLOT_STATE_DISABLE))
		{
			CPythonGraphic::Instance().SetDiffuseColor(1.0f, 0.0f, 0.0f, 0.3f);
		}

	}

	RenderLockedSlot();
}

void CSlotWindow::RenderSlotBaseImage()
{
	if (!m_pBaseImageInstance)
		return;

	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;

		if (!rSlot.bRenderBaseSlotImage)
			continue;

		m_pBaseImageInstance->SetPosition(m_rect.left + rSlot.ixPosition, m_rect.top + rSlot.iyPosition);
#ifdef USE_CLIP_MASK
		m_pBaseImageInstance->Render(m_bEnableMask ? &m_rMaskRect : NULL);
#else
		m_pBaseImageInstance->Render();
#endif
	}
}

void CSlotWindow::OnRenderPickingSlot()
{
	if (!UI::CWindowManager::Instance().IsAttaching())
		return;

	TSlot* pSlot;
	if (!GetSelectedSlotPointer(&pSlot))
		return;

	CPythonGraphic::Instance().SetDiffuseColor(1.0f, 1.0f, 1.0f, 0.5f);
	CPythonGraphic::Instance().RenderBar2d(m_rect.left + pSlot->ixPosition,
		m_rect.top + pSlot->iyPosition,
		m_rect.left + pSlot->ixPosition + pSlot->ixCellSize,
		m_rect.top + pSlot->iyPosition + pSlot->iyCellSize);
}

void CSlotWindow::OnRenderSelectedSlot()
{
	std::list<DWORD>::iterator itor = m_dwSelectedSlotIndexList.begin();
	for (; itor != m_dwSelectedSlotIndexList.end(); ++itor)
	{
		TSlot* pSlot;
		if (!GetSlotPointer(*itor, &pSlot))
			continue;

		CPythonGraphic::Instance().SetDiffuseColor(1.0f, 1.0f, 1.0f, 0.5f);
		CPythonGraphic::Instance().RenderBar2d(m_rect.left + pSlot->ixPosition,
			m_rect.top + pSlot->iyPosition,
			m_rect.left + pSlot->ixPosition + pSlot->ixCellSize,
			m_rect.top + pSlot->iyPosition + pSlot->iyCellSize);
	}
}

void CSlotWindow::RenderLockedSlot()
{
	CPythonGraphic::Instance().SetDiffuseColor(0.0f, 0.0f, 0.0f, 0.5f);
	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;

		if (!rSlot.isItem)
			continue;

		if (rSlot.dwState & SLOT_STATE_LOCK)
		{
			CPythonGraphic::Instance().RenderBar2d(m_rect.left + rSlot.ixPosition,
				m_rect.top + rSlot.iyPosition,
				m_rect.left + rSlot.ixPosition + rSlot.ixCellSize,
				m_rect.top + rSlot.iyPosition + rSlot.iyCellSize);
		}
	}
}

// Check Slot

BOOL CSlotWindow::GetSlotPointer(DWORD dwIndex, TSlot** ppSlot)
{
	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;

		if (dwIndex == rSlot.dwSlotNumber)
		{
			*ppSlot = &rSlot;
			return TRUE;
		}
	}

	return FALSE;
}

BOOL CSlotWindow::GetSelectedSlotPointer(TSlot** ppSlot)
{
	long lx, ly;
	GetMouseLocalPosition(lx, ly);

	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;

		if (lx >= rSlot.ixPosition)
			if (ly >= rSlot.iyPosition)
				if (lx <= rSlot.ixPosition + rSlot.ixCellSize)
					if (ly <= rSlot.iyPosition + rSlot.iyCellSize)
					{
						*ppSlot = &rSlot;
						return TRUE;
					}
	}

	return FALSE;
}

BOOL CSlotWindow::GetPickedSlotPointer(TSlot** ppSlot)
{
	long lx, ly;
	CWindowManager::Instance().GetMousePosition(lx, ly);

	int ixLocal = lx - m_rect.left;
	int iyLocal = ly - m_rect.top;

	// NOTE : ���� ���� ��� �Ѱ��� ���� �̶�� ���� �̿��� ���� ���������� ������ �Ʒ���
	//        ���ʷ� �˻��� �����ν� ���� �ִ� Slot�� �ڵ� ���� �ȴٴ� Ư���� �̿��Ѵ�. - [levites]
	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;

		int ixCellSize = rSlot.ixCellSize;
		int iyCellSize = rSlot.iyCellSize;

		// NOTE : Item�� Hide �Ǿ����� ��츦 ����..
		if (rSlot.isItem)
		{
			ixCellSize = max(rSlot.ixCellSize, int(rSlot.byxPlacedItemSize * ITEM_WIDTH));
			iyCellSize = max(rSlot.iyCellSize, int(rSlot.byyPlacedItemSize * ITEM_HEIGHT));
		}

		if (ixLocal >= rSlot.ixPosition)
			if (iyLocal >= rSlot.iyPosition)
				if (ixLocal <= rSlot.ixPosition + ixCellSize)
					if (iyLocal <= rSlot.iyPosition + iyCellSize)
					{
						*ppSlot = &rSlot;
						return TRUE;
					}
	}

	return FALSE;
}

void CSlotWindow::SetUseMode(BOOL bFlag)
{
	m_isUseMode = bFlag;
}

void CSlotWindow::SetUsableItem(BOOL bFlag)
{
	m_isUsableItem = bFlag;
}

void CSlotWindow::ReserveDestroyCoolTimeFinishEffect(DWORD dwSlotIndex)
{
	m_ReserveDestroyEffectDeque.push_back(dwSlotIndex);
}
#ifdef ENABLE_SASH_SYSTEM
void CSlotWindow::ActivateEffect(DWORD dwSlotIndex, float r, float g, float b, float a)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwSlotIndex, &pSlot))
		return;

	// If effects already exist, just re-show them (don't delete/recreate).
	// This prevents RefreshQuickSlot from resetting the animation every 500ms.
	if (pSlot->pActiveSlotEffect[0])
	{
		for (int i = 0; i < 3; ++i)
			if (pSlot->pActiveSlotEffect[i])
				pSlot->pActiveSlotEffect[i]->Show();
		return;
	}

	for (int i = 0; i < 3; ++i)
	{
		CAniImageBox* pEff = new CAniImageBox(NULL);
		for (int j = 0; j <= 12; ++j)
		{
			char cBuf[72];
			sprintf_s(cBuf, "d:/ymir work/ui/public/slotactiveeffect/slot%d/%02d.sub", (i + 1), j);
			pEff->AppendImage(cBuf, r, g, b, a);
		}

		pEff->ForceLoadImages();
		pEff->SetRenderingMode(CGraphicExpandedImageInstance::RENDERING_MODE_SCREEN);
		pEff->Show();
		pSlot->pActiveSlotEffect[i] = pEff;
	}
}

void CSlotWindow::DeactivateEffect(DWORD dwSlotIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwSlotIndex, &pSlot))
		return;

	for (int i = 0; i < 3; ++i)
	{
		if (pSlot->pActiveSlotEffect[i])
		{
			delete pSlot->pActiveSlotEffect[i];
			pSlot->pActiveSlotEffect[i] = NULL;
		}
	}
}
#endif
DWORD CSlotWindow::Type()
{
	static int s_Type = GetCRC32("CSlotWindow", strlen("CSlotWindow"));
	return s_Type;
}

BOOL CSlotWindow::OnIsType(DWORD dwType)
{
	if (CSlotWindow::Type() == dwType)
		return TRUE;

	return CWindow::OnIsType(dwType);
}

void CSlotWindow::GetSlotIndexList(std::vector<DWORD>& indexList)
{
	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
		indexList.emplace_back(itor->dwSlotNumber);
}

#ifdef ENABLE_COLOR_SLOT_ITEM
BOOL CSlotWindow::GetSlotLocalPosition(DWORD dwIndex, int * pix, int * piy)
{
	TSlot * pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return FALSE;

	if (pix)
		*pix = pSlot->ixPosition;
	if (piy)
		*piy = pSlot->iyPosition;

	return TRUE;
}
#endif

void CSlotWindow::__CreateToggleSlotImage()
{
	__DestroyToggleSlotImage();

	m_pToggleSlotImage = new CImageBox(NULL);
	m_pToggleSlotImage->LoadImage("d:/ymir work/ui/public/slot_toggle.sub");
	m_pToggleSlotImage->Show();
}

void CSlotWindow::__CreateSlotEnableEffect()
{
	__DestroySlotEnableEffect();

	m_pSlotActiveEffect = new CAniImageBox(NULL);

	char szCount[126 + 1];
	for (int i = 0; i < 24; ++i)
	{
		if (i < 10)
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_00000%d.sub", i);
		else
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_0000%d.sub", i);

		m_pSlotActiveEffect->AppendImage(szCount);
	}

	m_pSlotActiveEffect->ForceLoadImages();
	m_pSlotActiveEffect->Show();

	m_pSlotActiveEffectSlot2 = new CAniImageBox(NULL);

	for (int i = 24; i < 57; ++i)
	{
		if (i < 10)
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_00000%d.sub", i);
		else
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_0000%d.sub", i);

		m_pSlotActiveEffectSlot2->AppendImage(szCount);
	}

	m_pSlotActiveEffectSlot2->ForceLoadImages();
	m_pSlotActiveEffectSlot2->Show();

	m_pSlotActiveEffectSlot3 = new CAniImageBox(NULL);

	for (int i = 57; i < 94; ++i)
	{
		if (i < 10)
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_00000%d.sub", i);
		else
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_0000%d.sub", i);

		m_pSlotActiveEffectSlot3->AppendImage(szCount);
	}

	m_pSlotActiveEffectSlot3->ForceLoadImages();
	m_pSlotActiveEffectSlot3->Show();
}



void CSlotWindow::__CreateFinishCoolTimeEffect(TSlot* pSlot)
{
	__DestroyFinishCoolTimeEffect(pSlot);

	CAniImageBox* pFinishCoolTimeEffect = new CCoolTimeFinishEffect(this, pSlot->dwSlotNumber);
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/00.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/01.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/02.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/03.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/04.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/05.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/06.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/07.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/08.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/09.sub");
	pFinishCoolTimeEffect->AppendImage("d:/ymir work/ui/public/slotfinishcooltimeeffect/10.sub");
	pFinishCoolTimeEffect->SetRenderingMode(CGraphicExpandedImageInstance::RENDERING_MODE_SCREEN);
	pFinishCoolTimeEffect->ResetFrame();
	pFinishCoolTimeEffect->SetDelay(2);
	pFinishCoolTimeEffect->Show();

	pSlot->pFinishCoolTimeEffect = pFinishCoolTimeEffect;
}
void CSlotWindow::__CreateBaseImageScale(const char* c_szFileName, float fr, float fg, float fb, float fa, float sx, float sy)
{
	__DestroyBaseImage();

	CGraphicImage* pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(c_szFileName);
	m_pBaseImageInstance = CGraphicImageInstance::New();
	m_pBaseImageInstance->SetImagePointer(pImage);
	m_pBaseImageInstance->SetDiffuseColor(fr, fg, fb, fa);
	m_pBaseImageInstance->SetScale(sx, sy);
}
void CSlotWindow::__CreateBaseImage(const char* c_szFileName, float fr, float fg, float fb, float fa)
{
	__DestroyBaseImage();

	CGraphicImage* pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(c_szFileName);
	m_pBaseImageInstance = CGraphicImageInstance::New();
	m_pBaseImageInstance->SetImagePointer(pImage);
	m_pBaseImageInstance->SetDiffuseColor(fr, fg, fb, fa);
}

void CSlotWindow::__DestroyToggleSlotImage()
{
	if (m_pToggleSlotImage)
	{
		delete m_pToggleSlotImage;
		m_pToggleSlotImage = NULL;
	}
}

void CSlotWindow::__DestroySlotEnableEffect()
{
	if (m_pSlotActiveEffect)
	{
		delete m_pSlotActiveEffect;
		m_pSlotActiveEffect = NULL;
	}
	if (m_pSlotActiveEffectSlot2)
	{
		delete m_pSlotActiveEffectSlot2;
		m_pSlotActiveEffectSlot2 = NULL;
	}
	if (m_pSlotActiveEffectSlot3)
	{
		delete m_pSlotActiveEffectSlot3;
		m_pSlotActiveEffectSlot3 = NULL;
	}
}

void CSlotWindow::__CreateQuickSellSlotEffect()
{
	__DestroyQuickSellSlotEffect();

	// QuickSell uses same textures as newitemeffect but with LIGHT BLUE color tint
	float r = 0.3f;   // Red (low)
	float g = 0.8f;   // Green (medium-high for cyan tint)
	float b = 1.0f;   // Blue (full)
	float a = 1.0f;   // Alpha

	m_pQuickSellSlotEffect = new CAniImageBox(NULL);

	char szCount[126 + 1];
	for (int i = 0; i < 24; ++i)
	{
		if (i < 10)
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_00000%d.sub", i);
		else
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_0000%d.sub", i);
		m_pQuickSellSlotEffect->AppendImage(szCount, r, g, b, a);
	}

	m_pQuickSellSlotEffect->ForceLoadImages();
	m_pQuickSellSlotEffect->Show();

	m_pQuickSellSlotEffectSlot2 = new CAniImageBox(NULL);

	for (int i = 24; i < 57; ++i)
	{
		if (i < 10)
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_00000%d.sub", i);
		else
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_0000%d.sub", i);
		m_pQuickSellSlotEffectSlot2->AppendImage(szCount, r, g, b, a);
	}

	m_pQuickSellSlotEffectSlot2->ForceLoadImages();
	m_pQuickSellSlotEffectSlot2->Show();

	m_pQuickSellSlotEffectSlot3 = new CAniImageBox(NULL);

	for (int i = 57; i < 94; ++i)
	{
		if (i < 10)
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_00000%d.sub", i);
		else
			_snprintf(szCount, sizeof(szCount), "d:/ymir work/ui/public/newitemeffect/newitemeffect_0000%d.sub", i);
		m_pQuickSellSlotEffectSlot3->AppendImage(szCount, r, g, b, a);
	}

	m_pQuickSellSlotEffectSlot3->ForceLoadImages();
	m_pQuickSellSlotEffectSlot3->Show();
}

void CSlotWindow::__DestroyQuickSellSlotEffect()
{
	if (m_pQuickSellSlotEffect)
	{
		delete m_pQuickSellSlotEffect;
		m_pQuickSellSlotEffect = NULL;
	}
	if (m_pQuickSellSlotEffectSlot2)
	{
		delete m_pQuickSellSlotEffectSlot2;
		m_pQuickSellSlotEffectSlot2 = NULL;
	}
	if (m_pQuickSellSlotEffectSlot3)
	{
		delete m_pQuickSellSlotEffectSlot3;
		m_pQuickSellSlotEffectSlot3 = NULL;
	}
}

void CSlotWindow::ActivateQuickSellSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->bQuickSellActive = TRUE;

	if (!m_pQuickSellSlotEffect || !m_pQuickSellSlotEffectSlot2 || !m_pQuickSellSlotEffectSlot3)
	{
		__CreateQuickSellSlotEffect();
	}
}

void CSlotWindow::DeactivateQuickSellSlot(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->bQuickSellActive = FALSE;
}

void CSlotWindow::__DestroyFinishCoolTimeEffect(TSlot* pSlot)
{
	if (pSlot->pFinishCoolTimeEffect)
	{
		delete pSlot->pFinishCoolTimeEffect;
		pSlot->pFinishCoolTimeEffect = NULL;
	}
}

void CSlotWindow::__DestroyBaseImage()
{
	if (m_pBaseImageInstance)
	{
		CGraphicImageInstance::Delete(m_pBaseImageInstance);
		m_pBaseImageInstance = NULL;
	}
}

void CSlotWindow::__Initialize()
{
	m_dwSlotType = 0;
	m_dwSlotStyle = SLOT_STYLE_PICK_UP;
	m_dwToolTipSlotNumber = SLOT_NUMBER_NONE;
#ifdef ENABLE_SLOT_TOOLTIP
	m_dwOverInSlotNumber = SLOT_NUMBER_NONE;
#endif

	m_isUseMode = FALSE;
	m_isUsableItem = FALSE;

	m_pToggleSlotImage = NULL;
	m_pSlotActiveEffect = NULL;
	m_pSlotActiveEffectSlot2 = NULL;
	m_pSlotActiveEffectSlot3 = NULL;
	m_pQuickSellSlotEffect = NULL;
	m_pQuickSellSlotEffectSlot2 = NULL;
	m_pQuickSellSlotEffectSlot3 = NULL;
	m_pBaseImageInstance = NULL;
#if defined(__BL_SLOT_TIME_INFO__)
	pTimeInfoTextInstance = NULL;
#endif
	if (m_pGrid)
	{
		m_pGrid.release();
		m_pGrid = nullptr;
	}
}

void CSlotWindow::Destroy()
{
	for (TSlotListIterator itor = m_SlotList.begin(); itor != m_SlotList.end(); ++itor)
	{
		TSlot& rSlot = *itor;

		ClearSlot(&rSlot);

		if (rSlot.pNumberLine)
		{
			delete rSlot.pNumberLine;
			rSlot.pNumberLine = NULL;
		}
		if (rSlot.pCoverButton)
		{
			CWindowManager::Instance().DestroyWindow(rSlot.pCoverButton);
		}
		if (rSlot.pSlotButton)
		{
			CWindowManager::Instance().DestroyWindow(rSlot.pSlotButton);
		}
		if (rSlot.pSignImage)
		{
			CWindowManager::Instance().DestroyWindow(rSlot.pSignImage);
		}
		if (rSlot.pCoverImage)
		{
			CWindowManager::Instance().DestroyWindow(rSlot.pCoverImage);
		}
		if (rSlot.pFinishCoolTimeEffect)
		{
			CWindowManager::Instance().DestroyWindow(rSlot.pFinishCoolTimeEffect);
		}
#ifdef ENABLE_SASH_SYSTEM
		for (int i = 0; i < 3; ++i)
		{
			if (rSlot.pActiveSlotEffect[i])
				CWindowManager::Instance().DestroyWindow(rSlot.pActiveSlotEffect[i]);
		}
#endif
	}

	m_SlotList.clear();

	__DestroyToggleSlotImage();
	__DestroySlotEnableEffect();
	__DestroyQuickSellSlotEffect();
	__DestroyBaseImage();
#if defined(__BL_SLOT_TIME_INFO__)
	__DestroyTimeInfoText();
#endif

	__Initialize();
}



CSlotWindow::CSlotWindow(PyObject* ppyObject) : CWindow(ppyObject)
{
	__Initialize();
}

CSlotWindow::~CSlotWindow()
{
	Destroy();
}

#if defined(__BL_SLOT_TIME_INFO__)
void UI::CSlotWindow::__CreateTimeInfoText()
{
	__DestroyTimeInfoText();

	CResource* pResource = CResourceManager::Instance().GetResourcePointer("Tahoma:16b.fnt");
	if (!pResource || !pResource->IsType(CGraphicText::Type()))
	{
		TraceError("CSlotWindow::__CreateTimeInfoText - CANNOT_FIND_FONT");
		return;
	}

	pTimeInfoTextInstance = CGraphicTextInstance::New();
	pTimeInfoTextInstance->SetColor(1.0f, 1.0f, 1.0f, 1.0f);
	pTimeInfoTextInstance->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_CENTER);
	pTimeInfoTextInstance->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_CENTER);
	pTimeInfoTextInstance->SetOutline(true);
	pTimeInfoTextInstance->SetTextPointer(static_cast<CGraphicText*>(pResource));
}

void UI::CSlotWindow::__DestroyTimeInfoText()
{
	if (pTimeInfoTextInstance)
	{
		CGraphicTextInstance::Delete(pTimeInfoTextInstance);
		pTimeInfoTextInstance = NULL;
	}
}

void UI::CSlotWindow::EnableSlotTimeInfoText(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->bEnableTimeInfoText = true;

	if (!pTimeInfoTextInstance)
		__CreateTimeInfoText();
}

void UI::CSlotWindow::DeactivateSlotTimeInfoText(DWORD dwIndex)
{
	TSlot* pSlot;
	if (!GetSlotPointer(dwIndex, &pSlot))
		return;

	pSlot->bEnableTimeInfoText = false;
}
#endif
