#include "StdAfx.h"

#ifdef ENABLE_ENTITY_OUTLINE

#include "EntityOutlineRenderer.h"
#include "ActorInstance.h"
#include "../EterLib/GrpBase.h"
#include "../EterLib/ShaderManager.h"
#include "../EterLib/StateManager.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../UserInterface/Locale_inc.h"

CEntityOutlineRenderer::CEntityOutlineRenderer()
	: m_pMaskTex(nullptr)
	, m_pBlurTexA(nullptr)
	, m_pBlurTexB(nullptr)
	, m_pMaskRTV(nullptr)
	, m_pBlurRTVA(nullptr)
	, m_pBlurRTVB(nullptr)
	, m_pMaskSRV(nullptr)
	, m_pBlurSRVA(nullptr)
	, m_pBlurSRVB(nullptr)
	, m_pOutlineCB(nullptr)
	, m_uWidth(0)
	, m_uHeight(0)
	, m_bReady(false)
	, m_bDisabled(false)
{
}

CEntityOutlineRenderer::~CEntityOutlineRenderer()
{
	Destroy();
}

bool CEntityOutlineRenderer::Initialize()
{
	return true;
}

void CEntityOutlineRenderer::Destroy()
{
	ReleaseTextures();
	if (m_pOutlineCB)
	{
		m_pOutlineCB->Release();
		m_pOutlineCB = nullptr;
	}
	m_bReady = false;
	m_bDisabled = false;
}

bool CEntityOutlineRenderer::__EnsureOutlineCB()
{
	if (m_pOutlineCB)
		return true;
	ID3D11Device* pDev = CGraphicBase::GetDevice();
	if (!pDev)
		return false;
	D3D11_BUFFER_DESC bd = {};
	bd.ByteWidth = sizeof(SOutlineCB);
	bd.Usage = D3D11_USAGE_DYNAMIC;
	bd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	return SUCCEEDED(pDev->CreateBuffer(&bd, nullptr, &m_pOutlineCB));
}

bool CEntityOutlineRenderer::__CreateRT(ID3D11Texture2D** ppTex, ID3D11RenderTargetView** ppRTV, ID3D11ShaderResourceView** ppSRV)
{
	ID3D11Device* pDev = CGraphicBase::GetDevice();
	if (!pDev || m_uWidth == 0 || m_uHeight == 0)
		return false;

	D3D11_TEXTURE2D_DESC td = {};
	td.Width = m_uWidth;
	td.Height = m_uHeight;
	td.MipLevels = 1;
	td.ArraySize = 1;
	td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	td.SampleDesc.Count = 1;
	td.Usage = D3D11_USAGE_DEFAULT;
	td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

	if (FAILED(pDev->CreateTexture2D(&td, nullptr, ppTex)))
		return false;
	if (FAILED(pDev->CreateRenderTargetView(*ppTex, nullptr, ppRTV)))
		return false;
	if (FAILED(pDev->CreateShaderResourceView(*ppTex, nullptr, ppSRV)))
		return false;
	return true;
}

void CEntityOutlineRenderer::CreateTextures()
{
	if (m_bDisabled)
		return;

	ID3D11Device* pDev = CGraphicBase::GetDevice();
	ID3D11DeviceContext* pCtx = CGraphicBase::GetContext();
	if (!pDev || !pCtx)
		return;

	if (m_bReady)
		ReleaseTextures();

	const D3D11_VIEWPORT& vp = CGraphicBase::GetViewport();
	if (vp.Width < 1.0f || vp.Height < 1.0f)
		return;

	m_uWidth = (UINT)vp.Width;
	m_uHeight = (UINT)vp.Height;

	if (!__EnsureOutlineCB())
	{
		m_bDisabled = true;
		return;
	}

	if (!__CreateRT(&m_pMaskTex, &m_pMaskRTV, &m_pMaskSRV) ||
		!__CreateRT(&m_pBlurTexA, &m_pBlurRTVA, &m_pBlurSRVA) ||
		!__CreateRT(&m_pBlurTexB, &m_pBlurRTVB, &m_pBlurSRVB))
	{
		TraceError("CEntityOutlineRenderer::CreateTextures DX11 failed");
		ReleaseTextures();
		m_bDisabled = true;
		return;
	}

	m_bReady = true;
}

void CEntityOutlineRenderer::ReleaseTextures()
{
	// Never cast COM* & → IUnknown*& (UB) — that crashed LoadConfig at boot
	// when ApplyRuntimeGraphicsSettings called ReleaseTextures before CreateTextures.
	SAFE_RELEASE(m_pMaskRTV);
	SAFE_RELEASE(m_pBlurRTVA);
	SAFE_RELEASE(m_pBlurRTVB);
	SAFE_RELEASE(m_pMaskSRV);
	SAFE_RELEASE(m_pBlurSRVA);
	SAFE_RELEASE(m_pBlurSRVB);
	SAFE_RELEASE(m_pMaskTex);
	SAFE_RELEASE(m_pBlurTexA);
	SAFE_RELEASE(m_pBlurTexB);
	m_uWidth = 0;
	m_uHeight = 0;
	m_bReady = false;
}

void CEntityOutlineRenderer::__DrawFullscreenQuad()
{
	struct PTVertex { float x, y, z, u, v; };
	PTVertex quad[4] = {
		{ -1.0f,  1.0f, 0.0f, 0.0f, 0.0f },
		{  1.0f,  1.0f, 0.0f, 1.0f, 0.0f },
		{ -1.0f, -1.0f, 0.0f, 0.0f, 1.0f },
		{  1.0f, -1.0f, 0.0f, 1.0f, 1.0f },
	};
	SHADERMANAGER.DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, quad, sizeof(PTVertex));
}

void CEntityOutlineRenderer::__BlurPass(ID3D11ShaderResourceView* pSrcSRV, ID3D11RenderTargetView* pDstRTV, float dirX, float dirY)
{
	ID3D11DeviceContext* pCtx = CGraphicBase::GetContext();
	if (!pCtx || !pSrcSRV || !pDstRTV || !m_pOutlineCB)
		return;

	ID3D11ShaderResourceView* nullSRV = nullptr;
	pCtx->PSSetShaderResources(0, 1, &nullSRV);

	const float clearC[4] = { 0, 0, 0, 0 };
	pCtx->ClearRenderTargetView(pDstRTV, clearC);
	pCtx->OMSetRenderTargets(1, &pDstRTV, nullptr);

	D3D11_VIEWPORT vp = { 0, 0, (float)m_uWidth, (float)m_uHeight, 0, 1 };
	pCtx->RSSetViewports(1, &vp);

	SOutlineCB cb = {};
	cb.texelSize[0] = 1.0f / (float)m_uWidth;
	cb.texelSize[1] = 1.0f / (float)m_uHeight;
	cb.blurDir[0] = dirX;
	cb.blurDir[1] = dirY;

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	if (SUCCEEDED(pCtx->Map(m_pOutlineCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, &cb, sizeof(cb));
		pCtx->Unmap(m_pOutlineCB, 0);
	}
	SHADERMANAGER.BeginOutlineBlur();
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.CommitRenderState();
	SHADERMANAGER.CommitChanges();
	// b3 — never b0. BindShader/CommitChanges own per-frame on b0; stomping it
	// smeared the mask across the screen (solid outline colour over terrain).
	pCtx->PSSetConstantBuffers(3, 1, &m_pOutlineCB);
	pCtx->PSSetShaderResources(0, 1, &pSrcSRV);
	__DrawFullscreenQuad();
	pCtx->PSSetShaderResources(0, 1, &nullSRV);
}

void CEntityOutlineRenderer::__RenderSilhouetteMask(CActorInstance& actor)
{
	STATEMANAGER.SavePipelineState(PSTATE_DEPTHENABLE, FALSE);
	STATEMANAGER.SavePipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, FALSE);
	STATEMANAGER.SetLightingEnabled(false);

	// DrawIndexed commits ShaderManager pipeline, not StateManager's copy.
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.CommitRenderState();

	ID3D11DeviceContext* pCtx = CGraphicBase::GetContext();
	if (pCtx)
	{
		ID3D11Buffer* pNullCB = nullptr;
		pCtx->PSSetConstantBuffers(3, 1, &pNullCB);
	}

	CGrannyModelInstance::SetOutlineExtraTransform(nullptr);
	CGrannyModelInstance::SetOutlineMaskRender(true);
	actor.RenderWithoutTexture();
	CGrannyModelInstance::SetOutlineMaskRender(false);
	SHADERMANAGER.SetOutlineMaskPass(false);

		STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);
	STATEMANAGER.RestorePipelineState(PSTATE_DEPTHWRITEMASK);
	STATEMANAGER.RestorePipelineState(PSTATE_DEPTHENABLE);
}

void CEntityOutlineRenderer::RenderGlow(CActorInstance& actor, DWORD dwColor, float fSpread)
{
	if (m_bDisabled || !actor.HasOutline())
		return;

	ID3D11DeviceContext* pCtx = CGraphicBase::GetContext();
	if (!pCtx)
		return;

	const D3D11_VIEWPORT& curVp = CGraphicBase::GetViewport();
	if (!m_bReady || (UINT)curVp.Width != m_uWidth || (UINT)curVp.Height != m_uHeight)
		CreateTextures();
	if (!IsAvailable())
		return;

	ID3D11RenderTargetView* pOldRTV = nullptr;
	ID3D11DepthStencilView* pOldDSV = nullptr;
	pCtx->OMGetRenderTargets(1, &pOldRTV, &pOldDSV);

	ID3D11RenderTargetView* pSafeRTV = pOldRTV ? pOldRTV : CGraphicBase::GetRenderTargetView();
	ID3D11DepthStencilView* pSafeDSV = pOldDSV ? pOldDSV : CGraphicBase::GetDepthStencilView();

	const float clearC[4] = { 0, 0, 0, 0 };
	pCtx->OMSetRenderTargets(1, &m_pMaskRTV, nullptr);
	pCtx->ClearRenderTargetView(m_pMaskRTV, clearC);
	pCtx->RSSetViewports(1, &curVp);
	__RenderSilhouetteMask(actor);

	const int blurPasses = OUTLINE_GLOW_BLUR_PASSES;
	const float spread = fSpread * OUTLINE_GLOW_SPREAD;

	ID3D11ShaderResourceView* blurSrc = m_pMaskSRV;
	ID3D11RenderTargetView* blurDstRTV = m_pBlurRTVA;
	ID3D11ShaderResourceView* blurDstSRV = m_pBlurSRVA;
	bool useA = true;

	for (int i = 0; i < blurPasses; ++i)
	{
		__BlurPass(blurSrc, blurDstRTV, spread, 0.0f);
		blurSrc = blurDstSRV;
		useA = !useA;
		blurDstRTV = useA ? m_pBlurRTVA : m_pBlurRTVB;
		blurDstSRV = useA ? m_pBlurSRVA : m_pBlurSRVB;

		__BlurPass(blurSrc, blurDstRTV, 0.0f, spread);
		blurSrc = blurDstSRV;
		useA = !useA;
		blurDstRTV = useA ? m_pBlurRTVA : m_pBlurRTVB;
		blurDstSRV = useA ? m_pBlurSRVA : m_pBlurSRVB;
	}

	ID3D11ShaderResourceView* nullSRV[2] = {};
	pCtx->PSSetShaderResources(0, 2, nullSRV);
	pCtx->OMSetRenderTargets(1, &pSafeRTV, pSafeDSV);
	pCtx->RSSetViewports(1, &curVp);

	SOutlineCB cb = {};
	cb.color[0] = ((dwColor >> 16) & 0xFF) / 255.0f;
	cb.color[1] = ((dwColor >> 8) & 0xFF) / 255.0f;
	cb.color[2] = ((dwColor >> 0) & 0xFF) / 255.0f;
	cb.color[3] = ((dwColor >> 24) & 0xFF) / 255.0f;
	cb.texelSize[0] = 1.0f / (float)m_uWidth;
	cb.texelSize[1] = 1.0f / (float)m_uHeight;
	cb.params[0] = 1.0f;   // MaskSubtract
	cb.params[1] = 0.75f;  // GlowPower
	cb.params[2] = 0.85f;  // ContourThickness
	cb.params[3] = 1.0f;   // ContourStrength
	cb.params2[0] = 0.10f;
	cb.params2[1] = 0.22f;
	cb.params2[2] = 0.35f;
	cb.params2[3] = 0.65f;

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	if (SUCCEEDED(pCtx->Map(m_pOutlineCB, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
	{
		memcpy(mapped.pData, &cb, sizeof(cb));
		pCtx->Unmap(m_pOutlineCB, 0);
	}

	SHADERMANAGER.BeginOutlineComposite();
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.CommitRenderState();
	SHADERMANAGER.CommitChanges();
	pCtx->PSSetConstantBuffers(3, 1, &m_pOutlineCB);

	pCtx->PSSetShaderResources(0, 1, &blurSrc);
	pCtx->PSSetShaderResources(1, 1, &m_pMaskSRV);
	__DrawFullscreenQuad();
	pCtx->PSSetShaderResources(0, 2, nullSRV);

	ID3D11Buffer* pNullCB = nullptr;
	pCtx->PSSetConstantBuffers(3, 1, &pNullCB);
	SHADERMANAGER.UnbindPixelShaderResources();
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_WRAP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_WRAP);
	SHADERMANAGER.End();

	CGraphicBase::RestoreMainRenderTarget();

	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, FALSE);
	SHADERMANAGER.CommitRenderState();
	SHADERMANAGER.CommitChanges();

	if (pOldRTV) pOldRTV->Release();
	if (pOldDSV) pOldDSV->Release();
}

#endif // ENABLE_ENTITY_OUTLINE
