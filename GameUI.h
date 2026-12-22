#pragma once
// ============================================================================
// GameUI.h ― ミニマップ / マップ / HUD / 捕食・クリア演出 / デバッグパネル(ImGuiのみで描画)
//   ※ImGuiの標準フォントは日本語が出ないので、画面に出す文字は英語にしています
// ============================================================================
#include "imgui/imgui.h"
#include "StealthCore.h"
#include "Input.h"
#include "NoteTexts.h"
#include <cstdio>
#include <cstring>
#include <cfloat>
#include <string>
#include <vector>
#include <DirectXMath.h>
#include <algorithm>

// 日本語の文字列リテラル(UTF-8)。C++17 / C++20 どちらでも同じ書き方で使える
#define JP(s) reinterpret_cast<const char*>(u8##s)

namespace GameUI
{
	// ---- 日本語フォント: Windows 標準のフォントを探して読み込む(見つからなければ英語表示にする) ----
	inline ImFont*& JpFont() { static ImFont* f = nullptr; return f; }
	inline ImFont*& TitleFontJp() { static ImFont* f = nullptr; return f; }   // タイトル用: 筆で書きなぐったような字(Yuji Boku)
	inline ImFont*& TitleFontEn() { static ImFont* f = nullptr; return f; }   // タイトル用(英語): 血がしたたる字(Nosifer)
	inline void LoadFonts()      // ImGui::CreateContext() のあと、バックエンド初期化の前に1回呼ぶ
	{
		ImGuiIO& io = ImGui::GetIO();
		io.Fonts->AddFontDefault();
		static const char* paths[] = { "C:/Windows/Fonts/meiryo.ttc", "C:/Windows/Fonts/YuGothM.ttc", "C:/Windows/Fonts/msgothic.ttc", "C:/Windows/Fonts/yugothic.ttf" };
		for (const char* p : paths)
		{
			FILE* fp = nullptr;
#ifdef _WIN32
			fopen_s(&fp, p, "rb");
#else
			fp = fopen(p, "rb");
#endif
			if (!fp) continue;
			fclose(fp);
			ImFont* f = io.Fonts->AddFontFromFileTTF(p, 28.0f, nullptr, io.Fonts->GetGlyphRangesJapanese());
			if (f) { JpFont() = f; break; }
		}
		// タイトル用のホラーなフォント(Assets/Font。無ければふつうのフォントで描く)
		auto exists = [](const char* p) { FILE* fp = nullptr;
#ifdef _WIN32
			fopen_s(&fp, p, "rb");
#else
			fp = fopen(p, "rb");
#endif
			if (fp) fclose(fp); return fp != nullptr; };
		if (exists("Assets/Font/title_jp.ttf")) TitleFontJp() = io.Fonts->AddFontFromFileTTF("Assets/Font/title_jp.ttf", 96.0f, nullptr, io.Fonts->GetGlyphRangesJapanese());
		if (exists("Assets/Font/title_en.ttf")) TitleFontEn() = io.Fonts->AddFontFromFileTTF("Assets/Font/title_en.ttf", 64.0f);
	}
	// デバッグ/調整パネル用: 日本語フォントを小さめ(20px)で使う(Begin の前に置く)
	struct PanelFont
	{
		bool on;
		PanelFont() : on(JpFont() != nullptr) { if (on) ImGui::PushFont(JpFont(), 20.0f); }
		~PanelFont() { if (on) ImGui::PopFont(); }
	};
	inline const char* StageName(const std::string& n)
	{
		if (n == "Underground Tunnel") return JP("地下トンネル");
		if (n == "Sewer") return JP("下水道");
		if (n == "Underground Facility") return JP("地下施設");
		if (n == "Director's House") return JP("責任者の家");
		return n.c_str();
	}
	inline ImFont* UIFont() { return JpFont() ? JpFont() : ImGui::GetFont(); }
	inline const char* Tr(const char* jp, const char* en) { return JpFont() ? jp : en; }   // 日本語フォントが無い時は英語

	// UTF-8 の先頭 n 文字(タイプライター表示用)
	inline std::string Utf8Prefix(const char* s, int n)
	{
		std::string out; int cnt = 0;
		for (const unsigned char* p = (const unsigned char*)s; *p && cnt < n; )
		{
			int len = (*p < 0x80) ? 1 : ((*p >> 5) == 6 ? 2 : ((*p >> 4) == 14 ? 3 : 4));
			for (int k = 0; k < len && p[k]; ++k) out.push_back((char)p[k]);
			p += len; ++cnt;
		}
		return out;
	}

	inline ImVec2 W2S(float x, float z, ImVec2 c, float ox, float oz, float s) { return ImVec2(c.x + (x - ox) * s, c.y - (z - oz) * s); }

	// 探索済みの通路・出口・プレイヤー・敵を描く(北が上)
	inline void DrawMapContent(ImDrawList* dl, ImVec2 c, float ox, float oz, float s)
	{
		LevelData& L = Level(); GameData& G = Game();
		for (size_t i = 0; i < L.walk.size() && i < G.seen.size(); ++i)
		{
			if (!G.seen[i]) continue;
			const WalkRect& r = L.walk[i];
			ImU32 col = r.needCrouch ? IM_COL32(70, 120, 175, 235)
				: (r.enemyBlocked ? IM_COL32(60, 160, 120, 235) : IM_COL32(100, 100, 112, 235));
			dl->AddRectFilled(W2S(r.x0, r.z1, c, ox, oz, s), W2S(r.x1, r.z0, c, ox, oz, s), col);
		}
		const WalkRect& x = L.exitRect;
		dl->AddRectFilled(W2S(x.x0, x.z1, c, ox, oz, s), W2S(x.x1, x.z0, c, ox, oz, s), IM_COL32(80, 230, 90, 255));

		for (const WebDef& w : L.webs)                          // クモの巣(白い線。通れない巣は太く)
		{
			if (w.torn || w.decor) continue;
			ImVec2 a, b;
			if (w.axis == 0) { a = W2S(w.x - w.w * 0.5f, w.z, c, ox, oz, s); b = W2S(w.x + w.w * 0.5f, w.z, c, ox, oz, s); }
			else             { a = W2S(w.x, w.z - w.w * 0.5f, c, ox, oz, s); b = W2S(w.x, w.z + w.w * 0.5f, c, ox, oz, s); }
			dl->AddLine(a, b, w.block ? IM_COL32(255, 240, 160, 230) : IM_COL32(220, 225, 235, 150), w.block ? 3.0f : 1.5f);
		}
		for (const EnemyData& E : G.enemies)                    // 敵(近い時・追跡中だけ見える)。天井にいる敵は輪っか
		{
			if (!E.active || E.dormant || E.surf == 8 || !(E.mode == EnemyMode::Chase || E.distToPlayer < 14.0f)) continue;
			ImVec2 ep = W2S(E.x, E.z, c, ox, oz, s);
			if (E.surf == 2 || E.surf == 5) dl->AddCircle(ep, 5.0f, IM_COL32(235, 40, 40, 255), 0, 2.0f);
			else dl->AddCircleFilled(ep, 5.0f, IM_COL32(235, 40, 40, 255));
		}
		if (G.boss.active) dl->AddCircleFilled(W2S(G.boss.body.x, G.boss.body.z, c, ox, oz, s), 8.0f, IM_COL32(255, 60, 20, 255));

		const PlayerState& P = G.p;
		ImVec2 pc = W2S(P.x, P.z, c, ox, oz, s);
		float fx = std::sin(P.yaw), fy = -std::cos(P.yaw);        // 画面上の向き
		ImVec2 tip(pc.x + fx * 9, pc.y + fy * 9), l(pc.x - fx * 5 - fy * 5, pc.y - fy * 5 + fx * 5), rr(pc.x - fx * 5 + fy * 5, pc.y - fy * 5 - fx * 5);
		dl->AddTriangleFilled(tip, l, rr, IM_COL32(255, 255, 255, 255));
	}

	inline void TextCenter(ImDrawList* dl, const char* t, float y, float size, ImU32 col)
	{
		ImVec2 d = ImGui::GetIO().DisplaySize;
		ImFont* f = UIFont();
		ImVec2 ts = f->CalcTextSizeA(size, FLT_MAX, 0.0f, t);
		dl->AddText(f, size, ImVec2((d.x - ts.x) * 0.5f, y), col, t);
	}
	// 複数行(\n 区切り)を中央ぞろえで。戻り値: 最後の行の下端
	inline float TextCenterLines(ImDrawList* dl, const std::string& t, float y, float size, ImU32 col, float lineGap = 1.55f)
	{
		size_t pos = 0;
		while (pos <= t.size())
		{
			size_t nl = t.find('\n', pos);
			std::string line = t.substr(pos, nl == std::string::npos ? std::string::npos : nl - pos);
			if (!line.empty()) TextCenter(dl, line.c_str(), y, size, col);
			y += size * lineGap;
			if (nl == std::string::npos) break;
			pos = nl + 1;
		}
		return y;
	}
	inline float Pulse(float t, float speed = 3.0f) { return 0.55f + 0.45f * std::sin(t * speed); }

	// ---- 演出用: 蜘蛛の巣(放射状の糸と渦巻き)を画面に描く ----
	inline void DrawWebDeco(ImDrawList* dl, ImVec2 c, float R, float alpha, float rot = 0.0f)
	{
		const int spokes = 11;
		const ImU32 col = IM_COL32(210, 215, 225, (int)(255 * alpha));
		for (int i = 0; i < spokes; ++i)
		{
			float a = rot + 6.2831853f * i / spokes;
			dl->AddLine(c, ImVec2(c.x + std::cos(a) * R, c.y + std::sin(a) * R), col, 1.2f);
		}
		for (int r = 1; r <= 7; ++r)
		{
			float rr = R * r / 7.0f;
			for (int i = 0; i < spokes; ++i)
			{
				float a0 = rot + 6.2831853f * i / spokes, a1 = rot + 6.2831853f * (i + 1) / spokes;
				float sag = 0.88f + 0.06f * std::sin(i * 2.1f + r);
				ImVec2 p0(c.x + std::cos(a0) * rr, c.y + std::sin(a0) * rr), p1(c.x + std::cos(a1) * rr, c.y + std::sin(a1) * rr);
				ImVec2 mid(c.x + std::cos((a0 + a1) * 0.5f) * rr * sag, c.y + std::sin((a0 + a1) * 0.5f) * rr * sag);
				dl->AddBezierQuadratic(p0, mid, p1, col, 1.0f);
			}
		}
	}
	inline const char* ModeName(EnemyMode m)
	{
		switch (m) { case EnemyMode::Patrol: return "Patrol"; case EnemyMode::Investigate: return "Investigate";
		case EnemyMode::Chase: return "CHASE"; case EnemyMode::Search: return "Search"; default: return "-"; }
	}


	// ---- ボスの攻撃予告(床に赤い帯を描く)。SceneVisual::Draw が毎フレーム SetCam で行列を渡す ----
	inline DirectX::XMFLOAT4X4& CamView() { static DirectX::XMFLOAT4X4 m; return m; }
	inline DirectX::XMFLOAT4X4& CamProj() { static DirectX::XMFLOAT4X4 m; return m; }
	inline void SetCam(const DirectX::XMFLOAT4X4& v, const DirectX::XMFLOAT4X4& p) { CamView() = v; CamProj() = p; }

	struct Clip4 { float x, y, z, w; };
	inline Clip4 ToClip(float wx, float wy, float wz)
	{
		DirectX::XMMATRIX V = DirectX::XMLoadFloat4x4(&CamView()), P = DirectX::XMLoadFloat4x4(&CamProj());
		DirectX::XMVECTOR c = DirectX::XMVector4Transform(DirectX::XMVectorSet(wx, wy, wz, 1.0f), V * P);
		Clip4 r; DirectX::XMFLOAT4 f; DirectX::XMStoreFloat4(&f, c); r.x = f.x; r.y = f.y; r.z = f.z; r.w = f.w; return r;
	}
	// 床の多角形(世界座標 xz, 高さ y)を画面に塗る。カメラの手前側(w<near)は切り落とす
	inline void FillGroundPoly(ImDrawList* dl, const float* xz, int n, float y, ImU32 col, ImU32 edge)
	{
		ImVec2 D = ImGui::GetIO().DisplaySize;
		const float nearW = 0.1f;
		Clip4 in[8], out[12]; int m = 0;
		for (int i = 0; i < n && i < 8; ++i) in[i] = ToClip(xz[i * 2], y, xz[i * 2 + 1]);
		for (int i = 0; i < n; ++i)
		{
			Clip4 a = in[i], b = in[(i + 1) % n];
			bool ai = a.w > nearW, bi = b.w > nearW;
			if (ai) out[m++] = a;
			if (ai != bi)
			{
				float t = (nearW - a.w) / (b.w - a.w);
				out[m++] = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, nearW };
			}
			if (m > 10) break;
		}
		if (m < 3) return;
		ImVec2 pts[12];
		for (int i = 0; i < m; ++i)
		{
			float nx = out[i].x / out[i].w, ny = out[i].y / out[i].w;
			pts[i] = ImVec2((nx * 0.5f + 0.5f) * D.x, (1.0f - (ny * 0.5f + 0.5f)) * D.y);
		}
		dl->AddConvexPolyFilled(pts, m, col);
		dl->AddPolyline(pts, m, edge, ImDrawFlags_Closed, 2.0f);
	}
	// 基準線座標(前方 f, 右 l)→世界 xz
	inline void AxisToWorld(const BossData& B, float f, float l, float* out)
	{
		out[0] = B.ax + B.dx * f + B.dz * l;
		out[1] = B.az + B.dz * f - B.dx * l;
	}
	inline void DrawBossOverlay(ImDrawList* dl)
	{
		GameData& G = Game(); const BossData& B = G.boss;
		if (!B.active || G.state != GameState::Playing) return;
		const bool thr = B.phase == BossPhase::TelegraphThread || B.phase == BossPhase::FireThread;
		const bool grb = B.phase == BossPhase::TelegraphGrab || B.phase == BossPhase::StrikeGrab;
		if (!thr && !grb) return;
		const bool fire = B.phase == BossPhase::FireThread || B.phase == BossPhase::StrikeGrab;
		float prog = fire ? 1.0f : (std::min)(1.0f, B.t / (std::max)(B.teleDur, 0.01f));
		// 予告: だんだん濃く、点滅。発射/一撃の瞬間は白く強く
		float blink = fire ? 1.0f : (0.65f + 0.35f * std::sin(B.t * 28.0f));
		int a = fire ? 200 : (int)((50 + 130 * prog) * blink);
		ImU32 col = fire ? IM_COL32(255, 235, 235, a) : IM_COL32(230, 20, 20, a);
		ImU32 edge = IM_COL32(255, 70, 70, fire ? 255 : (int)(120 + 120 * prog));
		float q[8];
		if (thr)
		{
			for (int i = 0; i < B.laneN; ++i)
			{
				const float c = B.lanes[i], h = G.laneHalf;
				float p0[2], p1[2], p2[2], p3[2];
				AxisToWorld(B, 1.0f, c - h, p0); AxisToWorld(B, 1.0f, c + h, p1);
				AxisToWorld(B, 30.0f, c + h, p2); AxisToWorld(B, 30.0f, c - h, p3);
				q[0] = p0[0]; q[1] = p0[1]; q[2] = p1[0]; q[3] = p1[1]; q[4] = p2[0]; q[5] = p2[1]; q[6] = p3[0]; q[7] = p3[1];
				FillGroundPoly(dl, q, 4, 0.03f, col, edge);
			}
		}
		else
		{
			const float s = (float)B.side;
			float p0[2], p1[2], p2[2], p3[2];
			AxisToWorld(B, 0.5f, -0.5f * s, p0); AxisToWorld(B, 0.5f, 4.5f * s, p1);
			AxisToWorld(B, 9.0f, 4.5f * s, p2); AxisToWorld(B, 9.0f, -0.5f * s, p3);
			q[0] = p0[0]; q[1] = p0[1]; q[2] = p1[0]; q[3] = p1[1]; q[4] = p2[0]; q[5] = p2[1]; q[6] = p3[0]; q[7] = p3[1];
			FillGroundPoly(dl, q, 4, 0.03f, col, edge);
		}
	}


	// ======================================================================
	// タイトル / 明るさ調整 / 難易度 / 物語 / エンディング(ImGuiのみで描画)
	//   操作: ↑↓←→ で選ぶ・調整, Enter で決定, Backspace で戻る
	// ======================================================================
	inline const char* StoryText(int page)
	{
		static const char* jp[] = {
			JP("かつて、この街の地下には巨大な排水網が広がっていた。\n今では、誰も近づかない。"),
			JP("ある夜、地下から「何かが這う音」がするという通報が相次いだ。\n調べるために、君はひとりで地下トンネルへ降りる。"),
			JP("入口は、背後で崩れ落ちた。\n壁いちめんに、白く太い糸が張りめぐらされている。"),
			JP("天井に、何かがいる。\n頭蓋骨の顔を持つ、無数の蜘蛛。"),
			JP("手元の灯りは、懐中電灯だけ。\n音を立てるな。見つかるな。\n生きて、地上へ戻れ。") };
		static const char* en[] = {
			"Beneath this town lies a vast network of old drains.\nNobody goes near it anymore.",
			"One night, reports came in of something crawling underground.\nYou descend into the tunnel alone.",
			"The entrance collapses behind you.\nThick white webs cover every wall.",
			"Something is on the ceiling.\nCountless spiders with skulls for faces.",
			"Your only light is a flashlight.\nMake no noise. Don't be seen.\nGet back to the surface alive." };
		return JpFont() ? jp[page % 5] : en[page % 5];
	}
	inline const char* EndingText(int page)
	{
		static const char* jp[] = {
			JP("所長の家の扉を押し開けると、冷たい風が頬を打った。\n――地上だ。"),
			JP("地の底で、巣がかすかに揺れている。\nあの子は今も、帰らない家族を待っているのかもしれない。"),
			JP("東の空が白み始めていた。\n地下で見たことは、誰にも話さない。\n――しずという名前だけを、胸にしまって。") };
		static const char* en[] = {
			"You push open the door of the director's house. A cold wind hits your face.\n-- The surface.",
			"Deep below, the nest sways faintly.\nPerhaps she is still waiting for a family that will never come home.",
			"The eastern sky begins to turn pale.\nYou will tell no one what you saw below.\n-- You keep only the name Shizu, close to your heart." };
		return JpFont() ? jp[page % 3] : en[page % 3];
	}

	// タイトル: 地下トンネルを奥へ進んでいく映像(3D の背景)の上に、暗闇からタイトルが浮かび上がる
	constexpr float kTitleLoop = kTitleLoopSec;     // 背景の映像の1周(秒)
	constexpr float kTitleReady = kTitleReadySec;   // ここまでで全部出そろう
	inline float TSm(float x) { x = x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); return x * x * (3.0f - 2.0f * x); }
	inline ImVec2 TextAt(ImDrawList* dl, ImFont* f, const char* t, float cx, float y, float size, ImU32 col)
	{
		const ImVec2 ts = f->CalcTextSizeA(size, FLT_MAX, 0.0f, t);
		dl->AddText(f, size, ImVec2(cx - ts.x * 0.5f, y), col, t);
		return ts;
	}
	inline void DrawTitleScreen(ImDrawList* dl, ImVec2 D, GameData& G)
	{
		const float t = G.stateTimer;
		const float u = std::fmod(G.titleCamT, kTitleLoop);
		// 暗さ: 最初は真っ暗 → 映像がフェードイン。映像の1周の継ぎ目も暗転でつなぐ
		const float startBlack = 1.0f - TSm(t / 3.2f);
		const float loopBlack = (std::max)(1.0f - TSm(u / 1.4f), TSm((u - (kTitleLoop - 1.4f)) / 1.4f));
		const float black = (std::max)(startBlack, G.titleCamT > kTitleLoop ? loopBlack : TSm((u - (kTitleLoop - 1.4f)) / 1.4f));
		dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, (int)(70 + 185 * black)));
		// 周りを暗く(ビネット)
		const ImU32 c0 = IM_COL32(0, 0, 0, 220), c1 = IM_COL32(0, 0, 0, 0);
		dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(D.x, D.y * 0.28f), c0, c0, c1, c1);
		dl->AddRectFilledMultiColor(ImVec2(0, D.y * 0.70f), D, c1, c1, c0, c0);
		dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(D.x * 0.22f, D.y), c0, c1, c1, c0);
		dl->AddRectFilledMultiColor(ImVec2(D.x * 0.78f, 0), D, c1, c0, c0, c1);
		DrawWebDeco(dl, ImVec2(D.x * 0.86f, D.y * 0.12f), D.y * 0.55f, 0.10f * TSm((t - 2.0f) / 3.0f), 0.0f);
		DrawWebDeco(dl, ImVec2(D.x * 0.06f, D.y * 0.95f), D.y * 0.36f, 0.07f * TSm((t - 2.0f) / 3.0f), 0.4f);

		// ---- タイトル: ゆっくりにじみ出て、ときどき蛍光灯のようにちらつく ----
		const bool jp = JpFont() != nullptr;
		ImFont* tf = jp ? (TitleFontJp() ? TitleFontJp() : UIFont()) : (TitleFontEn() ? TitleFontEn() : UIFont());
		const char* title = jp ? JP("廃地下トンネル") : "ABANDONED TUNNEL";
		const float a1 = TSm((t - 2.4f) / 2.6f);
		float flick = 1.0f, jit = 0.0f;
		{
			const float k = std::sin(t * 13.0f) * std::sin(t * 3.1f + 1.7f);
			if (t > 5.0f && k > 0.93f) { flick = 0.35f; jit = 3.0f * std::sin(t * 90.0f); }
		}
		const float tsz = jp ? D.y * 0.135f : D.y * 0.085f;
		const float ty = D.y * 0.30f;
		const float cx = D.x * 0.5f + jit;
		const float A = a1 * flick;
		// 赤いにじみ → 影 → 本体
		for (int i = 0; i < 6; ++i)
		{
			const float ang = i * 1.047f + t * 0.3f, r = 5.0f + 2.0f * std::sin(t * 1.3f + i);
			TextAt(dl, tf, title, cx + std::cos(ang) * r, ty + std::sin(ang) * r, tsz, IM_COL32(110, 0, 0, (int)(38 * A)));
		}
		TextAt(dl, tf, title, cx + 5, ty + 7, tsz, IM_COL32(0, 0, 0, (int)(230 * a1)));
		const ImVec2 ts = TextAt(dl, tf, title, cx, ty, tsz, IM_COL32(214, 204, 188, (int)(255 * A)));
		// 字の下から、血がしたたる
		if (a1 > 0.0f)
		{
			static const float fx[] = { 0.06f, 0.17f, 0.31f, 0.43f, 0.55f, 0.66f, 0.78f, 0.91f };
			static const float mx[] = { 0.22f, 0.10f, 0.34f, 0.15f, 0.27f, 0.08f, 0.40f, 0.18f };
			for (int i = 0; i < 8; ++i)
			{
				const float x = cx - ts.x * 0.5f + ts.x * fx[i];
				const float y0 = ty + ts.y * (jp ? 0.80f : 0.70f);
				const float grow = TSm((t - 3.4f - 0.45f * (i % 4)) / (2.5f + 0.4f * i));
				const float len = mx[i] * tsz * grow;
				if (len < 1.0f) continue;
				const float w = (3.0f + 1.6f * (i % 3)) * D.y / 1080.0f * 1.4f;
				dl->AddRectFilled(ImVec2(x - w * 0.5f, y0), ImVec2(x + w * 0.5f, y0 + len), IM_COL32(120, 6, 6, (int)(220 * a1)));
				dl->AddCircleFilled(ImVec2(x, y0 + len), w * 0.95f, IM_COL32(135, 8, 8, (int)(230 * a1)));
				// しずくが落ちる
				const float dt2 = std::fmod(t + i * 1.37f, 4.0f);
				if (grow >= 1.0f && dt2 < 1.0f)
					dl->AddCircleFilled(ImVec2(x, y0 + len + dt2 * dt2 * D.y * 0.35f), w * 0.7f, IM_COL32(135, 8, 8, (int)(200 * a1 * (1.0f - dt2))));
			}
		}
		// サブタイトル
		const float a2 = TSm((t - 4.2f) / 1.8f);
		ImFont* sf = jp ? (TitleFontJp() ? TitleFontJp() : UIFont()) : UIFont();
		TextAt(dl, sf, Tr(JP("― 奇妙な地底生物 ―"), "- STRANGE CREATURES OF THE DEEP -"), D.x * 0.5f + 3, ty + ts.y + D.y * 0.06f + 3, D.y * 0.045f, IM_COL32(0, 0, 0, (int)(220 * a2)));
		TextAt(dl, sf, Tr(JP("― 奇妙な地底生物 ―"), "- STRANGE CREATURES OF THE DEEP -"), D.x * 0.5f, ty + ts.y + D.y * 0.06f, D.y * 0.045f, IM_COL32(176, 150, 140, (int)(255 * a2)));

		// 操作の案内(出そろってから)
		const float a3 = TSm((t - kTitleReady + 0.6f) / 0.8f);
		if (a3 > 0.0f)
		{
			const bool pad = PadUsedRecently();
			const float blink = 0.55f + 0.45f * std::sin(t * 2.6f);
			TextCenter(dl, pad ? Tr(JP("A ボタンで はじめる"), "Press A") : Tr(JP("Enter で はじめる"), "Press ENTER"), D.y * 0.74f, 30, IM_COL32(220, 214, 205, (int)(255 * a3 * blink)));
			const ImU32 hc = IM_COL32(120, 120, 130, (int)(255 * a3));
			if (pad) TextCenter(dl, Tr(JP("左スティック 移動   右スティック 視点   LB 走る   B しゃがむ   Y ライト   A 回避   X 巣を切る   BACK 地図"), "L-stick move   R-stick look   LB run   B crouch   Y light   A dodge   X tear web   BACK map"), D.y - 46, 20, hc);
			else TextCenter(dl, Tr(JP("WASD 移動   Shift 走る   Ctrl しゃがむ   F ライト   Space 回避   E 巣を切る   M 地図"), "WASD move   Shift run   Ctrl crouch   F light   Space dodge   E tear web   M map"), D.y - 46, 20, hc);
		}
	}
	// 明るさ調整: 左の四角が「かろうじて見える」ところに合わせる
	inline void DrawBrightnessScreen(ImDrawList* dl, ImVec2 D, GameData& G)
	{
		dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, 255));
		TextCenter(dl, Tr(JP("明るさの調整"), "BRIGHTNESS"), D.y * 0.10f, 44, IM_COL32(230, 230, 230, 255));
		TextCenterLines(dl, Tr(JP("いちばん左の四角が、かろうじて見える明るさに合わせてください。\nこのゲームはとても暗いので、見えにくいと感じたら上げてください。"),
			"Adjust until the leftmost square is barely visible.\nThis game is very dark - raise it if you can't see."), D.y * 0.20f, 22, IM_COL32(170, 170, 175, 255));
		// 暗さのテストパターン(明るさ設定をかけたあとの色で描く)
		const int n = 8; const float sz = 84.0f, gap = 22.0f;
		float x0 = (D.x - (n * sz + (n - 1) * gap)) * 0.5f, y0 = D.y * 0.42f;
		for (int i = 0; i < n; ++i)
		{
			float v = 0.012f + 0.016f * i * (1.0f + 0.12f * i);          // 0.012 ... 暗い灰色
			float o = std::pow(v, 1.0f / G.brightness);
			int c = (int)(255.0f * (o > 1.0f ? 1.0f : o));
			ImVec2 a(x0 + i * (sz + gap), y0), b(a.x + sz, a.y + sz);
			dl->AddRectFilled(a, b, IM_COL32(c, c, c, 255));
		}
		// 暗がりの中の顔(これが見えるくらいが目安)
		ImVec2 fc(D.x * 0.5f, y0 + sz + 130);
		float vf = std::pow(0.030f, 1.0f / G.brightness); int fcol = (int)(255.0f * (vf > 1.0f ? 1.0f : vf));
		dl->AddCircleFilled(fc, 52, IM_COL32(fcol, fcol, fcol, 255));
		float ve = std::pow(0.008f, 1.0f / G.brightness); int ecol = (int)(255.0f * (ve > 1.0f ? 1.0f : ve));
		dl->AddCircleFilled(ImVec2(fc.x - 18, fc.y - 6), 9, IM_COL32(ecol, ecol, ecol, 255));
		dl->AddCircleFilled(ImVec2(fc.x + 18, fc.y - 6), 9, IM_COL32(ecol, ecol, ecol, 255));
		// ゲージ
		float w = 420, h = 12, bx = (D.x - w) * 0.5f, by = D.y * 0.84f;
		float k = (G.brightness - 0.6f) / 1.2f;
		dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + w, by + h), IM_COL32(60, 60, 66, 255));
		dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + w * k, by + h), IM_COL32(200, 200, 205, 255));
		char t[64]; snprintf(t, sizeof(t), "%.2f", G.brightness);
		TextCenter(dl, t, by + 20, 26, IM_COL32(210, 210, 215, 255));
		TextCenter(dl, Tr(JP("← →  で調整     Enter  で決定"), "LEFT/RIGHT adjust    ENTER ok"), D.y - 54, 22, IM_COL32(150, 150, 155, 255));
	}
	inline void DrawDifficultyScreen(ImDrawList* dl, ImVec2 D, GameData& G)
	{
		dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, 255));
		DrawWebDeco(dl, ImVec2(D.x * 0.9f, D.y * 0.1f), D.y * 0.5f, 0.10f, 0.2f);
		TextCenter(dl, Tr(JP("難易度"), "DIFFICULTY"), D.y * 0.12f, 46, IM_COL32(230, 230, 230, 255));
		const char* names[3] = { Tr(JP("やさしい"), "EASY"), Tr(JP("ふつう"), "NORMAL"), Tr(JP("むずかしい"), "HARD") };
		const char* desc[3] = {
			Tr(JP("見つかりにくく、足音も届きにくい。HP 4。ボスの攻撃の予告が長い。"), "Enemies notice you slowly. HP 4. Long boss warnings."),
			Tr(JP("標準。HP 3。"), "Standard. HP 3."),
			Tr(JP("敵が速く、すぐ気づく。HP 2。ボスの攻撃の予告が短い。巣を切るのに時間がかかる。"), "Faster, sharper enemies. HP 2. Short boss warnings. Webs take longer to tear.") };
		for (int i = 0; i < 3; ++i)
		{
			const bool sel = (G.menuIdx == i);
			float y = D.y * 0.34f + i * 120.0f;
			if (sel) dl->AddRectFilled(ImVec2(D.x * 0.22f, y - 14), ImVec2(D.x * 0.78f, y + 90), IM_COL32(60, 8, 8, 200), 6.0f);
			TextCenter(dl, names[i], y, sel ? 44.0f : 36.0f, sel ? IM_COL32(255, 235, 235, 255) : IM_COL32(150, 150, 155, 255));
			TextCenter(dl, desc[i], y + 54, 20, sel ? IM_COL32(210, 190, 190, 255) : IM_COL32(100, 100, 105, 255));
		}
		TextCenter(dl, Tr(JP("↑ ↓  で選ぶ     Enter  で決定     Backspace  で戻る"), "UP/DOWN select    ENTER ok    BACKSPACE back"), D.y - 54, 22, IM_COL32(150, 150, 155, 255));
	}
	inline void DrawStoryScreen(ImDrawList* dl, ImVec2 D, GameData& G)
	{
		dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, 255));
		const int page = G.storyPage; const float t = G.storyT;
		// 場面ごとの飾り: 巣 → 眼 など
		const float fade = (std::min)(1.0f, t / 1.2f);
		if (page >= 2) DrawWebDeco(dl, ImVec2(D.x * (page == 3 ? 0.5f : 0.85f), D.y * (page == 3 ? 0.35f : 0.2f)), D.y * (0.30f + 0.06f * page), 0.10f + 0.04f * fade, page * 0.7f);
		if (page == 3)
		{
			for (int k = 0; k < 7; ++k)       // 天井の無数の眼
			{
				float ex = D.x * (0.12f + 0.76f * std::fmod(k * 0.381f + 0.1f, 1.0f)), ey = D.y * (0.08f + 0.14f * std::fmod(k * 0.619f, 1.0f));
				float p = Pulse(t + k, 2.0f + k * 0.3f) * fade;
				for (float dx : { -9.0f, 9.0f }) { dl->AddCircleFilled(ImVec2(ex + dx, ey), 5.0f, IM_COL32(230, 20, 20, (int)(200 * p))); dl->AddCircleFilled(ImVec2(ex + dx, ey), 11.0f, IM_COL32(150, 0, 0, (int)(50 * p))); }
			}
		}
		if (page == 4)        // 懐中電灯の光の輪
		{
			float r = D.y * 0.18f * (0.9f + 0.1f * std::sin(t * 7.0f));
			for (int i = 0; i < 8; ++i) dl->AddCircleFilled(ImVec2(D.x * 0.5f, D.y * 0.28f), r * (1.0f - i * 0.1f), IM_COL32(240, 220, 170, (int)(10 * fade)));
		}
		const char* full = StoryText(page);
		int chars = (int)(t * 16.0f);
		std::string shown = Utf8Prefix(full, chars);
		TextCenterLines(dl, shown, D.y * 0.52f, 32, IM_COL32(225, 225, 225, (int)(255 * fade)));
		char pg[32]; snprintf(pg, sizeof(pg), "%d / %d", page + 1, StoryPageCount());
		dl->AddText(UIFont(), 18.0f, ImVec2(D.x - 90, D.y - 46), IM_COL32(110, 110, 115, 255), pg);
		if (std::fmod(G.time, 1.4f) < 0.9f) TextCenter(dl, Tr(JP("Enter: 次へ"), "ENTER: next"), D.y - 54, 20, IM_COL32(140, 140, 145, 255));
	}
	// 脱出エンディング: 暗闇から朝の光へ
	// ---------- ムービー: 上下の黒帯 + 字幕 ----------
	inline void DrawCinematicOverlay(ImDrawList* dl, const ImVec2& D, const GameData& G)
	{
		const float t = G.cine.t;
		const float bar = D.y * 0.115f * (std::min)(1.0f, t / 0.6f);
		dl->AddRectFilled(ImVec2(0, 0), ImVec2(D.x, bar), IM_COL32(0, 0, 0, 255));
		dl->AddRectFilled(ImVec2(0, D.y - bar), D, IM_COL32(0, 0, 0, 255));
		// 縁を暗く
		dl->AddRectFilledMultiColor(ImVec2(0, 0), D, IM_COL32(0, 0, 0, 90), IM_COL32(0, 0, 0, 90), IM_COL32(0, 0, 0, 160), IM_COL32(0, 0, 0, 160));
		const char* cap = nullptr; ImU32 col = IM_COL32(225, 225, 225, 255);
		if (G.cine.type == 1 && G.cineSpider.variant == 2)
		{
			if (t > 6.0f && t < 9.5f) cap = Tr(JP("…上のクモとは違う。大きい。"), "...not like the ones above. Bigger.");
			else if (t >= 9.5f && t < 13.0f) cap = Tr(JP("壁を這って……天井へ消えた。"), "It crawled up the wall... into the ceiling.");
		}
		else if (G.cine.type == 1)
		{
			if (t > 3.2f && t < 7.0f) cap = Tr(JP("…何かが、通り過ぎていった。"), "...something passed by.");
		}
		else if (G.cine.type == 3)
		{
			if (t > 0.6f && t < 4.0f) cap = Tr(JP("天井の巣が……蠢いている。"), "The nest above... is stirring.");
			else if (t >= 4.4f && t < 8.2f) cap = Tr(JP("――巣の主が、降りてくる。"), "The master of the nest descends.");
			else if (t >= 9.0f) { cap = Tr(JP("すべての頭蓋骨の母 ―― 恐怖の化身"), "Mother of all skulls - terror incarnate"); col = IM_COL32(235, 45, 35, 255); }
			if (t >= 9.0f && t < 10.2f)          // 咆哮の赤い脈打ち
			{
				const float a = (1.0f - (t - 9.0f) / 1.2f) * (0.6f + 0.4f * std::sin(t * 30.0f));
				dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(150, 0, 0, (int)(a * 110)));
			}
		}
		else if (G.cine.type == 2)
		{
			if (t > 1.6f && t < 4.4f) cap = Tr(JP("頭蓋骨が……動いている。"), "The skulls... they are moving.");
			else if (t >= 4.8f) { cap = Tr(JP("逃げろ!"), "RUN!"); col = IM_COL32(235, 50, 40, 255); }
		}
		if (G.cine.type == 4)                // プロローグ: 会話の字幕(話す人の名前つき)
		{
			const bool pad = PadUsedRecently();
			if (G.cine.phase == 1 && G.cine.step < kPrologueLines)
			{
				const NoteTexts::Line& ln = NoteTexts::Prologue(G.cine.step);
				const bool jp = JpFont() != nullptr;
				const char* who = jp ? ln.whoJp : ln.whoEn;
				const char* txt = jp ? ln.textJp : ln.textEn;
				const float bw = (std::min)(D.x * 0.82f, 1500.0f), bh = 150.0f;
				const ImVec2 b0((D.x - bw) * 0.5f, D.y - bar - bh - 18.0f), b1(b0.x + bw, b0.y + bh);
				dl->AddRectFilled(b0, b1, IM_COL32(8, 8, 10, 215), 8.0f);
				dl->AddRect(b0, b1, IM_COL32(120, 110, 90, 200), 8.0f, 0, 1.5f);
				ImFont* f = UIFont();
				const bool guard = std::strcmp(ln.whoEn, "Guard") == 0;
				dl->AddText(f, 26.0f, ImVec2(b0.x + 24, b0.y + 14), guard ? IM_COL32(240, 200, 120, 255) : IM_COL32(150, 200, 240, 255), who);
				dl->AddText(f, 30.0f, ImVec2(b0.x + 24, b0.y + 52), IM_COL32(235, 235, 235, 255), txt, nullptr, bw - 48.0f);
				const float blink = 0.5f + 0.5f * std::sin(t * 5.0f);
				dl->AddText(f, 18.0f, ImVec2(b1.x - 170, b1.y - 28), IM_COL32(170, 170, 170, (int)(120 + 120 * blink)),
					pad ? Tr(JP("A: 次へ"), "A: next") : Tr(JP("Enter: 次へ"), "Enter: next"));
			}
			if (G.cine.phase == 0 && t > 1.5f && t < 5.5f) cap = Tr(JP("――通報のあった、旧排水トンネル。"), "The old drainage tunnel, where the reports came from.");
			if (G.cine.phase == 2 && G.cine.t2 > 0.3f && G.cine.t2 < 3.0f) cap = Tr(JP("黄色いテープの先は、まっ暗だった。"), "Beyond the yellow tape, only darkness.");
			if (G.cine.phase == 3 && G.cine.t2 > 0.6f) { cap = Tr(JP("背後で、入口が崩れ落ちた――。"), "Behind me, the entrance collapsed."); col = IM_COL32(230, 200, 180, 255); }
			if (cap) TextCenter(dl, cap, D.y - bar - 56.0f, 32, col);
			if (t > 1.0f) TextCenter(dl, pad ? Tr(JP("B: スキップ"), "B: skip") : Tr(JP("Backspace: スキップ"), "Backspace: skip"), bar + 14.0f, 18, IM_COL32(150, 150, 160, 200));
		}
		else
		{
			if (cap) TextCenter(dl, cap, D.y - bar - 56.0f, 34, col);
			if (G.cine.skippable && t > 1.0f)
				TextCenter(dl, PadUsedRecently() ? Tr(JP("A: スキップ"), "A: skip") : Tr(JP("Enter / Space: スキップ"), "Enter / Space: skip"), bar + 14.0f, 18, IM_COL32(150, 150, 160, 200));
		}
		if (G.fade > 0.001f) dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, (int)(255 * (std::min)(1.0f, G.fade))));
	}
	// ---------- 回想に使う画像(Blender で FBX から描いた白黒の姿。色は描く時にかける) ----------
	//   0 村人(歩く a) 1 村人(歩く b) 2 しず(立つ・正面) 3 縄を引く人 4 アラクネ(正面) 5 アラクネ(横)   どれも横向きは「左向き」
	enum FbImage { FB_WALK_A, FB_WALK_B, FB_STAND, FB_PULL, FB_ARACHNE_FRONT, FB_ARACHNE_SIDE, FB_GIRL, FB_GIRL_SIDE,
		// 色つき(she.fbx = しず / undead_family.fbx = 村人 / arachne.fbx)と、背景の絵(地底の村 / 蜘蛛の祭壇)
		FB_SHE_FRONT, FB_SHE_BACK, FB_SHE_SIDE, FB_FAM_FRONT, FB_FAM_BACK, FB_FAM_SIDE, FB_AR_FRONT, FB_AR_SIDE, FB_BG_VILLAGE, FB_BG_SHRINE,
		FB_MAN_FRONT, FB_MAN_BACK, FB_MAN_SIDE,   // 名もない研究員たちの人影(police.fbx から)
		FB_YOUNG_FRONT, FB_YOUNG_BACK, FB_YOUNG_SIDE,   // 「私」若い頃(元研究員) : male_doctor
		FB_OLD_FRONT, FB_OLD_BACK, FB_OLD_SIDE,         // 「私」年老いた所長      : elderly_doctor
		FB_RES_FRONT, FB_RES_SIDE,                      // 所長の座を狙った、非道な優秀研究員 : scientist_character
		FB_WORDS_JP0, FB_WORDS_JP1, FB_WORDS_EN0, FB_WORDS_EN1,   // 壁に糸で書かれた文字(Tools/make_silk_words.py)
		FB_YOUNG_WALK, FB_YOUNG_TALK, FB_RES_WALK, FB_RES_TALK,   // 動き(コマ送り。横に並んだ絵。Tools/render_flipbook.py)
		FB_COUNT };
	// コマ送りの絵のコマ数(1 = 止まった絵)
	inline int FbFrames(int i)
	{
		switch (i) { case FB_YOUNG_WALK: case FB_RES_WALK: return 12; case FB_YOUNG_TALK: case FB_RES_TALK: return 10; default: return 1; }
	}
	struct FbImg { ImTextureID id = 0; float aspect = 1.0f; };
	inline FbImg* FbImages() { static FbImg imgs[FB_COUNT]; return imgs; }
	inline void SetFlashbackImage(int i, ImTextureID id, float aspect) { if (i >= 0 && i < FB_COUNT) { FbImages()[i].id = id; FbImages()[i].aspect = aspect; } }
	// 足もと(bottom)を基準に、高さ h で描く。flip で左右反転(右向きにする)。無ければ false
	inline bool FbDraw(ImDrawList* dl, int i, ImVec2 bottom, float h, ImU32 tint, bool flip = false)
	{
		const FbImg& im = FbImages()[i];
		if (!im.id) return false;
		const float w = h * im.aspect;
		const ImVec2 p0(bottom.x - w * 0.5f, bottom.y - h), p1(bottom.x + w * 0.5f, bottom.y);
		dl->AddImage(ImTextureRef(im.id), p0, p1, ImVec2(flip ? 1.0f : 0.0f, 0.0f), ImVec2(flip ? 0.0f : 1.0f, 1.0f), tint);
		return true;
	}

	// ---------- エンディング(地上のムービー): 字幕・崩落の土ぼこり・しずの面影・ゲームクリア ----------
	//   景色は SceneVisual が 3D で描く(EndingScene.h の時間割)。ここは画面の上に重ねるものだけ
	struct EndLine { float t0, t1; int style; const char* whoJp; const char* textJp; const char* whoEn; const char* textEn; };   // style 0 心の声 / 1 会話 / 2 語り / 3 しず
	inline const EndLine* EndingLines(int& n)
	{
		static const EndLine L[] = {
			{ 3.2f, 7.4f, 0, "", JP("……光だ。地上に、出られたんだ。"), "", "...Light. I made it out." },
			{ 13.6f, 18.2f, 0, "", JP("入口が……崩れた。\nもう誰も、あの地下へは入れない。"), "", "The entrance... collapsed.\nNo one will ever go down there again." },
			{ 18.4f, 22.6f, 0, "", JP("しず。\nあの子は今も、あの暗闇で家族を待っているんだろうか。"), "", "Shizu.\nIs she still waiting for her family, down in that darkness?" },
			{ 22.8f, 26.8f, 0, "", JP("所長との約束は守る。\nあの地下で見たことは、誰にも話さない。"), "", "I'll keep my promise to the director.\nI will tell no one what I saw down there." },
			{ 27.6f, 30.6f, 1, JP("警備員"), JP("おーい！ 無事だったか！ 乗ってくれ、送っていくよ！"), "Guard", "Hey! You made it! Get in, I'll drive you!" },
			{ 37.2f, 41.4f, 1, JP("警備員"), JP("……で、結局あの地下には、一体何があったんだ？"), "Guard", "...So. What on earth was down there?" },
			{ 41.6f, 43.8f, 1, JP("自分"), JP("…………"), "You", "......" },
			{ 44.0f, 47.0f, 1, JP("自分"), JP("知らないほうがいいさ。"), "You", "Better you don't know." },
			{ 47.2f, 51.6f, 1, JP("自分"), JP("言えば――また、奇妙な音が聞こえてくるかもしれない。"), "You", "If I told you... you might start hearing strange sounds too." },
			{ 52.4f, 57.6f, 2, "", JP("所長のことも、しずのことも、あの地下で起きたことも――\n何ひとつ、口にはしなかった。\nそれが、あの人との約束だから。"), "",
			  "Not the director, not Shizu, not what happened down there --\nI said nothing at all.\nBecause that was my promise to him." },
			{ 62.4f, 65.8f, 3, "", JP("……ありがとう。"), "", "...Thank you." },
		};
		n = (int)(sizeof(L) / sizeof(L[0]));
		return L;
	}
	// 世界の点 → 画面(見えなければ false)
	inline bool WorldToScreen(float x, float y, float z, ImVec2& out)
	{
		const Clip4 c = ToClip(x, y, z);
		if (c.w < 0.1f) return false;
		const ImVec2 D = ImGui::GetIO().DisplaySize;
		out = ImVec2((c.x / c.w * 0.5f + 0.5f) * D.x, (-c.y / c.w * 0.5f + 0.5f) * D.y);
		return true;
	}
	// ---------- 冒頭: 夕暮れ、タクシーでトンネルへ(景色は SceneVisual が描く) ----------
	inline void DrawArrivalOverlay(ImDrawList* dl, ImVec2 D, GameData& G)
	{
		static const EndLine L[] = {
			{ 1.8f, 7.0f, 2, "", JP("――町はずれの、旧排水トンネル。\n日が、暮れかけていた。"), "", "-- The old drainage tunnel, on the edge of town.\nThe sun was going down." },
			{ 9.6f, 12.6f, 1, JP("運転手"), JP("……お客さん、本当にここでいいんですか？"), "Driver", "...You sure this is the place?" },
			{ 12.8f, 16.8f, 1, JP("自分"), JP("ええ。調査の仕事でね。地下から「何かが這う音」がすると、通報があって。"), "You", "Yes. I'm here to investigate. Someone reported something crawling underground." },
			{ 17.0f, 20.6f, 1, JP("運転手"), JP("……気をつけてくださいよ。あのトンネル、昔からいい噂を聞かないんで。"), "Driver", "...Be careful. That tunnel's had a bad name for a long time." },
			{ 24.2f, 28.2f, 0, "", JP("……あれか。入口の奥に、灯りが見える。"), "", "...That's it. There's a light deep inside." },
			{ 29.0f, 32.4f, 0, "", JP("警備員が、中で待っていると聞いたが……。"), "", "They said a guard would be waiting inside..." },
		};
		const float t = G.cine.t;
		const bool jp = JpFont() != nullptr;
		ImFont* f = UIFont();
		const float bar = D.y * 0.115f;
		dl->AddRectFilled(ImVec2(0, 0), ImVec2(D.x, bar), IM_COL32(0, 0, 0, 255));
		dl->AddRectFilled(ImVec2(0, D.y - bar), D, IM_COL32(0, 0, 0, 255));
		for (const EndLine& ln : L)
		{
			if (t < ln.t0 || t > ln.t1) continue;
			const float a = (std::min)(1.0f, (t - ln.t0) / 0.5f) * (std::min)(1.0f, (ln.t1 - t) / 0.5f);
			const char* txt = jp ? ln.textJp : ln.textEn;
			const std::string shown = Utf8Prefix(txt, (int)((t - ln.t0) * 22.0f));
			if (ln.style == 1)
			{
				const float bw = (std::min)(D.x * 0.82f, 1500.0f), bh = 140.0f;
				const ImVec2 b0((D.x - bw) * 0.5f, D.y - bar - bh - 18.0f), b1(b0.x + bw, b0.y + bh);
				dl->AddRectFilled(b0, b1, IM_COL32(8, 8, 10, (int)(205 * a)), 8.0f);
				dl->AddRect(b0, b1, IM_COL32(120, 110, 90, (int)(200 * a)), 8.0f, 0, 1.5f);
				const bool driver = std::strcmp(ln.whoEn, "Driver") == 0;
				dl->AddText(f, 26.0f, ImVec2(b0.x + 24, b0.y + 14), driver ? IM_COL32(200, 220, 150, (int)(255 * a)) : IM_COL32(150, 200, 240, (int)(255 * a)), jp ? ln.whoJp : ln.whoEn);
				dl->AddText(f, 30.0f, ImVec2(b0.x + 24, b0.y + 52), IM_COL32(235, 235, 235, (int)(255 * a)), shown.c_str(), nullptr, bw - 48.0f);
			}
			else
			{
				const int lines = 1 + (int)std::count(txt, txt + std::strlen(txt), '\n');
				const float y0 = D.y - bar - 40.0f - 34.0f * 1.55f * (lines - 1) - 34.0f;
				TextCenterLines(dl, shown, y0 + 2.0f, 32, IM_COL32(0, 0, 0, (int)(170 * a)));
				TextCenterLines(dl, shown, y0, 32, IM_COL32(245, 238, 225, (int)(255 * a)));
			}
		}
		const bool pad = PadUsedRecently();
		if (t > 1.0f && t < Ending::kArrEnd - 1.6f)
			TextCenter(dl, pad ? Tr(JP("A: 次の場面へ　B: スキップ"), "A: next   B: skip") : Tr(JP("Enter: 次の場面へ　Backspace: スキップ"), "Enter: next   Backspace: skip"), bar * 0.5f - 10.0f, 18, IM_COL32(150, 150, 160, 200));
		if (G.fade > 0.001f) dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, (int)(255 * (std::min)(1.0f, G.fade))));
	}
	inline void DrawEndingScreen(ImDrawList* dl, ImVec2 D, GameData& G)
	{
		const float t = G.stateTimer;
		const Ending::Pose P = Ending::At(t);
		const bool jp = JpFont() != nullptr;
		ImFont* f = UIFont();
		if (t < Ending::kClearAt)
		{
			// ---- 入口が崩れた時の土ぼこり ----
			const float du = t - Ending::kCollapseAt;
			if (du > 0.0f && du < 5.0f)
			{
				for (int i = 0; i < 14; ++i)
				{
					const float ph = i * 0.73f, d0 = 0.15f * (i % 5);
					const float u = du - d0; if (u <= 0.0f) continue;
					const float wx = Ending::kPortalX + (float)((i * 37) % 9 - 4) * 0.55f, wz = Ending::kPortalZ + 1.0f + 0.35f * u * (1 + (i % 3));
					const float wy = 0.6f + 0.7f * u + 0.4f * std::sin(ph);
					ImVec2 c, c2;
					if (!WorldToScreen(wx, wy, wz, c) || !WorldToScreen(wx + 1.0f + 0.9f * u, wy, wz, c2)) continue;
					const float r = std::fabs(c2.x - c.x);
					const float a = (std::min)(1.0f, u * 2.0f) * (1.0f - u / (5.0f - d0)) * 0.5f;
					for (int k = 0; k < 4; ++k)
						dl->AddCircleFilled(c, r * (1.0f - 0.2f * k), IM_COL32(150, 132, 108, (int)(a * 40.0f)), 24);
				}
			}
			// ---- しずの面影(崩れた入口の前に、うっすらと) ----
			if (P.ghost > 0.001f)
			{
				ImVec2 foot, head;
				if (WorldToScreen(Ending::kGhostX, 0.0f, Ending::kGhostZ, foot) && WorldToScreen(Ending::kGhostX, Ending::kGhostH, Ending::kGhostZ, head))
				{
					const float h = foot.y - head.y;
					const float a = P.ghost * (0.55f + 0.08f * std::sin(t * 2.3f));
					const float sway = 2.0f * std::sin(t * 0.9f);
					for (int k = 0; k < 6; ++k)                    // やわらかな光
						dl->AddCircleFilled(ImVec2(foot.x, foot.y - h * 0.55f), h * (0.35f + 0.12f * k), IM_COL32(255, 244, 220, (int)(a * 16.0f)), 40);
					// 姿(白くすけた色で2回重ねて、ふちをにじませる)
					FbDraw(dl, FB_SHE_FRONT, ImVec2(foot.x + sway, foot.y), h, IM_COL32(235, 240, 255, (int)(a * 150.0f)));   // 白い着物の、幼いしず
					FbDraw(dl, FB_SHE_FRONT, ImVec2(foot.x + sway + 2.0f, foot.y - 2.0f), h * 1.02f, IM_COL32(255, 250, 235, (int)(a * 60.0f)));
					// 舞い上がる光の粒
					for (int i = 0; i < 18; ++i)
					{
						const float u = std::fmod(t * 0.25f + i * 0.137f, 1.0f);
						const float px = foot.x + (std::fmod(i * 0.618f, 1.0f) - 0.5f) * h * 0.7f + 6.0f * std::sin(t + i);
						const float py = foot.y - h * (0.1f + 1.2f * u);
						dl->AddCircleFilled(ImVec2(px, py), 1.5f + 1.5f * (i % 3), IM_COL32(255, 248, 225, (int)(a * 200.0f * std::sin(u * 3.14159f))));
					}
				}
			}
			// ---- 上下の黒帯 ----
			const float bar = D.y * 0.115f * P.bars;
			dl->AddRectFilled(ImVec2(0, 0), ImVec2(D.x, bar), IM_COL32(0, 0, 0, 255));
			dl->AddRectFilled(ImVec2(0, D.y - bar), D, IM_COL32(0, 0, 0, 255));
			// ---- 字幕 ----
			int n = 0; const EndLine* L = EndingLines(n);
			for (int i = 0; i < n; ++i)
			{
				const EndLine& ln = L[i];
				if (t < ln.t0 || t > ln.t1) continue;
				const float a = (std::min)(1.0f, (t - ln.t0) / 0.5f) * (std::min)(1.0f, (ln.t1 - t) / 0.5f);
				const char* txt = jp ? ln.textJp : ln.textEn;
				const std::string shown = Utf8Prefix(txt, (int)((t - ln.t0) * 22.0f));
				if (ln.style == 1)
				{	// 会話(名前つきの枠)
					const float bw = (std::min)(D.x * 0.82f, 1500.0f), bh = 140.0f;
					const ImVec2 b0((D.x - bw) * 0.5f, D.y - bar - bh - 18.0f), b1(b0.x + bw, b0.y + bh);
					dl->AddRectFilled(b0, b1, IM_COL32(8, 8, 10, (int)(200 * a)), 8.0f);
					dl->AddRect(b0, b1, IM_COL32(120, 110, 90, (int)(200 * a)), 8.0f, 0, 1.5f);
					const bool guard = std::strcmp(ln.whoEn, "Guard") == 0;
					dl->AddText(f, 26.0f, ImVec2(b0.x + 24, b0.y + 14), guard ? IM_COL32(240, 200, 120, (int)(255 * a)) : IM_COL32(150, 200, 240, (int)(255 * a)), jp ? ln.whoJp : ln.whoEn);
					dl->AddText(f, 30.0f, ImVec2(b0.x + 24, b0.y + 52), IM_COL32(235, 235, 235, (int)(255 * a)), shown.c_str(), nullptr, bw - 48.0f);
				}
				else if (ln.style == 2)        // 語り(画面のまん中に)
				{
					dl->AddRectFilled(ImVec2(0, D.y * 0.30f), ImVec2(D.x, D.y * 0.70f), IM_COL32(0, 0, 0, (int)(90 * a)));
					TextCenterLines(dl, shown, D.y * 0.37f, 32, IM_COL32(245, 240, 228, (int)(255 * a)));
				}
				else if (ln.style == 3)        // しずの声(小さく、白く)
					TextCenter(dl, jp ? ln.textJp : ln.textEn, D.y - bar - 70.0f, 34, IM_COL32(225, 235, 255, (int)(235 * a)));
				else                            // 心の声
				{
					// 影をつけて明るい景色の上でも読めるように
					const float y0 = D.y - bar - 40.0f - 34.0f * 1.55f * (float)std::count(txt, txt + std::strlen(txt), '\n') - 34.0f;
					TextCenterLines(dl, shown, y0 + 2.0f, 32, IM_COL32(0, 0, 0, (int)(170 * a)));
					TextCenterLines(dl, shown, y0, 32, IM_COL32(250, 246, 236, (int)(255 * a)));
				}
			}
			if (t > 3.0f && t < Ending::kClearAt - 2.0f)
				TextCenter(dl, PadUsedRecently() ? Tr(JP("A: 次の場面へ"), "A: next scene") : Tr(JP("Enter: 次の場面へ"), "Enter: next scene"), bar * 0.5f - 10.0f, 18, IM_COL32(150, 150, 160, 200));
			// ---- まぶしさ・最後の白 ----
			if (P.white > 0.001f) dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(255, 252, 245, (int)(255 * P.white)));
			return;
		}
		// ---- ゲームクリア ----
		const float u = t - Ending::kClearAt;
		const float a = (std::min)(1.0f, u / 1.5f);
		const int k = (int)(255 * (1.0f - (std::min)(1.0f, u / 3.0f)));                 // 白 → やわらかな朝の色
		dl->AddRectFilledMultiColor(ImVec2(0, 0), D, IM_COL32(150 + k * 105 / 255, 185 + k * 70 / 255, 220 + k * 35 / 255, 255), IM_COL32(150 + k * 105 / 255, 185 + k * 70 / 255, 220 + k * 35 / 255, 255),
			IM_COL32(250, 228 + k * 27 / 255, 196 + k * 59 / 255, 255), IM_COL32(250, 228 + k * 27 / 255, 196 + k * 59 / 255, 255));
		TextCenter(dl, Tr(JP("ゲームクリア"), "GAME CLEAR"), D.y * 0.28f + 3, 86, IM_COL32(60, 40, 20, (int)(120 * a)));
		TextCenter(dl, Tr(JP("ゲームクリア"), "GAME CLEAR"), D.y * 0.28f, 86, IM_COL32(255, 250, 240, (int)(255 * a)));
		TextCenter(dl, Tr(JP("約束は、守られた。"), "The promise was kept."), D.y * 0.28f + 112, 32, IM_COL32(70, 55, 40, (int)(255 * a)));
		char info[96]; snprintf(info, sizeof(info), "%s  HP %d/%d", G.difficulty == 0 ? "EASY" : (G.difficulty == 1 ? "NORMAL" : "HARD"), G.p.hp, G.p.maxHp);
		TextCenter(dl, info, D.y * 0.28f + 172, 22, IM_COL32(90, 75, 60, (int)(220 * a)));
		if (u > 2.0f) TextCenter(dl, PadUsedRecently() ? Tr(JP("START: タイトルへ戻る"), "START: back to title") : Tr(JP("R: タイトルへ戻る"), "Press R: back to title"),
			D.y * 0.78f, 26, IM_COL32(70, 60, 50, (int)(255 * (0.6f + 0.4f * std::sin(t * 3.0f)))));
	}


	// ---------- 回想: セピアの絵(図形 + FBX から描いた姿) + 語り。古いフィルムのちらつき・粒・縁の暗さ ----------
	inline void FlashbackArt(ImDrawList* dl, int panel, ImVec2 o, float W, float H, float t)
	{
		auto C = [](int r, int g, int b, float a = 1.0f) { return IM_COL32(r, g, b, (int)(255 * (a < 0 ? 0 : (a > 1 ? 1 : a)))); };
		const ImU32 ink = C(42, 30, 20), mid = C(96, 74, 50), pale = C(196, 170, 128), glow = C(236, 196, 120);
		auto P = [&](float x, float y) { return ImVec2(o.x + x * W, o.y + y * H); };
		auto mountains = [&](float base, ImU32 col) {
			const float xs[] = { 0, .12f, .22f, .35f, .47f, .6f, .72f, .86f, 1 }, ys[] = { .55f, .32f, .45f, .26f, .4f, .3f, .44f, .34f, .5f };
			for (int i = 0; i + 1 < 9; ++i)
				dl->AddQuadFilled(P(xs[i], ys[i] + base), P(xs[i + 1], ys[i + 1] + base), P(xs[i + 1], 1), P(xs[i], 1), col);
		};
		auto house = [&](float x, float y, float s, bool lit, bool broken) {
			dl->AddRectFilled(P(x - .03f * s, y - .05f * s), P(x + .03f * s, y), ink);
			if (!broken) dl->AddTriangleFilled(P(x - .042f * s, y - .05f * s), P(x + .042f * s, y - .05f * s), P(x, y - .09f * s), ink);
			else dl->AddTriangleFilled(P(x - .042f * s, y - .05f * s), P(x + .01f * s, y - .05f * s), P(x - .02f * s, y - .08f * s), ink);
			if (lit) dl->AddRectFilled(P(x - .01f * s, y - .035f * s), P(x + .008f * s, y - .018f * s), glow);
		};
		auto person = [&](float x, float y, float s, ImU32 col) {     // 立っている人の影
			dl->AddCircleFilled(P(x, y - .11f * s), .016f * W * s, col);
			dl->AddTriangleFilled(P(x - .022f * s, y), P(x + .022f * s, y), P(x, y - .095f * s), col);
		};
		auto torii = [&](float x, float y, float s, ImU32 col) {
			dl->AddRectFilled(P(x - .07f * s, y - .2f * s), P(x - .055f * s, y), col);
			dl->AddRectFilled(P(x + .055f * s, y - .2f * s), P(x + .07f * s, y), col);
			dl->AddRectFilled(P(x - .095f * s, y - .215f * s), P(x + .095f * s, y - .195f * s), col);
			dl->AddRectFilled(P(x - .08f * s, y - .17f * s), P(x + .08f * s, y - .16f * s), col);
		};
		auto web = [&](ImVec2 c, float R, ImU32 col) {
			for (int k = 0; k < 12; ++k) { const float a = k * 0.5236f; dl->AddLine(c, ImVec2(c.x + std::cos(a) * R, c.y + std::sin(a) * R), col, 1.5f); }
			for (int r = 1; r <= 6; ++r)
				for (int k = 0; k < 12; ++k)
				{
					const float a0 = k * 0.5236f, a1 = (k + 1) * 0.5236f, rr = R * r / 6.0f;
					dl->AddLine(ImVec2(c.x + std::cos(a0) * rr, c.y + std::sin(a0) * rr), ImVec2(c.x + std::cos(a1) * rr * 0.97f, c.y + std::sin(a1) * rr * 0.97f), col, 1.2f);
				}
		};
		auto candle = [&](float x, float y) {
			dl->AddRectFilled(P(x - .004f, y - .03f), P(x + .004f, y), pale);
			const float fl = 0.006f + 0.002f * std::sin(t * 13.0f + x * 50.0f);
			dl->AddCircleFilled(P(x, y - .038f), fl * W, glow);
			dl->AddCircleFilled(P(x, y - .038f), fl * W * 3.0f, C(236, 196, 120, 0.15f));
		};
		auto spiderGirl = [&](float x, float y, float s, ImU32 col, bool eyes) {
			for (int k = 0; k < 4; ++k)
				for (int sd = -1; sd <= 1; sd += 2)
				{
					const float a = 0.35f + k * 0.28f, sw = 0.01f * std::sin(t * 2.0f + k);
					const ImVec2 hip = P(x, y - .06f * s), knee = P(x + sd * (.07f + .03f * k) * s, y - (.2f - .03f * k + sw) * s), foot = P(x + sd * (.13f + .04f * k) * s, y + .02f * s);
					(void)a; dl->AddLine(hip, knee, col, 3.0f); dl->AddLine(knee, foot, col, 2.5f);
				}
			dl->AddCircleFilled(P(x, y - .05f * s), .045f * W * s, col);                      // 胴
			dl->AddTriangleFilled(P(x - .025f * s, y - .08f * s), P(x + .025f * s, y - .08f * s), P(x, y - .2f * s), col);   // 少女の上半身
			dl->AddCircleFilled(P(x, y - .22f * s), .02f * W * s, col);
			dl->AddRectFilled(P(x - .025f * s, y - .23f * s), P(x + .025f * s, y - .13f * s), col);  // 長い髪
			if (eyes) { dl->AddCircleFilled(P(x - .007f * s, y - .222f * s), 2.5f, C(220, 40, 30)); dl->AddCircleFilled(P(x + .007f * s, y - .222f * s), 2.5f, C(220, 40, 30)); }
		};
		switch (panel)
		{
		case 0:   // 夜の山あいの村
			dl->AddCircleFilled(P(.78f, .16f), .05f * W, pale); dl->AddCircleFilled(P(.79f, .155f), .046f * W, C(150, 124, 90));
			mountains(0.0f, mid); mountains(0.18f, ink);
			for (int i = 0; i < 7; ++i) house(.2f + i * .09f, .86f + .02f * std::sin(i * 2.1f), 1.0f + 0.2f * (i % 2), (i % 3) != 1, false);
			break;
		case 1:   // 地下の祭壇と鳥居、ろうそく
			dl->AddRectFilled(P(0, 0), P(1, 1), C(60, 44, 30));
			dl->AddEllipseFilled(P(.5f, .55f), ImVec2(.42f * W, .45f * H), C(30, 22, 15));
			FbDraw(dl, FB_ARACHNE_FRONT, P(.5f, .78f), .78f * H, C(110, 80, 55, 0.55f + 0.1f * std::sin(t * 0.8f)));   // 闇の奥の「女郎蜘蛛さま」
			torii(.5f, .82f, 1.6f, ink);
			dl->AddRectFilled(P(.42f, .74f), P(.58f, .82f), mid);                                 // 石の祭壇
			for (int i = 0; i < 5; ++i) candle(.36f + i * .07f, .86f);
			web(P(.5f, .2f), .16f * W, C(196, 170, 128, 0.45f));
			break;
		case 2:   // 提灯の行列が、白い着物の娘を送る
			mountains(0.05f, mid); dl->AddRectFilled(P(0, .8f), P(1, 1), ink);
			{
				const float hgt = .34f * H;
				const bool img = FbImages()[FB_WALK_A].id != 0;
				for (int i = 0; i < 5; ++i)               // 提灯を持つ村人たち(右へ歩く)
				{
					const float x = .10f + i * .115f + .01f * std::sin(t * 0.6f + i);
					if (!FbDraw(dl, (i % 2) ? FB_WALK_B : FB_WALK_A, P(x, .85f), hgt * (1.0f + 0.05f * (i % 3)), C(42, 30, 20), true)) person(x, .82f, 1.0f, ink);
					const ImVec2 lan = img ? ImVec2(P(x, .85f).x + hgt * 0.12f, P(x, .85f).y - hgt * 0.52f) : P(x + .02f, .72f);
					dl->AddLine(ImVec2(lan.x, lan.y - 0.03f * H), lan, ink, 1.5f);
					dl->AddCircleFilled(lan, .011f * W, glow);
					dl->AddCircleFilled(lan, .03f * W, C(236, 196, 120, 0.15f));
				}
				if (!FbDraw(dl, FB_GIRL_SIDE, P(.76f, .85f), hgt * 0.95f, C(240, 228, 205), true) && !FbDraw(dl, FB_WALK_A, P(.76f, .85f), hgt * 0.92f, C(240, 228, 205), true))      // 白い着物の娘
					person(.78f, .82f, 1.0f, C(230, 220, 200));
			}
			break;
		case 3:   // 縄で引かれる少女
			dl->AddRectFilled(P(0, 0), P(1, 1), C(70, 52, 36));
			dl->AddEllipseFilled(P(.5f, .6f), ImVec2(.4f * W, .4f * H), C(36, 26, 18));
			if (FbImages()[FB_STAND].id)
			{
				const float hgt = .42f * H;
				FbDraw(dl, FB_WALK_A, P(.30f, .88f), hgt * 1.05f, C(38, 27, 18));                  // 縄を引いて祭壇へ向かう村人(左へ)
				FbDraw(dl, FB_WALK_B, P(.20f, .88f), hgt * 1.08f, C(38, 27, 18));
				if (!FbDraw(dl, FB_GIRL, P(.64f, .88f), hgt * 0.95f, C(238, 226, 204))) FbDraw(dl, FB_STAND, P(.64f, .88f), hgt * 0.9f, C(238, 226, 204));                // うつむいて立ちすくむ、しず
				dl->AddBezierCubic(ImVec2(P(.30f, .88f).x - hgt * 0.08f, P(.30f, .88f).y - hgt * 0.5f), P(.42f, .80f), P(.52f, .66f),
					ImVec2(P(.64f, .88f).x, P(.64f, .88f).y - hgt * 0.48f), pale, 2.5f);           // 縄(しずの腰へ)
				if (std::fmod(t, 2.2f) < 1.6f) dl->AddCircleFilled(ImVec2(P(.64f, .88f).x + 2.0f, P(.64f, .88f).y - hgt * 0.83f), 2.2f, C(200, 200, 220));   // 涙
			}
			else
			{
				person(.36f, .84f, 1.3f, ink); person(.28f, .84f, 1.2f, ink);
				person(.6f, .84f, 1.0f, C(230, 220, 200));
				dl->AddBezierCubic(P(.38f, .74f), P(.46f, .80f), P(.52f, .70f), P(.6f, .76f), pale, 2.0f);
				if (std::fmod(t, 2.2f) < 1.6f) dl->AddCircleFilled(P(.615f, .71f), 2.0f, C(200, 200, 220));
			}
			break;
		case 4:   // 恨みが蜘蛛と結びつく
			dl->AddRectFilled(P(0, 0), P(1, 1), C(24, 16, 12));
			web(P(.5f, .45f), .34f * W, C(196, 170, 128, 0.5f + 0.2f * std::sin(t * 1.5f)));
			if (!FbDraw(dl, FB_ARACHNE_FRONT, P(.5f, .98f), .9f * H * (0.96f + 0.04f * std::sin(t * 1.1f)), C(120, 82, 56)))
				spiderGirl(.5f, .85f, 1.6f, C(10, 6, 4), true);
			break;
		case 5:   // 消えた村と、建ちはじめた施設。地の底で待つ彼女
			mountains(0.0f, mid);
			for (int i = 0; i < 4; ++i) house(.12f + i * .1f, .62f, 0.9f, false, true);
			dl->AddRectFilled(P(.62f, .45f), P(.86f, .62f), ink);                                 // 施設
			dl->AddLine(P(.66f, .45f), P(.66f, .2f), ink, 3.0f); dl->AddLine(P(.66f, .2f), P(.84f, .22f), ink, 3.0f);   // クレーン
			dl->AddRectFilled(P(0, .64f), P(1, 1), C(38, 28, 20));                                // 地下
			if (!FbDraw(dl, FB_ARACHNE_SIDE, P(.42f, .99f), .34f * H, C(70, 50, 34), true))
				spiderGirl(.45f, .95f, 0.9f, C(12, 8, 6), false);
			dl->AddLine(P(.45f, .76f), P(.45f, .64f), C(196, 170, 128, 0.35f), 1.0f);             // 見上げる
			break;
		case 6:   // 檻
			dl->AddRectFilled(P(0, 0), P(1, 1), C(52, 44, 36));
			dl->AddRectFilled(P(.3f, .1f), P(.7f, .2f), C(236, 230, 200, 0.6f));                  // 研究室の灯り
			if (!FbDraw(dl, FB_ARACHNE_SIDE, P(.5f, .9f), .6f * H, C(170, 130, 92)))
				spiderGirl(.5f, .85f, 1.2f, C(20, 14, 10), false);
			for (int i = 0; i <= 10; ++i) dl->AddRectFilled(P(.25f + i * .05f, .25f), P(.256f + i * .05f, .9f), ink);
			dl->AddRectFilled(P(.24f, .24f), P(.76f, .26f), ink); dl->AddRectFilled(P(.24f, .89f), P(.76f, .91f), ink);
			if (!FbDraw(dl, FB_WALK_A, P(.13f, .96f), .42f * H, C(30, 22, 16), true)) person(.15f, .92f, 1.3f, ink);   // 檻を見張る研究員
			if (!FbDraw(dl, FB_STAND, P(.87f, .96f), .42f * H, C(30, 22, 16))) person(.85f, .92f, 1.3f, ink);
			break;
		default:  // 赤い巣
			dl->AddRectFilled(P(0, 0), P(1, 1), C(40, 8, 6));
			web(P(.5f, .5f), .45f * W, C(170, 40, 30, 0.7f));
			for (int i = 0; i < 5; ++i) dl->AddCircleFilled(P(.2f + i * .15f, .88f), .02f * W, C(150, 130, 100, 0.8f));
			if (!FbDraw(dl, FB_ARACHNE_FRONT, P(.5f, .99f), .95f * H, C(200, 60, 45)))
				spiderGirl(.5f, .7f, 1.3f, C(8, 2, 2), true);
			break;
		}
	}
	// ---------- 回想(映画のように): 背景の絵をカメラがゆっくり動き、その中に FBX から描いた人物を立たせる ----------
	//   背景: 地底の村 / 蜘蛛の祭壇(縦長の絵の一部を、横長の画面に切り出して動かす)
	//   人物: しず(she.fbx)・村人(undead_family.fbx)・アラクネ。画面の中の位置(0〜1)と高さで置く
	struct FilmView { float cx, cy, w; };                 // 背景の絵のどこを見るか(中心 uv と、横幅 = 絵の横幅に対する割合)
	inline bool FilmBg(ImDrawList* dl, int img, ImVec2 o, float W, float H, FilmView v, ImU32 tint)
	{
		const FbImg& im = FbImages()[img];
		if (!im.id) return false;
		const float fa = W / H;
		float uw = (std::min)(1.0f, v.w);
		float vh = uw * im.aspect / fa;
		if (vh > 1.0f) { vh = 1.0f; uw = fa / im.aspect; }
		const float cx = std::clamp(v.cx, uw * 0.5f, 1.0f - uw * 0.5f), cy = std::clamp(v.cy, vh * 0.5f, 1.0f - vh * 0.5f);
		dl->AddImage(ImTextureRef(im.id), o, ImVec2(o.x + W, o.y + H), ImVec2(cx - uw * 0.5f, cy - vh * 0.5f), ImVec2(cx + uw * 0.5f, cy + vh * 0.5f), tint);
		return true;
	}
	// 背景の絵の uv を画面の位置へ(灯りのゆらぎなどを絵に合わせて置く)
	inline ImVec2 FilmPt(int img, ImVec2 o, float W, float H, FilmView v, float u, float vv)
	{
		const FbImg& im = FbImages()[img];
		const float fa = W / H;
		float uw = (std::min)(1.0f, v.w), vh = uw * im.aspect / fa;
		if (vh > 1.0f) { vh = 1.0f; uw = fa / im.aspect; }
		const float cx = std::clamp(v.cx, uw * 0.5f, 1.0f - uw * 0.5f), cy = std::clamp(v.cy, vh * 0.5f, 1.0f - vh * 0.5f);
		return ImVec2(o.x + (u - (cx - uw * 0.5f)) / uw * W, o.y + (vv - (cy - vh * 0.5f)) / vh * H);
	}
	inline FilmView FilmLerp(FilmView a, FilmView b, float k) { return { a.cx + (b.cx - a.cx) * k, a.cy + (b.cy - a.cy) * k, a.w + (b.w - a.w) * k }; }
	inline ImU32 FCol(float r, float g, float b, float a) { auto c8 = [](float x) { return (int)(255.0f * (x < 0 ? 0 : (x > 1 ? 1 : x))); }; return IM_COL32(c8(r), c8(g), c8(b), c8(a)); }
	// 人物: 画面の中の足もと(fx, fy: 0〜1)と高さ(fh: 画面の高さに対する割合)
	inline void FilmActor(ImDrawList* dl, int img, ImVec2 o, float W, float H, float fx, float fy, float fh, ImU32 tint, bool flip = false)
	{
		FbDraw(dl, img, ImVec2(o.x + fx * W, o.y + fy * H), fh * H, tint, flip);
	}
	// 動く人物(コマ送り)。anim の絵が無ければ still(止まった絵)で描く。fps = 1秒あたりのコマ
	inline void FilmActorAnim(ImDrawList* dl, int anim, int still, ImVec2 o, float W, float H, float fx, float fy, float fh, ImU32 tint, bool flip, float time, float fps)
	{
		const FbImg& im = FbImages()[anim];
		const int n = FbFrames(anim);
		if (!im.id || n <= 1) { FilmActor(dl, still, o, W, H, fx, fy, fh, tint, flip); return; }
		const int f = ((int)(time * fps)) % n;
		const float h = fh * H, w = h * im.aspect / (float)n;
		const ImVec2 b(o.x + fx * W, o.y + fy * H);
		const float u0 = (float)f / n, u1 = (float)(f + 1) / n;
		dl->AddImage(ImTextureRef(im.id), ImVec2(b.x - w * 0.5f, b.y - h), ImVec2(b.x + w * 0.5f, b.y), ImVec2(flip ? u1 : u0, 0.0f), ImVec2(flip ? u0 : u1, 1.0f), tint);
	}
	// 灯りのゆらめき(提灯・松明)
	inline void FilmGlow(ImDrawList* dl, ImVec2 p, float r, float t, float seed, ImU32 col)
	{
		const float f = 0.75f + 0.25f * std::sin(t * 9.0f + seed) * std::sin(t * 3.7f + seed * 2.0f);
		for (int i = 4; i >= 1; --i)
		{
			const ImU32 c = (col & 0x00FFFFFF) | ((ImU32)(((col >> 24) & 0xFF) * f * 0.22f / i) << 24);
			dl->AddCircleFilled(p, r * i * f, c, 32);
		}
	}
	// 人を包んでいく糸(中心から外へ伸びる放射状の糸と、ぐるぐる巻き)
	inline void FilmWebs(ImDrawList* dl, ImVec2 c, float R, float k, float t, ImU32 col)
	{
		if (k <= 0.0f) return;
		const int spokes = 14;
		for (int i = 0; i < spokes; ++i)
		{
			const float a = i * 6.2832f / spokes + 0.13f * std::sin(i * 3.1f);
			const float len = R * (0.55f + 0.45f * std::sin(i * 7.3f + 1.0f) * 0.5f + 0.25f) * std::clamp(k * 1.4f - i * 0.02f, 0.0f, 1.0f);
			dl->AddLine(c, ImVec2(c.x + std::cos(a) * len, c.y + std::sin(a) * len), col, 1.3f);
		}
		const int rings = (int)(k * 9.0f);
		for (int r = 1; r <= rings; ++r)
		{
			const float rr = R * r / 10.0f;
			for (int i = 0; i < spokes; ++i)
			{
				const float a0 = i * 6.2832f / spokes, a1 = (i + 1) * 6.2832f / spokes;
				const float sag = rr * 0.06f;
				const ImVec2 p0(c.x + std::cos(a0) * rr, c.y + std::sin(a0) * rr), p1(c.x + std::cos(a1) * rr, c.y + std::sin(a1) * rr);
				const ImVec2 m((p0.x + p1.x) * 0.5f - std::cos((a0 + a1) * 0.5f) * sag, (p0.y + p1.y) * 0.5f - std::sin((a0 + a1) * 0.5f) * sag);
				dl->AddBezierQuadratic(p0, m, p1, col, 1.0f);
			}
		}
		(void)t;
	}
	// 1場面ぶん。pt = その場面に入ってからの時間
	// 壁に糸で書かれた文字(日に日に増える)
	inline void FilmWallWords(ImDrawList* dl, ImVec2 o, float W, float H, float k, float t)
	{
		const char* jw[2] = { JP("かぞくに あいたい"), JP("わたしの からだを かえして") };
		const char* ew[2] = { "I want my family", "give my body back" };
		const bool jp = JpFont() != nullptr;
		const int img[2] = { jp ? FB_WORDS_JP0 : FB_WORDS_EN0, jp ? FB_WORDS_JP1 : FB_WORDS_EN1 };
		const int n = (int)(k * 16.0f);
		for (int i = 0; i <= n && i < 16; ++i)
		{
			const float x = 0.06f + std::fmod(i * 0.377f, 0.80f), y = 0.08f + std::fmod(i * 0.291f, 0.70f);
			const float sz = H * (0.035f + 0.02f * std::fmod(i * 0.53f, 1.0f));
			const float a = (std::min)(1.0f, k * 16.0f - i);          // 0→1: 左から糸が編まれていく
			if (a <= 0.0f) continue;
			const float sway = 0.6f + 0.4f * std::sin(t * 1.3f + i);   // 糸のきらめき
			const FbImg& im = FbImages()[img[i % 2]];
			if (im.id)
			{	// 糸で書かれた文字の絵(高さ sz の文字が、絵の高さの約 0.55)
				const float h = sz / 0.55f, w = h * im.aspect;
				const ImVec2 p0(o.x + x * W, o.y + y * H - h * 0.2f);
				dl->AddImage(ImTextureRef(im.id), p0, ImVec2(p0.x + w * a, p0.y + h), ImVec2(0, 0), ImVec2(a, 1), IM_COL32(235, 240, 250, (int)(255 * (0.75f + 0.25f * sway))));
			}
			else
				dl->AddText(UIFont(), sz, ImVec2(o.x + x * W, o.y + y * H), IM_COL32(225, 228, 235, (int)(150 * a * (0.8f + 0.2f * sway))), jp ? jw[i % 2] : ew[i % 2]);
		}
	}
	// 研究室(檻)。bars = 格子を描くか
	inline void FilmLab(ImDrawList* dl, ImVec2 o, float W, float H, float t, ImU32 top, ImU32 bottom, bool bars)
	{
		dl->AddRectFilledMultiColor(o, ImVec2(o.x + W, o.y + H), top, top, bottom, bottom);
		dl->AddRectFilled(ImVec2(o.x, o.y + H * 0.84f), ImVec2(o.x + W, o.y + H), IM_COL32(10, 14, 16, 255));
		for (int i = 0; i < 6; ++i) dl->AddRectFilled(ImVec2(o.x + W * (0.1f + i * 0.16f), o.y), ImVec2(o.x + W * (0.16f + i * 0.16f), o.y + H * 0.05f), IM_COL32(120, 170, 180, (int)(50 + 30 * std::sin(t * 7.0f + i))));
		if (!bars) return;
		for (int i = 0; i < 13; ++i)
		{
			const float x = o.x + W * (0.22f + i * 0.047f);
			dl->AddRectFilled(ImVec2(x, o.y + H * 0.10f), ImVec2(x + W * 0.006f, o.y + H * 0.86f), IM_COL32(30, 40, 44, 255));
		}
		dl->AddRectFilled(ImVec2(o.x + W * 0.21f, o.y + H * 0.08f), ImVec2(o.x + W * 0.80f, o.y + H * 0.11f), IM_COL32(30, 40, 44, 255));
	}
	// 懐中電灯の光の帯
	inline void FilmBeam(ImDrawList* dl, ImVec2 from, ImVec2 to, float w, int alpha)
	{
		const ImVec2 dir(to.x - from.x, to.y - from.y);
		const float L = std::sqrt(dir.x * dir.x + dir.y * dir.y) + 1e-3f;
		const ImVec2 nrm(-dir.y / L * w, dir.x / L * w);
		dl->AddTriangleFilled(from, ImVec2(to.x + nrm.x, to.y + nrm.y), ImVec2(to.x - nrm.x, to.y - nrm.y), IM_COL32(255, 230, 180, alpha));
	}
	// 1場面ぶん。pt = その場面に入ってからの時間
	inline bool FilmShot(ImDrawList* dl, int panel, ImVec2 o, float W, float H, float pt, float t)
	{
		if (!FbImages()[FB_BG_VILLAGE].id || !FbImages()[FB_BG_SHRINE].id || !FbImages()[FB_SHE_FRONT].id) return false;
		const float dur = 11.0f;
		const float k = TSm(pt / dur);
		auto fadeIn = [&](float a, float b) { return TSm((pt - a) / (b - a)); };
		const ImU32 TORCH = IM_COL32(255, 170, 80, 255);
		const ImU32 MAN = FCol(0.13f, 0.13f, 0.14f, 1);          // 人影(シルエット。暗い背景でも形がわかる濃さ)
		switch (panel)
		{
		case 0:   // 糸繰村: 岩に刻まれた大蜘蛛から、下の家々へ
		{
			const FilmView v = FilmLerp({ 0.5f, 0.14f, 1.0f }, { 0.5f, 0.58f, 0.92f }, k);
			FilmBg(dl, FB_BG_VILLAGE, o, W, H, v, FCol(0.92f, 0.88f, 0.84f, 1));
			const float tor[][2] = { { 0.135f, 0.125f }, { 0.255f, 0.66f }, { 0.39f, 0.655f }, { 0.36f, 0.91f }, { 0.53f, 0.91f }, { 0.20f, 0.86f } };
			for (int i = 0; i < 6; ++i) FilmGlow(dl, FilmPt(FB_BG_VILLAGE, o, W, H, v, tor[i][0], tor[i][1]), H * 0.03f, t, (float)i, TORCH);
			break;
		}
		case 1:   // 石段: 縄で引かれていく、しず
		{
			const FilmView v = FilmLerp({ 0.28f, 0.62f, 0.66f }, { 0.20f, 0.70f, 0.60f }, k);
			FilmBg(dl, FB_BG_VILLAGE, o, W, H, v, FCol(0.55f, 0.52f, 0.52f, 1));
			FilmGlow(dl, FilmPt(FB_BG_VILLAGE, o, W, H, v, 0.255f, 0.66f), H * 0.05f, t, 5.0f, TORCH);
			const float walk = pt / dur, sx = 0.86f - 0.50f * walk, fx = sx + 0.36f;
			const float bobS = 0.006f * std::fabs(std::sin(pt * 3.6f)), bobF = 0.006f * std::fabs(std::sin(pt * 3.6f + 1.4f));
			const ImVec2 hand(o.x + (fx - 0.06f) * W, o.y + (1.02f - 0.42f - bobF) * H), waist(o.x + (sx + 0.02f) * W, o.y + (1.0f - 0.36f - bobS) * H);
			dl->AddBezierQuadratic(hand, ImVec2((hand.x + waist.x) * 0.5f, (std::max)(hand.y, waist.y) + H * 0.05f), waist, IM_COL32(150, 120, 80, 255), 3.0f);
			FilmActor(dl, FB_SHE_SIDE, o, W, H, sx, 1.0f - bobS, 0.76f, FCol(0.90f, 0.88f, 0.88f, 1));
			FilmActor(dl, FB_FAM_SIDE, o, W, H, fx, 1.02f - bobF, 0.86f, FCol(0.40f, 0.36f, 0.33f, 1));
			break;
		}
		case 2:   // 祭壇の闇: 糸に包まれ、人ではないものに
		{
			const FilmView v = FilmLerp({ 0.50f, 0.68f, 0.80f }, { 0.50f, 0.66f, 0.62f }, k);
			const float dark = 0.50f - 0.25f * k;
			FilmBg(dl, FB_BG_SHRINE, o, W, H, v, FCol(dark, dark * 0.9f, dark * 1.05f, 1));
			const float pulse = 0.5f + 0.5f * std::sin(t * 2.2f);
			const ImVec2 eye = FilmPt(FB_BG_SHRINE, o, W, H, v, 0.5f, 0.735f);
			FilmGlow(dl, ImVec2(eye.x - H * 0.012f, eye.y), H * 0.012f * (0.8f + 0.4f * pulse), t, 7.0f, IM_COL32(255, 40, 30, 255));
			FilmGlow(dl, ImVec2(eye.x + H * 0.012f, eye.y), H * 0.012f * (0.8f + 0.4f * pulse), t, 8.0f, IM_COL32(255, 40, 30, 255));
			const float swap = TSm((pt - 5.5f) / 3.5f);
			FilmActor(dl, FB_SHE_BACK, o, W, H, 0.50f, 1.02f, 0.70f, FCol(0.70f - 0.3f * k, 0.66f - 0.3f * k, 0.70f - 0.25f * k, 1.0f - swap));
			FilmWebs(dl, ImVec2(o.x + 0.5f * W, o.y + 0.68f * H), H * 0.6f, TSm((pt - 0.6f) / 5.0f), t, IM_COL32(220, 220, 230, (int)(130 * (1.0f - 0.4f * swap))));
			FilmActor(dl, FB_AR_FRONT, o, W, H, 0.50f, 1.25f - 0.15f * swap, 1.05f * (0.7f + 0.3f * swap), FCol(0.85f, 0.55f, 0.52f, swap));
			break;
		}
		case 3:   // 村を襲う: 赤い村の上を、大きな影が横切る。村人は消えていく
		{
			const float sh = (pt > 1.0f && pt < 7.0f) ? 0.004f * std::sin(pt * 55.0f) : 0.0f;
			const FilmView v = FilmLerp({ 0.50f + sh, 0.80f, 0.85f }, { 0.48f + sh, 0.62f, 0.95f }, k);
			FilmBg(dl, FB_BG_VILLAGE, o, W, H, v, FCol(0.55f, 0.20f, 0.16f, 1));
			for (int i = 0; i < 5; ++i) FilmGlow(dl, ImVec2(o.x + W * (0.12f + i * 0.19f), o.y + H * (0.75f + 0.05f * std::sin(i * 2.0f))), H * 0.10f, t * 1.7f, (float)i, IM_COL32(255, 90, 40, 255));
			FilmActor(dl, FB_FAM_FRONT, o, W, H, 0.22f, 1.05f, 0.62f, FCol(0.30f, 0.20f, 0.18f, 1.0f - TSm((pt - 3.0f) / 2.0f)));
			const float cx = 1.15f - 1.2f * TSm((pt - 0.8f) / 9.0f);
			FilmActor(dl, FB_AR_SIDE, o, W, H, cx, 1.0f, 1.05f, FCol(0.32f, 0.08f, 0.07f, 1));
			break;
		}
		case 4:   // 長い時のあと: 真っ暗な地下を、懐中電灯ひとつで進む「私」
		{
			const FilmView v = FilmLerp({ 0.45f, 0.30f, 0.80f }, { 0.40f, 0.36f, 0.72f }, k);
			FilmBg(dl, FB_BG_VILLAGE, o, W, H, v, FCol(0.20f, 0.20f, 0.23f, 1));
			const float mx = 0.80f - 0.35f * (pt / dur);
			const float bob = 0.005f * std::fabs(std::sin(pt * 3.4f));
			FilmBeam(dl, ImVec2(o.x + (mx - 0.03f) * W, o.y + 0.58f * H), ImVec2(o.x + (mx - 0.55f) * W, o.y + 0.75f * H), H * 0.18f, 38);
			FilmActorAnim(dl, FB_YOUNG_WALK, FB_YOUNG_SIDE, o, W, H, mx, 1.0f - bob * 0.3f, 0.74f, FCol(0.42f, 0.40f, 0.38f, 1), false, pt, 11.0f);   // 若い頃の「私」(歩く)
			break;
		}
		case 5:   // 奇妙な祭壇の前で、眠りにつく
		{
			const FilmView v = FilmLerp({ 0.50f, 0.62f, 0.95f }, { 0.50f, 0.66f, 0.80f }, k);
			const float dim = 0.30f - 0.18f * TSm((pt - 5.0f) / 4.0f);
			FilmBg(dl, FB_BG_SHRINE, o, W, H, v, FCol(dim, dim, dim * 1.1f, 1));
			FilmGlow(dl, ImVec2(o.x + 0.24f * W, o.y + 0.86f * H), H * 0.05f * (1.0f - TSm((pt - 6.0f) / 3.0f)), t, 3.0f, TORCH);   // ランプがひとつ
			FilmActor(dl, FB_YOUNG_BACK, o, W, H, 0.30f, 1.03f, 0.68f, FCol(dim * 1.3f, dim * 1.25f, dim * 1.2f, 1));
			break;
		}
		case 6:   // 少女の声: 闇の奥に「彼女」がいる(目を閉じたまま)
		{
			const FilmView v = FilmLerp({ 0.50f, 0.66f, 0.78f }, { 0.50f, 0.64f, 0.66f }, k);
			FilmBg(dl, FB_BG_SHRINE, o, W, H, v, FCol(0.22f, 0.21f, 0.26f, 1));
			const float a = fadeIn(2.5f, 7.0f);
			FilmActor(dl, FB_AR_FRONT, o, W, H, 0.55f, 0.98f, 0.92f, FCol(0.55f, 0.55f, 0.65f, a));
			FilmActor(dl, FB_YOUNG_BACK, o, W, H, 0.20f, 1.10f, 0.95f, FCol(0.16f, 0.16f, 0.18f, 1));   // 手前の「私」(暗がり)
			break;
		}
		case 7:   // 閉じこめて、ひそかに研究
		{
			FilmLab(dl, o, W, H, t, IM_COL32(18, 30, 34, 255), IM_COL32(6, 10, 12, 255), false);
			FilmActor(dl, FB_AR_SIDE, o, W, H, 0.52f + 0.02f * k, 0.92f, 0.78f, FCol(0.55f, 0.68f, 0.72f, 1));
			for (int i = 0; i < 13; ++i)
			{
				const float x = o.x + W * (0.22f + i * 0.047f);
				dl->AddRectFilled(ImVec2(x, o.y + H * 0.10f), ImVec2(x + W * 0.006f, o.y + H * 0.86f), IM_COL32(30, 40, 44, 255));
			}
			{	// 左から歩いてきて、檻の前で立ち止まる
				const float walkK = TSm(pt / 4.0f);
				if (pt < 4.0f) FilmActorAnim(dl, FB_YOUNG_WALK, FB_YOUNG_SIDE, o, W, H, -0.12f + 0.24f * walkK, 1.02f, 0.80f, FCol(0.52f, 0.60f, 0.64f, 1), true, pt, 11.0f);
				else FilmActor(dl, FB_YOUNG_SIDE, o, W, H, 0.12f, 1.02f, 0.80f, FCol(0.52f, 0.60f, 0.64f, 1), true);
			}
			break;
		}
		case 8:   // 話さない・目を開けない・食べない(皿は手つかずのまま)
		{
			FilmLab(dl, o, W, H, t, IM_COL32(14, 24, 28, 255), IM_COL32(5, 8, 10, 255), false);
			FilmActor(dl, FB_AR_FRONT, o, W, H, 0.55f, 0.95f, 0.80f, FCol(0.50f, 0.60f, 0.65f, 1));
			dl->AddEllipseFilled(ImVec2(o.x + 0.36f * W, o.y + 0.86f * H), ImVec2(W * 0.04f, H * 0.012f), IM_COL32(150, 150, 140, 255));
			dl->AddCircleFilled(ImVec2(o.x + 0.36f * W, o.y + 0.85f * H), H * 0.012f, IM_COL32(120, 90, 60, 255));
			for (int i = 0; i < 13; ++i)
			{
				const float x = o.x + W * (0.22f + i * 0.047f);
				dl->AddRectFilled(ImVec2(x, o.y + H * 0.10f), ImVec2(x + W * 0.006f, o.y + H * 0.86f), IM_COL32(30, 40, 44, 255));
			}
			FilmActorAnim(dl, FB_YOUNG_TALK, FB_YOUNG_FRONT, o, W, H, 0.88f, 1.03f, 0.82f, FCol(0.50f, 0.58f, 0.62f, 1), false, pt, 8.0f);   // 話しかける(返事はない)
			break;
		}
		case 9:   // 壁の糸の文字が、日に日に増えていく。彼女は泣いている
		{
			FilmLab(dl, o, W, H, t, IM_COL32(16, 22, 26, 255), IM_COL32(5, 7, 9, 255), false);
			FilmWallWords(dl, o, W, H, TSm((pt - 0.5f) / 8.5f), t);
			FilmActor(dl, FB_AR_SIDE, o, W, H, 0.55f, 0.94f, 0.80f, FCol(0.48f, 0.56f, 0.62f, 1));
			const float tear = std::fmod(pt, 2.2f) / 2.2f;
			dl->AddCircleFilled(ImVec2(o.x + 0.505f * W, o.y + (0.40f + 0.12f * tear) * H), H * 0.006f, IM_COL32(200, 225, 255, (int)(220 * (1.0f - tear))));
			break;
		}
		case 10:  // 祭壇へ戻り、古文書を読む
		{
			const FilmView v = FilmLerp({ 0.50f, 0.70f, 0.74f }, { 0.50f, 0.66f, 0.62f }, k);
			FilmBg(dl, FB_BG_SHRINE, o, W, H, v, FCol(0.45f, 0.42f, 0.40f, 1));
			FilmGlow(dl, ImVec2(o.x + 0.40f * W, o.y + 0.62f * H), H * 0.06f, t, 2.0f, IM_COL32(255, 200, 120, 255));
			FilmActor(dl, FB_YOUNG_BACK, o, W, H, 0.42f, 1.04f, 0.74f, FCol(0.55f, 0.50f, 0.45f, 1));
			FilmActor(dl, FB_SHE_FRONT, o, W, H, 0.72f, 1.0f, 0.62f, FCol(0.70f, 0.70f, 0.75f, 0.35f * fadeIn(4.0f, 8.0f)));   // 古文書の中の、村の娘
			break;
		}
		case 11:  // 一時の家族: あたたかい灯りのもとで、そばにいる
		{
			FilmLab(dl, o, W, H, t, IM_COL32(48, 34, 22, 255), IM_COL32(14, 9, 6, 255), false);
			FilmGlow(dl, ImVec2(o.x + 0.50f * W, o.y + 0.45f * H), H * 0.12f, t, 1.0f, IM_COL32(255, 190, 110, 255));
			FilmActor(dl, FB_AR_SIDE, o, W, H, 0.62f, 0.95f, 0.78f, FCol(0.95f, 0.78f, 0.62f, 1));
			FilmActor(dl, FB_SHE_FRONT, o, W, H, 0.62f, 0.90f, 0.46f, FCol(1.0f, 0.95f, 0.88f, 0.22f * fadeIn(3.0f, 7.0f)));   // 本当は、ただの娘
			FilmActorAnim(dl, FB_YOUNG_TALK, FB_YOUNG_FRONT, o, W, H, 0.30f, 1.02f, 0.80f, FCol(0.95f, 0.80f, 0.66f, 1), false, pt, 7.0f);   // 語りかける
			break;
		}
		case 12:  // 所長に。研究は雇った研究員たちへ(冷たい研究室、檻、人影がいくつも)
		{
			FilmLab(dl, o, W, H, t, IM_COL32(18, 30, 34, 255), IM_COL32(6, 10, 12, 255), false);
			FilmActor(dl, FB_AR_SIDE, o, W, H, 0.50f, 0.92f, 0.78f, FCol(0.55f, 0.68f, 0.72f, 1));
			for (int i = 0; i < 13; ++i)
			{
				const float x = o.x + W * (0.22f + i * 0.047f);
				dl->AddRectFilled(ImVec2(x, o.y + H * 0.10f), ImVec2(x + W * 0.006f, o.y + H * 0.86f), IM_COL32(30, 40, 44, 255));
			}
			// 去っていく年老いた「私」(遠くの扉の光)
			const float leave = TSm((pt - 1.0f) / 4.5f);
			dl->AddRectFilled(ImVec2(o.x + 0.03f * W, o.y + 0.30f * H), ImVec2(o.x + 0.09f * W, o.y + 0.84f * H), IM_COL32(200, 200, 180, (int)(70 * (1.0f - leave))));
			FilmActor(dl, FB_OLD_BACK, o, W, H, 0.06f, 0.84f, 0.42f, FCol(0.30f, 0.30f, 0.30f, 1.0f - leave));
			// 入れかわりに、研究員たちが檻を囲む。先頭は、所長の座を狙う優秀な男(薬びんを手に、笑っている)
			const float in = fadeIn(3.5f, 6.0f);
			const float enter = TSm((pt - 3.5f) / 3.5f);                // 右から歩いて入ってくる
			if (pt < 7.0f) FilmActorAnim(dl, FB_RES_WALK, FB_RES_SIDE, o, W, H, 1.12f - 0.28f * enter, 1.03f, 0.78f, FCol(0.06f, 0.07f, 0.08f, in), false, pt, 11.0f);   // ほかの研究員たち(暗がりの白衣)
			else FilmActor(dl, FB_RES_SIDE, o, W, H, 0.84f, 1.03f, 0.78f, FCol(0.06f, 0.07f, 0.08f, in));
			FilmActor(dl, FB_RES_FRONT, o, W, H, 0.96f, 1.08f, 0.90f, FCol(0.05f, 0.06f, 0.07f, in));
			FilmActorAnim(dl, FB_RES_TALK, FB_RES_FRONT, o, W, H, 0.20f, 1.04f, 0.86f, FCol(0.60f, 0.72f, 0.70f, in), false, pt, 8.0f);   // 所長の座を狙う男(薬びんを手に、笑いながら)
			break;
		}
		case 13:  // 過ち: 赤い闇。研究員たちは倒れ、「私」は逃げる
		{
			dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), IM_COL32(26, 3, 3, 255));
			const float z = TSm(pt / 6.0f);
			const float sh = 0.004f * std::sin(pt * 47.0f) * z;
			FilmActor(dl, FB_AR_FRONT, o, W, H, 0.5f + sh, 1.10f + 0.30f * z, 1.1f + 0.7f * z, FCol(0.95f, 0.35f, 0.30f, TSm(pt / 1.2f)));
			const float fall = TSm((pt - 2.0f) / 2.5f);
			FilmActor(dl, FB_RES_FRONT, o, W, H, 0.18f, 1.04f + 0.6f * fall, 0.82f, FCol(0.45f, 0.18f, 0.16f, 1.0f - fall));   // あの男も
			FilmActor(dl, FB_RES_SIDE, o, W, H, 0.84f, 1.03f + 0.6f * fall, 0.80f, FCol(0.02f, 0.0f, 0.0f, 1.0f - fall));
			const float run = TSm((pt - 5.5f) / 4.0f);
			FilmActor(dl, FB_OLD_SIDE, o, W, H, 0.70f + 0.45f * run, 1.03f, 0.70f, FCol(0.40f, 0.14f, 0.12f, fadeIn(5.0f, 5.8f)), true);   // 逃げる年老いた「私」
			const float p = 0.5f + 0.5f * std::sin(t * 3.0f);
			dl->AddRectFilledMultiColor(o, ImVec2(o.x + W, o.y + H), IM_COL32(120, 0, 0, (int)(40 * p)), IM_COL32(120, 0, 0, (int)(40 * p)), IM_COL32(0, 0, 0, 160), IM_COL32(0, 0, 0, 160));
			break;
		}
		default:  // 14: 娘、しずへ(闇の中に、白い着物の娘がぼんやりと立つ)
		{
			dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), IM_COL32(4, 4, 6, 255));
			FilmGlow(dl, ImVec2(o.x + 0.5f * W, o.y + 0.55f * H), H * 0.20f, t * 0.3f, 1.0f, IM_COL32(170, 180, 210, 255));
			FilmActor(dl, FB_SHE_FRONT, o, W, H, 0.56f, 0.98f, 0.80f, FCol(0.85f, 0.86f, 0.92f, 0.75f * fadeIn(1.0f, 5.0f)));
			FilmActor(dl, FB_OLD_BACK, o, W, H, 0.24f, 1.10f, 0.86f, FCol(0.22f, 0.22f, 0.26f, fadeIn(0.0f, 2.5f)));   // 年老いた「私」が、娘を見つめる
			break;
		}
		}
		return true;
	}
	inline void DrawFlashback(ImDrawList* dl, const ImVec2& D, const GameData& G)
	{
		const float t = G.cine.t, pt = G.cine.t2;
		dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, 255));
		ImFont* f = UIFont();
		const bool jp = JpFont() != nullptr;
		if (G.cine.phase == 0 && FbImages()[FB_BG_VILLAGE].id && FbImages()[FB_BG_SHRINE].id && FbImages()[FB_SHE_FRONT].id)
		{
			// 映画のような回想: 上下に黒い帯、画面いっぱいの場面、下の帯に語り
			const int panel = G.cine.step;
			const float barT = D.y * 0.08f, barB = D.y * 0.17f;
			const ImVec2 o(0.0f, barT);
			const float W = D.x, H = D.y - barT - barB;
			dl->PushClipRect(o, ImVec2(o.x + W, o.y + H), true);
			FilmShot(dl, panel, o, W, H, pt, t);
			// フィルムの粒・ちらつき・周りの暗さ
			unsigned seed = (unsigned)(t * 24.0f) * 2654435761u;
			for (int i = 0; i < 110; ++i)
			{
				seed = seed * 1664525u + 1013904223u; const float rx = (seed >> 8) / 16777216.0f;
				seed = seed * 1664525u + 1013904223u; const float ry = (seed >> 8) / 16777216.0f;
				dl->AddCircleFilled(ImVec2(o.x + rx * W, o.y + ry * H), 1.1f, IM_COL32(255, 240, 220, 22));
			}
			const float flick = 0.05f + 0.04f * std::sin(t * 37.0f) * std::sin(t * 11.0f);
			dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), IM_COL32(0, 0, 0, (int)(255 * flick)));
			const ImU32 v0 = IM_COL32(0, 0, 0, 200), v1 = IM_COL32(0, 0, 0, 0);
			dl->AddRectFilledMultiColor(o, ImVec2(o.x + W * 0.18f, o.y + H), v0, v1, v1, v0);
			dl->AddRectFilledMultiColor(ImVec2(o.x + W * 0.82f, o.y), ImVec2(o.x + W, o.y + H), v1, v0, v0, v1);
			dl->AddRectFilledMultiColor(ImVec2(o.x, o.y + H * 0.75f), ImVec2(o.x + W, o.y + H), v1, v1, v0, v0);
			dl->PopClipRect();
			// 場面の切りかわり: 黒から浮かび上がり、終わりぎわに暗くなる
			const float a = (std::max)(1.0f - TSm(pt / 1.2f), TSm((pt - 10.2f) / 0.8f));
			dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), IM_COL32(0, 0, 0, (int)(255 * a)));
			// 語り(1字ずつ)
			const NoteTexts::Panel& p = NoteTexts::Flashback(panel);
			const std::string shown = Utf8Prefix(jp ? p.jp : p.en, (int)((pt - 0.6f) * 16.0f));
			const ImU32 tc = (panel == kFlashbackPanels - 1) ? IM_COL32(230, 70, 55, 255) : IM_COL32(226, 218, 204, 255);
			TextCenterLines(dl, shown, D.y - barB + D.y * 0.018f, 28, tc);
			if (std::fmod(G.time, 1.4f) < 0.9f)
				dl->AddText(UIFont(), 18.0f, ImVec2(D.x - 190, D.y - 34), IM_COL32(150, 140, 125, 255), PadUsedRecently() ? Tr(JP("A: 次へ"), "A: next") : Tr(JP("Enter: 次へ"), "Enter: next"));
		}
		else if (G.cine.phase == 0)
		{
			const int panel = (std::min)(G.cine.step, 7);
			const float W = (std::min)(D.x * 0.78f, D.y * 1.2f), H = W * 0.5f;
			const ImVec2 o((D.x - W) * 0.5f, D.y * 0.08f);
			dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), IM_COL32(150, 124, 90, 255));             // 紙の地
			dl->PushClipRect(o, ImVec2(o.x + W, o.y + H), true);
			FlashbackArt(dl, panel, o, W, H, t);
			// 古いフィルム: 粒・縦の傷・ちらつき・縁の暗さ
			unsigned seed = (unsigned)(t * 24.0f) * 2654435761u;
			for (int i = 0; i < 140; ++i)
			{
				seed = seed * 1664525u + 1013904223u; const float rx = (seed >> 8) / 16777216.0f;
				seed = seed * 1664525u + 1013904223u; const float ry = (seed >> 8) / 16777216.0f;
				dl->AddCircleFilled(ImVec2(o.x + rx * W, o.y + ry * H), 1.0f, IM_COL32(20, 14, 10, 90));
			}
			if (((unsigned)(t * 24.0f) % 7u) < 2u) { const float sx = o.x + std::fmod(t * 333.0f, W); dl->AddLine(ImVec2(sx, o.y), ImVec2(sx, o.y + H), IM_COL32(220, 200, 160, 70), 1.0f); }
			const float flick = 0.08f + 0.06f * std::sin(t * 37.0f) * std::sin(t * 11.0f);
			dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), IM_COL32(30, 20, 10, (int)(255 * flick)));
			dl->AddRectFilledMultiColor(o, ImVec2(o.x + W, o.y + H * 0.35f), IM_COL32(0, 0, 0, 120), IM_COL32(0, 0, 0, 120), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0));
			dl->AddRectFilledMultiColor(ImVec2(o.x, o.y + H * 0.65f), ImVec2(o.x + W, o.y + H), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 140), IM_COL32(0, 0, 0, 140));
			dl->PopClipRect();
			const float fadeIn = (std::min)(1.0f, pt / 0.8f);
			dl->AddRectFilled(o, ImVec2(o.x + W, o.y + H), IM_COL32(0, 0, 0, (int)(255 * (1.0f - fadeIn))));
			// 語り(1字ずつ)
			const NoteTexts::Panel& p = NoteTexts::Flashback(panel);
			const std::string shown = Utf8Prefix(jp ? p.jp : p.en, (int)(pt * 16.0f));
			const ImU32 tc = (panel == kFlashbackPanels - 1) ? IM_COL32(236, 232, 245, 255) : (panel == 13 ? IM_COL32(230, 70, 55, 255) : IM_COL32(226, 214, 190, 255));
			TextCenterLines(dl, shown, o.y + H + D.y * 0.06f, 30, tc);
			if (std::fmod(G.time, 1.4f) < 0.9f)
				TextCenter(dl, PadUsedRecently() ? Tr(JP("A: 次へ"), "A: next") : Tr(JP("Enter: 次へ"), "Enter: next"), D.y - 50, 18, IM_COL32(150, 140, 125, 255));
		}
		else
		{
			const float a = (std::min)(1.0f, pt / 1.2f);
			TextCenter(dl, Tr(JP("自分"), "You"), D.y * 0.42f, 22, IM_COL32(150, 200, 240, (int)(255 * a)));
			TextCenter(dl, Tr(JP("「……誰にも話さない。それが、あの人との約束だ。」"),
				"\"...I won't tell anyone. That's my promise to him.\""), D.y * 0.48f, 30, IM_COL32(235, 235, 235, (int)(255 * a)));
		}
		(void)f;
	}
	// ---------- メモを読む画面(ゲームは止まっている) ----------
	inline void DrawNoteOverlay(ImDrawList* dl, const ImVec2& D, const GameData& G)
	{
		const NoteTexts::Note& n = NoteTexts::Get(G.reading);
		const bool jp = JpFont() != nullptr;
		dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, 170));
		const float w = (std::min)(D.x * 0.62f, 980.0f), h = (std::min)(D.y * 0.84f, 860.0f);
		const ImVec2 p0((D.x - w) * 0.5f, (D.y - h) * 0.5f), p1(p0.x + w, p0.y + h);
		dl->AddRectFilled(ImVec2(p0.x + 8, p0.y + 10), ImVec2(p1.x + 8, p1.y + 10), IM_COL32(0, 0, 0, 120), 4.0f);   // 影
		dl->AddRectFilled(p0, p1, IM_COL32(214, 204, 178, 255), 4.0f);                                             // 古い紙
		dl->AddRectFilledMultiColor(p0, p1, IM_COL32(120, 95, 60, 40), IM_COL32(120, 95, 60, 10), IM_COL32(90, 60, 40, 70), IM_COL32(90, 60, 40, 30));   // しみ
		ImFont* f = UIFont();
		dl->AddText(f, 34.0f, ImVec2(p0.x + 44, p0.y + 36), IM_COL32(60, 30, 25, 255), jp ? n.titleJp : n.titleEn);
		dl->AddLine(ImVec2(p0.x + 40, p0.y + 84), ImVec2(p1.x - 40, p0.y + 84), IM_COL32(90, 60, 50, 160), 1.5f);
		dl->AddText(f, 27.0f, ImVec2(p0.x + 44, p0.y + 104), IM_COL32(35, 28, 24, 255), jp ? n.bodyJp : n.bodyEn, nullptr, w - 88.0f);
		int cnt = 0; for (int i = 0; i < kNoteCount; ++i) if (G.notesRead & (1u << i)) ++cnt;
		char buf[64]; snprintf(buf, sizeof(buf), "%d / %d", cnt, kNoteCount);
		dl->AddText(f, 20.0f, ImVec2(p0.x + 44, p1.y - 40), IM_COL32(90, 70, 60, 220), buf);
		const char* close = PadUsedRecently() ? Tr(JP("X / B: 閉じる"), "X / B: close") : Tr(JP("E / Enter: 閉じる"), "E / Enter: close");
		const ImVec2 cs = f->CalcTextSizeA(20.0f, FLT_MAX, 0.0f, close);
		dl->AddText(f, 20.0f, ImVec2(p1.x - 44 - cs.x, p1.y - 40), IM_COL32(90, 70, 60, 220), close);
	}
	// ---------- 捕食: ゆっくり食べられる(約12秒)。赤い縁・まばたき・噛まれる時の閃光・暗転・文字 ----------
	inline void DrawDevourOverlay(ImDrawList* dl, const ImVec2& D, const GameData& G)
	{
		const float t = G.stateTimer;
		auto sm = [](float x) { x = x < 0 ? 0 : (x > 1 ? 1 : x); return x * x * (3.0f - 2.0f * x); };
		// 赤い縁(じわじわ濃く)
		const float vig = (std::min)(1.0f, t / 7.0f);
		dl->AddRectFilledMultiColor(ImVec2(0, 0), D, IM_COL32(140, 0, 0, (int)(vig * 140)), IM_COL32(140, 0, 0, (int)(vig * 140)),
			IM_COL32(70, 0, 0, (int)(vig * 235)), IM_COL32(70, 0, 0, (int)(vig * 235)));
		// まぶた: だんだん重くなり、ときどきまばたきをする
		float lid = 0.78f * sm((t - 3.5f) / 5.0f);
		const float blinkAt[3] = { 2.4f, 4.2f, 5.6f };
		for (float b : blinkAt) { const float d = (t - b) / 0.32f; if (d > 0.0f && d < 1.0f) lid = (std::max)(lid, std::sin(d * 3.14159f) * 0.9f); }
		if (lid > 0.001f)
		{
			const float h = D.y * 0.5f * lid;
			dl->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(D.x, h), IM_COL32(0, 0, 0, 255), IM_COL32(0, 0, 0, 255), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0));
			dl->AddRectFilledMultiColor(ImVec2(0, D.y - h), D, IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 0), IM_COL32(0, 0, 0, 255), IM_COL32(0, 0, 0, 255));
		}
		// 噛まれた瞬間の赤い閃光
		const float bites[3] = { kDevourBite1, kDevourBite2, kDevourBite3 };
		for (float b : bites) { const float d = (t - b) / 0.7f; if (d > 0.0f && d < 1.0f) dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(200, 0, 0, (int)((1.0f - d) * (1.0f - d) * 200))); }
		// 暗転
		const float fade = sm((t - kDevourFadeStart) / (kDevourFadeEnd - kDevourFadeStart));
		dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, (int)(fade * 255)));
		if (t > kDevourTextAt)
		{
			const float a = sm((t - kDevourTextAt) / 1.2f);
			TextCenter(dl, Tr(JP("食べられてしまった…"), "YOU WERE DEVOURED"), D.y * 0.40f, 60, IM_COL32(255, 255, 255, (int)(a * 255)));
		}
		if (t > kDevourRetryAt)
			TextCenter(dl, (PadUsedRecently() ? Tr(JP("START でやり直す"), "Press START to retry") : Tr(JP("R キーでやり直す"), "Press R to retry")), D.y * 0.40f + 84, 28, IM_COL32(230, 230, 230, 255));
	}

	// 隠れ場所の火のまわりの、やわらかな光のにじみ(壁の向こうの火には出さない)
	inline void DrawFireGlow(ImDrawList* dl, GameData& G, LevelData& L, float time)
	{
		for (const FireDef& f : L.fires)
		{
			const float dx = f.x - G.p.x, dz = f.z - G.p.z, d = std::sqrt(dx * dx + dz * dz);
			if (d > 16.0f || (d > 2.0f && !StealthImpl::HasLOS(G.p.x, G.p.z, f.x, f.z))) continue;
			float b, jx, jy, jz; FireFlicker(time, f.phase, b, jx, jy, jz);
			ImVec2 c, c2;
			const float fy = f.y + kFireFlameY + 0.02f;
			if (!WorldToScreen(f.x + jx, fy, f.z + jz, c) || !WorldToScreen(f.x + jx + 0.5f, fy, f.z + jz, c2)) continue;
			const float r = std::fabs(c2.x - c.x) + 2.0f;                 // 0.5m ぶんの大きさ
			const float a = b * (std::min)(1.0f, 3.0f / (d + 0.5f));
			for (int k = 0; k < 5; ++k)
				dl->AddCircleFilled(c, r * (0.25f + 0.22f * k), IM_COL32(255, 150, 60, (int)(a * (26 - 4 * k))), 32);
			dl->AddCircleFilled(c, r * 0.07f, IM_COL32(255, 230, 170, (int)(a * 120)), 16);
		}
	}
	inline void DrawGameUI(float& diffuseMul, float& ambientMul)
	{
		LevelData& L = Level(); GameData& G = Game();
		ImGuiIO& io = ImGui::GetIO();
		ImVec2 D = io.DisplaySize;
		ImDrawList* dl = ImGui::GetForegroundDrawList();

		// ---------- タイトル → 明るさ → 難易度 → 物語 / エンディング(全画面) ----------
		switch (G.state)
		{
		case GameState::Title:      DrawTitleScreen(dl, D, G); return;
		case GameState::Brightness: DrawBrightnessScreen(dl, D, G); return;
		case GameState::Difficulty: DrawDifficultyScreen(dl, D, G); return;
		case GameState::Story:      DrawStoryScreen(dl, D, G); return;
		case GameState::GameClear:  DrawEndingScreen(dl, D, G); return;
		default: break;
		}
		if (G.state == GameState::Cinematic && G.cine.type == 5) { DrawFlashback(dl, D, G); return; }
		if (G.state == GameState::Cinematic && G.cine.type == 6) { DrawArrivalOverlay(dl, D, G); return; }   // 冒頭: タクシーでトンネルへ
		if (G.state == GameState::Cinematic) { DrawCinematicOverlay(dl, D, G); return; }
		if (G.state == GameState::Playing || G.state == GameState::Devoured || (G.state == GameState::Cinematic && G.cine.type != 5 && G.cine.type != 6))
			DrawFireGlow(ImGui::GetBackgroundDrawList(), G, L, FireTime());
		if (G.state == GameState::Playing && G.reading >= 0) { DrawNoteOverlay(dl, D, G); return; }

		// ---------- 全体マップ(Mキー) ----------
		if (G.showMap)
		{
			float x0 = 1e9f, z0 = 1e9f, x1 = -1e9f, z1 = -1e9f;
			for (size_t i = 0; i < L.walk.size(); ++i)
			{
				if (i < G.seen.size() && !G.seen[i]) continue;
				x0 = (std::min)(x0, L.walk[i].x0); z0 = (std::min)(z0, L.walk[i].z0);
				x1 = (std::max)(x1, L.walk[i].x1); z1 = (std::max)(z1, L.walk[i].z1);
			}
			if (x1 > x0)
			{
				float s = (std::min)((D.x * 0.7f) / (x1 - x0), (D.y * 0.7f) / (z1 - z0));
				if (s > 14.0f) s = 14.0f;
				ImVec2 c(D.x * 0.5f, D.y * 0.5f);
				dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, 190));
				DrawMapContent(dl, c, (x0 + x1) * 0.5f, (z0 + z1) * 0.5f, s);
				char t[96]; if (JpFont()) snprintf(t, sizeof(t), JP("地図 - %s   (M: 閉じる)"), StageName(L.name)); else snprintf(t, sizeof(t), "MAP - %s   (M: close)", L.name.c_str());
				TextCenter(dl, t, 24, 26, IM_COL32(255, 255, 255, 255));
				TextCenter(dl, Tr(JP("緑: 隠れ場所(敵は入れない)   黄色の線: クモの巣(E長押しで切る)   赤い輪: 天井のクモ"), "green: player-only hideout   yellow line: web (hold E)   hollow red: spider on ceiling"),
					D.y - 40, 18, IM_COL32(190, 200, 190, 255));
			}
		}

		// ---------- HUD ----------
		{
			char t[128];
			if (JpFont()) snprintf(t, sizeof(t), JP("ステージ %d / %d   %s"), L.stage + 1, StageCount(), StageName(L.name));
			else snprintf(t, sizeof(t), "STAGE %d / %d   %s", L.stage + 1, StageCount(), L.name.c_str());
			dl->AddText(UIFont(), 24.0f, ImVec2(20, 20), IM_COL32(230, 230, 230, 255), t);
			dl->AddText(UIFont(), 22.0f, ImVec2(20, D.y - 44), IM_COL32(200, 200, 200, 255),
				G.p.crouching ? Tr(JP("[しゃがみ]"), "[CROUCH]") : (G.p.flashlight ? Tr(JP("[ライト ON]"), "[LIGHT ON]") : Tr(JP("[ライト OFF]"), "[LIGHT OFF]")));
			if (G.p.crouching) dl->AddText(UIFont(), 22.0f, ImVec2(160, D.y - 44), IM_COL32(200, 200, 200, 255), G.p.flashlight ? Tr(JP("[ライト ON]"), "[LIGHT ON]") : Tr(JP("[ライト OFF]"), "[LIGHT OFF]"));
			if (!G.showMap) dl->AddText(UIFont(), 20.0f, ImVec2(D.x - 150, D.y - 42), IM_COL32(150, 150, 155, 200), PadUsedRecently() ? Tr(JP("BACK: 地図"), "BACK: map") : Tr(JP("M: 地図"), "M: map"));

			if (G.state == GameState::Playing && G.reading < 0 && G.monoNote >= 0)          // メモを読んだあとの、主人公のひとこと
			{
				const NoteTexts::Comment& cm = NoteTexts::CommentFor(G.monoNote);
				const float a = (std::min)(1.0f, (std::min)(G.monoT / 0.4f, (5.5f - G.monoT) / 0.8f));
				TextCenter(dl, Tr(JP("自分"), "You"), D.y * 0.80f, 20, IM_COL32(150, 200, 240, (int)(255 * (a < 0 ? 0 : a))));
				TextCenter(dl, Tr(cm.jp, cm.en), D.y * 0.80f + 28, 28, IM_COL32(235, 235, 235, (int)(255 * (a < 0 ? 0 : a))));
			}
			if (G.state == GameState::Playing && Level().isHouse && G.reading < 0)             // 責任者の家: 目的
			{
				const bool done = Level().flashbackNote >= 0 && (G.notesRead & (1u << Level().flashbackNote));
				if (!done) TextCenter(dl, Tr(JP("目的: 所長の記録を調べる"), "Objective: examine the director's records"), D.y * 0.09f, 22, IM_COL32(220, 205, 170, 220));
			}
			if (G.state == GameState::Playing && G.reading < 0 && G.noteNear >= 0)          // メモが近くにある
			{
				const bool rd = (G.notesRead & (1u << Level().notes[G.noteNear].id)) != 0;
				const char* tx = PadUsedRecently() ? (rd ? Tr(JP("X: メモをもう一度読む"), "X: read the note again") : Tr(JP("X: メモを読む"), "X: read the note"))
					: (rd ? Tr(JP("E: メモをもう一度読む"), "E: read the note again") : Tr(JP("E: メモを読む"), "E: read the note"));
				TextCenter(dl, tx, D.y * 0.62f, 28, IM_COL32(235, 225, 190, 255));
			}
			if (G.state == GameState::Playing && StealthImpl::InBlockedZone(G.p.x, G.p.z))     // 隠れ場所の中
			{
				const float pulse = 0.75f + 0.25f * std::sin(G.time * 2.2f);
				TextCenter(dl, Tr(JP("【 隠れ場所 】  ここには敵は入ってこられない"), "[ HIDEOUT ]  enemies cannot enter"), D.y * 0.16f, 28, IM_COL32(110, 240, 200, (int)(255 * pulse)));
			}
			if (G.state == GameState::Playing && !G.boss.active && (G.maxAware > 0.01f || G.anyChase))    // 発見度メーター(いちばん気づいている敵)
			{
				float w = 220, h = 10, x = (D.x - w) * 0.5f, y = D.y - 70, a = G.maxAware;
				dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(0, 0, 0, 160));
				ImU32 col = a < 0.5f ? IM_COL32(230, 210, 60, 255) : IM_COL32(235, 50, 40, 255);
				dl->AddRectFilled(ImVec2(x, y), ImVec2(x + w * a, y + h), col);
				dl->AddRect(ImVec2(x, y), ImVec2(x + w, y + h), IM_COL32(200, 200, 200, 200));
				if (G.anyChase) TextCenter(dl, Tr(JP("!! 逃げろ !!"), "!! RUN !!"), y - 30, 28, IM_COL32(235, 50, 40, 255));
			}
			// クモの巣: 切れる巣が近くにある時の案内 / 絡まっている時の表示
			if (G.state == GameState::Playing && G.webNear >= 0)
			{
				const WebDef& w = L.webs[G.webNear];
				TextCenter(dl, Tr(JP("E 長押し: 蜘蛛の巣を切る(音が出る)"), "Hold E: tear the web (noisy)"), D.y * 0.62f, 26, IM_COL32(235, 235, 225, 255));
				float bw = 220, bh = 10, bx = (D.x - bw) * 0.5f, by = D.y * 0.62f + 40;
				float k = (std::min)(1.0f, w.cut / (std::max)(G.webCutTime, 0.01f));
				dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw, by + bh), IM_COL32(0, 0, 0, 160));
				dl->AddRectFilled(ImVec2(bx, by), ImVec2(bx + bw * k, by + bh), IM_COL32(230, 230, 215, 255));
				dl->AddRect(ImVec2(bx, by), ImVec2(bx + bw, by + bh), IM_COL32(200, 200, 200, 200));
			}
			if (G.state == GameState::Playing && G.p.webT > 0.0f && !G.boss.active)
				TextCenter(dl, Tr(JP("糸がからまる…"), "Stuck in web..."), D.y * 0.74f, 22, IM_COL32(220, 225, 235, 200));
		}

		// ---------- ボス戦のHUD ----------
		if (G.boss.active && G.state == GameState::Playing)
		{
			DrawBossOverlay(dl);
			const PlayerState& P = G.p;
			// HP(丸)
			for (int i = 0; i < P.maxHp; ++i)
			{
				ImVec2 c(D.x * 0.5f - (P.maxHp - 1) * 18.0f + i * 36.0f, D.y - 110);
				dl->AddCircleFilled(c, 11, i < P.hp ? IM_COL32(220, 40, 40, 255) : IM_COL32(40, 20, 20, 200));
				dl->AddCircle(c, 11, IM_COL32(230, 230, 230, 220), 0, 2.0f);
			}
			// (回避のゲージは出さない。回避そのものは Space / A でできる。待ち時間は自分の感覚で)
			// 警告文
			const bool tg = G.boss.phase == BossPhase::TelegraphGrab, tt = G.boss.phase == BossPhase::TelegraphThread;
			if (tg) TextCenter(dl, G.boss.side > 0 ? Tr(JP("掴み!  >>  左へよけろ"), "GRAB  >>  dodge LEFT") : Tr(JP("掴み!  <<  右へよけろ"), "GRAB  <<  dodge RIGHT"), D.y * 0.22f, 32, IM_COL32(255, 70, 60, 255));
			else if (tt) TextCenter(dl, Tr(JP("糸!  赤い線から離れろ"), "THREAD!  leave the red lanes"), D.y * 0.22f, 32, IM_COL32(255, 150, 60, 255));
			else if (G.boss.phase == BossPhase::Intro) TextCenter(dl, Tr(JP("!! 逃げろ !!"), "!! RUN !!"), D.y * 0.22f, 44, IM_COL32(235, 50, 40, 255));
			if (P.slowT > 0.0f) TextCenter(dl, Tr(JP("糸にからまった!"), "ENTANGLED"), D.y * 0.30f, 26, IM_COL32(230, 230, 230, 230));
		}
		if (G.state == GameState::Playing && G.p.hurtT > 0.0f)          // 被弾の赤い縁
		{
			float k = (std::min)(1.0f, G.p.hurtT / 0.6f);
			dl->AddRectFilledMultiColor(ImVec2(0, 0), D, IM_COL32(200, 0, 0, (int)(110 * k)), IM_COL32(200, 0, 0, (int)(110 * k)),
				IM_COL32(200, 0, 0, (int)(40 * k)), IM_COL32(200, 0, 0, (int)(40 * k)));
		}

		// ---------- 演出 ----------
		if (G.state == GameState::Devoured) DrawDevourOverlay(dl, D, G);
		else if (G.state == GameState::StageClear)
		{
			float a = (std::min)(1.0f, G.stateTimer / 1.2f);
			dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, (int)(a * 255)));
			TextCenter(dl, Tr(JP("ステージクリア"), "STAGE CLEAR"), D.y * 0.45f, 52, IM_COL32(255, 255, 255, (int)(a * 255)));
		}
		else if (G.state == GameState::GameClear)
		{
			dl->AddRectFilled(ImVec2(0, 0), D, IM_COL32(0, 0, 0, 230));
			TextCenter(dl, Tr(JP("脱出成功"), "YOU ESCAPED"), D.y * 0.40f, 64, IM_COL32(255, 255, 255, 255));
			if (G.stateTimer > 2.0f) TextCenter(dl, (PadUsedRecently() ? Tr(JP("START でもう一度"), "Press START to play again") : Tr(JP("R キーでもう一度"), "Press R to play again")), D.y * 0.40f + 90, 28, IM_COL32(230, 230, 230, 255));
		}

		// ---------- デバッグパネル ----------
		ImGui::SetNextWindowPos(ImVec2(20, 60), ImGuiCond_FirstUseEver);
		ImGui::SetNextWindowCollapsed(true, ImGuiCond_FirstUseEver);
		PanelFont panelFont;
		ImGui::Begin(JP("デバッグ"));
		ImGui::Text(JP("クモ: %d匹  発見度 %.2f  最短 %.1fm  追跡中:%d"), (int)G.enemies.size(), G.maxAware, G.nearestDist, (int)G.anyChase);
		ImGui::Text(JP("難易度: %d  明るさ %.2f"), G.difficulty, G.brightness);
		ImGui::Text(JP("プレイヤー: %.1f, %.1f  音の大きさ %.1f"), G.p.x, G.p.z, G.p.noiseRadius);
		ImGui::TextUnformatted(JP("WASD 移動  Shift 走る  Ctrl しゃがむ  F ライト  M 地図  Space 回避  E 巣を切る"));
		ImGui::TextUnformatted(JP("Tab: フリーカメラ  ESC: マウス切替  R: やり直し"));
		ImGui::TextUnformatted(PadConnected() ? JP("コントローラー: 接続中 (左スティック移動 / 右スティック視点 / LB走る / B屈む / Y灯り / A回避 / X糸切り / START・BACK)") : JP("コントローラー: 未接続"));
		ImGui::SeparatorText(JP("ライティング"));
		ImGui::SliderFloat(JP("環境光レベル"), &L.ambientLevel, 0.0f, 1.0f);
		ImGui::SliderFloat(JP("日光の強さ"), &diffuseMul, 0.0f, 3.0f);
		ImGui::SliderFloat(JP("環境光の強さ"), &ambientMul, 0.0f, 3.0f);
		ImGui::SliderFloat(JP("ちらつき"), &L.flicker, 0.0f, 0.8f);
		ImGui::SeparatorText(JP("敵・ステルス"));
		ImGui::SliderFloat(JP("敵の歩く速さ"), &L.enemyWalk, 0.5f, 5.0f);
		ImGui::SliderFloat(JP("敵の追跡速度"), &L.enemyChase, 1.0f, 7.0f);
		ImGui::SliderFloat(JP("視認距離"), &G.sightDist, 3.0f, 30.0f);
		ImGui::SliderFloat(JP("足音(歩き)"), &G.hearWalk, 0.0f, 15.0f);
		ImGui::SliderFloat(JP("足音(走り)"), &G.hearRun, 0.0f, 20.0f);
		ImGui::SliderFloat(JP("足音(しゃがみ)"), &G.hearCrouch, 0.0f, 8.0f);
		ImGui::SliderFloat(JP("捕獲距離"), &G.catchDist, 0.5f, 3.0f);
		ImGui::SeparatorText(JP("クモ(壁・天井・巣)"));
		ImGui::SliderFloat(JP("天井の速さ倍率"), &G.ceilSpeedMul, 0.6f, 1.6f);
		ImGui::SliderFloat(JP("落下開始距離"), &G.dropDist, 2.0f, 9.0f);
		ImGui::SliderFloat(JP("待ち伏せ距離"), &G.hangDist, 1.5f, 8.0f);
		ImGui::SliderFloat(JP("登る確率"), &G.climbChance, 0.0f, 1.0f);
		ImGui::SliderFloat(JP("しゃがみで気づかれない距離(天井)"), &G.crouchNear, 0.0f, 6.0f);
		ImGui::SliderFloat(JP("巣の減速倍率"), &G.webSlow, 0.2f, 1.0f);
		ImGui::SliderFloat(JP("巣を切る時間"), &G.webCutTime, 0.3f, 4.0f);
		ImGui::SliderFloat(JP("巣を切る音の大きさ"), &G.webCutNoise, 0.0f, 14.0f);
		if (ImGui::Button(JP("かんたん"))) ApplyDifficulty(0);
		ImGui::SameLine(); if (ImGui::Button(JP("ふつう"))) ApplyDifficulty(1);
		ImGui::SameLine(); if (ImGui::Button(JP("むずかしい"))) ApplyDifficulty(2);
		ImGui::SeparatorText(JP("ボス(最終ステージ)"));
		ImGui::Text(JP("フェーズ %d  HP %d/%d  回避 %d  被弾 %d"), (int)G.boss.phase, G.p.hp, G.p.maxHp, G.boss.dodged, G.boss.hits);
		ImGui::SliderFloat(JP("ボスの速さ"), &G.bossBase, 2.0f, 6.5f);
		ImGui::SliderFloat(JP("ボスが保つ距離"), &G.bossKeep, 4.0f, 20.0f);
		ImGui::SliderFloat(JP("糸の予告(秒)"), &G.threadTele, 0.5f, 2.5f);
		ImGui::SliderFloat(JP("掴みの予告(秒)"), &G.grabTele, 0.5f, 2.5f);
		ImGui::SliderFloat(JP("攻撃間隔 最小"), &G.atkCdMin, 0.5f, 5.0f);
		ImGui::SliderFloat(JP("攻撃間隔 最大"), &G.atkCdMax, 0.5f, 8.0f);
		ImGui::SliderFloat(JP("糸の狙い固定"), &G.aimLockThread, 0.1f, 0.9f);
		ImGui::SliderFloat(JP("掴みの狙い固定"), &G.aimLockGrab, 0.1f, 0.9f);
		ImGui::SliderFloat(JP("糸の幅"), &G.laneHalf, 0.4f, 1.6f);
		ImGui::SliderFloat(JP("回避の速さ"), &G.dodgeSpeed, 4.0f, 14.0f);
		ImGui::SliderFloat(JP("回避の待ち時間"), &G.dodgeCool, 0.3f, 3.0f);
		ImGui::SliderInt(JP("最大HP"), &G.p.maxHp, 1, 6);
		ImGui::Checkbox(JP("無敵モード"), &G.godMode);
		if (ImGui::Button(JP("出口へ移動")))
		{ G.p.x = (L.exitRect.x0 + L.exitRect.x1) * 0.5f; G.p.z = (L.exitRect.z0 + L.exitRect.z1) * 0.5f; }
		ImGui::SameLine();
		if (ImGui::Button(JP("ステージをやり直す"))) StartStage(L.stage);
		ImGui::End();
	}
}
