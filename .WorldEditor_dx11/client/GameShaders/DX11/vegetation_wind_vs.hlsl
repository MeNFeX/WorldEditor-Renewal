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

float3 RotateAxis(float3 v, float3 axis, float angle)
{
	float s, c;
	sincos(angle, s, c);
	return v * c + cross(axis, v) * s + axis * (dot(axis, v) * (1.0f - c));
}

// Axis that turns 'grow' towards the wind (falls back to a side axis when the
// branch points along the wind).
float3 BendAxis(float3 grow, float3 wind)
{
	float3 axis = cross(grow, wind);
	float len = length(axis);
	if (len < 0.05f)
	{
		axis = cross(grow, float3(-wind.y, wind.x, 0.0f));
		len = length(axis);
	}
	return len > 1e-4f ? axis / len : float3(0.0f, 0.0f, 0.0f);
}

void BranchMotion(inout float3 p, inout float3 n, float3 pivot, float3 grow, float weight,
	float4 prm, float3 wind, float strength, float gust, float turbulence, float phase)
{
	float3 axis = BendAxis(grow, wind);
	float t = wWind.w;
	// Every branch has its own phase (from its pivot) -> branches sway independently.
	float ph = dot(pivot, float3(0.0117f, 0.0093f, 0.0071f)) * TWO_PI + phase;
	float f = prm.z * TWO_PI;
	float osc = sin(t * f + ph) * 0.7f + sin(t * f * 2.13f + ph * 1.3f) * 0.3f * (0.5f + 0.5f * turbulence * prm.w);
	// Steady oscillation; gusts only add bend (like the Modeler: no slow-down / surge).
	float angle = weight * strength * (prm.x * (0.75f + 0.25f * gust) + prm.y * osc);
	p = pivot + RotateAxis(p - pivot, axis, angle);
	n = RotateAxis(n, axis, angle);
}

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;

	uint baseTexel = input.InstanceID * 4;
	float4 row0 = texInstanceData.Load(int3(baseTexel + 0, 0, 0));
	float4 row1 = texInstanceData.Load(int3(baseTexel + 1, 0, 0));
	float4 row2 = texInstanceData.Load(int3(baseTexel + 2, 0, 0));
	float4 row3 = texInstanceData.Load(int3(baseTexel + 3, 0, 0));
	float windPhase = row0.w;
	row0.w = 0.0f;
	matrix instWorld = matrix(row0, row1, row2, row3);

	const WindVertex wv = DecodeWindVertex(input);
	float3 p = input.Position;
	float3 n = wv.Normal;
	float hRest = saturate((p.z - wTree.x) * wTree.y);

	uint width, height, levels;
	treeDisplacement.GetDimensions(0, width, height, levels);
	if (width > 0)
	{
		uint mip = min(levels - 1, 2u);
		uint2 size = max(uint2(width, height) >> mip, 1u);
		float displacement = treeDisplacement.Load(int3(uint2(frac(wv.TexCoord) * size), mip));
		// v132: F12 Height (1..99) really moves the bark surface: the height map
		// (or the bark colour when there is no _h map) pushes the trunk outwards,
		// so it gets thicker with the relief like in the Modeler.
		// 1 -> ~2 cm, 99 -> ~60 cm (model cm, before the x1.7 tree scale).
		float heightK = pow(max(SfTuneK(sfTreeA.y), 0.0f), 0.8f) * SfTuneK(sfTreeC.y);
		if (vMaterialParams.y > 0.5f)
			p += n * (displacement - 0.5f) * 0.45f * heightK * smoothstep(0.0f, 0.2f, hRest);
		else
			p += n * (displacement * 1.2f + 0.3f) * 1.5f * heightK * smoothstep(0.0f, 0.01f, hRest + 0.005f);
	}

	float strength = wWind.z;
	if (strength > 0.0f)
	{
		// World wind direction -> model space (instance = yaw rotation + uniform scale).
		float3 wind = mul((float3x3)instWorld, float3(wWind.xy, 0.0f));
		wind.z = 0.0f;
		wind = dot(wind, wind) > 1e-8f ? normalize(wind) : float3(1.0f, 0.0f, 0.0f);
		float gust = wGust.x;
		float turbulence = wGust.y;
		float t = wWind.w;

		// Leaf flutter: every leaf flaps on its own (phase from its stem anchor),
		// as a whole card: the tip moves, the stem stays (distance from the stem).
		// Foliage (Leaf.b) always flutters; the loader already lifted SpeedTree's
		// low ripple weights (floor 0.45), so every leaf/cluster card moves.
		float ripple = max(wv.Dir1.a, wv.Leaf.b * 0.45f);
		if (ripple > 0.0f)
		{
			float ph = wv.Leaf.r * TWO_PI + windPhase;
			float sp = wRipple.y * (0.8f + 0.4f * wv.Leaf.r);
			// Flap (along the leaf normal) + twist (downwind), two out-of-step
			// waves per leaf so neighbours never move together.
			float r = sin(t * sp + ph) * 0.6f + sin(t * sp * 1.93f + ph * 2.7f) * 0.4f;
			float r2 = sin(t * sp * 1.31f + ph * 1.7f + 1.1f);
			// Leaves keep moving in a light breeze (like the Modeler), stronger in gusts.
			float amp = ripple * (0.55f + 0.45f * saturate(strength * 3.0f)) * (0.75f + 0.5f * gust);
			float reach = amp * wRipple.x * 0.0174533f * wv.Leaf.g * 100.0f;
			p += n * (r * reach);
			p += wind * ((0.35f + 0.25f * r2) * reach * 0.6f);
			p.z += r2 * reach * 0.25f;
			n = normalize(n + float3(wind.xy, 0.35f) * (r * wRipple.z * amp));
		}

		if (wv.Wind2.w > 0.0f)
			BranchMotion(p, n, wv.Wind2.xyz, wv.Dir2.rgb * 2.0f - 1.0f, wv.Wind2.w,
				wBranch2, wind, strength, gust, turbulence, windPhase * 1.7f);
		if (wv.Wind1.w > 0.0f)
			BranchMotion(p, n, wv.Wind1.xyz, wv.Dir1.rgb * 2.0f - 1.0f, wv.Wind1.w,
				wBranch1, wind, strength, gust, turbulence, windPhase);

		// Shared motion: the whole tree bends around its base above 'start height'.
		float hs = saturate((hRest - wShared.w) / max(1.0f - wShared.w, 0.001f));
		if (hs > 0.0f)
		{
			float f = wShared.z * TWO_PI;
			float osc = sin(t * f + windPhase) * 0.75f + sin(t * f * 1.77f + windPhase * 1.3f) * 0.25f * (0.5f + 0.5f * turbulence);
			float angle = strength * (wShared.x * (0.8f + 0.2f * gust) + wShared.y * osc) * hs * hs;
			float3 axis = BendAxis(float3(0.0f, 0.0f, 1.0f), wind);
			float3 base = float3(0.0f, 0.0f, wTree.x);
			p = base + RotateAxis(p - base, axis, angle);
			n = RotateAxis(n, axis, angle);
		}
	}

	float4 worldPos = mul(float4(p, 1.0f), instWorld);
	float4 viewPos = mul(worldPos, matView);
	output.Position = mul(viewPos, matProjection);
	output.WorldPos = worldPos.xyz;
	output.WorldNorm = normalize(mul(n, (float3x3)instWorld));
	output.TexCoord = wv.TexCoord;
	output.InstColor = float4(1.0f, 1.0f, 1.0f, wv.Dir2.a); // a = baked AO (mesh_vtf_ps)
	output.FogFactor = length(worldPos.xyz - vCameraPos.xyz);
	return output;
}
