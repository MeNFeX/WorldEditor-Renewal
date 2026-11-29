struct VS_INPUT
{
    float3 Position : POSITION;
    float3 Normal : NORMAL;
};

struct PS_INPUT
{
    float4 Position : POSITION;
    float4 DepthPosition : TEXCOORD0;
};

float4x4 Transform : register(c20);
float4x4 ViewProj : register(c4);

PS_INPUT main(VS_INPUT input)
{
    PS_INPUT output;
    float4 worldPos = mul(float4(input.Position, 1.0f), Transform);
    output.Position = mul(worldPos, ViewProj);
    output.DepthPosition = output.Position;
    return output;
}
