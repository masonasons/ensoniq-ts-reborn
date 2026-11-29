// tsrpresets: writes TS Reborn's preset files from the command line, as Settings > Presets > Install presets does
// (A143, A144). After the user's HS2 Port (plugin/tools/hs2presets.cpp).
//
//   tsrpresets [--roms <ROM folder>] [--vst3 DIR] [--au DIR] [--nks DIR] [--defaults] [--no-previews] [--threads N]
//
//   tsrpresets --import-nks SOURCE --nks DIR [--no-previews]
//
// Import a TS Reborn NKS collection without needing ROMs. For example, SOURCE can be the
// TS Reborn directory of a disk-derived preset pack. Existing states and previews are copied.
// --defaults writes to the standard folders: VST3, AU on the Mac, and Komplete Kontrol's when it is installed.
// Without --roms the ROMs beside the program are used: a `roms` folder, or the ones inside the release folder's
// bundles (the Mac's release has them only there, A126).
#include <juce_audio_processors/juce_audio_processors.h>

#include <cstdio>

#include "../source/PresetExport.h"
#include "../source/RomFolder.h"

namespace {

// DECISION A144: the ROM folder when --roms is not given, in the order a release folder holds them.
juce::File romsBesideProgram() {
    const auto here = juce::File::getSpecialLocation(juce::File::currentExecutableFile).getParentDirectory();
    for (const auto* rel : {"roms", "TS Reborn.app/Contents/Resources/roms",
                            "TS Reborn.component/Contents/Resources/roms", "TS Reborn.vst3/Contents/Resources/roms"})
        if (here.getChildFile(rel).isDirectory()) return here.getChildFile(rel);
    return {};
}

}  // namespace

int main(int argc, char** argv) {
    juce::ScopedJuceInitialiser_GUI juce;  // the message manager JUCE's file and audio-format classes expect
    juce::File roms, vst3, au, nks;
    PresetExportOptions options;
    bool defaults = false;
    for (int i = 1; i < argc; ++i) {
        const juce::String a(argv[i]);
        const auto value = [&]() -> juce::String {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "%s needs a value\n", argv[i]);
                std::exit(2);
            }
            return juce::String(juce::CharPointer_UTF8(argv[++i]));
        };
        if (a == "--roms") roms = juce::File::getCurrentWorkingDirectory().getChildFile(value());
        else if (a == "--vst3") vst3 = juce::File::getCurrentWorkingDirectory().getChildFile(value());
        else if (a == "--au") au = juce::File::getCurrentWorkingDirectory().getChildFile(value());
        else if (a == "--nks") nks = juce::File::getCurrentWorkingDirectory().getChildFile(value());
        else if (a == "--import-nks")
            options.nksImportRoot = juce::File::getCurrentWorkingDirectory().getChildFile(value());
        else if (a == "--defaults") defaults = true;
        else if (a == "--no-previews") options.nksPreviews = false;
        else if (a == "--threads") options.threads = value().getIntValue();
        else {
            std::fprintf(stderr,
                         "usage: tsrpresets [--roms <ROM folder>] [--vst3 DIR] [--au DIR] [--nks DIR] [--defaults] "
                         "[--no-previews] [--threads N]\n"
                         "       tsrpresets --import-nks SOURCE --nks DIR [--no-previews]\n");
            return 2;
        }
    }
    const bool importing = options.nksImportRoot != juce::File();
    if (importing && (nks == juce::File() || vst3 != juce::File() || au != juce::File() || defaults)) {
        std::fprintf(stderr, "--import-nks requires a separate --nks destination\n");
        return 2;
    }
    if (defaults) {
        if (vst3 == juce::File()) vst3 = defaultVst3PresetFolder();
        if (au == juce::File()) au = defaultAuPresetFolder();
        if (nks == juce::File() && kompleteKontrolInstalled()) nks = defaultNksPresetFolder();
    }
    if (vst3 == juce::File() && au == juce::File() && nks == juce::File()) {
        std::fprintf(stderr, "no destination: give --vst3, --au, --nks or --defaults\n");
        return 2;
    }
    ens::ts::RomSet set;
    if (!importing) {
        if (roms == juce::File()) roms = romsBesideProgram();
        if (roms == juce::File()) {
            std::fprintf(stderr, "no ROMs beside the program: give --roms <ROM folder>\n");
            return 2;
        }
        for (const auto& s : checkRomFolder(roms, &set))
            if (s.state != RomFileStatus::Found) {
                std::fprintf(stderr, "ROM %s: %s\n", s.file.toRawUTF8(),
                             s.state == RomFileStatus::Missing ? "missing" : "wrong size");
                return 1;
            }
    }
    options.vst3Root = vst3;
    options.auRoot = au;
    options.nksRoot = nks;
    juce::String last;
    const auto result = exportPresets(set, options, [&](int done, int total, const juce::String& what) {
        if (what != last) std::printf("%s%s\n", last.isEmpty() ? "" : "\n", what.toRawUTF8());
        last = what;
        std::printf("\r  %d of %d", done, total);
        std::fflush(stdout);
    });
    std::printf("\n");
    for (const auto& e : result.errors) std::fprintf(stderr, "error: %s\n", e.toRawUTF8());
    if (!result.errors.isEmpty()) return 1;
    std::printf("%d presets written per format, %d previews\n", result.presets, result.previews);
    for (const auto& d : {vst3, au, nks})
        if (d != juce::File()) std::printf("  %s\n", d.getFullPathName().toRawUTF8());
    return 0;
}
