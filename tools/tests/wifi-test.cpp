// Runs galaxys_wifi_chip.h against a model of an SD host controller with a BCM4329 behind it. The model knows the rules (order of the
// commands, block sizes, window, clocks, reset states, the token behind the settings) and counts every breach. It is written from
// the same facts as the driver: it finds slips in the logic, not wrong facts about the real chip.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#include <string>
#include <vector>

static unsigned long long clock_us; static long checks, failed; static std::string text;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; if (failed < 20) printf("line %d: %s\n", __LINE__, #c); } } while (0)

struct Model {
    // controller
    uint32_t r[64]; uint32_t ints = 0; std::vector<uint8_t> fifo; size_t at = 0; bool writing = false, active = false;
    unsigned size = 0, blocks = 0, moved = 0; unsigned fn = 0; uint32_t address = 0; bool up = false;
    // card
    bool idle = false, ready = false, selected = false; int asked = 0; uint8_t cccr[256]; uint8_t f1[16]; uint32_t window = 0;
    // chip
    std::vector<uint8_t> ram = std::vector<uint8_t>(0x48000); uint32_t low[3], ini[3]; bool runs = false; unsigned long long ran = 0;
    uint32_t intstatus = 0; std::vector<std::vector<uint8_t>> out; std::vector<uint8_t> frame; size_t taken = 0; uint8_t rxseq = 0;
    std::vector<uint8_t> firmware, settings; bool radio = false, searched = false; unsigned long long search_at = 0;
    long commands = 0, spoil = -1; int breach = 0, kind = 0; bool absent = false, dead = false, measuring = false, stuck = false, stalled = false; long reads = 0; int busy = 0; int deaf = 0; uint32_t number = 0x00034329;

    Model() { memset(r, 0, sizeof r); memset(cccr, 0, sizeof cccr); memset(f1, 0, sizeof f1); cccr[0] = 0x11; cccr[1] = 1; cccr[8] = 0x1F; cccr[9] = 0x00; cccr[10] = 0x10; cccr[19] = 1;
        for (int i = 0; i < 3; i++) low[i] = 0x10000, ini[i] = 0; low[1] = 1; }
    void bad(const char *w) { if (breach++ < 5) printf("model: %s\n", w); }
    static int core(uint32_t a) { return a == 0x18002 ? 0 : a == 0x18003 ? 1 : a == 0x18011 ? 2 : -1; }
    bool ht() { return runs && clock_us - ran > 20000; }
    uint8_t tuple(uint32_t a) { static const uint8_t t[] = { 0x15, 2, 1, 1, 0x20, 4, 0xD0, 0x02, 0x29, 0x43, 0x21, 2, 12, 0, 0xFF }; return a - 0x1000 < sizeof t ? t[a - 0x1000] : 0xFF; }

    uint32_t chip_read(uint32_t a) {
        if (a < 0x48000) { if (low[1] & 3 || !(low[1] & 0x10000)) bad("memory without its clock"); uint32_t v; memcpy(&v, &ram[a & ~3u], 4); return v; }
        if (a == 0x18000000) return number;
        int c = core(a >> 12); uint32_t o = a & 0xFFF;
        if (c < 0) { bad("read outside"); return 0; }
        static const uint32_t id[3] = { 0x82A, 0x80E, 0x829 };
        if (o == 0xF98) return low[c]; if (o == 0xF9C) return 0; if (o == 0xF90) return ini[c]; if (o == 0xFF8) return c == 0 ? 0x80 : 0; if (o == 0xFFC) return 0x42430000 | id[c] << 4 | 3;
        if (c == 2 && o == 0x20) return intstatus; if (c == 2 && o == 0x4C) return 4 << 16 | 8;
        bad("read of an unknown register"); return 0;
    }
    void chip_write(uint32_t a, uint32_t v) {
        if (a < 0x48000) { if (low[1] & 3 || !(low[1] & 0x10000)) bad("memory without its clock"); if (runs) bad("write below the running firmware"); memcpy(&ram[a & ~3u], &v, 4); return; }
        int c = core(a >> 12); uint32_t o = a & 0xFFF;
        if (c < 0) { bad("write outside"); return; }
        if (o == 0xF98) { bool was = low[c] & 3 || !(low[c] & 0x10000); low[c] = v; bool is = v & 3 || !(v & 0x10000); if (c == 0) { if (is) runs = false; else if (was) start(); } return; }
        if (o == 0xF9C) return; if (o == 0xF90) { ini[c] = v; return; }
        if (c == 2) { if (o == 0x20) { intstatus &= ~v; return; } if (o == 0x24 || o == 0x40) return; if (o == 0x48) { if (v != 4 << 16) bad("version"); return; } }
        bad("write of an unknown register");
    }
    void start() {
        uint32_t token; memcpy(&token, &ram[0x47FFC], 4); unsigned n = (token & 0xFFFF) * 4;
        if ((token >> 16) != (~token & 0xFFFF) || n != settings.size() || memcmp(&ram[0x47FFC - n], settings.data(), n)) { bad("settings"); return; }
        if (memcmp(ram.data(), firmware.data(), firmware.size())) { bad("firmware"); return; }
        if (!dead) { runs = true; ran = clock_us; }
    }
    // F1 space
    uint8_t reg1(uint32_t a) { if (a == 0x1000E) { uint8_t v = f1[14] & 0x3F; if (v & 0x2B) v |= 0x40; if ((v & 0x12) && ht()) v |= 0xC0; return v; } return a >= 0x10000 && a < 0x10010 ? f1[a - 0x10000] : (bad("function 1 register"), 0); }
    void set1(uint32_t a, uint8_t v) { if (a < 0x10000 || a > 0x1000F) { bad("function 1 register"); return; } f1[a - 0x10000] = v; window = (uint32_t) f1[12] << 24 | f1[11] << 16 | (f1[10] & 0x80) << 8; }
    void put(unsigned channel, std::vector<uint8_t> d) { unsigned n = 12 + d.size(); std::vector<uint8_t> f = { (uint8_t) n, (uint8_t) (n >> 8), (uint8_t) ~n, (uint8_t) (~n >> 8), rxseq++, (uint8_t) channel, 0, 12, 0, (uint8_t) (rxseq + 8), 0, 0 }; f.insert(f.end(), d.begin(), d.end()); out.push_back(f); intstatus |= 0x40; }
    void got(const std::vector<uint8_t> &f) {
        if (f.size() < 28) { bad("short frame"); return; }
        unsigned n = f[0] | f[1] << 8; if ((n ^ (f[2] | f[3] << 8)) != 0xFFFF || n > f.size() || f[7] != 12 || f[5] != 0) { bad("frame header"); return; }
        uint32_t cmd = gw32(&f[12]), len = gw32(&f[16]), flags = gw32(&f[20]); if (std::min(len + 16, 1518u) + 12 != n) bad("length of a question");
        std::vector<uint8_t> a(f.begin() + 12, f.begin() + n); a.resize(16 + len); a[4] = f[16];
        std::string name((const char *) &f[28]); int err = 0; uint8_t *d = &a[16];
        if (cmd == 262 && name == "ver") strncpy((char *) d, "wl0: model version 4.218.248.18", len);
        else if (cmd == 262 && name == "cur_etheraddr") { static const uint8_t m[6] = { 2, 0, 0, 0, 0, 1 }; memcpy(d, m, 6); }
        else if (cmd == 2) radio = true;
        else if (cmd == 50) { if (!radio) err = -4; if (len != 64 || d[42] != 2 || gw32(d + 60)) bad("search"); searched = true; search_at = clock_us; put(1, std::vector<uint8_t>(90, 7));
            std::vector<uint8_t> e(4 + 4 + 72, 0x5A); e[3] = 1; uint8_t *q = &e[8]; q[12] = 0x88; q[13] = 0x6C; for (int i = 28; i < 40; i++) q[i] = 0; q[31] = 26; q[35] = 3; put(1, e); }
        else if (cmd == 51) { if (!searched || clock_us - search_at < 1000000 || busy-- > 0) err = -16; else { memset(d, 0, len); unsigned at = 12; for (int i = 0; i < 3; i++) { p32(d + at, 109); p32(d + at + 4, 128); d[at + 16] = i ? 0x11 : 1; d[at + 18] = 5 + i; memcpy(d + at + 19, "SECRETNAME", 10); d[at + 72] = 1 + 5 * i; int16_t s = -40 - 10 * i; memcpy(d + at + 78, &s, 2); at += 128; } p32(d, at); p32(d + 4, 109); p32(d + 8, 3); } }
        else err = -23;
        if (err) { a[8] = f[20] | 1; p32(&a[12], (uint32_t) err); }
        (void) flags;
        put(1, std::vector<uint8_t>(40, 9));        // something else comes first
        put(0, a);
    }
    static uint32_t gw32(const uint8_t *p) { uint32_t v; memcpy(&v, p, 4); return v; }
    static void p32(uint8_t *p, uint32_t v) { memcpy(p, &v, 4); }

    void command(uint32_t w) {
        unsigned index = w >> 24; uint32_t arg = r[2]; commands++;
        if (!(r[11] & 4)) bad("command without a clock");
        if (absent) { ints |= 0x18000; return; }
        if (spoil == commands) { ints |= kind == 0 ? 0x18000 : 0x28000; return; }
        if (index != 0 && index != 5 && index != 3 && index != 7 && !selected) { if (arg != 0x80000C08) bad("not selected"); ints |= 0x18000; return; }
        if (index == 52 && selected && deaf > 0) { deaf--; ints |= 0x18001; return; }        // as the chip did in phone run 0133
        r[4] = 0x1000; ints |= 1;
        switch (index) {
        case 0: break;
        case 5: if ((w >> 16 & 0x18)) bad("check sum with R4"); r[4] = 0x20FFFF00 | (arg && ++asked > 3 ? 0x80000000u : 0); if (arg) ready = asked > 3; break;
        case 3: if (!ready) bad("3 before 5"); r[4] = 0x00010000; break;
        case 7: if (arg != 0x00010000) bad("address"); selected = true; break;
        case 52: {
            unsigned f = arg >> 28 & 7; uint32_t a = arg >> 9 & 0x1FFFF; uint8_t v = arg;
            if (arg >> 31) { if (f == 0) { if (a < 256) { cccr[a] = v; if (a == 2) cccr[3] = (v & 2) | ((v & 4) && runs && clock_us - ran > 50000 ? 4 : 0); } else if (a != 0x110 && a != 0x111 && a != 0x210 && a != 0x211) bad("function 0 register"); } else set1(a, v); }
            else { if (f == 0) { if (a == 3 && (cccr[2] & 4) && runs && clock_us - ran > 50000) cccr[3] |= 4; v = a < 256 ? cccr[a] : tuple(a); } else v = reg1(a); }
            r[4] = 0x1000 | v; break; }
        case 53: {
            fn = arg >> 28 & 7; address = arg >> 9 & 0x1FFFF; up = arg >> 26 & 1; writing = arg >> 31; bool block = arg >> 27 & 1; unsigned n = arg & 0x1FF;
            size = r[1] & 0xFFF; blocks = r[1] >> 16; if (!n) n = 512;
            if (block ? n % 512 != blocks % 512 || size != (fn == 2 ? 512u : 64u) : n != size || blocks != 1 || size > (fn == 2 ? 512u : 64u)) bad("length of a transfer");
            if (!writing && blocks > 1) { reads++; if (!measuring) bad("read of many blocks"); }
            if (size & 3) bad("not whole words"); if (!(w >> 16 & 0x20)) bad("no data flag"); if (((w >> 4) & 1) == (writing ? 1u : 0u)) bad("direction");
            if ((blocks > 1) != ((w >> 5) & 1)) bad("many blocks"); if (!(cccr[3] & (1 << fn))) bad("function is off");
            if ((cccr[7] & 3) != 2 || !(r[10] & 2)) bad("bus width");
            if (fn == 1 && !(reg1(0x1000E) & 0x40)) bad("no clock in the chip"); if (fn == 1 && !(address & 0x8000)) bad("not the window for words"); if (fn == 2 && (window != 0x18000000 || address != 0x8000 || up != writing)) bad("address of a frame");
            active = true; moved = 0; fifo.clear(); at = 0;
            if (!writing) for (unsigned i = 0; i < size * blocks; i += 4) { uint32_t v = 0; if (fn == 1) v = chip_read(window | ((address & 0x7FFF) + i)); else v = next(); uint8_t b[4]; p32(b, v); fifo.insert(fifo.end(), b, b + 4); }
            if (stuck && !writing && blocks > 1 && reads % 2 == 0) { stalled = true; break; }          // as the controller did in phone run 0134
            ints |= writing ? 0x10 : 0x20; break; }
        default: bad("unknown command");
        }
    }
    uint32_t next() { if (frame.empty() || taken >= frame.size()) { frame.clear(); taken = 0; if (out.empty()) return 0; frame = out.front(); out.erase(out.begin()); while (frame.size() & 3 || frame.size() < 64) frame.push_back(0); } uint32_t v = gw32(&frame[taken]); taken += 4; return v; }
    uint32_t rd(unsigned o) {
        if (o == 0x20) { if (!active || writing || at + 4 > fifo.size()) { bad("read without data"); return 0; } uint32_t v = gw32(&fifo[at]); at += 4; step(); return v; }
        if (o == 0x24) return active && !stalled ? 2 : 0; if (o == 0x30) return ints; if (o == 0x2C) return r[11] | (r[11] & 1 ? 2 : 0);
        return r[o / 4];
    }
    void step() { if (at % size == 0) { if (++moved == blocks) { active = false; ints |= 2; if (writing) finish(); } else ints |= writing ? 0x10 : 0x20; } }
    void finish() { if (fn == 1) for (unsigned i = 0; i < fifo.size(); i += 4) chip_write(window | ((address & 0x7FFF) + i), gw32(&fifo[i])); else got(fifo); }
    void wr(unsigned o, uint32_t v) {
        switch (o) {
        case 0x20: if (!active || !writing) { bad("write without a transfer"); return; } { uint8_t b[4]; p32(b, v); fifo.insert(fifo.end(), b, b + 4); at += 4; step(); } return;
        case 0x30: ints &= ~v; return;
        case 0x2C: if (v >> 26 & 1) active = stalled = false; r[11] = v & 0xFFFFFF; if (v >> 24 & 1) r[11] = 0; return;
        case 0x0C: if (active) bad("command during a transfer"); command(v); return;
        default: r[o / 4] = v;
        }
    }
};
static Model *M;
static uint32_t gw_rd32(unsigned o) { return M->rd(o); }
static void gw_wr32(unsigned o, uint32_t v) { M->wr(o, v); }
static void gw_us(unsigned us) { clock_us += us; }
static uint32_t gw_now(void) { return (uint32_t) clock_us; }
static void gw_log(const char *f, ...) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); text += b; }
#include "galaxys_wifi_chip.h"

static std::vector<uint8_t> fw, nv; static bool again;
static int all(GW *g, unsigned *found, std::string *version)
{
    uint8_t d[8000]; int what = 0, r;
    memset(g, 0, sizeof *g); *found = 0; g->gap = 100; g->reset_first = again; g->busy7 = again;
    if ((r = gw_identify(g)) || (r = gw_start(g, fw.data(), fw.size(), nv.data(), nv.size())) || (r = gw_ask_name(g, "ver", d, 256, &what))) return r;
    d[255] = 0; *version = (char *) d;
    if ((r = gw_ask_name(g, "nonsense", d, 32, &what))) return r;
    CHECK(what == -23);
    return gw_scan(g, d, sizeof d, found);
}

int main(int argc, char **argv)
{
    static GW g; unsigned found; std::string version;
    srand(1); fw.resize(249467); for (auto &b : fw) b = rand(); nv.resize(700); for (auto &b : nv) b = rand();
    { Model m; m.firmware = fw; m.settings = nv; M = &m; int r = all(&g, &found, &version);
      CHECK(r == GW_OK); CHECK(found == 3); CHECK(version == "wl0: model version 4.218.248.18"); CHECK(m.breach == 0); CHECK(g.bad == 0); CHECK(g.events >= 4);
      CHECK(text.find("SECRET") == std::string::npos); CHECK(text.find("channel 11, -60 dBm") != std::string::npos);
      CHECK(text.find("event 26, status 3, reason 0") != std::string::npos); CHECK(m.reads == 0);
      long healed = 0, stopped = 0, n = m.commands; m.measuring = m.stuck = true; std::string before = text; text.clear(); gw_measure(&g, fw.data(), 48, 2); if (argc > 1) printf("%s", text.c_str());
      CHECK(m.breach == 0); CHECK(text.find("reading: 12 MHz, 0 blocks: 0 of 128 failed (first: 0), 0 bytes wrong") != std::string::npos); CHECK(text.find("12 MHz, 32 blocks: 2 of 4 failed") != std::string::npos);
      CHECK(text.find("24 MHz, 0 blocks: 0 of 128 failed") != std::string::npos); text = before;
      if (argc > 1) printf("%s%d, step %u, %ld commands, %llu ms\n", text.c_str(), r, g.step, m.commands, clock_us / 1000);
      // every kind of command failing once: an error or a recovery, never a hang or a breach
      for (long i = 1; i < n; i += i < 400 || i > n - 700 ? 1 : 97) for (int k = 0; k < 2; k++) {
          Model x; x.firmware = fw; x.settings = nv; x.spoil = i; x.kind = k; M = &x; unsigned long long t = clock_us;
          int q = all(&g, &found, &version);
          CHECK(clock_us - t < 60000000ull); CHECK(x.breach == 0);
          if (i == 1) CHECK(q == GW_OK && found == 3);          // the answer to command 0 does not matter
          else if (q == GW_OK) { CHECK(found == 3); CHECK(g.repeats == 1); healed++; }
          else { CHECK(q == GW_TIMEOUT || q == GW_BUS_ERROR); CHECK(g.step != 0); CHECK(x.commands <= i + 1); stopped++; }       // at once; one more to abort
      }
      printf("one command fails: %ld times repeated and good, %ld times stopped with an error\n", healed, stopped); CHECK(healed > 0 && stopped > 0); }
    for (int k = 4; k < 8; k += 3) { Model m; m.firmware = fw; m.settings = nv; m.busy = k; M = &m; int r = all(&g, &found, &version);        // still searching
      CHECK(k == 4 ? r == GW_OK && found == 3 : r == GW_FIRMWARE && g.step == 42); CHECK(m.breach == 0); }
    { Model m; M = &m; static uint8_t a[5000], b[5000]; memset(&g, 0, sizeof g);      // across the border of a window
      CHECK(gw_identify(&g) == GW_OK); m.low[1] = 0x10000; for (auto &x : a) x = rand();
      CHECK(gw_memory(&g, 1, 0xFF04, a, sizeof a) == GW_OK && !memcmp(&m.ram[0xFF04], a, sizeof a)); CHECK(gw_memory(&g, 0, 0xFF04, b, sizeof b) == GW_OK && !memcmp(a, b, sizeof a)); CHECK(m.breach == 0); }
    for (int d = 1; d < 6; d++) for (int w = 0; w < 2; w++) {                             // the first questions after command 7 are not answered
      Model m; m.firmware = fw; m.settings = nv; m.deaf = d; M = &m; again = w; int r = all(&g, &found, &version); again = false; text.clear();
      if (d < 4) { CHECK(r == GW_OK && found == 3 && g.repeats == (unsigned) d); } else { CHECK(r == GW_TIMEOUT && g.step == 5); gw_history(&g); CHECK(text.find("CMD7 00010000 -> answer") != std::string::npos); }
      CHECK(m.breach == 0); if (argc > 1 && d == 5 && w) printf("%s", text.c_str()); }
    { Model m; m.absent = true; M = &m; CHECK(all(&g, &found, &version) == GW_TIMEOUT); CHECK(g.step == 2); CHECK(m.breach == 0); }
    { Model m; m.number = 0x00024330; M = &m; CHECK(all(&g, &found, &version) == GW_WRONG); CHECK(g.step == 10); }
    { Model m; m.firmware = fw; m.settings = nv; m.dead = true; M = &m; CHECK(all(&g, &found, &version) == GW_TIMEOUT); CHECK(g.step == 26); }
    printf("wifi-test: %ld checks, %ld failed\n", checks, failed);
    return failed != 0;
}
