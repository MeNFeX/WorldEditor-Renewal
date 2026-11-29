#include "StdAfx.h"
#include "../EterBase/Stl.h"
#include "GrpRenderTargetTexture.h"
#include "StateManager.h"
#include "ShaderManager.h"
#include "GrpImageInstance.h"
#include "../EterPythonLib/PythonGraphic.h"

namespace
{
	void UnbindRenderTargetSRVs(ID3D11DeviceContext* pCtx)
	{
		if (!pCtx)
			return;

		ID3D11ShaderResourceView* nullSRVs[8] = {};
		pCtx->PSSetShaderResources(0, 8, nullSRVs);
		if (SHADERMANAGER.IsInitialized())
		{
			SHADERMANAGER.InvalidateShaderResourceSlots(0, 8);
			SHADERMANAGER.SetShaderResource(0, NULL);
		}
	}
}

CGraphicRenderTargetTexture::CGraphicRenderTargetTexture()
	: m_oldViewportCount(1)
	, m_colorFormat(DXGI_FORMAT_UNKNOWN)
	, m_depthFormat(DXGI_FORMAT_UNKNOWN)
{
	Initialize();
	memset(&m_renderRect, 0, sizeof(m_renderRect));
	memset(&m_oldViewport, 0, sizeof(m_oldViewport));
}

CGraphicRenderTargetTexture::~CGraphicRenderTargetTexture()
{
	Reset();
}

void CGraphicRenderTargetTexture::Reset()
{
	ReleaseTextures();
	m_colorFormat = DXGI_FORMAT_UNKNOWN;
	m_depthFormat = DXGI_FORMAT_UNKNOWN;
}

void CGraphicRenderTargetTexture::ReleaseTextures()
{
	UnbindRenderTargetSRVs(ms_pContext);
	safe_release(m_lpd3dRenderTexture);
	safe_release(m_lpd3dRenderTargetSurface);
	safe_release(m_lpd3dDepthSurface);
	safe_release(m_lpd3dRenderSRV);
	safe_release(m_lpd3dOriginalRenderTarget);
	safe_release(m_lpd3dOldDepthBufferSurface);
	memset(&m_renderRect, 0, sizeof(m_renderRect));
}

bool CGraphicRenderTargetTexture::Create(const int width, const int height, const DXGI_FORMAT texFormat, const DXGI_FORMAT depthFormat)
{
	Reset();

	if (width < 1 || height < 1 || !ms_pDevice)
	{
		TraceError("CGraphicRenderTargetTexture::Create: invalid size/device %dx%d", width, height);
		return false;
	}

	m_width = width;
	m_height = height;
	m_colorFormat = texFormat;
	m_depthFormat = depthFormat;

	if (!CreateRenderTexture(width, height, texFormat))
		return false;

	if (!CreateRenderDepthStencil(width, height, depthFormat))
		return false;

	m_bEmpty = false;
	return true;
}

void CGraphicRenderTargetTexture::CreateTextures()
{
	if (m_width < 1 || m_height < 1)
		return;

	if (CreateRenderTexture(m_width, m_height, m_colorFormat))
		CreateRenderDepthStencil(m_width, m_height, m_depthFormat);
}

bool CGraphicRenderTargetTexture::CreateRenderTexture(const int width, const int height, DXGI_FORMAT format)
{
	if (!ms_pDevice || width < 1 || height < 1)
		return false;

	safe_release(m_lpd3dRenderSRV);
	safe_release(m_lpd3dRenderTargetSurface);
	safe_release(m_lpd3dRenderTexture);

	if (format == DXGI_FORMAT_UNKNOWN)
		format = DXGI_FORMAT_B8G8R8A8_UNORM;
	m_colorFormat = format;
	const DXGI_FORMAT dxgiFmt = format;
	m_Format = dxgiFmt;

	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = (UINT)width;
	texDesc.Height = (UINT)height;
	texDesc.MipLevels = 1;
	texDesc.ArraySize = 1;
	texDesc.Format = dxgiFmt;
	texDesc.SampleDesc.Count = 1;
	texDesc.SampleDesc.Quality = 0;
	texDesc.Usage = D3D11_USAGE_DEFAULT;
	texDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

	HRESULT hr = ms_pDevice->CreateTexture2D(&texDesc, NULL, &m_lpd3dRenderTexture);
	if (FAILED(hr) || !m_lpd3dRenderTexture)
	{
		TraceError("CGraphicRenderTargetTexture::CreateRenderTexture: CreateTexture2D %dx%d hr=0x%08X", width, height, hr);
		return false;
	}

	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
	rtvDesc.Format = dxgiFmt;
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
	hr = ms_pDevice->CreateRenderTargetView(m_lpd3dRenderTexture, &rtvDesc, &m_lpd3dRenderTargetSurface);
	if (FAILED(hr) || !m_lpd3dRenderTargetSurface)
	{
		TraceError("CGraphicRenderTargetTexture::CreateRenderTexture: CreateRTV hr=0x%08X", hr);
		safe_release(m_lpd3dRenderTexture);
		return false;
	}

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = dxgiFmt;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;
	hr = ms_pDevice->CreateShaderResourceView(m_lpd3dRenderTexture, &srvDesc, &m_lpd3dRenderSRV);
	if (FAILED(hr) || !m_lpd3dRenderSRV)
	{
		TraceError("CGraphicRenderTargetTexture::CreateRenderTexture: CreateSRV hr=0x%08X", hr);
		safe_release(m_lpd3dRenderTargetSurface);
		safe_release(m_lpd3dRenderTexture);
		return false;
	}

	m_width = width;
	m_height = height;
	m_bEmpty = false;
	return true;
}

bool CGraphicRenderTargetTexture::CreateRenderDepthStencil(const int width, const int height, DXGI_FORMAT format)
{
	if (!ms_pDevice || width < 1 || height < 1)
		return false;

	safe_release(m_lpd3dDepthSurface);
	if (format == DXGI_FORMAT_UNKNOWN)
		format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	m_depthFormat = format;

	DXGI_FORMAT depthFmt = format;
	ID3D11Texture2D* pDepthTex = NULL;

	for (int iPass = 0; iPass < 2; ++iPass)
	{
		if (iPass == 1)
			depthFmt = DXGI_FORMAT_D24_UNORM_S8_UINT;

		D3D11_TEXTURE2D_DESC depthDesc = {};
		depthDesc.Width = (UINT)width;
		depthDesc.Height = (UINT)height;
		depthDesc.MipLevels = 1;
		depthDesc.ArraySize = 1;
		depthDesc.Format = depthFmt;
		depthDesc.SampleDesc.Count = 1;
		depthDesc.Usage = D3D11_USAGE_DEFAULT;
		depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

		HRESULT hr = ms_pDevice->CreateTexture2D(&depthDesc, NULL, &pDepthTex);
		if (FAILED(hr) || !pDepthTex)
		{
			if (iPass == 0)
				continue;
			TraceError("CGraphicRenderTargetTexture::CreateRenderDepthStencil: CreateTexture2D hr=0x%08X", hr);
			return false;
		}

		D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
		dsvDesc.Format = depthFmt;
		dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
		hr = ms_pDevice->CreateDepthStencilView(pDepthTex, &dsvDesc, &m_lpd3dDepthSurface);
		pDepthTex->Release();
		pDepthTex = NULL;

		if (SUCCEEDED(hr) && m_lpd3dDepthSurface)
			return true;

		if (iPass == 1)
		{
			TraceError("CGraphicRenderTargetTexture::CreateRenderDepthStencil: CreateDSV hr=0x%08X", hr);
			return false;
		}
	}

	return false;
}

bool CGraphicRenderTargetTexture::SetRenderTarget()
{
	if (!ms_pContext || !m_lpd3dRenderTargetSurface)
	{
		TraceError("CGraphicRenderTargetTexture::SetRenderTarget: missing context/RTV");
		return false;
	}

	UnbindRenderTargetSRVs(ms_pContext);

	safe_release(m_lpd3dOriginalRenderTarget);
	safe_release(m_lpd3dOldDepthBufferSurface);

	ms_pContext->OMGetRenderTargets(1, &m_lpd3dOriginalRenderTarget, &m_lpd3dOldDepthBufferSurface);

	m_oldViewportCount = 1;
	ms_pContext->RSGetViewports(&m_oldViewportCount, &m_oldViewport);

	ms_pContext->OMSetRenderTargets(1, &m_lpd3dRenderTargetSurface, m_lpd3dDepthSurface);

	D3D11_VIEWPORT vp = {};
	vp.Width = (float)m_width;
	vp.Height = (float)m_height;
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	ms_pContext->RSSetViewports(1, &vp);
	return true;
}

void CGraphicRenderTargetTexture::ResetRenderTarget()
{
	if (!ms_pContext)
		return;

	UnbindRenderTargetSRVs(ms_pContext);

	// Never restore a null OM target (shadow depth-only / lost backup → hall-of-mirrors).
	ID3D11RenderTargetView* pRestoreRTV = m_lpd3dOriginalRenderTarget;
	ID3D11DepthStencilView* pRestoreDSV = m_lpd3dOldDepthBufferSurface;
	if (!pRestoreRTV)
		pRestoreRTV = CGraphicBase::GetRenderTargetView();
	if (!pRestoreDSV)
		pRestoreDSV = CGraphicBase::GetDepthStencilView();

	ms_pContext->OMSetRenderTargets(1, &pRestoreRTV, pRestoreDSV);

	if (m_oldViewportCount > 0 && (m_oldViewport.Width > 0.0f || m_oldViewport.Height > 0.0f))
		ms_pContext->RSSetViewports(1, &m_oldViewport);

	safe_release(m_lpd3dOriginalRenderTarget);
	safe_release(m_lpd3dOldDepthBufferSurface);
}

void CGraphicRenderTargetTexture::SetRenderingRect(RECT* rect)
{
	if (rect)
		m_renderRect = *rect;
}

RECT* CGraphicRenderTargetTexture::GetRenderingRect()
{
	return &m_renderRect;
}

ID3D11ShaderResourceView* CGraphicRenderTargetTexture::GetRenderTargetTexture() const
{
	return m_lpd3dRenderSRV;
}

void CGraphicRenderTargetTexture::Clear()
{
	Clear(0.0f, 0.0f, 0.0f, 1.0f);
}

void CGraphicRenderTargetTexture::Clear(float r, float g, float b, float a)
{
	if (!ms_pContext)
		return;

	ID3D11RenderTargetView* pRTV = NULL;
	ID3D11DepthStencilView* pDSV = NULL;
	ms_pContext->OMGetRenderTargets(1, &pRTV, &pDSV);

	const float clearColor[4] = { r, g, b, a };
	if (pRTV)
	{
		ms_pContext->ClearRenderTargetView(pRTV, clearColor);
		pRTV->Release();
	}
	if (pDSV)
	{
		ms_pContext->ClearDepthStencilView(pDSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
		pDSV->Release();
	}
}

void CGraphicRenderTargetTexture::Render(bool bAlphaBlend) const
{
	if (!m_lpd3dRenderSRV)
		return;

	const float su = 0.0f;
	const float sv = 0.0f;
	const float eu = 1.0f;
	const float ev = 1.0f;

	TPDTVertex pVertices[4];
	pVertices[0].position = TPosition(m_renderRect.left - 0.5f, m_renderRect.top - 0.5f, 0.0f);
	pVertices[0].texCoord = TTextureCoordinate(su, sv);
	pVertices[0].diffuse = 0xffffffff;

	pVertices[1].position = TPosition(m_renderRect.right - 0.5f, m_renderRect.top - 0.5f, 0.0f);
	pVertices[1].texCoord = TTextureCoordinate(eu, sv);
	pVertices[1].diffuse = 0xffffffff;

	pVertices[2].position = TPosition(m_renderRect.left - 0.5f, m_renderRect.bottom - 0.5f, 0.0f);
	pVertices[2].texCoord = TTextureCoordinate(su, ev);
	pVertices[2].diffuse = 0xffffffff;

	pVertices[3].position = TPosition(m_renderRect.right - 0.5f, m_renderRect.bottom - 0.5f, 0.0f);
	pVertices[3].texCoord = TTextureCoordinate(eu, ev);
	pVertices[3].diffuse = 0xffffffff;

	if (!SetPDTStream(pVertices, 4))
		return;

	SetDefaultIndexBuffer(DEFAULT_IB_FILL_RECT);

#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	// Immediate RT blit must not sit under a later deferred-batch flush of
	// the same UI layer (button underlays would cover character previews).
	CGraphicImageInstance::FlushDeferredUIBatch();
#endif

	SHADERMANAGER.BeginUI();
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, bAlphaBlend ? TRUE : FALSE);
	if (bAlphaBlend)
	{
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	}
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.CommitRenderState();
	SHADERMANAGER.CommitChanges();
	SHADERMANAGER.SetShaderResource(0, m_lpd3dRenderSRV);
	SHADERMANAGER.SetShaderResource(1, NULL);
	SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, 4, 0, 2);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.SetShaderResource(1, NULL);
	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetTwoTextureBlend(false);
	SHADERMANAGER.SanitizeGpuStateForUI();
	SHADERMANAGER.SetDefaultTexture(0);
}
