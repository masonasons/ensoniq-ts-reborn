#pragma once
// The Standalone's audio and MIDI settings for screen-reader use (A137), in place of JUCE's
// AudioDeviceSelectorComponent: from the user's HS2 Port (plugin/Source/AudioSettings.{h,cpp}), after OnjLouis's
// Sound Canvas Bridge (MIT). Driver, output device, sample rate and buffer size as choices the arrow keys change;
// one check box per MIDI input; the device in use, the TS's rate and any error in a read-only status box. The TS has
// no audio input, so none is opened.
#include <juce_audio_utils/juce_audio_utils.h>

#include <functional>
#include <memory>
#include <vector>

#include "AccessibleControls.h"

class AudioMidiSettings : public juce::Component, private juce::ChangeListener, private juce::Timer {
public:
    // `changed` after every change (the Standalone saves its device state there); `extra` adds lines to the status
    // (the TS's own rate and the underruns). Focus orders start at `firstOrder`; lastOrder() is the next free one.
    AudioMidiSettings(juce::AudioDeviceManager& devices, std::function<void()> changed,
                      std::function<juce::String()> extra, int firstOrder);
    ~AudioMidiSettings() override;

    void resized() override;
    int heightFor(int width) const;  // the height this page needs at `width`
    int lastOrder() const { return nextOrder_; }
    juce::String statusText() const { return status_.getText(); }

    // The Standalone wrapper's device manager, or none (a plugin: the host owns the devices).
    static std::unique_ptr<AudioMidiSettings> createForStandalone(std::function<juce::String()> extra,
                                                                  int firstOrder);

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { update(); }
    void timerCallback() override { update(); }  // the underruns, a device lost
    void update();
    void applyDevice(int field);  // 0 output device, 1 sample rate, 2 buffer size
    void rebuildMidiInputs();
    static void fill(juce::ComboBox& box, const juce::StringArray& items, int selected);

    juce::AudioDeviceManager& devices_;
    std::function<void()> changed_;
    std::function<juce::String()> extra_;
    juce::String error_;
    int firstOrder_, nextOrder_;

    juce::Label driverLabel_, outputLabel_, rateLabel_, bufferLabel_, midiLabel_, statusLabel_;
    tsr::KeyboardChoice driver_, output_, rate_, buffer_;
    std::vector<int> bufferSizes_;
    std::vector<double> rates_;
    juce::TextButton refresh_{"Refresh devices"}, panel_{"Driver control panel..."};
    std::vector<std::unique_ptr<tsr::AccessibleToggle>> midiToggles_;
    juce::Array<juce::MidiDeviceInfo> midiDevices_;
    tsr::ReviewText status_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AudioMidiSettings)
};
