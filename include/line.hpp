#pragma once
#include <string>
#include <vector>
#include "syntax.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// Line — represents one line of text in the editor buffer
// ─────────────────────────────────────────────────────────────────────────────
struct Line {
    std::string text;               // raw UTF-8 bytes
    std::vector<TokenSpan> tokens;  // syntax highlight cache
    bool dirty = true;              // needs re-highlight

    explicit Line(std::string s = "") : text(std::move(s)) {}

    size_t size() const { return text.size(); }
};
