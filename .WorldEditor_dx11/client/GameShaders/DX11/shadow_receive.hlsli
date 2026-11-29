// Damaris-style cascaded shadow receive (PCF / PCSS / actor IDs / cloud shadow).
// Include after declaring textures OR define DAMARIS_SHADOW_RECEIVE_DECLS.
// Bindings match Damaris ShadowTerrain.fx (b5, t8-t11).

#ifndef SHADOW_RECEIVE_HLSLI
#define SHADOW_RECEIVE_HLSLI

#ifndef SHADOW_NO_PCSS
// PCSS enabled by default; define SHADOW_NO_PCSS to force PCF only.
#endif

#ifdef DAMARIS_SHADOW_RECEIVE_DECLS
cbuffer ShadowReceiveConstants : register(b5)
{
	float4 g_shadowBasisX;
	float4 g_shadowBasisY;
	float4 g_shadowBasisZ;
	float4 g_shadowWindow[3];
	float4 g_shadowDepth[3];
	float4 g_shadowParams;
	float4 g_shadowActor;
	float4 g_shadowCloud;
	float4 g_shadowCloudOffset;
};

Texture2D g_shadowCloudWeather : register(t11);
SamplerState g_shadowCloudSampler : register(s11);

Texture2DArray<float> g_shadowMaps : register(t8);
SamplerComparisonState g_shadowCompare : register(s8);
Texture2DArray<float> g_shadowCasterIds : register(t9);
SamplerState g_shadowCasterIdSampler : register(s9);
Texture2DArray<float> g_shadowRawMaps : register(t10);
SamplerState g_shadowRawSampler : register(s10);
#endif

float4 ShadowActorTexels(float2 corner, float slice, float depth, uint owner)
{
	float3 location = float3(corner, slice);
	float4 lit = g_shadowMaps.GatherCmpRed(g_shadowCompare, location, depth);
	uint4 casters = (uint4)(g_shadowCasterIds.GatherRed(g_shadowCasterIdSampler, location) * 255.0f + 0.5f);
	return max(lit, (float4)(casters == owner));
}

float ShadowActorFilter(float2 uv, float slice, float depth, uint owner)
{
	float texel = g_shadowParams.z;
	float2 position = uv / texel - 0.5f;
	float2 base = floor(position);
	float2 f = position - base;
	float2 low = base * texel;
	float2 high = low + 2.0f * texel;
	float4 wx;
	float4 wy;
	[flatten]
	if (g_shadowParams.y < 0.5f)
	{
		wx = float4(max(0.5f - f.x, 0.0f), min(1.5f - f.x, 1.0f), min(0.5f + f.x, 1.0f), max(f.x - 0.5f, 0.0f)) * 0.5f;
		wy = float4(max(0.5f - f.y, 0.0f), min(1.5f - f.y, 1.0f), min(0.5f + f.y, 1.0f), max(f.y - 0.5f, 0.0f)) * 0.5f;
	}
	else
	{
		wx = float4(1.0f - f.x, 2.0f - f.x, 1.0f + f.x, f.x) * 0.25f;
		wy = float4(1.0f - f.y, 2.0f - f.y, 1.0f + f.y, f.y) * 0.25f;
	}
	float sum = dot(ShadowActorTexels(low, slice, depth, owner), wx.xyyx * wy.yyxx);
	sum += dot(ShadowActorTexels(float2(high.x, low.y), slice, depth, owner), wx.zwwz * wy.yyxx);
	sum += dot(ShadowActorTexels(float2(low.x, high.y), slice, depth, owner), wx.xyyx * wy.wwzz);
	sum += dot(ShadowActorTexels(high, slice, depth, owner), wx.zwwz * wy.wwzz);
	return sum;
}

float ShadowFilter(float2 uv, float slice, float depth)
{
	float texel = g_shadowParams.z;
	float sum = 0.0f;
	[branch]
	if (g_shadowParams.y < 0.5f)
	{
		sum += g_shadowMaps.SampleCmpLevelZero(g_shadowCompare, float3(uv + float2(-0.5f, -0.5f) * texel, slice), depth);
		sum += g_shadowMaps.SampleCmpLevelZero(g_shadowCompare, float3(uv + float2(0.5f, -0.5f) * texel, slice), depth);
		sum += g_shadowMaps.SampleCmpLevelZero(g_shadowCompare, float3(uv + float2(-0.5f, 0.5f) * texel, slice), depth);
		sum += g_shadowMaps.SampleCmpLevelZero(g_shadowCompare, float3(uv + float2(0.5f, 0.5f) * texel, slice), depth);
		sum *= 0.25f;
	}
	else
	{
		[unroll]
		for (int y = -1; y <= 1; ++y)
		{
			[unroll]
			for (int x = -1; x <= 1; ++x)
			{
				float weight = (2.0f - abs((float)x)) * (2.0f - abs((float)y));
				sum += weight * g_shadowMaps.SampleCmpLevelZero(g_shadowCompare, float3(uv + float2((float)x, (float)y) * texel, slice), depth);
			}
		}
		sum *= 0.0625f;
	}
	return sum;
}

float2 ShadowPcssCover(float edge, float low, float high)
{
	float2 start = edge + float2(0.0f, 1.0f);
	return max(min(start + 1.0f, high) - max(start, low), 0.0f);
}

float ShadowPcssFilter(float2 uv, float slice, float depth, int index)
{
	float texel = g_shadowParams.z;
	float2 position = uv / texel;
	float2 first = floor(position - 3.0f);
	float2 f = position - 3.0f - first;
	float open = 0.0f;
	float blocked = 0.0f;
	float blockerDepth = 0.0f;
	[unroll]
	for (int y = 0; y < 4; ++y)
	{
		float2 wy = y == 0 ? float2(1.0f - f.y, 1.0f) : (y == 3 ? float2(f.y, 0.0f) : 1.0f);
		[unroll]
		for (int x = 0; x < 4; ++x)
		{
			float2 wx = x == 0 ? float2(1.0f - f.x, 1.0f) : (x == 3 ? float2(f.x, 0.0f) : 1.0f);
			float3 location = float3((first + float2(2 * x + 1, 2 * y + 1)) * texel, slice);
			float4 weight = wx.xyyx * wy.yyxx;
			float4 texels = g_shadowRawMaps.GatherRed(g_shadowRawSampler, location);
			float4 behind = (float4)(texels < depth);
			open += dot(weight, 1.0f - behind);
			blocked += dot(weight, behind);
			blockerDepth += dot(weight * behind, texels);
		}
	}
	float visibility = 1.0f;
	[branch]
	if (open <= 0.0f)
	{
		visibility = 0.0f;
	}
	else if (blocked > 0.0f)
	{
		float4 range = g_shadowDepth[index];
		float width = clamp((depth - blockerDepth / blocked) * 0.02f / (range.y * range.z), 1.5f, 6.0f);
		float2 low = position - 0.5f * width;
		float2 high = position + 0.5f * width;
		first = floor(low);
		int2 steps = (int2)ceil((floor(high) - first + 1.0f) * 0.5f);
		float lit = 0.0f;
		[loop]
		for (int v = 0; v < steps.y; ++v)
		{
			float row = first.y + 2.0f * (float)v;
			float2 wy = ShadowPcssCover(row, low.y, high.y);
			[loop]
			for (int u = 0; u < steps.x; ++u)
			{
				float column = first.x + 2.0f * (float)u;
				float3 location = float3((float2(column, row) + 1.0f) * texel, slice);
				float4 weight = ShadowPcssCover(column, low.x, high.x).xyyx * wy.yyxx;
				lit += dot(weight, g_shadowMaps.GatherCmpRed(g_shadowCompare, location, depth));
			}
		}
		visibility = lit / (width * width);
	}
	return visibility;
}

float ShadowWindowReach(float3 worldPos, int index)
{
	float2 lightXY = float2(dot(worldPos, g_shadowBasisX.xyz), dot(worldPos, g_shadowBasisY.xyz));
	float2 local = abs(lightXY - g_shadowWindow[index].xy) * g_shadowWindow[index].z;
	return max(local.x, local.y);
}

float ShadowWindowLookup(float3 worldPos, float3 normal, float ndotl, int index, uint owner)
{
	float4 window = g_shadowWindow[index];
	float4 range = g_shadowDepth[index];
	float3 offsetPos = worldPos + normal * (range.z * (1.0f + 2.0f * (1.0f - ndotl)));
	float3 lightPos = float3(dot(offsetPos, g_shadowBasisX.xyz), dot(offsetPos, g_shadowBasisY.xyz), dot(offsetPos, g_shadowBasisZ.xyz));
	float2 local = (lightPos.xy - window.xy) * window.z;
	float2 uv = float2(0.5f + 0.5f * local.x, 0.5f - 0.5f * local.y);
	float depth = min((lightPos.z - range.x) * range.y - range.w, 1.0f);
	float visibility;
	[branch]
	if (owner != 0u && index < 2)
		visibility = ShadowActorFilter(uv, (float)index, depth, owner);
	else
	{
#ifndef SHADOW_NO_PCSS
		[branch]
		if (g_shadowParams.y > 1.5f && index < 2)
			visibility = ShadowPcssFilter(uv, (float)index, depth, index);
		else
#endif
			visibility = ShadowFilter(uv, (float)index, depth);
	}
	return visibility;
}

float ShadowCloud(float3 worldPos)
{
	[branch]
	if (g_shadowCloud.y <= 0.0f)
		return 1.0f;
	float weather = g_shadowCloudWeather.SampleLevel(g_shadowCloudSampler, worldPos.xy * g_shadowCloud.z + g_shadowCloudOffset.xy, g_shadowCloud.w).r;
	return 1.0f - g_shadowCloud.y * smoothstep(0.1f, 0.7f, saturate((weather - 1.0f + g_shadowCloud.x) * 4.0f));
}

float ShadowVisibility(float3 worldPos, float3 normal, uint owner)
{
	float result = 1.0f;
	float strength = g_shadowParams.x;
	[branch]
	if (strength > 0.0f)
	{
		float ndotl = saturate(dot(normal, -g_shadowBasisZ.xyz));
		int count = (int)g_shadowParams.w;
		int index = 0;
		float reach = 1.0f;
		[loop]
		for (; index < count; ++index)
		{
			reach = ShadowWindowReach(worldPos, index);
			[branch]
			if (g_shadowWindow[index].w > 0.5f && reach < 0.97f)
				break;
		}
		[branch]
		if (index < count)
		{
			float blend = saturate((reach - 0.85f) * 8.3333f);
			int next = min(index + 1, 2);
			bool outer = blend > 0.0f && index + 1 < count && g_shadowWindow[next].w > 0.5f && ShadowWindowReach(worldPos, next) < 0.97f;
			float visibility = outer ? 0.0f : blend;
			int last = outer ? next : index;
			[loop]
			for (int window = index; window <= last; ++window)
				visibility += (window == index ? 1.0f - blend : blend) * ShadowWindowLookup(worldPos, normal, ndotl, window, owner);
			result = lerp(1.0f, visibility, strength);
		}
	}
	return result * ShadowCloud(worldPos);
}

#endif // SHADOW_RECEIVE_HLSLI
