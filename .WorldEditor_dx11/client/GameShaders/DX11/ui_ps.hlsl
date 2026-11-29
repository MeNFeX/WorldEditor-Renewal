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

Texture2D    texDiffuse : register(t0);
Texture2D    texMask    : register(t1);
// UI_MULTITEX_V1: extra diffuse textures of a multi-texture HUD batch.
// Slot 0 = t0 (texDiffuse), slots 1..6 = t2..t7 (t1 stays the minimap mask).
Texture2D    texSlot1   : register(t2);
Texture2D    texSlot2   : register(t3);
Texture2D    texSlot3   : register(t4);
Texture2D    texSlot4   : register(t5);
Texture2D    texSlot5   : register(t6);
Texture2D    texSlot6   : register(t7);
SamplerState samPoint   : register(s0);
SamplerState samLinear  : register(s1);

struct PS_INPUT
{
	float4 Position  : SV_POSITION;
	float4 Color     : COLOR0;
	float2 TexCoord  : TEXCOORD0;
	float2 MaskCoord : TEXCOORD1;
	nointerpolation uint TexSlot : TEXCOORD2;
};

// Explicit gradients: slot is per-quad (flat), the branch is taken by whole
// 2x2 pixel quads, and the gradients come from outside the branch.
float4 SampleUiSlot(uint slot, float2 uv, float2 dx, float2 dy)
{
	[branch] switch (slot)
	{
	case 1:  return texSlot1.SampleGrad(samPoint, uv, dx, dy);
	case 2:  return texSlot2.SampleGrad(samPoint, uv, dx, dy);
	case 3:  return texSlot3.SampleGrad(samPoint, uv, dx, dy);
	case 4:  return texSlot4.SampleGrad(samPoint, uv, dx, dy);
	case 5:  return texSlot5.SampleGrad(samPoint, uv, dx, dy);
	default: return texSlot6.SampleGrad(samPoint, uv, dx, dy);
	}
}

// esc_button_glow_ps.cso (ps_5_0) rebuilt from bytecode.
// Prisma sampled t7 and read time from cb0[312].x. Here the button lives on t0
// and time is vTime.x. vEmissiveColor.x > 0.5 enables the sweep for one draw.
float Smooth01(float x)
{
	return (x * x) * ((x * -2.0f) + 3.0f);
}

float4 ApplyEscButtonGlow(float4 texColor, float4 vertexColor, float2 uv, float timeSec)
{
	if (texColor.a <= 0.01f)
		discard;

	float maxC = max(texColor.r, max(texColor.g, texColor.b));
	float minC = min(texColor.r, min(texColor.g, texColor.b));
	float satAmt = saturate((maxC - minC) * 9.0f);
	maxC = max(maxC, 0.1f);

	float3 normC = saturate(texColor.rgb / maxC);
	// Desaturated pixels lift toward (0.72, 0.82, 1). Saturated pixels keep their hue.
	float3 tint = satAmt * (normC - float3(0.72f, 0.82f, 1.0f)) + float3(0.72f, 0.82f, 1.0f);

	float phase = timeSec * 0.153846f;
	float cycle = floor(phase);
	float sweep = frac(phase);

	float4 rnd = frac(sin((cycle + float4(13.0f, 7.0f, 29.0f, 29.0f)) * 127.1f) * 43758.546875f);
	float4 shaped = rnd * float4(-0.32f, 0.18f, 0.07f, 0.14f) + float4(1.20f, 0.24f, 0.08f, 0.26f);

	float head = Smooth01(min(sweep * shaped.x, 1.0f));
	float bandWidth = rnd.y * 0.18f + shaped.y;
	float along = head * (bandWidth + 1.24f) - shaped.y;
	float nd = abs(uv.x - along) / shaped.y;
	float nd2 = nd * -nd;
	float tight = exp(nd2 * 1.8f);
	float wide = exp(nd2 * 0.42f);

	float fadeIn = Smooth01(min(sweep * 10.0f, 1.0f));
	float fadeOut = 1.0f - Smooth01(saturate((sweep - 0.3f) * 1.470588f));
	float envelope = fadeOut * fadeIn;

	float topFade = Smooth01(saturate(uv.y * 5.555555f));
	float bottomFade = Smooth01(saturate((1.0f - uv.y) * 5.555555f));
	float vertWindow = topFade * bottomFade;

	float edgeDist = saturate((min(1.0f - uv.y, uv.y) - 0.01f) * 5.882353f);
	float edge = 1.0f - Smooth01(edgeDist);

	float pulse = shaped.z * envelope;
	float3 baseRgb = texColor.rgb * vertexColor.rgb;
	float brightness = pulse * 0.45f + 0.98f;
	float band = tight * shaped.w + wide * 0.16f;

	// vSpecularColor.rgb is the band color set per button. White keeps the original sweep.
	float3 bandColor = vSpecularColor.rgb;
	if (dot(bandColor, float3(1.0f, 1.0f, 1.0f)) < 0.001f)
		bandColor = float3(1.0f, 1.0f, 1.0f);
	float3 coloredTint = tint * bandColor;

	float3 glow = coloredTint * (edge * envelope * 0.16f + pulse);
	glow += (coloredTint * band * vertWindow) * envelope;
	glow += (envelope * vertWindow * tight) * bandColor;
	glow *= texColor.a;

	float4 outColor;
	outColor.rgb = baseRgb * brightness + glow;
	outColor.a = texColor.a * vertexColor.a;
	return outColor;
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float4 texColor = texDiffuse.Sample(samPoint, input.TexCoord);
	const float2 uvDx = ddx_fine(input.TexCoord);
	const float2 uvDy = ddy_fine(input.TexCoord);
	[branch] if (input.TexSlot != 0)
		texColor = SampleUiSlot(input.TexSlot, input.TexCoord, uvDx, uvDy);
	if (vEmissiveColor.x > 0.5f)
		return ApplyEscButtonGlow(texColor, input.Color, input.TexCoord, vTime.x);

	float4 finalColor = texColor * input.Color;

	// MiniMap sets MaterialParams.w AND ParticleParams.z together.
	// Sticky w=1 after FLY_EXP with t1 unbound blacked the whole HUD.
	// IMPORTANT: apply mask always when latched — outside circle is black (0);
	// skipping black broke MiniMap (atlas bleed / huge wrong circle).
	if (vMaterialParams.w > 0.5f && vParticleParams.z > 0.5f)
	{
		float4 maskColor = texMask.Sample(samLinear, input.MaskCoord);
		finalColor.rgb *= maskColor.rgb;
		finalColor.a *= maskColor.a;
	}

	if (vMaterialParams.y > 0.5f && finalColor.a < vMaterialParams.x)
		discard;

	return finalColor;
}
