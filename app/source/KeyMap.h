#pragma once
// DECISION A135: the computer keys that press the panel's buttons, and the speech commands. Every panel button,
// the two patch select buttons and the two contacts of Foot Switch 1 can have one key (a key with its
// modifiers); the buttons start unassigned, the commands with a default. Stored in settings.xml (AppSettings) by
// a fixed id per entry, each key as JUCE's text description, so the list's order and names may change.
#include <juce_gui_basics/juce_gui_basics.h>

#include <vector>

// What a key does.
enum class KeyCommand { ReadDisplay, ReadTopRow, ReadBottomRow, ReadLeds, SpeechOnOff, OpenSettings, KeyHelp };

struct KeyTarget {
    enum class Kind { Button, Patch, Command };
    Kind kind;
    int id;  // Button: the ts::Button code; Patch: 0 left, 1 right; Command: a KeyCommand
};

class KeyMap {
public:
    struct Entry {
        juce::String id;    // the settings name: ts::kButtons' for a button, e.g. "BANK0"
        juce::String name;  // what the settings page shows and says, e.g. "Bank 0"
        KeyTarget target;
        juce::KeyPress byDefault;  // none for every button (A135)
    };
    // Commands first, then the buttons in the panel table's order, then the patch and foot switch buttons.
    static const std::vector<Entry>& entries();

    KeyMap();  // the defaults
    const juce::KeyPress& key(int entry) const { return keys_[static_cast<size_t>(entry)]; }
    // Gives `entry` the key k. A key another entry had is taken from it: returns that entry, else -1. A reserved
    // key is refused (returns -2, nothing changes).
    int assign(int entry, const juce::KeyPress& k);
    void clear(int entry) { keys_[static_cast<size_t>(entry)] = {}; }
    void reset() { *this = KeyMap(); }
    // The entry a key press is assigned to, or -1. Letters match in either case; only the keyboard modifiers count.
    int find(const juce::KeyPress& k) const;
    // Keys no entry may take: Tab and Shift+Tab move the focus, Escape cancels a key being assigned.
    static bool reserved(const juce::KeyPress& k);
    // "Ctrl + Shift + D" (Mac: "Command + Shift + D"), or "not set".
    static juce::String describe(const juce::KeyPress& k);

    // One line per entry, "ID=description" (empty when not set). load() starts from the defaults, so an entry the
    // text lacks (a command added later) keeps its default; a key given twice stays with the first entry.
    juce::String save() const;
    static KeyMap load(const juce::String& text);

private:
    std::vector<juce::KeyPress> keys_;
};
