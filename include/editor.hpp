#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "line.hpp"
#include "syntax.hpp"
#include "undo_stack.hpp"
#include "clipboard.hpp"
#include "search.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// Selection — character-range in the document
// ─────────────────────────────────────────────────────────────────────────────
struct Selection {
    int anchor_row = 0, anchor_col = 0;
    int active_row = 0, active_col = 0;
    bool active = false;

    // Check if (row, byte_col) falls inside the selected range
    bool contains(int row, int col) const;

    // Fill r1/c1 (start) and r2/c2 (end) in document order
    void normalized(int& r1, int& c1, int& r2, int& c2) const;
};

// ─────────────────────────────────────────────────────────────────────────────
// KeyEvent — forward-declared here so editor.hpp compiles alone
// ─────────────────────────────────────────────────────────────────────────────
struct KeyEvent;  // defined in input_handler.hpp

// ─────────────────────────────────────────────────────────────────────────────
// Editor — central model: buffer, cursor, viewport, editing ops
// ─────────────────────────────────────────────────────────────────────────────
class Editor {
public:
    // ── Buffer ────────────────────────────────────────────────────────────────
    std::vector<Line> lines;

    // ── Cursor ────────────────────────────────────────────────────────────────
    int cursor_row = 0;
    int cursor_col = 0;     // byte offset in current line
    int desired_col = 0;    // visual column, preserved across up/down

    // ── Viewport ──────────────────────────────────────────────────────────────
    int scroll_row = 0;
    int scroll_col = 0;
    int term_rows  = 24;
    int term_cols  = 80;

    // ── State ─────────────────────────────────────────────────────────────────
    std::string filename;
    bool modified  = false;
    bool soft_wrap = false;
    int  tab_width = 4;

    // ── Mode ──────────────────────────────────────────────────────────────────
    enum class Mode { Normal, Search, Replace, SaveAs, Quit };
    Mode mode = Mode::Normal;
    std::string command_bar_text;

    // ── Selection ─────────────────────────────────────────────────────────────
    Selection selection_;

    // ── Search ────────────────────────────────────────────────────────────────
    SearchEngine search_engine_;
    std::vector<Match> search_matches_;
    int current_match_ = -1;
    std::string replace_string_;
    bool replace_phase_ = false;  // true = entering replace string

    // ── Clipboard ─────────────────────────────────────────────────────────────
    Clipboard clipboard_;

    // ── Syntax ────────────────────────────────────────────────────────────────
    SyntaxHighlighter highlighter_;
    std::vector<bool>  block_comment_starts_;   // per-line carry state

    // ── Undo/Redo ─────────────────────────────────────────────────────────────
    UndoStack undo_stack_;
    bool last_op_was_char_ = false;  // for undo grouping

    // ── Language ──────────────────────────────────────────────────────────────
    std::string language_;

    // ─────────────────────────────────────────────────────────────────────────
    // Constructor / init
    // ─────────────────────────────────────────────────────────────────────────
    Editor();
    void resize(int rows, int cols);
    void ensure_cursor_visible();

    // ─────────────────────────────────────────────────────────────────────────
    // Key dispatch
    // ─────────────────────────────────────────────────────────────────────────
    bool handle_key(const KeyEvent& ev);

private:
    bool handle_normal_key(const KeyEvent& ev);
    bool handle_search_key(const KeyEvent& ev);
    bool handle_replace_key(const KeyEvent& ev);
    bool handle_save_as_key(const KeyEvent& ev);
    bool handle_quit_key(const KeyEvent& ev);
    bool handle_quit();

public:
    // ─────────────────────────────────────────────────────────────────────────
    // Cursor movement
    // ─────────────────────────────────────────────────────────────────────────
    void move_up();
    void move_down();
    void move_left();
    void move_right();
    void move_home();
    void move_end();
    void move_page_up();
    void move_page_down();
    void move_word_left();
    void move_word_right();

    // ─────────────────────────────────────────────────────────────────────────
    // Selection movement
    // ─────────────────────────────────────────────────────────────────────────
    void extend_selection_up();
    void extend_selection_down();
    void extend_selection_left();
    void extend_selection_right();
    void extend_selection_home();
    void extend_selection_end();

    // ─────────────────────────────────────────────────────────────────────────
    // Editing
    // ─────────────────────────────────────────────────────────────────────────
    void insert_char(uint32_t codepoint);
    void insert_newline();
    void backspace();
    void delete_char();
    void insert_tab();

    // ─────────────────────────────────────────────────────────────────────────
    // Selection helpers
    // ─────────────────────────────────────────────────────────────────────────
    void clear_selection();
    void select_all();
    std::string selected_text() const;
    void delete_selection();
    void copy_selection();
    void cut_selection();
    void paste();

    // ─────────────────────────────────────────────────────────────────────────
    // File I/O
    // ─────────────────────────────────────────────────────────────────────────
    void load_file(const std::string& path);
    void save_file();
    void save_file_as(const std::string& path);

    // ─────────────────────────────────────────────────────────────────────────
    // Search / Replace
    // ─────────────────────────────────────────────────────────────────────────
    void enter_search_mode();
    void enter_replace_mode();
    void search_next();
    void search_prev();
    void do_replace_current();
    void do_replace_all();
    void update_search_results();

    // ─────────────────────────────────────────────────────────────────────────
    // Undo / Redo
    // ─────────────────────────────────────────────────────────────────────────
    void undo();
    void redo();
    void take_snapshot();

    // ─────────────────────────────────────────────────────────────────────────
    // Syntax highlighting
    // ─────────────────────────────────────────────────────────────────────────
    void set_language(const std::string& lang_name);
    void rehighlight_line(int row);
    void rehighlight_from(int row);

    // ─────────────────────────────────────────────────────────────────────────
    // UTF-8 helpers (static — can be used by Renderer too)
    // ─────────────────────────────────────────────────────────────────────────
    static int  utf8_char_len(unsigned char c);
    static bool utf8_is_continuation(unsigned char c);
    static int  visual_col(const std::string& line, int byte_pos, int tab_width);
    static int  byte_pos_from_visual(const std::string& line, int vis_col, int tab_width);
    int current_visual_col() const;
    int line_visual_width(int row) const;

    // ─────────────────────────────────────────────────────────────────────────
    // Clamp helpers
    // ─────────────────────────────────────────────────────────────────────────
    void clamp_cursor();
    int  num_lines() const { return static_cast<int>(lines.size()); }
};
