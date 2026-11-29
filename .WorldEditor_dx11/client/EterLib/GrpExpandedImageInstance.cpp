#include "StdAfx.h"
#include "../eterBase/CRC32.h"
#include "GrpExpandedImageInstance.h"
#include "GrpImageInstance.h"
#include "GrpBase.h"
#include "ShaderManager.h"
#include "StateManager.h"

static void BindHUDImageWorld()
{
	// Do NOT BeginUI() every quad — clears MiniMap latch and re-poisons after FLY_EXP.
	if (SHADERMANAGER.GetCurrentShader() != SHADER_UI)
		SHADERMANAGER.BeginUI();
	else
		SHADERMANAGER.ApplyInterfaceWorldFromState();
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
	SHADERMANAGER.CommitChanges();
}

CDynamicPool<CGraphicExpandedImageInstance>		CGraphicExpandedImageInstance::ms_kPool;

#if defined(USE_CLIP_MASK)
static bool ClipAxisAlignedQuadToRect(TPDTVertex vertices[4], const RECT* pClipRect)
{
	const float sx = vertices[0].position.x;
	const float sy = vertices[0].position.y;
	const float ex = vertices[1].position.x;
	const float ey = vertices[2].position.y;

	if (ex < pClipRect->left || ey < pClipRect->top || sx > pClipRect->right || sy > pClipRect->bottom)
		return false;

	const float width = ex - sx;
	const float height = ey - sy;
	if (width <= 0.0f || height <= 0.0f)
		return false;

	const float uDiff = vertices[1].texCoord.x - vertices[0].texCoord.x;
	const float vDiff = vertices[2].texCoord.y - vertices[0].texCoord.y;

	float su = vertices[0].texCoord.x;
	float sv = vertices[0].texCoord.y;
	float eu = vertices[1].texCoord.x;
	float ev = vertices[2].texCoord.y;

	float clipSx = sx;
	float clipSy = sy;
	float clipEx = ex;
	float clipEy = ey;

	if (clipSx < pClipRect->left)
	{
		su += (pClipRect->left - clipSx) / width * uDiff;
		clipSx = pClipRect->left;
	}

	if (clipSy < pClipRect->top)
	{
		sv += (pClipRect->top - clipSy) / height * vDiff;
		clipSy = pClipRect->top;
	}

	if (clipEx > pClipRect->right)
	{
		eu -= (clipEx - pClipRect->right) / width * uDiff;
		clipEx = pClipRect->right;
	}

	if (clipEy > pClipRect->bottom)
	{
		ev -= (clipEy - pClipRect->bottom) / height * vDiff;
		clipEy = pClipRect->bottom;
	}

	vertices[0].position.x = clipSx;
	vertices[0].position.y = clipSy;
	vertices[0].texCoord = TTextureCoordinate(su, sv);

	vertices[1].position.x = clipEx;
	vertices[1].position.y = clipSy;
	vertices[1].texCoord = TTextureCoordinate(eu, sv);

	vertices[2].position.x = clipSx;
	vertices[2].position.y = clipEy;
	vertices[2].texCoord = TTextureCoordinate(su, ev);

	vertices[3].position.x = clipEx;
	vertices[3].position.y = clipEy;
	vertices[3].texCoord = TTextureCoordinate(eu, ev);

	return true;
}
#endif

void CGraphicExpandedImageInstance::CreateSystem(UINT uCapacity)
{
	ms_kPool.Create(uCapacity);
}

void CGraphicExpandedImageInstance::DestroySystem()
{
	ms_kPool.Destroy();
}

CGraphicExpandedImageInstance* CGraphicExpandedImageInstance::New()
{
	return ms_kPool.Alloc();
}

void CGraphicExpandedImageInstance::Delete(CGraphicExpandedImageInstance* pkImgInst)
{
	pkImgInst->Destroy();
	ms_kPool.Free(pkImgInst);
}

#if defined(USE_CLIP_MASK)
void CGraphicExpandedImageInstance::OnRender(RECT* pClipRect)
#else
void CGraphicExpandedImageInstance::OnRender()
#endif
{
	CGraphicImage* pImage = m_roImage.GetPointer();
	if (!pImage)
		return;

	CGraphicTexture* pTexture = pImage->GetTexturePointer();
	if (!pTexture)
		return;

	const RECT& c_rRect = pImage->GetRectReference();
	float texReverseWidth = 1.0f / float(pTexture->GetWidth());
	float texReverseHeight = 1.0f / float(pTexture->GetHeight());
#ifdef INSIDE_RENDER
	float su1 = (c_rRect.left + m_renderBox.left - m_RenderingRect.left_top - m_TextureRenderingRect.left) * texReverseWidth;
	float su2 = (c_rRect.left + m_renderBox.left - m_RenderingRect.left_bottom - m_TextureRenderingRect.left) * texReverseWidth;
	float sv1 = (c_rRect.top + m_renderBox.top - m_RenderingRect.top_left - m_TextureRenderingRect.top) * texReverseHeight;
	float sv2 = (c_rRect.top + m_renderBox.top - m_RenderingRect.top_right - m_TextureRenderingRect.top) * texReverseHeight;
	float eu1 = (c_rRect.left + m_RenderingRect.right_top + m_TextureRenderingRect.right + (c_rRect.right - c_rRect.left - m_TextureRenderingRect.left) - m_renderBox.right) * texReverseWidth;
	float eu2 = (c_rRect.left + m_RenderingRect.right_bottom + m_TextureRenderingRect.right + (c_rRect.right - c_rRect.left - m_TextureRenderingRect.left) - m_renderBox.right) * texReverseWidth;
	float ev1 = (c_rRect.top + m_RenderingRect.bottom_left + m_TextureRenderingRect.bottom + (c_rRect.bottom - c_rRect.top - m_TextureRenderingRect.top) - m_renderBox.bottom) * texReverseHeight;
	float ev2 = (c_rRect.top + m_RenderingRect.bottom_right + m_TextureRenderingRect.bottom + (c_rRect.bottom - c_rRect.top - m_TextureRenderingRect.top) - m_renderBox.bottom) * texReverseHeight;
#else
	float su = (c_rRect.left - m_RenderingRect.left) * texReverseWidth;
	float sv = (c_rRect.top - m_RenderingRect.top) * texReverseHeight;
	float eu = (c_rRect.left + m_RenderingRect.right + (c_rRect.right - c_rRect.left)) * texReverseWidth;
	float ev = (c_rRect.top + m_RenderingRect.bottom + (c_rRect.bottom - c_rRect.top)) * texReverseHeight;
#endif

	TPDTVertex vertices[4];
	vertices[0].position.x = m_v2Position.x;
	vertices[0].position.y = m_v2Position.y;
	vertices[0].position.z = m_fDepth;
#ifdef INSIDE_RENDER
	vertices[0].texCoord = TTextureCoordinate(su1, sv1);
#else
	vertices[0].texCoord = TTextureCoordinate(su, sv);
#endif
	vertices[0].diffuse = m_DiffuseColor;

	vertices[1].position.x = m_v2Position.x;
	vertices[1].position.y = m_v2Position.y;
	vertices[1].position.z = m_fDepth;
#ifdef INSIDE_RENDER
	vertices[1].texCoord = TTextureCoordinate(eu1, sv2);
#else
	vertices[1].texCoord = TTextureCoordinate(eu, sv);
#endif
	vertices[1].diffuse = m_DiffuseColor;

	vertices[2].position.x = m_v2Position.x;
	vertices[2].position.y = m_v2Position.y;
	vertices[2].position.z = m_fDepth;
#ifdef INSIDE_RENDER
	vertices[2].texCoord = TTextureCoordinate(su2, ev1);
#else
	vertices[2].texCoord = TTextureCoordinate(su, ev);
#endif
	vertices[2].diffuse = m_DiffuseColor;

	vertices[3].position.x = m_v2Position.x;
	vertices[3].position.y = m_v2Position.y;
	vertices[3].position.z = m_fDepth;
#ifdef INSIDE_RENDER
	vertices[3].texCoord = TTextureCoordinate(eu2, ev2);
#else
	vertices[3].texCoord = TTextureCoordinate(eu, ev);
#endif
	vertices[3].diffuse = m_DiffuseColor;

	if (0.0f == m_fRotation)
	{
		float fimgWidth = float(pImage->GetWidth()) * m_v2Scale.x;
		float fimgHeight = float(pImage->GetHeight()) * m_v2Scale.y;

#ifdef INSIDE_RENDER
		vertices[0].position.x -= m_RenderingRect.left_top - m_renderBox.left;
		vertices[0].position.y -= m_RenderingRect.top_left - m_renderBox.top;
		vertices[1].position.x += fimgWidth + m_RenderingRect.right_top - m_renderBox.right;
		vertices[1].position.y -= m_RenderingRect.top_right - m_renderBox.top;
		vertices[2].position.x -= m_RenderingRect.left_bottom - m_renderBox.left;
		vertices[2].position.y += fimgHeight + m_RenderingRect.bottom_left - m_renderBox.bottom;
		vertices[3].position.x += fimgWidth + m_RenderingRect.right_bottom - m_renderBox.right;
		vertices[3].position.y += fimgHeight + m_RenderingRect.bottom_right - m_renderBox.bottom;
#else
		vertices[0].position.x -= m_RenderingRect.left;
		vertices[0].position.y -= m_RenderingRect.top;
		vertices[1].position.x += fimgWidth + m_RenderingRect.right;
		vertices[1].position.y -= m_RenderingRect.top;
		vertices[2].position.x -= m_RenderingRect.left;
		vertices[2].position.y += fimgHeight + m_RenderingRect.bottom;
		vertices[3].position.x += fimgWidth + m_RenderingRect.right;
		vertices[3].position.y += fimgHeight + m_RenderingRect.bottom;
#endif
		if ((0.0f < m_v2Scale.x && 0.0f > m_v2Scale.y) || (0.0f > m_v2Scale.x && 0.0f < m_v2Scale.y)) {
			SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_BACK);
		}
	}
	else
	{
		float fimgHalfWidth = float(pImage->GetWidth()) / 2.0f * m_v2Scale.x;
		float fimgHalfHeight = float(pImage->GetHeight()) / 2.0f * m_v2Scale.y;

		for (int i = 0; i < 4; ++i)
		{
			vertices[i].position.x += m_v2Origin.x;
			vertices[i].position.y += m_v2Origin.y;
		}

		float fRadian = ToRadian(m_fRotation);
		vertices[0].position.x += (-fimgHalfWidth * cosf(fRadian)) - (-fimgHalfHeight * sinf(fRadian));
		vertices[0].position.y += (-fimgHalfWidth * sinf(fRadian)) + (-fimgHalfHeight * cosf(fRadian));
		vertices[1].position.x += (+fimgHalfWidth * cosf(fRadian)) - (-fimgHalfHeight * sinf(fRadian));
		vertices[1].position.y += (+fimgHalfWidth * sinf(fRadian)) + (-fimgHalfHeight * cosf(fRadian));
		vertices[2].position.x += (-fimgHalfWidth * cosf(fRadian)) - (+fimgHalfHeight * sinf(fRadian));
		vertices[2].position.y += (-fimgHalfWidth * sinf(fRadian)) + (+fimgHalfHeight * cosf(fRadian));
		vertices[3].position.x += (+fimgHalfWidth * cosf(fRadian)) - (+fimgHalfHeight * sinf(fRadian));
		vertices[3].position.y += (+fimgHalfWidth * sinf(fRadian)) + (+fimgHalfHeight * cosf(fRadian));
	}

#if defined(USE_CLIP_MASK)
	if (pClipRect && m_fRotation == 0.0f)
	{
		if (!ClipAxisAlignedQuadToRect(vertices, pClipRect))
			return;
	}
#endif

#ifdef INSIDE_RENDER
	const bool bTileUV =
		su1 < -0.001f || su2 < -0.001f || sv1 < -0.001f || sv2 < -0.001f ||
		eu1 > 1.001f || eu2 > 1.001f || ev1 > 1.001f || ev2 > 1.001f;
#else
	const bool bTileUV = (su < -0.001f || sv < -0.001f || eu > 1.001f || ev > 1.001f);
#endif

#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	{
		const bool bScaleFlip =
			(0.0f < m_v2Scale.x && 0.0f > m_v2Scale.y) ||
			(0.0f > m_v2Scale.x && 0.0f < m_v2Scale.y);
		if (m_fRotation == 0.0f
			&& m_iRenderingMode == RENDERING_MODE_NORMAL
			&& !bScaleFlip
			&& CGraphicImageInstance::PushDeferredUIQuad(pTexture->GetD3DTexture(), vertices, true, bTileUV))
		{
			return;
		}
		CGraphicImageInstance::FlushDeferredUIBatch();
	}
#endif

	const bool bSpecialBlend =
		(m_iRenderingMode == RENDERING_MODE_SCREEN
			|| m_iRenderingMode == RENDERING_MODE_COLOR_DODGE
			|| m_iRenderingMode == RENDERING_MODE_MODULATE);

	bool bPushedUI = false;
	if (CGraphicBase::SetPDTStream(vertices, 4))
	{
		CGraphicBase::SetDefaultIndexBuffer(CGraphicBase::DEFAULT_IB_FILL_RECT);

		if (SHADERMANAGER.IsInitialized())
		{
			BindHUDImageWorld();
			if (bSpecialBlend)
			{
				SHADERMANAGER.PushState();
				bPushedUI = true;
				switch (m_iRenderingMode)
				{
					case RENDERING_MODE_SCREEN:
					case RENDERING_MODE_COLOR_DODGE:
						SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_INVDESTCOLOR);
						SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_ONE);
						break;

					case RENDERING_MODE_MODULATE:
						SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_ZERO);
						SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_SRCCOLOR);
						break;

					default:
						break;
				}
			}
			else
			{
				SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
				SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
			}
			SHADERMANAGER.CommitChanges();
		}

		SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, bTileUV ? ADDRESS_WRAP : ADDRESS_CLAMP);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, bTileUV ? ADDRESS_WRAP : ADDRESS_CLAMP);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
		SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);

		SHADERMANAGER.SetShaderResource(0, pTexture->GetD3DTexture());
		SHADERMANAGER.SetShaderResource(1, NULL);
		SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, 0, 4, 0, 2);
	}

	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_POINT);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_POINT);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	if (bPushedUI)
		SHADERMANAGER.PopState();
	// PopState can restore DESTBLEND_ONE from SCREEN/DODGE — force UI-safe blend.
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
	if (SHADERMANAGER.IsInterfacePass())
		SHADERMANAGER.ApplyLockedInterfaceViewProj();
}

void CGraphicExpandedImageInstance::SetDepth(float fDepth)
{
	m_fDepth = fDepth;
}

void CGraphicExpandedImageInstance::SetOrigin()
{
	SetOrigin(float(GetWidth()) / 2.0f, float(GetHeight()) / 2.0f);
}

void CGraphicExpandedImageInstance::SetOrigin(float fx, float fy)
{
	m_v2Origin.x = fx;
	m_v2Origin.y = fy;
}

void CGraphicExpandedImageInstance::SetRotation(float fRotation)
{
	m_fRotation = fRotation;
}

void CGraphicExpandedImageInstance::SetScale(float fx, float fy)
{
	m_v2Scale.x = fx;
	m_v2Scale.y = fy;
}

void CGraphicExpandedImageInstance::SetRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
{
	if (IsEmpty())
		return;

#ifdef INSIDE_RENDER
	SetExpandedRenderingRect(fLeft, fLeft, fTop, fTop, fRight, fRight, fBottom, fBottom);
#else
	float fWidth = float(GetWidth());
	float fHeight = float(GetHeight());

	m_RenderingRect.left = fWidth * fLeft;
	m_RenderingRect.top = fHeight * fTop;
	m_RenderingRect.right = fWidth * fRight;
	m_RenderingRect.bottom = fHeight * fBottom;
#endif
}

void CGraphicExpandedImageInstance::SetRenderingMode(int iMode)
{
	m_iRenderingMode = iMode;
}

DWORD CGraphicExpandedImageInstance::Type()
{
	static DWORD s_dwType = GetCRC32("CGraphicExpandedImageInstance", strlen("CGraphicExpandedImageInstance"));
	return (s_dwType);
}

void CGraphicExpandedImageInstance::OnSetImagePointer()
{
	if (IsEmpty())
		return;

	SetOrigin(float(GetWidth()) / 2.0f, float(GetHeight()) / 2.0f);
}

BOOL CGraphicExpandedImageInstance::OnIsType(DWORD dwType)
{
	if (CGraphicExpandedImageInstance::Type() == dwType)
		return TRUE;

	return CGraphicImageInstance::IsType(dwType);
}

void CGraphicExpandedImageInstance::Initialize()
{
	m_iRenderingMode = RENDERING_MODE_NORMAL;
	m_fDepth = 0.0f;
	m_v2Origin.x = m_v2Origin.y = 0.0f;
	m_v2Scale.x = m_v2Scale.y = 1.0f;
	m_fRotation = 0.0f;
#ifdef INSIDE_RENDER
	memset(&m_RenderingRect, 0, sizeof(ExpandedRECT));
	memset(&m_TextureRenderingRect, 0, sizeof(RECT));
	m_pColorMap = NULL;
	memset(&m_renderBox, 0, sizeof(m_renderBox));
#else
	memset(&m_RenderingRect, 0, sizeof(RECT));
#endif
}

#ifdef INSIDE_RENDER
void CGraphicExpandedImageInstance::SetExpandedRenderingRect(float fLeftTop, float fLeftBottom, float fTopLeft, float fTopRight, float fRightTop, float fRightBottom, float fBottomLeft, float fBottomRight)
{
	if (IsEmpty())
		return;
	const float fWidth = float(GetWidth());
	const float fHeight = float(GetHeight());
	m_RenderingRect.left_top = fWidth * fLeftTop;
	m_RenderingRect.left_bottom = fWidth * fLeftBottom;
	m_RenderingRect.top_left = fHeight * fTopLeft;
	m_RenderingRect.top_right = fHeight * fTopRight;
	m_RenderingRect.right_top = fWidth * fRightTop;
	m_RenderingRect.right_bottom = fWidth * fRightBottom;
	m_RenderingRect.bottom_left = fHeight * fBottomLeft;
	m_RenderingRect.bottom_right = fHeight * fBottomRight;
}

void CGraphicExpandedImageInstance::iSetRenderingRect(int iLeft, int iTop, int iRight, int iBottom)
{
	if (IsEmpty())
		return;
	iSetExpandedRenderingRect(iLeft, iLeft, iTop, iTop, iRight, iRight, iBottom, iBottom);
}

void CGraphicExpandedImageInstance::iSetExpandedRenderingRect(int iLeftTop, int iLeftBottom, int iTopLeft, int iTopRight, int iRightTop, int iRightBottom, int iBottomLeft, int iBottomRight)
{
	if (IsEmpty())
		return;
	m_RenderingRect.left_top = iLeftTop;
	m_RenderingRect.left_bottom = iLeftBottom;
	m_RenderingRect.top_left = iTopLeft;
	m_RenderingRect.top_right = iTopRight;
	m_RenderingRect.right_top = iRightTop;
	m_RenderingRect.right_bottom = iRightBottom;
	m_RenderingRect.bottom_left = iBottomLeft;
	m_RenderingRect.bottom_right = iBottomRight;
}

void CGraphicExpandedImageInstance::SetTextureRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
{
	if (IsEmpty())
		return;
	const float fWidth = float(GetWidth());
	const float fHeight = float(GetHeight());
	m_TextureRenderingRect.left = (LONG)(fWidth * fLeft);
	m_TextureRenderingRect.top = (LONG)(fHeight * fTop);
	m_TextureRenderingRect.right = (LONG)(fWidth * fRight);
	m_TextureRenderingRect.bottom = (LONG)(fHeight * fBottom);
}

void CGraphicExpandedImageInstance::SetRenderBox(RECT& renderBox)
{
	memcpy(&m_renderBox, &renderBox, sizeof(m_renderBox));
}

void CGraphicExpandedImageInstance::SaveColorMap()
{
	if (m_pColorMap)
	{
		delete[] m_pColorMap;
		m_pColorMap = NULL;
	}
	if (GetWidth() == 0 || GetHeight() == 0)
		return;

	CGraphicImage* pImage = m_roImage.GetPointer();
	if (!pImage)
		return;
	CGraphicTexture* pTexture = pImage->GetTexturePointer();
	if (!pTexture)
		return;

	ID3D11Texture2D* pTex = pTexture->GetTexture();
	ID3D11Device* pDevice = CGraphicBase::GetDevice();
	ID3D11DeviceContext* pContext = CGraphicBase::GetContext();
	if (!pTex || !pDevice || !pContext)
		return;

	D3D11_TEXTURE2D_DESC desc = {};
	pTex->GetDesc(&desc);
	desc.Usage = D3D11_USAGE_STAGING;
	desc.BindFlags = 0;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
	desc.MiscFlags = 0;

	ID3D11Texture2D* pStaging = NULL;
	if (FAILED(pDevice->CreateTexture2D(&desc, NULL, &pStaging)) || !pStaging)
		return;

	pContext->CopyResource(pStaging, pTex);

	D3D11_MAPPED_SUBRESOURCE mapped = {};
	if (FAILED(pContext->Map(pStaging, 0, D3D11_MAP_READ, 0, &mapped)))
	{
		pStaging->Release();
		return;
	}

	const DWORD w = GetWidth();
	const DWORD h = GetHeight();
	m_pColorMap = new DWORD[w * h];
	for (DWORD y = 0; y < h; ++y)
	{
		const BYTE* pRow = (const BYTE*)mapped.pData + y * mapped.RowPitch;
		for (DWORD x = 0; x < w; ++x)
			m_pColorMap[y * w + x] = *(const DWORD*)(pRow + x * 4);
	}

	pContext->Unmap(pStaging, 0);
	pStaging->Release();
}

DWORD CGraphicExpandedImageInstance::GetPixelColor(DWORD x, DWORD y)
{
	if (!m_pColorMap)
		SaveColorMap();
	if (!m_pColorMap)
		return 0;
	return m_pColorMap[y * GetWidth() + x];
}
#endif

void CGraphicExpandedImageInstance::Destroy()
{
#ifdef INSIDE_RENDER
	if (m_pColorMap)
	{
		delete[] m_pColorMap;
		m_pColorMap = NULL;
	}
#endif
	CGraphicImageInstance::Destroy();
	Initialize();
}

CGraphicExpandedImageInstance::CGraphicExpandedImageInstance()
{
	Initialize();
}

CGraphicExpandedImageInstance::~CGraphicExpandedImageInstance()
{
	Destroy();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
