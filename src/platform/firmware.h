// FretForge - bundled firmware catalogue (YAGCC builds shipped in assets/firmware).
// Resolves files on disk and reports size / sha256 so the UI never flashes a
// stale or missing image silently.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace ff {

struct FirmwareFile {
    std::string id;    // "pico2" or "pico2_w"
    std::string file;  // basename under assets/firmware
    std::string label; // short UI label
    std::string path;  // resolved absolute path (empty if missing)
    size_t size = 0;
    std::string sha256; // hex, empty when missing
    bool exists = false;
};

// All known firmware images, in presentation order (Pico 2, Pico 2 W).
std::vector<FirmwareFile> listFirmware();

// Look up one entry by id; returns nullptr when unknown.
const FirmwareFile* findFirmware(const std::vector<FirmwareFile>& list, const std::string& id);

// Pick the right bundled image for a YAGCC board id (kBoardPico2W -> pico2_w).
std::string firmwareIdForBoard(int board);

} // namespace ff
