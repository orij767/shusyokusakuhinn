#include "AnimationLoader.h"

using namespace DirectX;

// Assimpのノードツリーからボーンの階層構造（ツリー）を再帰的に構築
bool AnimationLoader::BuildBoneTree(
    const aiNode* node,
    const std::unordered_map<std::string, std::pair<int, XMFLOAT4X4>>& boneInfoMap,
    BoneNode& outNode)
{
    outNode.name = node->mName.C_Str();

    // Nodeのローカル行列を取得（DirectX用に転置）
    aiMatrix4x4 m = node->mTransformation;
    XMStoreFloat4x4(&outNode.localTransform, XMMatrixTranspose(XMMatrixSet(
        m.a1, m.a2, m.a3, m.a4,
        m.b1, m.b2, m.b3, m.b4,
        m.c1, m.c2, m.c3, m.c4,
        m.d1, m.d2, m.d3, m.d4
    )));

    // マップに登録されているボーンであればIDとオフセット行列を設定
    auto it = boneInfoMap.find(outNode.name);
    if (it != boneInfoMap.end())
    {
        outNode.boneIndex = it->second.first;
        outNode.offsetMatrix = it->second.second;
    }

    // 子ノードも再帰的に追加
    for (unsigned int i = 0; i < node->mNumChildren; ++i)
    {
        BoneNode childNode;
        if (BuildBoneTree(node->mChildren[i], boneInfoMap, childNode))
        {
            outNode.children.push_back(childNode);
        }
    }
    return true;
}

// FBX内のアニメーションチャンネル（位置・回転・スケールのキーフレームデータ）を読み込み
void AnimationLoader::ReadAnimationClip(const aiAnimation* anim, AnimationClip& outClip)
{
    outClip.name = anim->mName.C_Str();
    outClip.duration = static_cast<float>(anim->mDuration);
    outClip.ticksPerSecond = anim->mTicksPerSecond != 0.0 ? static_cast<float>(anim->mTicksPerSecond) : 25.0f;

    for (unsigned int i = 0; i < anim->mNumChannels; ++i)
    {
        const aiNodeAnim* channel = anim->mChannels[i];
        BoneAnimationTrack track;
        track.boneName = channel->mNodeName.C_Str();

        // 位置キーの抽出
        for (unsigned int j = 0; j < channel->mNumPositionKeys; ++j)
        {
            track.positionKeys.push_back({
                static_cast<float>(channel->mPositionKeys[j].mTime),
                XMFLOAT3(channel->mPositionKeys[j].mValue.x, channel->mPositionKeys[j].mValue.y, channel->mPositionKeys[j].mValue.z)
                });
        }

        // 回転キーの抽出（クォータニオン）
        for (unsigned int j = 0; j < channel->mNumRotationKeys; ++j)
        {
            track.rotationKeys.push_back({
                static_cast<float>(channel->mRotationKeys[j].mTime),
                XMFLOAT4(channel->mRotationKeys[j].mValue.x, channel->mRotationKeys[j].mValue.y, channel->mRotationKeys[j].mValue.z, channel->mRotationKeys[j].mValue.w)
                });
        }

        // スケールキーの抽出
        for (unsigned int j = 0; j < channel->mNumScalingKeys; ++j)
        {
            track.scaleKeys.push_back({
                static_cast<float>(channel->mScalingKeys[j].mTime),
                XMFLOAT3(channel->mScalingKeys[j].mValue.x, channel->mScalingKeys[j].mValue.y, channel->mScalingKeys[j].mValue.z)
                });
        }

        outClip.tracks[track.boneName] = track;
    }
}