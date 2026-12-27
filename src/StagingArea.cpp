#include "StagingArea.h"

#include <sstream>
#include <stdexcept>

#include "HashManager.h"

namespace cc {

StagingArea::StagingArea(const RepositoryManager& repo) : repo_(repo) {
    std::istringstream in(FileManager::readFile(repo.meta() / "index"));
    std::string line;
    while (std::getline(in, line)) {
        if (line.size() < 66 || line[64] != '\t') throw std::runtime_error("repository is damaged: bad index");
        entries_[line.substr(65)] = line.substr(0, 64);
    }
}

void StagingArea::save() const {
    std::string data;
    for (const auto& [path, hash] : entries_) data += hash + '\t' + path + '\n';
    FileManager::writeAtomic(repo_.meta() / "index", data);
}

std::vector<Change> StagingArea::compare(const Snapshot& from, const Snapshot& to) {
    std::map<std::string, Change::Kind> result;
    for (const auto& [path, hash] : to) {
        const auto it = from.find(path);
        if (it == from.end()) result[path] = Change::Kind::Added;
        else if (it->second != hash) result[path] = Change::Kind::Modified;
    }
    for (const auto& entry : from)
        if (!to.count(entry.first)) result[entry.first] = Change::Kind::Deleted;
    std::vector<Change> changes;
    for (const auto& [path, kind] : result) changes.push_back({kind, path});
    return changes;
}

Status StagingArea::status(const Snapshot& head) const {
    Status s;
    s.staged = compare(head, entries_);
    for (const auto& [path, hash] : entries_) {
        const fs::path file = repo_.toAbsolute(path);
        if (!fs::is_regular_file(file)) s.unstaged.push_back({Change::Kind::Deleted, path});
        else if (HashManager::hashFile(file) != hash) s.unstaged.push_back({Change::Kind::Modified, path});
    }
    for (const std::string& path : repo_.listWorkingFiles())
        if (!entries_.count(path)) s.untracked.push_back(path);
    return s;
}

}  // namespace cc
