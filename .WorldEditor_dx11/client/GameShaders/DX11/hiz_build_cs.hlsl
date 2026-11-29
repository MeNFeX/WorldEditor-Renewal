// v133 Hi-Z pyramid (ATH64): farthest depth per region of the scene depth
// buffer, built once per frame after the world pass. Next frame the grass cull
// (grass_cull_cs.hlsl) and the tree cull (CPU readback) skip what was fully
// behind that depth.
//
// Mode 0: source = full-res depth, one texel = 8x8 pixels.
// Mode 1: source = previous mip, one texel = 2x2 texels.
// The last row / column of a level also takes the remainder of odd sizes, so
// every source pixel is covered (the pyramid stays conservative).

cbuffer CBHiZ : register(b0)
{
	uint4 hizSize; // x, y = destination size, z, w = source size
	uint4 hizMode; // x = 0 depth -> mip 0, 1 mip -> mip
};

Texture2D<float> SrcDepth : register(t0);
RWTexture2D<float> DstHiZ : register(u0);

[numthreads(8, 8, 1)]
void CSMain(uint3 id : SV_DispatchThreadID)
{
	if (id.x >= hizSize.x || id.y >= hizSize.y)
		return;
	const uint scale = (hizMode.x == 0) ? 8u : 2u;
	const uint2 first = id.xy * scale;
	uint2 last = first + scale;
	if (id.x == hizSize.x - 1)
		last.x = hizSize.z;
	if (id.y == hizSize.y - 1)
		last.y = hizSize.w;
	last = min(last, hizSize.zw);
	float farthest = 0.0f;
	for (uint y = first.y; y < last.y; ++y)
		for (uint x = first.x; x < last.x; ++x)
			farthest = max(farthest, SrcDepth.Load(int3(x, y, 0)));
	DstHiZ[id.xy] = farthest;
}
