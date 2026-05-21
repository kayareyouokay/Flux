#pragma once
#include "syntax.hpp"

// Python language definition
inline LanguageDef make_python_lang() {
    return LanguageDef{
        "Python",
        // keywords
        {
            "if","else","elif","for","while","def","class","import","from",
            "return","yield","pass","break","continue","lambda","with","as",
            "assert","del","global","nonlocal","raise","try","except","finally",
            "and","or","not","in","is","True","False","None","async","await",
            "match","case"
        },
        // types
        {
            "int","float","str","bool","list","dict","set","tuple","bytes",
            "bytearray","memoryview","type","object","complex","frozenset",
            "range","slice","property","classmethod","staticmethod","super",
            "Exception","ValueError","TypeError","KeyError","IndexError",
            "AttributeError","RuntimeError","StopIteration","GeneratorExit",
            "NotImplementedError","OSError","IOError","FileNotFoundError"
        },
        "#",    // line comment
        "",     // no block comment open
        "",     // no block comment close
        "\"'",  // string delimiters
        false,  // no preprocessor
        true    // multiline_strings (triple-quoted)
    };
}
