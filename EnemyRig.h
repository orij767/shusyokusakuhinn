#pragma once
// EnemyRig.h : 敵モデル(Akai + Idle/Walk/Run)の読み込み・アニメ選択・描画 と、遊びやすさ調整のImGui
#include "Model.h"
#include "Shader.h"
#include "StealthCore.h"
#include "GameUI.h"
#include "imgui/imgui.h"
#include "AudioManager.h"
#include "SpiderModels.h"
#include <DirectXMath.h>
#include <cmath>

namespace EnemyRig
{
	struct Params
	{
		float scale = 1.0f;       // モデルの大きさ倍率(Akai は 0.01 縮尺込みで約1.7m想定)
		float yawOffsetDeg = 0;   // モデルの正面が +Z でない時の補正(180 で反転)
		float yOffset = 0.0f;
		float animSpeed = 1.0f;   // 30fps 基準の再生速度
		float lit = 0.6f;         // 敵の明るさ(環境光側)
		bool  showMarker = false; // 位置確認用(未使用なら無視)
		float bossScale = 1.9f;   // ラスボスは同じモデルを大きくして使う(別モデルを入れたらここを調整)
		float bossLit = 0.75f;
		bool  arachne = false;    // アラクネのモデルを読み込めた(この時は手続き型の背中の脚を描かない)
	};
	inline Params& P() { static Params p; return p; }
	inline float& Clock() { static float t = 0; return t; }

	// SceneRoot::Init から1回。読み込めなかったら false(その場合は仮モデルのまま)
	inline bool Load(Model* m)
	{
		if (!m) return false;
		// ラスボス: アラクネ(Assets/Model/arachne/)。高さ約3m・メートル・正面+Z に整えてある。無ければ Akai を大きくして使う
		const char* ar = "Assets/Model/arachne/arachne.fbx";
		if (SpiderModels::FileExists(ar) && SpiderModels::FileExists("Assets/Model/arachne/arachne_Run.fbx")
			&& m->Load(ar, 1.0f, true, false))
		{
			m->LoadAnimation("Assets/Model/arachne/arachne_Idle.fbx", "Idle", true);
			m->LoadAnimation("Assets/Model/arachne/arachne_Walk.fbx", "Walk", true);
			m->LoadAnimation("Assets/Model/arachne/arachne_Run.fbx",  "Run",  true);
			P().arachne = true; P().bossScale = 2.0f;   // 高さ約6m(研究室と脱出通路の天井は8m)
			 P().yawOffsetDeg = 0.0f; P().bossLit = 0.9f;
			return true;
		}
		m->Load("Assets/Model/Akai/Akai.fbx", 0.01f, true, false);   // simple=false:アニメ用にノード構造を残す
		m->LoadAnimation("Assets/Model/Akai/Akai_Idle.fbx", "Idle", true);
		m->LoadAnimation("Assets/Model/Akai/Akai_Walk.fbx", "Walk", true);
		m->LoadAnimation("Assets/Model/Akai/Akai_Run.fbx",  "Run",  true);
		return true;
	}

	inline const char* BossClip(const BossData& b)
	{
		switch (b.phase)
		{
		case BossPhase::Intro:
		case BossPhase::TelegraphThread:
		case BossPhase::TelegraphGrab:
		case BossPhase::StrikeGrab:
		case BossPhase::FireThread: return "Idle";   // 攻撃中は立ち止まって見える(予告が読める)
		default:                    return "Run";
		}
	}

	// ラスボスの描画(通常の敵と同じモデルを大きくして使う。両者は同時には出ない)
	inline void DrawBoss(Model* m, Shader* vsSkin, Shader* ps, const DirectX::XMFLOAT4X4& view, const DirectX::XMFLOAT4X4& proj,
	                     DirectX::XMFLOAT4* light, DirectX::XMFLOAT4* flash, DirectX::XMFLOAT4* extra, float dt)
	{
		GameData& G = Game();
		const BossData& B = G.boss;
		if (!m || !vsSkin || !ps || !B.active) return;
		Params& p = P();
		Clock() += dt * 30.0f * p.animSpeed;
		m->UpdateAnimation(G.state == GameState::Devoured ? "Idle" : BossClip(B), (int)Clock());
		DirectX::XMFLOAT4X4 mat[3];
		mat[1] = view; mat[2] = proj;
		DirectX::XMMATRIX w = DirectX::XMMatrixScaling(p.bossScale, p.bossScale, p.bossScale)
			* DirectX::XMMatrixRotationY(B.body.yaw + DirectX::XMConvertToRadians(p.yawOffsetDeg))
			* DirectX::XMMatrixTranslation(B.body.x, p.yOffset + B.dropY, B.body.z);
		DirectX::XMStoreFloat4x4(&mat[0], DirectX::XMMatrixTranspose(w));
		mat[0] = mat[0] * m->GetScaleBaseMatrix();
		vsSkin->WriteBuffer(0, mat);
		ps->WriteBuffer(0, light);
		ps->WriteBuffer(1, flash);
		ps->WriteBuffer(2, extra);
		m->SetVertexShader(vsSkin);
		m->SetPixelShader(ps);
		m->Draw();
	}

	inline void DrawUI()
	{
		GameData& G = Game();
		Params& p = P();
		GameUI::PanelFont panelFont;
		if (!ImGui::Begin(JP("敵・バランス"))) { ImGui::End(); return; }
		ImGui::SeparatorText(JP("プリセット"));
		if (ImGui::Button(JP("かんたん")))   ApplyDifficulty(0);
		ImGui::SameLine();
		if (ImGui::Button(JP("ふつう"))) ApplyDifficulty(1);
		ImGui::SameLine();
		if (ImGui::Button(JP("むずかしい")))   ApplyDifficulty(2);
		ImGui::SeparatorText(JP("敵"));
		ImGui::SliderFloat(JP("敵の速さ倍率"), &G.enemySpeedMul, 0.5f, 1.5f);
		ImGui::SliderFloat(JP("発見の速さ倍率"), &G.awareMul, 0.3f, 2.0f);
		ImGui::SeparatorText(JP("モデル(ボス)"));
		ImGui::DragFloat(JP("大きさ"), &p.scale, 0.01f, 0.1f, 5.0f);
		ImGui::DragFloat(JP("向きの補正(度)"), &p.yawOffsetDeg, 1.0f, -180.0f, 180.0f);
		ImGui::DragFloat(JP("高さの補正"), &p.yOffset, 0.01f, -2.0f, 2.0f);
		ImGui::SliderFloat(JP("アニメ速度"), &p.animSpeed, 0.2f, 2.0f);
		ImGui::SliderFloat(JP("明るさ"), &p.lit, 0.1f, 2.0f);
		ImGui::DragFloat(JP("ボスの大きさ"), &p.bossScale, 0.01f, 0.5f, 6.0f);
		ImGui::SliderFloat(JP("ボスの明るさ"), &p.bossLit, 0.1f, 2.0f);
		ImGui::TextUnformatted(p.arachne ? JP("ボス: アラクネのモデル") : JP("ボス: Akai(アラクネのモデルが見つからない)"));
		ImGui::SeparatorText(JP("クモのモデル"));
		{
			SpiderModels::Params& sm = SpiderModels::P();
			ImGui::Checkbox(JP("FBXモデルで描く(オフで手続き型)"), &sm.useModels);
			const char* names[2] = { JP("頭蓋骨クモ(トンネル・下水道)"), JP("牙のクモ(地下施設)") };
			for (int k = 0; k < 2; ++k)
			{
				ImGui::PushID(k);
				SpiderModels::KindParams& kp = sm.k[k];
				ImGui::TextUnformatted(names[k]); ImGui::SameLine();
				ImGui::TextUnformatted(SpiderModels::Slot(k) ? JP("[読み込み済み]") : JP("[未読み込み]"));
				ImGui::DragFloat(JP("大きさ"), &kp.scale, 0.01f, 0.2f, 3.0f);
				ImGui::DragFloat(JP("向き(度)"), &kp.yawDeg, 1.0f, -180.0f, 180.0f);
				ImGui::DragFloat(JP("高さ補正"), &kp.yOff, 0.005f, -1.0f, 1.0f);
				ImGui::SliderFloat(JP("明るさ##k"), &kp.lit, 0.1f, 2.0f);
				ImGui::SliderFloat(JP("アニメ速さ(1=足が滑らない)"), &kp.animMul, 0.3f, 2.0f);
				ImGui::Checkbox(JP("目を光らせる"), &kp.eyes); ImGui::SameLine();
				ImGui::DragFloat3(JP("目の位置"), &kp.eye.x, 0.002f);
				ImGui::PopID();
			}
		}
		ImGui::SeparatorText(JP("音量"));
		ImGui::SliderFloat(JP("BGM音量"), &AudioSystem::BgmVolume(), 0.0f, 1.0f);
		ImGui::SliderFloat(JP("SE音量"), &AudioSystem::SeVolume(), 0.0f, 1.0f);
		ImGui::End();
	}
}
