// Host test of the protocol part of Bluetooth (galaxys_bt.h out of the patches): iOS on one side, the chip on the other, both give and take
// their bytes in pieces by chance. Built by bt-test.sh.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <deque>
#include <string>
#include <vector>
typedef std::vector<uint8_t> Bytes;
static unsigned checks, failed; static std::string logged; static unsigned log_lines;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; if (failed < 30) printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)
static void gbt_log(const char *f, ...) __attribute__((format(printf, 1, 2)));
#include <cstdarg>
static void gbt_log(const char *f, ...) { char t[300]; va_list a; va_start(a, f); vsnprintf(t, sizeof t, f, a); va_end(a); logged += t; ++log_lines; }
#include "galaxys_bt.h"

static GBt g; static uint32_t now;
static Bytes to_g, to_g_chip, at_chip, at_ios;           // waiting for us from iOS and the chip; what arrived
static Bytes command(uint16_t op, Bytes d = {}) { Bytes b = { 1, (uint8_t) op, (uint8_t) (op >> 8), (uint8_t) d.size() }; b.insert(b.end(), d.begin(), d.end()); return b; }
static Bytes event(uint8_t code, Bytes d) { Bytes b = { 4, code, (uint8_t) d.size() }; b.insert(b.end(), d.begin(), d.end()); return b; }
static Bytes answer(uint16_t op, uint8_t s = 0, Bytes more = {}) { Bytes d = { 1, (uint8_t) op, (uint8_t) (op >> 8), s }; d.insert(d.end(), more.begin(), more.end()); return event(0x0E, d); }
static Bytes dice(size_t n) { Bytes b(n); for (auto &x : b) x = (uint8_t) rand(); return b; }
static void add(Bytes &a, const Bytes &b) { a.insert(a.end(), b.begin(), b.end()); }
static bool step(bool slow = false)
{
    bool moved = false;
    if (!to_g.empty()) { uint32_t n = 1 + rand() % 700; if (n > to_g.size()) n = to_g.size(); n = gbt_from_ios(&g, to_g.data(), n, now); to_g.erase(to_g.begin(), to_g.begin() + n); moved |= n; }
    if (!to_g_chip.empty()) { uint32_t n = 1 + rand() % 700; if (n > to_g_chip.size()) n = to_g_chip.size(); n = gbt_from_chip(&g, to_g_chip.data(), n, now); to_g_chip.erase(to_g_chip.begin(), to_g_chip.begin() + n); moved |= n; }
    gbt_tick(&g, now);
    uint8_t t[900]; uint32_t n;
    if (!slow || rand() % 4 == 0) { n = gbt_take(&g.chip, t, 1 + rand() % 900); at_chip.insert(at_chip.end(), t, t + n); moved |= n; }
    if (!slow || rand() % 4 == 0) { n = gbt_take(&g.ios, t, 1 + rand() % 900); at_ios.insert(at_ios.end(), t, t + n); moved |= n; }
    return moved;
}
static void settle(bool slow = false) { for (unsigned idle = 0; idle < 40; ) idle = step(slow) ? 0 : idle + 1; }
static void fresh(const Bytes *fw) { memset(&g, 0, sizeof g); if (fw) { g.firmware = fw->data(); g.size = fw->size(); } gbt_reset(&g); to_g.clear(); to_g_chip.clear(); at_chip.clear(); at_ios.clear(); logged.clear(); }
static bool sent_was(const Bytes &b) { const bool ok = at_chip == b; at_chip.clear(); return ok; }
static bool got_was(const Bytes &b) { const bool ok = at_ios == b; at_ios.clear(); return ok; }

int main()
{
    // 1. everything ordinary goes through unchanged, both ways at once, and nothing is lost when the readers are slow
    for (int round = 0; round < 60; ++round) {
        fresh(0); Bytes out, in;
        for (int i = 0; i < 120; ++i) switch (rand() % 3) {
            case 0: { uint16_t op = (uint16_t) (rand() % 5 ? rand() : GBT_WRITE_RAM); if (op == 0x0409) ++op; add(out, command(op, dice(rand() % 256))); break; }     // 0409: see 10
            case 1: { const size_t n = rand() % 4 ? rand() % 1100 : 0; add(out, { 2, (uint8_t) rand(), (uint8_t) rand(), (uint8_t) n, (uint8_t) (n >> 8) }); add(out, dice(n)); break; }
            case 2: { const size_t n = rand() % 256; add(out, { 3, (uint8_t) rand(), (uint8_t) rand(), (uint8_t) n }); add(out, dice(n)); break; }
        }
        for (int i = 0; i < 120; ++i) switch (rand() % 4) {
            case 0: add(in, event((uint8_t) rand(), dice(rand() % 256))); break;
            case 1: add(in, answer((uint16_t) rand(), rand() % 3 ? 0 : 1, dice(rand() % 250))); break;
            case 2: { const size_t n = rand() % 1100; add(in, { 2, (uint8_t) rand(), (uint8_t) rand(), (uint8_t) n, (uint8_t) (n >> 8) }); add(in, dice(n)); break; }
            case 3: { const size_t n = rand() % 256; add(in, { 3, (uint8_t) rand(), (uint8_t) rand(), (uint8_t) n }); add(in, dice(n)); break; }
        }
        to_g = out; to_g_chip = in; settle(round & 1);
        CHECK(sent_was(out)); CHECK(got_was(in)); CHECK(to_g.empty() && to_g_chip.empty()); CHECK(g.noise == 0);
    }
    CHECK(log_lines < 60 * 420);

    // 2. the firmware: iOS sends its own, the chip gets ours
    Bytes fw; std::vector<Bytes> records;
    for (int i = 0; i < 101; ++i) { Bytes r = command(GBT_WRITE_RAM, dice(5 + rand() % 251)); records.push_back(r); fw.insert(fw.end(), r.begin() + 1, r.end()); }
    { Bytes r = command(GBT_LAUNCH, { 0xFF, 0xFF, 0xFF, 0xFF }); fw.insert(fw.end(), r.begin() + 1, r.end()); }
    for (int round = 0; round < 20; ++round) {
        fresh(&fw);
        to_g = command(GBT_DOWNLOAD); settle(); CHECK(sent_was(command(GBT_DOWNLOAD)));
        to_g_chip = answer(GBT_DOWNLOAD); add(to_g_chip, { '0', '1' }); settle();
        Bytes want = answer(GBT_DOWNLOAD); add(want, { '0', '1' }); CHECK(got_was(want));
        const int theirs = 1 + rand() % 150;                                        // they may have fewer or more pieces than we
        for (int i = 0; i < theirs; ++i) {
            to_g = command(GBT_WRITE_RAM, dice(5 + rand() % 251)); settle();
            if (!i) for (size_t k = 0; k < records.size(); ++k) {
                CHECK(sent_was(records[k])); CHECK(at_ios.empty());                 // iOS waits
                to_g_chip = answer(GBT_WRITE_RAM); settle();
            }
            CHECK(at_chip.empty()); CHECK(got_was(answer(GBT_WRITE_RAM)));
        }
        CHECK(g.load == GBT_LOADED); CHECK(g.pieces == records.size());
        to_g = command(GBT_LAUNCH, { 0xFF, 0xFF, 0xFF, 0xFF }); settle(); CHECK(sent_was(command(GBT_LAUNCH, { 0xFF, 0xFF, 0xFF, 0xFF })));
        to_g_chip = answer(GBT_LAUNCH); settle(); CHECK(got_was(answer(GBT_LAUNCH)));
        to_g = command(GBT_WRITE_RAM, { 1, 0x6E, 8, 0, 10 }); settle(); CHECK(at_chip.empty()); CHECK(got_was(answer(GBT_WRITE_RAM)));     // a patch of their firmware
        for (uint16_t op : { 0xFC19, 0xFC1C, 0xFC61, 0xFFAA }) { to_g = command(op, dice(5)); settle(); CHECK(at_chip.empty()); CHECK(got_was(answer(op))); }
        for (uint16_t op : { 0xFC18, 0xFC01, 0xFC27, 0x0C03, 0x0C13 }) { Bytes c = command(op, dice(6)); to_g = c; settle(); CHECK(sent_was(c)); }
        gbt_reset(&g); CHECK(g.load == GBT_FRESH);
        to_g = command(GBT_WRITE_RAM, dice(9)); settle(); CHECK(sent_was(records[0]));      // after a reset all over again
    }
    // 3. it goes wrong: the chip refuses, or says nothing
    for (int round = 0; round < 10; ++round) {
        fresh(&fw); to_g = command(GBT_WRITE_RAM, dice(9)); settle();
        for (int k = 0; k < round * 3; ++k) { to_g_chip = answer(GBT_WRITE_RAM); settle(); }
        at_chip.clear(); CHECK(at_ios.empty());
        if (round & 1) { to_g_chip = answer(GBT_WRITE_RAM, 0x0C); settle(); }
        else { now += GBT_LOAD_MS; settle(); CHECK(at_ios.empty()); now += 1; settle(); }
        CHECK(got_was(answer(GBT_WRITE_RAM, 0x1F))); CHECK(at_chip.empty()); CHECK(g.load == GBT_FAILED);
        to_g = command(GBT_WRITE_RAM, dice(9)); settle(); CHECK(got_was(answer(GBT_WRITE_RAM, 0x1F))); CHECK(at_chip.empty());
    }
    // an iOS that does not wait for the answer: its next command stays behind the firmware
    { fresh(&fw); to_g = command(GBT_WRITE_RAM, dice(9)); add(to_g, command(0x0C03)); settle();
      for (size_t k = 0; k < records.size(); ++k) { CHECK(sent_was(records[k])); CHECK(at_ios.empty()); to_g_chip = answer(GBT_WRITE_RAM); settle(); }
      CHECK(got_was(answer(GBT_WRITE_RAM))); CHECK(sent_was(command(0x0C03))); }
    // 4. a broken file ends where it stops being records
    { Bytes half(fw.begin(), fw.begin() + 700); fresh(&half); to_g = command(GBT_WRITE_RAM, dice(9)); settle();
      Bytes all; for (int k = 0; k < 40 && g.load == GBT_LOADING; ++k) { add(all, at_chip); at_chip.clear(); to_g_chip = answer(GBT_WRITE_RAM); settle(); }
      CHECK(g.load == GBT_LOADED); CHECK(g.at <= 700); CHECK(all.size() == g.at + g.pieces); }
    // 5. our own answers never land inside a packet of the chip
    for (int round = 0; round < 200; ++round) {
        fresh(&fw); const Bytes e = event(0x2F, dice(255)), a = { 2, 1, 0, 0x90, 1 }; Bytes acl = a; add(acl, dice(0x190));
        const Bytes &p = round & 1 ? e : acl; const size_t cut = 1 + rand() % (p.size() - 1);
        CHECK(gbt_from_chip(&g, p.data(), cut, now) == cut);
        const Bytes c = command(0xFC1C, dice(5)); CHECK(gbt_from_ios(&g, c.data(), c.size(), now) == c.size());
        gbt_tick(&g, now);
        CHECK(gbt_from_chip(&g, p.data() + cut, p.size() - cut, now) == p.size() - cut); settle();
        Bytes want = p; add(want, answer(0xFC1C)); CHECK(got_was(want));
    }
    // 6. nobody reads: we stop taking, nothing is overwritten, and all of it arrives later
    { fresh(0); Bytes much; for (int i = 0; i < 40; ++i) { add(much, { 2, 1, 0, 0xFD, 3 }); add(much, dice(1021)); }
      uint32_t at = 0; for (int i = 0; i < 100; ++i) at += gbt_from_chip(&g, much.data() + at, much.size() - at, now);
      CHECK(at < much.size()); CHECK(gbt_used(&g.ios) <= GBT_RING); CHECK(gbt_used(&g.ios) > GBT_RING - 700);
      to_g_chip.assign(much.begin() + at, much.end()); settle(); CHECK(got_was(much));
      at = 0; for (int i = 0; i < 100; ++i) at += gbt_from_ios(&g, much.data() + at, much.size() - at, now);
      CHECK(at < much.size()); CHECK(gbt_used(&g.chip) <= GBT_RING);
      to_g.assign(much.begin() + at, much.end()); settle(); CHECK(sent_was(much)); }
    // 7. the log has no names and no addresses
    { fresh(0); Bytes secret = { 0xDE, 0xAD, 0xBE, 0xEF, 'S', 'e', 'c', 'r', 'e', 't' }; to_g_chip = event(0x07, secret); add(to_g_chip, answer(0x1009, 0, secret)); to_g = command(0x0C13, secret); settle();
      CHECK(!logged.empty()); CHECK(logged.find("ecret") == std::string::npos); CHECK(logged.find("de") == std::string::npos && logged.find("beef") == std::string::npos && logged.find("DEAD") == std::string::npos); }
    // 8. the speeds, with MPLL / 6: right within 1.7 %, the ones we need within 0.2 %, and never a divider of 0 (phone run 0172)
    const uint32_t clock = 111166666;
    for (uint32_t baud : { 9600U, 115200U, 230400U, 460800U, 921600U, 1000000U, 1500000U, 2000000U, 2400000U, 3000000U }) {
        uint32_t whole, slots; gbt_divider(clock, baud, &whole, &slots); unsigned bits = 0; for (uint32_t s = slots; s; s &= s - 1) ++bits;
        const double real = (double) clock / (16 * (whole + 1) + bits), off = fabs(real / baud - 1);
        CHECK(whole > 0); CHECK(off < 0.017); if (baud == 115200 || baud == 3000000) CHECK(off < 0.002);
    }
    // 9. the ends of packets, however the stream is cut: a look at each end and only there, but not later than after 256 bytes
    for (int round = 0; round < 200; ++round) {
        Bytes s; std::vector<size_t> ends;
        for (int i = 0; i < 6; ++i) { Bytes p = i % 3 ? command((uint16_t) (0xFC00 + round), dice(rand() % 256)) : Bytes{ 2, 1, 0, (uint8_t) (400 + round), (uint8_t) ((400 + round) >> 8) }; if (i % 3 == 0) add(p, dice(400 + round)); add(s, p); ends.push_back(s.size()); }
        GBtEnds e; memset(&e, 0, sizeof(e)); size_t since = 0, next = 0;
        for (size_t i = 0; i < s.size(); ++i) {
            const bool end = next < ends.size() && ends[next] == i + 1, look = gbt_ends(&e, &s[i], 1); ++since;
            CHECK(look == (end || since >= 256));
            if (end) ++next;
            if (look) since = 0;
        }
        memset(&e, 0, sizeof(e)); CHECK(gbt_ends(&e, s.data(), s.size())); CHECK(!e.have && !e.left);
    }
    // 10. a link others open: the phone leads it, only that byte changes, and the log has neither address nor key
    for (int as_is = 0; as_is < 2; ++as_is) for (uint8_t role = 0; role < 2; ++role) {
        fresh(0); g.role_as_is = as_is; const Bytes who = { 0xA1, 0xB2, 0xC3, 0xD4, 0xE5, 0xF6 }; Bytes c = who, w = who; c.push_back(role); w.push_back(as_is ? role : 0);
        to_g = command(0x0409, c); settle(); CHECK(sent_was(command(0x0409, w)));
        Bytes change = { 0 }; add(change, who); change.push_back(1); Bytes key = who; add(key, dice(16));
        to_g_chip = event(0x12, change); add(to_g_chip, event(0x17, who)); add(to_g_chip, event(0x30, { 0, 0x0B, 0 })); to_g = command(0x040B, key); settle();
        Bytes want = event(0x12, change); add(want, event(0x17, who)); add(want, event(0x30, { 0, 0x0B, 0 })); CHECK(got_was(want)); CHECK(sent_was(command(0x040B, key)));
        for (const char *t : { "a1", "b2", "c3", "d4", "e5", "f6" }) CHECK(logged.find(t) == std::string::npos);
        CHECK(logged.find("event 12: 00 01") != std::string::npos); CHECK(logged.find("event 30: 00 0b 00") != std::string::npos);
    }
    { fresh(0); to_g = command(0x0409, { 1, 2, 3 }); settle(); CHECK(sent_was(command(0x0409, { 1, 2, 3 })));                       // too short: as it is
      Bytes d = { 2, 0x0B, 0x20, 3, 0, 1, 2, 3 }; for (int i = 0; i < 5; ++i) add(to_g, d); settle(); CHECK(g.packets == 5 && g.gone == 0);
      to_g_chip = event(0x13, { 1, 0x0B, 0, 2, 0 }); add(to_g_chip, event(0x13, { 2, 0x0B, 0, 1, 0, 0x0C, 0, 1, 0 })); settle(); CHECK(g.gone == 4);
      to_g_chip = event(0x13, { 200, 0x0B, 0, 0, 0 }); settle(); CHECK(g.gone == 4);                                               // a count that lies
      to_g_chip = event(0x05, { 0, 0x0B, 0, 0x13 }); settle(); CHECK(g.gone == g.packets); }
    printf("%u checks, %u failed\n", checks, failed);
    return failed != 0;
}
