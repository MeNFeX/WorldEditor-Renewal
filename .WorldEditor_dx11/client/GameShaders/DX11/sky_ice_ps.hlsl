cbuffer CBPerFrame : register(b0)
{
    matrix matView; matrix matProjection;
    float4 vCameraPos; float4 vFogParams; float4 vFogColor; float4 vTime; float4 vSunDirection;
};
cbuffer CBPerObject : register(b1)
{
    matrix matWorld; matrix matWorldViewProj; matrix matTexture0; matrix matTexture1;
    float4 vDiffuseColor; float4 vSkyTint; float4 vMaterialParams; float4 vEmissiveColor;
    float4 vSpecularColor; float4 vPBRParams; float4 vRenderFlags; float4 vParticleColor; float4 vParticleParams;
};
struct PSInput { float4 position:SV_Position; float4 color:COLOR0; float2 texCoord:TEXCOORD0; float2 texCoord2:TEXCOORD1; float3 worldPos:TEXCOORD2; float2 screenPos:TEXCOORD3; float height:TEXCOORD4; float2 localPos:TEXCOORD5; };

float Hash21(float2 p){return frac(sin(dot(p,float2(12.9898f,78.233f)))*43758.546875f);}
float Noise(float2 p,float seed)
{
    float2 i=floor(p),f=frac(p); f=f*f*(3.0f-2.0f*f);
    float a=Hash21(i+seed),b=Hash21(i+float2(1,0)+seed),c=Hash21(i+float2(0,1)+seed),d=Hash21(i+1.0f+seed);
    return lerp(lerp(a,b,f.x),lerp(c,d,f.x),f.y);
}
float FBM(float2 p,float seed)
{
    float n=0.0f,a=0.571429f;
    [loop] for(int i=0;i<5;i++){n+=(Noise(p,seed+i)-0.5f)*a;p*=2.0f;a*=0.5f;} return n*0.5f+0.5f;
}
float2 Rotate2(float2 p,float angle)
{
    float s=sin(angle),c=cos(angle); return float2(c*p.x-s*p.y,s*p.x+c*p.y);
}
float IceCrystal(float2 p,float radius)
{
    float distanceFromCenter=length(p);
    float radial=1.0f-smoothstep(radius*0.88f,radius,distanceFromCenter);
    float3 axes=abs(float3(p.y,dot(p,float2(0.8660254f,0.5f)),dot(p,float2(-0.8660254f,0.5f))));
    float nearestAxis=min(axes.x,min(axes.y,axes.z));
    float arms=1.0f-smoothstep(radius*0.025f,radius*0.070f,nearestAxis);
    float branchBand=1.0f-smoothstep(radius*0.045f,radius*0.105f,abs(distanceFromCenter-radius*0.53f));
    float branchAngle=abs(frac(atan2(p.y,p.x)*0.95492966f+0.5f)-0.5f);
    float branches=(1.0f-smoothstep(0.10f,0.23f,branchAngle))*branchBand;
    float core=1.0f-smoothstep(radius*0.04f,radius*0.20f,distanceFromCenter);
    float tips=1.0f-smoothstep(radius*0.06f,radius*0.16f,abs(distanceFromCenter-radius*0.82f))*arms;
    float crystal=radial*saturate(arms*0.74f+branches*0.32f+tips*0.26f+core*0.82f);
    float glow=(1.0f-smoothstep(radius*0.28f,radius*1.75f,distanceFromCenter))*0.13f;
    return crystal+glow;
}
float CrystalLayer(float2 uv,float scale,float seed,float time)
{
    float2 q=uv*scale+float2(time*-0.040f,time*-0.200f); float2 id=floor(q),f=frac(q)-0.5f;
    float h=Hash21(id+seed); float2 o=float2(Hash21(id+seed+28.17f),Hash21(id+seed+50.73f))-0.5f;
    float radius=0.020f+h*0.021f; float2 p=Rotate2(f-o*0.68f,h*6.2831853f);
    float shimmer=0.58f+0.42f*pow(saturate(0.5f+0.5f*sin(time*(0.48f+h*0.82f)+h*31.0f)),3.0f);
    return step(0.855f,h)*IceCrystal(p,radius)*shimmer;
}
float4 main(PSInput input):SV_Target
{
    float3 a=normalize(input.worldPos-vCameraPos.xyz); float3 d=float3(a.x,a.z,a.y); float t=vTime.x;
    float latitude=sin(d.y*1.570796f); float upper=max(latitude,0.0f);
    float3 sky=lerp(float3(0.360f,0.505f,0.690f),float3(0.045f,0.090f,0.165f),smoothstep(0.0f,0.62f,upper));
    sky=lerp(sky,float3(0.012f,0.025f,0.070f),smoothstep(0.42f,1.0f,upper));
    if(latitude<0.0f) sky=lerp(float3(0.360f,0.505f,0.690f),float3(0.210f,0.290f,0.390f),saturate(-latitude*1.65f));

    float2 plane=d.xz/(max(d.y,0.08f)+0.58f); float horizonFade=smoothstep(-0.05f,0.24f,d.y);
    float n1=FBM((plane*0.62f+t*float2(0.016f,0.006f))*0.62f,41.0f);
    float n2=FBM((plane*1.05f+float2(4.7f,1.3f))*0.76f,42.0f);
    float n3=FBM((plane*2.2f+float2(-2.1f,6.4f)+t*float2(0.0216f,0.0081f))*0.94f,43.0f);
    float iceMask=smoothstep(0.35f,0.82f,n1+n2*0.28f-0.35f);
    float veins=smoothstep(0.42f,1.0f,n3*0.5f+0.32f);
    float3 iceColor=lerp(float3(0.115f,0.165f,0.255f),float3(0.610f,0.710f,0.820f),veins*0.58f);
    sky=lerp(sky,iceColor,iceMask*horizonFade*0.74f);
    sky=lerp(sky,float3(0.700f,0.820f,0.930f),iceMask*(0.5f+n1*0.36f)*(1.0f-smoothstep(0.0f,0.4f,abs(d.y))));

    float2 sphere=float2(atan2(d.z,d.x)*0.15915494f,asin(clamp(d.y,-1.0f,1.0f))*0.31830989f);
    float crystals=CrystalLayer(sphere,17.0f,3.0f,t)*0.52f+CrystalLayer(sphere,29.0f,22.17f,t)*0.46f;
    crystals+=CrystalLayer(sphere,45.0f,17.0f,t)*0.34f+CrystalLayer(sphere,68.0f,36.17f,t)*0.20f;
    float sparkle=saturate(crystals*crystals*2.8f);
    sky+=crystals*horizonFade*float3(0.30f,0.55f,0.86f);
    sky+=sparkle*horizonFade*float3(0.58f,0.82f,1.00f);

    if(d.y>0.46f)
    {
        float polar=FBM(float2(d.x*2.8f,d.z*1.56f),63.0f);
        float pulse=smoothstep(0.12f,0.42f,sin(d.x*7.2f+polar*3.5f+t*0.11f)*0.5f+0.5f);
        sky+=smoothstep(0.46f,0.78f,d.y)*pulse*polar*float3(0.0075f,0.041f,0.0345f);
    }
    if(vFogParams.w>=0.5f) sky=lerp(sky,saturate(vFogColor.rgb),(1.0f-smoothstep(0.02f,0.075f,d.y))*0.64f);
    float dither=Hash21(input.position.xy+t*7.13f)-0.5f;
    return float4(saturate(sky+dither*0.006f),1.0f);
}
