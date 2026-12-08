#include "Input.h"
void UpdatePad();

//--- グローバル変数
BYTE g_keyTable[256];
BYTE g_oldTable[256];

HRESULT InitInput()
{
	// 一番最初の入力
	GetKeyboardState(g_keyTable);
	return S_OK;
}
void UninitInput()
{
}
void UpdateInput()
{
	// 古い入力を更新
	memcpy_s(g_oldTable, sizeof(g_oldTable), g_keyTable, sizeof(g_keyTable));
	// 現在の入力を取得
	GetKeyboardState(g_keyTable);
	UpdatePad();
}

bool IsKeyPress(BYTE key)
{
	return g_keyTable[key] & 0x80;
}
bool IsKeyTrigger(BYTE key)
{
	return (g_keyTable[key] ^ g_oldTable[key]) & g_keyTable[key] & 0x80;
}
bool IsKeyRelease(BYTE key)
{
	return (g_keyTable[key] ^ g_oldTable[key]) & g_oldTable[key] & 0x80;
}
bool IsKeyRepeat(BYTE key)
{
	return false;
}

//=====================================================================
// Gamepad (XInput)
//=====================================================================
#include <XInput.h>
#pragma comment(lib, "xinput.lib")
#include <cmath>

namespace
{
	XINPUT_STATE g_pad = {}, g_padOld = {};
	bool  g_padOn = false;
	DWORD g_padIndex = 0;
	int   g_padRetry = 0;
	bool  g_padLast = false;     // last used device: pad
	float g_vibL = 0.0f, g_vibR = 0.0f, g_vibSentL = -1.0f, g_vibSentR = -1.0f;

	void Stick(SHORT sx, SHORT sy, float dz, float& ox, float& oy)
	{
		float x = sx / 32767.0f, y = sy / 32767.0f;
		float m = sqrtf(x * x + y * y);
		if (m < dz) { ox = oy = 0.0f; return; }
		float k = (m > 1.0f ? 1.0f : m);
		k = (k - dz) / (1.0f - dz);          // radial dead zone, rescaled to 0..1
		ox = x / m * k; oy = y / m * k;
	}
}

void UpdatePad()
{
	g_padOld = g_pad;
	// Polling a disconnected slot is slow, so search again only every ~60 frames
	if (!g_padOn)
	{
		if (g_padRetry-- > 0) return;
		g_padRetry = 60;
		for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i)
		{
			XINPUT_STATE st = {};
			if (XInputGetState(i, &st) == ERROR_SUCCESS) { g_padIndex = i; g_padOn = true; g_pad = st; g_padOld = st; g_vibSentL = g_vibSentR = -1.0f; break; }
		}
		if (!g_padOn) return;
	}
	XINPUT_STATE st = {};
	if (XInputGetState(g_padIndex, &st) != ERROR_SUCCESS) { g_padOn = false; g_pad = XINPUT_STATE{}; return; }
	g_pad = st;
	// Detect which device was used last
	bool padAct = (g_pad.Gamepad.wButtons != 0) || g_pad.Gamepad.bLeftTrigger > 40 || g_pad.Gamepad.bRightTrigger > 40
		|| abs(g_pad.Gamepad.sThumbLX) > 12000 || abs(g_pad.Gamepad.sThumbLY) > 12000 || abs(g_pad.Gamepad.sThumbRX) > 12000 || abs(g_pad.Gamepad.sThumbRY) > 12000;
	if (padAct) g_padLast = true;
	for (int k = 0x08; k < 0xE0; ++k)
	{
		if (IsKeyTrigger((BYTE)k)) { g_padLast = false; break; }
	}
	// Vibration (send only when changed)
	if (g_vibL != g_vibSentL || g_vibR != g_vibSentR)
	{
		XINPUT_VIBRATION v;
		v.wLeftMotorSpeed = (WORD)(g_vibL * 65535.0f);
		v.wRightMotorSpeed = (WORD)(g_vibR * 65535.0f);
		XInputSetState(g_padIndex, &v);
		g_vibSentL = g_vibL; g_vibSentR = g_vibR;
	}
}

bool PadConnected() { return g_padOn; }
bool PadPress(unsigned short b) { return g_padOn && (g_pad.Gamepad.wButtons & b) != 0; }
bool PadTrigger(unsigned short b) { return g_padOn && (g_pad.Gamepad.wButtons & b) != 0 && (g_padOld.Gamepad.wButtons & b) == 0; }
void PadLeftStick(float& x, float& y)
{
	x = y = 0.0f; if (!g_padOn) return;
	Stick(g_pad.Gamepad.sThumbLX, g_pad.Gamepad.sThumbLY, XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE / 32767.0f + 0.04f, x, y);
}
void PadRightStick(float& x, float& y)
{
	x = y = 0.0f; if (!g_padOn) return;
	Stick(g_pad.Gamepad.sThumbRX, g_pad.Gamepad.sThumbRY, XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE / 32767.0f + 0.04f, x, y);
}
float PadLeftTrigger() { return g_padOn ? g_pad.Gamepad.bLeftTrigger / 255.0f : 0.0f; }
float PadRightTrigger() { return g_padOn ? g_pad.Gamepad.bRightTrigger / 255.0f : 0.0f; }
bool  PadUsedRecently() { return g_padOn && g_padLast; }
void  PadVibrate(float low, float high)
{
	g_vibL = low < 0 ? 0 : (low > 1 ? 1 : low);
	g_vibR = high < 0 ? 0 : (high > 1 ? 1 : high);
}
