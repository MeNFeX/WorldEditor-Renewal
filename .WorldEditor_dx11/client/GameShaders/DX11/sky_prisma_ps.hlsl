// Prisma skybox_procedural_ps, on the procedural VS direction.
// N = normalize(position.xzy * (1,1,-1)). N.y is up on the Ameria dome.
// cb0[312].x -> vTime.x, cb0[117] -> sun (toward the sun, +Z up),
// fog -> vFogParams.w / vFogColor. Moon texture is t1.

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
};

cbuffer CBPerObject : register(b1)
{
	matrix matWorld;
	matrix matWorldViewProj;
	matrix matTexture0;
	matrix matTexture1;
	float4 vDiffuseColor;
	float4 vSkyTint;
	float4 vMaterialParams;
	float4 vEmissiveColor;
	float4 vSpecularColor;
	float4 vPBRParams;
	float4 vRenderFlags;
	float4 vParticleColor;
	float4 vParticleParams;
};

Texture2D moonTex : register(t1);
SamplerState moonSam : register(s1);

struct PSInput
{
	float4 position : SV_Position;
	float4 color : COLOR0;
	float2 texCoord : TEXCOORD0;
	float2 texCoord2 : TEXCOORD1;
	float3 worldPos : TEXCOORD2;
	float2 screenPos : TEXCOORD3;
	float height : TEXCOORD4;
	float2 localPos : TEXCOORD5;
};

static const float kHashScale = asfloat(0x30000000u);

float HashCorner(int ix, int iy, int seed)
{
	uint h = (uint)seed ^ (uint)(ix * 0x1dde90c9) ^ (uint)(iy * 0x43c42e4d);
	h *= 0x27d4eb2du;
	h *= h;
	h ^= (h << 19);
	return (float)((int)h) * kHashScale;
}

float ValueNoise(float2 p, int seed)
{
	int2 i = int2(floor(p));
	float2 f = frac(p);
	float2 u = f * f * (3.0f - 2.0f * f);
	float a = HashCorner(i.x,     i.y,     seed);
	float b = HashCorner(i.x + 1, i.y,     seed);
	float c = HashCorner(i.x,     i.y + 1, seed);
	float d = HashCorner(i.x + 1, i.y + 1, seed);
	float n = lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
	n = n * 0.444444f + 1.0f;
	float t = trunc(n);
	n = n * 2.0f - t * 2.0f;
	if (n >= 1.0f)
		n = 2.0f - n;
	return n - 0.5f;
}

float Fbm5(float2 p, int seed0)
{
	float acc = 0.0f;
	float amp = 0.571429f;
	int seed = seed0;
	[unroll]
	for (int i = 0; i < 5; ++i)
	{
		acc += ValueNoise(p, seed) * amp;
		p += p;
		amp *= 0.5f;
		seed += 1;
	}
	return acc;
}

float4 main(PSInput input) : SV_Target
{
	float3 v1 = input.worldPos;
	float invLen = rsqrt(max(dot(v1, v1), 1e-8f));
	float3 N = v1 * invLen;
	float up = N.y;
	float time = vTime.x;

	// Ameria stores the from-sun vector: Z is negative while the sun is up.
	// Prisma dayAmt uses that sign as-is. Flipping it paints the day sky black.
	float3 sunIn = vSunDirection.xyz;
	float sunLen = length(sunIn);
	float3 sun = sunLen > 1e-4f ? sunIn / sunLen : float3(0.2f, 0.2f, -0.9f);
	bool sunOn = vSunDirection.w > 0.01f;
	float3 sunDisc = float3(-sun.x, -sun.z, sun.y);

	float upCos = max(cos(up * 1.570796f), 0.0f);
	float3 sky = upCos * float3(-0.30f, -0.20f, 0.0f) + float3(0.40f, 0.80f, 1.0f);

	float sunsetW = max(0.5f - abs(sun.z), 0.0f) * 2.0f;
	float3 toSun = N + float3(sun.x, sun.z, -sun.y);
	float disc = max(1.0f - dot(toSun, toSun), 0.0f);
	float horT = upCos + 0.5f;
	float3 horizon = horT * float3(-0.12f, 0.08f, 0.10f) + float3(0.92f, 0.90f, 0.94f);
	float mixD = sunsetW * disc;
	float3 band = mixD * (float3(1.0f, 0.94f, 0.96f) - horizon) + horizon;
	sky = sunsetW * 0.28f * (band - sky) + sky;

	float dayAmt = saturate((sun.z + 0.30f) * 2.0f);
	float3 warm = upCos * float3(-0.005f, 0.0f, -0.010f) + float3(0.010f, 0.005f, 0.030f);
	sky = dayAmt * (warm - sky) + sky;

	[branch]
	if (up > 0.0f && dayAmt > 0.0f)
	{
		float3 g = floor(float3(N.y, N.x, N.z) * float3(5.0f, 300.0f, 300.0f));
		uint h = (uint)(g.x * 443.897f + g.y * 441.423f + g.z * 437.195f);
		h *= 0x27d4eb2du;
		h *= h;
		h ^= (h << 19);
		float hv = frac((float)((int)h) * kHashScale + 0.5f);
		if (hv > 0.975f)
		{
			float tw = 0.70f + 0.30f * sin(time * 3.0f + hv * 100.0f);
			float k = saturate((hv - 0.975f) * 40.0f);
			k = k * k * tw * dayAmt;
			sky += k * float3(1.0f, 1.0f, 1.0f);
		}
	}

	float3 moonDir = normalize(float3(-sun.x, -0.15f, -sun.z));
	float3 toMoon = N - moonDir;
	float moonDist = length(toMoon);
	float moonFade = saturate((up + 0.02f) * 10.0f);
	moonFade = moonFade * moonFade * (3.0f - 2.0f * moonFade);
	float glow = exp(-moonDist * moonDist * 100.187f) * dayAmt * moonFade;
	sky += glow * float3(0.06f, 0.07f, 0.12f);
	[branch]
	if (moonDist < 0.045f)
	{
		float2 muv = float2(atan2(toMoon.x, toMoon.z) * 0.159155f + time * 0.003491f, toMoon.y * 0.318310f + 0.5f);
		float3 mc = moonTex.Sample(moonSam, frac(muv)).rgb;
		float edge = saturate((1.0f - moonDist / 0.045f) * 4.0f);
		edge = edge * edge * (3.0f - 2.0f * edge);
		sky = lerp(sky, mc * 0.70f + sky * 0.30f, edge * moonFade);
	}

	[branch]
	if (sunOn)
	{
		float nd = max(dot(N, sunDisc), 0.0f);
		float hf = saturate((up + 0.02f) * 14.285714f);
		hf = hf * hf * (3.0f - 2.0f * hf);
		float sunScale = max(1.0f - abs(sun.z) * 3.0f, 0.0f);
		float3 wide = float3(0.50f, 0.90f, 0.80f);
		float3 tight = float3(1.0f, 0.90f, 0.40f);
		float a = pow(nd, 20.0f);
		float b = pow(nd, 150.0f);
		float c = pow(nd, 1500.0f);
		float open = 1.0f - dayAmt;
		sky += wide * 0.40f * a * hf * sunScale * open;
		sky += tight * 0.80f * b * hf * open;
		sky += tight * 3.0f * c * hf * open;
	}

	if (up < 0.0f)
	{
		float g = saturate(up * -6.666667f);
		g = g * g * (3.0f - 2.0f * g);
		float3 ground = dayAmt * float3(0.010f, -0.695f, -0.770f) + float3(0.0f, 0.700f, 0.800f);
		sky = lerp(sky, ground, g);
	}

	[branch]
	if (up > 0.0f)
	{
		float2 baseUV = float2(N.x, N.z) / (up + 0.5f);
		float2 uv1 = (baseUV + time * float2(0.019021f, 0.006180f)) * 0.50f;
		float2 uv2 = (baseUV + time * float2(0.016421f, 0.005886f)) * 0.75f;
		float2 uv3 = baseUV + time * float2(0.015177f, 0.004345f);

		// ASM dp2 doubles noise*amp, then the mad multiplies by 0.5.
		// Fbm5 is the undoubled sum, so the bias is added, not halved again.
		float n1 = Fbm5(uv1, 0) + 0.5f;
		float n2 = Fbm5(uv2, 1) + 0.5f;
		float n3 = Fbm5(uv3, 2) + 0.35f;

		float c3 = saturate(n3 * 2.0f);
		float c3s = c3 * c3 * (3.0f - 2.0f * c3);
		float n2b = saturate((c3s * 0.20f + n2 - 0.38f) * 2.0f);
		float n2s = n2b * n2b * (3.0f - 2.0f * n2b);
		float n1b = saturate((n2s * 0.44f + n1 - 0.38f) * 2.0f);
		float n1s = n1b * n1b * (3.0f - 2.0f * n1b);

		float w2 = n2s * 1.10f;
		float w1 = n1s * 1.20f;
		float cover = saturate(c3s + w1 + w2);
		cover *= saturate(abs(up) * 4.0f);

		float3 cloud = w2 * (float3(0.97f, 0.97f, 0.99f) - n1s * 1.20f) + w1;
		cloud = lerp(cloud, float3(0.94f, 0.95f, 0.98f), c3s);
		cloud = lerp(cloud, float3(0.96f, 0.97f, 1.0f), w1);
		float sunLow = pow(saturate(1.0f - dayAmt), 5.0f);
		cloud = lerp(cloud, float3(1.0f, 0.86f, 0.78f), sunLow * 0.25f);
		cloud = lerp(cloud, float3(1.0f, 0.96f, 0.97f), sunsetW * 0.18f);
		sky = lerp(sky, cloud, saturate(cover));
	}

	[branch]
	if (vFogParams.w >= 0.5f)
	{
		float fogT = saturate((up + 0.02f) * 20.0f);
		float fogS = fogT * fogT * (3.0f - 2.0f * fogT);
		float fog = (1.0f - fogS) * 0.70f;
		sky = lerp(sky, saturate(vFogColor.rgb), fog);
	}

	return float4(saturate(sky), 1.0f);
}
