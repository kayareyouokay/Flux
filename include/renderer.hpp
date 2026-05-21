#pragma once
#include <string>
#include <vector>
#include "editor.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// Renderer — double-buffered terminal renderer
//
// Maintains a "front" buffer (what's on screen) and "back" buffer (desired).
// render() computes the diff and only emits ANSI sequences for changed lines.
// ─────────────────────────────────────────────────────────────────────────────
class Renderer {
public:
    explicit Renderer(Editor& editor);

    void render();             // diff-render: only update changed lines
    void force_full_redraw();  // clear screen and redraw everything
    void clear_screen();

private:
    Editor& ed_;

    std::vector<std::string> front_;  // what's currently on screen
    std::vector<std::string> back_;   // what we want on screen

    std::string buf_;  // accumulated output before flush

    // ── Per-row builders ──────────────────────────────────────────────────────
    std::string render_line(int row);         // one editor line → screen string
    std::string render_status_bar();          // bottom status bar
    std::string render_command_bar();         // search / replace / save-as prompt

    // ── Helpers ───────────────────────────────────────────────────────────────
    std::string render_gutter(int row);       // right-aligned line number
    std::string ansi_color(TokenColor c);     // TokenColor → ANSI escape
    std::string ansi_reset();

    int  gutter_width() const;
    void flush_buf();                         // write buf_ to stdout
    void write_str(const std::string& s);     // append to buf_
};
