#pragma once

#include <string>
#include <memory>
#include <vector>
#include <directxmath.h>
#include <d3d11.h>

class GameObject : public std::enable_shared_from_this<GameObject>
{
public:
    GameObject() = default;
    virtual ~GameObject() = default;

    // 仮想関数（派生クラスでオーバーライド）
    virtual bool Init() { return true; }
    virtual void Uninit() {}
    virtual void Update(float tick) {}
    virtual void Draw() {}

    // トランスフォーム操作
    void SetPos(const DirectX::XMFLOAT3& pos) { m_position = pos; }
    void SetRot(const DirectX::XMFLOAT3& rot) { m_rotation = rot; }
    void SetScale(const DirectX::XMFLOAT3& scale) { m_scale = scale; }

    const DirectX::XMFLOAT3& GetPos() const { return m_position; }
    const DirectX::XMFLOAT3& GetRot() const { return m_rotation; }
    const DirectX::XMFLOAT3& GetScale() const { return m_scale; }

    // ワールド行列の取得
    DirectX::XMMATRIX GetWorldMatrix() const;

    // オブジェクト名設定
    void SetName(const std::string& name) { m_name = name; }
    const std::string& GetName() const { return m_name; }

protected:
    std::string m_name;

    DirectX::XMFLOAT3 m_position = { 0.0f, 0.0f, 0.0f };
    DirectX::XMFLOAT3 m_rotation = { 0.0f, 0.0f, 0.0f }; // オイラー角 (Rad)
    DirectX::XMFLOAT3 m_scale = { 1.0f, 1.0f, 1.0f };
};
