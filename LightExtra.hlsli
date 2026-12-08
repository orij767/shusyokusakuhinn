// LightExtra.hlsli : 共通ライティング(近接光 / 非常灯スポット / リムライト / 明るさ補正 / 懐中電灯)
//   読み込む側は、先に FlashBuffer(b1) を宣言してからこのファイルを #include すること。
//   ExtraBuffer は register(b2)。cbuffer は b0,b1,b2 の順で宣言される前提(Shader.cpp が宣言順にスロットを割り当てる)
#ifndef LIGHT_EXTRA_HLSLI
#define LIGHT_EXTRA_HLSLI

cbuffer ExtraBuffer : register(b2)
{
    float4 camPos;       // xyz = カメラ位置
    float4 exParams;     // x = 明るさ, y = 近接光の半径, z = 近接光の強さ, w = リムライトの強さ
    float4 rimColor;     // rgb = リムライトの色
    float4 lampPos[4];   // xyz = 位置, w = 届く距離
    float4 lampCol[4];   // rgb = 色 x 強さ, w = cos(スポットの外側の角度)
    float4x4 flashVP;    // 懐中電灯から見た View*Proj(影の深度マップ用)
    float4x4 lampVP;     // いちばん近い非常灯(lampPos[0])から見た View*Proj
    float4 shadowParams; // x = 懐中電灯の影 1/0, y = 非常灯の影 1/0, z = 1/深度マップの大きさ, w = 深度のずらし
};

// ---- 影(シャドウマップ)。C++ 側で t10 / t11 / s5 に入れる ----
Texture2D shadowMapFlash : register(t10);
Texture2D shadowMapLamp  : register(t11);
SamplerComparisonState shadowCmp : register(s5);

// 1 = 光が届く, 0 = 影。4点の PCF でふちを少しなめらかに
float ShadowPCF(Texture2D sm, float4x4 vp, float3 wp, float bias)
{
    float4 c = mul(float4(wp, 1.0f), vp);
    if (c.w <= 0.0001f) return 1.0f;
    float3 p = c.xyz / c.w;
    float2 uv = float2(p.x * 0.5f + 0.5f, -p.y * 0.5f + 0.5f);
    if (uv.x < 0.0f || uv.x > 1.0f || uv.y < 0.0f || uv.y > 1.0f || p.z > 1.0f || p.z < 0.0f) return 1.0f;
    // 4回の比較で 3x3 と同じくらいのなめらかさ(比較サンプラーの直線補間で、1回が 2x2 テクセルぶんをまとめる)
    float t = shadowParams.z;
    float z = p.z - bias;
    float s = sm.SampleCmpLevelZero(shadowCmp, uv + float2(-t, -t), z)
            + sm.SampleCmpLevelZero(shadowCmp, uv + float2( t, -t), z)
            + sm.SampleCmpLevelZero(shadowCmp, uv + float2(-t,  t), z)
            + sm.SampleCmpLevelZero(shadowCmp, uv + float2( t,  t), z);
    return s * 0.25f;
}
float FlashShadow(float3 n, float3 wp)
{
    if (shadowParams.x < 0.5f) return 1.0f;
    return ShadowPCF(shadowMapFlash, flashVP, wp + n * 0.03f, shadowParams.w);
}
float LampShadow(float3 n, float3 wp)
{
    if (shadowParams.y < 0.5f) return 1.0f;
    return ShadowPCF(shadowMapLamp, lampVP, wp + n * 0.03f, shadowParams.w * 2.0f);
}

// 懐中電灯: 内側のくっきりした円 + 外側のやわらかい広がり。壁すれすれの面も少し照らす
float3 FlashLight(float3 n, float3 wp)
{
    float3 toPix = wp - flashPos.xyz;
    float dist = length(toPix);
    float3 Ld = toPix / max(dist, 0.0001f);
    float cosA = dot(Ld, normalize(flashDir.xyz));
    float cone = smoothstep(flashDir.w, flashColor.w, cosA);
    float wide = smoothstep(flashDir.w - 0.25f, flashDir.w, cosA) * 0.22f;
    float atten = saturate(1.0f - dist / flashPos.w);
    atten *= atten;
    float ndl = saturate(dot(n, -Ld)) * 0.75f + 0.25f;
    return flashColor.rgb * (cone + wide) * atten * ndl * FlashShadow(n, wp);
}

// プレイヤーのまわりのぼんやりした明かり(どの方向を向いても足元と壁が少し見える)
float3 CloseLight(float3 n, float3 wp)
{
    float3 toL = camPos.xyz - wp;
    float d = length(toL);
    float3 L = toL / max(d, 0.0001f);
    float att = saturate(1.0f - d / max(exParams.y, 0.01f));
    att *= att;
    float ndl = saturate(dot(n, L)) * 0.6f + 0.4f;
    return float3(0.95f, 0.85f, 0.70f) * exParams.z * att * ndl;
}

// 天井の非常灯(下向きのスポット)。プレイヤーに近い4つが送られてくる
float3 LampLight(float3 n, float3 wp)
{
    float3 sum = float3(0.0f, 0.0f, 0.0f);
    [unroll]
    for (int i = 0; i < 4; ++i)
    {
        float3 toL = lampPos[i].xyz - wp;
        float d = length(toL);
        float3 L = toL / max(d, 0.0001f);
        float cosA = dot(-L, float3(0.0f, -1.0f, 0.0f));
        float cone = smoothstep(lampCol[i].w, lampCol[i].w + 0.3f, cosA);
        float att = saturate(1.0f - d / max(lampPos[i].w, 0.01f));
        att *= att;
        float ndl = saturate(dot(n, L)) * 0.7f + 0.3f;
        float sh = 1.0f;
        if (i == 0) sh = LampShadow(n, wp);                 // いちばん近い灯りだけ影を落とす
        sum += lampCol[i].rgb * cone * att * ndl * sh;
    }
    return sum;
}

// リムライト: 視線とほぼ直角の縁を光らせて、暗闇でもシルエットが分かるようにする
float3 RimLight(float3 n, float3 wp, float mul)
{
    float3 toCam = camPos.xyz - wp;
    float d = length(toCam);
    float3 V = toCam / max(d, 0.0001f);
    float rim = pow(1.0f - saturate(dot(n, V)), 2.5f);
    float fade = saturate(1.0f - d / 14.0f);
    return rimColor.rgb * rim * fade * exParams.w * mul;
}

// 明るさ設定(タイトルで調整)。1.0 で変化なし。大きいほど暗い所が持ち上がる
float3 Finish(float3 c)
{
    return pow(saturate(c), 1.0f / max(exParams.x, 0.1f));
}
#endif
