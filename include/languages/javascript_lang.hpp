#pragma once
#include "syntax.hpp"

// JavaScript / TypeScript language definition
inline LanguageDef make_javascript_lang() {
    return LanguageDef{
        "JavaScript",
        // keywords
        {
            "var","let","const","function","return","if","else","for","while",
            "do","switch","case","break","continue","new","delete","typeof",
            "instanceof","in","of","class","extends","super","import","export",
            "default","from","async","await","try","catch","finally","throw",
            "yield","this","null","undefined","true","false","void","with",
            "debugger","static","get","set","target","prototype"
        },
        // types
        {
            "Array","Object","String","Number","Boolean","Symbol","BigInt",
            "Map","Set","WeakMap","WeakSet","Promise","Proxy","Reflect",
            "Date","RegExp","Error","TypeError","RangeError","ReferenceError",
            "SyntaxError","URIError","EvalError","JSON","Math","console",
            "document","window","process","module","require","exports"
        },
        "//",   // line comment
        "/*",   // block comment open
        "*/",   // block comment close
        "\"'`", // string delimiters (backtick = template literal)
        false,  // no preprocessor
        false   // no multiline strings (template literals handled via backtick)
    };
}
