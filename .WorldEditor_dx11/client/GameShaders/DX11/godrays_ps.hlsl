cbuffer CBGodRays : register(b0)
{
	float4 vLightScreenPos;  // xy = sun UV, z = intensity, w = decay
	float4 vRayParams;       // x = density, y = weight, z = exposure, w = numSamples
	float4 vRayColor;        // rgb = shaft tint, w = 1 if depth is bound
};

Texture2D    texScene : register(t0);
Texture2D    texDepth : register(t1);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
};

static const float kSkyDepth = 0.9995f;

float SampleSkyRatio(float2 lightPos)
{
	// Soft neighborhood — do NOT saturate UV (edge clamp = false mountain/sky).
	float skyHits = 0.0f;
	float total = 0.0f;
	[unroll] for (int oy = -2; oy <= 2; ++oy)
	{
		[unroll] for (int ox = -2; ox <= 2; ++ox)
		{
			float2 uv = lightPos + float2((float)ox, (float)oy) * 0.0095f;
			if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
			{
				// Off-screen = treat as clear sky (sun still above mountains).
				skyHits += 1.0f;
				total += 1.0f;
				continue;
			}
			float d = texDepth.SampleLevel(samLinear, uv, 0).r;
			total += 1.0f;
			if (d >= kSkyDepth)
				skyHits += 1.0f;
		}
	}
	return skyHits / max(total, 1.0f);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 lightPos = vLightScreenPos.xy;
	float intensity = vLightScreenPos.z;
	float decay = vLightScreenPos.w;
	if (decay < 0.50f)
		decay = 0.92f;

	float density = vRayParams.x;
	float weight = vRayParams.y;
	float exposure = vRayParams.z;
	int samples = (int)vRayParams.w;
	if (samples < 1) samples = 1;
	if (samples > 48) samples = 48;

	// Looking straight into the sun (UV near screen center) used to white-out
	// the whole sky: every march sample hit the bright disc. Attenuate density
	// + intensity so shafts stay radial, not a giant blob.
	float2 toCenter = lightPos - float2(0.5f, 0.5f);
	float centerDist = length(toCenter);
	float lookIntoSun = 1.0f - saturate(centerDist / 0.38f);
	lookIntoSun = lookIntoSun * lookIntoSun;
	density *= lerp(1.0f, 0.42f, lookIntoSun);
	intensity *= lerp(1.0f, 0.38f, lookIntoSun);
	exposure *= lerp(1.0f, 0.55f, lookIntoSun);

	float sunKeep = 1.0f;
	if (vRayColor.w > 0.5f)
	{
		float skyRatio = SampleSkyRatio(lightPos);
		sunKeep = smoothstep(0.04f, 0.38f, skyRatio);
		if (sunKeep < 0.03f)
			return float4(0, 0, 0, 0);
	}

	float2 deltaTexCoord = (input.TexCoord - lightPos) * (density / float(samples));

	float2 uv = input.TexCoord;
	float illuminationDecay = 1.0f;
	float3 color = float3(0, 0, 0);
	// Only bright sky / sun core contributes — no artificial shaftFill disc.
	float thresh = 0.42f;

	[loop]
	for (int i = 0; i < samples; i++)
	{
		uv -= deltaTexCoord;

		// Soft edge: off-screen samples fade out (no saturate pile-up on border).
		float edgeFade = 1.0f;
		if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f)
		{
			float2 clamped = saturate(uv);
			float2 over = abs(uv - clamped);
			edgeFade = saturate(1.0f - (over.x + over.y) * 8.0f);
			if (edgeFade < 0.02f)
			{
				illuminationDecay *= decay;
				continue;
			}
			uv = clamped;
		}

		float sampleOcc = 1.0f;
		if (vRayColor.w > 0.5f)
		{
			float d = texDepth.SampleLevel(samLinear, uv, 0).r;
			float soft = saturate((d - 0.9800f) / 0.0195f);
			soft = soft * soft;
			// Thin trees still pass light; solid mountain blocks.
			sampleOcc = lerp(0.22f, 1.0f, soft);
		}

		float3 sampleC = texScene.Sample(samLinear, uv).rgb;
		float distToSun = length(uv - lightPos);

		// Luminance of the scene along the ray (classic crepuscular).
		float lum = dot(sampleC, float3(0.2126f, 0.7152f, 0.0722f));
		float skyContrib = saturate((lum - thresh) * 4.0f);

		// Tiny core only — was sunDisc*0.78 + shaftFill → white blob on look-into-sun.
		float sunCore = saturate(1.0f - distToSun * 18.0f);
		sunCore = sunCore * sunCore * 0.22f;

		float radial = saturate(1.0f - distToSun * 2.10f);
		radial = radial * radial;

		float contrib = (skyContrib + sunCore) * radial * sampleOcc * edgeFade;
		float3 add = vRayColor.rgb * contrib * illuminationDecay * weight;
		color += add;

		illuminationDecay *= decay;
	}

	color *= exposure * intensity * sunKeep;

	// Hard cap — stops the quarter-res RT from becoming a solid white disc.
	color = min(color, float3(0.85f, 0.78f, 0.62f));

	if (vRayColor.w > 0.5f)
	{
		float pixelDepth = texDepth.SampleLevel(samLinear, input.TexCoord, 0).r;
		// Sky only — farAmt used to paint white wash on terrain when the sun was
		// on-screen, then vanish with camera ("stinge lumina pe teren").
		float skyAmt = saturate((pixelDepth - 0.9965f) / 0.0030f);
		skyAmt = skyAmt * skyAmt;
		color *= skyAmt;
	}

	color = saturate(color);
	return float4(color, 1.0f);
}
