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

float Hash21(float2 p){return frac(sin(dot(p,float2(100.0f,7446.0f)))*8345.0f);}
float Noise(float2 p){float2 i=floor(p),f=frac(p);f=f*f*(3.0f-2.0f*f);return lerp(lerp(Hash21(i),Hash21(i+float2(1,0)),f.x),lerp(Hash21(i+float2(0,1)),Hash21(i+1),f.x),f.y);}
float3 Grad3(float3 i)
{
    float3 s=sin(float3(dot(i,float3(127.1f,311.7f,74.7f)),dot(i,float3(269.5f,183.3f,246.1f)),dot(i,float3(113.5f,271.9f,124.6f))));
    return frac(s*43758.546875f)*2.0f-1.0f;
}
float Noise3(float3 p)
{
    float3 i=floor(p),f=frac(p),u=f*f*(3.0f-2.0f*f);
    float n000=dot(Grad3(i),f);
    float n100=dot(Grad3(i+float3(1,0,0)),f-float3(1,0,0));
    float n010=dot(Grad3(i+float3(0,1,0)),f-float3(0,1,0));
    float n110=dot(Grad3(i+float3(1,1,0)),f-float3(1,1,0));
    float n001=dot(Grad3(i+float3(0,0,1)),f-float3(0,0,1));
    float n101=dot(Grad3(i+float3(1,0,1)),f-float3(1,0,1));
    float n011=dot(Grad3(i+float3(0,1,1)),f-float3(0,1,1));
    float n111=dot(Grad3(i+1),f-1);
    float nx00=lerp(n000,n100,u.x),nx10=lerp(n010,n110,u.x);
    float nx01=lerp(n001,n101,u.x),nx11=lerp(n011,n111,u.x);
    return lerp(lerp(nx00,nx10,u.y),lerp(nx01,nx11,u.y),u.z);
}

float4 main(PSInput input):SV_Target
{
    float3 d=normalize(input.worldPos-vCameraPos.xyz); float t=vTime.x;
    float up=d.z;
    float wave=sin(atan2(d.y,d.x));
    float2 raw=float2(wave*-0.176f-up*0.25f,wave*0.88f-up*0.75f);
    raw=clamp(raw,-1.0f,1.0f)*0.5f+0.5f;
    float3 c=lerp(float3(0.26f,0.26f,0.30f),float3(0.40f,0.40f,0.46f),raw.x);
    c=lerp(c,float3(0.34f,0.30f,0.38f),raw.y);

    float3 N=float3(d.x,up,d.y);
    if(up>-0.10f)
    {
        float horizon=smoothstep(-0.10f,0.15f,up);
        float dense=pow(saturate(Noise3(N*200.0f)),14.0f)*200.0f;
        float moving=Noise3(N*100.0f+t);
        c+=(moving+0.4f)*dense*horizon;
    }

    float2 p=float2(d.x*1.3f+d.y*0.7f,up)+float2(t*0.03f,sin(t*0.03f));
    float spiral=0.0f;
    [unroll]for(int i=0;i<8;i++){float e=exp((float)i);spiral+=Noise(p*e)*exp(-(float)i);}
    c+=spiral*float3(0.30f,0.30f,0.30f);

    float cycle=9.0f;
    float sid=floor(t/cycle);
    float phase=frac(t/cycle);
    float gate=step(0.62f,Hash21(float2(sid,3.1f)));
    float strike=gate*step(phase,0.16f)*exp(-phase*11.0f);
    float2 ndc=input.screenPos;
    float y01=saturate((ndc.y+0.05f)/1.05f);
    float cells=y01*6.0f;
    float i0=floor(cells);
    float f0=frac(cells);
    float xA=(Hash21(float2(i0,sid+11.0f))-0.5f);
    float xB=(Hash21(float2(i0+1.0f,sid+11.0f))-0.5f);
    float x0=(Hash21(float2(sid,4.2f))-0.5f)*0.36f;
    float path=clamp(x0+lerp(xA,xB,f0)*0.38f,-0.42f,0.42f);
    float edge=saturate(1.0f-smoothstep(0.48f,0.82f,abs(ndc.x)));
    edge*=saturate(1.0f-smoothstep(0.62f,0.92f,ndc.y));
    float width=lerp(0.005f,0.011f,y01);
    float dist=abs(ndc.x-path);
    float core=smoothstep(width,0.0f,dist)*step(-0.05f,ndc.y)*edge;
    float gold=smoothstep(width*6.0f,width,dist)*0.35f*step(-0.05f,ndc.y)*edge;
    float by=saturate((y01-0.30f)/0.4f);
    float bi=floor(by*4.0f);
    float bf=frac(by*4.0f);
    float bA=(Hash21(float2(bi,sid+29.0f))-0.5f);
    float bB=(Hash21(float2(bi+1.0f,sid+29.0f))-0.5f);
    float bpath=clamp(path+0.03f+lerp(bA,bB,bf)*0.28f,-0.42f,0.42f);
    float branch=smoothstep(width*0.6f,0.0f,abs(ndc.x-bpath))*step(0.32f,y01)*step(y01,0.75f)*edge;
    c+=strike*float3(0.10f,0.11f,0.16f);
    c+=gold*strike*float3(1.00f,0.72f,0.18f);
    c+=(core+branch*0.8f)*strike*float3(1.15f,1.18f,1.28f);

    if(vFogParams.w>=0.5f)c=lerp(c,saturate(vFogColor.rgb),(1.0f-smoothstep(-0.04f,0.04f,d.z))*0.60f);
    return float4(saturate(c),1.0f);
}
