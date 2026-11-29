// =====================================================================
//  dof_dilate_far_ps — Depth of Field, pass 2 (DILATE FAR).
//  Half-res. Spreads the FAR CoC by taking its maximum over a small ring
//  so the background blur bleeds past object silhouettes instead of
//  cutting off sharply. Colour is passed through from the centre tap.
//  Input:  gen buffer (rgb = colour, a = packed CoC).
//  Output: rgb = colour, a = dilated FAR CoC in [0,1].
// =====================================================================

cbuffer CBDoF : register(b2)
{
	matrix matInvProjection;
	float4 vDoFParams;
	float4 vDoFParams2;  // x=1/halfW, y=1/halfH
};

Texture2D    texGen    : register(t0);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

static const float2 kRing[8] = {
	float2( 1.0f,  0.0f), float2(-1.0f,  0.0f),
	float2( 0.0f,  1.0f), float2( 0.0f, -1.0f),
	float2( 0.7f,  0.7f), float2(-0.7f,  0.7f),
	float2( 0.7f, -0.7f), float2(-0.7f, -0.7f)
};

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 texel = vDoFParams2.xy;
	float2 uv = input.TexCoord;

	float4 c = texGen.SampleLevel(samLinear, uv, 0);
	float farCoC = saturate(c.a * 2.0f - 1.0f);       // far part only

	// Very small (1 texel) spread only — just enough to avoid gaps. A large spread
	// made the blur creep onto sharp areas and produced halos, so keep it tight.
	[unroll] for (int i = 0; i < 8; ++i)
	{
		float a = texGen.SampleLevel(samLinear, uv + kRing[i] * texel, 0).a;
		farCoC = max(farCoC, saturate(a * 2.0f - 1.0f));
	}

	return float4(c.rgb, farCoC);
}
