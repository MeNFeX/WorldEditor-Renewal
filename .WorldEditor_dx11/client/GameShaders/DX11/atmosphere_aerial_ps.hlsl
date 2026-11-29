// Damaris AerialPerspectivePS — fog/inscatter along view ray (screen pass).

cbuffer CBAerial : register(b0)
{
	float4 g_sun;
	float4 g_rayleigh;
	float4 g_fog;
	float4 g_camera;
	float4 g_projection; // x=1/P00, y=1/P11, z=P32, w=P22-ish helpers
	float4 g_viewport;   // xy offset, zw 1/size
};

Texture2D SceneColor : register(t0);
Texture2D<float> SceneDepth : register(t1);
SamplerState samLinear : register(s0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 UV : TEXCOORD0;
};

float LinearDepth(float d)
{
	return g_projection.w / max(d + g_projection.z, 1e-5f);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 uv = input.UV;
	float3 color = SceneColor.Sample(samLinear, uv).rgb;
	float deviceZ = SceneDepth.Sample(samLinear, uv).r;
	float depth = LinearDepth(deviceZ);
	if (deviceZ >= 0.9999f)
		return float4(color, 1.0f);

	float dens = g_fog.w;
	float fogAmt = saturate(1.0f - exp(-depth * dens * 0.00015f));
	float3 inscatter = g_rayleigh.rgb * fogAmt * (0.35f + 0.65f * saturate(g_sun.z));
	float3 fogCol = lerp(g_fog.rgb, inscatter, 0.45f);
	color = lerp(color, fogCol, fogAmt);
	return float4(saturate(color), 1.0f);
}
