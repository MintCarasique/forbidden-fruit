// Host test of the pictures of cameras in IOSurfaces (D-093): galaxys_planar.h out of the patches. What the IOSurface library of iOS reads is done
// here as the library does it: from its own object, which has the answer of the kernel at byte 8.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <vector>
#include "galaxys_planar.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

struct Library {                                                            // as IOSurfaceClientGet...OfPlane of 10B329
    uint32_t o[2 + 0x548 / 4] = {};
    uint32_t at(unsigned byte) const { return o[byte / 4]; }
    uint32_t planes() const { return at(56); }
    uint32_t width(unsigned p) const { return p < planes() ? at(88 + 40 * p) : p ? 0 : at(32); }
    uint32_t height(unsigned p) const { return p < planes() ? at(92 + 40 * p) : p ? 0 : at(36); }
    uint32_t row(unsigned p) const { return p < planes() ? at(104 + 40 * p) : p ? 0 : at(40); }
    uint32_t base(unsigned p) const { return p < planes() ? at(100 + 40 * p) : p ? 0 : at(44); }
    uint32_t bytes(unsigned p) const { return p < planes() ? at(112 + 40 * p) & 0xFFFF : p ? 0 : at(64) & 0xFFFF; }
};
static Library ask(const GplLayout &l) { Library a; gpl_describe(&l, a.o + 2); return a; }

static GplLayout wanted(uint32_t format, uint32_t w, uint32_t h, uint32_t row = 0, uint32_t bytes = 0)
{
    GplLayout l; memset(&l, 0, sizeof(l)); l.width = w; l.height = h; l.format = format; l.row = row; l.bytes = bytes; return l;
}

// the scaler: against a plain model of it, which turns whole pictures of points
struct Points { uint32_t w, h; std::vector<uint32_t> p; uint32_t &at(uint32_t x, uint32_t y) { return p[y * w + x]; } };
static Points turned(Points a, unsigned turn)
{
    if (turn & GPL_FLIP_X) { Points b = a; for (uint32_t y = 0; y < a.h; ++y) for (uint32_t x = 0; x < a.w; ++x) b.at(x, y) = a.at(a.w - 1 - x, y); a = b; }
    if (turn & GPL_FLIP_Y) { Points b = a; for (uint32_t y = 0; y < a.h; ++y) for (uint32_t x = 0; x < a.w; ++x) b.at(x, y) = a.at(x, a.h - 1 - y); a = b; }
    for (unsigned n = turn & GPL_TURN_90 ? 1 : turn & GPL_TURN_180 ? 2 : turn & GPL_TURN_270 ? 3 : 0; n; --n) {
        Points b = { a.h, a.w, std::vector<uint32_t>(a.p.size()) };                                 // clockwise: the left column becomes the top row
        for (uint32_t y = 0; y < b.h; ++y) for (uint32_t x = 0; x < b.w; ++x) b.at(x, y) = a.at(y, a.h - 1 - x);
        a = b;
    }
    return a;
}
static std::vector<uint8_t> memory(const GplLayout &l, unsigned seed) { std::vector<uint8_t> m(l.bytes); for (auto &b : m) b = (uint8_t) (seed = seed * 1103515245 + 12345, seed >> 16); return m; }
static GplLayout bgra(uint32_t w, uint32_t h, uint32_t row) { GplLayout l = wanted(GPL_BGRA, w, h, row, row * h); return l; }
static bool near(uint32_t a, uint32_t b, int off) { for (unsigned i = 0; i < 24; i += 8) if (abs((int) (a >> i & 255) - (int) (b >> i & 255)) > off) return false; return true; }

static void scaler()
{
    static uint16_t table[2 * GPL_MAX_SIDE];
    const unsigned turns[] = { 0, 1, 2, 3, 8, 16, 32, 8 | 2, 16 | 1, 32 | 2 };
    const uint32_t formats[] = { GPL_420V, GPL_420F, GPL_YUVS, GPL_YUVF, GPL_2VUY, GPL_BGRA };
    for (uint32_t ff : formats) for (uint32_t tf : formats) for (unsigned turn : turns) for (unsigned size = 0; size < 3; ++size) {
        const bool side = turn & (GPL_TURN_90 | GPL_TURN_270);
        GplLayout f = wanted(ff, 48, 32), t = wanted(tf, 100, 80);
        if (ff == GPL_BGRA) f = bgra(48, 32, 256); else gpl_layout(&f);
        if (tf == GPL_BGRA) t = bgra(100, 80, 448); else gpl_layout(&t);
        const GplRect a = { 8, 4, 32, 20 };
        GplRect b = { 6, 10, side ? 20U : 32U, side ? 32U : 20U };                                  // as large, twice as large, half as large
        if (size == 1) { b.width *= 2; b.height *= 2; } else if (size == 2) { b.width /= 2; b.height /= 2; }
        const std::vector<uint8_t> from = memory(f, 7); std::vector<uint8_t> to = memory(t, 9); const std::vector<uint8_t> before = to;
        CHECK(gpl_blit(from.data(), &f, &a, to.data(), &t, &b, turn, table));
        Points p = { a.width, a.height, {} };
        for (uint32_t y = 0; y < a.height; ++y) for (uint32_t x = 0; x < a.width; ++x) p.p.push_back(gpl_point(from.data(), &f, a.x + x, a.y + y));
        p = turned(p, turn);
        bool right = true, colour = true, outside = true;
        for (uint32_t y = 0; y < t.height; ++y) for (uint32_t x = 0; x < t.width; ++x) {
            const uint32_t now = gpl_point(to.data(), &t, x, y);
            if (x < b.x || y < b.y || x >= b.x + b.width || y >= b.y + b.height) { outside &= now == gpl_point(before.data(), &t, x, y); continue; }
            const uint32_t bx = x - b.x, by = y - b.y;
            auto old = [&](uint32_t px, uint32_t py) {
                uint32_t sx = size == 1 ? px / 2 : size == 2 ? px * 2 + 1 : px, sy = size == 1 ? py / 2 : size == 2 ? py * 2 + 1 : py;
                return gpl_colour(p.at(sx, sy), gpl_kind(ff), gpl_kind(tf));
            };
            if (size == 2 && turn) continue;                                                     // the middle lies between two points there
            right &= (now & 255) == (old(bx, by) & 255);
            const uint32_t whole = tf == GPL_BGRA ? old(bx, by) : old(bx & ~1U, gpl_two(tf) ? by & ~1U : by);
            colour &= (now & 0xFFFF00) == (whole & 0xFFFF00);
        }
        if (!right || !colour || !outside) printf("  %08x to %08x, turn %u, size %u\n", ff, tf, turn, size);
        CHECK(right); CHECK(colour); CHECK(outside);
    }
    // colours: BT.601 as in the books, and there and back
    const struct { uint32_t rgb, video; } known[] = { { 0xFFFFFFFF, 0x8080EB }, { 0xFF000000, 0x808010 }, { 0xFFFF0000, 0xF05A51 }, { 0xFF00FF00, 0x223691 }, { 0xFF0000FF, 0x6EF029 } };
    for (auto &k : known) { CHECK(near(gpl_colour(k.rgb, GPL_KIND_RGB, GPL_KIND_VIDEO), k.video, 1)); CHECK(near(gpl_colour(k.video, GPL_KIND_VIDEO, GPL_KIND_RGB), k.rgb, 3)); }
    bool back = true;
    for (uint32_t r = 0; r < 256; r += 15) for (uint32_t g = 0; g < 256; g += 15) for (uint32_t b = 0; b < 256; b += 15) {
        const uint32_t v = 0xFF000000U | r << 16 | g << 8 | b;
        back &= near(gpl_colour(gpl_colour(v, GPL_KIND_RGB, GPL_KIND_FULL), GPL_KIND_FULL, GPL_KIND_RGB), v, 2);
        back &= near(gpl_colour(gpl_colour(v, GPL_KIND_RGB, GPL_KIND_VIDEO), GPL_KIND_VIDEO, GPL_KIND_RGB), v, 4);
    }
    CHECK(back);
    // refused, and nothing written: parts that stick out, odd places, two turns
    GplLayout f = wanted(GPL_420V, 64, 48), t = f; gpl_layout(&f); gpl_layout(&t);
    const std::vector<uint8_t> from = memory(f, 3); std::vector<uint8_t> to = memory(t, 5); const std::vector<uint8_t> before = to;
    const GplRect whole = { 0, 0, 64, 48 }, bad[] = { { 0, 0, 65, 48 }, { 0, 0, 64, 0 }, { 2, 0, 64, 48 }, { 0, 0xFFFFFFFE, 64, 48 }, { 64, 0, 1, 1 }, { 0, 2, 64, 0xFFFFFFFF } };
    for (auto &r : bad) { CHECK(!gpl_blit(from.data(), &f, &r, to.data(), &t, &whole, 0, table)); CHECK(!gpl_blit(from.data(), &f, &whole, to.data(), &t, &r, 0, table)); }
    const GplRect odd = { 1, 0, 32, 32 };
    CHECK(!gpl_blit(from.data(), &f, &whole, to.data(), &t, &odd, 0, table)); CHECK(!gpl_blit(from.data(), &f, &whole, to.data(), &t, &whole, 8 | 16, table));
    GplLayout strange = t; strange.format = 0x4C353635; CHECK(!gpl_blit(from.data(), &f, &whole, to.data(), &strange, &whole, 0, table));
    GplLayout raw = wanted(GPL_BGG4, 64, 48); CHECK(gpl_layout(&raw));                              // what a sensor says is no picture
    CHECK(!gpl_blit(from.data(), &f, &whole, to.data(), &raw, &whole, 0, table) && !gpl_blit(from.data(), &raw, &whole, to.data(), &t, &whole, 0, table));
    CHECK(to == before);
}

// the quick way for the preview: against the definition, point by point, at the sizes of iOS and at odd ones, in memory of exactly the size
static void quarter()
{
    static uint16_t table[2 * GPL_MAX_SIDE];
    const struct { uint32_t fw, fh, fr, tw, th, tr; GplRect a, b; } sizes[] = {
        { 640, 480, 964, 640, 852, 968, { 0, 0, 640, 480 }, { 0, 0, 640, 852 } }, { 640, 480, 640, 640, 852, 640, { 81, 33, 401, 300 }, { 2, 4, 634, 846 } },
        { 640, 480, 641, 480, 640, 482, { 0, 0, 640, 480 }, { 0, 0, 480, 640 } }, { 64, 48, 64, 130, 66, 131, { 3, 1, 61, 47 }, { 2, 0, 126, 66 } }, { 64, 48, 64, 24, 32, 24, { 0, 0, 64, 48 }, { 0, 0, 24, 32 } } };
    for (auto &s : sizes) for (unsigned turn : { 8U, 32U, 8U | 1, 8U | 2, 32U | 1, 32U | 2, 32U | 3 }) {
        GplLayout f = wanted(GPL_420F, s.fw, s.fh), t = wanted(GPL_420F, s.tw, s.th);
        auto set = [](GplLayout &l, uint32_t row) { l.planes = 2; l.plane[0] = { l.width, l.height, 0, row, 0 }; l.plane[1] = { l.width / 2, l.height / 2, row * l.height, row, 0 }; l.bytes = row * l.height * 3 / 2; };
        set(f, s.fr); set(t, s.tr); CHECK(gpl_layout(&f) && gpl_layout(&t));
        const std::vector<uint8_t> from = memory(f, 21); std::vector<uint8_t> to = memory(t, 5); const std::vector<uint8_t> before = to;
        CHECK(gpl_blit(from.data(), &f, &s.a, to.data(), &t, &s.b, turn, table));
        const bool backY = (turn & GPL_TURN_90 ? true : false) != ((turn & GPL_FLIP_Y) != 0), backX = (turn & GPL_TURN_270 ? true : false) != ((turn & GPL_FLIP_X) != 0);
        auto old = [](uint32_t i, uint32_t was, uint32_t now, bool back) { const uint32_t v = (uint32_t) ((2ULL * i + 1) * was / (2 * now)); return back ? was - 1 - v : v; };
        unsigned wrong = 0;
        for (uint32_t y = 0; y < t.height; ++y) for (uint32_t x = 0; x < t.width; ++x) {
            const uint32_t now = gpl_point(to.data(), &t, x, y);
            if (x < s.b.x || y < s.b.y || x >= s.b.x + s.b.width || y >= s.b.y + s.b.height) { wrong += now != gpl_point(before.data(), &t, x, y); continue; }
            auto point = [&](uint32_t px, uint32_t py) { return gpl_point(from.data(), &f, s.a.x + old(py, s.a.width, s.b.height, backX), s.a.y + old(px, s.a.height, s.b.width, backY)); };
            const uint32_t px = x - s.b.x, py = y - s.b.y;
            wrong += (now & 0xFF) != (point(px, py) & 0xFF) || (now & 0xFFFF00) != (point(px & ~1U, py & ~1U) & 0xFFFF00);
        }
        if (wrong) printf("  %ux%u to %ux%u, turn %u: %u points wrong\n", s.a.width, s.a.height, s.b.width, s.b.height, turn, wrong);
        CHECK(!wrong);
    }
}

// what the GPU may do, and the picture it is tried with: every wrong turn of it must be seen, the filter between the points must pass
static void gpu()
{
    static uint16_t table[2 * GPL_MAX_SIDE];
    GplLayout f = wanted(GPL_420F, 640, 480), t = wanted(GPL_420F, 640, 852);
    CHECK(gpl_layout(&f));
    t.planes = 2; t.plane[0] = { 640, 852, 64, 640, 0 }; t.plane[1] = { 320, 426, 64 + 640 * 856, 640, 0 }; t.bytes = 824800; CHECK(gpl_layout(&t));
    const GplRect a = { 0, 0, 640, 480 }, b = { 0, 0, 640, 852 }, odd = { 1, 0, 638, 480 }, out = { 2, 0, 640, 480 };
    CHECK(gpl_quarter_fits(&f, &a, &t, &b, GPL_TURN_90) && gpl_quarter_fits(&f, &a, &t, &b, GPL_TURN_270));
    for (unsigned turn : { 0U, 1U, 2U, 16U, 9U, 34U }) CHECK(!gpl_quarter_fits(&f, &a, &t, &b, turn));
    CHECK(!gpl_quarter_fits(&f, &odd, &t, &b, GPL_TURN_90) && !gpl_quarter_fits(&f, &out, &t, &b, GPL_TURN_90));
    GplLayout other = f; other.plane[1].row = 648; CHECK(!gpl_quarter_fits(&other, &a, &t, &b, GPL_TURN_90));
    other = f; other.plane[0].offset = 2; CHECK(!gpl_quarter_fits(&other, &a, &t, &b, GPL_TURN_90));
    other = f; other.format = GPL_420V; CHECK(!gpl_quarter_fits(&other, &a, &t, &b, GPL_TURN_90));
    other = f; other.format = GPL_YUVS; CHECK(!gpl_quarter_fits(&other, &a, &t, &b, GPL_TURN_90));
    std::vector<uint8_t> from(f.bytes), want(t.bytes, 0x55), to(t.bytes, 0x55); uint32_t first = 0;
    gpl_slopes(from.data(), &f); CHECK(gpl_blit(from.data(), &f, &a, want.data(), &t, &b, GPL_TURN_90, table));
    for (unsigned turn : { 32U, 9U, 10U, 33U, 34U }) { CHECK(gpl_blit(from.data(), &f, &a, to.data(), &t, &b, turn, table)); CHECK(gpl_differ(to.data(), want.data(), t.bytes, &first) > t.bytes / 2 || turn == 33 || turn == 34 || !printf("  turn %u passes\n", turn)); }
    for (int off : { 0, 4, -4 }) {                                          // a filter between the points; the same, four points away, must not pass
        std::fill(to.begin(), to.end(), 0x55);
        for (unsigned i = 0; i < 2; ++i) for (uint32_t y = 0; y < t.plane[i].height; ++y) for (uint32_t x = 0; x < 640 >> i; ++x) for (unsigned c = 0; c <= i; ++c) {
            const GplPlane &p = f.plane[i];
            double sx = (y + 0.5) * p.width / t.plane[i].height - 0.5 + off, sy = p.height - (x + 0.5) * p.height / t.plane[i].width - 0.5;
            sx = sx < 0 ? 0 : sx > p.width - 1 ? p.width - 1 : sx; sy = sy < 0 ? 0 : sy > p.height - 1 ? p.height - 1 : sy;
            const uint32_t x0 = (uint32_t) sx, y0 = (uint32_t) sy, x1 = x0 + 1 < p.width ? x0 + 1 : x0, y1 = y0 + 1 < p.height ? y0 + 1 : y0;
            auto v = [&](uint32_t px, uint32_t py) { return (double) from[p.offset + py * p.row + (px << i) + c]; };
            const double fx = sx - x0, fy = sy - y0;
            to[t.plane[i].offset + y * 640 + (x << i) + c] = (uint8_t) ((v(x0, y0) * (1 - fx) + v(x1, y0) * fx) * (1 - fy) + (v(x0, y1) * (1 - fx) + v(x1, y1) * fx) * fy + 0.5);
        }
        const uint32_t wrong = gpl_differ(to.data(), want.data(), t.bytes, &first);
        if (off ? !wrong : wrong) printf("  %d points away: %u bytes differ, the first at %u: %u, %u\n", off, wrong, first, to[first], want[first]);
        CHECK(off ? wrong > 1000 : !wrong);
    }
}

// a picture that moves as a whole: the shift comes out, noise and light do not count
static void shifts()
{
    static GplProfile a, b;
    GplLayout l = wanted(GPL_420F, 640, 480); gpl_layout(&l);
    std::vector<uint8_t> scene(800 * 600); uint32_t seed = 3;
    for (uint32_t y = 0; y < 600; ++y) for (uint32_t x = 0; x < 800; ++x) scene[y * 800 + x] = (uint8_t) (90 + 60 * ((x / 37 * 7 + y / 29 * 5) % 3) - (x * y / 4000) % 30);
    auto shot = [&](int dx, int dy) { std::vector<uint8_t> m(l.bytes); for (uint32_t y = 0; y < 480; ++y) for (uint32_t x = 0; x < 640; ++x) m[y * l.plane[0].row + x] = (uint8_t) (scene[(y + 60 + dy) * 800 + x + 80 + dx] + ((seed = seed * 1103515245 + 12345) >> 16 & 7)); return m; };
    CHECK(gpl_profile(shot(0, 0).data(), &l, &a));
    for (int d : { 0, 1, -2, 5, -8, 12 }) {
        CHECK(gpl_profile(shot(0, d).data(), &l, &b)); CHECK(gpl_shift(a.line, b.line, GPL_LINES) == d); CHECK(gpl_shift(a.column, b.column, GPL_COLUMNS) == 0);
        CHECK(gpl_profile(shot(d, 0).data(), &l, &b)); CHECK(gpl_shift(a.column, b.column, GPL_COLUMNS) == d); CHECK(gpl_shift(a.line, b.line, GPL_LINES) == 0);
    }
    GplLayout other = wanted(GPL_420F, 852, 640); gpl_layout(&other); CHECK(!gpl_profile(scene.data(), &other, &a));
}

// only memory: a number of bytes and nothing else, as for the file of a photograph
static void memoryOnly()
{
    GplLayout l = wanted(GPL_JPEG, 0, 0, 0, 204800); CHECK(gpl_memory(&l) && l.format == GPL_JPEG && l.bytes == 204800 && !l.width && !l.planes);
    const Library a = ask(l); CHECK(!a.planes() && !a.width(0) && !a.height(0) && !a.base(0) && a.bytes(0) == 1);
    CHECK(!gpl_picture(l.format) && !gpl_layout(&l));                                               // the scaler and the maker of files refuse it as a picture
    l = wanted(0, 0, 0, 0, 5000); CHECK(gpl_memory(&l) && l.format && l.bytes == 8192);
    l = wanted(GPL_JPEG, 0, 0); CHECK(!gpl_memory(&l)); l = wanted(GPL_JPEG, 0, 0, 0, GPL_MAX_BYTES + 1U); CHECK(!gpl_memory(&l));
    l = wanted(GPL_JPEG, 0, 0, 0, ~0U); CHECK(!gpl_memory(&l)); l = wanted(GPL_420F, 640, 480, 0, 1000000); CHECK(!gpl_memory(&l) && gpl_layout(&l));
    l = wanted(GPL_420F, 640, 0, 0, 1000000); CHECK(!gpl_memory(&l) && !gpl_layout(&l));
}

int main()
{
    scaler();
    memoryOnly();
    quarter();
    gpu();
    shifts();
    GplLayout l = wanted(GPL_420V, 640, 480);
    CHECK(gpl_layout(&l) && l.planes == 2 && l.bytes == 462848 && l.row == 640);
    Library a = ask(l);
    CHECK(a.planes() == 2 && a.width(0) == 640 && a.height(0) == 480 && a.row(0) == 640 && a.base(0) == 0 && a.bytes(0) == 1);
    CHECK(a.width(1) == 320 && a.height(1) == 240 && a.row(1) == 640 && a.base(1) == 307200 && a.bytes(1) == 2 && a.at(48) == GPL_420V);
    l = wanted(GPL_420F, 852, 640, 0, 1 << 20);                              // the parts as iOS wants them
    l.planes = 2; l.plane[0] = { 852, 640, 64, 896, 0 }; l.plane[1] = { 426, 320, 64 + 896 * 640, 896, 0 };
    CHECK(gpl_layout(&l) && l.bytes == 1 << 20 && ask(l).base(0) == 64 && ask(l).base(1) == 573504 && ask(l).row(1) == 896);
    GplLayout bad = l; bad.plane[1].offset = 1000; CHECK(!gpl_layout(&bad));
    bad = l; bad.plane[1].row = 850; CHECK(!gpl_layout(&bad));
    bad = l; bad.bytes = 573504 + 896 * 320 - 1; CHECK(!gpl_layout(&bad)); ++bad.bytes; CHECK(gpl_layout(&bad));
    bad = l; bad.plane[0].offset = 0xFFFFFFF0U; CHECK(!gpl_layout(&bad));
    bad = l; bad.planes = 1; CHECK(!gpl_layout(&bad));
    l = wanted(GPL_YUVS, 640, 480); CHECK(gpl_layout(&l) && !l.planes && l.row == 1280 && l.bytes == 614400 && ask(l).bytes(0) == 2 && ask(l).planes() == 0);
    l = wanted(GPL_YUVS, 640, 480, 1279); CHECK(!gpl_layout(&l));
    l = wanted(GPL_BGG4, 2608, 1952, 5216, 10181648); CHECK(gpl_layout(&l) && !l.planes && ask(l).bytes(0) == 2 && ask(l).row(0) == 5216 && ask(l).at(48) == GPL_BGG4);
    CHECK(gpl_ours(GPL_BGG4) && !gpl_picture(GPL_BGG4) && gpl_picture(GPL_YUVF));
    for (uint32_t f : { 0x42475241U, 0U }) { l = wanted(f, 640, 480); CHECK(!gpl_layout(&l)); }
    for (auto s : { std::pair<uint32_t, uint32_t>{ 0, 480 }, { 640, 0 }, { 5000, 480 }, { 4096, 4096 } }) { l = wanted(GPL_420V, s.first, s.second); CHECK(!gpl_layout(&l)); }
    l = wanted(GPL_420V, 2592, 1944); CHECK(gpl_layout(&l) && l.row == 2624);

    // copies: into memory of exactly the size, a sanitizer watches the edges
    const uint32_t W = 64, H = 48;
    std::vector<uint8_t> from(W * H * 3 / 2);
    for (uint32_t i = 0; i < from.size(); ++i) from[i] = (uint8_t) (i * 7 + i / 64);
    const GplPicture picture = { from.data(), from.data() + W * H, W, H };
    auto Y = [&](uint32_t x, uint32_t y) { return from[y * W + x]; };
    auto C = [&](uint32_t x, uint32_t y, uint32_t k) { return from[W * H + y / 2 * W + (x & ~1U) + k]; };
    for (auto s : { std::pair<uint32_t, uint32_t>{ 64, 48 }, { 128, 96 }, { 32, 24 }, { 100, 70 }, { 66, 34 }, { 2, 2 } })
        for (uint32_t f : { GPL_420V, GPL_YUVS, GPL_2VUY, GPL_YUVF }) {
            l = wanted(f, s.first, s.second); CHECK(gpl_layout(&l));
            const uint32_t end = gpl_two(f) ? l.plane[1].offset + l.plane[1].row * (l.plane[1].height - 1) + l.width : l.row * (l.height - 1) + 2 * l.width;
            std::vector<uint8_t> to(end);
            gpl_copy(&picture, to.data(), &l);
            bool ok = true;
            for (uint32_t y = 0; y < l.height; ++y) for (uint32_t x = 0; x < l.width; ++x) {
                const uint32_t fx = x * W / l.width, fy = y * H / l.height;
                const uint32_t px = (x & ~1U) * W / l.width, py = (gpl_two(f) ? y & ~1U : y) * H / l.height;    // where a pair begins
                uint8_t luma, cb;
                if (gpl_two(f)) { luma = to[y * l.plane[0].row + x]; cb = to[l.plane[1].offset + y / 2 * l.plane[1].row + (x & ~1U)]; }
                else { const uint8_t *q = &to[y * l.row + (x & ~1U) * 2]; const unsigned first = f == GPL_2VUY; luma = q[first + 2 * (x & 1)]; cb = q[1 - first]; }
                bool near = false, right = false;                           // the scaler rounds down: this point or the one before
                for (uint32_t dy = 0; dy < 2; ++dy) for (uint32_t dx = 0; dx < 2; ++dx) near |= fx >= dx && fy >= dy && luma == Y(fx - dx, fy - dy);
                for (uint32_t dy = 0; dy <= 2; ++dy) for (uint32_t dx = 0; dx <= 3; ++dx) right |= px >= dx && py >= dy && cb == C(px - dx, py - dy, 0);
                if (l.width == W) { near = luma == Y(x, y); right = cb == C(x, y, 0); }
                ok &= near && right;
            }
            if (!ok) printf("  %ux%u %08x\n", l.width, l.height, f);
            CHECK(ok);
        }
    std::vector<uint8_t> drawn(640 * 480 * 3 / 2);
    for (uint32_t turn = 0; turn < 400; ++turn) gpl_draw(drawn.data(), drawn.data() + 640 * 480, 640, 480, turn);
    CHECK(drawn[639] == 16 && drawn[0] == 235 && drawn[640 * 480 + 5 * 80 + 1] == 240);
    printf("planar: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
