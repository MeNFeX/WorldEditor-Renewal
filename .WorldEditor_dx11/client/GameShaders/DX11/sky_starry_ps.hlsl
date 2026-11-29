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

static const float PI = 3.14159265359f;

float2 CelestialUV(float3 dir)
{
    return float2(atan2(dir.z, dir.x) / (2.0f * PI) + 0.5f,
                  asin(dir.y) / PI + 0.5f);
}

float HashCell(float2 cell)
{
    float2 p = frac(cell * float2(123.23f, 456.34f));
    p += dot(p, p + 45.45f);
    return frac(p.x * p.y);
}

float4 MeteorHash(float layer, float cycle)
{
    float4 p = layer * float4(5.0f, 3.0f, 9.0f, 7.0f)
             + cycle * float4(13.37f, 7.91f, 3.14f, 2.71f);
    p = frac(p * 0.1031f);
    p *= p + 33.33f;
    return frac(p * (p + p));
}

float3 SkyGradient(float elevation)
{
    float latitude = sin(elevation * (0.5f * PI));
    if (latitude >= 0.0f)
    {
        float upper = max(latitude, 0.0f);
        if (upper < 0.5f)
            return lerp(float3(0.025f, 0.040f, 0.100f),
                        float3(0.008f, 0.015f, 0.060f),
                        smoothstep(0.0f, 0.5f, upper));

        return lerp(float3(0.008f, 0.015f, 0.060f),
                    float3(0.002f, 0.003f, 0.018f),
                    smoothstep(0.5f, 1.0f, upper));
    }

    return lerp(float3(0.025f, 0.040f, 0.100f),
                float3(0.020f, 0.030f, 0.070f),
                saturate(-latitude * 3.0f));
}

float3 MilkyWay(float3 dir)
{
    float band = dot(dir, float3(0.6f, 0.3f, 0.1f)) * 3.5f;
    band = exp(-band * band);
    float structure = (sin(dot(dir.xz, float2(15.0f, 12.0f))) * 0.5f + 0.5f)
                    * (sin(dot(dir.yx, float2(20.0f, 8.0f))) * 0.5f + 0.5f);
    return band * float3(0.060f, 0.070f, 0.120f) * (structure * 0.5f + 0.5f);
}

float3 StarCell(float2 cell, float2 local, float time)
{
    float h = HashCell(cell);
    float4 rnd = h * float4(534.0f, 165.0f, 2434.0f, 18.3f);
    rnd.xyz = frac(rnd.xyz);

    float2 offset = float2(h - 0.5f, rnd.y - 0.5f);
    float2 delta = local - offset;
    float dist = length(delta);
    float rarity = smoothstep(0.95f, 0.50f, rnd.x);

    float shape = min(0.003f / dist, 1.0f);
    float crossA = max(1.0f - abs(delta.x * delta.y * 80000.0f), 0.0f);
    float2 diagonal = float2((delta.x - delta.y) * 0.70710678f,
                             (delta.x + delta.y) * 0.70710678f);
    float crossB = max(1.0f - abs(diagonal.x * diagonal.y * 80000.0f), 0.0f);
    shape += rarity * (crossA * 0.30f + crossB * 0.10f);
    shape *= rarity * smoothstep(0.30f, 0.05f, dist);

    float3 tint = sin(rnd.z * float3(24.6f, 36.9f, 110.7f)) * 0.5f + 0.5f;
    tint *= float3(1.0f, 0.5f, rnd.x * 0.5f + 1.0f);

    float twinkle = (sin(time * 0.15f + rnd.w) * 0.5f + 0.5f) * 0.5f;
    twinkle += (sin(h * 47.1f + time * 0.09f) * 0.5f + 0.5f) * 0.30f;
    twinkle += (sin(h * 83.7f + time * 0.04f) * 0.5f + 0.5f) * 0.20f;
    twinkle = twinkle * 0.40f + 0.70f;
    return tint * (rnd.x * shape * twinkle);
}

float3 StarField(float2 uv, float time)
{
    float3 stars = 0.0f;
    [loop] for (int layer = 0; layer < 4; ++layer)
    {
        float layerPhase = layer * 0.25f;
        float phase = frac(time * 0.01f + layerPhase);
        float scale = lerp(50.0f, 12.0f, phase);
        float fade = phase * smoothstep(1.0f, 0.9f, phase);
        float2 grid = float2(uv.x * 2.0f, uv.y) * scale + layerPhase * 343.0f;
        float2 baseCell = floor(grid);
        float2 local = frac(grid) - 0.5f;
        float3 layerColor = 0.0f;

        [loop] for (int y = -1; y <= 1; ++y)
        {
            [loop] for (int x = -1; x <= 1; ++x)
            {
                float2 neighbor = float2(x, y);
                layerColor += StarCell(baseCell + neighbor,
                                       local - neighbor, time);
            }
        }
        stars += layerColor * fade;
    }
    return stars;
}

float SegmentGlow(float2 samplePos, float2 startPos, float2 endPos)
{
    float2 segment = endPos - startPos;
    float segmentLength = max(length(segment), 0.001f);
    float along = saturate(dot(samplePos - startPos, segment / segmentLength) / segmentLength);
    float distanceToSegment = length(samplePos - (startPos + segment * along));
    float width = lerp(0.003f, 0.002f, along);
    float glow = smoothstep(width, 0.0f, distanceToSegment);
    return glow * along;
}

float3 Meteors(float2 uv, float time)
{
    float3 result = 0.0f;
    [loop] for (int i = 0; i < 3; ++i)
    {
        float fi = (float)i;
        float duration = fi * 3.5f + 8.0f;
        float absolutePhase = (time + fi * 7.31f) / duration;
        float phase = frac(absolutePhase);
        float travel = phase * duration;
        if (travel > 0.8f)
            continue;

        float cycle = floor(absolutePhase);
        float4 random = MeteorHash(fi, cycle);
        random = random * float4(0.80f, 0.35f, 0.80f, 0.30f)
               + float4(0.10f, 0.55f, 0.30f, 0.50f);

        float2 direction = random.w * float2(cos(random.z), -sin(random.z));
        float2 head = random.xy + direction * travel;
        float2 tail = head - direction * 0.12f;
        float trail = SegmentGlow(uv, tail, head);
        trail *= smoothstep(0.0f, 0.1f, travel);
        trail *= smoothstep(0.8f, 0.6f, travel);
        result += trail * float3(1.50f, 1.425f, 1.275f);
    }
    return result;
}

float4 main(PSInput input) : SV_Target
{
    float3 ameriaDir = normalize(input.worldPos - vCameraPos.xyz);
    float3 dir = float3(ameriaDir.x, ameriaDir.z, ameriaDir.y);
    float time = vTime.x;
    float3 color = SkyGradient(dir.y);

    float milkyFade = smoothstep(0.0f, 0.20f, dir.y + 0.05f);
    color += MilkyWay(dir) * milkyFade;

    float2 uv = CelestialUV(dir);
    if (dir.y > -0.05f)
        color += StarField(uv, time) * 1.35f * smoothstep(0.0f, 0.15f, dir.y + 0.05f);
    if (dir.y > 0.10f)
        color += Meteors(uv, time) * smoothstep(0.10f, 0.25f, dir.y);

    if (vFogParams.w >= 0.5f)
    {
        float fog = (1.0f - smoothstep(0.02f, 0.07f, dir.y)) * 0.70f;
        color = lerp(color, saturate(vFogColor.rgb), fog);
    }
    return float4(color, 1.0f);
}
