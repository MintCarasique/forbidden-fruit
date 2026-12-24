// Host test: touch packets for 1 to 5 fingers, and the brightness of the S6E63M0 panel with a model of its serial bus.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <strings.h>
#include <vector>
#include "galaxys_touch_packet.h"

static unsigned checks, failed;
#define CHECK(x) do { ++checks; if (!(x)) { if (failed++ < 20) printf("line %d: %s\n", __LINE__, #x); } } while (0)

// ---- the panel: chip select, clock, data; 9-bit words, read when the clock rises
static struct Panel {
    int pin[3];
    unsigned bits, word, latched, darkCalls;
    int command, dark;
    std::vector<uint8_t> args, written;
    uint8_t active[21];
} panel;
enum { GPN_CS, GPN_CLOCK, GPN_DATA };
static void panel_command()
{
    if (panel.command == 0xFA && panel.args.size() == 22 && panel.args[0] == 0)
        panel.written.assign(panel.args.begin() + 1, panel.args.end());
    else if (panel.command == 0xFA && panel.args.size() == 1 && panel.args[0] == 1 && panel.written.size() == 21) {
        memcpy(panel.active, &panel.written[0], 21); ++panel.latched;
    } else if (panel.command >= 0) CHECK(!"unknown command");
    panel.command = -1; panel.args.clear();
}
static void panel_pin(int pin, int high)
{
    int was = panel.pin[pin];
    panel.pin[pin] = high;
    if (pin == GPN_CS) { if (high) { CHECK(panel.bits == 0); panel_command(); } panel.bits = panel.word = 0; return; }
    if (pin != GPN_CLOCK || was || !high || panel.pin[GPN_CS]) return;
    panel.word = panel.word << 1 | panel.pin[GPN_DATA];
    if (++panel.bits < 9) return;
    if (panel.word & 0x100) panel.args.push_back(panel.word & 0xFF);
    else { panel_command(); panel.command = panel.word; }
    panel.bits = panel.word = 0;
}
#define GPN_PIN(pin, high) panel_pin(pin, high)
#define GPN_DELAY() ((void) 0)
#define GP_PANEL_DARK(on) (panel.dark = (on), ++panel.darkCalls)
#include "galaxys_panel.h"

static void test_panel()
{
    uint8_t g[21], last[21];
    panel.command = -1; panel.pin[GPN_CS] = 0;              // as U-Boot leaves it
    gpn_gamma(300, g); CHECK(!memcmp(g, gpnFull, 21));
    memcpy(last, g, 21);
    for (int cd = 299; cd >= 30; --cd) {                    // white gets darker step by step, without jumps
        gpn_gamma(cd, g);
        for (int i = 0; i < 21; ++i) {
            CHECK(abs(g[i] - last[i]) <= 2);
            if (i == 16 || i == 18 || i == 20) CHECK(g[i] <= last[i]);
            if (i < 3 || i == 15 || i == 17 || i == 19) CHECK(g[i] == gpnFull[i]);
        }
        memcpy(last, g, 21);
    }
    CHECK(last[16] == 0xA0 - 87 && last[18] == 0xA4 - 87 && last[20] == 0xDB - 120);
    galaxys_panel_nits(400 << 16); CHECK(panel.latched == 0 && panel.darkCalls == 0);   // already so
    galaxys_panel_nits(140 << 16); gpn_gamma(140, g);
    CHECK(panel.latched == 1 && !memcmp(panel.active, g, 21));
    galaxys_panel_nits((140 << 16) + 9); CHECK(panel.latched == 1);
    galaxys_panel_nits(0); CHECK(panel.dark == 1 && panel.latched == 1);
    galaxys_panel_nits(0); CHECK(panel.darkCalls == 1);
    galaxys_panel_nits(5 << 16); gpn_gamma(30, g); CHECK(panel.dark == 0 && panel.latched == 2 && !memcmp(panel.active, g, 21));
    galaxys_panel_nits(400 << 16); CHECK(panel.latched == 3 && !memcmp(panel.active, gpnFull, 21));
}

// ---- touches
// The packet for one finger as it was before, the one that has been running on the phone.
struct __attribute__((packed)) OldPacket { GalaxySHIDHeader header; GalaxySDigitizer hand, finger; };
static void old_packet(OldPacket &p, uint32_t nx, uint32_t ny, bool isDown, bool down, uint64_t now)
{
    uint32_t options = 1 | 16 | 0x80000 | (isDown ? 0x30000 : 0), mask = 4 | (isDown != down ? 3 : 0);
    if (isDown && !down) mask |= 1U << 5;
    bzero(&p, sizeof(p));
    p.header.timeStamp = now; p.header.options = options | 2; p.header.eventCount = 2;
    GalaxySDigitizer &h = p.hand;
    h.size = sizeof(h); h.type = 11; h.timeStamp = now; h.options = options | 2;
    h.x = (int32_t) nx; h.y = (int32_t) ny; h.transducerType = 3; h.eventMask = mask; h.childEventMask = mask;
    GalaxySDigitizer &f = p.finger;
    f = h;
    f.options = options; f.depth = 1; f.index = 1; f.identity = 1; f.transducerType = 2; f.childEventMask = 0;
    f.pressure = isDown ? 65536 : 0; f.orientationType = 2;
    f.quality = f.density = f.irregularity = 65536; f.majorRadius = f.minorRadius = 5 * 65536;
}
static void test_touch()
{
    GalaxySFinger f[GALAXYS_FINGERS]; GalaxySHIDPacket p; OldPacket o;
    bzero(f, sizeof(f));
    CHECK(galaxys_touch_news(f) == GALAXYS_TOUCH_NOTHING && !galaxys_make_touch_packet(f, 1, &p));
    // one finger: byte for byte the old packet
    static const struct { uint32_t x, y; bool down; } one[] = { { 100, 200, true }, { 150, 260, true }, { 65536, 0, true }, { 65536, 0, false } };
    bool was = false;
    for (unsigned i = 0; i < 4; ++i) {
        f[0].x = one[i].x; f[0].y = one[i].y; f[0].down = one[i].down;
        CHECK(galaxys_touch_news(f) == (one[i].down != was ? GALAXYS_TOUCH_CHANGE : GALAXYS_TOUCH_MOVE));
        unsigned size = galaxys_make_touch_packet(f, 77 + i, &p);
        old_packet(o, one[i].x, one[i].y, one[i].down, was, 77 + i);
        CHECK(size == sizeof(o) && !memcmp(&p, &o, sizeof(o)));
        galaxys_touch_sent(f); was = one[i].down;
        CHECK(galaxys_touch_news(f) == GALAXYS_TOUCH_NOTHING);
    }
    // random fingers against what a reader that follows the packets sees
    struct { bool down; int32_t x, y; } seen[GALAXYS_FINGERS]; bzero(seen, sizeof(seen));
    srand(1);
    for (unsigned step = 0; step < 20000; ++step) {
        for (unsigned i = 0; i < GALAXYS_FINGERS; ++i) {
            if (rand() % 4 == 0) f[i].down = !f[i].down;
            if (rand() % 2) { f[i].x = rand() % 65537; f[i].y = rand() % 65537; }
        }
        if (galaxys_touch_news(f) == GALAXYS_TOUCH_NOTHING) continue;
        unsigned size = galaxys_make_touch_packet(f, step, &p), any = 0;
        CHECK(size <= sizeof(p) && size == 16 + 104 * p.header.eventCount && p.hand.depth == 0 && p.header.options == p.hand.options);
        uint32_t mask = 0; int32_t lowX = 65536, highX = 0;
        for (unsigned n = 0; n + 1 < p.header.eventCount; ++n) {
            const GalaxySDigitizer &d = p.finger[n]; unsigned i = d.index - 1;
            bool down = (d.options & 0x30000) != 0;
            CHECK(i < GALAXYS_FINGERS && d.identity == d.index && d.depth == 1 && d.size == 104);
            CHECK(!!(d.eventMask & 3) == (down != seen[i].down) && !!(d.eventMask & 32) == (down && !seen[i].down));
            CHECK((d.eventMask & 4) || (d.x == seen[i].x && d.y == seen[i].y));
            CHECK(down || seen[i].down);
            seen[i].down = down; seen[i].x = d.x; seen[i].y = d.y; mask |= d.eventMask;
            if (down) { ++any; if (d.x < lowX) lowX = d.x; if (d.x > highX) highX = d.x; }
        }
        CHECK(p.hand.eventMask == mask && p.hand.childEventMask == mask && !!(p.hand.options & 0x30000) == !!any);
        if (any) CHECK(p.hand.x >= lowX && p.hand.x <= highX);
        for (unsigned i = 0; i < GALAXYS_FINGERS; ++i) {
            CHECK(seen[i].down == f[i].down);
            if (f[i].down) CHECK(seen[i].x == (int32_t) f[i].x && seen[i].y == (int32_t) f[i].y);
        }
        galaxys_touch_sent(f);
    }
}
// a finger lands on the row of iOS that the panel shows under it
static void test_rows()
{
    static const unsigned heights[] = { 960, 1064 }, most[] = { 799, 1023, 4095 };
    for (unsigned h = 0; h < 2; ++h)
        for (unsigned m = 0; m < 3; ++m) {
            const unsigned height = heights[h], top = (800 - height * 3 / 4) / 2;
            uint32_t before = 0;
            CHECK(top == (h ? 1u : 40u));
            CHECK(galaxys_touch_row(0, most[m], height) == 0 && galaxys_touch_row(most[m], most[m], height) == 65536);
            for (uint32_t y = 0; y <= most[m]; ++y) {
                uint32_t f = galaxys_touch_row(y, most[m], height);
                double panel = y * 799.0 / most[m], ios = f / 65536.0 * (height * 3 / 4 - 1) + top;
                CHECK(f >= before && f <= 65536);
                before = f;
                if (panel >= top && panel <= 799 - top) CHECK(ios > panel - 1.1 && ios < panel + 0.1);
                uint32_t py = y * 799U / most[m], iy = py < 40 ? 0 : py - 40;           // the formula used until 0155
                if (!h) CHECK(f == (iy > 719 ? 719 : iy) * 65536U / 719U);
            }
        }
}
int main() { test_panel(); test_touch(); test_rows(); printf("%u checks, %u failed\n", checks, failed); return failed != 0; }
