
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
	float4 vShadowParams; // x = opacity (0-120), y = reflection clip Z, w = Specular Light Intensity 0..2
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

Texture2D    texDiffuse0 : register(t0);
Texture2D    texDiffuse1 : register(t1);
Texture2D    texShadowBig   : register(t2);
Texture2D    texShadowLocal : register(t3);
Texture2D    texShadowMid   : register(t4);
Texture2D    texShadowFar   : register(t5);
SamplerState samLinear   : register(s0);
SamplerState samShadow   : register(s1);
SamplerComparisonState samShadowCmp : register(s2);

struct PS_INPUT
{
	float4 Position   : SV_POSITION;
	float3 WorldPos   : TEXCOORD0;
	float3 WorldNorm  : TEXCOORD1;
	float2 TexCoord0  : TEXCOORD2;
	float2 TexCoord1  : TEXCOORD3;
	float  FogFactor  : TEXCOORD4;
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
	return 1.0f - CsmTent4Lit(shadowMap, uv, depth - bias, 0.5f * max(radiusMul, 0.50f));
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
	// vParticleParams.w <= -7 = live actor mesh (set by CPythonCharacterManager::Render).
	// C0 holds the characters themselves: receiving it on actors self/crowd-shadowed
	// every near PC/horse/pet to charcoal and killed the specular. Props keep it.
	if (fadeL > 0.0f && vParticleParams.w > -6.5f)
		localSh = SampleMeshCascadeHard(texShadowLocal, spL, 0.00070f) * fadeL;
	if (fadeM > 0.0f)
		envSh = max(envSh, SampleMeshCascade(texShadowMid, spM, texelScale, 0.00048f, 1.25f) * fadeM);
#if CSM_LAZY_RECEIVE
	// Mid + Far always (Mid is NOT a full caster superset: props that only cast
	// in Far vanished up close). Big only where Far does not fully cover.
	{
		if (!CsmFarIsMid() && fadeF > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowFar, spF, texelScale, 0.00052f, 1.15f) * fadeF);
		const float depthF = spF.z / max(spF.w, 1e-5f);
		if (!(fadeF >= 0.999f && depthF > 0.0f && depthF < 1.0f) && fadeB > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowBig, spB, texelScale, 0.00058f, 1.05f) * fadeB);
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
			envSh = max(envSh, SampleMeshCascade(texShadowFar, spF, texelScale, 0.00052f, 1.15f) * fadeF);
		if (!bMidCovers && !bFarCovers && fadeB > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowBig, spB, texelScale, 0.00058f, 1.05f) * fadeB);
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
	// Linear DX9 range, ease-in so near field stays clear longer (fog stays in larg).
	float tFog = saturate((dist - start) / (endDist - start));
	return lerp(color, fogColor.rgb, tFog);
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

float3 ApplyModernFog(float3 color, float4 fogParams, float4 fogColor, float dist)
{
	return ApplyModernFog(color, fogParams, fogColor, dist, 0.0f, 0.0f);
}

#include "building_surface.hlsli"

float4 main(PS_INPUT input) : SV_TARGET
{
	// Clip pier undersides into mirror RT (mesh2tex buildings/piers)
	if (vShadowParams.y > 1.0f)
		clip(input.WorldPos.z - (vShadowParams.y + 6.0f));
	float4 texColor0 = texDiffuse0.Sample(samLinear, input.TexCoord0);
	float4 texColor1 = texDiffuse1.Sample(samLinear, input.TexCoord1);

	// Edge fade for second texture (shadow map boundary)
	float2 tex1UV = input.TexCoord1;
	float edgeFade = 1.0f;
	float fadeStart = 0.02f;

	float distFromLeft = tex1UV.x;
	float distFromRight = 1.0f - tex1UV.x;
	float distFromBottom = tex1UV.y;
	float distFromTop = 1.0f - tex1UV.y;
	float minDistFromEdge = min(min(distFromLeft, distFromRight), min(distFromBottom, distFromTop));

	if (tex1UV.x < 0.0f || tex1UV.x > 1.0f || tex1UV.y < 0.0f || tex1UV.y > 1.0f)
		edgeFade = 0.0f;
	else if (minDistFromEdge < fadeStart)
		edgeFade = minDistFromEdge / fadeStart;

	// Dungeon blocks (w == 2): pure DX9 modulate, same as mesh2tex_ps.
	// The lightmap already contains the shading. Do not relight it.
	bool bLightmapModulate = (vMaterialParams.w > 1.5f);

	float4 blendedTex;
	if (bLightmapModulate)
	{
		blendedTex = texColor0 * texColor1;
	}
	else
	{
		float tex1Lum = max(texColor1.r, max(texColor1.g, texColor1.b));
		// Legacy projected character-shadow texture (tex1): never on live actors -
		// crowd silhouettes darkened every PC/horse/pet near the camera.
		if (tex1Lum > 0.3f && edgeFade > 0.0f && vParticleParams.w > -6.5f)
		{
			float effectiveBlend = vMaterialParams.w * edgeFade;
			blendedTex = texColor0 * lerp(float4(1,1,1,1), texColor1, effectiveBlend);
		}
		else
			blendedTex = texColor0;
	}

	// Alpha test
	if (vMaterialParams.y > 0.5f && blendedTex.a < vMaterialParams.x)
		discard;

	float3 N = normalize(input.WorldNorm);
	BuildingSurface building = ReadBuilding(input.TexCoord0, input.WorldPos, N);
	float3 fromSun = vSunDirection.xyz;
	if (dot(fromSun, fromSun) < 1e-4f && lights[0].Direction.w > 0.5f)
		fromSun = lights[0].Direction.xyz;
	if (fromSun.z > 0.0f)
		fromSun = -fromSun;
	if (dot(fromSun, fromSun) < 1e-4f)
		fromSun = float3(0.48f, 0.30f, -0.82f);
	float3 L = normalize(-fromSun);
	float wrap = (vParticleParams.w <= -6.5f)
		? saturate(dot(N, L) * 0.55f + 0.50f) * 1.05f
		: saturate(dot(N, L) * 0.85f + 0.18f);
	float3 ambient = saturate(globalAmbient.rgb);
	ambient = max(ambient, float3(0.16f, 0.17f, 0.18f));
	ambient = min(ambient, float3(0.38f, 0.39f, 0.40f));
	// Live actors: same ambient band as mesh_skinned_ps (VS_INST packs).
	if (vParticleParams.w <= -6.5f)
		ambient = clamp(max(globalAmbient.rgb, float3(0.40f, 0.38f, 0.36f)), float3(0.0f, 0.0f, 0.0f), float3(0.55f, 0.53f, 0.51f));
	float3 irradiance = BuildingBaseFill(building) + ambient * building.ao * (building.active ? buildingB.w : 1.0f) + float3(1.0f, 0.95f, 0.82f) * wrap * (building.active ? buildingB.z : 1.0f);
	float3 lighting = building.classicLighting ? saturate(globalAmbient.rgb + BuildingBaseFill(building))
		: (building.active ? irradiance : saturate(irradiance));
	if (bLightmapModulate)
		lighting = float3(1.0f, 1.0f, 1.0f);

	float3 glowSpill = float3(0, 0, 0);
	const int lightEndPS = min(_padLighting.x, MAX_LIGHTS); // CPU: last enabled + 1
	[loop] for (int li = 1; li < lightEndPS; ++li)
	{
		if (bLightmapModulate)
			break;
		if (lights[li].Direction.w < 0.5f)
			continue;
		if (abs(lights[li].Position.w - LIGHT_POINT) > 0.1f)
			continue;
		float3 toL = lights[li].Position.xyz - input.WorldPos;
		float dist = length(toL);
		float range = max(lights[li].Attenuation.w, 1.0f);
		float t = 1.0f - saturate(dist / range);
		float fade = t * t * (3.0f - 2.0f * t);
		fade *= fade;
		if (fade <= 0.001f)
			continue;
		float3 Ld = toL / max(dist, 1e-3f);
		float nd = saturate(dot(N, Ld) * 0.70f + 0.30f);
		float3 col = lights[li].Color.rgb;
		lighting += col * fade * nd * 0.45f;
		glowSpill += col * fade * nd * 0.32f;
	}
	if (!building.active)
		lighting = saturate(lighting);

	float4 finalColor = float4(blendedTex.rgb * vDiffuseColor.rgb * lighting, max(blendedTex.a, 0.99f) * max(vDiffuseColor.a, 0.99f));

	float buildingShadow = 0.0f;
	if (!bLightmapModulate && vShadowParams.x > 0.0f && vTime.w < 0.5f)
	{
		float texelScale = (vShadowParams.z > 0.0f) ? vShadowParams.z : (1.0f / 2048.0f);
		buildingShadow = ReceiveBuildingShadow(input.WorldPos, N, texelScale);
	}
	else if (!bLightmapModulate && vShadowParams.x > 0.0f && vTime.w > 0.5f)
		buildingShadow = (vParticleParams.w > -6.5f) ? MeshCookieReceive(input.WorldPos) : 0.0f;
	float shadowGain = building.active ? buildingC.x : 1.0f;
	float specGate = 1.0f - saturate(buildingShadow * shadowGain * 0.92f);
	if (building.active)
		finalColor.rgb += BuildingHighlight(building, N, input.WorldPos, blendedTex.rgb) * specGate;
	if (!bLightmapModulate)
	{
		if (!building.active)
			finalColor.rgb += ApplySunSpecular(N, input.WorldPos, blendedTex.rgb) * specGate;
		finalColor.rgb += glowSpill;
	}
	finalColor.rgb = saturate(finalColor.rgb);

	if (!bLightmapModulate && buildingShadow > 0.0f)
	{
		float opacity = clamp(saturate(vShadowParams.x / 120.0f), 0.55f, 0.78f);
		finalColor.rgb *= (1.0f - saturate(buildingShadow * opacity * shadowGain) * 0.82f);
	}


	finalColor.rgb = ApplyModernFog(finalColor.rgb, vFogParams, vFogColor, input.FogFactor);

	return finalColor;
}
