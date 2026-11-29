// ObjectModelPage.cpp : implementation file
//

#include "StdAfx.h"
#include "../WorldEditor.h"
#include "../WorldEditorDoc.h"
#include "../WorldEditorView.h"
#include "ObjectModelPage.h"

#ifdef _DEBUG
	#define new DEBUG_NEW
	#undef THIS_FILE
	static char THIS_FILE[] = __FILE__;
#endif

/////////////////////////////////////////////////////////////////////////////
// CObjectModelPage dialog


CObjectModelPage::CObjectModelPage (CWnd* pParent /*=NULL*/)
	: CPageCtrl (CObjectModelPage::IDD, pParent)
{
	m_dwcurAttachingDataIndex = 0;
	m_pBackgroundDlg = NULL;
	m_pSashScaleDlg = NULL;
	m_bIgnoreBackground = false;
	m_kBackgroundObserver.m_pPage = this;
	//{{AFX_DATA_INIT(CObjectModelPage)
	// NOTE: the ClassWizard will add member initialization here
	//}}AFX_DATA_INIT
}

void CObjectModelPage::CBackgroundColorObserver::SendColor (COLORREF & rColor)
{
	if (m_pPage)
		m_pPage->SetViewportColor (rColor);
}


void CObjectModelPage::DoDataExchange (CDataExchange* pDX)
{
	CPageCtrl::DoDataExchange (pDX);
	//{{AFX_DATA_MAP(CObjectModelPage)
	DDX_Control (pDX, IDC_OBJECT_MODEL_TYPE, m_ctrlModelType);
	DDX_Control (pDX, IDC_OBJECT_MODEL_ATTACHING_DATA, m_ctrlAttachingData);
	DDX_Control (pDX, IDC_OBJECT_MODEL_ATTACHING_BONE, m_ctrlAttachingBone);
	DDX_Control (pDX, IDC_OBJECT_MODEL_SPECULAR_POWER, m_ctrlSpecularPower);
	DDX_Control (pDX, IDC_OBJECT_MODEL_BRIGHTNESS, m_ctrlBrightness);
	DDX_Control (pDX, IDC_OBJECT_MODEL_SATURATION, m_ctrlSaturation);
	DDX_Control (pDX, IDC_OBJECT_MODEL_CONTRAST, m_ctrlContrast);
	DDX_Control (pDX, IDC_OBJECT_MODEL_HUE, m_ctrlHue);
	DDX_Control (pDX, IDC_OBJECT_MODEL_VIBRANCE, m_ctrlVibrance);
	DDX_Control (pDX, IDC_OBJECT_MODEL_SHARPNESS, m_ctrlSharpness);
	//}}AFX_DATA_MAP
}


BEGIN_MESSAGE_MAP (CObjectModelPage, CPageCtrl)
	//{{AFX_MSG_MAP(CObjectModelPage)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_LOAD, OnLoadModel)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_SAVE_SCRIPT, OnSaveModelScript)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_LOAD_SCRIPT, OnLoadModelScript)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_MAKE_COLLISION_DATA, OnMakeCollisionData)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_SHOW_MAIN_CHARACTER, OnCheckShowingMainCharacterFlag)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_ATTACH_CLEAR_ALL, OnClearAllAttachingData)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_ATTACH_CLEAR_ONE, OnOnClearOneAttachingData)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE, OnCheckAttachingBoneEnable)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_SHOW_COLLISION_DATA, OnCheckShowingCollisionDataFlag)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_MAKE_OBJECT, OnMakeObject)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_MAKE_HAIR, OnMakeHair)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_MAKE_WING, OnMakeWing)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_SASH_SCALE, OnSashScale)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_MAKE_EFFECT, OnObjectModelMakeEffect)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_SAVE_ATTR, OnObjectModelSaveAttr)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_NEW, OnModelNew)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_SPECULAR, OnCheckSpecular)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_GR2_ANIMATION, OnCheckGr2Animation)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_SHOW_GRID, OnCheckShowGrid)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_BACKGROUND, OnBackgroundColor)
	ON_BN_CLICKED (IDC_OBJECT_MODEL_BACKGROUND_DEFAULT, OnBackgroundDefault)
	ON_WM_HSCROLL()
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CObjectModelPage normal functions

BOOL CObjectModelPage::Create (CWnd * pParent)
{
	if (!CPageCtrl::Create (CObjectModelPage::IDD, pParent))
	{
		return FALSE;
	}

	m_ctrlAttachingData.InsertString (0, "None");
	m_ctrlAttachingData.SelectString (0, "None");

	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE)->EnableWindow (FALSE);
	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE)->EnableWindow (FALSE);

	m_ctrlModelType.InsertString (CObjectData::MODEL_TYPE_CHARACTER, "Character");
	m_ctrlModelType.InsertString (CObjectData::MODEL_TYPE_ITEM, "Equipment");
	m_ctrlModelType.InsertString (CObjectData::MODEL_TYPE_OBJECT, "Object");
	m_ctrlModelType.SelectString (0, "Character");

	CheckDlgButton (IDC_OBJECT_MODEL_SHOW_GRID, TRUE);
	CheckDlgButton (IDC_OBJECT_MODEL_SPECULAR, FALSE);
	CheckDlgButton (IDC_OBJECT_MODEL_GR2_ANIMATION, FALSE);
	m_ctrlSpecularPower.SetRange (0, 20, TRUE);
	m_ctrlSpecularPower.SetPos (20);
	m_ctrlSpecularPower.SetTicFreq (1);
	m_ctrlSpecularPower.SetPageSize (1);
	SetDlgItemText (IDC_OBJECT_MODEL_SPECULAR_POWER_PRINT, "100");

	m_ctrlBrightness.SetRange (0, 40, TRUE);
	m_ctrlBrightness.SetPos (20);
	m_ctrlBrightness.SetTicFreq (10);
	m_ctrlBrightness.SetPageSize (1);
	m_ctrlSaturation.SetRange (0, 200, TRUE);
	m_ctrlSaturation.SetPos (100);
	m_ctrlSaturation.SetTicFreq (50);
	m_ctrlSaturation.SetPageSize (5);
	m_ctrlContrast.SetRange (0, 100, TRUE);
	m_ctrlContrast.SetPos (50);
	m_ctrlContrast.SetTicFreq (25);
	m_ctrlContrast.SetPageSize (5);
	m_ctrlHue.SetRange (0, 360, TRUE);
	m_ctrlHue.SetPos (180);
	m_ctrlHue.SetTicFreq (60);
	m_ctrlHue.SetPageSize (5);
	m_ctrlVibrance.SetRange (0, 200, TRUE);
	m_ctrlVibrance.SetPos (100);
	m_ctrlVibrance.SetTicFreq (50);
	m_ctrlVibrance.SetPageSize (5);
	m_ctrlSharpness.SetRange (0, 200, TRUE);
	m_ctrlSharpness.SetPos (0);
	m_ctrlSharpness.SetTicFreq (50);
	m_ctrlSharpness.SetPageSize (5);
	ApplyColorGradeFromUI();

	CreateModelTypePages();
	CreateAttachingPages();

	return TRUE;
}

BOOL CObjectModelPage::CreateModelTypePages()
{
	CRect Rect;
	GetDlgItem (IDC_OBJECT_MODEL_MODEL_DATA_PAGE)->GetWindowRect (&Rect);
	CObjectModelPage::ScreenToClient (&Rect);

	Rect.top += 18;

	if (!m_TypeCharacterSubPage.Create (this, Rect))
	{
		return FALSE;
	}
	if (!m_TypeEquipmentSubPage.Create (this, Rect))
	{
		return FALSE;
	}

	return TRUE;
}

BOOL CObjectModelPage::CreateAttachingPages()
{
	CRect Rect;
	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_DATA_PAGE)->GetWindowRect (&Rect);
	CObjectModelPage::ScreenToClient (&Rect);

	Rect.left -= 5;
	Rect.top -= 8;

	if (!m_AttachCollisionSubPage.Create (this, Rect))
	{
		return FALSE;
	}
	if (!m_AttachObjectSubPage.Create (this, Rect))
	{
		return FALSE;
	}
	if (!m_AttachEffectSubPage.Create (this, Rect))
	{
		return FALSE;
	}

	return TRUE;
}

void CObjectModelPage::UpdateAttachedDataComboBox()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	if (!pObjectData->isModelThing())
	{
		return;
	}

	m_ctrlAttachingData.ResetContent();

	if (0 == pObjectData->GetAttachingDataCount())
	{
		m_ctrlAttachingData.InsertString (0, "None");
		m_ctrlAttachingData.SelectString (0, "None");
		return;
	}

	DWORD dwAttachingDataCount = 0;
	char szAttachingDataName[32 + 1];

	for (DWORD i = 0; i < pObjectData->GetAttachingDataCount(); ++i)
	{
		NRaceData::TAttachingData * pAttachingData;
		if (!pObjectData->GetAttachingDataPointer (i, &pAttachingData))
		{
			m_ctrlAttachingData.InsertString (i, "Unknown");
			m_ctrlAttachingData.SelectString (i, "Unknown");
			continue;
		}

		switch (pAttachingData->dwType)
		{
			case NRaceData::ATTACHING_DATA_TYPE_COLLISION_DATA:
				_snprintf (szAttachingDataName, 32, "Index %d : CollisionData", dwAttachingDataCount++);
				break;
			case NRaceData::ATTACHING_DATA_TYPE_EFFECT:
				_snprintf (szAttachingDataName, 32, "Index %d : Effect", dwAttachingDataCount++);
				break;
			case NRaceData::ATTACHING_DATA_TYPE_OBJECT:
				_snprintf (szAttachingDataName, 32, "Index %d : Object", dwAttachingDataCount++);
				break;
			case NRaceData::ATTACHING_DATA_TYPE_HAIR:
				_snprintf (szAttachingDataName, 32, "Index %d : Hairstyle", dwAttachingDataCount++);
				break;
			case NRaceData::ATTACHING_DATA_TYPE_WING:
				_snprintf (szAttachingDataName, 32, "Index %d : Sash/Wings", dwAttachingDataCount++);
				break;
			default:
				continue;
		}
		m_ctrlAttachingData.InsertString (i, szAttachingDataName);
		m_ctrlAttachingData.SelectString (i, szAttachingDataName);
	}
}


static const char * c_aszWingBoneName[] =
{
	"Bip01 Spine",
	"Bip01 Spine1",
	"Bip01 Spine2",
};

static BOOL FirstWingBone (CSceneObject * pSceneObject, std::string * pstrBoneName)
{
	if (!pSceneObject || !pSceneObject->isModelData())
		return FALSE;

	std::string strBoneName;
	for (int i = 0; i < 3; ++i)
	{
		for (DWORD dwBone = 0; dwBone < pSceneObject->GetBoneCount(); ++dwBone)
		{
			pSceneObject->GetBoneName (dwBone, &strBoneName);
			if (strBoneName == c_aszWingBoneName[i])
			{
				*pstrBoneName = strBoneName;
				return TRUE;
			}
		}
	}
	return FALSE;
}

void CObjectModelPage::UpdateWingBoneComboBox()
{
	m_ctrlAttachingBone.ResetContent();

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();
	std::string strFound;
	if (!FirstWingBone (pSceneObject, &strFound))
	{
		m_ctrlAttachingBone.AddString ("bone for wing inexistent");
		m_ctrlAttachingBone.SetCurSel (0);
		return;
	}

	std::string strBoneName;
	for (int i = 0; i < 3; ++i)
	{
		for (DWORD dwBone = 0; dwBone < pSceneObject->GetBoneCount(); ++dwBone)
		{
			pSceneObject->GetBoneName (dwBone, &strBoneName);
			if (strBoneName == c_aszWingBoneName[i])
			{
				m_ctrlAttachingBone.AddString (c_aszWingBoneName[i]);
				break;
			}
		}
	}
}

void CObjectModelPage::UpdateBoneComboBox()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	if (!pSceneObject->isModelData())
	{
		return;
	}

	m_ctrlAttachingBone.ResetContent();

	std::string strBoneName;
	for (DWORD i = 0; i < pSceneObject->GetBoneCount(); ++i)
	{
		pSceneObject->GetBoneName (i, &strBoneName);
		m_ctrlAttachingBone.InsertString (i, strBoneName.c_str());
		m_ctrlAttachingBone.SelectString (0, strBoneName.c_str());
	}
}

void CObjectModelPage::Initialize()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	CheckDlgButton (IDC_OBJECT_MODEL_SHOW_MAIN_CHARACTER, FALSE);
	CheckDlgButton (IDC_OBJECT_MODEL_SHOW_COLLISION_DATA, TRUE);
	OnCheckShowingMainCharacterFlag();
	OnCheckShowingCollisionDataFlag();
	SelectModelType (CObjectData::MODEL_TYPE_CHARACTER);
}

void CObjectModelPage::UpdateUI()
{
	UpdateAttachedDataComboBox();
	UpdateBoneComboBox();

	/////

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	CString strModelType;
	m_ctrlModelType.GetLBText (pObjectData->GetModelTypeReference(), strModelType);
	m_ctrlModelType.SelectString (0, strModelType);
	SelectModelType (m_ctrlModelType.GetCurSel());

	/////

	SelectAttachingDataPage (m_ctrlAttachingData.GetCurSel());
}

void CObjectModelPage::SelectModelType (DWORD dwModeIndex)
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	pObjectData->GetModelTypeReference() = m_ctrlModelType.GetCurSel();

	/*
		switch (dwModeIndex)
		{
			case CObjectData::MODEL_TYPE_CHARACTER:
				m_TypeCharacterSubPage.UpdateUI();
				m_TypeCharacterSubPage.ShowWindow(TRUE);
				m_TypeEquipmentSubPage.ShowWindow(FALSE);
				break;
			case CObjectData::MODEL_TYPE_ITEM:
				m_TypeEquipmentSubPage.UpdateUI();
				m_TypeCharacterSubPage.ShowWindow(FALSE);
				m_TypeEquipmentSubPage.ShowWindow(TRUE);
				break;
			case CObjectData::MODEL_TYPE_OBJECT:
				m_TypeCharacterSubPage.ShowWindow(FALSE);
				m_TypeEquipmentSubPage.ShowWindow(FALSE);
				break;
		}
	*/
}

void CObjectModelPage::SelectAttachingDataPage (DWORD dwPageIndex)
{
	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_DATA_PAGE)->ShowWindow (FALSE);
	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE)->EnableWindow (FALSE);
	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE)->EnableWindow (FALSE);
	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE)->EnableWindow (FALSE);

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	NRaceData::TAttachingData * pAttachingData;
	if (!pObjectData->GetAttachingDataPointer (dwPageIndex, &pAttachingData))
	{
		m_AttachCollisionSubPage.ShowWindow (FALSE);
		m_AttachObjectSubPage.ShowWindow (FALSE);
		m_AttachEffectSubPage.ShowWindow (FALSE);
		return;
	}

	pApplication->GetSceneObject()->SelectData (pAttachingData);

	m_dwcurAttachingDataIndex = dwPageIndex;

	// TODO : 0을 넣을 경우 0번의 문자열을 체크 못하는 경우가 있었음.
	//        문제가 생길려나..? [levites]
	const BOOL bWing = (NRaceData::ATTACHING_DATA_TYPE_WING == pAttachingData->dwType);
	if (bWing)
		UpdateWingBoneComboBox();
	else
		UpdateBoneComboBox();

	BOOL bWingMissing = FALSE;
	if (bWing && 1 == m_ctrlAttachingBone.GetCount())
	{
		CString strShown;
		m_ctrlAttachingBone.GetLBText (0, strShown);
		if (strShown == "bone for wing inexistent")
			bWingMissing = TRUE;
	}

	if (bWingMissing)
	{
		m_ctrlAttachingBone.SetCurSel (0);
		pAttachingData->strAttachingBoneName.clear();
		pAttachingData->isAttaching = FALSE;
	}
	else if (-1 == m_ctrlAttachingBone.SelectString (-1, pAttachingData->strAttachingBoneName.c_str()))
	{
		// NOTE : If failed to find the bone name, then set the new bone name.
		if (m_ctrlAttachingBone.GetCount() > 0)
		{
			CString strNewBoneName;
			m_ctrlAttachingBone.GetLBText (0, strNewBoneName);
			pAttachingData->strAttachingBoneName = strNewBoneName;
		}
	}

	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE)->EnableWindow (TRUE);
	CheckDlgButton (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE, pAttachingData->isAttaching);
	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE)->EnableWindow (pAttachingData->isAttaching);

	switch (pAttachingData->dwType)
	{
		case NRaceData::ATTACHING_DATA_TYPE_COLLISION_DATA:
			m_AttachCollisionSubPage.ShowWindow (TRUE);
			m_AttachObjectSubPage.ShowWindow (FALSE);
			m_AttachEffectSubPage.ShowWindow (FALSE);
			m_AttachCollisionSubPage.SetAttachingIndex (dwPageIndex);
			m_AttachCollisionSubPage.UpdateUI();
			break;
		case NRaceData::ATTACHING_DATA_TYPE_EFFECT:
			m_AttachCollisionSubPage.ShowWindow (FALSE);
			m_AttachObjectSubPage.ShowWindow (FALSE);
			m_AttachEffectSubPage.ShowWindow (TRUE);
			m_AttachEffectSubPage.SetAttachingIndex (dwPageIndex);
			m_AttachEffectSubPage.UpdateUI();
			break;
		case NRaceData::ATTACHING_DATA_TYPE_OBJECT:
			m_AttachCollisionSubPage.ShowWindow (FALSE);
			m_AttachObjectSubPage.ShowWindow (TRUE);
			m_AttachEffectSubPage.ShowWindow (FALSE);
			m_AttachObjectSubPage.SetAttachingIndex (dwPageIndex);
			m_AttachObjectSubPage.UpdateUI();
			break;
		case NRaceData::ATTACHING_DATA_TYPE_WING:
			m_AttachCollisionSubPage.ShowWindow (FALSE);
			m_AttachObjectSubPage.ShowWindow (TRUE);
			m_AttachEffectSubPage.ShowWindow (FALSE);
			m_AttachObjectSubPage.SetAttachingIndex (dwPageIndex);
			m_AttachObjectSubPage.UpdateUI();
			if (bWingMissing)
			{
				GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE)->EnableWindow (TRUE);
				CheckDlgButton (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE, FALSE);
				GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE)->EnableWindow (TRUE);
			}
			break;
		case NRaceData::ATTACHING_DATA_TYPE_HAIR:
			m_AttachCollisionSubPage.ShowWindow (FALSE);
			m_AttachObjectSubPage.ShowWindow (TRUE);
			m_AttachEffectSubPage.ShowWindow (FALSE);
			m_AttachObjectSubPage.SetAttachingIndex (dwPageIndex);
			m_AttachObjectSubPage.UpdateUI();
			GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE)->EnableWindow (FALSE);
			GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE)->EnableWindow (FALSE);
			break;
	}
}

/////////////////////////////////////////////////////////////////////////////
// CObjectModelPage message handlers

BOOL CObjectModelPage::OnCommand (WPARAM wParam, LPARAM lParam)
{
	switch (LOWORD (wParam))
	{
		case IDC_OBJECT_MODEL_ATTACHING_DATA:
			if (1 == HIWORD (wParam))
			{
				SelectAttachingDataPage (m_ctrlAttachingData.GetCurSel());
			}
			break;
		case IDC_OBJECT_MODEL_ATTACHING_BONE:
			if (1 == HIWORD (wParam))
			{
				CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
				CObjectData * pObjectData = pApplication->GetObjectData();
				CSceneObject * pSceneObject = pApplication->GetSceneObject();

				NRaceData::TAttachingData * pAttachingData;
				if (pObjectData->GetAttachingDataPointer (m_dwcurAttachingDataIndex, &pAttachingData))
				{
					CString strBoneName;
					m_ctrlAttachingBone.GetLBText (m_ctrlAttachingBone.GetCurSel(), strBoneName);
					if (strBoneName == "bone for wing inexistent")
						break;
					pAttachingData->strAttachingBoneName = strBoneName;
					pSceneObject->RefreshAttachingData();
				}
			}
			break;
		case IDC_OBJECT_MODEL_TYPE:
			SelectModelType (m_ctrlModelType.GetCurSel());
			break;
	}

	return CPageCtrl::OnCommand (wParam, lParam);
}

BOOL CObjectModelPage::LoadModelFile (const char * c_szPath)
{
	if (!c_szPath || !c_szPath[0])
		return FALSE;

	if (!CResourceManager::Instance().IsFileExist (c_szPath))
	{
		LogBoxf ("File not found.\n%s", c_szPath);
		return FALSE;
	}

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	pObjectData->Clear();
	if (pObjectData->SetModelThing (c_szPath) == false)
	{
		pObjectData->Clear();
		LogBoxf ("Could not load model.\n%s", c_szPath);
		return FALSE;
	}

	CFilename strName (c_szPath);
	strName = strName.NoPath();
	SetDlgItemText (IDC_OBJECT_MODEL_FILE_NAME, strName.c_str());

	pSceneObject->Refresh();
	pSceneObject->FitCamera();
	UpdateUI();
	ApplySpecularFromUI();
	return TRUE;
}

void CObjectModelPage::ApplySpecularFromUI()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();
	if (!pSceneObject)
		return;

	const BOOL bEnable = IsDlgButtonChecked (IDC_OBJECT_MODEL_SPECULAR) ? TRUE : FALSE;
	int iStep = m_ctrlSpecularPower.GetPos();
	if (iStep < 0)
		iStep = 0;
	if (iStep > 20)
		iStep = 20;

	const int iPower = iStep * 5;
	CString strPower;
	strPower.Format ("%d", iPower);
	SetDlgItemText (IDC_OBJECT_MODEL_SPECULAR_POWER_PRINT, strPower);
	pSceneObject->SetModelSpecular (bEnable, iPower);
}

void CObjectModelPage::ApplyColorGradeFromUI()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	const float fBrightness = (m_ctrlBrightness.GetPos() - 20) * 0.01f;
	const float fSaturation = m_ctrlSaturation.GetPos() * 0.01f;
	const float fContrast = 0.50f + m_ctrlContrast.GetPos() * 0.01f;
	const float fHue = (float) (m_ctrlHue.GetPos() - 180);
	const float fVibrance = m_ctrlVibrance.GetPos() * 0.01f;
	const float fSharpness = m_ctrlSharpness.GetPos() * 0.01f;

	CString strValue;
	strValue.Format ("%.2f", fBrightness);
	SetDlgItemText (IDC_OBJECT_MODEL_BRIGHTNESS_PRINT, strValue);
	strValue.Format ("%.2f", fSaturation);
	SetDlgItemText (IDC_OBJECT_MODEL_SATURATION_PRINT, strValue);
	strValue.Format ("%.2f", fContrast);
	SetDlgItemText (IDC_OBJECT_MODEL_CONTRAST_PRINT, strValue);
	strValue.Format ("%.0f", fHue);
	SetDlgItemText (IDC_OBJECT_MODEL_HUE_PRINT, strValue);
	strValue.Format ("%.2f", fVibrance);
	SetDlgItemText (IDC_OBJECT_MODEL_VIBRANCE_PRINT, strValue);
	strValue.Format ("%.2f", fSharpness);
	SetDlgItemText (IDC_OBJECT_MODEL_SHARPNESS_PRINT, strValue);

	if (pSceneObject)
		pSceneObject->SetColorGrade (fBrightness, fSaturation, fContrast, fHue, fVibrance, fSharpness);
}

void CObjectModelPage::OnCheckSpecular()
{
	ApplySpecularFromUI();
}

void CObjectModelPage::OnCheckGr2Animation()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();
	if (!pSceneObject)
		return;

	pSceneObject->SetPlayGr2Animation (IsDlgButtonChecked (IDC_OBJECT_MODEL_GR2_ANIMATION) ? TRUE : FALSE);
}

void CObjectModelPage::SetGuideChecked (BOOL bShow)
{
	CheckDlgButton (IDC_OBJECT_MODEL_SHOW_GRID, bShow ? BST_CHECKED : BST_UNCHECKED);
}

void CObjectModelPage::OnCheckShowGrid()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();
	if (!pSceneObject)
		return;

	pSceneObject->SetShowGuides (IsDlgButtonChecked (IDC_OBJECT_MODEL_SHOW_GRID) ? TRUE : FALSE);
}

static void RedrawViewportNow()
{
	static bool s_bInside = false;
	if (s_bInside)
		return;

	CFrameWnd * pFrame = (CFrameWnd *) AfxGetMainWnd();
	CWorldEditorView * pView = pFrame ? (CWorldEditorView *) pFrame->GetActiveView() : NULL;
	if (!pView)
		return;

	s_bInside = true;
	pView->Process();
	s_bInside = false;
}

bool CObjectModelPage::IsBackgroundPickerOpen() const
{
	return m_pBackgroundDlg && ::IsWindow (m_pBackgroundDlg->GetSafeHwnd()) && m_pBackgroundDlg->IsWindowVisible() != FALSE;
}

void CObjectModelPage::SetViewportColor (COLORREF color)
{
	if (m_bIgnoreBackground)
		return;

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();
	if (!pSceneObject)
		return;

	pSceneObject->SetBackgroundColor (
		GetRValue (color) / 255.0f,
		GetGValue (color) / 255.0f,
		GetBValue (color) / 255.0f);
	RedrawViewportNow();
}

void CObjectModelPage::OnBackgroundColor()
{
	CWnd * pMain = AfxGetMainWnd();
	if (!pMain)
		return;

	if (!m_pBackgroundDlg || !::IsWindow (m_pBackgroundDlg->GetSafeHwnd()))
	{
		if (m_pBackgroundDlg)
		{
			delete m_pBackgroundDlg;
			m_pBackgroundDlg = NULL;
		}

		m_kBackgroundObserver.m_pPage = this;
		m_pBackgroundDlg = new CGTColorDialogDlg (pMain);
		m_pBackgroundDlg->SetObserver (&m_kBackgroundObserver);
		m_bIgnoreBackground = true;
		m_pBackgroundDlg->Create (IDD_GTCOLORDIALOG_DIALOG, pMain);
		m_bIgnoreBackground = false;
	}

	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();
	const COLORREF crColor = pSceneObject ? pSceneObject->GetBackgroundColor() : RGB (124, 124, 124);

	m_pBackgroundDlg->SetWindowText ("Viewport");
	m_bIgnoreBackground = true;
	m_pBackgroundDlg->SetColor (crColor);
	m_bIgnoreBackground = false;

	CRect rcFrame;
	pMain->GetWindowRect (&rcFrame);
	m_pBackgroundDlg->SetWindowPos (&CWnd::wndTop, rcFrame.left + 80, rcFrame.top + 80, 0, 0, SWP_NOSIZE | SWP_SHOWWINDOW);
	m_pBackgroundDlg->ShowWindow (SW_SHOW);
}

void CObjectModelPage::OnBackgroundDefault()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();
	if (!pSceneObject)
		return;

	pSceneObject->ResetBackgroundColor();
	RedrawViewportNow();

	if (m_pBackgroundDlg && ::IsWindow (m_pBackgroundDlg->GetSafeHwnd()))
	{
		m_bIgnoreBackground = true;
		m_pBackgroundDlg->SetColor (pSceneObject->GetBackgroundColor());
		m_bIgnoreBackground = false;
	}
}

void CObjectModelPage::OnHScroll (UINT nSBCode, UINT nPos, CScrollBar * pScrollBar)
{
	if (pScrollBar)
	{
		const HWND hSlider = pScrollBar->GetSafeHwnd();
		if (hSlider == m_ctrlSpecularPower.GetSafeHwnd())
		{
			ApplySpecularFromUI();
			return;
		}
		if (hSlider == m_ctrlBrightness.GetSafeHwnd() || hSlider == m_ctrlSaturation.GetSafeHwnd() || hSlider == m_ctrlContrast.GetSafeHwnd() || hSlider == m_ctrlHue.GetSafeHwnd() || hSlider == m_ctrlVibrance.GetSafeHwnd() || hSlider == m_ctrlSharpness.GetSafeHwnd())
		{
			ApplyColorGradeFromUI();
			return;
		}
	}

	CPageCtrl::OnHScroll (nSBCode, nPos, pScrollBar);
}

void CObjectModelPage::OnLoadModel()
{
	DWORD dwFlag = OFN_NOCHANGEDIR | OFN_ENABLESIZING;
	const char* c_szFilter = "Granny Model Files (*.gr2)|*.gr2|*.*|All Files (*.*)|";
	CFileDialog FileOpener (TRUE, "Load Model Files", "", dwFlag, c_szFilter, this);

	if (TRUE == FileOpener.DoModal())
		LoadModelFile (FileOpener.GetPathName());
}

void CObjectModelPage::OnObjectModelSaveAttr()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();
	CFilename strModelFileName = pObjectData->GetModelFileName();
	strModelFileName = strModelFileName.NoPath();
	strModelFileName = strModelFileName.NoExtension();
	strModelFileName += ".txt";

	DWORD dwFlag = OFN_NOCHANGEDIR | OFN_ENABLESIZING;
	const char* c_szFilter = "Text Files (*.txt)|*.txt|*.*|All Files (*.*)|";
	CFileDialog FileOpener (FALSE, "Save Model Attribute Files", strModelFileName.c_str(), dwFlag, c_szFilter, this);

	if (TRUE == FileOpener.DoModal())
	{
		CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
		CSceneObject * pSceneObject = pApplication->GetSceneObject();
		pSceneObject->SaveAttrFile (FileOpener.GetPathName());
	}
}

void CObjectModelPage::OnLoadModelScript()
{
	DWORD dwFlag = OFN_NOCHANGEDIR | OFN_ENABLESIZING;
	const char* c_szFilter = "Model Script Files (*.msm)|*.msm|Text Files (*.txt)|*.txt|*.*|All Files (*.*)|";
	CFileDialog FileOpener (TRUE, "Load Model Script Files", "", dwFlag, c_szFilter, this);

	if (TRUE == FileOpener.DoModal())
	{
		CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
		CObjectData * pObjectData = pApplication->GetObjectData();
		CSceneObject * pSceneObject = pApplication->GetSceneObject();

		pObjectData->Clear();
		m_strLoadedPath = FileOpener.GetPathName();
		if (pObjectData->LoadModelScript (FileOpener.GetPathName()))
		{
			pSceneObject->Refresh();
			pSceneObject->FitCamera();
			//StringPath(FileOpener.GetPathName());
			std::string temp = m_strLoadedPath;
			StringPath (temp);
			SetDlgItemText (IDC_OBJECT_MODEL_SCRIPT_NAME, RemoveStartString (temp, "D:\\Ymir Work\\").c_str());
		}

		pSceneObject->MovePosition (0.0f, 0.0f);

		UpdateUI();
	}
}

void CObjectModelPage::OnSaveModelScript()
{
	DWORD dwFlag = OFN_OVERWRITEPROMPT  | OFN_NOCHANGEDIR | OFN_ENABLESIZING;
	0 | OFN_NOCHANGEDIR;
	const char* c_szFilter = "Model Script Files (*.msm)|*.msm|Text Files (*.txt)|*.txt|All Files (*.*)|*.*|";
	char fname[_MAX_FNAME];
	char ext[_MAX_EXT];
	_splitpath (m_strLoadedPath.c_str(), 0, 0, fname, ext);
	std::string strFile = fname;
	strFile += ext;
	CSaveFileDialog FileOpener (this, dwFlag, NULL, c_szFilter, NULL, strFile.c_str());

	if (TRUE == FileOpener.DoModal())
	{
		CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
		CObjectData * pObjectData = pApplication->GetObjectData();

		pObjectData->SaveModelScript (FileOpener.GetPathName());
		SetDlgItemText (IDC_OBJECT_MODEL_SCRIPT_NAME, RemoveStartString (FileOpener.GetPathName(), "D:\\Ymir Work\\").c_str());
	}
}

void CObjectModelPage::OnMakeCollisionData()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	DWORD dwIndex = pObjectData->CreateAttachingCollisionData();

	/////
	// Set Bone Name
	// NOTE : why? - [levites]
	NRaceData::TAttachingData * pAttachingData;
	if (pObjectData->GetAttachingDataPointer (m_dwcurAttachingDataIndex, &pAttachingData))
	{
		CString strBoneName;
		m_ctrlAttachingBone.GetLBText (0, strBoneName);
		pAttachingData->strAttachingBoneName = strBoneName;
	}
	/////

	pApplication->GetSceneObject()->BuildAttachingData();
	UpdateAttachedDataComboBox();
	SelectAttachingDataPage (dwIndex);
}

void CObjectModelPage::OnObjectModelMakeEffect()
{
	// TODO: Add your control notification handler code here
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	DWORD dwIndex = pObjectData->CreateAttachingEffectData();

	pApplication->GetSceneObject()->BuildAttachingData();
	UpdateAttachedDataComboBox();
	SelectAttachingDataPage (dwIndex);
}

void CObjectModelPage::OnMakeObject()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	DWORD dwIndex = pObjectData->CreateAttachingObjectData();

	pApplication->GetSceneObject()->BuildAttachingData();
	UpdateAttachedDataComboBox();
	SelectAttachingDataPage (dwIndex);
}

void CObjectModelPage::OnMakeHair()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	DWORD dwIndex = pObjectData->CreateAttachingHairData();

	NRaceData::TAttachingData * pAttachingData;
	if (pObjectData->GetAttachingDataPointer (dwIndex, &pAttachingData))
	{
		std::string strBone = "Bip01 Head";
		if (CB_ERR == m_ctrlAttachingBone.FindStringExact (-1, "Bip01 Head"))
		{
			for (int i = 0; i < m_ctrlAttachingBone.GetCount(); ++i)
			{
				CString strName;
				m_ctrlAttachingBone.GetLBText (i, strName);
				CString strLower = strName;
				strLower.MakeLower();
				if (strLower.Find ("head") >= 0)
				{
					strBone = (LPCSTR) strName;
					break;
				}
			}
		}
		pAttachingData->strAttachingBoneName = strBone;
		pAttachingData->isAttaching = TRUE;
	}

	pApplication->GetSceneObject()->BuildAttachingData();
	UpdateAttachedDataComboBox();
	SelectAttachingDataPage (dwIndex);
	m_AttachObjectSubPage.LoadModelFile();
}

void CObjectModelPage::OnMakeWing()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	DWORD dwIndex = pObjectData->CreateAttachingWingData();

	NRaceData::TAttachingData * pAttachingData;
	if (pObjectData->GetAttachingDataPointer (dwIndex, &pAttachingData))
	{
		std::string strBone;
		if (FirstWingBone (pSceneObject, &strBone))
		{
			pAttachingData->strAttachingBoneName = strBone;
			pAttachingData->isAttaching = TRUE;
		}
	}

	pSceneObject->BuildAttachingData();
	UpdateAttachedDataComboBox();
	SelectAttachingDataPage (dwIndex);
	m_AttachObjectSubPage.LoadModelFile();
}

void CObjectModelPage::OnOnClearOneAttachingData()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	pObjectData->DeleteOneAttachingData (m_ctrlAttachingData.GetCurSel());

	pSceneObject->BuildAttachingData();
	UpdateAttachedDataComboBox();
	UpdateUI();
}

void CObjectModelPage::OnClearAllAttachingData()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	pObjectData->DeleteAllAttachingData();
	pSceneObject->BuildAttachingData();
	UpdateAttachedDataComboBox();
	UpdateUI();
}

void CObjectModelPage::OnCheckAttachingBoneEnable()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	BOOL isAttachingBone = IsDlgButtonChecked (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE);
	if (isAttachingBone && 1 == m_ctrlAttachingBone.GetCount())
	{
		CString strShown;
		m_ctrlAttachingBone.GetLBText (0, strShown);
		if (strShown == "bone for wing inexistent")
		{
			CheckDlgButton (IDC_OBJECT_MODEL_ATTACHING_BONE_ENABLE, FALSE);
			GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE)->EnableWindow (TRUE);
			return;
		}
	}

	NRaceData::TAttachingData * pAttachingData;
	if (pObjectData->GetAttachingDataPointer (m_ctrlAttachingData.GetCurSel(), &pAttachingData))
	{
		pAttachingData->isAttaching = isAttachingBone;
		pApplication->GetSceneObject()->RefreshAttachingData();
	}

	GetDlgItem (IDC_OBJECT_MODEL_ATTACHING_BONE)->EnableWindow (isAttachingBone);
}

void CObjectModelPage::OnCheckShowingMainCharacterFlag()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	pSceneObject->ShowMainCharacter (IsDlgButtonChecked (IDC_OBJECT_MODEL_SHOW_MAIN_CHARACTER));
}

void CObjectModelPage::OnCheckShowingCollisionDataFlag()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication->GetSceneObject();

	pSceneObject->ShowCollisionData (IsDlgButtonChecked (IDC_OBJECT_MODEL_SHOW_COLLISION_DATA));
}

void CObjectModelPage::OnModelNew()
{
	OnLoadModel();
}

namespace
{
	const int c_iSashRaceCount = 9;

	int SashRaceFromModelPath (const char * c_szPath)
	{
		if (!c_szPath || !c_szPath[0])
			return -1;

		char szPath[1024];
		strncpy (szPath, c_szPath, sizeof (szPath) - 1);
		szPath[sizeof (szPath) - 1] = 0;
		for (char * p = szPath; *p; ++p)
			*p = (char) tolower ((unsigned char) *p);

		int iBase = -1;
		if (strstr (szPath, "wolfman") || strstr (szPath, "lycan"))
			return 8;
		if (strstr (szPath, "assassin") || strstr (szPath, "ninja"))
			iBase = 0;
		else if (strstr (szPath, "warrior"))
			iBase = 2;
		else if (strstr (szPath, "sura"))
			iBase = 4;
		else if (strstr (szPath, "shaman"))
			iBase = 6;
		else
			return -1;

		const bool bFemale =
			NULL != strstr (szPath, "female") || NULL != strstr (szPath, "woman") ||
			NULL != strstr (szPath, "_w.") || NULL != strstr (szPath, "_w\\") || NULL != strstr (szPath, "_w/") ||
			NULL != strstr (szPath, "_f.") || NULL != strstr (szPath, "_f\\") || NULL != strstr (szPath, "_f/") ||
			NULL != strstr (szPath, "\\pc2\\") || NULL != strstr (szPath, "/pc2/");
		return iBase + (bFemale ? 1 : 0);
	}

	bool ReadSashPercent (CWnd * pWnd, int iControl, int * piValue)
	{
		CString strValue;
		pWnd->GetDlgItemText (iControl, strValue);
		strValue.Trim();
		if (strValue.IsEmpty())
			return false;

		for (int i = 0; i < strValue.GetLength(); ++i)
		{
			if (!isdigit ((unsigned char) strValue[i]))
				return false;
		}

		const int iValue = atoi (strValue);
		if (iValue < 1 || iValue > 300)
			return false;

		*piValue = iValue;
		return true;
	}
}

class CSashScaleDialog : public CDialog
{
	public:
		enum { IDD = IDD_SASH_SCALE };

		CSashScaleDialog (CWnd * pParent = NULL) : CDialog (CSashScaleDialog::IDD, pParent), m_bLoading (false) {}
		void ShowAndSync();

	protected:
		virtual BOOL OnInitDialog();
		virtual void OnOK();
		virtual void OnCancel();
		virtual BOOL OnCommand (WPARAM wParam, LPARAM lParam);
		afx_msg void OnTimer (UINT_PTR nIDEvent);
		afx_msg void OnEditChange (UINT nID);
		afx_msg void OnRace (UINT nID);
		DECLARE_MESSAGE_MAP()

		void LoadFields();
		void ApplyNow();
		void SyncRaceFromModel();
		int SelectedRace() const;

		std::string m_strModelPath;
		bool m_bLoading;
};

BEGIN_MESSAGE_MAP (CSashScaleDialog, CDialog)
	ON_WM_TIMER()
	ON_CONTROL_RANGE (BN_CLICKED, IDC_SASH_SCALE_RACE_0, IDC_SASH_SCALE_RACE_8, OnRace)
END_MESSAGE_MAP()

BOOL CSashScaleDialog::OnInitDialog()
{
	CDialog::OnInitDialog();
	m_bLoading = true;
	LoadFields();
	m_bLoading = false;
	SyncRaceFromModel();
	return TRUE;
}

void CSashScaleDialog::OnOK()
{
	ApplyNow();
}

void CSashScaleDialog::OnCancel()
{
	ShowWindow (SW_HIDE);
}

void CSashScaleDialog::ShowAndSync()
{
	if (!GetSafeHwnd())
		return;

	ShowWindow (SW_SHOW);
	SetForegroundWindow();
	SyncRaceFromModel();
}

void CSashScaleDialog::OnTimer (UINT_PTR nIDEvent)
{
	if (1 == nIDEvent)
	{
		KillTimer (1);
		ApplyNow();
		return;
	}

	CDialog::OnTimer (nIDEvent);
}

static int RaceFromSashEdit (UINT nID)
{
	if (nID >= IDC_SASH_SCALE_Z_0 && nID <= IDC_SASH_SCALE_Z_8)
		return (int) (nID - IDC_SASH_SCALE_Z_0);
	if (nID >= IDC_SASH_SCALE_Y_0 && nID <= IDC_SASH_SCALE_Y_8)
		return (int) (nID - IDC_SASH_SCALE_Y_0);
	if (nID >= IDC_SASH_SCALE_X_0 && nID <= IDC_SASH_SCALE_X_8)
		return (int) (nID - IDC_SASH_SCALE_X_0);
	return -1;
}

BOOL CSashScaleDialog::OnCommand (WPARAM wParam, LPARAM lParam)
{
	const UINT nCode = HIWORD (wParam);
	const UINT nID = LOWORD (wParam);
	const BOOL bHandled = CDialog::OnCommand (wParam, lParam);
	if (!m_bLoading && nCode == EN_CHANGE && nID >= IDC_SASH_SCALE_X_0 && nID <= IDC_SASH_SCALE_Z_8)
		OnEditChange (nID);
	return bHandled;
}

void CSashScaleDialog::OnEditChange (UINT nID)
{
	if (m_bLoading)
		return;

	const int iRace = RaceFromSashEdit (nID);
	if (iRace >= 0)
	{
		m_bLoading = true;
		CheckRadioButton (IDC_SASH_SCALE_RACE_0, IDC_SASH_SCALE_RACE_8, IDC_SASH_SCALE_RACE_0 + iRace);
		m_bLoading = false;
	}

	ApplyNow();
}

void CSashScaleDialog::OnRace (UINT)
{
	if (m_bLoading)
		return;

	ApplyNow();
}

int CSashScaleDialog::SelectedRace() const
{
	const int iID = GetCheckedRadioButton (IDC_SASH_SCALE_RACE_0, IDC_SASH_SCALE_RACE_8);
	if (iID < IDC_SASH_SCALE_RACE_0 || iID > IDC_SASH_SCALE_RACE_8)
		return 0;

	return iID - IDC_SASH_SCALE_RACE_0;
}

void CSashScaleDialog::LoadFields()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication ? pApplication->GetSceneObject() : NULL;
	const int iRace = pSceneObject ? pSceneObject->GetSashScaleRace() : 0;

	for (int i = 0; i < c_iSashRaceCount; ++i)
	{
		int iX = 100;
		int iY = 100;
		int iZ = 100;
		if (pSceneObject)
			pSceneObject->GetSashScale (i, &iX, &iY, &iZ);

		SetDlgItemInt (IDC_SASH_SCALE_X_0 + i, iX, FALSE);
		SetDlgItemInt (IDC_SASH_SCALE_Y_0 + i, iY, FALSE);
		SetDlgItemInt (IDC_SASH_SCALE_Z_0 + i, iZ, FALSE);
	}

	CheckRadioButton (IDC_SASH_SCALE_RACE_0, IDC_SASH_SCALE_RACE_8, IDC_SASH_SCALE_RACE_0 + iRace);
}

void CSashScaleDialog::ApplyNow()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CSceneObject * pSceneObject = pApplication ? pApplication->GetSceneObject() : NULL;
	if (!pSceneObject)
		return;

	for (int i = 0; i < c_iSashRaceCount; ++i)
	{
		int iX = 0;
		int iY = 0;
		int iZ = 0;
		if (!ReadSashPercent (this, IDC_SASH_SCALE_X_0 + i, &iX))
			continue;
		if (!ReadSashPercent (this, IDC_SASH_SCALE_Y_0 + i, &iY))
			continue;
		if (!ReadSashPercent (this, IDC_SASH_SCALE_Z_0 + i, &iZ))
			continue;

		pSceneObject->SetSashScale (i, iX, iY, iZ);
	}

	pSceneObject->SetSashScaleRace (SelectedRace());
}

void CSashScaleDialog::SyncRaceFromModel()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication ? pApplication->GetObjectData() : NULL;
	const char * c_szPath = (pObjectData) ? pObjectData->GetModelFileName() : "";
	if (!c_szPath)
		c_szPath = "";

	if (m_strModelPath == c_szPath)
		return;

	m_strModelPath = c_szPath;
	const int iRace = SashRaceFromModelPath (c_szPath);
	if (iRace < 0)
		return;

	m_bLoading = true;
	CheckRadioButton (IDC_SASH_SCALE_RACE_0, IDC_SASH_SCALE_RACE_8, IDC_SASH_SCALE_RACE_0 + iRace);
	m_bLoading = false;
	ApplyNow();
}

CObjectModelPage::~CObjectModelPage()
{
	if (m_pBackgroundDlg)
	{
		delete m_pBackgroundDlg;
		m_pBackgroundDlg = NULL;
	}
	if (m_pSashScaleDlg)
	{
		if (m_pSashScaleDlg->GetSafeHwnd())
			m_pSashScaleDlg->DestroyWindow();
		delete m_pSashScaleDlg;
		m_pSashScaleDlg = NULL;
	}
}

void CObjectModelPage::OnSashScale()
{
	if (!m_pSashScaleDlg)
	{
		m_pSashScaleDlg = new CSashScaleDialog();
		if (!m_pSashScaleDlg->Create (IDD_SASH_SCALE, AfxGetMainWnd()))
		{
			delete m_pSashScaleDlg;
			m_pSashScaleDlg = NULL;
			return;
		}
	}

	m_pSashScaleDlg->ShowAndSync();
}
