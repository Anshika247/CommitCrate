#include <filesystem>
#include <iostream>

#include "CommandParser.h"

int main(int argc, char** argv) {
    std::error_code ec;
    const auto cwd = std::filesystem::current_path(ec);
    if (ec) {
        std::cerr << "error: cannot read the current directory\n";
        return 1;
    }
    cc::CommandParser parser(cwd, std::cout, std::cerr);
    return parser.run({argv + 1, argv + argc});
}
