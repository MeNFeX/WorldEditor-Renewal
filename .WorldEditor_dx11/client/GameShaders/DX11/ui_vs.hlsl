
cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;      // w = viewport width
	float4 vFogParams;      // z = viewport height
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
	float4 vEmissiveColor;  // w > 0.5 = UI screen pixels (BeginUI)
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
	float2 MaskCoord : TEXCOORD1;
	// UI_MULTITEX_V1: texture slot of a multi-texture HUD batch (0 = t0).
	// Last element on purpose: pixel shaders that do not declare it
	// (ui_glass_ps) still link (their input is a prefix of this output).
	nointerpolation uint TexSlot : TEXCOORD2;
};

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;

	bool usePixelTransform =
		(vEmissiveColor.w > 0.5f) ||
		(abs(matProjection._11 - 1.0f) < 0.001f && abs(matProjection._22 - 1.0f) < 0.001f);

	// Multi-texture HUD batch (GrpImageInstance deferred flush) tags each quad
	// with z = 1000 + slot. Screen-space UI never uses z (output z is 0), so
	// any z < 999.5 keeps the old path bit-for-bit (slot 0, z untouched).
	float3 inPos = input.Position;
	uint texSlot = 0;
	if (usePixelTransform && inPos.z > 999.5f)
	{
		texSlot = min((uint)(inPos.z - 999.5f), 6u);
		inPos.z = 0.0f;
	}

	float4 worldPos = mul(float4(inPos, 1.0f), matWorld);
	float4 viewPos = mul(worldPos, matView);
	float4 projPos = mul(viewPos, matProjection);

	if (usePixelTransform)
	{
		float vpW = vCameraPos.w;
		float vpH = vFogParams.z;
		if (vpW < 64.0f)
			vpW = 1024.0f;
		if (vpH < 64.0f)
			vpH = 768.0f;

		output.Position = float4(
			worldPos.x / vpW * 2.0f - 1.0f,
			1.0f - worldPos.y / vpH * 2.0f,
			0.0f,
			1.0f);
	}
	else
	{
		output.Position = projPos;
	}

	output.Color = input.Color;
	output.TexCoord = input.TexCoord;
	output.MaskCoord = mul(worldPos, matTexture1).xy;
	output.TexSlot = texSlot;
	return output;
}
