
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

// Bound for SHADER_MESH_SKINNED_INST (enemy VS_INST). Solo skinned leaves this unbound
// (forceDiffuseOnlyMob reads as 0) — then vEmissiveColor.w / vPBRParams.w still gate.
cbuffer CBSkinnedInstMeta : register(b9)
{
	uint bonesPerPose;
	uint sharedSinglePose;
	uint forceDiffuseOnlyMob;
	uint _padInstMeta;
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
	float2 ShadowCoord : TEXCOORD4;
};


float4 ShadowOffsetPos(float3 worldPos, float3 N, matrix matCascade, float texelScale)
{
	float fScale = length(float3(matCascade._11, matCascade._21, matCascade._31));
	float fWorldTexel = 2.0f * texelScale / max(fScale, 0.000001f);
	return float4(worldPos + N * fWorldTexel * 1.5f, 1.0f);
}

float ShadowNoise(float2 p)
{
	return frac(52.9829189f * frac(dot(p, float2(0.06711056f, 0.00583715f))));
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

float SampleShadowPCF(Texture2D shadowMap, SamplerState samp,
                      float2 uv, float depth, float texelScale, float bias = 0.0035f, float radiusMul = 1.0f)
{
	if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		return 0.0f;
	if (depth < 0.0f || depth > 1.0f)
		return 0.0f;
	return 1.0f - CsmTent4Lit(shadowMap, uv, depth - bias, 0.5f * max(radiusMul, 0.40f));
}

// Calculate light contribution for a single light
float3 CalcLight(Light light, float3 worldPos, float3 normal)
{
	int lightType = (int)light.Position.w;

	float3 lightColor = light.Color.rgb;
	float colorMag = dot(lightColor, lightColor);
	// Sun/directional with empty RGB → classic white. Point/spot skill glow must
	// keep real RGB (black skill = 0,0,0) — never promote to white underfoot flood.
	if (lightType == LIGHT_DIRECTIONAL && colorMag < 0.01f)
		lightColor = float3(1.0f, 1.0f, 1.0f);
	else if (lightType != LIGHT_DIRECTIONAL && colorMag < 0.01f)
		return float3(0, 0, 0);
	lightColor *= max(light.Color.a, 1.0f);  // Apply intensity (minimum 1.0)

	float3 lightDir = float3(0, -1, 0);  // Default: light from above
	float attenuation = 1.0f;

	if (lightType == LIGHT_DIRECTIONAL)
	{
		// Directional light: use stored direction
		float3 dir = light.Direction.xyz;
		float dirLen = length(dir);
		if (dirLen > 0.001f)
			lightDir = dir / dirLen;
		if (lightDir.z > 0.0f)
			lightDir = -lightDir;
	}
	else if (lightType == LIGHT_POINT || lightType == LIGHT_SPOT)
	{
		// Point or Spot light: calculate direction from position
		float3 toLight = light.Position.xyz - worldPos;
		float distance = length(toLight);

		if (distance < 0.001f)
			distance = 0.001f;

		float range = max(light.Attenuation.w, 1.0f);
		float t = 1.0f - saturate(distance / range);
		// smoothstep² — soft fill, no hard disc on walls/armor
		float fade = t * t * (3.0f - 2.0f * t);
		fade *= fade;
		if (fade <= 0.001f)
			return float3(0, 0, 0);

		lightDir = toLight / distance;

		float denom = light.Attenuation.x + light.Attenuation.y * distance + light.Attenuation.z * distance * distance;
		float attenQ = (denom > 0.001f) ? saturate(1.0f / denom) : 0.0f;
		attenuation = fade * max(attenQ, fade * 0.35f);
		attenuation = min(attenuation, 1.0f);

		// Spot light cone
		if (lightType == LIGHT_SPOT)
		{
			float3 spotDir = light.Direction.xyz;
			float spotLen = length(spotDir);
			if (spotLen > 0.001f)
			{
				spotDir /= spotLen;
				float cosAngle = dot(-lightDir, spotDir);
				float spotFactor = saturate((cosAngle - 0.5f) * 2.0f);
				attenuation *= spotFactor;
			}
		}

		float NdotL = saturate(dot(normal, lightDir) * 0.50f + 0.50f);
		return lightColor * NdotL * attenuation * 0.50f;
	}
	else
	{
		float NdotL = saturate(dot(normal, float3(0, -1, 0)));
		return lightColor * max(NdotL, 0.5f);  // At least 50% brightness
	}

	float NdotL = saturate(dot(normal, -lightDir));
	float wrap = saturate(NdotL * 0.55f + 0.50f);
	return lightColor * wrap * 1.05f * attenuation;
}

float3 ApplySunSpecular(float3 N, float3 worldPos, float3 albedo)
{
	// Character path: keep weaker than buildings, but never kill sun on Low (slider=0).
	float slider = max(clamp(vShadowParams.w, 0.0f, 2.0f), 0.45f);

	float3 fromSun = vSunDirection.xyz;
	if (dot(fromSun, fromSun) < 1e-4f && lights[0].Direction.w > 0.5f)
		fromSun = lights[0].Direction.xyz;
	if (fromSun.z > 0.0f)
		fromSun = -fromSun;
	if (dot(fromSun, fromSun) < 1e-4f)
		fromSun = float3(0.48f, 0.30f, -0.82f);
	float3 L = normalize(-fromSun);
	float3 V = normalize(vCameraPos.xyz - worldPos);
	float NdotL = saturate(dot(N, L));
	if (NdotL < 0.08f)
		return float3(0, 0, 0);

	float sunGate = 0.75f;

	float luma = saturate(dot(albedo, float3(0.299f, 0.587f, 0.114f)));
	float roughness = lerp(0.22f, 0.78f, luma);
	float3 H = normalize(L + V);
	float3 R = reflect(-L, N);
	float blinn = pow(max(saturate(dot(N, H)), 1e-5f), lerp(120.0f, 40.0f, roughness)) * NdotL;
	float sunReflect = pow(max(saturate(dot(R, V)), 1e-5f), lerp(80.0f, 26.0f, roughness));
	float ray = (sunReflect * 0.75f + blinn * 0.35f) * sunGate;

	float3 sunCol = float3(1.00f, 0.95f, 0.78f);
	if (lights[0].Direction.w > 0.5f && dot(lights[0].Color.rgb, lights[0].Color.rgb) > 0.02f)
		sunCol = saturate(lights[0].Color.rgb * 0.35f + sunCol * 0.65f);
	float sunI = max(saturate(vSunDirection.w), 0.45f);
	float3 sheen = sunCol * ray * sunI * slider * 0.20f;
	sheen *= (0.35f + 0.65f * albedo);
	return sheen;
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
	float4 texColor = texDiffuse.Sample(samLinear, input.TexCoord);

	// Alpha test
	if (vMaterialParams.y > 0.5f && texColor.a < vMaterialParams.x)
		discard;

	float3 normal = normalize(input.WorldNorm);
	float specMagEarly = dot(vSpecularColor.rgb, vSpecularColor.rgb);

	// Same gate as mesh_ps ForceDiffuse — VS_INST enemies always set forceDiffuseOnlyMob.
	// MUST use flat constant like mesh_ps: soft NdotL wash turns every far pack the same tan.
	const bool forceDiffuseOnly = (forceDiffuseOnlyMob != 0)
		|| (vPBRParams.w < 0.0f)
		|| (vEmissiveColor.w < -0.5f);

	// PC/mount: sample CBLighting like buildings (SetCharacterDirLight + glow points).
	// ForceDiffuse pets/mobs: keep flat base (no brown→tan pack wash) but still receive
	// skill/dynamic point lights — previously skipped → glow only on walls/trees.
	float3 ambient = max(globalAmbient.rgb, float3(0.40f, 0.38f, 0.36f));
	ambient = min(ambient, float3(0.55f, 0.53f, 0.51f));
	float3 diffuse = float3(0, 0, 0);
	float3 glowSpill = float3(0, 0, 0);
	float3 lighting;

	if (forceDiffuseOnly)
	{
		// MUST match mesh_ps — 0.95 bleached snout/paw DDS into white wash.
		lighting = float3(0.82f, 0.80f, 0.78f);
	}
	else if (lights[0].Direction.w > 0.5f)
	{
		diffuse = CalcLight(lights[0], input.WorldPos, normal);
	}
	else if (dot(vSunDirection.xyz, vSunDirection.xyz) > 0.01f)
	{
		Light sun = lights[0];
		sun.Position.w = (float)LIGHT_DIRECTIONAL;
		sun.Direction = float4(vSunDirection.xyz, 1.0f);
		sun.Color = float4(1.0f, 0.95f, 0.85f, 1.0f);
		diffuse = CalcLight(sun, input.WorldPos, normal);
	}
	else
	{
		diffuse = float3(0.42f, 0.42f, 0.44f);
	}

	const int lightEndPS = min(_padLighting.x, MAX_LIGHTS); // CPU: last enabled + 1
	[loop] for (int gi = 1; gi < lightEndPS; ++gi)
	{
		if (lights[gi].Direction.w < 0.5f)
			continue;
		if (abs(lights[gi].Position.w - LIGHT_POINT) > 0.1f)
			continue;
		float3 toL = lights[gi].Position.xyz - input.WorldPos;
		float dist = length(toL);
		float range = max(lights[gi].Attenuation.w, 1.0f);
		float t = 1.0f - saturate(dist / range);
		float fade = t * t * (3.0f - 2.0f * t);
		fade *= fade;
		if (fade <= 0.001f)
			continue;
		float3 Ld = toL / max(dist, 1e-3f);
		float nd = saturate(dot(normal, Ld) * 0.50f + 0.50f);
		float3 col = lights[gi].Color.rgb;
		if (!forceDiffuseOnly)
			diffuse += col * fade * nd * 0.45f;
		// Slightly softer on flat fur so packs don't neon-tint the whole screen.
		glowSpill += col * fade * nd * (forceDiffuseOnly ? 0.28f : 0.35f);
	}

	if (!forceDiffuseOnly)
		lighting = saturate(ambient + diffuse);

	// Select uses slightly higher ambient — mild lift only (no blown whites)
	float introLift = 1.0f;
	if (globalAmbient.r > 1.4f)
		introLift = 1.12f;

	// Specular uses DDS alpha as SPEC MASK only. VS_INST PC/mount/hair must stay
	// opaque — tex.a as mesh opacity + leftover blend = glass horses/freza.
	// Cutouts still come from alpha-test discard above.
	float specMag = specMagEarly;
	float4 finalColor = float4(texColor.rgb * vDiffuseColor.rgb * lighting * introLift, 1.0f);
	finalColor.rgb += glowSpill;

	// Sphere specular tracks the camera — never on ForceDiffuseOnly mob fur.
	if (!forceDiffuseOnly && specMag > 0.0001f)
	{
		float specScale = vPBRParams.z;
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
				// Bias + soft 5-tap: sphere map e low-res → la zoom arata "minecraft"/foc
				float3 specTex = texSphere.SampleBias(samLinear, sphereUV, 1.35f).rgb;
				float2 dUV = float2(1.5f / 256.0f, 0.0f);
				specTex += texSphere.SampleBias(samLinear, sphereUV + dUV.xy, 1.35f).rgb;
				specTex += texSphere.SampleBias(samLinear, sphereUV - dUV.xy, 1.35f).rgb;
				specTex += texSphere.SampleBias(samLinear, sphereUV + dUV.yx, 1.35f).rgb;
				specTex += texSphere.SampleBias(samLinear, sphereUV - dUV.yx, 1.35f).rgb;
				specTex *= 0.2f;
				// Compress hotspot — match mesh_ps. Do NOT multiply by facing:
				// CS/VS_INST normals jitter after mount/dismount → facing made
				// sash/weapon chrome tremble ("trepideaza") every frame.
				specTex = pow(saturate(specTex), 1.65f);
				float peak = max(specTex.r, max(specTex.g, specTex.b));
				if (peak > 0.48f)
					specTex *= (0.48f + (peak - 0.48f) * 0.25f) / peak;
				finalColor.rgb += specTex * vSpecularColor.rgb * specMask * specScale * 0.86f;
				finalColor.rgb = saturate(finalColor.rgb);
			}
		}
	}
	// Do not add a camera-dependent fallback sheen to ordinary skinned
	// materials. It washes out mob textures as the view direction changes.
	// Materials with an authored specular map still use the branch above.
	finalColor.rgb = saturate(finalColor.rgb);

	// Environment CSM on skinned (trees/buildings shade the PC). Mid/Far/Big only —
	// Local self-shadow turned fur charcoal. Do NOT gate on vPBRParams.z:
	// LockPcMeshSpecular sets z=1.35 on the whole PC for sash chrome, which
	// previously disabled tree/building receive (PC stayed lit under canopy).
	if (!forceDiffuseOnly && vShadowParams.x > 0.0f && vTime.w < 0.5f)
	{
		float texelScale = (vShadowParams.z > 0.0f) ? vShadowParams.z : (1.0f / 4096.0f);
		float3 nrmWS = normalize(input.WorldNorm);
		float4 wp = float4(input.WorldPos + nrmWS * 0.55f, 1.0f);
		float opacity = saturate(vShadowParams.x / 120.0f);

		float4 spMid = mul(wp, matShadowMid);
		float2 uvM = spMid.xy / max(spMid.w, 1e-5f) * 0.5f + 0.5f; uvM.y = 1.0f - uvM.y;
		float fadeM = (uvM.x > 0.0f && uvM.x < 1.0f && uvM.y > 0.0f && uvM.y < 1.0f)
			? smoothstep(0.0f, 0.14f, 0.5f - max(abs(0.5f - uvM.x), abs(0.5f - uvM.y))) : 0.0f;

		float4 spFar = mul(wp, matShadowFar);
		float2 uvF = spFar.xy / max(spFar.w, 1e-5f) * 0.5f + 0.5f; uvF.y = 1.0f - uvF.y;
		float fadeF = (uvF.x > 0.0f && uvF.x < 1.0f && uvF.y > 0.0f && uvF.y < 1.0f)
			? smoothstep(0.0f, 0.14f, 0.5f - max(abs(0.5f - uvF.x), abs(0.5f - uvF.y))) : 0.0f;

		float4 spBig = mul(wp, matShadowBig);
		float2 uvB = spBig.xy / max(spBig.w, 1e-5f) * 0.5f + 0.5f; uvB.y = 1.0f - uvB.y;
		float fadeB = (uvB.x > 0.0f && uvB.x < 1.0f && uvB.y > 0.0f && uvB.y < 1.0f)
			? smoothstep(0.0f, 0.14f, 0.5f - max(abs(0.5f - uvB.x), abs(0.5f - uvB.y))) : 0.0f;

		// Lazy receive: Mid casters are a superset of Far/Big (props, trees, stones),
		// so Far/Big are only sampled where Mid does not fully cover the pixel.
		// 500 PCs on screen: 18 -> 6 compares per pixel inside Mid.
		float finalShadow = 0.0f;
		const float depthMid = spMid.z / max(spMid.w, 1e-5f);
		if (fadeM > 0.0f)
			finalShadow = max(finalShadow, SampleShadowPCF(texShadowMid, samShadow, uvM, depthMid, texelScale, 0.00018f, 1.00f) * fadeM);
		{
			const float depthFar = spFar.z / max(spFar.w, 1e-5f);
			if (fadeF > 0.0f)
				finalShadow = max(finalShadow, SampleShadowPCF(texShadowFar, samShadow, uvF, depthFar, texelScale, 0.00028f, 0.85f) * fadeF);
			if (!(fadeF >= 0.999f && depthFar > 0.0f && depthFar < 1.0f) && fadeB > 0.0f)
				finalShadow = max(finalShadow, SampleShadowPCF(texShadowBig, samShadow, uvB, spBig.z / max(spBig.w, 1e-5f), texelScale, 0.00045f, 0.75f) * fadeB * 0.70f);
		}

		float shade = saturate(finalShadow * opacity);
		finalColor.rgb *= lerp(1.0f, 0.38f, shade);
	}
	else if (vMaterialParams.w > 0.5f && vParticleParams.w > -6.5f) // legacy cookie: never on live actors
	{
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
				float3 blendedShadow = lerp(float3(1,1,1), shadowColor.rgb, edgeFade);
				finalColor.rgb *= blendedShadow;
			}
		}
	}

	// Height-based atmospheric fog
	finalColor.rgb = ApplyModernFog(finalColor.rgb, vFogParams, vFogColor, length(input.WorldPos.xyz - vCameraPos.xyz), input.WorldPos.z, vCameraPos.z);

	return finalColor;
}
