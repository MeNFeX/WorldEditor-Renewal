// Fullscreen triangle with view ray for atmosphere passes.

cbuffer CBAtmosphereVS : register(b0)
{
	float4 g_rayRight;   // xyz
	float4 g_rayUp;      // xyz
	float4 g_rayForward; // xyz
	float4 g_rayOrigin;  // unused
};

struct VS_OUT
{
	float4 Position : SV_POSITION;
	float2 UV : TEXCOORD0;
	float3 Ray : TEXCOORD1;
};

VS_OUT main(uint id : SV_VertexID)
{
	VS_OUT o;
	float2 uv = float2((id << 1) & 2, id & 2);
	o.UV = uv;
	o.Position = float4(uv * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f), 0.0f, 1.0f);
	float2 ndc = o.Position.xy;
	o.Ray = normalize(g_rayForward.xyz + g_rayRight.xyz * ndc.x + g_rayUp.xyz * ndc.y);
	return o;
}
