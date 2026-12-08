// ============================================================================
// PBR_VS.hlsl - PBR用頂点シェーダー（TBNベクトル計算対応）
// ============================================================================

cbuffer TransformBuffer : register(b0)
{
    matrix g_World;
    matrix g_ViewProj;
};

struct VS_INPUT
{
    float3 Position : POSITION;
    float2 UV : TEXCOORD0;
    float3 Normal : NORMAL;
    float3 Tangent : TANGENT;
};

struct PS_INPUT
{
    float4 Position : SV_POSITION;
    float3 WorldPos : TEXCOORD0;
    float2 UV : TEXCOORD1;
    float3 Normal : NORMAL;
    float3 Tangent : TANGENT;
    float3 Binormal : BINORMAL;
};

PS_INPUT main(VS_INPUT input)
{
    PS_INPUT output;

    // ワールド座標変換
    float4 worldPos = mul(float4(input.Position, 1.0f), g_World);
    output.WorldPos = worldPos.xyz;
    output.Position = mul(worldPos, g_ViewProj);

    output.UV = input.UV;

    // 法線・接線・従法線のワールド空間変換
    float3x3 worldMatrix3x3 = (float3x3) g_World;
    output.Normal = normalize(mul(input.Normal, worldMatrix3x3));
    output.Tangent = normalize(mul(input.Tangent, worldMatrix3x3));

    // 従法線（Binormal）は法線と接線の外積から算出
    output.Binormal = normalize(cross(output.Normal, output.Tangent));

    return output;
}