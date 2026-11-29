Texture2D    texDiffuse : register(t0);
SamplerState samLinear  : register(s0);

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

struct PS_INPUT
{
	float4 Position  : SV_POSITION;
	float2 TexCoord  : TEXCOORD0;
	float4 Color     : COLOR0;
};

float4 main(PS_INPUT input) : SV_TARGET
{
	float4 texColor = texDiffuse.Sample(samLinear, input.TexCoord);
	float4 factor = input.Color;
	uint colorOp = (uint)(vParticleParams.x + 0.5f);
	// y = DestBlend (EBlend / D3D11_BLEND). 2 = ONE → additive dust/smoke.
	float destBlend = vParticleParams.y;
	bool additive = (destBlend > 1.5f && destBlend < 2.5f);

	float4 finalColor;

	switch (colorOp)
	{
	case 2:
		finalColor = texColor;
		break;
	case 3:
		finalColor = factor;
		break;
	case 5:
		finalColor.rgb = saturate(texColor.rgb * factor.rgb * 2.0f);
		finalColor.a = saturate(texColor.a * factor.a);
		break;
	case 6:
		finalColor.rgb = saturate(texColor.rgb * factor.rgb * 4.0f);
		finalColor.a = saturate(texColor.a * factor.a);
		break;
	case 7:
		finalColor.rgb = saturate(texColor.rgb + factor.rgb);
		finalColor.a = saturate(texColor.a * factor.a);
		break;
	default:
		finalColor.rgb = texColor.rgb * factor.rgb;
		finalColor.a = saturate(texColor.a * factor.a);
		break;
	}

	// A1/DXT1 glow sheets keep alpha at 1 and the shape in RGB. Replacing
	// alpha with luminance squared the halo under SRCALPHA+ONE (thin buff
	// rays). Only the near-black DXT veil is cut; the falloff stays authored.
	bool additiveOpaque = (additive && texColor.a > 0.95f);
	if (additiveOpaque)
	{
		float lum = dot(texColor.rgb, float3(0.299f, 0.587f, 0.114f));
		if (lum < 0.04f)
			finalColor.a = 0.0f;
	}

	if (finalColor.a < 0.02f)
		discard;

	// Soft-lim additive peaks — crit/hit FX under DLSS.
	{
		float mcol = max(finalColor.r, max(finalColor.g, finalColor.b));
		if (mcol > 1.0f)
			finalColor.rgb *= 1.0f / mcol;
		finalColor.rgb = saturate(finalColor.rgb);
	}

	// SpeedTree billboards use this PS in CSM via PDT layout. Without a real
	// alpha cut they write the whole quad → solid rectangular mega-shadows.
	if (vRenderFlags.x > 0.5f)
	{
		if (finalColor.a < 0.42f)
			discard;
		return float4(input.Position.z, 0, 0, 1);
	}

	return finalColor;
}
