#include <iostream>
#include <stdexcept>
#include <sys/ioctl.h>
#include <unistd.h>

#include "editor.hpp"
#include "renderer.hpp"
#include "input_handler.hpp"

int main(int argc, char* argv[]) {
    Editor editor;

    // Load file if specified
    if (argc > 1) {
        editor.load_file(argv[1]);
    }

    InputHandler input;

    try {
        input.enterRawMode();
    } catch (const std::exception& e) {
        std::cerr << "flux: failed to enter raw mode: " << e.what() << "\n";
        return 1;
    }

    // Get initial terminal size
    {
        struct winsize ws{};
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 &&
            ws.ws_row > 0 && ws.ws_col > 0) {
            editor.term_rows = ws.ws_row;
            editor.term_cols = ws.ws_col;
        }
    }

    Renderer renderer(editor);
    renderer.force_full_redraw();

    while (true) {
        // Handle pending resize before reading next key
        if (g_resize_pending) {
            struct winsize ws{};
            if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) == 0 &&
                ws.ws_row > 0 && ws.ws_col > 0) {
                editor.resize(ws.ws_row, ws.ws_col);
            }
            renderer.force_full_redraw();
            g_resize_pending = false;
        }

        KeyEvent ev = input.readKey();

        if (ev.key == Key::Resize) {
            // SIGWINCH interrupted the read — handle next iteration
            continue;
        }

        bool keep_running = editor.handle_key(ev);
        if (!keep_running) break;

        renderer.render();
    }

    // Restore terminal
    input.exitRawMode();

    // Move cursor to a clean position
    std::cout << "\033[?25h\033[" << (editor.term_rows) << ";1H\n" << std::flush;
    std::cout << "Goodbye!\n";

    return 0;
}
