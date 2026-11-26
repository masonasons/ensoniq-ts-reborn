#include "Speech.h"

#include <juce_events/juce_events.h>

#include <atomic>
#include <cstdint>

#if TSR_PRISM
#include <prism.h>
#endif

namespace {

Speech::Sink& testSink() {
    static Speech::Sink sink;
    return sink;
}

}  // namespace

// One per process, made by the first Speech and shut down with the last (message thread).
struct Speech::Engine {
#if TSR_PRISM
    Engine() {
        PrismConfig cfg = prism_config_init();
        // DECISION A132: Prism scans for running screen readers on its own thread; until its first scan is done,
        // "the best backend" may be a speech engine though a screen reader runs, so automatic speech waits for it.
        cfg.availability_baseline_callback = [](void* self) {
            static_cast<Engine*>(self)->baseline.store(true);
        };
        cfg.availability_userdata = this;
        ctx = prism_init(&cfg);
    }
    ~Engine() {
        prism_backend_free(backend);
        prism_shutdown(ctx);
    }

    // DECISION A132: the best backend is picked again at most once a second, so a screen reader started or quit
    // while the app runs is followed. The handle is kept while the pick is the same backend: freeing it can cut
    // off its speech.
    PrismBackend* pick() {
        if (ctx == nullptr) return nullptr;
        const auto now = juce::Time::getMillisecondCounter();
        if (backend != nullptr && now - pickedAt < 1000) return backend;
        pickedAt = now;
        PrismBackend* best = prism_registry_acquire_best(ctx);
        if (best == nullptr) return backend;
        if (backend != nullptr && juce::String(prism_backend_name(best)) == prism_backend_name(backend)) {
            prism_backend_free(best);  // one reference less to the same backend
            return backend;
        }
        prism_backend_free(backend);
        backend = best;
        const char* name = prism_backend_name(best);
        const PrismBackendId id = prism_registry_id(ctx, name);
        if (id == PRISM_BACKEND_CLIPBOARD || id == PRISM_BACKEND_NO_SPEECH) {  // nothing that speaks (A132)
            prism_backend_free(best);
            backend = nullptr;
            reader = false;
            return nullptr;
        }
        // DECISION A133: the backends that are screen readers; the rest (SAPI, OneCore, AVSpeech, Speech
        // Dispatcher, Spiel, ...) are speech engines.
        reader = id == PRISM_BACKEND_NVDA || id == PRISM_BACKEND_JAWS || id == PRISM_BACKEND_VOICE_OVER ||
                 id == PRISM_BACKEND_ORCA || id == PRISM_BACKEND_ZDSR || id == PRISM_BACKEND_ZOOM_TEXT ||
                 id == PRISM_BACKEND_BOY_PC_READER || id == PRISM_BACKEND_PC_TALKER ||
                 id == PRISM_BACKEND_SENSE_READER || id == PRISM_BACKEND_SYSTEM_ACCESS ||
                 id == PRISM_BACKEND_WINDOW_EYES || id == PRISM_BACKEND_UIA;
        return backend;
    }

    bool say(const juce::String& text, bool interrupt) {
        auto* b = pick();
        // output: speech and braille together where the backend has both (a screen reader), else speech.
        return b != nullptr && prism_backend_output(b, text.toRawUTF8(), interrupt) == PRISM_OK;
    }
    juce::String name() {
        auto* b = pick();
        return b != nullptr ? juce::String(prism_backend_name(b)) : juce::String();
    }
    bool screenReader() { return pick() != nullptr && reader; }
    // Also ready 2 s after the start, should the baseline callback never come (A132).
    bool ready() const { return baseline.load() || juce::Time::getMillisecondCounter() - started > 2000; }

    PrismContext* ctx = nullptr;
    const juce::uint32 started = juce::Time::getMillisecondCounter();
    PrismBackend* backend = nullptr;
    juce::uint32 pickedAt = 0;
    bool reader = false;
    std::atomic<bool> baseline{false};
#else
    bool say(const juce::String&, bool) { return false; }
    juce::String name() { return {}; }
    bool screenReader() { return false; }
    bool ready() const { return true; }
#endif
};

Speech::Speech() {
    JUCE_ASSERT_MESSAGE_THREAD
    static std::weak_ptr<Engine> shared;
    engine_ = shared.lock();
    if (engine_ == nullptr && !testSink()) {
        engine_ = std::make_shared<Engine>();
        shared = engine_;
    }
}

Speech::~Speech() = default;

void Speech::setSinkForTests(Sink sink) { testSink() = std::move(sink); }

bool Speech::say(const juce::String& text, bool interrupt) {
    if (text.isEmpty()) return false;
    if (auto& sink = testSink()) {
        sink(text, interrupt);
        return true;
    }
    return engine_ != nullptr && engine_->say(text, interrupt);
}

bool Speech::speaksChanges(SpeechMode mode) {
    if (mode == SpeechMode::Never) return false;
    if (testSink()) return true;
    if (engine_ == nullptr || !engine_->ready()) return false;
    return mode == SpeechMode::Always || engine_->screenReader();
}

bool Speech::ready() const { return testSink() || engine_ == nullptr || engine_->ready(); }

juce::String Speech::backendName() {
    if (testSink()) return "Test";
    return engine_ != nullptr ? engine_->name() : juce::String();
}

bool Speech::screenReader() { return testSink() ? true : engine_ != nullptr && engine_->screenReader(); }
