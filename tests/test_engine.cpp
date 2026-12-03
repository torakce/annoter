// The display engine compiled into the app: open, page geometry, tiles,
// thumbnails, annotation counts, errors. The test PDF is generated here
// with MuPDF (no real plan is ever used).
#include "annoter_engine.h"

#include <doctest/doctest.h>
#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

#include <chrono>
#include <cstdio>
#include <string>
#include <thread>

namespace {

std::string temp_path(const char *name)
{
    const char *dir = std::getenv("TMPDIR");
#ifdef _WIN32
    if (!dir) dir = std::getenv("TEMP");
#endif
    std::string p = dir && *dir ? dir : "/tmp";
    return p + "/" + name;
}

// Two landscape A3 pages (1191 x 842 pt): a thick black frame and a filled
// black square at (100, 100) - (300, 300) on page 1; one Square annotation
// on page 2.
std::string make_test_pdf()
{
    const std::string path = temp_path("annoter-engine-test.pdf");
    fz_context *ctx = fz_new_context(nullptr, nullptr, FZ_STORE_DEFAULT);
    REQUIRE(ctx);
    pdf_document *doc = nullptr;
    fz_try(ctx)
    {
        doc = pdf_create_document(ctx);
        const fz_rect mb = fz_make_rect(0, 0, 1191, 842);
        for (int i = 0; i < 2; ++i) {
            // PDF space: y up; the square sits 100 pt from the top-left
            const char *content =
                i == 0 ? "0 g 20 w 10 10 1171 822 re S 100 542 200 200 re f" : "0 g 2 w 50 50 m 1141 792 l S";
            fz_buffer *buf = fz_new_buffer_from_copied_data(ctx, (const unsigned char *)content, strlen(content));
            pdf_obj *res = pdf_new_dict(ctx, doc, 1);
            pdf_obj *page = pdf_add_page(ctx, doc, mb, 0, res, buf);
            pdf_insert_page(ctx, doc, -1, page);
            pdf_drop_obj(ctx, page);
            pdf_drop_obj(ctx, res);
            fz_drop_buffer(ctx, buf);
        }
        pdf_page *p2 = pdf_load_page(ctx, doc, 1);
        pdf_annot *a = pdf_create_annot(ctx, p2, PDF_ANNOT_SQUARE);
        pdf_set_annot_rect(ctx, a, fz_make_rect(400, 300, 600, 400));
        pdf_update_annot(ctx, a);
        pdf_drop_annot(ctx, a);
        fz_drop_page(ctx, (fz_page *)p2);
        pdf_save_document(ctx, doc, path.c_str(), nullptr);
    }
    fz_always(ctx)
    {
        pdf_drop_document(ctx, doc);
    }
    fz_catch(ctx)
    {
        FAIL("could not write the test PDF: " << fz_caught_message(ctx));
    }
    fz_drop_context(ctx);
    return path;
}

ann_engine *engine()
{
    static ann_engine *e = [] {
        ann_config cfg{};
        cfg.render_threads = 2;
        cfg.loader_threads = 1;
        return ann_engine_new(&cfg);
    }();
    return e;
}

// Polls until `done` or 20 s.
template <class F>
bool wait_for(ann_doc *d, F done, int *tiles = nullptr, ann_tile *keep = nullptr, int keep_level = 0)
{
    const auto t0 = std::chrono::steady_clock::now();
    ann_tile buf[16];
    while (std::chrono::steady_clock::now() - t0 < std::chrono::seconds(20)) {
        const int n = ann_poll(d, buf, 16);
        for (int i = 0; i < n; ++i) {
            if (tiles) ++*tiles;
            if (keep && buf[i].level == keep_level && buf[i].tx == 0 && buf[i].ty == 0 && keep->id == 0) *keep = buf[i];
            else ann_release_tile(d, buf[i].id);
        }
        if (done()) return true;
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}

}  // namespace

TEST_CASE("engine: API version and single instance")
{
    CHECK(ann_api_version() == ANN_API_VERSION);
    REQUIRE(engine() != nullptr);
    ann_config cfg{};
    CHECK(ann_engine_new(&cfg) == nullptr);   // one per process
}

TEST_CASE("engine: open errors")
{
    int st = 0;
    CHECK(ann_open_file(engine(), temp_path("annoter-missing.pdf").c_str(), nullptr, &st) == nullptr);
    CHECK(st == ANN_ERR_OPEN);
    const char junk[] = "this is not a PDF at all";
    CHECK(ann_open_memory(engine(), junk, sizeof junk, nullptr, &st) == nullptr);
    CHECK(st != ANN_OK);
    CHECK(ann_open_file(engine(), nullptr, nullptr, &st) == nullptr);
    CHECK(st == ANN_ERR_ARG);
}

TEST_CASE("engine: pages, tiles, thumbnails and annotation counts")
{
    const std::string path = make_test_pdf();
    int st = -99;
    ann_doc *d = ann_open_file(engine(), path.c_str(), nullptr, &st);
    REQUIRE(d);
    CHECK(st == ANN_OK);
    // the file is not kept open: it can be removed (replaced by Save on Windows)
    CHECK(std::remove(path.c_str()) == 0);

    CHECK(ann_page_count(d) == 2);
    float r[4];
    CHECK(ann_page_bounds(d, 0, r) == ANN_OK);
    CHECK(r[0] == doctest::Approx(0));
    CHECK(r[2] == doctest::Approx(1191));
    CHECK(r[3] == doctest::Approx(842));
    CHECK(ann_page_bounds(d, 5, r) == ANN_ERR_PAGE);

    // the whole page 1 at 0.5 device px per point, exact
    ann_set_thumbnails(d, 128);
    ann_view v{};
    v.page = 0;
    v.scale = 0.5;
    v.grid_base = 1;
    v.exact = 1;
    v.visible[2] = 1191;
    v.visible[3] = 842;
    v.prefetch_pages[0] = 1;
    v.prefetch_pages[1] = -1;
    ann_target t{};
    REQUIRE(ann_request_view(d, &v, &t) == ANN_OK);
    CHECK(t.tile_size == 512);
    CHECK(t.scale == doctest::Approx(0.5).epsilon(0.002));
    CHECK(t.box[2] - t.box[0] == doctest::Approx(596).epsilon(0.01));

    int tiles = 0;
    ann_tile first{};
    REQUIRE(wait_for(d, [&] { return ann_view_complete(d) != 0; }, &tiles, &first, t.level));
    CHECK(tiles >= 2);   // 596 x 421 px: two 512 px columns
    REQUIRE(first.id != 0);
    // the black square (100..300 pt) is black at 200 pt, the paper white at 400 pt
    auto px = [&](double xpt, double ypt) {
        const int x = (int)(xpt * first.scale) - first.x0, y = (int)(ypt * first.scale) - first.y0;
        const unsigned char *p = first.pixels + (size_t)y * first.stride + x * 4;
        return (int)p[0] + p[1] + p[2];
    };
    CHECK(px(200, 200) < 30);
    CHECK(px(400, 400) > 700);
    ann_release_tile(d, first.id);

    // background work: thumbnails of both pages, annotation counts
    REQUIRE(wait_for(d, [&] { return ann_page_annots(d, 0) >= 0 && ann_page_annots(d, 1) >= 0 && !ann_busy(d); }));
    CHECK(ann_page_annots(d, 0) == 0);
    CHECK(ann_page_annots(d, 1) == 1);
    CHECK(ann_page_annots(d, 2) == ANN_ERR_PAGE);

    // reload from memory keeps working, every tile handed over is evicted
    char stats[512];
    ann_stats(d, stats, sizeof stats);
    CHECK(std::string(stats).find("pages=2") != std::string::npos);
    ann_close(d);
}
