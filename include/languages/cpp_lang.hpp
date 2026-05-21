#pragma once
#include "syntax.hpp"

// C++ language definition
inline LanguageDef make_cpp_lang() {
    return LanguageDef{
        "C++",
        // keywords
        {
            "alignas","alignof","and","and_eq","asm","auto","bitand","bitor",
            "break","case","catch","class","compl","concept","const","consteval",
            "constexpr","constinit","const_cast","continue","co_await","co_return",
            "co_yield","decltype","default","delete","do","dynamic_cast","else",
            "enum","explicit","export","extern","false","for","friend","goto",
            "if","inline","mutable","namespace","new","noexcept","not","not_eq",
            "nullptr","operator","or","or_eq","private","protected","public",
            "register","reinterpret_cast","requires","return","sizeof","static",
            "static_assert","static_cast","struct","switch","template","this",
            "thread_local","throw","true","try","typedef","typeid","typename",
            "union","using","virtual","volatile","while","xor","xor_eq"
        },
        // types
        {
            "bool","char","char8_t","char16_t","char32_t","double","float",
            "int","long","short","signed","unsigned","void","wchar_t",
            "size_t","ptrdiff_t","int8_t","int16_t","int32_t","int64_t",
            "uint8_t","uint16_t","uint32_t","uint64_t","string","vector",
            "map","unordered_map","set","unordered_set","pair","tuple",
            "optional","variant","any","array","deque","list","forward_list",
            "stack","queue","priority_queue","bitset","shared_ptr","unique_ptr",
            "weak_ptr","function","thread","mutex","atomic"
        },
        "//",   // line comment
        "/*",   // block comment open
        "*/",   // block comment close
        "\"'",  // string delimiters
        true,   // has_preprocessor
        false   // multiline_strings
    };
}
