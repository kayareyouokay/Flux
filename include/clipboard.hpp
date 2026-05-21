#pragma once
#include <string>

// ─────────────────────────────────────────────────────────────────────────────
// Clipboard — internal + optional system clipboard integration
// ─────────────────────────────────────────────────────────────────────────────
class Clipboard {
public:
    // Internal clipboard (always available)
    void set(const std::string& text);
    std::string get() const;

    // System clipboard — tries pbcopy/pbpaste on macOS, xclip/xsel on Linux.
    // Falls back to internal clipboard silently on failure.
    void set_system(const std::string& text);
    std::string get_system() const;

private:
    std::string internal_;

    bool has_pbcopy()  const;
    bool has_xclip()   const;
    bool has_xsel()    const;
};
