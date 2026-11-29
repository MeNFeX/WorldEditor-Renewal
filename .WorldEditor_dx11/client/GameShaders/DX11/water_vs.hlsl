cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
	float4 vShadowParams;
	float4 vCascadeSplits;
	matrix matShadowBig;
	matrix matShadowLocal;
	matrix matShadowMid;
	matrix matShadowFar;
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

struct VS_INPUT
{
	float3 Position : POSITION;
	float4 Color    : COLOR0;
};

struct VS_OUTPUT
{
	float4 Position            : SV_POSITION;
	float4 Diffuse             : COLOR0;
	float2 UV                  : TEXCOORD0;
	float3 Normal              : TEXCOORD1;
	float4 FlatWorld           : TEXCOORD2;
	float4 LightViewPosition2  : TEXCOORD3;
	float4 WorldPos            : TEXCOORD4;
	float3 ScreenPos           : TEXCOORD5;
};

// Geometric swell = the two LONGEST waves of water_ps WaterWaveField (same dirs,
// lengths, speeds, frac phase). Short waves stay per-pixel only: the water grid
// is too coarse for them, and sampling them per vertex made the surface change
// shape whenever the patch LOD changed (looked like the texture "reset").
static const float2 kWaveDirVS[2] = { float2(0.96f, 0.28f), float2(-0.55f, 0.83f) };
static const float  kWaveLenVS[2] = { 1150.0f, 640.0f };
static const float  kWaveAmpVS[2] = { 2.10f, 1.25f };

float WaveHeight(float2 xy, float t, float amp, float waterDiffuse)
{
	if (amp < 0.02f)
		return 0.0f;
	float h = 0.0f;
	[unroll] for (int i = 0; i < 2; ++i)
	{
		const float k = 6.2831853f / kWaveLenVS[i];
		const float omega = sqrt(981.0f * k) * 0.78f;
		const float period = 6.2831853f / omega;
		const float ph = k * dot(kWaveDirVS[i], xy) - frac(t / period) * 6.2831853f;
		h += kWaveAmpVS[i] * sin(ph);
	}
	h *= amp * 0.60f * waterDiffuse;
	return clamp(h, -2.15f, 2.15f);
}

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;

	float amp = clamp(vParticleParams.y, 0.0f, 1.50f);
	float t = vTime.x;

	float4 flatWorld = mul(float4(input.Position, 1.0f), matWorld);

	float waterDiffuse;
	if (input.Color.a > 0.7f)
		waterDiffuse = 1.0f;
	else
		waterDiffuse = min(input.Color.a / 4.0f, 1.0f);

	// Shading normal is computed per pixel in water_ps; VS only displaces.
	float h = WaveHeight(flatWorld.xy, t, amp, waterDiffuse);
	float3 waveN = float3(0.0f, 0.0f, 1.0f);

	float4 worldPos = flatWorld;
	// Mean slightly under pier decks; trough/crest must not flip pontoons.
	worldPos.z += h - 1.20f;

	float4 flatClip = mul(mul(flatWorld, matView), matProjection);
	float invW = 1.0f / max(abs(flatClip.w), 1e-5f);

	output.Position = mul(mul(worldPos, matView), matProjection);
	output.ScreenPos = flatClip.xyz * invW;
	output.WorldPos = worldPos;
	output.FlatWorld = flatWorld;
	output.Normal = waveN;
	output.LightViewPosition2 = 0;
	output.Diffuse = input.Color;

	float2 uvScale = float2(matTexture0._11, matTexture0._22);
	if (abs(uvScale.x) < 1e-8f)
		uvScale = float2(0.0025f, -0.0025f);
	output.UV = flatWorld.xy * uvScale;
	return output;
}
