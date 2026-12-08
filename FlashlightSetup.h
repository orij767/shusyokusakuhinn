#pragma once
#include <DirectXMath.h>
using namespace DirectX;

// ============================================================================
// FlashlightSetup.h
// FlashlightLighting.hlsl の FlashlightCB(register b2) とレイアウトを
// 一致させるC++側の構造体。16バイトアラインメントに注意すること。
// ============================================================================
struct FlashlightCBData
{
	XMFLOAT4X4 lightViewProj;   // シャドウパスと共通のView*Proj
	XMFLOAT3   lightPos;
	float      lightRange;
	XMFLOAT3   lightDir;
	float      innerCosAngle;   // cosf(XMConvertToRadians(innerAngleDeg))
	XMFLOAT3   lightColor;
	float      outerCosAngle;   // cosf(XMConvertToRadians(outerAngleDeg))
	XMFLOAT3   ambientColor;    // 例: (0.03f, 0.03f, 0.04f) 程度に抑えると暗闇感が出る
	float      dreadFactor;     // EnemyAI::GetPlayerDreadFactor() の戻り値をそのまま渡す
};

// ----------------------------------------------------------------------------
// 導入手順の要点(既存プロジェクトに組み込む際のチェックリスト):
//
// 1. シャドウマップ用のD3D11Texture2D(例: 2048x2048, DXGI_FORMAT_R32_TYPELESS)
//    を作成し、DSV(D24格納用)とSRV(R32_FLOAT)の両方のビューを用意する。
//
// 2. 毎フレーム、以下の2パスで描画する:
//      a) シャドウパス: ShadowMapPass.hlsl を使い、上記DSVへライト視点で
//         シーンを深度のみ描画(RenderTargetはnull、DepthStencilのみ)。
//         ラスタライザはFrontFace culling + DepthBias/SlopeScaledDepthBiasを
//         有効にしてアクネを軽減する。
//      b) メインパス: FlashlightLighting.hlsl を使い、通常のカメラ視点で
//         描画。t1にシャドウマップのSRVをバインドし、s1には
//         D3D11_COMPARISON_LESS_EQUAL を設定した比較サンプラーを使う。
//
// 3. 懐中電灯のView*Proj行列は「プレイヤーカメラの位置・向き」から
//    毎フレーム再計算する(懐中電灯はカメラに追従するため)。
//    Projection側は D3D11 の PerspectiveFovLH で、FOVを
//    outerAngleDeg*2 程度に設定するとコーンの見た目と一致しやすい。
//
// 4. EnemyAI::GetPlayerDreadFactor() の戻り値を dreadFactor に渡すことで、
//    敵が接近するほど懐中電灯がわずかに揺らぐ演出につながる
//    (次のステップのポストプロセスの心拍/ビネットとも連動させると効果的)。
// ----------------------------------------------------------------------------
