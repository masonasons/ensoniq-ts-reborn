#pragma once
// The app's settings: %APPDATA%\TS Reborn\settings.xml (Linux: ~/.config/TS Reborn/, Mac: ~/Library/Application
// Support/TS Reborn/, A134), shared by the Standalone and the plugins (design section 8). Each change is saved at
// once. Several AppSettings may be open on the one file (the processor's, an editor's, a settings page's, other
// plugin instances'): each setter reads the file again first, so it never writes back another's stale values.
#include <juce_data_structures/juce_data_structures.h>

#include "Speech.h"

class AppSettings {
public:
    AppSettings();
    // %APPDATA%\TS Reborn, or the folder in the environment variable TSR_SETTINGS_DIR when it is set
    // (checks that must not touch the user's own settings and memory).
    static juce::File folder();
    static juce::File file() { return folder().getChildFile("settings.xml"); }

    juce::File romFolder() const;  // juce::File() until one is chosen
    void setRomFolder(const juce::File& dir);
    juce::File memoryFile() const;  // default: ts-memory.bin in folder()
    void setMemoryFile(const juce::File& file);
    // DECISION A133: Automatic until changed.
    SpeechMode speechMode() const;
    void setSpeechMode(SpeechMode m);
    // A135: KeyMap::save()'s text; empty until a key is changed (the defaults then).
    juce::String keyMap() const;
    void setKeyMap(const juce::String& text);

    // DECISION A144: the preset folders chosen in Settings, "vst3" or "nks"; juce::File() for the standard folder.
    juce::File presetFolder(const juce::String& kind) const;
    void setPresetFolder(const juce::String& kind, const juce::File& dir);
    bool presetPreviews() const { return props_.getBoolValue("presetPreviews", true); }
    void setPresetPreviews(bool on) { set("presetPreviews", on ? "1" : "0"); }

    void reload() { props_.reload(); }  // what another AppSettings saved since

private:
    void set(const juce::String& key, const juce::String& value);

    juce::PropertiesFile props_;
};
