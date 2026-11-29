// =====================================================================
//  dof_generate_ps — Depth of Field, pass 1 (GENERATE).
//  Half-res. Reads full-res scene colour + depth, reconstructs view-space
//  Z (same convention as SSAO), computes a signed Circle-of-Confusion and
//  writes: rgb = downsampled colour, a = CoC packed to [0,1] (0.5 = focus).
//  Own implementation, Shader Model 5.0.
// =====================================================================

// Self-contained DoF constant buffer (does not share convention with any other pass).
cbuffer CBDoF : register(b2)
{
	matrix vDoFUnused;   // reserved (kept for CB layout); DoF does not use a matrix
	float4 vDoFParams;   // x=blurStartMul, y=rampWidth, z=unused, w=maxBlurPx
	float4 vDoFParams2;  // x=1/halfW, y=1/halfH, z=proj._33, w=proj._43
};

Texture2D    texScene  : register(t0);
Texture2D    texDepth  : register(t1);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

// DoF's own linear eye-depth: eyeZ = proj43 / (d - proj33). Scalar, so it is
// independent of any row/column-major matrix convention. Sky -> huge.
float DoF_EyeZ(float2 uv)
{
	float d = texDepth.SampleLevel(samLinear, uv, 0).r;
	if (d >= 0.99999f) return 1.0e9f;
	// RIGHT-HANDED perspective (client uses MatrixPerspectiveFovRH):
	// eyeDist = proj43 / (d + proj33).  (LH would be d - proj33.)
	float z = vDoFParams2.w / (d + vDoFParams2.z);
	return abs(z);
}

// FAR-ONLY distance blur, relative to the auto-focus distance (screen centre).
// A wide zone around the player stays sharp; only things clearly farther blur.
//   ratio  = viewZ / focusZ            (1 = at the focus/player distance)
//   coc    = saturate((ratio - blurStart) / rampWidth)   -> 0 sharp .. 1 full blur
// blurStart (vDoFParams.x) > 1 keeps the player's area crisp. Nothing closer than
// focus is ever blurred (no foreground blur).
// Gradual (smoothstep) far mask: sharp until start*focus, full blur at
// (start+range)*focus, smooth in between. start/range are relative to the focus
// distance so it adapts to any world scale, and both sliders reshape the curve
// visibly instead of instantly saturating.
float FarCoC(float2 uv, float focusZ)
{
	float ratio = DoF_EyeZ(uv) / focusZ;
	float a = vDoFParams.x;
	float b = a + max(vDoFParams.y, 0.05f);
	return smoothstep(a, b, ratio);
}

// Focus on the PLAYER (bottom-centre of the screen), not the middle — the middle
// is usually sky/far in Metin2's 3rd-person camera. Take the nearest of a few taps
// around the character so focus sticks to the player/ground and everything farther blurs.
float FocusZ()
{
	float z0 = DoF_EyeZ(float2(0.50f, 0.78f));
	float z1 = DoF_EyeZ(float2(0.43f, 0.82f));
	float z2 = DoF_EyeZ(float2(0.57f, 0.82f));
	// median of the 3 (robust: ignores a stray very-near/very-far tap)
	float m = max(min(z0, z1), min(max(z0, z1), z2));
	return clamp(m, 1.0f, 5.0e5f);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float3 col = texScene.SampleLevel(samLinear, input.TexCoord, 0).rgb;
	float focusZ = FocusZ();
	float coc = FarCoC(input.TexCoord, focusZ);
	return float4(col, coc * 0.5f + 0.5f);     // pack: >=0.5 => far amount, never near
}
