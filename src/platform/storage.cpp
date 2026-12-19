#include "storage.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <sstream>

#ifndef APP_SOURCE_ASSETS_ROOT
#define APP_SOURCE_ASSETS_ROOT "assets"
#endif

namespace fs = std::filesystem;

namespace ff {
namespace {

std::string homeDir() {
    if (const char* h = std::getenv("HOME"); h && *h) return h;
    return "/tmp";
}

std::string hexEncode(const uint8_t* data, size_t len) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    out.reserve(len * 2);
    for (size_t i = 0; i < len; i++) {
        out.push_back(digits[data[i] >> 4]);
        out.push_back(digits[data[i] & 0xF]);
    }
    return out;
}

bool hexDecode(const std::string& s, std::vector<uint8_t>& out) {
    if (s.size() % 2) return false;
    out.clear();
    out.reserve(s.size() / 2);
    auto nib = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    };
    for (size_t i = 0; i < s.size(); i += 2) {
        int a = nib(s[i]), b = nib(s[i + 1]);
        if (a < 0 || b < 0) return false;
        out.push_back(static_cast<uint8_t>((a << 4) | b));
    }
    return true;
}

std::string jsonEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '"' || c == '\\') out.push_back('\\');
        if (c >= 0x20) out.push_back(c);
    }
    return out;
}

std::string jsonField(const std::string& text, const std::string& key) {
    const std::string pat = "\"" + key + "\"";
    size_t p = text.find(pat);
    if (p == std::string::npos) return {};
    p = text.find(':', p + pat.size());
    if (p == std::string::npos) return {};
    p = text.find('"', p + 1);
    if (p == std::string::npos) return {};
    size_t e = p + 1;
    std::string out;
    while (e < text.size() && text[e] != '"') {
        if (text[e] == '\\' && e + 1 < text.size()) e++;
        out.push_back(text[e++]);
    }
    return out;
}

} // namespace

std::string dataDir() {
    if (const char* xdg = std::getenv("XDG_DATA_HOME"); xdg && *xdg) {
        return (fs::path(xdg) / "fretforge").string();
    }
    return (fs::path(homeDir()) / ".local" / "share" / "fretforge").string();
}

bool ensureDataDirs() {
    std::error_code ec;
    fs::create_directories(fs::path(dataDir()) / "backups", ec);
    return !ec;
}

std::string resolveAsset(const std::string& relative) {
    std::vector<fs::path> roots;
    if (const char* env = std::getenv("FRETFORGE_ASSETS"); env && *env) roots.emplace_back(env);
    roots.emplace_back(APP_SOURCE_ASSETS_ROOT);
    roots.emplace_back(fs::path(dataDir()) / "assets");
    roots.emplace_back("/usr/share/fretforge");
    roots.emplace_back("assets");
    for (const auto& r : roots) {
        std::error_code ec;
        fs::path p = r / relative;
        if (fs::is_regular_file(p, ec)) return p.string();
    }
    return {};
}

bool loadAppSettings(AppSettings& out) {
    out = AppSettings{};
    std::ifstream f(fs::path(dataDir()) / "settings.conf");
    if (!f.good()) return false;
    std::string line;
    while (std::getline(f, line)) {
        const size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        const std::string k = line.substr(0, eq);
        const std::string v = line.substr(eq + 1);
        if (k == "firstRunDone") out.firstRunDone = v == "1";
        else if (k == "reduceMotion") out.reduceMotion = v == "1";
        else if (k == "colorBlindLabels") out.colorBlindLabels = v == "1";
        else if (k == "showAdvanced") out.showAdvanced = v == "1";
        else if (k == "soundEnabled") out.soundEnabled = v == "1";
        else if (k == "language") out.language = v;
    }
    return true;
}

bool saveAppSettings(const AppSettings& s) {
    ensureDataDirs();
    std::ofstream f(fs::path(dataDir()) / "settings.conf", std::ios::trunc);
    if (!f.good()) return false;
    f << "firstRunDone=" << (s.firstRunDone ? 1 : 0) << "\n";
    f << "reduceMotion=" << (s.reduceMotion ? 1 : 0) << "\n";
    f << "colorBlindLabels=" << (s.colorBlindLabels ? 1 : 0) << "\n";
    f << "showAdvanced=" << (s.showAdvanced ? 1 : 0) << "\n";
    f << "soundEnabled=" << (s.soundEnabled ? 1 : 0) << "\n";
    f << "language=" << s.language << "\n";
    return true;
}

std::string nowIsoTime() {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char buf[40];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S%z", &tm);
    return buf;
}

bool writeBackup(const uint8_t* mainCfg, size_t mainLen, const uint8_t* extCfg, size_t extLen,
                 const std::string& firmware, const std::string& board, BackupInfo* outInfo,
                 std::string* err) {
    if (mainLen == 0 || mainLen > 512 || extLen == 0 || extLen > 512) {
        if (err) *err = "invalid config size";
        return false;
    }
    if (!ensureDataDirs()) {
        if (err) *err = "cannot create backup folder";
        return false;
    }
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
    localtime_r(&t, &tm);
    char stamp[32];
    std::strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &tm);
    std::string created = nowIsoTime();
    fs::path dir = fs::path(dataDir()) / "backups";
    fs::path path = dir / (std::string("backup-") + stamp + ".json");
    int suffix = 1;
    while (fs::exists(path)) path = dir / (std::string("backup-") + stamp + "-" + std::to_string(suffix++) + ".json");
    std::ofstream f(path, std::ios::trunc);
    if (!f.good()) {
        if (err) *err = "cannot write backup";
        return false;
    }
    f << "{\n"
      << "  \"format\": \"fretforge-backup\",\n"
      << "  \"version\": 1,\n"
      << "  \"created\": \"" << jsonEscape(created) << "\",\n"
      << "  \"firmware\": \"" << jsonEscape(firmware) << "\",\n"
      << "  \"board\": \"" << jsonEscape(board) << "\",\n"
      << "  \"main\": \"" << hexEncode(mainCfg, mainLen) << "\",\n"
      << "  \"ext\": \"" << hexEncode(extCfg, extLen) << "\"\n"
      << "}\n";
    if (!f.good()) {
        if (err) *err = "backup write failed";
        return false;
    }
    if (outInfo) {
        outInfo->path = path.string();
        outInfo->name = path.filename().string();
        outInfo->created = created;
        outInfo->firmware = firmware;
        outInfo->board = board;
    }
    return true;
}

std::vector<BackupInfo> listBackups() {
    std::vector<BackupInfo> out;
    std::error_code ec;
    fs::path dir = fs::path(dataDir()) / "backups";
    if (!fs::is_directory(dir, ec)) return out;
    for (const auto& entry : fs::directory_iterator(dir, ec)) {
        if (!entry.is_regular_file(ec)) continue;
        const std::string name = entry.path().filename().string();
        if (name.rfind("backup-", 0) != 0 || entry.path().extension() != ".json") continue;
        BackupInfo info;
        info.path = entry.path().string();
        info.name = name;
        std::ifstream f(entry.path());
        std::stringstream ss;
        ss << f.rdbuf();
        const std::string text = ss.str();
        info.created = jsonField(text, "created");
        info.firmware = jsonField(text, "firmware");
        info.board = jsonField(text, "board");
        out.push_back(info);
    }
    std::sort(out.begin(), out.end(), [](const BackupInfo& a, const BackupInfo& b) { return a.name > b.name; });
    return out;
}

bool readBackup(const std::string& path, std::vector<uint8_t>& mainCfg, std::vector<uint8_t>& extCfg,
                std::string* err) {
    std::ifstream f(path);
    if (!f.good()) {
        if (err) *err = "cannot open backup";
        return false;
    }
    std::stringstream ss;
    ss << f.rdbuf();
    const std::string text = ss.str();
    if (jsonField(text, "format") != "fretforge-backup") {
        if (err) *err = "not a FretForge backup";
        return false;
    }
    if (!hexDecode(jsonField(text, "main"), mainCfg) || !hexDecode(jsonField(text, "ext"), extCfg)) {
        if (err) *err = "backup data is malformed";
        return false;
    }
    return true;
}

void appendLog(const std::string& line) {
    ensureDataDirs();
    std::ofstream f(fs::path(dataDir()) / "fretforge.log", std::ios::app);
    if (f.good()) f << nowIsoTime() << " " << line << "\n";
}

std::string readLogTail(size_t maxBytes) {
    std::ifstream f(fs::path(dataDir()) / "fretforge.log");
    if (!f.good()) return "(no log yet)";
    std::stringstream ss;
    ss << f.rdbuf();
    std::string s = ss.str();
    if (s.size() > maxBytes) s = s.substr(s.size() - maxBytes);
    return s;
}

} // namespace ff
