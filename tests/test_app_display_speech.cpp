// What the display says (A133): rows as speech, the settle and longest-wait timing, only the changed rows, the
// silent follow while speech is off, and the LEDs by name.
#include <cstdio>
#include <string>

#include "app/display_speech.h"
#include "check.h"

using ens::app::DisplaySpeech;

namespace {

// A 40-column row from text, padded with spaces as the display holds it.
struct Row {
    explicit Row(const char* s) {
        int i = 0;
        for (; s[i] != 0 && i < 40; ++i) c[i] = s[i];
        for (; i < 40; ++i) c[i] = ' ';
    }
    char c[40];
};

}  // namespace

TEST(display_speech_row_text) {
    CHECK(ens::app::speakableRow(Row("  PSET   GRAND PIANO    ").c, 40) == "PSET GRAND PIANO");
    CHECK(ens::app::speakableRow(Row("").c, 40).empty());
    // Codes the panel draws blank (A113) read as spaces; a 0 byte ends the row.
    const char odd[6] = {'A', 0x01, 'B', 0x7F, 'C', 0};
    CHECK(ens::app::speakableRow(odd, 40) == "A B C");
    CHECK(ens::app::speakableRow(Row("ABCDEF").c, 3) == "ABC");
    CHECK(ens::app::displayText(Row("TOP").c, Row("BOTTOM").c, 40) == "TOP. BOTTOM");
    CHECK(ens::app::displayText(Row("").c, Row("BOTTOM").c, 40) == "BOTTOM");
    CHECK(ens::app::displayText(Row("").c, Row("").c, 40) == "Display blank");
}

TEST(display_speech_waits_for_the_display_to_settle) {
    DisplaySpeech s;
    const Row top("PSET 1"), bottom("GRAND PIANO");
    CHECK(s.update(top.c, bottom.c, 40, 0, 0, 1000, true).empty());
    CHECK(s.update(top.c, bottom.c, 40, 0, 0, 1000 + DisplaySpeech::kSettleMs - 1, true).empty());
    CHECK(s.update(top.c, bottom.c, 40, 0, 0, 1000 + DisplaySpeech::kSettleMs, true) == "PSET 1. GRAND PIANO");
    CHECK(s.update(top.c, bottom.c, 40, 0, 0, 5000, true).empty());  // said once
    // Only the row that changed.
    const Row bottom2("BRIGHT PIANO");
    CHECK(s.update(top.c, bottom2.c, 40, 0, 0, 6000, true).empty());
    CHECK(s.update(top.c, bottom2.c, 40, 0, 0, 6000 + DisplaySpeech::kSettleMs, true) == "BRIGHT PIANO");
    // A row that goes blank is not said; nor is a change undone before it settled.
    CHECK(s.update(top.c, Row("").c, 40, 0, 0, 7000, true).empty());
    CHECK(s.update(top.c, Row("").c, 40, 0, 0, 7000 + DisplaySpeech::kSettleMs, true).empty());
    CHECK(s.update(Row("PSET 2").c, Row("").c, 40, 0, 0, 8000, true).empty());
    CHECK(s.update(top.c, Row("").c, 40, 0, 0, 8050, true).empty());
    CHECK(s.update(top.c, Row("").c, 40, 0, 0, 8050 + DisplaySpeech::kSettleMs, true).empty());
}

TEST(display_speech_says_a_moving_display_by_the_longest_wait) {
    // A slider moving: the value changes every 33 ms tick, so it never settles; it is said kMaxWaitMs after the
    // first change, then again kMaxWaitMs after the next.
    DisplaySpeech s;
    const Row top("VOLUME");
    char value[8];
    int said = 0;
    std::string last;
    for (uint32_t t = 0; t <= 2 * DisplaySpeech::kMaxWaitMs + 100; t += 33) {
        std::snprintf(value, sizeof value, "%u", t);
        const std::string out = s.update(top.c, Row(value).c, 40, 0, 0, t, true);
        if (!out.empty()) {
            ++said;
            last = out;
        }
    }
    CHECK_EQ(said, 2);
    CHECK(last.find("VOLUME") == std::string::npos);  // the second time, only the value changed
}

TEST(display_speech_follows_silently_while_off) {
    DisplaySpeech s;
    CHECK(s.update(Row("A").c, Row("B").c, 40, 0, 0, 0, false).empty());
    CHECK(s.update(Row("A").c, Row("C").c, 40, 0, 0, 500, false).empty());
    // Speech on: nothing that changed while off is said; the next change is.
    CHECK(s.update(Row("A").c, Row("C").c, 40, 0, 0, 1000, true).empty());
    CHECK(s.update(Row("A").c, Row("D").c, 40, 0, 0, 1100, true).empty());
    CHECK(s.update(Row("A").c, Row("D").c, 40, 0, 0, 1100 + DisplaySpeech::kSettleMs, true) == "D");
    // reset: the whole display again.
    s.reset();
    CHECK(s.update(Row("A").c, Row("D").c, 40, 0, 0, 2000, true).empty());
    CHECK(s.update(Row("A").c, Row("D").c, 40, 0, 0, 2000 + DisplaySpeech::kSettleMs, true) == "A. D");
}

TEST(display_speech_clock_wraps) {
    DisplaySpeech s;
    const uint32_t t0 = 0xFFFFFFF0u;
    CHECK(s.update(Row("A").c, Row("B").c, 40, 0, 0, t0, true).empty());
    CHECK(s.update(Row("A").c, Row("B").c, 40, 0, 0, t0 + DisplaySpeech::kSettleMs, true) == "A. B");
}

TEST(display_speech_leds_by_name) {
    CHECK(ens::app::ledsText(0, false) == "No LEDs lit");
    // LED 1 Presets lit, LED 10 Bank 3 flashing (bit 16 + 10), the Seqs/Songs LED.
    const std::string s = ens::app::ledsText((1u << 1) | (1u << (16 + 10)), true);
    CHECK(s == "Seqs/Songs, Presets, Bank 3 flashing");
    // A two-line label reads as one line.
    CHECK(ens::app::ledsText(1u << 6, false) == "Replace Track Sound");
}

namespace {
// Columns [from, to) set, as PanelState::underline.
uint64_t cols(int from, int to) {
    uint64_t m = 0;
    for (int c = from; c < to; ++c) m |= uint64_t{1} << c;
    return m;
}
}  // namespace

// A138: the OS underlines the selected item. Rows as the OS shows them after Presets, Bank 3 and Soft 2 (tsemu boot
// --press 5500:PRESETS --press 6000:BANK3 --press 7400:SOFT2): columns 17-27, "ECHO-HARPS ", underlined.
TEST(display_speech_says_the_selection) {
    const Row top("U0-3 SPACEBELLS  ECHO-HARPS    SLUMBER"), bottom("PSET BOREALISPAD  SITAR-PAD  VELO-ORIENT");
    CHECK(ens::app::speakableRow(top.c, 40, cols(17, 28)) == "U0-3 SPACEBELLS, ECHO-HARPS selected, SLUMBER");
    CHECK(ens::app::speakableRow(top.c, 40, cols(0, 4)) == "U0-3 selected, SPACEBELLS ECHO-HARPS SLUMBER");
    CHECK(ens::app::speakableRow(top.c, 40, cols(31, 40)) == "U0-3 SPACEBELLS ECHO-HARPS, SLUMBER selected");
    CHECK(ens::app::speakableRow(top.c, 40, cols(38, 40)).find("selected") == std::string::npos);  // blank cells
    CHECK(ens::app::selectionText(top.c, 40, cols(17, 28)) == "ECHO-HARPS selected");
    CHECK(ens::app::displayText(top.c, bottom.c, 40, cols(17, 28), 0) ==
          "U0-3 SPACEBELLS, ECHO-HARPS selected, SLUMBER. PSET BOREALISPAD SITAR-PAD VELO-ORIENT");

    // A new bank: the whole row with its selection. Another soft button on the same bank: only the new selection.
    DisplaySpeech s;
    CHECK(s.update(top.c, bottom.c, 40, cols(5, 16), 0, 0, true).empty());
    CHECK(s.update(top.c, bottom.c, 40, cols(5, 16), 0, DisplaySpeech::kSettleMs, true) ==
          "U0-3, SPACEBELLS selected, ECHO-HARPS SLUMBER. PSET BOREALISPAD SITAR-PAD VELO-ORIENT");
    CHECK(s.update(top.c, bottom.c, 40, cols(17, 28), 0, 1000, true).empty());
    CHECK(s.update(top.c, bottom.c, 40, cols(17, 28), 0, 1000 + DisplaySpeech::kSettleMs, true) ==
          "ECHO-HARPS selected");
    // The underline gone, the text the same: nothing to say.
    CHECK(s.update(top.c, bottom.c, 40, 0, 0, 2000, true).empty());
    CHECK(s.update(top.c, bottom.c, 40, 0, 0, 2000 + DisplaySpeech::kSettleMs, true).empty());
}