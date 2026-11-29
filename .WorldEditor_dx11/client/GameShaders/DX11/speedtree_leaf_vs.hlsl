
cbuffer CBPerFrame : register(b0)
{
	matrix matView;
	matrix matProjection;
	float4 vCameraPos;
	float4 vFogParams;
	float4 vFogColor;
	float4 vTime;
	float4 vSunDirection;
	float4 vShadowParams; // w = Specular Light Intensity 0..2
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

cbuffer CBSpeedTree : register(b3)
{
	row_major matrix matWindMatrices[4];
	float4 vTreePos;
	float4 vLeafTables[48];
	float4 vLeafLightingAdj;
	float4 vLightDir;
	float4 vLightDiffuse;
	float4 vLightAmbient;
	float4 vMaterialDiffuse;
	float4 vMaterialAmbient;
	float4 vSpeedTreeFog;
	float4 vLeafBillboardRot[3]; // unused for color cam-billboard; kept for CB layout
	int nNumLeafTables;
	int3 _padST;
};

struct VS_INPUT
{
	float3 Position  : POSITION;
	float4 Color     : COLOR0;
	float2 TexCoord  : TEXCOORD0;
	float4 LeafData  : TEXCOORD2; // x=windIdx*4, y=windW, z=tableReg, w=scalar
};

struct VS_OUTPUT
{
	float4 Position  : SV_POSITION;
	float4 Color     : COLOR0;
	float2 TexCoord  : TEXCOORD0;
	float  FogFactor : TEXCOORD1;
	float3 WorldPos  : TEXCOORD2;
};

VS_OUTPUT main(VS_INPUT input)
{
	VS_OUTPUT output;

	float3 pos = input.Position;
	int windIdx = (int)(input.LeafData.x * 0.25f + 0.5f);
	if (windIdx < 0)
		windIdx = 0;
	if (windIdx > 3)
		windIdx = 3;
	float windW = saturate(input.LeafData.y);
	// Shadow uses the same wind weight as color — muting to 0.12 left a static
	// leaf blob beside the winded trunk shadow (bamboo double-shadow).
	float3 winded = mul(float4(pos, 1.0f), matWindMatrices[windIdx]).xyz;
	pos = lerp(pos, winded, windW);

	float3 leafOff = float3(0.0f, 0.0f, 0.0f);
	const bool bFixedWorldCards = (input.LeafData.w < 0.01f);

	if (!bFixedWorldCards)
	{
		// Vertex stores DX9 register = 4 + cluster*4 + corner.
		int tableIdx = (int)(input.LeafData.z + 0.5f) - 4;
		if (tableIdx < 0)
			tableIdx = 0;
		if (tableIdx > 47)
			tableIdx = 47;
		int corner = tableIdx & 3;
		int base = tableIdx & ~3;

		float scalar = input.LeafData.w;
		if (scalar < 0.01f)
			scalar = 1.0f;

		// Size from SpeedTree table magnitudes (orientation ignored — we rebuild facing).
		float3 t0 = vLeafTables[base].xyz;
		float3 t1 = vLeafTables[min(base + 1, 47)].xyz;
		float3 t2 = vLeafTables[min(base + 2, 47)].xyz;
		float halfW = 0.5f * length(t1 - t0);
		float halfH = 0.5f * length(t2 - t1);
		if (halfW < 0.5f)
			halfW = max(length(t0) * scalar, scalar * 28.0f);
		else
			halfW *= scalar;
		if (halfH < 0.5f)
			halfH = max(length(t2) * scalar, scalar * 28.0f);
		else
			halfH *= scalar;
		// Shadow: keep near-color card size — *0.72/max52 made stick silhouettes.
		if (vRenderFlags.x > 0.5f)
		{
			halfW = clamp(halfW * 0.92f, 8.0f, 180.0f);
			halfH = clamp(halfH * 0.92f, 8.0f, 180.0f);
		}
		else
		{
			halfW = clamp(halfW, 8.0f, 220.0f);
			halfH = clamp(halfH, 8.0f, 220.0f);
		}

		// Camera-facing basis (Metin2 Z-up). Shadow pass: face light instead.
		float3 worldCenter = pos + vTreePos.xyz;
		float3 faceDir;
		if (vRenderFlags.x > 0.5f)
		{
			faceDir = -vSunDirection.xyz;
			if (dot(faceDir, faceDir) < 1e-6f)
				faceDir = -vLightDir.xyz;
			if (dot(faceDir, faceDir) < 1e-6f)
				faceDir = float3(0.45f, 0.35f, 0.82f);
		}
		else
		{
			faceDir = vCameraPos.xyz - worldCenter;
			if (dot(faceDir, faceDir) < 1e-4f)
				faceDir = float3(matView._13, matView._23, matView._33);
		}
		faceDir = normalize(faceDir);

		float3 worldUp = float3(0.0f, 0.0f, 1.0f);
		float3 right = cross(worldUp, faceDir);
		if (dot(right, right) < 1e-6f)
		{
			worldUp = float3(0.0f, 1.0f, 0.0f);
			right = cross(worldUp, faceDir);
		}
		right = normalize(right);
		float3 up = normalize(cross(faceDir, right));

		// SpeedTree corner order: 0=BL, 1=BR, 2=TR, 3=TL
		float2 oc = float2(0.0f, 0.0f);
		if (corner == 0) oc = float2(-1.0f, -1.0f);
		else if (corner == 1) oc = float2(1.0f, -1.0f);
		else if (corner == 2) oc = float2(1.0f, 1.0f);
		else oc = float2(-1.0f, 1.0f);

		leafOff = right * (oc.x * halfW) + up * (oc.y * halfH);
	}

	pos += leafOff;
	pos += vTreePos.xyz;

	float4 worldPos = float4(pos, 1.0f);
	float4 viewPos = mul(worldPos, matView);
	output.Position = mul(viewPos, matProjection);

	output.Color = input.Color;
	output.TexCoord = input.TexCoord;
	output.FogFactor = length(worldPos.xyz - vCameraPos.xyz);
	output.WorldPos = worldPos.xyz;
	return output;
}
