// =====================================================================
//  sky_procedural_ps — dedicated NORMAL procedural day sky.
//  Blue gradient + drifting procedural clouds + sun glow/disc + sunset tint.
//  No fantasy theme. Uses the standard sky VS (sky_vs.hlsl) output.
// =====================================================================

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;           // x = total time
	float4 vSunDirection;   // xyz = sun dir, w = intensity
};

// Live cloud/sky controls from the GM "Clouds Control" panel (dedicated CB, slot b4).
cbuffer CBClouds : register(b4)
{
	float4 vCloudP0;      // x=size, y=coverage, z=softness, w=speed
	float4 vCloudP1;      // x=shadow, y=windAngle(rad), z=sunGlow, w=skyMode
	float4 vSkyTop;       // zenith colour rgb
	float4 vSkyHorizon;   // horizon colour rgb
	float4 vCloudTint;    // cloud tint rgb
	float4 vSun;          // x=azimuth(rad), y=elevation(rad), z=tightness, w=godRaysOn
};

struct PS_INPUT
{
	float4 Position  : SV_POSITION;
	float4 Color     : COLOR0;
	float2 TexCoord  : TEXCOORD0;
	float2 TexCoord2 : TEXCOORD1;
	float3 WorldPos  : TEXCOORD2;
	float2 ScreenPos : TEXCOORD3;
	float  Height    : TEXCOORD4;
	float2 LocalPos  : TEXCOORD5;
};

float hash(float2 p)
{
	return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.5453f);
}

float noise(float2 p)
{
	float2 i = floor(p);
	float2 f = frac(p);
	f = f * f * (3.0f - 2.0f * f);
	float a = hash(i);
	float b = hash(i + float2(1.0f, 0.0f));
	float c = hash(i + float2(0.0f, 1.0f));
	float d = hash(i + float2(1.0f, 1.0f));
	return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float fbm(float2 p)
{
	float v = 0.0f, a = 0.5f;
	[unroll] for (int i = 0; i < 5; ++i)
	{
		v += a * noise(p);
		p *= 2.02f;
		a *= 0.5f;
	}
	return v;
}

// Billow fractal: rounded, bulbous "cauliflower" shapes — much closer to real
// cumulus puffs than plain value-noise fbm (which looks wispy).
float fbmBillow(float2 p)
{
	float v = 0.0f, a = 0.5f;
	[unroll] for (int i = 0; i < 5; ++i)
	{
		float n = abs(noise(p) * 2.0f - 1.0f);   // valleys -> puffs
		v += a * n;
		p *= 2.02f;
		a *= 0.5f;
	}
	return v;
}

float3 ApplySkyHorizonFog(float3 color, float height)
{
	if (vFogParams.w < 0.5f)
		return color;
	float h = saturate(height);
	float skyFog = smoothstep(0.88f, 0.999f, h) * 0.22f;
	skyFog = min(skyFog, 0.28f);
	return lerp(color, saturate(vFogColor.rgb), skyFog);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float3 dir = normalize(input.WorldPos - vCameraPos.xyz);
	float h = saturate(dir.z);                 // 0 horizon .. 1 zenith
	float time = vTime.x;

	// Procedural sky uses its OWN sun (from the panel: azimuth + elevation), so the glow
	// is always placed where you want it — never stuck below the horizon like the map sun.
	float sunAz = vSun.x, sunEl = vSun.y;
	float sunTight = vSun.z > 0.001f ? vSun.z : 8.0f;      // higher => smaller/tighter sun
	float3 toSun;
	if (abs(sunEl) > 0.0001f || abs(sunAz) > 0.0001f)
		toSun = float3(cos(sunEl) * cos(sunAz), cos(sunEl) * sin(sunAz), sin(sunEl));
	else
		toSun = normalize(vSunDirection.xyz + float3(0.0f, 0.0f, 1e-4f));
	toSun = normalize(toSun);
	float sunDot = saturate(dot(dir, toSun));
	float sunHeight = saturate(toSun.z);       // 1 = noon, 0 = sun at horizon

	// ---- live controls (fall back to defaults when CB is unset / all-zero) ----
	float3 skyTop = (dot(vSkyTop.rgb, vSkyTop.rgb) > 1e-5f) ? vSkyTop.rgb : float3(0.28f, 0.50f, 0.84f);
	float3 skyHor = (dot(vSkyHorizon.rgb, vSkyHorizon.rgb) > 1e-5f) ? vSkyHorizon.rgb : float3(0.66f, 0.80f, 0.94f);
	float3 cloudTint = (dot(vCloudTint.rgb, vCloudTint.rgb) > 1e-5f) ? vCloudTint.rgb : float3(1.0f, 1.0f, 1.0f);
	float CLOUD_SIZE     = vCloudP0.x > 0.001f ? vCloudP0.x : 1.00f;
	float CLOUD_COVERAGE = vCloudP0.y > 0.001f ? vCloudP0.y : 0.45f;
	float CLOUD_SOFT     = vCloudP0.z > 0.001f ? vCloudP0.z : 0.18f;
	float CLOUD_SPEED    = vCloudP0.w > 0.001f ? vCloudP0.w : 1.00f;
	float CLOUD_SHADOW   = vCloudP1.x > 0.001f ? vCloudP1.x : 4.00f;
	float CLOUD_WINDANG  = vCloudP1.y;                                  // radians
	float SUN_GLOW       = vCloudP1.z > 0.001f ? vCloudP1.z : 0.18f;

	// Sky gradient (top<->horizon colours from the panel)
	float3 sky = lerp(skyHor, skyTop, saturate(pow(h, 0.55f)));

	// Sun glow (soft halo sized by 'tightness') + a small bright disc at the sun position
	float3 sunCol = lerp(float3(1.0f, 0.82f, 0.76f), float3(1.0f, 0.98f, 0.94f), sunHeight);
	sky += sunCol * pow(sunDot, sunTight) * SUN_GLOW;
	sky += sunCol * smoothstep(0.9975f, 0.9996f, sunDot);   // sun disc

	// Rounded, visible clouds with 3D form (billow noise + self-shadow lighting).
	if (dir.z > 0.02f)
	{
		// Wind blows along the chosen direction angle. Base rate large enough that the
		// drift (and thus Speed / Direction) is clearly visible even at Speed = 1.
		float2 windDir = float2(cos(CLOUD_WINDANG), sin(CLOUD_WINDANG));
		float2 wind = windDir * (0.10f * time * CLOUD_SPEED);
		float2 cuv = dir.xy / (dir.z * 0.5f + 0.60f) * CLOUD_SIZE + wind;

		float2 wcl = float2(fbm(cuv * 0.7f), fbm(cuv * 0.7f + 5.2f));
		float fMain = fbmBillow(cuv * 1.1f + wcl * 0.30f);
		float fDet  = fbmBillow(cuv * 3.2f + wind);
		float f = fMain * 0.82f + fDet * 0.18f;             // fine detail on the edges

		// Coverage => threshold; wider band = softer edge.
		float thr = lerp(0.62f, 0.24f, saturate(CLOUD_COVERAGE));
		float density = smoothstep(thr, thr + CLOUD_SOFT + 0.06f, f);
		density *= smoothstep(0.02f, 0.13f, dir.z);          // fade at the horizon line

		// 3D form via fake self-shadow toward the sun (bright tops, soft cool base).
		float lit = fbmBillow(cuv * 1.1f + wcl * 0.30f + toSun.xy * 0.14f);
		float lightFac = saturate((fMain - lit) * CLOUD_SHADOW + 0.60f);
		float3 shadowCol = float3(0.62f, 0.66f, 0.80f) * cloudTint; // cool shaded base
		float3 lightColC = float3(1.0f, 0.99f, 0.99f) * cloudTint;  // bright top
		float3 cloudCol = lerp(shadowCol, lightColC, lightFac);
		cloudCol = lerp(cloudCol, float3(1.0f, 0.90f, 0.86f), pow(sunDot, 3.0f) * 0.25f); // warm near sun

		sky = lerp(sky, cloudCol, density);
	}

	sky = ApplySkyHorizonFog(sky, input.Height);
	return float4(saturate(sky), 1.0f);
}
