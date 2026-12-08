// VS_Level.hlsl : level / spider / web / water vertex shader
// VS_Object.hlsl stores CLIP-space xyz into worldPos, so every distance-based light
// (flashlight, lamps, close light) was computed in the wrong space.
// This shader outputs the TRUE world position.
struct VS_IN
{
    float3 pos : POSITION0;
    float3 normal : NORMAL0;
    float2 uv : TEXCOORD0;
};

struct VS_OUT
{
    float4 pos : SV_POSITION0;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL0;
    float3 worldPos : TEXCOORD1;
};

cbuffer WVP : register(b0)
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
};

VS_OUT main(VS_IN vin)
{
    VS_OUT vout;
    float4 wp = mul(float4(vin.pos, 1.0f), world);   // world position
    vout.worldPos = wp.xyz;
    float4 vp = mul(wp, view);
    vout.pos = mul(vp, proj);
    vout.uv = vin.uv;
    vout.normal = mul(vin.normal, (float3x3)world);
    return vout;
}
