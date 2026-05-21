#include "clipboard.hpp"

#include <cstdlib>
#include <cstdio>

// ─────────────────────────────────────────────────────────────────────────────
// Internal clipboard
// ─────────────────────────────────────────────────────────────────────────────
void Clipboard::set(const std::string& text) {
    internal_ = text;
}

std::string Clipboard::get() const {
    return internal_;
}

// ─────────────────────────────────────────────────────────────────────────────
// System clipboard detection
// ─────────────────────────────────────────────────────────────────────────────
bool Clipboard::has_pbcopy() const {
    return ::system("command -v pbcopy > /dev/null 2>&1") == 0;
}

bool Clipboard::has_xclip() const {
    return ::system("command -v xclip > /dev/null 2>&1") == 0;
}

bool Clipboard::has_xsel() const {
    return ::system("command -v xsel > /dev/null 2>&1") == 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// System clipboard write
// ─────────────────────────────────────────────────────────────────────────────
void Clipboard::set_system(const std::string& text) {
    internal_ = text;  // always keep internal in sync

    FILE* pipe = nullptr;
    if (has_pbcopy()) {
        pipe = ::popen("pbcopy", "w");
    } else if (has_xclip()) {
        pipe = ::popen("xclip -selection clipboard", "w");
    } else if (has_xsel()) {
        pipe = ::popen("xsel --clipboard --input", "w");
    }

    if (!pipe) return;  // silently fail

    ::fwrite(text.data(), 1, text.size(), pipe);
    ::pclose(pipe);
}

// ─────────────────────────────────────────────────────────────────────────────
// System clipboard read
// ─────────────────────────────────────────────────────────────────────────────
std::string Clipboard::get_system() const {
    FILE* pipe = nullptr;
    if (has_pbcopy()) {
        pipe = ::popen("pbpaste", "r");
    } else if (has_xclip()) {
        pipe = ::popen("xclip -selection clipboard -o", "r");
    } else if (has_xsel()) {
        pipe = ::popen("xsel --clipboard --output", "r");
    }

    if (!pipe) return internal_;  // fall back to internal

    std::string result;
    char buf[4096];
    while (::fgets(buf, sizeof(buf), pipe)) {
        result += buf;
    }
    ::pclose(pipe);
    return result;
}
