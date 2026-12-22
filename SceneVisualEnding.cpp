// SceneVisualEnding.cpp : エンディング(地上)の描画
//   太陽の下の地上: 空 / 地形 / 道路 / 崩れたトンネルの入口 / 警備員の車 / 木・電柱・ガードレール / 主人公と警備員
//   太陽は「いちばん近い非常灯」の枠(lampPos[0])を使って照らす。影の深度マップも太陽から(平行投影)
//   動き・時間割は EndingScene.h(StealthCore と同じ値)
#include "SceneVisual.h"
#include "Model.h"
#include "Shader.h"
#include "LevelLayout.h"
#include "StealthCore.h"
#include "EndingScene.h"
#include "SpiderRig.h"
#include "DirectX.h"
#include <cmath>

namespace
{
	struct TreeDef { float x, y, z; int kind; float s, yaw; };
	const TreeDef kTrees[] = {
#include "EndingTrees.inl"
	};
	// 入口の前に、もとから崩れていたがれき { x, z, 大きさ, 向き, 種類 }
	struct PileDef { float dx, dz, s, yaw; int kind; };
	const PileDef kPile[] = {
		{ -1.6f, 0.9f, 0.9f, 0.3f, 0 }, { -0.4f, 1.3f, 0.7f, 1.7f, 1 }, { 0.9f, 1.0f, 1.0f, 2.6f, 2 }, { 1.9f, 0.6f, 0.6f, 0.9f, 0 },
		{ -2.4f, 1.8f, 0.45f, 2.0f, 1 }, { 2.6f, 2.1f, 0.5f, 4.0f, 2 }, { 0.2f, 2.4f, 0.4f, 5.1f, 0 }, { -1.0f, 2.9f, 0.3f, 3.3f, 2 },
		{ 1.5f, 3.2f, 0.28f, 1.1f, 1 }, { -3.4f, 3.6f, 0.35f, 0.5f, 0 }, { 3.6f, 3.0f, 0.3f, 2.2f, 1 }, { -0.3f, 0.5f, 1.1f, 0.8f, 1 },
	};
	constexpr float kSunDist = 2000.0f;
}

void SceneVisual::DrawEndingWorld(const DirectX::XMFLOAT4X4* camMat, const DirectX::XMFLOAT4* frustum)
{
	using namespace DirectX;
	GameData& G = Game();
	const bool arrival = (G.state == GameState::Cinematic && G.cine.type == 6);     // 冒頭(夕暮れ・タクシー)
	const float t = arrival ? G.cine.t : G.stateTimer;
	const Ending::Pose P = arrival ? Ending::ArrivalAt(t) : Ending::At(t);
	Shader* vsL = GetObj<Shader>("VS_Level");
	Shader* psTex = GetObj<Shader>("PS_TexLit");
	Shader* psCol = GetObj<Shader>("PS_Spider");
	Shader* vsSkin = GetObj<Shader>("VS_SkinLit");
	if (!vsL || !psTex || !psCol) return;
	const bool shadowPass = (m_pass != 0);

	XMFLOAT4X4 mat[3]; mat[1] = camMat[1]; mat[2] = camMat[2];
	auto visible = [&](float x, float y, float z, float r)
		{
			if (!m_culling) return true;
			for (int i = 0; i < 6; ++i)
				if (frustum[i].x * x + frustum[i].y * y + frustum[i].z * z + frustum[i].w < -r) { ++m_culledCount; return false; }
			return true;
		};

	// ---- 光: 空の明るさ(影なし) + 太陽(影あり。非常灯の 0 番の枠) ----
	XMFLOAT3 sun; Ending::SunDir(arrival, sun.x, sun.y, sun.z);
	const float dayIn = arrival ? 1.0f : 0.55f + 0.45f * Ending::Ramp(t, 0.0f, 3.0f);      // 目が慣れるまで少しまぶしく
	// 朝(エンディング): 青い空の光 / 夕暮れ(冒頭): 暗い紫の空の光
	const XMFLOAT3 skyDif = arrival ? XMFLOAT3(0.10f, 0.07f, 0.06f) : XMFLOAT3(0.16f, 0.15f, 0.13f);
	const XMFLOAT3 skyAmb = arrival ? XMFLOAT3(0.15f, 0.13f, 0.19f) : XMFLOAT3(0.34f, 0.38f, 0.46f);
	XMFLOAT4 light[3] = {
		{ skyDif.x * m_endSky, skyDif.y * m_endSky, skyDif.z * m_endSky, 1.0f },     // 空からの光(向きあり)
		{ skyAmb.x * m_endSky, skyAmb.y * m_endSky, skyAmb.z * m_endSky, 1.0f },     // 環境光
		{ -sun.x, -sun.y, -sun.z, 0.0f } };
	XMFLOAT4 flash[3] = { { 0, -1000, 0, 1 }, { 0, -1, 0, 1 }, { 0, 0, 0, 1 } };
	XMFLOAT4 extra[20] = {};
	const XMFLOAT3 camPos = { P.camX, P.camY, P.camZ };
	extra[0] = { camPos.x, camPos.y, camPos.z, 0.0f };
	extra[1] = { G.brightness, 1.0f, 0.0f, 0.0f };                          // 近接光・リムライトは使わない
	extra[2] = { 0, 0, 0, 0 };
	extra[3] = { camPos.x + sun.x * kSunDist, sun.y * kSunDist, camPos.z + sun.z * kSunDist, 1.0e7f };
	const float sp = m_endSun * dayIn;
	extra[7] = arrival ? XMFLOAT4(0.95f * sp, 0.46f * sp, 0.22f * sp, 0.0f) : XMFLOAT4(1.30f * sp, 1.12f * sp, 0.90f * sp, 0.0f);   // 夕日は赤く弱い
	for (int k = 1; k < 4; ++k) { extra[3 + k] = { 0, -1000, 0, 1.0f }; extra[7 + k] = { 0, 0, 0, 1.0f }; }
	memcpy(&extra[11], &m_flashVP, sizeof(XMFLOAT4X4));
	memcpy(&extra[15], &m_lampVP, sizeof(XMFLOAT4X4));
	extra[19] = { 0.0f, m_lampShadowOn ? 1.0f : 0.0f, 1.0f / (float)kShadowSize, m_shadowBias };
	// 空: 自分で光っているように(環境光 1・太陽なし)
	XMFLOAT4 skyLight[3] = { { 0, 0, 0, 1 }, { m_endSkyTex, m_endSkyTex, m_endSkyTex, 1 }, light[2] };
	XMFLOAT4 skyExtra[20]; memcpy(skyExtra, extra, sizeof(extra)); skyExtra[7] = { 0, 0, 0, 0 };

	auto setWorld = [&](Model* m, const XMMATRIX& world)
		{
			XMStoreFloat4x4(&mat[0], XMMatrixTranspose(world));
			mat[0] = mat[0] * m->GetScaleBaseMatrix();
		};
	// テクスチャのあるもの
	auto drawTex = [&](Model* m, const XMMATRIX& world, const XMFLOAT4* lt = nullptr, const XMFLOAT4* ex = nullptr)
		{
			if (!m) return;
			setWorld(m, world);
			void* L = (void*)(lt ? lt : light); void* E = (void*)(ex ? ex : extra);
			vsL->WriteBuffer(0, mat); vsL->WriteBuffer(1, L);
			psTex->WriteBuffer(0, L); psTex->WriteBuffer(1, flash); psTex->WriteBuffer(2, E);
			m->SetVertexShader(vsL); m->SetPixelShader(psTex);
			m->Draw();
		};
	// 単色のもの(車・木・電柱)
	auto drawCol = [&](Model* m, const XMMATRIX& world, const XMFLOAT4& col, const XMFLOAT4& emi)
		{
			if (!m) return;
			if (shadowPass && (emi.x + emi.y + emi.z) > 0.3f) return;
			setWorld(m, world);
			XMFLOAT4 part[2] = { col, { emi.x, emi.y, emi.z, 0.0f } };
			vsL->WriteBuffer(0, mat); vsL->WriteBuffer(1, light);
			psCol->WriteBuffer(0, light); psCol->WriteBuffer(1, flash); psCol->WriteBuffer(2, extra); psCol->WriteBuffer(3, part);
			m->SetVertexShader(vsL); m->SetPixelShader(psCol);
			m->Draw(-1);
		};
	// 人(スキンメッシュ)
	auto drawSkin = [&](Model* m, const char* anim, float animT, float x, float z, float yaw)
		{
			if (!m || !vsSkin) return;
			m->UpdateAnimation(anim, (int)(animT * 30.0f));
			setWorld(m, XMMatrixRotationY(yaw) * XMMatrixTranslation(x, 0.0f, z));
			vsSkin->WriteBuffer(0, mat);
			psTex->WriteBuffer(0, light); psTex->WriteBuffer(1, flash); psTex->WriteBuffer(2, extra);
			m->SetVertexShader(vsSkin); m->SetPixelShader(psTex);
			m->Draw();
		};
	Model* box = GetObj<Model>("SF_box");
	Model* seg = GetObj<Model>("SP_seg");
	const XMFLOAT4 noE = { 0, 0, 0, 0 };
	auto boxAt = [&](float x, float y, float z, float sx, float sy, float sz, float yaw, const XMFLOAT4& col, const XMFLOAT4& emi)
		{
			drawCol(box, XMMatrixScaling(sx, sy, sz) * XMMatrixRotationY(yaw) * XMMatrixTranslation(x, y, z), col, emi);
		};
	auto segAt = [&](float ax, float ay, float az, float bx, float by, float bz, float r, const XMFLOAT4& col)
		{
			drawCol(seg, SpiderRig::SegMatrix(XMVectorSet(ax, ay, az, 1), XMVectorSet(bx, by, bz, 1), r), col, noE);
		};

	// ---- 空(画面の時だけ。カメラといっしょに動く) ----
	if (!shadowPass)
	{
		Model* sky = arrival ? GetObj<Model>("SF_sky_dusk") : nullptr;
		if (!sky) sky = GetObj<Model>("SF_sky");
		if (sky)
		{
			SetDepthTest(DEPTH_ENABLE_TEST);                 // 奥行きは書かない(いちばん奥)
			drawTex(sky, XMMatrixTranslation(camPos.x, camPos.y, camPos.z), skyLight, skyExtra);
			SetDepthTest(DEPTH_ENABLE_WRITE_TEST);
		}
		drawTex(GetObj<Model>("SF_ground"), XMMatrixIdentity());
		drawTex(GetObj<Model>("SF_road"), XMMatrixIdentity());
		drawTex(GetObj<Model>("SF_path"), XMMatrixIdentity());
		// トンネルの中(暗がり): 山の地面が穴の奥に入り込んで見えないよう、奥行きを無視して上から塗る。
		// このあと坑門の壁を描くので、見えるのは穴の中だけになる
		SetDepthTest(DEPTH_DISABLE);
		drawTex(GetObj<Model>("SF_portal_dark"), XMMatrixIdentity());
		if (arrival)        // 冒頭: トンネルの奥に、警備員の作業灯がぽつんと見える
			drawCol(box, XMMatrixScaling(0.5f, 0.35f, 0.05f) * XMMatrixTranslation(Ending::kPortalX + 0.4f, 2.4f, Ending::kPortalZ - 7.6f), XMFLOAT4(0, 0, 0, 0), XMFLOAT4(1.6f, 1.2f, 0.7f, 0));
		SetDepthTest(DEPTH_ENABLE_WRITE_TEST);
	}
	// ---- 崩れたトンネルの入口 ----
	if (visible(Ending::kPortalX, 3.0f, Ending::kPortalZ, 12.0f))
	{
		drawTex(GetObj<Model>("SF_portal"), XMMatrixIdentity());
		const XMFLOAT4 tape = { 0.95f, 0.78f, 0.05f, 0.3f }, tapeE = { 0.08f, 0.06f, 0.0f, 0 };
		if (arrival)
		{	// 冒頭: 入口はまだ開いている。立入禁止のテープが×に張られている
			const float px = Ending::kPortalX, pz = Ending::kPortalZ + 0.15f, w = Ending::kPortalW * 0.5f;
			drawCol(seg, SpiderRig::SegMatrix(XMVectorSet(px - w, 1.6f, pz, 1), XMVectorSet(px + w, 0.7f, pz, 1), 0.025f), tape, tapeE);
			drawCol(seg, SpiderRig::SegMatrix(XMVectorSet(px - w, 0.75f, pz + 0.03f, 1), XMVectorSet(px + w, 1.55f, pz + 0.03f, 1), 0.025f), tape, tapeE);
			drawCol(seg, SpiderRig::SegMatrix(XMVectorSet(px - w, 1.15f, pz - 0.03f, 1), XMVectorSet(px + w, 1.1f, pz - 0.03f, 1), 0.025f), tape, tapeE);
		}
		else
		{
		// 入口をふさぐがれきの面: 崩れるにつれて上まで埋まる
		const float fill = Ending::Lerp(1.2f, Ending::kPortalH + 0.3f, Ending::Smooth(P.collapse * 1.15f));
		drawTex(GetObj<Model>("SF_rubble"), XMMatrixScaling(1.0f, fill, 1.0f));
		Model* rocks[3] = { GetObj<Model>("SF_rock0"), GetObj<Model>("SF_rock1"), GetObj<Model>("SF_rock2") };
		for (const PileDef& p : kPile)
			drawTex(rocks[p.kind], XMMatrixScaling(p.s, p.s, p.s) * XMMatrixRotationY(p.yaw) * XMMatrixTranslation(Ending::kPortalX + p.dx, 0.0f, Ending::kPortalZ + p.dz));
		for (int i = 0; i < Ending::kFallRocks; ++i)
		{
			if (!Ending::RockVisible(i, t)) continue;
			float x, y, z, s, spin; Ending::FallRock(i, t, x, y, z, s, spin);
			drawTex(rocks[i % 3], XMMatrixTranslation(0, -0.3f, 0) * XMMatrixScaling(s, s, s) * XMMatrixRotationRollPitchYaw(spin * 0.7f, spin + i, spin * 0.4f) * XMMatrixTranslation(x, y, z));
		}
		// 立入禁止のテープの切れ端(入口の前に落ちている)
		drawCol(seg, SpiderRig::SegMatrix(XMVectorSet(Ending::kPortalX - 5.6f, 1.1f, Ending::kPortalZ + 1.0f, 1), XMVectorSet(Ending::kPortalX - 4.4f, 0.05f, Ending::kPortalZ + 2.6f, 1), 0.025f), tape, tapeE);
		drawCol(seg, SpiderRig::SegMatrix(XMVectorSet(Ending::kPortalX + 5.5f, 0.9f, Ending::kPortalZ + 1.2f, 1), XMVectorSet(Ending::kPortalX + 3.2f, 0.04f, Ending::kPortalZ + 3.4f, 1), 0.025f), tape, tapeE);
		}
	}
	// ---- 木 ----
	{
		Model* trunk = GetObj<Model>("SF_trunk"); Model* leaves = GetObj<Model>("SF_leaves"); Model* round = GetObj<Model>("SF_round");
		const XMFLOAT4 cTrunk = { 0.26f, 0.19f, 0.13f, 0.2f }, cCon = { 0.10f, 0.20f, 0.09f, 0.15f }, cRound = { 0.20f, 0.32f, 0.12f, 0.15f };
		for (const TreeDef& tr : kTrees)
		{
			const float dx = tr.x - camPos.x, dz = tr.z - camPos.z;
			if (shadowPass && dx * dx + dz * dz > 70.0f * 70.0f) continue;      // 影は近くの木だけ
			if (!visible(tr.x, tr.y + 3.0f * tr.s, tr.z, 4.0f * tr.s)) continue;
			const XMMATRIX w = XMMatrixScaling(tr.s, tr.s, tr.s) * XMMatrixRotationY(tr.yaw) * XMMatrixTranslation(tr.x, tr.y - 0.1f, tr.z);
			drawCol(trunk, w, cTrunk, noE);
			drawCol(tr.kind == 0 ? leaves : round, w, tr.kind == 0 ? cCon : cRound, noE);
		}
	}
	// ---- 電柱と電線(道路の右) / ガードレール ----
	{
		const XMFLOAT4 cPole = { 0.42f, 0.40f, 0.37f, 0.2f }, cWire = { 0.06f, 0.06f, 0.06f, 0.1f }, cRail = { 0.78f, 0.78f, 0.75f, 0.3f };
		const float px = Ending::kRoadX + 5.4f;
		for (float z = -48.0f; z < 300.0f; z += 32.0f)
		{
			if (!visible(px, 4.5f, z, 6.0f)) continue;
			segAt(px, 0.0f, z, px, 9.0f, z, 0.14f, cPole);
			boxAt(px - 0.2f, 8.3f, z, 1.6f, 0.12f, 0.12f, 0.0f, cPole, noE);
			if (!shadowPass)
				for (int w = 0; w < 2; ++w)
				{
					const float wx = px - 0.85f + w * 1.3f, wy = 8.35f;
					segAt(wx, wy, z, wx, wy - 0.7f, z + 16.0f, 0.012f, cWire);
					segAt(wx, wy - 0.7f, z + 16.0f, wx, wy, z + 32.0f, 0.012f, cWire);
				}
		}
		const float gx = Ending::kRoadX + Ending::kRoadHalfW + 0.9f;
		for (float z = -120.0f; z < 280.0f; z += 4.0f)
		{
			if (!visible(gx, 0.5f, z + 2.0f, 3.0f)) continue;
			boxAt(gx, 0.38f, z, 0.1f, 0.76f, 0.1f, 0.0f, cPole, noE);
			boxAt(gx - 0.06f, 0.62f, z + 2.0f, 0.04f, 0.3f, 4.02f, 0.0f, cRail, noE);
		}
	}
	// ---- 警備員の車(パトカー) ----
	{
		const float cz = P.carZ, cx = Ending::kCarX;
		if (visible(cx, 0.8f, cz, 3.2f))
		{
			const XMMATRIX cw = XMMatrixTranslation(cx, 0.0f, cz);
			// パトカー: 下が黒・上が白 / タクシー: 全体が黄色
			const XMFLOAT4 cLow = arrival ? XMFLOAT4(0.78f, 0.56f, 0.07f, 0.5f) : XMFLOAT4(0.035f, 0.035f, 0.04f, 0.6f);
			const XMFLOAT4 cUp = arrival ? XMFLOAT4(0.80f, 0.60f, 0.10f, 0.4f) : XMFLOAT4(0.86f, 0.87f, 0.88f, 0.4f);
			drawCol(GetObj<Model>("SF_car_lower"), cw, cLow, noE);
			drawCol(GetObj<Model>("SF_car_upper"), cw, cUp, noE);
			if (!shadowPass)
				drawCol(GetObj<Model>("SF_car_glass"), cw, XMFLOAT4(0.03f, 0.04f, 0.05f, 1.0f), XMFLOAT4(0.05f, 0.065f, 0.08f, 0));
			if (!arrival)          // パトカーの白いドア(左右)
				for (int sd = -1; sd <= 1; sd += 2)
					boxAt(cx + sd * 0.885f, 0.66f, cz - 0.05f, 0.02f, 0.5f, 2.2f, 0.0f, XMFLOAT4(0.86f, 0.87f, 0.88f, 0.4f), noE);
			else
			{	// タクシーの後ろの左ドア(自動ドア)。前の端を軸に外へ開く。開いた所は中の暗がり
				const float hx = cx - 0.885f, hz = cz - 0.15f, ang = 1.15f * P.doorL;
				if (P.doorL > 0.01f && !shadowPass) boxAt(cx - 0.86f, 0.95f, cz - 0.7f, 0.02f, 0.75f, 1.05f, 0.0f, XMFLOAT4(0.02f, 0.02f, 0.02f, 0.2f), noE);
				drawCol(box, XMMatrixTranslation(0.0f, 0.0f, -0.5f) * XMMatrixScaling(0.05f, 0.95f, 1.1f) * XMMatrixRotationY(ang) * XMMatrixTranslation(hx - 0.03f, 0.80f, hz),
					cLow, noE);
			}
			// タイヤ
			for (int sd = -1; sd <= 1; sd += 2)
				for (int fb = -1; fb <= 1; fb += 2)
				{
					const float wx = cx + sd * 0.78f, wz = cz + fb * 1.45f;
					drawCol(seg, SpiderRig::SegMatrix(XMVectorSet(wx - 0.12f, 0.33f, wz, 1), XMVectorSet(wx + 0.12f, 0.33f, wz, 1), 0.33f), XMFLOAT4(0.03f, 0.03f, 0.03f, 0.3f), noE);
					if (!shadowPass)              // ホイール(銀)
						drawCol(seg, SpiderRig::SegMatrix(XMVectorSet(wx + sd * 0.12f, 0.33f, wz, 1), XMVectorSet(wx + sd * 0.125f, 0.33f, wz, 1), 0.2f),
							XMFLOAT4(0.55f, 0.55f, 0.57f, 0.5f), noE);
				}
			if (arrival)
			{	// タクシーの屋根の行灯(あんどん)
				boxAt(cx, 1.52f, cz - 0.1f, 0.5f, 0.16f, 0.16f, 0.0f, XMFLOAT4(0.9f, 0.85f, 0.7f, 0.3f), XMFLOAT4(0.9f, 0.72f, 0.38f, 0));
				const float hl = 1.4f;
				for (int sd = -1; sd <= 1; sd += 2)
				{
					boxAt(cx + sd * 0.62f, 0.72f, cz + 2.37f, 0.3f, 0.1f, 0.03f, 0.0f, XMFLOAT4(0.9f, 0.9f, 0.85f, 0.3f), XMFLOAT4(hl, hl, hl * 0.85f, 0));
					const float brake = (t < Ending::kArrLeave) ? 1.0f : 0.5f;    // 止まるまでブレーキランプ
					boxAt(cx + sd * 0.66f, 0.78f, cz - 2.36f, 0.28f, 0.1f, 0.03f, 0.0f, XMFLOAT4(0.5f, 0.02f, 0.02f, 0.3f), XMFLOAT4(1.2f * brake, 0.04f, 0.02f, 0));
				}
			}
			else
			{
			// 屋根の赤色灯(左右が交互に光る)
			const float ph = std::fmod(t * 2.6f, 1.0f);
			const float l1 = ph < 0.5f ? 1.0f : 0.15f, l2 = ph < 0.5f ? 0.15f : 1.0f;
			boxAt(cx, 1.47f, cz - 0.15f, 1.05f, 0.06f, 0.26f, 0.0f, XMFLOAT4(0.1f, 0.1f, 0.1f, 0.3f), noE);
			boxAt(cx - 0.3f, 1.56f, cz - 0.15f, 0.42f, 0.12f, 0.24f, 0.0f, XMFLOAT4(0.5f, 0.05f, 0.04f, 0.5f), XMFLOAT4(1.4f * l1, 0.08f * l1, 0.05f * l1, 0));
			boxAt(cx + 0.3f, 1.56f, cz - 0.15f, 0.42f, 0.12f, 0.24f, 0.0f, XMFLOAT4(0.5f, 0.05f, 0.04f, 0.5f), XMFLOAT4(1.4f * l2, 0.08f * l2, 0.05f * l2, 0));
			// ライト
			for (int sd = -1; sd <= 1; sd += 2)
			{
				boxAt(cx + sd * 0.62f, 0.72f, cz + 2.37f, 0.3f, 0.1f, 0.03f, 0.0f, XMFLOAT4(0.9f, 0.9f, 0.85f, 0.3f), XMFLOAT4(0.7f, 0.7f, 0.65f, 0));
				boxAt(cx + sd * 0.66f, 0.78f, cz - 2.36f, 0.28f, 0.1f, 0.03f, 0.0f, XMFLOAT4(0.5f, 0.02f, 0.02f, 0.3f), XMFLOAT4(0.6f, 0.02f, 0.01f, 0));
			}
			}
		}
	}
	// ---- 人 ----
	Model* guard = GetObj<Model>("Guard");
	Model* hero = GetObj<Model>("Hero");
	if (!hero) hero = guard;                         // 主人公のモデル(hero)が無ければ警官の姿を借りる
	if (P.guardShow && visible(P.guardX, 0.9f, P.guardZ, 1.2f))
		drawSkin(guard, P.guardWalk ? "Walk" : (P.guardTalk ? "Talk" : "Idle"), t, P.guardX, P.guardZ, P.guardYaw);
	if (P.heroShow && visible(P.heroX, 0.9f, P.heroZ, 1.2f))
		drawSkin(hero, P.heroWalk ? "Walk" : ((arrival && P.guardTalk) ? "Talk" : "Idle"), t, P.heroX, P.heroZ, P.heroYaw);
	else if (P.firstPerson && m_pass == 2)
	{	// 自分の目線の場面: 体は画面に出さず、地面に落ちる影だけ
		const float yaw = std::atan2(P.lookX - P.camX, P.lookZ - P.camZ);
		drawSkin(hero, "Idle", t, P.camX - std::sin(yaw) * 0.15f, P.camZ - std::cos(yaw) * 0.15f, yaw);
	}
}

// 太陽から見た影の深度マップの範囲(平行投影)。画面に映る辺りを中心に
void SceneVisual::CalcSunShadow()
{
	using namespace DirectX;
	const GameData& G = Game();
	const bool arrival = (G.state == GameState::Cinematic && G.cine.type == 6);
	const Ending::Pose P = arrival ? Ending::ArrivalAt(G.cine.t) : Ending::At(G.stateTimer);
	XMFLOAT3 sd; Ending::SunDir(arrival, sd.x, sd.y, sd.z);
	const XMVECTOR sunV = XMVectorSet(sd.x, sd.y, sd.z, 0);
	// 視線の先 18m あたりを中心に(遠くの影は要らない)
	XMVECTOR c = XMVectorSet(P.camX, 0.0f, P.camZ, 1.0f);
	XMVECTOR f = XMVectorSet(P.lookX - P.camX, 0.0f, P.lookZ - P.camZ, 0.0f);
	if (XMVectorGetX(XMVector3LengthSq(f)) > 1e-4f) c = XMVectorAdd(c, XMVectorScale(XMVector3Normalize(f), 14.0f));
	const XMVECTOR eye = XMVectorAdd(c, XMVectorScale(sunV, arrival ? 200.0f : 120.0f));
	const XMMATRIX v = XMMatrixLookAtLH(eye, c, XMVectorSet(0, 1, 0, 0));
	const XMMATRIX pr = XMMatrixOrthographicLH(m_endShadowSize, m_endShadowSize, 1.0f, 400.0f);
	XMStoreFloat4x4(&m_lampView, v); XMStoreFloat4x4(&m_lampProj, pr);
	XMStoreFloat4x4(&m_lampVP, XMMatrixTranspose(v * pr));
}
