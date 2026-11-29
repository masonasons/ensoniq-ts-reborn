#include "check.h"
#include "esp/esp.h"
#include "esp/esp_isa.h"
#include "ts/board.h"

using namespace ens;
using namespace ens::ts;
using ens::esp::Instr;
using ens::esp::Op;
using ens::esp::RamOp;

namespace {
constexpr uint8_t kZero = 255, kSer0L = 235, kSer1L = 237;

uint64_t word(uint8_t b, uint8_t a, Op op) {
    return Instr{kZero, kZero, b, a, op, 0, false, true, RamOp::ReadDelay}.encode();
}

struct Rig {
    WaveMemory waves;
    Board board{waves};
    OttoFrame f{};
    Rig() {
        board.esp().setInstr(0, word(kSer0L, kSer1L, Op::MOV));  // SER0L -> SER1L
        board.esp().setInstr(1, word(kZero, kZero, Op::END));
    }
};
}  // namespace

TEST(ts_route_otto_to_esp_inputs) {
    Rig r;
    r.f.ch[0][0] = 0x12340;
    Audio a = r.board.route(r.f, kEspSlotsPerFrame);
    CHECK_EQ(a.mainL, 0x1234);
}

TEST(ts_route_effects_mix_keeps_the_esp_and_aux) {
    Rig r;
    r.f.ch[0][0] = 16000;
    r.f.ch[1][0] = 32000;
    r.f.ch[2][0] = -8000;
    r.f.ch[2][1] = 4800;
    r.f.ch[3][1] = 3200;
    constexpr int kMainVolumeRegister = 0x7F;
    r.board.esp().setGpr(kMainVolumeRegister, 0x7FFF00);
    const auto dry = r.board.route(r.f, kEspSlotsPerFrame, 0);
    const auto halfway = r.board.route(r.f, kEspSlotsPerFrame, 50);
    const auto native = r.board.route(r.f, kEspSlotsPerFrame);
    CHECK_EQ(dry.mainL, 2500);
    CHECK_EQ(dry.mainR, 300);
    CHECK_EQ(halfway.mainL, 1750);
    CHECK_EQ(halfway.mainR, 150);
    CHECK_EQ(native.mainL, 1000);
    CHECK_EQ(native.mainR, 0);
    CHECK_EQ(dry.auxR, 200);
    CHECK_EQ(halfway.auxR, dry.auxR);
    CHECK_EQ(native.auxR, dry.auxR);
    r.board.esp().setGpr(kMainVolumeRegister, 0x3FFF80);  // half gain
    const auto attenuated = r.board.route(r.f, kEspSlotsPerFrame, 0);
    CHECK_EQ(attenuated.mainL, 1250);
    CHECK_EQ(attenuated.mainR, 150);
    r.board.esp().setGpr(kMainVolumeRegister, 0);
    const auto muted = r.board.route(r.f, kEspSlotsPerFrame, 0);
    CHECK_EQ(muted.mainL, 0);
    CHECK_EQ(muted.mainR, 0);
    CHECK_EQ(muted.auxR, dry.auxR);
}

TEST(ts_route_host_bus_levels_preserve_other_inputs) {
    Rig r;
    r.f.ch[0][0] = 16000;
    r.f.ch[1][0] = 32000;
    r.f.ch[2][1] = -4800;
    r.f.ch[3][0] = 6400;
    r.board.esp().setGpr(0x7F, 0x7FFF00);
    const BusLevels levels{50, 25, 0, 80};
    const auto a = r.board.route(r.f, kEspSlotsPerFrame, 100, levels);
    CHECK_EQ(a.mainL, 500);  // the rig's ESP program passes through FX1
    CHECK_EQ(a.auxL, 320);
    const auto dry = r.board.route(r.f, kEspSlotsPerFrame, 0, levels);
    CHECK_EQ(dry.mainL, 1000);  // half of 1000 from FX1 and a quarter of 2000 from FX2
    CHECK_EQ(dry.mainR, 0);     // the Dry bus is muted
    CHECK_EQ(dry.auxL, a.auxL);
}

TEST(ts_route_aux_is_otto_ch3) {
    Rig r;
    r.f.ch[3][0] = -0x12340;
    r.f.ch[3][1] = 0x7FFFF;
    Audio a = r.board.route(r.f, kEspSlotsPerFrame);
    CHECK_EQ(a.auxL, -0x1234);
    CHECK_EQ(a.auxR, 0x7FFF);
}

TEST(ts_route_saturates) {
    Rig r;
    r.f.ch[3][0] = -0x80000;
    r.f.ch[3][1] = 0x7FFFF;
    Audio a = r.board.route(r.f, kEspSlotsPerFrame);
    CHECK_EQ(a.auxL, -32768);
    CHECK_EQ(a.auxR, 32767);
}

TEST(ts_route_drops_ch4_ch5) {
    Rig r;
    r.f.ch[4][0] = r.f.ch[4][1] = r.f.ch[5][0] = r.f.ch[5][1] = 0x7FFFF;
    Audio a = r.board.route(r.f, kEspSlotsPerFrame);
    CHECK_EQ(a.mainL, 0);
    CHECK_EQ(a.mainR, 0);
    CHECK_EQ(a.auxL, 0);
    CHECK_EQ(a.auxR, 0);
}

TEST(ts_esp_dram_is_64k_words) {
    Rig r;
    EspBus& bus = r.board;
    bus.write(false, 0xFFFF, 0xAAAA);
    bus.write(false, 0x10000, 0x5555);
    CHECK_EQ(bus.read(false, 0xFFFF), 0xAAAA);
    CHECK_EQ(bus.read(false, 0), 0x5555);
    CHECK_EQ(bus.read(false, 0x10000), 0x5555);
}
