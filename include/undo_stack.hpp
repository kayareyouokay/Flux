#pragma once
#include <vector>
#include <string>
#include "line.hpp"

// ─────────────────────────────────────────────────────────────────────────────
// EditorSnapshot — full copy of editor state for undo/redo
// ─────────────────────────────────────────────────────────────────────────────
struct EditorSnapshot {
    std::vector<Line> lines;
    int cursor_row  = 0;
    int cursor_col  = 0;
    bool modified   = false;
};

// ─────────────────────────────────────────────────────────────────────────────
// UndoStack — a bounded history of editor snapshots
//
// Operations between the beginning and top_ are the undo history.
// Operations after top_ (but before stack_.size()) are the redo history.
// ─────────────────────────────────────────────────────────────────────────────
class UndoStack {
public:
    static constexpr int MAX_LEVELS = 100;

    // Push a new snapshot (discards any redo history)
    void push(EditorSnapshot snap);

    bool can_undo() const;
    bool can_redo() const;

    // Return the previous snapshot (caller supplies current as a parameter so
    // it can be saved into the redo list without requiring a separate push)
    EditorSnapshot undo(const EditorSnapshot& current);

    // Return the next snapshot
    EditorSnapshot redo(const EditorSnapshot& current);

    void clear();

private:
    std::vector<EditorSnapshot> stack_;
    int top_ = -1;  // index of the "current" undo position; -1 = empty
};
