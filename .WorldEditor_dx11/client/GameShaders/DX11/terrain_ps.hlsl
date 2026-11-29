
#define MAX_LIGHTS 16
#define LIGHT_POINT 1
#define LIGHT_SPOT 2
#define LIGHT_DIRECTIONAL 3

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
	float4 vShadowParams;     // x = opacity (0-120), z = texel size
	float4 vCascadeSplits;
	matrix matShadowBig;
	matrix matShadowLocal;
	matrix matShadowMid;
	matrix matShadowFar;
	matrix matPuddleReflect; // planar puddle mirror VP (world → RT UV)
};

// 1 = sample coarser CSM cascades only where the finer one fades out (ENABLE_CSM_OPTIMIZATION).
// 0 = original receive path (always projects + samples Far, Mid and Local).
// 0 = always underfill with Mid/Far (kills the hard C0 "shadow circle" on ground).
// Lazy = Far/Big only where Mid does not fully cover the pixel. Mid casts a superset
// of Far/Big casters (props min r 40 vs 400/500, trees Mid-only, stones C0+C1+C2),
// so inside Mid the union with the blurrier Far only widened penumbras.
// 28 -> 10 SampleCmp per near pixel on High.
#ifndef CSM_LAZY_RECEIVE
#define CSM_LAZY_RECEIVE 0 // original receive (all cascades) while the camera-dependent shadow loss is isolated
#endif

// TEMP controlled CSM debug (set back to 0 after the EXP diagonal test):
// 0 = normal shading
// 1 = paint cascade coverage: Local=red, Mid=green, Far=magenta, Big=blue; yellow = soft rim
// 2 = keep lighting, force shadow amount = 0 (no SampleCmp)
// 3 = grayscale = shadow amount only (isolates SampleCmp result)
#ifndef TERRAIN_CSM_DEBUG
#define TERRAIN_CSM_DEBUG 0
#endif

bool CsmFarIsMid()
{
	return all(matShadowFar[0] == matShadowMid[0]) && all(matShadowFar[1] == matShadowMid[1])
		&& all(matShadowFar[2] == matShadowMid[2]) && all(matShadowFar[3] == matShadowMid[3]);
}

cbuffer CBPerObject : register(b1)
{
	matrix matWorld;
	matrix matWorldViewProj;
	matrix matTexture0;
	matrix matTexture1;
	float4 vDiffuseColor;
	float4 vSkyTint;
	float4 vMaterialParams;
	float4 vEmissiveColor;
	float4 vSpecularColor;
	float4 vPBRParams;        // x = normalMapEnable, y = normalStrength, z = lightMultiply, w = enableSpecular (slider*1.6 / *3 snow)
	float4 vRenderFlags;      // z = quality 0/1/2
	float4 vParticleColor;
	float4 vParticleParams;   // y = puddleEnable, z = puddleThresh, w = puddleOpacity
};

// v130: GM "Surface Maps" tuning (CShaderManager::BindSurfaceTune, b11).
// Per target 3 float4: A = normal, height, roughness, metallic
//                      B = ao, specular, emissive, sss
//                      C = opacity, displacement, -, -
// sfControl.x = 1 when bound (else every factor reads as 1), y = debug view.
cbuffer CBSurfaceTune : register(b11)
{
	float4 sfTerrainA;
	float4 sfTerrainB;
	float4 sfTerrainC;
	float4 sfTreeA;
	float4 sfTreeB;
	float4 sfTreeC;
	// v131: tree extra (F12) - must match SSurfaceTuneCB (tune[3][12] + control).
	float4 sfTreeD;
	float4 sfTreeE;
	float4 sfTreeF;
	float4 sfControl;
};
float SfTuneK(float v) { return sfControl.x > 0.5f ? v : 1.0f; }
int SfDebugView() { return sfControl.x > 0.5f ? (int)(sfControl.y + 0.5f) : 0; }

struct Light
{
	float4 Position;
	float4 Direction;
	float4 Color;
	float4 Attenuation;
};

cbuffer CBLighting : register(b2)
{
	Light lights[MAX_LIGHTS];
	float4 globalAmbient;
	int numActiveLights;
	int3 _padLighting;
};

Texture2D    texColor       : register(t0);
Texture2D    texSplat       : register(t1);
Texture2D    texShadowBig   : register(t2);
Texture2D    texShadowLocal : register(t3);
Texture2D    texShadowMid   : register(t4);
Texture2D    texShadowFar   : register(t5);
Texture2D    texNormal      : register(t6);
Texture2D    texPuddleReflect : register(t7); // planar puddle reflection RT
Texture2D    texGlowBlob      : register(t8); // skill glow lighting reflection map
SamplerState samLinear : register(s0);
SamplerState samClamp  : register(s1);
SamplerComparisonState samShadowCmp : register(s2);

struct PS_INPUT
{
	float4 Position   : SV_POSITION;
	float3 WorldPos   : TEXCOORD0;
	float3 WorldNorm  : TEXCOORD1;
	float2 TexCoord0  : TEXCOORD2;
	float2 TexCoord1  : TEXCOORD3;
	float  FogFactor  : TEXCOORD4;
	float3 Diffuse    : TEXCOORD5;
	float2 ScreenPos  : TEXCOORD6;
};

// ---------------------------------------------------------------------------
// Single-pass multi-layer terrain (CPU sets tlInfo.x = layer count, 0 = legacy
// one-pass-per-splat-layer path). Each layer: own color/normal tiling (tlU/tlV
// rows = layer texture transform), own splat alpha (same splat UV for all).
// Materials are composited back-to-front exactly like the SRCALPHA blend of the
// legacy passes, then lit ONCE (shadows, spec, puddles, fog run 1x per pixel
// instead of once per covering layer).
// ---------------------------------------------------------------------------
#define TERRAIN_MAX_LAYERS 8
cbuffer CBTerrainLayers : register(b10)
{
	uint4  tlInfo;                    // x = layer count, y = sampler max aniso (1..16)
	float4 tlU[TERRAIN_MAX_LAYERS];   // uv.x = dot(float4(worldPos, 1), tlU[i])
	float4 tlV[TERRAIN_MAX_LAYERS];   // uv.y = dot(float4(worldPos, 1), tlV[i])
};
Texture2D texLayerColor[TERRAIN_MAX_LAYERS]  : register(t9);
Texture2D texLayerSplat[TERRAIN_MAX_LAYERS]  : register(t17);
Texture2D texLayerNormal[TERRAIN_MAX_LAYERS] : register(t25);
Texture2D texLayerRough[TERRAIN_MAX_LAYERS] : register(t33);
Texture2D texLayerAO[TERRAIN_MAX_LAYERS] : register(t41);
Texture2D texLayerHeight[TERRAIN_MAX_LAYERS] : register(t49);
Texture2D texLayerORM[TERRAIN_MAX_LAYERS] : register(t57);
Texture2D texRough : register(t65);
Texture2D texAO : register(t66);
Texture2D texHeight : register(t67);
Texture2D texORM : register(t68);

// Mip level the hardware would pick (anisotropic footprint), from explicit
// gradients — usable inside per-layer branches where implicit derivatives are not.
float TerrainLodFromGrad(float2 dx, float2 dy, float2 texSize, float maxAniso)
{
	float2 px = dx * texSize;
	float2 py = dy * texSize;
	float lx = dot(px, px);
	float ly = dot(py, py);
	float pMax = sqrt(max(lx, ly));
	float pMin = sqrt(min(lx, ly));
	float n = min(ceil(pMax / max(pMin, 1e-6f)), max(maxAniso, 1.0f));
	return max(log2(max(pMax / n, 1e-6f)), 0.0f);
}

// Same POM-lite as the legacy path, gradient-explicit.


float TerrainMask(Texture2D tex, float2 uv, float2 dx, float2 dy, float fallback)
{
	uint w, h;
	tex.GetDimensions(w, h);
	return w > 0 ? tex.SampleGrad(samLinear, uv, dx, dy).r : fallback;
}

float3 TerrainDecodeNormal(float3 sampleValue, bool bc5, bool signedBC5)
{
	float3 n = sampleValue * 2.0f - 1.0f;
	if (bc5 || signedBC5)
	{
		float2 xy = signedBC5 ? sampleValue.rg : n.xy;
		n = float3(xy, sqrt(saturate(1.0f - dot(xy, xy))));
	}
	return normalize(n + float3(0, 0, 1e-6f));
}

float3 TerrainToLinear(float3 c)
{
	return lerp(c / 12.92f, pow(max((c + 0.055f) / 1.055f, 0.0f), 2.4f), step(0.04045f, c));
}

float3 TerrainToSRGB(float3 c)
{
	c = max(c, 0.0f);
	return lerp(c * 12.92f, 1.055f * pow(c, 1.0f / 2.4f) - 0.055f, step(0.0031308f, c));
}

float2 TerrainPOM(Texture2D orm, Texture2D heightTex, float2 uv, float2 dx, float2 dy,
	float3 viewTS, float strength)
{
	uint ormWidth, ormHeight, heightWidth, heightRows;
	orm.GetDimensions(ormWidth, ormHeight);
	heightTex.GetDimensions(heightWidth, heightRows);
	if (ormWidth == 0 || heightWidth == 0 || strength <= 0.0f || viewTS.z <= 0.12f)
		return uv;
	float2 delta = (viewTS.xy / max(viewTS.z, 0.25f)) * (strength / 8.0f);
	float depth = 1.0f;
	float previousGap = 0.0f;
	[loop] for (int stepIndex = 0; stepIndex <= 8; ++stepIndex)
	{
		float gap = depth - heightTex.SampleGrad(samLinear, uv, dx, dy).r;
		if (gap <= 0.0f)
			return stepIndex == 0 ? uv : uv + delta * saturate(-gap / max(previousGap - gap, 1e-5f));
		previousGap = gap;
		uv -= delta;
		depth -= 0.125f;
	}
	return uv + delta;
}

float4 TerrainSurface(Texture2D orm, Texture2D rough, Texture2D ao, Texture2D relief,
	float2 uv, float2 dx, float2 dy, out float isPbr)
{
	uint w, h;
	orm.GetDimensions(w, h);
	isPbr = w > 0 ? 1.0f : 0.0f;
	if (w > 0)
	{
		float3 mask = orm.SampleGrad(samLinear, uv, dx, dy).rgb;
		return float4(mask.g, mask.r, TerrainMask(relief, uv, dx, dy, 0.5f), mask.b);
	}
	return float4(TerrainMask(rough, uv, dx, dy, 0.85f),
		TerrainMask(ao, uv, dx, dy, 1.0f), TerrainMask(relief, uv, dx, dy, 0.5f), 0.0f);
}

float3 TerrainPbrSun(float3 n, float3 L, float3 V, float3 color, float roughness, float metal, float specular)
{
	float3 halfVector = L + V;
	float3 H = halfVector * rsqrt(max(dot(halfVector, halfVector), 1e-5f));
	float NoL = saturate(dot(n, L)), NoV = saturate(dot(n, V));
	float NoH = saturate(dot(n, H)), VoH = saturate(dot(V, H));
	float alpha = roughness * roughness, a2 = alpha * alpha;
	float d = NoH * NoH * (a2 - 1.0f) + 1.0f;
	float distribution = a2 / max(3.141593f * d * d, 1e-5f);
	float visibility = 0.5f / max(NoL * sqrt(NoV * NoV * (1.0f - a2) + a2)
		+ NoV * sqrt(NoL * NoL * (1.0f - a2) + a2), 0.025f);
	float3 f0 = lerp(0.04f.xxx, color, metal);
	float3 F = f0 + (1.0f - f0) * pow(1.0f - VoH, 5.0f);
	float3 diffuse = color * (1.0f - F) * (1.0f - metal) / 3.141593f;
	return (diffuse + distribution * visibility * F * specular) * NoL;
}

void TerrainMultiLayerMaterial(float3 worldPos, float2 splatUV, bool bNormal, float3 geoN,
	out float4 colorOut, out float4 nmOut, out float nmLodOut, out float4 materialOut, out float pbrOut, out float3 linearOut)
{
	const uint count = min(tlInfo.x, (uint)TERRAIN_MAX_LAYERS);
	const float maxAniso = (float)max(tlInfo.y, 1u);
	const float4 wp4 = float4(worldPos, 1.0f);
	const float3 dWx = ddx(worldPos);
	const float3 dWy = ddy(worldPos);
	const float3 toEye = vCameraPos.xyz - worldPos;
	const float eyeDistance = length(toEye);
	const float3 view = toEye / max(eyeDistance, 1e-5f);
	const float pomStrength = 0.015f * saturate(SfTuneK(sfTerrainA.y)) * (1.0f - smoothstep(900.0f, 2600.0f, eyeDistance));
	const float2 dSx = ddx(splatUV);
	const float2 dSy = ddy(splatUV);

	// 1) Layer blend factors (base layer is opaque).
	float a[TERRAIN_MAX_LAYERS];
	a[0] = 1.0f;
	[unroll] for (int i = 1; i < TERRAIN_MAX_LAYERS; ++i)
	{
		a[i] = 0.0f;
		if ((uint)i < count)
		{
			float s = min(1.0f, texLayerSplat[i].SampleGrad(samClamp, splatUV, dSx, dSy).a * 1.5f) * vDiffuseColor.a;
			a[i] = (s < 0.0156f) ? 0.0f : s; // same cut as the legacy discard
		}
	}

	colorOut = float4(0.0f, 0.0f, 0.0f, 1.0f);
	nmOut = float4(0.5f, 0.5f, 1.0f, 1.0f);
	nmLodOut = 0.0f;
	materialOut = float4(0.85f, 1.0f, 0.5f, 0.0f);
	pbrOut = 0.0f;
	linearOut = 0.0f;

	// 3) Composite materials in the legacy pass order (ascending texture index).
	[unroll] for (int k = 0; k < TERRAIN_MAX_LAYERS; ++k)
	{
		if ((uint)k < count && a[k] > 0.0f)
		{
			float2 uv = float2(dot(wp4, tlU[k]), dot(wp4, tlV[k]));
			float2 dx = float2(dot(dWx, tlU[k].xyz), dot(dWx, tlV[k].xyz));
			float2 dy = float2(dot(dWy, tlU[k].xyz), dot(dWy, tlV[k].xyz));

			float nmW, nmH;
			texLayerNormal[k].GetDimensions(nmW, nmH);
			const float nmLod = TerrainLodFromGrad(dx, dy, float2(nmW, nmH), maxAniso);


			float3 viewTS = float3(dot(view, normalize(tlU[k].xyz + 1e-8f)),
				dot(view, normalize(tlV[k].xyz + 1e-8f)), dot(view, geoN));
			uv = TerrainPOM(texLayerORM[k], texLayerHeight[k], uv, dx, dy, viewTS, pomStrength * a[k]);
			float4 c = texLayerColor[k].SampleGrad(samLinear, uv, dx, dy);
			bool srgbView = (tlInfo.w & (1u << k)) != 0;
			linearOut = lerp(linearOut, srgbView ? c.rgb : TerrainToLinear(c.rgb), a[k]);
			if (srgbView)
				c.rgb = TerrainToSRGB(c.rgb);
			float3 n = bNormal ? TerrainDecodeNormal(
				texLayerNormal[k].SampleGrad(samLinear, uv, dx, dy).rgb,
				(tlInfo.z & (1u << k)) != 0, (tlInfo.z & (1u << (k + 8))) != 0) : float3(0,0,1);
			colorOut = lerp(colorOut, c, a[k]);
			float layerPbr;
			float4 detail = TerrainSurface(texLayerORM[k], texLayerRough[k], texLayerAO[k],
				texLayerHeight[k], uv, dx, dy, layerPbr);
			pbrOut = lerp(pbrOut, layerPbr, a[k]);
			materialOut = lerp(materialOut, detail, a[k]);
			nmOut.rgb = lerp(nmOut.rgb, n * 0.5f + 0.5f, a[k]);
			nmLodOut = lerp(nmLodOut, nmLod, a[k]);
		}
	}
}

float2 ClipToShadowUV(float4 clipSpace)
{
	float2 uv = clipSpace.xy / max(clipSpace.w, 0.00001f);
	return float2(0.5f * uv.x, -0.5f * uv.y) + 0.5f;
}


// 9-tap Vogel disk — same cost as 3x3 grid, circular falloff (no square PCF corners).
// 5x5 grid melted leaf detail into blobs; keep tap count at 9.
// 4-tap tent PCF. Each SampleCmp is already a 2x2 bilinear PCF (LINEAR comparison
// sampler), so 4 taps at +-r texels give a smooth tent: r=0.5 is an exact 3x3
// tent, larger r widens the penumbra. Replaces the fixed 9-tap Vogel disk
// (visible ring/banding pattern, kernel sized for the WRONG map: one texel
// size for 2048 and 1024 cascades) — 4 compares instead of 9, stable edges.
// Texel size is read from the bound map so C0/C1/C2/C3 each filter correctly.
float CsmTent4Lit(Texture2D shadowMap, float2 uv, float d, float radiusTexels)
{
	float w, h;
	shadowMap.GetDimensions(w, h);
	const float2 t = radiusTexels / max(float2(w, h), float2(1.0f, 1.0f));
	float lit = shadowMap.SampleCmpLevelZero(samShadowCmp, uv + float2(-t.x, -t.y), d);
	lit += shadowMap.SampleCmpLevelZero(samShadowCmp, uv + float2( t.x, -t.y), d);
	lit += shadowMap.SampleCmpLevelZero(samShadowCmp, uv + float2(-t.x,  t.y), d);
	lit += shadowMap.SampleCmpLevelZero(samShadowCmp, uv + float2( t.x,  t.y), d);
	return lit * 0.25f;
}

float SampleShadowManual(Texture2D shadowMap, float2 uv, float depth, float texelScale, float bias, float radiusMul = 1.0f)
{
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	if (depth < 0.0f || depth > 1.0f)
		return 0.0f;
	return 1.0f - CsmTent4Lit(shadowMap, uv, depth - bias, 0.5f * max(radiusMul, 0.50f));
}

float CascadeBorderFade(float4 clipSpace)
{
	float2 uv = ClipToShadowUV(clipSpace);
	if (uv.x <= 0.0f || uv.x >= 1.0f || uv.y <= 0.0f || uv.y >= 1.0f)
		return 0.0f;
	float edge = min(min(uv.x, 1.0f - uv.x), min(uv.y, 1.0f - uv.y));
	// Soft Mid↔Far blend so walking away does not hard-cut contact shadows.
	return smoothstep(0.0f, 0.16f, edge);
}

float SampleCascade(Texture2D shadowMap, float4 clipSpace, float texelScale, float bias, float radiusMul = 1.0f)
{
	float2 uv = ClipToShadowUV(clipSpace);
	float depth = clipSpace.z / max(clipSpace.w, 0.00001f);
	return SampleShadowManual(shadowMap, uv, depth, texelScale, bias, radiusMul);
}

// Hard 1-tap — thin char tips (hooves / sash) swim under even a tiny PCF kernel.
float SampleCascadeHard(Texture2D shadowMap, float4 clipSpace, float bias)
{
	float2 uv = ClipToShadowUV(clipSpace);
	float depth = clipSpace.z / max(clipSpace.w, 0.00001f);
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	if (depth < 0.0f || depth > 1.0f)
		return 0.0f;
	float lit = shadowMap.SampleCmpLevelZero(samShadowCmp, uv, depth - bias);
	return 1.0f - lit;
}

float CalcAttenuation(float distance, float4 atten)
{
	if (distance > atten.w) return 0.0f;
	return 1.0f / (atten.x + atten.y * distance + atten.z * distance * distance);
}

float3 ApplyModernFog(float3 color, float4 fogParams, float4 fogColor, float dist, float worldZ, float camZ)
{
	// Classic Metin2 DX9 linear fog (D3DFOG_LINEAR + RANGEFOGENABLE).
	// fogFactor 1 = clear (near), 0 = full fog (far). No density film on screen.
	worldZ = worldZ;
	camZ = camZ;
	if (fogParams.w < 0.5f)
		return color;
	float start = fogParams.x;
	float endDist = fogParams.y;
	if (endDist < start)
	{
		float tmp = start;
		start = endDist;
		endDist = tmp;
	}
	if (endDist <= start + 1.0f)
		return color;
	if (dist <= start)
		return color;
	// Linear, ca fog-ul DX9 din Prisma: aproape clar, departe se topeste in culoarea cerului.
	float tFog = saturate((dist - start) / (endDist - start));
	return lerp(color, fogColor.rgb, tFog);
}

float3 ApplyModernFog(float3 color, float4 fogParams, float4 fogColor, float dist)
{
	return ApplyModernFog(color, fogParams, fogColor, dist, 0.0f, 0.0f);
}

float ComputeCascadeShadow(float3 worldPos, float3 nrmWS)
{
	if (vShadowParams.x <= 0.0f)
		return 0.0f;

	float opacity = saturate(vShadowParams.x / 120.0f);
	opacity = clamp(opacity, 0.55f, 0.78f);
	// Flat up bias (ignore noisy terrain normals — nrmWS*0.55 flamed on sand).
	nrmWS = float3(0.0f, 0.0f, 1.0f);
	float4 wp = float4(worldPos + nrmWS * 0.12f, 1.0f);

	// Classic cookie (Low only): chars on matShadowLocal, trees on matShadowBig.
	// Vogel disk softens square texel stairs; keep char radius tighter (no flame).
	if (vTime.w > 0.5f)
	{
		// Low: soft, light shadows (chars + props + trees) — not ink blobs.
		opacity = clamp(saturate(vShadowParams.x / 120.0f), 0.35f, 0.60f);
		float cookie = 1.0f;
		float edgeFade = 0.0f;
		float ts = (vShadowParams.z > 0.0f) ? vShadowParams.z : (1.0f / 2048.0f);
		ts *= 0.95f;
		// Cookie is color UV, not depth — Z lift slides UV under angled light
		// and kills the feet blob in top-down camera.
		float4 wpCookie = float4(worldPos, 1.0f);
		// Soft UV rim — hard 0..1 clip drew the visible "rectangle" around the player.
		const float cookieFadeMargin = 0.10f;

		float4 spChar = mul(wpCookie, matShadowLocal);
		float2 uvC = spChar.xy;
		if (uvC.x > 0.0f && uvC.x < 1.0f && uvC.y > 0.0f && uvC.y < 1.0f)
		{
			float fadeC = saturate(uvC.x / cookieFadeMargin)
			            * saturate((1.0f - uvC.x) / cookieFadeMargin)
			            * saturate(uvC.y / cookieFadeMargin)
			            * saturate((1.0f - uvC.y) / cookieFadeMargin);
			// 4 bilinear taps on a rotated grid (was 9-tap Vogel): same softness on a
			// colour cookie, less than half the fetches per Low terrain pixel.
			float tsC = ts * 0.50f;
			const float2 o0 = float2( 0.38f,  0.92f) * tsC;
			const float2 o1 = float2( 0.92f, -0.38f) * tsC;
			float c = texShadowLocal.Sample(samClamp, uvC + o0).r;
			c += texShadowLocal.Sample(samClamp, uvC - o0).r;
			c += texShadowLocal.Sample(samClamp, uvC + o1).r;
			c += texShadowLocal.Sample(samClamp, uvC - o1).r;
			cookie = min(cookie, lerp(1.0f, c * 0.25f, fadeC));
			edgeFade = max(edgeFade, fadeC);
		}

		float4 spTree = mul(wpCookie, matShadowBig);
		float2 uvT = spTree.xy;
		if (uvT.x > 0.0f && uvT.x < 1.0f && uvT.y > 0.0f && uvT.y < 1.0f)
		{
			float fadeT = saturate(uvT.x / cookieFadeMargin)
			            * saturate((1.0f - uvT.x) / cookieFadeMargin)
			            * saturate(uvT.y / cookieFadeMargin)
			            * saturate((1.0f - uvT.y) / cookieFadeMargin);
			// 4 bilinear taps on a rotated grid (was 9-tap Vogel): same softness on a
			// colour cookie, less than half the fetches per Low terrain pixel.
			float tsT = ts * 0.85f;
			const float2 o0 = float2( 0.38f,  0.92f) * tsT;
			const float2 o1 = float2( 0.92f, -0.38f) * tsT;
			float c = texShadowBig.Sample(samClamp, uvT + o0).r;
			c += texShadowBig.Sample(samClamp, uvT - o0).r;
			c += texShadowBig.Sample(samClamp, uvT + o1).r;
			c += texShadowBig.Sample(samClamp, uvT - o1).r;
			cookie = min(cookie, lerp(1.0f, c * 0.25f, fadeT));
			edgeFade = max(edgeFade, fadeT);
		}

		float sh = saturate((1.0f - cookie) * 1.15f) * edgeFade;
		return saturate(sh * opacity);
	}

	float texelScale = (vShadowParams.z > 0.0f) ? vShadowParams.z : (1.0f / 4096.0f);

	// Local (C0) = animated chars/mobs (updated every frame).
	// Mid/Far/Big = environment (amortized). max()+fade — never lerp Mid over Far.
	float4 spLocal = mul(wp, matShadowLocal);
	float fadeL = CascadeBorderFade(spLocal);
	float4 spMid = mul(wp, matShadowMid);
	float fadeM = CascadeBorderFade(spMid);
	float4 spFar = mul(wp, matShadowFar);
	float fadeF = CascadeBorderFade(spFar);
	float4 spBig = mul(wp, matShadowBig);
	float fadeB = CascadeBorderFade(spBig);

	// Local = animated chars. HARD sample — PCF made hoof/sash tip shadows tremble.
	// Mid+ keep soft PCF for canopy/props.
	float sh = 0.0f;
	if (fadeL > 0.0f)
		sh = max(sh, SampleCascadeHard(texShadowLocal, spLocal, 0.00070f) * fadeL);
	if (fadeM > 0.0f)
		// v128: tighter Mid filter (1.45 -> 1.05) with the 3072 Mid map: crisper.
		sh = max(sh, SampleCascade(texShadowMid, spMid, texelScale, 0.00048f, 1.05f) * fadeM);
#if CSM_LAZY_RECEIVE
	// Mid + Far always (Mid is NOT a full caster superset: shadows that only
	// exist in Far vanished up close). Big only where Far fully covers → skip.
	{
		if (fadeF > 0.0f)
			sh = max(sh, SampleCascade(texShadowFar, spFar, texelScale, 0.00052f, 1.15f) * fadeF);
		const float depthF = spFar.z / max(spFar.w, 0.00001f);
		const bool bFarCovers = (fadeF >= 0.999f) && depthF > 0.0f && depthF < 1.0f;
		if (!bFarCovers && fadeB > 0.0f)
			sh = max(sh, SampleCascade(texShadowBig, spBig, texelScale, 0.00058f, 1.25f) * fadeB);
	}
#else
	// Lazy select: C1 ⊇ C2 ⊇ C3 casters (stones/props/trees in all three).
	// Near the player: Local + Mid only (10 compares instead of 28).
	{
		const float depthM = spMid.z / max(spMid.w, 0.00001f);
		const bool bMidCovers = (fadeM >= 0.999f) && depthM > 0.0f && depthM < 1.0f;
		const float depthF = spFar.z / max(spFar.w, 0.00001f);
		const bool bFarCovers = (fadeF >= 0.999f) && depthF > 0.0f && depthF < 1.0f;
		if (!bMidCovers && fadeF > 0.0f)
			sh = max(sh, SampleCascade(texShadowFar, spFar, texelScale, 0.00052f, 1.15f) * fadeF);
		if (!bMidCovers && !bFarCovers && fadeB > 0.0f)
			sh = max(sh, SampleCascade(texShadowBig, spBig, texelScale, 0.00058f, 1.25f) * fadeB);
	}
#endif

	return saturate(sh * opacity);
}

// Coverage tint for TERRAIN_CSM_DEBUG==1 (no SampleCmp — pure cascade UV ownership).
float3 TerrainCascadeCoverageColor(float3 worldPos)
{
	float4 wp = float4(worldPos + float3(0.0f, 0.0f, 0.12f), 1.0f);
	float fadeL = CascadeBorderFade(mul(wp, matShadowLocal));
	float fadeM = CascadeBorderFade(mul(wp, matShadowMid));
	float fadeF = CascadeBorderFade(mul(wp, matShadowFar));
	float fadeB = CascadeBorderFade(mul(wp, matShadowBig));

	float3 cov = float3(0.12f, 0.12f, 0.12f); // outside all cascades
	if (fadeB > 0.0f) cov = float3(0.15f, 0.25f, 1.00f); // Big
	if (fadeF > 0.0f) cov = float3(1.00f, 0.15f, 1.00f); // Far
	if (fadeM > 0.0f) cov = float3(0.15f, 1.00f, 0.20f); // Mid
	if (fadeL > 0.0f) cov = float3(1.00f, 0.18f, 0.12f); // Local wins
	float rim = 0.0f;
	rim = max(rim, (fadeL > 0.02f && fadeL < 0.98f) ? 1.0f : 0.0f);
	rim = max(rim, (fadeM > 0.02f && fadeM < 0.98f) ? 1.0f : 0.0f);
	rim = max(rim, (fadeF > 0.02f && fadeF < 0.98f) ? 1.0f : 0.0f);
	rim = max(rim, (fadeB > 0.02f && fadeB < 0.98f) ? 1.0f : 0.0f);
	if (rim > 0.5f)
		cov = lerp(cov, float3(1.0f, 1.0f, 0.15f), 0.55f);
	return cov;
}

float PuddleHash(float2 p)
{
	float3 p3 = frac(float3(p.xyx) * 0.1031f);
	p3 += dot(p3, p3.yzx + 33.33f);
	return frac((p3.x + p3.y) * p3.z);
}

float PuddleValueNoise(float2 uv)
{
	float2 i = floor(uv);
	float2 f = frac(uv);
	f = f * f * (3.0f - 2.0f * f);
	float a = PuddleHash(i);
	float b = PuddleHash(i + float2(1.0f, 0.0f));
	float c = PuddleHash(i + float2(0.0f, 1.0f));
	float d = PuddleHash(i + float2(1.0f, 1.0f));
	return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float PuddleFbm(float2 p)
{
	float v = 0.0f;
	float a = 0.50f;
	[unroll] for (int i = 0; i < 3; ++i)
	{
		v += a * PuddleValueNoise(p);
		p = p * 2.03f + float2(17.1f, 9.7f);
		a *= 0.50f;
	}
	return v;
}

// Procedural rain-drop rings (2 cell layers). Returns a tangent-space XY normal
// offset. Pure ALU, evaluated only on puddle pixels while it rains — CPU splash
// effects stay capped (SnowParticle.cpp).
float2 RainRipples(float2 worldXY, float t)
{
	float2 n = float2(0.0f, 0.0f);
	[unroll] for (int L = 0; L < 2; ++L)
	{
		const float scale = (L == 0) ? 0.020f : 0.031f;
		float2 p = worldXY * scale + ((L == 0) ? float2(0.0f, 0.0f) : float2(17.3f, 5.1f));
		float2 cell = floor(p);
		float2 f = p - cell;
		float h1 = PuddleHash(cell + 13.1f * (float)L);
		float h2 = PuddleHash(cell + 7.7f + 3.3f * (float)L);
		float h3 = PuddleHash(cell + 29.5f + 1.1f * (float)L);
		float2 c = float2(0.25f + 0.5f * h1, 0.25f + 0.5f * h2);
		float ph = frac(t * (1.10f + 0.40f * (float)L) + h3);
		float2 d = f - c;
		float r = length(d);
		float x = (r - ph * 0.24f) * 30.0f;
		float ring = sin(x * 3.14159f) * saturate(1.0f - abs(x));
		float fade = 1.0f - ph;
		n += (d / max(r, 1e-3f)) * (ring * fade * fade);
	}
	return n;
}

float4 main(PS_INPUT input) : SV_TARGET
{
	// Clip only while water reflection pass sets waterLevel in vShadowParams.y (>1).
	if (vShadowParams.y > 1.0f)
		clip(input.WorldPos.z - (vShadowParams.y + 6.0f));
	float2 splatUV = clamp(input.TexCoord1, 0.001f, 0.999f);
	const bool bMultiLayer = (tlInfo.x > 0u);

	float normalEnable = vPBRParams.x;
	// UI "Putere relief": 0.50..1.50 (50%..150%) — same range as DX9 g_terrainNormalStrength
	float normalStrength = clamp(vPBRParams.y, 0.50f, 1.50f);
	// Relief curve: 50..100% unchanged, 100..150% climbs to 2.2x (old top was 1.5x
	// and barely read on sand/rock). bumpK drives slope, cavity and parallax.
	float bumpK = (normalStrength <= 1.0f) ? normalStrength : (1.0f + (normalStrength - 1.0f) * 2.4f);
	float normalTune = SfTuneK(sfTerrainA.x);
	bumpK *= 2.0f * normalTune / (1.0f + normalTune);
	float lightMultiply = clamp(vPBRParams.z, 0.25f, 1.50f);
	// C++ uploads fLightSpecularPower * 1.6 (or *3 snow) — DX9 c13 enableSpecular
	float enableSpecular = clamp(vPBRParams.w, 0.0f, 6.0f);

	float3 geoN = input.WorldNorm;
	if (dot(geoN, geoN) < 0.01f)
		geoN = float3(0.0f, 0.0f, 1.0f);
	geoN = normalize(geoN);
	float3 N = geoN;
	float3 Nspec = geoN; // sun glint normal: classic strength, never the boosted relief
	float3 nm = float3(0.0f, 0.0f, 1.0f);
	float3 nmSample = float3(0.5f, 0.5f, 1.0f);
	float nmHeight = 0.5f;
	float4 material = float4(0.85f, 1.0f, 0.5f, 0.0f);
	float pbrWeight = 0.0f;
	float3 linearAlbedo = 0.0f;
	float bumpFade = 0.0f;

	float4 colorTex;
	float4 nmTex = float4(0.5f, 0.5f, 1.0f, 1.0f);
	float nmLod = 0.0f;
	float outAlpha = 1.0f;

	if (bMultiLayer)
	{
		TerrainMultiLayerMaterial(input.WorldPos, splatUV, normalEnable > 0.5f, geoN,
			colorTex, nmTex, nmLod, material, pbrWeight, linearAlbedo);
	}
	else
	{
		float splatAlpha = texSplat.Sample(samClamp, splatUV).a;
		splatAlpha = min(1.0f, splatAlpha * 1.5f);
		// Blended splat layer (CPU sets vMaterialParams.z = 1): a ~0 weight adds
		// nothing under SRCALPHA/INVSRCALPHA — skip POM, CSM, spec, puddles.
		if (vMaterialParams.z > 0.5f && splatAlpha * vDiffuseColor.a < 0.0156f)
			discard;
		outAlpha = splatAlpha * vDiffuseColor.a;

		float2 terrainUV = input.TexCoord0;
		float2 dx = ddx(terrainUV), dy = ddy(terrainUV);
		float3 toEye = vCameraPos.xyz - input.WorldPos;
		float eyeDistance = length(toEye);
		float3 view = toEye / max(eyeDistance, 1e-5f);
		float3 axisU = normalize(float3(matTexture0._11, matTexture0._21, matTexture0._31) + 1e-8f);
		float3 axisV = normalize(float3(matTexture0._12, matTexture0._22, matTexture0._32) + 1e-8f);
		float3 viewTS = float3(dot(view, axisU), dot(view, axisV), dot(view, geoN));
		float pomStrength = 0.015f * saturate(SfTuneK(sfTerrainA.y))
			* (1.0f - smoothstep(900.0f, 2600.0f, eyeDistance));
		terrainUV = TerrainPOM(texORM, texHeight, terrainUV, dx, dy, viewTS, pomStrength);
		material = TerrainSurface(texORM, texRough, texAO, texHeight, terrainUV, dx, dy, pbrWeight);
		colorTex = texColor.SampleGrad(samLinear, terrainUV, dx, dy);
		uint textureFlags = (uint)vMaterialParams.w;
		linearAlbedo = (textureFlags & 2u) ? colorTex.rgb : TerrainToLinear(colorTex.rgb);
		if (textureFlags & 2u)
			colorTex.rgb = TerrainToSRGB(colorTex.rgb);
		if (normalEnable > 0.5f)
		{
			nmTex = texNormal.SampleGrad(samLinear, terrainUV, dx, dy);
			float3 n = TerrainDecodeNormal(nmTex.rgb, (textureFlags & 1u) != 0, (textureFlags & 4u) != 0);
			nmTex.rgb = n * 0.5f + 0.5f;
			nmLod = texNormal.CalculateLevelOfDetail(samLinear, terrainUV);
		}
	}

	const float4 rawMaterial = material;
	// GM tuning affects shading only.
	material.x = saturate(material.x * SfTuneK(sfTerrainA.z));                // roughness
	material.y = pow(saturate(material.y), SfTuneK(sfTerrainB.x));            // ao strength

	// Normal maps teren (toggle) + Putere relief — DX9 TerrainBase:
	//   fullNormal.xy *= g_terrainNormalStrength; then N from tangent NM
	if (normalEnable > 0.5f)
	{
		nmSample = nmTex.rgb;
		nmHeight = material.z;
		nm = nmSample * 2.0f - 1.0f;
		// Far mips average the bumps away anyway; fading by mip keeps distant
		// slopes from sparkling/shimmering while near relief gets the full curve.
		bumpFade = 1.0f - saturate((nmLod - 2.5f) * 0.35f);
		nm.xy *= bumpK * lerp(0.75f, 1.0f, bumpFade);
		nm = normalize(nm);
		float3 upA = abs(geoN.z) < 0.999f ? float3(0, 0, 1) : float3(0, 1, 0);
		float3 T = normalize(cross(upA, geoN));
		float3 B = cross(geoN, T);
		N = normalize(nm.x * T + nm.y * B + nm.z * geoN);
		float3 nmS = nmSample * 2.0f - 1.0f;
		nmS.xy *= bumpK * lerp(0.55f, 0.80f, bumpFade);
		nmS = normalize(nmS);
		Nspec = normalize(nmS.x * T + nmS.y * B + nmS.z * geoN);
	}

	// v130: relief from the height map (screen-space surface gradient), with or
	// without a _n.dds. The GM gain and the resulting slope are bounded. A missing
	// height map reads a constant 0.5 -> zero gradient -> no change.
	{
		const float heightTune = SfTuneK(sfTerrainA.y);
		const float hAmp = 4.0f * heightTune / (1.0f + heightTune) * (1.0f - pbrWeight);
		if (hAmp > 0.01f)
		{
			const float3 dpx = ddx(input.WorldPos);
			const float3 dpy = ddy(input.WorldPos);
			const float dhx = ddx(material.z);
			const float dhy = ddy(material.z);
			const float3 r1 = cross(dpy, geoN);
			const float3 r2 = cross(geoN, dpx);
			const float det = dot(dpx, r1);
			const float3 grad = (det < 0.0f ? -1.0f : 1.0f) * (dhx * r1 + dhy * r2);
			float3 relief = grad * (hAmp / max(abs(det), 1e-5f));
			relief *= min(1.0f, 0.25f / max(length(relief), 1e-5f));
			const float3 Nh = N - relief;
			if (dot(Nh, Nh) > 1e-12f)
			{
				N = normalize(Nh);
				Nspec = normalize(lerp(Nspec, N, 0.5f));
			}
		}
	}

	// Hemisphere ambient (Damaris g_hemisphere): sky vs ground tint by normal.z
	{
		float3 skyHemi = float3(0.55f, 0.62f, 0.78f);
		float3 groundHemi = float3(0.28f, 0.24f, 0.18f);
		float hemi = saturate(geoN.z * 0.5f + 0.5f);
		float3 hemiAmb = lerp(groundHemi, skyHemi, hemi);
		colorTex.rgb = lerp(colorTex.rgb, colorTex.rgb * hemiAmb * 1.35f, 0.18f);
	}

	float3 fromSun = vSunDirection.xyz;
	if (dot(fromSun, fromSun) <= 0.01f && lights[0].Direction.w > 0.5f)
		fromSun = lights[0].Direction.xyz;
	if (fromSun.z > 0.0f)
		fromSun = -fromSun;
	float3 L = float3(0.35f, 0.25f, 0.90f);
	if (dot(fromSun, fromSun) > 0.01f)
		L = normalize(-fromSun);
	// Diffuse: keep a tiny upward bias so flats aren't black with low sun.
	// Specular uses raw L (no Z lift) so the glint follows the real sun, not "from the sky".
	float3 Ldiff = normalize(L);
	if (Ldiff.z < 0.05f)
		Ldiff = normalize(float3(Ldiff.xy, max(-Ldiff.z, 0.25f)));
	float3 Lspec = normalize(L);

	float3 V = normalize(vCameraPos.xyz - input.WorldPos);
	float up = saturate(geoN.z);
	// DX9 uses bumped NM for diffuse — relief must change lighting when strength changes
	float NdotLgeo = saturate(dot(geoN, Ldiff));
	float NdotLbump = saturate(dot(N, Ldiff));
	// v130: the height-map relief also shades with normal maps OFF.
	float sunLand = (normalEnable > 0.5f || SfTuneK(sfTerrainA.y) > 0.01f) ? NdotLbump : NdotLgeo;
	float skyFill = 0.14f + 0.08f * up;
	// Relief must stay readable inside shadows: sky fill and ambient follow the
	// bumped normal and the height-map cavity (sunTerm alone vanished under CSM).
	float reliefAO = 1.0f;
	if (normalEnable > 0.5f)
	{
		float upB = saturate(N.z);
		skyFill = 0.14f + 0.08f * lerp(up, upB, saturate(bumpK * 0.6f));
		float cavity = lerp(1.0f, 0.62f + 0.38f * nmHeight, saturate((bumpK - 0.45f) * 0.55f) * bumpFade);
		float slopeShade = lerp(1.0f, 0.80f + 0.20f * upB, saturate(bumpK - 0.5f) * bumpFade);
		reliefAO = cavity * slopeShade;
	}
	// v130: height-map cavities darken (with or without normal maps).
	reliefAO *= lerp(1.0f, 0.86f + 0.14f * material.z, saturate(0.25f * SfTuneK(sfTerrainA.y)));
	float sunI = saturate(vSunDirection.w);
	float sunLum = 0.78f;
	if (lights[0].Direction.w > 0.5f && dot(lights[0].Color.rgb, lights[0].Color.rgb) > 0.01f)
		sunLum = dot(saturate(lights[0].Color.rgb), float3(0.2126f, 0.7152f, 0.0722f));

	float sh = 0.0f;
#if TERRAIN_CSM_DEBUG == 1
	{
		// Controlled test: if the EXP diagonal matches a yellow rim / color boundary,
		// the seam is cascade UV ownership. If the diagonal cuts through a solid color,
		// the bug is SampleCmp / lighting / resource state — not cascade split.
		float3 cov = TerrainCascadeCoverageColor(input.WorldPos);
		return float4(cov, 1.0f);
	}
#elif TERRAIN_CSM_DEBUG == 2
	// Lighting stays on; shadow sampling forced off.
	sh = 0.0f;
#elif TERRAIN_CSM_DEBUG == 3
	if (vShadowParams.x > 0.0f)
		sh = ComputeCascadeShadow(input.WorldPos, geoN);
	{
		float g = saturate(sh);
		return float4(g, g, g, 1.0f);
	}
#else
	if (vShadowParams.x > 0.0f)
		sh = ComputeCascadeShadow(input.WorldPos, geoN);
#endif
	// Seabed keeps its shadows. Zeroing them when the player stepped into the
	// water-Z radius made the bands under the river vanish (they are terrain,
	// seen through the sheet, not a water-surface receive).

	float3 amb = saturate(globalAmbient.rgb);
	float ambL = dot(amb, float3(0.30f, 0.50f, 0.20f));
	amb = lerp(amb, ambL.xxx, 0.75f);
	amb = max(amb, float3(0.16f, 0.17f, 0.18f));
	amb = min(amb, float3(0.38f, 0.39f, 0.40f));

	float sunVis = (1.0f - sh * 0.82f);
	float sunISafe = max(sunI, 0.55f);
	float sunLumSafe = max(min(sunLum, 1.00f), 0.55f);
	float sunTerm = (skyFill + sunLand * 1.05f) * sunISafe * sunLumSafe * sunVis;
	// Relief cavity darkens only the ambient part; direct sun stays full so the
	// sun sheen/raza on sand keeps its strength.
	float3 LightIntensity = amb * reliefAO + sunTerm * clamp(lightMultiply, 0.35f, 1.35f);
	float3 LightIntensitySpec = amb + sunTerm * clamp(lightMultiply, 0.35f, 1.35f);

	float3 sunColor = float3(1.00f, 0.97f, 0.88f);
	if (lights[0].Direction.w > 0.5f && dot(lights[0].Color.rgb, lights[0].Color.rgb) > 0.01f)
		sunColor = saturate(lights[0].Color.rgb * 0.35f + float3(0.70f, 0.62f, 0.48f));
	float3 sunSpecCol = sunColor;

	// Specular Light Intensity — TEREN ONLY.
	// Must UNITE with the sun: tight Blinn/Phong along L, gated by looking toward sun on XY.
	// Removed: floorAmt / soft fill / NflatLit (those made a huge "from the sky" white blob).
	float specCtrl = max(enableSpecular, clamp(vShadowParams.w, 0.0f, 2.0f) * 1.6f);
	// Underwater seabed: kill sun glint — it shows through transparent water as a white flood.
	// Water_ps owns the sun reflection on the surface.
	{
		// Fade with depth instead of a hard cut at the water line: the cut drew a
		// sharp dark contour along every shore (wet sand had no sheen, dry sand
		// right next to it did) whenever the camera looked away from the sun.
		float waterSurfZ = (vShadowParams.y < -1.0f) ? -vShadowParams.y : 0.0f;
		if (waterSurfZ > 1.0f)
			specCtrl *= 1.0f - smoothstep(0.0f, 60.0f, waterSurfZ - input.WorldPos.z);
	}
	// v130: AO map really darkens (was 70..100% only).
	float3 baseLit = colorTex.rgb * LightIntensity * lerp(0.25f, 1.0f, material.y);
	float3 lit = baseLit;
	if (specCtrl > 0.01f)
	{
		float3 H = normalize(Lspec + V);
		float specMapR = 0.65f;
		if (normalEnable > 0.5f)
			specMapR = saturate(nmSample.r * 0.55f + 0.45f);

		// World-space bumped normal (not tangent NM vs world H)
		float NdotH = saturate(dot(Nspec, H));
		NdotH = max(NdotH, saturate(dot(geoN, H)));

		float roughness = clamp(material.x, 0.25f, 0.98f);
		// Mid lobe — tight enough to avoid sky-disk, soft enough for sand sheen at 100–200%.
		float adjustedShininess = lerp(140.0f, 40.0f, roughness);
		float specularComponent = pow(max(NdotH, 1e-5f), adjustedShininess);
		specularComponent *= (1.0f - roughness) * 7.5f;
		specularComponent *= clamp(lightMultiply, 0.25f, 1.5f) * specCtrl;
		specMapR *= SfTuneK(sfTerrainB.y); // v130: GM Specular
		float specularLight = specularComponent * specMapR * sunVis;
		float dx9SpecTerm = 0.01f * specularLight;

		// Hot glint (view-dependent) — keep lobe tight so it does not wash the whole patch.
		float3 R = reflect(-Lspec, Nspec);
		float RdotV = saturate(dot(R, V));
		float sunReflect = pow(max(RdotV, 1e-5f), lerp(88.0f, 30.0f, roughness));
		sunReflect *= (specCtrl / 3.2f) * sunVis * specMapR * 0.95f;

		// Camera-stable sun sheen on sun-facing ground (scales with Specular Light Intensity).
		float sunUp = saturate(Lspec.z);
		float NdotLspec = saturate(dot(geoN, Lspec));
		float raza = (0.40f + 0.60f * sunUp) * NdotLspec;
		raza *= (specCtrl / 3.2f) * sunVis * specMapR * (0.25f * (1.0f - roughness));

		// Soft peak clamp: keep sun sheen visible, kill 1-pixel fireflies that DLSS turns cyan.
		float amt = saturate(dx9SpecTerm + sunReflect * 0.90f + raza);
		amt = min(amt, 0.55f);
		float3 specBase = colorTex.rgb * LightIntensitySpec;
		lit = baseLit + sunSpecCol * (specBase * amt * 1.05f + amt * 0.10f);
		float luma = dot(lit, float3(0.30f, 0.50f, 0.20f));
		if (luma > 1.05f)
			lit *= (1.05f + (luma - 1.05f) * 0.22f) / luma;
		lit = saturate(lit);
	}

	if (pbrWeight > 0.0f)
	{
		float metal = saturate(material.w);
		float rough = clamp(material.x, 0.15f, 1.0f);
		float3 color = saturate(linearAlbedo);
		float3 direct = TerrainPbrSun(N, Lspec, V, color, rough, metal,
			specCtrl * 0.625f * SfTuneK(sfTerrainB.y));
		direct *= TerrainToLinear(sunColor) * (3.141593f * sunISafe * sunLumSafe * sunVis)
			* clamp(lightMultiply, 0.35f, 1.35f);

		// Approximate the environment with the existing ambient and sky colors.
		float3 env = TerrainToLinear(amb);
		float3 f0 = lerp(0.04f.xxx, color, metal);
		float NoV = saturate(dot(N, V));
		float3 fresnel = f0 + (max(1.0f - rough, f0) - f0) * pow(1.0f - NoV, 5.0f);
		float sky = saturate(reflect(-V, N).z * 0.5f + 0.5f);
		float3 indirect = env * (color * (1.0f - metal) * (1.0f - fresnel)
			+ fresnel * lerp(0.35f, 1.0f, sky)) * material.y;
		lit = lerp(lit, TerrainToSRGB(direct + indirect), pbrWeight);
	}

	// --- Glow Lighting Reflection (skill-colored particles on terrain) ---
	// Like specular: modulate by surface normal + sun, keep terrain readable
	{
		float glowOn = vSkyTint.w;
		float waterSurfZ = (vShadowParams.y < -1.0f) ? -vShadowParams.y : 0.0f;
		// Skill glow on seabed under transparent water looks wrong — water_ps receives it.
		if (waterSurfZ > 1.0f && input.WorldPos.z < (waterSurfZ - 0.35f))
			glowOn = 0.0f;
		if (glowOn > 0.5f)
		{
			float2 glowCenter = vSkyTint.xy;
			float glowHalf = max(vSkyTint.z, 1.0f);
			float2 glowUV = (input.WorldPos.xy - glowCenter) / (glowHalf * 2.0f) + 0.5f;
			if (glowUV.x > 0.0f && glowUV.x < 1.0f && glowUV.y > 0.0f && glowUV.y < 1.0f)
			{
				float4 glow4 = texGlowBlob.Sample(samLinear, glowUV);
				float3 glow = saturate(glow4.rgb);
				float glowMask = saturate(glow4.a);
				float glowStr = max(glow.r, max(glow.g, glow.b));
				float glowLum = dot(glow, float3(0.30f, 0.50f, 0.20f));
				if (glowStr < 0.04f) glowStr = 0.0f;

				float3 Lglow = normalize(-vSunDirection.xyz + float3(0, 0, 0.35f));
				float ndl = saturate(dot(geoN, Lglow) * 0.55f + 0.45f);
				float nUp = saturate(geoN.z * 0.65f + 0.35f);
				float lambert = ndl * nUp;

				// Custom black skill: RGB≈0 but alpha mask set — darken ground (additive can't show black)
				if (glowLum < 0.04f && glowMask > 0.04f)
				{
					float k = saturate(glowMask * lambert);
					lit *= lerp(1.0f, 0.38f, k);
				}
				else if (glowStr > 0.01f)
				{
					// Diffuse bounce from skill light (same spirit as terrain specular gating)
					float3 glowDiff = colorTex.rgb * glow * lambert * 1.35f;

					// Tiny specular kiss in skill color (not a white flood)
					float3 V = normalize(vCameraPos.xyz - input.WorldPos);
					float3 H = normalize(Lglow + V);
					float spec = pow(saturate(dot(geoN, H)), 48.0f) * glowStr;
					float3 glowSpec = glow * spec * 0.60f;

					float3 add = glowDiff + glowSpec;
					float aMax = max(add.r, max(add.g, add.b));
					if (aMax > 0.72f)
						add *= 0.72f / aMax;
					lit += add;
					float gLuma = dot(lit, float3(0.30f, 0.50f, 0.20f));
					if (gLuma > 1.25f)
						lit *= 1.25f / gLuma;
				}
			}
		}
	}

	// Balti in terrain bowls (laplacian of height) + planar mirror RT + water tint.
	float puddleEnable = vParticleParams.y;
	float puddleThresh = vParticleParams.z;
	float puddleOpacity = saturate(vParticleParams.w);
	if (puddleEnable > 0.5f && puddleThresh < 1.15f && puddleOpacity > 0.02f)
	{
		float2 wp = input.WorldPos.xy * 0.00032f;

		// Bowls: Laplacian of height (when triangles bend) + large-scale basin noise
		// (flat patches have ≈0 laplacian, so noise marks low drainage pockets).
		float h = input.WorldPos.z;
		float hx = ddx(h);
		float hy = ddy(h);
		float laplacian = ddx(hx) + ddy(hy);
		float slopeLen = length(float2(hx, hy));
		float wetness = saturate((1.15f - puddleThresh) / 1.15f);
		wetness = sqrt(saturate(wetness));

		float depression = smoothstep(0.03f, 0.40f, saturate(laplacian * 0.14f));
		float basinNoise = 1.0f - PuddleFbm(wp * 0.10f);
		// Wider basins — old 0.50/0.78 cut almost all plaza dirt.
		float basin = smoothstep(0.38f, 0.68f, basinNoise);
		float surround = PuddleFbm(wp * 0.07f) * 220.0f + PuddleFbm(wp * 0.19f) * 70.0f;
		float lowPocket = saturate((surround - h * 0.02f) * 0.025f + basin * 0.65f);
		float sit = saturate(max(depression * 1.45f, max(basin, lowPocket)) + wetness * 0.20f);
		float basinFloor = saturate(1.0f - slopeLen * 0.08f);
		float flatness = saturate((geoN.z - 0.62f) / 0.38f);

		float2 w1 = float2(
			PuddleFbm(wp + float2(1.7f, 3.2f)),
			PuddleFbm(wp + float2(4.1f, 0.9f))) - 0.5f;
		float2 w2 = float2(
			PuddleFbm(wp * 1.65f + w1 * 1.15f + float2(2.4f, 8.1f)),
			PuddleFbm(wp * 1.65f + w1.yx * 1.15f + float2(9.3f, 1.6f))) - 0.5f;
		float n = PuddleFbm(wp + w2 * 0.75f);
		float islands = PuddleValueNoise(wp * 0.42f + float2(2.3f, 7.1f));
		float detail = PuddleFbm(wp * 2.6f + w2 * 0.35f);

		float cut = lerp(0.62f, 0.40f, wetness);
		float core = smoothstep(cut, cut + 0.14f, n);
		float soft = smoothstep(cut - 0.12f, cut + 0.08f, n);
		float shape = core;
		shape *= lerp(0.35f, 1.0f, smoothstep(0.28f, 0.70f, islands));
		shape *= lerp(0.85f, 1.0f, smoothstep(0.20f, 0.70f, detail));

		// Must sit in a basin / depression — no paint on ridges.
		float puddle = shape * sit * basinFloor * flatness;
		puddle *= saturate(puddleEnable) * saturate(0.35f + 0.65f * wetness);
		puddle = saturate(puddle);
		float mudRim = saturate(soft - core * 0.75f) * flatness * basinFloor * wetness * sit;

		if (puddle > 0.03f || mudRim > 0.03f)
		{
			float wetAmt = saturate(puddle * puddleOpacity);
			float waterCore = saturate(puddle * 1.20f * puddleOpacity);
			float fres = pow(1.0f - saturate(dot(geoN, V)), 1.6f);

			// Thin water film — keep terrain readable, avoid flat cartoon paint.
			float3 wetGround = lit * float3(0.62f, 0.68f, 0.72f);
			float3 waterBody = lerp(wetGround, float3(0.12f, 0.22f, 0.28f), 0.35f + 0.40f * waterCore);
			float3 reflectionColor = waterBody;

			float4 reflClip = mul(float4(input.WorldPos.xyz, 1.0f), matPuddleReflect);
			float invRW = 1.0f / max(abs(reflClip.w), 1e-4f);
			float2 reflUV = reflClip.xy * invRW * 0.5f + 0.5f;
			reflUV.y = 1.0f - reflUV.y;
			// Slight ripple so the mirror isn't a frozen stamp.
			float2 ripple = float2(
				sin(input.WorldPos.x * 0.012f + vTime.x * 1.7f),
				cos(input.WorldPos.y * 0.012f + vTime.x * 1.3f)) * (0.0045f * waterCore);
			// Rain drops hitting the puddle: expanding rings bend the mirror.
			float2 rainN = float2(0.0f, 0.0f);
			if (puddleEnable > 1.5f)
				rainN = RainRipples(input.WorldPos.xy, vTime.x) * saturate(waterCore * 1.5f);
			reflUV += ripple + rainN * 0.010f;
			float2 edgeXY = min(reflUV, 1.0f - reflUV);
			float edgeFade = smoothstep(0.0f, 0.06f, min(edgeXY.x, edgeXY.y));
			float reflW = 0.0f;
			if (waterCore > 0.02f && edgeFade > 0.01f
				&& reflUV.x > 0.0f && reflUV.x < 1.0f
				&& reflUV.y > 0.0f && reflUV.y < 1.0f
				&& abs(reflClip.w) > 1e-4f)
			{
				float2 o = float2(1.0f / 1280.0f, 1.0f / 720.0f);
				float3 s0 = texPuddleReflect.Sample(samClamp, saturate(reflUV)).rgb;
				float3 s1 = texPuddleReflect.Sample(samClamp, saturate(reflUV + float2( o.x,  0.0f))).rgb;
				float3 s2 = texPuddleReflect.Sample(samClamp, saturate(reflUV + float2(-o.x,  0.0f))).rgb;
				float3 s3 = texPuddleReflect.Sample(samClamp, saturate(reflUV + float2( 0.0f,  o.y))).rgb;
				float3 s4 = texPuddleReflect.Sample(samClamp, saturate(reflUV + float2( 0.0f, -o.y))).rgb;
				float3 sampled = (s0 * 2.0f + s1 + s2 + s3 + s4) * (1.0f / 6.0f);
				sampled = saturate(sampled);
				// Reject empty/clear-color-only samples (no mirror content).
				float sampLuma = dot(sampled, float3(0.30f, 0.50f, 0.20f));
				float hasDetail = saturate(abs(sampLuma - 0.62f) * 4.0f + length(sampled - s0) * 8.0f);
				// Grey rain sky is real content — old 0.35 floor rejected it (matte puddles).
				reflW = edgeFade * saturate(0.70f + 0.30f * fres) * saturate(wetAmt * 1.40f) * lerp(0.80f, 1.0f, hasDetail);
				reflectionColor = lerp(waterBody, sampled, saturate(0.70f + 0.30f * reflW));
			}

			// Wet darken lightly, then strong fresnel mirror (not solid cartoon fill).
			lit = lerp(lit, wetGround, saturate(wetAmt * 0.45f + mudRim * 0.35f));
			// Standing water is a mirror even looking down (Fresnel only adds on top).
			float glossAmt = saturate(waterCore * (0.62f + 0.38f * fres) * (0.70f + 0.30f * max(reflW, 0.40f)));
			lit = lerp(lit, reflectionColor, glossAmt);
			// Ring crests catch the sky light.
			lit += float3(0.80f, 0.86f, 0.92f) * (saturate(length(rainN) * 0.9f) * 0.22f * waterCore);

			float3 H2 = normalize(Lspec + V);
			float lookDownP = saturate(dot(geoN, V));
			float3 Nw = normalize(geoN + float3(rainN * 0.35f, 0.0f));
			float wetSpec = pow(saturate(dot(Nw, H2)), 120.0f) * waterCore * 0.85f;
			wetSpec *= lerp(1.0f, 0.35f, lookDownP * lookDownP);
			lit += wetSpec * max(sunVis, 0.45f) * sunSpecCol * float3(0.90f, 0.95f, 1.0f);
			lit = saturate(lit);
		}

		// Raining: the whole wet flat ground is a faint, washed-out mirror and
		// every drop leaves an expanding ring (same rings as in the puddles).
		// 1 RT sample + ripple ALU, only while it rains.
		if (puddleEnable > 1.5f && wetness > 0.2f)
		{
			float film = saturate(wetness * flatness) * (1.0f - saturate(puddle * 1.5f));
			if (film > 0.02f)
			{
				float2 rn = RainRipples(input.WorldPos.xy, vTime.x);
				float4 rc = mul(float4(input.WorldPos.xyz, 1.0f), matPuddleReflect);
				float2 ruv = rc.xy / max(abs(rc.w), 1e-4f) * 0.5f + 0.5f;
				ruv.y = 1.0f - ruv.y;
				ruv += rn * 0.006f;
				float3 mir = texPuddleReflect.SampleLevel(samClamp, saturate(ruv), 0).rgb;
				float mirLuma = dot(mir, float3(0.30f, 0.50f, 0.20f));
				float2 re = min(ruv, 1.0f - ruv);
				float fresW = pow(1.0f - saturate(dot(geoN, V)), 2.0f);
				float mirror = film * (0.14f + 0.30f * fresW)
					* saturate(mirLuma * 20.0f)                      // RT unbound/empty → no black film
					* smoothstep(0.0f, 0.05f, min(re.x, re.y));
				lit = lerp(lit, mir * float3(0.92f, 0.96f, 1.0f), mirror);
				lit += float3(0.75f, 0.80f, 0.86f) * (saturate(length(rn) * 0.9f) * 0.16f * film);
				lit = saturate(lit);
			}
		}
	}
	float4 finalColor = float4(saturate(lit), outAlpha);
	finalColor.rgb = ApplyModernFog(finalColor.rgb, vFogParams, vFogColor, length(input.WorldPos.xyz - vCameraPos.xyz), input.WorldPos.z, vCameraPos.z);
	// Dirt/sand: pull extra red toward tan. Grass has G>=R so redExcess stays 0.
	{
		float3 c = saturate(finalColor.rgb);
		float luma = dot(c, float3(0.30f, 0.50f, 0.20f));
		float redExcess = saturate(c.r - max(c.g, c.b) * 1.05f);
		c.r = lerp(c.r, lerp(c.g, luma, 0.28f), redExcess * 0.84f);
		c.b = lerp(c.b, luma, redExcess * 0.22f);
		finalColor.rgb = saturate(c);
	}
	// v130: GM debug view of the surface maps.
	{
		const int dv = SfDebugView();
		if (dv == 1)
			return float4(nmTex.rgb, finalColor.a);
		if (dv == 2)
			return float4(rawMaterial.zzz, finalColor.a);
		if (dv == 3)
			return float4(rawMaterial.xxx, finalColor.a);
		if (dv == 4)
			return float4(rawMaterial.www, finalColor.a);
		if (dv == 5)
			return float4(rawMaterial.yyy, finalColor.a);
		if (dv > 0)
			return float4(0.0f, 0.0f, 0.0f, finalColor.a); // not a terrain map
	}
	return finalColor;
}
