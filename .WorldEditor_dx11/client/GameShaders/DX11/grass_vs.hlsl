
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
	matrix matPuddleReflect;
};

cbuffer CBPerObject : register(b1)
{
	matrix matWorld;
	matrix matWorldViewProj;
	matrix matTexture0;
	matrix matTexture1;
	float4 vDiffuseColor;
	float4 vSkyTint;
	float4 vMaterialParams;
	float4 vEmissiveColor;   // xyz = character position (push-down / walk)
	float4 vSpecularColor;  // xyz = camera forward (grass behind-camera clip)
	float4 vPBRParams;
	float4 vRenderFlags;
	float4 vParticleColor;
	float4 vParticleParams;  // y = wind, z = fadeStart, w = fadeEnd (= view radius)
};

struct GrassInstance
{
	float4 r0;
	float4 r1;
	float4 r2;
	float4 r3;
};

StructuredBuffer<GrassInstance> GrassInstances : register(t1);

struct VS_INPUT
{
	float3 Position : POSITION;
	float2 TexCoord : TEXCOORD0;
};

struct VS_OUTPUT
{
	float4 Position  : SV_POSITION;
	float2 UV        : TEXCOORD0;
	float3 WorldPos  : TEXCOORD1;
	float  FogFactor : TEXCOORD2;
	float3 Normal    : TEXCOORD3;
	float2 Blade     : TEXCOORD4; // x = tip 0..1, y = clump hash
	float  Appear    : TEXCOORD5; // 0..1 soft spawn (camera approach)
	float  Mode      : TEXCOORD6; // 0 = card tuft, 1 = 3D blade, 2 = 3D blade + ground colour
	float4 Ground    : TEXCOORD7; // rgb = terrain tile colour under the tuft, a = blade random
	float3 BladeT    : TEXCOORD8; // v125d: blade tangent (root -> tip) for the streak highlight
};

// ---------------------------------------------------------------------------
// v121 procedural 3D blades (Ameria). Instance rows (filled by CMapOutdoor):
//   r0.xyz = terrain normal, r0.w = edge factor (1 inside grass, ->0 at border)
//   r1     = (blade height, blade width, tuft radius, 1 = blade mode)
//   r2     = (terrain tile average colour rgb, 1 = colour valid)
//   r3.xyz = tuft root on the terrain
// Mesh vertex: Position = (root offset in unit disc xy, blade rank 0..1),
//              TexCoord = (side -1/0/+1, height fraction 0..1).
// Every blade is real geometry (no alpha test): bent, tapered, wind + push.
// ---------------------------------------------------------------------------
float GrassBladeRand(float a, float b)
{
	return frac(sin(a * 127.1f + b * 311.7f) * 43758.5453f);
}

VS_OUTPUT GrassBladeHidden(float3 pivot, float2 uv)
{
	VS_OUTPUT o = (VS_OUTPUT)0;
	o.Position = float4(0.0f, -2.0f, 0.0f, 1.0f);
	o.UV = uv;
	o.WorldPos = pivot;
	o.Normal = float3(0.0f, 0.0f, 1.0f);
	return o;
}

// v125b: streamed carpet state in r3.w = -(1 + edge + 2*state); edge =
// distance / carpet radius, state 0 live, 1 new (grows out of the ground),
// 2 left the carpet (sinks back). Clock in vDiffuseColor.w: >= 0 seconds since
// the carpet swap, < 0 first-fill wave radius -(1 + edge). r3.w >= 0 (older
// placement): no fade, no animation.
void GrassStreamAnim(float w, float2 pivotXY, out float edgeFade, out float grow)
{
	edgeFade = 1.0f;
	grow = 1.0f;
	if (w > -0.5f)
		return;
	const float v = -w;
	const float st = clamp(floor((v - 1.0f) * 0.5f + 1e-4f), 0.0f, 2.0f);
	const float edgeN = saturate(v - 1.0f - 2.0f * st);
	// The last 14% of a carpet thins out, so its edge is never a hard line.
	edgeFade = 1.0f - smoothstep(0.86f, 1.0f, edgeN);
	const float clock = vDiffuseColor.w;
	// Per-tuft stagger: the patch rises / sinks as a soft ripple, not as a block.
	const float h = frac(sin(dot(pivotXY, float2(41.37f, 17.91f))) * 23421.631f);
	if (st > 0.5f && st < 1.5f)
	{
		// v125c: quick rise (0.15 s stagger + 0.45 s) so it keeps up with running.
		grow = (clock >= 0.0f)
			? saturate((clock - h * 0.15f) / 0.45f)
			: saturate(((-clock - 1.0f) - edgeN - 0.02f * h) / 0.10f);
	}
	else if (st > 1.5f)
	{
		grow = (clock >= 0.0f) ? (1.0f - saturate((clock - h * 0.15f) / 0.45f)) : 1.0f;
	}
	grow = grow * grow * (3.0f - 2.0f * grow); // ease in / out
}

VS_OUTPUT GrassBladeVS(VS_INPUT input, GrassInstance inst, float3 pivot, float appear, float carpetEdge, float grow)
{
	const float3 up = float3(0.0f, 0.0f, 1.0f);
	float3 groundN = inst.r0.xyz;
	groundN = (dot(groundN, groundN) > 0.25f) ? normalize(groundN) : up;
	if (groundN.z < 0.35f)
		groundN = normalize(float3(groundN.xy, 0.35f));
	const float edge = saturate(inst.r0.w);
	const float bladeH0 = inst.r1.x;
	const float bladeW0 = inst.r1.y;
	const float tuftR = inst.r1.z;

	const float rank = input.Position.z;
	const float side = input.TexCoord.x;
	const float t = saturate(input.TexCoord.y);

	// Distance LOD + border thinning: drop whole blades (rank order is spatially
	// spread on the CPU), widen the survivors so the carpet keeps its coverage.
	const float dEye = length(pivot - vCameraPos.xyz);
	float keep = lerp(1.0f, 0.25f, smoothstep(1800.0f, 6500.0f, dEye));
	keep *= lerp(0.45f, 1.0f, edge);
	// v125: streamed carpet edge thins out blade by blade (see GrassStreamAnim).
	keep *= carpetEdge;
	if (rank > keep)
		return GrassBladeHidden(pivot, input.TexCoord);
	const float widen = clamp(rsqrt(max(keep, 0.25f)), 1.0f, 1.8f);

	const float tuftHash = frac(sin(dot(pivot.xy, float2(12.9898f, 78.233f))) * 43758.5453f);
	const float ra = GrassBladeRand(rank, tuftHash);
	const float rb = GrassBladeRand(rank + 3.7f, tuftHash);
	const float rc = GrassBladeRand(rank + 7.3f, tuftHash);
	const float rd = GrassBladeRand(rank + 11.9f, tuftHash);

	// Root inside the tuft disc, rotated per tuft; follow the terrain slope.
	float sT, cT;
	sincos(tuftHash * 6.2831853f, sT, cT);
	const float2 o2 = float2(input.Position.x * cT - input.Position.y * sT,
		input.Position.x * sT + input.Position.y * cT) * tuftR;
	float3 root = pivot + float3(o2, 0.0f);
	root.z += 5.0f - dot(groundN.xy, o2) / groundN.z; // pivot is tucked 6 below ground

	// Blade shape (shorter + fewer towards a grass border -> soft transition).
	const float edgeH = lerp(0.22f, 1.0f, smoothstep(0.0f, 1.0f, edge));
	float H = bladeH0 * lerp(0.55f, 1.25f, ra) * edgeH;
	// v125d: whole clumps differ in height (uneven meadow surface).
	H *= lerp(0.70f, 1.30f, frac(tuftHash * 7.13f + 0.37f));
	H *= lerp(0.35f, 1.0f, appear);
	// v125b: grows out of / sinks into the ground (height from 0, tip last).
	H *= grow;
	float W = bladeW0 * lerp(0.75f, 1.25f, rb) * widen;
	// Anti-shimmer: never let a blade get thinner than ~1.6 px on screen
	// (sub-pixel blades flicker / look pixelated without MSAA).
	{
		const float4 cR = mul(float4(root, 1.0f), matWorldViewProj);
		const float4 cS = mul(float4(root + float3(1.0f, 0.0f, 0.0f), 1.0f), matWorldViewProj);
		const float4 cU = mul(float4(root + float3(0.0f, 1.0f, 0.0f), 1.0f), matWorldViewProj);
		if (cR.w > 1.0f && cS.w > 1.0f && cU.w > 1.0f)
		{
			const float2 nR = cR.xy / cR.w;
			const float ndcPerUnit = max(length(cS.xy / cS.w - nR), length(cU.xy / cU.w - nR));
			const float minW = 1.6f * (2.0f / 1080.0f) / max(ndcPerUnit, 1e-5f);
			W = clamp(minW, W, W * 3.0f);
		}
	}

	// v125d: blades splay OUT of their clump (lean away from the clump centre,
	// with some randomness) like a real tuft, instead of random directions.
	float sF, cF;
	sincos(rc * 6.2831853f, sF, cF);
	float2 outDir = float2(cF, sF);
	{
		const float lo = length(o2);
		if (lo > 1e-3f)
			outDir = normalize(lerp(outDir, o2 / lo, 0.65f) + 1e-4f);
	}
	const float3 faceDir = float3(outDir, 0.0f);   // direction the blade leans to
	// v125c: blades twist a little along their length (a flat ribbon read as
	// "paper"): the across-vector turns up to ~0.7 rad from root to tip.
	const float twist = (rb - 0.5f) * 1.4f * t;
	const float faceAng = atan2(outDir.y, outDir.x);
	float sTw, cTw;
	sincos(faceAng + twist, sTw, cTw);
	const float3 sideDir = float3(-sTw, cTw, 0.0f); // across the blade

	// v125d: outer blades arch over more, centre ones stand (tuft silhouette).
	const float lean = (0.08f + 0.40f * rd * rd + 0.25f * saturate(length(input.Position.xy))) * H;

	// Wind: two sines, phase from position (coherent gusts across the field).
	float wind = saturate(vParticleParams.y * 0.085f);
	if (wind < 0.02f)
		wind = 0.035f;
	const float3 windDir = float3(0.94f, 0.34f, 0.0f);
	const float phase = dot(root.xy, windDir.xy) * 0.0021f + ra * 1.3f;
	const float tm = vTime.x;
	const float wave = sin(tm * 1.7f - phase) * 0.75f + sin(tm * 2.9f - phase * 1.37f + rb * 3.1f) * 0.35f;
	const float bend = (0.10f + 0.16f * wave) * wind * H;

	const float t2 = t * t;
	float3 horiz = faceDir * (lean * t2) + windDir * (bend * t2);

	// Characters push blades away and flatten them a little.
	const float3 charPos = vEmissiveColor.xyz;
	if (dot(charPos.xy, charPos.xy) > 1.0f)
	{
		const float2 off = root.xy - charPos.xy;
		const float d = length(off);
		float w = saturate(1.0f - d / 150.0f);
		w *= w;
		if (d > 1.0f && w > 0.0f)
		{
			const float2 dir = off / d;
			horiz.xy += dir * (w * t * H * 0.55f);
			H *= lerp(1.0f, 0.55f, w);
		}
	}

	// Keep the blade length roughly constant while it bends.
	const float hLen = length(horiz);
	const float z = H * t * sqrt(saturate(1.0f - 0.45f * (hLen * hLen) / max(H * H, 1.0f)));

	// v125c: real blade profile - slightly narrow at the root, full width over
	// the lower half, then a long pointed tip (was: widest at the root, a wedge).
	const float halfW = 0.5f * W * (1.0f - pow(t, 2.2f)) * lerp(0.80f, 1.0f, saturate(t * 3.0f));
	const float3 worldPos = root + up * z + horiz + sideDir * (side * halfW);

	// Normal: across-vector x tangent, then pulled towards the terrain normal so
	// the carpet is lit like the ground it grows from (no visible seam).
	const float3 tangent = normalize(up * H + (faceDir * (2.0f * lean) + windDir * (2.0f * bend)) * t + 1e-4f);
	float3 nBlade = normalize(cross(tangent, sideDir));
	if (dot(nBlade, faceDir) < 0.0f)
		nBlade = -nBlade;
	// v125c: a bit more of the blade's own normal up the blade (form + sheen),
	// root still matches the ground.
	const float3 N = normalize(lerp(nBlade, groundN, lerp(0.70f, 0.30f, t)));

	VS_OUTPUT o = (VS_OUTPUT)0;
	o.WorldPos = worldPos;
	o.Position = mul(float4(worldPos, 1.0f), matWorldViewProj);
	o.UV = input.TexCoord;
	o.FogFactor = length(worldPos - vCameraPos.xyz);
	o.Normal = N;
	o.Blade = float2(t, tuftHash);
	o.Appear = appear;
	o.Mode = (inst.r2.w > 0.5f) ? 2.0f : 1.0f;
	o.Ground = float4(saturate(inst.r2.xyz), ra);
	o.BladeT = tangent;
	return o;
}

VS_OUTPUT main(VS_INPUT input, uint InstanceID : SV_InstanceID)
{
	VS_OUTPUT output = (VS_OUTPUT)0;

	GrassInstance inst = GrassInstances[InstanceID];
	float3 pivot = inst.r3.xyz;
	// Blades are planted on the full-res CPU heightfield, but terrain patches past
	// the no-fog distance render with LOD1/LOD2 index buffers (every 2nd/4th
	// vertex). Those coarse triangles cut below the true surface in hollows and
	// on bank edges -> distant tufts hovered with their stems showing. Sink them
	// progressively with eye distance; near grass (LOD0 terrain) is untouched.
	{
		const float dEyeXY = length(pivot.xy - vCameraPos.xy);
		pivot.z -= saturate((dEyeXY - 2200.0f) / 5200.0f) * 30.0f;
	}

	float3 camFwd = vSpecularColor.xyz;
	if (dot(camFwd, camFwd) > 0.5f && dot(pivot - vCameraPos.xyz, camFwd) < -140.0f)
	{
		output.Position = float4(0.0f, -2.0f, 0.0f, 1.0f);
		output.UV = input.TexCoord;
		output.WorldPos = pivot;
		output.FogFactor = 0.0f;
		output.Normal = float3(0.0f, 0.0f, 1.0f);
		output.Blade = float2(0.0f, 0.0f);
		output.Appear = 0.0f;
		return output;
	}

	float4 clipPivot = mul(float4(pivot, 1.0f), matWorldViewProj);
	if (clipPivot.w > 1.0f)
	{
		float2 ndc = clipPivot.xy / clipPivot.w;
		if (ndc.x < -1.22f || ndc.x > 1.22f || ndc.y < -1.28f || ndc.y > 1.22f)
		{
			output.Position = float4(0.0f, -2.0f, 0.0f, 1.0f);
			output.UV = input.TexCoord;
			output.WorldPos = pivot;
			output.FogFactor = 0.0f;
			output.Normal = float3(0.0f, 0.0f, 1.0f);
			output.Blade = float2(0.0f, 0.0f);
			output.Appear = 0.0f;
			return output;
		}
	}

	float3 charPos = vEmissiveColor.xyz;
	float fadeStart = vParticleParams.z;
	float fadeEnd = vParticleParams.w;
	if (fadeEnd < fadeStart + 10.0f)
		fadeEnd = fadeStart + 10.0f;

	// Fade vs camera eye XY — player-centered fade made grass vanish behind you
	// the moment you walked on (looked like the carpet "retreated").
	float2 refXY = vCameraPos.xy;
	if (dot(charPos.xy, charPos.xy) > 1.0f)
	{
		// Prefer a point between feet and camera so the planted disc stays solid
		// across the isometric FOV, not a tight circle around boots.
		refXY = lerp(charPos.xy, vCameraPos.xy, 0.35f);
	}
	float dPivot = length(pivot.xy - refXY);
	float appear = 1.0f - smoothstep(fadeStart, fadeEnd, dPivot);
	// v125: carpet-edge fade + v125b grow / sink (see GrassStreamAnim).
	float carpetEdge = 1.0f;
	float grow = 1.0f;
	if (inst.r1.w > 0.5f)
		GrassStreamAnim(inst.r3.w, pivot.xy, carpetEdge, grow);
	appear *= carpetEdge;
	if (appear < 0.01f || grow < 0.005f)
	{
		output.Position = float4(0.0f, -2.0f, 0.0f, 1.0f);
		output.UV = input.TexCoord;
		output.WorldPos = pivot;
		output.FogFactor = 0.0f;
		output.Normal = float3(0.0f, 0.0f, 1.0f);
		output.Blade = float2(0.0f, 0.0f);
		output.Appear = 0.0f;
		return output;
	}

	if (inst.r1.w > 0.5f)
		return GrassBladeVS(input, inst, pivot, appear, carpetEdge, grow);

	float heightFactor = saturate(1.0f - input.TexCoord.y);
	float hash = frac(sin(dot(pivot.xy, float2(12.9898f, 78.233f))) * 43758.5453f);
	float hash2 = frac(sin(dot(pivot.xy, float2(39.346f, 11.135f))) * 24634.6345f);
	// Keep clumps thick — only mild size jitter so the carpet stays solid.
	float sizeJitter = lerp(0.95f, 1.12f, hash);
	float tallJitter = lerp(0.88f, 1.18f, hash2);

	float ang = hash * 6.2831853f + hash2 * 0.7f;
	float ca, sa;
	sincos(ang, sa, ca);
	float3 ax = float3(ca, sa, 0.0f);
	float3 ay = float3(-sa, ca, 0.0f);
	float3 up = float3(0.0f, 0.0f, 1.0f);

	float wind = saturate(vParticleParams.y * 0.085f);
	if (wind < 0.02f)
		wind = 0.035f;
	float3 windDir = float3(0.94f, 0.34f, 0.0f); // constant dir — skip normalize
	float phase = dot(pivot.xy, windDir.xy) * 0.0000065f + hash * 6.2831853f;
	float t = vTime.x;
	// Same sway envelope with 2 sines instead of 4 (was primary+secondary+gust+micro).
	float wave = sin(t * 1.85f - phase) + sin(t * 2.95f + phase * 1.4f + hash2 * 3.1f) * 0.55f;
	float tipLean = heightFactor * heightFactor;
	float sway = wave * wind * tipLean * lerp(2.8f, 5.0f, hash2); // meadow sway, not tall reeds

	float3 local = input.Position;
	float taper = 1.0f - heightFactor * heightFactor * 0.42f;
	local.xy *= sizeJitter * taper;
	local.z *= tallJitter;
	float3 bendSide = float3(-windDir.y, windDir.x, 0.0f);
	float3 worldOffset = ax * local.x + ay * local.y + up * local.z
		+ windDir * sway
		+ bendSide * (sway * 0.22f * (hash2 - 0.5f));

	if (dot(charPos.xy, charPos.xy) > 1.0f)
	{
		float2 off = pivot.xy - charPos.xy;
		float d = length(off);
		float weight = saturate(1.0f - d / 160.0f);
		weight *= weight;
		if (d > 1.0f && weight > 0.0f)
		{
			float2 dir = off / d;
			worldOffset.xy += dir * (weight * heightFactor * 48.0f);
			float rustle = sin(t * 14.0f + hash * 6.28f) * weight * heightFactor * 6.0f;
			worldOffset.xy += float2(-dir.y, dir.x) * rustle;
		}

		float flatten = 1.0f - smoothstep(35.0f, 120.0f, d);
		flatten *= flatten;
		worldOffset.z *= lerp(1.0f, 0.42f, flatten);
		worldOffset.xy *= lerp(1.0f, 1.15f, flatten);
	}

	// Meadow: never shrink blades to stubs while fading — that looked like pop-in tufts.
	worldOffset *= lerp(0.55f, 1.0f, appear);
	worldOffset.z *= lerp(0.70f, 1.0f, appear);

	float3 nCard = normalize(float3(-local.y, local.x, 0.0f) + 1e-4f);
	float3 N = normalize(nCard * 0.55f + up * 0.85f - windDir * tipLean * wind * 0.35f);

	float4 worldPosition = float4(pivot + worldOffset, 1.0f);
	output.WorldPos = worldPosition.xyz;
	output.Position = mul(worldPosition, matWorldViewProj);
	output.UV = input.TexCoord;
	output.FogFactor = length(worldPosition.xyz - vCameraPos.xyz);
	output.Normal = N;
	output.Blade = float2(heightFactor, hash);
	output.Appear = appear;
	return output;
}
