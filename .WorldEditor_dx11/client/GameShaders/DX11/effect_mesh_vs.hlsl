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

struct VS_INPUT
{
    float3 Position : POSITION;
    float2 TexCoord : TEXCOORD0;
};

struct VS_OUTPUT
{
    float4 Position : SV_POSITION;
    float2 TexCoord : TEXCOORD0;
    float3 WorldPos : TEXCOORD1;
    float4 Color : COLOR0;
};

VS_OUTPUT main(VS_INPUT input)
{
    VS_OUTPUT output;
    output.WorldPos = mul(float4(input.Position, 1.0f), matWorld).xyz;
    output.Position = mul(float4(input.Position, 1.0f), matWorldViewProj);
    output.TexCoord = input.TexCoord;
    output.Color = vParticleColor;
    return output;
}
