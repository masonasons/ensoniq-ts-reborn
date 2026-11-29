#pragma once
// Preset files for the TS's sounds (A143, A144), from the user's HS2 Port (plugin/Source/PresetExport): VST3 presets
// (.vstpreset), Audio Unit presets (.aupreset, Mac) and Komplete Kontrol NKS presets (.nksf, with an Ogg preview each).
// A preset holds only a selection (A142): its BankSet and program. Loading one keeps the instance's memory and
// controls and selects that sound. The names are read from the emulated TS on the user's ROMs when the files are
// written (src/app/sound_catalog.h); nothing of Ensoniq's is stored in the repository.
//
// Formats (as the HS2 Port writes them):
//  * .vstpreset: "VST3", version 1, the component class ID as 32 ASCII hex digits, the list offset; the component state
//    (getStateInformation's data) and a chunk list with its "Comp" entry.
//  * .aupreset: an XML property list with the AU identity (aumu, 'Tsrb', 'Tsre') and the state as "jucePluginState".
//  * .nksf: RIFF form "NIKS" with NISI (metadata), NICA (the knob page), PLID (the VST3 class ID) and PCHK (a whole
//    .vstpreset); each chunk starts with the 32-bit version 1, the first three are MessagePack maps. The preview is
//    .previews/<file name>.nksf.ogg, stereo 44.1 kHz Ogg Vorbis.
//
// Installing again replaces only the files this exporter wrote before (a receipt in each folder lists them), all at
// once after everything is staged in the folder, with the old files restored if a move fails. Presets the user saved
// there are kept.
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <functional>

#include "app/sound_catalog.h"
#include "ts/roms.h"

struct PresetExportOptions {
    juce::File vst3Root;     // .vstpreset files (empty: none)
    juce::File auRoot;       // .aupreset files (empty: none)
    juce::File nksRoot;      // .nksf files (empty: none)
    // Import an existing TS Reborn NKS collection instead of generating the factory catalog.
    // Only the NKS destination is used. Both directories must be distinct and separate.
    juce::File nksImportRoot;
    bool nksPreviews = true;  // an Ogg preview per .nksf
    int threads = 0;         // engines run at once; 0: the processor count less one, at most 8
    // The checks: only these slots (empty: all 540, ens::app::soundSlots()).
    std::vector<ens::app::SoundSlot> slots;
};

struct PresetExportResult {
    int presets = 0;                         // sounds written per format
    int previews = 0, previewFailures = 0;   // Komplete Kontrol previews written / not rendered
    juce::StringArray errors;                // empty: every file replaced
};

// Writes the preset files for every slot. `progress(done, total, what)` is called now and then on the calling thread;
// `cancel` stops before any live file is replaced. Message thread or a worker thread, never the audio thread.
using PresetProgress = std::function<void(int done, int total, const juce::String& what)>;
PresetExportResult exportPresets(const ens::ts::RomSet& roms, const PresetExportOptions& options,
                                 const PresetProgress& progress = {}, const std::atomic<bool>* cancel = nullptr);

// The standard per-user folders for this plugin on this platform.
juce::File defaultVst3PresetFolder();
juce::File defaultAuPresetFolder();  // the Mac's (empty elsewhere)
juce::File defaultNksPresetFolder();
// Komplete Kontrol is installed (Windows: its registry entry or program folder; Mac: the app).
bool kompleteKontrolInstalled();

// DECISION A142: the plugin state of a preset: <TSState version="1" preset="1" select="..."/>, no parameters, no RAM.
juce::MemoryBlock presetState(ens::app::SoundSlot slot);
// The file formats (exposed for the checks).
juce::MemoryBlock makeVstPreset(const juce::MemoryBlock& componentState);
juce::String makeAuPreset(const juce::MemoryBlock& state, const juce::String& name);
juce::MemoryBlock makeNksPreset(ens::app::SoundSlot slot, const juce::String& name, const juce::MemoryBlock& vstPreset);
// The selected sound of a running plug-in, including its RAM and captured media.
juce::MemoryBlock makeCapturedNks(const juce::String& name, const juce::MemoryBlock& state);
// The name a preset is shown and saved under: "<bank>-<position> <NAME>", e.g. "2-1 FANTASIA".
juce::String presetName(ens::app::SoundSlot slot, const juce::String& soundName);
