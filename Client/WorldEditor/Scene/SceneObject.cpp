#include "StdAfx.h"

#include "../WorldEditor.h"
#include "../../EterLib/Camera.h"
#include "../../EterGrnLib/Material.h"
#include "../MainFrm.h"

void CSceneObject::UpdateActorInstanceMotion()
{
	m_ActorInstanceAccessor.SetMotionData (m_pObjectData->GetMotionDataPointer());
	m_ActorInstanceAccessor.SetMotion();
}

void CSceneObject::OnUpdate()
{
	static float bit_more = 0;
	static int s_iLastTime = timeGetTime();
	int iCurrentTime = timeGetTime();
	float fElapsedTime = (iCurrentTime - s_iLastTime) / 1000.0f;

	const float fSpecularStep = fElapsedTime * 0.42f;
	CGrannyMaterial::TranslateSpecularMatrix (fSpecularStep, fSpecularStep, 0.0f);

	fElapsedTime *= m_fMotionSpeed;
	s_iLastTime = iCurrentTime;

	D3DXMATRIX matIdentity;
	D3DXMatrixIdentity (&matIdentity);

	const BOOL bGr2Anim = m_ActorInstanceAccessor.IsBodyGr2AnimationPlaying();
	if (!bGr2Anim)
		m_ActorInstanceAccessor.SetLocalTime (m_fLocalTime - fmod (m_fLocalTime, float (1 / 60.0)) + 0.001f);
	m_ActorInstanceAccessor.Update();
	m_ActorInstanceAccessor.Deform();
	m_ActorInstanceAccessor.UpdateAttachingInstances();
	m_ActorInstanceAccessor.UpdateAttachingObject();

	if (m_pObjectData->isMotionThing())
		if (m_isPlay)
		{
			fElapsedTime += bit_more;
			while (fElapsedTime >= 1.0f / 60)
			{
				SendLocalTimeToObserver (m_fDuration, m_fLocalTime);
				if (!bGr2Anim)
				{
					m_ActorInstanceAccessor.SetLocalTime (m_fLocalTime);
					m_ActorInstanceAccessor.Deform();
				}
				m_ActorInstanceAccessor.MotionEventProcess();
				m_ActorInstanceAccessor.UpdateAttachingInstances();
				m_fLocalTime += 1.0f / 60;
				fElapsedTime -= 1.0f / 60;
			}
			bit_more = fElapsedTime;

			CRaceMotionDataAccessor * pMotionData = m_pObjectData->GetMotionDataPointer();
			if (pMotionData->IsLoopMotion())
			{
				if (m_fLocalTime > pMotionData->GetLoopEndTime())
				{
					if (m_icurLoopCount > 1 || m_icurLoopCount == -1)
					{
						if (m_icurLoopCount > 1)
						{
							--m_icurLoopCount;
						}
						SetLocalTime (pMotionData->GetLoopStartTime());
					}
				}
			}

			if (m_fLocalTime > m_fDuration)
			{
				m_icurLoopCount = m_pObjectData->GetMotionDataPointer()->GetLoopCount();
				SetLocalTime (0.0f);
				if (!m_isLoop)
				{
					m_isPlay = false;
					SendStopToObserver();
				}
			}
		}

	CFlyingManager::Instance().Update();
	CEffectManager::Instance().Update();
}

void CSceneObject::SelectData (NRaceData::TAttachingData * pAttachingData)
{
	m_pSelectedAttachingData = pAttachingData;
}

int GetOperation (int iOperation)
{
	return iOperation + 1;
}

void CSceneObject::OnRenderUI (float fx, float fy)
{
}

static void ApplyScreenshotBackgroundAlpha (LPDIRECT3DSURFACE9 pSurface)
{
	D3DSURFACE_DESC kDesc;
	if (FAILED (pSurface->GetDesc (&kDesc)))
		return;

	D3DLOCKED_RECT kLocked;
	if (FAILED (pSurface->LockRect (&kLocked, nullptr, 0)))
		return;

	for (UINT y = 0; y < kDesc.Height; ++y)
	{
		unsigned char* pRow = static_cast<unsigned char*> (kLocked.pBits) + y * kLocked.Pitch;
		for (UINT x = 0; x < kDesc.Width; ++x)
		{
			unsigned char* pPixel = pRow + x * 4;
			const int iBrightness = (int) pPixel[0] + (int) pPixel[1] + (int) pPixel[2];
			if (iBrightness == 0)
				pPixel[3] = 0;
			else if (iBrightness < 48)
				pPixel[3] = (unsigned char) ((iBrightness * 255) / 48);
			else
				pPixel[3] = 255;
		}
	}

	pSurface->UnlockRect();
}

static const char* GetColorGradeShader()
{
	return R"COLORFX(
texture SceneTex;
sampler SceneSampler = sampler_state
{
    Texture = <SceneTex>;
    MinFilter = Linear;
    MagFilter = Linear;
    MipFilter = None;
    AddressU = Clamp;
    AddressV = Clamp;
};
float g_fBrightness = 0.0f;
float g_fSaturation = 1.0f;
float g_fContrast = 1.0f;
float g_fHue = 0.0f;
float g_fVibrance = 1.0f;
float g_fSharpness = 0.0f;
float2 g_vTexelSize = float2(1.0f / 1024.0f, 1.0f / 768.0f);
static const float3 LuminanceWeights = float3(0.299f, 0.587f, 0.114f);
float3 RGBtoHSV(float3 c)
{
    float4 K = float4(0.0f, -1.0f / 3.0f, 2.0f / 3.0f, -1.0f);
    float4 p = lerp(float4(c.bg, K.wz), float4(c.gb, K.xy), step(c.b, c.g));
    float4 q = lerp(float4(p.xyw, c.r), float4(c.r, p.yzx), step(p.x, c.r));
    float d = q.x - min(q.w, q.y);
    float e = 1.0e-10f;
    return float3(abs(q.z + (q.w - q.y) / (6.0f * d + e)), d / (q.x + e), q.x);
}
float3 HSVtoRGB(float3 c)
{
    float4 K = float4(1.0f, 2.0f / 3.0f, 1.0f / 3.0f, 3.0f);
    float3 p = abs(frac(c.xxx + K.xyz) * 6.0f - K.www);
    return c.z * lerp(K.xxx, saturate(p - K.xxx), c.y);
}
float4 PS_ColorSettings(float2 texCoord : TEXCOORD0) : COLOR
{
    float4 color = tex2D(SceneSampler, texCoord);
    float3 colorUp = tex2D(SceneSampler, texCoord + float2(0.0f, -g_vTexelSize.y)).rgb;
    float3 colorDown = tex2D(SceneSampler, texCoord + float2(0.0f, g_vTexelSize.y)).rgb;
    float3 colorLeft = tex2D(SceneSampler, texCoord + float2(-g_vTexelSize.x, 0.0f)).rgb;
    float3 colorRight = tex2D(SceneSampler, texCoord + float2(g_vTexelSize.x, 0.0f)).rgb;
    float3 blur = (colorUp + colorDown + colorLeft + colorRight) * 0.25f;
    color.rgb += (color.rgb - blur) * g_fSharpness;
    color.rgb += g_fBrightness;
    if (abs(g_fHue) > 0.01f)
    {
        float3 hsv = RGBtoHSV(color.rgb);
        hsv.x += g_fHue / 360.0f;
        hsv.x = frac(hsv.x);
        color.rgb = HSVtoRGB(hsv);
    }
    float luminance = dot(color.rgb, LuminanceWeights);
    color.rgb = lerp(float3(luminance, luminance, luminance), color.rgb, g_fSaturation);
    if (abs(g_fVibrance - 1.0f) > 0.01f)
    {
        float maxColor = max(color.r, max(color.g, color.b));
        float minColor = min(color.r, min(color.g, color.b));
        float colorSat = (maxColor - minColor) / (maxColor + 0.001f);
        float vibranceAmount = (1.0f - colorSat) * (g_fVibrance - 1.0f);
        color.rgb = lerp(float3(luminance, luminance, luminance), color.rgb, 1.0f + vibranceAmount);
    }
    color.rgb = ((color.rgb - 0.5f) * g_fContrast) + 0.5f;
    color.rgb = saturate(color.rgb);
    return color;
}
technique ColorSettings
{
    pass P0
    {
        PixelShader = compile ps_3_0 PS_ColorSettings();
    }
}
)COLORFX";
}

struct SGradeTarget
{
	LPDIRECT3DTEXTURE9 pColor;
	LPDIRECT3DSURFACE9 pColorSurface;
	LPDIRECT3DSURFACE9 pDepth;
	UINT uWidth;
	UINT uHeight;
	bool bStencil;
};

static void ReleaseGradeTarget (SGradeTarget * pTarget)
{
	if (!pTarget)
		return;
	if (pTarget->pColorSurface)
	{
		pTarget->pColorSurface->Release();
		pTarget->pColorSurface = nullptr;
	}
	if (pTarget->pDepth)
	{
		pTarget->pDepth->Release();
		pTarget->pDepth = nullptr;
	}
	if (pTarget->pColor)
	{
		pTarget->pColor->Release();
		pTarget->pColor = nullptr;
	}
	pTarget->uWidth = 0;
	pTarget->uHeight = 0;
	pTarget->bStencil = false;
}

static bool CreateGradeTarget (LPDIRECT3DDEVICE9 pDevice, SGradeTarget * pTarget, UINT uWidth, UINT uHeight, bool bDepth = true)
{
	ReleaseGradeTarget (pTarget);
	if (!pDevice || uWidth < 1 || uHeight < 1)
		return false;
	if (FAILED (pDevice->CreateTexture (uWidth, uHeight, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &pTarget->pColor, nullptr)))
		return false;
	if (FAILED (pTarget->pColor->GetSurfaceLevel (0, &pTarget->pColorSurface)))
	{
		ReleaseGradeTarget (pTarget);
		return false;
	}
	if (!bDepth)
	{
		pTarget->uWidth = uWidth;
		pTarget->uHeight = uHeight;
		return true;
	}

	const D3DFORMAT akFormat[] = { D3DFMT_D24S8, D3DFMT_D24X4S4, D3DFMT_D15S1, D3DFMT_D24X8, D3DFMT_D16 };
	for (int i = 0; i < 5; ++i)
	{
		if (SUCCEEDED (pDevice->CreateDepthStencilSurface (uWidth, uHeight, akFormat[i], D3DMULTISAMPLE_NONE, 0, FALSE, &pTarget->pDepth, nullptr)))
		{
			pTarget->uWidth = uWidth;
			pTarget->uHeight = uHeight;
			pTarget->bStencil = (i < 3);
			return true;
		}
	}

	ReleaseGradeTarget (pTarget);
	return false;
}

static bool EnsureGradeTarget (LPDIRECT3DDEVICE9 pDevice, SGradeTarget * pTarget, UINT uWidth, UINT uHeight, bool bForce)
{
	if (!bForce && pTarget->pColor && pTarget->pColorSurface && pTarget->pDepth && pTarget->uWidth == uWidth && pTarget->uHeight == uHeight)
		return true;
	return CreateGradeTarget (pDevice, pTarget, uWidth, uHeight, true);
}

static bool EnsureGradeColor (LPDIRECT3DDEVICE9 pDevice, SGradeTarget * pTarget, UINT uWidth, UINT uHeight, bool bForce)
{
	if (!bForce && pTarget->pColor && pTarget->pColorSurface && !pTarget->pDepth && pTarget->uWidth == uWidth && pTarget->uHeight == uHeight)
		return true;
	return CreateGradeTarget (pDevice, pTarget, uWidth, uHeight, false);
}

static UINT ChooseScreenshotScale (LPDIRECT3DDEVICE9 pDevice, UINT uWidth, UINT uHeight)
{
	UINT uMaxW = 8192;
	UINT uMaxH = 8192;
	D3DCAPS9 kCaps;
	if (pDevice && SUCCEEDED (pDevice->GetDeviceCaps (&kCaps)))
	{
		if (kCaps.MaxTextureWidth > 0 && kCaps.MaxTextureWidth < uMaxW)
			uMaxW = kCaps.MaxTextureWidth;
		if (kCaps.MaxTextureHeight > 0 && kCaps.MaxTextureHeight < uMaxH)
			uMaxH = kCaps.MaxTextureHeight;
	}

	const UINT auScale[4] = { 4, 3, 2, 1 };
	for (int i = 0; i < 4; ++i)
	{
		if (uWidth <= uMaxW / auScale[i] && uHeight <= uMaxH / auScale[i])
			return auScale[i];
	}
	return 1;
}

static ID3DXEffect * EnsureColorShader (LPDIRECT3DDEVICE9 pDevice)
{
	static ID3DXEffect * s_pEffect = nullptr;
	static bool s_bFailed = false;
	if (s_pEffect)
		return s_pEffect;
	if (s_bFailed || !pDevice)
		return nullptr;

	const char * c_szShader = GetColorGradeShader();
	ID3DXBuffer * pErrors = nullptr;
	HRESULT hr = D3DXCreateEffect (pDevice, c_szShader, (UINT) strlen (c_szShader), nullptr, nullptr, 0, nullptr, &s_pEffect, &pErrors);
	if (FAILED (hr))
	{
		std::string strShader = c_szShader;
		const size_t nProfile = strShader.find ("ps_3_0");
		if (nProfile != std::string::npos)
			strShader.replace (nProfile, 6, "ps_2_0");
		if (pErrors)
			pErrors->Release();
		pErrors = nullptr;
		hr = D3DXCreateEffect (pDevice, strShader.c_str(), (UINT) strShader.size(), nullptr, nullptr, 0, nullptr, &s_pEffect, &pErrors);
	}
	if (FAILED (hr) || !s_pEffect)
	{
		if (pErrors)
		{
			TraceError ("Color grade shader: %s", (const char *) pErrors->GetBufferPointer());
			pErrors->Release();
		}
		else
			TraceError ("Color grade shader failed to compile.");
		s_pEffect = nullptr;
		s_bFailed = true;
		return nullptr;
	}
	if (pErrors)
		pErrors->Release();
	return s_pEffect;
}

struct SGradeVertex
{
	float x, y, z, rhw;
	float u, v;
};

static void FillGradeQuad (SGradeVertex * pVertex, float fLeft, float fTop, float fWidth, float fHeight)
{
	const float fX0 = fLeft - 0.5f;
	const float fY0 = fTop - 0.5f;
	const float fX1 = fLeft + fWidth - 0.5f;
	const float fY1 = fTop + fHeight - 0.5f;
	pVertex[0].x = fX0;
	pVertex[0].y = fY0;
	pVertex[0].z = 0.0f;
	pVertex[0].rhw = 1.0f;
	pVertex[0].u = 0.0f;
	pVertex[0].v = 0.0f;
	pVertex[1].x = fX1;
	pVertex[1].y = fY0;
	pVertex[1].z = 0.0f;
	pVertex[1].rhw = 1.0f;
	pVertex[1].u = 1.0f;
	pVertex[1].v = 0.0f;
	pVertex[2].x = fX0;
	pVertex[2].y = fY1;
	pVertex[2].z = 0.0f;
	pVertex[2].rhw = 1.0f;
	pVertex[2].u = 0.0f;
	pVertex[2].v = 1.0f;
	pVertex[3].x = fX1;
	pVertex[3].y = fY1;
	pVertex[3].z = 0.0f;
	pVertex[3].rhw = 1.0f;
	pVertex[3].u = 1.0f;
	pVertex[3].v = 1.0f;
}

static void RestoreDrawDecl (LPDIRECT3DDEVICE9 pDevice, DWORD dwFVF, LPDIRECT3DVERTEXSHADER9 pShader)
{
	if (pShader)
	{
		pDevice->SetVertexShader (pShader);
		pShader->Release();
	}
	else
		pDevice->SetFVF (dwFVF);
}

static bool RunColorShader (LPDIRECT3DDEVICE9 pDevice, LPDIRECT3DTEXTURE9 pSource, float fBrightness, float fSaturation, float fContrast, float fHue, float fVibrance, float fSharpness, UINT uWidth, UINT uHeight)
{
	ID3DXEffect * pEffect = EnsureColorShader (pDevice);
	if (!pEffect || !pSource || uWidth < 1 || uHeight < 1)
		return false;

	pEffect->SetTechnique ("ColorSettings");
	pEffect->SetTexture ("SceneTex", pSource);
	pEffect->SetFloat ("g_fBrightness", fBrightness);
	pEffect->SetFloat ("g_fSaturation", fSaturation);
	pEffect->SetFloat ("g_fContrast", fContrast);
	pEffect->SetFloat ("g_fHue", fHue);
	pEffect->SetFloat ("g_fVibrance", fVibrance);
	pEffect->SetFloat ("g_fSharpness", fSharpness);
	const D3DXVECTOR4 vTexel (1.0f / (float) uWidth, 1.0f / (float) uHeight, 0.0f, 0.0f);
	pEffect->SetVector ("g_vTexelSize", &vTexel);

	STATEMANAGER.SaveRenderState (D3DRS_ZENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_ZWRITEENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_ALPHABLENDENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_ALPHATESTENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_CULLMODE, D3DCULL_NONE);
	STATEMANAGER.SaveRenderState (D3DRS_COLORWRITEENABLE, 0x0000000F);
	STATEMANAGER.SaveRenderState (D3DRS_STENCILENABLE, FALSE);

	DWORD dwFVF = 0;
	LPDIRECT3DVERTEXSHADER9 pShader = nullptr;
	pDevice->GetFVF (&dwFVF);
	pDevice->GetVertexShader (&pShader);

	UINT uPasses = 0;
	bool bDrew = false;
	if (SUCCEEDED (pEffect->Begin (&uPasses, 0)))
	{
		for (UINT i = 0; i < uPasses; ++i)
		{
			if (FAILED (pEffect->BeginPass (i)))
				continue;
			SGradeVertex aVertex[4];
			FillGradeQuad (aVertex, 0.0f, 0.0f, (float) uWidth, (float) uHeight);
			pDevice->SetFVF (D3DFVF_XYZRHW | D3DFVF_TEX1);
			pDevice->DrawPrimitiveUP (D3DPT_TRIANGLESTRIP, 2, aVertex, sizeof (SGradeVertex));
			pEffect->EndPass();
			bDrew = true;
		}
		pEffect->End();
	}
	RestoreDrawDecl (pDevice, dwFVF, pShader);

	STATEMANAGER.RestoreRenderState (D3DRS_STENCILENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_COLORWRITEENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_CULLMODE);
	STATEMANAGER.RestoreRenderState (D3DRS_ALPHATESTENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ALPHABLENDENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ZWRITEENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ZENABLE);
	return bDrew;
}

static const char * GetRecoverShader()
{
	return R"RECOVERFX(
texture BlackTex;
texture WhiteTex;
sampler BlackSampler = sampler_state
{
    Texture = <BlackTex>;
    MinFilter = Point;
    MagFilter = Point;
    MipFilter = None;
    AddressU = Clamp;
    AddressV = Clamp;
};
sampler WhiteSampler = sampler_state
{
    Texture = <WhiteTex>;
    MinFilter = Point;
    MagFilter = Point;
    MipFilter = None;
    AddressU = Clamp;
    AddressV = Clamp;
};
float4 PS_Recover(float2 uv : TEXCOORD0) : COLOR0
{
    float3 black = tex2D(BlackSampler, uv).rgb * 255.0;
    float3 white = tex2D(WhiteSampler, uv).rgb * 255.0;
    float3 delta = white - black;
    float transmission = min(delta.r, min(delta.g, delta.b));
    float covered = clamp(255.0 - transmission, 0.0, 255.0);
    float alpha = max(max(black.r, max(black.g, black.b)), covered);
    float keep = step(0.5, alpha);
    float3 straight = saturate((black * 255.0 + alpha * 0.5) / max(alpha * 255.0, 0.001));
    return float4(straight * keep, (alpha / 255.0) * keep);
}
technique RecoverAlpha
{
    pass P0
    {
        PixelShader = compile ps_3_0 PS_Recover();
    }
}
)RECOVERFX";
}

static ID3DXEffect * EnsureRecoverShader (LPDIRECT3DDEVICE9 pDevice)
{
	static ID3DXEffect * s_pEffect = nullptr;
	static bool s_bFailed = false;
	if (s_pEffect)
		return s_pEffect;
	if (s_bFailed || !pDevice)
		return nullptr;

	const char * c_szShader = GetRecoverShader();
	ID3DXBuffer * pErrors = nullptr;
	HRESULT hr = D3DXCreateEffect (pDevice, c_szShader, (UINT) strlen (c_szShader), nullptr, nullptr, 0, nullptr, &s_pEffect, &pErrors);
	if (FAILED (hr))
	{
		std::string strShader = c_szShader;
		const size_t nProfile = strShader.find ("ps_3_0");
		if (nProfile != std::string::npos)
			strShader.replace (nProfile, 6, "ps_2_0");
		if (pErrors)
			pErrors->Release();
		pErrors = nullptr;
		hr = D3DXCreateEffect (pDevice, strShader.c_str(), (UINT) strShader.size(), nullptr, nullptr, 0, nullptr, &s_pEffect, &pErrors);
	}
	if (FAILED (hr) || !s_pEffect)
	{
		if (pErrors)
		{
			TraceError ("Effect alpha recover: %s", (const char *) pErrors->GetBufferPointer());
			pErrors->Release();
		}
		else
			TraceError ("Effect alpha recover failed to compile.");
		s_pEffect = nullptr;
		s_bFailed = true;
		return nullptr;
	}
	if (pErrors)
		pErrors->Release();
	return s_pEffect;
}

static bool RunRecoverShader (LPDIRECT3DDEVICE9 pDevice, LPDIRECT3DTEXTURE9 pBlack, LPDIRECT3DTEXTURE9 pWhite, UINT uWidth, UINT uHeight)
{
	ID3DXEffect * pEffect = EnsureRecoverShader (pDevice);
	if (!pEffect || !pBlack || !pWhite || uWidth < 1 || uHeight < 1)
		return false;

	pEffect->SetTechnique ("RecoverAlpha");
	pEffect->SetTexture ("BlackTex", pBlack);
	pEffect->SetTexture ("WhiteTex", pWhite);

	STATEMANAGER.SaveRenderState (D3DRS_ZENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_ZWRITEENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_ALPHABLENDENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_ALPHATESTENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_CULLMODE, D3DCULL_NONE);
	STATEMANAGER.SaveRenderState (D3DRS_COLORWRITEENABLE, 0x0000000F);
	STATEMANAGER.SaveRenderState (D3DRS_STENCILENABLE, FALSE);

	DWORD dwFVF = 0;
	LPDIRECT3DVERTEXSHADER9 pShader = nullptr;
	pDevice->GetFVF (&dwFVF);
	pDevice->GetVertexShader (&pShader);

	UINT uPasses = 0;
	bool bDrew = false;
	if (SUCCEEDED (pEffect->Begin (&uPasses, 0)))
	{
		for (UINT i = 0; i < uPasses; ++i)
		{
			if (FAILED (pEffect->BeginPass (i)))
				continue;
			SGradeVertex aVertex[4];
			FillGradeQuad (aVertex, 0.0f, 0.0f, (float) uWidth, (float) uHeight);
			pDevice->SetFVF (D3DFVF_XYZRHW | D3DFVF_TEX1);
			pDevice->DrawPrimitiveUP (D3DPT_TRIANGLESTRIP, 2, aVertex, sizeof (SGradeVertex));
			pEffect->EndPass();
			bDrew = true;
		}
		pEffect->End();
	}
	RestoreDrawDecl (pDevice, dwFVF, pShader);

	STATEMANAGER.RestoreRenderState (D3DRS_STENCILENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_COLORWRITEENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_CULLMODE);
	STATEMANAGER.RestoreRenderState (D3DRS_ALPHATESTENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ALPHABLENDENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ZWRITEENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ZENABLE);
	return bDrew;
}

static void CompositeGrade (LPDIRECT3DDEVICE9 pDevice, LPDIRECT3DTEXTURE9 pTexture, const D3DVIEWPORT9 & kViewport)
{
	STATEMANAGER.SaveTextureStageState (0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	STATEMANAGER.SaveTextureStageState (0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	STATEMANAGER.SaveTextureStageState (0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	STATEMANAGER.SaveTextureStageState (0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	STATEMANAGER.SaveTextureStageState (1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	STATEMANAGER.SaveTextureStageState (1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
	STATEMANAGER.SaveRenderState (D3DRS_ALPHABLENDENABLE, TRUE);
	STATEMANAGER.SaveRenderState (D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	STATEMANAGER.SaveRenderState (D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	STATEMANAGER.SaveRenderState (D3DRS_ZENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_ZWRITEENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_ALPHATESTENABLE, FALSE);
	STATEMANAGER.SaveRenderState (D3DRS_CULLMODE, D3DCULL_NONE);
	STATEMANAGER.SaveRenderState (D3DRS_COLORWRITEENABLE, 0x0000000F);
	STATEMANAGER.SaveRenderState (D3DRS_STENCILENABLE, FALSE);
	STATEMANAGER.SaveSamplerState (0, D3DSAMP_MINFILTER, D3DTEXF_POINT);
	STATEMANAGER.SaveSamplerState (0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
	STATEMANAGER.SaveSamplerState (0, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
	STATEMANAGER.SaveSamplerState (0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
	STATEMANAGER.SaveSamplerState (0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
	STATEMANAGER.SetTexture (0, pTexture);
	STATEMANAGER.SetTexture (1, nullptr);

	DWORD dwFVF = 0;
	LPDIRECT3DVERTEXSHADER9 pShader = nullptr;
	pDevice->GetFVF (&dwFVF);
	pDevice->GetVertexShader (&pShader);
	SGradeVertex aVertex[4];
	FillGradeQuad (aVertex, (float) kViewport.X, (float) kViewport.Y, (float) kViewport.Width, (float) kViewport.Height);
	pDevice->SetFVF (D3DFVF_XYZRHW | D3DFVF_TEX1);
	pDevice->DrawPrimitiveUP (D3DPT_TRIANGLESTRIP, 2, aVertex, sizeof (SGradeVertex));
	RestoreDrawDecl (pDevice, dwFVF, pShader);

	STATEMANAGER.SetTexture (0, nullptr);
	STATEMANAGER.RestoreSamplerState (0, D3DSAMP_ADDRESSV);
	STATEMANAGER.RestoreSamplerState (0, D3DSAMP_ADDRESSU);
	STATEMANAGER.RestoreSamplerState (0, D3DSAMP_MIPFILTER);
	STATEMANAGER.RestoreSamplerState (0, D3DSAMP_MAGFILTER);
	STATEMANAGER.RestoreSamplerState (0, D3DSAMP_MINFILTER);
	STATEMANAGER.RestoreRenderState (D3DRS_STENCILENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_COLORWRITEENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_CULLMODE);
	STATEMANAGER.RestoreRenderState (D3DRS_ALPHATESTENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ZWRITEENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_ZENABLE);
	STATEMANAGER.RestoreRenderState (D3DRS_DESTBLEND);
	STATEMANAGER.RestoreRenderState (D3DRS_SRCBLEND);
	STATEMANAGER.RestoreRenderState (D3DRS_ALPHABLENDENABLE);
	STATEMANAGER.RestoreTextureStageState (1, D3DTSS_ALPHAOP);
	STATEMANAGER.RestoreTextureStageState (1, D3DTSS_COLOROP);
	STATEMANAGER.RestoreTextureStageState (0, D3DTSS_ALPHAOP);
	STATEMANAGER.RestoreTextureStageState (0, D3DTSS_ALPHAARG1);
	STATEMANAGER.RestoreTextureStageState (0, D3DTSS_COLOROP);
	STATEMANAGER.RestoreTextureStageState (0, D3DTSS_COLORARG1);
}

static void EnableGradeStencil()
{
	STATEMANAGER.SetRenderState (D3DRS_COLORWRITEENABLE, 0x0000000F);
	STATEMANAGER.SetRenderState (D3DRS_STENCILENABLE, TRUE);
	STATEMANAGER.SetRenderState (D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
	STATEMANAGER.SetRenderState (D3DRS_STENCILREF, 1);
	STATEMANAGER.SetRenderState (D3DRS_STENCILMASK, 0xFFFFFFFF);
	STATEMANAGER.SetRenderState (D3DRS_STENCILWRITEMASK, 0xFFFFFFFF);
	STATEMANAGER.SetRenderState (D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
	STATEMANAGER.SetRenderState (D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	STATEMANAGER.SetRenderState (D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
}

static float ClampGrade (float fValue, float fMin, float fMax)
{
	if (fValue < fMin)
		return fMin;
	if (fValue > fMax)
		return fMax;
	return fValue;
}

void CSceneObject::SetColorGrade (float fBrightness, float fSaturation, float fContrast, float fHue, float fVibrance, float fSharpness)
{
	m_fColorBrightness = ClampGrade (fBrightness, -0.2f, 0.2f);
	m_fColorSaturation = ClampGrade (fSaturation, 0.0f, 2.0f);
	m_fColorContrast = ClampGrade (fContrast, 0.5f, 1.5f);
	m_fColorHue = ClampGrade (fHue, -180.0f, 180.0f);
	m_fColorVibrance = ClampGrade (fVibrance, 0.0f, 2.0f);
	m_fColorSharpness = ClampGrade (fSharpness, 0.0f, 2.0f);
}

bool CSceneObject::HasColorGrade() const
{
	return fabsf (m_fColorBrightness) > 0.0001f
		|| fabsf (m_fColorSaturation - 1.0f) > 0.0001f
		|| fabsf (m_fColorContrast - 1.0f) > 0.0001f
		|| fabsf (m_fColorHue) > 0.01f
		|| fabsf (m_fColorVibrance - 1.0f) > 0.0001f
		|| m_fColorSharpness > 0.0001f;
}

void CSceneObject::RenderModelsAndEffects()
{
	D3DMATERIAL9 mat;
	mat.Ambient = D3DXCOLOR (1.0f, 1.0f, 1.0f, 1.0f);
	mat.Diffuse = D3DXCOLOR (1.0f, 1.0f, 1.0f, 1.0f);
	mat.Emissive = D3DXCOLOR (0.5f, 0.5f, 0.5f, 0.0f);
	mat.Specular = D3DXCOLOR (0.0f, 0.0f, 0.0f, 0.0f);
	STATEMANAGER.SetMaterial (&mat);
	CLightManager::Instance().FlushLight();

	STATEMANAGER.SetTextureStageState (0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);

	m_ActorInstanceAccessor.Render();
	m_ActorInstanceAccessor.RenderAttachingObject();
	Identity();
	CLightManager::Instance().RestoreLight();

	if (m_isShowingMainCharacter)
		RenderBackGroundCharacter (200.0f, -200.0f, 0.0f);

	CEffectManager::Instance().Render();
	CFlyingManager::Instance().Render();
}

void CSceneObject::RenderUngradedOverlays()
{
	if (m_isShowingCollisionData)
		RenderCollisionData();

	__RenderHitData();
	__RenderSplash();
	RenderEffectPosition();
	if (m_bShowGuides)
	{
		RenderGrid();
		CPickingArrows pa;
		pa.SetCenterPosition (m_v3Target);
		pa.Render();
	}
}

void CSceneObject::WriteCoverageAlpha (UINT uWidth, UINT uHeight)
{
	STATEMANAGER.SetRenderState (D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALPHA);
	STATEMANAGER.SetRenderState (D3DRS_ZENABLE, FALSE);
	STATEMANAGER.SetRenderState (D3DRS_ALPHABLENDENABLE, FALSE);
	STATEMANAGER.SetRenderState (D3DRS_ALPHATESTENABLE, FALSE);
	STATEMANAGER.SetRenderState (D3DRS_STENCILFUNC, D3DCMP_EQUAL);
	STATEMANAGER.SetRenderState (D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);

	D3DXMATRIX matIdentity;
	D3DXMatrixIdentity (&matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_PROJECTION, &matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_VIEW, &matIdentity);
	STATEMANAGER.SaveTransform (D3DTS_WORLD, &matIdentity);
	SetOrtho2D ((float) uWidth, (float) uHeight, 400.0f);
	SetDiffuseColor (1.0f, 1.0f, 1.0f, 1.0f);
	STATEMANAGER.SaveTextureStageState (0, D3DTSS_COLORARG1, D3DTA_DIFFUSE);
	STATEMANAGER.SaveTextureStageState (0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
	STATEMANAGER.SaveTextureStageState (0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
	STATEMANAGER.SaveTextureStageState (0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
	STATEMANAGER.SaveTextureStageState (1, D3DTSS_COLOROP, D3DTOP_DISABLE);
	STATEMANAGER.SaveTextureStageState (1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
	RenderBar2d (0.0f, 0.0f, (float) uWidth, (float) uHeight);
	STATEMANAGER.RestoreTextureStageState (1, D3DTSS_ALPHAOP);
	STATEMANAGER.RestoreTextureStageState (1, D3DTSS_COLOROP);
	STATEMANAGER.RestoreTextureStageState (0, D3DTSS_ALPHAOP);
	STATEMANAGER.RestoreTextureStageState (0, D3DTSS_ALPHAARG1);
	STATEMANAGER.RestoreTextureStageState (0, D3DTSS_COLOROP);
	STATEMANAGER.RestoreTextureStageState (0, D3DTSS_COLORARG1);
	STATEMANAGER.RestoreTransform (D3DTS_WORLD);
	STATEMANAGER.RestoreTransform (D3DTS_VIEW);
	STATEMANAGER.RestoreTransform (D3DTS_PROJECTION);

	STATEMANAGER.SetRenderState (D3DRS_STENCILENABLE, FALSE);
	STATEMANAGER.SetRenderState (D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
	STATEMANAGER.SetRenderState (D3DRS_STENCILPASS, D3DSTENCILOP_KEEP);
	STATEMANAGER.SetRenderState (D3DRS_ZENABLE, TRUE);
	STATEMANAGER.SetRenderState (D3DRS_COLORWRITEENABLE, 0x0000000F);
}

bool CSceneObject::PresentColorGrade (UINT uWidth, UINT uHeight)
{
	if (!ms_lpd3dDevice || uWidth < 1 || uHeight < 1)
		return false;
	if (!EnsureColorShader (ms_lpd3dDevice))
		return false;

	static SGradeTarget s_kSource;
	static SGradeTarget s_kWhite;
	static SGradeTarget s_kResult;
	const bool bRecover = EnsureRecoverShader (ms_lpd3dDevice) != nullptr;
	if (!EnsureGradeTarget (ms_lpd3dDevice, &s_kSource, uWidth, uHeight, false))
		return false;
	if (!bRecover && !s_kSource.bStencil)
		return false;
	if (!EnsureGradeTarget (ms_lpd3dDevice, &s_kResult, uWidth, uHeight, false))
		return false;
	if (bRecover && !EnsureGradeColor (ms_lpd3dDevice, &s_kWhite, uWidth, uHeight, false))
		return false;

	LPDIRECT3DSURFACE9 pOldTarget = nullptr;
	LPDIRECT3DSURFACE9 pOldDepth = nullptr;
	D3DVIEWPORT9 kOldViewport;
	if (FAILED (ms_lpd3dDevice->GetRenderTarget (0, &pOldTarget)) || FAILED (ms_lpd3dDevice->GetDepthStencilSurface (&pOldDepth)) || FAILED (ms_lpd3dDevice->GetViewport (&kOldViewport)))
	{
		if (pOldDepth)
			pOldDepth->Release();
		if (pOldTarget)
			pOldTarget->Release();
		return false;
	}

	D3DVIEWPORT9 kShot = kOldViewport;
	kShot.X = 0;
	kShot.Y = 0;
	kShot.Width = uWidth;
	kShot.Height = uHeight;

	bool bShaded = false;
	LPDIRECT3DTEXTURE9 pComposite = nullptr;
	if (SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, s_kSource.pColorSurface)) && SUCCEEDED (ms_lpd3dDevice->SetDepthStencilSurface (s_kSource.pDepth)))
	{
		ms_lpd3dDevice->SetViewport (&kShot);
		if (bRecover)
		{
			ms_lpd3dDevice->Clear (0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB (0, 0, 0), 1.0f, 0);
			STATEMANAGER.SetRenderState (D3DRS_STENCILENABLE, FALSE);
			STATEMANAGER.SetRenderState (D3DRS_COLORWRITEENABLE, 0x0000000F);
			RenderModelsAndEffects();

			if (SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, s_kWhite.pColorSurface)))
			{
				ms_lpd3dDevice->SetViewport (&kShot);
				ms_lpd3dDevice->Clear (0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB (255, 255, 255), 1.0f, 0);
				RenderModelsAndEffects();
				if (SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, s_kResult.pColorSurface)))
				{
					ms_lpd3dDevice->SetViewport (&kShot);
					bShaded = RunRecoverShader (ms_lpd3dDevice, s_kSource.pColor, s_kWhite.pColor, uWidth, uHeight);
					pComposite = s_kResult.pColor;
					if (bShaded && SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, s_kWhite.pColorSurface)) && RunColorShader (ms_lpd3dDevice, s_kResult.pColor, m_fColorBrightness, m_fColorSaturation, m_fColorContrast, m_fColorHue, m_fColorVibrance, m_fColorSharpness, uWidth, uHeight))
						pComposite = s_kWhite.pColor;
				}
			}
		}
		else
		{
			ms_lpd3dDevice->Clear (0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, D3DCOLOR_ARGB (0, 0, 0, 0), 1.0f, 0);
			EnableGradeStencil();
			RenderModelsAndEffects();
			WriteCoverageAlpha (uWidth, uHeight);

			if (SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, s_kResult.pColorSurface)))
			{
				ms_lpd3dDevice->SetViewport (&kShot);
				ms_lpd3dDevice->Clear (0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB (0, 0, 0, 0), 1.0f, 0);
				bShaded = RunColorShader (ms_lpd3dDevice, s_kSource.pColor, m_fColorBrightness, m_fColorSaturation, m_fColorContrast, m_fColorHue, m_fColorVibrance, m_fColorSharpness, uWidth, uHeight);
				pComposite = s_kResult.pColor;
			}
		}

		if (bShaded && pComposite)
		{
			LPDIRECT3DSURFACE9 pOverlay = (pComposite == s_kWhite.pColor) ? s_kWhite.pColorSurface : s_kResult.pColorSurface;
			ms_lpd3dDevice->SetRenderTarget (0, pOverlay);
			ms_lpd3dDevice->SetDepthStencilSurface (s_kSource.pDepth);
			ms_lpd3dDevice->SetViewport (&kShot);
			RenderUngradedOverlays();
		}
	}
	else
	{
		ReleaseGradeTarget (&s_kSource);
		ReleaseGradeTarget (&s_kWhite);
		ReleaseGradeTarget (&s_kResult);
	}

	if (pOldTarget)
		ms_lpd3dDevice->SetRenderTarget (0, pOldTarget);
	if (pOldDepth)
		ms_lpd3dDevice->SetDepthStencilSurface (pOldDepth);
	ms_lpd3dDevice->SetViewport (&kOldViewport);
	if (pOldDepth)
		pOldDepth->Release();
	if (pOldTarget)
		pOldTarget->Release();

	if (!bShaded)
		return false;

	CompositeGrade (ms_lpd3dDevice, pComposite, kOldViewport);
	return true;
}

bool CSceneObject::SaveTransparentScreenshot (const char * c_szFileName, int iCropLeft, int iCropTop, int iCropRight, int iCropBottom)
{
	if (!c_szFileName || !c_szFileName[0] || !isModelData() || !ms_lpd3dDevice)
		return false;

	D3DVIEWPORT9 kViewport;
	if (FAILED (ms_lpd3dDevice->GetViewport (&kViewport)) || kViewport.Width < 1 || kViewport.Height < 1)
		return false;

	const bool bWantGrade = HasColorGrade() && EnsureColorShader (ms_lpd3dDevice) != nullptr;
	const bool bCanRecover = EnsureRecoverShader (ms_lpd3dDevice) != nullptr;
	const UINT uScale = ChooseScreenshotScale (ms_lpd3dDevice, kViewport.Width, kViewport.Height);
	SGradeTarget kSource = {};
	SGradeTarget kWhite = {};
	SGradeTarget kResult = {};
	UINT uWidth = kViewport.Width;
	UINT uHeight = kViewport.Height;
	bool bRecover = false;
	bool bTargets = false;

	for (int iScale = (int) uScale; iScale >= 1; --iScale)
	{
		uWidth = kViewport.Width * (UINT) iScale;
		uHeight = kViewport.Height * (UINT) iScale;
		ReleaseGradeTarget (&kSource);
		ReleaseGradeTarget (&kWhite);
		ReleaseGradeTarget (&kResult);
		if (!CreateGradeTarget (ms_lpd3dDevice, &kSource, uWidth, uHeight, true))
			continue;

		bRecover = false;
		if (bCanRecover && CreateGradeTarget (ms_lpd3dDevice, &kWhite, uWidth, uHeight, false) && CreateGradeTarget (ms_lpd3dDevice, &kResult, uWidth, uHeight, false))
			bRecover = true;
		else if (bCanRecover && iScale > 1)
		{
			ReleaseGradeTarget (&kSource);
			ReleaseGradeTarget (&kWhite);
			ReleaseGradeTarget (&kResult);
			continue;
		}
		else
		{
			ReleaseGradeTarget (&kWhite);
			ReleaseGradeTarget (&kResult);
			if (bWantGrade && !CreateGradeTarget (ms_lpd3dDevice, &kResult, uWidth, uHeight, true) && iScale > 1)
			{
				ReleaseGradeTarget (&kSource);
				continue;
			}
		}
		bTargets = true;
		break;
	}
	if (!bTargets)
		return false;

	LPDIRECT3DSURFACE9 pOldTarget = nullptr;
	LPDIRECT3DSURFACE9 pOldDepth = nullptr;
	LPDIRECT3DSURFACE9 pOffscreen = nullptr;
	bool bScene = false;
	bool bSaved = false;

	if (Begin())
	{
		bScene = true;
		ms_lpd3dDevice->GetRenderTarget (0, &pOldTarget);
		ms_lpd3dDevice->GetDepthStencilSurface (&pOldDepth);

		D3DVIEWPORT9 kShot = kViewport;
		kShot.X = 0;
		kShot.Y = 0;
		kShot.Width = uWidth;
		kShot.Height = uHeight;

		if (SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, kSource.pColorSurface)) && SUCCEEDED (ms_lpd3dDevice->SetDepthStencilSurface (kSource.pDepth)))
		{
			ms_lpd3dDevice->SetViewport (&kShot);
			LPDIRECT3DSURFACE9 pSaveSurface = kSource.pColorSurface;
			bool bRecovered = false;
			if (bRecover)
			{
				ms_lpd3dDevice->Clear (0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB (0, 0, 0), 1.0f, 0);
				STATEMANAGER.SetRenderState (D3DRS_STENCILENABLE, FALSE);
				STATEMANAGER.SetRenderState (D3DRS_COLORWRITEENABLE, 0x0000000F);
				RenderModelsAndEffects();

				if (SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, kWhite.pColorSurface)))
				{
					ms_lpd3dDevice->SetViewport (&kShot);
					ms_lpd3dDevice->Clear (0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB (255, 255, 255), 1.0f, 0);
					RenderModelsAndEffects();
					if (SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, kResult.pColorSurface)) && RunRecoverShader (ms_lpd3dDevice, kSource.pColor, kWhite.pColor, uWidth, uHeight))
					{
						bRecovered = true;
						pSaveSurface = kResult.pColorSurface;
						if (bWantGrade && SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, kWhite.pColorSurface)) && RunColorShader (ms_lpd3dDevice, kResult.pColor, m_fColorBrightness, m_fColorSaturation, m_fColorContrast, m_fColorHue, m_fColorVibrance, m_fColorSharpness, uWidth, uHeight))
							pSaveSurface = kWhite.pColorSurface;
					}
				}
			}
			else
			{
				const DWORD dwClear = D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER | (kSource.bStencil ? D3DCLEAR_STENCIL : 0);
				ms_lpd3dDevice->Clear (0, nullptr, dwClear, D3DCOLOR_ARGB (0, 0, 0, 0), 1.0f, 0);
				if (kSource.bStencil)
					EnableGradeStencil();
				else
					STATEMANAGER.SetRenderState (D3DRS_STENCILENABLE, FALSE);

				RenderModelsAndEffects();
				if (kSource.bStencil)
					WriteCoverageAlpha (uWidth, uHeight);

				if (bWantGrade && kResult.pColorSurface && SUCCEEDED (ms_lpd3dDevice->SetRenderTarget (0, kResult.pColorSurface)))
				{
					ms_lpd3dDevice->SetViewport (&kShot);
					ms_lpd3dDevice->Clear (0, nullptr, D3DCLEAR_TARGET, D3DCOLOR_ARGB (0, 0, 0, 0), 1.0f, 0);
					if (RunColorShader (ms_lpd3dDevice, kSource.pColor, m_fColorBrightness, m_fColorSaturation, m_fColorContrast, m_fColorHue, m_fColorVibrance, m_fColorSharpness, uWidth, uHeight))
						pSaveSurface = kResult.pColorSurface;
				}
			}

			if (pOldTarget)
				ms_lpd3dDevice->SetRenderTarget (0, pOldTarget);
			if (pOldDepth)
				ms_lpd3dDevice->SetDepthStencilSurface (pOldDepth);
			ms_lpd3dDevice->SetViewport (&kViewport);
			End();
			bScene = false;

			if (pSaveSurface && SUCCEEDED (ms_lpd3dDevice->CreateOffscreenPlainSurface (uWidth, uHeight, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM, &pOffscreen, nullptr)) && SUCCEEDED (ms_lpd3dDevice->GetRenderTargetData (pSaveSurface, pOffscreen)))
			{
				if (!bRecovered && !kSource.bStencil)
					ApplyScreenshotBackgroundAlpha (pOffscreen);
				const RECT * pSaveRect = nullptr;
				RECT kSaveRect;
				if (iCropRight > iCropLeft && iCropBottom > iCropTop && kViewport.Width > 0 && kViewport.Height > 0)
				{
					int iLeft = iCropLeft;
					int iTop = iCropTop;
					int iRight = iCropRight;
					int iBottom = iCropBottom;
					if (iLeft < 0)
						iLeft = 0;
					if (iTop < 0)
						iTop = 0;
					if (iRight > (int) kViewport.Width)
						iRight = (int) kViewport.Width;
					if (iBottom > (int) kViewport.Height)
						iBottom = (int) kViewport.Height;
					int iUsedScale = (int) (uWidth / kViewport.Width);
					if (iUsedScale < 1)
						iUsedScale = 1;
					kSaveRect.left = iLeft * iUsedScale;
					kSaveRect.top = iTop * iUsedScale;
					kSaveRect.right = iRight * iUsedScale;
					kSaveRect.bottom = iBottom * iUsedScale;
					if (kSaveRect.right > (LONG) uWidth)
						kSaveRect.right = (LONG) uWidth;
					if (kSaveRect.bottom > (LONG) uHeight)
						kSaveRect.bottom = (LONG) uHeight;
					if (kSaveRect.right > kSaveRect.left && kSaveRect.bottom > kSaveRect.top)
						pSaveRect = &kSaveRect;
				}
				bSaved = SUCCEEDED (D3DXSaveSurfaceToFileA (c_szFileName, D3DXIFF_PNG, pOffscreen, nullptr, pSaveRect));
			}
		}
	}

	if (bScene)
	{
		if (pOldTarget)
			ms_lpd3dDevice->SetRenderTarget (0, pOldTarget);
		if (pOldDepth)
			ms_lpd3dDevice->SetDepthStencilSurface (pOldDepth);
		ms_lpd3dDevice->SetViewport (&kViewport);
		End();
	}
	if (pOffscreen)
		pOffscreen->Release();
	if (pOldDepth)
		pOldDepth->Release();
	if (pOldTarget)
		pOldTarget->Release();
	ReleaseGradeTarget (&kResult);
	ReleaseGradeTarget (&kWhite);
	ReleaseGradeTarget (&kSource);
	return bSaved;
}

void CSceneObject::OnRender (BOOL bClear)
{
	if (bClear)
	{
		CScreen::SetClearColor (m_ClearColor.r, m_ClearColor.g, m_ClearColor.b);
		CScreen::Clear();
	}

	if (!isModelData())
	{
		return;
	}

	if (HasColorGrade())
	{
		D3DVIEWPORT9 kViewport;
		if (ms_lpd3dDevice && SUCCEEDED (ms_lpd3dDevice->GetViewport (&kViewport)) && PresentColorGrade (kViewport.Width, kViewport.Height))
			return;
	}

	D3DMATERIAL9 mat;
	mat.Ambient = D3DXCOLOR (1.0f, 1.0f, 1.0f, 1.0f);
	mat.Diffuse = D3DXCOLOR (1.0f, 1.0f, 1.0f, 1.0f);
	mat.Emissive = D3DXCOLOR (0.5f, 0.5f, 0.5f, 0.0f);
	mat.Specular = D3DXCOLOR (0.0f, 0.0f, 0.0f, 0.0f);
	STATEMANAGER.SetMaterial (&mat);

	CLightManager::Instance().FlushLight();

	STATEMANAGER.SetTextureStageState (0, D3DTSS_COLORARG1,	D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_COLORARG2,	D3DTA_DIFFUSE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_COLOROP,	D3DTOP_MODULATE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_ALPHAARG1,	D3DTA_TEXTURE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_ALPHAARG2,	D3DTA_DIFFUSE);
	STATEMANAGER.SetTextureStageState (0, D3DTSS_ALPHAOP,	D3DTOP_SELECTARG2);

	m_ActorInstanceAccessor.Render();
	m_ActorInstanceAccessor.RenderAttachingObject();

	Identity();
	CLightManager::Instance().RestoreLight();

	if (m_isShowingMainCharacter)
	{
		RenderBackGroundCharacter (200.0f, -200.0f, 0.0f);
	}

	if (m_isShowingCollisionData)
	{
		RenderCollisionData();
	}

	// Rendering Hit Position
	__RenderHitData();

	// Render Splash
	__RenderSplash();

	///////////////////////////////////////////////////////////////////////////////////////////////
	CEffectManager::Instance().Render();

	///////////////////////////////////////////////////////////////////////////////////////////////
	RenderEffectPosition();
	if (m_bShowGuides)
	{
		RenderGrid();

		CPickingArrows pa;
		pa.SetCenterPosition (m_v3Target);
		pa.Render();
	}

	CFlyingManager::Instance().Render();
}

void CSceneObject::__RenderHitData()
{
	CRaceMotionDataAccessor * pMotionData = m_pObjectData->GetMotionDataPointer();
	STATEMANAGER.SetRenderState (D3DRS_TEXTUREFACTOR, 0xffff0000);
	SetDiffuseColor (1.0f, 0.0f, 0.0f);

	if (pMotionData->isAttackingMotion())
	{
		const NRaceData::TMotionAttackData & c_rMotionAttackData = pMotionData->GetMotionAttackDataReference();

		if (m_dwcurHitDataIndex >= c_rMotionAttackData.HitDataContainer.size())
		{
			return;
		}

		const NRaceData::THitData & c_rHitData = c_rMotionAttackData.HitDataContainer[m_dwcurHitDataIndex];
		if (!c_rHitData.mapHitPosition.empty())
		{
			NRaceData::THitTimePositionMap::const_iterator it;
			for (it = c_rHitData.mapHitPosition.begin(); it != c_rHitData.mapHitPosition.end(); ++it)
			{
				RenderSphere (0,
							  it->second.v3LastPosition.x,
							  it->second.v3LastPosition.y,
							  it->second.v3LastPosition.z,
							  15.0f,
							  D3DFILL_WIREFRAME);
				RenderSphere (0,
							  it->second.v3Position.x,
							  it->second.v3Position.y,
							  it->second.v3Position.z,
							  15.0f,
							  D3DFILL_WIREFRAME);
				RenderLine3d (it->second.v3LastPosition.x,
							  it->second.v3LastPosition.y,
							  it->second.v3LastPosition.z,
							  it->second.v3Position.x,
							  it->second.v3Position.y,
							  it->second.v3Position.z);
			}
		}
	}
}

void CSceneObject::__RenderSplash()
{
	CRaceMotionDataAccessor * pMotionData = m_pObjectData->GetMotionDataPointer();

	if (!pMotionData)
	{
		return;
	}

	DWORD dwMotionEventCount = pMotionData->GetMotionEventDataCount();
	for (DWORD i = 0; i < dwMotionEventCount; ++i)
	{
		CRaceMotionDataAccessor::TMotionEventData * pMotionEventData;
		if (!pMotionData->GetMotionEventDataPointer (i, &pMotionEventData))
		{
			continue;
		}

		if (CRaceMotionDataAccessor::MOTION_EVENT_TYPE_SPECIAL_ATTACKING != pMotionEventData->iType)
		{
			continue;
		}

		CRaceMotionDataAccessor::TMotionAttackingEventData * pAttackData = (CRaceMotionDataAccessor::TMotionAttackingEventData*)pMotionEventData;
		if (pAttackData->CollisionData.SphereDataVector.empty())
		{
			continue;
		}

		CSphereCollisionInstance & rSphereInstance = pAttackData->CollisionData.SphereDataVector[0];
		rSphereInstance.Render (D3DFILL_WIREFRAME);
	}
}

void CSceneObject::RenderCollisionData()
{
	for (DWORD i = 0; i < m_pObjectData->GetAttachingDataCount(); ++i)
	{
		NRaceData::TAttachingData * pAttachingData;
		if (!m_pObjectData->GetCollisionDataPointer (i, &pAttachingData))
		{
			continue;
		}

		RenderCollisionData (&m_ActorInstanceAccessor, pAttachingData);
	}
}

void CSceneObject::RenderCollisionData (CActorInstanceAccessor * pInstance, const NRaceData::TAttachingData * c_pAttachingData)
{
	D3DXVECTOR3 v3Center (0.0f, 0.0f, 0.0f);

	D3DXMATRIX * c_pmatBone = NULL;
	D3DXMATRIX * pmatCompositeBone = NULL;
	D3DXMATRIX matCompositeBone;
	D3DXMatrixIdentity (&matCompositeBone);

	if (c_pAttachingData->isAttaching)
	{
		int iBoneIndex = 0;
		if (pInstance->GetBoneIndexByName (c_pAttachingData->strAttachingBoneName.c_str(), &iBoneIndex))
		{
			pInstance->GetBoneMatrix (iBoneIndex, &c_pmatBone);
			pInstance->GetCompositeBoneMatrix (0, iBoneIndex, &pmatCompositeBone);

			if (pmatCompositeBone)
			{
				matCompositeBone = *pmatCompositeBone;
			}

			if (c_pmatBone)
			{
				v3Center.x = c_pmatBone->_41;
				v3Center.y = c_pmatBone->_42;
				v3Center.z = c_pmatBone->_43;
				matCompositeBone._41 = c_pmatBone->_41;
				matCompositeBone._42 = c_pmatBone->_42;
				matCompositeBone._43 = c_pmatBone->_43;
			}
		}
	}

	NRaceData::TCollisionData * pCollisionData = c_pAttachingData->pCollisionData;

	switch (pCollisionData->iCollisionType)
	{
		case NRaceData::COLLISION_TYPE_ATTACKING:
			STATEMANAGER.SetRenderState (D3DRS_TEXTUREFACTOR, D3DXCOLOR (1.0f, 0.0f, 0.0f, 1.0f));
			break;

		case NRaceData::COLLISION_TYPE_DEFENDING:
			STATEMANAGER.SetRenderState (D3DRS_TEXTUREFACTOR, D3DXCOLOR (0.0f, 0.0f, 1.0f, 1.0f));
			break;

		case NRaceData::COLLISION_TYPE_BODY:
			STATEMANAGER.SetRenderState (D3DRS_TEXTUREFACTOR, D3DXCOLOR (0.0f, 1.0f, 0.0f, 1.0f));
			break;
	}

	for (DWORD j = 0; j < pCollisionData->SphereDataVector.size(); ++j)
	{
		TSphereData & rSphereData = pCollisionData->SphereDataVector[j].GetAttribute();

		RenderSphere (&matCompositeBone, rSphereData.v3Position.x, rSphereData.v3Position.y, rSphereData.v3Position.z, rSphereData.fRadius, D3DFILL_WIREFRAME);

		if (c_pmatBone)
		{
			STATEMANAGER.SaveRenderState (D3DRS_ZENABLE, FALSE);
			SetDiffuseColor (1.0f, 1.0f, 1.0f);
			RenderCube (v3Center.x - 2.5f, v3Center.y - 2.5f, v3Center.z - 2.5f,
						v3Center.x + 2.5f, v3Center.y + 2.5f, v3Center.z + 2.5f);
			STATEMANAGER.RestoreRenderState (D3DRS_ZENABLE);
		}
	}
}

void CSceneObject::RenderEffectPosition()
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	if (pObjectData->GetModelTypeReference() == CObjectData::MODEL_TYPE_OBJECT && m_pSelectedAttachingData &&
	m_pSelectedAttachingData->dwType == NRaceData::ATTACHING_DATA_TYPE_EFFECT)
	{
		STATEMANAGER.SaveRenderState (D3DRS_ZENABLE, FALSE);
		STATEMANAGER.SaveRenderState (D3DRS_TEXTUREFACTOR, 0xffffffff);
		RenderSphere (0,
					  m_pSelectedAttachingData->pEffectData->v3Position.x,
					  m_pSelectedAttachingData->pEffectData->v3Position.y,
					  m_pSelectedAttachingData->pEffectData->v3Position.z,
					  15, D3DFILL_WIREFRAME
					 );

		STATEMANAGER.RestoreRenderState (D3DRS_TEXTUREFACTOR);
		STATEMANAGER.RestoreRenderState (D3DRS_ZENABLE);
	}
}

void CSceneObject::SetMotionSpeed (float fSpeed)
{
	m_fMotionSpeed = fSpeed;
}

BOOL CSceneObject::isModelData()
{
	return m_ActorInstanceAccessor.IsModelThing();
}

BOOL CSceneObject::isMotionData()
{
	return m_ActorInstanceAccessor.IsMotionThing();
}

float CSceneObject::GetMotionDuration()
{
	return m_ActorInstanceAccessor.GetMotionDuration();
}

DWORD CSceneObject::GetBoneCount()
{
	return m_ActorInstanceAccessor.GetBoneCount();
}

BOOL CSceneObject::GetBoneName (DWORD dwIndex, std::string * pstrBoneName)
{
	return m_ActorInstanceAccessor.GetBoneName (dwIndex, pstrBoneName);
}

BOOL CSceneObject::GetBoneIndex (const char* c_szBoneName, DWORD * pdwIndex)
{
	for (DWORD i = 0; i < GetBoneCount(); ++i)
	{
		std::string strBoneName;
		if (GetBoneName (i, &strBoneName))
		{
			if (0 == strBoneName.compare (c_szBoneName))
			{
				return TRUE;
			}
		}
	}

	return FALSE;
}

void CSceneObject::SetCurrentHitDataIndex (DWORD dwIndex)
{
	m_dwcurHitDataIndex = dwIndex;
}

void CSceneObject::SetObjectData (CObjectData * pObjectData)
{
	m_pObjectData = pObjectData;
}

void CSceneObject::SetLocalTime (float fTime)
{
	m_fLocalTime = fMAX (0.001f, fTime);
}

void CSceneObject::SetLocalPercentTime (float fPercentage)
{
	m_fLocalTime = fMAX (0.001f, m_fDuration * fPercentage);
}

float CSceneObject::GetLocalTime()
{
	return m_fLocalTime;
}

bool CSceneObject::isPlay()
{
	return m_isPlay;
}

void CSceneObject::Play (bool isLoop)
{
	m_icurLoopCount = m_pObjectData->GetMotionDataPointer()->GetLoopCount();

	m_isPlay = true;
	m_isLoop = isLoop;
	m_fMotionStartTime = timeGetTime() / 1000.0f;
	SendPlayToObserver();
}

void CSceneObject::Stop()
{
	m_isPlay = false;
	SendStopToObserver();
}

void CSceneObject::OnKeyDown (int iChar)
{
	if (32 == iChar) // Space
	{
		if (!isPlay())
		{
			Play (false);
		}
		else
		{
			SetLocalTime (0.0f);
			Play (false);
		}
	}
}

void CSceneObject::OnKeyUp (int iChar)
{
}

void CSceneObject::OnMouseMove (LONG x, LONG y)
{
	CWorldEditorApp * pApplication = (CWorldEditorApp*)AfxGetApp();
	CObjectData * pObjectData = pApplication->GetObjectData();

	if (pObjectData->GetModelTypeReference() == CObjectData::MODEL_TYPE_OBJECT)
		if (m_pSelectedAttachingData)
			if (m_pSelectedAttachingData->dwType == NRaceData::ATTACHING_DATA_TYPE_EFFECT)
			{
				if (m_bMoveSelectedData)
				{
					POINT p;
					GetCursorPos (&p);
					m_pSelectedAttachingData->pEffectData->v3Position.x += (p.x - m_poMoveSelectedData.x);
					m_pSelectedAttachingData->pEffectData->v3Position.y -= (p.y - m_poMoveSelectedData.y);
					m_poMoveSelectedData = p;
				}
				if (m_bMoveZSelectedData)
				{
					POINT p;
					GetCursorPos (&p);
					m_pSelectedAttachingData->pEffectData->v3Position.z -= (p.y - m_poMoveZSelectedData.y);
					m_poMoveZSelectedData = p;
				}
			}

	if (m_iGrippedDirection != -1)
	{
		GetCursorPosition (&ms_vecMousePosition.x, &ms_vecMousePosition.y, &ms_vecMousePosition.z);

		switch (m_iGrippedDirection)
		{
			case CPickingArrows::DIRECTION_X:
				m_v3Target.x = m_vecGrippedValue.x + (ms_vecMousePosition.x - m_vecGrippedPosition.x);
				break;
			case CPickingArrows::DIRECTION_Y:
				m_v3Target.y = m_vecGrippedValue.y + (ms_vecMousePosition.y - m_vecGrippedPosition.y);
				break;
			case CPickingArrows::DIRECTION_Z:
				m_v3Target.z = m_vecGrippedValue.z + (ms_vecMousePosition.z - m_vecGrippedPosition.z);
				break;
			case CPickingArrows::DIRECTION_XY:
				m_v3Target.x = m_vecGrippedValue.x + (ms_vecMousePosition.x - m_vecGrippedPosition.x);
				m_v3Target.y = m_vecGrippedValue.y + (ms_vecMousePosition.y - m_vecGrippedPosition.y);
				break;
			case CPickingArrows::DIRECTION_YZ:
				m_v3Target.y = m_vecGrippedValue.y + (ms_vecMousePosition.y - m_vecGrippedPosition.y);
				m_v3Target.z = m_vecGrippedValue.z + (ms_vecMousePosition.z - m_vecGrippedPosition.z);
				break;
			case CPickingArrows::DIRECTION_ZX:
				m_v3Target.x = m_vecGrippedValue.x + (ms_vecMousePosition.x - m_vecGrippedPosition.x);
				m_v3Target.z = m_vecGrippedValue.z + (ms_vecMousePosition.z - m_vecGrippedPosition.z);
				break;
		}

		m_ActorInstanceAccessor.SetFlyTarget (m_v3Target);
		m_ActorInstanceAccessor.SetFishingPosition (m_v3Target);
	}
}

void CSceneObject::OnLButtonDown (UINT nFlags, CPoint point)
{
	if (nFlags & MK_SHIFT)
	{
		GetCursorPos (&m_poMoveZSelectedData);
		SetCapture (AfxGetApp()->GetMainWnd()->GetSafeHwnd());
		m_bMoveZSelectedData = true;
	}
	else
	{
		GetCursorPos (&m_poMoveSelectedData);
		SetCapture (AfxGetApp()->GetMainWnd()->GetSafeHwnd());
		m_bMoveSelectedData = true;
	}

	if (!m_bShowGuides)
		return;

	CPickingArrows pa;
	pa.SetCenterPosition (m_v3Target);
	int iPickingDirection = pa.Picking();
	if (iPickingDirection != -1)
	{
		m_iGrippedDirection = iPickingDirection;
		m_vecGrippedPosition = ms_vecMousePosition;
		m_vecGrippedValue = m_v3Target;
	}
}

void CSceneObject::SetShowGuides (BOOL bShow)
{
	m_bShowGuides = bShow ? TRUE : FALSE;
	if (!m_bShowGuides)
		m_iGrippedDirection = -1;
}

void CSceneObject::ToggleGuides()
{
	SetShowGuides (!m_bShowGuides);
}

BOOL CSceneObject::IsShowGuides() const
{
	return m_bShowGuides;
}

void CSceneObject::SetBackgroundColor (float fRed, float fGreen, float fBlue)
{
	m_ClearColor.r = fRed;
	m_ClearColor.g = fGreen;
	m_ClearColor.b = fBlue;
	m_ClearColor.a = 1.0f;
}

void CSceneObject::ResetBackgroundColor()
{
	m_ClearColor = D3DXCOLOR (0.4882f, 0.4882f, 0.4882f, 1.0f);
}

COLORREF CSceneObject::GetBackgroundColor() const
{
	return RGB (
		(int) (m_ClearColor.r * 255.0f + 0.5f),
		(int) (m_ClearColor.g * 255.0f + 0.5f),
		(int) (m_ClearColor.b * 255.0f + 0.5f));
}

void CSceneObject::OnLButtonUp()
{
	m_bMoveSelectedData = false;
	m_bMoveZSelectedData = false;
	ReleaseCapture();

	// fly
	m_iGrippedDirection = -1;
}

void CSceneObject::OnRButtonDown()
{
	SetCapture (AfxGetApp()->GetMainWnd()->GetSafeHwnd());
}

void CSceneObject::OnRButtonUp()
{
	ReleaseCapture();
}

BOOL CSceneObject::OnMouseWheel (short zDelat)
{
	return FALSE;
}

void CSceneObject::OnMovePosition (float fx, float fy)
{
	D3DXVECTOR3 pv3Position = ms_Camera->GetTarget();

	if (pv3Position.x + fx <= -1000.0f)
	{
		fx = -pv3Position.x - 1000.0f;
	}
	else if (pv3Position.x + fx >= 1000.0f)
	{
		fx = -pv3Position.x + 1000.0f;
	}
	if (pv3Position.y + fy <= -1000.0f)
	{
		fy = -pv3Position.y - 1000.0f;
	}
	else if (pv3Position.y + fy >= 1000.0f)
	{
		fy = -pv3Position.y + 1000.0f;
	}

	CCameraManager::Instance().GetCurrentCamera()->Move (D3DXVECTOR3 (fx, fy, 0.0f));
}

void CSceneObject::BuildTimeHitPosition (NRaceData::TMotionAttackData * pMotionAttackData)
{
	NRaceData::THitDataContainer::iterator itor = pMotionAttackData->HitDataContainer.begin();

	for (; itor != pMotionAttackData->HitDataContainer.end(); ++itor)
	{
		NRaceData::THitData & rHitData = *itor;

		rHitData.mapHitPosition.clear();

		static const char * c_szWeaponModel = "D:\\Ymir Work\\item/weapon/00010.gr2";
		if (!CResourceManager::Instance().IsFileExist (c_szWeaponModel))
		{
			TraceError ("The file [%s] is not a model or doesn't exist", c_szWeaponModel);
			continue;
		}

		CGraphicThing * pThing;
		pThing = (CGraphicThing*)CResourceManager::Instance().GetResourcePointer (c_szWeaponModel);
		if (!pThing)
		{
			TraceError ("The file [%s] is not a model or doesn't exist", c_szWeaponModel);
			continue;
		}
		m_ActorInstanceAccessor.RegisterModelThing (1, pThing);
		m_ActorInstanceAccessor.SetModelInstance (1, 1, 0);
		m_ActorInstanceAccessor.AttachModelInstance (0, rHitData.strBoneName.c_str(), 1);

		for (float fTime = rHitData.fAttackStartTime; fTime < rHitData.fAttackEndTime; fTime += 1.0f / 120)
		{
			m_ActorInstanceAccessor.SetLocalTime (fTime);
			m_ActorInstanceAccessor.Update();
			m_ActorInstanceAccessor.Deform();

			D3DXMATRIX * pBoneMat, * pCompositeBoneMat;
			m_ActorInstanceAccessor.CGraphicThingInstance::GetBoneMatrix (1, 0, &pBoneMat);
			m_ActorInstanceAccessor.CGraphicThingInstance::GetCompositeBoneMatrix (1, 0, &pCompositeBoneMat);

			D3DXMATRIX matBone;

			CDynamicSphereInstance s;

			s.fRadius = 15.0f;

			matBone = *pCompositeBoneMat;
			s.v3LastPosition.x = matBone._41 = pBoneMat->_41;
			s.v3LastPosition.y = matBone._42 = pBoneMat->_42;
			s.v3LastPosition.z = matBone._43 = pBoneMat->_43;

			D3DXVECTOR3 v3Top (0.0f, 0.0f, rHitData.fWeaponLength);
			D3DXVec3TransformCoord (&v3Top, &v3Top, &matBone);
			s.v3Position = v3Top;

			rHitData.mapHitPosition[fTime] = s;
		}

		m_ActorInstanceAccessor.RegisterModelThing (1, NULL);
		m_ActorInstanceAccessor.SetModelInstance (1, 1, 0);
	}
}

void CSceneObject::RegisterObserver (ISceneObserver * pObserver)
{
	m_SceneObserverList.push_back (pObserver);
}

void CSceneObject::SendLocalTimeToObserver (float fDuration, float fLocalTime)
{
	for (TSceneObserverIterator itor = m_SceneObserverList.begin(); itor != m_SceneObserverList.end(); ++itor)
	{
		ISceneObserver * pObserver = *itor;
		pObserver->SetLocalTime (fDuration, fLocalTime);
	}
}

void CSceneObject::SendPlayToObserver()
{
	for (TSceneObserverIterator itor = m_SceneObserverList.begin(); itor != m_SceneObserverList.end(); ++itor)
	{
		ISceneObserver * pObserver = *itor;
		pObserver->Play (m_isLoop);
	}
}

void CSceneObject::SendStopToObserver()
{
	for (TSceneObserverIterator itor = m_SceneObserverList.begin(); itor != m_SceneObserverList.end(); ++itor)
	{
		ISceneObserver * pObserver = *itor;
		pObserver->Stop();
	}
}

void CSceneObject::ShowMainCharacter (BOOL bFlag)
{
	m_isShowingMainCharacter = bFlag;
}

void CSceneObject::ShowCollisionData (BOOL bFlag)
{
	m_isShowingCollisionData = bFlag;
}

BOOL CSceneObject::SaveAttrFile (const char* c_szFileName)
{
	FILE * File;
	File = fopen (c_szFileName, "wt");

	D3DXVECTOR3 v3Min;
	D3DXVECTOR3 v3Max;
	m_ActorInstanceAccessor.GetBoundBox (&v3Min, &v3Max);
	fprintf (File, "%.2f\t%.2f\t%.2f\t%.2f\n", v3Min.x, v3Min.y, v3Max.x, v3Max.y);
	fclose (File);
	return TRUE;
}

void CSceneObject::Initialize()
{
	Refresh();
}

CSceneObject::CSceneObject()
{
	m_fLocalTime = 0.001f;
	m_fMotionStartTime = 0.0f;
	m_fMotionSpeed = 1.0f;

	m_isPlay = false;
	m_isLoop = false;

	m_icurLoopCount = 0;

	m_dwcurHitDataIndex = 0;

	m_pObjectData = NULL;

	m_ClearColor = D3DXCOLOR (0.4882f, 0.4882f, 0.4882f, 1.0f);

	m_fDuration = 0.0f;

	m_isShowingMainCharacter = FALSE;
	m_isShowingCollisionData = FALSE;
	m_bModelSpecular = FALSE;
	m_bPlayGr2Animation = FALSE;
	m_iSashScaleRace = 0;
	for (int iRace = 0; iRace < 9; ++iRace)
	{
		m_aiSashScale[iRace][0] = 100;
		m_aiSashScale[iRace][1] = 100;
		m_aiSashScale[iRace][2] = 100;
	}
	m_iModelSpecularPower = 100;
	m_fColorBrightness = 0.0f;
	m_fColorSaturation = 1.0f;
	m_fColorContrast = 1.0f;
	m_fColorHue = 0.0f;
	m_fColorVibrance = 1.0f;
	m_fColorSharpness = 0.0f;
	m_bShowGuides = TRUE;

	m_pSelectedAttachingData = NULL;

	m_bMoveSelectedData = false;
	m_bMoveZSelectedData = false;

	m_iGrippedDirection = -1;

	// fly
	m_v3Target = D3DXVECTOR3 (0.0f, -300.0f, 100.0f);
	m_ActorInstanceAccessor.SetFlyTarget (m_v3Target);
}

CSceneObject::~CSceneObject()
{
}

void CSceneObject::SetSashScale (int iRace, int iX, int iY, int iZ)
{
	if (iRace < 0 || iRace >= 9)
		return;
	m_aiSashScale[iRace][0] = iX;
	m_aiSashScale[iRace][1] = iY;
	m_aiSashScale[iRace][2] = iZ;
	if (iRace == m_iSashScaleRace)
		m_ActorInstanceAccessor.SetWingScale (iX * 0.01f, iY * 0.01f, iZ * 0.01f);
}

void CSceneObject::SetSashScaleRace (int iRace)
{
	if (iRace < 0 || iRace >= 9)
		return;
	m_iSashScaleRace = iRace;
	m_ActorInstanceAccessor.SetWingScale (
		m_aiSashScale[iRace][0] * 0.01f,
		m_aiSashScale[iRace][1] * 0.01f,
		m_aiSashScale[iRace][2] * 0.01f);
}

int CSceneObject::GetSashScaleRace() const
{
	return m_iSashScaleRace;
}

void CSceneObject::GetSashScale (int iRace, int * piX, int * piY, int * piZ) const
{
	if (iRace < 0 || iRace >= 9)
	{
		if (piX) *piX = 100;
		if (piY) *piY = 100;
		if (piZ) *piZ = 100;
		return;
	}
	if (piX) *piX = m_aiSashScale[iRace][0];
	if (piY) *piY = m_aiSashScale[iRace][1];
	if (piZ) *piZ = m_aiSashScale[iRace][2];
}
