// Entity outline blur (separable Gaussian) — CB matches bloom layout for reuse
cbuffer CBOutline : register(b3)
{
	float4 vOutlineColor;   // rgb + alpha
	float4 vTexelSize;      // xy = 1/w, 1/h
	float4 vBlurDirection;  // xy = dir
	float4 vParams;         // x=MaskSubtract, y=GlowPower, z=ContourThickness, w=ContourStrength
	float4 vParams2;        // x=ContourEdgeLow, y=ContourEdgeHigh, z=InnerMaskLow, w=InnerMaskHigh
};

Texture2D    texSource : register(t0);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

static const float kWeights[5] = {
	126.0 / 384.0,
	84.0 / 384.0,
	36.0 / 384.0,
	9.0 / 384.0,
	1.0 / 384.0,
};

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 step = float2(vTexelSize.x, vTexelSize.y) * vBlurDirection.xy;
	float3 sum = texSource.Sample(samLinear, input.TexCoord).rgb * kWeights[0];

	[unroll] for (int i = 1; i < 5; i++)
	{
		float2 o = step * (float)i;
		sum += texSource.Sample(samLinear, input.TexCoord + o).rgb * kWeights[i];
		sum += texSource.Sample(samLinear, input.TexCoord - o).rgb * kWeights[i];
	}

	return float4(sum, 1.0);
}
