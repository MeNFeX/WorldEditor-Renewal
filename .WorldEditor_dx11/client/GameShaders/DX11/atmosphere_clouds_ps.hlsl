// Damaris-style volumetric cloud sheet (simplified raymarch).
// Uses 2D weather/noise textures; bind noise on t0, weather on t1.

cbuffer CBAtmosphereCloud : register(b0)
{
	float4 g_cloud;      // x coverage, y density, z unused, w detail scale
	float4 g_layer;      // x base km, y thickness, zw scroll
	float4 g_cloudLight; // rgb light, w unused
	float4 g_cloudDir;   // xyz light dir, w observer alt
	float4 g_camera;     // xy world, z frame, w unused
	float4 g_ambientTop;
	float4 g_ambientBottom;
	float4 g_target;     // zw = 1/size
};

Texture2D WeatherTex : register(t0);
Texture2D NoiseTex : register(t1);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 UV       : TEXCOORD0;
	float3 Ray      : TEXCOORD1;
};

float Remap(float v, float l0, float h0, float l1, float h1)
{
	return l1 + (v - l0) * (h1 - l1) / max(h0 - l0, 1e-4f);
}

float CloudDensity(float3 pos, float heightFraction)
{
	float2 uv = pos.xy * 0.0008f + g_layer.zw;
	float weather = WeatherTex.SampleLevel(samLinear, uv, 0).r;
	float noise = NoiseTex.SampleLevel(samLinear, uv * g_cloud.w + g_camera.z * 0.001f, 0).r;
	float shape = Remap(weather, 1.0f - g_cloud.x, 1.0f, 0.0f, 1.0f);
	shape = saturate(shape - noise * 0.35f);
	float heightMask = saturate(Remap(heightFraction, 0.0f, 0.15f, 0.0f, 1.0f)) *
		saturate(Remap(heightFraction, 0.9f, 1.0f, 1.0f, 0.0f));
	return shape * heightMask * g_cloud.y;
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float3 dir = normalize(input.Ray);
	if (dir.z < 0.02f)
		return float4(0, 0, 0, 1);

	float t0 = g_layer.x / max(dir.z, 0.02f);
	float t1 = (g_layer.x + g_layer.y) / max(dir.z, 0.02f);
	float steps = 24.0f;
	float dt = (t1 - t0) / steps;
	float3 lightDir = normalize(g_cloudDir.xyz);
	float transmittance = 1.0f;
	float3 radiance = 0.0f.xxx;

	[loop] for (int i = 0; i < 24; ++i)
	{
		float t = t0 + (i + 0.5f) * dt;
		float3 pos = float3(g_camera.xy, 0.0f) + dir * t;
		float hf = saturate((pos.z - g_layer.x) / max(g_layer.y, 0.001f));
		float d = CloudDensity(pos, hf);
		if (d > 0.001f)
		{
			float3 ambient = lerp(g_ambientBottom.rgb, g_ambientTop.rgb, hf);
			float light = exp(-d * 2.5f) * saturate(dot(float3(0, 0, 1), lightDir) * 0.5f + 0.5f);
			float3 source = g_cloudLight.rgb * light + ambient * 0.35f;
			float absorb = exp(-d * dt * 0.08f);
			radiance += transmittance * (1.0f - absorb) * source;
			transmittance *= absorb;
			if (transmittance < 0.03f)
				break;
		}
	}

	return float4(radiance, transmittance);
}
