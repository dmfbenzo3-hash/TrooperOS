// [TROOPEROS_METADATA_START]
// FILE: main.cpp
// INCLUDES: csignal, iostream, windows.h, chrono, stdint.h, terminal.hpp, spatial_keyboard.hpp, menu.hpp, vfs.hpp, ds_engine.hpp
// CLASSES_DECLARED: None
// EXPORTED_SYMBOLS: EnableDpiAwareness, handle_signal, LogDebug, get_spatial_vector, main
// OUTBOUND_CALLS: init() [ds_engine.hpp]; run_file() [ds_engine.hpp]; close_dialog() [menu.hpp]; is_dialog_open() [menu.hpp]; render() [menu.hpp]; get_mouse_x() [menu.hpp]; get_mouse_y() [menu.hpp]; move_mouse() [menu.hpp]; handle_mouse_click() [menu.hpp]; is_system_menu_open() [menu.hpp]; toggle_system_menu() [menu.hpp]; close_system_menu() [menu.hpp]; should_exit() [menu.hpp]; set_status() [menu.hpp]; show_hidden_tasks_dialog() [menu.hpp]; enable_raw_mode() [terminal.hpp]; disable_raw_mode() [terminal.hpp]; read_key() [terminal.hpp]; exists() [vfs.hpp]; click() [sound_module.hpp]
// [TROOPEROS_METADATA_END]

/* ==============================================================================
 * File:        main.cpp
 * Description: Operating System Bootstrap & Master Spatial Virtual Mouse Event Loop
 * 
 * What this does (in 8th grader terms):
 * This is where the operating system starts!
 * 1. It turns on POSIX Raw Terminal Mode (so keys respond instantly).
 * 2. It initializes the Dual-Layer VFS (loading built-in system scripts).
 * 3. It boots the operating system by executing "OS.DS" through the DreamScript engine.
 * 4. It starts the Virtual Mouse event loop:
 *    - Keys steer the virtual pointer (Mouse_X, Mouse_Y) across the canvas!
 *    - Rapid 2x press of ANY key -> Virtual Mouse Click!
 *    - Rapid 3x press of ANY key -> Global System Menu Popup!
 * ============================================================================== */

#include <csignal>
#include <iostream>

#if defined(_MSC_VER) && (_MSC_VER <= 1600)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
typedef unsigned __int64 uint64_t;
inline uint64_t get_current_millis() {
    return GetTickCount();
}
#else
#include <chrono>
#include <stdint.h>
inline uint64_t get_current_millis() {
    return static_cast<uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count());
}
#endif

#include "terminal.hpp"
#include "spatial_keyboard.hpp"
#include "menu.hpp"
#include "vfs.hpp"
#include "ds_engine.hpp"

// Global flags modified by POSIX signals
static volatile sig_atomic_t g_running = 1;  // Set to 0 if Ctrl+C or kill signal received
static volatile sig_atomic_t g_resized = 0;  // Set to 1 if terminal window gets resized

// Signal handler: catches Ctrl+C or window resize signals from the POSIX kernel
void handle_signal(int sig) {
    if (sig == SIGINT || sig == SIGTERM) {
        g_running = 0;
    }
#ifdef SIGWINCH
    else if (sig == SIGWINCH) {
        g_resized = 1;
    }
#endif
}

// Calculates (dx, dy) spatial vector for any key on the full standard keyboard matrix
static bool get_spatial_vector(int key, bool is_caps_lock, int& dx, int& dy) {
    dx = 0;
    dy = 0;

    // 1. Standard Arrow Keys (Always work in all modes)
    if (key == trooperos::Terminal::KEY_ARROW_UP)    { dy = -1; return true; }
    if (key == trooperos::Terminal::KEY_ARROW_DOWN)  { dy = +1; return true; }
    if (key == trooperos::Terminal::KEY_ARROW_LEFT)  { dx = -2; return true; }
    if (key == trooperos::Terminal::KEY_ARROW_RIGHT) { dx = +2; return true; }

    // 2. If Caps Lock is ON, ONLY arrow keys steer the cursor
    if (is_caps_lock) {
        return false;
    }

    // 3. Full Standard Keyboard Matrix (When Caps Lock is OFF)
    char ch = static_cast<char>(key);

    switch (ch) {
        // --- Top Number Row (0..9, -, =) ---
        case '1': case '2':           dx = -2; dy = -1; return true;
        case '3': case '4': case '5': dx = -1; dy = -1; return true;
        case '6': case '7':           dx =  0; dy = -1; return true;
        case '8': case '9':           dx = +1; dy = -1; return true;
        case '0': case '-': case '=': dx = +2; dy = -1; return true;

        // --- Upper Row (Q W E R T Y U I O P [ ] \) ---
        case 'q': case 'w':           dx = -2; dy = -1; return true;
        case 'e': case 'r':           dx = -1; dy = -1; return true;
        case 't': case 'y': case 'u': dx =  0; dy = -1; return true;
        case 'i': case 'o':           dx = +1; dy = -1; return true;
        case 'p': case '[': case ']': case '\\': dx = +2; dy = -1; return true;

        // --- Home Row (A S D F J K L ; ') ---
        case '\t':                    dx = -2; return true; // Tab key
        case 'a': case 's':           dx = -2; return true;
        case 'd':                     dx = -1; return true;
        case 'f':                     dx =  0; return true; // Center
        case 'j':                     dx = +1; return true;
        case 'k': case 'l': case ';': case '\'': dx = +2; return true;

        // --- Bottom Row (Z X C V B N M , . /) ---
        case 'z': case 'x':           dx = -2; dy = +1; return true;
        case 'c': case 'v':           dx = -1; dy = +1; return true;
        case 'b': case 'n':           dx =  0; dy = +1; return true;
        case 'm': case ',':           dx = +1; dy = +1; return true;
        case '.': case '/':           dx = +2; dy = +1; return true;

        default:
            return false;
    }
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    // 1. Install POSIX signal handlers
    std::signal(SIGINT, handle_signal);
    std::signal(SIGTERM, handle_signal);
#ifdef SIGWINCH
    std::signal(SIGWINCH, handle_signal);
#endif

    // 2. Initialize Dual-Layer Virtual File System (Embedded Kernel ROM-FS + Host Overlay)
    trooperos::VFS& vfs = trooperos::VFS::instance();
    vfs.init();

    // 3. Enable strict POSIX raw terminal mode
    trooperos::Terminal& term = trooperos::Terminal::instance();
    if (!term.enable_raw_mode()) {
        std::fprintf(stderr, "Error: Could not initialize POSIX terminal raw mode (is STDIN a TTY?)\n");
        return 1;
    }

    trooperos::SpatialKeyboard keyboard;
    trooperos::MenuSystem menu;

    // 4. Initialize DreamScript (DS) Engine & Boot the Operating System Script (OS.DS)
    trooperos::DSEngine& ds = trooperos::DSEngine::instance();
    ds.init(&menu);

    // Boot from OS.DS
    if (vfs.exists("OS.DS")) {
        ds.run_file("OS.DS");
    } else {
        menu.set_status("Warning: OS.DS not found. Running recovery spatial shell.");
    }

    int last_raw_key = 0;
    trooperos::KeyCoord last_coord;
    int space_streak = 0;
    uint64_t last_space_time = get_current_millis();
    bool needs_redraw = true;

    // Initial render of the operating system desktop with virtual mouse
    menu.render(last_raw_key, last_coord, space_streak, "");

    // 5. Main Spatial Virtual Mouse Event Loop
    while (g_running && !menu.should_exit()) {
        // Check if user resized their terminal window
        if (g_resized) {
            g_resized = 0;
            needs_redraw = true;
        }

        // Read key with 50ms timeout for smooth non-blocking responsiveness
        int key = term.read_key(50);

        if (key != -1) {
            last_raw_key = key;

            // 1. Spacebar Key (1x Tap = Click | 3x Rapid Tap = Global System Menu)
            if (key == ' ') {
                uint64_t now = get_current_millis();
                uint64_t diff_ms = now - last_space_time;
                last_space_time = now;

                if (diff_ms <= 450 && diff_ms > 0) {
                    space_streak++;
                } else {
                    space_streak = 1;
                }

                // ONLY pressing Space 3 times rapidly opens the Global System Menu
                if (space_streak >= 3) {
                    space_streak = 0;
                    menu.toggle_system_menu();
                } else {
                    // Single Space (1x) -> Instant Virtual Mouse Click at (Mouse_X, Mouse_Y)!
                    menu.handle_mouse_click(menu.get_mouse_x(), menu.get_mouse_y());
                }
            }
            // 2. Enter Key -> Also executes Click / Select
            else if (key == 13 || key == 10) {
                space_streak = 0;
                menu.handle_mouse_click(menu.get_mouse_x(), menu.get_mouse_y());
            }
            // 3. Escape Key -> Close active dialog or system menu
            else if (key == 27 || key == trooperos::Terminal::KEY_ESC) {
                space_streak = 0;
                if (menu.is_system_menu_open()) menu.close_system_menu();
                else if (menu.is_dialog_open()) menu.close_dialog();
            }
            // 3.5 'G' or 'H' Key -> Summon Hidden Windows & Tasks Manager
            else if ((key == 'g' || key == 'G' || key == 'h' || key == 'H') && !menu.is_dialog_open() && !menu.is_system_menu_open()) {
                space_streak = 0;
                menu.show_hidden_tasks_dialog();
            }
            // 4. Directional Matrix Movement Keys (Steer the Virtual Mouse pointer)
            else {
                space_streak = 0;
                bool is_caps_lock = (key >= 'A' && key <= 'Z');
                int dx = 0, dy = 0;
                bool has_vector = get_spatial_vector(key, is_caps_lock, dx, dy);

                if (has_vector && (dx != 0 || dy != 0)) {
                    menu.move_mouse(dx, dy);
                }
            }

            needs_redraw = true;
        }

        // Redraw screen only when state changes
        if (needs_redraw) {
            menu.render(last_raw_key, last_coord, space_streak, "");
            needs_redraw = false;
        }
    }

    // 6. Restore terminal back to normal before quitting
    term.disable_raw_mode();
    std::printf("\nTrooperOS Operating Environment session terminated. Terminal restored cleanly.\n");
    return 0;
}
