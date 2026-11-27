#include "PresetExport.h"

#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <thread>

#if JUCE_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif JUCE_MAC
#include <stdio.h>
#endif

#include <juce_audio_formats/juce_audio_formats.h>

using ens::app::SoundSlot;

namespace {

// The plugin's identity (app/CMakeLists.txt: PLUGIN_MANUFACTURER_CODE Tsre, PLUGIN_CODE Tsrb). The VST3 component class
// ID is JUCE's: 0xABCDEF01 0x9182FAEB 'Tsre' 'Tsrb', as the built package's moduleinfo.json has it.
constexpr const char* kVst3ClassId = "ABCDEF019182FAEB5473726554737262";
constexpr juce::int64 kVst3Uid[4] = {0xABCDEF01, 0x9182FAEB, 0x54737265, 0x54737262};
constexpr juce::int64 kAuType = 0x61756d75;          // 'aumu'
constexpr juce::int64 kAuSubtype = 0x54737262;       // 'Tsrb'
constexpr juce::int64 kAuManufacturer = 0x54737265;  // 'Tsre'
constexpr const char* kVendor = "TS Reborn";
constexpr const char* kPluginName = "TS Reborn";
constexpr int kReceiptVersion = 1;
constexpr const char* kStagePrefix = ".tsreborn-install-";
constexpr const char* kCommitMarker = "replacement-started";
constexpr double kPreviewRate = 44100.0, kPreviewSeconds = 4.0;

auto nativePath(const juce::File& f) {
#if JUCE_WINDOWS
    return std::filesystem::path(f.getFullPathName().toWideCharPointer());
#else
    return std::filesystem::path(f.getFullPathName().toRawUTF8());
#endif
}

bool occupied(const juce::File& file) { return file.exists() || file.isSymbolicLink(); }

bool moveWithoutReplacing(const juce::File& from, const juce::File& to) {
#if JUCE_WINDOWS
    return MoveFileExW(from.getFullPathName().toWideCharPointer(), to.getFullPathName().toWideCharPointer(), 0) != 0;
#elif JUCE_MAC
    return renamex_np(from.getFullPathName().toRawUTF8(), to.getFullPathName().toRawUTF8(), RENAME_EXCL) == 0;
#else
    if (occupied(to)) return false;
    std::error_code ec;
    std::filesystem::rename(nativePath(from), nativePath(to), ec);
    return !ec;
#endif
}

juce::String safeFileName(const juce::String& name, const juce::String& fallback) {
    auto s = name.removeCharacters("\\/:*?\"<>|").replaceCharacter('\t', ' ').trim();
    while (s.endsWithChar('.')) s = s.dropLastCharacters(1).trimEnd();
    if (s.isEmpty()) s = fallback;
    return s.substring(0, 120);
}

// ---- MessagePack (the subset NKS uses), big-endian as the format requires
void mpWrite(juce::MemoryOutputStream& o, const juce::var& v);
void mpLen(juce::MemoryOutputStream& o, size_t n, int fix, int fixMax, int b16, int b32) {
    if (n <= static_cast<size_t>(fixMax)) {
        o.writeByte(static_cast<char>(fix | static_cast<int>(n)));
    } else if (n <= 0xffff) {
        o.writeByte(static_cast<char>(b16));
        o.writeShortBigEndian(static_cast<short>(n));
    } else {
        o.writeByte(static_cast<char>(b32));
        o.writeIntBigEndian(static_cast<int>(n));
    }
}
void mpString(juce::MemoryOutputStream& o, const juce::String& s) {
    const auto utf8 = s.toUTF8();
    const size_t n = s.getNumBytesAsUTF8();
    if (n < 32) {
        o.writeByte(static_cast<char>(0xa0 | static_cast<int>(n)));
    } else if (n < 256) {
        o.writeByte(static_cast<char>(0xd9));
        o.writeByte(static_cast<char>(n));
    } else if (n < 65536) {
        o.writeByte(static_cast<char>(0xda));
        o.writeShortBigEndian(static_cast<short>(n));
    } else {
        o.writeByte(static_cast<char>(0xdb));
        o.writeIntBigEndian(static_cast<int>(n));
    }
    o.write(utf8.getAddress(), n);
}
void mpInt(juce::MemoryOutputStream& o, juce::int64 x) {
    if (x >= 0 && x <= 127) {
        o.writeByte(static_cast<char>(x));
    } else if (x < 0 && x >= -32) {
        o.writeByte(static_cast<char>(0xe0 | static_cast<int>(x + 32)));
    } else if (x >= 0 && x <= 0xff) {
        o.writeByte(static_cast<char>(0xcc));
        o.writeByte(static_cast<char>(x));
    } else if (x >= 0 && x <= 0xffff) {
        o.writeByte(static_cast<char>(0xcd));
        o.writeShortBigEndian(static_cast<short>(x));
    } else if (x >= 0 && x <= 0xffffffffLL) {
        o.writeByte(static_cast<char>(0xce));
        o.writeIntBigEndian(static_cast<int>(static_cast<juce::uint32>(x)));
    } else if (x >= -0x80000000LL && x <= 0x7fffffffLL) {
        o.writeByte(static_cast<char>(0xd2));
        o.writeIntBigEndian(static_cast<int>(x));
    } else {
        o.writeByte(static_cast<char>(0xd3));
        o.writeInt64BigEndian(x);
    }
}
void mpWrite(juce::MemoryOutputStream& o, const juce::var& v) {
    if (v.isVoid() || v.isUndefined()) {
        o.writeByte(static_cast<char>(0xc0));
    } else if (v.isBool()) {
        o.writeByte(static_cast<char>(static_cast<bool>(v) ? 0xc3 : 0xc2));
    } else if (v.isInt() || v.isInt64()) {
        mpInt(o, static_cast<juce::int64>(v));
    } else if (v.isDouble()) {
        o.writeByte(static_cast<char>(0xcb));
        o.writeDoubleBigEndian(static_cast<double>(v));
    } else if (v.isString()) {
        mpString(o, v.toString());
    } else if (const auto* a = v.getArray()) {
        mpLen(o, static_cast<size_t>(a->size()), 0x90, 15, 0xdc, 0xdd);
        for (const auto& e : *a) mpWrite(o, e);
    } else if (const auto* obj = v.getDynamicObject()) {
        const auto& props = obj->getProperties();
        mpLen(o, static_cast<size_t>(props.size()), 0x80, 15, 0xde, 0xdf);
        for (const auto& p : props) {
            mpString(o, p.name.toString());
            mpWrite(o, p.value);
        }
    } else {
        o.writeByte(static_cast<char>(0xc0));
    }
}

juce::var obj(std::initializer_list<std::pair<const char*, juce::var>> items) {
    auto* d = new juce::DynamicObject();
    for (const auto& [k, v] : items) d->setProperty(k, v);
    return juce::var(d);
}

juce::var arr(std::initializer_list<juce::var> items) {
    juce::Array<juce::var> a;
    for (const auto& v : items) a.add(v);
    return juce::var(a);
}

// RIFF chunk: id, little-endian size, data, a pad byte to an even size.
void riffChunk(juce::MemoryOutputStream& o, const char* id, const juce::MemoryBlock& data) {
    o.write(id, 4);
    o.writeInt(static_cast<int>(data.getSize()));
    o.write(data.getData(), data.getSize());
    if (data.getSize() & 1) o.writeByte(0);
}

// An NKS chunk body: version 1 (little-endian) and a MessagePack value.
juce::MemoryBlock nksMsgpack(const juce::var& v) {
    juce::MemoryOutputStream o;
    o.writeInt(1);
    mpWrite(o, v);
    return o.getMemoryBlock();
}

// A UUID fixed per slot and name (Komplete Kontrol keeps favourites and tags by it across installs).
juce::String presetUuid(SoundSlot s, const juce::String& name) {
    const auto key = "tsreborn/" + juce::String(s.bankSet) + "/" + juce::String(s.program) + "/" + name;
    juce::uint8 raw[16];
    juce::uint64 h1 = 1469598103934665603ULL, h2 = 0x9e3779b97f4a7c15ULL;
    for (auto c : key) {  // two FNV-1a style 64-bit hashes
        h1 = (h1 ^ static_cast<juce::uint64>(c)) * 1099511628211ULL;
        h2 = (h2 ^ static_cast<juce::uint64>(c)) * 0x100000001b3ULL + 0x632be59bd9b4e019ULL;
    }
    for (int i = 0; i < 8; ++i) {
        raw[i] = static_cast<juce::uint8>(h1 >> (8 * i));
        raw[8 + i] = static_cast<juce::uint8>(h2 >> (8 * i));
    }
    raw[6] = static_cast<juce::uint8>((raw[6] & 0x0f) | 0x50);  // RFC 4122: version 5 (name-based), variant 10
    raw[8] = static_cast<juce::uint8>((raw[8] & 0x3f) | 0x80);
    return juce::Uuid(raw).toDashedString();
}

// DECISION A144: Komplete Kontrol's knob page: the host parameters (A111) by their VST3 ids, as JUCE's wrapper makes
// them from the parameter ids (VST3ClientExtensions::convertJuceParameterId, Studio One compatible: the default).
juce::var nksKnobPages() {
    juce::Array<juce::var> page;
    const std::pair<const char*, const char*> knobs[] = {{"volume", "Volume"},         {"dataEntry", "Data Entry"},
                                                         {"modWheel", "Mod Wheel"},     {"pitchWheel", "Pitch Wheel"},
                                                         {"cvPedal", "CV Pedal"},       {"sound", "Sound"}};
    bool first = true;
    for (const auto& [id, name] : knobs) {
        auto k = obj({{"autoname", false},
                      {"id", static_cast<juce::int64>(juce::VST3ClientExtensions::convertJuceParameterId(id, true))},
                      {"name", juce::String(name)},
                      {"vflag", false}});
        if (first) k.getDynamicObject()->setProperty("section", "TS-10");
        first = false;
        page.add(k);
    }
    juce::Array<juce::var> pages;
    pages.add(juce::var(page));
    return obj({{"ni8", juce::var(pages)}});
}

bool writeOgg(const juce::File& file, const std::vector<float>& left, const std::vector<float>& right) {
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream = file.createOutputStream();
    if (stream == nullptr) return false;
    juce::OggVorbisAudioFormat ogg;
    auto writer = ogg.createWriterFor(stream, juce::AudioFormatWriterOptions{}
                                                  .withSampleRate(kPreviewRate)
                                                  .withNumChannels(2)
                                                  .withBitsPerSample(16)
                                                  .withQualityOptionIndex(2));  // 96 kbps
    if (writer == nullptr) return false;
    const float* channels[2] = {left.data(), right.data()};
    return writer->writeFromFloatArrays(channels, 2, static_cast<int>(left.size()));
}

// One output format: its root, the files written this time, and the receipt of the last run (as the HS2 Port's).
struct Target {
    Target(const juce::File& destination, const char* suffix) : root(destination), extension(suffix) {}

    juce::File root;
    juce::String extension;
    juce::File stage;
    juce::StringArray written;  // relative paths
    std::set<juce::String> previous;
    std::map<juce::String, std::set<juce::String>> used;  // folder -> lower-case file names taken this run
    juce::File receipt() const { return root.getChildFile(".tsreborn-" + extension.substring(1) + "-presets.json"); }
    juce::String relative(const juce::File& file) const {
        return file.getRelativePathFrom(root).replaceCharacter('\\', '/');
    }
    juce::File staged(const juce::File& file) const { return stage.getChildFile("new/" + relative(file) + ".stage"); }

    bool contains(const juce::File& file) const {
        std::error_code ec;
        const auto base = std::filesystem::weakly_canonical(nativePath(root), ec);
        if (ec) return false;
        const auto resolved = std::filesystem::weakly_canonical(nativePath(file), ec);
        if (ec) return false;
        const auto rel = resolved.lexically_relative(base);
        return !rel.empty() && !rel.is_absolute() && *rel.begin() != ".." && rel != ".";
    }

    juce::File fileFor(const juce::String& folder, const juce::String& name) {
        auto& taken = used[folder];
        juce::String candidate = name;
        const auto available = [&](const juce::String& stem) {
            const auto rel = folder + "/" + stem + extension;
            const auto preview = folder + "/.previews/" + stem + extension + ".ogg";
            const auto free = [&](const juce::String& path) {
                return previous.count(path) != 0 || !occupied(root.getChildFile(path));
            };
            return free(rel) && (extension != ".nksf" || free(preview));
        };
        for (int n = 2; taken.count(candidate.toLowerCase()) != 0 || !available(candidate); ++n)
            candidate = name + " (" + juce::String(n) + ")";
        taken.insert(candidate.toLowerCase());
        return root.getChildFile(folder + "/" + candidate + extension);
    }

    bool readPrevious() {
        const auto manifest = receipt();
        if (!occupied(manifest)) return true;
        if (!manifest.existsAsFile() || manifest.isSymbolicLink() || !contains(manifest)) return false;
        const auto json = juce::JSON::parse(manifest);
        const auto* files = json["files"].getArray();
        if (json["product"].toString() != kPluginName || static_cast<int>(json["formatVersion"]) != kReceiptVersion ||
            files == nullptr)
            return false;
        for (const auto& f : *files) {
            const auto rel = f.toString().replaceCharacter('\\', '/');
            if (rel.isEmpty() || juce::File::isAbsolutePath(rel)) continue;
            const auto file = root.getChildFile(rel);
            const bool preview = extension == ".nksf" && file.getFileName().endsWithIgnoreCase(extension + ".ogg") &&
                                 file.getParentDirectory().getFileName() == ".previews";
            if (relative(file) == rel && file.isAChildOf(root) && (file.hasFileExtension(extension) || preview) &&
                file.existsAsFile() && !file.isSymbolicLink() && contains(file))
                previous.insert(rel);
        }
        return true;
    }

    bool writeReceipt() const {
        juce::Array<juce::var> files;
        for (const auto& w : written) files.add(w);
        const auto json =
            obj({{"product", kPluginName}, {"formatVersion", kReceiptVersion}, {"files", juce::var(files)}});
        return staged(receipt()).replaceWithText(juce::JSON::toString(json));
    }
};

struct PresetTransaction {
    struct Move {
        juce::File from, to;
    };
    std::vector<Move> moved;
    std::vector<juce::File> stages, createdDirs;
    bool keepRecovery = false;

    ~PresetTransaction() {
        if (!keepRecovery)
            for (const auto& stage : stages) stage.deleteRecursively(false);
    }

    bool makeLiveDirectory(const juce::File& root, const juce::File& dir) {
        if (dir == root) return dir.isDirectory();
        if (!dir.isAChildOf(root) || dir.isSymbolicLink() || !makeLiveDirectory(root, dir.getParentDirectory()))
            return false;
        if (dir.isDirectory()) return true;
        if (!dir.createDirectory()) return false;
        createdDirs.push_back(dir);
        return true;
    }

    bool move(const juce::File& from, const juce::File& to) {
        moved.push_back({from, to});
        if (moveWithoutReplacing(from, to)) return true;
        moved.pop_back();
        return false;
    }

    void rollback(juce::StringArray& errors) {
        for (auto it = moved.rbegin(); it != moved.rend(); ++it)
            if (!moveWithoutReplacing(it->to, it->from)) {
                errors.add("Could not restore " + it->from.getFullPathName() + " from " + it->to.getFullPathName());
                keepRecovery = true;
            }
        for (auto it = createdDirs.rbegin(); it != createdDirs.rend(); ++it)
            if (it->getNumberOfChildFiles(juce::File::findFilesAndDirectories) == 0) it->deleteFile();
        if (keepRecovery)
            for (const auto& stage : stages) errors.add("Recovery files kept in " + stage.getFullPathName());
        else
            errors.add("The previous preset files were restored.");
    }

    bool install(Target& target, juce::StringArray& errors) {
        const auto fail = [&](const juce::File& file) {
            errors.add("Cannot replace presets at " + file.getFullPathName());
            return false;
        };
        const auto save = [&](const juce::File& file) {
            const auto backup = target.stage.getChildFile("backup/" + target.relative(file) + ".stage");
            return target.contains(file) && !file.isSymbolicLink() && file.existsAsFile() &&
                   backup.getParentDirectory().createDirectory() && move(file, backup);
        };
        for (const auto& rel : target.previous) {
            const auto file = target.root.getChildFile(rel);
            if (occupied(file) && !save(file)) return fail(file);
        }
        const auto receipt = target.receipt();
        if (occupied(receipt) && !save(receipt)) return fail(receipt);
        for (const auto& rel : target.written) {
            const auto file = target.root.getChildFile(rel);
            if (!target.contains(file) || !makeLiveDirectory(target.root, file.getParentDirectory()) ||
                !move(target.staged(file), file))
                return fail(file);
        }
        return move(target.staged(receipt), receipt) || fail(receipt);
    }
};

// Runs `work(catalog, index)` for indexes 0..count-1 on `threads` workers, each with a catalog of its own (made on
// first use and kept in `catalogs` for the next pass). The calling thread reports progress every 100 ms.
void inParallel(const ens::ts::RomSet& roms, std::vector<std::unique_ptr<ens::app::SoundCatalog>>& catalogs,
                int count, const std::function<void(ens::app::SoundCatalog&, int)>& work,
                const std::function<void(int, int)>& report, const std::atomic<bool>* cancel,
                juce::StringArray& errors) {
    std::atomic<int> next{0}, done{0}, running{static_cast<int>(catalogs.size())};
    std::mutex errorMu;
    std::vector<std::thread> workers;
    for (size_t w = 0; w < catalogs.size(); ++w)
        workers.emplace_back([&, w] {
            struct Leave {
                std::atomic<int>& n;
                ~Leave() { --n; }
            } leave{running};
            if (catalogs[w] == nullptr) {
                std::string err;
                catalogs[w] = ens::app::SoundCatalog::create(roms, kPreviewRate, err);
                if (catalogs[w] == nullptr) {
                    const std::lock_guard<std::mutex> lock(errorMu);
                    errors.add("The TS could not start: " + juce::String(err));
                    return;
                }
            }
            for (int i = next++; i < count; i = next++) {
                if (cancel != nullptr && cancel->load()) return;
                work(*catalogs[w], i);
                ++done;
            }
        });
    while (running.load() > 0) {
        if (report) report(done.load(), count);
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    for (auto& t : workers) t.join();
    if (report) report(done.load(), count);
}
}  // namespace

juce::MemoryBlock presetState(SoundSlot slot) {
    juce::XmlElement xml("TSState");
    xml.setAttribute("version", 1);
    xml.setAttribute("preset", 1);
    const auto b = ens::app::selectBytes(slot);
    xml.setAttribute("select", juce::String::toHexString(b.data(), static_cast<int>(b.size()), 0));
    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary(xml, mb);
    return mb;
}

juce::MemoryBlock makeVstPreset(const juce::MemoryBlock& componentState) {
    juce::MemoryOutputStream o;
    o.write("VST3", 4);
    o.writeInt(1);              // format version
    o.write(kVst3ClassId, 32);  // ASCII class ID
    const juce::int64 dataStart = 48;  // the header's size
    const juce::int64 listOffset = dataStart + static_cast<juce::int64>(componentState.getSize());
    o.writeInt64(listOffset);
    o.write(componentState.getData(), componentState.getSize());
    o.write("List", 4);
    o.writeInt(1);
    o.write("Comp", 4);
    o.writeInt64(dataStart);
    o.writeInt64(static_cast<juce::int64>(componentState.getSize()));
    return o.getMemoryBlock();
}

juce::String makeAuPreset(const juce::MemoryBlock& state, const juce::String& name) {
    juce::String s;
    s << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      << "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
      << "<plist version=\"1.0\">\n<dict>\n"
      << "\t<key>jucePluginState</key>\n\t<data>" << juce::Base64::toBase64(state.getData(), state.getSize())
      << "</data>\n"
      << "\t<key>manufacturer</key>\n\t<integer>" << kAuManufacturer << "</integer>\n"
      << "\t<key>name</key>\n\t<string>" << name.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")
      << "</string>\n"
      << "\t<key>subtype</key>\n\t<integer>" << kAuSubtype << "</integer>\n"
      << "\t<key>type</key>\n\t<integer>" << kAuType << "</integer>\n"
      << "\t<key>version</key>\n\t<integer>0</integer>\n"
      << "</dict>\n</plist>\n";
    return s;
}

juce::String presetName(SoundSlot slot, const juce::String& soundName) {
    const auto n = soundName.isNotEmpty() ? soundName : juce::String("Sound");
    return juce::String(slot.bank()) + "-" + juce::String(slot.position()) + " " + n;
}

juce::MemoryBlock makeNksPreset(SoundSlot slot, const juce::String& name, const juce::MemoryBlock& vstPreset) {
    const auto type = ens::app::soundType(name.toStdString());
    juce::var types = juce::var(juce::Array<juce::var>());
    if (!type.first.empty()) types = arr({arr({juce::String(type.first), juce::String(type.second)})});
    // DECISION A143: a user-memory slot plays what the instance's memory holds there; the name is the factory one.
    const auto place = juce::String(ens::app::slotPlace(slot)) + ", position " + juce::String(slot.position());
    const auto comment = slot.userMemory()
                             ? place + " in user memory: plays what this instance's memory holds there (" + name +
                                   " in the factory memory)."
                             : place + " (ROM).";
    const auto nisi = obj({{"author", juce::String("Ensoniq")},
                           {"bankchain", arr({juce::String(kPluginName), juce::String(ens::app::slotGroup(slot)),
                                              juce::String(ens::app::slotPlace(slot))})},
                           {"characters", juce::var(juce::Array<juce::var>())},
                           {"comment", comment},
                           {"deviceType", "INST"},
                           {"name", presetName(slot, name)},
                           {"types", types},
                           {"uuid", presetUuid(slot, name)},
                           {"vendor", kVendor}});
    const auto plid = obj({{"VST.magic", 0},
                           {"VST3.uid", arr({kVst3Uid[0], kVst3Uid[1], kVst3Uid[2], kVst3Uid[3]})},
                           {"pluginName", kPluginName},
                           {"pluginVendor", kVendor}});
    juce::MemoryOutputStream pchk;
    pchk.writeInt(1);
    pchk.write(vstPreset.getData(), vstPreset.getSize());

    juce::MemoryOutputStream body;
    body.write("NIKS", 4);
    riffChunk(body, "NISI", nksMsgpack(nisi));
    riffChunk(body, "NICA", nksMsgpack(nksKnobPages()));
    riffChunk(body, "PLID", nksMsgpack(plid));
    riffChunk(body, "PCHK", pchk.getMemoryBlock());
    juce::MemoryOutputStream o;
    o.write("RIFF", 4);
    o.writeInt(static_cast<int>(body.getDataSize()));
    o.write(body.getData(), body.getDataSize());
    return o.getMemoryBlock();
}

juce::File defaultVst3PresetFolder() {
#if JUCE_MAC
    return juce::File::getSpecialLocation(juce::File::userHomeDirectory)
        .getChildFile("Library/Audio/Presets")
        .getChildFile(kVendor)
        .getChildFile(kPluginName);
#else
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("VST3 Presets")
        .getChildFile(kVendor)
        .getChildFile(kPluginName);
#endif
}

juce::File defaultAuPresetFolder() {
#if JUCE_MAC
    return defaultVst3PresetFolder();  // ~/Library/Audio/Presets/<manufacturer>/<plugin>
#else
    return {};
#endif
}

juce::File defaultNksPresetFolder() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
        .getChildFile("Native Instruments/User Content")
        .getChildFile(kPluginName);
}

bool kompleteKontrolInstalled() {
#if JUCE_WINDOWS
    const auto dir = juce::WindowsRegistry::getValue(
        "HKEY_LOCAL_MACHINE\\SOFTWARE\\Native Instruments\\Komplete Kontrol\\InstallDir");
    if (dir.isNotEmpty() && juce::File::isAbsolutePath(dir) &&
        juce::File(dir).getChildFile("Komplete Kontrol.exe").existsAsFile())
        return true;
    return juce::File::getSpecialLocation(juce::File::globalApplicationsDirectory)
        .getChildFile("Native Instruments\\Komplete Kontrol\\Komplete Kontrol.exe")
        .existsAsFile();
#elif JUCE_MAC
    for (const auto* path : {"/Applications/Native Instruments/Komplete Kontrol/Komplete Kontrol.app",
                             "/Applications/Native Instruments/Komplete Kontrol.app",
                             "/Applications/Komplete Kontrol.app"})
        if (juce::File(path).exists()) return true;
    return false;
#else
    return false;
#endif
}

PresetExportResult exportPresets(const ens::ts::RomSet& roms, const PresetExportOptions& options,
                                 const PresetProgress& progress,
                                 const std::atomic<bool>* cancel) {
    PresetExportResult result;
    static std::mutex exportMutex;
    const std::unique_lock<std::mutex> processLock(exportMutex, std::try_to_lock);
    juce::InterProcessLock exportLock("TSRebornPresetExport");
    if (!processLock.owns_lock() || !exportLock.enter(0)) {
        result.errors.add("Another preset installation is in progress.");
        return result;
    }
    const auto cancelled = [&] { return cancel != nullptr && cancel->load(); };

    PresetTransaction transaction;
    std::vector<Target> targets;
    if (options.vst3Root != juce::File()) targets.emplace_back(options.vst3Root, ".vstpreset");
    if (options.auRoot != juce::File()) targets.emplace_back(options.auRoot, ".aupreset");
    if (options.nksRoot != juce::File()) targets.emplace_back(options.nksRoot, ".nksf");
    for (auto& t : targets) {
        if (!t.root.createDirectory()) {
            result.errors.add("Cannot create " + t.root.getFullPathName());
            return result;
        }
        for (const auto& dir :
             t.root.findChildFiles(juce::File::findDirectories, false, juce::String(kStagePrefix) + "*"))
            if (dir.getChildFile(kCommitMarker).exists()) {
                result.errors.add("An interrupted installation has recovery files in " + dir.getFullPathName());
                return result;
            }
        if (!t.readPrevious()) {
            result.errors.add("Cannot read the previous preset receipt in " + t.root.getFullPathName());
            return result;
        }
        // A staging folder inside the destination: the final moves stay on one volume.
        t.stage = t.root.getChildFile(juce::String(kStagePrefix) + juce::Uuid().toString());
        if (occupied(t.stage) || !t.stage.getChildFile("new").createDirectory()) {
            result.errors.add("Cannot stage presets in " + t.root.getFullPathName());
            return result;
        }
        transaction.stages.push_back(t.stage);
    }

    const auto slots = options.slots.empty() ? ens::app::soundSlots() : options.slots;
    const int total = static_cast<int>(slots.size());
    const int hw = static_cast<int>(std::thread::hardware_concurrency());
    const int threads = std::clamp(options.threads > 0 ? options.threads : std::min(8, hw - 1), 1, std::max(1, total));
    std::vector<std::unique_ptr<ens::app::SoundCatalog>> catalogs(static_cast<size_t>(threads));

    // DECISION A143: the names, read from the emulated TS's display (cold memory: the factory sounds).
    std::vector<std::string> names(static_cast<size_t>(total));
    inParallel(
        roms, catalogs, total,
        [&](ens::app::SoundCatalog& c, int i) {
            names[static_cast<size_t>(i)] = c.name(slots[static_cast<size_t>(i)]);
        },
        [&](int done, int count) {
            if (progress) progress(done, count, "Reading the sound names");
        },
        cancel, result.errors);
    if (!result.errors.isEmpty()) return result;
    if (cancelled()) {
        result.errors.add("Cancelled before replacement.");
        return result;
    }

    // The files, staged; the previews' places noted for the next pass.
    std::vector<juce::File> previewFiles(static_cast<size_t>(total));
    std::vector<int> previewTargets;
    for (int i = 0; i < total; ++i) {
        const auto slot = slots[static_cast<size_t>(i)];
        const juce::String name = names[static_cast<size_t>(i)];
        const auto state = presetState(slot);
        const auto vst = makeVstPreset(state);
        const auto shown = presetName(slot, name);
        const auto folder = safeFileName(ens::app::slotGroup(slot), "Sounds");
        const auto fileName = safeFileName(shown, "Sound");
        for (auto& t : targets) {
            const auto live = t.fileFor(folder, fileName);
            const auto file = t.staged(live);
            bool ok = file.getParentDirectory().createDirectory();
            if (ok && t.extension == ".vstpreset") ok = file.replaceWithData(vst.getData(), vst.getSize());
            if (ok && t.extension == ".aupreset") ok = file.replaceWithText(makeAuPreset(state, shown));
            if (ok && t.extension == ".nksf") {
                const auto nks = makeNksPreset(slot, name, vst);
                ok = file.replaceWithData(nks.getData(), nks.getSize());
                if (ok && options.nksPreviews) {
                    const auto ogg = live.getParentDirectory().getChildFile(".previews").getChildFile(
                        live.getFileName() + ".ogg");
                    previewFiles[static_cast<size_t>(i)] = t.staged(ogg);
                    ok = previewFiles[static_cast<size_t>(i)].getParentDirectory().createDirectory();
                    t.written.add(t.relative(ogg));
                    previewTargets.push_back(i);
                }
            }
            if (!ok) {
                result.errors.add("Cannot stage " + live.getFullPathName());
                return result;
            }
            t.written.add(t.relative(live));
        }
        ++result.presets;
    }

    // DECISION A143: the Komplete Kontrol previews, played by the emulated TS, several engines at once.
    if (!previewTargets.empty()) {
        std::mutex failMu;
        inParallel(
            roms, catalogs, static_cast<int>(previewTargets.size()),
            [&](ens::app::SoundCatalog& c, int k) {
                const int i = previewTargets[static_cast<size_t>(k)];
                std::vector<float> l, r;
                c.preview(slots[static_cast<size_t>(i)], kPreviewSeconds, l, r);
                const bool ok = writeOgg(previewFiles[static_cast<size_t>(i)], l, r);
                const std::lock_guard<std::mutex> lock(failMu);
                if (ok) {
                    ++result.previews;
                } else {
                    ++result.previewFailures;
                    result.errors.add("No preview for " + juce::String(names[static_cast<size_t>(i)]) +
                                      ": cannot write " +
                                      previewFiles[static_cast<size_t>(i)].getFullPathName());
                }
            },
            [&](int done, int count) {
                if (progress) progress(done, count, "Recording the Komplete Kontrol previews");
            },
            cancel, result.errors);
    }
    if (cancelled()) result.errors.add("Cancelled before replacement.");
    if (result.errors.isEmpty() && result.presets == 0 && !targets.empty()) result.errors.add("No presets to write.");
    if (result.errors.isEmpty())
        for (auto& t : targets)
            if (!t.writeReceipt()) result.errors.add("Cannot stage the receipt in " + t.root.getFullPathName());
    if (result.errors.isEmpty())
        for (const auto& stage : transaction.stages)
            if (!stage.getChildFile(kCommitMarker).create())
                result.errors.add("Cannot prepare the replacement in " + stage.getFullPathName());
    if (result.errors.isEmpty() && cancelled()) result.errors.add("Cancelled before replacement.");
    if (result.errors.isEmpty()) {
        if (progress) progress(total, total, "Putting the files in place");
        // Once live moves begin, finish or roll back, never leaving a part-replaced folder.
        for (auto& t : targets)
            if (!transaction.install(t, result.errors)) {
                transaction.rollback(result.errors);
                break;
            }
    }
    if (!result.errors.isEmpty()) result.presets = result.previews = 0;
    return result;
}
