
cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;           // x = total time, y = delta, z = layer2 speed mult
	float4 vSunDirection;   // xyz = sun dir, w = intensity
};

cbuffer CBPerObject : register(b1)
{
	matrix matWorld;
	matrix matWorldViewProj;
	matrix matTexture0;
	matrix matTexture1;
	float4 vDiffuseColor;
	float4 vSkyTint;
	float4 vMaterialParams;   // w > 0.5 = use texture (clouds), else skybox gradient
	float4 vEmissiveColor;
	float4 vSpecularColor;
	float4 vPBRParams;
	float4 vRenderFlags;
	float4 vParticleColor;
	float4 vParticleParams;
};

cbuffer CBSkyGradient : register(b2)
{
	float4 skyColors[8];
	int    skyColorCount;
	int    skyUpperSegments;
	float2 skyPad;
};

// Same CB as sky_procedural — p1.w = skyMode (NOT vRenderFlags.x).
cbuffer CBClouds : register(b4)
{
	float4 vCloudP0;
	float4 vCloudP1;      // w = skyMode (0=standard, 1+=procedural themes)
	float4 vSkyTop;
	float4 vSkyHorizon;
	float4 vCloudTint;
	float4 vSun;
};

Texture2D    texDiffuse : register(t0);
SamplerState samLinear  : register(s0);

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

// Procedural noise for organic cloud distortion
float hash(float2 p)
{
	return frac(sin(dot(p, float2(127.1f, 311.7f))) * 43758.5453f);
}

float noise(float2 p)
{
	float2 i = floor(p);
	float2 f = frac(p);
	f = f * f * (3.0f - 2.0f * f);  // Smoothstep

	float a = hash(i);
	float b = hash(i + float2(1.0f, 0.0f));
	float c = hash(i + float2(0.0f, 1.0f));
	float d = hash(i + float2(1.0f, 1.0f));

	return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float fbm(float2 p)
{
	float value = 0.0f;
	float amplitude = 0.5f;
	for (int i = 0; i < 3; i++)
	{
		value += amplitude * noise(p);
		p *= 2.0f;
		amplitude *= 0.5f;
	}
	return value;
}

// Height: 0=zenith, 1=horizon — soft blend with fog (no hard blue wall).
float3 ApplySkyHorizonFog(float3 color, float height)
{
	if (vFogParams.w < 0.5f)
		return color;
	float h = saturate(height);
	float dens = max(vFogColor.a, 0.0f);
	float skyFog = smoothstep(0.88f, 0.999f, h) * 0.22f;
	skyFog = min(skyFog, 0.28f);
	return lerp(color, saturate(vFogColor.rgb), skyFog);
}

// =====================================================================
//  SKY-MODUS — procedural animated sky (Aurora / Sterne / Nightmare / Cosmos)
//  Selected by vRenderFlags.x: 0=Standard(unused here) 1=Aurora 2=Sterne
//  3=Nightmare 4=Cosmos. Drawn on the full-cover gradient dome.
// =====================================================================

float hash31(float3 p)
{
	p = frac(p * 0.1031f);
	p += dot(p, p.yzx + 33.33f);
	return frac((p.x + p.y) * p.z);
}

float3 hash33(float3 p)
{
	p = float3(dot(p, float3(127.1f, 311.7f, 74.7f)),
	           dot(p, float3(269.5f, 183.3f, 246.1f)),
	           dot(p, float3(113.5f, 271.9f, 124.6f)));
	return frac(sin(p) * 43758.5453123f);
}

// Value noise in 3D (for aurora ribbons / nebula)
float noise3(float3 p)
{
	float3 i = floor(p);
	float3 f = frac(p);
	f = f * f * (3.0f - 2.0f * f);
	float n000 = hash31(i + float3(0, 0, 0));
	float n100 = hash31(i + float3(1, 0, 0));
	float n010 = hash31(i + float3(0, 1, 0));
	float n110 = hash31(i + float3(1, 1, 0));
	float n001 = hash31(i + float3(0, 0, 1));
	float n101 = hash31(i + float3(1, 0, 1));
	float n011 = hash31(i + float3(0, 1, 1));
	float n111 = hash31(i + float3(1, 1, 1));
	float nx00 = lerp(n000, n100, f.x);
	float nx10 = lerp(n010, n110, f.x);
	float nx01 = lerp(n001, n101, f.x);
	float nx11 = lerp(n011, n111, f.x);
	float nxy0 = lerp(nx00, nx10, f.y);
	float nxy1 = lerp(nx01, nx11, f.y);
	return lerp(nxy0, nxy1, f.z);
}

float fbm3(float3 p)
{
	float v = 0.0f, a = 0.5f;
	[unroll] for (int i = 0; i < 5; ++i)
	{
		v += a * noise3(p);
		p *= 2.02f;
		a *= 0.5f;
	}
	return v;
}

// Cheaper 3-octave fbm for low-frequency / secondary terms (region masks, striations,
// color selectors) where the extra detail of the 5-octave version is not visible.
float fbm3_lite(float3 p)
{
	float v = 0.0f, a = 0.5f;
	[unroll] for (int i = 0; i < 3; ++i)
	{
		v += a * noise3(p);
		p *= 2.02f;
		a *= 0.5f;
	}
	return v;
}

// Rotate a direction slowly around the up (z) axis so the star dome drifts.
float3 RotateSkyDir(float3 dir, float ang)
{
	float c = cos(ang), s = sin(ang);
	return float3(dir.x * c - dir.y * s, dir.x * s + dir.y * c, dir.z);
}

// Small delicate stars with tight core, soft twinkle, and a 4-point sparkle on the
// brightest ones (like real sky). 'density' higher (0..1) = FEWER stars.
float3 StarField(float3 dir, float time, float density, float twinkleAmt)
{
	// Project onto a cube-face-ish grid for even distribution.
	float3 ad = abs(dir);
	float2 uv;
	if (ad.z >= ad.x && ad.z >= ad.y) uv = dir.xy / max(ad.z, 1e-3f);
	else if (ad.x >= ad.y)            uv = dir.yz / max(ad.x, 1e-3f);
	else                              uv = dir.xz / max(ad.y, 1e-3f);

	float scale = 130.0f;                              // smaller cells => small stars
	float2 gv = uv * scale;
	float2 cell = floor(gv);
	float3 stars = float3(0, 0, 0);

	[unroll] for (int oy = -1; oy <= 1; ++oy)
	[unroll] for (int ox = -1; ox <= 1; ++ox)
	{
		float2 c = cell + float2(ox, oy);
		float3 rnd = hash33(float3(c, 11.0f));
		if (rnd.z < density)
			continue;
		float2 sp = c + 0.5f + (rnd.xy - 0.5f) * 0.8f;
		float2 delta = gv - sp;
		float d2 = dot(delta, delta);
		float mag = pow(rnd.x, 2.5f);                  // more medium-bright dots
		float core = exp(-d2 * 140.0f);                // small crisp pinpoint (not a round blob)
		float twinkle = 0.6f + twinkleAmt * 0.4f * sin(time * (1.5f + 3.0f * rnd.y) + rnd.x * 6.2831f);
		float bright = mag * core * twinkle * 2.3f;    // brighter / clearer
		// tiny 4-point sparkle for the brightest small stars only
		float spikes = 0.0f;
		if (rnd.x > 0.85f)
		{
			float sx = exp(-delta.y * delta.y * 240.0f) * exp(-abs(delta.x) * 5.0f);
			float sy = exp(-delta.x * delta.x * 240.0f) * exp(-abs(delta.y) * 5.0f);
			spikes = (sx + sy) * mag * twinkle * 0.55f;
		}
		float3 tint = lerp(float3(0.85f, 0.90f, 1.0f), float3(1.0f, 0.97f, 0.90f), rnd.y);
		stars += tint * (bright + spikes);
	}
	return stars;
}

// A FEW large bright stars with long 4-point diffraction spikes (hero stars).
// 'keep' higher (0..1) = fewer stars. Spikes are rotated per-star so they never
// line up into a visible grid.
float3 BrightStars(float3 dir, float time, float keep)
{
	float3 ad = abs(dir);
	float2 uv;
	if (ad.z >= ad.x && ad.z >= ad.y) uv = dir.xy / max(ad.z, 1e-3f);
	else if (ad.x >= ad.y)            uv = dir.yz / max(ad.x, 1e-3f);
	else                              uv = dir.xz / max(ad.y, 1e-3f);

	float scale = 60.0f;
	float2 gv = uv * scale;
	float2 cell = floor(gv);
	float3 acc = float3(0, 0, 0);

	[unroll] for (int oy = -1; oy <= 1; ++oy)
	[unroll] for (int ox = -1; ox <= 1; ++ox)
	{
		float2 c = cell + float2(ox, oy);
		float3 rnd = hash33(float3(c, 23.0f));
		if (rnd.z < keep)
			continue;
		float2 sp = c + 0.5f + (rnd.xy - 0.5f) * 0.85f;
		float2 dl = gv - sp;
		float d2 = dot(dl, dl);
		// per-star rotation breaks any grid alignment of the crosses
		float ang = rnd.y * 6.2831f;
		float ca = cos(ang), sa = sin(ang);
		float2 rd = float2(dl.x * ca - dl.y * sa, dl.x * sa + dl.y * ca);
		float tw = 0.7f + 0.3f * sin(time * (1.0f + 2.0f * rnd.y) + rnd.x * 6.2831f);
		float core = exp(-d2 * 70.0f);                                        // small crisp core (not round blob)
		float sx = exp(-rd.y * rd.y * 130.0f) * exp(-abs(rd.x) * 2.2f);       // prominent spikes give the star shape
		float sy = exp(-rd.x * rd.x * 130.0f) * exp(-abs(rd.y) * 2.2f);
		float star = (core * 1.2f + (sx + sy) * 1.1f) * tw;                   // spikes dominate over the core
		float3 tint = lerp(float3(0.88f, 0.92f, 1.0f), float3(1.0f, 0.97f, 0.90f), rnd.y);
		acc += tint * star;
	}
	return acc;
}

// Flowing multi-color aurora curtains. SEAMLESS: driven by the 3D view direction
// (no atan2 => no vertical seam). useZones>0.5 => pink/violet/gold/green mix like a
// real aurora; else uses forceColor (e.g. blood red). 'strength' scales brightness.
float3 Aurora(float3 dir, float time, float strength, float useZones, float3 forceColor)
{
	float el = dir.z;                                  // 0 horizon .. 1 zenith
	float band = smoothstep(-0.05f, 0.25f, el) * (1.0f - smoothstep(0.80f, 1.10f, el));
	if (band <= 0.001f)
		return float3(0, 0, 0);

	// Seamless domain from the direction (no atan2). Two curtain sets mixed:
	// one HORIZONTAL and one DIAGONAL, so the aurora runs in both orientations.
	float2 wind = float2(0.045f, 0.02f) * time;        // slow smooth drift
	float t = time * 0.03f;
	float2 p = dir.xy;

	// Layer 1: HORIZONTAL curtains (high freq in elevation => bands run horizontally)
	float2 domH = p * 2.0f + wind;
	float n1 = fbm3(float3(domH, el * 4.0f + t));
	float n2 = fbm3_lite(float3(domH * 2.0f - wind * 0.7f, el * 3.5f - t * 1.3f)); // striae driver
	// Layer 2: DIAGONAL curtains (rotate 45° + anisotropic => long diagonal streaks)
	float2 pr2 = float2(p.x + p.y, p.y - p.x) * 0.7071f;
	float2 dom2 = float2(pr2.x * 4.5f, pr2.y * 1.3f) + wind * 1.2f;
	float n3 = fbm3_lite(float3(dom2, el * 1.9f + t * 0.8f));

	// Curtains: clearly visible, softer ribbons (lower cutoff => more coverage)
	float curtainH = pow(saturate(n1 * 1.7f - 0.28f), 1.35f);   // horizontal set
	float curtainD = pow(saturate(n3 * 1.7f - 0.30f), 1.5f);    // diagonal set
	// Orientation varies by REGION: some parts of the sky horizontal, others diagonal.
	float orient = saturate(fbm3_lite(float3(dir.xy * 0.45f, 8.0f)) * 1.7f);
	float curtain = lerp(curtainH, curtainD, smoothstep(0.35f, 0.65f, orient));
	// gentle striations (curtain streaks without breaking it into blobs)
	float striae = 0.78f + 0.22f * sin(n2 * 8.0f + el * 22.0f);
	curtain *= striae;
	// SOFT region variation: dims some zones a bit, never clears the sky fully.
	float region = 0.55f + 0.45f * smoothstep(0.25f, 0.75f, fbm3_lite(float3(dir.xy * 0.55f + wind * 0.3f, 3.0f)));
	curtain *= region;

	float3 col;
	if (useZones > 0.5f)
	{
		// Low-frequency selector paints large color regions across the sky.
		float sel = saturate(fbm3_lite(float3(dir.xy * 0.7f, 5.0f)) * 1.4f);
		float3 cPink   = float3(0.95f, 0.30f, 0.70f);
		float3 cViolet = float3(0.55f, 0.25f, 0.90f);
		float3 cGold   = float3(0.98f, 0.78f, 0.32f);
		float3 cGreen  = float3(0.25f, 0.85f, 0.55f);
		float s = sel * 3.0f;                           // 0..3
		if (s < 1.0f)      col = lerp(cPink, cViolet, s);
		else if (s < 2.0f) col = lerp(cViolet, cGold, s - 1.0f);
		else               col = lerp(cGold, cGreen, saturate(s - 2.0f));
	}
	else
	{
		col = forceColor * (0.7f + 0.5f * n2);
	}

	return col * curtain * band * strength;
}

float4 RenderProceduralSky(PS_INPUT input, int mode)
{
	float3 dir = normalize(input.WorldPos - vCameraPos.xyz);
	float h = saturate(dir.z);                 // 0 horizon .. 1 zenith
	float time = vTime.x;
	float rot = time * 0.006f;                  // slow celestial drift
	float3 rdir = RotateSkyDir(dir, rot);

	float3 col = float3(0, 0, 0);

	// STERNE — clear starry night, stars spread across the whole sky (no aurora gating)
	if (mode == 2)
	{
		float3 top = float3(0.010f, 0.015f, 0.05f);
		float3 hor = float3(0.03f, 0.04f, 0.10f);
		col = lerp(hor, top, h);
		float mw = fbm3_lite(float3(rdir * 3.0f + float3(0, 0, time * 0.01f)));
		float bandMask = exp(-pow((rdir.z - 0.12f) * 3.0f, 2.0f)) * 0.45f;
		col += float3(0.45f, 0.50f, 0.70f) * smoothstep(0.55f, 0.95f, mw) * bandMask;
		col += StarField(rdir, time, 0.90f, 1.0f);
		col += BrightStars(rdir, time, 0.982f) * 0.85f;
		col = ApplySkyHorizonFog(col, input.Height);
		return float4(saturate(col), 1.0f);
	}

	// --- Aurora modes (1 Aurora, 3 Nightmare, 4 Cosmos) ---
	float3 baseTop, baseHor;
	float3 auroraCol;
	float  nebAmt = 0.0f;
	float3 nebCol = float3(0, 0, 0);

	if (mode == 1)
	{
		baseTop = float3(0.02f, 0.03f, 0.09f);
		baseHor = float3(0.04f, 0.07f, 0.13f);
		auroraCol = Aurora(dir, time, 2.1f, 1.0f, float3(0.0f, 0.0f, 0.0f));   // multi-color
	}
	else if (mode == 3)
	{
		baseTop = float3(0.05f, 0.006f, 0.012f);
		baseHor = float3(0.13f, 0.01f, 0.02f);
		auroraCol = Aurora(dir, time, 2.1f, 0.0f, float3(0.95f, 0.10f, 0.12f)); // blood red
	}
	else // COSMOS
	{
		baseTop = float3(0.05f, 0.02f, 0.11f);
		baseHor = float3(0.12f, 0.05f, 0.18f);
		float n1 = fbm3(rdir * 2.2f + float3(0, 0, time * 0.02f));            // nebula shape (full)
		float n2 = fbm3_lite(rdir * 4.5f + float3(5.2f, 1.3f, time * 0.015f)); // color variation
		nebAmt = saturate(n1 * 1.4f - 0.22f);
		float3 nebViolet = float3(0.32f, 0.12f, 0.60f);
		float3 nebPink = float3(0.65f, 0.18f, 0.55f);
		nebCol = lerp(nebViolet, nebPink, saturate(n2 * 1.5f));
		auroraCol = Aurora(dir, time, 1.9f, 1.0f, float3(0.0f, 0.0f, 0.0f));    // multi-color
	}

	col = lerp(baseHor, baseTop, h);
	col += nebCol * nebAmt * 1.0f;
	col += auroraCol;

	float auroraLum = max(auroraCol.r, max(auroraCol.g, auroraCol.b));
	// Small white dots: bright across the WHOLE sky (high baseline).
	float smallMask = saturate(0.85f + auroraLum * 0.4f + nebAmt * 0.3f);
	// Big sparkle stars: kept rare, a bit denser where the aurora / nebula is.
	float bigMask   = saturate(0.35f + auroraLum * 1.2f + nebAmt * 0.8f);

	float3 tintStar = (mode == 3) ? float3(1.0f, 0.72f, 0.72f) : float3(1.0f, 1.0f, 1.0f);
	float3 smallStars = StarField(rdir, time, 0.84f, 1.0f);          // more dots (brightness inside)
	float3 bigStars   = BrightStars(rdir, time, 0.978f);             // rare, rotated spikes
	col += smallStars * smallMask * tintStar + bigStars * bigMask * tintStar;

	col = ApplySkyHorizonFog(col, input.Height);
	return float4(saturate(col), 1.0f);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	// Sky-Modus: procedural animated sky overrides the standard sky.
	// Mode lives in CBClouds.p1.w — vRenderFlags.x is CharacterShadowPass only.
	int skyMode = (int)(vCloudP1.w + 0.5f);
	if (skyMode > 0)
	{
		if (vMaterialParams.w >= 0.25f)
			discard;
		return RenderProceduralSky(input, skyMode);
	}

	// Skybox gradient mode — per-pixel gradient from constant buffer
	if (vMaterialParams.w < 0.25f)
	{
		float4 color = input.Color;
		if (skyColorCount > 1)
		{
			float t = saturate(input.Height) * (float)(skyColorCount - 1);
			int seg = min((int)t, skyColorCount - 2);
			float f = t - (float)seg;
			f = f * f * (3.0f - 2.0f * f); // smoothstep
			color = lerp(skyColors[seg], skyColors[seg + 1], f);
		}

		color.rgb = ApplySkyHorizonFog(color.rgb, input.Height);
		return color;
	}

	// Cube faces: DX9 D3DTOP_SELECTARG1 (texture only, opaque). Sky DDS often has a=0.
	if (vMaterialParams.w < 0.5f)
	{
		float4 texColor = texDiffuse.Sample(samLinear, input.TexCoord);
		// Only peel the hottest near-white sun CORE — do NOT darken bright sky/clouds.
		float maxc = max(texColor.r, max(texColor.g, texColor.b));
		float minc = min(texColor.r, min(texColor.g, texColor.b));
		float lum = dot(texColor.rgb, float3(0.30f, 0.55f, 0.15f));
		float chroma = maxc - minc;
		float kill = saturate((lum - 0.93f) / 0.07f) * saturate(1.0f - chroma * 10.0f);
		// Bright fill so the hole stays luminous (old 0.48 blue washed the sky dark).
		float3 skyFill = float3(0.78f, 0.88f, 1.00f);
		texColor.rgb = lerp(texColor.rgb, skyFill, kill * 0.70f);
		// Mild lift — DX9 SELECTARG1 felt brighter than raw DDS on DX11.
		texColor.rgb = saturate(texColor.rgb * 1.10f);
		texColor.rgb = ApplySkyHorizonFog(texColor.rgb, input.Height);
		return float4(texColor.rgb, 1.0f);
	}

	// Cloud layer: texture alpha + soft radial fade (hard square = cloud quad edges).
	if (vMaterialParams.w < 0.75f)
	{
		float4 texColor = texDiffuse.Sample(samLinear, input.TexCoord);
		float edgeDist = length(input.LocalPos.xy);
		float edgeFade = 1.0f - saturate((edgeDist - 0.50f) / 0.45f);
		edgeFade *= edgeFade;
		float a = saturate(texColor.a * input.Color.a) * edgeFade;
		float3 rgb = ApplySkyHorizonFog(texColor.rgb * input.Color.rgb * edgeFade, input.Height);
		return float4(rgb, a);
	}

	// === ENHANCED CLOUD RENDERING ===

	float time = vTime.x;
	float3 sunDir = normalize(vSunDirection.xyz);
	float sunIntensity = vSunDirection.w;

	// Noise-based UV distortion for organic movement
	float2 distortion = float2(
		fbm(input.TexCoord * 3.0f + time * 0.1f) - 0.5f,
		fbm(input.TexCoord * 3.0f + float2(5.2f, 1.3f) + time * 0.08f) - 0.5f
	) * 0.03f;

	// Sample primary cloud layer with distortion
	float2 uv1 = input.TexCoord + distortion;
	float4 cloud1 = texDiffuse.Sample(samLinear, uv1);

	// Sample secondary cloud layer (parallax depth effect)
	float2 uv2 = input.TexCoord2 + distortion * 0.7f;
	float4 cloud2 = texDiffuse.Sample(samLinear, uv2);

	// Blend two cloud layers for depth
	float4 clouds = cloud1 * 0.6f + cloud2 * 0.4f;

	float softAlpha = clouds.a;
	softAlpha = smoothstep(0.1f, 0.6f, softAlpha);  // Soften edges

	// === SUN-AWARE LIGHTING ===

	// Calculate view direction from cloud position
	float3 viewDir = normalize(input.WorldPos - vCameraPos.xyz);

	// Sun dot product for lighting
	float sunDot = dot(viewDir, sunDir);

	float rimLight = saturate(pow(saturate(sunDot + 0.3f), 3.0f));

	float sunHeight = saturate(sunDir.z);  // z is up
	float3 warmColor = float3(1.0f, 0.85f, 0.7f);   // Sunset orange
	float3 coolColor = float3(0.9f, 0.95f, 1.0f);   // Midday slight blue
	float3 sunTint = lerp(warmColor, coolColor, sunHeight);

	// Apply sun-based coloring
	float3 cloudColor = clouds.rgb * input.Color.rgb;

	// Add silver lining / sun glow on cloud edges
	float3 rimColor = sunTint * rimLight * sunIntensity * 0.5f;
	cloudColor += rimColor * softAlpha;

	float dist = length(input.WorldPos.xy) * 0.00001f;
	float3 atmosphereColor = float3(0.7f, 0.8f, 1.0f);
	cloudColor = lerp(cloudColor, cloudColor * atmosphereColor, saturate(dist));

	// Soft glow near sun on clouds (luminous, not a second disc).
	float sunProximity = saturate(pow(saturate(sunDot), 10.0f));
	cloudColor += sunTint * sunProximity * sunIntensity * 0.28f * softAlpha;

	// Radial fade (Chebyshev max(|x|,|y|) drew a hard square in the sky middle).
	float edgeDist = length(input.LocalPos.xy);
	float edgeFade = 1.0f - saturate((edgeDist - 0.50f) / 0.45f);
	edgeFade *= edgeFade;

	float cloudMask = smoothstep(0.0f, 0.1f, clouds.a);

	float4 finalColor;
	finalColor.rgb = ApplySkyHorizonFog(cloudColor * cloudMask * edgeFade, input.Height);
	finalColor.a = softAlpha * edgeFade * input.Color.a;

	return finalColor;
}
