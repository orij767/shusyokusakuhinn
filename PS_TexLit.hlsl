// PS_TexLit.hlsl : レベル・敵モデル用。環境光 + 懐中電灯 + 近接光 + 非常灯 + リムライト + 明るさ補正
struct PS_IN
{
    float4 pos : SV_POSITION0;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL0;
    float3 worldPos : TEXCOORD1;
};
cbuffer LightBuffer : register(b0)
{
    float4 diffuse;
    float4 ambient;
    float4 lightDir;
};
cbuffer FlashBuffer : register(b1)
{
    float4 flashPos;     // xyz = position, w = range
    float4 flashDir;     // xyz = direction, w = cos(outer angle)
    float4 flashColor;   // rgb = color * intensity, w = cos(inner angle)
};
#include "LightExtra.hlsli"

Texture2D tex : register(t0);
SamplerState samp : register(s0);

float4 main(PS_IN pin) : SV_TARGET
{
    float3 n = normalize(pin.normal);
    float ndotl = max(saturate(dot(n, normalize(-lightDir.xyz))), saturate(dot(n, normalize(lightDir.xyz))));
    float4 texColor = tex.Sample(samp, pin.uv);

    const float minBrightness = 0.015f;   // かなり暗い所でも真っ黒にはしない最低値
    float3 baseL = max(ambient.rgb + diffuse.rgb * ndotl, minBrightness);
    float3 light = baseL + FlashLight(n, pin.worldPos) + CloseLight(n, pin.worldPos) + LampLight(n, pin.worldPos);
    float3 lit = texColor.rgb * light + texColor.rgb * RimLight(n, pin.worldPos, 0.35f);
    return float4(Finish(lit), texColor.a);
}
