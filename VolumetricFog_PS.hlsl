Texture2D g_SceneDepth : register(t0);
Texture2D g_ShadowMap : register(t1);
SamplerState g_PointSampler : register(s0);
SamplerComparisonState g_ShadowSampler : register(s1);

cbuffer VolumetricCB : register(b0)
{
    matrix g_InvViewProj;
    matrix g_LightViewProj;
    float3 g_CameraPos;
    float  g_MaxDistance;
    float3 g_LightPos;
    float  g_LightRange;
    float3 g_LightDir;
    float  g_InnerCosAngle;
    float3 g_LightColor;
    float  g_OuterCosAngle;
    int    g_StepCount;
    float  g_Density;
    float  g_DreadFactor;
    float  g_Time;
};

struct PSOutput
{
    float4 PositionCS : SV_POSITION;
    float2 UV         : TEXCOORD0;
};

float3 ReconstructWorldPos(float2 uv, float depth)
{
    float2 ndc = uv * float2(2, -2) + float2(-1, 1);
    float4 clipPos = float4(ndc, depth, 1.0f);
    float4 worldPos = mul(clipPos, g_InvViewProj);
    return worldPos.xyz / worldPos.w;
}

float InterleavedGradientNoise(float2 pixelCoord)
{
    float3 magic = float3(0.06711056f, 0.00583715f, 52.9829189f);
    return frac(magic.z * frac(dot(pixelCoord, magic.xy)));
}

float3 EvaluateLightScatter(float3 worldPos)
{
    float3 toLight = g_LightPos - worldPos;
    float distToLight = length(toLight);
    float3 L = toLight / max(distToLight, 1e-4f);

    float cosAngle = dot(-L, g_LightDir);
    float spotAtten = smoothstep(g_OuterCosAngle, g_InnerCosAngle, cosAngle);
    if (spotAtten <= 0.0f) return float3(0, 0, 0);

    float distAtten = saturate(1.0f - (distToLight / g_LightRange));
    distAtten *= distAtten;

    float4 posLS = mul(float4(worldPos, 1.0f), g_LightViewProj);
    float3 ndc = posLS.xyz / posLS.w;
    float2 shadowUV = ndc.xy * 0.5f + 0.5f;
    shadowUV.y = 1.0f - shadowUV.y;

    float visibility = 1.0f;
    if (shadowUV.x >= 0.0f && shadowUV.x <= 1.0f &&
        shadowUV.y >= 0.0f && shadowUV.y <= 1.0f &&
        ndc.z >= 0.0f && ndc.z <= 1.0f)
    {
        visibility = g_ShadowMap.SampleCmpLevelZero(
            g_ShadowSampler, shadowUV, ndc.z - 0.0015f);
    }
    else
    {
        visibility = 0.0f;
    }

    return g_LightColor * spotAtten * distAtten * visibility;
}

float4 PSMain(PSOutput input) : SV_TARGET
{
    float sceneDepth = g_SceneDepth.Sample(g_PointSampler, input.UV).r;
    float3 sceneWorldPos = ReconstructWorldPos(input.UV, sceneDepth);

    float3 rayStart = g_CameraPos;
    float3 rayVec = sceneWorldPos - rayStart;
    float rayLength = min(length(rayVec), g_MaxDistance);
    float3 rayDir = rayVec / max(length(rayVec), 1e-4f);

    int stepCount = max(g_StepCount, 1);
    float stepSize = rayLength / (float)stepCount;
    float dither = InterleavedGradientNoise(input.PositionCS.xy + g_Time * 32.0f);

    float3 accumulated = float3(0, 0, 0);

    for (int i = 0; i < stepCount; ++i)
    {
        float t = (i + dither) * stepSize;
        float3 samplePos = rayStart + rayDir * t;
        accumulated += EvaluateLightScatter(samplePos);
    }

    float densityScale = g_Density * (1.0f + g_DreadFactor * 0.6f);
    float3 fogColor = accumulated * (stepSize * densityScale);

    return float4(fogColor, 1.0f);
}
