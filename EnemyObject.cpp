#include "EnemyObject.h"
#include "AnimationLoader.h"
#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>
#include <algorithm>
bool EnemyObject::Init()
{
    auto device = GetDevice();

    // 1. ボーン用定数バッファの作成
    D3D11_BUFFER_DESC cbd = {};
    cbd.Usage = D3D11_USAGE_DEFAULT;
    cbd.ByteWidth = sizeof(BoneBuffer);
    cbd.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    if (FAILED(device->CreateBuffer(&cbd, nullptr, m_boneCB.GetAddressOf())))
    {
        return false;
    }

    // 2. FBXモデルとボーンツリーの読み込み
    std::string fbxPath = "Assets/Models/Monster.fbx";
    if (!ModelLoader::LoadModel(device, fbxPath, m_meshes, m_rootBone, m_boneInfoMap))
    {
        return false;
    }

    // 3. アニメーションデータの解析
    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(fbxPath, aiProcess_Triangulate | aiProcess_ConvertToLeftHanded);
    if (scene && scene->HasAnimations())
    {
        AnimationLoader::ReadAnimationClip(scene->mAnimations[0], m_walkClip);
    }
    // EnemyObject.cpp の Init() 内
    if (scene && scene->HasAnimations())
    {
        // 0番目をWalk、1番目をChase（または別ファイルからロード）として取得
        AnimationLoader::ReadAnimationClip(scene->mAnimations[0], m_walkClip);

        if (scene->mNumAnimations > 1)
        {
            AnimationLoader::ReadAnimationClip(scene->mAnimations[1], m_chaseClip);
        }
        else
        {
            // 1つしかない場合はFallbackとして同じものをセット
            m_chaseClip = m_walkClip;
        }
    }

    return true;
}

void EnemyObject::Update(float tick)
{
    // 状態変化（例: 追跡フラグに応じてブレンド係数を遷移）
    if (m_isChasing)
    {
        m_blendFactor += tick * 2.0f; // 0.5秒でChaseへ移行
    }
    else
    {
        m_blendFactor -= tick * 2.0f;
    }
    m_blendFactor = DirectX::XMMin(1.0f, DirectX::XMMax(0.0f, m_blendFactor));

    // Walk ⇔ Chase の滑らかなブレンドアニメーション更新
    m_animator.UpdateBlend(tick, m_walkClip, m_chaseClip, m_blendFactor, m_rootBone, m_boneCBData.boneTransforms);
}

void EnemyObject::Draw()
{
    auto context = GetContext();

    // 定数バッファ（ボーン行列）の更新とバインド(VS b1レジスタ)
    context->UpdateSubresource(m_boneCB.Get(), 0, nullptr, &m_boneCBData, 0, 0);
    context->VSSetConstantBuffers(1, 1, m_boneCB.GetAddressOf());

    // 各メッシュの描画（PBRMaterial等の設定はDraw内部で行う）
    for (const auto& mesh : m_meshes)
    {
        mesh.Draw(context, nullptr);
    }
}