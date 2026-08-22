// [TROOPEROS_METADATA_START]
// FILE: ds_engine.hpp
// INCLUDES: string, vector, map, stdint.h, vfs.hpp, terminal.hpp
// CLASSES_DECLARED: MenuSystem, DSEngine
// EXPORTED_SYMBOLS: to_str, is_truthy, init, run_script, run_file, call_procedure, exec_action, set_global, register_native_func, trim, to_upper, request_script_exit, clear_script_exit, is_script_exit_requested, register_builtins, exec_line, exec_block
// OUTBOUND_CALLS: None
// [TROOPEROS_METADATA_END]

#ifndef DS_ENGINE_HPP
#define DS_ENGINE_HPP

/* ==============================================================================
 * File:        ds_engine.hpp
 * Description: DreamScript (DS) Interpreter Engine Header
 * ============================================================================== */

#include <string>
#include <vector>
#include <map>

#ifdef _MSC_VER
typedef __int64 int64_t;
typedef unsigned __int64 uint64_t;
#else
#include <stdint.h>
#endif

#include "vfs.hpp"
#include "terminal.hpp"

namespace trooperos {

// Simple C++ native function pointer callback type (no complex templates!)
struct DSVariant;
typedef DSVariant (*DSNativeFunc)(const std::vector<DSVariant>& args);

// What type of value is currently stored inside a DSVariant variable?
enum DSType {
    VT_EMPTY,  // Variable exists, but hasn't been given a value yet
    VT_NULL,   // Explicitly null / blank
    VT_INT,    // A whole number (integer like 42 or -10)
    VT_STR,    // A string of text (like "Hello World!")
    VT_BOOL,   // A Boolean (True or False)
    VT_OBJ,    // A reference to an object
    VT_ARRAY   // A list/array of multiple values
};

// A "DSVariant" can morph to hold integers, strings, booleans, or lists seamlessly
struct DSVariant {
    DSType type;
    int64_t i_val;
    std::string s_val;
    bool b_val;
    std::vector<DSVariant> a_val;

    DSVariant() : type(VT_EMPTY), i_val(0), s_val(""), b_val(false) {}

    // Helper constructors for quick creation
    static DSVariant empty() { return DSVariant(); }
    static DSVariant from_int(int64_t v) { DSVariant res; res.type = VT_INT; res.i_val = v; return res; }
    static DSVariant from_str(const std::string& v) { DSVariant res; res.type = VT_STR; res.s_val = v; return res; }
    static DSVariant from_bool(bool v) { DSVariant res; res.type = VT_BOOL; res.b_val = v; return res; }

    // Automatic type-conversion helpers
    int64_t to_int() const;
    std::string to_str() const;
    bool is_truthy() const;
};

// Represents a named procedure (Sub or Function) in DreamScript
struct DSProc {
    std::string name;                   // Procedure name (e.g., "MAIN" or "APPCATFILE")
    bool is_function;                   // True if Function (returns value), False if Sub
    std::vector<std::string> params;    // List of argument variable names
    std::vector<std::string> lines;     // The lines of DreamScript code inside this procedure

    DSProc() : is_function(false) {}
};

class MenuSystem; // Forward declaration so we can reference MenuSystem without circular includes

class DSEngine {
public:
    // Singleton pattern: creates a single interpreter engine for the operating system
    static DSEngine& instance() {
        static DSEngine inst;
        return inst;
    }

    // Connects the interpreter to the active menu system
    void init(MenuSystem* menu_system);
    MenuSystem* get_menu_system() const { return m_menu_system; }

    // Reads and executes a block of DreamScript code from a string
    bool run_script(const std::string& code);

    // Reads a .ds script file from the Dual-Layer VFS and runs it
    bool run_file(const std::string& filename);

    // Calls a specific Sub or Function by name
    bool call_procedure(const std::string& proc_name, const std::vector<DSVariant>& args = std::vector<DSVariant>());

    // Executes an action string (e.g. "PROC:App_BrowseFiles", "OPEN:HELLO.DS", or "SCRIPT.RUN")
    bool exec_action(const std::string& action);

    // Calculates math, string, or boolean expressions (e.g., "4 * 10 + 2" or "A & B")
    DSVariant eval_expression(const std::string& expr, std::map<std::string, DSVariant>& locals);

    // Sets a global variable accessible across all scripts
    void set_global(const std::string& name, const DSVariant& val);
    DSVariant get_global(const std::string& name) const;

    // Registers a C++ native function that DreamScript scripts can call (like Menu.SetStatus)
    void register_native_func(const std::string& name, DSNativeFunc func);

    // String manipulation tools for parsing
    static std::string trim(const std::string& s);
    static std::string to_upper(const std::string& s);
    static std::vector<std::string> split_statements(const std::string& line);
    static std::vector<std::string> split_args(const std::string& s);

private:
    DSEngine();

    // Built-in parser and execution helpers
    void register_builtins();
    bool exec_line(const std::string& line, std::map<std::string, DSVariant>& locals, int& exit_code);
    bool exec_block(const std::vector<std::string>& lines, size_t& pc, std::map<std::string, DSVariant>& locals, int& exit_code);

    MenuSystem* m_menu_system;
    std::map<std::string, DSVariant> m_globals;
    std::map<std::string, DSProc> m_procedures;
    std::map<std::string, DSNativeFunc> m_native_funcs;
};

} // namespace trooperos

#endif // DS_ENGINE_HPP
