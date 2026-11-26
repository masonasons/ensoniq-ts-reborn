#include "AudioMidiSettings.h"

#if JucePlugin_Build_Standalone
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace {

constexpr int kRowH = 30, kGap = 8, kLabelW = 130, kToggleH = 28;

juce::String msText(double samples, double rate) {
    return rate > 0 ? juce::String(samples * 1000.0 / rate, 1) + " ms" : juce::String();
}

}  // namespace

AudioMidiSettings::AudioMidiSettings(juce::AudioDeviceManager& devices, std::function<void()> changed,
                                     std::function<juce::String()> extra, int firstOrder)
    : devices_(devices),
      changed_(std::move(changed)),
      extra_(std::move(extra)),
      firstOrder_(firstOrder),
      nextOrder_(firstOrder) {
    setTitle("Audio and MIDI settings");
    setFocusContainerType(FocusContainerType::focusContainer);
    int order = firstOrder;

    const auto choice = [&](tsr::KeyboardChoice& box, juce::Label& label, const char* title, const char* help) {
        addAndMakeVisible(box);
        tsr::titled(box, title, help, order++);
        tsr::hiddenLabel(label, title);
        addAndMakeVisible(label);
    };
    choice(driver_, driverLabel_, "Audio driver",
           "The kind of audio driver. Changing it briefly interrupts the sound. Arrow keys change it.");
    driver_.onChange = [this] {
        const auto type = driver_.getText();
        if (type.isNotEmpty() && type != devices_.getCurrentAudioDeviceType()) {
            error_.clear();
            devices_.setCurrentAudioDeviceType(type, true);
            if (devices_.getCurrentAudioDevice() == nullptr) error_ = "No " + type + " output device could be opened.";
            if (changed_) changed_();
        }
        update();
    };
    choice(output_, outputLabel_, "Output device", "The audio output the TS plays through. Arrow keys change it.");
    output_.onChange = [this] { applyDevice(0); };
    choice(rate_, rateLabel_, "Sample rate",
           "The output device's sample rate. The TS-10 is resampled to it. Arrow keys change it.");
    rate_.onChange = [this] { applyDevice(1); };
    choice(buffer_, bufferLabel_, "Buffer size",
           "Smaller buffers play with less delay but need more processing power; raise it if the sound crackles.");
    buffer_.onChange = [this] { applyDevice(2); };

    addAndMakeVisible(refresh_);
    tsr::titled(refresh_, "Refresh devices", "Looks for audio devices and MIDI inputs again.", order++);
    refresh_.onClick = [this] {
        if (auto* type = devices_.getCurrentDeviceTypeObject()) type->scanForDevices();
        rebuildMidiInputs();
        update();
    };
    addAndMakeVisible(panel_);
    tsr::titled(panel_, "Driver control panel",
                "Opens the driver's own settings window (ASIO only). Its accessibility depends on the maker.",
                order++);
    panel_.onClick = [this] {
        if (auto* device = devices_.getCurrentAudioDevice())
            if (device->hasControlPanel() && device->showControlPanel()) {  // the driver asks for a restart
                devices_.closeAudioDevice();
                devices_.restartLastAudioDevice();
            }
        update();
    };

    tsr::hiddenLabel(midiLabel_, "MIDI inputs");
    addAndMakeVisible(midiLabel_);
    tsr::hiddenLabel(statusLabel_, "Audio status");
    addAndMakeVisible(statusLabel_);
    addAndMakeVisible(status_);
    // The MIDI toggles take the orders between the buttons and the status (rebuildMidiInputs).
    nextOrder_ = order;

    devices_.addChangeListener(this);
    rebuildMidiInputs();
    update();
    startTimer(1000);
}

AudioMidiSettings::~AudioMidiSettings() { devices_.removeChangeListener(this); }

int AudioMidiSettings::heightFor(int) const {
    const int toggles = std::max(1, static_cast<int>(midiToggles_.size()));
    return 5 * (kRowH + kGap) + 24 + toggles * kToggleH + kGap + 24 + 110;
}

void AudioMidiSettings::resized() {
    auto r = getLocalBounds();
    const auto row = [&](juce::Component& c, juce::Label& l) {
        auto line = r.removeFromTop(kRowH);
        l.setBounds(line.removeFromLeft(kLabelW));
        c.setBounds(line);
        r.removeFromTop(kGap);
    };
    row(driver_, driverLabel_);
    row(output_, outputLabel_);
    row(rate_, rateLabel_);
    row(buffer_, bufferLabel_);
    {
        auto line = r.removeFromTop(kRowH).withTrimmedLeft(kLabelW);
        refresh_.setBounds(line.removeFromLeft(150));
        line.removeFromLeft(10);
        panel_.setBounds(line.removeFromLeft(190));
        r.removeFromTop(kGap);
    }
    midiLabel_.setBounds(r.removeFromTop(24));
    for (auto& t : midiToggles_) t->setBounds(r.removeFromTop(kToggleH).withTrimmedLeft(kLabelW));
    if (midiToggles_.empty()) r.removeFromTop(kToggleH);
    r.removeFromTop(kGap);
    statusLabel_.setBounds(r.removeFromTop(24));
    status_.setBounds(r);
}

void AudioMidiSettings::fill(juce::ComboBox& box, const juce::StringArray& items, int selected) {
    juce::StringArray old;
    for (int i = 0; i < box.getNumItems(); ++i) old.add(box.getItemText(i));
    if (old != items) {
        box.clear(juce::dontSendNotification);
        box.addItemList(items, 1);
    }
    box.setSelectedItemIndex(selected, juce::dontSendNotification);
    box.setEnabled(!items.isEmpty());
}

void AudioMidiSettings::update() {
    juce::StringArray types;
    for (auto* t : devices_.getAvailableDeviceTypes()) types.add(t->getTypeName());
    fill(driver_, types, types.indexOf(devices_.getCurrentAudioDeviceType()));

    const auto setup = devices_.getAudioDeviceSetup();
    auto* type = devices_.getCurrentDeviceTypeObject();
    const auto outputs = type != nullptr ? type->getDeviceNames(false) : juce::StringArray();
    fill(output_, outputs, outputs.indexOf(setup.outputDeviceName));

    auto* device = devices_.getCurrentAudioDevice();
    juce::StringArray rateItems, bufferItems;
    rates_.clear();
    bufferSizes_.clear();
    int rateSel = -1, bufferSel = -1;
    const double rate = device != nullptr ? device->getCurrentSampleRate() : 0.0;
    if (device != nullptr) {
        for (double r : device->getAvailableSampleRates()) {
            if (juce::roundToInt(r) == juce::roundToInt(rate)) rateSel = rateItems.size();
            rates_.push_back(r);
            rateItems.add(juce::String(juce::roundToInt(r)) + " Hz");
        }
        for (int b : device->getAvailableBufferSizes()) {
            if (b == device->getCurrentBufferSizeSamples()) bufferSel = bufferItems.size();
            bufferSizes_.push_back(b);
            bufferItems.add(juce::String(b) + " samples, " + msText(b, rate));
        }
    }
    fill(rate_, rateItems, rateSel);
    fill(buffer_, bufferItems, bufferSel);
    panel_.setEnabled(device != nullptr && device->hasControlPanel());

    juce::String s;
    if (error_.isNotEmpty()) s << "Error: " << error_ << "\n";
    if (device != nullptr) {
        s << "Playing through " << device->getName() << " (" << devices_.getCurrentAudioDeviceType() << "), "
          << juce::roundToInt(rate) << " Hz, buffer " << device->getCurrentBufferSizeSamples() << " samples ("
          << msText(device->getCurrentBufferSizeSamples(), rate) << ").\n";
        s << "Output latency "
          << msText(device->getOutputLatencyInSamples() + device->getCurrentBufferSizeSamples(), rate) << ".\n";
    } else {
        s << "No audio output device is open. Choose a driver and an output device.\n";
    }
    if (extra_) s << extra_() << "\n";
    juce::StringArray on;
    for (const auto& m : midiDevices_)
        if (devices_.isMidiInputDeviceEnabled(m.identifier)) on.add(m.name);
    if (midiDevices_.isEmpty())
        s << "No MIDI inputs found. Connect one and choose Refresh devices.";
    else
        s << (on.isEmpty() ? juce::String("No MIDI input is on.") : "MIDI inputs on: " + on.joinIntoString(", ") + ".");
    status_.refreshText(s.trimEnd());
}

void AudioMidiSettings::applyDevice(int field) {
    auto setup = devices_.getAudioDeviceSetup();
    setup.inputDeviceName.clear();  // the TS has no audio input
    setup.useDefaultInputChannels = false;
    setup.inputChannels.clear();
    setup.useDefaultOutputChannels = true;
    if (field == 0) {
        if (output_.getText().isEmpty() || output_.getText() == setup.outputDeviceName) return;
        setup.outputDeviceName = output_.getText();
        setup.sampleRate = 0;
        setup.bufferSize = 0;
    } else if (field == 1) {
        const int i = rate_.getSelectedItemIndex();
        if (i < 0 || i >= static_cast<int>(rates_.size())) return;
        setup.sampleRate = rates_[static_cast<size_t>(i)];
    } else {
        const int i = buffer_.getSelectedItemIndex();
        if (i < 0 || i >= static_cast<int>(bufferSizes_.size()) || bufferSizes_[static_cast<size_t>(i)] == setup.bufferSize)
            return;
        setup.bufferSize = bufferSizes_[static_cast<size_t>(i)];
    }
    error_ = devices_.setAudioDeviceSetup(setup, true);
    if (changed_) changed_();
    update();
    if (error_.isNotEmpty()) status_.grabKeyboardFocus();  // the error is read where it is written
}

void AudioMidiSettings::rebuildMidiInputs() {
    midiDevices_ = juce::MidiInput::getAvailableDevices();
    midiToggles_.clear();
    int order = firstOrder_ + 6;  // after the four choices and the two buttons
    for (const auto& m : midiDevices_) {
        auto t = std::make_unique<tsr::AccessibleToggle>(m.name);
        tsr::titled(*t, "MIDI input: " + m.name, "When on, the TS plays what comes in on this MIDI input.", order++);
        t->setToggleState(devices_.isMidiInputDeviceEnabled(m.identifier), juce::dontSendNotification);
        const auto id = m.identifier;
        auto* raw = t.get();
        t->onClick = [this, id, raw] {
            devices_.setMidiInputDeviceEnabled(id, raw->getToggleState());
            if (changed_) changed_();
            update();
        };
        addAndMakeVisible(*t);
        midiToggles_.push_back(std::move(t));
    }
    tsr::titled(status_, "Audio status",
                "The audio device in use, its sample rate, buffer and latency, the MIDI inputs on, and any error.",
                order++);
    nextOrder_ = order;
    resized();
    if (auto* parent = getParentComponent()) parent->resized();  // the page grows or shrinks with the list
}

std::unique_ptr<AudioMidiSettings> AudioMidiSettings::createForStandalone(std::function<juce::String()> extra,
                                                                          int firstOrder) {
#if JucePlugin_Build_Standalone
    if (auto* holder = juce::StandalonePluginHolder::getInstance())
        return std::make_unique<AudioMidiSettings>(
            holder->deviceManager,
            [] {
                if (auto* h = juce::StandalonePluginHolder::getInstance()) h->saveAudioDeviceState();
            },
            std::move(extra), firstOrder);
#else
    juce::ignoreUnused(extra, firstOrder);
#endif
    return {};
}
