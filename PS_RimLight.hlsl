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
    float4 color = float4(1.0f,1.0f,1.0f,1.0f);
    
    color = tex.Sample(samp, pin.uv);
    
    
    
    float3 N = normalize(pin.normal);
    float3 L = normalize(-lightDir.xyz);
    float diffuse = saturate(dot(N, L));
    color *= diffuse * lightDiffuse +lightAmbient;
    
    float3 V = normalize(camPos.xyz - pin.worldPos);
    float lv = saturate(-dot(L, V));
    //鏡面光の計算
    float edge = 1.3f - saturate(dot(N, V));
    float rim = lv * pow(edge, 5.0f);
    //カラーに鏡面光の加算
    color += rim;
    
    return color;
    
}