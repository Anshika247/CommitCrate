#include <chrono>
#include <fstream>
#include <iostream>
#include <sstream>

#include "BranchManager.h"
#include "CommandParser.h"
#include "DiffEngine.h"
#include "HashManager.h"

namespace fs = std::filesystem;
using namespace cc;

static int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; \
    std::cerr << "FAIL line " << __LINE__ << ": " #x "\n"; } } while (0)

struct Result { int code; std::string text; };

static bool has(const Result& r, const std::string& s) { return r.text.find(s) != std::string::npos; }

static void unitTests() {
    CHECK(HashManager::hashString("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(HashManager::hashString("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(HashManager::hashString("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    CHECK(HashManager::hashString(std::string(1000000, 'a')) ==
          "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    CHECK(DiffEngine::unified("a\nb\n", "a\nb\n").empty());
    CHECK(DiffEngine::unified("a\nb\nc\n", "a\nB\nc\n") == "@@ -1,3 +1,3 @@\n a\n-b\n+B\n c\n");
    CHECK(DiffEngine::unified("", "x\n") == "@@ -0,0 +1,1 @@\n+x\n");
    IgnoreRules rules;
    rules.addPattern("*.log");
    rules.addPattern("build/");
    CHECK(rules.isIgnored("a.log") && rules.isIgnored("x/y.log") && rules.isIgnored("build/out.txt"));
    CHECK(!rules.isIgnored("build") && !rules.isIgnored("a.txt"));
    CHECK(BranchManager::isValidName("feature-1.2"));
    for (const char* bad : {"", "-x", "../x", "a/b", "HEAD", "con", "com1", "x."})
        CHECK(!BranchManager::isValidName(bad));
    CHECK(!RepositoryManager::isSafeRelative("../a"));
    CHECK(!RepositoryManager::isSafeRelative(".CommitCrate/HEAD"));
}

static void workflowTests(const fs::path& dir) {
    auto run = [&](const std::vector<std::string>& args) {
        std::ostringstream out;
        CommandParser parser(dir, out, out);
        const int code = parser.run(args);
        return Result{code, out.str()};
    };
    auto write = [&](const std::string& name, const std::string& text) {
        fs::create_directories((dir / name).parent_path());
        std::ofstream(dir / name, std::ios::binary) << text;
    };
    auto read = [&](const std::string& name) { return FileManager::readFile(dir / name); };
    auto head = [&] { return BranchManager(RepositoryManager::discover(dir)).headCommit(); };

    CHECK(run({"status"}).code == 1);                         // no repository yet
    CHECK(run({"init"}).code == 0);                           // 1
    CHECK(run({"init"}).code == 1);
    CHECK(has(run({"log"}), "No commits yet"));
    CHECK(run({"branch", "early"}).code == 1);
    write("a.txt", "one\n");
    CHECK(has(run({"status"}), "Untracked"));
    CHECK(run({"add", "a.txt"}).code == 0);                   // 2
    CHECK(has(run({"status"}), "new file: a.txt"));
    CHECK(run({"commit", "-m", "first"}).code == 0);          // 3
    const std::string first = head();
    CHECK(run({"commit", "-m", "empty"}).code == 1);
    write("a.txt", "two\n");                                  // 4
    CHECK(has(run({"status"}), "modified: a.txt"));           // 5
    CHECK(has(run({"diff"}), "-one\n+two\n"));
    CHECK(run({"restore", first}).code == 1);                 // refuses to lose edits
    CHECK(read("a.txt") == "two\n");
    CHECK(run({"add", "."}).code == 0);
    CHECK(run({"commit", "-m", "second"}).code == 0);
    const std::string second = head();
    CHECK(has(run({"log"}), "first") && has(run({"log"}), "second"));  // 6
    CHECK(has(run({"diff", first.substr(0, 8), second.substr(0, 8)}), "+two"));
    CHECK(run({"restore", first.substr(0, 8)}).code == 0);    // 7
    CHECK(read("a.txt") == "one\n" && head() == second);
    const Result forced = run({"restore", "HEAD", "--force"});
    CHECK(forced.code == 0 && has(forced, "saved in") && read("a.txt") == "two\n");

    CHECK(run({"branch", "feature"}).code == 0);              // 8
    CHECK(run({"checkout", "feature"}).code == 0);            // 9
    write("sub/b.txt", "feature only\n");
    CHECK(run({"add", "."}).code == 0 && run({"commit", "-m", "on feature"}).code == 0);
    CHECK(run({"checkout", "main"}).code == 0);
    CHECK(!fs::exists(dir / "sub"));
    write("sub/b.txt", "mine, untracked\n");
    CHECK(run({"checkout", "feature"}).code == 1);            // protects untracked file
    CHECK(read("sub/b.txt") == "mine, untracked\n");
    fs::remove_all(dir / "sub");
    CHECK(run({"branch", "-d", "feature"}).code == 1);        // unmerged
    CHECK(run({"branch", "-d", "main"}).code == 1);           // current
    CHECK(run({"branch", "-D", "feature"}).code == 0);

    fs::remove(dir / "a.txt");
    CHECK(has(run({"status"}), "deleted:  a.txt"));
    CHECK(run({"add", "a.txt"}).code == 0 && has(run({"status"}), "Staged"));
    CHECK(run({"restore", "HEAD", "-f"}).code == 0 && read("a.txt") == "two\n");

    write(".commitcrateignore", "*.log\n");
    write("x.log", "noise");
    CHECK(!has(run({"status"}), "x.log"));
    CHECK(run({"add", "x.log"}).code == 1);

    write("c1.txt", "same");
    write("c2.txt", "same");
    CHECK(run({"add", "c1.txt", "c2.txt"}).code == 0);        // identical content, one object
    CHECK(fs::exists(RepositoryManager::discover(dir).objectPath(HashManager::hashString("same"))));

    CHECK(run({"frobnicate"}).code == 1);                     // 10
    CHECK(run({"commit"}).code == 1);
    CHECK(run({"add", "missing.txt"}).code == 1);
    CHECK(run({"add", "../outside"}).code == 1);
    CHECK(run({"checkout", "nope"}).code == 1);
    CHECK(run({"restore", "zzzz"}).code == 1);

    // A corrupted object is detected before any file is changed.
    write("a.txt", "three\n");
    std::ofstream(RepositoryManager::discover(dir).objectPath(HashManager::hashString("one\n"))) << "bad";
    CHECK(run({"restore", first, "-f"}).code == 1 && read("a.txt") == "three\n");
}

int main() {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    const fs::path dir = fs::temp_directory_path() / ("commitcrate_test_" + std::to_string(stamp));
    try {
        fs::create_directories(dir);
        unitTests();
        workflowTests(dir);
    } catch (const std::exception& e) {
        std::cerr << "unexpected exception: " << e.what() << '\n';
        ++failures;
    }
    std::error_code ec;
    fs::remove_all(dir, ec);
    std::cout << checks - failures << '/' << checks << " checks passed\n";
    return failures == 0 ? 0 : 1;
}
