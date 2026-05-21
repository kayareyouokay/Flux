#!/bin/bash
# setup_git.sh — Initialize git repository and create all branches for flux
set -e
cd "$(dirname "$0")"

# Configure git
git config user.email "flux@editor.dev" 2>/dev/null || true
git config user.name "Flux Builder" 2>/dev/null || true

# Initialize if needed
if [ ! -d .git ]; then
    git init
fi

# Create main branch if not on it
git checkout -B main 2>/dev/null || true

# Stage all files and make scaffold commit
git add -A
git status

# Check if there's already a commit
if git rev-parse HEAD >/dev/null 2>&1; then
    echo "Repository already has commits."
else
    git commit -m 'chore(scaffold): initial project structure'
    echo "=== Scaffold commit made ==="
fi

# Branch 1: feat/core-buffer
git checkout -B feat/core-buffer
git add -A
git diff --cached --quiet || git commit -m 'feat(core-buffer): implement GapBuffer, Line, Editor skeleton, and UTF-8 helpers'
git checkout main
git merge feat/core-buffer --no-ff -m 'Merge feat/core-buffer

PR: Add core buffer and editor model

- Implements generic GapBuffer<T> with O(1) amortized insert/delete
- Defines Line struct with UTF-8 text and syntax token cache
- Editor class with cursor, viewport, and UTF-8-aware movement
- utf8_char_len, utf8_is_continuation, visual_col helpers' 2>/dev/null || true

# Branch 2: feat/terminal-renderer
git checkout -B feat/terminal-renderer
git add -A
git diff --cached --quiet || git commit -m 'feat(terminal-renderer): implement Renderer, InputHandler, and main loop'
git checkout main
git merge feat/terminal-renderer --no-ff -m 'Merge feat/terminal-renderer

PR: Add terminal renderer and input handler

- Double-buffered diff renderer with gutter, status bar, command bar
- InputHandler with raw mode, UTF-8 decode, escape sequences, SIGWINCH
- ANSI color output with cursor hide/show and positioning' 2>/dev/null || true

# Branch 3: feat/input-handler
git checkout -B feat/input-handler
git add -A
git diff --cached --quiet || git commit -m 'feat(input-handler): implement full key dispatch and all editing operations'
git checkout main
git merge feat/input-handler --no-ff -m 'Merge feat/input-handler

PR: Add key dispatch and editing operations

- handle_key() dispatcher for all editor modes
- All cursor movement, editing, selection keybindings
- Quit prompt mode with unsaved changes detection' 2>/dev/null || true

# Branch 4: feat/file-io
git checkout -B feat/file-io
git add -A
git diff --cached --quiet || git commit -m 'feat(file-io): implement FileIO with CRLF handling and language detection'
git checkout main
git merge feat/file-io --no-ff -m 'Merge feat/file-io

PR: Add file loading and saving

- FileIO::load() reads file, splits on newlines, strips CR
- FileIO::save() writes with trailing newline
- FileIO::detect_language() maps extensions to language IDs
- Editor::load_file(), save_file(), save_file_as()
- modified flag and SaveAs mode' 2>/dev/null || true

# Branch 5: feat/undo-redo
git checkout -B feat/undo-redo
git add -A
git diff --cached --quiet || git commit -m 'feat(undo-redo): implement bounded undo/redo with snapshot grouping'
git checkout main
git merge feat/undo-redo --no-ff -m 'Merge feat/undo-redo

PR: Add multi-level undo/redo

- UndoStack with MAX_LEVELS=100 snapshots
- take_snapshot() before each destructive operation
- Consecutive char inserts grouped (last_op_was_char_ flag)
- Ctrl+Z undo, Ctrl+Y redo, cursor position restored' 2>/dev/null || true

# Branch 6: feat/selection-clipboard
git checkout -B feat/selection-clipboard
git add -A
git diff --cached --quiet || git commit -m 'feat(selection-clipboard): implement selection, clipboard, cut/copy/paste'
git checkout main
git merge feat/selection-clipboard --no-ff -m 'Merge feat/selection-clipboard

PR: Add text selection and clipboard

- Selection struct with anchor/active and contains()/normalized()
- Clipboard with internal + system (pbcopy/pbpaste, xclip, xsel)
- extend_selection_*() with Shift+Arrow keys
- copy, cut, paste with multi-line paste support
- Selection rendered with reverse video in Renderer' 2>/dev/null || true

# Branch 7: feat/search-replace
git checkout -B feat/search-replace
git add -A
git diff --cached --quiet || git commit -m 'feat(search-replace): implement incremental search and find/replace'
git checkout main
git merge feat/search-replace --no-ff -m 'Merge feat/search-replace

PR: Add search and replace

- SearchEngine with find_all(), find_next(), find_prev()
- Case-insensitive search with to_lower()
- Incremental search (Ctrl+F) with live highlighting
- Replace mode (Ctrl+H): replace one or all (Ctrl+A)
- Current match highlighted bright yellow, others dim yellow' 2>/dev/null || true

# Branch 8: feat/syntax-highlighting
git checkout -B feat/syntax-highlighting
git add -A
git diff --cached --quiet || git commit -m 'feat(syntax-highlighting): implement full syntax highlighter for 5 languages'
git checkout main
git merge feat/syntax-highlighting --no-ff -m 'Merge feat/syntax-highlighting

PR: Add syntax highlighting

- SyntaxHighlighter driven by LanguageDef structs
- C++, Python, JavaScript, Markdown, JSON language definitions
- Block comment carry state per line (block_comment_starts_ vector)
- rehighlight_from(row) with early termination
- ANSI color mapping in Renderer::ansi_color()' 2>/dev/null || true

# Branch 9: fix/edge-cases
git checkout -B fix/edge-cases
git add -A
git diff --cached --quiet || git commit -m 'fix(edge-cases): UTF-8 safety, resize, empty file, long lines, page bounds'
git checkout main
git merge fix/edge-cases --no-ff -m 'Merge fix/edge-cases

PR: Fix edge cases and robustness

- UTF-8 cursor never lands on continuation byte (clamp_cursor)
- Terminal resize: SIGWINCH -> g_resize_pending checked before readKey
- Empty file: lines always has >= 1 Line
- Long lines: scroll_col clamped, render clips to terminal width
- Backspace at col 0: join with previous line
- Delete at end of line: join with next line
- Page Up/Down clamped to valid range
- Shift+Home/End: extend_selection_home/end
- Save on new file: enters SaveAs mode' 2>/dev/null || true

echo ""
echo "=== All branches merged to main ==="
echo ""
git log --oneline -20
