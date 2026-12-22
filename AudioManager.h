#pragma once
// AudioManager.h : XAudio2 で BGM / SE を鳴らす(WAV: PCM 16bit/8bit/float, ファイルは Assets/Audio/<名前>.wav)
// - ファイルが無い名前は黙って無視(初回のみ OutputDebugString)。制作中でも落ちません。
// - BGM は 1本ずつクロスフェード、同名なら何もしない。SE は同時に複数鳴らせます。
// 使い方: SceneRoot::Init で AudioSystem::Init(); Update の最初で AudioSystem::Update(dt); Uninit で AudioSystem::Shutdown();
#include <xaudio2.h>
#include <windows.h>
#include <string>
#include <vector>
#include <map>
#include <memory>
#include <fstream>
#include <cstring>
#include "StealthCore.h"
#pragma comment(lib, "xaudio2.lib")

namespace AudioSystem
{
	struct Clip { WAVEFORMATEX fmt{}; std::vector<BYTE> data; bool ok = false; };

	struct Impl
	{
		IXAudio2* xa = nullptr;
		IXAudio2MasteringVoice* master = nullptr;
		std::map<std::string, std::shared_ptr<Clip>> cache;
		struct Voice { IXAudio2SourceVoice* v = nullptr; float vol = 0, target = 0; bool stopAfter = false; std::string name; };
		Voice bgm[2]; int cur = -1;
		std::vector<IXAudio2SourceVoice*> ses;
		struct Loop { IXAudio2SourceVoice* v = nullptr; float vol = 0, target = 0, rate = 1; std::string clip; };
		std::map<std::string, Loop> loops;                  // 鳴らし続ける音(クモの足音など)。音量を毎フレーム指定する
		float bgmVol = 0.7f, seVol = 1.0f, fadeSec = 1.2f;
		std::string dir = "Assets/Audio/";
		bool com = false;
	};
	inline Impl& I() { static Impl i; return i; }
	inline float& BgmVolume() { return I().bgmVol; }
	inline float& SeVolume()  { return I().seVol; }

	inline std::shared_ptr<Clip> Load(const std::string& name)
	{
		auto& m = I().cache;
		auto it = m.find(name);
		if (it != m.end()) return it->second;
		auto c = std::make_shared<Clip>();
		m[name] = c;
		std::ifstream f(I().dir + name + ".wav", std::ios::binary);
		if (!f) { OutputDebugStringA(("[Audio] missing: " + name + "\n").c_str()); return c; }
		char id[4]; DWORD sz;
		f.read(id, 4); f.read((char*)&sz, 4); f.read(id, 4);       // RIFF size WAVE
		if (std::memcmp(id, "WAVE", 4) != 0) return c;
		bool gotFmt = false;
		while (f.read(id, 4) && f.read((char*)&sz, 4))
		{
			if (!std::memcmp(id, "fmt ", 4))
			{
				std::vector<BYTE> b(sz); f.read((char*)b.data(), sz);
				std::memcpy(&c->fmt, b.data(), (std::min)((size_t)sz, sizeof(WAVEFORMATEX)));
				if (c->fmt.wFormatTag == WAVE_FORMAT_EXTENSIBLE && sz >= 26) std::memcpy(&c->fmt.wFormatTag, b.data() + 24, 2); // sub format
				c->fmt.cbSize = 0; gotFmt = true;
			}
			else if (!std::memcmp(id, "data", 4))
			{
				c->data.resize(sz); f.read((char*)c->data.data(), sz);
				c->ok = gotFmt && (c->fmt.wFormatTag == WAVE_FORMAT_PCM || c->fmt.wFormatTag == WAVE_FORMAT_IEEE_FLOAT);
				break;
			}
			else f.seekg(sz + (sz & 1), std::ios::cur);
			if (!std::memcmp(id, "fmt ", 4) && (sz & 1)) f.seekg(1, std::ios::cur);
		}
		if (!c->ok) OutputDebugStringA(("[Audio] unsupported wav (use PCM): " + name + "\n").c_str());
		return c;
	}

	inline IXAudio2SourceVoice* Start(const Clip& c, bool loop, float vol)
	{
		IXAudio2SourceVoice* v = nullptr;
		if (FAILED(I().xa->CreateSourceVoice(&v, &c.fmt))) return nullptr;
		XAUDIO2_BUFFER b{};
		b.pAudioData = c.data.data(); b.AudioBytes = (UINT32)c.data.size();
		b.Flags = XAUDIO2_END_OF_STREAM; b.LoopCount = loop ? XAUDIO2_LOOP_INFINITE : 0;
		v->SubmitSourceBuffer(&b);
		v->SetVolume(vol);
		v->Start();
		return v;
	}

	inline void PlayBgm(const char* n)
	{
		if (!I().xa) return;
		Impl& s = I();
		if (s.cur >= 0 && s.bgm[s.cur].name == n && s.bgm[s.cur].target > 0) return;
		if (s.cur >= 0) { s.bgm[s.cur].target = 0; s.bgm[s.cur].stopAfter = true; }
		auto c = Load(n);
		int nx = (s.cur == 0) ? 1 : 0;
		if (s.bgm[nx].v) { s.bgm[nx].v->DestroyVoice(); s.bgm[nx].v = nullptr; }
		if (!c->ok) { s.cur = -1; return; }
		s.bgm[nx] = Impl::Voice{ Start(*c, true, 0.0f), 0.0f, 1.0f, false, n };
		s.cur = nx;
	}
	inline void StopBgm()
	{
		Impl& s = I();
		if (s.cur >= 0) { s.bgm[s.cur].target = 0; s.bgm[s.cur].stopAfter = true; s.cur = -1; }
	}
	inline void PlaySe(const char* n)
	{
		Impl& s = I();
		if (!s.xa) return;
		auto c = Load(n);
		if (!c->ok) return;
		// 終わったボイスを掃除
		for (size_t i = 0; i < s.ses.size();)
		{
			XAUDIO2_VOICE_STATE st; s.ses[i]->GetState(&st);
			if (st.BuffersQueued == 0) { s.ses[i]->DestroyVoice(); s.ses.erase(s.ses.begin() + i); } else ++i;
		}
		if (s.ses.size() > 24) return;
		if (auto* v = Start(*c, false, s.seVol)) s.ses.push_back(v);
	}

	// 鳴らし続ける音: channel ごとに1つ。vol = 0 にすると静かに消える。rate = 再生速度(1 = そのまま)
	inline void SetLoop(const char* channel, const char* clip, float vol, float rate)
	{
		Impl& s = I();
		if (!s.xa) return;
		Impl::Loop& L = s.loops[channel];
		if (L.v && L.clip != clip)                  // 別の音に変わった(ステージが変わった等): 前の音は止める
		{
			L.v->DestroyVoice(); L.v = nullptr; L.vol = 0.0f;
		}
		L.target = vol; L.rate = rate;
		if (!L.v && vol > 0.001f)
		{
			auto c = Load(clip);
			if (!c->ok) return;
			L.v = Start(*c, true, 0.0f); L.vol = 0.0f; L.clip = clip;
		}
	}
	inline bool Init()
	{
		Impl& s = I();
		if (s.xa) return true;
		if (SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED))) s.com = true;
		if (FAILED(XAudio2Create(&s.xa, 0, XAUDIO2_DEFAULT_PROCESSOR))) { s.xa = nullptr; return false; }
		if (FAILED(s.xa->CreateMasteringVoice(&s.master))) { s.xa->Release(); s.xa = nullptr; return false; }
		Audio().playBgm = [](const char* n) { PlayBgm(n); };
		Audio().stopBgm = []() { StopBgm(); };
		Audio().playSe  = [](const char* n) { PlaySe(n); };
		Audio().setLoop = [](const char* ch, const char* clip, float vol, float rate) { SetLoop(ch, clip, vol, rate); };
		return true;
	}
	// 毎フレーム呼ぶ(BGM フェード)
	inline void Update(float dt)
	{
		Impl& s = I();
		if (!s.xa) return;
		for (auto& b : s.bgm)
		{
			if (!b.v) continue;
			float step = dt / (s.fadeSec > 0.01f ? s.fadeSec : 0.01f);
			if (b.vol < b.target) b.vol = (std::min)(b.target, b.vol + step);
			else if (b.vol > b.target) b.vol = (std::max)(b.target, b.vol - step);
			b.v->SetVolume(b.vol * s.bgmVol);
			if (b.stopAfter && b.vol <= 0.0f) { b.v->DestroyVoice(); b = Impl::Voice{}; }
		}
		for (auto& kv : s.loops)                    // 鳴らし続ける音: 0.25 秒で音量を追いかける
		{
			Impl::Loop& L = kv.second;
			if (!L.v) continue;
			const float step = dt / 0.25f;
			if (L.vol < L.target) L.vol = (std::min)(L.target, L.vol + step);
			else if (L.vol > L.target) L.vol = (std::max)(L.target, L.vol - step);
			L.v->SetVolume(L.vol * s.seVol);
			L.v->SetFrequencyRatio(L.rate);
			if (L.vol <= 0.0f && L.target <= 0.0f) { L.v->DestroyVoice(); L.v = nullptr; }
		}
	}
	inline void Shutdown()
	{
		Impl& s = I();
		if (!s.xa) return;
		for (auto& b : s.bgm) if (b.v) b.v->DestroyVoice();
		for (auto* v : s.ses) v->DestroyVoice();
		for (auto& kv : s.loops) if (kv.second.v) kv.second.v->DestroyVoice();
		s.loops.clear();
		s.ses.clear();
		if (s.master) s.master->DestroyVoice();
		s.xa->Release(); s.xa = nullptr;
		if (s.com) CoUninitialize();
	}
}
