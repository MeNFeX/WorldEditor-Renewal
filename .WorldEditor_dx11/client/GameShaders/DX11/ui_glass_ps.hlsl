// Frosted UI glass v3 — GenerateMips + SampleLevel. Opaque alpha always.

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
	float4 vEmissiveColor; // y = blur radius px
	float4 vSpecularColor;
	float4 vPBRParams;
	float4 vRenderFlags;
	float4 vParticleColor;
	float4 vParticleParams;
};

Texture2D    texDiffuse  : register(t0);
SamplerState samBackdrop : register(s0);

struct PS_INPUT
{
	float4 Position  : SV_POSITION;
	float4 Color     : COLOR0;
	float2 TexCoord  : TEXCOORD0;
	float2 MaskCoord : TEXCOORD1;
};

float4 main(PS_INPUT input) : SV_TARGET
{
	float texW = 1.0f;
	float texH = 1.0f;
	texDiffuse.GetDimensions(texW, texH);
	texW = max(texW, 1.0f);
	texH = max(texH, 1.0f);

	float2 uv = saturate(input.Position.xy / float2(texW, texH));

	float blurPx = max(vEmissiveColor.y, 16.0f);
	// Strong frost mip (GenerateMips box filter).
	float mip = clamp(log2(blurPx), 3.0f, 8.0f);

	float3 blurred = texDiffuse.SampleLevel(samBackdrop, uv, mip).rgb;
	float3 tint = input.Color.rgb * vDiffuseColor.rgb;
	float fog = saturate(input.Color.a * vDiffuseColor.a);
	float3 smoked = lerp(blurred, tint, fog);

	return float4(smoked, 1.0f);
}
