#pragma once

#include <vector>
#include "PBRMaterial.h"

class GeometryGenerator
{
public:
    // PBR用 平面（床・壁）メッシュの生成
    static void CreatePlane(float width, float depth, std::vector<PBRVertex>& outVertices, std::vector<uint32_t>& outIndices)
    {
        outVertices.clear();
        outIndices.clear();

        float halfW = width * 0.5f;
        float halfD = depth * 0.5f;

        // 頂点データ (位置, UV, 法線, 接線)
        outVertices = {
            { XMFLOAT3(-halfW, 0.0f,  halfD), XMFLOAT2(0.0f, 0.0f), XMFLOAT3(0.0f, 1.0f, 0.0f), XMFLOAT3(1.0f, 0.0f, 0.0f) },
            { XMFLOAT3(halfW, 0.0f,  halfD), XMFLOAT2(5.0f, 0.0f), XMFLOAT3(0.0f, 1.0f, 0.0f), XMFLOAT3(1.0f, 0.0f, 0.0f) },
            { XMFLOAT3(halfW, 0.0f, -halfD), XMFLOAT2(5.0f, 5.0f), XMFLOAT3(0.0f, 1.0f, 0.0f), XMFLOAT3(1.0f, 0.0f, 0.0f) },
            { XMFLOAT3(-halfW, 0.0f, -halfD), XMFLOAT2(0.0f, 5.0f), XMFLOAT3(0.0f, 1.0f, 0.0f), XMFLOAT3(1.0f, 0.0f, 0.0f) },
        };

        // インデックスデータ
        outIndices = { 0, 1, 2, 0, 2, 3 };
    }
};