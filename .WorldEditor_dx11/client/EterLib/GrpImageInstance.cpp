#include "StdAfx.h"
#include "GrpImageInstance.h"
#include "GrpTextInstance.h"
#include "ShaderManager.h"
#ifdef ENABLE_DEBUG_OVERLAY
#include "DebugFrameStats.h"
#endif
#include "StateManager.h"
#include "GrpBase.h"

#include "../eterBase/CRC32.h"

// Set by CShaderManager::CompileShader(SHADER_UI) when the packed ui_vs/ui_ps
// carry the UI_MULTITEX_V1 marker (multi-texture HUD batch support).
extern bool g_bUiMultiTexShader;

static void BindHUDImageWorld()
{
	// Do NOT BeginUI() here — it wiped mask latch / rebound defaults every quad
	// and fought FLY_EXP restore. Only refresh the UI world matrix.
	const bool bNeedBegin = (SHADERMANAGER.GetCurrentShader() != SHADER_UI);
	if (bNeedBegin)
	{
		SHADERMANAGER.BeginUI();
		return; // BeginUI already CommitChanges + default UI blend
	}
	SHADERMANAGER.ApplyInterfaceWorldFromState();
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
	SHADERMANAGER.CommitChanges();
}

#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
namespace
{
	// v73: multi-bucket HUD batching.
	// Before: one pending run, flushed on every texture change, so a taskbar
	// (frame / icon / frame / icon ...) cost one DrawIndexed per quad
	// (taskbar.tga ~27 draws/frame, public.dds ~11, ui_vs+ui_ps ~199 draws).
	// Now: up to kUiDeferMaxBuckets pending runs keyed by SRV+sampler, submitted
	// in creation order. A quad joins its texture's run only if every earlier
	// quad it overlaps is in the same or an earlier run, so every overlapping
	// pair keeps its original paint order -> pixel-identical alpha blending
	// (inside one run triangle order is preserved by the rasterizer).
	// Any overlap / world change / text / non-deferred draw flushes everything,
	// exactly like before. No shader or visual change.
	static const size_t kUiDeferMaxQuads = 512;
	// v85: 16 pending runs (was 8). Consecutive runs are now merged into one
	// multi-texture draw (up to kUiMultiTexSlots textures), so more runs means
	// fewer forced flushes without adding draws.
	static const size_t kUiDeferMaxBuckets = 16;
	static const size_t kUiMultiTexSlots = 7; // t0 + t2..t7 (t1 = minimap mask)

	struct TUiDeferRect { float l, t, r, b; };

	struct TUiDeferBucket
	{
		ID3D11ShaderResourceView* pSRV;
		bool bLinear;
		bool bWrap;
		size_t quadCount;
		TUiDeferRect bounds; // union of the run's quads (fast reject)
		TPDTVertex verts[kUiDeferMaxQuads * 4];
		TUiDeferRect rects[kUiDeferMaxQuads];
	};

	static TUiDeferBucket s_uiDeferBuckets[kUiDeferMaxBuckets];
	static size_t s_uiDeferBucketCount = 0;
	static size_t s_uiDeferTotalQuads = 0;
	static Matrix s_uiDeferWorld;
	static bool s_uiDeferWorldValid = false;

	static bool UiDeferWorldEquals(const Matrix& a, const Matrix& b)
	{
		return memcmp(&a, &b, sizeof(Matrix)) == 0;
	}

	static inline bool UiDeferRectsOverlap(const TUiDeferRect& a, const TUiDeferRect& b)
	{
		// Strict: rects that only share an edge cover disjoint pixels.
		return a.l < b.r && b.l < a.r && a.t < b.b && b.t < a.b;
	}

	static void UiDeferDrawBucket(TUiDeferBucket& bucket)
	{
		const size_t quadCount = bucket.quadCount;
		size_t offset = 0;
		while (offset < quadCount)
		{
			size_t tryQuads = quadCount - offset;
			if (tryQuads > kUiDeferMaxQuads)
				tryQuads = kUiDeferMaxQuads;

			bool bDrawn = false;
			while (tryQuads > 0)
			{
				const UINT vtxCount = (UINT)(tryQuads * 4);
				if (CGraphicBase::SetPDTStream(&bucket.verts[offset * 4], vtxCount))
				{
					CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT_MULTI);
					BindHUDImageWorld();
					SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, bucket.bLinear ? FILTER_LINEAR : FILTER_POINT);
					SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, bucket.bLinear ? FILTER_LINEAR : FILTER_POINT);
					SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, bucket.bWrap ? ADDRESS_WRAP : ADDRESS_CLAMP);
					SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, bucket.bWrap ? ADDRESS_WRAP : ADDRESS_CLAMP);
					SHADERMANAGER.SetShaderResource(0, bucket.pSRV);
					SHADERMANAGER.SetShaderResource(1, NULL);
					SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, vtxCount, 0, (UINT)(tryQuads * 2));
#ifdef ENABLE_DEBUG_OVERLAY
					CDebugFrameStats::Instance().AddUiImageDraw(static_cast<DWORD>(tryQuads));
#endif
					offset += tryQuads;
					bDrawn = true;
					break;
				}
				if (tryQuads == 1)
					break;
				tryQuads /= 2;
			}
			if (!bDrawn)
				++offset;
		}
	}

	// v85: multi-texture HUD batch.
	// Each pending run used to be its own DrawIndexed (expanded taskbar: 20
	// different icons -> 20 draws of 1 quad, ~2 us CPU each; an open inventory
	// adds hundreds). Consecutive runs that share the sampler state are now
	// concatenated IN RUN ORDER into one draw; every quad carries its texture
	// slot in position.z (1000 + slot, read by ui_vs/ui_ps "UI_MULTITEX_V1").
	// Triangle order inside one draw is the same as the old run-by-run order,
	// so alpha blending is pixel-identical. Needs the repacked UI shaders:
	// ShaderManager only sets g_bUiMultiTexShader when both HLSL files carry
	// the UI_MULTITEX_V1 marker, otherwise the old per-run path is used.
	static TPDTVertex s_uiMergeVerts[kUiDeferMaxQuads * 4];

	// Returns false if nothing could be drawn (caller falls back per run).
	static bool UiDeferDrawMerged(size_t bucketCount)
	{
		if (!g_bUiMultiTexShader)
			return false;
		if (SHADERMANAGER.IsUIGlassDrawActive())
			return false;

		size_t bi = 0;   // current run
		size_t qi = 0;   // first not-yet-drawn quad of run bi
		while (bi < bucketCount)
		{
			{
				const TUiDeferBucket& b0 = s_uiDeferBuckets[bi];
				if (!b0.pSRV || b0.quadCount == 0)
				{
					++bi;
					qi = 0;
					continue;
				}
			}

			const bool bLinear = s_uiDeferBuckets[bi].bLinear;
			const bool bWrap = s_uiDeferBuckets[bi].bWrap;
			ID3D11ShaderResourceView* aSlot[kUiMultiTexSlots];
			size_t slotCount = 0;
			size_t outQuads = 0;

			while (bi < bucketCount && outQuads < kUiDeferMaxQuads)
			{
				const TUiDeferBucket& b = s_uiDeferBuckets[bi];
				if (!b.pSRV || b.quadCount == 0)
				{
					++bi;
					qi = 0;
					continue;
				}
				if (b.bLinear != bLinear || b.bWrap != bWrap)
					break;

				size_t slot = 0;
				while (slot < slotCount && aSlot[slot] != b.pSRV)
					++slot;
				if (slot == slotCount)
				{
					if (slotCount == kUiMultiTexSlots)
						break;
					aSlot[slotCount++] = b.pSRV;
				}

				size_t n = b.quadCount - qi;
				if (n > kUiDeferMaxQuads - outQuads)
					n = kUiDeferMaxQuads - outQuads;
				const float fTag = 1000.0f + (float)slot;
				const TPDTVertex* pSrc = &b.verts[qi * 4];
				TPDTVertex* pDst = &s_uiMergeVerts[outQuads * 4];
				for (size_t v = 0; v < n * 4; ++v)
				{
					pDst[v] = pSrc[v];
					pDst[v].position.z = fTag;
				}
				outQuads += n;
				qi += n;
				if (qi < b.quadCount)
					break; // draw is full — continue this run in the next draw
				++bi;
				qi = 0;
			}

			if (outQuads == 0)
			{
				// Defensive: never spin on a run that produced nothing.
				++bi;
				qi = 0;
				continue;
			}

			const UINT vtxCount = (UINT)(outQuads * 4);
			if (!CGraphicBase::SetPDTStream(s_uiMergeVerts, vtxCount))
				continue; // same as the old path when Map fails: these quads are skipped
			CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT_MULTI);
			BindHUDImageWorld();
			SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, bLinear ? FILTER_LINEAR : FILTER_POINT);
			SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, bLinear ? FILTER_LINEAR : FILTER_POINT);
			SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, bWrap ? ADDRESS_WRAP : ADDRESS_CLAMP);
			SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, bWrap ? ADDRESS_WRAP : ADDRESS_CLAMP);
			SHADERMANAGER.SetShaderResource(0, aSlot[0]);
			SHADERMANAGER.SetShaderResource(1, NULL);

			// Extra textures on t2..t7; previous bindings restored right after.
			ID3D11ShaderResourceView* aPrev[kUiMultiTexSlots] = {};
			for (size_t k = 1; k < slotCount; ++k)
			{
				aPrev[k] = SHADERMANAGER.GetShaderResource((UINT)(k + 1));
				SHADERMANAGER.SetShaderResourceNullable((UINT)(k + 1), aSlot[k]);
			}
			SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, vtxCount, 0, (UINT)(outQuads * 2));
			for (size_t k = 1; k < slotCount; ++k)
				SHADERMANAGER.SetShaderResourceNullable((UINT)(k + 1), aPrev[k]);
#ifdef ENABLE_DEBUG_OVERLAY
			CDebugFrameStats::Instance().AddUiImageDraw(static_cast<DWORD>(outQuads));
#endif
		}
		return true;
	}

	static void UiDeferFlushInternal()
	{
		if (s_uiDeferTotalQuads == 0)
		{
			s_uiDeferBucketCount = 0;
			s_uiDeferWorldValid = false;
			return;
		}

		const size_t bucketCount = s_uiDeferBucketCount;
		const Matrix matBatchWorld = s_uiDeferWorld;
		const bool bBatchWorldValid = s_uiDeferWorldValid;
		// Reset first: a draw below may re-enter Flush (BeginUI -> font flush).
		s_uiDeferBucketCount = 0;
		s_uiDeferTotalQuads = 0;
		s_uiDeferWorldValid = false;

		if (!SHADERMANAGER.IsInitialized())
			return;

		Matrix matPrevWorld;
		STATEMANAGER.GetMatrix(MATRIX_WORLD, &matPrevWorld);
		if (bBatchWorldValid)
			STATEMANAGER.SetMatrix(MATRIX_WORLD, &matBatchWorld);

		// Creation order: required by the overlap rule in PushDeferredUIQuad.
		if (!UiDeferDrawMerged(bucketCount))
		{
			for (size_t i = 0; i < bucketCount; ++i)
			{
				TUiDeferBucket& bucket = s_uiDeferBuckets[i];
				if (bucket.pSRV && bucket.quadCount)
					UiDeferDrawBucket(bucket);
			}
		}

		STATEMANAGER.SetMatrix(MATRIX_WORLD, &matPrevWorld);
	}
}

void CGraphicImageInstance::FlushDeferredUIImagesOnly()
{
	UiDeferFlushInternal();
}

static bool UiGlyphsPending();

void CGraphicImageInstance::FlushDeferredUIBatch()
{
	// Callers flush before drawing something immediately (bars, special blends,
	// render targets...). Pending glyphs submitted earlier must also land before
	// that draw, exactly as when every image push flushed the font batch.
	UiDeferFlushInternal();
	if (UiGlyphsPending())
		CGraphicTextInstance::FlushUiFontBatch();
}

namespace
{
	static std::vector<TUiDeferRect> s_uiGlyphRects;
	static TUiDeferRect s_uiGlyphBounds;
	static Matrix s_uiGlyphWorld;
}

void CGraphicImageInstance::NoteDeferredUiGlyphRect(float l, float t, float r, float b, const Matrix& matWorld)
{
	if (!(r > l) || !(b > t))
		return;
	TUiDeferRect rc;
	rc.l = l; rc.t = t; rc.r = r; rc.b = b;
	if (s_uiGlyphRects.empty())
	{
		s_uiGlyphBounds = rc;
		s_uiGlyphWorld = matWorld;
	}
	else
	{
		if (!UiDeferWorldEquals(s_uiGlyphWorld, matWorld))
		{
			// Mixed text worlds: rects are not comparable -> poison the bounds so
			// every following image push flushes the fonts first (old behaviour).
			s_uiGlyphBounds.l = -1.0e30f; s_uiGlyphBounds.t = -1.0e30f;
			s_uiGlyphBounds.r = 1.0e30f;  s_uiGlyphBounds.b = 1.0e30f;
			rc = s_uiGlyphBounds;
		}
		if (rc.l < s_uiGlyphBounds.l) s_uiGlyphBounds.l = rc.l;
		if (rc.t < s_uiGlyphBounds.t) s_uiGlyphBounds.t = rc.t;
		if (rc.r > s_uiGlyphBounds.r) s_uiGlyphBounds.r = rc.r;
		if (rc.b > s_uiGlyphBounds.b) s_uiGlyphBounds.b = rc.b;
	}
	s_uiGlyphRects.push_back(rc);
}

void CGraphicImageInstance::ClearDeferredUiGlyphRects()
{
	s_uiGlyphRects.clear();
}

static bool UiGlyphsPending()
{
	return !s_uiGlyphRects.empty();
}

bool CGraphicImageInstance::PushDeferredUIQuad(ID3D11ShaderResourceView* pSRV, const TPDTVertex vertsRectOrder[4],
	bool bLinearFilter, bool bWrapUV)
{
	if (!pSRV || !vertsRectOrder)
		return false;
	if (!SHADERMANAGER.IsInitialized() || !SHADERMANAGER.IsInterfacePass())
		return false;
	if (CGraphicBase::IsHoldingOffscreenRenderTarget())
		return false;

	Matrix matWorld;
	STATEMANAGER.GetMatrix(MATRIX_WORLD, &matWorld);

	TUiDeferRect rc;
	rc.l = rc.r = vertsRectOrder[0].position.x;
	rc.t = rc.b = vertsRectOrder[0].position.y;
	for (int i = 1; i < 4; ++i)
	{
		const float x = vertsRectOrder[i].position.x;
		const float y = vertsRectOrder[i].position.y;
		if (x < rc.l) rc.l = x;
		if (x > rc.r) rc.r = x;
		if (y < rc.t) rc.t = y;
		if (y > rc.b) rc.b = y;
	}

	// Pending glyphs are drawn AFTER all pending images. An image that overlaps
	// a pending glyph must appear above it -> flush (images, then glyphs) first.
	// Non-overlapping images keep batching across text lines.
	if (!s_uiGlyphRects.empty())
	{
		bool bGlyphConflict = !UiDeferWorldEquals(s_uiGlyphWorld, matWorld);
		if (!bGlyphConflict && UiDeferRectsOverlap(rc, s_uiGlyphBounds))
		{
			for (size_t g = 0; g < s_uiGlyphRects.size(); ++g)
			{
				if (UiDeferRectsOverlap(rc, s_uiGlyphRects[g]))
				{
					bGlyphConflict = true;
					break;
				}
			}
		}
		if (bGlyphConflict)
			CGraphicTextInstance::FlushUiFontBatch(); // flushes images first, clears rects
	}

	if (s_uiDeferTotalQuads > 0
		&& (!s_uiDeferWorldValid || !UiDeferWorldEquals(s_uiDeferWorld, matWorld)))
	{
		UiDeferFlushInternal();
	}

	// Find this texture's run. Runs are submitted in index order, so a quad may
	// join run t only if no pending quad it overlaps sits in a run drawn after t
	// (index > t). A brand-new run is appended last, so it never conflicts.
	size_t target = kUiDeferMaxBuckets;
	for (size_t i = 0; i < s_uiDeferBucketCount; ++i)
	{
		const TUiDeferBucket& b = s_uiDeferBuckets[i];
		if (b.pSRV == pSRV && b.bLinear == bLinearFilter && b.bWrap == bWrapUV)
		{
			target = i;
			break;
		}
	}

	bool bConflict = false;
	if (target != kUiDeferMaxBuckets)
	{
		for (size_t i = target + 1; i < s_uiDeferBucketCount && !bConflict; ++i)
		{
			const TUiDeferBucket& b = s_uiDeferBuckets[i];
			if (b.quadCount == 0 || !UiDeferRectsOverlap(rc, b.bounds))
				continue;
			for (size_t q = 0; q < b.quadCount; ++q)
			{
				if (UiDeferRectsOverlap(rc, b.rects[q]))
				{
					bConflict = true;
					break;
				}
			}
		}
	}

	if (bConflict
		|| (target == kUiDeferMaxBuckets && s_uiDeferBucketCount >= kUiDeferMaxBuckets)
		|| (target != kUiDeferMaxBuckets && s_uiDeferBuckets[target].quadCount >= kUiDeferMaxQuads))
	{
		UiDeferFlushInternal();
		target = kUiDeferMaxBuckets;
	}

	if (s_uiDeferTotalQuads == 0)
	{
		s_uiDeferBucketCount = 0;
		s_uiDeferWorld = matWorld;
		s_uiDeferWorldValid = true;
	}

	if (target == kUiDeferMaxBuckets)
	{
		target = s_uiDeferBucketCount++;
		TUiDeferBucket& nb = s_uiDeferBuckets[target];
		nb.pSRV = pSRV;
		nb.bLinear = bLinearFilter;
		nb.bWrap = bWrapUV;
		nb.quadCount = 0;
		nb.bounds = rc;
	}

	TUiDeferBucket& bucket = s_uiDeferBuckets[target];
	if (rc.l < bucket.bounds.l) bucket.bounds.l = rc.l;
	if (rc.t < bucket.bounds.t) bucket.bounds.t = rc.t;
	if (rc.r > bucket.bounds.r) bucket.bounds.r = rc.r;
	if (rc.b > bucket.bounds.b) bucket.bounds.b = rc.b;

	// FILL_RECT (TL,TR,BL,BR) -> MULTI (TL,BL,TR,BR)
	TPDTVertex* v = &bucket.verts[bucket.quadCount * 4];
	v[0] = vertsRectOrder[0];
	v[1] = vertsRectOrder[2];
	v[2] = vertsRectOrder[1];
	v[3] = vertsRectOrder[3];
	bucket.rects[bucket.quadCount] = rc;
	++bucket.quadCount;
	++s_uiDeferTotalQuads;

	if (SHADERMANAGER.IsInitialized())
		SHADERMANAGER.HudDebugNoteImage();

	return true;
}
#endif // ENABLE_UI_IMAGE_DEFER_BATCH

CDynamicPool<CGraphicImageInstance>		CGraphicImageInstance::ms_kPool;

void CGraphicImageInstance::CreateSystem(UINT uCapacity)
{
	ms_kPool.Create(uCapacity);
}

void CGraphicImageInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

CGraphicImageInstance* CGraphicImageInstance::New()
{
	return ms_kPool.Alloc();
}

void CGraphicImageInstance::Delete(CGraphicImageInstance* pkImgInst)
{
	pkImgInst->Destroy();
	ms_kPool.Free(pkImgInst);
}

#if defined(USE_CLIP_MASK)
void CGraphicImageInstance::Render(RECT* pClipRect)
#else
void CGraphicImageInstance::Render()
#endif
{
	if (IsEmpty())
		return;

	assert(!IsEmpty());

#if defined(USE_CLIP_MASK)
	OnRender(pClipRect);
#else
	OnRender();
#endif
}

#if defined(USE_CLIP_MASK)
void CGraphicImageInstance::OnRender(RECT* pClipRect)
#else
void CGraphicImageInstance::OnRender()
#endif
{
	CGraphicImage * pImage = m_roImage.GetPointer();
	if (!pImage)
		return;

	CGraphicTexture * pTexture = pImage->GetTexturePointer();
	if (!pTexture)
		return;

	if (pTexture->GetWidth() <= 0 || pTexture->GetHeight() <= 0)
		return;

	float fimgWidth = pImage->GetWidth() * m_v2Scale.x;
	float fimgHeight = pImage->GetHeight() * m_v2Scale.y;

	const RECT& c_rRect = pImage->GetRectReference();
	float texReverseWidth = 1.0f / float(pTexture->GetWidth());
	float texReverseHeight = 1.0f / float(pTexture->GetHeight());
	float su = c_rRect.left * texReverseWidth;
	float sv = c_rRect.top * texReverseHeight;
	float eu = (c_rRect.left + (c_rRect.right-c_rRect.left)) * texReverseWidth;
	float ev = (c_rRect.top + (c_rRect.bottom-c_rRect.top)) * texReverseHeight;

#if defined(USE_CLIP_MASK)
	float sx = m_v2Position.x;
	float sy = m_v2Position.y;
	float ex = m_v2Position.x + fimgWidth;
	float ey = m_v2Position.y + fimgHeight;

	if (pClipRect)
	{
		const float width = ex - sx;
		const float height = ey - sy;
		const float uDiff = eu - su;
		const float vDiff = ev - sv;

		if (ex < pClipRect->left)
			return;

		if (ey < pClipRect->top)
			return;

		if (sx > pClipRect->right)
			return;

		if (sy > pClipRect->bottom)
			return;

		if (sx < pClipRect->left)
		{
			su += (pClipRect->left - sx) / width * uDiff;
			sx = pClipRect->left;
		}

		if (sy < pClipRect->top)
		{
			sv += (pClipRect->top - sy) / height * vDiff;
			sy = pClipRect->top;
		}

		if (ex > pClipRect->right)
		{
			eu -= (ex - pClipRect->right) / width * uDiff;
			ex = pClipRect->right;
		}

		if (ey > pClipRect->bottom)
		{
			ev -= (ey - pClipRect->bottom) / height * vDiff;
			ey = pClipRect->bottom;
		}
	}

	TPDTVertex vertices[4];
	vertices[0].position.x = sx;
	vertices[0].position.y = sy;
	vertices[0].position.z = 0.0f;
	vertices[0].texCoord = TTextureCoordinate(su, sv);
	vertices[0].diffuse = m_DiffuseColor;

	vertices[1].position.x = ex;
	vertices[1].position.y = sy;
	vertices[1].position.z = 0.0f;
	vertices[1].texCoord = TTextureCoordinate(eu, sv);
	vertices[1].diffuse = m_DiffuseColor;

	vertices[2].position.x = sx;
	vertices[2].position.y = ey;
	vertices[2].position.z = 0.0f;
	vertices[2].texCoord = TTextureCoordinate(su, ev);
	vertices[2].diffuse = m_DiffuseColor;

	vertices[3].position.x = ex;
	vertices[3].position.y = ey;
	vertices[3].position.z = 0.0f;
	vertices[3].texCoord = TTextureCoordinate(eu, ev);
	vertices[3].diffuse = m_DiffuseColor;
#else
	TPDTVertex vertices[4];
	vertices[0].position.x = m_v2Position.x;
	vertices[0].position.y = m_v2Position.y;
	vertices[0].position.z = 0.0f;
	vertices[0].texCoord = TTextureCoordinate(su, sv);
	vertices[0].diffuse = m_DiffuseColor;

	vertices[1].position.x = m_v2Position.x + fimgWidth;
	vertices[1].position.y = m_v2Position.y;
	vertices[1].position.z = 0.0f;
	vertices[1].texCoord = TTextureCoordinate(eu, sv);
	vertices[1].diffuse = m_DiffuseColor;

	vertices[2].position.x = m_v2Position.x;
	vertices[2].position.y = m_v2Position.y + fimgHeight;
	vertices[2].position.z = 0.0f;
	vertices[2].texCoord = TTextureCoordinate(su, ev);
	vertices[2].diffuse = m_DiffuseColor;

	vertices[3].position.x = m_v2Position.x + fimgWidth;
	vertices[3].position.y = m_v2Position.y + fimgHeight;
	vertices[3].position.z = 0.0f;
	vertices[3].texCoord = TTextureCoordinate(eu, ev);
	vertices[3].diffuse = m_DiffuseColor;
#endif

#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	if (PushDeferredUIQuad(pTexture->GetD3DTexture(), vertices, false, false))
		return;
#endif

	if (CGraphicBase::SetPDTStream(vertices, 4))
	{
		CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT);

		if (SHADERMANAGER.IsInitialized())
			BindHUDImageWorld();

		if (SHADERMANAGER.IsInitialized())
			SHADERMANAGER.HudDebugNoteImage();

		SHADERMANAGER.SetShaderResource(0, pTexture->GetD3DTexture());
		SHADERMANAGER.SetShaderResource(1, NULL);
		SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, 4, 0, 2);
	}
	////////////////////////////////////////////////////////////
}

void CGraphicImageInstance::RenderBatchPositions(const float* positionsXY, size_t count)
{
	if (!positionsXY || count == 0 || IsEmpty())
		return;

	CGraphicImage* pImage = m_roImage.GetPointer();
	if (!pImage)
		return;
	CGraphicTexture* pTexture = pImage->GetTexturePointer();
	if (!pTexture || pTexture->GetWidth() <= 0 || pTexture->GetHeight() <= 0)
		return;

#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	FlushDeferredUIBatch();
#endif

	const float fimgWidth = pImage->GetWidth() * m_v2Scale.x;
	const float fimgHeight = pImage->GetHeight() * m_v2Scale.y;
	const RECT& c_rRect = pImage->GetRectReference();
	const float texReverseWidth = 1.0f / float(pTexture->GetWidth());
	const float texReverseHeight = 1.0f / float(pTexture->GetHeight());
	const float su = c_rRect.left * texReverseWidth;
	const float sv = c_rRect.top * texReverseHeight;
	const float eu = (c_rRect.left + (c_rRect.right - c_rRect.left)) * texReverseWidth;
	const float ev = (c_rRect.top + (c_rRect.bottom - c_rRect.top)) * texReverseHeight;
	const DWORD diffuse = m_DiffuseColor;

	// Vertex order for DEFAULT_IB_FILL_RECT_MULTI: 0=TL,1=BL,2=TR,3=BR
	static const size_t MAX_BATCH_QUADS = 512;
	static std::vector<TPDTVertex> s_verts;
	s_verts.resize(MAX_BATCH_QUADS * 4);

	size_t offset = 0;
	while (offset < count)
	{
		size_t tryQuads = count - offset;
		if (tryQuads > MAX_BATCH_QUADS)
			tryQuads = MAX_BATCH_QUADS;

		bool bDrawn = false;
		while (tryQuads > 0)
		{
			for (size_t i = 0; i < tryQuads; ++i)
			{
				const float sx = positionsXY[(offset + i) * 2 + 0];
				const float sy = positionsXY[(offset + i) * 2 + 1];
				const float ex = sx + fimgWidth;
				const float ey = sy + fimgHeight;
				TPDTVertex* v = &s_verts[i * 4];
				v[0].position.x = sx; v[0].position.y = sy; v[0].position.z = 0.0f;
				v[0].texCoord = TTextureCoordinate(su, sv); v[0].diffuse = diffuse;
				v[1].position.x = sx; v[1].position.y = ey; v[1].position.z = 0.0f;
				v[1].texCoord = TTextureCoordinate(su, ev); v[1].diffuse = diffuse;
				v[2].position.x = ex; v[2].position.y = sy; v[2].position.z = 0.0f;
				v[2].texCoord = TTextureCoordinate(eu, sv); v[2].diffuse = diffuse;
				v[3].position.x = ex; v[3].position.y = ey; v[3].position.z = 0.0f;
				v[3].texCoord = TTextureCoordinate(eu, ev); v[3].diffuse = diffuse;
			}

			const UINT vtxCount = (UINT)(tryQuads * 4);
			if (CGraphicBase::SetPDTStream(&s_verts[0], vtxCount))
			{
				CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT_MULTI);
				if (SHADERMANAGER.IsInitialized())
					BindHUDImageWorld();
				SHADERMANAGER.SetShaderResource(0, pTexture->GetD3DTexture());
				SHADERMANAGER.SetShaderResource(1, NULL);
				SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, vtxCount, 0, (UINT)(tryQuads * 2));
				offset += tryQuads;
				bDrawn = true;
				break;
			}
			if (tryQuads == 1)
				break;
			tryQuads /= 2;
		}

		if (!bDrawn)
			++offset;
	}
}

const CGraphicTexture & CGraphicImageInstance::GetTextureReference() const
{
	return m_roImage->GetTextureReference();
}

CGraphicTexture * CGraphicImageInstance::GetTexturePointer()
{
	CGraphicImage* pkImage = m_roImage.GetPointer();
	return pkImage ? pkImage->GetTexturePointer() : NULL;
}

CGraphicImage * CGraphicImageInstance::GetGraphicImagePointer()
{
	return m_roImage.GetPointer();
}

int CGraphicImageInstance::GetWidth()
{
	if (IsEmpty())
		return 0;

	return m_roImage->GetWidth();
}

int CGraphicImageInstance::GetHeight()
{
	if (IsEmpty())
		return 0;

	return m_roImage->GetHeight();
}

void CGraphicImageInstance::SetDiffuseColor(float fr, float fg, float fb, float fa)
{
	m_DiffuseColor.r = fr;
	m_DiffuseColor.g = fg;
	m_DiffuseColor.b = fb;
	m_DiffuseColor.a = fa;
}
void CGraphicImageInstance::SetPosition(float fx, float fy)
{
	m_v2Position.x = fx;
	m_v2Position.y = fy;
}

void CGraphicImageInstance::SetImagePointer(CGraphicImage * pImage)
{
	m_roImage.SetPointer(pImage);

	OnSetImagePointer();
}

void CGraphicImageInstance::ReloadImagePointer(CGraphicImage * pImage)
{
	if (m_roImage.IsNull())
	{
		SetImagePointer(pImage);
		return;
	}

	CGraphicImage * pkImage = m_roImage.GetPointer();

	if (pkImage)
		pkImage->Reload();
}

bool CGraphicImageInstance::IsEmpty() const
{
	if (!m_roImage.IsNull() && !m_roImage->IsEmpty())
		return false;

	return true;
}

bool CGraphicImageInstance::operator == (const CGraphicImageInstance & rhs) const
{
	return (m_roImage.GetPointer() == rhs.m_roImage.GetPointer());
}

DWORD CGraphicImageInstance::Type()
{
	static DWORD s_dwType = GetCRC32("CGraphicImageInstance", strlen("CGraphicImageInstance"));
	return (s_dwType);
}

BOOL CGraphicImageInstance::IsType(DWORD dwType)
{
	return OnIsType(dwType);
}

BOOL CGraphicImageInstance::OnIsType(DWORD dwType)
{
	if (CGraphicImageInstance::Type() == dwType)
		return TRUE;

	return FALSE;
}

void CGraphicImageInstance::OnSetImagePointer()
{
#ifdef ENABLE_TEXTURE_STREAMING
	// UI path: sync upload so LoadImage/SetSize get real dimensions (hitboxes).
	if (!m_roImage.IsNull())
		m_roImage->EnsureTextureReady(true);
#endif
}

void CGraphicImageInstance::SetScale(float fx, float fy)
{
	m_v2Scale.x = fx;
	m_v2Scale.y = fy;
}

void CGraphicImageInstance::LeftRightReverse()
{
	m_bLeftRightReverse = true;
}

static void DrawPDTTriangleFanDX11(CGraphicTexture* pTexture, const std::vector<TPDTVertex>& fanVerts)
{
	if (!pTexture || fanVerts.size() < 3)
		return;

	// Target HP ring / cooltime fans draw immediately. Flush deferred HUD quads
	// first so parents (e.g. gaugeImageBack) are not painted over the fan later.
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	CGraphicImageInstance::FlushDeferredUIBatch();
#endif

	std::vector<TPDTVertex> tris;
	tris.reserve((fanVerts.size() - 2) * 3);
	for (size_t i = 1; i + 1 < fanVerts.size(); ++i)
	{
		tris.push_back(fanVerts[0]);
		tris.push_back(fanVerts[i]);
		tris.push_back(fanVerts[i + 1]);
	}

	if (SHADERMANAGER.IsInitialized())
		BindHUDImageWorld();
	SHADERMANAGER.SetShaderResource(0, pTexture->GetD3DTexture());
	SHADERMANAGER.SetShaderResource(1, NULL);
	SHADERMANAGER.DrawDynamic(TOPOLOGY_TRIANGLELIST, (UINT)(tris.size() / 3), &tris[0], sizeof(TPDTVertex));
}

#ifdef ENABLE_NEW_TARGET_UI
void CGraphicImageInstance::DisplayImageProcent(float fProcent)
{
	fProcent = (100.0f - fProcent) / 100.0f;
	if (fProcent < 0.0f || fProcent > 1.0f)
		fProcent = 1.0f;

	CGraphicImage* pImage = m_roImage.GetPointer();
	if (!pImage)
		return;
	CGraphicTexture* pTexture = pImage->GetTexturePointer();
	if (!pTexture)
		return;

	float fimgWidth = pImage->GetWidth() * m_v2Scale.x;
	float fimgHeight = pImage->GetHeight() * m_v2Scale.y;
	float fimgWidthHalf = fimgWidth * 0.5f;
	float fimgHeightHalf = fimgHeight * 0.5f;

	const RECT& c_rRect = pImage->GetRectReference();
	float texReverseWidth = 1.0f / float(pTexture->GetWidth());
	float texReverseHeight = 1.0f / float(pTexture->GetHeight());
	float su = c_rRect.left * texReverseWidth;
	float sv = c_rRect.top * texReverseHeight;
	float eu = c_rRect.right * texReverseWidth;
	float ev = c_rRect.bottom * texReverseHeight;
	float euh = eu * 0.5f;
	float evh = ev * 0.5f;
	float fxCenter = m_v2Position.x + fimgWidthHalf - 0.5f;
	float fyCenter = m_v2Position.y + fimgHeightHalf - 0.5f;

	const int c_iTriangleCountPerBox = 8;
	static Vector2 s_v2BoxPos[c_iTriangleCountPerBox] =
	{
		Vector2(-1.0f, -1.0f), Vector2(-1.0f, 0.0f),
		Vector2(-1.0f, +1.0f), Vector2(0.0f, +1.0f),
		Vector2(+1.0f, +1.0f), Vector2(+1.0f, 0.0f),
		Vector2(+1.0f, -1.0f), Vector2(0.0f, -1.0f),
	};
	Vector2 v2TexPos[c_iTriangleCountPerBox] =
	{
		Vector2(su, sv), Vector2(su, evh), Vector2(su, ev), Vector2(euh, ev),
		Vector2(eu, ev), Vector2(eu, evh), Vector2(eu, sv), Vector2(euh, sv),
	};

	int iTriCount = int(8.0f - 8.0f * fProcent);
	float fLastPercentage = (8.0f - 8.0f * fProcent) - iTriCount;

	std::vector<TPDTVertex> vertices;
	TPDTVertex vertex;
	vertex.position = TPosition(fxCenter, fyCenter, 0.0f);
	vertex.texCoord = TTextureCoordinate(euh, evh);
	vertex.diffuse = m_DiffuseColor;
	vertices.push_back(vertex);

	vertex.position = TPosition(fxCenter, fyCenter - fimgHeightHalf - 0.5f, 0.0f);
	vertex.texCoord = TTextureCoordinate(euh, sv);
	vertex.diffuse = m_DiffuseColor;
	vertices.push_back(vertex);

	if (iTriCount > 0)
	{
		for (int j = 0; j < iTriCount; ++j)
		{
			vertex.position = TPosition(fxCenter + (s_v2BoxPos[j].x * fimgWidthHalf) - 0.5f,
				fyCenter + (s_v2BoxPos[j].y * fimgHeightHalf) - 0.5f, 0.0f);
			vertex.texCoord = TTextureCoordinate(v2TexPos[j & 7].x, v2TexPos[j & 7].y);
			vertex.diffuse = m_DiffuseColor;
			vertices.push_back(vertex);
		}
	}

	if (fLastPercentage > 0.0f)
	{
		Vector2* pv2LastPos = &s_v2BoxPos[(iTriCount + 8) % 8];
		Vector2* pv2Pos = &s_v2BoxPos[(iTriCount + 7) % 8];
		float fxShit = (pv2LastPos->x - pv2Pos->x) * fLastPercentage + pv2Pos->x;
		float fyShit = (pv2LastPos->y - pv2Pos->y) * fLastPercentage + pv2Pos->y;
		vertex.position = TPosition(fimgWidthHalf * fxShit + fxCenter - 0.5f,
			fimgHeightHalf * fyShit + fyCenter - 0.5f, 0.0f);
		vertex.texCoord = TTextureCoordinate(euh * fxShit + euh, evh * fyShit + evh);
		vertex.diffuse = m_DiffuseColor;
		vertices.push_back(vertex);
	}

	vertex.position = TPosition(fxCenter, fyCenter - fimgHeightHalf - 0.5f, 0.0f);
	vertex.texCoord = TTextureCoordinate(euh, sv);
	vertex.diffuse = m_DiffuseColor;
	vertices.push_back(vertex);

	DrawPDTTriangleFanDX11(pTexture, vertices);
}
#endif

#ifdef dracaryS_DUNGEON_LIB
#ifdef USE_CLIP_MASK
void CGraphicImageInstance::RenderCoolTime(float fCoolTime, RECT* pClipRect)
#else
void CGraphicImageInstance::RenderCoolTime(float fCoolTime)
#endif
{
	if (IsEmpty())
		return;
#ifdef USE_CLIP_MASK
	OnRenderCoolTime(fCoolTime, pClipRect);
#else
	OnRenderCoolTime(fCoolTime);
#endif
}

#ifdef USE_CLIP_MASK
void CGraphicImageInstance::OnRenderCoolTime(float fCoolTime, RECT* pClipRect)
#else
void CGraphicImageInstance::OnRenderCoolTime(float fCoolTime)
#endif
{
	CGraphicImage* pImage = m_roImage.GetPointer();
	if (!pImage)
		return;
	CGraphicTexture* pTexture = pImage->GetTexturePointer();
	if (!pTexture)
		return;

	float fimgWidth = pImage->GetWidth() * m_v2Scale.x;
	float fimgHeight = pImage->GetHeight() * m_v2Scale.y;
	float fimgWidthHalf = fimgWidth * 0.5f;
	float fimgHeightHalf = fimgHeight * 0.5f;

	const RECT& c_rRect = pImage->GetRectReference();
	float texReverseWidth = 1.0f / float(pTexture->GetWidth());
	float texReverseHeight = 1.0f / float(pTexture->GetHeight());
	float su = c_rRect.left * texReverseWidth;
	float sv = c_rRect.top * texReverseHeight;
	float eu = c_rRect.right * texReverseWidth;
	float ev = c_rRect.bottom * texReverseHeight;
	float euh = eu * 0.5f;
	float evh = ev * 0.5f;
	float fxCenter = m_v2Position.x + fimgWidthHalf - 0.5f;
	float fyCenter = m_v2Position.y + fimgHeightHalf - 0.5f;

	if (fCoolTime < 0.0f)
		fCoolTime = 0.0f;
	if (fCoolTime >= 1.0f)
		return;

	const int c_iTriangleCountPerBox = 8;
	static Vector2 s_v2BoxPos[c_iTriangleCountPerBox] =
	{
		Vector2(-1.0f, -1.0f), Vector2(-1.0f, 0.0f),
		Vector2(-1.0f, +1.0f), Vector2(0.0f, +1.0f),
		Vector2(+1.0f, +1.0f), Vector2(+1.0f, 0.0f),
		Vector2(+1.0f, -1.0f), Vector2(0.0f, -1.0f),
	};
	Vector2 v2TexPos[c_iTriangleCountPerBox] =
	{
		Vector2(su, sv), Vector2(su, evh), Vector2(su, ev), Vector2(euh, ev),
		Vector2(eu, ev), Vector2(eu, evh), Vector2(eu, sv), Vector2(euh, sv),
	};

	int iTriCount = int(8.0f - 8.0f * fCoolTime);
	float fLastPercentage = (8.0f - 8.0f * fCoolTime) - iTriCount;

	std::vector<TPDTVertex> vertices;
	TPDTVertex vertex;
	vertex.position = TPosition(fxCenter, fyCenter, 0.0f);
	vertex.texCoord = TTextureCoordinate(euh, evh);
	vertex.diffuse = m_DiffuseColor;
	vertices.push_back(vertex);

	vertex.position = TPosition(fxCenter, fyCenter - fimgHeightHalf - 0.5f, 0.0f);
	vertex.texCoord = TTextureCoordinate(euh, sv);
	vertex.diffuse = m_DiffuseColor;
	vertices.push_back(vertex);

	if (iTriCount > 0)
	{
		for (int j = 0; j < iTriCount; ++j)
		{
			vertex.position = TPosition(fxCenter + (s_v2BoxPos[j].x * fimgWidthHalf) - 0.5f,
				fyCenter + (s_v2BoxPos[j].y * fimgHeightHalf) - 0.5f, 0.0f);
			vertex.texCoord = TTextureCoordinate(v2TexPos[j & 7].x, v2TexPos[j & 7].y);
			vertex.diffuse = m_DiffuseColor;
			vertices.push_back(vertex);
		}
	}

	if (fLastPercentage > 0.0f)
	{
		Vector2* pv2LastPos = &s_v2BoxPos[(iTriCount + 8) % 8];
		Vector2* pv2Pos = &s_v2BoxPos[(iTriCount + 7) % 8];
		float fxShit = (pv2LastPos->x - pv2Pos->x) * fLastPercentage + pv2Pos->x;
		float fyShit = (pv2LastPos->y - pv2Pos->y) * fLastPercentage + pv2Pos->y;
		vertex.position = TPosition(fimgWidthHalf * fxShit + fxCenter - 0.5f,
			fimgHeightHalf * fyShit + fyCenter - 0.5f, 0.0f);
		vertex.texCoord = TTextureCoordinate(euh * fxShit + euh, evh * fyShit + evh);
		vertex.diffuse = m_DiffuseColor;
		vertices.push_back(vertex);
	}

	vertex.position = TPosition(fxCenter, fyCenter - fimgHeightHalf - 0.5f, 0.0f);
	vertex.texCoord = TTextureCoordinate(euh, sv);
	vertex.diffuse = m_DiffuseColor;
	vertices.push_back(vertex);

	DrawPDTTriangleFanDX11(pTexture, vertices);
}
#endif

void CGraphicImageInstance::Initialize()
{
	m_DiffuseColor.r = m_DiffuseColor.g = m_DiffuseColor.b = m_DiffuseColor.a = 1.0f;
	m_v2Position.x = m_v2Position.y = 0.0f;
	m_v2Scale.x = m_v2Scale.y = 1.0f;
	m_vScale = 1.0f;
	m_bLeftRightReverse = false;
}

void CGraphicImageInstance::Destroy()
{
	m_roImage.SetPointer(NULL);
	Initialize();
}

CGraphicImageInstance::CGraphicImageInstance()
{
	Initialize();
}

CGraphicImageInstance::~CGraphicImageInstance()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
