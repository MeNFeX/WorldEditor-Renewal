// 
// water_ps.hlsl — dual normals + soft foam + clear planar reflect
// Premium look: glossy transparent body, sharp mirror, cheap shadow kernel.
// 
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

#define WATER_MAX_LIGHTS 16
struct Light
{
	float4 Position;    // xyz = position, w = type (1 = point)
	float4 Direction;   // w = enabled
	float4 Color;
	float4 Attenuation; // w = range
};
cbuffer CBLighting : register(b2)
{
	Light lights[WATER_MAX_LIGHTS];
	float4 globalAmbient;
	int numActiveLights;
	int3 _padLighting;   // .x = last enabled light + 1 (CPU)
};

Texture2D texFoam       : register(t0); // open-water whitecaps (foam.dds)
Texture2D texReflect    : register(t1);
Texture2D texNormal1    : register(t2); // water_normal.dds
Texture2D texShoreFoam  : register(t3); // shore foam
Texture2D texNormal2    : register(t4); // wave_normal.dds
// CSM receive on free slots (t0-t4 used by water) — Local/Mid/Far/Big
Texture2D texShadowLocal : register(t5);
Texture2D texShadowMid   : register(t6);
Texture2D texShadowFar   : register(t7);
Texture2D texShadowBig   : register(t8);
// Screen-space reflection inputs (High only, vMaterialParams.x > 0.5):
// scene colour copied just before the water draw (chars/mobs/pets/props included)
// and the raw scene depth of that frame.
Texture2D        texSceneColor : register(t9);
Texture2D<float> texSceneDepth : register(t10);
// v134c: under MSAA the CPU binds the MSAA depth here (read-only DSV) instead of
// resolving it; t10 is then unbound and reports 0x0.
Texture2DMS<float> texSceneDepthMS : register(t11);

float SsrSceneDepth(int2 px, bool useMS)
{
	[branch] if (useMS)
		return texSceneDepthMS.Load(px, 0);
	return texSceneDepth.Load(int3(px, 0));
}
SamplerState samLinear  : register(s0);
SamplerState samClamp   : register(s1);
SamplerComparisonState samShadowCmp : register(s2);

struct PS_INPUT
{
	float4 Position            : SV_POSITION;
	float4 Diffuse             : COLOR0;
	float2 UV                  : TEXCOORD0;
	float3 Normal              : TEXCOORD1;
	float4 FlatWorld           : TEXCOORD2;
	float4 LightViewPosition2  : TEXCOORD3;
	float4 WorldPos            : TEXCOORD4;
	float3 ScreenPos           : TEXCOORD5;
};

float2 RotateUV(float2 uv, float ang)
{
	float s = sin(ang);
	float c = cos(ang);
	return float2(c * uv.x - s * uv.y, s * uv.x + c * uv.y);
}

float3 SampleSkyGrad(float3 R, float3 skyCol, float3 midCol, float3 cliffCol, float3 sunColor, float3 L)
{
	float h = saturate(R.z * 0.55f + 0.42f);
	float under = saturate(-R.z * 2.2f);
	float3 horizon = lerp(cliffCol, skyCol, 0.50f);
	float3 zenith = lerp(skyCol * 0.75f, float3(0.22f, 0.34f, 0.55f), 0.35f);
	float3 col = lerp(horizon, zenith, h * h);
	col = lerp(col, cliffCol, under * 0.80f);
	col = lerp(col, midCol, 0.12f);
	float sunAmt = pow(saturate(dot(normalize(R), L)), 140.0f);
	col += sunColor * sunAmt * 0.22f;
	return saturate(col);
}

float2 WaterClipToShadowUV(float4 clipSpace)
{
	float2 uv = clipSpace.xy / max(clipSpace.w, 0.00001f);
	return float2(0.5f * uv.x, -0.5f * uv.y) + 0.5f;
}

float WaterCascadeBorderFade(float4 clipSpace)
{
	float2 uv = WaterClipToShadowUV(clipSpace);
	if (uv.x <= 0.0f || uv.x >= 1.0f || uv.y <= 0.0f || uv.y >= 1.0f)
		return 0.0f;
	// Match terrain Mid rim (0.16) — 0.04 made a hard Mid rectangle on rivers/bridges.
	float edge = min(min(uv.x, 1.0f - uv.x), min(uv.y, 1.0f - uv.y));
	return smoothstep(0.0f, 0.16f, edge);
}

float WaterSampleShadow(Texture2D shadowMap, float4 clipSpace, float texelScale, float bias)
{
	float2 uv = WaterClipToShadowUV(clipSpace);
	float depth = clipSpace.z / max(clipSpace.w, 0.00001f);
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	// Clamp — early-out on >1 killed bamboo shadows on rivers.
	depth = saturate(depth);

	float d = depth - bias;
	// 3x3 soft kernel (was 5x5) — enough to hide Mid zebra, ~2.7x fewer compares.
	float ts = max(texelScale, 1.0f / 1024.0f) * 2.35f;
	float lit = 0.0f;
	float wsum = 0.0f;
	[unroll] for (int y = -1; y <= 1; ++y)
	{
		[unroll] for (int x = -1; x <= 1; ++x)
		{
			float w = 1.0f - 0.22f * max(abs((float)x), abs((float)y));
			float2 suv = uv + float2((float)x, (float)y) * ts;
			if (suv.x >= 0.0f && suv.x <= 1.0f && suv.y >= 0.0f && suv.y <= 1.0f)
				lit += w * shadowMap.SampleCmpLevelZero(samShadowCmp, suv, d);
			else
				lit += w;
			wsum += w;
		}
	}
	return 1.0f - (lit / max(wsum, 1e-4f));
}

// Project shadow onto the water plane (FlatWorld), not the seabed.
float ComputeWaterSurfaceShadow(float3 waterPos)
{
	if (vShadowParams.x <= 0.0f)
		return 0.0f;
	if (vTime.w > 0.5f)
		return 0.0f; // classic cookie — skip (no free cookie bind path)

	float opacity = saturate(vShadowParams.x / 120.0f) * 0.78f;
	float texelScale = (vShadowParams.z > 0.0f) ? vShadowParams.z : (1.0f / 4096.0f);
	// Small lift — 2.40 peter-panned canopy off the river (shadows "disappeared").
	float4 wp = float4(waterPos + float3(0.0f, 0.0f, 0.85f), 1.0f);

	// Never sample C0/Local — chars live there and ghost through bridges.
	// Mid = trees/props (now 1024); Far fills when Mid UV falls off.
	float4 spMid = mul(wp, matShadowMid);
	float fadeM = WaterCascadeBorderFade(spMid);
	float4 spFar = mul(wp, matShadowFar);
	float fadeF = WaterCascadeBorderFade(spFar);

	float sh = 0.0f;
	// Slightly higher Mid bias — bridge deck/rails were striping the river (acne).
	// fadeM >= 0.95 discards the Far result anyway — skip its 9 compares (exact).
	if (fadeF > 0.0f && fadeM < 0.95f)
		sh = WaterSampleShadow(texShadowFar, spFar, texelScale, 0.00095f) * fadeF;
	if (fadeM > 0.0f)
	{
		float shM = WaterSampleShadow(texShadowMid, spMid, texelScale, 0.00110f) * fadeM;
		sh = (fadeM >= 0.95f) ? shM : max(sh * (1.0f - fadeM), shM);
	}
	return saturate(sh * opacity);
}

// ---------------------------------------------------------------------------
// SSR: march the reflected ray in world space, project each step, compare with
// the scene depth. 14 steps (quadratic spacing) + 4 refine, water pixels only.
// Returns rgb + hit weight in .a (0 = miss → planar mirror stays).
// ---------------------------------------------------------------------------
float4 WaterSSR(float3 P, float3 R)
{
	uint dw, dh;
	texSceneDepth.GetDimensions(dw, dh);
	uint mw, mh, msCount;
	texSceneDepthMS.GetDimensions(mw, mh, msCount);
	const bool useMS = (dw == 0u) && (mw > 0u);
	if (useMS)
	{
		dw = mw;
		dh = mh;
	}
	if (dw == 0u || dh == 0u)
		return float4(0.0f, 0.0f, 0.0f, 0.0f);
	const float A = matProjection[2][2];
	const float B = matProjection[3][2];
	float prevD = 0.0f;
	[loop] for (int i = 1; i <= 14; ++i)
	{
		float d = 22.0f * (float)(i * i);
		float3 Q = P + R * d;
		float4 c = mul(mul(float4(Q, 1.0f), matView), matProjection);
		if (c.w <= 1.0f)
			break;
		float3 ndc = c.xyz / c.w;
		float2 uv = ndc.xy * float2(0.5f, -0.5f) + 0.5f;
		if (any(uv < 0.0f) || any(uv > 1.0f))
			break;
		float sd = SsrSceneDepth(int2(min(uv * float2(dw, dh), float2(dw - 1, dh - 1))), useMS);
		if (ndc.z > sd && sd < 0.99999f)
		{
			float linScene = B / max(sd - A, 1e-6f);
			float thick = max(70.0f, (d - prevD) * 1.3f);
			if (c.w - linScene < thick)
			{
				// Refine between the previous and this step.
				float lo = prevD, hi = d;
				[unroll] for (int k = 0; k < 4; ++k)
				{
					float mid = 0.5f * (lo + hi);
					float4 cm = mul(mul(float4(P + R * mid, 1.0f), matView), matProjection);
					float3 nm = cm.xyz / max(cm.w, 1e-3f);
					float2 um = nm.xy * float2(0.5f, -0.5f) + 0.5f;
					float sm = SsrSceneDepth(int2(saturate(um) * float2(dw - 1, dh - 1)), useMS);
					if (nm.z > sm) hi = mid; else lo = mid;
				}
				float4 ch = mul(mul(float4(P + R * hi, 1.0f), matView), matProjection);
				float2 uh = (ch.xy / max(ch.w, 1e-3f)) * float2(0.5f, -0.5f) + 0.5f;
				float3 col = texSceneColor.SampleLevel(samClamp, saturate(uh), 0).rgb;
				float2 e = min(uh, 1.0f - uh);
				float edge = smoothstep(0.0f, 0.08f, min(e.x, e.y));
				float far = 1.0f - smoothstep(9.0f, 14.0f, (float)i);
				return float4(col, edge * far);
			}
			break; // behind a thick occluder → planar fallback
		}
		prevD = d;
	}
	return float4(0.0f, 0.0f, 0.0f, 0.0f);
}

// ---------------------------------------------------------------------------
// Procedural swell — 4 directional waves, analytic slope (no finite diffs).
// MUST match water_vs.hlsl WaterWaveField (same dirs / lengths / speeds).
// Phase uses frac(t / period) so precision never degrades with the clock and
// the pattern never "jumps". Lengths are world units (100 = 1 m).
// ---------------------------------------------------------------------------
static const float2 kWaveDir[4] = {
	float2( 0.96f,  0.28f), float2(-0.55f,  0.83f),
	float2( 0.42f, -0.91f), float2( 0.87f,  0.49f) };
static const float  kWaveLen[4] = { 1150.0f, 640.0f, 380.0f, 215.0f };
static const float  kWaveAmp[4] = { 2.10f, 1.25f, 0.70f, 0.38f };

void WaterWaveField(float2 xy, float t, float amp, float footprint,
	out float h, out float2 grad)
{
	h = 0.0f;
	grad = float2(0.0f, 0.0f);
	[unroll] for (int i = 0; i < 4; ++i)
	{
		const float k = 6.2831853f / kWaveLen[i];
		// Deep-water dispersion, slowed for a calm game look (period 2.0 .. 0.9 s).
		const float omega = sqrt(981.0f * k) * 0.78f;
		const float period = 6.2831853f / omega;
		// Anti-alias: fade a wave once it is shorter than ~3 pixels (continuous,
		// no distance switch → no texture "reset" while walking to the shore).
		const float aa = saturate(1.35f - footprint * 3.0f / kWaveLen[i]);
		const float a = kWaveAmp[i] * amp * aa;
		const float ph = k * dot(kWaveDir[i], xy) - frac(t / period) * 6.2831853f;
		float s, c;
		sincos(ph, s, c);
		h += a * s;
		grad += kWaveDir[i] * (a * k * c);
	}
}

float4 main(PS_INPUT input) : SV_TARGET
{
	// World units per pixel — taken before any branch (derivatives must be uniform).
	float footprint = max(length(fwidth(input.FlatWorld.xy)), 0.001f);
	float aVert = saturate(input.Diffuse.a);
	if (aVert < 0.004f)
		discard;

	float amp = clamp(vParticleParams.y, 0.0f, 1.50f);
	float contrast = clamp(vParticleParams.z, 0.5f, 1.5f);
	float tintAmt = saturate(vParticleParams.w);
	float reflectOp = saturate(vParticleParams.x);

	// Camera under the water sheet: do not see sky/shore through the underside.
	{
		float waterZ = input.FlatWorld.z;
		if (vShadowParams.y > 1.0f)
			waterZ = vShadowParams.y;
		else if (vShadowParams.y < -1.0f)
			waterZ = -vShadowParams.y;
		if (vCameraPos.z < (waterZ - 8.0f))
		{
			float3 murk = float3(0.02f, 0.07f, 0.12f);
			float fade = saturate((waterZ - vCameraPos.z - 8.0f) / 40.0f);
			return float4(murk, lerp(0.85f, 0.97f, fade));
		}
	}

	// Classic Metin2 water (Low): animated atlas only — NO sun disk / specular.
	if (amp < 0.02f)
	{
		float2 uv = input.UV;
		float4 atlas = texFoam.Sample(samLinear, uv);
		float3 col = atlas.rgb;
		if (dot(col, col) < 0.0001f)
			col = float3(0.12f, 0.55f, 0.58f);
		else
			col = lerp(col, float3(0.18f, 0.72f, 0.68f), 0.35f);
		float waterDiffuse = (aVert >= 0.999f) ? 1.0f : min(aVert * 2.0f, 1.0f);
		float alpha = saturate(lerp(0.18f, 0.52f, saturate(aVert)) * waterDiffuse);

		// Flat diffuse only (no Blinn / reflect sun glint — that was "soarele in apa" on Low).
		float3 L = -vSunDirection.xyz;
		if (dot(L, L) < 0.01f)
			L = float3(0.35f, 0.25f, 0.90f);
		L = normalize(L);
		float3 N = float3(0, 0, 1);
		float ndl = saturate(dot(N, L) * 0.35f + 0.70f);
		col *= ndl;

		if (vFogParams.w > 0.5f)
		{
			float distCam = length(input.WorldPos.xyz - vCameraPos.xyz);
			float start = vFogParams.x;
			float endDist = vFogParams.y;
			if (endDist < start) { float tmp = start; start = endDist; endDist = tmp; }
			if (endDist > start + 1.0f && distCam > start)
			{
				float tFog = saturate((distCam - start) / (endDist - start));
				col = lerp(col, saturate(vFogColor.rgb), tFog);
			}
		}
		return float4(saturate(col), alpha);
	}

	// =====================================================================
	// High water — mirror sea with organic waves.
	//  * Waves: 4 normal-map taps (2 swell + 2 ripple scales, rotated, frac
	//    scroll) + a very soft procedural swell. No pure sines in shading →
	//    no straight stripes. Pattern is per pixel → independent of mesh LOD.
	//  * Mirror: planar reflection dominates (Fresnel rises to grazing).
	//  * Sun: tight glint + sea glitter path; point lights (skills) glint too.
	//  * Shore: clear and see-through, deep water darker/denser.
	// =====================================================================
	float t = vTime.x;
	float2 wp = input.FlatWorld.xy;
	float distCam = length(input.WorldPos.xyz - vCameraPos.xyz);
	float ampN = saturate(amp);

	// --- Normals ---
	float flow = t * lerp(0.016f, 0.030f, ampN);
	float2 uvSw1 = wp * 0.00052f + frac(float2(-0.71f, 0.38f) * flow);
	float2 uvSw2 = RotateUV(wp * 0.00071f, 1.13f) + frac(float2(0.44f, 0.62f) * flow);
	float2 uvRp1 = wp * 0.0017f + frac(float2(0.93f, -0.27f) * (flow * 1.6f));
	float2 uvRp2 = RotateUV(wp * 0.0023f, -0.74f) + frac(float2(-0.38f, -0.86f) * (flow * 1.9f));
	float2 sw = (texNormal2.Sample(samLinear, uvSw1).rg * 2.0f - 1.0f)
	          + (texNormal1.Sample(samLinear, uvSw2).rg * 2.0f - 1.0f);
	float2 rp = (texNormal1.Sample(samLinear, uvRp1).rg * 2.0f - 1.0f)
	          + (texNormal2.Sample(samLinear, uvRp2).rg * 2.0f - 1.0f);

	float waveH;
	float2 waveGrad;
	WaterWaveField(wp, t, max(amp, 0.05f), footprint, waveH, waveGrad);

	// Ripples fade smoothly with pixel footprint (no distance switch).
	float rippleAA = saturate(1.30f - footprint * 0.0060f);
	float2 nXY = sw * lerp(0.30f, 0.48f, ampN)
	           + rp * (lerp(0.14f, 0.22f, ampN) * rippleAA)
	           - waveGrad * 0.60f;
	float3 N = normalize(float3(nXY, 1.0f));
	float3 geoN = float3(0.0f, 0.0f, 1.0f);

	float3 L = -vSunDirection.xyz;
	if (dot(L, L) < 0.01f)
		L = float3(0.35f, 0.25f, 0.90f);
	L = normalize(L);
	float sunW = max(saturate(vSunDirection.w), 0.55f);
	float3 sunColor = float3(1.00f, 0.96f, 0.88f);
	float3 V = normalize(vCameraPos.xyz - input.WorldPos.xyz);
	float NdotV = saturate(dot(N, V));
	float fres = 0.02f + 0.98f * pow(1.0f - NdotV, 5.0f);

	// --- Body (absorption) ---
	float depthAmt = saturate(aVert);
	float depthCurve = smoothstep(0.0f, 1.0f, depthAmt);
	float3 shallowCol = float3(0.14f, 0.50f, 0.50f);
	float3 deepCol    = float3(0.02f, 0.15f, 0.24f);
	float3 skyCol     = float3(0.58f, 0.80f, 0.94f);
	float3 cliffCol   = float3(0.28f, 0.26f, 0.22f);
	if (vSkyTint.w < 0.5f && dot(vSkyTint.rgb, vSkyTint.rgb) > 0.01f)
		skyCol = saturate(vSkyTint.rgb * 0.50f + float3(0.32f, 0.52f, 0.72f));
	float3 bodyCol = lerp(shallowCol, deepCol, depthCurve);
	float ndl = saturate(dot(N, L) * 0.5f + 0.5f);
	bodyCol *= lerp(0.78f, 1.08f, ndl);
	// Sunlit shallows (sand lit through the water) — same from every camera angle.
	bodyCol += sunColor * (0.06f * sunW * (1.0f - depthCurve) * ndl);
	{
		// Light through thin wave tops when looking toward the sun.
		float backLit = saturate(dot(-V, L) * 0.5f + 0.5f);
		backLit *= backLit; backLit *= backLit;
		float crest = saturate(dot(sw, float2(0.6f, 0.8f)) * 0.5f + 0.5f);
		bodyCol += float3(0.04f, 0.22f, 0.18f) * (backLit * crest * crest * sunW * 0.55f);
	}

	// --- Reflection ---
	float3 Renv = reflect(-V, N);
	float3 envCol = SampleSkyGrad(Renv, skyCol, shallowCol, cliffCol, sunColor, L);
	float3 reflCol = envCol;
	{
		float4 reflClip = mul(float4(input.FlatWorld.xyz, 1.0f), matTexture1);
		float invW = 1.0f / max(abs(reflClip.w), 1e-4f);
		float2 projUV = reflClip.xy * invW * 0.5f + 0.5f;
		projUV.y = 1.0f - projUV.y;
		projUV += N.xy * (0.016f * lerp(0.6f, 1.0f, ampN));
		float2 e = min(projUV, 1.0f - projUV);
		float fade = smoothstep(0.0f, 0.06f, min(e.x, e.y));
		if (fade > 0.01f && abs(reflClip.w) > 1e-4f && reflectOp > 0.001f)
		{
			float3 s = texReflect.Sample(samClamp, saturate(projUV)).rgb;
			reflCol = lerp(envCol, s, fade);
		}
	}
	// Screen-space reflection on top of the planar mirror: anything already on
	// screen (characters, mobs, horses, pets, props) shows in the water. Calm
	// normal so the image stays readable; skipped for far pixels.
	if (vMaterialParams.x > 0.5f && distCam < 7000.0f && aVert > 0.02f)
	{
		float3 Nssr = normalize(float3(nXY * 0.45f, 1.0f));
		float3 Rssr = reflect(-V, Nssr);
		if (Rssr.z > 0.02f)
		{
			float4 ssr = WaterSSR(input.WorldPos.xyz + float3(0.0f, 0.0f, 1.5f), Rssr);
			reflCol = lerp(reflCol, ssr.rgb, ssr.a);
		}
	}
	// Water never mirrors at 100%: tint + compress the overexposed sky/clouds
	// in the reflection RT (they turned the whole sheet milky white).
	{
		float rl = dot(reflCol, float3(0.30f, 0.55f, 0.15f));
		reflCol *= (rl > 0.62f) ? (0.62f + (rl - 0.62f) * 0.35f) / rl : 1.0f;
		reflCol *= float3(0.80f, 0.90f, 0.95f);
	}

	// --- Sun: glint + glitter path ---
	float specSlider = saturate(clamp(vShadowParams.w, 0.0f, 2.0f));
	float3 H = normalize(L + V);
	float NdotH = saturate(dot(N, H));
	float sunUp = saturate(L.z * 4.0f + 0.2f);
	// Small sharp sun spark + a faint wide sheen (the wide lobe blew big white
	// patches over the near water).
	// Sun ON the water, always: a camera-independent glitter (half vector vs a
	// fixed overhead viewer) sparkles on every ripple facing the sun, so turning
	// the camera no longer makes the sun appear/vanish. The true view glint is
	// kept small on top (it is what gives the sun path when looking at it).
	float3 H0 = normalize(L + float3(0.0f, 0.0f, 1.0f));
	float NdotH0 = saturate(dot(N, H0));
	float glitter = pow(NdotH0, 520.0f) * 1.30f
		// broad sunlit shimmer (what made "poza 2" look right) — camera-independent
		+ pow(NdotH0, 48.0f) * 0.20f;
	float viewGlint = pow(NdotH, 1400.0f) * 1.40f + pow(NdotH, 260.0f) * 0.05f;
	// Same broad sun glare lobe as terrain_ps (reflect(-L,N)·V, exp ~40): the
	// glare on the sand now continues over the water instead of stopping at the
	// shoreline — one surface, not "sand with sun + water without".
	// Sun path ("raza"): reflect on a calmed normal so it reads as one broad warm
	// streak toward the sun (like the sand), with the ripple sparkles inside it.
	float3 Ncalm = normalize(float3(nXY * 0.35f, 1.0f));
	float RdotV = saturate(dot(reflect(-L, Ncalm), V));
	float glare = pow(RdotV, 24.0f) * 0.38f + pow(RdotV, 160.0f) * 0.55f;
	float RdotVw = saturate(dot(reflect(-L, N), V));
	glare += pow(RdotVw, 60.0f) * 0.30f;
	float glint = (glitter + viewGlint + glare) * sunUp * sunW * lerp(0.6f, 1.0f, specSlider);
	float3 lightAdd = sunColor * glint;

	// --- Dynamic point lights (skills / torches) ---
	{
		const int lightEnd = min(_padLighting.x, WATER_MAX_LIGHTS);
		[loop] for (int li = 1; li < lightEnd; ++li)
		{
			if (lights[li].Direction.w < 0.5f || abs(lights[li].Position.w - 1.0f) > 0.1f)
				continue;
			float3 toL = lights[li].Position.xyz - input.WorldPos.xyz;
			float dist = length(toL);
			float range = max(lights[li].Attenuation.w, 1.0f);
			float k = 1.0f - saturate(dist / range);
			float fall = k * k * (3.0f - 2.0f * k);
			if (fall <= 0.001f)
				continue;
			float3 Lp = toL / max(dist, 1e-3f);
			float3 Hp = normalize(Lp + V);
			float sp = pow(saturate(dot(N, Hp)), 220.0f) * 2.2f + saturate(dot(N, Lp)) * 0.18f;
			lightAdd += lights[li].Color.rgb * (fall * sp);
		}
	}

	// --- Shore foam ---
	float shore = smoothstep(0.12f, 0.92f, saturate(1.10f - aVert));
	float foam = 0.0f;
	[branch] if (shore > 0.001f)
	{
		float2 foamUV = wp * 0.00224f;
		float2 uvS1 = foamUV + frac(float2(-0.95f, 0.30f) * (t * 0.10f));
		float2 uvS2 = RotateUV(foamUV * 1.44f, 0.85f) + float2(0.33f, 0.61f) + frac(float2(0.35f, -0.45f) * (t * 0.10f));
		float2 dx = ddx(foamUV), dy = ddy(foamUV);
		float s1 = texShoreFoam.SampleGrad(samLinear, uvS1, dx * 1.68f, dy * 1.68f).r;
		float s2 = texShoreFoam.SampleGrad(samLinear, uvS2, dx * 2.42f, dy * 2.42f).r;
		foam = pow(saturate((s1 * 0.55f + s2 * 0.45f - 0.50f) * 1.9f), 1.5f) * shore * 0.30f;
	}

	float sh = ComputeWaterSurfaceShadow(input.FlatWorld.xyz);
	float lit = 1.0f - sh * 0.80f;

	// --- Compose (alpha blended: out = col*a + scene*(1-a)) ---
	// Real Fresnel curve, lifted: looking down you see INTO the water (teal body,
	// sand at the shore); toward the horizon it turns into a mirror.
	float grazing = 1.0f - saturate(dot(geoN, V));
	float g3 = grazing * grazing * grazing;
	float reflW = lerp(0.20f, 0.92f, g3) + fres * 0.15f;
	reflW = saturate(reflW) * lerp(0.35f, 1.0f, saturate(reflectOp));
	// See-through shallows: less mirror + less body right at the shore.
	// Shallows are glass: the sand (with its own sun sheen from terrain_ps) shows
	// through; mirror + body only build up with depth → no milky band at the shore.
	float shoreRamp = smoothstep(0.0f, 0.60f, depthAmt);
	reflW *= lerp(0.15f, 1.0f, shoreRamp);
	float absorb = lerp(0.04f, 0.70f, depthCurve);
	float alpha = reflW + (1.0f - reflW) * absorb;
	float3 premul = reflCol * reflW * lerp(1.0f, 0.78f, sh)
		+ bodyCol * (1.0f - reflW) * absorb * lit;
	float3 finalColor = premul / max(alpha, 1e-3f);
	finalColor = lerp(finalColor, float3(0.86f, 0.91f, 0.94f), foam);
	alpha = saturate(alpha + foam * 0.6f);

	float contrastSafe = clamp(contrast, 0.85f, 1.20f);
	finalColor = (finalColor - 0.5f) * contrastSafe + 0.5f;
	if (tintAmt > 0.01f)
		finalColor = lerp(finalColor, finalColor * float3(0.45f, 0.90f, 0.78f), tintAmt * 0.55f);

	float glintFog = 1.0f;
	if (vFogParams.w > 0.5f)
	{
		float start = vFogParams.x;
		float endDist = vFogParams.y;
		if (endDist < start) { float tmp = start; start = endDist; endDist = tmp; }
		if (endDist > start + 1.0f && distCam > start)
		{
			float tFog = saturate((distCam - start) / (endDist - start));
			finalColor = lerp(finalColor, saturate(vFogColor.rgb), tFog);
			alpha = lerp(alpha, 1.0f, tFog * 0.5f);
			glintFog = 1.0f - tFog;
		}
	}

	// Soft shoreline: fade the sheet to 0 over the last bit of depth so the mesh
	// edge never draws a dark contour on the sand (seen when the sun is behind).
	alpha *= smoothstep(0.0f, 0.50f, depthAmt);
	alpha = clamp(alpha, 0.0f, 0.92f);

	// Sun/skill light is ADDITIVE on top of the sheet, not scaled by its alpha.
	// Before, out = col*a + scene*(1-a) multiplied the glint by the (low) shallow
	// alpha: deep water had the sun, the shallow band right before the sand had
	// almost none → "one plane takes the sun, one does not" + a dull contour.
	{
		float3 gAdd = lightAdd * 0.75f * lerp(1.0f, 0.15f, sh) * smoothstep(0.0f, 0.30f, depthAmt) * glintFog;
		float gLum = saturate(dot(gAdd, float3(0.33f, 0.33f, 0.33f)));
		float a2 = saturate(alpha + gLum * (1.0f - alpha));
		finalColor = (finalColor * alpha + gAdd) / max(a2, 1e-3f);
		alpha = a2;
	}

	// Camera below the sheet only (not "near"): never switch look while
	// approaching from above — that read as a second water plane.
	{
		float waterZ = input.FlatWorld.z;
		if (vShadowParams.y > 1.0f)
			waterZ = vShadowParams.y;
		else if (vShadowParams.y < -1.0f)
			waterZ = -vShadowParams.y;
		float underAmt = saturate((waterZ - vCameraPos.z) / 20.0f);
		alpha = lerp(alpha, max(alpha, 0.90f), underAmt);
		finalColor = lerp(finalColor, float3(0.04f, 0.22f, 0.28f), underAmt * 0.55f);
	}
	return float4(saturate(finalColor), alpha);
}
