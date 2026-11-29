#include "SettingsPage.h"

#include "Processor.h"

namespace {

// The artboard's colours.
const juce::Colour kPanel{0xff1f2023}, kField{0xff0d0d0e}, kFieldEdge{0xff3a3c41}, kText{0xffe6e7ea},
    kBody{0xffc9cbcf}, kDim{0xffa7aab0}, kStrip{0xff5fb3a1}, kButton{0xff3b3d42}, kButtonEdge{0xff55585e},
    kList{0xff18191b}, kListEdge{0xff2a2b2e}, kBad{0xffff8a7f}, kBadEdge{0xff7a3631};

constexpr int kWidth = 760, kPadX = 32, kPadY = 28, kGap = 22, kRow = 32, kLabelW = 130, kInner = 8;

juce::String dots(const char* s) { return juce::String(s) + juce::String::charToString(0x2026); }

// 48000 -> "48 000", as the artboard writes rates.
juce::String hz(double rate) {
    const auto r = juce::roundToInt(rate);
    return r < 1000 ? juce::String(r) : juce::String(r / 1000) + " " + juce::String(r % 1000).paddedLeft('0', 3);
}

juce::FontOptions font(float size, bool bold = false) {
    return juce::FontOptions(size, bold ? juce::Font::bold : juce::Font::plain);
}

juce::FontOptions mono(float size) {
    return juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain);
}

void styleText(tsr::ReviewText& t) {
    t.setFont(juce::Font(font(13.0f)));
    t.setColour(juce::TextEditor::backgroundColourId, kField);
    t.setColour(juce::TextEditor::outlineColourId, kFieldEdge);
    t.setColour(juce::TextEditor::textColourId, kText);
}

void styleButton(juce::TextButton& b, juce::Colour fill, juce::Colour text, juce::Colour edge) {
    b.setColour(juce::TextButton::buttonColourId, fill);
    b.setColour(juce::TextButton::textColourOffId, text);
    b.setColour(juce::ComboBox::outlineColourId, edge);  // LookAndFeel_V4 outlines buttons with it
}

void label(juce::Label& l, const juce::String& text) {
    tsr::hiddenLabel(l, text);
    l.setFont(font(14.0f));
    l.setColour(juce::Label::textColourId, kBody);
}

// A confirmation in the system's own dialog, which every screen reader reads (A137). `act` runs when the first
// button is chosen (NativeMessageBox gives the buttons' indexes from 0).
void confirm(juce::Component* owner, const juce::String& title, const juce::String& message, const juce::String& yes,
             std::function<void()> act) {
    const auto options = juce::MessageBoxOptions()
                             .withIconType(juce::MessageBoxIconType::QuestionIcon)
                             .withTitle(title)
                             .withMessage(message)
                             .withButton(yes)
                             .withButton("Cancel")
                             .withAssociatedComponent(owner);
    juce::Component::SafePointer<juce::Component> safe(owner);
    juce::NativeMessageBox::showAsync(options, [safe, act = std::move(act)](int result) {
        if (safe != nullptr && result == 0) act();
    });
}

}  // namespace

SettingsPage::SettingsPage(TsProcessor& p)
    : proc_(p),
      lnf_(juce::LookAndFeel_V4::ColourScheme(kPanel, kField, kList, kFieldEdge, kText, kButton, kField, kStrip,
                                              kText)),
      romsSection_("ROMs", kStrip),
      audioSection_("Audio and MIDI", kStrip),
      memSection_("Memory", kStrip),
      speechSection_("Speech", kStrip),
      keysSection_("Keys", kStrip),
      presetsSection_("Presets", kStrip),
      chooseRoms_(dots("Choose folder")),
      changeMem_(dots("Change")),
      erase_(dots("Erase memory")),
      copy_(dots("Copy to shared memory")) {
    setLookAndFeel(&lnf_);
    setTitle("TS Reborn settings");
    setFocusContainerType(FocusContainerType::focusContainer);
    int section = 1;
    for (auto* s : {&romsSection_, &audioSection_, &memSection_, &speechSection_, &keysSection_, &presetsSection_}) {
        addAndMakeVisible(s);
        s->setExplicitFocusOrder(section++);
    }

    // ROMs.
    label(romFolderLabel_, "ROM folder");
    label(romFilesLabel_, "ROM files");
    tsr::titled(romFolder_, "ROM folder", "The folder the six ROM files are read from.", 1);
    tsr::titled(chooseRoms_, "Choose ROM folder", "Choose the folder with the six ROM files. A good folder restarts "
                                                  "the machine and keeps its memory.", 2);
    tsr::titled(romFiles_, "ROM files", "Each of the six files: found, missing or the wrong size.", 3);
    for (auto* c : std::initializer_list<juce::Component*>{&romFolderLabel_, &romFilesLabel_, &romFolder_, &chooseRoms_,
                                                           &romFiles_})
        romsSection_.addAndMakeVisible(c);
    chooseRoms_.onClick = [this] { chooseRomFolder(); };

    // Audio and MIDI: the Standalone wrapper's devices. In a plugin the host owns them and the section is not shown.
    audio_ = AudioMidiSettings::createForStandalone(
        [this] {
            const auto rate = proc_.getSampleRate();
            return "The TS-10 runs at " + hz(ens::app::kFrameHz) + " Hz and is resampled to " +
                   (rate > 0 ? hz(rate) + " Hz." : juce::String("the device rate (no device open)."));
        },
        1);
    if (audio_ != nullptr)
        audioSection_.addAndMakeVisible(*audio_);
    else
        audioSection_.setVisible(false);

    // Memory.
    label(memFileLabel_, "Memory file");
    label(memStatusLabel_, "Memory status");
    tsr::titled(memFile_, "Memory file", "The file that holds what the battery keeps.", 1);
    tsr::titled(changeMem_, "Change memory file", "Choose another memory file; the machine restarts from it.", 2);
    tsr::titled(erase_, "Erase memory", "Erases the settings, edited sounds and sequences, after asking.", 3);
    tsr::titled(copy_, "Copy to shared memory", "Writes this instance's memory to the shared memory file.", 4);
    tsr::titled(memStatus_, "Memory status", "When the memory is saved, and any error.", 5);
    styleButton(erase_, juce::Colours::transparentBlack, kBad, kBadEdge);
    for (auto* c : std::initializer_list<juce::Component*>{&memFileLabel_, &memStatusLabel_, &memFile_, &changeMem_,
                                                           &erase_, &memStatus_})
        memSection_.addAndMakeVisible(c);
    changeMem_.onClick = [this] { chooseMemoryFile(); };
    erase_.onClick = [this] { confirmErase(); };
    if (proc_.memoryMode() == MemoryMode::Project) {
        memSection_.addAndMakeVisible(copy_);
        copy_.onClick = [this] { confirmCopy(); };
    }

    // Speech. DECISION A133: the mode is saved at once; the editors read it again through onChange.
    label(speechModeLabel_, "Speak display");
    label(speechStatusLabel_, "Speech status");
    tsr::titled(speechMode_, "Speak display changes",
                "When the display speaks by itself. Arrow keys change it. The speech keys work in every mode.", 1);
    tsr::titled(speechStatus_, "Speech status", "What the app speaks through.", 2);
    speechMode_.addItem("Automatic: only when a screen reader runs", 1);
    speechMode_.addItem("Always: a screen reader, else a system voice", 2);
    speechMode_.addItem("Never: only the speech keys", 3);
    speechMode_.onChange = [this] {
        const int id = speechMode_.getSelectedId();
        prefs_.setSpeechMode(id == 2 ? SpeechMode::Always : id == 3 ? SpeechMode::Never : SpeechMode::Automatic);
        prefsStamp_ = AppSettings::file().getLastModificationTime();
        if (onChange) onChange();
    };
    for (auto* c : std::initializer_list<juce::Component*>{&speechModeLabel_, &speechStatusLabel_, &speechMode_,
                                                           &speechStatus_})
        speechSection_.addAndMakeVisible(c);

    // Keys. DECISION A135: one row per entry; Enter or a double click assigns, Delete clears, letters jump.
    label(keyStatusLabel_, "Keys status");
    tsr::titled(keyList_, "Keys",
                "Each panel button and speech command with its key. Enter assigns a key, Delete clears it, letters "
                "jump to a name.",
                1);
    keyList_.setRowHeight(24);
    keyList_.setColour(juce::ListBox::backgroundColourId, kList);
    keyList_.setColour(juce::ListBox::outlineColourId, kListEdge);
    keyList_.setOutlineThickness(1);
    assign_.setButtonText(dots("Assign key"));
    clearKey_.setButtonText("Clear key");
    resetKeys_.setButtonText(dots("Reset all keys"));
    tsr::titled(assign_, "Assign key", "Assign a key to the selected entry: press it next. Escape cancels.", 2);
    tsr::titled(clearKey_, "Clear key", "The selected entry loses its key.", 3);
    tsr::titled(resetKeys_, "Reset all keys", "Every button loses its key and the speech keys get their defaults "
                                              "back, after asking.", 4);
    tsr::titled(keyStatus_, "Keys status", "How to assign a key, and what the last change did.", 5);
    assign_.onClick = [this] { assignKey(keyList_.getSelectedRow()); };
    clearKey_.onClick = [this] { deleteKeyPressed(keyList_.getSelectedRow()); };
    resetKeys_.onClick = [this] { confirmResetKeys(); };
    for (auto* c : std::initializer_list<juce::Component*>{&keyList_, &assign_, &clearKey_, &resetKeys_,
                                                           &keyStatusLabel_, &keyStatus_})
        keysSection_.addAndMakeVisible(c);
    keysSection_.addChildComponent(catcher_);

    // Presets (A144): the folders, the previews, Install presets... and its progress.
    label(vst3Label_, "VST3 presets");
    label(nksLabel_, "Komplete Kontrol");
    label(presetStatusLabel_, "Presets status");
    tsr::titled(vst3Folder_, "VST3 preset folder", "Where the .vstpreset files go.", 1);
    vst3Choose_.setButtonText(dots("Choose"));
    vst3Default_.setButtonText("Use default");
    tsr::titled(vst3Choose_, "Choose VST3 preset folder", "Choose where the .vstpreset files go.", 2);
    tsr::titled(vst3Default_, "Default VST3 preset folder", "The standard VST3 preset folder again.", 3);
    tsr::titled(nksFolder_, "Komplete Kontrol preset folder", "Where the .nksf files go, or that none are written.", 4);
    nksChoose_.setButtonText(dots("Choose"));
    nksDefault_.setButtonText("Use default");
    tsr::titled(nksChoose_, "Choose Komplete Kontrol preset folder", "Choose where the .nksf files go.", 5);
    tsr::titled(nksDefault_, "Default Komplete Kontrol preset folder",
                "The standard Komplete Kontrol folder again (used only when Komplete Kontrol is installed).", 6);
    tsr::titled(previews_, "Komplete Kontrol previews",
                "Record a few seconds of each sound for Komplete Kontrol's browser. Takes about two minutes more.", 7);
    install_.setButtonText(dots("Install presets"));
    cancelInstall_.setButtonText("Cancel install");
    importNks_.setButtonText(dots("Import NKS bank"));
    captureNks_.setButtonText(dots("Export current sound"));
    tsr::titled(install_, "Install presets",
                "Writes a preset file for each of the 540 sounds, named by the TS itself, after asking.", 8);
    tsr::titled(cancelInstall_, "Cancel install", "Stops the install before any file is replaced.", 9);
    tsr::titled(importNks_, "Import NKS bank", "Copy a TS Reborn preset bank with the updated knob pages.", 10);
    tsr::titled(captureNks_, "Export current sound", "Save the selected sound and its captured disk data as NKS.", 11);
    tsr::titled(presetStatus_, "Presets status", "Where the presets go, the install's progress and its result.", 12);
    previews_.setToggleState(prefs_.presetPreviews(), juce::dontSendNotification);
    previews_.onClick = [this] { prefs_.setPresetPreviews(previews_.getToggleState()); };
    vst3Choose_.onClick = [this] { choosePresetFolder("vst3"); };
    nksChoose_.onClick = [this] { choosePresetFolder("nks"); };
    vst3Default_.onClick = [this] {
        prefs_.setPresetFolder("vst3", {});
        presetFoldersText();
    };
    nksDefault_.onClick = [this] {
        prefs_.setPresetFolder("nks", {});
        presetFoldersText();
    };
    install_.onClick = [this] { confirmInstallPresets(); };
    cancelInstall_.onClick = [this] { cancelInstall = true; };
    importNks_.onClick = [this] { chooseNksSource(); };
    captureNks_.onClick = [this] { saveCurrentNks(); };
    cancelInstall_.setEnabled(false);
    for (auto* c : std::initializer_list<juce::Component*>{&vst3Label_, &nksLabel_, &presetStatusLabel_, &vst3Folder_,
                                                           &nksFolder_, &presetStatus_, &vst3Choose_, &vst3Default_,
                                                           &nksChoose_, &nksDefault_, &previews_, &install_,
                                                           &cancelInstall_, &importNks_, &captureNks_})
        presetsSection_.addAndMakeVisible(c);
    captureNks_.setVisible(proc_.memoryMode() == MemoryMode::Project);
    previews_.setColour(juce::ToggleButton::textColourId, kBody);
    presetFoldersText();
    presetStatus_.refreshText("Install presets writes a preset file for each sound, for your DAW's preset browser and "
                              "Komplete Kontrol. Loading one selects that sound and keeps this instance's memory.");

    for (auto* t : {&romFolder_, &romFiles_, &memFile_, &memStatus_, &speechStatus_, &keyStatus_, &vst3Folder_,
                    &nksFolder_, &presetStatus_})
        styleText(*t);
    for (auto* b : {&chooseRoms_, &changeMem_, &copy_, &assign_, &clearKey_, &resetKeys_, &vst3Choose_, &vst3Default_,
                    &nksChoose_, &nksDefault_, &install_, &cancelInstall_, &importNks_, &captureNks_})
        styleButton(*b, kButton, kText, kButtonEdge);

    keys_ = KeyMap::load(prefs_.keyMap());
    reloadPrefs();
    keyList_.selectRow(0);
    keyStatus_.refreshText("Select an entry in the list, press Enter and then its key. Delete clears it.");
    speechText();
    startTimer(1000);
    refresh();
    setSize(kWidth, layout());
}

// Runs exportPresets off the message thread (it takes about two minutes with previews) and posts its progress and
// result back through the message thread, to a page that may have closed meanwhile.
class SettingsPage::Installer : public juce::Thread {
public:
    Installer(SettingsPage& page, juce::File roms, PresetExportOptions options)
        : Thread("TS Reborn presets"), page_(&page), roms_(std::move(roms)), options_(std::move(options)) {}
    bool importingNks() const { return options_.nksImportRoot != juce::File(); }
    void run() override {
        PresetExportResult result;
        ens::ts::RomSet set;
        bool good = true;
        if (!importingNks())
            for (const auto& s : checkRomFolder(roms_, &set)) good = good && s.state == RomFileStatus::Found;
        if (!good) {
            result.errors.add("The ROM folder does not hold the six ROM files.");
        } else {
            juce::uint32 last = 0;
            result = exportPresets(set, options_,
                                   [this, &last](int done, int total, const juce::String& what) {
                                       const auto now = juce::Time::getMillisecondCounter();
                                       if (now - last < 500 && done != total) return;  // twice a second
                                       last = now;
                                       const auto text =
                                           what + ": " + juce::String(done) + " of " + juce::String(total);
                                       juce::MessageManager::callAsync([page = page_, text] {
                                           if (page != nullptr) page->presetStatus_.refreshText(text);
                                       });
                                   },
                                   &page_->cancelInstall);
        }
        juce::MessageManager::callAsync([page = page_, result] {
            if (page != nullptr) page->installFinished(result);
        });
    }

private:
    juce::Component::SafePointer<SettingsPage> page_;
    juce::File roms_;
    PresetExportOptions options_;
};

SettingsPage::~SettingsPage() {
    if (installer_ != nullptr) {
        cancelInstall = true;  // stops between sounds, before any live file is replaced
        installer_->stopThread(60000);
    }
    setLookAndFeel(nullptr);
}

void SettingsPage::focusFirst() {
    juce::Component::SafePointer<SettingsPage> safe(this);
    juce::MessageManager::callAsync([safe] {
        if (safe != nullptr && safe->isShowing()) safe->romFolder_.grabKeyboardFocus();
    });
}

void SettingsPage::reveal(juce::Component& c) {
    auto* view = findParentComponentOfClass<juce::Viewport>();
    if (view == nullptr || !isParentOf(&c)) return;
    const auto r = getLocalArea(&c, c.getLocalBounds());
    const auto shown = view->getViewArea();
    if (r.getY() < shown.getY() || r.getHeight() > shown.getHeight())
        view->setViewPosition(0, r.getY() - 40);
    else if (r.getBottom() > shown.getBottom())
        view->setViewPosition(0, r.getBottom() - shown.getHeight() + 40);
}

// DECISION A139: JUCE gives a screen reader the new focus while the control takes it (Component::
// internalKeyboardFocusGain), before any focus listener runs, and leaves a control outside the window out of what it
// sees (AccessibilityHandler::isVisibleWithinParent). So the page is scrolled here, before the focus moves; scrolling
// afterwards (the window's focus listener) left VoiceOver silent on every group below the window's edge.
std::unique_ptr<juce::ComponentTraverser> SettingsPage::createKeyboardFocusTraverser() {
    class Revealing final : public juce::KeyboardFocusTraverser {
    public:
        explicit Revealing(SettingsPage& page) : page_(page) {}
        juce::Component* getDefaultComponent(juce::Component* parent) override {
            return show(KeyboardFocusTraverser::getDefaultComponent(parent));
        }
        juce::Component* getNextComponent(juce::Component* current) override {
            return show(KeyboardFocusTraverser::getNextComponent(current));
        }
        juce::Component* getPreviousComponent(juce::Component* current) override {
            return show(KeyboardFocusTraverser::getPreviousComponent(current));
        }

    private:
        juce::Component* show(juce::Component* c) {
            if (c != nullptr) page_.reveal(*c);
            return c;
        }
        SettingsPage& page_;
    };
    return std::make_unique<Revealing>(*this);
}

void SettingsPage::refresh() {
    // DECISION A125: the folder in use; a package's own ROMs are shown as such, though not stored.
    const auto dir = proc_.romFolder();
    romFolder_.refreshText(dir == juce::File()            ? juce::String("No folder chosen")
                           : proc_.romFolderStored() ? dir.getFullPathName()
                                                     : dir.getFullPathName() + " (inside the package)");
    juce::StringArray lines;
    int good = 0;
    const auto roms = checkRomFolder(dir, nullptr);
    for (const auto& r : roms) {
        const bool ok = r.state == RomFileStatus::Found;
        good += ok;
        lines.add(r.file + ", " + r.what + ": " +
                  (ok ? "found" : r.state == RomFileStatus::Missing ? "missing" : "wrong size"));
    }
    lines.insert(0, good == static_cast<int>(roms.size())
                        ? juce::String("All six ROM files found.")
                        : juce::String(static_cast<int>(roms.size()) - good) + " of the six ROM files are not right.");
    lines.add("Changing the ROM folder or the memory restarts the machine.");
    romFiles_.refreshText(lines.joinIntoString("\n"));

    memFile_.refreshText(proc_.settings().memoryFile().getFullPathName());
    memNote_ = proc_.memoryError();
    // DECISION A116: saved on close and every 60 s, once the machine has booted. DECISION A117: not in a plugin.
    juce::String mem = proc_.memoryMode() == MemoryMode::File
                           ? "Holds what the battery keeps: settings, edited sounds and sequences. Saved when the app "
                             "closes and every minute."
                           : "This instance's memory is saved in the project. New instances start from the shared "
                             "memory file.";
    if (memNote_.isNotEmpty()) mem = "Error: " + memNote_ + "\n" + mem;
    memStatus_.refreshText(mem);
}

void SettingsPage::speechText() {
    voice_ = speech_.backendName();
    speechStatus_.refreshText(voice_.isEmpty() ? juce::String("Nothing to speak with was found.")
                              : speech_.screenReader() ? "Speaking through " + voice_ + "."
                                                       : "Speaking through " + voice_ + " (no screen reader).");
}

void SettingsPage::timerCallback() {
    if (proc_.memoryError() != memNote_) changed();  // the 60 s save failed (or recovered) while open
    if (speech_.backendName() != voice_) speechText();
    if (catching_ < 0 && AppSettings::file().getLastModificationTime() != prefsStamp_) reloadPrefs();
}

void SettingsPage::reloadPrefs() {
    prefs_.reload();
    prefsStamp_ = AppSettings::file().getLastModificationTime();
    const auto m = prefs_.speechMode();
    speechMode_.setSelectedId(m == SpeechMode::Always ? 2 : m == SpeechMode::Never ? 3 : 1, juce::dontSendNotification);
    keys_ = KeyMap::load(prefs_.keyMap());
    keyList_.updateContent();
    keyList_.repaint();
}

void SettingsPage::changed() {
    refresh();
    if (onChange) onChange();
}

int SettingsPage::layout() {
    const juce::ScopedValueSetter<bool> scope(laying_, true);
    const int x = kPadX, w = kWidth - 2 * kPadX;
    int y = kPadY;
    header_ = {x, y, w, 34};
    y += 34 + kGap;

    // A row: the hidden label on the left, the control on the right.
    const auto row = [](juce::Rectangle<int>& r, juce::Label& l, juce::Component& c, int h) {
        auto line = r.removeFromTop(h);
        l.setBounds(line.removeFromLeft(kLabelW).withHeight(kRow));
        c.setBounds(line);
        r.removeFromTop(kInner);
    };
    const auto place = [&](tsr::Section& s, int contentH) {
        s.setBounds(x, y, w, tsr::Section::kTop + contentH);
        y += s.getHeight() + kGap;
        return s.getLocalBounds().withTrimmedTop(tsr::Section::kTop);
    };

    auto r = place(romsSection_, 48 + kInner + kRow + kInner + 150);
    row(r, romFolderLabel_, romFolder_, 48);
    chooseRoms_.setBounds(r.removeFromTop(kRow).withTrimmedLeft(kLabelW).withWidth(150));
    r.removeFromTop(kInner);
    row(r, romFilesLabel_, romFiles_, 150);

    if (audio_ != nullptr) {
        r = place(audioSection_, audio_->heightFor(w));
        audio_->setBounds(r);
    }

    r = place(memSection_, 48 + kInner + kRow + kInner + 80);
    row(r, memFileLabel_, memFile_, 48);
    {
        auto line = r.removeFromTop(kRow).withTrimmedLeft(kLabelW);
        changeMem_.setBounds(line.removeFromLeft(110));
        line.removeFromLeft(10);
        erase_.setBounds(line.removeFromLeft(140));
        line.removeFromLeft(10);
        copy_.setBounds(line.removeFromLeft(190));
        r.removeFromTop(kInner);
    }
    row(r, memStatusLabel_, memStatus_, 80);

    r = place(speechSection_, kRow + kInner + 48);
    row(r, speechModeLabel_, speechMode_, kRow);
    row(r, speechStatusLabel_, speechStatus_, 48);

    r = place(keysSection_, 24 * 12 + 2 + kInner + kRow + kInner + kRow + kInner + 64);
    keyList_.setBounds(r.removeFromTop(24 * 12 + 2));
    r.removeFromTop(kInner);
    catcher_.setBounds(r.removeFromTop(kRow));
    r.removeFromTop(kInner);
    {
        auto line = r.removeFromTop(kRow);
        assign_.setBounds(line.removeFromLeft(130));
        line.removeFromLeft(12);
        clearKey_.setBounds(line.removeFromLeft(110));
        resetKeys_.setBounds(line.removeFromRight(150));
        r.removeFromTop(kInner);
    }
    row(r, keyStatusLabel_, keyStatus_, 64);

    r = place(presetsSection_, 2 * (40 + kInner + kRow + kInner) + kRow + kInner + kRow + kInner + 96);
    for (auto [label, box, choose, reset] : {std::tuple{&vst3Label_, &vst3Folder_, &vst3Choose_, &vst3Default_},
                                             std::tuple{&nksLabel_, &nksFolder_, &nksChoose_, &nksDefault_}}) {
        row(r, *label, *box, 40);
        auto line = r.removeFromTop(kRow).withTrimmedLeft(kLabelW);
        choose->setBounds(line.removeFromLeft(110));
        line.removeFromLeft(10);
        reset->setBounds(line.removeFromLeft(110));
        r.removeFromTop(kInner);
    }
    previews_.setBounds(r.removeFromTop(kRow).withTrimmedLeft(kLabelW));
    r.removeFromTop(kInner);
    {
        auto line = r.removeFromTop(kRow).withTrimmedLeft(kLabelW);
        install_.setBounds(line.removeFromLeft(150));
        line.removeFromLeft(10);
        cancelInstall_.setBounds(line.removeFromLeft(130));
        r.removeFromTop(kInner);
    }
    {
        auto line = r.removeFromTop(kRow).withTrimmedLeft(kLabelW);
        importNks_.setBounds(line.removeFromLeft(165));
        line.removeFromLeft(10);
        captureNks_.setBounds(line.removeFromLeft(180));
        r.removeFromTop(kInner);
    }
    row(r, presetStatusLabel_, presetStatus_, 96);
    return y - kGap + kPadY;
}

void SettingsPage::resized() {
    if (laying_) return;
    const int h = layout();
    if (h != getHeight()) setSize(getWidth(), h);  // the MIDI inputs came or went
}

void SettingsPage::paint(juce::Graphics& g) {
    g.fillAll(kPanel);
    g.setColour(kText);
    g.setFont(font(26.0f, true));
    g.drawText("Settings", header_, juce::Justification::centredLeft);
}

void SettingsPage::chooseRomFolder() {
    chooser_ = std::make_unique<juce::FileChooser>("Choose the ROM folder", proc_.settings().romFolder());
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this](const juce::FileChooser& fc) {
                              const auto dir = fc.getResult();
                              if (dir == juce::File()) return;  // cancelled
                              juce::String err;
                              const bool ok = proc_.setRomFolder(dir, err);
                              changed();
                              if (!ok && err.isNotEmpty()) {
                                  romFiles_.refreshText("Error: " + err + "\n" + romFiles_.getText());
                                  romFiles_.setCaretPosition(0);
                              }
                              romFiles_.grabKeyboardFocus();  // what the folder holds is read next
                          });
}

void SettingsPage::chooseMemoryFile() {
    chooser_ = std::make_unique<juce::FileChooser>("Choose the memory file", proc_.settings().memoryFile(), "*.bin");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                          [this](const juce::FileChooser& fc) {
                              const auto file = fc.getResult();
                              if (file == juce::File()) return;  // cancelled
                              juce::String err;
                              const bool ok = proc_.setMemoryFile(file, err);
                              changed();
                              if (!ok) {
                                  memStatus_.refreshText("Error: " + err + "\n" + memStatus_.getText());
                                  memStatus_.setCaretPosition(0);
                                  memStatus_.grabKeyboardFocus();
                              }
                          });
}

void SettingsPage::confirmErase() {
    confirm(this, "Erase memory",
            proc_.memoryMode() == MemoryMode::File
                ? "This erases the settings, edited sounds and sequences the battery keeps, and restarts the machine "
                  "cold. The memory file is erased now."
                : "This erases the settings, edited sounds and sequences of this instance only, and restarts it cold. "
                  "The shared memory file is not changed.",
            "Erase", [this] {
                proc_.eraseMemory();
                changed();
                memStatus_.grabKeyboardFocus();
            });
}

void SettingsPage::confirmCopy() {
    confirm(this, "Copy to shared memory",
            "Write this instance's memory to the shared memory file? New instances and the Standalone will start "
            "from it.",
            "Copy", [this] {
                juce::String err;
                const bool ok = proc_.copyToSharedMemory(err);
                changed();
                memStatus_.refreshText((ok ? juce::String("Copied to the shared memory file.") : "Error: " + err) +
                                       "\n" + memStatus_.getText());
                memStatus_.setCaretPosition(0);
                memStatus_.grabKeyboardFocus();
            });
}

// --- The keys (A135) ---

int SettingsPage::getNumRows() { return static_cast<int>(KeyMap::entries().size()); }

juce::String SettingsPage::getNameForRow(int row) {
    if (row < 0 || row >= getNumRows()) return {};
    return KeyMap::entries()[static_cast<size_t>(row)].name + ", " + KeyMap::describe(keys_.key(row));
}

void SettingsPage::selectedRowsChanged(int) {
    if (keyList_.hasKeyboardFocus(true)) keyList_.focusSelectedRow();
}

void SettingsPage::paintListBoxItem(int row, juce::Graphics& g, int width, int height, bool selected) {
    if (row < 0 || row >= getNumRows()) return;
    if (selected) g.fillAll(kStrip.withAlpha(0.25f));
    const auto r = juce::Rectangle<int>(0, 0, width, height).reduced(10, 0);
    g.setColour(kText);
    g.setFont(font(13.0f));
    g.drawText(KeyMap::entries()[static_cast<size_t>(row)].name, r, juce::Justification::centredLeft, true);
    const auto& k = keys_.key(row);
    g.setColour(k.isValid() ? kText : kDim);
    g.setFont(mono(12.0f));
    g.drawText(row == catching_ ? juce::String("press a key") : KeyMap::describe(k), r,
               juce::Justification::centredRight, true);
}

void SettingsPage::deleteKeyPressed(int row) {
    if (row < 0 || row >= getNumRows()) return;
    keys_.clear(row);
    keysChanged(KeyMap::entries()[static_cast<size_t>(row)].name + ": key cleared.");
}

void SettingsPage::assignKey(int entry) {
    if (entry < 0 || entry >= getNumRows()) return;
    catching_ = entry;
    catcher_.setTitle("Press the key for " + KeyMap::entries()[static_cast<size_t>(entry)].name + ". Escape cancels.");
    catcher_.setVisible(true);
    catcher_.grabKeyboardFocus();
    keyList_.repaintRow(entry);
}

bool SettingsPage::catchKey(const juce::KeyPress& k) {
    if (catching_ < 0) return false;
    const int entry = catching_;
    const auto& name = KeyMap::entries()[static_cast<size_t>(entry)].name;
    if (KeyMap::reserved(k) && !k.isKeyCode(juce::KeyPress::escapeKey)) {
        // Stay in the catcher: Tab and Shift+Tab move the focus, so they cannot be given to anything.
        keyStatus_.refreshText(KeyMap::describe(k) + " moves the focus and cannot be used. Press another key, or "
                                                     "Escape.");
        announce(keyStatus_.getText());
        return true;
    }
    const bool cancel = k.isKeyCode(juce::KeyPress::escapeKey);
    juce::String note;
    if (cancel) {
        note = "Cancelled; " + name + " keeps " + KeyMap::describe(keys_.key(entry)) + ".";
    } else {
        const int lost = keys_.assign(entry, k);
        note = name + ": " + KeyMap::describe(keys_.key(entry)) + ".";
        if (lost >= 0)
            note += " It was " + KeyMap::entries()[static_cast<size_t>(lost)].name + "'s key, which now has none.";
    }
    catching_ = -1;
    keyList_.selectRow(entry);
    keyList_.grabKeyboardFocus();  // before the catcher hides, so its focusLost finds nothing to cancel
    catcher_.setVisible(false);
    if (cancel) {
        keyStatus_.refreshText(note);
        keyList_.repaintRow(entry);
        announce(note);
    } else {
        keysChanged(note);
    }
    return true;
}

void SettingsPage::KeyCatcher::focusLost(FocusChangeType) {
    // The focus went elsewhere while a key was awaited: cancelled, as Escape.
    if (page_.catching_ >= 0) page_.catchKey(juce::KeyPress(juce::KeyPress::escapeKey));
}

void SettingsPage::KeyCatcher::paint(juce::Graphics& g) {
    g.setColour(kField);
    g.fillRoundedRectangle(getLocalBounds().toFloat(), 4.0f);
    g.setColour(kStrip);
    g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), 4.0f, 2.0f);
    g.setColour(kText);
    g.setFont(font(13.0f));
    g.drawText(getTitle(), getLocalBounds().reduced(10, 0), juce::Justification::centredLeft, true);
}

std::unique_ptr<juce::AccessibilityHandler> SettingsPage::KeyCatcher::createAccessibilityHandler() {
    return std::make_unique<juce::AccessibilityHandler>(*this, juce::AccessibilityRole::button);
}

void SettingsPage::keysChanged(const juce::String& note) {
    prefs_.setKeyMap(keys_.save());
    prefsStamp_ = AppSettings::file().getLastModificationTime();
    keyStatus_.refreshText(note);
    keyList_.updateContent();
    keyList_.repaint();
    announce(note);
    if (onChange) onChange();
}

void SettingsPage::confirmResetKeys() {
    confirm(this, "Reset all keys", "Every button loses its key, and the speech keys get their default keys back.",
            "Reset", [this] {
                keys_.reset();
                keysChanged("All keys reset.");
                keyList_.grabKeyboardFocus();
            });
}

// --- Presets (A144) ---

PresetExportOptions SettingsPage::presetOptions() const {
    PresetExportOptions o;
    const auto vst3 = prefs_.presetFolder("vst3"), nks = prefs_.presetFolder("nks");
    o.vst3Root = vst3 != juce::File() ? vst3 : defaultVst3PresetFolder();
    o.auRoot = defaultAuPresetFolder();  // the Mac's, beside the VST3 presets
    o.nksRoot = nks != juce::File() ? nks : kompleteKontrolInstalled() ? defaultNksPresetFolder() : juce::File();
    o.nksPreviews = prefs_.presetPreviews();
    return o;
}

void SettingsPage::presetFoldersText() {
    const auto o = presetOptions();
    vst3Folder_.refreshText(o.vst3Root.getFullPathName() +
                            (prefs_.presetFolder("vst3") == juce::File() ? " (the standard folder)" : ""));
    nksFolder_.refreshText(o.nksRoot == juce::File()
                               ? juce::String("Komplete Kontrol was not found, so no Komplete Kontrol presets are "
                                              "written. Choose a folder to write them anyway.")
                               : o.nksRoot.getFullPathName() +
                                     (prefs_.presetFolder("nks") == juce::File() ? " (the standard folder)" : ""));
}

void SettingsPage::choosePresetFolder(const juce::String& kind) {
    const auto o = presetOptions();
    const auto start = kind == "vst3" ? o.vst3Root : o.nksRoot != juce::File() ? o.nksRoot : defaultNksPresetFolder();
    chooser_ = std::make_unique<juce::FileChooser>(kind == "vst3" ? "Choose the VST3 preset folder"
                                                                  : "Choose the Komplete Kontrol preset folder",
                                                   start);
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this, kind](const juce::FileChooser& fc) {
                              const auto dir = fc.getResult();
                              if (dir == juce::File()) return;  // cancelled
                              prefs_.setPresetFolder(kind, dir);
                              presetFoldersText();
                              (kind == "vst3" ? vst3Folder_ : nksFolder_).grabKeyboardFocus();
                          });
}

void SettingsPage::confirmInstallPresets() {
    if (installer_ != nullptr) return;
    const auto o = presetOptions();
    juce::String where = "VST3: " + o.vst3Root.getFullPathName();
    if (o.auRoot != juce::File()) where << "\nAudio Unit: " << o.auRoot.getFullPathName();
    if (o.nksRoot != juce::File())
        where << "\nKomplete Kontrol: " << o.nksRoot.getFullPathName() << (o.nksPreviews ? " (with previews)" : "");
    confirm(this, "Install presets",
            "Write a preset for each of the TS's 540 sounds, named by the TS itself from your ROMs?\n\n" + where +
                "\n\nPresets installed here before are replaced; presets you saved there yourself are kept. It takes "
                "about " + juce::String(o.nksRoot != juce::File() && o.nksPreviews ? "two minutes" : "a minute") + ".",
            "Install", [this, o] { startPresetInstall(o); });
}

void SettingsPage::chooseNksSource() {
    if (installer_ != nullptr) return;
    const auto destination = presetOptions().nksRoot;
    if (destination == juce::File()) {
        presetStatus_.refreshText("Choose a Komplete Kontrol preset folder first.");
        presetStatus_.grabKeyboardFocus();
        return;
    }
    chooser_ = std::make_unique<juce::FileChooser>("Choose the TS Reborn NKS bank");
    chooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories,
                          [this, destination](const juce::FileChooser& fc) {
        const auto source = fc.getResult();
        if (source == juce::File()) {
            importNks_.grabKeyboardFocus();
            return;
        }
        PresetExportOptions o;
        o.nksRoot = destination;
        o.nksImportRoot = source;
        o.nksPreviews = previews_.getToggleState();
        confirm(this, "Import NKS bank",
                "Copy TS Reborn presets from " + source.getFullPathName() + " to " + destination.getFullPathName() +
                    "?\n\nEarlier imports of these files are replaced. Factory presets and "
                    "other files are kept.",
                "Import", [this, o] { startPresetInstall(o); });
    });
}

void SettingsPage::saveCurrentNks() {
    juce::String name, error;
    juce::MemoryBlock state;
    if (!proc_.capturePresetState(name, state, error)) {
        presetStatus_.refreshText(error);
        presetStatus_.grabKeyboardFocus();
        return;
    }
    const auto destination = presetOptions().nksRoot;
    const auto folder = destination.isDirectory() ? destination
        : juce::File::getSpecialLocation(juce::File::userDocumentsDirectory);
    const auto initial = folder.getChildFile(juce::File::createLegalFileName(name) + ".nksf");
    chooser_ = std::make_unique<juce::FileChooser>("Save TS Reborn sound as NKS", initial, "*.nksf");
    chooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles |
                              juce::FileBrowserComponent::warnAboutOverwriting,
                          [this, captured = std::move(state)](const juce::FileChooser& fc) {
        const auto file = fc.getResult();
        if (file == juce::File()) {
            captureNks_.grabKeyboardFocus();
            return;
        }
        auto text = juce::String("Choose an ordinary file with the .nksf extension.");
        if (!file.isSymbolicLink() && file.hasFileExtension("nksf")) {
            const auto data = makeCapturedNks(file.getFileNameWithoutExtension(), captured);
            text = file.replaceWithData(data.getData(), data.getSize())
                       ? "Saved " + file.getFileName() + "."
                       : "Could not save " + file.getFullPathName() + ".";
        }
        presetStatus_.refreshText(text);
        presetStatus_.setCaretPosition(0);
        presetStatus_.grabKeyboardFocus();
    });
}

void SettingsPage::startPresetInstall(const PresetExportOptions& options) {
    if (installer_ != nullptr) return;
    cancelInstall = false;
    install_.setEnabled(false);
    importNks_.setEnabled(false);
    captureNks_.setEnabled(false);
    cancelInstall_.setEnabled(true);
    presetStatus_.refreshText(options.nksImportRoot == juce::File() ? "Starting the TS..." : "Starting NKS import...");
    presetStatus_.grabKeyboardFocus();
    installer_ = std::make_unique<Installer>(*this, proc_.romFolder(), options);
    installer_->startThread();
}

void SettingsPage::installFinished(const PresetExportResult& r) {
    const bool importing = installer_ != nullptr && installer_->importingNks();
    if (installer_ != nullptr) installer_->stopThread(10000);
    installer_.reset();
    install_.setEnabled(true);
    importNks_.setEnabled(true);
    captureNks_.setEnabled(true);
    cancelInstall_.setEnabled(false);
    juce::String text;
    if (r.errors.isEmpty() && importing) {
        text << "Imported " << r.presets << " Komplete Kontrol presets and " << r.previews
             << " previews. Rescan the user library to find them.";
    } else if (r.errors.isEmpty()) {
        const auto o = presetOptions();
        text << "Installed " << r.presets << " presets";
        if (o.nksRoot != juce::File()) text << " for the DAW and Komplete Kontrol" << (r.previews > 0 ? ", with " +
                                                 juce::String(r.previews) + " previews" : juce::String());
        text << ".\nA DAW lists them under TS Reborn's presets; Komplete Kontrol under User after its next scan.";
    } else {
        text << "Nothing was replaced.\n" << r.errors.joinIntoString("\n");
    }
    presetStatus_.refreshText(text);
    presetStatus_.setCaretPosition(0);
    presetStatus_.grabKeyboardFocus();
}
