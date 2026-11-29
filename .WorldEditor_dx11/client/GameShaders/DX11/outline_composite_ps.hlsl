// Entity outline composite — soft glow + silhouette contour outside the mask
cbuffer CBOutline : register(b3)
{
	float4 vOutlineColor;
	float4 vTexelSize;
	float4 vBlurDirection;
	float4 vParams;  // x=MaskSubtract y=GlowPower z=ContourThickness w=ContourStrength
	float4 vParams2; // x=EdgeLow y=EdgeHigh z=InnerLow w=InnerHigh
};

Texture2D    texBlur : register(t0);
Texture2D    texMask : register(t1);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 uv = input.TexCoord;
	float2 px = vTexelSize.xy * vParams.z;

	float mask = texMask.Sample(samLinear, uv).r;
	float blur = texBlur.Sample(samLinear, uv).r;

	float outside = 1.0 - smoothstep(vParams2.z, vParams2.w, mask);

	float glow = saturate(blur - mask * vParams.x);
	glow = pow(glow, max(0.01, vParams.y));
	glow *= outside;

	float mx = texMask.Sample(samLinear, uv + float2( px.x, 0.0)).r
	         - texMask.Sample(samLinear, uv + float2(-px.x, 0.0)).r;
	float my = texMask.Sample(samLinear, uv + float2(0.0,  px.y)).r
	         - texMask.Sample(samLinear, uv + float2(0.0, -px.y)).r;
	float edge = sqrt(mx * mx + my * my);
	edge = smoothstep(vParams2.x, vParams2.y, edge) * vParams.w;
	edge *= outside;

	float alpha = saturate(max(glow, edge) * vOutlineColor.a);
	return float4(vOutlineColor.rgb, alpha);
}
