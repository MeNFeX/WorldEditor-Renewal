
cbuffer CBBloom : register(b2)
{
	float4 vBloomParams;
	float4 vTexelSize;
	float4 vBlurDirection;
	float4 vColorGrade;
	float4 vColorGrade2;
	float4 vAtmFog;
	float4 vAtmFogColor;
	float4 vGaussianWeights[10];
	float4 vGaussianParams;
};

Texture2D    texSource : register(t0);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 dir = float2(vBlurDirection.x * vTexelSize.x, vBlurDirection.y * vTexelSize.y);
	float4 result = texSource.SampleLevel(samLinear, input.TexCoord, 0) * vGaussianWeights[0].x;
	uint pairCount = min((uint)vGaussianParams.z, 39u);

	[loop]
	for (uint i = 1; i <= pairCount; ++i)
	{
		float2 offset = dir * float(i);
		float weight = vGaussianWeights[i / 4][i % 4];
		result += texSource.SampleLevel(samLinear, input.TexCoord + offset, 0) * weight;
		result += texSource.SampleLevel(samLinear, input.TexCoord - offset, 0) * weight;
	}

	return result;
}
