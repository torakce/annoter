// Annoter 2: entry point, SDL3 window and renderer, Dear ImGui, the engine,
// and the event loop.
//
// The loop sleeps in SDL_WaitEvent while nothing happens, and runs a frame
// per vsync while the engine works (the engine never calls back: the UI
// polls it) or while ImGui needs a few frames to settle after input.
#include "annoter_engine.h"
#include "app/app.h"
#include "app/bench.h"
#include "app/platform.h"
#include "app/theme.h"
#include "app/widgets.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlrenderer3.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace annoter;

namespace {

long long env_mb(const char *name)
{
    const char *v = SDL_getenv(name);
    return v && *v ? std::atoll(v) * 1048576LL : 0;
}

void display_scales(SDL_Window *w, float &ui, float &density)
{
    density = SDL_GetWindowPixelDensity(w);
    if (!(density > 0)) density = 1;
    float ds = SDL_GetWindowDisplayScale(w);
    if (!(ds > 0)) ds = density;
    ui = ds / density;
    if (!(ui > 0)) ui = 1;
}

}  // namespace

int main(int argc, char **argv)
{
    std::vector<std::string> files;
    std::string bench_pdf, bench_out, screenshot;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--bench") && i + 1 < argc) bench_pdf = argv[++i];
        else if (!std::strcmp(argv[i], "--bench-out") && i + 1 < argc) bench_out = argv[++i];
        else if (!std::strcmp(argv[i], "--screenshot") && i + 1 < argc) screenshot = argv[++i];
        else if (!std::strcmp(argv[i], "--version")) {
            std::printf("Annoter %s\n", ANNOTER_VERSION);
            return 0;
        } else files.emplace_back(argv[i]);
    }

    SDL_SetAppMetadata("Annoter", ANNOTER_VERSION, "app.annoter");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }

    // Window: the design's 1440 x 900, within 90 % of the usable screen.
    const float cs = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay()) > 0
                         ? SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay())
                         : 1.0f;
    int ww = (int)(1440 * cs), wh = (int)(900 * cs);
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) {
        ww = std::min(ww, (int)(usable.w * 0.9));
        wh = std::min(wh, (int)(usable.h * 0.9));
    }
    SDL_Window *window = SDL_CreateWindow("Annoter", ww, wh,
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN);
    if (!window) {
        std::fprintf(stderr, "SDL_CreateWindow: %s\n", SDL_GetError());
        return 1;
    }
    SDL_Renderer *renderer = SDL_CreateRenderer(window, nullptr);
    if (!renderer) {
        std::fprintf(stderr, "SDL_CreateRenderer: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetRenderVSync(renderer, bench_pdf.empty() ? 1 : 0);

    // Dear ImGui: no ini file (nothing is written next to the exe).
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui_ImplSDL3_InitForSDLRenderer(window, renderer);
    ImGui_ImplSDLRenderer3_Init(renderer);
    load_fonts();
    io.FontDefault = fonts().sans;

    // The engine: one per process; budgets and threads overridable to
    // emulate a modest PC.
    ann_config cfg{};
    cfg.tile_budget = env_mb("ANNOTER_ENGINE_TILE_MB");
    cfg.list_budget = env_mb("ANNOTER_ENGINE_LIST_MB");
    if (const char *th = SDL_getenv("ANNOTER_ENGINE_THREADS")) cfg.render_threads = std::atoi(th);
    ann_engine *engine = ann_engine_new(&cfg);
    if (!engine) {
        show_error("Annoter", "The display engine could not start.");
        return 1;
    }

    int rc = 0;
    {
        auto app_ptr = std::make_unique<App>(window, renderer, engine);
        App &app = *app_ptr;
        app.load_settings();
        float ui = 1, density = 1;
        display_scales(window, ui, density);
        set_ui_scale(ui);
        app.set_display(ui, density);
        apply_imgui_style(ui);
        std::unique_ptr<Bench> bench;
        if (!bench_pdf.empty()) {
            bench = std::make_unique<Bench>(bench_pdf, bench_out);
            app.set_bench(bench.get());
        }
        SDL_ShowWindow(window);
        if (!files.empty()) app.open_paths(files);

        int frames_left = 3, shot_frames = 0;
        const double started = now_ms();
        bool busy = true;
        double last = now_ms();
        while (!app.quit_requested()) {
            SDL_Event e;
            bool got;
            if (busy || frames_left > 0 || !screenshot.empty()) got = SDL_PollEvent(&e);
            else got = SDL_WaitEventTimeout(&e, ImGui::IsAnyItemHovered() ? 100 : -1);
            while (got) {
                ImGui_ImplSDL3_ProcessEvent(&e);
                app.handle_event(e);
                if (e.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED || e.type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED) {
                    float u2 = 1, d2 = 1;
                    display_scales(window, u2, d2);
                    if (u2 != ui || d2 != density) {
                        ui = u2;
                        density = d2;
                        set_ui_scale(ui);
                        app.set_display(ui, density);
                        apply_imgui_style(ui);
                    }
                }
                frames_left = 3;
                got = SDL_PollEvent(&e);
            }
            if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
                SDL_WaitEventTimeout(nullptr, 50);
                continue;
            }
            ImGui_ImplSDLRenderer3_NewFrame();
            ImGui_ImplSDL3_NewFrame();
            ImGui::NewFrame();
            const double t_ui = now_ms();
            busy = app.frame();
            ImGui::Render();
            const double t_draw = now_ms();
            SDL_SetRenderScale(renderer, io.DisplayFramebufferScale.x, io.DisplayFramebufferScale.y);
            SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
            SDL_RenderClear(renderer);
            ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
            if (!screenshot.empty()) {
                // --screenshot file.bmp: once the view is sharp (or after 10 s)
                Document *d = app.active_doc();
                ++shot_frames;
                if ((shot_frames > 10 && !busy && (!d || d->settled())) || now_ms() - started > 10000) {
                    SDL_Surface *s = SDL_RenderReadPixels(renderer, nullptr);
                    if (s) {
                        SDL_SaveBMP(s, screenshot.c_str());
                        SDL_DestroySurface(s);
                    }
                    app.request_quit();
                }
            }
            const double t_present = now_ms();
            SDL_RenderPresent(renderer);
            if (frames_left > 0) --frames_left;
            const double now = now_ms();
            if (bench) {
                bench->frame_time(now - last, t_draw - t_ui, t_present - t_draw, now - t_present);
                if (bench->done()) app.request_quit();
            }
            last = now;
        }
        app.save_settings();
        if (bench && bench->failed()) rc = 2;
        app_ptr.reset();   // documents (and their textures) close before the engine
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    ann_engine_free(engine);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return rc;
}
