// mapterraintexturepreview.cpp : implementation file
//

#include "StdAfx.h"
#include "../WorldEditor.h"
#include "mapterraintexturepreview.h"
#include "../DataCtrl/MapAccessorTerrain.h"
#include "../DataCtrl/ImageD3D.h"
#include "../../EterLib/ResourceManager.h"
#include "../../EterPack/EterPackManager.h"

#ifdef _DEBUG
	#define new DEBUG_NEW
	#undef THIS_FILE
	static char THIS_FILE[] = __FILE__;
#endif

/////////////////////////////////////////////////////////////////////////////
// CMapTerrainTexturePreview

CMapTerrainTexturePreview::CMapTerrainTexturePreview()
{
}

CMapTerrainTexturePreview::~CMapTerrainTexturePreview()
{
}

BEGIN_MESSAGE_MAP (CMapTerrainTexturePreview, CWnd)
	//{{AFX_MSG_MAP(CMapTerrainTexturePreview)
	ON_WM_PAINT()
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CMapTerrainTexturePreview message handlers

BOOL CMapTerrainTexturePreview::Create()
{
	CRect rect;
	GetClientRect (&rect);
	if (!m_DIB.Create (NULL, rect.Width(), rect.Height()))
		return FALSE;

	DWORD * pdwDst = (DWORD *) m_DIB.GetPointer();
	if (pdwDst && rect.Width() > 0 && rect.Height() > 0)
		memset (pdwDst, 0, rect.Width() * rect.Height() * 4);
	return TRUE;
}

/////////////////////////////////////////////////////////////////////////////
// CMapTerrainTexturePreview message handlers

void CMapTerrainTexturePreview::ClearPreview()
{
	DWORD * pdwDst = (DWORD *) m_DIB.GetPointer();
	const int dibW = m_DIB.GetWidth();
	const int dibH = m_DIB.GetHeight();
	if (pdwDst && dibW > 0 && dibH > 0)
		memset (pdwDst, 0, dibW * dibH * 4);
}

void CMapTerrainTexturePreview::UpdatePreview (int nTexNum)
{
	CRect rcClient;
	GetClientRect (&rcClient);
	if (rcClient.Width() > 0 && rcClient.Height() > 0 &&
		(rcClient.Width() != m_DIB.GetWidth() || rcClient.Height() != m_DIB.GetHeight()))
	{
		m_DIB.Create (NULL, rcClient.Width(), rcClient.Height());
	}

	CTextureSet * pTextureSet = CTerrain::GetTextureSet();
	const int dibW = m_DIB.GetWidth();
	const int dibH = m_DIB.GetHeight();
	DWORD * pdwDst = (DWORD *) m_DIB.GetPointer();

	if (nTexNum == 0 || !pdwDst || dibW <= 0 || dibH <= 0 || !ms_lpd3dDevice)
	{
		ClearPreview();
		Invalidate (TRUE);
		return;
	}

	CGraphicImageInstance & rImageInstance = pTextureSet->GetTexture (nTexNum).ImageInstance;
	CGraphicImage * pImage = rImageInstance.GetGraphicImagePointer();
	if (!pImage || !pImage->GetFileName() || !pImage->GetFileName()[0])
	{
		ClearPreview();
		Invalidate (TRUE);
		return;
	}
	CMappedFile kFile;
	LPCVOID pvData = NULL;
	if (!CEterPackManager::Instance().Get (kFile, pImage->GetFileName(), &pvData) || !pvData || kFile.Size() <= 0)
	{
		TraceError ("The file [%s] doesn't exist", pImage->GetFileName());
		ClearPreview();
		Invalidate (TRUE);
		return;
	}

	D3DXIMAGE_INFO kInfo;
	if (FAILED (D3DXGetImageInfoFromFileInMemory (pvData, (UINT) kFile.Size(), &kInfo)) || kInfo.Width == 0 || kInfo.Height == 0)
	{
		TraceError ("The file [%s] could not be decoded", pImage->GetFileName());
		ClearPreview();
		Invalidate (TRUE);
		return;
	}

	const UINT uSrcW = kInfo.Width > 512 ? 512 : kInfo.Width;
	const UINT uSrcH = kInfo.Height > 512 ? 512 : kInfo.Height;
	LPDIRECT3DTEXTURE9 pkTex = NULL;
	HRESULT hrTex = D3DXCreateTextureFromFileInMemoryEx (
			ms_lpd3dDevice,
			pvData,
			(UINT) kFile.Size(),
			uSrcW,
			uSrcH,
			1,
			0,
			D3DFMT_A8R8G8B8,
			D3DPOOL_SYSTEMMEM,
			D3DX_FILTER_TRIANGLE,
			D3DX_FILTER_NONE,
			0,
			NULL,
			NULL,
			&pkTex);
	if (FAILED (hrTex))
	{
		hrTex = D3DXCreateTextureFromFileInMemoryEx (
				ms_lpd3dDevice,
				pvData,
				(UINT) kFile.Size(),
				uSrcW,
				uSrcH,
				1,
				0,
				D3DFMT_A8R8G8B8,
				D3DPOOL_SCRATCH,
				D3DX_FILTER_TRIANGLE,
				D3DX_FILTER_NONE,
				0,
				NULL,
				NULL,
				&pkTex);
	}
	if (FAILED (hrTex) || !pkTex)
	{
		TraceError ("The file [%s] could not be decoded", pImage->GetFileName());
		ClearPreview();
		Invalidate (TRUE);
		return;
	}

	LPDIRECT3DSURFACE9 pkSrc = NULL;
	LPDIRECT3DSURFACE9 surface = NULL;
	if (FAILED (pkTex->GetSurfaceLevel (0, &pkSrc)) || !pkSrc || !ImageCreateSurface (ms_lpd3dDevice, dibW, dibH, &surface) ||
		FAILED (D3DXLoadSurfaceFromSurface (surface, NULL, NULL, pkSrc, NULL, NULL, D3DX_FILTER_TRIANGLE, 0)))
	{
		if (pkSrc)
			pkSrc->Release();
		pkTex->Release();
		if (surface)
			surface->Release();
		TraceError ("The file [%s] could not be decoded", pImage->GetFileName());
		ClearPreview();
		Invalidate (TRUE);
		return;
	}
	pkSrc->Release();
	pkTex->Release();

	D3DLOCKED_RECT lock;
	if (SUCCEEDED (surface->LockRect (&lock, NULL, D3DLOCK_READONLY)) && lock.pBits)
	{
		for (int y = 0; y < dibH; ++y)
		{
			const DWORD * row = (const DWORD *) ((const BYTE *) lock.pBits + y * lock.Pitch);
			for (int x = 0; x < dibW; ++x)
				pdwDst[x + y * dibW] = (row[x] & 0x00ffffff) | 0xff000000;
		}
		surface->UnlockRect();
	}
	else
	{
		ClearPreview();
	}
	surface->Release();
	Invalidate (TRUE);
}

void CMapTerrainTexturePreview::OnPaint()
{
	CPaintDC dc (this);

	if (m_DIB.GetPointer())
		m_DIB.Put (dc.GetSafeHdc(), 0, 0);
}
