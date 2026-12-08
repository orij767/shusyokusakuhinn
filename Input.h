#ifndef __INPUT_H__
#define __INPUT_H__

#include <Windows.h>
#undef max
#undef min

HRESULT InitInput();
void UninitInput();
void UpdateInput();

bool IsKeyPress(BYTE key);
bool IsKeyTrigger(BYTE key);
bool IsKeyRelease(BYTE key);
bool IsKeyRepeat(BYTE key);

//--- Gamepad (XInput) -------------------------------------------------
// Button masks are the XINPUT_GAMEPAD_* values (A=0x1000 B=0x2000 X=0x4000 Y=0x8000 ...)
enum PadButton : unsigned short
{
	PAD_DPAD_UP = 0x0001, PAD_DPAD_DOWN = 0x0002, PAD_DPAD_LEFT = 0x0004, PAD_DPAD_RIGHT = 0x0008,
	PAD_START = 0x0010, PAD_BACK = 0x0020, PAD_L3 = 0x0040, PAD_R3 = 0x0080,
	PAD_LB = 0x0100, PAD_RB = 0x0200,
	PAD_A = 0x1000, PAD_B = 0x2000, PAD_X = 0x4000, PAD_Y = 0x8000,
};
bool  PadConnected();                    // true while a controller is connected
bool  PadPress(unsigned short button);   // held
bool  PadTrigger(unsigned short button); // pressed this frame
void  PadLeftStick(float& x, float& y);  // -1..1 (right / up are +), dead zone applied
void  PadRightStick(float& x, float& y);
float PadLeftTrigger();                  // 0..1
float PadRightTrigger();
bool  PadUsedRecently();                 // true if the pad was the last device used (for UI hints)
void  PadVibrate(float low, float high); // 0..1, call every frame while needed (0,0 stops)

#endif // __INPUT_H__