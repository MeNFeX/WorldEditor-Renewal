// =====================================================================
//  smaa_edge_ps — Pass 1 of the shader anti-aliasing (SMAA-style).
//  Luma edge detection on the composited LDR scene. Writes a 2-channel
//  edge mask: R = there is a vertical edge to the left, G = there is a
//  horizontal edge above. The blend pass (smaa_blend_ps) consumes this.
//  Own implementation (SMAA family), Shader Model 5.0. No lookup textures.
// =====================================================================

cbuffer CBAA : register(b2)
{
	float4 vTexelSize;   // xy = 1/width, 1/height
	float4 vAAParams;    // x = edge threshold, y = strength, z = max search steps
};

Texture2D    texColor  : register(t0);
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
	float2 uv = input.TexCoord;

	// Threshold: contrast difference (in luma) needed to count as an edge.
	float threshold = vAAParams.x > 0.0001f ? vAAParams.x : 0.10f;

	float L  = Luma(texColor.SampleLevel(samLinear, uv, 0).rgb);
	float Ll = Luma(texColor.SampleLevel(samLinear, uv + float2(-tx.x, 0.0f), 0).rgb);
	float Lt = Luma(texColor.SampleLevel(samLinear, uv + float2(0.0f, -tx.y), 0).rgb);
	float Lr = Luma(texColor.SampleLevel(samLinear, uv + float2( tx.x, 0.0f), 0).rgb);
	float Lb = Luma(texColor.SampleLevel(samLinear, uv + float2(0.0f,  tx.y), 0).rgb);

	// Delta to the left / top neighbour.
	float2 delta = abs(L.xx - float2(Ll, Lt));
	float2 edges = step(threshold, delta);

	// Local contrast adaptation: reject an edge if a neighbouring delta is much
	// stronger (avoids double-marking the same edge and keeps it thin).
	float2 deltaRB = abs(L.xx - float2(Lr, Lb));
	float2 maxDelta = max(delta, deltaRB);
	float finalMax = max(maxDelta.x, maxDelta.y);
	edges *= step(finalMax * 0.5f, delta);

	return float4(edges, 0.0f, 1.0f);
}
