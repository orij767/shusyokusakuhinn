#pragma once

#include "GameObject.h"
#include "ModelLoader.h"
#include "AnimationData.h"
#include "Animator.h"
#include "DirectX.h"

class EnemyObject : public GameObject
{
public:
    EnemyObject() = default;
    virtual ~EnemyObject() = default;

    bool Init() override;
    void Update(float tick) override;
    void Draw() override;

private:
    std::vector<PBRMesh> m_meshes;
    BoneNode m_rootBone;
    std::unordered_map<std::string, std::pair<int, DirectX::XMFLOAT4X4>> m_boneInfoMap;

    // EnemyObject.h の private メンバ変数に追加
private:
    AnimationClip m_walkClip;
    AnimationClip m_chaseClip;    // 追跡アニメーション用データ
    Animator m_animator;

    bool  m_isChasing = false;     // 追跡フラグ
    float m_blendFactor = 0.0f;    // 0.0: Walk, 1.0: Chase

    BoneBuffer m_boneCBData;
    Microsoft::WRL::ComPtr<ID3D11Buffer> m_boneCB;
};
