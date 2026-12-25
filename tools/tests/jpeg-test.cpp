// Host test of the maker of JPEG files (D-093): galaxys_jpeg.h out of the patches. The files are read again by a small reader of its own, which
// follows the standard (exact cosines, no tables shared with the maker), and compared with the picture. With a directory as argument the files
// are left there, for another program to look at.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <strings.h>
#include <vector>
#include "galaxys_jpeg.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

struct Read { uint32_t w = 0, h = 0; std::vector<uint8_t> y, cb, cr; bool ok = false; };        // the parts at full size (y) and at half the size
static Read read(const std::vector<uint8_t> &f)
{
    Read r; size_t p = 2;
    std::vector<int> step[4]; std::map<uint32_t, uint8_t> code[2][2];                            // key: length << 16 | code
    if (f.size() < 4 || f[0] != 0xFF || f[1] != 0xD8) return r;
    static int zigzag[64]; { int x = 0, y = 0; for (int i = 0; i < 64; ++i) { zigzag[i] = 8 * y + x; if ((x + y) & 1) { if (y == 7) ++x; else if (!x) ++y; else { --x; ++y; } } else { if (x == 7) ++y; else if (!y) ++x; else { ++x; --y; } } } }
    for (;;) {
        if (p + 4 > f.size() || f[p] != 0xFF) return r;
        const uint8_t m = f[p + 1]; const size_t n = f[p + 2] << 8 | f[p + 3], q = p + 4, end = p + 2 + n;
        if (end > f.size()) return r;
        if (m == 0xDB) for (size_t i = q; i < end; i += 65) { step[f[i] & 3].resize(64); if (f[i] >> 4 || i + 65 > end) return r; for (int k = 0; k < 64; ++k) step[f[i] & 3][zigzag[k]] = f[i + 1 + k]; }
        else if (m == 0xC4) for (size_t i = q; i < end;) {
            auto &c = code[f[i] >> 4 & 1][f[i] & 1]; size_t v = i + 17; uint32_t k = 0;
            for (int length = 1; length <= 16; ++length, k <<= 1) for (int j = 0; j < f[i + length]; ++j) { if (v >= end || k + 1 >= 1U << length) return r; c[(uint32_t) length << 16 | k++] = f[v++]; }
            i = v;
        } else if (m == 0xC0) { r.h = f[q + 1] << 8 | f[q + 2]; r.w = f[q + 3] << 8 | f[q + 4]; if (f[q] != 8 || f[q + 5] != 3 || f[q + 7] != 0x22 || f[q + 10] != 0x11 || f[q + 13] != 0x11) return r; }
        p = end;
        if (m == 0xDA) break;
    }
    const uint32_t mw = (r.w + 15) / 16, mh = (r.h + 15) / 16;
    r.y.resize(256 * mw * mh); r.cb.resize(64 * mw * mh); r.cr = r.cb;
    uint32_t held = 0; int have = 0; bool bad = false;
    auto bit = [&]() -> uint32_t {
        if (!have) {
            if (p >= f.size()) { bad = true; return 0; }
            held = f[p++]; have = 8;
            if (held == 0xFF) { if (p >= f.size() || f[p]) { bad = true; return 0; } ++p; }
        }
        return held >> --have & 1;
    };
    auto next = [&](std::map<uint32_t, uint8_t> &c) -> int { uint32_t v = 0; for (uint32_t n = 1; n <= 16 && !bad; ++n) { v = v << 1 | bit(); auto i = c.find(n << 16 | v); if (i != c.end()) return i->second; } bad = true; return 0; };
    auto value = [&](int n) -> int { int v = 0; for (int i = 0; i < n; ++i) v = v << 1 | (int) bit(); return n && v < 1 << (n - 1) ? v - (1 << n) + 1 : v; };
    static double cosine[8][8]; for (int u = 0; u < 8; ++u) for (int x = 0; x < 8; ++x) cosine[u][x] = (u ? 0.5 : std::sqrt(0.125)) * std::cos((2 * x + 1) * u * M_PI / 16);
    int last[3] = {};
    for (uint32_t my = 0; my < mh; ++my) for (uint32_t mx = 0; mx < mw; ++mx) for (int b = 0; b < 6; ++b) {
        const int part = b < 4 ? 0 : b - 3, kind = part ? 1 : 0; double c[64] = {}, half[64], s;
        if (step[kind].empty()) return r;
        last[part] += value(next(code[0][kind])); c[0] = last[part] * step[kind][0];
        for (int k = 1; k < 64; ++k) { const int rs = next(code[1][kind]); if (bad) return r; if (!rs) break; k += rs >> 4; if (rs == 0xF0) continue; if (k > 63) return r; c[zigzag[k]] = value(rs & 15) * step[kind][zigzag[k]]; }
        for (int v = 0; v < 8; ++v) for (int x = 0; x < 8; ++x) { s = 0; for (int u = 0; u < 8; ++u) s += c[8 * v + u] * cosine[u][x]; half[8 * v + x] = s; }
        for (int y = 0; y < 8; ++y) for (int x = 0; x < 8; ++x) {
            s = 128.5; for (int v = 0; v < 8; ++v) s += half[8 * v + x] * cosine[v][y];
            const uint8_t o = (uint8_t) (s < 0 ? 0 : s > 255 ? 255 : s);
            if (!part) r.y[(16 * my + 8 * (b >> 1) + y) * 16 * mw + 16 * mx + 8 * (b & 1) + x] = o;
            else (part == 1 ? r.cb : r.cr)[(8 * my + y) * 8 * mw + 8 * mx + x] = o;
        }
    }
    r.ok = !bad && p + 2 == f.size() && f[p] == 0xFF && f[p + 1] == 0xD9;
    return r;
}

static GjpWork work;
static std::string leave;
struct Quality { double y, c; uint32_t bytes; };
static Quality one(const char *name, const std::vector<uint8_t> &m, const GplLayout &l, const GplRect &r, unsigned grade)
{
    std::vector<uint8_t> file(2 * r.width * r.height + 4096, 0xEE);
    const uint32_t n = gjp_encode(m.data(), &l, &r, grade, file.data(), (uint32_t) file.size() - 16, &work);
    CHECK(n > 600 && n < file.size() - 16);
    CHECK(file[n] == 0xEE);
    file.resize(n);
    if (!leave.empty()) { FILE *f = fopen((leave + "/" + name + ".jpg").c_str(), "wb"); if (f) { fwrite(file.data(), 1, n, f); fclose(f); } }
    const Read a = read(file);
    CHECK(a.ok && a.w == r.width && a.h == r.height);
    if (!a.ok) return { 0, 0, n };
    const uint32_t row = (r.width + 15) / 16 * 16; double sum[2] = {}; uint32_t many = 0;
    const unsigned from = gpl_kind(l.format);
    for (uint32_t y = 0; y < r.height; ++y) for (uint32_t x = 0; x < r.width; ++x) {
        const uint32_t v = gpl_colour(gpl_point(m.data(), &l, r.x + x, r.y + y), from, GPL_KIND_FULL);
        double d = (int) (v & 255) - (int) a.y[y * row + x]; sum[0] += d * d;
        if ((x | y) & 1) continue;
        d = (int) (v >> 8 & 255) - (int) a.cb[y / 2 * row / 2 + x / 2]; sum[1] += d * d; d = (int) (v >> 16 & 255) - (int) a.cr[y / 2 * row / 2 + x / 2]; sum[1] += d * d; many += 2;
    }
    auto db = [](double s, double n) { return s ? 10 * std::log10(255.0 * 255 * n / s) : 99; };
    return { db(sum[0], r.width * r.height), db(sum[1], many), n };
}

int main(int count, char **arg)
{
    if (count > 1) leave = arg[1];
    // the parts of 65536 that stand for a division: at most one step beside, over everything that can come
    for (unsigned s = 1; s < 256; ++s) { const uint32_t part = (65536U + 4U * s) / (8U * s); for (uint32_t v = 0; v < 16384; v += 7) { const int a = (int) ((v + 4 * s) * part >> 16), b = (int) ((v + 4 * s) / (8 * s)); if (a - b > (int) (v / (8 * s) / 128) + 1 || b - a > (int) (v / (8 * s) / 128) + 1) { CHECK(!"division"); break; } } }
    CHECK(true);
    srand(1);
    for (uint32_t format : { GPL_420F, GPL_420V, GPL_YUVS, GPL_YUVF, GPL_2VUY }) {
        GplLayout l; memset(&l, 0, sizeof(l)); l.width = 640; l.height = 480; l.format = format; CHECK(gpl_layout(&l));
        std::vector<uint8_t> m(l.bytes), luma(640 * 480), chroma(640 * 240);
        for (uint32_t y = 0; y < 480; ++y) for (uint32_t x = 0; x < 640; ++x) luma[y * 640 + x] = (uint8_t) (126 + 60 * std::sin(x / 23.0) + 40 * std::cos(y / 17.0 + x / 90.0) + rand() % 5);
        for (uint32_t y = 0; y < 240; ++y) for (uint32_t x = 0; x < 320; ++x) { chroma[y * 640 + 2 * x] = (uint8_t) (128 + 70 * std::sin(x / 40.0)); chroma[y * 640 + 2 * x + 1] = (uint8_t) (128 + 70 * std::cos(y / 31.0)); }
        const GplPicture p = { luma.data(), chroma.data(), 640, 480 };
        gpl_copy(&p, m.data(), &l);
        const bool two = gpl_two(format); const std::string name = "f" + std::to_string(format & 0xFFFF);
        double before = 0; uint32_t small = 0;
        for (unsigned grade = 0; grade <= 6; ++grade) {
            const Quality q = one((name + "-" + std::to_string(grade)).c_str(), m, l, { 0, 0, 640, 480 }, grade);
            printf("%08x grade %u: %6u bytes, brightness %.1f dB, colours %.1f dB\n", format, grade, q.bytes, q.y, q.c);
            CHECK(q.y > before && q.bytes > small); before = q.y; small = q.bytes;
            CHECK(q.y > (grade < 3 ? 30 : grade < 5 ? 34 : 42) && (!two || q.c > (grade < 5 ? 30 : 40)));
        }
        for (const GplRect r : { GplRect { 0, 0, 512, 384 }, GplRect { 100, 60, 333, 201 }, GplRect { 638, 478, 2, 2 }, GplRect { 7, 9, 17, 15 } }) CHECK(one((name + "-part" + std::to_string(r.width)).c_str(), m, l, r, 5).y > 36);
    }
    // noise and the hardest edges: the largest numbers; no room; not our picture
    GplLayout l; memset(&l, 0, sizeof(l)); l.width = 64; l.height = 64; l.format = GPL_420F; CHECK(gpl_layout(&l));
    std::vector<uint8_t> m(l.bytes);
    for (int kind = 0; kind < 6; ++kind) {
        for (size_t i = 0; i < m.size(); ++i) m[i] = kind == 0 ? (uint8_t) rand() : kind == 1 ? (rand() & 1) * 255 : kind == 2 ? (i / 8 + i / 512) % 2 * 255 : kind == 3 ? (i + i / 64) % 2 * 255 : kind == 4 ? 0 : 255;
        const Quality q = one(("hard" + std::to_string(kind)).c_str(), m, l, { 0, 0, 64, 64 }, 6); CHECK(q.y > 38);
    }
    for (size_t i = 0; i < m.size(); ++i) m[i] = (uint8_t) rand();
    std::vector<uint8_t> file(65536, 0xEE); const GplRect all = { 0, 0, 64, 64 }, wide = { 2, 0, 64, 64 };
    const uint32_t n = gjp_encode(m.data(), &l, &all, 6, file.data(), 65536, &work);
    for (uint32_t room : { 0U, 1U, 100U, 623U, n / 2, n - 1 }) { std::fill(file.begin(), file.end(), 0xEE); CHECK(!gjp_encode(m.data(), &l, &all, 6, file.data(), room, &work)); CHECK(file[room] == 0xEE); }
    CHECK(gjp_encode(m.data(), &l, &all, 6, file.data(), n, &work) == n && gjp_encode(m.data(), &l, &all, 99, file.data(), n, &work) == n);
    CHECK(!gjp_encode(m.data(), &l, &wide, 6, file.data(), 65536, &work));
    l.format = GPL_BGRA; CHECK(!gjp_encode(m.data(), &l, &all, 6, file.data(), 65536, &work));
    printf("%u checks, %u failed\n", checks, failed);
    return failed != 0;
}
