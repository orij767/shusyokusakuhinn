// ============================================================================
// PBR_Skinning_VS.hlsl - スキニングアニメーション対応PBR頂点シェーダー
// ============================================================================

cbuffer TransformBuffer : register(b0)
{
    matrix g_World;
    matrix g_ViewProj;
};

// 最大128ボーンの行列配列
cbuffer BoneCB : register(b1)
{
    matrix g_BoneTransforms[128];
};

struct VS_SKIN_INPUT
{
    float3 Position : POSITION;
    float2 UV : TEXCOORD0;
    float3 Normal : NORMAL;
    float3 Tangent : TANGENT;
    uint4 BoneIndices : BONEINDICES;
    float4 BoneWeights : BONEWEIGHTS;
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

PS_INPUT main(VS_SKIN_INPUT input)
{
    PS_INPUT output;

    // 1. ボーン行列の合成
    matrix boneTransform = g_BoneTransforms[input.BoneIndices.x] * input.BoneWeights.x +
                           g_BoneTransforms[input.BoneIndices.y] * input.BoneWeights.y +
                           g_BoneTransforms[input.BoneIndices.z] * input.BoneWeights.z +
                           g_BoneTransforms[input.BoneIndices.w] * input.BoneWeights.w;

    // 2. スキン変形後のローカル位置・法線・接線
    float4 skinnedPos = mul(float4(input.Position, 1.0f), boneTransform);
    float3 skinnedNormal = mul(input.Normal, (float3x3) boneTransform);
    float3 skinnedTangent = mul(input.Tangent, (float3x3) boneTransform);

    // 3. ワールド・ビュープロジェクション変換
    float4 worldPos = mul(skinnedPos, g_World);
    output.WorldPos = worldPos.xyz;
    output.Position = mul(worldPos, g_ViewProj);

    output.UV = input.UV;

    // 4. ワールド空間での法線・接線・従法線の再正規化
    float3x3 world3x3 = (float3x3) g_World;
    output.Normal = normalize(mul(skinnedNormal, world3x3));
    output.Tangent = normalize(mul(skinnedTangent, world3x3));
    output.Binormal = normalize(cross(output.Normal, output.Tangent));

    return output;
}