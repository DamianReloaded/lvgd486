
#ifndef JOYSTICK_H
#define JOYSTICK_H

#include "config_file.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
namespace vgd
{
    class Joystick;
    class Keyboard;
}
extern "C" {
#endif

typedef enum
{
    NONE,
    AXIS,
    BUTTON,
    HAT
}
Joystick_assignment_types;

typedef struct
{
    Joystick_assignment_types type;
    int num;
    bool x_axis;
    bool negative_axis;
}
Joystick_assignment;

typedef struct
{
    void* handle;

    Joystick_assignment assignment[10][2];

    bool analog;
    int sensitivity;
    int threshold;

    signed int x;
    signed int y;
    int analog_direction[4];
    bool direction[4];
    bool direction_pressed[4];

    bool confirm;
    bool cancel;
    bool action[6];
    bool action_pressed[6];

    uint32_t joystick_delay;
    bool input_pressed;
}
Joystick;

extern int joystick_repeat_delay;
extern bool joydown;
extern bool ignore_joystick;
extern int joysticks;
extern Joystick* joystick;

#ifdef __cplusplus
void joystick_set_devices(vgd::Joystick* joystickDevice, vgd::Keyboard* keyboardDevice);
#else
void joystick_set_devices(void* joystickDevice, void* keyboardDevice);
#endif

int joystick_axis_reduce(int j, int value);
bool joystick_analog_angle(int j, float* angle);

void poll_joystick(int j);
void poll_joysticks(void);

void push_key(uint16_t key);
void push_joysticks_as_keyboard(void);

void init_joysticks(void);
void deinit_joysticks(void);

void reset_joystick_assignments(int j);
bool load_joystick_assignments(Config* config, int j);
bool save_joystick_assignments(Config* config, int j);

void joystick_assignments_to_string(
    char* buffer,
    size_t buffer_len,
    const Joystick_assignment* assignments);

bool detect_joystick_assignment(int j, Joystick_assignment* assignment);
bool joystick_assignment_cmp(
    const Joystick_assignment* a,
    const Joystick_assignment* b);

#ifdef __cplusplus
}
#endif

#endif
