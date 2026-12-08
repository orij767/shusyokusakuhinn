#include <algorithm>
#include <cmath>

#include "HorrorRenderPipeline.h"

// ============================================================================
// HorrorRenderPipeline.cpp
// ============================================================================

bool HorrorRenderPipeline::Initialize(ID3D11Device* device, UINT screenWidth, UINT screenHeight)
{
	m_screenWidth = screenWidth;
	m_screenHeight = screenHeight;

	// --- シャドウマップテクスチャ ---
	D3D11_TEXTURE2D_DESC shadowDesc = {};
	shadowDesc.Width = SHADOW_MAP_SIZE;
	shadowDesc.Height = SHADOW_MAP_SIZE;
	shadowDesc.MipLevels = 1;
	shadowDesc.ArraySize = 1;
	shadowDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;
	shadowDesc.SampleDesc.Count = 1;
	shadowDesc.Usage = D3D11_USAGE_DEFAULT;
	shadowDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

	if (FAILED(device->CreateTexture2D(&shadowDesc, nullptr, m_shadowMapTex.GetAddressOf())))
		return false;

	D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
	dsvDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	if (FAILED(device->CreateDepthStencilView(m_shadowMapTex.Get(), &dsvDesc, m_shadowMapDSV.GetAddressOf())))
		return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;
	if (FAILED(device->CreateShaderResourceView(m_shadowMapTex.Get(), &srvDesc, m_shadowMapSRV.GetAddressOf())))
		return false;

	// --- シーンカラー RenderTarget ---
	D3D11_TEXTURE2D_DESC colorDesc = {};
	colorDesc.Width = m_screenWidth;
	colorDesc.Height = m_screenHeight;
	colorDesc.MipLevels = 1;
	colorDesc.ArraySize = 1;
	colorDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	colorDesc.SampleDesc.Count = 1;
	colorDesc.Usage = D3D11_USAGE_DEFAULT;
	colorDesc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

	if (FAILED(device->CreateTexture2D(&colorDesc, nullptr, m_sceneColorTex.GetAddressOf())))
		return false;

	D3D11_RENDER_TARGET_VIEW_DESC colorRTVDesc = {};
	colorRTVDesc.Format = colorDesc.Format;
	colorRTVDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;

	if (FAILED(device->CreateRenderTargetView(m_sceneColorTex.Get(), &colorRTVDesc, m_sceneColorRTV.GetAddressOf())))
		return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC colorSRVDesc = {};
	colorSRVDesc.Format = colorDesc.Format;
	colorSRVDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	colorSRVDesc.Texture2D.MipLevels = 1;

	if (FAILED(device->CreateShaderResourceView(m_sceneColorTex.Get(), &colorSRVDesc, m_sceneColorSRV.GetAddressOf())))
		return false;

	// --- シーン深度 ---
	D3D11_TEXTURE2D_DESC depthDesc = {};
	depthDesc.Width = m_screenWidth;
	depthDesc.Height = m_screenHeight;
	depthDesc.MipLevels = 1;
	depthDesc.ArraySize = 1;
	depthDesc.Format = DXGI_FORMAT_R24G8_TYPELESS;
	depthDesc.SampleDesc.Count = 1;
	depthDesc.Usage = D3D11_USAGE_DEFAULT;
	depthDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

	if (FAILED(device->CreateTexture2D(&depthDesc, nullptr, m_sceneDepthTex.GetAddressOf())))
		return false;

	D3D11_DEPTH_STENCIL_VIEW_DESC depthDSVDesc = {};
	depthDSVDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	depthDSVDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

	if (FAILED(device->CreateDepthStencilView(m_sceneDepthTex.Get(), &depthDSVDesc, m_sceneDepthDSV.GetAddressOf())))
		return false;

	D3D11_SHADER_RESOURCE_VIEW_DESC depthSRVDesc = {};
	depthSRVDesc.Format = DXGI_FORMAT_R24_UNORM_X8_TYPELESS;
	depthSRVDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	depthSRVDesc.Texture2D.MipLevels = 1;

	if (FAILED(device->CreateShaderResourceView(m_sceneDepthTex.Get(), &depthSRVDesc, m_sceneDepthSRV.GetAddressOf())))
		return false;

	// --- サンプラー ---
	D3D11_SAMPLER_DESC samplerDesc = {};
	samplerDesc.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.ComparisonFunc = D3D11_COMPARISON_ALWAYS;
	samplerDesc.MinLOD = 0;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	if (FAILED(device->CreateSamplerState(&samplerDesc, m_linearSampler.GetAddressOf())))
		return false;

	D3D11_SAMPLER_DESC shadowSamplerDesc = {};
	shadowSamplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	shadowSamplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSamplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSamplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
	shadowSamplerDesc.BorderColor[0] = 1.0f;
	shadowSamplerDesc.BorderColor[1] = 1.0f;
	shadowSamplerDesc.BorderColor[2] = 1.0f;
	shadowSamplerDesc.BorderColor[3] = 1.0f;
	shadowSamplerDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
	shadowSamplerDesc.MinLOD = 0;
	shadowSamplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	if (FAILED(device->CreateSamplerState(&shadowSamplerDesc, m_shadowCmpSampler.GetAddressOf())))
		return false;

	// --- ブレンドステート ---
	D3D11_BLEND_DESC blendDesc = {};
	blendDesc.RenderTarget[0].BlendEnable = TRUE;
	blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
	blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
	blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

	if (FAILED(device->CreateBlendState(&blendDesc, m_additiveBlend.GetAddressOf())))
		return false;

	// --- 定数バッファ ---
	D3D11_BUFFER_DESC cbDesc = {};
	cbDesc.Usage = D3D11_USAGE_DEFAULT;
	cbDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

	cbDesc.ByteWidth = sizeof(FlashlightCBData);
	if (FAILED(device->CreateBuffer(&cbDesc, nullptr, m_flashlightCB.GetAddressOf())))
		return false;

	cbDesc.ByteWidth = sizeof(VolumetricCBData);
	if (FAILED(device->CreateBuffer(&cbDesc, nullptr, m_volumetricCB.GetAddressOf())))
		return false;

	cbDesc.ByteWidth = sizeof(DreadCBData);
	if (FAILED(device->CreateBuffer(&cbDesc, nullptr, m_dreadCB.GetAddressOf())))
		return false;

	return true;
}

XMMATRIX HorrorRenderPipeline::ComputeFlashlightViewProj(const XMFLOAT3& cameraPos,
	const XMFLOAT3& cameraForward) const
{
	XMVECTOR eye = XMLoadFloat3(&cameraPos);
	XMVECTOR forward = XMLoadFloat3(&cameraForward);
	XMVECTOR up = XMVectorSet(0, 1, 0, 0);

	XMMATRIX lightView = XMMatrixLookToLH(eye, forward, up);
	XMMATRIX lightProj = XMMatrixPerspectiveFovLH(XMConvertToRadians(60.0f), 1.0f, 0.1f, 20.0f);

	return lightView * lightProj;
}

void HorrorRenderPipeline::UpdateAndRender(ID3D11DeviceContext* context,
	EnemyAI& enemyAI,
	const PerceptionInput& perception,
	const XMFLOAT3& cameraPos,
	const XMMATRIX& viewMatrix,
	const XMMATRIX& projMatrix,
	float deltaTime,
	ID3D11RenderTargetView* backBufferRTV)
{
	m_accumulatedTime += deltaTime;

	// 1. EnemyAIを更新し、恐怖度を取得
	enemyAI.Update(deltaTime, perception);
	float dreadFactor = enemyAI.GetPlayerDreadFactor(perception.playerPosition);

	// 心拍BPMを滑らかに補間
	float targetBPM = (enemyAI.GetState() == EnemyState::Chase) ? XMVectorGetX(XMVectorLerp(XMVectorSet(90.0f, 0, 0, 0), XMVectorSet(160.0f, 0, 0, 0), dreadFactor)) : 60.0f;
	const float heartbeatLerp = std::clamp(deltaTime * 2.0f, 0.0f, 1.0f);

	m_currentHeartbeatBPM += (targetBPM - m_currentHeartbeatBPM) * heartbeatLerp;

	// 2. 懐中電灯の行列計算
	XMFLOAT3 cameraForward = { 0, 0, 1 };
	XMMATRIX lightViewProj = ComputeFlashlightViewProj(cameraPos, cameraForward);

	// 3. 各パス描画
	RenderShadowMapPass(context, lightViewProj);

	FlashlightCBData flashlightData = {};
	XMStoreFloat4x4(&flashlightData.lightViewProj, XMMatrixTranspose(lightViewProj));
	flashlightData.lightPos = cameraPos;
	flashlightData.lightRange = 12.0f;
	flashlightData.lightDir = cameraForward;
	flashlightData.innerCosAngle = cosf(XMConvertToRadians(20.0f));
	flashlightData.outerCosAngle = cosf(XMConvertToRadians(30.0f));
	flashlightData.lightColor = { 1.0f, 0.95f, 0.85f };
	flashlightData.ambientColor = { 0.03f, 0.03f, 0.04f };
	flashlightData.dreadFactor = dreadFactor;

	RenderMainScenePass(context, viewMatrix * projMatrix, flashlightData);

	VolumetricCBData fogData = {};
	XMStoreFloat4x4(&fogData.invViewProj, XMMatrixTranspose(XMMatrixInverse(nullptr, viewMatrix * projMatrix)));
	XMStoreFloat4x4(&fogData.lightViewProj, XMMatrixTranspose(lightViewProj));
	fogData.cameraPos = cameraPos;
	fogData.maxDistance = flashlightData.lightRange;
	fogData.lightPos = flashlightData.lightPos;
	fogData.lightRange = flashlightData.lightRange;
	fogData.lightDir = flashlightData.lightDir;
	fogData.innerCosAngle = flashlightData.innerCosAngle;
	fogData.outerCosAngle = flashlightData.outerCosAngle;
	fogData.lightColor = flashlightData.lightColor;
	fogData.stepCount = 24;
	fogData.density = 0.12f;
	fogData.dreadFactor = dreadFactor;
	fogData.time = m_accumulatedTime;

	RenderVolumetricFogPass(context, fogData);

	DreadCBData dreadData = {};
	dreadData.dreadFactor = dreadFactor;
	dreadData.time = m_accumulatedTime;
	dreadData.heartbeatBPM = m_currentHeartbeatBPM;

	RenderDreadPostProcessPass(context, dreadData, backBufferRTV);
}

void HorrorRenderPipeline::RenderShadowMapPass(ID3D11DeviceContext* context, const XMMATRIX& lightViewProj)
{}

void HorrorRenderPipeline::RenderMainScenePass(ID3D11DeviceContext* context, const XMMATRIX& viewProj,
	const FlashlightCBData& flashlightData)
{}

void HorrorRenderPipeline::RenderVolumetricFogPass(ID3D11DeviceContext* context, const VolumetricCBData& fogData)
{
	// 1. 定数バッファの更新
	context->UpdateSubresource(m_volumetricCB.Get(), 0, nullptr, &fogData, 0, 0);

	// 2. 加算合成（Additive Blend）を設定して光線を重畳
	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	context->OMSetBlendState(m_additiveBlend.Get(), blendFactor, 0xFFFFFFFF);

	// 3. RenderTargetをシーンカラーにセット（Depthは書き込まない）
	context->OMSetRenderTargets(1, m_sceneColorRTV.GetAddressOf(), nullptr);

	// 4. シェーダーリソースのセット
	ID3D11ShaderResourceView* srvs[2] = {
		m_sceneDepthSRV.Get(), // t0: シーン深度
		m_shadowMapSRV.Get()   // t1: 懐中電灯シャドウマップ
	};
	context->PSSetShaderResources(0, 2, srvs);

	ID3D11SamplerState* samplers[2] = {
		m_linearSampler.Get(),
		m_shadowCmpSampler.Get()
	};
	context->PSSetSamplers(0, 2, samplers);
	context->PSSetConstantBuffers(0, 1, m_volumetricCB.GetAddressOf());

	// 5. フルスクリーン描画
	context->Draw(3, 0);

	// ブレンドステートの解除
	context->OMSetBlendState(nullptr, blendFactor, 0xFFFFFFFF);
}

void HorrorRenderPipeline::RenderDreadPostProcessPass(ID3D11DeviceContext* context,
	const DreadCBData& dreadData,
	ID3D11RenderTargetView* backBufferRTV)
{
	// 定数バッファの更新
	context->UpdateSubresource(m_dreadCB.Get(), 0, nullptr, &dreadData, 0, 0);

	// バックバッファを書き込み先にセット
	context->OMSetRenderTargets(1, &backBufferRTV, nullptr);

	// テクスチャ(シーン描画結果)とサンプラーのバインド
	context->PSSetShaderResources(0, 1, m_sceneColorSRV.GetAddressOf());
	context->PSSetSamplers(0, 1, m_linearSampler.GetAddressOf());
	context->PSSetConstantBuffers(0, 1, m_dreadCB.GetAddressOf());

	// 画面全体を覆うフルスクリーンクワッド（全画面三角形）の描画呼び出し
	// (※画面全体描画用VS/PSをアクティブにしてDrawを実行)
	context->Draw(3, 0);
}

// 1x1の単色テクスチャSRVを作成するヘルパー関数
ComPtr<ID3D11ShaderResourceView> CreateDummyTexture(ID3D11Device* device, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	uint32_t pixel = (a << 24) | (b << 16) | (g << 8) | r;

	D3D11_TEXTURE2D_DESC desc = {};
	desc.Width = 1;
	desc.Height = 1;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DEFAULT;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

	D3D11_SUBRESOURCE_DATA initData = {};
	initData.pSysMem = &pixel;
	initData.SysMemPitch = sizeof(uint32_t);

	ComPtr<ID3D11Texture2D> tex;
	device->CreateTexture2D(&desc, &initData, tex.GetAddressOf());

	D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
	srvDesc.Format = desc.Format;
	srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Texture2D.MipLevels = 1;

	ComPtr<ID3D11ShaderResourceView> srv;
	device->CreateShaderResourceView(tex.Get(), &srvDesc, srv.GetAddressOf());

	return srv;
}