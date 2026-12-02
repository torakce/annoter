// The small platform layer: everything that touches files, the clock,
// message boxes and the user's config folder goes through SDL here, so
// the rest of the app has no OS-specific code.
#pragma once

#include <string>
#include <vector>

namespace annoter {

// The user's config folder (SDL_GetPrefPath), with a trailing separator.
const std::string &pref_dir();

// `path` made absolute against the current directory (command-line
// arguments may be relative); recent files keep absolute paths.
std::string absolute_path(const std::string &path);

bool read_text_file(const std::string &path, std::string &out);
// Writes a temporary file in the same folder, then replaces `path`.
bool write_file_atomic(const std::string &path, const void *data, size_t size);
bool file_exists(const std::string &path);
long long now_seconds();          // UTC, seconds since 1970
double now_ms();                  // monotonic

void show_error(const char *title, const std::string &message);

// Small BGRA thumbnail of a recent file, kept in the config folder.
struct SmallImage {
    int w = 0, h = 0;
    std::vector<unsigned char> bgra;   // w * h * 4, opaque
};
bool save_recent_thumb(const std::string &pdf_path, const SmallImage &img);
bool load_recent_thumb(const std::string &pdf_path, SmallImage &img);

// Peak memory of the process (bytes), 0 when unknown.
unsigned long long peak_memory_bytes();

}  // namespace annoter
