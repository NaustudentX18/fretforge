#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace ff {

struct AppSettings {
    bool firstRunDone = false;
    bool reduceMotion = false;
    bool colorBlindLabels = true;
    bool showAdvanced = false;
    bool soundEnabled = false;
    std::string language = "en";
};

struct BackupInfo {
    std::string path;
    std::string name;
    std::string created;
    std::string firmware;
    std::string board;
};

std::string dataDir();
std::string resolveAsset(const std::string& relative);
bool loadAppSettings(AppSettings& out);
bool saveAppSettings(const AppSettings& s);
bool ensureDataDirs();
std::string nowIsoTime();

bool writeBackup(const uint8_t* mainCfg, size_t mainLen, const uint8_t* extCfg, size_t extLen,
                 const std::string& firmware, const std::string& board, BackupInfo* outInfo,
                 std::string* err = nullptr);
std::vector<BackupInfo> listBackups();
bool readBackup(const std::string& path, std::vector<uint8_t>& mainCfg, std::vector<uint8_t>& extCfg,
                std::string* err = nullptr);
void appendLog(const std::string& line);
std::string readLogTail(size_t maxBytes = 2048);

} // namespace ff
