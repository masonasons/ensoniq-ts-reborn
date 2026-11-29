#include "app/sound_catalog.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "app/display_speech.h"

namespace ens::app {

namespace {

constexpr int kBlock = 512;
constexpr double kSelectWait = 0.5;  // seconds from a selection to reading the display (the redraw takes ~0.15 s)

bool has(const std::string& s, const char* word) { return s.find(word) != std::string::npos; }

}  // namespace

std::vector<SoundSlot> soundSlots() {
    std::vector<SoundSlot> v;
    for (int set = 0; set < 8; ++set)  // U0, U1, R2-R7; S8 and S9 hold only what the user loads
        for (int p = 0; p < 60; ++p) v.push_back({static_cast<uint8_t>(set), static_cast<uint8_t>(p)});
    for (uint8_t p = 60; p < 120; ++p) v.push_back({0, p});
    return v;
}

std::string slotGroup(SoundSlot s) {
    if (s.preset()) return "Presets";
    const std::string id = (s.bankSet < 2 ? "U" : s.bankSet < 8 ? "R" : "S") + std::to_string(s.bankSet);
    return id + (s.bankSet < 2 ? " User BankSet" : s.bankSet < 8 ? " ROM BankSet" : " Sampled BankSet");
}

std::string slotPlace(SoundSlot s) {
    if (s.preset()) return "Preset bank " + std::to_string(s.bank());
    const char kind = s.bankSet < 2 ? 'U' : s.bankSet < 8 ? 'R' : 'S';
    return std::string(1, kind) + std::to_string(s.bankSet) + "-" + std::to_string(s.bank());
}

std::array<uint8_t, 7> selectBytes(SoundSlot s) {
    // DECISION A143: as a panel pick sends a selection (A105): bank select MSB 0, LSB the BankSet (0 for a preset),
    // running status, then the program change.
    const uint8_t set = s.preset() ? 0 : s.bankSet;
    return {0xB0, 0x00, 0x00, 0x20, set, 0xC0, s.program};
}

std::pair<std::string, std::string> soundType(const std::string& raw) {
    std::string n = raw;
    for (auto& c : n) c = static_cast<char>(c >= 'a' && c <= 'z' ? c - 32 : c);
    // First match wins, so the more particular words come before the general ones ("12-STR-GTR" is a guitar,
    // "E-PIANO" an electric piano, "HARPSICHORD" not a harp).
    struct Rule {
        const char* words[6];
        const char* type;
        const char* sub;
    };
    static const Rule rules[] = {
        {{"KIT", "DRUM", "808", "909"}, "Drums", "Kit"},
        {{"PERC", "CONGA", "BONGO", "TABLA", "TIMPAN", "SHAKER"}, "Percussion", ""},
        {{"GTR", "GUITAR", "NYLON", "STRAT"}, "Guitar", ""},
        {{"E-PNO", "E-PIANO", "EPNO", "RHODES", "WURLI", "ELEC-PNO"}, "Piano / Keys", "Electric Piano"},
        {{"CLAV"}, "Piano / Keys", "Clavinet"},
        {{"HARPSI", "HPSCHD"}, "Piano / Keys", "Harpsichord"},
        {{"PIANO", "PNO", "GRAND"}, "Piano / Keys", "Grand Piano"},
        {{"ORGAN", "ORGN", "B-3", "B3-"}, "Organ", ""},
        {{"BASS"}, "Bass", ""},
        {{"VIOLIN", "VIOLA", "CELLO", "STRING", "STRNG", "STRGS"}, "Bowed Strings", ""},
        {{"BRASS", "HORN", "TRUMP", "TPT", "TROMB", "TUBA"}, "Brass", ""},
        {{"SAX"}, "Reed Instruments", "Saxophone"},
        {{"CLARIN", "OBOE", "BASSOON", "REED"}, "Reed Instruments", ""},
        {{"FLUTE", "PIPE", "RECORDER", "OCARINA"}, "Flute", ""},
        {{"CHOIR", "VOX", "VOICE", "AHH", "OOH", "VOCAL"}, "Vocal", ""},
        {{"BELL", "CHIME", "VIBE", "MARIMBA", "XYLO", "GLOCK"}, "Mallet Instruments", ""},
        {{"SITAR", "KOTO", "HARP", "BANJO", "MANDO", "PLUCK"}, "Plucked Strings", ""},
        {{"PAD"}, "Synth Pad", ""},
        {{"LEAD"}, "Synth Lead", ""},
        {{"FX", "SWEEP", "NOISE", "WIND", "RAIN", "SPACE"}, "Sound Effects", ""},
        {{"SYN", "SQUARE", "SAW", "PULSE", "WAVE", "ANALOG"}, "Synth Misc", ""},
    };
    for (const auto& r : rules)
        for (const char* w : r.words)
            if (w != nullptr && has(n, w)) return {r.type, r.sub};
    return {};
}

std::unique_ptr<SoundCatalog> SoundCatalog::create(const ts::RomSet& roms, double rate, std::string& err) {
    auto e = Engine::create(roms, err);
    if (!e) return nullptr;
    e->prepare(rate, kBlock);
    std::unique_ptr<SoundCatalog> c(new SoundCatalog(std::move(e), rate));
    // The boot (A104): the OS ends on U0-0 at about 3.5 s and the engine counts it booted at kBootMs.
    for (int i = 0; i < 200 && !c->engine_->snapshot().booted; ++i) c->renderSeconds(0.05, nullptr, nullptr);
    c->renderSeconds(0.2, nullptr, nullptr);
    return c;
}

SoundCatalog::SoundCatalog(std::unique_ptr<Engine> e, double rate)
    : engine_(std::move(e)), rate_(rate), block_(kBlock), ml_(kBlock), mr_(kBlock), al_(kBlock), ar_(kBlock) {}

void SoundCatalog::renderSeconds(double seconds, std::vector<float>* left, std::vector<float>* right) {
    int frames = static_cast<int>(std::lround(seconds * rate_));
    while (frames > 0) {
        const int n = std::min(frames, block_);
        engine_->render(ml_.data(), mr_.data(), al_.data(), ar_.data(), n);
        if (left != nullptr && right != nullptr)
            for (int i = 0; i < n; ++i) {
                left->push_back(ml_[static_cast<size_t>(i)] + al_[static_cast<size_t>(i)]);
                right->push_back(mr_[static_cast<size_t>(i)] + ar_[static_cast<size_t>(i)]);
            }
        frames -= n;
    }
}

std::string SoundCatalog::name(SoundSlot s) {
    const auto bytes = selectBytes(s);
    engine_->midi(0, bytes.data(), static_cast<int>(bytes.size()));
    renderSeconds(kSelectWait, nullptr, nullptr);
    return selectedSoundName(engine_->snapshot().panel);
}

std::string selectedSoundName(const ts::PanelState& panel) {
    for (int r = 0; r < 2; ++r) {
        std::string sel = selectionText(panel.text[r], ts::kPanelCols, panel.underline[r]);
        static const std::string kSuffix = " selected";
        if (sel.size() > kSuffix.size() && sel.compare(sel.size() - kSuffix.size(), kSuffix.size(), kSuffix) == 0)
            sel.resize(sel.size() - kSuffix.size());
        if (sel.find(", ") != std::string::npos) sel.resize(sel.find(", "));  // two runs: the first
        if (!sel.empty()) return sel;
    }
    return {};
}

void SoundCatalog::play(const std::vector<Note>& notes, double seconds, std::vector<float>& left,
                        std::vector<float>& right) {
    struct Ev {
        int64_t frame;
        uint8_t status, d1, d2;
    };
    std::vector<Ev> evs;
    for (const auto& n : notes) {
        evs.push_back({static_cast<int64_t>(n.start * rate_), 0x90, static_cast<uint8_t>(n.pitch),
                       static_cast<uint8_t>(n.velocity)});
        evs.push_back({static_cast<int64_t>((n.start + n.length) * rate_), 0x80, static_cast<uint8_t>(n.pitch), 0x40});
    }
    std::stable_sort(evs.begin(), evs.end(), [](const Ev& a, const Ev& b) { return a.frame < b.frame; });
    left.clear();
    right.clear();
    const int64_t total = static_cast<int64_t>(std::lround(seconds * rate_));
    size_t next = 0;
    for (int64_t pos = 0; pos < total; pos += block_) {
        const int n = static_cast<int>(std::min<int64_t>(block_, total - pos));
        for (; next < evs.size() && evs[next].frame < pos + n; ++next) {
            const uint8_t m[3] = {evs[next].status, evs[next].d1, evs[next].d2};
            engine_->midi(static_cast<int>(std::max<int64_t>(0, evs[next].frame - pos)), m, 3);
        }
        renderSeconds(n / rate_, &left, &right);
    }
}

namespace {

using Note = SoundCatalog::Note;

// DECISION A143: the preview phrases (after the user's HS2 Port, renderPreview): 120 bpm eighth notes by sound type.
std::vector<Note> phraseFor(const std::pair<std::string, std::string>& t) {
    std::vector<Note> n;
    const double e = 0.25;
    if (t.first == "Bass") {
        const int pitch[] = {36, 36, 43, 46, 48, 43};
        const double at[] = {0, 2, 3, 4, 6, 7}, len[] = {0.45, 0.2, 0.2, 0.45, 0.2, 0.2};
        for (int i = 0; i < 6; ++i) n.push_back({at[i] * e, len[i], pitch[i], 100});
        n.push_back({8 * e, 0.75, 36, 100});
    } else if (t.first == "Percussion" || t.first == "Mallet Instruments" || t.first == "Drums") {
        const int pitch[] = {60, 62, 64, 65, 67, 65, 64, 62};
        for (int i = 0; i < 8; ++i) n.push_back({i * e, 0.2, pitch[i], i % 2 == 0 ? 105 : 85});
        n.push_back({8 * e, 0.6, 60, 105});
    } else if (t.first == "Sound Effects") {
        n.push_back({0, 2.5, 60, 100});
    } else {  // a rising C major arpeggio, then the chord with its bass note
        const int arp[] = {60, 64, 67, 72};
        for (int i = 0; i < 4; ++i) n.push_back({i * e, 0.24, arp[i], 95});
        for (int p : {48, 60, 64, 67}) n.push_back({4 * e, 1.75, p, 95});
    }
    return n;
}

float rms(const std::vector<float>& l, const std::vector<float>& r, size_t start, size_t count) {
    double sum = 0;
    size_t n = 0;
    for (size_t i = start; i < std::min(l.size(), start + count); ++i, ++n) sum += l[i] * l[i] + r[i] * r[i];
    return n > 0 ? static_cast<float>(std::sqrt(sum / (2.0 * static_cast<double>(n)))) : 0.0f;
}

}  // namespace

void SoundCatalog::preview(SoundSlot s, double seconds, std::vector<float>& left, std::vector<float>& right) {
    const std::string n = name(s);
    play(phraseFor(soundType(n)), seconds, left, right);
    if (rms(left, right, 0, left.size()) < 1e-3f) {
        // The keys that sound: every key C2-C7 briefly, then a phrase of up to eight of them.
        constexpr double step = 0.05;
        std::vector<Note> probe;
        for (int k = 36; k <= 96; ++k) probe.push_back({(k - 36) * step, step * 0.8, k, 110});
        std::vector<float> pl, pr;
        play(probe, (96 - 36 + 1) * step + 0.5, pl, pr);
        std::vector<std::pair<int, float>> level;
        float loudest = 0;
        for (const auto& p : probe) {
            const float v = rms(pl, pr, static_cast<size_t>(p.start * rate_), static_cast<size_t>(step * rate_));
            level.push_back({p.pitch, v});
            loudest = std::max(loudest, v);
        }
        std::vector<int> keys;
        for (const auto& [k, v] : level)
            if (loudest > 1e-5f && v > loudest * 0.1f) keys.push_back(k);
        if (!keys.empty()) {
            std::vector<Note> phrase;
            const int count = std::min<int>(8, static_cast<int>(keys.size()));
            for (int i = 0; i < count; ++i) {
                const int k = keys[static_cast<size_t>(count == 1 ? 0 : i * (static_cast<int>(keys.size()) - 1) /
                                                                            (count - 1))];
                phrase.push_back({i * 0.25, 0.2, k, i % 2 == 0 ? 110 : 90});
            }
            phrase.push_back({count * 0.25, 0.6, phrase.front().pitch, 110});
            renderSeconds(0.5, nullptr, nullptr);  // the probe's tail
            play(phrase, seconds, left, right);
        }
    }
    float peak = 0;
    for (size_t i = 0; i < left.size(); ++i) peak = std::max({peak, std::fabs(left[i]), std::fabs(right[i])});
    if (peak > 1e-6f) {
        const float g = std::min(0.7f / peak, 4.0f);
        for (size_t i = 0; i < left.size(); ++i) {
            left[i] *= g;
            right[i] *= g;
        }
    }
    const size_t fade = std::min(left.size(), static_cast<size_t>(0.4 * rate_));
    for (size_t i = 0; i < fade; ++i) {
        const float g = 1.0f - static_cast<float>(i + 1) / static_cast<float>(fade);
        left[left.size() - fade + i] *= g;
        right[right.size() - fade + i] *= g;
    }
}

}  // namespace ens::app
