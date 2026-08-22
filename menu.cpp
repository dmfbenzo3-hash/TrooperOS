// [TROOPEROS_METADATA_START]
// FILE: menu.cpp
// INCLUDES: menu.hpp, ds_engine.hpp, cstdio, sstream, iomanip, sys/utsname.h, unistd.h
// CLASSES_DECLARED: None
// EXPORTED_SYMBOLS: int_to_str, MenuSystem::is_window_hidden, MenuSystem::bring_win_to_front, MenuSystem::get_top_window_at, draw_win_header_buttons, make_dim_color, MenuSystem::show_hidden_tasks_dialog, MenuSystem::unhide_all_windows, MenuSystem::dump_telemetry, MenuSystem::toggle_window_hidden, MenuSystem::toggle_window_maximize, MenuSystem::start_dragging_window, MenuSystem::stop_dragging_window, MenuSystem::reset_window_offset, MenuSystem::show_window_actions_dialog, MenuSystem::show_modules_manager_dialog, MenuSystem::open_apple_system_menu, MenuSystem::set_world_size, MenuSystem::show_resolution_dialog, MenuSystem::ask_trooper, MenuSystem::calculate_dialog_bounds, MenuSystem::show_dialog, MenuSystem::show_list_dialog, MenuSystem::toggle_system_menu, MenuSystem::open_system_menu, MenuSystem::sync_physical_mouse, MenuSystem::move_mouse, MenuSystem::handle_mouse_right_click, MenuSystem::handle_mouse_click, MenuSystem::handle_action, MenuSystem::buf_clear, MenuSystem::buf_draw_text, MenuSystem::buf_draw_box, MenuSystem::buf_flush, MenuSystem::render_window, MenuSystem::render
// OUTBOUND_CALLS: to_str() [ds_engine.hpp]; run_file() [ds_engine.hpp]; call_procedure() [ds_engine.hpp]; exec_action() [ds_engine.hpp]; show_dialog() [menu.hpp]; show_list_dialog() [menu.hpp]; handle_action() [menu.hpp]; render() [menu.hpp]; move_mouse() [menu.hpp]; handle_mouse_click() [menu.hpp]; toggle_system_menu() [menu.hpp]; close_system_menu() [menu.hpp]; request_exit() [menu.hpp]; set_status() [menu.hpp]; draw_text() [menu.hpp]; draw_box() [menu.hpp]; set_world_size() [menu.hpp]; show_resolution_dialog() [menu.hpp]; show_hidden_tasks_dialog() [menu.hpp]; toggle_window_hidden() [menu.hpp]; unhide_all_windows() [menu.hpp]; toggle_window_maximize() [menu.hpp]; ask_trooper() [menu.hpp]; buf_clear() [menu.hpp]; buf_draw_text() [menu.hpp]; buf_draw_box() [menu.hpp]; buf_flush() [menu.hpp]; calculate_dialog_bounds() [menu.hpp]; click() [sound_module.hpp]
// [TROOPEROS_METADATA_END]

/* ==============================================================================
 * File:        menu.cpp
 * Description: Robust Double-Buffered Screen, Virtual Mouse & Spatial Engine
 * ============================================================================== */

#include "menu.hpp"
#include "ds_engine.hpp"
#include <cstdio>
#include <sstream>
#include <iomanip>

#ifndef _WIN32
#include <sys/utsname.h>
#include <unistd.h>
#endif

namespace trooperos {

// Helper to convert integer to string in C++03 and C++17
static std::string int_to_str(int v) {
    std::ostringstream ss;
    ss << v;
    return ss.str();
}

struct WinBounds {
    int top, left, width, height;
};

struct WinSpec {
    std::string id;
    bool is_hidden;
    int nt, nl, nw, nh;
};

static WinBounds get_win_bounds(const MenuSystem* menu, const std::string& win_id, int norm_t, int norm_l, int norm_w, int norm_h, int vp_x, int vp_y, int term_cols, int term_rows, int world_cols, int world_rows) {
    WinBounds b;
    if (menu->get_maximized_window() == win_id) {
        if (menu->get_maximized_mode() == WIN_MAX_VIEWPORT) {
            b.top = vp_y + 2;
            b.left = vp_x + 0;
            b.width = term_cols;
            b.height = (term_rows >= 8) ? (term_rows - 6) : 6;
        } else if (menu->get_maximized_mode() == WIN_MAX_WORLD) {
            b.top = 2;
            b.left = 0;
            b.width = world_cols;
            b.height = (world_rows >= 7) ? (world_rows - 5) : 7;
        } else {
            b.top = norm_t; b.left = norm_l; b.width = norm_w; b.height = norm_h;
        }
    } else {
        b.top = norm_t; b.left = norm_l; b.width = norm_w; b.height = norm_h;
    }
    return b;
}

static void draw_win_header_buttons(MenuSystem* menu, const std::string& win_id, int top, int left, int width, int mouse_x, int mouse_y) {
    // [+] Screen Maximize button (at left + 2)
    bool is_hov_plus = (mouse_y == top && mouse_x >= left + 2 && mouse_x < left + 5);
    bool is_act_plus = (menu->get_maximized_window() == win_id && menu->get_maximized_mode() == WIN_MAX_VIEWPORT);
    std::string plus_style = is_hov_plus ? "\033[1;30;42m" : (is_act_plus ? "\033[1;37;42m" : "\033[1;32;40m");
    menu->draw_text(top, left + 2, "[+]", plus_style);

    // [++] World Super-Maximize button (at left + 5)
    bool is_hov_plusplus = (mouse_y == top && mouse_x >= left + 5 && mouse_x < left + 9);
    bool is_act_plusplus = (menu->get_maximized_window() == win_id && menu->get_maximized_mode() == WIN_MAX_WORLD);
    std::string plusplus_style = is_hov_plusplus ? "\033[1;30;46m" : (is_act_plusplus ? "\033[1;37;44m" : "\033[1;36;40m");
    menu->draw_text(top, left + 5, "[++]", plusplus_style);

    // [X] Hide button (at left + width - 4)
    bool is_hov_x = (mouse_y == top && mouse_x >= left + width - 4 && mouse_x < left + width);
    std::string x_style = is_hov_x ? "\033[1;37;41m" : "\033[1;31;40m";
    menu->draw_text(top, left + width - 4, "[X]", x_style);
}

// Returns a "dim" (dark/inactive) version of an ANSI color escape string.
// Strips the bold attribute (1;) and inserts dim (2;) so that windows
// behind the focused window appear visually darker without changing palette.
static std::string make_dim_color(const std::string& col) {
    if (col.empty()) return col;
    std::string out = col;
    // [1;XXm  ->  [2;XXm  (replace bold with dim)
    std::string::size_type pos = out.find("[1;");
    if (pos != std::string::npos) {
        out[pos + 1] = '2';
        return out;
    }
    // [XXm  ->  [2;XXm  (insert explicit dim)
    pos = out.find("[");
    if (pos != std::string::npos) {
        out.insert(pos + 1, "2;");
    }
    return out;
}

MenuSystem::MenuSystem()
    : m_selected_category_idx(0),
      m_hide_menu_panel(false),
      m_hide_trooper_panel(false),
      m_hide_hud_panel(false),
      m_hide_icons_panel(false),
      m_hide_zone2_ide(false),
      m_hide_zone3_sys(false),
      m_hide_zone4_vfs(false),
      m_maximized_window(""),
      m_maximized_mode(WIN_NORMAL),
      m_world_cols(160),
      m_world_rows(48),
      m_viewport_x(0),
      m_viewport_y(0),
      m_system_menu_open(false),
      m_mouse_x(25),
      m_mouse_y(10),
      m_mouse_visible(true),
      m_status_text("Ready. Virtual Mouse Active | [+]: Screen Max | [++]: World Max | [X]: Hide | 1x Space=Click"),
      m_exit_requested(false),
      m_show_keyboard_overlay(false),
      m_trooper_last_answer("Purrrrr! Ask me anything, human."),
      m_trooper_response_idx(0) {
    m_system_menu.title = "GLOBAL SYSTEM MENU (3x TAP)";
}

void MenuSystem::show_hidden_tasks_dialog() {
    std::vector<std::string> items;
    std::vector<std::string> actions;

    items.push_back(std::string(" [1] Main Spatial Menu Panel      ") + (m_hide_menu_panel ? "[HIDDEN - Click to Show]" : "[VISIBLE]"));
    actions.push_back("TOGGLE_WIN:MENU");

    items.push_back(std::string(" [2] Trooper the Cat AI Oracle    ") + (m_hide_trooper_panel ? "[HIDDEN - Click to Show]" : "[VISIBLE]"));
    actions.push_back("TOGGLE_WIN:TROOPER");

    items.push_back(std::string(" [3] Virtual Mouse Spatial HUD    ") + (m_hide_hud_panel ? "[HIDDEN - Click to Show]" : "[VISIBLE]"));
    actions.push_back("TOGGLE_WIN:HUD");

    items.push_back(std::string(" [4] Desktop Quick Launch Icons   ") + (m_hide_icons_panel ? "[HIDDEN - Click to Show]" : "[VISIBLE]"));
    actions.push_back("TOGGLE_WIN:ICONS");

    items.push_back(std::string(" [5] Zone 2: IDE & Code Studio    ") + (m_hide_zone2_ide ? "[HIDDEN - Click to Show]" : "[VISIBLE]"));
    actions.push_back("TOGGLE_WIN:ZONE2");

    items.push_back(std::string(" [6] Zone 3: POSIX Metrics Radar  ") + (m_hide_zone3_sys ? "[HIDDEN - Click to Show]" : "[VISIBLE]"));
    actions.push_back("TOGGLE_WIN:ZONE3");

    items.push_back(std::string(" [7] Zone 4: Storage Vault Canvas ") + (m_hide_zone4_vfs ? "[HIDDEN - Click to Show]" : "[VISIBLE]"));
    actions.push_back("TOGGLE_WIN:ZONE4");

    items.push_back(" [U] >> UNHIDE ALL WINDOWS & PANELS <<");
    actions.push_back("TOGGLE_WIN:ALL");

    show_list_dialog("HIDDEN WINDOWS & TASKS MANAGER [G / H]", items, actions);
    set_status("Hidden Tasks Manager: Click any window to toggle visibility or unhide all.");
}

void MenuSystem::unhide_all_windows() {
    m_hide_menu_panel = false;
    m_hide_trooper_panel = false;
    m_hide_hud_panel = false;
    m_hide_icons_panel = false;
    m_hide_zone2_ide = false;
    m_hide_zone3_sys = false;
    m_hide_zone4_vfs = false;
    set_status("All windows and workspace panels restored to visible.");
}

void MenuSystem::toggle_window_hidden(const std::string& win_id) {
    if (win_id == "MENU") { m_hide_menu_panel = !m_hide_menu_panel; set_status(m_hide_menu_panel ? "Main Menu panel hidden. Press [G/H] to unhide." : "Main Menu panel visible."); }
    else if (win_id == "TROOPER") { m_hide_trooper_panel = !m_hide_trooper_panel; set_status(m_hide_trooper_panel ? "Trooper AI Oracle hidden. Press [G/H] to unhide." : "Trooper AI Oracle visible."); }
    else if (win_id == "HUD") { m_hide_hud_panel = !m_hide_hud_panel; set_status(m_hide_hud_panel ? "Virtual Mouse HUD hidden. Press [G/H] to unhide." : "Virtual Mouse HUD visible."); }
    else if (win_id == "ICONS") { m_hide_icons_panel = !m_hide_icons_panel; set_status(m_hide_icons_panel ? "Desktop Launch Icons hidden. Press [G/H] to unhide." : "Desktop Launch Icons visible."); }
    else if (win_id == "ZONE2") { m_hide_zone2_ide = !m_hide_zone2_ide; set_status(m_hide_zone2_ide ? "Zone 2 IDE workspace hidden. Press [G/H] to unhide." : "Zone 2 IDE workspace visible."); }
    else if (win_id == "ZONE3") { m_hide_zone3_sys = !m_hide_zone3_sys; set_status(m_hide_zone3_sys ? "Zone 3 Metrics Radar hidden. Press [G/H] to unhide." : "Zone 3 Metrics Radar visible."); }
    else if (win_id == "ZONE4") { m_hide_zone4_vfs = !m_hide_zone4_vfs; set_status(m_hide_zone4_vfs ? "Zone 4 Storage Vault hidden. Press [G/H] to unhide." : "Zone 4 Storage Vault visible."); }
    else if (win_id == "ALL") { unhide_all_windows(); }

    // If the window being hidden was maximized, restore normal tiled layout
    // so all other windows become visible again. Without this, clicking [X]
    // on a maximized window leaves m_maximized_window set and every other
    // window's render guard evaluates false => blank screen.
    if (m_maximized_window == win_id) {
        m_maximized_window = "";
        m_maximized_mode = WIN_NORMAL;
    }
}

void MenuSystem::toggle_window_maximize(const std::string& win_id, WindowMaxState mode) {
    if (m_maximized_window == win_id && m_maximized_mode == mode) {
        m_maximized_window = "";
        m_maximized_mode = WIN_NORMAL;
        set_status("Window restored to standard tiled workspace.");
    } else {
        m_maximized_window = win_id;
        m_maximized_mode = mode;
        if (mode == WIN_MAX_VIEWPORT) {
            set_status("Window maximized to screen viewport. (Click [+] again to restore)");
        } else if (mode == WIN_MAX_WORLD) {
            set_status("Window super-maximized across entire virtual world canvas! (Click [++] again to restore)");
        }
    }
}

void MenuSystem::set_world_size(int cols, int rows) {
    TermSize sz = Terminal::instance().get_size();
    if (cols < sz.cols) cols = sz.cols;
    if (rows < sz.rows) rows = sz.rows;
    m_world_cols = cols;
    m_world_rows = rows;
    m_viewport_x = 0;
    m_viewport_y = 0;
    set_status("Canvas Resolution changed to " + int_to_str(m_world_cols) + "x" + int_to_str(m_world_rows) + " [Panning Viewport active]");
}

void MenuSystem::show_resolution_dialog() {
    std::vector<std::string> items;
    std::vector<std::string> actions;

    items.push_back(" [1] Native Terminal Viewport (1x)  [80 x 24]");
    actions.push_back("RES:80:24");

    items.push_back(" [2] Dual-Pane Horizontal Canvas   [160 x 24]");
    actions.push_back("RES:160:24");

    items.push_back(" [3] Quad-Desk Matrix (4 Zones)    [160 x 48] (Recommended)");
    actions.push_back("RES:160:48");

    items.push_back(" [4] Mega-Workstation Canvas       [240 x 72]");
    actions.push_back("RES:240:72");

    items.push_back(" [5] Ultrawide Panoramic Canvas     [320 x 96]");
    actions.push_back("RES:320:96");

    items.push_back(" [6] Extreme Host RAM Stress Test  [480 x 144] (! CAUTION !)");
    actions.push_back("RES:480:144");

    show_list_dialog("VIRTUAL DESKTOP RESOLUTION (HOST RAM EXPANSION)", items, actions);
    set_status("Select Virtual Desktop Canvas size. [EXTREME CAUTION: Limited only by host RAM!]");
}

void MenuSystem::ask_trooper(const std::string& question) {
    (void)question;
    const char* responses[] = {
        "Outlook is purr-fectly positive! Purrrrr.",
        "My cat-tuition says: Definitely YES! Now bring treats.",
        "Cannot predict now, busy napping in the sun... Zzz.",
        "I knocked that doubt off the table. Go for it!",
        "All signs point to MEOW! 100% feline guarantee.",
        "Error 404: Mouse caught and eaten. Try again!",
        "As I see it, yes... now scratch behind my ears!",
        "Signs say YES, provided you serve salmon treats!",
        "Concentrate and ask again after my 3 PM grooming.",
        "Kernel status: 100% purring smoothly on all 4 paws!",
        "Without a doubt! (And I never doubt my whiskers).",
        "Don't count on it, hooman. Maybe in your next 9 lives!",
        "Very doubtful... unless accompanied by fresh catnip.",
        "Reply hazy, busy staring at a laser dot on the wall...",
        "Yes, absolutely. Trooper the Cat has spoken!",
        "My tail is swishing left, so the answer is a hard NO.",
        "Better not tell you now; confidential cat business!",
        "Most likely! Now pet me until I tell you to stop."
    };
    int n = sizeof(responses) / sizeof(responses[0]);
    m_trooper_last_answer = responses[m_trooper_response_idx % n];
    m_trooper_response_idx++;

    std::vector<std::string> lines;
    lines.push_back("      /\\_/\\     TROOPER THE CAT SAYS:");
    lines.push_back("     ( o.o )    ---------------------");
    lines.push_back("      > ^ <     \"" + m_trooper_last_answer + "\"");
    lines.push_back("");
    lines.push_back(" [Press SPACE or Esc to Close]");
    show_dialog("TROOPER THE CAT (AI ORACLE)", lines);
    set_status("Trooper the Cat: \"" + m_trooper_last_answer + "\"");
}

void MenuSystem::calculate_dialog_bounds(int& dlg_top, int& dlg_left, int& dlg_w, int& dlg_h) const {
    TermSize sz = Terminal::instance().get_size();
    if (sz.cols < 20) sz.cols = 80;
    if (sz.rows < 10) sz.rows = 24;

    int longest = static_cast<int>(m_dialog.title.length()) + 8;
    for (size_t i = 0; i < m_dialog.lines.size(); ++i) {
        if (static_cast<int>(m_dialog.lines[i].length()) > longest) {
            longest = static_cast<int>(m_dialog.lines[i].length());
        }
    }

    dlg_w = longest + 6;
    if (dlg_w > sz.cols - 4) dlg_w = sz.cols - 4;
    if (dlg_w < 44) dlg_w = (sz.cols - 4 < 44) ? (sz.cols - 4) : 44;

    dlg_h = static_cast<int>(m_dialog.lines.size()) + 4;
    if (dlg_h > sz.rows - 2) dlg_h = sz.rows - 2;
    if (dlg_h < 7) dlg_h = 7;

    dlg_top = (sz.rows - dlg_h) / 2;
    dlg_left = (sz.cols - dlg_w) / 2;
}

void MenuSystem::show_dialog(const std::string& title, const std::vector<std::string>& content_lines) {
    m_dialog.is_open = true;
    m_dialog.is_selectable_list = false;
    m_dialog.title = title;
    m_dialog.lines.clear();
    m_dialog.actions.clear();
    m_dialog.selected_idx = -1;
    m_dialog.scroll_offset = 0;

    TermSize sz = Terminal::instance().get_size();
    if (sz.cols < 20) sz.cols = 80;
    if (sz.rows < 10) sz.rows = 24;

    int max_wrap_w = sz.cols - 8;
    if (max_wrap_w > 72) max_wrap_w = 72;
    if (max_wrap_w < 24) max_wrap_w = 24;

    for (size_t i = 0; i < content_lines.size(); ++i) {
        std::istringstream iss(content_lines[i]);
        std::string raw_line;
        while (std::getline(iss, raw_line)) {
            if (!raw_line.empty() && raw_line[raw_line.length() - 1] == '\r') raw_line.erase(raw_line.length() - 1);
            if (static_cast<int>(raw_line.length()) <= max_wrap_w) {
                m_dialog.lines.push_back(raw_line);
            } else {
                std::string cur_chunk = "";
                std::istringstream word_stream(raw_line);
                std::string word;
                while (word_stream >> word) {
                    if (cur_chunk.empty()) {
                        cur_chunk = word;
                    } else if (static_cast<int>(cur_chunk.length() + 1 + word.length()) <= max_wrap_w) {
                        cur_chunk += " " + word;
                    } else {
                        m_dialog.lines.push_back(cur_chunk);
                        cur_chunk = word;
                    }
                }
                if (!cur_chunk.empty()) {
                    m_dialog.lines.push_back(cur_chunk);
                }
            }
        }
    }

    int dlg_top = 0, dlg_left = 0, dlg_w = 0, dlg_h = 0;
    calculate_dialog_bounds(dlg_top, dlg_left, dlg_w, dlg_h);

    // Position mouse inside dialog safely on close prompt (World coordinates)
    m_mouse_x = m_viewport_x + dlg_left + 4;
    m_mouse_y = m_viewport_y + dlg_top + dlg_h - 2;
}

void MenuSystem::show_list_dialog(const std::string& title, const std::vector<std::string>& items, const std::vector<std::string>& actions) {
    m_dialog.is_open = true;
    m_dialog.is_selectable_list = true;
    m_dialog.title = title;
    m_dialog.lines = items;
    m_dialog.actions = actions;
    m_dialog.selected_idx = -1;
    m_dialog.scroll_offset = 0;

    int dlg_top = 0, dlg_left = 0, dlg_w = 0, dlg_h = 0;
    calculate_dialog_bounds(dlg_top, dlg_left, dlg_w, dlg_h);

    // Position mouse directly on first list item (World coordinates)
    m_mouse_x = m_viewport_x + dlg_left + 4;
    m_mouse_y = m_viewport_y + dlg_top + 1;
}

void MenuSystem::toggle_system_menu() {
    if (m_dialog.is_open) {
        m_dialog.is_open = false;
    }
    m_system_menu_open = !m_system_menu_open;
    if (m_system_menu_open) {
        TermSize sz = Terminal::instance().get_size();
        if (sz.cols < 10) sz.cols = 80;
        if (sz.rows < 5) sz.rows = 24;
        int sys_w = (sz.cols > 54) ? 50 : (sz.cols - 4);
        int sys_h = static_cast<int>(m_system_menu.items.size()) + 4;
        int sys_top = (sz.rows - sys_h) / 2;
        int sys_left = (sz.cols - sys_w) / 2;

        m_mouse_x = m_viewport_x + sys_left + 4;
        m_mouse_y = m_viewport_y + sys_top + 1;
    }
}

void MenuSystem::move_mouse(int dx, int dy) {
    TermSize sz = Terminal::instance().get_size();
    if (sz.rows < 10) sz.rows = 10;
    if (sz.cols < 30) sz.cols = 30;

    m_mouse_x += dx;
    m_mouse_y += dy;

    if (m_mouse_x < 0) m_mouse_x = 0;
    if (m_mouse_x >= m_world_cols) m_mouse_x = m_world_cols - 1;
    if (m_mouse_y < 0) m_mouse_y = 0;
    if (m_mouse_y >= m_world_rows) m_mouse_y = m_world_rows - 1;

    // Viewport camera smooth edge follow
    int margin_x = 4;
    int margin_y = 3;
    if (m_mouse_x < m_viewport_x + margin_x) m_viewport_x = m_mouse_x - margin_x;
    if (m_mouse_x >= m_viewport_x + sz.cols - margin_x) m_viewport_x = m_mouse_x - sz.cols + margin_x + 1;
    if (m_mouse_y < m_viewport_y + margin_y) m_viewport_y = m_mouse_y - margin_y;
    if (m_mouse_y >= m_viewport_y + sz.rows - margin_y - 2) m_viewport_y = m_mouse_y - sz.rows + margin_y + 3;

    if (m_viewport_x < 0) m_viewport_x = 0;
    if (m_viewport_x > m_world_cols - sz.cols) m_viewport_x = m_world_cols - sz.cols;
    if (m_viewport_y < 0) m_viewport_y = 0;
    if (m_viewport_y > m_world_rows - sz.rows) m_viewport_y = m_world_rows - sz.rows;

    // Direct delegation to DreamScript Graphics/UI drivers if loaded
    std::vector<DSVariant> args;
    args.push_back(DSVariant::from_int(m_mouse_x));
    args.push_back(DSVariant::from_int(m_mouse_y));
    DSEngine::instance().call_procedure("UI_CHECKHOVER", args);
}

void MenuSystem::handle_mouse_click(int x, int y) {
    TermSize sz = Terminal::instance().get_size();
    if (sz.rows < 10) sz.rows = 10;
    if (sz.cols < 30) sz.cols = 30;

    // 1. If an interactive Dialog Window is open
    if (m_dialog.is_open) {
        int dlg_top = 0, dlg_left = 0, dlg_w = 0, dlg_h = 0;
        calculate_dialog_bounds(dlg_top, dlg_left, dlg_w, dlg_h);
        int world_dlg_top = m_viewport_y + dlg_top;
        int world_dlg_left = m_viewport_x + dlg_left;

        if (y == world_dlg_top + dlg_h - 2 || y < world_dlg_top || y >= world_dlg_top + dlg_h || x < world_dlg_left || x >= world_dlg_left + dlg_w) {
            m_dialog.is_open = false;
            set_status("Dialog closed.");
            return;
        }

        if (m_dialog.is_selectable_list) {
            int clicked_row = y - (world_dlg_top + 1);
            if (clicked_row >= 0 && clicked_row < dlg_h - 4) {
                size_t target_idx = m_dialog.scroll_offset + clicked_row;
                if (target_idx < m_dialog.lines.size()) {
                    m_dialog.selected_idx = target_idx;
                    if (target_idx < m_dialog.actions.size()) {
                        std::string act = m_dialog.actions[target_idx];
                        m_dialog.is_open = false;
                        if (!act.empty()) {
                            if (act.rfind("RES:", 0) == 0) {
                                size_t colon1 = act.find(':', 4);
                                if (colon1 != std::string::npos) {
                                    int w = std::atoi(act.substr(4, colon1 - 4).c_str());
                                    int h = std::atoi(act.substr(colon1 + 1).c_str());
                                    set_world_size(w, h);
                                }
                            } else if (act.rfind("TOGGLE_WIN:", 0) == 0) {
                                toggle_window_hidden(act.substr(11));
                            } else {
                                DSEngine::instance().exec_action(act);
                            }
                        }
                    }
                    return;
                }
            }
        } else {
            m_dialog.is_open = false;
            set_status("Dialog closed.");
            return;
        }
        return;
    }

    // 2. If System Menu is open
    if (m_system_menu_open) {
        int sys_w = (sz.cols > 54) ? 50 : (sz.cols - 4);
        int sys_h = static_cast<int>(m_system_menu.items.size()) + 4;
        int world_sys_top = m_viewport_y + (sz.rows - sys_h) / 2;
        int world_sys_left = m_viewport_x + (sz.cols - sys_w) / 2;

        if (y < world_sys_top || y >= world_sys_top + sys_h || x < world_sys_left || x >= world_sys_left + sys_w) {
            close_system_menu();
            return;
        }

        int item_idx = y - (world_sys_top + 1);
        if (item_idx >= 0 && item_idx < static_cast<int>(m_system_menu.items.size())) {
            close_system_menu();
            if (m_system_menu.items[item_idx].on_select) {
                m_system_menu.items[item_idx].on_select();
            } else if (!m_system_menu.items[item_idx].action.empty()) {
                DSEngine::instance().exec_action(m_system_menu.items[item_idx].action);
            }
        }
        return;
    }

    // 2.5 Upper-Left Apple-Style Cat Icon Click (Row 0, Left Corner: [/\/\30w])
    if (y == m_viewport_y + 0 && x >= m_viewport_x && x < m_viewport_x + 9) {
        std::vector<std::string> about_lines;
        about_lines.push_back("================================================================");
        about_lines.push_back("       TROOPEROS 1.0 (MEOW RELEASE) - 100% FREE SOFTWARE        ");
        about_lines.push_back("  Dedicated with love to Trooper the Cat & Open-Access Computing");
        about_lines.push_back("================================================================");
        about_lines.push_back("");
        about_lines.push_back("Author: Nicholas P. Wilde");
        about_lines.push_back("");
        about_lines.push_back("100% FREE SOFTWARE / 100% FREEWARE PROMISE:");
        about_lines.push_back("  TrooperOS is 100% free software. When I die, it is my explicit");
        about_lines.push_back("  wish that TrooperOS becomes 100% unrestricted Freeware with");
        about_lines.push_back("  NO license agreement whatsoever (not even GPL - completely free");
        about_lines.push_back("  for the entire world to use, study, modify, and share).");
        about_lines.push_back("");
        about_lines.push_back("SUPPORT & DONATION POLICY:");
        about_lines.push_back("  TrooperOS is free for everyone. If you are broke or living");
        about_lines.push_back("  paycheck-to-paycheck, PLEASE DO NOT DONATE! Keep your money");
        about_lines.push_back("  for yourself and your family.");
        about_lines.push_back("");
        about_lines.push_back("  However, if you enjoy this system and happen to have an");
        about_lines.push_back("  extra $3 to spare, you are welcome to send a tip to my");
        about_lines.push_back("  PayPal account:");
        about_lines.push_back("");
        about_lines.push_back("      >> nicholaspwilde.1980@yahoo.com <<");
        about_lines.push_back("");
        about_lines.push_back("Thank you for using TrooperOS! Enjoy computing at the speed of purrs! 🐾");

        show_dialog("ABOUT TROOPEROS (100% FREE SOFTWARE)", about_lines);
        set_status("Author & Freeware Info: Nicholas P. Wilde (nicholaspwilde.1980@yahoo.com)");
        return;
    }

    // 3. Top Header Menu Button (Row 0, Right Corner)
    if (y == m_viewport_y + 0 && x >= m_viewport_x + sz.cols - 25) {
        toggle_system_menu();
        return;
    }

    // 4. Category Bar Click (Row 1)
    if (y == m_viewport_y + 1) {
        int cat_col = m_viewport_x + 1;
        for (size_t i = 0; i < m_categories.size(); ++i) {
            int tab_w = static_cast<int>(m_categories[i].title.length()) + 4;
            if (x >= cat_col && x < cat_col + tab_w) {
                m_selected_category_idx = i;
                set_status("Switched to category: " + m_categories[i].title);
                return;
            }
            cat_col += tab_w + 1;
        }
        return;
    }

    // 4.5 Check [+] Viewport Max, [++] World Max, and [X] Hide buttons across active windows
    WinSpec win_specs[7] = {
        {"MENU", m_hide_menu_panel, 3, 2, (sz.cols >= 80) ? 38 : (sz.cols - 4), 10},
        {"TROOPER", m_hide_trooper_panel, 11, 2, (sz.cols >= 80) ? 38 : (sz.cols - 4), 7},
        {"HUD", m_hide_hud_panel, 3, 42, 36, 8},
        {"ICONS", m_hide_icons_panel, 12, 42, 36, 7},
        {"ZONE2", m_hide_zone2_ide, 3, 82, 74, 16},
        {"ZONE3", m_hide_zone3_sys, 22, 2, 76, 16},
        {"ZONE4", m_hide_zone4_vfs, 22, 82, 74, 16}
    };

    for (int w = 0; w < 7; ++w) {
        if (win_specs[w].is_hidden) continue;
        if (!m_maximized_window.empty() && m_maximized_window != win_specs[w].id) continue;
        WinBounds b = get_win_bounds(this, win_specs[w].id, win_specs[w].nt, win_specs[w].nl, win_specs[w].nw, win_specs[w].nh, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);
        if (y == b.top) {
            if (x >= b.left + 2 && x < b.left + 5) { toggle_window_maximize(win_specs[w].id, WIN_MAX_VIEWPORT); return; }
            if (x >= b.left + 5 && x < b.left + 9) { toggle_window_maximize(win_specs[w].id, WIN_MAX_WORLD); return; }
            if (x >= b.left + b.width - 4 && x < b.left + b.width) { toggle_window_hidden(win_specs[w].id); return; }
        }
    }

    // 5. Menu Items Click (Rows 3..N on left side)
    if (!m_hide_menu_panel && !m_categories.empty() && (m_maximized_window.empty() || m_maximized_window == "MENU")) {
        MenuCategory& cat = m_categories[m_selected_category_idx];
        WinBounds b = get_win_bounds(this, "MENU", 3, 2, (sz.cols >= 80) ? 38 : (sz.cols - 4), static_cast<int>(cat.items.size()) + 2, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);

        if (x >= b.left && x < b.left + b.width && y >= b.top + 1 && y < b.top + b.height) {
            int item_r = y - (b.top + 1);
            if (item_r >= 0 && item_r < static_cast<int>(cat.items.size())) {
                cat.selected_item_idx = static_cast<size_t>(item_r);
                if (cat.items[item_r].on_select) {
                    cat.items[item_r].on_select();
                } else if (!cat.items[item_r].action.empty()) {
                    DSEngine::instance().exec_action(cat.items[item_r].action);
                }
            }
            return;
        }
    }

    // 6. Trooper the Cat AI Oracle Box Direct Click (Left Pane)
    if (!m_hide_trooper_panel && (m_maximized_window.empty() || m_maximized_window == "TROOPER")) {
        WinBounds b = get_win_bounds(this, "TROOPER", 11, 2, (sz.cols >= 80) ? 38 : (sz.cols - 4), 7, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);
        if (x >= b.left && x < b.left + b.width && y >= b.top + 1 && y < b.top + b.height) {
            ask_trooper();
            return;
        }
    }

    // 7. Desktop Launch Icons Direct Click (Right Pane)
    if (!m_hide_icons_panel && (m_maximized_window.empty() || m_maximized_window == "ICONS")) {
        WinBounds b = get_win_bounds(this, "ICONS", 12, 42, 36, 7, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);
        if (x >= b.left && x < b.left + b.width && y >= b.top + 1 && y <= b.top + 5) {
            int app_idx = y - (b.top + 1);
            const char* target_apps[] = {
                "EXPLORER.DS", "SYSINFO.DS", "EDIT.DS", "HELP.DS", "HELLO.DS"
            };
            if (app_idx >= 0 && app_idx < 5) {
                set_status("Launching application: " + std::string(target_apps[app_idx]));
                DSEngine::instance().run_file(target_apps[app_idx]);
                return;
            }
        }
    }

    // 8. General Desktop / Right-Pane Space Click -> Delegate to DreamScript SYS_UI
    if (x >= 42) {
        std::vector<DSVariant> args;
        args.push_back(DSVariant::from_int(x));
        args.push_back(DSVariant::from_int(y));
        DSEngine::instance().call_procedure("UI_DISPATCHCLICK", args);
    }
}

void MenuSystem::handle_action(SpatialAction action) {
    if (action == QUIT) {
        request_exit();
        return;
    }

    if (action == SYSTEM_MENU) {
        toggle_system_menu();
        return;
    }

    // 1. If an interactive Dialog Window is open
    if (m_dialog.is_open) {
        if (m_dialog.is_selectable_list) {
            switch (action) {
                case NAV_UP:
                    if (!m_dialog.lines.empty()) {
                        if (m_dialog.selected_idx > 0) m_dialog.selected_idx--;
                        else m_dialog.selected_idx = m_dialog.lines.size() - 1;
                        if (m_dialog.selected_idx < m_dialog.scroll_offset) m_dialog.scroll_offset = m_dialog.selected_idx;
                        else if (m_dialog.selected_idx >= m_dialog.scroll_offset + 10) m_dialog.scroll_offset = m_dialog.selected_idx - 9;
                    }
                    break;

                case NAV_DOWN:
                    if (!m_dialog.lines.empty()) {
                        if (m_dialog.selected_idx + 1 < m_dialog.lines.size()) m_dialog.selected_idx++;
                        else m_dialog.selected_idx = 0;
                        if (m_dialog.selected_idx < m_dialog.scroll_offset) m_dialog.scroll_offset = m_dialog.selected_idx;
                        else if (m_dialog.selected_idx >= m_dialog.scroll_offset + 10) m_dialog.scroll_offset = m_dialog.selected_idx - 9;
                    }
                    break;

                case NAV_LEFT:
                    m_dialog.is_open = false;
                    break;

                case NAV_RIGHT:
                case ACTIVATE:
                    if (m_dialog.selected_idx < m_dialog.actions.size()) {
                        std::string act = m_dialog.actions[m_dialog.selected_idx];
                        m_dialog.is_open = false;
                        if (!act.empty()) {
                            DSEngine::instance().exec_action(act);
                        }
                    } else {
                        m_dialog.is_open = false;
                    }
                    break;

                default:
                    break;
            }
            return;
        }

        if (action == NAV_LEFT || action == ACTIVATE || action == NAV_RIGHT) {
            m_dialog.is_open = false;
        } else if (action == NAV_UP) {
            if (m_dialog.scroll_offset > 0) m_dialog.scroll_offset--;
        } else if (action == NAV_DOWN) {
            if (m_dialog.scroll_offset + 1 < m_dialog.lines.size()) m_dialog.scroll_offset++;
        }
        return;
    }

    // 2. If System Menu is open
    if (m_system_menu_open) {
        if (m_system_menu.items.empty()) {
            if (action == NAV_LEFT || action == ACTIVATE) {
                close_system_menu();
            }
            return;
        }

        switch (action) {
            case NAV_UP:
                if (m_system_menu.selected_item_idx > 0) m_system_menu.selected_item_idx--;
                else m_system_menu.selected_item_idx = m_system_menu.items.size() - 1;
                break;

            case NAV_DOWN:
                if (m_system_menu.selected_item_idx + 1 < m_system_menu.items.size()) m_system_menu.selected_item_idx++;
                else m_system_menu.selected_item_idx = 0;
                break;

            case NAV_LEFT:
                close_system_menu();
                break;

            case ACTIVATE:
            case NAV_RIGHT:
                if (!m_system_menu.items.empty()) {
                    size_t idx = m_system_menu.selected_item_idx;
                    close_system_menu();
                    if (m_system_menu.items[idx].on_select) {
                        m_system_menu.items[idx].on_select();
                    } else if (!m_system_menu.items[idx].action.empty()) {
                        DSEngine::instance().exec_action(m_system_menu.items[idx].action);
                    }
                }
                break;

            default:
                break;
        }
        return;
    }

    // 3. Normal Main Menu navigation
    if (m_categories.empty()) return;

    MenuCategory& cur_cat = m_categories[m_selected_category_idx];

    switch (action) {
        case NAV_UP:
            if (!cur_cat.items.empty()) {
                if (cur_cat.selected_item_idx > 0) cur_cat.selected_item_idx--;
                else cur_cat.selected_item_idx = cur_cat.items.size() - 1;
            }
            break;

        case NAV_DOWN:
            if (!cur_cat.items.empty()) {
                if (cur_cat.selected_item_idx + 1 < cur_cat.items.size()) cur_cat.selected_item_idx++;
                else cur_cat.selected_item_idx = 0;
            }
            break;

        case NAV_LEFT:
            if (m_selected_category_idx > 0) m_selected_category_idx--;
            else m_selected_category_idx = m_categories.size() - 1;
            break;

        case NAV_RIGHT:
        case ACTIVATE:
            if (!cur_cat.items.empty()) {
                size_t idx = cur_cat.selected_item_idx;
                if (cur_cat.items[idx].on_select) {
                    cur_cat.items[idx].on_select();
                } else if (!cur_cat.items[idx].action.empty()) {
                    DSEngine::instance().exec_action(cur_cat.items[idx].action);
                }
            }
            break;

        default:
            break;
    }
}

void MenuSystem::buf_clear(int rows, int cols) {
    int max_r = (m_world_rows > rows) ? m_world_rows : rows;
    int max_c = (m_world_cols > cols) ? m_world_cols : cols;

    if (static_cast<int>(m_screen_buf.size()) < max_r) {
        m_screen_buf.resize(max_r);
    }
    for (int r = 0; r < max_r; ++r) {
        if (static_cast<int>(m_screen_buf[r].size()) < max_c) {
            m_screen_buf[r].resize(max_c, Cell(' ', ""));
        }
        for (int c = 0; c < max_c; ++c) {
            m_screen_buf[r][c].ch = ' ';
            m_screen_buf[r][c].color = "";
        }
    }
}

void MenuSystem::buf_draw_text(int r, int c, const std::string& text, const std::string& color, int max_w) {
    if (r < 0 || r >= m_world_rows) return;
    int len = static_cast<int>(text.length());
    if (max_w >= 0 && len > max_w) len = max_w;

    // Draw the actual text characters with the given color
    for (int i = 0; i < len; ++i) {
        int col = c + i;
        if (col >= 0 && col < m_world_cols) {
            m_screen_buf[r][col].ch = text[i];
            m_screen_buf[r][col].color = color;
        }
    }

    // Pad remaining cells up to max_w with spaces carrying the same color.
    // Without this, a hover highlight background (e.g. amber \033[1;30;43m)
    // bleeds into adjacent uncolored cells, producing the "puke brown smear"
    // that runs from the hovered launcher icon down through the screen.
    if (max_w > len) {
        for (int i = len; i < max_w; ++i) {
            int col = c + i;
            if (col >= 0 && col < m_world_cols) {
                m_screen_buf[r][col].ch = ' ';
                m_screen_buf[r][col].color = color;
            }
        }
    }
}

void MenuSystem::buf_draw_box(int top, int left, int width, int height, const std::string& title, const std::string& border_color) {
    if (width < 2 || height < 2) return;
    int bottom = top + height - 1;
    int right = left + width - 1;

    // Fill the entire interior with solid black spaces before drawing the
    // border edges. Without this every window is transparent -- content from
    // windows drawn earlier shows straight through the interior of windows
    // drawn later (dialogs, system menu, maximized panels all affected).
    static const std::string interior_fill = "\033[0;40m"; // reset + black bg
    for (int r = top + 1; r < bottom; ++r) {
        for (int c = left + 1; c < right; ++c) {
            if (r >= 0 && r < m_world_rows && c >= 0 && c < m_world_cols) {
                m_screen_buf[r][c].ch    = ' ';
                m_screen_buf[r][c].color = interior_fill;
            }
        }
    }

    buf_draw_text(top, left, "+", border_color);
    buf_draw_text(top, right, "+", border_color);
    buf_draw_text(bottom, left, "+", border_color);
    buf_draw_text(bottom, right, "+", border_color);

    for (int c = left + 1; c < right; ++c) {
        buf_draw_text(top, c, "-", border_color);
        buf_draw_text(bottom, c, "-", border_color);
    }
    for (int r = top + 1; r < bottom; ++r) {
        buf_draw_text(r, left, "|", border_color);
        buf_draw_text(r, right, "|", border_color);
    }

    if (!title.empty() && width > static_cast<int>(title.length()) + 14) {
        buf_draw_text(top, left + 10, " " + title + " ", "\033[1;37;44m");
    }
}

void MenuSystem::buf_flush(int rows, int cols) {
    std::string out = "";
    out.reserve(rows * (cols + 32));

    for (int r = 0; r < rows; ++r) {
        int world_r = m_viewport_y + r;
        std::ostringstream ss_pos;
        ss_pos << "\033[" << (r + 1) << ";1H";
        out += ss_pos.str();

        std::string current_color = "";
        for (int c = 0; c < cols; ++c) {
            int world_c = m_viewport_x + c;

            // Virtual Mouse Pointer: Render glowing cyan/gold '+' on screen
            if (m_mouse_visible && world_r == m_mouse_y && world_c == m_mouse_x) {
                out += "\033[1;30;43m+\033[0m";
                current_color = "";
                continue;
            }

            if (world_r >= 0 && world_r < m_world_rows && world_c >= 0 && world_c < m_world_cols) {
                const Cell& cell = m_screen_buf[world_r][world_c];
                if (cell.color != current_color) {
                    // Reset before an empty-color cell so background highlights
                    // (amber/cyan hover) cannot bleed beyond their text boundary.
                    if (cell.color.empty()) {
                        out += "\033[0m";
                    } else {
                        out += cell.color;
                    }
                    current_color = cell.color;
                }
                out += cell.ch;
            } else {
                if (!current_color.empty()) {
                    out += "\033[0m";
                    current_color = "";
                }
                out += ' ';
            }
        }
        if (!current_color.empty()) {
            out += "\033[0m";
        }
        out += "\033[K";
    }

    out += "\033[0m";
    std::fwrite(out.data(), 1, out.size(), stdout);
    std::fflush(stdout);
}

void MenuSystem::render(int last_raw_key, const KeyCoord& last_coord, int space_streak, const std::string& status_msg) {
    (void)last_raw_key;
    (void)last_coord;
    (void)space_streak;
    TermSize sz = Terminal::instance().get_size();
    if (sz.rows < 10) sz.rows = 10;
    if (sz.cols < 30) sz.cols = 30;

    buf_clear(sz.rows, sz.cols);

    // =========================================================================
    // VIRTUAL WORLD OBJECTS & EXPANDED QUADRANT ZONES
    // =========================================================================

    // --- ZONE 1: PRIMARY DESKTOP CANVAS (0, 0) ---
    // 1. Active Menu Window & Items (Left side)
    if (!m_hide_menu_panel && !m_categories.empty() && (m_maximized_window.empty() || m_maximized_window == "MENU")) {
        const MenuCategory& cat = m_categories[m_selected_category_idx];
        WinBounds b = get_win_bounds(this, "MENU", 3, 2, (sz.cols >= 80) ? 38 : (sz.cols - 4), static_cast<int>(cat.items.size()) + 2, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);

        buf_draw_box(b.top, b.left, b.width, b.height, cat.title, "\033[1;36m");
        draw_win_header_buttons(this, "MENU", b.top, b.left, b.width, m_mouse_x, m_mouse_y);

        int hovered_item_idx = -1;
        int max_vis = b.height - 2;
        for (size_t i = 0; i < cat.items.size() && static_cast<int>(i) < max_vis; ++i) {
            int item_r = b.top + 1 + static_cast<int>(i);
            std::string item_text = " " + cat.items[i].label;
            int text_w = b.width - 4;
            bool is_hovered = (m_mouse_y == item_r && m_mouse_x >= b.left && m_mouse_x < b.left + b.width);

            if (is_hovered) {
                hovered_item_idx = static_cast<int>(i);
                buf_draw_text(item_r, b.left + 1, ">>" + item_text + std::string(text_w > static_cast<int>(item_text.length() + 1) ? text_w - item_text.length() - 1 : 0, ' '), "\033[1;30;46m", text_w);
            } else {
                buf_draw_text(item_r, b.left + 1, "  " + item_text, "\033[37m", text_w);
            }
        }

        if (hovered_item_idx >= 0 && hovered_item_idx < static_cast<int>(cat.items.size())) {
            std::string desc = "Info: " + cat.items[hovered_item_idx].description;
            buf_draw_text(b.top + b.height - 1, b.left + 10, desc, "\033[1;33m", b.width - 15);
        }
    }

    // Trooper the Cat ANSI Avatar & AI Oracle Box
    if (!m_hide_trooper_panel && (m_maximized_window.empty() || m_maximized_window == "TROOPER")) {
        WinBounds b = get_win_bounds(this, "TROOPER", 11, 2, (sz.cols >= 80) ? 38 : (sz.cols - 4), 7, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);

        buf_draw_box(b.top, b.left, b.width, b.height, "TROOPER THE CAT (AI ORACLE)", "\033[1;32m");
        draw_win_header_buttons(this, "TROOPER", b.top, b.left, b.width, m_mouse_x, m_mouse_y);

        buf_draw_text(b.top + 1, b.left + 2, " /\\_/\\   \"" + m_trooper_last_answer + "\"", "\033[1;36m", b.width - 4);
        buf_draw_text(b.top + 2, b.left + 2, "( o.o )  Status: Purring on POSIX Kernel", "\033[1;37m", b.width - 4);
        buf_draw_text(b.top + 3, b.left + 2, " > ^ <   Dedicated to Trooper the Cat!", "\033[1;35m", b.width - 4);

        int ask_r = b.top + 4;
        bool is_ask_hov = (m_mouse_y == ask_r && m_mouse_x >= b.left && m_mouse_x < b.left + b.width);
        if (is_ask_hov) {
            buf_draw_text(ask_r, b.left + 2, ">> [ CLICK TO ASK TROOPER! ] <<", "\033[1;30;43m", b.width - 4);
        } else {
            buf_draw_text(ask_r, b.left + 2, "   [ CLICK TO ASK TROOPER! ]   ", "\033[1;33m", b.width - 4);
        }
    }

    // Spatial Virtual Mouse HUD & Quick Launch Icons (Zone 1 Right side)
    if (!m_hide_hud_panel && (m_maximized_window.empty() || m_maximized_window == "HUD")) {
        WinBounds b = get_win_bounds(this, "HUD", 3, 42, 36, 8, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);

        buf_draw_box(b.top, b.left, b.width, b.height, "VIRTUAL MOUSE HUD", "\033[36m");
        draw_win_header_buttons(this, "HUD", b.top, b.left, b.width, m_mouse_x, m_mouse_y);

        const char* rows[] = {
            " [1..0/Q..P] -> North Zone Vector",
            " [A..L/Tab]  -> West / East Axis ",
            " [Z..M/.,/]  -> South Zone Vector",
            " [CAPS LOCK] -> Arrow-Only Mode  ",
            " >> 1x SPACE=CLICK | 3x=MENU <<  "
        };

        for (int i = 0; i < 5; ++i) {
            std::string row_color = (i == 4) ? "\033[1;33m" : (i == 3 ? "\033[1;36m" : "\033[37m");
            buf_draw_text(b.top + 1 + i, b.left + 2, rows[i], row_color, b.width - 4);
        }
    }

    if (!m_hide_icons_panel && (m_maximized_window.empty() || m_maximized_window == "ICONS")) {
        WinBounds b = get_win_bounds(this, "ICONS", 12, 42, 36, 7, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);

        buf_draw_box(b.top, b.left, b.width, b.height, "DESKTOP LAUNCH ICONS", "\033[1;35m");
        draw_win_header_buttons(this, "ICONS", b.top, b.left, b.width, m_mouse_x, m_mouse_y);

        const char* app_names[] = {
            "Workspace Files   (EXPLORER.DS)",
            "Hardware Metrics  (SYSINFO.DS) ",
            "Text File Editor  (EDIT.DS)    ",
            "System Help Guide (HELP.DS)    ",
            "Hello Demo Script (HELLO.DS)   "
        };

        for (int j = 0; j < 5; ++j) {
            int r_pos = b.top + 1 + j;
            bool is_icon_hov = (m_mouse_y == r_pos && m_mouse_x >= b.left && m_mouse_x < b.left + b.width);
            std::string num_str = "[" + int_to_str(j + 1) + "] ";
            if (is_icon_hov) {
                buf_draw_text(r_pos, b.left + 2, ">> " + num_str + "CLICK TO LAUNCH: " + std::string(app_names[j]), "\033[1;30;43m", b.width - 4);
            } else {
                buf_draw_text(r_pos, b.left + 2, "   ", "\033[37m", 3);
                buf_draw_text(r_pos, b.left + 5, num_str, "\033[1;33m", static_cast<int>(num_str.length()));
                buf_draw_text(r_pos, b.left + 5 + static_cast<int>(num_str.length()), std::string(app_names[j]), "\033[1;37m", b.width - 4 - 3 - static_cast<int>(num_str.length()));
            }
        }
    }

    // --- ZONE 2: DEVELOPER & CODE STUDIO WORKSPACE (EAST: X >= 80) ---
    if (!m_hide_zone2_ide && (m_world_cols > 80 || m_maximized_window == "ZONE2") && (m_maximized_window.empty() || m_maximized_window == "ZONE2")) {
        WinBounds b = get_win_bounds(this, "ZONE2", 3, 82, 74, 16, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);

        buf_draw_box(b.top, b.left, b.width, b.height, "ZONE 2: DEVELOPER & CODE STUDIO WORKSPACE (EAST)", "\033[1;33m");
        draw_win_header_buttons(this, "ZONE2", b.top, b.left, b.width, m_mouse_x, m_mouse_y);

        buf_draw_text(b.top + 1, b.left + 2, ">> DREAMSCRIPT INTERACTIVE CODE STUDIO ACTIVE", "\033[1;36m", b.width - 4);
        buf_draw_text(b.top + 3, b.left + 2, "* Press ^R / F5 in IDE to execute scripts in memory.", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 4, b.left + 2, "* Press ^S / F3 to save directly to local workspace disk.", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 5, b.left + 2, "* Real-time Syntax Checker & AST Validation Engine active.", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 7, b.left + 2, "* Accessible via FILES -> DreamScript Studio (IDE).", "\033[1;32m", b.width - 4);
        buf_draw_text(b.top + 9, b.left + 2, "Glide pointer West [A..L] to return to Main Desktop.", "\033[1;30;47m", b.width - 4);
    }

    // --- ZONE 3: REALTIME METRICS & POSIX RADAR (SOUTH: Y >= 24) ---
    if (!m_hide_zone3_sys && (m_world_rows > 24 || m_maximized_window == "ZONE3") && (m_maximized_window.empty() || m_maximized_window == "ZONE3")) {
        WinBounds b = get_win_bounds(this, "ZONE3", 22, 2, 76, 16, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);

        buf_draw_box(b.top, b.left, b.width, b.height, "ZONE 3: REALTIME METRICS & POSIX RADAR (SOUTH)", "\033[1;32m");
        draw_win_header_buttons(this, "ZONE3", b.top, b.left, b.width, m_mouse_x, m_mouse_y);

        buf_draw_text(b.top + 1, b.left + 2, ">> POSIX HARDWARE & ENVIRONMENT DIAGNOSTICS", "\033[1;33m", b.width - 4);
        buf_draw_text(b.top + 3, b.left + 2, "* Dynamic Virtual World Dimensions: " + int_to_str(m_world_cols) + " cols x " + int_to_str(m_world_rows) + " rows", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 4, b.left + 2, "* Floating Camera Viewport: (" + int_to_str(m_viewport_x) + ", " + int_to_str(m_viewport_y) + ")", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 5, b.left + 2, "* Pure DreamScript VFS + Minimal Libc Target Active.", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 7, b.left + 2, "Glide pointer North [1..0/Q..P] to return to Main Desktop.", "\033[1;30;47m", b.width - 4);
    }

    // --- ZONE 4: STORAGE VAULT & EXPANDED FILES (SOUTHEAST: X >= 80 && Y >= 24) ---
    if (!m_hide_zone4_vfs && ((m_world_cols > 80 && m_world_rows > 24) || m_maximized_window == "ZONE4") && (m_maximized_window.empty() || m_maximized_window == "ZONE4")) {
        WinBounds b = get_win_bounds(this, "ZONE4", 22, 82, 74, 16, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);

        buf_draw_box(b.top, b.left, b.width, b.height, "ZONE 4: STORAGE VAULT & EXPANDED FILES (SOUTHEAST)", "\033[1;35m");
        draw_win_header_buttons(this, "ZONE4", b.top, b.left, b.width, m_mouse_x, m_mouse_y);

        buf_draw_text(b.top + 1, b.left + 2, ">> DUAL-LAYER VFS (ROM-FS & HOST DISK)", "\033[1;36m", b.width - 4);
        buf_draw_text(b.top + 3, b.left + 2, "* 16 Baked-in Static ROM Drivers & Userland Applications.", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 4, b.left + 2, "* Host Disk Overlay: Transparent read/write workspace.", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 5, b.left + 2, "* Extract ROM feature available in Files/System menu.", "\033[37m", b.width - 4);
        buf_draw_text(b.top + 7, b.left + 2, "Glide pointer North/West to return to Main Desktop.", "\033[1;30;47m", b.width - 4);
    }

    // =========================================================================
    // ANCHORED VIEWPORT UI LAYERS (Always pinned to user's terminal camera)
    // =========================================================================

    // 1. Top Header (Row 0 of Viewport)
    std::string header_bg = "\033[1;37;44m";
    buf_draw_text(m_viewport_y + 0, m_viewport_x + 0, std::string(sz.cols, ' '), header_bg);

    // Upper-left Apple-style Cat Icon (Pure ANSI black on white [/\/\30w])
    std::string cat_icon = "[/\\/\\30w] ";
    bool is_hov_cat = (m_mouse_y == m_viewport_y && m_mouse_x < m_viewport_x + static_cast<int>(cat_icon.length()));
    std::string cat_style = is_hov_cat ? "\033[1;30;43m" : "\033[1;30;47m";
    buf_draw_text(m_viewport_y + 0, m_viewport_x + 0, cat_icon, cat_style);

    std::string compass = "NW";
    if (m_viewport_x > 0 && m_viewport_y == 0) compass = "NE";
    else if (m_viewport_x == 0 && m_viewport_y > 0) compass = "SW";
    else if (m_viewport_x > 0 && m_viewport_y > 0) compass = "SE";

    std::ostringstream ss_title;
    ss_title << "| TrooperOS | Canvas: " << m_world_cols << "x" << m_world_rows
             << " | View: (" << m_viewport_x << "," << m_viewport_y << ") [" << compass << "]";
    std::string title_line = ss_title.str();
    if (sz.cols > 35) {
        buf_draw_text(m_viewport_y + 0, m_viewport_x + static_cast<int>(cat_icon.length()), title_line, header_bg);
    }

    std::string menu_btn = " [ MENU (3x Space) ] ";
    if (sz.cols > 45) {
        int btn_col = sz.cols - static_cast<int>(menu_btn.length()) - 1;
        bool is_hov_menu = (m_mouse_y == m_viewport_y && m_mouse_x >= m_viewport_x + btn_col);
        std::string btn_style = is_hov_menu ? "\033[1;30;46m" : "\033[1;33;44m";
        buf_draw_text(m_viewport_y + 0, m_viewport_x + btn_col, menu_btn, btn_style);
    }

    // 2. Horizontal Category Bar (Row 1 of Viewport)
    std::string bar_bg = "\033[30;47m";
    buf_draw_text(m_viewport_y + 1, m_viewport_x + 0, std::string(sz.cols, ' '), bar_bg);

    int cat_col = 1;
    for (size_t i = 0; i < m_categories.size(); ++i) {
        int tab_w = static_cast<int>(m_categories[i].title.length()) + 4;
        if (cat_col + tab_w > sz.cols) break;
        bool is_hovered = (m_mouse_y == m_viewport_y + 1 && m_mouse_x >= m_viewport_x + cat_col && m_mouse_x < m_viewport_x + cat_col + tab_w);
        if (is_hovered) {
            buf_draw_text(m_viewport_y + 1, m_viewport_x + cat_col, " *" + m_categories[i].title + "* ", "\033[1;30;46m");
        } else if (i == m_selected_category_idx && !m_system_menu_open && !m_dialog.is_open) {
            buf_draw_text(m_viewport_y + 1, m_viewport_x + cat_col, "[ " + m_categories[i].title + " ]", "\033[1;37;42m");
        } else {
            buf_draw_text(m_viewport_y + 1, m_viewport_x + cat_col, "  " + m_categories[i].title + "  ", bar_bg);
        }
        cat_col += tab_w + 1;
    }

    // 3. Always-Visible 3-Line Outlined Quick Help & Context Guide Window (Across Full Screen)
    int guide_top = m_viewport_y + sz.rows - 4;
    int guide_w = sz.cols;
    if (sz.rows >= 10) {
        std::string guide_context = "";
        std::string guide_keys = "";

        // Check if hovering over any window's [+], [++], or [X] buttons
        bool hovering_plus_button = false;
        bool hovering_plusplus_button = false;
        bool hovering_x_button = false;

        WinSpec win_specs[7] = {
            {"MENU", m_hide_menu_panel, 3, 2, (sz.cols >= 80) ? 38 : (sz.cols - 4), 10},
            {"TROOPER", m_hide_trooper_panel, 11, 2, (sz.cols >= 80) ? 38 : (sz.cols - 4), 7},
            {"HUD", m_hide_hud_panel, 3, 42, 36, 8},
            {"ICONS", m_hide_icons_panel, 12, 42, 36, 7},
            {"ZONE2", m_hide_zone2_ide, 3, 82, 74, 16},
            {"ZONE3", m_hide_zone3_sys, 22, 2, 76, 16},
            {"ZONE4", m_hide_zone4_vfs, 22, 82, 74, 16}
        };

        for (int w = 0; w < 7; ++w) {
            if (win_specs[w].is_hidden) continue;
            if (!m_maximized_window.empty() && m_maximized_window != win_specs[w].id) continue;
            WinBounds b = get_win_bounds(this, win_specs[w].id, win_specs[w].nt, win_specs[w].nl, win_specs[w].nw, win_specs[w].nh, m_viewport_x, m_viewport_y, sz.cols, sz.rows, m_world_cols, m_world_rows);
            if (m_mouse_y == b.top) {
                if (m_mouse_x >= b.left + 2 && m_mouse_x < b.left + 5) hovering_plus_button = true;
                else if (m_mouse_x >= b.left + 5 && m_mouse_x < b.left + 9) hovering_plusplus_button = true;
                else if (m_mouse_x >= b.left + b.width - 4 && m_mouse_x < b.left + b.width) hovering_x_button = true;
            }
        }

        if (hovering_plus_button) {
            guide_context = "Screen Maximize Button [+]: Maximize window to fit current screen (Click again to restore)";
            guide_keys = "[1x Space / Click]: Toggle Viewport Maximize | Fits window to current terminal view";
        } else if (hovering_plusplus_button) {
            guide_context = "Virtual World Maximize [++]: Expand window across entire virtual world canvas";
            guide_keys = "[1x Space / Click]: Toggle World Canvas Maximize | Spans all quadrants";
        } else if (hovering_x_button) {
            guide_context = "Window Close/Hide Button [X]: Make this window disappear (Press [G/H] to unhide)";
            guide_keys = "[1x Space / Click]: Hide window | [G / H]: Open Hidden Tasks List to restore";
        } else if (m_dialog.is_open) {
            guide_context = "Viewing Modal Dialog: [" + m_dialog.title + "]";
            guide_keys = "[Up/Down]: Scroll lines | [Space/Enter]: Select / Confirm | [Esc]: Close window";
        } else if (m_system_menu_open) {
            guide_context = "Global System Menu Active: Fast shortcut access to kernel utilities & apps";
            guide_keys = "[Up/Down]: Glide pointer | [Space/Enter]: Launch action | [Esc]: Dismiss menu";
        } else if (m_mouse_y == m_viewport_y && m_mouse_x < m_viewport_x + 9) {
            guide_context = "Upper-Left Icon [ /\\/\\30w ]: Nicholas P. Wilde 100% Freeware & Legacy Statement";
            guide_keys = "[1x Space / Click]: Read Freeware dedication, policy, and tip jar info";
        } else if (m_mouse_y == m_viewport_y && m_mouse_x >= m_viewport_x + sz.cols - 25) {
            guide_context = "Global System Menu Button: Summon central system manager";
            guide_keys = "[1x Space]: Open System Menu | (Or rapidly press Space 3 times anywhere!)";
        } else if (m_mouse_y == m_viewport_y + 1) {
            guide_context = "Category Navigation Bar: Browse top-level operating environment menus";
            guide_keys = "[A..L]: Glide Left/Right | [1x Space]: Switch active category tab";
        } else if (!m_hide_menu_panel && m_mouse_x < 40 && m_mouse_y >= 3 && m_mouse_y <= 10) {
            if (!m_categories.empty()) {
                const MenuCategory& cat = m_categories[m_selected_category_idx];
                int hovered_idx = m_mouse_y - 4;
                if (hovered_idx >= 0 && hovered_idx < static_cast<int>(cat.items.size())) {
                    guide_context = "Menu Item: " + cat.items[hovered_idx].label + " - " + cat.items[hovered_idx].description;
                    guide_keys = "[1x Space]: Launch this application | [Z..M/1..0]: Glide pointer";
                } else {
                    guide_context = "Menu Category: [" + cat.title + "] - Explore resident applications";
                    guide_keys = "[Z..M / 1..0]: Move pointer over item | [1x Space]: Select & Launch";
                }
            }
        } else if (!m_hide_trooper_panel && m_mouse_x < 40 && m_mouse_y >= 11 && m_mouse_y <= 18) {
            guide_context = "Trooper the Cat: AI Oracle 8-Ball Companion & Resident Mascot!";
            guide_keys = "[1x Space on Button]: Ask Trooper a question for instant feline advice & purrs!";
        } else if (!m_hide_icons_panel && m_mouse_x >= 42 && m_mouse_x < 80 && m_mouse_y >= 12 && m_mouse_y <= 19) {
            int app_idx = m_mouse_y - 13;
            const char* names[] = {"EXPLORER.DS", "SYSINFO.DS", "EDIT.DS", "HELP.DS", "HELLO.DS"};
            if (app_idx >= 0 && app_idx < 5) {
                guide_context = "Desktop Launch Panel: Target App [" + std::string(names[app_idx]) + "]";
                guide_keys = "[1x Space]: Launch app immediately | [1..5]: Keyboard direct access";
            } else {
                guide_context = "Desktop Quick Launch Panel: One-click app launchers";
                guide_keys = "[1x Space]: Click glowing yellow number to launch app";
            }
        } else if (!m_hide_zone2_ide && m_mouse_x >= 80 && m_mouse_y < 24) {
            guide_context = "Zone 2 [EAST]: Developer Workspace & DreamScript IDE Zone";
            guide_keys = "Glide West [A..L] to return to Desktop | Launch IDE from Files menu";
        } else if (!m_hide_zone3_sys && m_mouse_x < 80 && m_mouse_y >= 24) {
            guide_context = "Zone 3 [SOUTH]: Realtime POSIX Diagnostics & Architecture Metrics";
            guide_keys = "Glide North [1..0/Q..P] to return to Desktop";
        } else if (!m_hide_zone4_vfs && m_mouse_x >= 80 && m_mouse_y >= 24) {
            guide_context = "Zone 4 [SOUTHEAST]: Storage Vault & Dual-Layer VFS Canvas";
            guide_keys = "Glide North/West to return to Desktop";
        } else {
            guide_context = "TrooperOS Desktop | Pos: (" + int_to_str(m_mouse_x) + "," + int_to_str(m_mouse_y) + ") | Canvas: " + int_to_str(m_world_cols) + "x" + int_to_str(m_world_rows);
            guide_keys = "[+]: Screen Max | [++]: World Max | [X]: Hide | [G/H]: Tasks | [Space]: Click";
        }

        // Top border outline across full screen
        std::string top_bar = "+-- [?] ALWAYS-VISIBLE CONTEXT GUIDE ";
        if (static_cast<int>(top_bar.length()) < guide_w - 1) {
            top_bar += std::string(guide_w - 1 - top_bar.length(), '-');
        }
        top_bar += "+";
        buf_draw_text(guide_top, m_viewport_x + 0, top_bar, "\033[1;36m", guide_w);

        // Line 1: Context line
        std::string l1 = "| Context: " + guide_context;
        if (static_cast<int>(l1.length()) < guide_w - 1) l1 += std::string(guide_w - 1 - l1.length(), ' ');
        l1 += "|";
        buf_draw_text(guide_top + 1, m_viewport_x + 0, l1, "\033[1;33;40m", guide_w);

        // Line 2: Keys line
        std::string l2 = "| Keys   : " + guide_keys;
        if (static_cast<int>(l2.length()) < guide_w - 1) l2 += std::string(guide_w - 1 - l2.length(), ' ');
        l2 += "|";
        buf_draw_text(guide_top + 2, m_viewport_x + 0, l2, "\033[1;37;40m", guide_w);
    }

    // 4. Interactive Modal Dialog Window (Centered in Viewport)
    if (m_dialog.is_open) {
        int dlg_top = 0, dlg_left = 0, dlg_w = 0, dlg_h = 0;
        calculate_dialog_bounds(dlg_top, dlg_left, dlg_w, dlg_h);

        int render_dlg_top = m_viewport_y + dlg_top;
        int render_dlg_left = m_viewport_x + dlg_left;

        buf_draw_box(render_dlg_top, render_dlg_left, dlg_w, dlg_h, m_dialog.title, "\033[1;32;40m");

        int max_visible_lines = dlg_h - 4;
        for (int i = 0; i < max_visible_lines; ++i) {
            size_t idx = m_dialog.scroll_offset + i;
            if (idx >= m_dialog.lines.size()) break;
            int row_y = render_dlg_top + 1 + i;
            int text_w = dlg_w - 4;
            bool is_hovered = (m_mouse_y == row_y && m_mouse_x >= render_dlg_left && m_mouse_x < render_dlg_left + dlg_w);

            if (m_dialog.is_selectable_list) {
                if (is_hovered) {
                    std::string item_text = "> " + m_dialog.lines[idx];
                    if (static_cast<int>(item_text.length()) < text_w) {
                        item_text += std::string(text_w - item_text.length(), ' ');
                    }
                    buf_draw_text(row_y, render_dlg_left + 2, item_text, "\033[1;30;46m", text_w);
                } else if (idx == m_dialog.selected_idx) {
                    std::string item_text = "> " + m_dialog.lines[idx];
                    if (static_cast<int>(item_text.length()) < text_w) {
                        item_text += std::string(text_w - item_text.length(), ' ');
                    }
                    buf_draw_text(row_y, render_dlg_left + 2, item_text, "\033[1;30;43m", text_w);
                } else {
                    buf_draw_text(row_y, render_dlg_left + 2, "  " + m_dialog.lines[idx], "\033[1;37m", text_w);
                }
            } else {
                buf_draw_text(row_y, render_dlg_left + 2, m_dialog.lines[idx], "\033[1;37m", text_w);
            }
        }

        if (m_dialog.is_selectable_list) {
            buf_draw_text(render_dlg_top + dlg_h - 2, render_dlg_left + 2, " [SPACE / Enter] Open | [Esc] Close | [X] ", "\033[1;33m", dlg_w - 4);
        } else {
            buf_draw_text(render_dlg_top + dlg_h - 2, render_dlg_left + 2, " [Press SPACE / Esc to Close] ", "\033[1;33m", dlg_w - 4);
        }
    }

    // 5. Global System Menu Overlay (Centered in Viewport)
    if (m_system_menu_open) {
        int sys_w = (sz.cols > 54) ? 50 : (sz.cols - 4);
        int sys_h = static_cast<int>(m_system_menu.items.size()) + 4;
        int sys_top = m_viewport_y + (sz.rows - sys_h) / 2;
        int sys_left = m_viewport_x + (sz.cols - sys_w) / 2;

        buf_draw_box(sys_top, sys_left, sys_w, sys_h, m_system_menu.title, "\033[1;31;40m");

        for (size_t i = 0; i < m_system_menu.items.size(); ++i) {
            int r = sys_top + 1 + static_cast<int>(i);
            std::string label = " " + m_system_menu.items[i].label;
            bool is_hovered = (m_mouse_y == r && m_mouse_x >= sys_left && m_mouse_x < sys_left + sys_w);

            if (is_hovered || i == m_system_menu.selected_item_idx) {
                buf_draw_text(r, sys_left + 2, ">>" + label, "\033[1;37;41m", sys_w - 4);
            } else {
                buf_draw_text(r, sys_left + 2, "  " + label, "\033[1;37m", sys_w - 4);
            }
        }
        buf_draw_text(sys_top + sys_h - 2, sys_left + 2, " [SPACE / Enter] Select | [Esc] Close ", "\033[1;33m", sys_w - 4);
    }

    // 6. Status & Hint Bar (Bottom row of Viewport)
    std::string status_bg = "\033[30;46m";
    std::string full_status = " " + (status_msg.empty() ? m_status_text : status_msg);
    buf_draw_text(m_viewport_y + sz.rows - 1, m_viewport_x + 0, std::string(sz.cols, ' '), status_bg);
    buf_draw_text(m_viewport_y + sz.rows - 1, m_viewport_x + 0, full_status, status_bg, sz.cols);

    // =========================================================================
    // WINDOW FOCUS DEPTH PASS: dim every cell outside the focused window.
    // The focused window = whichever window the virtual mouse is currently in.
    // Header row (0), category bar (1), help guide, status bar, dialogs, and
    // the system menu are NEVER dimmed -- they are always fully visible.
    // =========================================================================
    if (!m_dialog.is_open && !m_system_menu_open) {
        // Reuse the same win_specs array already computed above for the guide
        WinSpec focus_specs[7] = {
            {"MENU",   m_hide_menu_panel,   3,  2, (sz.cols >= 80) ? 38 : (sz.cols - 4), 10},
            {"TROOPER",m_hide_trooper_panel,11,  2, (sz.cols >= 80) ? 38 : (sz.cols - 4),  7},
            {"HUD",    m_hide_hud_panel,     3, 42, 36,  8},
            {"ICONS",  m_hide_icons_panel,  12, 42, 36,  7},
            {"ZONE2",  m_hide_zone2_ide,     3, 82, 74, 16},
            {"ZONE3",  m_hide_zone3_sys,    22,  2, 76, 16},
            {"ZONE4",  m_hide_zone4_vfs,    22, 82, 74, 16}
        };

        // Find which window the mouse is currently inside
        WinBounds focused_b; focused_b.top = -1; focused_b.left = -1;
        focused_b.width = 0; focused_b.height = 0;
        for (int fw = 0; fw < 7; ++fw) {
            if (focus_specs[fw].is_hidden) continue;
            if (!m_maximized_window.empty() && m_maximized_window != focus_specs[fw].id) continue;
            WinBounds fb = get_win_bounds(this,
                focus_specs[fw].id,
                focus_specs[fw].nt, focus_specs[fw].nl,
                focus_specs[fw].nw, focus_specs[fw].nh,
                m_viewport_x, m_viewport_y,
                sz.cols, sz.rows, m_world_cols, m_world_rows);
            if (m_mouse_x >= fb.left && m_mouse_x < fb.left + fb.width &&
                m_mouse_y >= fb.top  && m_mouse_y < fb.top  + fb.height) {
                focused_b = fb;
                break;
            }
        }

        // If mouse is inside a window, dim all world cells outside that window.
        // Anchored UI rows (header=0, category=1, guide, status) are exempt.
        int anchor_row0  = m_viewport_y + 0;
        int anchor_row1  = m_viewport_y + 1;
        int guide_row    = m_viewport_y + sz.rows - 4;
        int status_row   = m_viewport_y + sz.rows - 1;

        if (focused_b.top >= 0) {
            for (int r = 0; r < m_world_rows; ++r) {
                // Skip anchored UI rows -- always full brightness
                if (r == anchor_row0 || r == anchor_row1 ||
                    r == guide_row   || r == guide_row + 1 ||
                    r == guide_row + 2 || r == status_row) continue;
                for (int c = 0; c < m_world_cols; ++c) {
                    bool inside = (r >= focused_b.top &&
                                   r <  focused_b.top  + focused_b.height &&
                                   c >= focused_b.left &&
                                   c <  focused_b.left + focused_b.width);
                    if (!inside) {
                        Cell& cell = m_screen_buf[r][c];
                        if (!cell.color.empty()) {
                            cell.color = make_dim_color(cell.color);
                        }
                    }
                }
            }
        }
    }

    buf_flush(sz.rows, sz.cols);
}

} // namespace trooperos
