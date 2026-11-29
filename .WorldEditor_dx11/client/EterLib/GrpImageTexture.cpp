#include "StdAfx.h"
#include "../eterBase/MappedFile.h"
#include "../eterPack/EterPackManager.h"
#include "../eterImageLib/TGAImage.h"
#include "GrpImageTexture.h"
#include "ShaderManager.h"
#include "Dx11PassProfiler.h"
#include "JpegFile.h"
#include <vector>
#include <new>
#include <string>
#include <cstring>
#include <unordered_set>
#include <wincodec.h>
#if defined(ENABLE_TEXTURE_CACHE) && defined(ENABLE_PERF_TEXTURE_CACHE_WIRE) && ENABLE_PERF_TEXTURE_CACHE_WIRE
#include "ResourceManager.h"
#include "TextureCache.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfResourceWorkingSet.h"
#endif
#endif
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#pragma comment(lib, "windowscodecs.lib")

// Log missing pack files once — CreateDeviceObjects is retried every frame for failed icons.
static std::unordered_set<std::string>& MissingPackLogCache()
{
	static std::unordered_set<std::string> s_missing;
	return s_missing;
}

static void TracePackGetFailedOnce(const std::string& fileName)
{
	auto& cache = MissingPackLogCache();
	if (cache.insert(fileName).second)
		TraceError("CGraphicImageTexture::CreateDeviceObjects: pack Get failed (%s) [once]", fileName.c_str());
}

// Helper to check if file extension matches
static bool HasExtension(const char* fileName, const char* ext)
{
	if (!fileName || !ext) return false;
	size_t fileLen = strlen(fileName);
	size_t extLen = strlen(ext);
	if (fileLen < extLen) return false;
	return _stricmp(fileName + fileLen - extLen, ext) == 0;
}

static bool IsPngMemory(const BYTE* bytes, UINT bufSize)
{
	return bytes && bufSize >= 8 &&
		bytes[0] == 0x89 && bytes[1] == 0x50 && bytes[2] == 0x4E && bytes[3] == 0x47;
}

static bool IsJpegMemory(const BYTE* bytes, UINT bufSize)
{
	return bytes && bufSize >= 3 &&
		bytes[0] == 0xFF && bytes[1] == 0xD8 && bytes[2] == 0xFF;
}

static bool IsValidTgaHeader(const BYTE* bytes, UINT bufSize)
{
	if (!bytes || bufSize < 18)
		return false;
	if (IsPngMemory(bytes, bufSize) || IsJpegMemory(bytes, bufSize))
		return false;

	const BYTE palType = bytes[1];
	const BYTE imgType = bytes[2];
	if (palType > 1)
		return false;
	if (imgType != 1 && imgType != 2 && imgType != 3 &&
		imgType != 9 && imgType != 10 && imgType != 11)
		return false;

	WORD tgaW = 0, tgaH = 0;
	memcpy(&tgaW, bytes + 12, sizeof(WORD));
	memcpy(&tgaH, bytes + 14, sizeof(WORD));
	const BYTE colorBits = bytes[16];
	if (tgaW < 1 || tgaH < 1 || tgaW > 4096 || tgaH > 4096)
		return false;
	if (colorBits != 8 && colorBits != 16 && colorBits != 24 && colorBits != 32)
		return false;
	return true;
}

static bool LoadJPEGFromMemory(const BYTE* data, UINT dataSize, std::vector<BYTE>& pixels, UINT& width, UINT& height)
{
	int w = 0, h = 0, channels = 0;
	unsigned char* loaded = stbi_load_from_memory(data, (int)dataSize, &w, &h, &channels, 4);

	if (!loaded)
		return false;

	if (w <= 0 || h <= 0 || w > 4096 || h > 4096)
	{
		stbi_image_free(loaded);
		return false;
	}

	const UINT pixCount = (UINT)w * (UINT)h;
	if (pixCount > (16u * 1024u * 1024u))
	{
		stbi_image_free(loaded);
		return false;
	}

	width = (UINT)w;
	height = (UINT)h;

	try
	{
		pixels.resize((size_t)pixCount * 4);
	}
	catch (const std::bad_alloc&)
	{
		stbi_image_free(loaded);
		return false;
	}

	for (UINT i = 0; i < pixCount; ++i)
	{
		const BYTE* pSrc = loaded + i * 4;
		BYTE* pDest = pixels.data() + i * 4;
		pDest[0] = pSrc[2];
		pDest[1] = pSrc[1];
		pDest[2] = pSrc[0];
		pDest[3] = pSrc[3];
	}

	stbi_image_free(loaded);
	return true;
}

// ---------------------------------------------------------------------------
// TGA / PNG / JPG were uploaded with ONE mip level. Minified world textures
// (SpeedTree branch/leaf atlases, props) then sampled full-res at distance:
// shimmering + cache-thrashing (trees ~1.8 ms GPU on Low for 64K tris).
// Build the chain on the CPU at load (thread-safe CreateTexture2D initData),
// 2x2 box filter; cutout textures keep their alpha-test coverage per mip so
// distant leaves do not thin out. UI art (drawn 1:1) keeps a single level.
// ---------------------------------------------------------------------------
static bool TextureWantsMips(const char* fileName, UINT w, UINT h)
{
	if (w < 32 || h < 32)
		return false;
	if (!fileName || !*fileName)
		return false;
	std::string s(fileName);
	for (size_t i = 0; i < s.size(); ++i)
	{
		char c = s[i];
		if (c == '\\') c = '/';
		if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
		s[i] = c;
	}
	static const char* kNoMip[] = { "/ui/", "ui/", "/icon", "icon/", "locale/", "/interface", "/textures/ui", "cursor", "/emoji", "/flag", "/mark" };
	for (size_t k = 0; k < sizeof(kNoMip) / sizeof(kNoMip[0]); ++k)
	{
		if (s.find(kNoMip[k]) != std::string::npos)
			return false;
	}
	return true;
}

static float MipAlphaCoverage(const BYTE* p, UINT w, UINT h, float scale, BYTE ref)
{
	const size_t n = (size_t)w * h;
	size_t cnt = 0;
	for (size_t i = 0; i < n; ++i)
	{
		float a = p[i * 4 + 3] * scale;
		if (a > (float)ref)
			++cnt;
	}
	return n ? (float)cnt / (float)n : 0.0f;
}

// Returns the number of levels; init[0] points at src (no copy).
static UINT BuildMipChainBGRA(const BYTE* src, UINT w, UINT h,
	std::vector<std::vector<BYTE> >& store, std::vector<D3D11_SUBRESOURCE_DATA>& init)
{
	store.clear();
	init.clear();
	D3D11_SUBRESOURCE_DATA d0 = {};
	d0.pSysMem = src;
	d0.SysMemPitch = w * 4;
	init.push_back(d0);

	// Cutout detection: a real share of both transparent and opaque texels.
	const BYTE kRef = 64; // ~0.25, close to the leaf/prop alpha-test refs
	size_t nLow = 0, nHigh = 0;
	const size_t n0 = (size_t)w * h;
	for (size_t i = 0; i < n0; i += 7)
	{
		const BYTE a = src[i * 4 + 3];
		if (a <= kRef) ++nLow; else ++nHigh;
	}
	const size_t nTot = nLow + nHigh;
	const bool bCutout = nTot && nLow * 20 > nTot && nHigh * 20 > nTot;
	const float cov0 = bCutout ? MipAlphaCoverage(src, w, h, 1.0f, kRef) : 0.0f;

	store.reserve(14);
	const BYTE* prev = src;
	UINT pw = w, ph = h;
	while (pw > 1 || ph > 1)
	{
		const UINT nw = (pw > 1) ? pw / 2 : 1;
		const UINT nh = (ph > 1) ? ph / 2 : 1;
		store.push_back(std::vector<BYTE>((size_t)nw * nh * 4));
		BYTE* dst = store.back().data();
		for (UINT y = 0; y < nh; ++y)
		{
			const UINT y0 = (y * 2 < ph) ? y * 2 : ph - 1;
			const UINT y1 = (y * 2 + 1 < ph) ? y * 2 + 1 : y0;
			for (UINT x = 0; x < nw; ++x)
			{
				const UINT x0 = (x * 2 < pw) ? x * 2 : pw - 1;
				const UINT x1 = (x * 2 + 1 < pw) ? x * 2 + 1 : x0;
				const BYTE* a = prev + ((size_t)y0 * pw + x0) * 4;
				const BYTE* b = prev + ((size_t)y0 * pw + x1) * 4;
				const BYTE* c = prev + ((size_t)y1 * pw + x0) * 4;
				const BYTE* d = prev + ((size_t)y1 * pw + x1) * 4;
				BYTE* o = dst + ((size_t)y * nw + x) * 4;
				for (int ch = 0; ch < 4; ++ch)
					o[ch] = (BYTE)((a[ch] + b[ch] + c[ch] + d[ch] + 2) >> 2);
			}
		}
		if (bCutout && cov0 > 0.0f)
		{
			// Scale alpha so the share of texels passing the test matches mip 0.
			float lo = 0.1f, hi = 4.0f;
			for (int it = 0; it < 10; ++it)
			{
				const float mid = 0.5f * (lo + hi);
				if (MipAlphaCoverage(dst, nw, nh, mid, kRef) < cov0)
					lo = mid;
				else
					hi = mid;
			}
			const float s = 0.5f * (lo + hi);
			const size_t nn = (size_t)nw * nh;
			for (size_t i = 0; i < nn; ++i)
			{
				const float a = dst[i * 4 + 3] * s;
				dst[i * 4 + 3] = (BYTE)(a > 255.0f ? 255.0f : a);
			}
		}
		D3D11_SUBRESOURCE_DATA di = {};
		di.pSysMem = dst;
		di.SysMemPitch = nw * 4;
		init.push_back(di);
		prev = dst;
		pw = nw;
		ph = nh;
	}
	return (UINT)init.size();
}

// Helper function to get bytes per pixel for a format
static UINT GetBytesPerPixel(DXGI_FORMAT format)
{
	switch (format)
	{
	case DXGI_FORMAT_R32G32B32A32_FLOAT:	return 16;
	case DXGI_FORMAT_R16G16B16A16_FLOAT:	return 8;
	case DXGI_FORMAT_R8G8B8A8_UNORM:
	case DXGI_FORMAT_B8G8R8A8_UNORM:
	case DXGI_FORMAT_B8G8R8X8_UNORM:		return 4;
	case DXGI_FORMAT_B5G6R5_UNORM:
	case DXGI_FORMAT_B5G5R5A1_UNORM:
	case DXGI_FORMAT_B4G4R4A4_UNORM:
	case DXGI_FORMAT_R8G8_UNORM:			return 2;
	case DXGI_FORMAT_R8_UNORM:
	case DXGI_FORMAT_A8_UNORM:				return 1;
	default:								return 4;
	}
}

#pragma pack(push, 1)
struct DDS_PIXELFORMAT_DX11
{
	DWORD size;
	DWORD flags;
	DWORD fourCC;
	DWORD RGBBitCount;
	DWORD RBitMask;
	DWORD GBitMask;
	DWORD BBitMask;
	DWORD ABitMask;
};

struct DDS_HEADER_DX11
{
	DWORD size;
	DWORD flags;
	DWORD height;
	DWORD width;
	DWORD pitchOrLinearSize;
	DWORD depth;
	DWORD mipMapCount;
	DWORD reserved1[11];
	DDS_PIXELFORMAT_DX11 ddspf;
	DWORD caps;
	DWORD caps2;
	DWORD caps3;
	DWORD caps4;
	DWORD reserved2;
};

struct DDS_HEADER_DXT10_DX11
{
	DXGI_FORMAT dxgiFormat;
	UINT resourceDimension;
	UINT miscFlag;
	UINT arraySize;
	UINT miscFlags2;
};
#pragma pack(pop)

static_assert(sizeof(DDS_HEADER_DX11) == 124, "DDS_HEADER must be 124 bytes");
static_assert(sizeof(DDS_PIXELFORMAT_DX11) == 32, "DDS_PIXELFORMAT must be 32 bytes");

#ifndef MAKEFOURCC
#define MAKEFOURCC(ch0, ch1, ch2, ch3) \
	((DWORD)(BYTE)(ch0) | ((DWORD)(BYTE)(ch1) << 8) | \
	((DWORD)(BYTE)(ch2) << 16) | ((DWORD)(BYTE)(ch3) << 24))
#endif

#define DDS_MAGIC_DX11		0x20534444
#define DDS_FOURCC_DX11		0x00000004
#define DDS_RGB_DX11		0x00000040
#define DDS_LUMINANCE_DX11	0x00020000
#define DDS_ALPHA_DX11		0x00000002
#define DDS_CUBEMAP_DX11	0x00000200
#define DDS_DIMENSION_TEXTURE2D	3

#define IS_DDS_MASK(ddpf, r, g, b, a) \
	((ddpf).RBitMask == (r) && (ddpf).GBitMask == (g) && (ddpf).BBitMask == (b) && (ddpf).ABitMask == (a))

enum EDDSConvert
{
	DDS_CONV_NONE = 0,
	DDS_CONV_B8G8R8,
	DDS_CONV_A8L8,
};

static DXGI_FORMAT GetDXGIFormatFromDDS(const DDS_PIXELFORMAT_DX11& ddpf, EDDSConvert& convert)
{
	convert = DDS_CONV_NONE;

	if ((ddpf.flags & DDS_FOURCC_DX11) || ddpf.fourCC != 0)
	{
		switch (ddpf.fourCC)
		{
		case MAKEFOURCC('D', 'X', 'T', '1'): return DXGI_FORMAT_BC1_UNORM;
		case MAKEFOURCC('D', 'X', 'T', '2'):
		case MAKEFOURCC('D', 'X', 'T', '3'): return DXGI_FORMAT_BC2_UNORM;
		case MAKEFOURCC('D', 'X', 'T', '4'):
		case MAKEFOURCC('D', 'X', 'T', '5'): return DXGI_FORMAT_BC3_UNORM;
		case MAKEFOURCC('A', 'T', 'I', '1'):
		case MAKEFOURCC('B', 'C', '4', 'U'): return DXGI_FORMAT_BC4_UNORM;
		case MAKEFOURCC('B', 'C', '4', 'S'): return DXGI_FORMAT_BC4_SNORM;
		case MAKEFOURCC('A', 'T', 'I', '2'):
		case MAKEFOURCC('B', 'C', '5', 'U'): return DXGI_FORMAT_BC5_UNORM;
		case MAKEFOURCC('B', 'C', '5', 'S'): return DXGI_FORMAT_BC5_SNORM;
		case 36:  return DXGI_FORMAT_R16G16B16A16_UNORM;
		case 111: return DXGI_FORMAT_R16_FLOAT;
		case 112: return DXGI_FORMAT_R16G16_FLOAT;
		case 113: return DXGI_FORMAT_R16G16B16A16_FLOAT;
		case 114: return DXGI_FORMAT_R32_FLOAT;
		case 115: return DXGI_FORMAT_R32G32_FLOAT;
		case 116: return DXGI_FORMAT_R32G32B32A32_FLOAT;
		default:
			break;
		}
	}

	if (ddpf.flags & DDS_RGB_DX11)
	{
		switch (ddpf.RGBBitCount)
		{
		case 32:
			if (IS_DDS_MASK(ddpf, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000))
				return DXGI_FORMAT_B8G8R8A8_UNORM;
			if (IS_DDS_MASK(ddpf, 0x00ff0000, 0x0000ff00, 0x000000ff, 0x00000000))
				return DXGI_FORMAT_B8G8R8X8_UNORM;
			if (IS_DDS_MASK(ddpf, 0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000))
				return DXGI_FORMAT_R8G8B8A8_UNORM;
			if (IS_DDS_MASK(ddpf, 0x000000ff, 0x0000ff00, 0x00ff0000, 0x00000000))
				return DXGI_FORMAT_R8G8B8A8_UNORM;
			if (IS_DDS_MASK(ddpf, 0x0000ffff, 0xffff0000, 0x00000000, 0x00000000))
				return DXGI_FORMAT_R16G16_UNORM;
			if (IS_DDS_MASK(ddpf, 0xffffffff, 0x00000000, 0x00000000, 0x00000000))
				return DXGI_FORMAT_R32_FLOAT;
			return DXGI_FORMAT_B8G8R8A8_UNORM;
		case 24:
			if (IS_DDS_MASK(ddpf, 0x00ff0000, 0x0000ff00, 0x000000ff, 0x00000000) ||
				IS_DDS_MASK(ddpf, 0x00ff0000, 0x0000ff00, 0x000000ff, 0))
			{
				convert = DDS_CONV_B8G8R8;
				return DXGI_FORMAT_B8G8R8A8_UNORM;
			}
			break;
		case 16:
			if (IS_DDS_MASK(ddpf, 0xf800, 0x07e0, 0x001f, 0x0000))
				return DXGI_FORMAT_B5G6R5_UNORM;
			if (IS_DDS_MASK(ddpf, 0x7c00, 0x03e0, 0x001f, 0x8000))
				return DXGI_FORMAT_B5G5R5A1_UNORM;
			if (IS_DDS_MASK(ddpf, 0x7c00, 0x03e0, 0x001f, 0x0000))
				return DXGI_FORMAT_B5G5R5A1_UNORM;
			if (IS_DDS_MASK(ddpf, 0x0f00, 0x00f0, 0x000f, 0xf000))
				return DXGI_FORMAT_B4G4R4A4_UNORM;
			if (IS_DDS_MASK(ddpf, 0x0f00, 0x00f0, 0x000f, 0x0000))
				return DXGI_FORMAT_B4G4R4A4_UNORM;
			break;
		}
	}
	else if (ddpf.flags & DDS_LUMINANCE_DX11)
	{
		if (ddpf.RGBBitCount == 8 && IS_DDS_MASK(ddpf, 0xff, 0, 0, 0))
			return DXGI_FORMAT_R8_UNORM;
		if (ddpf.RGBBitCount == 16 && IS_DDS_MASK(ddpf, 0xffff, 0, 0, 0))
			return DXGI_FORMAT_R16_UNORM;
		if (ddpf.RGBBitCount == 16 && IS_DDS_MASK(ddpf, 0x00ff, 0, 0, 0xff00))
		{
			convert = DDS_CONV_A8L8;
			return DXGI_FORMAT_B8G8R8A8_UNORM;
		}
	}
	else if (ddpf.flags & DDS_ALPHA_DX11)
	{
		if (ddpf.RGBBitCount == 8)
			return DXGI_FORMAT_A8_UNORM;
	}

	return DXGI_FORMAT_UNKNOWN;
}

static bool GetDDSSurfaceInfo(UINT width, UINT height, DXGI_FORMAT format, EDDSConvert convert,
	UINT srcBppFallback, UINT& numBytes, UINT& rowBytes, UINT& numRows)
{
	if (convert == DDS_CONV_B8G8R8)
	{
		rowBytes = width * 3;
		numRows = height;
		numBytes = rowBytes * numRows;
		return true;
	}
	if (convert == DDS_CONV_A8L8)
	{
		rowBytes = width * 2;
		numRows = height;
		numBytes = rowBytes * numRows;
		return true;
	}

	UINT blockSize = 0;
	switch (format)
	{
	case DXGI_FORMAT_BC1_UNORM:
	case DXGI_FORMAT_BC1_UNORM_SRGB:
	case DXGI_FORMAT_BC4_UNORM:
	case DXGI_FORMAT_BC4_SNORM:
		blockSize = 8;
		break;
	case DXGI_FORMAT_BC2_UNORM:
	case DXGI_FORMAT_BC2_UNORM_SRGB:
	case DXGI_FORMAT_BC3_UNORM:
	case DXGI_FORMAT_BC3_UNORM_SRGB:
	case DXGI_FORMAT_BC5_UNORM:
	case DXGI_FORMAT_BC5_SNORM:
	case DXGI_FORMAT_BC6H_UF16:
	case DXGI_FORMAT_BC6H_SF16:
	case DXGI_FORMAT_BC7_UNORM:
	case DXGI_FORMAT_BC7_UNORM_SRGB:
		blockSize = 16;
		break;
	default:
		break;
	}

	if (blockSize)
	{
		UINT blocksWide = max(1u, (width + 3) / 4);
		UINT blocksHigh = max(1u, (height + 3) / 4);
		rowBytes = blocksWide * blockSize;
		numRows = blocksHigh;
		numBytes = rowBytes * blocksHigh;
		return true;
	}

	UINT bpp = GetBytesPerPixel(format);
	if (bpp == 4 && format != DXGI_FORMAT_R8G8B8A8_UNORM &&
		format != DXGI_FORMAT_B8G8R8A8_UNORM &&
		format != DXGI_FORMAT_B8G8R8X8_UNORM)
	{
		switch (format)
		{
		case DXGI_FORMAT_R16G16_UNORM:
		case DXGI_FORMAT_R16G16_FLOAT:
			bpp = 4;
			break;
		case DXGI_FORMAT_R32_FLOAT:
			bpp = 4;
			break;
		case DXGI_FORMAT_R16G16B16A16_UNORM:
		case DXGI_FORMAT_R16G16B16A16_FLOAT:
			bpp = 8;
			break;
		case DXGI_FORMAT_R32G32_FLOAT:
			bpp = 8;
			break;
		case DXGI_FORMAT_R32G32B32A32_FLOAT:
			bpp = 16;
			break;
		case DXGI_FORMAT_R16_FLOAT:
		case DXGI_FORMAT_R16_UNORM:
			bpp = 2;
			break;
		default:
			if (srcBppFallback)
				bpp = (srcBppFallback + 7) / 8;
			break;
		}
	}

	if (!bpp)
		return false;

	rowBytes = width * bpp;
	numRows = height;
	numBytes = rowBytes * height;
	return true;
}

static bool ConvertDDSMipToBGRA(EDDSConvert convert, UINT width, UINT height,
	const BYTE* src, UINT srcRowBytes, std::vector<BYTE>& dst, UINT& dstPitch)
{
	dstPitch = width * 4;
	dst.resize(dstPitch * height);

	if (convert == DDS_CONV_B8G8R8)
	{
		for (UINT y = 0; y < height; ++y)
		{
			const BYTE* s = src + y * srcRowBytes;
			BYTE* d = dst.data() + y * dstPitch;
			for (UINT x = 0; x < width; ++x)
			{
				d[0] = s[0];
				d[1] = s[1];
				d[2] = s[2];
				d[3] = 255;
				s += 3;
				d += 4;
			}
		}
		return true;
	}

	if (convert == DDS_CONV_A8L8)
	{
		for (UINT y = 0; y < height; ++y)
		{
			const BYTE* s = src + y * srcRowBytes;
			BYTE* d = dst.data() + y * dstPitch;
			for (UINT x = 0; x < width; ++x)
			{
				BYTE l = s[0];
				BYTE a = s[1];
				d[0] = l;
				d[1] = l;
				d[2] = l;
				d[3] = a;
				s += 2;
				d += 4;
			}
		}
		return true;
	}

	return false;
}

static bool CreateD3D11Texture2DInit(ID3D11Device* device, UINT width, UINT height, UINT mipLevels,
	DXGI_FORMAT format, const D3D11_SUBRESOURCE_DATA* initData, ID3D11Texture2D** ppTexture)
{
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = mipLevels;
	desc.ArraySize = 1;
	desc.Format = format;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	HRESULT hr = device->CreateTexture2D(&desc, initData, ppTexture);
	return SUCCEEDED(hr);
}

// Skip mip bias for UI/icons/fonts and tiny textures so Low quality stays sharp on HUD.
static bool IsExemptFromTextureMipSkip(const char* fileName, UINT width, UINT height)
{
	if (width > 0 && height > 0 && width <= 256 && height <= 256)
		return true;
	if (!fileName || !fileName[0])
		return false;
	char lower[512];
	size_t n = 0;
	for (; fileName[n] && n < sizeof(lower) - 1; ++n)
	{
		char c = fileName[n];
		if (c >= 'A' && c <= 'Z')
			c = (char)(c - 'A' + 'a');
		if (c == '\\')
			c = '/';
		lower[n] = c;
	}
	lower[n] = 0;
	// UI / icons stay full-res. Character & item skins too — TEXTURE_QUALITY
	// mip-skip is meant for world/terrain splat cost, not the player looking blocky.
	return (strstr(lower, "/ui/") != nullptr
		|| strstr(lower, "\\ui\\") != nullptr
		|| strstr(lower, "/icon/") != nullptr
		|| strstr(lower, "/font") != nullptr
		|| strstr(lower, "cursor") != nullptr
		|| strstr(lower, "minimap") != nullptr
		|| strstr(lower, "/pc/") != nullptr
		|| strstr(lower, "/pc2/") != nullptr
		|| strstr(lower, "/pc3/") != nullptr
		|| strstr(lower, "/monster/") != nullptr
		|| strstr(lower, "/item/") != nullptr
		|| strstr(lower, "/npc/") != nullptr
		|| strstr(lower, "/guild/") != nullptr);
}

bool CGraphicImageTexture::MipSkipWouldChange(UINT bufSize, const void* c_pvBuf, const char* fileName) const
{
	if (!c_pvBuf || bufSize < 4 + sizeof(DDS_HEADER_DX11))
		return false;
	const BYTE* data = static_cast<const BYTE*>(c_pvBuf);
	if (*reinterpret_cast<const DWORD*>(data) != DDS_MAGIC_DX11)
		return false;

	const DDS_HEADER_DX11* hdr = reinterpret_cast<const DDS_HEADER_DX11*>(data + 4);
	if (hdr->width == 0 || hdr->height == 0)
		return false;
	if (IsExemptFromTextureMipSkip(fileName, hdr->width, hdr->height))
		return false;

	const UINT mipCount = hdr->mipMapCount ? hdr->mipMapCount : 1;
	return mipCount > 1;
}

static bool LoadDDSToD3D11(ID3D11Device* device, const BYTE* data, UINT dataSize, UINT skipMipsReq,
	ID3D11Texture2D** ppTexture, UINT* pWidth, UINT* pHeight, DXGI_FORMAT* pFormat, const char* fileName)
{
	if (!device || !data || dataSize < 4 + sizeof(DDS_HEADER_DX11))
		return false;
	if (*reinterpret_cast<const DWORD*>(data) != DDS_MAGIC_DX11)
		return false;

	const DDS_HEADER_DX11* hdr = reinterpret_cast<const DDS_HEADER_DX11*>(data + 4);
	if (hdr->size != sizeof(DDS_HEADER_DX11) && hdr->size != 0)
	{
		TraceError("LoadDDSToD3D11: invalid DDS header for %s (hdr=%u pf=%u)", fileName, hdr->size, hdr->ddspf.size);
		return false;
	}

	if (hdr->caps2 & DDS_CUBEMAP_DX11)
	{
		TraceError("LoadDDSToD3D11: cubemap not supported (%s)", fileName);
		return false;
	}

	const BYTE* bitData = data + 4 + sizeof(DDS_HEADER_DX11);
	UINT bitSize = dataSize - 4 - sizeof(DDS_HEADER_DX11);

	EDDSConvert convert = DDS_CONV_NONE;
	DXGI_FORMAT format = DXGI_FORMAT_UNKNOWN;

	if ((hdr->ddspf.flags & DDS_FOURCC_DX11) && hdr->ddspf.fourCC == MAKEFOURCC('D', 'X', '1', '0'))
	{
		if (bitSize < sizeof(DDS_HEADER_DXT10_DX11))
			return false;
		const DDS_HEADER_DXT10_DX11* ext = reinterpret_cast<const DDS_HEADER_DXT10_DX11*>(bitData);
		bitData += sizeof(DDS_HEADER_DXT10_DX11);
		bitSize -= sizeof(DDS_HEADER_DXT10_DX11);
		if (ext->resourceDimension != DDS_DIMENSION_TEXTURE2D || ext->arraySize != 1)
		{
			TraceError("LoadDDSToD3D11: DX10 resource not 2D array=1 (%s)", fileName);
			return false;
		}
		format = ext->dxgiFormat;
	}
	else
	{
		format = GetDXGIFormatFromDDS(hdr->ddspf, convert);
	}

	if (format == DXGI_FORMAT_UNKNOWN)
	{
		TraceError("LoadDDSToD3D11: unsupported pixel format flags=0x%X fourCC=0x%08X bits=%u (%s)",
			hdr->ddspf.flags, hdr->ddspf.fourCC, hdr->ddspf.RGBBitCount, fileName);
		return false;
	}

	UINT width = hdr->width;
	UINT height = hdr->height;
	if (width == 0 || height == 0 || width > 16384 || height > 16384)
		return false;

	UINT mipCount = hdr->mipMapCount ? hdr->mipMapCount : 1;
	if (mipCount > 16)
		mipCount = 16;

	UINT skipMips = skipMipsReq;
	if (IsExemptFromTextureMipSkip(fileName, hdr->width, hdr->height))
		skipMips = 0;
	if (skipMips >= mipCount)
		skipMips = (mipCount > 1) ? (mipCount - 1) : 0;
	if (skipMips > 0)
	{
		width = max(1u, width >> skipMips);
		height = max(1u, height >> skipMips);
		mipCount -= skipMips;
	}

	std::vector<D3D11_SUBRESOURCE_DATA> initData(mipCount);
	std::vector<std::vector<BYTE> > converted(mipCount);

	const BYTE* src = bitData;
	UINT remaining = bitSize;
	UINT srcW = hdr->width;
	UINT srcH = hdr->height;

	for (UINT mip = 0; mip < skipMips + mipCount; ++mip)
	{
		UINT numBytes = 0, rowBytes = 0, numRows = 0;
		if (!GetDDSSurfaceInfo(srcW, srcH, format, convert, hdr->ddspf.RGBBitCount, numBytes, rowBytes, numRows))
			return false;
		if (remaining < numBytes)
		{
			if (mip <= skipMips)
			{
				TraceError("LoadDDSToD3D11: truncated mip %u for %s (need %u have %u)", mip, fileName, numBytes, remaining);
				return false;
			}
			mipCount = mip - skipMips;
			initData.resize(mipCount);
			break;
		}

		if (mip >= skipMips)
		{
			UINT dstIndex = mip - skipMips;
			if (convert != DDS_CONV_NONE)
			{
				UINT dstPitch = 0;
				if (!ConvertDDSMipToBGRA(convert, srcW, srcH, src, rowBytes, converted[dstIndex], dstPitch))
					return false;
				initData[dstIndex].pSysMem = converted[dstIndex].data();
				initData[dstIndex].SysMemPitch = dstPitch;
				initData[dstIndex].SysMemSlicePitch = 0;
			}
			else
			{
				initData[dstIndex].pSysMem = src;
				initData[dstIndex].SysMemPitch = rowBytes;
				initData[dstIndex].SysMemSlicePitch = 0;
			}
		}

		src += numBytes;
		remaining -= numBytes;
		srcW = max(1u, srcW >> 1);
		srcH = max(1u, srcH >> 1);
	}

	if (!CreateD3D11Texture2DInit(device, width, height, mipCount, format, initData.data(), ppTexture))
	{
		if (convert == DDS_CONV_NONE &&
			(format == DXGI_FORMAT_B5G5R5A1_UNORM ||
			 format == DXGI_FORMAT_B5G6R5_UNORM ||
			 format == DXGI_FORMAT_B4G4R4A4_UNORM))
		{
			std::vector<std::vector<BYTE> > bgra(mipCount);
			std::vector<D3D11_SUBRESOURCE_DATA> bgraInit(mipCount);
			src = bitData;
			srcW = hdr->width;
			srcH = hdr->height;
			UINT dstIndex = 0;
			for (UINT mip = 0; mip < skipMips + mipCount; ++mip)
			{
				UINT numBytes = 0, rowBytes = 0, numRows = 0;
				GetDDSSurfaceInfo(srcW, srcH, format, DDS_CONV_NONE, hdr->ddspf.RGBBitCount, numBytes, rowBytes, numRows);
				if (mip >= skipMips)
				{
					UINT w = srcW;
					UINT h = srcH;
					bgra[dstIndex].resize(w * h * 4);
					const WORD* pSrc = reinterpret_cast<const WORD*>(src);
					DWORD* pDst = reinterpret_cast<DWORD*>(bgra[dstIndex].data());
					for (UINT p = 0; p < w * h; ++p)
					{
						WORD s = pSrc[p];
						BYTE r, g, b, a;
						if (format == DXGI_FORMAT_B5G6R5_UNORM)
						{
							r = (BYTE)(((s >> 11) & 31) * 255 / 31);
							g = (BYTE)(((s >> 5) & 63) * 255 / 63);
							b = (BYTE)((s & 31) * 255 / 31);
							a = 255;
						}
						else if (format == DXGI_FORMAT_B4G4R4A4_UNORM)
						{
							a = (BYTE)(((s >> 12) & 15) * 255 / 15);
							r = (BYTE)(((s >> 8) & 15) * 255 / 15);
							g = (BYTE)(((s >> 4) & 15) * 255 / 15);
							b = (BYTE)((s & 15) * 255 / 15);
						}
						else
						{
							a = (s & 0x8000) ? 255 : 0;
							r = (BYTE)(((s >> 10) & 31) * 255 / 31);
							g = (BYTE)(((s >> 5) & 31) * 255 / 31);
							b = (BYTE)((s & 31) * 255 / 31);
						}
						pDst[p] = ((DWORD)a << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
					}
					bgraInit[dstIndex].pSysMem = bgra[dstIndex].data();
					bgraInit[dstIndex].SysMemPitch = w * 4;
					bgraInit[dstIndex].SysMemSlicePitch = 0;
					++dstIndex;
				}
				src += numBytes;
				srcW = max(1u, srcW >> 1);
				srcH = max(1u, srcH >> 1);
			}

			format = DXGI_FORMAT_B8G8R8A8_UNORM;
			if (!CreateD3D11Texture2DInit(device, width, height, mipCount, format, bgraInit.data(), ppTexture))
			{
				TraceError("LoadDDSToD3D11: CreateTexture2D failed for %s (%ux%u fmt=%d)", fileName, width, height, (int)format);
				return false;
			}
		}
		else
		{
			TraceError("LoadDDSToD3D11: CreateTexture2D failed for %s (%ux%u fmt=%d)", fileName, width, height, (int)format);
			return false;
		}
	}

	*pWidth = width;
	*pHeight = height;
	*pFormat = format;
	return true;
}

bool CGraphicImageTexture::Lock(int* pRetPitch, void** ppRetPixels, int level)
{
	if (!m_pTexture || !ms_pContext)
		return false;

	D3D11_TEXTURE2D_DESC texDesc;
	m_pTexture->GetDesc(&texDesc);
	if (texDesc.Format == DXGI_FORMAT_BC1_UNORM ||
		texDesc.Format == DXGI_FORMAT_BC2_UNORM ||
		texDesc.Format == DXGI_FORMAT_BC3_UNORM)
		return false;

	// Create a staging texture if not already created
	if (!m_pStagingTexture)
	{
		D3D11_TEXTURE2D_DESC desc;
		m_pTexture->GetDesc(&desc);

		D3D11_TEXTURE2D_DESC stagingDesc = desc;
		stagingDesc.Usage = D3D11_USAGE_STAGING;
		stagingDesc.BindFlags = 0;
		stagingDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ | D3D11_CPU_ACCESS_WRITE;
		stagingDesc.MiscFlags = 0;

		if (FAILED(ms_pDevice->CreateTexture2D(&stagingDesc, nullptr, &m_pStagingTexture)))
			return false;

		if (SHADERMANAGER.IsInitialized())
			SHADERMANAGER.UnbindPixelShaderResources();

		ms_pContext->CopyResource(m_pStagingTexture, m_pTexture);
	}

	D3D11_MAPPED_SUBRESOURCE mapped;
	if (FAILED(ms_pContext->Map(m_pStagingTexture, level, D3D11_MAP_READ_WRITE, 0, &mapped)))
		return false;

	*pRetPitch = mapped.RowPitch;
	*ppRetPixels = mapped.pData;
	return true;
}

void CGraphicImageTexture::Unlock(int level)
{
	if (!m_pStagingTexture || !ms_pContext)
		return;

	ms_pContext->Unmap(m_pStagingTexture, level);

	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.UnbindPixelShaderResources();

	ms_pContext->CopyResource(m_pTexture, m_pStagingTexture);
}

void CGraphicImageTexture::Initialize()
{
	CGraphicTexture::Initialize();

	m_stFileName = "";
	m_dxgiFmt = DXGI_FORMAT_UNKNOWN;
	m_dwFilter = 0;
	m_pStagingTexture = nullptr;
}

void CGraphicImageTexture::Destroy()
{
	if (m_pStagingTexture)
	{
		m_pStagingTexture->Release();
		m_pStagingTexture = nullptr;
	}

	CGraphicTexture::Destroy();
	Initialize();
}

bool CGraphicImageTexture::CreateDeviceObjects()
{
	if (!ms_pDevice)
	{
		TraceError("CGraphicImageTexture::CreateDeviceObjects: no D3D device (%s)", m_stFileName.c_str());
		return false;
	}
	if (m_pTexture && m_pSRV)
		return true;

	// Stale GPU pointers after device recreate / failed SRV — drop and rebuild.
	if (m_pTexture || m_pSRV)
		DestroyDeviceObjects();

	if (m_stFileName.empty())
	{
		if (m_width == 0 || m_height == 0)
		{
			TraceError("CGraphicImageTexture::CreateDeviceObjects: empty filename and size (%ux%u)", m_width, m_height);
			return false;
		}

		D3D11_TEXTURE2D_DESC desc = {};
		desc.Width = m_width;
		desc.Height = m_height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = m_dxgiFmt;
		desc.SampleDesc.Count = 1;
		desc.SampleDesc.Quality = 0;
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		desc.CPUAccessFlags = 0;
		desc.MiscFlags = 0;

		UINT pixelSize = 4;  // Assuming 4 bytes per pixel (BGRA/RGBA)
		UINT rowPitch = m_width * pixelSize;
		UINT totalSize = rowPitch * m_height;
		std::vector<BYTE> initData(totalSize, 0);  // All zeros = transparent black

		D3D11_SUBRESOURCE_DATA subresourceData = {};
		subresourceData.pSysMem = initData.data();
		subresourceData.SysMemPitch = rowPitch;
		subresourceData.SysMemSlicePitch = 0;

		if (FAILED(ms_pDevice->CreateTexture2D(&desc, &subresourceData, &m_pTexture)))
			return false;

		if (!CreateShaderResourceView())
		{
			if (m_pTexture)
			{
				m_pTexture->Release();
				m_pTexture = nullptr;
			}
			return false;
		}
	}
	else
	{
		CMappedFile	mappedFile;
		LPCVOID		c_pvMap;

		if (!CEterPackManager::Instance().Get(mappedFile, m_stFileName.c_str(), &c_pvMap))
		{
			TracePackGetFailedOnce(m_stFileName);
			return false;
		}

		if (!CreateFromMemoryFile(mappedFile.Size(), c_pvMap, m_dxgiFmt, m_stFileName.c_str(), m_dwFilter))
		{
			TraceError("CGraphicImageTexture::CreateDeviceObjects: CreateFromMemoryFile failed (%s)", m_stFileName.c_str());
			return false;
		}
		return true;
	}

	m_bEmpty = false;
	return true;
}

bool CGraphicImageTexture::Create(UINT width, UINT height, DXGI_FORMAT dxgiFmt, DWORD dwFilter)
{
	assert(ms_pDevice != NULL);
	Destroy();

	m_width = width;
	m_height = height;
	m_dxgiFmt = dxgiFmt;
	m_dwFilter = dwFilter;

	return CreateDeviceObjects();
}

void CGraphicImageTexture::CreateFromTexturePointer(const CGraphicTexture* c_pSrcTexture)
{
	if (m_pTexture)
	{
		m_pTexture->Release();
		m_pTexture = nullptr;
	}
	if (m_pSRV)
	{
		m_pSRV->Release();
		m_pSRV = nullptr;
	}

	m_width = c_pSrcTexture->GetWidth();
	m_height = c_pSrcTexture->GetHeight();
	m_pTexture = c_pSrcTexture->GetTexture();
	m_pSRV = c_pSrcTexture->GetSRV();

	if (m_pTexture)
		m_pTexture->AddRef();
	if (m_pSRV)
		m_pSRV->AddRef();

	m_bEmpty = false;
}

static void ApplyColorKey(DWORD* pixelData, UINT width, UINT height)
{
	UINT pixelCount = width * height;
	for (UINT i = 0; i < pixelCount; ++i)
	{
		DWORD pixel = pixelData[i];
		BYTE b = pixel & 0xFF;
		BYTE g = (pixel >> 8) & 0xFF;
		BYTE r = (pixel >> 16) & 0xFF;
		BYTE a = (pixel >> 24) & 0xFF;

		// Skip fully transparent pixels - no processing needed
		if (a == 0)
			continue;

		bool isMagentaKey = (r >= 250) && (g <= 5) && (b >= 250);

		if (isMagentaKey)
		{
			// Make color key pixels fully transparent
			pixelData[i] = 0x00000000;  // Transparent black
		}
	}
}

bool CGraphicImageTexture::CreateDDSTexture(CDXTCImage& image, const BYTE* /*c_pbBuf*/)
{
	int mipmapCount = image.m_dwMipMapCount == 0 ? 1 : image.m_dwMipMapCount;

	DXGI_FORMAT format;
	bool isBlockCompressed = false;

	// DXT textures upload raw block data as BC1/BC2/BC3 — GPU decompresses natively.
	// No color key for DXT (legacy behaviour — DXT alpha is used directly).

	if (image.m_CompFormat == PF_DXT1)
	{
		format = DXGI_FORMAT_BC1_UNORM;
		isBlockCompressed = true;
	}
	else if (image.m_CompFormat == PF_DXT3)
	{
		format = DXGI_FORMAT_BC2_UNORM;
		isBlockCompressed = true;
	}
	else if (image.m_CompFormat == PF_DXT5)
	{
		format = DXGI_FORMAT_BC3_UNORM;
		isBlockCompressed = true;
	}
	else if (image.m_CompFormat == PF_ARGB)
	{
		// Uncompressed ARGB format
		format = DXGI_FORMAT_B8G8R8A8_UNORM;
	}
	else
	{
		TraceError("CreateDDSTexture: Unsupported format %d", image.m_CompFormat);
		return false;
	}

	UINT uTexBias = GetTextureMipSkip();
	if (IsExemptFromTextureMipSkip(m_stFileName.c_str(), image.m_nWidth, image.m_nHeight))
		uTexBias = 0;

	UINT uMinMipMapIndex = 0;
	UINT texWidth = image.m_nWidth;
	UINT texHeight = image.m_nHeight;
	UINT mipLevels = mipmapCount;

	if (uTexBias > 0)
	{
		if (mipmapCount > (int)uTexBias)
		{
			uMinMipMapIndex = uTexBias;
			texWidth >>= uTexBias;
			texHeight >>= uTexBias;
			mipLevels -= uTexBias;
		}
	}

	// Create texture
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = texWidth;
	desc.Height = texHeight;
	desc.MipLevels = mipLevels;
	desc.ArraySize = 1;
	desc.Format = format;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.CPUAccessFlags = 0;
	desc.MiscFlags = 0;

	// Prepare subresource data
	std::vector<D3D11_SUBRESOURCE_DATA> initData(mipLevels);
	std::vector<std::vector<BYTE>> mipData(mipLevels);

	for (UINT i = 0; i < mipLevels; ++i)
	{
		UINT mipWidth = max(1u, texWidth >> i);
		UINT mipHeight = max(1u, texHeight >> i);

		if (isBlockCompressed)
		{
			// Upload raw DXT block data directly — GPU decompresses BC1/BC2/BC3 natively.
			// BC1 (DXT1) block = 8 bytes, BC2 (DXT3) / BC3 (DXT5) block = 16 bytes.
			UINT blockSize = (format == DXGI_FORMAT_BC1_UNORM) ? 8 : 16;
			UINT blocksWide = max(1u, (mipWidth + 3) / 4);

			initData[i].pSysMem = image.m_pbCompBufferByLevels[i + uMinMipMapIndex];
			initData[i].SysMemPitch = blocksWide * blockSize;
			initData[i].SysMemSlicePitch = 0;
		}
		else
		{
			UINT srcBytesPerPixel = image.m_xddPixelFormat.dwRGBBitCount / 8;
			if (srcBytesPerPixel == 0) srcBytesPerPixel = 4; // Default to 32-bit

			UINT srcRowPitch = mipWidth * srcBytesPerPixel;
			UINT srcTotalSize = srcRowPitch * mipHeight;

			// Always output 32-bit BGRA regardless of source format
			UINT pixelCount = mipWidth * mipHeight;
			mipData[i].resize(pixelCount * 4);

			if (srcBytesPerPixel == 4)
			{
				// 32-bit source - copy directly
				image.Copy(i + uMinMipMapIndex, mipData[i].data(), pixelCount * 4);
			}
			else if (srcBytesPerPixel == 2)
			{
				std::vector<BYTE> srcData(srcTotalSize);
				image.Copy(i + uMinMipMapIndex, srcData.data(), srcTotalSize);

				WORD* pSrc = (WORD*)srcData.data();
				DWORD* pDst = (DWORD*)mipData[i].data();

				// Get color masks from the pixel format
				DWORD rMask = image.m_xddPixelFormat.dwRBitMask;
				DWORD gMask = image.m_xddPixelFormat.dwGBitMask;
				DWORD bMask = image.m_xddPixelFormat.dwBBitMask;
				DWORD aMask = image.m_xddPixelFormat.dwRGBAlphaBitMask;

				// Calculate shifts and scales for each channel
				int rShift = 0, gShift = 0, bShift = 0, aShift = 0;
				int rBits = 0, gBits = 0, bBits = 0, aBits = 0;

				for (int s = 0; s < 16; s++) {
					if (rMask & (1 << s)) { if (rBits == 0) rShift = s; rBits++; }
					if (gMask & (1 << s)) { if (gBits == 0) gShift = s; gBits++; }
					if (bMask & (1 << s)) { if (bBits == 0) bShift = s; bBits++; }
					if (aMask & (1 << s)) { if (aBits == 0) aShift = s; aBits++; }
				}

				for (UINT p = 0; p < pixelCount; p++)
				{
					WORD src = pSrc[p];

					// Extract channels
					BYTE r = rBits ? (BYTE)(((src & rMask) >> rShift) * 255 / ((1 << rBits) - 1)) : 0;
					BYTE g = gBits ? (BYTE)(((src & gMask) >> gShift) * 255 / ((1 << gBits) - 1)) : 0;
					BYTE b = bBits ? (BYTE)(((src & bMask) >> bShift) * 255 / ((1 << bBits) - 1)) : 0;
					BYTE a = aBits ? (BYTE)(((src & aMask) >> aShift) * 255 / ((1 << aBits) - 1)) : 255;

					// Output as BGRA (0xAARRGGBB in little-endian DWORD)
					pDst[p] = ((DWORD)a << 24) | ((DWORD)r << 16) | ((DWORD)g << 8) | (DWORD)b;
				}
			}
			else
			{
				// Other bit depths - just copy and hope for the best
				image.Copy(i + uMinMipMapIndex, mipData[i].data(), min(srcTotalSize, pixelCount * 4));
			}

			ApplyColorKey((DWORD*)mipData[i].data(), mipWidth, mipHeight);

			initData[i].pSysMem = mipData[i].data();
			initData[i].SysMemPitch = mipWidth * 4;  // Always 32-bit output
			initData[i].SysMemSlicePitch = 0;
		}
	}

	if (FAILED(ms_pDevice->CreateTexture2D(&desc, initData.data(), &m_pTexture)))
	{
		TraceError("CreateDDSTexture: Cannot create texture");
		return false;
	}

	if (!CreateShaderResourceView())
	{
		TraceError("CreateDDSTexture: CreateShaderResourceView failed (fmt=%d %ux%u mips=%u)", (int)format, texWidth, texHeight, mipLevels);
		m_pTexture->Release();
		m_pTexture = nullptr;
		return false;
	}

	m_width = texWidth;
	m_height = texHeight;
	m_Format = format;
	m_bEmpty = false;

	return true;
}

bool CGraphicImageTexture::CreateFromMemoryFile(UINT bufSize, const void* c_pvBuf, DXGI_FORMAT dxgiFmt, const char* fileName, DWORD dwFilter)
{
	const bool ok = CreateFromMemoryFileImpl(bufSize, c_pvBuf, dxgiFmt, fileName, dwFilter);
	if (ok && m_pSRV)
	{
		// Name the SRV after its file: render_draw_cost.txt groups GPU cost by texture.
		const char* name = (fileName && fileName[0]) ? fileName : m_stFileName.c_str();
		CDx11PassProfiler::SetDebugName(m_pSRV, name);
	}
	return ok;
}

bool CGraphicImageTexture::CreateFromMemoryFileImpl(UINT bufSize, const void* c_pvBuf, DXGI_FORMAT dxgiFmt, const char* fileName, DWORD dwFilter)
{
	// Validate device is available
	if (!ms_pDevice)
	{
		// Caller should defer (CGraphicImage::OnLoad) — avoid spam / permanent STATE_ERROR.
		return false;
	}

	HRESULT hrDeviceRemoved = ms_pDevice->GetDeviceRemovedReason();
	if (hrDeviceRemoved != S_OK)
	{
		// Decode the error reason for better diagnostics
		const char* reasonStr = "Unknown";
		switch (hrDeviceRemoved)
		{
		case DXGI_ERROR_DEVICE_HUNG: reasonStr = "DEVICE_HUNG - GPU took too long"; break;
		case DXGI_ERROR_DEVICE_REMOVED: reasonStr = "DEVICE_REMOVED - GPU disconnected"; break;
		case DXGI_ERROR_DEVICE_RESET: reasonStr = "DEVICE_RESET - Driver triggered reset"; break;
		case DXGI_ERROR_DRIVER_INTERNAL_ERROR: reasonStr = "DRIVER_INTERNAL_ERROR"; break;
		case DXGI_ERROR_INVALID_CALL: reasonStr = "INVALID_CALL"; break;
		}
		TraceError("CreateFromMemoryFile: Device was removed (reason: 0x%08X = %s) for %s", hrDeviceRemoved, reasonStr, fileName);
		return false;
	}

	if (!ms_pContext)
	{
		TraceError("CreateFromMemoryFile: D3D11 context not available for %s", fileName);
		return false;
	}

	// Soft-reset stale GPU objects (assert alone aborted Debug runs mid-upload).
	if (m_pTexture || m_pSRV)
		DestroyDeviceObjects();

	if (!fileName || !fileName[0])
		fileName = m_stFileName.c_str();
	if (!fileName)
		fileName = "";

	const BYTE* bytes = static_cast<const BYTE*>(c_pvBuf);

	if (bufSize >= 4 && *reinterpret_cast<const DWORD*>(bytes) == DDS_MAGIC_DX11)
	{
		// Prefer LoadDDSToD3D11: computes mip sizes from format.
		// Legacy CDXTCImage trusts DDS dwLinearSize/pitch flags which many Metin2
		// assets get wrong → CreateTexture2D succeeds but pixels are garbage
		// (static/noise/black). That path must NOT run first on DX11.
		ID3D11Texture2D* pTex = nullptr;
		UINT ddsW = 0, ddsH = 0;
		DXGI_FORMAT ddsFmt = DXGI_FORMAT_UNKNOWN;
		if (LoadDDSToD3D11(ms_pDevice, bytes, bufSize, GetTextureMipSkip(), &pTex, &ddsW, &ddsH, &ddsFmt, fileName))
		{
			m_pTexture = pTex;
			if (CreateShaderResourceView())
			{
				m_width = ddsW;
				m_height = ddsH;
				m_Format = ddsFmt;
				m_bEmpty = false;
				return true;
			}
			m_pTexture->Release();
			m_pTexture = nullptr;
			TraceError("CreateFromMemoryFile: DDS SRV failed for %s", fileName);
			return false;
		}

		TraceError("CreateFromMemoryFile: DDS decode failed for %s", fileName);
		return false;
	}

	const bool isPng = IsPngMemory(bytes, bufSize);
	const bool isJpeg = IsJpegMemory(bytes, bufSize);
	const bool isTga = !isPng && !isJpeg && (HasExtension(fileName, ".tga") || IsValidTgaHeader(bytes, bufSize));

	if (!isTga)
	{
		std::vector<BYTE> stbPixels;
		UINT stbW = 0, stbH = 0;
		bool stbOk = false;

#if defined(ENABLE_TEXTURE_CACHE) && defined(ENABLE_PERF_TEXTURE_CACHE_WIRE) && ENABLE_PERF_TEXTURE_CACHE_WIRE
		if (fileName && *fileName)
		{
			CTextureCache::TCachedTexture cached{};
			if (CResourceManager::Instance().GetTextureCache().Get(fileName, cached)
				&& cached.width > 0 && cached.height > 0 && !cached.pixels.empty())
			{
				stbPixels = std::move(cached.pixels);
				stbW = (UINT)cached.width;
				stbH = (UINT)cached.height;
				stbOk = true;
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
				if (CPerfSystem::Instance().ResourceWorkingSet())
					CPerfSystem::Instance().ResourceWorkingSet()->NoteCacheHit();
#endif
			}
		}
#endif

		bool fromTexCache = stbOk;
		if (!stbOk)
			stbOk = LoadJPEGFromMemory(bytes, bufSize, stbPixels, stbW, stbH);

		if (stbOk && stbW > 0 && stbH > 0 && !stbPixels.empty())
		{
#if defined(ENABLE_TEXTURE_CACHE) && defined(ENABLE_PERF_TEXTURE_CACHE_WIRE) && ENABLE_PERF_TEXTURE_CACHE_WIRE
			if (!fromTexCache && fileName && *fileName)
			{
				CTextureCache::TCachedTexture toStore{};
				toStore.pixels = stbPixels;
				toStore.width = (int)stbW;
				toStore.height = (int)stbH;
				toStore.memorySize = stbPixels.size();
				toStore.filename = fileName;
				CResourceManager::Instance().GetTextureCache().Put(fileName, toStore);
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
				if (CPerfSystem::Instance().ResourceWorkingSet())
				{
					CPerfSystem::Instance().ResourceWorkingSet()->NoteCacheMiss();
					CPerfSystem::Instance().ResourceWorkingSet()->NoteResourceLoad(fileName, toStore.memorySize);
				}
#endif
			}
#endif
			ApplyColorKey(reinterpret_cast<DWORD*>(stbPixels.data()), stbW, stbH);

			D3D11_TEXTURE2D_DESC desc = {};
			desc.Width = stbW;
			desc.Height = stbH;
			desc.MipLevels = 1;
			desc.ArraySize = 1;
			desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
			desc.SampleDesc.Count = 1;
			desc.Usage = D3D11_USAGE_DEFAULT;
			desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

			D3D11_SUBRESOURCE_DATA initData = {};
			initData.pSysMem = stbPixels.data();
			initData.SysMemPitch = stbW * 4;

			std::vector<std::vector<BYTE> > mipStore;
			std::vector<D3D11_SUBRESOURCE_DATA> mipInit;
			const D3D11_SUBRESOURCE_DATA* pInit = &initData;
			if (TextureWantsMips(fileName, stbW, stbH))
			{
				desc.MipLevels = BuildMipChainBGRA(stbPixels.data(), stbW, stbH, mipStore, mipInit);
				pInit = mipInit.data();
			}

			HRESULT hr = ms_pDevice->CreateTexture2D(&desc, pInit, &m_pTexture);
			if (SUCCEEDED(hr) && CreateShaderResourceView())
			{
				m_width = stbW;
				m_height = stbH;
				m_Format = DXGI_FORMAT_B8G8R8A8_UNORM;
				m_bEmpty = false;
				return true;
			}
			if (m_pTexture)
			{
				m_pTexture->Release();
				m_pTexture = nullptr;
			}
			TraceError("CreateFromMemoryFile: STB texture create failed for %s (HRESULT: 0x%08X)", fileName, hr);
		}
	}

	if (isTga)
	{
		CTGAImage tgaImage;
		if (tgaImage.LoadFromMemory(bufSize, (const BYTE*)c_pvBuf))
		{
			UINT width = tgaImage.GetWidth();
			UINT height = tgaImage.GetHeight();
			DWORD* pPixels = tgaImage.GetBasePointer();

			if (width > 0 && height > 0 && pPixels)
			{
				ApplyColorKey(pPixels, width, height);

				D3D11_TEXTURE2D_DESC desc = {};
				desc.Width = width;
				desc.Height = height;
				desc.MipLevels = 1;
				desc.ArraySize = 1;
				desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
				desc.SampleDesc.Count = 1;
				desc.SampleDesc.Quality = 0;
				desc.Usage = D3D11_USAGE_DEFAULT;
				desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
				desc.CPUAccessFlags = 0;
				desc.MiscFlags = 0;

				D3D11_SUBRESOURCE_DATA initData = {};
				initData.pSysMem = pPixels;
				initData.SysMemPitch = width * 4;

				std::vector<std::vector<BYTE> > mipStore;
				std::vector<D3D11_SUBRESOURCE_DATA> mipInit;
				const D3D11_SUBRESOURCE_DATA* pInit = &initData;
				if (TextureWantsMips(fileName, width, height))
				{
					desc.MipLevels = BuildMipChainBGRA(reinterpret_cast<const BYTE*>(pPixels), width, height, mipStore, mipInit);
					pInit = mipInit.data();
				}

				HRESULT hr = ms_pDevice->CreateTexture2D(&desc, pInit, &m_pTexture);
				if (SUCCEEDED(hr))
				{
					if (CreateShaderResourceView())
					{
						m_width = width;
						m_height = height;
						m_Format = DXGI_FORMAT_B8G8R8A8_UNORM;
						m_bEmpty = false;
						return true;
					}
					else
					{
						TraceError("CreateFromMemoryFile: TGA SRV creation failed for %s", fileName);
						m_pTexture->Release();
						m_pTexture = nullptr;
					}
				}
				else
				{
					TraceError("CreateFromMemoryFile: TGA texture creation failed for %s (size: %ux%u, HRESULT: 0x%08X)", fileName, width, height, hr);
				}
			}
			else
			{
				TraceError("CreateFromMemoryFile: TGA invalid dimensions for %s (w=%u h=%u pPixels=%p)", fileName, width, height, pPixels);
			}
		}
		else
		{
			TraceError("CreateFromMemoryFile: TGA LoadFromMemory failed for %s", fileName);
		}
		// TGA loading failed, fall through to other loaders
	}

	if (HasExtension(fileName, ".jpg") || HasExtension(fileName, ".jpeg"))
	{
		std::vector<BYTE> jpegPixels;
		UINT jpegWidth = 0, jpegHeight = 0;

		if (LoadJPEGFromMemory((const BYTE*)c_pvBuf, bufSize, jpegPixels, jpegWidth, jpegHeight))
		{
			if (jpegWidth > 0 && jpegHeight > 0 && !jpegPixels.empty())
			{
				D3D11_TEXTURE2D_DESC desc = {};
				desc.Width = jpegWidth;
				desc.Height = jpegHeight;
				desc.MipLevels = 1;
				desc.ArraySize = 1;
				desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
				desc.SampleDesc.Count = 1;
				desc.SampleDesc.Quality = 0;
				desc.Usage = D3D11_USAGE_DEFAULT;
				desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
				desc.CPUAccessFlags = 0;
				desc.MiscFlags = 0;

				D3D11_SUBRESOURCE_DATA initData = {};
				initData.pSysMem = jpegPixels.data();
				initData.SysMemPitch = jpegWidth * 4;

				std::vector<std::vector<BYTE> > mipStore;
				std::vector<D3D11_SUBRESOURCE_DATA> mipInit;
				const D3D11_SUBRESOURCE_DATA* pInit = &initData;
				if (TextureWantsMips(fileName, jpegWidth, jpegHeight))
				{
					desc.MipLevels = BuildMipChainBGRA(jpegPixels.data(), jpegWidth, jpegHeight, mipStore, mipInit);
					pInit = mipInit.data();
				}

				HRESULT hr = ms_pDevice->CreateTexture2D(&desc, pInit, &m_pTexture);
				if (SUCCEEDED(hr))
				{
					if (CreateShaderResourceView())
					{
						m_width = jpegWidth;
						m_height = jpegHeight;
						m_Format = DXGI_FORMAT_B8G8R8A8_UNORM;
						m_bEmpty = false;
						return true;
					}
					else
					{
						TraceError("CreateFromMemoryFile: JPEG SRV creation failed for %s", fileName);
						m_pTexture->Release();
						m_pTexture = nullptr;
					}
				}
				else
				{
					TraceError("CreateFromMemoryFile: JPEG texture creation failed for %s (size: %ux%u, HRESULT: 0x%08X)", fileName, jpegWidth, jpegHeight, hr);
				}
			}
		}
		else
		{
			TraceError("CreateFromMemoryFile: JPEG decode failed for %s", fileName);
		}
		// JPEG loading failed - fall through to WIC as last resort
	}

	HRESULT hrCom = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	bool bComInitialized = SUCCEEDED(hrCom) || hrCom == RPC_E_CHANGED_MODE;

	IWICImagingFactory* pWIC = nullptr;
	HRESULT hr = CoCreateInstance(
		CLSID_WICImagingFactory,
		nullptr,
		CLSCTX_INPROC_SERVER,
		IID_PPV_ARGS(&pWIC)
	);

	if (FAILED(hr))
	{
		TraceError("CreateFromMemoryFile: Failed to create WIC factory for %s (HRESULT: 0x%08X)", fileName, hr);
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	// Create stream from memory
	IWICStream* pStream = nullptr;
	hr = pWIC->CreateStream(&pStream);
	if (FAILED(hr))
	{
		pWIC->Release();
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	hr = pStream->InitializeFromMemory((BYTE*)c_pvBuf, bufSize);
	if (FAILED(hr))
	{
		pStream->Release();
		pWIC->Release();
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	// Create decoder
	IWICBitmapDecoder* pDecoder = nullptr;
	hr = pWIC->CreateDecoderFromStream(pStream, nullptr, WICDecodeMetadataCacheOnDemand, &pDecoder);
	if (FAILED(hr))
	{
		pStream->Release();
		pWIC->Release();
		TraceError("CreateFromMemoryFile: Cannot decode %s", fileName);
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	// Get first frame
	IWICBitmapFrameDecode* pFrame = nullptr;
	hr = pDecoder->GetFrame(0, &pFrame);
	if (FAILED(hr))
	{
		pDecoder->Release();
		pStream->Release();
		pWIC->Release();
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	UINT width = 0, height = 0;
	hr = pFrame->GetSize(&width, &height);
	if (FAILED(hr) || width < 1 || height < 1 || width > 4096 || height > 4096)
	{
		pFrame->Release();
		pDecoder->Release();
		pStream->Release();
		pWIC->Release();
		TraceError("CreateFromMemoryFile: Invalid WIC size for %s (%ux%u hr=0x%08X)", fileName, width, height, hr);
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	// Convert to BGRA format
	IWICFormatConverter* pConverter = nullptr;
	hr = pWIC->CreateFormatConverter(&pConverter);
	if (FAILED(hr))
	{
		pFrame->Release();
		pDecoder->Release();
		pStream->Release();
		pWIC->Release();
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	hr = pConverter->Initialize(
		pFrame,
		GUID_WICPixelFormat32bppBGRA,
		WICBitmapDitherTypeNone,
		nullptr,
		0.0f,
		WICBitmapPaletteTypeCustom
	);

	if (FAILED(hr))
	{
		pConverter->Release();
		pFrame->Release();
		pDecoder->Release();
		pStream->Release();
		pWIC->Release();
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	// Get pixel data
	UINT stride = width * 4;
	if (height > 0 && stride / 4 != width)
	{
		pConverter->Release();
		pFrame->Release();
		pDecoder->Release();
		pStream->Release();
		pWIC->Release();
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}
	UINT imageSize = stride * height;
	std::vector<BYTE> pixels;
	try
	{
		pixels.resize(imageSize);
	}
	catch (const std::bad_alloc&)
	{
		pConverter->Release();
		pFrame->Release();
		pDecoder->Release();
		pStream->Release();
		pWIC->Release();
		TraceError("CreateFromMemoryFile: WIC alloc failed for %s (%ux%u)", fileName, width, height);
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	hr = pConverter->CopyPixels(nullptr, stride, imageSize, pixels.data());

	pConverter->Release();
	pFrame->Release();
	pDecoder->Release();
	pStream->Release();
	pWIC->Release();

	if (FAILED(hr))
	{
		TraceError("CreateFromMemoryFile: Cannot copy pixels from %s (HRESULT: 0x%08X)", fileName, hr);
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	ApplyColorKey((DWORD*)pixels.data(), width, height);

	// Validate device
	if (!ms_pDevice)
	{
		TraceError("CreateFromMemoryFile: Device is null for %s", fileName);
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	// Create texture
	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = width;
	desc.Height = height;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.SampleDesc.Quality = 0;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.CPUAccessFlags = 0;
	desc.MiscFlags = 0;

	D3D11_SUBRESOURCE_DATA initData = {};
	initData.pSysMem = pixels.data();
	initData.SysMemPitch = stride;

	hr = ms_pDevice->CreateTexture2D(&desc, &initData, &m_pTexture);
	if (FAILED(hr))
	{
		TraceError("CreateFromMemoryFile: Cannot create texture %s (size: %ux%u, HRESULT: 0x%08X)", fileName, width, height, hr);
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	if (!CreateShaderResourceView())
	{
		m_pTexture->Release();
		m_pTexture = nullptr;
		if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
		return false;
	}

	m_width = width;
	m_height = height;
	m_Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	m_bEmpty = false;

	if (bComInitialized && SUCCEEDED(hrCom)) CoUninitialize();
	return true;
}

void CGraphicImageTexture::SetFileName(const char* c_szFileName)
{
	m_stFileName = c_szFileName;
}

bool CGraphicImageTexture::CreateFromDiskFile(const char* c_szFileName, DXGI_FORMAT dxgiFmt, DWORD dwFilter)
{
	Destroy();

	SetFileName(c_szFileName);

	m_dxgiFmt = dxgiFmt;
	m_dwFilter = dwFilter;
	return CreateDeviceObjects();
}

bool CGraphicImageTexture::EnsureTextureReady()
{
	if (m_bEmpty && m_stFileName.empty() && !m_pTexture && !m_pSRV)
		return false;

	if (!m_pSRV)
		return CreateDeviceObjects();

	return true;
}

CGraphicImageTexture::CGraphicImageTexture()
{
	Initialize();
}

CGraphicImageTexture::~CGraphicImageTexture()
{
	Destroy();
}
