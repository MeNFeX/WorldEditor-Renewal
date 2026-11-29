// =====================================================================
//  dof_apply_ps — Depth of Field, pass 5 (APPLY / COMPOSITE).
//  Full-res. Recomputes CoC from full-res depth and blends the sharp scene
//  with the (upsampled) far and near blur buffers:
//     colour = lerp(scene, far,  farAmt)
//     colour = lerp(colour, near, nearAmt)   // foreground on top
//  Own implementation, Shader Model 5.0.
// =====================================================================

// Self-contained DoF constant buffer (identical layout to the other DoF passes).
cbuffer CBDoF : register(b2)
{
	matrix vDoFUnused;   // reserved (kept for CB layout); DoF does not use a matrix
	float4 vDoFParams;   // x=blurStartMul, y=rampWidth, z=unused, w=maxBlurPx
	float4 vDoFParams2;  // x=1/halfW, y=1/halfH, z=proj._33, w=proj._43
};

Texture2D    texScene  : register(t0);
Texture2D    texFar    : register(t1);
Texture2D    texNear   : register(t2);
Texture2D    texDepth  : register(t3);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

// DoF's own scalar linear eye-depth (convention-proof).
float DoF_EyeZ(float2 uv)
{
	float d = texDepth.SampleLevel(samLinear, uv, 0).r;
	if (d >= 0.99999f) return 1.0e9f;
	// RIGHT-HANDED perspective (client uses MatrixPerspectiveFovRH):
	// eyeDist = proj43 / (d + proj33).  (LH would be d - proj33.)
	float z = vDoFParams2.w / (d + vDoFParams2.z);
	return abs(z);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 uv = input.TexCoord;
	float3 scene = texScene.SampleLevel(samLinear, uv, 0).rgb;

	// Far-only distance blur — matches dof_generate_ps. Focus on the player
	// (bottom-centre), so the player/foreground stays sharp and the distance blurs.
	float z0 = DoF_EyeZ(float2(0.50f, 0.78f));
	float z1 = DoF_EyeZ(float2(0.43f, 0.82f));
	float z2 = DoF_EyeZ(float2(0.57f, 0.82f));
	float focusZ = clamp(max(min(z0, z1), min(max(z0, z1), z2)), 1.0f, 5.0e5f);
	float ratio = DoF_EyeZ(uv) / focusZ;
	float a = vDoFParams.x;
	float b = a + max(vDoFParams.y, 0.05f);
	float farAmt = smoothstep(a, b, ratio);

	// Debug modes (vDoFParams.z): 1 = CoC mask (black=sharp, white=blur),
	// 2 = RAW depth from the buffer (near=dark, far/sky=white). If mode 2 is all
	// black the depth SRV is empty/unbound; if it shows a gradient depth is fine.
	if (vDoFParams.z > 1.5f)
	{
		float draw = texDepth.SampleLevel(samLinear, uv, 0).r;
		return float4(draw, draw, draw, 1.0f);
	}
	if (vDoFParams.z > 0.5f)
		return float4(farAmt, farAmt, farAmt, 1.0f);

	float3 farCol = texFar.SampleLevel(samLinear, uv, 0).rgb;
	float3 col = lerp(scene, farCol, farAmt);   // no near/foreground blur
	return float4(col, 1.0f);
}
