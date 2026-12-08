// PS_SewerWater.hlsl : 汚れた下水の水面。茶緑に濁り、油膜・浮きかす・泡のしみがある。ほぼ不透明
struct PS_IN
{
    float4 pos : SV_POSITION0;
    float2 uv : TEXCOORD0;
    float3 normal : NORMAL0;
    float3 worldPos : TEXCOORD1;
};
cbuffer WaterBuffer : register(b0)
{
    float4 params;       // x = 時間, y = 不透明度, z = 明るさ(部品のlum*環境), w = さざ波の強さ
    float4 deepColor;    // rgb = 濁った底の色
    float4 shallowColor; // rgb = 反射・浮きかすの色
};
cbuffer FlashBuffer : register(b1)
{
    float4 flashPos;
    float4 flashDir;
    float4 flashColor;
};
#include "LightExtra.hlsli"

float Hash(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}
float Noise(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), f.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), f.x), f.y);
}
float Fbm(float2 p)
{
    float v = 0.0f, a = 0.5f;
    [unroll]
    for (int i = 0; i < 4; ++i) { v += a * Noise(p); p = p * 2.03f + 17.1f; a *= 0.5f; }
    return v;
}
float3 RippleNormal(float2 p, float t, float k)
{
    float2 g = float2(0, 0);
    g += float2(0.9, 0.2) * cos(dot(p, float2(1.7, 0.6)) + t * 0.9);
    g += float2(-0.4, 1.0) * cos(dot(p, float2(-0.8, 2.1)) - t * 1.3 + 1.3);
    g += float2(0.3, -0.7) * cos(dot(p, float2(3.1, -1.4)) + t * 1.9 + 4.0) * 0.5;
    return normalize(float3(-g.x * 0.045 * k, 1.0, -g.y * 0.045 * k));
}

float4 main(PS_IN pin) : SV_TARGET
{
    float t = params.x;
    float2 p = pin.worldPos.xz + float2(0, -t * 0.25f);       // ゆっくり流れる
    float3 n = RippleNormal(p, t, params.w);

    // 汚れ: 浮きかす(濃い茶) と 泡のしみ(うすい黄ばみ)
    float scum = smoothstep(0.52f, 0.78f, Fbm(p * 0.9f + t * 0.02f));
    float foam = smoothstep(0.66f, 0.86f, Fbm(p * 2.3f - t * 0.05f + 5.0f));
    float oil = Noise(p * 0.45f + t * 0.03f);

    float3 V = normalize(camPos.xyz - pin.worldPos);
    float fres = pow(1.0f - saturate(dot(n, V)), 3.0f);

    float3 toPix = pin.worldPos - flashPos.xyz;
    float dist = length(toPix);
    float3 Ld = toPix / max(dist, 0.0001f);
    float cone = smoothstep(flashDir.w, flashColor.w, dot(Ld, normalize(flashDir.xyz)));
    float atten = saturate(1.0f - dist / flashPos.w); atten *= atten;
    float3 H = normalize(-Ld + V);
    float spec = pow(saturate(dot(n, H)), 70.0f) * (1.0f - scum * 0.8f);   // 浮きかすの所は反射しない
    float diff = saturate(dot(n, -Ld));
    float3 flash = flashColor.rgb * cone * atten;

    float3 mud = lerp(deepColor.rgb, float3(0.16f, 0.11f, 0.06f), scum);   // 濁りと浮きかす
    mud = lerp(mud, float3(0.22f, 0.21f, 0.12f), foam * 0.6f);             // 泡の黄ばみ
    mud *= 0.8f + 0.4f * oil;
    float3 base = mud + shallowColor.rgb * fres * 0.25f * (1.0f - scum);   // 縁の反射(少しだけ)

    float3 light = params.z + CloseLight(n, pin.worldPos) * 1.2f + LampLight(n, pin.worldPos) * 1.3f;
    float3 col = base * light + flash * (0.30f * diff * mud + spec * 1.4f * shallowColor.rgb);
    col += RimLight(n, pin.worldPos, 0.3f) * 0.3f;
    return float4(Finish(col), saturate(params.y));
}
