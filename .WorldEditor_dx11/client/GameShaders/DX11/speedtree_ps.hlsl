
cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
	float4 vShadowParams; // w = Specular Light Intensity 0..2
};

cbuffer CBPerObject : register(b1)
{
	matrix matWorld;
	matrix matWorldViewProj;
	matrix matTexture0;
	matrix matTexture1;
	float4 vDiffuseColor;
	float4 vSkyTint;     // White (1,1,1) for normal, Gray (0.5,0.5,0.5) for shadow
	float4 vMaterialParams;    // x = alphaRef, y = alphaTestEnabled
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
	Light lights[16];
	float4 globalAmbient;
	int numActiveLights;
	int3 _padLighting;
};

Texture2D    texDiffuse : register(t0);
SamplerState samLinear  : register(s0);

struct PS_INPUT
{
	float4 Position  : SV_POSITION;
	float4 Color     : COLOR0;
	float2 TexCoord  : TEXCOORD0;
	float  FogFactor : TEXCOORD1;
	float3 WorldPos  : TEXCOORD2;
};


float3 ApplyModernFog(float3 color, float4 fogParams, float4 fogColor, float dist, float worldZ, float camZ)
{
	// Classic Metin2 DX9 linear fog (D3DFOG_LINEAR + RANGEFOGENABLE).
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
	float tFog = saturate((dist - start) / (endDist - start));
	return lerp(color, fogColor.rgb, tFog);
}

float3 ApplyModernFog(float3 color, float4 fogParams, float4 fogColor, float dist)
{
	return ApplyModernFog(color, fogParams, fogColor, dist, 0.0f, 0.0f);
}

float3 ApplyTreeSunSpecular(float3 worldPos, float3 albedo)
{
	// Terrain/water-style raza on bark/leaves — gated by looking toward sun, not whole-tree wash.
	float slider = clamp(vShadowParams.w, 0.0f, 2.0f);
	if (slider < 0.01f)
		return float3(0, 0, 0);

	float3 fromSun = vSunDirection.xyz;
	if (fromSun.z > 0.0f)
		fromSun = -fromSun;
	if (dot(fromSun, fromSun) < 1e-4f)
		fromSun = float3(0.48f, 0.30f, -0.82f);
	float3 L = normalize(-fromSun);
	float3 V = normalize(vCameraPos.xyz - worldPos);
	float3 N = float3(0.0f, 0.0f, 1.0f);
	float3 H = normalize(L + V);
	float3 R = reflect(-L, N);

	// No camera-yaw kill — leaves kept a stable sun sheen from Blinn/Reflect only.
	float sunGate = 0.70f;

	float luma = saturate(dot(albedo, float3(0.299f, 0.587f, 0.114f)));
	float roughness = lerp(0.28f, 0.80f, luma);
	float sunGlint = pow(saturate(dot(V, R)), lerp(96.0f, 32.0f, roughness));
	float tightBlinn = pow(saturate(dot(N, H)), lerp(160.0f, 56.0f, roughness)) * saturate(dot(N, L));
	float ray = (sunGlint * 0.80f + tightBlinn * 0.35f) * sunGate;

	float3 sunCol = float3(1.00f, 0.97f, 0.88f);
	float sunI = max(saturate(vSunDirection.w), 0.45f);
	float3 sheen = sunCol * ray * sunI * slider * 0.24f;
	sheen *= (0.30f + 0.70f * albedo);
	return sheen;
}

float4 main(PS_INPUT input) : SV_TARGET
{
	// Planar water reflection: drop underwater fragments (same as mesh/terrain).
	if (vShadowParams.y > 1.0f)
		clip(input.WorldPos.z - (vShadowParams.y + 0.5f));

	// Sample texture
	float4 texColor = texDiffuse.Sample(samLinear, input.TexCoord);
	if (texColor.a < 0.10f)
		discard;
	float4 finalColor = texColor * input.Color;

	if (vMaterialParams.y > 0.5f && finalColor.a < max(vMaterialParams.x, 0.10f))
		discard;
	if (dot(texColor.rgb, float3(0.299f, 0.587f, 0.114f)) < 0.03f && texColor.a < 0.85f)
		discard;

	if (vRenderFlags.x > 0.5f)
	{
		// Classic cookie (Low): gray on white color RT — not CSM depth.
		if (vTime.w > 0.5f)
			return float4(vParticleColor.rgb, 1.0f);
		return float4(input.Position.z, 0, 0, 1);
	}

	finalColor.rgb += ApplyTreeSunSpecular(input.WorldPos, texColor.rgb);

	// Damaris SpeedTree translucency / crown AO tint.
	{
		float3 fromSun = vSunDirection.xyz;
		if (fromSun.z > 0.0f) fromSun = -fromSun;
		float3 Ltr = normalize(-fromSun);
		float3 Vtr = normalize(vCameraPos.xyz - input.WorldPos);
		float backlit = pow(saturate(dot(Vtr, -Ltr)), 2.0f);
		float3 tint = float3(0.90f, 1.0f, 0.50f);
		finalColor.rgb += texColor.rgb * tint * backlit * 0.22f;
		float heightAo = lerp(0.78f, 1.0f, saturate((input.WorldPos.z - vCameraPos.z) * 0.0008f + 0.5f));
		finalColor.rgb *= heightAo;
	}

	// Skill glow — soft fill spill on bark
	const int lightEndPS = min(_padLighting.x, 16); // CPU: last enabled + 1
	[loop] for (int li = 1; li < lightEndPS; ++li)
	{
		if (lights[li].Direction.w < 0.5f)
			continue;
		if (abs(lights[li].Position.w - 1.0f) > 0.1f)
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
		float nd = saturate(Ld.z * 0.35f + 0.65f);
		finalColor.rgb += lights[li].Color.rgb * fade * nd * 0.40f;
	}
	finalColor.rgb = saturate(finalColor.rgb);

	// Height-based atmospheric fog
	finalColor.rgb = ApplyModernFog(finalColor.rgb, vFogParams, vFogColor, input.FogFactor);

	// Normal rendering - output texture * vertex color
	return finalColor;
}
