#pragma once
#include <string>
#include <vector>
#include "line.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// FileIO — load and save plain-text files
// ─────────────────────────────────────────────────────────────────────────────
class FileIO {
public:
    // Load a file and return one Line per text line.
    // If the file does not exist, returns one empty Line.
    // Throws std::runtime_error on unrecoverable I/O errors.
    static std::vector<Line> load(const std::string& path);

    // Write lines to path, joined by '\n', with a trailing newline.
    // Returns "" on success or a human-readable error string.
    static std::string save(const std::string& path, const std::vector<Line>& lines);

    // Return a language ID string from a filename extension, or "" if unknown.
    static std::string detect_language(const std::string& filename);
};
