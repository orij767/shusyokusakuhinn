#pragma once

#include <vector>
#include <string>
#include <unordered_map>
#include <d3d11.h>
#include <directxmath.h>

#include "ModelLoader.h"
#include "AnimationData.h"
#include "Animator.h"

class EnemyController
{
public:
    EnemyController() = default;

    // FBXモデルとアニメーションの初期化
    bool Initialize(ID3D11Device* device, const std::string& fbxPath);

    // 毎フレームの姿勢更新
    void Update(float deltaTime);

    // 描画実行
    void Render(ID3D11DeviceContext* context, ID3D11Buffer* materialCB, ID3D11Buffer* boneCB);

private:
    std::vector<PBRMesh> m_meshes;
    BoneNode m_rootBone;
    std::unordered_map<std::string, std::pair<int, DirectX::XMFLOAT4X4>> m_boneInfoMap;

    AnimationClip m_walkClip;
    Animator m_animator;

    // シェーダーに送るボーン行列バッファ (最大128ボーン)
    BoneBuffer m_boneCBData;
};
