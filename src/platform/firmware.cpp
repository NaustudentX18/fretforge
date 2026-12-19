#include "firmware.h"

#include "protocol.h"
#include "sha256.h"
#include "storage.h"

#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace ff {

std::vector<FirmwareFile> listFirmware() {
    struct Spec { const char* id; const char* file; const char* label; };
    static const Spec kSpecs[] = {
        {"pico2", "yagcc-pico2.uf2", "Pico 2 (RP2350)"},
        {"pico2_w", "yagcc-pico2_w.uf2", "Pico 2 W (wireless)"},
    };
    std::vector<FirmwareFile> out;
    for (const auto& s : kSpecs) {
        FirmwareFile f;
        f.id = s.id;
        f.file = s.file;
        f.label = s.label;
        f.path = resolveAsset(std::string("firmware/") + s.file);
        std::error_code ec;
        if (!f.path.empty() && fs::is_regular_file(f.path, ec)) {
            f.exists = true;
            f.size = static_cast<size_t>(fs::file_size(f.path, ec));
            std::ifstream in(f.path, std::ios::binary);
            if (in.good()) {
                std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                if (bytes.size() == f.size) f.sha256 = sha256Hex(bytes);
            }
        }
        out.push_back(std::move(f));
    }
    return out;
}

const FirmwareFile* findFirmware(const std::vector<FirmwareFile>& list, const std::string& id) {
    for (const auto& f : list) {
        if (f.id == id) return &f;
    }
    return nullptr;
}

std::string firmwareIdForBoard(int board) {
    return board == kBoardPico2W ? "pico2_w" : "pico2";
}

} // namespace ff
