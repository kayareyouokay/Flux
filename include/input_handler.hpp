#pragma once
#include <termios.h>
#include <cstdint>

// ─────────────────────────────────────────────────────────────────────────────
// Key codes
// ─────────────────────────────────────────────────────────────────────────────
enum class Key : int {
    Unknown = 0,
    Char,               // data = Unicode codepoint
    Enter,
    Backspace,
    Delete,
    Escape,
    Tab,
    ArrowUp, ArrowDown, ArrowLeft, ArrowRight,
    ShiftUp, ShiftDown, ShiftLeft, ShiftRight,
    CtrlArrowLeft, CtrlArrowRight,
    Home, End,
    ShiftHome, ShiftEnd,
    PageUp, PageDown,
    CtrlA, CtrlC, CtrlD, CtrlF, CtrlH, CtrlQ, CtrlR,
    CtrlS, CtrlV, CtrlW, CtrlX, CtrlY, CtrlZ,
    AltW,   // soft-wrap toggle (ESC w)
    F3, ShiftF3,
    Resize, // SIGWINCH
};

struct KeyEvent {
    Key      key;
    uint32_t codepoint = 0;  // valid when key == Key::Char
};

// ─────────────────────────────────────────────────────────────────────────────
// InputHandler — raw terminal I/O + escape sequence parsing
// ─────────────────────────────────────────────────────────────────────────────
class InputHandler {
public:
    InputHandler();
    ~InputHandler();

    KeyEvent readKey();
    void enterRawMode();
    void exitRawMode();

private:
    struct termios orig_termios_;
    bool raw_mode_ = false;

    int      readByte();                     // blocking read of 1 byte
    uint32_t readUtf8(int first_byte);       // decode multi-byte UTF-8
};

// Set by SIGWINCH signal handler
extern volatile bool g_resize_pending;
