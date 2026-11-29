#include "ts/board.h"

namespace ens::ts {

// DECISION T11: 20-bit OTTO values enter the 16-bit ESP ports as sat16(v >> 4).
static int16_t sat16(int32_t v) { return static_cast<int16_t>(v < -32768 ? -32768 : v > 32767 ? 32767 : v); }
static int16_t to16(int32_t v20) { return sat16(v20 >> 4); }

Audio Board::route(const OttoFrame& f, int espSlots, int effectsMix, const BusLevels& levels) {
    // DECISION A148: FX1, FX2, Dry and Aux correspond to OTTO channels 0 to 3.
    // The first three reach ESP serial ports 0, 2 and 3 (T11).
    const auto input = [&](size_t bus, int side) {
        const auto sample = to16(f.ch[bus][side]);
        return levels[bus] == 100 ? sample : static_cast<int16_t>(sample * levels[bus] / 100);
    };
    static constexpr int kPort[] = {0, 2, 3};
    for (size_t i = 0; i < std::size(kPort); ++i) esp_.setSerialIn(kPort[i], input(i, 0), input(i, 1));
    if (espSlots > 0) esp_.advance(espSlots);
    Audio a;
    esp_.serialOut(1, a.mainL, a.mainR);
    // DECISION A146: mix the emulated Main output with the three input buses.
    // The ESP still runs, including when its output is inaudible.
    if (effectsMix < kFullEffectsMix) {
        // The firmware applies Main Volume in the ESP. Reuse its current gain on the pre-ESP tap too.
        constexpr int kMainVolumeRegister = 0x7F;
        constexpr uint32_t kUnattenuatedVolume = 0x7FFF00;
        const auto gain = std::min(esp_.gpr(kMainVolumeRegister), kUnattenuatedVolume);
        const auto blend = [&](int side, int16_t processed) {
            const int32_t sum = int32_t(input(0, side)) + input(1, side) + input(2, side);
            const auto dry = sat16(static_cast<int32_t>((int64_t(sum) * gain) / kUnattenuatedVolume));
            return sat16((processed * effectsMix + dry * (kFullEffectsMix - effectsMix)) / kFullEffectsMix);
        };
        a.mainL = blend(0, a.mainL);
        a.mainR = blend(1, a.mainR);
    }
    a.auxL = input(3, 0);
    a.auxR = input(3, 1);
    return a;
}

}  // namespace ens::ts
