#include "RestoreManager.h"

#include <chrono>
#include <set>
#include <stdexcept>

#include "HashManager.h"

namespace cc {

std::string RestoreManager::apply(const Snapshot& head, const StagingArea& index, const Snapshot& target,
                                  bool force) const {
    if (!force && index.status(head).hasTrackedChanges())
        throw std::runtime_error("you have uncommitted changes; commit them first, or use --force "
                                 "(a backup is made)");

    std::set<std::string> removals;
    for (const Snapshot* tracked : {&head, &index.entries()})
        for (const auto& entry : *tracked)
            if (!target.count(entry.first) && fs::is_regular_file(repo_.toAbsolute(entry.first)))
                removals.insert(entry.first);

    std::vector<std::string> writes;
    for (const auto& [path, hash] : target) {
        const fs::path file = repo_.toAbsolute(path);
        // Never write through a link: it could lead outside the repository.
        std::string prefix;
        for (const auto& part : fs::u8path(path)) {
            prefix += (prefix.empty() ? "" : "/") + part.u8string();
            const fs::path p = repo_.toAbsolute(prefix);
            if (fs::is_symlink(p)) throw std::runtime_error("symbolic link is in the way: " + prefix);
            if (prefix != path && fs::exists(p) && !fs::is_directory(p) && !removals.count(prefix))
                throw std::runtime_error("a file is in the way of a folder: " + prefix + " (move it first)");
        }
        if (fs::is_directory(file)) {
            for (const auto& e : fs::recursive_directory_iterator(file))
                if (!e.is_directory() && !removals.count(repo_.toRelative(e.path())))
                    throw std::runtime_error("a folder with other files is in the way: " + path);
        }
        const bool present = fs::is_regular_file(file);
        if (present && HashManager::hashFile(file) == hash) continue;
        if (present && !force && !index.entries().count(path) && !head.count(path))
            throw std::runtime_error("untracked file would be overwritten: " + path +
                                     " (move it, or use --force)");
        repo_.verifyObject(hash);
        writes.push_back(path);
    }

    std::string backup;
    if (force) {
        const auto stamp = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::system_clock::now().time_since_epoch()).count();
        const fs::path dir = repo_.meta() / "backup" / std::to_string(stamp);
        std::set<std::string> atRisk = removals;
        atRisk.insert(writes.begin(), writes.end());
        for (const std::string& path : atRisk) {
            if (!fs::is_regular_file(repo_.toAbsolute(path))) continue;
            FileManager::copyAtomic(repo_.toAbsolute(path), dir / fs::u8path(path));
            backup = dir.u8string();
        }
    }

    for (const std::string& path : removals) {
        fs::path file = repo_.toAbsolute(path);
        fs::remove(file);
        for (file = file.parent_path(); file != repo_.root() && fs::is_empty(file); file = file.parent_path())
            fs::remove(file);
    }
    for (const std::string& path : writes) {
        const fs::path file = repo_.toAbsolute(path);
        if (fs::is_directory(file)) fs::remove_all(file);  // verified above: holds no files
        FileManager::copyAtomic(repo_.objectPath(target.at(path)), file);
    }
    return backup;
}

}  // namespace cc
