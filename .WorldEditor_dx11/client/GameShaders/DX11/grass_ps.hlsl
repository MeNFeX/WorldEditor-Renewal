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
	matrix matPuddleReflect;
};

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

Texture2D    texDiffuse     : register(t0);
Texture2D    texShadowBig   : register(t2);
Texture2D    texShadowLocal : register(t3);
Texture2D    texShadowMid   : register(t4);
Texture2D    texShadowFar   : register(t5);

SamplerState samLinear : register(s0);
SamplerState samClamp  : register(s1);
SamplerComparisonState samShadowCmp : register(s2);

struct PS_INPUT
{
	float4 Position  : SV_POSITION;
	float2 UV        : TEXCOORD0;
	float3 WorldPos  : TEXCOORD1;
	float  FogFactor : TEXCOORD2;
	float3 Normal    : TEXCOORD3;
	float2 Blade     : TEXCOORD4;
	float  Appear    : TEXCOORD5;
	float  Mode      : TEXCOORD6;
	float4 Ground    : TEXCOORD7;
	float3 BladeT    : TEXCOORD8;
};

float3 ApplyModernFog(float3 color, float4 fogParams, float4 fogColor, float dist)
{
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
	float tFog = saturate((dist - start) / (endDist - start));
	return lerp(color, fogColor.rgb, tFog);
}

float2 GrassShadowUV(float4 clipSpace)
{
	float2 uv = clipSpace.xy / max(clipSpace.w, 0.00001f);
	return float2(0.5f * uv.x, -0.5f * uv.y) + 0.5f;
}

// v133: far blades (> 45 m) take one compare instead of five: a shadow-map
// texel is already smaller than the blade there, the soft edge is not visible.
static bool s_grassCheapShadow = false;

// 5-tap cross PCF — same soft contact as 3×3 for grass blades, ~45% fewer cmp samples.
float GrassShadowTap(Texture2D sm, float2 uv, float depth, float bias, float ts)
{
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	if (depth < 0.0f || depth > 1.0f)
		return 0.0f;
	float stored = sm.SampleLevel(samClamp, uv, 0).r;
	if (stored >= 0.9995f)
		return 0.0f;
	float d = depth - bias;
	float lit = sm.SampleCmpLevelZero(samShadowCmp, uv, d);
	if (s_grassCheapShadow)
		return 1.0f - lit;
	lit += sm.SampleCmpLevelZero(samShadowCmp, uv + float2( ts, 0.0f), d);
	lit += sm.SampleCmpLevelZero(samShadowCmp, uv + float2(-ts, 0.0f), d);
	lit += sm.SampleCmpLevelZero(samShadowCmp, uv + float2(0.0f,  ts), d);
	lit += sm.SampleCmpLevelZero(samShadowCmp, uv + float2(0.0f, -ts), d);
	return 1.0f - lit * 0.2f;
}

float ComputeGrassShadow(float3 worldPos)
{
	if (vShadowParams.x <= 0.0f)
		return 0.0f;

	float opacity = saturate(vShadowParams.x / 120.0f);
	opacity = clamp(opacity, 0.55f, 0.75f);
	float4 wp = float4(worldPos.x, worldPos.y, worldPos.z + 6.0f, 1.0f);
	float ts = (vShadowParams.z > 0.0f) ? vShadowParams.z : (1.0f / 2048.0f);
	ts *= 0.90f;

	if (vTime.w > 0.5f)
	{
		opacity = max(opacity, 0.70f);
		float cookie = 1.0f;
		float edgeFade = 0.0f;
		const float cookieFadeMargin = 0.10f;
		float4 spC = mul(wp, matShadowLocal);
		float2 uvC = spC.xy;
		if (uvC.x > 0.0f && uvC.x < 1.0f && uvC.y > 0.0f && uvC.y < 1.0f)
		{
			float fadeC = saturate(uvC.x / cookieFadeMargin)
			            * saturate((1.0f - uvC.x) / cookieFadeMargin)
			            * saturate(uvC.y / cookieFadeMargin)
			            * saturate((1.0f - uvC.y) / cookieFadeMargin);
			cookie = min(cookie, lerp(1.0f, texShadowLocal.Sample(samClamp, uvC).r, fadeC));
			edgeFade = max(edgeFade, fadeC);
		}
		float4 spT = mul(wp, matShadowBig);
		float2 uvT = spT.xy;
		if (uvT.x > 0.0f && uvT.x < 1.0f && uvT.y > 0.0f && uvT.y < 1.0f)
		{
			float fadeT = saturate(uvT.x / cookieFadeMargin)
			            * saturate((1.0f - uvT.x) / cookieFadeMargin)
			            * saturate(uvT.y / cookieFadeMargin)
			            * saturate((1.0f - uvT.y) / cookieFadeMargin);
			cookie = min(cookie, lerp(1.0f, texShadowBig.Sample(samClamp, uvT).r, fadeT));
			edgeFade = max(edgeFade, fadeT);
		}
		return saturate((1.0f - cookie) * opacity * edgeFade);
	}

	// Local first (animated chars), then Mid→Far→Big env. One cascade PCF path.
	const float rim = 0.28f;

	float4 spL = mul(wp, matShadowLocal);
	float2 uvL = GrassShadowUV(spL);
	float depthL = spL.z / max(spL.w, 0.00001f);
	float fadeL = 0.0f;
	if (uvL.x > 0.0f && uvL.x < 1.0f && uvL.y > 0.0f && uvL.y < 1.0f && depthL > 0.0f && depthL < 1.0f)
		fadeL = smoothstep(0.0f, rim, 0.5f - max(abs(0.5f - uvL.x), abs(0.5f - uvL.y)));

	float sh = 0.0f;
	float outer = fadeL;
	if (fadeL > 0.45f)
	{
		sh = GrassShadowTap(texShadowLocal, uvL, depthL, 0.00032f, ts);
	}

	float4 spM = mul(wp, matShadowMid);
	float2 uvM = GrassShadowUV(spM);
	float depthM = spM.z / max(spM.w, 0.00001f);
	float fadeM = 0.0f;
	if (uvM.x > 0.0f && uvM.x < 1.0f && uvM.y > 0.0f && uvM.y < 1.0f && depthM > 0.0f && depthM < 1.0f)
		fadeM = smoothstep(0.0f, rim, 0.5f - max(abs(0.5f - uvM.x), abs(0.5f - uvM.y)));

	if (fadeM > 0.45f)
	{
		sh = max(sh, GrassShadowTap(texShadowMid, uvM, depthM, 0.00028f, ts));
		outer = max(outer, fadeM);
	}
	else
	{
		float4 spF = mul(wp, matShadowFar);
		float2 uvF = GrassShadowUV(spF);
		float depthF = spF.z / max(spF.w, 0.00001f);
		float fadeF = 0.0f;
		if (uvF.x > 0.0f && uvF.x < 1.0f && uvF.y > 0.0f && uvF.y < 1.0f && depthF > 0.0f && depthF < 1.0f)
			fadeF = smoothstep(0.0f, rim, 0.5f - max(abs(0.5f - uvF.x), abs(0.5f - uvF.y)));

		if (fadeF > 0.45f)
		{
			sh = max(sh, GrassShadowTap(texShadowFar, uvF, depthF, 0.00035f, ts));
			outer = max(outer, fadeF);
		}
		else
		{
			float4 spB = mul(wp, matShadowBig);
			float2 uvB = GrassShadowUV(spB);
			float depthB = spB.z / max(spB.w, 0.00001f);
			float fadeB = 0.0f;
			if (uvB.x > 0.0f && uvB.x < 1.0f && uvB.y > 0.0f && uvB.y < 1.0f && depthB > 0.0f && depthB < 1.0f)
				fadeB = smoothstep(0.0f, rim, 0.5f - max(abs(0.5f - uvB.x), abs(0.5f - uvB.y)));
			if (fadeB > 0.0f)
			{
				sh = max(sh, GrassShadowTap(texShadowBig, uvB, depthB, 0.00042f, ts));
				outer = max(outer, fadeB);
			}
			else if (fadeM > 0.0f)
			{
				sh = max(sh, GrassShadowTap(texShadowMid, uvM, depthM, 0.00028f, ts));
				outer = max(outer, fadeM);
			}
			else if (fadeF > 0.0f)
			{
				sh = max(sh, GrassShadowTap(texShadowFar, uvF, depthF, 0.00035f, ts));
				outer = max(outer, fadeF);
			}
		}
	}

	sh *= smoothstep(0.0f, 0.40f, outer);
	return saturate(sh * opacity);
}

// v121: shading of the procedural 3D blades (no texture, no alpha test).
// Roots take the colour of the terrain tile they grow from, so the carpet
// starts exactly in the ground's colour and turns green / yellow up the blade.
// v125b: large-scale meadow variation (lush hollows / drier patches), world
// space, ~10-20 m features. Cheap analytic noise, stable under camera motion.
float GrassPatch(float2 p)
{
	const float a = sin(p.x * 0.00071f + sin(p.y * 0.00053f) * 2.1f);
	const float b = sin(p.y * 0.00093f + sin(p.x * 0.00041f) * 1.7f);
	const float c = sin((p.x + p.y) * 0.0019f + a * 1.3f);
	return saturate(0.5f + 0.24f * a + 0.18f * b + 0.08f * c);
}

float4 ShadeGrassBlade(PS_INPUT input)
{
	const float appear = saturate(input.Appear);
	const float tip = saturate(input.Blade.x);
	const float hash = saturate(input.Blade.y);
	const float rnd = saturate(input.Ground.a);

	// v125d: natural meadow - dark olive body, almost black at the root, pale
	// olive / straw tips; much less saturated than the old lawn green.
	// v125e: v125d was so dark it melted into the terrain from a high camera.
	float3 rootCol = float3(0.055f, 0.075f, 0.028f);
	float3 midCol = float3(0.175f, 0.240f, 0.080f);
	float3 tipCol = float3(0.40f, 0.44f, 0.19f);
	// Per-tuft hue drift + a few dry blades.
	const float3 hue = lerp(float3(0.92f, 1.04f, 0.90f), float3(1.06f, 0.98f, 0.86f), hash);
	midCol *= hue;
	tipCol *= hue;
	if (rnd > 0.88f)
	{
		midCol = lerp(midCol, float3(0.55f, 0.52f, 0.22f), 0.55f);
		tipCol = lerp(tipCol, float3(0.80f, 0.72f, 0.38f), 0.60f);
	}
	// v125b: meadow patches - lusher deeper green in some areas, a touch drier
	// olive in others (real fields are never one flat green).
	{
		const float patch = GrassPatch(input.WorldPos.xy);
		const float dry = smoothstep(0.58f, 0.88f, patch);
		const float lush = 1.0f - smoothstep(0.12f, 0.42f, patch);
		midCol = lerp(midCol, midCol * float3(0.86f, 1.06f, 0.84f), lush * 0.6f);
		tipCol = lerp(tipCol, tipCol * float3(0.88f, 1.05f, 0.82f), lush * 0.6f);
		midCol = lerp(midCol, float3(0.36f, 0.37f, 0.15f), dry * 0.30f);
		tipCol = lerp(tipCol, float3(0.62f, 0.58f, 0.30f), dry * 0.35f);
	}
	if (input.Mode > 1.5f)
	{
		// Terrain tile average colour: root = ground, blade body leans to it a bit.
		const float3 g = input.Ground.rgb;
		rootCol = g * 0.70f; // root sits in the ground's shade
		midCol = lerp(midCol, g * 0.95f, 0.22f);
		tipCol = lerp(tipCol, g * 1.20f, 0.12f);
	}
	float3 rgb = (tip < 0.5f)
		? lerp(rootCol, midCol, smoothstep(0.0f, 0.5f, tip))
		: lerp(midCol, tipCol, smoothstep(0.5f, 1.0f, tip));
	// v125b: some blades have a dried, slightly brown very tip.
	{
		const float dryTip = smoothstep(0.86f, 1.0f, tip) * smoothstep(0.55f, 0.75f, frac(rnd * 7.31f + hash * 3.17f));
		rgb = lerp(rgb, float3(0.52f, 0.45f, 0.24f), dryTip * 0.45f);
	}

	// v123 procedural blade surface: rounded cross-section, bright midrib,
	// lengthwise veins and slow colour drift along the blade (no flat plastic look).
	const float side = clamp(input.UV.x, -1.0f, 1.0f);
	const float rounded = 1.0f - 0.32f * side * side;
	const float midrib = 1.0f + 0.12f * (1.0f - smoothstep(0.0f, 0.20f, abs(side)));
	const float veins = 0.90f + 0.10f * sin(side * 9.4248f + rnd * 6.2832f);
	const float lenNoise = 0.93f + 0.07f * sin(tip * 31.0f + rnd * 17.0f) * sin(tip * 7.0f + hash * 11.0f);
	rgb *= rounded * midrib * veins * lenNoise;

	float3 fromSun = vSunDirection.xyz;
	if (fromSun.z > 0.0f)
		fromSun = -fromSun;
	if (dot(fromSun, fromSun) < 1e-4f)
		fromSun = float3(0.35f, 0.25f, -0.90f);
	const float3 L = normalize(-fromSun);
	const float3 N = normalize(input.Normal);
	const float wrap = saturate((dot(N, L) + 0.45f) / 1.45f);
	const float3 V = normalize(vCameraPos.xyz - input.WorldPos.xyz);
	// Light through the blade (sun behind it): wider lobe, strongest at the
	// thin upper half.
	const float back = pow(saturate(dot(V, -L) * 0.5f + 0.5f), 6.0f) * smoothstep(0.15f, 1.0f, tip);

	const float3 hemi = lerp(float3(0.20f, 0.24f, 0.14f), float3(0.36f, 0.44f, 0.24f), saturate(N.z * 0.5f + 0.5f));
	const float3 key = float3(0.66f, 0.62f, 0.44f);
	const float3 sss = float3(0.40f, 0.55f, 0.16f) * (back * 0.30f);
	// Dense-meadow self occlusion: the lower part of the carpet sits in the
	// shade of the blades around it (dark bottoms, lit tips).
	// v125d: deeper self-shadow low in the meadow (strong dark-to-light contrast).
	const float ao = lerp(0.24f, 1.0f, smoothstep(0.0f, 0.85f, tip));
	// Cast shadows hit the direct light only (ambient stays) and at full
	// strength, so tree / house / character shadows read on the grass like on
	// the terrain under it.
	const float distCam = length(vCameraPos.xyz - input.WorldPos.xyz);
	s_grassCheapShadow = distCam > 4500.0f;
	const float shAmt = ComputeGrassShadow(input.WorldPos.xyz);
	const float sunVis = 1.0f - saturate(shAmt * 1.40f);

	float3 light = hemi * ao + (key * wrap + sss) * ao * sunVis;
	light *= saturate(vDiffuseColor.rgb);
	float3 lit = saturate(rgb * light);

	// v125b: sun specular like the terrain under it (same "Specular Light
	// Intensity" slider, vShadowParams.w; same tint / shading of the base
	// colour). Waxy blade cuticle: medium Blinn lobe + grazing sheen, only in
	// sun (not in cast shadows), stronger up the blade, faded with distance so
	// the far field does not sparkle.
	{
		// v125d: grass always has its waxy glint; the terrain slider scales it up.
		const float specCtrl = max(clamp(vShadowParams.w, 0.0f, 2.0f) * 1.6f, 0.9f);
		// v133: the glint is faded out completely at 65 m - skip the math there.
		if (specCtrl > 0.01f && distCam < 6500.0f)
		{
			const float3 Hh = normalize(L + V);
			// Long streak along the blade (anisotropic, Kajiya-Kay on the blade
			// tangent): the thin bright sun lines that run up real grass blades.
			float3 T = input.BladeT;
			T = (dot(T, T) > 1e-6f) ? normalize(T) : float3(0.0f, 0.0f, 1.0f);
			const float TdotH = dot(T, Hh);
			const float sinTH = sqrt(saturate(1.0f - TdotH * TdotH));
			const float facing = saturate(dot(N, L) * 0.6f + 0.4f);
			const float streak = (pow(sinTH, 110.0f) * 2.6f + pow(sinTH, 14.0f) * 0.10f) * facing;
			const float NdotH = saturate(dot(N, Hh));
			const float lobe = pow(max(NdotH, 1e-5f), 56.0f) * 0.9f;
			const float sheen = pow(1.0f - saturate(abs(dot(N, V))), 4.0f) * saturate(dot(N, L) + 0.25f) * 0.35f;
			float amt = (streak + lobe + sheen) * (specCtrl / 3.2f) * sunVis;
			amt *= lerp(0.25f, 1.0f, tip) * (0.55f + 0.45f * saturate(L.z));
			amt *= 1.0f - smoothstep(3000.0f, 6500.0f, distCam);
			amt = amt / (1.0f + amt); // soft peak, no fireflies
			const float3 sunSpecCol = float3(1.00f, 0.97f, 0.88f);
			// v125d: brighter cream glint than the terrain (thin blades catch the sun).
			lit += sunSpecCol * (rgb * light * amt * 1.05f + amt * 0.28f);
		}
	}
	lit = ApplyModernFog(lit, vFogParams, vFogColor, distCam);
	lit *= lerp(0.80f, 1.0f, appear);
	return float4(lit, 1.0f);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	if (input.Mode > 0.5f)
		return ShadeGrassBlade(input);

	// Interpolant-only reject before the texture fetch.
	float appear = saturate(input.Appear);
	if (appear < 0.04f)
		discard;

	float4 grassColor = texDiffuse.SampleBias(samLinear, input.UV, -0.35f);
	float3 rgb = grassColor.rgb;
	float a = grassColor.a;
	float mx = max(rgb.r, max(rgb.g, rgb.b));

	// Soft alpha so bushy clump edges stay (hard cut made thin "sticks").
	float alphaThreshold = lerp(0.28f, 0.08f, appear);
	if (a < alphaThreshold)
		discard;

	float distCam = length(vCameraPos.xyz - input.WorldPos.xyz);

	if (mx < 0.05f)
		discard;
	if (rgb.r > 0.55f && rgb.b > 0.55f && rgb.g < 0.22f)
		discard;

	float tip = saturate(input.Blade.x);
	float hash = saturate(input.Blade.y);

	// Vibrant lime carpet like the reference shot — keep texture greens alive.
	float3 tint = lerp(float3(0.98f, 1.18f, 0.62f), float3(0.90f, 1.28f, 0.52f), hash);
	float rootShade = lerp(0.92f, 0.82f, 1.0f - tip);
	rgb = saturate(rgb * tint * lerp(rootShade, 1.18f, tip * tip));
	// Push saturation toward lime without bleaching.
	float luma = dot(rgb, float3(0.299f, 0.587f, 0.114f));
	rgb = saturate(lerp(luma.xxx, rgb, 1.22f));

	float3 fromSun = vSunDirection.xyz;
	if (fromSun.z > 0.0f)
		fromSun = -fromSun;
	if (dot(fromSun, fromSun) < 1e-4f)
		fromSun = float3(0.35f, 0.25f, -0.90f);
	float3 L = normalize(-fromSun);
	float3 N = normalize(input.Normal);
	float wrap = saturate((dot(N, L) + 0.55f) / 1.55f);

	float3 V = normalize(vCameraPos.xyz - input.WorldPos.xyz);
	float back = pow(saturate(dot(V, -L)), 2.0f) * tip;

	float3 hemi = lerp(float3(0.26f, 0.30f, 0.18f), float3(0.42f, 0.52f, 0.28f), saturate(N.z * 0.5f + 0.5f));
	float3 ambient = hemi * lerp(0.90f, 1.12f, tip);
	float3 key = float3(0.62f, 0.60f, 0.42f);
	float3 sss = float3(0.45f, 0.62f, 0.18f) * (back * 0.22f + tip * tip * 0.28f);

	float ao = lerp(0.78f, 1.0f, smoothstep(0.0f, 0.55f, tip));
	float shAmt = ComputeGrassShadow(input.WorldPos.xyz);
	float shadowTerm = 1.0f - shAmt * 0.88f;

	float3 light = (ambient * ao + key * wrap * ao + sss) * shadowTerm;
	light *= saturate(vDiffuseColor.rgb);

	float3 lit = saturate(rgb * light);
	float3 bladeNormal = dot(N, L) < 0.0f ? -N : N;
	float reflection = saturate(dot(reflect(-L, bladeNormal), V));
	float3 overheadHalf = normalize(L + float3(0, 0, 1));
	float overhead = saturate(dot(N, overheadHalf));
	float glint = 0.76f * pow(reflection, 52.0f) + 0.38f * pow(overhead, 60.0f);
	float interior = smoothstep(0.0f, 0.16f, a - alphaThreshold);
	float sunFacing = smoothstep(0.0f, 0.28f, dot(bladeNormal, L));
	float specPower = lerp(0.6f, 1.0f, saturate(vShadowParams.w));
	lit += float3(1.0f, 0.94f, 0.77f) * glint * interior * sunFacing
		* lerp(0.30f, 1.0f, tip) * (1.0f - shAmt) * saturate(vSunDirection.w) * specPower;
	lit = ApplyModernFog(saturate(lit), vFogParams, vFogColor, distCam);
	lit *= lerp(0.70f, 1.0f, appear);
	return float4(lit, 1.0f);
}
