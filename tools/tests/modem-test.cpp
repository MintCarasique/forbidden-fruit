// Host test of what is said to the modem (galaxys_modem.h out of the patches), against a pretend modem that has the shared memory only
// while the word for it says so, and takes and gives in pieces by chance. Built by modem-test.sh.
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <string>
#include <vector>
typedef std::vector<uint8_t> Bytes;
static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; if (failed < 30) printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)
static std::string logged;
static void gmd_log(const char *f, ...) __attribute__((format(printf, 1, 2)));
static void gmd_log(const char *f, ...) { char t[600]; va_list a; va_start(a, f); int n = vsnprintf(t, sizeof t, f, a); va_end(a); CHECK(n < 420); logged += t; }

/* the memory, the two words, the serial line */
static std::vector<uint32_t> mem(0x1000000 / 4);
static bool ours = true, guarded = false;    // guarded: nobody may touch the memory while it is the other's
static std::deque<uint32_t> to_us, to_it; static uint32_t foreign;
static uint32_t gmd_rd(uint32_t at)
{
    if (at & 3 || at >= 0x1000000) { CHECK(!"address"); return 0; }
    if (at == 0xFFF800) return ours;
    if (at == 0xFFF820) { if (to_us.empty()) return 0; uint32_t v = to_us.front(); to_us.pop_front(); return v; }
    if (at == 0xFFF8C0) return !to_it.empty();
    if (guarded && !ours) ++foreign;
    return mem[at / 4];
}
static void gmd_wr(uint32_t at, uint32_t v)
{
    if (at & 3 || at >= 0x1000000) { CHECK(!"address"); return; }
    if (at == 0xFFF800) { CHECK(v == 0); ours = false; return; }
    if (at == 0xFFF840) { to_it.push_back(v); return; }
    if (guarded && !ours) ++foreign;
    mem[at / 4] = v;
}
static bool gmd_mail(void) { return !to_us.empty(); }
static void modem_words(void);
static void gmd_pause(void) { modem_words(); }
static std::deque<int> line; static Bytes line_out; static unsigned rom_deaf, calls; static bool rom_noise, rom_likes;
static void gmd_line_out(const uint8_t *d, uint32_t n)      /* the ROM: answers the first call that it hears, and the loader when it has all of it */
{
    line_out.insert(line_out.end(), d, d + n);
    if (n == 2) { ++calls; if (calls == rom_deaf + 1) { line.push_back(0xF0); line.push_back(0x0C); } else if (calls <= rom_deaf && rom_noise) line.push_back(0); }
    else if (line_out.size() == calls * 2 + 3 + 0x5000 + 1) { line.push_back(0x55); if (rom_likes) line.push_back(1); }
}
static int gmd_line_in(uint32_t) { if (line.empty()) return -1; int c = line.front(); line.pop_front(); return c; }
#include "galaxys_hide.h"
#include "galaxys_modem.h"

/* ---- the modem ---- */
static GMd g; static uint32_t now = 1;
static bool wants, alive; static unsigned starts, ends, acks[3]; 
static Bytes got[3]; static Bytes send_[3];             // bytes out of our rings; frames that wait for the other three
static uint32_t &w(uint32_t at) { return mem[at / 4]; }
static uint8_t byte(uint32_t at) { return mem[at / 4] >> 8 * (at & 3); }
static void put(uint32_t at, uint8_t v) { mem[at / 4] = (mem[at / 4] & ~(255U << 8 * (at & 3))) | (uint32_t) v << 8 * (at & 3); }
static void modem_words(void)
{
    while (!to_it.empty()) {
        const uint32_t v = to_it.front(); to_it.pop_front();
        if (v == 0x45674567) { ++starts; continue; }
        if (!(v & 0x80)) continue;
        if (!(v & 0x40)) { if (v & 8) ++acks[0]; if (v & 4) ++acks[1]; if (v & 0x200) ++acks[2]; continue; }
        if ((v & 15) == 2) { ++ends; CHECK(v == 0x11C2); }
        if ((v & 15) == 13) wants = true;
        if ((v & 15) == 14) CHECK(!ours || !alive);
    }
}
static void frame(int ring, const Bytes &head, const Bytes &d) { Bytes &b = send_[ring]; b.push_back(0x7F); b.insert(b.end(), head.begin(), head.end()); b.insert(b.end(), d.begin(), d.end()); b.push_back(0x7E); }
static Bytes le(uint32_t v, int n) { Bytes b; for (int i = 0; i < n; ++i) b.push_back(v >> 8 * i); return b; }
static Bytes operator+(Bytes a, const Bytes &b) { a.insert(a.end(), b.begin(), b.end()); return a; }
static void ipc(uint16_t what, uint8_t kind, const Bytes &d, uint8_t answers = 0, uint32_t cut = 0)
{
    Bytes m = le(7 + d.size(), 2) + Bytes{ 1, answers, (uint8_t) (what >> 8), (uint8_t) what, kind } + d;
    if (cut) { Bytes a(m.begin(), m.begin() + cut), b(m.begin() + cut, m.end()); frame(0, le(a.size() + 3, 2) + Bytes{ 0x80 }, a); frame(0, le(b.size() + 3, 2) + Bytes{ 0 }, b); }
    else frame(0, le(m.size() + 3, 2) + Bytes{ 0 }, m);
}
static void raw(uint8_t channel, const Bytes &d) { frame(1, le(d.size() + 6, 4) + Bytes{ channel, 0 }, d); }
static void rfs(uint8_t cmd, uint8_t id, const Bytes &d) { frame(2, le(d.size() + 6, 4) + Bytes{ cmd, id }, d); }
static Bytes text(const std::string &s) { return Bytes(s.begin(), s.end()); }
/* the modem at work with the memory: takes what we wrote, writes whole frames as far as there is room, gives it back */
static const uint32_t size_[3] = { 0x1000, 0x100000, 0x100000 }, from_ap[3] = { 0xFE000, 0x100000, 0x300000 }, to_ap[3] = { 0xFF000, 0x200000, 0x400000 };
static void modem_turn(void)
{
    modem_words();
    if (!alive || ours) return;
    uint32_t bits = 0;
    for (int r = 0; r < 3; ++r) {
        uint32_t &head = w(0x10 + 16 * r), &tail = w(0x14 + 16 * r), &ihead = w(0x18 + 16 * r), &itail = w(0x1C + 16 * r);
        CHECK(head < size_[r] && tail < size_[r] && ihead < size_[r] && itail < size_[r]);
        while (tail != head) { got[r].push_back(byte(from_ap[r] + tail)); tail = (tail + 1) % size_[r]; }
        while (!send_[r].empty()) {
            uint32_t n = (r ? send_[r][1] | send_[r][2] << 8 | send_[r][3] << 16 : send_[r][1] | send_[r][2] << 8) + 2;
            if (((itail - ihead - 1) & (size_[r] - 1)) < n) { bits |= r == 0 ? 0x20 : r == 1 ? 0x10 : 0x400; break; }
            for (uint32_t i = 0; i < n; ++i) { put(to_ap[r] + ihead, send_[r][i]); ihead = (ihead + 1) % size_[r]; }
            send_[r].erase(send_[r].begin(), send_[r].begin() + n); bits |= r == 0 ? 2 : r == 1 ? 1 : 0x100;
        }
    }
    if (bits || wants) { ours = true; wants = false; to_us.push_back(bits ? 0x80 | bits : 0xCE); }
}
/* what it does with what it got: one whole frame of a ring, or nothing */
static Bytes take(int r)
{
    Bytes &b = got[r];
    if (b.size() < 5) return {};
    CHECK(b[0] == 0x7F);
    uint32_t n = (r ? b[1] | b[2] << 8 | b[3] << 16 : b[1] | b[2] << 8) + 2;
    if (b.size() < n) return {};
    CHECK(b[n - 1] == 0x7E);
    Bytes f(b.begin(), b.begin() + n); b.erase(b.begin(), b.begin() + n); return f;
}
static void run(unsigned steps, unsigned ms = 5) { for (unsigned i = 0; i < steps; ++i) { if (rand() % 2) modem_turn(); if (!ours && alive && !(rand() % 30)) wants = true; if (ours && alive && !(rand() % 9) && (!send_[0].empty() || !send_[1].empty() || !send_[2].empty())) to_us.push_back(0xCD); gmd_step(&g, now); if (g.mode) gmd_interview(&g, now); now += ms; } }
static uint8_t nv[GMD_NV]; static Bytes nv_was;
static void fresh(void)
{
    memset(&g, 0, sizeof g); g.nv = nv; g.hwrev = 8; for (auto &b : nv) b = rand(); nv_was.assign(nv, nv + GMD_NV);
    ours = true; guarded = false; foreign = 0; alive = wants = false; starts = ends = 0; acks[0] = acks[1] = acks[2] = 0; to_us.clear(); to_it.clear(); logged.clear();
    for (int r = 0; r < 3; ++r) { got[r].clear(); send_[r].clear(); }
    for (unsigned i = 0; i < 16; ++i) mem[i] = rand();
}
static void begin(void)
{
    fresh(); to_us.push_back(GMD_SBL_DONE); gmd_step(&g, now); CHECK(g.boot_word == GMD_SBL_DONE && !g.talking);
    gmd_wr(GMD_SEM, 0); gmd_tell(&g, GMD_BINARY_LOAD); modem_words(); CHECK(starts == 1); guarded = true;
    ours = true; to_us.push_back(GMD_BINARY_DONE); gmd_step(&g, now); CHECK(g.boot_word == GMD_BINARY_DONE && !g.clear);
    for (unsigned i = 4; i < 16; ++i) CHECK(mem[i] == 0);
    to_us.push_back(0xC8); gmd_step(&g, now); modem_words(); CHECK(g.talking && ends == 1); alive = true;
}
int main()
{
    srand(1);
    /* the memory in words, at any place and length */
    for (int i = 0; i < 4000; ++i) {
        uint32_t at = 0x1000 + rand() % 64, n = rand() % 50; Bytes a(n), b(n), all(256);
        for (int k = 0; k < 128; ++k) put(0xF80 + k * 2, k); for (int k = 0; k < 256; ++k) all[k] = byte(0xF80 + k);
        for (auto &x : a) x = rand();
        gmd_put(at, a.data(), n); gmd_get(at, b.data(), n); bool good = a == b;
        for (int k = 0; k < 256; ++k) { uint32_t p = 0xF80 + k; if (p >= at && p < at + n) good &= byte(p) == a[p - at]; else good &= byte(p) == all[k]; }
        CHECK(good);
    }
    /* the ROM */
    Bytes loader(GMD_LOADER); uint8_t sum = 0; for (auto &b : loader) { b = rand(); sum ^= b; }
    for (int round = 0; round < 6; ++round) {
        line.clear(); line_out.clear(); calls = 0; rom_deaf = round == 5 ? 500 : round * 3; rom_noise = round & 1; rom_likes = round != 4;
        const bool patient = round == 2, ok = gmd_loader(loader.data(), GMD_LOADER, patient);
        CHECK(ok == (round < 4)); CHECK(calls == (patient || round == 5 ? 20U : round * 3U + 1));
        if (round == 5) { CHECK(line_out.size() == 40); continue; }
        const uint8_t *p = &line_out[calls * 2];
        CHECK(line_out.size() == calls * 2 + 3 + GMD_LOADER + 1 && p[0] == 0x30 && p[1] == 0 && p[2] == 0x50 && !memcmp(p + 3, loader.data(), GMD_LOADER) && line_out.back() == sum);
    }
    /* numbers of people do not reach the log */
    char t[200]; auto hide = [&](const char *s) { gmd_hide(t, sizeof t, s, strlen(s)); return std::string(t); };
    CHECK(hide("AT+CGSN\r\r\n123456789012345\r\n\r\nOK\r\n") == "AT+CGSN|||#||||OK||"); CHECK(hide("+CREG: 2,1,\"00A5\",\"01A2B3\"") == "+CREG: 2,1,\"#\",\"#\"");
    CHECK(hide("+CSCA: \"+15550123456\",145") == "+CSCA: \"+#\",145"); CHECK(hide("+COPS: 0,0,\"X\",2") == "+COPS: 0,0,\"X\",2"); CHECK(hide("\x01z\xff") == ".z.");
    gmd_hide(t, 40, std::string(500, 'a').c_str(), 500); CHECK(strlen(t) < 40);
    CHECK(gmd_ended("\r\nOK\r\n", 6) && gmd_ended("x\r\n+CME ERROR: 10\r\n", 18) && !gmd_ended("\r\nOK", 4) && !gmd_ended("NOK\r\n", 5) && !gmd_ended("", 0) && !gmd_ended("\r\n\r\n", 4));

    /* the start, then settings read and written in every size, messages whole and in pieces, all by chance */
    begin();
    for (int i = 0; i < 400; ++i) {
        uint32_t at = rand() % GMD_NV, n = 1 + rand() % (i % 40 ? 5000 : 300000); if (n > GMD_NV - at) n = GMD_NV - at;
        if (i % 3 == 0) { Bytes d(n); for (auto &b : d) b = rand(); std::copy(d.begin(), d.end(), nv_was.begin() + at); rfs(2, i, le(at, 4) + le(n, 4) + d); } else rfs(1, i, le(at, 4) + le(n, 4));
        for (int k = 0; k < 3; ++k) { Bytes d(rand() % 900); for (auto &b : d) b = rand(); ipc(0x0900 + k, 2, d, 0, rand() % 2 ? 1 + rand() % (6 + d.size()) : 0); }
        Bytes f; for (int tries = 0; tries < 3000 && (f = take(2)).empty(); ++tries) run(1);
        CHECK(f.size() >= 17 && f[5] == (i % 3 ? 1 : 2) && f[6] == (uint8_t) i && f[7] == 1 && !memcmp(&f[8], (le(at, 4) + le(n, 4)).data(), 8));
        if (i % 3) CHECK(f.size() == 17 + n && !memcmp(&f[16], &nv_was[at], n)); else CHECK(f.size() == 17 && !memcmp(nv + at, &nv_was[at], n));
    }
    for (int i = 0; i < 12; ++i) ipc(0x0900, 2, Bytes(1000)); /* more than fits */
    run(3000); CHECK(!memcmp(nv, nv_was.data(), GMD_NV)); CHECK(g.answers == 1212 && !g.purged && !g.odd && !foreign); CHECK(g.nv_writes == 134 && g.nv_reads == 266); CHECK(acks[0] > 0);
    /* settings beyond the end, and files */
    for (auto p : { std::pair<uint32_t, uint32_t>(GMD_NV, 1), { 0, GMD_NV + 1 }, { GMD_NV - 4, 5 }, { 0xFFFFFFF0, 0x20 }, { 5, 0 } }) { rfs(1, 9, le(p.first, 4) + le(p.second, 4)); Bytes f; while ((f = take(2)).empty()) run(1); CHECK(f.size() == 17 && f[7] == 0); }
    rfs(2, 9, le(0, 4) + le(100, 4) + Bytes(20)); { Bytes f; while ((f = take(2)).empty()) run(1); CHECK(f[7] == 0); CHECK(!memcmp(nv, nv_was.data(), GMD_NV)); }
    rfs(5, 9, text("/x")); { Bytes f; while ((f = take(2)).empty()) run(1); CHECK(f.size() == 16 && f[5] == 5 && !memcmp(&f[7], "\xff\xff\xff\xff\2\0\0\0", 8)); }
    /* what we send arrives in order, also when there is no room for all of it */
    std::vector<Bytes> sent; for (int i = 0; i < 600; ++i) { Bytes d(rand() % 900); for (auto &b : d) b = rand(); if (gmd_send(&g, 0x0905, 3, d.data(), d.size())) sent.push_back(d); run(rand() % 12); }
    run(500); uint8_t last = 0; for (auto &d : sent) { Bytes f = take(0); CHECK(f.size() == 12 + d.size() && (f[1] | f[2] << 8) == (int) d.size() + 10 && (f[4] | f[5] << 8) == (int) d.size() + 7 && f[6] != 0 && f[6] != 255 && f[6] != last && f[8] == 9 && f[9] == 5 && f[10] == 3); if (f.size() < 12) break; last = f[6]; CHECK(std::equal(d.begin(), d.end(), f.begin() + 11)); }
    CHECK(sent.size() > 300 && got[0].empty() && !foreign);
    /* rubbish in a ring does not stop it */
    while (!ours) { wants = true; modem_turn(); gmd_step(&g, now); now += 5; }
    { uint32_t h = w(0x18); for (int i = 0; i < 9; ++i) put(0xFF000 + (h + i) % 0x1000, 0x55); w(0x18) = (h + 9) % 0x1000; gmd_step(&g, now); CHECK(g.purged == 1); const uint32_t a = g.answers; ipc(0x0107, 3, { 2 }); run(100); CHECK(g.answers == a + 1 && g.power == 2); }

    /* the interview, with a terminal that opens when we say that we are ready: by a SET, by an EXEC, never */
    for (int opens : { 3, 1, -1 }) {
        begin(); g.mode = 7; std::string asked; bool radio = false, open = false; unsigned calls_ = 0; Bytes f;
        { static Bytes heard; static uint32_t of; g.code = [](uint32_t kind, const uint8_t *d, uint32_t n) { of = kind; heard.assign(d, d + n); }; Bytes d(261); d[1] = 72; d[2] = 2; d[4] = 0x35; ipc(0x0C0A, 3, d, 255); ipc(0x0C06, 3, { 9 }); run(100); CHECK(heard == d && of == 0x0C0A); ipc(0x0C08, 3, { 1, 2 }); run(100); CHECK(heard == Bytes({ 1, 2 })); g.code = 0; }
        ipc(0x0101, 3, {}); ipc(0x1001, 2, text("356938035643809")); ipc(0x0805, 3, { 1, 2, 2, 0, 0x34, 0x12, 0x78, 0x56, 0, 0, 0 });
        for (int i = 0; i < 90000; ++i) {
            run(1);
            while (!(f = take(0)).empty()) {
                uint16_t what = f[8] << 8 | f[9];
                if (what == 0x0A01) { Bytes d(97); d[0] = 0xFF; memcpy(&d[1], "I9000XXJVU", 10); memcpy(&d[33], "REV 0.3", 7); ipc(what, 2, d, f[6]); }
                if (what == 0x0107 && f[10] == 1) { radio = true; CHECK(f[11] == 2 && f[12] == 2); }
                if (what == 0x0D0F) { CHECK(f.size() == 14 && f[11] == 4 && f[12] == 1); open |= f[10] == opens; if (open) ipc(what, 3, { 6, 1 }); }
                if (what == 0x0501) ipc(what, 2, { 0x82, 0 }, f[6]);
            }
            while (!(f = take(1)).empty()) {
                CHECK(f.back() == 0x7E && f[f.size() - 2] == '\r' && f[5] == 25); ++calls_;
                if (!open) continue;
                std::string c(f.begin() + 7, f.end() - 2); asked += c + ";";
                std::string a = c == "ATI" ? "\r\nXMM6180\r\n\r\nOK\r\n" : c == "AT+CPIN?" ? "\r\n+CME ERROR: 10\r\n" : c == "AT+CLAC" ? "\r\n" + std::string(3000, 'x') + "\r\nOK\r\n" : "\r\nOK\r\n";
                if (c != "AT+XPOW=?") for (size_t k = 0; k < a.size(); k += 700) raw(25, text(a.substr(k, 700)));
            }
        }
        CHECK(radio && g.sim == 0x82 && g.step >= 10 && !foreign && !g.purged && !g.odd);
        CHECK(logged.find("version \"I9000XXJVU\", board \"REV 0.3\"") != std::string::npos);
        CHECK(logged.find("356938") == std::string::npos && logged.find("3335363933") == std::string::npos && logged.find("0805 kind 3, answers 0, 11 bytes 01020200\n") != std::string::npos);
        if (opens >= 0) { raw(25, text("\r\n+CREG: 1\r\n")); run(400); CHECK(logged.find("by itself -> ||+CREG: 1||") != std::string::npos);
             CHECK(logged.find("ATI -> ||XMM6180||||OK||") != std::string::npos && logged.find("AT+XCSPAGING=? -> ||OK||") != std::string::npos && logged.find("AT+XPOW=? -> \n") != std::string::npos);
            size_t n = 0; for (char c : asked) n += c == ';'; CHECK(n == GMD_COMMANDS + 1); }
        else CHECK(calls_ == 6 && logged.find("no terminal") != std::string::npos);
    }
    /* the phone sleeps: the modem is heard out, iOS is woken only for what a person waits for, and gets the rest in the morning, in order */
    static Bytes heard; static int codes;
    for (int round = 0; round < 60; ++round) {
        begin(); run(200); g.mode = 0; g.at.n = 0; heard.clear(); codes = 0;
        g.lines = [](const uint8_t *d, uint32_t n) { heard.insert(heard.end(), d, d + n); };
        g.code = [](uint32_t, const uint8_t *, uint32_t) { CHECK(heard.empty()); ++codes; };
        auto modem_turn = [&]() { if (ours && alive && to_us.empty() && !(send_[0].empty() && send_[1].empty() && send_[2].empty())) to_us.push_back(0xCD); ::modem_turn(); };      /* asks for the memory */
        auto night = [&]() {        /* one call of the sleep: up to 60 ms, 100 us each */
            bool more = true, wake = false;
            for (int i = 0; i < 600 && more; ++i) { wake = gmd_night(&g, now, &more); if (rand() % 3 == 0) modem_turn(); modem_words(); if (i % 10 == 9) ++now; }
            return wake;
        };
        for (int i = 0; i < 2000 && !gmd_quiet(&g); ++i) run(1);
        CHECK(gmd_quiet(&g)); logged.clear();
        const uint32_t answers = g.answers, evening = now; std::string kept;
        gmd_evening(&g);
        for (int i = 0; i < 40; ++i) {              /* its small talk, and settings that it writes */
            now += 1000; ipc(0x0706, 3, { (uint8_t) (70 + i) }); if (i % 5 == 0) ipc(0x0701, 3, Bytes(9));
            if (i % 9 == 0) { raw(25, text("\r\n+CREG: 1\r\n")); kept += "\r\n+CREG: 1\r\n"; }
            if (i % 7 == 0) rfs(2, i, le(100 * i, 4) + le(3, 4) + Bytes{ 1, 2, 3 });
            if (rand() % 4 == 0) for (int k = 0; k < 12; ++k) ipc(0x0900 + k, 3, Bytes(400));       /* more than fits at once */
            CHECK(!night()); if (rand() % 2) wants = true;
            modem_turn(); CHECK(!night());
        }
        for (int i = 0; i < 300 && !(gmd_quiet(&g) && send_[0].empty() && send_[1].empty() && send_[2].empty()); ++i) { modem_turn(); CHECK(!night()); }
        CHECK(g.dbm == -(70 + 39) && !memcmp(nv + 3500, "\1\2\3", 3) && g.answers - answers == g.night.messages && g.night.messages >= 48 && heard.empty() && logged.find("from it") == std::string::npos && !foreign && !g.odd && !g.purged);
        uint32_t sum = 0; for (auto &k : g.night.kind) { if (k.what == 0x0706) CHECK(k.times == 40); sum += k.times; } CHECK(sum == g.night.messages);
        std::string loud = round % 6 == 0 ? "" : round % 6 == 1 ? "\r\nRING\r\n" : round % 6 == 2 ? "\r\n+CMTI: \"SM\",3\r\n" : "";
        bool wake = false;
        if (loud.size()) { const size_t cut = rand() % 2 ? 4 : loud.size(); raw(25, text(loud.substr(0, cut))); if (cut < loud.size()) raw(25, text(loud.substr(cut))); }
        else if (round % 6 == 3) ipc(0x0202, 3, { 1, 2, 3 });
        else if (round % 6 == 4) ipc(0x0C0A, 3, { 3, 11, 'o', 'k', 0 });
        else if (round % 6 == 5) { for (int k = 0; k < 9; ++k) { raw(25, Bytes(400, '.')); if (kept.size() < 3000) kept += std::string(400, '.'); } kept.resize(3000); }
        for (int i = 0; i < 400 && !wake && (round % 6 || i < 50); ++i) { modem_turn(); wake = night(); }
        CHECK(wake == (round % 6 != 0)); if (wake) { bool more; CHECK(gmd_night(&g, now, &more)); }
        now = evening + rand() % 20;                /* the time of iOS has stood still */
        gmd_morning(&g); CHECK(!g.night.on && codes == (round % 6 == 4) && std::string(heard.begin(), heard.end()) == kept + loud);
        const uint32_t before = g.answers; ipc(0x0706, 3, { 88 }); raw(25, text("x")); run(300); CHECK(g.answers == before + 1 && g.dbm == -88 && heard.back() == 'x' && !foreign);
        gmd_send_raw(&g, 25, "AT\r", 3); got[1].clear(); Bytes f; for (int i = 0; i < 3000 && (f = take(1)).empty(); ++i) run(1); CHECK(f.size() == 11);
    }
    /* it dies in the night */
    { gmd_evening(&g); while (!ours) { wants = true; modem_turn(); bool more; gmd_night(&g, now, &more); } alive = false; to_us.push_back(0xC9); bool more; CHECK(gmd_night(&g, now, &more) && g.dead); gmd_morning(&g); }
    begin();
    /* it dies */
    { while (!ours) { wants = true; modem_turn(); gmd_step(&g, now); now += 5; } const char *why = "Fatal Error 123456789 in task"; for (unsigned i = 0; i < 160; ++i) put(0x1000 + i, i < strlen(why) ? why[i] : 0); alive = false; to_us.push_back(0xC9); gmd_step(&g, now); CHECK(g.dead && logged.find("it has given up (000000c9): Fatal Error # in task") != std::string::npos); }
    printf("%u checks, %u failed\n", checks, failed); return failed != 0;
}
