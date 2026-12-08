#pragma once

#include <vector>
#include <string>
#include <unordered_map>
#include <memory>
#include <d3d11.h>
#include <directxmath.h>
#include <wrl/client.h>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#include "PBRMaterial.h"
#include "AnimationData.h"

using namespace DirectX;
using Microsoft::WRL::ComPtr;

// SkinnedVertex の明示的定義（AnimationData.h に無い場合の保証）
#ifndef SKINNED_VERTEX_DEFINED
#define SKINNED_VERTEX_DEFINED
struct SkinnedVertex
{
    // 各構造体メンバを { 0.0f, ... } で初期化
    XMFLOAT3 Position = XMFLOAT3(0.0f, 0.0f, 0.0f);
    XMFLOAT3 Normal = XMFLOAT3(0.0f, 0.0f, 0.0f);
    XMFLOAT2 UV = XMFLOAT2(0.0f, 0.0f);
    XMFLOAT3 Tangent = XMFLOAT3(0.0f, 0.0f, 0.0f);
    int BoneIndices[4] = { 0, 0, 0, 0 };
    float BoneWeights[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
};
#endif

struct PBRMesh
{
    ComPtr<ID3D11Buffer> vertexBuffer;
    ComPtr<ID3D11Buffer> indexBuffer;
    UINT indexCount = 0;
    PBRMaterial material;

    void Draw(ID3D11DeviceContext* context, ID3D11Buffer* materialCB) const;
};

class ModelLoader
{
public:
    static bool LoadModel(
        ID3D11Device* device,
        const std::string& filePath,
        std::vector<PBRMesh>& outMeshes,
        BoneNode& outRootBone,
        std::unordered_map<std::string, std::pair<int, XMFLOAT4X4>>& outBoneInfoMap
    );

private:
    static void ProcessNode(
        ID3D11Device* device,
        aiNode* node,
        const aiScene* scene,
        std::vector<PBRMesh>& outMeshes,
        std::unordered_map<std::string, std::pair<int, XMFLOAT4X4>>& boneInfoMap
    );

    static PBRMesh ProcessMesh(
        ID3D11Device* device,
        aiMesh* mesh,
        const aiScene* scene,
        std::unordered_map<std::string, std::pair<int, XMFLOAT4X4>>& boneInfoMap
    );
};