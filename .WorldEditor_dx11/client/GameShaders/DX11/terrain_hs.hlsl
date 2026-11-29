// Terrain hull shader — Damaris-style distance tessellation (SM 5.0).
// Optional path: compile with TERRAIN_TESSELLATION when C++ binds HS/DS.

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
};

cbuffer CBTerrainTess : register(b4)
{
	float4 g_tess; // x = max distance, y = 1/fade, z = displacement scale, w = max factor
};

struct VS_CONTROL
{
	float4 Position  : SV_POSITION;
	float3 WorldPos  : TEXCOORD0;
	float3 WorldNorm : TEXCOORD1;
	float2 TexCoord0 : TEXCOORD2;
	float2 TexCoord1 : TEXCOORD3;
	float  FogFactor : TEXCOORD4;
	float3 Diffuse   : TEXCOORD5;
	float2 ScreenPos : TEXCOORD6;
};

struct HS_CONSTANT
{
	float Edges[3] : SV_TessFactor;
	float Inside   : SV_InsideTessFactor;
};

struct HS_CONTROL
{
	float3 WorldPos  : TEXCOORD0;
	float3 WorldNorm : TEXCOORD1;
	float2 TexCoord0 : TEXCOORD2;
	float2 TexCoord1 : TEXCOORD3;
	float  FogFactor : TEXCOORD4;
	float3 Diffuse   : TEXCOORD5;
	float2 ScreenPos : TEXCOORD6;
};

float TessFactorForPoint(float3 worldPos)
{
	float dist = length(worldPos - vCameraPos.xyz);
	float maxDist = max(g_tess.x, 1.0f);
	float fade = saturate((maxDist - dist) * g_tess.y);
	float factor = lerp(1.0f, max(g_tess.w, 1.0f), fade);
	return clamp(factor, 1.0f, 16.0f);
}

HS_CONSTANT PatchConstants(InputPatch<VS_CONTROL, 3> patch, uint patchId : SV_PrimitiveID)
{
	HS_CONSTANT o;
	float3 e0 = 0.5f * (patch[1].WorldPos + patch[2].WorldPos);
	float3 e1 = 0.5f * (patch[2].WorldPos + patch[0].WorldPos);
	float3 e2 = 0.5f * (patch[0].WorldPos + patch[1].WorldPos);
	float3 c = (patch[0].WorldPos + patch[1].WorldPos + patch[2].WorldPos) / 3.0f;
	o.Edges[0] = TessFactorForPoint(e0);
	o.Edges[1] = TessFactorForPoint(e1);
	o.Edges[2] = TessFactorForPoint(e2);
	o.Inside = TessFactorForPoint(c);
	return o;
}

[domain("tri")]
[partitioning("fractional_odd")]
[outputtopology("triangle_cw")]
[outputcontrolpoints(3)]
[patchconstantfunc("PatchConstants")]
HS_CONTROL main(InputPatch<VS_CONTROL, 3> patch, uint i : SV_OutputControlPointID)
{
	HS_CONTROL o;
	o.WorldPos = patch[i].WorldPos;
	o.WorldNorm = patch[i].WorldNorm;
	o.TexCoord0 = patch[i].TexCoord0;
	o.TexCoord1 = patch[i].TexCoord1;
	o.FogFactor = patch[i].FogFactor;
	o.Diffuse = patch[i].Diffuse;
	o.ScreenPos = patch[i].ScreenPos;
	return o;
}
