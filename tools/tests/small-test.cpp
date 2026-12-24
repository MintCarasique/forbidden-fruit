// Host test of drawing at the panel's size (D-061): the regions (gx_small.h) and the shrinking in place (galaxys_shrink.h).
#include <stdio.h>
#include <stdlib.h>
#include <vector>
#include "galaxys_shrink.h"
#include "gx_small.h"

int gx_large_h;         // as in gx_eagl.c
static unsigned long checks, failed;
static void ok(bool good, const char *what, int a, int b)
{
    ++checks;
    if (!good && failed++ < 20) printf("FAILED: %s (%d, %d)\n", what, a, b);
}

static void test(void)
{
    // a pixel belongs to a region exactly if its centre does: (2 i + 1) * 4 / 6 >= edge, for all edges
    for (int lo = -20; lo <= GX_LARGE_H + 20; ++lo)
        for (int hi = lo; hi <= GX_LARGE_H + 20; hi += 1 + (hi - lo) / 9) {
            int large[4] = { lo, lo, hi - lo, hi - lo }, small[4];
            small_region(large, small);
            ok(small[2] >= 0 && small[0] == small[1] && small[2] == small[3], "region", lo, hi);
            for (int i = small[0] - 3; i < small[0] + small[2] + 3; ++i) {
                bool in = (2 * i + 1) * 2 >= 3 * lo && (2 * i + 1) * 2 < 3 * hi;
                ok(in == (i >= small[0] && i < small[0] + small[2]), "centre", lo, hi);
            }
        }
    // neighbours neither overlap nor leave a gap
    for (int a = 0; a <= GX_LARGE_H; ++a) {
        int l[4] = { 0, 0, a, a }, r[4] = { a, a, GX_LARGE_H - a, GX_LARGE_H - a }, s[4], t[4];
        small_region(l, s);
        small_region(r, t);
        ok(s[0] == 0 && s[0] + s[2] == t[0] && t[0] + t[2] == GX_SMALL_H, "neighbours", a, t[0]);
    }
    int full[4] = { 0, 0, GX_LARGE_W, GX_LARGE_H }, all[4];
    small_region(full, all);
    ok(!all[0] && !all[1] && all[2] == GX_SMALL_W && all[3] == GX_SMALL_H && !small_inexact(full), "whole picture", all[2], all[3]);

    // in place gives the same as into a second buffer, and reads nothing outside (address sanitizer)
    std::vector<uint32_t> from(GX_LARGE_W * GX_LARGE_H), to(GX_SMALL_W * GX_SMALL_H), same;
    for (int round = 0; round < 4; ++round) {
        for (int y = 0; y < GX_LARGE_H; ++y)
            for (int x = 0; x < GX_LARGE_W; ++x)
                from[y * GX_LARGE_W + x] = round == 0 ? 0xFF000000u | (x * 255 / 639) << 16 | (y * 255 / (GX_LARGE_H - 1)) << 8 :
                    round == 1 ? 0xFFFFFFFFu : round == 2 ? ((x + y) & 1 ? 0xFFFFFFFFu : 0xFF000000u) :
                    (uint32_t) rand() * 2654435761u;
        same = from;
        gs_shrink(to.data(), from.data(), GX_LARGE_W, GX_LARGE_H);
        gs_shrink(same.data(), same.data(), GX_LARGE_W, GX_LARGE_H);
        for (int y = 0; y < GX_SMALL_H; ++y)
            for (int x = 0; x < GX_SMALL_W; ++x) {
                uint32_t p = to[y * GX_SMALL_W + x];
                ok(p == same[y * GX_SMALL_W + x], "in place", x, y);
                if (round == 1) ok(p == 0xFFFFFFFFu, "white stays white", x, y);
                if (round) continue;
                double ex = ((x + .5) * 4 / 3 - .5) * 255 / 639, ey = ((y + .5) * 4 / 3 - .5) * 255 / (GX_LARGE_H - 1);
                ok(abs((int) (p >> 16 & 255) - (int) ex) <= 2 && abs((int) (p >> 8 & 255) - (int) ey) <= 2, "position", x, y);
            }
    }
}

int main(void)
{
    const int heights[] = { 960, 1064 };        // the iPhone 4, and galaxys_tall=1 (D-074)
    for (int i = 0; i < 2; ++i) {
        gx_large_h = heights[i];
        ok(GX_LARGE_H % 8 == 0 && GX_SMALL_H <= 800 && GX_LARGE_W * GX_LARGE_H * 4 <= 0x300000, "height", GX_LARGE_H, GX_SMALL_H);
        test();
    }
    printf("small-test: %lu checks, %lu failed\n", checks, failed);
    return failed != 0;
}
