// [TROOPEROS_METADATA_START]
// FILE: menu.hpp
// INCLUDES: string, vector, spatial_keyboard.hpp, terminal.hpp
// CLASSES_DECLARED: None
// EXPORTED_SYMBOLS: clear_categories, add_category, add_item, add_item_to_current_category, add_system_menu_item, set_system_menu_title, clear_system_menu, toggle_keyboard_overlay, show_dialog, show_list_dialog, close_dialog, is_dialog_open, handle_action, render, get_mouse_x, get_mouse_y, set_mouse_pos, sync_physical_mouse, move_mouse, handle_mouse_click, handle_mouse_right_click, set_mouse_visible, is_mouse_visible, is_system_menu_open, toggle_system_menu, open_system_menu, close_system_menu, should_exit, request_exit, set_status, render_window, draw_text, draw_box, clear_buffer, flush_buffer, set_world_size, get_world_cols, get_world_rows, get_viewport_x, get_viewport_y, show_resolution_dialog, show_hidden_tasks_dialog, toggle_window_hidden, unhide_all_windows, toggle_window_maximize, restore_all_windows, open_apple_system_menu, show_modules_manager_dialog, is_dragging_window, start_dragging_window, stop_dragging_window, reset_window_offset, show_window_actions_dialog, ask_trooper, get_top_window_at, bring_win_to_front, is_window_hidden, dump_telemetry, buf_clear, buf_draw_text, buf_draw_box, buf_flush, calculate_dialog_bounds
// OUTBOUND_CALLS: click() [sound_module.hpp]
// [TROOPEROS_METADATA_END]

#ifndef MENU_HPP
#define MENU_HPP

/* ==============================================================================
 * File:        menu.hpp
 * Description: Robust Double-Buffered Screen, Virtual Mouse & Spatial Menu Engine
 * ============================================================================== */

#include <string>
#include <vector>
#include "spatial_keyboard.hpp"
#include "terminal.hpp"

namespace trooperos {

// Simple C++ function pointer for menu action callbacks
typedef void (*MenuCallback)();

// Represents a single menu option
struct MenuItem {
    std::string label;
    std::string description;
    std::string action;
    MenuCallback on_select;

    MenuItem() : on_select(NULL) {}
    MenuItem(const std::string& l, const std::string& d, const std::string& act, MenuCallback cb = NULL)
        : label(l), description(d), action(act), on_select(cb) {}
    MenuItem(const std::string& l, const std::string& d, MenuCallback cb)
        : label(l), description(d), action(""), on_select(cb) {}
};

// Represents a category tab (e.g. FILES, SYSTEM, TOOLS, HELP)
struct MenuCategory {
    std::string title;
    std::vector<MenuItem> items;
    size_t selected_item_idx;

    MenuCategory() : selected_item_idx(0) {}
};

// Represents an interactive modal dialog popup
struct DialogWindow {
    bool is_open;
    bool is_selectable_list;
    std::string title;
    std::vector<std::string> lines;
    std::vector<std::string> actions;
    size_t selected_idx;
    size_t scroll_offset;

    DialogWindow() : is_open(false), is_selectable_list(false), selected_idx(0), scroll_offset(0) {}
};

// Represents window maximization mode
enum WindowMaxState {
    WIN_NORMAL = 0,       // Standard tiled layout
    WIN_MAX_VIEWPORT = 1, // Maximize to current visible terminal screen
    WIN_MAX_WORLD = 2     // Super-maximize across entire virtual world canvas
};

class MenuSystem {
public:
    MenuSystem();

    void clear_categories() {
        m_categories.clear();
        m_selected_category_idx = 0;
    }

    void add_category(const MenuCategory& cat) {
        m_categories.push_back(cat);
    }

    void add_item(const std::string& label, const std::string& desc, const std::string& action) {
        if (m_categories.empty()) {
            MenuCategory default_cat;
            default_cat.title = "GENERAL";
            m_categories.push_back(default_cat);
        }
        m_categories.back().items.push_back(MenuItem(label, desc, action, NULL));
    }

    void add_item(const std::string& label, const std::string& desc, MenuCallback on_select) {
        if (m_categories.empty()) {
            MenuCategory default_cat;
            default_cat.title = "GENERAL";
            m_categories.push_back(default_cat);
        }
        m_categories.back().items.push_back(MenuItem(label, desc, "", on_select));
    }

    void add_item_to_current_category(const std::string& label, const std::string& desc, const std::string& action) {
        add_item(label, desc, action);
    }

    void add_item_to_current_category(const std::string& label, const std::string& desc, MenuCallback on_select) {
        add_item(label, desc, on_select);
    }

    void add_system_menu_item(const std::string& label, const std::string& desc, const std::string& action) {
        m_system_menu.items.push_back(MenuItem(label, desc, action, NULL));
    }

    void add_system_menu_item(const std::string& label, const std::string& desc, MenuCallback on_select) {
        m_system_menu.items.push_back(MenuItem(label, desc, "", on_select));
    }

    void set_system_menu_title(const std::string& title) {
        m_system_menu.title = title;
    }

    void clear_system_menu() {
        m_system_menu.items.clear();
        m_system_menu.selected_item_idx = 0;
    }

    void toggle_keyboard_overlay() {
        m_show_keyboard_overlay = !m_show_keyboard_overlay;
    }

    // Opens an interactive content dialog window (static text)
    void show_dialog(const std::string& title, const std::vector<std::string>& content_lines);

    // Opens an interactive selectable list dialog with bright highlight bar
    void show_list_dialog(const std::string& title, const std::vector<std::string>& items, const std::vector<std::string>& actions);

    void close_dialog() { m_dialog.is_open = false; }
    bool is_dialog_open() const { return m_dialog.is_open; }

    void handle_action(SpatialAction action);
    void render(int last_raw_key, const KeyCoord& last_coord, int space_streak, const std::string& status_msg);

    // Virtual Mouse Controls
    int get_mouse_x() const { return m_mouse_x; }
    int get_mouse_y() const { return m_mouse_y; }
    void set_mouse_pos(int x, int y) { m_mouse_x = x; m_mouse_y = y; }
    void move_mouse(int dx, int dy);
    void handle_mouse_click(int x, int y);
    void set_mouse_visible(bool v) { m_mouse_visible = v; }
    bool is_mouse_visible() const { return m_mouse_visible; }

    bool is_system_menu_open() const { return m_system_menu_open; }
    void toggle_system_menu();
    void close_system_menu() { m_system_menu_open = false; }

    bool should_exit() const { return m_exit_requested; }
    void request_exit() { m_exit_requested = true; }

    void set_status(const std::string& msg) { m_status_text = msg; }
    const std::string& get_status() const { return m_status_text; }

    // Direct drawing primitives exposed to DreamScript Graphic Driver
    void draw_text(int r, int c, const std::string& text, const std::string& color, int max_w = -1) {
        buf_draw_text(r, c, text, color, max_w);
    }
    void draw_box(int top, int left, int width, int height, const std::string& title, const std::string& color) {
        buf_draw_box(top, left, width, height, title, color);
    }
    void clear_buffer(int rows, int cols) {
        buf_clear(rows, cols);
    }
    void flush_buffer(int rows, int cols) {
        buf_flush(rows, cols);
    }

    // Virtual World Canvas & Viewport Camera
    void set_world_size(int cols, int rows);
    int get_world_cols() const { return m_world_cols; }
    int get_world_rows() const { return m_world_rows; }
    int get_viewport_x() const { return m_viewport_x; }
    int get_viewport_y() const { return m_viewport_y; }
    void show_resolution_dialog();

    // Disappearable Windows & Hidden Tasks Manager (G / H)
    void show_hidden_tasks_dialog();
    void toggle_window_hidden(const std::string& win_id);
    void unhide_all_windows();

    // Window Maximization Controls ([+] Viewport Max & [++] Virtual World Max)
    void toggle_window_maximize(const std::string& win_id, WindowMaxState mode);
    WindowMaxState get_maximized_mode() const { return m_maximized_mode; }
    const std::string& get_maximized_window() const { return m_maximized_window; }
    void restore_all_windows() { m_maximized_window = ""; m_maximized_mode = WIN_NORMAL; }

    // Trooper the Cat AI Oracle Companion
    void ask_trooper(const std::string& question = "");
    const std::string& get_trooper_answer() const { return m_trooper_last_answer; }

private:
    std::vector<MenuCategory> m_categories;
    size_t m_selected_category_idx;

    // Disappearable Windows / Panels Visibility Flags
    bool m_hide_menu_panel;
    bool m_hide_trooper_panel;
    bool m_hide_hud_panel;
    bool m_hide_icons_panel;
    bool m_hide_zone2_ide;
    bool m_hide_zone3_sys;
    bool m_hide_zone4_vfs;

    // Maximization State for Windows
    std::string m_maximized_window; // "MENU", "TROOPER", "HUD", "ICONS", "ZONE2", "ZONE3", "ZONE4", or ""
    WindowMaxState m_maximized_mode;

    // Expandable Virtual World Canvas & Viewport Camera
    int m_world_cols;
    int m_world_rows;
    int m_viewport_x;
    int m_viewport_cols = 0;
    int m_viewport_rows = 0;
    void set_viewport_size(int cols, int rows) { m_viewport_cols = cols; m_viewport_rows = rows; }
    int m_viewport_y;

    // Special Global System Menu (Triggered by 3x Tap)
    bool m_system_menu_open;
    MenuCategory m_system_menu;

    // Interactive Dialog Window
    DialogWindow m_dialog;

    // Virtual Mouse Cursor State
    int m_mouse_x;
    int m_mouse_y;
    bool m_mouse_visible;

    std::string m_status_text;
    bool m_exit_requested;
    bool m_show_keyboard_overlay;

    // Trooper AI Oracle
    std::string m_trooper_last_answer;
    int m_trooper_response_idx;

    // Screen buffer primitives
    void buf_clear(int rows, int cols);
    void buf_draw_text(int r, int c, const std::string& text, const std::string& color, int max_w = -1);
    void buf_draw_box(int top, int left, int width, int height, const std::string& title, const std::string& border_color);
    void buf_flush(int rows, int cols);
    void calculate_dialog_bounds(int& dlg_top, int& dlg_left, int& dlg_w, int& dlg_h) const;

    // 2D In-Memory Screen Canvas
    struct Cell {
        char ch;
        std::string color;
        Cell() : ch(' '), color("") {}
        Cell(char c, const std::string& col) : ch(c), color(col) {}
    };
    std::vector<std::vector<Cell> > m_screen_buf;
};

} // namespace trooperos

#endif // MENU_HPP
