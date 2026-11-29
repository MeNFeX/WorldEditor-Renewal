struct PSInput { float4 position:SV_Position; float4 color:COLOR0; float2 texCoord:TEXCOORD0; float2 texCoord2:TEXCOORD1; float3 worldPos:TEXCOORD2; float2 screenPos:TEXCOORD3; float height:TEXCOORD4; float2 localPos:TEXCOORD5; };
float4 main(PSInput input):SV_Target { return float4(0.0f,0.0f,0.0f,1.0f); }
