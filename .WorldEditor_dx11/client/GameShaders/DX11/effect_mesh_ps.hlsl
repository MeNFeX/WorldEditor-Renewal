cbuffer CBPerFrame : register(b0)
{
    matrix matView;
    matrix matProjection;
    float4 vCameraPos;
    float4 vFogParams;
    float4 vFogColor;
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

Texture2D texEffect : register(t0);
SamplerState samEffect : register(s0);

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float2 TexCoord : TEXCOORD0;
    float3 WorldPos : TEXCOORD1;
    float4 Color : COLOR0;
};

float3 CombineColor(float3 tex, float3 factor, uint op)
{
    // Op 12/13 handled in main (skill/effect hue replace via luminance mask).
    if (op == 12 || op == 13)
        return factor;
    if (op == 2) return tex;
    if (op == 3) return factor;
    if (op == 4) return tex * factor;
    if (op == 5) return tex * factor * 2.0f;
    if (op == 6) return tex * factor * 4.0f;
    if (op == 7) return tex + factor;
    float3 centered = saturate(tex + factor) - 0.5f;
    if (op == 8) return centered;
    if (op == 9) return centered * 2.0f;
    if (op == 10) return factor - tex;
    return tex * factor;
}

float4 main(PS_INPUT input) : SV_TARGET
{
    float4 tex = texEffect.Sample(samEffect, input.TexCoord);
    uint op = (uint)(vParticleParams.x + 0.5f);
    float3 color = CombineColor(tex.rgb, input.Color.rgb, op);
    float alpha = tex.a * input.Color.a;
    if (op == 12)
    {
        float lum = dot(tex.rgb, float3(0.299f, 0.587f, 0.114f));
        float textureMask = saturate(lum * tex.a);
        float skillMax = max(input.Color.r, max(input.Color.g, input.Color.b));
        float isDark = 1.0f - step(0.05f, skillMax);
        // Additive buff rays (dest ONE): keep the falloff in RGB only.
        // SRCALPHA+ONE also multiplies by alpha, so a second mask squared the
        // glow into thin streaks (1eb57bd, 2026-10-10).
        bool additive = (vParticleParams.y > 1.5f && vParticleParams.y < 2.5f);
        if (additive && isDark < 0.5f)
        {
            color = input.Color.rgb * textureMask;
            alpha = saturate(input.Color.a);
        }
        else
        {
            color = lerp(input.Color.rgb * textureMask, input.Color.rgb, isDark);
            alpha = saturate(input.Color.a * textureMask * lerp(1.25f, 1.50f, isDark));
        }
        clip(alpha - 0.004f);
    }
    else if (op == 13)
    {
        float lum = dot(tex.rgb, float3(0.299f, 0.587f, 0.114f));
        float textureMask = saturate(max(lum * 1.25f, tex.a));
        float skillMax = max(input.Color.r, max(input.Color.g, input.Color.b));
        float isDark = 1.0f - step(0.05f, skillMax);
        color = lerp(input.Color.rgb * textureMask, input.Color.rgb, isDark);
        alpha = saturate(input.Color.a * textureMask * lerp(1.35f, 1.55f, isDark));
        clip(alpha - 0.004f);
    }

    if (vFogParams.w > 0.5f)
    {
        float distanceToCamera = distance(input.WorldPos, vCameraPos.xyz);
        float fog = saturate((vFogParams.y - distanceToCamera) /
            max(vFogParams.y - vFogParams.x, 0.0001f));
        color = lerp(vFogColor.rgb, color, fog);
    }
    return float4(color, alpha);
}
