#pragma once

#include "SceneBase.hpp"
#include "DirectXTex/SimpleMath.h"
#include "MeshBuffer.h"

#include <memory>

class SceneWave : public SceneBase
{
public:
    void Init() override;
    void Uninit() override;
    void Update(float tick) override;
    void Draw() override;

private:
    struct WaterVertex
    {
        DirectX::XMFLOAT3 pos;
        DirectX::XMFLOAT2 uv;
    };

    struct WaterConstants
    {
        DirectX::XMFLOAT4X4 world;
        DirectX::XMFLOAT4X4 view;
        DirectX::XMFLOAT4X4 proj;
        // x = time, yzw = camera position
        DirectX::XMFLOAT4 timeCamera;
    };

    static constexpr int GRID_X = 100;
    static constexpr int GRID_Z = 100;
    static constexpr float GRID_SPACING = 1.0f;
    static constexpr float BASE_HEIGHT = 5.0f;

    float m_time = 0.0f;
    std::unique_ptr<MeshBuffer> m_waterMesh;
};
