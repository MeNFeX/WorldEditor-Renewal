#include "StdAfx.h"
#include "GrpImage.h"
#include "../UserInterface/Locale_inc.h"
#include "../eterBase/Timer.h"
#include <string>
#include <unordered_set>
#include <vector>
#include <algorithm>
#include <mutex>

static void TraceImageUploadFailedOnce(const char* fileName, void* device)
{
	static std::unordered_set<std::string> s_logged;
	const char* name = fileName ? fileName : "";
	if (s_logged.insert(name).second)
		TraceError("CGraphicImage::CreateDeviceObjects: texture upload failed (no deferred data, device=%p) (%s) [once]", device, name);
}

#ifdef ENABLE_TEXTURE_STREAMING
namespace
{
	struct SUploadEntry
	{
		CGraphicImage* pImage = nullptr;
		int priority = 100;
	};

	std::mutex g_uploadMutex;
	std::vector<SUploadEntry> g_uploadQueue;

	bool PeekDdsSize(const BYTE* data, int size, int& outW, int& outH)
	{
		if (!data || size < 128)
			return false;
		const DWORD magic = *reinterpret_cast<const DWORD*>(data);
		if (magic != 0x20534444) // 'DDS '
			return false;
		const DWORD height = *reinterpret_cast<const DWORD*>(data + 12);
		const DWORD width = *reinterpret_cast<const DWORD*>(data + 16);
		if (width == 0 || height == 0 || width > 16384 || height > 16384)
			return false;
		outW = (int)width;
		outH = (int)height;
		return true;
	}
}
#endif

CGraphicImage::CGraphicImage(const char * c_szFileName, DWORD dwFilter) :
CResource(c_szFileName),
m_dwFilter(dwFilter)
{
	m_rect.bottom = m_rect.right = m_rect.top = m_rect.left = 0;
}

CGraphicImage::CGraphicImage(const char* c_szFileName, const void* c_pvBuf, int iSize, DWORD dwFilter) :
	CResource(c_szFileName),
	m_dwFilter(dwFilter)
{
	m_rect.bottom = m_rect.right = m_rect.top = m_rect.left = 0;
	Load(iSize, c_pvBuf);
}

CGraphicImage::~CGraphicImage()
{
#ifdef ENABLE_TEXTURE_STREAMING
	std::lock_guard<std::mutex> lock(g_uploadMutex);
	g_uploadQueue.erase(
		std::remove_if(g_uploadQueue.begin(), g_uploadQueue.end(),
			[this](const SUploadEntry& e) { return e.pImage == this; }),
		g_uploadQueue.end());
#endif
}

bool CGraphicImage::CreateDeviceObjects()
{
	// Already on GPU — idempotent (Restore must NOT destroy healthy textures).
	if (m_imageTexture.GetD3DTexture() != nullptr)
	{
		if (m_rect.right <= m_rect.left || m_rect.bottom <= m_rect.top)
		{
			m_rect.left = 0;
			m_rect.top = 0;
			m_rect.right = m_imageTexture.GetWidth();
			m_rect.bottom = m_imageTexture.GetHeight();
		}
#ifdef ENABLE_TEXTURE_STREAMING
		m_bUploadQueued = false;
#endif
		return true;
	}

	m_imageTexture.SetFileName(CResource::GetFileName());

	if (!m_deferredFileData.empty())
	{
		// Expected before CreateDevice (system.py effect preload); RestoreDeviceObjects uploads later.
		if (!CGraphicBase::GetDevice())
			return false;

		if (!m_imageTexture.CreateFromMemoryFile(
				static_cast<UINT>(m_deferredFileData.size()),
				m_deferredFileData.data(),
				DXGI_FORMAT_UNKNOWN,
				CResource::GetFileName(),
				m_dwFilter))
		{
			TraceError("CGraphicImage::CreateDeviceObjects: deferred upload failed (%s)", CResource::GetFileName());
			return false;
		}
		// Keep deferred bytes so a later DestroyDeviceObjects+Create can re-upload
		// without depending on pack Get for absolute ymir paths.
	}
	else if (!m_imageTexture.CreateDeviceObjects())
	{
		TraceImageUploadFailedOnce(CResource::GetFileName(), CGraphicBase::GetDevice());
		return false;
	}

	if (m_rect.right <= m_rect.left || m_rect.bottom <= m_rect.top)
	{
		m_rect.left = 0;
		m_rect.top = 0;
		m_rect.right = m_imageTexture.GetWidth();
		m_rect.bottom = m_imageTexture.GetHeight();
	}
#ifdef ENABLE_TEXTURE_STREAMING
	m_bUploadQueued = false;
#endif
	return true;
}

bool CGraphicImage::ReloadForTextureQuality()
{
	if (m_deferredFileData.empty() || !CGraphicBase::GetDevice())
		return false;

	const char* fileName = CResource::GetFileName();
	if (!m_imageTexture.MipSkipWouldChange(
			static_cast<UINT>(m_deferredFileData.size()),
			m_deferredFileData.data(),
			fileName))
		return false;

	const int oldW = m_imageTexture.GetWidth();
	const int oldH = m_imageTexture.GetHeight();
	const LONG oldL = m_rect.left;
	const LONG oldT = m_rect.top;
	const LONG oldR = m_rect.right;
	const LONG oldB = m_rect.bottom;

	if (!m_imageTexture.CreateFromMemoryFile(
			static_cast<UINT>(m_deferredFileData.size()),
			m_deferredFileData.data(),
			DXGI_FORMAT_UNKNOWN,
			fileName,
			m_dwFilter))
	{
		TraceError("CGraphicImage::ReloadForTextureQuality: reupload failed (%s)", fileName ? fileName : "");
		return false;
	}

	const int newW = m_imageTexture.GetWidth();
	const int newH = m_imageTexture.GetHeight();
	if (oldR <= oldL || oldB <= oldT || oldW <= 0 || oldH <= 0)
	{
		m_rect.left = 0;
		m_rect.top = 0;
		m_rect.right = newW;
		m_rect.bottom = newH;
	}
	else if (newW != oldW || newH != oldH)
	{
		m_rect.left = (LONG)((long long)oldL * newW / oldW);
		m_rect.top = (LONG)((long long)oldT * newH / oldH);
		m_rect.right = (LONG)((long long)oldR * newW / oldW);
		m_rect.bottom = (LONG)((long long)oldB * newH / oldH);
		if (m_rect.right <= m_rect.left)
			m_rect.right = m_rect.left + (newW > 0 ? newW : 1);
		if (m_rect.bottom <= m_rect.top)
			m_rect.bottom = m_rect.top + (newH > 0 ? newH : 1);
	}

#ifdef ENABLE_TEXTURE_STREAMING
	m_bUploadQueued = false;
#endif
	return true;
}

#ifdef ENABLE_TEXTURE_STREAMING
void CGraphicImage::RequestGpuUpload(int priority)
{
	if (m_imageTexture.GetD3DTexture() != nullptr)
		return;
	if (m_deferredFileData.empty())
		return;
	if (!CGraphicBase::GetDevice())
		return;

	std::lock_guard<std::mutex> lock(g_uploadMutex);
	if (m_bUploadQueued)
	{
		if (priority < m_iUploadPriority)
		{
			m_iUploadPriority = priority;
			for (SUploadEntry& e : g_uploadQueue)
			{
				if (e.pImage == this && priority < e.priority)
					e.priority = priority;
			}
		}
		return;
	}

	m_bUploadQueued = true;
	m_iUploadPriority = priority;
	g_uploadQueue.push_back({ this, priority });
}

void CGraphicImage::ProcessTextureUploadQueue(DWORD dwBudgetMs, DWORD dwMaxUploads)
{
	const DWORD t0 = ELTimer_GetMSec();
	DWORD done = 0;

	while (done < dwMaxUploads)
	{
		CGraphicImage* pImg = nullptr;
		{
			std::lock_guard<std::mutex> lock(g_uploadMutex);
			if (g_uploadQueue.empty())
				break;

			auto best = g_uploadQueue.begin();
			for (auto it = g_uploadQueue.begin(); it != g_uploadQueue.end(); ++it)
			{
				if (it->priority < best->priority)
					best = it;
			}
			pImg = best->pImage;
			g_uploadQueue.erase(best);
			if (pImg)
				pImg->m_bUploadQueued = false;
		}

		if (!pImg)
			continue;
		if (pImg->m_imageTexture.GetD3DTexture() != nullptr)
			continue;

		pImg->CreateDeviceObjects();
		++done;

		if ((ELTimer_GetMSec() - t0) >= dwBudgetMs)
			break;
	}
}
#endif

bool CGraphicImage::EnsureTextureReady(bool bForceImmediate)
{
	if (m_imageTexture.GetD3DTexture() != nullptr)
	{
		if (m_rect.right <= m_rect.left || m_rect.bottom <= m_rect.top)
		{
			m_rect.left = 0;
			m_rect.top = 0;
			m_rect.right = m_imageTexture.GetWidth();
			m_rect.bottom = m_imageTexture.GetHeight();
		}
		return true;
	}

#ifdef ENABLE_TEXTURE_STREAMING
	if (!bForceImmediate)
	{
		RequestGpuUpload(10); // high priority when bound
		return false;
	}
#endif

	if (!CreateDeviceObjects())
		return false;

	if (m_imageTexture.GetD3DTexture() == nullptr)
		return false;

	if (m_rect.right <= m_rect.left || m_rect.bottom <= m_rect.top)
	{
		m_rect.left = 0;
		m_rect.top = 0;
		m_rect.right = m_imageTexture.GetWidth();
		m_rect.bottom = m_imageTexture.GetHeight();
	}
	return true;
}

void CGraphicImage::DestroyDeviceObjects()
{
	m_imageTexture.DestroyDeviceObjects();
	// Keep m_deferredFileData — required to re-upload after device loss/reset.
}

CGraphicImage::TType CGraphicImage::Type()
{
	static TType s_type = StringToType("CGraphicImage");
	return s_type;
}

bool CGraphicImage::OnIsType(TType type)
{
	if (CGraphicImage::Type() == type)
		return true;

	return CResource::OnIsType(type);
}

int CGraphicImage::GetWidth() const
{
#ifdef ENABLE_TEXTURE_STREAMING
	// TGA/sub without DDS header peek → rect 0 until sync. Always force if unknown size.
	if ((m_rect.right <= m_rect.left || m_imageTexture.GetD3DTexture() == nullptr)
		&& !m_deferredFileData.empty() && CGraphicBase::GetDevice())
		const_cast<CGraphicImage*>(this)->EnsureTextureReady(true);
#endif
	return m_rect.right - m_rect.left;
}

int CGraphicImage::GetHeight() const
{
#ifdef ENABLE_TEXTURE_STREAMING
	if ((m_rect.bottom <= m_rect.top || m_imageTexture.GetD3DTexture() == nullptr)
		&& !m_deferredFileData.empty() && CGraphicBase::GetDevice())
		const_cast<CGraphicImage*>(this)->EnsureTextureReady(true);
#endif
	return m_rect.bottom - m_rect.top;
}

const CGraphicTexture & CGraphicImage::GetTextureReference() const
{
	return m_imageTexture;
}

CGraphicTexture * CGraphicImage::GetTexturePointer()
{
	return &m_imageTexture;
}

const RECT & CGraphicImage::GetRectReference() const
{
	return m_rect;
}

bool CGraphicImage::OnLoad(int iSize, const void * c_pvBuf)
{
	if (!c_pvBuf)
	{
		TraceError("CGraphicImage::OnLoad: file data null / not found (%s)", CResource::GetFileName());
		return false;
	}

	m_imageTexture.SetFileName(CResource::GetFileName());

	// Always keep raw bytes. Pack Get for "d:\ymir work\..." often fails later, and
	// DestroyDeviceObjects / device recreation must be able to re-upload without pack.
	if (iSize > 0)
	{
		const BYTE* pBytes = static_cast<const BYTE*>(c_pvBuf);
		m_deferredFileData.assign(pBytes, pBytes + iSize);
	}

	// Effects/UI may register textures during system.py BEFORE app.Create/D3D11.
	if (!CGraphicBase::GetDevice())
	{
		m_rect.left = 0;
		m_rect.top = 0;
		m_rect.right = 0;
		m_rect.bottom = 0;
		return true;
	}

	// Device exists: upload now. Deferred streaming caused mob/world DDS to pop a
	// different mip/upload when the camera approached (looked like texture swap).
	//@fixme002
	if (!m_imageTexture.CreateFromMemoryFile(iSize, c_pvBuf, DXGI_FORMAT_UNKNOWN, CResource::GetFileName(), m_dwFilter))
	{
		TraceError("CGraphicImage::OnLoad: CreateFromMemoryFile: texture not found(%s)", CResource::GetFileName());
		return false;
	}

	m_rect.left = 0;
	m_rect.top = 0;
	m_rect.right = m_imageTexture.GetWidth();
	m_rect.bottom = m_imageTexture.GetHeight();
#ifdef ENABLE_TEXTURE_STREAMING
	m_bUploadQueued = false;
#endif
	return true;
}

void CGraphicImage::OnClear()
{
	m_imageTexture.Destroy();
	m_deferredFileData.clear();
	memset(&m_rect, 0, sizeof(m_rect));
#ifdef ENABLE_TEXTURE_STREAMING
	m_bUploadQueued = false;
#endif
}

bool CGraphicImage::OnIsEmpty() const
{
	return m_imageTexture.IsEmpty() && m_deferredFileData.empty();
}
