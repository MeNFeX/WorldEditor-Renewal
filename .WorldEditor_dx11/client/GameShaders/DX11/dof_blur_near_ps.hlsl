// =====================================================================
//  dof_blur_near_ps — Depth of Field, pass 4 (BLUR FAR, VERTICAL).
//  Half-res. Second half of the separable Gaussian: reads the horizontally
//  blurred buffer and blurs vertically, giving a smooth round falloff with no
//  bokeh "dots". Radius comes from the CoC carried in alpha by the H pass.
//  Input: H-blur buffer (rgb, a=CoC). Output: rgb = final far blur.
// =====================================================================

cbuffer CBDoF : register(b2)
{
	matrix matInvProjection;
	float4 vDoFParams;   // w = max blur px
	float4 vDoFParams2;  // x=1/halfW, y=1/halfH
};

Texture2D    texHBlur  : register(t0);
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
	float4 c = texHBlur.SampleLevel(samLinear, uv, 0);
	float coc = c.a;
	if (coc < 0.02f)
		return float4(c.rgb, 1.0f);

	float radius = coc * max(1.0f, vDoFParams.w);
	float2 step = float2(0.0f, vDoFParams2.y) * (radius / 4.0f);

	float3 sum = c.rgb * kW[0];
	float wsum = kW[0];
	[unroll] for (int i = 1; i < 5; ++i)
	{
		float4 sp = texHBlur.SampleLevel(samLinear, uv + step * i, 0);
		float4 sn = texHBlur.SampleLevel(samLinear, uv - step * i, 0);
		float wp = kW[i] * sp.a;
		float wn = kW[i] * sn.a;
		sum += sp.rgb * wp + sn.rgb * wn;
		wsum += wp + wn;
	}
	return float4(sum / max(wsum, 1e-4f), 1.0f);
}
