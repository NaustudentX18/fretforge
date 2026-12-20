#include "device_service.h"

#include "picoboot.h"
#include "storage.h"
#include "usb.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <memory>

namespace ff {
namespace {

bool readFile(const std::string& path, std::vector<uint8_t>& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f.good()) {
        err = "firmware file not found: " + path;
        return false;
    }
    out.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    if (out.empty()) {
        err = "firmware file is empty";
        return false;
    }
    return true;
}

// Fill a convincing demo status for Forest's DIY build.
void fillMockStatus(StatusSnapshot& s, const MainConfig& cfg, int pressedMask, bool tilted) {
    s = StatusSnapshot{};
    s.valid = true;
    s.length = kStatusLen;
    uint32_t mask = 0xFFFFFFFFu;
    for (int f = 0; f < kNumFunctions; f++) {
        const uint8_t pin = cfg.pin(f);
        if (pin < kNumDigitalPins && (pressedMask & (1 << f))) mask &= ~(1u << pin);
    }
    s.mask = mask;
    s.adc[0] = 2048; s.adc[1] = 2048; s.adc[2] = 2048;
    for (int i = 0; i < kNumDigitalPins; i++) s.counts[i] = 0;
    for (int f = 0; f < kNumFunctions; f++) {
        if (pressedMask & (1 << f)) {
            uint8_t p = cfg.pin(f);
            if (p < kNumDigitalPins) s.counts[p] = 1;
        }
    }
    s.flags = 0x04; // save ok
    s.accelType = kAccelAdxl345;
    s.accelRaw[0] = 2048;
    s.accelRaw[1] = static_cast<uint16_t>(tilted ? 3200 : 2048);
    s.accelRaw[2] = 1024;
    s.accelRaw[3] = 0xFFFF; s.accelRaw[4] = 0xFFFF; s.accelRaw[5] = 0xFFFF;
    s.accel2Type = kAccelNone;
    for (int i = 0; i < 3; i++) s.accel2Raw[i] = 0xFFFF;
    s.has_ext = true;
    s.modeRow = 0;
    s.padButtons = 0;
    s.stickOn = false;
    s.dpadOn = false;
}

MainConfig makeHardwareDemoMain() {
    MainConfig c = MainConfig::makeDefault();
    // Example pins for the confirmed DIY build (GP6..GP14; GP0/GP1 reserved for ADXL345 I2C).
    const uint8_t pins[kNumFunctions] = {6, 7, 8, 9, 10, 11, 12, 13, 14};
    for (int f = 0; f < kNumFunctions; f++) c.setPin(f, pins[f]);
    c.setWhammyCh(kPinNone);
    c.setTiltPin(kPinNone);
    c.setAccelPins(0, 1); // I2C0 SDA=GP0, SCL=GP1
    c.setTiltSensorDefault(0, kSrcAccelY, 1 /* press */, false, 35, 1900, 3100);
    c.setTiltFunc(0, kTiltFuncStar);
    c.setTiltFunc(1, kTiltFuncStar);
    c.setUsbMode(kModeXInput);
    c.setRgbEnabled(false);
    c.setStrumLeds(0);
    c.setTiltEnabled(false);
    c.seal();
    return c;
}

ExtConfig makeHardwareDemoExt() {
    ExtConfig e = ExtConfig::makeDefault();
    e.setDevName("Polybar DIY");
    e.seal();
    return e;
}

} // namespace

DeviceService::DeviceService() = default;

DeviceService::~DeviceService() { stop(); }

void DeviceService::start(bool forceDemo, const std::string& demoState) {
    if (running_.load()) return;
    forceDemo_ = forceDemo;
    demoState_ = demoState;
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snap_ = DeviceSnapshot{};
        snap_.demo = forceDemo;
        pendingApply_ = PendingApply{};
        pendingFlash_ = PendingFlash{};
        pendingDefaults_ = false;
        pendingRescan_ = false;
        pendingReboot_ = false;
        pendingRebootBootsel_ = false;
    }
    running_.store(true);
    worker_ = std::thread(&DeviceService::run, this);
}

void DeviceService::stop() {
    if (!running_.exchange(false)) return;
    if (worker_.joinable()) worker_.join();
    usbShutdown();
}

void DeviceService::enableMock() {
    if (forceDemo_ && running_.load() && demoState_ == "ready") return;
    stop();
    start(true, "ready");
}

DeviceSnapshot DeviceService::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return snap_;
}

void DeviceService::publishMessage(const std::string& msg) {
    std::lock_guard<std::mutex> lock(mutex_);
    snap_.message = msg;
}

void DeviceService::setState(DeviceState st, const std::string& msg) {
    std::lock_guard<std::mutex> lock(mutex_);
    snap_.state = st;
    if (!msg.empty()) snap_.message = msg;
}

void DeviceService::requestFlash(const std::string& firmwarePath, bool rp2350) {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingFlash_.has = true;
    pendingFlash_.path = firmwarePath;
    pendingFlash_.rp2350 = rp2350;
}

void DeviceService::applyConfig(const MainConfig& cfg, const ExtConfig& ext, bool save) {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingApply_.has = true;
    pendingApply_.save = save;
    pendingApply_.main = cfg;
    pendingApply_.ext = ext;
}

void DeviceService::requestDefaults() {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingDefaults_ = true;
}

void DeviceService::requestReboot(bool bootsel) {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingReboot_ = true;
    pendingRebootBootsel_ = bootsel;
}

void DeviceService::requestDisconnectScan() {
    std::lock_guard<std::mutex> lock(mutex_);
    pendingRescan_ = true;
    snap_.message.clear();
}

void DeviceService::demoSetPressed(const std::vector<std::string>& names) {
    int mask = 0;
    for (const auto& n : names) {
        if (n == "green" || n == "G") mask |= 1 << kGreen;
        else if (n == "red" || n == "R") mask |= 1 << kRed;
        else if (n == "yellow" || n == "Y") mask |= 1 << kYellow;
        else if (n == "blue" || n == "B") mask |= 1 << kBlue;
        else if (n == "orange" || n == "O") mask |= 1 << kOrange;
        else if (n == "strumup") mask |= 1 << kStrumUp;
        else if (n == "strumdown") mask |= 1 << kStrumDown;
        else if (n == "star") mask |= 1 << kStar;
        else if (n == "plus") mask |= 1 << kPlus;
    }
    std::lock_guard<std::mutex> lock(mutex_);
    demoPressedMask_ = mask;
}

void DeviceService::demoSetTilted(bool tilted) {
    std::lock_guard<std::mutex> lock(mutex_);
    demoTilted_ = tilted;
}

void DeviceService::enterReadyDemo() {
    MainConfig cfg = makeHardwareDemoMain();
    ExtConfig ext = makeHardwareDemoExt();
    DeviceInfo info;
    info.valid = true;
    info.major = 0; info.minor = 58; info.board = kBoardPico2;
    info.rgbSupported = true; info.btSupported = false;
    info.digitalPins = 23; info.adcChannels = 3; info.funcs = 9;
    info.mode = cfg.usbMode();
    StatusSnapshot st;
    fillMockStatus(st, cfg, demoPressedMask_, demoTilted_);
    std::lock_guard<std::mutex> lock(mutex_);
    snap_.info = info;
    snap_.main_cfg = cfg;
    snap_.ext_cfg = ext;
    snap_.has_config = true;
    snap_.status = st;
    snap_.config_seq++;
    snap_.state = DeviceState::Ready;
    snap_.flash.active = false;
    snap_.message.clear();
}

void DeviceService::run() {
    if (forceDemo_) runDemoLoop();
    else runRealLoop();
}

void DeviceService::runDemoLoop() {
    {
        std::lock_guard<std::mutex> lock(mutex_);
        snap_.demo = true;
        if (demoState_ == "bootrom") {
            snap_.state = DeviceState::BootromDetected;
            snap_.bootrom_rp2350 = true;
            snap_.vid = 0x2e8a; snap_.pid = 0x000f;
            snap_.message = "Pico 2 detected in BOOTSEL";
        } else if (demoState_ == "disconnected") {
            snap_.state = DeviceState::Disconnected;
        } else if (demoState_ == "unsupported") {
            snap_.state = DeviceState::UnsupportedOfficial;
            snap_.vid = 0x2e8a; snap_.pid = 0x1178;
        } else {
            snap_.state = DeviceState::Disconnected;
        }
    }
    if (demoState_ == "ready" || demoState_.empty()) enterReadyDemo();

    auto lastStatus = std::chrono::steady_clock::now();
    const auto demoLoopStart = std::chrono::steady_clock::now();
    long long tiltAfterMs = 0;
    if (const char* env = std::getenv("FRETFORGE_DEMO_TILT_AFTER_MS"); env && *env) tiltAfterMs = std::atoll(env);
    bool tiltAfterApplied = false;
    while (running_.load()) {
        PendingFlash flash;
        PendingApply apply;
        bool doDefaults = false, doReboot = false, bootsel = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (pendingFlash_.has) { flash = pendingFlash_; pendingFlash_.has = false; }
            if (pendingApply_.has) { apply = pendingApply_; pendingApply_.has = false; }
            if (pendingDefaults_) { doDefaults = true; pendingDefaults_ = false; }
            if (pendingReboot_) { doReboot = true; bootsel = pendingRebootBootsel_; pendingReboot_ = false; }
        }
        if (flash.has) {
            std::vector<uint8_t> bytes;
            std::string err;
            if (!readFile(flash.path, bytes, err)) {
                publishMessage(err);
            } else {
                Uf2Image img;
                if (!parseUf2(bytes, img, &err) || !uf2MatchesChip(img, flash.rp2350)) {
                    publishMessage(err.empty() ? "UF2 family does not match the Pico" : err);
                } else {
                    {
                        std::lock_guard<std::mutex> lock(mutex_);
                        snap_.state = DeviceState::Flashing;
                        snap_.flash.active = true;
                        snap_.flash.stage = 0;
                        snap_.flash.percent = 0;
                        snap_.message.clear();
                    }
                    demoFlashStart_ = std::chrono::steady_clock::now();
                    // loop stage progression while running
                    for (int step = 0; step <= 100 && running_.load(); step++) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(14));
                        std::lock_guard<std::mutex> lock(mutex_);
                        int total = step;
                        snap_.flash.stage = total < 15 ? kStageErase : total < 80 ? kStageWrite : total < 97 ? kStageVerify : kStageReboot;
                        snap_.flash.percent = total;
                    }
                    {
                        std::lock_guard<std::mutex> lock(mutex_);
                        snap_.flash.active = false;
                        snap_.state = DeviceState::Rebooting;
                        snap_.message = "Firmware flashed - restarting";
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(500));
                    enterReadyDemo();
                    {
                        std::lock_guard<std::mutex> lock(mutex_);
                        snap_.message = "Firmware flashed";
                    }
                }
            }
        }
        if (apply.has) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                snap_.main_cfg = apply.main;
                snap_.ext_cfg = apply.ext;
                snap_.has_config = true;
                snap_.info.mode = apply.main.usbMode();
                if (snap_.state == DeviceState::Ready) {
                    fillMockStatus(snap_.status, apply.main, demoPressedMask_, demoTilted_);
                }
                snap_.saving = apply.save;
                snap_.message = apply.save ? "Saved" : "";
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(25));
            std::lock_guard<std::mutex> lock(mutex_);
            snap_.saving = false;
            snap_.status_serial++;
        }
        if (doDefaults) {
            MainConfig c = MainConfig::makeDefault();
            ExtConfig e = ExtConfig::makeDefault();
            std::lock_guard<std::mutex> lock(mutex_);
            snap_.main_cfg = c;
            snap_.ext_cfg = e;
            snap_.has_config = true;
            snap_.config_seq++;
            if (snap_.info.valid) snap_.info.mode = c.usbMode();
            fillMockStatus(snap_.status, c, demoPressedMask_, demoTilted_);
            snap_.message = "Defaults restored";
        }
        if (doReboot) {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                snap_.state = DeviceState::Rebooting;
                snap_.message = bootsel ? "Rebooting to BOOTSEL" : "Rebooting guitar";
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(350));
            if (bootsel) {
                std::lock_guard<std::mutex> lock(mutex_);
                snap_.state = DeviceState::BootromDetected;
                snap_.bootrom_rp2350 = true;
                snap_.vid = 0x2e8a; snap_.pid = 0x000f;
                snap_.message = "Pico 2 in BOOTSEL";
            } else {
                std::lock_guard<std::mutex> lock(mutex_);
                snap_.state = DeviceState::Ready;
                if (snap_.info.valid) snap_.info.mode = snap_.main_cfg.usbMode();
                snap_.message = "Rebooted";
                snap_.config_seq++;
            }
        }
        if (tiltAfterMs > 0 && !tiltAfterApplied &&
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - demoLoopStart)
                    .count() >= tiltAfterMs) {
            tiltAfterApplied = true;
            std::lock_guard<std::mutex> lock(mutex_);
            demoTilted_ = true;
        }
        if (std::chrono::steady_clock::now() - lastStatus > std::chrono::milliseconds(40)) {
            lastStatus = std::chrono::steady_clock::now();
            std::lock_guard<std::mutex> lock(mutex_);
            if (snap_.state == DeviceState::Ready && snap_.has_config) {
                fillMockStatus(snap_.status, snap_.main_cfg, demoPressedMask_, demoTilted_);
                snap_.status_serial++;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(8));
    }
}

void DeviceService::runRealLoop() {
    std::string usbErr;
    const bool usbOk = usbInit(usbErr);
    if (!usbOk) {
        std::lock_guard<std::mutex> lock(mutex_);
        snap_.state = DeviceState::Disconnected;
        snap_.message = usbErr;
    }
    std::unique_ptr<UsbHandle> handle;
    bool isBootrom = false;
    bool bootromRp2350 = false;
    auto lastScan = std::chrono::steady_clock::time_point{};
    auto lastStatus = std::chrono::steady_clock::time_point{};
    int pollFailures = 0;
    auto closeHandle = [&]() {
        handle.reset();
        isBootrom = false;
    };

    while (running_.load()) {
        const auto now = std::chrono::steady_clock::now();

        // 1) handle pending commands
        PendingFlash flash;
        PendingApply apply;
        bool doDefaults = false, doReboot = false, bootsel = false, doRescan = false;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (pendingFlash_.has) { flash = pendingFlash_; pendingFlash_.has = false; }
            if (pendingApply_.has) { apply = pendingApply_; pendingApply_.has = false; }
            if (pendingDefaults_) { doDefaults = true; pendingDefaults_ = false; }
            if (pendingReboot_) { doReboot = true; bootsel = pendingRebootBootsel_; pendingReboot_ = false; }
            if (pendingRescan_) { doRescan = true; pendingRescan_ = false; }
        }
        if (doRescan) {
            closeHandle();
            lastScan = std::chrono::steady_clock::time_point{};
            lastStatus = std::chrono::steady_clock::time_point{};
            pollFailures = 0;
        }
        if (flash.has) {
            std::vector<uint8_t> bytes;
            std::string err;
            bool ok = false;
            if (!readFile(flash.path, bytes, err)) {
                publishMessage(err);
            } else {
                Uf2Image img;
                if (!parseUf2(bytes, img, &err)) {
                    publishMessage(err);
                } else if (!uf2MatchesChip(img, flash.rp2350)) {
                    publishMessage("This firmware file is for a different chip");
                } else {
                    // find & open bootrom
                    std::string berr;
                    auto devices = usbScan();
                    bool found = false;
                    for (const auto& d : devices) {
                        if (d.kind == UsbDeviceInfo::Kind::BootromRp2350 || d.kind == UsbDeviceInfo::Kind::BootromRp2040) {
                            auto bh = UsbHandle::openBootrom(d.vid, d.pid, berr);
                            if (!bh) { publishMessage(berr); break; }
                            found = true;
                            {
                                std::lock_guard<std::mutex> lock(mutex_);
                                snap_.state = DeviceState::Flashing;
                                snap_.flash.active = true;
                                snap_.flash.stage = 0;
                                snap_.flash.percent = 0;
                                snap_.message.clear();
                            }
                            PicobootFlasher flasher(*bh);
                            std::atomic<bool> cancel{false};
                            auto progress = [&](int stage, int percent) {
                                std::lock_guard<std::mutex> lock(mutex_);
                                snap_.flash.stage = stage;
                                snap_.flash.percent = percent;
                            };
                            if (flasher.flash(img, flash.rp2350, progress, &cancel, err)) {
                                ok = true;
                                {
                                    std::lock_guard<std::mutex> lock(mutex_);
                                    snap_.flash.active = false;
                                    snap_.state = DeviceState::Rebooting;
                                    snap_.message = "Firmware written - waiting for controller";
                                }
                            } else {
                                std::lock_guard<std::mutex> lock(mutex_);
                                snap_.flash.active = false;
                                snap_.state = DeviceState::BootromDetected;
                                snap_.bootrom_rp2350 = flash.rp2350;
                                snap_.message = "Flash failed: " + err;
                            }
                            bh->close();
                            break;
                        }
                    }
                    if (!found && !ok && snap_.message.empty()) {
                        publishMessage("No Pico in BOOTSEL found - hold BOOTSEL while plugging USB-A");
                    }
                    if (ok) {
                        closeHandle();
                        // Force an immediate rescan after the boot wait; the loop's
                        // `now` and `lastScan` predate the flash by several seconds.
                        lastScan = std::chrono::steady_clock::time_point{};
                        lastStatus = std::chrono::steady_clock::time_point{};
                        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
                        while (running_.load() && std::chrono::steady_clock::now() < deadline) {
                            std::this_thread::sleep_for(std::chrono::milliseconds(200));
                            auto ds = usbScan();
                            bool y = false;
                            for (const auto& d : ds) if (d.kind == UsbDeviceInfo::Kind::Yagcc || d.kind == UsbDeviceInfo::Kind::X360) y = true;
                            if (y) break;
                        }
                    }
                }
            }
        }

        if (!usbOk) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }

        // 2) apply/defaults/reboot on the open controller handle
        if (handle && !isBootrom && snap_.state == DeviceState::Ready) {
            if (apply.has) {
                MainConfig c = apply.main;
                c.seal();
                ExtConfig e = apply.ext;
                e.seal();
                std::string err;
                bool ok = handle->controlOut(kVreqSetCfg, 0, 1, c.raw.data(), c.wire_size, &err, 2000);
                if (ok) ok = handle->controlOut(kVreqSetExt, 0, 1, e.raw.data(), kExtSize, &err, 2000);
                if (ok && apply.save) ok = handle->controlOut(kVreqSave, 0, 1, nullptr, 0, &err, 2000);
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (ok) {
                        snap_.main_cfg = c;
                        snap_.ext_cfg = e;
                        snap_.has_config = true;
                        snap_.saving = false;
                        snap_.message = apply.save ? "Saved" : "";
                    } else {
                        snap_.message = "Settings rejected: " + err;
                    }
                }
                if (ok && snap_.info.valid) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    snap_.info.mode = c.usbMode();
                }
            }
            if (doDefaults) {
                std::string err;
                if (handle->controlOut(kVreqDefaults, 0, 1, nullptr, 0, &err, 2000)) {
                    handle->controlOut(kVreqSave, 0, 1, nullptr, 0, &err, 2000);
                    // reload below via scan reset handled by poll loop? read now:
                    std::vector<uint8_t> cfgBuf(kCfgSize), extBuf(kExtSize);
                    uint16_t gotCfg = 0, gotExt = 0;
                    if (handle->controlIn(kVreqGetCfg, 0, 1, cfgBuf.data(), kCfgSize, &gotCfg, &err) &&
                        handle->controlIn(kVreqGetExt, 0, 1, extBuf.data(), kExtSize, &gotExt, &err)) {
                        MainConfig c; ExtConfig e;
                        std::string perr;
                        if (c.parse(cfgBuf.data(), gotCfg, &perr) && e.parse(extBuf.data(), gotExt, &perr)) {
                            std::lock_guard<std::mutex> lock(mutex_);
                            snap_.main_cfg = c; snap_.ext_cfg = e;
                            snap_.info.mode = c.usbMode();
                            snap_.config_seq++;
                            snap_.message = "Defaults restored";
                        }
                    }
                } else {
                    publishMessage("Reset failed: " + err);
                }
            }
            if (doReboot) {
                std::string err;
                handle->controlOut(kVreqReboot, bootsel ? 1 : 0, 1, nullptr, 0, &err, 2000);
                closeHandle();
                std::lock_guard<std::mutex> lock(mutex_);
                snap_.state = bootsel ? DeviceState::BootromDetected : DeviceState::Rebooting;
                snap_.bootrom_rp2350 = snap_.info.board == kBoardPico2 || snap_.info.board == kBoardPico2W;
                snap_.message = bootsel ? "Rebooted to BOOTSEL" : "Rebooting guitar";
                lastScan = std::chrono::steady_clock::time_point{};
            }
        }

        // 3) periodic scan / reconnect
        if (now - lastScan > std::chrono::milliseconds(300) && snap_.state != DeviceState::Flashing) {
            lastScan = now;
            auto devices = usbScan();
            const UsbDeviceInfo* boot = nullptr;
            const UsbDeviceInfo* ctrl = nullptr;
            const UsbDeviceInfo* official = nullptr;
            for (const auto& d : devices) {
                if (d.kind == UsbDeviceInfo::Kind::BootromRp2350 || d.kind == UsbDeviceInfo::Kind::BootromRp2040) boot = &d;
                else if (d.kind == UsbDeviceInfo::Kind::Yagcc || d.kind == UsbDeviceInfo::Kind::X360) ctrl = &d;
                else if (d.kind == UsbDeviceInfo::Kind::Official3dps) official = &d;
            }
            if (handle && !isBootrom) {
                // keep handle if controller still present
                if (!ctrl) {
                    closeHandle();
                    lastStatus = std::chrono::steady_clock::time_point{};
                    pollFailures = 0;
                }
            }
            if (!handle) {
                if (ctrl) {
                    std::string err;
                    auto h = UsbHandle::openYagcc(ctrl->vid, ctrl->pid, err);
                    if (!h) {
                        publishMessage(err);
                    } else {
                        uint8_t infoBuf[16]{};
                        uint16_t got = 0;
                        DeviceInfo di;
                        if (!h->controlIn(kVreqInfo, 0, 1, infoBuf, sizeof(infoBuf), &got, &err) ||
                            !parseInfo(infoBuf, got, di, &err)) {
                            publishMessage("Controller info failed: " + err);
                        } else {
                            std::vector<uint8_t> cfgBuf(kCfgSize), extBuf(kExtSize);
                            MainConfig c;
                            ExtConfig e = ExtConfig::makeDefault();
                            std::string perr;
                            bool cfgOk = h->controlIn(kVreqGetCfg, 0, 1, cfgBuf.data(), kCfgSize, &got, &err) &&
                                         c.parse(cfgBuf.data(), got, &perr);
                            if (!cfgOk) {
                                publishMessage("Config read failed: " + (perr.empty() ? err : perr));
                            } else {
                                if (!h->controlIn(kVreqGetExt, 0, 1, extBuf.data(), kExtSize, &got, &err) ||
                                    !e.parse(extBuf.data(), got, &perr)) {
                                    e = ExtConfig::makeDefault();
                                    // push defaults so ext is valid on device
                                    h->controlOut(kVreqSetExt, 0, 1, e.raw.data(), kExtSize, &err, 2000);
                                }
                                handle = std::move(h);
                                isBootrom = false;
                                {
                                    std::lock_guard<std::mutex> lock(mutex_);
                                    snap_.state = DeviceState::Ready;
                                    snap_.info = di;
                                    snap_.main_cfg = c;
                                    snap_.ext_cfg = e;
                                    snap_.has_config = true;
                                    snap_.vid = ctrl->vid; snap_.pid = ctrl->pid;
                                    snap_.config_seq++;
                                    snap_.message.clear();
                                }
                                lastStatus = std::chrono::steady_clock::time_point{};
                                pollFailures = 0;
                            }
                        }
                    }
                } else if (boot) {
                    bootromRp2350 = boot->kind == UsbDeviceInfo::Kind::BootromRp2350;
                    auto bh = UsbHandle::openBootrom(boot->vid, boot->pid, usbErr);
                    std::lock_guard<std::mutex> lock(mutex_);
                    snap_.state = DeviceState::BootromDetected;
                    snap_.bootrom_rp2350 = bootromRp2350;
                    snap_.vid = boot->vid; snap_.pid = boot->pid;
                    snap_.message = bootromRp2350 ? "Pico 2 detected in BOOTSEL" : "Pico detected in BOOTSEL";
                } else if (official) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    snap_.state = DeviceState::UnsupportedOfficial;
                    snap_.vid = official->vid; snap_.pid = official->pid;
                    snap_.bootrom_rp2350 = false;
                    snap_.message = "Official 3DPCS firmware detected";
                } else {
                    std::lock_guard<std::mutex> lock(mutex_);
                    if (snap_.state != DeviceState::Flashing) {
                        snap_.state = DeviceState::Disconnected;
                        snap_.message.clear();
                    }
                }
            } else if (!isBootrom) {
                // handle is open and controller still present; nothing else to do
            }
        }

        // 4) status polling when ready
        if (handle && !isBootrom && now - lastStatus > std::chrono::milliseconds(20)) {
            lastStatus = now;
            uint8_t buf[kStatusLen]{};
            uint16_t got = 0;
            std::string err;
            bool ok = handle->controlIn(kVreqStatus, 0, 1, buf, kStatusLen, &got, &err, 400);
            if (!ok || got < 55) {
                // fallback to 64-byte legacy status if the 96-byte request stalls on older firmware
                if (ok == false) {
                    ok = handle->controlIn(kVreqStatus, 0, 1, buf, 64, &got, &err, 400);
                }
            }
            if (ok) {
                StatusSnapshot st;
                std::string perr;
                if (parseStatus(buf, got, st, &perr)) {
                    std::lock_guard<std::mutex> lock(mutex_);
                    snap_.status = st;
                    snap_.status_serial++;
                    pollFailures = 0;
                }
            } else if (++pollFailures > 25) {
                closeHandle();
                std::lock_guard<std::mutex> lock(mutex_);
                snap_.state = DeviceState::Disconnected;
                snap_.message = "Controller stopped answering";
                lastScan = std::chrono::steady_clock::time_point{};
            }
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    closeHandle();
    usbShutdown();
}

} // namespace ff
