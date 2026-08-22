// [TROOPEROS_METADATA_START]
// FILE: spatial_keyboard.hpp
// INCLUDES: stdint.h, vector, string, terminal.hpp
// CLASSES_DECLARED: SpatialKeyboard
// EXPORTED_SYMBOLS: get_streak_count
// OUTBOUND_CALLS: None
// [TROOPEROS_METADATA_END]

#ifndef SPATIAL_KEYBOARD_HPP
#define SPATIAL_KEYBOARD_HPP

/* ==============================================================================
 * File:        spatial_keyboard.hpp
 * Description: Spatial Keyboard Coordinate Mapper & Multi-Tap Gesture Engine
 * ============================================================================== */

#ifdef _MSC_VER
typedef __int64 int64_t;
typedef unsigned __int64 uint64_t;
#else
#include <stdint.h>
#endif

#include <vector>
#include <string>
#include "terminal.hpp"

namespace trooperos {

// What high-level action should the Operating System perform?
enum SpatialAction {
    SPATIAL_NONE = 0,
    NAV_UP,         // Move menu cursor up one item
    NAV_DOWN,       // Move menu cursor down one item
    NAV_LEFT,       // Move to the menu on the left or go back
    NAV_RIGHT,      // Move to the menu on the right or enter submenu
    ACTIVATE,       // Select / Click / Execute the highlighted item
    SYSTEM_MENU,    // Pop open the secret Global System Menu! (Triggered by 3x Space)
    QUIT            // Close and exit the operating environment
};

// Which physical area of the keyboard did the user's finger touch?
enum Quadrant {
    QUAD_CENTER = 0,
    QUAD_TOP_LEFT,
    QUAD_TOP_MID,
    QUAD_TOP_RIGHT,
    QUAD_MID_LEFT,
    QUAD_MID_RIGHT,
    QUAD_BOT_LEFT,
    QUAD_BOT_MID,
    QUAD_BOT_RIGHT
};

// Represents the (row, col) location of a key on a standard keyboard
struct KeyCoord {
    int row;
    int col;
    Quadrant quad;

    KeyCoord(int r = -1, int c = -1, Quadrant q = QUAD_CENTER) : row(r), col(c), quad(q) {}
};

// Keeps track of when a key was pressed
struct TapEvent {
    int key;
    uint64_t timestamp_ms;

    TapEvent(int k = 0, uint64_t ts = 0) : key(k), timestamp_ms(ts) {}
};

class SpatialKeyboard {
public:
    SpatialKeyboard() : m_streak_key(0), m_streak_count(0), m_last_tap_time(0) {}

    // Maps any pressed key byte to its keyboard coordinate
    KeyCoord map_key(int key) const {
        if (key < 0 || key > 255) {
            return KeyCoord(-1, -1, QUAD_CENTER);
        }

        char c = static_cast<char>(key);
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c + ('a' - 'A'));
        }

        switch (c) {
            case '`': case '~': return KeyCoord(0, 0, QUAD_TOP_LEFT);
            case '1': case '!': return KeyCoord(0, 1, QUAD_TOP_LEFT);
            case '2': case '@': return KeyCoord(0, 2, QUAD_TOP_LEFT);
            case '3': case '#': return KeyCoord(0, 3, QUAD_TOP_LEFT);
            case '4': case '$': return KeyCoord(0, 4, QUAD_TOP_MID);
            case '5': case '%': return KeyCoord(0, 5, QUAD_TOP_MID);
            case '6': case '^': return KeyCoord(0, 6, QUAD_TOP_MID);
            case '7': case '&': return KeyCoord(0, 7, QUAD_TOP_MID);
            case '8': case '*': return KeyCoord(0, 8, QUAD_TOP_RIGHT);
            case '9': case '(': return KeyCoord(0, 9, QUAD_TOP_RIGHT);
            case '0': case ')': return KeyCoord(0, 10, QUAD_TOP_RIGHT);
            case '-': case '_': return KeyCoord(0, 11, QUAD_TOP_RIGHT);
            case '=': case '+': return KeyCoord(0, 12, QUAD_TOP_RIGHT);

            case '\t':          return KeyCoord(1, 0, QUAD_TOP_LEFT);
            case 'q':           return KeyCoord(1, 1, QUAD_TOP_LEFT);
            case 'w':           return KeyCoord(1, 2, QUAD_TOP_LEFT);
            case 'e':           return KeyCoord(1, 3, QUAD_TOP_LEFT);
            case 'r':           return KeyCoord(1, 4, QUAD_TOP_MID);
            case 't':           return KeyCoord(1, 5, QUAD_TOP_MID);
            case 'y':           return KeyCoord(1, 6, QUAD_TOP_MID);
            case 'u':           return KeyCoord(1, 7, QUAD_TOP_MID);
            case 'i':           return KeyCoord(1, 8, QUAD_TOP_RIGHT);
            case 'o':           return KeyCoord(1, 9, QUAD_TOP_RIGHT);
            case 'p':           return KeyCoord(1, 10, QUAD_TOP_RIGHT);
            case '[': case '{': return KeyCoord(1, 11, QUAD_TOP_RIGHT);
            case ']': case '}': return KeyCoord(1, 12, QUAD_TOP_RIGHT);
            case '\\': case '|':return KeyCoord(1, 13, QUAD_TOP_RIGHT);

            case 'a':           return KeyCoord(2, 1, QUAD_MID_LEFT);
            case 's':           return KeyCoord(2, 2, QUAD_MID_LEFT);
            case 'd':           return KeyCoord(2, 3, QUAD_MID_LEFT);
            case 'f':           return KeyCoord(2, 4, QUAD_CENTER);
            case 'g':           return KeyCoord(2, 5, QUAD_CENTER);
            case 'h':           return KeyCoord(2, 6, QUAD_CENTER);
            case 'j':           return KeyCoord(2, 7, QUAD_CENTER);
            case 'k':           return KeyCoord(2, 8, QUAD_MID_RIGHT);
            case 'l':           return KeyCoord(2, 9, QUAD_MID_RIGHT);
            case ';': case ':': return KeyCoord(2, 10, QUAD_MID_RIGHT);
            case '\'': case '\"':return KeyCoord(2, 11, QUAD_MID_RIGHT);
            case '\r': case '\n':return KeyCoord(2, 12, QUAD_MID_RIGHT);

            case 'z':           return KeyCoord(3, 1, QUAD_BOT_LEFT);
            case 'x':           return KeyCoord(3, 2, QUAD_BOT_LEFT);
            case 'c':           return KeyCoord(3, 3, QUAD_BOT_LEFT);
            case 'v':           return KeyCoord(3, 4, QUAD_BOT_MID);
            case 'b':           return KeyCoord(3, 5, QUAD_BOT_MID);
            case 'n':           return KeyCoord(3, 6, QUAD_BOT_MID);
            case 'm':           return KeyCoord(3, 7, QUAD_BOT_MID);
            case ',': case '<': return KeyCoord(3, 8, QUAD_BOT_RIGHT);
            case '.': case '>': return KeyCoord(3, 9, QUAD_BOT_RIGHT);
            case '/': case '?': return KeyCoord(3, 10, QUAD_BOT_RIGHT);

            case ' ':           return KeyCoord(4, 5, QUAD_CENTER);
            default:            return KeyCoord(-1, -1, QUAD_CENTER);
        }
    }

    // Translates any pressed key into a high-level operating system action
    SpatialAction process_key(int key, uint64_t now_ms) {
        if (key == Terminal::KEY_ESC) {
            return QUIT;
        }

        // Hardware Arrow Keys
        if (key == Terminal::KEY_ARROW_UP)    return NAV_UP;
        if (key == Terminal::KEY_ARROW_DOWN)  return NAV_DOWN;
        if (key == Terminal::KEY_ARROW_LEFT)  return NAV_LEFT;
        if (key == Terminal::KEY_ARROW_RIGHT) return NAV_RIGHT;

        // Enter key
        if (key == '\r' || key == '\n' || key == 10 || key == 13) {
            return ACTIVATE;
        }

        // Detect Rapid 3x Multi-Tap Streak (e.g. Space 3 times within 450ms)
        uint64_t diff = now_ms - m_last_tap_time;
        if (key == m_streak_key && diff <= 450) {
            m_streak_count++;
        } else {
            m_streak_key = key;
            m_streak_count = 1;
        }
        m_last_tap_time = now_ms;

        // Pressing any key 3 times rapidly pops up the secret Global System Menu!
        if (m_streak_count >= 3) {
            m_streak_count = 0;
            return SYSTEM_MENU;
        }

        // Map spatial quadrants
        KeyCoord coord = map_key(key);
        switch (coord.quad) {
            case QUAD_TOP_LEFT:
            case QUAD_TOP_MID:
            case QUAD_TOP_RIGHT:
                return NAV_UP;

            case QUAD_BOT_LEFT:
            case QUAD_BOT_MID:
            case QUAD_BOT_RIGHT:
                return NAV_DOWN;

            case QUAD_MID_LEFT:
                return NAV_LEFT;

            case QUAD_MID_RIGHT:
                return NAV_RIGHT;

            case QUAD_CENTER:
                return ACTIVATE;

            default:
                return SPATIAL_NONE;
        }
    }

    int get_streak_count() const { return m_streak_count; }

private:
    int m_streak_key;
    int m_streak_count;
    uint64_t m_last_tap_time;
};

} // namespace trooperos

#endif // SPATIAL_KEYBOARD_HPP
