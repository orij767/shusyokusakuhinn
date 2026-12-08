#pragma once

#include <unordered_map>
#include <string>
#include <utility>
#include <directxmath.h>
#include <assimp/scene.h>
#include "AnimationData.h"

class AnimationLoader
{
public:
    // AssimpのaiNode階層からボーンツリーを構築（宣言）
    static bool BuildBoneTree(
        const aiNode* node,
        const std::unordered_map<std::string, std::pair<int, DirectX::XMFLOAT4X4>>& boneInfoMap,
        BoneNode& outNode
    );

    // Assimpのアニメーションデータ解析（宣言）
    static void ReadAnimationClip(const aiAnimation* anim, AnimationClip& outClip);
};
