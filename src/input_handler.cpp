#include "input_handler.hpp"

#include <unistd.h>
#include <termios.h>
#include <csignal>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <string>

// ─────────────────────────────────────────────────────────────────────────────
// Global resize flag
// ─────────────────────────────────────────────────────────────────────────────
volatile bool g_resize_pending = false;

static void sigwinch_handler(int /*sig*/) {
    g_resize_pending = true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Constructor / Destructor
// ─────────────────────────────────────────────────────────────────────────────
InputHandler::InputHandler() {
    // Install SIGWINCH handler
    struct sigaction sa{};
    sa.sa_handler = sigwinch_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = SA_RESTART;
    sigaction(SIGWINCH, &sa, nullptr);
}

InputHandler::~InputHandler() {
    exitRawMode();
}

// ─────────────────────────────────────────────────────────────────────────────
// Raw mode
// ─────────────────────────────────────────────────────────────────────────────
void InputHandler::enterRawMode() {
    if (raw_mode_) return;
    if (tcgetattr(STDIN_FILENO, &orig_termios_) < 0)
        throw std::runtime_error("tcgetattr failed");

    struct termios raw = orig_termios_;
    // Input flags: disable break signal, CR→NL mapping, parity check, strip bit
    raw.c_iflag &= ~static_cast<tcflag_t>(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
    // Output flags: disable post-processing
    raw.c_oflag &= ~static_cast<tcflag_t>(OPOST);
    // Control flags: set 8-bit chars
    raw.c_cflag |= static_cast<tcflag_t>(CS8);
    // Local flags: disable echo, canonical, signals, extended processing
    raw.c_lflag &= ~static_cast<tcflag_t>(ECHO | ICANON | ISIG | IEXTEN);
    // Min chars and timeout
    raw.c_cc[VMIN]  = 1;
    raw.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) < 0)
        throw std::runtime_error("tcsetattr failed");

    raw_mode_ = true;
}

void InputHandler::exitRawMode() {
    if (!raw_mode_) return;
    tcsetattr(STDIN_FILENO, TCSAFLUSH, &orig_termios_);
    raw_mode_ = false;
}

// ─────────────────────────────────────────────────────────────────────────────
// readByte — blocking read of one byte
// Returns -1 if SIGWINCH fired (resize pending)
// ─────────────────────────────────────────────────────────────────────────────
int InputHandler::readByte() {
    unsigned char c;
    while (true) {
        ssize_t n = ::read(STDIN_FILENO, &c, 1);
        if (n == 1) return static_cast<int>(c);
        if (n == -1) {
            if (errno == EINTR) {
                if (g_resize_pending) return -1;
                continue;
            }
        }
        return -1;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// readUtf8 — decode a multi-byte UTF-8 sequence given the first byte
// ─────────────────────────────────────────────────────────────────────────────
uint32_t InputHandler::readUtf8(int first_byte) {
    unsigned char c0 = static_cast<unsigned char>(first_byte);
    uint32_t cp;
    int extra;

    if ((c0 & 0x80) == 0) {
        return c0;  // ASCII
    } else if ((c0 & 0xE0) == 0xC0) {
        cp = c0 & 0x1F; extra = 1;
    } else if ((c0 & 0xF0) == 0xE0) {
        cp = c0 & 0x0F; extra = 2;
    } else if ((c0 & 0xF8) == 0xF0) {
        cp = c0 & 0x07; extra = 3;
    } else {
        return c0;  // invalid, return raw byte
    }

    for (int i = 0; i < extra; i++) {
        int b = readByte();
        if (b < 0) break;
        unsigned char cb = static_cast<unsigned char>(b);
        if ((cb & 0xC0) != 0x80) break;  // not a continuation byte
        cp = (cp << 6) | (cb & 0x3F);
    }
    return cp;
}

// ─────────────────────────────────────────────────────────────────────────────
// readKey — escape sequence state machine
// ─────────────────────────────────────────────────────────────────────────────
KeyEvent InputHandler::readKey() {
    KeyEvent ev{Key::Unknown, 0};

    int c = readByte();
    if (c < 0) {
        ev.key = Key::Resize;
        return ev;
    }

    // ── Control characters ────────────────────────────────────────────────
    switch (c) {
        case '\r':
        case '\n':  ev.key = Key::Enter;     return ev;
        case 127:   ev.key = Key::Backspace; return ev;
        case '\t':  ev.key = Key::Tab;       return ev;
        case 1:     ev.key = Key::CtrlA;     return ev;
        case 3:     ev.key = Key::CtrlC;     return ev;
        case 4:     ev.key = Key::CtrlD;     return ev;
        case 6:     ev.key = Key::CtrlF;     return ev;
        case 8:     ev.key = Key::CtrlH;     return ev;  // also Ctrl+H = Backspace on some
        case 17:    ev.key = Key::CtrlQ;     return ev;
        case 18:    ev.key = Key::CtrlR;     return ev;
        case 19:    ev.key = Key::CtrlS;     return ev;
        case 22:    ev.key = Key::CtrlV;     return ev;
        case 23:    ev.key = Key::CtrlW;     return ev;
        case 24:    ev.key = Key::CtrlX;     return ev;
        case 25:    ev.key = Key::CtrlY;     return ev;
        case 26:    ev.key = Key::CtrlZ;     return ev;
    }

    // ── ESC sequences ─────────────────────────────────────────────────────
    if (c == '\033') {
        // Set a short read timeout by temporarily adjusting VTIME
        // On macOS/Linux raw mode, a second read with VTIME=1 works differently.
        // We'll just try to read with O_NONBLOCK trick: use select or just read.
        // For simplicity, we use a non-blocking approach:
        struct termios t{};
        tcgetattr(STDIN_FILENO, &t);
        struct termios t2 = t;
        t2.c_cc[VMIN]  = 0;
        t2.c_cc[VTIME] = 1;  // 100ms timeout
        tcsetattr(STDIN_FILENO, TCSANOW, &t2);

        int c2 = readByte();

        // Restore
        tcsetattr(STDIN_FILENO, TCSANOW, &t);

        if (c2 < 0 || c2 == 0) {
            // Lone ESC
            ev.key = Key::Escape;
            return ev;
        }

        if (c2 == 'w') {
            ev.key = Key::AltW;
            return ev;
        }

        if (c2 == '[') {
            // CSI sequence
            // Read up to ~8 chars until we get a letter
            char seq[16] = {};
            int si = 0;
            while (si < 15) {
                int sc = readByte();
                if (sc < 0) break;
                seq[si++] = static_cast<char>(sc);
                if (sc >= 'A' && sc <= 'Z') break;
                if (sc == '~' || sc == 'R') break;
            }
            seq[si] = '\0';

            // Simple single-letter sequences
            if (si == 1) {
                switch (seq[0]) {
                    case 'A': ev.key = Key::ArrowUp;    return ev;
                    case 'B': ev.key = Key::ArrowDown;  return ev;
                    case 'C': ev.key = Key::ArrowRight; return ev;
                    case 'D': ev.key = Key::ArrowLeft;  return ev;
                    case 'H': ev.key = Key::Home;        return ev;
                    case 'F': ev.key = Key::End;         return ev;
                }
            }

            // Sequences ending with ~
            std::string s(seq, si);
            if (!s.empty() && s.back() == '~') {
                std::string num = s.substr(0, s.size() - 1);
                if (num == "1")  { ev.key = Key::Home;    return ev; }
                if (num == "3")  { ev.key = Key::Delete;  return ev; }
                if (num == "4")  { ev.key = Key::End;     return ev; }
                if (num == "5")  { ev.key = Key::PageUp;  return ev; }
                if (num == "6")  { ev.key = Key::PageDown;return ev; }
                if (num == "7")  { ev.key = Key::Home;    return ev; }
                if (num == "8")  { ev.key = Key::End;     return ev; }
                // Shift variants: 1;2~
                if (num == "1;2") { /* Shift+Home ? */ ev.key = Key::ShiftHome; return ev; }
                if (num == "4;2") { ev.key = Key::ShiftEnd; return ev; }
            }

            // Modifier sequences: ESC [ 1 ; mod X
            if (si >= 4 && seq[0] == '1' && seq[1] == ';') {
                char mod = seq[2];
                char final_char = seq[3];
                // mod: 2=Shift, 5=Ctrl, 6=Ctrl+Shift
                if (mod == '2') {
                    switch (final_char) {
                        case 'A': ev.key = Key::ShiftUp;    return ev;
                        case 'B': ev.key = Key::ShiftDown;  return ev;
                        case 'C': ev.key = Key::ShiftRight; return ev;
                        case 'D': ev.key = Key::ShiftLeft;  return ev;
                        case 'H': ev.key = Key::ShiftHome;  return ev;
                        case 'F': ev.key = Key::ShiftEnd;   return ev;
                    }
                }
                if (mod == '5') {
                    switch (final_char) {
                        case 'C': ev.key = Key::CtrlArrowRight; return ev;
                        case 'D': ev.key = Key::CtrlArrowLeft;  return ev;
                        case 'A': ev.key = Key::PageUp;   return ev;  // Ctrl+Up
                        case 'B': ev.key = Key::PageDown; return ev;  // Ctrl+Down
                    }
                }
            }

            // F-keys: ESC [ 1 1 ~, ESC [ 1 2 ~, ESC [ 1 3 ~, ESC [ 1 4 ~
            {
                std::string ns(seq, si);
                if (ns == "11~" || ns == "11") { /* F1 */ return ev; }
                if (ns == "12~") { /* F2 */ return ev; }
                if (ns == "13~") { ev.key = Key::F3; return ev; }  // F3 alt
                if (ns == "14~") { /* F4 */ return ev; }
                if (ns == "25~") { ev.key = Key::ShiftF3; return ev; }
            }

        } else if (c2 == 'O') {
            // SS3 sequence (some terminals use ESC O for F1-F4, Home, End)
            int c3 = readByte();
            switch (c3) {
                case 'P': /* F1 */ return ev;
                case 'Q': /* F2 */ return ev;
                case 'R': ev.key = Key::F3; return ev;
                case 'S': /* F4 */ return ev;
                case 'H': ev.key = Key::Home; return ev;
                case 'F': ev.key = Key::End;  return ev;
            }
        }

        ev.key = Key::Escape;
        return ev;
    }

    // ── Regular UTF-8 character ────────────────────────────────────────────
    ev.key = Key::Char;
    ev.codepoint = readUtf8(c);
    return ev;
}
