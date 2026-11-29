#pragma once
// The settings page (from KS-32 Reborn's), built for screen-reader use (A137): titled groups in a fixed Tab order,
// ROMs (the folder and its six files, A125), Audio and MIDI (the Standalone only; the host owns the devices in a
// plugin), Memory (the file, Erase A116 and, in a plugin, Copy to shared memory A117), Speech (A133) and Keys
// (A135), Presets (A144). What the page has to say is in read-only text boxes, not painted; when an action fails
// the focus moves to the box that says why.
#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>
#include <memory>
#include <vector>

#include "AccessibleControls.h"
#include "AppSettings.h"
#include "AudioMidiSettings.h"
#include "KeyMap.h"
#include "PresetExport.h"
#include "RomFolder.h"
#include "Speech.h"

class TsProcessor;

class SettingsPage : public juce::Component, private juce::Timer, private juce::ListBoxModel {
public:
    explicit SettingsPage(TsProcessor& p);
    ~SettingsPage() override;

    // After the machine was re-created or erased, or the speech mode or a key changed.
    std::function<void()> onChange;

    void paint(juce::Graphics& g) override;
    void resized() override;
    void focusFirst();  // the first control, when the window opens
    // DECISION A139: scrolls the window's view so `c` shows. JUCE leaves a control outside the window out of what a
    // screen reader sees, so Tab and Shift+Tab scroll the page to the next control before it takes the focus.
    void reveal(juce::Component& c);
    std::unique_ptr<juce::ComponentTraverser> createKeyboardFocusTraverser() override;

    // The checks: the key list as a screen reader reads it, the assignment as the keyboard makes it, and the boxes.
    juce::ListBox& keyList() { return keyList_; }
    void assignKey(int entry);  // the key catcher takes the focus; the next key pressed is the entry's
    bool catchKey(const juce::KeyPress& k);  // what the catcher does with a key (true: used)
    int catching() const { return catching_; }
    juce::String romText() const { return romFiles_.getText(); }
    juce::String memoryText() const { return memStatus_.getText(); }
    juce::String keyText() const { return keyStatus_.getText(); }
    juce::String presetText() const { return presetStatus_.getText(); }
    // DECISION A144: where Install presets writes: the folder chosen, else the standard one; NKS only when Komplete
    // Kontrol is installed or a folder was chosen; AU on the Mac.
    PresetExportOptions presetOptions() const;

private:
    void timerCallback() override;  // a memory error raised since (a failed save), the speech backend, the file
    int layout();    // places the sections; returns the page height
    void refresh();  // re-reads the ROM folder, the memory file and its note
    void changed();
    void chooseRomFolder();
    void chooseMemoryFile();
    void confirmErase();
    void confirmCopy();  // Project mode: this instance's memory to the shared file (A117)
    void keysChanged(const juce::String& note);  // saves the map, writes the note
    void confirmResetKeys();
    void reloadPrefs();  // the settings file changed elsewhere: the speech mode and the keys again
    void speechText();   // the speech box: what Prism speaks through
    void presetFoldersText();  // the two preset folder boxes (A144)
    void choosePresetFolder(const juce::String& kind);
    void confirmInstallPresets();
    void chooseNksSource();
    void saveCurrentNks();
    void startPresetInstall(const PresetExportOptions& options);
    void installFinished(const PresetExportResult& r);
    // DECISION A135: the result said through a screen reader too, queued after what it says for the focus.
    void announce(const juce::String& text) {
        if (speech_.screenReader()) speech_.say(text, false);
    }

    // The key list (A135).
    int getNumRows() override;
    void paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) override;
    juce::String getNameForRow(int row) override;
    void returnKeyPressed(int row) override { assignKey(row); }
    void deleteKeyPressed(int row) override;
    void listBoxItemDoubleClicked(int row, const juce::MouseEvent&) override { assignKey(row); }
    void selectedRowsChanged(int row) override;

    // Takes the focus while a key is being assigned: every key goes to catchKey (Tab and Escape too). A button to a
    // screen reader, so its title ("Press the key for Bank 0. Escape cancels.") is said when it takes the focus.
    class KeyCatcher : public juce::Component {
    public:
        explicit KeyCatcher(SettingsPage& page) : page_(page) { setWantsKeyboardFocus(true); }
        bool keyPressed(const juce::KeyPress& k) override { return page_.catchKey(k); }
        void focusLost(FocusChangeType) override;
        void paint(juce::Graphics& g) override;

    private:
        std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
        SettingsPage& page_;
    };

    TsProcessor& proc_;
    juce::LookAndFeel_V4 lnf_;
    AppSettings prefs_;
    Speech speech_;
    KeyMap keys_;

    tsr::Section romsSection_, audioSection_, memSection_, speechSection_, keysSection_;
    // ROMs
    juce::Label romFolderLabel_, romFilesLabel_;
    tsr::ReviewText romFolder_, romFiles_;
    juce::TextButton chooseRoms_;
    // Audio and MIDI (the Standalone only)
    std::unique_ptr<AudioMidiSettings> audio_;
    // Memory
    juce::Label memFileLabel_, memStatusLabel_;
    tsr::ReviewText memFile_, memStatus_;
    juce::TextButton changeMem_, erase_, copy_;  // copy_: Project mode only
    // Speech
    juce::Label speechModeLabel_, speechStatusLabel_;
    tsr::KeyboardChoice speechMode_;
    tsr::ReviewText speechStatus_;
    // Keys
    tsr::AccessibleList keyList_{"Keys", this};
    KeyCatcher catcher_{*this};
    juce::TextButton assign_, clearKey_, resetKeys_;
    juce::Label keyStatusLabel_;
    tsr::ReviewText keyStatus_;
    // Presets (A144): installed on a thread of its own; the page is told of progress through the message thread.
    tsr::Section presetsSection_;
    juce::Label vst3Label_, nksLabel_, presetStatusLabel_;
    tsr::ReviewText vst3Folder_, nksFolder_, presetStatus_;
    juce::TextButton vst3Choose_, vst3Default_, nksChoose_, nksDefault_, install_, cancelInstall_, importNks_, captureNks_;
    tsr::AccessibleToggle previews_{"Komplete Kontrol previews"};
    class Installer;
    std::unique_ptr<Installer> installer_;
    std::atomic<bool> cancelInstall{false};

    std::unique_ptr<juce::FileChooser> chooser_;
    juce::String memNote_;   // the memory error last shown
    juce::String voice_;     // the backend Prism picks, as last shown
    juce::Time prefsStamp_;  // the settings file's time when last read
    int catching_ = -1;      // the entry a key is being caught for
    juce::Rectangle<int> header_;
    bool laying_ = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SettingsPage)
};
