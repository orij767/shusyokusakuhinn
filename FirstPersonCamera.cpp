#include "FirstPersonCamera.h"

using namespace DirectX;

FirstPersonCamera::FirstPersonCamera()
    : m_position(0.0f, 1.7f, -5.0f) // 初期位置（目線の高さ 1.7m）
    , m_yaw(0.0f)
    , m_pitch(0.0f)
    , m_moveSpeed(5.0f)           // 移動速度
    , m_mouseSensitivity(0.002f)   // マウス感度
    , m_isCursorLocked(true)
{}

void FirstPersonCamera::Update(float tick, HWND hWnd)
{
    // --- 1. マウス操作による視点回転 ---
    // ESCキーでカーソルロックの切り替え
    if (IsKeyTrigger(VK_ESCAPE)) {
        m_isCursorLocked = !m_isCursorLocked;
        ShowCursor(!m_isCursorLocked);
    }

    if (m_isCursorLocked && GetActiveWindow() == hWnd)
    {
        RECT rect;
        GetWindowRect(hWnd, &rect);
        int centerX = rect.left + (rect.right - rect.left) / 2;
        int centerY = rect.top + (rect.bottom - rect.top) / 2;

        POINT currentPos;
        GetCursorPos(&currentPos);

        int mouseDX = currentPos.x - centerX;
        int mouseDY = currentPos.y - centerY;

        // カーソルを画面中央に固定
        SetCursorPos(centerX, centerY);

        m_yaw += mouseDX * m_mouseSensitivity;
        m_pitch += mouseDY * m_mouseSensitivity;

        // 上下の角度制限 (-89度 ~ 89度)
        m_pitch = XMMin(XMMax(m_pitch, -XM_PIDIV2 + 0.01f), XM_PIDIV2 - 0.01f);
    }

    // --- 2. WASDキー移動 ---
    XMMATRIX rotationMatrix = XMMatrixRotationRollPitchYaw(m_pitch, m_yaw, 0.0f);
    XMVECTOR forward = XMVector3TransformNormal(XMVectorSet(0, 0, 1, 0), rotationMatrix);
    XMVECTOR right = XMVector3TransformNormal(XMVectorSet(1, 0, 0, 0), rotationMatrix);
    XMVECTOR up = XMVectorSet(0, 1, 0, 0);

    XMVECTOR moveDir = XMVectorZero();

    if (IsKeyPress('W')) moveDir += forward;
    if (IsKeyPress('S')) moveDir -= forward;
    if (IsKeyPress('D')) moveDir += right;
    if (IsKeyPress('A')) moveDir -= right;
    if (IsKeyPress(VK_UP))  moveDir += up;   // 上昇
    if (IsKeyPress(VK_DOWN))  moveDir -= up;   // 下降

    if (!XMVector3Equal(moveDir, XMVectorZero()))
    {
        moveDir = XMVector3Normalize(moveDir);
        XMVECTOR pos = XMLoadFloat3(&m_position);
        pos += moveDir * m_moveSpeed * tick;
        XMStoreFloat3(&m_position, pos);
    }
}

XMMATRIX FirstPersonCamera::GetViewMatrix() const
{
    XMVECTOR pos = XMLoadFloat3(&m_position);
    XMMATRIX rotationMatrix = XMMatrixRotationRollPitchYaw(m_pitch, m_yaw, 0.0f);
    XMVECTOR forward = XMVector3TransformNormal(XMVectorSet(0, 0, 1, 0), rotationMatrix);
    XMVECTOR up = XMVectorSet(0, 1, 0, 0);

    return XMMatrixLookToLH(pos, forward, up);
}

XMMATRIX FirstPersonCamera::GetProjMatrix(float fovY, float aspect, float nearZ, float farZ) const
{
    return XMMatrixPerspectiveFovLH(fovY, aspect, nearZ, farZ);
}