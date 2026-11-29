cbuffer CBPerFrame : register(b0)
{
    matrix matView; matrix matProjection; float4 vCameraPos; float4 vFogParams;
    float4 vFogColor; float4 vTime; float4 vSunDirection;
};
cbuffer CBPerObject : register(b1)
{
    matrix matWorld; matrix matWorldViewProj; matrix matTexture0; matrix matTexture1;
    float4 vDiffuseColor; float4 vSkyTint; float4 vMaterialParams; float4 vEmissiveColor;
    float4 vSpecularColor; float4 vPBRParams; float4 vRenderFlags; float4 vParticleColor; float4 vParticleParams;
};
struct PSInput { float4 position:SV_Position; float4 color:COLOR0; float2 texCoord:TEXCOORD0; float2 texCoord2:TEXCOORD1; float3 worldPos:TEXCOORD2; float2 screenPos:TEXCOORD3; float height:TEXCOORD4; float2 localPos:TEXCOORD5; };

float Hash21(float2 p){float3 p3=frac(float3(p.x,p.y,p.x)*float3(0.1031f,0.1030f,0.0973f));p3+=dot(p3,p3.yzx+33.33f);return frac((p3.x+p3.y)*p3.z);}
float Noise(float2 p){float2 i=floor(p),f=frac(p);f=f*f*(3.0f-2.0f*f);float a=Hash21(i),b=Hash21(i+float2(1,0)),c=Hash21(i+float2(0,1)),d=Hash21(i+1);return lerp(lerp(a,b,f.x),lerp(c,d,f.x),f.y);}
float FBM(float2 p){float n=0.0f,a=0.5f;[unroll]for(int i=0;i<5;i++){n+=Noise(p)*a;p=float2(1.18f*p.x-1.62f*p.y,1.62f*p.x+1.18f*p.y)+17.13f;a*=0.5f;}return n;}

float4 main(PSInput input):SV_Target
{
    float3 a=normalize(input.worldPos-vCameraPos.xyz); float3 d=float3(a.x,a.z,a.y); float t=vTime.x;
    float h=saturate(d.y); float lower=saturate(-d.y*2.5f);
    float3 sky=lerp(float3(0.045f,0.10f,0.055f),float3(0.022f,0.055f,0.032f),smoothstep(0.0f,0.5f,h));
    sky=lerp(sky,float3(0.010f,0.028f,0.016f),smoothstep(0.4f,1.0f,h));
    sky=lerp(sky,float3(0.012f,0.022f,0.012f),lower);

    float3 moonDir=normalize(float3(0.35f,0.78f,-0.25f));
    float moon=saturate(dot(d,moonDir));
    sky+=pow(moon,18.0f)*float3(0.03f,0.04f,0.025f);
    sky+=smoothstep(0.9985f,1.0f,moon)*float3(0.55f,0.62f,0.45f);

    if(d.y>-0.08f)
    {
        float2 p=float2(dot(d.xz,float2(0.82f,0.36f)),dot(d.xz,float2(-0.36f,0.82f)))/(h*0.48f+0.70f);
        float n=FBM(p*1.56f+t*float2(0.006f,0.0033f));
        float n2=FBM(p*2.65f+13.7f-t*float2(0.0025f,0.001375f));
        float canopy=smoothstep(0.48f,0.82f,n*0.68f+n2*0.32f);
        float wisps=smoothstep(0.54f,0.78f,FBM(p*3.76f+n*0.38f+9.71f));
        float fade=smoothstep(-0.08f,0.10f,d.y)*(1.0f-smoothstep(0.55f,0.95f,d.y));
        sky=lerp(sky,float3(0.03f,0.08f,0.04f),canopy*fade*0.45f);
        sky+=wisps*fade*float3(0.02f,0.05f,0.02f);
        float2 cell=floor(p*6.0f);
        float hv=Hash21(cell+19.0f);
        float2 local=frac(p*6.0f)-0.5f;
        float fly=step(0.988f,hv)*saturate(1.0f-length(local)*12.0f);
        float tw=0.25f+0.75f*sin(t*1.6f+hv*40.0f);
        sky+=fly*fly*tw*fade*float3(0.25f,0.40f,0.12f);
    }
    if(vFogParams.w>=0.5f) sky=lerp(sky,saturate(vFogColor.rgb),(1.0f-smoothstep(-0.02f,0.045f,d.y))*0.64f);
    return float4(saturate(sky),1.0f);
}
