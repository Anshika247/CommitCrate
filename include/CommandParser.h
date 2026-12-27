#pragma once
#include <ostream>
#include <string>
#include <vector>

#include "FileManager.h"

namespace cc {

// Turns command-line arguments into operations. Streams are injected for testing.
class CommandParser {
public:
    CommandParser(fs::path cwd, std::ostream& out, std::ostream& err)
        : cwd_(std::move(cwd)), out_(out), err_(err) {}
    int run(const std::vector<std::string>& args);  // 0 on success, 1 on error

private:
    void dispatch(const std::vector<std::string>& args);
    void add(std::vector<std::string> args);
    void commit(const std::vector<std::string>& args);
    void status();
    void log();
    void diff(const std::vector<std::string>& args);
    void restore(std::vector<std::string> args);
    void checkout(std::vector<std::string> args);
    void branch(const std::vector<std::string>& args);
    void help();

    fs::path cwd_;
    std::ostream& out_;
    std::ostream& err_;
};

}  // namespace cc
