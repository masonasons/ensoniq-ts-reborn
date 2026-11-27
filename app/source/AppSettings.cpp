#include "AppSettings.h"

namespace {

juce::PropertiesFile::Options options() {
    juce::PropertiesFile::Options o;
    o.storageFormat = juce::PropertiesFile::storeAsXML;
    o.millisecondsBeforeSaving = 0;  // save on every change
    return o;
}

}  // namespace

AppSettings::AppSettings() : props_(file(), options()) {}

juce::File AppSettings::folder() {
    const auto env = juce::SystemStats::getEnvironmentVariable("TSR_SETTINGS_DIR", {});
    if (env.isNotEmpty()) return juce::File(env);
#if JUCE_MAC
    // DECISION A134: the Mac's place for an app's files; JUCE's userApplicationDataDirectory is ~/Library itself.
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
        .getChildFile("Application Support")
        .getChildFile("TS Reborn");
#else
    return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory).getChildFile("TS Reborn");
#endif
}

void AppSettings::set(const juce::String& key, const juce::String& value) {
    props_.reload();
    props_.setValue(key, value);
}

juce::File AppSettings::romFolder() const {
    const auto path = props_.getValue("romFolder");
    return juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
}

void AppSettings::setRomFolder(const juce::File& dir) { set("romFolder", dir.getFullPathName()); }

juce::File AppSettings::memoryFile() const {
    const auto path = props_.getValue("memoryFile");
    return juce::File::isAbsolutePath(path) ? juce::File(path) : folder().getChildFile("ts-memory.bin");
}

void AppSettings::setMemoryFile(const juce::File& file) { set("memoryFile", file.getFullPathName()); }

SpeechMode AppSettings::speechMode() const {
    const auto v = props_.getValue("speech");
    return v == "always" ? SpeechMode::Always : v == "never" ? SpeechMode::Never : SpeechMode::Automatic;
}

void AppSettings::setSpeechMode(SpeechMode m) {
    set("speech", m == SpeechMode::Always ? "always" : m == SpeechMode::Never ? "never" : "automatic");
}

juce::String AppSettings::keyMap() const { return props_.getValue("keyMap"); }

void AppSettings::setKeyMap(const juce::String& text) { set("keyMap", text); }

juce::File AppSettings::presetFolder(const juce::String& kind) const {
    const auto path = props_.getValue("presetFolder." + kind);
    return juce::File::isAbsolutePath(path) ? juce::File(path) : juce::File();
}

void AppSettings::setPresetFolder(const juce::String& kind, const juce::File& dir) {
    set("presetFolder." + kind, dir == juce::File() ? juce::String() : dir.getFullPathName());
}
