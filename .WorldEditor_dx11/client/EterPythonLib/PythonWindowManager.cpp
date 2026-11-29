#include "StdAfx.h"
#include "PythonWindow.h"
#include "PythonSlotWindow.h"
#include "PythonGridSlotWindow.h"
#include "PythonWindowManager.h"
#include "WebMCache.h"
#include "GifCache.h"
#include "../EterBase/GraphicsPerfLog.h"

#ifdef ENABLE_UI_SCALE
#include <float.h>
#include <math.h>
#include "../EterLib/GrpFontTexture.h"
#endif

#ifdef ENABLE_UI_DEBUGGER
#include "UIDebugger.h"
#include <dinput.h>
#include <vector>
#endif

//#define __WINDOW_LEAK_CHECK__

BOOL g_bShowOverInWindowName = FALSE;

namespace UI
{
	static PyObject* gs_poEmptyTuple = NULL;

#ifdef ENABLE_UI_SCALE
	const float CWindowManager::kMinUIScale = 0.5f;
	const float CWindowManager::kMaxUIScale = 1.5f;

	static long UIScaleLRound(double v)
	{
		return (long)floor(v + 0.5);
	}
#endif

	PyObject * BuildEmptyTuple()
	{
		Py_INCREF(gs_poEmptyTuple);
		return gs_poEmptyTuple;
	}

	std::set<CWindow*> gs_kSet_pkWnd;

	CWindowManager::CWindowManager()
		:
		m_pActiveWindow(NULL),
		m_pPointWindow(NULL),
		m_pLeftCaptureWindow(NULL),
		m_pMiddleCaptureWindow(NULL),
		m_pRightCaptureWindow(NULL),
		m_pLockWindow(NULL),
		m_bAttachingFlag(FALSE),
		m_dwAttachingType(0),
		m_dwAttachingIndex(0),
		m_dwAttachingSlotNumber(0),
		m_bDisableDeattach(FALSE),
		m_poMouseHandler(NULL),
		m_lWidth(0),
		m_lHeight(0),
#ifdef ENABLE_UI_SCALE
		m_fUIScale(1.0f),
#endif
		m_iHres(0),
		m_iVres(0),
		m_lMouseX(0),
		m_lMouseY(0),
		m_lDragX(0),
		m_lDragY(0),
		m_lPickedX(0),
		m_lPickedY(0),
		m_bOnceIgnoreMouseLeftButtonUpEventFlag(FALSE)
	{
		m_pRootWindow = new CWindow(NULL);
		m_pRootWindow->SetName("root");
		m_pRootWindow->Show();

		const char * layerTbl[] = {"GAME","UI_BOTTOM","UI","TOP_MOST","CURTAIN"};

		for(DWORD layer = 0; layer < sizeof(layerTbl)/sizeof(layerTbl[0]); layer++)
		{
			CWindow * pLayer = new CLayer(NULL);
			pLayer->SetName(layerTbl[layer]);
			pLayer->Show();
			m_LayerWindowMap.insert(TLayerContainer::value_type(layerTbl[layer], pLayer));
			m_pRootWindow->AddChild(pLayer);
			m_LayerWindowList.push_back(pLayer);
		}

		m_ActiveWindowList.clear();
		m_LockWindowList.clear();

		gs_poEmptyTuple = Py_BuildValue("()");
	}

	CWindowManager::~CWindowManager()
	{
		Py_DECREF(gs_poEmptyTuple);

		stl_wipe_second(m_LayerWindowMap);
		m_LayerWindowMap.clear();
		m_LayerWindowList.clear();
		m_KeyCaptureWindowMap.clear();

		delete m_pRootWindow;
		m_pRootWindow = NULL;
	}

	void CWindowManager::Destroy()
	{
		__ClearReserveDeleteWindowList();
#ifdef __WINDOW_LEAK_CHECK__
		std::set<CWindow*>::iterator i;
		for (i=gs_kSet_pkWnd.begin(); i!=gs_kSet_pkWnd.end(); ++i)
		{
			CWindow* pkWnd=*i;
			Logf(1, "CWindowManager::Destroy LOST WINDOW %s\n", pkWnd->GetName());
		}
#endif

	}

	void CWindowManager::SetMouseHandler(PyObject * poMouseHandler)
	{
		m_poMouseHandler = poMouseHandler;
	}

	CWindow * CWindowManager::RegisterWindow(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CWindow(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);
#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return (pWin);
	}

	CWindow *	CWindowManager::__NewWindow(PyObject * po, DWORD dwWndType)
	{
		switch(dwWndType)
		{
			case WT_SLOT:
				return new CSlotWindow(po);
				break;
			case WT_GRIDSLOT:
				return new CGridSlotWindow(po);
				break;
			case WT_TEXTLINE:
				return new CTextLine(po);
				break;
			case WT_MARKBOX:
				return new CMarkBox(po);
				break;
			case WT_IMAGEBOX:
				return new CImageBox(po);
				break;
			case WT_EXP_IMAGEBOX:
				return new CExpandedImageBox(po);
				break;
			case WT_ANI_IMAGEBOX:
				return new CAniImageBox(po);
				break;
			case WT_GIF_IMAGEBOX:
				return new CGifImageBox(po);
				break;
			case WT_WEBM_IMAGEBOX:
				return new CWebMBox(po);
				break;
			case WT_BUTTON:
				return new CButton(po);
				break;
			case WT_RATIOBUTTON:
				return new CRadioButton(po);
				break;
			case WT_TOGGLEBUTTON:
				return new CToggleButton(po);
				break;
			case WT_DRAGBUTTON:
				return new CDragButton(po);
				break;
			case WT_BOX:
				return new CBox(po);
				break;
			case WT_BAR:
				return new CBar(po);
				break;
			case WT_LINE:
				return new CLine(po);
				break;
			case WT_BAR3D:
				return new CBar3D(po);
				break;
			case WT_NUMLINE:
				return new CNumberLine(po);
				break;
#ifdef ENABLE_GLASS_TOOLTIP
			case WT_GLASSBOARD:
				return new CGlassBoard(po);
				break;
#endif
			default:
				assert(!"CWindowManager::__NewWindow");
				break;
		}
		return new CWindow(po);
	}

	CWindow *	CWindowManager::RegisterTypeWindow(PyObject * po, DWORD dwWndType, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = __NewWindow(po, dwWndType);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterSlotWindow(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CSlotWindow(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterGridSlotWindow(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CGridSlotWindow(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterTextLine(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CTextLine(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterImageBox(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CImageBox(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterMarkBox(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CMarkBox(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterExpandedImageBox(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CExpandedImageBox(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterAniImageBox(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CAniImageBox(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterGifImageBox(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CGifImageBox(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterWebMBox(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CWebMBox(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterRenderTarget(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CUiRenderTarget(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterButton(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CButton(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterRadioButton(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CRadioButton(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterToggleButton(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CToggleButton(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterDragButton(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CDragButton(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterBox(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CBox(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterBar(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CBar(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

#ifdef ENABLE_GLASS_TOOLTIP
	CWindow * CWindowManager::RegisterGlassBoard(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CGlassBoard(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}
#endif

	CWindow * CWindowManager::RegisterLine(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CLine(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterBar3D(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CBar3D(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	CWindow * CWindowManager::RegisterNumberLine(PyObject * po, const char * c_szLayer)
	{
		assert(m_LayerWindowMap.end() != m_LayerWindowMap.find(c_szLayer));

		CWindow * pWin = new CNumberLine(po);
		m_LayerWindowMap[c_szLayer]->AddChild(pWin);

#ifdef __WINDOW_LEAK_CHECK__
		gs_kSet_pkWnd.insert(pWin);
#endif
		return pWin;
	}

	void CWindowManager::NotifyDestroyWindow(CWindow * pWindow)
	{
		if (pWindow == m_pActiveWindow)
			m_pActiveWindow = NULL;

		if (pWindow == m_pPointWindow)
			m_pPointWindow = NULL;

		if (pWindow == m_pLeftCaptureWindow)
			m_pLeftCaptureWindow = NULL;

		if (pWindow == m_pMiddleCaptureWindow)
			m_pMiddleCaptureWindow = NULL;

		if (pWindow == m_pRightCaptureWindow)
			m_pRightCaptureWindow = NULL;

		if (pWindow == m_pLockWindow)
			m_pLockWindow = NULL;

		m_LockWindowList.remove(pWindow);
		m_ActiveWindowList.remove(pWindow);
		m_PickAlwaysWindowList.remove(pWindow);

		TKeyCaptureWindowMap::iterator itor = m_KeyCaptureWindowMap.begin();
		for (; itor != m_KeyCaptureWindowMap.end();)
		{
			if (pWindow == itor->second)
			{
				itor = m_KeyCaptureWindowMap.erase(itor);
			}
			else
			{
				++itor;
			}
		}
	}

	void CWindowManager::DestroyWindow(CWindow * pWin)
	{
		NotifyDestroyWindow(pWin);
		if (pWin->HasParent())
		{
			CWindow * pParentWin = pWin->GetParent();
			pParentWin->DeleteChild(pWin);
		}
		pWin->Clear();
		m_ReserveDeleteWindowList.push_back(pWin);
	}

	BOOL CWindowManager::IsDragging()
	{
		long ldx = abs(m_lMouseX - m_lPickedX);
		long ldy = abs(m_lMouseY - m_lPickedY);
		if (ldx+ldy < 10)
			return FALSE;

		return TRUE;
	}

	BOOL CWindowManager::IsAttaching()
	{
		return m_bAttachingFlag;
	}

	DWORD CWindowManager::GetAttachingType()
	{
		return m_dwAttachingType;
	}

	DWORD CWindowManager::GetAttachingIndex()
	{
		return m_dwAttachingIndex;
	}

	DWORD CWindowManager::GetAttachingSlotNumber()
	{
		return m_dwAttachingSlotNumber;
	}

	void CWindowManager::GetAttachingIconSize(BYTE * pbyWidth, BYTE * pbyHeight)
	{
		*pbyWidth = m_byAttachingIconWidth;
		*pbyHeight = m_byAttachingIconHeight;
	}

	void CWindowManager::AttachIcon(DWORD dwType, DWORD dwIndex, DWORD dwSlotNumber, BYTE byWidth, BYTE byHeight)
	{
		m_bAttachingFlag = TRUE;
		m_dwAttachingType = dwType;
		m_dwAttachingIndex = dwIndex;
		m_dwAttachingSlotNumber = dwSlotNumber;

		m_byAttachingIconWidth = byWidth;
		m_byAttachingIconHeight = byHeight;
	}

	void CWindowManager::SetAttachingFlag(BOOL bFlag)
	{
		m_bAttachingFlag = bFlag;
	}

	void CWindowManager::SetDisableDeattach(BOOL bFlag)
	{
		m_bDisableDeattach = bFlag;
	}

	void CWindowManager::DeattachIcon()
	{
		if (m_bDisableDeattach)
			return;

		SetAttachingFlag(FALSE);
		if (m_poMouseHandler)
			PyCallClassMemberFunc(m_poMouseHandler, "DeattachObject", BuildEmptyTuple());
	}

	void CWindowManager::SetParent(CWindow * pWindow, CWindow * pParentWindow)
	{
		if (!pWindow)
		{
			assert(!"CWindowManager::SetParent - There is no self window!");
			return;
		}
		if (!pParentWindow)
		{
			assert(!"There is no parent window");
			return;
		}

		if (pWindow->HasParent())
		{
			CWindow * pOldParentWindow = pWindow->GetParent();

			if (pParentWindow == pOldParentWindow)
				return;

			pOldParentWindow->DeleteChild(pWindow);
		}

		pParentWindow->AddChild(pWindow);
	}

	void CWindowManager::SetPickAlways(CWindow * pWindow)
	{
		m_PickAlwaysWindowList.push_back(pWindow);
	}

	void CWindowManager::OnceIgnoreMouseLeftButtonUpEvent()
	{
		m_bOnceIgnoreMouseLeftButtonUpEventFlag = TRUE;
		m_iIgnoreEndTime = timeGetTime() + 500;
	}

	void CWindowManager::LockWindow(CWindow * pWin)
	{
		if (m_pActiveWindow)
			m_pActiveWindow->OnKillFocus();

		// �̹� ���� �����츮��Ʈ�ȿ� �ִٸ� �����Ѵ�..
		m_LockWindowList.remove(pWin);

		if (m_pLockWindow)
		{
			if (m_pLockWindow==pWin)
				return;

			m_LockWindowList.push_back(m_pLockWindow);
		}

		m_pLockWindow = pWin;
	}

	void CWindowManager::UnlockWindow()
	{
		if (m_pLockWindow)
		{
			if (m_LockWindowList.empty())
			{
				m_pLockWindow = NULL;
				if (m_pActiveWindow)
					m_pActiveWindow->OnSetFocus();
			}
			else
			{
				m_pLockWindow = m_LockWindowList.back();
				m_LockWindowList.pop_back();
			}
		}
	}

	void CWindowManager::ActivateWindow(CWindow * pWin)
	{
		m_ActiveWindowList.remove(pWin);

		if (pWin == m_pActiveWindow)
			return;

		if (m_pActiveWindow)
		{
			// NOTE : ������ Window�� �������� Clear�� ����� �ұ�?
			//        �ϴ��� �ߺ� ������ �ȵǸ� ��Ŀ�� �Ǵ� ���� ��ü�� 5�� �̸��̴� ���� �ʿ������� ���� ��.. - [levites]
			m_ActiveWindowList.push_back(m_pActiveWindow);
			m_pActiveWindow->OnKillFocus();
		}

		m_pActiveWindow = pWin;

		if (m_pActiveWindow)
		{
			m_pActiveWindow->OnSetFocus();
		}
	}

	void CWindowManager::DeactivateWindow()
	{
		if (m_pActiveWindow)
		{
			if (m_ActiveWindowList.empty())
			{
				m_pActiveWindow->OnKillFocus();
				m_pActiveWindow = NULL;
			}
			else
			{
				m_pActiveWindow->OnKillFocus();

				m_pActiveWindow = NULL;
				while (!m_ActiveWindowList.empty())
				{
					CWindow * pNextWindow = m_ActiveWindowList.back();
					m_ActiveWindowList.pop_back();
					if (pNextWindow)
					{
						m_pActiveWindow = pNextWindow;
						break;
					}
				}

				if (m_pActiveWindow)
					m_pActiveWindow->OnSetFocus();
			}
		}
	}

	void CWindowManager::SetTop(CWindow * pWin)
	{
		if (!pWin->HasParent())
			return;

		CWindow * pParentWindow = pWin->GetParent();
		pParentWindow->SetTop(pWin);

		// NOTE : Capture�� ���µȴ�..? - [levites]
		// NOTE : �κ��丮���� �������� �巡�� �ؼ� �ۿ��� ������ ĸ�簡 ���Ƽ� â�� ��ư�� �ι� ������ �ϴ� ���׸� ���� �߰�
//		ResetCapture();
	}

	void CWindowManager::SetTopUIWindow()
	{
		if (m_pLockWindow)
			return;

		// GameLayer�� ���� �ִ� �����찡 ��ŷ �ƴٸ� ������ SetTop�� ���ش�.
		TLayerContainer::iterator itor = m_LayerWindowMap.find("UI");
		if (itor == m_LayerWindowMap.end())
			return;
		CWindow * pGameLayer = itor->second;
		CWindow * pTopWindow = pGameLayer->PickTopWindow(m_lMouseX, m_lMouseY);
		if (pTopWindow)
		{
			SetTop(pTopWindow);
		}
	}

	CWindow * CWindowManager::GetActivateWindow()
	{
		return m_pActiveWindow;
	}

	void CWindowManager::ResetCapture()
	{
		m_pLeftCaptureWindow = NULL;
		m_pMiddleCaptureWindow = NULL;
		m_pRightCaptureWindow = NULL;
	}

	void CWindowManager::SetResolution(int hres, int vres)
	{
		if (hres<=0 || vres<=0)
			return;

		m_iHres = hres;
		m_iVres = vres;
	}

	float CWindowManager::GetAspect()
	{
		return (m_iHres)/float(m_iVres);
	}

#ifdef ENABLE_UI_SCALE
	long CWindowManager::GetScreenWidth() const
	{
		float scale = m_fUIScale;
		if (scale <= 0.0f)
			scale = 1.0f;
		return UIScaleLRound((double)m_lWidth / (double)scale);
	}

	long CWindowManager::GetScreenHeight() const
	{
		float scale = m_fUIScale;
		if (scale <= 0.0f)
			scale = 1.0f;
		return UIScaleLRound((double)m_lHeight / (double)scale);
	}

	void CWindowManager::SetScreenSize(long lWidth, long lHeight)
	{
		m_lWidth	= lWidth;
		m_lHeight	= lHeight;

		const long logicalW = GetScreenWidth();
		const long logicalH = GetScreenHeight();

#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale] SetScreenSize physical=%ldx%ld logical=%ldx%ld scale=%.3f hres=%d vres=%d",
			m_lWidth, m_lHeight, logicalW, logicalH, m_fUIScale, m_iHres, m_iVres);
#endif

		for (TLayerContainer::iterator itor = m_LayerWindowMap.begin(); itor != m_LayerWindowMap.end(); ++itor)
		{
			itor->second->SetSize(logicalW, logicalH);
			// Refresh RIGHT/BOTTOM/CENTER children against new layer size
			itor->second->UpdateRect();
			// Do NOT cascade OnResizeWithChilds here: many UI nodes keep stale Python
			// handlers after warp/destroy and PyObject_GetAttrString("OnResize") AVs.
			// Chrome re-anchor is done by ResizeUI -> uiScaleManager.RefreshLayout /
			// ChatWindow.RefreshScreenLayout / TaskBar.RefreshScreenLayout.
		}
	}

	void CWindowManager::Resize(int width, int height)
	{
		static bool s_inResize = false;
		if (s_inResize)
		{
#ifdef ENABLE_UI_SCALE_DEBUG
			TraceError("[UIScale] Resize(%d,%d) SKIPPED (re-entrant)", width, height);
#endif
			return;
		}

#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale] Resize(%d,%d) enter scale=%.3f", width, height, m_fUIScale);
#endif
		s_inResize = true;
		// Do NOT Remap here — SetUIScale also calls Resize and Remap scrambled intro/select.
		// Physical window resize Remaps from OnSizeChange after Resize().
		SetResolution(width, height);
		SetScreenSize(width, height);
		s_inResize = false;
	}

	void CWindowManager::HideRogueLetterboxBars()
	{
		const long sw = GetScreenWidth();
		const long sh = GetScreenHeight();
		if (sw <= 0 || sh <= 0)
			return;

		int hidden = 0;
		for (TWindowContainer::iterator layerIt = m_LayerWindowList.begin(); layerIt != m_LayerWindowList.end(); ++layerIt)
		{
			CWindow * pLayer = *layerIt;
			if (!pLayer)
				continue;

			CWindow::TWindowContainer & children = pLayer->GetChildList();
			for (CWindow::TWindowContainer::iterator it = children.begin(); it != children.end(); ++it)
			{
				CWindow * pWin = *it;
				if (!pWin || !pWin->IsShow())
					continue;

				const char * name = pWin->GetName();
				const bool isAnon =
					(!name) ||
					(0 == strncmp(name, "NONAME", 6)) ||
					(name[0] == '\0');
				if (!isAnon)
					continue;

				const long winW = pWin->GetWidth();
				const long winH = pWin->GetHeight();
				const long winY = pWin->GetPositionY();

				// Full-width short slab near top or bottom chrome = black maximize bar
				if (winW < (sw * 7 / 10))
					continue;
				// Poisoned TaskBar-like slabs can exceed 400 after bad SetSize
				if (winH < 20 || winH > (sh * 2 / 5))
					continue;

				const bool nearBottom = (winY + winH >= sh - 160);
				const bool nearTop = (winY <= 80);
				if (!nearBottom && !nearTop)
					continue;

				pWin->Hide();
				++hidden;
#ifdef ENABLE_UI_SCALE_DEBUG
				TraceError("[UIScale] HideRogueLetterboxBars '%s' %ldx%ld @y=%ld",
					name ? name : "?", winW, winH, winY);
#endif
			}
		}
#ifdef ENABLE_UI_SCALE_DEBUG
		if (hidden > 0)
			TraceError("[UIScale] HideRogueLetterboxBars hidden=%d", hidden);
#endif
	}

	void CWindowManager::RemapTopLevelWindowsForUIScale(long oldLogicalW, long oldLogicalH, long newLogicalW, long newLogicalH)
	{
		// Safe physical-resize remap (Origins-like):
		// - Resize ONLY known game roots
		// - Clamp other top-level windows into the new viewport
		// - Chrome (TaskBar/MiniMap/Chat) is re-anchored by Python RefreshLayout
		// - Never treat covers/login/anonymous FS clones as fullscreen (black bands)
		if (oldLogicalW <= 0 || oldLogicalH <= 0 || newLogicalW <= 0 || newLogicalH <= 0)
			return;

		if (oldLogicalW == newLogicalW && oldLogicalH == newLogicalH)
			return;

		int resizedFS = 0;
		int moved = 0;
		int skipped = 0;

#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale] Remap clamp-only old=%ldx%ld new=%ldx%ld layers=%u",
			oldLogicalW, oldLogicalH, newLogicalW, newLogicalH,
			(unsigned)m_LayerWindowList.size());
#endif

		for (TWindowContainer::iterator layerIt = m_LayerWindowList.begin(); layerIt != m_LayerWindowList.end(); ++layerIt)
		{
			CWindow * pLayer = *layerIt;
			if (!pLayer)
				continue;

			CWindow::TWindowContainer & children = pLayer->GetChildList();
			for (CWindow::TWindowContainer::iterator it = children.begin(); it != children.end(); ++it)
			{
				CWindow * pWin = *it;
				if (!pWin)
					continue;

				// Never move hidden dialogs — clamp poisoned SystemDialog/Quest positions
				// so the next Show() appeared bottom-right after resize.
				if (!pWin->IsShow())
				{
					++skipped;
					continue;
				}

				if (pWin->GetHorizontalAlign() != CWindow::HORIZONTAL_ALIGN_LEFT ||
					pWin->GetVerticalAlign() != CWindow::VERTICAL_ALIGN_TOP)
					continue;

				const long oldX = pWin->GetPositionX();
				const long oldY = pWin->GetPositionY();
				const long winW = pWin->GetWidth();
				const long winH = pWin->GetHeight();
				const char * name = pWin->GetName();

				const bool isNamedGame =
					(name && (0 == strcmp(name, "GameWindow") || 0 == strcmp(name, "game")));

				const bool skipResizeName =
					(name && (
						0 == strcmp(name, "WarpLoadingCover") ||
						0 == strcmp(name, "LoginWindow") ||
						0 == strcmp(name, "HelpWindow") ||
						0 == strcmp(name, "PhaseCurtain") ||
						0 == strcmp(name, "NONAME_Window") ||
						0 == strncmp(name, "NONAME", 6)
					));

				if (isNamedGame)
				{
					pWin->SetSize(newLogicalW, newLogicalH);
					pWin->SetPosition(0, 0);
					++resizedFS;
#ifdef ENABLE_UI_SCALE_DEBUG
					TraceError("[UIScale]  FS '%s' %ldx%ld -> %ldx%ld",
						name, winW, winH, newLogicalW, newLogicalH);
#endif
					continue;
				}

				if (skipResizeName)
				{
					++skipped;
					continue;
				}

				if (name && (
					0 == strcmp(name, "TaskBar") ||
					0 == strcmp(name, "ExpandedTaskBar") ||
					0 == strcmp(name, "ExpandTaskBar") ||
					0 == strcmp(name, "ExpandedMoneyTaskbar_Window") ||
					0 == strcmp(name, "MiniMap") ||
					0 == strcmp(name, "ChatWindow") ||
					0 == strcmp(name, "ChatWindow:ChatButton") ||
					0 == strcmp(name, "WhisperButton") ||
					0 == strcmp(name, "MoveChannelWindow") ||
					0 == strcmp(name, "SystemDialog") ||
					0 == strcmp(name, "PopupDialog") ||
					0 == strcmp(name, "GameButtonWindow") ||
					0 == strcmp(name, "DropInfoWindow") ||
					0 == strncmp(name, "QuestWindow", 11)
				))
				{
					++skipped;
					continue;
				}

				if (winW <= 0 || winH <= 0)
				{
					++skipped;
					continue;
				}

				// Full-width short anonymous bars = letterbox leftovers (maximize/scale).
				// Historical: NONAME_Window 1904x60 parked off-screen, then CLAMP pulled them on-screen → black bands.
				const long refW = (oldLogicalW > newLogicalW) ? oldLogicalW : newLogicalW;
				const bool isAnon =
					(!name) ||
					(0 == strncmp(name, "NONAME", 6)) ||
					(name[0] == '\0');
				const bool looksLikeLetterboxBar =
					isAnon &&
					winW >= (refW * 7 / 10) &&
					winH >= 20 && winH <= (newLogicalH * 2 / 5);

				if (looksLikeLetterboxBar)
				{
					if (pWin->IsShow())
						pWin->Hide();
					++skipped;
#ifdef ENABLE_UI_SCALE_DEBUG
					TraceError("[UIScale]  hide letterbox '%s' %ldx%ld @%ld,%ld",
						name ? name : "?", winW, winH, oldX, oldY);
#endif
					continue;
				}

				// Do NOT pull intentionally off-screen windows onto the viewport.
				const bool wasOffscreen =
					(oldX + winW <= 0) ||
					(oldY + winH <= 0) ||
					(oldX >= oldLogicalW) ||
					(oldY >= oldLogicalH);
				if (wasOffscreen)
				{
					++skipped;
					continue;
				}

				long newX = oldX;
				long newY = oldY;
				if (winW >= newLogicalW)
					newX = 0;
				else
				{
					if (newX < 0)
						newX = 0;
					if (newX > newLogicalW - winW)
						newX = newLogicalW - winW;
				}
				if (winH >= newLogicalH)
					newY = 0;
				else
				{
					if (newY < 0)
						newY = 0;
					if (newY > newLogicalH - winH)
						newY = newLogicalH - winH;
				}

				if (newX != oldX || newY != oldY)
				{
					pWin->SetPosition(newX, newY);
					++moved;
#ifdef ENABLE_UI_SCALE_DEBUG
					if (pWin->IsShow())
					{
						TraceError("[UIScale]  clamp '%s' pos %ld,%ld -> %ld,%ld",
							name ? name : "?", oldX, oldY, newX, newY);
					}
#endif
				}
			}

			pLayer->UpdateRect();
		}

#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale] Remap done fullscreen=%d clamped=%d skipped=%d",
			resizedFS, moved, skipped);
#endif
	}

	float CWindowManager::SetUIScale(float fScale)
	{
#ifdef _MSC_VER
		if (!_finite(fScale))
#else
		if (!isfinite(fScale))
#endif
		{
			TraceError("SetUIScale: rejected non-finite input %f", fScale);
			return m_fUIScale;
		}

		float clamped = fScale;
		if (clamped > kMaxUIScale)
			clamped = kMaxUIScale;
		if (clamped < kMinUIScale)
			clamped = kMinUIScale;

		// Game UIScale (>=1): snap to 5% for predictable CreateFont heights / sharp POINT text.
		// Intro-fit (<1) keeps continuous values so boards still fit short screens.
		if (clamped >= 1.0f)
		{
			clamped = floorf(clamped * 20.0f + 0.5f) / 20.0f;
			if (clamped > kMaxUIScale)
				clamped = kMaxUIScale;
			if (clamped < 1.0f)
				clamped = 1.0f;
		}

		if (fabsf(clamped - m_fUIScale) < 0.001f)
		{
#ifdef ENABLE_UI_SCALE_DEBUG
			TraceError("[UIScale] SetUIScale(%.3f) no-op (current=%.3f)", clamped, m_fUIScale);
#endif
			// Intro downscale floors atlas at 1.0; heal leftover 0.789 atlases
			// after binary update without requiring another scale change.
			RebuildAllFontAtlases(m_fUIScale);
			// Heal maximize/scale black slabs even on no-op (reset at 100%).
			HideRogueLetterboxBars();
			return m_fUIScale;
		}

		const float oldScale = m_fUIScale;

#ifdef ENABLE_UI_SCALE_DEBUG
		const long oldLogicalW = GetScreenWidth();
		const long oldLogicalH = GetScreenHeight();
		TraceError("[UIScale] SetUIScale %.3f -> %.3f (req=%.3f) physical=%ldx%ld logicalBefore=%ldx%ld",
			oldScale, clamped, fScale, m_lWidth, m_lHeight, oldLogicalW, oldLogicalH);
#endif

		m_fUIScale = clamped;
		if (m_fUIScale <= 0.0f)
			m_fUIScale = 1.0f;

		// Origins SetUIScale: RebuildAllFontAtlases(scale) + Resize(physicalW, physicalH)
		// No RemapTopLevelWindows — that scrambled intro/select layouts.
		RebuildAllFontAtlases(m_fUIScale);
		Resize(m_lWidth, m_lHeight);
		HideRogueLetterboxBars();

#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale] SetUIScale DONE oldScale=%.3f newScale=%.3f logical %ldx%ld -> %ldx%ld",
			oldScale, m_fUIScale, oldLogicalW, oldLogicalH, GetScreenWidth(), GetScreenHeight());
#else
		(void)oldScale;
#endif
		return m_fUIScale;
	}
#else
	void CWindowManager::SetScreenSize(long lWidth, long lHeight)
	{
		m_lWidth	= lWidth;
		m_lHeight	= lHeight;

		for (TLayerContainer::iterator itor = m_LayerWindowMap.begin(); itor != m_LayerWindowMap.end(); ++itor)
		{
			itor->second->SetSize(lWidth, lHeight);
		}
	}
#endif

	void CWindowManager::__ClearReserveDeleteWindowList()
	{
		for (TWindowContainer::iterator itor = m_ReserveDeleteWindowList.begin(); itor != m_ReserveDeleteWindowList.end(); ++itor)
		{
			CWindow * pWin = *itor;
#ifdef __WINDOW_LEAK_CHECK__
			gs_kSet_pkWnd.erase(pWin);
#endif
			delete pWin;
		}
		m_ReserveDeleteWindowList.clear();

	}

	void CWindowManager::Update()
	{
		GFXPERF_SCOPE(GFXPERF_PY_WND); // v107 measurement only
		__ClearReserveDeleteWindowList();

		WebMCache_ProcessPendingUploads(3);
		GifCache_ProcessPendingUploads(4);
		m_pRootWindow->Update();
	}

	void CWindowManager::Render()
	{
		GFXPERF_SCOPE(GFXPERF_PY_WND); // v107 measurement only
		m_pRootWindow->Render();

#ifdef ENABLE_UI_DEBUGGER
		CUIDebugger::Instance().Render();
#endif
	}

	CWindow * CWindowManager::__PickWindow(long x, long y)
	{
		if (m_pLockWindow)
		{
			return m_pLockWindow->PickWindow(x, y);
		}

		for (TWindowContainer::iterator itor = m_PickAlwaysWindowList.begin(); itor != m_PickAlwaysWindowList.end(); ++itor)
		{
			CWindow * pWindow = *itor;
			if (pWindow->IsRendering())
			if (pWindow->IsIn(x, y))
				return pWindow;
		}

		for (TWindowContainer::reverse_iterator ritor = m_LayerWindowList.rbegin(); ritor != m_LayerWindowList.rend(); ++ritor)
		{
			CWindow * pLayer = *ritor;
			CWindow * pPickedWindow = pLayer->PickWindow(x, y);

			if (pPickedWindow != pLayer)
				return pPickedWindow;
		}

		return NULL;
	}

#ifdef ENABLE_UI_DEBUGGER
namespace
{
	bool IsUiLayerRootName(const char* name)
	{
		if (!name || !name[0])
			return false;

		return 0 == strcmp(name, "GAME")
			|| 0 == strcmp(name, "UI")
			|| 0 == strcmp(name, "UI_BOTTOM")
			|| 0 == strcmp(name, "TOP_MOST")
			|| 0 == strcmp(name, "CURTAIN")
			|| 0 == strcmp(name, "root");
	}

	bool IsGenericDebugPickName(const char* name)
	{
		if (!name || !name[0])
			return true;

		return 0 == strcmp(name, "NONAME_Window")
			|| 0 == strcmp(name, "NONAME")
			|| 0 == strcmp(name, "game");
	}

	int GetWindowTreeDepth(CWindow* pWindow)
	{
		int depth = 0;

		for (CWindow* pParent = pWindow ? pWindow->GetParent() : NULL; pParent; pParent = pParent->GetParent())
			++depth;

		return depth;
	}

	CWindow* SelectBestDebugPickWindow(std::vector<CWindow*>& candidates, long screenW, long screenH)
	{
		if (candidates.empty())
			return NULL;

		const long screenArea = (screenW > 0 && screenH > 0) ? (screenW * screenH) : 0;
		CWindow* pBest = NULL;
		long bestArea = LONG_MAX;
		int bestDepth = -1;

		for (size_t i = 0; i < candidates.size(); ++i)
		{
			CWindow* pWin = candidates[i];
			if (!pWin || IsUiLayerRootName(pWin->GetName()))
				continue;

			long width = pWin->GetWidth();
			long height = pWin->GetHeight();

			// TextLine often has 0x0 window size but visible text - use text bounds
			CTextLine* pTextLine = dynamic_cast<CTextLine*>(pWin);
			if (pTextLine)
			{
				int textW = 0, textH = 0;
				pTextLine->GetTextSize(&textW, &textH);
				if (textW > 0 && textH > 0)
				{
					width = textW;
					height = textH;
				}
			}

			if (width <= 0 || height <= 0)
				continue;

			const long area = width * height;
			const int depth = GetWindowTreeDepth(pWin);

			if (area < bestArea || (area == bestArea && depth > bestDepth))
			{
				pBest = pWin;
				bestArea = area;
				bestDepth = depth;
			}
		}

		if (pBest && screenArea > 0)
		{
			const long bestAreaValue = pBest->GetWidth() * pBest->GetHeight();
			if (bestAreaValue * 10 >= screenArea * 9 && IsGenericDebugPickName(pBest->GetName()))
			{
				CWindow* pNamed = NULL;
				long namedArea = LONG_MAX;

				for (size_t i = 0; i < candidates.size(); ++i)
				{
					CWindow* pWin = candidates[i];
					if (!pWin || IsUiLayerRootName(pWin->GetName()) || IsGenericDebugPickName(pWin->GetName()))
						continue;

					long width = pWin->GetWidth();
					long height = pWin->GetHeight();

					CTextLine* pTextLine = dynamic_cast<CTextLine*>(pWin);
					if (pTextLine)
					{
						int textW = 0, textH = 0;
						pTextLine->GetTextSize(&textW, &textH);
						if (textW > 0 && textH > 0)
						{
							width = textW;
							height = textH;
						}
					}

					if (width <= 0 || height <= 0)
						continue;

					const long area = width * height;
					if (area < namedArea)
					{
						pNamed = pWin;
						namedArea = area;
					}
				}

				if (pNamed)
					return pNamed;
			}
		}

		return pBest;
	}
}

	// Debug version - picks even FLAG_NOT_PICK windows (text, etc)
	CWindow * CWindowManager::__DebugPickWindow(long x, long y)
	{
		if (m_pLockWindow)
			return m_pLockWindow->DebugPickWindow(x, y);

		for (TWindowContainer::iterator itor = m_PickAlwaysWindowList.begin(); itor != m_PickAlwaysWindowList.end(); ++itor)
		{
			CWindow * pWindow = *itor;
			if (pWindow->IsRendering())
				if (pWindow->DebugIsIn(x, y))
					return pWindow;
		}

		std::vector<CWindow*> candidates;

		for (TWindowContainer::reverse_iterator ritor = m_LayerWindowList.rbegin(); ritor != m_LayerWindowList.rend(); ++ritor)
		{
			CWindow * pLayer = *ritor;
			if (pLayer->GetName() && 0 == strcmp(pLayer->GetName(), "GAME"))
				continue;

			pLayer->DebugCollectWindowsAt(x, y, candidates);
		}

		return SelectBestDebugPickWindow(candidates,
#ifdef ENABLE_UI_SCALE
			GetScreenWidth(), GetScreenHeight()
#else
			m_lWidth, m_lHeight
#endif
		);
	}
#endif

	void CWindowManager::SetMousePosition(long x, long y)
	{
		if (m_iHres==0)
			return;

		if (m_iVres==0)
			return;

#ifdef ENABLE_UI_SCALE
		// Map OS/resolution coords into logical UI space (physical / UIScale)
		m_lMouseX = GetScreenWidth() * x / m_iHres;
		m_lMouseY = GetScreenHeight() * y / m_iVres;
#else
		m_lMouseX = m_lWidth * x / m_iHres;
		m_lMouseY = m_lHeight * y / m_iVres;
#endif
	}

	void CWindowManager::GetMousePosition(long & rx, long & ry)
	{
		rx = m_lMouseX;
		ry = m_lMouseY;
	}

#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
	CWindow* CWindowManager::FindActiveWindow() const
	{
		return m_pActiveWindow;
	}
#endif

	void CWindowManager::RunMouseMove(long x, long y)
	{
		SetMousePosition(x, y);

#ifdef ENABLE_UI_DEBUGGER
		if (CUIDebugger::Instance().IsDebugger())
		{

			SetMousePosition(x, y);

			CUIDebugger::Instance().OnMouseMove(m_lMouseX, m_lMouseY);
			return;
		}
#endif

		if (IsAttaching())
		{
#ifdef ENABLE_UI_SCALE
			const long screenW = GetScreenWidth();
			const long screenH = GetScreenHeight();
			if (x > screenW)
				x = screenW;
			if (y > screenH)
				y = screenH;
#else
			if (x > m_lWidth)
				x = m_lWidth;
			if (y > m_lHeight)
				y = m_lHeight;
#endif
		}

		CWindow * pPointWindow = __PickWindow(m_lMouseX, m_lMouseY);

		if (g_bShowOverInWindowName)
		{
			if (pPointWindow)
			{
				static std::string strPickWindowName = "";
				if (0 != strPickWindowName.compare(pPointWindow->GetName()))
				{
					Tracef(" OverInWindowName [%s]\n", pPointWindow->GetName());
					strPickWindowName = pPointWindow->GetName();
				}
			}
		}

		if (m_pLeftCaptureWindow)
		{
			CWindow * pWin = m_pLeftCaptureWindow;

			if (pWin->IsFlag(CWindow::FLAG_MOVABLE))
			{
				long x = m_lMouseX - m_lDragX;
				long y = m_lMouseY - m_lDragY;
				if (pWin->HasParent())
				{
					x -= pWin->GetParent()->GetRect().left;
					y -= pWin->GetParent()->GetRect().top;
				}

				long lx, ly;
				pWin->GetPosition(&lx, &ly);
				if (pWin->IsFlag(CWindow::FLAG_RESTRICT_X))
				{
					x = lx;
				}
				if (pWin->IsFlag(CWindow::FLAG_RESTRICT_Y))
				{
					y = ly;
				}

				if (pWin->IsFlag(CWindow::FLAG_LIMIT))
				{
					RECT limitRect = pWin->GetLimitBias();

					limitRect.right =
#ifdef ENABLE_UI_SCALE
						GetScreenWidth()
#else
						m_lWidth
#endif
						- limitRect.right;
					limitRect.bottom =
#ifdef ENABLE_UI_SCALE
						GetScreenHeight()
#else
						m_lHeight
#endif
						- limitRect.bottom;

					if (x < limitRect.left)
						x = limitRect.left;
					else if (x + pWin->GetWidth() >= limitRect.right)
						x = limitRect.right - pWin->GetWidth();

					if (y < limitRect.top)
						y = limitRect.top;
					else if (y + pWin->GetHeight() >= limitRect.bottom)
						y = limitRect.bottom - pWin->GetHeight();
				}

				pWin->SetPosition(x, y);
				pWin->OnMoveWindow(x, y);
			}
			else if (m_pLeftCaptureWindow->IsFlag(CWindow::FLAG_DRAGABLE))
			{
				long x = m_lMouseX - m_lDragX;
				long y = m_lMouseY - m_lDragY;
				m_pLeftCaptureWindow->OnMouseDrag(x, y);
			}
		}

		if (m_pPointWindow != pPointWindow)
		{
#ifdef _DEBUG
			if (pPointWindow && pPointWindow->GetName())
				Tracenf("PointWindow: %s", pPointWindow->GetName());
#endif
			if (m_pPointWindow)
				m_pPointWindow->OnMouseOverOut();

			m_pPointWindow = pPointWindow;

			if (m_pPointWindow)
				m_pPointWindow->OnMouseOverIn();
		}

		if (m_pPointWindow)
		{
			m_pPointWindow->OnMouseOver();
		}
	}

	void CWindowManager::ClearMouseOver()
	{
		if (!m_pPointWindow)
			return;
		m_pPointWindow->OnMouseOverOut();
		m_pPointWindow = NULL;
	}

	void CWindowManager::RunMouseLeftButtonDown(long x, long y)
	{
		SetMousePosition(x, y);

#ifdef ENABLE_UI_SCALE_DEBUG
		{
			static DWORD s_lastLog = 0;
			const DWORD now = ELTimer_GetMSec();
			if (now - s_lastLog > 200)
			{
				s_lastLog = now;
				const char* pickName = (m_pPointWindow && m_pPointWindow->GetName()) ? m_pPointWindow->GetName() : "(none)";
				TraceError("[UIScale][Mouse] LDOWN raw=%ld,%ld logical=%ld,%ld hres=%d vres=%d physical=%ldx%ld scale=%.3f pick='%s'",
					x, y, m_lMouseX, m_lMouseY, m_iHres, m_iVres, m_lWidth, m_lHeight, m_fUIScale, pickName);
			}
		}
#endif

#ifdef ENABLE_UI_DEBUGGER
		if (CUIDebugger::Instance().IsDebugger())
		{

			SetMousePosition(x, y);


			CUIDebugger::Instance().OnMouseLeftButtonDown(m_lMouseX, m_lMouseY);
			return;
		}
#endif

		SetTopUIWindow();

		/////

		CWindow * pWin = GetPointWindow();

		if (!pWin)
			return;

		// Attach
		if (pWin->IsFlag(CWindow::FLAG_ATTACH))
			pWin = pWin->GetRoot();

		// Drag
		if (!pWin->IsFlag(CWindow::FLAG_NOT_CAPTURE))
			m_pLeftCaptureWindow = pWin;

		m_lDragX = m_lMouseX - pWin->GetRect().left;
		m_lDragY = m_lMouseY - pWin->GetRect().top;
		m_lPickedX = m_lMouseX;
		m_lPickedY = m_lMouseY;

		// Event
		pWin->OnMouseLeftButtonDown();
	}

	void CWindowManager::RunMouseLeftButtonUp(long x, long y)
	{
		SetMousePosition(x, y);

#ifdef ENABLE_UI_DEBUGGER
		if (CUIDebugger::Instance().IsDebugger())
		{

			SetMousePosition(x, y);

			CUIDebugger::Instance().OnMouseLeftButtonUp(m_lMouseX, m_lMouseY);
			return;
		}
#endif

		if (m_bOnceIgnoreMouseLeftButtonUpEventFlag)
		{
			m_bOnceIgnoreMouseLeftButtonUpEventFlag = FALSE;

			if (timeGetTime() < m_iIgnoreEndTime)
			{
				return;
			}
		}

		if (m_pLeftCaptureWindow)
		{
			if (m_pLeftCaptureWindow->OnMouseLeftButtonUp())
			{
				// NOTE : ���⼭ m_pLeftCaptureWindow�� NULL �� �� �ֽ��ϴ�!! - [levites]
				m_pLeftCaptureWindow = NULL;
				return;
			}
		}

		CWindow * pWin = GetPointWindow();
		if (pWin)
			pWin->OnMouseLeftButtonUp();

		m_pLeftCaptureWindow = NULL;
	}

	void CWindowManager::RunMouseLeftButtonDoubleClick(long x, long y)
	{
		SetMousePosition(x, y);

		CWindow * pWin = GetPointWindow();
		if (!pWin)
			return;

		pWin->OnMouseLeftButtonDoubleClick();
	}

	void CWindowManager::RunMouseRightButtonDown(long x, long y)
	{
		SetTopUIWindow();

		///////////////////////////////////////////////////////////////////////////////////////////

		SetMousePosition(x, y);
		CWindow * pWin = GetPointWindow();
		if (!pWin)
			return;

		// Attach
		if (pWin->IsFlag(CWindow::FLAG_ATTACH))
			pWin = pWin->GetRoot();

		// Drag
		if (!pWin->IsFlag(CWindow::FLAG_NOT_CAPTURE))
			m_pRightCaptureWindow = pWin;

		pWin->OnMouseRightButtonDown();
	}

	void CWindowManager::RunMouseRightButtonUp(long x, long y)
	{
		if (m_pRightCaptureWindow)
		{
			if (m_pRightCaptureWindow->OnMouseRightButtonUp())
			{
				m_pRightCaptureWindow = NULL;
				return;
			}
		}

		CWindow * pWin = GetPointWindow();
		if (pWin)
			pWin->OnMouseRightButtonUp();

		m_pRightCaptureWindow = NULL;
		DeattachIcon();
	}

	void CWindowManager::RunMouseRightButtonDoubleClick(long x, long y)
	{
		SetMousePosition(x, y);

		CWindow * pWin = GetPointWindow();
		if (pWin)
		{
			pWin->OnMouseRightButtonDoubleClick();
		}
	}

	void CWindowManager::RunMouseMiddleButtonDown(long x, long y)
	{
		SetMousePosition(x, y);

		CWindow * pWin = GetPointWindow();
		if (!pWin)
			return;

		m_pMiddleCaptureWindow = pWin;

		pWin->OnMouseMiddleButtonDown();
	}

	void CWindowManager::RunMouseMiddleButtonUp(long x, long y)
	{
		SetMousePosition(x, y);

		if (m_pMiddleCaptureWindow)
		{
			if (m_pMiddleCaptureWindow->OnMouseMiddleButtonUp())
			{
				m_pMiddleCaptureWindow = NULL;
				return;
			}
		}

		CWindow * pWin = GetPointWindow();
		if (!pWin)
			return;

		pWin->OnMouseMiddleButtonUp();
		m_pMiddleCaptureWindow = NULL;
	}

#ifdef ENABLE_MOUSEWHEEL_EVENT
	bool CWindowManager::RunMouseWheelScroll(long x, long y, short wDelta)
	{
		SetMousePosition(x, y);

#ifdef ENABLE_UI_DEBUGGER
		if (CUIDebugger::Instance().IsDebugger())
		{
			CUIDebugger::Instance().OnMouseMove(m_lMouseX, m_lMouseY);
			CUIDebugger::Instance().OnMouseWheel(wDelta);
			return true;
		}
#endif

		//SetMousePosition(x, y);
		CWindow* pWin = GetPointWindow();
		if (!pWin)
			return false;

		return pWin->OnMouseWheelScroll(wDelta) == TRUE;
	}
#endif

	// IME
	void CWindowManager::RunIMEUpdate()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnIMEUpdate();
			return;
		}

		if (!m_pActiveWindow)
			return;
		if (!m_pActiveWindow->IsRendering())
			return;

		m_pActiveWindow->OnIMEUpdate();
	}

	bool CWindowManager::RunMouseWheelEvent(long nLen)
	{
		CWindow* pWin = GetPointWindow();
		while (pWin)
		{
			if (pWin->OnMouseWheel(nLen))
				return true;
			pWin = pWin->GetParent();
		}

		pWin = GetPointWindow();
	    if (pWin)
	    {
	        if (pWin->IsRendering() || pWin->IsShow())
	        {
	            if (pWin->RunMouseWheelEvent(nLen))
	                return true;
	            else if (pWin->GetRoot()->RunMouseWheelEvent(nLen))
	                return true;
	        }
	    }
	    return false;
	}

	void CWindowManager::RunIMETabEvent()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnIMETabEvent();
			return;
		}
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsRendering())
		{
			if (m_pActiveWindow->OnIMETabEvent())
				return;
		}

		if (!m_pRootWindow->RunIMETabEvent())
		{
			if (!m_ActiveWindowList.empty())
			{
				CWindow * pWindow = *(m_ActiveWindowList.begin());
				ActivateWindow(pWindow);

				/////////////////////////////////////////////

				CWindow * pParentWindow = pWindow;
				CWindow * pCurrentWindow = pWindow->GetParent();

				DWORD dwMaxLoopCount = 20;
				for (DWORD i = 0; i < dwMaxLoopCount; ++i)
				{
					if (!pParentWindow)
						break;

					if (pParentWindow == m_LayerWindowMap["GAME"])
					{
						SetTop(pCurrentWindow);
						break;
					}

					pCurrentWindow = pParentWindow;
					pParentWindow = pCurrentWindow->GetParent();
				}
			}
		}
	}

	void CWindowManager::RunIMEReturnEvent()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnIMEReturnEvent();
			return;
		}
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsRendering())
		{
			if (m_pActiveWindow->OnIMEReturnEvent())
				return;
		}

		m_pRootWindow->RunIMEReturnEvent();
	}

	void CWindowManager::RunIMEKeyDown(int vkey)
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnKeyDown(vkey);
			return;
		}
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsRendering())
		{
			if (m_pActiveWindow->OnIMEKeyDownEvent(vkey))
				return;
		}

		// NOTE : ��ü�� ������ �ʰ� Activate�Ǿ��ִ� EditLine���� ������ �̺�Ʈ
	}

	void CWindowManager::RunChangeCodePage()
	{
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsRendering())
		{
			if (m_pActiveWindow->OnIMEChangeCodePage())
				return;
		}
	}
	void CWindowManager::RunOpenCandidate()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnIMEOpenCandidateListEvent();
			return;
		}
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsRendering())
		{
			if (m_pActiveWindow->OnIMEOpenCandidateListEvent())
				return;
		}
	}

	void CWindowManager::RunCloseCandidate()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnIMECloseCandidateListEvent();
			return;
		}
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsRendering())
		{
			if (m_pActiveWindow->OnIMECloseCandidateListEvent())
				return;
		}
	}

	void CWindowManager::RunOpenReading()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnIMEOpenReadingWndEvent();
			return;
		}
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsRendering())
		{
			if (m_pActiveWindow->OnIMEOpenReadingWndEvent())
				return;
		}
	}

	void CWindowManager::RunCloseReading()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnIMECloseReadingWndEvent();
			return;
		}
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsRendering())
		{
			if (m_pActiveWindow->OnIMECloseReadingWndEvent())
				return;
		}
	}
	// IME

	void CWindowManager::RunKeyDown(int vkey)
	{
#ifdef ENABLE_UI_DEBUGGER
		m_keyState[vkey] = true;
		if (UiDebugger_HandleHotkey(vkey, "RunKeyDown"))
			return;
		// LSHIFT = Enable Free Mode (allow windows outside parent bounds)
		if (vkey == DIK_LSHIFT && CUIDebugger::Instance().IsDebugger())
		{
			CUIDebugger::Instance().SetAllowChildrenOutsideParent(true);
		}
		// Z = Resize Height only (while held)
		if (vkey == DIK_Z && CUIDebugger::Instance().IsDebugger())
		{
			CUIDebugger::Instance().AddResizeAxis(CUIDebugger::RESIZE_HEIGHT);
		}
		// X = Resize Width only (while held)
		if (vkey == DIK_X && CUIDebugger::Instance().IsDebugger())
		{
			CUIDebugger::Instance().AddResizeAxis(CUIDebugger::RESIZE_WIDTH);
		}
		// 1 key = Resize by +5 pixels (when Z or X is held)
		if (vkey == DIK_1 && CUIDebugger::Instance().IsDebugger() && (m_keyState[DIK_Z] || m_keyState[DIK_X]))
		{
			CUIDebugger::Instance().ResizeByAmount(5);
			return;
		}
		// 2 key = Resize by +10 pixels (when Z or X is held)
		if (vkey == DIK_2 && CUIDebugger::Instance().IsDebugger() && (m_keyState[DIK_Z] || m_keyState[DIK_X]))
		{
			CUIDebugger::Instance().ResizeByAmount(10);
			return;
		}
		// 3 key = Resize by -5 pixels (when Z or X is held)
		if (vkey == DIK_3 && CUIDebugger::Instance().IsDebugger() && (m_keyState[DIK_Z] || m_keyState[DIK_X]))
		{
			CUIDebugger::Instance().ResizeByAmount(-5);
			return;
		}
		// 4 key = Resize by -10 pixels (when Z or X is held)
		if (vkey == DIK_4 && CUIDebugger::Instance().IsDebugger() && (m_keyState[DIK_Z] || m_keyState[DIK_X]))
		{
			CUIDebugger::Instance().ResizeByAmount(-10);
			return;
		}
#endif

		if (m_pLockWindow)
		{
			m_pLockWindow->OnKeyDown(vkey);
			m_KeyCaptureWindowMap.insert(std::make_pair(vkey, m_pLockWindow));
			return;
		}
		if (m_pActiveWindow)
		if (m_pActiveWindow->IsShow())
		{
			if (m_pActiveWindow->OnKeyDown(vkey))
			{
				m_KeyCaptureWindowMap.insert(std::make_pair(vkey, m_pActiveWindow));
				return;
			}
		}

		CWindow * pKeyCaptureWindow = m_pRootWindow->RunKeyDownEvent(vkey);
		if (pKeyCaptureWindow)
		if (m_ReserveDeleteWindowList.end() == std::find(m_ReserveDeleteWindowList.begin(), m_ReserveDeleteWindowList.end(), pKeyCaptureWindow))
		{
			m_KeyCaptureWindowMap.insert(TKeyCaptureWindowMap::value_type(vkey, pKeyCaptureWindow));
		}
	}

	void CWindowManager::RunKeyUp(int vkey)
	{
#ifdef ENABLE_UI_DEBUGGER
		m_keyState[vkey] = false;
		// LSHIFT = Disable Free Mode when released
		if (vkey == DIK_LSHIFT && CUIDebugger::Instance().IsDebugger())
		{
			CUIDebugger::Instance().SetAllowChildrenOutsideParent(false);
		}
		// Z = Stop resize height only
		if (vkey == DIK_Z && CUIDebugger::Instance().IsDebugger())
		{
			CUIDebugger::Instance().RemoveResizeAxis(CUIDebugger::RESIZE_HEIGHT);
		}
		// X = Stop resize width only
		if (vkey == DIK_X && CUIDebugger::Instance().IsDebugger())
		{
			CUIDebugger::Instance().RemoveResizeAxis(CUIDebugger::RESIZE_WIDTH);
		}
#endif

		TKeyCaptureWindowMap::iterator itor = m_KeyCaptureWindowMap.find(vkey);
		if (m_KeyCaptureWindowMap.end() != itor)
		{
			CWindow * pKeyCaptureWindow = itor->second;
			if (pKeyCaptureWindow)
				pKeyCaptureWindow->OnKeyUp(vkey);

			m_KeyCaptureWindowMap.erase(itor);
			return;
		}

		if (m_pLockWindow)
		{
			m_pLockWindow->OnKeyUp(vkey);
			return;
		}

		if (m_pActiveWindow)
		{
			if (m_pActiveWindow->OnKeyUp(vkey))
				return;
		}

		m_pRootWindow->RunKeyUpEvent(vkey);
	}

	void CWindowManager::RunPressEscapeKey()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnPressEscapeKey();
			return;
		}

		m_pRootWindow->RunPressEscapeKeyEvent();
	}

	void CWindowManager::RunPressExitKey()
	{
		if (m_pLockWindow)
		{
			m_pLockWindow->OnPressExitKey();
			return;
		}
		if (m_pActiveWindow)
		{
			if (m_pActiveWindow->OnPressExitKey())
				return;
		}

		m_pRootWindow->RunPressExitKeyEvent();
	}
}
