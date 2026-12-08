struct PS_IN
{
    float4 pos : SV_POSITION0;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
    float3 worldPos : POSITION0;
};
cbuffer Light : register(b0)
{
    float4 lightDiffuse;
    float4 lightAmbient;
    float4 lightDir;
    
};

cbuffer Camera : register(b1)
{
    float4 camPos;
};

Texture2D tex : register(t0);
SamplerState samp : register(s0);

float4 main(PS_IN pin) : SV_TARGET
{
    float4 color;
    
    color = tex.Sample(samp, pin.uv);
    float3 N = normalize(pin.normal);
    float3 L = normalize(-lightDir.xyz);
    float diffuse = saturate(dot(N, L));
    
    
    color *= diffuse * lightDiffuse +lightAmbient;
    
    float3 V = normalize(camPos.xyz - pin.worldPos);
    float3 R = normalize(reflect(-L, N));
    
    //鏡面光の計算
    float specular = saturate(dot(V, R));
    
    //カラーに鏡面光の加算
    color += pow(specular, 5.0f);
    
    //アルファ値を1.0fに設定
    color.a = 1.0f;
    
    
    return color;
    
    
}


