#pragma once
// ============================================================================
// StealthCore.h ― ステルスゲームの中身(プレイヤー・敵AI・ゲーム進行)。ヘッダのみ・DirectX非依存
// ============================================================================
#include "LevelLayout.h"
#include "EndingScene.h"
#include <cmath>
#include <vector>
#include <queue>
#include <algorithm>
#include <string>

// ---------------------------------------------------------------------------
// 音のフック: 自作のBGM/SE再生処理をここにつなぐ(未設定なら何も鳴らさない)
//   BGM名: stage.bgm / stage.bgmChase(敵が追ってくる間)    SE名は下の PlaySe 呼び出し一覧を参照
// ---------------------------------------------------------------------------
struct AudioHooks
{
	void (*playBgm)(const char* name) = nullptr;   // ループ再生。同じ名前なら何もしない実装を推奨
	void (*stopBgm)()                 = nullptr;
	void (*playSe)(const char* name)  = nullptr;   // ワンショット
	void (*setLoop)(const char* channel, const char* clip, float vol, float rate) = nullptr;   // 鳴らし続ける音(音量・速さを毎フレーム指定)
};
inline AudioHooks& Audio() { static AudioHooks a; return a; }
inline void PlaySe(const char* n)  { if (Audio().playSe  && n && n[0]) Audio().playSe(n); }
inline void PlayBgm(const char* n) { if (Audio().playBgm && n && n[0]) Audio().playBgm(n); }
inline void StopBgm()              { if (Audio().stopBgm) Audio().stopBgm(); }
inline void SetLoop(const char* ch, const char* clip, float vol, float rate = 1.0f) { if (Audio().setLoop) Audio().setLoop(ch, clip, vol, rate); }

enum class GameState { Title, Brightness, Difficulty, Story, Playing, Devoured, StageClear, GameClear, Cinematic };   // Cinematic = ムービー(操作できない)   // GameClear = 脱出エンディング
enum class EnemyMode { Inactive, Patrol, Investigate, Chase, Search };

struct PlayerInput
{
	float forward = 0, strafe = 0;      // -1..1 (W/S, A/D)
	bool  run = false, crouch = false;  // Shift / Ctrl(押している間)
	bool  flashToggle = false;          // F を押した瞬間
	bool  dodge = false;                // Space を押した瞬間(横っ飛びの回避)
	bool  interact = false;             // E を押している間(クモの巣を切る)
	bool  interactTap = false;          // E を押した瞬間(メモを読む・閉じる)
	bool  menuUp = false, menuDown = false, menuLeft = false, menuRight = false, menuOk = false, menuBack = false;   // メニュー用(押した瞬間)
	float yaw = 0;                      // 向き(ラジアン) forward=(sin yaw, cos yaw)
};

struct PlayerState
{
	float x = 0, z = 0, eye = 1.8f, yaw = 0;     // yaw: 向き(マップ表示用)
	bool  crouching = false, flashlight = false, moving = false;
	float noiseRadius = 0.0f;           // いま敵に聞こえる距離
	float stepAccum = 0.0f;
	// --- ボス戦用 ---
	int   hp = 3, maxHp = 3;            // 糸に当たると減る(0で捕食)
	float slowT = 0.0f;                 // 糸に絡まって遅くなっている残り時間
	float dodgeCd = 0.0f;               // 回避のクールタイム
	float dashT = 0.0f, dashX = 0.0f, dashZ = 0.0f;   // 回避中の残り時間と向き
	float invuln = 0.0f;                // 無敵の残り時間(回避の最初の一瞬)
	float hurtT = 0.0f;                 // 被弾の画面演出
	float webT = 0.0f;                  // クモの巣に触れて遅くなっている残り時間
	bool  inWeb = false;
};

// ---------------------------------------------------------------------------
// ナビグリッド(敵が歩ける場所だけを0.5m格子にしてA*で経路探索)
// ---------------------------------------------------------------------------
struct NavGrid
{
	static constexpr float kCell = 0.5f;
	float minX = 0, minZ = 0; int w = 0, h = 0;
	std::vector<char> ok;

	static bool EnemyCan(const std::vector<WalkRect>& walk, float x, float z)
	{
		for (const WalkRect& r : walk)
			if (!r.enemyBlocked && x >= r.x0 && x <= r.x1 && z >= r.z0 && z <= r.z1) return true;
		return false;
	}
	void Build(const std::vector<WalkRect>& walk)
	{
		float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
		for (const WalkRect& r : walk) { x0 = (std::min)(x0, r.x0); z0 = (std::min)(z0, r.z0); x1 = (std::max)(x1, r.x1); z1 = (std::max)(z1, r.z1); }
		minX = x0 - 1.0f; minZ = z0 - 1.0f;
		w = (int)((x1 - x0 + 2.0f) / kCell) + 1; h = (int)((z1 - z0 + 2.0f) / kCell) + 1;
		ok.assign((size_t)w * h, 0);
		for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i)
			ok[(size_t)j * w + i] = EnemyCan(walk, minX + (i + 0.5f) * kCell, minZ + (j + 0.5f) * kCell) ? 1 : 0;
	}
	bool Ok(int i, int j) const { return i >= 0 && j >= 0 && i < w && j < h && ok[(size_t)j * w + i]; }
	void ToCell(float x, float z, int& i, int& j) const { i = (int)std::floor((x - minX) / kCell); j = (int)std::floor((z - minZ) / kCell); }
	Vec2f ToWorld(int i, int j) const { return { minX + (i + 0.5f) * kCell, minZ + (j + 0.5f) * kCell }; }

	// 点(x,z)に最も近い歩けるセル
	bool Nearest(float x, float z, int& bi, int& bj) const
	{
		float best = 1e18f; bool found = false;
		for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i)
			if (ok[(size_t)j * w + i])
			{
				Vec2f p = ToWorld(i, j);
				float d = (p.x - x) * (p.x - x) + (p.z - z) * (p.z - z);
				if (d < best) { best = d; bi = i; bj = j; found = true; }
			}
		return found;
	}
	bool FindPath(float sx, float sz, float gx, float gz, std::vector<Vec2f>& out) const
	{
		out.clear();
		int si, sj, gi, gj;
		if (!Nearest(sx, sz, si, sj) || !Nearest(gx, gz, gi, gj)) return false;
		const int N = w * h;
		std::vector<float> g(N, 1e18f); std::vector<int> prev(N, -1); std::vector<char> closed(N, 0);
		typedef std::pair<float, int> QI;
		std::priority_queue<QI, std::vector<QI>, std::greater<QI>> q;
		auto idx = [&](int i, int j) { return j * w + i; };
		auto hfn = [&](int i, int j) { float dx = (float)std::abs(i - gi), dz = (float)std::abs(j - gj); return (dx + dz) + (1.4142f - 2.0f) * (std::min)(dx, dz); };
		g[idx(si, sj)] = 0; q.push({ hfn(si, sj), idx(si, sj) });
		while (!q.empty())
		{
			int cur = q.top().second; q.pop();
			if (closed[cur]) continue;
			closed[cur] = 1;
			int ci = cur % w, cj = cur / w;
			if (ci == gi && cj == gj) break;
			for (int dj = -1; dj <= 1; ++dj) for (int di = -1; di <= 1; ++di)
			{
				if (!di && !dj) continue;
				int ni = ci + di, nj = cj + dj;
				if (!Ok(ni, nj)) continue;
				if (di && dj && (!Ok(ci + di, cj) || !Ok(ci, cj + dj))) continue;   // 角抜け禁止
				float c = (di && dj) ? 1.4142f : 1.0f;
				int ni2 = idx(ni, nj);
				if (g[cur] + c < g[ni2]) { g[ni2] = g[cur] + c; prev[ni2] = cur; q.push({ g[ni2] + hfn(ni, nj), ni2 }); }
			}
		}
		if (prev[idx(gi, gj)] < 0 && !(si == gi && sj == gj)) return false;
		std::vector<int> rev;
		for (int c = idx(gi, gj); c >= 0; c = prev[c]) rev.push_back(c);
		for (int k = (int)rev.size() - 1; k >= 0; --k) out.push_back(ToWorld(rev[k] % w, rev[k] / w));
		return true;
	}
};

struct EnemyData
{
	bool active = false;
	EnemyMode mode = EnemyMode::Inactive;
	float x = 0, z = 0, yaw = 0;
	float awareness = 0;                 // 0..1 (1で発見)
	float timer = 0, lostTimer = 0, unreachTimer = 0, repath = 0;
	float lastX = 0, lastZ = 0;
	int   patrolIdx = 0, patrolDir = -1;
	std::vector<Vec2f> path; size_t pathIdx = 0;
	bool  seesPlayer = false;
	float distToPlayer = 99.0f;
	// --- クモ: 壁・天井に上る ---
	int   variant = 0;                   // 見た目(0:通常 1:白い個体)
	float speedMul = 1.0f;               // 個体差
	int   surf = 0;                      // 0:床 1:壁を上っている 2:天井 3:壁を下りている 4:落下中
	float surfT = 0.0f;                  // いまの状態に入ってからの時間
	float side = 1.0f;                   // 上る壁の側(+1:右 -1:左 ※進行方向から見て)
	float wallDist = 1.5f;               // 壁までの横の距離(上る時の寄り)
	float ceilH = 3.6f;                  // 天井の高さ
	float climbCool = 3.0f;              // 次に上るまでの待ち時間
	float ceilTimer = 0.0f;              // 巡回中に天井を歩く残り時間
	bool  hang = false;                  // 天井で待ち伏せ中(動かない)
	float gait = 0.0f;                   // 歩く脚のアニメ位相
	float sndX = 1e9f, sndZ = 1e9f;      // 足音用: 前のフレームの位置(動いた速さを出す)
	float landed = 0.0f;                 // 着地してからの時間(着地の瞬間の演出用)
	// --- 天井の高さに合わせた上り下り / 吊るされた頭蓋骨 / すれ違い ---
	float climbDur = 1.0f;               // 壁を上る・下りる時間(天井が高いほど長い)
	float dropDur = 0.45f;               // 落ちる時間
	float anchorY = 0.0f;                // 糸の根元の高さ(0なら ceilH)
	bool  dormant = false;               // 頭蓋骨だけが糸で吊られている(まだ動かない)
	bool  hallWake = false;              // 大水路のムービーで目覚めた(脚が伸びて、走ってくる)
	float wake = 0.0f;                   // 目覚め 0..1(体と脚がのびてくる)
	float hangY = 4.0f;                  // 吊られている頭蓋骨の高さ
	float rear = 0.0f;                   // 食べる時に体を起こす 0..1
	float stuckT = 0.0f, stuckX = 0.0f, stuckZ = 0.0f;   // 詰まり検出
	float ghostT = 0.0f;                 // この間は他のクモとの押し合いをしない(すれ違いの最後の手段)
	float crowdT = 0.0f;                 // 他のクモと重なり続けている時間
	int   id = 0;                        // 識別番号(すれ違いの優先順位)
	// --- 壁を歩く(surf 5) / 水にもぐる(surf 6:水から出る 7:もぐる 8:水中) / 大きさ ---
	float wallS = 0.0f, wallGoal = 0.0f; // 壁の上の高さ(0:床 .. 1:天井)。目標へ向かって斜めに歩く
	bool  wallFast = false;              // 壁から飛び降りる
	float wallRetarget = 0.0f, wallTimer = 0.0f, wallGoalT = 0.0f;
	float subT = 0.0f;                   // 水中を進む残り時間
	float scale = 1.0f;                  // 体の大きさ(地下施設の大型個体は 1.3)
};
// クモの姿勢(描画用): 位置 y と、進行方向まわりの回転 roll(天井では 180 度)、壁へ寄る横ずれ
struct SpiderPose { float x, y, z, roll, yaw; float s; float pitch = 0.0f; };
inline SpiderPose GetSpiderPose(const EnemyData& e, float bodyH)
{
	float s = 0.0f;
	auto sm = [](float t) { t = t < 0 ? 0 : (t > 1 ? 1 : t); return t * t * (3.0f - 2.0f * t); };
	switch (e.surf)
	{
	case 1: s = sm(e.surfT / e.climbDur); break;
	case 2: s = 1.0f; break;
	case 3: s = 1.0f - sm(e.surfT / e.climbDur); break;
	case 4: { float t = e.surfT / e.dropDur; t = t > 1 ? 1 : t; s = 1.0f - t * t; break; }
	case 5: s = sm(e.wallS); break;
	default: break;
	}
	SpiderPose p;
	const float lat = (e.surf == 1 || e.surf == 3 || e.surf == 5) ? e.side * e.wallDist * std::sin(3.14159265f * s) : 0.0f;
	p.x = e.x + std::cos(e.yaw) * lat; p.z = e.z - std::sin(e.yaw) * lat;
	p.y = bodyH + (e.ceilH - 2.0f * bodyH) * s;
	p.roll = e.side * 3.14159265f * s;
	p.yaw = e.yaw; p.s = s;
	if (e.surf == 6) { const float k = sm(e.surfT / 1.4f); p.y -= (1.0f - k) * 1.05f * (bodyH / 0.5f); p.pitch = -0.75f * (1.0f - k); }   // 水から這い出る
	if (e.surf == 7) { const float k = sm(e.surfT / 0.9f); p.y -= k * 1.05f * (bodyH / 0.5f); p.pitch = 0.55f * k; }             // 水にもぐる
	if (e.surf == 8) { p.y = -3.0f; }                                                                                              // 水中(見えない)
	return p;
}

// ---------------------------------------------------------------------------
// ラスボス(地下施設の研究室で出現)。糸攻撃と掴み攻撃を、予告の後に出してくる
//   糸 : 予告(赤い帯が床に出る) → 発射。帯の上にいると当たる(HP-1・しばらく遅くなる)
//   掴み: 予告(床の半面が赤くなる) → 一撃。赤い側にいると捕まる(即ゲームオーバー)
//   よけ方: 左右に動く(A/D)か、Space で横っ飛び(一瞬無敵)
// ---------------------------------------------------------------------------
enum class BossPhase { Intro, Chase, TelegraphThread, FireThread, TelegraphGrab, StrikeGrab, Recover };
struct BossData
{
	bool active = false;
	EnemyData body;                          // 位置・向き・経路(通常の敵と同じ移動処理を使う)
	BossPhase phase = BossPhase::Intro;
	float t = 0.0f;                          // いまの状態に入ってからの時間
	float cd = 2.0f;                         // 次の攻撃までの待ち時間
	float teleDur = 1.0f;                    // 予告の長さ(UI表示用)
	int   pattern = 0;                       // 糸のパターン(0:左+中央 1:中央+右 2:左+右)
	int   side = 1;                          // 掴みの側(+1:右 -1:左) ※プレイヤーから見て
	float ax = 0, az = 0, dx = 0, dz = 1;    // 攻撃の基準(ボスの位置と向き。予告の終盤で固定)
	bool  hit = false;                       // この攻撃で当たり判定を済ませたか
	int   dodged = 0, hits = 0;              // 戦績(デバッグ表示用)
	float lanes[2] = { 0, 0 }; int laneN = 0;   // 糸の帯の中心(基準線からの横位置)
	float dropY = 0.0f;                      // 天井から降りてくる高さ(描画用。0 で着地)
	float ceilY = 3.9f;
	bool  landedFx = false;                  // 着地の演出を出したか
};

// カメラを演出側から指定する(捕食・ムービー)。pitch はラジアン(正で下向き)
struct CamOverride { bool on = false; float px = 0, py = 1.7f, pz = 0, lx = 0, ly = 1.7f, lz = 1, roll = 0; };
struct CineData { int type = 0; float t = 0, dur = 0; bool skippable = true; int step = 0; int phase = 0; float t2 = 0; float yaw0 = 0; float t2b = 0; };
constexpr float kTitleLoopSec = 30.0f;     // タイトル背景: トンネルを進む映像の1周(秒)
constexpr float kTitleReadySec = 6.5f;     // タイトル: 文字が出そろうまで(秒)
constexpr int kPrologueLines = 12;          // プロローグの会話の行数(文章は GameUI.h の PrologueLine)
constexpr int kNoteCount = 15;              // メモの数(文章は NoteTexts.h)
constexpr int kFlashbackPanels = 15;        // 回想の場面の数(所長の日記を読んだあと)

// 捕食演出の時間割(秒)。UI と同じ値を使う
constexpr float kDevourBite1 = 6.0f, kDevourBite2 = 7.3f, kDevourBite3 = 8.4f;
constexpr float kDevourFadeStart = 9.0f, kDevourFadeEnd = 10.8f, kDevourTextAt = 11.2f, kDevourRetryAt = 12.6f;

struct GameData
{
	GameState state = GameState::Title;
	float stateTimer = 0, time = 0;
	PlayerState p;
	std::vector<EnemyData> enemies;     // 敵(クモ)。ステージごとに数が決まっている
	std::vector<float> spawnT;           // 出現定義ごとの待ち時間 / 負の値=出現済み
	std::vector<char>  spawnOn;          // 出現のきっかけ(トリガーに入った)を満たしたか
	NavGrid     nav;
	std::vector<char> seen;              // 各歩行矩形を探索済みか(マップ表示用)
	std::string curBgm;
	bool showMap = false;
	float titleCamT = 0.0f;              // タイトル背景の映像の時間
	float devourX = 0, devourZ = 0;      // 捕食された時の敵の位置
	int   devourIdx = -1;                // 食べた敵の番号(ボスなら -1)
	int   devourBites = 0;               // 食べる演出で噛みついた回数
	float devourStartDist = 1.3f;
	CamOverride cam;                     // ムービー・捕食の時のカメラ
	CineData cine;                       // いまのムービー
	EnemyData cineSpider;                // 冒頭ムービーで通り過ぎるクモ(演出用)
	bool  introSeen[3] = { false, false, false };
	bool  hallWoken = false;
	bool  bossCineSeen = false;
	bool  prologueSeen = false;
	float guardX = 0, guardZ = 0, guardYaw = 0; bool guardWalk = false;   // プロローグの警備員
	float fade = 0.0f;                   // ムービーの暗転(0..1)
	int   noteNear = -1;                 // 近くにあるメモ(L.notes の番号)
	int   reading = -1;                  // 読んでいるメモの id(-1 で読んでいない)
	unsigned notesRead = 0;              // 読んだメモ(id ごとのビット)
	int   monoNote = -1;                 // メモを閉じたあとの主人公のひとこと(メモの id)
	float monoT = 0.0f;
	float bossVisualH = 4.8f;            // ボスの見た目の高さ(描画側が毎フレーム入れる。ムービーのカメラが使う)
	std::vector<EnemyData> cineSwarm;    // ボス登場ムービーで巣からあふれ出る小さな頭蓋骨クモ

	// --- 調整値(ImGuiで変更) ---
	float sightDist  = 10.0f;            // 通常の視認距離
	float sightAngleCos = 0.5f;          // 視野(cos): 0.5=±60度
	float hearWalk = 4.5f, hearRun = 9.0f, hearCrouch = 1.2f;   // 足音が届く距離
	float catchDist  = 1.3f;             // 捕まる距離
	// --- ボス戦の調整値 ---
	float bossBase = 4.2f;               // ボスの基本の速さ(プレイヤーの走り 4.5 より少し遅い)
	float bossKeep = 9.0f;               // これより離れるとボスは加速して追いつく
	float bossCatch = 2.3f;              // 触れて捕まる距離(ボスが大きいので少し遠め)
	float threadTele = 1.15f, grabTele = 1.0f;   // 予告の長さ[秒]
	float atkCdMin = 1.6f, atkCdMax = 2.8f;       // 攻撃の間隔[秒]
	float aimLockThread = 0.45f, aimLockGrab = 0.40f;   // 予告のこの割合までは狙いが追従し、以降は固定(残りの時間でよける)
	float laneHalf = 0.85f;              // 糸の帯の半幅
	float dodgeSpeed = 9.0f, dodgeTime = 0.28f, dodgeCool = 0.9f;
	BossData boss;
	// --- クモ(壁・天井・巣)の調整値 ---
	float ceilSpeedMul = 1.1f;           // 天井を走る時の速さ(追跡の速さに対する倍率)
	float dropDist = 4.5f;               // 天井から落ちてくる距離
	float hangDist = 3.6f;               // 待ち伏せが落ちてくる距離
	float climbChance = 0.35f;           // 巡回中に天井へ上る確率(1回の判定あたり)
	float wallChance = 0.40f;            // 巡回中に壁を斜めに歩く確率(上る判定のうち)
	float diveChance = 0.30f;            // 下水道: 巡回中に水へもぐる確率
	float crouchNear = 0.6f;             // 天井のクモ: しゃがんでいれば、この距離より遠くでは気づかれない
	float webSlow = 0.5f;                // クモの巣に触れている間の速さ倍率
	float webCutTime = 1.6f;             // 巣を切るのにかかる時間[秒]
	float webCutNoise = 7.0f;            // 切っている間の物音の届く距離
	// --- 画面・進行 ---
	float brightness = 1.0f;             // 明るさ設定(タイトルで調整)
	int   difficulty = 1;                // 0:Easy 1:Normal 2:Hard
	int   menuIdx = 0;                   // メニューの選択
	int   storyPage = 0; float storyT = 0.0f;
	int   maxHpCfg = 3;
	// --- 毎フレームの集計(UI用) ---
	float maxAware = 0.0f; bool anyChase = false; float nearestDist = 99.0f;
	int   webNear = -1;                  // 切れる巣が近くにあるか(インデックス)
	float shake = 0.0f;                  // 画面の揺れ
	float sewerSeT = 4.0f;               // 下水道: 次に水滴・配管・ネズミの音を鳴らすまで(秒)
	float enemySpeedMul = 1.0f;          // 敵の速度倍率(全ステージ共通)
	float awareMul = 1.0f;               // 発見されるまでの速さの倍率
	bool  godMode = false;
	float walkSpeed = 2.5f, runSpeed = 4.5f, crouchSpeed = 1.3f;
};
inline GameData& Game() { static GameData g; return g; }

// ---------------------------------------------------------------------------
inline void StartStage(int stage);       // 下で定義(冒頭のムービーの終わりで呼ぶ)
namespace StealthImpl
{
	inline bool InAny(float x, float z, bool crouching)           // プレイヤーが立てる場所か
	{
		for (const WalkRect& r : Level().walk)
			if ((!r.needCrouch || crouching) && x >= r.x0 && x <= r.x1 && z >= r.z0 && z <= r.z1) return true;
		return false;
	}
	inline bool InCrouchZone(float x, float z)
	{
		for (const WalkRect& r : Level().walk)
			if (r.needCrouch && x >= r.x0 && x <= r.x1 && z >= r.z0 && z <= r.z1) return true;
		return false;
	}
	inline bool InBlockedZone(float x, float z)                  // 敵が入れない場所(隠れ場所)
	{
		for (const WalkRect& r : Level().walk)
			if (r.enemyBlocked && x >= r.x0 && x <= r.x1 && z >= r.z0 && z <= r.z1) return true;
		return false;
	}
	inline bool InRect(const WalkRect& r, float x, float z) { return x >= r.x0 && x <= r.x1 && z >= r.z0 && z <= r.z1; }
	inline bool HasLOS(float x0, float z0, float x1, float z1)   // 壁越しは見えない
	{
		float dx = x1 - x0, dz = z1 - z0, d = std::sqrt(dx * dx + dz * dz);
		int n = (int)(d / 0.25f);
		for (int i = 1; i < n; ++i)
		{
			float t = (float)i / n, x = x0 + dx * t, z = z0 + dz * t;
			bool ok = false;
			for (const WalkRect& r : Level().walk) if (InRect(r, x, z)) { ok = true; break; }
			if (!ok) return false;
		}
		return true;
	}
	inline float PointRectDist(const WalkRect& r, float x, float z)
	{
		float dx = (std::max)((std::max)(r.x0 - x, 0.0f), x - r.x1), dz = (std::max)((std::max)(r.z0 - z, 0.0f), z - r.z1);
		return std::sqrt(dx * dx + dz * dz);
	}
	inline void SetBgm(const std::string& n)
	{
		if (Game().curBgm == n) return;
		Game().curBgm = n;
		if (n.empty()) StopBgm(); else PlayBgm(n.c_str());
	}
	// 経路を再計算
	inline void PlanTo(EnemyData& e, float gx, float gz)
	{
		Game().nav.FindPath(e.x, e.z, gx, gz, e.path);
		e.pathIdx = 0;
		if (e.path.size() > 1) e.pathIdx = 1;
	}
	// 経路に沿って移動。終点に着いたら true
	inline bool Follow(EnemyData& e, float speed, float dt)
	{
		if (e.pathIdx >= e.path.size()) return true;
		float remain = speed * dt;
		while (remain > 0.0f && e.pathIdx < e.path.size())
		{
			Vec2f t = e.path[e.pathIdx];
			float dx = t.x - e.x, dz = t.z - e.z, d = std::sqrt(dx * dx + dz * dz);
			if (d < 0.001f) { ++e.pathIdx; continue; }
			float step = (std::min)(remain, d);
			e.x += dx / d * step; e.z += dz / d * step; remain -= step;
			float target = std::atan2(dx, dz), diff = target - e.yaw;
			while (diff >  3.14159f) { diff -= 6.28318f; }
			while (diff < -3.14159f) { diff += 6.28318f; }
			e.yaw += diff * (std::min)(1.0f, dt * 10.0f);
			if (step >= d - 1e-4f) ++e.pathIdx;
		}
		return e.pathIdx >= e.path.size();
	}
	inline void GoPatrol(EnemyData& e)
	{
		LevelData& L = Level();
		if (L.patrol.empty()) return;
		int n = (int)L.patrol.size();
		if (L.patrolLoop) e.patrolIdx = (e.patrolIdx + 1) % n;          // 周回型: 次の点へ(最後は最初へ)
		else
		{
			// 往復型: 端まで来たら折り返す
			int next = e.patrolIdx + e.patrolDir;
			if (next < 0 || next >= n) { e.patrolDir = -e.patrolDir; next = e.patrolIdx + e.patrolDir; }
			e.patrolIdx = (std::max)(0, (std::min)(n - 1, next));
		}
		PlanTo(e, L.patrol[e.patrolIdx].x, L.patrol[e.patrolIdx].z);
		e.mode = EnemyMode::Patrol;
	}
	inline int NearestPatrol(float x, float z)
	{
		LevelData& L = Level(); int best = 0; float bd = 1e18f;
		for (int i = 0; i < (int)L.patrol.size(); ++i)
		{ float d = (L.patrol[i].x - x) * (L.patrol[i].x - x) + (L.patrol[i].z - z) * (L.patrol[i].z - z); if (d < bd) { bd = d; best = i; } }
		return best;
	}
}

// 敵の脅威度 0..1 (距離が近いほど / 追跡中ほど大きい) ― 暗転・心拍の演出に使う
inline float ThreatLevel()
{
	const GameData& G0 = Game();
	if (G0.boss.active)
	{
		float tb = 1.0f - G0.boss.body.distToPlayer / 16.0f;
		tb = tb < 0.0f ? 0.0f : tb;
		return (std::min)(1.0f, 0.5f + tb);          // ボス戦中は常に暗転・心拍を強めに
	}
	float t = 0.0f;
	for (const EnemyData& e : G0.enemies)
	{
		if (!e.active || e.dormant) continue;
		float k = 1.0f - e.distToPlayer / 14.0f;
		if (e.mode == EnemyMode::Chase) k *= 1.5f;
		if (k > t) t = k;
	}
	return t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
}

// ---------------------------------------------------------------------------
// ラスボスの更新
// ---------------------------------------------------------------------------
namespace StealthImpl
{
	inline float Rand01() { static unsigned s = 12345u; s = s * 1664525u + 1013904223u; return (float)((s >> 8) & 0xFFFF) / 65535.0f; }

	// 基準(a, d)から見たプレイヤーの位置: f=前方への距離, l=右方向への距離
	inline void ToAxis(const BossData& B, float px, float pz, float& f, float& l)
	{
		float rx = px - B.ax, rz = pz - B.az;
		f = rx * B.dx + rz * B.dz;
		l = rx * B.dz - rz * B.dx;        // 右=(dz,-dx)
	}
	inline void PatternLanes(BossData& B)
	{
		static const float k = 2.4f;
		switch (B.pattern)
		{
		case 0:  B.lanes[0] = -k; B.lanes[1] = 0.0f; break;    // 左+中央(右へよける)
		case 1:  B.lanes[0] = 0.0f; B.lanes[1] = k; break;     // 中央+右(左へよける)
		default: B.lanes[0] = -k; B.lanes[1] = k; break;       // 左+右(中央にいればよい)
		}
		B.laneN = 2;
	}
	inline void AimAtPlayer(BossData& B, const PlayerState& P)
	{
		B.ax = B.body.x; B.az = B.body.z;
		float dx = P.x - B.ax, dz = P.z - B.az, d = std::sqrt(dx * dx + dz * dz);
		if (d < 0.01f) { dx = std::sin(B.body.yaw); dz = std::cos(B.body.yaw); d = 1.0f; }
		B.dx = dx / d; B.dz = dz / d;
	}
	// プレイヤーの足音: playerwalk.mp3 から切り出した4歩を、同じ音が続かないよう順に変えて鳴らす
	inline const char* StepSe()
	{
		static const char* n[4] = { "se_step_1", "se_step_2", "se_step_3", "se_step_4" };
		static const char* w[4] = { "se_step_sewer_1", "se_step_sewer_2", "se_step_sewer_3", "se_step_sewer_4" };   // 下水道: 水をはねる足音
		static int last = 0;
		int k = (int)(Rand01() * 3.999f);
		if (k == last) k = (k + 1) % 4;
		last = k;
		return (Level().stepSe == "se_step_sewer") ? w[k] : n[k];
	}
	// クモの足音(walk.wav): いちばん近くで動いているクモほど大きく。走ると速く。壁の向こうはこもった小ささに
	//   毎フレーム呼ぶ(SceneRoot から)。ラスボスは同じ音を遅く・大きく鳴らす
	inline void UpdateSpiderSounds(GameData& G, LevelData& L, float dt)
	{
		const bool live = (G.state == GameState::Playing || G.state == GameState::Cinematic) && dt > 0.0f;
		const float lx = G.cam.on ? G.cam.px : G.p.x, lz = G.cam.on ? G.cam.pz : G.p.z;      // 聞く位置
		float vol = 0.0f, rate = 1.0f, bvol = 0.0f, brate = 0.7f;
		auto hear = [&](EnemyData& E, float reach, float& outVol, float& outRate, float baseRate)
			{
				const float mx = E.x - E.sndX, mz = E.z - E.sndZ;
				float sp = (E.sndX > 1e8f) ? 0.0f : std::sqrt(mx * mx + mz * mz) / dt;
				E.sndX = E.x; E.sndZ = E.z;
				if (!live || !E.active || E.dormant || sp > 15.0f || sp < 0.15f) return;
				if (E.surf == 4) return;                                      // 糸で落ちている最中は足音なし
				const float dx = E.x - lx, dz = E.z - lz, d = std::sqrt(dx * dx + dz * dz);
				float nearK = 1.0f - d / reach;
				if (nearK <= 0.0f) return;
				float v = nearK * nearK * std::clamp(sp / 2.0f, 0.35f, 1.0f);
				if (!HasLOS(E.x, E.z, lx, lz)) v *= 0.45f;
				if (v > outVol) { outVol = v; outRate = std::clamp(baseRate * (0.85f + 0.12f * sp), baseRate * 0.9f, baseRate * 1.35f); }
			};
		for (EnemyData& E : G.enemies) hear(E, 16.0f, vol, rate, 1.0f);
		if (G.state == GameState::Cinematic && G.cine.type == 1) hear(G.cineSpider, 22.0f, vol, rate, 1.0f);
		if (G.boss.active) hear(G.boss.body, 26.0f, bvol, brate, 1.0f);
		SetLoop("spider_walk", "se_spider_walk", (std::min)(1.0f, vol), rate);
		SetLoop("boss_walk", "se_boss_walk", (std::min)(1.0f, bvol * 1.2f), brate);     // ボスは低く重い別の足音

		// ステージの環境音(ずっと鳴らす)。回想・タイトル・エンディングでは止める
		const bool flashback = (G.state == GameState::Cinematic && G.cine.type == 5);
		const bool ambOn = dt > 0.0f && !flashback &&
			(G.state == GameState::Playing || G.state == GameState::Cinematic || G.state == GameState::Devoured || G.state == GameState::StageClear);
		const bool surface = (G.state == GameState::GameClear);          // エンディング: 地上の風と鳥の声
		const bool arrival = (G.state == GameState::Cinematic && G.cine.type == 6);   // 冒頭: 夕暮れの風と虫の声
		if (surface) SetLoop("amb", "se_amb_surface", (dt > 0.0f && G.stateTimer < Ending::kClearAt + 6.0f) ? 1.0f : 0.0f);
		else if (arrival) SetLoop("amb", "se_amb_dusk", dt > 0.0f ? 1.0f : 0.0f);
		else SetLoop("amb", L.ambientSe.c_str(), ambOn ? 1.0f : 0.0f);
		// 懐中電灯が点いている間のかすかなジー音
		SetLoop("flash_hum", "se_flashlight_hum", (live && !flashback && G.p.flashlight) ? 0.7f : 0.0f);
		// 下水道ならではの音: 水滴・配管・泡・ネズミを、ときどきどこかで
		if (G.state == GameState::Playing && dt > 0.0f && L.stepSe == "se_step_sewer")
		{
			G.sewerSeT -= dt;
			if (G.sewerSeT <= 0.0f)
			{
				static const char* sw[6] = { "se_sewer_drip_1", "se_sewer_drip_2", "se_sewer_drip_1", "se_sewer_pipe", "se_sewer_gurgle", "se_sewer_rat" };
				PlaySe(sw[(int)(Rand01() * 5.999f)]);
				G.sewerSeT = 4.0f + 7.0f * Rand01();
			}
		}
	}
	inline void Devour(GameData& G, float x, float z, int idx = -1, bool byBoss = false)
	{
		G.state = GameState::Devoured; G.stateTimer = 0; G.devourX = x; G.devourZ = z; G.devourIdx = idx; G.devourBites = 0;
		G.devourStartDist = std::sqrt((x - G.p.x) * (x - G.p.x) + (z - G.p.z) * (z - G.p.z));
		G.cam = CamOverride();
		StopBgm(); G.curBgm.clear();
		PlaySe(byBoss ? "se_boss_attack" : "se_spider_attack");      // 捕まった瞬間: ボス / 頭蓋骨クモ
		PlaySe("se_scream_catch");                                    // 「うわっ」
	}
	inline void StartBoss()
	{
		GameData& G = Game(); LevelData& L = Level();
		BossData& B = G.boss;
		B = BossData();
		B.active = true; B.ceilY = L.bossCeil;
		// 天井の巣の中心(L.hub)から降りてくる。巣が無いステージではプレイヤーの背後 6m
		float bx = G.p.x - std::sin(G.p.yaw) * 6.0f, bz = G.p.z - std::cos(G.p.yaw) * 6.0f;
		if (L.hasHub) { bx = L.hubX; bz = L.hubZ; }
		int ci, cj;
		if (G.nav.Nearest(bx, bz, ci, cj)) { Vec2f w = G.nav.ToWorld(ci, cj); bx = w.x; bz = w.z; }
		B.body.active = true; B.body.x = bx; B.body.z = bz;
		B.body.yaw = std::atan2(G.p.x - bx, G.p.z - bz);
		B.phase = BossPhase::Intro; B.t = 0.0f; B.cd = 1.5f; B.dropY = B.ceilY;
		G.enemies.clear();                          // 通常のクモは消える
		PlaySe("se_boss_appear");
	}
	inline void ApplyThreadHit(GameData& G)
	{
		PlayerState& P = G.p; BossData& B = G.boss;
		if (P.invuln > 0.0f || G.godMode) { ++B.dodged; return; }
		--P.hp; P.slowT = 2.0f; P.hurtT = 0.6f; ++B.hits;
		PlaySe("se_thread_hit");
		if (P.hp <= 0) Devour(G, B.body.x, B.body.z, -1, true);
	}
	inline void UpdateBoss(GameData& G, LevelData& L, float dt)
	{
		BossData& B = G.boss; EnemyData& E = B.body; PlayerState& P = G.p;
		float dx = P.x - E.x, dz = P.z - E.z, dist = std::sqrt(dx * dx + dz * dz);
		E.distToPlayer = dist;
		B.t += dt;
		const float aim = std::atan2(dx, dz);
		auto face = [&](float k) {
			float diff = aim - E.yaw;
			while (diff >  3.14159f) { diff -= 6.28318f; }
			while (diff < -3.14159f) { diff += 6.28318f; }
			E.yaw += diff * (std::min)(1.0f, dt * k);
		};
		auto chase = [&](float mul) {
			E.repath -= dt;
			if (E.repath <= 0.0f) { E.repath = 0.35f; PlanTo(E, P.x, P.z); }
			float v = G.bossBase + (std::max)(-1.0f, (std::min)(2.0f, (dist - G.bossKeep) * 0.5f));
			Follow(E, v * mul * G.enemySpeedMul, dt);
		};
		auto recover = [&]() { B.phase = BossPhase::Recover; B.t = 0.0f; B.cd = G.atkCdMin + (G.atkCdMax - G.atkCdMin) * Rand01(); };

		// 触れたら捕まる
		if (B.phase != BossPhase::Intro && dist < G.bossCatch && !G.godMode && P.invuln <= 0.0f)
		{ Devour(G, E.x, E.z, -1, true); return; }

		switch (B.phase)
		{
		case BossPhase::Intro:                               // 天井から糸を伸ばして降りてくる → 着地 → 咆哮
		{
			const float dropT = 1.1f;
			float k = B.t / dropT; k = k > 1.0f ? 1.0f : k;
			B.dropY = B.ceilY * (1.0f - k * k * (3.0f - 2.0f * k));
			if (B.t >= dropT && !B.landedFx) { B.landedFx = true; G.shake = 0.8f; PlaySe("se_boss_land"); }
			if (B.t >= dropT) face(6.0f);
			if (B.t > 2.3f) { B.phase = BossPhase::Chase; B.t = 0.0f; }
			break;
		}
		case BossPhase::Chase:
			chase(1.0f); face(8.0f);
			B.cd -= dt;
			if (B.cd <= 0.0f && HasLOS(E.x, E.z, P.x, P.z))
			{
				if (dist < 9.0f && Rand01() < 0.55f)
				{
					B.phase = BossPhase::TelegraphGrab; B.t = 0.0f; B.teleDur = G.grabTele; B.hit = false;
					B.side = Rand01() < 0.5f ? -1 : 1;
					AimAtPlayer(B, P);
					PlaySe("se_grab_warn");
				}
				else
				{
					B.phase = BossPhase::TelegraphThread; B.t = 0.0f; B.teleDur = G.threadTele; B.hit = false;
					B.pattern = (int)(Rand01() * 3.0f) % 3; PatternLanes(B);
					AimAtPlayer(B, P);
					PlaySe("se_thread_warn");
				}
			}
			break;
		case BossPhase::TelegraphThread:
			chase(0.35f);
			if (B.t < B.teleDur * G.aimLockThread) AimAtPlayer(B, P);   // 予告の後半は向きを固定(よける時間)
			E.yaw = std::atan2(B.dx, B.dz);
			if (B.t >= B.teleDur) { B.phase = BossPhase::FireThread; B.t = 0.0f; PlaySe("se_thread_fire"); }
			break;
		case BossPhase::FireThread:
			if (!B.hit)
			{
				B.hit = true;
				float f, l; ToAxis(B, P.x, P.z, f, l);
				bool inLane = false;
				for (int i = 0; i < B.laneN; ++i) if (std::fabs(l - B.lanes[i]) < G.laneHalf) inLane = true;
				if (f > 1.0f && f < 45.0f && inLane && HasLOS(B.ax, B.az, P.x, P.z))
				{ ApplyThreadHit(G); if (G.state == GameState::Devoured) return; }
				else ++B.dodged;
			}
			if (B.t >= 0.35f) recover();
			break;
		case BossPhase::TelegraphGrab:
			chase(0.3f);
			if (B.t < B.teleDur * G.aimLockGrab) AimAtPlayer(B, P);
			E.yaw = std::atan2(B.dx, B.dz);
			if (B.t >= B.teleDur) { B.phase = BossPhase::StrikeGrab; B.t = 0.0f; B.hit = false; PlaySe("se_grab_hit"); }
			break;
		case BossPhase::StrikeGrab:
			if (!B.hit)
			{
				B.hit = true;
				float f, l; ToAxis(B, P.x, P.z, f, l);
				float ls = l * (float)B.side;                       // 掴む側を正にした横位置
				bool inZone = (f > 0.5f && f < 9.0f && ls > -0.5f && ls < 4.5f);
				if (inZone && P.invuln <= 0.0f && !G.godMode) { Devour(G, E.x, E.z, -1, true); return; }
				++B.dodged;
			}
			if (B.t >= 0.4f) recover();
			break;
		case BossPhase::Recover:
			chase(0.8f); face(8.0f);
			if (B.t >= 0.5f) { B.phase = BossPhase::Chase; B.t = 0.0f; }
			break;
		}
	}
}

// ---------------------------------------------------------------------------
// クモの巣
// ---------------------------------------------------------------------------
inline WalkRect WebRect(const WebDef& w)
{
	const float d = w.block ? 0.5f : 0.9f;
	WalkRect r;
	if (w.axis == 0) { r.x0 = w.x - w.w * 0.5f; r.x1 = w.x + w.w * 0.5f; r.z0 = w.z - d; r.z1 = w.z + d; }
	else             { r.x0 = w.x - d; r.x1 = w.x + d; r.z0 = w.z - w.w * 0.5f; r.z1 = w.z + w.w * 0.5f; }
	return r;
}
namespace StealthImpl
{
	inline bool WebBlocks(float x, float z)               // 切れていない「通れない巣」の中か
	{
		for (const WebDef& w : Level().webs)
			if (!w.decor && w.block && !w.torn && InRect(WebRect(w), x, z)) return true;
		return false;
	}
	inline bool InSlowWeb(float x, float z)
	{
		for (const WebDef& w : Level().webs)
			if (!w.decor && !w.block && InRect(WebRect(w), x, z)) return true;
		return false;
	}
}

// ---------------------------------------------------------------------------
// 難易度
// ---------------------------------------------------------------------------
inline void ApplyDifficulty(int d)
{
	GameData& G = Game();
	G.difficulty = d;
	switch (d)
	{
	case 0:  G.sightDist = 8;  G.hearWalk = 3.5f; G.hearRun = 8;  G.enemySpeedMul = 0.85f; G.awareMul = 0.7f; G.catchDist = 1.1f;
	         G.maxHpCfg = 4; G.bossBase = 3.8f; G.threadTele = 1.4f; G.grabTele = 1.3f; G.ceilSpeedMul = 1.0f; G.webCutTime = 1.2f; break;
	case 2:  G.sightDist = 13; G.hearWalk = 6;    G.hearRun = 11; G.enemySpeedMul = 1.12f; G.awareMul = 1.3f; G.catchDist = 1.4f;
	         G.maxHpCfg = 2; G.bossBase = 4.5f; G.threadTele = 0.95f; G.grabTele = 0.85f; G.ceilSpeedMul = 1.15f; G.webCutTime = 2.0f; break;
	default: G.sightDist = 10; G.hearWalk = 4.5f; G.hearRun = 9;  G.enemySpeedMul = 1.0f;  G.awareMul = 1.0f; G.catchDist = 1.3f;
	         G.maxHpCfg = 3; G.bossBase = 4.2f; G.threadTele = 1.15f; G.grabTele = 1.0f; G.ceilSpeedMul = 1.1f; G.webCutTime = 1.6f; break;
	}
}

// ---------------------------------------------------------------------------
// ムービー(操作できない演出)と、捕食の演出
// ---------------------------------------------------------------------------
namespace StealthImpl
{
	inline void SetClimbTimes(EnemyData& e);
	inline void Alert(GameData& G, EnemyData& E, const PlayerState& P);
	inline void ChooseWall(EnemyData& e, bool keepSide);
	inline const WalkRect* RectAt(float x, float z, bool allowBlocked);
	inline float Sm(float t) { t = t < 0 ? 0 : (t > 1 ? 1 : t); return t * t * (3.0f - 2.0f * t); }
	inline float WrapPi(float a) { while (a > 3.14159265f) { a -= 6.2831853f; } while (a < -3.14159265f) { a += 6.2831853f; } return a; }
	// 位置 + 向き(yaw) + 上下(pitch: 正で下向き) からカメラの注視点を作る
	inline void SetLook(CamOverride& c, float px, float py, float pz, float yaw, float pitch)
	{
		const float cp = std::cos(pitch);
		c.on = true; c.px = px; c.py = py; c.pz = pz;
		c.lx = px + std::sin(yaw) * cp; c.ly = py - std::sin(pitch); c.lz = pz + std::cos(yaw) * cp;
	}
	// タイトルの背景: 懐中電灯を持って、地下トンネルの本線をゆっくり奥へ進んでいく映像
	//   途中で、隠し部屋の枝のほう(右)をのぞき込む。30秒で1周(継ぎ目は暗転)
	inline void UpdateTitleCam(GameData& G, LevelData& L)
	{
		const float u = std::fmod(G.titleCamT, kTitleLoopSec);
		auto bump = [](float x, float c, float w) { const float d = (x - c) / w; return d * d < 1.0f ? (1.0f - d * d) * (1.0f - d * d) : 0.0f; };
		const float z = -1.5f + 1.45f * u;
		const float x = 0.22f * std::sin(u * 0.37f) - 0.25f * bump(z, 26.0f, 4.0f);
		const float y = 1.55f + 0.022f * std::sin(u * 5.0f);                 // 歩く揺れ(弱く)
		float yaw = 0.16f * std::sin(u * 0.23f + 0.6f);
		yaw += 0.55f * bump(z, 9.5f, 3.2f) + 0.95f * bump(z, 25.5f, 3.6f) + 0.45f * bump(z, 41.5f, 3.0f);   // 右の枝(隠し部屋)をのぞく
		const float pitch = 0.05f + 0.03f * std::sin(u * 0.31f) + 0.10f * bump(z, 17.0f, 3.0f);
		SetLook(G.cam, x, y, z, yaw, pitch);
		G.cam.roll = 0.012f * std::sin(u * 0.8f);
		// 灯り・懐中電灯はプレイヤーの位置で計算するので、カメラに合わせて動かす(ゲーム開始時に StartStage でもとに戻る)
		G.p.x = x; G.p.z = z; G.p.yaw = yaw; G.p.eye = y; G.p.flashlight = true;
		(void)L;
	}
	inline void StartCinematic(GameData& G, int type, float dur, bool skippable)
	{
		G.state = GameState::Cinematic; G.stateTimer = 0.0f;
		G.cine = CineData(); G.cine.type = type; G.cine.dur = dur; G.cine.skippable = skippable;
		G.cam = CamOverride(); G.cam.on = true;
	}
	inline void EndCinematic(GameData& G)
	{
		G.state = GameState::Playing; G.stateTimer = 0.0f;
		G.cam = CamOverride(); G.cineSpider.active = false; G.cine.type = 0; G.cineSwarm.clear();
	}
	// ムービーのカメラを壁から離す(壁の 0.45m 以内に入らないよう、押し戻す)
	inline void SafeCamPos(float& x, float& z, float margin = 0.45f)
	{
		for (int it = 0; it < 3; ++it)
		{
			float px = 0.0f, pz = 0.0f;
			for (int k = 0; k < 8; ++k)
			{
				const float a = 0.785398f * k, dx = std::sin(a), dz = std::cos(a);
				if (!InAny(x + dx * margin, z + dz * margin, false)) { px -= dx; pz -= dz; }
			}
			const float l = std::sqrt(px * px + pz * pz);
			if (l < 1e-4f) break;
			x += px / l * 0.08f; z += pz / l * 0.08f;
		}
	}
	inline float IntroS(const LevelData& L, size_t i) { return i < L.introS.size() ? L.introS[i] : 0.0f; }
	// 冒頭ムービー: 頭蓋骨のクモが、先の通路を通り過ぎていく。通り道の各点に「壁の高さ(0:床 1:天井)」があり、壁を斜めに這い上がることもある
	inline void StartIntro(GameData& G, LevelData& L)
	{
		StartCinematic(G, 1, L.introDur, true);
		EnemyData& S = G.cineSpider; S = EnemyData();
		S.active = true; S.mode = EnemyMode::Patrol; S.pathIdx = 1; S.timer = 0.0f;
		S.variant = L.introVariant; S.scale = (L.introVariant == 2) ? 1.3f : 1.0f;
		S.x = L.introPath[0].x; S.z = L.introPath[0].z;
		S.yaw = std::atan2(L.introPath[1].x - S.x, L.introPath[1].z - S.z);
		{	// カメラは固定なので、画面の外を歩く長い前置きは飛ばす: 画面の端(正面から ±52 度)のすぐ外から歩き出す
			const float cx0 = L.introCamSet ? L.introCamX : L.startX, cz0 = L.introCamSet ? L.introCamZ : L.startZ;
			const float yawS = L.startYawDeg * 3.14159265f / 180.0f, edge = 52.0f * 3.14159265f / 180.0f;
			auto ang = [&](float x, float z) { return std::fabs(WrapPi(std::atan2(x - cx0, z - cz0) - yawS)); };
			if (L.introPath.size() >= 2 && ang(S.x, S.z) > edge && ang(L.introPath[1].x, L.introPath[1].z) <= edge + 0.2f)
			{
				const Vec2f a0 = L.introPath[0], a1 = L.introPath[1];
				float lo = 0.0f, hi = 1.0f;                        // 端に入る位置を二分法で探す
				for (int it = 0; it < 20; ++it)
				{
					const float m = 0.5f * (lo + hi);
					if (ang(a0.x + (a1.x - a0.x) * m, a0.z + (a1.z - a0.z) * m) > edge) lo = m; else hi = m;
				}
				const float m = (std::max)(0.0f, lo - 0.08f);
				S.x = a0.x + (a1.x - a0.x) * m; S.z = a0.z + (a1.z - a0.z) * m;
			}
		}
		S.side = L.introSide; S.wallDist = L.introWallDist;
		const WalkRect* r = RectAt(S.x, S.z, true); S.ceilH = r ? r->ceilH : 3.6f;
		const float yaw = L.startYawDeg * 3.14159265f / 180.0f;
		float cx = L.introCamSet ? L.introCamX : L.startX, cz = L.introCamSet ? L.introCamZ : L.startZ;
		SafeCamPos(cx, cz);
		// カメラは最後まで動かさない。クモが止まる場所(無ければ正面)が画面に入るよう、上下の角度だけ最初に決める
		float pitch = 0.04f;
		if (L.introPauseIdx > 0 && L.introPauseIdx < (int)L.introPath.size())
		{
			const Vec2f pp = L.introPath[L.introPauseIdx];
			const WalkRect* pr = RectAt(pp.x, pp.z, true);
			const float h = 0.3f + IntroS(L, (size_t)L.introPauseIdx) * ((pr ? pr->ceilH : 3.6f) - 0.3f);   // 壁を上っている高さ
			const float dd = (std::max)(1.0f, std::sqrt((pp.x - cx) * (pp.x - cx) + (pp.z - cz) * (pp.z - cz)));
			pitch = std::clamp(-0.55f * std::atan2(h - 1.7f, dd), -0.30f, 0.10f);
		}
		SetLook(G.cam, cx, 1.7f, cz, yaw, pitch);
		G.cine.yaw0 = yaw;
		G.cine.t2 = pitch;
	}
	inline void UpdateCineIntro(GameData& G, LevelData& L, const PlayerInput& in, float dt)
	{
		CineData& C = G.cine; EnemyData& S = G.cineSpider;
		C.t += dt;
		bool finished = false;
		const int n = (int)L.introPath.size();
		if (S.pathIdx < (size_t)n)
		{
			const Vec2f tg = L.introPath[S.pathIdx], pv = L.introPath[S.pathIdx - 1];
			float dx = tg.x - S.x, dz = tg.z - S.z, d = std::sqrt(dx * dx + dz * dz);
			const float segLen = (std::max)(0.01f, std::sqrt((tg.x - pv.x) * (tg.x - pv.x) + (tg.z - pv.z) * (tg.z - pv.z)));
			const float f = 1.0f - d / segLen;
			const float sNow = IntroS(L, S.pathIdx - 1) + (IntroS(L, S.pathIdx) - IntroS(L, S.pathIdx - 1)) * (std::max)(0.0f, (std::min)(1.0f, f));
			S.wallS = sNow;
			S.surf = sNow <= 0.001f ? 0 : (sNow >= 0.999f ? 2 : 5);
			if (d < 0.05f)
			{
				const bool pause = ((int)S.pathIdx == L.introPauseIdx);
				if (pause && S.timer < L.introPauseT)          // 止まって、こちらを見る(床なら向き直る。壁の上では体を向けたまま)
				{
					S.timer += dt;
					if (S.surf == 0)
					{
						const float want = std::atan2(G.cam.px - S.x, G.cam.pz - S.z);
						S.yaw += WrapPi(want - S.yaw) * (std::min)(1.0f, dt * 2.5f);
					}
					if (S.timer < dt * 1.5f) PlaySe("se_enemy_notice");
				}
				else { S.timer = 0.0f; ++S.pathIdx; }
			}
			else
			{
				const float spd = L.introSpeed * (S.surf == 5 ? 0.7f : 1.0f);
				const float step = (std::min)(d, spd * dt);
				S.x += dx / d * step; S.z += dz / d * step;
				if (S.surf == 0) S.yaw += WrapPi(std::atan2(dx, dz) - S.yaw) * (std::min)(1.0f, dt * 6.0f);
				S.gait += dt * 8.0f;
			}
		}
		else { S.timer += dt; if (S.timer > 1.2f) finished = true; }
		{	// 画面から出ていったら(止まる場所を過ぎたあと)、少し間をおいて終える
			const float ang = std::fabs(WrapPi(std::atan2(S.x - G.cam.px, S.z - G.cam.pz) - C.yaw0));
			const bool pastPause = L.introPauseIdx < 0 || (int)S.pathIdx > L.introPauseIdx;
			if (pastPause && ang > 1.0f && C.t > 2.0f) { C.t2b += dt; if (C.t2b > 1.0f) finished = true; }
		}
		// カメラ: 動かさない(固定)。クモのほうが、画面の中に現れて通り過ぎていく
		SetLook(G.cam, G.cam.px, 1.7f, G.cam.pz, C.yaw0, C.t2);
		G.cam.roll = 0.0f;
		if (C.t > 1.0f && C.skippable && in.menuOk) finished = true;
		if (C.t > C.dur) finished = true;
		if (finished) EndCinematic(G);
	}
	// 大水路のムービー: 吊るされていた頭蓋骨が目覚め、糸が切れて襲いかかる
	inline void UpdateCineHall(GameData& G, LevelData& L, float dt)
	{
		CineData& C = G.cine; PlayerState& P = G.p;
		C.t += dt;
		const float t = C.t;
		std::vector<EnemyData*> sleepers;
		for (EnemyData& E : G.enemies) if (E.active && E.dormant) sleepers.push_back(&E);
		float cx = P.x, cy = 3.0f, cz = P.z + 6.0f; int cnt = 0;
		if (!sleepers.empty()) { cx = cy = cz = 0.0f; for (EnemyData* e : sleepers) { cx += e->x; cy += e->hangY; cz += e->z; ++cnt; } cx /= cnt; cy /= cnt; cz /= cnt; }
		else
		{	// 落ちたあと: 追いかけてくるクモたちを見る(落ちている最中は、その高さを追う)
			float sx = 0.0f, sy = 0.0f, sz = 0.0f; int n = 0;
			for (const EnemyData& E : G.enemies)
			{
				if (!E.active || E.dormant || !E.hallWake) continue;
				float y = 0.5f;
				if (E.surf == 4) { const float k = Sm(E.surfT / (std::max)(0.1f, E.dropDur)); y = E.hangY * (1.0f - k) + 0.5f * k; }
				sx += E.x; sy += y; sz += E.z; ++n;
			}
			if (n > 0) { cx = sx / n; cy = sy / n; cz = sz / n; }
			else if (C.step > 0) { cx = G.cam.lx; cy = 3.0f; cz = G.cam.lz; }
		}
		// 見る点はなめらかに動かす(落ちる・走るで急に向きが変わらないように)
		if (C.step == 0) C.t2 = cy;
		{
			const float a = (std::min)(1.0f, dt * 4.0f);
			C.t2 += (cy - C.t2) * a; cy = C.t2;
		}
		// 目覚め(下の順に、少しずつずらして)
		int idx = 0;
		for (EnemyData* e : sleepers)
		{
			e->wake = (std::max)(0.0f, (std::min)(1.0f, (t - 2.2f - 0.3f * idx) / 1.8f));
			e->gait += dt * 3.0f * e->wake;
			if (t >= 4.8f + 0.22f * idx)          // 糸が切れて落ちてくる
			{
				e->dormant = false; e->wake = 1.0f; e->surf = 4; e->surfT = 0.0f; e->hallWake = true;
				e->ceilH = e->hangY + 0.5f; SetClimbTimes(*e);
				Alert(G, *e, P);
				e->climbCool = (e->id % 2 == 0) ? 0.0f : 8.0f;            // 半分は壁を上って天井を走る
				PlaySe("se_spider_drop"); PlaySe("se_enemy_notice");
				G.shake = (std::max)(G.shake, 0.5f);
			}
			++idx;
		}
		// 落ちている最中のクモを進める
		for (EnemyData& E : G.enemies)
		{
			if (!E.active || E.dormant) continue;
			E.surfT += dt; E.gait += dt * 6.0f;
			if (E.surf == 4 && E.surfT >= E.dropDur) { E.surf = 0; E.surfT = 0.0f; E.landed = 0.0f; E.climbCool = 2.0f + 3.0f * Rand01(); G.shake = (std::max)(G.shake, 0.7f); PlaySe("se_boss_land"); }
			// 着地したら、脚をばたつかせてプレイヤーへ走ってくる(ムービーの間は、少し手前で止まる)
			if (E.hallWake && E.surf == 0 && E.surfT > 0.25f)
			{
				const float dx = P.x - E.x, dz = P.z - E.z, d = std::sqrt(dx * dx + dz * dz);
				if (d > 5.0f + 1.1f * (float)(E.id % 4))          // 手前で止まる(ムービーが終わったらそのまま追いかけてくる)
				{
					const float sp = L.enemyChase * 0.95f * (std::min)(1.0f, (E.surfT - 0.25f) / 0.5f);
					const float nx = E.x + dx / d * sp * dt, nz = E.z + dz / d * sp * dt;
					if (HasLOS(E.x, E.z, nx, nz) || d < 6.0f) { E.x = nx; E.z = nz; }
				}
				E.mode = EnemyMode::Chase;
			}
			// プレイヤーのほうへ向く
			const float want = std::atan2(P.x - E.x, P.z - E.z);
			E.yaw += WrapPi(want - E.yaw) * (std::min)(1.0f, dt * 5.0f);
		}
		// カメラ: プレイヤーの目の位置から、吊るされた頭蓋骨のほうへゆっくり振り向く
		const float yaw0 = P.yaw;
		const float dxz = std::sqrt((cx - P.x) * (cx - P.x) + (cz - P.z) * (cz - P.z));
		const float yaw1 = std::atan2(cx - P.x, cz - P.z);
		const float pitch1 = -std::atan2(cy - 1.7f, (std::max)(1.0f, dxz)) * 0.9f;
		const float k = Sm(t / 1.8f);
		float yaw = yaw0 + WrapPi(yaw1 - yaw0) * k;
		float pitch = pitch1 * k;
		float jx = 0.0f, jy = 0.0f;
		if (t > 2.2f) { const float m = (std::min)(1.0f, (t - 2.2f) / 2.6f) * 0.018f; jx = m * std::sin(t * 47.0f); jy = m * std::cos(t * 53.0f); }
		const float eye = 1.7f - 0.15f * Sm((t - 3.5f) / 2.0f);           // 身をすくめる
		SetLook(G.cam, P.x + jx, eye + jy, P.z, yaw, pitch);
		G.cam.roll = 0.05f * std::sin(t * 0.9f);
		C.step = 1;
		if (t > C.dur)
		{
				G.hallWoken = true; EndCinematic(G);
		}
	}
	// ラスボス登場: 天井の巣が蠢き、小さな頭蓋骨クモがあふれ出て床に降り、主の降下を迎える。巣の主が糸でゆっくり降り、着地して咆哮する
	inline void StartBossCinematic(GameData& G, LevelData& L)
	{
		StartCinematic(G, 3, 12.0f, G.bossCineSeen);
		G.bossCineSeen = true;
		G.cineSwarm.clear();
		BossData& B = G.boss;
		const float hx = B.body.x, hz = B.body.z;
		for (int i = 0; i < 14; ++i)
		{
			EnemyData e; e.active = true; e.id = 1000 + i; e.mode = EnemyMode::Patrol;
			e.variant = (i % 5 == 0) ? 2 : 0; e.scale = (e.variant == 2) ? 0.95f : 0.62f + 0.12f * Rand01();
			e.x = hx; e.z = hz; e.surf = 2; e.ceilH = L.bossCeil; e.gait = Rand01() * 6.28f;
			const float ang = 6.2831853f * i / 14.0f + 0.2f * Rand01();
			e.lastX = hx + std::sin(ang) * (3.0f + 3.5f * Rand01());
			e.lastZ = hz + std::cos(ang) * (3.0f + 3.5f * Rand01());
			e.timer = 0.25f + 0.11f * i;                 // 巣から出る順番
			e.yaw = ang; e.dropDur = 0.75f + 0.06f * (L.bossCeil - 3.9f);
			e.climbCool = 2.4f + 0.12f * i;               // 床に降りる時刻
			G.cineSwarm.push_back(e);
		}
		B.phase = BossPhase::Intro; B.t = 0.0f; B.dropY = B.ceilY; B.landedFx = false;
		PlaySe("se_nest_rumble");
	}
	inline void UpdateCineBoss(GameData& G, LevelData& L, const PlayerInput& in, float dt)
	{
		CineData& C = G.cine; BossData& B = G.boss; PlayerState& P = G.p;
		C.t += dt;
		const float t = C.t;
		const float kDescend0 = 4.2f, kDescend1 = 8.2f, kRoar = 9.0f;
		// 巣の揺れ
		if (t < kDescend0) G.shake = (std::max)(G.shake, 0.18f + 0.1f * std::sin(t * 9.0f));
		// 小さな頭蓋骨クモ: 巣の中心から天井を放射状に這い出し → 糸で床へ降り → 主のまわりで平伏する → 咆哮で四方へ散る
		for (EnemyData& e : G.cineSwarm)
		{
			if (!e.active) continue;
			e.gait += dt * 9.0f; e.surfT += dt;
			if (t < e.timer) continue;
			if (e.surf == 2)
			{
				const float dx = e.lastX - e.x, dz = e.lastZ - e.z, d = std::sqrt(dx * dx + dz * dz);
				if (d > 0.05f) { const float st = (std::min)(d, 3.2f * dt); e.x += dx / d * st; e.z += dz / d * st; e.yaw = std::atan2(dx, dz); }
				if (t >= e.climbCool) { e.surf = 4; e.surfT = 0.0f; PlaySe("se_spider_drop"); }
			}
			else if (e.surf == 4)
			{
				if (e.surfT >= e.dropDur) { e.surf = 0; e.surfT = 0.0f; }
			}
			else if (e.surf == 0)
			{
				if (t < kRoar)            // 主の降りてくる場所へ向き、身を低くする
				{
					const float want = std::atan2(B.body.x - e.x, B.body.z - e.z);
					e.yaw += WrapPi(want - e.yaw) * (std::min)(1.0f, dt * 3.0f);
					e.gait -= dt * 7.0f;
				}
				else                      // 咆哮: 四方へ逃げる
				{
					const float ax = e.x - B.body.x, az = e.z - B.body.z, d = (std::max)(0.1f, std::sqrt(ax * ax + az * az));
					e.yaw = std::atan2(ax, az);
					e.x += ax / d * 5.5f * dt; e.z += az / d * 5.5f * dt;
					e.gait += dt * 8.0f;
					if (d > 16.0f) e.active = false;
				}
			}
		}
		// 主: 糸でゆっくり降りる → 着地 → 咆哮
		const float want = std::atan2(P.x - B.body.x, P.z - B.body.z);
		if (t < kDescend0) B.dropY = B.ceilY + 0.6f;              // まだ巣の奥(天井より上)
		else if (t < kDescend1)
		{
			const float k = Sm((t - kDescend0) / (kDescend1 - kDescend0));
			B.dropY = (B.ceilY + 0.6f) * (1.0f - k);
			B.body.yaw = want + 0.6f * std::sin(t * 0.9f) * (1.0f - k);   // 糸にゆられて回る
			if (std::fmod(t, 1.1f) < dt) PlaySe("se_thread_creak");
		}
		else
		{
			B.dropY = 0.0f;
			B.body.yaw += WrapPi(want - B.body.yaw) * (std::min)(1.0f, dt * 4.0f);
			if (!B.landedFx) { B.landedFx = true; G.shake = 1.0f; PlaySe("se_boss_land"); }
		}
		if (t >= kRoar && C.step < 2) { C.step = 2; G.shake = 1.2f; PlaySe("se_boss_roar"); }
		if (t >= kRoar && t < kRoar + 1.6f) G.shake = (std::max)(G.shake, 0.7f);
		B.t = t;
		// カメラ: 巣を見上げる → 降りてくる主を追う → 着地で身をすくめ、見上げる
		const float hubY = B.ceilY;
		float tx, ty, tz;
		if (t < kDescend0)
		{
			const float k = Sm(t / 2.0f);
			tx = B.body.x; tz = B.body.z;
			ty = (P.eye + 0.2f) + (hubY - (P.eye + 0.2f)) * k;
		}
		else { tx = B.body.x; tz = B.body.z; ty = B.dropY + G.bossVisualH * (t < kDescend1 ? 0.8f : 0.92f); }
		float eye = 1.7f;
		if (t > kDescend1) eye = 1.7f - 0.45f * Sm((t - kDescend1) / 1.2f);
		float back = 0.0f;
		if (t > kRoar) back = 0.6f * Sm((t - kRoar) / 0.8f);           // 咆哮で一歩あとずさる
		const float fx = std::sin(want), fz = std::cos(want);           // ボス → プレイヤーの向き
		const float cx = P.x + fx * back, cz = P.z + fz * back;
		const float yaw = std::atan2(tx - cx, tz - cz);
		const float dist = (std::max)(0.5f, std::sqrt((tx - cx) * (tx - cx) + (tz - cz) * (tz - cz)));
		const float pitch = -std::atan2(ty - eye, dist);
		SetLook(G.cam, cx, eye, cz, yaw, pitch);
		G.cam.roll = (t > kDescend1) ? 0.06f * std::sin(t * 1.3f) : 0.0f;
		if (C.skippable && C.t > 1.0f && in.menuOk) C.t = C.dur + 1.0f;
		if (C.t > C.dur)
		{
			B.dropY = 0.0f; B.landedFx = true; B.phase = BossPhase::Chase; B.t = 0.0f; B.cd = 1.8f;
			B.body.yaw = want; B.body.repath = 0.0f;
			G.cineSwarm.clear();
			EndCinematic(G);
		}
	}
	// プロローグ: トンネルの入口へ歩き、見張りの警備員から話を聞き、立入禁止テープをくぐって中へ。背後で入口が崩れる
	inline void StartPrologue(GameData& G, LevelData& L)
	{
		StartCinematic(G, 4, 999.0f, true);
		G.guardX = L.guardX; G.guardZ = L.guardZ; G.guardYaw = 3.14159265f; G.guardWalk = false; G.fade = 1.0f;
		SetLook(G.cam, L.proStartX, 1.7f, L.proStartZ, 0.0f, 0.05f);
	}
	inline void UpdatePrologue(GameData& G, LevelData& L, const PlayerInput& in, float dt)
	{
		CineData& C = G.cine; C.t += dt; C.t2 += dt;
		const float kWalk = 7.0f;
		float x = G.cam.px, z = G.cam.pz, eye = 1.7f, yaw = 0.0f, pitch = 0.04f;
		const float gx = G.guardX, gz = G.guardZ, gHead = 1.60f;     // 警官(身長 1.72m)の顔の高さ
		auto lookAt = [&](float tx, float ty, float tz, float cx, float cy, float cz, float& oy, float& op) {
			oy = std::atan2(tx - cx, tz - cz); op = -std::atan2(ty - cy, (std::max)(0.2f, std::sqrt((tx - cx) * (tx - cx) + (tz - cz) * (tz - cz))));
		};
		G.fade = (std::max)(0.0f, 1.0f - C.t / 1.5f);
		if (C.phase == 0)                  // 歩いて近づく
		{
			const float k = Sm(C.t / kWalk);
			x = L.proStartX + (L.proStopX - L.proStartX) * k; z = L.proStartZ + (L.proStopZ - L.proStartZ) * k;
			eye = 1.7f + 0.025f * std::sin(C.t * 8.0f) * (1.0f - k);
			float gy, gp; lookAt(gx, gHead, gz, x, eye, z, gy, gp);
			const float turn = Sm((C.t - (kWalk - 2.5f)) / 2.5f);
			yaw = WrapPi(gy) * turn; pitch = 0.04f + (gp - 0.04f) * turn;
			if (C.t >= kWalk) { C.phase = 1; C.t2 = 0.0f; C.step = 0; }
		}
		else if (C.phase == 1)             // 会話(Enter / A で次へ。読み終わる時間がたつと自動で進む)
		{
			x = L.proStopX; z = L.proStopZ;
			float gy, gp; lookAt(gx, gHead, gz, x, eye, z, gy, gp);
			yaw = gy + 0.02f * std::sin(C.t * 0.7f); pitch = gp + 0.01f * std::sin(C.t * 0.9f);
			if ((in.menuOk || in.interactTap) && C.t2 > 0.4f) { ++C.step; C.t2 = 0.0f; PlaySe("se_ui_move"); }
			else if (C.t2 > 6.5f) { ++C.step; C.t2 = 0.0f; }
			if (C.step >= kPrologueLines) { C.phase = 2; C.t2 = 0.0f; }
		}
		else if (C.phase == 2)             // 警備員が道をあけ、テープをくぐってトンネルの中へ
		{
			const float u = C.t2;
			G.guardWalk = u < 1.4f;
			G.guardX = L.guardX + 0.55f * Sm(u / 1.4f);
			G.guardYaw = 3.14159265f + 1.2f * Sm(u / 1.0f);
			const float k = Sm((u - 0.6f) / 5.5f);
			x = L.proStopX + (0.0f - L.proStopX) * k;
			z = L.proStopZ + (L.startZ - 1.0f - L.proStopZ) * k;
			const float duck = std::exp(-((z - L.tapeZ) * (z - L.tapeZ)) / 0.35f);      // テープの下で身をかがめる
			eye = 1.7f - 0.65f * duck + 0.02f * std::sin(u * 8.0f);
			float gy, gp; lookAt(gx, gHead, gz, x, eye, z, gy, gp);
			const float back = Sm((u - 0.4f) / 1.2f);
			yaw = WrapPi(gy) * (1.0f - back); pitch = gp * (1.0f - back) + 0.10f * duck;
			if (u > 6.4f) { C.phase = 3; C.t2 = 0.0f; PlaySe("se_collapse"); }
		}
		else                               // 背後で入口が崩れる → 暗転して開始
		{
			const float u = C.t2;
			x = 0.0f; z = L.startZ - 1.0f;
			G.shake = (std::max)(G.shake, u < 2.0f ? 0.9f * (1.0f - u / 2.0f) + 0.2f : 0.0f);
			const float turn = Sm((u - 0.5f) / 0.8f);
			yaw = 3.14159265f * turn; pitch = -0.05f;
			eye = 1.7f - 0.25f * Sm(u / 0.6f);
			G.fade = Sm((u - 2.4f) / 1.0f);
			if (u > 3.6f) C.t = C.dur + 1.0f;
		}
		if (in.menuBack && C.t > 0.5f) C.t = C.dur + 1.0f;           // Backspace / B: 全部とばす
		if (InAny(x, z, false)) SafeCamPos(x, z, 0.35f);            // 進入路(歩ける範囲の外)では押し戻さない
		SetLook(G.cam, x, eye, z, yaw, pitch);
		if (C.t > C.dur)
		{
			G.fade = 0.0f; G.shake = 0.0f;
			EndCinematic(G);
			if (!G.introSeen[0] && L.hasIntro && L.introPath.size() >= 2) { G.introSeen[0] = true; StartIntro(G, L); }
		}
	}
	// 回想: しずの物語(セピアの絵と語り)。終わると主人公がひとこと言って、エンディングへ
	inline void StartFlashback(GameData& G)
	{
		StartCinematic(G, 5, 999.0f, false);
		G.cam.on = false;                                 // 画面は回想の絵でおおう(カメラはそのまま)
		StopBgm(); G.curBgm.clear(); PlayBgm("bgm_flashback"); PlaySe("se_flashback");
	}
	// エンディングのカメラ(EndingScene.h の時間割どおり)
	inline void ApplyEndingCam(GameData& G)
	{
		const Ending::Pose P = Ending::At(G.stateTimer);
		G.cam.on = G.stateTimer < Ending::kClearAt;
		G.cam.px = P.camX; G.cam.py = P.camY; G.cam.pz = P.camZ;
		G.cam.lx = P.lookX; G.cam.ly = P.lookY; G.cam.lz = P.lookZ; G.cam.roll = P.roll;
	}
	inline void GoEnding(GameData& G)
	{
		// 地上のムービーへ(EndingScene.h)。最初は曲なしで、風と鳥の声だけ
		G.state = GameState::GameClear; G.stateTimer = 0; G.cam = CamOverride(); G.cine = CineData();
		G.p.flashlight = false; G.enemies.clear(); G.cineSpider.active = false; G.cineSwarm.clear(); G.boss.active = false;
		StopBgm(); G.curBgm.clear(); PlaySe("se_game_clear");
		ApplyEndingCam(G);
	}
	inline void UpdateFlashback(GameData& G, const PlayerInput& in, float dt)
	{
		CineData& C = G.cine; C.t += dt; C.t2 += dt;
		if (C.phase == 0)
		{
			if (((in.menuOk || in.interactTap) && C.t2 > 0.8f) || C.t2 > 11.0f) { ++C.step; C.t2 = 0.0f; PlaySe("se_page"); }
			if (C.step >= kFlashbackPanels) { C.phase = 1; C.t2 = 0.0f; }
		}
		else if (C.t2 > 5.0f || ((in.menuOk || in.interactTap) && C.t2 > 1.0f)) GoEnding(G);   // 主人公のひとこと → エンディング
	}
	// 冒頭: タクシーでトンネルへ(EndingScene.h の Ending::ArrivalAt)。終わると 1面(プロローグ)へ
	inline void ApplyArrivalCam(GameData& G)
	{
		const Ending::Pose P = Ending::ArrivalAt(G.cine.t);
		G.cam.on = true;
		G.cam.px = P.camX; G.cam.py = P.camY; G.cam.pz = P.camZ;
		G.cam.lx = P.lookX; G.cam.ly = P.lookY; G.cam.lz = P.lookZ; G.cam.roll = 0.0f;
		G.fade = P.fade;
	}
	inline void StartArrival(GameData& G)
	{
		StartCinematic(G, 6, Ending::kArrEnd, true);
		G.p.flashlight = false;
		StopBgm(); G.curBgm.clear();
		PlaySe("se_taxi_arrive");                         // 近づいて止まり、アイドリング
		ApplyArrivalCam(G);
	}
	inline void UpdateArrival(GameData& G, const PlayerInput& in, float dt)
	{
		CineData& C = G.cine;
		const float prev = C.t;
		C.t += dt;
		if (in.menuBack && C.t < Ending::kArrEnd - 1.6f) C.t = Ending::kArrEnd - 1.6f;        // スキップ(暗転してプロローグへ)
		else if (in.menuOk && C.t > 0.8f)                                                       // 次の場面へ
		{
			float nt = Ending::kArrEnd - 1.6f;
			for (int i = 0; i < Ending::kArrCutCount; ++i) if (Ending::kArrCut[i] > C.t + 0.05f) { nt = Ending::kArrCut[i]; break; }
			C.t = (std::max)(C.t, nt);
		}
		auto cross = [&](float x) { return prev < x && C.t >= x && C.t - x < 0.6f; };
		if (cross(Ending::kArrDoorOpen)) PlaySe("se_car_door");
		if (cross(Ending::kArrDoorClose)) PlaySe("se_car_door");
		if (cross(Ending::kArrLeave)) PlaySe("se_taxi_leave");
		ApplyArrivalCam(G);
		if (C.t >= Ending::kArrEnd) { G.cam = CamOverride(); StartStage(0); }               // → 警備員との会話(プロローグ)
	}
	inline void UpdateCinematic(GameData& G, LevelData& L, const PlayerInput& in, float dt)
	{
		if (G.cine.type == 1) UpdateCineIntro(G, L, in, dt);
		else if (G.cine.type == 2) UpdateCineHall(G, L, dt);
		else if (G.cine.type == 3) UpdateCineBoss(G, L, in, dt);
		else if (G.cine.type == 4) UpdatePrologue(G, L, in, dt);
		else if (G.cine.type == 5) { UpdateFlashback(G, in, dt); return; }
		else if (G.cine.type == 6) { UpdateArrival(G, in, dt); return; }
		else EndCinematic(G);
	}

	// 捕食: ゆっくりと食べられる(約12秒)。敵が目の前で体を起こし、カメラは床へ沈んでいく
	inline void UpdateDevour(GameData& G, float dt)
	{
		PlayerState& P = G.p; const float t = G.stateTimer;
		const float face = std::atan2(G.devourX - P.x, G.devourZ - P.z);
		EnemyData* E = (G.devourIdx >= 0 && G.devourIdx < (int)G.enemies.size()) ? &G.enemies[G.devourIdx] : nullptr;
		float dist = G.devourStartDist, tgtH = (std::min)(3.2f, G.bossVisualH * 0.6f);
		if (E)
		{
			const float k1 = Sm(t / 0.9f), k2 = Sm((t - 1.0f) / 5.0f);
			dist = G.devourStartDist + (1.15f - G.devourStartDist) * k1;
			dist += (0.55f - 1.15f) * k2;
			E->x = P.x + std::sin(face) * dist; E->z = P.z + std::cos(face) * dist;
			E->yaw = face + 3.14159265f; E->surf = 0; E->surfT = 0.0f; E->mode = EnemyMode::Chase;
			E->rear = Sm((t - 0.35f) / 1.3f) * (0.92f + 0.06f * std::sin(t * 2.2f));
			E->gait += dt * (t < 1.0f ? 10.0f : 2.5f);
			tgtH = 0.55f + E->rear * 0.95f;
		}
		const float yaw = P.yaw + WrapPi(face - P.yaw) * Sm(t / 0.55f);
		float eye = P.eye + (1.05f - P.eye) * Sm(t / 1.2f);
		eye += (0.36f - eye) * Sm((t - 1.0f) / 6.0f);
		const float pitch = -std::atan2(tgtH - eye, (std::max)(0.3f, dist));
		const float hb = std::pow((std::max)(0.0f, std::sin(t * 2.8f)), 10.0f) * 0.014f;      // 鼓動のゆれ
		SetLook(G.cam, P.x + 0.01f * std::sin(t * 1.3f), eye + hb, P.z, yaw, pitch);
		G.cam.roll = 0.32f * Sm((t - 1.2f) / 3.0f) + 0.05f * std::sin(t * 0.8f);
		// 噛みつき
		const float bite[3] = { kDevourBite1, kDevourBite2, kDevourBite3 };
		if (G.devourBites < 3 && t >= bite[G.devourBites])
		{
			++G.devourBites; G.shake = 1.0f; PlaySe("se_devour");
			if (G.devourBites == 1) PlaySe("se_scream");              // 1回目: 悲鳴
			else if (G.devourBites == 3) PlaySe("se_scream_weak");    // 最後: 弱っていく声
		}
	}
}

// ---------------------------------------------------------------------------
// ステージ開始(やり直しにも使う)
// ---------------------------------------------------------------------------
inline void StartStage(int stage)
{
	GameData& G = Game();
	BuildStage(stage);
	LevelData& L = Level();
	G.nav.Build(L.walk);
	G.seen.assign(L.walk.size(), 0);
	G.state = GameState::Playing; G.stateTimer = 0; G.time = 0;
	G.p = PlayerState();
	G.p.maxHp = G.p.hp = G.maxHpCfg;
	G.p.x = L.startX; G.p.z = L.startZ;
	G.enemies.clear();
	G.spawnT.assign(L.spawns.size(), 0.0f); G.spawnOn.assign(L.spawns.size(), 0);
	G.boss = BossData();
	G.webNear = -1; G.shake = 0.0f;
	G.cam = CamOverride(); G.cine = CineData(); G.cineSpider = EnemyData(); G.hallWoken = false; G.devourIdx = -1;
	G.curBgm.clear();
	StealthImpl::SetBgm(L.bgm);
	G.sewerSeT = 4.0f;                                                // 環境音は UpdateSpiderSounds でループ再生
	// 冒頭ムービー(その面で最初の1回だけ。やり直しでは出ない)
	G.reading = -1; G.noteNear = -1; G.fade = 0.0f; G.monoNote = -1;
	G.p.flashlight = false;                                           // どの面も懐中電灯は消えた状態で始まる(F / Y で点ける)
	if (L.hasPrologue && !G.prologueSeen) { G.prologueSeen = true; StealthImpl::StartPrologue(G, L); }      // トンネル: 最初だけ、警備員との会話から
	else if (L.hasIntro && L.introPath.size() >= 2 && stage >= 0 && stage < 3 && !G.introSeen[stage])
	{ G.introSeen[stage] = true; StealthImpl::StartIntro(G, L); }
}
// タイトルから始める(背景用に1面を読み込んでおく)
inline void StartFlow()
{
	GameData& G = Game();
	StartStage(0);
	G.state = GameState::Title; G.menuIdx = 0; G.storyPage = 0; G.storyT = 0; G.stateTimer = 0; G.titleCamT = 0.0f;
	G.cam = CamOverride(); G.cine = CineData(); G.cineSpider.active = false;
	for (int i = 0; i < 3; ++i) G.introSeen[i] = false;
	G.bossCineSeen = false; G.prologueSeen = false; G.notesRead = 0; G.reading = -1;
	StopBgm(); G.curBgm.clear();
}
inline int StoryPageCount() { return 5; }
inline int EndingPageCount() { return 3; }

// ---------------------------------------------------------------------------
// 敵(クモ)の更新
// ---------------------------------------------------------------------------
namespace StealthImpl
{
	inline const WalkRect* RectAt(float x, float z, bool allowBlocked = false)
	{
		const WalkRect* best = nullptr;
		for (const WalkRect& r : Level().walk)
			if ((allowBlocked || !r.enemyBlocked) && !r.needCrouch && InRect(r, x, z)) { if (!best || r.ceilH > best->ceilH) best = &r; }
		return best;
	}
	// 上る壁を選ぶ(近いほうの壁)。広い水路では、歩ける所の端から本物の壁までの距離(wallExtra)を足す
	inline void ChooseWall(EnemyData& e, bool keepSide = false)
	{
		const WalkRect* r = RectAt(e.x, e.z);
		e.ceilH = r ? r->ceilH : 3.6f;
		const float rx = std::cos(e.yaw), rz = -std::sin(e.yaw);
		auto ray = [&](float dx, float dz, int& edge) {
			float t = 99.0f; edge = -1;
			if (r)
			{
				if (dx > 0.01f)       { float tt = (r->x1 - e.x) / dx; if (tt < t) { t = tt; edge = 1; } }
				else if (dx < -0.01f) { float tt = (r->x0 - e.x) / dx; if (tt < t) { t = tt; edge = 0; } }
				if (dz > 0.01f)       { float tt = (r->z1 - e.z) / dz; if (tt < t) { t = tt; edge = 3; } }
				else if (dz < -0.01f) { float tt = (r->z0 - e.z) / dz; if (tt < t) { t = tt; edge = 2; } }
			}
			return t;
		};
		int er = -1, el = -1;
		float tr = ray(rx, rz, er), tl = ray(-rx, -rz, el);
		const float oldSide = e.side;
		e.side = tr <= tl ? 1.0f : -1.0f;
		if (keepSide) e.side = oldSide >= 0.0f ? 1.0f : -1.0f;
		const float t = e.side > 0.0f ? tr : tl;
		const int edge = e.side > 0.0f ? er : el;
		const float extra = (r && edge >= 0) ? r->wallExtra[edge] : 0.0f;
		e.wallDist = (std::max)(0.3f, (std::min)(7.0f, t - 0.2f + extra));
	}
	// 天井が高いほど、上り下り・落下に時間をかける
	inline void SetClimbTimes(EnemyData& e)
	{
		const float h = (std::max)(0.6f, e.ceilH - 1.0f);
		const float k = std::pow(h / 2.6f, 0.6f);
		e.climbDur = (std::max)(1.0f, (std::min)(2.4f, 1.0f * k));
		e.dropDur = (std::max)(0.45f, (std::min)(1.1f, 0.45f * k));
	}
	inline void StartClimb(EnemyData& e) { ChooseWall(e); SetClimbTimes(e); e.surf = 1; e.surfT = 0.0f; PlaySe("se_spider_climb"); }
	inline void StartDrop(EnemyData& e) { SetClimbTimes(e); e.surf = 4; e.surfT = 0.0f; PlaySe("se_spider_drop"); }
	// 壁に取りついて、横向きのまま斜めに歩く(goal: 0..1 の高さ)
	inline void StartWall(EnemyData& e, float goal)
	{
		ChooseWall(e); SetClimbTimes(e);
		e.surf = 5; e.surfT = 0.0f; e.wallS = 0.0f; e.wallGoal = goal; e.wallFast = false;
		e.wallRetarget = 0.4f; e.wallGoalT = 1.5f + 1.5f * Rand01();
		PlaySe("se_spider_climb");
	}
	inline void StartDive(EnemyData& e) { e.surf = 7; e.surfT = 0.0f; PlaySe("se_water_dive"); }
	inline void StartEmerge(EnemyData& e) { e.surf = 6; e.surfT = 0.0f; PlaySe("se_water_emerge"); }
	inline bool OnWallOrCeil(const EnemyData& e) { return e.surf == 1 || e.surf == 2 || e.surf == 3 || e.surf == 5; }

	inline void Alert(GameData& G, EnemyData& E, const PlayerState& P)
	{
		E.mode = EnemyMode::Chase; E.timer = 0; E.lostTimer = 0; E.unreachTimer = 0; E.repath = 0; E.awareness = 1.0f;
		E.lastX = P.x; E.lastZ = P.z; E.hang = false; (void)G;
	}

	inline void SpawnEnemy(GameData& G, LevelData& L, const SpawnDef& d, int index)
	{
		EnemyData E; E.active = true; E.x = d.pos.x; E.z = d.pos.z; E.variant = d.variant;
		E.id = (int)G.enemies.size();
		E.scale = (d.variant == 2) ? 1.3f : 1.0f;
		E.speedMul = 0.93f + 0.14f * Rand01();
		const PlayerState& P = G.p;
		const WalkRect* r = RectAt(E.x, E.z);
		E.ceilH = r ? r->ceilH : 3.6f;
		E.side = Rand01() < 0.5f ? -1.0f : 1.0f;
		E.climbCool = 2.0f + 4.0f * Rand01();
		E.gait = Rand01() * 6.28f;
		E.yaw = std::atan2(P.x - E.x, P.z - E.z);
		if (d.ceiling) { E.surf = 2; }
		if (d.emerge) { E.surf = 6; E.surfT = 0.0f; PlaySe("se_water_emerge"); }      // 水の中から這い出てくる
		if (d.dormant)                                                    // 頭蓋骨だけが糸で吊られている
		{
			E.dormant = true; E.hangY = d.hangY; E.anchorY = d.anchorY > 0.0f ? d.anchorY : E.ceilH;
			E.mode = EnemyMode::Patrol; E.gait = Rand01() * 6.28f; E.yaw = Rand01() * 6.28f;
			E.ceilH = E.hangY + 0.5f;                              // 落ちる時は、この高さから降りる
			G.enemies.push_back(E);
			return;
		}
		if (d.chase)
		{
			E.mode = EnemyMode::Chase; E.awareness = 1.0f; E.lastX = P.x; E.lastZ = P.z;
			E.patrolIdx = NearestPatrol(E.x, E.z); E.patrolDir = -1;
			PlanTo(E, P.x, P.z);
		}
		else if (d.ceiling)
		{
			E.mode = EnemyMode::Patrol; E.hang = true;                       // 天井で待ち伏せ
			E.yaw = (Rand01() * 6.28f);
		}
		else
		{
			const int n = (int)L.patrol.size();
			E.patrolIdx = NearestPatrol(E.x, E.z);
			E.patrolDir = L.patrolLoop ? 1 : ((E.patrolIdx > n / 2) ? -1 : 1);
			Vec2f p0 = L.patrol.empty() ? Vec2f{ E.x, E.z + 1 } : L.patrol[(E.patrolIdx + (L.patrolLoop ? 1 : E.patrolDir) + n) % (n ? n : 1)];
			E.yaw = std::atan2(p0.x - E.x, p0.z - E.z);
			GoPatrol(E);
		}
		G.enemies.push_back(E);
		PlaySe("se_enemy_appear");
		(void)index;
	}

	// 1匹ぶん。プレイヤーを捕まえたら G.state を Devoured にする
	inline void UpdateEnemy(GameData& G, LevelData& L, EnemyData& E, float dt)
	{
		PlayerState& P = G.p;
		const float dx = P.x - E.x, dz = P.z - E.z, dist = std::sqrt(dx * dx + dz * dz);
		E.distToPlayer = dist;
		if (E.dormant) return;
		E.surfT += dt; E.landed += dt;
		if (E.climbCool > 0.0f) E.climbCool -= dt;
		if (E.ghostT > 0.0f) E.ghostT -= dt;
		// ---- 水: 這い出る / もぐる / 水中を進む ----
		if (E.surf == 6)
		{
			E.gait += dt * 6.0f;
			if (E.surfT >= 1.4f) { E.surf = 0; E.surfT = 0.0f; E.climbCool = 4.0f + 4.0f * Rand01(); if (dist < 4.0f) { Alert(G, E, P); PlaySe("se_enemy_notice"); } }
			return;
		}
		if (E.surf == 7)
		{
			E.gait += dt * 4.0f;
			if (E.surfT >= 0.9f) { E.surf = 8; E.surfT = 0.0f; E.subT = 3.0f + 3.0f * Rand01(); }
			return;
		}
		if (E.surf == 8)
		{
			E.subT -= dt;
			if (Follow(E, L.enemyWalk * E.speedMul * G.enemySpeedMul * 1.25f, dt)) GoPatrol(E);
			const bool playerNear = dist < 3.2f && !InBlockedZone(P.x, P.z);
			if (E.subT <= 0.0f || playerNear || E.mode == EnemyMode::Chase) StartEmerge(E);
			return;
		}

		// ---- 壁・天井への移り変わり ----
		if (E.surf == 1 && E.surfT >= E.climbDur) { E.surf = 2; E.surfT = 0.0f; }
		if (E.surf == 3 && E.surfT >= E.climbDur) { E.surf = 0; E.surfT = 0.0f; E.climbCool = 4.0f + 5.0f * Rand01(); }
		bool justLanded = false;
		if (E.surf == 4 && E.surfT >= E.dropDur) { E.surf = 0; E.surfT = 0.0f; E.landed = 0.0f; justLanded = true; E.climbCool = 6.0f; }
		// ---- 壁: 目標の高さへ、進みながら斜めに上り下りする ----
		if (E.surf == 5)
		{
			const float rate = (E.wallFast ? 3.2f : 0.42f) / (std::max)(0.5f, E.climbDur);
			const float d = E.wallGoal - E.wallS, st = rate * dt;
			E.wallS += (std::fabs(d) <= st) ? d : (d > 0.0f ? st : -st);
			E.wallRetarget -= dt;
			if (E.wallRetarget <= 0.0f) { E.wallRetarget = 0.4f; ChooseWall(E, true); }   // 通路の幅が変わっても壁に沿う
			if (E.wallS >= 0.999f && E.wallGoal >= 1.0f) { E.surf = 2; E.surfT = 0.0f; }
			else if (E.wallS <= 0.001f && E.wallGoal <= 0.0f)
			{
				if (E.wallFast) { E.landed = 0.0f; justLanded = true; }
				E.surf = 0; E.surfT = 0.0f; E.wallFast = false; E.climbCool = 3.0f + 4.0f * Rand01();
			}
		}

		bool hidden = InBlockedZone(P.x, P.z);
		bool reachable = !hidden && !InCrouchZone(P.x, P.z);
		const float hExtra = (std::max)(0.0f, E.ceilH - 3.6f) * 0.35f;     // 高い天井からは、少し遠くから落ちてくる

		// ---- 天井で待ち伏せ: 近づかれたら落ちてくる ----
		if (E.hang)
		{
			E.yaw += dt * 0.6f * std::sin(G.time * 0.8f + E.gait);
			E.awareness = (std::max)(0.0f, E.awareness - 0.25f * dt);
			if (!hidden && !(P.crouching && dist > G.crouchNear) && dist < G.hangDist + hExtra && HasLOS(E.x, E.z, P.x, P.z))   // しゃがんでいれば気づかれない
			{
				Alert(G, E, P); E.yaw = std::atan2(dx, dz); StartDrop(E);
				PlaySe("se_enemy_notice");
			}
			return;
		}

		// ---- 知覚 ----
		float sight = G.sightDist * (P.crouching ? 0.5f : 1.0f) * (P.flashlight ? 1.5f : 1.0f);
		if (hidden) sight = (std::min)(sight, 2.0f);
		if (E.surf == 2 || E.surf == 5) sight *= 1.15f;                                           // 高い所からはよく見える
		bool los = HasLOS(E.x, E.z, P.x, P.z);
		float cosA = dist > 0.001f ? (std::sin(E.yaw) * dx + std::cos(E.yaw) * dz) / dist : 1.0f;
		bool inCone = cosA >= G.sightAngleCos || dist < 2.0f;
		E.seesPlayer = los && dist <= sight && inCone;
		float noise = P.noiseRadius;
		bool heard = !hidden && dist <= noise;
		// 天井・壁に張りついているクモ(追跡前)は、しゃがんでいるプレイヤーを見つけられない・聞き取れない
		if (P.crouching && E.mode != EnemyMode::Chase && OnWallOrCeil(E) && dist > G.crouchNear) { E.seesPlayer = false; heard = false; }
		if (E.seesPlayer)
		{
			float rate = (dist < sight * 0.5f) ? 1.6f : 0.8f;
			E.awareness = (std::min)(1.0f, E.awareness + rate * G.awareMul * dt);
			E.lastX = P.x; E.lastZ = P.z;
		}
		else if (heard)
		{
			E.awareness = (std::min)(0.6f, (std::max)(E.awareness, 0.0f) + 0.5f * dt);
			E.lastX = P.x; E.lastZ = P.z;
		}
		else E.awareness = (std::max)(0.0f, E.awareness - 0.25f * dt);

		// ---- 詰まり検出: 動こうとしているのに 1.2 秒でほとんど進めない → 次の巡回点へ向かい直し、しばらくすり抜ける ----
		E.stuckT += dt;
		if (E.stuckT >= 1.2f)
		{
			const float mv = std::sqrt((E.x - E.stuckX) * (E.x - E.stuckX) + (E.z - E.stuckZ) * (E.z - E.stuckZ));
			E.stuckX = E.x; E.stuckZ = E.z; E.stuckT = 0.0f;
			const bool wants = E.pathIdx < E.path.size() && E.surf != 4 && E.surf != 6 && E.surf != 7;
			if (wants && mv < 0.35f && E.mode != EnemyMode::Inactive)
			{
				E.ghostT = 1.8f;
				if (E.mode == EnemyMode::Patrol || E.mode == EnemyMode::Search) GoPatrol(E);
				else if (E.mode == EnemyMode::Investigate) PlanTo(E, E.lastX, E.lastZ);
				else E.repath = 0.0f;
			}
		}

		// ---- 速さ(天井では少し速い。壁を上り下りする間は遅い) ----
		const float surfMul = (E.surf == 2) ? G.ceilSpeedMul : (E.surf == 5 ? (E.mode == EnemyMode::Chase ? G.ceilSpeedMul * 0.95f : 0.8f) : ((E.surf == 1 || E.surf == 3) ? 0.6f : (E.surf == 4 ? 0.0f : 1.0f)));
		const float spd = G.enemySpeedMul * E.speedMul * surfMul;

		E.timer += dt;
		auto noticed = [&]() { Alert(G, E, P); PlaySe("se_enemy_notice"); };
		switch (E.mode)
		{
		case EnemyMode::Patrol:
			if (E.awareness >= 1.0f) { noticed(); break; }
			if (E.awareness > 0.35f) { E.mode = EnemyMode::Investigate; E.timer = 0; PlanTo(E, E.lastX, E.lastZ); break; }
			if (Follow(E, L.enemyWalk * spd, dt)) GoPatrol(E);
			// 巡回中に、ときどき壁を上って天井を歩く
			if (E.surf == 0 && E.climbCool <= 0.0f)
			{
				E.climbCool = 5.0f + 5.0f * Rand01();
				const float r = Rand01();
				if (L.waterSpiders && r < G.diveChance) StartDive(E);                                                          // 下水: 水にもぐって進む
				else if (Rand01() < G.climbChance) { StartClimb(E); E.ceilTimer = 4.0f + 4.0f * Rand01(); }                   // 天井へ
				else if (Rand01() < G.wallChance) { StartWall(E, 0.25f + 0.5f * Rand01()); E.wallTimer = 4.0f + 5.0f * Rand01(); }   // 横の壁を斜めに
			}
			if (E.surf == 5 && !E.wallFast)
			{
				E.wallTimer -= dt; E.wallGoalT -= dt;
				if (E.wallTimer > 0.0f && E.wallGoalT <= 0.0f) { E.wallGoalT = 1.5f + 1.5f * Rand01(); E.wallGoal = 0.2f + 0.6f * Rand01(); }   // 斜めに上ったり下りたり
				if (E.wallTimer <= 0.0f && E.wallGoal > 0.0f && E.wallGoal < 1.0f)
				{
					if (Rand01() < 0.35f) { E.wallGoal = 1.0f; E.ceilTimer = 3.0f + 3.0f * Rand01(); } else E.wallGoal = 0.0f;
				}
			}
			if (E.surf == 2)
			{
				E.ceilTimer -= dt;
				if (E.ceilTimer <= 0.0f)
				{
					if (Rand01() < 0.5f) { E.surf = 5; E.wallS = 1.0f; E.wallGoal = 0.35f + 0.3f * Rand01(); E.wallFast = false; E.wallTimer = 3.0f + 3.0f * Rand01(); E.wallGoalT = 2.0f; E.wallRetarget = 0.0f; }   // 天井から壁へ、斜めに下りる
					else { E.surf = 3; E.surfT = 0.0f; }
				}
			}
			break;
		case EnemyMode::Investigate:
			if (E.awareness >= 1.0f) { noticed(); break; }
			if (Follow(E, L.enemyWalk * spd, dt)) { E.mode = EnemyMode::Search; E.timer = 0; }
			if (E.surf == 2) { E.surf = 3; E.surfT = 0.0f; }
			if (E.surf == 5) { E.wallGoal = 0.0f; E.wallFast = true; }
			break;
		case EnemyMode::Chase:
		{
			E.repath -= dt;
			if (E.repath <= 0.0f) { E.repath = 0.4f + 0.05f * (float)(E.patrolIdx % 5); PlanTo(E, reachable ? P.x : E.lastX, reachable ? P.z : E.lastZ); }
			Follow(E, L.enemyChase * spd, dt);
			if (E.seesPlayer) E.lostTimer = 0; else E.lostTimer += dt;
			if (!reachable) E.unreachTimer += dt; else E.unreachTimer = 0;
			// 遠いうちは壁を上って天井を走り、近づいたら落ちてくる
			if (E.surf == 0 && dist > 9.0f && E.climbCool <= 0.0f && reachable)
			{
				if (Rand01() < 0.5f) StartClimb(E);
				else { StartWall(E, 0.4f + 0.25f * Rand01()); E.wallTimer = 99.0f; }   // 横の壁を走って追う
				E.climbCool = 2.0f;
			}
			if (E.surf == 5 && !E.wallFast && dist < G.dropDist + hExtra) { E.wallGoal = 0.0f; E.wallFast = true; PlaySe("se_spider_drop"); }   // 壁から飛びかかる
			if (E.surf == 2 && dist < G.dropDist + hExtra && reachable) StartDrop(E);
			if (E.surf == 1 && dist < G.dropDist + hExtra) { E.surf = 3; E.surfT = E.climbDur - E.surfT; }
			const bool onFloor = (E.surf == 0);
			if ((onFloor || justLanded) && reachable && los && dist < G.catchDist + (justLanded ? 0.5f : 0.0f) && !G.godMode)
			{
				Devour(G, E.x, E.z, E.id);
				return;
			}
			if (E.lostTimer > 4.0f || E.unreachTimer > 6.0f)
			{ E.mode = EnemyMode::Search; E.timer = 0; E.awareness = 0.2f; PlanTo(E, E.lastX, E.lastZ); if (E.surf == 2) { E.surf = 3; E.surfT = 0.0f; } }
			break;
		}
		case EnemyMode::Search:
			if (E.awareness >= 1.0f) { noticed(); break; }
			if (E.surf == 2) { E.surf = 3; E.surfT = 0.0f; }
			if (E.surf == 5) { E.wallGoal = 0.0f; E.wallFast = true; }
			if (!Follow(E, L.enemyWalk * spd, dt)) break;
			E.yaw += dt * 1.6f * std::sin(E.timer * 1.5f + 1.0f);
			if (E.timer > 5.0f) { E.patrolIdx = NearestPatrol(E.x, E.z); GoPatrol(E); }
			break;
		default: break;
		}
		E.gait += dt * (E.mode == EnemyMode::Chase ? 14.0f : 7.0f) * (surfMul > 0.0f ? 1.0f : 0.0f);
	}
}

// ---------------------------------------------------------------------------
// 毎フレームの更新
// ---------------------------------------------------------------------------
inline void UpdateGame(float dt, const PlayerInput& in)
{
	using namespace StealthImpl;
	GameData& G = Game(); LevelData& L = Level();
	PlayerState& P = G.p;
	if (dt > 0.05f) dt = 0.05f;          // ロード直後など巨大なdtを防ぐ
	G.time += dt;
	if (G.shake > 0.0f) G.shake = (std::max)(0.0f, G.shake - dt * 1.4f);

	// ---- タイトル → 明るさ → 難易度 → 物語 ----
	switch (G.state)
	{
	case GameState::Title:
		G.stateTimer += dt;
		G.titleCamT += dt;
		StealthImpl::UpdateTitleCam(G, L);
		StealthImpl::SetBgm("bgm_title");            // タイトル曲: 見えない何かの気配(明るさ・難易度・物語の間も続ける)
		if (in.menuOk)
		{
			if (G.stateTimer < kTitleReadySec) G.stateTimer = kTitleReadySec;      // 演出の途中なら、まず全部出す
			else { G.state = GameState::Brightness; G.menuIdx = 0; PlaySe("se_menu_ok"); }
		}
		return;
	case GameState::Brightness:
		if (in.menuLeft)  { G.brightness = (std::max)(0.6f, G.brightness - 0.05f); PlaySe("se_menu_move"); }
		if (in.menuRight) { G.brightness = (std::min)(1.8f, G.brightness + 0.05f); PlaySe("se_menu_move"); }
		if (in.menuBack)  { G.state = GameState::Title; return; }
		if (in.menuOk)    { G.state = GameState::Difficulty; G.menuIdx = G.difficulty; PlaySe("se_menu_ok"); }
		return;
	case GameState::Difficulty:
		if (in.menuUp)   { G.menuIdx = (G.menuIdx + 2) % 3; PlaySe("se_menu_move"); }
		if (in.menuDown) { G.menuIdx = (G.menuIdx + 1) % 3; PlaySe("se_menu_move"); }
		if (in.menuBack) { G.state = GameState::Brightness; return; }
		if (in.menuOk)   { ApplyDifficulty(G.menuIdx); G.state = GameState::Story; G.storyPage = 0; G.storyT = 0.0f; PlaySe("se_menu_ok"); }
		return;
	case GameState::Story:
		G.storyT += dt;
		if (in.menuOk) { if (G.storyT < 2.0f) G.storyT = 2.0f; else { ++G.storyPage; G.storyT = 0.0f; } }
		if (G.storyT > 7.5f) { ++G.storyPage; G.storyT = 0.0f; }
		if (G.storyPage >= StoryPageCount()) { StealthImpl::StartArrival(G); }   // 物語 → タクシーでトンネルへ → 1面
		return;
	default: break;
	}

	// ---- 捕食(ゲームオーバー演出) / ステージクリアの待ち時間 / エンディング ----
	if (G.state == GameState::Devoured) { G.stateTimer += dt; StealthImpl::UpdateDevour(G, dt); return; }
	if (G.state == GameState::Cinematic) { G.stateTimer += dt; StealthImpl::UpdateCinematic(G, L, in, dt); return; }
	if (G.state == GameState::GameClear)
	{
		const float prevT = G.stateTimer;
		G.stateTimer += dt;
		if (in.menuOk && G.stateTimer < Ending::kClearAt - 2.0f)            // Enter: 次の場面へ
		{
			float nt = Ending::kCut[Ending::kCutCount - 1];
			for (int i = 0; i < Ending::kCutCount; ++i) if (Ending::kCut[i] > G.stateTimer + 0.05f) { nt = Ending::kCut[i]; break; }
			G.stateTimer = nt;
		}
		const float t = G.stateTimer;
		auto cross = [&](float x, float late) { return prevT < x && t >= x && t - x < late; };   // late: 飛ばした時に、遅れて鳴らさない
		if (cross(Ending::kCollapseAt, 1.0f)) PlaySe("se_tunnel_collapse");                     // 入口が崩れる
		if (t > Ending::kCollapseAt && t < Ending::kCollapseAt + 2.6f)
			G.shake = (std::max)(G.shake, 0.55f * (1.0f - (t - Ending::kCollapseAt) / 2.6f));
		if (cross(35.25f, 0.5f)) PlaySe("se_car_door");                                          // 運転席
		if (cross(35.6f, 0.5f)) PlaySe("se_car_door");                                           // 助手席
		if (cross(36.3f, 1.0f)) PlaySe("se_car_drive");                                          // エンジン → 走り去る
		if (cross(Ending::kCut[5], 99.0f)) PlayBgm("bgm_ending");                                // 車が去る所から子守唄
		if (cross(Ending::kGhostIn, 1.5f)) PlaySe("se_ghost");                                   // しずの面影
		if (cross(Ending::kClearAt, 99.0f)) PlaySe("se_clear_title");
		ApplyEndingCam(G);
		return;
	}
	if (G.state == GameState::StageClear)
	{
		G.stateTimer += dt;
		if (G.stateTimer > 1.5f)
		{
			if (L.stage + 1 < StageCount()) StartStage(L.stage + 1);
			else StealthImpl::GoEnding(G);
		}
		return;
	}

	// ---- メモ: 近くのメモを E / X で読む。読んでいる間はゲームを止める ----
	if (G.reading >= 0)
	{
		if (in.interactTap || in.menuOk || in.menuBack)
		{
			const int id = G.reading;
			G.reading = -1; PlaySe("se_paper");
			if (L.flashbackNote >= 0 && id == L.flashbackNote) { G.monoNote = -1; StealthImpl::StartFlashback(G); }   // 所長の日記 → 回想
			else { G.monoNote = id; G.monoT = 0.0f; }                                               // 主人公のひとこと
		}
		return;
	}
	if (G.monoNote >= 0) { G.monoT += dt; if (G.monoT > 5.5f) G.monoNote = -1; }
	G.noteNear = -1;
	{
		float best = 1.6f * 1.6f;
		for (size_t i = 0; i < L.notes.size(); ++i)
		{
			const float dx = L.notes[i].x - G.p.x, dz = L.notes[i].z - G.p.z, d2 = dx * dx + dz * dz;
			if (d2 < best && StealthImpl::HasLOS(G.p.x, G.p.z, L.notes[i].x, L.notes[i].z)) { best = d2; G.noteNear = (int)i; }
		}
		if (G.noteNear >= 0 && in.interactTap)
		{
			G.reading = L.notes[G.noteNear].id;
			if (G.reading >= 0 && G.reading < 32) G.notesRead |= (1u << G.reading);
			PlaySe("se_paper");
			return;
		}
	}

	// ---- プレイヤー ----
	P.yaw = in.yaw;
	bool forcedCrouch = InCrouchZone(P.x, P.z);
	bool wasCrouch = P.crouching;
	P.crouching = in.crouch || forcedCrouch;
	if (P.crouching != wasCrouch) PlaySe("se_crouch");
	if (in.flashToggle) { P.flashlight = !P.flashlight; PlaySe(P.flashlight ? "se_flashlight_on" : "se_flashlight_off"); }

	float sy = std::sin(in.yaw), cy = std::cos(in.yaw);
	float mx = sy * in.forward + cy * in.strafe, mz = cy * in.forward - sy * in.strafe;
	float len = std::sqrt(mx * mx + mz * mz);

	if (P.slowT > 0.0f) P.slowT -= dt;
	if (P.webT > 0.0f) P.webT -= dt;
	if (P.dodgeCd > 0.0f) P.dodgeCd -= dt;
	if (P.invuln > 0.0f) P.invuln -= dt;
	if (P.hurtT > 0.0f) P.hurtT -= dt;
	if (in.dodge && P.dodgeCd <= 0.0f && P.dashT <= 0.0f && !P.crouching && P.webT <= 0.0f)
	{
		float side = in.strafe < -0.1f ? -1.0f : 1.0f;
		P.dashX = cy * side; P.dashZ = -sy * side;
		P.dashT = G.dodgeTime; P.invuln = G.dodgeTime * 0.85f; P.dodgeCd = G.dodgeCool;
		PlaySe("se_dodge");
	}
	bool dashing = P.dashT > 0.0f;
	auto canStand = [&](float x, float z, bool crouch) { return InAny(x, z, crouch) && !WebBlocks(x, z); };
	if (dashing)
	{
		P.dashT -= dt;
		float nx = P.x + P.dashX * G.dodgeSpeed * dt, nz = P.z + P.dashZ * G.dodgeSpeed * dt;
		if (canStand(nx, P.z, false)) P.x = nx;
		if (canStand(P.x, nz, false)) P.z = nz;
	}
	// クモの巣に触れると遅くなる
	{
		bool now = InSlowWeb(P.x, P.z);
		if (now && !P.inWeb) { PlaySe("se_web_stick"); P.webT = 0.9f; }
		if (now) P.webT = 0.9f;
		P.inWeb = now;
	}
	P.moving = len > 0.01f || dashing;
	float speed = P.crouching ? G.crouchSpeed : (in.run ? G.runSpeed : G.walkSpeed);
	if (P.slowT > 0.0f) speed *= 0.45f;
	if (P.webT > 0.0f) speed *= G.webSlow;                     // 巣にからまって遅い(離れても少し残る)
	if (len > 0.01f && !dashing)
	{
		float k = speed * dt / (std::max)(len, 1.0f);
		float nx = P.x + mx * k, nz = P.z + mz * k;
		if (canStand(nx, P.z, P.crouching)) P.x = nx;
		if (canStand(P.x, nz, P.crouching)) P.z = nz;
		// 足音は走っている時だけ(歩く・しゃがむ時は静か)
		const bool runningStep = in.run && !P.crouching;
		if (runningStep)
		{
			P.stepAccum += speed * dt;
			if (P.stepAccum > 1.5f) { P.stepAccum = 0; PlaySe(StepSe()); }
		}
		else P.stepAccum = 1.2f;            // 走り出したら、すぐ1歩目が鳴る
	}
	// 通れない巣: 近くで E を長押しすると切れる(音が出る)
	G.webNear = -1;
	{
		float best = 1.7f;
		for (int i = 0; i < (int)L.webs.size(); ++i)
		{
			const WebDef& w = L.webs[i];
			if (w.decor || !w.block || w.torn) continue;
			float d = PointRectDist(WebRect(w), P.x, P.z);
			if (d < best) { best = d; G.webNear = i; }
		}
		if (G.webNear >= 0)
		{
			WebDef& w = L.webs[G.webNear];
			if (in.interact)
			{
				// 切っている間: 糸が1本ずつ切れる「プツッ」を、間をばらつかせて鳴らす(終わりに近いほど細かく)
				w.snipT -= dt;
				if (w.snipT <= 0.0f)
				{
					static const char* snip[3] = { "se_web_snip_1", "se_web_snip_2", "se_web_snip_3" };
					PlaySe(snip[(int)(Rand01() * 2.999f)]);
					const float k = w.cut / (std::max)(0.01f, G.webCutTime);
					w.snipT = (0.30f + 0.22f * Rand01()) * (1.0f - 0.45f * k);
					G.shake = (std::max)(G.shake, 0.06f);                 // 糸を引っぱる手ごたえ(ごく小さく)
				}
				w.cut += dt;
				if (w.cut >= G.webCutTime)
				{
					w.torn = true; w.tornT = 0.0f; G.webNear = -1;
					PlaySe("se_web_tear");                                 // ブツッと切れる
					G.shake = (std::max)(G.shake, 0.22f);
				}
			}
			else { w.cut = (std::max)(0.0f, w.cut - dt * 2.0f); w.snipT = 0.0f; }
		}
	}
	for (WebDef& w : L.webs) if (w.torn && w.tornT < 1.0f) w.tornT += dt;     // ちぎれて消えていく演出の時間
	const bool cutting = (G.webNear >= 0 && in.interact);
	P.noiseRadius = cutting ? (std::max)(G.webCutNoise, P.noiseRadius)
		: (!P.moving ? 0.0f : (P.crouching ? G.hearCrouch : ((in.run || dashing) ? G.hearRun : G.hearWalk)));
	float eyeTarget = P.crouching ? 1.0f : 1.8f;
	P.eye += (eyeTarget - P.eye) * (std::min)(1.0f, dt * 10.0f);

	for (size_t i = 0; i < L.walk.size(); ++i) if (!G.seen[i] && PointRectDist(L.walk[i], P.x, P.z) < 8.0f) G.seen[i] = 1;

	// 出口
	if (InRect(L.exitRect, P.x, P.z))
	{
		G.state = GameState::StageClear; G.stateTimer = 0; PlaySe("se_stage_clear"); return;
	}

	// ---- 敵の出現(ステージごとに決まった数) ----
	if (!G.boss.active)
	{
		for (size_t i = 0; i < L.spawns.size() && i < G.spawnT.size(); ++i)
		{
			if (G.spawnT[i] < 0.0f) continue;                                   // 出現済み
			const SpawnDef& d = L.spawns[i];
			if (d.needNote >= 0)                                                 // メモを読んで閉じたら出る
			{
				if ((G.notesRead & (1u << d.needNote)) && G.reading < 0) G.spawnOn[i] = 1;
			}
			else
			{
				const bool immediate = (d.trig.x1 <= d.trig.x0);
				if (immediate || InRect(d.trig, P.x, P.z)) G.spawnOn[i] = 1;
			}
			if (!G.spawnOn[i]) continue;
			G.spawnT[i] += dt;
			if (G.spawnT[i] >= d.delay) { SpawnEnemy(G, L, d, (int)i); G.spawnT[i] = -1.0f; }
		}
	}
	// 大水路: ある程度進むと、吊るされていた頭蓋骨が目覚める(ムービー)
	if (L.hasHallWake && !G.hallWoken && InRect(L.hallTrig, P.x, P.z))
	{
		bool any = false; for (const EnemyData& E : G.enemies) if (E.active && E.dormant) { any = true; break; }
		if (any) { StealthImpl::StartCinematic(G, 2, 9.2f, false); PlaySe("se_boss_appear"); return; }
	}
	// 研究室の中ほどでラスボスが降りてくる
	if (L.hasBoss && !G.boss.active && InRect(L.bossTrigger, P.x, P.z)) { StartBoss(); StealthImpl::StartBossCinematic(G, L); return; }
	if (G.boss.active)
	{
		UpdateBoss(G, L, dt);
		if (G.state == GameState::Devoured) return;
		SetBgm(L.bgmBoss);
		return;
	}

	// ---- 敵の更新 ----
	G.maxAware = 0.0f; G.anyChase = false; G.nearestDist = 99.0f;
	for (EnemyData& E : G.enemies)
	{
		if (!E.active) continue;
		UpdateEnemy(G, L, E, dt);
		if (G.state == GameState::Devoured) return;
		if (E.dormant) continue;
		G.maxAware = (std::max)(G.maxAware, E.awareness);
		if (E.mode == EnemyMode::Chase) G.anyChase = true;
		G.nearestDist = (std::min)(G.nearestDist, E.distToPlayer);
	}
	// すれ違い: 向かい合ったら、ぶつかる前に「あとから来た側」が横へ半歩ずれて通る。
	//   横が壁なら反対側へ。それでも重なり続けたら、少しの間だけ互いをすり抜ける(詰まって回り続けないように)
	for (EnemyData& E : G.enemies) E.crowdT = (std::max)(0.0f, E.crowdT - dt * 0.5f);
	for (size_t i = 0; i < G.enemies.size(); ++i) for (size_t j = i + 1; j < G.enemies.size(); ++j)
	{
		EnemyData& a = G.enemies[i]; EnemyData& b = G.enemies[j];
		if (a.dormant || b.dormant) continue;
		if (a.surf >= 6 || b.surf >= 6) continue;
		if (OnWallOrCeil(a) != OnWallOrCeil(b)) continue;
		if (a.ghostT > 0.0f || b.ghostT > 0.0f) continue;
		const float ddx = b.x - a.x, ddz = b.z - a.z, d2 = ddx * ddx + ddz * ddz;
		if (d2 >= 2.8f || d2 <= 1e-6f) continue;
		const float d = std::sqrt(d2);
		const float ux = ddx / d, uz = ddz / d;
		// 譲る側: 識別番号が大きいほう。ただし片方だけが相手に向かっているなら、向かっている側が譲る
		const float aToward = std::sin(a.yaw) * ux + std::cos(a.yaw) * uz;
		const float bToward = -(std::sin(b.yaw) * ux + std::cos(b.yaw) * uz);
		EnemyData* yl = (a.id > b.id) ? &a : &b;
		if (aToward > 0.3f && bToward <= 0.3f) yl = &a;
		else if (bToward > 0.3f && aToward <= 0.3f) yl = &b;
		const float tow = (yl == &a) ? aToward : bToward;
		if (tow > -0.1f)       // 相手のほうへ進んでいる時だけ、横へ半歩よける
		{
			const float rx = std::cos(yl->yaw), rz = -std::sin(yl->yaw);        // 進行方向の右
			const float v = (1.0f + (1.7f - d) * 1.6f) * dt;                      // 近いほど速くずれる
			float sgn = ((yl == &a ? (-ux * rz + uz * rx) : (ux * rz - uz * rx)) >= 0.0f) ? -1.0f : 1.0f;   // 相手から遠ざかる側
			const float probe = 0.45f;
			if (!NavGrid::EnemyCan(L.walk, yl->x + rx * sgn * probe, yl->z + rz * sgn * probe)) sgn = -sgn;
			if (NavGrid::EnemyCan(L.walk, yl->x + rx * sgn * probe, yl->z + rz * sgn * probe))
			{ yl->x += rx * sgn * v; yl->z += rz * sgn * v; yl->gait += dt * 5.0f; }
		}
		if (d2 < 0.64f)       // それでも重なったら、押し離す
		{
			const float push = (0.8f - d) * 0.5f, nx = ux * push, nz = uz * push;
			if (NavGrid::EnemyCan(L.walk, a.x - nx, a.z - nz)) { a.x -= nx; a.z -= nz; }
			if (NavGrid::EnemyCan(L.walk, b.x + nx, b.z + nz)) { b.x += nx; b.z += nz; }
			a.crowdT += dt * 1.5f; b.crowdT += dt * 1.5f;
			if (a.crowdT > 0.9f || b.crowdT > 0.9f) { a.ghostT = b.ghostT = 1.5f; a.crowdT = b.crowdT = 0.0f; }
		}
	}
	// ---- BGM: 追跡中は敵専用BGM ----
	SetBgm(G.anyChase ? L.bgmChase : L.bgm);
}
