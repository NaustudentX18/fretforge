#pragma once
#include "protocol.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace ff {

enum class DeviceState {
    Disconnected,
    BootromDetected,
    Flashing,
    Rebooting,
    Ready,
    UnsupportedOfficial,
    Error,
};

struct FlashProgressState {
    bool active = false;
    int stage = 0;
    int percent = 0;
};

struct DeviceSnapshot {
    DeviceState state = DeviceState::Disconnected;
    DeviceInfo info{};
    StatusSnapshot status{};
    MainConfig main_cfg;
    ExtConfig ext_cfg;
    bool has_config = false;
    uint64_t config_seq = 0;
    uint16_t vid = 0, pid = 0;
    bool demo = false;
    bool bootrom_rp2350 = false;
    FlashProgressState flash{};
    bool saving = false;
    std::string message;
    uint32_t status_serial = 0;
};

class DeviceService {
public:
    DeviceService();
    ~DeviceService();
    DeviceService(const DeviceService&) = delete;
    DeviceService& operator=(const DeviceService&) = delete;

    void start(bool forceDemo, const std::string& demoState = "ready");
    void stop();
    void enableMock();

    DeviceSnapshot snapshot() const;

    void requestFlash(const std::string& firmwarePath, bool rp2350);
    void applyConfig(const MainConfig& cfg, const ExtConfig& ext, bool save);
    void requestDefaults();
    void requestReboot(bool bootsel);
    void requestDisconnectScan();

    // demo helpers
    void demoSetPressed(const std::vector<std::string>& names);
    void demoSetTilted(bool tilted);

private:
    struct PendingApply {
        bool has = false;
        bool save = false;
        MainConfig main;
        ExtConfig ext;
    };
    struct PendingFlash {
        bool has = false;
        std::string path;
        bool rp2350 = true;
    };

    void run();
    void runRealLoop();
    void runDemoLoop();
    void publishMessage(const std::string& msg);
    void setState(DeviceState st, const std::string& msg = {});
    void enterReadyDemo();

    mutable std::mutex mutex_;
    DeviceSnapshot snap_;
    PendingApply pendingApply_;
    bool pendingDefaults_ = false;
    bool pendingRescan_ = false;
    bool pendingReboot_ = false;
    bool pendingRebootBootsel_ = false;
    PendingFlash pendingFlash_;
    bool forceDemo_ = false;
    std::string demoState_ = "ready";
    std::atomic<bool> running_{false};
    std::thread worker_;
    std::chrono::steady_clock::time_point lastScan_{};
    std::chrono::steady_clock::time_point lastStatus_{};
    std::chrono::steady_clock::time_point demoFlashStart_{};
    int demoPressedMask_ = 0;
    bool demoTilted_ = false;
};

} // namespace ff
