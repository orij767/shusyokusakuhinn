#pragma once

#include <string>
#include <vector>
#include <unordered_map>
#include <DirectXMath.h>
#include <assimp/scene.h>

using namespace DirectX;

// ============================================================
// スキニング対応頂点構造体
// ============================================================
#ifndef SKINNED_VERTEX_DEFINED
#define SKINNED_VERTEX_DEFINED
struct SkinnedVertex
{
    XMFLOAT3 Position = XMFLOAT3(0.0f, 0.0f, 0.0f);
    XMFLOAT3 Normal = XMFLOAT3(0.0f, 0.0f, 0.0f);
    XMFLOAT2 UV = XMFLOAT2(0.0f, 0.0f);
    XMFLOAT3 Tangent = XMFLOAT3(0.0f, 0.0f, 0.0f);
    int BoneIndices[4] = { 0, 0, 0, 0 };
    float BoneWeights[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
};
#endif

// ============================================================
// 位置キーフレーム
// ============================================================
struct PositionKey
{
    float time = 0.0f;
    XMFLOAT3 position = XMFLOAT3(0.0f, 0.0f, 0.0f);
};

// ============================================================
// 回転キーフレーム（クォータニオン）
// ============================================================
struct RotationKey
{
    float time = 0.0f;
    XMFLOAT4 rotation = XMFLOAT4(0.0f, 0.0f, 0.0f, 1.0f);
};

// ============================================================
// スケールキーフレーム
// ============================================================
struct ScaleKey
{
    float time = 0.0f;
    XMFLOAT3 scale = XMFLOAT3(1.0f, 1.0f, 1.0f);
};

// ============================================================
// 1つのボーンに対応するアニメーション軌跡
// ============================================================
struct BoneAnimationTrack
{
    std::string boneName;

    std::vector<PositionKey> positionKeys;
    std::vector<RotationKey> rotationKeys;
    std::vector<ScaleKey> scaleKeys;
};

// ============================================================
// クリップ全体
// 例：「Walk」「Chase」など
// ============================================================
struct AnimationClip
{
    std::string name;

    float duration = 0.0f;
    float ticksPerSecond = 0.0f;

    std::unordered_map<std::string, BoneAnimationTrack> tracks;
};

// ============================================================
// ボーン階層ノード
// ============================================================
struct BoneNode
{
    std::string name;

    // メッシュ空間からボーン空間への変換行列
    XMFLOAT4X4 offsetMatrix =
        XMFLOAT4X4(
            1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 1.0f
        );

    // 初期ローカル変換
    XMFLOAT4X4 localTransform =
        XMFLOAT4X4(
            1.0f, 0.0f, 0.0f, 0.0f,
            0.0f, 1.0f, 0.0f, 0.0f,
            0.0f, 0.0f, 1.0f, 0.0f,
            0.0f, 0.0f, 0.0f, 1.0f
        );

    int boneIndex = -1;

    std::vector<BoneNode> children;
};

// ============================================================
// GPUへ渡すボーンバッファ
// ============================================================
struct BoneBuffer
{
    DirectX::XMFLOAT4X4 boneTransforms[128];
};


