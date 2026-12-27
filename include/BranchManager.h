#pragma once
#include "CommitManager.h"

namespace cc {

// A branch is a small file under refs/ holding one commit id.
class BranchManager {
public:
    explicit BranchManager(const RepositoryManager& repo) : repo_(repo) {}
    static bool isValidName(const std::string& name);
    bool exists(const std::string& name) const;
    std::vector<std::string> list() const;
    std::string tip(const std::string& name) const;  // "" if no commits yet
    std::string headCommit() const { return tip(repo_.currentBranch()); }
    void setTip(const std::string& name, const std::string& commit) const;
    void create(const std::string& name) const;
    void remove(const std::string& name, bool force) const;

private:
    const RepositoryManager& repo_;
};

}  // namespace cc
