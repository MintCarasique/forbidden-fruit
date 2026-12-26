#include <string>
// Host test of the lens and of the photograph in full size (D-093): galaxys_photo.h out of the patches. The lens against a model of the chip that
// counts the milliseconds; the copy of a file against files made by galaxys_jpeg.h, with the parts put in that the real chip adds, and against
// broken ones. The model knows what the driver knows: it finds slips in the logic, not wrong facts about the real chip.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <strings.h>
#include <vector>

// the wires: whole bytes here, camera-test.cpp has the real ones
struct GalaxySBitBang { int unused; };
static struct Chip {
    bool deaf = false, stopped = false;
    std::vector<uint8_t> now; bool reading = false; unsigned at = 0;
    std::vector<std::vector<uint8_t>> got;
    uint32_t ms = 0, mode = 0, search = 0;          // when they end; 0: nothing under way
    uint32_t modeTakes = 100, searchTakes = 700; uint8_t ends = 2;
    uint8_t state()
    {
        if (mode && ms < mode) return 1;
        if (search && ms < search) return 5;
        return search ? ends : 0;
    }
    void done()
    {
        if (now.size() < 2) return;
        std::vector<uint8_t> c(now.begin() + 1, now.end());
        got.push_back(c);
        if (c[0] == 0x20) { mode = ms + modeTakes; search = 0; }
        if (c[0] == 0x23) search = ms + searchTakes;
        if (c[0] == 0x35) { search = 0; stopped = true; }
    }
} chip;
static void gbb_start(const GalaxySBitBang *) { chip.now.clear(); chip.reading = false; chip.at = 0; }
static bool gbb_write(const GalaxySBitBang *, uint8_t v) { if (chip.deaf) return false; if (chip.now.empty() && (v & 1)) chip.reading = true; chip.now.push_back(v); return true; }
static uint8_t gbb_read(const GalaxySBitBang *, bool) { return chip.state(); }
static void gbb_stop(const GalaxySBitBang *) { if (!chip.reading) chip.done(); chip.now.clear(); }
#include "galaxys_camera.h"
#include "galaxys_photo.h"
#include "galaxys_photo_scene.h"
#include "galaxys_camera_talk.h"
#include "galaxys_jpeg.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

static GalaxySBitBang bus;
static unsigned count(uint8_t command) { unsigned n = 0; for (const auto &c : chip.got) n += c[0] == command; return n; }
static std::vector<uint8_t> last(uint8_t command) { std::vector<uint8_t> r; for (const auto &c : chip.got) if (c[0] == command) r = c; return r; }
static unsigned run(GcmLens *l)         // pictures until it rests
{
    unsigned n = 0;
    while (n < 1000 && gcm_lens_step(&bus, l, chip.ms)) { ++n; chip.ms += 33; }
    return n;
}

static void lens()
{
    GcmLens l; memset(&l, 0, sizeof(l));
    chip.ms = 1000;
    CHECK(!gcm_lens_step(&bus, &l, chip.ms) && chip.got.empty());                   // rests: not a word to the chip
    gcm_focus_window(&l, 365, 320, 270, 360, 640, 480); CHECK(!l.point);            // what iOS sends by itself
    gcm_lens_begin(&bus, &l, chip.ms);
    CHECK(l.doing == GCM_LENS_MODE && count(0x20) == 1 && count(0x23) == 0);
    unsigned n = run(&l);
    CHECK(n > 20 && n < 30 && l.result == GCM_FOCUS_SHARP && l.took >= 800 && l.took < 900 && l.last == 2 && count(0x23) == 1 && count(0x4D) == 0);
    gcm_focus_window(&l, 353, 328, 187, 250, 640, 480);                             // a tap: the middle at 446, 453
    CHECK(l.point && l.x == 285 && l.y == 217);
    gcm_lens_begin(&bus, &l, chip.ms);                                              // the mode is known now
    CHECK(l.doing == GCM_LENS_SEARCHES && count(0x20) == 1 && count(0x23) == 2);
    CHECK(last(0x4D) == std::vector<uint8_t>({ 0x4D, 1, 3, 0, 235, 0, 167, 0, 0x4F, 1, 0x0B, 1 }));
    n = run(&l); CHECK(n > 18 && n < 25 && l.result == GCM_FOCUS_SHARP);
    gcm_focus_window(&l, 0, 0, 0, 0, 640, 480); CHECK(!l.point);                    // back to its own choice: the point has to go
    gcm_lens_begin(&bus, &l, chip.ms);
    CHECK(last(0x4D) == std::vector<uint8_t>({ 0x4D, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }) && count(0x4D) == 2);
    CHECK(gcm_lens_step(&bus, &l, chip.ms) && !chip.stopped);
    gcm_lens_begin(&bus, &l, chip.ms); CHECK(chip.stopped && count(0x4D) == 2);     // once more while it works
    chip.ends = 1; run(&l); CHECK(l.result == GCM_FOCUS_FAILED && !l.known);        // not found: the mode again next time
    chip.ends = 4; gcm_lens_begin(&bus, &l, chip.ms); n = run(&l); CHECK(l.result == GCM_FOCUS_FAILED && l.took > 1050 && l.took < 1200);     // 4 has to stay for a while
    chip.ends = 2; gcm_lens_begin(&bus, &l, chip.ms); CHECK(l.doing == GCM_LENS_MODE); run(&l); CHECK(l.result == GCM_FOCUS_SHARP);
    chip.searchTakes = 100000; chip.stopped = false; gcm_lens_begin(&bus, &l, chip.ms); run(&l);
    CHECK(l.result == GCM_FOCUS_LATE && l.took > 5000 && l.took < 5200 && chip.stopped);
    chip.modeTakes = 100000; gcm_lens_begin(&bus, &l, chip.ms); gcm_lens_step(&bus, &l, chip.ms); chip.ms += 2100; gcm_lens_step(&bus, &l, chip.ms);
    CHECK(l.doing == GCM_LENS_SEARCHES);
    chip.deaf = true; CHECK(!gcm_lens_step(&bus, &l, chip.ms) && l.result == GCM_FOCUS_DEAF);
    gcm_lens_begin(&bus, &l, chip.ms); CHECK(l.doing == GCM_LENS_RESTS && l.result == GCM_FOCUS_DEAF);
    chip.deaf = false;
    // whatever iOS says, the 100 x 100 points stay in the picture
    for (uint32_t x = 0; x <= 65535; x += 97) for (uint32_t w : { 0U, 1U, 187U, 1000U, 65535U }) {
        gcm_focus_window(&l, x, x, w, w, 640, 480);
        if (l.x < 50 || l.x > 590 || l.y < 50 || l.y > 430 || (l.point && x + w / 2 > 1000)) { CHECK(!"window"); return; }
    }
}

static std::vector<uint8_t> part(uint8_t mark, unsigned n, uint8_t fill)
{
    std::vector<uint8_t> p = { 0xFF, mark, (uint8_t) ((n + 2) >> 8), (uint8_t) (n + 2) }; p.insert(p.end(), n, fill); return p;
}
static void files()
{
    static GjpWork work;
    GplLayout l; memset(&l, 0, sizeof(l)); l.width = 640; l.height = 480; l.format = GPL_420F; CHECK(gpl_layout(&l));
    std::vector<uint8_t> m(l.bytes), made(400000), out(500000, 0xEE);
    srand(3); gpl_draw(m.data(), m.data() + l.plane[1].offset, 640, 480, 7); for (size_t i = 0; i < m.size(); i += 5) m[i] = (uint8_t) (m[i] + rand() % 9);
    const GplRect all = { 0, 0, 640, 480 };
    made.resize(gjp_encode(m.data(), &l, &all, 4, made.data(), (uint32_t) made.size(), &work)); CHECK(made.size() > 20000);
    GcmFile f;
    // ours goes through as it is: it begins with the same JFIF part
    CHECK(gcm_file_copy(made.data(), made.size(), out.data(), 400000, &f) && f.bytes == made.size() && f.width == 640 && f.height == 480 && f.dropped == 18 && !memcmp(out.data(), made.data(), made.size()));
    CHECK(out[made.size()] == 0xEE);
    // as from the chip: a maker's part with a small picture inside, FF and FF D9 and all; a remark; filling; old memory behind the end
    std::vector<uint8_t> chips = { 0xFF, 0xD8 }, p = part(0xE1, 30000, 0x11);
    memcpy(&p[500], made.data(), 20000); p[21000] = 0xFF; p[21001] = 0xD9;
    chips.insert(chips.end(), p.begin(), p.end()); p = part(0xFE, 40, 0xFF); chips.insert(chips.end(), p.begin(), p.end()); p = part(0xE4, 0, 0); chips.insert(chips.end(), p.begin(), p.end());
    chips.push_back(0xFF);
    chips.insert(chips.end(), made.begin() + 20, made.end());
    const size_t whole = chips.size();
    chips.insert(chips.end(), 5000, 0); chips.insert(chips.end(), made.begin() + 9000, made.end());
    CHECK(gcm_file_copy(chips.data(), chips.size(), out.data(), 400000, &f) && f.bytes == made.size() && f.dropped == 30004 + 44 + 4 && !memcmp(out.data(), made.data(), made.size()));
    // room to the last byte, and one too few
    out.assign(out.size(), 0xEE);
    CHECK(gcm_file_copy(chips.data(), chips.size(), out.data(), made.size(), &f) && out[made.size()] == 0xEE);
    for (size_t room : { (size_t) 0, (size_t) 19, (size_t) 100, (size_t) 700, made.size() - 1 }) {
        out.assign(out.size(), 0xEE); CHECK(!gcm_file_copy(chips.data(), chips.size(), out.data(), room, &f) && !strcmp(f.wrong, "no room") && out[room] == 0xEE);
    }
    // cut off anywhere: never good, never read behind the end (the sanitizer looks)
    for (size_t n = 0; n < whole; n += n < 700 || n > whole - 40 || (n > 30000 && n < 31000) ? 1 : 977) {
        std::vector<uint8_t> cut(chips.begin(), chips.begin() + n); if (gcm_file_copy(cut.data(), cut.size(), out.data(), 400000, &f)) { CHECK(!"cut"); break; }
    }
    // memory that nothing was written into, and noise
    std::vector<uint8_t> no(100000, 0); CHECK(!gcm_file_copy(no.data(), no.size(), out.data(), 400000, &f) && !strcmp(f.wrong, "no beginning"));
    for (unsigned i = 0; i < 20000; ++i) {
        std::vector<uint8_t> bad(chips.begin(), chips.begin() + whole);
        for (unsigned k = 0; k < 3; ++k) bad[(k ? 30050 : 0) + rand() % (k ? 700 : 40)] = (uint8_t) rand();
        const size_t room = i % 3 ? 400000 : rand() % 50000;
        bad.resize(31500); (void) gcm_file_copy(bad.data(), bad.size(), out.data(), room, &f);
    }
    CHECK(true);
    chips.assign(made.begin(), made.end()); chips[chips.size() - 1000] = 0xFF; chips[chips.size() - 999] = 0xC4;        // a mark in the middle of the picture
    CHECK(!gcm_file_copy(chips.data(), chips.size(), out.data(), 400000, &f) && !strcmp(f.wrong, "broken picture"));
}

// iOS as its code reads: a band around the number that came while the lens moved; three pictures beside it and it searches again
struct Ios { uint32_t low = 0, high = 0; unsigned beside = 0, searches = 0; int moves = 0; };
static void scenes()
{
    std::vector<uint8_t> luma(640 * 480);
    GcmScene s; memset(&s, 0, sizeof(s)); Ios ios; ios.moves = 20;
    uint32_t now = 0, sharp, bright; unsigned at[8] = {};
    srand(5);
    // detail: how strong the pattern is; noise of the sensor and a hand that shakes on top
    const struct { unsigned pictures; int detail, light, noise; } part[8] = { { 300, 40, 120, 4 }, { 300, 12, 120, 4 }, { 300, 40, 120, 4 }, { 300, 40, 190, 4 }, { 300, 0, 60, 10 }, { 300, 60, 100, 2 }, { 300, 66, 110, 2 }, { 300, 55, 95, 6 } };
    for (unsigned k = 0; k < 8; ++k) for (unsigned i = 0; i < part[k].pictures; ++i, now += 33) {
        const int shift = rand() % 5;
        for (uint32_t y = 160; y < 320; y += 2) for (uint32_t x = 0; x < 640; ++x)
            luma[y * 640 + x] = (uint8_t) gpl_byte(part[k].light + (((x + shift) / 5 + y / 7) % 2 ? part[k].detail : -part[k].detail) / 2 + rand() % (part[k].noise + 1));
        gcm_scene_look(luma.data(), 640, 480, &sharp, &bright);
        const bool moves = ios.moves > 0; if (moves) --ios.moves;
        const uint32_t v = gcm_scene_step(&s, sharp, bright, moves, now);
        if (moves) { ios.low = v - v / 32; ios.high = v + v / 32 * 7 / 4; ios.beside = 0; continue; }
        ios.beside = v < ios.low || v > ios.high ? ios.beside + 1 : 0;
        if (ios.beside == 3) { ++ios.searches; ++at[k]; ios.moves = 20; }
    }
    printf("searches: %u %u %u %u %u %u %u %u\n", at[0], at[1], at[2], at[3], at[4], at[5], at[6], at[7]);
    CHECK(at[0] == 0 && at[1] == 1 && at[2] == 1 && at[3] == 1 && at[4] == 1 && at[5] == 1 && at[6] == 0 && at[7] == 0);
    gcm_scene_look(luma.data(), 0, 0, &sharp, &bright); CHECK(!sharp && !bright);
    CHECK(gcm_scene_search(false, GCM_SCENE_SAME, true, 0) && gcm_scene_search(true, GCM_SCENE_SAME, false, 200) && gcm_scene_search(false, GCM_SCENE_OTHER, false, 200));
    CHECK(!gcm_scene_search(false, GCM_SCENE_SAME, false, 200) && gcm_scene_search(false, GCM_SCENE_SAME, false, 3000));
}

static void talk()
{
    GctCommand c;
#define SAYS(line, w) (gct_parse(line, &c), c.what == (w))
    CHECK(SAYS("", GCT_NONE) && SAYS("  # words", GCT_NONE) && SAYS("on", GCT_ON) && SAYS(" off ", GCT_OFF) && SAYS("cap file", GCT_CAP_FILE) && SAYS("cap off", GCT_CAP_OFF) && SAYS("land", GCT_LAND));
    CHECK(SAYS("w 73 0b 00 01 00", GCT_WRITE) && c.code == 0x73 && c.n == 4 && c.data[0] == 0x0B && c.data[2] == 1 && SAYS("w 66", GCT_WRITE) && !c.n);
    CHECK(SAYS("r 4 8E 01", GCT_READ) && c.count == 4 && c.code == 0x8E && c.n == 1 && c.data[0] == 1);
    CHECK(SAYS("t 6c 3000", GCT_TRACE) && c.count == 3000 && !c.until && SAYS("t 6c 3000 08", GCT_TRACE) && c.until && c.value == 8);
    CHECK(SAYS("u 64", GCT_LOOK) && c.from == 0x64 && SAYS("U 8 ffffffff", GCT_SET) && c.value == 0xFFFFFFFFU && SAYS("s 100", GCT_SLEEP) && c.count == 100);
    char all[32]; snprintf(all, sizeof(all), "get 0 %u", (unsigned) GCM_FILE_BYTES); CHECK(SAYS(all, GCT_GET));
    snprintf(all, sizeof(all), "get 1 %u", (unsigned) GCM_FILE_BYTES); CHECK(SAYS(all, GCT_WRONG));
    CHECK(SAYS("w", GCT_WRONG) && SAYS("w 100", GCT_WRONG) && SAYS("w 1 xy", GCT_WRONG) && SAYS("r 0 6c", GCT_WRONG) && SAYS("r 133 6c", GCT_WRONG) && SAYS("u 3", GCT_WRONG) && SAYS("U 200 0", GCT_WRONG));
    CHECK(SAYS("onn", GCT_WRONG) && SAYS("on 1", GCT_WRONG) && SAYS("t 6c 99999", GCT_WRONG) && SAYS("s 4294967297", GCT_WRONG) && SAYS("U 8 100000000", GCT_WRONG));
    std::string many = "w a1"; for (int i = 0; i < 132; ++i) many += " 00"; CHECK(SAYS(many.c_str(), GCT_WRITE) && c.n == 132); many += " 00"; CHECK(SAYS(many.c_str(), GCT_WRONG));
}

int main()
{
    lens();
    talk();
    scenes();
    files();
    GcmWrite w[GCM_WRITES]; const unsigned n = gcm_file_setup(w, 0x40000000);
    std::map<unsigned, uint32_t> v; for (unsigned i = 0; i < n; ++i) v[w[i].reg] = w[i].value;
    CHECK(n <= GCM_WRITES && w[n - 1].reg == GCM_CAPTURE && w[n - 1].value == 0x80000000U);
    CHECK(v[GCM_CONTROL] == 0x22110100U && v[GCM_SCALE] == 0x98000000U && v[GCM_AREA] == 0x1B0000U && !v.count(GCM_SOURCE));
    for (unsigned i = 0; i < 4; ++i) CHECK(v[GCM_Y + 4 * i] == 0x40000000U && v[GCM_CB + 4 * i] == 0x40360000U && v[GCM_CR + 4 * i] == 0x40360000U);
    CHECK(GCM_FILE_BYTES + GCM_FILE_BYTES / 4 < 4 * 1280 * 720 * 3 / 2);
    printf("%u checks, %u failed\n", checks, failed);
    return failed != 0;
}
