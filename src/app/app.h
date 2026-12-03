// The application: tabs, the start page, the chrome of proposal 3 and the
// commands. One instance, driven by main.cpp's event loop.
#pragma once

#include "annoter_engine.h"
#include "app/document.h"
#include "core/settings.h"

#include <SDL3/SDL.h>

#include <memory>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace annoter {

class Bench;

enum class Tool { Select, Pan, Text, Arrow, Shape, Gdt, Dimension };

class App {
public:
    App(SDL_Window *window, SDL_Renderer *renderer, ann_engine *engine);
    ~App();

    void load_settings();
    void save_settings();

    // Opens PDFs in new tabs (or switches to a tab that has it already).
    void open_paths(const std::vector<std::string> &paths);
    // From any thread (file dialog callback): queued for the UI thread.
    void queue_open(const std::vector<std::string> &paths);

    void handle_event(const SDL_Event &e);
    // Builds the frame (ImGui). Returns true while something needs more
    // frames soon (engine work, a benchmark).
    bool frame();
    bool quit_requested() const { return quit_; }
    void request_quit() { quit_ = true; }

    void set_display(float ui_scale, float density);
    void set_bench(Bench *b) { bench_ = b; }

    // For the benchmark.
    Document *active_doc() { return active_ >= 0 && !new_tab_ ? tabs_[active_].get() : nullptr; }
    const Viewport &canvas() const { return canvas_; }

private:
    // commands
    void cmd_open_dialog();
    void cmd_new_tab();
    void cmd_close_tab(int index);
    void cmd_select_tab(int index);
    void cmd_toggle_theme();
    void cmd_page(int delta);
    void cmd_overview(bool on);

    void shortcuts();
    void poll_documents(bool &busy);
    void update_recent_from(Document &d);
    SDL_Texture *recent_thumb(const std::string &path);
    void update_title();

    // UI parts (ui_chrome.cpp, ui_start.cpp, ui_canvas.cpp)
    void ui_top_bar(ImVec2 a, ImVec2 b);
    void ui_main_menu();
    void ui_tool_rail(ImVec2 a, ImVec2 b);
    void ui_start(ImVec2 a, ImVec2 b);
    void ui_canvas(ImVec2 a, ImVec2 b);
    void ui_pill(Document &d);
    void ui_minimap(Document &d);
    void ui_overview(Document &d, ImVec2 a, ImVec2 b);

    SDL_Window *window_;
    SDL_Renderer *renderer_;
    ann_engine *engine_;
    Settings settings_;
    std::vector<std::unique_ptr<Document>> tabs_;
    std::vector<char> overview_;     // per tab: the all-folios view is open
    int active_ = -1;
    bool new_tab_ = true;            // the start page ("New tab") is shown
    Tool tool_ = Tool::Select;
    bool menu_open_ = false;
    bool quit_ = false;
    bool panning_ = false;
    Viewport canvas_;
    float ui_scale_ = 1, density_ = 1;
    std::unordered_map<std::string, SDL_Texture *> recent_thumbs_;   // null: none on disk
    std::mutex queue_mu_;
    std::vector<std::string> queued_;
    Bench *bench_ = nullptr;
    std::string title_;
};

}  // namespace annoter
