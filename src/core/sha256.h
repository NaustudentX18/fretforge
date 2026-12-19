// FretForge - minimal SHA-256 for bundled firmware integrity checks.
// Pure C++17; host-testable.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ff {

std::string sha256Hex(const uint8_t* data, size_t len);
std::string sha256Hex(const std::vector<uint8_t>& data);

} // namespace ff
