// VS_Dust.hlsl : 空気中のほこり(GPU パーティクル)。CPU は最初に「種」の点を1回送るだけで、
//   毎フレームの位置は GPU が時間から計算する(カメラのまわりの箱の中をゆっくり漂い、端まで行くと反対側へ回り込む)
struct VS_IN
{
    float3 seed : POSITION0;     // 0..1 の乱数3つ
    float4 rnd  : TEXCOORD0;     // 動きの乱数
};
struct GS_IN
{
    float3 wp   : POSITION0;
    float  size : TEXCOORD0;
    float  tw   : TEXCOORD1;     // またたき
};
cbuffer DustBuf : register(b0)
{
    float4 camPos;      // xyz = カメラ, w = 時間
    float4 boxSize;     // xyz = 漂う箱の大きさ[m], w = 粒の大きさ[m]
    float4 drift;       // xyz = 流れ(空気の動き)[m/s], w = 未使用
};
GS_IN main(VS_IN vin)
{
    GS_IN o;
    float t = camPos.w;
    float3 wob = float3(sin(t * (0.3f + vin.rnd.x * 0.4f) + vin.rnd.y * 6.28f),
                        sin(t * (0.2f + vin.rnd.y * 0.3f) + vin.rnd.z * 6.28f),
                        cos(t * (0.25f + vin.rnd.z * 0.4f) + vin.rnd.x * 6.28f)) * 0.06f;
    float3 local = vin.seed * boxSize.xyz + drift.xyz * t * (0.5f + vin.rnd.w) + wob;
    // カメラ中心の箱の中に折り返す(箱が動いても粒はその場にとどまって見える)
    float3 origin = camPos.xyz - boxSize.xyz * 0.5f;
    float3 rel = local - origin;
    rel = rel - floor(rel / boxSize.xyz) * boxSize.xyz;
    o.wp = origin + rel;
    o.size = boxSize.w * (0.5f + vin.rnd.x);
    o.tw = 0.6f + 0.4f * sin(t * (1.0f + 2.0f * vin.rnd.w) + vin.rnd.z * 20.0f);
    return o;
}
