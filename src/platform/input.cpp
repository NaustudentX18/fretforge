#include "input.h"

#include "keymap.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#if !USE_DESKTOP
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

#include "lvgl.h"
#include <png.h>

namespace ff {

#if !USE_DESKTOP
namespace {

bool containsCI(const std::string& haystack, const char* needle) {
    const size_t n = std::strlen(needle);
    if (n == 0 || haystack.size() < n) return false;
    for (size_t i = 0; i + n <= haystack.size(); i++) {
        size_t j = 0;
        while (j < n && std::tolower(static_cast<unsigned char>(haystack[i + j])) ==
                           std::tolower(static_cast<unsigned char>(needle[j]))) {
            ++j;
        }
        if (j == n) return true;
    }
    return false;
}

bool hasKey(int fd, int code) {
    unsigned long bits[(KEY_MAX / (sizeof(unsigned long) * 8)) + 1] = {};
    if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(bits)), bits) < 0) return false;
    const int per = static_cast<int>(sizeof(unsigned long) * 8);
    return (bits[code / per] & (1UL << (code % per))) != 0;
}

bool hasNavigationKeys(int fd) {
    return hasKey(fd, KEY_ESC) || hasKey(fd, KEY_ENTER) || hasKey(fd, KEY_LEFT) ||
           hasKey(fd, KEY_RIGHT) || hasKey(fd, KEY_UP) || hasKey(fd, KEY_DOWN) ||
           hasKey(fd, KEY_Z) || hasKey(fd, KEY_C) || hasKey(fd, KEY_4) ||
           hasKey(fd, KEY_F) || hasKey(fd, KEY_X);
}

// Find the tca8418 keypad event node from /proc/bus/input/devices.
// The Cardputer Zero driver registers as Name="tca8418c"; its evdev node is
// normally event3, but resolve the handler dynamically instead of assuming it.
std::string findTca8418Node() {
    std::ifstream in("/proc/bus/input/devices");
    if (!in.is_open()) return {};
    std::string line;
    bool isKeypad = false;
    while (std::getline(in, line)) {
        if (line.rfind("N:", 0) == 0) {
            isKeypad = containsCI(line, "tca8418") || containsCI(line, "m5stack") ||
                       containsCI(line, "cardputer");
        } else if (line.rfind("H:", 0) == 0 && isKeypad) {
            const size_t h = line.find("Handlers=");
            if (h == std::string::npos) continue;
            std::string value = line.substr(h + 9);
            size_t pos = 0;
            while (pos < value.size()) {
                while (pos < value.size() && std::isspace(static_cast<unsigned char>(value[pos]))) pos++;
                const size_t end = value.find(' ', pos);
                const std::string token = value.substr(pos, end == std::string::npos ? std::string::npos : end - pos);
                if (token.rfind("event", 0) == 0 && token.size() > 5) {
                    return "/dev/input/" + token;
                }
                if (end == std::string::npos) break;
                pos = end + 1;
            }
        }
    }
    return {};
}

std::vector<std::string> eventNodes() {
    std::vector<std::string> nodes;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator("/dev/input", ec)) {
        const std::string name = entry.path().filename().string();
        if (name.rfind("event", 0) == 0 && name.size() > 5) nodes.push_back(entry.path().string());
    }
    std::sort(nodes.begin(), nodes.end(), [](const std::string& a, const std::string& b) {
        const int na = std::atoi(a.c_str() + std::strlen("/dev/input/event"));
        const int nb = std::atoi(b.c_str() + std::strlen("/dev/input/event"));
        return na < nb;
    });
    return nodes;
}

} // namespace
#endif

EvdevInput::EvdevInput() = default;

EvdevInput::~EvdevInput() { close(); }

void EvdevInput::close() {
#if !USE_DESKTOP
    if (fd_ >= 0) {
        ::close(fd_);
        fd_ = -1;
    }
    path_.clear();
    leftShift_ = rightShift_ = capsLock_ = synDropped_ = false;
#endif
}

bool EvdevInput::open(std::string* err) {
#if USE_DESKTOP
    if (err) *err = "desktop build uses SDL input";
    return false;
#else
    close();

    auto tryOpen = [&](const std::string& path, bool acceptByPath) -> bool {
        const int fd = ::open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) return false;
        char name[128]{};
        ioctl(fd, EVIOCGNAME(sizeof(name)), name);
        const std::string devName(name);
        const bool namedKeypad = containsCI(devName, "tca8418") || containsCI(devName, "cardputer") ||
                                 containsCI(devName, "m5stack") || containsCI(devName, "keypad");
        if (!acceptByPath && !namedKeypad && !hasNavigationKeys(fd)) {
            ::close(fd);
            return false;
        }
        fd_ = fd;
        path_ = path;
        leftShift_ = rightShift_ = capsLock_ = synDropped_ = false;
        return true;
    };

    if (const char* env = std::getenv("FRETFORGE_INPUT_DEVICE"); env && *env) {
        if (tryOpen(env, true)) return true;
        if (err) *err = std::string("cannot open FRETFORGE_INPUT_DEVICE ") + env + ": " + std::strerror(errno);
        return false;
    }

    // 1) Resolve the tca8418c keypad from /proc/bus/input/devices.
    const std::string tcaNode = findTca8418Node();
    if (!tcaNode.empty() && tryOpen(tcaNode, true)) return true;

    // 2) Stable platform by-path symlink on Cardputer Zero.
    if (tryOpen("/dev/input/by-path/platform-3f804000.i2c-event", true)) return true;

    // 3) Scan event nodes, preferring a keypad-named device.
    const auto nodes = eventNodes();
    for (const auto& p : nodes) {
        if (tryOpen(p, false)) return true;
    }

    if (err) *err = "No Cardputer Zero keypad input device found under /dev/input";
    return false;
#endif
}

void EvdevInput::poll(std::vector<InputEvent>& out) {
#if USE_DESKTOP
    (void)out;
#else
    if (fd_ < 0) return;
    input_event ev{};
    while (::read(fd_, &ev, sizeof(ev)) == static_cast<ssize_t>(sizeof(ev))) {
        if (ev.type == EV_SYN) {
            if (ev.code == SYN_DROPPED) synDropped_ = true;
            else if (ev.code == SYN_REPORT) synDropped_ = false;
            continue;
        }
        if (synDropped_) continue;
        if (ev.type != EV_KEY) continue;
        if (ev.code == KEY_LEFTSHIFT) { leftShift_ = ev.value != 0; continue; }
        if (ev.code == KEY_RIGHTSHIFT) { rightShift_ = ev.value != 0; continue; }
        if (ev.code == KEY_CAPSLOCK) {
            if (ev.value == 1) capsLock_ = !capsLock_;
            continue;
        }
        if (ev.value == 2) continue; // ignore key repeat; none of the UI requires it
        const bool pressed = ev.value != 0;
        const uint32_t key = mapEvdevKey(ev.code, leftShift_ || rightShift_, capsLock_);
        if (key) out.push_back({key, pressed});
    }
#endif
}

bool captureScreenPng(const std::string& path, std::string* err) {
    lv_obj_t* screen = lv_screen_active();
    if (!screen) {
        if (err) *err = "No active screen";
        return false;
    }
    lv_draw_buf_t* snap = lv_snapshot_take(screen, LV_COLOR_FORMAT_ARGB8888);
    if (!snap || !snap->data) {
        if (err) *err = "LVGL snapshot failed";
        return false;
    }
    bool ok = false;
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) {
        if (err) *err = "Cannot open PNG path";
    } else {
        png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
        png_infop info = png ? png_create_info_struct(png) : nullptr;
        if (!png || !info) {
            if (err) *err = "PNG init failed";
        } else if (setjmp(png_jmpbuf(png))) {
            if (err) *err = "PNG encoding failed";
        } else {
            const uint32_t w = snap->header.w;
            const uint32_t h = snap->header.h;
            png_init_io(png, f);
            png_set_IHDR(png, info, w, h, 8, PNG_COLOR_TYPE_RGBA, PNG_INTERLACE_NONE,
                         PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
            png_write_info(png, info);
            std::vector<uint8_t> row(static_cast<size_t>(w) * 4);
            const uint8_t* src = snap->data;
            for (uint32_t y = 0; y < h; y++) {
                const uint8_t* srcRow = src + static_cast<size_t>(y) * snap->header.stride;
                for (uint32_t x = 0; x < w; x++) {
                    const uint8_t* px = srcRow + x * 4;
                    uint8_t* dst = row.data() + x * 4;
                    dst[0] = px[2];
                    dst[1] = px[1];
                    dst[2] = px[0];
                    dst[3] = 255;
                }
                png_write_row(png, row.data());
            }
            png_write_end(png, nullptr);
            ok = true;
        }
        if (png) png_destroy_write_struct(&png, &info);
        std::fclose(f);
    }
    lv_draw_buf_destroy(snap);
    return ok;
}

} // namespace ff
