#include "app/app.h"

#include "app/bench.h"
#include "app/platform.h"
#include "app/theme.h"
#include "app/widgets.h"
#include "core/text.h"

#include <imgui.h>

#include <algorithm>
#include <cctype>
#include <cmath>

namespace annoter {

namespace {

bool is_pdf(const std::string &path)
{
    if (path.size() < 4) return false;
    std::string ext = path.substr(path.size() - 4);
    for (char &c : ext) c = (char)std::tolower((unsigned char)c);
    return ext == ".pdf";
}

void SDLCALL file_dialog_done(void *userdata, const char *const *files, int filter)
{
    (void)filter;
    if (!files) return;   // error; cancel gives an empty list
    std::vector<std::string> paths;
    for (; *files; ++files) paths.emplace_back(*files);
    if (!paths.empty()) static_cast<App *>(userdata)->queue_open(paths);
}

}  // namespace

App::App(SDL_Window *window, SDL_Renderer *renderer, ann_engine *engine)
    : window_(window), renderer_(renderer), engine_(engine)
{
}

App::~App()
{
    tabs_.clear();
    for (auto &kv : recent_thumbs_)
        if (kv.second) SDL_DestroyTexture(kv.second);
}

void App::load_settings()
{
    std::string text;
    if (!pref_dir().empty() && read_text_file(pref_dir() + "settings.txt", text)) settings_ = Settings::parse(text);
    set_theme_dark(settings_.dark);
    if (settings_.window_w > 0 && settings_.window_h > 0) {
        SDL_SetWindowSize(window_, settings_.window_w, settings_.window_h);
        SDL_SetWindowPosition(window_, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        if (settings_.maximized) SDL_MaximizeWindow(window_);
    }
}

void App::save_settings()
{
    settings_.dark = theme_dark();
    const SDL_WindowFlags f = SDL_GetWindowFlags(window_);
    settings_.maximized = (f & SDL_WINDOW_MAXIMIZED) != 0;
    if (!settings_.maximized && !(f & SDL_WINDOW_MINIMIZED)) {
        int w = 0, h = 0;
        if (SDL_GetWindowSize(window_, &w, &h) && w > 0 && h > 0) {
            settings_.window_w = w;
            settings_.window_h = h;
        }
    }
    if (pref_dir().empty()) return;
    const std::string s = settings_.serialize();
    write_file_atomic(pref_dir() + "settings.txt", s.data(), s.size());
}

void App::set_display(float ui_scale, float density)
{
    ui_scale_ = ui_scale;
    density_ = density;
}

void App::queue_open(const std::vector<std::string> &paths)
{
    {
        std::lock_guard<std::mutex> lock(queue_mu_);
        queued_.insert(queued_.end(), paths.begin(), paths.end());
    }
    SDL_Event e{};
    e.type = SDL_EVENT_USER;
    SDL_PushEvent(&e);   // wakes the event loop
}

void App::open_paths(const std::vector<std::string> &paths)
{
    bool changed = false;
    for (const std::string &arg : paths) {
        const std::string p = absolute_path(arg);
        auto same = std::find_if(tabs_.begin(), tabs_.end(), [&](const auto &t) { return t->path() == p; });
        if (same != tabs_.end()) {
            cmd_select_tab((int)(same - tabs_.begin()));
            continue;
        }
        int status = ANN_OK;
        Document *d = Document::open(engine_, renderer_, p, &status);
        if (!d) {
            const std::string name = file_name(p);
            if (status == ANN_ERR_PASSWORD)
                show_error("Annoter", name + " is protected by a password. Annoter cannot open it yet.");
            else if (!file_exists(p))
                show_error("Annoter", name + " was not found.\n\n" + p);
            else
                show_error("Annoter", name + " could not be opened: it is damaged or is not a PDF.");
            if (!file_exists(p)) settings_.forget_recent(p);
            changed = true;
            continue;
        }
        tabs_.emplace_back(d);
        overview_.push_back(0);
        cmd_select_tab((int)tabs_.size() - 1);
        settings_.touch_recent(p, d->pages(), -1, now_seconds());
        changed = true;
    }
    if (changed) save_settings();
}

void App::cmd_open_dialog()
{
    static const SDL_DialogFileFilter filters[] = {{"PDF drawings", "pdf"}};
    std::string where;
    if (!settings_.recent.empty()) where = folder_of(settings_.recent.front().path);
    SDL_ShowOpenFileDialog(file_dialog_done, this, window_, filters, 1, where.empty() ? nullptr : where.c_str(), true);
}

void App::cmd_new_tab()
{
    new_tab_ = true;
    menu_open_ = false;
    update_title();
}

void App::cmd_select_tab(int index)
{
    if (index < 0 || index >= (int)tabs_.size()) return;
    active_ = index;
    new_tab_ = false;
    tabs_[index]->activate();
    update_title();
}

void App::cmd_close_tab(int index)
{
    if (index < 0 || index >= (int)tabs_.size()) {
        // the start page: closing it shows the last tab, if any
        if (new_tab_ && !tabs_.empty()) cmd_select_tab(active_ >= 0 ? active_ : (int)tabs_.size() - 1);
        return;
    }
    update_recent_from(*tabs_[index]);
    tabs_.erase(tabs_.begin() + index);
    overview_.erase(overview_.begin() + index);
    if (tabs_.empty()) {
        active_ = -1;
        new_tab_ = true;
    } else {
        if (active_ > index || active_ >= (int)tabs_.size()) --active_;
        active_ = std::clamp(active_, 0, (int)tabs_.size() - 1);
        if (!new_tab_) tabs_[active_]->activate();
    }
    update_title();
}

void App::cmd_toggle_theme()
{
    set_theme_dark(!theme_dark());
    apply_imgui_style(ui_scale_);
    save_settings();
}

void App::cmd_page(int delta)
{
    Document *d = active_doc();
    if (!d) return;
    const int p = std::clamp(d->page() + delta, 0, d->pages() - 1);
    if (p != d->page()) d->go_to_page(p, canvas_);
}

void App::cmd_overview(bool on)
{
    if (!active_doc()) return;
    overview_[active_] = on ? 1 : 0;
}

void App::update_title()
{
    std::string t = "Annoter";
    if (Document *d = active_doc()) t = d->name() + " - Annoter";
    if (t != title_) {
        title_ = t;
        SDL_SetWindowTitle(window_, t.c_str());
    }
}

void App::update_recent_from(Document &d)
{
    const int annots = d.total_annots();
    for (RecentFile &r : settings_.recent)
        if (r.path == d.path()) {
            if (r.pages != d.pages() || (annots >= 0 && r.annots != annots)) {
                r.pages = d.pages();
                if (annots >= 0) r.annots = annots;
                save_settings();
            }
            return;
        }
}

SDL_Texture *App::recent_thumb(const std::string &path)
{
    auto it = recent_thumbs_.find(path);
    if (it != recent_thumbs_.end()) return it->second;
    SDL_Texture *tex = nullptr;
    SmallImage img;
    if (load_recent_thumb(path, img)) {
        tex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, img.w, img.h);
        if (tex) SDL_UpdateTexture(tex, nullptr, img.bgra.data(), img.w * 4);
    }
    recent_thumbs_[path] = tex;
    return tex;
}

void App::poll_documents(bool &busy)
{
    for (size_t i = 0; i < tabs_.size(); ++i) {
        Document &d = *tabs_[i];
        const bool active = (int)i == active_ && !new_tab_;
        // the engine works for the active document only; the others keep
        // what they have
        if (!active) continue;
        const double t0 = now_ms();
        if (d.poll(8.0)) busy = true;
        if (bench_) bench_->poll_time(now_ms() - t0);
        SmallImage img;
        if (d.take_first_thumb(img)) {
            save_recent_thumb(d.path(), img);
            auto it = recent_thumbs_.find(d.path());
            if (it != recent_thumbs_.end()) {
                if (it->second) SDL_DestroyTexture(it->second);
                recent_thumbs_.erase(it);
            }
        }
        if (d.total_annots() >= 0) update_recent_from(d);
    }
}

void App::handle_event(const SDL_Event &e)
{
    switch (e.type) {
    case SDL_EVENT_DROP_FILE:
        if (e.drop.data && is_pdf(e.drop.data)) open_paths({e.drop.data});
        break;
    case SDL_EVENT_QUIT:
        quit_ = true;
        break;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        if (e.window.windowID == SDL_GetWindowID(window_)) quit_ = true;
        break;
    default:
        break;
    }
}

void App::shortcuts()
{
    using namespace ImGui;
    const ImGuiInputFlags g = ImGuiInputFlags_RouteGlobal;
    if (Shortcut(ImGuiMod_Ctrl | ImGuiKey_O, g)) cmd_open_dialog();
    if (Shortcut(ImGuiMod_Ctrl | ImGuiKey_T, g)) cmd_new_tab();
    if (Shortcut(ImGuiMod_Ctrl | ImGuiKey_W, g)) cmd_close_tab(new_tab_ ? -1 : active_);
    Document *d = active_doc();
    if (!d) return;
    const bool over = overview_[active_] != 0;
    if (Shortcut(ImGuiKey_F3, g)) cmd_overview(!over);
    if (over) {
        if (Shortcut(ImGuiKey_Escape, g)) cmd_overview(false);
        return;
    }
    const ImVec2 mid(canvas_.x + canvas_.w / 2, canvas_.y + canvas_.h / 2);
    if (Shortcut(ImGuiMod_Ctrl | ImGuiKey_0, g) || Shortcut(ImGuiMod_Ctrl | ImGuiKey_Keypad0, g)) d->fit(canvas_);
    if (Shortcut(ImGuiMod_Ctrl | ImGuiKey_1, g) || Shortcut(ImGuiMod_Ctrl | ImGuiKey_Keypad1, g))
        d->actual_size(canvas_);
    if (Shortcut(ImGuiMod_Ctrl | ImGuiKey_Equal, g) || Shortcut(ImGuiMod_Ctrl | ImGuiKey_KeypadAdd, g) ||
        Shortcut(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey_Equal, g))
        d->zoom_step(+1, canvas_, mid);
    if (Shortcut(ImGuiMod_Ctrl | ImGuiKey_Minus, g) || Shortcut(ImGuiMod_Ctrl | ImGuiKey_KeypadSubtract, g))
        d->zoom_step(-1, canvas_, mid);
    if (Shortcut(ImGuiKey_PageDown, g | ImGuiInputFlags_Repeat)) cmd_page(+1);
    if (Shortcut(ImGuiKey_PageUp, g | ImGuiInputFlags_Repeat)) cmd_page(-1);
    if (Shortcut(ImGuiKey_V, g)) tool_ = Tool::Select;
    if (Shortcut(ImGuiKey_H, g)) tool_ = Tool::Pan;
}

bool App::frame()
{
    bool busy = false;
    {
        std::vector<std::string> q;
        {
            std::lock_guard<std::mutex> lock(queue_mu_);
            q.swap(queued_);
        }
        if (!q.empty()) open_paths(q);
    }
    poll_documents(busy);

    const ImGuiIO &io = ImGui::GetIO();
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(io.DisplaySize);
    ImGui::Begin("##root", nullptr,
                 ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse |
                     ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground);
    const float W = io.DisplaySize.x, H = io.DisplaySize.y;
    const float top = std::round(S(44)), rail = std::round(S(52));
    ImDrawList *dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(0, 0), ImVec2(W, H), theme().chrome);

    canvas_.x = rail;
    canvas_.y = top;
    canvas_.w = std::max(1.0f, W - rail);
    canvas_.h = std::max(1.0f, H - top);
    canvas_.ui_scale = ui_scale_;
    canvas_.density = density_;

    if (!ImGui::IsPopupOpen("##mainmenu")) shortcuts();
    if (new_tab_ || !active_doc())
        ui_start(ImVec2(rail, top), ImVec2(W, H));
    else
        ui_canvas(ImVec2(rail, top), ImVec2(W, H));
    ui_tool_rail(ImVec2(0, top), ImVec2(rail, H));
    ui_top_bar(ImVec2(0, 0), ImVec2(W, top));
    ui_main_menu();
    if (bench_ && bench_->step(*this)) busy = true;
    ImGui::End();
    update_title();
    return busy;
}

}  // namespace annoter
