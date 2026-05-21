#include "renderer.hpp"
#include "editor.hpp"
#include "syntax.hpp"

#include <unistd.h>
#include <sys/ioctl.h>
#include <string>
#include <vector>
#include <algorithm>

// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────
Renderer::Renderer(Editor& editor) : ed_(editor) {
    // Get initial terminal size
    struct winsize ws{};
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0) {
        ed_.term_rows = ws.ws_row;
        ed_.term_cols = ws.ws_col;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Helpers
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::write_str(const std::string& s) {
    buf_ += s;
}

void Renderer::flush_buf() {
    if (!buf_.empty()) {
        ::write(STDOUT_FILENO, buf_.data(), buf_.size());
        buf_.clear();
    }
}

int Renderer::gutter_width() const {
    int n = ed_.num_lines();
    int w = 1;
    while (n >= 10) { n /= 10; w++; }
    return w + 1;  // digits + 1 space padding
}

std::string Renderer::ansi_reset() {
    return "\033[0m";
}

std::string Renderer::ansi_color(TokenColor c) {
    switch (c) {
        case TokenColor::Keyword:     return "\033[1;34m";   // bold blue
        case TokenColor::Type:        return "\033[36m";      // cyan
        case TokenColor::String:      return "\033[32m";      // green
        case TokenColor::Comment:     return "\033[2;37m";    // dim white
        case TokenColor::Number:      return "\033[33m";      // yellow
        case TokenColor::Preprocessor:return "\033[35m";      // magenta
        case TokenColor::Operator:    return "\033[97m";      // bright white
        case TokenColor::Identifier:  return "\033[0m";       // normal
        case TokenColor::Normal:
        default:                      return "\033[0m";
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Gutter
// ─────────────────────────────────────────────────────────────────────────────
std::string Renderer::render_gutter(int row) {
    int gw = gutter_width();
    // dim color for line numbers
    std::string result = "\033[2;37m";  // dim
    // Right-align the row number
    std::string num = std::to_string(row + 1);
    // Pad with spaces on the left
    while (static_cast<int>(num.size()) < gw - 1) num = " " + num;
    result += num + " ";
    result += ansi_reset();
    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// Render one editor line to a screen string
// ─────────────────────────────────────────────────────────────────────────────
std::string Renderer::render_line(int editor_row) {
    int gw = gutter_width();
    int available = ed_.term_cols - gw;
    if (available < 0) available = 0;

    std::string result;
    result += render_gutter(editor_row);

    const Line& line = ed_.lines[editor_row];
    const std::string& text = line.text;
    int text_len = static_cast<int>(text.size());

    // Compute the horizontal scroll offset (in visual columns)
    int hscroll = ed_.soft_wrap ? 0 : ed_.scroll_col;

    // Build an array: for each byte position, which TokenColor applies?
    // Use Normal as default
    std::vector<TokenColor> byte_colors(text_len, TokenColor::Normal);
    for (const TokenSpan& span : line.tokens) {
        for (int b = span.start; b < span.end && b < text_len; b++) {
            byte_colors[b] = span.color;
        }
    }

    // Now iterate through the line, rendering visible portion
    int vcol = 0;        // current visual column
    int out_vcol = 0;    // how many visual cols we've output
    TokenColor cur_color = TokenColor::Normal;
    bool color_pushed = false;

    auto push_color = [&](TokenColor nc) {
        if (nc != cur_color || !color_pushed) {
            result += ansi_reset();
            result += ansi_color(nc);
            cur_color = nc;
            color_pushed = true;
        }
    };

    auto push_highlight = [&](bool sel, bool match, bool cur_match) {
        result += ansi_reset();
        if (cur_match)      result += "\033[30;43m";  // black on yellow (current match)
        else if (match)     result += "\033[30;103m"; // black on bright yellow (match)
        else if (sel)       result += "\033[7m";      // reverse video (selection)
        color_pushed = false;
        cur_color = TokenColor::Normal;
    };

    int byte_pos = 0;
    while (byte_pos < text_len && out_vcol < available) {
        unsigned char c = static_cast<unsigned char>(text[byte_pos]);
        int clen = Editor::utf8_char_len(c);

        // Compute this char's visual width
        int char_vcols = 1;
        if (c == '\t') {
            char_vcols = ((vcol / ed_.tab_width) + 1) * ed_.tab_width - vcol;
        }

        // Skip if still in horizontal scroll area
        if (vcol + char_vcols <= hscroll) {
            vcol += char_vcols;
            byte_pos += clen;
            continue;
        }

        // Partial tab at scroll boundary
        int visible_from = (vcol < hscroll) ? (hscroll - vcol) : 0;
        int visible_cells = std::min(char_vcols - visible_from, available - out_vcol);

        // Determine decorations at this byte
        bool in_sel = ed_.selection_.contains(editor_row, byte_pos);
        bool in_match = false;
        bool in_cur_match = false;
        for (int mi = 0; mi < static_cast<int>(ed_.search_matches_.size()); mi++) {
            const Match& m = ed_.search_matches_[mi];
            if (m.row == editor_row &&
                byte_pos >= m.col_start && byte_pos < m.col_end) {
                in_match = true;
                if (mi == ed_.current_match_) in_cur_match = true;
                break;
            }
        }

        if (in_sel || in_match) {
            push_highlight(in_sel, in_match, in_cur_match);
        } else {
            push_color(byte_colors[byte_pos]);
        }

        if (c == '\t') {
            for (int v = 0; v < visible_cells; v++) result += ' ';
        } else {
            // Output UTF-8 bytes
            result.append(text, byte_pos, clen);
        }

        vcol += char_vcols;
        out_vcol += visible_cells;
        byte_pos += clen;
    }

    result += ansi_reset();

    // Pad to terminal width
    int remaining = available - out_vcol;
    if (remaining > 0) result.append(remaining, ' ');

    return result;
}

// ─────────────────────────────────────────────────────────────────────────────
// Status bar
// ─────────────────────────────────────────────────────────────────────────────
std::string Renderer::render_status_bar() {
    // Reverse video
    std::string bar = "\033[7m";

    // Build content
    std::string fname = ed_.filename.empty() ? "[No Name]" : ed_.filename;
    // Strip directory for display if too long
    size_t slash = fname.rfind('/');
    if (slash != std::string::npos) fname = fname.substr(slash + 1);

    std::string modified_flag = ed_.modified ? " [+]" : "";
    std::string lang = ed_.language_.empty() ? "" : " | " + ed_.language_;
    std::string wrap = ed_.soft_wrap ? " | wrap" : "";

    std::string left = " " + fname + modified_flag + lang + wrap;

    std::string pos = std::to_string(ed_.cursor_row + 1) + ":"
                    + std::to_string(ed_.current_visual_col() + 1);
    std::string right = pos + " | " + std::to_string(ed_.num_lines()) + "L ";

    // Pad center
    int total = ed_.term_cols;
    int llen = static_cast<int>(left.size());
    int rlen = static_cast<int>(right.size());
    int mid_spaces = total - llen - rlen;
    if (mid_spaces < 1) mid_spaces = 1;

    bar += left;
    bar += std::string(mid_spaces, ' ');
    bar += right;
    bar += ansi_reset();
    return bar;
}

// ─────────────────────────────────────────────────────────────────────────────
// Command bar (search / replace / save-as / quit prompts)
// ─────────────────────────────────────────────────────────────────────────────
std::string Renderer::render_command_bar() {
    std::string bar;
    switch (ed_.mode) {
        case Editor::Mode::Search: {
            bar = "\033[1m" "Search: " "\033[0m" + ed_.command_bar_text;
            std::string matches_info;
            if (!ed_.search_matches_.empty()) {
                matches_info = " (" + std::to_string(ed_.current_match_ + 1)
                             + "/" + std::to_string(ed_.search_matches_.size()) + ")";
            } else if (!ed_.command_bar_text.empty()) {
                matches_info = " (no matches)";
            }
            bar += "\033[2m" + matches_info + "\033[0m";
            break;
        }
        case Editor::Mode::Replace:
            if (!ed_.replace_phase_) {
                bar = "\033[1m" "Replace: " "\033[0m" + ed_.command_bar_text;
            } else {
                bar = "\033[1m" "With: " "\033[0m" + ed_.command_bar_text
                    + "\033[2m"  "  (Enter=replace one, Ctrl+A=all, Esc=cancel)" "\033[0m";
            }
            break;
        case Editor::Mode::SaveAs:
            bar = "\033[1m" "Save as: " "\033[0m" + ed_.command_bar_text;
            break;
        case Editor::Mode::Quit:
            bar = "\033[1;31m" + ed_.command_bar_text + "\033[0m";
            break;
        case Editor::Mode::Normal:
        default:
            bar = "\033[2m"
                  "  ^S Save  ^F Find  ^H Replace  ^Z Undo  ^Y Redo  "
                  "^A SelAll  ^C Copy  ^X Cut  ^V Paste  ^W Quit  Alt+W Wrap"
                  "\033[0m";
            break;
    }
    // Truncate to terminal width
    // (We can't easily truncate mid-escape; just let it wrap or clip)
    return bar;
}

// ─────────────────────────────────────────────────────────────────────────────
// clear_screen
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::clear_screen() {
    write_str("\033[2J\033[H");
    flush_buf();
}

// ─────────────────────────────────────────────────────────────────────────────
// force_full_redraw — clear front buffer and render everything
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::force_full_redraw() {
    front_.clear();
    render();
}

// ─────────────────────────────────────────────────────────────────────────────
// render — diff render: only emit lines that changed
// ─────────────────────────────────────────────────────────────────────────────
void Renderer::render() {
    int rows = ed_.term_rows;
    int cols = ed_.term_cols;
    int content_rows = rows - 2;  // status bar + command bar
    if (content_rows < 0) content_rows = 0;

    // Build back buffer
    back_.resize(rows);

    // Content lines
    for (int screen_row = 0; screen_row < content_rows; screen_row++) {
        int editor_row = ed_.scroll_row + screen_row;
        if (editor_row < ed_.num_lines()) {
            back_[screen_row] = render_line(editor_row);
        } else {
            // Lines past end of file → tilde
            int gw = gutter_width();
            std::string tilde = "\033[2;34m";
            tilde += std::string(gw - 1, ' ') + "~";
            tilde += ansi_reset();
            tilde += std::string(std::max(0, cols - gw), ' ');
            back_[screen_row] = tilde;
        }
    }

    // Status bar
    if (content_rows < rows)
        back_[content_rows] = render_status_bar();

    // Command bar
    if (content_rows + 1 < rows)
        back_[content_rows + 1] = render_command_bar();

    // ── Hide cursor during redraw ──────────────────────────────────────────
    write_str("\033[?25l");

    // ── Diff: emit only changed lines ─────────────────────────────────────
    if (front_.size() != back_.size()) {
        // Full redraw
        front_.resize(back_.size());
        write_str("\033[H");  // move to top-left
        for (int r = 0; r < rows; r++) {
            // Move to row r+1 (ANSI is 1-indexed)
            write_str("\033[" + std::to_string(r + 1) + ";1H");
            write_str(back_[r]);
        }
    } else {
        for (int r = 0; r < rows; r++) {
            if (front_[r] != back_[r]) {
                write_str("\033[" + std::to_string(r + 1) + ";1H");
                write_str(back_[r]);
                write_str("\033[K");  // clear to end of line (for safety)
                front_[r] = back_[r];
            }
        }
    }
    front_ = back_;

    // ── Position cursor ────────────────────────────────────────────────────
    int screen_cursor_row = ed_.cursor_row - ed_.scroll_row + 1;  // 1-indexed
    int gw = gutter_width();

    int vis_col = ed_.current_visual_col();
    int hscroll = ed_.soft_wrap ? 0 : ed_.scroll_col;
    int screen_cursor_col = vis_col - hscroll + gw + 1;  // 1-indexed

    // Clamp
    if (screen_cursor_row < 1) screen_cursor_row = 1;
    if (screen_cursor_row > content_rows) screen_cursor_row = content_rows;
    if (screen_cursor_col < gw + 1) screen_cursor_col = gw + 1;
    if (screen_cursor_col > cols) screen_cursor_col = cols;

    write_str("\033[" + std::to_string(screen_cursor_row) + ";"
                      + std::to_string(screen_cursor_col) + "H");

    // In command-bar modes, position cursor at end of command bar
    if (ed_.mode != Editor::Mode::Normal) {
        // Command bar is the last row
        // We'll just leave cursor at end of the prompt text
        // (approximate position — exact tracking would require parsing escapes)
        write_str("\033[" + std::to_string(rows) + ";1H");
        // Move right by prompt length
        std::string prompt;
        switch (ed_.mode) {
            case Editor::Mode::Search:  prompt = "Search: "; break;
            case Editor::Mode::Replace: prompt = ed_.replace_phase_ ? "With: " : "Replace: "; break;
            case Editor::Mode::SaveAs:  prompt = "Save as: "; break;
            default: break;
        }
        int pcol = static_cast<int>(prompt.size())
                 + static_cast<int>(ed_.command_bar_text.size()) + 1;
        write_str("\033[" + std::to_string(rows) + ";"
                          + std::to_string(pcol) + "H");
    }

    // ── Show cursor ────────────────────────────────────────────────────────
    write_str("\033[?25h");

    flush_buf();
}
