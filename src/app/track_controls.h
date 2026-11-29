#pragma once

#include <array>
#include <cstdint>

namespace ens::app {

// TS-10 Musician's Manual, Sections 5 and 12. The neutral host values do
// not overwrite a patch's programmed values when an instance opens.
struct TrackControl {
    const char* id;
    const char* name;
    uint8_t midiCC;
    uint8_t normal;
    bool centered;
};

inline constexpr std::array<TrackControl, 7> kTrackControls{{
    {"trackLevel", "Track Level", 7, 127, false},
    {"trackPan", "Pan", 10, 64, true},
    {"trackAttack", "Attack", 73, 64, true},
    {"trackRelease", "Release", 72, 64, true},
    {"trackBrightness", "Brightness", 74, 64, true},
    {"trackTimbre", "Timbre", 71, 64, false},
    {"trackRate", "Mod Rate", 75, 64, true},
}};

struct BusControl {
    const char* id;
    const char* name;
};

// Matches the FX1, FX2, Dry, and Aux routing order in Board::route.
inline constexpr std::array<BusControl, 4> kBusControls{{
    {"fx1Input", "FX1 Input"},
    {"fx2Input", "FX2 Input"},
    {"dryInput", "Dry Input"},
    {"auxOutput", "Aux Output"},
}};
}  // namespace ens::app
