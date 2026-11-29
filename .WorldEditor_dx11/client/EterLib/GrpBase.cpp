#include "StdAfx.h"
#include "../eterBase/Utils.h"
#include "../eterBase/Timer.h"
#include "GrpBase.h"
#include "Camera.h"
#include "ShaderInit.h"
#include "ShaderManager.h"
#include "Dx11PassProfiler.h"
#include "GpuFrameTimer.h"

#include "../EterBase/StepTimer.h"

void PixelPositionToVector3(const Vector3& c_rkPPosSrc, Vector3* pv3Dst)
{
	pv3Dst->x=+c_rkPPosSrc.x;
	pv3Dst->y=-c_rkPPosSrc.y;
	pv3Dst->z=+c_rkPPosSrc.z;
}

void Vector3ToPixelPosition(const Vector3& c_rv3Src, Vector3* pv3Dst)
{
	pv3Dst->x=+c_rv3Src.x;
	pv3Dst->y=-c_rv3Src.y;
	pv3Dst->z=+c_rv3Src.z;
}

UINT					CGraphicBase::ms_iD3DAdapterInfo=0;
UINT					CGraphicBase::ms_iD3DDevInfo=0;
UINT					CGraphicBase::ms_iD3DModeInfo=0;
D3D_CDisplayModeAutoDetector				CGraphicBase::ms_kD3DDetector;

HWND CGraphicBase::ms_hWnd;
HDC CGraphicBase::ms_hDC;

// DX11 Core Objects
ID3D11Device*			CGraphicBase::ms_pDevice = nullptr;
ID3D11DeviceContext*	CGraphicBase::ms_pContext = nullptr;
IDXGISwapChain*			CGraphicBase::ms_pSwapChain = nullptr;
IDXGIFactory*			CGraphicBase::ms_pDXGIFactory = nullptr;
ID3D11RenderTargetView*	CGraphicBase::ms_pRenderTargetView = nullptr;
ID3D11DepthStencilView*	CGraphicBase::ms_pDepthStencilView = nullptr;
ID3D11Texture2D*		CGraphicBase::ms_pDepthStencilBuffer = nullptr;
D3D_FEATURE_LEVEL		CGraphicBase::ms_FeatureLevel = D3D_FEATURE_LEVEL_11_0;
DXGI_FORMAT				CGraphicBase::ms_dxgiBackBufferFormat = DXGI_FORMAT_B8G8R8A8_UNORM;

#ifdef ENABLE_MSAA
ID3D11Texture2D*		CGraphicBase::ms_pMSAARenderTarget = nullptr;
ID3D11RenderTargetView*	CGraphicBase::ms_pMSAARenderTargetView = nullptr;
ID3D11Texture2D*		CGraphicBase::ms_pMSAADepthStencilBuffer = nullptr;
ID3D11DepthStencilView*	CGraphicBase::ms_pMSAADepthStencilView = nullptr;
UINT					CGraphicBase::ms_uMSAASampleCount = 1;
#endif

#ifdef ENABLE_SSAO
ID3D11ShaderResourceView*	CGraphicBase::ms_pDepthStencilSRV = nullptr;
ID3D11DepthStencilView*		CGraphicBase::ms_pDepthStencilViewReadOnly = nullptr;
#ifdef ENABLE_MSAA
ID3D11ShaderResourceView*	CGraphicBase::ms_pMSAADepthStencilSRV = nullptr;
ID3D11DepthStencilView*		CGraphicBase::ms_pMSAADepthStencilViewReadOnly = nullptr;
#endif
ID3D11Texture2D*			CGraphicBase::ms_pResolvedDepthTex = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pResolvedDepthRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pResolvedDepthSRV = nullptr;
int CGraphicBase::ms_iResolvedDepthFrame = -1;
ID3D11Texture2D*			CGraphicBase::ms_pSSAO_RT = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pSSAO_RTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pSSAO_SRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pSSAOBlur_RT = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pSSAOBlur_RTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pSSAOBlur_SRV = nullptr;
bool						CGraphicBase::ms_bSSAOEnabled = false;
#endif

#ifdef ENABLE_GLASS_TOOLTIP
ID3D11Texture2D*			CGraphicBase::ms_pUIGlassCopy = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pUIGlassCopySRV = nullptr;
int							CGraphicBase::ms_nUIGlassActiveCount = 0;
bool						CGraphicBase::ms_bUIGlassBackdropCaptured = false;
#endif

#ifdef ENABLE_BLOOM
ID3D11Texture2D*			CGraphicBase::ms_pSceneTexture = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pSceneTextureRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pSceneTextureSRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pBloomRTA = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pBloomRTA_RTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pBloomRTA_SRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pBloomRTB = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pBloomRTB_RTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pBloomRTB_SRV = nullptr;
bool						CGraphicBase::ms_bBloomEnabled = false;
ID3D11Texture2D*			CGraphicBase::ms_pAAColor = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pAAColorRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pAAColorSRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pAAEdges = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pAAEdgesRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pAAEdgesSRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pDoFResult = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pDoFResultRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pDoFResultSRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pDoFGen = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pDoFGenRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pDoFGenSRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pDoFDilate = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pDoFDilateRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pDoFDilateSRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pDoFFar = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pDoFFarRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pDoFFarSRV = nullptr;
ID3D11Texture2D*			CGraphicBase::ms_pDoFNear = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pDoFNearRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pDoFNearSRV = nullptr;
bool						CGraphicBase::ms_bWorldPostFXDone = false;
bool						CGraphicBase::ms_bPostFXOnSwapchain = false;
static int					s_nHoldOffscreenRT = 0;
#ifdef ENABLE_GODRAYS
ID3D11Texture2D*			CGraphicBase::ms_pGodRaysRT = nullptr;
ID3D11RenderTargetView*		CGraphicBase::ms_pGodRaysRTV = nullptr;
ID3D11ShaderResourceView*	CGraphicBase::ms_pGodRaysSRV = nullptr;
#endif

#endif

CMatrixStack*			CGraphicBase::ms_pMatrixStack = nullptr;
D3D11_VIEWPORT			CGraphicBase::ms_Viewport = {};

HRESULT					CGraphicBase::ms_hLastResult = S_OK;

int						CGraphicBase::ms_iWidth;
int						CGraphicBase::ms_iHeight;

Matrix					CGraphicBase::ms_matIdentity;

Matrix					CGraphicBase::ms_matView;
Matrix					CGraphicBase::ms_matProj;
Matrix					CGraphicBase::ms_matInverseView;
Matrix					CGraphicBase::ms_matInverseViewYAxis;

Matrix					CGraphicBase::ms_matWorld;
Matrix					CGraphicBase::ms_matWorldView;

Matrix					CGraphicBase::ms_matScreen0;
Matrix					CGraphicBase::ms_matScreen1;
Matrix					CGraphicBase::ms_matScreen2;

Vector3					CGraphicBase::ms_vtPickRayOrig;
Vector3					CGraphicBase::ms_vtPickRayDir;

float					CGraphicBase::ms_fFieldOfView;
float					CGraphicBase::ms_fNearY;
float					CGraphicBase::ms_fFarY;
float					CGraphicBase::ms_fAspect;

DWORD					CGraphicBase::ms_dwWavingEndTime;
int						CGraphicBase::ms_iWavingPower;
DWORD					CGraphicBase::ms_dwFlashingEndTime;
Color					CGraphicBase::ms_FlashingColor;

CRay					CGraphicBase::ms_Ray;
bool					CGraphicBase::ms_bSupportDXT = true;
bool					CGraphicBase::ms_isLowTextureMemory = false;
bool					CGraphicBase::ms_isHighTextureMemory = false;
UINT					CGraphicBase::ms_uTextureMipSkip = 0;
DWORD					CGraphicBase::ms_faceCount = 0;

#ifdef ENABLE_FIX_MOBS_LAG
ID3D11Buffer* CGraphicBase::m_tinyPdtVertexBuffer = nullptr;
ID3D11Buffer* CGraphicBase::m_smallPdtVertexBuffer = nullptr;
ID3D11Buffer* CGraphicBase::m_mediumPdtVertexBuffer = nullptr;
ID3D11Buffer* CGraphicBase::m_largePdtVertexBuffer = nullptr;
ID3D11Buffer* CGraphicBase::m_xlargePdtVertexBuffer = nullptr;
#else
ID3D11Buffer*	CGraphicBase::ms_alpd3dPDTVB[PDT_VERTEXBUFFER_NUM] = {};
#endif

ID3D11Buffer*	CGraphicBase::ms_alpd3dDefIB[DEFAULT_IB_NUM] = {};

ID3D11DeviceContext* CGraphicBase::GetActiveContext()
{
	return ms_pContext;
}

CMatrixStack* CGraphicBase::GetActiveMatrixStack()
{
	return ms_pMatrixStack;
}

bool CGraphicBase::IsLowTextureMemory()
{
	return ms_isLowTextureMemory;
}

bool CGraphicBase::IsHighTextureMemory()
{
	return ms_isHighTextureMemory;
}

void CGraphicBase::SetTextureMipSkip(UINT skip)
{
	if (skip > 3)
		skip = 3;
	ms_uTextureMipSkip = skip;
}

UINT CGraphicBase::GetTextureMipSkip()
{
	UINT skip = ms_uTextureMipSkip;
	if (ms_isLowTextureMemory && skip < 1)
		skip = 1;
	return skip;
}

bool CGraphicBase::IsTLVertexClipping()
{
	// DX11 always clips transformed vertices
	return true;
}

void CGraphicBase::GetBackBufferSize(UINT* puWidth, UINT* puHeight)
{
	*puWidth = static_cast<UINT>(ms_iWidth);
	*puHeight = static_cast<UINT>(ms_iHeight);
}

#ifdef ENABLE_GLASS_TOOLTIP
bool CGraphicBase::EnsureUIGlassCopy(UINT width, UINT height)
{
	if (!ms_pDevice || width < 1 || height < 1)
		return false;

	if (ms_pUIGlassCopy)
	{
		D3D11_TEXTURE2D_DESC desc = {};
		ms_pUIGlassCopy->GetDesc(&desc);
		// Need mip chain + GENERATE_MIPS for hardware frost blur (SampleLevel).
		if (desc.Width == width && desc.Height == height
			&& (desc.MiscFlags & D3D11_RESOURCE_MISC_GENERATE_MIPS)
			&& desc.MipLevels != 1)
			return true;
		ReleaseUIGlassCopy(); // also clears ms_bUIGlassBackdropCaptured
	}

	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = width;
	texDesc.Height = height;
	texDesc.MipLevels = 0; // full chain
	texDesc.ArraySize = 1;
	texDesc.Format = (ms_dxgiBackBufferFormat != DXGI_FORMAT_UNKNOWN)
		? ms_dxgiBackBufferFormat : DXGI_FORMAT_B8G8R8A8_UNORM;
	texDesc.SampleDesc.Count = 1;
	texDesc.SampleDesc.Quality = 0;
	texDesc.Usage = D3D11_USAGE_DEFAULT;
	texDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
	texDesc.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;

	HRESULT hr = ms_pDevice->CreateTexture2D(&texDesc, nullptr, &ms_pUIGlassCopy);
	if (FAILED(hr) || !ms_pUIGlassCopy)
	{
		//TraceError("UIGlass: CreateTexture2D (mips) failed: 0x%08X", hr);
		return false;
	}

	hr = ms_pDevice->CreateShaderResourceView(ms_pUIGlassCopy, nullptr, &ms_pUIGlassCopySRV);
	if (FAILED(hr) || !ms_pUIGlassCopySRV)
	{
		//TraceError("UIGlass: CreateShaderResourceView failed: 0x%08X", hr);
		ReleaseUIGlassCopy();
		return false;
	}
	return true;
}

void CGraphicBase::ReleaseUIGlassCopy()
{
	if (ms_pUIGlassCopySRV) { ms_pUIGlassCopySRV->Release(); ms_pUIGlassCopySRV = nullptr; }
	if (ms_pUIGlassCopy) { ms_pUIGlassCopy->Release(); ms_pUIGlassCopy = nullptr; }
	// CRITICAL: empty/black texture after recreate must NOT look "captured".
	ms_bUIGlassBackdropCaptured = false;
}

void CGraphicBase::NotifyUIGlassNewFrame()
{
	ms_bUIGlassBackdropCaptured = false;
}

void CGraphicBase::InvalidateUIGlass()
{
	ms_bUIGlassBackdropCaptured = false;
}

void CGraphicBase::AddUIGlassActive(int delta)
{
	ms_nUIGlassActiveCount += delta;
	if (ms_nUIGlassActiveCount < 0)
		ms_nUIGlassActiveCount = 0;
}

void CGraphicBase::CaptureUIGlassBackdrop()
{
	if (ms_bUIGlassBackdropCaptured)
		return;
	if (!ms_pContext || !ms_pSwapChain)
	{
		static bool s_once = false;
		if (!s_once)
		{
			//TraceError("UIGlass: CAPTURE FAIL no context/swapchain ctx=%d sc=%d",
			//	ms_pContext ? 1 : 0, ms_pSwapChain ? 1 : 0);
			s_once = true;
		}
		return;
	}

	UINT w = 0, h = 0;
	GetBackBufferSize(&w, &h);
	// Minimized / invalid swapchain size → black RT; never latch that as frost.
	if (w < 64 || h < 64)
		return;
	if (!EnsureUIGlassCopy(w, h) || !ms_pUIGlassCopy)
	{
		static bool s_onceTex = false;
		if (!s_onceTex)
		{
			//TraceError("UIGlass: CAPTURE FAIL EnsureUIGlassCopy %ux%u", w, h);
			s_onceTex = true;
		}
		return;
	}

	ID3D11RenderTargetView* pOldRTV = nullptr;
	ID3D11DepthStencilView* pOldDSV = nullptr;
	ms_pContext->OMGetRenderTargets(1, &pOldRTV, &pOldDSV);
	ms_pContext->OMSetRenderTargets(0, nullptr, nullptr);

	if (SHADERMANAGER.IsInitialized())
	{
		ID3D11ShaderResourceView* nullSRVs[2] = {};
		ms_pContext->PSSetShaderResources(0, 2, nullSRVs);
	}

	const DXGI_FORMAT fmt = (ms_dxgiBackBufferFormat != DXGI_FORMAT_UNKNOWN)
		? ms_dxgiBackBufferFormat : DXGI_FORMAT_B8G8R8A8_UNORM;

	bool bCopied = false;

	// Prefer current color target (already has inventory/HUD under the tooltip).
	if (pOldRTV)
	{
		ID3D11Resource* pRes = nullptr;
		pOldRTV->GetResource(&pRes);
		if (pRes)
		{
			ID3D11Texture2D* pTex = nullptr;
			if (SUCCEEDED(pRes->QueryInterface(__uuidof(ID3D11Texture2D), (void**)&pTex)) && pTex)
			{
				D3D11_TEXTURE2D_DESC srcDesc = {};
				pTex->GetDesc(&srcDesc);
				// Always write mip 0 only (dest has a mip chain for GenerateMips).
				if (srcDesc.SampleDesc.Count > 1)
					ms_pContext->ResolveSubresource(ms_pUIGlassCopy, 0, pTex, 0, fmt);
				else
				{
					const UINT copyW = (w < srcDesc.Width) ? w : srcDesc.Width;
					const UINT copyH = (h < srcDesc.Height) ? h : srcDesc.Height;
					D3D11_BOX box = { 0, 0, 0, copyW, copyH, 1 };
					ms_pContext->CopySubresourceRegion(ms_pUIGlassCopy, 0, 0, 0, 0, pTex, 0, &box);
				}
				bCopied = true;
				pTex->Release();
			}
			pRes->Release();
		}
	}

	if (!bCopied)
	{
		ID3D11Texture2D* pBackBuffer = nullptr;
		if (SUCCEEDED(ms_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBackBuffer)) && pBackBuffer)
		{
			D3D11_TEXTURE2D_DESC srcDesc = {};
			pBackBuffer->GetDesc(&srcDesc);
			if (srcDesc.SampleDesc.Count > 1)
				ms_pContext->ResolveSubresource(ms_pUIGlassCopy, 0, pBackBuffer, 0, fmt);
			else
			{
				D3D11_BOX box = { 0, 0, 0, w, h, 1 };
				ms_pContext->CopySubresourceRegion(ms_pUIGlassCopy, 0, 0, 0, 0, pBackBuffer, 0, &box);
			}
			pBackBuffer->Release();
			bCopied = true;
		}
	}

	if (pOldRTV)
		ms_pContext->OMSetRenderTargets(1, &pOldRTV, pOldDSV);
	if (pOldRTV) pOldRTV->Release();
	if (pOldDSV) pOldDSV->Release();

	if (bCopied)
	{
		// Hardware mip chain = real frost blur (no camera / DoF / manual kernel).
		ms_pContext->GenerateMips(ms_pUIGlassCopySRV);
		ms_bUIGlassBackdropCaptured = true;
		static bool s_onceOk = false;
		if (!s_onceOk)
		{
			D3D11_TEXTURE2D_DESC d = {};
			ms_pUIGlassCopy->GetDesc(&d);
			//TraceError("UIGlass: CAPTURE OK %ux%u mips=%u GenerateMips done", w, h, d.MipLevels);
			s_onceOk = true;
		}
	}
	else
	{
		static bool s_onceFail = false;
		if (!s_onceFail)
		{
			//TraceError("UIGlass: CAPTURE FAIL copy from RTV/swapchain");
			s_onceFail = true;
		}
	}
}
#endif

void CGraphicBase::SetDefaultIndexBuffer(UINT eDefIB)
{
	if (eDefIB>=DEFAULT_IB_NUM)
		return;

	SHADERMANAGER.SetIndexBuffer(ms_alpd3dDefIB[eDefIB]);
}

static void BindPDTAfterUpload(const SPDTVertexRaw* pSrcVertices, UINT uVtxCount)
{
	(void)pSrcVertices;
	(void)uVtxCount;
	if (SHADERMANAGER.IsInterfacePass())
	{
		// Do not call BeginUI() here on every SetPDTStream — it resets viewport
		// to the backbuffer and re-applies HUD state mid font/image batch, which
		// drops thin glyphs (STAFF→STA) and breaks UI-scale text.
		const EShaderType cur = SHADERMANAGER.GetCurrentShader();
		if (cur != SHADER_UI
#ifdef ENABLE_GLASS_TOOLTIP
			&& cur != SHADER_UI_GLASS
#endif
			)
			SHADERMANAGER.BeginUI();
		SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_PDT);
		return;
	}

	EShaderType currentShader = SHADERMANAGER.GetCurrentShader();
	const bool bSkyShader =
		currentShader == SHADER_SKY ||
		currentShader == SHADER_SKY_PROCEDURAL ||
		currentShader == SHADER_SKY_AURORA2 ||
		currentShader == SHADER_SKY_MAGMA ||
		currentShader == SHADER_SKY_STARRY ||
		currentShader == SHADER_SKY_COSMOS_REBUILT ||
		currentShader == SHADER_SKY_ICE_REBUILT ||
		currentShader == SHADER_SKY_FOREST_REBUILT ||
		currentShader == SHADER_SKY_DUNGEON_REBUILT ||
		currentShader == SHADER_SKY_NIGHTMARE_REBUILT ||
		currentShader == SHADER_SKY_PRISMA ||
		currentShader == SHADER_SKY_CLOUDS;
	if (!bSkyShader && currentShader != SHADER_WATER &&
		currentShader != SHADER_TERRAIN && currentShader != SHADER_MESH &&
		currentShader != SHADER_PARTICLE && currentShader != SHADER_PARTICLE_PCT &&
		currentShader != SHADER_GRASS && currentShader != SHADER_SPEEDTREE &&
		currentShader != SHADER_SPEEDTREE_LEAF && currentShader != SHADER_SPEEDTREE_VTF &&
		currentShader != SHADER_SPEEDTREE_LEAF_VTF)
	{
		SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_PDT);
	}
}

bool CGraphicBase::SetPDTStream(SPDTVertex* pVertices, UINT uVtxCount)
{
	return SetPDTStream((SPDTVertexRaw*)pVertices, uVtxCount);
}

#ifdef ENABLE_FIX_MOBS_LAG
ID3D11Buffer* CGraphicBase::GetPdtVertexBufferForSize(UINT uVtxCount)
{
	// Select optimal buffer tier based on vertex count
	if (uVtxCount <= TINY_PDT_VERTEX_BUFFER_SIZE)
		return m_tinyPdtVertexBuffer;
	else if (uVtxCount <= SMALL_PDT_VERTEX_BUFFER_SIZE)
		return m_smallPdtVertexBuffer;
	else if (uVtxCount <= MEDIUM_PDT_VERTEX_BUFFER_SIZE)
		return m_mediumPdtVertexBuffer;
	else if (uVtxCount <= LARGE_PDT_VERTEX_BUFFER_SIZE)
		return m_largePdtVertexBuffer;
	else if (uVtxCount <= XLARGE_PDT_VERTEX_BUFFER_SIZE)
		return m_xlargePdtVertexBuffer;

	// Grow XLARGE dynamically (text/UI batches can exceed 2048 verts on dungeon maps).
	// Never assert here — assert() freezes the client as "Not Responding".
	if (!m_xlargePdtVertexBuffer || !ms_pDevice || uVtxCount > UINT_MAX / sizeof(TPDTVertex))
		return nullptr;

	D3D11_BUFFER_DESC desc{};
	m_xlargePdtVertexBuffer->GetDesc(&desc);
	const UINT requiredBytes = static_cast<UINT>(uVtxCount * sizeof(TPDTVertex));
	if (desc.ByteWidth < requiredBytes)
	{
		static UINT s_lastGrowLogged = 0;
		const UINT oldBytes = desc.ByteWidth;
		desc.ByteWidth = requiredBytes;
		ID3D11Buffer* largerBuffer = nullptr;
		if (FAILED(ms_pDevice->CreateBuffer(&desc, nullptr, &largerBuffer)))
		{
			TraceError("[PDT-FREEZE] CreateBuffer FAILED vtx=%u need=%u was=%u — draw skipped",
				uVtxCount, requiredBytes, oldBytes);
			return nullptr;
		}
		m_xlargePdtVertexBuffer->Release();
		m_xlargePdtVertexBuffer = largerBuffer;
		if (uVtxCount != s_lastGrowLogged)
		{
			s_lastGrowLogged = uVtxCount;
			TraceError("[PDT-FREEZE] grew xlarge PDT buffer vtx=%u bytes %u->%u",
				uVtxCount, oldBytes, requiredBytes);
		}
	}
	return m_xlargePdtVertexBuffer;
}

bool CGraphicBase::SetPDTStream(SPDTVertexRaw* pSrcVertices, UINT uVtxCount)
{
	if (!uVtxCount || !GetActiveContext())
		return false;

	ID3D11Buffer* pVertexBuffer = GetPdtVertexBufferForSize(uVtxCount);

	if (!pVertexBuffer)
	{
		static UINT s_lastFailLogged = 0;
		static DWORD s_lastFailTick = 0;
		const DWORD now = ELTimer_GetMSec();
		if (uVtxCount != s_lastFailLogged || now - s_lastFailTick > 1000)
		{
			s_lastFailLogged = uVtxCount;
			s_lastFailTick = now;
			TraceError("[PDT-FREEZE] SetPDTStream FAIL vtx=%u (xlarge_cap=%u) — would have asserted/frozen before",
				uVtxCount, (UINT)XLARGE_PDT_VERTEX_BUFFER_SIZE);
		}
		return false;
	}

	D3D11_MAPPED_SUBRESOURCE mappedResource;
	if (FAILED(GetActiveContext()->Map(pVertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource)))
	{
		return false;
	}

	memcpy(mappedResource.pData, pSrcVertices, sizeof(TPDTVertex) * uVtxCount);
	GetActiveContext()->Unmap(pVertexBuffer, 0);
	SHADERMANAGER.SetVertexBuffer(0, pVertexBuffer, sizeof(TPDTVertex));
	BindPDTAfterUpload(pSrcVertices, uVtxCount);
	return true;
}
#else
bool CGraphicBase::SetPDTStream(SPDTVertexRaw* pSrcVertices, UINT uVtxCount)
{
	if (!uVtxCount || !GetActiveContext())
		return false;

	static DWORD s_dwVBPos = 0;

	if (s_dwVBPos >= PDT_VERTEXBUFFER_NUM)
		s_dwVBPos = 0;

	ID3D11Buffer* pVertexBuffer = ms_alpd3dPDTVB[s_dwVBPos];
	++s_dwVBPos;

	if (!pVertexBuffer)
		return false;

	assert(PDT_VERTEX_NUM >= uVtxCount);
	if (uVtxCount >= PDT_VERTEX_NUM)
		return false;

	D3D11_MAPPED_SUBRESOURCE mappedResource;
	if (FAILED(GetActiveContext()->Map(pVertexBuffer, 0, D3D11_MAP_WRITE_DISCARD, 0, &mappedResource)))
	{
		return false;
	}

	memcpy(mappedResource.pData, pSrcVertices, sizeof(TPDTVertex) * uVtxCount);
	GetActiveContext()->Unmap(pVertexBuffer, 0);

	SHADERMANAGER.SetVertexBuffer(0, pVertexBuffer, sizeof(TPDTVertex));
	BindPDTAfterUpload(pSrcVertices, uVtxCount);
	return true;
}
#endif

DWORD CGraphicBase::GetAvailableTextureMemory()
{
	if (!ms_pDevice)
		return 0;

	static DWORD s_dwNextUpdateTime = 0;
	static DWORD s_dwTexMemSize = 0;

	DWORD dwCurTime = ELTimer_GetMSec();
	if (s_dwNextUpdateTime < dwCurTime)
	{
		s_dwNextUpdateTime = dwCurTime + 5000;

		// Get DXGI device and adapter
		IDXGIDevice* pDXGIDevice = nullptr;
		if (SUCCEEDED(ms_pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&pDXGIDevice)))
		{
			IDXGIAdapter* pAdapter = nullptr;
			if (SUCCEEDED(pDXGIDevice->GetAdapter(&pAdapter)))
			{
				DXGI_ADAPTER_DESC adapterDesc;
				if (SUCCEEDED(pAdapter->GetDesc(&adapterDesc)))
				{
					SIZE_T totalMem = adapterDesc.DedicatedVideoMemory;
					s_dwTexMemSize = static_cast<DWORD>(min(totalMem, (SIZE_T)MAXDWORD));
				}
				pAdapter->Release();
			}
			pDXGIDevice->Release();
		}
	}

	return s_dwTexMemSize;
}

const Matrix& CGraphicBase::GetViewMatrix()
{
	return ms_matView;
}

const Matrix& CGraphicBase::GetIdentityMatrix()
{
	return ms_matIdentity;
}

void CGraphicBase::SetEyeCamera(float xEye, float yEye, float zEye,
								float xCenter, float yCenter, float zCenter,
								float xUp, float yUp, float zUp)
{
	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCamera)
		return;

	Vector3 vectorEye(xEye, yEye, zEye);
	Vector3 vectorCenter(xCenter, yCenter, zCenter);
	Vector3 vectorUp(xUp, yUp, zUp);

//	CCameraManager::Instance().SetCurrentCamera(CCameraManager::DEFAULT_PERSPECTIVE_CAMERA);
	pCamera->SetViewParams(vectorEye, vectorCenter, vectorUp);
	UpdateViewMatrix();
}

void CGraphicBase::SetSimpleCamera(float x, float y, float z, float pitch, float roll)
{
	CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();
	Vector3 vectorEye(x, y, z);

	pCamera->SetViewParams(Vector3(0.0f, y, 0.0f), Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 1.0f));
	pCamera->RotateEyeAroundTarget(pitch, roll);
	pCamera->Move(vectorEye);

	UpdateViewMatrix();

	SHADERMANAGER.GetMatrix(MATRIX_WORLD, &ms_matWorld);
	MatrixMultiply(&ms_matWorldView, &ms_matWorld, &ms_matView);
}

void CGraphicBase::SetAroundCamera(float distance, float pitch, float roll, float lookAtZ)
{
	CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();
	pCamera->SetViewParams(Vector3(0.0f, -distance, 0.0f), Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 1.0f));
	pCamera->RotateEyeAroundTarget(pitch, roll);
	Vector3 v3Target = pCamera->GetTarget();
	v3Target.z = lookAtZ;
	pCamera->SetTarget(v3Target);

	UpdateViewMatrix();

	SHADERMANAGER.GetMatrix(MATRIX_WORLD, &ms_matWorld);
	MatrixMultiply(&ms_matWorldView, &ms_matWorld, &ms_matView);
}

void CGraphicBase::SetPositionCamera(float fx, float fy, float fz, float distance, float pitch, float roll)
{
	if (ms_dwWavingEndTime > DX::StepTimer::instance().GetTotalMillieSeconds())
	{
		if (ms_iWavingPower>0)
		{
			fx += float(rand() % ms_iWavingPower) / 10.0f;
			fy += float(rand() % ms_iWavingPower) / 10.0f;
			fz += float(rand() % ms_iWavingPower) / 10.0f;
		}
	}

	CCamera * pCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCamera)
		return;

	pCamera->SetViewParams(Vector3(0.0f, -distance, 0.0f), Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, 1.0f));
	pitch = fMIN(80.0f, fMAX(-80.0f, pitch) );
//	Tracef("SetPosition Camera : %f, %f\n", pitch, roll);
	pCamera->RotateEyeAroundTarget(pitch, roll);
	pCamera->Move(Vector3(fx, fy, fz));

	UpdateViewMatrix();

	SHADERMANAGER.GetMatrix(MATRIX_WORLD, &ms_matWorld);
	MatrixMultiply(&ms_matWorldView, &ms_matWorld, &ms_matView);
}

void CGraphicBase::SetOrtho2D(float hres, float vres, float zres)
{
	//CCameraManager::Instance().SetCurrentCamera(CCameraManager::DEFAULT_ORTHO_CAMERA);
	MatrixOrthoOffCenterRH(&ms_matProj, 0, hres, vres, 0, 0, zres);
	//UpdatePipeLineMatrix();
	UpdateProjMatrix();
}

void CGraphicBase::SetOrtho3D(float hres, float vres, float zmin, float zmax)
{
	//CCameraManager::Instance().SetCurrentCamera(CCameraManager::DEFAULT_PERSPECTIVE_CAMERA);
	MatrixOrthoRH(&ms_matProj, hres, vres, zmin, zmax);
	//UpdatePipeLineMatrix();
	UpdateProjMatrix();
}

void CGraphicBase::SetPerspective(float fov, float aspect, float nearz, float farz)
{
	ms_fFieldOfView = fov;

	//if (ms_d3dPresentParameter.BackBufferWidth>0 && ms_d3dPresentParameter.BackBufferHeight>0)
	//	ms_fAspect = float(ms_d3dPresentParameter.BackBufferWidth)/float(ms_d3dPresentParameter.BackBufferHeight);
	//else
#ifdef AMERIA_CLIENT_DEBUG
	if (!(aspect > 0.00001f && aspect <= FLT_MAX))
	{
		aspect = (ms_iWidth > 0 && ms_iHeight > 0)
			? static_cast<float>(ms_iWidth) / ms_iHeight : 1.0f;
		if (aspect <= 0.00001f)
			aspect = 1.0f;
	}
#endif
	ms_fAspect = aspect;

	ms_fNearY = nearz;
	ms_fFarY = farz;

	//CCameraManager::Instance().SetCurrentCamera(CCameraManager::DEFAULT_PERSPECTIVE_CAMERA);
	MatrixPerspectiveFovRH(&ms_matProj, ToRadian(fov), ms_fAspect, nearz, farz);
	//UpdatePipeLineMatrix();
	UpdateProjMatrix();
}

void CGraphicBase::UpdateProjMatrix()
{
	SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &ms_matProj);
}

void CGraphicBase::UpdateViewMatrix()
{
	CCamera* pkCamera=CCameraManager::Instance().GetCurrentCamera();
	if (!pkCamera)
		return;

	ms_matView = pkCamera->GetViewMatrix();
	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &ms_matView);

	MatrixInverse(&ms_matInverseView, NULL, &ms_matView);
	ms_matInverseViewYAxis._11 = ms_matInverseView._11;
	ms_matInverseViewYAxis._12 = ms_matInverseView._12;
	ms_matInverseViewYAxis._21 = ms_matInverseView._21;
	ms_matInverseViewYAxis._22 = ms_matInverseView._22;
}

void CGraphicBase::UpdatePipeLineMatrix()
{
	UpdateProjMatrix();
	UpdateViewMatrix();
}

void CGraphicBase::SetViewport(DWORD dwX, DWORD dwY, DWORD dwWidth, DWORD dwHeight, float fMinZ, float fMaxZ)
{
	ms_Viewport.TopLeftX = static_cast<FLOAT>(dwX);
	ms_Viewport.TopLeftY = static_cast<FLOAT>(dwY);
	ms_Viewport.Width = static_cast<FLOAT>(dwWidth);
	ms_Viewport.Height = static_cast<FLOAT>(dwHeight);
	ms_Viewport.MinDepth = fMinZ;
	ms_Viewport.MaxDepth = fMaxZ;
}

void CGraphicBase::GetTargetPosition(float * px, float * py, float * pz)
{
	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCamera)
	{
		*px = *py = *pz = 0.0f;
		return;
	}
	*px = pCamera->GetTarget().x;
	*py = pCamera->GetTarget().y;
	*pz = pCamera->GetTarget().z;
}

void CGraphicBase::GetCameraPosition(float * px, float * py, float * pz)
{
	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCamera)
	{
		*px = *py = *pz = 0.0f;
		return;
	}
	*px = pCamera->GetEye().x;
	*py = pCamera->GetEye().y;
	*pz = pCamera->GetEye().z;
}

void CGraphicBase::GetMatrix(Matrix* pRetMatrix) const
{
	CMatrixStack* pStack = GetActiveMatrixStack();
	assert(pStack != NULL);
	*pRetMatrix = *pStack->GetTop();
}

const Matrix* CGraphicBase::GetMatrixPointer() const
{
	CMatrixStack* pStack = GetActiveMatrixStack();
	assert(pStack != NULL);
	return pStack->GetTop();
}

void CGraphicBase::GetSphereMatrix(Matrix* pMatrix, float fValue)
{
	MatrixIdentity(pMatrix);
	pMatrix->_11 = fValue * ms_matWorldView._11;
	pMatrix->_21 = fValue * ms_matWorldView._21;
	pMatrix->_31 = fValue * ms_matWorldView._31;
	pMatrix->_41 = fValue;
	pMatrix->_12 = -fValue * ms_matWorldView._12;
	pMatrix->_22 = -fValue * ms_matWorldView._22;
	pMatrix->_32 = -fValue * ms_matWorldView._32;
	pMatrix->_42 = -fValue;
}

void CGraphicBase::PushMatrix()
{
	GetActiveMatrixStack()->Push();
}

void CGraphicBase::Scale(float x, float y, float z)
{
	GetActiveMatrixStack()->Scale(x, y, z);
}

void CGraphicBase::Rotate(float degree, float x, float y, float z)
{
	Vector3 vec(x, y, z);
	GetActiveMatrixStack()->RotateAxis(&vec, ToRadian(degree));
}

void CGraphicBase::RotateLocal(float degree, float x, float y, float z)
{
	Vector3 vec(x, y, z);
	GetActiveMatrixStack()->RotateAxisLocal(&vec, ToRadian(degree));
}

void CGraphicBase::MultMatrix(const Matrix* pMat)
{
	GetActiveMatrixStack()->MultMatrix(pMat);
}

void CGraphicBase::MultMatrixLocal(const Matrix* pMat)
{
	GetActiveMatrixStack()->MultMatrixLocal(pMat);
}

void CGraphicBase::RotateYawPitchRollLocal(float fYaw, float fPitch, float fRoll)
{
	GetActiveMatrixStack()->RotateYawPitchRollLocal(ToRadian(fYaw), ToRadian(fPitch), ToRadian(fRoll));
}

void CGraphicBase::Translate(float x, float y, float z)
{
	GetActiveMatrixStack()->Translate(x, y, z);
}

void CGraphicBase::LoadMatrix(const Matrix& c_rSrcMatrix)
{
	GetActiveMatrixStack()->LoadMatrix(&c_rSrcMatrix);
}

void CGraphicBase::PopMatrix()
{
	GetActiveMatrixStack()->Pop();
}

DWORD CGraphicBase::GetColor(float r, float g, float b, float a)
{
	BYTE argb[4] =
	{
		(BYTE) (255.0f * b),
		(BYTE) (255.0f * g),
		(BYTE) (255.0f * r),
		(BYTE) (255.0f * a)
	};

	return *((DWORD *) argb);
}

void CGraphicBase::InitScreenEffect()
{
	ms_dwWavingEndTime = 0;
	ms_dwFlashingEndTime = 0;
	ms_iWavingPower = 0;
	ms_FlashingColor = Color(0.0f, 0.0f, 0.0f, 0.0f);
}

void CGraphicBase::SetScreenEffectWaving(float fDuringTime, int iPower)
{
	ms_dwWavingEndTime = DX::StepTimer::instance().GetTotalMillieSeconds() + long(fDuringTime * 1000.0f);
	ms_iWavingPower = iPower;
}

void CGraphicBase::SetScreenEffectFlashing(float fDuringTime, const Color& c_rColor)
{
	ms_dwFlashingEndTime = DX::StepTimer::instance().GetTotalMillieSeconds() + long(fDuringTime * 1000.0f);
	ms_FlashingColor = c_rColor;
}

DWORD CGraphicBase::GetFaceCount()
{
	return ms_faceCount;
}

void CGraphicBase::ResetFaceCount()
{
	ms_faceCount = 0;
}

HRESULT CGraphicBase::GetLastResult()
{
	return ms_hLastResult;
}

CGraphicBase::CGraphicBase()
{
}

CGraphicBase::~CGraphicBase()
{
}



ID3D11ShaderResourceView* CGraphicBase::ResolveAndGetDepthSRV()
{
#ifdef ENABLE_SSAO
#ifdef ENABLE_MSAA
	if (ms_uMSAASampleCount > 1)
	{
		if (!ms_pMSAADepthStencilSRV || !ms_pResolvedDepthRTV)
			return NULL;
		// v134: already resolved this frame and no depth was written since -> reuse.
		// Saves one full-screen 8x depth resolve per frame (Hi-Z + ASSAO shared it).
		const int iNowFrame = SHADERMANAGER.GetFrameCount();
		if (ms_iResolvedDepthFrame == iNowFrame && ms_pResolvedDepthSRV)
			return ms_pResolvedDepthSRV;
		// MSAA depth is still the DSV — binding it as SRV too makes D3D drop one side
		// and ASSAO gets garbage depth (screen-space “shadows” that follow the camera).
		// Save/restore the real OM pair; do NOT use GetDepthStencilView() after PostFX
		// redirects (that returned 1x swapchain depth and broke MSAA+SSAO).
		ID3D11DeviceContext* pCtx = SHADERMANAGER.GetActiveContext();
		ID3D11RenderTargetView* pSavedRTV = nullptr;
		ID3D11DepthStencilView* pSavedDSV = nullptr;
		if (pCtx)
			pCtx->OMGetRenderTargets(1, &pSavedRTV, &pSavedDSV);

		if (pCtx)
		{
			ID3D11RenderTargetView* pUnbindDSV[1] = { pSavedRTV };
			pCtx->OMSetRenderTargets(pSavedRTV ? 1u : 0u, pSavedRTV ? pUnbindDSV : nullptr, nullptr);
		}

		// Always resolve at the real depth-RT size — not ms_Viewport (combat FX /
		// UI can leave a smaller viewport → partial resolve → depth holes → AO
		// stains on the sky that stick to the camera).
		UINT resolveW = (UINT)GetViewport().Width;
		UINT resolveH = (UINT)GetViewport().Height;
		if (ms_pResolvedDepthTex)
		{
			D3D11_TEXTURE2D_DESC depthDesc = {};
			ms_pResolvedDepthTex->GetDesc(&depthDesc);
			if (depthDesc.Width > 0 && depthDesc.Height > 0)
			{
				resolveW = depthDesc.Width;
				resolveH = depthDesc.Height;
			}
		}
		SHADERMANAGER.RenderDepthResolve(ms_pMSAADepthStencilSRV, ms_pResolvedDepthRTV,
		                                 resolveW, resolveH);
		ms_iResolvedDepthFrame = iNowFrame;

		if (pCtx)
		{
			ID3D11RenderTargetView* pRestRTV[1] = { pSavedRTV };
			pCtx->OMSetRenderTargets(pSavedRTV ? 1u : 0u, pSavedRTV ? pRestRTV : nullptr, pSavedDSV);
			if (pSavedRTV) pSavedRTV->Release();
			if (pSavedDSV) pSavedDSV->Release();
		}
		return ms_pResolvedDepthSRV;
	}
#endif
	// 1x: the depth texture is still the DSV. Sampling it while bound makes D3D
	// drop one side, and ASSAO then paints screen-space blobs that follow the camera.
	if (ms_pDepthStencilSRV)
	{
		ID3D11DeviceContext* pCtx = SHADERMANAGER.GetActiveContext();
		if (pCtx)
		{
			ID3D11RenderTargetView* pRTV = nullptr;
			ID3D11DepthStencilView* pDSV = nullptr;
			pCtx->OMGetRenderTargets(1, &pRTV, &pDSV);
			if (pDSV)
			{
				ID3D11RenderTargetView* pKeep = pRTV;
				pCtx->OMSetRenderTargets(pKeep ? 1u : 0u, pKeep ? &pKeep : nullptr, nullptr);
				pDSV->Release();
			}
			if (pRTV)
				pRTV->Release();
		}
	}
	return ms_pDepthStencilSRV;
#else
	return NULL;
#endif
}

bool CGraphicBase::ConsumeWorldPostFXDone()
{
#ifdef ENABLE_BLOOM
	bool b = ms_bWorldPostFXDone;
	ms_bWorldPostFXDone = false;
	ms_bPostFXOnSwapchain = false;
	return b;
#else
	return false;
#endif
}

void CGraphicBase::PushHoldOffscreenRenderTarget()
{
	++s_nHoldOffscreenRT;
}

void CGraphicBase::PopHoldOffscreenRenderTarget()
{
	if (s_nHoldOffscreenRT > 0)
		--s_nHoldOffscreenRT;
}

void CGraphicBase::ResetHoldOffscreenRenderTarget()
{
	s_nHoldOffscreenRT = 0;
}

bool CGraphicBase::IsHoldingOffscreenRenderTarget()
{
	return s_nHoldOffscreenRT > 0;
}

void CGraphicBase::ForceMainBackbufferAndFullscreenViewport(UINT width, UINT height)
{
	s_nHoldOffscreenRT = 0;
	float fW = (float)((width > 0) ? width : ((ms_iWidth > 0) ? ms_iWidth : 1024));
	float fH = (float)((height > 0) ? height : ((ms_iHeight > 0) ? ms_iHeight : 768));
	ms_Viewport.TopLeftX = 0.0f;
	ms_Viewport.TopLeftY = 0.0f;
	ms_Viewport.Width = fW;
	ms_Viewport.Height = fH;
	ms_Viewport.MinDepth = 0.0f;
	ms_Viewport.MaxDepth = 1.0f;

	ID3D11DeviceContext* pCtx = GetActiveContext();
	ID3D11RenderTargetView* pRTV = GetRenderTargetView();
	if (pCtx && pRTV)
	{
		pCtx->OMSetRenderTargets(1, &pRTV, GetDepthStencilView());
		pCtx->RSSetViewports(1, &ms_Viewport);
	}
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetViewportSize(fW, fH);
}

void CGraphicBase::RestoreMainRenderTarget()
{
	if (s_nHoldOffscreenRT > 0)
		return;
	ID3D11DeviceContext* pCtx = GetActiveContext();
	ID3D11RenderTargetView* pRTV = GetRenderTargetView();
	if (!pCtx || !pRTV)
		return;

	ID3D11DepthStencilView* pDSV = GetDepthStencilView();
	pCtx->OMSetRenderTargets(1, &pRTV, pDSV);

	D3D11_VIEWPORT vp = ms_Viewport;
	float fW = (float)((ms_iWidth > 0) ? ms_iWidth : 1024);
	float fH = (float)((ms_iHeight > 0) ? ms_iHeight : 768);
	// During upscale world-pass, ms_Viewport is intentionally the internal size —
	// do not "heal" it back to display (that desyncs RS viewport from the RT).
	const bool bUpscaleWorld =
		false;
	if (!bUpscaleWorld && (vp.Width < fW * 0.98f || vp.Height < fH * 0.98f
		|| vp.TopLeftX > 0.5f || vp.TopLeftY > 0.5f
		|| vp.Width < 64.0f || vp.Height < 64.0f))
	{
		vp.TopLeftX = 0.0f;
		vp.TopLeftY = 0.0f;
		vp.Width = fW;
		vp.Height = fH;
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		ms_Viewport = vp;
	}
	else if (bUpscaleWorld)
	{
		vp.TopLeftX = 0.0f;
		vp.TopLeftY = 0.0f;
		vp.Width = fW;
		vp.Height = fH;
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		ms_Viewport = vp;
	}
	pCtx->RSSetViewports(1, &vp);
}

bool CGraphicBase::ApplyWorldPostFX()
{
#ifdef ENABLE_BLOOM
	static bool s_lastSSAOEnabled = false;
	static bool s_loggedSSAOPass = false;
	if (s_lastSSAOEnabled != ms_bSSAOEnabled)
	{
		TraceError("[ASSAO] Render state changed: enabled=%d MSAA_samples=%u DoF=%d Bloom=%d resources={rtv:%d srv:%d depth:%d msaaDepth:%d resolved:%d}",
			ms_bSSAOEnabled ? 1 : 0, (unsigned int)ms_uMSAASampleCount,
			SHADERMANAGER.IsDoFEnabled() ? 1 : 0, ms_bBloomEnabled ? 1 : 0,
			ms_pSSAO_RTV ? 1 : 0, ms_pSSAO_SRV ? 1 : 0, ms_pDepthStencilSRV ? 1 : 0,
#ifdef ENABLE_MSAA
			ms_pMSAADepthStencilSRV ? 1 : 0,
#else
			0,
#endif
			ms_pResolvedDepthSRV ? 1 : 0);
		s_lastSSAOEnabled = ms_bSSAOEnabled;
		s_loggedSSAOPass = false;
	}
	// If upscale already wrote the swapchain, do NOT clear the done flag — otherwise
	// Present resolves stale MSAA over the sharp image when no PostFX stage runs.
	bool bKeepUpscaleDone = false;
	if (!bKeepUpscaleDone)
	{
		ms_bWorldPostFXDone = false;
		ms_bPostFXOnSwapchain = false;
	}
	if (!ms_pContext || !ms_pSceneTextureSRV)
		return false;
	DX11PASS_SCOPE(DX11PASS_POSTFX_TOTAL);
	CDx11PassProfiler::Instance().SetPassRTSize(DX11PASS_POSTFX_TOTAL,
		(UINT)ms_Viewport.Width, (UINT)ms_Viewport.Height);
	// Fog is per-material only. Do NOT force PostFX for fog — that rebound PerFrame
	// over CBBloom and ApplyAtmosphericFog washed the whole screen white.
	// "Composite" = anything that writes through RenderBloom (bloom/rays/ssao/color grade).
	// After render-scale upscale, world depth lived on the internal RT — swapchain/
	// MSAA depth is empty. Godrays/DoF/SSAO sampling it produces blue noise/sparkle on terrain.
	bool bUpscaleNoDepth = false;
	const bool bGodRaysOk = SHADERMANAGER.IsGodRaysEnabled() && !bUpscaleNoDepth;
	const bool bComposite = (ms_bBloomEnabled || bGodRaysOk
#ifdef ENABLE_SSAO
		|| (ms_bSSAOEnabled && !bUpscaleNoDepth)
#endif
#ifdef ENABLE_SETTING_COLOR
		|| SHADERMANAGER.HasColorGrade()
#endif
		);
	// SMAA can run on its own (no composite needed).
	const bool bSMAA = SHADERMANAGER.IsSMAAEnabled()
		&& ms_pAAColorRTV && ms_pAAColorSRV && ms_pAAEdgesRTV && ms_pAAEdgesSRV;
	// Depth of Field needs its full-res result buffer + all 4 half-res scratch buffers.
	const bool bDoF = !bUpscaleNoDepth && SHADERMANAGER.IsDoFEnabled()
		&& ms_pAAColorRTV && ms_pAAColorSRV && ms_pDoFResultRTV && ms_pDoFResultSRV
		&& ms_pDoFGenRTV && ms_pDoFDilateRTV && ms_pDoFFarRTV && ms_pDoFNearRTV;
	// After upscale with no PostFX stages: keep ms_bWorldPostFXDone so Present
	// does not ResolveMSAA over the sharp image (empty MSAA buffer this frame).
	if (!bComposite && !bSMAA && !bDoF)
		return bKeepUpscaleDone;

#ifdef ENABLE_MSAA
	{
		DX11PASS_SCOPE(DX11PASS_POSTFX_RESOLVE);
		GpuFrameTimer_Mark(ms_pContext, GPU_SEG_POST);
		ResolveMSAAToSceneTexture();
		GpuFrameTimer_Mark(ms_pContext, GPU_SEG_RSLV);
	}
#endif

#ifdef ENABLE_SSAO
	ID3D11ShaderResourceView* pSSAO_SRV = nullptr;
	ID3D11ShaderResourceView* pDepthSRV = nullptr;
	if (!bUpscaleNoDepth && ms_bSSAOEnabled && ms_pSSAO_RTV && SHADERMANAGER.GetFrameCount() > 15)
	{
		DX11PASS_SCOPE(DX11PASS_POSTFX_SSAO);
		// Match ASSAO viewport to the AO/depth RT size, not ms_Viewport (can be
		// shrunk by combat FX and then ASSAO writes a partial / stretched mask).
		UINT fullW = (UINT)ms_Viewport.Width;
		UINT fullH = (UINT)ms_Viewport.Height;
		if (ms_pSSAO_RT)
		{
			D3D11_TEXTURE2D_DESC aoDesc = {};
			ms_pSSAO_RT->GetDesc(&aoDesc);
			if (aoDesc.Width > 0 && aoDesc.Height > 0)
			{
				fullW = aoDesc.Width;
				fullH = aoDesc.Height;
			}
		}
		pDepthSRV = ResolveAndGetDepthSRV();
		if (pDepthSRV)
		{
			if (!s_loggedSSAOPass)
			{
				TraceError("[ASSAO] Executing pass: viewport=%ux%u depthSRV=OK outputRTV=OK frame=%u",
					fullW, fullH, (unsigned int)SHADERMANAGER.GetFrameCount());
				s_loggedSSAOPass = true;
			}
			// Always regenerate. Skipping frames reuses last screen-space AO without
			// reprojection — during combat the stale dark patches stick to the camera
			// until motion stops (looks like black smears on the frame).
			SHADERMANAGER.RenderSSAOPass(pDepthSRV, ms_pSSAO_RTV, fullW, fullH, fullW, fullH);
			pSSAO_SRV = ms_pSSAO_SRV;
		}
		else if (!s_loggedSSAOPass)
		{
			TraceError("[ASSAO] PASS BLOCKED: ResolveAndGetDepthSRV returned NULL (MSAA_samples=%u)",
				(unsigned int)ms_uMSAASampleCount);
			s_loggedSSAOPass = true;
		}
		GpuFrameTimer_Mark(ms_pContext, GPU_SEG_AO);
	}
#endif

	// After MSAA depth resolve + SSAO: switch OM to 1x swapchain for bloom/composite.
#ifdef ENABLE_MSAA
	if (ms_uMSAASampleCount > 1 && ms_pRenderTargetView)
	{
		ms_bPostFXOnSwapchain = true;
		if (ms_pContext)
			ms_pContext->OMSetRenderTargets(1, &ms_pRenderTargetView, ms_pDepthStencilView);
	}
#endif

	// Depth resolve only when godrays/DoF/SSAO need it — color-grade/SMAA alone
	// must not pay a full-screen resolve every frame.
	const bool bNeedDepth =
		bGodRaysOk
		|| bDoF
#ifdef ENABLE_SSAO
		|| (ms_bSSAOEnabled && !bUpscaleNoDepth)
#endif
		;
	ID3D11ShaderResourceView* pDepthForRays = nullptr;
	if (bNeedDepth)
	{
#ifdef ENABLE_SSAO
		pDepthForRays = (pDepthSRV != nullptr) ? pDepthSRV : ResolveAndGetDepthSRV();
#else
		pDepthForRays = ResolveAndGetDepthSRV();
#endif
	}
#ifdef ENABLE_GODRAYS
	// Godrays every other frame — reuse last RT (almost invisible at 90+ FPS).
	static unsigned s_godRayFrame = 0;
	++s_godRayFrame;
	const bool bGodRaysThisFrame = bGodRaysOk && ((s_godRayFrame & 1u) == 0u);
	if (bGodRaysThisFrame && ms_pGodRaysRTV)
	{
		DX11PASS_SCOPE(DX11PASS_POSTFX_GODRAYS);
		SHADERMANAGER.RenderGodRaysPass(
			ms_pSceneTextureSRV, ms_pGodRaysRTV,
			max(1u, (UINT)ms_Viewport.Width / 4),
			max(1u, (UINT)ms_Viewport.Height / 4),
			pDepthForRays);
	}
	ID3D11ShaderResourceView* pGodRaysSRV = bGodRaysOk ? ms_pGodRaysSRV : nullptr;
#else
	ID3D11ShaderResourceView* pGodRaysSRV = nullptr;
#endif

#ifndef ENABLE_SSAO
	ID3D11ShaderResourceView* pSSAO_SRV = nullptr;
#endif

	// Composite target: internal upscale RT while world-pass is active; else
	// swapchain when MSAA (single-resolve path); else current game RT.
	ID3D11RenderTargetView* pGameRTV = GetRenderTargetView();
#ifdef ENABLE_MSAA
	const bool bUpscaleWorld = false;
	if (!bUpscaleWorld && ms_uMSAASampleCount > 1 && ms_pRenderTargetView)
		pGameRTV = ms_pRenderTargetView;
#endif
	if (!pGameRTV)
		return false;

	const UINT fullW = (UINT)ms_Viewport.Width;
	const UINT fullH = (UINT)ms_Viewport.Height;

	// Post-FX chain: Composite -> DoF -> SMAA. Each stage transforms a full-res
	// colour buffer; the LAST active stage writes straight to the game RT. Two
	// full-res scratch buffers (A = AA colour, B = DoF result) ping-pong between them.
	// DoF needs the resolved depth SRV; if it is unavailable this frame, skip DoF
	// (otherwise its early-out would leave the game RT stale).
	const bool bDoFRun = bDoF && (pDepthForRays != nullptr);

	ID3D11RenderTargetView* pingRTV[2] = { ms_pAAColorRTV, ms_pDoFResultRTV };
	ID3D11ShaderResourceView* pingSRV[2] = { ms_pAAColorSRV, ms_pDoFResultSRV };
	int remaining = (bComposite ? 1 : 0) + (bDoFRun ? 1 : 0) + (bSMAA ? 1 : 0);
	int ping = 0;
	ID3D11ShaderResourceView* cur = ms_pSceneTextureSRV;

	if (bComposite)
	{
		if (ms_bSSAOEnabled && !pSSAO_SRV)
			TraceError("[ASSAO] Composite fallback: enabled but SSAO SRV is NULL");
		--remaining;
		ID3D11RenderTargetView* out = (remaining == 0) ? pGameRTV : pingRTV[ping];
		DX11PASS_SCOPE(DX11PASS_POSTFX_BLOOM);
		SHADERMANAGER.RenderBloom(
			cur,
			ms_pBloomRTA_RTV, ms_pBloomRTA_SRV,
			ms_pBloomRTB_RTV, ms_pBloomRTB_SRV,
			max(1u, fullW / 4), max(1u, fullH / 4),
			pGodRaysSRV, pSSAO_SRV,
			out, fullW, fullH, pDepthForRays);
		if (remaining != 0) { cur = pingSRV[ping]; ping ^= 1; }
		GpuFrameTimer_Mark(ms_pContext, GPU_SEG_BLOOM);
	}

	if (bDoFRun)
	{
		--remaining;
		ID3D11RenderTargetView* out = (remaining == 0) ? pGameRTV : pingRTV[ping];
		DX11PASS_SCOPE(DX11PASS_POSTFX_DOF);
		SHADERMANAGER.RenderDoF(
			cur, pDepthForRays,
			ms_pDoFGenRTV,    ms_pDoFGenSRV,
			ms_pDoFDilateRTV, ms_pDoFDilateSRV,
			ms_pDoFFarRTV,    ms_pDoFFarSRV,
			ms_pDoFNearRTV,   ms_pDoFNearSRV,
			out, fullW, fullH);
		if (remaining != 0) { cur = pingSRV[ping]; ping ^= 1; }
		GpuFrameTimer_Mark(ms_pContext, GPU_SEG_DOF);
	}

	if (bSMAA)
	{
		DX11PASS_SCOPE(DX11PASS_POSTFX_SMAA);
		SHADERMANAGER.RenderSMAA(
			cur,
			ms_pAAEdgesRTV, ms_pAAEdgesSRV,
			pGameRTV, fullW, fullH);
		GpuFrameTimer_Mark(ms_pContext, GPU_SEG_AA);
	}

	SHADERMANAGER.UnbindPixelShaderResources();
	// Mark done BEFORE Restore so GetRenderTargetView() redirects HUD to swapchain.
	// When upscale world-pass is active, UpscaleManager::EndWorldPassAndUpscale sets the flag.
		ms_bWorldPostFXDone = true;
	RestoreMainRenderTarget();

	return true;
#else
	return false;
#endif
}

BYTE CGraphicBase::ms_iMSAALevel = 1; // default 2x (0=off,1=2x,2=4x,3=8x)

//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
