// v133 impostor bake (ATH64): albedo + view-tangent normal of one atlas tile.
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


Texture2D texDiffuse : register(t0);
SamplerState samLinear : register(s0);

struct BAKE_OUT
{
	float4 Position : SV_POSITION;
	float2 TexCoord : TEXCOORD0;
	float3 ViewNorm : TEXCOORD1;
	float  AO       : TEXCOORD2;
};

struct BAKE_TARGETS
{
	float4 Albedo : SV_Target0;
	float4 Normal : SV_Target1;
};

BAKE_TARGETS main(BAKE_OUT input)
{
	float4 c = texDiffuse.Sample(samLinear, input.TexCoord);
	if (vMaterialParams.y > 0.5f)
		clip(c.a - vMaterialParams.x);
	// View space: x right, y up, z away from the camera. The impostor quad's
	// tangent frame is +u = right, +v = down, normal = toward the camera.
	float3 n = normalize(input.ViewNorm);
	float3 t = float3(n.x, -n.y, -n.z);
	if (t.z < 0.0f)
		t = -t; // leaf back faces / two-sided cards face the camera
	BAKE_TARGETS o;
	o.Albedo = float4(c.rgb * lerp(0.55f, 1.0f, saturate(input.AO)), 1.0f);
	o.Normal = float4(t * 0.5f + 0.5f, 1.0f);
	return o;
}
