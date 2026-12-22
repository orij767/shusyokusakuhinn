#ifndef __SCENE_VISUAL_H__
#define __SCENE_VISUAL_H__

#include "SceneBase.hpp"
#include <DirectXMath.h>

class SceneVisual : public SceneBase
{
public:
	void Init();
	void Uninit();
	void Update(float tick);
	void Draw();
	void DrawImGui();
private:
	void DrawWorld();     // 画面の描画本体(影の深度マップを作る時も、同じ関数を光の向きで呼ぶ)
	void DrawDust(const DirectX::XMFLOAT3& cam, const DirectX::XMFLOAT4* flash, const DirectX::XMFLOAT4* extra);   // ほこり(GPU パーティクル)
	// --- 処理の重さ ---
	bool  m_culling = true;          // 画面(光)の外のものを描かない
	bool  m_useGS = true;            // ジオメトリシェーダー(巣の3層を1回で描く / ほこり)
	float m_dustAmount = 0.6f;       // ほこりの量(0..1)
	float m_dustBright = 1.0f;       // ほこりの明るさ
	int   m_culledCount = 0, m_mainDraws = 0, m_shadowDraws = 0;
	// --- エンディング(地上。SceneVisualEnding.cpp) ---
	void DrawEndingWorld(const DirectX::XMFLOAT4X4* camMat, const DirectX::XMFLOAT4* frustum);
	void CalcSunShadow();
	float m_endSun = 1.0f;           // 太陽の強さ
	float m_endSky = 1.0f;           // 空の明るさ(影の中の明るさ)
	float m_endSkyTex = 1.0f;        // 空の絵の明るさ
	float m_endShadowSize = 70.0f;   // 太陽の影を計算する広さ[m]
	void CalcFlash(const DirectX::XMFLOAT3& cam, const DirectX::XMFLOAT3& look, DirectX::XMFLOAT3& fpos, DirectX::XMFLOAT3& fdir) const;
	// --- 影(シャドウマップ) ---
	static constexpr int kShadowSize = 2048;
	int  m_pass = 0;                 // 0 = 画面, 1 = 懐中電灯の深度マップ, 2 = 非常灯の深度マップ
	bool m_shadowMaps = true;        // 影を使う
	bool m_flashShadows = true;      // 懐中電灯の影
	bool m_lampShadows = true;       // 非常灯の影(自分の体の影も床・壁に落ちる)
	bool m_flashShadowOn = false, m_lampShadowOn = false;
	float m_shadowBias = 0.00006f;   // 影のずれ補正(大きいと影が浮く・小さいと縞模様)
	float m_lampShadowFov = 120.0f;  // 非常灯の影を計算する広さ[度]
	DirectX::XMFLOAT4X4 m_passView = {}, m_passProj = {};      // DrawWorld に渡す(転置済み)
	DirectX::XMFLOAT4X4 m_flashView = {}, m_flashProj = {}, m_lampView = {}, m_lampProj = {};
	DirectX::XMFLOAT4X4 m_flashVP = {}, m_lampVP = {};          // シェーダーへ(転置済み)
	float m_time;
	// --- ライティングの調整値(ImGui「Lighting」) ---
	float m_diffuseMul = 0.035f;     // 環境の太陽光(見えない怖さのため、ほぼ真っ暗)
	float m_ambientMul = 0.05f;
	float m_flashPower = 2.7f;       // 懐中電灯の強さ
	float m_flashInner = 16.0f;      // 内側の角度[度]
	float m_flashOuter = 40.0f;      // 外側の角度[度]
	float m_flashSide = 0.28f;       // 手の位置: 右へ[m]
	float m_flashDown = 0.50f;       // 手の位置: 下へ[m](腰だめ)
	float m_flashFwd = 0.25f;        // 手の位置: 前へ[m]
	float m_flashAimDist = 12.0f;    // 画面中央のこの距離の先へ向ける
	float m_flashRange = 24.0f;      // 届く距離[m]
	float m_closeRadius = 6.5f;      // プレイヤーのまわりの明かりの半径
	float m_closeInt = 0.04f;        // 同・強さ(足元がやっと分かる程度)
	float m_rimStr = 0.25f;          // リムライトの強さ
	float m_lampPower = 0.6f;        // 天井の非常灯の強さ(弱く、まわりだけぼんやり)
	float m_lampRangeMul = 0.7f;     // 天井の非常灯の届く距離(倍率。小さいほど灯りの間が暗い)
	float m_firePower = 1.9f;        // ろうそく・ランタンの火の強さ
	float m_fireShadowFov = 140.0f;  // 火の影を計算する広さ[度]
	float m_lampAngle = 75.0f;       // 非常灯のスポットの外側の角度[度]
	float m_shadowStr = 0.0f;        // 人影(足元の丸い影)の濃さ(本物の影を使うので最初は0)
	float m_shadowRadius = 0.42f;    // 人影の半径[m]
	float m_shadowSoft = 0.06f;      // 人影のふちのぼかし(0=くっきり)
	// --- 水 ---
	float m_waterAlpha = 0.93f;
	float m_waterRipple = 0.8f;
	float m_waterLit = 0.9f;
};

#endif
