#pragma once

#include <vector>
#include <unordered_map>
#include <directxmath.h>
#include "AnimationData.h"

// ブレンド制御用構造体
struct AnimationState
{
    const AnimationClip* clip = nullptr;
    float time = 0.0f;
    float weight = 1.0f;
};

class Animator
{
public:
    Animator() = default;

    // 単一再生
    void Update(float deltaTime, const AnimationClip& clip, const BoneNode& rootNode, DirectX::XMFLOAT4X4* outBoneTransforms);

    // 2つのアニメーション間のクロスフェード・ブレンド更新
    void UpdateBlend(float deltaTime, const AnimationClip& clipA, const AnimationClip& clipB, float blendFactor, const BoneNode& rootNode, DirectX::XMFLOAT4X4* outBoneTransforms);

private:
    float m_currentTimeA = 0.0f;
    float m_currentTimeB = 0.0f;

    void CalculateBoneTransformBlend(
        const BoneNode& node,
        DirectX::FXMMATRIX parentTransform,
        const AnimationClip& clipA,
        const AnimationClip& clipB,
        float blendFactor,
        DirectX::XMFLOAT4X4* outBoneTransforms
    );

    DirectX::XMVECTOR InterpolatePosition(float time, const BoneAnimationTrack& track);
    DirectX::XMVECTOR InterpolateRotation(float time, const BoneAnimationTrack& track);
    DirectX::XMVECTOR InterpolateScale(float time, const BoneAnimationTrack& track);
};