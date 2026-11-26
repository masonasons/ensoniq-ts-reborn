#pragma once
// The front-panel editor (from KS-32 Reborn's): the TS-10 panel drawn from the JUCE-free layout table
// (src/app/panel_layout.h), scaled uniformly to the window (A112). The display and LEDs follow the
// engine's snapshot (A113); the buttons post press and release, with the chord latch (A114); the sliders
// and wheels are the host parameters (A111), and the keys play with a strike (A115). The gear opens the
// settings page; the disk drive opens the drive's menu, and a file dropped on the panel goes in the drive (A119).
// Plan 8: the display's changes are spoken through Prism (A132, A133), the computer keys press the buttons and
// run the speech commands as the key map says (A135), and key help says what a key does instead of doing it
// (A136).
#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <memory>
#include <vector>

#include "AppSettings.h"
#include "KeyMap.h"
#include "Speech.h"
#include "app/display_speech.h"
#include "app/engine.h"

class TsProcessor;

class PanelEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    explicit PanelEditor(TsProcessor& p);
    ~PanelEditor() override;
    void resized() override;

    // Used by the parts.
    // False when the queue is full (A102), there is no engine, or the engine was just replaced (the
    // parts are then reset and nothing reaches the new engine). The parts retry from the timer.
    bool post(const ens::app::Event& e);
    juce::RangedAudioParameter* param(const char* id);  // a host parameter (A111)
    void openSettings();
    const ens::app::Snapshot& snap() const { return snap_; }
    bool blinkOn() const { return blinkOn_; }
    bool hexCodes() const { return hexCodes_; }
    void toggleHexCodes();
    juce::String romError() const;  // empty while the engine runs
    juce::String slotText() const;  // the disk drive's (A119)
    void driveMenu(juce::Component* target);
    // The two rows the display shows, the engine's or the reason there is none (romError), and their underline
    // masks (the OS's selection, A138; none for the reason).
    void displayRows(char (&rows)[2][40], uint64_t (&underline)[2]) const;

    // A key pressed while the panel has the focus, from the focused part or the editor itself. `focused` names the
    // focused button, for key help's answer about Space. True when the key was used (A135, A136).
    bool panelKey(const juce::KeyPress& k, const juce::String& focused = {});
    bool keyHelp() const { return keyHelp_; }
    void runCommand(KeyCommand c);
    // Reads the key map and the speech mode from the settings file again (the settings page changed them).
    void settingsChanged();

    bool keyPressed(const juce::KeyPress& k) override { return panelKey(k); }
    bool keyStateChanged(bool isKeyDown) override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override { return files.size() == 1; }
    void filesDropped(const juce::StringArray& files, int, int) override;

    // The checks: whether a key is still down (JUCE's KeyPress::isKeyCurrentlyDown otherwise), and speaking the
    // display's changes though the editor is not on the screen (it never speaks by itself then).
    void setKeyDownQueryForTests(std::function<bool(int keyCode)> q) { isKeyDown_ = std::move(q); }
    void setSpeakOffscreenForTests(bool on) { speakOffscreen_ = on; }
    void tickForTests() { timerCallback(); }

private:
    void timerCallback() override;
    bool sameEngine();  // false, after resetting the parts, when the engine was replaced
    void releaseHeldKeys();  // the buttons held by mapped keys whose keys are up
    void speakChanges();
    bool inFront() const;  // the editor is on the screen and its window has the keyboard focus

    TsProcessor& proc_;
    ens::app::Engine* engine_ = nullptr;  // the engine the parts' state belongs to
    std::unique_ptr<juce::Component> board_;  // kDesignW x kDesignH design units, scaled by a transform
    juce::TooltipWindow tooltips_{this};
    std::unique_ptr<juce::DocumentWindow> settings_;
    ens::app::Snapshot snap_{};
    bool blinkOn_ = true, hexCodes_ = false, foreground_ = true;
    int ticks_ = 0;

    // Plan 8.
    AppSettings prefs_;
    juce::Time prefsStamp_;  // the settings file's time when last read
    KeyMap keys_;
    SpeechMode mode_ = SpeechMode::Automatic;
    Speech speech_;
    ens::app::DisplaySpeech talk_;
    bool keyHelp_ = false, speakOffscreen_ = false, focusTaken_ = false;
    std::function<bool(int)> isKeyDown_;
    struct Held {
        int entry, keyCode;
    };
    std::vector<Held> held_;  // the key map's buttons held down by their keys

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PanelEditor)
};
