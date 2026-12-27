#pragma once
#include <string>
#include <vector>

namespace cc {

// Line diff based on the longest common subsequence, printed in unified style.
class DiffEngine {
public:
    static constexpr std::size_t kMaxBytes = 2 * 1024 * 1024;
    static constexpr std::size_t kMaxCells = 4000000;

    static bool isBinary(const std::string& data);
    static std::vector<std::string> splitLines(const std::string& text);
    static std::string unified(const std::string& before, const std::string& after, std::size_t context = 3);
};

}  // namespace cc
