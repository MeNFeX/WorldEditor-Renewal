
#define NUM_WIND_MATRICES 4

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
	float4 vShadowParams; // w = Specular Light Intensity 0..2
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

// SpeedTree-specific constant buffer
cbuffer CBSpeedTree : register(b3)
{
	row_major matrix matWindMatrices[NUM_WIND_MATRICES];  // Wind rotation matrices (row-major)
	float4 vTreePos;                             // Tree world position
	float4 vLeafTables[48];                      // Leaf billboard tables
	float4 vLeafLightingAdj;
	float4 vLightDir;
	float4 vLightDiffuse;
	float4 vLightAmbient;
	float4 vMaterialDiffuse;
	float4 vMaterialAmbient;
	float4 vSpeedTreeFog;
	float4 vLeafBillboardRot[3];
	int nNumLeafTables;
	int3 _padST;
};

struct VS_INPUT
{
	float3 Position   : POSITION;
	float4 Color      : COLOR0;
	float2 TexCoord   : TEXCOORD0;
	float2 WindData   : TEXCOORD2;
};

struct VS_OUTPUT
{
	float4 Position  : SV_POSITION;
	float4 Color     : COLOR0;
	float2 TexCoord  : TEXCOORD0;
	float  FogFactor : TEXCOORD1;
	float3 WorldPos  : TEXCOORD2;
};

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;

	float3 localPos = input.Position;
	int windIdx = (int)(input.WindData.x * 0.25f + 0.5f);
	if (windIdx < 0)
		windIdx = 0;
	if (windIdx > 3)
		windIdx = 3;
	float windW = saturate(input.WindData.y);
	float3 winded = mul(float4(localPos, 1.0f), matWindMatrices[windIdx]).xyz;
	float3 animatedPos = lerp(localPos, winded, windW);

	float4 worldPos = float4(animatedPos + vTreePos.xyz, 1.0f);
	float4 viewPos = mul(worldPos, matView);
	output.Position = mul(viewPos, matProjection);

	output.Color = input.Color;

	// Pass texture coordinates
	output.TexCoord = input.TexCoord;

	// Height-based atmospheric fog
	// Horizontal range — fog in the distance
	output.FogFactor = length(worldPos.xyz - vCameraPos.xyz);
	output.WorldPos = worldPos.xyz;

	return output;
}
