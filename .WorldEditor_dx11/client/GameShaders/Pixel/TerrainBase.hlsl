struct PS_INPUT

{

    float4 Position : POSITION;

    float2 UV : TEXCOORD0;

    float2 UV2 : TEXCOORD1;

    float3 Normal : TEXCOORD2;

    float4 WorldPos : TEXCOORD4;

    float3 Tangent : TEXCOORD5;

    float4 LightViewPosition1 : TEXCOORD6;

    float4 LightViewPosition2 : TEXCOORD7;

    float3 ScreenPos : TEXCOORD8;

    float4 Diffuse : COLOR0;

};



float3 MaterialDiffuse : register(c0);

float3 LightDirection : register(c1);

float4 LightDiffuse : register(c2);

float4 AmbientColor : register(c3);

float3 CameraPos : register(c4);

float4 FogColor : register(c5);

float2 FogRange : register(c6);

float3 MaterialSpecular : register(c7);

float Shininess : register(c8);

float3 LightSpecular : register(c9);

float textureDiffusePower : register(c10);

float SpecularLight : register(c11);

float enableSpecular : register(c13);

float terrainLightMultiply : register(c14);

float alphaOverride : register(c15);

float uv : register(c17);

float textureSpecularPower : register(c18);

float snowThreshold : register(c85);

float3 characterPosition : register(c86);

float puddleThreshold : register(c87);

float kingdomSelector : register(c88);

float isNight : register(c89);

float isStorm : register(c90);

float g_terrainClassicMode : register(c91);   // 1 = Graphics OFF (flat classic terrain), 0 = ON (dynamic)
float g_shadowOpacity : register(c92);        // terrain cascade shadow strength 0..1 (Shadow Opacity slider)
float g_terrainNormalStrength : register(c84);  // normal-map relief strength 0.5..1.5 (Putere relief teren)
float g_terrainNormalMapEnable : register(c16); // 1 = terrain normal maps on, 0 = off (Normal maps teren toggle, ON only)
float g_thunderFlash : register(c79);           // lightning flash multiplier (1.0 normal, >1 brightens during a strike)
row_major float4x4 g_matCookieProj : register(c80);   // world->cookie UV (Graphics OFF char shadow). row_major: D3DX matrix uploaded raw (rows in c80-c83) so mul(WorldPos,M) = WorldPos*M, matching the old fixed-function texture transform.

float time : register(c73);

float3 PrevieousCharacterPosition : register(c93);

float isMoving : register(c94);

float isSnow : register(c95);

float g_puddleReflectOpacity : register(c96);   // in-game slider: puddle reflection opacity (0..1)
float g_puddleEnable : register(c97);            // puddle ON/OFF toggle (0 = off, 1 = on)



sampler2D DiffuseTexture : register(s0);

sampler2D SplatTexture : register(s1);

sampler2D NormalMap : register(s2);

sampler2D shadowMap1 : register(s3);

sampler2D SpecularMap : register(s4);

sampler2D normalMap1 : register(s5);

sampler2D shadowMap2 : register(s6);

sampler2D ReflectionTexture : register(s7);

sampler2D foamTexture : register(s8);

sampler2D snowTexture : register(s9);

sampler2D BakedShadowTexture : register(s10);   // classic baked shadowmap.dds (Graphics OFF only)
sampler2D CookieTexture : register(s11);         // character cookie shadow (Graphics OFF only)



static const float2 pcfOffsets[30] =

{

    float2(0.0000, 0.0000), float2(0.5000, 0.0000), float2(0.3536, 0.3536),

    float2(0.0000, 0.5000), float2(-0.3536, 0.3536), float2(-0.5000, 0.0000),

    float2(-0.3536, -0.3536), float2(-0.0000, -0.5000), float2(0.3536, -0.3536),

    float2(1.0000, 0.0000), float2(0.8660, 0.5000), float2(0.5000, 0.8660),

    float2(0.0000, 1.0000), float2(-0.5000, 0.8660), float2(-0.8660, 0.5000),

    float2(-1.0000, 0.0000), float2(-0.8660, -0.5000), float2(-0.5000, -0.8660),

    float2(-0.0000, -1.0000), float2(0.5000, -0.8660), float2(0.8660, -0.5000),

    float2(1.5000, 0.0000), float2(1.1491, 0.9642), float2(0.2605, 1.4772),

    float2(-0.7500, 1.2990), float2(-1.4095, 0.5130), float2(-1.4095, -0.5130),

    float2(-0.7500, -1.2990), float2(0.2605, -1.4772), float2(1.1491, -0.9642)

};



float2 clipSpaceToTextureSpace(float4 clipSpace)

{

    float2 cs = clipSpace.xy;

    return float2(0.5f * cs.x, -0.5f * cs.y) + 0.5f;

}



float random(float2 co)

{

    // Precision-robust hash (Dave Hoskins style, no sin). The old frac(sin(dot(co,k))*43758) loses precision
    // when co is large (here co = floor(WorldPos*0.004) ~ 120..280 at world coords ~30000-70000): sin of a
    // huge argument can't be reduced accurately in fp32 -> the "random" values become banded/correlated, which
    // showed up as the per-cell square GRID (cells ~250u ~= terrain patch size). This hash frac()s co down to
    // [0,1) first, so it stays accurate at any world coordinate -> proper organic noise, no grid.
    float3 p3 = frac(float3(co.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.x + p3.y) * p3.z);

}



float smoothNoise(float2 uv)

{

    float2 i = floor(uv);

    float2 f = frac(uv);

    f = f * f * (3.0 - 2.0 * f);

    float a = random(i);

    float b = random(i + float2(1.0, 0.0));

    float c = random(i + float2(0.0, 1.0));

    float d = random(i + float2(1.0, 1.0));

    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);

}



float isWithinPuddle(float2 uv, float3 normal)

{

    float noiseScale = 1.0;

    float noiseValue = smoothNoise(uv * noiseScale);

    float puddleLocalThreshold = puddleThreshold;

    if (isSnow)

        puddleLocalThreshold = 0.3f;

    float puddlePresence = smoothstep(puddleLocalThreshold - 0.4, puddleLocalThreshold + 0.4, noiseValue);

    // Flatness gate (Nidavelir original): puddles only on flat ground, not walls/slopes -> organic patches,
    // NOT water over the whole plane. (The square grid was the random() hash precision, now fixed separately,
    // so restoring this gate does NOT bring the grid back.)
    float flatThreshold = 1e-10;
    float flatnessFactor = 0.15;
    float smoothX = smoothstep(flatThreshold, flatThreshold + flatnessFactor, abs(normal.x));
    float smoothY = smoothstep(flatThreshold, flatThreshold + flatnessFactor, abs(normal.y));
    float isFlatSurface = 0.0f;
    if (smoothX < 1.0f && smoothY < 1.0f)
        isFlatSurface = smoothstep(0.0, 1.0, 1.0f - max(smoothX, smoothY));

    return puddlePresence * isFlatSurface;

}



float4 main(PS_INPUT input) : SV_TARGET

{

    float2 reflection = 0.5 * (1.0 - input.ScreenPos.xy);

    float2 foamUV;

    foamUV.x = 0.01 + 0.98 * (input.WorldPos.x * 0.001);

    foamUV.y = 0.01 + 0.98 * (input.WorldPos.y * 0.001);

    float timer = time;

    // Coverage = continuous WORLD-position noise (seamless, no grid now that random() is precision-robust);
    // flatness gate uses input.Normal (Nidavelir) so puddles form only on flat ground = organic patches.
    // g_puddleEnable (ON/OFF toggle): 0 zeroes isPuddle entirely -> NO reflection, NO foam, NO wet at all.
    float isPuddle = isWithinPuddle(input.UV, input.Normal);
    isPuddle *= g_puddleEnable;

    if (!isPuddle)

        timer = 0.0f;

    float2 animatedUV1 = foamUV + float2(-timer * 0.2 * 0.0001975f, 0.0);

    float2 animatedUV2 = foamUV + float2(timer * 0.2 * 0.0001975f, 0.0);

    if (isSnow > 0.5f)

    {

        animatedUV1 = foamUV;

        animatedUV2 = foamUV;

    }

    float3 normalMapSample1 = tex2D(normalMap1, animatedUV1).rgb;

    float3 normalMapSample2 = tex2D(normalMap1, animatedUV2).rgb;

    float3 blendedNormal = normalize((normalMapSample1 * 2.0 - 1.0) + (normalMapSample2 * 2.0 - 1.0));

    float perturbationScale = (isSnow > 0.5f) ? 0.6 : 0.025;

    float2 perturbedUV = reflection + (blendedNormal.xy * 0.5) * perturbationScale;

    float flatness = 1.0f - saturate(abs(input.Normal.y));

    flatness = smoothstep(0.0, 1.0, flatness);

    float4 baseColor = tex2D(DiffuseTexture, input.UV / uv);

    float4 snowColor = tex2D(snowTexture, input.UV / uv);

    float snowBlendFactor = saturate((1.0f - 0.5f) * snowThreshold * 4.0f);

    snowBlendFactor *= flatness;

    float4 Color = lerp(baseColor, snowColor, snowBlendFactor);

    float calculatedAlpha = tex2D(SplatTexture, input.UV2).a;

    Color.a = min(1.0, calculatedAlpha * 1.5f);

    float3 baseNormal = normalize((tex2D(NormalMap, input.UV / uv).rgb * 2.0f) - 1.0f);

    float3 detailNormal = blendedNormal * 0.35f;

    float3 fullNormal = normalize(baseNormal + detailNormal);

    // Putere relief teren (slider): scale the tangent-space perturbation (xy), then renormalize.
    fullNormal.xy *= g_terrainNormalStrength;
    fullNormal = normalize(fullNormal);

    float snowFade = saturate(((snowThreshold * 3.0f) - 0.5f));

    snowFade = smoothstep(0.0, 1.0, snowFade);

    float3 flatNormal = float3(0.0f, 0.0f, 1.0f);

    float3 NM = normalize(lerp(fullNormal, flatNormal, snowFade));

    // Normal maps teren (toggle): off => flat surface, no relief. Only affects ON (OFF lighting is flat).
    if (g_terrainNormalMapEnable < 0.5f)
        NM = flatNormal;

    float3 N = normalize(input.Normal * NM);

    float3 L = -LightDirection;

    float3 V = normalize(CameraPos - input.WorldPos.xyz);

    float3 H = normalize(L + V);

    float NdotH = saturate(dot(NM, H));

    float diffuseLight = saturate(dot(NM, L));

    const float ShadowBias1 = 0.0005f;

    const float ShadowBias2 = 0.00004f;

    const float2 LightTexCoordBig = clipSpaceToTextureSpace(input.LightViewPosition1);

    const float2 LightTexCoordLocal = clipSpaceToTextureSpace(input.LightViewPosition2);

    const float fDepthBig = input.LightViewPosition1.z - ShadowBias1;

    const float fDepthLocal = input.LightViewPosition2.z - ShadowBias2;

    float bigShadow = 0.0f;

    float localShadow = 0.0f;

    const float texelScaleBig = 4.0f / 2048.0f;     // x4 = chosen balance for the far cascade (calm shimmer, still readable shape)

    const float texelScaleLocal = 1.5f / 2048.0f;   // slightly wider near PCF = softer shadow edges = less edge shimmer/crawl from the swaying tree (small sharpness trade-off)

    const float increment = 1.0f / 30.0f;

    for (int i = 0; i < 30; ++i)
    {
        float2 offset = pcfOffsets[i];
        bigShadow += (fDepthBig > tex2D(shadowMap1, LightTexCoordBig + offset * texelScaleBig).r ? increment : 0.0f);
        localShadow += (fDepthLocal > tex2D(shadowMap2, LightTexCoordLocal + offset * texelScaleLocal).r ? increment : 0.0f);
    }

    float borderDist = 0.5f - max(abs(0.5f - LightTexCoordLocal.x), abs(0.5f - LightTexCoordLocal.y));

    float fade = smoothstep(0.0f, 0.2f, borderDist);

    float finalShadow = lerp(bigShadow, localShadow, fade);

    // Shadow Opacity slider (0..1): 0 = no terrain shadow, 1 = full black. Was hardcoded 0.5.
    finalShadow *= g_shadowOpacity;

    float3 R = reflect(-L, NM);

    float roughness = lerp(0.1, 0.9, 1.0 - tex2D(SpecularMap, input.UV / uv).r);

    float minShininess = isStorm ? 50 : 150;

    float maxShininess = isStorm ? 100 : 400;

    float adjustedShininess = lerp(maxShininess, minShininess, roughness);

    float specularComponent = pow(NdotH, adjustedShininess);

    specularComponent *= (1.0 - roughness) * (isStorm ? 9.5f : 6.5f);

    float specFactor = lerp(4.0f, 1.0f, smoothstep(0.8f, 1.0f, snowThreshold));

    specularComponent *= terrainLightMultiply * enableSpecular * specFactor;

    float3 specularLight = specularComponent * tex2D(SpecularMap, input.UV / uv).r * textureSpecularPower;

    specularLight *= (1.0 - finalShadow);

    // MASTER GRAPHICS TOGGLE OFF: flatten the terrain to classic — even lighting, no dynamic sun
    // direction, no dynamic cascade shadow, no specular (also avoids sampling the unbound cascade).
    if (g_terrainClassicMode > 0.5f)
    {
        // Flat classic-ish lighting: moderate even brightness (NOT 1.0 = washed out / too bright),
        // no dynamic cascade shadow, no specular. Tune diffuseLight (0.0-1.0) if too dark/bright.
        diffuseLight = 0.65f;
        finalShadow = 0.0f;
        specularLight = float3(0.0f, 0.0f, 0.0f);
    }

    float LightIntensity = 0.01f + 0.2f * diffuseLight + 0.01f * specularLight * 0.25f;

    Color.rgb *= (LightIntensity * textureDiffusePower * 1.25f) * (1.0 - finalShadow);

    // MASTER GRAPHICS TOGGLE OFF: classic baked shadowmap.dds + the character cookie shadow, both
    // modulated. The cookie is projected in WORLD space here (mul WorldPos by g_matCookieProj) — the
    // old fixed-function camera-space projection jittered on the HTP terrain's large coords (flicker).
    if (g_terrainClassicMode > 0.5f)
    {
        Color.rgb *= tex2D(BakedShadowTexture, input.UV2).rgb;
        float2 cookieUV = mul(float4(input.WorldPos.xyz, 1.0f), g_matCookieProj).xy;
        Color.rgb *= tex2D(CookieTexture, cookieUV).rgb;
    }

    // Lightning flash: brief scene brighten during a storm strike (g_thunderFlash = 1 + decaying spike).
    Color.rgb *= g_thunderFlash;

    float maxPuddleOpacity = 0.42f;
    float puddleBlendFactor = saturate(isPuddle * maxPuddleOpacity);

    float4 reflectionColor = tex2D(ReflectionTexture, perturbedUV);

    reflectionColor.rgb *= 0.65f;

    float gray = dot(reflectionColor.rgb, float3(0.299f, 0.587f, 0.114f));

    reflectionColor.rgb = lerp(reflectionColor.rgb, gray.xxx, 0.65f);

    Color.rgb = lerp(Color.rgb, reflectionColor.rgb, puddleBlendFactor * g_puddleReflectOpacity * g_puddleEnable);

    // Use the continuous world-based foamUV, NOT the per-patch tiling scalar `uv` (c17) -- adding c17 (which
    // changes per patch) sampled the foam differently per patch = part of the "square" look.
    float2 perturbedUVFoam = foamUV + (blendedNormal.xy * 0.5) * perturbationScale;

    float4 foamColor = tex2D(foamTexture, perturbedUVFoam);

    if (isSnow > 0.5f)

        Color.rgb = lerp(Color.rgb, foamColor.rgb, isPuddle / 10);

    else

        Color.rgb = lerp(Color.rgb, foamColor.rgb, isPuddle / 25);

    float4 finalColor = Color;

    float fogFactor = saturate((length(CameraPos - input.WorldPos.xyz) - FogRange.x) / (FogRange.y - FogRange.x));

    finalColor = lerp(finalColor, FogColor, fogFactor);

    finalColor.a = Color.a;

    if (isSnow)

        finalColor.rgb = finalColor.rgb * 0.9f;


    return finalColor;

}


