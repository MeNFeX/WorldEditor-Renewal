// =====================================================================
//  dof_blur_far_ps — Depth of Field, pass 3 (BLUR FAR, HORIZONTAL).
//  Half-res. First half of a separable Gaussian (smooth haze, no visible
//  bokeh "dots" that a disc kernel produced). Radius scales with the far CoC;
//  each tap is CoC-weighted so sharp neighbours don't bleed in.
//  Input: dilate buffer (rgb=colour, a=far CoC). Output: rgb=H-blur, a=CoC.
//  The vertical half runs in dof_blur_near_ps.
// =====================================================================

cbuffer CBDoF : register(b2)
{
	matrix matInvProjection;
	float4 vDoFParams;   // w = max blur px
	float4 vDoFParams2;  // x=1/halfW, y=1/halfH
};

Texture2D    texDil    : register(t0);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

static const float kW[5] = { 0.2270270f, 0.1945946f, 0.1216216f, 0.0540541f, 0.0162162f };

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 uv = input.TexCoord;
	float4 c = texDil.SampleLevel(samLinear, uv, 0);
	float coc = c.a;
	if (coc < 0.02f)
		return float4(c.rgb, coc);

	float radius = coc * max(1.0f, vDoFParams.w);
	float2 step = float2(vDoFParams2.x, 0.0f) * (radius / 4.0f);

	float3 sum = c.rgb * kW[0];
	float wsum = kW[0];
	[unroll] for (int i = 1; i < 5; ++i)
	{
		float4 sp = texDil.SampleLevel(samLinear, uv + step * i, 0);
		float4 sn = texDil.SampleLevel(samLinear, uv - step * i, 0);
		float wp = kW[i] * sp.a;   // CoC-weighted: sharp taps contribute ~0
		float wn = kW[i] * sn.a;
		sum += sp.rgb * wp + sn.rgb * wn;
		wsum += wp + wn;
	}
	return float4(sum / max(wsum, 1e-4f), coc);
}
