#include "SceneWave.h"

#include "CameraBase.h"
#include "Shader.h"
#include "DirectX.h"

#include <Windows.h>
#include <vector>
#include <cstdint>

void SceneWave::Init()
{
    // シェーダーオブジェクトを作成
    VertexShader* vs = CreateObj<VertexShader>("WaterVS");
    PixelShader* ps = CreateObj<PixelShader>("WaterPS");

    if (vs == nullptr || ps == nullptr)
    {
        OutputDebugStringA("Water shader object creation failed.\n");
        return;
    }

    // コンパイル済みHLSLを読み込む
    HRESULT vsResult = vs->Load("Assets/Shader/VS_Water.cso");
    HRESULT psResult = ps->Load("Assets/Shader/PS_Water.cso");

    if (FAILED(vsResult))
    {
        OutputDebugStringA("Failed to load VS_Water.cso.\n");
        return;
    }

    if (FAILED(psResult))
    {
        OutputDebugStringA("Failed to load PS_Water.cso.\n");
        return;
    }

    // 海面の三角形メッシュを作成する
    std::vector<WaterVertex> vertices;
    std::vector<std::uint32_t> indices;

    vertices.reserve(GRID_X * GRID_Z);
    indices.reserve((GRID_X - 1) * (GRID_Z - 1) * 6);

    for (int z = 0; z < GRID_Z; ++z)
    {
        for (int x = 0; x < GRID_X; ++x)
        {
            WaterVertex vertex{};
            vertex.pos = DirectX::XMFLOAT3(
                static_cast<float>(x) * GRID_SPACING,
                BASE_HEIGHT,
                static_cast<float>(z) * GRID_SPACING);

            vertex.uv = DirectX::XMFLOAT2(
                static_cast<float>(x) / static_cast<float>(GRID_X - 1),
                static_cast<float>(z) / static_cast<float>(GRID_Z - 1));

            vertices.push_back(vertex);
        }
    }

    for (int z = 0; z < GRID_Z - 1; ++z)
    {
        for (int x = 0; x < GRID_X - 1; ++x)
        {
            const std::uint32_t a =
                static_cast<std::uint32_t>(z * GRID_X + x);
            const std::uint32_t b = a + 1;
            const std::uint32_t c = a + GRID_X;
            const std::uint32_t d = c + 1;

            indices.push_back(a);
            indices.push_back(c);
            indices.push_back(b);

            indices.push_back(b);
            indices.push_back(c);
            indices.push_back(d);
        }
    }

    MeshBuffer::Description desc{};
    desc.pVtx = vertices.data();
    desc.vtxSize = static_cast<UINT>(sizeof(WaterVertex));
    desc.vtxCount = static_cast<UINT>(vertices.size());
    desc.isWrite = false;
    desc.pIdx = indices.data();
    desc.idxSize = static_cast<UINT>(sizeof(std::uint32_t));
    desc.idxCount = static_cast<UINT>(indices.size());
    desc.topology = D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST;

    m_waterMesh.reset(new MeshBuffer(desc));

    m_time = 0.0f;
}

void SceneWave::Uninit()
{
    m_waterMesh.reset();
}

void SceneWave::Update(float tick)
{
    m_time += tick;
}

void SceneWave::Draw()
{
    if (m_waterMesh == nullptr)
    {
        return;
    }

    VertexShader* vs = GetObj<VertexShader>("WaterVS");
    PixelShader* ps = GetObj<PixelShader>("WaterPS");
    CameraBase* camera = GetObj<CameraBase>("Camera");

    if (vs == nullptr || ps == nullptr || camera == nullptr)
    {
        return;
    }

    WaterConstants constants{};

    DirectX::XMStoreFloat4x4(
        &constants.world,
        DirectX::XMMatrixTranspose(DirectX::XMMatrixIdentity()));

    constants.view = camera->GetView();
    constants.proj = camera->GetProj();

    const DirectX::XMFLOAT3 cameraPos = camera->GetPos();

    constants.timeCamera = DirectX::XMFLOAT4(
        m_time,
        cameraPos.x,
        cameraPos.y,
        cameraPos.z);

    vs->WriteBuffer(0, &constants);
    ps->WriteBuffer(0, &constants);

    vs->Bind();
    ps->Bind();

    m_waterMesh->Draw();

    VertexShader::Unbind();
    PixelShader::Unbind();
}
