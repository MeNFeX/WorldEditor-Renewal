#pragma once
#include <d3d11.h>
#include <DirectXMath.h>
#include "GrpDetector.h"
#include "GrpStateEnum.h"
#include "Ray.h"
#include "MatrixStack.h"
#include "GrpMathType.h"
#include "GrpMathFunc.h"
#include <vector>

using namespace DirectX;

#ifndef D3DCAPS2_CANRENDERWINDOWED
#define D3DCAPS2_CANRENDERWINDOWED 0
#endif

#ifdef ENABLE_FIX_MOBS_LAG
static const std::size_t TINY_PDT_VERTEX_BUFFER_SIZE = 8;      // Single quads, UI elements
static const std::size_t SMALL_PDT_VERTEX_BUFFER_SIZE = 32;    // Small batches
static const std::size_t MEDIUM_PDT_VERTEX_BUFFER_SIZE = 128;  // Medium batches
static const std::size_t LARGE_PDT_VERTEX_BUFFER_SIZE = 512;   // Large batches
static const std::size_t XLARGE_PDT_VERTEX_BUFFER_SIZE = 2048; // Very large batches (particles, text)
#endif

void PixelPositionToVector3(const Vector3& c_rkPPosSrc, Vector3* pv3Dst);
void Vector3ToPixelPosition(const Vector3& c_rv3Src, Vector3* pv3Dst);
inline void PixelPositionToD3DXVECTOR3(const Vector3& c_rkPPosSrc, Vector3* pv3Dst)
{
	pv3Dst->x = +c_rkPPosSrc.x;
	pv3Dst->y = -c_rkPPosSrc.y;
	pv3Dst->z = +c_rkPPosSrc.z;
}

class CGraphicTexture;

typedef DWORD TIndex;

typedef struct SFace
{
	TIndex indices[3];
} TFace;

typedef Vector3 TPosition;

typedef Vector3 TNormal;

typedef Vector2 TTextureCoordinate;

typedef DWORD TDiffuse;
typedef DWORD TAmbient;
typedef DWORD TSpecular;

typedef union UDepth
{
	float	f;
	long	l;
	DWORD	dw;
} TDepth;

typedef struct SVertex
{
	float x, y, z;
	DWORD color;
	float u, v;
} TVertex;

struct SPVertex
{
	float x, y, z;
};

typedef struct SPDVertex
{
	float x, y, z;
	DWORD color;
} TPDVertex;

struct SPDTVertexRaw
{
	float px, py, pz;
	DWORD diffuse;
	float u, v;
};

typedef struct SPTVertex
{
	TPosition position;
	TTextureCoordinate texCoord;
} TPTVertex;

typedef struct SPDTVertex
{
	TPosition	position;
	TDiffuse	diffuse;
	TTextureCoordinate texCoord;
} TPDTVertex;

typedef struct SPNTVertex
{
	TPosition			position;
	TNormal				normal;
	TTextureCoordinate	texCoord;
} TPNTVertex;

typedef struct SPNT2Vertex
{
	TPosition	position;
	TNormal		normal;
	TTextureCoordinate texCoord;
	TTextureCoordinate texCoord2;
} TPNT2Vertex;

// ATH64: SpeedTree tree with Games-wind data (vegetation_wind_vs.hlsl).
// Order/size must match the VS input (reflection builds the layout:
// float3, float3, float2, float4, float4, COLOR=B8G8R8A8_UNORM x2).
typedef struct SPNTWVertex
{
	TPosition			position;	// 12
	TNormal				normal;		// 12
	TTextureCoordinate	texCoord;	// 8
	float				wind1[4];	// 16 branch-1 pivot xyz (model space), weight
	float				wind2[4];	// 16 branch-2 pivot xyz (model space), weight
	DWORD				dir1;		// 4  branch-1 direction *0.5+0.5 (ARGB), a = ripple
	DWORD				dir2;		// 4  branch-2 direction *0.5+0.5 (ARGB), a = baked AO
	DWORD				leaf;		// 4  r = leaf phase 0..1, g = distance from the leaf stem / 100 cm (ARGB)
} TPNTWVertex;						// 76 (CPU side of the loader; packed for the GPU below)

// v133: GPU vertex of SpeedTree wind trees, 48 bytes (was the 76-byte TPNTWVertex).
// vegetation_wind_vs.hlsl decodes it (input: float3, float2, uint4, uint3):
//  packed[0]    normal, octahedral snorm16 x2
//  packed[1..2] branch-1 pivot xyz + weight, half x4
//  packed[3..4] branch-2 pivot xyz + weight, half x4
//  packed[5]    branch-1 direction oct unorm8 x2 | ripple << 16 | baked AO << 24
//  packed[6]    branch-2 direction oct unorm8 x2 | leaf phase << 16 | leaf distance (/100 cm) << 24
typedef struct SPNTWPackedVertex
{
	TPosition			position;	// 12
	TTextureCoordinate	texCoord;	// 8
	DWORD				packed[7];	// 28
} TPNTWPackedVertex;				// 48

typedef struct SPDT2Vertex
{
	TPosition	position;
	DWORD		diffuse;
	TTextureCoordinate texCoord;
	TTextureCoordinate texCoord2;
} TPDT2Vertex;

typedef struct SSkinnedVertex
{
	TPosition			position;		// 12 bytes
	TNormal				normal;			// 12 bytes
	TTextureCoordinate	texCoord;		// 8 bytes
	float				blendWeights[4];// 16 bytes (4 bone weights as floats)
	BYTE				blendIndices[4];// 4 bytes (4 bone indices as bytes)
} TSkinnedVertex;						// Total: 52 bytes

typedef struct SNameInfo
{
	DWORD	name;
	TDepth	depth;
} TNameInfo;

typedef struct SBoundBox
{
	float sx, sy, sz;
	float ex, ey, ez;
	int meshIndex;
	int boneIndex;
} TBoundBox;

const WORD c_FillRectIndices[6] = { 0, 2, 1, 2, 3, 1 };

//////////////////////////////////////////////////////////////////////////
// Input Layout Type Enumeration
//////////////////////////////////////////////////////////////////////////
enum EInputLayoutType
{
	INPUT_LAYOUT_PDT,
	INPUT_LAYOUT_PNT,
	INPUT_LAYOUT_PNT2,
	INPUT_LAYOUT_PT,
	INPUT_LAYOUT_PD,
	INPUT_LAYOUT_PDT2,
	INPUT_LAYOUT_SKINNED,
	INPUT_LAYOUT_TRANSFORMED,
	INPUT_LAYOUT_PN,           // Position + Normal only (terrain, no texcoords)
	INPUT_LAYOUT_TERRAIN_HTP,
	INPUT_LAYOUT_WATER,
	INPUT_LAYOUT_PNTW,         // ATH64 SpeedTree wind trees (TPNTWVertex)
	INPUT_LAYOUT_COUNT
};

namespace VertexStride
{
	constexpr UINT PDT = sizeof(SPDTVertex);          // float3 pos(12) + DWORD diffuse(4) + float2 tex(8)
	constexpr UINT PNT = sizeof(SPNTVertex);          // float3 pos(12) + float3 normal(12) + float2 tex(8)
	constexpr UINT PNT2 = sizeof(SPNT2Vertex);         // float3 pos(12) + float3 normal(12) + float2 tex(8) + float2 tex2(8)
	constexpr UINT PT = sizeof(SPTVertex);           // float3 pos(12) + float2 tex(8)
	constexpr UINT PD = sizeof(SPDVertex);           // float3 pos(12) + DWORD diffuse(4)
	constexpr UINT PDT2 = sizeof(SPDT2Vertex);         // float3 pos(12) + DWORD diffuse(4) + float2 tex(8) + float2 tex2(8)
	constexpr UINT PN = 24;           // float3 pos(12) + float3 normal(12)
	constexpr UINT TRANSFORMED = 24;  // float3 pos(12) + DWORD diffuse(4) + float2 tex(8)
	constexpr UINT SKINNED = sizeof(SSkinnedVertex);      // float3 pos(12) + float3 normal(12) + float2 tex(8) + float4 weights(16) + ubyte4 indices(4)
	constexpr UINT PNTW = sizeof(SPNTWPackedVertex);      // 48, see SPNTWPackedVertex
	static_assert(sizeof(SPNTWPackedVertex) == 48, "TPNTWPackedVertex must match vegetation_wind_vs.hlsl");
}

// Get vertex stride for a given input layout type
inline UINT GetVertexStride(EInputLayoutType type)
{
	switch (type)
	{
	case INPUT_LAYOUT_PDT:         return VertexStride::PDT;
	case INPUT_LAYOUT_PNT:         return VertexStride::PNT;
	case INPUT_LAYOUT_PNT2:        return VertexStride::PNT2;
	case INPUT_LAYOUT_PT:          return VertexStride::PT;
	case INPUT_LAYOUT_PD:          return VertexStride::PD;
	case INPUT_LAYOUT_PDT2:        return VertexStride::PDT2;
	case INPUT_LAYOUT_PN:          return VertexStride::PN;
	case INPUT_LAYOUT_TRANSFORMED: return VertexStride::TRANSFORMED;
	case INPUT_LAYOUT_SKINNED:     return VertexStride::SKINNED;
	case INPUT_LAYOUT_TERRAIN_HTP: return VertexStride::PN;
	case INPUT_LAYOUT_WATER:       return VertexStride::PD;
	case INPUT_LAYOUT_PNTW:        return VertexStride::PNTW;
	default:                       return VertexStride::PDT;
	}
}

class CGraphicBase
{
	public:
		static DWORD GetAvailableTextureMemory();
		static const Matrix& GetViewMatrix();
		static const Matrix& GetIdentityMatrix();

		enum
		{
			DEFAULT_IB_LINE,
			DEFAULT_IB_LINE_TRI,
			DEFAULT_IB_LINE_RECT,
			DEFAULT_IB_LINE_CUBE,
			DEFAULT_IB_FILL_TRI,
			DEFAULT_IB_FILL_RECT,
			DEFAULT_IB_FILL_CUBE,
			DEFAULT_IB_FILL_RECT_MULTI,		// Tiled quad indices for batch rendering (up to 512 quads)
			DEFAULT_IB_NUM,
		};

	public:
		CGraphicBase();
		virtual	~CGraphicBase();

#ifdef ENABLE_FIX_MOBS_LAG
		static ID3D11Buffer* GetTinyPdtVertexBuffer() { return m_tinyPdtVertexBuffer; }
		static ID3D11Buffer* GetSmallPdtVertexBuffer() { return m_smallPdtVertexBuffer; }
		static ID3D11Buffer* GetMediumPdtVertexBuffer() { return m_mediumPdtVertexBuffer; }
		static ID3D11Buffer* GetLargePdtVertexBuffer() { return m_largePdtVertexBuffer; }
		static ID3D11Buffer* GetXLargePdtVertexBuffer() { return m_xlargePdtVertexBuffer; }
		static ID3D11Buffer* GetPdtVertexBufferForSize(UINT uVtxCount);
#endif

		void		SetSimpleCamera(float x, float y, float z, float pitch, float roll);
		void		SetEyeCamera(float xEye, float yEye, float zEye, float xCenter, float yCenter, float zCenter, float xUp, float yUp, float zUp);
		void		SetAroundCamera(float distance, float pitch, float roll, float lookAtZ = 0.0f);
		void		SetPositionCamera(float fx, float fy, float fz, float fDistance, float fPitch, float fRotation);
		void		MoveCamera(float fdeltax, float fdeltay, float fdeltaz);

		void		GetTargetPosition(float * px, float * py, float * pz);
		void		GetCameraPosition(float * px, float * py, float * pz);
		void		SetOrtho2D(float hres, float vres, float zres);
		void		SetOrtho3D(float hres, float vres, float zmin, float zmax);
		void		SetPerspective(float fov, float aspect, float nearz, float farz);
		static float	GetFOV() { return ms_fFieldOfView; }
		void		GetClipPlane(float * fNearY, float * fFarY)
		{
			*fNearY = ms_fNearY;
			*fFarY = ms_fFarY;
		}
		float		GetAspect() const { return ms_fAspect; }
		float		GetNear() const { return ms_fNearY; }
		float		GetFar() const { return ms_fFarY; }

		////////////////////////////////////////////////////////////////////////
		void		PushMatrix();

		void		MultMatrix(const Matrix* pMat);
		void		MultMatrixLocal(const Matrix* pMat);

		void		Translate(float x, float y, float z);
		void		Rotate(float degree, float x, float y, float z);
		void		RotateLocal(float degree, float x, float y, float z);
		void		RotateYawPitchRollLocal(float fYaw, float fPitch, float fRoll);
		void		Scale(float x, float y, float z);
		void		PopMatrix();
		void		LoadMatrix(const Matrix& c_rSrcMatrix);
		void		GetMatrix(Matrix* pRetMatrix) const;
		const		Matrix* GetMatrixPointer() const;

		// Special Routine
		void		GetSphereMatrix(Matrix* pMatrix, float fValue = 0.1f);

		////////////////////////////////////////////////////////////////////////
		void		InitScreenEffect();
		void		SetScreenEffectWaving(float fDuringTime, int iPower);
		void		SetScreenEffectFlashing(float fDuringTime, const Color& c_rColor);

		////////////////////////////////////////////////////////////////////////
		DWORD		GetColor(float r, float g, float b, float a = 1.0f);

		DWORD		GetFaceCount();
		void		ResetFaceCount();
		HRESULT		GetLastResult();

		void		UpdateProjMatrix();
		void		UpdateViewMatrix();

		void		SetViewport(DWORD dwX, DWORD dwY, DWORD dwWidth, DWORD dwHeight, float fMinZ, float fMaxZ);
		static void		GetBackBufferSize(UINT* puWidth, UINT* puHeight);
		static bool		IsTLVertexClipping();
		static bool		IsLowTextureMemory();
		static bool		IsHighTextureMemory();
		// World-texture mip skip from graphics quality (0=high, 1=medium, 2=low).
		// Combined with IsLowTextureMemory() in loaders. UI/small textures exempt.
		static void		SetTextureMipSkip(UINT skip);
		static UINT		GetTextureMipSkip();

		// Device accessors for DX11
		static ID3D11Device* GetDevice() { return ms_pDevice; }
		static ID3D11Device* GetD3DDevice() { return ms_pDevice; }
		static ID3D11DeviceContext* GetContext() { return ms_pContext; }
		static IDXGISwapChain* GetSwapChain() { return ms_pSwapChain; }
		static const D3D11_VIEWPORT& GetViewport() { return ms_Viewport; }
		static void SetViewportRect(float width, float height)
		{
			ms_Viewport.TopLeftX = 0.0f;
			ms_Viewport.TopLeftY = 0.0f;
			ms_Viewport.Width = width;
			ms_Viewport.Height = height;
			ms_Viewport.MinDepth = 0.0f;
			ms_Viewport.MaxDepth = 1.0f;
		}
		static void SetWorldPostFXDoneFlag(bool b)
		{
#ifdef ENABLE_BLOOM
			ms_bWorldPostFXDone = b;
			if (!b)
				ms_bPostFXOnSwapchain = false;
#else
			(void)b;
#endif
		}
		static DXGI_FORMAT GetBackBufferFormat()
		{
			return (ms_dxgiBackBufferFormat != DXGI_FORMAT_UNKNOWN)
				? ms_dxgiBackBufferFormat : DXGI_FORMAT_B8G8R8A8_UNORM;
		}
		static const Matrix& GetProjectionMatrix() { return ms_matProj; }
		static void SetD3DAdapterInfo(UINT adapterIndex) { ms_iD3DAdapterInfo = adapterIndex; }
		static void SetMSAALevel(BYTE level) { ms_iMSAALevel = level > 3 ? 3 : level; }
		static BYTE GetMSAALevel() { return ms_iMSAALevel; }
		static UINT GetMonitorRefreshRate()
		{
			DEVMODEW dm = {};
			dm.dmSize = sizeof(dm);
			if (EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &dm)
				&& dm.dmDisplayFrequency >= 30 && dm.dmDisplayFrequency <= 500)
				return dm.dmDisplayFrequency;
			return 60;
		}
		static void RestoreMainRenderTarget();
		static void PushHoldOffscreenRenderTarget();
		static void PopHoldOffscreenRenderTarget();
		static void ResetHoldOffscreenRenderTarget();
		static bool IsHoldingOffscreenRenderTarget();
		static void ForceMainBackbufferAndFullscreenViewport(UINT width = 0, UINT height = 0);

#ifdef ENABLE_GLASS_TOOLTIP
		static bool EnsureUIGlassCopy(UINT width, UINT height);
		static void ReleaseUIGlassCopy();
		static void NotifyUIGlassNewFrame();
		static void InvalidateUIGlass(); // drop stale/black capture (minimize/restore/resize)
		static void AddUIGlassActive(int delta);
		// Once per frame (first GlassBoard): copy current color target (scene + UI under tip).
		static void CaptureUIGlassBackdrop();
		static bool HasUIGlassBackdrop() { return ms_bUIGlassBackdropCaptured && ms_pUIGlassCopySRV != nullptr; }
		static ID3D11ShaderResourceView* GetUIGlassCopySRV() { return ms_pUIGlassCopySRV; }
#endif

#ifdef ENABLE_BLOOM
		static bool GetBloomEnabledFlag() { return ms_bBloomEnabled; }
		static void SetBloomEnabledFlag(bool b) { ms_bBloomEnabled = b; }
		static bool ApplyWorldPostFX();
		static bool ConsumeWorldPostFXDone();
#endif

#ifdef ENABLE_SSAO
		static bool GetSSAOEnabled() { return ms_bSSAOEnabled; }
		static void SetSSAOEnabled(bool b) { ms_bSSAOEnabled = b; }
#endif

		static ID3D11RenderTargetView* GetRenderTargetView()
		{
#ifdef ENABLE_MSAA
			// After MSAA→scene resolve (and after full PostFX), keep draws on the
			// 1x swapchain. Mixing MSAA RTV with 1x DSV (or vice versa) tears the
			// frame diagonally when combat FX rebinds OM mid-PostFX.
			if ((ms_bWorldPostFXDone || ms_bPostFXOnSwapchain)
				&& ms_uMSAASampleCount > 1 && ms_pRenderTargetView)
				return ms_pRenderTargetView;
			return ms_pMSAARenderTargetView ? ms_pMSAARenderTargetView : ms_pRenderTargetView;
#else
			return ms_pRenderTargetView;
#endif
		}
		static ID3D11DepthStencilView* GetDepthStencilView()
		{
#ifdef ENABLE_MSAA
			if ((ms_bWorldPostFXDone || ms_bPostFXOnSwapchain)
				&& ms_uMSAASampleCount > 1 && ms_pDepthStencilView)
				return ms_pDepthStencilView;
			return ms_pMSAADepthStencilView ? ms_pMSAADepthStencilView : ms_pDepthStencilView;
#else
			return ms_pDepthStencilView;
#endif
		}

		// Direct swap chain back buffer accessors (bypass MSAA)
		static ID3D11RenderTargetView* GetSwapChainRenderTargetView() { return ms_pRenderTargetView; }
		static ID3D11DepthStencilView* GetSwapChainDepthStencilView() { return ms_pDepthStencilView; }

#ifdef ENABLE_MSAA
		static ID3D11RenderTargetView* GetMSAARenderTargetView() { return ms_pMSAARenderTargetView; }
		static ID3D11DepthStencilView* GetMSAADepthStencilView() { return ms_pMSAADepthStencilView; }
		static UINT GetMSAASampleCount() { return ms_uMSAASampleCount; }

		// Resolve MSAA RT to swap chain back buffer
		static void ResolveMSAA()
		{
			if (ms_uMSAASampleCount > 1 && ms_pMSAARenderTarget && ms_pSwapChain)
			{
				ID3D11Texture2D* pBackBuffer = nullptr;
				ms_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBackBuffer);
				if (pBackBuffer)
				{
					const DXGI_FORMAT fmt = (ms_dxgiBackBufferFormat != DXGI_FORMAT_UNKNOWN)
						? ms_dxgiBackBufferFormat : DXGI_FORMAT_B8G8R8A8_UNORM;
					ms_pContext->ResolveSubresource(pBackBuffer, 0, ms_pMSAARenderTarget, 0, fmt);
					pBackBuffer->Release();
				}
			}
		}

#ifdef ENABLE_BLOOM
		// Fill scene texture for bloom/SSAO/godrays/color-grade.
		// With MSAA: resolve from MSAA color RT.
		// Without MSAA (sample count 1): copy swapchain backbuffer — otherwise
		// scene stays black from init Clear and PostFX wipes the frame.
		static void ResolveMSAAToSceneTexture()
		{
			if (!ms_pContext || !ms_pSceneTexture)
				return;

			// Backbuffer may still be bound as RTV; unbind before copy/resolve src/dst use.
			ms_pContext->OMSetRenderTargets(0, nullptr, nullptr);

			// Upscale path renders world into an internal RT then blits to the swapchain.
			// MSAA color was never written this frame — resolving it yields black and PostFX
			// would wipe the upscaled image. Prefer the swapchain (or skip MSAA resolve).
			bool bUseSwapchain = (ms_uMSAASampleCount <= 1) || !ms_pMSAARenderTarget;
			if (!bUseSwapchain && ms_uMSAASampleCount > 1 && ms_pMSAARenderTarget)
			{
				const DXGI_FORMAT fmt = (ms_dxgiBackBufferFormat != DXGI_FORMAT_UNKNOWN)
					? ms_dxgiBackBufferFormat : DXGI_FORMAT_B8G8R8A8_UNORM;
				ms_pContext->ResolveSubresource(ms_pSceneTexture, 0, ms_pMSAARenderTarget, 0, fmt);
			}
			else if (ms_pSwapChain)
			{
				ID3D11Texture2D* pBackBuffer = nullptr;
				if (SUCCEEDED(ms_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBackBuffer)) && pBackBuffer)
				{
					ms_pContext->CopyResource(ms_pSceneTexture, pBackBuffer);
					pBackBuffer->Release();
				}
			}

			// Seed swapchain for Present-skip safety, but keep MSAA RTV/DSV bound until
			// ApplyWorldPostFX finishes depth resolve + SSAO. Setting ms_bPostFXOnSwapchain
			// here made GetDepthStencilView() return 1x depth while ASSAO still needed MSAA
			// depth → AO/“shadows” swam with the camera (MSAA + Ambient Occlusion).
			if (ms_uMSAASampleCount > 1 && ms_pRenderTargetView && ms_pSceneTexture && ms_pSwapChain)
			{
				ID3D11Texture2D* pBackBuffer = nullptr;
				if (SUCCEEDED(ms_pSwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&pBackBuffer)) && pBackBuffer)
				{
					ms_pContext->CopyResource(pBackBuffer, ms_pSceneTexture);
					pBackBuffer->Release();
				}
			}
			{
				ID3D11RenderTargetView* pRTV = (ms_uMSAASampleCount > 1 && ms_pMSAARenderTargetView)
					? ms_pMSAARenderTargetView : GetRenderTargetView();
				ID3D11DepthStencilView* pDSV = (ms_uMSAASampleCount > 1 && ms_pMSAADepthStencilView)
					? ms_pMSAADepthStencilView : GetDepthStencilView();
				if (pRTV)
					ms_pContext->OMSetRenderTargets(1, &pRTV, pDSV);
			}
		}
#endif
#endif

		static ID3D11DeviceContext* GetActiveContext();

		static CMatrixStack* GetActiveMatrixStack();

		static void SetDefaultIndexBuffer(UINT eDefIB);
		static bool SetPDTStream(SPDTVertexRaw* pVertices, UINT uVtxCount);
		static bool SetPDTStream(SPDTVertex* pVertices, UINT uVtxCount);


	protected:
		static Matrix					ms_matIdentity;

		static Matrix					ms_matView;
		static Matrix					ms_matProj;
		static Matrix					ms_matInverseView;
		static Matrix					ms_matInverseViewYAxis;

		static Matrix					ms_matWorld;
		static Matrix					ms_matWorldView;

	protected:
		void		UpdatePipeLineMatrix();

	protected:
		static HRESULT					ms_hLastResult;

		static int						ms_iWidth;
		static int						ms_iHeight;

		static UINT						ms_iD3DAdapterInfo;
		static UINT						ms_iD3DDevInfo;
		static UINT						ms_iD3DModeInfo;
		static BYTE						ms_iMSAALevel;
		static D3D_CDisplayModeAutoDetector				ms_kD3DDetector;

		static HWND						ms_hWnd;
		static HDC						ms_hDC;

		// DX11 Core Objects
		static ID3D11Device*			ms_pDevice;
		static ID3D11DeviceContext*		ms_pContext;
		static IDXGISwapChain*			ms_pSwapChain;
		static IDXGIFactory*			ms_pDXGIFactory;
		static ID3D11RenderTargetView*	ms_pRenderTargetView;
		static ID3D11DepthStencilView*	ms_pDepthStencilView;
		static ID3D11Texture2D*			ms_pDepthStencilBuffer;
		static D3D_FEATURE_LEVEL		ms_FeatureLevel;
		static DXGI_FORMAT				ms_dxgiBackBufferFormat;

#ifdef ENABLE_MSAA
		static ID3D11Texture2D*			ms_pMSAARenderTarget;
		static ID3D11RenderTargetView*	ms_pMSAARenderTargetView;
		static ID3D11Texture2D*			ms_pMSAADepthStencilBuffer;
		static ID3D11DepthStencilView*	ms_pMSAADepthStencilView;
		static UINT						ms_uMSAASampleCount;
#endif

#ifdef ENABLE_SSAO
		static ID3D11ShaderResourceView* ms_pDepthStencilSRV;
		static ID3D11DepthStencilView*   ms_pDepthStencilViewReadOnly;
#ifdef ENABLE_MSAA
		static ID3D11ShaderResourceView* ms_pMSAADepthStencilSRV;
		// v134c: read-only view of the MSAA depth, so a pass can depth-test AND sample
		// it (Texture2DMS) without a full-screen depth resolve (water SSR).
		static ID3D11DepthStencilView*   ms_pMSAADepthStencilViewReadOnly;
#endif

		// SSAO resources
		static ID3D11Texture2D*			ms_pResolvedDepthTex;     // Full-res R32_FLOAT (MSAA depth resolve target)
		static ID3D11RenderTargetView*	ms_pResolvedDepthRTV;
		static ID3D11ShaderResourceView* ms_pResolvedDepthSRV;

		static ID3D11Texture2D*			ms_pSSAO_RT;              // Full-res R8_UNORM visibility
		static ID3D11RenderTargetView*	ms_pSSAO_RTV;
		static ID3D11ShaderResourceView* ms_pSSAO_SRV;

		static ID3D11Texture2D*			ms_pSSAOBlur_RT;          // Half-res R8_UNORM (unused; ASSAO blurs internally)
		static ID3D11RenderTargetView*	ms_pSSAOBlur_RTV;
		static ID3D11ShaderResourceView* ms_pSSAOBlur_SRV;

		static bool						ms_bSSAOEnabled;

		static ID3D11ShaderResourceView* GetDepthSRV()
		{
#ifdef ENABLE_MSAA
			return (ms_uMSAASampleCount > 1) ? ms_pResolvedDepthSRV : ms_pDepthStencilSRV;
#else
			return ms_pDepthStencilSRV;
#endif
		}
#endif // ENABLE_SSAO

	public:
		// Mid-frame consumers (volumetric fog) need linear depth BEFORE Present runs its resolve,
		// otherwise ms_pResolvedDepthSRV still holds the previous frame. Resolves on demand and
		// hands back the sampleable R32_FLOAT view; NULL when depth is unavailable.
		static ID3D11ShaderResourceView* ResolveAndGetDepthSRV();
		// v134: the MSAA depth resolve is done once per frame (Hi-Z build) and reused by
		// ASSAO / godrays / DoF. Anything that writes world depth after the first
		// resolve (PC blockers) calls this so the next caller resolves again.
		static void InvalidateResolvedDepth() { ms_iResolvedDepthFrame = -1; }
		static int ms_iResolvedDepthFrame;
	protected:

#ifdef ENABLE_GLASS_TOOLTIP
		static ID3D11Texture2D*			ms_pUIGlassCopy;
		static ID3D11ShaderResourceView* ms_pUIGlassCopySRV;
		static bool						ms_bUIGlassBackdropCaptured;
		static int						ms_nUIGlassActiveCount;
#endif

#ifdef ENABLE_BLOOM
		// Scene texture (full-res, non-MSAA, for bloom input)
		static ID3D11Texture2D*			ms_pSceneTexture;
		static ID3D11RenderTargetView*	ms_pSceneTextureRTV;
		static ID3D11ShaderResourceView* ms_pSceneTextureSRV;

		// Bloom render targets (1/4 resolution)
		static ID3D11Texture2D*			ms_pBloomRTA;
		static ID3D11RenderTargetView*	ms_pBloomRTA_RTV;
		static ID3D11ShaderResourceView* ms_pBloomRTA_SRV;

		static ID3D11Texture2D*			ms_pBloomRTB;
		static ID3D11RenderTargetView*	ms_pBloomRTB_RTV;
		static ID3D11ShaderResourceView* ms_pBloomRTB_SRV;

		static bool						ms_bBloomEnabled;
		// True after ApplyWorldPostFX composited onto the swapchain this frame.
		// GetRenderTargetView redirects HUD to swapchain; Present skips ResolveMSAA.
		static bool						ms_bWorldPostFXDone;
		// True after MSAA resolve inside PostFX — RTV/DSV both 1x until frame ends.
		static bool						ms_bPostFXOnSwapchain;

		// Shader AA (SMAA-style) full-res targets. ms_pAAColor captures the
		// composited image (so it can be read while writing the game RT);
		// ms_pAAEdges holds the edge mask between the two AA passes.
		static ID3D11Texture2D*			ms_pAAColor;
		static ID3D11RenderTargetView*	ms_pAAColorRTV;
		static ID3D11ShaderResourceView* ms_pAAColorSRV;
		static ID3D11Texture2D*			ms_pAAEdges;
		static ID3D11RenderTargetView*	ms_pAAEdgesRTV;
		static ID3D11ShaderResourceView* ms_pAAEdgesSRV;

		// Depth of Field targets: 1 full-res result + 4 half-res scratch buffers.
		static ID3D11Texture2D*			ms_pDoFResult;
		static ID3D11RenderTargetView*	ms_pDoFResultRTV;
		static ID3D11ShaderResourceView* ms_pDoFResultSRV;
		static ID3D11Texture2D*			ms_pDoFGen;
		static ID3D11RenderTargetView*	ms_pDoFGenRTV;
		static ID3D11ShaderResourceView* ms_pDoFGenSRV;
		static ID3D11Texture2D*			ms_pDoFDilate;
		static ID3D11RenderTargetView*	ms_pDoFDilateRTV;
		static ID3D11ShaderResourceView* ms_pDoFDilateSRV;
		static ID3D11Texture2D*			ms_pDoFFar;
		static ID3D11RenderTargetView*	ms_pDoFFarRTV;
		static ID3D11ShaderResourceView* ms_pDoFFarSRV;
		static ID3D11Texture2D*			ms_pDoFNear;
		static ID3D11RenderTargetView*	ms_pDoFNearRTV;
		static ID3D11ShaderResourceView* ms_pDoFNearSRV;

#ifdef ENABLE_GODRAYS
		static ID3D11Texture2D*			ms_pGodRaysRT;
		static ID3D11RenderTargetView*	ms_pGodRaysRTV;
		static ID3D11ShaderResourceView* ms_pGodRaysSRV;
#endif

#endif

		// Matrix stack
		static CMatrixStack*			ms_pMatrixStack;

		// Viewport
		static D3D11_VIEWPORT			ms_Viewport;

		static DWORD					ms_faceCount;

		static Matrix					ms_matScreen0;
		static Matrix					ms_matScreen1;
		static Matrix					ms_matScreen2;

		static Vector3					ms_vtPickRayOrig;
		static Vector3					ms_vtPickRayDir;

		static float					ms_fFieldOfView;
		static float					ms_fAspect;
		static float					ms_fNearY;
		static float					ms_fFarY;

		// Screen Effect - Waving, Flashing and so on..
		static DWORD					ms_dwWavingEndTime;
		static int						ms_iWavingPower;
		static DWORD					ms_dwFlashingEndTime;
		static Color					ms_FlashingColor;

 		static CRay						ms_Ray;

		static bool						ms_bSupportDXT;
		static bool						ms_isLowTextureMemory;
		static bool						ms_isHighTextureMemory;
		static UINT						ms_uTextureMipSkip;

		enum
		{
			PDT_VERTEX_NUM = 256,// was 16
			PDT_VERTEXBUFFER_NUM = 100,
		};

#ifdef ENABLE_FIX_MOBS_LAG
		static ID3D11Buffer* m_tinyPdtVertexBuffer;
		static ID3D11Buffer* m_smallPdtVertexBuffer;
		static ID3D11Buffer* m_mediumPdtVertexBuffer;
		static ID3D11Buffer* m_largePdtVertexBuffer;
		static ID3D11Buffer* m_xlargePdtVertexBuffer;
#else
		static ID3D11Buffer*	ms_alpd3dPDTVB[PDT_VERTEXBUFFER_NUM];
#endif
		static ID3D11Buffer*	ms_alpd3dDefIB[DEFAULT_IB_NUM];
};
