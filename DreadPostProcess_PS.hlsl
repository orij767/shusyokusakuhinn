Texture2D g_SceneColor : register(t0);
SamplerState g_LinearSampler : register(s0);

cbuffer DreadCB : register(b0)
{
    float g_DreadFactor;
    float g_Time;
    float g_HeartbeatBPM;
    float _pad0;
};

struct PSInput
{
    float4 PositionCS : SV_POSITION;
    float2 UV : TEXCOORD0;
};

float3 SampleWithAberration(float2 uv, float2 centerOffset, float strength)
{
    float2 dir = uv - 0.5f;
    float2 shift = dir * strength;

    float r = g_SceneColor.Sample(g_LinearSampler, uv + shift + centerOffset).r;
    float g = g_SceneColor.Sample(g_LinearSampler, uv + centerOffset).g;
    float b = g_SceneColor.Sample(g_LinearSampler, uv - shift + centerOffset).b;

    return float3(r, g, b);
}

float4 PSMain(PSInput input) : SV_TARGET
{
    float2 uv = input.UV;

    float pulseHz = g_HeartbeatBPM / 60.0f;
    float rawPulse = sin(g_Time * pulseHz * 2.0f * 3.14159265f);
    float pulse = pow(saturate(rawPulse), 3.0f);

    float pulseInfluence = g_DreadFactor * 0.5f;
    float effectiveDread = saturate(g_DreadFactor + pulse * pulseInfluence);

    float zoomAmount = 1.0f - effectiveDread * 0.02f;
    float2 zoomedUV = (uv - 0.5f) * zoomAmount + 0.5f;

    float aberrationStrength = effectiveDread * 0.012f;

    float3 color = SampleWithAberration(
        zoomedUV,
        float2(0, 0),
        aberrationStrength
    );

    float2 vignetteUV = uv - 0.5f;
    float vignetteDist = length(vignetteUV) * 1.4f;

    float vignetteStrength =
        lerp(0.15f, 0.85f, effectiveDread);

    float vignette =
        smoothstep(0.9f, vignetteStrength, vignetteDist);

    color *= lerp(
        1.0f,
        vignette,
        saturate(effectiveDread * 1.2f + 0.15f)
    );

    float luminance =
        dot(color, float3(0.299f, 0.587f, 0.114f));

    float desaturateAmount =
        effectiveDread * 0.5f;

    color = lerp(
        color,
        float3(luminance, luminance, luminance),
        desaturateAmount
    );

    float noise =
        frac(
            sin(dot(
                uv * g_Time,
                float2(12.9898f, 78.233f)
            )) * 43758.5453f
        );

    color +=
        (noise - 0.5f) *
        0.02f *
        effectiveDread;

    return float4(saturate(color), 1.0f);
}