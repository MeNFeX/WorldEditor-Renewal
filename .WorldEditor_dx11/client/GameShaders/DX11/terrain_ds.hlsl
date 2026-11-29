// Terrain domain shader — displace along normal using optional relief height (alpha).

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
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

cbuffer CBTerrainTess : register(b4)
{
	float4 g_tess; // x = max distance, y = 1/fade, z = displacement scale, w = max factor
};

Texture2D texNormal : register(t6);
SamplerState samLinear : register(s0);

struct HS_CONSTANT
{
	float Edges[3] : SV_TessFactor;
	float Inside   : SV_InsideTessFactor;
};

struct HS_CONTROL
{
	float3 WorldPos  : TEXCOORD0;
	float3 WorldNorm : TEXCOORD1;
	float2 TexCoord0 : TEXCOORD2;
	float2 TexCoord1 : TEXCOORD3;
	float  FogFactor : TEXCOORD4;
	float3 Diffuse   : TEXCOORD5;
	float2 ScreenPos : TEXCOORD6;
};

struct DS_OUTPUT
{
	float4 Position   : SV_POSITION;
	float3 WorldPos   : TEXCOORD0;
	float3 WorldNorm  : TEXCOORD1;
	float2 TexCoord0  : TEXCOORD2;
	float2 TexCoord1  : TEXCOORD3;
	float  FogFactor  : TEXCOORD4;
	float3 Diffuse    : TEXCOORD5;
	float2 ScreenPos  : TEXCOORD6;
};

[domain("tri")]
DS_OUTPUT main(HS_CONSTANT input, float3 bary : SV_DomainLocation, const OutputPatch<HS_CONTROL, 3> patch)
{
	DS_OUTPUT o;
	o.WorldPos = patch[0].WorldPos * bary.x + patch[1].WorldPos * bary.y + patch[2].WorldPos * bary.z;
	o.WorldNorm = normalize(patch[0].WorldNorm * bary.x + patch[1].WorldNorm * bary.y + patch[2].WorldNorm * bary.z);
	o.TexCoord0 = patch[0].TexCoord0 * bary.x + patch[1].TexCoord0 * bary.y + patch[2].TexCoord0 * bary.z;
	o.TexCoord1 = patch[0].TexCoord1 * bary.x + patch[1].TexCoord1 * bary.y + patch[2].TexCoord1 * bary.z;
	o.FogFactor = patch[0].FogFactor * bary.x + patch[1].FogFactor * bary.y + patch[2].FogFactor * bary.z;
	o.Diffuse = patch[0].Diffuse * bary.x + patch[1].Diffuse * bary.y + patch[2].Diffuse * bary.z;
	o.ScreenPos = patch[0].ScreenPos * bary.x + patch[1].ScreenPos * bary.y + patch[2].ScreenPos * bary.z;

	float height = texNormal.SampleLevel(samLinear, o.TexCoord0, 0).a;
	float dist = length(o.WorldPos - vCameraPos.xyz);
	float fade = saturate((g_tess.x - dist) * g_tess.y);
	o.WorldPos += o.WorldNorm * ((height - 0.5f) * g_tess.z * fade);

	float4 clip = mul(float4(o.WorldPos, 1.0f), matWorldViewProj);
	// matWorldViewProj is typically object-local; terrain often uses identity world.
	// Prefer view*proj from world for displaced points:
	clip = mul(mul(float4(o.WorldPos, 1.0f), matView), matProjection);
	o.Position = clip;
	float invW = 1.0f / max(abs(clip.w), 1e-5f);
	o.ScreenPos = clip.xy * invW;
	o.FogFactor = length(o.WorldPos - vCameraPos.xyz);
	return o;
}
