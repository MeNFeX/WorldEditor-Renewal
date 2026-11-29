// mesh_deform_cs.hlsl — Vestige-style GPU skinning (compute)
// Adapted for Ameria: CB header @ b0, bone matrices @ b3 (same as mesh_skinned_vs)
// Input t0: 48-byte packed PWNT, Output u0: TPNTVertex raw (32 bytes)

struct MeshDeformInVert
{
	float3 position;
	uint   boneIndices;   // 4x uint8
	float3 normal;
	uint   boneWeights;   // 4x uint8 (0..255)
	float2 uv;
	float2 _pad;
};

cbuffer CBMeshDeformHeader : register(b0)
{
	uint baseVertexIndex;
	uint vertexCount;
	uint2 _padHeader;
};

#define MAX_BONES 256
cbuffer CBSkinning : register(b3)
{
	row_major float4x4 boneMatrices[MAX_BONES];
};

StructuredBuffer<MeshDeformInVert> g_InputVerts : register(t0);
RWByteAddressBuffer                g_OutputPNT  : register(u0);

[numthreads(64, 1, 1)]
void CSMain(uint3 DTid : SV_DispatchThreadID)
{
	if (DTid.x >= vertexCount)
		return;

	uint vertIndex = DTid.x + baseVertexIndex;
	MeshDeformInVert v = g_InputVerts[vertIndex];

	uint4 indices = uint4(
		(v.boneIndices) & 255u,
		(v.boneIndices >> 8) & 255u,
		(v.boneIndices >> 16) & 255u,
		(v.boneIndices >> 24) & 255u);

	float4 weights = float4(
		(float)((v.boneWeights) & 255u),
		(float)((v.boneWeights >> 8) & 255u),
		(float)((v.boneWeights >> 16) & 255u),
		(float)((v.boneWeights >> 24) & 255u)) * (1.0 / 255.0);

	float4 pos4 = float4(v.position, 1.0);
	float4 skinnedPos = 0.0;
	float3 skinnedNrm = 0.0;
	float wsum = 0.0;

	[unroll]
	for (int i = 0; i < 4; ++i)
	{
		float w = weights[i];
		if (w <= 0.0)
			continue;
		uint bone = indices[i];
		if (bone >= MAX_BONES)
			bone = 0;

		skinnedPos += w * mul(pos4, boneMatrices[bone]);
		skinnedNrm += w * mul(v.normal, (float3x3)boneMatrices[bone]);
		wsum += w;
	}

	if (wsum < 0.001)
	{
		skinnedPos = pos4;
		skinnedNrm = v.normal;
	}
	else
	{
		skinnedPos.w = 1.0;
		float nlen = length(skinnedNrm);
		skinnedNrm = (nlen > 0.0001) ? (skinnedNrm / nlen) : v.normal;
	}

	uint byteOffset = vertIndex * 32u;
	g_OutputPNT.Store4(byteOffset, asuint(float4(skinnedPos.xyz, skinnedNrm.x)));
	g_OutputPNT.Store4(byteOffset + 16u, asuint(float4(skinnedNrm.yz, v.uv)));
}
