#include "VgdKeyMapper.hpp"

#include <fstream>
#include <string>
#include <cstring>
#include <cctype>

static std::string Trim(const std::string& value)
{
    size_t first = value.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return "";

    size_t last = value.find_last_not_of(" \t\r\n");
    return value.substr(first, last - first + 1);
}

static std::string ToLower(const std::string& value)
{
    std::string result = value;

    for (size_t i = 0; i < result.size(); ++i)
        result[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(result[i])));

    return result;
}

VgdKeyMapper::VgdKeyMapper(vgd::Joystick& joystick)
    : m_Joystick(joystick),
    m_HasConfiguration(false)
{
    std::memset(m_KeyStates, 0, sizeof(m_KeyStates));
    InitializeDefault();
}

void VgdKeyMapper::Reset()
{
    for (int key = 1; key < KBD_LAST; ++key)
    {
        if (m_KeyStates[key])
        {
            KEYBOARD_AddKey(static_cast<KBD_KEYS>(key), false);
            m_KeyStates[key] = false;
        }
    }

    std::memset(m_Mappings, 0, sizeof(m_Mappings));
    std::memset(m_MappingCounts, 0, sizeof(m_MappingCounts));
}

bool VgdKeyMapper::LoadForExecutable(const char* executableHostPath)
{
    std::string executablePath = executableHostPath ? executableHostPath : "";

    if (executablePath == m_ExecutablePath)
        return m_HasConfiguration;

    m_ExecutablePath = executablePath;
    m_HasConfiguration = false;

    if (executablePath.empty())
    {
        InitializeDefault();
        return false;
    }

    size_t separator = executablePath.find_last_of('/');
    std::string configPath = separator != std::string::npos
        ? executablePath.substr(0, separator + 1)
        : "";

    configPath += "keymap.vgd";

    m_HasConfiguration = Load(configPath.c_str());

    if (!m_HasConfiguration)
        InitializeDefault();

    return m_HasConfiguration;
}

bool VgdKeyMapper::Load(const char* filePath)
{
    Reset();

    if (!filePath || !filePath[0])
        return false;

    std::ifstream file(filePath);

    if (!file.is_open())
        return false;

    std::string line;

    while (std::getline(file, line))
    {
        line = Trim(line);

        if (line.empty() || line[0] == '#' || line[0] == ';')
            continue;

        size_t separator = line.find('=');

        if (separator == std::string::npos)
            continue;

        std::string inputName = ToLower(Trim(line.substr(0, separator)));
        std::string keyList = ToLower(Trim(line.substr(separator + 1)));

        int input;

        if (!ParseInput(inputName, input))
            continue;

        m_MappingCounts[input] = 0;

        size_t start = 0;

        while (start <= keyList.size() && m_MappingCounts[input] < MaxKeysPerInput)
        {
            size_t end = keyList.find(',', start);
            std::string keyName = Trim(keyList.substr(start, end == std::string::npos ? std::string::npos : end - start));
            KBD_KEYS key = ParseKey(keyName);

            if (key != KBD_NONE)
                m_Mappings[input][m_MappingCounts[input]++] = key;

            if (end == std::string::npos)
                break;

            start = end + 1;
        }
    }

    bool hasMappings = false;

    for (int i = 0; i < InputCount; ++i)
    {
        if (m_MappingCounts[i] != 0)
        {
            hasMappings = true;
            break;
        }
    }

    if (!hasMappings)
        InitializeDefault();

    return hasMappings;
}

bool VgdKeyMapper::ParseInput(const std::string& name, int& input)
{
    if (name == "up")
        input = 0;
    else if (name == "down")
        input = 1;
    else if (name == "left")
        input = 2;
    else if (name == "right")
        input = 3;
    else if (name.compare(0, 6, "button") == 0)
    {
        if (name.size() <= 6)
            return false;

        char* end = 0;
        long button = std::strtol(name.c_str() + 6, &end, 10);

        if (!end || *end || button < 0 || button >= vgd::Joystick::MaxButtons)
            return false;

        input = 4 + static_cast<int>(button);
    }
    else
        return false;

    return true;
}

KBD_KEYS VgdKeyMapper::ParseKey(const std::string& name)
{
    struct KeyName
    {
        const char* name;
        KBD_KEYS key;
    };

    static const KeyName keys[] =
    {
        { "1", KBD_1 }, { "2", KBD_2 }, { "3", KBD_3 }, { "4", KBD_4 },
        { "5", KBD_5 }, { "6", KBD_6 }, { "7", KBD_7 }, { "8", KBD_8 },
        { "9", KBD_9 }, { "0", KBD_0 },
        { "q", KBD_q }, { "w", KBD_w }, { "e", KBD_e }, { "r", KBD_r },
        { "t", KBD_t }, { "y", KBD_y }, { "u", KBD_u }, { "i", KBD_i },
        { "o", KBD_o }, { "p", KBD_p }, { "a", KBD_a }, { "s", KBD_s },
        { "d", KBD_d }, { "f", KBD_f }, { "g", KBD_g }, { "h", KBD_h },
        { "j", KBD_j }, { "k", KBD_k }, { "l", KBD_l }, { "z", KBD_z },
        { "x", KBD_x }, { "c", KBD_c }, { "v", KBD_v }, { "b", KBD_b },
        { "n", KBD_n }, { "m", KBD_m },
        { "f1", KBD_f1 }, { "f2", KBD_f2 }, { "f3", KBD_f3 },
        { "f4", KBD_f4 }, { "f5", KBD_f5 }, { "f6", KBD_f6 },
        { "f7", KBD_f7 }, { "f8", KBD_f8 }, { "f9", KBD_f9 },
        { "f10", KBD_f10 }, { "f11", KBD_f11 }, { "f12", KBD_f12 },
        { "esc", KBD_esc }, { "tab", KBD_tab },
        { "backspace", KBD_backspace }, { "enter", KBD_enter },
        { "space", KBD_space },
        { "leftalt", KBD_leftalt }, { "rightalt", KBD_rightalt },
        { "leftctrl", KBD_leftctrl }, { "rightctrl", KBD_rightctrl },
        { "leftshift", KBD_leftshift }, { "rightshift", KBD_rightshift },
        { "capslock", KBD_capslock }, { "scrolllock", KBD_scrolllock },
        { "numlock", KBD_numlock },
        { "left", KBD_left }, { "right", KBD_right },
        { "up", KBD_up }, { "down", KBD_down },
        { "insert", KBD_insert }, { "home", KBD_home },
        { "pageup", KBD_pageup }, { "delete", KBD_delete },
        { "end", KBD_end }, { "pagedown", KBD_pagedown },
        { "grave", KBD_grave }, { "minus", KBD_minus },
        { "equals", KBD_equals }, { "backslash", KBD_backslash },
        { "leftbracket", KBD_leftbracket }, { "rightbracket", KBD_rightbracket },
        { "semicolon", KBD_semicolon }, { "quote", KBD_quote },
        { "period", KBD_period }, { "comma", KBD_comma },
        { "slash", KBD_slash }, { "printscreen", KBD_printscreen },
        { "pause", KBD_pause },
        { "kp1", KBD_kp1 }, { "kp2", KBD_kp2 }, { "kp3", KBD_kp3 },
        { "kp4", KBD_kp4 }, { "kp5", KBD_kp5 }, { "kp6", KBD_kp6 },
        { "kp7", KBD_kp7 }, { "kp8", KBD_kp8 }, { "kp9", KBD_kp9 },
        { "kp0", KBD_kp0 }, { "kpdivide", KBD_kpdivide },
        { "kpmultiply", KBD_kpmultiply }, { "kpminus", KBD_kpminus },
        { "kpplus", KBD_kpplus }, { "kpenter", KBD_kpenter },
        { "kpperiod", KBD_kpperiod }
    };

    for (unsigned int i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i)
    {
        if (name == keys[i].name)
            return keys[i].key;
    }

    return KBD_NONE;
}

void VgdKeyMapper::Update(bool enabled)
{
    if (!m_Joystick.IsInitialized())
        return;

    m_Joystick.Update();

    bool inputStates[InputCount] = {};

    if (enabled)
    {
        inputStates[0] = m_Joystick.IsDirectionPressed(vgd::Joystick::DirectionUp);
        inputStates[1] = m_Joystick.IsDirectionPressed(vgd::Joystick::DirectionDown);
        inputStates[2] = m_Joystick.IsDirectionPressed(vgd::Joystick::DirectionLeft);
        inputStates[3] = m_Joystick.IsDirectionPressed(vgd::Joystick::DirectionRight);

        int buttonCount = m_Joystick.GetButtonCount();

        if (buttonCount > vgd::Joystick::MaxButtons)
            buttonCount = vgd::Joystick::MaxButtons;

        for (int i = 0; i < buttonCount; ++i)
            inputStates[4 + i] = m_Joystick.IsButtonPressed(i);
    }

    bool desiredKeys[KBD_LAST] = {};

    for (int input = 0; input < InputCount; ++input)
    {
        if (!inputStates[input])
            continue;

        for (int i = 0; i < m_MappingCounts[input]; ++i)
            desiredKeys[m_Mappings[input][i]] = true;
    }

    for (int key = 1; key < KBD_LAST; ++key)
    {
        if (desiredKeys[key] != m_KeyStates[key])
        {
            KEYBOARD_AddKey(static_cast<KBD_KEYS>(key), desiredKeys[key]);
            m_KeyStates[key] = desiredKeys[key];
        }
    }
}

void VgdKeyMapper::InitializeDefault()
{
    Reset();

    m_Mappings[0][0] = KBD_up;
    m_Mappings[1][0] = KBD_down;
    m_Mappings[2][0] = KBD_left;
    m_Mappings[3][0] = KBD_right;

    for (int i = 0; i < 4; ++i)
        m_MappingCounts[i] = 1;

    static const KBD_KEYS buttonKeys[] =
    {
        KBD_leftctrl,
        KBD_space,
        KBD_leftshift,
        KBD_enter,
        KBD_esc,
        KBD_a,
        KBD_s,
        KBD_d,
        KBD_z,
        KBD_x,
        KBD_c
    };

    for (unsigned int i = 0; i < sizeof(buttonKeys) / sizeof(buttonKeys[0]); ++i)
    {
        m_Mappings[4 + i][0] = buttonKeys[i];
        m_MappingCounts[4 + i] = 1;
    }
}