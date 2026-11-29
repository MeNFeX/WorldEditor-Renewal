struct VS_INPUT
{
    float3 Position : POSITION;
    float3 Normal : NORMAL;
    float2 UV : TEXCOORD0;
    float2 Wind : TEXCOORD1;   // x = wind matrix index (stored as *4), y = wind weight (SFVFBranchVertex)
};

struct PS_INPUT
{
    float4 Position : POSITION;
    float2 UV : TEXCOORD0;
    float3 Normal : TEXCOORD1;
    float4 LightViewPosition1 : TEXCOORD2;
    float4 LightViewPosition2 : TEXCOORD3;
    float4 LightViewSpecular : TEXCOORD4;
    float4 WorldPos : TEXCOORD5;
};

float4x4 Transform : register(c20);
float4x4 ViewProj : register(c4);
float4x4 LightViewProj1 : register(c8);
float4x4 LightViewProj2 : register(c16);
float4x4 SpecularMatrix : register(c32);

// SpeedTree GPU wind (same constants the SpeedTree branch shader uses): 4 wind matrices at c54
// and the branch wind scale at c96.x. Lets the trunk/branches sway like the canopy while still
// being lit and shadow-mapped (the original SpeedTree branch VS did the sway; TreeShadowMap
// replaced it, which froze the trunk — this brings the sway back).
float4x4 WindMatrices[4] : register(c54);
float4   WindScale : register(c96);

PS_INPUT main(VS_INPUT input)
{
    PS_INPUT output;

    // Apply the SpeedTree wind to the local branch position before the world transform.
    // Same wind matrices (c54) + weights as the canopy, so the trunk sways IN PHASE with the
    // leaves. Damped (0.3) so the solid trunk only sways gently near the axis (the canopy, far
    // from the axis, naturally moves more) — keeps trunk & canopy looking synced, not jarring.
    int wi = (int)(input.Wind.x * 0.25f);
    float3 windDisp = mul(float4(input.Position, 1.0f), WindMatrices[wi]).xyz - input.Position;
    float3 localPos = input.Position + windDisp * (input.Wind.y * WindScale.x * 0.15f);

    output.WorldPos = mul(float4(localPos, 1.0f), Transform);
    output.LightViewPosition1 = mul(output.WorldPos, LightViewProj1);
    output.LightViewPosition2 = mul(output.WorldPos, LightViewProj2);
    output.LightViewSpecular = mul(output.WorldPos, SpecularMatrix);
    output.Position = mul(output.WorldPos, ViewProj);
    output.Normal = mul(input.Normal, (float3x3) Transform);
    output.Normal = normalize(output.Normal);
    output.UV = input.UV;
    return output;
}
