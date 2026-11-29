// Metin / rigid VTF — SM5.0 fast pixel shader (GameShaders source)
// Keeps VS packing InstanceID*4 unchanged. Cheaper lighting, no sphere-map.

#define MAX_LIGHTS 16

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
	// v131 tree extra (F12 Copaci): D = leaf brightness, leaf warmth, translucency, leaf specular
	//                               E = bark brightness, sun, sky light, self-shadow
	//                               F = wind strength, wind direction, wind speed, leaf flutter
	float4 sfTreeD;
	float4 sfTreeE;
	float4 sfTreeF;
	float4 sfControl;
	float4 buildingA;
	float4 buildingB;
	float4 buildingC;
};
float SfTuneK(float v) { return sfControl.x > 0.5f ? v : 1.0f; }
// v132: F12 tree material sliders go 1..99 (1 = as authored); a power curve keeps
// the top of the range strong but usable (99^0.5 ~ 10x, 99^0.7 ~ 25x).
float SfTuneCurve(float v, float e) { return pow(max(SfTuneK(v), 0.0f), e); }
int SfDebugView() { return sfControl.x > 0.5f ? (int)(sfControl.y + 0.5f) : 0; }

struct Light
{
	float4 Position;
	float4 Direction;
	float4 Color;
	float4 Attenuation;
};

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
	float4 vShadowParams;
	float4 vCascadeSplits;
	matrix matShadowBig;
	matrix matShadowLocal;
	matrix matShadowMid;
	matrix matShadowFar;
};

// 1 = sample coarser CSM cascades only where the finer one fades out (ENABLE_CSM_OPTIMIZATION).
// 0 = original receive path (always projects + samples Far, Mid and Local).
#ifndef CSM_LAZY_RECEIVE
#define CSM_LAZY_RECEIVE 0 // original receive (all cascades) while the camera-dependent shadow loss is isolated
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
	float4 vPBRParams;
	float4 vRenderFlags;
	float4 vParticleColor;
	float4 vParticleParams;
};

cbuffer CBLighting : register(b2)
{
	Light lights[MAX_LIGHTS];
	float4 globalAmbient;
	int numActiveLights;
	int3 _padLighting;
};

Texture2D texDiffuse : register(t0);
#ifdef GR2_VEGETATION
Texture2D texTreeNormal : register(t6);
Texture2D treeORM : register(t12);
Texture2D treeHeight : register(t13);
#endif
Texture2D texShadowBig   : register(t2);
Texture2D texShadowLocal : register(t3);
Texture2D texShadowMid   : register(t4);
Texture2D texShadowFar   : register(t5);
SamplerState samLinear : register(s0);
SamplerState samShadow : register(s1);
SamplerComparisonState samShadowCmp : register(s2);

struct PS_INPUT
{
	float4 Position   : SV_POSITION;
	float3 WorldPos   : TEXCOORD0;
	float3 WorldNorm  : TEXCOORD1;
	float2 TexCoord   : TEXCOORD2;
	float  FogFactor  : TEXCOORD3;
	float4 InstColor  : TEXCOORD4;
};

float4 ShadowOffsetPos(float3 worldPos, float3 N, matrix matCascade, float texelScale)
{
	float fScale = length(float3(matCascade._11, matCascade._21, matCascade._31));
	float fWorldTexel = 2.0f * texelScale / max(fScale, 0.000001f);
	float offset = min(fWorldTexel * 1.10f, 1.10f);
	return float4(worldPos + N * offset, 1.0f);
}

float MeshCascadeBorderFade(float4 sp)
{
	float2 uv = sp.xy / max(sp.w, 1e-5f) * 0.5f + 0.5f;
	uv.y = 1.0f - uv.y;
	if (uv.x <= 0.0f || uv.x >= 1.0f || uv.y <= 0.0f || uv.y >= 1.0f)
		return 0.0f;
	float edge = min(min(uv.x, 1.0f - uv.x), min(uv.y, 1.0f - uv.y));
	return smoothstep(0.008f, 0.12f, edge);
}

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

float SampleMeshCascade(Texture2D shadowMap, float4 sp, float texelScale, float bias, float radiusMul = 1.0f)
{
	float2 uv = sp.xy / max(sp.w, 1e-5f) * 0.5f + 0.5f;
	uv.y = 1.0f - uv.y;
	float depth = sp.z / max(sp.w, 1e-5f);
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	if (depth < 0.0f || depth > 1.0f)
		return 0.0f;
	#ifdef GR2_VEGETATION
	const float radius = 1.0f;
#else
	const float radius = 0.5f;
#endif
	return 1.0f - CsmTent4Lit(shadowMap, uv, depth - bias, radius * max(radiusMul, 0.50f));
}

float SampleMeshCascadeHard(Texture2D shadowMap, float4 sp, float bias)
{
	float2 uv = sp.xy / max(sp.w, 1e-5f) * 0.5f + 0.5f;
	uv.y = 1.0f - uv.y;
	float depth = sp.z / max(sp.w, 1e-5f);
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	if (depth < 0.0f || depth > 1.0f)
		return 0.0f;
	return 1.0f - shadowMap.SampleCmpLevelZero(samShadowCmp, uv, depth - bias);
}


// Low (classic cookie, vTime.w > 0.5): character blob onto props/bridges/decks.
// Char cookie only — the prop/tree cookie has no depth and would self-shadow.
float MeshCookieReceive(float3 worldPos)
{
	float4 sp = mul(float4(worldPos, 1.0f), matShadowLocal);
	float2 uv = sp.xy;
	if (uv.x <= 0.0f || uv.x >= 1.0f || uv.y <= 0.0f || uv.y >= 1.0f)
		return 0.0f;
	const float m = 0.10f;
	float fade = saturate(uv.x / m) * saturate((1.0f - uv.x) / m)
	           * saturate(uv.y / m) * saturate((1.0f - uv.y) / m);
	float c = texShadowLocal.SampleLevel(samShadow, uv, 0).r;
	return saturate((1.0f - c) * 1.15f) * fade;
}

float ReceiveBuildingShadow(float3 worldPos, float3 N, float texelScale)
{
	float3 Nn = normalize(N);
	float upW = saturate(Nn.z);
	const bool bFlatDeck = (upW >= 0.55f);
	float4 wp = bFlatDeck
		? float4(worldPos + float3(0.0f, 0.0f, 0.12f), 1.0f)
		: ShadowOffsetPos(worldPos, normalize(lerp(Nn, float3(0,0,1), upW)), matShadowMid, texelScale);

	float4 spL = mul(wp, matShadowLocal);
	float4 spM = mul(wp, matShadowMid);
	float4 spF = mul(wp, matShadowFar);
	float4 spB = mul(wp, matShadowBig);
	float fadeL = MeshCascadeBorderFade(spL);
	float fadeM = MeshCascadeBorderFade(spM);
	float fadeF = MeshCascadeBorderFade(spF);
	float fadeB = MeshCascadeBorderFade(spB);

	float localSh = 0.0f;
	float envSh = 0.0f;
#ifdef GR2_VEGETATION
	const float treeBias = 0.00057f;
#else
	const float treeBias = 0.0f;
#endif
	// vParticleParams.w <= -7 = live actor mesh (set by CPythonCharacterManager::Render).
	// C0 holds the characters themselves: receiving it on actors self/crowd-shadowed
	// every near PC/horse/pet to charcoal and killed the specular. Props keep it.
	if (fadeL > 0.0f && vParticleParams.w > -6.5f)
		#ifdef GR2_VEGETATION
		localSh = SampleMeshCascade(texShadowLocal, spL, texelScale, 0.00070f + treeBias, 1.5f) * fadeL;
#else
		localSh = SampleMeshCascadeHard(texShadowLocal, spL, 0.00070f) * fadeL;
#endif
	if (fadeM > 0.0f)
		envSh = max(envSh, SampleMeshCascade(texShadowMid, spM, texelScale, 0.00048f + treeBias, 1.25f) * fadeM);
#if CSM_LAZY_RECEIVE
	// Mid + Far always (Mid is NOT a full caster superset: props that only cast
	// in Far vanished up close). Big only where Far does not fully cover.
	{
		if (!CsmFarIsMid() && fadeF > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowFar, spF, texelScale, 0.00052f + treeBias, 1.15f) * fadeF);
		const float depthF = spF.z / max(spF.w, 1e-5f);
		if (!(fadeF >= 0.999f && depthF > 0.0f && depthF < 1.0f) && fadeB > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowBig, spB, texelScale, 0.00058f + treeBias, 1.05f) * fadeB);
	}
#else
	// Lazy select: C1 ⊇ C2 ⊇ C3 casters (stones/props/trees in all three), so
	// read Far only where Mid does not fully cover, Big only beyond Far.
	{
		const float depthM = spM.z / max(spM.w, 1e-5f);
		const bool bMidCovers = (fadeM >= 0.999f) && depthM > 0.0f && depthM < 1.0f;
		const float depthF = spF.z / max(spF.w, 1e-5f);
		const bool bFarCovers = (fadeF >= 0.999f) && depthF > 0.0f && depthF < 1.0f;
		if (!bMidCovers && !CsmFarIsMid() && fadeF > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowFar, spF, texelScale, 0.00052f + treeBias, 1.15f) * fadeF);
		if (!bMidCovers && !bFarCovers && fadeB > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowBig, spB, texelScale, 0.00058f + treeBias, 1.05f) * fadeB);
	}
#endif
	if (bFlatDeck)
		envSh *= 0.88f;
	return max(envSh, localSh);
}


float SampleShadowPCF(Texture2D shadowMap, float2 uv, float depth, float texelScale, float bias, float radiusMul)
{
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	depth = saturate(depth);
	const float d = depth - bias;
	float ts = max(texelScale, 1e-7f) * 0.75f * max(radiusMul, 0.50f);
	float lit = 0.0f;
	[unroll] for (int oy = -1; oy <= 1; ++oy)
		[unroll] for (int ox = -1; ox <= 1; ++ox)
			lit += shadowMap.SampleCmpLevelZero(samShadowCmp, uv + float2((float)ox, (float)oy) * ts, d);
	return 1.0f - (lit / 9.0f);
}

float3 ApplySunSpecular(float3 N, float3 worldPos, float3 albedo)
{
	float3 fromSun = vSunDirection.xyz;
	if (dot(fromSun, fromSun) < 1e-4f)
		fromSun = lights[0].Direction.xyz;
	if (dot(fromSun, fromSun) < 1e-4f)
		fromSun = float3(0.48f, 0.30f, -0.82f);
	if (fromSun.z > 0.0f)
		fromSun = -fromSun;
	float3 L = normalize(-fromSun);
	float3 toCamera = vCameraPos.xyz - worldPos;
	float3 V = toCamera * rsqrt(max(dot(toCamera, toCamera), 1e-5f));
	float NoL = saturate(dot(N, L));
	float reflection = saturate(dot(reflect(-L, N), V));
	float3 halfVector = L + V;
	float NoH = saturate(dot(N, halfVector * rsqrt(max(dot(halfVector, halfVector), 1e-5f))));
	float sheen = smoothstep(0.0f, 0.15f, NoL)
		* (0.76f * pow(reflection, 72.0f) + 0.28f * pow(NoH, 22.0f));
	float3 sunColor = lerp(float3(1.0f, 0.94f, 0.80f), saturate(lights[0].Color.rgb), 0.35f);
	return sunColor * sheen * (0.60f + 0.40f * albedo)
		* saturate(vSunDirection.w) * lerp(0.6f, 1.0f, saturate(vShadowParams.w));
}

#ifdef GR2_VEGETATION
float ReadTreeMask(Texture2D map, float2 uv, float2 dx, float2 dy, float fallback)
{
	uint width, height;
	map.GetDimensions(width, height);
	return width > 0 ? map.SampleGrad(samLinear, uv, dx, dy).r : fallback;
}

float3 TreeSunReflection(float3 N, float3 L, float3 V, float roughness, float3 f0)
{
	float3 halfVector = L + V;
	float3 H = halfVector * rsqrt(max(dot(halfVector, halfVector), 1e-5f));
	float NoL = saturate(dot(N, L));
	float NoV = saturate(dot(N, V));
	float NoH = saturate(dot(N, H));
	float VoH = saturate(dot(V, H));
	float alpha = roughness * roughness;
	float a2 = alpha * alpha;
	float d = NoH * NoH * (a2 - 1.0f) + 1.0f;
	float distribution = a2 / max(3.141593f * d * d, 1e-5f);
	float visibility = 0.5f / max(
		NoL * sqrt(NoV * NoV * (1.0f - a2) + a2)
		+ NoV * sqrt(NoL * NoL * (1.0f - a2) + a2), 0.08f);
	float3 fresnel = f0 + (1.0f - f0) * pow(1.0f - VoH, 5.0f);
	return distribution * visibility * fresnel * NoL * smoothstep(0.0f, 0.20f, NoV);
}
#endif

#ifndef GR2_VEGETATION
#define BUILDING_TUNE_IN_SURFACE_CB
#include "building_surface.hlsli"
#endif

float4 main(PS_INPUT input
#ifdef GR2_VEGETATION
	, bool isFrontFace : SV_IsFrontFace
#endif
) : SV_TARGET
{
	// Clip pier undersides into mirror RT (VTF bridges/buildings)
	if (vShadowParams.y > 1.0f)
		clip(input.WorldPos.z - (vShadowParams.y + 6.0f));
	float4 texColor = texDiffuse.Sample(samLinear, input.TexCoord);

#ifdef GR2_VEGETATION
	const uint treeFormat = (uint)vPBRParams.x;
	if ((treeFormat & 2u) != 0)
	{
		float3 color = max(texColor.rgb, 0.0f);
		texColor.rgb = lerp(color * 12.92f, 1.055f * pow(color, 1.0f / 2.4f) - 0.055f,
			step(0.0031308f, color));
	}
	const float rawOpacity = vMaterialParams.y > 0.5f
		? texColor.a : 1.0f;
	if (vMaterialParams.y > 0.5f)
		texColor.a = saturate(rawOpacity * SfTuneK(sfTreeC.x));
	float alphaWidth = max(fwidth(texColor.a), 0.06f);
#endif

	if (vMaterialParams.y > 0.5f && texColor.a < vMaterialParams.x)
		discard;

	// Vegetation / mesh cast into CSM — depth (or Low cookie gray), no lit color into SM.
	if (vRenderFlags.x > 0.5f)
	{
		if (vTime.w > 0.5f)
			return float4(vParticleColor.rgb, 1.0f);
		return float4(input.Position.z, 0, 0, 1);
	}

	float3 N = normalize(input.WorldNorm);
#ifndef GR2_VEGETATION
	BuildingSurface building = ReadBuilding(input.TexCoord, input.WorldPos, N);
#endif
#ifdef GR2_VEGETATION
	const bool foliage = vMaterialParams.y > 0.5f;
	const bool exportedFoliage = foliage && (treeFormat & 8u) != 0u;
	float3 shadowNormal = N;
	if (foliage && !isFrontFace)
		N = -N;
	float3 dpdx = ddx(input.WorldPos), dpdy = ddy(input.WorldPos);
	float2 uvDx = ddx(input.TexCoord), uvDy = ddy(input.TexCoord);
	float3 px = cross(N, dpdx), py = cross(dpdy, N);
	float3 tangent = py * uvDx.x + px * uvDy.x;
	float3 bitangent = py * uvDx.y + px * uvDy.y;
	float len2 = max(dot(tangent, tangent), dot(bitangent, bitangent));
	float2 slope = 0.0f;
	float normalVariance = 0.0f;
	float height = ReadTreeMask(treeHeight, input.TexCoord, uvDx, uvDy, 0.5f);
	uint ormWidth, ormHeight;
	treeORM.GetDimensions(ormWidth, ormHeight);
	float3 orm = ormWidth > 0 ? treeORM.SampleGrad(samLinear, input.TexCoord, uvDx, uvDy).rgb
		: float3(1.0f, foliage ? 0.45f : 0.72f, 0.0f);
	float roughness = clamp(orm.g, 0.28f, 0.98f);
	float metallic = orm.b;
	// InstColor.a = baked AO of SpeedTree wind trees (vegetation_wind_vs); 1 elsewhere.
	float ao = orm.r * saturate(input.InstColor.a);
	float emissive = 0.0f;
	float specMask = foliage ? 0.55f : 0.33f;
	float transmission = foliage ? 0.35f : 0.0f;
	uint normalWidth, normalHeight;
	texTreeNormal.GetDimensions(normalWidth, normalHeight);
	float normalStrength = vPBRParams.y * SfTuneCurve(sfTreeA.x, 0.6f); // GM Normal
	const float4 rawSurface = float4(roughness, metallic, ao, specMask);
	const float2 rawLight = float2(emissive, transmission);
	// GM tuning affects shading only.
	// Roughness: contrast of the roughness map around its mid value, so the
	// shiny parts get shinier and the rough parts rougher (was a plain multiply
	// that only made everything matte).
	roughness = saturate(0.55f + (roughness - 0.55f) * SfTuneCurve(sfTreeA.z, 0.5f));
	metallic = saturate(metallic * SfTuneCurve(sfTreeA.w, 0.5f));
	ao = pow(saturate(ao), SfTuneCurve(sfTreeB.x, 0.5f));
	specMask *= SfTuneCurve(sfTreeB.y, 0.6f);
	emissive *= SfTuneK(sfTreeB.z);
	transmission *= SfTuneK(sfTreeB.w);
	// v131: F12 Copaci - leaf / bark color.
	if (foliage)
	{
		texColor.rgb *= SfTuneK(sfTreeD.x);                 // leaf brightness
		float warm = SfTuneK(sfTreeD.y) - 1.0f;             // leaf warmth (1 = as painted)
		texColor.rgb *= saturate(float3(1.0f + 0.30f * warm, 1.0f + 0.06f * warm, 1.0f - 0.30f * warm));
		transmission *= SfTuneK(sfTreeD.z);                 // light through the leaves
		specMask *= SfTuneK(sfTreeD.w);                     // leaf sheen
	}
	else
		texColor.rgb *= SfTuneK(sfTreeE.x);                 // bark brightness
	if (normalWidth > 0 && normalStrength > 0.0f)
	{
		float filterScale = 1.5f + 0.12f * normalStrength;
		float3 detail = texTreeNormal.SampleGrad(samLinear, input.TexCoord, uvDx * filterScale, uvDy * filterScale).xyz * 2.0f - 1.0f;
		if ((treeFormat & 5u) != 0)
		{
			if ((treeFormat & 4u) != 0)
				detail.xy = (detail.xy + 1.0f) * 0.5f;
			detail.z = sqrt(saturate(1.0f - dot(detail.xy, detail.xy)));
		}
		normalVariance = saturate(1.0f - dot(detail, detail));
		slope = detail.xy * (normalStrength / max(detail.z, 0.4f));
		slope *= rsqrt(max(1.0f, dot(slope, slope) * 0.36f));
	}
	uint heightWidth, heightRows;
	treeHeight.GetDimensions(heightWidth, heightRows);
	// v133: relief is only visible while a texel covers less than ~3 pixels'
	// worth of footprint; farther away it averages out, so skip the extra taps.
	const float2 uvFoot = max(abs(uvDx), abs(uvDy));
	if (heightWidth > 0 && max(uvFoot.x * heightWidth, uvFoot.y * heightRows) < 3.0f)
	{
		float2 stepUV = rcp(float2(heightWidth, heightRows));
		float2 heightSlope = height - float2(
			treeHeight.SampleGrad(samLinear, input.TexCoord + float2(stepUV.x, 0), uvDx, uvDy).r,
			treeHeight.SampleGrad(samLinear, input.TexCoord + float2(0, stepUV.y), uvDx, uvDy).r);
		const float heightGain = SfTuneCurve(sfTreeA.y, 0.7f);
		slope += clamp(heightSlope * (foliage ? 4.0f : 8.0f) * heightGain, -1.50f, 1.50f);
	}
	else if (heightWidth == 0)
	{
		// v131: no _h map (SpeedTree exports, most trees): relief from the color
		// luminance, so the GM Height slider works on every tree (0 = flat).
		uint colorWidth, colorHeight;
		texDiffuse.GetDimensions(colorWidth, colorHeight);
		float2 stepUV = rcp(float2(max(colorWidth, 1u), max(colorHeight, 1u)));
		const float3 lumW = float3(0.299f, 0.587f, 0.114f);
		float l0 = dot(texDiffuse.SampleGrad(samLinear, input.TexCoord, uvDx, uvDy).rgb, lumW);
		if (max(uvFoot.x * colorWidth, uvFoot.y * colorHeight) < 3.0f)
		{
			float lu = dot(texDiffuse.SampleGrad(samLinear, input.TexCoord + float2(stepUV.x, 0), uvDx, uvDy).rgb, lumW);
			float lv = dot(texDiffuse.SampleGrad(samLinear, input.TexCoord + float2(0, stepUV.y), uvDx, uvDy).rgb, lumW);
			const float heightGain = SfTuneCurve(sfTreeA.y, 0.7f) * 0.5f;
			slope += clamp(float2(l0 - lu, l0 - lv) * (foliage ? 3.0f : 6.0f) * heightGain, -1.50f, 1.50f);
		}
		height = l0;
	}
	if (len2 > 1e-14f)
		N = normalize(N + (tangent * slope.x + bitangent * slope.y) * rsqrt(len2));
#endif

	float3 lightDir = lights[0].Direction.xyz;
#ifdef GR2_VEGETATION
	if (dot(vSunDirection.xyz, vSunDirection.xyz) > 1e-4f)
		lightDir = vSunDirection.xyz;
#endif
	if (dot(lightDir, lightDir) < 1e-4f)
		lightDir = vSunDirection.xyz;
	if (dot(lightDir, lightDir) < 1e-4f)
		lightDir = float3(0.35f, 0.25f, -0.90f);
	if (lightDir.z > 0.0f)
		lightDir = -lightDir;
	lightDir = normalize(lightDir);

#ifdef GR2_VEGETATION
	float sunIntensity = saturate(vSunDirection.w);
	float3 L = -lightDir;
	float3 V = normalize(vCameraPos.xyz - input.WorldPos + float3(0, 0, 1e-4f));
	if (foliage && dot(N, V) < 0.0f)
		N = -N;
#endif
	float NdotL = saturate(dot(N, -lightDir) * 0.85f + 0.18f);
#ifdef GR2_VEGETATION
	if (foliage)
	{
		// v131: wrapped and one-sided. |N.L| lit both sides of every leaf the
		// same -> the canopy was one flat dark mass. Now the side facing the sun
		// is bright, the far side darker (transmission below adds the backlight).
		float wrap = saturate(dot(N, L) * 0.6f + 0.4f);
		NdotL = 0.10f + 0.85f * wrap * wrap;
	}
#endif
	float3 lightCol = lights[0].Color.rgb;
	if (dot(lightCol, lightCol) < 0.01f)
		lightCol = float3(1.0f, 0.95f, 0.85f);
	lightCol *= max(lights[0].Color.a, 1.0f);

	float3 ambient = saturate(globalAmbient.rgb);
	ambient = max(ambient, float3(0.16f, 0.17f, 0.18f));
	ambient = min(ambient, float3(0.38f, 0.39f, 0.40f));
#ifdef GR2_VEGETATION
	if (foliage)
	{
		// v131: leaves get sky light from above and less from below (hemisphere),
		// stronger than the generic band: in shadow they stay green, not charcoal.
		float up = saturate(N.z * 0.5f + 0.5f);
		ambient = max(ambient, float3(0.30f, 0.33f, 0.30f)) * lerp(0.80f, 1.30f, up);
	}
#endif
	// Live actors: same ambient band as mesh_skinned_ps (VS_INST packs).
	if (vParticleParams.w <= -6.5f)
		ambient = clamp(max(globalAmbient.rgb, float3(0.40f, 0.38f, 0.36f)), float3(0.0f, 0.0f, 0.0f), float3(0.55f, 0.53f, 0.51f));
	#ifdef GR2_VEGETATION
	// v129: AO darkens cavities in sun too (was ambient only, and the ambient
	// is a small part of the tree light -> AO map had no visible effect).
	float3 directLight = lightCol * NdotL * sunIntensity * (1.0f - metallic) * lerp(1.0f, ao, 0.65f)
		* (foliage ? 1.15f : 1.0f) * SfTuneK(sfTreeE.y);   // v131: F12 sun on trees
	float3 lighting = ambient * ao * SfTuneK(sfTreeE.z);   // v131: F12 sky light on trees
	if (exportedFoliage)
		lighting += 0.18f * lerp(1.0f, ao, 0.5f);
#else
	float3 irradiance = BuildingBaseFill(building) + ambient * building.ao * (building.active ? buildingB.w : 1.0f) + lightCol * NdotL * 1.12f * (building.active ? buildingB.z : 1.0f);
	float3 lighting = building.classicLighting ? saturate(globalAmbient.rgb + BuildingBaseFill(building))
		: (building.active ? irradiance : saturate(irradiance));
#endif
	float3 rgb = texColor.rgb * vDiffuseColor.rgb * lighting;

	// Point-light glow spill (skill / FX fill)
	float3 glowSpill = float3(0, 0, 0);
	const int lightEndPS = min(_padLighting.x, MAX_LIGHTS); // CPU: last enabled + 1
	[loop] for (int li = 1; li < lightEndPS; ++li)
	{
		if (lights[li].Direction.w < 0.5f)
			continue;
		if (abs(lights[li].Position.w - 1.0f) > 0.1f) // LIGHT_POINT
			continue;
		float3 toL = lights[li].Position.xyz - input.WorldPos;
		float distL = length(toL);
		float range = max(lights[li].Attenuation.w, 1.0f);
		float t = 1.0f - saturate(distL / range);
		float fade = t * t * (3.0f - 2.0f * t);
		fade *= fade;
		if (fade <= 0.001f)
			continue;
		float3 Ld = toL / max(distL, 1e-3f);
		float nd = saturate(dot(N, Ld) * 0.70f + 0.30f);
		float3 col = lights[li].Color.rgb;
		rgb += col * fade * nd * 0.45f;
		glowSpill += col * fade * nd * 0.32f;
	}
	float buildingShadow = 0.0f;
	if (vShadowParams.x > 0.0f && vTime.w < 0.5f)
	{
		float texelScale = (vShadowParams.z > 0.0f) ? vShadowParams.z : (1.0f / 2048.0f);
		#ifdef GR2_VEGETATION
		float3 receiverNormal = foliage && dot(shadowNormal, L) < 0.0f ? -shadowNormal : shadowNormal;
		buildingShadow = ReceiveBuildingShadow(input.WorldPos, receiverNormal, texelScale);
#else
		buildingShadow = ReceiveBuildingShadow(input.WorldPos, N, texelScale);
#endif
	}
	else if (vShadowParams.x > 0.0f && vTime.w > 0.5f)
		buildingShadow = (vParticleParams.w > -6.5f) ? MeshCookieReceive(input.WorldPos) : 0.0f;
#ifdef GR2_VEGETATION
	float sunVisibility = 1.0f - saturate(buildingShadow);
	float shadowOpacity = saturate(vShadowParams.x / 120.0f);
	// v131: sun still reaches leaves through the gaps of the canopy: a leaf in the
	// tree's own shadow keeps part of the direct light (was fully cut -> dark).
	float directVisibility = lerp(1.0f, sunVisibility, saturate(shadowOpacity * (foliage ? 0.70f : 1.0f) * SfTuneK(sfTreeE.w)));
	rgb += texColor.rgb * vDiffuseColor.rgb * directLight * directVisibility;
#else
	float shadowGain = building.active ? buildingC.x : 1.0f;
	float specGate = 1.0f - saturate(buildingShadow * shadowGain * 0.92f);
	if (vParticleParams.w > -6.5f)
		rgb += (building.active ? BuildingHighlight(building, N, input.WorldPos, texColor.rgb) : ApplySunSpecular(N, input.WorldPos, texColor.rgb)) * specGate;
	rgb += glowSpill;

	if (buildingShadow > 0.0f)
	{
		float opacity = clamp(saturate(vShadowParams.x / 120.0f), 0.55f, 0.78f);
		rgb *= (1.0f - saturate(buildingShadow * opacity * shadowGain) * 0.82f);
	}

#endif

#ifdef GR2_VEGETATION
	rgb += glowSpill;
	float3 sunColor = lerp(float3(1.0f, 0.90f, 0.70f), saturate(lightCol), 0.5f);
	float specPower = lerp(0.6f, 1.0f, saturate(vShadowParams.w));
	float3 surfaceNormal = dot(shadowNormal, V) < 0.0f && foliage ? -shadowNormal : shadowNormal;
	float interior = foliage ? smoothstep(0.0f, min(alphaWidth, 0.24f), texColor.a - vMaterialParams.x) : 1.0f;
	// Evaluate the highlight with the mapped normal. The base normal only
	// suppresses light leaking through the far side of the leaf card or trunk.
	// v130: leaves take the glint from their own mapped normal (veins / leaf
	// shape). With the flat card normal the whole card lit up as one grey film.
	float3 glossNormal = normalize(lerp(surfaceNormal, N, foliage ? 0.90f : 0.24f));
	float3 glossDx = ddx(glossNormal);
	float3 glossDy = ddy(glossNormal);
	float variance = max(normalVariance, saturate(2.0f * (dot(glossDx, glossDx) + dot(glossDy, glossDy))));
	float filteredRoughness = clamp(sqrt(roughness * roughness + variance * 0.28f), 0.32f, 0.98f);
	// Leaf atlases can contain stems and twigs. Limit leaf sheen on pixels
	// without green chroma; opaque wood gets its own, weaker dielectric lobe.
	float green = texColor.g - max(texColor.r, texColor.b);
	float leafMask = foliage ? smoothstep(0.015f, 0.12f, green) : 0.0f;
	// v129: specular map = reflectance (0.5 -> standard 4% dielectric, 1 -> 8%,
	// leaves up to 10%), roughness map used as authored (was forced >= 0.65 on
	// bark / 0.36 on leaves, so any roughness map below that did nothing).
	float dielectric = lerp(0.12f, 0.16f, leafMask) * specMask; // v131: visible sheen (Roughness / Specular sliders)
	float3 f0 = lerp(dielectric.xxx, saturate(texColor.rgb), metallic);
	filteredRoughness = clamp(filteredRoughness, 0.18f, 0.98f);
	float3 reflected = TreeSunReflection(glossNormal, L, V, filteredRoughness, f0);
	float baseFacing = smoothstep(-0.02f, 0.17f, dot(surfaceNormal, L));
	float3 peak = reflected * (lerp(1.0f, 2.2f, leafMask) * baseFacing * interior * specPower * sunIntensity * directVisibility * ao);
	// v130: only sharp glints on leaves - a broad (rough) lobe is not a
	// highlight, it is the grey haze over the whole card: fade it out.
	if (foliage)
		peak *= lerp(0.20f, 1.0f, saturate((0.85f - filteredRoughness) * 2.5f)) * max(leafMask, 0.30f); // v131: Roughness / Specular sliders visible on leaves
	rgb += sunColor * (peak / (1.0f + peak)) * lerp(0.30f.xxx, 1.0f.xxx, saturate(1.0f - rgb));
	// v129: emissive mask lights the surface colour (a dark texel still glows).
	rgb += max(texColor.rgb, 0.18f.xxx) * emissive * 1.5f;
	if (foliage)
	{
		// v129: SSS map = how much sun passes through the leaf. Visible whenever
		// the leaf is lit from behind (stronger when looking towards the sun).
		float transmitted = saturate(-dot(surfaceNormal, L)) * lerp(0.35f, 1.0f, saturate(-dot(V, L))) * interior;
		rgb += texColor.rgb * sunColor * transmitted * (1.10f * max(leafMask, 0.35f) * transmission * sunIntensity) * directVisibility;
	}
#endif


#ifdef GR2_VEGETATION
	// v130: GM debug view of the surface maps.
	{
		const int dv = SfDebugView();
		if (dv == 1) return float4(normalWidth > 0 ? texTreeNormal.SampleGrad(samLinear, input.TexCoord, uvDx, uvDy).rgb : float3(0.5f, 0.5f, 1.0f), 1.0f);
		if (dv == 2) return float4(height.xxx, 1.0f);
		if (dv == 3) return float4(rawSurface.xxx, 1.0f);
		if (dv == 4) return float4(rawSurface.yyy, 1.0f);
		if (dv == 5) return float4(rawSurface.zzz, 1.0f);
		if (dv == 6) return float4(rawSurface.www, 1.0f);
		if (dv == 7) return float4(rawLight.xxx, 1.0f);
		if (dv == 8) return float4(rawLight.yyy, 1.0f);
		if (dv == 9) return float4(rawOpacity.xxx, 1.0f);
		if (dv == 10)
		{
			float d = height;
			return float4(d.xxx, 1.0f);
		}
	}
#endif
	float dist = input.FogFactor;
	if (vFogParams.w >= 0.5f)
	{
		float start = vFogParams.x;
		float endDist = vFogParams.y;
		if (endDist < start)
		{
			float tmp = start;
			start = endDist;
			endDist = tmp;
		}
		if (endDist > start + 1.0f && dist > start)
		{
			float tFog = saturate((dist - start) / (endDist - start));
			rgb = lerp(rgb, vFogColor.rgb, tFog);
		}
	}

	float alpha = 1.0f;
	if (dot(vSpecularColor.rgb, vSpecularColor.rgb) <= 0.0001f && vRenderFlags.y > 0.5f)
		alpha = texColor.a;

	return float4(saturate(rgb), alpha * max(vDiffuseColor.a, 0.99f) * max(vParticleColor.a, 0.99f));
}
