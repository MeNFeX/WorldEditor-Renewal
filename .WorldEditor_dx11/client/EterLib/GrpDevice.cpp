#include "StdAfx.h"
#include "GrpDevice.h"
#include "MatrixStack.h"
#include "ShaderManager.h"
#include "StateManager.h"
#include "VTFInstanceManager.h"
#include "Dx11PassProfiler.h"
#include "VolumetricFog.h"
#include "AtmosphereRenderer.h"
#include "../eterBase/Stl.h"
#include "../eterBase/Debug.h"
#include "../eterBase/ClientPath.h"
#include "../eterBase/ClientDebugFiles.h"
#include "../eterBase/StartupClientLog.h"

#include <dxgi1_2.h>
#include <dxgi1_6.h>
#include <intrin.h>
#include <stdarg.h>

static void D3D11Log(const char* fmt, ...)
{
	static FILE* s_fp = NULL;
	static bool s_tried = false;
#if AMERIA_DEBUG_FILES()
	if (!s_tried)
	{
		s_tried = true;
		ClientPath_EnsureDir(CLIENT_LOGS_DIR);
		s_fp = fopen(CLIENT_LOG_PATH("d3d11.log"), "wt");
	}
#else
	(void)s_tried;
#endif

	char buf[1024];
	va_list ap;
	va_start(ap, fmt);
	_vsnprintf(buf, sizeof(buf), fmt, ap);
	va_end(ap);
	buf[sizeof(buf) - 1] = 0;

#if AMERIA_DEBUG_FILES()
	if (s_fp)
	{
		fputs(buf, s_fp);
		fputc('\n', s_fp);
		fflush(s_fp);
	}
	TraceError("%s", buf);
#else
	(void)buf;
#endif
}

bool GRAPHICS_CAPS_CAN_NOT_DRAW_LINE = false;
bool GRAPHICS_CAPS_CAN_NOT_DRAW_SHADOW = false;
bool GRAPHICS_CAPS_HALF_SIZE_IMAGE = false;
bool GRAPHICS_CAPS_CAN_NOT_TEXTURE_ADDRESS_BORDER = false;
bool GRAPHICS_CAPS_SOFTWARE_TILING = false;

bool g_isBrowserMode = false;
RECT g_rcBrowser;

static CShaderManager gs_kShaderManager;

static CVTFInstanceManager gs_kVTFInstanceManager;
static CVolumetricFog gs_kVolumetricFog;

bool CPU_HAS_SSE2 = true;

static DWORD s_MaxTextureWidth = 16384;
static DWORD s_MaxTextureHeight = 16384;


CGraphicDevice::CGraphicDevice()
	: m_uBackBufferCount(1)
	, m_bWindowed(true)
	, m_bVSync(false)
	, m_bTearingSupported(false)
	, m_bSwapChainAllowTearing(false)
	, m_bLastPresentTearing(false)
	, m_lastPresentTicks(0)
	, m_pStateManager(nullptr)
{
	StartupClientLog_Write("CGraphicDevice ctor");
	__Initialize();
	StartupClientLog_Write("CGraphicDevice ctor done");
}

CGraphicDevice::~CGraphicDevice()
{
	Destroy();
}

void CGraphicDevice::__Initialize()
{
	ms_iD3DAdapterInfo = 0;
	ms_iD3DDevInfo = 0;
	ms_iD3DModeInfo = 0;

	ms_pDevice = nullptr;
	ms_pContext = nullptr;
	ms_pSwapChain = nullptr;
	ms_pDXGIFactory = nullptr;
	ms_pRenderTargetView = nullptr;
	ms_pDepthStencilView = nullptr;
	ms_pDepthStencilBuffer = nullptr;
	ms_pMatrixStack = nullptr;
	ms_dxgiBackBufferFormat = DXGI_FORMAT_B8G8R8A8_UNORM;
	m_pStateManager = nullptr;

#ifdef ENABLE_MSAA
	ms_pMSAARenderTarget = nullptr;
	ms_pMSAARenderTargetView = nullptr;
	ms_pMSAADepthStencilBuffer = nullptr;
	ms_pMSAADepthStencilView = nullptr;
	ms_uMSAASampleCount = 1;
#endif

#ifdef ENABLE_SSAO
	ms_pDepthStencilSRV = nullptr;
	ms_pDepthStencilViewReadOnly = nullptr;
#ifdef ENABLE_MSAA
	ms_pMSAADepthStencilSRV = nullptr;
#endif
	ms_pResolvedDepthTex = nullptr;
	ms_pResolvedDepthRTV = nullptr;
	ms_pResolvedDepthSRV = nullptr;
	ms_pSSAO_RT = nullptr;
	ms_pSSAO_RTV = nullptr;
	ms_pSSAO_SRV = nullptr;
	ms_pSSAOBlur_RT = nullptr;
	ms_pSSAOBlur_RTV = nullptr;
	ms_pSSAOBlur_SRV = nullptr;
	ms_bSSAOEnabled = false;
#endif

#ifdef ENABLE_BLOOM
	ms_pSceneTexture = nullptr;
	ms_pSceneTextureRTV = nullptr;
	ms_pSceneTextureSRV = nullptr;
	ms_pBloomRTA = nullptr;
	ms_pBloomRTA_RTV = nullptr;
	ms_pBloomRTA_SRV = nullptr;
	ms_pBloomRTB = nullptr;
	ms_pBloomRTB_RTV = nullptr;
	ms_pBloomRTB_SRV = nullptr;
	ms_pAAColor = nullptr;
	ms_pAAColorRTV = nullptr;
	ms_pAAColorSRV = nullptr;
	ms_pAAEdges = nullptr;
	ms_pAAEdgesRTV = nullptr;
	ms_pAAEdgesSRV = nullptr;
	ms_pDoFResult = nullptr; ms_pDoFResultRTV = nullptr; ms_pDoFResultSRV = nullptr;
	ms_pDoFGen = nullptr; ms_pDoFGenRTV = nullptr; ms_pDoFGenSRV = nullptr;
	ms_pDoFDilate = nullptr; ms_pDoFDilateRTV = nullptr; ms_pDoFDilateSRV = nullptr;
	ms_pDoFFar = nullptr; ms_pDoFFarRTV = nullptr; ms_pDoFFarSRV = nullptr;
	ms_pDoFNear = nullptr; ms_pDoFNearRTV = nullptr; ms_pDoFNearSRV = nullptr;
	ms_bBloomEnabled = false;
#ifdef ENABLE_GODRAYS
	ms_pGodRaysRT = nullptr;
	ms_pGodRaysRTV = nullptr;
	ms_pGodRaysSRV = nullptr;
#endif
#endif


	ms_dwWavingEndTime = 0;
	ms_dwFlashingEndTime = 0;

	ZeroMemory(&m_SwapChainDesc, sizeof(m_SwapChainDesc));

	__InitializeDefaultIndexBufferList();
	__InitializePDTVertexBufferList();
}

void CGraphicDevice::RegisterWarningString(UINT uiMsg, const char* c_szString)
{
	m_kMap_strWarningMessage[uiMsg] = c_szString;
}

void CGraphicDevice::__WarningMessage(HWND hWnd, UINT uiMsg)
{
	if (m_kMap_strWarningMessage.end() == m_kMap_strWarningMessage.find(uiMsg))
		return;
	MessageBox(hWnd, m_kMap_strWarningMessage[uiMsg].c_str(), "Warning", MB_OK | MB_TOPMOST);
}

void CGraphicDevice::MoveWebBrowserRect(const RECT& c_rcWebPage)
{
	g_rcBrowser = c_rcWebPage;
}

void CGraphicDevice::EnableWebBrowserMode(const RECT& c_rcWebPage)
{
	g_isBrowserMode = true;
	g_rcBrowser = c_rcWebPage;
}

void CGraphicDevice::DisableWebBrowserMode()
{
	g_isBrowserMode = false;
}

bool CGraphicDevice::ResizeBuffers(UINT uWidth, UINT uHeight)
{
	if (!ms_pSwapChain || !ms_pDevice)
		return false;

	if (m_SwapChainDesc.BufferDesc.Width == uWidth &&
		m_SwapChainDesc.BufferDesc.Height == uHeight)
		return true;

	// Release existing back buffer resources
	__ReleaseBackBufferResources();

	// Resize swap chain buffers.
	HRESULT hr = ms_pSwapChain->ResizeBuffers(
		0,
		uWidth,
		uHeight,
		m_SwapChainDesc.BufferDesc.Format,
		m_SwapChainDesc.Flags
	);

	if (FAILED(hr))
	{
		TraceError("CGraphicDevice::ResizeBuffers - ResizeBuffers failed: 0x%08X", hr);
		return false;
	}

	// Update stored dimensions
	m_SwapChainDesc.BufferDesc.Width = uWidth;
	m_SwapChainDesc.BufferDesc.Height = uHeight;
	ms_iWidth = uWidth;
	ms_iHeight = uHeight;

	// Recreate render target view
	if (!__CreateRenderTargetView())
		return false;

	// Recreate depth stencil view
	if (!__CreateDepthStencilView(uWidth, uHeight))
		return false;

#ifdef ENABLE_MSAA
	// Recreate MSAA resources at new size
	__CreateMSAARenderTarget(uWidth, uHeight);
#endif

#ifdef ENABLE_GLASS_TOOLTIP
	if (!CGraphicBase::EnsureUIGlassCopy(uWidth, uHeight))
		Tracef("ResizeBuffers: UI glass copy not available at new size\n");
#endif

#ifdef ENABLE_BLOOM
	// Keep PostFX sized to the display only if something still needs them.
	if (ms_pSceneTexture)
	{
		if (!__CreateBloomResources(uWidth, uHeight))
		{
			Tracef("ResizeBuffers: Bloom resources not available at new size\n");
			ms_bBloomEnabled = false;
		}
	}
#endif

#ifdef ENABLE_SSAO
	if (ms_pSSAO_RT)
	{
		if (!__CreateSSAOResources(uWidth, uHeight))
		{
			Tracef("ResizeBuffers: SSAO resources not available at new size\n");
			ms_bSSAOEnabled = false;
		}
	}
#endif


	// Update viewport
	ms_Viewport.Width = (float)uWidth;
	ms_Viewport.Height = (float)uHeight;
	ms_pContext->RSSetViewports(1, &ms_Viewport);

	// Rebind render targets (MSAA if available)
	ID3D11RenderTargetView* pRTV = GetRenderTargetView();
	ID3D11DepthStencilView* pDSV = GetDepthStencilView();
	ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);

	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetDefaultState();

	return true;
}

CGraphicDevice::EDeviceState CGraphicDevice::GetDeviceState()
{
	if (!ms_pDevice)
		return DEVICESTATE_NULL;

	// Check for device removal (driver crash/update)
	HRESULT hr = ms_pDevice->GetDeviceRemovedReason();
	if (FAILED(hr))
		return DEVICESTATE_BROKEN;

	return DEVICESTATE_OK;
}

bool CGraphicDevice::__CreateRenderTargetView()
{
	// Get the back buffer
	ID3D11Texture2D* pBackBuffer = nullptr;
	HRESULT hr = ms_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBackBuffer);
	if (FAILED(hr))
	{
		TraceError("Failed to get back buffer: 0x%08X", hr);
		return false;
	}

	// Create render target view
	hr = ms_pDevice->CreateRenderTargetView(pBackBuffer, nullptr, &ms_pRenderTargetView);
	pBackBuffer->Release();

	if (FAILED(hr))
	{
		TraceError("Failed to create render target view: 0x%08X", hr);
		return false;
	}

	return true;
}

bool CGraphicDevice::__CreateDepthStencilView(int width, int height)
{
	// Create depth stencil texture
	D3D11_TEXTURE2D_DESC depthStencilDesc;
	ZeroMemory(&depthStencilDesc, sizeof(depthStencilDesc));
	depthStencilDesc.Width = width;
	depthStencilDesc.Height = height;
	depthStencilDesc.MipLevels = 1;
	depthStencilDesc.ArraySize = 1;
#ifdef ENABLE_SSAO
	depthStencilDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;
	depthStencilDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
#else
	depthStencilDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthStencilDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
#endif
	depthStencilDesc.SampleDesc.Count = 1;
	depthStencilDesc.SampleDesc.Quality = 0;
	depthStencilDesc.Usage = D3D11_USAGE_DEFAULT;
	depthStencilDesc.CPUAccessFlags = 0;
	depthStencilDesc.MiscFlags = 0;

	HRESULT hr = ms_pDevice->CreateTexture2D(&depthStencilDesc, nullptr, &ms_pDepthStencilBuffer);
	if (FAILED(hr))
	{
		TraceError("Failed to create depth stencil buffer: 0x%08X", hr);
		return false;
	}

	// Create depth stencil view
	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc;
	ZeroMemory(&dsvDesc, sizeof(dsvDesc));
	dsvDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	dsvDesc.Texture2D.MipSlice = 0;

	hr = ms_pDevice->CreateDepthStencilView(ms_pDepthStencilBuffer, &dsvDesc, &ms_pDepthStencilView);
	if (FAILED(hr))
	{
		TraceError("Failed to create depth stencil view: 0x%08X", hr);
		return false;
	}

#ifdef ENABLE_SSAO
	// Create SRV for reading depth in SSAO shader
	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
	ZeroMemory(&srvDesc, sizeof(srvDesc));
	srvDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;
	srvDesc.Texture2D.MostDetailedMip = 0;

	hr = ms_pDevice->CreateShaderResourceView(ms_pDepthStencilBuffer, &srvDesc, &ms_pDepthStencilSRV);
	if (FAILED(hr))
	{
		TraceError("Failed to create depth stencil SRV: 0x%08X", hr);
		return false;
	}

	D3D11_DEPTH_STENCIL_VIEW_DESC dsvReadOnlyDesc = {};
	dsvReadOnlyDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	dsvReadOnlyDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	dsvReadOnlyDesc.Texture2D.MipSlice = 0;
	dsvReadOnlyDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_STENCIL;
	hr = ms_pDevice->CreateDepthStencilView(ms_pDepthStencilBuffer, &dsvReadOnlyDesc, &ms_pDepthStencilViewReadOnly);
	if (FAILED(hr))
	{
		TraceError("Failed to create read-only depth stencil view: 0x%08X", hr);
		// Non-fatal — SSR will fall back to synth sky if this is missing.
		ms_pDepthStencilViewReadOnly = nullptr;
	}
#endif

	return true;
}

void CGraphicDevice::__ReleaseBackBufferResources()
{
	if (ms_pContext)
		ms_pContext->OMSetRenderTargets(0, nullptr, nullptr);


#ifdef ENABLE_SSAO
	ms_bSSAOEnabled = false;
	__ReleaseSSAOResources();
#endif

#ifdef ENABLE_GLASS_TOOLTIP
	CGraphicBase::ReleaseUIGlassCopy();
#endif

#ifdef ENABLE_BLOOM
	__ReleaseBloomResources();
#endif

#ifdef ENABLE_MSAA
	__ReleaseMSAAResources();
#endif

	if (ms_pRenderTargetView)
	{
		ms_pRenderTargetView->Release();
		ms_pRenderTargetView = nullptr;
	}

	if (ms_pDepthStencilView)
	{
		ms_pDepthStencilView->Release();
		ms_pDepthStencilView = nullptr;
	}

#ifdef ENABLE_SSAO
	if (ms_pDepthStencilSRV)
	{
		ms_pDepthStencilSRV->Release();
		ms_pDepthStencilSRV = nullptr;
	}
	if (ms_pDepthStencilViewReadOnly)
	{
		ms_pDepthStencilViewReadOnly->Release();
		ms_pDepthStencilViewReadOnly = nullptr;
	}
#endif

	if (ms_pDepthStencilBuffer)
	{
		ms_pDepthStencilBuffer->Release();
		ms_pDepthStencilBuffer = nullptr;
	}
}

#ifdef ENABLE_MSAA
void CGraphicDevice::__ReleaseMSAAResources()
{
	if (ms_pMSAARenderTargetView)
	{
		ms_pMSAARenderTargetView->Release();
		ms_pMSAARenderTargetView = nullptr;
	}

	if (ms_pMSAARenderTarget)
	{
		ms_pMSAARenderTarget->Release();
		ms_pMSAARenderTarget = nullptr;
	}

	if (ms_pMSAADepthStencilView)
	{
		ms_pMSAADepthStencilView->Release();
		ms_pMSAADepthStencilView = nullptr;
	}

#ifdef ENABLE_SSAO
	if (ms_pMSAADepthStencilSRV)
	{
		ms_pMSAADepthStencilSRV->Release();
		ms_pMSAADepthStencilSRV = nullptr;
	}
	if (ms_pMSAADepthStencilViewReadOnly)
	{
		ms_pMSAADepthStencilViewReadOnly->Release();
		ms_pMSAADepthStencilViewReadOnly = nullptr;
	}
#endif

	if (ms_pMSAADepthStencilBuffer)
	{
		ms_pMSAADepthStencilBuffer->Release();
		ms_pMSAADepthStencilBuffer = nullptr;
	}
}

bool CGraphicDevice::__CreateMSAARenderTarget(int width, int height)
{
	if (!ms_pDevice)
		return false;

	// Always drop previous MSAA first. Early-return at 1x used to KEEP Ultra MSAA
	// after switching to Low — and Low-boot never got MSAA when switching to Ultra.
	__ReleaseMSAAResources();
	ms_uMSAASampleCount = 1;

	// Config: 0=off, 1=2x, 2=4x, 3=8x (was hardcoded MSAA_DEFAULT=4 → VRAM/FPS blowup)
	static const UINT kMSAATable[] = { 1, 2, 4, 8 };
	const BYTE cfgLevel = ms_iMSAALevel > 3 ? 3 : ms_iMSAALevel;
	UINT sampleCount = kMSAATable[cfgLevel];
	UINT qualityLevels = 0;
	const DXGI_FORMAT colorFormat = (ms_dxgiBackBufferFormat != DXGI_FORMAT_UNKNOWN)
		? ms_dxgiBackBufferFormat : DXGI_FORMAT_B8G8R8A8_UNORM;

	while (sampleCount > 1)
	{
		HRESULT hr = ms_pDevice->CheckMultisampleQualityLevels(
			colorFormat, sampleCount, &qualityLevels);

		if (SUCCEEDED(hr) && qualityLevels > 0)
			break;

		sampleCount /= 2;  // Fall back: 8 -> 4 -> 2 -> 1
	}

	ms_uMSAASampleCount = sampleCount;

	if (sampleCount <= 1)
	{
		Tracef("MSAA: Off (1x) — drawing to swapchain\n");
		return true;
	}

	Tracef("MSAA: Using %ux multisampling (quality levels: %u format=%u)\n", sampleCount, qualityLevels, (unsigned)colorFormat);
	D3D11Log("MSAA %ux format=%u", sampleCount, (unsigned)colorFormat);

	// Create MSAA color texture
	D3D11_TEXTURE2D_DESC colorDesc;
	ZeroMemory(&colorDesc, sizeof(colorDesc));
	colorDesc.Width = width;
	colorDesc.Height = height;
	colorDesc.MipLevels = 1;
	colorDesc.ArraySize = 1;
	colorDesc.Format = colorFormat;
	colorDesc.SampleDesc.Count = sampleCount;
	colorDesc.SampleDesc.Quality = 0;
	colorDesc.Usage = D3D11_USAGE_DEFAULT;
	colorDesc.BindFlags = D3D11_BIND_RENDER_TARGET;

	HRESULT hr = ms_pDevice->CreateTexture2D(&colorDesc, nullptr, &ms_pMSAARenderTarget);
	if (FAILED(hr))
	{
		TraceError("MSAA: Failed to create color texture: 0x%08X", hr);
		ms_uMSAASampleCount = 1;
		return false;
	}

	// Create MSAA RTV
	D3D11_RENDER_TARGET_VIEW_DESC rtvDesc;
	ZeroMemory(&rtvDesc, sizeof(rtvDesc));
	rtvDesc.Format = colorFormat;
	rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2DMS;

	hr = ms_pDevice->CreateRenderTargetView(ms_pMSAARenderTarget, &rtvDesc, &ms_pMSAARenderTargetView);
	if (ms_pContext && ms_pMSAARenderTargetView) { const float c[4] = {0.0f,0.0f,0.0f,0.0f}; ms_pContext->ClearRenderTargetView(ms_pMSAARenderTargetView, c); }
	if (FAILED(hr))
	{
		TraceError("MSAA: Failed to create RTV: 0x%08X", hr);
		__ReleaseMSAAResources();
		ms_uMSAASampleCount = 1;
		return false;
	}

	// Create MSAA depth stencil texture
	D3D11_TEXTURE2D_DESC depthDesc;
	ZeroMemory(&depthDesc, sizeof(depthDesc));
	depthDesc.Width = width;
	depthDesc.Height = height;
	depthDesc.MipLevels = 1;
	depthDesc.ArraySize = 1;
#ifdef ENABLE_SSAO
	depthDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;
	depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
#else
	depthDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
#endif
	depthDesc.SampleDesc.Count = sampleCount;
	depthDesc.SampleDesc.Quality = 0;
	depthDesc.Usage = D3D11_USAGE_DEFAULT;

	hr = ms_pDevice->CreateTexture2D(&depthDesc, nullptr, &ms_pMSAADepthStencilBuffer);
	if (FAILED(hr))
	{
		TraceError("MSAA: Failed to create depth texture: 0x%08X", hr);
		__ReleaseMSAAResources();
		ms_uMSAASampleCount = 1;
		return false;
	}

	// Create MSAA DSV
	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc;
	ZeroMemory(&dsvDesc, sizeof(dsvDesc));
	dsvDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DMS;

	hr = ms_pDevice->CreateDepthStencilView(ms_pMSAADepthStencilBuffer, &dsvDesc, &ms_pMSAADepthStencilView);
	if (FAILED(hr))
	{
		TraceError("MSAA: Failed to create DSV: 0x%08X", hr);
		__ReleaseMSAAResources();
		ms_uMSAASampleCount = 1;
		return false;
	}

#ifdef ENABLE_SSAO
	// Create MSAA depth SRV for depth resolve shader
	{
		D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc;
		ZeroMemory(&srvDesc, sizeof(srvDesc));
		srvDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
		srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DMS;

		hr = ms_pDevice->CreateShaderResourceView(ms_pMSAADepthStencilBuffer, &srvDesc, &ms_pMSAADepthStencilSRV);
		if (FAILED(hr))
		{
			TraceError("MSAA: Failed to create depth SRV: 0x%08X", hr);
			// Non-fatal for SSAO, just disable it
		}
	}
	// v134c: read-only MSAA DSV (depth test while the same depth is sampled).
	{
		D3D11_DEPTH_STENCIL_VIEW_DESC roDesc;
		ZeroMemory(&roDesc, sizeof(roDesc));
		roDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
		roDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DMS;
		roDesc.Flags = D3D11_DSV_READ_ONLY_DEPTH | D3D11_DSV_READ_ONLY_STENCIL;
		if (FAILED(ms_pDevice->CreateDepthStencilView(ms_pMSAADepthStencilBuffer, &roDesc, &ms_pMSAADepthStencilViewReadOnly)))
			ms_pMSAADepthStencilViewReadOnly = nullptr; // water falls back to the depth resolve
	}
#endif

	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetPipelineState(PSTATE_MULTISAMPLEENABLE, (ms_uMSAASampleCount > 1) ? TRUE : FALSE);

	return true;
}

bool CGraphicDevice::RecreateMSAAResources()
{
#ifdef ENABLE_MSAA
	if (!ms_pDevice || !ms_pContext)
		return false;

	const int w = (ms_iWidth > 0) ? ms_iWidth : 1024;
	const int h = (ms_iHeight > 0) ? ms_iHeight : 768;
	const bool ok = __CreateMSAARenderTarget(w, h);

	ID3D11RenderTargetView* pRTV = GetRenderTargetView();
	ID3D11DepthStencilView* pDSV = GetDepthStencilView();
	if (pRTV)
		ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);

	Tracef("MSAA recreate: level=%u sampleCount=%u ok=%d\n",
		(unsigned)ms_iMSAALevel, (unsigned)ms_uMSAASampleCount, ok ? 1 : 0);
	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.SetPipelineState(PSTATE_MULTISAMPLEENABLE, (ms_uMSAASampleCount > 1) ? TRUE : FALSE);
	return ok;
#else
	return true;
#endif
}
#endif

#ifdef ENABLE_BLOOM
bool CGraphicDevice::__CreateBloomResources(int width, int height)
{
	if (!ms_pDevice)
		return false;

	__ReleaseBloomResources();

	HRESULT hr;

	D3D11_TEXTURE2D_DESC texDesc = {};
	texDesc.Width = width;
	texDesc.Height = height;
	texDesc.MipLevels = 1;
	texDesc.ArraySize = 1;
	texDesc.Format = (ms_dxgiBackBufferFormat != DXGI_FORMAT_UNKNOWN)
		? ms_dxgiBackBufferFormat : DXGI_FORMAT_B8G8R8A8_UNORM;
	texDesc.SampleDesc.Count = 1;
	texDesc.SampleDesc.Quality = 0;
	texDesc.Usage = D3D11_USAGE_DEFAULT;
	texDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

	hr = ms_pDevice->CreateTexture2D(&texDesc, nullptr, &ms_pSceneTexture);
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create scene texture: 0x%08X", hr);
		return false;
	}

	hr = ms_pDevice->CreateRenderTargetView(ms_pSceneTexture, nullptr, &ms_pSceneTextureRTV);
	if (ms_pContext && ms_pSceneTextureRTV) { const float c[4] = {0.0f,0.0f,0.0f,0.0f}; ms_pContext->ClearRenderTargetView(ms_pSceneTextureRTV, c); }
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create scene texture RTV: 0x%08X", hr);
		__ReleaseBloomResources();
		return false;
	}

	hr = ms_pDevice->CreateShaderResourceView(ms_pSceneTexture, nullptr, &ms_pSceneTextureSRV);
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create scene texture SRV: 0x%08X", hr);
		__ReleaseBloomResources();
		return false;
	}

	// Shader AA (SMAA-style) full-res targets: composite capture + edge mask.
	// texDesc is still full-res here. Non-fatal on failure — AA just stays off.
	if (SUCCEEDED(ms_pDevice->CreateTexture2D(&texDesc, nullptr, &ms_pAAColor)))
	{
		ms_pDevice->CreateRenderTargetView(ms_pAAColor, nullptr, &ms_pAAColorRTV);
		ms_pDevice->CreateShaderResourceView(ms_pAAColor, nullptr, &ms_pAAColorSRV);
	}
	if (SUCCEEDED(ms_pDevice->CreateTexture2D(&texDesc, nullptr, &ms_pAAEdges)))
	{
		ms_pDevice->CreateRenderTargetView(ms_pAAEdges, nullptr, &ms_pAAEdgesRTV);
		ms_pDevice->CreateShaderResourceView(ms_pAAEdges, nullptr, &ms_pAAEdgesSRV);
		if (ms_pContext && ms_pAAEdgesRTV) { const float c[4] = {0.0f,0.0f,0.0f,0.0f}; ms_pContext->ClearRenderTargetView(ms_pAAEdgesRTV, c); }
	}

	// Depth of Field: 1 full-res result target (texDesc still full-res here).
	if (SUCCEEDED(ms_pDevice->CreateTexture2D(&texDesc, nullptr, &ms_pDoFResult)))
	{
		ms_pDevice->CreateRenderTargetView(ms_pDoFResult, nullptr, &ms_pDoFResultRTV);
		ms_pDevice->CreateShaderResourceView(ms_pDoFResult, nullptr, &ms_pDoFResultSRV);
	}

	// Depth of Field: 4 half-res scratch targets (gen / dilate / far / near).
	{
		D3D11_TEXTURE2D_DESC dofDesc = texDesc;
		dofDesc.Width  = max(1u, (UINT)width / 2);
		dofDesc.Height = max(1u, (UINT)height / 2);
		struct DoFRT { ID3D11Texture2D** tex; ID3D11RenderTargetView** rtv; ID3D11ShaderResourceView** srv; };
		DoFRT dofRTs[4] = {
			{ &ms_pDoFGen,    &ms_pDoFGenRTV,    &ms_pDoFGenSRV },
			{ &ms_pDoFDilate, &ms_pDoFDilateRTV, &ms_pDoFDilateSRV },
			{ &ms_pDoFFar,    &ms_pDoFFarRTV,    &ms_pDoFFarSRV },
			{ &ms_pDoFNear,   &ms_pDoFNearRTV,   &ms_pDoFNearSRV },
		};
		for (int di = 0; di < 4; ++di)
		{
			if (SUCCEEDED(ms_pDevice->CreateTexture2D(&dofDesc, nullptr, dofRTs[di].tex)))
			{
				ms_pDevice->CreateRenderTargetView(*dofRTs[di].tex, nullptr, dofRTs[di].rtv);
				ms_pDevice->CreateShaderResourceView(*dofRTs[di].tex, nullptr, dofRTs[di].srv);
			}
		}
	}

	// Bloom RT A (1/4 resolution)
	UINT bloomW = max(1u, (UINT)width / 4);
	UINT bloomH = max(1u, (UINT)height / 4);

	texDesc.Width = bloomW;
	texDesc.Height = bloomH;

	hr = ms_pDevice->CreateTexture2D(&texDesc, nullptr, &ms_pBloomRTA);
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create bloom RTA texture: 0x%08X", hr);
		__ReleaseBloomResources();
		return false;
	}

	hr = ms_pDevice->CreateRenderTargetView(ms_pBloomRTA, nullptr, &ms_pBloomRTA_RTV);
	if (ms_pContext && ms_pBloomRTA_RTV) { const float c[4] = {0.0f,0.0f,0.0f,0.0f}; ms_pContext->ClearRenderTargetView(ms_pBloomRTA_RTV, c); }
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create bloom RTA RTV: 0x%08X", hr);
		__ReleaseBloomResources();
		return false;
	}

	hr = ms_pDevice->CreateShaderResourceView(ms_pBloomRTA, nullptr, &ms_pBloomRTA_SRV);
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create bloom RTA SRV: 0x%08X", hr);
		__ReleaseBloomResources();
		return false;
	}

	// Bloom RT B (1/4 resolution)
	hr = ms_pDevice->CreateTexture2D(&texDesc, nullptr, &ms_pBloomRTB);
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create bloom RTB texture: 0x%08X", hr);
		__ReleaseBloomResources();
		return false;
	}

	hr = ms_pDevice->CreateRenderTargetView(ms_pBloomRTB, nullptr, &ms_pBloomRTB_RTV);
	if (ms_pContext && ms_pBloomRTB_RTV) { const float c[4] = {0.0f,0.0f,0.0f,0.0f}; ms_pContext->ClearRenderTargetView(ms_pBloomRTB_RTV, c); }
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create bloom RTB RTV: 0x%08X", hr);
		__ReleaseBloomResources();
		return false;
	}

	hr = ms_pDevice->CreateShaderResourceView(ms_pBloomRTB, nullptr, &ms_pBloomRTB_SRV);
	if (FAILED(hr))
	{
		TraceError("Bloom: Failed to create bloom RTB SRV: 0x%08X", hr);
		__ReleaseBloomResources();
		return false;
	}

	Tracef("Bloom: Resources created (%dx%d scene, %dx%d bloom)\n", width, height, bloomW, bloomH);

#ifdef ENABLE_GODRAYS
	// God rays RT (same 1/4 resolution as bloom RTs)
	texDesc.Width = bloomW;
	texDesc.Height = bloomH;

	hr = ms_pDevice->CreateTexture2D(&texDesc, nullptr, &ms_pGodRaysRT);
	if (FAILED(hr))
	{
		TraceError("GodRays: Failed to create RT texture: 0x%08X", hr);
		// Non-fatal: god rays will just be disabled
	}
	else
	{
		hr = ms_pDevice->CreateRenderTargetView(ms_pGodRaysRT, nullptr, &ms_pGodRaysRTV);
		if (ms_pContext && ms_pGodRaysRTV) { const float c[4] = {0.0f,0.0f,0.0f,0.0f}; ms_pContext->ClearRenderTargetView(ms_pGodRaysRTV, c); }
		if (FAILED(hr))
		{
			TraceError("GodRays: Failed to create RTV: 0x%08X", hr);
			ms_pGodRaysRT->Release(); ms_pGodRaysRT = nullptr;
		}
		else
		{
			hr = ms_pDevice->CreateShaderResourceView(ms_pGodRaysRT, nullptr, &ms_pGodRaysSRV);
			if (FAILED(hr))
			{
				TraceError("GodRays: Failed to create SRV: 0x%08X", hr);
				ms_pGodRaysRTV->Release(); ms_pGodRaysRTV = nullptr;
				ms_pGodRaysRT->Release(); ms_pGodRaysRT = nullptr;
			}
		}
	}
#endif

	return true;
}

void CGraphicDevice::__ReleaseBloomResources()
{
#ifdef ENABLE_GODRAYS
	if (ms_pGodRaysSRV) { ms_pGodRaysSRV->Release(); ms_pGodRaysSRV = nullptr; }
	if (ms_pGodRaysRTV) { ms_pGodRaysRTV->Release(); ms_pGodRaysRTV = nullptr; }
	if (ms_pGodRaysRT) { ms_pGodRaysRT->Release(); ms_pGodRaysRT = nullptr; }
#endif
	if (ms_pSceneTextureSRV) { ms_pSceneTextureSRV->Release(); ms_pSceneTextureSRV = nullptr; }
	if (ms_pSceneTextureRTV) { ms_pSceneTextureRTV->Release(); ms_pSceneTextureRTV = nullptr; }
	if (ms_pSceneTexture) { ms_pSceneTexture->Release(); ms_pSceneTexture = nullptr; }
	if (ms_pAAColorSRV) { ms_pAAColorSRV->Release(); ms_pAAColorSRV = nullptr; }
	if (ms_pAAColorRTV) { ms_pAAColorRTV->Release(); ms_pAAColorRTV = nullptr; }
	if (ms_pAAColor) { ms_pAAColor->Release(); ms_pAAColor = nullptr; }
	if (ms_pAAEdgesSRV) { ms_pAAEdgesSRV->Release(); ms_pAAEdgesSRV = nullptr; }
	if (ms_pAAEdgesRTV) { ms_pAAEdgesRTV->Release(); ms_pAAEdgesRTV = nullptr; }
	if (ms_pAAEdges) { ms_pAAEdges->Release(); ms_pAAEdges = nullptr; }
	if (ms_pDoFResultSRV) { ms_pDoFResultSRV->Release(); ms_pDoFResultSRV = nullptr; }
	if (ms_pDoFResultRTV) { ms_pDoFResultRTV->Release(); ms_pDoFResultRTV = nullptr; }
	if (ms_pDoFResult) { ms_pDoFResult->Release(); ms_pDoFResult = nullptr; }
	if (ms_pDoFGenSRV) { ms_pDoFGenSRV->Release(); ms_pDoFGenSRV = nullptr; }
	if (ms_pDoFGenRTV) { ms_pDoFGenRTV->Release(); ms_pDoFGenRTV = nullptr; }
	if (ms_pDoFGen) { ms_pDoFGen->Release(); ms_pDoFGen = nullptr; }
	if (ms_pDoFDilateSRV) { ms_pDoFDilateSRV->Release(); ms_pDoFDilateSRV = nullptr; }
	if (ms_pDoFDilateRTV) { ms_pDoFDilateRTV->Release(); ms_pDoFDilateRTV = nullptr; }
	if (ms_pDoFDilate) { ms_pDoFDilate->Release(); ms_pDoFDilate = nullptr; }
	if (ms_pDoFFarSRV) { ms_pDoFFarSRV->Release(); ms_pDoFFarSRV = nullptr; }
	if (ms_pDoFFarRTV) { ms_pDoFFarRTV->Release(); ms_pDoFFarRTV = nullptr; }
	if (ms_pDoFFar) { ms_pDoFFar->Release(); ms_pDoFFar = nullptr; }
	if (ms_pDoFNearSRV) { ms_pDoFNearSRV->Release(); ms_pDoFNearSRV = nullptr; }
	if (ms_pDoFNearRTV) { ms_pDoFNearRTV->Release(); ms_pDoFNearRTV = nullptr; }
	if (ms_pDoFNear) { ms_pDoFNear->Release(); ms_pDoFNear = nullptr; }
	if (ms_pBloomRTA_SRV) { ms_pBloomRTA_SRV->Release(); ms_pBloomRTA_SRV = nullptr; }
	if (ms_pBloomRTA_RTV) { ms_pBloomRTA_RTV->Release(); ms_pBloomRTA_RTV = nullptr; }
	if (ms_pBloomRTA) { ms_pBloomRTA->Release(); ms_pBloomRTA = nullptr; }
	if (ms_pBloomRTB_SRV) { ms_pBloomRTB_SRV->Release(); ms_pBloomRTB_SRV = nullptr; }
	if (ms_pBloomRTB_RTV) { ms_pBloomRTB_RTV->Release(); ms_pBloomRTB_RTV = nullptr; }
	if (ms_pBloomRTB) { ms_pBloomRTB->Release(); ms_pBloomRTB = nullptr; }
}
#endif

#ifdef ENABLE_SSAO
bool CGraphicDevice::__CreateSSAOResources(int width, int height)
{
	if (!ms_pDevice)
		return false;

	__ReleaseSSAOResources();

	HRESULT hr;
	UINT halfW = max(1u, (UINT)width / 2);
	UINT halfH = max(1u, (UINT)height / 2);

	{
		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = width;
		desc.Height = height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R32_FLOAT;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		hr = ms_pDevice->CreateTexture2D(&desc, nullptr, &ms_pResolvedDepthTex);
		if (FAILED(hr))
		{
			TraceError("SSAO: Failed to create resolved depth texture: 0x%08X", hr);
			return false;
		}

		hr = ms_pDevice->CreateRenderTargetView(ms_pResolvedDepthTex, nullptr, &ms_pResolvedDepthRTV);
		if (ms_pContext && ms_pResolvedDepthRTV) { const float c[4] = {0.0f,0.0f,0.0f,0.0f}; ms_pContext->ClearRenderTargetView(ms_pResolvedDepthRTV, c); }
		if (FAILED(hr)) { __ReleaseSSAOResources(); return false; }

		hr = ms_pDevice->CreateShaderResourceView(ms_pResolvedDepthTex, nullptr, &ms_pResolvedDepthSRV);
		if (FAILED(hr)) { __ReleaseSSAOResources(); return false; }
	}

	// Full-res visibility. A half-res RT with a full-screen viewport stretched the
	// occlusion across the frame, so the darkening slid with the camera.
	{
		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = width;
		desc.Height = height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		hr = ms_pDevice->CreateTexture2D(&desc, nullptr, &ms_pSSAO_RT);
		if (FAILED(hr)) { __ReleaseSSAOResources(); return false; }

		hr = ms_pDevice->CreateRenderTargetView(ms_pSSAO_RT, nullptr, &ms_pSSAO_RTV);
		// R8 AO: 1 = no occlusion. Clearing to 0 paints the whole frame black until
		// the first successful ASSAO pass (or on any skipped gen frame).
		if (ms_pContext && ms_pSSAO_RTV) { const float c[4] = {1.0f,1.0f,1.0f,1.0f}; ms_pContext->ClearRenderTargetView(ms_pSSAO_RTV, c); }
		if (FAILED(hr)) { __ReleaseSSAOResources(); return false; }

		hr = ms_pDevice->CreateShaderResourceView(ms_pSSAO_RT, nullptr, &ms_pSSAO_SRV);
		if (FAILED(hr)) { __ReleaseSSAOResources(); return false; }
	}

	// SSAO Blur RT (half resolution, R8_UNORM)
	{
		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = halfW;
		desc.Height = halfH;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

		hr = ms_pDevice->CreateTexture2D(&desc, nullptr, &ms_pSSAOBlur_RT);
		if (FAILED(hr)) { __ReleaseSSAOResources(); return false; }

		hr = ms_pDevice->CreateRenderTargetView(ms_pSSAOBlur_RT, nullptr, &ms_pSSAOBlur_RTV);
		if (ms_pContext && ms_pSSAOBlur_RTV) { const float c[4] = {1.0f,1.0f,1.0f,1.0f}; ms_pContext->ClearRenderTargetView(ms_pSSAOBlur_RTV, c); }
		if (FAILED(hr)) { __ReleaseSSAOResources(); return false; }

		hr = ms_pDevice->CreateShaderResourceView(ms_pSSAOBlur_RT, nullptr, &ms_pSSAOBlur_SRV);
		if (FAILED(hr)) { __ReleaseSSAOResources(); return false; }
	}

	Tracef("SSAO: Resources created (%dx%d full-res AO, %dx%d blur scratch, %dx%d resolved depth)\n",
		width, height, halfW, halfH, width, height);
	return true;
}

void CGraphicDevice::__ReleaseSSAOResources()
{
	if (ms_pSSAOBlur_SRV) { ms_pSSAOBlur_SRV->Release(); ms_pSSAOBlur_SRV = nullptr; }
	if (ms_pSSAOBlur_RTV) { ms_pSSAOBlur_RTV->Release(); ms_pSSAOBlur_RTV = nullptr; }
	if (ms_pSSAOBlur_RT) { ms_pSSAOBlur_RT->Release(); ms_pSSAOBlur_RT = nullptr; }
	if (ms_pSSAO_SRV) { ms_pSSAO_SRV->Release(); ms_pSSAO_SRV = nullptr; }
	if (ms_pSSAO_RTV) { ms_pSSAO_RTV->Release(); ms_pSSAO_RTV = nullptr; }
	if (ms_pSSAO_RT) { ms_pSSAO_RT->Release(); ms_pSSAO_RT = nullptr; }
	if (ms_pResolvedDepthSRV) { ms_pResolvedDepthSRV->Release(); ms_pResolvedDepthSRV = nullptr; }
	if (ms_pResolvedDepthRTV) { ms_pResolvedDepthRTV->Release(); ms_pResolvedDepthRTV = nullptr; }
	if (ms_pResolvedDepthTex) { ms_pResolvedDepthTex->Release(); ms_pResolvedDepthTex = nullptr; }
}
#endif

void CGraphicDevice::UpdatePostFXResources(bool bNeedBloomFamily, bool bNeedSSAO)
{
	if (!ms_pDevice || ms_iWidth <= 0 || ms_iHeight <= 0)
		return;

#ifdef ENABLE_BLOOM
	if (bNeedBloomFamily)
	{
		if (!ms_pSceneTexture)
		{
			if (!__CreateBloomResources(ms_iWidth, ms_iHeight))
				Tracef("UpdatePostFXResources: bloom family create failed\n");
		}
	}
	else if (ms_pSceneTexture)
	{
		__ReleaseBloomResources();
	}
#else
	(void)bNeedBloomFamily;
#endif

#ifdef ENABLE_SSAO
	if (bNeedSSAO)
	{
		bool bSizeOk = false;
		if (ms_pSSAO_RT)
		{
			D3D11_TEXTURE2D_DESC d = {};
			ms_pSSAO_RT->GetDesc(&d);
			bSizeOk = (d.Width == (UINT)ms_iWidth && d.Height == (UINT)ms_iHeight);
		}
		if (!bSizeOk)
		{
			if (!__CreateSSAOResources(ms_iWidth, ms_iHeight))
				Tracef("UpdatePostFXResources: SSAO create failed\n");
		}
	}
	else if (ms_pSSAO_RT)
	{
		__ReleaseSSAOResources();
	}
#else
	(void)bNeedSSAO;
#endif
}

bool CGraphicDevice::__IsInDriverBlackList(D3D_CAdapterInfo& rkD3DAdapterInfo)
{
	// Keep the blacklist check for compatibility
	DXGI_ADAPTER_DESC adapterDesc;

	IDXGIDevice* pDXGIDevice = nullptr;
	IDXGIAdapter* pDXGIAdapter = nullptr;

	if (SUCCEEDED(ms_pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&pDXGIDevice)))
	{
		if (SUCCEEDED(pDXGIDevice->GetAdapter(&pDXGIAdapter)))
		{
			pDXGIAdapter->GetDesc(&adapterDesc);
			pDXGIAdapter->Release();
		}
		pDXGIDevice->Release();
	}

	// Check against blacklist file
	FILE* fp = fopen("grpblk.txt", "r");
	if (fp)
	{
		char szLine[256];
		while (fgets(szLine, sizeof(szLine) - 1, fp))
		{
			// Simple vendor ID check
			DWORD dwVendorId = 0;
			if (sscanf(szLine, "%x", &dwVendorId) == 1)
			{
				if (adapterDesc.VendorId == dwVendorId)
				{
					fclose(fp);
					return true;
				}
			}
		}
		fclose(fp);
	}

	return false;
}

static bool IsIntegratedDXGIAdapter(const DXGI_ADAPTER_DESC1& desc)
{
	if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
		return true;
	if (desc.VendorId == 0x1414)
		return true;

	char sz[128];
	WideCharToMultiByte(CP_ACP, 0, desc.Description, -1, sz, sizeof(sz), NULL, NULL);
	sz[sizeof(sz) - 1] = 0;

	if (strstr(sz, "Microsoft Basic"))
		return true;
	if (desc.VendorId == 0x8086)
	{
		if (strstr(sz, "Arc"))
			return false;
		return true;
	}
	if (strstr(sz, "Radeon(TM) Graphics") || strstr(sz, "Radeon Graphics"))
		return true;
	return false;
}

static HRESULT CreateHwndSwapChain(IDXGIFactory2* pFactory2, IDXGIFactory* pFactory, ID3D11Device* pDevice, HWND hWnd, UINT width, UINT height, UINT flipBuffers, bool bAllowTearing, IDXGISwapChain** ppSwapChain, char* szEffectOut, UINT effectOutLen)
{
	*ppSwapChain = nullptr;
	if (szEffectOut && effectOutLen)
		szEffectOut[0] = 0;

	const DXGI_FORMAT formats[2] = { DXGI_FORMAT_B8G8R8A8_UNORM, DXGI_FORMAT_R8G8B8A8_UNORM };
	const UINT uFlipBuf = (flipBuffers < 2) ? 2 : flipBuffers;

	// Prefer modern FLIP model first (lower Present latency). DISCARD is fallback only.
	const DXGI_SWAP_EFFECT effects[3] = { DXGI_SWAP_EFFECT_FLIP_DISCARD, DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL, DXGI_SWAP_EFFECT_SEQUENTIAL };
	const char* effectNames[3] = { "FLIP_DISCARD", "FLIP_SEQUENTIAL", "SEQUENTIAL" };
	const UINT effectBuffers[3] = { uFlipBuf, uFlipBuf, 2 };

	if (pFactory2)
	{
		for (int iFormat = 0; iFormat < 2; ++iFormat)
		{
			for (int iEffect = 0; iEffect < 3; ++iEffect)
			{
				DXGI_SWAP_CHAIN_DESC1 sd1 = {};
				sd1.Width = width;
				sd1.Height = height;
				sd1.Format = formats[iFormat];
				sd1.SampleDesc.Count = 1;
				sd1.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
				sd1.BufferCount = effectBuffers[iEffect];
				sd1.Scaling = DXGI_SCALING_STRETCH;
				sd1.SwapEffect = effects[iEffect];
				sd1.AlphaMode = DXGI_ALPHA_MODE_UNSPECIFIED;
				sd1.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
				// Without ALLOW_TEARING, Present(0) still waits on DWM/GPU queue —
				// login (empty) looks unlimited; game Present stalls ~5-7ms.
				if (bAllowTearing && iEffect < 2)
					sd1.Flags |= DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;

				IDXGISwapChain1* pSwap1 = nullptr;
				HRESULT hr = pFactory2->CreateSwapChainForHwnd(pDevice, hWnd, &sd1, nullptr, nullptr, &pSwap1);
				if (FAILED(hr) && (sd1.Flags & DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING))
				{
					sd1.Flags &= ~DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING;
					hr = pFactory2->CreateSwapChainForHwnd(pDevice, hWnd, &sd1, nullptr, nullptr, &pSwap1);
				}
				if (SUCCEEDED(hr) && pSwap1)
				{
					*ppSwapChain = pSwap1;
					if (szEffectOut && effectOutLen)
						_snprintf(szEffectOut, effectOutLen, "%s fmt=%u tear=%d", effectNames[iEffect],
							(unsigned)formats[iFormat],
							(sd1.Flags & DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING) ? 1 : 0);
					return S_OK;
				}
				if (pSwap1)
					pSwap1->Release();
			}
		}
	}

	if (pFactory)
	{
		for (int iFormat = 0; iFormat < 2; ++iFormat)
		{
			DXGI_SWAP_CHAIN_DESC sd = {};
			sd.BufferCount = 1;
			sd.BufferDesc.Width = width;
			sd.BufferDesc.Height = height;
			sd.BufferDesc.Format = formats[iFormat];
			sd.BufferDesc.RefreshRate.Numerator = 0;
			sd.BufferDesc.RefreshRate.Denominator = 1;
			sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
			sd.OutputWindow = hWnd;
			sd.SampleDesc.Count = 1;
			sd.Windowed = TRUE;
			sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
			sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

			HRESULT hr = pFactory->CreateSwapChain(pDevice, &sd, ppSwapChain);
			if (SUCCEEDED(hr) && *ppSwapChain)
			{
				if (szEffectOut && effectOutLen)
					_snprintf(szEffectOut, effectOutLen, "DISCARD fmt=%u", (unsigned)formats[iFormat]);
				return S_OK;
			}
			*ppSwapChain = nullptr;
		}
	}

	return E_FAIL;
}

int CGraphicDevice::Create(HWND hWnd, int iHres, int iVres, bool Windowed, int /*iBit*/, int iRefreshRate)
{
	(void)iRefreshRate;
	int iRet = CREATE_OK;
	const DWORD tCreateBegin = GetTickCount();

	D3D11Log("CGraphicDevice::Create begin hwnd=%p size=%dx%d windowed=%d", hWnd, iHres, iVres, Windowed ? 1 : 0);

	Destroy();

	ms_iWidth = iHres;
	ms_iHeight = iVres;
	ms_hWnd = hWnd;
	ms_hDC = GetDC(hWnd);
	m_bWindowed = Windowed;

	if (!hWnd)
	{
		TraceError("CGraphicDevice::Create - invalid HWND");
		return CREATE_DEVICE;
	}

	{
		RECT clientRect;
		GetClientRect(hWnd, &clientRect);
		HBRUSH hBlackBrush = (HBRUSH)GetStockObject(BLACK_BRUSH);
		FillRect(ms_hDC, &clientRect, hBlackBrush);
		if (iHres <= 0)
			iHres = clientRect.right - clientRect.left;
		if (iVres <= 0)
			iVres = clientRect.bottom - clientRect.top;
	}

	if (iHres <= 0)
		iHres = 1024;
	if (iVres <= 0)
		iVres = 768;
	ms_iWidth = iHres;
	ms_iHeight = iVres;

	D3D_FEATURE_LEVEL featureLevels[] = {
		D3D_FEATURE_LEVEL_11_0
	};
	UINT numFeatureLevels = ARRAYSIZE(featureLevels);
	UINT createDeviceFlags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
	const UINT uFlipBufferCount = (m_uBackBufferCount < 2) ? 2 : (UINT)m_uBackBufferCount;

	bool bForceWARP = false;
	FILE* fpConfig = fopen("d3d11_warp.txt", "r");
	if (fpConfig)
	{
		bForceWARP = true;
		fclose(fpConfig);
	}

	IDXGIFactory1* pFactory1 = nullptr;
	HRESULT hr = CreateDXGIFactory1(__uuidof(IDXGIFactory1), (void**)&pFactory1);
	if (FAILED(hr) || !pFactory1)
	{
		D3D11Log("CGraphicDevice::Create - CreateDXGIFactory1 failed: 0x%08X", hr);
		return CREATE_DEVICE;
	}

	D3D11Log("CGraphicDevice::Create - DXGI factory OK");

	IDXGIFactory2* pFactory2 = nullptr;
	pFactory1->QueryInterface(__uuidof(IDXGIFactory2), (void**)&pFactory2);
	ms_pDXGIFactory = pFactory1;

	m_bTearingSupported = false;
	{
		IDXGIFactory5* pFactory5 = nullptr;
		if (SUCCEEDED(pFactory1->QueryInterface(__uuidof(IDXGIFactory5), (void**)&pFactory5)) && pFactory5)
		{
			BOOL bAllow = FALSE;
			if (SUCCEEDED(pFactory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &bAllow, sizeof(bAllow))))
				m_bTearingSupported = (bAllow != FALSE);
			pFactory5->Release();
		}
		D3D11Log("CGraphicDevice::Create - ALLOW_TEARING supported=%d", m_bTearingSupported ? 1 : 0);
	}

	auto ReleaseDeviceContext = [&]()
	{
		if (ms_pContext)
		{
			ms_pContext->ClearState();
			ms_pContext->Flush();
			ms_pContext->Release();
			ms_pContext = nullptr;
		}
		if (ms_pDevice)
		{
			ms_pDevice->Release();
			ms_pDevice = nullptr;
		}
	};

	auto TryAdapter = [&](IDXGIAdapter* pAdapter, D3D_DRIVER_TYPE driverType, char* szSwapInfo, UINT swapInfoLen) -> bool
	{
		ReleaseDeviceContext();
		hr = D3D11CreateDevice(
			pAdapter, driverType, nullptr, createDeviceFlags,
			featureLevels, numFeatureLevels, D3D11_SDK_VERSION,
			&ms_pDevice, &ms_FeatureLevel, &ms_pContext);
		if (FAILED(hr) || !ms_pDevice || ms_FeatureLevel < D3D_FEATURE_LEVEL_11_0)
		{
			if (FAILED(hr))
				D3D11Log("CGraphicDevice::Create - D3D11CreateDevice failed: 0x%08X", hr);
			ReleaseDeviceContext();
			return false;
		}

		hr = CreateHwndSwapChain(pFactory2, pFactory1, ms_pDevice, hWnd, (UINT)iHres, (UINT)iVres, uFlipBufferCount, m_bTearingSupported, &ms_pSwapChain, szSwapInfo, swapInfoLen);
		if (FAILED(hr) || !ms_pSwapChain)
		{
			D3D11Log("CGraphicDevice::Create - swap chain failed: 0x%08X (hwnd=%p %dx%d)", hr, hWnd, iHres, iVres);
			ReleaseDeviceContext();
			return false;
		}
		// tear=1 in CreateHwndSwapChain effect string when DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING stuck.
		m_bSwapChainAllowTearing = (strstr(szSwapInfo, "tear=1") != nullptr);
		return true;
	};

	bool bCreated = false;
	char szSwapInfo[128] = { 0 };
	if (!bForceWARP)
	{
		struct SAdapterCand
		{
			UINT index;
			IDXGIAdapter1* pAdapter;
			DXGI_ADAPTER_DESC1 desc;
			bool integrated;
		};

		SAdapterCand cands[16];
		UINT nCands = 0;

		for (UINT iAdapter = 0; nCands < 16; ++iAdapter)
		{
			IDXGIAdapter1* pAdapter1 = nullptr;
			if (pFactory1->EnumAdapters1(iAdapter, &pAdapter1) == DXGI_ERROR_NOT_FOUND)
				break;

			DXGI_ADAPTER_DESC1 adapterDesc = {};
			pAdapter1->GetDesc1(&adapterDesc);
			if (adapterDesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
			{
				pAdapter1->Release();
				continue;
			}

			char szAdapter[128];
			WideCharToMultiByte(CP_ACP, 0, adapterDesc.Description, -1, szAdapter, sizeof(szAdapter), NULL, NULL);
			szAdapter[sizeof(szAdapter) - 1] = 0;
			const bool bIntegrated = IsIntegratedDXGIAdapter(adapterDesc);
			D3D11Log("adapter %u vend=0x%04X vram=%uMB integrated=%d %s",
				iAdapter, adapterDesc.VendorId,
				(unsigned)(adapterDesc.DedicatedVideoMemory / (1024 * 1024)),
				bIntegrated ? 1 : 0, szAdapter);

			cands[nCands].index = iAdapter;
			cands[nCands].pAdapter = pAdapter1;
			cands[nCands].desc = adapterDesc;
			cands[nCands].integrated = bIntegrated;
			++nCands;
		}

		for (UINT i = 0; i < nCands; ++i)
		{
			for (UINT j = i + 1; j < nCands; ++j)
			{
				const bool jBetter = (!cands[j].integrated && cands[i].integrated) ||
					(cands[j].integrated == cands[i].integrated &&
					 cands[j].desc.DedicatedVideoMemory > cands[i].desc.DedicatedVideoMemory);
				if (jBetter)
				{
					SAdapterCand tmp = cands[i];
					cands[i] = cands[j];
					cands[j] = tmp;
				}
			}
		}

		bool hasDedicated = false;
		for (UINT i = 0; i < nCands; ++i)
		{
			if (!cands[i].integrated)
				hasDedicated = true;
		}

		IDXGIFactory6* pFactory6 = nullptr;
		if (SUCCEEDED(pFactory1->QueryInterface(__uuidof(IDXGIFactory6), (void**)&pFactory6)) && pFactory6)
		{
			IDXGIAdapter1* pBest = nullptr;
			if (hasDedicated &&
				SUCCEEDED(pFactory6->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, __uuidof(IDXGIAdapter1), (void**)&pBest)) &&
				pBest)
			{
				DXGI_ADAPTER_DESC1 bestDesc = {};
				pBest->GetDesc1(&bestDesc);
				char szAdapter[128];
				WideCharToMultiByte(CP_ACP, 0, bestDesc.Description, -1, szAdapter, sizeof(szAdapter), NULL, NULL);
				szAdapter[sizeof(szAdapter) - 1] = 0;
				const bool bIntegrated = IsIntegratedDXGIAdapter(bestDesc);
				D3D11Log("HIGH_PERFORMANCE vend=0x%04X vram=%uMB integrated=%d %s",
					bestDesc.VendorId,
					(unsigned)(bestDesc.DedicatedVideoMemory / (1024 * 1024)),
					bIntegrated ? 1 : 0, szAdapter);
				if (!bIntegrated)
				{
					szSwapInfo[0] = 0;
					if (TryAdapter(pBest, D3D_DRIVER_TYPE_UNKNOWN, szSwapInfo, sizeof(szSwapInfo)))
					{
						D3D11Log("CGraphicDevice::Create - using HIGH_PERFORMANCE adapter (%s) swap=%s", szAdapter, szSwapInfo);
						bCreated = true;
					}
					else
						D3D11Log("CGraphicDevice::Create - HIGH_PERFORMANCE adapter rejected (%s)", szAdapter);
				}
				pBest->Release();
			}
			pFactory6->Release();
		}

		for (int pass = 0; !bCreated && pass < 2; ++pass)
		{
			for (UINT i = 0; i < nCands; ++i)
			{
				if (pass == 0 && cands[i].integrated && hasDedicated)
					continue;
				if (pass == 1 && !cands[i].integrated)
					continue;

				char szAdapter[128];
				WideCharToMultiByte(CP_ACP, 0, cands[i].desc.Description, -1, szAdapter, sizeof(szAdapter), NULL, NULL);
				szAdapter[sizeof(szAdapter) - 1] = 0;
				szSwapInfo[0] = 0;
				if (TryAdapter(cands[i].pAdapter, D3D_DRIVER_TYPE_UNKNOWN, szSwapInfo, sizeof(szSwapInfo)))
				{
					D3D11Log("CGraphicDevice::Create - using adapter %u (%s) swap=%s", cands[i].index, szAdapter, szSwapInfo);
					bCreated = true;
					break;
				}
				D3D11Log("CGraphicDevice::Create - adapter %u (%s) rejected", cands[i].index, szAdapter);
			}
		}

		for (UINT i = 0; i < nCands; ++i)
		{
			if (cands[i].pAdapter)
				cands[i].pAdapter->Release();
		}
	}

	if (!bCreated)
	{
		TraceError("CGraphicDevice::Create - hardware adapters failed, trying WARP");
		if (TryAdapter(nullptr, D3D_DRIVER_TYPE_WARP, szSwapInfo, sizeof(szSwapInfo)))
			bCreated = true;
	}

	if (pFactory2)
	{
		pFactory2->Release();
		pFactory2 = nullptr;
	}

	if (!bCreated || !ms_pDevice || !ms_pSwapChain)
	{
		TraceError("CGraphicDevice::Create - trying D3D11CreateDeviceAndSwapChain fallback");
		ReleaseDeviceContext();
		if (ms_pSwapChain)
		{
			ms_pSwapChain->Release();
			ms_pSwapChain = nullptr;
		}

		DXGI_SWAP_CHAIN_DESC sd = {};
		sd.BufferCount = 1;
		sd.BufferDesc.Width = iHres;
		sd.BufferDesc.Height = iVres;
		sd.BufferDesc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
		sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
		sd.OutputWindow = hWnd;
		sd.SampleDesc.Count = 1;
		sd.Windowed = TRUE;
		sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
		sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

		hr = D3D11CreateDeviceAndSwapChain(
			nullptr, bForceWARP ? D3D_DRIVER_TYPE_WARP : D3D_DRIVER_TYPE_HARDWARE,
			nullptr, createDeviceFlags, featureLevels, numFeatureLevels, D3D11_SDK_VERSION,
			&sd, &ms_pSwapChain, &ms_pDevice, &ms_FeatureLevel, &ms_pContext);
		if (FAILED(hr) || !ms_pDevice || !ms_pSwapChain)
		{
			TraceError("CGraphicDevice::Create - DeviceAndSwapChain also failed: 0x%08X", hr);
			Destroy();
			return CREATE_DEVICE;
		}
		bCreated = true;
	}

	if (ms_FeatureLevel < D3D_FEATURE_LEVEL_11_0)
	{
		TraceError("CGraphicDevice::Create - Feature level 11.0 required (Shader Model 5.0)");
		Destroy();
		return CREATE_DEVICE;
	}

	s_MaxTextureWidth = (ms_FeatureLevel >= D3D_FEATURE_LEVEL_11_0) ? 16384 : 8192;
	s_MaxTextureHeight = s_MaxTextureWidth;

	{
		IDXGIFactory* pFactoryFromSwap = nullptr;
		if (SUCCEEDED(ms_pSwapChain->GetParent(__uuidof(IDXGIFactory), (void**)&pFactoryFromSwap)) && pFactoryFromSwap)
		{
			if (ms_pDXGIFactory)
				ms_pDXGIFactory->Release();
			ms_pDXGIFactory = pFactoryFromSwap;
		}
	}

	if (ms_pDXGIFactory)
		ms_pDXGIFactory->MakeWindowAssociation(hWnd, DXGI_MWA_NO_ALT_ENTER);

	// Cap DXGI queue — long Present backlog makes mouse + image hitch even when GPU is idle.
	{
		IDXGIDevice1* pDxgiDev1 = nullptr;
		if (SUCCEEDED(ms_pDevice->QueryInterface(__uuidof(IDXGIDevice1), (void**)&pDxgiDev1)) && pDxgiDev1)
		{
			pDxgiDev1->SetMaximumFrameLatency(2);
			pDxgiDev1->Release();
		}
	}

	ZeroMemory(&m_SwapChainDesc, sizeof(m_SwapChainDesc));
	ms_pSwapChain->GetDesc(&m_SwapChainDesc);
	ms_dxgiBackBufferFormat = m_SwapChainDesc.BufferDesc.Format;
	if (ms_dxgiBackBufferFormat == DXGI_FORMAT_UNKNOWN)
		ms_dxgiBackBufferFormat = DXGI_FORMAT_B8G8R8A8_UNORM;

	if (!Windowed)
	{
		hr = ms_pSwapChain->SetFullscreenState(TRUE, nullptr);
		if (FAILED(hr))
			TraceError("CGraphicDevice::Create - SetFullscreenState failed: 0x%08X (staying windowed)", hr);
	}

	// Create render target view
	if (!__CreateRenderTargetView())
	{
		Destroy();
		return CREATE_RENDERTARGET;
	}

	// Check device status after RTV
	hr = ms_pDevice->GetDeviceRemovedReason();
	if (hr != S_OK)
	{
		TraceError("CGraphicDevice::Create - Device hung after RTV creation: 0x%08X", hr);
		Destroy();
		return CREATE_DEVICE;
	}

	// Create depth stencil view
	if (!__CreateDepthStencilView(iHres, iVres))
	{
		Destroy();
		return CREATE_DEPTHSTENCIL;
	}

	// Check device status after DSV
	hr = ms_pDevice->GetDeviceRemovedReason();
	if (hr != S_OK)
	{
		TraceError("CGraphicDevice::Create - Device hung after DSV creation: 0x%08X", hr);
		Destroy();
		return CREATE_DEVICE;
	}

#ifdef ENABLE_MSAA
	// Create MSAA offscreen render target
	if (!__CreateMSAARenderTarget(iHres, iVres))
	{
		Tracef("CGraphicDevice::Create - MSAA not available, continuing without AA\n");
	}
#endif

#ifdef ENABLE_GLASS_TOOLTIP
	if (!CGraphicBase::EnsureUIGlassCopy((UINT)iHres, (UINT)iVres))
		Tracef("CGraphicDevice::Create - UI glass copy not available\n");
#endif

	// Bind render targets (MSAA if available)
	{
		ID3D11RenderTargetView* pRTV = GetRenderTargetView();
		ID3D11DepthStencilView* pDSV = GetDepthStencilView();
		ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);
	}

	// Setup viewport
	ms_Viewport.TopLeftX = 0.0f;
	ms_Viewport.TopLeftY = 0.0f;
	ms_Viewport.Width = (float)iHres;
	ms_Viewport.Height = (float)iVres;
	ms_Viewport.MinDepth = 0.0f;
	ms_Viewport.MaxDepth = 1.0f;
	ms_pContext->RSSetViewports(1, &ms_Viewport);

	const DWORD tDeviceReady = GetTickCount();
	STARTUP_LOG("GrpDevice: device+swapchain+RT ready (+%ums)", tDeviceReady - tCreateBegin);

	{
		float blackColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		ID3D11RenderTargetView* pRTV = GetRenderTargetView();
		ID3D11DepthStencilView* pDSV = GetDepthStencilView();
		ms_pContext->ClearRenderTargetView(pRTV, blackColor);
		ms_pContext->ClearDepthStencilView(pDSV, D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
#ifdef ENABLE_MSAA
		ResolveMSAA();
#endif
		// Un singur Present la init — Present multiplu + Flush blocheaza driver-ul ~1s.
		ms_pSwapChain->Present(0, 0);
	}

	// Position window for fullscreen (fara SHOW/ACTIVATE — evita popup peste alte apps)
	if (!Windowed)
		SetWindowPos(hWnd, HWND_TOPMOST, 0, 0, iHres, iVres, SWP_NOACTIVATE);

	// Tine fereastra ascunsa in timpul init (Present negru altfel flash-uieste)
	ShowWindow(hWnd, SW_HIDE);
	hr = ms_pDevice->GetDeviceRemovedReason();
	if (hr != S_OK)
	{
		TraceError("CGraphicDevice::Create - Device hung before shader init: 0x%08X", hr);
		Destroy();
		return CREATE_DEVICE;
	}

	// Initialize shader system for DX11 rendering
	{
		STARTUP_LOG_SCOPE("GrpDevice SHADERMANAGER.Initialize");
		if (!SHADERMANAGER.Initialize(ms_pDevice, ms_pContext))
		{
			D3D11Log("CGraphicDevice::Create - Shader system failed to initialize");
			Destroy();
			return CREATE_DEVICE;
		}
		CDx11PassProfiler::Instance().SetDevice(ms_pDevice, ms_pContext);
		CDx11PassProfiler::Instance().PollEnableFromConfig();
		if (CAtmosphereRenderer::Instance().Initialize(ms_pDevice))
			D3D11Log("CGraphicDevice::Create - AtmosphereRenderer OK (Damaris)");
		else
			D3D11Log("CGraphicDevice::Create - AtmosphereRenderer unavailable");
	}
	D3D11Log("CGraphicDevice::Create - shaders OK");
	STARTUP_LOG("GrpDevice: shaders done (+%ums)", GetTickCount() - tCreateBegin);


	if (m_pStateManager)
	{
		delete m_pStateManager;
		m_pStateManager = nullptr;
	}
	m_pStateManager = new CStateManager(ms_pDevice, ms_pContext);
	if (!m_pStateManager)
	{
		D3D11Log("CGraphicDevice::Create - CStateManager failed");
		Destroy();
		return CREATE_DEVICE;
	}
	D3D11Log("CGraphicDevice::Create - StateManager OK");

	// PostFX/SSAO RTs are created lazily via UpdatePostFXResources when a feature
	// is actually enabled — Low must not pay ~50MB+ of idle scratch buffers.
	STARTUP_LOG("GrpDevice: PostFX deferred (lazy)");

	if (!VTFMANAGER.Initialize(ms_pDevice, ms_pContext))
	{
		// VTF is optional - single-draw fallback still works
		Tracef("CGraphicDevice::Create - VTF Instance Manager not available (non-batched rendering)\n");
	}
	STARTUP_LOG("GrpDevice: postFX/VTF done (+%ums total)", GetTickCount() - tCreateBegin);

	// Fara al doilea Present aici — unul la inceput e suficient (evita stall GPU la boot).

	// Create matrix stack for compatibility
	ms_pMatrixStack = new CMatrixStack();
	ms_pMatrixStack->LoadIdentity();

	// Initialize identity matrices
	MatrixIdentity(&ms_matIdentity);
	MatrixIdentity(&ms_matView);
	MatrixIdentity(&ms_matProj);
	MatrixIdentity(&ms_matInverseView);
	MatrixIdentity(&ms_matInverseViewYAxis);
	MatrixIdentity(&ms_matScreen0);
	MatrixIdentity(&ms_matScreen1);
	MatrixIdentity(&ms_matScreen2);

	ms_matScreen0._11 = 1;
	ms_matScreen0._22 = -1;

	ms_matScreen1._41 = 1;
	ms_matScreen1._42 = 1;

	ms_matScreen2._11 = (float)iHres / 2;
	ms_matScreen2._22 = (float)iVres / 2;

	float clearColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	Clear(clearColor);
	// Skip double Present+Flush la boot (cost driver ~0.5-1s). Un Clear e destul.

	// Create default buffers
	if (!__CreateDefaultIndexBufferList())
		return CREATE_DEVICE;

	if (!__CreatePDTVertexBufferList())
		return CREATE_DEVICE;

	// Check texture memory
	// DX11 doesn't expose this directly, use DXGI
	IDXGIDevice* pDXGIDeviceMem = nullptr;
	IDXGIAdapter* pAdapterMem = nullptr;
	if (SUCCEEDED(ms_pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&pDXGIDeviceMem)))
	{
		if (SUCCEEDED(pDXGIDeviceMem->GetAdapter(&pAdapterMem)))
		{
			DXGI_ADAPTER_DESC adapterDesc;
			pAdapterMem->GetDesc(&adapterDesc);

			SIZE_T dwTexMemSize = adapterDesc.DedicatedVideoMemory;

			if (dwTexMemSize < 64 * 1024 * 1024)
				ms_isLowTextureMemory = true;
			else
				ms_isLowTextureMemory = false;

			if (dwTexMemSize > 100 * 1024 * 1024)
				ms_isHighTextureMemory = true;
			else
				ms_isHighTextureMemory = false;

			pAdapterMem->Release();
		}
		pDXGIDeviceMem->Release();
	}

	// DX11 always supports texture address border
	GRAPHICS_CAPS_CAN_NOT_TEXTURE_ADDRESS_BORDER = false;

	// DXT support check
	UINT formatSupport = 0;
	ms_bSupportDXT = true;

	if (FAILED(ms_pDevice->CheckFormatSupport(DXGI_FORMAT_BC1_UNORM, &formatSupport)) ||
		!(formatSupport & D3D11_FORMAT_SUPPORT_TEXTURE2D))
	{
		ms_bSupportDXT = false;
	}

	// Fara Flush sincron la boot (stall driver). Verificam doar device removed.
	HRESULT hrCheck = ms_pDevice->GetDeviceRemovedReason();
	if (hrCheck != S_OK)
	{
		D3D11Log("CGraphicDevice::Create - Device became invalid during initialization: 0x%08X", hrCheck);
		Destroy();
		return CREATE_DEVICE;
	}
	STARTUP_LOG("GrpDevice: Create OK total (+%ums)", GetTickCount() - tCreateBegin);

	{
		char szUsed[128] = "unknown";
		UINT vend = 0;
		unsigned vramMB = 0;
		IDXGIDevice* pDXGIDevice = nullptr;
		if (SUCCEEDED(ms_pDevice->QueryInterface(__uuidof(IDXGIDevice), (void**)&pDXGIDevice)) && pDXGIDevice)
		{
			IDXGIAdapter* pUsed = nullptr;
			if (SUCCEEDED(pDXGIDevice->GetAdapter(&pUsed)) && pUsed)
			{
				DXGI_ADAPTER_DESC usedDesc = {};
				pUsed->GetDesc(&usedDesc);
				WideCharToMultiByte(CP_ACP, 0, usedDesc.Description, -1, szUsed, sizeof(szUsed), NULL, NULL);
				szUsed[sizeof(szUsed) - 1] = 0;
				vend = usedDesc.VendorId;
				vramMB = (unsigned)(usedDesc.DedicatedVideoMemory / (1024 * 1024));
				pUsed->Release();
			}
			pDXGIDevice->Release();
		}
		D3D11Log("CGraphicDevice::Create OK adapter=%s vend=0x%04X vram=%uMB swap=%s bbFmt=%u msaa=%u featureLevel=0x%X bb=%dx%d windowed=%d vsync=%d dxt=%d",
			szUsed, vend, vramMB, szSwapInfo, (unsigned)ms_dxgiBackBufferFormat, ms_uMSAASampleCount, (unsigned)ms_FeatureLevel, ms_iWidth, ms_iHeight, Windowed ? 1 : 0, m_bVSync ? 1 : 0, ms_bSupportDXT ? 1 : 0);
	}
	return iRet;
}

void CGraphicDevice::Present(bool bVSync)
{
	m_lastPresentTicks = 0;
	m_bLastPresentTearing = false;
	if (ms_pSwapChain)
	{
#ifdef ENABLE_MSAA
		// Skip second resolve when PostFX already wrote the final color to the swapchain.
		const bool bPostFXResolved = CGraphicBase::ConsumeWorldPostFXDone();
		if (!bPostFXResolved)
			ResolveMSAA();
#endif
		UINT syncInterval = bVSync ? 1 : 0;
		UINT presentFlags = 0;
		// DXGI: ALLOW_TEARING only if swap chain was created with the flag + windowed/borderless.
		if (!bVSync && m_bSwapChainAllowTearing && m_bWindowed)
		{
			presentFlags = DXGI_PRESENT_ALLOW_TEARING;
			m_bLastPresentTearing = true;
		}
		LARGE_INTEGER t0, t1;
		QueryPerformanceCounter(&t0);
		ms_pSwapChain->Present(syncInterval, presentFlags);
		QueryPerformanceCounter(&t1);
		m_lastPresentTicks = t1.QuadPart - t0.QuadPart;
	}

	SHADERMANAGER.ResetDynamicBuffers();
}

void CGraphicDevice::Clear(const float color[4], float depth, UINT8 stencil)
{
	if (ms_pContext)
	{
		ID3D11RenderTargetView* pRTV = GetRenderTargetView();
		ID3D11DepthStencilView* pDSV = GetDepthStencilView();

		if (pRTV)
			ms_pContext->ClearRenderTargetView(pRTV, color);

		if (pDSV)
			ms_pContext->ClearDepthStencilView(pDSV,
				D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, depth, stencil);
	}
}

#ifdef ENABLE_FIX_MOBS_LAG
void CGraphicDevice::__InitializePDTVertexBufferList()
{
	m_tinyPdtVertexBuffer = nullptr;
	m_smallPdtVertexBuffer = nullptr;
	m_mediumPdtVertexBuffer = nullptr;
	m_largePdtVertexBuffer = nullptr;
	m_xlargePdtVertexBuffer = nullptr;
}

void CGraphicDevice::__DestroyPDTVertexBufferList()
{
	if (m_tinyPdtVertexBuffer) {
		m_tinyPdtVertexBuffer->Release();
		m_tinyPdtVertexBuffer = nullptr;
	}

	if (m_smallPdtVertexBuffer) {
		m_smallPdtVertexBuffer->Release();
		m_smallPdtVertexBuffer = nullptr;
	}

	if (m_mediumPdtVertexBuffer) {
		m_mediumPdtVertexBuffer->Release();
		m_mediumPdtVertexBuffer = nullptr;
	}

	if (m_largePdtVertexBuffer) {
		m_largePdtVertexBuffer->Release();
		m_largePdtVertexBuffer = nullptr;
	}

	if (m_xlargePdtVertexBuffer) {
		m_xlargePdtVertexBuffer->Release();
		m_xlargePdtVertexBuffer = nullptr;
	}
}

bool CGraphicDevice::__CreatePDTVertexBufferList()
{
	D3D11_BUFFER_DESC bufferDesc;
	ZeroMemory(&bufferDesc, sizeof(bufferDesc));
	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	// Tiny buffer
	bufferDesc.ByteWidth = sizeof(TPDTVertex) * TINY_PDT_VERTEX_BUFFER_SIZE;
	if (FAILED(ms_pDevice->CreateBuffer(&bufferDesc, nullptr, &m_tinyPdtVertexBuffer)))
		return false;

	// Small buffer
	bufferDesc.ByteWidth = sizeof(TPDTVertex) * SMALL_PDT_VERTEX_BUFFER_SIZE;
	if (FAILED(ms_pDevice->CreateBuffer(&bufferDesc, nullptr, &m_smallPdtVertexBuffer)))
		return false;

	// Medium buffer
	bufferDesc.ByteWidth = sizeof(TPDTVertex) * MEDIUM_PDT_VERTEX_BUFFER_SIZE;
	if (FAILED(ms_pDevice->CreateBuffer(&bufferDesc, nullptr, &m_mediumPdtVertexBuffer)))
		return false;

	// Large buffer
	bufferDesc.ByteWidth = sizeof(TPDTVertex) * LARGE_PDT_VERTEX_BUFFER_SIZE;
	if (FAILED(ms_pDevice->CreateBuffer(&bufferDesc, nullptr, &m_largePdtVertexBuffer)))
		return false;

	// XLarge buffer
	bufferDesc.ByteWidth = sizeof(TPDTVertex) * XLARGE_PDT_VERTEX_BUFFER_SIZE;
	if (FAILED(ms_pDevice->CreateBuffer(&bufferDesc, nullptr, &m_xlargePdtVertexBuffer)))
		return false;

	return true;
}
#else
void CGraphicDevice::__InitializePDTVertexBufferList()
{
	for (UINT i = 0; i < PDT_VERTEXBUFFER_NUM; ++i)
		ms_alpd3dPDTVB[i] = nullptr;
}

void CGraphicDevice::__DestroyPDTVertexBufferList()
{
	for (UINT i = 0; i < PDT_VERTEXBUFFER_NUM; ++i)
	{
		if (ms_alpd3dPDTVB[i])
		{
			ms_alpd3dPDTVB[i]->Release();
			ms_alpd3dPDTVB[i] = nullptr;
		}
	}
}

bool CGraphicDevice::__CreatePDTVertexBufferList()
{
	D3D11_BUFFER_DESC bufferDesc;
	ZeroMemory(&bufferDesc, sizeof(bufferDesc));
	bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
	bufferDesc.ByteWidth = sizeof(TPDTVertex) * PDT_VERTEX_NUM;
	bufferDesc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
	bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;

	for (UINT i = 0; i < PDT_VERTEXBUFFER_NUM; ++i)
	{
		if (FAILED(ms_pDevice->CreateBuffer(&bufferDesc, nullptr, &ms_alpd3dPDTVB[i])))
			return false;
	}
	return true;
}
#endif

void CGraphicDevice::__InitializeDefaultIndexBufferList()
{
	for (UINT i = 0; i < DEFAULT_IB_NUM; ++i)
		ms_alpd3dDefIB[i] = nullptr;
}

void CGraphicDevice::__DestroyDefaultIndexBufferList()
{
	for (UINT i = 0; i < DEFAULT_IB_NUM; ++i)
	{
		if (ms_alpd3dDefIB[i])
		{
			ms_alpd3dDefIB[i]->Release();
			ms_alpd3dDefIB[i] = nullptr;
		}
	}
}

bool CGraphicDevice::__CreateDefaultIndexBuffer(UINT eDefIB, UINT uIdxCount, const WORD* c_awIndices)
{
	assert(ms_alpd3dDefIB[eDefIB] == nullptr);

	D3D11_BUFFER_DESC bufferDesc;
	ZeroMemory(&bufferDesc, sizeof(bufferDesc));
	bufferDesc.Usage = D3D11_USAGE_IMMUTABLE;
	bufferDesc.ByteWidth = sizeof(WORD) * uIdxCount;
	bufferDesc.BindFlags = D3D11_BIND_INDEX_BUFFER;

	D3D11_SUBRESOURCE_DATA initData;
	ZeroMemory(&initData, sizeof(initData));
	initData.pSysMem = c_awIndices;

	if (FAILED(ms_pDevice->CreateBuffer(&bufferDesc, &initData, &ms_alpd3dDefIB[eDefIB])))
		return false;

	return true;
}

bool CGraphicDevice::__CreateDefaultIndexBufferList()
{
	static const WORD c_awLineIndices[2] = { 0, 1, };
	static const WORD c_awLineTriIndices[6] = { 0, 1, 0, 2, 1, 2, };
	static const WORD c_awLineRectIndices[8] = { 0, 1, 0, 2, 1, 3, 2, 3, };
	static const WORD c_awLineCubeIndices[24] = {
		0, 1, 0, 2, 1, 3, 2, 3,
		0, 4, 1, 5, 2, 6, 3, 7,
		4, 5, 4, 6, 5, 7, 6, 7,
	};
	static const WORD c_awFillTriIndices[3] = { 0, 1, 2, };
	static const WORD c_awFillRectIndices[6] = { 0, 2, 1, 2, 3, 1, };
	static const WORD c_awFillCubeIndices[36] = {
		0, 1, 2, 1, 3, 2,
		2, 0, 6, 0, 4, 6,
		0, 1, 4, 1, 5, 4,
		1, 3, 5, 3, 7, 5,
		3, 2, 7, 2, 6, 7,
		4, 5, 6, 5, 7, 6,
	};

	if (!__CreateDefaultIndexBuffer(DEFAULT_IB_LINE, 2, c_awLineIndices))
		return false;
	if (!__CreateDefaultIndexBuffer(DEFAULT_IB_LINE_TRI, 6, c_awLineTriIndices))
		return false;
	if (!__CreateDefaultIndexBuffer(DEFAULT_IB_LINE_RECT, 8, c_awLineRectIndices))
		return false;
	if (!__CreateDefaultIndexBuffer(DEFAULT_IB_LINE_CUBE, 24, c_awLineCubeIndices))
		return false;
	if (!__CreateDefaultIndexBuffer(DEFAULT_IB_FILL_TRI, 3, c_awFillTriIndices))
		return false;
	if (!__CreateDefaultIndexBuffer(DEFAULT_IB_FILL_RECT, 6, c_awFillRectIndices))
		return false;
	if (!__CreateDefaultIndexBuffer(DEFAULT_IB_FILL_CUBE, 36, c_awFillCubeIndices))
		return false;

	static const UINT MAX_BATCH_QUADS = 512;
	WORD awFillRectMultiIndices[MAX_BATCH_QUADS * 6];
	for (UINT q = 0; q < MAX_BATCH_QUADS; ++q)
	{
		WORD base = (WORD)(q * 4);
		awFillRectMultiIndices[q * 6 + 0] = base + 0;
		awFillRectMultiIndices[q * 6 + 1] = base + 2;
		awFillRectMultiIndices[q * 6 + 2] = base + 1;
		awFillRectMultiIndices[q * 6 + 3] = base + 2;
		awFillRectMultiIndices[q * 6 + 4] = base + 3;
		awFillRectMultiIndices[q * 6 + 5] = base + 1;
	}
	if (!__CreateDefaultIndexBuffer(DEFAULT_IB_FILL_RECT_MULTI, MAX_BATCH_QUADS * 6, awFillRectMultiIndices))
		return false;

	return true;
}

void CGraphicDevice::InitBackBufferCount(UINT uBackBufferCount)
{
	m_uBackBufferCount = uBackBufferCount;
}

void CGraphicDevice::Destroy()
{
	if (m_pStateManager)
	{
		delete m_pStateManager;
		m_pStateManager = nullptr;
	}

#ifdef ENABLE_SSAO
	ms_bSSAOEnabled = false;
#endif

	if (ms_pContext && ms_pSwapChain)
	{
		DXGI_SWAP_CHAIN_DESC scdShut = {};
		ms_pSwapChain->GetDesc(&scdShut);
		const UINT uShutBuffers = (scdShut.BufferCount > 0 && scdShut.BufferCount <= 8) ? scdShut.BufferCount : 3;
		const float blackColor[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

		for (UINT b = 0; b < uShutBuffers; ++b)
		{
			ID3D11Texture2D* pBB = nullptr;
			if (FAILED(ms_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBB)) || !pBB)
				break;

			ID3D11RenderTargetView* pShutRTV = nullptr;
			if (SUCCEEDED(ms_pDevice->CreateRenderTargetView(pBB, nullptr, &pShutRTV)) && pShutRTV)
			{
				ms_pContext->ClearRenderTargetView(pShutRTV, blackColor);
				ms_pSwapChain->Present(0, 0);
				pShutRTV->Release();
			}
			pBB->Release();
		}
	}

	if (ms_hWnd)
		ShowWindow(ms_hWnd, SW_HIDE);

	CAtmosphereRenderer::Instance().Destroy();

	// Shutdown shader system
	CShaderManager* pShaderMgr = CShaderManager::InstancePtr();
	if (pShaderMgr && pShaderMgr->IsInitialized())
	{
		pShaderMgr->Shutdown();
	}

	__DestroyPDTVertexBufferList();
	__DestroyDefaultIndexBufferList();

	if (ms_hDC)
	{
		ReleaseDC(ms_hWnd, ms_hDC);
		ms_hDC = NULL;
	}


	if (ms_pMatrixStack)
	{
		delete ms_pMatrixStack;
		ms_pMatrixStack = nullptr;
	}

	__ReleaseBackBufferResources();

	if (ms_pSwapChain)
	{
		ms_pSwapChain->Release();
		ms_pSwapChain = nullptr;
	}

	if (ms_pDXGIFactory)
	{
		ms_pDXGIFactory->Release();
		ms_pDXGIFactory = nullptr;
	}

	if (ms_pContext)
	{
		ms_pContext->ClearState();
		ms_pContext->Flush();
		ms_pContext->Release();
		ms_pContext = nullptr;
	}

	if (ms_pDevice)
	{
		ms_pDevice->Release();
		ms_pDevice = nullptr;
	}

	__Initialize();
}

DWORD GetMaxTextureWidth()
{
	return s_MaxTextureWidth;
}

DWORD GetMaxTextureHeight()
{
	return s_MaxTextureHeight;
}
