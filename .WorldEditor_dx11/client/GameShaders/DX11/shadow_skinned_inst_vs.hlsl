// shadow_skinned_inst_vs.hlsl — VS_ShadowDepthSkinnedInst
// Depth-only instanced skinning. Bone/world layout matches mesh_skinned_inst_vs.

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
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
	float  Depth    : TEXCOORD1;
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
	float4 inputPos = float4(input.Position, 1.0);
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
				appliedWeight += weight;
			}
		}
	}

	if (appliedWeight < 0.001)
		skinnedPos = inputPos;
	else
	{
		skinnedPos /= appliedWeight;
		skinnedPos.w = 1.0;
	}

	row_major float4x4 instWorld = instanceWorlds[inst];
	float4 worldPos = mul(skinnedPos, instWorld);
	// Prefer CPU matWorldViewProj (= lightViewProj) for stable shadows.
	output.Position = mul(worldPos, matWorldViewProj);
	output.TexCoord = input.TexCoord;
	output.Depth = output.Position.z / max(output.Position.w, 1e-6);
	return output;
}
