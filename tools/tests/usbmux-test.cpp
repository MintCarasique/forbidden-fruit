// Host test of the phone's side of usbmux (galaxys_usbmux.h out of the patches) against a computer's side that is stricter than the real
// ones: every number of every packet is checked. Built by usbmux-test.sh. The programs of the phone are echoes that take and give their
// bytes in pieces by chance.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
#include <deque>
#include <map>
#include <vector>
typedef std::vector<uint8_t> Bytes;
static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; if (failed < 30) printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

struct Channel { unsigned port; int wait; std::deque<uint8_t> data; uint64_t took; bool ended; };
static long live, memory; static bool stuck;
// port 1 echoes, 2 refuses at once, 3 refuses later, 4 says 100000 bytes and closes, 7 says 400000, 5 takes nothing while stuck, 6 closes after 1000 bytes
static void *gmux_open(unsigned port) { if (port == 2) return 0; ++live; Channel *c = new Channel{ port, rand() % 3, {}, 0, false }; if (port == 4 || port == 7) for (unsigned i = 0; i < (port == 4 ? 100000U : 400000U); i++) c->data.push_back((uint8_t) (i * 7)); return c; }
static int gmux_opened(void *p) { Channel *c = (Channel *) p; if (c->wait-- > 0) return 0; return c->port == 3 ? -1 : 1; }
static int gmux_give(void *p, const uint8_t *d, unsigned n)
{
    Channel *c = (Channel *) p;
    if (c->port == 6 && c->took >= 1000) return -1;
    if (c->port == 5 && stuck) return 0;
    if (n > 1 && rand() % 3 == 0) n = (unsigned) rand() % n;
    c->took += n;
    if (c->port == 1) c->data.insert(c->data.end(), d, d + n);
    return (int) n;
}
static int gmux_get(void *p, uint8_t *d, unsigned most)
{
    Channel *c = (Channel *) p;
    if (c->data.empty()) return c->port == 4 || c->port == 7 || (c->port == 6 && c->took >= 1000) ? -1 : 0;
    unsigned n = c->data.size() < most ? (unsigned) c->data.size() : most;
    if (rand() % 3 == 0) n = 1 + (unsigned) rand() % n;
    for (unsigned i = 0; i < n; i++) { d[i] = c->data.front(); c->data.pop_front(); }
    return (int) n;
}
static void gmux_close(void *p) { --live; delete (Channel *) p; }
static void *gmux_alloc(unsigned n) { memory += n; return malloc(n); }
static void gmux_free(void *p, unsigned n) { memory -= n; free(p); }
#include "galaxys_usbmux.h"

static GMux m;
static uint32_t r32(const uint8_t *p) { return gmux_r32(p); }
// ---- the computer ----
struct Conn { int state; uint16_t port; uint32_t seq, ack, theirAck, window; Bytes got; };       // state 0 asked, 1 stands, 2 refused or closed
static std::map<uint16_t, Conn> conns; static unsigned version, want; static uint16_t tx, rxNext; static uint32_t largest;
static void feed(const Bytes &b) { for (size_t at = 0; at < b.size(); ) { const size_t n = 1 + (size_t) rand() % (b.size() - at); gmux_input(&m, b.data() + at, (uint32_t) n); at += n; } }
static void put(Bytes &b, uint32_t v) { for (int i = 3; i >= 0; i--) b.push_back((uint8_t) (v >> (8 * i))); }
static void send(uint32_t protocol, const Bytes &body)
{
    Bytes b; const bool longer = version >= 2 && protocol != 0;
    put(b, protocol); put(b, (uint32_t) (body.size() + (longer ? 16 : 8)));
    if (longer) { put(b, 0xFEEDFACE); put(b, (uint32_t) tx++ << 16 | (uint16_t) (rxNext - 1)); }
    b.insert(b.end(), body.begin(), body.end());
    feed(b);
}
static void segment(uint16_t host, uint8_t flags, const uint8_t *d = 0, uint32_t n = 0)
{
    Conn &c = conns[host]; Bytes b;
    put(b, (uint32_t) host << 16 | c.port); put(b, c.seq); put(b, c.ack); put(b, 5U << 28 | (uint32_t) flags << 16 | 131072 >> 8); put(b, 0);
    if (n) b.insert(b.end(), d, d + n);
    send(6, b);
    c.seq += n;
}
static void take()
{
    uint8_t b[GMUX_OUT]; 
    for (unsigned turns = 0; turns < 200; turns++) {
        const uint32_t n = gmux_next(&m, b);
        if (!n) return;
        if (n > largest) largest = n;
        CHECK(n <= GMUX_OUT && r32(b + 4) == n);
        const uint32_t protocol = r32(b);
        if (protocol == 0) { CHECK(n == 20 && !version); version = r32(b + 8); CHECK(version == want); tx = 0; rxNext = 0; if (version >= 2) { send(2, Bytes(1, 7)); } continue; }
        CHECK(protocol == 6 && version);
        const uint32_t h = version >= 2 ? 16 : 8;
        if (version >= 2) { CHECK(r32(b + 8) == 0xFEEDFACE && gmux_r16(b + 12) == rxNext && gmux_r16(b + 14) == (uint16_t) (tx - 1)); rxNext++; }
        const uint8_t *t = b + h; const uint16_t port = gmux_r16(t), host = gmux_r16(t + 2); const uint8_t flags = t[13]; const uint32_t len = n - h - 20;
        CHECK(t[12] == 0x50 && conns.count(host));
        if (!conns.count(host)) continue;
        Conn &c = conns[host]; CHECK(c.port == port);
        if (flags & 4) { CHECK(flags == 4); c.state = 2; continue; }
        if (c.state == 2) continue;                             // was on its way
        CHECK(r32(t + 8) <= c.seq + (c.state == 0)); c.theirAck = r32(t + 8); c.window = (uint32_t) gmux_r16(t + 14) << 8;
        if (c.state == 0) { CHECK(flags == 18 && !len && r32(t + 4) == 0 && r32(t + 8) == 1); c.state = 1; c.seq = 1; c.ack = 1; segment(host, 16); continue; }
        CHECK(flags == 16 && r32(t + 4) == c.ack);
        c.got.insert(c.got.end(), t + 20, t + 20 + len); c.ack += len;
        CHECK(c.window <= GMUX_RING);
        if (len) segment(host, 16);
    }
}
static void hello(unsigned v) { conns.clear(); version = 0; want = v; Bytes b; put(b, v); put(b, 0); put(b, 0); send(0, b); take(); CHECK(version == v); }
static uint16_t dial(uint16_t port) { static uint16_t next = 1; const uint16_t host = next++; conns[host] = Conn{ 0, port, 0, 0, 0, 0, {} }; segment(host, 2); return host; }
static void settle(uint16_t h) { for (unsigned i = 0; i < 20 && conns[h].state == 0; i++) take(); }
static uint32_t room(const Conn &c) { const uint32_t flying = c.seq - c.theirAck; return c.window > flying ? c.window - flying : 0; }

int main()
{
    srand(9);
    CHECK(gmux_init(&m)); uint8_t out[GMUX_OUT]; CHECK(gmux_next(&m, out) == 0);
    { version = 2; conns[1] = Conn{ 0, 1, 0, 0, 0, 0, {} }; segment(1, 2); CHECK(gmux_next(&m, out) == 0 && m.bad == 1); }       // before any greeting
    for (unsigned v = 1; v <= 2; v++) {
        hello(v);
        const uint16_t a = dial(1), refused = dial(2), later = dial(3), speaks = dial(4);
        for (uint16_t h : { a, refused, later, speaks }) settle(h);
        CHECK(conns[a].state == 1 && conns[refused].state == 2 && conns[later].state == 2);
        for (unsigned i = 0; i < 400 && conns[speaks].state != 2; i++) take();
        CHECK(conns[speaks].state == 2 && conns[speaks].got.size() == 100000);
        bool same = true; for (size_t i = 0; i < conns[speaks].got.size(); i++) same &= conns[speaks].got[i] == (uint8_t) (i * 7); CHECK(same);
        // many at once, a lot of data
        std::map<uint16_t, Bytes> said;
        std::vector<uint16_t> open; for (unsigned i = 0; i < 8; i++) { open.push_back(dial(1)); settle(open.back()); CHECK(conns[open.back()].state == 1); }
        for (unsigned i = 0; i < 6000; i++) {
            const uint16_t h = open[(size_t) rand() % open.size()]; Conn &c = conns[h];
            uint32_t n = rand() % 10 ? (uint32_t) rand() % 3000 : (uint32_t) rand() % 49000;
            if (n > room(c)) n = room(c);
            if (n) { Bytes d(n); for (auto &x : d) x = (uint8_t) rand(); said[h].insert(said[h].end(), d.begin(), d.end()); segment(h, 16, d.data(), n); }
            if (rand() % 3) take();
        }
        for (unsigned i = 0; i < 400; i++) take();
        for (uint16_t h : open) { CHECK(conns[h].state == 1); CHECK(conns[h].got == said[h]); }
        CHECK(conns[a].state == 1 && gmux_count(&m) == 9);
        for (uint16_t h : open) segment(h, 4);
        CHECK(gmux_count(&m) == 1 && live == 1);
        // a program that does not read: the window closes, and opens again without being asked
        stuck = true; const uint16_t full = dial(5); settle(full); Bytes block(4096, 9); unsigned sent = 0;
        while (room(conns[full]) >= 4096) { segment(full, 16, block.data(), 4096); sent += 4096; take(); }
        CHECK(sent == GMUX_RING && conns[full].window == 0 && conns[full].state == 1);
        stuck = false; for (unsigned i = 0; i < 40; i++) take(); CHECK(conns[full].window > GMUX_RING / 2);
        // more than the window allows, a wrong number: cut off
        stuck = true; const uint16_t rude = dial(5); settle(rude); Bytes huge(40000, 1); segment(rude, 16, huge.data(), 40000); segment(rude, 16, huge.data(), 40000); take(); CHECK(conns[rude].state == 2); stuck = false;
        const uint16_t wrong = dial(1); settle(wrong); conns[wrong].seq += 5; segment(wrong, 16, block.data(), 10); take(); CHECK(conns[wrong].state == 2);
        const uint16_t shuts = dial(6); settle(shuts); segment(shuts, 16, block.data(), 1500); for (unsigned i = 0; i < 20; i++) take(); CHECK(conns[shuts].state == 2);
        segment(shuts, 16, block.data(), 5); conns[shuts].state = 1; { uint8_t b[GMUX_OUT]; const uint32_t n = gmux_next(&m, b); CHECK(n && b[(v >= 2 ? 16 : 8) + 13] == 4); if (v >= 2) rxNext++; }     // nobody there any more
        // a computer that acknowledges late: never more on the way than it allows
        {
            const uint16_t slow = dial(7); Conn &c = conns[slow]; uint8_t b[GMUX_OUT]; const uint32_t h = v >= 2 ? 36 : 28; unsigned rounds = 0;
            for (unsigned i = 0; i < 20 && c.state == 0; i++) {         // by hand: take() would fetch and acknowledge everything
                const uint32_t n = gmux_next(&m, b);
                if (!n) continue;
                if (v >= 2) rxNext++;
                CHECK(n == h && b[h - 20 + 13] == 18); c.state = 1; c.seq = c.ack = 1; segment(slow, 16);
            }
            CHECK(c.state == 1); uint32_t acked = c.ack;
            for (unsigned i = 0; i < 4000 && c.state == 1; i++) {
                const uint32_t n = gmux_next(&m, b);
                if (n && v >= 2) rxNext++;
                if (n && b[h - 20 + 13] == 4) { c.state = 2; break; }
                if (n) { CHECK(r32(b + h - 16) == c.ack); c.got.insert(c.got.end(), b + h, b + n); c.ack += n - h; CHECK(c.ack - acked <= 131072); }
                else {                          // 30000 bytes of room this time
                    Bytes s; put(s, (uint32_t) slow << 16 | 7); put(s, c.seq); put(s, c.ack); put(s, 5U << 28 | 16U << 16 | 30000 >> 8); put(s, 0); send(6, s);
                    acked = c.ack;
                    for (unsigned j = 0; j < 50; j++) { const uint32_t k = gmux_next(&m, b); if (!k) continue; if (v >= 2) rxNext++; if (b[h - 20 + 13] == 4) { c.state = 2; break; } c.got.insert(c.got.end(), b + h, b + k); c.ack += k - h; }
                    CHECK(c.ack - acked <= 30000);
                    rounds++;
                }
            }
            CHECK(c.state == 2 && c.got.size() == 400000 && rounds > 2);
            bool right = true; for (size_t i = 0; i < c.got.size(); i++) right &= c.got[i] == (uint8_t) (i * 7); CHECK(right);
        }
        // no more than 32 at a time, and all 32 again afterwards
        for (unsigned round = 0; round < 2; round++) {
            std::vector<uint16_t> all; const unsigned before = gmux_count(&m);
            for (unsigned i = 0; i < 40; i++) { all.push_back(dial(1)); settle(all.back()); }
            unsigned stand = 0; for (uint16_t h : all) stand += conns[h].state == 1;
            CHECK(stand == GMUX_SESSIONS - before);
            for (uint16_t h : all) if (conns[h].state == 1) segment(h, 4);
            CHECK(gmux_count(&m) == before);
        }
        CHECK(m.missed == 0);
    }
    CHECK(largest <= GMUX_OUT && largest > 12000);
    // nonsense: it must survive, and work after the next greeting
    for (unsigned round = 0; round < 300; round++) {
        Bytes junk; const unsigned kind = (unsigned) rand() % 3;
        if (kind == 0) { put(junk, (uint32_t) rand() % 8); put(junk, (uint32_t) rand() % 100); }
        for (unsigned i = 0; i < (unsigned) rand() % 400; i++) junk.push_back((uint8_t) rand());
        if (kind == 1) { put(junk, 6); put(junk, 0x7FFFFFFF); }
        feed(junk); for (unsigned i = 0; i < 40 && gmux_next(&m, out); i++) ;
        gmux_forget(&m);
        if (round % 10 == 0) { hello(2); const uint16_t h = dial(1); settle(h); segment(h, 16, (const uint8_t *) "hello", 5); for (unsigned i = 0; i < 20; i++) take(); CHECK(conns[h].got == Bytes({ 'h', 'e', 'l', 'l', 'o' })); }
    }
    gmux_forget(&m); CHECK(live == 0 && memory == GMUX_IN); free(m.in);
    printf("usbmux-test: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
