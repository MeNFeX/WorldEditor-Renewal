// Prisma sky_clouds_ps.
// Not fog. This is the flat cloud sheet: cloud rgb over the vertex colour.
// Fog is the horizon colour blend inside the sky pixel shaders.

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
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

Texture2D cloudTex : register(t0);
SamplerState cloudSam : register(s0);

struct PSInput
{
	float4 position : SV_Position;
	float4 color : COLOR0;
	float2 texCoord : TEXCOORD0;
	float2 texCoord2 : TEXCOORD1;
	float3 worldPos : TEXCOORD2;
	float2 screenPos : TEXCOORD3;
	float height : TEXCOORD4;
	float2 localPos : TEXCOORD5;
};

float4 main(PSInput input) : SV_Target
{
	float4 cloud = cloudTex.Sample(cloudSam, input.texCoord);
	float3 rgb = cloud.rgb + input.color.rgb * (1.0f - cloud.a);
	// Saturate: out-of-range cloud RGB + DLSS sharpen = black/cyan/magenta blotches.
	return float4(saturate(rgb), saturate(cloud.a));
}
