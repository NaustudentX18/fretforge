// FretForge - YAGCC wire protocol codecs, UF2 parser, pin/tilt helpers.
// Pure C++17, no LVGL/USB dependencies; host-testable.
#pragma once

#include <array>
#include <cstdint>
#include <set>
#include <string>
#include <vector>

namespace ff {

constexpr int kNumDigitalPins = 23;
constexpr int kNumFuncs = 9;
constexpr int kNumFrets = 5;
constexpr int kNumAdc = 3;
constexpr uint8_t kPinNone = 0xFF;
constexpr size_t kCfgSize = 256;      // YAGCC config v7
constexpr size_t kExtSize = 512;      // YAGCC ext config v1
constexpr size_t kStatusLen = 96;     // extended status (firmware 0.42+)

// Logical functions (YAGCC config.h)
enum Func : int {
    kGreen = 0, kRed, kYellow, kBlue, kOrange,
    kStrumUp, kStrumDown, kStar, kPlus, kNumFunctions
};

// USB output modes (YAGCC)
enum UsbMode : int {
    kModeXInput = 0,
    kModePs3Gh = 1,
    kModeHid = 2,
    kModePs3Rb = 3,
    kModeKeyboard = 4,
    kModeSwitch = 5,
    kModeWiiRb = 6,
    kModeOgXbox = 7,
    kModePs4 = 8,
    kModeXbone = 9,
    kModeAuto = 10,
    kModePs5 = 11,
    kModeX360 = 12,
    kNumModes = 13
};

// Board ids reported by YAGCC INFO
enum YagccBoard : int {
    kBoardPico = 0, kBoardPicoW = 1, kBoardPico2 = 2, kBoardPico2W = 3,
    kBoardClone = 4, kBoardWaveshareZero = 5, kBoardWaveshareOne = 6,
    kBoardSparkfunProMicro = 7, kBoardAdafruitKb2040 = 8, kBoardUnknown = 255
};

// Accelerometer type ids in STATUS
enum AccelType : int {
    kAccelNone = 0, kAccelLis3dh = 1, kAccelAdxl345 = 2, kAccelMpu6050 = 3,
    kAccelSc7a20 = 4, kAccelLis3dsh = 5
};

// Vendor requests (YAGCC vreq_ids.h)
enum VendorRequest : uint8_t {
    kVreqInfo = 0x30,
    kVreqStatus = 0x31,
    kVreqGetCfg = 0x32,
    kVreqSetCfg = 0x33,
    kVreqSave = 0x34,
    kVreqDefaults = 0x35,
    kVreqReboot = 0x36,
    kVreqSetMode = 0x37,
    kVreqLedTest = 0x38,
    kVreqBtLog = 0x39,
    kVreqRumble = 0x3B,
    kVreqLedPreview = 0x3C,
    kVreqGetExt = 0x3D,
    kVreqSetExt = 0x3E,
};

// Tilt function values for tilt_func bytes: 0 = star power, n = FUNCS[n-1]
enum TiltFuncValue : int {
    kTiltFuncStar = 0,
    kTiltFuncGreen = 1, kTiltFuncRed = 2, kTiltFuncYellow = 3,
    kTiltFuncBlue = 4, kTiltFuncOrange = 5, kTiltFuncStrumUp = 6,
    kTiltFuncStrumDown = 7, kTiltFuncPlus = 9
};

// ATILT sources (ext/atilt src byte)
enum TiltSource : int {
    kSrcAdc0 = 0, kSrcAdc1 = 1, kSrcAdc2 = 2,
    kSrcAccelX = 3, kSrcAccelY = 4, kSrcAccelZ = 5,
    kSrcLisAdc1 = 6, kSrcLisAdc2 = 7, kSrcLisAdc3 = 8,
    kSrcAccel2X = 9, kSrcAccel2Y = 10, kSrcAccel2Z = 11
};

uint16_t rd16(const uint8_t* p);
uint32_t rd32(const uint8_t* p);
int16_t rd16s(const uint8_t* p);
void wr16(uint8_t* p, uint16_t v);
void wr32(uint8_t* p, uint32_t v);
void wr16s(uint8_t* p, int16_t v);
uint32_t crc32(const uint8_t* data, size_t len);

// ---------------------------------------------------------------- main config
struct MainConfig {
    std::array<uint8_t, kCfgSize> raw{};
    uint16_t wire_size = kCfgSize;

    bool parse(const uint8_t* data, size_t len, std::string* err = nullptr);
    void seal();
    bool valid() const;

    uint8_t version() const { return raw[4]; }
    uint8_t pin(int f) const { return f >= 0 && f < kNumFunctions ? raw[5 + f] : kPinNone; }
    void setPin(int f, uint8_t p) { if (f >= 0 && f < kNumFunctions) raw[5 + f] = p; }

    uint8_t whammyCh() const { return raw[14]; }
    void setWhammyCh(uint8_t v) { raw[14] = v; }
    bool whammyInvert() const { return raw[15] != 0; }
    void setWhammyInvert(bool v) { raw[15] = v ? 1 : 0; }
    uint16_t whammyMin() const { return rd16(&raw[16]); }
    uint16_t whammyMax() const { return rd16(&raw[18]); }
    void setWhammyCal(uint16_t lo, uint16_t hi, bool invert) {
        wr16(&raw[16], lo); wr16(&raw[18], hi); raw[15] = invert ? 1 : 0;
    }
    uint8_t tiltPin() const { return raw[20]; }
    void setTiltPin(uint8_t p) { raw[20] = p; }

    bool flag(uint8_t bit) const { return (raw[21] & (1u << bit)) != 0; }
    void setFlag(uint8_t bit, bool on) {
        if (on) raw[21] |= static_cast<uint8_t>(1u << bit);
        else raw[21] &= static_cast<uint8_t>(~(1u << bit));
    }
    bool btEnabled() const { return flag(0); }
    bool tiltEnabled() const { return flag(1); }
    void setTiltEnabled(bool v) { setFlag(1, v); }
    bool combinedStrum() const { return flag(2); }
    void setCombinedStrum(bool v) { setFlag(2, v); }
    bool rgbEnabled() const { return flag(3); }
    void setRgbEnabled(bool v) { setFlag(3, v); }
    bool rgbBootFlash() const { return flag(4); }
    bool starDpadLeft() const { return flag(5); }
    void setStarDpadLeft(bool v) { setFlag(5, v); }
    bool rgbStarPower() const { return flag(6); }
    bool btDebugLog() const { return flag(7); }

    uint8_t usbMode() const { return raw[22]; }
    void setUsbMode(uint8_t m) { raw[22] = m; }
    uint8_t debounceMode() const { return raw[23]; }
    void setDebounceMode(uint8_t m) { raw[23] = m; }
    uint16_t debounce100us() const { return rd16(&raw[24]); }
    void setDebounce100us(uint16_t v) { wr16(&raw[24], v); }
    uint8_t whammySmooth() const { return raw[26]; }
    void setWhammySmooth(uint8_t v) { raw[26] = v; }
    uint8_t whammyDeadzone() const { return raw[27]; }
    void setWhammyDeadzone(uint8_t v) { raw[27] = v; }
    uint8_t bootMode(int fret) const { return fret >= 0 && fret < kNumFrets ? raw[28 + fret] : 0; }
    void setBootMode(int fret, uint8_t m) { if (fret >= 0 && fret < kNumFrets) raw[28 + fret] = m; }

    uint8_t rgbPin() const { return raw[33]; }
    void setRgbPin(uint8_t p) { raw[33] = p; }
    uint8_t rgbBrightness() const { return raw[34]; }
    void setRgbBrightness(uint8_t v) { raw[34] = v; }
    uint8_t rgbEffect() const { return raw[35]; }
    void setRgbEffect(uint8_t v) { raw[35] = v; }
    uint8_t rgbSpeed() const { return raw[36]; }
    void setRgbSpeed(uint8_t v) { raw[36] = v; }
    uint8_t ledMap(int i) const { return i >= 0 && i < kNumFrets ? raw[37 + i] : kPinNone; }
    void setLedMap(int i, uint8_t p) { if (i >= 0 && i < kNumFrets) raw[37 + i] = p; }
    uint8_t fretColorComp(int fret, int ch) const { return (fret >= 0 && fret < kNumFrets && ch >= 0 && ch < 3) ? raw[42 + fret * 3 + ch] : 0; }
    void setFretColorAll(int fret, uint8_t r, uint8_t g, uint8_t b) {
        if (fret < 0 || fret >= kNumFrets) return;
        raw[42 + fret * 3] = r; raw[43 + fret * 3] = g; raw[44 + fret * 3] = b;
        raw[172 + fret * 3] = r; raw[173 + fret * 3] = g; raw[174 + fret * 3] = b;
        raw[187 + fret * 3] = r; raw[188 + fret * 3] = g; raw[189 + fret * 3] = b;
    }
    uint8_t ledOrder() const { return raw[60]; }
    void setLedOrder(uint8_t v) { raw[60] = v; }
    uint8_t xinputOpts() const { return raw[113]; }
    void setXinputOpts(uint8_t v) { raw[113] = v; }
    void setHostPin(uint8_t p) { raw[73] = p; }
    void setNoFretLeds(uint8_t v) { raw[74] = v; }
    void setStarColor(uint8_t r, uint8_t g, uint8_t b) { raw[232] = r; raw[233] = g; raw[234] = b; }
    uint8_t starColor(int ch) const { return ch >= 0 && ch < 3 ? raw[232 + ch] : 0; }
    void setStarAnim(uint8_t v) { raw[235] = v; }
    uint8_t starAnim() const { return raw[235]; }
    void setStarZones(uint8_t v) { raw[236] = v; }
    uint8_t starZones() const { return raw[236]; }
    void setStarSpeed(uint8_t v) { raw[241] = v; }
    uint8_t starSpeed() const { return raw[241]; }
    void setWhammyFx(uint8_t v) { raw[237] = v; }
    uint8_t whammyFx() const { return raw[237]; }
    void setWhammyZones(uint8_t v) { raw[238] = v; }
    uint8_t whammyZones() const { return raw[238]; }
    void setLedFlags(uint8_t v) { raw[239] = v; }
    uint8_t ledFlags() const { return raw[239]; }
    void setSleepMin(uint8_t v) { raw[240] = v; }
    void setRgbStarPower(bool v) { setFlag(6, v); }
    void setRgbBootFlash(bool v) { setFlag(4, v); }
    void setBtDebugLog(bool v) { setFlag(7, v); }
    uint8_t zoneIdle(int z) const { return (z == 0 || z == 1) ? raw[156 + z * 8] : 0; }
    uint8_t zoneLevel(int z) const { return (z == 0 || z == 1) ? raw[157 + z * 8] : 0; }
    uint8_t zonePress(int z) const { return (z == 0 || z == 1) ? raw[158 + z * 8] : 0; }
    uint8_t zoneSpeed(int z) const { return (z == 0 || z == 1) ? raw[159 + z * 8] : 0; }
    uint8_t zoneFade(int z) const { return (z == 0 || z == 1) ? raw[160 + z * 8] : 0; }
    uint8_t zoneFlags(int z) const { return (z == 0 || z == 1) ? raw[161 + z * 8] : 0; }
    void setZoneIdle(int z, uint8_t v) { if (z == 0 || z == 1) raw[156 + z * 8] = v; }
    void setZoneLevel(int z, uint8_t v) { if (z == 0 || z == 1) raw[157 + z * 8] = v; }
    void setZonePress(int z, uint8_t v) { if (z == 0 || z == 1) raw[158 + z * 8] = v; }
    void setZoneSpeed(int z, uint8_t v) { if (z == 0 || z == 1) raw[159 + z * 8] = v; }
    void setZoneFade(int z, uint8_t v) { if (z == 0 || z == 1) raw[160 + z * 8] = v; }
    void setZoneFlags(int z, uint8_t v) { if (z == 0 || z == 1) raw[161 + z * 8] = v; }
    uint8_t xinputType() const { return raw[58]; }
    void setXinputType(uint8_t v) { raw[58] = v; }
    uint8_t ledType() const { return raw[59]; }
    uint8_t ledClkPin() const { return raw[61]; }
    void setLedType(uint8_t v) { raw[59] = v; }
    void setLedClkPin(uint8_t p) { raw[61] = p; }
    uint8_t key(int i) const { return i >= 0 && i < 11 ? raw[62 + i] : 0; }
    void setKey(int i, uint8_t v) { if (i >= 0 && i < 11) raw[62 + i] = v; }
    uint8_t hostPin() const { return raw[73]; }
    uint8_t noFretLeds() const { return raw[74]; }
    uint8_t strumLeds() const { return raw[75]; }
    void setStrumLeds(uint8_t n) { raw[75] = n; }
    uint8_t fretLeds() const { return raw[124] == 2 ? 2 : 1; }
    void setFretLeds(uint8_t n) { raw[124] = n == 2 ? 2 : 1; }
    bool tiltInvert() const { return raw[130] == 1; }
    void setTiltInvert(bool v) { raw[130] = v ? 1 : 0; }
    bool hasWhammy() const { return whammyCh() != kPinNone; }
    bool hasLeds() const { return rgbEnabled() && rgbPin() != kPinNone; }

    struct TiltSensor { uint8_t src = kPinNone, target = 0, invert = 0, threshold = 50; uint16_t min = 0, max = 4095; };
    TiltSensor tiltSensor(int i) const {
        TiltSensor s;
        if (i < 0 || i > 1) return s;
        const int o = 92 + i * 8;
        s.src = raw[o]; s.target = raw[o + 1]; s.invert = raw[o + 2]; s.threshold = raw[o + 3];
        s.min = rd16(&raw[o + 4]); s.max = rd16(&raw[o + 6]);
        return s;
    }
    void setTiltSensor(int i, const TiltSensor& s) {
        if (i < 0 || i > 1) return;
        const int o = 92 + i * 8;
        raw[o] = s.src; raw[o + 1] = s.target; raw[o + 2] = s.invert ? 1 : 0;
        raw[o + 3] = s.threshold;
        wr16(&raw[o + 4], s.min); wr16(&raw[o + 6], s.max);
    }
    uint8_t accelSda() const { return raw[108]; }
    uint8_t accelScl() const { return raw[109]; }
    void setAccelPins(uint8_t sda, uint8_t scl) { raw[108] = sda; raw[109] = scl; }
    uint8_t accelGate() const { return raw[110]; }
    void setAccelGate(uint8_t v) { raw[110] = v; }
    uint8_t accelMedian() const { return raw[111]; }
    void setAccelMedian(uint8_t v) { raw[111] = v; }
    uint8_t accelLowpass() const { return raw[112]; }
    void setAccelLowpass(uint8_t v) { raw[112] = v; }
    uint8_t rumblePin() const { return raw[114]; }
    uint8_t rumbleFlags() const { return raw[115]; }
    uint8_t rumbleStrength() const { return raw[116]; }
    uint8_t tiltFunc(int i) const { return i >= 0 && i < 3 ? raw[242 + i] : 0; }
    void setTiltFunc(int i, uint8_t v) { if (i >= 0 && i < 3) raw[242 + i] = v; }
    uint8_t sleepMin() const { return raw[240]; }

    void setTiltSensorDefault(int i, uint8_t src, uint8_t target, bool invert, uint8_t threshold,
                              uint16_t lo, uint16_t hi);
    static MainConfig makeDefault();
};

// ---------------------------------------------------------------- ext config
struct ExtConfig {
    std::array<uint8_t, kExtSize> raw{};

    bool parse(const uint8_t* data, size_t len, std::string* err = nullptr);
    void seal();
    bool valid() const;

    uint8_t pinExt(int i) const { return i >= 0 && i < 7 ? raw[8 + i] : kPinNone; }
    void setPinExt(int i, uint8_t p) { if (i >= 0 && i < 7) raw[8 + i] = p; }
    uint8_t stickXCh() const { return raw[16]; }
    uint8_t stickYCh() const { return raw[17]; }
    void setStickXCh(uint8_t v) { raw[16] = v; }
    void setStickYCh(uint8_t v) { raw[17] = v; }
    uint8_t stickFlags() const { return raw[18] & 7; }
    void setStickFlags(uint8_t v) { raw[18] = v & 7; }
    uint8_t deadzone() const { return raw[19]; }
    void setDeadzone(uint8_t v) { raw[19] = v; }
    int8_t curve(int i) const { return i >= 0 && i < 3 ? static_cast<int8_t>(raw[320 + i]) : 0; }
    void setCurve(int i, int8_t v) { if (i >= 0 && i < 3) raw[320 + i] = static_cast<uint8_t>(v); }
    uint8_t range(int i) const { return i >= 0 && i < 4 ? raw[323 + i] : 0; }
    void setRange(int i, uint8_t v) { if (i >= 0 && i < 4) raw[323 + i] = v; }
    uint8_t btSleep() const { return raw[327]; }
    void setBtSleep(uint8_t v) { raw[327] = v; }
    std::string devName() const;
    bool setDevName(const std::string& name); // filters printable, max 25; empty = default
    uint8_t tiltSwType() const { return raw[354] == 1 ? 1 : 0; }
    void setTiltSwType(uint8_t v) { raw[354] = v == 1 ? 1 : 0; }
    uint8_t tiltSwFilter() const { return raw[355]; }
    void setTiltSwFilter(uint8_t v) { raw[355] = v; }
    uint8_t strumGuard() const { return raw[356]; }
    void setStrumGuard(uint8_t v) { raw[356] = v; }
    uint8_t ledFlags() const { return raw[357]; }
    void setLedFlags(uint8_t v) { raw[357] = v; }

    static ExtConfig makeDefault();
};

// ---------------------------------------------------------------- info/status
struct DeviceInfo {
    bool valid = false;
    uint8_t major = 0, minor = 0, board = 0;
    bool btSupported = false, rgbSupported = false;
    uint8_t digitalPins = 0, adcChannels = 0, funcs = 0;
    uint8_t mode = 0;
    bool setupSession = false, xinputFallback = false;
    uint8_t autoHost = 0;
};
bool parseInfo(const uint8_t* data, size_t len, DeviceInfo& out, std::string* err = nullptr);

struct StatusSnapshot {
    bool valid = false;
    size_t length = 0;
    uint32_t mask = 0;
    uint16_t adc[3] = {0, 0, 0};
    uint8_t counts[kNumDigitalPins] = {};
    uint8_t flags = 0;
    uint8_t accelType = 0;
    uint16_t accelRaw[6] = {0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF};
    uint8_t ports = 0;
    uint8_t accel2Type = 0;
    uint16_t accel2Raw[3] = {0xFFFF, 0xFFFF, 0xFFFF};
    // extended (>= 96 bytes)
    bool has_ext = false;
    int modeRow = -1;
    uint32_t padButtons = 0;
    int16_t axes[6] = {};
    int16_t stick[2] = {};
    bool stickOn = false;
    bool dpadOn = false;
    uint8_t resetReason = 0;
    bool saveOk() const { return (flags & 0x04) != 0; }
    bool savePending() const { return (flags & 0x08) != 0; }
};
bool parseStatus(const uint8_t* data, size_t len, StatusSnapshot& out, std::string* err = nullptr);
bool pinPressed(const StatusSnapshot& s, uint8_t pin);
const char* accelTypeName(uint8_t type);
const char* boardName(uint8_t board);
const char* modeName(uint8_t mode);
int tiltSourceRaw(const StatusSnapshot& s, uint8_t src); // -1 when absent
int tiltValuePercent(const StatusSnapshot& s, uint8_t src, uint8_t invert, uint16_t lo, uint16_t hi);

// ---------------------------------------------------------------- UF2
struct Uf2Block {
    uint32_t addr = 0;
    uint16_t size = 0;
    std::array<uint8_t, 476> data{};
};
struct Uf2Image {
    uint32_t family = 0;
    std::vector<Uf2Block> blocks;
    size_t payloadBytes = 0;
    bool skippedAbsolute = false;
};
constexpr uint32_t kFamilyRp2040 = 0xE48BFF56u;
constexpr uint32_t kFamilyAbsolute = 0xE48BFF57u;
constexpr uint32_t kFamilyRp2350ArmS = 0xE48BFF59u;
constexpr uint32_t kFamilyRp2350RiscV = 0xE48BFF5Au;
constexpr uint32_t kFamilyRp2350ArmNs = 0xE48BFF5Bu;
bool parseUf2(const std::vector<uint8_t>& bytes, Uf2Image& out, std::string* err = nullptr);
bool uf2MatchesChip(const Uf2Image& img, bool rp2350);

// ---------------------------------------------------------------- PinDetector
class PinDetector {
public:
    enum class Result { None, Pin, Used, Ambiguous };
    struct Outcome {
        Result kind = Result::None;
        int pin = -1;
        std::vector<int> pins;
    };
    explicit PinDetector(int windowMs = 1000, int minPresses = 2);
    void reset();
    void setExclude(const std::set<int>& exclude) { exclude_ = exclude; }
    Outcome feed(uint32_t t_ms, const uint8_t counts[kNumDigitalPins]);
private:
    struct Sample { uint32_t t; std::array<uint8_t, kNumDigitalPins> counts; };
    int windowMs_;
    int minPresses_;
    std::set<int> exclude_;
    std::vector<Sample> hist_;
};

} // namespace ff
