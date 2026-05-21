#include "editor.hpp"
#include "input_handler.hpp"
#include "file_io.hpp"
#include "undo_stack.hpp"
#include "languages/cpp_lang.hpp"
#include "languages/python_lang.hpp"
#include "languages/javascript_lang.hpp"
#include "languages/markdown_lang.hpp"
#include "languages/json_lang.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

// ─────────────────────────────────────────────────────────────────────────────
// Static language definitions (only created once)
// ─────────────────────────────────────────────────────────────────────────────
static const LanguageDef s_cpp_lang  = make_cpp_lang();
static const LanguageDef s_py_lang   = make_python_lang();
static const LanguageDef s_js_lang   = make_javascript_lang();
static const LanguageDef s_md_lang   = make_markdown_lang();
static const LanguageDef s_json_lang = make_json_lang();

// ─────────────────────────────────────────────────────────────────────────────
// Selection
// ─────────────────────────────────────────────────────────────────────────────
void Selection::normalized(int& r1, int& c1, int& r2, int& c2) const {
    if (anchor_row < active_row ||
        (anchor_row == active_row && anchor_col <= active_col)) {
        r1 = anchor_row; c1 = anchor_col;
        r2 = active_row; c2 = active_col;
    } else {
        r1 = active_row;  c1 = active_col;
        r2 = anchor_row;  c2 = anchor_col;
    }
}

bool Selection::contains(int row, int col) const {
    if (!active) return false;
    int r1, c1, r2, c2;
    normalized(r1, c1, r2, c2);
    if (row < r1 || row > r2) return false;
    if (row == r1 && col < c1) return false;
    if (row == r2 && col >= c2) return false;
    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Constructor
// ─────────────────────────────────────────────────────────────────────────────
Editor::Editor() {
    lines.emplace_back("");         // always at least one line
    block_comment_starts_.push_back(false);
}

// ─────────────────────────────────────────────────────────────────────────────
// UTF-8 helpers
// ─────────────────────────────────────────────────────────────────────────────
int Editor::utf8_char_len(unsigned char c) {
    if (c < 0x80) return 1;   // ASCII
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;  // continuation byte or invalid → treat as 1
}

bool Editor::utf8_is_continuation(unsigned char c) {
    return (c & 0xC0) == 0x80;
}

// Count visual columns from byte offset 0 up to (not including) byte_pos.
// Tabs are expanded to the next tab stop.
int Editor::visual_col(const std::string& line, int byte_pos, int tab_width) {
    int vcol = 0;
    int i = 0;
    int len = static_cast<int>(line.size());
    while (i < byte_pos && i < len) {
        unsigned char c = static_cast<unsigned char>(line[i]);
        if (c == '\t') {
            vcol = ((vcol / tab_width) + 1) * tab_width;
            i++;
        } else {
            int clen = utf8_char_len(c);
            // Non-ASCII multi-byte sequences are assumed 1 cell wide (basic)
            vcol++;
            i += clen;
        }
    }
    return vcol;
}

// Given a target visual column, return the byte offset into line.
int Editor::byte_pos_from_visual(const std::string& line, int vis_col, int tab_width) {
    int vcol = 0;
    int i = 0;
    int len = static_cast<int>(line.size());
    while (i < len && vcol < vis_col) {
        unsigned char c = static_cast<unsigned char>(line[i]);
        if (c == '\t') {
            int next = ((vcol / tab_width) + 1) * tab_width;
            if (next > vis_col) break;
            vcol = next;
            i++;
        } else {
            int clen = utf8_char_len(c);
            vcol++;
            i += clen;
        }
    }
    return i;
}

int Editor::current_visual_col() const {
    if (cursor_row < 0 || cursor_row >= num_lines()) return 0;
    return visual_col(lines[cursor_row].text, cursor_col, tab_width);
}

int Editor::line_visual_width(int row) const {
    if (row < 0 || row >= num_lines()) return 0;
    return visual_col(lines[row].text, static_cast<int>(lines[row].size()), tab_width);
}

// ─────────────────────────────────────────────────────────────────────────────
// Resize / cursor visibility
// ─────────────────────────────────────────────────────────────────────────────
void Editor::resize(int rows, int cols) {
    term_rows = rows;
    term_cols = cols;
    ensure_cursor_visible();
}

void Editor::ensure_cursor_visible() {
    // Vertical
    int content_rows = term_rows - 2;  // status bar + command bar
    if (content_rows < 1) content_rows = 1;

    if (cursor_row < scroll_row)
        scroll_row = cursor_row;
    if (cursor_row >= scroll_row + content_rows)
        scroll_row = cursor_row - content_rows + 1;

    // Horizontal (only when not soft-wrapping)
    if (!soft_wrap) {
        int vcol = current_visual_col();
        // Estimate gutter width (digits in line count + 1 space)
        int gw = 0;
        int n = num_lines();
        do { gw++; n /= 10; } while (n > 0);
        gw += 1;  // padding

        int visible_cols = term_cols - gw;
        if (visible_cols < 1) visible_cols = 1;

        if (vcol < scroll_col)
            scroll_col = vcol;
        if (vcol >= scroll_col + visible_cols)
            scroll_col = vcol - visible_cols + 1;
    }
}

void Editor::clamp_cursor() {
    if (cursor_row < 0) cursor_row = 0;
    if (cursor_row >= num_lines()) cursor_row = num_lines() - 1;

    const std::string& text = lines[cursor_row].text;
    int len = static_cast<int>(text.size());
    if (cursor_col < 0) cursor_col = 0;
    if (cursor_col > len) cursor_col = len;

    // Walk back if we landed on a continuation byte
    while (cursor_col > 0 && utf8_is_continuation(
               static_cast<unsigned char>(text[cursor_col]))) {
        cursor_col--;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Cursor movement
// ─────────────────────────────────────────────────────────────────────────────
void Editor::move_up() {
    if (cursor_row == 0) return;
    cursor_row--;
    cursor_col = byte_pos_from_visual(lines[cursor_row].text, desired_col, tab_width);
    clamp_cursor();
    ensure_cursor_visible();
}

void Editor::move_down() {
    if (cursor_row >= num_lines() - 1) return;
    cursor_row++;
    cursor_col = byte_pos_from_visual(lines[cursor_row].text, desired_col, tab_width);
    clamp_cursor();
    ensure_cursor_visible();
}

void Editor::move_left() {
    if (cursor_col > 0) {
        cursor_col--;
        // Walk back through continuation bytes
        while (cursor_col > 0 &&
               utf8_is_continuation(static_cast<unsigned char>(
                   lines[cursor_row].text[cursor_col]))) {
            cursor_col--;
        }
    } else if (cursor_row > 0) {
        cursor_row--;
        cursor_col = static_cast<int>(lines[cursor_row].size());
    }
    desired_col = current_visual_col();
    ensure_cursor_visible();
}

void Editor::move_right() {
    const std::string& text = lines[cursor_row].text;
    int len = static_cast<int>(text.size());
    if (cursor_col < len) {
        cursor_col += utf8_char_len(static_cast<unsigned char>(text[cursor_col]));
        if (cursor_col > len) cursor_col = len;
    } else if (cursor_row < num_lines() - 1) {
        cursor_row++;
        cursor_col = 0;
    }
    desired_col = current_visual_col();
    ensure_cursor_visible();
}

void Editor::move_home() {
    // Smart home: go to first non-whitespace, then to col 0
    const std::string& text = lines[cursor_row].text;
    int first_non_ws = 0;
    while (first_non_ws < static_cast<int>(text.size()) &&
           (text[first_non_ws] == ' ' || text[first_non_ws] == '\t'))
        first_non_ws++;

    if (cursor_col == first_non_ws)
        cursor_col = 0;
    else
        cursor_col = first_non_ws;

    desired_col = current_visual_col();
    ensure_cursor_visible();
}

void Editor::move_end() {
    cursor_col = static_cast<int>(lines[cursor_row].size());
    desired_col = current_visual_col();
    ensure_cursor_visible();
}

void Editor::move_page_up() {
    int content_rows = std::max(1, term_rows - 2);
    cursor_row = std::max(0, cursor_row - content_rows);
    scroll_row = std::max(0, scroll_row - content_rows);
    cursor_col = byte_pos_from_visual(lines[cursor_row].text, desired_col, tab_width);
    clamp_cursor();
    ensure_cursor_visible();
}

void Editor::move_page_down() {
    int content_rows = std::max(1, term_rows - 2);
    cursor_row = std::min(num_lines() - 1, cursor_row + content_rows);
    cursor_col = byte_pos_from_visual(lines[cursor_row].text, desired_col, tab_width);
    clamp_cursor();
    ensure_cursor_visible();
}

void Editor::move_word_left() {
    if (cursor_col == 0) {
        if (cursor_row > 0) { cursor_row--; cursor_col = static_cast<int>(lines[cursor_row].size()); }
        desired_col = current_visual_col();
        ensure_cursor_visible();
        return;
    }
    const std::string& text = lines[cursor_row].text;
    int i = cursor_col - 1;
    // Skip whitespace
    while (i > 0 && std::isspace(static_cast<unsigned char>(text[i]))) i--;
    // Skip word chars
    if (std::isalnum(static_cast<unsigned char>(text[i])) || text[i] == '_') {
        while (i > 0 && (std::isalnum(static_cast<unsigned char>(text[i-1])) || text[i-1] == '_'))
            i--;
    } else {
        // Skip punctuation block
        while (i > 0 && !std::isalnum(static_cast<unsigned char>(text[i-1])) && !std::isspace(static_cast<unsigned char>(text[i-1])) && text[i-1] != '_')
            i--;
    }
    cursor_col = i;
    desired_col = current_visual_col();
    ensure_cursor_visible();
}

void Editor::move_word_right() {
    const std::string& text = lines[cursor_row].text;
    int len = static_cast<int>(text.size());
    if (cursor_col >= len) {
        if (cursor_row < num_lines() - 1) { cursor_row++; cursor_col = 0; }
        desired_col = current_visual_col();
        ensure_cursor_visible();
        return;
    }
    int i = cursor_col;
    // Skip current word
    if (std::isalnum(static_cast<unsigned char>(text[i])) || text[i] == '_') {
        while (i < len && (std::isalnum(static_cast<unsigned char>(text[i])) || text[i] == '_'))
            i++;
    } else if (!std::isspace(static_cast<unsigned char>(text[i]))) {
        while (i < len && !std::isalnum(static_cast<unsigned char>(text[i])) && !std::isspace(static_cast<unsigned char>(text[i])) && text[i] != '_')
            i++;
    }
    // Skip whitespace
    while (i < len && std::isspace(static_cast<unsigned char>(text[i]))) i++;
    cursor_col = i;
    desired_col = current_visual_col();
    ensure_cursor_visible();
}

// ─────────────────────────────────────────────────────────────────────────────
// Selection movement
// ─────────────────────────────────────────────────────────────────────────────
static void begin_selection_if_needed(Selection& sel, int row, int col) {
    if (!sel.active) {
        sel.anchor_row = row;
        sel.anchor_col = col;
        sel.active_row = row;
        sel.active_col = col;
        sel.active = true;
    }
}

void Editor::extend_selection_up() {
    begin_selection_if_needed(selection_, cursor_row, cursor_col);
    move_up();
    selection_.active_row = cursor_row;
    selection_.active_col = cursor_col;
}

void Editor::extend_selection_down() {
    begin_selection_if_needed(selection_, cursor_row, cursor_col);
    move_down();
    selection_.active_row = cursor_row;
    selection_.active_col = cursor_col;
}

void Editor::extend_selection_left() {
    begin_selection_if_needed(selection_, cursor_row, cursor_col);
    move_left();
    selection_.active_row = cursor_row;
    selection_.active_col = cursor_col;
}

void Editor::extend_selection_right() {
    begin_selection_if_needed(selection_, cursor_row, cursor_col);
    move_right();
    selection_.active_row = cursor_row;
    selection_.active_col = cursor_col;
}

void Editor::extend_selection_home() {
    begin_selection_if_needed(selection_, cursor_row, cursor_col);
    move_home();
    selection_.active_row = cursor_row;
    selection_.active_col = cursor_col;
}

void Editor::extend_selection_end() {
    begin_selection_if_needed(selection_, cursor_row, cursor_col);
    move_end();
    selection_.active_row = cursor_row;
    selection_.active_col = cursor_col;
}

void Editor::clear_selection() {
    selection_.active = false;
}

void Editor::select_all() {
    selection_.anchor_row = 0;
    selection_.anchor_col = 0;
    selection_.active_row = num_lines() - 1;
    selection_.active_col = static_cast<int>(lines.back().size());
    selection_.active = true;
    cursor_row = selection_.active_row;
    cursor_col = selection_.active_col;
    desired_col = current_visual_col();
    ensure_cursor_visible();
}

// ─────────────────────────────────────────────────────────────────────────────
// Editing — internal helpers
// ─────────────────────────────────────────────────────────────────────────────
// Encode a Unicode codepoint to UTF-8 bytes, return number of bytes written
static int encode_utf8(uint32_t cp, char out[4]) {
    if (cp < 0x80) {
        out[0] = static_cast<char>(cp);
        return 1;
    } else if (cp < 0x800) {
        out[0] = static_cast<char>(0xC0 | (cp >> 6));
        out[1] = static_cast<char>(0x80 | (cp & 0x3F));
        return 2;
    } else if (cp < 0x10000) {
        out[0] = static_cast<char>(0xE0 | (cp >> 12));
        out[1] = static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out[2] = static_cast<char>(0x80 | (cp & 0x3F));
        return 3;
    } else {
        out[0] = static_cast<char>(0xF0 | (cp >> 18));
        out[1] = static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out[2] = static_cast<char>(0x80 | ((cp >> 6)  & 0x3F));
        out[3] = static_cast<char>(0x80 | (cp & 0x3F));
        return 4;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Editing — public
// ─────────────────────────────────────────────────────────────────────────────
void Editor::insert_char(uint32_t codepoint) {
    // If selection active, delete it first
    if (selection_.active) {
        take_snapshot();
        delete_selection();
        last_op_was_char_ = false;
    }

    // Group consecutive char inserts into one undo step
    if (!last_op_was_char_) {
        take_snapshot();
        last_op_was_char_ = true;
    }

    char buf[4];
    int n = encode_utf8(codepoint, buf);

    lines[cursor_row].text.insert(cursor_col, buf, n);
    lines[cursor_row].dirty = true;
    cursor_col += n;
    desired_col = current_visual_col();
    modified = true;
    rehighlight_from(cursor_row);
    ensure_cursor_visible();
}

void Editor::insert_newline() {
    if (selection_.active) {
        take_snapshot();
        delete_selection();
    }
    take_snapshot();
    last_op_was_char_ = false;

    std::string& cur = lines[cursor_row].text;
    std::string after = cur.substr(cursor_col);
    cur = cur.substr(0, cursor_col);
    cur += "";  // trim
    lines[cursor_row].dirty = true;

    // Auto-indent: copy leading whitespace from current line
    std::string indent;
    for (char c : lines[cursor_row].text) {
        if (c == ' ' || c == '\t') indent += c;
        else break;
    }

    Line new_line(indent + after);
    lines.insert(lines.begin() + cursor_row + 1, std::move(new_line));
    block_comment_starts_.insert(
        block_comment_starts_.begin() + cursor_row + 1, false);

    cursor_row++;
    cursor_col = static_cast<int>(indent.size());
    desired_col = current_visual_col();
    modified = true;
    rehighlight_from(cursor_row - 1);
    ensure_cursor_visible();
}

void Editor::backspace() {
    if (selection_.active) {
        take_snapshot();
        delete_selection();
        last_op_was_char_ = false;
        return;
    }
    take_snapshot();
    last_op_was_char_ = false;

    if (cursor_col > 0) {
        // Walk back through continuation bytes to find start of char
        int start = cursor_col - 1;
        while (start > 0 &&
               utf8_is_continuation(static_cast<unsigned char>(
                   lines[cursor_row].text[start])))
            start--;
        lines[cursor_row].text.erase(start, cursor_col - start);
        lines[cursor_row].dirty = true;
        cursor_col = start;
        desired_col = current_visual_col();
        modified = true;
        rehighlight_from(cursor_row);
    } else if (cursor_row > 0) {
        // Join with previous line
        int prev_len = static_cast<int>(lines[cursor_row - 1].size());
        lines[cursor_row - 1].text += lines[cursor_row].text;
        lines[cursor_row - 1].dirty = true;
        lines.erase(lines.begin() + cursor_row);
        block_comment_starts_.erase(
            block_comment_starts_.begin() + cursor_row);
        cursor_row--;
        cursor_col = prev_len;
        desired_col = current_visual_col();
        modified = true;
        rehighlight_from(cursor_row);
    }
    ensure_cursor_visible();
}

void Editor::delete_char() {
    if (selection_.active) {
        take_snapshot();
        delete_selection();
        last_op_was_char_ = false;
        return;
    }
    take_snapshot();
    last_op_was_char_ = false;

    const std::string& text = lines[cursor_row].text;
    int len = static_cast<int>(text.size());

    if (cursor_col < len) {
        int clen = utf8_char_len(static_cast<unsigned char>(text[cursor_col]));
        lines[cursor_row].text.erase(cursor_col, clen);
        lines[cursor_row].dirty = true;
        modified = true;
        rehighlight_from(cursor_row);
    } else if (cursor_row < num_lines() - 1) {
        // Join next line
        lines[cursor_row].text += lines[cursor_row + 1].text;
        lines[cursor_row].dirty = true;
        lines.erase(lines.begin() + cursor_row + 1);
        block_comment_starts_.erase(
            block_comment_starts_.begin() + cursor_row + 1);
        modified = true;
        rehighlight_from(cursor_row);
    }
    ensure_cursor_visible();
}

void Editor::insert_tab() {
    if (selection_.active) {
        take_snapshot();
        delete_selection();
    }
    if (!last_op_was_char_) take_snapshot();
    last_op_was_char_ = true;

    // Insert spaces up to next tab stop
    int vcol = current_visual_col();
    int spaces = tab_width - (vcol % tab_width);
    std::string sp(spaces, ' ');
    lines[cursor_row].text.insert(cursor_col, sp);
    lines[cursor_row].dirty = true;
    cursor_col += spaces;
    desired_col = current_visual_col();
    modified = true;
    rehighlight_from(cursor_row);
    ensure_cursor_visible();
}

// ─────────────────────────────────────────────────────────────────────────────
// Selection operations
// ─────────────────────────────────────────────────────────────────────────────
std::string Editor::selected_text() const {
    if (!selection_.active) return {};
    int r1, c1, r2, c2;
    selection_.normalized(r1, c1, r2, c2);

    if (r1 == r2) {
        return lines[r1].text.substr(c1, c2 - c1);
    }
    std::string result = lines[r1].text.substr(c1) + "\n";
    for (int r = r1 + 1; r < r2; r++)
        result += lines[r].text + "\n";
    result += lines[r2].text.substr(0, c2);
    return result;
}

void Editor::delete_selection() {
    if (!selection_.active) return;
    int r1, c1, r2, c2;
    selection_.normalized(r1, c1, r2, c2);

    if (r1 == r2) {
        lines[r1].text.erase(c1, c2 - c1);
        lines[r1].dirty = true;
    } else {
        // Keep prefix of first line + suffix of last line
        lines[r1].text = lines[r1].text.substr(0, c1)
                       + lines[r2].text.substr(c2);
        lines[r1].dirty = true;
        lines.erase(lines.begin() + r1 + 1, lines.begin() + r2 + 1);
        block_comment_starts_.erase(
            block_comment_starts_.begin() + r1 + 1,
            block_comment_starts_.begin() + r2 + 1);
    }

    cursor_row = r1;
    cursor_col = c1;
    clamp_cursor();
    desired_col = current_visual_col();
    selection_.active = false;
    modified = true;
    rehighlight_from(r1);
    ensure_cursor_visible();
}

void Editor::copy_selection() {
    if (!selection_.active) return;
    std::string text = selected_text();
    clipboard_.set(text);
    clipboard_.set_system(text);
}

void Editor::cut_selection() {
    if (!selection_.active) return;
    take_snapshot();
    last_op_was_char_ = false;
    copy_selection();
    delete_selection();
}

void Editor::paste() {
    take_snapshot();
    last_op_was_char_ = false;

    if (selection_.active) delete_selection();

    std::string text = clipboard_.get();
    if (text.empty()) return;

    // Split on newlines and insert
    std::vector<std::string> chunk_lines;
    std::string cur;
    for (char c : text) {
        if (c == '\n') { chunk_lines.push_back(cur); cur.clear(); }
        else           { cur += c; }
    }
    chunk_lines.push_back(cur);

    if (chunk_lines.size() == 1) {
        lines[cursor_row].text.insert(cursor_col, chunk_lines[0]);
        lines[cursor_row].dirty = true;
        cursor_col += static_cast<int>(chunk_lines[0].size());
    } else {
        std::string tail = lines[cursor_row].text.substr(cursor_col);
        lines[cursor_row].text = lines[cursor_row].text.substr(0, cursor_col)
                               + chunk_lines[0];
        lines[cursor_row].dirty = true;

        for (size_t i = 1; i < chunk_lines.size() - 1; i++) {
            lines.insert(lines.begin() + cursor_row + static_cast<int>(i),
                         Line(chunk_lines[i]));
            block_comment_starts_.insert(
                block_comment_starts_.begin() + cursor_row + static_cast<int>(i), false);
        }
        cursor_row += static_cast<int>(chunk_lines.size()) - 1;
        std::string last_chunk = chunk_lines.back();
        cursor_col = static_cast<int>(last_chunk.size());
        lines.insert(lines.begin() + cursor_row,
                     Line(last_chunk + tail));
        block_comment_starts_.insert(
            block_comment_starts_.begin() + cursor_row, false);
    }

    desired_col = current_visual_col();
    modified = true;
    rehighlight_from(std::max(0, cursor_row - static_cast<int>(chunk_lines.size())));
    ensure_cursor_visible();
}

// ─────────────────────────────────────────────────────────────────────────────
// File I/O
// ─────────────────────────────────────────────────────────────────────────────
void Editor::load_file(const std::string& path) {
    filename = path;
    try {
        lines = FileIO::load(path);
    } catch (...) {
        lines.clear();
        lines.emplace_back("");
    }
    if (lines.empty()) lines.emplace_back("");

    block_comment_starts_.assign(lines.size(), false);
    cursor_row = 0;
    cursor_col = 0;
    scroll_row = 0;
    scroll_col = 0;
    desired_col = 0;
    modified = false;
    selection_.active = false;
    search_matches_.clear();
    current_match_ = -1;
    undo_stack_.clear();
    last_op_was_char_ = false;

    // Auto-detect language
    language_ = FileIO::detect_language(path);
    set_language(language_);

    // Highlight all lines
    rehighlight_from(0);
}

void Editor::save_file() {
    if (filename.empty()) {
        mode = Mode::SaveAs;
        command_bar_text = "";
        return;
    }
    std::string err = FileIO::save(filename, lines);
    if (err.empty()) {
        modified = false;
    }
    // TODO: surface error to status bar (future enhancement)
}

void Editor::save_file_as(const std::string& path) {
    filename = path;
    std::string err = FileIO::save(path, lines);
    if (err.empty()) {
        modified = false;
        language_ = FileIO::detect_language(path);
        set_language(language_);
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Undo / Redo
// ─────────────────────────────────────────────────────────────────────────────
void Editor::take_snapshot() {
    EditorSnapshot snap;
    snap.lines      = lines;
    snap.cursor_row = cursor_row;
    snap.cursor_col = cursor_col;
    snap.modified   = modified;
    undo_stack_.push(std::move(snap));
}

void Editor::undo() {
    if (!undo_stack_.can_undo()) return;
    EditorSnapshot current;
    current.lines      = lines;
    current.cursor_row = cursor_row;
    current.cursor_col = cursor_col;
    current.modified   = modified;

    EditorSnapshot prev = undo_stack_.undo(current);
    lines      = std::move(prev.lines);
    cursor_row = prev.cursor_row;
    cursor_col = prev.cursor_col;
    modified   = prev.modified;

    if (lines.empty()) lines.emplace_back("");
    block_comment_starts_.assign(lines.size(), false);
    clamp_cursor();
    desired_col = current_visual_col();
    last_op_was_char_ = false;
    rehighlight_from(0);
    ensure_cursor_visible();
}

void Editor::redo() {
    if (!undo_stack_.can_redo()) return;
    EditorSnapshot current;
    current.lines      = lines;
    current.cursor_row = cursor_row;
    current.cursor_col = cursor_col;
    current.modified   = modified;

    EditorSnapshot next = undo_stack_.redo(current);
    lines      = std::move(next.lines);
    cursor_row = next.cursor_row;
    cursor_col = next.cursor_col;
    modified   = next.modified;

    if (lines.empty()) lines.emplace_back("");
    block_comment_starts_.assign(lines.size(), false);
    clamp_cursor();
    desired_col = current_visual_col();
    last_op_was_char_ = false;
    rehighlight_from(0);
    ensure_cursor_visible();
}

// ─────────────────────────────────────────────────────────────────────────────
// Search / Replace
// ─────────────────────────────────────────────────────────────────────────────
void Editor::enter_search_mode() {
    mode = Mode::Search;
    command_bar_text = search_engine_.query;  // keep last query
    replace_phase_ = false;
}

void Editor::enter_replace_mode() {
    mode = Mode::Replace;
    command_bar_text = "";
    replace_phase_ = false;
}

void Editor::update_search_results() {
    search_engine_.query = command_bar_text;
    if (search_engine_.query.empty()) {
        search_matches_.clear();
        current_match_ = -1;
        return;
    }
    search_matches_ = search_engine_.find_all(lines);
    current_match_ = search_engine_.find_next(search_matches_, cursor_row, cursor_col);
}

void Editor::search_next() {
    if (search_matches_.empty()) return;
    if (current_match_ < 0) {
        current_match_ = 0;
    } else {
        current_match_ = (current_match_ + 1) % static_cast<int>(search_matches_.size());
    }
    const Match& m = search_matches_[current_match_];
    cursor_row = m.row;
    cursor_col = m.col_start;
    desired_col = current_visual_col();
    ensure_cursor_visible();
}

void Editor::search_prev() {
    if (search_matches_.empty()) return;
    if (current_match_ <= 0) {
        current_match_ = static_cast<int>(search_matches_.size()) - 1;
    } else {
        current_match_--;
    }
    const Match& m = search_matches_[current_match_];
    cursor_row = m.row;
    cursor_col = m.col_start;
    desired_col = current_visual_col();
    ensure_cursor_visible();
}

void Editor::do_replace_current() {
    if (current_match_ < 0 || current_match_ >= static_cast<int>(search_matches_.size()))
        return;
    take_snapshot();
    last_op_was_char_ = false;

    const Match& m = search_matches_[current_match_];
    int qlen = static_cast<int>(search_engine_.query.size());
    lines[m.row].text.erase(m.col_start, qlen);
    lines[m.row].text.insert(m.col_start, replace_string_);
    lines[m.row].dirty = true;
    modified = true;
    rehighlight_from(m.row);

    // Re-find matches after replacement
    search_matches_ = search_engine_.find_all(lines);
    current_match_ = search_engine_.find_next(search_matches_, m.row,
                                               m.col_start + static_cast<int>(replace_string_.size()));
}

void Editor::do_replace_all() {
    if (search_engine_.query.empty()) return;
    take_snapshot();
    last_op_was_char_ = false;

    // Process from bottom to top to avoid offset shifting
    std::vector<Match> all = search_engine_.find_all(lines);
    for (int i = static_cast<int>(all.size()) - 1; i >= 0; i--) {
        const Match& m = all[i];
        int qlen = static_cast<int>(search_engine_.query.size());
        lines[m.row].text.erase(m.col_start, qlen);
        lines[m.row].text.insert(m.col_start, replace_string_);
        lines[m.row].dirty = true;
    }
    modified = true;
    rehighlight_from(0);
    search_matches_ = search_engine_.find_all(lines);
    current_match_ = -1;
}

// ─────────────────────────────────────────────────────────────────────────────
// Syntax highlighting
// ─────────────────────────────────────────────────────────────────────────────
void Editor::set_language(const std::string& lang_name) {
    language_ = lang_name;
    if (lang_name == "cpp")        highlighter_.set_language(&s_cpp_lang);
    else if (lang_name == "python")     highlighter_.set_language(&s_py_lang);
    else if (lang_name == "javascript") highlighter_.set_language(&s_js_lang);
    else if (lang_name == "markdown")   highlighter_.set_language(&s_md_lang);
    else if (lang_name == "json")       highlighter_.set_language(&s_json_lang);
    else                                highlighter_.set_language(nullptr);

    // Mark all lines dirty
    for (auto& l : lines) l.dirty = true;
    rehighlight_from(0);
}

void Editor::rehighlight_line(int row) {
    if (row < 0 || row >= num_lines()) return;
    if (!highlighter_.language()) {
        lines[row].tokens.clear();
        lines[row].dirty = false;
        return;
    }
    bool in_bc = (row > 0) ? block_comment_starts_[row] : false;
    bool out_bc = false;
    lines[row].tokens = highlighter_.tokenize(lines[row].text, in_bc, out_bc);
    lines[row].dirty = false;
    if (row + 1 < num_lines()) {
        block_comment_starts_[row + 1] = out_bc;
    }
}

void Editor::rehighlight_from(int row) {
    if (row < 0) row = 0;
    int n = num_lines();
    for (int r = row; r < n; r++) {
        bool old_state = (r + 1 < n) ? block_comment_starts_[r + 1] : false;
        rehighlight_line(r);
        bool new_state = (r + 1 < n) ? block_comment_starts_[r + 1] : false;
        // If block comment state didn't change, subsequent lines are unaffected
        if (r > row && !lines[r].dirty && old_state == new_state) break;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Key dispatch
// ─────────────────────────────────────────────────────────────────────────────
bool Editor::handle_key(const KeyEvent& ev) {
    switch (mode) {
        case Mode::Normal:  return handle_normal_key(ev);
        case Mode::Search:  return handle_search_key(ev);
        case Mode::Replace: return handle_replace_key(ev);
        case Mode::SaveAs:  return handle_save_as_key(ev);
        case Mode::Quit:    return handle_quit_key(ev);
    }
    return true;
}

bool Editor::handle_normal_key(const KeyEvent& ev) {
    switch (ev.key) {
        case Key::ArrowUp:        clear_selection(); move_up();             break;
        case Key::ArrowDown:      clear_selection(); move_down();           break;
        case Key::ArrowLeft:      clear_selection(); move_left();           break;
        case Key::ArrowRight:     clear_selection(); move_right();          break;
        case Key::ShiftUp:        extend_selection_up();                    break;
        case Key::ShiftDown:      extend_selection_down();                  break;
        case Key::ShiftLeft:      extend_selection_left();                  break;
        case Key::ShiftRight:     extend_selection_right();                 break;
        case Key::CtrlArrowLeft:  clear_selection(); move_word_left();      break;
        case Key::CtrlArrowRight: clear_selection(); move_word_right();     break;
        case Key::Home:           clear_selection(); move_home();           break;
        case Key::End:            clear_selection(); move_end();            break;
        case Key::ShiftHome:      extend_selection_home();                  break;
        case Key::ShiftEnd:       extend_selection_end();                   break;
        case Key::PageUp:         clear_selection(); move_page_up();        break;
        case Key::PageDown:       clear_selection(); move_page_down();      break;
        case Key::Enter:          insert_newline();                         break;
        case Key::Tab:            insert_tab();                             break;
        case Key::Backspace:      backspace();                              break;
        case Key::Delete:         delete_char();                            break;
        case Key::CtrlS:          save_file();                              break;
        case Key::CtrlF:          enter_search_mode();                      break;
        case Key::CtrlH:          enter_replace_mode();                     break;
        case Key::CtrlZ:          undo();                                   break;
        case Key::CtrlY:          redo();                                   break;
        case Key::CtrlA:          select_all();                             break;
        case Key::CtrlC:          copy_selection();                         break;
        case Key::CtrlX:          cut_selection();                          break;
        case Key::CtrlV:          paste();                                  break;
        case Key::CtrlQ:
        case Key::CtrlW:          return handle_quit();
        case Key::AltW:           soft_wrap = !soft_wrap;                   break;
        case Key::F3:             search_next();                            break;
        case Key::ShiftF3:        search_prev();                            break;
        case Key::Char:
            clear_selection();
            insert_char(ev.codepoint);
            break;
        default: break;
    }
    return true;
}

bool Editor::handle_search_key(const KeyEvent& ev) {
    if (ev.key == Key::Escape) {
        mode = Mode::Normal;
        // Keep matches highlighted for F3/ShiftF3
        return true;
    }
    if (ev.key == Key::Enter) {
        search_next();
        mode = Mode::Normal;
        return true;
    }
    if (ev.key == Key::F3) { search_next(); return true; }
    if (ev.key == Key::ShiftF3) { search_prev(); return true; }
    if (ev.key == Key::Backspace) {
        if (!command_bar_text.empty()) {
            command_bar_text.pop_back();
            update_search_results();
        }
        return true;
    }
    if (ev.key == Key::Char) {
        char buf[4]; int n = encode_utf8(ev.codepoint, buf);
        command_bar_text.append(buf, n);
        update_search_results();
        // Jump to first result as you type
        if (!search_matches_.empty()) {
            current_match_ = search_engine_.find_next(search_matches_, cursor_row, cursor_col);
            if (current_match_ >= 0) {
                const Match& m = search_matches_[current_match_];
                cursor_row = m.row;
                cursor_col = m.col_start;
                desired_col = current_visual_col();
                ensure_cursor_visible();
            }
        }
        return true;
    }
    return true;
}

bool Editor::handle_replace_key(const KeyEvent& ev) {
    if (ev.key == Key::Escape) {
        mode = Mode::Normal;
        replace_phase_ = false;
        return true;
    }
    if (!replace_phase_) {
        // Phase 1: entering search string
        if (ev.key == Key::Enter) {
            search_engine_.query = command_bar_text;
            search_matches_ = search_engine_.find_all(lines);
            current_match_ = search_engine_.find_next(search_matches_, cursor_row, cursor_col);
            replace_phase_ = true;
            replace_string_ = "";
            command_bar_text = "";
            return true;
        }
        if (ev.key == Key::Backspace) {
            if (!command_bar_text.empty()) command_bar_text.pop_back();
            return true;
        }
        if (ev.key == Key::Char) {
            char buf[4]; int n = encode_utf8(ev.codepoint, buf);
            command_bar_text.append(buf, n);
            return true;
        }
    } else {
        // Phase 2: entering replacement string
        if (ev.key == Key::Enter) {
            replace_string_ = command_bar_text;
            do_replace_current();
            command_bar_text = replace_string_;
            replace_phase_ = true;  // stay in phase 2 for next replace
            return true;
        }
        if (ev.key == Key::CtrlA) {
            // Ctrl+A in replace mode = replace all
            replace_string_ = command_bar_text;
            do_replace_all();
            mode = Mode::Normal;
            replace_phase_ = false;
            return true;
        }
        if (ev.key == Key::Backspace) {
            if (!command_bar_text.empty()) command_bar_text.pop_back();
            return true;
        }
        if (ev.key == Key::Char) {
            char buf[4]; int n = encode_utf8(ev.codepoint, buf);
            command_bar_text.append(buf, n);
            return true;
        }
    }
    return true;
}

bool Editor::handle_save_as_key(const KeyEvent& ev) {
    if (ev.key == Key::Escape) {
        mode = Mode::Normal;
        return true;
    }
    if (ev.key == Key::Enter) {
        if (!command_bar_text.empty()) {
            save_file_as(command_bar_text);
        }
        mode = Mode::Normal;
        command_bar_text = "";
        return true;
    }
    if (ev.key == Key::Backspace) {
        if (!command_bar_text.empty()) command_bar_text.pop_back();
        return true;
    }
    if (ev.key == Key::Char) {
        char buf[4]; int n = encode_utf8(ev.codepoint, buf);
        command_bar_text.append(buf, n);
        return true;
    }
    return true;
}

bool Editor::handle_quit_key(const KeyEvent& ev) {
    if (ev.key == Key::Char) {
        if (ev.codepoint == 'y' || ev.codepoint == 'Y') return false;  // quit
        if (ev.codepoint == 'n' || ev.codepoint == 'N') {
            mode = Mode::Normal;
            return true;
        }
    }
    if (ev.key == Key::Escape) {
        mode = Mode::Normal;
        return true;
    }
    return true;
}

bool Editor::handle_quit() {
    if (modified) {
        mode = Mode::Quit;
        command_bar_text = "Unsaved changes. Quit? (y/n)";
        return true;
    }
    return false;  // signal quit
}
