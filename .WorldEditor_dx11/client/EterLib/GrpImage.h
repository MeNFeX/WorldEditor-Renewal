#ifndef __INC_GRPIMAGE_H__
#define __INC_GRPIMAGE_H__

#include "Ref.h"
#include "Resource.h"
#include "GrpImageTexture.h"
#include <vector>

class CGraphicImage : public CResource
{
	public:
		typedef CRef<CGraphicImage> TRef;

	public:
		static TType Type();

	public:
		CGraphicImage(const char* c_szFileName, DWORD dwFilter = D3DX_FILTER_LINEAR);
		CGraphicImage(const char* c_szFileName, const void* c_pvBuf, int iSize, DWORD dwFilter = D3DX_FILTER_LINEAR);
		virtual ~CGraphicImage();

		virtual bool CreateDeviceObjects();
		virtual void DestroyDeviceObjects();
		// bForceImmediate=true (default): sync upload — UI / effects.
		// false: enqueue for TextureStreaming drain; may return false until ready.
		virtual bool EnsureTextureReady(bool bForceImmediate = true);
		// Re-upload from the bytes kept at load, using the current mip skip.
		bool ReloadForTextureQuality();
#ifdef ENABLE_TEXTURE_STREAMING
		void RequestGpuUpload(int priority);
		static void ProcessTextureUploadQueue(DWORD dwBudgetMs, DWORD dwMaxUploads);
#endif

		int GetWidth() const;
		int GetHeight() const;

		const RECT & GetRectReference() const;

		const CGraphicTexture & GetTextureReference() const;
		CGraphicTexture * GetTexturePointer();

	protected:
		bool OnLoad(int iSize, const void * c_pvBuf);

		void OnClear();
		bool OnIsEmpty() const;
		bool OnIsType(TType type);

	protected:
		CGraphicImageTexture	m_imageTexture;
		RECT					m_rect;
		DWORD					m_dwFilter;
		// Kept when OnLoad runs before D3D11 exists; uploaded in CreateDeviceObjects/Restore.
		std::vector<BYTE>		m_deferredFileData;
#ifdef ENABLE_TEXTURE_STREAMING
		bool					m_bUploadQueued = false;
		int						m_iUploadPriority = 100;
#endif
};

#endif
