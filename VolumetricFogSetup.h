#pragma once
#include <DirectXMath.h>
using namespace DirectX;

// ============================================================================
// VolumetricFogSetup.h
// VolumetricFog.hlsl の VolumetricCB(register b0) と一致させるC++側構造体
// ============================================================================
struct VolumetricCBData
{
	XMFLOAT4X4 invViewProj;
	XMFLOAT4X4 lightViewProj;   // Flashlight/ShadowMapPassと共通のものを使い回す
	XMFLOAT3   cameraPos;
	float      maxDistance;     // g_LightRangeと同程度で良い
	XMFLOAT3   lightPos;
	float      lightRange;
	XMFLOAT3   lightDir;
	float      innerCosAngle;
	XMFLOAT3   lightColor;
	float      outerCosAngle;
	int        stepCount;       // 16~32程度。多いほど滑らかだが重くなる
	float      density;         // 0.05~0.2あたりから調整
	float      dreadFactor;     // EnemyAI::GetPlayerDreadFactor()
	float      time;
};

// ----------------------------------------------------------------------------
// 導入手順:
//
// 1. このパスは「シーン描画」と「懐中電灯のシャドウマップ生成」の後、
//    かつ DreadPostProcess の前に実行する。
//    パイプライン順序: ShadowMapPass -> シーン本描画(深度も出力)
//                     -> VolumetricFog(加算合成) -> DreadPostProcess
//
// 2. シーンの深度バッファはSRVとしてバインドできる形式
//    (DXGI_FORMAT_R32_FLOAT等)で確保しておく必要がある。
//    通常のD24_UNORM_S8深度バッファはそのままSRVにできないため、
//    R24G8_TYPELESSで作成し、DSVとSRVを別途生成するのが定石。
//
// 3. BlendStateは加算合成(SrcBlend=ONE, DestBlend=ONE)に設定して、
//    このパスの出力をシーンカラーに重ねる。
//
// 4. stepCountは16~32程度から開始し、フレームレートを見ながら調整する。
//    さらに軽量化したい場合は、このパスをハーフ解像度のレンダーターゲットに
//    描画してからバイリニアでアップサンプリングする方法が定番。
//
// 5. g_DreadFactorでフォグ密度を上げる演出は、Chase中に「視界そのものが
//    悪くなっていく」圧迫感を出す狙い。上げすぎると逆に見えづらくなり
//    プレイアビリティを損なうため、density*1.6倍程度を上限の目安にする。
// ----------------------------------------------------------------------------
