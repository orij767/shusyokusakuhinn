// EndingScene.h : エンディング(地上)のムービーの時間割と、人・車・カメラの動き
//   地上: 右側(+X)に道路、左うしろにトンネルがあった場所(崩れてふさがった入口)。太陽は正面やや右の空
//   時間 t[秒] を渡すと、その瞬間の全員の位置が決まる(状態を持たない)。
//   StealthCore(進行・音)/ SceneVisual(描画)/ GameUI(字幕・しずの面影)が同じ値を使う
#pragma once
#include <cmath>

namespace Ending
{
	// ---- 場面の切り替わり[秒] ----
	//  0 地上の光      8 振り返る(入口が崩れる)  13 主人公の語り   27 警備員の車へ
	// 36 車の中の会話  52 車が去る              58 しずの面影   68 白く消えて → 70 ゲームクリア
	constexpr int   kCutCount = 8;
	constexpr float kCut[kCutCount] = { 0.0f, 8.0f, 13.0f, 27.0f, 36.0f, 52.0f, 58.0f, 68.0f };
	constexpr float kClearAt = 70.0f;           // 「ゲームクリア」の文字
	constexpr float kCollapseAt = 10.6f;        // 入口の崩落
	constexpr float kGhostIn = 60.0f, kGhostOut = 66.5f;   // しずの面影
	inline int CutAt(float t) { int c = 0; for (int i = 0; i < kCutCount; ++i) if (t >= kCut[i]) c = i; return c; }

	// ---- 配置 ----
	constexpr float kPortalX = -6.0f, kPortalZ = -10.0f;     // 崩れたトンネルの入口(正面は +Z を向く)
	constexpr float kPortalW = 4.2f, kPortalH = 4.4f;       // 入口の穴の幅・高さ
	constexpr float kRoadX = 11.0f, kRoadHalfW = 3.5f;       // 道路(Z方向にまっすぐ)
	constexpr float kCarX = 9.3f, kCarZ0 = 8.0f;             // 警備員の車(左の車線、+Z 向き)
	constexpr float kGhostX = -5.2f, kGhostZ = -6.2f;        // しずが立つ場所(がれきの手前)
	constexpr float kGhostH = 1.25f;                         // 幼いしずの背丈[m]
	// 太陽の向き(地面から太陽へ)。正面やや右・高さ 24 度
	constexpr float kSunX = 0.36f, kSunY = 0.41f, kSunZ = 0.84f;

	inline float Clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }
	inline float Smooth(float v) { v = Clamp01(v); return v * v * (3.0f - 2.0f * v); }
	inline float Lerp(float a, float b, float k) { return a + (b - a) * k; }
	inline float Ramp(float t, float a, float b) { return Smooth((t - a) / (b - a)); }

	// ---- 車: 37.5 秒から加速(1.2m/s^2 で 7m/s まで) ----
	inline float CarZ(float t)
	{
		const float t0 = 37.5f, a = 1.2f, v = 7.0f, ta = v / a;
		if (t < t0) return kCarZ0;
		const float u = t - t0;
		if (u < ta) return kCarZ0 + 0.5f * a * u * u;
		return kCarZ0 + 0.5f * a * ta * ta + v * (u - ta);
	}
	inline float CarSpeed(float t) { const float u = t - 37.5f; return u < 0 ? 0.0f : (u < 7.0f / 1.2f ? 1.2f * u : 7.0f); }

	struct Pose
	{
		// カメラ
		float camX, camY, camZ, lookX, lookY, lookZ, roll;
		bool  firstPerson;                     // 主人公の目線(体は影だけ描く)
		// 主人公
		float heroX, heroZ, heroYaw; bool heroShow, heroWalk;
		// 警備員
		float guardX, guardZ, guardYaw; bool guardShow, guardWalk, guardTalk;
		// 車
		float carZ, doorL, doorR;              // ドアの開き(0..1)。左=助手席(日本の車)/ 右=運転席
		// 演出
		float collapse;                        // 入口の崩落の進み(0..1)
		float ghost;                           // しずの面影の濃さ(0..1)
		float white;                           // 画面を白くする量(0..1)
		float bars;                            // 上下の黒帯(0..1)
		bool  arrival;                         // true = 冒頭(夕暮れにタクシーで来る) / false = エンディング
		float fade;                            // 黒くする量(0..1)
	};

	// 2点の間を歩く(t0→t1)。向きは進む方向
	inline void Walk(float t, float t0, float t1, float x0, float z0, float x1, float z1, float& x, float& z, float& yaw, bool& walking)
	{
		const float k = Clamp01((t - t0) / (t1 - t0));
		x = Lerp(x0, x1, k); z = Lerp(z0, z1, k);
		yaw = std::atan2(x1 - x0, z1 - z0);
		walking = (t > t0 && t < t1);
	}

	inline Pose At(float t)
	{
		Pose P = {};
		P.roll = 0.0f; P.bars = 1.0f; P.arrival = false; P.fade = 0.0f;
		P.carZ = CarZ(t);
		P.collapse = Clamp01((t - kCollapseAt) / 2.2f);
		P.ghost = Ramp(t, kGhostIn, kGhostIn + 2.0f) * (1.0f - Ramp(t, kGhostOut - 1.5f, kGhostOut));
		P.white = 1.0f - Ramp(t, 0.0f, 2.6f);                          // 地下から出た瞬間のまぶしさ
		P.white = (std::fmax)(P.white, Ramp(t, kCut[7], kClearAt - 0.4f));   // 最後は白く消える
		P.bars = (t < 2.0f) ? Ramp(t, 0.5f, 2.0f) : 1.0f;

		// ---- 警備員: 車のうしろ(運転席側)で待つ → 手を振って呼ぶ → 運転席へ ----
		P.guardShow = t < 35.3f; P.guardX = 11.0f; P.guardZ = 5.6f; P.guardYaw = -2.0f; P.guardWalk = false;
		P.guardTalk = (t > 27.4f && t < 30.6f);
		if (t >= 33.4f)
		{
			float x, z, y; bool w;
			Walk(t, 33.4f, 34.8f, 11.0f, 5.6f, 11.05f, 8.3f, x, z, y, w);
			P.guardX = x; P.guardZ = z; P.guardYaw = y; P.guardWalk = w;
			if (t >= 34.8f) P.guardYaw = -1.5708f;
		}
		else if (t > 27.0f) P.guardYaw = std::atan2(-0.7f + (8.0f + 0.7f) * Clamp01((t - 27.6f) / 7.0f) - 11.0f, -0.6f + 8.0f * Clamp01((t - 27.6f) / 7.0f) - 5.6f);   // 歩いてくる主人公のほうを向く
		// ---- 主人公(第三者から見える場面だけ) ----
		P.heroShow = (t >= kCut[3] && t < 35.6f);
		P.heroX = -0.7f; P.heroZ = -0.6f; P.heroYaw = 0.75f; P.heroWalk = false;
		if (t >= 27.6f)
		{
			float x, z, y; bool w;
			Walk(t, 27.6f, 34.6f, -0.7f, -0.6f, 8.0f, 7.4f, x, z, y, w);
			P.heroX = x; P.heroZ = z; P.heroYaw = y; P.heroWalk = w;
			if (t >= 34.6f) P.heroYaw = 1.5708f;
		}
		P.doorL = Ramp(t, 34.7f, 35.1f) * (1.0f - Ramp(t, 35.45f, 35.7f));
		P.doorR = Ramp(t, 34.7f, 35.0f) * (1.0f - Ramp(t, 35.25f, 35.45f));

		// ---- カメラ ----
		const int cut = CutAt(t);
		const float eye = 1.62f;
		auto look = [&](float px, float py, float pz, float yaw, float pitch)
			{
				P.camX = px; P.camY = py; P.camZ = pz;
				const float cp = std::cos(pitch);
				P.lookX = px + std::sin(yaw) * cp; P.lookY = py + std::sin(pitch); P.lookZ = pz + std::cos(yaw) * cp;
			};
		const float D2R = 0.0174533f;
		P.firstPerson = (cut <= 2);
		if (cut == 0)
		{	// 光に目が慣れていく: 少し上(空・太陽)を見てから、道路のある右前へ
			const float k = Ramp(t, 1.0f, 7.5f);
			const float z = 0.6f * Ramp(t, 0.0f, 8.0f);
			look(0.0f, eye + 0.03f * std::sin(t * 1.7f), z, Lerp(6.0f, 22.0f, k) * D2R, Lerp(9.0f, -3.0f, k) * D2R);
		}
		else if (cut == 1)
		{	// 左うしろへ振り返る(入口が見えた所で崩れる)
			const float k = Ramp(t, 8.2f, 11.2f);
			const float yaw = Lerp(22.0f, -150.0f, k) * D2R;
			look(0.0f, eye, 0.6f, yaw, Lerp(-3.0f, 6.0f, k) * D2R);
			P.roll = 0.03f * std::sin(k * 3.14159f);
		}
		else if (cut == 2)
		{	// 崩れた入口を見つめながら、すこしだけ近づく
			const float k = Ramp(t, 13.0f, 26.0f);
			P.camX = Lerp(0.0f, -0.7f, k); P.camY = eye; P.camZ = Lerp(0.6f, -0.6f, k);
			P.lookX = kPortalX + 0.4f; P.lookY = Lerp(2.5f, 1.9f, k); P.lookZ = kPortalZ;
		}
		else if (cut == 3)
		{	// 道路の向こう側から: 主人公が車へ歩く
			const float mx = (P.heroX + 8.6f) * 0.5f, mz = (P.heroZ + 9.4f) * 0.5f;
			P.camX = 14.6f; P.camY = 1.6f; P.camZ = Lerp(-1.5f, 1.5f, Ramp(t, 27.0f, 36.0f));
			P.lookX = mx; P.lookY = 1.2f; P.lookZ = mz;
		}
		else if (cut == 4)
		{	// 車の横を並んで走るカメラ(畑の側から、助手席の窓)
			P.camX = kCarX - 4.3f; P.camY = 1.30f; P.camZ = P.carZ - 3.2f + 1.2f * Ramp(t, 36.0f, 52.0f);
			P.lookX = kCarX; P.lookY = 1.15f; P.lookZ = P.carZ + 0.8f;
		}
		else if (cut == 5)
		{	// 道の上から、朝日の中へ遠ざかる車を見送る
			P.camX = kRoadX - 0.6f; P.camY = 1.7f; P.camZ = 62.0f;
			P.lookX = kCarX; P.lookY = 1.6f; P.lookZ = P.carZ + 10.0f;
		}
		else
		{	// 車がいた所から、崩れた入口を振り返る。しずの面影
			const float k = 0.75f * Ramp(t, 58.0f, 62.5f) + 0.25f * Ramp(t, 62.5f, 68.0f);
			P.camX = Lerp(4.5f, -3.3f, k); P.camY = Lerp(1.55f, 1.3f, k); P.camZ = Lerp(3.0f, -1.6f, k);
			P.lookX = kGhostX + 0.3f; P.lookY = Lerp(1.6f, 1.3f, k); P.lookZ = kGhostZ;
		}
		return P;
	}

	// 崩れ落ちる岩(入口の上から)。i 番目の岩の位置と大きさ
	constexpr int kFallRocks = 9;
	inline void FallRock(int i, float t, float& x, float& y, float& z, float& size, float& spin)
	{
		static const float dx[kFallRocks]  = { -1.4f, 0.3f, 1.5f, -0.6f, 0.9f, -1.8f, 1.9f, 0.0f, -0.2f };
		static const float y0[kFallRocks]  = { 5.6f, 6.1f, 5.4f, 6.6f, 6.0f, 5.2f, 5.0f, 7.0f, 6.4f };
		static const float yr[kFallRocks]  = { 0.55f, 0.75f, 0.6f, 1.55f, 1.35f, 0.4f, 0.4f, 2.35f, 2.9f };   // 積もる高さ
		static const float dz[kFallRocks]  = { 0.9f, 0.6f, 1.0f, 0.4f, 0.5f, 1.4f, 1.5f, 0.2f, 0.1f };
		static const float sz[kFallRocks]  = { 1.3f, 1.5f, 1.2f, 1.4f, 1.2f, 0.9f, 0.9f, 1.3f, 1.0f };
		static const float dl[kFallRocks]  = { 0.0f, 0.15f, 0.3f, 0.45f, 0.6f, 0.75f, 0.9f, 1.05f, 1.25f };
		const float t0 = kCollapseAt + dl[i];
		x = kPortalX + dx[i]; z = kPortalZ + dz[i]; size = sz[i];
		const float u = t - t0;
		if (u <= 0.0f) { y = y0[i]; spin = 0.0f; return; }
		y = y0[i] - 4.9f * u * u;
		if (y < yr[i]) { y = yr[i]; spin = 0.9f + i; return; }
		spin = u * (1.5f + 0.3f * i);
	}
	inline bool RockVisible(int, float t) { return t >= kCollapseAt - 0.01f; }   // 崩れる前は上の斜面に埋まっていて見えない

	// =====================================================================
	// 冒頭: 夕暮れ、調査の依頼でタクシーに乗ってトンネルへ来る(約34秒)。終わるとプロローグ(警備員との会話)へ
	//   0 タクシーが近づいて止まる   8 降りて運転手と話す   23.5 タクシーが去り、入口へ歩く   28.5 暗い入口の前
	// =====================================================================
	constexpr int   kArrCutCount = 4;
	constexpr float kArrCut[kArrCutCount] = { 0.0f, 8.0f, 23.5f, 28.5f };
	constexpr float kArrEnd = 34.0f;              // 暗転し終わってプロローグへ
	constexpr float kArrDoorOpen = 8.9f, kArrDoorClose = 20.8f, kArrLeave = 21.3f;
	inline int ArrCutAt(float t) { int c = 0; for (int i = 0; i < kArrCutCount; ++i) if (t >= kArrCut[i]) c = i; return c; }
	// 夕日の向き(低い。右前)
	constexpr float kDuskSunX = 0.50f, kDuskSunY = 0.11f, kDuskSunZ = 0.86f;
	inline void SunDir(bool arrival, float& x, float& y, float& z)
	{
		const float a = arrival ? kDuskSunX : kSunX, b = arrival ? kDuskSunY : kSunY, c = arrival ? kDuskSunZ : kSunZ;
		const float l = std::sqrt(a * a + b * b + c * c); x = a / l; y = b / l; z = c / l;
	}
	// タクシー: うしろ(-Z)から来て減速し、z=5 で止まる → 21.3 秒から加速して去る
	inline float TaxiZ(float t)
	{
		if (t < 8.0f) { const float u = 8.0f - t; return 5.0f - 0.5f * 1.75f * u * u; }
		if (t < kArrLeave) return 5.0f;
		const float u = t - kArrLeave; return 5.0f + 0.5f * 1.6f * u * u;
	}
	// 入口までの土の道(タクシーを降りた所から)
	inline void ArrPath(float d, float& x, float& z, float& yaw)
	{
		static const float px[] = { 7.2f, 4.6f, 1.6f, -1.6f, -4.2f, -5.4f };
		static const float pz[] = { 4.4f, 4.2f, 2.4f, -0.2f, -3.6f, -6.4f };
		for (int i = 0; i < 5; ++i)
		{
			const float dx = px[i + 1] - px[i], dz = pz[i + 1] - pz[i], L = std::sqrt(dx * dx + dz * dz);
			yaw = std::atan2(dx, dz);
			if (d <= L || i == 4) { const float k = Clamp01(d / L); x = px[i] + dx * k; z = pz[i] + dz * k; return; }
			d -= L;
		}
	}
	inline Pose ArrivalAt(float t)
	{
		Pose P = {};
		P.arrival = true; P.bars = 1.0f; P.roll = 0.0f;
		P.carZ = TaxiZ(t);
		P.collapse = 0.0f; P.ghost = 0.0f; P.white = 0.0f;
		P.fade = (std::fmax)(1.0f - Ramp(t, 0.0f, 1.8f), Ramp(t, kArrEnd - 1.6f, kArrEnd));
		P.guardShow = false; P.firstPerson = false;
		P.doorL = Ramp(t, kArrDoorOpen, kArrDoorOpen + 0.6f) * (1.0f - Ramp(t, kArrDoorClose, kArrDoorClose + 0.5f));   // 後ろの左ドア(自動ドア)
		// 主人公
		P.heroShow = t >= kArrDoorOpen + 0.3f;
		P.heroWalk = false; P.heroX = 8.35f; P.heroZ = 4.4f; P.heroYaw = -1.5708f;
		if (t < 10.4f) { float x, z, y; bool w; Walk(t, kArrDoorOpen + 0.3f, 10.4f, 8.35f, 4.4f, 7.2f, 4.4f, x, z, y, w); P.heroX = x; P.heroZ = z; P.heroYaw = y; P.heroWalk = w; }
		else if (t < 21.2f) { P.heroX = 7.2f; P.heroZ = 4.4f; P.heroYaw = 1.5708f; }   // 運転手のほうを向いて話す
		else
		{
			const float d = 1.45f * (t - 21.4f);
			float x, z, y; ArrPath((std::fmax)(0.0f, d), x, z, y);
			P.heroX = x; P.heroZ = z; P.heroYaw = (t < 21.4f) ? 1.5708f : y; P.heroWalk = t > 21.4f && d < 17.0f;
		}
		P.guardTalk = (t > 12.8f && t < 16.8f);        // 主人公が話している(手ぶり)
		// カメラ
		const int cut = ArrCutAt(t);
		if (cut == 0)
		{	// 道ばたから、近づいてくるタクシーを見る(ヘッドライト)
			P.camX = 3.0f; P.camY = 1.45f; P.camZ = 12.0f;
			P.lookX = Lerp(6.5f, 8.4f, Ramp(t, 0.0f, 8.0f)); P.lookY = 1.0f; P.lookZ = P.carZ;
		}
		else if (cut == 1)
		{	// 降りて、運転手と話す
			const float k = Ramp(t, 8.0f, 23.5f);
			P.camX = Lerp(5.0f, 5.5f, k); P.camY = 1.5f; P.camZ = Lerp(8.8f, 8.2f, k);
			P.lookX = Lerp(8.4f, 7.6f, k); P.lookY = 1.25f; P.lookZ = Lerp(4.4f, 5.4f, Ramp(t, 21.0f, 23.5f));
		}
		else if (cut == 2)
		{	// うしろから: 入口へ向かう
			const float bx = -std::sin(P.heroYaw), bz = -std::cos(P.heroYaw);
			P.camX = P.heroX + bx * 3.2f + 0.6f; P.camY = 1.75f; P.camZ = P.heroZ + bz * 3.2f;
			P.lookX = P.heroX - bx * 6.0f; P.lookY = 1.3f; P.lookZ = P.heroZ - bz * 6.0f;
		}
		else
		{	// 暗い入口の前: 近づいてくる主人公と、口を開けたトンネル
			const float k = Ramp(t, 28.5f, 34.0f);
			P.camX = Lerp(1.8f, 1.0f, k); P.camY = 1.45f; P.camZ = Lerp(0.8f, -0.2f, k);
			P.lookX = Lerp(-3.4f, kPortalX + 0.8f, k); P.lookY = 1.8f; P.lookZ = Lerp(-6.0f, kPortalZ + 0.5f, k);
		}
		return P;
	}
}
