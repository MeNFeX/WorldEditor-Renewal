// mesh_skinned_inst_vs.hlsl — VS_PNTSkinnedInst (Ameria)
// Instanced GPU skinning: bone palettes @ t7 = Granny composites (NO world bake).
// Instance worlds @ b8 = actor world (same as mesh_skinned_vs: v*B then *W).
// sharedSinglePose: one donor palette + per-instance remapped worlds.
// Bone layout matches mesh_skinned_vs / CS deform (Granny row-major).

#define MAX_LIGHTS 16
#define MAX_BONES 256
#define MAX_INSTANCES 256

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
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

cbuffer CBLighting : register(b2)
{
	float4 lights_pad[MAX_LIGHTS * 4];
	float4 globalAmbient;
	int numActiveLights;
	int3 _padLighting;
};

cbuffer CBInstanceWorlds : register(b8)
{
	row_major float4x4 instanceWorlds[MAX_INSTANCES];
};

cbuffer CBSkinnedInstMeta : register(b9)
{
	uint bonesPerPose;
	uint sharedSinglePose;
	uint forceDiffuseOnly;
	uint paletteBase; // offset into t7 mega bone buffer (1 Map/frame)
};

struct BoneMat { row_major float4x4 m; };
StructuredBuffer<BoneMat> g_BonePalettes : register(t7);

struct VS_INPUT
{
	float3 Position     : POSITION;
	float3 Normal       : NORMAL;
	float2 TexCoord     : TEXCOORD0;
	float4 BlendWeights : BLENDWEIGHT;
	uint4  BlendIndices : BLENDINDICES;
	uint   InstID       : SV_InstanceID;
};

struct VS_OUTPUT
{
	float4 Position    : SV_POSITION;
	float3 WorldPos    : TEXCOORD0;
	float3 WorldNorm   : TEXCOORD1;
	float2 TexCoord    : TEXCOORD2;
	float  FogFactor   : TEXCOORD3;
	float2 ShadowCoord : TEXCOORD4;
};

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;

	uint inst = input.InstID;
	if (inst >= MAX_INSTANCES)
		inst = 0;

	uint boneStride = bonesPerPose;
	if (boneStride == 0 || boneStride > MAX_BONES)
		boneStride = MAX_BONES;

	int boneBase = (sharedSinglePose != 0)
		? (int)paletteBase
		: (int)(paletteBase + inst * boneStride);
	float4 skinnedPos = 0.0;
	float3 skinnedNormal = 0.0;
	float4 inputPos = float4(input.Position, 1.0);
	// Track only weights that actually hit a palette slot. Dropped high indices
	// (truncated upload) used to leave skinnedPos≈0 while totalWeight stayed high.
	float appliedWeight = 0.0;

	[unroll]
	for (int i = 0; i < 4; i++)
	{
		float weight = input.BlendWeights[i];
		if (weight > 0.0)
		{
			uint boneIndex = input.BlendIndices[i];
			if (boneIndex < boneStride)
			{
				row_major float4x4 bone = g_BonePalettes[boneBase + (int)boneIndex].m;
				skinnedPos += weight * mul(inputPos, bone);
				skinnedNormal += weight * mul(input.Normal, (float3x3)bone);
				appliedWeight += weight;
			}
		}
	}

	if (appliedWeight < 0.001)
	{
		skinnedPos = inputPos;
		skinnedNormal = input.Normal;
	}
	else
	{
		skinnedPos /= appliedWeight;
		skinnedPos.w = 1.0;
		float nlen = length(skinnedNormal);
		skinnedNormal = (nlen > 0.0001) ? (skinnedNormal / nlen) : input.Normal;
	}

	// Keep row_major — casting to default float4x4 inserts an implicit transpose,
	// so mul(v, W) applied W^T and exploded large tree meshes into spikes.
	row_major float4x4 instWorld = instanceWorlds[inst];
	float4 worldPos = mul(skinnedPos, instWorld);

	output.Position = mul(worldPos, mul(matView, matProjection));
	output.WorldPos = worldPos.xyz;
	// Same row-vector convention as bone skinning (not mul(M, n)).
	output.WorldNorm = normalize(mul(skinnedNormal, (float3x3)instWorld));
	output.TexCoord = input.TexCoord;
	output.FogFactor = length(worldPos.xyz - vCameraPos.xyz);
	output.ShadowCoord = float2(0, 0);
	return output;
}
