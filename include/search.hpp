#pragma once
#include <string>
#include <vector>
#include "line.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// Match — one occurrence of the search query
// ─────────────────────────────────────────────────────────────────────────────
struct Match {
    int row;
    int col_start;  // inclusive byte offset
    int col_end;    // exclusive byte offset
};

// ─────────────────────────────────────────────────────────────────────────────
// SearchEngine — plain-text, case-optional search
// ─────────────────────────────────────────────────────────────────────────────
class SearchEngine {
public:
    std::string query;
    bool case_insensitive = true;

    // Return all matches in the given lines
    std::vector<Match> find_all(const std::vector<Line>& lines) const;

    // Return index of first match at or after (row, col); -1 if none
    int find_next(const std::vector<Match>& matches, int row, int col) const;

    // Return index of last match before (row, col); -1 if none
    int find_prev(const std::vector<Match>& matches, int row, int col) const;

    // Replace occurrences of 'from' in 'line' with 'to'
    // If all=false, replaces only the first occurrence.
    static std::string replace_in_line(
        const std::string& line,
        const std::string& from,
        const std::string& to,
        bool all,
        bool case_insensitive);

private:
    // Case-fold a string to lowercase for comparison
    static std::string to_lower(const std::string& s);
};
