# flux — Terminal Text Editor

```
 ███████╗██╗     ██╗   ██╗██╗  ██╗
 ██╔════╝██║     ██║   ██║╚██╗██╔╝
 █████╗  ██║     ██║   ██║ ╚███╔╝ 
 ██╔══╝  ██║     ██║   ██║ ██╔██╗ 
 ██║     ███████╗╚██████╔╝██╔╝ ██╗
 ╚═╝     ╚══════╝ ╚═════╝ ╚═╝  ╚═╝
```

**flux** is a lightweight, fast terminal text editor written in C++17.  
It supports syntax highlighting for C++, Python, JavaScript, Markdown, and JSON,  
multi-level undo/redo, selection, search/replace, and system clipboard integration.

---

## Features

- **UTF-8 aware** cursor movement and editing
- **Syntax highlighting** for C++, Python, JavaScript, Markdown, JSON
- **Multi-level undo/redo** (Ctrl+Z / Ctrl+Y) — up to 100 levels
- **Selection** with Shift+Arrow keys, Ctrl+A (select all)
- **Cut/Copy/Paste** — integrates with system clipboard (pbcopy on macOS, xclip/xsel on Linux)
- **Incremental search** (Ctrl+F) with live highlighting
- **Find & Replace** (Ctrl+H) — replace one or all
- **Horizontal & vertical scrolling**
- **Soft-wrap toggle** (Alt+W)
- **Auto-indent** on Enter
- **Smart Home** (first non-whitespace, then column 0)
- **Word-jump** (Ctrl+Left / Ctrl+Right)
- **Save-As** mode when saving a new file
- **Terminal resize** (SIGWINCH) handling
- **Double-buffered renderer** — only redraws changed lines

---

## Build

```bash
git clone <url>
cd flux
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/flux [file]
```

### Debug build

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build
```

**Requirements:**
- C++17 compiler (clang++ or g++)
- CMake ≥ 3.16
- POSIX environment (macOS or Linux)

---

## Usage

```bash
# Open a file
./flux myfile.cpp

# Open a new buffer
./flux
```

---

## Keybindings

| Key                  | Action                              |
|----------------------|-------------------------------------|
| `Ctrl+S`             | Save file                           |
| `Ctrl+Q` / `Ctrl+W`  | Quit (prompts if unsaved)           |
| `Ctrl+Z`             | Undo                                |
| `Ctrl+Y`             | Redo                                |
| `Ctrl+F`             | Find (incremental search)           |
| `Ctrl+H`             | Find & Replace                      |
| `F3`                 | Find next                           |
| `Shift+F3`           | Find previous                       |
| `Ctrl+A`             | Select all                          |
| `Ctrl+C`             | Copy selection                      |
| `Ctrl+X`             | Cut selection                       |
| `Ctrl+V`             | Paste                               |
| `Alt+W`              | Toggle soft word-wrap               |
| `Arrow keys`         | Move cursor                         |
| `Shift+Arrows`       | Extend selection                    |
| `Ctrl+Left/Right`    | Move by word                        |
| `Home`               | Smart home (indent → col 0)         |
| `End`                | End of line                         |
| `Shift+Home/End`     | Extend selection to home/end        |
| `Page Up/Down`       | Scroll by page                      |
| `Tab`                | Insert spaces to next tab stop      |
| `Enter`              | New line with auto-indent           |
| `Backspace`          | Delete character left               |
| `Delete`             | Delete character right              |
| `Esc`                | Cancel current mode / clear search  |

### Search mode (`Ctrl+F`)

- Type to search incrementally
- `Enter` — jump to next match
- `F3` / `Shift+F3` — next / previous
- `Esc` — return to Normal mode (highlights stay)

### Replace mode (`Ctrl+H`)

- Type search string, press `Enter`
- Type replacement string
- `Enter` — replace current match, move to next
- `Ctrl+A` — replace **all** matches
- `Esc` — cancel

---

## Architecture

```
┌─────────────────────────────────────────┐
│               main.cpp                  │
│  event loop: InputHandler → Editor      │
│              Editor → Renderer          │
└──────────────┬──────────────────────────┘
               │
   ┌───────────▼───────────┐
   │       Editor           │ ← owns Lines, cursor, mode, selection
   │  ┌─────────────────┐   │
   │  │  UndoStack       │   │
   │  │  SearchEngine    │   │
   │  │  SyntaxHighlight │   │
   │  │  Clipboard       │   │
   │  └─────────────────┘   │
   └───────────┬─────────────┘
               │
   ┌───────────▼───────────┐   ┌─────────────────┐
   │      Renderer          │   │  InputHandler    │
   │  double-buffer diff    │   │  escape seqs     │
   │  ANSI escape output    │   │  UTF-8 decode    │
   └────────────────────────┘   └─────────────────┘
```

### Data structures

- **`std::vector<Line>`** — the document. Each `Line` holds raw UTF-8 text and a token cache.
- **`GapBuffer<T>`** — generic gap buffer (used in the codebase, available for future per-line use).
- **`UndoStack`** — bounded vector of `EditorSnapshot`s (full document copies). Efficient because most edits touch only a few lines (the snapshot uses `std::vector<Line>` which shares strings via copy-on-write in most STL impls).
- **`SyntaxHighlighter`** — data-driven, no virtual dispatch. Language definitions are `LanguageDef` structs with keyword lists, comment tokens, and string delimiters.

---

## Language Support

| Language   | Extension(s)                   | Features                              |
|------------|-------------------------------|---------------------------------------|
| C++        | `.cpp .cxx .cc .c .h .hpp`    | Keywords, types, strings, preprocessor, `//` and `/* */` comments |
| Python     | `.py`                         | Keywords, types, `#` comments, triple-quoted strings |
| JavaScript | `.js .ts .jsx .tsx`           | Keywords, types, `//` and `/* */`, template literals |
| Markdown   | `.md .markdown`               | Headings, bold/italic, code spans, links, blockquotes |
| JSON       | `.json .jsonc`                | Strings (key vs value), numbers, `true/false/null` |

---

## Known Limitations

- No mouse support
- No split panes or tabs
- Very wide lines are clipped (no soft-wrap on the right edge for long lines)
- System clipboard integration requires `pbcopy`/`pbpaste` (macOS) or `xclip`/`xsel` (Linux)
- `GapBuffer<T>` is implemented but `std::string` is used directly in `Line.text` for simplicity
