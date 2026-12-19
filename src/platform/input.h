#pragma once
#include "keys.h"

#include <cstdint>
#include <string>
#include <vector>

namespace ff {

struct InputEvent {
    uint32_t key = 0;
    bool pressed = false;
};

class EvdevInput {
public:
    EvdevInput();
    ~EvdevInput();
    EvdevInput(const EvdevInput&) = delete;
    EvdevInput& operator=(const EvdevInput&) = delete;

    bool open(std::string* err = nullptr);
    void close();
    bool isOpen() const { return fd_ >= 0; }
    void poll(std::vector<InputEvent>& out);
    const std::string& path() const { return path_; }

private:
    int fd_ = -1;
    std::string path_;
    bool leftShift_ = false;
    bool rightShift_ = false;
    bool capsLock_ = false;
    bool synDropped_ = false;
};

bool captureScreenPng(const std::string& path, std::string* err = nullptr);

} // namespace ff
