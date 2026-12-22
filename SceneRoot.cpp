#include <Windows.h>
#include <string>
#include <vector>
#include <algorithm>
#include <cmath>
#include "LevelLayout.h"
#include "SceneRoot.h"
#include <stdio.h>
#include "CameraDCC.h"
#include "MoveLight.h"
#include "Model.h"
#include "Texture.h"
#include "Input.h"
#include "Geometory.h"
#include "SceneVisual.h"
#include "SceneBlank.h"
#include "EnemyObject.h"
#include "DebugLog.h"
#include "StealthCore.h"
#include "EnemyRig.h"

#define STR(var) #var

//--- 定数定義
enum SceneKind
{
	//SCENE_BLANK,		// 空きシーン
	SCENE_VISUAL,		// 01_シェーダー入門
	//SCENE_ANIMATION,	// ワンスキンアニメーションサンプル
	SCENE_MAX			// 終端
};

/// <summary>
/// シーン切り替え
/// デバッグ出力の実装がダサいがC++だとenumの名前を
/// 文字列として取得するのが手間なので今回はこのまま
/// </summary>
void SceneRoot::ChangeScene()
{
	switch (m_index)
	{
	default:
	//case SCENE_BLANK:
		//AddSubScene<SceneBlank>();
		//m_sceneName = "SCENE_BLANK";
		//break;
	case SCENE_VISUAL:
		AddSubScene<SceneVisual>();
		m_sceneName = "SCENE_VISUAL";
		break;
	/*case SCENE_ANIMATION:
		AddSubScene<SceneAnimation>();
		sceneName = "SCENE_HIT";
		break;*/
	}
	DebugLog::log(DebugLog::INFO_LOG,"SceneName = " + m_sceneName);
	m_isChangeScene = true;
}


//--- 構造体
// @brief シーン情報保存
struct ViewSetting
{
	DirectX::XMFLOAT3 camPos;
	DirectX::XMFLOAT3 camLook;
	DirectX::XMFLOAT3 camUp;
	float lightRadXZ;
	float lightRadY;
	float lightH;
	float lightSV;
	int index;
};
const char* SettingFileName = "Assets/setting.dat";
namespace
{
		const float kMouseSens = 0.002f;
		float g_yaw = 0.0f, g_pitch = 0.0f;
		bool  g_skipMouse = true;
		const float kPadLookSpeed = 2.8f;     // 右スティック全倒しの回転速度(rad/秒)
		bool  g_stUp = false, g_stDown = false, g_stLeft = false, g_stRight = false, g_rtHeld = false;
		int   g_lastStage = -1;

		void SetCursorLock(bool lock)
		{
			LevelData& L = Level();
			if (L.cursorLock == lock) return;
			L.cursorLock = lock;
			ShowCursor(lock ? FALSE : TRUE);
			g_skipMouse = true;
		}
		void ResetView()
		{
			g_yaw = Level().startYawDeg * 3.14159265f / 180.0f;
			g_pitch = 0.0f;
		}
		void UpdateWalk(CameraBase* cam, float tick)
		{
			LevelData& L = Level();
			GameData& G = Game();

			if (IsKeyTrigger(VK_ESCAPE)) SetCursorLock(!L.cursorLock);   // ImGuiを触るとき用
			if (IsKeyTrigger('M') || PadTrigger(PAD_BACK)) G.showMap = !G.showMap;
			if (IsKeyTrigger('R') || PadTrigger(PAD_START))
			{
				if (G.state == GameState::GameClear && G.stateTimer > Ending::kClearAt + 2.0f) { StartFlow(); ResetView(); }   // タイトルへ
				else if (G.state == GameState::Devoured && G.stateTimer > kDevourRetryAt) { StartStage(L.stage); ResetView(); }         // やり直し
			}

			// マウス視点(プレイ中のみ反映)
			HWND hWnd = GetActiveWindow();
			if (L.cursorLock && hWnd)
			{
				RECT rc; GetWindowRect(hWnd, &rc);
				const int cx = (rc.left + rc.right) / 2, cy = (rc.top + rc.bottom) / 2;
				POINT p; GetCursorPos(&p);
				if (!g_skipMouse && G.state == GameState::Playing && G.reading < 0)
				{
					g_yaw += (p.x - cx) * kMouseSens;
					g_pitch += (p.y - cy) * kMouseSens;
				}
				g_skipMouse = false;
				SetCursorPos(cx, cy);
			}
			// コントローラー右スティックで視点(プレイ中のみ)。カーブをつけて微調整しやすく
			float padLX = 0, padLY = 0, padRX = 0, padRY = 0;
			PadLeftStick(padLX, padLY);
			PadRightStick(padRX, padRY);
			if (G.state == GameState::Playing && G.reading < 0 && (padRX != 0.0f || padRY != 0.0f))
			{
				auto curve = [](float v) { return v * (0.35f + 0.65f * fabsf(v)); };
				g_yaw += curve(padRX) * kPadLookSpeed * tick;
				g_pitch -= curve(padRY) * kPadLookSpeed * 0.75f * tick;
			}
			if (g_pitch > 1.55f) g_pitch = 1.55f;
			if (g_pitch < -1.55f) g_pitch = -1.55f;

			// 入力 → ゲーム本体
			PlayerInput in; in.yaw = g_yaw;
			// メニュー・物語・エンディング用のキー(押した瞬間)
			// 左スティックも十字キーと同じ「押した瞬間」に変換する
			const bool stUp = padLY > 0.6f, stDown = padLY < -0.6f, stLeft = padLX < -0.6f, stRight = padLX > 0.6f;
			const bool stUpT = stUp && !g_stUp, stDownT = stDown && !g_stDown, stLeftT = stLeft && !g_stLeft, stRightT = stRight && !g_stRight;
			g_stUp = stUp; g_stDown = stDown; g_stLeft = stLeft; g_stRight = stRight;
			in.menuUp = IsKeyTrigger(VK_UP) || IsKeyTrigger('W') || PadTrigger(PAD_DPAD_UP) || stUpT;
			in.menuDown = IsKeyTrigger(VK_DOWN) || IsKeyTrigger('S') || PadTrigger(PAD_DPAD_DOWN) || stDownT;
			in.menuLeft = IsKeyTrigger(VK_LEFT) || IsKeyTrigger('A') || PadTrigger(PAD_DPAD_LEFT) || stLeftT;
			in.menuRight = IsKeyTrigger(VK_RIGHT) || IsKeyTrigger('D') || PadTrigger(PAD_DPAD_RIGHT) || stRightT;
			in.menuOk = IsKeyTrigger(VK_RETURN) || IsKeyTrigger(VK_SPACE) || PadTrigger(PAD_A) || PadTrigger(PAD_START);
			in.interactTap = IsKeyTrigger('E') || PadTrigger(PAD_X);     // メモを読む・閉じる / 会話を送る
			in.menuBack = IsKeyTrigger(VK_BACK) || PadTrigger(PAD_B);
			if (G.state == GameState::Playing)
			{
				if (IsKeyPress('W')) in.forward += 1.0f;
				if (IsKeyPress('S')) in.forward -= 1.0f;
				if (IsKeyPress('D')) in.strafe += 1.0f;
				if (IsKeyPress('A')) in.strafe -= 1.0f;
				// コントローラー: 左スティック=移動(傾きで歩き/走りの速さは変えず方向のみ)
				in.forward += padLY;
				in.strafe += padLX;
				if (in.forward > 1.0f) in.forward = 1.0f; if (in.forward < -1.0f) in.forward = -1.0f;
				if (in.strafe > 1.0f) in.strafe = 1.0f; if (in.strafe < -1.0f) in.strafe = -1.0f;
				in.run = IsKeyPress(VK_SHIFT) || PadPress(PAD_LB) || PadPress(PAD_L3);
				in.crouch = IsKeyPress(VK_CONTROL) || IsKeyPress('C') || PadPress(PAD_B) || PadLeftTrigger() > 0.5f;
				in.flashToggle = IsKeyTrigger('F') || PadTrigger(PAD_Y) || PadTrigger(PAD_RB);
				in.dodge = IsKeyTrigger(VK_SPACE) || PadTrigger(PAD_A) || (PadRightTrigger() > 0.6f && !g_rtHeld);   // ボス戦の横っ飛び
				in.interact = IsKeyPress('E') || PadPress(PAD_X);            // クモの巣を切る(長押し)
			}
			g_rtHeld = PadRightTrigger() > 0.6f;
			G.bossVisualH = (EnemyRig::P().arachne ? 3.0f : 1.7f) * EnemyRig::P().bossScale;   // ムービーのカメラ用
			UpdateGame(tick, in);
			StealthImpl::UpdateSpiderSounds(G, Level(), tick);       // クモの足音(近いほど大きく)
			// 被弾・捕食のときコントローラーを振動させる
			{
				float vib = G.p.hurtT > 0.0f ? 0.8f : 0.0f;
				if (G.state == GameState::Devoured) vib = (G.stateTimer < kDevourFadeStart ? 0.2f : 0.0f) + G.shake * 0.8f;   // 鼓動のように弱く、噛まれる時に強く
				else if (G.state == GameState::Cinematic) vib = G.shake * 0.7f;
				PadVibrate(vib, vib * 0.6f);
			}
			if (L.stage != g_lastStage) { g_lastStage = L.stage; ResetView(); }   // ステージが変わったら向きを戻す

			// カメラ
			const PlayerState& P = G.p;
			DirectX::XMFLOAT3 pos = { P.x, P.eye, P.z };
			float yaw = g_yaw, pitch = g_pitch;
			if (G.shake > 0.0f)                           // ボスの着地などの揺れ
			{
				pos.x += sinf(G.time * 61.0f) * 0.05f * G.shake;
				pos.y += cosf(G.time * 53.0f) * 0.05f * G.shake;
			}
			const float cp = cosf(pitch), sp = sinf(pitch);
			DirectX::XMFLOAT3 look = { pos.x + sinf(yaw) * cp, pos.y - sp, pos.z + cosf(yaw) * cp };
			DirectX::XMFLOAT3 up = { 0.0f, 1.0f, 0.0f };
			if (G.cam.on)          // ムービー・捕食: ゲーム側が決めたカメラを使う(傾き roll つき)
			{
				const float k = (G.state == GameState::Devoured) ? 0.07f : 0.05f;
				const float sx = (G.shake > 0.0f) ? sinf(G.time * 61.0f) * k * G.shake : 0.0f;
				const float sy = (G.shake > 0.0f) ? cosf(G.time * 53.0f) * k * G.shake : 0.0f;
				pos = { G.cam.px + sx, G.cam.py + sy, G.cam.pz };
				look = { G.cam.lx + sx, G.cam.ly + sy, G.cam.lz };
				DirectX::XMVECTOR f = DirectX::XMVector3Normalize(DirectX::XMVectorSet(look.x - pos.x, look.y - pos.y, look.z - pos.z, 0.0f));
				DirectX::XMVECTOR r = DirectX::XMVector3Cross(DirectX::XMVectorSet(0, 1, 0, 0), f);
				if (DirectX::XMVectorGetX(DirectX::XMVector3LengthSq(r)) > 1e-6f)
				{
					r = DirectX::XMVector3Normalize(r);
					DirectX::XMVECTOR u = DirectX::XMVector3Cross(f, r);
					DirectX::XMVECTOR ur = DirectX::XMVectorAdd(DirectX::XMVectorScale(u, cosf(G.cam.roll)), DirectX::XMVectorScale(r, sinf(G.cam.roll)));
					DirectX::XMStoreFloat3(&up, ur);
				}
			}
			cam->SetPos(pos);
			cam->SetLook(look);
			cam->SetUp(up);
		}

		// 音のフック(いまはログに出すだけ)。自作の再生処理ができたら、ここを差し替える
		void DbgSe(const char* n) { DebugLog::log(DebugLog::INFO_LOG, std::string("SE: ") + n); }
		void DbgBgm(const char* n) { DebugLog::log(DebugLog::INFO_LOG, std::string("BGM: ") + n); }
		void DbgStop() { DebugLog::log(DebugLog::INFO_LOG, "BGM: stop"); }
}
void SceneRoot::Init()
{
	// 保存データの読み込み
	ViewSetting setting =
	{
		DirectX::XMFLOAT3(0.0f, 1.0f, -5.0f),
		DirectX::XMFLOAT3(0.0f, 1.0f, 0.0f),
		DirectX::XMFLOAT3(0.0f, 1.0f, 0.0f),
		0.0f, DirectX::XM_PIDIV4,
		0.0f, 1.0f,
		SCENE_VISUAL
	};
	FILE* fp;
	fopen_s(&fp, SettingFileName, "rb");
	if (fp)
	{
		fread(&setting, sizeof(ViewSetting), 1, fp);
		fclose(fp);
	}

	// カメラの作成
	CameraBase* pCamera = CreateObj<CameraDCC>("Camera");
	pCamera->SetPos(setting.camPos);
	pCamera->SetLook(setting.camLook);
	pCamera->SetUp(setting.camUp);

	// ライトの作成
	MoveLight* pLight = CreateObj<MoveLight>("Light");
	pLight->SetRot(setting.lightRadXZ, setting.lightRadY);
	pLight->SetHSV(setting.lightH, setting.lightSV);
	pLight->UpdateParam();


	// モデルの読み込み
	CreateObj<Model>("Model");
	GetObj<Model>("Model")->Load("Assets/Model/spot/spot.fbx", 1.0f, true);
	
	// モデルの読み込み
	CreateObj<Model>("Rock2");
	GetObj<Model>("Rock2")->Load("Assets/Model/Rock-Set/Rock_2/Rock_2.fbx", 0.005f, true, true);

	// アニメーション用モデル読み込み 重いので見たいとき以外はコメントアウト
	/*Model* pAnimModel = CreateObj<Model>("Akai");
	if (pAnimModel->Load("Assets/Model/Akai/Akai.fbx", 0.01f, true))
	{
		pAnimModel->LoadAnimation("Assets/Model/Akai/Akai_Run.fbx", "Run", true);
		pAnimModel->LoadAnimation("Assets/Model/Akai/Akai_Idle.fbx", "Idle", true);
		pAnimModel->LoadAnimation("Assets/Model/Akai/Akai_Walk.fbx", "Walk", true);
	}*/
	/*
	auto enemy = CreateObj<EnemyObject>("Enemy");
	if (enemy)
	{
		enemy->Init();
	}
	*/
	
		// --- 全ステージの部品を読み込む(種類ごとに1回。スケールは1.0固定) ---

		std::vector<std::string> loaded;
		for (int s = 0; s < StageCount(); ++s)
		{
			BuildStage(s);
			for (const LevelPiece& p : Level().pieces)
			{
				if (std::find(loaded.begin(), loaded.end(), p.model) != loaded.end()) continue;
				loaded.push_back(p.model);
				Model* m = CreateObj<Model>(("L_" + p.model).c_str());
				// water_* は gltf ではなく Assets/Model/water/<名前>.obj(平面1枚)
				const bool isWater = p.model.compare(0, 6, "water_") == 0;
				const bool isFill = p.model.compare(0, 5, "fill_") == 0;   // すき間ふさぎの板: Assets/Model/fill/<名前>.obj(gltf と同じ座標)
				const std::string path = isWater ? "Assets/Model/water/" + p.model + ".obj" : (isFill ? "Assets/Model/fill/" + p.model + ".obj" : "gltf/gltf/" + p.model + ".gltf");
				if (!m->Load(path.c_str(), 1.0f, true, true))
					DebugLog::log(DebugLog::INFO_LOG, "Level model load failed: " + path);
			}
		}

		// --- クモ・クモの巣のモデル(小さなOBJ): Assets/Model/spider/*.obj, Assets/Model/web/web.obj ---
		{
			const char* spiderParts[] = { "skull", "sock", "eye", "abd", "seg", "joint", "egg", "cocoon", "note", "desk", "bed", "shelf", "chair", "papers", "cabinet", "eggface", "eggskull", "shadowdisc" };
			for (const char* n : spiderParts)
			{
				Model* m = CreateObj<Model>((std::string("SP_") + n).c_str());
				const std::string path = std::string("Assets/Model/spider/sp_") + n + ".obj";
				if (!m->Load(path.c_str(), 1.0f, false, true)) DebugLog::log(DebugLog::INFO_LOG, "Spider model load failed: " + path);   // 左手系で作ってあるので flip しない
			}
			Model* web = CreateObj<Model>("WebQuad");
			if (!web->Load("Assets/Model/web/web.obj", 1.0f, false, true)) DebugLog::log(DebugLog::INFO_LOG, "Web model load failed");
		}

		Audio().playSe = DbgSe; Audio().playBgm = DbgBgm; Audio().stopBgm = DbgStop;
		StartFlow();                       // タイトル → 明るさ → 難易度 → 物語 → 1面
		ResetView();
		ShowCursor(FALSE);   // 一人称はマウスを隠して固定(ESCで解除)
		// シーンの作成
		m_index = setting.index;
		ChangeScene();
		EnemyRig::Load(CreateObj<Model>("Enemy"));
		SpiderModels::Load(CreateObj<Model>("SK_Skull"), CreateObj<Model>("SK_Fang"));   // 頭蓋骨クモの FBX(無ければ手続き型)
		{	// 回想の絵に使う画像(Blender で FBX から描いた白黒の姿)
			const char* fb[GameUI::FB_COUNT] = { "fb_walk_a", "fb_walk_b", "fb_stand", "fb_pull", "fb_arachne_front", "fb_arachne_side", "fb_girl", "fb_girl_side",
				"fb_she_front", "fb_she_back", "fb_she_side", "fb_fam_front", "fb_fam_back", "fb_fam_side", "fb_ar_front", "fb_ar_side", "bg_village", "bg_shrine",
				"fb_man_front", "fb_man_back", "fb_man_side",
				"fb_young_front", "fb_young_back", "fb_young_side", "fb_old_front", "fb_old_back", "fb_old_side", "fb_res_front", "fb_res_side",
				"fb_words_jp0", "fb_words_jp1", "fb_words_en0", "fb_words_en1", "fb_young_walk", "fb_young_talk", "fb_res_walk", "fb_res_talk" };
			for (int i = 0; i < GameUI::FB_COUNT; ++i)
			{
				const std::string path = std::string("Assets/Texture/flashback/") + fb[i] + ".png";
				if (!SpiderModels::FileExists(path)) continue;
				Texture* tex = CreateObj<Texture>((std::string("FB_") + fb[i]).c_str());
				if (SUCCEEDED(tex->Create(path.c_str())) && tex->GetResource() && tex->GetHeight() > 0)
					GameUI::SetFlashbackImage(i, (ImTextureID)(intptr_t)tex->GetResource(), (float)tex->GetWidth() / (float)tex->GetHeight());
			}
		}
		{	// プロローグの警備員: 警官のモデル(Assets/Model/police。Idle / Talk / Walk)。無ければ Akai を借りる
			Model* guard = CreateObj<Model>("Guard");
			if (SpiderModels::FileExists("Assets/Model/police/police.fbx") && guard->Load("Assets/Model/police/police.fbx", 1.0f, true, false))
			{
				guard->LoadAnimation("Assets/Model/police/police_Idle.fbx", "Idle", true);
				guard->LoadAnimation("Assets/Model/police/police_Talk.fbx", "Talk", true);
				guard->LoadAnimation("Assets/Model/police/police_Walk.fbx", "Walk", true);
			}
			else if (SpiderModels::FileExists("Assets/Model/Akai/Akai.fbx") && guard->Load("Assets/Model/Akai/Akai.fbx", 0.01f, true, false))
			{
				guard->LoadAnimation("Assets/Model/Akai/Akai_Idle.fbx", "Idle", true);
				guard->LoadAnimation("Assets/Model/Akai/Akai_Idle.fbx", "Talk", true);     // Akai には話す動きが無いので、立ち姿で代用
				guard->LoadAnimation("Assets/Model/Akai/Akai_Walk.fbx", "Walk", true);
			}
		}
		{	// 隠れ場所の火(ろうそく・ランタン): Assets/Model/fire(Tools/make_fire_props.py で作る)
			const char* fp[] = { "candle_wax", "candle_dish", "candle_wick", "flame", "lantern_frame", "lantern_glass" };
			for (const char* n : fp)
			{
				const std::string path = std::string("Assets/Model/fire/") + n + ".obj";
				if (!SpiderModels::FileExists(path)) continue;
				CreateObj<Model>((std::string("FP_") + n).c_str())->Load(path.c_str(), 1.0f, false, true);
			}
		}
		{	// エンディング(地上)の素材: Assets/Model/surface(Tools/make_surface.py で作る)
			const char* sf[][2] = { { "SF_sky", "sky" }, { "SF_sky_dusk", "sky_dusk" }, { "SF_ground", "ground" }, { "SF_road", "road" }, { "SF_path", "path" }, { "SF_portal", "portal" }, { "SF_portal_dark", "portal_dark" },
				{ "SF_rubble", "rubble_face" }, { "SF_rock0", "rock_0" }, { "SF_rock1", "rock_1" }, { "SF_rock2", "rock_2" }, { "SF_trunk", "tree_trunk" },
				{ "SF_leaves", "tree_leaves" }, { "SF_round", "tree_round" }, { "SF_box", "box" }, { "SF_car_lower", "car_lower" }, { "SF_car_upper", "car_upper" },
				{ "SF_car_glass", "car_glass" } };
			for (auto& d : sf)
			{
				const std::string path = std::string("Assets/Model/surface/") + d[1] + ".obj";
				if (!SpiderModels::FileExists(path)) continue;
				Model* m = CreateObj<Model>(d[0]);
				if (!m->Load(path.c_str(), 1.0f, false, true)) DebugLog::log(DebugLog::INFO_LOG, "Surface model load failed: " + path);
			}
			// 主人公(Assets/Model/hero = male_explorer。Idle / Talk / Walk)。無ければ Akai、それも無ければ警官の姿を借りる
			if (SpiderModels::FileExists("Assets/Model/hero/hero.fbx"))
			{
				Model* hero = CreateObj<Model>("Hero");
				if (hero->Load("Assets/Model/hero/hero.fbx", 1.0f, true, false))
				{
					hero->LoadAnimation("Assets/Model/hero/hero_Idle.fbx", "Idle", true);
					hero->LoadAnimation("Assets/Model/hero/hero_Talk.fbx", "Talk", true);
					hero->LoadAnimation("Assets/Model/hero/hero_Walk.fbx", "Walk", true);
				}
			}
			else if (SpiderModels::FileExists("Assets/Model/Akai/Akai.fbx"))
			{
				Model* hero = CreateObj<Model>("Hero");
				if (hero->Load("Assets/Model/Akai/Akai.fbx", 0.01f, true, false))
				{
					hero->LoadAnimation("Assets/Model/Akai/Akai_Idle.fbx", "Idle", true);
					hero->LoadAnimation("Assets/Model/Akai/Akai_Walk.fbx", "Walk", true);
				}
			}
		}
		AudioSystem::Init();
}
void SceneRoot::Uninit()
{
	AudioSystem::Shutdown();
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	MoveLight* pLight = GetObj<MoveLight>("Light");
	ViewSetting setting =
	{
		pCamera->GetPos(),
		pCamera->GetLook(),
		pCamera->GetUp(),
		pLight->GetRotXZ(), pLight->GetRotY(),
		pLight->GetH(), pLight->GetSV(),
		m_index
	};
	FILE* fp;
	fopen_s(&fp, SettingFileName, "wb");
	if (fp)
	{
		fwrite(&setting, sizeof(ViewSetting), 1, fp);
		fclose(fp);
	}
}
void SceneRoot::Update(float tick)
{
	AudioSystem::Update(tick);
	m_isChangeScene = false;
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	LightBase* pLight = GetObj<LightBase>("Light");
	LevelData& L = Level();

	if (IsKeyTrigger(VK_TAB)) { L.walkMode = !L.walkMode; SetCursorLock(L.walkMode); }   // 歩行 ⇔ 自由カメラ

	if (pCamera)
	{
		if (L.walkMode) UpdateWalk(pCamera, tick);
		else            pCamera->Update();
	}
	if (pLight) pLight->Update();

	if (!L.walkMode && IsKeyTrigger('R') && pCamera)
	{
		pCamera->SetPos(DirectX::XMFLOAT3(0.0f, 1.7f, -5.0f));
		pCamera->SetLook(DirectX::XMFLOAT3(0.0f, 1.7f, 0.0f));
		pCamera->SetUp(DirectX::XMFLOAT3(0.0f, 1.0f, 0.0f));
	}
}
void SceneRoot::Draw()
{
	Model* pPlane = GetObj<Model>("ModelPlane");   // ← CreateObj ではなく GetObj
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	LightBase* pLight = GetObj<LightBase>("Light");

	DirectX::XMFLOAT4X4 fmat;
	DirectX::XMStoreFloat4x4(&fmat, DirectX::XMMatrixIdentity());
	Geometory::SetWorld(fmat);
	Geometory::SetView(pCamera->GetView());
	Geometory::SetProjection(pCamera->GetProj());

	if (!Level().walkMode)
	{
		// 網掛け描画
		const int GridSize = 10;
		Geometory::SetColor(DirectX::XMFLOAT4(0.3f, 0.3f, 0.3f, 1.0f));
		for (int i = 1; i <= GridSize; ++i)
		{
			float g = (float)i;
			Geometory::AddLine(DirectX::XMFLOAT3(g, 0.0f, -GridSize), DirectX::XMFLOAT3(g, 0.0f, GridSize));
			Geometory::AddLine(DirectX::XMFLOAT3(-g, 0.0f, -GridSize), DirectX::XMFLOAT3(-g, 0.0f, GridSize));
			Geometory::AddLine(DirectX::XMFLOAT3(-GridSize, 0.0f, g), DirectX::XMFLOAT3(GridSize, 0.0f, g));
			Geometory::AddLine(DirectX::XMFLOAT3(-GridSize, 0.0f, -g), DirectX::XMFLOAT3(GridSize, 0.0f, -g));
		}
		// 軸描画
		Geometory::SetColor(DirectX::XMFLOAT4(1.0f, 0.0f, 0.0f, 1.0f));
		Geometory::AddLine(DirectX::XMFLOAT3(-GridSize, 0.0f, 0.0f), DirectX::XMFLOAT3(GridSize, 0.0f, 0.0f));
		Geometory::SetColor(DirectX::XMFLOAT4(0.0f, 1.0f, 0.0f, 1.0f));
		Geometory::AddLine(DirectX::XMFLOAT3(0.0f, -GridSize, 0.0f), DirectX::XMFLOAT3(0.0f, GridSize, 0.0f));
		Geometory::SetColor(DirectX::XMFLOAT4(0.0f, 0.0f, 1.0f, 1.0f));
		Geometory::AddLine(DirectX::XMFLOAT3(0.0f, 0.0f, -GridSize), DirectX::XMFLOAT3(0.0f, 0.0f, GridSize));

		Geometory::DrawLines();
	}

	// --- ここから追加: Planeの描画に必要な材料をそろえる ---
	if (pPlane)
	{
		Shader* pVS = GetObj<Shader>("VS_Level");
		Shader* pPS = GetObj<Shader>("PS_TexLit");

		DirectX::XMFLOAT3 lightDir = pLight->GetDirection();
		DirectX::XMFLOAT4 light[] = {
			pLight->GetDiffuse(),
			pLight->GetAmbient(),
			{lightDir.x, lightDir.y, lightDir.z, 0.0f}
		};

		DirectX::XMFLOAT4X4 mat[3];
		mat[1] = pCamera->GetView();
		mat[2] = pCamera->GetProj();
		DirectX::XMStoreFloat4x4(&mat[0], DirectX::XMMatrixTranspose(DirectX::XMMatrixIdentity()));
		mat[0] = mat[0] * pPlane->GetScaleBaseMatrix();

		pVS->WriteBuffer(0, mat);
		pVS->WriteBuffer(1, light);
		pPS->WriteBuffer(0, light);

		pPlane->SetVertexShader(pVS);
		pPlane->SetPixelShader(pPS);
		pPlane->Draw();
	}

	// オブジェクト描画
	pCamera->Draw();
	pLight->Draw();
}

bool SceneRoot::isSceneChange()
{
	return m_isChangeScene;
}

std::string SceneRoot::GetSceneName()
{
	return m_sceneName;
}
