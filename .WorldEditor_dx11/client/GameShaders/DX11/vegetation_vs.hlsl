// Custom vegetation — GPU instanced trees with procedural wind (DX11 SM 5.0)
// Instance matrices via VTF t8 (same packing as mesh_vtf_vs).
// Wind phase stored in instance row0.w; height-based weight on local Z.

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
	float4 vMaterialParams; // y=foliage material
	float4 vEmissiveColor;
	float4 vSpecularColor;
	float4 vPBRParams;
	float4 vRenderFlags;
	float4 vParticleColor;
	float4 vParticleParams;
};

struct Light
{
	float4 Position;
	float4 Direction;
	float4 Color;
	float4 Attenuation;
};

cbuffer CBLighting : register(b2)
{
	Light lights[16];
	float4 globalAmbient;
	int numActiveLights;
	int3 _padLighting;
};

// v130: GM "Surface Maps" tuning (CShaderManager::BindSurfaceTune, b11).
// Per target 3 float4: A = normal, height, roughness, metallic
//                      B = ao, specular, emissive, sss
//                      C = opacity, displacement, -, -
// sfControl.x = 1 when bound (else every factor reads as 1), y = debug view.
cbuffer CBSurfaceTune : register(b11)
{
	float4 sfTerrainA;
	float4 sfTerrainB;
	float4 sfTerrainC;
	float4 sfTreeA;
	float4 sfTreeB;
	float4 sfTreeC;
	// v131 tree extra (F12 Copaci): D = leaf brightness, leaf warmth, translucency, leaf specular
	//                               E = bark brightness, sun, sky light, self-shadow
	//                               F = wind strength, wind direction, wind speed, leaf flutter
	float4 sfTreeD;
	float4 sfTreeE;
	float4 sfTreeF;
	float4 sfControl;
};
float SfTuneK(float v) { return sfControl.x > 0.5f ? v : 1.0f; }
int SfDebugView() { return sfControl.x > 0.5f ? (int)(sfControl.y + 0.5f) : 0; }

Texture2D<float> treeDisplacement : register(t7);
Texture2D<float4> texInstanceData : register(t8);

struct VS_INPUT
{
	float3 Position : POSITION;
	float3 Normal   : NORMAL;
	float2 TexCoord : TEXCOORD0;
	uint   InstanceID : SV_InstanceID;
};

struct VS_OUTPUT
{
	float4 Position   : SV_POSITION;
	float3 WorldPos   : TEXCOORD0;
	float3 WorldNorm  : TEXCOORD1;
	float2 TexCoord   : TEXCOORD2;
	float  FogFactor  : TEXCOORD3;
	float4 InstColor  : TEXCOORD4;
};

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;

	uint baseTexel = input.InstanceID * 4;
	float4 row0 = texInstanceData.Load(int3(baseTexel + 0, 0, 0));
	float4 row1 = texInstanceData.Load(int3(baseTexel + 1, 0, 0));
	float4 row2 = texInstanceData.Load(int3(baseTexel + 2, 0, 0));
	float4 row3 = texInstanceData.Load(int3(baseTexel + 3, 0, 0));

	float windPhase = row0.w;
	row0.w = 0.0f; // restore affine row

	matrix instWorld = matrix(row0, row1, row2, row3);

	// One continuous bend field for the trunk, branches and foliage. Equal
	// local positions stay together across mesh/material boundaries.
	float treeHeight = rcp(max(vEmissiveColor.y, 0.00001f));
	float h = saturate((input.Position.z - vEmissiveColor.x) * vEmissiveColor.y);
	float t = vTime.x;
	float windStrength = clamp(vEmissiveColor.z, 0.0f, 2.0f);
	float gust = 0.48f + 0.27f * sin(t * 0.87f + windPhase)
		+ 0.17f * sin(t * 1.73f - windPhase) + 0.08f * sin(t * 3.14f + windPhase);
	float crosswind = 0.30f * sin(t * 0.63f + windPhase * 1.3f)
		+ 0.11f * sin(t * 2.16f + windPhase * 0.5f);
	float2 tip = windStrength * min(treeHeight * 0.065f, 210.0f)
		* (float2(0.94f, 0.34f) * gust + float2(-0.34f, 0.94f) * crosswind);
	float3 localPos = input.Position;
	uint width, height, levels;
	treeDisplacement.GetDimensions(0, width, height, levels);
	if (width > 0)
	{
		uint mip = min(levels - 1, 2u);
		uint2 size = max(uint2(width, height) >> mip, 1u);
		float displacement = treeDisplacement.Load(int3(uint2(frac(input.TexCoord) * size), mip));
		localPos += input.Normal * (displacement - 0.5f)
			* (vMaterialParams.y > 0.5f ? 0.45f : 1.25f) * smoothstep(0.0f, 0.2f, h)
			* SfTuneK(sfTreeC.y); // v130: GM Displacement
	}
	localPos.xy += tip * (h * h);
	float3 localNormal = input.Normal;
	localNormal.z -= dot(localNormal.xy, tip) * (2.0f * h * vEmissiveColor.y);

	float4 worldPos = mul(float4(localPos, 1.0f), instWorld);
	float4 viewPos = mul(worldPos, matView);
	output.Position = mul(viewPos, matProjection);
	output.WorldPos = worldPos.xyz;
	output.WorldNorm = normalize(mul(localNormal, (float3x3)instWorld));
	output.TexCoord = input.TexCoord;
	output.InstColor = float4(1, 1, 1, 1);
	output.FogFactor = length(worldPos.xyz - vCameraPos.xyz);
	return output;
}
