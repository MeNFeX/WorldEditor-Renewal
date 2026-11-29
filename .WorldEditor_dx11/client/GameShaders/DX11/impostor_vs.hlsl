// v133 impostor draw (ATH64): far SpeedTree wind trees as one camera-facing
// quad from the baked view atlas. Shaded by mesh_vtf_ps (GR2_VEGETATION) like
// the mesh, so light, fog and shadows match.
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


cbuffer CBImpostor : register(b13)
{
	float4 impBounds; // x = half size (model units), y = centre z, z = yaw views, w = pitch views
	float4 impPitch;  // x = pitch step (rad), y = inner fraction of a tile, z = centre x, w = centre y
};

struct VS_INPUT
{
	float2 Corner     : POSITION; // 0..1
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

static const float TWO_PI = 6.2831853f;

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;
	uint baseTexel = input.InstanceID * 4;
	float4 row0 = texInstanceData.Load(int3(baseTexel + 0, 0, 0));
	float4 row1 = texInstanceData.Load(int3(baseTexel + 1, 0, 0));
	float4 row2 = texInstanceData.Load(int3(baseTexel + 2, 0, 0));
	float4 row3 = texInstanceData.Load(int3(baseTexel + 3, 0, 0));
	row0.w = 0.0f; // wind phase lives there
	matrix instWorld = matrix(row0, row1, row2, row3);

	const float3 centreL = float3(impPitch.z, impPitch.w, impBounds.y);
	const float3 centreW = mul(float4(centreL, 1.0f), instWorld).xyz;
	// World -> tree space (rotation + uniform scale): v * R^T, then normalize.
	const float3x3 R = (float3x3)instWorld;
	float3 toCamL = mul(R, vCameraPos.xyz - centreW);
	toCamL = normalize(toCamL + float3(0.0f, 0.0f, 1e-5f));

	const float yawViews = impBounds.z;
	const float pitchViews = impBounds.w;
	const float yaw = atan2(toCamL.y, toCamL.x);
	const float k = fmod(round(yaw / (TWO_PI / yawViews)) + yawViews, yawViews);
	const float pitch = asin(clamp(toCamL.z, -1.0f, 1.0f));
	const float row = clamp(round(pitch / impPitch.x), 0.0f, pitchViews - 1.0f);
	const float a = k * TWO_PI / yawViews;
	const float p = row * impPitch.x;
	float sa, ca, sp, cp;
	sincos(a, sa, ca);
	sincos(p, sp, cp);
	// Same frame as the bake camera (right = up x forward, forward = -dir).
	const float3 dirL = float3(ca * cp, sa * cp, sp);
	const float3 upL = float3(-ca * sp, -sa * sp, cp);
	const float3 rightL = float3(sa, -ca, 0.0f);

	const float2 c = input.Corner;
	const float S = impBounds.x;
	const float3 posL = centreL + rightL * ((c.x * 2.0f - 1.0f) * S) + upL * ((c.y * 2.0f - 1.0f) * S);
	const float4 worldPos = mul(float4(posL, 1.0f), instWorld);
	const float inner = impPitch.y;
	output.TexCoord = float2((k + 0.5f + (c.x - 0.5f) * inner) / yawViews,
		(row + 0.5f - (c.y - 0.5f) * inner) / pitchViews);
	output.Position = mul(mul(worldPos, matView), matProjection);
	output.WorldPos = worldPos.xyz;
	output.WorldNorm = normalize(mul(dirL, R));
	output.InstColor = float4(1.0f, 1.0f, 1.0f, 1.0f);
	output.FogFactor = length(worldPos.xyz - vCameraPos.xyz);
	return output;
}
