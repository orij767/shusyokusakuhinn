cbuffer CameraCB : register(b0)
{
    matrix g_View;
    matrix g_Proj;
    float3 g_CameraPos;
    float  _padCamera;
};

cbuffer WorldCB : register(b1)
{
    matrix g_World;
};

cbuffer FlashlightCB : register(b2)
{
    matrix g_LightViewProj;
    float3 g_LightPos;
    float  g_LightRange;
    float3 g_LightDir;
    float  g_InnerCosAngle;
    float3 g_LightColor;
    float  g_OuterCosAngle;
    float3 g_AmbientColor;
    float  g_DreadFactor;
};

Texture2D g_AlbedoTex : register(t0);
Texture2D g_ShadowMap : register(t1);
SamplerState g_LinearSampler : register(s0);
SamplerComparisonState g_ShadowSampler : register(s1);

struct PSOutput
{
    float4 PositionCS : SV_POSITION;
    float3 PositionWS : TEXCOORD0;
    float3 NormalWS   : TEXCOORD1;
    float2 UV         : TEXCOORD2;
    float4 PositionLS : TEXCOORD3;
};

float SampleShadow(float4 positionLS)
{
    float3 ndc = positionLS.xyz / positionLS.w;
    float2 shadowUV = ndc.xy * 0.5f + 0.5f;
    shadowUV.y = 1.0f - shadowUV.y;

    if (shadowUV.x < 0.0f || shadowUV.x > 1.0f ||
        shadowUV.y < 0.0f || shadowUV.y > 1.0f ||
        ndc.z < 0.0f || ndc.z > 1.0f)
    {
        return 1.0f;
    }

    float currentDepth = ndc.z;
    const float bias = 0.0015f;
    float shadowTexelSize = 1.0f / 2048.0f;
    float shadow = 0.0f;

    [unroll]
    for (int x = -1; x <= 1; ++x)
    {
        [unroll]
        for (int y = -1; y <= 1; ++y)
        {
            float2 offset = float2(x, y) * shadowTexelSize;
            shadow += g_ShadowMap.SampleCmpLevelZero(
                g_ShadowSampler,
                shadowUV + offset,
                currentDepth - bias);
        }
    }

    return shadow / 9.0f;
}

float4 PSMain(PSOutput input) : SV_TARGET
{
    float3 albedo = g_AlbedoTex.Sample(
        g_LinearSampler, input.UV).rgb;

    float3 N = normalize(input.NormalWS);

    float3 toLight = g_LightPos - input.PositionWS;
    float distToLight = length(toLight);
    float3 L = toLight / max(distToLight, 1e-4f);

    float cosAngle = dot(-L, g_LightDir);
    float spotAtten = smoothstep(
        g_OuterCosAngle, g_InnerCosAngle, cosAngle);

    float distAtten = saturate(
        1.0f - (distToLight / g_LightRange));
    distAtten *= distAtten;

    float NdotL = saturate(dot(N, L));
    float shadow = SampleShadow(input.PositionLS);

    float3 direct = g_LightColor *
                    NdotL *
                    spotAtten *
                    distAtten *
                    shadow;

    float flicker = 1.0f - g_DreadFactor * 0.15f;
    direct *= flicker;

    float3 finalColor =
        albedo * (g_AmbientColor + direct);

    return float4(finalColor, 1.0f);
}
