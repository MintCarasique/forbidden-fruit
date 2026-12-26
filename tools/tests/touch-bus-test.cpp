// Host test: galaxys_touch_bus.h against a model of the I2C controller (Samsung s3c2440) and of the touch panel's chip.
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <deque>
#include <vector>
struct GalaxySTouchBus;
static uint32_t gtb_rd(const GalaxySTouchBus *b, unsigned at);
static void gtb_wr(const GalaxySTouchBus *b, unsigned at, uint32_t value);
#include "galaxys_touch_bus.h"

static unsigned checks, failed;
#define CHECK(x) do { ++checks; if (!(x)) { if (failed++ < 20) printf("line %d: %s\n", __LINE__, #x); } } while (0)

typedef std::vector<uint8_t> Bytes;
static struct Model {
    uint32_t con, stat;
    uint8_t shift, latched;     // DATA register; what went out when the clock started
    bool pend, running;         // a byte is over; a byte is on the wire
    bool selected, reading, wantAddress, releasedByNack;
    unsigned stops, starts, bytes, stopsLate, nackAt;
    uint16_t pointer; unsigned pointerBytes, at;
    std::deque<Bytes> queue;    // messages of the chip
    Bytes now;
    std::vector<uint16_t> asked;
} m;
static const uint8_t CHIP = 0x4A;

static void run()               // the clock runs until the next byte is over
{
    CHECK(!m.running); m.running = true; m.latched = m.shift;
}
static void byte_over()         // the hardware's side of time
{
    CHECK(m.running); m.running = false; m.pend = true; ++m.bytes;
    m.stat &= ~1u;
    if (m.nackAt == m.bytes) { m.stat |= 1; return; }
    if (m.wantAddress) {
        m.wantAddress = false; m.reading = m.latched & 1; m.selected = m.latched >> 1 == CHIP;
        CHECK(m.reading == ((m.stat & 0xC0) == 0x80));          // the mode of the controller is that of the address
        if (!m.selected) m.stat |= 1;
        if (!m.reading) m.pointerBytes = 0;
        else {
            CHECK(m.pointerBytes == 2); m.asked.push_back(m.pointer); m.at = 0; m.releasedByNack = false;
            if (m.queue.empty()) m.now = Bytes(16, 0xFF); else { m.now = m.queue.front(); m.queue.pop_front(); }
        }
        return;
    }
    if (!m.selected) { m.stat |= 1; return; }
    if (!m.reading) {
        CHECK(m.pointerBytes < 2);
        m.pointer = m.pointerBytes++ ? m.pointer | m.latched << 8 : m.latched;
        return;
    }
    CHECK(!m.releasedByNack);                                   // nothing is read after the byte that was not acknowledged
    m.shift = m.at < m.now.size() ? m.now[m.at] : 0xEE; ++m.at;
    if (!(m.con & 0x80)) m.releasedByNack = true;
}
static uint32_t gtb_rd(const GalaxySTouchBus *, unsigned at)
{
    return at == GTB_CON ? m.con | (m.pend ? 0x10 : 0) : at == GTB_STAT ? m.stat : at == GTB_DATA ? m.shift : 0xBAD;
}
static bool stopping;
static void gtb_wr(const GalaxySTouchBus *, unsigned at, uint32_t v)
{
    if (at == GTB_DATA) { CHECK(!m.running); m.shift = (uint8_t) v; return; }
    if (at == GTB_STAT) {
        CHECK((v & 0x10) != 0);
        const bool start = v & 0x20, was = m.stat & 0x20;
        m.stat = (v & 0xF0) | (m.stat & 1);
        if (start) { ++m.starts; m.wantAddress = true; CHECK(!m.running); if (!m.pend) run(); }
        else if (was) stopping = true;
        if (!start && was) m.stat |= 0x20;                      // busy until the STOP is out
        return;
    }
    m.con = v & 0xEF;
    if (m.pend && !(v & 0x10)) {
        m.pend = false;
        if (stopping) {
            stopping = false; m.stat &= ~0x20u; ++m.stops;
            if (m.reading && m.selected && !m.releasedByNack && !(m.stat & 1)) ++m.stopsLate;     // the chip still holds the line
        } else run();
    }
}
static void reset() { m = Model(); stopping = false; }

static int read_all(GalaxySTouchBus *b, uint16_t reg, unsigned n, unsigned *steps)
{
    CHECK(gtb_idle(b));
    gtb_begin(b, reg, n);
    int r = 0; *steps = 0;
    while (!r && *steps < 100) {
        CHECK(!gtb_idle(b));
        if (rand() % 4 == 0) CHECK(gtb_step(b) == GTB_GOES_ON); // called too early: nothing happens
        byte_over(); ++*steps; r = gtb_step(b);
    }
    CHECK(b->state == GTB_REST);
    return r;
}

int main()
{
    GalaxySTouchBus b; unsigned steps;
    memset(&b, 0, sizeof(b)); b.chip = CHIP;
    for (unsigned n = 1; n <= 16; ++n) for (unsigned round = 0; round < 50; ++round) {
        reset();
        unsigned messages = rand() % 4;
        std::vector<Bytes> sent;
        for (unsigned i = 0; i < messages; ++i) { Bytes x; for (unsigned k = 0; k < n; ++k) x.push_back(rand() & 0x7F); sent.push_back(x); m.queue.push_back(x); }
        for (unsigned i = 0; i <= messages; ++i) {
            CHECK(read_all(&b, 0x0102 + round, n, &steps) == GTB_DONE);
            CHECK(steps == 4 + n);                              // two addresses, two bytes of the register, the message
            if (i < messages) CHECK(!memcmp(b.data, &sent[i][0], n)); else CHECK(b.data[0] == 0xFF);
            CHECK(m.asked.back() == 0x0102 + round); CHECK(gtb_idle(&b)); CHECK(m.stops == i + 1); CHECK(m.stopsLate == 0);
            CHECK(!m.pend && !m.running);
        }
    }
    for (unsigned at = 1; at <= 4; ++at) {                      // no answer: it ends, and the next transfer works
        reset(); m.nackAt = at;
        CHECK(read_all(&b, 0xF2, 8, &steps) == GTB_FAILED); CHECK(steps == at); CHECK(gtb_idle(&b));
        m.nackAt = 0; m.bytes = 0;
        CHECK(read_all(&b, 0xF2, 8, &steps) == GTB_DONE);
    }
    reset(); b.chip = 0x20; CHECK(read_all(&b, 0xF2, 8, &steps) == GTB_FAILED); b.chip = CHIP;
    for (unsigned after = 0; after < 11; ++after) {             // dropped in the middle, once with a byte that was over
        reset(); gtb_begin(&b, 0xF2, 8);
        for (unsigned i = 0; i < after; ++i) { byte_over(); CHECK(gtb_step(&b) == GTB_GOES_ON); }
        byte_over(); gtb_drop(&b);
        CHECK(b.state == GTB_REST); CHECK(gtb_idle(&b)); CHECK(gtb_step(&b) == GTB_GOES_ON);
    }
    CHECK((gtb_begin(&b, 0, 200), b.length) == sizeof(b.data));

    CHECK(galaxys_touch_rest(true, false, false, 0) == 100);    // at rest: ten looks a second, not a hundred
    CHECK(galaxys_touch_rest(true, true, false, 0) == 100);
    CHECK(galaxys_touch_rest(true, true, false, 6) == 6);
    CHECK(galaxys_touch_rest(true, false, true, 0) == 10);
    CHECK(galaxys_touch_rest(false, true, true, 0) == 4);
    CHECK(galaxys_touch_rest(false, false, false, 0) == 10);
    printf("touch-bus-test: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
