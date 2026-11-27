// The sound catalogue (A143): the 540 slots, their groups, places and selection bytes, the sound types; on the ROMs,
// the names the emulated TS shows for known slots (tsemu: BANKSET+BANK3 shows R3-0 with FANTASIA TRANS-COMP BEST-PAD
// on its row 1, positions 4-6; R2-9 ends with REMEMBER-ME; Presets, Bank 3, Soft4 is BOREALISPAD) and a preview that
// sounds.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "app/sound_catalog.h"
#include "check.h"
#include "ts_firmware.h"

using ens::app::SoundCatalog;
using ens::app::SoundSlot;

TEST(sound_catalog_slots) {
    const auto v = ens::app::soundSlots();
    CHECK_EQ(v.size(), 540u);
    int presets = 0, user = 0;
    for (const auto& s : v) {
        presets += s.preset();
        user += s.userMemory();
    }
    CHECK_EQ(presets, 60);
    CHECK_EQ(user, 180);  // U0, U1 and the presets
    const SoundSlot r3{3, 14}, p{0, 81};
    CHECK(ens::app::slotGroup(r3) == "R3 ROM BankSet" && ens::app::slotPlace(r3) == "R3-2" && r3.position() == 3);
    CHECK(ens::app::slotGroup(SoundSlot{1, 0}) == "U1 User BankSet");
    CHECK(ens::app::slotGroup(p) == "Presets" && ens::app::slotPlace(p) == "Preset bank 3" && p.position() == 4);
    const auto b = ens::app::selectBytes(r3);
    CHECK(std::vector<uint8_t>(b.begin(), b.end()) == (std::vector<uint8_t>{0xB0, 0x00, 0x00, 0x20, 0x03, 0xC0, 0x0E}));
    const auto bp = ens::app::selectBytes(p);
    CHECK(std::vector<uint8_t>(bp.begin(), bp.end()) ==
          (std::vector<uint8_t>{0xB0, 0x00, 0x00, 0x20, 0x00, 0xC0, 0x51}));
}

TEST(sound_catalog_types) {
    CHECK(ens::app::soundType("12-STR-GTR").first == "Guitar");
    CHECK(ens::app::soundType("BABY-GRAND").second == "Grand Piano");
    CHECK(ens::app::soundType("COUNTRY-KIT").first == "Drums");
    CHECK(ens::app::soundType("BOREALISPAD").first == "Synth Pad");
    CHECK(ens::app::soundType("ZZZ").first.empty());
}

TEST(sound_catalog_names_from_the_ts) {
    ens::ts::RomSet roms;
    if (!readTsRoms(roms)) {
        std::printf("  skip: ROMs not found\n");
        return;
    }
    std::string err;
    auto c = SoundCatalog::create(roms, 44100.0, err);
    CHECK(c != nullptr);
    if (!c) return;
    const std::string a = c->name({3, 3}), b = c->name({3, 4}), d = c->name({2, 59}), e = c->name({0, 81});
    std::printf("  names: %s, %s, %s, %s\n", a.c_str(), b.c_str(), d.c_str(), e.c_str());
    CHECK(a == "FANTASIA" && b == "TRANS-COMP");
    CHECK(d == "REMEMBER-ME");
    CHECK(e == "BOREALISPAD");

    std::vector<float> l, r;
    c->preview({3, 0}, 4.0, l, r);
    float peak = 0;
    for (size_t i = 0; i < l.size(); ++i) peak = std::max({peak, std::fabs(l[i]), std::fabs(r[i])});
    std::printf("  preview: %zu frames, peak %.3f\n", l.size(), peak);
    CHECK(l.size() == 176400u && r.size() == l.size());
    CHECK(peak > 0.6f && peak <= 0.701f);  // normalised to 0.7
    CHECK(std::fabs(l.back()) < 1e-6f);   // faded out
}
