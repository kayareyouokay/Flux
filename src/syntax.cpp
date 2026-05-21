#include "syntax.hpp"
#include "languages/markdown_lang.hpp"

#include <cctype>
#include <algorithm>
#include <cstring>

// ─────────────────────────────────────────────────────────────────────────────
// Helper: add a span (merge adjacent spans of same color)
// ─────────────────────────────────────────────────────────────────────────────
static void add_span(std::vector<TokenSpan>& spans, int start, int end, TokenColor color) {
    if (start >= end) return;
    if (!spans.empty() && spans.back().color == color && spans.back().end == start) {
        spans.back().end = end;
    } else {
        spans.push_back({start, end, color});
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Markdown-specific tokenizer
// ─────────────────────────────────────────────────────────────────────────────
static std::vector<TokenSpan> tokenize_markdown(const std::string& line) {
    std::vector<TokenSpan> spans;
    int n = static_cast<int>(line.size());
    if (n == 0) return spans;

    // Headings: lines starting with # (one or more)
    if (line[0] == '#') {
        add_span(spans, 0, n, TokenColor::Keyword);
        return spans;
    }

    // Blockquote: lines starting with >
    if (line[0] == '>') {
        add_span(spans, 0, n, TokenColor::Comment);
        return spans;
    }

    // List items: lines starting with - * + or numbers
    if (line[0] == '-' || line[0] == '*' || line[0] == '+') {
        add_span(spans, 0, 1, TokenColor::Operator);
        add_span(spans, 1, n, TokenColor::Normal);
        return spans;
    }

    // Code fence: lines starting with ```
    if (n >= 3 && line[0] == '`' && line[1] == '`' && line[2] == '`') {
        add_span(spans, 0, n, TokenColor::Number);
        return spans;
    }

    // Horizontal rule: --- or ***
    if (n >= 3 && (line[0] == '-' || line[0] == '*')) {
        bool all_same = true;
        for (int i = 0; i < n && all_same; i++) {
            if (line[i] != line[0] && line[i] != ' ') all_same = false;
        }
        if (all_same) {
            add_span(spans, 0, n, TokenColor::Operator);
            return spans;
        }
    }

    // Inline: scan for `code`, **bold**, *italic*, [link](url)
    int i = 0;
    while (i < n) {
        // Inline code: backtick
        if (line[i] == '`') {
            int start = i++;
            while (i < n && line[i] != '`') i++;
            if (i < n) i++;  // closing backtick
            add_span(spans, start, i, TokenColor::Number);
            continue;
        }

        // Bold: **...**  or  __...__
        if (i + 1 < n && ((line[i] == '*' && line[i+1] == '*') ||
                            (line[i] == '_' && line[i+1] == '_'))) {
            char delim = line[i];
            int start = i;
            i += 2;
            while (i + 1 < n && !(line[i] == delim && line[i+1] == delim)) i++;
            if (i + 1 < n) i += 2;
            add_span(spans, start, i, TokenColor::String);
            continue;
        }

        // Italic: *...* or _..._  (single)
        if (line[i] == '*' || line[i] == '_') {
            char delim = line[i];
            int start = i++;
            while (i < n && line[i] != delim) i++;
            if (i < n) i++;
            add_span(spans, start, i, TokenColor::Type);
            continue;
        }

        // Link: [text](url)
        if (line[i] == '[') {
            int start = i++;
            while (i < n && line[i] != ']') i++;
            if (i < n && i + 1 < n && line[i+1] == '(') {
                i++;  // skip ]
                i++;  // skip (
                while (i < n && line[i] != ')') i++;
                if (i < n) i++;
                add_span(spans, start, i, TokenColor::Type);
            } else {
                add_span(spans, start, i, TokenColor::Normal);
            }
            continue;
        }

        add_span(spans, i, i + 1, TokenColor::Normal);
        i++;
    }

    return spans;
}

// ─────────────────────────────────────────────────────────────────────────────
// JSON-specific tokenizer
// ─────────────────────────────────────────────────────────────────────────────
static std::vector<TokenSpan> tokenize_json(const std::string& line) {
    std::vector<TokenSpan> spans;
    int n = static_cast<int>(line.size());
    int i = 0;

    while (i < n) {
        // Skip whitespace
        if (std::isspace(static_cast<unsigned char>(line[i]))) {
            add_span(spans, i, i + 1, TokenColor::Normal);
            i++;
            continue;
        }

        // String
        if (line[i] == '"') {
            int start = i++;
            while (i < n) {
                if (line[i] == '\\') { i += 2; continue; }
                if (line[i] == '"')  { i++; break; }
                i++;
            }
            // Check if this string is a key (followed by colon after optional whitespace)
            int j = i;
            while (j < n && std::isspace(static_cast<unsigned char>(line[j]))) j++;
            if (j < n && line[j] == ':') {
                add_span(spans, start, i, TokenColor::Type);
            } else {
                add_span(spans, start, i, TokenColor::String);
            }
            continue;
        }

        // Number
        if (std::isdigit(static_cast<unsigned char>(line[i])) ||
            (line[i] == '-' && i + 1 < n &&
             std::isdigit(static_cast<unsigned char>(line[i+1])))) {
            int start = i;
            if (line[i] == '-') i++;
            while (i < n && (std::isdigit(static_cast<unsigned char>(line[i])) ||
                              line[i] == '.' || line[i] == 'e' || line[i] == 'E' ||
                              line[i] == '+' || line[i] == '-'))
                i++;
            add_span(spans, start, i, TokenColor::Number);
            continue;
        }

        // Keywords: true, false, null
        if (std::isalpha(static_cast<unsigned char>(line[i]))) {
            int start = i;
            while (i < n && std::isalpha(static_cast<unsigned char>(line[i]))) i++;
            std::string word = line.substr(start, i - start);
            if (word == "true" || word == "false" || word == "null") {
                add_span(spans, start, i, TokenColor::Keyword);
            } else {
                add_span(spans, start, i, TokenColor::Normal);
            }
            continue;
        }

        // Punctuation
        add_span(spans, i, i + 1, TokenColor::Operator);
        i++;
    }
    return spans;
}

// ─────────────────────────────────────────────────────────────────────────────
// SyntaxHighlighter::tokenize — main dispatcher
// ─────────────────────────────────────────────────────────────────────────────
std::vector<TokenSpan> SyntaxHighlighter::tokenize(
    const std::string& line,
    bool in_block_comment,
    bool& out_in_block_comment) const
{
    out_in_block_comment = in_block_comment;
    std::vector<TokenSpan> spans;

    if (!lang_) {
        // No language — everything is Normal
        if (!line.empty()) add_span(spans, 0, static_cast<int>(line.size()), TokenColor::Normal);
        return spans;
    }

    // Special-case Markdown and JSON
    if (lang_->name == "Markdown") {
        return tokenize_markdown(line);
    }
    if (lang_->name == "JSON") {
        return tokenize_json(line);
    }

    int n = static_cast<int>(line.size());
    int i = 0;

    // ── If we start inside a block comment ───────────────────────────────
    if (in_block_comment && !lang_->block_comment_close.empty()) {
        size_t end = line.find(lang_->block_comment_close, 0);
        if (end == std::string::npos) {
            // Whole line is a comment
            add_span(spans, 0, n, TokenColor::Comment);
            out_in_block_comment = true;
            return spans;
        } else {
            int close_end = static_cast<int>(end) +
                            static_cast<int>(lang_->block_comment_close.size());
            add_span(spans, 0, close_end, TokenColor::Comment);
            i = close_end;
            out_in_block_comment = false;
        }
    }

    // ── Main scan loop ─────────────────────────────────────────────────────
    while (i < n) {
        // Preprocessor: # at start of line (only for C/C++)
        if (lang_->has_preprocessor && i == 0 && line[0] == '#') {
            add_span(spans, 0, n, TokenColor::Preprocessor);
            return spans;
        }

        // Block comment open
        if (!lang_->block_comment_open.empty()) {
            size_t bco_len = lang_->block_comment_open.size();
            if (static_cast<size_t>(n - i) >= bco_len &&
                line.substr(i, bco_len) == lang_->block_comment_open) {
                // Find close
                size_t close = line.find(lang_->block_comment_close, i + bco_len);
                if (close == std::string::npos) {
                    add_span(spans, i, n, TokenColor::Comment);
                    out_in_block_comment = true;
                    return spans;
                } else {
                    int close_end = static_cast<int>(close) +
                                    static_cast<int>(lang_->block_comment_close.size());
                    add_span(spans, i, close_end, TokenColor::Comment);
                    i = close_end;
                    continue;
                }
            }
        }

        // Line comment
        if (!lang_->line_comment.empty()) {
            size_t lc_len = lang_->line_comment.size();
            if (static_cast<size_t>(n - i) >= lc_len &&
                line.substr(i, lc_len) == lang_->line_comment) {
                add_span(spans, i, n, TokenColor::Comment);
                return spans;
            }
        }

        // Python triple-quoted strings
        if (lang_->multiline_strings && i + 2 < n &&
            (line[i] == '"' || line[i] == '\'') &&
            line[i+1] == line[i] && line[i+2] == line[i]) {
            char q = line[i];
            int start = i;
            i += 3;
            // Find closing triple quote
            while (i + 2 < n &&
                   !(line[i] == q && line[i+1] == q && line[i+2] == q))
                i++;
            if (i + 2 < n) i += 3;  // include closing
            else i = n;              // unterminated (to end of line)
            add_span(spans, start, i, TokenColor::String);
            continue;
        }

        // String literal
        if (!lang_->string_delimiters.empty() &&
            lang_->string_delimiters.find(line[i]) != std::string::npos) {
            char delim = line[i];
            int start = i++;
            while (i < n) {
                if (line[i] == '\\') { i += 2; continue; }
                if (line[i] == delim) { i++; break; }
                i++;
            }
            add_span(spans, start, i, TokenColor::String);
            continue;
        }

        // Number: digit or - followed by digit
        if (std::isdigit(static_cast<unsigned char>(line[i])) ||
            (line[i] == '.' && i + 1 < n &&
             std::isdigit(static_cast<unsigned char>(line[i+1])))) {
            int start = i;
            // Allow 0x hex, 0b binary
            if (line[i] == '0' && i + 1 < n &&
                (line[i+1] == 'x' || line[i+1] == 'X' ||
                 line[i+1] == 'b' || line[i+1] == 'B')) {
                i += 2;
                while (i < n && std::isxdigit(static_cast<unsigned char>(line[i]))) i++;
            } else {
                while (i < n && (std::isdigit(static_cast<unsigned char>(line[i])) ||
                                  line[i] == '.' || line[i] == '_' ||
                                  line[i] == 'e' || line[i] == 'E' ||
                                  line[i] == 'f' || line[i] == 'F' ||
                                  line[i] == 'l' || line[i] == 'L' ||
                                  line[i] == 'u' || line[i] == 'U'))
                    i++;
            }
            add_span(spans, start, i, TokenColor::Number);
            continue;
        }

        // Identifier / keyword / type
        if (std::isalpha(static_cast<unsigned char>(line[i])) || line[i] == '_') {
            int start = i;
            while (i < n && is_word_char(line[i])) i++;
            std::string word = line.substr(start, i - start);
            TokenColor col = TokenColor::Normal;
            if (is_keyword(word)) col = TokenColor::Keyword;
            else if (is_type(word)) col = TokenColor::Type;
            else col = TokenColor::Identifier;
            add_span(spans, start, i, col);
            continue;
        }

        // Operators / punctuation
        {
            static const char* op_chars = "+-*/%&|^~<>=!?:.,;()[]{}@";
            if (std::strchr(op_chars, line[i])) {
                add_span(spans, i, i + 1, TokenColor::Operator);
                i++;
                continue;
            }
        }

        // Whitespace and other
        add_span(spans, i, i + 1, TokenColor::Normal);
        i++;
    }

    return spans;
}
