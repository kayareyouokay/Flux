#pragma once
#include <vector>
#include <cstddef>
#include <string>
#include <stdexcept>
#include <algorithm>

// ─────────────────────────────────────────────────────────────────────────────
// GapBuffer<T> — O(1) amortized insert/delete near the cursor position
//
// Layout:  [ data_before_gap ][ ~~~~~~ gap ~~~~~~ ][ data_after_gap ]
//           0 .. gap_start_-1                      gap_end_ .. buf_.size()-1
//
// Logical indices [0, size()) skip the gap entirely.
// ─────────────────────────────────────────────────────────────────────────────
template <typename T>
class GapBuffer {
public:
    static constexpr size_t DEFAULT_GAP = 16;

    GapBuffer() {
        buf_.resize(DEFAULT_GAP);
        gap_start_ = 0;
        gap_end_   = DEFAULT_GAP;
    }

    // ── Size ──────────────────────────────────────────────────────────────────
    size_t size() const {
        return buf_.size() - (gap_end_ - gap_start_);
    }

    bool empty() const { return size() == 0; }

    // ── Element access (logical index) ────────────────────────────────────────
    T& at(size_t pos) {
        if (pos >= size()) throw std::out_of_range("GapBuffer::at");
        return buf_[physical(pos)];
    }

    const T& at(size_t pos) const {
        if (pos >= size()) throw std::out_of_range("GapBuffer::at");
        return buf_[physical(pos)];
    }

    T& operator[](size_t pos) { return buf_[physical(pos)]; }
    const T& operator[](size_t pos) const { return buf_[physical(pos)]; }

    // ── Insert ────────────────────────────────────────────────────────────────
    void insert(size_t pos, T val) {
        move_gap(pos);
        ensure_gap(1);
        buf_[gap_start_++] = std::move(val);
    }

    void insert(size_t pos, const T* data, size_t len) {
        if (len == 0) return;
        move_gap(pos);
        ensure_gap(len);
        for (size_t i = 0; i < len; ++i)
            buf_[gap_start_++] = data[i];
    }

    // ── Erase ─────────────────────────────────────────────────────────────────
    void erase(size_t pos, size_t len = 1) {
        if (len == 0) return;
        if (pos + len > size()) throw std::out_of_range("GapBuffer::erase");
        move_gap(pos);
        // Simply extend the gap rightward to "cover" the erased elements
        gap_end_ += len;
    }

    // ── Move gap to logical position pos ──────────────────────────────────────
    void move_gap(size_t pos) {
        if (pos == gap_start_) return;

        if (pos < gap_start_) {
            // Shift elements right: move [pos, gap_start_) → gap_end_-(gap_start_-pos)
            size_t n = gap_start_ - pos;
            std::move_backward(buf_.begin() + pos,
                               buf_.begin() + gap_start_,
                               buf_.begin() + gap_end_);
            gap_start_ = pos;
            gap_end_  -= n;
        } else {
            // pos > gap_start_: shift elements after gap left
            // logical pos → physical = pos + gap_size, but we want gap_start_ to be pos
            size_t gap_size = gap_end_ - gap_start_;
            size_t phys_pos = pos + gap_size; // physical position of logical pos
            size_t n = phys_pos - gap_end_;
            std::move(buf_.begin() + gap_end_,
                      buf_.begin() + gap_end_ + n,
                      buf_.begin() + gap_start_);
            gap_start_ = phys_pos - gap_size + n; // = pos
            gap_end_   = phys_pos;
        }
    }

    // ── Convert to string (only meaningful when T == char) ────────────────────
    std::string to_string() const {
        static_assert(std::is_same<T, char>::value,
                      "to_string() only valid for GapBuffer<char>");
        std::string result;
        result.reserve(size());
        for (size_t i = 0; i < gap_start_; ++i)
            result += buf_[i];
        for (size_t i = gap_end_; i < buf_.size(); ++i)
            result += buf_[i];
        return result;
    }

    // ── Iterate in logical order ───────────────────────────────────────────────
    void for_each(std::function<void(const T&)> fn) const {
        for (size_t i = 0; i < gap_start_; ++i) fn(buf_[i]);
        for (size_t i = gap_end_; i < buf_.size(); ++i) fn(buf_[i]);
    }

private:
    std::vector<T> buf_;
    size_t gap_start_ = 0;
    size_t gap_end_   = 0;

    // Map logical index to physical buffer index
    size_t physical(size_t logical) const {
        return logical < gap_start_ ? logical : logical + (gap_end_ - gap_start_);
    }

    // Ensure the gap is at least 'needed' elements wide
    void ensure_gap(size_t needed) {
        size_t gap_size = gap_end_ - gap_start_;
        if (gap_size >= needed) return;

        // Grow: new gap = max(needed, DEFAULT_GAP) * 2
        size_t new_gap = std::max(needed, DEFAULT_GAP) * 2;
        size_t old_size = buf_.size();
        size_t after_gap_count = old_size - gap_end_;

        buf_.resize(old_size + new_gap - gap_size);
        // Move the post-gap data to the end of the new buffer
        std::move_backward(buf_.begin() + gap_end_,
                           buf_.begin() + old_size,
                           buf_.end());
        gap_end_ = buf_.size() - after_gap_count;
    }
};
