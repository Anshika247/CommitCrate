#include "FileManager.h"

#include <fstream>
#include <iterator>
#include <stdexcept>

#ifdef _WIN32
#include <windows.h>
#endif

namespace cc {

std::string FileManager::readFile(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    if (!in) throw std::runtime_error("cannot read file: " + file.u8string());
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void FileManager::replace(const fs::path& from, const fs::path& to) {
#ifdef _WIN32
    // std::filesystem::rename cannot be relied on to overwrite on every MinGW version.
    if (!MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING))
        throw std::runtime_error("cannot write (is the file open or read-only?): " + to.u8string());
#else
    fs::rename(from, to);
#endif
}

void FileManager::writeAtomic(const fs::path& file, const std::string& content) {
    if (file.has_parent_path()) fs::create_directories(file.parent_path());
    fs::path temp = file;
    temp += ".cctmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.close();
        if (!out) throw std::runtime_error("cannot write file: " + file.u8string());
    }
    replace(temp, file);
}

void FileManager::copyAtomic(const fs::path& from, const fs::path& to) {
    if (to.has_parent_path()) fs::create_directories(to.parent_path());
    fs::path temp = to;
    temp += ".cctmp";
    fs::remove(temp);
    fs::copy_file(from, temp);
    replace(temp, to);
}

void IgnoreRules::addPattern(std::string p) {
    while (!p.empty() && (p.back() == '\r' || p.back() == ' ' || p.back() == '\t')) p.pop_back();
    if (p.empty() || p[0] == '#') return;
    Rule rule{p, false, false};
    if (rule.pattern.back() == '/') { rule.dirOnly = true; rule.pattern.pop_back(); }
    if (!rule.pattern.empty() && rule.pattern.front() == '/') { rule.anchored = true; rule.pattern.erase(0, 1); }
    if (rule.pattern.find('/') != std::string::npos) rule.anchored = true;
    if (!rule.pattern.empty()) rules_.push_back(rule);
}

void IgnoreRules::load(const fs::path& file) {
    std::ifstream in(file);
    std::string line;
    while (std::getline(in, line)) addPattern(line);
}

// '*' matches any run of characters except '/', '?' matches one such character.
bool IgnoreRules::wildcardMatch(const std::string& p, const std::string& t) {
    std::vector<char> prev(t.size() + 1, 0), cur(t.size() + 1, 0);
    prev[0] = 1;
    for (char pc : p) {
        cur[0] = prev[0] && pc == '*';
        for (std::size_t j = 1; j <= t.size(); ++j) {
            if (pc == '*') cur[j] = prev[j] || (cur[j-1] && t[j-1] != '/');
            else cur[j] = prev[j-1] && (pc == t[j-1] || (pc == '?' && t[j-1] != '/'));
        }
        prev = cur;
    }
    return prev[t.size()] != 0;
}

bool IgnoreRules::isIgnored(const std::string& rel) const {
    for (const Rule& r : rules_) {
        std::size_t start = 0;
        while (start <= rel.size()) {
            std::size_t end = rel.find('/', start);
            const bool isDir = end != std::string::npos;
            if (!isDir) end = rel.size();
            if (!r.dirOnly || isDir) {
                const std::string candidate =
                    r.anchored ? rel.substr(0, end) : rel.substr(start, end - start);
                if (wildcardMatch(r.pattern, candidate)) return true;
            }
            start = end + 1;
        }
    }
    return false;
}

}  // namespace cc
