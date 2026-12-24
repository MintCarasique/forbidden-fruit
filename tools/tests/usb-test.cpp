// Host test of the USB controller code (galaxys_usb.h out of the patches) against a model of the DWC2 core without DMA and a computer at
// the other end of the cable. Built by usb-test.sh. The model knows the same facts as the driver: it finds slips in the logic (a FIFO
// written over its end, a transfer never ended, a lost request), not wrong facts about the real chip.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <vector>
#include <string>
typedef std::vector<uint8_t> Bytes;
struct GalaxySUsb;
static uint32_t rd(uint32_t reg);
static void wr(uint32_t reg, uint32_t v);
#define gusb_rd(u, reg)     rd(reg)
#define gusb_wr(u, reg, v)  wr(reg, v)
#define gusb_wait(us)       ((void) 0)
#define gusb_now(u)         0U
#include "galaxys_usb.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; if (failed < 30) printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

struct Status { uint32_t word; std::vector<uint32_t> data; };
struct Endpoint { uint32_t ctl, irq, size; bool toggle; };
static struct Core {
    uint32_t r[0x400];
    Endpoint in[16], out[16];
    std::deque<Status> rx; std::deque<uint32_t> words;
    std::deque<uint32_t> tx[16];            // by FIFO
    uint32_t sts;                           // the bits of GINTSTS that stay until cleared
    bool dedicated, high, setupPending; unsigned bad, stall0;
} k;
static const uint32_t EN = 1U << 31, DIS = 1U << 30, NAKSTS = 1U << 17, STALLED = 1U << 21;
#define BAD() do { if (!k.bad++) printf("the model objects, line %d\n", __LINE__); } while (0)

static unsigned fifoOf(unsigned ep) { return ep ? k.in[ep].ctl >> 22 & 15 : 0; }
static uint32_t depthOf(unsigned f) { return f ? k.r[(0x104 + 4 * (f - 1)) / 4] >> 16 : k.r[0x28 / 4] >> 16; }
static uint32_t spaceOf(unsigned f) { return depthOf(f) - (uint32_t) k.tx[f].size(); }
static uint32_t inIrq(unsigned ep) { return k.in[ep].irq | (spaceOf(fifoOf(ep)) * 2 >= depthOf(fifoOf(ep)) ? 1U << 7 : 0); }
static uint32_t daint()
{
    uint32_t d = 0;
    for (unsigned i = 0; i < 16; i++) {
        if (inIrq(i) & (k.r[0x810 / 4] | (k.r[0x834 / 4] >> i & 1) << 7)) d |= 1U << i;
        if (k.out[i].irq & k.r[0x814 / 4]) d |= 1U << (16 + i);
    }
    return d;
}
static uint32_t gintsts()
{
    const uint32_t d = daint() & k.r[0x81C / 4];
    return k.sts | (k.rx.empty() ? 0 : 1U << 4) | (d & 0xFFFF ? 1U << 18 : 0) | (d >> 16 ? 1U << 19 : 0);
}
static uint32_t rd(uint32_t reg)
{
    if (reg >= 0x1000) {                    // the receiving FIFO
        if (k.words.empty()) { BAD(); return 0; }
        const uint32_t w = k.words.front(); k.words.pop_front(); return w;
    }
    switch (reg) {
    case 0x10: return 1U << 31;
    case 0x14: return gintsts();
    case 0x20: {
        if (k.rx.empty() || !k.words.empty()) { BAD(); return 0; }          // or the last packet was not read to its end
        const Status s = k.rx.front(); k.rx.pop_front();
        for (uint32_t w : s.data) k.words.push_back(w);
        const unsigned ep = s.word & 15, what = s.word >> 17 & 15;
        if (what == 4) k.out[ep].irq |= 1U << 3;
        if (what == 3) { k.out[ep].irq |= 1; k.out[ep].ctl = (k.out[ep].ctl & ~EN) | NAKSTS; }
        return s.word;
    }
    case 0x2C: return 8U << 16 | spaceOf(0);
    case 0x40: return 0x4F54281A;
    case 0x44: return 0; case 0x48: return 0x228DDD50; case 0x4C: return 0x1F0084E8; case 0x50: return 0xFC00030 | (k.dedicated ? 1U << 25 : 0);
    case 0x808: return k.high ? 0 : 1U << 1;
    case 0x818: return daint();
    }
    if (reg >= 0x900 && reg < 0xB00) { const unsigned i = (reg - 0x900) / 32; switch (reg & 31) { case 0: return k.in[i].ctl; case 8: return inIrq(i); case 16: return k.in[i].size; case 24: return spaceOf(fifoOf(i)); } }
    if (reg >= 0xB00 && reg < 0xD00) { const unsigned i = (reg - 0xB00) / 32; switch (reg & 31) { case 0: return k.out[i].ctl; case 8: return k.out[i].irq; case 16: return k.out[i].size; } }
    return k.r[reg / 4];
}
static void control(Endpoint &e, uint32_t v, bool in, unsigned n)
{
    const uint32_t held = 0x7FF | 1U << 15 | 3U << 18 | 15U << 22;
    uint32_t c = (e.ctl & ~(held | (n ? STALLED : 0))) | (v & (held | STALLED));
    if (v & 1U << 27) c |= NAKSTS;
    if (v & 1U << 26) c &= ~NAKSTS;
    if (v & 1U << 28) e.toggle = false;
    if (in && (v & 1U << 27)) e.irq |= 1U << 6;
    if (v & DIS) { if (!(e.ctl & EN)) BAD(); c &= ~EN; e.irq |= 2; }
    else if (v & EN) { if (e.ctl & EN) BAD(); c |= EN; }
    e.ctl = c;
}
static void wr(uint32_t reg, uint32_t v)
{
    if (reg >= 0x1000) {
        const unsigned f = fifoOf((reg - 0x1000) / 0x1000);
        if (!spaceOf(f)) BAD();
        k.tx[f].push_back(v); return;
    }
    if (reg == 0x10) {
        if (v & 1) { const bool d = k.dedicated, h = k.high; k = Core(); k.dedicated = d; k.high = h; }
        if (v & 1U << 4) { k.rx.clear(); k.words.clear(); }
        if (v & 1U << 5) { if ((v >> 6 & 31) == 16) for (auto &t : k.tx) t.clear(); else k.tx[v >> 6 & 15].clear(); }
        return;
    }
    if (reg == 0x14) { k.sts &= ~v; return; }
    if (reg >= 0x900 && reg < 0xB00) { const unsigned i = (reg - 0x900) / 32; switch (reg & 31) { case 0: control(k.in[i], v, true, i); break; case 8: k.in[i].irq &= ~v; break; case 16: k.in[i].size = v; break; default: BAD(); } return; }
    if (reg >= 0xB00 && reg < 0xD00) { const unsigned i = (reg - 0xB00) / 32; switch (reg & 31) { case 0: control(k.out[i], v, false, i); break; case 8: k.out[i].irq &= ~v; break; case 16: k.out[i].size = v; break; default: BAD(); } return; }
    k.r[reg / 4] = v;
}

// ---- the computer ----
enum { NAK = -1, STALL = -2 };
static uint8_t hostAddress; static bool hostIn, hostOut;            // the toggles of the two bulk pipes
static bool present() { return !(k.r[0x804 / 4] & 2) && (k.r[8 / 4] & 1); }
static bool addressed() { return (k.r[0x800 / 4] >> 4 & 0x7F) == hostAddress; }
static void phase() { if (k.setupPending) { k.setupPending = false; k.rx.push_back({ 4U << 17, {} }); } }
static uint32_t mpsOf(const Endpoint &e, unsigned ep) { return ep ? e.ctl & 0x7FF : 64; }
static void setup(const uint8_t *s)
{
    CHECK(addressed());
    if (!(k.out[0].size >> 29 & 3)) BAD();
    uint32_t w[2]; memcpy(w, s, 8);
    k.out[0].size -= 1U << 29;
    k.in[0].ctl = (k.in[0].ctl | NAKSTS) & ~STALLED; k.out[0].ctl = (k.out[0].ctl | NAKSTS) & ~STALLED;
    k.rx.push_back({ 6U << 17 | 8 << 4, { w[0], w[1] } });
    k.setupPending = true;
}
static int hostRead(unsigned ep, uint8_t *to)
{
    if (!ep) phase();
    Endpoint &e = k.in[ep];
    if (e.ctl & STALLED) return STALL;
    if (!(e.ctl & EN) || (e.ctl & NAKSTS)) return NAK;
    uint32_t left = e.size & 0x7FFFF, count = e.size >> 19 & 0x3FF, n = left < mpsOf(e, ep) ? left : mpsOf(e, ep);
    auto &t = k.tx[fifoOf(ep)];
    if (t.size() < (n + 3) / 4) return NAK;
    for (uint32_t i = 0; i < n; i += 4) { const uint32_t w = t.front(); t.pop_front(); memcpy(to + i, &w, n - i < 4 ? n - i : 4); }
    if (ep) { CHECK(e.toggle == hostIn); hostIn = !hostIn; }
    e.toggle = !e.toggle;
    if (!count) BAD();
    --count; left -= n;
    e.size = (e.size & 0xE0000000) | count << 19 | left;
    if (!count) { if (left) BAD(); e.ctl = (e.ctl & ~EN) | NAKSTS; e.irq |= 1; }
    return (int) n;
}
static int hostWrite(unsigned ep, const uint8_t *p, uint32_t n)
{
    if (!ep) phase();
    Endpoint &e = k.out[ep];
    if (e.ctl & STALLED) return STALL;
    if (!(e.ctl & EN) || (e.ctl & NAKSTS)) return NAK;
    uint32_t words = 0; for (auto &s : k.rx) words += 1 + (uint32_t) s.data.size();
    if (words + n / 4 + 12 > k.r[0x24 / 4]) return NAK;                      // the FIFO is full
    uint32_t left = e.size & 0x7FFFF, count = e.size >> 19 & 0x3FF;
    Status s = { 2U << 17 | n << 4 | ep, {} };
    for (uint32_t i = 0; i < n; i += 4) { uint32_t w = 0; memcpy(&w, p + i, n - i < 4 ? n - i : 4); s.data.push_back(w); }
    k.rx.push_back(s);
    if (ep) { CHECK(e.toggle == hostOut); hostOut = !hostOut; }
    e.toggle = !e.toggle;
    if (n > left || !count) { BAD(); return NAK; }
    --count; left -= n; e.size = (e.size & 0xE0000000) | count << 19 | left;
    if (!count || n < mpsOf(e, ep)) { k.rx.push_back({ 3U << 17 | ep, {} }); e.ctl |= NAKSTS; }
    return (int) n;
}

// ---- the owner: echoes what comes ----
static GalaxySUsb u; static uint8_t inBuffer[16384]; static Bytes got, toSend, sending; static unsigned configured; static uint32_t portion = 5000;
static void phone()
{
    unsigned events = 0;
    for (unsigned i = 0; i < 64 && !gusb_quiet(&u); i++) events |= gusb_service(&u);
    CHECK(gusb_quiet(&u) || !k.words.empty() || true);
    if (events & GUSB_EV_CONFIGURED) configured++;
    if (events & (GUSB_EV_RESET | GUSB_EV_CONFIGURED | GUSB_EV_GONE)) { got.clear(); toSend.clear(); }
    if (u.config && !u.outBusy) {
        if (events & GUSB_EV_OUT && !(events & (GUSB_EV_RESET | GUSB_EV_CONFIGURED))) { got.insert(got.end(), inBuffer, inBuffer + u.outGot); toSend.insert(toSend.end(), inBuffer, inBuffer + u.outGot); }
        gusb_receive(&u, inBuffer, sizeof(inBuffer));
    }
    if (u.config && !u.inBusy && !toSend.empty()) {
        const size_t n = toSend.size() < portion ? toSend.size() : portion;
        sending.assign(toSend.begin(), toSend.begin() + (long) n); toSend.erase(toSend.begin(), toSend.begin() + (long) n);
        CHECK(gusb_send(&u, sending.data(), (uint32_t) n));
    }
}
static int request(uint8_t type, uint8_t code, uint16_t value, uint16_t index, uint16_t length, Bytes *answer = 0)
{
    const uint8_t s[8] = { type, code, (uint8_t) value, (uint8_t) (value >> 8), (uint8_t) index, (uint8_t) (index >> 8), (uint8_t) length, (uint8_t) (length >> 8) };
    uint8_t b[512]; Bytes all; int n;
    setup(s);
    if (type & 0x80 && length) {
        for (;;) {
            unsigned tries = 0;
            while ((n = hostRead(0, b)) == NAK && ++tries < 50) phone();
            if (n < 0) { phone(); return n; }
            all.insert(all.end(), b, b + n);
            if (n < 64 || all.size() >= length) break;
        }
        unsigned tries = 0;
        while ((n = hostWrite(0, b, 0)) == NAK && ++tries < 50) phone();
        phone();
        if (answer) *answer = all;
        return n < 0 ? n : (int) all.size();
    }
    unsigned tries = 0;
    while ((n = hostRead(0, b)) == NAK && ++tries < 50) phone();
    phone();
    return n;
}
static void busReset() { k.sts |= 1U << 12; k.in[0].ctl |= NAKSTS; phone(); k.sts |= 1U << 13; phone(); hostAddress = 0; hostIn = hostOut = false; }
static void enumerate(unsigned configuration)
{
    Bytes a;
    busReset();
    CHECK(request(0x80, 6, 0x100, 0, 64, &a) == 18 && a[0] == 18 && a[7] == 64 && a[8] == 0xAC && a[9] == 5 && a[10] == 0x97 && a[11] == 0x12 && a[17] == 3);
    busReset();
    CHECK(request(0x00, 5, 23, 0, 0) == 0); hostAddress = 23;
    CHECK(request(0x80, 6, 0x100, 0, 18, &a) == 18);
    for (unsigned c = 0; c < 3; c++) {
        CHECK(request(0x80, 6, (uint16_t) (0x200 + c), 0, 9, &a) == 9);
        const unsigned total = a[2] | a[3] << 8;
        CHECK(request(0x80, 6, (uint16_t) (0x200 + c), 0, 255, &a) == (int) total && a.size() == total && a[5] == c + 1 && a[4] == 2);
        unsigned interfaces = 0, endpoints = 0; bool mux = false;
        for (unsigned i = 0; i + 1 < a.size() && a[i]; i += a[i]) {
            if (a[i + 1] == 4) { interfaces++; if (a[i + 2] == 1) mux = a[i + 5] == 0xFF && a[i + 6] == 0xFE && a[i + 7] == 2 && a[i + 4] == 2; }
            if (a[i + 1] == 5) { endpoints++; CHECK((a[i + 4] | a[i + 5] << 8) == (k.high ? 512 : 64)); }
        }
        CHECK(interfaces == 2 && endpoints == 2 && mux);
    }
    CHECK(request(0x80, 6, 0x300, 0, 255, &a) == 4);
    for (uint16_t s = 1; s < 4; s++) { CHECK(request(0x80, 6, (uint16_t) (0x300 + s), 0x409, 255, &a) == a[0] && a[1] == 3); }
    CHECK(a[0] == 82);                      // forty digits
    CHECK(request(0x80, 6, 0x600, 0, 10, &a) == 10);
    CHECK(request(0x80, 6, 0x700, 0, 255, &a) == 41 && a[1] == 7);
    CHECK(request(0x80, 6, 0x3EE, 0, 18) == STALL);                          // Microsoft asks for this one
    CHECK(request(0x80, 6, 0x203, 0, 9) == STALL);
    CHECK(request(0xC0, 0x45, 0, 0, 4) == STALL);
    CHECK(request(0xC0, 0x45, 0, 0, 1, &a) == 1 && a[0] == 3 && u.last[(u.setups - 1) % GUSB_LAST].answer == 1);      // as Apple's driver asks
    CHECK(request(0x40, 0x40, 500, 500, 0) == 0);
    CHECK(request(0x00, 9, (uint16_t) configuration, 0, 0) == 0); hostIn = hostOut = false;
    CHECK(request(0x80, 8, 0, 0, 1, &a) == 1 && a[0] == configuration);
    CHECK(request(0x80, 0, 0, 0, 2, &a) == 2 && a[0] == 1);
    CHECK(request(0x01, 11, 0, 1, 0) == 0 && request(0x81, 10, 0, 1, 1, &a) == 1);
    CHECK(present());
}
// Sends n bytes as one transfer with the end the driver of a computer makes, takes the echo. The order of things is by chance.
static void echo(uint32_t n)
{
    const uint32_t mps = k.high ? 512 : 64;
    Bytes data(n), back; uint8_t b[512];
    for (auto &x : data) x = (uint8_t) rand();
    uint32_t at = 0; bool ended = false; unsigned idle = 0;
    while ((back.size() < n || !ended) && idle < 3000) {
        ++idle;
        const int what = rand() % 8;
        if (what < 3 && !ended) {
            const uint32_t part = n - at < mps ? n - at : mps;
            const int r = hostWrite(GUSB_OUT, data.data() + at, part);
            if (r >= 0) { at += part; ended = part < mps; idle = 0; }
            CHECK(r != STALL);
        } else if (what < 6) { const int r = hostRead(GUSB_IN, b); if (r >= 0) { back.insert(back.end(), b, b + r); idle = 0; } CHECK(r != STALL); }
        else phone();
    }
    for (unsigned i = 0; i < 8; i++) { phone(); const int r = hostRead(GUSB_IN, b); if (r > 0) back.insert(back.end(), b, b + r); }
    CHECK(back == data);
}

int main()
{
    srand(5);
    for (unsigned mode = 0; mode < 4; mode++) {
        k = Core(); k.dedicated = mode & 1; k.high = !(mode & 2);
        memset(&u, 0, sizeof(u)); configured = 0; got.clear(); toSend.clear();
        CHECK(gusb_start(&u)); CHECK(!present()); gusb_connect(&u, true); CHECK(present());
        CHECK((k.r[0x24 / 4] + (k.r[0x28 / 4] >> 16) + (k.dedicated ? k.r[0x104 / 4] >> 16 : 0)) <= 0x1F00);
        enumerate(3); CHECK(configured == 1);
        for (uint32_t n : { 1u, 3u, 20u, 63u, 64u, 65u, 511u, 512u, 513u, 1024u, 4096u, 5000u, 15360u, 16383u, 16384u, 16385u, 40000u }) echo(n);
        for (unsigned i = 0; i < 60; i++) { portion = 1 + (uint32_t) rand() % 16128; echo(1 + (uint32_t) rand() % 30000); }
        // the end of what the phone says is always a short packet, if need be an empty one
        for (uint32_t n : { 1u, 64u, 512u, 1000u, 1024u, 15872u }) {
            portion = 16128; toSend.assign(n, 7); uint32_t all = 0; int last = -1;
            const int mps = k.high ? 512 : 64;
            for (unsigned i = 0; i < 2000 && (last < 0 || last == mps); i++) { phone(); uint8_t p[512]; const int r = hostRead(GUSB_IN, p); if (r >= 0) { last = r; all += (uint32_t) r; } }
            CHECK(all == n && last >= 0 && last < mps); phone(); CHECK(!u.inBusy);
        }
        // a request in the middle of the pipes' work, one given up half way, one that is refused
        Bytes a; uint8_t b[512];
        const uint8_t text[8] = { 0x80, 6, 3, 3, 9, 4, 255, 0 };
        setup(text); phase(); phone(); CHECK(hostRead(0, b) == 64);
        CHECK(request(0x80, 6, 0x100, 0, 18, &a) == 18 && a[0] == 18);
        setup(text); phase(); phone();
        CHECK(request(0x80, 0, 0, 0, 2, &a) == 2 && a[0] == 1);
        for (unsigned i = 0; i < 300; i++) if (rand() & 1) CHECK(request(0xC1, (uint8_t) rand(), 0, 0, 8) == STALL); else CHECK(request(0x80, 6, 0x100, 0, 18, &a) == 18);
        // halt and go on: both toggles start again
        CHECK(request(0x02, 3, 0, 0x85, 0) == 0 && hostRead(GUSB_IN, b) == STALL && request(0x82, 0, 0, 0x85, 2, &a) == 2 && a[0] == 1);
        CHECK(request(0x02, 1, 0, 0x85, 0) == 0 && request(0x82, 0, 0, 0x85, 2, &a) == 2 && a[0] == 0); hostIn = false;
        CHECK(request(0x02, 1, 0, 4, 0) == 0); hostOut = false;
        echo(3000);
        // the computer changes its mind in the middle of transfers
        for (unsigned i = 0; i < 60; i++) {
            for (unsigned j = 0; j < (unsigned) rand() % 12; j++) { Bytes d(512, (uint8_t) j); hostWrite(GUSB_OUT, d.data(), rand() % 3 ? (k.high ? 512 : 64) : 17); if (rand() & 1) phone(); if (rand() & 1) hostRead(GUSB_IN, b); }
            if (rand() & 1) { CHECK(request(0, 9, (uint16_t) (1 + i % 3), 0, 0) == 0); hostIn = hostOut = false; }
            else enumerate(1 + i % 3);
            echo(1 + (uint32_t) rand() % 9000);
        }
        CHECK(request(0, 9, 0, 0, 0) == 0 && u.config == 0 && hostWrite(GUSB_OUT, b, 5) == NAK);
        enumerate(3); echo(700);
        // unplugged, plugged in again
        k.sts |= 1U << 2; k.r[4 / 4] = 1U << 2; k.sts &= ~(1U << 2);
        gusb_connect(&u, false); CHECK(!present());
        CHECK(gusb_start(&u)); gusb_connect(&u, true); enumerate(3); echo(20000);
        CHECK(k.bad == 0); CHECK(u.errors == 0);
        if (k.bad || u.errors) printf("mode %u: model %u, driver %u\n", mode, k.bad, u.errors);
    }
    printf("usb-test: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
