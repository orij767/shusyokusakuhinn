// VS_WebGS.hlsl : クモの巣の頂点をそのまま GS_Web へ渡す(変換は GS で層ごとに行う)
struct VS_IN
{
    float3 pos : POSITION0;
    float3 normal : NORMAL0;
    float2 uv : TEXCOORD0;
};
struct GS_IN
{
    float3 pos : POSITION0;
    float3 normal : NORMAL0;
    float2 uv : TEXCOORD0;
};
GS_IN main(VS_IN vin)
{
    GS_IN o;
    o.pos = vin.pos; o.normal = vin.normal; o.uv = vin.uv;
    return o;
}
