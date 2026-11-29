// Cosmos PS from Prisma skybox_cosmos_ps DXBC.
// Direction comes from sky_cosmos_vs (procedural VS): position.xzy * (1,1,-1).
// cb0[312].x -> vTime.x, fog color -> vFogColor, fog enable -> vFogParams.w.

cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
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
	float4 vEmissiveColor;
	float4 vSpecularColor;
	float4 vPBRParams;
	float4 vRenderFlags;
	float4 vParticleColor;
	float4 vParticleParams;
};

struct PSInput
{
	float4 position : SV_Position;
	float4 color : COLOR0;
	float2 texCoord : TEXCOORD0;
	float2 texCoord2 : TEXCOORD1;
	float3 worldPos : TEXCOORD2;
	float2 screenPos : TEXCOORD3;
	float height : TEXCOORD4;
	float2 localPos : TEXCOORD5;
};

float HashNoise(float2 i)
{
	float a = frac(sin(dot(i, float2(17.0f, 0.1f))) * 10000.0f);
	float b = abs(sin(i.x + i.y * 13.0f)) + 0.1f;
	return frac(a * b);
}

float Hash21(float2 p)
{
	return frac(sin(dot(p, float2(12.9898f, 78.233f))) * 43758.546875f);
}

float Noise2(float2 p)
{
	float2 i = floor(p);
	float2 f = frac(p);
	float2 u = f * f * (3.0f - 2.0f * f);
	float a = HashNoise(i);
	float b = HashNoise(i + float2(1.0f, 0.0f));
	float c = HashNoise(i + float2(0.0f, 1.0f));
	float d = HashNoise(i + float2(1.0f, 1.0f));
	return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float2 RotOct(float2 p)
{
	float2 r;
	r.x = dot(p, float2(0.877583f, 0.479426f));
	r.y = dot(p, float2(-0.479426f, 0.877583f));
	return r * 2.0f + 100.0f;
}

float FBM4(float2 p)
{
	float n = Noise2(p) * 0.5f;
	p = RotOct(p);
	n += Noise2(p) * 0.25f;
	p = RotOct(p);
	n += Noise2(p) * 0.125f;
	p = RotOct(p);
	n += Noise2(p) * 0.0625f;
	return n;
}

float Noise1D(float x)
{
	float i = floor(x);
	float f = frac(x);
	float u = f * f * (3.0f - 2.0f * f);
	return lerp(frac(sin(i) * 10000.0f), frac(sin(i + 1.0f) * 10000.0f), u);
}

float Hash31(float3 p)
{
	return frac(sin(dot(p, float3(110.0f, 241.0f, 171.0f))) * 10000.0f);
}

float Noise3(float3 p)
{
	float3 i = floor(p);
	float3 f = frac(p);
	f = f * f * (3.0f - 2.0f * f);
	float n000 = Hash31(i);
	float n100 = Hash31(i + float3(1, 0, 0));
	float n010 = Hash31(i + float3(0, 1, 0));
	float n110 = Hash31(i + float3(1, 1, 0));
	float n001 = Hash31(i + float3(0, 0, 1));
	float n101 = Hash31(i + float3(1, 0, 1));
	float n011 = Hash31(i + float3(0, 1, 1));
	float n111 = Hash31(i + float3(1, 1, 1));
	return lerp(lerp(lerp(n000, n100, f.x), lerp(n010, n110, f.x), f.y),
	            lerp(lerp(n001, n101, f.x), lerp(n011, n111, f.x), f.y), f.z);
}

float FBM3Asm(float3 p)
{
	return Noise3(p * 39.0f + 3.5f) * 0.5f
	     + Noise3(p * 26.0f)
	     + Noise3(p * 13.0f) * 2.0f;
}

float StarFace(float2 dirXY, float faceAbs, float time)
{
	float2 uv = dirXY * (720.0f / max(faceAbs, 0.001f));
	float bright = 0.0f;

	float2 cell = floor(uv * 0.05f);
	float h = Hash21(cell);
	[branch]
	if (h > 0.975f)
	{
		float2 local = uv - (cell + 0.5f) * 20.0f;
		float fall = max(1.0f - length(local) * 0.1f, 0.0f);
		float spike = 1.0f / max(abs(local.x) * abs(local.y), 0.003f);
		float tw = 0.75f + 0.25f * sin(time * (0.35f + h * 1.7f) + h * 37.0f);
		bright = min(fall * spike * tw, 1.8f);
	}

	float2 cell2 = floor(uv);
	float h2 = Hash21(cell2 * 0.0014f);
	[branch]
	if (h2 > 0.997f)
	{
		float h3 = Hash21(cell2 * 0.5f);
		float tw = 0.55f + 0.45f * sin(time * (0.9f + h3 * 3.2f) + h3 * 19.0f);
		bright = max(bright, h3 * tw * 1.35f);
	}

	return bright * pow(max(faceAbs, 0.001f), 12.0f);
}

float3 RotateDir(float3 d, float yaw, float pitch)
{
	float Nx = d.y;
	float Ny = d.x;
	float Nz = d.z;
	float sY, cY, sP, cP;
	sincos(yaw, sY, cY);
	sincos(pitch, sP, cP);
	float rx = cY * Nx - sY * Nz;
	float mid = cY * Nz + sY * Nx;
	return float3(rx, cP * Ny + sP * mid, -sP * Ny + cP * mid);
}

float StarsAsm(float3 packed, float time)
{
	float3 d0 = RotateDir(packed, time * 0.006f, sin(time * 0.07f) * 0.018f);
	float3 d1 = RotateDir(packed, time * 0.003f + 0.785398f, -time * 0.002f + 0.785398f);
	float3 a0 = max(abs(float3(d0.z, d0.x, d0.y)), 0.001f);
	float3 a1 = max(abs(float3(d1.z, d1.x, d1.y)), 0.001f);
	float s = 0.0f;
	s += StarFace(d0.xy, a0.x, time);
	s += StarFace(d0.yz, a0.y, time);
	s += StarFace(float2(d0.z, d0.x), a0.z, time);
	s += StarFace(d1.xy, a1.x, time) * 0.85f;
	s += StarFace(d1.yz, a1.y, time) * 0.85f;
	s += StarFace(float2(d1.z, d1.x), a1.z, time) * 0.85f;
	return s;
}

float4 main(PSInput input) : SV_Target
{
	// Procedural VS already wrote Prisma's TEXCOORD.
	float3 v1 = input.worldPos;
	float time = vTime.x;

	float invLen = rsqrt(max(dot(v1, v1), 1e-8f));
	float3 N = v1 * invLen;
	float Ny = N.y;
	float Nx = N.x;
	float Nz = N.z;
	float3 packed = float3(Ny, Nx, Nz);

	float n1 = Noise1D(Ny * 2.0f + 0.35f);
	float3 baseTint = float3(abs(Nx) + n1, n1 * 0.70f, abs(Ny));

	float2 uvA = float2(
		7.0f * Nx * (Nz * Nz) + 13.0f * Ny * (Nx * Nx) + 150.0f,
		7.0f * Ny * (Nz * Nz) + 13.0f * Nz * (Nx * Nx) + 2.0f);
	float fbmA = saturate(FBM4(uvA));
	float hot = min(pow(max(fbmA, 1e-5f), 10.0f) * 8.0f, 1.0f);

	float2 uvB = float2(Nx * 4.0f + 30.0f, Nz * 4.0f + 10.0f);
	float fbmB = FBM4(uvB);
	float gas = fbmB * max(Ny, 0.0f);
	gas = gas * gas;
	float3 magenta = gas * float3(0.78f, 0.10f, 1.00f);

	float3 color = saturate(magenta * (1.0f - hot) + baseTint * hot);

	float3 planetCol = float3(0.0f, 0.0f, 0.0f);
	float planetW = 0.0f;
	[branch]
	if (Ny <= -0.65f)
	{
		float3 q = float3(v1.y, v1.x, v1.z) * invLen + float3(1.0f, 0.0001f, 0.0001f);
		float t = saturate(q.x * 2.857143f);
		float rad = sqrt(t);
		float2 disk = normalize(q.yz) * rad;
		float invR = sqrt(saturate(1.0f - t));

		float sA, cA;
		sincos(time * 0.01f, sA, cA);
		float3 p;
		p.x = disk.x;
		p.y = cA * invR + sA * disk.y;
		p.z = -sA * invR + cA * disk.y;

		float n3 = FBM3Asm(p);
		float2 maskUV = disk.yx * 0.5f + 0.5f;
		float e0 = saturate((0.992f - rad) * 249.999496f);
		e0 = e0 * e0 * (3.0f - 2.0f * e0);
		float e1 = saturate((1.0f - rad) * 200.000198f);
		e1 = e1 * e1 * (3.0f - 2.0f * e1);

		float3 vein = float3(n3 * maskUV.x * 1.2f, 0.0f, n3 * maskUV.y * 0.48f);
		float2 wuv = float2(disk.x, p.z) * 11.0f;
		wuv = wuv * (p.y * p.y) + float2(time * 0.1f, 0.0f);
		wuv += p.y * 3.0f;
		wuv += float2(p.z, p.y) * 1.2f;
		float n2 = FBM4(wuv);
		n2 *= n2;
		float mixW = e1 * n2;
		planetW = max(mixW, e0);
		planetCol = vein * max(disk.y, 0.1f);
		planetCol += mixW * (float3(1.5f, 1.5f, 1.5f) - planetCol);
	}

	float stars = StarsAsm(packed, time);
	float gate = 1.0f - saturate(max(color.r, max(color.g, color.b)));
	color += stars * gate;

	float elev = saturate(-Nz);
	float elevGlow = pow(elev, 18.0f);
	float atanV = atan2(abs(Ny), abs(Nx));
	float streakN = FBM4(float2(Nz * 250.0f + time, atanV * 50.0f + time * 0.2f));
	float3 streakCol = elevGlow * float3(1.15f, 0.70f + streakN * 0.18f, 0.72f);

	float2 mm = float2(v1.z, v1.y) * invLen + float2(-0.96f, 0.03f);
	mm = saturate(mm * float2(-16.666666f, 9.090909f));
	float2 mmS = mm * mm * (3.0f - 2.0f * mm);
	float streakMask = saturate(1.0f - mmS.x * elevGlow * gas * streakN * 0.45f);

	color = lerp(color, planetCol, planetW);
	color += streakCol * streakMask;

	[branch]
	if (vFogParams.w >= 0.5f)
	{
		float fog = (1.0f - mmS.y) * 0.45f;
		color = lerp(color, saturate(vFogColor.rgb), fog);
	}

	return float4(sqrt(saturate(color)), 1.0f);
}
