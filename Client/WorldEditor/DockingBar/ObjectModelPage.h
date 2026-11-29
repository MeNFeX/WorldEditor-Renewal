#if !defined(AFX_OBJECTMODELPAGE_H__551B4B04_0E74_4272_8C9D_BAA88EEB84E0__INCLUDED_)
#define AFX_OBJECTMODELPAGE_H__551B4B04_0E74_4272_8C9D_BAA88EEB84E0__INCLUDED_

#pragma once

// ObjectModelPage.h : header file
//

// Test Code
#include "ObjectModelTypeCharacterSubPage.h"
#include "ObjectModelTypeEquipmentSubPage.h"
#include "ObjectModelCollisionSubPage.h"
#include "ObjectModelAttachObjectSubPage.h"
#include "ObjectModelAttachEffectSubPage.h"
#include "../UI/GTColorDialogDlg.h"

class CSashScaleDialog;

/////////////////////////////////////////////////////////////////////////////
// CObjectModelPage dialog

class CObjectModelPage : public CPageCtrl
{
		// Construction
	public:
		CObjectModelPage (CWnd* pParent = NULL);  // standard constructor
		BOOL Create (CWnd * pParent);

		void Initialize();
		void UpdateUI();
		BOOL LoadModelFile (const char * c_szPath);
		void SetGuideChecked (BOOL bShow);
		void SetViewportColor (COLORREF color);
		bool IsBackgroundPickerOpen() const;
		~CObjectModelPage();

		// Dialog Data
		//{{AFX_DATA(CObjectModelPage)
		enum { IDD = IDD_OBJECT_MODEL };
		CComboBox	m_ctrlModelType;
		//}}AFX_DATA


		// Overrides
		// ClassWizard generated virtual function overrides
		//{{AFX_VIRTUAL(CObjectModelPage)
	protected:
		virtual void DoDataExchange (CDataExchange* pDX);   // DDX/DDV support
		virtual BOOL OnCommand (WPARAM wParam, LPARAM lParam);
		//}}AFX_VIRTUAL

		// Implementation
	protected:
		BOOL CreateModelTypePages();
		BOOL CreateAttachingPages();

		void UpdateAttachedDataComboBox();
		void UpdateBoneComboBox();
		void UpdateWingBoneComboBox();

		void SelectModelType (DWORD dwModeIndex);
		void SelectAttachingDataPage (DWORD dwPageIndex);
		void ApplySpecularFromUI();
		void ApplyColorGradeFromUI();

		// Generated message map functions
		//{{AFX_MSG(CObjectModelPage)
		afx_msg void OnLoadModel();
		afx_msg void OnSaveModelScript();
		afx_msg void OnLoadModelScript();
		afx_msg void OnMakeCollisionData();
		afx_msg void OnCheckShowingMainCharacterFlag();
		afx_msg void OnClearAllAttachingData();
		afx_msg void OnOnClearOneAttachingData();
		afx_msg void OnCheckAttachingBoneEnable();
		afx_msg void OnCheckShowingCollisionDataFlag();
		afx_msg void OnMakeObject();
		afx_msg void OnMakeHair();
		afx_msg void OnMakeWing();
		afx_msg void OnSashScale();
		afx_msg void OnObjectModelMakeEffect();
		afx_msg void OnObjectModelSaveAttr();
		afx_msg void OnModelNew();
		afx_msg void OnCheckSpecular();
		afx_msg void OnCheckGr2Animation();
		afx_msg void OnCheckShowGrid();
		afx_msg void OnBackgroundColor();
		afx_msg void OnBackgroundDefault();
		afx_msg void OnHScroll (UINT nSBCode, UINT nPos, CScrollBar * pScrollBar);
		//}}AFX_MSG
		DECLARE_MESSAGE_MAP()

	protected:
		CObjectModelTypeCharacterSubPage m_TypeCharacterSubPage;
		CObjectModelTypeEquipmentSubPage m_TypeEquipmentSubPage;
		CObjectModelCollisionSubPage m_AttachCollisionSubPage;
		CObjectModelAttachObjectSubPage m_AttachObjectSubPage;
		CObjectModelAttachEffectSubPage m_AttachEffectSubPage;

		DWORD m_dwcurAttachingDataIndex;

		CComboBox m_ctrlAttachingData;
		CComboBox m_ctrlAttachingBone;
		CSliderCtrl m_ctrlSpecularPower;
		CSliderCtrl m_ctrlBrightness;
		CSliderCtrl m_ctrlSaturation;
		CSliderCtrl m_ctrlContrast;
		CSliderCtrl m_ctrlHue;
		CSliderCtrl m_ctrlVibrance;
		CSliderCtrl m_ctrlSharpness;

		class CBackgroundColorObserver : public CGTColorDialogDlg::IObserver
		{
			public:
				CObjectModelPage * m_pPage;
				virtual void SendColor (COLORREF & rColor);
		};

		CBackgroundColorObserver m_kBackgroundObserver;
		CGTColorDialogDlg * m_pBackgroundDlg;
		CSashScaleDialog * m_pSashScaleDlg;
		bool m_bIgnoreBackground;

		std::string m_strLoadedPath;
};

//{{AFX_INSERT_LOCATION}}
// Microsoft Visual C++ will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_OBJECTMODELPAGE_H__551B4B04_0E74_4272_8C9D_BAA88EEB84E0__INCLUDED_)
