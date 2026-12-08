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

struct VSInput
{
    float3 Position : POSITION;
    float3 Normal   : NORMAL;
    float2 UV       : TEXCOORD0;
};

struct VSOutput
{
    float4 PositionCS : SV_POSITION;
    float3 PositionWS : TEXCOORD0;
    float3 NormalWS   : TEXCOORD1;
    float2 UV         : TEXCOORD2;
    float4 PositionLS : TEXCOORD3;
};

VSOutput VSMain(VSInput input)
{
    VSOutput output;

    float4 worldPos = mul(float4(input.Position, 1.0f), g_World);
    output.PositionWS = worldPos.xyz;
    output.PositionCS = mul(worldPos, mul(g_View, g_Proj));
    output.NormalWS = normalize(mul(input.Normal, (float3x3)g_World));
    output.UV = input.UV;
    output.PositionLS = mul(worldPos, g_LightViewProj);

    return output;
}
