#pragma once
#include "protocol.h"
#include "usb.h"

#include <atomic>
#include <functional>
#include <string>

namespace ff {

enum FlashStage {
    kStageErase = 0,
    kStageWrite = 1,
    kStageVerify = 2,
    kStageReboot = 3,
};
const char* flashStageName(int stage);

using FlashProgressFn = std::function<void(int stage, int percent)>;

class PicobootFlasher {
public:
    explicit PicobootFlasher(UsbHandle& usb);
    bool flash(const Uf2Image& image, bool rp2350, const FlashProgressFn& progress,
               std::atomic<bool>* cancel, std::string& err);

private:
    bool runCommand(uint8_t cmdId, const uint8_t* args, uint8_t argsSize, uint32_t transferLength,
                    uint8_t* data, std::string& err);
    bool queryStatus(std::string& err);
    bool reboot(bool rp2350, std::string& err);

    UsbHandle& usb_;
    uint32_t token_ = 1;
};

} // namespace ff
