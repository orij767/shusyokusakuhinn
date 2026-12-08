#pragma once

#include <directxmath.h>
using namespace DirectX;

// スキニング用頂点構造体
struct SkinnedVertex
{
    XMFLOAT3 Position;
    XMFLOAT2 UV;
    XMFLOAT3 Normal;
    XMFLOAT3 Tangent;
    uint32_t BoneIndices[4] = { 0, 0, 0, 0 };
    float    BoneWeights[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
};

// ボーン行列バッファ (16バイトアライメント)
struct alignas(16) BoneBuffer
{
    XMFLOAT4X4 boneTransforms[128];
};