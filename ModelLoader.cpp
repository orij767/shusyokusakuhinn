#include "ModelLoader.h"
#include "AnimationLoader.h"
#include <cstring>

void PBRMesh::Draw(ID3D11DeviceContext* context, ID3D11Buffer* materialCB) const
{
    material.Bind(context, materialCB);

    UINT stride = sizeof(SkinnedVertex);
    UINT offset = 0;
    context->IASetVertexBuffers(0, 1, vertexBuffer.GetAddressOf(), &stride, &offset);
    context->IASetIndexBuffer(indexBuffer.Get(), DXGI_FORMAT_R32_UINT, 0);
    context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    context->DrawIndexed(indexCount, 0, 0);
}

bool ModelLoader::LoadModel(
    ID3D11Device* device,
    const std::string& filePath,
    std::vector<PBRMesh>& outMeshes,
    BoneNode& outRootBone,
    std::unordered_map<std::string, std::pair<int, XMFLOAT4X4>>& outBoneInfoMap)
{
    Assimp::Importer importer;

    const aiScene* scene = importer.ReadFile(filePath,
        aiProcess_Triangulate |
        aiProcess_ConvertToLeftHanded |
        aiProcess_GenNormals |
        aiProcess_CalcTangentSpace);

    if (!scene || scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE || !scene->mRootNode)
    {
        return false;
    }

    outMeshes.clear();
    outBoneInfoMap.clear();

    ProcessNode(device, scene->mRootNode, scene, outMeshes, outBoneInfoMap);
    AnimationLoader::BuildBoneTree(scene->mRootNode, outBoneInfoMap, outRootBone);

    return true;
}

void ModelLoader::ProcessNode(
    ID3D11Device* device,
    aiNode* node,
    const aiScene* scene,
    std::vector<PBRMesh>& outMeshes,
    std::unordered_map<std::string, std::pair<int, XMFLOAT4X4>>& boneInfoMap)
{
    for (unsigned int i = 0; i < node->mNumMeshes; i++)
    {
        // ★ mMeshIndices ではなく mMeshes が正しいメンバ変数名
        aiMesh* mesh = scene->mMeshes[node->mMeshes[i]];
        outMeshes.push_back(ProcessMesh(device, mesh, scene, boneInfoMap));
    }

    for (unsigned int i = 0; i < node->mNumChildren; i++)
    {
        ProcessNode(device, node->mChildren[i], scene, outMeshes, boneInfoMap);
    }
}

PBRMesh ModelLoader::ProcessMesh(
    ID3D11Device* device,
    aiMesh* mesh,
    const aiScene* scene,
    std::unordered_map<std::string, std::pair<int, XMFLOAT4X4>>& boneInfoMap)
{
    std::vector<SkinnedVertex> vertices(mesh->mNumVertices);

    for (unsigned int i = 0; i < mesh->mNumVertices; i++)
    {
        vertices[i].Position = XMFLOAT3(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);

        if (mesh->mTextureCoords[0])
            vertices[i].UV = XMFLOAT2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);

        if (mesh->HasNormals())
            vertices[i].Normal = XMFLOAT3(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);

        if (mesh->HasTangentsAndBitangents())
            vertices[i].Tangent = XMFLOAT3(mesh->mTangents[i].x, mesh->mTangents[i].y, mesh->mTangents[i].z);
    }

    int boneCounter = static_cast<int>(boneInfoMap.size());
    for (unsigned int i = 0; i < mesh->mNumBones; ++i)
    {
        aiBone* bone = mesh->mBones[i];
        std::string boneName = bone->mName.C_Str();
        int boneID = -1;

        if (boneInfoMap.find(boneName) == boneInfoMap.end())
        {
            aiMatrix4x4 m = bone->mOffsetMatrix;
            XMMATRIX mat = XMMatrixSet(
                m.a1, m.b1, m.c1, m.d1,
                m.a2, m.b2, m.c2, m.d2,
                m.a3, m.b3, m.c3, m.d3,
                m.a4, m.b4, m.c4, m.d4
            );

            XMFLOAT4X4 offset;
            XMStoreFloat4x4(&offset, mat);

            boneID = boneCounter++;
            boneInfoMap[boneName] = { boneID, offset };
        }
        else
        {
            boneID = boneInfoMap[boneName].first;
        }

        for (unsigned int j = 0; j < bone->mNumWeights; ++j)
        {
            uint32_t vertexID = bone->mWeights[j].mVertexId;
            float weight = bone->mWeights[j].mWeight;

            for (int k = 0; k < 4; ++k)
            {
                if (vertices[vertexID].BoneWeights[k] == 0.0f)
                {
                    vertices[vertexID].BoneIndices[k] = boneID;
                    vertices[vertexID].BoneWeights[k] = weight;
                    break;
                }
            }
        }
    }

    std::vector<uint32_t> indices;
    for (unsigned int i = 0; i < mesh->mNumFaces; i++)
    {
        aiFace face = mesh->mFaces[i];
        for (unsigned int j = 0; j < face.mNumIndices; j++)
            indices.push_back(face.mIndices[j]);
    }

    PBRMesh pbrMesh;
    pbrMesh.indexCount = static_cast<UINT>(indices.size());

    D3D11_BUFFER_DESC vbd = {};
    vbd.Usage = D3D11_USAGE_DEFAULT;
    vbd.ByteWidth = sizeof(SkinnedVertex) * static_cast<UINT>(vertices.size());
    vbd.BindFlags = D3D11_BIND_VERTEX_BUFFER;

    D3D11_SUBRESOURCE_DATA vData = {};
    vData.pSysMem = vertices.data();
    device->CreateBuffer(&vbd, &vData, pbrMesh.vertexBuffer.GetAddressOf());

    D3D11_BUFFER_DESC ibd = {};
    ibd.Usage = D3D11_USAGE_DEFAULT;
    ibd.ByteWidth = sizeof(uint32_t) * static_cast<UINT>(indices.size());
    ibd.BindFlags = D3D11_BIND_INDEX_BUFFER;

    D3D11_SUBRESOURCE_DATA iData = {};
    iData.pSysMem = indices.data();
    device->CreateBuffer(&ibd, &iData, pbrMesh.indexBuffer.GetAddressOf());

    return pbrMesh;
}