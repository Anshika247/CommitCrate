#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

namespace cc {

// Streaming SHA-256 (FIPS 180-4). Files of any size are hashed in fixed memory.
class Sha256 {
public:
    Sha256();
    void update(const void* data, std::size_t len);
    std::string hexDigest();  // finalises; call once

private:
    void transform(const std::uint8_t* block);
    std::array<std::uint32_t, 8> state_;
    std::array<std::uint8_t, 64> buffer_{};
    std::size_t used_ = 0;
    std::uint64_t totalBytes_ = 0;
};

class HashManager {
public:
    static std::string hashString(const std::string& data);
    static std::string hashFile(const std::filesystem::path& file);
};

}  // namespace cc
