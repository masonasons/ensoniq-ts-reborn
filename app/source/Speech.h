#pragma once
// The app's voice (A132): text said through Prism's best backend, which is the running screen reader when there
// is one (NVDA, JAWS, VoiceOver, Orca...), else a system voice (SAPI, OneCore, AVSpeech, Speech Dispatcher).
// Message thread only. One Prism context per process, shared by every editor and settings page that holds a
// Speech, and shut down when the last one goes (a plugin's Prism stops before its module is unloaded).
#include <juce_core/juce_core.h>

#include <functional>
#include <memory>

// DECISION A133: when the display speaks by itself. Automatic: only through a screen reader (a sighted user
// without one never hears a system voice start up). Always: through whatever Prism picks. Never: only on request
// (the speech keys, A135).
enum class SpeechMode { Automatic, Always, Never };

class Speech {
public:
    Speech();
    ~Speech();
    Speech(const Speech&) = delete;
    Speech& operator=(const Speech&) = delete;

    // Says `text`; interrupt cuts off what is being said. Empty text says nothing. False when nothing could speak.
    bool say(const juce::String& text, bool interrupt = true);
    // True when the display's own changes may be spoken in `mode` (A133).
    bool speaksChanges(SpeechMode mode);
    // False until Prism's first scan for screen readers is done (A132): until then speaksChanges cannot tell.
    bool ready() const;
    // The backend Prism picks now, e.g. "NVDA" or "SAPI"; empty when there is none (or ENS_PRISM is off).
    juce::String backendName();
    // The backend Prism picks now is a screen reader, not a speech engine.
    bool screenReader();

    // The checks: while set, every say() goes here instead of Prism, and the backend reads as the named screen
    // reader, so no check ever speaks. Process-wide; the checks set it once before anything speaks.
    using Sink = std::function<void(const juce::String& text, bool interrupt)>;
    static void setSinkForTests(Sink sink);

private:
    struct Engine;
    std::shared_ptr<Engine> engine_;  // shared by every Speech in the process
};
