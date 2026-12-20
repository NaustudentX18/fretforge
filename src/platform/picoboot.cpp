#include "picoboot.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <vector>

namespace ff {
namespace {

constexpr uint32_t kMagic = 0x431FD10Bu;
constexpr uint8_t kPcExclusive = 0x01;
constexpr uint8_t kPcReboot = 0x02;
constexpr uint8_t kPcFlashErase = 0x03;
constexpr uint8_t kPcRead = 0x84;
constexpr uint8_t kPcWrite = 0x05;
constexpr uint8_t kPcExitXip = 0x06;
constexpr uint8_t kPcReboot2 = 0x0A;
constexpr uint8_t kStatusReq = 0x42;

struct __attribute__((packed)) Cmd {
    uint32_t magic;
    uint32_t token;
    uint8_t id;
    uint8_t size;
    uint16_t unused;
    uint32_t transferLen;
    uint8_t args[16];
};
static_assert(sizeof(Cmd) == 32, "PICOBOOT command must be 32 bytes");

struct __attribute__((packed)) CmdStatus {
    uint32_t token;
    uint32_t code;
    uint8_t id;
    uint8_t inProgress;
    uint8_t pad[6];
};
static_assert(sizeof(CmdStatus) == 16, "PICOBOOT status must be 16 bytes");

const char* statusName(uint32_t code) {
    switch (code) {
        case 0: return "ok";
        case 1: return "unknown command";
        case 2: return "invalid command length";
        case 3: return "invalid transfer length";
        case 4: return "invalid address";
        case 5: return "bad alignment";
        case 6: return "interleaved write";
        case 7: return "rebooting";
        case 8: return "unknown error";
        case 9: return "invalid state";
        case 10: return "not permitted";
        case 11: return "invalid argument";
        case 12: return "buffer too small";
        case 13: return "precondition not met";
        case 14: return "modified data";
        case 15: return "invalid data";
        case 16: return "not found";
        case 17: return "unsupported modification";
        default: return "error";
    }
}

} // namespace

const char* flashStageName(int stage) {
    switch (stage) {
        case kStageErase: return "Erasing flash";
        case kStageWrite: return "Writing firmware";
        case kStageVerify: return "Verifying flash";
        case kStageReboot: return "Rebooting Pico";
        default: return "Flashing";
    }
}

PicobootFlasher::PicobootFlasher(UsbHandle& usb) : usb_(usb) {}

bool PicobootFlasher::queryStatus(std::string& err) {
    CmdStatus st{};
    uint16_t got = 0;
    std::string e;
    if (!usb_.controlIn(kStatusReq, 0, static_cast<uint16_t>(usb_.interfaceNumber()),
                        reinterpret_cast<uint8_t*>(&st), sizeof(st), &got, &e, 1500)) {
        err = e;
        return false;
    }
    if (got != sizeof(st)) {
        err = "PICOBOOT status short reply";
        return false;
    }
    err = std::string("PICOBOOT ") + statusName(st.code) + " (" + std::to_string(st.code) + ")";
    return st.code == 0;
}

bool PicobootFlasher::runCommand(uint8_t cmdId, const uint8_t* args, uint8_t argsSize,
                                 uint32_t transferLength, uint8_t* data, std::string& err) {
    Cmd cmd{};
    cmd.magic = kMagic;
    cmd.token = token_++;
    cmd.id = cmdId;
    cmd.size = argsSize;
    cmd.transferLen = transferLength;
    if (argsSize && args) std::memcpy(cmd.args, args, std::min<int>(argsSize, 16));

    std::string e;
    if (!usb_.bulkOut(usb_.epOut(), reinterpret_cast<const uint8_t*>(&cmd), sizeof(cmd), 3000, &e)) {
        err = e;
        return false;
    }
    if (transferLength != 0 && data) {
        if (cmdId & 0x80u) {
            int got = 0;
            if (!usb_.bulkIn(usb_.epIn(), data, static_cast<int>(transferLength), 10000, &got, &e) ||
                got != static_cast<int>(transferLength)) {
                err = e.empty() ? "short read from boot ROM" : e;
                return false;
            }
        } else {
            if (!usb_.bulkOut(usb_.epOut(), data, static_cast<int>(transferLength), 10000, &e)) {
                err = e;
                std::string st;
                queryStatus(st);
                if (!st.empty()) err += " (" + st + ")";
                return false;
            }
        }
    }
    // zero-length ACK in the opposite direction
    uint8_t spoon[1]{};
    int gotAck = 0;
    if (cmdId & 0x80u) {
        if (!usb_.bulkOut(usb_.epOut(), spoon, 1, transferLength == 0 ? 10000 : 3000, &e)) {
            err = e;
            std::string st;
            queryStatus(st);
            if (!st.empty()) err += " (" + st + ")";
            return false;
        }
    } else {
        if (!usb_.bulkIn(usb_.epIn(), spoon, 1, transferLength == 0 ? 10000 : 3000, &gotAck, &e)) {
            err = e;
            std::string st;
            queryStatus(st);
            if (!st.empty()) err += " (" + st + ")";
            return false;
        }
    }
    return true;
}

bool PicobootFlasher::reboot(bool rp2350, std::string& err) {
    if (rp2350) {
        uint8_t args[16]{};
        // dFlags = normal reboot (0), dDelayMS = 500, dParam0/1 = 0
        wr32(args + 4, 500);
        return runCommand(kPcReboot2, args, 16, 0, nullptr, err);
    }
    uint8_t args[12]{};
    wr32(args + 0, 0);   // PC 0 = reset into normal boot
    wr32(args + 4, 0);
    wr32(args + 8, 500);
    return runCommand(kPcReboot, args, 12, 0, nullptr, err);
}

bool PicobootFlasher::flash(const Uf2Image& image, bool rp2350, const FlashProgressFn& progress,
                            std::atomic<bool>* cancel, std::string& err) {
    auto cancelled = [&]() { return cancel && cancel->load(); };
    if (image.blocks.empty()) {
        err = "UF2 has no data blocks";
        return false;
    }
    uint32_t minAddr = 0xFFFFFFFFu, maxAddr = 0;
    for (const auto& b : image.blocks) {
        minAddr = std::min(minAddr, b.addr);
        maxAddr = std::max(maxAddr, b.addr + b.size);
    }
    if (minAddr < 0x10000000u || maxAddr > 0x12000000u) {
        err = "UF2 writes outside flash at 0x" + std::to_string(minAddr);
        return false;
    }

    // Exclusively lock out USB mass storage writes (best effort).
    {
        uint8_t arg = 1;
        std::string e;
        runCommand(kPcExclusive, &arg, 1, 0, nullptr, e);
    }
    std::string e;
    if (!runCommand(kPcExitXip, nullptr, 0, 0, nullptr, e)) {
        err = e;
        return false;
    }

    const uint32_t eraseStart = minAddr & ~0xFFFu;
    const uint32_t eraseEnd = (maxAddr + 0xFFFu) & ~0xFFFu;
    const uint32_t sectors = (eraseEnd - eraseStart) / 4096u;
    if (progress) progress(kStageErase, 0);
    for (uint32_t i = 0; i < sectors; i++) {
        if (cancelled()) { err = "Flash cancelled"; return false; }
        uint8_t args[8]{};
        wr32(args, eraseStart + i * 4096u);
        wr32(args + 4, 4096u);
        if (!runCommand(kPcFlashErase, args, 8, 0, nullptr, e)) {
            err = "Erase failed: " + e;
            return false;
        }
        if (progress && (i % 4 == 0 || i + 1 == sectors)) {
            progress(kStageErase, static_cast<int>((i + 1) * 100u / sectors));
        }
    }

    const size_t totalBytes = std::max<size_t>(1, image.payloadBytes);
    size_t written = 0;
    if (progress) progress(kStageWrite, 0);
    for (const auto& b : image.blocks) {
        if (cancelled()) { err = "Flash cancelled"; return false; }
        if (b.size == 0) continue;
        std::vector<uint8_t> data(b.data.begin(), b.data.begin() + b.size);
        uint8_t args[8]{};
        wr32(args, b.addr);
        wr32(args + 4, b.size);
        if (!runCommand(kPcWrite, args, 8, b.size, data.data(), e)) {
            err = "Write failed at 0x" + std::to_string(b.addr) + ": " + e;
            return false;
        }
        written += b.size;
        if (progress) progress(kStageWrite, static_cast<int>(std::min<size_t>(99, written * 100 / totalBytes)));
    }
    if (progress) progress(kStageWrite, 100);

    // Verify: build contiguous byte map and read back in 4 KiB chunks.
    if (progress) progress(kStageVerify, 0);
    std::map<uint32_t, uint8_t> expected;
    for (const auto& b : image.blocks) {
        for (uint16_t i = 0; i < b.size; i++) expected[b.addr + i] = b.data[i];
    }
    uint32_t cursor = eraseStart;
    while (cursor < eraseEnd) {
        if (cancelled()) { err = "Flash cancelled"; return false; }
        const uint32_t chunk = std::min<uint32_t>(4096u, eraseEnd - cursor);
        std::vector<uint8_t> buf(chunk, 0);
        uint8_t args[8]{};
        wr32(args, cursor);
        wr32(args + 4, chunk);
        if (!runCommand(kPcRead, args, 8, chunk, buf.data(), e)) {
            err = "Verify read failed: " + e;
            return false;
        }
        for (uint32_t i = 0; i < chunk; i++) {
            auto it = expected.find(cursor + i);
            if (it != expected.end() && buf[i] != it->second) {
                char msg[64];
                std::snprintf(msg, sizeof(msg), "0x%08x", cursor + i);
                err = std::string("Verify failed at ") + msg;
                return false;
            }
        }
        cursor += chunk;
        if (progress) {
            progress(kStageVerify, static_cast<int>((cursor - eraseStart) * 100u / (eraseEnd - eraseStart)));
        }
    }
    if (progress) progress(kStageVerify, 100);

    if (progress) progress(kStageReboot, 0);
    if (!reboot(rp2350, e)) {
        err = "Reboot failed: " + e;
        return false;
    }
    if (progress) progress(kStageReboot, 100);
    return true;
}

} // namespace ff
