#ifndef VGD_KEY_MAPPER_H
#define VGD_KEY_MAPPER_H

#include "vgd/Input/Joystick.hpp"
#include "keyboard.h"
#include <string>

class VgdKeyMapper
{
public:
    static const int InputCount = 4 + vgd::Joystick::MaxButtons;
    static const int MaxKeysPerInput = 8;

    explicit VgdKeyMapper(vgd::Joystick& joystick);

    bool LoadForExecutable(const char* executableHostPath);
    bool Load(const char* filePath);
    void Update(bool enabled);
    void Reset();

private:
    vgd::Joystick& m_Joystick;
    KBD_KEYS m_Mappings[InputCount][MaxKeysPerInput];
    unsigned char m_MappingCounts[InputCount];
    bool m_KeyStates[KBD_LAST];

    std::string m_ExecutablePath;
    bool m_HasConfiguration;

    static bool ParseInput(const std::string& name, int& input);
    static KBD_KEYS ParseKey(const std::string& name);

    void InitializeDefault();
};

#endif