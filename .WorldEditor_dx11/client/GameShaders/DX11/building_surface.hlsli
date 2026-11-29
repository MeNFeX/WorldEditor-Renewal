// Optional GR2 building atlas companions. t104..107 belong to the world-prop pass.
Texture2D buildingNormal : register(t104);
Texture2D buildingHeight : register(t105);
Texture2D buildingORM : register(t106);
Texture2D buildingSpec : register(t107);
#ifndef BUILDING_TUNE_IN_SURFACE_CB
cbuffer CBBuildingTune : register(b11)
{
	float4 sfControl : packoffset(c9);
	float4 buildingA : packoffset(c10);
	float4 buildingB : packoffset(c11);
	float4 buildingC : packoffset(c12);
};
#endif

struct BuildingSurface
{
	float ao, roughness, metallic, reflectance;
	bool active;
	bool classicLighting;
};

BuildingSurface ReadBuilding(float2 uv, float3 position, inout float3 N)
{
	BuildingSurface s = {1, .85, 0, 0, false, false};
	uint width, rows;
	buildingNormal.GetDimensions(width, rows);
	if (width == 0)
		return s;
	s.active = true;
	// b11 carries the graphics mode even when a pass temporarily disables its sun.
	s.classicLighting = sfControl.z > .5;
	if (s.classicLighting)
		return s;
	float2 dx = ddx(uv), dy = ddy(uv);
	float3 px = cross(ddy(position), N), py = cross(N, ddx(position));
	float3 T = px * dx.x + py * dy.x, B = px * dx.y + py * dy.y;
	float2 xy = buildingNormal.SampleGrad(samLinear, uv, dx, dy).rg * 2 - 1;
	float2 slope = xy * buildingA.x / max(sqrt(saturate(1-dot(xy,xy))), .25);
	buildingHeight.GetDimensions(width, rows);
	float2 size = float2(width, rows);
	float nearWeight = 1 - smoothstep(1, 3, max(length(dx*size),length(dy*size)));
	// The spec mask describes the material. Local height above its filtered
	// neighbourhood identifies exposed crests, including their sloping flanks.
	float flank = smoothstep(.08, .32, length(xy));
	float exposed = flank;
	if (width)
	{
		float h = buildingHeight.SampleGrad(samLinear, uv, dx, dy).r;
		float footprint = max(length(dx*size), length(dy*size));
		float lod = log2(max(1, footprint));
		float surrounding = buildingHeight.SampleLevel(samLinear, uv, max(2.25, lod)).r;
		exposed = smoothstep(.012, .085, h - surrounding) * lerp(.55, 1, flank);
		if (nearWeight * buildingA.y > 0)
		{
			float2 stepUV = 1.0 / size;
			float2 nextH = float2(buildingHeight.SampleGrad(samLinear, uv+float2(stepUV.x,0), dx, dy).r,
				buildingHeight.SampleGrad(samLinear, uv+float2(0,stepUV.y), dx, dy).r);
			slope += (h-nextH) * nearWeight * buildingA.y;
		}
	}
	float len2 = max(dot(T,T),dot(B,B));
	if (len2 > 1e-14)
		N = normalize(N + (T*slope.x+B*slope.y)*rsqrt(len2));
	buildingORM.GetDimensions(width, rows);
	if (width)
	{
		float3 orm = buildingORM.SampleGrad(samLinear,uv,dx,dy).rgb;
		s.ao = pow(max(orm.r,.001), buildingB.x);
		// Scale roughness odds so coarse texels retain their variation at maximum.
		float r = clamp(orm.g, .08, .96);
		s.roughness = r * buildingA.z / (1 - r + r * buildingA.z);
		s.metallic = saturate(orm.b);
	}
	buildingSpec.GetDimensions(width, rows);
	float materialMask = width ? buildingSpec.SampleGrad(samLinear,uv,dx,dy).r : .5;
	s.reflectance = exposed * materialMask * materialMask * buildingB.y;
	return s;
}

// Fade back to the painted atlas as both optional lighting contributions go away.
float BuildingBaseFill(BuildingSurface s)
{
	return s.active ? 1 - smoothstep(0, .25, max(buildingB.z, buildingB.w)) : 0;
}

// Peak-normalized GGX for the painted LDR atlases. The mask sets the peak
// intensity while roughness changes the angular width of the highlight.
float3 BuildingHighlight(BuildingSurface s, float3 N, float3 pos, float3 color)
{
	if (s.classicLighting || s.reflectance <= 0)
		return 0;
	float3 toEye = vCameraPos.xyz - pos;
	float3 V = toEye * rsqrt(max(dot(toEye, toEye), 1e-6));
	float nv = saturate(dot(N, V));
	float3 R = reflect(-V, N);
	float rough = s.roughness;
	float skyZ = lerp(R.z, N.z, .65 * rough * rough);
	float band = (skyZ - .2) / lerp(.12, .32, rough);
	float horizon = exp2(-band * band);
	float fresnel = .06 + .94 * pow(1 - nv, 3);
	float3 sky = max(globalAmbient.rgb, 0) * buildingB.w * s.ao * horizon * fresnel;
	float3 direct = 0;
	float3 sun = vSunDirection.xyz;
	if (dot(sun, sun) < 1e-5)
		sun = lights[0].Direction.xyz;
	if (dot(sun, sun) > 1e-5)
	{
		float3 L = normalize(sun.z > 0 ? sun : -sun);
		float3 H = (L + V) * rsqrt(max(dot(L + V, L + V), 1e-6));
		float nh = saturate(dot(N, H));
		float nl = saturate(dot(N, L));
		float alpha = lerp(.11, .52, rough * rough);
		float a2 = alpha * alpha;
		float shape = a2 / (1 - nh * nh * (1 - a2));
		float3 sunColor = lerp(float3(1,.95,.85), saturate(lights[0].Color.rgb), .5);
		direct = sunColor * (.40 * shape * shape * sqrt(nl)) * buildingB.z * saturate(vSunDirection.w);
	}
	float3 gloss = (direct + sky) * lerp(1.0.xxx, color, s.metallic);
	// Compress the incident light before applying the user-controlled gain.
	float peak = max(gloss.r, max(gloss.g, gloss.b));
	return gloss * (s.reflectance / (1 + 2 * peak));
}
