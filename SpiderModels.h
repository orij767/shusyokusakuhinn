#pragma once
// SpiderModels.h : 頭蓋骨クモの FBX モデル(スキンメッシュ + Idle/Walk/Run)の読み込みと描画
//   地下トンネル・下水道 : Assets/Model/skull_spider/   (頭蓋骨に脚が生えたもの。背中に顔)
//   地下施設             : Assets/Model/fang_spider/    (頭蓋骨の下にクモの顔と牙が見えるもの)
//   モデルが見つからない時は、今までの手続き型のクモ(SpiderRig)で描く
//   モデルは「足元が原点・正面 +Z・上 +Y・メートル」に整えてある(Blender で加工済み)
#include "Model.h"
#include "Shader.h"
#include "StealthCore.h"
#include "SpiderRig.h"
#include <DirectXMath.h>
#include <unordered_map>
#include <fstream>
#include <string>
#include <cmath>

namespace SpiderModels
{
	using namespace DirectX;
	enum Kind { KSkull = 0, KFang = 1, KCount = 2 };

	struct KindParams
	{
		float scale;        // 大きさの倍率(モデルは 頭蓋骨クモ 幅1.45m / 地下施設 幅1.55m・高さ1.37m)
		float yawDeg;       // 向きの補正
		float yOff;         // 高さの補正(壁・天井でめり込む時に)
		float lit;          // 明るさ
		float animMul;      // アニメの速さ(1 = 足が滑らない速さ。歩幅から自動で決まる)
		float strideWalk;   // Walk 1周期で進む距離(m, 大きさ1の時)。Blender で作った歩幅
		float strideRun;    // Run 1周期で進む距離
		XMFLOAT3 eye;       // 光る目の位置(モデルの座標。x は左右対称)
		float eyeR;         // 目の大きさ
		bool  eyes;         // 目を光らせる
	};
	struct Params
	{
		bool useModels = true;
		XMFLOAT3 growCenter = { 0.0f, 0.26f, -0.07f };   // 頭蓋骨クモ: 頭蓋骨の中心(モデルの座標)。脚はここへ引っ込む
		float growInner = 0.10f;                          // 引っ込めた脚を置く半径(頭蓋骨の内側)
		KindParams k[KCount] = {
			{ 1.0f, 0.0f, 0.0f, 0.9f, 1.0f, 0.70f, 1.16f, { 0.107f, 0.335f, -0.072f }, 0.030f, true },   // 頭蓋骨クモ: 口が正面。背中の頭蓋骨の目
			{ 1.0f, 0.0f, 0.0f, 0.9f, 1.0f, 0.75f, 1.24f, { 0.140f, 1.155f, -0.095f }, 0.040f, true },   // 地下施設: 頭蓋骨の眼窩の奥
		};
	};
	inline Params& P() { static Params p; return p; }
	inline Model*& Slot(int k) { static Model* m[KCount] = {}; return m[k]; }
	inline Shader*& GrowVS() { static Shader* s = nullptr; return s; }   // VS_SkinGrow(SceneVisual::Init で入れる)
	inline const char* KindName(int k) { return k == KSkull ? "skull_spider" : "fang_spider"; }

	inline bool FileExists(const std::string& f) { std::ifstream s(f, std::ios::binary); return s.good(); }

	// SceneRoot::Init から1回。ファイルがそろっていない種類は読み込まない(手続き型で描く)
	inline void Load(Model* skull, Model* fang)
	{
		Model* ms[KCount] = { skull, fang };
		for (int k = 0; k < KCount; ++k)
		{
			Slot(k) = nullptr;
			if (!ms[k]) continue;
			const std::string dir = std::string("Assets/Model/") + KindName(k) + "/";
			const std::string base = dir + KindName(k);
			const char* clips[] = { "Idle", "Walk", "Run" };
			bool ok = FileExists(base + ".fbx");
			for (const char* c : clips) ok = ok && FileExists(base + "_" + c + ".fbx");
			if (!ok) continue;
			if (!ms[k]->Load((base + ".fbx").c_str(), 1.0f, true, false)) continue;   // simple=false: ボーンを残す
			for (const char* c : clips) ms[k]->LoadAnimation((base + "_" + c + ".fbx").c_str(), c, true);
			Slot(k) = ms[k];
		}
	}

	// どのモデルで描くか: 地下施設は牙のあるクモ、それ以外は頭蓋骨クモ
	inline int KindFor(const LevelData& L, const EnemyData& e) { (void)e; return L.stage == 2 ? KFang : KSkull; }
	inline bool Has(int k) { return P().useModels && Slot(k) != nullptr; }

	inline float Sm01(float t) { t = t < 0 ? 0 : (t > 1 ? 1 : t); return t * t * (3.0f - 2.0f * t); }

	// 飾りの子グモ(巣にとまっている): 好きな向き(world)で、クリップとフレームを指定して描く
	inline void DrawDecor(int kind, Shader* vs, Shader* ps, const XMFLOAT4X4& view, const XMFLOAT4X4& proj,
	                      XMFLOAT4* light, XMFLOAT4* flash, XMFLOAT4* extra, const XMMATRIX& world, const char* clip, int frame,
	                      float eyeGlow, const SpiderRig::Parts& parts, const SpiderRig::DrawPart& drawPart, bool partsOk)
	{
		Model* m = Slot(kind);
		if (!m || !vs || !ps) return;
		m->UpdateAnimation(clip, frame < 0 ? 0 : frame);
		XMFLOAT4X4 mat[3]; mat[1] = view; mat[2] = proj;
		XMStoreFloat4x4(&mat[0], XMMatrixTranspose(world));
		mat[0] = mat[0] * m->GetScaleBaseMatrix();
		vs->WriteBuffer(0, mat);
		ps->WriteBuffer(0, light); ps->WriteBuffer(1, flash); ps->WriteBuffer(2, extra);
		m->SetVertexShader(vs); m->SetPixelShader(ps);
		m->Draw();
		const KindParams& kp = P().k[kind];
		if (partsOk && kp.eyes && parts.joint && eyeGlow > 0.0f)
			for (int sd = -1; sd <= 1; sd += 2)
				drawPart(parts.joint, XMMatrixScaling(kp.eyeR * 2.0f, kp.eyeR * 2.0f, kp.eyeR * 2.0f) * XMMatrixTranslation(kp.eye.x * sd, kp.eye.y, kp.eye.z) * world,
					XMFLOAT4(0.1f, 0.0f, 0.0f, 0.4f), XMFLOAT4(1.6f * eyeGlow, 0.08f * eyeGlow, 0.04f * eyeGlow, 0.0f));
	}

	// 1匹を描く。vs = VS_SkinLit, ps = PS_TexLit。目と糸は SpiderRig の部品(PS_Spider)で描く
	inline void DrawSpider(int kind, Shader* vs, Shader* ps, const XMFLOAT4X4& view, const XMFLOAT4X4& proj,
	                       XMFLOAT4* light, XMFLOAT4* flash, XMFLOAT4* extra,
	                       const EnemyData& e, float time, const SpiderRig::Parts& parts, const SpiderRig::DrawPart& drawPart, bool partsOk)
	{
		Model* m = Slot(kind);
		if (!m || !vs || !ps || e.surf == 8) return;                         // surf 8 = 水の中(見えない)
		const KindParams& kp = P().k[kind];
		const float es = e.scale;
		const float sc = es * kp.scale;
		const float h = SpiderRig::kBodyH * es;                               // 体の中心の高さ(ゲーム側の基準)
		const SpiderPose sp = GetSpiderPose(e, h);
		const float rear = e.rear;

		float bx = sp.x, by = sp.y + 0.5f * rear, bz = sp.z, yaw = sp.yaw, roll = sp.roll, pitch = sp.pitch - 1.05f * rear;
		float size = sc;
		if (e.dormant)            // 吊られている: 腹を上に、糸にゆられる。目覚めると震えだす
		{
			bx = e.x + 0.06f * std::sin(time * 0.7f + e.gait); bz = e.z + 0.06f * std::cos(time * 0.55f + e.gait * 1.3f);
			by = e.hangY + 0.02f * std::sin(time * 1.1f + e.gait);
			yaw = e.yaw + 0.5f * std::sin(time * 0.45f + e.gait);
			roll = 3.14159265f; pitch = 0.0f;
			size = sc * (0.8f + 0.2f * Sm01(e.wake));
			if (e.wake > 0.0f) { roll += 0.12f * e.wake * std::sin(time * 29.0f); pitch += 0.10f * e.wake * std::sin(time * 23.0f); }
		}
		const XMMATRIX rot = XMMatrixRotationRollPitchYaw(pitch, yaw + XMConvertToRadians(kp.yawDeg), roll);
		const XMMATRIX world = XMMatrixScaling(size, size, size) * XMMatrixTranslation(0.0f, -h + kp.yOff, 0.0f) * rot * XMMatrixTranslation(bx, by, bz);

		// ---- クリップとフレーム: 動いている時は「進んだ距離 ÷ 歩幅」でアニメを進める(足が床で滑らない)。止まっている時は Idle ----
		struct Track { XMFLOAT3 p; float cycle; float still; };
		static std::unordered_map<const void*, Track> tracks;
		Track& tr = tracks[&e];
		const float mv = (bx - tr.p.x) * (bx - tr.p.x) + (bz - tr.p.z) * (bz - tr.p.z) + (by - tr.p.y) * (by - tr.p.y);
		const float step = std::sqrt(mv);
		tr.p = { bx, by, bz };
		const bool run = (e.mode == EnemyMode::Chase) || e.wallFast;
		const float stride = (run ? kp.strideRun : kp.strideWalk) * sc;
		if (step < 0.5f) tr.cycle += step / (std::max)(0.05f, stride) * kp.animMul;     // 0.5m 以上の瞬間移動(ワープ・やり直し)は数えない
		tr.cycle -= std::floor(tr.cycle);
		tr.still = (step > 1e-4f) ? 0.0f : tr.still + 1.0f;
		const bool moving = tr.still < 4.0f;                                             // 数フレーム止まったら Idle
		const char* clip = "Idle";
		float frame = time * 30.0f * kp.animMul + (float)(e.id * 7);
		if (e.dormant) { clip = e.wake > 0.01f ? "Run" : "Idle"; frame = time * 30.0f * (e.wake > 0.01f ? 1.6f : 0.12f); }
		else if (rear > 0.01f) { clip = "Run"; frame = time * 30.0f * 0.55f; }                          // 食べる: 脚をゆっくり動かす
		else if (e.surf == 4 || e.surf == 6 || e.surf == 7) { clip = "Run"; frame = time * 30.0f * 1.2f; }   // 落ちる・水から出る・もぐる
		else if (moving)
		{
			clip = run ? "Run" : "Walk";
			frame = tr.cycle * (run ? 16.0f : 24.0f);                         // Walk 24 / Run 16 フレームで1周期
		}
		if (frame < 0.0f) frame = 0.0f;
		m->UpdateAnimation(clip, (int)frame);

		XMFLOAT4X4 mat[3];
		mat[1] = view; mat[2] = proj;
		XMStoreFloat4x4(&mat[0], XMMatrixTranspose(world));
		mat[0] = mat[0] * m->GetScaleBaseMatrix();
		// 吊るされている頭蓋骨クモ: 脚を頭蓋骨の中へ引っ込めて「頭蓋骨だけ」に見せる。目覚めると脚が伸びてくる
		Shader* useVs = vs;
		if (e.dormant && kind == KSkull)
			if (Shader* gvs = GrowVS())
			{
				struct GrowBuf { XMFLOAT4 center; XMFLOAT4 param; XMFLOAT4 mask[100]; };
				static GrowBuf gb = {};
				static bool maskReady = false;
				if (!maskReady)
				{
					maskReady = true;
					m->ForEachBone([&](const std::string& name, int idx)
						{
							const bool isLeg = name.find("Limb") != std::string::npos || name.compare(0, 5, "bone_") == 0;
							if (isLeg && idx >= 0 && idx < 400) (&gb.mask[idx >> 2].x)[idx & 3] = 1.0f;
						});
				}
				const float g = Sm01((e.wake - 0.05f) / 0.95f);            // 目覚めの進み = 脚の伸び
				gb.center = { P().growCenter.x, P().growCenter.y, P().growCenter.z, g };
				gb.param = { P().growInner, 0.0f, 0.0f, 0.0f };
				gvs->WriteBuffer(1, &gb);
				useVs = gvs;
			}
		useVs->WriteBuffer(0, mat);
		ps->WriteBuffer(0, light);
		ps->WriteBuffer(1, flash);
		ps->WriteBuffer(2, extra);
		m->SetVertexShader(useVs);
		m->SetPixelShader(ps);
		m->Draw();

		if (!partsOk) return;
		// ---- 光る目(暗闇で赤く光る。気づくと強く) ----
		if (kp.eyes && parts.joint)
		{
			float glow = (e.mode == EnemyMode::Chase) ? 2.6f : (0.9f + 1.2f * e.awareness);
			if (e.dormant) glow = 0.05f + 3.0f * e.wake;
			const float pulse = 0.85f + 0.15f * std::sin(time * 5.0f + e.gait);
			const XMFLOAT4 col = { 0.10f, 0.0f, 0.0f, 0.4f };
			const XMFLOAT4 emi = { 1.6f * glow * pulse, 0.08f * glow, 0.04f * glow, 0.0f };
			for (int s = -1; s <= 1; s += 2)
			{
				const XMMATRIX em = XMMatrixScaling(kp.eyeR * 2.0f, kp.eyeR * 2.0f, kp.eyeR * 2.0f)
					* XMMatrixTranslation(kp.eye.x * s, kp.eye.y, kp.eye.z) * world;
				drawPart(parts.joint, em, col, emi);
			}
		}
		// ---- 糸: 吊られている時は3本、落ちる時は1本 ----
		if (parts.seg)
		{
			const XMFLOAT4 th = { 0.8f, 0.82f, 0.86f, 0.3f }, thE = { 0.15f, 0.15f, 0.17f, 0 };
			if (e.dormant)
			{
				const float top = e.anchorY > 0.0f ? e.anchorY : e.ceilH;
				const XMVECTOR hp = XMVectorSet(bx, by + 0.15f * sc, bz, 1);
				drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(e.x, top, e.z, 1), hp, 0.014f), th, thE);
				drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(e.x + 0.22f, top, e.z - 0.1f, 1), hp, 0.008f), th, thE);
				drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(e.x - 0.18f, top, e.z + 0.14f, 1), hp, 0.008f), th, thE);
			}
			else if (e.surf == 4)
			{
				const float top = e.anchorY > 0.0f ? e.anchorY : e.ceilH;
				drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(e.x, top, e.z, 1), XMVectorSet(sp.x, sp.y + 0.05f, sp.z, 1), 0.012f), th, thE);
			}
		}
	}
}
