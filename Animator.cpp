#include "Animator.h"
#include <algorithm>
#include <cmath>

using namespace DirectX;

// ============================================================
// 単一アニメーションの更新処理
// ============================================================
void Animator::Update(
    float deltaTime,
    const AnimationClip& clip,
    const BoneNode& rootNode,
    XMFLOAT4X4* outBoneTransforms)
{
    // 単一再生用に m_currentTimeA を使用
    m_currentTimeA += deltaTime * clip.ticksPerSecond;
    if (clip.duration > 0.0f)
    {
        m_currentTimeA = fmod(m_currentTimeA, clip.duration);
    }

    XMMATRIX identity = XMMatrixIdentity();

    // clipA, clipB に同じ clip を渡し、blendFactor 0.0f でブレンド関数を再利用して計算
    CalculateBoneTransformBlend(rootNode, identity, clip, clip, 0.0f, outBoneTransforms);
}

// ============================================================
// 2つのアニメーション間のクロスフェード・ブレンド更新
// ============================================================
void Animator::UpdateBlend(
    float deltaTime,
    const AnimationClip& clipA,
    const AnimationClip& clipB,
    float blendFactor,
    const BoneNode& rootNode,
    XMFLOAT4X4* outBoneTransforms)
{
    // 各アニメーション時間を進める
    m_currentTimeA += deltaTime * clipA.ticksPerSecond;
    if (clipA.duration > 0.0f)
    {
        m_currentTimeA = fmod(m_currentTimeA, clipA.duration);
    }

    m_currentTimeB += deltaTime * clipB.ticksPerSecond;
    if (clipB.duration > 0.0f)
    {
        m_currentTimeB = fmod(m_currentTimeB, clipB.duration);
    }

    XMMATRIX identity = XMMatrixIdentity();
    float clampedBlend = std::clamp(blendFactor, 0.0f, 1.0f);
    CalculateBoneTransformBlend(rootNode, identity, clipA, clipB, clampedBlend, outBoneTransforms);
}

// ============================================================
// 再帰的なボーン変換行列の計算（ブレンド対応）
// ============================================================
void Animator::CalculateBoneTransformBlend(
    const BoneNode& node,
    FXMMATRIX parentTransform,
    const AnimationClip& clipA,
    const AnimationClip& clipB,
    float blendFactor,
    XMFLOAT4X4* outBoneTransforms)
{
    XMMATRIX nodeTransform = XMLoadFloat4x4(&node.localTransform);

    auto itA = clipA.tracks.find(node.name);
    auto itB = clipB.tracks.find(node.name);

    if (itA != clipA.tracks.end() && itB != clipB.tracks.end())
    {
        // Clip A の姿勢
        XMVECTOR TA = InterpolatePosition(m_currentTimeA, itA->second);
        XMVECTOR RA = InterpolateRotation(m_currentTimeA, itA->second);
        XMVECTOR SA = InterpolateScale(m_currentTimeA, itA->second);

        // Clip B の姿勢
        XMVECTOR TB = InterpolatePosition(m_currentTimeB, itB->second);
        XMVECTOR RB = InterpolateRotation(m_currentTimeB, itB->second);
        XMVECTOR SB = InterpolateScale(m_currentTimeB, itB->second);

        // A と B を線形・球面補間（ブレンド）
        XMVECTOR T = XMVectorLerp(TA, TB, blendFactor);
        XMVECTOR R = XMQuaternionSlerp(RA, RB, blendFactor);
        XMVECTOR S = XMVectorLerp(SA, SB, blendFactor);

        nodeTransform = XMMatrixScalingFromVector(S) * XMMatrixRotationQuaternion(R) * XMMatrixTranslationFromVector(T);
    }
    else if (itA != clipA.tracks.end())
    {
        XMVECTOR TA = InterpolatePosition(m_currentTimeA, itA->second);
        XMVECTOR RA = InterpolateRotation(m_currentTimeA, itA->second);
        XMVECTOR SA = InterpolateScale(m_currentTimeA, itA->second);
        nodeTransform = XMMatrixScalingFromVector(SA) * XMMatrixRotationQuaternion(RA) * XMMatrixTranslationFromVector(TA);
    }

    XMMATRIX globalTransform = nodeTransform * parentTransform;

    if (node.boneIndex >= 0 && node.boneIndex < 128)
    {
        XMMATRIX offset = XMLoadFloat4x4(&node.offsetMatrix);
        XMMATRIX finalTransform = offset * globalTransform;
        XMStoreFloat4x4(&outBoneTransforms[node.boneIndex], XMMatrixTranspose(finalTransform));
    }

    for (const auto& child : node.children)
    {
        CalculateBoneTransformBlend(child, globalTransform, clipA, clipB, blendFactor, outBoneTransforms);
    }
}

// ============================================================
// 位置キーフレームの補間処理
// ============================================================
XMVECTOR Animator::InterpolatePosition(float time, const BoneAnimationTrack& track)
{
    if (track.positionKeys.empty())
        return XMVectorSet(0.0f, 0.0f, 0.0f, 0.0f);

    if (track.positionKeys.size() == 1)
        return XMLoadFloat3(&track.positionKeys[0].position);

    size_t index = 0;
    for (size_t i = 0; i < track.positionKeys.size() - 1; ++i)
    {
        if (time < track.positionKeys[i + 1].time)
        {
            index = i;
            break;
        }
    }

    size_t nextIndex = index + 1;
    float t1 = track.positionKeys[index].time;
    float t2 = track.positionKeys[nextIndex].time;
    float factor = (t2 - t1 > 0.0001f) ? (time - t1) / (t2 - t1) : 0.0f;
    factor = std::clamp(factor, 0.0f, 1.0f);

    XMVECTOR p1 = XMLoadFloat3(&track.positionKeys[index].position);
    XMVECTOR p2 = XMLoadFloat3(&track.positionKeys[nextIndex].position);

    return XMVectorLerp(p1, p2, factor);
}

// ============================================================
// 回転キーフレームの補間処理（クォータニオン）
// ============================================================
XMVECTOR Animator::InterpolateRotation(float time, const BoneAnimationTrack& track)
{
    if (track.rotationKeys.empty())
        return XMVectorSet(0.0f, 0.0f, 0.0f, 1.0f);

    if (track.rotationKeys.size() == 1)
        return XMLoadFloat4(&track.rotationKeys[0].rotation);

    size_t index = 0;
    for (size_t i = 0; i < track.rotationKeys.size() - 1; ++i)
    {
        if (time < track.rotationKeys[i + 1].time)
        {
            index = i;
            break;
        }
    }

    size_t nextIndex = index + 1;
    float t1 = track.rotationKeys[index].time;
    float t2 = track.rotationKeys[nextIndex].time;
    float factor = (t2 - t1 > 0.0001f) ? (time - t1) / (t2 - t1) : 0.0f;
    factor = std::clamp(factor, 0.0f, 1.0f);

    XMVECTOR q1 = XMLoadFloat4(&track.rotationKeys[index].rotation);
    XMVECTOR q2 = XMLoadFloat4(&track.rotationKeys[nextIndex].rotation);

    return XMQuaternionSlerp(q1, q2, factor);
}

// ============================================================
// スケールキーフレームの補間処理
// ============================================================
XMVECTOR Animator::InterpolateScale(float time, const BoneAnimationTrack& track)
{
    if (track.scaleKeys.empty())
        return XMVectorSet(1.0f, 1.0f, 1.0f, 0.0f);

    if (track.scaleKeys.size() == 1)
        return XMLoadFloat3(&track.scaleKeys[0].scale);

    size_t index = 0;
    for (size_t i = 0; i < track.scaleKeys.size() - 1; ++i)
    {
        if (time < track.scaleKeys[i + 1].time)
        {
            index = i;
            break;
        }
    }

    size_t nextIndex = index + 1;
    float t1 = track.scaleKeys[index].time;
    float t2 = track.scaleKeys[nextIndex].time;
    float factor = (t2 - t1 > 0.0001f) ? (time - t1) / (t2 - t1) : 0.0f;
    factor = std::clamp(factor, 0.0f, 1.0f);

    XMVECTOR s1 = XMLoadFloat3(&track.scaleKeys[index].scale);
    XMVECTOR s2 = XMLoadFloat3(&track.scaleKeys[nextIndex].scale);

    return XMVectorLerp(s1, s2, factor);
}