#pragma once

#include "GrpImage.h"
#include "GrpIndexBuffer.h"
#include "GrpVertexBufferDynamic.h"
#include "Pool.h"

class CGraphicImageInstance
{
	public:
		void LeftRightReverse();
	protected:
		bool m_bLeftRightReverse;

	public:
		static DWORD Type();
		BOOL IsType(DWORD dwType);

	public:
		CGraphicImageInstance();
		virtual ~CGraphicImageInstance();

		void Destroy();

#ifdef USE_CLIP_MASK
        void Render(RECT* pClipRect = nullptr);
#else
        void Render();
#endif

		void SetDiffuseColor(float fr, float fg, float fb, float fa);
		void SetScale(float fx, float fy);
		void SetPosition(float fx, float fy);
		float GetPositionX() const { return m_v2Position.x; }
		float GetPositionY() const { return m_v2Position.y; }

		void SetImagePointer(CGraphicImage* pImage);
		void ReloadImagePointer(CGraphicImage* pImage);
		bool IsEmpty() const;

		// Batch many screen-space marks (same texture/color) into few draws.
		// positions: interleaved x,y — count = number of marks.
		void RenderBatchPositions(const float* positionsXY, size_t count);

#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
		// Deferred HUD batch: same SRV + sampler + world → one DrawIndexed.
		// vertsRectOrder: FILL_RECT order (TL,TR,BL,BR). Flushed on mismatch / text / end UI.
		static void FlushDeferredUIBatch();      // images, then pending HUD glyphs
		static void FlushDeferredUIImagesOnly(); // images only (used by FlushUiFontBatch)
		static bool PushDeferredUIQuad(ID3D11ShaderResourceView* pSRV, const TPDTVertex vertsRectOrder[4],
			bool bLinearFilter, bool bWrapUV);
		// v74: pending HUD glyph rects (font batch). Images are drawn before glyphs,
		// so an image may stay deferred while text is pending as long as it does
		// not overlap any pending glyph rect (else fonts are flushed first).
		static void NoteDeferredUiGlyphRect(float l, float t, float r, float b, const Matrix& matWorld);
		static void ClearDeferredUiGlyphRects();
#endif

		int GetWidth();
		int GetHeight();

#ifdef dracaryS_DUNGEON_LIB
#ifdef USE_CLIP_MASK
        void RenderCoolTime(float fCoolTime, RECT* pClipRect = nullptr);
#else
        void RenderCoolTime(float fCoolTime);
#endif
#endif
		Color& GetDiffuseColor() { return m_DiffuseColor; };

		CGraphicTexture * GetTexturePointer();
		const CGraphicTexture &	GetTextureReference() const;
		CGraphicImage * GetGraphicImagePointer();

		bool operator == (const CGraphicImageInstance & rhs) const;

	protected:
		void Initialize();

#ifdef USE_CLIP_MASK
        virtual void OnRender(RECT* pClipRect);
#ifdef dracaryS_DUNGEON_LIB
        virtual void OnRenderCoolTime(float fCoolTime, RECT* pClipRect);
#endif
#else
        virtual void OnRender();
#ifdef dracaryS_DUNGEON_LIB
        virtual void OnRenderCoolTime(float fCoolTime);
#endif
#endif

		virtual void OnSetImagePointer();

		virtual BOOL OnIsType(DWORD dwType);

	protected:
		Color m_DiffuseColor;
		Vector2 m_v2Position;
		Vector2 m_v2Scale;
		float m_vScale;

		CGraphicImage::TRef m_roImage;

	public:
		static void CreateSystem(UINT uCapacity);
		static void DestroySystem();

		static CGraphicImageInstance* New();
		static void Delete(CGraphicImageInstance* pkImgInst);

		static CDynamicPool<CGraphicImageInstance>		ms_kPool;

#ifdef ENABLE_NEW_TARGET_UI
		void DisplayImageProcent(float procent);
#endif
};
