#pragma once

#include <d3d11.h>
#include <directxmath.h>
#include <wrl/client.h>

using namespace DirectX;
using Microsoft::WRL::ComPtr;

// PBR用頂点データ構造体
struct PBRVertex
{
    XMFLOAT3 Position;
    XMFLOAT2 UV;
    XMFLOAT3 Normal;
    XMFLOAT3 Tangent;
};

// PBR定数バッファデータ (16バイトアライメント)
struct alignas(16) PBRMaterialBuffer
{
    XMFLOAT4 albedoColor = { 1.0f, 1.0f, 1.0f, 1.0f };
    float roughness = 0.5f;
    float metalness = 0.0f;
    XMFLOAT2 padding = { 0.0f, 0.0f };
};

// マテリアルリソース保持クラス
class PBRMaterial
{
public:
    PBRMaterialBuffer data;

    ComPtr<ID3D11ShaderResourceView> albedoSRV;
    ComPtr<ID3D11ShaderResourceView> normalSRV;
    ComPtr<ID3D11ShaderResourceView> roughnessSRV;
    ComPtr<ID3D11ShaderResourceView> metalnessSRV;

    // パイプラインへの適用
    void Bind(ID3D11DeviceContext* context, ID3D11Buffer* materialCB) const
    {
        // 定数バッファの更新
        context->UpdateSubresource(materialCB, 0, nullptr, &data, 0, 0);
        context->PSSetConstantBuffers(0, 1, &materialCB);

        // テクスチャのバインド (t0 ~ t3)
        ID3D11ShaderResourceView* srvs[4] = {
            albedoSRV.Get(),
            normalSRV.Get(),
            roughnessSRV.Get(),
            metalnessSRV.Get()
        };
        context->PSSetShaderResources(0, 4, srvs);
    }
};
