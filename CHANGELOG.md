# Changelog

All notable changes to **flux** are documented here.

---

## [Unreleased]

## [0.9.0] — fix/edge-cases

### Fixed
- UTF-8 cursor advance: `move_right()` now uses `utf8_char_len()` to skip whole multi-byte sequences; `utf8_is_continuation()` helper added
- Terminal resize: SIGWINCH handler sets `g_resize_pending`, main loop checks before each `readKey()` and calls `editor.resize()` + `renderer.force_full_redraw()`
- Empty file: `lines` always has at least one `Line`; after delete on the last empty line, file never shrinks below 1 line
- Long lines: `scroll_col` clamped; `render_line()` clips output to `term_cols - gutter_width`
- Large file performance: only re-highlights dirty lines; block comment state propagation stops when state is stable
- Backspace at col 0: joins with previous line correctly via `lines[cursor_row-1].text += lines[cursor_row].text`
- Delete at end of line: joins next line via `lines[cursor_row].text += lines[cursor_row+1].text`
- Page Up/Down: clamped to `[0, num_lines()-1]`
- Shift+Home / Shift+End: implemented `extend_selection_home()` / `extend_selection_end()`
- Save on new file: correctly falls through to SaveAs mode when `filename` is empty

---

## [0.8.0] — feat/syntax-highlighting

### Added
- `SyntaxHighlighter` class driven by `LanguageDef` structs
- Language definitions: C++, Python, JavaScript, Markdown, JSON
- Block comment carry state (`block_comment_starts_` per-line vector)
- `rehighlight_from(row)`: propagates highlighting from edited row forward, stops when block comment state stabilizes
- Token colors mapped to ANSI codes in `Renderer::ansi_color()`
- Markdown special-case tokenizer: headings, bold/italic, inline code, links, blockquotes
- JSON special-case tokenizer: keys (Type), string values (String), numbers, literals

---

## [0.7.0] — feat/search-replace

### Added
- `SearchEngine` with `find_all()`, `find_next()`, `find_prev()`
- Case-insensitive search with `to_lower()`
- `replace_in_line()` static helper
- Editor search mode (Ctrl+F): incremental search, live match highlighting, F3/Shift+F3 navigation
- Editor replace mode (Ctrl+H): two-phase (search then replacement), replace current (Enter), replace all (Ctrl+A)
- Current match highlighted in bright yellow; other matches in dim yellow
- Match list stored in `search_matches_`, `current_match_` index

---

## [0.6.0] — feat/selection-clipboard

### Added
- `Selection` struct with anchor/active points and `contains()`, `normalized()`
- `Clipboard` class with internal and system clipboard (`pbcopy`/`pbpaste`, `xclip`, `xsel`)
- `extend_selection_up/down/left/right/home/end()` with Shift+Arrow key bindings
- `select_all()` (Ctrl+A)
- `selected_text()`, `delete_selection()`, `copy_selection()`, `cut_selection()`, `paste()`
- Selection rendering: reverse video highlight in `Renderer::render_line()`
- Multi-line paste support

---

## [0.5.0] — feat/undo-redo

### Added
- `EditorSnapshot` (full document copy) and `UndoStack` (bounded to 100 levels)
- `take_snapshot()` called before each destructive edit
- Consecutive char inserts grouped into one undo step (`last_op_was_char_` flag)
- Ctrl+Z (undo), Ctrl+Y (redo)
- Undo/redo restores cursor position, line content, and modified flag

---

## [0.4.0] — feat/file-io

### Added
- `FileIO::load()`: reads file in binary mode, splits on `\n`, strips `\r`
- `FileIO::save()`: writes lines joined by `\n` with trailing newline
- `FileIO::detect_language()`: maps file extensions to language IDs
- `Editor::load_file()`: calls FileIO, resets cursor and undo history
- `Editor::save_file()`: falls through to SaveAs if filename is empty
- `Editor::save_file_as()`: sets filename and saves
- `modified` flag: set on any edit, cleared on save
- `handle_quit()`: prompts if modified, quits if clean

---

## [0.3.0] — feat/input-handler

### Added
- `Editor::handle_key()` dispatcher: Normal / Search / Replace / SaveAs / Quit modes
- `handle_normal_key()`: full key → action mapping
- All cursor movement, editing, and selection keybindings wired up
- Quit prompt mode (y/n confirmation when unsaved changes exist)

---

## [0.2.0] — feat/terminal-renderer

### Added
- `InputHandler` with raw mode (`termios`), UTF-8 decode, escape sequence state machine
- `SIGWINCH` handler → `g_resize_pending`
- `Renderer` with double-buffered diff rendering
- Gutter with right-aligned, dim line numbers
- Status bar with filename, modified flag, language, position, line count
- Command bar with mode-specific prompts
- ANSI color output: cursor hide/show, cursor positioning

---

## [0.1.0] — feat/core-buffer

### Added
- Generic `GapBuffer<T>` with O(1) amortized insert/delete
- `Line` struct with UTF-8 text and syntax token cache
- `Editor` class with cursor, viewport, UTF-8-aware movement
- `utf8_char_len()`, `utf8_is_continuation()`, `visual_col()`, `byte_pos_from_visual()`
- `SyntaxHighlighter` stub with `TokenSpan` and `TokenColor`

---

## [0.0.0] — chore/scaffold

### Added
- Initial project structure: `include/`, `src/`, `CMakeLists.txt`, `README.md`
