#include "BranchManager.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace cc {
namespace {
std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
}  // namespace

bool BranchManager::isValidName(const std::string& name) {
    if (name.empty() || name.size() > 100 || name.front() == '-' || name.front() == '.' || name.back() == '.')
        return false;
    for (unsigned char c : name)
        if (!(std::isalnum(c) && c < 128) && c != '-' && c != '_' && c != '.') return false;
    const std::string stem = lower(name.substr(0, name.find('.')));
    if (stem == "head" || stem == "con" || stem == "nul" || stem == "aux" || stem == "prn") return false;
    // Device names reserved by Windows.
    if (stem.size() == 4 && (stem.rfind("com", 0) == 0 || stem.rfind("lpt", 0) == 0) &&
        std::isdigit(static_cast<unsigned char>(stem[3]))) return false;
    return lower(name).find(".cctmp") == std::string::npos;
}

std::vector<std::string> BranchManager::list() const {
    std::vector<std::string> names;
    for (const auto& entry : fs::directory_iterator(repo_.meta() / "refs")) {
        const std::string name = entry.path().filename().string();
        if (isValidName(name)) names.push_back(name);
    }
    std::sort(names.begin(), names.end());
    return names;
}

bool BranchManager::exists(const std::string& name) const {
    const auto names = list();
    return std::find(names.begin(), names.end(), name) != names.end();
}

std::string BranchManager::tip(const std::string& name) const {
    if (!exists(name)) throw std::runtime_error("no such branch: " + name);
    std::string id = FileManager::readFile(repo_.meta() / "refs" / name);
    while (!id.empty() && std::isspace(static_cast<unsigned char>(id.back()))) id.pop_back();
    return id;
}

void BranchManager::setTip(const std::string& name, const std::string& commit) const {
    FileManager::writeAtomic(repo_.meta() / "refs" / name, commit + "\n");
}

void BranchManager::create(const std::string& name) const {
    if (!isValidName(name))
        throw std::runtime_error("invalid branch name '" + name + "' (use letters, digits, - _ .)");
    for (const std::string& other : list())  // Windows file names ignore case
        if (lower(other) == lower(name)) throw std::runtime_error("branch already exists: " + other);
    const std::string head = headCommit();
    if (head.empty()) throw std::runtime_error("make a commit before creating a branch");
    setTip(name, head);
}

void BranchManager::remove(const std::string& name, bool force) const {
    const std::string target = tip(name);
    if (name == repo_.currentBranch()) throw std::runtime_error("cannot delete the current branch");
    if (!force && !target.empty()) {
        const auto history = CommitManager(repo_).history(headCommit());
        const bool merged = std::any_of(history.begin(), history.end(),
                                        [&](const Commit& c) { return c.id == target; });
        if (!merged)
            throw std::runtime_error("branch '" + name + "' has commits not in the current branch; use -D to delete anyway");
    }
    fs::remove(repo_.meta() / "refs" / name);
}

}  // namespace cc
