// MapTerrainPage.cpp : implementation file
//

#include "StdAfx.h"
#include "../WorldEditor.h"
#include "MapTerrainPage.h"
#include "texturepropertydlg.h"

// Test Code
#include "../MainFrm.h"
#include "../WorldEditorDoc.h"
#include "../WorldEditorView.h"
#include "../DataCtrl/MapAccessorTerrain.h"
#include "../Util.h"

#ifdef _DEBUG
	#define new DEBUG_NEW
	#undef THIS_FILE
	static char THIS_FILE[] = __FILE__;
#endif


/////////////////////////////////////////////////////////////////////////////
// CMapTerrainPage dialog


CMapTerrainPage::CMapTerrainPage (CWnd* pParent /*=NULL*/)
	: CPageCtrl (CMapTerrainPage::IDD, pParent)
{
	//{{AFX_DATA_INIT(CMapTerrainPage)
	m_iBrushSize	= 1;
	m_iStrengthSize = 1;
	m_iWaterheight = 0;
	//}}AFX_DATA_INIT
}


void CMapTerrainPage::DoDataExchange (CDataExchange* pDX)
{
	CPageCtrl::DoDataExchange (pDX);
	//{{AFX_DATA_MAP(CMapTerrainPage)
	DDX_Control (pDX, IDC_LIST_TERRAINTEXTURE, m_ctrTerrainTexList);
	DDX_Control (pDX, IDC_MAP_TERRAIN_SCALE_WATERHEIGHT, m_SliderWaterHeight);
	DDX_Control (pDX, IDC_MAP_TERRAIN_WATERHEIGHT_PRINT, m_EditWaterHeight);
	DDX_Control (pDX, IDC_PREVIEW, m_ctrTerrainTexturePreview);
	DDX_Control (pDX, IDC_MAP_TERRAIN_STRENGTH_PRINT, m_StrengthSizeEdit);
	DDX_Control (pDX, IDC_MAP_TERRAIN_SCALE_PRINT, m_BrushSizeEdit);
	DDX_Control (pDX, IDC_MAP_TERRAIN_SCALE2, m_ctrStrengthScale);
	DDX_Control (pDX, IDC_MAP_TERRAIN_SCALE, m_ctrBrushScale);
	DDX_Slider (pDX, IDC_MAP_TERRAIN_SCALE, m_iBrushSize);
	DDX_Slider (pDX, IDC_MAP_TERRAIN_SCALE2, m_iStrengthSize);
	DDX_Slider (pDX, IDC_MAP_TERRAIN_SCALE_WATERHEIGHT, m_iWaterheight);
	//}}AFX_DATA_MAP

	// NOTE
	//	DDX_Text(pDX, IDC_EDIT_MOVETO_X, m_usMoveToX);
	//	DDV_MinMaxUInt(pDX, m_usMoveToX, 0, 999);
	//	DDX_Text(pDX, IDC_EDIT_MOVETO_Y, m_usMoveToY);
	//	DDV_MinMaxUInt(pDX, m_usMoveToY, 0, 999);

	m_ctrTerrainTexturePreview.Create();
}


BEGIN_MESSAGE_MAP (CMapTerrainPage, CPageCtrl)
	//{{AFX_MSG_MAP(CMapTerrainPage)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_SHAPE_CIRCLE, OnSelectBrushShapeCircle)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_SHAPE_SQUARE, OnSelectBrushShapeSquare)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_SHAPE_TRIANGLE, OnSelectBrushShapeTriangle)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_UP, OnSelectBrushTypeUp)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_DOWN, OnSelectBrushTypeDown)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_PLATEAU, OnSelectBrushTypePlateau)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_NOISE, OnSelectBrushTypeNoise)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_SMOOTH, OnSelectBrushTypeSmooth)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_LEVEL, OnSelectBrushTypeLevel)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_TERRACE, OnSelectBrushTypeTerrace)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_FILL, OnSelectBrushTypeFill)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_CUT, OnSelectBrushTypeCut)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_AVERAGE, OnSelectBrushTypeAverage)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_CLIFF, OnSelectBrushTypeCliff)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_ERODE, OnSelectBrushTypeErode)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_HILLS, OnSelectBrushTypeHills)
	ON_WM_HSCROLL()
	ON_BN_CLICKED (IDC_CHECK_HEIGHTBRUSH, OnSelectHeightBrush)
	ON_BN_CLICKED (IDC_CHECK_TEXTUREBRUSH, OnSelectTextureBrush)
	ON_NOTIFY (NM_CLICK, IDC_LIST_TERRAINTEXTURE, OnClickListTerraintexture)
	ON_NOTIFY (NM_DBLCLK, IDC_LIST_TERRAINTEXTURE, OnDblclkListTerraintexture)
	ON_BN_CLICKED (IDC_BUTTON_ADDTEXTURE, OnButtonAddtexture)
	ON_NOTIFY (LVN_KEYDOWN, IDC_LIST_TERRAINTEXTURE, OnKeydownListTerraintexture)
	ON_BN_CLICKED (IDC_CHECK_ERASER, OnCheckEraser)
	ON_BN_CLICKED (IDC_CHECK_WATERBRUSH, OnCheckWaterbrush)
	ON_BN_CLICKED (IDC_CHECK_ERASERWATER, OnCheckEraserwater)
	ON_NOTIFY (LVN_ITEMCHANGED, IDC_LIST_TERRAINTEXTURE, OnItemchangedListTerraintexture)
	ON_BN_CLICKED (IDC_MAP_TERRAIN_BRUSH_SMOOTH, OnSelectBrushTypeSmooth)
	ON_BN_CLICKED (IDC_CHECK_DRAW_ON_BLANK_TILE_ONLY, OnCheckDrawOnBlankTileOnly)
	ON_BN_CLICKED (IDC_CHECK_FALLEN_LEAVES, OnCheckFallenLeaves)
	ON_BN_CLICKED (IDC_WE_WATER_SET0, OnButtonWaterSet0)
	ON_BN_CLICKED (IDC_WE_WATER_PLUS, OnButtonWaterPlus)
	ON_BN_CLICKED (IDC_WE_WATER_MINUS, OnButtonWaterMinus)
	ON_BN_CLICKED (IDC_WE_TEXTURE_CHANGE, OnButtonChangeTexture)
	ON_BN_CLICKED (IDC_WE_TEXTURE_REMOVE, OnButtonRemoveTexture)
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CMapEditPage normal functions

BOOL CMapTerrainPage::Create (CWnd * pParent)
{
	if (!CPageCtrl::Create (CMapTerrainPage::IDD, pParent))
	{
		return FALSE;
	}

	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_UP), IDB_MAP_TERRAIN_BRUSH_UP, m_BitmapUpBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_DOWN), IDB_MAP_TERRAIN_BRUSH_DOWN, m_BitmapDownBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_PLATEAU), IDB_MAP_TERRAIN_BRUSH_PLATEAU, m_BitmapPlateauBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_NOISE), IDB_MAP_TERRAIN_BRUSH_NOISE, m_BitmapNoiseBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_SMOOTH), IDB_MAP_TERRAIN_BRUSH_SMOOTH, m_BitmapSmoothBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_LEVEL), IDB_MAP_TERRAIN_BRUSH_LEVEL, m_BitmapLevelBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_TERRACE), IDB_MAP_TERRAIN_BRUSH_TERRACE, m_BitmapTerraceBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_FILL), IDB_MAP_TERRAIN_BRUSH_FILL, m_BitmapFillBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_CUT), IDB_MAP_TERRAIN_BRUSH_CUT, m_BitmapCutBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_AVERAGE), IDB_MAP_TERRAIN_BRUSH_AVERAGE, m_BitmapAverageBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_CLIFF), IDB_MAP_TERRAIN_BRUSH_CLIFF, m_BitmapCliffBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_ERODE), IDB_MAP_TERRAIN_BRUSH_ERODE, m_BitmapErodeBrush);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_HILLS), IDB_MAP_TERRAIN_BRUSH_HILLS, m_BitmapHillsBrush);

	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_SHAPE_CIRCLE), IDB_MAP_TERRAIN_BRUSH_SHAPE_CIRCLE, m_BitmapBrushShapeCircle);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_SHAPE_SQUARE), IDB_MAP_TERRAIN_BRUSH_SHAPE_SQUARE, m_BitmapBrushShapeSquare);
	CreateBitmapButton ((CButton*)GetDlgItem (IDC_MAP_TERRAIN_BRUSH_SHAPE_TRIANGLE), IDB_MAP_TERRAIN_BRUSH_SHAPE_TRIANGLE, m_BitmapBrushShapeTriangle);

	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_UP);
	CheckDlgButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_CIRCLE, 1);
	CheckDlgButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_SQUARE, 0);
	CheckDlgButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_TRIANGLE, 0);

	CheckDlgButton (IDC_CHECK_HEIGHTBRUSH,	0);
	CheckDlgButton (IDC_CHECK_TEXTUREBRUSH,	0);
	CheckDlgButton (IDC_CHECK_WATERBRUSH,	0);
	CheckDlgButton (IDC_CHECK_ERASER,		0);
	CheckDlgButton (IDC_CHECK_ERASERWATER,	0);
	CheckDlgButton (IDC_CHECK_FALLEN_LEAVES, 0);
	CTerrainAccessor::SetFallenLeaves (false);

	m_ctrBrushScale.SetRange (0, 30);
	m_ctrStrengthScale.SetRange (1, 128);
	m_SliderWaterHeight.SetRange (0, 32768);

	UpdateBrushSize();
	UpdateBrushStrength();
	UpdateBrushWaterHeight();

	//	m_ctrTerrainTexList.InsertColumn(0, "number", LVCFMT_RIGHT, 40);
	m_ctrTerrainTexList.InsertColumn (0, "Texture name", LVCFMT_LEFT, 150);
	m_ctrTerrainTexList.ModifyStyle (LVS_SINGLESEL, 0);

	CRect rcWater;
	m_SliderWaterHeight.GetWindowRect (&rcWater);
	ScreenToClient (&rcWater);
	const int iButtonWidth = 52;
	int iButtonX = rcWater.right - (iButtonWidth * 3 + 8);
	if (iButtonX < rcWater.left + 40)
	{
		iButtonX = rcWater.left;
	}
	m_SliderWaterHeight.MoveWindow (rcWater.left, rcWater.top, iButtonX - rcWater.left - 4, rcWater.Height());
	m_btnWaterSet0.Create ("set 0z", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, CRect (iButtonX, rcWater.top, iButtonX + iButtonWidth, rcWater.bottom), this, IDC_WE_WATER_SET0);
	m_btnWaterPlus.Create ("+1z", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, CRect (iButtonX + iButtonWidth + 2, rcWater.top, iButtonX + iButtonWidth * 2 + 2, rcWater.bottom), this, IDC_WE_WATER_PLUS);
	m_btnWaterMinus.Create ("-1z", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, CRect (iButtonX + iButtonWidth * 2 + 4, rcWater.top, iButtonX + iButtonWidth * 3 + 4, rcWater.bottom), this, IDC_WE_WATER_MINUS);

	CRect rcList;
	m_ctrTerrainTexList.GetWindowRect (&rcList);
	ScreenToClient (&rcList);
	CRect rcClient;
	GetClientRect (&rcClient);
	if (rcList.bottom > rcClient.bottom - 26)
	{
		rcList.bottom = rcClient.bottom - 26;
		m_ctrTerrainTexList.MoveWindow (&rcList);
	}
	const int iButtonY = rcList.bottom + 2;
	const int iHalf = (rcList.Width() - 4) / 2;
	m_btnChangeTexture.Create ("Change Texture", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, CRect (rcList.left, iButtonY, rcList.left + iHalf, iButtonY + 22), this, IDC_WE_TEXTURE_CHANGE);
	m_btnRemoveTexture.Create ("Remove Texture", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, CRect (rcList.left + iHalf + 4, iButtonY, rcList.right, iButtonY + 22), this, IDC_WE_TEXTURE_REMOVE);

	return TRUE;
}

void CMapTerrainPage::OnHScroll (UINT nSBCode, UINT nPos, CScrollBar* pScrollBar)
{
	UpdateData();

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	if (pScrollBar->GetSafeHwnd() == m_ctrBrushScale.GetSafeHwnd())
	{
		pMapManagerAccessor->SetBrushSize (m_ctrBrushScale.GetPos());
		UpdateBrushSize();
	}
	else if (pScrollBar->GetSafeHwnd() == m_ctrStrengthScale.GetSafeHwnd())
	{
		pMapManagerAccessor->SetBrushStrength (m_ctrStrengthScale.GetPos());
		UpdateBrushStrength();
	}
	else if (pScrollBar->GetSafeHwnd() == m_SliderWaterHeight.GetSafeHwnd())
	{
		printf ("nPos %d %d\n", (WORD) nPos, m_SliderWaterHeight.GetPos());
		pMapManagerAccessor->SetBrushWaterHeight (m_SliderWaterHeight.GetPos() * 2);
		UpdateBrushWaterHeight();
		CheckDlgButton (IDC_CHECK_HEIGHTBRUSH, 0);
		CheckDlgButton (IDC_CHECK_TEXTUREBRUSH, 0);
		CheckDlgButton (IDC_CHECK_WATERBRUSH, 1);
		CheckDlgButton (IDC_CHECK_FALLEN_LEAVES, 0);
		CTerrainAccessor::SetFallenLeaves (false);
		UpdateBrushApply();
	}
}

void CMapTerrainPage::UpdateBrushSize()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (pMapManagerAccessor)
	{
		m_iBrushSize = pMapManagerAccessor->GetBrushSize();
	}
	else
	{
		m_iBrushSize = 1;
	}

	sprintf (m_szTextLabel, "%d", m_iBrushSize);
	m_BrushSizeEdit.SetWindowText (m_szTextLabel);
	m_ctrBrushScale.SetPos (m_iBrushSize);
}

void CMapTerrainPage::UpdateBrushStrength()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (pMapManagerAccessor)
	{
		m_iStrengthSize = pMapManagerAccessor->GetBrushStrength();
	}
	else
	{
		m_iStrengthSize = 30;
	}

	sprintf (m_szTextLabel, "%d", m_iStrengthSize);
	m_StrengthSizeEdit.SetWindowText (m_szTextLabel);
	m_ctrStrengthScale.SetPos (m_iStrengthSize);
}

void CMapTerrainPage::UpdateBrushWaterHeight()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (pMapManagerAccessor)
	{
		m_iWaterheight = pMapManagerAccessor->GetBrushWaterHeight() / 2;
	}
	else
	{
		m_iWaterheight = 16384;
	}

	float fHeight = (float) (m_iWaterheight - 16384) * 0.01f;

	sprintf (m_szTextLabel, "%f", fHeight);
	m_EditWaterHeight.SetWindowText (m_szTextLabel);
	m_SliderWaterHeight.SetPos (m_iWaterheight);
}

void CMapTerrainPage::Initialize()
{
	UpdateUI();
}

void CMapTerrainPage::UpdateUI()
{
	UpdateData();

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	pMapManagerAccessor->SetMaxBrushSize (m_ctrBrushScale.GetRangeMax());
	pMapManagerAccessor->SetMaxBrushStrength (m_ctrStrengthScale.GetRangeMax());

	UpdateBrushShape();
	UpdateBrushType();
	UpdateBrushApply();

	UpdateBrushSize();
	UpdateBrushStrength();

	UpdateTextureList();

	UpdateBrushWaterHeight();
}

void CMapTerrainPage::UpdateTextureList()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	LoadList();
	m_ctrTerrainTexturePreview.UpdatePreview (0);
}

void CMapTerrainPage::LoadList()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	CTextureSet * pTextureSet = CTerrain::GetTextureSet();

	m_ctrTerrainTexList.DeleteAllItems();

	for (unsigned long i = 1; i < pTextureSet->GetTextureCount(); ++i)
	{
		char szNum[128];
		std::string strName;
		GetOnlyFileName (pTextureSet->GetTexture (i).stFilename.c_str(), strName);
		sprintf (szNum, "%3d  %s", i, strName.c_str());
		m_ctrTerrainTexList.InsertItem (LVIF_TEXT, i, szNum, 0, 0, 0, 0);
	}
}

void CMapTerrainPage::UpdateBrushShape()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_SHAPE_CIRCLE))
	{
		pMapManagerAccessor->SetBrushShape (CTerrainAccessor::BRUSH_SHAPE_CIRCLE);
		SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_SHAPE_PRINT, "Circle");
	}
	else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_SHAPE_SQUARE))
	{
		pMapManagerAccessor->SetBrushShape (CTerrainAccessor::BRUSH_SHAPE_SQUARE);
		SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_SHAPE_PRINT, "Square");
	}
	else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_SHAPE_TRIANGLE))
	{
		pMapManagerAccessor->SetBrushShape (CTerrainAccessor::BRUSH_SHAPE_TRIANGLE);
		SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_SHAPE_PRINT, "Triangle");
	}
}

void CMapTerrainPage::UpdateBrushType()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (pMapManagerAccessor)
	{
		if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_UP))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_UP);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Up");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_DOWN))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_DOWN);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Down");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_PLATEAU))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_PLATEAU);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Plateau");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_NOISE))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_NOISE);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Noise");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_SMOOTH))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_SMOOTH);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Smooth");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_LEVEL))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_LEVEL);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Mesa");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_TERRACE))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_TERRACE);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Steps");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_FILL))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_FILL);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Dunes");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_CUT))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_CUT);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Crater");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_AVERAGE))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_AVERAGE);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Ridge");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_CLIFF))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_CLIFF);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Cliff");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_ERODE))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_ERODE);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "River");
		}
		else if (TRUE == IsDlgButtonChecked (IDC_MAP_TERRAIN_BRUSH_HILLS))
		{
			pMapManagerAccessor->SetBrushType (CTerrainAccessor::BRUSH_TYPE_HILLS);
			SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_TYPE_PRINT, "Peaks");
		}
	}
}

void CMapTerrainPage::UpdateBrushApply()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	if (TRUE == IsDlgButtonChecked (IDC_CHECK_HEIGHTBRUSH))
	{
		pMapManagerAccessor->SetHeightEditing (true);
		pMapManagerAccessor->SetTextureEditing (false);
		pMapManagerAccessor->SetWaterEditing (false);
		pMapManagerAccessor->SetAttrEditing (false);
	}
	else if (TRUE == IsDlgButtonChecked (IDC_CHECK_TEXTUREBRUSH))
	{
		pMapManagerAccessor->SetHeightEditing (false);
		pMapManagerAccessor->SetTextureEditing (true);
		pMapManagerAccessor->SetWaterEditing (false);
		pMapManagerAccessor->SetAttrEditing (false);
	}
	else if (TRUE == IsDlgButtonChecked (IDC_CHECK_WATERBRUSH))
	{
		pMapManagerAccessor->SetHeightEditing (false);
		pMapManagerAccessor->SetTextureEditing (false);
		pMapManagerAccessor->SetWaterEditing (true);
		pMapManagerAccessor->SetAttrEditing (false);
	}
}

/////////////////////////////////////////////////////////////////////////////
// CMapTerrainPage message handlers

void CMapTerrainPage::SelectBrushShapeButton (int nId)
{
	CheckDlgButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_CIRCLE, nId == IDC_MAP_TERRAIN_BRUSH_SHAPE_CIRCLE);
	CheckDlgButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_SQUARE, nId == IDC_MAP_TERRAIN_BRUSH_SHAPE_SQUARE);
	CheckDlgButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_TRIANGLE, nId == IDC_MAP_TERRAIN_BRUSH_SHAPE_TRIANGLE);
}

void CMapTerrainPage::OnSelectBrushShapeCircle()
{
	SelectBrushShapeButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_CIRCLE);
	UpdateBrushShape();
}

void CMapTerrainPage::OnSelectBrushShapeSquare()
{
	SelectBrushShapeButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_SQUARE);
	UpdateBrushShape();
}

void CMapTerrainPage::OnSelectBrushShapeTriangle()
{
	SelectBrushShapeButton (IDC_MAP_TERRAIN_BRUSH_SHAPE_TRIANGLE);
	CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
	if (pMapManagerAccessor)
	{
		pMapManagerAccessor->SetBrushShape (CTerrainAccessor::BRUSH_SHAPE_TRIANGLE);
		SetDlgItemText (IDC_MAP_TERRAIN_BRUSH_SHAPE_PRINT, "Triangle");
	}
}

void CMapTerrainPage::CheckBrushTypeButtons (int nId)
{
	const int anId[] =
	{
		IDC_MAP_TERRAIN_BRUSH_UP,
		IDC_MAP_TERRAIN_BRUSH_DOWN,
		IDC_MAP_TERRAIN_BRUSH_PLATEAU,
		IDC_MAP_TERRAIN_BRUSH_NOISE,
		IDC_MAP_TERRAIN_BRUSH_SMOOTH,
		IDC_MAP_TERRAIN_BRUSH_LEVEL,
		IDC_MAP_TERRAIN_BRUSH_TERRACE,
		IDC_MAP_TERRAIN_BRUSH_FILL,
		IDC_MAP_TERRAIN_BRUSH_CUT,
		IDC_MAP_TERRAIN_BRUSH_AVERAGE,
		IDC_MAP_TERRAIN_BRUSH_CLIFF,
		IDC_MAP_TERRAIN_BRUSH_ERODE,
		IDC_MAP_TERRAIN_BRUSH_HILLS,
	};

	for (int i = 0; i < (int) (sizeof (anId) / sizeof (anId[0])); ++i)
		CheckDlgButton (anId[i], anId[i] == nId ? 1 : 0);
}

void CMapTerrainPage::OnSelectBrushTypeUp()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_UP);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeDown()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_DOWN);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypePlateau()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_PLATEAU);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeNoise()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_NOISE);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeSmooth()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_SMOOTH);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeLevel()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_LEVEL);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeTerrace()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_TERRACE);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeFill()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_FILL);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeCut()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_CUT);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeAverage()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_AVERAGE);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeCliff()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_CLIFF);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeErode()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_ERODE);
	UpdateBrushType();
	OnSelectHeightBrush();
}

void CMapTerrainPage::OnSelectBrushTypeHills()
{
	CheckBrushTypeButtons (IDC_MAP_TERRAIN_BRUSH_HILLS);
	UpdateBrushType();
	OnSelectHeightBrush();
}


void CMapTerrainPage::OnSelectHeightBrush()
{
	CheckDlgButton (IDC_CHECK_HEIGHTBRUSH, 1);
	CheckDlgButton (IDC_CHECK_TEXTUREBRUSH, 0);
	CheckDlgButton (IDC_CHECK_WATERBRUSH, 0);
	CheckDlgButton (IDC_CHECK_ERASER, 0);
	CheckDlgButton (IDC_CHECK_FALLEN_LEAVES, 0);
	CTerrainAccessor::SetFallenLeaves (false);
	// 	CheckDlgButton(IDC_CHECK_SHADOWBRUSH, 0);

	m_ctrTerrainTexturePreview.UpdatePreview (0);
	UpdateBrushApply();

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	pMapManagerAccessor->EditingEnd();
}

void CMapTerrainPage::OnSelectTextureBrush()
{
	CheckDlgButton (IDC_CHECK_HEIGHTBRUSH, 0);
	CheckDlgButton (IDC_CHECK_TEXTUREBRUSH, 1);
	CheckDlgButton (IDC_CHECK_WATERBRUSH, 0);
	// 	CheckDlgButton(IDC_CHECK_SHADOWBRUSH, 0);
	UpdateBrushApply();

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}
	pMapManagerAccessor->EditingEnd();
}

void CMapTerrainPage::OnClickListTerraintexture (NMHDR* pNMHDR, LRESULT* pResult)
{
	// TODO: Add your control notification handler code here
	CheckDlgButton (IDC_CHECK_HEIGHTBRUSH, 0);
	CheckDlgButton (IDC_CHECK_TEXTUREBRUSH, 1);
	CheckDlgButton (IDC_CHECK_WATERBRUSH, 0);
	// 	CheckDlgButton(IDC_CHECK_SHADOWBRUSH, 0);

	// 	CheckDlgButton(IDC_CHECK_ERASER, 0);
	UpdateBrushApply();

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	pMapManagerAccessor->EditingEnd();

	NM_LISTVIEW * pNMListView = (NM_LISTVIEW*) pNMHDR;

	if (pNMListView->iItem >= 0)
	{
		m_ctrTerrainTexturePreview.UpdatePreview (pNMListView->iItem + 1);
	}
	else
	{
		m_ctrTerrainTexturePreview.UpdatePreview (0);
	}

	*pResult = 0;
}

void CMapTerrainPage::OnDblclkListTerraintexture (NMHDR* pNMHDR, LRESULT* pResult)
{
	// TODO: Add your control notification handler code here
	CheckDlgButton (IDC_CHECK_ERASER, 0);
	OnCheckEraser();

	NM_LISTVIEW * pNMListView = (NM_LISTVIEW*) pNMHDR;

	CTexturePropertyDlg dlg (AfxGetMainWnd());
	dlg.SetTextureNum (pNMListView->iItem + 1);
	dlg.DoModal();

	*pResult = 0;
}


void CMapTerrainPage::OnItemchangedListTerraintexture (NMHDR* pNMHDR, LRESULT* pResult)
{
	*pResult = 0;

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	//NM_LISTVIEW * pNMListView = (NM_LISTVIEW *) pNMHDR;
	std::vector<BYTE> TextureNumberVector;

	POSITION p = m_ctrTerrainTexList.GetFirstSelectedItemPosition();

	while (p)
	{
		int nSelected = m_ctrTerrainTexList.GetNextSelectedItem (p);

		if (nSelected < 0)
		{
			break;
		}

		TextureNumberVector.push_back (nSelected + 1);
	}

	pMapManagerAccessor->SetTextureBrushVector (TextureNumberVector);

	NM_LISTVIEW * pNMListView = (NM_LISTVIEW*) pNMHDR;
	if (pNMListView && pNMListView->iItem >= 0 && (pNMListView->uNewState & LVIS_SELECTED))
	{
		m_ctrTerrainTexturePreview.UpdatePreview (pNMListView->iItem + 1);
	}
}

void CMapTerrainPage::SetWaterHeightZ (int iSlider)
{
	if (iSlider < 0)
	{
		iSlider = 0;
	}
	if (iSlider > 32768)
	{
		iSlider = 32768;
	}

	m_SliderWaterHeight.SetPos (iSlider);
	m_iWaterheight = iSlider;

	CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
	if (pMapManagerAccessor)
	{
		pMapManagerAccessor->SetBrushWaterHeight ((float) iSlider * 2.0f);
	}
	UpdateBrushWaterHeight();
}

void CMapTerrainPage::OnButtonWaterSet0()
{
	SetWaterHeightZ (16384);
}

void CMapTerrainPage::OnButtonWaterPlus()
{
	SetWaterHeightZ (m_SliderWaterHeight.GetPos() + 100);
}

void CMapTerrainPage::OnButtonWaterMinus()
{
	SetWaterHeightZ (m_SliderWaterHeight.GetPos() - 100);
}

void CMapTerrainPage::DeleteOneTexture()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
	if (!pMapManagerAccessor)
	{
		return;
	}

	CTerrainAccessor * pTerrainAccessor;
	if (!pMapManagerAccessor->GetEditTerrain (&pTerrainAccessor))
	{
		return;
	}

	POSITION p = m_ctrTerrainTexList.GetFirstSelectedItemPosition();
	if (!p)
	{
		return;
	}

	const int nSelected = m_ctrTerrainTexList.GetNextSelectedItem (p);
	if (nSelected < 0)
	{
		return;
	}

	const long lTexture = nSelected + 1;
	if (lTexture <= 0)
	{
		LogBoxf ("TextureSet: You cannot delete the #%u texture.", (unsigned) lTexture);
		return;
	}

	const std::string strName = pTerrainAccessor->GetTexture (lTexture).stFilename;
	char szWarning[512];
	_snprintf (szWarning, sizeof (szWarning), "Are you sure you want to delete %s from the texture list?", strName.c_str());
	if (IDYES != MessageBox (szWarning, "Delete", MB_YESNO))
	{
		return;
	}

	if (!pMapManagerAccessor->RemoveTerrainTexture (lTexture))
	{
		LogBoxf ("Failed to delete %s from the list.", strName.c_str());
	}

	UpdateTextureList();
}

void CMapTerrainPage::OnButtonAddtexture()
{
	CheckDlgButton (IDC_CHECK_ERASER, 0);
	OnCheckEraser();

	char szFiles[65536];
	szFiles[0] = 0;

	CFileDialog FileOpener (TRUE, NULL, NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_ALLOWMULTISELECT | OFN_EXPLORER | OFN_FILEMUSTEXIST,
							"All Texture Files (*.*)|*.*|", this);
	FileOpener.GetOFN().lpstrFile = szFiles;
	FileOpener.GetOFN().nMaxFile = sizeof (szFiles);

	if (TRUE != FileOpener.DoModal())
	{
		return;
	}

	CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
	if (!pMapManagerAccessor)
	{
		return;
	}

	POSITION pos = FileOpener.GetStartPosition();
	while (pos)
	{
		CString path = FileOpener.GetNextPathName (pos);
		std::string filename = path.GetString();
		stl_lowers (filename);
		if (!pMapManagerAccessor->AddTerrainTexture (filename.c_str()))
		{
			LogBoxf ("[%s] Failed to add a new textureset texture.", filename.c_str());
		}
	}

	UpdateTextureList();
}

void CMapTerrainPage::OnButtonChangeTexture()
{
	POSITION p = m_ctrTerrainTexList.GetFirstSelectedItemPosition();
	if (!p)
	{
		return;
	}

	const int nSelected = m_ctrTerrainTexList.GetNextSelectedItem (p);
	if (nSelected < 0)
	{
		return;
	}

	CFileDialog FileOpener (TRUE, NULL, NULL, OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_FILEMUSTEXIST, "All Texture Files (*.*)|*.*|", this);
	if (TRUE != FileOpener.DoModal())
	{
		return;
	}

	CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
	if (!pMapManagerAccessor)
	{
		return;
	}

	std::string filename = FileOpener.GetPathName().GetString();
	stl_lowers (filename);
	pMapManagerAccessor->ChangeTerrainTexture (nSelected + 1, filename.c_str());
	UpdateTextureList();
	m_ctrTerrainTexturePreview.UpdatePreview (nSelected + 1);
}

void CMapTerrainPage::OnButtonRemoveTexture()
{
	DeleteOneTexture();
}

void CMapTerrainPage::OnKeydownListTerraintexture (NMHDR* pNMHDR, LRESULT* pResult)
{
	LV_KEYDOWN * pKey = (LV_KEYDOWN*) pNMHDR;
	if (pKey && VK_DELETE == pKey->wVKey)
	{
		DeleteOneTexture();
	}
	*pResult = 0;
}

void CMapTerrainPage::OnCheckEraser()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	CheckDlgButton (IDC_CHECK_HEIGHTBRUSH,	0);
	CheckDlgButton (IDC_CHECK_TEXTUREBRUSH,	1);
	CheckDlgButton (IDC_CHECK_WATERBRUSH,	0);
	CheckDlgButton (IDC_CHECK_DRAW_ON_BLANK_TILE_ONLY, 0);
	CheckDlgButton (IDC_CHECK_FALLEN_LEAVES, 0);
	CTerrainAccessor::SetFallenLeaves (false);
	// 	CheckDlgButton(IDC_CHECK_SHADOWBRUSH,	0);
	UpdateBrushApply();

	pMapManagerAccessor->EditingEnd();

	pMapManagerAccessor->SetEraseTexture (TRUE == IsDlgButtonChecked (IDC_CHECK_ERASER));
	pMapManagerAccessor->SetDrawOnlyOnBlankTile (TRUE == IsDlgButtonChecked (IDC_CHECK_DRAW_ON_BLANK_TILE_ONLY));

	//	if (IsDlgButtonChecked(IDC_CHECK_ERASER)) // 체크드
	//	{
	//		std::vector<BYTE> emptyVector;
	//		pMapManagerAccessor->SetTextureBrushVector(emptyVector); // 선택된 벡터 비우기
	//
	//		m_ctrTerrainTexturePreview.UpdatePreview(0);
	//	}
}

void CMapTerrainPage::OnCheckTerrain0()
{
}

void CMapTerrainPage::OnCheckTerrain1()
{
}

void CMapTerrainPage::OnCheckTerrain2()
{
}

void CMapTerrainPage::OnCheckTerrain3()
{
}

void CMapTerrainPage::OnCheckTerrain4()
{
}

void CMapTerrainPage::OnCheckTerrain5()
{
}

void CMapTerrainPage::OnCheckTerrain6()
{
}

void CMapTerrainPage::OnCheckTerrain7()
{
}

void CMapTerrainPage::OnCheckTerrain8()
{
}

void CMapTerrainPage::OnCheckWaterbrush()
{
	// TODO: Add your control notification handler code here
	CheckDlgButton (IDC_CHECK_HEIGHTBRUSH, 0);
	CheckDlgButton (IDC_CHECK_TEXTUREBRUSH, 0);
	CheckDlgButton (IDC_CHECK_WATERBRUSH, 1);
	CheckDlgButton (IDC_CHECK_FALLEN_LEAVES, 0);
	CTerrainAccessor::SetFallenLeaves (false);
	// 	CheckDlgButton(IDC_CHECK_SHADOWBRUSH, 0);
	UpdateBrushApply();

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}
	pMapManagerAccessor->EditingEnd();

}

void CMapTerrainPage::OnCheckEraserwater()
{
	// TODO: Add your control notification handler code here
	CheckDlgButton (IDC_CHECK_HEIGHTBRUSH, 0);
	CheckDlgButton (IDC_CHECK_TEXTUREBRUSH, 0);
	CheckDlgButton (IDC_CHECK_WATERBRUSH, 1);
	CheckDlgButton (IDC_CHECK_FALLEN_LEAVES, 0);
	CTerrainAccessor::SetFallenLeaves (false);
	CheckDlgButton (IDC_CHECK_DRAW_ON_BLANK_TILE_ONLY, 0);
	// 	CheckDlgButton(IDC_CHECK_SHADOWBRUSH, 0);
	UpdateBrushApply();

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}
	pMapManagerAccessor->SetEraseWater (TRUE == IsDlgButtonChecked (IDC_CHECK_ERASERWATER));

}

//void CMapTerrainPage::OnCheckShadowbrush()
//{
//	// TODO: Add your control notification handler code here
//	CheckDlgButton(IDC_CHECK_HEIGHTBRUSH, 0);
//	CheckDlgButton(IDC_CHECK_TEXTUREBRUSH, 0);
//	CheckDlgButton(IDC_CHECK_WATERBRUSH, 0);
//	CheckDlgButton(IDC_CHECK_SHADOWBRUSH, 1);
//	UpdateBrushApply();
//}

//void CMapTerrainPage::OnCheckShadowBrushEraser()
//{
//	// TODO: Add your control notification handler code here
//	CheckDlgButton(IDC_CHECK_HEIGHTBRUSH, 0);
//	CheckDlgButton(IDC_CHECK_TEXTUREBRUSH, 0);
//	CheckDlgButton(IDC_CHECK_WATERBRUSH, 0);
//	CheckDlgButton(IDC_CHECK_SHADOWBRUSH, 1);
//	UpdateBrushApply();
//
//	CWorldEditorApp * pApplication = (CWorldEditorApp *)AfxGetApp();
//	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();
//
//	if (!pMapManagerAccessor)
//		return;
//
//	pMapManagerAccessor->SetEraseShadow(TRUE == IsDlgButtonChecked(IDC_CHECK_SHADOWERASER));
//}

void CMapTerrainPage::OnCheckFallenLeaves()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*) AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	const bool bLeaves = (TRUE == IsDlgButtonChecked (IDC_CHECK_FALLEN_LEAVES));
	if (bLeaves)
	{
		CheckDlgButton (IDC_CHECK_HEIGHTBRUSH, 0);
		CheckDlgButton (IDC_CHECK_TEXTUREBRUSH, 1);
		CheckDlgButton (IDC_CHECK_WATERBRUSH, 0);
		CheckDlgButton (IDC_CHECK_ERASER, 0);
		pMapManagerAccessor->SetEraseTexture (false);
	}
	UpdateBrushApply();
	pMapManagerAccessor->EditingEnd();
	CTerrainAccessor::SetFallenLeaves (bLeaves);
	CTerrainAccessor::SetFallenLeafStrength ((BYTE) pMapManagerAccessor->GetBrushStrength());
}

void CMapTerrainPage::OnCheckDrawOnBlankTileOnly()
{
	// TODO: Add your control notification handler code here
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CMapManagerAccessor * pMapManagerAccessor = pApplication->GetMapManagerAccessor();

	if (!pMapManagerAccessor)
	{
		return;
	}

	CheckDlgButton (IDC_CHECK_HEIGHTBRUSH,	0);
	CheckDlgButton (IDC_CHECK_TEXTUREBRUSH,	1);
	CheckDlgButton (IDC_CHECK_WATERBRUSH,	0);
	CheckDlgButton (IDC_CHECK_ERASER, 0);
	// 	CheckDlgButton(IDC_CHECK_SHADOWBRUSH,	0);
	UpdateBrushApply();

	pMapManagerAccessor->EditingEnd();

	pMapManagerAccessor->SetEraseTexture (TRUE == IsDlgButtonChecked (IDC_CHECK_ERASER));
	pMapManagerAccessor->SetDrawOnlyOnBlankTile (TRUE == IsDlgButtonChecked (IDC_CHECK_DRAW_ON_BLANK_TILE_ONLY));
}
