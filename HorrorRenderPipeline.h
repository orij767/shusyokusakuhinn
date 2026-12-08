#pragma once

#include <d3d11.h>
#include <directxmath.h>
#include <wrl/client.h> // ComPtr のために必須
#include "EnemyAI.h"

using namespace DirectX;
using Microsoft::WRL::ComPtr;

// 定数バッファ用構造体
struct FlashlightCBData
{
	XMFLOAT4X4 lightViewProj;
	XMFLOAT3 lightPos;
	float lightRange;
	XMFLOAT3 lightDir;
	float innerCosAngle;
	XMFLOAT3 lightColor;
	float outerCosAngle;
	XMFLOAT3 ambientColor;
	float dreadFactor;
};

struct VolumetricCBData
{
	XMFLOAT4X4 invViewProj;
	XMFLOAT4X4 lightViewProj;
	XMFLOAT3 cameraPos;
	float maxDistance;
	XMFLOAT3 lightPos;
	float lightRange;
	XMFLOAT3 lightDir;
	float innerCosAngle;
	XMFLOAT3 lightColor;
	float outerCosAngle;
	uint32_t stepCount;
	float density;
	float dreadFactor;
	float time;
};

struct DreadCBData
{
	float dreadFactor;
	float time;
	float heartbeatBPM;
	float padding;
};

// PBRマテリアル定数バッファ
struct alignas(16) PBRMaterialCB
{
	XMFLOAT4 albedoColor = { 1.0f, 1.0f, 1.0f, 1.0f };
	float roughness = 0.5f;
	float metalness = 0.0f;
	XMFLOAT2 padding = { 0.0f, 0.0f };
};

// PBR用ライト定数バッファ
struct alignas(16) PBRLightCB
{
	XMFLOAT3 lightPos;
	float lightRange = 15.0f;
	XMFLOAT3 lightColor = { 1.0f, 0.95f, 0.8f };
	float lightIntensity = 20.0f;
	XMFLOAT3 cameraPos;
	float padding = 0.0f;
};

class HorrorRenderPipeline
{
public:
	HorrorRenderPipeline() = default;
	~HorrorRenderPipeline() = default;

	bool Initialize(ID3D11Device* device, UINT screenWidth, UINT screenHeight);

	void UpdateAndRender(ID3D11DeviceContext* context,
		EnemyAI& enemyAI,
		const PerceptionInput& perception,
		const XMFLOAT3& cameraPos,
		const XMMATRIX& viewMatrix,
		const XMMATRIX& projMatrix,
		float deltaTime,
		ID3D11RenderTargetView* backBufferRTV);

private:
	XMMATRIX ComputeFlashlightViewProj(const XMFLOAT3& cameraPos, const XMFLOAT3& cameraForward) const;

	void RenderShadowMapPass(ID3D11DeviceContext* context, const XMMATRIX& lightViewProj);
	void RenderMainScenePass(ID3D11DeviceContext* context, const XMMATRIX& viewProj, const FlashlightCBData& flashlightData);
	void RenderVolumetricFogPass(ID3D11DeviceContext* context, const VolumetricCBData& fogData);
	void RenderDreadPostProcessPass(ID3D11DeviceContext* context, const DreadCBData& dreadData, ID3D11RenderTargetView* backBufferRTV);

private:
	static constexpr UINT SHADOW_MAP_SIZE = 1024;

	UINT m_screenWidth = 1280;
	UINT m_screenHeight = 720;

	float m_accumulatedTime = 0.0f;
	float m_currentHeartbeatBPM = 60.0f;

	// D3D11 Resources
	ComPtr<ID3D11Texture2D> m_shadowMapTex;
	ComPtr<ID3D11DepthStencilView> m_shadowMapDSV;
	ComPtr<ID3D11ShaderResourceView> m_shadowMapSRV;

	ComPtr<ID3D11Texture2D> m_sceneColorTex;
	ComPtr<ID3D11RenderTargetView> m_sceneColorRTV;
	ComPtr<ID3D11ShaderResourceView> m_sceneColorSRV;

	ComPtr<ID3D11Texture2D> m_sceneDepthTex;
	ComPtr<ID3D11DepthStencilView> m_sceneDepthDSV;
	ComPtr<ID3D11ShaderResourceView> m_sceneDepthSRV;

	ComPtr<ID3D11SamplerState> m_linearSampler;
	ComPtr<ID3D11SamplerState> m_shadowCmpSampler;
	ComPtr<ID3D11BlendState> m_additiveBlend;

	ComPtr<ID3D11Buffer> m_flashlightCB;
	ComPtr<ID3D11Buffer> m_volumetricCB;
	ComPtr<ID3D11Buffer> m_dreadCB;
};