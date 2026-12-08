struct VS_IN
{
    float3 pos : POSITION0;   //頂点座標
    float3 normal : NORMAL0;  //法線情報
    float2 uv : TEXCOORD0;    //テクスチャ座標
};
struct VS_OUT
{
    float4 pos : SV_POSITION;  //頂点位置
    float3 normal : NORMAL0;   //頂点法線ベクトル
    float2 uv : TEXCOORD0;     //テクスチャ座標
    float3 worldPos : POSITION0;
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
    
    
    vout.pos = float4(vin.pos, 1.0f);
    vout.pos = mul(vout.pos, world);
    vout.worldPos = vout.pos;
    vout.pos = mul(vout.pos, view);
    vout.pos = mul(vout.pos, proj);
    
    vout.normal = mul(vin.normal, (float3x3) world);
    vout.uv = vin.uv;
    
    
    return vout;

}