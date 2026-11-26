#pragma once
// What the display says (A133), JUCE-free so the core suite tests it. The editor hands it the two rows each tick
// with their underline masks and a millisecond clock; it answers with the rows that changed, once the display has
// settled, and the editor passes that to Prism (app/source/Speech.h). Message thread; allocates (never on the
// audio path).
#include <cstdint>
#include <string>

namespace ens::app {

// A row as speech: codes 0x20-0x7E kept, every other code a space (the panel draws them blank, A113), each run
// of spaces as one, none at either end. Stops at a 0 byte or after `cols` codes. DECISION A138: an underlined run
// (bit c of `underline`: column c, as PanelState::underline) is the OS's selection, said as "<text> selected"
// between commas: "U0-3 SPACEBELLS, ECHO-HARPS selected, SLUMBER".
std::string speakableRow(const char* row, int cols, uint64_t underline = 0);

// Only the underlined runs of a row, each as "<text> selected", ", " between; empty when nothing is underlined.
std::string selectionText(const char* row, int cols, uint64_t underline);

// The whole display as speech: both rows, ". " between them; "Display blank" when both are empty.
std::string displayText(const char* top, const char* bottom, int cols, uint64_t underlineTop = 0,
                        uint64_t underlineBottom = 0);

// The lit LEDs by their panel names in panel order, a flashing one followed by " flashing" (A113's bits: 16 + n
// flashing, else n lit; the Seqs/Songs LED is seqLed); "No LEDs lit" when none is.
std::string ledsText(uint32_t leds, bool seqLed);

class DisplaySpeech {
public:
    // DECISION A133: the OS writes the display a few characters at a time over the panel link, and moving a
    // slider changes it every tick. A change is said once the rows have stood still kSettleMs, or kMaxWaitMs
    // after the first change if they never do (a slider held moving still says where it is).
    static constexpr uint32_t kSettleMs = 150, kMaxWaitMs = 600;

    // Each tick: the rows as shown, their underline masks and the time. Returns what to say now (the changed,
    // non-blank rows, top first, ". " between), or empty. A row whose text is the same and whose underline moved says
    // only its new selection (A138). With `speak` false the rows are followed but nothing is said, so speech turned
    // on later does not read out what changed meanwhile.
    std::string update(const char* top, const char* bottom, int cols, uint64_t underlineTop, uint64_t underlineBottom,
                       uint32_t nowMs, bool speak);
    // Forget what was said: the next update says the whole display (an editor opening, the engine replaced).
    void reset();

private:
    struct Row {
        std::string plain, marked, selection;
        bool operator!=(const Row& o) const { return plain != o.plain || marked != o.marked; }
    };
    Row said_[2], seen_[2];
    bool waiting_ = false;
    uint32_t firstChange_ = 0, lastChange_ = 0;
};

}  // namespace ens::app
