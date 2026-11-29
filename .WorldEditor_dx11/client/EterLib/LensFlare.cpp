///////////////////////////////////////////////////////////////////////
//	CLensFlare Class
//
//	(c) 2003 IDV, Inc.
//
//	*** INTERACTIVE DATA VISUALIZATION (IDV) PROPRIETARY INFORMATION ***
//
//	This software is supplied under the terms of a license agreement or
//	nondisclosure agreement with Interactive Data Visualization and may
//	not be copied or disclosed except in accordance with the terms of
//	that agreement.
//
//      Copyright (c) 2001-2003 IDV, Inc.
//      All Rights Reserved.
//
//		IDV, Inc.
//		1233 Washington St. Suite 610
//		Columbia, SC 29201
//		Voice: (803) 799-1699
//		Fax:   (803) 931-0320
//		Web:   http://www.idvinc.com
//


///////////////////////////////////////////////////////////////////////
//	Preprocessor
#include "StdAfx.h"
#include "LensFlare.h"
#include "Camera.h"
#include "ShaderManager.h"
#include "ResourceManager.h"

#include <math.h>
#include <map>

static void LensFlareAsyncRelease(const void* owner);
using namespace std;

///////////////////////////////////////////////////////////////////////
//	Variables

static string g_strFiles[] =
{
	"flare2.dds",
	"flare1.dds",
	"flare2.dds",
	"flare1.dds",
	"flare6.dds",
	"flare4.dds",
	"flare2.dds",
	"flare3.dds",
	""
};
static float g_fPosition[] =
{
	-0.55f,
	-0.5f,
	-0.45f,
	0.2f,
	0.3f,
	0.95f,
	0.9f,
	1.0f
};
static float g_fWidth[] =
{
	20.0f,
	32.0f,
	20.0f,
	32.0f,
	100.0f,
	32.0f,
	20.0f,
	250.0f
};

static float g_afColors[ ][4] =
{
    { 1.0f, 0.92f, 0.45f, 1.0f },
    { 1.0f, 1.0f, 0.95f, 1.0f },
    { 0.55f, 0.95f, 0.55f, 0.55f },
	{ 0.45f, 0.65f, 1.0f, 0.75f },
	{ 0.40f, 0.60f, 1.0f, 0.50f },
	{ 1.0f, 0.70f, 0.85f, 0.45f },
	{ 1.0f, 0.35f, 0.15f, 0.50f },
	{ 1.0f, 0.72f, 0.38f, 0.55f }
};

///////////////////////////////////////////////////////////////////////
//	CLensFlare::CLensFlare

CLensFlare::CLensFlare() :
    m_fSunSize(0),
    m_fBeforeBright(0.0f),
    m_fAfterBright(0.0f),
    m_bFlareVisible(false),
    m_bDrawFlare(true),
    m_bDrawBrightScreen(true),
	m_bOccludedByNear(false),
	m_fOcclusionSmooth(1.0f),
	m_bEnabled(true),
	m_bShowMainFlare(true),
	m_fMaxBrightness(1.0f),
	m_pDepthStagingTexture(nullptr)
{
    m_pControlPixels = new float[c_nDepthTestDimension * c_nDepthTestDimension];
    m_pTestPixels = new float[c_nDepthTestDimension * c_nDepthTestDimension];
	memset(m_pControlPixels, 0, sizeof(float) * c_nDepthTestDimension * c_nDepthTestDimension);
	memset(m_pTestPixels, 0, sizeof(float) * c_nDepthTestDimension * c_nDepthTestDimension);
	m_afColor[0] = m_afColor[1] = m_afColor[2] = 1.0f;
	m_afFlarePos[0] = m_afFlarePos[1] = 0.0f;
	m_afFlareWinPos[0] = m_afFlareWinPos[1] = 0.0f;
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::~CLensFlare

CLensFlare::~CLensFlare()
{
    delete[] m_pControlPixels;
    delete[] m_pTestPixels;

	if (m_pDepthStagingTexture)
	{
		m_pDepthStagingTexture->Release();
		m_pDepthStagingTexture = nullptr;
	}
	LensFlareAsyncRelease(this);
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::Interpolate

float CLensFlare::Interpolate(float fStart, float fEnd, float fPercent)
{
	return fStart + (fEnd - fStart) * fPercent;
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::DrawBeforeFlare

void CLensFlare::Compute(const Vector3 & c_rv3LightDirection)
{
	CCamera* pCamera = CCameraManager::Instance().GetCurrentCamera();
	if (!pCamera)
		return;

	MatrixIdentity(&ms_matWorld);
	ms_matView = pCamera->GetViewMatrix();

	Vector3 vLightDir = c_rv3LightDirection;
	if (vLightDir.z > 0.0f)
	{
		vLightDir.x = -vLightDir.x;
		vLightDir.y = -vLightDir.y;
		vLightDir.z = -vLightDir.z;
	}
	float fLen = sqrtf(vLightDir.x * vLightDir.x + vLightDir.y * vLightDir.y + vLightDir.z * vLightDir.z);
	if (fLen < 0.001f)
	{
		SetVisible(false);
		return;
	}
	vLightDir.x /= fLen; vLightDir.y /= fLen; vLightDir.z /= fLen;

	Vector3 v3Target = pCamera->GetTarget();
	float afSunPos[3];
	afSunPos[0] = v3Target.x - vLightDir.x * 50000.0f;
	afSunPos[1] = v3Target.y - vLightDir.y * 50000.0f;
	afSunPos[2] = v3Target.z - vLightDir.z * 50000.0f;

	float fX, fY, fZ;
	ProjectPosition(afSunPos[0], afSunPos[1], afSunPos[2], &fX, &fY, &fZ);

	SetFlareLocation(fX, fY);

	Vector3 v3ToSun(-vLightDir.x, -vLightDir.y, -vLightDir.z);
	Vector3 v3CameraLook = pCamera->GetView();
	float fLookLen = sqrtf(v3CameraLook.x * v3CameraLook.x + v3CameraLook.y * v3CameraLook.y + v3CameraLook.z * v3CameraLook.z);
	if (fLookLen > 0.001f)
	{
		v3CameraLook.x /= fLookLen; v3CameraLook.y /= fLookLen; v3CameraLook.z /= fLookLen;
	}
	float fDotProduct = v3ToSun.x * v3CameraLook.x + v3ToSun.y * v3CameraLook.y + v3ToSun.z * v3CameraLook.z;
	// Keep disc/shafts while sun is in front of the camera near plane.
	// Pitch-down looks at the ground (dot can go negative) but the sun is still
	// in the world — only kill when projected sun is behind the near plane.
	const bool bInFront = (fZ > 0.0f);
	SetVisible(bInFront);

	if (ms_Viewport.Width <= 0 || ms_Viewport.Height <= 0)
		return;

	fX /= ms_Viewport.Width;
	fY /= ms_Viewport.Height;

	float fDistance = sqrtf(((0.5f - fX) * (0.5f - fX)) + ((0.5f - fY) * (0.5f - fY)));
	// Softer edge falloff so the disc doesn't vanish the moment it leaves center FOV.
	const float fDistScale = c_fDistanceScale * 0.72f;
	float fEdge = 1.0f - (fDistance * fDistScale);
	if (fEdge < 0.0f)
		fEdge = 0.0f;
	if (fEdge > 1.0f)
		fEdge = 1.0f;
	// Face fade: don't couple hard to look-dot (pitch-down killed sun+specular feel).
	// Prefer screen-edge fade; keep a soft look contribution as a floor when facing sun.
	float fFaceLook = (fDotProduct + 0.15f) / 0.85f;
	if (fFaceLook < 0.0f)
		fFaceLook = 0.0f;
	if (fFaceLook > 1.0f)
		fFaceLook = 1.0f;
	float fFace = fEdge * 0.55f + fFaceLook * 0.45f;
	if (fFace < 0.20f && bInFront)
		fFace = 0.20f; // minimum while sun is in front of camera
	if (fFace > 1.0f)
		fFace = 1.0f;
	float fBeforeBright = Interpolate(0.0f, c_fHalfMaxBright, fEdge) * fFace;
	float fAfterBright = Interpolate(0.0f, 1.0f, fEdge) * fFace;

	SetBrightnesses(fBeforeBright, fAfterBright);
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::DrawBeforeFlare

void CLensFlare::DrawBeforeFlare()
{
	if (!m_bFlareVisible || !m_bEnabled || !m_bShowMainFlare)
		return;

	if (m_SunFlareImageInstance.IsEmpty())
		return;

	float fBright = m_fBeforeBright;
	if (fBright < 0.0f)
		fBright = 0.0f;
	if (fBright > 1.0f)
		fBright = 1.0f;

	SHADERMANAGER.PushState();

	Matrix matProj;
	MatrixOrthoOffCenterRH(&matProj, 0.0f, (float)ms_Viewport.Width, (float)ms_Viewport.Height, 0.0f, -1.0f, 1.0f);

	float fSunNdc = m_fSunSize;
	if (fSunNdc < 0.04f)
		fSunNdc = 0.04f;
	if (fSunNdc > 0.14f)
		fSunNdc = 0.14f;
	float fSun = fSunNdc * ms_Viewport.Width;
	float fHeight = fSunNdc * ms_Viewport.Height;

	CGraphicTexture* pTexture = m_SunFlareImageInstance.GetTexturePointer();
	if (pTexture)
	{
		// BeginUI first (binds UI shader), THEN set screen matrices.
		// Old order set WORLD then BeginUI wiped it → sun drew at (0,0) = second "bright point".
		SHADERMANAGER.BeginUI();
		SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &matProj);
		SHADERMANAGER.SetMatrix(MATRIX_VIEW, &ms_matIdentity);
		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &ms_matIdentity);
		SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &ms_matIdentity);
		SHADERMANAGER.SetLightingEnabled(false);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
		SHADERMANAGER.SetAlphaTestEnabled(false);
		SHADERMANAGER.SetTwoTextureBlend(false);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_ONE);
		SHADERMANAGER.SetShaderResource(0, pTexture->GetD3DTexture());
		SHADERMANAGER.SetShaderResource(1, NULL);
		SHADERMANAGER.SetWaterVisualParams(0.0f, 1.0f, 0.0f);
		SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 1.0f, 0.0f);
		for (UINT slot = 0; slot < 2; ++slot)
		{
			SHADERMANAGER.SetSamplerState(slot, SAMPLER_MINFILTER, FILTER_LINEAR);
			SHADERMANAGER.SetSamplerState(slot, SAMPLER_MAGFILTER, FILTER_LINEAR);
			SHADERMANAGER.SetSamplerState(slot, SAMPLER_MIPFILTER, FILTER_LINEAR);
			SHADERMANAGER.SetSamplerState(slot, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
			SHADERMANAGER.SetSamplerState(slot, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
		}

		// Soft halo (small) + bright core — classic sun disc look
		const float cx = m_afFlareWinPos[0];
		const float cy = m_afFlareWinPos[1];
		SVertex vertices[4];

		float fCoreBright = fBright;
		if (fCoreBright < 0.0f)
			fCoreBright = 0.0f;
		if (fCoreBright > 1.0f)
			fCoreBright = 1.0f;
		// Looking into sun: flare UV near screen center — cap disc so bloom+rays don't white-out.
		{
			const float fW = (float)ms_Viewport.Width;
			const float fH = (float)ms_Viewport.Height;
			if (fW > 1.0f && fH > 1.0f)
			{
				const float fNx = m_afFlareWinPos[0] / fW - 0.5f;
				const float fNy = m_afFlareWinPos[1] / fH - 0.5f;
				const float fCd = sqrtf(fNx * fNx + fNy * fNy);
				float fCenter = 1.0f - (fCd / 0.38f);
				if (fCenter < 0.0f) fCenter = 0.0f;
				if (fCenter > 1.0f) fCenter = 1.0f;
				fCoreBright *= 1.0f - fCenter * 0.45f;
			}
		}
		if (fCoreBright < 0.02f)
		{
			SHADERMANAGER.PopState();
			return;
		}

		const float fGlow = 1.18f;
		const float fGlowA = fCoreBright * 0.28f;
		Color glowCol(1.0f, 0.96f, 0.82f, fGlowA);
		SHADERMANAGER.SetDiffuseColor(1.0f, 0.96f, 0.82f, fGlowA);
		vertices[0].x = cx - fSun * fGlow; vertices[0].y = cy - fHeight * fGlow; vertices[0].z = 0.0f; vertices[0].color = glowCol; vertices[0].u = 0.0f; vertices[0].v = 0.0f;
		vertices[1].x = cx - fSun * fGlow; vertices[1].y = cy + fHeight * fGlow; vertices[1].z = 0.0f; vertices[1].color = glowCol; vertices[1].u = 0.0f; vertices[1].v = 1.0f;
		vertices[2].x = cx + fSun * fGlow; vertices[2].y = cy - fHeight * fGlow; vertices[2].z = 0.0f; vertices[2].color = glowCol; vertices[2].u = 1.0f; vertices[2].v = 0.0f;
		vertices[3].x = cx + fSun * fGlow; vertices[3].y = cy + fHeight * fGlow; vertices[3].z = 0.0f; vertices[3].color = glowCol; vertices[3].u = 1.0f; vertices[3].v = 1.0f;
		SHADERMANAGER.CommitChanges();
		SHADERMANAGER.DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, vertices, sizeof(SVertex));

		Color color(1.0f, 0.97f, 0.88f, fCoreBright);
		SHADERMANAGER.SetDiffuseColor(1.0f, 0.97f, 0.88f, fCoreBright);
		vertices[0].x = cx - fSun; vertices[0].y = cy - fHeight; vertices[0].z = 0.0f; vertices[0].color = color; vertices[0].u = 0.0f; vertices[0].v = 0.0f;
		vertices[1].x = cx - fSun; vertices[1].y = cy + fHeight; vertices[1].z = 0.0f; vertices[1].color = color; vertices[1].u = 0.0f; vertices[1].v = 1.0f;
		vertices[2].x = cx + fSun; vertices[2].y = cy - fHeight; vertices[2].z = 0.0f; vertices[2].color = color; vertices[2].u = 1.0f; vertices[2].v = 0.0f;
		vertices[3].x = cx + fSun; vertices[3].y = cy + fHeight; vertices[3].z = 0.0f; vertices[3].color = color; vertices[3].u = 1.0f; vertices[3].v = 1.0f;
		SHADERMANAGER.CommitChanges();
		SHADERMANAGER.DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, vertices, sizeof(SVertex));
	}

	SHADERMANAGER.PopState();
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::DrawAfterFlare

void CLensFlare::DrawAfterFlare()
{
	// DX11: skip the old 1024x1024 bright-screen bar. On widescreen it becomes
	// a gray square covering half the view when looking at the sun.
	// Bloom + god rays already provide the sun wash.
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::SetMainFlare

void CLensFlare::SetMainFlare(string strSunFile, float fSunSize)
{
	if (m_bEnabled && m_bShowMainFlare)
	{
		m_fSunSize = fSunSize;
		CResource * pResource = CResourceManager::Instance().GetResourcePointer(strSunFile.c_str());

		if (!pResource || !pResource->IsType(CGraphicImage::Type()))
			return;

		m_SunFlareImageInstance.SetImagePointer(static_cast<CGraphicImage *> (pResource));
	}
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::DrawFlare

void CLensFlare::DrawFlare()
{
	// DX11: streak / hex flare sprites often show as nested dark transparent squares
	// when DDS alpha is weak (ADD blend darkens the sky around the sun).
	// Soft sun disc (DrawBeforeFlare) + godrays already give the shaft look.
	return;

	// Streak / opposite-side flares only (CFlare skips pieces near the sun disc).
	// Gives the long shaft look from the good DX11 reference without a second sun.
	if (!m_bEnabled || !m_bFlareVisible || !m_bDrawFlare || m_fAfterBright == 0.0f)
		return;

	SHADERMANAGER.PushState();

	Matrix matProj;
	MatrixOrthoOffCenterRH(&matProj, 0.0f, (float)ms_Viewport.Width, (float)ms_Viewport.Height, 0.0f, -1.0f, 1.0f);
	SHADERMANAGER.BeginUI();
	SHADERMANAGER.SetMatrix(MATRIX_PROJECTION, &matProj);
	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &ms_matIdentity);
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &ms_matIdentity);
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE0, &ms_matIdentity);
	SHADERMANAGER.SetLightingEnabled(false);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
	SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
	SHADERMANAGER.SetAlphaTestEnabled(false);
	SHADERMANAGER.SetTwoTextureBlend(false);
	SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_ONE);

	m_cFlare.Draw(m_fAfterBright,
		ms_Viewport.Width,
		ms_Viewport.Height,
		static_cast<int>(m_afFlareWinPos[0]),
		static_cast<int>(m_afFlareWinPos[1]));

	SHADERMANAGER.PopState();
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::CharacterizeFlare
void CLensFlare::CharacterizeFlare(bool bEnabled, bool bShowMainFlare, float fMaxBrightness, const Color & c_rColor)
{
	m_bEnabled = bEnabled;
	m_bShowMainFlare = bShowMainFlare;
	m_fMaxBrightness = fMaxBrightness;

	m_afColor[0] = c_rColor.r;
	m_afColor[1] = c_rColor.g;
	m_afColor[2] = c_rColor.b;
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::Initialize
void CLensFlare::Initialize(std::string strPath)
{
	if (m_bEnabled)
		m_cFlare.Init(strPath);
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::SetFlareLocation
void CLensFlare::SetFlareLocation(double dX, double dY)
{
	m_afFlareWinPos[0] = float(dX);
	m_afFlareWinPos[1] = float(dY);
	if (ms_Viewport.Width > 0 && ms_Viewport.Height > 0)
	{
		m_afFlarePos[0] = float(dX) / ms_Viewport.Width;
		m_afFlarePos[1] = float(dY) / ms_Viewport.Height;
	}
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::SetBrightnesses

void CLensFlare::SetBrightnesses(float fBeforeBright, float fAfterBright)
{
	if (m_bEnabled)
	{
	    m_fBeforeBright = fBeforeBright;
	    m_fAfterBright = fAfterBright;

		ClampBrightness();
	}
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::ReadControlPixels

void CLensFlare::ReadControlPixels()
{
	if (m_bEnabled)
		ReadDepthPixels(m_pControlPixels);
}

// v77: asynchronous depth-tile readback for sun occlusion.
// The old path did CopySubresourceRegion + blocking Map(READ) = full CPU<->GPU
// sync every 4th frame. Here: copy into a ring of 3 small staging textures and
// read finished ones with D3D11_MAP_FLAG_DO_NOT_WAIT (never blocks).
// State lives in this file (no CLensFlare layout change -> no partial-rebuild ODR risk).
namespace
{
	struct SLensFlareAsync
	{
		enum { kRing = 3 };
		ID3D11Texture2D* tex[kRing];
		bool pending[kRing];
		UINT write;
		float lastKeep;
		SLensFlareAsync() : write(0), lastKeep(1.0f)
		{
			for (int i = 0; i < kRing; ++i) { tex[i] = nullptr; pending[i] = false; }
		}
		~SLensFlareAsync()
		{
			for (int i = 0; i < kRing; ++i) { if (tex[i]) tex[i]->Release(); tex[i] = nullptr; }
		}
	};

	static std::map<const void*, SLensFlareAsync>& LensFlareAsyncMap()
	{
		static std::map<const void*, SLensFlareAsync> s_map;
		return s_map;
	}
}

static float& LensFlareLastKeep(const void* owner)
{
	return LensFlareAsyncMap()[owner].lastKeep;
}

static void LensFlareAsyncRelease(const void* owner)
{
	LensFlareAsyncMap().erase(owner);
}

static bool LensFlareAsyncReadDepth(const void* owner, const float* winPos, float* pPixels,
	ID3D11Device* pDevice, ID3D11DeviceContext* pContext, ID3D11Texture2D* pDepth, int nScreenW, int nScreenH)
{
	if (!pDevice || !pContext || !pDepth || !pPixels)
		return false;

	SLensFlareAsync& st = LensFlareAsyncMap()[owner];
	for (int i = 0; i < SLensFlareAsync::kRing; ++i)
	{
		if (st.tex[i])
			continue;
		D3D11_TEXTURE2D_DESC desc;
		ZeroMemory(&desc, sizeof(desc));
		desc.Width = c_nDepthTestDimension;
		desc.Height = c_nDepthTestDimension;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
#ifdef ENABLE_SSAO
		desc.Format = DXGI_FORMAT_R24G8_TYPELESS;
#else
		desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
#endif
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_STAGING;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
		if (FAILED(pDevice->CreateTexture2D(&desc, nullptr, &st.tex[i])))
		{
			st.tex[i] = nullptr;
			return false;
		}
		st.pending[i] = false;
	}

	const int nHalf = c_nDepthTestDimension / 2;
	int nSrcX = (int)winPos[0] - nHalf;
	int nSrcY = (int)winPos[1] - nHalf;
	if (nSrcX < 0) nSrcX = 0;
	if (nSrcY < 0) nSrcY = 0;
	if (nSrcX + c_nDepthTestDimension > nScreenW) nSrcX = nScreenW - c_nDepthTestDimension;
	if (nSrcY + c_nDepthTestDimension > nScreenH) nSrcY = nScreenH - c_nDepthTestDimension;

	const UINT justWritten = st.write;
	bool bCopied = false;
	if (nSrcX >= 0 && nSrcY >= 0 && !st.pending[justWritten])
	{
		ID3D11RenderTargetView* pRTVs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
		ID3D11DepthStencilView* pDSV = nullptr;
		pContext->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, pRTVs, &pDSV);
		pContext->OMSetRenderTargets(0, nullptr, nullptr);

		D3D11_BOX box;
		box.left = (UINT)nSrcX;
		box.top = (UINT)nSrcY;
		box.right = (UINT)(nSrcX + c_nDepthTestDimension);
		box.bottom = (UINT)(nSrcY + c_nDepthTestDimension);
		box.front = 0;
		box.back = 1;
		pContext->CopySubresourceRegion(st.tex[justWritten], 0, 0, 0, 0, pDepth, 0, &box);

		UINT nRT = 0;
		for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
			if (pRTVs[i])
				nRT = i + 1;
		pContext->OMSetRenderTargets(nRT, pRTVs, pDSV);
		for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
			if (pRTVs[i])
				pRTVs[i]->Release();
		if (pDSV)
			pDSV->Release();

		st.pending[justWritten] = true;
		st.write = (justWritten + 1) % SLensFlareAsync::kRing;
		bCopied = true;
	}

	bool bGot = false;
	for (int k = 0; k < SLensFlareAsync::kRing; ++k)
	{
		const UINT idx = (st.write + k) % SLensFlareAsync::kRing;
		if (!st.pending[idx] || (bCopied && idx == justWritten))
			continue;
		D3D11_MAPPED_SUBRESOURCE mapped;
		const HRESULT hr = pContext->Map(st.tex[idx], 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
		if (hr == DXGI_ERROR_WAS_STILL_DRAWING)
			break;
		st.pending[idx] = false;
		if (FAILED(hr))
			continue;
		for (int y = 0; y < c_nDepthTestDimension; ++y)
		{
			const DWORD* pRow = reinterpret_cast<const DWORD*>(static_cast<const BYTE*>(mapped.pData) + y * mapped.RowPitch);
			for (int x = 0; x < c_nDepthTestDimension; ++x)
				pPixels[y * c_nDepthTestDimension + x] = static_cast<float>(pRow[x] >> 8) / 16777215.0f;
		}
		pContext->Unmap(st.tex[idx], 0);
		bGot = true;
	}
	return bGot;
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::AdjustBrightness

void CLensFlare::AdjustBrightness()
{
	if (!m_bEnabled)
		return;

	m_bOccludedByNear = false;

	const int nScreenW = static_cast<int>(ms_Viewport.Width);
	const int nScreenH = static_cast<int>(ms_Viewport.Height);
	const float fWinX = m_afFlareWinPos[0];
	const float fWinY = m_afFlareWinPos[1];
	const int nHalf = c_nDepthTestDimension / 2;

	// Sun UV outside the framebuffer: depth probe would clamp to the border and
	// falsely sample mountains/trees → instant kill / flicker. Skip and treat as clear.
	const bool bOffScreen =
		(nScreenW <= 0) || (nScreenH <= 0) ||
		(fWinX < (float)nHalf) || (fWinY < (float)nHalf) ||
		(fWinX > (float)(nScreenW - nHalf - 1)) ||
		(fWinY > (float)(nScreenH - nHalf - 1));

	float fTargetKeep = 1.0f;
	if (!bOffScreen && m_bFlareVisible)
	{
		// v77: non-blocking readback. No finished copy yet -> keep last target.
		const bool bHaveDepth = LensFlareAsyncReadDepth(this, m_afFlareWinPos, m_pTestPixels,
			ms_pDevice, ms_pContext, ms_pDepthStencilBuffer, nScreenW, nScreenH);
		fTargetKeep = LensFlareLastKeep(this);
		if (bHaveDepth)
		{
		fTargetKeep = 1.0f;

		// Soft occlusion: thin trees leave sky around the sun → keep flare/shafts.
		const int nDim = c_nDepthTestDimension;
		const int nCount = nDim * nDim;
		int nValid = 0;
		int nSky = 0;
		int nNearSolid = 0; // mid/near depth = close occluder (tree/cliff face)
		for (int i = 0; i < nCount; ++i)
		{
			const float d = m_pTestPixels[i];
			if (d <= 0.0f)
				continue;
			++nValid;
			if (d >= 0.9995f)
				++nSky;
			else if (d < 0.9200f)
				++nNearSolid;
		}

		float fSkyRatio = 0.0f;
		float fNearRatio = 0.0f;
		if (nValid > 0)
		{
			fSkyRatio = (float)nSky / (float)nValid;
			fNearRatio = (float)nNearSolid / (float)nValid;
		}

		// Continuous keep factor — no hard zero (hard zero = flicker on hide↔show).
		if (nValid > 0)
		{
			fTargetKeep = 0.15f + 0.85f * fSkyRatio;
			fTargetKeep *= 1.0f - fNearRatio * 0.45f;
			if (fTargetKeep < 0.0f)
				fTargetKeep = 0.0f;
			if (fTargetKeep > 1.0f)
				fTargetKeep = 1.0f;
		}
		LensFlareLastKeep(this) = fTargetKeep;
		}
	}
	else
	{
		LensFlareLastKeep(this) = 1.0f;
	}

	// Temporal smooth: rise a bit faster than fall so uncover feels responsive,
	// but hide never pops the light in one frame.
	const float fLerpUp = 0.22f;
	const float fLerpDown = 0.10f;
	const float fLerp = (fTargetKeep > m_fOcclusionSmooth) ? fLerpUp : fLerpDown;
	m_fOcclusionSmooth += (fTargetKeep - m_fOcclusionSmooth) * fLerp;

	// Only mark "hard occluded" when smooth has settled very low (godrays can dim).
	m_bOccludedByNear = (m_fOcclusionSmooth < 0.08f);

	m_fAfterBright *= m_fOcclusionSmooth;
	m_fBeforeBright *= m_fOcclusionSmooth;
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::ReadDepthPixels

void CLensFlare::ReadDepthPixels(float * pPixels)
{
	if (!ms_pDevice || !ms_pContext || !ms_pDepthStencilBuffer)
		return;

	if (!m_pDepthStagingTexture)
	{
		D3D11_TEXTURE2D_DESC desc;
		ZeroMemory(&desc, sizeof(desc));
		desc.Width = c_nDepthTestDimension;
		desc.Height = c_nDepthTestDimension;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
#ifdef ENABLE_SSAO
		desc.Format = DXGI_FORMAT_R24G8_TYPELESS;
#else
		desc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
#endif
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_STAGING;
		desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;

		HRESULT hr = ms_pDevice->CreateTexture2D(&desc, nullptr, &m_pDepthStagingTexture);
		if (FAILED(hr))
			return;
	}

	// Compute source region centered on sun screen position
	int nCenterX = static_cast<int>(m_afFlareWinPos[0]);
	int nCenterY = static_cast<int>(m_afFlareWinPos[1]);
	int nHalf = c_nDepthTestDimension / 2;

	int nSrcX = nCenterX - nHalf;
	int nSrcY = nCenterY - nHalf;

	// Clamp to screen bounds
	int nScreenW = static_cast<int>(ms_Viewport.Width);
	int nScreenH = static_cast<int>(ms_Viewport.Height);

	if (nSrcX < 0) nSrcX = 0;
	if (nSrcY < 0) nSrcY = 0;
	if (nSrcX + c_nDepthTestDimension > nScreenW) nSrcX = nScreenW - c_nDepthTestDimension;
	if (nSrcY + c_nDepthTestDimension > nScreenH) nSrcY = nScreenH - c_nDepthTestDimension;

	if (nSrcX < 0 || nSrcY < 0)
		return;

	// Must unbind depth as OM target before CopySubresourceRegion (D3D11 rule)
	ID3D11RenderTargetView* pRTVs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
	ID3D11DepthStencilView* pDSV = nullptr;
	ms_pContext->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, pRTVs, &pDSV);
	ms_pContext->OMSetRenderTargets(0, nullptr, nullptr);

	// Copy sub-region from depth buffer to staging texture
	D3D11_BOX srcBox;
	srcBox.left = nSrcX;
	srcBox.top = nSrcY;
	srcBox.right = nSrcX + c_nDepthTestDimension;
	srcBox.bottom = nSrcY + c_nDepthTestDimension;
	srcBox.front = 0;
	srcBox.back = 1;

	ms_pContext->CopySubresourceRegion(m_pDepthStagingTexture, 0, 0, 0, 0,
		ms_pDepthStencilBuffer, 0, &srcBox);

	// Restore RT/DSV
	UINT nRT = 0;
	for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
	{
		if (pRTVs[i])
			nRT = i + 1;
	}
	ms_pContext->OMSetRenderTargets(nRT, pRTVs, pDSV);
	for (UINT i = 0; i < D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT; ++i)
	{
		if (pRTVs[i])
			pRTVs[i]->Release();
	}
	if (pDSV)
		pDSV->Release();

	// Map and read depth values
	D3D11_MAPPED_SUBRESOURCE mapped;
	HRESULT hr = ms_pContext->Map(m_pDepthStagingTexture, 0, D3D11_MAP_READ, 0, &mapped);
	if (FAILED(hr))
		return;

	for (int y = 0; y < c_nDepthTestDimension; ++y)
	{
		const DWORD* pRow = reinterpret_cast<const DWORD*>(
			static_cast<const BYTE*>(mapped.pData) + y * mapped.RowPitch);

		for (int x = 0; x < c_nDepthTestDimension; ++x)
		{
			DWORD dwDepthStencil = pRow[x];
			// Extract 24-bit depth and normalize to [0,1]
			pPixels[y * c_nDepthTestDimension + x] = static_cast<float>(dwDepthStencil >> 8) / 16777215.0f;
		}
	}

	ms_pContext->Unmap(m_pDepthStagingTexture, 0);
}

///////////////////////////////////////////////////////////////////////
//	CLensFlare::ClampBrightness

void CLensFlare::ClampBrightness()
{
	// before
    if (m_fBeforeBright < 0.0f)
        m_fBeforeBright = 0.0f;
    else if (m_fBeforeBright > 1.0f)
        m_fBeforeBright = 1.0f;

	m_fBeforeBright *= m_fMaxBrightness;

    if (m_fAfterBright < 0.0f)
        m_fAfterBright = 0.0f;
    else if (m_fAfterBright > 1.0f)
        m_fAfterBright = 1.0f;

	m_fAfterBright *= m_fMaxBrightness;
}

///////////////////////////////////////////////////////////////////////
//	CFlare implementation
///////////////////////////////////////////////////////////////////////

///////////////////////////////////////////////////////////////////////
//	CFlare::CFlare

CFlare::CFlare()
{
}

///////////////////////////////////////////////////////////////////////
//	CFlare::~CFlare

CFlare::~CFlare()
{
}

///////////////////////////////////////////////////////////////////////
//	CFlare::Init

void CFlare::Init(std::string strPath)
{
	int i = 0;

	while (g_strFiles[i] != "")
	{
		CResource * pResource = CResourceManager::Instance().GetResourcePointer((strPath + "/" + string(g_strFiles[i])).c_str());

		if (!pResource->IsType(CGraphicImage::Type()))
			assert(false);

		SFlarePiece * pPiece = new SFlarePiece;

		pPiece->m_imageInstance.SetImagePointer(static_cast<CGraphicImage *> (pResource));
		pPiece->m_fPosition = g_fPosition[i];
		pPiece->m_fWidth = g_fWidth[i];
		pPiece->m_pColor = g_afColors[i];

		m_vFlares.push_back(pPiece);
		i++;
	}
}

///////////////////////////////////////////////////////////////////////
//	CFlare::Draw
void CFlare::Draw(float fBrightScale, int nWidth, int nHeight, int nX, int nY)
{
	SHADERMANAGER.PushState();

	SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_ONE);
	SHADERMANAGER.SetShaderResource(1, nullptr);
	SHADERMANAGER.BeginUI();
	SHADERMANAGER.SetWaterVisualParams(0.0f, 1.0f, 0.0f);
	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 1.0f, 0.0f);
	for (UINT slot = 0; slot < 2; ++slot)
	{
		SHADERMANAGER.SetSamplerState(slot, SAMPLER_MINFILTER, FILTER_LINEAR);
		SHADERMANAGER.SetSamplerState(slot, SAMPLER_MAGFILTER, FILTER_LINEAR);
		SHADERMANAGER.SetSamplerState(slot, SAMPLER_MIPFILTER, FILTER_LINEAR);
		SHADERMANAGER.SetSamplerState(slot, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
		SHADERMANAGER.SetSamplerState(slot, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	}

	float fDX = float(nX) - float(nWidth) / 2.0f;
	float fDY = float(nY) - float(nHeight) / 2.0f;
	float fScale = float(nWidth) / 1024.0f;
	if (fScale < 1.0f)
		fScale = 1.0f;
	if (fScale > 1.85f)
		fScale = 1.85f;
	if (fBrightScale < 0.0f)
		fBrightScale = 0.0f;

	for (unsigned int i = 0; i < m_vFlares.size(); ++i)
	{
		// Pieces with position ~ -0.5 sit right next to the main sun and look like a
		// second soft "bright point". Keep only flares toward screen center / opposite.
		if (m_vFlares[i]->m_fPosition < -0.20f)
			continue;

		float fCenterX = float(nX) - (m_vFlares[i]->m_fPosition + 1.0f) * fDX;
		float fCenterY = float(nY) - (m_vFlares[i]->m_fPosition + 1.0f) * fDY;
		float fW = m_vFlares[i]->m_fWidth * fScale;

		Color flareColor(
			m_vFlares[i]->m_pColor[0] * fBrightScale,
			m_vFlares[i]->m_pColor[1] * fBrightScale,
			m_vFlares[i]->m_pColor[2] * fBrightScale,
			m_vFlares[i]->m_pColor[3] * fBrightScale);

		CGraphicTexture* pFlareTexture = m_vFlares[i]->m_imageInstance.GetTexturePointer();
		if (!pFlareTexture)
			continue;

		SHADERMANAGER.SetShaderResource(0, pFlareTexture->GetD3DTexture());

		TVertex vertices[4];

		vertices[0].u = 0.0f; vertices[0].v = 0.0f;
		vertices[0].x = fCenterX - fW; vertices[0].y = fCenterY - fW; vertices[0].z = 0.0f;
		vertices[0].color = flareColor;

		vertices[1].u = 0.0f; vertices[1].v = 1.0f;
		vertices[1].x = fCenterX - fW; vertices[1].y = fCenterY + fW; vertices[1].z = 0.0f;
		vertices[1].color = flareColor;

		vertices[2].u = 1.0f; vertices[2].v = 0.0f;
		vertices[2].x = fCenterX + fW; vertices[2].y = fCenterY - fW; vertices[2].z = 0.0f;
		vertices[2].color = flareColor;

		vertices[3].u = 1.0f; vertices[3].v = 1.0f;
		vertices[3].x = fCenterX + fW; vertices[3].y = fCenterY + fW; vertices[3].z = 0.0f;
		vertices[3].color = flareColor;

		SHADERMANAGER.CommitChanges();
		SHADERMANAGER.DrawDynamic(TOPOLOGY_TRIANGLESTRIP, 2, vertices, sizeof(TVertex));
	}

	SHADERMANAGER.PopState();
}
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec
