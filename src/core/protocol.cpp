#include "protocol.h"

#include <algorithm>
#include <cstring>

namespace ff {

uint16_t rd16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
uint32_t rd32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
int16_t rd16s(const uint8_t* p) { return static_cast<int16_t>(rd16(p)); }
void wr16(uint8_t* p, uint16_t v) { p[0] = static_cast<uint8_t>(v & 0xFF); p[1] = static_cast<uint8_t>(v >> 8); }
void wr32(uint8_t* p, uint32_t v) {
    p[0] = static_cast<uint8_t>(v & 0xFF); p[1] = static_cast<uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<uint8_t>((v >> 16) & 0xFF); p[3] = static_cast<uint8_t>((v >> 24) & 0xFF);
}
void wr16s(uint8_t* p, int16_t v) { wr16(p, static_cast<uint16_t>(v)); }

uint32_t crc32(const uint8_t* data, size_t len) {
    uint32_t c = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        c ^= data[i];
        for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

// ---------------------------------------------------------------- MainConfig

static uint16_t cfgWireSize(uint8_t version, size_t available) {
    uint16_t want = kCfgSize;
    if (version <= 4) want = 96;
    else if (version == 5) want = 128;
    else if (version == 6) want = 160;
    if (available < want) return static_cast<uint16_t>(available);
    return want;
}

bool MainConfig::parse(const uint8_t* data, size_t len, std::string* err) {
    if (len < 96 || len > kCfgSize) {
        if (err) *err = "short config reply";
        return false;
    }
    raw.fill(0);
    std::memcpy(raw.data(), data, len);
    if (rd32(raw.data()) != 0x43434159u) {
        if (err) *err = "not a YAGCC config";
        return false;
    }
    const uint8_t v = raw[4];
    if (v < 4 || v > 7) {
        if (err) *err = "config version not supported";
        return false;
    }
    wire_size = cfgWireSize(v, len);
    if (wire_size < 96) {
        if (err) *err = "short config reply";
        return false;
    }
    const uint32_t stored = rd32(&raw[wire_size - 4]);
    if (stored != crc32(raw.data(), wire_size - 4)) {
        if (err) *err = "config checksum mismatch";
        return false;
    }
    return true;
}

void MainConfig::seal() {
    wr32(raw.data(), 0x43434159u);
    if (wire_size < 96) wire_size = kCfgSize;
    if (version() < 4 || version() > 7) {
        raw[4] = 7;
        wire_size = kCfgSize;
    }
    const uint32_t c = crc32(raw.data(), wire_size - 4);
    wr32(&raw[wire_size - 4], c);
}

bool MainConfig::valid() const {
    MainConfig copy = *this;
    return copy.parse(raw.data(), wire_size, nullptr);
}

void MainConfig::setTiltSensorDefault(int i, uint8_t src, uint8_t target, bool invert, uint8_t threshold,
                                      uint16_t lo, uint16_t hi) {
    TiltSensor s;
    s.src = src; s.target = target; s.invert = invert ? 1 : 0;
    s.threshold = static_cast<uint8_t>(std::max(1, std::min(99, static_cast<int>(threshold))));
    s.min = lo; s.max = hi;
    setTiltSensor(i, s);
}

MainConfig MainConfig::makeDefault() {
    MainConfig c;
    c.raw.fill(0);
    c.wire_size = kCfgSize;
    wr32(c.raw.data(), 0x43434159u);
    c.raw[4] = 7;
    for (int i = 0; i < kNumFunctions; i++) c.raw[5 + i] = kPinNone;
    c.raw[14] = kPinNone;          // whammy channel
    c.raw[20] = kPinNone;          // tilt pin
    c.raw[21] = 0x04 | 0x40;       // combined strum + star power LED glow default flags
    c.raw[22] = kModeXInput;
    c.raw[23] = 0;                 // hold release
    wr16(&c.raw[24], 50);          // 5 ms debounce (50 * 100us)
    c.raw[26] = 2;                 // whammy smoothing
    c.raw[27] = 3;                 // whammy deadzone
    const uint8_t bootModes[5] = {0, 3, 2, 1, 5};
    for (int i = 0; i < 5; i++) c.raw[28 + i] = bootModes[i];
    c.raw[33] = kPinNone;          // rgb pin
    c.raw[34] = 40;
    c.raw[35] = 3;
    c.raw[36] = 5;
    for (int i = 0; i < 5; i++) c.raw[37 + i] = static_cast<uint8_t>(i);
    const uint8_t fretCols[5][3] = {{0x22, 0xC5, 0x5E}, {0xEF, 0x44, 0x44}, {0xFA, 0xCC, 0x15},
                                    {0x3B, 0x82, 0xF6}, {0xFB, 0x92, 0x3C}};
    for (int i = 0; i < 5; i++) {
        c.raw[42 + i * 3] = fretCols[i][0];
        c.raw[43 + i * 3] = fretCols[i][1];
        c.raw[44 + i * 3] = fretCols[i][2];
    }
    c.raw[57] = 4;                 // cfg_fix/migrations rev
    c.raw[58] = 0;                 // XInput GH type
    c.raw[59] = 0;                 // WS2812
    c.raw[60] = 0;                 // GRB
    c.raw[61] = kPinNone;          // LED clock pin
    const uint8_t defaultKeys[11] = {0x1E, 0x1F, 0x20, 0x21, 0x22, 0xE5, 0xE4, 0x4E, 0x29, 0x4E, 0x38};
    for (int i = 0; i < 11; i++) c.raw[62 + i] = defaultKeys[i];
    c.raw[73] = kPinNone;          // host D+ pin
    c.raw[74] = 0;                 // fret LEDs present
    c.raw[75] = 0;                 // 0 strum LEDs
    const uint8_t smap[8] = {200, 201, 202, 203, 204, 205, 206, 207};
    for (int i = 0; i < 4; i++) c.raw[76 + i] = smap[i];
    for (int i = 0; i < 4; i++) c.raw[84 + i] = smap[4 + i];
    c.raw[80] = 255; c.raw[81] = 255; c.raw[82] = 255; // strum white
    c.raw[83] = 0; c.raw[88] = 0;
    for (int i = 0; i < 2; i++) {
        const int o = 92 + i * 8;
        c.raw[o] = kPinNone;
        c.raw[o + 1] = i ? 1 : 0;   // target: sensor 1 whammy, sensor 2 press (as protocol.js)
        c.raw[o + 2] = 0;
        c.raw[o + 3] = 50;
        wr16(&c.raw[o + 4], 0);
        wr16(&c.raw[o + 6], 4095);
    }
    c.raw[108] = kPinNone; c.raw[109] = kPinNone;
    c.raw[110] = 0; c.raw[111] = 3; c.raw[112] = 20;
    c.raw[113] = 0;
    c.raw[114] = kPinNone; c.raw[115] = 3; c.raw[116] = 80;
    for (int i = 0; i < 5; i++) c.raw[117 + i] = kPinNone;
    c.raw[122] = kPinNone; c.raw[123] = kPinNone;
    c.raw[124] = 1;               // 1 LED per fret
    const uint8_t lm2[5] = {5, 6, 7, 8, 9};
    for (int i = 0; i < 5; i++) c.raw[125 + i] = lm2[i];
    c.raw[130] = 0;               // tilt switch normally open
    // LED engine v2 defaults (firmware 0.34+)
    c.raw[156] = 1; c.raw[157] = 100; c.raw[158] = 1; c.raw[159] = 5; c.raw[160] = 5; // fret zone solid / light up
    c.raw[164] = 1; c.raw[165] = 100; c.raw[166] = 1; c.raw[167] = 5; c.raw[168] = 5;
    for (int i = 0; i < 5; i++) {
        c.raw[172 + i * 3] = fretCols[i][0]; c.raw[173 + i * 3] = fretCols[i][1]; c.raw[174 + i * 3] = fretCols[i][2];
        c.raw[187 + i * 3] = fretCols[i][0]; c.raw[188 + i * 3] = fretCols[i][1]; c.raw[189 + i * 3] = fretCols[i][2];
    }
    c.raw[232] = 0; c.raw[233] = 255; c.raw[234] = 255;
    c.raw[235] = 0; c.raw[236] = 3; c.raw[237] = 0; c.raw[238] = 3;
    c.raw[239] = 0; c.raw[240] = 0; c.raw[241] = 5;
    c.raw[242] = 0; c.raw[243] = 0; c.raw[244] = 0; // tilt acts as star power
    c.seal();
    return c;
}

// ---------------------------------------------------------------- ExtConfig

std::string ExtConfig::devName() const {
    char buf[27]{};
    std::memcpy(buf, &raw[328], 26);
    size_t n = 0;
    while (n < 25 && buf[n]) n++;
    return std::string(buf, n);
}

bool ExtConfig::setDevName(const std::string& name) {
    std::string filtered;
    for (unsigned char ch : name) {
        if (ch >= 0x20 && ch <= 0x7E) filtered.push_back(static_cast<char>(ch));
        if (filtered.size() >= 25) break;
    }
    std::memset(&raw[328], 0, 26);
    std::memcpy(&raw[328], filtered.data(), filtered.size());
    return filtered.size() == name.size();
}

bool ExtConfig::parse(const uint8_t* data, size_t len, std::string* err) {
    if (len < kExtSize) {
        if (err) *err = "short extension page";
        return false;
    }
    std::memcpy(raw.data(), data, kExtSize);
    if (rd32(raw.data()) != 0x54584559u) {
        if (err) *err = "not a YAGCC extension page";
        return false;
    }
    if (rd32(&raw[508]) != crc32(raw.data(), 508)) {
        if (err) *err = "extension checksum mismatch";
        return false;
    }
    if (raw[4] != 1) {
        if (err) *err = "extension version not supported";
        return false;
    }
    return true;
}

void ExtConfig::seal() {
    wr32(raw.data(), 0x54584559u);
    raw[4] = 1;
    wr32(&raw[508], crc32(raw.data(), 508));
}

bool ExtConfig::valid() const {
    ExtConfig copy = *this;
    return copy.parse(raw.data(), kExtSize, nullptr);
}

ExtConfig ExtConfig::makeDefault() {
    ExtConfig e;
    e.raw.fill(0);
    wr32(e.raw.data(), 0x54584559u);
    e.raw[4] = 1;
    for (int i = 0; i < 7; i++) e.raw[8 + i] = kPinNone;
    e.raw[15] = 0xFF;
    e.raw[16] = kPinNone; e.raw[17] = kPinNone;
    e.raw[18] = 0;
    e.raw[19] = 10;
    const uint16_t cal[6] = {0, 2048, 4095, 0, 2048, 4095};
    for (int i = 0; i < 6; i++) wr16(&e.raw[20 + i * 2], cal[i]);
    for (int i = 0; i < 12 * 24; i++) e.raw[32 + i] = 0xFF;
    for (int i = 0; i < 3; i++) e.raw[320 + i] = 0;
    for (int i = 0; i < 4; i++) e.raw[323 + i] = 0;
    e.raw[327] = 0;
    e.raw[354] = 0; e.raw[355] = 0; e.raw[356] = 0; e.raw[357] = 0;
    for (int i = 0; i < 3; i++) {
        e.raw[358 + i] = kPinNone;
        e.raw[401 + i] = kPinNone;
        e.raw[404 + i] = 0;
        e.raw[407 + i] = 0;
    }
    e.raw[410] = 0;
    e.seal();
    return e;
}

// ---------------------------------------------------------------- Info / status

bool parseInfo(const uint8_t* data, size_t len, DeviceInfo& out, std::string* err) {
    out = DeviceInfo{};
    if (len < 12 || std::memcmp(data, "YACC", 4) != 0) {
        if (err) *err = "not a YAGCC controller";
        return false;
    }
    out.valid = true;
    out.major = data[4];
    out.minor = data[5];
    out.board = data[6];
    out.btSupported = (data[7] & 1) != 0;
    out.rgbSupported = (data[7] & 2) != 0;
    out.digitalPins = data[8];
    out.adcChannels = data[9];
    out.funcs = data[10];
    out.mode = data[11];
    if (len > 12) {
        out.setupSession = (data[12] & 1) != 0;
        out.xinputFallback = (data[12] & 2) != 0;
        if (len > 13 && (data[12] & 4)) out.autoHost = data[13];
    }
    return true;
}

bool parseStatus(const uint8_t* data, size_t len, StatusSnapshot& out, std::string* err) {
    out = StatusSnapshot{};
    if (len < 55) {
        if (err) *err = "short status reply";
        return false;
    }
    out.valid = true;
    out.length = len;
    out.mask = rd32(data);
    for (int i = 0; i < 3; i++) out.adc[i] = rd16(data + 4 + i * 2);
    for (int i = 0; i < kNumDigitalPins; i++) out.counts[i] = data[10 + i];
    out.flags = data[10 + kNumDigitalPins];
    const int o = 11 + kNumDigitalPins; // 34
    out.accelType = data[o];
    if (len >= static_cast<size_t>(o + 13)) {
        for (int i = 0; i < 6; i++) out.accelRaw[i] = rd16(data + o + 1 + i * 2);
    }
    if (len > static_cast<size_t>(o + 13)) out.ports = data[o + 13];
    if (len > static_cast<size_t>(o + 14)) out.accel2Type = data[o + 14];
    if (len >= static_cast<size_t>(o + 21)) {
        for (int i = 0; i < 3; i++) out.accel2Raw[i] = rd16(data + o + 15 + i * 2);
    }
    if (len >= kStatusLen) {
        out.has_ext = true;
        const uint8_t row = data[55];
        out.modeRow = row == 0xFF ? -1 : row;
        out.padButtons = rd32(data + 56) & 0x1FFFFu;
        for (int i = 0; i < 6; i++) out.axes[i] = rd16s(data + 60 + i * 2);
        out.stick[0] = rd16s(data + 72);
        out.stick[1] = rd16s(data + 74);
        out.stickOn = (data[76] & 1) != 0;
        out.dpadOn = (data[76] & 2) != 0;
        out.resetReason = data[77];
    }
    return true;
}

bool pinPressed(const StatusSnapshot& s, uint8_t pin) {
    if (!s.valid || pin >= kNumDigitalPins) return false;
    return ((s.mask >> pin) & 1u) == 0;
}

const char* accelTypeName(uint8_t type) {
    switch (type) {
        case kAccelNone: return "none";
        case kAccelLis3dh: return "LIS3DH";
        case kAccelAdxl345: return "ADXL345";
        case kAccelMpu6050: return "MPU-6050";
        case kAccelSc7a20: return "SC7A20";
        case kAccelLis3dsh: return "LIS3DSH";
        default: return "unknown";
    }
}

const char* boardName(uint8_t board) {
    switch (board) {
        case kBoardPico: return "Pico";
        case kBoardPicoW: return "Pico W";
        case kBoardPico2: return "Pico 2";
        case kBoardPico2W: return "Pico 2 W";
        case kBoardClone: return "Pico-compatible";
        case kBoardWaveshareZero: return "RP2040-Zero";
        case kBoardWaveshareOne: return "RP2040-One";
        case kBoardSparkfunProMicro: return "Pro Micro RP2040";
        case kBoardAdafruitKb2040: return "KB2040";
        default: return "Unknown board";
    }
}

const char* modeName(uint8_t mode) {
    switch (mode) {
        case kModeXInput: return "XInput";
        case kModePs3Gh: return "PS3 Guitar Hero";
        case kModeHid: return "HID Gamepad";
        case kModePs3Rb: return "PS3 Rock Band";
        case kModeKeyboard: return "Keyboard (Fortnite)";
        case kModeSwitch: return "Switch";
        case kModeWiiRb: return "Wii Rock Band";
        case kModeOgXbox: return "Original Xbox";
        case kModePs4: return "PS4 guitar";
        case kModeXbone: return "Xbox One";
        case kModeAuto: return "Auto";
        case kModePs5: return "PS5 guitar";
        case kModeX360: return "Xbox 360";
        default: return "Unknown mode";
    }
}

int tiltSourceRaw(const StatusSnapshot& s, uint8_t src) {
    if (!s.valid || src == kPinNone) return -1;
    if (src < 3) return s.adc[src];
    if (src >= 9 && src <= 11) {
        uint16_t v = s.accel2Raw[src - 9];
        return v == 0xFFFF ? -1 : static_cast<int>(v);
    }
    if (src >= 3 && src <= 8) {
        uint16_t v = s.accelRaw[src - 3];
        return v == 0xFFFF ? -1 : static_cast<int>(v);
    }
    return -1;
}

int tiltValuePercent(const StatusSnapshot& s, uint8_t src, uint8_t invert, uint16_t lo, uint16_t hi) {
    const int raw = tiltSourceRaw(s, src);
    if (raw < 0 || hi <= lo || (hi - lo) < 8) return -1;
    float v = (static_cast<float>(raw) - lo) / static_cast<float>(hi - lo);
    v = std::max(0.0f, std::min(1.0f, v));
    if (invert) v = 1.0f - v;
    return static_cast<int>(v * 100.0f + 0.5f);
}

// ---------------------------------------------------------------- UF2

bool parseUf2(const std::vector<uint8_t>& bytes, Uf2Image& out, std::string* err) {
    out = Uf2Image{};
    if (bytes.empty()) {
        if (err) *err = "UF2 is empty";
        return false;
    }
    if (bytes.size() % 512 != 0) {
        if (err) *err = "not a UF2 file";
        return false;
    }
    const size_t blocks = bytes.size() / 512;
    for (size_t i = 0; i < blocks; i++) {
        const uint8_t* b = bytes.data() + i * 512;
        if (rd32(b) != 0x0A324655u || rd32(b + 4) != 0x9E5D5157u || rd32(b + 508) != 0x0AB16F30u) {
            if (err) *err = "not a UF2 file";
            return false;
        }
        const uint32_t flags = rd32(b + 8);
        const uint32_t addr = rd32(b + 12);
        const uint32_t size = rd32(b + 16);
        const uint32_t family = rd32(b + 28);
        if (size > 476) {
            if (err) *err = "UF2 block payload too large";
            return false;
        }
        if (family == kFamilyAbsolute) {
            out.skippedAbsolute = true; // RP2350-E10 absolute marker block: skip
            continue;
        }
        if (flags & 0x2000u) {
            if (out.family == 0) out.family = family;
            else if (out.family != family) {
                if (err) *err = "UF2 mixes chip families";
                return false;
            }
        } else if (out.family == 0) {
            out.family = family;
        }
        Uf2Block blk;
        blk.addr = addr;
        blk.size = static_cast<uint16_t>(size);
        std::memcpy(blk.data.data(), b + 32, size);
        out.blocks.push_back(blk);
        out.payloadBytes += size;
    }
    if (out.blocks.empty()) {
        if (err) *err = "UF2 has no data blocks";
        return false;
    }
    if (out.family == 0) {
        if (err) *err = "UF2 has no chip family";
        return false;
    }
    return true;
}

bool uf2MatchesChip(const Uf2Image& img, bool rp2350) {
    if (rp2350) {
        return img.family == kFamilyRp2350ArmS || img.family == kFamilyRp2350ArmNs ||
               img.family == kFamilyRp2350RiscV;
    }
    return img.family == kFamilyRp2040;
}

// ---------------------------------------------------------------- PinDetector

PinDetector::PinDetector(int windowMs, int minPresses)
    : windowMs_(windowMs), minPresses_(minPresses) {}

void PinDetector::reset() { hist_.clear(); }

PinDetector::Outcome PinDetector::feed(uint32_t t_ms, const uint8_t counts[kNumDigitalPins]) {
    Sample cur;
    cur.t = t_ms;
    std::memcpy(cur.counts.data(), counts, kNumDigitalPins);
    hist_.push_back(cur);
    while (hist_.size() > 2 && t_ms - hist_[1].t >= static_cast<uint32_t>(windowMs_)) {
        hist_.erase(hist_.begin());
    }
    const Sample& base = hist_.front();
    struct Hit { int p; int d; };
    std::vector<Hit> hits;
    for (int p = 0; p < kNumDigitalPins; p++) {
        const int d = (static_cast<int>(cur.counts[p]) - static_cast<int>(base.counts[p]) + 256) & 0xFF;
        if (d >= minPresses_) hits.push_back({p, d});
    }
    Outcome out;
    if (hits.empty()) return out;
    std::vector<Hit> free;
    for (const auto& h : hits) {
        if (!exclude_.count(h.p)) free.push_back(h);
    }
    if (free.empty()) {
        out.kind = Result::Used;
        for (const auto& h : hits) out.pins.push_back(h.p);
        hist_.assign(1, cur);
        return out;
    }
    if (free.size() > 1) {
        out.kind = Result::Ambiguous;
        for (const auto& h : free) out.pins.push_back(h.p);
        hist_.assign(1, cur);
        return out;
    }
    out.kind = Result::Pin;
    out.pin = free[0].p;
    hist_.assign(1, cur);
    return out;
}

} // namespace ff
