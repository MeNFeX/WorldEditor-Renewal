// WorldEditorView.cpp : implementation of the CWorldEditorView class
//

#include "StdAfx.h"
#include "WorldEditor.h"
#include "MainFrm.h"
#include "WorldEditorDoc.h"
#include "WorldEditorView.h"
#include "Dialog/DlgGoto.h"
#include "Util.h"
#include "WorldEditorPython.h"
#include "DataCtrl/ShadowRenderHelper.h"
#include "../EterLib/Camera.h"
#include "../EterLib/EditorFrameLog.h"
#include "../EterLib/ResourceManager.h"

#ifdef _DEBUG
	#define new DEBUG_NEW
	#undef THIS_FILE
	static char THIS_FILE[] = __FILE__;
#endif

/////////////////////////////////////////////////////////////////////////////
// CWorldEditorView

IMPLEMENT_DYNCREATE (CWorldEditorView, CView)

BEGIN_MESSAGE_MAP (CWorldEditorView, CView)
	//{{AFX_MSG_MAP(CWorldEditorView)
	ON_WM_MOUSEMOVE()
	ON_WM_LBUTTONDOWN()
	ON_WM_LBUTTONUP()
	ON_WM_MBUTTONDOWN()
	ON_WM_MBUTTONUP()
	ON_WM_RBUTTONDOWN()
	ON_WM_RBUTTONUP()
	ON_WM_KEYDOWN()
	ON_WM_KEYUP()
	ON_WM_MOUSEWHEEL()
	ON_WM_CREATE()
	ON_WM_SYSKEYDOWN()
	ON_WM_SYSKEYUP()
	ON_WM_SIZE()
	ON_WM_SETCURSOR()
	ON_WM_DROPFILES()
	//}}AFX_MSG_MAP
	// Standard printing commands
	ON_COMMAND (ID_FILE_PRINT, CView::OnFilePrint)
	ON_COMMAND (ID_FILE_PRINT_DIRECT, CView::OnFilePrint)
	ON_COMMAND (ID_FILE_PRINT_PREVIEW, CView::OnFilePrintPreview)
END_MESSAGE_MAP()

#define EDITOR_LOCAL_CAMERA		10
/////////////////////////////////////////////////////////////////////////////
// CWorldEditorView construction/destruction

CWorldEditorView::CWorldEditorView() : m_bInitialized (false), m_bRenderUI (false), m_bScreenshotPending (false), m_bScreenshotHover (false), m_bScreenshotSnip (false), m_bScreenshotDragging (false), m_bScreenshotCrop (false)
{
	m_kSnipAnchor.x = 0;
	m_kSnipAnchor.y = 0;
	SetRectEmpty (&m_kSnipRect);
	SetRectEmpty (&m_kScreenshotCrop);
	CCameraManager::Instance().AddCamera (EDITOR_LOCAL_CAMERA);
	m_pDlgPerspective = NULL;

	Unlock();
}

CWorldEditorView::~CWorldEditorView()
{
	if (m_pDlgPerspective)
	{
		delete m_pDlgPerspective;
		m_pDlgPerspective = NULL;
	}
}

int CWorldEditorView::OnCreate (LPCREATESTRUCT lpCreateStruct)
{
	if (CView::OnCreate (lpCreateStruct) == -1)
	{
		return -1;
	}

	m_pDlgPerspective = new CDlgPerspective;
	m_pDlgPerspective->Create (IDD_DIALOG_PERSPECTIVE, this);
	m_pDlgPerspective->SetWindowPos (NULL, 0, 0, 0, 0, TRUE);
	m_pDlgPerspective->SetFOV (CWorldEditorConfig::Instance().WindowFov());
	m_pDlgPerspective->SetNearDistance (50.0f);
	m_pDlgPerspective->SetFarDistance (30000.0f);
	DragAcceptFiles (TRUE);
	return 0;
}

void CWorldEditorView::OnDropFiles (HDROP hDropInfo)
{
	CMainFrame* pFrame = (CMainFrame*) AfxGetMainWnd();
	if (pFrame)
		pFrame->AcceptMapFolderDrop (hDropInfo);
}

BOOL CWorldEditorView::PreCreateWindow (CREATESTRUCT& cs)
{
	return CView::PreCreateWindow (cs);
}

void CWorldEditorView::Initialize()
{
	CResource * pResource = CResourceManager::Instance().GetTypeResourcePointer ("굴림체:15.fnt");
	CGraphicText * pText = static_cast<CGraphicText*> (pResource);

	CSceneBase::CreateUI();

	m_Screen.SetPositionCamera (0.0f, 0.0f, 0.0f, 5000.0f, 30.0f, 0.0f);
	D3DXVECTOR3 v3Target = CCameraManager::Instance().GetCurrentCamera()->GetTarget();
	v3Target.z += 100.0f;
	CCameraManager::Instance().GetCurrentCamera()->SetTarget (v3Target);

	UpdateFrustum();

	m_bInitialized = true;

	CWorldEditorDoc * pDoc = GetDocument();
	CSceneMap * pSceneMap = pDoc->GetSceneMap();
	pSceneMap->CreateEnvironment();
}

void CWorldEditorView::Lock()
{
	m_isLocked = true;
}

void CWorldEditorView::Unlock()
{
	m_isLocked = false;
}

bool CWorldEditorView::IsLocked()
{
	return m_isLocked;
}

/////////////////////////////////////////////////////////////////////////////
// CWorldEditorView drawing

void CWorldEditorView::OnDraw (CDC* pDC)
{
	CWorldEditorDoc* pDoc = GetDocument();
	ASSERT_VALID (pDoc);
}

/////////////////////////////////////////////////////////////////////////////
// CWorldEditorView printing

BOOL CWorldEditorView::OnPreparePrinting (CPrintInfo* pInfo)
{
	// default preparation
	return DoPreparePrinting (pInfo);
}

void CWorldEditorView::OnBeginPrinting (CDC* /*pDC*/, CPrintInfo* /*pInfo*/)
{
}

void CWorldEditorView::OnEndPrinting (CDC* /*pDC*/, CPrintInfo* /*pInfo*/)
{
}

/////////////////////////////////////////////////////////////////////////////
// CWorldEditorView diagnostics

#ifdef _DEBUG
void CWorldEditorView::AssertValid()const
{
	CView::AssertValid();
}

void CWorldEditorView::Dump (CDumpContext& dc)const
{
	CView::Dump (dc);
}

CWorldEditorDoc* CWorldEditorView::GetDocument()// non-debug version is inline
{
	ASSERT (m_pDocument->IsKindOf (RUNTIME_CLASS (CWorldEditorDoc)));
	return (CWorldEditorDoc*)m_pDocument;
}
#endif //_DEBUG

/////////////////////////////////////////////////////////////////////////////
// CWorldEditorView normal functions

void CWorldEditorView::TogglePerspectiveDialog()
{
	m_pDlgPerspective->ShowWindow (!m_pDlgPerspective->IsWindowVisible());
}
BOOL CWorldEditorView::isShowingPerspectiveDialog()
{
	return m_pDlgPerspective->IsWindowVisible();
}

void CWorldEditorView::GetMouseLocalPosition (POINT point, float* px, float* py)
{
	CCamera * pOriginalCamera = CCameraManager::Instance().GetCurrentCamera();
	CCameraManager::Instance().SetCurrentCamera (EDITOR_LOCAL_CAMERA);

	D3DXMATRIX matIdentity;
	D3DXMatrixIdentity (&matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_PROJECTION, &matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_VIEW, &matIdentity);

	CRect Rect;
	GetWindowRect (&Rect);
	m_Screen.SetPerspective (m_pDlgPerspective->GetFOV(), float (Rect.Width()) / float (Rect.Height()), 50.0f, m_ViewportManager.GetFrustumFarDistance());
	m_Screen.SetAroundCamera (pOriginalCamera->GetDistance(), pOriginalCamera->GetPitch(), pOriginalCamera->GetRoll(), 50.0f);

	m_Screen.SetCursorPosition (point.x, point.y, Rect.Width(), Rect.Height());
	m_Screen.GetCursorXYPosition (px, py);

	STATEMANAGER.RestoreTransform (D3DTS_VIEW);
	STATEMANAGER.RestoreTransform (D3DTS_PROJECTION);

	CCameraManager::Instance().ResetToPreviousCamera();
}

/////////////////////////////////////////////////////////////////////////////////////////
// Camera Start
void CWorldEditorView::UpdateCursorPosition (int ix, int iy)
{
	CRect Rect;
	GetWindowRect (&Rect);
	m_Screen.SetCursorPosition (ix, iy, Rect.Width(), Rect.Height());
}

void CWorldEditorView::UpdateFrustum()
{
	m_pDlgPerspective->SetNearDistance (m_ViewportManager.GetFrustumNearDistance());
	m_pDlgPerspective->SetFarDistance (m_ViewportManager.GetFrustumFarDistance());

	CRect Rect;
	GetWindowRect (&Rect);

	float fFOV = m_pDlgPerspective->GetFOV();
	float fAspect = float (Rect.Width()) / float (Rect.Height());
	float fNearDistance = m_ViewportManager.GetFrustumNearDistance();
	float fFarDistance = m_ViewportManager.GetFrustumFarDistance();

	m_Screen.SetPerspective (fFOV, fAspect, fNearDistance, fFarDistance);
	m_Screen.UpdateViewMatrix();
}

void CWorldEditorView::UpdateTargetPosition (float fx, float fy)
{
	CWorldEditorDoc* pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->MovePosition (fx, fy);
	UpdateFrustum();
}
// Camera End
/////////////////////////////////////////////////////////////////////////////////////////

/////////////////////////////////////////////////////////////////////////////////////////
// ETC
void CWorldEditorView::ToggleInfoBoxVisibleState()
{
	m_bRenderUI = m_bRenderUI ? false : true;
}
BOOL CWorldEditorView::IsInfoBoxVisible()
{
	return m_bRenderUI;
}
// ETC
/////////////////////////////////////////////////////////////////////////////////////////

/////////////////////////////////////////////////////////////////////////////////////////
// Input Process Start
/*
	CWorldEditorDoc* pDoc = GetDocument();
 	CWorldEditorDoc::TSceneIterator itor;
	if (pDoc->CreateSceneIterator(itor))
		do
		{
			(*itor)->KeyUp(iChar);
		}
		while(pDoc->NextSceneIterator(itor));
*/
void CWorldEditorView::RunKeyDown (int iChar)
{
	if (iChar == VK_F5)
	{
		if (!CWorldEditorConfig::Instance().EnablePython())
			Tracef ("Python disabled.\n");
		else if (!RunWorldEditorPython())
			Tracef ("Python failed to be loaded.\n");
	}
	CWorldEditorDoc * pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->KeyDown (iChar);
}
void CWorldEditorView::RunKeyUp (int iChar)
{
	CWorldEditorDoc * pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->KeyUp (iChar);
}
void CWorldEditorView::RunMouseMove (LONG x, LONG y)
{
	UpdateFrustum();

	CWorldEditorDoc * pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->MouseMove (x, y);
}
void CWorldEditorView::RunLButtonDown (UINT nFlags, CPoint point)
{
	UpdateFrustum();

	CWorldEditorDoc * pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->LButtonDown (nFlags, point);
}
void CWorldEditorView::RunLButtonUp()
{
	UpdateFrustum();

	CWorldEditorDoc * pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->LButtonUp();
}
void CWorldEditorView::RunRButtonDown()
{
	UpdateFrustum();

	CWorldEditorDoc * pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->RButtonDown();
}
void CWorldEditorView::RunRButtonUp()
{
	UpdateFrustum();

	CWorldEditorDoc * pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->RButtonUp();
}
BOOL CWorldEditorView::RunMouseWheel (short zDelta)
{
	UpdateFrustum();

	CWorldEditorDoc * pDoc = GetDocument();
	CSceneBase * pScene = pDoc->GetActiveScene();
	return pScene->MouseWheel (zDelta);
}
// Input Process End
/////////////////////////////////////////////////////////////////////////////////////////

/////////////////////////////////////////////////////////////////////////////
// CWorldEditorView message handlers

void CWorldEditorView::OnSize (UINT nType, int cx, int cy)
{
	if (!m_bInitialized)
	{
		CView::OnSize (nType, cx, cy);
		return;
	}

	if (SIZE_MAXIMIZED == nType || SIZE_RESTORED == nType)
	{
		m_Screen.SetViewport (0, 0, cx, cy, 0.0f, 1.0f);
		//////////////////////////////////////////////////////////////////////////
		CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
		CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
		CGraphicDevice & rDevice = pApplication->GetGraphicDevice();

		pMapManagerAccessor->DestroyShadowTexture();
		rDevice.ResizeBackBuffer (cx, cy);
		pMapManagerAccessor->RecreateShadowTexture();
		//////////////////////////////////////////////////////////////////////////
	}

	UpdateFrustum();
	CView::OnSize (nType, cx, cy);
}

// Keyboard
void CWorldEditorView::OnKeyDown (UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (nChar == VK_ESCAPE && m_bScreenshotSnip)
	{
		CancelScreenshotSnip();
		return;
	}

	switch (nChar)
	{
		case 0x47: // G
		{
			if ((nFlags & 0x4000) == 0)
			{
				CWorldEditorDoc * pDoc = GetDocument();
				CMainFrame * pFrame = (CMainFrame *) AfxGetMainWnd();
				if (pDoc && pFrame && pDoc->GetActiveMode() == ID_VIEW_OBJECT)
					pFrame->ToggleObjectGuides();
				else
				{
					CDlgGoto DlgGoto;
					DlgGoto.DoModal();
				}
			}
		}
		break;

		case VK_CONTROL:
			m_ViewportManager.ControlKeyDown();
			m_isControlKey = TRUE;
			break;

		case VK_F11: // F12로 하면 이상한 에러가 나더군요. 그래서 F11로 수정 - 동현
		{
			m_bRenderUI = !m_bRenderUI;
		}
		break;

		case VK_F4:
		{
			CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
			CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
			pMapManagerAccessor->ToggleWireframe();
		}
		break;

		case 0xDB: // '['
		{
			CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
			CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

			if (pMapManagerAccessor->GetBrushSize() != 0)
			{
				pMapManagerAccessor->SetBrushSize (pMapManagerAccessor->GetBrushSize() - 1);
			}

			CMainFrame * pFrame = (CMainFrame*) AfxGetMainWnd();
			pFrame->UpdateMapControlBar();
		}
		break;

		case 0xDD: // ']'
		{
			CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
			CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
			pMapManagerAccessor->SetBrushSize (pMapManagerAccessor->GetBrushSize() + 1);

			CMainFrame * pFrame = (CMainFrame*) AfxGetMainWnd();
			pFrame->UpdateMapControlBar();
		}
		break;
		case 0xBA: // ';'
		{
			CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
			CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

			if (pMapManagerAccessor->GetBrushSizeY() != 0)
			{
				pMapManagerAccessor->SetBrushSizeY (pMapManagerAccessor->GetBrushSizeY() - 1);
			}

			CMainFrame * pFrame = (CMainFrame*) AfxGetMainWnd();
			pFrame->UpdateMapControlBar();
		}
		break;

		case 0xDE: // '''
		{
			CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
			CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
			pMapManagerAccessor->SetBrushSizeY (pMapManagerAccessor->GetBrushSizeY() + 1);

			CMainFrame * pFrame = (CMainFrame*) AfxGetMainWnd();
			pFrame->UpdateMapControlBar();
		}
		break;
	}

	RunKeyDown (nChar);
	CView::OnKeyDown (nChar, nRepCnt, nFlags);
	Invalidate (false);
}
void CWorldEditorView::OnKeyUp (UINT nChar, UINT nRepCnt, UINT nFlags)
{
	switch (nChar)
	{
		case VK_CONTROL:
			m_ViewportManager.ControlKeyUp();
			m_isControlKey = FALSE;
			break;
	}

	RunKeyUp (nChar);
	CView::OnKeyUp (nChar, nRepCnt, nFlags);
	Invalidate (false);
}

void CWorldEditorView::OnSysKeyDown (UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (18 == nChar)	// ALT 키
	{
		//m_ViewportManager.ModeButtonDown();
	}

	CView::OnSysKeyDown (nChar, nRepCnt, nFlags);
}

void CWorldEditorView::OnSysKeyUp (UINT nChar, UINT nRepCnt, UINT nFlags)
{
	if (18 == nChar)
	{
		m_ViewportManager.ModeButtonUp();
	}

	CView::OnSysKeyUp (nChar, nRepCnt, nFlags);
}

// Movement
void CWorldEditorView::OnMouseMove (UINT nFlags, CPoint point)
{
	if (m_bScreenshotSnip)
	{
		if (m_bScreenshotDragging)
		{
			m_kSnipRect.left = m_kSnipAnchor.x;
			m_kSnipRect.top = m_kSnipAnchor.y;
			m_kSnipRect.right = point.x;
			m_kSnipRect.bottom = point.y;
		}
		SetCursor (LoadCursor (nullptr, IDC_CROSS));
		return;
	}

	m_bScreenshotHover = HitScreenshotButton (point);
	m_ViewportManager.MouseMove (point);

	RunMouseMove (point.x, point.y);
	UpdateCursorPosition (point.x, point.y);

	if (m_ViewportManager.isTranslationMode())
	{
		float fx, fy;
		GetMouseLocalPosition (point, &fx, &fy);

		float xMove, yMove;
		m_ViewportManager.MoveMousePosition (fx, fy, xMove, yMove);

		if (GetAsyncKeyState (VK_LSHIFT) & 0x8000)
		{
			xMove *= 5.0f;
			yMove *= 5.0f;
		}

		xMove = fMAX (xMove, -5000.0f);
		yMove = fMAX (yMove, -5000.0f);
		xMove = fMIN (xMove, +5000.0f);
		yMove = fMIN (yMove, +5000.0f);

		UpdateTargetPosition (xMove, yMove);
	}
	CView::OnMouseMove (nFlags, point);
	Invalidate (false);
}

// Left Button
void CWorldEditorView::OnLButtonDown (UINT nFlags, CPoint point)
{
	if (m_bScreenshotSnip)
	{
		m_bScreenshotDragging = true;
		m_kSnipAnchor.x = point.x;
		m_kSnipAnchor.y = point.y;
		m_kSnipRect.left = point.x;
		m_kSnipRect.top = point.y;
		m_kSnipRect.right = point.x;
		m_kSnipRect.bottom = point.y;
		SetCapture();
		return;
	}

	if (HitScreenshotButton (point))
	{
		BeginScreenshotSnip();
		return;
	}

	RunLButtonDown (nFlags, point);
	m_ViewportManager.LeftButtonDown (point);
	CView::OnLButtonDown (nFlags, point);
	SetCapture();
	Invalidate (false);
}
void CWorldEditorView::OnLButtonUp (UINT nFlags, CPoint point)
{
	if (m_bScreenshotSnip)
	{
		if (!m_bScreenshotDragging)
			return;

		m_bScreenshotDragging = false;
		m_kSnipRect.right = point.x;
		m_kSnipRect.bottom = point.y;
		if (GetCapture() == this)
			ReleaseCapture();

		RECT kRect = m_kSnipRect;
		if (kRect.left > kRect.right)
		{
			const LONG lSwap = kRect.left;
			kRect.left = kRect.right;
			kRect.right = lSwap;
		}
		if (kRect.top > kRect.bottom)
		{
			const LONG lSwap = kRect.top;
			kRect.top = kRect.bottom;
			kRect.bottom = lSwap;
		}

		CRect kClient;
		GetClientRect (&kClient);
		if (kRect.left < kClient.left)
			kRect.left = kClient.left;
		if (kRect.top < kClient.top)
			kRect.top = kClient.top;
		if (kRect.right > kClient.right)
			kRect.right = kClient.right;
		if (kRect.bottom > kClient.bottom)
			kRect.bottom = kClient.bottom;

		if (kRect.right - kRect.left >= 8 && kRect.bottom - kRect.top >= 8)
			FinishScreenshotSnip (kRect);
		return;
	}

	RunLButtonUp();
	m_ViewportManager.LeftButtonUp (point);
	CView::OnLButtonUp (nFlags, point);
	ReleaseCapture();
	Invalidate (false);
}

// Middle Button
void CWorldEditorView::OnMButtonDown (UINT nFlags, CPoint point)
{
	if (m_bScreenshotSnip)
		return;

	m_ViewportManager.MiddleButtonDown (point);

	if (m_ViewportManager.isTranslationMode())
	{
		float fx, fy;
		GetMouseLocalPosition (point, &fx, &fy);

		m_ViewportManager.TranslateStart (fx, fy);
	}

	CView::OnMButtonDown (nFlags, point);
	SetCapture();
	Invalidate (false);
}
void CWorldEditorView::OnMButtonUp (UINT nFlags, CPoint point)
{
	m_ViewportManager.MiddleButtonUp (point);
	CView::OnMButtonUp (nFlags, point);
	ReleaseCapture();
	Invalidate (false);
}
BOOL CWorldEditorView::OnMouseWheel (UINT nFlags, short zDelta, CPoint pt)
{
	if (m_bScreenshotSnip)
		return TRUE;

	if (!RunMouseWheel (zDelta))
	{
		m_ViewportManager.MouseWheel (float (zDelta));
	}

	Invalidate (false);
	return CView::OnMouseWheel (nFlags, zDelta, pt);
}

// Right Button
void CWorldEditorView::OnRButtonDown (UINT nFlags, CPoint point)
{
	if (m_bScreenshotSnip)
	{
		CancelScreenshotSnip();
		return;
	}

	RunRButtonDown();
	m_ViewportManager.RightButtonDown (point);
	CView::OnRButtonDown (nFlags, point);
	SetCapture();
	Invalidate (false);
}
void CWorldEditorView::OnRButtonUp (UINT nFlags, CPoint point)
{
	RunRButtonUp();
	m_ViewportManager.RightButtonUp (point);
	CView::OnRButtonUp (nFlags, point);
	ReleaseCapture();
	Invalidate (false);

}

BOOL CWorldEditorView::OnSetCursor (CWnd* pWnd, UINT nHitTest, UINT message)
{
	if (m_bScreenshotSnip)
	{
		SetCursor (LoadCursor (nullptr, IDC_CROSS));
		return TRUE;
	}

	CPoint kPoint;
	GetCursorPos (&kPoint);
	ScreenToClient (&kPoint);
	if (HitScreenshotButton (kPoint))
	{
		SetCursor (LoadCursor (nullptr, IDC_HAND));
		return TRUE;
	}

	return CView::OnSetCursor (pWnd, nHitTest, message);
}

void CWorldEditorView::SetEditorFov (float fFov)
{
	if (m_pDlgPerspective)
	{
		m_pDlgPerspective->SetFOV (fFov);
	}
}

void CWorldEditorView::SetEditorFarClip (float fFar)
{
	if (m_pDlgPerspective)
	{
		m_pDlgPerspective->SetFarDistance (fFar);
	}
}

void CWorldEditorView::ResetDefaultPerspective()
{
	SetEditorFov (CWorldEditorConfig::Instance().WindowFov());
	if (m_pDlgPerspective)
	{
		m_pDlgPerspective->SetNearDistance (50.0f);
		m_pDlgPerspective->SetFarDistance (30000.0f);
	}

	CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();
	const D3DXVECTOR3 v3Target = pCamera->GetTarget();
	const D3DXVECTOR3 v3Eye (v3Target.x, v3Target.y - 1500.0f, v3Target.z + 1200.0f);
	pCamera->SetViewParams (v3Eye, v3Target, D3DXVECTOR3 (0.0f, 0.0f, 1.0f));
}

namespace
{
	struct SScreenshotButton
	{
		int x;
		int y;
		int w;
		int h;
		bool bTextReady;
		CGraphicTextInstance kText;

		SScreenshotButton()
			: x (8)
			, y (8)
			, w (128)
			, h (26)
			, bTextReady (false)
		{
		}
	};

	SScreenshotButton & ScreenshotButton()
	{
		static SScreenshotButton s_kButton;
		return s_kButton;
	}

	void EnsureScreenshotButtonText()
	{
		SScreenshotButton & kButton = ScreenshotButton();
		if (kButton.bTextReady)
			return;

		const char szFont[] = { '\xb1', '\xbc', '\xb8', '\xb2', '\xc3', '\xbc', ':', '1', '5', '.', 'f', 'n', 't', 0 };
		CResource * pResource = CResourceManager::Instance().GetTypeResourcePointer (szFont);
		CGraphicText * pText = static_cast<CGraphicText*> (pResource);
		if (!pText)
			return;

		kButton.kText.SetTextPointer (pText);
		kButton.kText.SetValue ("Screenshot");
		kButton.kText.SetColor (1.0f, 1.0f, 1.0f, 1.0f);
		kButton.kText.Update();

		int iWidth = 0;
		int iHeight = 0;
		kButton.kText.GetTextSize (&iWidth, &iHeight);
		if (iWidth > 0)
			kButton.w = iWidth + 22;
		if (iHeight > 0)
			kButton.h = iHeight + 10;
		kButton.bTextReady = true;
	}
}

bool CWorldEditorView::HitScreenshotButton (CPoint point)
{
	CWorldEditorDoc * pDoc = GetDocument();
	if (!pDoc || pDoc->GetActiveMode() != ID_VIEW_OBJECT)
		return false;

	EnsureScreenshotButtonText();
	const SScreenshotButton & kButton = ScreenshotButton();
	return point.x >= kButton.x && point.y >= kButton.y && point.x < kButton.x + kButton.w && point.y < kButton.y + kButton.h;
}

void CWorldEditorView::DrawScreenshotButton()
{
	CWorldEditorDoc * pDoc = GetDocument();
	if (!pDoc || pDoc->GetActiveMode() != ID_VIEW_OBJECT)
		return;

	EnsureScreenshotButtonText();
	SScreenshotButton & kButton = ScreenshotButton();

	D3DXMATRIX matIdentity;
	D3DXMatrixIdentity (&matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_PROJECTION, &matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_VIEW, &matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_WORLD, &matIdentity);
	STATEMANAGER.SaveRenderState (D3DRS_ALPHABLENDENABLE, TRUE);
	STATEMANAGER.SetRenderState (D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	STATEMANAGER.SetRenderState (D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	STATEMANAGER.SaveRenderState (D3DRS_ZENABLE, FALSE);

	CRect kRect;
	GetClientRect (&kRect);
	m_Screen.SetOrtho2D ((float) kRect.Width(), (float) kRect.Height(), 400.0f);
	if (m_bScreenshotHover)
		m_Screen.SetDiffuseColor (0.28f, 0.28f, 0.28f, 0.94f);
	else
		m_Screen.SetDiffuseColor (0.12f, 0.12f, 0.12f, 0.92f);
	m_Screen.RenderBar2d ((float) kButton.x, (float) kButton.y, (float) (kButton.x + kButton.w), (float) (kButton.y + kButton.h));

	if (kButton.bTextReady)
	{
		int iWidth = 0;
		int iHeight = 0;
		kButton.kText.GetTextSize (&iWidth, &iHeight);
		kButton.kText.SetPosition ((float) kButton.x + (kButton.w - iWidth) * 0.5f, (float) kButton.y + (kButton.h - iHeight) * 0.5f);
		kButton.kText.Update();
		kButton.kText.Render();
	}

	STATEMANAGER.RestoreRenderState (D3DRS_ZENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ALPHABLENDENABLE);
	STATEMANAGER.RestoreTransform (D3DTS_WORLD);
	STATEMANAGER.RestoreTransform (D3DTS_VIEW);
	STATEMANAGER.RestoreTransform (D3DTS_PROJECTION);
}


void CWorldEditorView::BeginScreenshotSnip()
{
	CWorldEditorDoc * pDoc = GetDocument();
	if (!pDoc || pDoc->GetActiveMode() != ID_VIEW_OBJECT || !pDoc->GetSceneObject()->isModelData())
	{
		LogBox ("Load a GR2 first.", "Screenshot");
		return;
	}

	m_bScreenshotSnip = true;
	m_bScreenshotDragging = false;
	m_bScreenshotCrop = false;
	SetRectEmpty (&m_kSnipRect);
	SetFocus();
}

void CWorldEditorView::CancelScreenshotSnip()
{
	m_bScreenshotSnip = false;
	m_bScreenshotDragging = false;
	if (GetCapture() == this)
		ReleaseCapture();
}

void CWorldEditorView::FinishScreenshotSnip (const RECT & kRect)
{
	m_bScreenshotSnip = false;
	m_bScreenshotDragging = false;
	if (GetCapture() == this)
		ReleaseCapture();

	m_kScreenshotCrop = kRect;
	m_bScreenshotCrop = true;
	RequestModelScreenshot();
	if (!m_bScreenshotPending)
		m_bScreenshotCrop = false;
}

void CWorldEditorView::DrawScreenshotSnip()
{
	if (!m_bScreenshotSnip)
		return;

	CWorldEditorDoc * pDoc = GetDocument();
	if (!pDoc || pDoc->GetActiveMode() != ID_VIEW_OBJECT)
		return;

	CRect kClient;
	GetClientRect (&kClient);
	if (kClient.Width() < 1 || kClient.Height() < 1)
		return;

	D3DXMATRIX matIdentity;
	D3DXMatrixIdentity (&matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_PROJECTION, &matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_VIEW, &matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_WORLD, &matIdentity);
	STATEMANAGER.SaveRenderState (D3DRS_ALPHABLENDENABLE, TRUE);
	STATEMANAGER.SetRenderState (D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	STATEMANAGER.SetRenderState (D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	STATEMANAGER.SaveRenderState (D3DRS_ZENABLE, FALSE);

	m_Screen.SetOrtho2D ((float) kClient.Width(), (float) kClient.Height(), 400.0f);
	m_Screen.SetDiffuseColor (0.0f, 0.0f, 0.0f, 0.45f);

	RECT kRect = m_kSnipRect;
	if (kRect.left > kRect.right)
	{
		const LONG lSwap = kRect.left;
		kRect.left = kRect.right;
		kRect.right = lSwap;
	}
	if (kRect.top > kRect.bottom)
	{
		const LONG lSwap = kRect.top;
		kRect.top = kRect.bottom;
		kRect.bottom = lSwap;
	}

	const bool bBox = m_bScreenshotDragging && (kRect.right - kRect.left) >= 1 && (kRect.bottom - kRect.top) >= 1;
	const float fWidth = (float) kClient.Width();
	const float fHeight = (float) kClient.Height();
	if (!bBox)
		m_Screen.RenderBar2d (0.0f, 0.0f, fWidth, fHeight);
	else
	{
		m_Screen.RenderBar2d (0.0f, 0.0f, fWidth, (float) kRect.top);
		m_Screen.RenderBar2d (0.0f, (float) kRect.top, (float) kRect.left, (float) kRect.bottom);
		m_Screen.RenderBar2d ((float) kRect.right, (float) kRect.top, fWidth, (float) kRect.bottom);
		m_Screen.RenderBar2d (0.0f, (float) kRect.bottom, fWidth, fHeight);

		m_Screen.SetDiffuseColor (1.0f, 1.0f, 1.0f, 0.95f);
		m_Screen.RenderBar2d ((float) kRect.left, (float) kRect.top, (float) kRect.right, (float) kRect.top + 2.0f);
		m_Screen.RenderBar2d ((float) kRect.left, (float) kRect.bottom - 2.0f, (float) kRect.right, (float) kRect.bottom);
		m_Screen.RenderBar2d ((float) kRect.left, (float) kRect.top, (float) kRect.left + 2.0f, (float) kRect.bottom);
		m_Screen.RenderBar2d ((float) kRect.right - 2.0f, (float) kRect.top, (float) kRect.right, (float) kRect.bottom);
	}

	static CGraphicTextInstance s_kHint;
	static bool s_bHintReady = false;
	if (!s_bHintReady)
	{
		const char szFont[] = { '\xb1', '\xbc', '\xb8', '\xb2', '\xc3', '\xbc', ':', '1', '5', '.', 'f', 'n', 't', 0 };
		CResource * pResource = CResourceManager::Instance().GetTypeResourcePointer (szFont);
		CGraphicText * pText = static_cast<CGraphicText *> (pResource);
		if (pText)
		{
			s_kHint.SetTextPointer (pText);
			s_kHint.SetValue ("Drag the area. Right click or Esc cancels.");
			s_kHint.SetColor (1.0f, 1.0f, 1.0f, 1.0f);
			s_kHint.Update();
			s_bHintReady = true;
		}
	}
	if (s_bHintReady)
	{
		int iTextWidth = 0;
		int iTextHeight = 0;
		s_kHint.GetTextSize (&iTextWidth, &iTextHeight);
		s_kHint.SetPosition ((fWidth - iTextWidth) * 0.5f, 36.0f);
		s_kHint.Update();
		s_kHint.Render();
	}

	STATEMANAGER.RestoreRenderState (D3DRS_ZENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ALPHABLENDENABLE);
	STATEMANAGER.RestoreTransform (D3DTS_WORLD);
	STATEMANAGER.RestoreTransform (D3DTS_VIEW);
	STATEMANAGER.RestoreTransform (D3DTS_PROJECTION);
}

void CWorldEditorView::RequestModelScreenshot()
{
	CWorldEditorDoc * pDoc = GetDocument();
	if (!pDoc || !pDoc->GetSceneObject()->isModelData())
	{
		LogBox ("Load a GR2 first.", "Screenshot");
		return;
	}

	char szName[MAX_PATH];
	char szDir[MAX_PATH];
	szName[0] = 0;
	szDir[0] = 0;
	strncpy (szName, "screenshot.png", MAX_PATH - 1);
	szName[MAX_PATH - 1] = 0;

	const char * c_szModel = pDoc->GetObjectData()->GetModelFileName();
	if (c_szModel && c_szModel[0])
	{
		const char * pSlash = strrchr (c_szModel, '\\');
		if (!pSlash)
			pSlash = strrchr (c_szModel, '/');
		if (pSlash)
		{
			size_t nDir = (size_t) (pSlash - c_szModel);
			if (nDir >= MAX_PATH)
				nDir = MAX_PATH - 1;
			memcpy (szDir, c_szModel, nDir);
			szDir[nDir] = 0;

			const char * pDot = strrchr (pSlash + 1, '.');
			const size_t nBase = pDot ? (size_t) (pDot - (pSlash + 1)) : strlen (pSlash + 1);
			if (nBase > 0 && nBase + 5 < MAX_PATH)
			{
				memcpy (szName, pSlash + 1, nBase);
				memcpy (szName + nBase, ".png", 5);
			}
		}
	}

	CFileDialog kDialog (FALSE, "png", szName, OFN_OVERWRITEPROMPT | OFN_NOCHANGEDIR | OFN_ENABLESIZING | OFN_HIDEREADONLY, "PNG (*.png)|*.png|All Files (*.*)|*.*||", this);
	if (szDir[0])
		kDialog.m_ofn.lpstrInitialDir = szDir;
	if (kDialog.DoModal() != IDOK)
		return;

	CString strPath = kDialog.GetPathName();
	m_strScreenshotPath = (LPCSTR) strPath;
	m_bScreenshotPending = true;
}

void CWorldEditorView::Process()
{
	EditorFrameBegin();
	if (IsLocked())
	{
		EditorFrameMark ("locked");
		EditorFrameEnd();
		return;
	}

	CTimer::Instance().Advance();
	//////////////////////////////////////////////////////////////////////////////

	CWorldEditorDoc * pDoc = GetDocument();
	ASSERT_VALID (pDoc);

	CResourceManager::Instance().Update();
	EditorFrameMark ("resource");

	UpdateFrustum();
	EditorFrameMark ("frustum");

	CSceneBase * pScene = pDoc->GetActiveScene();
	pScene->Update();
	EditorFrameMark ("scene.update");

	if (m_bScreenshotSnip && pDoc->GetActiveMode() != ID_VIEW_OBJECT)
		CancelScreenshotSnip();

	if (m_bScreenshotPending && pDoc->GetActiveMode() == ID_VIEW_OBJECT)
	{
		m_bScreenshotPending = false;
		int iLeft = -1;
		int iTop = -1;
		int iRight = -1;
		int iBottom = -1;
		if (m_bScreenshotCrop)
		{
			iLeft = m_kScreenshotCrop.left;
			iTop = m_kScreenshotCrop.top;
			iRight = m_kScreenshotCrop.right;
			iBottom = m_kScreenshotCrop.bottom;
			m_bScreenshotCrop = false;
		}
		if (!m_strScreenshotPath.empty() && !pDoc->GetSceneObject()->SaveTransparentScreenshot (m_strScreenshotPath.c_str(), iLeft, iTop, iRight, iBottom))
			LogBox ("The screenshot could not be saved.", "Screenshot");
	}

	m_Screen.Begin();
	EditorFrameMark ("begin");

	pScene->Render (true);

	if (m_bRenderUI)
	{
		///////////////////////////////////////////////////////////////////////////////////////////////
		D3DXMATRIX matIdentity;
		D3DXMatrixIdentity (&matIdentity);
		STATEMANAGER.SaveTransform (D3DTS_PROJECTION, &matIdentity);
		STATEMANAGER.SaveTransform (D3DTS_VIEW, &matIdentity);
		STATEMANAGER.SetTransform (D3DTS_WORLD, &matIdentity);
		STATEMANAGER.SaveRenderState (D3DRS_ALPHABLENDENABLE, TRUE);
		STATEMANAGER.SetRenderState (D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		STATEMANAGER.SetRenderState (D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

		CRect Rect;
		GetClientRect (&Rect);
		m_Screen.SetOrtho2D (Rect.Width(), Rect.Height(), 400.0f);
		m_Screen.SetDiffuseColor (1.0f, 1.0f, 1.0f, 1.0f);

		pScene->RenderUI();

		STATEMANAGER.RestoreRenderState (D3DRS_ALPHABLENDENABLE);
		STATEMANAGER.RestoreTransform (D3DTS_VIEW);
		STATEMANAGER.RestoreTransform (D3DTS_PROJECTION);
	}
	EditorFrameMark ("scene.render");
	DrawScreenshotButton();
	DrawScreenshotSnip();

	///////////////////////////////////////////////////////////////////////////////////////////////
	m_Screen.End();
	EditorFrameMark ("end");
	m_Screen.Show (NULL, GetSafeHwnd());
	EditorFrameMark ("present");

	m_Screen.ResetFaceCount();

	static LARGE_INTEGER s_freq = {};
	static LARGE_INTEGER s_prev = {};
	if (s_freq.QuadPart == 0)
		QueryPerformanceFrequency (&s_freq);
	LARGE_INTEGER now;
	QueryPerformanceCounter (&now);
	if (s_prev.QuadPart != 0 && s_freq.QuadPart != 0)
	{
		const float fFrameMs = (float) ((double) (now.QuadPart - s_prev.QuadPart) * 1000.0 / (double) s_freq.QuadPart);
		CMainFrame * pFrame = (CMainFrame *) AfxGetMainWnd();
		if (pFrame)
			pFrame->SetFrameTime (fFrameMs);
	}
	s_prev = now;
	EditorFrameMark ("statusbar");
	EditorFrameEnd();
}
