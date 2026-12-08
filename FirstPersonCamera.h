#pragma once
#include <DirectXMath.h>
#include <Windows.h>
#include "Input.h"

class FirstPersonCamera
{
public:
    FirstPersonCamera();
    ~FirstPersonCamera() = default;

    void Update(float tick, HWND hWnd); // ウィンドウハンドルを受け取るよう変更

    DirectX::XMMATRIX GetViewMatrix() const;
    DirectX::XMMATRIX GetProjMatrix(float fovY, float aspect, float nearZ, float farZ) const;

    void SetPosition(const DirectX::XMFLOAT3& pos) { m_position = pos; }
    DirectX::XMFLOAT3 GetPosition() const { return m_position; }

private:
    DirectX::XMFLOAT3 m_position;
    float m_yaw;   // Y軸回転 (左右)
    float m_pitch; // X軸回転 (上下)

    float m_moveSpeed;
    float m_mouseSensitivity;
    bool  m_isCursorLocked;
};
