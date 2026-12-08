struct PS_IN
{
    float4 pos : SV_POSITION;
    float3 worldPos : TEXCOORD0;
    float3 normal : TEXCOORD1;
    float2 uv : TEXCOORD2;
    float waveHeight : TEXCOORD3;
};

cbuffer WaterCB : register(b0)
{
    float4x4 world;
    float4x4 view;
    float4x4 proj;
    float4 timeCamera;
};

float hash21(float2 p)
{
    p = frac(p * float2(123.34f, 456.21f));
    p += dot(p, p + 45.32f);
    return frac(p.x * p.y);
}

float noise2d(float2 p)
{
    float2 i = floor(p);
    float2 f = frac(p);
    f = f * f * (3.0f - 2.0f * f);
    float a = hash21(i);
    float b = hash21(i + float2(1, 0));
    float c = hash21(i + float2(0, 1));
    float d = hash21(i + float2(1, 1));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

float4 main(PS_IN input) : SV_TARGET
{
    float3 normal = normalize(input.normal);
    float3 viewDir = normalize(timeCamera.yzw - input.worldPos);
    float3 lightDir = normalize(float3(-0.35f, 0.82f, -0.42f));

    float ndl = saturate(dot(normal, lightDir));
    float fresnel = pow(1.0f - saturate(dot(normal, viewDir)), 5.0f);

    // 深い青色から透明感のある青緑色への変化
    float deepNoise = noise2d(input.worldPos.xz * 0.18f + timeCamera.x * 0.03f);
    float3 deepColor = float3(0.005f, 0.05f, 0.14f);
    float3 shallowColor = float3(0.012f, 0.26f, 0.40f);
    float3 waterColor = lerp(deepColor, shallowColor, saturate(0.3f + deepNoise * 0.45f));

    // 波頭の傾きや高さに応じた自然な白い泡の発生
    float slope = 1.0f - saturate(normal.y);
    float foamNoise = noise2d(input.worldPos.xz * 0.65f + float2(timeCamera.x * 0.14f, -timeCamera.x * 0.09f));
    float foam = smoothstep(0.38f, 0.72f, slope * 0.9f + input.waveHeight * 0.35f + foamNoise * 0.3f);

    // 太陽光のハイライト（キラキラ光る光沢）
    float3 halfDir = normalize(lightDir + viewDir);
    float specular = pow(saturate(dot(normal, halfDir)), 120.0f) * 2.2f;
    float3 skyReflection = float3(0.35f, 0.60f, 0.78f);

    // 合成処理
    float3 color = waterColor * (0.5f + ndl * 0.4f);
    color = lerp(color, skyReflection, fresnel * 0.75f);
    color += specular * float3(0.9f, 0.95f, 1.0f);
    color = lerp(color, float3(0.82f, 0.92f, 0.95f), foam * 0.65f);

    return float4(saturate(color), 1.0f);
}