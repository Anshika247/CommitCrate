#include "RepositoryManager.h"

#include <algorithm>
#include <cctype>
#include <stdexcept>

#include "HashManager.h"

#ifdef _WIN32
#include <windows.h>
#endif

namespace cc {

RepositoryManager RepositoryManager::init(const fs::path& where) {
    RepositoryManager repo(fs::canonical(where));
    if (fs::exists(repo.meta()))
        throw std::runtime_error("a repository already exists at " + repo.meta().u8string());
    for (const char* sub : {"objects", "commits", "refs"}) fs::create_directories(repo.meta() / sub);
    FileManager::writeAtomic(repo.meta() / "HEAD", "main\n");
    FileManager::writeAtomic(repo.meta() / "refs" / "main", "");
    FileManager::writeAtomic(repo.meta() / "index", "");
#ifdef _WIN32
    // The leading dot does not hide a folder on Windows.
    SetFileAttributesW(repo.meta().c_str(), FILE_ATTRIBUTE_HIDDEN);
#endif
    return repo;
}

RepositoryManager RepositoryManager::discover(const fs::path& start) {
    fs::path dir = fs::canonical(start);
    while (true) {
        if (fs::is_directory(dir / kDir)) return RepositoryManager(dir);
        if (dir == dir.parent_path()) break;
        dir = dir.parent_path();
    }
    throw std::runtime_error("not a CommitCrate repository (run 'commitcrate init' first)");
}

std::string RepositoryManager::currentBranch() const {
    std::string name = FileManager::readFile(meta() / "HEAD");
    while (!name.empty() && std::isspace(static_cast<unsigned char>(name.back()))) name.pop_back();
    if (name.empty()) throw std::runtime_error("repository is damaged: HEAD is empty");
    return name;
}

void RepositoryManager::setCurrentBranch(const std::string& name) const {
    FileManager::writeAtomic(meta() / "HEAD", name + "\n");
}

fs::path RepositoryManager::objectPath(const std::string& hash) const {
    return meta() / "objects" / hash;
}

std::string RepositoryManager::storeObject(const fs::path& file) const {
    // Copy first and hash the copy, so the name always matches the stored bytes.
    const fs::path temp = meta() / "objects" / "incoming.tmp";
    fs::remove(temp);
    fs::copy_file(file, temp);
    fs::permissions(temp, fs::perms::owner_write, fs::perm_options::add);
    const std::string hash = HashManager::hashFile(temp);
    const fs::path target = objectPath(hash);
    if (fs::exists(target) && HashManager::hashFile(target) == hash) fs::remove(temp);
    else FileManager::replace(temp, target);
    return hash;
}

void RepositoryManager::verifyObject(const std::string& hash) const {
    const fs::path p = objectPath(hash);
    if (!fs::exists(p) || HashManager::hashFile(p) != hash)
        throw std::runtime_error("repository is damaged: object " + hash + " is missing or corrupt");
}

bool RepositoryManager::isSafeRelative(const std::string& rel) {
    if (rel.empty() || rel.front() == '/' || rel.find('\\') != std::string::npos ||
        rel.find('\n') != std::string::npos) return false;
#ifdef _WIN32
    if (rel.find(':') != std::string::npos) return false;
#endif
    std::size_t start = 0;
    while (start <= rel.size()) {
        std::size_t end = rel.find('/', start);
        if (end == std::string::npos) end = rel.size();
        std::string part = rel.substr(start, end - start);
        std::transform(part.begin(), part.end(), part.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (part.empty() || part == "." || part == ".." || part == kDir) return false;
        start = end + 1;
    }
    return true;
}

fs::path RepositoryManager::toAbsolute(const std::string& rel) const {
    if (!isSafeRelative(rel)) throw std::runtime_error("unsafe path refused: " + rel);
    return root_ / fs::u8path(rel);
}

std::string RepositoryManager::toRelative(const fs::path& absolute) const {
    const fs::path rel = fs::weakly_canonical(absolute).lexically_relative(root_);
    const std::string s = rel.generic_u8string();
    if (s == ".") return "";
    if (s.empty() || *rel.begin() == "..")
        throw std::runtime_error("path is outside the repository: " + absolute.u8string());
    return s;
}

IgnoreRules RepositoryManager::ignoreRules() const {
    IgnoreRules rules;
    rules.addPattern(".git/");
    rules.addPattern("*.cctmp");
    rules.load(root_ / ".commitcrateignore");
    return rules;
}

std::vector<std::string> RepositoryManager::listWorkingFiles() const {
    const IgnoreRules rules = ignoreRules();
    std::vector<std::string> files;
    for (auto it = fs::recursive_directory_iterator(root_); it != fs::recursive_directory_iterator(); ++it) {
        const std::string rel = it->path().lexically_relative(root_).generic_u8string();
        if (it->is_directory()) {
            if (it->path().filename() == kDir || rules.isIgnored(rel + "/x")) it.disable_recursion_pending();
            continue;
        }
        if (it->is_symlink() || !it->is_regular_file()) continue;  // links are not versioned
        if (isSafeRelative(rel) && !rules.isIgnored(rel)) files.push_back(rel);
    }
    std::sort(files.begin(), files.end());
    return files;
}

}  // namespace cc
