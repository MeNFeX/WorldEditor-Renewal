#include "StdAfx.h"
#include "PythonApplication.h"
#include "resource.h"

namespace
{
    // Win32 ShowCursor uses a thread-local display counter, not a boolean.
    // Normalize it on mode/visibility transitions (never every frame).
    void ApplyNativeCursorVisibility(bool visible)
    {
        for (int attempts = 0; attempts < 64; ++attempts)
        {
            const int count = ::ShowCursor(visible ? TRUE : FALSE);
            if ((visible && count >= 0) || (!visible && count < 0))
                break;
        }
    }
}

bool CPythonApplication::CreateCursors()
{
	NANOBEGIN
	m_bCursorVisible = TRUE;
	m_bLiarCursorOn = false;

	int ResourceID[CURSOR_COUNT] =
	{
		IDC_CURSOR_NORMAL,
		IDC_CURSOR_ATTACK,
		IDC_CURSOR_ATTACK,
		IDC_CURSOR_TALK,
		IDC_CURSOR_NO,
		IDC_CURSOR_PICK,

		IDC_CURSOR_DOOR,
		IDC_CURSOR_CHAIR,
		IDC_CURSOR_CHAIR,			// Magic
		IDC_CURSOR_BUY,				// Buy
		IDC_CURSOR_SELL,			// Sell

		IDC_CURSOR_CAMERA_ROTATE,	// Camera Rotate
		IDC_CURSOR_HSIZE,			// Horizontal Size
		IDC_CURSOR_VSIZE,			// Vertical Size
		IDC_CURSOR_HVSIZE,			// Horizontal & Vertical Size
#if defined(ENABLE_FISHING_GAME)
		IDI_FISHING_MOUSE_CURSOR,
#endif
#ifdef __ORE_GAME_EVENT__
		IDC_CURSOR_HAMMER,
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		IDC_CURSOR_NORMAL,
#endif
	};

	m_CursorHandleMap.clear();
	m_hCurrentCursor = NULL;

	for (int i = 0; i < CURSOR_COUNT; ++i)
	{
#if defined(ENABLE_FISHING_GAME)
		HANDLE hCursor = NULL;
		if (ResourceID[i] == IDI_FISHING_MOUSE_CURSOR)
			hCursor = LoadImage(ms_hInstance, MAKEINTRESOURCE(IDI_FISHING_MOUSE_CURSOR), IMAGE_ICON, 22, 22, LR_DEFAULTCOLOR);
		else
			hCursor = LoadImage(ms_hInstance, MAKEINTRESOURCE(ResourceID[i]), IMAGE_CURSOR, 32, 32, LR_VGACOLOR);
#else
		HANDLE hCursor = LoadImage(ms_hInstance, MAKEINTRESOURCE(ResourceID[i]), IMAGE_CURSOR, 32, 32, LR_VGACOLOR);
#endif
		if (NULL == hCursor)
			return false;

		m_CursorHandleMap.insert(TCursorHandleMap::value_type(i, hCursor));
	}

    auto normalCursor = m_CursorHandleMap.find(CURSOR_SHAPE_NORMAL);
    if (normalCursor != m_CursorHandleMap.end())
    {
        m_hCurrentCursor = normalCursor->second;
        ::SetCursor((HCURSOR)m_hCurrentCursor);
    }
    if (m_iCursorMode == CURSOR_MODE_HARDWARE)
        ApplyNativeCursorVisibility(m_bCursorVisible != FALSE);

	NANOEND
	return true;
}

void CPythonApplication::DestroyCursors()
{
	TCursorHandleMap::iterator itor;
	for (itor = m_CursorHandleMap.begin(); itor != m_CursorHandleMap.end(); ++itor)
	{
		DestroyCursor((HCURSOR) itor->second);
	}
    m_CursorHandleMap.clear();
    m_hCurrentCursor = NULL;
}

void CPythonApplication::SetCursorVisible(BOOL bFlag, bool bLiarCursorOn)
{
    // In the Loading phase the OS cursor must remain visible and independent
    // from software-frame stalls. Older UI Close() handlers still call HideCursor.
    if (!bFlag && m_iCursorMode == CURSOR_MODE_HARDWARE &&
        m_pyNetworkStream.GetPhaseName() == "Loading")
        return;

    const BOOL wasVisible = m_bCursorVisible;
    m_bCursorVisible = bFlag;
    m_bLiarCursorOn = bLiarCursorOn;

    if (m_iCursorMode == CURSOR_MODE_HARDWARE && wasVisible != bFlag)
        ApplyNativeCursorVisibility(bFlag != FALSE);
}

BOOL CPythonApplication::GetCursorVisible()
{
	return m_bCursorVisible;
}

bool CPythonApplication::GetLiarCursorOn()
{
	return m_bLiarCursorOn;
}

int CPythonApplication::GetCursorMode()
{
	return m_iCursorMode;
}

BOOL CPythonApplication::__IsContinuousChangeTypeCursor(int iCursorNum)
{
	switch (iCursorNum)
	{
		case CURSOR_SHAPE_NORMAL:
		case CURSOR_SHAPE_ATTACK:
		case CURSOR_SHAPE_TARGET:
		case CURSOR_SHAPE_MAGIC:
		case CURSOR_SHAPE_BUY:
		case CURSOR_SHAPE_SELL:
			return TRUE;
			break;
	}

	return FALSE;
}

BOOL CPythonApplication::SetCursorNum(int iCursorNum)
{
	if (CURSOR_SHAPE_NORMAL == iCursorNum)
	{
		if (!__IsContinuousChangeTypeCursor(m_iCursorNum))
		{
			iCursorNum = m_iContinuousCursorNum;
		}
	}
	else
	{
		if (__IsContinuousChangeTypeCursor(m_iCursorNum))		// ???? ��???? ???? ��???????
		{
			m_iContinuousCursorNum = m_iCursorNum;			// ?????? ��???? ???????.
		}
	}

	if (iCursorNum == m_iCursorNum)
	{
		bool bAlreadyApplied = (CURSOR_MODE_HARDWARE != m_iCursorMode);
		if (!bAlreadyApplied)
		{
			TCursorHandleMap::iterator itor = m_CursorHandleMap.find(iCursorNum);
			bAlreadyApplied = (m_CursorHandleMap.end() != itor)
				&& ((HCURSOR)itor->second == (HCURSOR)m_hCurrentCursor)
				&& (GetCursor() == (HCURSOR)m_hCurrentCursor);
		}
		if (bAlreadyApplied)
			return TRUE;
	}

	if (CURSOR_MODE_HARDWARE == m_iCursorMode)
	{
		TCursorHandleMap::iterator itor = m_CursorHandleMap.find(iCursorNum);
		if (m_CursorHandleMap.end() != itor)
		{
			HCURSOR hCursor = (HCURSOR)itor->second;

			SetCursor(hCursor);
			m_hCurrentCursor = hCursor;
		}
	}

	m_iCursorNum = iCursorNum;

	PyCallClassMemberFunc(m_poMouseHandler, "ChangeCursor", Py_BuildValue("(i)", m_iCursorNum));

	return TRUE;
}

void CPythonApplication::SetCursorMode(int iMode)
{
    if (iMode != CURSOR_MODE_HARDWARE && iMode != CURSOR_MODE_SOFTWARE)
        return;
    if (m_iCursorMode == iMode)
        return;

    m_iCursorMode = iMode;
    if (iMode == CURSOR_MODE_HARDWARE)
    {
        ::SetCursor((HCURSOR)m_hCurrentCursor);
        ApplyNativeCursorVisibility(m_bCursorVisible != FALSE);
    }
    else
    {
        ::SetCursor(NULL);
        ApplyNativeCursorVisibility(false);
    }
}
