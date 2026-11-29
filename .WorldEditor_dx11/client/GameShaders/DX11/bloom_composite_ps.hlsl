
cbuffer CBBloom : register(b2)
{
	float4 vBloomParams;    // x=threshold, y=intensity
	float4 vTexelSize;
	float4 vBlurDirection;
	float4 vColorGrade;     // x=brightness, y=contrast, z=saturation, w=hue degrees
	float4 vColorGrade2;    // x=vibrance, y=sharpness
	float4 vAtmFog;         // x=fogStart, y=fogEnd, z=proj._33, w=proj._43
	float4 vAtmFogColor;    // rgb = fog color, a = enabled (>0.5)
};

Texture2D    texScene    : register(t0);
Texture2D    texBloom    : register(t1);
Texture2D    texGodRays  : register(t2);
Texture2D    texSSAO     : register(t3);
Texture2D    texDepth    : register(t4);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

float3 ApplyHue(float3 color, float hueDeg)
{
	if (abs(hueDeg) < 0.01f)
		return color;
	float angle = hueDeg * 0.01745329251f;
	float s = sin(angle);
	float c = cos(angle);
	float3x3 m = float3x3(
		0.299f + 0.701f * c + 0.168f * s, 0.587f - 0.587f * c + 0.330f * s, 0.114f - 0.114f * c - 0.497f * s,
		0.299f - 0.299f * c - 0.328f * s, 0.587f + 0.413f * c + 0.035f * s, 0.114f - 0.114f * c + 0.292f * s,
		0.299f - 0.300f * c + 1.250f * s, 0.587f - 0.588f * c - 1.050f * s, 0.114f + 0.886f * c - 0.203f * s);
	return mul(m, color);
}

float3 ApplyColorGrade(float3 color, float2 uv)
{
	float brightness = vColorGrade.x;
	float contrast = vColorGrade.y;
	float saturation = vColorGrade.z;
	float hue = vColorGrade.w;
	float vibrance = vColorGrade2.x;
	float sharpness = vColorGrade2.y;

	color = ApplyHue(color, hue);
	color = (color - 0.5f) * contrast + 0.5f + brightness;

	float luma = dot(color, float3(0.2126f, 0.7152f, 0.0722f));
	color = lerp(luma.xxx, color, saturation);

	float maxC = max(color.r, max(color.g, color.b));
	float minC = min(color.r, min(color.g, color.b));
	float sat = maxC - minC;
	float vibFactor = (vibrance - 1.0f) * (1.0f - sat);
	color = lerp(luma.xxx, color, 1.0f + vibFactor);

	if (sharpness > 0.001f)
	{
		float2 texel = max(vTexelSize.xy, float2(1.0f / 1920.0f, 1.0f / 1080.0f));
		float3 blur =
			texScene.Sample(samLinear, uv + float2( texel.x,  0.0f)).rgb +
			texScene.Sample(samLinear, uv + float2(-texel.x,  0.0f)).rgb +
			texScene.Sample(samLinear, uv + float2( 0.0f,  texel.y)).rgb +
			texScene.Sample(samLinear, uv + float2( 0.0f, -texel.y)).rgb;
		blur *= 0.25f;
		color += (color - blur) * saturate(sharpness);
	}

	return saturate(color);
}

float3 ApplyAtmosphericFog(float3 color, float2 uv)
{
	uv = uv;
	return color;
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float3 scene = texScene.Sample(samLinear, input.TexCoord).rgb;
	float3 bloom = texBloom.Sample(samLinear, input.TexCoord).rgb;
	float3 godRays = texGodRays.Sample(samLinear, input.TexCoord).rgb;
	// ASSAO visibility: 1 = open, lower = crease.
	// Kill AO on sky (depth~1), on depth holes from a partial resolve (depth~0 →
	// near-plane false contact that stains the sky), and on bright sky pixels.
	float ao = saturate(texSSAO.Sample(samLinear, input.TexCoord).r);
	float rawDepth = texDepth.Sample(samLinear, input.TexCoord).r;
	float sceneLuma = dot(saturate(scene), float3(0.2126f, 0.7152f, 0.0722f));
	if (rawDepth >= 0.998f || rawDepth <= 0.0005f || sceneLuma > 0.82f)
		ao = 1.0f;
	ao = max(ao, 0.72f);
	ao = lerp(1.0f, ao, 0.50f);

	float3 color = saturate(scene) * ao + saturate(bloom) * vBloomParams.y + saturate(godRays) * 0.62f;
	color = ApplyColorGrade(color, input.TexCoord);
	// NO atmospheric/fullscreen fog here — classic fog is per-material only.
	return float4(saturate(color), 1.0);
}
