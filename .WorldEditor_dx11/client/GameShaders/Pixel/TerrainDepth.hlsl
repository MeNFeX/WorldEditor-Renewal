struct PS_INPUT
{
    float4 Position : POSITION;
    float4 DepthPosition : TEXCOORD0;
};

float4 main(PS_INPUT input) : SV_TARGET
{
    float depth = input.DepthPosition.z / input.DepthPosition.w;
    return float4(depth, depth, depth, 1.0f);
}
