// [TROOPEROS_METADATA_START]
// FILE: ds_engine.cpp
// INCLUDES: ds_engine.hpp, menu.hpp, sstream, iostream, algorithm, ctime, iomanip, windows.h, process.h, sys/utsname.h, unistd.h
// CLASSES_DECLARED: None
// EXPORTED_SYMBOLS: DSVariant::to_str, DSVariant::is_truthy, DSEngine::init, DSEngine::trim, DSEngine::to_upper, DSEngine::register_native_func, DSEngine::set_global, render_html_to_lynx, trigger_kernel_emergency_lifeline, check_space_cadence, sync_hardware_state, DSEngine::register_builtins, DSEngine::run_file, DSEngine::run_script, DSEngine::exec_action, DSEngine::call_procedure, DSEngine::exec_block, DSEngine::exec_line
// OUTBOUND_CALLS: to_str() [ds_engine.hpp]; is_truthy() [ds_engine.hpp]; init() [ds_engine.hpp]; run_script() [ds_engine.hpp]; run_file() [ds_engine.hpp]; call_procedure() [ds_engine.hpp]; exec_action() [ds_engine.hpp]; set_global() [ds_engine.hpp]; register_native_func() [ds_engine.hpp]; trim() [ds_engine.hpp]; to_upper() [ds_engine.hpp]; register_builtins() [ds_engine.hpp]; exec_line() [ds_engine.hpp]; exec_block() [ds_engine.hpp]; clear_categories() [menu.hpp]; add_category() [menu.hpp]; add_item_to_current_category() [menu.hpp]; add_system_menu_item() [menu.hpp]; set_system_menu_title() [menu.hpp]; clear_system_menu() [menu.hpp]; show_dialog() [menu.hpp]; show_list_dialog() [menu.hpp]; render() [menu.hpp]; get_mouse_x() [menu.hpp]; get_mouse_y() [menu.hpp]; set_mouse_pos() [menu.hpp]; move_mouse() [menu.hpp]; handle_mouse_click() [menu.hpp]; set_mouse_visible() [menu.hpp]; is_mouse_visible() [menu.hpp]; is_system_menu_open() [menu.hpp]; toggle_system_menu() [menu.hpp]; close_system_menu() [menu.hpp]; request_exit() [menu.hpp]; set_status() [menu.hpp]; draw_text() [menu.hpp]; draw_box() [menu.hpp]; clear_buffer() [menu.hpp]; flush_buffer() [menu.hpp]; set_world_size() [menu.hpp]; get_world_cols() [menu.hpp]; get_world_rows() [menu.hpp]; get_viewport_x() [menu.hpp]; get_viewport_y() [menu.hpp]; show_resolution_dialog() [menu.hpp]; show_hidden_tasks_dialog() [menu.hpp]; toggle_window_hidden() [menu.hpp]; unhide_all_windows() [menu.hpp]; read_key() [terminal.hpp]; exists() [vfs.hpp]; read_file() [vfs.hpp]; write_file() [vfs.hpp]; click() [sound_module.hpp]
// [TROOPEROS_METADATA_END]

/* ==============================================================================
 * File:        ds_engine.cpp
 * Description: DreamScript (DS) Interpreter Engine Implementation
 * ============================================================================== */

#include "ds_engine.hpp"
#include "menu.hpp"
#include <sstream>
#include <iostream>
#include <algorithm>
#include <ctime>
#include <iomanip>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <process.h>
#else
#include <sys/utsname.h>
#include <unistd.h>
#endif

namespace trooperos {

// Global pointer for native callbacks to access the active DSEngine instance
static DSEngine* g_ds_engine = NULL;

// Converts any DSVariant value into a 64-bit integer number
int64_t DSVariant::to_int() const {
    switch (type) {
        case VT_INT: return i_val;
        case VT_BOOL: return b_val ? -1 : 0;
        case VT_STR: {
            if (s_val.empty()) return 0;
#ifdef _MSC_VER
            return _strtoi64(s_val.c_str(), NULL, 10);
#else
            char* end = NULL;
            return static_cast<int64_t>(std::strtoll(s_val.c_str(), &end, 10));
#endif
        }
        default: return 0;
    }
}

// Converts any DSVariant value into readable text (string)
std::string DSVariant::to_str() const {
    switch (type) {
        case VT_STR: return s_val;
        case VT_INT: {
            std::ostringstream ss;
            ss << i_val;
            return ss.str();
        }
        case VT_BOOL: return b_val ? "True" : "False";
        case VT_EMPTY: return "";
        case VT_NULL: return "Null";
        default: return "";
    }
}

// Checks if a DSVariant counts as "True" in an If statement
bool DSVariant::is_truthy() const {
    switch (type) {
        case VT_BOOL: return b_val;
        case VT_INT: return i_val != 0;
        case VT_STR: return !s_val.empty() && s_val != "0" && s_val != "False";
        default: return false;
    }
}

// Constructor: sets up all the built-in functions
DSEngine::DSEngine() : m_menu_system(NULL) {
    g_ds_engine = this;
    register_builtins();
}

// Connects this interpreter to the active menu display
void DSEngine::init(MenuSystem* menu_system) {
    m_menu_system = menu_system;
    g_ds_engine = this;
}

// Helper to remove leading and trailing whitespace
std::string DSEngine::trim(const std::string& s) {
    size_t start = 0;
    while (start < s.length() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) {
        start++;
    }
    if (start >= s.length()) return "";
    size_t end = s.length() - 1;
    while (end > start && (s[end] == ' ' || s[end] == '\t' || s[end] == '\r' || s[end] == '\n')) {
        end--;
    }
    return s.substr(start, end - start + 1);
}

// Helper to turn text uppercase
std::string DSEngine::to_upper(const std::string& s) {
    std::string res = s;
    for (size_t i = 0; i < res.length(); ++i) {
        char c = res[i];
        if (c >= 'a' && c <= 'z') res[i] = static_cast<char>(c - ('a' - 'A'));
    }
    return res;
}

// Splits a line of code by colons (":")
std::vector<std::string> DSEngine::split_statements(const std::string& line) {
    std::vector<std::string> stmts;
    std::string cur;
    bool in_str = false;

    for (size_t i = 0; i < line.length(); ++i) {
        char c = line[i];
        if (c == '\"') in_str = !in_str;
        if (c == ':' && !in_str) {
            std::string t = trim(cur);
            if (!t.empty()) stmts.push_back(t);
            cur.clear();
        } else {
            cur += c;
        }
    }
    std::string t = trim(cur);
    if (!t.empty()) stmts.push_back(t);
    return stmts;
}

// Splits comma-separated arguments
std::vector<std::string> DSEngine::split_args(const std::string& s) {
    std::vector<std::string> args;
    std::string cur;
    bool in_str = false;
    int paren_depth = 0;

    for (size_t i = 0; i < s.length(); ++i) {
        char c = s[i];
        if (c == '\"') {
            in_str = !in_str;
            cur += c;
        } else if (c == '(' && !in_str) {
            paren_depth++;
            cur += c;
        } else if (c == ')' && !in_str) {
            if (paren_depth > 0) paren_depth--;
            cur += c;
        } else if (c == ',' && !in_str && paren_depth == 0) {
            args.push_back(trim(cur));
            cur.clear();
        } else {
            cur += c;
        }
    }
    std::string t = trim(cur);
    if (!t.empty()) args.push_back(t);
    return args;
}

// Registers a C++ native function that DreamScript scripts can call
void DSEngine::register_native_func(const std::string& name, DSNativeFunc func) {
    m_native_funcs[to_upper(name)] = func;
}

// Sets a global variable in memory
void DSEngine::set_global(const std::string& name, const DSVariant& val) {
    m_globals[to_upper(name)] = val;
}

// Looks up a global variable by name
DSVariant DSEngine::get_global(const std::string& name) const {
    std::map<std::string, DSVariant>::const_iterator it = m_globals.find(to_upper(name));
    if (it != m_globals.end()) return it->second;
    return DSVariant::empty();
}

// --- Native Built-in Function Implementations ---

static DSVariant native_len(const std::vector<DSVariant>& a) {
    return DSVariant::from_int(a.empty() ? 0 : a[0].to_str().length());
}

static DSVariant native_mid(const std::vector<DSVariant>& a) {
    if (a.size() < 2) return DSVariant::from_str("");
    std::string s = a[0].to_str();
    int64_t start = a[1].to_int();
    if (start < 1) start = 1;
    size_t idx = static_cast<size_t>(start - 1);
    if (idx >= s.length()) return DSVariant::from_str("");
    if (a.size() >= 3) {
        size_t len = static_cast<size_t>(a[2].to_int());
        return DSVariant::from_str(s.substr(idx, len));
    }
    return DSVariant::from_str(s.substr(idx));
}

static DSVariant native_left(const std::vector<DSVariant>& a) {
    if (a.size() < 2) return DSVariant::from_str("");
    std::string s = a[0].to_str();
    size_t n = static_cast<size_t>(a[1].to_int());
    return DSVariant::from_str(s.substr(0, n));
}

static DSVariant native_right(const std::vector<DSVariant>& a) {
    if (a.size() < 2) return DSVariant::from_str("");
    std::string s = a[0].to_str();
    size_t n = static_cast<size_t>(a[1].to_int());
    if (n >= s.length()) return DSVariant::from_str(s);
    return DSVariant::from_str(s.substr(s.length() - n));
}

static DSVariant native_ucase(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("");
    std::string s = a[0].to_str();
    for (size_t i = 0; i < s.length(); ++i) {
        if (s[i] >= 'a' && s[i] <= 'z') s[i] = static_cast<char>(s[i] - 32);
    }
    return DSVariant::from_str(s);
}

static DSVariant native_lcase(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("");
    std::string s = a[0].to_str();
    for (size_t i = 0; i < s.length(); ++i) {
        if (s[i] >= 'A' && s[i] <= 'Z') s[i] = static_cast<char>(s[i] + 32);
    }
    return DSVariant::from_str(s);
}

static DSVariant native_val(const std::vector<DSVariant>& a) {
    return DSVariant::from_int(a.empty() ? 0 : a[0].to_int());
}

static DSVariant native_str(const std::vector<DSVariant>& a) {
    return DSVariant::from_str(a.empty() ? "" : a[0].to_str());
}

static DSVariant native_trim(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("");
    return DSVariant::from_str(DSEngine::trim(a[0].to_str()));
}

static DSVariant native_screen_drawtext(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && a.size() >= 3) {
        int r = static_cast<int>(a[0].to_int());
        int c = static_cast<int>(a[1].to_int());
        std::string txt = a[2].to_str();
        std::string col = (a.size() >= 4) ? a[3].to_str() : "";
        int max_w = (a.size() >= 5) ? static_cast<int>(a[4].to_int()) : -1;
        g_ds_engine->get_menu_system()->draw_text(r, c, txt, col, max_w);
    }
    return DSVariant::empty();
}

static DSVariant native_screen_drawbox(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && a.size() >= 4) {
        int top = static_cast<int>(a[0].to_int());
        int left = static_cast<int>(a[1].to_int());
        int width = static_cast<int>(a[2].to_int());
        int height = static_cast<int>(a[3].to_int());
        std::string title = (a.size() >= 5) ? a[4].to_str() : "";
        std::string col = (a.size() >= 6) ? a[5].to_str() : "";
        g_ds_engine->get_menu_system()->draw_box(top, left, width, height, title, col);
    }
    return DSVariant::empty();
}

static DSVariant native_screen_clear(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && a.size() >= 2) {
        g_ds_engine->get_menu_system()->clear_buffer(static_cast<int>(a[0].to_int()), static_cast<int>(a[1].to_int()));
    }
    return DSVariant::empty();
}

static DSVariant native_screen_flush(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && a.size() >= 2) {
        g_ds_engine->get_menu_system()->flush_buffer(static_cast<int>(a[0].to_int()), static_cast<int>(a[1].to_int()));
    }
    return DSVariant::empty();
}

static DSVariant native_screen_setworldsize(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && a.size() >= 2) {
        g_ds_engine->get_menu_system()->set_world_size(static_cast<int>(a[0].to_int()), static_cast<int>(a[1].to_int()));
    }
    return DSVariant::empty();
}

static DSVariant native_screen_getworldwidth(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        return DSVariant::from_int(g_ds_engine->get_menu_system()->get_world_cols());
    }
    return DSVariant::from_int(80);
}

static DSVariant native_screen_getworldheight(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        return DSVariant::from_int(g_ds_engine->get_menu_system()->get_world_rows());
    }
    return DSVariant::from_int(24);
}

static DSVariant native_screen_getviewportx(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        return DSVariant::from_int(g_ds_engine->get_menu_system()->get_viewport_x());
    }
    return DSVariant::from_int(0);
}

static DSVariant native_screen_getviewporty(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        return DSVariant::from_int(g_ds_engine->get_menu_system()->get_viewport_y());
    }
    return DSVariant::from_int(0);
}

static DSVariant native_screen_showresolutiondialog(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        g_ds_engine->get_menu_system()->show_resolution_dialog();
    }
    return DSVariant::empty();
}

static DSVariant native_screen_showhiddentasks(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        g_ds_engine->get_menu_system()->show_hidden_tasks_dialog();
    }
    return DSVariant::empty();
}

static DSVariant native_screen_togglewindow(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && !a.empty()) {
        g_ds_engine->get_menu_system()->toggle_window_hidden(a[0].to_str());
    }
    return DSVariant::empty();
}

static DSVariant native_screen_unhideall(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        g_ds_engine->get_menu_system()->unhide_all_windows();
    }
    return DSVariant::empty();
}

static DSVariant native_menu_setstatus(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && !a.empty()) {
        g_ds_engine->get_menu_system()->set_status(a[0].to_str());
    }
    return DSVariant::empty();
}

static DSVariant native_menu_addcat(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && !a.empty()) {
        MenuCategory cat;
        cat.title = a[0].to_str();
        g_ds_engine->get_menu_system()->add_category(cat);
    }
    return DSVariant::empty();
}

static DSVariant native_menu_clear(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        g_ds_engine->get_menu_system()->clear_categories();
    }
    return DSVariant::empty();
}

static DSVariant native_menu_setsystitle(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && !a.empty()) {
        g_ds_engine->get_menu_system()->set_system_menu_title(a[0].to_str());
    }
    return DSVariant::empty();
}

static DSVariant native_menu_clearsys(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        g_ds_engine->get_menu_system()->clear_system_menu();
    }
    return DSVariant::empty();
}

static DSVariant native_menu_togglesys(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        g_ds_engine->get_menu_system()->toggle_system_menu();
    }
    return DSVariant::empty();
}

static DSVariant native_menu_closesys(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        g_ds_engine->get_menu_system()->close_system_menu();
    }
    return DSVariant::empty();
}

static DSVariant native_menu_isopen(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        return DSVariant::from_bool(g_ds_engine->get_menu_system()->is_system_menu_open());
    }
    return DSVariant::from_bool(false);
}

static DSVariant native_mouse_getx(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        return DSVariant::from_int(g_ds_engine->get_menu_system()->get_mouse_x());
    }
    return DSVariant::from_int(0);
}

static DSVariant native_mouse_gety(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        return DSVariant::from_int(g_ds_engine->get_menu_system()->get_mouse_y());
    }
    return DSVariant::from_int(0);
}

static DSVariant native_mouse_setpos(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && a.size() >= 2) {
        g_ds_engine->get_menu_system()->set_mouse_pos(static_cast<int>(a[0].to_int()), static_cast<int>(a[1].to_int()));
    }
    return DSVariant::empty();
}

static DSVariant native_mouse_move(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && a.size() >= 2) {
        g_ds_engine->get_menu_system()->move_mouse(static_cast<int>(a[0].to_int()), static_cast<int>(a[1].to_int()));
    }
    return DSVariant::empty();
}

static DSVariant native_mouse_setvisible(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && !a.empty()) {
        g_ds_engine->get_menu_system()->set_mouse_visible(a[0].is_truthy());
    }
    return DSVariant::empty();
}

static DSVariant native_mouse_isvisible(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        return DSVariant::from_bool(g_ds_engine->get_menu_system()->is_mouse_visible());
    }
    return DSVariant::from_bool(true);
}

static DSVariant native_mouse_click(const std::vector<DSVariant>& a) {
    if (g_ds_engine && g_ds_engine->get_menu_system() && a.size() >= 2) {
        g_ds_engine->get_menu_system()->handle_mouse_click(static_cast<int>(a[0].to_int()), static_cast<int>(a[1].to_int()));
    }
    return DSVariant::empty();
}

static DSVariant native_system_hostname(const std::vector<DSVariant>&) {
#ifdef _WIN32
    char buf[256];
    DWORD sz = sizeof(buf);
    if (GetComputerNameA(buf, &sz)) return DSVariant::from_str(buf);
    return DSVariant::from_str("WindowsHost");
#else
    struct utsname u;
    if (uname(&u) == 0) return DSVariant::from_str(u.nodename);
    return DSVariant::from_str("localhost");
#endif
}

static DSVariant native_system_arch(const std::vector<DSVariant>&) {
#ifdef _WIN32
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_AMD64) return DSVariant::from_str("x86_64");
    if (si.wProcessorArchitecture == PROCESSOR_ARCHITECTURE_INTEL) return DSVariant::from_str("x86");
    return DSVariant::from_str("Win32");
#else
    struct utsname u;
    if (uname(&u) == 0) return DSVariant::from_str(u.machine);
    return DSVariant::from_str("unknown");
#endif
}

static DSVariant native_system_kernelversion(const std::vector<DSVariant>&) {
#ifdef _WIN32
    return DSVariant::from_str("Windows NT (Win32 Console)");
#else
    struct utsname u;
    if (uname(&u) == 0) return DSVariant::from_str(std::string(u.sysname) + " " + u.release);
    return DSVariant::from_str("POSIX");
#endif
}

static DSVariant native_system_pid(const std::vector<DSVariant>&) {
#ifdef _WIN32
    return DSVariant::from_int(_getpid());
#else
    return DSVariant::from_int(getpid());
#endif
}

static DSVariant native_system_ppid(const std::vector<DSVariant>&) {
#ifdef _WIN32
    return DSVariant::from_int(0);
#else
    return DSVariant::from_int(getppid());
#endif
}

static DSVariant native_system_time(const std::vector<DSVariant>&) {
    std::time_t t = std::time(NULL);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return DSVariant::from_str(buf);
}

static DSVariant native_system_getenv(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("");
    const char* val = std::getenv(a[0].to_str().c_str());
    return DSVariant::from_str(val ? val : "");
}

static DSVariant native_system_exit(const std::vector<DSVariant>&) {
    if (g_ds_engine && g_ds_engine->get_menu_system()) {
        g_ds_engine->get_menu_system()->request_exit();
    }
    return DSVariant::empty();
}

static DSVariant native_file_exists(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_bool(false);
    return DSVariant::from_bool(VFS::instance().exists(a[0].to_str()));
}

static DSVariant native_file_read(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("");
    std::string out;
    if (VFS::instance().read_file(a[0].to_str(), out)) return DSVariant::from_str(out);
    return DSVariant::from_str("");
}

static DSVariant native_file_write(const std::vector<DSVariant>& a) {
    if (a.size() < 2) return DSVariant::from_bool(false);
    return DSVariant::from_bool(VFS::instance().write_file(a[0].to_str(), a[1].to_str()));
}

static DSVariant native_file_list(const std::vector<DSVariant>& a) {
    std::string path = a.empty() ? "." : a[0].to_str();
    std::vector<VFSFileInfo> files = VFS::instance().list_files(path);
    std::ostringstream ss;
    for (size_t i = 0; i < files.size(); ++i) {
        const char* type_tag = files[i].is_rom ? "[ROM] " : "[HOST]";
        if (i > 0) ss << "\n";
        ss << "  " << std::left << std::setw(7) << type_tag 
           << " " << std::left << std::setw(20) << files[i].name 
           << " (" << files[i].size << " bytes)";
    }
    return DSVariant::from_str(ss.str());
}

static DSVariant native_vfs_filecount(const std::vector<DSVariant>& a) {
    std::string path = a.empty() ? "." : a[0].to_str();
    return DSVariant::from_int(VFS::instance().list_files(path).size());
}

static DSVariant native_vfs_getfilename(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("");
    size_t idx = static_cast<size_t>(a[0].to_int());
    std::string path = (a.size() >= 2) ? a[1].to_str() : ".";
    std::vector<VFSFileInfo> files = VFS::instance().list_files(path);
    if (idx < files.size()) return DSVariant::from_str(files[idx].name);
    return DSVariant::from_str("");
}

static DSVariant native_vfs_getfilesize(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_int(0);
    size_t idx = static_cast<size_t>(a[0].to_int());
    std::string path = (a.size() >= 2) ? a[1].to_str() : ".";
    std::vector<VFSFileInfo> files = VFS::instance().list_files(path);
    if (idx < files.size()) return DSVariant::from_int(files[idx].size);
    return DSVariant::from_int(0);
}

static DSVariant native_vfs_getfiletype(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("");
    size_t idx = static_cast<size_t>(a[0].to_int());
    std::string path = (a.size() >= 2) ? a[1].to_str() : ".";
    std::vector<VFSFileInfo> files = VFS::instance().list_files(path);
    if (idx < files.size()) return DSVariant::from_str(files[idx].is_rom ? "[ROM]" : "[HOST]");
    return DSVariant::from_str("");
}

static DSVariant native_vfs_romcount(const std::vector<DSVariant>&) {
    std::vector<VFSFileInfo> files = VFS::instance().list_files(".");
    int count = 0;
    for (size_t i = 0; i < files.size(); ++i) if (files[i].is_rom) count++;
    return DSVariant::from_int(count);
}

static DSVariant native_vfs_hostcount(const std::vector<DSVariant>&) {
    std::vector<VFSFileInfo> files = VFS::instance().list_files(".");
    int count = 0;
    for (size_t i = 0; i < files.size(); ++i) if (!files[i].is_rom) count++;
    return DSVariant::from_int(count);
}

static DSVariant native_vfs_extractall(const std::vector<DSVariant>&) {
    std::vector<VFSFileInfo> files = VFS::instance().list_files(".");
    int count = 0;
    for (size_t i = 0; i < files.size(); ++i) {
        if (files[i].is_rom) {
            std::string content;
            if (VFS::instance().read_file(files[i].name, content)) {
                if (VFS::instance().write_file(files[i].name, content)) {
                    count++;
                }
            }
        }
    }
    return DSVariant::from_int(count);
}

static DSVariant native_dialog_showfilelist(const std::vector<DSVariant>& a) {
    if (!g_ds_engine || !g_ds_engine->get_menu_system()) return DSVariant::empty();
    std::string path = a.empty() ? "." : a[0].to_str();
    std::vector<VFSFileInfo> files = VFS::instance().list_files(path);
    std::vector<std::string> items;
    std::vector<std::string> actions;
    for (size_t i = 0; i < files.size(); ++i) {
        const char* tag = files[i].is_rom ? "[ROM] " : "[HOST]";
        std::ostringstream ss;
        ss << std::left << std::setw(7) << tag 
           << " " << std::left << std::setw(20) << files[i].name 
           << " (" << files[i].size << " B)";
        items.push_back(ss.str());
        actions.push_back("OPEN:" + files[i].name);
    }
    g_ds_engine->get_menu_system()->show_list_dialog("WORKSPACE FILE EXPLORER", items, actions);
    g_ds_engine->get_menu_system()->set_status("Workspace Explorer: Navigate with Up/Down, Open with Right/Enter.");
    return DSVariant::empty();
}

// Renders HTML markup into Lynx-style plain text with ANSI highlights and numbered links
static std::string render_html_to_lynx(const std::string& html) {
    std::string out;
    std::vector<std::string> links;
    size_t i = 0;
    size_t len = html.length();

    bool in_pre = false;

    while (i < len) {
        if (html[i] == '<') {
            size_t close = html.find('>', i);
            if (close == std::string::npos) {
                out += html[i++];
                continue;
            }

            std::string tag = html.substr(i + 1, close - i - 1);
            i = close + 1;

            std::string tag_u = DSEngine::to_upper(DSEngine::trim(tag));

            if (tag_u == "H1" || tag_u.rfind("H1 ", 0) == 0) {
                out += "\n\n=== ";
            } else if (tag_u == "/H1") {
                out += " ===\n";
            } else if (tag_u == "H2" || tag_u.rfind("H2 ", 0) == 0) {
                out += "\n\n--- ";
            } else if (tag_u == "/H2") {
                out += " ---\n";
            } else if (tag_u == "H3" || tag_u.rfind("H3 ", 0) == 0) {
                out += "\n\n[ ";
            } else if (tag_u == "/H3") {
                out += " ]\n";
            } else if (tag_u == "P" || tag_u.rfind("P ", 0) == 0) {
                out += "\n\n";
            } else if (tag_u == "/P") {
                out += "\n";
            } else if (tag_u == "BR" || tag_u == "BR/" || tag_u == "BR /") {
                out += "\n";
            } else if (tag_u == "HR" || tag_u == "HR/" || tag_u == "HR /") {
                out += "\n------------------------------------------------------------\n";
            } else if (tag_u == "LI" || tag_u.rfind("LI ", 0) == 0) {
                out += "\n  * ";
            } else if (tag_u == "PRE" || tag_u.rfind("PRE ", 0) == 0) {
                in_pre = true;
                out += "\n\n";
            } else if (tag_u == "/PRE") {
                in_pre = false;
                out += "\n";
            } else if (tag_u == "B" || tag_u == "STRONG") {
                out += "*";
            } else if (tag_u == "/B" || tag_u == "/STRONG") {
                out += "*";
            } else if (tag_u == "I" || tag_u == "EM") {
                out += "_";
            } else if (tag_u == "/I" || tag_u == "/EM") {
                out += "_";
            } else if (tag_u.rfind("A ", 0) == 0 || tag_u.rfind("A\t", 0) == 0) {
                size_t href_pos = tag_u.find("HREF=");
                if (href_pos != std::string::npos) {
                    size_t quote_start = href_pos + 5;
                    char qchar = 0;
                    if (quote_start < tag.length() && (tag[quote_start] == '\"' || tag[quote_start] == '\'')) {
                        qchar = tag[quote_start];
                        quote_start++;
                    }
                    size_t quote_end = (qchar != 0) ? tag.find(qchar, quote_start) : tag.find_first_of(" >", quote_start);
                    if (quote_end == std::string::npos) quote_end = tag.length();
                    std::string href = tag.substr(quote_start, quote_end - quote_start);
                    links.push_back(href);
                }
            } else if (tag_u == "/A") {
                if (!links.empty()) {
                    std::ostringstream ss;
                    ss << " [" << links.size() << "]";
                    out += ss.str();
                }
            }
        } else if (html[i] == '&') {
            if (html.compare(i, 5, "&amp;") == 0) { out += "&"; i += 5; }
            else if (html.compare(i, 4, "&lt;") == 0) { out += "<"; i += 4; }
            else if (html.compare(i, 4, "&gt;") == 0) { out += ">"; i += 4; }
            else if (html.compare(i, 6, "&quot;") == 0) { out += "\""; i += 6; }
            else if (html.compare(i, 6, "&apos;") == 0 || html.compare(i, 5, "&#39;") == 0) { out += "'"; i += (html[i+2] == '#' ? 5 : 6); }
            else if (html.compare(i, 6, "&nbsp;") == 0) { out += " "; i += 6; }
            else { out += html[i++]; }
        } else {
            if (!in_pre && (html[i] == '\r' || html[i] == '\n' || html[i] == '\t')) {
                if (!out.empty() && out[out.length() - 1] != ' ' && out[out.length() - 1] != '\n') {
                    out += " ";
                }
            } else {
                out += html[i];
            }
            i++;
        }
    }

    if (!links.empty()) {
        out += "\n\n------------------------------------------------------------\n";
        out += "References & Hyperlinks (Lynx Mode):\n";
        for (size_t l = 0; l < links.size(); ++l) {
            std::ostringstream ss;
            ss << "  [" << (l + 1) << "] " << links[l] << "\n";
            out += ss.str();
        }
    }

    return out;
}

static DSVariant native_html_render(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("");
    return DSVariant::from_str(render_html_to_lynx(a[0].to_str()));
}

static DSVariant native_html_view(const std::vector<DSVariant>& a) {
    if (!g_ds_engine || !g_ds_engine->get_menu_system() || a.empty()) return DSVariant::empty();
    std::string target = a[0].to_str();
    std::string title = (a.size() > 1) ? a[1].to_str() : "LYNX HTML VIEWER";

    std::string html_content;
    if (VFS::instance().read_file(target, html_content)) {
        // Read directly from VFS
    } else {
        html_content = target;
    }

    std::string rendered = render_html_to_lynx(html_content);
    std::vector<std::string> lines;
    std::istringstream iss(rendered);
    std::string l;
    while (std::getline(iss, l)) {
        if (!l.empty() && l[l.length() - 1] == '\r') l.erase(l.length() - 1);
        lines.push_back(l);
    }

    g_ds_engine->get_menu_system()->show_dialog(title, lines);
    g_ds_engine->get_menu_system()->set_status("Lynx Viewer: Loaded " + target + " [Space/Esc to close]");
    return DSVariant::empty();
}

// Full-Screen Interactive DreamScript Code Studio & Editor Engine
static DSVariant native_editor_edit(const std::vector<DSVariant>& a) {
    if (!g_ds_engine) return DSVariant::from_bool(false);
    std::string filename = a.empty() ? "UNNAMED.DS" : a[0].to_str();
    std::string content = "";

    if (a.size() >= 2 && !a[1].to_str().empty()) {
        content = a[1].to_str();
    } else {
        if (!VFS::instance().read_file(filename, content)) {
            content = "' ==============================================================================\n"
                      "' File:        " + filename + "\n"
                      "' Description: DreamScript User Application\n"
                      "' ==============================================================================\n\n"
                      "Sub Main()\n"
                      "    Dim msg\n"
                      "    msg = \"Hello from DreamScript Code Studio!\"\n"
                      "    Dialog.Show \"DREAMSCRIPT STUDIO\", msg\n"
                      "    Menu.SetStatus msg\n"
                      "End Sub\n";
        }
    }

    std::vector<std::string> lines;
    std::istringstream iss(content);
    std::string l;
    while (std::getline(iss, l)) {
        if (!l.empty() && l[l.length() - 1] == '\r') l.erase(l.length() - 1);
        lines.push_back(l);
    }
    if (lines.empty()) lines.push_back("");

    int cur_r = 0;
    int cur_c = 0;
    int scroll_top = 0;
    int scroll_left = 0;
    bool modified = false;
    std::string status_msg = "Ready. [F5: Run | F3: Save | ESC: Exit]";

    while (true) {
        TermSize sz = Terminal::instance().get_size();
        if (sz.cols < 40) sz.cols = 80;
        if (sz.rows < 12) sz.rows = 24;

        int view_h = sz.rows - 3;
        if (view_h < 4) view_h = 4;

        if (cur_r < scroll_top) scroll_top = cur_r;
        if (cur_r >= scroll_top + view_h) scroll_top = cur_r - view_h + 1;

        int gutter_w = 7;
        int view_w = sz.cols - gutter_w - 2;
        if (view_w < 10) view_w = 10;

        if (cur_c < scroll_left) scroll_left = cur_c;
        if (cur_c >= scroll_left + view_w) scroll_left = cur_c - view_w + 1;

        // 1. Top Header Toolbar (Row 0)
        std::ostringstream ss_top;
        ss_top << " DREAMSCRIPT STUDIO | File: [" << filename << "]" << (modified ? " *" : "  ")
               << " | ^R: Run | ^S: Save | ^N: New | ESC: Command Menu";
        std::string top_bar = ss_top.str();
        if (static_cast<int>(top_bar.length()) < sz.cols) top_bar += std::string(sz.cols - top_bar.length(), ' ');
        std::printf("\033[1;1H\033[1;30;46m%s\033[0m", top_bar.c_str());

        // 2. Render Code Canvas Rows (Rows 1 .. sz.rows - 3)
        for (int v = 0; v < view_h; ++v) {
            int line_idx = scroll_top + v;
            int screen_row = 2 + v;

            if (line_idx < static_cast<int>(lines.size())) {
                char g_buf[16];
                std::sprintf(g_buf, " %3d | ", line_idx + 1);

                std::string raw_line = lines[line_idx];
                std::string visible_text = "";
                if (scroll_left < static_cast<int>(raw_line.length())) {
                    visible_text = raw_line.substr(scroll_left, view_w);
                }

                if (static_cast<int>(visible_text.length()) < view_w) {
                    visible_text += std::string(view_w - visible_text.length(), ' ');
                }

                if (line_idx == cur_r) {
                    std::printf("\033[%d;1H\033[1;33;44m%s\033[1;37;40m%s\033[0m\033[K", screen_row, g_buf, visible_text.c_str());
                } else {
                    std::printf("\033[%d;1H\033[1;36;40m%s\033[37;40m%s\033[0m\033[K", screen_row, g_buf, visible_text.c_str());
                }
            } else {
                std::printf("\033[%d;1H\033[1;30m   ~   \033[0m\033[K", screen_row);
            }
        }

        // 3. Status Bar (Row sz.rows - 1)
        std::ostringstream ss_stat;
        ss_stat << " Line: " << (cur_r + 1) << "/" << lines.size()
                << " | Col: " << (cur_c + 1)
                << " | Total: " << lines.size() << " lines"
                << " | " << status_msg;
        std::string stat_bar = ss_stat.str();
        if (static_cast<int>(stat_bar.length()) < sz.cols) stat_bar += std::string(sz.cols - stat_bar.length(), ' ');
        std::printf("\033[%d;1H\033[1;37;44m%s\033[0m\033[K", sz.rows, stat_bar.c_str());

        // 4. Place hardware terminal cursor on current editing character
        int cursor_screen_y = 2 + (cur_r - scroll_top);
        int cursor_screen_x = 1 + gutter_w + (cur_c - scroll_left);
        std::printf("\033[?25h\033[%d;%dH", cursor_screen_y, cursor_screen_x);
        std::fflush(stdout);

        // 5. Read Key Input
        int k = Terminal::instance().read_key(500);
        if (k == -1) continue;

        status_msg = "[^R: Run | ^S: Save | ^N: New | ESC: Command Menu]";

        if (k == Terminal::KEY_ESC) {
            // Show On-Screen Command Menu (Perfect for mobile terminals & emulators without function keys)
            int menu_w = 44;
            int menu_h = 10;
            int menu_top = (sz.rows - menu_h) / 2;
            if (menu_top < 1) menu_top = 1;
            int menu_left = (sz.cols - menu_w) / 2;
            if (menu_left < 1) menu_left = 1;

            std::printf("\033[?25l");
            std::printf("\033[%d;%dH\033[1;37;44m+------------------------------------------+\033[0m", menu_top, menu_left);
            std::printf("\033[%d;%dH\033[1;37;44m|       DREAMSCRIPT STUDIO COMMANDS        |\033[0m", menu_top + 1, menu_left);
            std::printf("\033[%d;%dH\033[1;37;44m+------------------------------------------+\033[0m", menu_top + 2, menu_left);
            std::printf("\033[%d;%dH\033[1;33;44m|  [1] Run Script Now        (Ctrl+R / F5) |\033[0m", menu_top + 3, menu_left);
            std::printf("\033[%d;%dH\033[1;32;44m|  [2] Save to Disk          (Ctrl+S / F3) |\033[0m", menu_top + 4, menu_left);
            std::printf("\033[%d;%dH\033[1;36;44m|  [3] New Script Template   (Ctrl+N / F1) |\033[0m", menu_top + 5, menu_left);
            std::printf("\033[%d;%dH\033[1;37;44m|  [4] Return to Editing                   |\033[0m", menu_top + 6, menu_left);
            std::printf("\033[%d;%dH\033[1;31;44m|  [5] Exit to Desktop       (Ctrl+Q)      |\033[0m", menu_top + 7, menu_left);
            std::printf("\033[%d;%dH\033[1;37;44m+------------------------------------------+\033[0m", menu_top + 8, menu_left);
            std::printf("\033[%d;%dH\033[1;30;47m Press 1, 2, 3, 4, 5 or ESC:               \033[0m", menu_top + 9, menu_left);
            std::fflush(stdout);

            int cmd = -1;
            while (cmd == -1) {
                cmd = Terminal::instance().read_key(2000);
            }

            if (cmd == '1' || cmd == 'r' || cmd == 'R') {
                std::ostringstream ss_full;
                for (size_t i = 0; i < lines.size(); ++i) ss_full << lines[i] << "\n";
                std::printf("\033[2J\033[H");
                std::fflush(stdout);
                g_ds_engine->run_script(ss_full.str());
                status_msg = "Script execution completed. [^R: Run | ESC: Menu]";
            } else if (cmd == '2' || cmd == 's' || cmd == 'S') {
                std::ostringstream ss_full;
                for (size_t i = 0; i < lines.size(); ++i) ss_full << lines[i] << "\n";
                if (VFS::instance().write_file(filename, ss_full.str())) {
                    modified = false;
                    status_msg = "SUCCESS: Saved to [" + filename + "] on disk!";
                } else {
                    status_msg = "ERROR: Failed to save to [" + filename + "]!";
                }
            } else if (cmd == '3' || cmd == 'n' || cmd == 'N') {
                lines.clear();
                lines.push_back("' ==============================================================================");
                lines.push_back("' File:        NEW_SCRIPT.DS");
                lines.push_back("' Description: DreamScript User Application");
                lines.push_back("' ==============================================================================");
                lines.push_back("");
                lines.push_back("Sub Main()");
                lines.push_back("    Dim msg");
                lines.push_back("    msg = \"Hello from DreamScript Code Studio!\"");
                lines.push_back("    Dialog.Show \"DREAMSCRIPT STUDIO\", msg");
                lines.push_back("    Menu.SetStatus msg");
                lines.push_back("End Sub");
                filename = "NEW_SCRIPT.DS";
                cur_r = 5;
                cur_c = 4;
                modified = true;
                status_msg = "Loaded New Script Template. [^S: Save | ^R: Run]";
            } else if (cmd == '5' || cmd == 'q' || cmd == 'Q' || cmd == 17 /* Ctrl+Q */) {
                std::printf("\033[?25l\033[2J\033[H");
                std::fflush(stdout);
                break;
            } else {
                status_msg = "Returned to editor.";
            }
        } else if (k == 17 /* Ctrl+Q */) {
            std::printf("\033[?25l\033[2J\033[H");
            std::fflush(stdout);
            break;
        } else if (k == Terminal::KEY_ARROW_UP) {
            if (cur_r > 0) {
                cur_r--;
                if (cur_c > static_cast<int>(lines[cur_r].length())) cur_c = static_cast<int>(lines[cur_r].length());
            }
        } else if (k == Terminal::KEY_ARROW_DOWN) {
            if (cur_r + 1 < static_cast<int>(lines.size())) {
                cur_r++;
                if (cur_c > static_cast<int>(lines[cur_r].length())) cur_c = static_cast<int>(lines[cur_r].length());
            }
        } else if (k == Terminal::KEY_ARROW_LEFT) {
            if (cur_c > 0) cur_c--;
            else if (cur_r > 0) {
                cur_r--;
                cur_c = static_cast<int>(lines[cur_r].length());
            }
        } else if (k == Terminal::KEY_ARROW_RIGHT) {
            if (cur_c < static_cast<int>(lines[cur_r].length())) cur_c++;
            else if (cur_r + 1 < static_cast<int>(lines.size())) {
                cur_r++;
                cur_c = 0;
            }
        } else if (k == Terminal::KEY_HOME) {
            cur_c = 0;
        } else if (k == Terminal::KEY_END) {
            cur_c = static_cast<int>(lines[cur_r].length());
        } else if (k == Terminal::KEY_PAGE_UP) {
            cur_r -= view_h;
            if (cur_r < 0) cur_r = 0;
            if (cur_c > static_cast<int>(lines[cur_r].length())) cur_c = static_cast<int>(lines[cur_r].length());
        } else if (k == Terminal::KEY_PAGE_DOWN) {
            cur_r += view_h;
            if (cur_r >= static_cast<int>(lines.size())) cur_r = static_cast<int>(lines.size()) - 1;
            if (cur_c > static_cast<int>(lines[cur_r].length())) cur_c = static_cast<int>(lines[cur_r].length());
        } else if (k == Terminal::KEY_BACKSPACE) {
            if (cur_c > 0) {
                lines[cur_r].erase(cur_c - 1, 1);
                cur_c--;
                modified = true;
            } else if (cur_r > 0) {
                cur_c = static_cast<int>(lines[cur_r - 1].length());
                lines[cur_r - 1] += lines[cur_r];
                lines.erase(lines.begin() + cur_r);
                cur_r--;
                modified = true;
            }
        } else if (k == Terminal::KEY_DELETE) {
            if (cur_c < static_cast<int>(lines[cur_r].length())) {
                lines[cur_r].erase(cur_c, 1);
                modified = true;
            } else if (cur_r + 1 < static_cast<int>(lines.size())) {
                lines[cur_r] += lines[cur_r + 1];
                lines.erase(lines.begin() + cur_r + 1);
                modified = true;
            }
        } else if (k == 13 || k == 10) {
            std::string right_part = lines[cur_r].substr(cur_c);
            lines[cur_r] = lines[cur_r].substr(0, cur_c);
            lines.insert(lines.begin() + cur_r + 1, right_part);
            cur_r++;
            cur_c = 0;
            modified = true;
        } else if (k == 9) { // Tab -> 4 spaces
            lines[cur_r].insert(cur_c, "    ");
            cur_c += 4;
            modified = true;
        } else if (k == Terminal::KEY_F3 || k == 19 /* Ctrl+S */) {
            std::ostringstream ss_full;
            for (size_t i = 0; i < lines.size(); ++i) {
                ss_full << lines[i] << "\n";
            }
            if (VFS::instance().write_file(filename, ss_full.str())) {
                modified = false;
                status_msg = "SUCCESS: Saved to [" + filename + "] on disk!";
            } else {
                status_msg = "ERROR: Failed to save to [" + filename + "]!";
            }
        } else if (k == Terminal::KEY_F5 || k == 18 /* Ctrl+R */) {
            std::ostringstream ss_full;
            for (size_t i = 0; i < lines.size(); ++i) {
                ss_full << lines[i] << "\n";
            }
            status_msg = "Executing script in memory...";
            std::printf("\033[?25l\033[2J\033[H");
            std::fflush(stdout);
            g_ds_engine->run_script(ss_full.str());
            status_msg = "Script execution completed. [^R: Run | ESC: Menu]";
        } else if (k == Terminal::KEY_F1 || k == 14 /* Ctrl+N */) {
            lines.clear();
            lines.push_back("' ==============================================================================");
            lines.push_back("' File:        NEW_SCRIPT.DS");
            lines.push_back("' Description: DreamScript User Application");
            lines.push_back("' ==============================================================================");
            lines.push_back("");
            lines.push_back("Sub Main()");
            lines.push_back("    Dim msg");
            lines.push_back("    msg = \"Hello from DreamScript Code Studio!\"");
            lines.push_back("    Dialog.Show \"DREAMSCRIPT STUDIO\", msg");
            lines.push_back("    Menu.SetStatus msg");
            lines.push_back("End Sub");
            filename = "NEW_SCRIPT.DS";
            cur_r = 5;
            cur_c = 4;
            modified = true;
            status_msg = "Loaded New Script Template. [^S: Save | ^R: Run]";
        } else if (k >= 32 && k <= 126) {
            lines[cur_r].insert(cur_c, 1, static_cast<char>(k));
            cur_c++;
            modified = true;
        }
    }

    std::printf("\033[?25l");
    std::fflush(stdout);
    return DSVariant::from_bool(true);
}

static DSVariant native_script_runstring(const std::vector<DSVariant>& a) {
    if (g_ds_engine && !a.empty()) {
        return DSVariant::from_bool(g_ds_engine->run_script(a[0].to_str()));
    }
    return DSVariant::from_bool(false);
}

static DSVariant native_script_validate(const std::vector<DSVariant>& a) {
    if (a.empty()) return DSVariant::from_str("Empty script");
    std::string code = a[0].to_str();
    std::istringstream iss(code);
    std::string line;
    int sub_count = 0;
    int if_count = 0;

    while (std::getline(iss, line)) {
        std::string t = DSEngine::to_upper(DSEngine::trim(line));
        if (t.empty() || t[0] == '\'') continue;
        if (t.rfind("SUB ", 0) == 0 || t.rfind("FUNCTION ", 0) == 0) sub_count++;
        if (t == "END SUB" || t == "END FUNCTION") sub_count--;
        if (t.rfind("IF ", 0) == 0 && t.rfind(" THEN") == t.length() - 5) if_count++;
        if (t == "END IF") if_count--;
    }

    if (sub_count != 0) return DSVariant::from_str("Error: Mismatched Sub/End Sub blocks");
    if (if_count != 0) return DSVariant::from_str("Error: Mismatched If/End If blocks");
    return DSVariant::from_str("OK");
}

static DSVariant native_script_run(const std::vector<DSVariant>& a) {
    if (g_ds_engine && !a.empty()) {
        return DSVariant::from_bool(g_ds_engine->run_file(a[0].to_str()));
    }
    return DSVariant::from_bool(false);
}

void DSEngine::register_builtins() {
    register_native_func("LEN", native_len);
    register_native_func("MID", native_mid);
    register_native_func("LEFT", native_left);
    register_native_func("RIGHT", native_right);
    register_native_func("UCASE", native_ucase);
    register_native_func("LCASE", native_lcase);
    register_native_func("VAL", native_val);
    register_native_func("STR", native_str);
    register_native_func("TRIM", native_trim);

    register_native_func("SCREEN.DRAWTEXT", native_screen_drawtext);
    register_native_func("SCREEN.DRAWBOX", native_screen_drawbox);
    register_native_func("SCREEN.CLEAR", native_screen_clear);
    register_native_func("SCREEN.FLUSH", native_screen_flush);
    register_native_func("SCREEN.SETWORLDSIZE", native_screen_setworldsize);
    register_native_func("SCREEN.GETWORLDWIDTH", native_screen_getworldwidth);
    register_native_func("SCREEN.GETWORLDHEIGHT", native_screen_getworldheight);
    register_native_func("SCREEN.GETVIEWPORTX", native_screen_getviewportx);
    register_native_func("SCREEN.GETVIEWPORTY", native_screen_getviewporty);
    register_native_func("SCREEN.SHOWRESOLUTIONDIALOG", native_screen_showresolutiondialog);
    register_native_func("SCREEN.SHOWHIDDENTASKS", native_screen_showhiddentasks);
    register_native_func("SCREEN.TOGGLEWINDOW", native_screen_togglewindow);
    register_native_func("SCREEN.UNHIDEALL", native_screen_unhideall);

    register_native_func("MENU.SETSTATUS", native_menu_setstatus);
    register_native_func("MENU.ADDCATEGORY", native_menu_addcat);
    register_native_func("MENU.CLEAR", native_menu_clear);
    register_native_func("MENU.SETSYSTEMMENUTITLE", native_menu_setsystitle);
    register_native_func("MENU.CLEARSYSTEM", native_menu_clearsys);
    register_native_func("MENU.TOGGLESYSTEM", native_menu_togglesys);
    register_native_func("MENU.CLOSESYSTEM", native_menu_closesys);
    register_native_func("MENU.ISSYSTEMOPEN", native_menu_isopen);

    register_native_func("MOUSE.GETX", native_mouse_getx);
    register_native_func("MOUSE.GETY", native_mouse_gety);
    register_native_func("MOUSE.SETPOS", native_mouse_setpos);
    register_native_func("MOUSE.MOVE", native_mouse_move);
    register_native_func("MOUSE.SETVISIBLE", native_mouse_setvisible);
    register_native_func("MOUSE.ISVISIBLE", native_mouse_isvisible);
    register_native_func("MOUSE.CLICK", native_mouse_click);

    register_native_func("SYSTEM.HOSTNAME", native_system_hostname);
    register_native_func("SYSTEM.ARCH", native_system_arch);
    register_native_func("SYSTEM.KERNELVERSION", native_system_kernelversion);
    register_native_func("SYSTEM.PID", native_system_pid);
    register_native_func("SYSTEM.PPID", native_system_ppid);
    register_native_func("SYSTEM.TIME", native_system_time);
    register_native_func("SYSTEM.GETENV", native_system_getenv);
    register_native_func("SYSTEM.EXIT", native_system_exit);

    register_native_func("FILE.EXISTS", native_file_exists);
    register_native_func("FILE.READ", native_file_read);
    register_native_func("FILE.WRITE", native_file_write);
    register_native_func("FILE.LIST", native_file_list);

    register_native_func("VFS.FILECOUNT", native_vfs_filecount);
    register_native_func("VFS.GETFILENAME", native_vfs_getfilename);
    register_native_func("VFS.GETFILESIZE", native_vfs_getfilesize);
    register_native_func("VFS.GETFILETYPE", native_vfs_getfiletype);
    register_native_func("VFS.ROMCOUNT", native_vfs_romcount);
    register_native_func("VFS.HOSTCOUNT", native_vfs_hostcount);
    register_native_func("VFS.EXTRACTALL", native_vfs_extractall);

    register_native_func("DIALOG.SHOWFILELIST", native_dialog_showfilelist);
    register_native_func("HTML.RENDER", native_html_render);
    register_native_func("HTML.VIEW", native_html_view);
    register_native_func("EDITOR.EDIT", native_editor_edit);
    register_native_func("SCRIPT.RUNSTRING", native_script_runstring);
    register_native_func("SCRIPT.VALIDATE", native_script_validate);
    register_native_func("SCRIPT.RUN", native_script_run);
}

// Reads a DreamScript (.ds) file from disk/ROM and executes it
bool DSEngine::run_file(const std::string& filename) {
    std::string code;
    if (!VFS::instance().read_file(filename, code)) {
        return false;
    }
    return run_script(code);
}

// Main DreamScript parser and execution pipeline
bool DSEngine::run_script(const std::string& code) {
    std::istringstream iss(code);
    std::string line;
    std::vector<std::string> raw_lines;

    while (std::getline(iss, line)) {
        if (!line.empty() && line[line.length() - 1] == '\r') line.erase(line.length() - 1);
        raw_lines.push_back(line);
    }

    DSProc cur_proc;
    bool in_proc = false;
    bool script_defined_main = false;
    std::vector<std::string> global_stmts;

    for (size_t i = 0; i < raw_lines.size(); ++i) {
        std::string t = trim(raw_lines[i]);
        if (t.empty() || t[0] == '\'') continue;

        std::string u = to_upper(t);
        if (!in_proc) {
            if (u.rfind("SUB ", 0) == 0 || u.rfind("FUNCTION ", 0) == 0) {
                in_proc = true;
                cur_proc = DSProc();
                cur_proc.is_function = (u.rfind("FUNCTION ", 0) == 0);

                size_t space_pos = t.find(' ');
                std::string rest = trim(t.substr(space_pos + 1));
                size_t paren_open = rest.find('(');
                if (paren_open != std::string::npos) {
                    cur_proc.name = to_upper(trim(rest.substr(0, paren_open)));
                    size_t paren_close = rest.find(')', paren_open);
                    if (paren_close != std::string::npos && paren_close > paren_open + 1) {
                        std::string param_str = rest.substr(paren_open + 1, paren_close - paren_open - 1);
                        std::vector<std::string> p_list = split_args(param_str);
                        for (size_t p = 0; p < p_list.size(); ++p) cur_proc.params.push_back(to_upper(p_list[p]));
                    }
                } else {
                    cur_proc.name = to_upper(rest);
                }
                if (cur_proc.name == "MAIN") {
                    script_defined_main = true;
                }
            } else {
                global_stmts.push_back(t);
            }
        } else {
            if (u == "END SUB" || u == "END FUNCTION") {
                in_proc = false;
                m_procedures[cur_proc.name] = cur_proc;
            } else {
                cur_proc.lines.push_back(t);
            }
        }
    }

    std::map<std::string, DSVariant> locals;
    int exit_code = 0;
    for (size_t i = 0; i < global_stmts.size(); ++i) {
        std::vector<std::string> stmts = split_statements(global_stmts[i]);
        for (size_t j = 0; j < stmts.size(); ++j) {
            exec_line(stmts[j], locals, exit_code);
        }
    }

    if (script_defined_main && m_procedures.find("MAIN") != m_procedures.end()) {
        call_procedure("MAIN");
    }

    return true;
}

bool DSEngine::exec_action(const std::string& action) {
    if (action.empty()) return false;

    if (action.rfind("PROC:", 0) == 0) {
        return call_procedure(action.substr(5));
    } else if (action.rfind("OPEN:", 0) == 0) {
        std::string fn = action.substr(5);
        set_global("TARGET_FILE", DSVariant::from_str(fn));
        if (m_procedures.find("APP_CATFILE") != m_procedures.end()) {
            return call_procedure("APP_CATFILE");
        }
        return run_file(fn);
    } else if (action.rfind("RUN:", 0) == 0) {
        return run_file(action.substr(4));
    }

    std::map<std::string, DSVariant> locals;
    int exit_code = 0;
    return exec_line(action, locals, exit_code);
}

bool DSEngine::call_procedure(const std::string& proc_name, const std::vector<DSVariant>& args) {
    std::string upper_name = to_upper(proc_name);
    std::map<std::string, DSProc>::iterator it = m_procedures.find(upper_name);
    if (it == m_procedures.end()) {
        return false;
    }

    const DSProc& proc = it->second;
    std::map<std::string, DSVariant> locals;

    for (size_t i = 0; i < proc.params.size() && i < args.size(); ++i) {
        locals[proc.params[i]] = args[i];
    }

    size_t pc = 0;
    int exit_code = 0;
    return exec_block(proc.lines, pc, locals, exit_code);
}

bool DSEngine::exec_block(const std::vector<std::string>& lines, size_t& pc,
                          std::map<std::string, DSVariant>& locals, int& exit_code) {
    while (pc < lines.size()) {
        std::string raw = lines[pc];
        std::string t = trim(raw);
        pc++;

        if (t.empty() || t[0] == '\'') continue;

        std::string u = to_upper(t);

        if (u == "EXIT SUB" || u == "EXIT FUNCTION") {
            return true;
        }

        if (u.rfind("IF ", 0) == 0) {
            size_t then_pos = u.find(" THEN");
            if (then_pos != std::string::npos) {
                std::string cond_expr = trim(t.substr(3, then_pos - 3));
                std::string inline_then = trim(t.substr(then_pos + 5));

                if (!inline_then.empty()) {
                    DSVariant cond_val = eval_expression(cond_expr, locals);
                    if (cond_val.is_truthy()) {
                        std::vector<std::string> stmts = split_statements(inline_then);
                        for (size_t s = 0; s < stmts.size(); ++s) {
                            exec_line(stmts[s], locals, exit_code);
                        }
                    }
                } else {
                    struct Branch {
                        std::string cond;
                        std::vector<std::string> blines;
                    };
                    std::vector<Branch> branches;
                    Branch cur_branch;
                    cur_branch.cond = cond_expr;

                    int nested_if = 0;

                    while (pc < lines.size()) {
                        std::string bline = lines[pc++];
                        std::string bu = to_upper(trim(bline));

                        if (bu.rfind("IF ", 0) == 0 && bu.find(" THEN") == bu.length() - 5) {
                            nested_if++;
                            cur_branch.blines.push_back(bline);
                        } else if (bu == "END IF" || bu == "ENDIF") {
                            if (nested_if > 0) {
                                nested_if--;
                                cur_branch.blines.push_back(bline);
                            } else {
                                branches.push_back(cur_branch);
                                break;
                            }
                        } else if (nested_if == 0 && (bu.rfind("ELSEIF ", 0) == 0 || bu.rfind("ELSE IF ", 0) == 0)) {
                            branches.push_back(cur_branch);
                            cur_branch = Branch();
                            size_t elif_then = bu.find(" THEN");
                            if (elif_then != std::string::npos) {
                                size_t prefix_len = (bu.rfind("ELSE IF ", 0) == 0) ? 8 : 7;
                                cur_branch.cond = trim(bline.substr(prefix_len, elif_then - prefix_len));
                            }
                        } else if (nested_if == 0 && bu == "ELSE") {
                            branches.push_back(cur_branch);
                            cur_branch = Branch();
                            cur_branch.cond = ""; // unconditional else
                        } else {
                            cur_branch.blines.push_back(bline);
                        }
                    }

                    // Execute the first branch whose condition evaluates to true
                    for (size_t b = 0; b < branches.size(); ++b) {
                        bool exec_this = false;
                        if (branches[b].cond.empty()) {
                            exec_this = true;
                        } else {
                            DSVariant cval = eval_expression(branches[b].cond, locals);
                            exec_this = cval.is_truthy();
                        }

                        if (exec_this) {
                            size_t sub_pc = 0;
                            exec_block(branches[b].blines, sub_pc, locals, exit_code);
                            break;
                        }
                    }
                }
            }
            continue;
        }

        if (u.rfind("FOR ", 0) == 0) {
            size_t eq_pos = t.find('=');
            size_t to_pos = u.find(" TO ");
            if (eq_pos != std::string::npos && to_pos != std::string::npos && to_pos > eq_pos) {
                std::string var_name = to_upper(trim(t.substr(4, eq_pos - 4)));
                std::string start_expr = trim(t.substr(eq_pos + 1, to_pos - (eq_pos + 1)));
                std::string end_expr = trim(t.substr(to_pos + 4));

                int64_t start_val = eval_expression(start_expr, locals).to_int();
                int64_t end_val = eval_expression(end_expr, locals).to_int();

                std::vector<std::string> loop_body;
                int nested_for = 0;

                while (pc < lines.size()) {
                    std::string bline = lines[pc++];
                    std::string bu = to_upper(trim(bline));

                    if (bu.rfind("FOR ", 0) == 0) {
                        nested_for++;
                        loop_body.push_back(bline);
                    } else if (bu.rfind("NEXT", 0) == 0) {
                        if (nested_for > 0) {
                            nested_for--;
                            loop_body.push_back(bline);
                        } else {
                            break;
                        }
                    } else {
                        loop_body.push_back(bline);
                    }
                }

                for (int64_t v = start_val; v <= end_val; ++v) {
                    locals[var_name] = DSVariant::from_int(v);
                    size_t loop_pc = 0;
                    exec_block(loop_body, loop_pc, locals, exit_code);
                }
            }
            continue;
        }

        if (u.rfind("WHILE ", 0) == 0) {
            std::string cond_expr = trim(t.substr(6));
            std::vector<std::string> loop_body;
            int nested_while = 0;

            while (pc < lines.size()) {
                std::string bline = lines[pc++];
                std::string bu = to_upper(trim(bline));

                if (bu.rfind("WHILE ", 0) == 0) {
                    nested_while++;
                    loop_body.push_back(bline);
                } else if (bu == "WEND") {
                    if (nested_while > 0) {
                        nested_while--;
                        loop_body.push_back(bline);
                    } else {
                        break;
                    }
                } else {
                    loop_body.push_back(bline);
                }
            }

            while (eval_expression(cond_expr, locals).is_truthy()) {
                size_t loop_pc = 0;
                exec_block(loop_body, loop_pc, locals, exit_code);
            }
            continue;
        }

        std::vector<std::string> stmts = split_statements(t);
        for (size_t s = 0; s < stmts.size(); ++s) {
            exec_line(stmts[s], locals, exit_code);
        }
    }
    return true;
}

DSVariant DSEngine::eval_expression(const std::string& expr, std::map<std::string, DSVariant>& locals) {
    std::string s = trim(expr);
    if (s.empty()) return DSVariant::empty();

    if (s.length() >= 2 && s[0] == '\"') {
        bool single_str = true;
        for (size_t i = 1; i < s.length() - 1; ++i) {
            if (s[i] == '\"') {
                single_str = false;
                break;
            }
        }
        if (single_str && s[s.length() - 1] == '\"') {
            return DSVariant::from_str(s.substr(1, s.length() - 2));
        }
    }

    std::string u = to_upper(s);
    if (u == "TRUE") return DSVariant::from_bool(true);
    if (u == "FALSE") return DSVariant::from_bool(false);
    if (u == "DSCRLF" || u == "DSNEWLINE") return DSVariant::from_str("\n");
    if (u == "DSTAB") return DSVariant::from_str("\t");
    if (u == "DSLF") return DSVariant::from_str("\n");
    if (u == "DSCR") return DSVariant::from_str("\r");

    bool is_num = true;
    size_t start_idx = (s[0] == '-' || s[0] == '+') ? 1 : 0;
    if (start_idx >= s.length()) is_num = false;
    for (size_t i = start_idx; i < s.length(); ++i) {
        if (s[i] < '0' || s[i] > '9') { is_num = false; break; }
    }
    if (is_num) {
#ifdef _MSC_VER
        return DSVariant::from_int(_strtoi64(s.c_str(), NULL, 10));
#else
        char* end = NULL;
        return DSVariant::from_int(static_cast<int64_t>(std::strtoll(s.c_str(), &end, 10)));
#endif
    }

    bool in_str = false;
    int paren_depth = 0;
    for (size_t i = 0; i < s.length(); ++i) {
        char c = s[i];
        if (c == '\"') in_str = !in_str;
        else if (c == '(' && !in_str) paren_depth++;
        else if (c == ')' && !in_str) { if (paren_depth > 0) paren_depth--; }
        else if (c == '&' && !in_str && paren_depth == 0) {
            std::string lhs_s = s.substr(0, i);
            std::string rhs_s = s.substr(i + 1);
            return DSVariant::from_str(eval_expression(lhs_s, locals).to_str() + eval_expression(rhs_s, locals).to_str());
        }
    }

    in_str = false;
    paren_depth = 0;
    for (size_t i = 0; i < s.length(); ++i) {
        char c = s[i];
        if (c == '\"') in_str = !in_str;
        else if (c == '(' && !in_str) paren_depth++;
        else if (c == ')' && !in_str) { if (paren_depth > 0) paren_depth--; }
        else if (!in_str && paren_depth == 0) {
            if (c == '=' && i > 0 && s[i-1] != '<' && s[i-1] != '>' && (i + 1 == s.length() || s[i+1] != '=')) {
                DSVariant lhs = eval_expression(s.substr(0, i), locals);
                DSVariant rhs = eval_expression(s.substr(i + 1), locals);
                return DSVariant::from_bool(lhs.to_str() == rhs.to_str());
            } else if (c == '<' && i + 1 < s.length() && s[i+1] == '>') {
                DSVariant lhs = eval_expression(s.substr(0, i), locals);
                DSVariant rhs = eval_expression(s.substr(i + 2), locals);
                return DSVariant::from_bool(lhs.to_str() != rhs.to_str());
            } else if (c == '<' && (i + 1 == s.length() || s[i+1] != '>')) {
                DSVariant lhs = eval_expression(s.substr(0, i), locals);
                DSVariant rhs = eval_expression(s.substr(i + 1), locals);
                return DSVariant::from_bool(lhs.to_int() < rhs.to_int());
            } else if (c == '>' && (i + 1 == s.length() || s[i+1] != '=')) {
                DSVariant lhs = eval_expression(s.substr(0, i), locals);
                DSVariant rhs = eval_expression(s.substr(i + 1), locals);
                return DSVariant::from_bool(lhs.to_int() > rhs.to_int());
            }
        }
    }

    in_str = false;
    paren_depth = 0;
    for (int i = static_cast<int>(s.length()) - 1; i >= 0; --i) {
        char c = s[i];
        if (c == '\"') in_str = !in_str;
        else if (c == ')' && !in_str) paren_depth++;
        else if (c == '(' && !in_str) { if (paren_depth > 0) paren_depth--; }
        else if (!in_str && paren_depth == 0) {
            if (c == '+' || c == '-') {
                if (i == 0) continue;
                char prev = s[i-1];
                if (prev == '+' || prev == '-' || prev == '*' || prev == '/' || prev == '(' || prev == '=') continue;

                DSVariant lhs = eval_expression(s.substr(0, i), locals);
                DSVariant rhs = eval_expression(s.substr(i + 1), locals);
                if (c == '+') {
                    if (lhs.type == VT_STR || rhs.type == VT_STR) {
                        return DSVariant::from_str(lhs.to_str() + rhs.to_str());
                    }
                    return DSVariant::from_int(lhs.to_int() + rhs.to_int());
                }
                else return DSVariant::from_int(lhs.to_int() - rhs.to_int());
            }
        }
    }

    in_str = false;
    paren_depth = 0;
    for (int i = static_cast<int>(s.length()) - 1; i >= 0; --i) {
        char c = s[i];
        if (c == '\"') in_str = !in_str;
        else if (c == ')' && !in_str) paren_depth++;
        else if (c == '(' && !in_str) { if (paren_depth > 0) paren_depth--; }
        else if (!in_str && paren_depth == 0) {
            if (c == '*' || c == '/') {
                DSVariant lhs = eval_expression(s.substr(0, i), locals);
                DSVariant rhs = eval_expression(s.substr(i + 1), locals);
                if (c == '*') return DSVariant::from_int(lhs.to_int() * rhs.to_int());
                else {
                    int64_t denom = rhs.to_int();
                    return DSVariant::from_int(denom == 0 ? 0 : lhs.to_int() / denom);
                }
            }
        }
    }

    size_t paren_open = s.find('(');
    if (paren_open != std::string::npos && s[s.length() - 1] == ')') {
        std::string fn_name = to_upper(trim(s.substr(0, paren_open)));
        std::string param_str = s.substr(paren_open + 1, s.length() - paren_open - 2);
        std::vector<std::string> raw_args = split_args(param_str);
        std::vector<DSVariant> eval_args;
        for (size_t a = 0; a < raw_args.size(); ++a) eval_args.push_back(eval_expression(raw_args[a], locals));

        std::map<std::string, DSNativeFunc>::iterator nit = m_native_funcs.find(fn_name);
        if (nit != m_native_funcs.end()) {
            return nit->second(eval_args);
        }

        std::map<std::string, DSProc>::iterator pit = m_procedures.find(fn_name);
        if (pit != m_procedures.end()) {
            const DSProc& proc = pit->second;
            std::map<std::string, DSVariant> fn_locals;
            for (size_t p = 0; p < proc.params.size() && p < eval_args.size(); ++p) {
                fn_locals[to_upper(proc.params[p])] = eval_args[p];
            }
            size_t pc = 0;
            int exit_code = 0;
            exec_block(proc.lines, pc, fn_locals, exit_code);

            std::map<std::string, DSVariant>::iterator ret_it = fn_locals.find(fn_name);
            if (ret_it != fn_locals.end()) {
                return ret_it->second;
            }
            return DSVariant::empty();
        }
    }

    std::map<std::string, DSVariant>::iterator lit = locals.find(u);
    if (lit != locals.end()) return lit->second;

    std::map<std::string, DSVariant>::iterator git = m_globals.find(u);
    if (git != m_globals.end()) return git->second;

    std::map<std::string, DSNativeFunc>::iterator nit = m_native_funcs.find(u);
    if (nit != m_native_funcs.end()) {
        std::vector<DSVariant> empty_args;
        return nit->second(empty_args);
    }

    std::map<std::string, DSProc>::iterator pit = m_procedures.find(u);
    if (pit != m_procedures.end()) {
        const DSProc& proc = pit->second;
        std::map<std::string, DSVariant> fn_locals;
        size_t pc = 0;
        int exit_code = 0;
        exec_block(proc.lines, pc, fn_locals, exit_code);

        std::map<std::string, DSVariant>::iterator ret_it = fn_locals.find(u);
        if (ret_it != fn_locals.end()) {
            return ret_it->second;
        }
        return DSVariant::empty();
    }

    return DSVariant::empty();
}

bool DSEngine::exec_line(const std::string& line, std::map<std::string, DSVariant>& locals, int&) {
    std::string t = trim(line);
    if (t.empty() || t[0] == '\'') return true;

    std::string u = to_upper(t);

    if (u.rfind("DIM ", 0) == 0) {
        std::string var_list = t.substr(4);
        std::vector<std::string> vars = split_args(var_list);
        for (size_t i = 0; i < vars.size(); ++i) {
            locals[to_upper(vars[i])] = DSVariant::empty();
        }
        return true;
    }

    if (u.rfind("PRINT ", 0) == 0 || u == "PRINT") {
        std::string expr = (t.length() > 5) ? trim(t.substr(5)) : "";
        DSVariant val = eval_expression(expr, locals);
        std::cout << val.to_str() << "\n";
        return true;
    }

    size_t eq_pos = t.find('=');
    if (eq_pos != std::string::npos && t[0] != '\"') {
        std::string lhs = trim(t.substr(0, eq_pos));
        std::string rhs = trim(t.substr(eq_pos + 1));

        if (lhs.find(' ') == std::string::npos && lhs.find('(') == std::string::npos) {
            DSVariant val = eval_expression(rhs, locals);
            std::string ulhs = to_upper(lhs);

            if (locals.find(ulhs) != locals.end()) {
                locals[ulhs] = val;
            } else {
                m_globals[ulhs] = val;
            }
            return true;
        }
    }

    size_t space_pos = t.find(' ');
    std::string cmd = to_upper(space_pos != std::string::npos ? t.substr(0, space_pos) : t);
    std::string arg_str = (space_pos != std::string::npos) ? trim(t.substr(space_pos + 1)) : "";

    std::map<std::string, DSNativeFunc>::iterator nit = m_native_funcs.find(cmd);
    if (nit != m_native_funcs.end()) {
        std::vector<std::string> raw_args = split_args(arg_str);
        std::vector<DSVariant> eval_args;
        for (size_t a = 0; a < raw_args.size(); ++a) eval_args.push_back(eval_expression(raw_args[a], locals));
        nit->second(eval_args);
        return true;
    }

    if (cmd == "MENU.ADDITEM") {
        std::vector<std::string> args = split_args(arg_str);
        if (args.size() >= 3 && m_menu_system) {
            std::string label = eval_expression(args[0], locals).to_str();
            std::string desc = eval_expression(args[1], locals).to_str();
            std::string cb_name = eval_expression(args[2], locals).to_str();
            m_menu_system->add_item_to_current_category(label, desc, cb_name);
        }
        return true;
    } else if (cmd == "MENU.ADDSYSTEMITEM") {
        std::vector<std::string> args = split_args(arg_str);
        if (args.size() >= 3 && m_menu_system) {
            std::string label = eval_expression(args[0], locals).to_str();
            std::string desc = eval_expression(args[1], locals).to_str();
            std::string cb_name = eval_expression(args[2], locals).to_str();
            m_menu_system->add_system_menu_item(label, desc, cb_name);
        }
        return true;
    } else if (cmd == "DIALOG.SHOWLIST") {
        std::vector<std::string> args = split_args(arg_str);
        if (args.size() >= 3 && m_menu_system) {
            std::string title = eval_expression(args[0], locals).to_str();
            std::string items_raw = eval_expression(args[1], locals).to_str();
            std::string acts_raw = eval_expression(args[2], locals).to_str();
            std::vector<std::string> items;
            std::vector<std::string> acts;
            std::istringstream iss1(items_raw);
            std::string l;
            while (std::getline(iss1, l)) {
                if (!l.empty() && l[l.length() - 1] == '\r') l.erase(l.length() - 1);
                items.push_back(l);
            }
            std::istringstream iss2(acts_raw);
            while (std::getline(iss2, l)) {
                if (!l.empty() && l[l.length() - 1] == '\r') l.erase(l.length() - 1);
                acts.push_back(l);
            }
            m_menu_system->show_list_dialog(title, items, acts);
        }
        return true;
    } else if (cmd == "MENU.SHOWDIALOG" || cmd == "DIALOG.SHOW") {
        std::vector<std::string> args = split_args(arg_str);
        if (args.size() >= 2 && m_menu_system) {
            std::string title = eval_expression(args[0], locals).to_str();
            std::string text = eval_expression(args[1], locals).to_str();
            std::vector<std::string> lines;
            std::istringstream iss(text);
            std::string l;
            while (std::getline(iss, l)) {
                if (!l.empty() && l[l.length() - 1] == '\r') l.erase(l.length() - 1);
                lines.push_back(l);
            }
            m_menu_system->show_dialog(title, lines);
        }
        return true;
    }

    if (m_procedures.find(cmd) != m_procedures.end()) {
        std::vector<std::string> raw_args = split_args(arg_str);
        std::vector<DSVariant> eval_args;
        for (size_t a = 0; a < raw_args.size(); ++a) eval_args.push_back(eval_expression(raw_args[a], locals));
        return call_procedure(cmd, eval_args);
    }

    return false;
}

} // namespace trooperos
