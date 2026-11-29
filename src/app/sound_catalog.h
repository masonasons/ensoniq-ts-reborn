#pragma once
// The TS's sounds as preset files see them (A143): every slot a MIDI selection reaches, named by the emulated TS itself
// (the name its display underlines once selected), and played for a Komplete Kontrol preview. JUCE-free, no file I/O:
// the app's exporter (app/source/PresetExport.h) writes the files. Each SoundCatalog owns an engine, booted cold, so
// the user-memory slots are named from the factory memory. Not for the audio thread; one thread per catalog.
#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "app/engine.h"

namespace ens::app {

// DECISION A143: a slot is a BankSet (MIDI bank select LSB 0-9: U0, U1 user memory, R2-R7 ROM, S8, S9 sampled) and a
// program: 0-59 the sounds (bank = program / 6, position = program % 6), 60-119 the 60 presets, which live in user
// memory whatever BankSet is current (the OS selects them with LSB 0). docs/ts-hardware-interface.md, "MIDI".
struct SoundSlot {
    uint8_t bankSet;
    uint8_t program;
    bool preset() const { return program >= 60; }
    bool userMemory() const { return preset() || bankSet < 2; }
    int bank() const { return (program % 60) / 6; }
    int position() const { return program % 6 + 1; }  // 1-6: Soft1-Soft6
};

// The 540 slots, in catalogue order: the sounds of U0, U1, R2-R7, then the presets.
std::vector<SoundSlot> soundSlots();
// The group a slot is filed under: "U0 User BankSet", "R3 ROM BankSet", "Presets".
std::string slotGroup(SoundSlot s);
// Its place, as the TS's bank pages show it: "R3-2" (BankSet R3, bank 2) or "Preset bank 2".
std::string slotPlace(SoundSlot s);
// The bytes that select it on channel 1, as a panel pick sends them (A105): B0 00 00 20 ll C0 pp.
std::array<uint8_t, 7> selectBytes(SoundSlot s);
// The selected sound's name on the play screen, empty when no name is underlined.
std::string selectedSoundName(const ts::PanelState& panel);

// DECISION A143: an NKS sound type from words in the name (the TS has no type of its own): {type, sub-type}, both
// empty when no word matches. Also picks the preview's phrase.
std::pair<std::string, std::string> soundType(const std::string& name);

class SoundCatalog {
public:
    // A cold engine of its own at `rate`, booted (5.4 s emulated). nullptr with err set when the ROMs are refused.
    static std::unique_ptr<SoundCatalog> create(const ts::RomSet& roms, double rate, std::string& err);

    // Selects the slot (a MIDI selection) and waits for the display; returns the name the display underlines, or ""
    // when it underlines nothing.
    std::string name(SoundSlot s);

    // DECISION A143: the slot's preview, `seconds` long, stereo at the catalog's rate (Main and Aux mixed): the
    // phrase for its sound type; when that is silent (a drum kit mapped elsewhere), a phrase on the keys that sound.
    // Normalised to a peak of 0.7 with at most +12 dB, faded out over the last 0.4 s. Selects the slot first.
    void preview(SoundSlot s, double seconds, std::vector<float>& left, std::vector<float>& right);

    struct Note {
        double start, length;
        int pitch, velocity;
    };
    // Plays notes on channel 1 into the current sound, `seconds` long, without normalising.
    void play(const std::vector<Note>& notes, double seconds, std::vector<float>& left, std::vector<float>& right);

private:
    explicit SoundCatalog(std::unique_ptr<Engine> e, double rate);
    void renderSeconds(double seconds, std::vector<float>* left, std::vector<float>* right);

    std::unique_ptr<Engine> engine_;
    double rate_;
    int block_;
    std::vector<float> ml_, mr_, al_, ar_;
};

}  // namespace ens::app
