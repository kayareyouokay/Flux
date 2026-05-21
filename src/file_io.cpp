#include "file_io.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <cctype>

// ─────────────────────────────────────────────────────────────────────────────
// FileIO::load
// ─────────────────────────────────────────────────────────────────────────────
std::vector<Line> FileIO::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        // File does not exist → return one empty line
        return { Line("") };
    }

    // Read entire file
    std::ostringstream ss;
    ss << f.rdbuf();
    std::string content = ss.str();

    // Split on \n, strip \r
    std::vector<Line> result;
    std::string cur;
    for (char c : content) {
        if (c == '\r') continue;  // strip CRLF
        if (c == '\n') {
            result.emplace_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    result.emplace_back(cur);  // last line (even if content ends with \n)

    // If file ended with \n, the last element is an empty line — that's correct.
    if (result.empty()) result.emplace_back("");

    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// FileIO::save
// ─────────────────────────────────────────────────────────────────────────────
std::string FileIO::save(const std::string& path, const std::vector<Line>& lines) {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
        return "Cannot open file for writing: " + path;
    }

    for (size_t i = 0; i < lines.size(); i++) {
        f << lines[i].text;
        if (i + 1 < lines.size()) f << '\n';
    }
    f << '\n';  // trailing newline

    if (!f) {
        return "Write error on file: " + path;
    }
    return "";
}

// ─────────────────────────────────────────────────────────────────────────────
// FileIO::detect_language
// ─────────────────────────────────────────────────────────────────────────────
std::string FileIO::detect_language(const std::string& filename) {
    // Find the last '.' after the last '/'
    size_t slash = filename.rfind('/');
    size_t dot   = filename.rfind('.');
    if (dot == std::string::npos) return "";
    if (slash != std::string::npos && dot < slash) return "";

    std::string ext = filename.substr(dot + 1);

    // Convert to lowercase for case-insensitive match
    std::transform(ext.begin(), ext.end(), ext.begin(),
                   [](unsigned char c){ return static_cast<char>(std::tolower(c)); });

    if (ext == "cpp" || ext == "cxx" || ext == "cc" ||
        ext == "c"   || ext == "h"   || ext == "hpp" || ext == "hxx")
        return "cpp";

    if (ext == "py") return "python";

    if (ext == "js" || ext == "ts" || ext == "jsx" || ext == "tsx")
        return "javascript";

    if (ext == "md" || ext == "markdown" || ext == "mkd")
        return "markdown";

    if (ext == "json" || ext == "jsonc")
        return "json";

    return "";
}
