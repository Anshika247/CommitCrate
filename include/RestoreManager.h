#pragma once
#include "StagingArea.h"

namespace cc {

// Makes the working tree match a snapshot, without silently losing user data.
class RestoreManager {
public:
    explicit RestoreManager(const RepositoryManager& repo) : repo_(repo) {}

    // Throws before touching anything if the change is unsafe.
    // With force, every file about to be overwritten or deleted is backed up first;
    // the returned path is that backup folder ("" if nothing needed saving).
    std::string apply(const Snapshot& head, const StagingArea& index, const Snapshot& target, bool force) const;

private:
    const RepositoryManager& repo_;
};

}  // namespace cc
