#include "KeyMap.h"

#include "app/panel_layout.h"
#include "ts/panel.h"

namespace {

juce::String buttonId(int code) {
    for (const auto& b : ens::ts::kButtons)
        if (static_cast<int>(b.button) == code) return b.name;
    jassertfalse;
    return {};
}

// The panel's label on one line; a few labels read better with their group's word (the photo prints "1-6" under
// "Seq/Song Tracks", "Stop" over "Continue").
juce::String buttonName(const ens::app::Control& c) {
    using ens::ts::Button;
    switch (static_cast<Button>(c.id)) {
        case Button::Tracks1to6: return "Tracks 1-6";
        case Button::Tracks7to12: return "Tracks 7-12";
        case Button::StopContinue: return "Stop/Continue";
        default: return juce::String(c.label).replaceCharacter('\n', ' ');
    }
}

std::vector<KeyMap::Entry> build() {
    using K = KeyTarget::Kind;
    using juce::KeyPress;
    const int cmdShift = juce::ModifierKeys::commandModifier | juce::ModifierKeys::shiftModifier;
    const auto command = [](KeyCommand c) { return KeyTarget{K::Command, static_cast<int>(c)}; };
    // DECISION A135: the commands' default keys: Ctrl (Mac: Command) + Shift and a letter no screen reader takes by
    // default (letters, not digits: the Mac reports Shift+1 as "!"), and Ctrl/Command + comma for the settings (the
    // Mac's convention).
    std::vector<KeyMap::Entry> e = {
        {"READ_DISPLAY", "Read the display", command(KeyCommand::ReadDisplay), KeyPress('D', cmdShift, 0)},
        {"READ_TOP_ROW", "Read the display's top row", command(KeyCommand::ReadTopRow), KeyPress('T', cmdShift, 0)},
        {"READ_BOTTOM_ROW", "Read the display's bottom row", command(KeyCommand::ReadBottomRow),
         KeyPress('B', cmdShift, 0)},
        {"READ_LEDS", "Read the lit LEDs", command(KeyCommand::ReadLeds), KeyPress('L', cmdShift, 0)},
        {"SPEECH_ON_OFF", "Speak display changes on or off", command(KeyCommand::SpeechOnOff),
         KeyPress('S', cmdShift, 0)},
        {"OPEN_SETTINGS", "Open the settings", command(KeyCommand::OpenSettings),
         KeyPress(',', juce::ModifierKeys::commandModifier, 0)},
        // DECISION A136: key help on Ctrl+F1, the user's choice; on the Mac Command+F1, because Control+F1 is the
        // system's "turn keyboard access on or off".
        {"KEY_HELP", "Key help on or off", command(KeyCommand::KeyHelp),
         KeyPress(KeyPress::F1Key, juce::ModifierKeys::commandModifier, 0)},
    };
    for (const auto& c : ens::app::panelLayout()) {
        if (c.kind == ens::app::ControlKind::Button && c.id != ens::app::kSettingsId)
            e.push_back({buttonId(c.id), buttonName(c), {K::Button, c.id}, {}});
        else if (c.kind == ens::app::ControlKind::Patch)
            e.push_back({c.id == 0 ? "PATCH_L" : "PATCH_R", c.id == 0 ? "Patch select left" : "Patch select right",
                         {K::Patch, c.id}, {}});
    }
    using ens::ts::Button;
    e.push_back({buttonId(static_cast<int>(Button::FootSwitch1Left)), "Foot switch 1, left contact",
                 {K::Button, static_cast<int>(Button::FootSwitch1Left)}, {}});
    e.push_back({buttonId(static_cast<int>(Button::FootSwitch1Right)), "Foot switch 1, right contact (sustain)",
                 {K::Button, static_cast<int>(Button::FootSwitch1Right)}, {}});
    return e;
}

// Letters in one case and only the keyboard modifiers, so a press matches its stored key.
juce::KeyPress normal(const juce::KeyPress& k) {
    int code = k.getKeyCode();
    if (code >= 'a' && code <= 'z') code -= 'a' - 'A';
    return juce::KeyPress(code, k.getModifiers().withoutMouseButtons(), 0);
}

bool same(const juce::KeyPress& a, const juce::KeyPress& b) {
    const auto x = normal(a), y = normal(b);
    return x.getKeyCode() == y.getKeyCode() && x.getModifiers().getRawFlags() == y.getModifiers().getRawFlags();
}

}  // namespace

const std::vector<KeyMap::Entry>& KeyMap::entries() {
    static const std::vector<Entry> e = build();
    return e;
}

KeyMap::KeyMap() {
    for (const auto& e : entries()) keys_.push_back(e.byDefault);
}

int KeyMap::assign(int entry, const juce::KeyPress& k) {
    if (reserved(k) || !k.isValid()) return -2;
    const int had = find(k);
    if (had >= 0 && had != entry) clear(had);
    keys_[static_cast<size_t>(entry)] = normal(k);
    return had == entry ? -1 : had;
}

int KeyMap::find(const juce::KeyPress& k) const {
    if (!k.isValid()) return -1;
    for (size_t i = 0; i < keys_.size(); ++i)
        if (keys_[i].isValid() && same(keys_[i], k)) return static_cast<int>(i);
    return -1;
}

bool KeyMap::reserved(const juce::KeyPress& k) {
    const auto m = k.getModifiers().withoutMouseButtons();
    if (k.getKeyCode() == juce::KeyPress::escapeKey) return true;
    return k.getKeyCode() == juce::KeyPress::tabKey &&
           (m.getRawFlags() == 0 || m.getRawFlags() == juce::ModifierKeys::shiftModifier);
}

juce::String KeyMap::describe(const juce::KeyPress& k) {
    if (!k.isValid()) return "not set";
    // JUCE writes "ctrl + shift + D"; each part capitalised reads better ("Ctrl + Shift + D").
    juce::StringArray parts;
    parts.addTokens(k.getTextDescription(), "+", {});
    for (auto& p : parts) {
        p = p.trim();
        p = p.substring(0, 1).toUpperCase() + p.substring(1);
    }
    return parts.joinIntoString(" + ");
}

juce::String KeyMap::save() const {
    juce::StringArray lines;
    for (size_t i = 0; i < keys_.size(); ++i)
        lines.add(entries()[i].id + "=" + (keys_[i].isValid() ? keys_[i].getTextDescription() : juce::String()));
    return lines.joinIntoString("\n");
}

KeyMap KeyMap::load(const juce::String& text) {
    KeyMap m;
    if (text.isEmpty()) return m;
    // The stored keys replace the defaults; then a key that appears twice stays with the first entry.
    for (const auto& line : juce::StringArray::fromLines(text)) {
        const auto id = line.upToFirstOccurrenceOf("=", false, false);
        const auto desc = line.fromFirstOccurrenceOf("=", false, false);
        for (size_t i = 0; i < entries().size(); ++i)
            if (entries()[i].id == id) {
                const auto k = desc.isEmpty() ? juce::KeyPress() : juce::KeyPress::createFromDescription(desc);
                m.keys_[i] = k.isValid() && !reserved(k) ? normal(k) : juce::KeyPress();
            }
    }
    for (size_t i = 0; i < m.keys_.size(); ++i)
        for (size_t j = 0; j < i; ++j)
            if (m.keys_[i].isValid() && m.keys_[j].isValid() && same(m.keys_[i], m.keys_[j])) m.keys_[i] = {};
    return m;
}
