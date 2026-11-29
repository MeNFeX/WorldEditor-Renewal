// =====================================================================
//  smaa_blend_ps — Pass 2 of the shader anti-aliasing (SMAA-style).
//  Reads the edge mask (smaa_edge_ps) and the composited scene, and
//  smooths ONLY the marked edges by blurring ALONG the edge direction
//  (perpendicular to the luma gradient). Blurring along the edge removes
//  the stair-stepping without softening real texture detail.
//  Own implementation (SMAA family), Shader Model 5.0. No lookup textures.
// =====================================================================

cbuffer CBAA : register(b2)
{
	float4 vTexelSize;   // xy = 1/width, 1/height
	float4 vAAParams;    // x = edge threshold, y = strength, z = max search steps
};

Texture2D    texColor  : register(t0);
Texture2D    texEdges  : register(t1);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

float Luma(float3 c)
{
	return dot(c, float3(0.299f, 0.587f, 0.114f));
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 tx = vTexelSize.xy;
	// Reconstruct exact texel-centre UV so neighbour taps land on texel centres.
	float2 uv = input.Position.xy * tx;

	float3 center = texColor.SampleLevel(samLinear, uv, 0).rgb;

	// Edge presence at this pixel, plus the right/bottom neighbours' opposing edges
	// so both sides of every boundary get treated.
	float2 e  = texEdges.SampleLevel(samLinear, uv, 0).rg;
	float2 eR = texEdges.SampleLevel(samLinear, uv + float2(tx.x, 0.0f), 0).rg;
	float2 eB = texEdges.SampleLevel(samLinear, uv + float2(0.0f, tx.y), 0).rg;

	float edgeAmt = max(max(e.r, e.g), max(eR.r, eB.g));
	if (edgeAmt < 0.5f)
		return float4(center, 1.0f);

	float strength = vAAParams.y > 0.0001f ? vAAParams.y : 1.0f;

	// Luma gradient (edge normal). Blur is done perpendicular to this = along the edge.
	float Ll = Luma(texColor.SampleLevel(samLinear, uv + float2(-tx.x, 0.0f), 0).rgb);
	float Lr = Luma(texColor.SampleLevel(samLinear, uv + float2( tx.x, 0.0f), 0).rgb);
	float Lt = Luma(texColor.SampleLevel(samLinear, uv + float2(0.0f, -tx.y), 0).rgb);
	float Lb = Luma(texColor.SampleLevel(samLinear, uv + float2(0.0f,  tx.y), 0).rgb);

	float2 grad = float2(Lr - Ll, Lb - Lt);
	float2 dirAlong = float2(grad.y, -grad.x);   // rotate 90deg -> along the edge
	float len = length(dirAlong);
	if (len < 1e-4f)
		return float4(center, 1.0f);
	dirAlong /= len;

	// 5-tap weighted blur along the edge line.
	float2 s1 = dirAlong * tx;
	float3 sum  = center * 0.40f;
	sum += texColor.SampleLevel(samLinear, uv + s1,        0).rgb * 0.24f;
	sum += texColor.SampleLevel(samLinear, uv - s1,        0).rgb * 0.24f;
	sum += texColor.SampleLevel(samLinear, uv + s1 * 2.0f, 0).rgb * 0.06f;
	sum += texColor.SampleLevel(samLinear, uv - s1 * 2.0f, 0).rgb * 0.06f;

	float blend = saturate(edgeAmt * strength);
	return float4(lerp(center, sum, blend), 1.0f);
}
