// Damaris Atmosphere SkyPS (simplified) — physical sky + sun/moon discs + haze.
// Full LUT cloud march lives in atmosphere_clouds_ps.hlsl.

cbuffer CBAtmosphere : register(b0)
{
	float4 g_sun;       // xyz dir, w intensity
	float4 g_moon;      // xyz dir, w intensity
	float4 g_rayleigh;  // rgb scatter, w unused
	float4 g_ozone;     // rgb ozone, w mie
	float4 g_ground;    // rgb albedo, w unused
	float4 g_sunTint;   // rgb + exposure
	float4 g_horizon;   // rgb horizon
	float4 g_night;     // rgb night fill
	float4 g_camera;    // xy world km, z frame, w altitude km
	float4 g_fog;       // xyz color, w density
	float4 g_target;    // xy size, zw 1/size
};

struct PS_INPUT
{
	float4 Position : SV_POSITION;
	float2 UV       : TEXCOORD0;
	float3 Ray      : TEXCOORD1;
};

static const float PI = 3.14159265f;
static const float GROUND_RADIUS = 6360.0f;
static const float TOP_RADIUS = 6460.0f;

float PhaseHG(float g, float cosTheta)
{
	float g2 = g * g;
	return (1.0f - g2) / (4.0f * PI * pow(max(1.0f + g2 - 2.0f * g * cosTheta, 1e-4f), 1.5f));
}

float3 ToneChannel3(float3 x)
{
	x = max(0.0f, x);
	float3 n = (x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f);
	return pow(saturate(n), 1.0f / 2.2f);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float3 dir = normalize(input.Ray);
	float cosSun = saturate(dot(dir, normalize(g_sun.xyz)));
	float cosMoon = saturate(dot(dir, normalize(g_moon.xyz)));

	float elev = dir.z;
	float3 zenith = g_rayleigh.rgb * 1.8f;
	float3 horizon = g_horizon.rgb;
	float3 sky = lerp(horizon, zenith, saturate(elev * 0.85f + 0.15f));
	sky *= exp(-g_ozone.w * saturate(1.0f - elev) * 1.5f);

	float sunDisc = pow(cosSun, 1800.0f) * g_sun.w;
	float moonDisc = pow(cosMoon, 2200.0f) * g_moon.w;
	sky += g_sunTint.rgb * sunDisc * 8.0f;
	sky += float3(0.55f, 0.62f, 0.85f) * moonDisc * 2.5f;

	float mie = PhaseHG(0.76f, cosSun) * g_sun.w * 0.15f;
	sky += g_sunTint.rgb * mie;

	sky = lerp(sky, g_night.rgb, saturate(-g_sun.z) * 0.85f);
	sky = ToneChannel3(sky * max(g_sunTint.w, 0.2f));
	sky = 1.0f - (1.0f - sky) * (1.0f - g_night.rgb * 0.15f);
	return float4(saturate(sky), 1.0f);
}
