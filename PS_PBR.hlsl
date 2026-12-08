// ============================================================================
// PBR_PS.hlsl - Cook-Torrance Physical Based Rendering
// ============================================================================

cbuffer MaterialBuffer : register(b0)
{
    float4 g_AlbedoColor;
    float g_Roughness;
    float g_Metalness;
    float2 g_Padding;
};

cbuffer LightBuffer : register(b1)
{
    float3 g_LightPos;
    float g_LightRange;
    float3 g_LightColor;
    float g_LightIntensity;
    float3 g_CameraPos;
    float g_Padding2;
};

Texture2D g_AlbedoMap : register(t0);
Texture2D g_NormalMap : register(t1);
Texture2D g_RoughnessMap : register(t2);
Texture2D g_MetalnessMap : register(t3);
SamplerState g_Sampler : register(s0);

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float3 WorldPos : TEXCOORD0;
    float2 UV : TEXCOORD1;
    float3 Normal : NORMAL;
    float3 Tangent : TANGENT;
    float3 Binormal : BINORMAL;
};

static const float PI = 3.14159265359f;

// D: GGX/Trowbridge-Reitz 法線分布関数
float DistributionGGX(float3 N, float3 H, float roughness)
{
    float a = roughness * roughness;
    float a2 = a * a;
    float NdotH = max(dot(N, H), 0.0f);
    float NdotH2 = NdotH * NdotH;

    float num = a2;
    float denom = (NdotH2 * (a2 - 1.0f) + 1.0f);
    denom = PI * denom * denom;

    return num / max(denom, 0.000001f);
}

// G: Schlick-GGX 幾何減衰関数
float GeometrySchlickGGX(float NdotV, float roughness)
{
    float r = (roughness + 1.0f);
    float k = (r * r) / 8.0f;

    float num = NdotV;
    float denom = NdotV * (1.0f - k) + k;

    return num / denom;
}

float GeometrySmith(float3 N, float3 V, float3 L, float roughness)
{
    float NdotV = max(dot(N, V), 0.0f);
    float NdotL = max(dot(N, L), 0.0f);
    float ggx2 = GeometrySchlickGGX(NdotV, roughness);
    float ggx1 = GeometrySchlickGGX(NdotL, roughness);

    return ggx1 * ggx2;
}

// F: Fresnel-Schlick 反射率関数
float3 FresnelSchlick(float cosTheta, float3 F0)
{
    return F0 + (1.0f - F0) * pow(clamp(1.0f - cosTheta, 0.0f, 1.0f), 5.0f);
}

float4 main(PS_INPUT input) : SV_TARGET
{
    // 1. テクスチャのサンプリング
    float3 albedo = g_AlbedoMap.Sample(g_Sampler, input.UV).rgb * g_AlbedoColor.rgb;
    float roughness = g_RoughnessMap.Sample(g_Sampler, input.UV).r * g_Roughness;
    float metalness = g_MetalnessMap.Sample(g_Sampler, input.UV).r * g_Metalness;

    // 2. 法線マップ（TBN行列による空間変換）
    float3 localNormal = g_NormalMap.Sample(g_Sampler, input.UV).rgb * 2.0f - 1.0f;
    float3x3 TBN = float3x3(normalize(input.Tangent), normalize(input.Binormal), normalize(input.Normal));
    float3 N = normalize(mul(localNormal, TBN));

    // 3. ベクトルの計算
    float3 V = normalize(g_CameraPos - input.WorldPos);
    float3 L = normalize(g_LightPos - input.WorldPos);
    float3 H = normalize(V + L);

    float distance = length(g_LightPos - input.WorldPos);
    float attenuation = 1.0f / (distance * distance); // 逆二乗減衰
    float3 radiance = g_LightColor * g_LightIntensity * attenuation;

    // 4. BRDF 計算
    float3 F0 = float3(0.04f, 0.04f, 0.04f);
    F0 = lerp(F0, albedo, metalness);

    float NDF = DistributionGGX(N, H, roughness);
    float G = GeometrySmith(N, V, L, roughness);
    float3 F = FresnelSchlick(max(dot(H, V), 0.0f), F0);

    float3 numerator = NDF * G * F;
    float denominator = 4.0f * max(dot(N, V), 0.0f) * max(dot(N, L), 0.0f) + 0.0001f;
    float3 specular = numerator / denominator;

    float3 kS = F;
    float3 kD = float3(1.0f, 1.0f, 1.0f) - kS;
    kD *= 1.0f - metalness;

    float NdotL = max(dot(N, L), 0.0f);
    float3 Lo = (kD * albedo / PI + specular) * radiance * NdotL;

    // 5. ホラー用環境光（極めて暗く設定）
    float3 ambient = float3(0.02f, 0.02f, 0.03f) * albedo;
    float3 color = ambient + Lo;

    // トーンマッピング & ガンマ補正
    color = color / (color + float3(1.0f, 1.0f, 1.0f));
    color = pow(color, float3(1.0f / 2.2f, 1.0f / 2.2f, 1.0f / 2.2f));

    return float4(color, 1.0f);
}