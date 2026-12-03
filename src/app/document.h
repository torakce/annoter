// One open PDF (a tab): its engine document, the view of its current
// page, the tiles the engine handed over (as GPU textures) and the page
// thumbnails.
//
// Everything here runs on the UI thread, like every ann_* call; the
// engine's threads never call back, the app polls while it is busy.
#pragma once

#include "annoter_engine.h"
#include "app/platform.h"
#include "core/view_math.h"

#include <SDL3/SDL.h>
#include <imgui.h>

#include <string>
#include <unordered_map>
#include <vector>

namespace annoter {

struct TileTex {
    int page = 0, level = 0, tx = 0, ty = 0;
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;   // pixels of the page at `scale`
    double scale = 0;                       // device px per point
    SDL_Texture *tex = nullptr;
};

struct Thumb {
    SDL_Texture *tex = nullptr;
    int w = 0, h = 0;
};

// The canvas the page is shown in, in ImGui units (window pixels).
struct Viewport {
    float x = 0, y = 0, w = 0, h = 0;
    float ui_scale = 1;      // design px -> ImGui units
    float density = 1;       // ImGui units -> device px
};

class Document {
public:
    ~Document();

    // Opens `path` in the engine; on failure returns null and an ANN_* code.
    static Document *open(ann_engine *engine, SDL_Renderer *renderer, const std::string &path, int *status);

    const std::string &path() const { return path_; }
    std::string name() const;
    int pages() const { return (int)bounds_.size(); }
    int page() const { return page_; }
    const RectD &bounds(int page) const { return bounds_[page]; }

    // Annotations of a page as saved, -1 while unknown; their total, -1
    // while any page is unknown.
    int page_annots(int page) const { return annots_[page]; }
    int total_annots() const;

    PageView &view() { return view_; }
    const PageView &view() const { return view_; }

    // Navigation and zoom. Page changes show the new page at fit, as the
    // design does.
    void go_to_page(int page, const Viewport &vp);
    void fit(const Viewport &vp);
    void actual_size(const Viewport &vp);
    void zoom_step(int direction, const Viewport &vp, ImVec2 at_screen);
    void zoom_to(double zoom, const Viewport &vp, ImVec2 at_screen, bool exact);
    void pan(ImVec2 delta_screen, const Viewport &vp);
    // Called every frame before drawing: keeps fit in fit mode and asks the
    // engine for what is on screen when the view changed.
    void update_view(const Viewport &vp);

    // Integrates finished tiles (time-boxed) and evictions. Returns true
    // while the engine has work, i.e. the app should keep polling.
    bool poll(double budget_ms);
    // The engine is idle for this document's view: everything visible is
    // sharp and handed over.
    bool settled() const;

    // Draws the page (white sheet, tiles) into `dl`.
    void draw_page(ImDrawList *dl, const Viewport &vp) const;

    const Thumb *thumb(int page) const;
    // Small copy of the first page's thumbnail for the recent-files list,
    // once, when it arrives.
    bool take_first_thumb(SmallImage &out);

    // Becomes the engine's active document (tab switch): asks for the view.
    void activate() { requested_ = false; }

    void stats(char *buf, int size) const { ann_stats(doc_, buf, size); }

private:
    Document() = default;
    void drop_tile(long long id);
    void request(const Viewport &vp);

    ann_doc *doc_ = nullptr;
    SDL_Renderer *renderer_ = nullptr;
    std::string path_;
    std::vector<RectD> bounds_;
    std::vector<int> annots_;
    int unknown_annots_ = 0;
    int page_ = 0;
    PageView view_;
    bool view_init_ = false;
    std::unordered_map<long long, TileTex> tiles_;
    std::vector<Thumb> thumbs_;
    std::unordered_map<unsigned long long, long long> tile_keys_;   // (page, level, tx, ty) -> id
    SmallImage first_thumb_;
    bool first_thumb_news_ = false;
    ann_target target_{};
    bool has_target_ = false;
    // last request, so an unchanged view is not requested again
    ann_view last_{};
    bool requested_ = false;
    bool busy_ = true;
};

}  // namespace annoter
