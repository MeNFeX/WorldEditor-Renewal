// v133 grass GPU cull (ATH64). Runs once per frame over the grass carpet
// instance buffer and keeps every tuft that grass_vs.hlsl would actually
// draw, sorted into one of three blade-LOD buckets. The draws then fetch only
// those tufts (DrawIndexedInstancedIndirect) with 24 / 16 / 8 blades of the
// rank-sorted tuft mesh.
//
// v134: order-preserving compaction instead of AppendStructuredBuffer. The
// carpet is planted near -> far (ring walk); Append scrambled that order, so
// far tufts were drawn before near ones and under 8x MSAA every hidden blade
// still ran the pixel shader (no early-Z). Three passes, same entry file:
//   CSMain    - test each tuft, store its bucket, count per 256-tuft group
//   CSScan    - one group: exclusive prefix of the group counts + draw args
//   CSCompact - stable in-group prefix, copy each kept tuft to its slot
//
// Every test is the same as in grass_vs.hlsl but with extra slack, so a tuft
// the vertex shader would show is never dropped here; the VS still does its
// own exact tests on what survives. Keep the numbers in sync with grass_vs.

struct GrassInstance
{
	float4 r0;
	float4 r1;
	float4 r2;
	float4 r3;
};

cbuffer CBGrassCull : register(b0)
{
	row_major float4x4 matViewProj; // world is identity for the grass draw
	float4 cullCam;   // xyz = camera position, w = tuft count
	float4 cullFwd;   // xyz = camera forward, w = 1 -> behind-camera test on
	float4 cullFade;  // x = fade end, yz = fade reference XY, w = blades per tuft
	float4 cullLod;   // x = full blade count limit of the mid bucket, y = of the far bucket, z = 1 Hi-Z on, w = Hi-Z mips
	// v133 Hi-Z occlusion: the previous frame's farthest-depth pyramid and its camera.
	row_major float4x4 hizViewProj;
	float4 hizEye;    // xyz
	float4 hizInfo;   // x = proj._11, y = proj._22, z = depth width, w = depth height
};

StructuredBuffer<GrassInstance> SrcTufts : register(t0);
Texture2D<float> HiZ : register(t1);

// Tuft sphere completely behind last frame's depth? Off the old screen or at the
// near plane = unknown = keep it.
bool HiZOccluded(float3 c, float r)
{
	const float4 cc = mul(float4(c, 1.0f), hizViewProj);
	if (cc.w - r < 30.0f)
		return false;
	const float3 toEye = hizEye.xyz - c;
	const float len = length(toEye);
	if (len <= r * 1.05f)
		return false;
	const float4 nc = mul(float4(c + toEye * (r / len), 1.0f), hizViewProj);
	if (nc.w <= 1.0f)
		return false;
	const float zNear = nc.z / nc.w;
	if (zNear <= 0.0f)
		return false;
	const float2 ndc = cc.xy / cc.w;
	const float2 rad = r * abs(hizInfo.xy) / cc.w * 1.25f;
	const float2 uvMin = float2(ndc.x - rad.x, -(ndc.y + rad.y)) * 0.5f + 0.5f;
	const float2 uvMax = float2(ndc.x + rad.x, -(ndc.y - rad.y)) * 0.5f + 0.5f;
	if (any(uvMin < 0.0f) || any(uvMax > 1.0f))
		return false;
	const float2 pxMin = uvMin * hizInfo.zw;
	const float2 pxMax = uvMax * hizInfo.zw;
	// Level where the rectangle spans at most ~2 texels (mip m texel = 8 * 2^m px).
	const float extent = max(pxMax.x - pxMin.x, pxMax.y - pxMin.y) / 8.0f;
	const uint mip = (uint)clamp(ceil(log2(max(extent, 1.0f))), 0.0f, cullLod.w - 1.0f);
	uint mw, mh, levels;
	HiZ.GetDimensions(mip, mw, mh, levels);
	const float texelPx = 8.0f * exp2((float)mip);
	const uint2 t0 = min((uint2)(pxMin / texelPx), uint2(mw - 1, mh - 1));
	const uint2 t1 = min((uint2)(pxMax / texelPx), uint2(mw - 1, mh - 1));
	float farthest = 0.0f;
	[loop] for (uint y = t0.y; y <= t1.y && y <= t0.y + 3; ++y)
		[loop] for (uint x = t0.x; x <= t1.x && x <= t0.x + 3; ++x)
			farthest = max(farthest, HiZ.Load(int3(x, y, mip)));
	// Rectangle wider than the 4x4 read: not fully checked -> keep.
	if (t1.x > t0.x + 3 || t1.y > t0.y + 3)
		return false;
	return zNear > farthest + 1e-6f;
}
// v134 compaction resources (bound for all three passes).
RWStructuredBuffer<GrassInstance> OutFull : register(u0);
RWStructuredBuffer<GrassInstance> OutMid  : register(u1);
RWStructuredBuffer<GrassInstance> OutFar  : register(u2);
RWStructuredBuffer<uint> TuftBucket       : register(u3); // 0 full, 1 mid, 2 far, 3 dropped
RWStructuredBuffer<uint4> GroupInfo       : register(u4); // counts (CSMain) -> offsets (CSScan)
RWByteAddressBuffer DrawArgs              : register(u5); // 3 x DrawIndexedInstanced args

#define GRASS_CULL_GROUP 256
#define GRASS_SCAN_GROUPS 512 // GRASS_GPU_BUFFER_CAP / GRASS_CULL_GROUP

// Bucket of tuft i, or 3 when the VS would not draw it.
uint GrassBucket(uint i)
{
	GrassInstance inst = SrcTufts[i];
	float3 pivot = inst.r3.xyz;

	// Same far sink as the VS (distant terrain LOD).
	const float dEyeXY = length(pivot.xy - cullCam.xy);
	pivot.z -= saturate((dEyeXY - 2200.0f) / 5200.0f) * 30.0f;

	// Behind the camera (VS: < -140).
	if (cullFwd.w > 0.5f && dot(pivot - cullCam.xyz, cullFwd.xyz) < -260.0f)
		return 3u;

	// Off screen (VS: |ndc.x| > 1.22, ndc.y < -1.28 or > 1.22).
	const float4 clipPivot = mul(float4(pivot, 1.0f), matViewProj);
	if (clipPivot.w > 1.0f)
	{
		const float2 ndc = clipPivot.xy / clipPivot.w;
		if (ndc.x < -1.45f || ndc.x > 1.45f || ndc.y < -1.55f || ndc.y > 1.45f)
			return 3u;
	}

	// Distance fade (VS: appear = 1 - smoothstep(fadeStart, fadeEnd, d) < 0.01).
	if (length(pivot.xy - cullFade.yz) > cullFade.x + 150.0f)
		return 3u;

	// Hidden behind a hill / house / tree last frame (sphere around the whole
	// tuft incl. wind sway and the walk push).
	if (cullLod.z > 0.5f)
	{
		const float bladeH = max(inst.r1.x, 10.0f);
		const float tuftR = max(inst.r1.z, 10.0f);
		if (HiZOccluded(pivot + float3(0.0f, 0.0f, bladeH * 0.5f), tuftR + bladeH))
			return 3u;
	}

	// Blades the VS keeps: rank (q + 0.5) / N <= keep (carpet-edge fade only lowers it).
	const float bladeCount = cullFade.w;
	float keep = 1.0f;
	if (inst.r1.w > 0.5f)
	{
		// 150 units of slack: the CPU camera position may differ a hair from vCameraPos.
		const float dEye = max(length(pivot - cullCam.xyz) - 150.0f, 0.0f);
		keep = lerp(1.0f, 0.25f, smoothstep(1800.0f, 6500.0f, dEye));
		keep *= lerp(0.45f, 1.0f, saturate(inst.r0.w));
	}
	const float blades = floor(keep * bladeCount + 0.5f);
	if (blades < 0.5f)
		return 3u;
	if (blades > cullLod.x)
		return 0u;
	if (blades > cullLod.y)
		return 1u;
	return 2u;
}

groupshared uint gsCount[3];

[numthreads(GRASS_CULL_GROUP, 1, 1)]
void CSMain(uint3 id : SV_DispatchThreadID, uint gi : SV_GroupIndex, uint3 gid : SV_GroupID)
{
	if (gi < 3u)
		gsCount[gi] = 0u;
	GroupMemoryBarrierWithGroupSync();
	const uint count = (uint)cullCam.w;
	uint b = 3u;
	if (id.x < count)
	{
		b = GrassBucket(id.x);
		TuftBucket[id.x] = b;
		if (b < 3u)
		{
			uint dummy;
			InterlockedAdd(gsCount[b], 1u, dummy);
		}
	}
	GroupMemoryBarrierWithGroupSync();
	if (gi == 0u)
		GroupInfo[gid.x] = uint4(gsCount[0], gsCount[1], gsCount[2], 0u);
}

groupshared uint3 gsScan[2][GRASS_SCAN_GROUPS];

[numthreads(GRASS_SCAN_GROUPS, 1, 1)]
void CSScan(uint gi : SV_GroupIndex)
{
	const uint count = (uint)cullCam.w;
	const uint groups = min((count + GRASS_CULL_GROUP - 1u) / GRASS_CULL_GROUP, (uint)GRASS_SCAN_GROUPS);
	const uint3 v = (gi < groups) ? GroupInfo[gi].xyz : uint3(0u, 0u, 0u);
	uint src = 0u;
	gsScan[0][gi] = v;
	GroupMemoryBarrierWithGroupSync();
	[unroll] for (uint off = 1u; off < GRASS_SCAN_GROUPS; off <<= 1u)
	{
		uint3 x = gsScan[src][gi];
		if (gi >= off)
			x += gsScan[src][gi - off];
		gsScan[src ^ 1u][gi] = x;
		src ^= 1u;
		GroupMemoryBarrierWithGroupSync();
	}
	const uint3 incl = gsScan[src][gi];
	if (gi < groups)
		GroupInfo[gi] = uint4(incl - v, 0u);
	if (gi == GRASS_SCAN_GROUPS - 1u)
	{
		// Instance count of DrawIndexedInstanced args i sits at byte i * 20 + 4.
		DrawArgs.Store(4u, incl.x);
		DrawArgs.Store(24u, incl.y);
		DrawArgs.Store(44u, incl.z);
	}
}

groupshared uint gsLocal[2][GRASS_CULL_GROUP];

[numthreads(GRASS_CULL_GROUP, 1, 1)]
void CSCompact(uint3 id : SV_DispatchThreadID, uint gi : SV_GroupIndex, uint3 gid : SV_GroupID)
{
	const uint count = (uint)cullCam.w;
	const uint b = (id.x < count) ? TuftBucket[id.x] : 3u;
	// Three 10-bit counters in one uint (a group holds at most 256 of each).
	const uint packed = (b < 3u) ? (1u << (b * 10u)) : 0u;
	uint src = 0u;
	gsLocal[0][gi] = packed;
	GroupMemoryBarrierWithGroupSync();
	[unroll] for (uint off = 1u; off < GRASS_CULL_GROUP; off <<= 1u)
	{
		uint x = gsLocal[src][gi];
		if (gi >= off)
			x += gsLocal[src][gi - off];
		gsLocal[src ^ 1u][gi] = x;
		src ^= 1u;
		GroupMemoryBarrierWithGroupSync();
	}
	if (b >= 3u)
		return;
	const uint excl = gsLocal[src][gi] - packed;
	const uint4 base = GroupInfo[gid.x];
	const uint local = (excl >> (b * 10u)) & 1023u;
	const GrassInstance inst = SrcTufts[id.x];
	if (b == 0u)
		OutFull[base.x + local] = inst;
	else if (b == 1u)
		OutMid[base.y + local] = inst;
	else
		OutFar[base.z + local] = inst;
}
