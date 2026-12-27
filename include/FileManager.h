#pragma once
#include <filesystem>
#include <map>
#include <string>
#include <vector>

namespace cc {

namespace fs = std::filesystem;
// Relative path (always '/'-separated, UTF-8) -> SHA-256 of the content.
using Snapshot = std::map<std::string, std::string>;

class FileManager {
public:
    static std::string readFile(const fs::path& file);
    // Write to a temporary file, then rename over the target.
    static void writeAtomic(const fs::path& file, const std::string& content);
    static void copyAtomic(const fs::path& from, const fs::path& to);
    static void replace(const fs::path& from, const fs::path& to);
};

// Patterns from .commitcrateignore.
class IgnoreRules {
public:
    void addPattern(std::string pattern);
    void load(const fs::path& file);
    bool isIgnored(const std::string& relPath) const;
    static bool wildcardMatch(const std::string& pattern, const std::string& text);

private:
    struct Rule { std::string pattern; bool dirOnly; bool anchored; };
    std::vector<Rule> rules_;
};

}  // namespace cc
