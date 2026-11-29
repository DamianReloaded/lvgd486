
/*
 * OpenTyrian: A modern cross-platform port of Tyrian
 * Copyright (C) The OpenTyrian Development Team
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 */
#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "opentyr.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
namespace vgd
{
    class Keyboard;
    class Mouse;
}
#endif

#ifdef __cplusplus
void keyboard_set_devices(vgd::Keyboard* keyboard, vgd::Mouse* mouse);
#else
void keyboard_set_devices(void* keyboard, void* mouse);
#endif

#ifdef __cplusplus
vgd::Mouse* keyboard_get_mouse(void);
#endif

/* Compatibility types and constants for existing OpenTyrian code. */
typedef int32_t SDL_Keycode;
typedef uint16_t SDL_Scancode;
typedef uint16_t SDL_Keymod;

#ifndef SDL_NUM_SCANCODES
#define SDL_NUM_SCANCODES 512
#endif

#define KMOD_NONE   0x0000
#define KMOD_LSHIFT 0x0001
#define KMOD_RSHIFT 0x0002
#define KMOD_SHIFT  0x0003
#define KMOD_LCTRL  0x0040
#define KMOD_RCTRL  0x0080
#define KMOD_CTRL   0x00C0
#define KMOD_LALT   0x0100
#define KMOD_RALT   0x0200
#define KMOD_ALT    0x0300
#define KMOD_LGUI   0x0400
#define KMOD_RGUI   0x0800
#define KMOD_GUI    0x0C00

#define SDL_SCANCODE_UNKNOWN 0
#define SDL_SCANCODE_A 4
#define SDL_SCANCODE_B 5
#define SDL_SCANCODE_C 6
#define SDL_SCANCODE_D 7
#define SDL_SCANCODE_E 8
#define SDL_SCANCODE_F 9
#define SDL_SCANCODE_G 10
#define SDL_SCANCODE_H 11
#define SDL_SCANCODE_I 12
#define SDL_SCANCODE_J 13
#define SDL_SCANCODE_K 14
#define SDL_SCANCODE_L 15
#define SDL_SCANCODE_M 16
#define SDL_SCANCODE_N 17
#define SDL_SCANCODE_O 18
#define SDL_SCANCODE_P 19
#define SDL_SCANCODE_Q 20
#define SDL_SCANCODE_R 21
#define SDL_SCANCODE_S 22
#define SDL_SCANCODE_T 23
#define SDL_SCANCODE_U 24
#define SDL_SCANCODE_V 25
#define SDL_SCANCODE_W 26
#define SDL_SCANCODE_X 27
#define SDL_SCANCODE_Y 28
#define SDL_SCANCODE_Z 29
#define SDL_SCANCODE_1 30
#define SDL_SCANCODE_2 31
#define SDL_SCANCODE_3 32
#define SDL_SCANCODE_4 33
#define SDL_SCANCODE_5 34
#define SDL_SCANCODE_6 35
#define SDL_SCANCODE_7 36
#define SDL_SCANCODE_8 37
#define SDL_SCANCODE_9 38
#define SDL_SCANCODE_0 39
#define SDL_SCANCODE_RETURN 40
#define SDL_SCANCODE_ESCAPE 41
#define SDL_SCANCODE_BACKSPACE 42
#define SDL_SCANCODE_TAB 43
#define SDL_SCANCODE_SPACE 44
#define SDL_SCANCODE_MINUS 45
#define SDL_SCANCODE_EQUALS 46
#define SDL_SCANCODE_LEFTBRACKET 47
#define SDL_SCANCODE_RIGHTBRACKET 48
#define SDL_SCANCODE_BACKSLASH 49
#define SDL_SCANCODE_SEMICOLON 51
#define SDL_SCANCODE_APOSTROPHE 52
#define SDL_SCANCODE_GRAVE 53
#define SDL_SCANCODE_COMMA 54
#define SDL_SCANCODE_PERIOD 55
#define SDL_SCANCODE_SLASH 56
#define SDL_SCANCODE_CAPSLOCK 57
#define SDL_SCANCODE_F1 58
#define SDL_SCANCODE_F2 59
#define SDL_SCANCODE_F3 60
#define SDL_SCANCODE_F4 61
#define SDL_SCANCODE_F5 62
#define SDL_SCANCODE_F6 63
#define SDL_SCANCODE_F7 64
#define SDL_SCANCODE_F8 65
#define SDL_SCANCODE_F9 66
#define SDL_SCANCODE_F10 67
#define SDL_SCANCODE_F11 68
#define SDL_SCANCODE_F12 69
#define SDL_SCANCODE_SCROLLLOCK 71
#define SDL_SCANCODE_INSERT 73
#define SDL_SCANCODE_HOME 74
#define SDL_SCANCODE_PAGEUP 75
#define SDL_SCANCODE_DELETE 76
#define SDL_SCANCODE_END 77
#define SDL_SCANCODE_PAGEDOWN 78
#define SDL_SCANCODE_RIGHT 79
#define SDL_SCANCODE_LEFT 80
#define SDL_SCANCODE_DOWN 81
#define SDL_SCANCODE_UP 82
#define SDL_SCANCODE_NUMLOCKCLEAR 83
#define SDL_SCANCODE_KP_MULTIPLY 85
#define SDL_SCANCODE_KP_MINUS 86
#define SDL_SCANCODE_KP_PLUS 87
#define SDL_SCANCODE_KP_ENTER 88
#define SDL_SCANCODE_KP_1 89
#define SDL_SCANCODE_KP_2 90
#define SDL_SCANCODE_KP_3 91
#define SDL_SCANCODE_KP_4 92
#define SDL_SCANCODE_KP_5 93
#define SDL_SCANCODE_KP_6 94
#define SDL_SCANCODE_KP_7 95
#define SDL_SCANCODE_KP_8 96
#define SDL_SCANCODE_KP_9 97
#define SDL_SCANCODE_KP_0 98
#define SDL_SCANCODE_KP_PERIOD 99
#define SDL_SCANCODE_LCTRL 224
#define SDL_SCANCODE_LSHIFT 225
#define SDL_SCANCODE_LALT 226
#define SDL_SCANCODE_LGUI 227
#define SDL_SCANCODE_RCTRL 228
#define SDL_SCANCODE_RSHIFT 229
#define SDL_SCANCODE_RALT 230
#define SDL_SCANCODE_RGUI 231

#define SDLK_l 'l'
#define SDLK_o 'o'
#define SDLK_r 'r'
#define SDLK_d 'd'

#define SDL_BUTTON_LEFT 1
#define SDL_BUTTON_MIDDLE 2
#define SDL_BUTTON_RIGHT 3
#define SDL_BUTTON(X) (1u << ((X) - 1))

#define KEY_COMBO(mod, scancode) ((Uint32)(scancode) | \
    (((mod) & KMOD_SHIFT ? (Uint32)KMOD_SHIFT : 0) | \
     ((mod) & KMOD_CTRL ? (Uint32)KMOD_CTRL : 0) | \
     ((mod) & KMOD_ALT ? (Uint32)KMOD_ALT : 0) | \
     ((mod) & KMOD_GUI ? (Uint32)KMOD_GUI : 0)) << 16)

typedef struct KeyboardInput
{
    SDL_Keycode sym;
    Uint16 scancode;
    Uint16 mod;
    Uint8 ch;
} KeyboardInput;

typedef struct MouseInput
{
    Sint32 x;
    Sint32 y;
    Uint8 button;
} MouseInput;

typedef enum InputFlags
{
    INPUT_ANY = 0,
    INPUT_NO_MOTION = 1
} InputFlags;

#ifdef __cplusplus
extern "C" {
#endif

extern JE_boolean ESCPressed;
extern bool windowHasFocus;
extern bool keysactive[SDL_NUM_SCANCODES];

extern const SDL_Keycode lordKeySyms[4];
extern bool lordKeySymsDown[4];

extern Sint32 mouseX;
extern Sint32 mouseY;
extern Uint8 mouseButtonsDown;

void keyboard_set_device(vgd::Keyboard* device);

void init_keyboard(void);

bool keyboardHasInput(void);
bool keyboardGetInput(KeyboardInput* out_input);
void keyboardClearInput(void);

bool mouseHasInput(InputFlags flags);
bool mouseGetInput(InputFlags flags, MouseInput* out_input);
void mouseClearInput(void);

void mouseSetRelative(bool enable);
void mouseGetRelativePosition(Sint32* out_x, Sint32* out_y);

void handleInput(void);
void handleSdlEvents(void);

bool hasInput(InputFlags flags);
bool getInput(void);

void waitUntilHasInput(InputFlags flags);
void waitUntilGetInput(void);

void waitUntilElapsed(void);
bool waitUntilHasInputOrElapsed(void);
bool waitUntilGetInputOrElapsed(void);

int keyboardGetKeyFromName(const char* name);
const char* keyboardGetKeyName(uint16_t scancode);

#ifdef __cplusplus
}
#endif

#endif
