#pragma once
// ============================================================================
// LevelLayout.h ― ステージ定義(3ステージ)と、部品の並べ方ヘルパー(ヘッダのみ)
//   座標系: エンジン側(左手系 / +Z が奥 / Y が上)。モデルは flip=true・スケール1.0で読み込む前提。
//   部品の向き dir : 0=+Z 1=+X 2=-Z 3=-X  (yaw = dir * 90度)
// ============================================================================
#include <vector>
#include <string>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <functional>

struct LevelPiece { std::string model; float x, y, z; float yawDeg; float lum; };
struct Vec2f      { float x, z; };

struct WalkRect
{
	float x0, z0, x1, z1;
	bool  enemyBlocked = false;   // true: プレイヤー専用(敵は入れない)
	bool  needCrouch   = false;   // true: しゃがんでいる時だけ入れる
	float ceilH        = 3.6f;    // 天井の高さ(クモが天井に張りつく高さ)
	float wallExtra[4] = { 0, 0, 0, 0 };   // 広い水路用: 歩ける所の端(x0,x1,z0,z1)から本物の壁までの距離(クモが壁を上る横の距離に足す)
};

// 敵(クモ)の出現定義。trig に入ると出る(trig が空なら最初から居る)
struct SpawnDef
{
	Vec2f    pos = { 0, 0 };
	WalkRect trig = { 0, 0, 0, 0 };
	bool  chase   = false;     // 追跡状態で出る
	bool  ceiling = false;     // 天井に張りついて待ち伏せ(近づくと落ちてくる)/ 追跡なら天井を走ってくる
	float delay   = 0.0f;      // trig に入ってから出るまでの秒数
	int   variant = 0;         // 見た目の種類(0:通常 1:白い個体)
	bool  emerge = false;      // 水の中から這い出てくる(下水道)
	bool  dormant = false;     // 頭蓋骨だけが糸で吊られた状態で出る(目覚めのムービーで襲ってくる)
	float hangY = 4.0f;        // 吊られている頭蓋骨の高さ
	float anchorY = 0.0f;      // 糸の根元(天井)の高さ
	int   needNote = -1;       // このメモを読んで閉じたら出る(trig の代わり)。-1 なら使わない
};
// クモの巣。axis 0: 通路をX方向にふさぐ幕(Z方向の移動を邪魔する) / 1: Z方向にふさぐ幕
//   block=false: 触れると一時的に遅くなる   block=true: 通れない(Eを長押しで切れる)
struct WebDef
{
	float x = 0, z = 0, w = 3.0f, h = 3.0f;
	int   axis = 0;
	bool  block = false;
	float cut = 0.0f;          // 切断の進み(秒) ※実行時
	bool  torn = false;        // 切れた ※実行時
	float tornT = 0.0f;        // 切れてからの時間(ちぎれて消えていく演出) ※実行時
	float snipT = 0.0f;        // 切っている間の「プツッ」の間隔 ※実行時
	// 飾りの巣(当たり判定なし): kind 0=幕(通常) / 1=壁の角の扇形 / 2=天井いっぱいの円網。pitch 1=天井に水平。hubSide: 扇の要が右(1)か左(0)か
	bool  decor = false;
	int   kind = 0;
	int   pitch = 0;
	float y = 0.02f;           // 巣の下端の高さ(天井用は天井の高さ)
	int   hubSide = 0;
};
// 飾り(頭蓋骨・骨・卵・まゆ)。type 0=頭蓋骨 1=骨 2=卵 3=まゆ(天井からぶら下がる)
struct PropDef { int type = 0; float x = 0, y = 0, z = 0, yaw = 0, scale = 1.0f, tilt = 0.0f; };   // 0 頭蓋骨 1 骨 2 卵 3 繭 4 ベッド 5 本棚 6 椅子 7 書類の山 8 棚(低い)
struct Lamp { float x, y, z; float r, g, b; float range; bool flicker; int kind = 0; float phase = 0.0f; };   // kind 0 = 天井の非常灯(下向き) / 1 = 火(ろうそく・ランタン。全方向・ゆらぐ)
// 隠れ場所の火(ろうそく・ランタン)。y = 置いてある面の高さ。kind 0 = ろうそく3本 / 1 = ランタン
struct FireDef { float x, y, z; int kind; float phase; };
constexpr float kFireFlameY = 0.17f;           // 置いた面から炎の根もとまで(ろうそく・ランタン共通)
inline float& FireTime() { static float t = 0.0f; return t; }   // 火のゆらぎの時計(描画と画面の光のにじみで同じ時間を使う)
// 火のゆらぎ: 明るさ(0.6〜1.05くらい)と、炎の位置のゆれ(数cm。影がゆらめく)
inline void FireFlicker(float t, float ph, float& bright, float& dx, float& dy, float& dz)
{
	bright = 0.80f + 0.10f * std::sin(t * 11.0f + ph) + 0.07f * std::sin(t * 23.7f + ph * 2.0f) + 0.05f * std::sin(t * 41.3f + ph * 3.1f);
	if (std::sin(t * 0.73f + ph * 1.9f) > 0.96f) bright *= 0.72f + 0.2f * std::sin(t * 30.0f);      // ときどき風で炎が伏せる
	dx = 0.018f * std::sin(t * 9.1f + ph) + 0.008f * std::sin(t * 21.0f + ph * 2.3f);
	dz = 0.018f * std::sin(t * 7.3f + ph * 1.7f) + 0.008f * std::sin(t * 17.0f + ph);
	dy = 0.012f * std::sin(t * 13.0f + ph * 0.7f);
}
struct NoteDef { float x, z, y, yaw; int id; };     // メモ(机の上)。id → NoteTexts.h の文章
struct NoteSpot { float x, z, yaw; };              // メモを置ける小部屋の机の位置
struct SpiderlingDef                // 巣にとまっている小さな頭蓋骨の子グモ(web 番号の巣の、u,v の位置)
{
	int web; float u, v, ang, scale, phase;
	// 実行時: 近づくと巣の上を逃げて、巣の外へ消える。しばらく離れていると戻ってくる
	float cu = -1.0f, cv = 0.0f, cang = 0.0f;   // いまの位置と向き(cu < 0 なら最初の位置)
	bool  fleeing = false, hidden = false;
	float hideT = 0.0f;
};
// 巣のメッシュ(web.obj)の膨らみ: z = 0.1 * (sin(pi u) sin(pi v))^0.7。描く時は大きさに合わせて WebKz 倍する
inline float WebBulge(float u, float v)
{
	const float s = std::sin(3.14159265f * u) * std::sin(3.14159265f * v);
	return s > 0.0f ? 0.1f * std::pow(s, 0.7f) : 0.0f;
}
inline float WebKz(float w, float h) { const float m = (w < h ? w : h); const float k = 0.12f * m / 0.1f; return k < 1.0f ? 1.0f : (k > 7.0f ? 7.0f : k); }   // 天井の大きな巣でも、たるみは 0.9m まで
constexpr float kWebLayerMul[3] = { 0.70f, 1.0f, 1.30f };   // 3枚の巣の膨らみの違い(ふわっと厚みが出る)
constexpr float kWebLayerOff[3] = { -0.05f, 0.0f, 0.05f };

struct StageData
{
	std::string name, bgm, bgmChase, ambientSe, stepSe;     // 表示名 / BGM / 追跡BGM / 環境音SE / 足音SE
	std::vector<LevelPiece> pieces;
	std::vector<WalkRect>   walk;
	float startX = 0, startZ = 0, startYawDeg = 0;
	std::vector<SpawnDef> spawns;             // 敵の出現(ステージごとに数が決まっている)
	std::vector<WebDef>   webs;               // クモの巣
	std::vector<PropDef>  props;              // 飾り(頭蓋骨・卵など)
	bool  hasHub = false; float hubX = 0, hubZ = 0;   // ボスが出てくる天井の巣の中心
	std::vector<Lamp>     lamps;              // 非常灯(スポット)と火の灯り
	std::vector<FireDef>  fires;              // 隠れ場所のろうそく・ランタン(見た目。灯りは lamps の kind=1)
	std::vector<Vec2f> patrol;                // 巡回ポイント
	bool patrolLoop = false;                  // true: ぐるぐる周回 / false: 往復
	WalkRect exitRect = { 0, 0, 0, 0 };       // 出口
	float enemyWalk = 1.8f, enemyChase = 3.6f; // 敵の速度[m/s]
	// --- 追加イベント ---
	std::string bgmBoss = "bgm_boss";         // ラスボス戦のBGM
	bool     hasBoss = false;                 // ここに入るとラスボスが出現する(地下施設の研究室)
	WalkRect bossTrigger = { 0, 0, 0, 0 };
	float    bossCeil = 4.0f;                 // ボスが降りてくる天井の高さ
	// --- ムービー ---
	bool     hasIntro = false;                // 面の最初に、クモが通り過ぎるムービーを出す
	std::vector<Vec2f> introPath;             // 通り過ぎるクモの通り道
	float    introSpeed = 2.0f;
	int      introPauseIdx = -1;              // この番号の点に着いたら止まってこちらを見る(-1で止まらない)
	float    introPauseT = 1.2f;
	std::vector<float> introS;                // 各点の壁の高さ(0:床 .. 1:天井)。空なら床だけ
	float    introSide = 1.0f, introWallDist = 1.6f;   // 這い上がる壁の側(+1:進行方向の右)と、壁までの距離
	int      introVariant = 0;                // 0:通常 2:地下施設の大型個体
	float    introDur = 14.0f;
	bool     introCamSet = false; float introCamX = 0, introCamZ = 0;   // ムービーのカメラ位置(未設定ならスタート位置)
	bool     waterSpiders = false;            // 下水道: クモが水にもぐって進み、水から這い出る
	float    introYawLimit = 50.0f;           // 冒頭ムービーで、カメラが正面から振り向ける角度(度)。横の壁を向かないように
	// --- プロローグ(トンネルの入口で警備員から話を聞く) ---
	bool     hasPrologue = false;
	float    guardX = 0, guardZ = 0;          // 警備員の位置
	float    tapeZ = 0;                       // 立入禁止テープの位置(トンネルの幅いっぱいに張る)
	float    proStartX = 0, proStartZ = 0, proStopX = 0, proStopZ = 0;   // 歩き始め / 警備員の前で止まる位置
	// --- メモ ---
	std::vector<NoteDef>  notes;
	std::vector<NoteSpot> noteSpots;          // 小部屋の机の位置(建てる時に集める)
	std::vector<SpiderlingDef> spiderlings;   // 巣にとまっている子グモ(飾り)
	int      flashbackNote = -1;              // このメモを読み終えると回想が始まる(責任者の家: 所長の日記)
	bool     isHouse = false;                 // 責任者の家(敵なし・出口なし。日記を読むとエンディングへ)
	bool     hasHallWake = false;             // 大水路: 吊るされた頭蓋骨が目覚めるムービー
	WalkRect hallTrig = { 0, 0, 0, 0 };
};

struct LevelData : StageData
{
	int   stage = 0;
	bool  walkMode = true, cursorLock = true;
	float ambientLevel = 0.35f;   // 全体の明るさ(暗さ調整)
	float flicker = 0.10f;        // ライトのちらつき量
};
inline LevelData& Level() { static LevelData d; return d; }

namespace LevelBuild
{
	constexpr float kHalfW = 1.5f;      // 通路の歩行幅(内壁は±1.7)
	struct Cursor { float x, z; int dir; };

	inline void Rot(int dir, float lx, float lz, float& wx, float& wz)
	{
		static const int c[4] = { 1, 0, -1, 0 }, s[4] = { 0, 1, 0, -1 };
		wx = lx * c[dir] + lz * s[dir];
		wz = -lx * s[dir] + lz * c[dir];
	}
	inline void Piece(const char* m, float x, float y, float z, int dir, float lum = 1.0f)
	{
		Level().pieces.push_back({ m, x, y, z, dir * 90.0f, lum });
	}
	inline WalkRect WorldRect(float ox, float oz, int dir, float lx0, float lz0, float lx1, float lz1)
	{
		float ax, az, bx, bz;
		Rot(dir, lx0, lz0, ax, az);
		Rot(dir, lx1, lz1, bx, bz);
		WalkRect r;
		r.x0 = ox + (ax < bx ? ax : bx); r.x1 = ox + (ax < bx ? bx : ax);
		r.z0 = oz + (az < bz ? az : bz); r.z1 = oz + (az < bz ? bz : az);
		return r;
	}
	inline bool& BlockFlag() { static bool b = false; return b; }   // true の間に作った通路は、すべて敵が入れない(プレイヤー専用)
	inline bool& WaterFlag() { static bool b = false; return b; }   // true の間に作った通路の床には水を張る
	inline float& CeilVal() { static float c = 3.6f; return c; }    // いま作っている通路の天井の高さ
	inline void Water(const char* model, float x, float z, int dir, float lum, float y = 0.08f)
	{
		Level().pieces.push_back({ model, x, y, z, dir * 90.0f, lum });
	}
	inline void Walk(float ox, float oz, int dir, float lx0, float lz0, float lx1, float lz1,
		bool blocked = false, bool crouch = false)
	{
		WalkRect r = WorldRect(ox, oz, dir, lx0, lz0, lx1, lz1);
		r.enemyBlocked = blocked || BlockFlag(); r.needCrouch = crouch; r.ceilH = CeilVal();
		Level().walk.push_back(r);
	}
	inline void Mark(const Cursor& c) { Level().patrol.push_back({ c.x, c.z }); }
	// クモの巣(通路を横切る幕)。x,z は幕の中心
	inline void Web(float x, float z, int axis, float w, bool block = false, float h = 3.0f)
	{
		WebDef d; d.x = x; d.z = z; d.axis = axis; d.w = w; d.h = h; d.block = block;
		Level().webs.push_back(d);
	}
	// 飾りの巣(当たり判定なし)
	inline void WebFan(float x, float z, int axis, float w, float h, int hubSide, float y = 0.02f)
	{
		WebDef d; d.x = x; d.z = z; d.axis = axis; d.w = w; d.h = h; d.decor = true; d.kind = 1; d.hubSide = hubSide; d.y = y;
		Level().webs.push_back(d);
	}
	inline void WebCeil(float x, float z, float w, float d_, float ceilY)
	{
		WebDef d; d.x = x; d.z = z; d.axis = 0; d.w = w; d.h = d_; d.decor = true; d.kind = 2; d.pitch = 1; d.y = ceilY - 0.06f;
		Level().webs.push_back(d);
	}
	inline void Prop(int type, float x, float y, float z, float yaw, float scale, float tilt = 0.0f)
	{
		PropDef p; p.type = type; p.x = x; p.y = y; p.z = z; p.yaw = yaw; p.scale = scale; p.tilt = tilt;
		Level().props.push_back(p);
	}
	// カーソルの局所座標(lx 右, lz 前)に、通路をふさぐ幕を置く
	inline void WebAt(const Cursor& c, float lx, float lz, float w, bool block = false, float h = 3.0f)
	{
		float dx, dz; Rot(c.dir, lx, lz, dx, dz);
		Web(c.x + dx, c.z + dz, (c.dir % 2 == 0) ? 0 : 1, w, block, h);
	}
	inline void Spawn(float x, float z, bool chase = false, bool ceiling = false, int variant = 0)
	{
		SpawnDef d; d.pos = { x, z }; d.chase = chase; d.ceiling = ceiling; d.variant = variant; Level().spawns.push_back(d);
	}
	// 頭蓋骨だけが天井から糸で吊られている敵(trig に入ると現れる。目覚めるまで動かない)
	inline void SpawnDormant(const WalkRect& t, float x, float z, float hangY, float anchorY)
	{
		SpawnDef d; d.pos = { x, z }; d.trig = t; d.dormant = true; d.hangY = hangY; d.anchorY = anchorY; Level().spawns.push_back(d);
	}
	// 壁ぎわの隅の糸(通路の両側の壁に、天井の角から扇形に張る)。c から n ブロック分
	inline void WallFans(const Cursor& c, int n, int startSide = 1)
	{
		const float ch = CeilVal();
		for (int i = 0; i < n; ++i)
		{
			const float s = ((i + (startSide > 0 ? 0 : 1)) % 2 == 0) ? 1.0f : -1.0f;
			float dx, dz; Rot(c.dir, s * 1.6f, 4.0f * i + 2.0f, dx, dz);
			const int axis = (c.dir % 2 == 0) ? 1 : 0;
			WebFan(c.x + dx, c.z + dz, axis, 3.4f, ch + 0.1f, (i % 2), 0.02f);
		}
	}
	// 隠し部屋の目印: 奥の小部屋に、うっすら青緑の安全灯をともす
	inline void SafeLamp(float x, float z, float y = 2.7f)
	{
		Level().lamps.push_back({ x, y, z, 0.25f, 0.85f, 0.72f, 6.5f, false });
	}
	inline void SpawnEmerge(const WalkRect& t, float x, float z, float delay = 0.0f)
	{
		SpawnDef d; d.pos = { x, z }; d.trig = t; d.emerge = true; d.delay = delay; Level().spawns.push_back(d);
	}
	inline void SpawnTrig(const WalkRect& t, float x, float z, bool chase = false, bool ceiling = false, float delay = 0.0f, int variant = 0)
	{
		SpawnDef d; d.pos = { x, z }; d.trig = t; d.chase = chase; d.ceiling = ceiling; d.delay = delay; d.variant = variant; Level().spawns.push_back(d);
	}

	// 決まった乱数(毎回同じ配置になる)
	inline float Rnd(unsigned& seed) { seed = seed * 1664525u + 1013904223u; return (float)((seed >> 8) & 0xFFFF) / 65535.0f; }

	// --- 直線(4m) n個。rib: 1=石の補強アーチ(各ブロックの中央) / 2=鉄のリブ(つなぎ目) / 3=両方 ---
	inline void Straight(Cursor& c, int n, float lum = 1.0f, int rib = 0)
	{
		for (int i = 0; i < n; ++i)
		{
			Piece("sewer_01", c.x, 0, c.z, c.dir, lum);
			Walk(c.x, c.z, c.dir, -kHalfW, -0.05f, kHalfW, 4.05f);
			float mx, mz; Rot(c.dir, 0, 2, mx, mz);
			if (rib & 1) Piece("support_02", c.x + mx, 0, c.z + mz, c.dir, lum);
			if (rib & 2) Piece("support_01", c.x, 0, c.z, c.dir, lum);
			if (WaterFlag()) Water("water_s", c.x, c.z, c.dir, lum);
			float dx, dz; Rot(c.dir, 0, 4, dx, dz);
			c.x += dx; c.z += dz;
		}
	}
	// --- 排水管つきの直線(4m)。side=-1:左 / +1:右 の壁から太い排水管が出ている ---
	inline void PipeStraight(Cursor& c, int side, float lum = 1.0f)
	{
		if (side <= 0) Piece("sewer-pipe", c.x, 0, c.z, c.dir, lum);
		else { float dx, dz; Rot(c.dir, 0, 4, dx, dz); Piece("sewer-pipe", c.x + dx, 0, c.z + dz, (c.dir + 2) % 4, lum); }
		if (WaterFlag()) Water("water_s", c.x, c.z, c.dir, lum);
		Walk(c.x, c.z, c.dir, -kHalfW, -0.05f, kHalfW, 4.05f);
		float dx, dz; Rot(c.dir, 0, 4, dx, dz);
		c.x += dx; c.z += dz;
	}
	// --- 飾り: 瓦礫の山 / 床のしみ / 壁沿いの配管 ---
	inline void Debris(const Cursor& c, float lx, float lz, float lum = 0.6f, int turn = 0)
	{
		float dx, dz; Rot(c.dir, lx, lz, dx, dz);
		Piece("brick_debris", c.x + dx, 0.3f, c.z + dz, (c.dir + turn) % 4, lum);
	}
	inline void Stain(const Cursor& c, float lx, float lz, float lum = 0.6f, int turn = 0)
	{
		float dx, dz; Rot(c.dir, lx, lz, dx, dz);
		Piece("decal_001", c.x + dx, 0.03f, c.z + dz, (c.dir + turn) % 4, lum);
	}
	// --- 大水路ホール: 小さな下水道 → 大きな水路(幅10m・高さ10m) → 小さな下水道 ---
	//   n 個の水路ブロック(8m)を並べ、両端にアーチ穴つきの壁を置く。
	//   歩けるのは中央の溝(実測で x=-2.4〜1.9 の約4.3m)。水を張る
	inline void BigHall(Cursor& c, int n, float lum = 0.5f)
	{
		Piece("small_to_big_sewer", c.x, 0, c.z, c.dir, lum);                    // 入口の壁(厚みは手前側)
		Piece("fill_hall_end", c.x, 0, c.z, c.dir, lum);                         // 入口の壁の上(高さ7m〜天井)のすき間をふさぐ
		const Cursor h0 = c;                                                      // 大水路の入口(巣の位置の基準)
		for (int i = 0; i < n; ++i)
		{
			float dx, dz; Rot(c.dir, 0, 8.0f * (i + 1), dx, dz);                 // 水路ブロックは終端側を原点にして置く
			Piece((i % 2 == 0) ? "_big_sewer_extend_1" : "big_sewer_extend_2", c.x + dx, 0, c.z + dz, c.dir, lum);
			float wx, wz; Rot(c.dir, 0, 8.0f * i, wx, wz);
			Water("water_h", c.x + wx, c.z + wz, c.dir, lum, 0.35f);
		}
		{ float sv = CeilVal(); CeilVal() = 8.6f;
		  Walk(c.x, c.z, c.dir, -2.1f, -0.05f, 1.65f, 8.0f * n + 0.05f); CeilVal() = sv;
		  // 本物の壁は歩ける所より外側(左 約2.8m・右 約3.2m)。クモが壁を上る距離に足す
		  WalkRect& hr = Level().walk.back();
		  float ax, az, bx, bz; Rot(c.dir, -1.0f, 0.0f, ax, az); Rot(c.dir, 1.0f, 0.0f, bx, bz);
		  auto edgeOf = [](float vx, float vz) { return (std::fabs(vx) > 0.5f) ? (vx < 0 ? 0 : 1) : (vz < 0 ? 2 : 3); };
		  hr.wallExtra[edgeOf(ax, az)] = 2.8f; hr.wallExtra[edgeOf(bx, bz)] = 3.2f; }
		float ex, ez; Rot(c.dir, 0, 8.0f * n, ex, ez);
		c.x += ex; c.z += ez;
		Piece("small_to_big_sewer", c.x, 0, c.z, (c.dir + 2) % 4, lum);          // 出口の壁(厚みは奥側)
		Piece("fill_hall_end", c.x, 0, c.z, (c.dir + 2) % 4, lum);               // 出口の壁の上のすき間をふさぐ
		// ---- 巨大なクモの巣: 天井いっぱいの円網 / 両端の壁の上に張った大きな幕 / 天井の角の扇 ----
		const int ax = (h0.dir % 2 == 0) ? 0 : 1;                               // 水路を横切る向き
		const float L = 8.0f * n;
		for (int k = 0; k < (n + 1) / 2; ++k)
		{
			float wx, wz; Rot(h0.dir, -0.2f, 8.0f + 16.0f * k, wx, wz);
			WebCeil(h0.x + wx, h0.z + wz, 7.0f, 15.0f, 9.5f);
		}
		for (int e = 0; e < 2; ++e)
		{
			const float lz = e == 0 ? 1.2f : L - 1.2f;
			float wx, wz; Rot(h0.dir, -0.2f, lz, wx, wz);
			WebDef d; d.x = h0.x + wx; d.z = h0.z + wz; d.axis = ax; d.w = 9.6f; d.h = 5.2f; d.decor = true; d.kind = 0; d.y = 4.6f;   // 頭より高い所の幕(通れる)
			Level().webs.push_back(d);
			for (int sd = 0; sd < 2; ++sd)
			{
				float fx, fz; Rot(h0.dir, sd ? 3.6f : -3.9f, e == 0 ? 2.5f : L - 2.5f, fx, fz);
				WebFan(h0.x + fx, h0.z + fz, ax ^ 1, 4.5f, 4.5f, sd, 5.0f);
			}
		}
	}
	// --- 鉄格子の隠し部屋(下水道): 枝の口に格子の戸を置き、奥は敵が入れない。戸の隙間は人が通れる幅だけ ---
	inline void BarredAlcove(const Cursor& b, float lum = 0.3f)
	{
		Piece("metal_bars_with_door", b.x, 0, b.z, b.dir, lum);
		bool saved = BlockFlag(); BlockFlag() = true;
		Piece("sewer_01", b.x, 0, b.z, b.dir, lum);
		Walk(b.x, b.z, b.dir, -kHalfW, -0.05f, kHalfW, 4.05f);
		float dx, dz; Rot(b.dir, 0, 4, dx, dz);
		Piece("sewer-end", b.x + dx, 0, b.z + dz, b.dir, lum);
		Walk(b.x + dx, b.z + dz, b.dir, -kHalfW, -0.05f, kHalfW, 3.5f);
		if (WaterFlag()) Water("water_s", b.x, b.z, b.dir, lum);
		BlockFlag() = saved;
		Cursor d = { b.x + dx, b.z + dz, b.dir };
		Debris(d, 0.9f, 1.0f, lum, 1);
		{ float lx, lz; Rot(d.dir, 0, 2.0f, lx, lz); SafeLamp(d.x + lx, d.z + lz); }         // 隠し部屋の目印の灯り
		{ float nx, nz; Rot(d.dir, -0.95f, 1.8f, nx, nz); Level().noteSpots.push_back({ d.x + nx, d.z + nz, d.dir * 1.5707963f }); }   // 机(メモ)
	}
	// --- 戸口の壁の隠し部屋(トンネル): 枝の口 → 通路4m → 戸口つきの壁(幅1.4m) → 奥の小部屋。奥は敵が入れない ---
	//   戻り値: 戸口の位置(クモの巣を張る用)
	inline Cursor DoorAlcove(const Cursor& b, float lum = 0.4f, bool doorWall = true)
	{
		Piece("sewer_01", b.x, 0, b.z, b.dir, lum);                          // 枝の通路(4m)
		Walk(b.x, b.z, b.dir, -kHalfW, -0.05f, kHalfW, 4.05f);
		{	// 石のアーチ: 枝の口(本線から見える所)と通路の中ほどに置き、横が抜けて見えないようにする
			float ax, az, bx, bz;
			Rot(b.dir, 0, 0.35f, ax, az); Rot(b.dir, 0, 2.0f, bx, bz);
			Piece("support_02", b.x + ax, 0, b.z + az, b.dir, lum);
			Piece("support_02", b.x + bx, 0, b.z + bz, b.dir, lum);
		}
		float dx, dz; Rot(b.dir, 0, 4, dx, dz);
		Cursor m = { b.x + dx, b.z + dz, b.dir };                            // ここから先が戸口の壁つきの区画
		float ox, oz; Rot(m.dir, 2.0f, 2.0f, ox, oz);                        // 戸口の壁を奥側に向けて置く(原点は局所 x=+2, z=+2)
		Piece("sewer_01", m.x, -0.012f, m.z, m.dir, lum * 0.9f);              // 戸口の壁のまわり(左右・上)をふさぐ通路。これが無いと横が抜けて見える
		if (doorWall) Piece("sewer-door", m.x + ox, 0, m.z + oz, (m.dir + 2) % 4, lum);   // 戸口の壁(無しにすると、通路がそのまま奥の部屋へつながる)
		Walk(m.x, m.z, m.dir, -kHalfW, -0.05f, kHalfW, 3.6f);                // 壁の手前(敵も来られる)
		bool saved = BlockFlag(); BlockFlag() = true;
		if (doorWall) Walk(m.x, m.z, m.dir, -0.7f, 3.5f, 0.7f, 4.5f);        // 戸口(幅1.4m)
		else          Walk(m.x, m.z, m.dir, -kHalfW, 3.5f, kHalfW, 4.5f);    // 壁なし: 通路の幅いっぱい(ここから先は敵が入れない)
		float ex, ez; Rot(m.dir, 0, 4, ex, ez);
		Cursor r = { m.x + ex, m.z + ez, m.dir };
		Piece("sewer-end", r.x, 0, r.z, r.dir, lum * 0.8f);                  // 奥の小部屋
		Walk(r.x, r.z, r.dir, -kHalfW, -0.05f, kHalfW, 3.5f);
		BlockFlag() = saved;
		Cursor d = r; Debris(d, 0.9f, 2.6f, lum, 1);
		{ float lx, lz; Rot(r.dir, 0, 2.0f, lx, lz); SafeLamp(r.x + lx, r.z + lz); }        // 隠し部屋の目印の灯り
		{ float nx, nz; Rot(r.dir, -0.95f, 2.2f, nx, nz); Level().noteSpots.push_back({ r.x + nx, r.z + nz, r.dir * 1.5707963f }); }   // 机(メモ)
		return Cursor{ m.x, m.z, m.dir };
	}
	// --- 配管の装飾(下の PipeRun) は後ろにある ---

	// --- 行き止まり(4m) / プレイヤー専用の隠し部屋(敵は入れない) ---
	inline void DeadEnd(Cursor& c, float lum = 1.0f, bool walkable = true)
	{
		Piece("sewer-end", c.x, 0, c.z, c.dir, lum);
		if (walkable) Walk(c.x, c.z, c.dir, -kHalfW, -0.05f, kHalfW, 3.5f);
	}
	inline void SafeRoom(Cursor& c, float lum = 0.4f)
	{
		Piece("sewer-end", c.x, 0, c.z, c.dir, lum);
		Walk(c.x, c.z, c.dir, -kHalfW, -0.05f, kHalfW, 3.5f, true, false);
	}
	// --- 匍匐の土管(2m × n)。しゃがまないと入れず、敵も入れない ---
	inline void CrawlPipes(Cursor& c, int n, float lum = 0.5f)
	{
		for (int i = 0; i < n; ++i)
		{
			float dx, dz; Rot(c.dir, 0, 2.0f * (i + 1), dx, dz);   // huge_pipe は局所-Z側へ伸びる
			Piece("huge_pipe", c.x + dx, 1.15f, c.z + dz, c.dir, lum);
		}
		Walk(c.x, c.z, c.dir, -0.9f, -0.05f, 0.9f, 2.0f * n + 0.05f, true, true);
		float dx, dz; Rot(c.dir, 0, 2.0f * n, dx, dz);
		c.x += dx; c.z += dz;
	}
	// --- 配管の装飾 ---
	inline void PipeRun(const char* model, float sx, float sz, int dir, float lx, float y,
		int count, float step, float lum)
	{
		for (int i = 0; i < count; ++i)
		{
			float dx, dz; Rot(dir, lx, i * step, dx, dz);
			Piece(model, sx + dx, y, sz + dz, dir, lum);
		}
	}
	// --- 左折 / 右折 (sewer-corner) ---
	inline void TurnLeft(Cursor& c, float lum = 1.0f)
	{
		float dx, dz; Rot(c.dir, 2, -2, dx, dz);
		float ox = c.x - dx, oz = c.z - dz;
		Piece("sewer-corner", ox, 0, oz, c.dir, lum);
		if (WaterFlag()) { float wx, wz; Rot(c.dir, 2, 0, wx, wz); Water("water_p", ox + wx, oz + wz, c.dir, lum); }
		Walk(ox, oz, c.dir, -0.05f, -kHalfW, 3.5f, kHalfW);
		Walk(ox, oz, c.dir, 0.5f, -2.05f, 3.5f, kHalfW);
		c.x = ox; c.z = oz; c.dir = (c.dir + 3) % 4;
	}
	inline void TurnRight(Cursor& c, float lum = 1.0f)
	{
		int pd = (c.dir + 3) % 4;
		Piece("sewer-corner", c.x, 0, c.z, pd, lum);
		if (WaterFlag()) { float wx, wz; Rot(pd, 2, 0, wx, wz); Water("water_p", c.x + wx, c.z + wz, pd, lum); }
		Walk(c.x, c.z, pd, -0.05f, -kHalfW, 3.5f, kHalfW);
		Walk(c.x, c.z, pd, 0.5f, -2.05f, 3.5f, kHalfW);
		float dx, dz; Rot(pd, 2, -2, dx, dz);
		c.x += dx; c.z += dz; c.dir = (c.dir + 1) % 4;
	}
	// --- 3叉路 (sewer-3-connection)。c は直進側の口に進む。戻り値は枝の口(0,0)から枝方向 ---
	inline void TeeRects(float ox, float oz, int pd, float lum = 0.5f)
	{
		if (WaterFlag()) { float wx, wz; Rot(pd, -2, 0, wx, wz); Water("water_p", ox + wx, oz + wz, pd, lum); }
		Walk(ox, oz, pd, -3.5f, -2.05f, -0.5f, 2.05f);   // 幹
		Walk(ox, oz, pd, -3.5f, -1.5f, 0.05f, 1.5f);     // 枝の付け根
	}
	inline Cursor TeeRight(Cursor& c, float lum = 1.0f)    // 枝は進行方向の右
	{
		float dx, dz; Rot(c.dir, -2, -2, dx, dz);
		float ox = c.x - dx, oz = c.z - dz;
		Piece("sewer-3-connection", ox, 0, oz, c.dir, lum);
		TeeRects(ox, oz, c.dir, lum);
		Cursor br = { ox, oz, (c.dir + 1) % 4 };
		float ex, ez; Rot(c.dir, -2, 2, ex, ez);
		c.x = ox + ex; c.z = oz + ez;
		return br;
	}
	inline Cursor TeeLeft(Cursor& c, float lum = 1.0f)     // 枝は進行方向の左
	{
		int pd = (c.dir + 2) % 4;
		float dx, dz; Rot(pd, -2, 2, dx, dz);
		float ox = c.x - dx, oz = c.z - dz;
		Piece("sewer-3-connection", ox, 0, oz, pd, lum);
		TeeRects(ox, oz, pd, lum);
		Cursor br = { ox, oz, (c.dir + 3) % 4 };
		float ex, ez; Rot(pd, -2, -2, ex, ez);
		c.x = ox + ex; c.z = oz + ez;
		return br;
	}
	// --- 出口(鉄格子の扉)。手前1.3mが出口判定 ---
	inline void ExitGate(const Cursor& c, float lum = 0.3f)
	{
		Piece("metal_bars_with_door", c.x, 0.0f, c.z, c.dir, lum);
		Level().exitRect = WorldRect(c.x, c.z, c.dir, -kHalfW, -1.3f, kHalfW, -0.2f);
		float bx, bz; Rot(c.dir, 0, -2.0f, bx, bz);
		Level().patrol.push_back({ c.x + bx, c.z + bz });        // 巡回の端(出口の2m手前)
	}
	// --- 次のステージへ続く通路(飾り。歩けない)。出口の格子の向こうに見える。奥に、次の場所の灯り ---
	inline void Beyond(Cursor c, int n, float lum, int turn, float lr, float lg, float lb)
	{
		LevelData& Lv = Level();
		const size_t w0 = Lv.walk.size();
		Straight(c, n, lum);
		if (turn > 0) TurnRight(c, lum * 0.8f); else if (turn < 0) TurnLeft(c, lum * 0.8f);
		Lv.walk.resize(w0);
		float lx, lz; Rot(c.dir, 0, -1.5f, lx, lz);
		Lv.lamps.push_back({ c.x + lx, 3.0f, c.z + lz, lr, lg, lb, 8.0f, true });
	}
	// --- 前のステージから来た所(スタートのうしろ): 閉じた鉄格子の扉と、その向こうへ続く通路 ---
	inline void CameFrom(Cursor c, int n, float lum, int turn, float lr, float lg, float lb)
	{
		Piece("metal_bars_with_door", c.x, 0.0f, c.z, c.dir, lum);
		Beyond(c, n, lum, turn, lr, lg, lb);
	}
}

// ---------------------------------------------------------------------------
// 格子で部屋を組む(地下施設用)。1セル = 4m×4m。床・天井・壁・ドアを自動で並べる
//   '#'=なし  '.'=床  'S'=スタート  'E'=出口  'v'=ダクト室(土管が通る・立入不可)  'r'=隠し部屋(プレイヤー専用)
//   行は上(北)から下(南)へ、列は左(西)から右(東)へ
// ---------------------------------------------------------------------------
namespace LevelBuild
{
	enum Side { SideN = 0, SideE = 1, SideS = 2, SideW = 3 };
	enum EdgeType { EdgeWall, EdgeOpen, EdgeDoor, EdgeGap, EdgeExit };
	struct EdgeOv { int c, r, side; EdgeType t; };

	struct GridMap
	{
		float x0 = 0, z0 = 0;                   // 左下(南西)セルの最小角
		std::vector<std::string> rows;
		std::vector<EdgeOv> ov;                 // 辺の上書き(ドア・出口)
		std::function<float(int, int, float)> lumFn;   // セルごとの明るさの上書き(引数: 列, 行, 距離で決めた明るさ)
		std::function<int(int, int)> tallFn;           // 天井の高さ(壁の段数: 1=4m, 2=8m)。無ければ 1
		int Tiers(int c, int r) const { return (Floor(c, r) && tallFn) ? (std::max)(1, tallFn(c, r)) : 1; }

		int  H() const { return (int)rows.size(); }
		int  W() const { return rows.empty() ? 0 : (int)rows[0].size(); }
		char At(int c, int r) const { return (r < 0 || r >= H() || c < 0 || c >= W()) ? '#' : rows[r][c]; }
		bool Floor(int c, int r) const { return At(c, r) != '#'; }
		float CX(int c) const { return x0 + 4.0f * c; }
		float CZ(int r) const { return z0 + 4.0f * (H() - 1 - r); }
		static void Step(int side, int& dc, int& dr)
		{ static const int a[4] = { 0, 1, 0, -1 }, b[4] = { -1, 0, 1, 0 }; dc = a[side]; dr = b[side]; }

		void Canon(int c, int r, int side, int& kc, int& kr, int& ks) const   // 共有辺は N/E 側の表現にそろえる
		{
			int dc, dr; Step(side, dc, dr);
			kc = c; kr = r; ks = side;
			if (Floor(c + dc, r + dr) && (side == SideS || side == SideW)) { kc = c + dc; kr = r + dr; ks = (side + 2) % 4; }
		}
		void Set(int c, int r, int side, EdgeType t) { int kc, kr, ks; Canon(c, r, side, kc, kr, ks); ov.push_back({ kc, kr, ks, t }); }
		EdgeType Edge(int c, int r, int side) const
		{
			int dc, dr; Step(side, dc, dr);
			int kc, kr, ks; Canon(c, r, side, kc, kr, ks);
			for (const EdgeOv& o : ov) if (o.c == kc && o.r == kr && o.side == ks) return o.t;
			if (!Floor(c + dc, r + dr)) return EdgeWall;
			return (At(c, r) == 'v' || At(c + dc, r + dr) == 'v') ? EdgeGap : EdgeOpen;
		}
	};

	// 壁・ドア枠・隙間付きの壁を辺に置く(厚みは外側へ)
	inline void EmitEdge(float cx, float cz, int side, EdgeType t, float lum)
	{
		float ox, oz; int d;
		switch (side)
		{
		case SideN: ox = cx;     oz = cz + 4; d = 0; break;
		case SideS: ox = cx + 4; oz = cz;     d = 2; break;
		case SideE: ox = cx + 4; oz = cz + 4; d = 1; break;
		default:    ox = cx;     oz = cz;     d = 3; break;
		}
		float ex, ez; Rot(d, 4, 0, ex, ez);              // 辺の反対側の端
		if (t == EdgeWall) Piece("wall_03", ox, 0, oz, d, lum);
		else if (t == EdgeGap) Piece("wall_01", ox, 0, oz, d, lum);
		else if (t == EdgeDoor || t == EdgeExit)
		{
			Piece("door_wall_01", ox + ex, 0, oz + ez, d, lum);          // 中央に幅1.26mの出入口
			if (t == EdgeExit)                                           // 出口は閉じた扉を置く
			{
				float mx, mz, tx, tz; Rot(d, 2, 0, mx, mz); Rot(d, 0, 0.17f, tx, tz);
				Piece("normal_door_002", ox + mx + tx, 0, oz + mz + tz, d, lum);
			}
		}
	}

	// 格子の全セルから、部品と歩行範囲を生成する
	inline void BuildGrid(const GridMap& g)
	{
		LevelData& L = Level();
		int sc = 0, sr = 0;
		for (int r = 0; r < g.H(); ++r) for (int c = 0; c < g.W(); ++c) if (g.At(c, r) == 'S') { sc = c; sr = r; }

		for (int r = 0; r < g.H(); ++r) for (int c = 0; c < g.W(); ++c)
		{
			char k = g.At(c, r);
			if (k == '#') continue;
			const float cx = g.CX(c), cz = g.CZ(r);
			int dist = std::abs(c - sc) + std::abs(r - sr);
			float lum = 0.55f - 0.04f * dist; if (lum < 0.2f) lum = 0.2f;
			if (g.lumFn) lum = g.lumFn(c, r, lum);

			const int tiers = g.Tiers(c, r);
			const float ceilY = 4.0f * tiers;
			Piece("floor_ceiling_02", cx, 0.0f, cz + 2, 0, lum);          // 床
			Piece("floor_ceiling_02", cx, ceilY, cz + 2, 0, lum);         // 天井(高い部屋は 8m)
			// 高い部屋: 4m より上の壁を積む(扉の上も壁でふさぐ。隣が低い部屋なら、その境目も)
			for (int tier = 1; tier < tiers; ++tier)
				for (int side = 0; side < 4; ++side)
				{
					int dc, dr; GridMap::Step(side, dc, dr);
					const bool nf = g.Floor(c + dc, r + dr);
					const EdgeType t = g.Edge(c, r, side);
					const int nt = nf ? g.Tiers(c + dc, r + dr) : 0;
					const bool need = !nf || t != EdgeOpen || nt <= tier;
					const bool owner = !nf || nt <= tier || side == SideN || side == SideE;   // 両側とも高い共有の壁は1回だけ
					if (!need || !owner) continue;
					float ox, oz; int d;
					switch (side)
					{
					case SideN: ox = cx;     oz = cz + 4; d = 0; break;
					case SideS: ox = cx + 4; oz = cz;     d = 2; break;
					case SideE: ox = cx + 4; oz = cz + 4; d = 1; break;
					default:    ox = cx;     oz = cz;     d = 3; break;
					}
					Piece("wall_03", ox, 4.0f * tier, oz, d, lum * 0.8f);
				}

			for (int side = 0; side < 4; ++side)
			{
				int dc, dr; GridMap::Step(side, dc, dr);
				bool nf = g.Floor(c + dc, r + dr);
				EdgeType t = g.Edge(c, r, side);
				if (!nf || side == SideN || side == SideE)                 // 共有辺は1回だけ
					if (t != EdgeOpen) EmitEdge(cx, cz, side, t, lum);
				// ドアの出入口の歩行範囲(共有辺の持ち主側で1回)
				if (nf && t == EdgeDoor && (side == SideN || side == SideE))
				{
					if (side == SideE) L.walk.push_back({ cx + 3.5f, cz + 1.45f, cx + 4.5f, cz + 2.55f });
					else               L.walk.push_back({ cx + 1.45f, cz + 3.5f, cx + 2.55f, cz + 4.5f });
					L.walk.back().ceilH = 3.9f;
				}
			}

			if (k == 'v')            // ダクト室: 土管が2本通る。しゃがまないと入れず、敵も入れない
			{
				const float pz = cz + 1.0f;                                // 隙間の中心(辺の南半分)
				const bool corridorW = (g.At(c - 1, r) == '.');            // 通路が西側なら西の辺に、そうでなければ東の辺に土管を置く
				if (corridorW)
				{
					Piece("huge_pipe", cx + 2.0f, 1.15f, pz, 3, 0.5f);
					Piece("huge_pipe", cx + 0.0f, 1.15f, pz, 3, 0.5f);
				}
				else
				{
					Piece("huge_pipe", cx + 2.0f, 1.15f, pz, 1, 0.5f);
					Piece("huge_pipe", cx + 4.0f, 1.15f, pz, 1, 0.5f);
				}
				WalkRect w = { cx - 0.5f, pz - 0.9f, cx + 4.5f, pz + 0.9f };
				w.enemyBlocked = true; w.needCrouch = true; w.ceilH = 3.9f;
				L.walk.push_back(w);
			}
			else                     // 通常セル / 隠し部屋
			{
				auto inset = [&](int side) { return g.Edge(c, r, side) == EdgeOpen ? -0.05f : 0.35f; };
				WalkRect w = { cx + inset(SideW), cz + inset(SideS), cx + 4 - inset(SideE), cz + 4 - inset(SideN) };
				w.enemyBlocked = (k == 'r');
				w.ceilH = ceilY - 0.1f;
				L.walk.push_back(w);
			}
		}
	}
	inline Vec2f CellCenter(const GridMap& g, int c, int r) { return { g.CX(c) + 2.0f, g.CZ(r) + 2.0f }; }
}


// メモを小部屋の机に置く(部屋が足りなければ、最後の部屋の机に重ねて置く)
inline void PlaceNotes(std::initializer_list<int> ids)
{
	LevelData& L = Level();
	if (L.noteSpots.empty()) return;
	size_t i = 0;
	for (int id : ids)
	{
		const size_t k = (std::min)(i, L.noteSpots.size() - 1);
		const NoteSpot& sp = L.noteSpots[k];
		const float extra = (i >= L.noteSpots.size()) ? 0.25f * (float)(i - L.noteSpots.size() + 1) : 0.0f;
		const float ox = std::cos(sp.yaw) * extra, oz = -std::sin(sp.yaw) * extra;
		L.notes.push_back({ sp.x + ox, sp.z + oz, 0.775f, sp.yaw + 0.25f * (float)((id * 7) % 5 - 2), id });
		++i;
	}
}

// 非常灯(スポット): 通れる通路の中心線に一定間隔で置く(隠し部屋・しゃがみ通路は除く)
// 火を置く(見た目 + 全方向にゆらぐ灯り)
inline void AddFire(float x, float y, float z, int kind)
{
	LevelData& L = Level();
	const float ph = 1.7f * (float)L.fires.size() + x * 0.37f + z * 0.21f;
	L.fires.push_back({ x, y, z, kind, ph });
	Lamp l = { x, y + kFireFlameY + 0.03f, z, 1.0f, 0.52f, 0.20f, kind == 1 ? 5.5f : 4.2f, false };
	if (kind == 1) { l.r = 1.15f; l.g = 0.62f; l.b = 0.26f; }   // ランタンは少し明るい
	l.kind = 1; l.phase = ph;
	L.lamps.push_back(l);
}
// 隠れ場所(敵が入れない部屋)の奥の角に、火をひとつ置く。kind 0 = ろうそく / 1 = ランタン
inline void HideFires(int kind, float baseY = 0.0f)
{
	LevelData& L = Level();
	for (size_t i = 0; i < L.walk.size(); ++i)
	{
		const WalkRect& w = L.walk[i];
		if (!w.enemyBlocked || (w.x1 - w.x0) * (w.z1 - w.z0) < 1.6f) continue;      // 小さな戸口は飛ばす(部屋だけ)
		// 入口 = いちばん近い「敵も通れる」床。その反対側の角に置く
		const float cx = (w.x0 + w.x1) * 0.5f, cz = (w.z0 + w.z1) * 0.5f;
		float ex = cx, ez = cz, bd = 1e9f;
		for (const WalkRect& o : L.walk)
		{
			if (o.enemyBlocked) continue;
			const float qx = (std::max)(o.x0, (std::min)(cx, o.x1)), qz = (std::max)(o.z0, (std::min)(cz, o.z1));
			const float d = (qx - cx) * (qx - cx) + (qz - cz) * (qz - cz);
			if (d < bd) { bd = d; ex = qx; ez = qz; }
		}
		float best = -1.0f, fx = cx, fz = cz;
		const float in = 0.35f;
		for (int k = 0; k < 4; ++k)
		{
			const float x = (k & 1) ? w.x1 - in : w.x0 + in, z = (k & 2) ? w.z1 - in : w.z0 + in;
			const float d = (x - ex) * (x - ex) + (z - ez) * (z - ez);
			if (d > best) { best = d; fx = x; fz = z; }
		}
		bool tooNear = false;
		for (const FireDef& f : L.fires) if ((f.x - fx) * (f.x - fx) + (f.z - fz) * (f.z - fz) < 36.0f) tooNear = true;   // 同じ部屋には1つ
		if (!tooNear) AddFire(fx, baseY, fz, kind);
	}
}

constexpr float kLampSpacingMul = 1.5f;         // 天井の灯りの間かく(大きいほど暗い所が増える)
inline void AutoLamps(float spacing, float r, float g, float b, float range, bool flicker = true, float phase = 0.5f)
{
	LevelData& L = Level();
	HideFires(L.stage == 2 ? 0 : 1, L.stage == 0 ? 0.1f : 0.0f);   // 隠れ場所の火: 地下施設はろうそく / トンネル・下水道はランタン(トンネルの床板の上面は 0.1m)
	spacing *= kLampSpacingMul;
	for (const WalkRect& w : L.walk)
	{
		if (w.enemyBlocked || w.needCrouch) continue;
		const float lx = w.x1 - w.x0, lz = w.z1 - w.z0;
		const bool alongZ = lz >= lx;
		const float len = alongZ ? lz : lx, wid = alongZ ? lx : lz;
		if (len < 3.5f && wid < 3.5f) continue;
		const int n = (std::max)(1, (int)(len / spacing));
		for (int i = 0; i < n; ++i)
		{
			const float t = (n == 1) ? 0.5f : (i + phase) / (float)n;
			float x = alongZ ? (w.x0 + w.x1) * 0.5f : w.x0 + lx * t;
			float z = alongZ ? w.z0 + lz * t : (w.z0 + w.z1) * 0.5f;
			bool nearLamp = false;
			for (const Lamp& o : L.lamps) if ((o.x - x) * (o.x - x) + (o.z - z) * (o.z - z) < spacing * spacing * 0.4f) { nearLamp = true; break; }
			if (!nearLamp) L.lamps.push_back({ x, w.ceilH - 0.45f, z, r, g, b, range + (std::max)(0.0f, w.ceilH - 3.9f) * 1.1f, flicker });   // 天井が高い所は遠くまで届かせる
		}
	}
}

// ---------------------------------------------------------------------------
// ステージ1: 地下トンネル(長い一本道 + 補強アーチ)
//   隠れ場所: 右の壁にある「戸口つきの隠し部屋」。枝の通路を4m進んだ突き当たりの壁に、幅1.4mの戸口がある。
//             戸口の先の小部屋は人しか入れない(敵は入れない)。3か所のうち1か所はクモの巣でふさがれていて、Eの長押しで切ると入れる
//   敵: 2匹(出口側で巡回する1匹 + 天井に張りついて待ち伏せる1匹)
//   クモの巣: 本線に何枚か。触れると少し遅くなる
// ---------------------------------------------------------------------------
inline void BuildStage_Tunnel()
{
	using namespace LevelBuild;
	LevelData& L = Level();
	L.name = "Underground Tunnel"; L.bgm = "bgm_tunnel"; L.bgmChase = "bgm_chase";
	L.ambientSe = "se_amb_tunnel"; L.stepSe = "se_step_tunnel";
	L.enemyWalk = 1.8f; L.enemyChase = 3.6f;
	CeilVal() = 3.6f;

	// ---- 入口へ向かう進入路(z=-24..-4)。プロローグのムービーだけで通る(歩ける範囲には入れない) ----
	{
		const size_t walkBefore = L.walk.size();
		Cursor a = { 0, -24, 0 };
		Straight(a, 5, 0.45f, 3);
		L.walk.resize(walkBefore);                                    // 進入路は歩けない(テープの手前まで)
		Cursor back = { 0, -24, 2 }; DeadEnd(back, 0.4f, false);
		PipeRun("big_pipe_01", 0, -24, 0, -1.35f, 3.1f, 10, 2.0f, 0.5f);
		Cursor d1 = { 0, -20, 0 }; Debris(d1, 1.0f, 1.5f, 0.5f, 1);
		L.hasPrologue = true;
		L.guardX = 1.15f; L.guardZ = -9.0f;                          // 警備員: テープの手前、右の壁ぎわ
		L.tapeZ = -4.6f;
		L.proStartX = 0.0f; L.proStartZ = -22.5f; L.proStopX = -0.35f; L.proStopZ = -11.2f;
		L.lamps.push_back({ 1.0f, 3.1f, -9.0f, 1.0f, 0.85f, 0.6f, 8.0f, false });     // 作業灯(警備員の上)
		L.lamps.push_back({ 0.0f, 3.1f, -17.0f, 0.9f, 0.7f, 0.45f, 9.0f, true });     // 奥の作業灯(ちらつく)
		L.lamps.push_back({ -0.8f, 2.9f, -5.2f, 1.0f, 0.75f, 0.2f, 6.5f, false });   // テープを照らす
	}
	Cursor c = { 0, -4, 0 };
	Mark({ 0, -3, 0 });
	WallFans(c, 3, 1);
	Straight(c, 3, 1.0f, 3);                                       // z=-4..8(スタートは z=2)
	L.startX = 0; L.startZ = 2; L.startYawDeg = 0;
	const WalkRect trig = WorldRect(0, 6, 0, -kHalfW, 0, kHalfW, 2);   // z=6..8 を越えると巡回の敵が出現
	PipeRun("big_pipe_01", 0, -4, 0, -1.35f, 3.1f, 6, 2.0f, 1.0f);
	PipeRun("mid_pipe_01", 0, -4, 0, 1.45f, 2.4f, 6, 2.0f, 1.0f);

	{	// 隠し部屋1(z=8..12): 戸口は空いている
		Cursor br = TeeRight(c, 0.8f);
		Cursor m = DoorAlcove(br, 0.6f, false);                         // 戸口の壁なし
		(void)m;
		// 冒頭ムービー: この隠し部屋の枝から頭蓋骨のクモが出て、本線を横切り、奥へ通り過ぎる
		L.hasIntro = true; L.introSpeed = 2.3f; L.introPauseIdx = -1;
		L.introPath = { { br.x + 3.0f, br.z }, { 0.15f, br.z }, { 0.0f, br.z + 3.0f }, { 0.0f, br.z + 13.0f } };
	}
	Mark(c);
	{ Cursor d = c; Debris(d, -1.0f, 1.0f, 0.7f); Stain(d, -0.5f, 3.0f, 0.7f); }
	WallFans(c, 3, 0);
	Straight(c, 3, 0.7f, 3);                                       // z=12..24
	{	// 隠し部屋2(z=24..28): 戸口がクモの巣でふさがれている(Eの長押しで切る)
		Cursor br = TeeRight(c, 0.6f);
		Cursor m = DoorAlcove(br, 0.5f, false);                         // 戸口の壁なし(巣を通路の幅いっぱいに張る)
		WebAt(m, 0.0f, 3.55f, 3.4f, true, 3.2f);
	}
	Mark(c);
	{ Cursor d = c; Debris(d, -1.0f, 2.0f, 0.55f, 1); Debris(d, 0.9f, 6.5f, 0.55f, 2); Stain(d, 0.3f, 4.0f, 0.55f); }
	WallFans(c, 3, 1);
	Straight(c, 3, 0.55f, 3);                                      // z=28..40
	{	// 隠し部屋3(z=40..44): 空いている
		Cursor br = TeeRight(c, 0.45f);
		Cursor m = DoorAlcove(br, 0.4f, false);                         // 戸口の壁なし
		(void)m;
	}
	Mark(c);
	{ Cursor d = c; Debris(d, 1.0f, 3.0f, 0.4f, 3); Stain(d, -0.4f, 1.5f, 0.4f); }
	WallFans(c, 2, 0);
	Straight(c, 2, 0.4f, 3);                                       // z=44..52
	TurnRight(c, 0.3f);
	Mark(c);
	Straight(c, 2, 0.25f, 1);
	ExitGate(c, 0.25f);                                            // 出口 → 下水道へ
	Beyond(c, 2, 0.2f, -1, 0.35f, 0.8f, 0.4f);                     // 格子の向こう: 下水道へ続く通路(青緑の灯り)

	// クモの巣(本線をふさぐ幕。触れると遅くなる)
	Web(0.0f, 17.5f, 0, 3.4f, false, 3.4f);
	Web(0.0f, 33.5f, 0, 3.4f, false, 3.4f);
	Web(0.0f, 47.0f, 0, 3.4f, false, 3.4f);
	Web(0.0f, 20.5f, 0, 2.2f, false, 3.4f);

	// 敵2匹: 巡回1 + 天井の待ち伏せ1
	SpawnTrig(trig, L.patrol.back().x, L.patrol.back().z);
	Spawn(0.0f, 31.0f, false, true);
	AutoLamps(6.0f, 1.0f, 0.6f, 0.25f, 11.0f, false);
	PlaceNotes({ 0, 1, 2 });                                         // 旧トンネル管理人のメモ(隠し部屋の机)
}

// ---------------------------------------------------------------------------
// ステージ2: 下水道(水を張った細い下水道 → 大水路ホール)
//   隠れ場所: 鉄格子の戸がついた横部屋(戸の隙間は人が通れる幅だけ。敵は入れない)。片方はクモの巣でふさがれている
//   敵: 細い下水道に3匹(巡回・天井待ち伏せ・巡回)。大水路に入ると追跡する5匹が後ろから出て、合計8匹
//   大水路: 幅10m・高さ約9m・長さ48m。溝の幅が約4mあって走りやすい
// ---------------------------------------------------------------------------
inline void BuildStage_Sewer()
{
	using namespace LevelBuild;
	LevelData& L = Level();
	L.name = "Sewer"; L.bgm = "bgm_sewer"; L.bgmChase = "bgm_chase";
	L.ambientSe = "se_amb_sewer"; L.stepSe = "se_step_sewer";
	L.enemyWalk = 2.0f; L.enemyChase = 3.8f;
	WaterFlag() = true; CeilVal() = 3.6f;
	L.waterSpiders = true;

	{	// スタートのうしろ: トンネルから下りてきた通路(閉じた鉄格子の向こう)
		Cursor back = { 0, -4, 2 };
		const bool wf = WaterFlag(); WaterFlag() = false;
		CameFrom(back, 2, 0.45f, +1, 1.0f, 0.6f, 0.25f);          // トンネルの作業灯の色
		WaterFlag() = wf;
	}
	Cursor c = { 0, -4, 0 };
	Mark({ 0, -3, 0 });
	Straight(c, 1, 0.5f);
	PipeStraight(c, +1, 0.5f);                                     // z=-4..4(スタートは z=0)
	L.startX = 0; L.startZ = 0; L.startYawDeg = 0;
	const WalkRect trig = WorldRect(0, 2, 0, -kHalfW, 0, kHalfW, 2);
	{ Cursor d = c; d.z -= 4; Stain(d, 0, 1.0f, 0.5f); }

	TurnRight(c, 0.4f);                                            // 東へ
	Mark(c);
	PipeStraight(c, -1, 0.35f);
	Cursor b1 = TeeLeft(c, 0.35f);                                 // 北へ: 鉄格子の隠し部屋
	BarredAlcove(b1, 0.3f);
	{ Cursor d = c; Stain(d, 0.2f, -2.0f, 0.35f, 1); Debris(d, -1.0f, 0.5f, 0.4f, 1); }
	Straight(c, 1, 0.3f);
	PipeStraight(c, +1, 0.3f);
	const Vec2f ambush = { c.x - 2.0f, c.z };                     // 天井待ち伏せの位置(東へ進む通路の途中)
	TurnLeft(c, 0.3f);                                             // 北へ
	Mark(c);
	PipeStraight(c, -1, 0.25f);
	Cursor b2 = TeeRight(c, 0.25f);                                // 東へ: 鉄格子の隠し部屋(クモの巣でふさがれている)
	BarredAlcove(b2, 0.25f);
	WebAt(b2, 0.0f, 1.6f, 3.0f, true, 3.0f);
	{ Cursor d = c; Stain(d, 0.0f, -3.0f, 0.3f, 2); }
	Straight(c, 1, 0.25f);
	TurnLeft(c, 0.25f);                                            // 西へ
	Mark(c);
	PipeStraight(c, +1, 0.2f);
	Straight(c, 1, 0.2f);
	TurnRight(c, 0.2f);                                            // 北へ
	Mark(c);
	const Vec2f patrol3 = { c.x, c.z + 4.0f };
	WallFans(c, 4, 1);
	Straight(c, 4, 0.2f);                                          // 大水路への入口まで(16m: 敵が後ろから出る余地)
	Mark(c);
	const size_t patrolKeep = L.patrol.size();                     // 巡回は大水路の入口まで(出口側へは行かせない)

	// クモの巣(細い下水道)
	Web(c.x, c.z - 3.0f, 0, 3.4f, false, 3.4f);
	Web(c.x, c.z - 12.0f, 0, 3.4f, false, 3.4f);
	{ Cursor d = { 0, 0, 0 }; (void)d; }

	// 大水路: 入口から奥へ、頭蓋骨だけが天井から糸で吊られている(5つ)。歩いて下をくぐれる高さ。
	//   かなり進むとムービーが始まり、頭蓋骨が目覚めて落ち、後ろから追ってくる(逃げる先は出口側)
	const WalkRect hallTrig = WorldRect(c.x, c.z, c.dir, -kHalfW, 1.0f, kHalfW, 3.0f);
	const Cursor hs = c;
	{
		const float hz_[5] = { 7.0f, 12.0f, 17.0f, 22.0f, 26.0f };
		const float hx_[5] = { -0.8f, 0.9f, -0.2f, 0.8f, -0.9f };
		const float hy_[5] = { 3.2f, 3.8f, 3.3f, 4.2f, 3.5f };
		for (int i = 0; i < 5; ++i)
		{
			float wx, wz; Rot(hs.dir, hx_[i], hz_[i], wx, wz);
			SpawnDormant(hallTrig, hs.x + wx, hs.z + wz, hy_[i], 8.6f);
		}
		L.hasHallWake = true;
		L.hallTrig = WorldRect(hs.x, hs.z, hs.dir, -2.1f, 30.0f, 1.65f, 32.0f);
	}
	BigHall(c, 6, 0.3f);                                           // 48m の大水路
	Straight(c, 2, 0.2f);
	ExitGate(c, 0.2f);                                             // → 地下施設へ
	WaterFlag() = false;
	Beyond(c, 2, 0.25f, +1, 0.75f, 0.85f, 0.95f);                  // 格子の向こう: 地下施設へ続く通路(白い蛍光灯の色)
	L.patrol.resize(patrolKeep);                                   // 出口側の巡回点は消す: 大水路の先に敵を残さない

	// 前半の敵3匹
	// 1匹目: 最初の隠し部屋でメモ(作業員のメモ)を読み終えると、部屋の入口の少し手前の水から這い出てくる
	{
		(void)trig;
		SpawnDef d; d.pos = { 4.5f, 6.0f }; d.emerge = true; d.delay = 1.5f; d.needNote = 3;
		L.spawns.push_back(d);
	}
	Spawn(ambush.x, ambush.z, false, true);
	{	// 3匹目: 北の通路で、水の中から這い出てくる
		const WalkRect t3 = { patrol3.x - 1.6f, patrol3.z - 12.0f, patrol3.x + 1.6f, patrol3.z - 8.0f };
		SpawnEmerge(t3, patrol3.x, patrol3.z + 2.0f, 0.3f);
	}
	AutoLamps(6.5f, 0.6f, 0.85f, 0.35f, 10.5f, false, 0.3f);
	PlaceNotes({ 3, 4, 5 });                                         // 作業員のメモ・緊急避難路の掲示(鉄格子の小部屋の机)
}

// ---------------------------------------------------------------------------
// ステージ3: 地下施設(最終ステージ)
//   南の区画: 敵が巡回する廊下・制御室・隠し部屋(ダクトを匍匐で抜けた先。プレイヤー専用)
//   北の区画: 研究室(幅36m×奥行き20m) → 幅20m×長さ48mの脱出通路 → 出口の扉
//   研究室の中ほどまで進むと、ラスボスが背後に出現して追いかけてくる。
//   脱出通路は広いので、ボスの糸・掴みの攻撃を左右によけながら、出口まで逃げ切る
// ---------------------------------------------------------------------------
inline void BuildStage_Facility()
{
	using namespace LevelBuild;
	LevelData& L = Level();
	L.name = "Underground Facility"; L.bgm = "bgm_facility"; L.bgmChase = "bgm_chase"; L.bgmBoss = "bgm_facility";   // ボス戦も地下施設の曲のまま
	L.ambientSe = "se_amb_facility"; L.stepSe = "se_step_facility";
	L.enemyWalk = 2.2f; L.enemyChase = 4.0f;
	CeilVal() = 3.9f;

	// ---- 格子: 上が北。r0=出口 ... 脱出通路(12行) → 研究室(5行) → 入口の通路 → 南の区画(10行) ----
	const int kRun = 12, kLab = 5;
	const int rLab0 = kRun, rStub = kRun + kLab, rOld = rStub;        // 旧マップの行 k は新しい行 rOld+k
	GridMap g;
	g.x0 = -24.0f; g.z0 = 0.0f;                                       // 列6 が x=-4..0
	for (int i = 0; i < kRun; ++i) g.rows.push_back(i == 0 ? "####.....####" : "####.....####");
	g.rows[0] = "####..E..####";                                      // 出口は列6(E)
	for (int i = 0; i < kLab; ++i) g.rows.push_back("##.........##");   // 研究室: 列2..10
	const char* old[] = {
		"######.######",   // 旧r0  研究室への入口の通路
		"##.........##",   // 旧r1  北の廊下
		"##.#.....#.##",   // 旧r2  制御室(c4..c8, r2..r4)
		"rv.#.....#.vr",   // 旧r3  左右: 隠し部屋(r) ← ダクト(v) ← 縦廊下
		"##.#.....#.##",   // 旧r4
		"##.........##",   // 旧r5  中央の廊下
		"##.#.###.#.##",   // 旧r6
		"rv.#.###.#.vr",   // 旧r7
		"##.........##",   // 旧r8  南の廊下
		"######.######",   // 旧r9  入口の通路
		"######S######",   // 旧r10 スタート
	};
	for (const char* r : old) g.rows.push_back(r);
	const int rows = (int)g.rows.size();
	auto O = [&](int k) { return rOld + k; };                          // 旧マップの行 → 新しい行

	g.Set(6, 0, SideN, EdgeExit);                                     // 出口の扉
	g.Set(6, (int)g.rows.size() - 1, SideS, EdgeExit);                // スタートのうしろ: 下水道から入ってきた扉(閉じている)
	g.Set(6, O(0), SideN, EdgeDoor);                                  // 入口の通路 ↔ 研究室(ドア)
	g.Set(6, O(9), SideN, EdgeDoor);                                  // スタートの通路 → 南の廊下
	for (int c = 4; c <= 8; ++c)                                      // 制御室: 壁で囲い、北と南に1か所ずつドア
	{
		g.Set(c, O(2), SideN, c == 6 ? EdgeDoor : EdgeWall);
		g.Set(c, O(4), SideS, c == 6 ? EdgeDoor : EdgeWall);
	}
	constexpr float kTallCeil = 7.9f;                                 // 研究室(ボスの巣)と脱出通路は天井 8m(ボスが大きいので)
	g.tallFn = [&](int c, int r) -> int { (void)c; return (r < rStub) ? 2 : 1; };
	g.lumFn = [&](int c, int r, float lum) -> float
	{
		(void)c;
		if (r < rLab0) return 0.5f;                                   // 脱出通路: 非常灯で明るめ
		if (r < rStub) return 0.6f;                                   // 研究室
		return lum;
	};
	BuildGrid(g);                                                     // 天井の高さ(ceilH)は BuildGrid がセルごとに入れる
	{	// メモの机: 制御室(2つ)と、左右の隠し部屋
		const Vec2f cr = CellCenter(g, 6, O(3));
		L.noteSpots.push_back({ cr.x - 2.6f, cr.z + 1.2f, 0.0f });
		L.noteSpots.push_back({ cr.x + 2.6f, cr.z - 1.2f, 3.14159f });
		const Vec2f hl = CellCenter(g, 0, O(3)), hr = CellCenter(g, 12, O(7));
		L.noteSpots.push_back({ hl.x - 0.6f, hl.z + 0.9f, 1.5708f });
		L.noteSpots.push_back({ hr.x + 0.6f, hr.z - 0.9f, -1.5708f });
	}

	Vec2f s = CellCenter(g, 6, O(10));
	L.startX = s.x; L.startZ = s.z; L.startYawDeg = 0;
	Vec2f t = CellCenter(g, 6, O(8));
	const WalkRect trig = { t.x - 1.5f, t.z - 1.5f, t.x + 1.5f, t.z + 1.5f };    // 南の廊下に出ると巡回の敵が出現
	{	// 冒頭ムービー: 戸口の先の南の廊下を、大型の頭蓋骨クモが西から来て、北の壁を斜めに這い上がり、壁の上で止まってこちらを見る → 天井を東へ去る
		const Vec2f door = CellCenter(g, 6, O(9));
		L.hasIntro = true; L.introVariant = 2; L.introSpeed = 1.9f; L.introDur = 16.0f;
		L.introCamSet = true; L.introCamX = door.x; L.introCamZ = door.z + 0.9f;      // 戸口のすぐ手前(狭い通路の壁を向かないように)
		L.introYawLimit = 40.0f;
		auto X = [&](float col) { return t.x + (col - 6.0f) * 4.0f; };
		L.introPath = { { X(2.0f), t.z }, { X(5.0f), t.z }, { X(5.6f), t.z }, { X(6.2f), t.z }, { X(6.9f), t.z }, { X(7.5f), t.z }, { X(10.5f), t.z } };
		L.introS    = { 0.0f, 0.0f, 0.25f, 0.55f, 0.85f, 1.0f, 1.0f };
		L.introPauseIdx = 3; L.introPauseT = 1.8f;
		L.introSide = -1.0f;                                        // 東へ進むので、北の壁は左
		float wd = 1.6f;
		for (const WalkRect& w : L.walk) if (t.x >= w.x0 && t.x <= w.x1 && t.z >= w.z0 && t.z <= w.z1 && !w.enemyBlocked) { wd = (std::max)(1.0f, w.z1 - t.z + 0.15f); break; }
		L.introWallDist = wd;
	}

	{	// 出口の判定(出口セルの北の扉の手前)
		float cx = g.CX(6), cz = g.CZ(0);
		L.exitRect = { cx + 1.0f, cz + 2.5f, cx + 3.0f, cz + 3.55f };
	}

	// 巡回の敵(南の区画): 外周を東から北へ → 制御室を南北に抜ける → 西へ → 南の廊下を東へ戻る
	L.patrolLoop = true;
	L.patrol.push_back(CellCenter(g, 10, O(8)));
	L.patrol.push_back(CellCenter(g, 10, O(1)));
	L.patrol.push_back(CellCenter(g, 6, O(1)));
	L.patrol.push_back(CellCenter(g, 6, O(3)));                       // 制御室の中
	L.patrol.push_back(CellCenter(g, 6, O(5)));
	L.patrol.push_back(CellCenter(g, 2, O(5)));
	L.patrol.push_back(CellCenter(g, 2, O(8)));

	// 敵4匹(白い個体): 巡回3 + 制御室の天井で待ち伏せ1
	{
		Vec2f a = CellCenter(g, 10, O(1)), b = CellCenter(g, 2, O(1)), d = CellCenter(g, 2, O(8)), e = CellCenter(g, 6, O(3));
		SpawnTrig(trig, a.x, a.z, false, false, 0.0f, 2);       // 大型の赤黒い頭蓋骨クモ(冒頭ムービーで出てくる種類)
		SpawnTrig(trig, b.x, b.z, false, false, 0.0f, 2);
		SpawnTrig(trig, d.x, d.z, false, false, 0.0f, 1);
		Spawn(e.x, e.z, false, true, 1);
	}
	// ダクト室(隠し部屋への入口)のうち2か所はクモの巣でふさがれている(Eの長押しで切る)
	{
		const float pzL = g.CZ(O(3)) + 1.0f, pzR = g.CZ(O(7)) + 1.0f;
		Web(g.CX(1) + 3.2f, pzL, 1, 1.9f, true, 1.6f);
		Web(g.CX(11) + 0.8f, pzR, 1, 1.9f, true, 1.6f);
	}

	// ラスボス: 研究室(クモの巣だらけ)の中ほどに入ると、背後の天井から降りてくる
	L.hasBoss = true; L.bossCeil = kTallCeil;
	Vec2f lc = CellCenter(g, 6, rLab0 + 2);
	const float zr0 = CellCenter(g, 6, 0).z, zrLab = lc.z;
	const float sgn = (zr0 >= zrLab) ? 1.0f : -1.0f;                  // 出口へ向かう z の向き
	// 研究室の天井いっぱいの巣の中心(ここからボスが降りてくる)。トリガーはその先(出口寄り)に置くので、ボスはプレイヤーの背後に降りる
	L.hasHub = true; L.hubX = lc.x; L.hubZ = lc.z;
	{
		const float a = lc.z + sgn * 4.0f, b = lc.z + sgn * 6.5f;     // ボスが大きいので、巣から少し離れた所で発動
		L.bossTrigger = { lc.x - 5.0f, (std::min)(a, b), lc.x + 5.0f, (std::max)(a, b) };
	}
	{	// 研究室のクモの巣: 触れると遅くなる。隙間をぬって進める(手前2列 + 奥1列)
		const float zc = lc.z;
		const float xs[][2] = { {-20,-9}, {-5.5f,2.0f}, {6.0f,16.0f} };                      // 手前の列A
		for (auto& r : xs) Web((r[0] + r[1]) * 0.5f, zc - 8.0f, 0, r[1] - r[0], false, 3.6f);
		const float xb[][2] = { {-20,-12}, {-8,-1}, {3,9}, {12.5f,16.0f} };                  // 手前の列B
		for (auto& r : xb) Web((r[0] + r[1]) * 0.5f, zc - 4.8f, 0, r[1] - r[0], false, 3.6f);
		const float xc[][2] = { {-20,-2.0f}, {6.0f,16.0f} };                      // 奥の列C(ボス出現後の逃走路)
		for (auto& r : xc) Web((r[0] + r[1]) * 0.5f, zc + 6.5f, 0, r[1] - r[0], false, 3.6f);
		Web(-18.0f, zc - 1.0f, 1, 5.0f, false, 3.6f);                                        // 壁際の幕
		Web(14.5f, zc + 2.0f, 1, 5.0f, false, 3.6f);
	}

	// ---- 最後は、ラスボスのクモ人間の巣: 天井いっぱいの巣・壁の角の巣・頭蓋骨・骨・卵・まゆ ----
	{
		auto zr = [&](int r) { return CellCenter(g, 6, r).z; };
		const float xLabMin = g.CX(2), xLabMax = g.CX(10) + 4.0f;
		const float zLabA = (std::min)(zr(rLab0), zr(rLab0 + 4)) - 2.0f, zLabB = (std::max)(zr(rLab0), zr(rLab0 + 4)) + 2.0f;
		const float xCorMin = g.CX(4), xCorMax = g.CX(8) + 4.0f;
		const float cy = kTallCeil;
		// 天井: 研究室は1枚の巨大な円網(中心がボスの出てくる所)。脱出通路にも天井の巣を連ねる
		WebCeil(lc.x, lc.z, xLabMax - xLabMin + 4.0f, zLabB - zLabA + 4.0f, cy);
		for (int i = 0; i < 4; ++i)
		{
			const float zc2 = (zr(1 + i * 3) + zr(2 + i * 3)) * 0.5f;
			WebCeil((xCorMin + xCorMax) * 0.5f, zc2, xCorMax - xCorMin + 2.0f, 14.0f, cy);
		}
		// 壁の角: 天井との境目から扇形に広がる巣
		const float wallT = 0.12f;
		const float zMidA = zLabA + 5.0f, zMidB = zLabB - 5.0f, zMidC = (zLabA + zLabB) * 0.5f;
		WebFan(xLabMin + wallT, zMidA, 1, 8.0f, cy + 0.4f, 1); WebFan(xLabMin + wallT, zMidB, 1, 8.0f, cy + 0.4f, 0);
		WebFan(xLabMax - wallT, zMidA, 1, 8.0f, cy + 0.4f, 0); WebFan(xLabMax - wallT, zMidB, 1, 8.0f, cy + 0.4f, 1);
		WebFan(xLabMin + wallT, zMidC, 1, 6.0f, cy + 0.4f, 1); WebFan(xLabMax - wallT, zMidC, 1, 6.0f, cy + 0.4f, 0);
		WebFan(lc.x - 11.0f, zLabA + wallT, 0, 8.0f, cy + 0.4f, 1); WebFan(lc.x + 11.0f, zLabA + wallT, 0, 8.0f, cy + 0.4f, 0);
		for (int i = 0; i < 4; ++i)
		{
			const float zc2 = (zr(1 + i * 3) + zr(2 + i * 3)) * 0.5f;
			WebFan(xCorMin + wallT, zc2, 1, 9.0f, cy + 0.4f, (i % 2));
			WebFan(xCorMax - wallT, zc2 + (i % 2 ? 3.0f : -3.0f), 1, 9.0f, cy + 0.4f, 1 - (i % 2));
		}
		// 飾り: 頭蓋骨と骨の山 / 卵 / 天井から下がるまゆ
		unsigned sd = 77u;
		auto pile = [&](float px, float pz, int nSkull, int nBone) {
			for (int k = 0; k < nSkull; ++k)
				Prop(0, px + (Rnd(sd) - 0.5f) * 1.6f, 0.0f, pz + (Rnd(sd) - 0.5f) * 1.6f, Rnd(sd) * 6.28f, 0.45f + 0.2f * Rnd(sd), (Rnd(sd) - 0.5f) * 0.9f);
			for (int k = 0; k < nBone; ++k)
				Prop(1, px + (Rnd(sd) - 0.5f) * 2.2f, 0.03f, pz + (Rnd(sd) - 0.5f) * 2.2f, Rnd(sd) * 6.28f, 0.5f + 0.5f * Rnd(sd));
		};
		auto eggs = [&](float px, float pz, int n, float rad) {
			for (int k = 0; k < n; ++k)
			{
				const float s2 = 0.28f + 0.5f * Rnd(sd), a = Rnd(sd) * 6.28f, r2 = rad * (0.25f + 0.75f * Rnd(sd));
				Prop(2, px + std::cos(a) * r2, 0.55f * s2, pz + std::sin(a) * r2, Rnd(sd) * 6.28f, s2, (Rnd(sd) - 0.5f) * 0.25f);
			}
		};
		auto cocoons = [&](float px, float pz, int n, float rad) {
			for (int k = 0; k < n; ++k)
			{
				const float a = Rnd(sd) * 6.28f, r2 = rad * (0.3f + 0.7f * Rnd(sd)), s2 = 0.7f + 0.6f * Rnd(sd);
				Prop(3, px + std::cos(a) * r2, cy, pz + std::sin(a) * r2, Rnd(sd) * 6.28f, s2, (Rnd(sd) - 0.5f) * 0.2f);
			}
		};
		eggs(lc.x, lc.z, 22, 7.0f);                                   // 巣の真下: 卵が一面に
		cocoons(lc.x, lc.z, 9, 8.0f);                                 // 天井からまゆ
		for (int i = 0; i < 6; ++i)                                   // 研究室の壁際: 骨の山
		{
			pile(xLabMin + 1.6f, zLabA + 2.5f + (zLabB - zLabA - 5.0f) * (i / 5.0f), 2, 2);
			pile(xLabMax - 1.6f, zLabA + 2.5f + (zLabB - zLabA - 5.0f) * (i / 5.0f), 2, 2);
		}
		for (int i = 0; i < 4; ++i)                                   // 脱出通路: 左右に骨・卵・まゆ
		{
			const float zc2 = (zr(1 + i * 3) + zr(2 + i * 3)) * 0.5f;
			pile(xCorMin + 1.4f, zc2 + 1.0f, 2, 3); pile(xCorMax - 1.4f, zc2 - 1.0f, 2, 3);
			eggs(xCorMin + 1.6f, zc2 - 2.5f, 5, 1.6f); eggs(xCorMax - 1.6f, zc2 + 2.5f, 5, 1.6f);
			cocoons((xCorMin + xCorMax) * 0.5f, zc2, 3, 7.0f);
		}
		// 南の区画: 隠し部屋(左右)と制御室にも、少しだけ
		for (int rrow : { O(3), O(7) })
		{
			for (int cc : { 0, 12 })
			{
				Vec2f q = CellCenter(g, cc, rrow);
				pile(q.x, q.z, 3, 3); eggs(q.x, q.z, 6, 1.5f);
			}
		}
		{ Vec2f q = CellCenter(g, 6, O(3)); pile(q.x + 3.0f, q.z, 2, 2); cocoons(q.x, q.z, 3, 2.5f); }
		{ Vec2f q = CellCenter(g, 2, O(5)); eggs(q.x, q.z, 5, 1.8f); }
		{ Vec2f q = CellCenter(g, 10, O(1)); pile(q.x, q.z, 2, 2); cocoons(q.x - 2.0f, q.z, 2, 2.0f); }
	}

	// 飾り: 南の区画の天井の配管
	for (int i = 0; i < 18; ++i)
	{
		Piece("big_pipe_01", g.CX(2) + 2.0f * i, 3.4f, g.CZ(O(1)) + 3.3f, 1, 0.3f);
		Piece("mid_pipe_01", g.CX(2) + 2.0f * i, 3.2f, g.CZ(O(8)) + 0.7f, 1, 0.3f);
	}
	for (int i = 0; i < 10; ++i)
		Piece("big_pipe_01", g.CX(2) + 0.7f, 3.4f, g.CZ(O(5)) + 2.0f * i - 2.0f, 0, 0.3f);
	// 研究室の飾り: 壁沿いの配管とバルブ、脱出通路の天井の配管
	for (int i = 0; i < 18; ++i)
		Piece("big_pipe_01", g.CX(2) + 2.0f * i, 3.5f, g.CZ(rLab0) + 0.5f, 1, 0.5f);
	for (int i = 0; i < 24; ++i)                                      // 脱出通路の両側の壁沿いの配管
	{
		Piece("mid_pipe_01", g.CX(4) + 0.6f, 3.3f, g.CZ(kRun - 1) + 2.0f * i, 0, 0.5f);
		Piece("mid_pipe_01", g.CX(8) + 3.4f, 3.3f, g.CZ(kRun - 1) + 2.0f * i, 0, 0.5f);
	}
	Piece("pipe_van_04", g.CX(2) + 3.0f, 3.2f, g.CZ(rLab0) + 0.5f, 0, 0.5f);
	// 床のしみ
	unsigned seed = 11u;
	for (int i = 0; i < 14; ++i)
	{
		const float x = g.CX(2) + 32.0f * Rnd(seed);
		const float z = ((i % 2) ? g.CZ(O(8)) : g.CZ(O(1))) + 1.2f + 1.6f * Rnd(seed);
		Piece("decal_001", x, 0.03f, z, (int)(Rnd(seed) * 4.0f) % 4, 0.5f);
	}
	for (int i = 0; i < 10; ++i)
		Piece("decal_001", g.CX(2) + 36.0f * Rnd(seed), 0.03f, g.CZ(rLab0 + 4) + 20.0f * Rnd(seed), (int)(Rnd(seed) * 4.0f) % 4, 0.55f);
	AutoLamps(6.0f, 1.0f, 0.22f, 0.16f, 11.0f, false, 0.4f);          // 赤い非常灯
	PlaceNotes({ 6, 7, 8, 9 });                                      // 研究記録(制御室・隠し部屋の机)
	(void)rows;
}

// ステージを作り直す(巡回ルートは「歩ける中心線」に自動で置く)
// ---------------------------------------------------------------------------
// ステージ4: 責任者の家(脱出通路の先にある、所長の住まい)。敵はいない
//   玄関 → 居間(横長) → 奥の左が書斎、右が寝室。研究データのメモを読み、寝室の「所長の日記」で回想へ
// ---------------------------------------------------------------------------
inline void BuildStage_House()
{
	using namespace LevelBuild;
	LevelData& L = Level();
	L.name = "Director's House"; L.bgm = "bgm_house"; L.bgmChase = "bgm_house"; L.bgmBoss = "bgm_house";
	L.ambientSe = "se_amb_house"; L.stepSe = "se_step_facility";
	L.isHouse = true;
	CeilVal() = 3.9f;
	GridMap g;
	g.x0 = -10.0f; g.z0 = 0.0f;
	g.rows = { "..#..",      // r0: 書斎(c0-1) / 寝室(c3-4)
	           ".....",      // r1: 居間
	           "##.##" };    // r2: 玄関
	g.Set(2, 2, SideN, EdgeDoor);                                     // 玄関 → 居間
	g.Set(2, 2, SideS, EdgeExit);                                     // 玄関の扉(地下施設から上がってきた。閉じている)
	g.Set(0, 0, SideS, EdgeWall); g.Set(1, 0, SideS, EdgeDoor);       // 居間 → 書斎
	g.Set(4, 0, SideS, EdgeWall); g.Set(3, 0, SideS, EdgeDoor);       // 居間 → 寝室
	g.lumFn = [](int, int, float) -> float { return 0.75f; };
	BuildGrid(g);
	L.startX = 0.0f; L.startZ = 1.6f; L.startYawDeg = 0;
	L.exitRect = { 1000.0f, 1000.0f, 1001.0f, 1001.0f };              // 出口なし(日記を読むとエンディング)
	// ---- 暖かい部屋の灯り ----
	const float wr = 1.0f, wg = 0.72f, wb = 0.42f;
	L.lamps.push_back({ 0.0f, 3.4f, 2.0f, wr, wg, wb, 7.0f, false });          // 玄関
	L.lamps.push_back({ 5.0f, 3.4f, 6.0f, wr * 0.6f, wg * 0.6f, wb * 0.6f, 8.0f, true });   // 居間(切れかけの電球。ほかの部屋はろうそくだけ)
	L.lamps.push_back({ 6.0f, 3.4f, 10.0f, 0.9f, 0.55f, 0.35f, 8.0f, true });  // 寝室(ちらつく)
	// ---- 家具 ----
	Prop(5, -9.4f, 0.0f, 6.0f, 1.5708f, 1.0f);        // 居間: 本棚(西の壁)
	Prop(5, 9.4f, 0.0f, 5.0f, -1.5708f, 1.0f);        //       本棚(東の壁)
	Prop(8, 9.4f, 0.0f, 7.0f, -1.5708f, 1.0f);        //       低い棚
	Prop(6, -5.6f, 0.0f, 4.0f, 0.2f, 1.0f);           //       椅子
	Prop(6, 3.6f, 0.0f, 6.6f, 2.6f, 1.0f, 0.0f);
	Prop(7, 2.4f, 0.0f, 4.4f, 0.4f, 1.0f);            //       床に散らばった書類
	Prop(7, -1.6f, 0.0f, 7.0f, 1.7f, 0.8f);
	Prop(5, -8.0f, 0.0f, 11.55f, 3.1416f, 1.0f);      // 書斎: 本棚(北の壁)
	Prop(5, -4.0f, 0.0f, 11.55f, 3.1416f, 1.0f);
	Prop(6, -7.9f, 0.0f, 9.7f, 3.0f, 1.0f);           //       椅子
	Prop(7, -9.0f, 0.0f, 8.6f, 0.9f, 1.0f);           //       書類の山
	Prop(4, 8.3f, 0.0f, 10.4f, 1.5708f, 1.0f);        // 寝室: ベッド(東の壁ぎわ)
	Prop(8, 4.0f, 0.0f, 11.55f, 3.1416f, 1.0f);       //       棚
	Prop(0, 7.0f, 0.0f, 8.7f, 2.2f, 1.1f, 0.4f);      //       ベッドの下に頭蓋骨(所長……?)
	Prop(1, 6.4f, 0.0f, 9.0f, 0.7f, 1.0f);
	Prop(1, 7.6f, 0.0f, 8.4f, 2.1f, 0.8f);
	WebFan(9.7f, 11.7f, 0, 3.0f, 3.9f, 1, 0.02f);     //       寝室の隅に、糸
	WebFan(2.3f, 11.7f, 0, 2.6f, 3.9f, 0, 0.02f);
	// ---- 研究データ・所長の日記(机) ----
	L.noteSpots.push_back({ -4.2f, 6.2f, 0.0f });     // 居間: 調査報告
	L.noteSpots.push_back({ -7.9f, 10.8f, 3.1416f }); // 書斎: 古文書の写し
	L.noteSpots.push_back({ -4.4f, 9.2f, 0.0f });     // 書斎: 所長の研究メモ
	L.noteSpots.push_back({ 4.2f, 9.4f, 0.0f });      // 寝室: 実験記録
	L.noteSpots.push_back({ 6.6f, 11.0f, 3.1416f });  // 寝室: 所長の日記(ベッドのそば)
	PlaceNotes({ 10, 11, 12, 13, 14 });
	for (size_t i = 0; i < L.notes.size(); ++i)                            // 日記の置かれた机に、ろうそく
	{
		const NoteDef& n = L.notes[i];
		const float yr = n.yaw;
		AddFire(n.x + std::cos(yr) * 0.42f, n.y - 0.01f, n.z - std::sin(yr) * 0.42f, 0);
	}
	L.flashbackNote = 14;
}

inline void BuildStage(int index)
{
	LevelData& L = Level();
	static_cast<StageData&>(L) = StageData();
	LevelBuild::BlockFlag() = false; LevelBuild::WaterFlag() = false; LevelBuild::CeilVal() = 3.6f;
	L.stage = index;
	switch (index)
	{
	default:
	case 0: BuildStage_Tunnel();   break;
	case 1: BuildStage_Sewer();    break;
	case 2: BuildStage_Facility(); break;
	case 3: BuildStage_House();    break;
	}
	// 巣のところどころに、小さな頭蓋骨の子グモをとまらせる(大きな巣ほど多い)
	{
		unsigned seed = 1234u + (unsigned)index * 977u;
		auto rnd = [&]() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0f; };
		for (int i = 0; i < (int)L.webs.size(); ++i)
		{
			const WebDef& w = L.webs[i];
			int n = 0;
			if (w.kind == 2) n = 2 + (int)(w.w * w.h / 160.0f);          // 天井いっぱいの円網
			else if (w.kind == 1) n = rnd() < 0.45f ? 1 : 0;             // 壁の角の扇
			else n = rnd() < (w.block ? 0.55f : 0.35f) ? 1 + (rnd() < 0.3f ? 1 : 0) : 0;   // 幕
			if (n > 6) n = 6;
			for (int k = 0; k < n; ++k)
			{
				float u = 0.25f + 0.5f * rnd(), v = 0.25f + 0.5f * rnd();
				if (w.kind == 1) { u = w.hubSide ? 0.62f + 0.25f * rnd() : 0.13f + 0.25f * rnd(); v = 0.62f + 0.25f * rnd(); }   // 扇は要(上の角)の近くに
				L.spiderlings.push_back({ i, u, v, rnd() * 6.2831853f, 0.22f + 0.14f * rnd(), rnd() * 10.0f });
			}
		}
	}
}
inline int StageCount() { return 4; }
