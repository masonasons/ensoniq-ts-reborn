#pragma once
// A minimal Audio Unit host for the app checks (Mac only, A144): loads a built .component into this process, registers
// it for this process alone (AudioComponentRegister: nothing is installed in the user's plug-in folders), gives it an
// .aupreset as a host does (kAudioUnitProperty_ClassInfo) and reads back what the AU then saves. Plain C++ API, so
// app_tests.cpp includes no Apple header next to JUCE's.
#include <string>
#include <vector>

struct AuPresetResult {
    std::string error;              // empty: the preset was loaded and the state read back
    std::string presetName;         // kAudioUnitProperty_PresentPreset after the load, as a host shows it
    std::vector<char> pluginState;  // the "jucePluginState" data of the AU's ClassInfo after the load
};

// `renderBlocks` blocks of 512 frames at 48 kHz are rendered after the load, so the machine can take the selection.
AuPresetResult auLoadPreset(const std::string& componentPath, const std::string& presetPath, int renderBlocks);
