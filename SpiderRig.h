#pragma once
// ============================================================================
// SpiderRig.h : クモの描画(手続き型)。モデルは「頭蓋骨・眼窩・眼・腹・脚の筒・関節の球」の小さなOBJだけ。
//   脚は 2 関節のIK(股→膝→足先)で、足先を歩行の位相に合わせて動かす。
//   体の座標系(局所)は「体の中心が原点・前が +Z・上が +Y・床(足がつく面)が -Y 側」。
//   天井では体全体が 180 度ひっくり返るので、脚の計算は床の時と同じまま天井を歩ける。
//   ボスは Akai(人型)の背中から、同じ仕組みの太い脚を生やす。
// ============================================================================
#include "StealthCore.h"
#include <DirectXMath.h>
#include <functional>
#include <cmath>

namespace SpiderRig
{
	using namespace DirectX;

	struct Parts { class Model *skull = nullptr, *sock = nullptr, *eye = nullptr, *abd = nullptr, *seg = nullptr, *joint = nullptr; };
	// 1パーツを描く関数(SceneVisual が作る): モデル, ワールド行列, 色(rgb + リム倍率), 自己発光(rgb)
	using DrawPart = std::function<void(class Model*, const XMMATRIX&, const XMFLOAT4&, const XMFLOAT4&)>;

	constexpr float kBodyH = 0.50f;         // 床から体の中心までの高さ

	// 2点 a→b を結ぶ筒(sp_seg は +Z 向きに長さ1・太さ1)の行列
	inline XMMATRIX SegMatrix(FXMVECTOR a, FXMVECTOR b, float th)
	{
		XMVECTOR d = XMVectorSubtract(b, a);
		float len = XMVectorGetX(XMVector3Length(d));
		if (len < 1e-4f) len = 1e-4f;
		XMVECTOR z = XMVectorScale(d, 1.0f / len);
		XMVECTOR up = std::fabs(XMVectorGetY(z)) > 0.95f ? XMVectorSet(1, 0, 0, 0) : XMVectorSet(0, 1, 0, 0);
		XMVECTOR x = XMVector3Normalize(XMVector3Cross(up, z));
		XMVECTOR y = XMVector3Cross(z, x);
		XMMATRIX R(XMVectorSetW(x, 0), XMVectorSetW(y, 0), XMVectorSetW(z, 0), XMVectorSetW(a, 1));
		return XMMatrixScaling(th, th, len) * R;
	}
	// 2関節IK。膝の位置と、実際に届く足先を返す。hint は膝が曲がる向き
	inline void Leg2(FXMVECTOR hip, FXMVECTOR foot, float l1, float l2, FXMVECTOR hint, XMVECTOR& knee, XMVECTOR& footOut)
	{
		XMVECTOR d = XMVectorSubtract(foot, hip);
		float dist0 = XMVectorGetX(XMVector3Length(d));
		XMVECTOR dir = dist0 > 1e-4f ? XMVectorScale(d, 1.0f / dist0) : XMVectorSet(0, -1, 0, 0);
		float dist = dist0;
		const float lo = std::fabs(l1 - l2) + 0.02f, hi = l1 + l2 - 0.02f;
		if (dist < lo) dist = lo; if (dist > hi) dist = hi;
		float cosA = (l1 * l1 + dist * dist - l2 * l2) / (2.0f * l1 * dist);
		cosA = cosA > 1.0f ? 1.0f : (cosA < -1.0f ? -1.0f : cosA);
		float sinA = std::sqrt(1.0f - cosA * cosA);
		XMVECTOR perp = XMVectorSubtract(hint, XMVectorScale(dir, XMVectorGetX(XMVector3Dot(hint, dir))));
		float pl = XMVectorGetX(XMVector3Length(perp));
		perp = pl > 1e-4f ? XMVectorScale(perp, 1.0f / pl) : XMVectorSet(0, 1, 0, 0);
		knee = XMVectorAdd(hip, XMVectorAdd(XMVectorScale(dir, l1 * cosA), XMVectorScale(perp, l1 * sinA)));
		footOut = XMVectorAdd(hip, XMVectorScale(dir, dist));
	}

	// 脚1本を描く(局所座標 → body 行列でワールドへ)
	inline void DrawLeg(const Parts& P, const DrawPart& draw, const XMMATRIX& body, FXMVECTOR hip, FXMVECTOR foot,
		float l1, float l2, FXMVECTOR hint, float th1, float th2, const XMFLOAT4& col)
	{
		XMVECTOR knee, f;
		Leg2(hip, foot, l1, l2, hint, knee, f);
		const XMFLOAT4 none = { 0, 0, 0, 0 };
		draw(P.seg, SegMatrix(hip, knee, th1) * body, col, none);
		draw(P.seg, SegMatrix(knee, f, th2) * body, col, none);
		const float jr = th1 * 1.35f;
		draw(P.joint, XMMatrixScaling(jr, jr, jr) * XMMatrixTranslationFromVector(knee) * body, col, none);
	}

	// ---- 通常のクモ(頭蓋骨スパイダー) ----
	inline float Sm01(float t) { t = t < 0 ? 0 : (t > 1 ? 1 : t); return t * t * (3.0f - 2.0f * t); }

	inline void DrawSpider(const Parts& P, const DrawPart& draw, const EnemyData& e, float time)
	{
		if (e.surf == 8) return;                                            // 水中(見えない)
		const float sc = e.scale;
		const SpiderPose sp = GetSpiderPose(e, kBodyH * sc);
		// 体の向き: 進行方向まわりに roll(天井では 180 度)。食べる時は体を起こす(rear)
		const float breathe = 0.012f * std::sin(time * 2.0f + e.gait);
		const float rear = e.rear;
		float bx = sp.x, by = sp.y + breathe + 0.5f * rear, bz = sp.z, byaw = sp.yaw;
		float kw = 1.0f;                                                   // 体・脚の大きさ(目覚めで 0→1)
		if (e.dormant)                                                      // 吊られた頭蓋骨: 糸にゆられる
		{
			bx = e.x + 0.06f * std::sin(time * 0.7f + e.gait); bz = e.z + 0.06f * std::cos(time * 0.55f + e.gait * 1.3f);
			by = e.hangY + 0.02f * std::sin(time * 1.1f + e.gait);
			byaw = e.yaw + 0.5f * std::sin(time * 0.45f + e.gait);
			kw = Sm01(e.wake);
		}
		XMMATRIX body = XMMatrixScaling(sc, sc, sc) * XMMatrixRotationRollPitchYaw(-1.05f * rear + sp.pitch, byaw, e.dormant ? 0.0f : sp.roll) * XMMatrixTranslation(bx, by, bz);

		// 色(variant 0: 黒い体 + 骨の色の頭蓋骨 / 1: 白い個体)
		XMFLOAT4 cSkull, cBody, cLeg, cSock = { 0.01f, 0.01f, 0.012f, 0.5f }, eye;
		const bool alert = (e.mode == EnemyMode::Chase);
		if (e.variant == 2)            // 地下施設の大型個体: 赤黒い頭蓋骨・骨の白い長い脚・まぶしい赤い眼
		{
			cSkull = { 0.42f, 0.13f, 0.10f, 1.2f }; cBody = { 0.10f, 0.03f, 0.03f, 1.0f }; cLeg = { 0.70f, 0.66f, 0.58f, 1.0f };
			eye = alert ? XMFLOAT4(2.6f, 0.15f, 0.05f, 0) : XMFLOAT4(1.4f, 0.08f, 0.03f, 0);
		}
		else if (e.variant == 1)
		{
			cSkull = { 0.88f, 0.90f, 0.92f, 1.0f }; cBody = { 0.52f, 0.53f, 0.58f, 1.0f }; cLeg = { 0.62f, 0.63f, 0.68f, 1.0f };
			eye = alert ? XMFLOAT4(0.3f, 1.2f, 1.6f, 0) : XMFLOAT4(0.1f, 0.5f, 0.7f, 0);
		}
		else
		{
			cSkull = { 0.78f, 0.74f, 0.62f, 1.0f }; cBody = { 0.075f, 0.055f, 0.05f, 1.0f }; cLeg = { 0.10f, 0.08f, 0.07f, 1.0f };
			eye = alert ? XMFLOAT4(1.8f, 0.12f, 0.05f, 0) : XMFLOAT4(0.7f, 0.08f, 0.03f, 0);
		}
		const XMFLOAT4 none = { 0, 0, 0, 0 };
		XMMATRIX skullM = body;
		if (e.dormant && e.wake > 0.0f) skullM = XMMatrixRotationX(0.10f * e.wake * std::sin(time * 31.0f)) * XMMatrixRotationZ(0.08f * e.wake * std::sin(time * 23.0f)) * body;   // 目覚めかけて震える
		else if (rear > 0.6f) skullM = XMMatrixRotationX(0.07f * std::sin(time * 26.0f)) * body;                                                                                      // 食べる時のあごの震え
		const float eyeGlow = e.dormant ? (0.05f + 3.0f * e.wake) : 1.0f;
		const XMFLOAT4 eyeE = { eye.x * eyeGlow, eye.y * eyeGlow, eye.z * eyeGlow, 0 };
		draw(P.skull, skullM, cSkull, none);
		draw(P.sock, skullM, cSock, none);
		draw(P.eye, skullM, cSkull, eyeE);
		if (e.dormant)                                                      // 吊るしの糸(天井から3本)
		{
			const float top = e.anchorY > 0.0f ? e.anchorY : e.ceilH;
			const XMFLOAT4 th = { 0.8f, 0.82f, 0.86f, 0.3f }, thE = { 0.15f, 0.15f, 0.17f, 0 };
			const XMVECTOR h = XMVectorSet(bx, by + 0.22f, bz, 1);
			draw(P.seg, SegMatrix(XMVectorSet(e.x, top, e.z, 1), h, 0.014f), th, thE);
			draw(P.seg, SegMatrix(XMVectorSet(e.x + 0.22f, top, e.z - 0.1f, 1), h, 0.008f), th, thE);
			draw(P.seg, SegMatrix(XMVectorSet(e.x - 0.18f, top, e.z + 0.14f, 1), h, 0.008f), th, thE);
			if (kw <= 0.001f) return;                                       // 眠っている間は頭蓋骨だけ
		}
		const XMMATRIX bodyS = XMMatrixScaling(kw, kw, kw) * body;
		draw(P.abd, bodyS, cBody, none);
		if (e.variant == 2)            // 腹に、食べた獲物の小さな頭蓋骨が2つ埋まっている
			for (int k = -1; k <= 1; k += 2)
			{
				const XMMATRIX m = XMMatrixScaling(0.42f, 0.42f, 0.42f) * XMMatrixRotationRollPitchYaw(-0.5f, 3.14159f + 0.35f * k, 0.2f * k) * XMMatrixTranslation(0.11f * k, 0.13f, -0.36f) * bodyS;
				draw(P.skull, m, cSkull, none); draw(P.sock, m, cSock, none); draw(P.eye, m, cSkull, XMFLOAT4(eyeE.x * 0.5f, eyeE.y * 0.5f, eyeE.z * 0.5f, 0));
			}

		// 脚 8 本
		static const float zHip[4] = { 0.17f, 0.05f, -0.08f, -0.20f };
		static const float zFoot[4] = { 0.80f, 0.32f, -0.25f, -0.78f };
		const bool falling = (e.surf == 4);
		for (int k = 0; k < 4; ++k) for (int sd = 0; sd < 2; ++sd)
		{
			const float s = sd == 0 ? -1.0f : 1.0f;
			XMVECTOR hip = XMVectorSet(s * 0.13f, -0.03f, zHip[k], 1);
			float ph = e.gait + (float)((k + sd) % 2) * 3.14159265f + k * 0.35f;
			float fx = s * (0.95f + 0.06f * (float)(k % 2));
			float fy = -kBodyH + 0.02f + std::fmax(0.0f, std::sin(ph)) * 0.16f + 0.012f * std::sin(time * 2.3f + k * 1.7f + sd);
			float fz = zFoot[k] + 0.20f * std::cos(ph);
			if (falling) { fx *= 1.25f; fy = -kBodyH + 0.55f; }               // 落ちる時は脚を広げる
			if (e.variant == 2) { fx *= 1.2f; fz *= 1.15f; }
			if (e.surf == 6) { fx *= 1.15f; fz += 0.35f * (1.0f - Sm01(e.surfT / 1.4f)); fy += 0.25f * std::sin(time * 9.0f + k); }   // 水から這い出る: 前脚で縁をつかむ
			if (e.dormant) { fx *= 0.8f; fy = -kBodyH + 0.35f + 0.1f * std::sin(time * 1.5f + k + sd); }   // 吊られている間は脚がだらんと下がる
			if (rear > 0.01f && k < 2)                                         // 前脚をもたげて、ゆらゆらとかざす
			{
				fy += (-0.02f + 0.22f * std::sin(time * 3.0f + sd * 2.0f + k) - fy) * rear;
				fz += 0.55f * rear; fx *= 1.0f - 0.25f * rear;
			}
			XMVECTOR foot = XMVectorSet(fx, fy, fz, 1);
			const float lk = (e.variant == 2) ? 1.2f : 1.0f;
			DrawLeg(P, draw, bodyS, hip, foot, 0.62f * lk, 0.78f * lk, XMVectorSet(s * 0.5f, 1.0f, 0.0f, 0), 0.055f, 0.036f, cLeg);
		}
		// 落下中は天井から糸を伸ばす
		if (falling)
		{
			XMVECTOR a = XMVectorSet(e.x, e.anchorY > 0.0f ? e.anchorY : e.ceilH, e.z, 1), b = XMVectorSet(sp.x, sp.y + 0.05f, sp.z, 1);
			draw(P.seg, SegMatrix(a, b, 0.012f), XMFLOAT4(0.8f, 0.82f, 0.86f, 0.3f), XMFLOAT4(0.15f, 0.15f, 0.17f, 0));
		}
	}

	// ---- ボスの背中の脚(6 本)と、降下の糸 ----
	//   foot は地面(ワールド y=0)につく。体の原点は足元 (x, y=dropY, z)、向きは yaw
	inline void DrawBossLegs(const Parts& P, const DrawPart& draw, float x, float z, float yaw, float dropY, float gait,
		float scale, float ceilY, bool showThread)
	{
		XMMATRIX body = XMMatrixRotationRollPitchYaw(0.0f, yaw, 0.0f) * XMMatrixTranslation(x, dropY, z);
		const XMFLOAT4 col = { 0.07f, 0.055f, 0.05f, 1.0f };
		static const float zFoot[3] = { 1.7f, 0.1f, -1.7f };
		const float sc = scale;
		for (int k = 0; k < 3; ++k) for (int sd = 0; sd < 2; ++sd)
		{
			const float s = sd == 0 ? -1.0f : 1.0f;
			XMVECTOR hip = XMVectorSet(s * 0.30f * sc, 2.35f * sc / 1.9f * 1.0f, -0.35f * sc / 1.9f + 0.0f, 1);
			float ph = gait + (float)((k + sd) % 2) * 3.14159265f + k * 0.5f;
			float fx = s * (2.3f + 0.35f * (float)(k % 2));
			float fz = zFoot[k] - 0.4f + 0.45f * std::cos(ph);
			float fy = -dropY + 0.02f + std::fmax(0.0f, std::sin(ph)) * 0.35f;
			XMVECTOR foot = XMVectorSet(fx, fy, fz, 1);
			DrawLeg(P, draw, body, hip, foot, 1.9f, 2.5f, XMVectorSet(s * 0.6f, 1.0f, 0.0f, 0), 0.17f, 0.11f, col);
		}
		if (showThread)
		{
			XMVECTOR a = XMVectorSet(x, ceilY, z, 1), b = XMVectorSet(x, dropY + 2.9f * sc / 1.9f, z, 1);
			draw(P.seg, SegMatrix(a, b, 0.05f), XMFLOAT4(0.8f, 0.82f, 0.86f, 0.3f), XMFLOAT4(0.18f, 0.18f, 0.2f, 0));
		}
	}
}
