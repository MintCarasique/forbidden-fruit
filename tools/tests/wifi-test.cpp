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

struct Model; static Model *M;
static uint32_t gw_rd32(unsigned o); static void gw_wr32(unsigned o, uint32_t v); static void gw_us(unsigned us); static uint32_t gw_now(void); static void gw_log(const char *f, ...);
static unsigned gw_frame_out(uint8_t *frame, unsigned size); static void gw_frame_in(const uint8_t *frame, unsigned length); static int gw_rest(unsigned ms, int card);
static unsigned stop_after, signals; static int signal_dbm;
static int gw_stop(void); static void gw_signal(int dbm) { signals++; signal_dbm = dbm; }
#include "galaxys_wifi_chip.h"
static void fill(const std::string &t, GWNet *n);

struct Model {
    // controller
    uint32_t r[64]; uint32_t ints = 0; std::vector<uint8_t> fifo; size_t at = 0; bool writing = false, active = false;
    unsigned size = 0, blocks = 0, moved = 0; unsigned fn = 0; uint32_t address = 0; bool up = false;
    // card
    bool idle = false, ready = false, selected = false; int asked = 0; uint8_t cccr[256]; uint8_t f1[16]; uint32_t window = 0;
    // chip
    std::vector<uint8_t> ram = std::vector<uint8_t>(0x48000); uint32_t low[3], ini[3]; bool runs = false; unsigned long long ran = 0;
    uint32_t intstatus = 0; std::vector<std::vector<uint8_t>> out; std::vector<uint8_t> frame; size_t taken = 0; uint8_t rxseq = 0;
    std::vector<uint8_t> firmware, settings; bool radio = false, searched = false; uint32_t rest = 0, mpc = 1; unsigned long long rests_at = 0; unsigned long long search_at = 0;
    long commands = 0, spoil = -1; int breach = 0, kind = 0; bool absent = false, dead = false; long reads = 0;
    // the network: what it is called, what opens it, how the chip behaves
    std::string ssid = "MyNet 5", pass = "correct horse"; int bdc = 1, wants = 0x80; bool quiet_keys = false, late_no = false, deaf_dhcp = false, only_key = false, wants_tkip = false, listed = true, open_net = false, no_credit = false; uint8_t sent = 0;
    uint32_t wsec = 0, auth = 0, infra = 0, greeting = 1, sup = 0; std::vector<uint8_t> pmk; bool on = false; uint8_t mask[16] = { 0 }; bool one_for_us = true, helps = false, serving = false; uint32_t promisc = 9; int arps = 0; long carried = 0, silent = 0; int joins = 0, dhcps = 0; std::string iovars; int busy = 0; int deaf = 0; uint32_t number = 0x00034329;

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
    void put(unsigned channel, std::vector<uint8_t> d) { unsigned n = 12 + d.size(); std::vector<uint8_t> f = { (uint8_t) n, (uint8_t) (n >> 8), (uint8_t) ~n, (uint8_t) (~n >> 8), rxseq++, (uint8_t) channel, 0, 12, 0, (uint8_t) (no_credit ? sent : sent + 4), 0, 0 }; f.insert(f.end(), d.begin(), d.end()); out.push_back(f); intstatus |= 0x40; }
    void event(unsigned kind, unsigned status, unsigned reason, unsigned flags) {
        if (!(mask[kind / 8] >> (kind % 8) & 1)) return;
        std::vector<uint8_t> e(bdc == 2 ? 8 : 4, 0x5A); e[0] = bdc << 4; e[3] = bdc == 2 ? 1 : 0xC5; size_t at = e.size(); e.resize(at + 72, 0); uint8_t *q = &e[at];
        q[12] = 0x88; q[13] = 0x6C; q[27] = flags; q[31] = kind; q[35] = status; q[39] = reason; memcpy(q + 48, "SECRETNAME", 10); put(1, e);
    }
    void frame_out(const std::vector<uint8_t> &d) { std::vector<uint8_t> e(bdc == 2 ? 8 : 4, 0); e[0] = bdc << 4; e[3] = bdc == 2 ? 1 : 0xC5; e.insert(e.end(), d.begin(), d.end()); put(2, e); }
    bool opens() {
        if (open_net) return wsec == 0 && auth == 0 && !sup;
        if (!sup || auth != (uint32_t) wants || !(wants_tkip ? wsec & 2 : wsec & 4) || pmk.size() != 68) return false;
        unsigned n = pmk[0] | pmk[1] << 8, kind = pmk[2]; for (unsigned i = 4 + n; i < 68; i++) if (pmk[i]) bad("rubbish behind the key");
        if (kind == 1) return !only_key && std::string((char *) &pmk[4], n) == pass;
        GWNet net; fill(ssid + "\n" + pass, &net);
        uint8_t key[32]; gw_key(&net, key); return n == 32 && !memcmp(key, &pmk[4], 32);
    }
    void data_in(const std::vector<uint8_t> &f) {                       // a frame for the network
        unsigned n = f[0] | f[1] << 8; const uint8_t *e = &f[16];
        if (f[12] != bdc << 4 || f[13] || f[14] || f[15] || !on) { bad("data header"); return; }
        static const uint8_t us[6] = { 2, 0, 0, 0, 0, 1 }, router[4] = { 10, 9, 8, 7 };
        if (serving) {                                                  // the station sends it back, turned round; every 16th without telling
            std::vector<uint8_t> a(e, e + n - 16); if (a.size() < 14 || memcmp(e + 6, us, 6)) bad("frame of iOS"); memcpy(&a[0], us, 6); memcpy(&a[6], "\x02Router", 6); carried++;
            uint32_t was = intstatus; frame_out(a); if (carried % 16 == 0) { intstatus = was; silent++; } return; }
        if (n == 16 + 60 && e[12] == 8 && e[13] == 6) {
            if (e[21] != 1 || memcmp(e + 38, router, 4) || memcmp(e + 22, us, 6) || gw32(e + 28)) bad("question for the router"); arps++; if (!one_for_us && !(helps && promisc == 1)) { put(2, std::vector<uint8_t>()); return; }
            std::vector<uint8_t> a(e, e + 60); memcpy(&a[0], us, 6); a[21] = 2; memcpy(&a[28], router, 4); memset(&a[38], 0, 4); frame_out(a); return; }
        if (n != 16 + 342 || e[12] != 8 || e[23] != 17 || e[37] != 67 || gw32(e + 278) != 0x63538263 || e[282] != 53 || e[284] != 1) { bad("not a question for an address"); return; }
        static const uint8_t m[6] = { 2, 0, 0, 0, 0, 1 }; if (memcmp(e + 6, m, 6) || memcmp(e + 70, m, 6) || e[0] != 0xFF) bad("addresses in the question");
        uint32_t sum = 0; for (int i = 14; i < 34; i += 2) sum += e[i] << 8 | e[i + 1]; while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16); if (sum != 0xFFFF) bad("check sum");
        dhcps++; std::vector<uint8_t> a(e, e + 342); std::vector<uint8_t> arp(60, 0); memset(&arp[0], 0xFF, 6); arp[12] = 8; arp[13] = 6; frame_out(arp);
        if (deaf_dhcp) return;
        if (e[52] & 0x80) memset(&a[0], 0xFF, 6); else memcpy(&a[0], m, 6);
        a[35] = 67; a[37] = 68; a[42] = 2; a[284] = 2; a[285] = 3; a[286] = 4; memcpy(&a[287], router, 4); a[291] = 255; if (!one_for_us && !(e[52] & 0x80)) return; std::vector<uint8_t> other = a; other[46] ^= 1; frame_out(other); CHECK(true); frame_out(a);
    }
    void got(const std::vector<uint8_t> &f) {
        if (f.size() >= 28 && f[4] != sent) bad("number of a frame"); sent++;
        if (f.size() >= 28 && f[5] == 2) { data_in(f); return; }
        if (f.size() < 28) { bad("short frame"); return; }
        unsigned n = f[0] | f[1] << 8; if ((n ^ (f[2] | f[3] << 8)) != 0xFFFF || n > f.size() || f[7] != 12 || f[5] != 0) { bad("frame header"); return; }
        uint32_t cmd = gw32(&f[12]), len = gw32(&f[16]), flags = gw32(&f[20]); if (std::min(len + 16, 1518u) + 12 != n) bad("length of a question");
        std::vector<uint8_t> a(f.begin() + 12, f.begin() + n); a.resize(16 + len); a[4] = f[16];
        std::string name((const char *) &f[28]); int err = 0; uint8_t *d = &a[16];
        if (cmd == 262 && name == "ver") strncpy((char *) d, "wl0: model version 4.218.248.18", len);
        else if (cmd == 262 && name == "cur_etheraddr") { static const uint8_t m[6] = { 2, 0, 0, 0, 0, 1 }; memcpy(d, m, 6); }
        else if (cmd == 2) radio = true;
        else if (cmd == 50) { if (!radio) err = -4; if (len != 64 || d[42] != 2 || gw32(d + 60)) bad("search"); searched = true; search_at = clock_us; put(1, std::vector<uint8_t>(90, 7));
            uint8_t was = mask[3]; mask[3] |= 4; event(26, 3, 0, 0); mask[3] = was; }
        else if (cmd == 51) { if (!searched || clock_us - search_at < 1000000 || busy-- > 0) err = -16; else { memset(d, 0, len); unsigned at = 12; for (int i = 0; i < 3; i++) { p32(d + at, 109); p32(d + at + 4, 128); d[at + 16] = i ? 0x11 : 1; d[at + 18] = 5 + i; memcpy(d + at + 19, "SECRETNAME", 10); d[at + 72] = 1 + 5 * i; int16_t s = -40 - 10 * i; memcpy(d + at + 78, &s, 2); at += 128; }
            unsigned n = 3; if (listed) { n = 4; uint8_t *b = d + at; const uint8_t rsn[22] = { 0x30, 20, 1, 0, 0, 0x0F, 0xAC, 2, 1, 0, 0, 0x0F, 0xAC, 4, 1, 0, 0, 0x0F, 0xAC, 2, 0, 0 }; const uint8_t wpa[24] = { 0xDD, 22, 0, 0x50, 0xF2, 1, 1, 0, 0, 0x50, 0xF2, 2, 1, 0, 0, 0x50, 0xF2, 2, 1, 0, 0, 0x50, 0xF2, 2 };
              unsigned l = open_net ? 3 : wants == 4 ? 27 : 25; p32(b, 108); p32(b + 4, 128 + l); b[16] = open_net ? 1 : 0x11; b[18] = ssid.size(); memcpy(b + 19, ssid.data(), ssid.size()); b[72] = 11; int16_t s = -50; memcpy(b + 78, &s, 2); b[116] = 128; p32(b + 120, l);
              b[128] = 0; b[129] = 1; b[130] = 'x'; if (!open_net) { if (wants == 4) memcpy(b + 131, wpa, 24); else memcpy(b + 131, rsn, 22); } at += 128 + l; }
            p32(d, at); p32(d + 4, 109); p32(d + 8, n); } }
        else if (cmd == 263) { iovars += name + " "; size_t z = name.size() + 1; if (name == "event_msgs" && len == z + 16) memcpy(mask, d + z, 16); else if (name == "sup_wpa" && len == z + 4) sup = gw32(d + z);
            else if (name == "sup_wpa2_eapver" || name == "sup_wpa_tmo" || name == "mpc" || name == "allmulti" || name == "bus:txglom") { if (len != z + 4) bad("length of a value"); else if (name == "mpc") mpc = gw32(d + z); } else err = -23; }
        else if (cmd == 10) promisc = gw32(d); else if (cmd == 20) infra = gw32(d); else if (cmd == 22) greeting = gw32(d); else if (cmd == 134) wsec = gw32(d); else if (cmd == 165) auth = gw32(d); else if (cmd == 86) { rest = gw32(d); if (rest && (rest != 2 || !on)) bad("sleep"); if (rest) rests_at = clock_us; } else if (cmd == 85) p32(d, rest);
        else if (cmd == 268) pmk.assign(d, d + len); else if (cmd == 52) on = false; else if (cmd == 127) p32(d, (uint32_t) -50); else if (cmd == 12) p32(d, 109);
        else if (cmd == 26) { joins++; if (len != 36 || infra != 1 || greeting != 0 || !radio) bad("order of joining");
            if (std::string((char *) d + 4, gw32(d)) != ssid) event(0, 3, 0, 0);
            else { event(3, 0, 0, 0); event(7, 0, 0, 0); event(16, 0, 0, 1); event(1, 0, 0, 0); event(0, 0, 0, 0); on = true; if (!open_net) { if (opens()) { if (!quiet_keys) event(46, 6, 0, 0); } else { event(46, 8, late_no ? 14 : 15, 0); event(6, 0, late_no ? 15 : 2, 0); on = false; } } } }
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
            if (!writing && blocks > 1) { reads++; bad("read of many blocks"); }
            if (size & 3) bad("not whole words"); if (!(w >> 16 & 0x20)) bad("no data flag"); if (((w >> 4) & 1) == (writing ? 1u : 0u)) bad("direction");
            if ((blocks > 1) != ((w >> 5) & 1)) bad("many blocks"); if (!(cccr[3] & (1 << fn))) bad("function is off");
            if ((cccr[7] & 3) != 2 || !(r[10] & 2)) bad("bus width");
            if (fn == 1 && !(reg1(0x1000E) & 0x40)) bad("no clock in the chip"); if (fn == 1 && !(address & 0x8000)) bad("not the window for words"); if (fn == 2 && (window != 0x18000000 || address != 0x8000 || up != writing)) bad("address of a frame");
            active = true; moved = 0; fifo.clear(); at = 0;
            if (!writing) for (unsigned i = 0; i < size * blocks; i += 4) { uint32_t v = 0; if (fn == 1) v = chip_read(window | ((address & 0x7FFF) + i)); else v = next(); uint8_t b[4]; p32(b, v); fifo.insert(fifo.end(), b, b + 4); }
            ints |= writing ? 0x10 : 0x20; break; }
        default: bad("unknown command");
        }
    }
    uint32_t next() { if (frame.empty() || taken >= frame.size()) { frame.clear(); taken = 0; if (out.empty()) return 0; frame = out.front(); out.erase(out.begin()); while (frame.size() & 3 || frame.size() < 64) frame.push_back(0); } uint32_t v = gw32(&frame[taken]); taken += 4; return v; }
    int line_is = 0; bool deaf_line = false;                             // the interrupt line of the card: 0 as it should be, 1 always up, -1 never; and does the controller pass it on
    bool line() { return (r[13] & 0x100) && (cccr[4] & 7) == 7 && (line_is ? line_is > 0 : (intstatus & 0x200000F0) != 0); }
    uint32_t rd(unsigned o) {
        if (o == 0x20) { if (!active || writing || at + 4 > fifo.size()) { bad("read without data"); return 0; } uint32_t v = gw32(&fifo[at]); at += 4; step(); return v; }
        if (o == 0x24) return active ? 2 : 0; if (o == 0x30) return ints | (line() ? 0x100 : 0); if (o == 0x2C) return r[11] | (r[11] & 1 ? 2 : 0);
        return r[o / 4];
    }
    void step() { if (at % size == 0) { if (++moved == blocks) { active = false; ints |= 2; if (writing) finish(); } else ints |= writing ? 0x10 : 0x20; } }
    void finish() { if (fn == 1) for (unsigned i = 0; i < fifo.size(); i += 4) chip_write(window | ((address & 0x7FFF) + i), gw32(&fifo[i])); else got(fifo); }
    void wr(unsigned o, uint32_t v) {
        switch (o) {
        case 0x20: if (!active || !writing) { bad("write without a transfer"); return; } { uint8_t b[4]; p32(b, v); fifo.insert(fifo.end(), b, b + 4); at += 4; step(); } return;
        case 0x30: ints &= ~v; return;
        case 0x2C: if (v >> 26 & 1) active = false; r[11] = v & 0xFFFFFF; if (v >> 24 & 1) r[11] = 0; return;
        case 0x0C: if (active) bad("command during a transfer"); command(v); return;
        default: r[o / 4] = v;
        }
    }
};
static uint32_t gw_rd32(unsigned o) { return M->rd(o); }
static void gw_wr32(unsigned o, uint32_t v) { M->wr(o, v); }
static void gw_us(unsigned us) { clock_us += us; }
static uint32_t gw_now(void) { return (uint32_t) clock_us; }
static void gw_log(const char *f, ...) { char b[600]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); text += b; }

// iOS: frames that wait to be sent and those that came
static std::vector<std::vector<uint8_t>> waiting; static size_t went, came; static long rests; static bool wrong_frame;
static std::vector<uint8_t> ios_frame(unsigned i) { std::vector<uint8_t> f(14 + (i * 97) % 1501); for (size_t k = 0; k < f.size(); k++) f[k] = i * 31 + k; memset(&f[0], 0x44, 6); f[0] = 2; static const uint8_t m[6] = { 2, 0, 0, 0, 0, 1 }; memcpy(&f[6], m, 6); f[12] = 8; f[13] = 0; return f; }
static unsigned gw_frame_out(uint8_t *f, unsigned size) { if (went >= waiting.size()) return 0; std::vector<uint8_t> &w = waiting[went++]; if (w.size() > size) wrong_frame = true; memcpy(f, w.data(), w.size()); return w.size(); }
static void gw_frame_in(const uint8_t *f, unsigned n) { if (came >= waiting.size() || n != waiting[came].size() || memcmp(f + 12, &waiting[came][12], n - 12)) wrong_frame = true; came++; }
static int inject;
static int gw_stop(void) { return stop_after && came >= stop_after; }
// A rest: ends at once when iOS has a frame, early when the card calls and the controller passes that on. "inject" frames of the network arrive in the middle of a rest.
static int gw_rest(unsigned ms, int card)
{
    rests++;
    if (went < waiting.size()) { clock_us += 10; return 0; }
    if (card && M->line() && !M->deaf_line) { clock_us += 20; return 1; }
    if (inject > 0 && came == went) {
        clock_us += ms * 500; ms -= ms / 2; inject--; std::vector<uint8_t> f = ios_frame(went); waiting.push_back(f); went++; memcpy(&f[6], "\x02Router", 6); static const uint8_t us[6] = { 2, 0, 0, 0, 0, 1 }; memcpy(&f[0], us, 6); M->frame_out(f);
        if (inject % 7 == 3) M->intstatus |= 0x20000000;               // the chip has woken up, too
        if (card && M->line() && !M->deaf_line) return 1;
    }
    clock_us += ms * 1000;
    if (inject <= 0 && came == went && rests > (card ? 50 : 3000)) { rests = 0; M->event(16, 0, 0, 0); if (card && M->line() && !M->deaf_line) return 1; }
    return 0;
}

static std::vector<uint8_t> fw, nv, listing; static bool again;
static int all(GW *g, unsigned *found, std::string *version)
{
    uint8_t d[8000]; int what = 0, r;
    memset(g, 0, sizeof *g); *found = 0; g->gap = 100; g->reset_first = again; g->busy7 = again;
    if ((r = gw_identify(g)) || (r = gw_start(g, fw.data(), fw.size(), nv.data(), nv.size())) || (r = gw_ask_name(g, "ver", d, 256, &what))) return r;
    d[255] = 0; *version = (char *) d;
    if ((r = gw_ask_name(g, "nonsense", d, 32, &what))) return r;
    CHECK(what == -23);
    r = gw_scan(g, d, sizeof d, found);
    listing.assign(d, d + sizeof d);
    return r;
}

// joins as the kernel does; returns what gw_connect returns
static void fill(const std::string &t0, GWNet *n)         // "name\npassword"
{
    std::string t; for (char c : t0) if (c != '\r') t += c;
    while (!t.empty() && t.back() == '\n') t.pop_back();
    size_t k = t.find('\n'); std::string a = t.substr(0, k), b = k == std::string::npos ? "" : t.substr(k + 1);
    memset(n, 0, sizeof *n); memcpy(n->name, a.data(), a.size()); memcpy(n->password, b.data(), b.size()); n->name_length = a.size(); n->password_length = b.size();
}
static int join(Model &m, GW *g, const char *file, unsigned *offered)
{
    unsigned found; std::string version; GWNet net; unsigned joined = 9; m.firmware = fw; m.settings = nv; M = &m; *offered = 9;
    int r = all(g, &found, &version); if (r) return r;
    uint8_t mac[6] = { 2, 0, 0, 0, 0, 1 }; memcpy(g->mac, mac, 6); text.clear();
    fill(file, &net);
    r = gw_connect(g, listing.data(), listing.size(), &net, offered, &joined); CHECK((joined > 0) == m.on);
    CHECK(text.find("SECRET") == std::string::npos && text.find("MyNet") == std::string::npos && text.find("horse") == std::string::npos && text.find("wrong pass") == std::string::npos);
    std::string all_((char *) g, sizeof *g); CHECK(all_.find("horse") == std::string::npos);
    return r;
}
static std::string hex(const uint8_t *p, unsigned n) { std::string s; char b[3]; while (n--) { snprintf(b, 3, "%02x", *p++); s += b; } return s; }

static void joining(bool show)
{
    static GW g; unsigned offered; GWNet n; uint8_t key[32]; using std::string;
    // the examples of IEEE 802.11i, annex H.4
    fill("IEEE\npassword", &n); gw_key(&n, key); CHECK(hex(key, 32) == "f42c6fc52df0ebef9ebb4b90b38a5f902e83fe1b135a70e23aed762e9710a12e");
    fill("ThisIsASSID\nThisIsAPassword", &n); gw_key(&n, key); CHECK(hex(key, 32) == "0dc0d6eb90555ed6419756b9a15ec3e3209b63df707dd508d14581f8982721af");
    const char *file = "MyNet 5\r\ncorrect horse\r\n";
    for (int bdc = 1; bdc < 3; bdc++) { Model m; m.bdc = bdc; CHECK(join(m, &g, file, &offered) == GW_OK && offered == 1); CHECK(m.breach == 0 && m.joins == 1 && m.dhcps == 1 && g.bdc == bdc); CHECK(g.to_us == 5 && g.to_all == 3 && g.arps == 5 && m.arps == 5); CHECK(text.find("router: 5 answers") != string::npos);
      CHECK(text.find("channel 11, -50 dBm, closed, WPA2, AES, password\n") != string::npos); CHECK(text.find("event 46 (keys), status 6") != string::npos); CHECK(text.find("speed 54.5") != string::npos); if (show && bdc == 1) printf("%s", text.c_str()); }
    { Model m; m.only_key = true; CHECK(join(m, &g, file, &offered) == GW_OK && offered == 1 && m.joins == 2 && !g.bad_key && m.breach == 0); }       // the firmware cannot make the key itself
    { Model m; m.quiet_keys = true; CHECK(join(m, &g, file, &offered) == GW_OK && offered == 1 && m.joins == 1 && m.breach == 0); CHECK(text.find("no word about the keys") != string::npos); }
    { Model m; m.wants = 4; m.wants_tkip = true; CHECK(join(m, &g, file, &offered) == GW_OK && offered == 1 && m.joins == 1 && m.breach == 0); CHECK(text.find("closed, WPA, TKIP, password") != string::npos); }
    { Model m; m.listed = false; CHECK(join(m, &g, file, &offered) == GW_OK && offered == 1 && m.joins == 1 && m.breach == 0); CHECK(text.find("not in the list") != string::npos); }
    { Model m; m.open_net = true; CHECK(join(m, &g, "MyNet 5", &offered) == GW_OK && offered == 1 && m.joins == 1 && m.breach == 0); }
    { Model m; m.late_no = true; CHECK(join(m, &g, "MyNet 5\nwrong password", &offered) == GW_OK && offered == 0 && m.joins == 2 && g.bad_key && !g.linked && m.breach == 0); CHECK(text.find("the key is wrong") != string::npos); }      // as the phone saw it (0152)
    unsigned long long t = clock_us;
    { Model m; CHECK(join(m, &g, "MyNet 5\nwrong password", &offered) == GW_OK && offered == 0 && m.joins == 2 && g.bad_key && m.breach == 0 && m.dhcps == 0); CHECK(text.find("refused") != string::npos); if (show) printf("%s", text.c_str()); }
    { Model m; CHECK(join(m, &g, "Other\ncorrect horse", &offered) == GW_OK && offered == 0 && m.joins == 3 && !g.bad_key && m.breach == 0); CHECK(text.find("not in the list") != string::npos); }
    { Model m; m.deaf_dhcp = true; CHECK(join(m, &g, file, &offered) == GW_OK && offered == 0 && m.joins == 1 && m.dhcps == 4 && m.breach == 0); }
    CHECK(clock_us - t < 120000000ull);
    { Model m; m.one_for_us = false; CHECK(join(m, &g, file, &offered) == GW_OK && offered == 1 && m.dhcps == 1 && m.arps == 10 && m.promisc == 1 && m.breach == 0); CHECK(text.find("router: 0 answers") != string::npos); }
    { Model m; m.one_for_us = false; m.helps = true; CHECK(join(m, &g, file, &offered) == GW_OK && m.arps == 10 && g.arps == 5 && m.promisc == 1 && m.breach == 0); }
    { Model m; CHECK(join(m, &g, file, &offered) == GW_OK && m.promisc == 0 && m.arps == 5); }
    for (int bdc = 1; bdc < 3; bdc++) {                                 // frames both ways, until the network ends it
        Model m; m.bdc = bdc; CHECK(join(m, &g, file, &offered) == GW_OK && offered == 1); waiting.clear(); went = came = 0; rests = 0; wrong_frame = false; m.serving = true;
        for (unsigned i = 0; i < 2000; i++) waiting.push_back(ios_frame(i));
        unsigned long long t0 = clock_us; text.clear(); CHECK(gw_serve(&g) == GW_OK); CHECK(went == 2000 && came == 2000 && !wrong_frame && m.breach == 0 && g.bad == 0); CHECK(!g.open && !g.linked);
        CHECK(text.find("the network ended it") != string::npos && text.find("2000 out") != string::npos); CHECK(clock_us - t0 < 60000000ull); if (show && bdc == 1) printf("%s", text.c_str()); }
    { Model m; CHECK(join(m, &g, file, &offered) == GW_OK); waiting.clear(); went = came = 0; for (unsigned i = 0; i < 400; i++) waiting.push_back(ios_frame(i)); m.serving = true; rests = 0; wrong_frame = false;       // one command fails in between
      m.spoil = m.commands + 700; m.kind = 1; CHECK(gw_serve(&g) == GW_OK); CHECK(went == 400 && m.breach == 0); }
    // iOS wants out: the traffic ends, the chip leaves and can join again; the signal is measured meanwhile
    { Model m; CHECK(join(m, &g, file, &offered) == GW_OK); waiting.clear(); went = came = 0; rests = 0; wrong_frame = false; inject = 300; m.serving = true; text.clear(); stop_after = 200; signals = 0; g.measure = 1;
      CHECK(gw_serve(&g) == GW_OK); CHECK(came >= 200 && came < 210 && g.linked && !wrong_frame && m.breach == 0 && g.bad == 0); CHECK(text.find("iOS wants it so") != string::npos); CHECK(signals >= 1 && signal_dbm == -50);
      stop_after = 0; inject = 0; CHECK(gw_leave(&g) == GW_OK); CHECK(!g.linked && !g.keyed && !m.on && m.breach == 0); }
    // the radio rests (D-073): 5 s after joining, not before; fully on again for joining; not at all if it is told so or if it makes connections break
    for (int k = 0; k < 3; k++) {
        Model m; gw_torn = k == 2 ? 3 : 0; CHECK(join(m, &g, file, &offered) == GW_OK && m.rest == 0 && m.mpc == 0); g.no_rest = k == 1;
        waiting.clear(); went = came = 0; rests = 0; wrong_frame = false; inject = 300; m.serving = true; text.clear(); unsigned long long t0 = clock_us;
        CHECK(gw_serve(&g) == GW_OK && came == 300 && went == 300 && !wrong_frame && m.breach == 0 && g.bad == 0); inject = 0;
        if (k == 0) { CHECK(m.rest == 2 && m.mpc == 1 && g.resting && m.rests_at - t0 >= 5000000ull && m.rests_at - t0 < 5500000ull); CHECK(text.find("the radio rests between the frames: mode 2, answer 0") != string::npos); }
        else { CHECK(m.rest == 0 && m.mpc == 0 && !g.resting); CHECK(text.find("the radio stays on") != string::npos && (text.find("three connections") != string::npos) == (k == 2)); }
    }
    { Model m; gw_torn = 0; CHECK(join(m, &g, file, &offered) == GW_OK); for (unsigned i = 1; i <= 2; i++) {      // breaks soon: counted; ended by the word of iOS: not
        waiting.clear(); went = came = 0; rests = 0; inject = 60; m.serving = true; stop_after = i == 2 ? 50 : 0; g.linked = 1; CHECK(gw_serve(&g) == GW_OK && g.resting && gw_torn == 1); }
      stop_after = 0; inject = 0; CHECK(gw_leave(&g) == GW_OK && m.mpc == 1 && m.breach == 0); }
    { Model m; CHECK(join(m, &g, "MyNet 5\nwrong password", &offered) == GW_OK && offered == 0 && m.mpc == 1 && m.breach == 0); }
    // waiting for the interrupt of the card, with everything that can be wrong with it
    for (int k = 0; k < 6; k++) {
        Model m; CHECK(join(m, &g, file, &offered) == GW_OK); waiting.clear(); went = came = 0; rests = 0; wrong_frame = false; inject = 300; m.serving = true; text.clear();
        if (k == 1) m.deaf_line = true; if (k == 2) m.line_is = -1; if (k == 3) m.line_is = 1; if (k == 4) g.polled = 1; if (k == 5) m.intstatus |= 0x20000000;
        unsigned long long t0 = clock_us; long c0 = m.commands; CHECK(gw_serve(&g) == GW_OK); uint32_t s_ = (clock_us - t0) / 1000000;
        CHECK(came == 300 && went == 300 && !wrong_frame && m.breach == 0 && g.bad == 0 && inject == 0); inject = 0;
        if (show) printf("interrupt test %d: %u s, %ld commands, %u looks, %u calls, %u for nothing, %u late, %u unheard, %s\n", k, s_, m.commands - c0, g.looks, g.calls, g.empty, g.late, g.deaf, g.polled ? "polled" : "waiting");
        if (k == 0 || k == 5) { CHECK(!g.polled && g.calls >= 299 && g.late == 0 && g.deaf == 0 && g.empty <= 3); CHECK(g.looks < 300 * 2 + s_ * 6 + 20); CHECK(text.find("waiting for the interrupt") != string::npos && text.find("back to looking") == string::npos); }
        if (k == 1) { CHECK(g.polled && g.calls == 0 && g.deaf == 3); CHECK(text.find("the interrupt does not come") != string::npos); }
        if (k == 2) { CHECK(g.polled && g.calls == 0 && g.late == 3); CHECK(text.find("without a word") != string::npos); }
        if (k == 3) { CHECK(g.polled && g.empty >= 1000); CHECK(text.find("calls for nothing") != string::npos); }
        if (k == 4) { CHECK(g.calls == 0 && g.late == 0 && g.deaf == 0); CHECK(text.find("looking all the time") != string::npos); }
    }
    { Model m; CHECK(join(m, &g, file, &offered) == GW_OK); m.absent = true; m.serving = true; waiting.clear(); went = came = 0; CHECK(gw_serve(&g) != GW_OK); CHECK(text.find("does not answer") != string::npos); }        // the chip is gone
    { Model m; m.firmware = fw; m.settings = nv; M = &m; unsigned f; string v; CHECK(all(&g, &f, &v) == GW_OK); m.no_credit = true; m.put(1, std::vector<uint8_t>(20, 0x10)); CHECK(gw_listen(&g) == GW_OK); uint8_t d[4]; int w; CHECK(gw_ask(&g, 1, 0, d, 4, &w) == GW_BUSY); CHECK(m.breach == 0); }
}

int main(int argc, char **argv)
{
    static GW g; unsigned found; std::string version;
    srand(1); fw.resize(249467); for (auto &b : fw) b = rand(); nv.resize(700); for (auto &b : nv) b = rand();
    { Model m; m.firmware = fw; m.settings = nv; M = &m; int r = all(&g, &found, &version);
      CHECK(r == GW_OK); CHECK(found == 4); CHECK(version == "wl0: model version 4.218.248.18"); CHECK(m.breach == 0); CHECK(g.bad == 0); CHECK(g.events >= 4);
      CHECK(text.find("SECRET") == std::string::npos); CHECK(text.find("channel 11, -60 dBm") != std::string::npos);
      CHECK(text.find("event 26 (search), status 3, reason 0") != std::string::npos); CHECK(m.reads == 0);
      long healed = 0, stopped = 0, n = m.commands;
      if (argc > 1) printf("%s%d, step %u, %ld commands, %llu ms\n", text.c_str(), r, g.step, m.commands, clock_us / 1000);
      // every kind of command failing once: an error or a recovery, never a hang or a breach
      for (long i = 1; i < n; i += i < 400 || i > n - 700 ? 1 : 97) for (int k = 0; k < 2; k++) {
          Model x; x.firmware = fw; x.settings = nv; x.spoil = i; x.kind = k; M = &x; unsigned long long t = clock_us;
          int q = all(&g, &found, &version);
          CHECK(clock_us - t < 60000000ull); CHECK(x.breach == 0);
          if (i == 1) CHECK(q == GW_OK && found == 4);          // the answer to command 0 does not matter
          else if (q == GW_OK) { CHECK(found == 4); CHECK(g.repeats == 1); healed++; }
          else { CHECK(q == GW_TIMEOUT || q == GW_BUS_ERROR); CHECK(g.step != 0); CHECK(x.commands <= i + 1); stopped++; }       // at once; one more to abort
      }
      printf("one command fails: %ld times repeated and good, %ld times stopped with an error\n", healed, stopped); CHECK(healed > 0 && stopped > 0); }
    for (int k = 4; k < 8; k += 3) { Model m; m.firmware = fw; m.settings = nv; m.busy = k; M = &m; int r = all(&g, &found, &version);        // still searching
      CHECK(k == 4 ? r == GW_OK && found == 4 : r == GW_FIRMWARE && g.step == 42); CHECK(m.breach == 0); }
    { Model m; M = &m; static uint8_t a[5000], b[5000]; memset(&g, 0, sizeof g);      // across the border of a window
      CHECK(gw_identify(&g) == GW_OK); m.low[1] = 0x10000; for (auto &x : a) x = rand();
      CHECK(gw_memory(&g, 1, 0xFF04, a, sizeof a) == GW_OK && !memcmp(&m.ram[0xFF04], a, sizeof a)); CHECK(gw_memory(&g, 0, 0xFF04, b, sizeof b) == GW_OK && !memcmp(a, b, sizeof a)); CHECK(m.breach == 0); }
    for (int d = 1; d < 6; d++) for (int w = 0; w < 2; w++) {                             // the first questions after command 7 are not answered
      Model m; m.firmware = fw; m.settings = nv; m.deaf = d; M = &m; again = w; int r = all(&g, &found, &version); again = false; text.clear();
      if (d < 4) { CHECK(r == GW_OK && found == 4 && g.repeats == (unsigned) d); } else { CHECK(r == GW_TIMEOUT && g.step == 5); gw_history(&g); CHECK(text.find("CMD7 00010000 -> answer") != std::string::npos); }
      CHECK(m.breach == 0); if (argc > 1 && d == 5 && w) printf("%s", text.c_str()); }
    { Model m; m.absent = true; M = &m; CHECK(all(&g, &found, &version) == GW_TIMEOUT); CHECK(g.step == 2); CHECK(m.breach == 0); }
    { Model m; m.number = 0x00024330; M = &m; CHECK(all(&g, &found, &version) == GW_WRONG); CHECK(g.step == 10); }
    { Model m; m.firmware = fw; m.settings = nv; m.dead = true; M = &m; CHECK(all(&g, &found, &version) == GW_TIMEOUT); CHECK(g.step == 26); }
    joining(argc > 1);
    printf("wifi-test: %ld checks, %ld failed\n", checks, failed);
    return failed != 0;
}
