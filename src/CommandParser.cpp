#include "CommandParser.h"

#include <algorithm>
#include <ctime>
#include <iomanip>
#include <set>
#include <stdexcept>

#include "BranchManager.h"
#include "DiffEngine.h"
#include "HashManager.h"
#include "RestoreManager.h"

namespace cc {
namespace {
using Args = std::vector<std::string>;

bool takeFlag(Args& args, const std::string& a, const std::string& b) {
    const auto before = args.size();
    args.erase(std::remove_if(args.begin(), args.end(), [&](const std::string& s) { return s == a || s == b; }),
               args.end());
    return args.size() != before;
}

void require(bool ok, const std::string& usage) {
    if (!ok) throw std::runtime_error("usage: commitcrate " + usage);
}

std::string shortId(const std::string& id) { return id.substr(0, 8); }

Snapshot filesOf(const CommitManager& commits, const std::string& id) {
    return id.empty() ? Snapshot{} : commits.load(id).files;
}

std::string resolve(const RepositoryManager& repo, const std::string& rev) {
    const BranchManager branches(repo);
    std::string id;
    if (rev == "HEAD") id = branches.headCommit();
    else if (branches.exists(rev)) id = branches.tip(rev);
    else id = CommitManager(repo).resolvePrefix(rev);
    if (id.empty()) throw std::runtime_error("unknown commit '" + rev + "' (see 'commitcrate log')");
    return id;
}

// Use the spelling stored on disk, so FILE.TXT and file.txt are one entry on Windows.
std::string diskSpelling(const fs::path& root, const std::string& rel) {
    fs::path current = root;
    std::string result;
    for (const auto& part : fs::u8path(rel)) {
        fs::path name = part;
        if (fs::exists(current / part)) {
            bool exact = false;
            fs::path alias;
            for (const auto& e : fs::directory_iterator(current)) {
                if (e.path().filename() == part) { exact = true; break; }
                std::error_code ec;
                if (fs::equivalent(e.path(), current / part, ec)) alias = e.path().filename();
            }
            if (!exact && !alias.empty()) name = alias;
        }
        current /= name;
        result += (result.empty() ? "" : "/") + name.u8string();
    }
    return result;
}

const char* label(Change::Kind k) {
    switch (k) {
        case Change::Kind::Added: return "new file: ";
        case Change::Kind::Modified: return "modified: ";
        default: return "deleted:  ";
    }
}
}  // namespace

int CommandParser::run(const Args& args) {
    try {
        dispatch(args);
        return 0;
    } catch (const std::exception& e) {
        err_ << "error: " << e.what() << '\n';
        return 1;
    }
}

void CommandParser::dispatch(const Args& args) {
    if (args.empty() || args[0] == "help" || args[0] == "--help" || args[0] == "-h") return help();
    const std::string cmd = args[0];
    const Args rest(args.begin() + 1, args.end());
    if (cmd == "init") {
        require(rest.empty(), "init");
        const auto repo = RepositoryManager::init(cwd_);
        out_ << "Initialized empty CommitCrate repository in " << repo.meta().u8string() << '\n';
    } else if (cmd == "add") add(rest);
    else if (cmd == "commit") commit(rest);
    else if (cmd == "status") { require(rest.empty(), "status"); status(); }
    else if (cmd == "log") { require(rest.empty(), "log"); log(); }
    else if (cmd == "diff") diff(rest);
    else if (cmd == "restore") restore(rest);
    else if (cmd == "checkout") checkout(rest);
    else if (cmd == "branch") branch(rest);
    else throw std::runtime_error("unknown command '" + cmd + "' (try 'commitcrate help')");
}

void CommandParser::add(Args args) {
    const bool force = takeFlag(args, "-f", "--force");
    require(!args.empty(), "add [-f] <file|folder|.>...");
    const auto repo = RepositoryManager::discover(cwd_);
    StagingArea index(repo);
    const IgnoreRules rules = repo.ignoreRules();
    std::set<std::string> present, gone;

    for (const std::string& arg : args) {
        const fs::path given(arg);
        const fs::path absolute = given.is_absolute() ? given : cwd_ / given;
        if (fs::is_symlink(absolute)) throw std::runtime_error("symbolic links are not supported: " + arg);
        const std::string rel = diskSpelling(repo.root(), repo.toRelative(absolute));
        if (!rel.empty() && !RepositoryManager::isSafeRelative(rel))
            throw std::runtime_error("this path cannot be added: " + arg);

        if (fs::is_directory(absolute)) {
            const std::string prefix = rel.empty() ? "" : rel + "/";
            for (const std::string& f : repo.listWorkingFiles())
                if (f.rfind(prefix, 0) == 0) present.insert(f);
            for (const auto& entry : index.entries())  // tracked files: updates and deletions
                if (entry.first.rfind(prefix, 0) == 0)
                    (fs::is_regular_file(repo.toAbsolute(entry.first)) ? present : gone).insert(entry.first);
        } else if (fs::is_regular_file(absolute)) {
            if (!force && !index.entries().count(rel) && rules.isIgnored(rel))
                throw std::runtime_error(arg + " is ignored (use add -f to add it anyway)");
            present.insert(rel);
        } else if (index.entries().count(rel)) {
            gone.insert(rel);
        } else {
            throw std::runtime_error("no such file: " + arg);
        }
    }
    for (const std::string& path : gone) index.remove(path);
    for (const std::string& path : present) index.set(path, repo.storeObject(repo.toAbsolute(path)));
    index.save();
}

void CommandParser::commit(const Args& args) {
    require(args.size() == 2 && args[0] == "-m", "commit -m \"message\"");
    const std::string& message = args[1];
    if (message.find_first_not_of(" \t\r\n") == std::string::npos)
        throw std::runtime_error("commit message cannot be empty");
    const auto repo = RepositoryManager::discover(cwd_);
    const CommitManager commits(repo);
    const BranchManager branches(repo);
    const StagingArea index(repo);
    const std::string parent = branches.headCommit();
    const auto changes = StagingArea::compare(filesOf(commits, parent), index.entries());
    if (changes.empty()) throw std::runtime_error("nothing to commit (use 'commitcrate add' first)");
    const std::string id = commits.create(parent, message, index.entries());
    branches.setTip(repo.currentBranch(), id);
    out_ << '[' << repo.currentBranch() << ' ' << shortId(id) << "] " << message << '\n'
         << ' ' << changes.size() << " file(s) changed\n";
}

void CommandParser::status() {
    const auto repo = RepositoryManager::discover(cwd_);
    const CommitManager commits(repo);
    const std::string head = BranchManager(repo).headCommit();
    const Status s = StagingArea(repo).status(filesOf(commits, head));
    out_ << "On branch " << repo.currentBranch() << '\n';
    if (head.empty()) out_ << "No commits yet\n";
    auto section = [&](const char* title, const std::vector<Change>& changes) {
        if (changes.empty()) return;
        out_ << '\n' << title << ":\n";
        for (const Change& c : changes) out_ << "  " << label(c.kind) << c.path << '\n';
    };
    section("Staged for commit", s.staged);
    section("Not staged", s.unstaged);
    if (!s.untracked.empty()) {
        out_ << "\nUntracked files:\n";
        for (const auto& p : s.untracked) out_ << "  " << p << '\n';
    }
    if (!s.hasTrackedChanges() && s.untracked.empty()) out_ << "Nothing to commit, working tree clean\n";
}

void CommandParser::log() {
    const auto repo = RepositoryManager::discover(cwd_);
    const auto history = CommitManager(repo).history(BranchManager(repo).headCommit());
    if (history.empty()) out_ << "No commits yet\n";
    for (const Commit& c : history) {
        out_ << "commit " << c.id << '\n'
             << "Parent:  " << (c.parent.empty() ? "(none)" : shortId(c.parent)) << '\n'
             << "Date:    " << std::put_time(std::localtime(&c.time), "%Y-%m-%d %H:%M:%S") << '\n'
             << "Files:   " << c.files.size() << "\n\n    " << c.message << "\n\n";
    }
}

// diff            : latest commit vs working files
// diff A          : commit A vs working files
// diff A B        : commit A vs commit B
void CommandParser::diff(const Args& args) {
    require(args.size() <= 2, "diff [commit] [commit]");
    const auto repo = RepositoryManager::discover(cwd_);
    const CommitManager commits(repo);
    const std::string from = args.empty() ? BranchManager(repo).headCommit() : resolve(repo, args[0]);
    const Snapshot before = filesOf(commits, from);
    const bool working = args.size() < 2;
    Snapshot after;
    if (working) {
        std::set<std::string> paths;
        for (const auto& p : repo.listWorkingFiles()) paths.insert(p);
        for (const auto& e : before) paths.insert(e.first);
        const StagingArea index(repo);
        for (const auto& e : index.entries()) paths.insert(e.first);
        for (const auto& p : paths)
            if (fs::is_regular_file(repo.toAbsolute(p))) after[p] = HashManager::hashFile(repo.toAbsolute(p));
    } else {
        after = filesOf(commits, resolve(repo, args[1]));
    }

    for (const Change& c : StagingArea::compare(before, after)) {
        out_ << "--- " << (c.kind == Change::Kind::Added ? "/dev/null" : "a/" + c.path) << '\n'
             << "+++ " << (c.kind == Change::Kind::Deleted ? "/dev/null" : "b/" + c.path) << '\n';
        fs::path oldFile, newFile;
        if (before.count(c.path)) oldFile = repo.objectPath(before.at(c.path));
        if (after.count(c.path))
            newFile = working ? repo.toAbsolute(c.path) : repo.objectPath(after.at(c.path));
        const auto tooBig = [](const fs::path& p) { return !p.empty() && fs::file_size(p) > DiffEngine::kMaxBytes; };
        if (tooBig(oldFile) || tooBig(newFile)) { out_ << "(large file differs; line diff skipped)\n"; continue; }
        const std::string a = oldFile.empty() ? "" : FileManager::readFile(oldFile);
        const std::string b = newFile.empty() ? "" : FileManager::readFile(newFile);
        if (DiffEngine::isBinary(a) || DiffEngine::isBinary(b)) out_ << "(binary file differs)\n";
        else out_ << DiffEngine::unified(a, b);
    }
}

void CommandParser::restore(Args args) {
    const bool force = takeFlag(args, "-f", "--force");
    require(args.size() == 1, "restore <commit> [--force]");
    const auto repo = RepositoryManager::discover(cwd_);
    const CommitManager commits(repo);
    const std::string id = resolve(repo, args[0]);
    const Snapshot target = commits.load(id).files;
    StagingArea index(repo);
    const std::string backup =
        RestoreManager(repo).apply(filesOf(commits, BranchManager(repo).headCommit()), index, target, force);
    index.reset(target);
    index.save();
    out_ << "Restored files from commit " << shortId(id) << " (branch and history unchanged)\n";
    if (!backup.empty()) out_ << "Previous versions saved in " << backup << '\n';
}

void CommandParser::checkout(Args args) {
    const bool force = takeFlag(args, "-f", "--force");
    require(args.size() == 1, "checkout <branch> [--force]");
    const auto repo = RepositoryManager::discover(cwd_);
    const CommitManager commits(repo);
    const BranchManager branches(repo);
    const std::string& name = args[0];
    const std::string tip = branches.tip(name);  // throws for unknown branches
    if (name == repo.currentBranch()) { out_ << "Already on " << name << '\n'; return; }
    const Snapshot target = filesOf(commits, tip);
    StagingArea index(repo);
    const std::string backup =
        RestoreManager(repo).apply(filesOf(commits, branches.headCommit()), index, target, force);
    index.reset(target);
    index.save();
    repo.setCurrentBranch(name);
    out_ << "Switched to branch " << name << '\n';
    if (!backup.empty()) out_ << "Previous versions saved in " << backup << '\n';
}

void CommandParser::branch(const Args& args) {
    const auto repo = RepositoryManager::discover(cwd_);
    const BranchManager branches(repo);
    if (args.empty()) {
        for (const auto& name : branches.list())
            out_ << (name == repo.currentBranch() ? "* " : "  ") << name << '\n';
    } else if (args[0] == "-d" || args[0] == "-D") {
        require(args.size() == 2, "branch -d|-D <name>");
        branches.remove(args[1], args[0] == "-D");
        out_ << "Deleted branch " << args[1] << '\n';
    } else {
        require(args.size() == 1, "branch [name | -d name | -D name]");
        branches.create(args[0]);
        out_ << "Created branch " << args[0] << '\n';
    }
}

void CommandParser::help() {
    out_ << "CommitCrate - Every change has a history.\n\n"
            "usage: commitcrate <command>\n\n"
            "  init                           create a repository here\n"
            "  add [-f] <file|folder|.>...    stage files (and deletions)\n"
            "  commit -m \"message\"            save a snapshot of staged files\n"
            "  status                         show staged, changed and untracked files\n"
            "  log                            show history of the current branch\n"
            "  diff [commit] [commit]         compare commits or working files\n"
            "  restore <commit> [--force]     bring back files from a commit\n"
            "  branch [name]                  list or create branches\n"
            "  branch -d|-D <name>            delete a branch (-D: even if unmerged)\n"
            "  checkout <branch> [--force]    switch branches\n"
            "  help                           show this text\n\n"
            "A commit can be a branch name, HEAD, or the first 4+ characters of its id.\n";
}

}  // namespace cc
