Texture2D texEffect : register(t0);
SamplerState samEffect : register(s0);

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
    float4 Position : SV_POSITION;
    float4 Color : COLOR0;
    float2 TexCoord : TEXCOORD0;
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
    uint op = (uint)(vParticleParams.x + 0.5f);
    if (op == 11)
    {
        float2 uv = saturate(input.TexCoord);
        float x = abs(uv.x * 2.0f - 1.0f);
        float rise = pow(1.0f - uv.y, 1.35f);
        float flare = 1.0f - smoothstep(0.10f + 0.20f * uv.y, 0.32f + 0.20f * uv.y, x);
        float core = 1.0f - smoothstep(0.035f, 0.12f, x);
        float envelope = 1.0f - smoothstep(0.0f, 0.52f, length(float2(x * 1.55f, uv.y * 2.65f)));
        float alpha = saturate((flare * 0.54f + core * 0.26f + envelope * 0.58f) * rise * 1.08f) * input.Color.a;
        clip(alpha - 0.008f);
        return float4(saturate(input.Color.rgb), alpha);
    }

    float4 tex = texEffect.Sample(samEffect, input.TexCoord);
    float3 color = CombineColor(tex.rgb, input.Color.rgb, op);
    float alpha = tex.a * input.Color.a;

    // A1/DXT1 sheets (buff rays, yeongi, cold_smoke) store the shape in RGB
    // and leave alpha at 1. Feeding luminance into alpha as well squares the
    // falloff under SRCALPHA+ONE, so the halo dies and only the hot core
    // remains (thin streaks). Drop the near-black DXT veil; keep RGB as authored.
    bool additiveOpaque = (op != 12 && op != 13
        && vParticleParams.y > 1.5f && vParticleParams.y < 2.5f
        && tex.a > 0.95f);
    if (additiveOpaque)
    {
        float lum = dot(tex.rgb, float3(0.299f, 0.587f, 0.114f));
        if (lum < 0.04f)
            alpha = 0.0f;
    }
    if (op == 12)
    {
        // Skill color: shape = lum*alpha (skill MSE usually have flat alpha=1, shape in RGB).
        float lum = dot(tex.rgb, float3(0.299f, 0.587f, 0.114f));
        float textureMask = saturate(lum * tex.a);
        float skillMax = max(input.Color.r, max(input.Color.g, input.Color.b));
        float isDark = 1.0f - step(0.05f, skillMax);
        // Additive buffs: one coverage in RGB. A second mask in alpha
        // squared the falloff under SRCALPHA+ONE (thin streaks).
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
    }
    else if (op == 13)
    {
        // Effect/shining color: dark-base MSE (ridack goldblack) keep shape in alpha
        // with low RGB — product would clip them. max() is safe here because those
        // textures have shaped alpha (not flat opaque sheets like skill FX).
        float lum = dot(tex.rgb, float3(0.299f, 0.587f, 0.114f));
        float textureMask = saturate(max(lum * 1.25f, tex.a));
        float skillMax = max(input.Color.r, max(input.Color.g, input.Color.b));
        float isDark = 1.0f - step(0.05f, skillMax);
        color = lerp(input.Color.rgb * textureMask, input.Color.rgb, isDark);
        alpha = saturate(input.Color.a * textureMask * lerp(1.35f, 1.55f, isDark));
    }
    // Soft-lim bright hit/crit/penetration particles — stops DLSS cyan sparkle without hiding FX.
    if (op == 5 || op == 6 || op == 7 || op == 9)
        color *= 0.55f;
    float cMax = max(color.r, max(color.g, color.b));
    if (cMax > 1.0f)
        color *= 1.0f / cMax;
    color = saturate(color);
    alpha = saturate(alpha);

    clip(alpha - 0.004f);
    return float4(color, alpha);
}
