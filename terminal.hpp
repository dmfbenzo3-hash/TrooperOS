// [TROOPEROS_METADATA_START]
// FILE: terminal.hpp
// INCLUDES: windows.h, conio.h, termios.h, unistd.h, sys/ioctl.h, sys/select.h, cstdio, cstdlib, cstring
// CLASSES_DECLARED: Terminal
// EXPORTED_SYMBOLS: win32_gdi_poll_key, enable_raw_mode, disable_raw_mode, read_key
// OUTBOUND_CALLS: None
// [TROOPEROS_METADATA_END]

#ifndef TERMINAL_HPP
#define TERMINAL_HPP

/* ==============================================================================
 * File:        terminal.hpp
 * Description: Cross-Platform Terminal Controller (POSIX & Native Win32 Console)
 * ============================================================================== */

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/select.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace trooperos {

// Structure to hold screen dimensions (rows = height, cols = width)
struct TermSize {
    int rows; // Height in characters
    int cols; // Width in characters
    TermSize(int r = 24, int c = 80) : rows(r), cols(c) {}
};

class Terminal {
public:
    // Special custom integer IDs for keys that aren't single ASCII letters
    enum SpecialKeys {
        KEY_ESC = 1000,
        KEY_ARROW_UP,
        KEY_ARROW_DOWN,
        KEY_ARROW_LEFT,
        KEY_ARROW_RIGHT,
        KEY_PAGE_UP,
        KEY_PAGE_DOWN,
        KEY_HOME,
        KEY_END,
        KEY_F1,
        KEY_F2,
        KEY_F3,
        KEY_F5,
        KEY_BACKSPACE,
        KEY_DELETE
    };

    // Singleton pattern: creates one Terminal controller for the OS
    static Terminal& instance() {
        static Terminal inst;
        return inst;
    }

#ifdef _WIN32
    // Native Windows Console Raw Mode
    bool enable_raw_mode() {
        if (m_is_raw) return true;

        m_hIn = GetStdHandle(STD_INPUT_HANDLE);
        m_hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        if (m_hIn == INVALID_HANDLE_VALUE || m_hOut == INVALID_HANDLE_VALUE) return false;

        GetConsoleMode(m_hIn, &m_orig_in_mode);
        GetConsoleMode(m_hOut, &m_orig_out_mode);

        DWORD in_mode = m_orig_in_mode;
        in_mode &= ~(ENABLE_ECHO_INPUT | ENABLE_LINE_INPUT | ENABLE_PROCESSED_INPUT);
        SetConsoleMode(m_hIn, in_mode);

        DWORD out_mode = m_orig_out_mode;
        out_mode |= 0x0004; // ENABLE_VIRTUAL_TERMINAL_PROCESSING
        SetConsoleMode(m_hOut, out_mode);

        // Hide cursor and clear screen
        std::printf("\033[?1049h\033[?25l\033[2J\033[H");
        std::fflush(stdout);

        m_is_raw = true;
        return true;
    }

    void disable_raw_mode() {
        if (!m_is_raw) return;
        std::printf("\033[?25h\033[?1049l\033[0m");
        std::fflush(stdout);

        SetConsoleMode(m_hIn, m_orig_in_mode);
        SetConsoleMode(m_hOut, m_orig_out_mode);
        m_is_raw = false;
    }

    TermSize get_size() const {
        CONSOLE_SCREEN_BUFFER_INFO csbi;
        if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi)) {
            int cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
            int rows = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
            if (cols > 0 && rows > 0) return TermSize(rows, cols);
        }
        return TermSize(24, 80);
    }

    int read_key(int timeout_ms = 50) {
        int elapsed = 0;
        while (elapsed < timeout_ms) {
            if (_kbhit()) {
                int c = _getch();
                if (c == 0 || c == 224) {
                    int ext = _getch();
                    switch (ext) {
                        case 72: return KEY_ARROW_UP;
                        case 80: return KEY_ARROW_DOWN;
                        case 75: return KEY_ARROW_LEFT;
                        case 77: return KEY_ARROW_RIGHT;
                        case 73: return KEY_PAGE_UP;
                        case 81: return KEY_PAGE_DOWN;
                        case 71: return KEY_HOME;
                        case 79: return KEY_END;
                        case 83: return KEY_DELETE;
                        case 59: return KEY_F1;
                        case 60: return KEY_F2;
                        case 61: return KEY_F3;
                        case 63: return KEY_F5;
                        default: return ext;
                    }
                }
                if (c == 27) return KEY_ESC;
                if (c == 8) return KEY_BACKSPACE;
                if (c == '\r') return 13;
                return c;
            }
            Sleep(10);
            elapsed += 10;
        }
        return -1;
    }

#else
    // Standard POSIX termios Raw Mode
    bool enable_raw_mode() {
        if (m_is_raw) return true;
        if (!isatty(STDIN_FILENO)) return false;

        if (tcgetattr(STDIN_FILENO, &m_orig_termios) == -1) {
            return false;
        }

        struct termios raw = m_orig_termios;
        raw.c_iflag &= ~(BRKINT | ICRNL | INPCK | ISTRIP | IXON);
        raw.c_oflag &= ~(OPOST);
        raw.c_cflag |= (CS8);
        raw.c_lflag &= ~(ECHO | ICANON | IEXTEN | ISIG);
        raw.c_cc[VMIN] = 0;
        raw.c_cc[VTIME] = 1;

        if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &raw) == -1) {
            return false;
        }

        m_is_raw = true;
        std::printf("\033[?1049h\033[?25l\033[2J\033[H");
        std::fflush(stdout);
        return true;
    }

    void disable_raw_mode() {
        if (!m_is_raw) return;
        std::printf("\033[?25h\033[?1049l\033[0m");
        std::fflush(stdout);

        tcsetattr(STDIN_FILENO, TCSAFLUSH, &m_orig_termios);
        m_is_raw = false;
    }

    TermSize get_size() const {
        TermSize sz;
        struct winsize ws;
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &ws) != -1 && ws.ws_col > 0 && ws.ws_row > 0) {
            sz.rows = ws.ws_row;
            sz.cols = ws.ws_col;
        }
        return sz;
    }

    int read_key(int timeout_ms = 50) {
        fd_set fds;
        FD_ZERO(&fds);
        FD_SET(STDIN_FILENO, &fds);

        struct timeval tv;
        tv.tv_sec = timeout_ms / 1000;
        tv.tv_usec = (timeout_ms % 1000) * 1000;

        int ready = select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv);
        if (ready <= 0) {
            return -1;
        }

        unsigned char c = 0;
        if (::read(STDIN_FILENO, &c, 1) != 1) {
            return -1;
        }

        if (c == '\033') {
            unsigned char seq[4];
            tv.tv_sec = 0;
            tv.tv_usec = 20000;
            FD_ZERO(&fds);
            FD_SET(STDIN_FILENO, &fds);

            if (select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv) > 0) {
                if (::read(STDIN_FILENO, &seq[0], 1) == 1) {
                    if (seq[0] == '[') {
                        if (select(STDIN_FILENO + 1, &fds, nullptr, nullptr, &tv) > 0) {
                            if (::read(STDIN_FILENO, &seq[1], 1) == 1) {
                                switch (seq[1]) {
                                    case 'A': return KEY_ARROW_UP;
                                    case 'B': return KEY_ARROW_DOWN;
                                    case 'C': return KEY_ARROW_RIGHT;
                                    case 'D': return KEY_ARROW_LEFT;
                                    case '3': return KEY_DELETE;
                                    case '5': return KEY_PAGE_UP;
                                    case '6': return KEY_PAGE_DOWN;
                                    case 'H': return KEY_HOME;
                                    case 'F': return KEY_END;
                                    default: break;
                                }
                            }
                        }
                    } else if (seq[0] == 'O') {
                        if (::read(STDIN_FILENO, &seq[1], 1) == 1) {
                            switch (seq[1]) {
                                case 'P': return KEY_F1;
                                case 'Q': return KEY_F2;
                                case 'R': return KEY_F3;
                                case 'S': return KEY_F5;
                                case 'H': return KEY_HOME;
                                case 'F': return KEY_END;
                                default: break;
                            }
                        }
                    }
                }
            }
            return KEY_ESC;
        }

        if (c == 127 || c == 8) return KEY_BACKSPACE;
        return static_cast<int>(c);
    }
#endif

    ~Terminal() {
        disable_raw_mode();
    }

private:
    Terminal() : m_is_raw(false) {
#ifdef _WIN32
        m_hIn = INVALID_HANDLE_VALUE;
        m_hOut = INVALID_HANDLE_VALUE;
        m_orig_in_mode = 0;
        m_orig_out_mode = 0;
#endif
    }
    Terminal(const Terminal&);
    Terminal& operator=(const Terminal&);

    bool m_is_raw;
#ifdef _WIN32
    HANDLE m_hIn;
    HANDLE m_hOut;
    DWORD m_orig_in_mode;
    DWORD m_orig_out_mode;
#else
    struct termios m_orig_termios;
#endif
};

} // namespace trooperos

#endif // TERMINAL_HPP
