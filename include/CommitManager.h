#pragma once
#include <ctime>

#include "RepositoryManager.h"

namespace cc {

struct Commit {
    std::string id;
    std::string parent;  // empty for the first commit
    std::time_t time = 0;
    std::string message;
    Snapshot files;
};

// Commits are immutable; the id is the SHA-256 of the serialised commit.
class CommitManager {
public:
    explicit CommitManager(const RepositoryManager& repo) : repo_(repo) {}
    std::string create(const std::string& parent, const std::string& message, const Snapshot& files) const;
    Commit load(const std::string& id) const;
    std::string resolvePrefix(const std::string& prefix) const;  // "" if no match
    std::vector<Commit> history(const std::string& tip) const;   // newest first

private:
    const RepositoryManager& repo_;
};

}  // namespace cc
