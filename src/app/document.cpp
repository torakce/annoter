#include "app/document.h"

#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstring>

namespace annoter {

namespace {

constexpr int kPreviewLevel = INT_MIN;   // the engine's whole-page low-resolution tile
constexpr int kThumbPx = 320;            // thumbnails: all-folios grid, mini-map, recent files
constexpr int kRecentThumbPx = 128;

unsigned long long tile_key(int page, int level, int tx, int ty)
{
    // page: 20 bits, level: 24 bits (preview / thumb mapped), tx, ty: 10 bits each
    const unsigned long long l = level == kPreviewLevel ? 0xFFFFFFu : (unsigned long long)(level & 0xFFFFFF);
    return ((unsigned long long)page << 44) | (l << 20) | ((unsigned long long)(tx & 1023) << 10) |
           (unsigned long long)(ty & 1023);
}

SDL_Texture *make_texture(SDL_Renderer *r, const ann_tile &t)
{
    const int w = t.x1 - t.x0, h = t.y1 - t.y0;
    if (w <= 0 || h <= 0) return nullptr;
    SDL_Texture *tex = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!tex) return nullptr;
    SDL_UpdateTexture(tex, nullptr, t.pixels, t.stride);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
    return tex;
}

// Box-filtered copy fitting a `max_px` square (opaque BGRA).
SmallImage downscale(const ann_tile &t, int max_px)
{
    SmallImage img;
    const int w = t.x1 - t.x0, h = t.y1 - t.y0;
    if (w <= 0 || h <= 0) return img;
    const double k = std::min(1.0, (double)max_px / std::max(w, h));
    img.w = std::max(1, (int)std::lround(w * k));
    img.h = std::max(1, (int)std::lround(h * k));
    img.bgra.resize((size_t)img.w * img.h * 4);
    for (int y = 0; y < img.h; ++y) {
        const int sy0 = y * h / img.h, sy1 = std::max(sy0 + 1, (y + 1) * h / img.h);
        for (int x = 0; x < img.w; ++x) {
            const int sx0 = x * w / img.w, sx1 = std::max(sx0 + 1, (x + 1) * w / img.w);
            unsigned sum[4] = {0, 0, 0, 0}, n = 0;
            for (int sy = sy0; sy < sy1; ++sy) {
                const unsigned char *row = t.pixels + (size_t)sy * t.stride;
                for (int sx = sx0; sx < sx1; ++sx, ++n)
                    for (int c = 0; c < 4; ++c) sum[c] += row[sx * 4 + c];
            }
            unsigned char *o = &img.bgra[((size_t)y * img.w + x) * 4];
            for (int c = 0; c < 4; ++c) o[c] = (unsigned char)(sum[c] / n);
            o[3] = 255;
        }
    }
    return img;
}

void set_sampler(const ImDrawList *, const ImDrawCmd *cmd)
{
    ImGui_ImplSDLRenderer3_GetRenderState()->CurrentScaleMode =
        cmd->UserCallbackData ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR;
}

bool same_view(const ann_view &a, const ann_view &b)
{
    return a.page == b.page && a.rotation == b.rotation && a.scale == b.scale && a.grid_base == b.grid_base &&
           a.exact == b.exact && std::memcmp(a.visible, b.visible, sizeof a.visible) == 0 &&
           a.prefetch_pages[0] == b.prefetch_pages[0] && a.prefetch_pages[1] == b.prefetch_pages[1];
}

}  // namespace

Document *Document::open(ann_engine *engine, SDL_Renderer *renderer, const std::string &path, int *status)
{
    int st = ANN_OK;
    ann_doc *d = ann_open_file(engine, path.c_str(), nullptr, &st);
    if (!d) {
        if (status) *status = st;
        return nullptr;
    }
    Document *doc = new Document();
    doc->doc_ = d;
    doc->renderer_ = renderer;
    doc->path_ = path;
    const int n = ann_page_count(d);
    doc->bounds_.resize(n);
    doc->annots_.assign(n, -1);
    doc->unknown_annots_ = n;
    doc->thumbs_.resize(n);
    for (int i = 0; i < n; ++i) {
        float r[4] = {0, 0, 595, 842};
        ann_page_bounds(d, i, r);
        doc->bounds_[i] = {r[0], r[1], r[2], r[3]};
    }
    ann_set_thumbnails(d, kThumbPx);
    if (status) *status = ANN_OK;
    return doc;
}

Document::~Document()
{
    for (auto &kv : tiles_) SDL_DestroyTexture(kv.second.tex);
    for (auto &t : thumbs_)
        if (t.tex) SDL_DestroyTexture(t.tex);
    if (doc_) ann_close(doc_);
}

std::string Document::name() const
{
    const auto i = path_.find_last_of("/\\");
    return i == std::string::npos ? path_ : path_.substr(i + 1);
}

int Document::total_annots() const
{
    if (unknown_annots_ > 0) return -1;
    int n = 0;
    for (int a : annots_) n += std::max(0, a);
    return n;
}

static double design_w(const Viewport &vp) { return vp.w / vp.ui_scale; }
static double design_h(const Viewport &vp) { return vp.h / vp.ui_scale; }
static Vec2d design_at(const Viewport &vp, ImVec2 s) { return {(s.x - vp.x) / vp.ui_scale, (s.y - vp.y) / vp.ui_scale}; }

void Document::go_to_page(int page, const Viewport &vp)
{
    page = std::clamp(page, 0, pages() - 1);
    page_ = page;
    fit(vp);
}

void Document::fit(const Viewport &vp)
{
    view_fit(view_, bounds_[page_], design_w(vp), design_h(vp));
    view_init_ = true;
}

void Document::actual_size(const Viewport &vp)
{
    zoom_to(1.0, vp, ImVec2(vp.x + vp.w / 2, vp.y + vp.h / 2), true);
}

void Document::zoom_to(double zoom, const Viewport &vp, ImVec2 at, bool exact)
{
    view_zoom_at(view_, bounds_[page_], design_w(vp), design_h(vp), zoom, design_at(vp, at), exact);
}

void Document::zoom_step(int direction, const Viewport &vp, ImVec2 at)
{
    zoom_to(next_notch(view_.zoom, direction, view_.anchor), vp, at, false);
}

void Document::pan(ImVec2 d, const Viewport &vp)
{
    view_pan(view_, bounds_[page_], design_w(vp), design_h(vp), {d.x / vp.ui_scale, d.y / vp.ui_scale});
}

void Document::update_view(const Viewport &vp)
{
    if (vp.w <= 1 || vp.h <= 1) return;
    if (!view_init_ || view_.fit) fit(vp);
    request(vp);
}

void Document::request(const Viewport &vp)
{
    const double ds = (double)vp.ui_scale * vp.density;
    const RectD r = visible_rect(view_, design_w(vp), design_h(vp));
    ann_view v{};
    v.page = page_;
    v.rotation = 0;
    v.scale = view_.zoom * ds;
    v.grid_base = ds;
    v.exact = view_.exact() ? 1 : 0;
    v.visible[0] = (float)r.x0;
    v.visible[1] = (float)r.y0;
    v.visible[2] = (float)r.x1;
    v.visible[3] = (float)r.y1;
    v.prefetch_pages[0] = page_ + 1 < pages() ? page_ + 1 : -1;
    v.prefetch_pages[1] = page_ > 0 ? page_ - 1 : -1;
    if (requested_ && same_view(v, last_)) return;
    if (ann_request_view(doc_, &v, &target_) == ANN_OK) {
        has_target_ = true;
        last_ = v;
        requested_ = true;
        busy_ = true;
    }
}

void Document::drop_tile(long long id)
{
    auto it = tiles_.find(id);
    if (it == tiles_.end()) return;
    const TileTex &t = it->second;
    auto k = tile_keys_.find(tile_key(t.page, t.level, t.tx, t.ty));
    if (k != tile_keys_.end() && k->second == id) tile_keys_.erase(k);
    SDL_DestroyTexture(t.tex);
    tiles_.erase(it);
}

bool Document::poll(double budget_ms)
{
    if (!busy_ && !ann_busy(doc_)) return false;
    const double t0 = (double)SDL_GetTicksNS() / 1e6;
    // a few tiles at a time: the time box is checked between batches
    ann_tile buf[4];
    int got = 0;
    for (;;) {
        const int n = ann_poll(doc_, buf, 4);
        for (int i = 0; i < n; ++i) {
            const ann_tile &t = buf[i];
            if (t.level == ANN_THUMB_LEVEL) {
                if (t.page >= 0 && t.page < pages()) {
                    Thumb &th = thumbs_[t.page];
                    if (th.tex) SDL_DestroyTexture(th.tex);
                    th.tex = make_texture(renderer_, t);
                    th.w = t.x1 - t.x0;
                    th.h = t.y1 - t.y0;
                    if (t.page == 0) {
                        first_thumb_ = downscale(t, kRecentThumbPx);
                        first_thumb_news_ = true;
                    }
                }
            } else {
                TileTex tt;
                tt.page = t.page;
                tt.level = t.level;
                tt.tx = t.tx;
                tt.ty = t.ty;
                tt.x0 = t.x0;
                tt.y0 = t.y0;
                tt.x1 = t.x1;
                tt.y1 = t.y1;
                tt.scale = t.scale;
                tt.tex = make_texture(renderer_, t);
                const unsigned long long key = tile_key(t.page, t.level, t.tx, t.ty);
                auto old = tile_keys_.find(key);
                if (old != tile_keys_.end()) drop_tile(old->second);
                if (tt.tex) {
                    tiles_[t.id] = tt;
                    tile_keys_[key] = t.id;
                }
            }
            ann_release_tile(doc_, t.id);
        }
        got += n;
        if (n < 4 || (double)SDL_GetTicksNS() / 1e6 - t0 > budget_ms) break;
    }
    long long ev[64];
    for (;;) {
        const int n = ann_poll_evicted(doc_, ev, 64);
        for (int i = 0; i < n; ++i) drop_tile(ev[i]);
        if (n < 64) break;
    }
    if (unknown_annots_ > 0) {
        int unknown = 0;
        for (int i = 0; i < pages(); ++i) {
            if (annots_[i] < 0) annots_[i] = ann_page_annots(doc_, i);
            if (annots_[i] < 0) ++unknown;
        }
        unknown_annots_ = unknown;
    }
    busy_ = got > 0 || ann_busy(doc_);
    return busy_;
}

bool Document::settled() const
{
    return requested_ && ann_view_complete(doc_);
}

const Thumb *Document::thumb(int page) const
{
    if (page < 0 || page >= pages() || !thumbs_[page].tex) return nullptr;
    return &thumbs_[page];
}

bool Document::take_first_thumb(SmallImage &out)
{
    if (!first_thumb_news_) return false;
    first_thumb_news_ = false;
    out = first_thumb_;
    return out.w > 0;
}

void Document::draw_page(ImDrawList *dl, const Viewport &vp) const
{
    const RectD &b = bounds_[page_];
    const double ui = vp.ui_scale, den = vp.density;
    const double zi = view_.zoom * ui;   // ImGui units per point
    const double ox = vp.x + vp.w / 2.0 - view_.center.x * zi;
    const double oy = vp.y + vp.h / 2.0 - view_.center.y * zi;
    auto sx = [&](double px) { return (float)(ox + px * zi); };
    auto sy = [&](double py) { return (float)(oy + py * zi); };
    const ImVec2 pa(sx(b.x0), sy(b.y0)), pb(sx(b.x1), sy(b.y1));

    dl->PushClipRect(ImVec2(vp.x, vp.y), ImVec2(vp.x + vp.w, vp.y + vp.h), true);
    dl->AddRectFilled(pa, pb, IM_COL32_WHITE);

    // what the target level still lacks over the visible part of the page
    const RectD vis = visible_rect(view_, design_w(vp), design_h(vp));
    const RectD area{std::max(vis.x0, b.x0), std::max(vis.y0, b.y0), std::min(vis.x1, b.x1), std::min(vis.y1, b.y1)};
    bool complete = false;
    if (has_target_ && target_.tile_size > 0 && area.x1 > area.x0 && area.y1 > area.y0) {
        const double s = target_.scale;
        const int ts = target_.tile_size;
        const int bx0 = target_.box[0], by0 = target_.box[1], bx1 = target_.box[2], by1 = target_.box[3];
        const int nx = (bx1 - bx0 - 1) / ts, ny = (by1 - by0 - 1) / ts;
        const double x0 = std::max<double>(bx0, area.x0 * s), y0 = std::max<double>(by0, area.y0 * s);
        const double x1 = std::min<double>(bx1, area.x1 * s), y1 = std::min<double>(by1, area.y1 * s);
        complete = x1 > x0 && y1 > y0;
        if (complete) {
            const int tx0 = std::clamp((int)std::floor((x0 - bx0) / ts), 0, nx);
            const int tx1 = std::clamp((int)std::floor((x1 - bx0 - 1e-3) / ts), 0, nx);
            const int ty0 = std::clamp((int)std::floor((y0 - by0) / ts), 0, ny);
            const int ty1 = std::clamp((int)std::floor((y1 - by0 - 1e-3) / ts), 0, ny);
            for (int ty = ty0; ty <= ty1 && complete; ++ty)
                for (int tx = tx0; tx <= tx1; ++tx)
                    if (!tile_keys_.count(tile_key(page_, target_.level, tx, ty))) {
                        complete = false;
                        break;
                    }
        }
    }

    auto stretched = [&](const TileTex &t) {
        dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)t.tex), ImVec2(sx(t.x0 / t.scale), sy(t.y0 / t.scale)),
                     ImVec2(sx(t.x1 / t.scale), sy(t.y1 / t.scale)));
    };
    if (!complete) {
        // whatever exists, furthest level first, the thumbnail under all
        if (const Thumb *th = thumb(page_))
            dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)th->tex), pa, pb);
        std::vector<const TileTex *> others;
        for (const auto &kv : tiles_)
            if (kv.second.page == page_ && (!has_target_ || kv.second.level != target_.level))
                others.push_back(&kv.second);
        const int ref = has_target_ ? target_.level : 0;
        auto dist = [&](const TileTex *t) {
            return t->level == kPreviewLevel ? (long long)1 << 40 : (long long)std::llabs((long long)t->level - ref);
        };
        std::sort(others.begin(), others.end(), [&](const TileTex *a, const TileTex *c) { return dist(a) > dist(c); });
        for (const TileTex *t : others) stretched(*t);
    }
    if (has_target_) {
        const double want = view_.zoom * ui * den;   // device px per point on screen
        const bool aligned = std::fabs(target_.scale / want - 1.0) < 1e-4;
        if (aligned) dl->AddCallback(set_sampler, (void *)1);
        const double bx = std::round(ox * den), by = std::round(oy * den);
        for (const auto &kv : tiles_) {
            const TileTex &t = kv.second;
            if (t.page != page_ || t.level != target_.level) continue;
            if (aligned) {
                const ImVec2 a((float)((bx + t.x0) / den), (float)((by + t.y0) / den));
                const ImVec2 c((float)((bx + t.x1) / den), (float)((by + t.y1) / den));
                dl->AddImage(ImTextureRef((ImTextureID)(intptr_t)t.tex), a, c);
            } else {
                stretched(t);
            }
        }
        if (aligned) dl->AddCallback(set_sampler, nullptr);
    }
    dl->PopClipRect();
}

}  // namespace annoter
