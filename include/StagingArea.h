#pragma once
#include "RepositoryManager.h"

namespace cc {

struct Change {
    enum class Kind { Added, Modified, Deleted };
    Kind kind;
    std::string path;
};

struct Status {
    std::vector<Change> staged;           // index vs latest commit
    std::vector<Change> unstaged;         // working tree vs index
    std::vector<std::string> untracked;
    bool hasTrackedChanges() const { return !staged.empty() || !unstaged.empty(); }
};

// The index is the full snapshot that the next commit will record.
class StagingArea {
public:
    explicit StagingArea(const RepositoryManager& repo);
    const Snapshot& entries() const { return entries_; }
    void set(const std::string& path, const std::string& hash) { entries_[path] = hash; }
    bool remove(const std::string& path) { return entries_.erase(path) > 0; }
    void reset(const Snapshot& snapshot) { entries_ = snapshot; }
    void save() const;

    Status status(const Snapshot& head) const;
    static std::vector<Change> compare(const Snapshot& from, const Snapshot& to);

private:
    const RepositoryManager& repo_;
    Snapshot entries_;
};

}  // namespace cc
