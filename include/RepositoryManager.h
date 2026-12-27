#pragma once
#include "FileManager.h"

namespace cc {

// Owns the on-disk layout: discovery, HEAD, the object store and working-tree paths.
class RepositoryManager {
public:
    static constexpr const char* kDir = ".commitcrate";

    static RepositoryManager init(const fs::path& where);
    static RepositoryManager discover(const fs::path& start);  // searches upwards

    const fs::path& root() const { return root_; }
    fs::path meta() const { return root_ / kDir; }

    std::string currentBranch() const;
    void setCurrentBranch(const std::string& name) const;

    // Content-addressed storage: identical content is stored only once.
    std::string storeObject(const fs::path& file) const;
    fs::path objectPath(const std::string& hash) const;
    void verifyObject(const std::string& hash) const;

    fs::path toAbsolute(const std::string& rel) const;
    std::string toRelative(const fs::path& absolute) const;  // "" means the root
    static bool isSafeRelative(const std::string& rel);

    IgnoreRules ignoreRules() const;
    std::vector<std::string> listWorkingFiles() const;  // honours ignore rules

private:
    explicit RepositoryManager(fs::path root) : root_(std::move(root)) {}
    fs::path root_;
};

}  // namespace cc
