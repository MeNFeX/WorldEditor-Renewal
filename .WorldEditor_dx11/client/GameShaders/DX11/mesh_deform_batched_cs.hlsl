// mesh_deform_batched_cs.hlsl — CS_BatchedDeform (ported from high-FPS DX11 client)
// Same vertex formats as mesh_deform_cs.hlsl (Ameria):
//   Input  t0: MeshDeformInVert 48 bytes
//   Bones  t1: float4x4 palette (entity i at boneOffset)
//   Entity t2: MeshDeformEntityInfo
//   Output u0: TPNTVertex raw 32 bytes (mega buffer)
//   CB     b0: batch params

struct MeshDeformInVert
{
	float3 position;
	uint   boneIndices;
	float3 normal;
	uint   boneWeights;
	float2 uv;
	float2 _pad;
};

struct MeshDeformEntityInfo
{
	uint boneOffset;     // index into g_AllBones (entityIdx * BONES_PER_ENTITY)
	uint dstVertexBase;  // base vertex in mega output buffer
	uint pad0;
	uint pad1;
};

cbuffer CBMeshDeformBatch : register(b0)
{
	uint g_StartVertex;
	uint g_VertexCount;
	uint g_EntityCount;
	uint g_BonesPerEntity;
};

StructuredBuffer<MeshDeformInVert>    g_InputVerts : register(t0);
// Granny composites are uploaded as 64-byte row-major blocks (same as CBSkinning).
struct BoneMat { row_major float4x4 m; };
StructuredBuffer<BoneMat>             g_AllBones   : register(t1);
StructuredBuffer<MeshDeformEntityInfo> g_Entities  : register(t2);
RWByteAddressBuffer                   g_OutputPNT  : register(u0);

// g_StartVertex == MULTI_MESH_MODE: one flat 1D Dispatch(ceil(totalVerts/64)) covers
// entities of DIFFERENT meshes packed back-to-back in the output (no idle groups).
//   g_VertexCount = total vertices of the chunk, ent.dstVertexBase = prefix sum,
//   ent.pad0 = first input vertex of this entity's mesh in the mega input buffer,
//   ent.pad1 = its vertexCount.
// Any other g_StartVertex value = legacy same-mesh 1D layout (unchanged).
#define MULTI_MESH_MODE 0xFFFFFFFFu

[numthreads(64, 1, 1)]
void CSMain(uint3 DTid : SV_DispatchThreadID)
{
	uint entityIdx;
	uint localVid;
	uint srcVertex;
	uint dstVertex;
	MeshDeformEntityInfo ent = (MeshDeformEntityInfo)0;

	if (g_StartVertex == MULTI_MESH_MODE)
	{
		uint globalVid = DTid.x;
		if (globalVid >= g_VertexCount || g_EntityCount == 0)
			return;
		// Largest entity whose dstVertexBase <= globalVid (bases are ascending).
		uint lo = 0;
		uint hi = g_EntityCount - 1;
		[loop]
		while (lo < hi)
		{
			uint mid = (lo + hi + 1) >> 1;
			if (g_Entities[mid].dstVertexBase <= globalVid)
				lo = mid;
			else
				hi = mid - 1;
		}
		entityIdx = lo;
		ent = g_Entities[entityIdx];
		localVid = globalVid - ent.dstVertexBase;
		if (localVid >= ent.pad1)
			return;
		srcVertex = ent.pad0 + localVid;
		dstVertex = globalVid;
	}
	else
	{
		uint globalVid = DTid.x;
		uint totalVertices = g_VertexCount * g_EntityCount;
		if (globalVid >= totalVertices)
			return;
		entityIdx = globalVid / g_VertexCount;
		localVid = globalVid % g_VertexCount;
		ent = g_Entities[entityIdx];
		srcVertex = g_StartVertex + localVid;
		dstVertex = ent.dstVertexBase + g_StartVertex + localVid;
	}

	MeshDeformInVert v = g_InputVerts[srcVertex];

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

	uint boneMax = g_BonesPerEntity;
	if (boneMax == 0)
		boneMax = 256u;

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
		if (bone >= boneMax)
			bone = 0;

		row_major float4x4 boneM = g_AllBones[ent.boneOffset + bone].m;
		skinnedPos += w * mul(pos4, boneM);
		skinnedNrm += w * mul(v.normal, (float3x3)boneM);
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

	uint byteOffset = dstVertex * 32u;
	g_OutputPNT.Store4(byteOffset, asuint(float4(skinnedPos.xyz, skinnedNrm.x)));
	g_OutputPNT.Store4(byteOffset + 16u, asuint(float4(skinnedNrm.yz, v.uv)));
}
