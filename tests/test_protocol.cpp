#include "protocol.h"
#include "sha256.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <vector>

using namespace ff;

static void test_crc() {
    const char* s = "123456789";
    assert(crc32(reinterpret_cast<const uint8_t*>(s), 9) == 0xCBF43926u);
}

static void test_configs() {
    MainConfig c = MainConfig::makeDefault();
    assert(c.raw[4] == 7);
    assert(c.whammyCh() == kPinNone);
    assert(c.tiltPin() == kPinNone);
    assert(c.valid());
    c.setPin(kGreen, 6);
    c.setPin(kRed, 7);
    c.setAccelPins(0, 1);
    c.setTiltSensorDefault(0, kSrcAccelY, 1, false, 35, 1900, 3100);
    c.setTiltFunc(1, kTiltFuncStar);
    c.setUsbMode(kModeXInput);
    c.seal();
    assert(c.valid());
    MainConfig c2;
    std::string err;
    assert(c2.parse(c.raw.data(), kCfgSize, &err));
    assert(c2.pin(kGreen) == 6);
    assert(c2.accelSda() == 0 && c2.accelScl() == 1);
    const auto ts = c2.tiltSensor(0);
    assert(ts.src == kSrcAccelY && ts.target == 1 && ts.threshold == 35 && ts.min == 1900 && ts.max == 3100);
    // corrupting a byte invalidates the crc
    auto bad = c;
    bad.raw[50] ^= 0x55;
    assert(!bad.valid());

    ExtConfig e = ExtConfig::makeDefault();
    assert(e.valid());
    assert(e.devName().empty());
    assert(e.setDevName("Polybar DIY #1"));
    e.setTiltSwType(1);
    e.setStrumGuard(15);
    e.setCurve(1, -40);
    e.seal();
    assert(e.valid());
    ExtConfig e2;
    assert(e2.parse(e.raw.data(), kExtSize, &err));
    assert(e2.devName() == "Polybar DIY #1");
    assert(e2.tiltSwType() == 1 && e2.strumGuard() == 15 && e2.curve(1) == -40);
    assert(!e2.setDevName(std::string(30, 'a')));

    // New v1 settings accessors map to the exact YAGCC byte offsets.
    c.setFretColorAll(2, 0x12, 0x34, 0x56);
    assert(c.raw[42 + 2 * 3] == 0x12 && c.raw[43 + 2 * 3] == 0x34 && c.raw[44 + 2 * 3] == 0x56);
    assert(c.raw[172 + 2 * 3] == 0x12 && c.raw[187 + 2 * 3] == 0x12 && c.raw[189 + 2 * 3] == 0x56);
    c.setRgbBrightness(99);
    c.setLedOrder(3);
    c.setRgbEffect(4);
    c.setRgbSpeed(7);
    c.setZoneIdle(0, 5);
    c.setZonePress(0, 2);
    c.setZoneLevel(0, 80);
    c.setStarColor(1, 2, 3);
    c.setStarAnim(6);
    c.setLedFlags(0x03);
    c.setSleepMin(15);
    c.setXinputOpts(4);
    c.seal();
    MainConfig c3;
    assert(c3.parse(c.raw.data(), kCfgSize, &err));
    assert(c3.fretColorComp(2, 1) == 0x34 && c3.rgbBrightness() == 99 && c3.ledOrder() == 3);
    assert(c3.rgbEffect() == 4 && c3.rgbSpeed() == 7 && c3.zoneIdle(0) == 5 && c3.zonePress(0) == 2);
    assert(c3.zoneLevel(0) == 80 && c3.starColor(0) == 1 && c3.starColor(2) == 3 && c3.starAnim() == 6);
    assert(c3.ledFlags() == 0x03 && c3.sleepMin() == 15 && c3.xinputOpts() == 4);

    e.setDeadzone(7);
    e.setBtSleep(12);
    e.setTiltSwFilter(4);
    e.setLedFlags(1);
    e.seal();
    ExtConfig e3;
    assert(e3.parse(e.raw.data(), kExtSize, &err));
    assert(e3.deadzone() == 7 && e3.btSleep() == 12 && e3.tiltSwFilter() == 4 && e3.ledFlags() == 1);
}

static void test_info_status() {
    uint8_t info[16]{};
    std::memcpy(info, "YACC", 4);
    info[4] = 0; info[5] = 58; info[6] = kBoardPico2;
    info[7] = 0x02; // rgb capable bit set by firmware always
    info[8] = 23; info[9] = 3; info[10] = 9; info[11] = kModeXInput;
    DeviceInfo di; std::string err;
    assert(parseInfo(info, sizeof(info), di, &err));
    assert(di.major == 0 && di.minor == 58 && di.board == kBoardPico2 && di.funcs == 9);
    assert(std::string(boardName(di.board)) == "Pico 2");

    uint8_t st[96]{};
    wr32(st, 0xFFFFFFFFu & ~(1u << 6)); // GP6 pressed (low)
    wr16(st + 4, 100); wr16(st + 6, 2000); wr16(st + 8, 3000);
    st[10 + 6] = 3;
    st[33] = 0x04; // save_ok
    st[34] = kAccelAdxl345;
    wr16(st + 35, 2048); wr16(st + 37, 3100); wr16(st + 39, 1000);
    wr16(st + 41, 0xFFFF); wr16(st + 43, 0xFFFF); wr16(st + 45, 0xFFFF);
    st[55] = 0; // mode row
    wr32(st + 56, 0x03);
    st[76] = 0;
    StatusSnapshot s;
    assert(parseStatus(st, sizeof(st), s, &err));
    assert(s.has_ext && s.mask != 0 && pinPressed(s, 6) && !pinPressed(s, 7));
    assert(s.counts[6] == 3);
    assert(s.accelType == kAccelAdxl345);
    assert(s.accelRaw[1] == 3100);
    assert(s.saveOk());
    assert(tiltSourceRaw(s, kSrcAccelY) == 3100);
    assert(tiltSourceRaw(s, kSrcAccelX) == 2048);
    assert(tiltValuePercent(s, kSrcAccelY, 0, 2048, 3100) == 100);
    assert(tiltValuePercent(s, kSrcAccelY, 0, 1900, 3100) > 80);
    // short status still parses base fields
    StatusSnapshot s2;
    assert(parseStatus(st, 55, s2, &err));
    assert(!s2.has_ext && s2.accelType == kAccelAdxl345);
}

static void test_uf2() {
    std::ifstream f("assets/firmware/yagcc-pico2.uf2", std::ios::binary);
    assert(f.good());
    std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    Uf2Image img;
    std::string err;
    assert(parseUf2(bytes, img, &err));
    assert(img.family == kFamilyRp2350ArmS);
    assert(img.skippedAbsolute);
    // Pinned to the official YAGCC v0.58 site build (224768 B, 439 UF2 blocks:
    // 1 absolute marker + 438 RP2350 Arm-S payload blocks). A stale asset fails here.
    assert(bytes.size() == 224768);
    assert(img.blocks.size() == 438);
    assert(img.payloadBytes == 438 * 256);
    assert(uf2MatchesChip(img, true));
    assert(!uf2MatchesChip(img, false));
    assert(img.blocks[0].addr == 0x10000000u);

    // The bundled copy must be the verified v0.58 site build, never a stale asset.
    assert(sha256Hex(bytes) == "c625e874aafe75417ac07c4fd4918656c902fdec249e0a9516a19f7d98607d39");

    std::vector<uint8_t> bad(bytes.begin(), bytes.begin() + 100);
    Uf2Image junk;
    assert(!parseUf2(bad, junk, &err));
    assert(!parseUf2({}, junk, &err));
}

static void test_pin_detector() {
    uint8_t counts[kNumDigitalPins]{};
    PinDetector d;
    auto r = d.feed(0, counts);
    assert(r.kind == PinDetector::Result::None);
    counts[7] = 1;
    r = d.feed(200, counts);
    assert(r.kind == PinDetector::Result::None);
    counts[7] = 2;
    r = d.feed(500, counts);
    assert(r.kind == PinDetector::Result::Pin && r.pin == 7);

    // too far apart
    std::memset(counts, 0, sizeof(counts));
    PinDetector d2;
    d2.feed(0, counts);
    counts[3] = 1; d2.feed(100, counts);
    counts[3] = 2;
    r = d2.feed(1500, counts);
    assert(r.kind == PinDetector::Result::None);

    // wrap-around
    std::memset(counts, 0, sizeof(counts));
    PinDetector d3;
    counts[4] = 255; d3.feed(0, counts);
    counts[4] = 1;
    r = d3.feed(300, counts);
    assert(r.kind == PinDetector::Result::Pin && r.pin == 4);

    // excluded & ambiguous
    std::memset(counts, 0, sizeof(counts));
    PinDetector d4(1000, 2);
    d4.setExclude({7});
    d4.feed(0, counts);
    counts[7] = 2;
    r = d4.feed(100, counts);
    assert(r.kind == PinDetector::Result::Used && r.pins.size() == 1 && r.pins[0] == 7);
    std::memset(counts, 0, sizeof(counts));
    PinDetector d5;
    d5.feed(0, counts);
    counts[1] = 2; counts[2] = 2;
    r = d5.feed(100, counts);
    assert(r.kind == PinDetector::Result::Ambiguous && r.pins.size() == 2);
}

int main() {
    test_crc();
    test_configs();
    test_info_status();
    test_uf2();
    test_pin_detector();
    std::printf("test_protocol: all tests passed\n");
    return 0;
}
