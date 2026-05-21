#include "undo_stack.hpp"
#include <algorithm>

// ─────────────────────────────────────────────────────────────────────────────
// UndoStack::push
// ─────────────────────────────────────────────────────────────────────────────
void UndoStack::push(EditorSnapshot snap) {
    // Discard redo history (everything after top_)
    if (top_ + 1 < static_cast<int>(stack_.size())) {
        stack_.erase(stack_.begin() + top_ + 1, stack_.end());
    }

    // Append new snapshot
    stack_.push_back(std::move(snap));
    top_ = static_cast<int>(stack_.size()) - 1;

    // Trim oldest entries if we exceed MAX_LEVELS
    if (static_cast<int>(stack_.size()) > MAX_LEVELS) {
        int excess = static_cast<int>(stack_.size()) - MAX_LEVELS;
        stack_.erase(stack_.begin(), stack_.begin() + excess);
        top_ = static_cast<int>(stack_.size()) - 1;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// UndoStack::can_undo / can_redo
// ─────────────────────────────────────────────────────────────────────────────
bool UndoStack::can_undo() const {
    return top_ >= 1;  // need at least 2 snapshots (current + previous)
}

bool UndoStack::can_redo() const {
    return top_ >= 0 && top_ + 1 < static_cast<int>(stack_.size());
}

// ─────────────────────────────────────────────────────────────────────────────
// UndoStack::undo
// Takes the current state (so it can be stored for redo) and returns previous.
// ─────────────────────────────────────────────────────────────────────────────
EditorSnapshot UndoStack::undo(const EditorSnapshot& current) {
    if (!can_undo()) return current;

    // Replace the top entry with the caller's current state (for redo)
    stack_[top_] = current;

    // Move back
    top_--;
    return stack_[top_];
}

// ─────────────────────────────────────────────────────────────────────────────
// UndoStack::redo
// ─────────────────────────────────────────────────────────────────────────────
EditorSnapshot UndoStack::redo(const EditorSnapshot& current) {
    if (!can_redo()) return current;

    // Save current into stack (in case the user undoes again)
    stack_[top_] = current;

    top_++;
    return stack_[top_];
}

// ─────────────────────────────────────────────────────────────────────────────
// UndoStack::clear
// ─────────────────────────────────────────────────────────────────────────────
void UndoStack::clear() {
    stack_.clear();
    top_ = -1;
}
