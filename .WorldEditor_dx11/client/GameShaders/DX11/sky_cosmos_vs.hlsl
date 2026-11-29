// Prisma skybox_procedural_vs, adapted to Ameria's constant buffers.
// Direction is exactly their formula: position.xzy * (1, 1, -1).
// Clip position stays Ameria's WVP so the dome still lands in the scene.
// Cosmos PS reads WorldPos as that direction (not worldPos - camera).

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

struct VS_INPUT
{
	float3 Position : POSITION;
	float4 Color    : COLOR0;
	float2 TexCoord : TEXCOORD0;
};

struct VS_OUTPUT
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

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;

	float4 p = float4(input.Position, 1.0f);
	output.Position = mul(p, matWorldViewProj);
	output.Color = input.Color * vDiffuseColor * vSkyTint;
	output.TexCoord = input.TexCoord;
	output.TexCoord2 = input.TexCoord;
	output.ScreenPos = output.Position.xy / output.Position.w;
	output.Height = (1.0f - input.Position.z) * 0.5f;
	output.LocalPos = input.Position.xy;

	// skybox_procedural_vs.asm: mul o1.xyz, v0.xzyx, (1, 1, -1)
	output.WorldPos = input.Position.xzy * float3(1.0f, 1.0f, -1.0f);
	return output;
}
