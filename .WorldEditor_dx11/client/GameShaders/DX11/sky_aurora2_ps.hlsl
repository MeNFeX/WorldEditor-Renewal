// Procedural green aurora for the Ameria/Metin2 DirectX 11 sky pipeline.
// Compatible with sky_vs.hlsl. No textures, audio, sun or extra buffers.
// "Aurora 2" sky mode (contributed shader).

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

struct PS_INPUT
{
    float4 Position  : SV_POSITION;
    float4 Color     : COLOR0;
    float2 TexCoord  : TEXCOORD0;
    float2 TexCoord2 : TEXCOORD1;
    float3 WorldPos  : TEXCOORD2;
    float2 ScreenPos : TEXCOORD3;
    float  Height    : TEXCOORD4;
    float2 LocalPos  : TEXCOORD5;
};

float Hash31(float3 p)
{
    p = frac(p * 0.1031f);
    p += dot(p, p.yzx + 33.33f);
    return frac((p.x + p.y) * p.z);
}

float3 Hash33(float3 p)
{
    p = float3(dot(p, float3(127.1f, 311.7f, 74.7f)),
               dot(p, float3(269.5f, 183.3f, 246.1f)),
               dot(p, float3(113.5f, 271.9f, 124.6f)));
    return frac(sin(p) * 43758.5453f);
}

float Noise3D(float3 p)
{
    float3 i = floor(p);
    float3 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);

    float n000 = Hash31(i + float3(0, 0, 0));
    float n100 = Hash31(i + float3(1, 0, 0));
    float n010 = Hash31(i + float3(0, 1, 0));
    float n110 = Hash31(i + float3(1, 1, 0));
    float n001 = Hash31(i + float3(0, 0, 1));
    float n101 = Hash31(i + float3(1, 0, 1));
    float n011 = Hash31(i + float3(0, 1, 1));
    float n111 = Hash31(i + float3(1, 1, 1));

    float nx00 = lerp(n000, n100, f.x);
    float nx10 = lerp(n010, n110, f.x);
    float nx01 = lerp(n001, n101, f.x);
    float nx11 = lerp(n011, n111, f.x);
    return lerp(lerp(nx00, nx10, f.y), lerp(nx01, nx11, f.y), f.z);
}

float FBM3(float3 p)
{
    float value = 0.0f;
    float amplitude = 0.5f;
    [unroll] for (int octave = 0; octave < 4; ++octave)
    {
        value += Noise3D(p) * amplitude;
        p = p * 2.02f + float3(0.17f, 0.11f, 0.13f);
        amplitude *= 0.5f;
    }
    return value;
}

float3 RotateAroundZ(float3 dir, float angle)
{
    float s = sin(angle), c = cos(angle);
    return float3(dir.x * c - dir.y * s, dir.x * s + dir.y * c, dir.z);
}

float2 Rotate2D(float2 p, float angle)
{
    float s = sin(angle), c = cos(angle);
    return float2(c * p.x - s * p.y, s * p.x + c * p.y);
}

float Tri(float x)
{
    return clamp(abs(frac(x) - 0.5f), 0.01f, 0.49f);
}

float2 Tri2(float2 p)
{
    return float2(Tri(p.x) + Tri(p.y), Tri(p.y + Tri(p.x)));
}

float TriNoise2D(float2 p, float time)
{
    float z = 1.8f;
    float z2 = 2.5f;
    float rz = 0.0f;
    p = Rotate2D(p, p.x * 0.06f);
    float2 bp = p;

    [unroll] for (int octave = 0; octave < 4; ++octave)
    {
        float2 dg = Rotate2D(Tri2(bp * 1.85f) * 0.75f, time);
        p -= dg / z2;
        bp *= 1.3f;
        z2 *= 0.45f;
        z *= 0.42f;
        p *= 1.21f + (rz - 1.0f) * 0.02f;
        rz += Tri(p.x + Tri(p.y)) * z;
        p = Rotate2D(p, 2.84159265f);
    }
    return clamp(1.0f / pow(rz * 29.0f, 1.3f), 0.0f, 0.55f);
}

float Hash21(float2 p)
{
    return frac(sin(dot(p, float2(12.9898f, 4.1414f))) * 43758.5453f);
}

float4 Aurora(float3 dir, float2 fragCoord, float time)
{
    float4 result = 0.0f;
    float4 averageColor = 0.0f;
    float horizon = abs(dir.z);
    float jitter = 0.006f * Hash21(fragCoord);

    [loop] for (int stepIndex = 0; stepIndex < 28; ++stepIndex)
    {
        float depthStep = (float)stepIndex;
        float depth = (0.8f + pow(max(depthStep, 0.0001f), 1.4f) * 0.002f)
                    / (horizon * 2.0f + 0.4f);
        depth -= jitter * smoothstep(0.0f, 15.0f, depthStep);

        // The original shader is Y-up. Ameria's sky direction is Z-up.
        float2 samplePosition = dir.yx * depth;
        float density = TriNoise2D(samplePosition, time * 0.06f);
        float3 stepColor = (sin(1.0f - float3(2.15f, -0.5f, 1.2f)
                                + depthStep * 0.043f) * 0.5f + 0.5f) * density;
        float4 sampleColor = float4(stepColor, density);
        averageColor = lerp(averageColor, sampleColor, 0.5f);
        result += averageColor * exp2(-depthStep * 0.065f - 2.5f)
                * smoothstep(0.0f, 5.0f, depthStep);
    }

    result *= saturate(horizon * 15.0f + 0.4f);
    result = smoothstep(0.0f, 1.0f, saturate(result * 1.2f));
    return result;
}

float3 Stars(float3 dir, float time)
{
    float2 uv = float2(atan2(dir.y, dir.x) * 0.15915494f + 0.5f,
                       asin(clamp(dir.z, -1.0f, 1.0f)) * 0.31830989f + 0.5f);
    float2 grid = float2(420.0f, 180.0f);
    float2 starCell = floor(uv * grid);
    float2 localPos = frac(uv * grid);
    float3 rnd = Hash33(float3(starCell, 17.0f));

    // Rare, sub-pixel round stars instead of bright square hash cells.
    float keep = step(0.9975f, rnd.z);
    float2 starPos = 0.20f + rnd.xy * 0.60f;
    float distanceToStar = length(localPos - starPos);
    float radius = lerp(0.045f, 0.105f, rnd.x);
    float antialiasWidth = max(fwidth(distanceToStar), 0.012f);
    float starPoint = 1.0f - smoothstep(radius - antialiasWidth,
                                        radius + antialiasWidth, distanceToStar);
    float twinkle = 0.82f + 0.18f * sin(time * (0.45f + rnd.y) + rnd.x * 6.2831853f);
    float brightness = keep * starPoint * twinkle * lerp(0.35f, 0.82f, rnd.x);
    return lerp(float3(0.70f, 0.80f, 1.0f), float3(1.0f, 0.95f, 0.84f), rnd.y)
         * brightness;
}

float3 ApplySkyHorizonFog(float3 color, float gradientHeight)
{
    if (vFogParams.w < 0.5f)
        return color;
    float fogAmount = smoothstep(0.88f, 0.999f, saturate(gradientHeight)) * 0.18f;
    return lerp(color, saturate(vFogColor.rgb), min(fogAmount, 0.22f));
}

float4 main(PS_INPUT input) : SV_TARGET
{
    float3 dir = normalize(input.WorldPos - vCameraPos.xyz);
    float elevation = saturate(dir.z);
    float time = vTime.x;

    float3 zenithColor = float3(0.018f, 0.060f, 0.092f);
    float3 horizonColor = float3(0.030f, 0.115f, 0.145f);
    float3 sky = lerp(horizonColor, zenithColor, pow(elevation, 0.48f));
    float4 aurora = Aurora(dir, input.Position.xy, time);
    sky = aurora.rgb + sky * (1.0f - aurora.a);
    sky += Stars(RotateAroundZ(dir, time * 0.0015f), time);
    sky = ApplySkyHorizonFog(sky, input.Height);
    return float4(max(sky, 0.0f), 1.0f);
}
