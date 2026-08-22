// [TROOPEROS_METADATA_START]
// FILE: vfs.hpp
// INCLUDES: string, vector, map, fstream, sstream, sys/stat.h, windows.h, direct.h, io.h, dirent.h, unistd.h
// CLASSES_DECLARED: IVFSStorage, VFS
// EXPORTED_SYMBOLS: exists, read_file, write_file, is_rom_file, register_rom_files
// OUTBOUND_CALLS: init() [ds_engine.hpp]; to_upper() [ds_engine.hpp]
// [TROOPEROS_METADATA_END]

#ifndef VFS_HPP
#define VFS_HPP

/* ==============================================================================
 * File:        vfs.hpp
 * Description: Dual-Layer Virtual File System (Kernel ROM-FS + Host Disk Files)
 * ============================================================================== */

#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <sstream>
#include <sys/stat.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <direct.h>
#include <io.h>
#else
#include <dirent.h>
#include <unistd.h>
#endif

namespace trooperos {

// Information about a single file in the VFS
struct VFSFileInfo {
    std::string name;          // File name (e.g., "OS.DS")
    size_t size;               // Size of file in bytes
    bool is_rom;               // Is this baked into the kernel binary?
    bool is_directory;         // Is this a folder or a regular file?

    VFSFileInfo() : size(0), is_rom(false), is_directory(false) {}
};

// Abstract base interface for storage systems (simple, classic C++ OOP)
class IVFSStorage {
public:
    virtual ~IVFSStorage() {}
    virtual bool exists(const std::string& filename) const = 0;
    virtual bool read_file(const std::string& filename, std::string& out_content) const = 0;
    virtual bool write_file(const std::string& filename, const std::string& content) = 0;
    virtual std::vector<VFSFileInfo> list_files(const std::string& dir_path = ".") const = 0;
};

class VFS : public IVFSStorage {
public:
    // Singleton pattern: provides one unified file system manager
    static VFS& instance() {
        static VFS inst;
        return inst;
    }

    // Registers the built-in operating system scripts into memory
    void init() {
        register_rom_files();
    }

    // Checks whether a file exists either on your real hard drive or in the built-in ROM
    bool exists(const std::string& filename) const {
        // 1. Check local host filesystem first (real hard drive)
        struct stat st;
        if (stat(filename.c_str(), &st) == 0 && (st.st_mode & S_IFREG)) {
            return true;
        }

        // 2. Fall back to embedded ROM-FS (built-in kernel files)
        std::string upper = to_upper(filename);
        return m_rom_files.find(upper) != m_rom_files.end();
    }

    // Reads the text/code from a file (checking real disk first, then built-in ROM)
    bool read_file(const std::string& filename, std::string& out_content) const {
        // 1. Check local host filesystem
        std::ifstream ifs(filename.c_str(), std::ios::binary);
        if (ifs.is_open()) {
            std::ostringstream ss;
            ss << ifs.rdbuf();
            out_content = ss.str();
            return true;
        }

        // 2. Check embedded ROM-FS
        std::string upper = to_upper(filename);
        std::map<std::string, std::string>::const_iterator it = m_rom_files.find(upper);
        if (it != m_rom_files.end()) {
            out_content = it->second;
            return true;
        }

        return false; // File not found anywhere
    }

    // Writes data to a file on your computer's real hard drive
    bool write_file(const std::string& filename, const std::string& content) {
        std::ofstream ofs(filename.c_str(), std::ios::binary | std::ios::trunc);
        if (!ofs.is_open()) {
            return false;
        }
        ofs << content;
        return ofs.good();
    }

    // Lists all files in the current directory, combining ROM files and real disk files
    std::vector<VFSFileInfo> list_files(const std::string& dir_path = ".") const {
        std::map<std::string, VFSFileInfo> merged;

        // 1. Add all built-in ROM system files
        for (std::map<std::string, std::string>::const_iterator it = m_rom_files.begin(); it != m_rom_files.end(); ++it) {
            VFSFileInfo info;
            info.name = it->first;
            info.size = it->second.length();
            info.is_rom = true;
            info.is_directory = false;
            merged[it->first] = info;
        }

        // 2. Add real files from the host workspace folder
#ifdef _WIN32
        std::string pattern = dir_path + "\\*";
        WIN32_FIND_DATAA fd;
        HANDLE hFind = FindFirstFileA(pattern.c_str(), &fd);
        if (hFind != INVALID_HANDLE_VALUE) {
            do {
                std::string fname = fd.cFileName;
                if (fname == "." || fname == "..") continue;
                VFSFileInfo info;
                info.name = fname;
                ULARGE_INTEGER uli;
                uli.LowPart = fd.nFileSizeLow;
                uli.HighPart = fd.nFileSizeHigh;
                info.size = static_cast<size_t>(uli.QuadPart);
                info.is_rom = false;
                info.is_directory = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                merged[to_upper(fname)] = info;
            } while (FindNextFileA(hFind, &fd));
            FindClose(hFind);
        }
#else
        DIR* dir = opendir(dir_path.c_str());
        if (dir) {
            struct dirent* ent;
            while ((ent = readdir(dir)) != nullptr) {
                std::string fname = ent->d_name;
                if (fname == "." || fname == "..") continue;

                std::string full_path = dir_path + "/" + fname;
                struct stat st;
                if (stat(full_path.c_str(), &st) == 0) {
                    VFSFileInfo info;
                    info.name = fname;
                    info.size = static_cast<size_t>(st.st_size);
                    info.is_rom = false;
                    info.is_directory = (st.st_mode & S_IFDIR) != 0;
                    merged[to_upper(fname)] = info;
                }
            }
            closedir(dir);
        }
#endif

        std::vector<VFSFileInfo> result;
        result.reserve(merged.size());
        for (std::map<std::string, VFSFileInfo>::const_iterator it = merged.begin(); it != merged.end(); ++it) {
            result.push_back(it->second);
        }
        return result;
    }

    // Checks if a specific filename is one of the built-in ROM files
    bool is_rom_file(const std::string& filename) const {
        std::string upper = to_upper(filename);
        return m_rom_files.find(upper) != m_rom_files.end();
    }

private:
    VFS() {
        init();
    }

    // Helper to turn filenames into uppercase so "os.ds" and "OS.DS" match
    static std::string to_upper(const std::string& s) {
        std::string res = s;
        for (size_t i = 0; i < res.length(); ++i) {
            char c = res[i];
            if (c >= 'a' && c <= 'z') res[i] = static_cast<char>(c - ('a' - 'A'));
        }
        return res;
    }

    // Loads baked-in core operating system DreamScript payloads into ROM
    void register_rom_files();

    std::map<std::string, std::string> m_rom_files;
};

} // namespace trooperos

#endif // VFS_HPP
