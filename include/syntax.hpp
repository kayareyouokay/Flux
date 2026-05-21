#pragma once
#include <string>
#include <vector>
#include <functional>
#include <algorithm>
#include <cctype>

// ─────────────────────────────────────────────────────────────────────────────
// Token colors — mapped to ANSI codes by Renderer
// ─────────────────────────────────────────────────────────────────────────────
enum class TokenColor {
    Normal = 0,
    Keyword,
    Type,
    String,
    Comment,
    Number,
    Preprocessor,
    Operator,
    Identifier,
};

// A span of bytes in a single line with associated color
struct TokenSpan {
    int start;       // inclusive byte offset
    int end;         // exclusive byte offset
    TokenColor color;
};

// ─────────────────────────────────────────────────────────────────────────────
// Language definition — data-driven, no virtual dispatch needed
// ─────────────────────────────────────────────────────────────────────────────
struct LanguageDef {
    std::string name;
    std::vector<std::string> keywords;
    std::vector<std::string> types;
    std::string line_comment;           // e.g. "//" or "#"
    std::string block_comment_open;     // e.g. "/*"
    std::string block_comment_close;    // e.g. "*/"
    std::string string_delimiters;      // e.g. "\"'"
    bool has_preprocessor = false;      // # at start of line → Preprocessor
    bool multiline_strings = false;     // Python triple-quoted strings
};

// ─────────────────────────────────────────────────────────────────────────────
// SyntaxHighlighter — stateless tokenizer driven by a LanguageDef
// ─────────────────────────────────────────────────────────────────────────────
class SyntaxHighlighter {
public:
    explicit SyntaxHighlighter(const LanguageDef* lang = nullptr)
        : lang_(lang) {}

    void set_language(const LanguageDef* lang) { lang_ = lang; }
    const LanguageDef* language() const { return lang_; }

    // Tokenize one line.
    // in_block_comment  — carry-over state from previous line
    // out_in_block_comment — state to carry into next line
    std::vector<TokenSpan> tokenize(
        const std::string& line,
        bool in_block_comment,
        bool& out_in_block_comment) const;

private:
    const LanguageDef* lang_ = nullptr;

    bool is_word_char(char c) const {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    }

    bool is_keyword(const std::string& word) const {
        if (!lang_) return false;
        return std::find(lang_->keywords.begin(), lang_->keywords.end(), word)
               != lang_->keywords.end();
    }

    bool is_type(const std::string& word) const {
        if (!lang_) return false;
        return std::find(lang_->types.begin(), lang_->types.end(), word)
               != lang_->types.end();
    }
};
