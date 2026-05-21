#pragma once
#include "syntax.hpp"

// Markdown language definition
// Markdown doesn't have traditional keywords, but we use the color slots
// to highlight structural elements.
inline LanguageDef make_markdown_lang() {
    return LanguageDef{
        "Markdown",
        // We use "keywords" slot for heading markers (# ## ### ...)
        // The tokenizer has special Markdown logic — see syntax.cpp
        {},
        // types slot — unused for Markdown
        {},
        "",  // no line comment (we handle > blockquote separately)
        "",  // no block comment
        "",  // no block comment close
        "`", // backtick string delimiter (inline code)
        false,
        false
    };
}
