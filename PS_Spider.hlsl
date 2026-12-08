// PS_Spider.hlsl : クモ(頭蓋骨・脚)用。テクスチャなし。色は cbuffer で渡す。リムライトを強めにしてシルエットを見せる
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
    float4 flashPos;
    float4 flashDir;
    float4 flashColor;
};
#include "LightExtra.hlsli"
cbuffer PartBuffer : register(b3)
{
    float4 partColor;     // rgb = 色, a = リムの強さ倍率
    float4 partEmissive;  // rgb = 自己発光(眼など)
};

float4 main(PS_IN pin) : SV_TARGET
{
    float3 n = normalize(pin.normal);
    float ndotl = max(saturate(dot(n, normalize(-lightDir.xyz))), saturate(dot(n, normalize(lightDir.xyz))));
    float3 baseL = max(ambient.rgb + diffuse.rgb * ndotl, 0.02f);
    float3 light = baseL + FlashLight(n, pin.worldPos) + CloseLight(n, pin.worldPos) + LampLight(n, pin.worldPos);
    float3 rim = RimLight(n, pin.worldPos, 2.2f * partColor.a);
    float3 lit = partColor.rgb * light + rim * (0.4f + partColor.rgb) + partEmissive.rgb;
    return float4(Finish(lit), 1.0f);
}
