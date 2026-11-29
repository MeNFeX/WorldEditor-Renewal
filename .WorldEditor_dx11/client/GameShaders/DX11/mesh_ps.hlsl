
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
	float4 vShadowParams;     // x = opacity (0-120)
	float4 vCascadeSplits;    // x,y,z,w = view-space depth thresholds for cascades 0-3
	matrix matShadowBig;      // Cascade 3 (far)
	matrix matShadowLocal;    // Cascade 0 (near)
	matrix matShadowMid;      // Cascade 1
	matrix matShadowFar;      // Cascade 2
};

// Buildings: NEVER lazy C0-only. Lazy skipped Mid while C0 rim was empty →
// roofs went fully lit when the camera orbit moved UV across the seam.
#ifndef CSM_LAZY_RECEIVE
#define CSM_LAZY_RECEIVE 0 // original receive (all cascades) while the camera-dependent shadow loss is isolated
#endif
// 0=normal 1=no CSM shade (albedo+NdotL) 2=grayscale buildingShadow viz
#ifndef DEBUG_MESH_CSM_RECEIVE_MODE
#define DEBUG_MESH_CSM_RECEIVE_MODE 0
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
	float4 vMaterialParams;  // x = alphaRef, y = alphaTestEnabled, z = specularPower, w = twoTexBlend
	float4 vEmissiveColor;
	float4 vSpecularColor;
	float4 vPBRParams;
	float4 vRenderFlags;
	float4 vParticleColor;
	float4 vParticleParams;
};

struct Light
{
	float4 Position;        // xyz = position, w = type
	float4 Direction;       // xyz = direction, w = enabled
	float4 Color;           // rgb = color, a = intensity
	float4 Attenuation;     // x = constant, y = linear, z = quadratic, w = range
};

cbuffer CBLighting : register(b2)
{
	Light lights[MAX_LIGHTS];
	float4 globalAmbient;
	int numActiveLights;
	int3 _padLighting;
};

Texture2D    texDiffuse     : register(t0);
Texture2D    texDiffuse1    : register(t1);
Texture2D    texShadowBig   : register(t2);  // Cascade 3 (far)
Texture2D    texShadowLocal : register(t3);  // Cascade 0 (near)
Texture2D    texShadowMid   : register(t4);  // Cascade 1
Texture2D    texShadowFar   : register(t5);
Texture2D    texSphere      : register(t6);  // sphere map (moved off t1 so shadows cannot evict it)  // Cascade 2
SamplerState samLinear   : register(s0);
SamplerState samShadow   : register(s1);
SamplerComparisonState samShadowCmp : register(s2);   // hardware PCF

struct PS_INPUT
{
	float4 Position   : SV_POSITION;
	float3 WorldPos   : TEXCOORD0;
	float3 WorldNorm  : TEXCOORD1;
	float2 TexCoord   : TEXCOORD2;
	float  FogFactor  : TEXCOORD3;
	float2 ShadowCoord : TEXCOORD4;  // Shadow/projected texture coordinates
};


// PCF shadow sampling — Vogel disk (softer, less grain than grid)
float4 ShadowOffsetPos(float3 worldPos, float3 N, matrix matCascade, float texelScale)
{
	float fScale = length(float3(matCascade._11, matCascade._21, matCascade._31));
	float fWorldTexel = 2.0f * texelScale / max(fScale, 0.000001f);
	// Cap world bias — Mid/Far ortho made fWorldTexel*2.25 ≈ 8–15u. Approaching a
	// wall pushed the sample out of contact → fully lit GR2 buildings (classic
	// "umbre dispar când te apropii" on many Metin2 DX11 clients).
	float offset = min(fWorldTexel * 1.10f, 1.10f);
	return float4(worldPos + N * offset, 1.0f);
}

// Soft rim — hard UV reject made roof→wall contact blink fully lit on orbit.
float MeshCascadeBorderFade(float4 sp)
{
	float2 uv = sp.xy / max(sp.w, 1e-5f) * 0.5f + 0.5f;
	uv.y = 1.0f - uv.y;
	if (uv.x <= 0.0f || uv.x >= 1.0f || uv.y <= 0.0f || uv.y >= 1.0f)
		return 0.0f;
	float edge = min(min(uv.x, 1.0f - uv.x), min(uv.y, 1.0f - uv.y));
	return smoothstep(0.0f, 0.16f, edge);
}

// 9-tap Vogel disk — match terrain_ps (circular soft edge, no square PCF corners).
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

float ReceiveBuildingShadow(float3 worldPos, float3 N, float texelScale)
{
	// Match terrain_ps::ComputeCascadeShadow for flat decks (bridges/roofs).
	// Vertex normals on mirrored GR2 halves bent Mid samples → L/R brightness seam
	// + ink tree shadows (mesh Mid bias was 0.00022 vs terrain 0.00048).
	float3 Nn = normalize(N);
	float upW = saturate(Nn.z);
	const bool bFlatDeck = (upW >= 0.55f);

	float4 wp;
	if (bFlatDeck)
	{
		wp = float4(worldPos + float3(0.0f, 0.0f, 0.12f), 1.0f);
	}
	else
	{
		float3 Nuse = normalize(lerp(Nn, float3(0.0f, 0.0f, 1.0f), upW));
		wp = ShadowOffsetPos(worldPos, Nuse, matShadowMid, texelScale);
	}

	// Same biases / kernels as terrain_ps.
	const float b0 = 0.00070f;
	const float b1 = 0.00048f;
	const float b2 = 0.00052f;
	const float b3 = 0.00058f;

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
		localSh = SampleMeshCascadeHard(texShadowLocal, spL, b0) * fadeL;
	if (fadeM > 0.0f)
		envSh = max(envSh, SampleMeshCascade(texShadowMid, spM, texelScale, b1, 1.45f) * fadeM);
#if CSM_LAZY_RECEIVE
	// Mid + Far always (Mid is NOT a full caster superset: props that only cast
	// in Far vanished up close). Big only where Far does not fully cover.
	{
		if (!CsmFarIsMid() && fadeF > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowFar, spF, texelScale, b2, 1.35f) * fadeF);
		const float depthF = spF.z / max(spF.w, 1e-5f);
		if (!(fadeF >= 0.999f && depthF > 0.0f && depthF < 1.0f) && fadeB > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowBig, spB, texelScale, b3, 1.25f) * fadeB);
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
			envSh = max(envSh, SampleMeshCascade(texShadowFar, spF, texelScale, b2, 1.35f) * fadeF);
		if (!bMidCovers && !bFarCovers && fadeB > 0.0f)
			envSh = max(envSh, SampleMeshCascade(texShadowBig, spB, texelScale, b3, 1.25f) * fadeB);
	}
#endif

	// Flat decks: Mid trees slightly softer than terrain's already-baked opacity path
	// (mesh albedo sits brighter → same sh looked more opaque).
	if (bFlatDeck)
		envSh *= 0.88f;

	return max(envSh, localSh);
}

float ShadowNoise(float2 p)
{
	return frac(52.9829189f * frac(dot(p, float2(0.06711056f, 0.00583715f))));
}

float SampleShadowPCF(Texture2D shadowMap, SamplerState samp,
                      float2 uv, float depth, float texelScale, float bias = 0.0035f, float radiusMul = 1.0f)
{
	// Tight 3x3 — large kernels made wood/building contact look like soft blobs.
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	// Clamp depth — early-out on >1 lit elevated decks (bridges) to full sun.
	depth = saturate(depth);
	const float d = depth - bias;
	float ts = max(texelScale, 1e-7f) * 0.75f * max(radiusMul, 0.50f);
	float lit = 0.0f;
	[unroll] for (int oy = -1; oy <= 1; ++oy)
		[unroll] for (int ox = -1; ox <= 1; ++ox)
			lit += shadowMap.SampleCmpLevelZero(samShadowCmp, uv + float2((float)ox, (float)oy) * ts, d);
	return 1.0f - (lit / 9.0f);
}

// Calculate attenuation for point/spot lights
float CalcAttenuation(float distance, float4 atten)
{
	if (distance > atten.w) return 0.0f;
	return 1.0f / (atten.x + atten.y * distance + atten.z * distance * distance);
}

// Calculate directional light contribution
float3 CalcDirectionalLight(Light light, float3 normal)
{
	float3 lightDir = light.Direction.xyz;
	float dirLen = length(lightDir);
	if (dirLen < 0.001f)
		return float3(0, 0, 0);

	lightDir /= dirLen;
	if (lightDir.z > 0.0f)
		lightDir = -lightDir;
	float NdotL = saturate(dot(normal, -lightDir));

	float3 lightColor = light.Color.rgb;
	float colorMag = dot(lightColor, lightColor);
	if (colorMag < 0.01f)
		lightColor = float3(1.0f, 1.0f, 1.0f);
	lightColor *= max(light.Color.a, 1.0f);

	// Tighter wrap — 0.32 fill washed stone/roof albedo vs terrain.
	float wrap = saturate(NdotL * 0.85f + 0.18f);
	// Live actors: same soft wrap as mesh_skinned_ps (VS_INST packs) - the
	// building wrap left the shadow side of near horses/PCs almost black.
	if (vParticleParams.w <= -6.5f)
		return lightColor * saturate(NdotL * 0.55f + 0.50f) * 1.05f;
	return lightColor * wrap * 1.00f;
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

float3 ApplyModernFog(float3 color, float4 fogParams, float4 fogColor, float dist)
{
	return ApplyModernFog(color, fogParams, fogColor, dist, 0.0f, 0.0f);
}

#include "building_surface.hlsli"

float4 main(PS_INPUT input) : SV_TARGET
{
	if (vRenderFlags.w > 0.5f)
	{
		if (vMaterialParams.y > 0.5f)
		{
			float a = texDiffuse.Sample(samLinear, input.TexCoord).a;
			if (a < vMaterialParams.x)
				discard;
		}
		return float4(1.0f, 1.0f, 1.0f, 1.0f);
	}

	// Clip pier undersides / posts near water — bias kills "legs reflecting up"
	if (vShadowParams.y > 1.0f)
		clip(input.WorldPos.z - (vShadowParams.y + 6.0f));
	// Authored UVs only — world-XY planar remap ate armor/weapon/roof atlases
	// (alpha holes + noise). Yurt flicker is coplanar double-draw, not UV.
	float4 texColor = texDiffuse.Sample(samLinear, input.TexCoord);

	// Alpha test
	if (vMaterialParams.y > 0.5f && texColor.a < vMaterialParams.x)
		discard;

	// Calculate lighting
	float3 normal = normalize(input.WorldNorm);
	BuildingSurface building = ReadBuilding(input.TexCoord, input.WorldPos, normal);
	// Match terrain amb band — old 0.42 floor bleached GR2 roofs/bridge decks.
	float3 ambient = saturate(globalAmbient.rgb);
	ambient = max(ambient, float3(0.16f, 0.17f, 0.18f));
	ambient = min(ambient, float3(0.38f, 0.39f, 0.40f));
	// Live actors (solo CS path: near horses/PCs/pets) MUST use the same ambient
	// band as mesh_skinned_ps (VS_INST packs). The building band above made every
	// actor go dark the moment it switched pack -> solo near the camera.
	if (vParticleParams.w <= -6.5f)
		ambient = clamp(max(globalAmbient.rgb, float3(0.40f, 0.38f, 0.36f)), float3(0.0f, 0.0f, 0.0f), float3(0.55f, 0.53f, 0.51f));
	// CS-deformed enemies use THIS shader (mesh_ps), not mesh_skinned_ps.
	// vPBRParams.w is stomped by terrain — also honor durable vEmissiveColor.w.
	const bool forceDiffuseOnly = (vPBRParams.w < 0.0f) || (vEmissiveColor.w < -0.5f);

	float3 diffuse = float3(0, 0, 0);
	float3 glowSpill = float3(0, 0, 0);
	float3 lighting = 0;

	if (forceDiffuseOnly)
	{
		// MUST match mesh_skinned_ps — path switch on death/approach was brown→black.
		// Pure constant: no NdotL, no ambient variance, no cascade.
		// ~0.80 (not 0.95): 0.95 bleached light DDS texels (snout/paws) into white.
		lighting = float3(0.82f, 0.80f, 0.78f);
	}
	else if (building.classicLighting)
	{
		ambient = saturate(globalAmbient.rgb);
	}
	else if (lights[0].Direction.w > 0.5f)
	{
		diffuse = CalcDirectionalLight(lights[0], normal);
	}
	else if (dot(vSunDirection.xyz, vSunDirection.xyz) > 0.01f)
	{
		Light sun = lights[0];
		sun.Direction = float4(vSunDirection.xyz, 1.0f);
		sun.Color = float4(1.0f, 0.95f, 0.85f, 1.0f);
		diffuse = CalcDirectionalLight(sun, normal);
	}
	else
	{
		diffuse = float3(0.42f, 0.42f, 0.44f);
	}

	diffuse *= building.active ? buildingB.z : 1.0f;
	// Skill/dynamic point lights — buildings always; ForceDiffuse CS-mobs get spill only
	// (flat base kept). Matches mesh_skinned_ps so chars/pets/mobs catch glow too.
	const int lightEndPS = min(_padLighting.x, MAX_LIGHTS); // CPU: last enabled + 1
	[loop] for (int li = 1; li < lightEndPS; ++li)
	{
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
		float nd = saturate(dot(normal, Ld) * 0.70f + 0.30f);
		float3 col = lights[li].Color.rgb;
		if (!forceDiffuseOnly)
			diffuse += col * fade * nd * 0.45f;
		glowSpill += col * fade * nd * (forceDiffuseOnly ? 0.28f : 0.32f);
	}
	if (!forceDiffuseOnly)
	{
		float3 irradiance = BuildingBaseFill(building) + ambient * building.ao * (building.active && !building.classicLighting ? buildingB.w : 1.0f) + diffuse;
		lighting = building.active ? irradiance : saturate(irradiance);
	}

	// Specular materials reuse DDS alpha as spec mask, not opacity.
	// Always opaque alpha — blend leftovers + tex.a made freza/face/sash glass.
	// Cutouts still use alpha-test discard above.
	float specMag = dot(vSpecularColor.rgb, vSpecularColor.rgb);
	float4 finalColor = float4(texColor.rgb * vDiffuseColor.rgb * lighting, 1.0f);

	// LockPcMeshSpecular sets z>=1 on the whole PC for sash chrome — still receive
	// Mid/Far tree/building shadows. Local only when z<1 (sash fleas from C0).
	float buildingShadow = 0.0f;
#if DEBUG_MESH_CSM_RECEIVE_MODE == 1
	// Test 4.5 — disable CSM sampling; keep albedo + direct lighting.
	buildingShadow = 0.0f;
#else
	if (!forceDiffuseOnly && vShadowParams.x > 0.0f && vTime.w < 0.5f)
	{
		float texelScale = (vShadowParams.z > 0.0f) ? vShadowParams.z : (1.0f / 2048.0f);
		float3 nrmWS = normalize(input.WorldNorm);
		buildingShadow = ReceiveBuildingShadow(input.WorldPos, nrmWS, texelScale);
		if (vPBRParams.z >= 1.0f)
		{
			// Strip Local — Mid/Far/Big only (same biases as terrain).
			float4 wp = float4(input.WorldPos + float3(0, 0, 0.12f), 1.0f);
			float sh = 0.0f;
			float4 sp1 = mul(wp, matShadowMid);
			float f1 = MeshCascadeBorderFade(sp1);
			if (f1 > 0.0f)
				sh = max(sh, SampleMeshCascade(texShadowMid, sp1, texelScale, 0.00048f, 1.25f) * f1);
			const float d1 = sp1.z / max(sp1.w, 1e-5f);
			const bool bMidCovers1 = (f1 >= 0.999f) && d1 > 0.0f && d1 < 1.0f;
			float f2 = 0.0f;
			float d2 = -1.0f;
			if (!bMidCovers1 && !CsmFarIsMid())
			{
				float4 sp2 = mul(wp, matShadowFar);
				f2 = MeshCascadeBorderFade(sp2);
				d2 = sp2.z / max(sp2.w, 1e-5f);
				if (f2 > 0.0f)
					sh = max(sh, SampleMeshCascade(texShadowFar, sp2, texelScale, 0.00052f, 1.15f) * f2);
			}
			if (!bMidCovers1 && !((f2 >= 0.999f) && d2 > 0.0f && d2 < 1.0f))
			{
				float4 sp3 = mul(wp, matShadowBig);
				float f3 = MeshCascadeBorderFade(sp3);
				if (f3 > 0.0f)
					sh = max(sh, SampleMeshCascade(texShadowBig, sp3, texelScale, 0.00058f, 1.05f) * f3);
			}
			buildingShadow = sh;
		}
	}
#endif
#if DEBUG_MESH_CSM_RECEIVE_MODE == 2
	{
		float g = saturate(buildingShadow);
		return float4(g, g, g, 1.0f);
	}
#endif
	float shadowGain = building.active ? buildingC.x : 1.0f;
	float specGate = 1.0f - saturate(buildingShadow * shadowGain * 0.92f);

	// Sphere-map is view-dependent. Kill on flat decks AND vertical walls —
	// walls used to get full sheen (roofGate=1 at upFace=0) → bridge-side "bulb".
	float upNSpec = saturate(normal.z);
	float roofGate = (1.0f - saturate((upNSpec - 0.35f) / 0.50f)) * saturate(upNSpec / 0.28f);
	// Sash/weapon tune is >= 1. Roof gate is for buildings. From above, gold
	// normals point up and the arch stayed flat in-game while select (angled) shone.
	if (vPBRParams.z >= 1.0f)
		roofGate = 1.0f;
	// Live actors (solo near horse/PC/pet): match the VS_INST pack exactly -
	// packs run LockPcMeshSpecular (z=1.35, no roof gate). Without this the
	// same horse lost its chrome (looked like another texture) up close.
	const bool bActorSpec = (vParticleParams.w <= -6.5f);
	if (bActorSpec)
		roofGate = 1.0f;
	if (!forceDiffuseOnly && !building.active && specMag > 0.0001f && roofGate > 0.05f && specGate > 0.05f)
	{
		float specScale = vPBRParams.z;
		if (bActorSpec && specScale < 1.0f)
			specScale = 1.35f;
		if (specScale > 0.0001f)
		{
			float specMask = texColor.a;
			if (specMask > 0.004f)
			{
				float3 V = normalize(vCameraPos.xyz - input.WorldPos);
				float3 R = reflect(-V, normal);
				float3 viewR = mul(R, (float3x3)matView);
				float m = 2.0f * sqrt(viewR.x * viewR.x + viewR.y * viewR.y + (viewR.z + 1.0f) * (viewR.z + 1.0f));
				m = max(m, 0.001f);
				float2 sphereUV = float2(viewR.x / m + 0.5f, viewR.y / m + 0.5f);
				sphereUV += frac(float2(vPBRParams.x, vPBRParams.y));
				float3 specTex = texSphere.SampleBias(samLinear, sphereUV, 1.25f).rgb;
				specTex = pow(saturate(specTex), 1.65f);
				float peak = max(specTex.r, max(specTex.g, specTex.b));
				if (peak > 0.48f)
					specTex *= (0.48f + (peak - 0.48f) * 0.25f) / peak;
				finalColor.rgb += specTex * vSpecularColor.rgb * specMask * specScale * 0.86f * roofGate * specGate;
				finalColor.rgb = saturate(finalColor.rgb);
			}
		}
	}

	if (!forceDiffuseOnly)
		finalColor.rgb += (building.active ? BuildingHighlight(building, normal, input.WorldPos, texColor.rgb) : ApplySunSpecular(normal, input.WorldPos, texColor.rgb)) * specGate;
	// Dynamic/skill glow on ForceDiffuse CS-mobs too (flat base untouched above).
	finalColor.rgb += glowSpill;
	finalColor.rgb = saturate(finalColor.rgb);

	// Match terrain contact darkness on bridge decks. Old clamp 0.45–0.65 +
	// floor 0.36 left GR2 shadows pale next to terrain Local hard shadows.
	// Same opacity band + sunVis as terrain_ps — bridge tree shadows were ink-black
	// (mesh floor 0.16 + opacity≥0.70) while terrain stayed soft (0.55–0.78, *0.82).
	if (!forceDiffuseOnly && buildingShadow > 0.0f)
	{
		float opacity = saturate(vShadowParams.x / 120.0f);
		opacity = clamp(opacity, 0.55f, 0.78f);
		float shade = saturate(buildingShadow * opacity * shadowGain);
		float sunVis = (1.0f - shade * 0.82f);
		finalColor.rgb *= sunVis;
	}
	else if (vMaterialParams.w > 0.5f && vParticleParams.w > -6.5f) // legacy cookie: never on live actors
	{
		// Legacy projected cookie path
		float2 shadowUV = input.ShadowCoord;
		if (shadowUV.x >= 0.0f && shadowUV.x <= 1.0f &&
		    shadowUV.y >= 0.0f && shadowUV.y <= 1.0f)
		{
			float fadeMargin = 0.1f;
			float edgeFade = saturate(shadowUV.x / fadeMargin)
			               * saturate((1.0f - shadowUV.x) / fadeMargin)
			               * saturate(shadowUV.y / fadeMargin)
			               * saturate((1.0f - shadowUV.y) / fadeMargin);

			float4 shadowColor = texDiffuse1.Sample(samShadow, shadowUV);
			float shadowLum = max(shadowColor.r, max(shadowColor.g, shadowColor.b));
			if (shadowLum > 0.1f)
			{
				float3 blendedShadow = lerp(float3(1,1,1), shadowColor.rgb, saturate(edgeFade * shadowGain));
				finalColor.rgb *= blendedShadow;
			}
		}
	}

	// Height-based atmospheric fog
	finalColor.rgb = ApplyModernFog(finalColor.rgb, vFogParams, vFogColor, length(input.WorldPos.xyz - vCameraPos.xyz), input.WorldPos.z, vCameraPos.z);

	return finalColor;
}
