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

// Same CB as color SpeedTree — shadow cast must share live wind matrices.
cbuffer CBSpeedTree : register(b3)
{
	row_major matrix matWindMatrices[NUM_WIND_MATRICES];
	float4 vTreePos;
	float4 vLeafTables[48];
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

Texture2D<float4> texInstanceData : register(t8);

struct VS_INPUT
{
	float3 Position    : POSITION;
	float4 Color       : COLOR0;
	float2 TexCoord    : TEXCOORD0;
	float2 WindData    : TEXCOORD2;
	uint   InstanceID  : SV_InstanceID;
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

	uint baseTexel = input.InstanceID * 4;
	float4 row0 = texInstanceData.Load(int3(baseTexel + 0, 0, 0));
	float4 row1 = texInstanceData.Load(int3(baseTexel + 1, 0, 0));
	float4 row2 = texInstanceData.Load(int3(baseTexel + 2, 0, 0));
	float4 row3 = texInstanceData.Load(int3(baseTexel + 3, 0, 0));
	matrix instWorld = matrix(row0, row1, row2, row3);

	float3 localPos = input.Position;
	int windIdx = (int)(input.WindData.x * 0.25f + 0.5f);
	if (windIdx < 0)
		windIdx = 0;
	if (windIdx > 3)
		windIdx = 3;
	float windW = saturate(input.WindData.y);
	float3 winded = mul(float4(localPos, 1.0f), matWindMatrices[windIdx]).xyz;
	localPos = lerp(localPos, winded, windW);

	float4 worldPos = mul(float4(localPos, 1.0f), instWorld);
	float4 viewPos = mul(worldPos, matView);
	output.Position = mul(viewPos, matProjection);
	output.Color = input.Color;
	output.TexCoord = input.TexCoord;
	output.FogFactor = length(worldPos.xyz - vCameraPos.xyz);
	output.WorldPos = worldPos.xyz;

	return output;
}
