
#define MAX_LIGHTS 16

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
	float4 vShadowParams;     // y = water reflection clip Z when > 1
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

cbuffer CBLighting : register(b2)
{
	Light lights[MAX_LIGHTS];
	float4 globalAmbient;
	int numActiveLights;
	int3 _padL;
};

Texture2D texDiffuse : register(t0);
Texture2D texNormal : register(t1);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position  : SV_POSITION;
	float2 TexCoord  : TEXCOORD0;
	float3 WorldPos  : TEXCOORD1;
	float3 Normal    : TEXCOORD2;
	float3 Tangent   : TEXCOORD3;
	float3 Binormal  : TEXCOORD4;
	float  FogFactor : TEXCOORD5;
};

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
	// Clip pier undersides into mirror RT
	if (vShadowParams.y > 1.0f)
		clip(input.WorldPos.z - (vShadowParams.y + 6.0f));
	// Sample textures
	float4 diffuseColor = texDiffuse.Sample(samLinear, input.TexCoord);
	float3 normalMap = texNormal.Sample(samLinear, input.TexCoord).xyz * 2.0f - 1.0f;

	// Build TBN matrix
	float3x3 TBN = float3x3(
		normalize(input.Tangent),
		normalize(input.Binormal),
		normalize(input.Normal)
	);

	// Transform normal from tangent to world space
	float3 worldNormal = normalize(mul(normalMap, TBN));

	// Lighting calculation
	float3 viewDir = normalize(vCameraPos.xyz - input.WorldPos);

	float3 finalColor = globalAmbient.rgb * diffuseColor.rgb;

	for (int i = 0; i < min(numActiveLights, MAX_LIGHTS); i++)
	{
		if (lights[i].Direction.w < 0.5f) continue;

		float3 lightDir;
		float attenuation = 1.0f;

		int lightType = (int)lights[i].Position.w;
		if (lightType == 3) // Directional
		{
			float3 fromSun = lights[i].Direction.xyz;
			if (fromSun.z > 0.0f)
				fromSun = -fromSun;
			lightDir = normalize(-fromSun);
		}
		else // Point/Spot
		{
			float3 toLight = lights[i].Position.xyz - input.WorldPos;
			float dist = length(toLight);
			lightDir = toLight / dist;
			attenuation = 1.0f / (lights[i].Attenuation.x +
				lights[i].Attenuation.y * dist +
				lights[i].Attenuation.z * dist * dist);
		}

		// Diffuse
		float NdotL = max(0, dot(worldNormal, lightDir));
		finalColor += diffuseColor.rgb * lights[i].Color.rgb * NdotL * attenuation;

		// Specular
		float3 halfVec = normalize(lightDir + viewDir);
		float NdotH = max(0, dot(worldNormal, halfVec));
		float specPower = vMaterialParams.z > 0.0f ? vMaterialParams.z : 28.0f;
		float3 specCol = vSpecularColor.rgb;
		if (dot(specCol, specCol) < 0.01f)
			specCol = float3(1.00f, 0.95f, 0.78f);
		float spec = pow(NdotH, specPower) * 0.35f + pow(NdotH, 40.0f) * 0.40f;
		spec = min(spec, 0.85f);
		finalColor += specCol * lights[i].Color.rgb * spec * attenuation;
	}

	finalColor += vEmissiveColor.rgb;

	// Height-based atmospheric fog
	float4 finalOut = float4(finalColor, diffuseColor.a * vDiffuseColor.a);
	finalOut.rgb = ApplyModernFog(finalOut.rgb, vFogParams, vFogColor, length(input.WorldPos.xyz - vCameraPos.xyz), input.WorldPos.z, vCameraPos.z);
	finalOut.rgb = saturate(finalOut.rgb);

	return finalOut;
}
