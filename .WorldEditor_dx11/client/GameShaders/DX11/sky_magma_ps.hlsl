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

float Hash21(float2 p)
{
    float3 p3 = frac(float3(p.x, p.y, p.x) * float3(0.1031f, 0.1030f, 0.0973f));
    p3 += dot(p3, p3.yzx + 33.33f);
    return frac((p3.x + p3.y) * p3.z);
}

float Quintic(float x)
{
    return x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f);
}

float Noise2D(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    float2 u = float2(Quintic(f.x), Quintic(f.y));
    float a = Hash21(i);
    float b = Hash21(i + float2(1, 0));
    float c = Hash21(i + float2(0, 1));
    float d = Hash21(i + float2(1, 1));
    return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
}

float2 NextOctave(float2 p)
{
    return float2(1.2f * p.x - 1.6f * p.y, 1.6f * p.x + 1.2f * p.y);
}

float FBM5(float2 p)
{
    float value = 0.0f;
    float amplitude = 0.5f;
    [unroll] for (int octave = 0; octave < 5; ++octave)
    {
        value += Noise2D(p) * amplitude;
        p = NextOctave(p);
        amplitude *= 0.5f;
    }
    return value;
}

float FBM4(float2 p)
{
    float value = 0.0f;
    float amplitude = 0.5f;
    [unroll] for (int octave = 0; octave < 4; ++octave)
    {
        value += Noise2D(p) * amplitude;
        p = NextOctave(p);
        amplitude *= 0.5f;
    }
    return value;
}

float EmberLayer(float2 uv, float scale, float seed, float time)
{
    float2 q = uv * scale + float2(time * 0.035f, -time * (0.38f + seed * 0.002f));
    float2 cell = floor(q);
    float2 local = frac(q) - 0.5f;
    float h = Hash21(cell + seed);
    float2 offset = float2(Hash21(cell + seed + 17.3f), Hash21(cell + seed + 41.7f)) - 0.5f;
    local -= offset * 0.58f;

    float size = lerp(0.018f, 0.040f, Hash21(cell + seed + 73.1f));
    float core = 1.0f - smoothstep(size * 0.22f, size, length(local));
    float tail = (1.0f - smoothstep(size * 0.30f, size * 1.15f, abs(local.x)))
               * smoothstep(-size * 0.20f, size * 0.25f, local.y)
               * (1.0f - smoothstep(size * 0.20f, size * 3.8f, local.y));
    float flicker = 0.55f + 0.45f * sin(time * (3.0f + h * 2.5f) + h * 31.0f);
    return step(0.91f, h) * (core + tail * 0.24f) * flicker;
}

float3 MagmaBackground(float3 dir, float time)
{
    float latitude = sin(dir.y * 1.57079632679f);
    float3 color;

    if (latitude >= 0.0f)
    {
        float upper = smoothstep(0.0f, 0.5f, max(latitude, 0.0f));
        color = lerp(float3(0.80f, 0.25f, 0.020f),
                     float3(0.15f, 0.020f, 0.005f), upper);
        float zenith = smoothstep(0.5f, 1.0f, max(latitude, 0.0f));
        float3 zenithColor = lerp(float3(0.15f, 0.020f, 0.005f),
                                  float3(0.020f, 0.005f, 0.005f), zenith);
        color = lerp(color, zenithColor, smoothstep(0.45f, 0.55f, max(latitude, 0.0f)));
    }
    else
    {
        color = float3(0.80f, 0.25f, 0.020f)
              + saturate(-latitude * 3.0f) * float3(0.20f, 0.15f, 0.030f);
    }

    float pulse = (sin(time * 1.2f) * 0.3f + 0.7f)
                * saturate(1.0f - latitude * 2.5f);
    return color + pulse * float3(0.15f, 0.060f, 0.0075f);
}

float4 main(PSInput input) : SV_Target
{
    float3 ameriaDir = normalize(input.worldPos - vCameraPos.xyz);
    float3 dir = float3(ameriaDir.x, ameriaDir.z, ameriaDir.y);
    float time = vTime.x;
    float3 color = MagmaBackground(dir, time);

    if (dir.y > -0.1f)
    {
        float2 plane = dir.xz / (sqrt(dir.y * dir.y + 0.01f) + 0.5f);
        float fieldA = FBM5(plane * 3.0f + time * float2(0.055f, 0.024f));
        float fieldB = FBM5(plane * 5.0f + time * float2(-0.038f, 0.046f));
        float detail = FBM4(plane * 8.0f + time * float2(0.018f, -0.028f));

        float maskA = smoothstep(0.20f, 0.55f, fieldA);
        float maskB = smoothstep(0.25f, 0.60f, fieldB);
        float maskC = smoothstep(0.30f, 0.65f, detail);
        float lava = min(maskA * 0.50f + maskB * 0.30f + maskC * 0.20f, 1.0f);
        lava *= smoothstep(-0.05f, 0.10f, dir.y);

        float3 lavaColor = float3(0.080f, 0.040f, 0.020f);
        lavaColor += maskA * float3(0.312f, 0.048f, 0.000f);
        lavaColor += maskB * float3(0.150f, 0.060f, 0.0075f);
        float glow = (sin(time * 1.2f) * 0.3f + 0.7f)
                   * saturate(1.0f - dir.y * 3.0f);
        float localPulse = 0.72f + 0.28f * sin(time * 1.65f + fieldA * 9.0f + fieldB * 5.0f);
        float hotPulse = smoothstep(0.40f, 0.82f, fieldA * 0.62f + detail * 0.38f) * localPulse;
        lavaColor += glow * float3(0.150f, 0.060f, 0.0075f);
        lavaColor += hotPulse * float3(0.22f, 0.055f, 0.002f);
        color = lerp(color, lavaColor, lava * 0.85f);
    }

    float2 sphereUV = float2(atan2(dir.z, dir.x) * 0.15915494f,
                             asin(clamp(dir.y, -1.0f, 1.0f)) * 0.31830989f);
    float embers = EmberLayer(sphereUV, 34.0f, 7.0f, time) * 0.82f
                 + EmberLayer(sphereUV, 57.0f, 29.0f, time) * 0.48f;
    float emberFade = smoothstep(-0.05f, 0.12f, dir.y) * (1.0f - smoothstep(0.58f, 0.90f, dir.y));
    color += embers * emberFade * float3(1.00f, 0.34f, 0.035f);
    color += saturate(embers * embers * 1.8f) * emberFade * float3(1.00f, 0.70f, 0.18f);

    if (vFogParams.w >= 0.5f)
        color = lerp(color, saturate(vFogColor.rgb),
                     (1.0f - smoothstep(-0.02f, 0.03f, dir.y)) * 0.70f);
    return float4(color, 1.0f);
}
