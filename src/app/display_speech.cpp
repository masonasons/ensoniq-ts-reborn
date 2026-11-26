#include "app/display_speech.h"

#include <vector>

#include "app/panel_layout.h"

namespace ens::app {

namespace {

// Columns [from, to) as speech: printable codes kept, the rest spaces, runs of spaces as one, trimmed.
std::string clean(const char* row, int from, int to) {
    std::string out;
    bool space = false;
    for (int i = from; i < to; ++i) {
        const auto c = static_cast<unsigned char>(row[i]);
        if (c > 0x20 && c <= 0x7E) {
            if (space && !out.empty()) out += ' ';
            out += static_cast<char>(c);
            space = false;
        } else {
            space = true;  // 0x20, and the codes drawn blank
        }
    }
    return out;
}

int length(const char* row, int cols) {
    int n = 0;
    while (n < cols && row[n] != 0) ++n;
    return n;
}

struct Run {
    std::string text;
    bool underlined;
};

// The row cut where the underline starts and stops; empty runs left out.
std::vector<Run> runs(const char* row, int cols, uint64_t underline) {
    std::vector<Run> out;
    const int n = length(row, cols);
    int start = 0;
    for (int i = 1; i <= n; ++i) {
        const bool here = ((underline >> start) & 1u) != 0;
        if (i < n && (((underline >> i) & 1u) != 0) == here) continue;
        auto text = clean(row, start, i);
        if (!text.empty()) out.push_back({std::move(text), here});
        start = i;
    }
    return out;
}

}  // namespace

std::string speakableRow(const char* row, int cols, uint64_t underline) {
    std::string out;
    bool lastSelected = false;
    for (const auto& r : runs(row, cols, underline)) {
        if (!out.empty()) out += r.underlined || lastSelected ? ", " : " ";
        out += r.text;
        if (r.underlined) out += " selected";
        lastSelected = r.underlined;
    }
    return out;
}

std::string selectionText(const char* row, int cols, uint64_t underline) {
    std::string out;
    for (const auto& r : runs(row, cols, underline)) {
        if (!r.underlined) continue;
        if (!out.empty()) out += ", ";
        out += r.text + " selected";
    }
    return out;
}

std::string displayText(const char* top, const char* bottom, int cols, uint64_t underlineTop,
                        uint64_t underlineBottom) {
    const std::string a = speakableRow(top, cols, underlineTop), b = speakableRow(bottom, cols, underlineBottom);
    if (a.empty() && b.empty()) return "Display blank";
    if (a.empty() || b.empty()) return a + b;
    return a + ". " + b;
}

std::string ledsText(uint32_t leds, bool seqLed) {
    std::string out;
    for (const Control& c : panelLayout()) {
        if (c.kind != ControlKind::Led) continue;
        const bool flashing = c.id != kSeqLedId && ((leds >> (16 + c.id)) & 1u) != 0;
        const bool lit = c.id == kSeqLedId ? seqLed : ((leds >> c.id) & 1u) != 0;
        if (!flashing && !lit) continue;
        if (!out.empty()) out += ", ";
        for (const char* p = c.label; *p != 0; ++p) out += *p == '\n' ? ' ' : *p;
        if (flashing) out += " flashing";
    }
    return out.empty() ? "No LEDs lit" : out;
}

std::string DisplaySpeech::update(const char* top, const char* bottom, int cols, uint64_t underlineTop,
                                  uint64_t underlineBottom, uint32_t nowMs, bool speak) {
    const char* text[2] = {top, bottom};
    const uint64_t under[2] = {underlineTop, underlineBottom};
    Row rows[2];
    for (int r = 0; r < 2; ++r)
        rows[r] = {speakableRow(text[r], cols), speakableRow(text[r], cols, under[r]),
                   selectionText(text[r], cols, under[r])};
    if (rows[0] != seen_[0] || rows[1] != seen_[1]) {
        if (!waiting_) firstChange_ = nowMs;
        waiting_ = true;
        lastChange_ = nowMs;
        seen_[0] = rows[0];
        seen_[1] = rows[1];
    }
    if (!speak) {
        said_[0] = seen_[0];
        said_[1] = seen_[1];
        waiting_ = false;
        return {};
    }
    // Unsigned differences: right across the clock's wrap.
    if (!waiting_ || (nowMs - lastChange_ < kSettleMs && nowMs - firstChange_ < kMaxWaitMs)) return {};
    waiting_ = false;
    std::string out;
    for (int r = 0; r < 2; ++r) {
        const Row& now = seen_[r];
        if (!(now != said_[r]) || now.plain.empty()) continue;
        // DECISION A138: the same text with the underline moved: only the new selection (a soft button pressed on
        // the same bank says "ECHO-HARPS selected", not the six names again). An underline that went away says nothing.
        const std::string& say = now.plain == said_[r].plain ? now.selection : now.marked;
        if (say.empty()) continue;
        if (!out.empty()) out += ". ";
        out += say;
    }
    said_[0] = seen_[0];
    said_[1] = seen_[1];
    return out;
}

void DisplaySpeech::reset() {
    for (auto* rows : {said_, seen_})
        for (int r = 0; r < 2; ++r) rows[r] = Row{};
    waiting_ = false;
}

}  // namespace ens::app
