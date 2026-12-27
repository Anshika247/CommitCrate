#include "DiffEngine.h"

#include <algorithm>
#include <cstdint>

namespace cc {

bool DiffEngine::isBinary(const std::string& data) { return data.find('\0') != std::string::npos; }

std::vector<std::string> DiffEngine::splitLines(const std::string& text) {
    std::vector<std::string> lines;
    std::size_t start = 0;
    while (start < text.size()) {
        std::size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        std::string line = text.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(std::move(line));
        start = end + 1;
    }
    return lines;
}

std::string DiffEngine::unified(const std::string& before, const std::string& after, std::size_t context) {
    const auto a = splitLines(before), b = splitLines(after);
    if (a == b) return before == after ? "" : "(only line endings or the final newline differ)\n";

    // Trimming the common start and end keeps the DP table small for typical edits.
    std::size_t pre = 0, post = 0;
    while (pre < a.size() && pre < b.size() && a[pre] == b[pre]) ++pre;
    while (post < a.size() - pre && post < b.size() - pre && a[a.size()-1-post] == b[b.size()-1-post]) ++post;
    const std::size_t n = a.size() - pre - post, m = b.size() - pre - post;
    if ((n + 1) > kMaxCells / (m + 1)) return "(files differ; too many changed lines to display)\n";

    // table[i][j] = LCS length of a's middle from i and b's middle from j.
    std::vector<std::uint32_t> table((n + 1) * (m + 1), 0);
    auto at = [&](std::size_t i, std::size_t j) -> std::uint32_t& { return table[i * (m + 1) + j]; };
    for (std::size_t i = n; i-- > 0;)
        for (std::size_t j = m; j-- > 0;)
            at(i, j) = a[pre+i] == b[pre+j] ? at(i+1, j+1) + 1 : std::max(at(i+1, j), at(i, j+1));

    struct Op { char tag; const std::string* text; };
    std::vector<Op> ops;
    for (std::size_t k = 0; k < pre; ++k) ops.push_back({' ', &a[k]});
    std::size_t i = 0, j = 0;
    while (i < n || j < m) {
        if (i < n && j < m && a[pre+i] == b[pre+j]) { ops.push_back({' ', &a[pre+i]}); ++i; ++j; }
        else if (i < n && (j == m || at(i+1, j) >= at(i, j+1))) ops.push_back({'-', &a[pre + i++]});
        else ops.push_back({'+', &b[pre + j++]});
    }
    for (std::size_t k = a.size() - post; k < a.size(); ++k) ops.push_back({' ', &a[k]});

    std::string out;
    std::size_t oldLine = 1, newLine = 1, pos = 0;
    while (pos < ops.size()) {
        std::size_t first = pos;
        while (first < ops.size() && ops[first].tag == ' ') ++first;
        if (first == ops.size()) break;
        std::size_t last = first;  // merge changes separated by at most 2*context lines
        for (std::size_t k = first + 1; k < ops.size() && k - last <= 2 * context + 1; ++k)
            if (ops[k].tag != ' ') last = k;
        const std::size_t begin = std::max(pos, first >= context ? first - context : 0);
        const std::size_t end = std::min(ops.size(), last + context + 1);
        oldLine += begin - pos;  // skipped lines are all unchanged
        newLine += begin - pos;
        std::size_t oldCount = 0, newCount = 0;
        std::string body;
        for (std::size_t k = begin; k < end; ++k) {
            if (ops[k].tag != '+') ++oldCount;
            if (ops[k].tag != '-') ++newCount;
            body += ops[k].tag + *ops[k].text + '\n';
        }
        out += "@@ -" + std::to_string(oldCount ? oldLine : oldLine - 1) + ',' + std::to_string(oldCount) +
               " +" + std::to_string(newCount ? newLine : newLine - 1) + ',' + std::to_string(newCount) +
               " @@\n" + body;
        oldLine += oldCount;
        newLine += newCount;
        pos = end;
    }
    return out;
}

}  // namespace cc
