#include "GameObject.h"

using namespace DirectX;

XMMATRIX GameObject::GetWorldMatrix() const
{
    // スケール行列
    XMMATRIX S = XMMatrixScaling(m_scale.x, m_scale.y, m_scale.z);

    // 回転行列（Roll, Pitch, Yaw）
    XMMATRIX R = XMMatrixRotationRollPitchYaw(m_rotation.x, m_rotation.y, m_rotation.z);

    // 平行移動行列
    XMMATRIX T = XMMatrixTranslation(m_position.x, m_position.y, m_position.z);

    // SRTの順で合成
    return S * R * T;
}