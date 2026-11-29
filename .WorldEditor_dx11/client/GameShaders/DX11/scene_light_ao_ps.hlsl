// Damaris SceneLight AO/contact (simplified) — complements ASSAO.
// Full GTAO-style horizon search from SceneLight.fx, trimmed for SM5.

cbuffer CBSceneLight : register(b0)
{
	float4 g_sceneProjection; // xy focal, z near-term, w far-term
	float4 g_sceneViewport;   // xy origin, zw 1/size
	float4 g_sceneAo;         // x radius, y falloff, z bias, w max radius
	float4 g_sceneSun;        // xyz toSun, w steps
	float4 g_sceneFade;       // x max depth
};

Texture2D<float> SceneDepthTex : register(t0);

struct PS_INPUT
{
	float4 Position : SV_POSITION;
};

float SceneLinearDepth(float2 pixel)
{
	float depth = SceneDepthTex.Load(int3(int2(pixel), 0));
	return depth < 1.0f ? g_sceneProjection.w / (depth + g_sceneProjection.z) : 1.0e6f;
}

float3 SceneViewPosition(float2 pixel, float depth)
{
	float2 ndc = (pixel - g_sceneViewport.xy) * g_sceneViewport.zw * float2(2.0f, -2.0f) + float2(-1.0f, 1.0f);
	return float3(ndc * g_sceneProjection.xy * depth, depth);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	float2 center = input.Position.xy;
	float depth = SceneLinearDepth(center);
	if (depth >= g_sceneFade.x)
		return float4(1, 0, 0, 1);

	float3 position = SceneViewPosition(center, depth);
	float3 dx = SceneViewPosition(center + float2(1, 0), SceneLinearDepth(center + float2(1, 0))) - position;
	float3 dy = SceneViewPosition(center + float2(0, 1), SceneLinearDepth(center + float2(0, 1))) - position;
	float3 normal = normalize(cross(dx, dy));
	if (dot(normal, position) > 0.0f)
		normal = -normal;

	float ao = 1.0f;
	float radius = min(g_sceneAo.x / max(depth * g_sceneViewport.z, 1e-3f), g_sceneAo.w);
	[loop] for (int i = 0; i < 8; ++i)
	{
		float ang = (i + 0.5f) / 8.0f * 3.14159265f;
		float2 dir = float2(cos(ang), sin(ang));
		float2 samplePx = center + dir * radius;
		float3 samplePos = SceneViewPosition(samplePx, SceneLinearDepth(samplePx));
		float3 delta = samplePos - position;
		float dist = length(delta);
		float atten = saturate(dist * g_sceneAo.y + g_sceneAo.z);
		float occ = saturate(dot(normal, delta / max(dist, 1e-4f)));
		ao -= occ * atten * 0.08f;
	}

	float contact = 0.0f;
	[branch]
	if (g_sceneSun.w > 0.0f && dot(normal, g_sceneSun.xyz) > 0.05f)
	{
		float3 origin = position + normal * (depth * 0.002f);
		[loop] for (float probe = 1.0f; probe <= g_sceneSun.w; probe += 1.0f)
		{
			float3 p = origin + g_sceneSun.xyz * (40.0f * probe);
			float2 px = g_sceneViewport.xy + (p.xy / (p.z * g_sceneProjection.xy) * float2(0.5f, -0.5f) + 0.5f) / g_sceneViewport.zw;
			float behind = p.z - SceneLinearDepth(px);
			if (behind > depth * 0.001f && behind < 45.0f)
			{
				contact = 1.0f - (probe - 1.0f) / g_sceneSun.w;
				break;
			}
		}
	}

	float vis = saturate(ao) * (1.0f - contact * 0.55f);
	return float4(vis, contact, 0.0f, 1.0f);
}
