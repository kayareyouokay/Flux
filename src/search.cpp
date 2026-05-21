#include "search.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>

// ─────────────────────────────────────────────────────────────────────────────
// Case folding helper
// ─────────────────────────────────────────────────────────────────────────────
std::string SearchEngine::to_lower(const std::string& s) {
    std::string result = s;
    std::transform(result.begin(), result.end(), result.begin(),
                   [](unsigned char c){ return static_cast<char>(std::tolower(c)); });
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// find_all
// ─────────────────────────────────────────────────────────────────────────────
std::vector<Match> SearchEngine::find_all(const std::vector<Line>& lines) const {
    std::vector<Match> results;
    if (query.empty()) return results;

    std::string q = case_insensitive ? to_lower(query) : query;

    for (int row = 0; row < static_cast<int>(lines.size()); row++) {
        const std::string& text = lines[row].text;
        std::string haystack = case_insensitive ? to_lower(text) : text;

        size_t pos = 0;
        while (pos < haystack.size()) {
            size_t found = haystack.find(q, pos);
            if (found == std::string::npos) break;
            Match m;
            m.row       = row;
            m.col_start = static_cast<int>(found);
            m.col_end   = static_cast<int>(found + q.size());
            results.push_back(m);
            pos = found + 1;  // allow overlapping (find again from next char)
        }
    }
    return results;
}

// ─────────────────────────────────────────────────────────────────────────────
// find_next
// ─────────────────────────────────────────────────────────────────────────────
int SearchEngine::find_next(const std::vector<Match>& matches,
                             int row, int col) const {
    if (matches.empty()) return -1;
    for (int i = 0; i < static_cast<int>(matches.size()); i++) {
        const Match& m = matches[i];
        if (m.row > row || (m.row == row && m.col_start >= col)) {
            return i;
        }
    }
    return 0;  // wrap around
}

// ─────────────────────────────────────────────────────────────────────────────
// find_prev
// ─────────────────────────────────────────────────────────────────────────────
int SearchEngine::find_prev(const std::vector<Match>& matches,
                             int row, int col) const {
    if (matches.empty()) return -1;
    for (int i = static_cast<int>(matches.size()) - 1; i >= 0; i--) {
        const Match& m = matches[i];
        if (m.row < row || (m.row == row && m.col_start < col)) {
            return i;
        }
    }
    return static_cast<int>(matches.size()) - 1;  // wrap around
}

// ─────────────────────────────────────────────────────────────────────────────
// replace_in_line
// ─────────────────────────────────────────────────────────────────────────────
std::string SearchEngine::replace_in_line(
    const std::string& line,
    const std::string& from,
    const std::string& to,
    bool all,
    bool ci)
{
    if (from.empty()) return line;

    std::string result;
    std::string needle = ci ? to_lower(from) : from;
    std::string haystack = ci ? to_lower(line) : line;

    size_t pos = 0;
    bool replaced = false;
    while (pos < line.size()) {
        size_t found = haystack.find(needle, pos);
        if (found == std::string::npos) {
            result += line.substr(pos);
            break;
        }
        result += line.substr(pos, found - pos);
        result += to;
        pos = found + from.size();
        if (!all && !replaced) {
            replaced = true;
            result += line.substr(pos);
            break;
        }
    }
    return result;
}
