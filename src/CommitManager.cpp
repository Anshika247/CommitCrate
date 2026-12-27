#include "CommitManager.h"

#include <sstream>
#include <stdexcept>

#include "HashManager.h"

namespace cc {
namespace {
std::string escape(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\\') out += "\\\\";
        else if (c == '\n') out += "\\n";
        else out += c;
    }
    return out;
}

std::string unescape(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\\' && i + 1 < s.size()) out += s[++i] == 'n' ? '\n' : s[i];
        else out += s[i];
    }
    return out;
}
}  // namespace

std::string CommitManager::create(const std::string& parent, const std::string& message,
                                  const Snapshot& files) const {
    std::ostringstream out;
    out << "parent " << (parent.empty() ? "-" : parent) << '\n'
        << "time " << static_cast<long long>(std::time(nullptr)) << '\n'
        << "message " << escape(message) << '\n';
    for (const auto& [path, hash] : files) out << "file " << hash << ' ' << path << '\n';
    const std::string data = out.str();
    const std::string id = HashManager::hashString(data);
    FileManager::writeAtomic(repo_.meta() / "commits" / id, data);
    return id;
}

Commit CommitManager::load(const std::string& id) const {
    const fs::path file = repo_.meta() / "commits" / id;
    if (!fs::exists(file)) throw std::runtime_error("unknown commit: " + id);
    const std::string data = FileManager::readFile(file);
    if (HashManager::hashString(data) != id)
        throw std::runtime_error("repository is damaged: commit " + id + " is corrupt");
    Commit c;
    c.id = id;
    std::istringstream in(data);
    std::string line;
    while (std::getline(in, line)) {
        if (line.rfind("parent ", 0) == 0) c.parent = line.substr(7) == "-" ? "" : line.substr(7);
        else if (line.rfind("time ", 0) == 0) c.time = static_cast<std::time_t>(std::stoll(line.substr(5)));
        else if (line.rfind("message ", 0) == 0) c.message = unescape(line.substr(8));
        else if (line.rfind("file ", 0) == 0 && line.size() > 70) c.files[line.substr(70)] = line.substr(5, 64);
    }
    return c;
}

std::string CommitManager::resolvePrefix(const std::string& prefix) const {
    if (prefix.size() < 4 || prefix.find_first_not_of("0123456789abcdef") != std::string::npos) return "";
    std::string match;
    for (const auto& entry : fs::directory_iterator(repo_.meta() / "commits")) {
        const std::string name = entry.path().filename().string();
        if (name.size() != 64 || name.rfind(prefix, 0) != 0) continue;
        if (!match.empty()) throw std::runtime_error("ambiguous commit id '" + prefix + "', type more characters");
        match = name;
    }
    return match;
}

std::vector<Commit> CommitManager::history(const std::string& tip) const {
    std::vector<Commit> commits;
    for (std::string id = tip; !id.empty(); id = commits.back().parent) commits.push_back(load(id));
    return commits;
}

}  // namespace cc
