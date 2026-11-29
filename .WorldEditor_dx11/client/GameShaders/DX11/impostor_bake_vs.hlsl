// v133 impostor bake (ATH64): renders one SpeedTree wind tree (rest pose)
// into a view tile of the impostor atlas. See CVegetationRendererDX11::BakeImpostor.
// ATH64 SpeedTree Games-wind trees (DX11 SM 5.0)
// Vertex = TPNTWVertex (72 bytes): branch pivots / growth directions / weights
// exported by the SpeedTree mesh packer ATH64_Wind.lua, converted to model space
// by CGrannyModel::__LoadWindTree. Instance matrices via VTF t8 like vegetation_vs
// (row0.w = per-instance wind phase). Wind state from CVegetationRendererDX11 (b12).
// Motion layers, children first: ripple (leaves) -> branch level 2 -> branch level 1
// -> shared trunk bend around the tree base.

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

cbuffer CBTreeWind : register(b12)
{
	float4 wWind;    // xy = world wind direction, z = strength (gusts included), w = time (s)
	float4 wGust;    // x = gust 0..1, y = turbulence 0..1
	float4 wShared;  // x = bend (rad), y = oscillation (rad), z = speed (Hz), w = start height 0..1
	float4 wBranch1; // x = bend (rad), y = oscillation (rad), z = speed (Hz), w = turbulence
	float4 wBranch2; // same as wBranch1 for level-2 branches
	float4 wRipple;  // x = leaf flutter (degrees), y = speed (rad/s), z = shimmer, w = unused
	float4 wTree;    // x = min z, y = 1 / height, z = unused, w = unused
};

Texture2D<float> treeDisplacement : register(t7);
Texture2D<float4> texInstanceData : register(t8);

// v133: 48-byte packed vertex (TPNTWPackedVertex, EterLib/GrpBase.h).
struct VS_INPUT
{
	float3 Position : POSITION;
	float2 TexCoord : TEXCOORD0;
	uint4  PackA    : TEXCOORD1; // normal oct16 | branch-1 pivot+weight half4 | branch-2 pivot.xy half2
	uint3  PackB    : TEXCOORD2; // branch-2 pivot.z+weight half2 | dir1 oct8 ripple AO | dir2 oct8 phase dist
	uint   InstanceID : SV_InstanceID;
};

// Same fields as the old 76-byte vertex, decoded once at the top of main.
struct WindVertex
{
	float3 Normal;
	float2 TexCoord;
	float4 Wind1; // branch-1 pivot xyz, weight
	float4 Wind2; // branch-2 pivot xyz, weight
	float4 Dir1;  // branch-1 direction (rgb*2-1), a = ripple
	float4 Dir2;  // branch-2 direction (rgb*2-1), a = baked AO
	float4 Leaf;  // r = leaf phase 0..1, g = distance from the leaf stem / 100 cm
};

float3 OctDecode(float2 e)
{
	float3 v = float3(e.x, e.y, 1.0f - abs(e.x) - abs(e.y));
	if (v.z < 0.0f)
		v.xy = (1.0f - abs(v.yx)) * float2(v.x >= 0.0f ? 1.0f : -1.0f, v.y >= 0.0f ? 1.0f : -1.0f);
	float len = length(v);
	return len > 1e-6f ? v / len : float3(0.0f, 0.0f, 1.0f);
}

float2 Snorm16x2(uint u)
{
	int2 s = int2(asint(u << 16) >> 16, asint(u) >> 16);
	return max(float2(s) / 32767.0f, -1.0f);
}

float4 Unorm8x4(uint u)
{
	return float4(u & 0xFF, (u >> 8) & 0xFF, (u >> 16) & 0xFF, u >> 24) / 255.0f;
}

WindVertex DecodeWindVertex(VS_INPUT input)
{
	WindVertex v;
	v.Normal = OctDecode(Snorm16x2(input.PackA.x));
	v.TexCoord = input.TexCoord;
	v.Wind1 = float4(f16tof32(input.PackA.y), f16tof32(input.PackA.y >> 16),
		f16tof32(input.PackA.z), f16tof32(input.PackA.z >> 16));
	v.Wind2 = float4(f16tof32(input.PackA.w), f16tof32(input.PackA.w >> 16),
		f16tof32(input.PackB.x), f16tof32(input.PackB.x >> 16));
	const float4 b1 = Unorm8x4(input.PackB.y); // oct.xy, ripple, AO
	const float4 b2 = Unorm8x4(input.PackB.z); // oct.xy, phase, distance
	v.Dir1 = float4(OctDecode(b1.xy * 2.0f - 1.0f) * 0.5f + 0.5f, b1.z);
	v.Dir2 = float4(OctDecode(b2.xy * 2.0f - 1.0f) * 0.5f + 0.5f, b1.w);
	v.Leaf = float4(b2.z, b2.w, 0.0f, 0.0f); // foliage flag: the loader already lifted ripple
	return v;
}


struct BAKE_OUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
	float3 ViewNorm : TEXCOORD1;
	float  AO       : TEXCOORD2;
};

BAKE_OUT main(VS_INPUT input)
{
	const WindVertex wv = DecodeWindVertex(input);
	BAKE_OUT o;
	o.Position = mul(float4(input.Position, 1.0f), matWorldViewProj);
	o.TexCoord = wv.TexCoord;
	o.ViewNorm = mul(mul(float4(wv.Normal, 0.0f), matWorld), matView).xyz;
	o.AO = wv.Dir2.a;
	return o;
}
