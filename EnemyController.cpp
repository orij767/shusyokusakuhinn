#include "EnemyController.h"
#include "AnimationLoader.h"

bool EnemyController::Initialize(ID3D11Device* device, const std::string& fbxPath)
{
    // 1. モデルおよびボーン階層構造のロード
    if (!ModelLoader::LoadModel(device, fbxPath, m_meshes, m_rootBone, m_boneInfoMap))
    {
        return false;
    }

    // 2. FBXファイル内のアニメーションデータを読み込み
    Assimp::Importer importer;
    const aiScene* scene = importer.ReadFile(fbxPath, aiProcess_Triangulate | aiProcess_ConvertToLeftHanded);

    if (scene && scene->HasAnimations())
    {
        // 最初のポーズ/モーション（Walk等）を取得
        AnimationLoader::ReadAnimationClip(scene->mAnimations[0], m_walkClip);
    }

    return true;
}

void EnemyController::Update(float deltaTime)
{
    // アニメーション時間の進捗とボーン行列の補間計算
    m_animator.Update(deltaTime, m_walkClip, m_rootBone, m_boneCBData.boneTransforms);
}

void EnemyController::Render(ID3D11DeviceContext* context, ID3D11Buffer* materialCB, ID3D11Buffer* boneCB)
{
    // ボーン定数バッファ(b1)の更新とバインド
    context->UpdateSubresource(boneCB, 0, nullptr, &m_boneCBData, 0, 0);
    context->VSSetConstantBuffers(1, 1, &boneCB);

    // 各メッシュの描画
    for (const auto& mesh : m_meshes)
    {
        mesh.Draw(context, materialCB);
    }
}