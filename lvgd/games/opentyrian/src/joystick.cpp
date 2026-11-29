
#include "joystick.h"

#include "config.h"
#include "keyboard.h"
#include "logging.h"
#include "network.h"
#include "nortsong.h"
#include "opentyr.h"

#include "vgd/Input/Joystick.hpp"
#include "vgd/Input/Keyboard.hpp"
#include "vgd/Util/Clock.hpp"

#include <assert.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

namespace
{
    const int JoystickAnalogMax = 32767;
    const int JoystickDirectionCount = 4;
    const int JoystickActionCount = 6;
    const int JoystickAssignmentCount = 10;
    const int JoystickAlternatives = 2;

    const double PiOverTwo = 1.57079632679489661923;

    vgd::Joystick* m_JoystickDevice = NULL;
    vgd::Keyboard* m_KeyboardDevice = NULL;
    Joystick m_JoystickState;

    const char* const AssignmentNames[JoystickAssignmentCount] =
    {
        "up",
        "right",
        "down",
        "left",
        "fire",
        "change fire",
        "left sidekick",
        "right sidekick",
        "menu",
        "pause"
    };

    uint32_t GetTicks()
    {
        return static_cast<uint32_t>(vgd::Clock::GetTimeMilliseconds());
    }

    bool IsValidJoystick(int j)
    {
        return j >= 0 && j < joysticks && joystick != NULL &&
               joystick[j].handle != NULL && m_JoystickDevice != NULL &&
               m_JoystickDevice->IsInitialized();
    }

    int GetDirectionForHat(bool xAxis, bool negative)
    {
        if (xAxis)
            return negative ? vgd::Joystick::DirectionLeft : vgd::Joystick::DirectionRight;

        return negative ? vgd::Joystick::DirectionUp : vgd::Joystick::DirectionDown;
    }

    int CheckAssigned(const Joystick_assignment assignments[2])
    {
        int result = 0;

        if (m_JoystickDevice == NULL || !m_JoystickDevice->IsInitialized())
            return 0;

        for (int i = 0; i < JoystickAlternatives; ++i)
        {
            const Joystick_assignment& assignment = assignments[i];
            int value = 0;

            switch (assignment.type)
            {
            case NONE:
                continue;

            case AXIS:
                if (assignment.num == 0)
                    value = m_JoystickDevice->GetAxisX();
                else if (assignment.num == 1)
                    value = m_JoystickDevice->GetAxisY();
                else
                    continue;

                if (assignment.negative_axis)
                    value = -value;

                break;

            case BUTTON:
                if (m_JoystickDevice->IsButtonPressed(assignment.num))
                    value = JoystickAnalogMax;

                break;

            case HAT:
            {
                const int direction = GetDirectionForHat(
                    assignment.x_axis,
                    assignment.negative_axis);

                if (m_JoystickDevice->IsDirectionPressed(
                        static_cast<vgd::Joystick::Direction>(direction)))
                {
                    value = JoystickAnalogMax;
                }

                break;
            }
            }

            if (value > result)
                result = value;
        }

        return result;
    }

    const char* AssignmentToCode(const Joystick_assignment* assignment)
    {
        static char name[16];

        switch (assignment->type)
        {
        case NONE:
            name[0] = '\0';
            break;

        case AXIS:
            snprintf(name, sizeof(name), "AX %d%c",
                     assignment->num + 1,
                     assignment->negative_axis ? '-' : '+');
            break;

        case BUTTON:
            snprintf(name, sizeof(name), "BTN %d",
                     assignment->num + 1);
            break;

        case HAT:
            snprintf(name, sizeof(name), "H %d%c%c",
                     assignment->num + 1,
                     assignment->x_axis ? 'X' : 'Y',
                     assignment->negative_axis ? '-' : '+');
            break;
        }

        return name;
    }

    void CodeToAssignment(Joystick_assignment* assignment, const char* buffer)
    {
        memset(assignment, 0, sizeof(*assignment));

        char axis = 0;
        char direction = 0;

        if (sscanf(buffer, " AX %d%c", &assignment->num, &direction) == 2)
            assignment->type = AXIS;
        else if (sscanf(buffer, " BTN %d", &assignment->num) == 1)
            assignment->type = BUTTON;
        else if (sscanf(buffer, " H %d%c%c",
                        &assignment->num, &axis, &direction) == 3)
            assignment->type = HAT;

        if (assignment->num == 0)
            assignment->type = NONE;
        else
            --assignment->num;

        assignment->x_axis = toupper(static_cast<unsigned char>(axis)) == 'X';
        assignment->negative_axis = direction == '-';
    }

    vgd::Keyboard::Key ConvertScanCode(uint16_t scanCode)
    {
        switch (scanCode)
        {
        case SDL_SCANCODE_RETURN:
            return vgd::Keyboard::KeyEnter;

        case SDL_SCANCODE_ESCAPE:
            return vgd::Keyboard::KeyEscape;

        case SDL_SCANCODE_UP:
            return vgd::Keyboard::KeyUp;

        case SDL_SCANCODE_RIGHT:
            return vgd::Keyboard::KeyRight;

        case SDL_SCANCODE_DOWN:
            return vgd::Keyboard::KeyDown;

        case SDL_SCANCODE_LEFT:
            return vgd::Keyboard::KeyLeft;

        default:
            return vgd::Keyboard::KeyUnknown;
        }
    }
}

extern "C"
{

int joystick_repeat_delay = 300;
bool joydown = false;
bool ignore_joystick = false;

int joysticks = 0;
Joystick* joystick = NULL;

void joystick_set_devices(
    vgd::Joystick* joystickDevice,
    vgd::Keyboard* keyboardDevice)
{
    m_JoystickDevice = joystickDevice;
    m_KeyboardDevice = keyboardDevice;
}

int joystick_axis_threshold(int j, int value)
{
    assert(j >= 0 && j < joysticks);

    const bool negative = value < 0;

    if (negative)
        value = -value;

    const int threshold = joystick[j].threshold * 1000;

    if (value <= threshold)
        return 0;

    value -= threshold;

    return negative ? -value : value;
}

int joystick_axis_reduce(int j, int value)
{
    assert(j >= 0 && j < joysticks);

    value = joystick_axis_threshold(j, value);

    if (value == 0)
        return 0;

    int sensitivity = joystick[j].sensitivity;

    if (sensitivity < 0)
        sensitivity = 0;
    else if (sensitivity > 14)
        sensitivity = 14;

    return value / (3000 - 200 * sensitivity);
}

bool joystick_analog_angle(int j, float* angle)
{
    assert(j >= 0 && j < joysticks);

    if (angle == NULL)
        return false;

    const float x = static_cast<float>(
        joystick_axis_threshold(j, joystick[j].x));

    const float y = static_cast<float>(
        joystick_axis_threshold(j, joystick[j].y));

    if (x != 0.0f)
    {
        *angle += atanf(-y / x);
        *angle += (x < 0.0f) ? -static_cast<float>(PiOverTwo)
                             : static_cast<float>(PiOverTwo);

        return true;
    }

    if (y != 0.0f)
    {
        *angle += y < 0.0f ? static_cast<float>(3.14159265358979323846)
                           : 0.0f;

        return true;
    }

    return false;
}

void poll_joystick(int j)
{
    assert(j >= 0 && j < joysticks);

    if (!IsValidJoystick(j))
        return;

    m_JoystickDevice->Update();

    Joystick& state = joystick[j];

    state.input_pressed = false;

    const bool repeat =
        static_cast<int32_t>(GetTicks() - state.joystick_delay) >= 0;

    for (int d = 0; d < JoystickDirectionCount; ++d)
    {
        const bool old = state.direction[d];

        state.analog_direction[d] = CheckAssigned(state.assignment[d]);

        state.direction[d] =
            state.analog_direction[d] > (JoystickAnalogMax / 2);

        joydown |= state.direction[d];

        state.direction_pressed[d] =
            state.direction[d] && (!old || repeat);

        state.input_pressed |= state.direction_pressed[d];
    }

    state.x = -state.analog_direction[3] + state.analog_direction[1];
    state.y = -state.analog_direction[0] + state.analog_direction[2];

    for (int d = 0; d < JoystickActionCount; ++d)
    {
        const bool old = state.action[d];

        state.action[d] =
            CheckAssigned(state.assignment[d + JoystickDirectionCount]) >
            (JoystickAnalogMax / 2);

        joydown |= state.action[d];

        state.action_pressed[d] =
            state.action[d] && (!old || repeat);

        state.input_pressed |= state.action_pressed[d];
    }

    state.confirm = state.action[0] || state.action[4];
    state.cancel = state.action[1] || state.action[5];

    if (state.input_pressed)
        state.joystick_delay = GetTicks() + joystick_repeat_delay;
}

void poll_joysticks(void)
{
    joydown = false;

    for (int j = 0; j < joysticks; ++j)
        poll_joystick(j);
}

void push_key(uint16_t key)
{
    if (m_KeyboardDevice == NULL)
        return;

    const vgd::Keyboard::Key mappedKey = ConvertScanCode(key);

    if (mappedKey == vgd::Keyboard::KeyUnknown)
        return;

    m_KeyboardDevice->InjectKeyEvent(mappedKey, true);
    m_KeyboardDevice->InjectKeyEvent(mappedKey, false);
}

void push_joysticks_as_keyboard(void)
{
    const uint16_t confirm = SDL_SCANCODE_RETURN;
    const uint16_t cancel = SDL_SCANCODE_ESCAPE;

    const uint16_t direction[4] =
    {
        SDL_SCANCODE_UP,
        SDL_SCANCODE_RIGHT,
        SDL_SCANCODE_DOWN,
        SDL_SCANCODE_LEFT
    };

    poll_joysticks();

    for (int j = 0; j < joysticks; ++j)
    {
        if (!joystick[j].input_pressed)
            continue;

        if (joystick[j].confirm)
            push_key(confirm);

        if (joystick[j].cancel)
            push_key(cancel);

        for (int d = 0; d < JoystickDirectionCount; ++d)
        {
            if (joystick[j].direction_pressed[d])
                push_key(direction[d]);
        }
    }
}

void init_joysticks(void)
{
    joysticks = 0;
    joystick = NULL;
    joydown = false;

    if (ignore_joystick)
        return;

    if (m_JoystickDevice == NULL)
    {
        logWarn("Joystick device was not supplied.");
        return;
    }

    if (!m_JoystickDevice->IsInitialized() &&
        !m_JoystickDevice->Initialize())
    {
        logInfo("No joysticks detected.");
        return;
    }

    memset(&m_JoystickState, 0, sizeof(m_JoystickState));

    m_JoystickState.handle = m_JoystickDevice;

    joystick = &m_JoystickState;
    joysticks = 1;

    logInfo("Joystick detected: %s (%d axes, %d buttons)",
            m_JoystickDevice->GetDeviceName(),
            2,
            m_JoystickDevice->GetButtonCount());

    if (!load_joystick_assignments(&opentyrian_config, 0))
        reset_joystick_assignments(0);
}

void deinit_joysticks(void)
{
    if (ignore_joystick)
        return;

    if (joysticks > 0 && joystick != NULL && joystick[0].handle != NULL)
        save_joystick_assignments(&opentyrian_config, 0);

    /*
     * The vgd::Joystick instance belongs to main.
     * Do not shut it down or delete it here.
     */
    joystick = NULL;
    joysticks = 0;
    joydown = false;
}

void reset_joystick_assignments(int j)
{
    assert(j >= 0 && j < joysticks);

    Joystick& state = joystick[j];

    for (int a = 0; a < JoystickAssignmentCount; ++a)
    {
        for (int i = 0; i < JoystickAlternatives; ++i)
        {
            memset(&state.assignment[a][i], 0,
                   sizeof(state.assignment[a][i]));

            state.assignment[a][i].type = NONE;
        }

        if (a < JoystickDirectionCount)
        {
            state.assignment[a][0].type = AXIS;
            state.assignment[a][0].num = (a + 1) % 2;
            state.assignment[a][0].negative_axis = (a == 0 || a == 3);
        }
        else if (a - JoystickDirectionCount <
                 m_JoystickDevice->GetButtonCount())
        {
            state.assignment[a][0].type = BUTTON;
            state.assignment[a][0].num = a - JoystickDirectionCount;
        }
    }

    state.analog = false;
    state.sensitivity = 5;
    state.threshold = 5;
}

bool load_joystick_assignments(Config* config, int j)
{
    if (!IsValidJoystick(j))
        return false;

    ConfigSection* section = config_find_section(
        config,
        "joystick",
        m_JoystickDevice->GetDeviceName());

    if (section == NULL)
        return false;

    Joystick& state = joystick[j];

    if (!config_get_bool_option(section, "analog", &state.analog))
        state.analog = false;

    state.sensitivity =
        config_get_or_set_int_option(section, "sensitivity", 5);

    state.threshold =
        config_get_or_set_int_option(section, "threshold", 5);

    for (int a = 0; a < JoystickAssignmentCount; ++a)
    {
        for (int i = 0; i < JoystickAlternatives; ++i)
            state.assignment[a][i].type = NONE;

        ConfigOption* option =
            config_get_option(section, AssignmentNames[a]);

        if (option == NULL)
            continue;

        foreach_option_i_value(i, value, option)
        {
            if (i >= JoystickAlternatives)
                break;

            CodeToAssignment(&state.assignment[a][i], value);
        }
    }

    return true;
}

bool save_joystick_assignments(Config* config, int j)
{
    if (!IsValidJoystick(j))
        return false;

    ConfigSection* section = config_find_or_add_section(
        config,
        "joystick",
        m_JoystickDevice->GetDeviceName());

    if (section == NULL)
        exit(EXIT_FAILURE);

    Joystick& state = joystick[j];

    config_set_bool_option(section, "analog", state.analog, NO_YES);
    config_set_int_option(section, "sensitivity", state.sensitivity);
    config_set_int_option(section, "threshold", state.threshold);

    for (int a = 0; a < JoystickAssignmentCount; ++a)
    {
        ConfigOption* option =
            config_set_option(section, AssignmentNames[a], NULL);

        if (option == NULL)
            exit(EXIT_FAILURE);

        option = config_set_value(option, NULL);

        if (option == NULL)
            exit(EXIT_FAILURE);

        for (int i = 0; i < JoystickAlternatives; ++i)
        {
            if (state.assignment[a][i].type == NONE)
                continue;

            option = config_add_value(
                option,
                AssignmentToCode(&state.assignment[a][i]));

            if (option == NULL)
                exit(EXIT_FAILURE);
        }
    }

    return true;
}

void joystick_assignments_to_string(
    char* buffer,
    size_t buffer_len,
    const Joystick_assignment* assignments)
{
    if (buffer == NULL || buffer_len == 0)
        return;

    buffer[0] = '\0';

    if (assignments == NULL)
        return;

    bool comma = false;
    size_t used = 0;

    for (int i = 0; i < JoystickAlternatives; ++i)
    {
        if (assignments[i].type == NONE)
            continue;

        const int written = snprintf(
            buffer + used,
            buffer_len - used,
            "%s%s",
            comma ? ", " : "",
            AssignmentToCode(&assignments[i]));

        if (written < 0)
            break;

        if (static_cast<size_t>(written) >= buffer_len - used)
        {
            buffer[buffer_len - 1] = '\0';
            break;
        }

        used += static_cast<size_t>(written);
        comma = true;
    }
}

bool detect_joystick_assignment(int j, Joystick_assignment* assignment)
{
    if (!IsValidJoystick(j) || assignment == NULL)
        return false;

    memset(assignment, 0, sizeof(*assignment));
    assignment->type = NONE;

    m_JoystickDevice->Update();

    int oldAxis[2] =
    {
        m_JoystickDevice->GetAxisX(),
        m_JoystickDevice->GetAxisY()
    };

    bool detected = false;

    while (true)
    {
        setFrameCount(1);
        NETWORK_KEEP_ALIVE();
        delayUntilElapsed();
        handleSdlEvents();

        m_JoystickDevice->Update();

        const int newAxis[2] =
        {
            m_JoystickDevice->GetAxisX(),
            m_JoystickDevice->GetAxisY()
        };

        for (int i = 0; i < 2; ++i)
        {
            if (abs(newAxis[i] - oldAxis[i]) >
                JoystickAnalogMax * 2 / 3)
            {
                assignment->type = AXIS;
                assignment->num = i;
                assignment->negative_axis = newAxis[i] < oldAxis[i];
                detected = true;
                break;
            }
        }

        if (detected)
            break;

        for (int i = 0; i < m_JoystickDevice->GetButtonCount(); ++i)
        {
            if (m_JoystickDevice->WasButtonPressed(i))
            {
                assignment->type = BUTTON;
                assignment->num = i;
                detected = true;
                break;
            }
        }

        if (detected)
            break;

        /*
         * The current vgd interface does not expose raw hat data.
         * Direction transitions are therefore represented as hat
         * assignments when no analog-axis transition was detected.
         */
        for (int i = 0; i < JoystickDirectionCount; ++i)
        {
            if (!m_JoystickDevice->WasDirectionPressed(
                    static_cast<vgd::Joystick::Direction>(i)))
            {
                continue;
            }

            assignment->type = HAT;
            assignment->num = 0;
            assignment->x_axis =
                i == vgd::Joystick::DirectionLeft ||
                i == vgd::Joystick::DirectionRight;

            assignment->negative_axis =
                i == vgd::Joystick::DirectionLeft ||
                i == vgd::Joystick::DirectionUp;

            detected = true;
            break;
        }

        if (detected || hasInput(INPUT_NO_MOTION))
            break;

        oldAxis[0] = newAxis[0];
        oldAxis[1] = newAxis[1];
    }

    return detected;
}

bool joystick_assignment_cmp(
    const Joystick_assignment* a,
    const Joystick_assignment* b)
{
    if (a == NULL || b == NULL || a->type != b->type)
        return false;

    switch (a->type)
    {
    case NONE:
        return true;

    case AXIS:
        return a->num == b->num &&
               a->negative_axis == b->negative_axis;

    case BUTTON:
        return a->num == b->num;

    case HAT:
        return a->num == b->num &&
               a->x_axis == b->x_axis &&
               a->negative_axis == b->negative_axis;
    }

    return false;
}

}
