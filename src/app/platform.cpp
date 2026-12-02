#include "app/platform.h"

#include <SDL3/SDL.h>

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <psapi.h>
#else
#include <sys/resource.h>
#endif

namespace annoter {

const std::string &pref_dir()
{
    static std::string dir;
    if (dir.empty()) {
        char *p = SDL_GetPrefPath(nullptr, "Annoter");
        if (p) {
            dir = p;
            SDL_free(p);
        }
    }
    return dir;
}

std::string absolute_path(const std::string &path)
{
    if (path.empty()) return path;
    const bool abs = path[0] == '/' || path[0] == '\\' || (path.size() > 1 && path[1] == ':');
    if (abs) return path;
    char *cwd = SDL_GetCurrentDirectory();   // with a trailing separator
    if (!cwd) return path;
    std::string out = cwd;
    SDL_free(cwd);
    std::string rest = path;
    if (rest.rfind("./", 0) == 0 || rest.rfind(".\\", 0) == 0) rest = rest.substr(2);
    return out + rest;
}

bool read_text_file(const std::string &path, std::string &out)
{
    size_t size = 0;
    void *data = SDL_LoadFile(path.c_str(), &size);
    if (!data) return false;
    out.assign((const char *)data, size);
    SDL_free(data);
    return true;
}

bool write_file_atomic(const std::string &path, const void *data, size_t size)
{
    const std::string tmp = path + ".tmp";
    if (!SDL_SaveFile(tmp.c_str(), data, size)) return false;
    if (!SDL_RenamePath(tmp.c_str(), path.c_str())) {
        SDL_RemovePath(tmp.c_str());
        return false;
    }
    return true;
}

bool file_exists(const std::string &path)
{
    SDL_PathInfo info;
    return SDL_GetPathInfo(path.c_str(), &info) && info.type == SDL_PATHTYPE_FILE;
}

long long now_seconds()
{
    SDL_Time t = 0;
    SDL_GetCurrentTime(&t);
    return (long long)(t / SDL_NS_PER_SECOND);
}

double now_ms()
{
    return (double)SDL_GetTicksNS() / 1e6;
}

void show_error(const char *title, const std::string &message)
{
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, title, message.c_str(), SDL_GetKeyboardFocus());
}

namespace {

// FNV-1a of the path: name of the thumbnail file.
std::string thumb_path(const std::string &pdf_path)
{
    unsigned long long h = 1469598103934665603ULL;
    for (unsigned char c : pdf_path) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    char name[40];
    snprintf(name, sizeof name, "thumb-%016llx.bin", h);
    return pref_dir() + name;
}

}  // namespace

// Format: "ATH1", width, height (int32 little endian), then the pixels.
bool save_recent_thumb(const std::string &pdf_path, const SmallImage &img)
{
    if (pref_dir().empty() || img.w <= 0 || img.h <= 0) return false;
    std::vector<unsigned char> buf(12 + img.bgra.size());
    std::memcpy(buf.data(), "ATH1", 4);
    for (int k = 0; k < 4; ++k) {
        buf[4 + k] = (unsigned char)((img.w >> (8 * k)) & 255);
        buf[8 + k] = (unsigned char)((img.h >> (8 * k)) & 255);
    }
    std::memcpy(buf.data() + 12, img.bgra.data(), img.bgra.size());
    return write_file_atomic(thumb_path(pdf_path), buf.data(), buf.size());
}

bool load_recent_thumb(const std::string &pdf_path, SmallImage &img)
{
    std::string data;
    if (pref_dir().empty() || !read_text_file(thumb_path(pdf_path), data) || data.size() < 12 ||
        std::memcmp(data.data(), "ATH1", 4) != 0)
        return false;
    auto u32 = [&](size_t o) {
        unsigned v = 0;
        for (int k = 0; k < 4; ++k) v |= (unsigned)(unsigned char)data[o + k] << (8 * k);
        return (int)v;
    };
    const int w = u32(4), h = u32(8);
    if (w <= 0 || h <= 0 || w > 4096 || h > 4096 || data.size() != 12 + (size_t)w * h * 4) return false;
    img.w = w;
    img.h = h;
    img.bgra.assign(data.begin() + 12, data.end());
    return true;
}

unsigned long long peak_memory_bytes()
{
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS pmc;
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc)) return pmc.PeakWorkingSetSize;
    return 0;
#else
    struct rusage ru;
    if (getrusage(RUSAGE_SELF, &ru) != 0) return 0;
#if defined(__APPLE__)
    return (unsigned long long)ru.ru_maxrss;          // bytes on macOS
#else
    return (unsigned long long)ru.ru_maxrss * 1024;   // kilobytes on Linux
#endif
#endif
}

}  // namespace annoter
