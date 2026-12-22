#include "SceneVisual.h"
#include "Model.h"
#include "CameraBase.h"
#include "LightBase.h"
#include "Input.h"
#include "Sprite.h"
#include "imgui/imgui.h"
#include "LevelLayout.h"
#include "GameUI.h"
#include "EnemyRig.h"
#include "SpiderModels.h"
#include "SpiderRig.h"
#include "DirectX.h"

static float g_dt = 1.0f / 60.0f;

// ---- 灯りを選ぶ: プレイヤーに近い4つ(0番は影を落とす)。火は壁の向こうなら選ばない ----
//   DrawWorld(照らす)と Draw(影の深度マップ)で同じ結果になるよう、ここだけで選ぶ
struct LampPick { int idx[4]; DirectX::XMFLOAT3 pos[4]; float mul[4]; };
static LampPick PickLamps(const LevelData& L, const GameData& G, float time)
{
	LampPick P; float bd[4];
	for (int k = 0; k < 4; ++k) { P.idx[k] = -1; bd[k] = 1e9f; P.mul[k] = 0.0f; P.pos[k] = { 0, 0, 0 }; }
	for (int i = 0; i < (int)L.lamps.size(); ++i)
	{
		const Lamp& lp = L.lamps[i];
		const float dd = (lp.x - G.p.x) * (lp.x - G.p.x) + (lp.z - G.p.z) * (lp.z - G.p.z);
		if (lp.kind == 1 && (dd > lp.range * lp.range * 1.6f || (dd > 2.5f * 2.5f && !StealthImpl::HasLOS(G.p.x, G.p.z, lp.x, lp.z)))) continue;   // 見えない火は使わない
		for (int k = 0; k < 4; ++k) if (dd < bd[k])
		{
			for (int m = 3; m > k; --m) { bd[m] = bd[m - 1]; P.idx[m] = P.idx[m - 1]; }
			bd[k] = dd; P.idx[k] = i; break;
		}
	}
	for (int k = 0; k < 4; ++k)
	{
		if (P.idx[k] < 0) continue;
		const Lamp& lp = L.lamps[P.idx[k]];
		float f = 1.0f, dx = 0, dy = 0, dz = 0;
		if (lp.kind == 1) FireFlicker(time, lp.phase, f, dx, dy, dz);     // 火: ゆらいで、炎の位置も少し動く(影がゆらめく)
		else if (lp.flicker)                                             // 壊れかけの灯り: ときどき一瞬消える
		{
			f = 0.82f + 0.18f * sinf(time * 23.0f + P.idx[k] * 7.0f) * sinf(time * 9.0f + P.idx[k]);
			if (sinf(time * 1.3f + P.idx[k] * 2.1f) > 0.995f) f *= 0.4f;
		}
		P.mul[k] = f; P.pos[k] = { lp.x + dx, lp.y + dy, lp.z + dz };
	}
	return P;
}

void SceneVisual::Init()
{
	m_time = 0.0f;

	// シェーダーの読み込み
	struct ShaderDef { const char* name; bool vertex; const char* file; };
	static const ShaderDef defs[] = {
		{ "VS_Level",     true,  "Assets/Shader/VS_Level.cso" },
		{ "PS_TexLit",    false, "Assets/Shader/PS_TexLit.cso" },
		{ "VS_SkinLit",   true,  "Assets/Shader/VS_SkinLit.cso" },
		{ "VS_SkinGrow",  true,  "Assets/Shader/VS_SkinGrow.cso" },     // 吊るされた頭蓋骨: 脚を引っ込める
		{ "PS_SewerWater", false, "Assets/Shader/PS_SewerWater.cso" },
		{ "PS_Spider",    false, "Assets/Shader/PS_Spider.cso" },
		{ "PS_Web",       false, "Assets/Shader/PS_Web.cso" },
	};
	for (const ShaderDef& d : defs)
	{
		Shader* s = d.vertex ? static_cast<Shader*>(CreateObj<VertexShader>(d.name)) : static_cast<Shader*>(CreateObj<PixelShader>(d.name));
		if (FAILED(s->Load(d.file))) MessageBox(NULL, d.file, "Shader Error", MB_OK);
	}
	SpiderModels::GrowVS() = GetObj<Shader>("VS_SkinGrow");
	// ジオメトリシェーダーを使う処理(無ければ今まで通りの描き方になる)
	struct Opt { const char* name; int kind; const char* file; };       // kind 0 = VS, 1 = GS, 2 = PS
	const Opt opts[] = {
		{ "VS_WebGS", 0, "Assets/Shader/VS_WebGS.cso" }, { "GS_Web", 1, "Assets/Shader/GS_Web.cso" }, { "PS_WebGS", 2, "Assets/Shader/PS_WebGS.cso" },
		{ "VS_Dust", 0, "Assets/Shader/VS_Dust.cso" },   { "GS_Dust", 1, "Assets/Shader/GS_Dust.cso" }, { "PS_Dust", 2, "Assets/Shader/PS_Dust.cso" },
	};
	for (const Opt& o : opts)
	{
		if (!SpiderModels::FileExists(o.file)) continue;
		Shader* sh = (o.kind == 0) ? (Shader*)CreateObj<VertexShader>(o.name) : (o.kind == 1) ? (Shader*)CreateObj<GeometryShader>(o.name) : (Shader*)CreateObj<PixelShader>(o.name);
		sh->Load(o.file);
	}
	// 人影用(無ければ影を出さないだけ)
	if (SpiderModels::FileExists("Assets/Shader/PS_Shadow.cso"))     CreateObj<PixelShader>("PS_Shadow")->Load("Assets/Shader/PS_Shadow.cso");
}
void SceneVisual::Uninit()
{
}
void SceneVisual::Update(float tick)
{
	m_time += tick;
	g_dt = tick;
}

void SceneVisual::DrawWorld()
{
	using namespace DirectX;
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	LightBase* pLight = GetObj<LightBase>("Light");
	Shader* pVS = GetObj<Shader>("VS_Level");
	Shader* pPS = GetObj<Shader>("PS_TexLit");
	if (!pCamera || !pLight || !pVS || !pPS) return;

	LevelData& L = Level();
	GameData& G = Game();
	const XMFLOAT3 cam = pCamera->GetPos();
	const XMFLOAT3 look = pCamera->GetLook();
	const XMFLOAT3 lightDir = pLight->GetDirection();
	const XMFLOAT4 d = pLight->GetDiffuse();
	const XMFLOAT4 a = pLight->GetAmbient();

	XMFLOAT4X4 mat[3];
	mat[1] = pCamera->GetView();
	mat[2] = pCamera->GetProj();
	if (m_pass) { mat[1] = m_passView; mat[2] = m_passProj; }     // 影の深度マップ: 光から見た向きで描く
	else GameUI::SetCam(pCamera->GetView(false), pCamera->GetProj(false));
	// ---- 視錐台カリング(CPU): 画面(または光)の外にあるものは、GPU へ送る前に捨てる ----
	XMFLOAT4 frustum[6];
	{
		const XMMATRIX VP = XMMatrixTranspose(XMLoadFloat4x4(&mat[1])) * XMMatrixTranspose(XMLoadFloat4x4(&mat[2]));
		XMFLOAT4X4 m; XMStoreFloat4x4(&m, VP);
		auto col = [&](int c) { return XMVectorSet(m.m[0][c], m.m[1][c], m.m[2][c], m.m[3][c]); };
		const XMVECTOR c0 = col(0), c1 = col(1), c2 = col(2), c3 = col(3);
		const XMVECTOR pl[6] = { c3 + c0, c3 - c0, c3 + c1, c3 - c1, c2, c3 - c2 };   // 左 右 下 上 手前 奥
		for (int i = 0; i < 6; ++i) XMStoreFloat4(&frustum[i], XMPlaneNormalize(pl[i]));
	}
	auto sphereVisible = [&](const XMFLOAT3& c, float r)
		{
			if (!m_culling) return true;
			for (int i = 0; i < 6; ++i)
				if (frustum[i].x * c.x + frustum[i].y * c.y + frustum[i].z * c.z + frustum[i].w < -r) return false;
			return true;
		};
	auto modelVisible = [&](Model* m, const XMMATRIX& world)
		{
			XMFLOAT3 c; float r;
			if (!m_culling || !m->GetBounds(c, r)) return true;
			const float sb = m->GetScaleBase();
			XMFLOAT3 wc; XMStoreFloat3(&wc, XMVector3TransformCoord(XMVectorSet(c.x * sb, c.y * sb, c.z * sb, 1.0f), world));
			const float sx = XMVectorGetX(XMVector3Length(world.r[0])), sy = XMVectorGetX(XMVector3Length(world.r[1])), sz = XMVectorGetX(XMVector3Length(world.r[2]));
			const bool vis = sphereVisible(wc, r * sb * (std::max)(sx, (std::max)(sy, sz)));
			if (!vis) ++m_culledCount;
			return vis;
		};

	// ---- エンディング: 地上の景色だけを描く(SceneVisualEnding.cpp) ----
	if (G.state == GameState::GameClear || (G.state == GameState::Cinematic && G.cine.type == 6)) { DrawEndingWorld(mat, frustum); return; }   // 冒頭のタクシーも地上

	// 全体のちらつき
	const float flick = 1.0f - L.flicker * (0.5f + 0.5f * sinf(m_time * 37.0f) * sinf(m_time * 13.0f + 1.0f));

	// ---- 懐中電灯(カメラ位置から視線方向へ。上下どちらを向いてもその方向へ向く) ----
	// 視線方向: カメラに設定された「位置→注視点」から取る(視点の向きと必ず一致する。どちらを向いても同じ)
	XMFLOAT3 fwd;
	XMStoreFloat3(&fwd, XMVector3Normalize(XMVectorSet(look.x - cam.x, look.y - cam.y, look.z - cam.z, 0.0f)));
	const bool playing = (G.state == GameState::Playing || G.state == GameState::Devoured || G.state == GameState::Cinematic);
	const float on = (G.p.flashlight && (G.state == GameState::Playing || G.state == GameState::Cinematic)) ? 1.0f : 0.0f;
	const float fl = on * (1.0f - 0.03f * (0.5f + 0.5f * sinf(m_time * 29.0f) * sinf(m_time * 7.0f)));
	// バイオハザード風: ライトは右手・腰のあたりから出て、画面中央の先(m_flashAimDist 先)を向く
	XMFLOAT3 fpos, fdir;
	CalcFlash(cam, look, fpos, fdir);
	XMFLOAT4 flash[] = {
		{ fpos.x, fpos.y, fpos.z, m_flashRange },
		{ fdir.x, fdir.y, fdir.z, cosf(XMConvertToRadians(m_flashOuter)) },
		{ m_flashPower * fl, m_flashPower * 0.92f * fl, m_flashPower * 0.75f * fl, cosf(XMConvertToRadians(m_flashInner)) }
	};

	// ---- 共通のライティング追加分(b2): 近接光 / 非常灯スポット(近い4つ) / リムライト / 明るさ ----
	XMFLOAT4 extra[20] = {};
	extra[0] = { cam.x, cam.y, cam.z, 0.0f };
	extra[1] = { G.brightness, m_closeRadius, m_closeInt * (playing ? 1.0f : 0.0f), m_rimStr };
	extra[2] = { 0.20f, 0.30f, 0.48f, 0.0f };
	memcpy(&extra[11], &m_flashVP, sizeof(XMFLOAT4X4));          // 影: 懐中電灯 / 非常灯から見た View*Proj(転置済み)
	memcpy(&extra[15], &m_lampVP, sizeof(XMFLOAT4X4));
	extra[19] = { m_flashShadowOn ? 1.0f : 0.0f, m_lampShadowOn ? 1.0f : 0.0f, 1.0f / (float)kShadowSize, m_shadowBias };
	FireTime() = m_time;
	const LampPick lampPick = PickLamps(L, G, m_time);
	for (int k = 0; k < 4; ++k)
	{
		if (lampPick.idx[k] < 0) { extra[3 + k] = { 0, 0, 0, 1.0f }; extra[7 + k] = { 0, 0, 0, 1.0f }; continue; }
		const Lamp& lp = L.lamps[lampPick.idx[k]];
		const float f = lampPick.mul[k];
		const XMFLOAT3& q = lampPick.pos[k];
		extra[3 + k] = { q.x, q.y, q.z, lp.kind == 1 ? lp.range : lp.range * m_lampRangeMul };
		if (lp.kind == 1)    // 火: 全方向(円すいなし)。ゆらぎで少し赤くなる
			extra[7 + k] = { lp.r * m_firePower * f, lp.g * m_firePower * f * (0.92f + 0.08f * f), lp.b * m_firePower * f * f, -2.0f };
		else
			extra[7 + k] = { lp.r * m_lampPower * f, lp.g * m_lampPower * f, lp.b * m_lampPower * f, cosf(XMConvertToRadians(m_lampAngle)) };
	}

	auto lightFor = [&](float lit, XMFLOAT4* out) {
		lit = 0.40f + 0.60f * lit;      // 暗い部品でも真っ黒にならない下限
		out[0] = { d.x * m_diffuseMul * lit, d.y * m_diffuseMul * lit, d.z * m_diffuseMul * lit, d.w };
		out[1] = { a.x * m_ambientMul * lit, a.y * m_ambientMul * lit, a.z * m_ambientMul * lit, a.w };
		out[2] = { lightDir.x, lightDir.y, lightDir.z, 0.0f };
	};

	auto drawModel = [&](Model* m, const XMMATRIX& world, float lit)
		{
			if (!modelVisible(m, world)) return;
			XMFLOAT4 light[3]; lightFor(lit, light);
			XMStoreFloat4x4(&mat[0], XMMatrixTranspose(world));
			mat[0] = mat[0] * m->GetScaleBaseMatrix();
			pVS->WriteBuffer(0, mat);
			pVS->WriteBuffer(1, light);
			pPS->WriteBuffer(0, light);
			pPS->WriteBuffer(1, flash);
			pPS->WriteBuffer(2, extra);
			m->SetVertexShader(pVS);
			m->SetPixelShader(pPS);
			m->Draw();
		};

	// ---- レベルの部品 ----
	const auto isWater = [](const std::string& n) { return n.compare(0, 6, "water_") == 0; };
	for (const LevelPiece& p : L.pieces)
	{
		if (isWater(p.model)) continue;           // 水は不透明のものを描いたあとに描く
		Model* m = GetObj<Model>(("L_" + p.model).c_str());
		if (!m) continue;
		drawModel(m, XMMatrixRotationY(XMConvertToRadians(p.yawDeg)) * XMMatrixTranslation(p.x, p.y, p.z),
			p.lum * flick * L.ambientLevel);
	}

	// ---- クモ(頭蓋骨スパイダー): 手続き型の脚で歩く。壁・天井にも上る ----
	Shader* pSpider = GetObj<Shader>("PS_Spider");
	SpiderRig::Parts parts;
	parts.skull = GetObj<Model>("SP_skull"); parts.sock = GetObj<Model>("SP_sock"); parts.eye = GetObj<Model>("SP_eye");
	parts.abd = GetObj<Model>("SP_abd"); parts.seg = GetObj<Model>("SP_seg"); parts.joint = GetObj<Model>("SP_joint");
	const bool partsOk = pSpider && parts.skull && parts.sock && parts.eye && parts.abd && parts.seg && parts.joint;
	XMFLOAT4 spLight[3]; lightFor(0.8f * flick, spLight);
	SpiderRig::DrawPart drawPart = [&](Model* m, const XMMATRIX& world, const XMFLOAT4& col, const XMFLOAT4& emi)
		{
			if (m_pass && (emi.x + emi.y + emi.z) > 0.05f) return;    // 光る目などは影を作らない(深度マップの描画を減らす)
			if (!modelVisible(m, world)) return;
			XMFLOAT4 part[2] = { col, { emi.x, emi.y, emi.z, 0.0f } };
			XMStoreFloat4x4(&mat[0], XMMatrixTranspose(world));
			mat[0] = mat[0] * m->GetScaleBaseMatrix();
			pVS->WriteBuffer(0, mat);
			pVS->WriteBuffer(1, spLight);
			pSpider->WriteBuffer(0, spLight);
			pSpider->WriteBuffer(1, flash);
			pSpider->WriteBuffer(2, extra);
			pSpider->WriteBuffer(3, part);
			m->SetVertexShader(pVS);
			m->SetPixelShader(pSpider);
			m->Draw(-1);
		};
	// FBXモデル(頭蓋骨クモ / 地下施設の牙のクモ)があればそれで描く。無ければ手続き型
	Shader* vsSkinSp = GetObj<Shader>("VS_SkinLit");
	XMFLOAT4 kindLight[SpiderModels::KCount][3];
	for (int k = 0; k < SpiderModels::KCount; ++k) lightFor(SpiderModels::P().k[k].lit * flick, kindLight[k]);
	auto drawOne = [&](const EnemyData& e)
		{
			const int kind = SpiderModels::KindFor(L, e);
			if (vsSkinSp && SpiderModels::Has(kind))
				SpiderModels::DrawSpider(kind, vsSkinSp, pPS, mat[1], mat[2], kindLight[kind], flash, extra, e, m_time, parts, drawPart, partsOk);
			else if (partsOk)
				SpiderRig::DrawSpider(parts, drawPart, e, m_time);
		};
	for (const EnemyData& e : G.enemies)
		if (e.active) drawOne(e);
	if (G.cineSpider.active) drawOne(G.cineSpider);
	for (const EnemyData& e : G.cineSwarm) if (e.active) drawOne(e);   // ボス登場ムービーの群れ     // 冒頭ムービーで通り過ぎるクモ

	// ---- 飾り: 頭蓋骨・骨・卵・まゆ(クモの巣の主のすみか) ----
	if (partsOk && !L.props.empty())
	{
		Model* mEgg = GetObj<Model>("SP_egg"); Model* mCoc = GetObj<Model>("SP_cocoon");
		const XMFLOAT4 cBone = { 0.62f, 0.58f, 0.48f, 0.55f }, noEmi = { 0, 0, 0, 0 };
		const XMFLOAT4 cEgg = { 0.55f, 0.50f, 0.42f, 0.9f }, eEgg = { 0.07f, 0.02f, 0.012f, 0 };
		const XMFLOAT4 cCoc = { 0.46f, 0.47f, 0.50f, 0.8f }, eCoc = { 0.012f, 0.012f, 0.015f, 0 };
		const XMFLOAT4 cThread = { 0.8f, 0.82f, 0.86f, 0.3f };
		const float pcx = G.p.x, pcz = G.p.z;
		for (const PropDef& pr : L.props)
		{
			const float ddx = pr.x - pcx, ddz = pr.z - pcz;
			if (ddx * ddx + ddz * ddz > 38.0f * 38.0f) continue;          // 遠い飾りは描かない
			const float sc = pr.scale;
			if (pr.type == 0 && parts.skull)
				drawPart(parts.skull, XMMatrixScaling(sc, sc, sc) * XMMatrixRotationRollPitchYaw(pr.tilt, pr.yaw, pr.tilt * 0.6f) * XMMatrixTranslation(pr.x, pr.y + 0.19f * sc, pr.z), cBone, noEmi);
			else if (pr.type == 1 && parts.seg)
				drawPart(parts.seg, XMMatrixTranslation(0, 0, -0.5f) * XMMatrixScaling(0.05f, 0.05f, 0.7f * sc) * XMMatrixRotationY(pr.yaw) * XMMatrixTranslation(pr.x, pr.y + 0.025f, pr.z), cBone, noEmi);
			else if (pr.type == 2 && mEgg)
			{	// 頭蓋骨模様の卵(眼窩・鼻・歯・ひびの黒い模様。眼窩の奥がかすかに赤い)
				const XMMATRIX em = XMMatrixScaling(sc, sc, sc) * XMMatrixRotationRollPitchYaw(pr.tilt, pr.yaw, pr.tilt * 0.7f) * XMMatrixTranslation(pr.x, pr.y, pr.z);
				if (Model* mTex = GetObj<Model>("SP_eggskull"))
					drawModel(mTex, em, 0.95f * flick * L.ambientLevel);   // 頭蓋骨クモ(skull_spider.fbx)をそのまま焼き付けたテクスチャの卵
				else
				{
				drawPart(mEgg, em, cEgg, eEgg);
				if (Model* mFace = GetObj<Model>("SP_eggface"))
				{
					const float pulse = 0.5f + 0.5f * std::sin(m_time * 1.3f + pr.x * 3.1f + pr.z);
					drawPart(mFace, em, XMFLOAT4(0.07f, 0.045f, 0.035f, 0.2f), XMFLOAT4(0.05f + 0.05f * pulse, 0.004f, 0.002f, 0));
				}
				}
			}
			else if (pr.type == 3 && mCoc)
			{
				// 糸でぐるぐる巻きにされた人(高さ 1.76m * sc)。半分は足から逆さに、半分は首から吊られている。ゆっくり回る
				const float top = pr.y - 0.45f - (std::max)(0.0f, pr.y - 4.3f) * 0.8f;   // pr.y は天井の高さ。高い天井では長い糸で下がる
				const bool headDown = (((int)(pr.x * 7.0f + pr.z * 3.0f)) & 1) == 0;
				const float sway = 0.25f * std::sin(m_time * 0.35f + pr.x + pr.z * 0.7f);
				const float hs = (std::min)(sc, 1.0f) * 1.0f;
				XMMATRIX cm = XMMatrixScaling(hs, hs, hs);
				if (headDown) cm = cm * XMMatrixRotationX(XM_PI) * XMMatrixRotationRollPitchYaw(pr.tilt * 0.3f, pr.yaw + sway, 0.0f) * XMMatrixTranslation(pr.x, top, pr.z);
				else          cm = cm * XMMatrixTranslation(0.0f, -1.70f * hs, 0.0f) * XMMatrixRotationRollPitchYaw(pr.tilt * 0.3f, pr.yaw + sway, 0.0f) * XMMatrixTranslation(pr.x, top, pr.z);
				drawPart(mCoc, cm, cCoc, eCoc);
				if (parts.seg)
					drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(pr.x, pr.y, pr.z, 1), XMVectorSet(pr.x, top, pr.z, 1), 0.012f), cThread, XMFLOAT4(0.1f, 0.1f, 0.12f, 0));
			}
			else if (pr.type >= 4 && pr.type <= 8)        // 責任者の家の家具(単色)
			{
				static const char* names[5] = { "SP_bed", "SP_shelf", "SP_chair", "SP_papers", "SP_cabinet" };
				static const XMFLOAT4 cols[5] = { { 0.40f, 0.36f, 0.32f, 0.5f }, { 0.24f, 0.16f, 0.10f, 0.4f }, { 0.26f, 0.17f, 0.11f, 0.4f },
				                                  { 0.78f, 0.74f, 0.64f, 0.3f }, { 0.22f, 0.15f, 0.10f, 0.4f } };
				Model* fm = GetObj<Model>(names[pr.type - 4]);
				if (fm) drawPart(fm, XMMatrixScaling(sc, sc, sc) * XMMatrixRotationY(pr.yaw) * XMMatrixTranslation(pr.x, pr.y, pr.z), cols[pr.type - 4], noEmi);
			}
		}
	}

	// ---- メモ: 小部屋の机の上の紙。まだ読んでいない紙はうっすら光る ----
	if (partsOk && !L.notes.empty())
	{
		Model* mNote = GetObj<Model>("SP_note"); Model* mDesk = GetObj<Model>("SP_desk");
		for (const NoteDef& n : L.notes)
		{
			const bool read = (G.notesRead & (1u << n.id)) != 0;
			if (mDesk)
				drawPart(mDesk, XMMatrixRotationY(n.yaw) * XMMatrixTranslation(n.x, 0.0f, n.z), XMFLOAT4(0.22f, 0.15f, 0.10f, 0.5f), XMFLOAT4(0, 0, 0, 0));
			if (mNote)
			{
				const float glow = read ? 0.05f : 0.25f + 0.15f * std::sin(m_time * 2.5f + n.id);
				drawPart(mNote, XMMatrixRotationY(n.yaw + 0.3f) * XMMatrixTranslation(n.x + 0.08f, n.y, n.z),
					XMFLOAT4(0.85f, 0.82f, 0.72f, 0.3f), XMFLOAT4(glow, glow * 0.95f, glow * 0.8f, 0));
			}
		}
	}
	// ---- 人影: 足元にくっきりした丸い影(プレイヤー・警備員) ----
	// 足元の床の上面の高さ(トンネルの床板 floor_ceiling_02 は厚さ0.2mで、上面が y=+0.1 にある)
	auto floorTopAt = [&](float x, float z)
		{
			float top = 0.0f;
			for (const LevelPiece& p : L.pieces)
			{
				if (p.model != "floor_ceiling_02" || p.y > 1.0f) continue;     // 天井は除く
				const float th = XMConvertToRadians(p.yawDeg), c = cosf(th), sn = sinf(th);
				const float dx = x - p.x, dz = z - p.z;
				const float lx = dx * c - dz * sn, lz = dx * sn + dz * c;
				if (lx > -0.05f && lx < 4.05f && lz > -2.05f && lz < 2.05f) top = (std::max)(top, p.y + 0.1f);
			}
			return top;
		};
	// ---- 隠れ場所の火: ろうそく / ランタン(灯りの深度マップには入れない。自分の光をさえぎってしまうので) ----
	if (m_pass != 2 && !L.fires.empty())
	{
		Model* wax = GetObj<Model>("FP_candle_wax"); Model* dish = GetObj<Model>("FP_candle_dish"); Model* wick = GetObj<Model>("FP_candle_wick");
		Model* flame = GetObj<Model>("FP_flame"); Model* frame = GetObj<Model>("FP_lantern_frame"); Model* glass = GetObj<Model>("FP_lantern_glass");
		const XMFLOAT4 noE = { 0, 0, 0, 0 };
		for (const FireDef& f : L.fires)
		{
			if (!sphereVisible(XMFLOAT3(f.x, f.y + 0.2f, f.z), 0.5f)) continue;
			float b, dx, dy, dz; FireFlicker(m_time, f.phase, b, dx, dy, dz);
			const XMMATRIX base = XMMatrixRotationY(f.phase) * XMMatrixTranslation(f.x, f.y, f.z);
			// 炎: 少し傾いてゆれる。明るいほど背が高い
			auto drawFlame = [&](float lx, float ly, float lz, float h, float w)
				{
					if (!flame) return;
					const XMMATRIX fm = XMMatrixScaling(w, h * (0.85f + 0.3f * b), w) * XMMatrixRotationRollPitchYaw(dz * 9.0f, 0.0f, -dx * 9.0f) * XMMatrixTranslation(lx, ly, lz) * base;
					drawPart(flame, fm, XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f), XMFLOAT4(2.4f * b, 1.25f * b, 0.42f * b, 0));
					drawPart(flame, XMMatrixScaling(0.45f, 0.55f, 0.45f) * fm, XMFLOAT4(0, 0, 0, 0), XMFLOAT4(2.6f, 2.3f * b, 1.4f * b, 0));   // 芯のそばの白い所
				};
			if (f.kind == 0)
			{	// ろうそく3本(背の高さちがい)と受け皿
				if (dish) drawPart(dish, base, XMFLOAT4(0.30f, 0.25f, 0.20f, 0.5f), noE);
				if (wax) drawPart(wax, base, XMFLOAT4(0.82f, 0.78f, 0.66f, 0.3f), XMFLOAT4(0.22f * b, 0.12f * b, 0.04f * b, 0));   // 火に透けるろう
				if (wick) drawPart(wick, base, XMFLOAT4(0.03f, 0.03f, 0.03f, 0.2f), noE);
				drawFlame(0.0f, 0.168f, 0.0f, 0.055f, 0.035f);
				drawFlame(0.055f, 0.118f, 0.035f, 0.045f, 0.03f);
				drawFlame(-0.045f, 0.088f, 0.045f, 0.04f, 0.028f);
			}
			else
			{	// ランタン: 黒い金具 + 中から光るほや(ガラス)
				if (frame) drawPart(frame, base, XMFLOAT4(0.07f, 0.06f, 0.05f, 0.6f), noE);
				drawFlame(0.0f, 0.125f, 0.0f, 0.065f, 0.04f);
				if (glass) drawPart(glass, base, XMFLOAT4(0.02f, 0.015f, 0.01f, 0.9f), XMFLOAT4(0.55f * b, 0.30f * b, 0.10f * b, 0));
			}
		}
	}
	auto drawBlobShadow = [&](float fx, float fz, float radius, float dark)
		{
			Model* disc = GetObj<Model>("SP_shadowdisc");
			Shader* vsL = GetObj<Shader>("VS_Level");
			Shader* psSh = GetObj<Shader>("PS_Shadow");
			if (m_pass || !disc || !vsL || !psSh || dark <= 0.0f) return;
			const float y = floorTopAt(fx, fz) + 0.012f;          // 床板の上面のすぐ上
			XMFLOAT4X4 dm[3]; dm[1] = mat[1]; dm[2] = mat[2];
			XMStoreFloat4x4(&dm[0], XMMatrixTranspose(XMMatrixScaling(radius, 1.0f, radius) * XMMatrixTranslation(fx, y, fz)));
			const XMFLOAT4 sc[2] = { { 0.0f, 0.0f, 0.0f, (std::min)(dark, 0.95f) }, { fx, fz, radius, m_shadowSoft } };
			vsL->WriteBuffer(0, dm);
			psSh->WriteBuffer(0, (void*)sc);
			SetDepthTest(DEPTH_ENABLE_TEST);       // 奥行きは調べるが書き込まない(床の上に重ねるだけ)
			SetBlendMode(BLEND_ALPHA);
			disc->SetVertexShader(vsL); disc->SetPixelShader(psSh);
			disc->Draw();
			SetBlendMode(BLEND_NONE);
			SetDepthTest(DEPTH_ENABLE_WRITE_TEST);
		};
	// ---- プロローグ: 立入禁止テープ(トンネルの入口) と 警備員 ----
	if (partsOk && L.hasPrologue)
	{
		const XMFLOAT4 tc = { 0.95f, 0.78f, 0.05f, 0.6f }, te = { 0.30f, 0.22f, 0.0f, 0 };
		const float tz = L.tapeZ;
		drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(-1.55f, 1.10f, tz, 1), XMVectorSet(1.55f, 0.95f, tz + 0.05f, 1), 0.03f), tc, te);
		drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(-1.50f, 1.65f, tz - 0.03f, 1), XMVectorSet(1.50f, 0.55f, tz - 0.03f, 1), 0.03f), tc, te);
		drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(-1.50f, 0.55f, tz + 0.03f, 1), XMVectorSet(1.50f, 1.60f, tz + 0.03f, 1), 0.03f), tc, te);
	}
	if (G.state == GameState::Cinematic && G.cine.type == 4)
	{
		Model* guard = GetObj<Model>("Guard");
		Shader* vsSkinG = GetObj<Shader>("VS_SkinLit");
		if (guard && vsSkinG && pPS)
		{
			static float gClock = 0.0f; if (!m_pass) gClock += 1.0f / 60.0f;
			guard->UpdateAnimation(G.guardWalk ? "Walk" : ((G.cine.type == 4 && G.cine.phase == 1) ? "Talk" : "Idle"), (int)(gClock * 30.0f));   // 話している間は手ぶり
			XMFLOAT4X4 gm[3]; gm[1] = mat[1]; gm[2] = mat[2];
			XMStoreFloat4x4(&gm[0], XMMatrixTranspose(XMMatrixRotationY(G.guardYaw) * XMMatrixTranslation(G.guardX, 0.0f, G.guardZ)));
			gm[0] = gm[0] * guard->GetScaleBaseMatrix();
			XMFLOAT4 gl[3]; lightFor(1.0f, gl);
			vsSkinG->WriteBuffer(0, gm);
			pPS->WriteBuffer(0, gl); pPS->WriteBuffer(1, flash); pPS->WriteBuffer(2, extra);
			guard->SetVertexShader(vsSkinG); guard->SetPixelShader(pPS);
			guard->Draw();
			drawBlobShadow(G.guardX, G.guardZ, m_shadowRadius, m_shadowStr);
		}
	}
	// ---- プレイヤーの体(画面には描かない。非常灯の影の深度マップにだけ入れて、床や壁に自分の影を落とす) ----
	if (m_pass == 2 && G.state == GameState::Playing && (GetObj<Model>("Hero") || SpiderModels::FileExists("Assets/Model/police/police.fbx")))
	{
		Model* body = GetObj<Model>("Hero");                 // 主人公のモデル(無ければ警官の姿)
		if (!body) body = GetObj<Model>("Guard");
		Shader* vsSkinB = GetObj<Shader>("VS_SkinLit");
		if (body && vsSkinB)
		{
			static float pClock = 0.0f, lastT = -1.0f;
			if (G.p.moving && lastT >= 0.0f) pClock += (m_time - lastT) * (G.p.crouching ? 0.6f : 1.0f);
			lastT = m_time;
			body->UpdateAnimation(G.p.moving ? "Walk" : "Idle", (int)((G.p.moving ? pClock : m_time) * 30.0f));
			XMFLOAT4X4 bm[3]; bm[1] = mat[1]; bm[2] = mat[2];
			XMStoreFloat4x4(&bm[0], XMMatrixTranspose(XMMatrixScaling(1.0f, G.p.crouching ? 0.62f : 1.0f, 1.0f) * XMMatrixRotationY(G.p.yaw) * XMMatrixTranslation(G.p.x, 0.0f, G.p.z)));
			bm[0] = bm[0] * body->GetScaleBaseMatrix();
			vsSkinB->WriteBuffer(0, bm);
			body->SetVertexShader(vsSkinB); body->SetPixelShader(pPS);
			body->Draw();
		}
	}
	// ---- プレイヤーの人影(足元の丸い影。しゃがむと少し小さく) ----
	if (G.state == GameState::Playing)
		drawBlobShadow(G.p.x, G.p.z, m_shadowRadius * (G.p.crouching ? 0.85f : 1.0f), m_shadowStr);

	// ---- ラスボス(クモ人間): Akai を大きくして使い、背中に太いクモの脚を生やす ----
	if (G.boss.active)
	{
		Shader* vsSkin = GetObj<Shader>("VS_SkinLit");
		Model* enemy = GetObj<Model>("Enemy");
		const BossData& B = G.boss;
		if (vsSkin && enemy)
		{
			XMFLOAT4 light[3]; lightFor(EnemyRig::P().bossLit * flick, light);
			EnemyRig::DrawBoss(enemy, vsSkin, pPS, mat[1], mat[2], light, flash, extra, m_pass ? 0.0f : g_dt);
		}
		if (partsOk && EnemyRig::P().arachne && B.phase == BossPhase::Intro && B.dropY > 0.05f)    // アラクネ: 巣から降りる糸
		{
			const float topY = B.dropY + EnemyRig::P().yOffset + 2.9f * EnemyRig::P().bossScale;
			drawPart(parts.seg, SpiderRig::SegMatrix(XMVectorSet(B.body.x, B.ceilY + 0.6f, B.body.z, 1), XMVectorSet(B.body.x, topY, B.body.z, 1), 0.03f),
				XMFLOAT4(0.8f, 0.82f, 0.86f, 0.3f), XMFLOAT4(0.15f, 0.15f, 0.17f, 0));
		}
		if (partsOk && !EnemyRig::P().arachne)      // Akai の時だけ、背中に手続き型のクモの脚を生やす
		{
			static float legClock = 0.0f;
			if (!m_pass) legClock += g_dt * ((B.phase == BossPhase::Chase || B.phase == BossPhase::Recover) ? 11.0f : 2.5f);
			SpiderRig::DrawBossLegs(parts, drawPart, B.body.x, B.body.z, B.body.yaw + XMConvertToRadians(EnemyRig::P().yawOffsetDeg),
				B.dropY + EnemyRig::P().yOffset, legClock, EnemyRig::P().bossScale, B.ceilY, B.phase == BossPhase::Intro && B.dropY > 0.05f);
		}
	}

	// ---- 水面(汚れた下水。半透明) ----
	if (Shader* pWater = m_pass ? nullptr : GetObj<Shader>("PS_SewerWater"))
	{
		bool any = false;
		for (const LevelPiece& p : L.pieces) if (isWater(p.model)) { any = true; break; }
		if (any)
		{
			SetBlendMode(BLEND_ALPHA);
			XMFLOAT4 light[3]; lightFor(1.0f, light);
			for (const LevelPiece& p : L.pieces)
			{
				if (!isWater(p.model)) continue;
				Model* m = GetObj<Model>(("L_" + p.model).c_str());
				if (!m) continue;
				XMFLOAT4 w4[3] = {
					{ m_time, m_waterAlpha, p.lum * flick * L.ambientLevel * m_waterLit * (m_diffuseMul + m_ambientMul), m_waterRipple },
					{ 0.035f, 0.045f, 0.022f, 1.0f },                  // 濁った底の色(暗い茶緑)
					{ 0.30f, 0.28f, 0.16f, 1.0f }                      // 反射・浮きかすの色(黄ばんだ灰)
				};
				XMStoreFloat4x4(&mat[0], XMMatrixTranspose(XMMatrixRotationY(XMConvertToRadians(p.yawDeg)) * XMMatrixTranslation(p.x, p.y, p.z)));
				mat[0] = mat[0] * m->GetScaleBaseMatrix();
				pVS->WriteBuffer(0, mat);
				pVS->WriteBuffer(1, light);
				pWater->WriteBuffer(0, w4);
				pWater->WriteBuffer(1, flash);
				pWater->WriteBuffer(2, extra);
				m->SetVertexShader(pVS);
				m->SetPixelShader(pWater);
				m->Draw(-1);
			}
			SetBlendMode(BLEND_NONE);
		}
	}

	// ---- クモの巣(半透明の幕。切れたものは描かない) ----
	if (Shader* pWeb = GetObj<Shader>("PS_Web"))
	{
		// ---- 巣にとまっている小さな頭蓋骨の子グモ(近づくと、ざわざわ脚を動かす) ----
		if (Shader* vsSk = GetObj<Shader>("VS_SkinLit"))
			if (SpiderModels::Has(SpiderModels::KSkull) && pPS)
			{
				XMFLOAT4 sl[3]; lightFor(SpiderModels::P().k[SpiderModels::KSkull].lit * 0.9f, sl);
				static float lastT = 0.0f;
				const float sdt = (std::min)(0.1f, (std::max)(0.0f, m_time - lastT)); lastT = m_time;
				const bool frozen = !(G.state == GameState::Playing && G.reading < 0);       // ムービー中・メモを読んでいる間は動かない
				for (SpiderlingDef& sd : L.spiderlings)
				{
					if (sd.web < 0 || sd.web >= (int)L.webs.size()) continue;
					const WebDef& w = L.webs[sd.web];
					if (w.torn) continue;
					if (sd.cu < 0.0f) { sd.cu = sd.u; sd.cv = sd.v; sd.cang = sd.ang; }
					XMMATRIX R = w.pitch ? XMMatrixRotationX(XM_PIDIV2) : XMMatrixRotationY(w.axis == 0 ? 0.0f : XM_PIDIV2);
					const float yOff = w.pitch ? -0.5f * w.h : 0.0f;
					// プレイヤーを巣の面の座標へ(R は回転だけなので、逆は転置)
					const XMVECTOR pl = XMVector3TransformNormal(XMVectorSet(G.p.x - w.x, (w.pitch ? w.y - 1.0f : G.p.eye) - w.y, G.p.z - w.z, 0), XMMatrixTranspose(R));
					const float plx = XMVectorGetX(pl), ply = XMVectorGetY(pl);
					float sx = (sd.cu - 0.5f) * w.w, sy = sd.cv * w.h + yOff;
					const float pdx = sx - plx, pdy = sy - ply, pd2 = pdx * pdx + pdy * pdy;
					const float wdx = (w.x + 0.0f) - G.p.x, wdz = w.z - G.p.z;
					if (sd.hidden)              // 巣の外へ逃げた。プレイヤーが離れて しばらくすると戻る
					{
						if (!frozen) sd.hideT += sdt;
						if (sd.hideT > 20.0f && wdx * wdx + wdz * wdz > 14.0f * 14.0f) { sd.hidden = false; sd.fleeing = false; sd.cu = sd.u; sd.cv = sd.v; sd.cang = sd.ang; sd.hideT = 0.0f; }
						continue;
					}
					if (!frozen && !sd.fleeing && pd2 < 2.6f * 2.6f && std::fabs(XMVectorGetZ(pl)) < 3.0f) { sd.fleeing = true; PlaySe("se_spiderling_scatter"); }
					if (!frozen && sd.fleeing)  // プレイヤーから離れる向きへ、巣の上を走って逃げる
					{
						const float l = std::sqrt(pd2) + 1e-4f;
						float dx = pdx / l, dy = pdy / l;
						dx += 0.35f * std::sin(m_time * 7.0f + sd.phase); dy += 0.35f * std::cos(m_time * 6.0f + sd.phase);   // ジグザグに
						const float dl = std::sqrt(dx * dx + dy * dy) + 1e-4f; dx /= dl; dy /= dl;
						const float spd = 1.9f;
						sd.cu += dx * spd * sdt / w.w; sd.cv += dy * spd * sdt / w.h;
						const float want = std::atan2(dy, dx);
						float da = want - sd.cang; while (da > XM_PI) da -= XM_2PI; while (da < -XM_PI) da += XM_2PI;
						sd.cang += da * (std::min)(1.0f, sdt * 12.0f);
						if (sd.cu < 0.03f || sd.cu > 0.97f || sd.cv < 0.03f || sd.cv > 0.97f) { sd.hidden = true; sd.hideT = 0.0f; continue; }
					}
					const float kz = WebKz(w.w, w.h);
					const float zb = WebBulge(sd.cu, sd.cv) * kz * kWebLayerMul[2] + kWebLayerOff[2] + 0.02f;
					const XMVECTOR lp = XMVectorSet((sd.cu - 0.5f) * w.w, sd.cv * w.h + yOff, zb, 1);
					XMVECTOR pos = XMVectorAdd(XMVector3Transform(lp, R), XMVectorSet(w.x, w.y, w.z, 0));
					const float ddx = XMVectorGetX(pos) - G.p.x, ddz = XMVectorGetZ(pos) - G.p.z, d2 = ddx * ddx + ddz * ddz;
					if (d2 > 26.0f * 26.0f) continue;
					const bool isNear = sd.fleeing || d2 < 3.2f * 3.2f;
					const float ang = sd.cang + (sd.fleeing ? 0.0f : (isNear ? 0.25f * std::sin(m_time * 9.0f + sd.phase) : 0.08f * std::sin(m_time * 0.7f + sd.phase)));
					const XMVECTOR up = XMVector3Normalize(XMVector3TransformNormal(XMVectorSet(0, 0, 1, 0), R));
					const XMVECTOR fw = XMVector3Normalize(XMVector3TransformNormal(XMVectorSet(std::cos(ang), std::sin(ang), 0, 0), R));
					const XMVECTOR rt = XMVector3Normalize(XMVector3Cross(up, fw));
					if (isNear && !sd.fleeing) pos = XMVectorAdd(pos, XMVectorScale(fw, 0.05f * std::sin(m_time * 13.0f + sd.phase)));   // 小刻みに前後する
					XMMATRIX basis; basis.r[0] = rt; basis.r[1] = up; basis.r[2] = fw; basis.r[3] = XMVectorSetW(pos, 1.0f);
					const XMMATRIX world = XMMatrixScaling(sd.scale, sd.scale, sd.scale) * basis;
					const int frame = sd.fleeing ? (int)(m_time * 70.0f + sd.phase * 10.0f) : (isNear ? (int)(m_time * 45.0f + sd.phase * 10.0f) : (int)(m_time * 30.0f * 0.6f + sd.phase * 30.0f));
					SpiderModels::DrawDecor(SpiderModels::KSkull, vsSk, pPS, mat[1], mat[2], sl, flash, extra, world, isNear ? "Run" : "Idle", frame,
						isNear ? 1.6f : 0.7f, parts, drawPart, partsOk);
				}
			}

		if (Model* quad = m_pass ? nullptr : GetObj<Model>("WebQuad"))
		{
			XMFLOAT4 light[3]; lightFor(1.0f, light);
			Shader* gsWeb = GetObj<Shader>("GS_Web");
			Shader* vsWebGS = GetObj<Shader>("VS_WebGS");
			Shader* psWebGS = GetObj<Shader>("PS_WebGS");
			SetBlendMode(BLEND_ALPHA);
			// 3枚を、膨らみを少しずつ変えて重ねる(ふわっとした厚みが出て、動くと糸がずれて見える)
			for (int i = 0; i < (int)L.webs.size(); ++i)
			{
				const WebDef& w = L.webs[i];
				const float tornK = w.torn ? w.tornT / 0.55f : 0.0f;      // 切れたあと 0.55 秒で、ちぎれて消えていく
				if (tornK >= 1.0f) continue;
				const float yaw = (w.axis == 0) ? 0.0f : XM_PIDIV2;
				if (w.decor)       // 遠い飾りの巣は描かない
				{
					const float ddx = w.x - G.p.x, ddz = w.z - G.p.z, reach = 0.5f * (w.w > w.h ? w.w : w.h) + 34.0f;
					if (ddx * ddx + ddz * ddz > reach * reach) continue;
				}
				{	// 画面の外の巣は描かない
					const float r = 0.75f * (w.w > w.h ? w.w : w.h) + 1.0f;
					const float cy = w.pitch ? w.y : w.y + 0.5f * w.h;
					if (!sphereVisible(XMFLOAT3(w.x, cy, w.z), r)) { ++m_culledCount; continue; }
				}
				const XMFLOAT4 wbase[2] = {
					{ w.w, w.h, 1.37f * (float)i, w.decor ? (float)w.hubSide : (w.block ? (w.torn ? 0.8f + 0.2f * tornK : (std::min)(0.8f, w.cut / (G.webCutTime > 0.01f ? G.webCutTime : 1.0f))) : 0.0f) },
					{ m_time, 0.9f * (1.0f - tornK * tornK), (float)w.kind, 0.0f }
				};
				auto layerWorld = [&](int layer)
					{
						const float kz = WebKz(w.w, w.h) * kWebLayerMul[layer];
						XMMATRIX wm = XMMatrixScaling(w.w, w.h, kz);
						if (w.pitch) wm = wm * XMMatrixTranslation(0.0f, -0.5f * w.h, kWebLayerOff[layer]) * XMMatrixRotationX(XM_PIDIV2);
						else         wm = wm * XMMatrixTranslation(0.0f, 0.0f, kWebLayerOff[layer]) * XMMatrixRotationY(yaw);
						return wm * XMMatrixTranslation(w.x, w.y - 0.35f * tornK * tornK, w.z);       // ちぎれた巣は少し垂れ下がる
					};
				// ジオメトリシェーダーがあれば、3枚の層を1回の描画で出す(行列だけ CPU で3つ作って渡す)
				if (m_useGS && gsWeb && vsWebGS && psWebGS)
				{
					struct { XMFLOAT4X4 lw[3]; XMFLOAT4X4 v, p; } gb;
					for (int layer = 0; layer < 3; ++layer)
					{
						XMStoreFloat4x4(&gb.lw[layer], XMMatrixTranspose(layerWorld(layer)));
						gb.lw[layer] = gb.lw[layer] * quad->GetScaleBaseMatrix();
					}
					gb.v = mat[1]; gb.p = mat[2];
					gsWeb->WriteBuffer(0, &gb);
					psWebGS->WriteBuffer(0, (void*)wbase);
					psWebGS->WriteBuffer(1, flash);
					psWebGS->WriteBuffer(2, extra);
					quad->SetVertexShader(vsWebGS);
					quad->SetPixelShader(psWebGS);
					gsWeb->Bind();
					quad->Draw(-1);
					GeometryShader::Unbind();
					continue;
				}
				for (int layer = 0; layer < 3; ++layer)
				{
					const float kz = WebKz(w.w, w.h) * kWebLayerMul[layer];          // 巣の大きさに合わせて膨らませる(天井の巣は下へたるむ)
					XMMATRIX wm = XMMatrixScaling(w.w, w.h, kz);
					if (w.pitch) wm = wm * XMMatrixTranslation(0.0f, -0.5f * w.h, kWebLayerOff[layer]) * XMMatrixRotationX(XM_PIDIV2);   // 天井に水平(中心が x,z)
					else         wm = wm * XMMatrixTranslation(0.0f, 0.0f, kWebLayerOff[layer]) * XMMatrixRotationY(yaw);
					XMStoreFloat4x4(&mat[0], XMMatrixTranspose(wm * XMMatrixTranslation(w.x, w.y, w.z)));
					mat[0] = mat[0] * quad->GetScaleBaseMatrix();
					XMFLOAT4 wb[2] = {
						{ w.w, w.h, 1.37f * (float)i, w.decor ? (float)w.hubSide : (w.block ? (w.cut / (G.webCutTime > 0.01f ? G.webCutTime : 1.0f)) : 0.0f) },
						{ m_time, 0.9f, (float)w.kind, (float)layer }
					};
					pVS->WriteBuffer(0, mat);
					pVS->WriteBuffer(1, light);
					pWeb->WriteBuffer(0, wb);
					pWeb->WriteBuffer(1, flash);
					pWeb->WriteBuffer(2, extra);
					quad->SetVertexShader(pVS);
					quad->SetPixelShader(pWeb);
					quad->Draw(-1);
				}
			}
			SetBlendMode(BLEND_NONE);
		}
	}

	// ---- 空気中のほこり(GPU パーティクル + ジオメトリシェーダー) ----
	//   CPU: 最初に種の点を1回だけ送る / 毎フレームはカメラと時間の定数を渡すだけ
	//   GPU: 頂点シェーダーが位置を計算、ジオメトリシェーダーが点を四角に広げる、ピクセルシェーダーが光の中だけ光らせる
	if (!m_pass && m_useGS && m_dustAmount > 0.0f && G.state != GameState::GameClear)
		DrawDust(cam, flash, extra);
}


// ---------------------------------------------------------------------------
// 影(シャドウマップ): 懐中電灯と、いちばん近い非常灯の2つの光から、深度だけを先に描く
// ---------------------------------------------------------------------------
namespace
{
	struct ShadowRes
	{
		ID3D11DepthStencilView*   dsv[2] = {};
		ID3D11ShaderResourceView* srv[2] = {};
		ID3D11SamplerState*       cmp = nullptr;
		ID3D11RasterizerState*    rs = nullptr;
		bool tried = false, ok = false;
	};
	ShadowRes& SRes() { static ShadowRes r; return r; }
	bool MakeShadowRes(int size)
	{
		ShadowRes& r = SRes();
		if (r.tried) return r.ok;
		r.tried = true;
		ID3D11Device* dev = GetDevice();
		for (int i = 0; i < 2; ++i)
		{
			D3D11_TEXTURE2D_DESC td = {};
			td.Width = td.Height = size; td.MipLevels = 1; td.ArraySize = 1;
			td.Format = DXGI_FORMAT_R32_TYPELESS; td.SampleDesc.Count = 1;
			td.Usage = D3D11_USAGE_DEFAULT; td.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
			ID3D11Texture2D* tex = nullptr;
			if (FAILED(dev->CreateTexture2D(&td, nullptr, &tex))) return false;
			D3D11_DEPTH_STENCIL_VIEW_DESC dd = {}; dd.Format = DXGI_FORMAT_D32_FLOAT; dd.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
			D3D11_SHADER_RESOURCE_VIEW_DESC sd = {}; sd.Format = DXGI_FORMAT_R32_FLOAT; sd.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D; sd.Texture2D.MipLevels = 1;
			const bool good = SUCCEEDED(dev->CreateDepthStencilView(tex, &dd, &r.dsv[i])) && SUCCEEDED(dev->CreateShaderResourceView(tex, &sd, &r.srv[i]));
			tex->Release();
			if (!good) return false;
		}
		D3D11_SAMPLER_DESC sm = {};
		sm.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
		sm.AddressU = sm.AddressV = sm.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
		sm.BorderColor[0] = sm.BorderColor[1] = sm.BorderColor[2] = sm.BorderColor[3] = 1.0f;
		sm.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL; sm.MaxLOD = D3D11_FLOAT32_MAX;
		if (FAILED(dev->CreateSamplerState(&sm, &r.cmp))) return false;
		D3D11_RASTERIZER_DESC rd = {};
		rd.FillMode = D3D11_FILL_SOLID; rd.CullMode = D3D11_CULL_NONE; rd.DepthClipEnable = TRUE;
		rd.DepthBias = 1500; rd.SlopeScaledDepthBias = 2.0f; rd.DepthBiasClamp = 0.01f;
		if (FAILED(dev->CreateRasterizerState(&rd, &r.rs))) return false;
		r.ok = true;
		return true;
	}
}

// 懐中電灯の位置と向き(バイオハザード風: 右手・腰のあたりから、画面中央の先へ向ける)
void SceneVisual::CalcFlash(const DirectX::XMFLOAT3& cam, const DirectX::XMFLOAT3& look, DirectX::XMFLOAT3& fpos, DirectX::XMFLOAT3& fdir) const
{
	using namespace DirectX;
	const XMVECTOR C = XMLoadFloat3(&cam);
	const XMVECTOR F = XMVector3Normalize(XMVectorSet(look.x - cam.x, look.y - cam.y, look.z - cam.z, 0.0f));
	// 右 = 水平な右向き(上下を向いても手の位置が回り込まない)。左手系: 右 = 上(0,1,0) x 前
	XMVECTOR R = XMVector3Cross(XMVectorSet(0, 1, 0, 0), F);
	if (XMVectorGetX(XMVector3LengthSq(R)) < 1e-4f) R = XMVectorSet(1, 0, 0, 0);
	R = XMVector3Normalize(R);
	const XMVECTOR Up = XMVector3Normalize(XMVector3Cross(F, R));    // 左手系: right x up = fwd
	const XMVECTOR P = C + R * m_flashSide - Up * m_flashDown + F * m_flashFwd;
	const XMVECTOR D = XMVector3Normalize((C + F * m_flashAimDist) - P);
	XMStoreFloat3(&fpos, P); XMStoreFloat3(&fdir, D);
}

// ほこりの粒(GPU パーティクル)。点の頂点バッファは最初の1回だけ作る
void SceneVisual::DrawDust(const DirectX::XMFLOAT3& cam, const DirectX::XMFLOAT4* flash, const DirectX::XMFLOAT4* extra)
{
	using namespace DirectX;
	Shader* vs = GetObj<Shader>("VS_Dust");
	Shader* gs = GetObj<Shader>("GS_Dust");
	Shader* ps = GetObj<Shader>("PS_Dust");
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	if (!vs || !gs || !ps || !pCamera) return;
	static ID3D11Buffer* vb = nullptr;
	static bool tried = false;
	constexpr int kDust = 1600;
	struct DustV { XMFLOAT3 seed; XMFLOAT4 rnd; };
	if (!tried)
	{
		tried = true;
		std::vector<DustV> pts(kDust);
		unsigned r = 987654321u;
		auto rnd = [&]() { r = r * 1664525u + 1013904223u; return ((r >> 8) & 0xFFFF) / 65535.0f; };
		for (DustV& d : pts) { d.seed = { rnd(), rnd(), rnd() }; d.rnd = { rnd(), rnd(), rnd(), rnd() }; }
		D3D11_BUFFER_DESC bd = {}; bd.ByteWidth = sizeof(DustV) * kDust; bd.Usage = D3D11_USAGE_IMMUTABLE; bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		D3D11_SUBRESOURCE_DATA sd = {}; sd.pSysMem = pts.data();
		if (FAILED(GetDevice()->CreateBuffer(&bd, &sd, &vb))) vb = nullptr;
	}
	if (!vb) return;
	const int count = (std::min)(kDust, (int)(kDust * m_dustAmount));
	if (count <= 0) return;

	const XMFLOAT4 db[3] = { { cam.x, cam.y, cam.z, m_time }, { 9.0f, 4.0f, 9.0f, 0.0065f }, { 0.035f, -0.012f, 0.02f, 0.0f } };
	// カメラの右・上(ビュー行列の行から取り出す)
	const XMFLOAT4X4 v = pCamera->GetView(false);     // 転置していないビュー行列: 1列目 = 右, 2列目 = 上
	struct { XMFLOAT4X4 view, proj; XMFLOAT4 right, up; } gb;
	gb.view = pCamera->GetView(); gb.proj = pCamera->GetProj();
	gb.right = { v._11, v._21, v._31, 0.0f };
	gb.up = { v._12, v._22, v._32, 0.0f };
	const XMFLOAT4 pl[5] = {
		{ flash[0].x, flash[0].y, flash[0].z, Game().p.flashlight ? 1.0f : 0.0f },
		{ flash[1].x, flash[1].y, flash[1].z, flash[1].w },
		{ flash[2].x * 0.9f, flash[2].y * 0.9f, flash[2].z * 0.9f, flash[0].w },
		extra[3],
		{ extra[7].x, extra[7].y, extra[7].z, m_dustBright },
	};
	vs->WriteBuffer(0, (void*)db);
	gs->WriteBuffer(0, &gb);
	ps->WriteBuffer(0, (void*)pl);

	ID3D11DeviceContext* ctx = GetContext();
	vs->Bind(); gs->Bind(); ps->Bind();
	const UINT stride = sizeof(DustV), off = 0;
	ctx->IASetVertexBuffers(0, 1, &vb, &stride, &off);
	ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_POINTLIST);
	SetBlendMode(BLEND_ADD);
	SetDepthTest(DEPTH_ENABLE_TEST);
	ctx->Draw(count, 0);
	++Model::s_drawCalls;
	GeometryShader::Unbind();
	ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	SetBlendMode(BLEND_NONE);
	SetDepthTest(DEPTH_ENABLE_WRITE_TEST);
}

void SceneVisual::Draw()
{
	using namespace DirectX;
	CameraBase* pCamera = GetObj<CameraBase>("Camera");
	LevelData& L = Level();
	GameData& G = Game();
	m_pass = 0;
	m_flashShadowOn = m_lampShadowOn = false;
	Model::s_drawCalls = 0; m_culledCount = 0;
	if (pCamera && m_shadowMaps && MakeShadowRes(kShadowSize))
	{
		const XMFLOAT3 cam = pCamera->GetPos(), look = pCamera->GetLook();
		const bool live = (G.state == GameState::Playing || G.state == GameState::Cinematic || G.state == GameState::Devoured || G.state == GameState::Title);
		// 懐中電灯
		if (live && G.p.flashlight && m_flashShadows)
		{
			XMFLOAT3 fp, fd; CalcFlash(cam, look, fp, fd);
			const XMVECTOR P = XMLoadFloat3(&fp), D = XMLoadFloat3(&fd);
			const XMVECTOR up = std::fabs(fd.y) > 0.95f ? XMVectorSet(0, 0, 1, 0) : XMVectorSet(0, 1, 0, 0);
			const float fov = XMConvertToRadians((std::min)(150.0f, 2.0f * m_flashOuter + 12.0f));
			const XMMATRIX v = XMMatrixLookToLH(P, D, up), pr = XMMatrixPerspectiveFovLH(fov, 1.0f, 0.15f, m_flashRange);
			XMStoreFloat4x4(&m_flashView, v); XMStoreFloat4x4(&m_flashProj, pr);
			XMStoreFloat4x4(&m_flashVP, XMMatrixTranspose(v * pr));
			m_flashShadowOn = true;
		}
		// エンディング: 太陽の影(非常灯の枠を使う)
		if (((G.state == GameState::GameClear && G.stateTimer < Ending::kClearAt) || (G.state == GameState::Cinematic && G.cine.type == 6)) && m_lampShadows)
		{
			CalcSunShadow();
			m_lampShadowOn = true;
		}
		// いちばん近い非常灯(下向きのスポット)。DrawWorld の lampPos[0] と同じ選び方
		else if (live && m_lampShadows && !L.lamps.empty())
		{
			const LampPick pk = PickLamps(L, G, m_time);
			if (pk.idx[0] >= 0)
			{
				const Lamp& lp = L.lamps[pk.idx[0]];
				const XMFLOAT3& q = pk.pos[0];
				XMMATRIX v, pr;
				if (lp.kind == 1)
				{	// 火: 炎の位置からプレイヤーのほうを見る(低い火なので、壁に大きな人影が伸びる)
					XMVECTOR eye = XMVectorSet(q.x, q.y, q.z, 1), at = XMVectorSet(G.p.x, 0.9f, G.p.z, 1);
					if (XMVectorGetX(XMVector3LengthSq(XMVectorSubtract(at, eye))) < 0.04f) at = XMVectorAdd(eye, XMVectorSet(0, 0, 1, 0));
					v = XMMatrixLookAtLH(eye, at, XMVectorSet(0, 1, 0, 0));
					pr = XMMatrixPerspectiveFovLH(XMConvertToRadians(m_fireShadowFov), 1.0f, 0.05f, lp.range + 2.0f);
				}
				else
				{
					v = XMMatrixLookToLH(XMVectorSet(q.x, q.y, q.z, 1), XMVectorSet(0, -1, 0, 0), XMVectorSet(0, 0, 1, 0));
					pr = XMMatrixPerspectiveFovLH(XMConvertToRadians(m_lampShadowFov), 1.0f, 0.2f, lp.range + 3.0f);
				}
				XMStoreFloat4x4(&m_lampView, v); XMStoreFloat4x4(&m_lampProj, pr);
				XMStoreFloat4x4(&m_lampVP, XMMatrixTranspose(v * pr));
				m_lampShadowOn = true;
			}
		}
		if (m_flashShadowOn || m_lampShadowOn)
		{
			ShadowRes& r = SRes();
			ID3D11DeviceContext* ctx = GetContext();
			// 今の描き先・ビューポート・ラスタライザを覚えておく
			ID3D11RenderTargetView* oldRtv[8] = {}; ID3D11DepthStencilView* oldDsv = nullptr;
			ctx->OMGetRenderTargets(8, oldRtv, &oldDsv);
			UINT nvp = D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE; D3D11_VIEWPORT oldVp[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE];
			ctx->RSGetViewports(&nvp, oldVp);
			ID3D11RasterizerState* oldRs = nullptr; ctx->RSGetState(&oldRs);
			ID3D11ShaderResourceView* nullSrv[2] = {};
			ctx->PSSetShaderResources(10, 2, nullSrv);          // 書き込む前に外す

			D3D11_VIEWPORT vp = { 0, 0, (float)kShadowSize, (float)kShadowSize, 0, 1 };
			for (int k = 0; k < 2; ++k)
			{
				if (k == 0 ? !m_flashShadowOn : !m_lampShadowOn) continue;
				ctx->ClearDepthStencilView(r.dsv[k], D3D11_CLEAR_DEPTH, 1.0f, 0);
				ctx->OMSetRenderTargets(0, nullptr, r.dsv[k]);
				ctx->RSSetViewports(1, &vp);
				ctx->RSSetState(r.rs);
				XMStoreFloat4x4(&m_passView, XMMatrixTranspose(XMLoadFloat4x4(k == 0 ? &m_flashView : &m_lampView)));
				XMStoreFloat4x4(&m_passProj, XMMatrixTranspose(XMLoadFloat4x4(k == 0 ? &m_flashProj : &m_lampProj)));
				m_pass = k + 1;
				Model::s_depthOnly = true;
				DrawWorld();
				Model::s_depthOnly = false;
			}
			m_pass = 0;
			m_shadowDraws = Model::s_drawCalls; Model::s_drawCalls = 0;
			ctx->OMSetRenderTargets(8, oldRtv, oldDsv);
			ctx->RSSetViewports(nvp, oldVp);
			ctx->RSSetState(oldRs);
			for (ID3D11RenderTargetView* v : oldRtv) if (v) v->Release();
			if (oldDsv) oldDsv->Release();
			if (oldRs) oldRs->Release();
			SetDepthTest(DEPTH_ENABLE_WRITE_TEST);
			SetBlendMode(BLEND_NONE);
			ID3D11ShaderResourceView* srv[2] = { m_flashShadowOn ? r.srv[0] : nullptr, m_lampShadowOn ? r.srv[1] : nullptr };
			ctx->PSSetShaderResources(10, 2, srv);
			ctx->PSSetSamplers(5, 1, &r.cmp);
		}
	}
	if (!(m_flashShadowOn || m_lampShadowOn)) { m_shadowDraws = 0; Model::s_drawCalls = 0; }
	DrawWorld();
	m_mainDraws = Model::s_drawCalls;
	if (m_flashShadowOn || m_lampShadowOn)
	{
		ID3D11ShaderResourceView* nullSrv[2] = {};
		GetContext()->PSSetShaderResources(10, 2, nullSrv);    // 次のフレームで深度マップへ書けるように外しておく
	}
}

void SceneVisual::DrawImGui()
{
	GameUI::DrawGameUI(m_diffuseMul, m_ambientMul);
	EnemyRig::DrawUI();
	ImGui::SetNextWindowCollapsed(true, ImGuiCond_FirstUseEver);
	GameUI::PanelFont panelFont;
	if (ImGui::Begin(JP("ライティング・水")))
	{
		ImGui::SeparatorText(JP("懐中電灯"));
		ImGui::SliderFloat(JP("強さ"), &m_flashPower, 0.0f, 6.0f);
		ImGui::SliderFloat(JP("内側の角度"), &m_flashInner, 4.0f, 40.0f);
		ImGui::SliderFloat(JP("外側の角度"), &m_flashOuter, 10.0f, 70.0f);
		ImGui::SliderFloat(JP("届く距離"), &m_flashRange, 4.0f, 40.0f);
		ImGui::SliderFloat(JP("手の位置:右"), &m_flashSide, 0.0f, 0.6f);
		ImGui::SliderFloat(JP("手の位置:下"), &m_flashDown, 0.0f, 0.9f);
		ImGui::SliderFloat(JP("手の位置:前"), &m_flashFwd, 0.0f, 0.8f);
		ImGui::SliderFloat(JP("狙う距離"), &m_flashAimDist, 3.0f, 30.0f);
		ImGui::SeparatorText(JP("足元の明かり・リム・ランプ"));
		ImGui::SliderFloat(JP("足元の明かり 半径"), &m_closeRadius, 1.0f, 10.0f);
		ImGui::SliderFloat(JP("足元の明かり 強さ"), &m_closeInt, 0.0f, 1.0f);
		ImGui::SliderFloat(JP("非常灯の届く距離(倍率)"), &m_lampRangeMul, 0.3f, 1.5f);
		ImGui::SliderFloat(JP("ろうそく・ランタンの強さ"), &m_firePower, 0.0f, 4.0f);
		ImGui::SliderFloat(JP("火の影の広さ[度]"), &m_fireShadowFov, 60.0f, 160.0f);
		ImGui::SliderFloat(JP("リムライト"), &m_rimStr, 0.0f, 2.0f);
		ImGui::SliderFloat(JP("ランプの強さ"), &m_lampPower, 0.0f, 4.0f);
		ImGui::SliderFloat(JP("ランプの角度"), &m_lampAngle, 20.0f, 85.0f);
		ImGui::SeparatorText(JP("処理の重さ(FPS)"));
		ImGui::Text("FPS %.1f  (%.2f ms)", ImGui::GetIO().Framerate, 1000.0f / (std::max)(1.0f, ImGui::GetIO().Framerate));
		ImGui::Text(JP("描画回数: 画面 %d / 影 %d   画面外で省いた数 %d"), m_mainDraws, m_shadowDraws, m_culledCount);
		ImGui::Checkbox(JP("画面外を描かない(カリング)"), &m_culling); ImGui::SameLine();
		ImGui::Checkbox(JP("ジオメトリシェーダー"), &m_useGS);
		ImGui::SliderFloat(JP("ほこりの量"), &m_dustAmount, 0.0f, 1.0f);
		ImGui::SliderFloat(JP("ほこりの明るさ"), &m_dustBright, 0.0f, 3.0f);
		ImGui::SeparatorText(JP("影(シャドウマップ)"));
		ImGui::Checkbox(JP("影を使う"), &m_shadowMaps);
		ImGui::Checkbox(JP("懐中電灯の影"), &m_flashShadows); ImGui::SameLine();
		ImGui::Checkbox(JP("非常灯の影"), &m_lampShadows);
		ImGui::SliderFloat(JP("影のずれ補正"), &m_shadowBias, 0.0f, 0.002f, "%.5f");
		ImGui::SliderFloat(JP("非常灯の影の広さ[度]"), &m_lampShadowFov, 60.0f, 150.0f);
		ImGui::SeparatorText(JP("足元の丸い影"));
		ImGui::SliderFloat(JP("人影の濃さ"), &m_shadowStr, 0.0f, 1.5f);
		ImGui::SliderFloat(JP("人影の大きさ"), &m_shadowRadius, 0.15f, 1.0f);
		ImGui::SliderFloat(JP("人影のぼかし"), &m_shadowSoft, 0.0f, 0.6f);
		ImGui::SeparatorText(JP("エンディング(地上)"));
		ImGui::SliderFloat(JP("太陽の強さ"), &m_endSun, 0.0f, 3.0f);
		ImGui::SliderFloat(JP("空からの光"), &m_endSky, 0.0f, 3.0f);
		ImGui::SliderFloat(JP("空の絵の明るさ"), &m_endSkyTex, 0.2f, 2.0f);
		ImGui::SliderFloat(JP("太陽の影の広さ[m]"), &m_endShadowSize, 20.0f, 160.0f);
		ImGui::SeparatorText(JP("水"));
		ImGui::SliderFloat(JP("不透明度"), &m_waterAlpha, 0.3f, 1.0f);
		ImGui::SliderFloat(JP("さざ波"), &m_waterRipple, 0.0f, 3.0f);
		ImGui::SliderFloat(JP("明るさ"), &m_waterLit, 0.2f, 4.0f);
	}
	ImGui::End();
}
