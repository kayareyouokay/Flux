#pragma once
#include "syntax.hpp"

// JSON language definition
inline LanguageDef make_json_lang() {
    return LanguageDef{
        "JSON",
        // keywords: JSON literals
        { "true", "false", "null" },
        // types: none in JSON
        {},
        "",  // no line comment
        "",  // no block comment
        "",  // no block comment close
        "\"",// string delimiter (JSON only uses double-quotes)
        false,
        false
    };
}
