// Host test of the compass code (galaxys_compass.h, galaxys_i2c.h out of the patches) against a model of the YAS529 on its two wires.
// Built by compass-test.sh. The model knows the same facts as the driver: it finds slips in the logic, not wrong facts about the real chip.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <strings.h>
static void step();
#define gbb_delay(b)    step()
#define GBB_IRQ_OFF()   ((void) 0)
#define GBB_IRQ_ON()    ((void) 0)
#include "galaxys_i2c.h"
#include "galaxys_compass.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

static volatile uint32_t gpio[1024];
static struct Chip {
    uint8_t shift, answer[16], log[64]; int bit, state; bool sda, scl, out, deaf, nack; unsigned at, commands, bad, starts, stops;
    enum { IDLE, ADDRESS, COMMAND, READ };
} chip;
// GPJ0-0 is the clock, GPJ0-1 the data; the interrupt of the touch panel is in the same bank
static bool pin(unsigned n) { return ((gpio[0x240 / 4] >> 4 * n) & 15) != 1; }       // true: released, pulled up
static void take(uint8_t c)
{
    static const uint8_t number[2] = { 0x12, 0x40 }, cal[9] = { 0x83, 0x5F, 0x9A, 0x71, 0xC4, 0x66, 0x8A, 0x70, 0x80 }, result[8] = { 0x02, 0x11, 0x01, 0xFE, 0x03, 0x22, 0x01, 0x05 };
    if (chip.commands < 64) chip.log[chip.commands] = c;
    chip.commands++; memset(chip.answer, 0xEE, sizeof chip.answer);
    if (c == 0xD0) memcpy(chip.answer, number, 2); else if (c == 0xC8) memcpy(chip.answer, cal, 9); else if (c == 0x02) memcpy(chip.answer, result, 8);
}
static void step()
{
    for (unsigned n = 0; n < 2; n++) if (!pin(n) && (gpio[0x244 / 4] >> n & 1)) chip.bad++;         // a line driven high
    const bool scl = pin(0), sda = pin(1) && chip.out;
    if (scl && chip.scl && chip.sda && !sda) { chip.state = Chip::ADDRESS; chip.bit = 0; chip.nack = false; chip.starts++; }
    else if (scl && chip.scl && !chip.sda && sda) { chip.state = Chip::IDLE; chip.stops++; }
    else if (scl && !chip.scl) {
        if (chip.state != Chip::IDLE) {
            if (chip.bit < 8 && chip.state != Chip::READ) chip.shift = (uint8_t) (chip.shift << 1 | sda);
            if (chip.bit == 8 && chip.state == Chip::READ) chip.nack = sda;
            chip.bit++;
        }
    } else if (!scl && chip.scl && chip.state != Chip::IDLE) {
        static int next;
        if (chip.bit == 8 && chip.state != Chip::READ) {
            next = Chip::COMMAND; chip.out = false;
            if (chip.state == Chip::ADDRESS) {
                if (chip.deaf || chip.shift >> 1 != 0x2E) { chip.state = Chip::IDLE; chip.out = true; }
                else if (chip.shift & 1) { next = Chip::READ; chip.at = 0; }
            } else take(chip.shift);
        } else if (chip.bit == 9) {
            chip.bit = 0; chip.out = true;
            if (chip.state != Chip::READ) chip.state = next;
            if (chip.state == Chip::READ) {
                if (chip.nack) chip.state = Chip::IDLE;
                else { chip.shift = chip.answer[chip.at++ & 15]; chip.out = chip.shift >> 7; }
            }
        } else if (chip.state == Chip::READ) chip.out = chip.bit == 8 ? true : chip.shift >> (7 - chip.bit) & 1;
    }
    chip.scl = scl; chip.sda = pin(1) && chip.out;
    gpio[0x244 / 4] = (gpio[0x244 / 4] & ~3U) | (chip.sda ? 2 : 0) | (scl ? 1 : 0);
}
static void fresh() { memset(&chip, 0, sizeof chip); chip.sda = chip.scl = chip.out = true; memset((void *) gpio, 0, sizeof gpio); gpio[0x240 / 4] = 0x12F45600; gpio[0x244 / 4] = 0xA7; }

int main()
{
    GalaxySBitBang b; bzero(&b, sizeof b); b.gpio = gpio; b.bank = 0x240; b.sda = 1; b.scl = 0;

    // the wires: the number, commands, results; the other pins of the bank stay as they were, and no line is driven high
    fresh(); gbb_stop(&b);
    uint8_t id[2] = { 0, 0 }, d[9];
    CHECK(gcm_number(&b, id) && id[0] == 0x12 && id[1] == GCM_NUMBER && chip.commands == 1 && chip.log[0] == 0xD0);
    CHECK(gcm_command(&b, 0xC8) && gcm_receive(&b, d, 9) && d[0] == 0x83 && d[8] == 0x80 && chip.at == 9);
    CHECK(gcm_command(&b, 0x02) && gcm_receive(&b, d, 8) && d[7] == 0x05);
    CHECK((gpio[0x240 / 4] & ~0xFFU) == 0x12F45600 && (gpio[0x244 / 4] & ~3U) == 0xA4 && !chip.bad && chip.state == Chip::IDLE);
    fresh(); CHECK(gcm_coil(&b) && chip.commands == 16 && chip.log[0] == 0x90 && chip.log[1] == 0x81 && chip.log[14] == 0x97 && chip.log[15] == 0x80);
    fresh(); chip.deaf = true; CHECK(!gcm_number(&b, id) && !gcm_command(&b, 2) && !gcm_receive(&b, d, 8) && !gcm_coil(&b) && !chip.commands);

    // the calibration values: put together from known coefficients, bit by bit, and taken apart again
    srand(1);
    for (unsigned k = 0; k < 2000; k++) {
        const int m[9] = { 100, rand() % 64 - 32, rand() % 16 - 8, rand() % 64 - 32, rand() % 64 + 38, rand() % 64 - 32, rand() % 64 - 32, rand() % 64 - 32, rand() % 128 + 66 }, t[3] = { rand() % 256 - 128, rand() % 256 - 128, rand() % 256 - 128 };
        uint64_t bits = 0; const int wide[8] = { 6, 4, 6, 6, 6, 6, 6, 7 }, zero[8] = { 32, 8, 32, -38, 32, 32, 32, -66 };
        for (unsigned i = 0; i < 8; i++) bits = bits << wide[i] | (unsigned) (m[i + 1] + zero[i]);
        bits <<= 1;                                                                                 // 47 bits and one that means nothing
        uint8_t c[9]; for (unsigned i = 0; i < 6; i++) c[i] = (uint8_t) (bits >> (40 - 8 * i));
        for (unsigned i = 0; i < 3; i++) c[6 + i] = (uint8_t) (t[i] + 128);
        GalaxySCompassChip chipOf; gcm_calibration(c, &chipOf);
        bool same = true; for (unsigned i = 0; i < 9; i++) same = same && chipOf.m[i] == m[i]; for (unsigned i = 0; i < 3; i++) same = same && chipOf.t[i] == t[i];
        CHECK(same);

        // the field against the same sum with fractions; the driver rounds the warmth to 1/16 step
        const int raw[3] = { 2 + rand() % 1022, 2 + rand() % 1022, 2 + rand() % 1022 }, coarse[3] = { 1 + rand() % 32, 1 + rand() % 32, 1 + rand() % 32 }, warm = 200 + rand() % 120;
        int32_t got[3]; gcm_field(&chipOf, raw, warm, coarse, got);
        double v[3]; for (unsigned i = 0; i < 3; i++) v[i] = 16.0 * (raw[i] - 512 + 226 * (coarse[i] - 16)) - (warm - 256) * t[i] * (double) 0x7AE1 / 65536;
        const double a[3] = { -v[0], v[2] - v[1], v[2] + v[1] }; bool near = true;
        for (unsigned i = 0; i < 3; i++) near = near && fabs((m[3 * i] * a[0] + m[3 * i + 1] * a[1] + m[3 * i + 2] * a[2]) / 1600 * 400 - got[i]) < 160;
        CHECK(near);
    }

    // a change of the coarse offset makes no jump: one step more there is 226 less in the result
    { GalaxySCompassChip c = { { 100, 3, -2, 5, 60, -7, 2, 4, 120 }, { 3, -4, 5 } }; const int r1[3] = { 700, 600, 800 }, c1[3] = { 14, 15, 16 }, r2[3] = { 474, 826, 800 }, c2[3] = { 15, 14, 16 }; int32_t f1[3], f2[3];
      gcm_field(&c, r1, 250, c1, f1); gcm_field(&c, r2, 250, c2, f2); CHECK(f1[0] == f2[0] && f1[1] == f2[1] && f1[2] == f2[2]); }

    { const uint8_t r[8] = { 0x02, 0x11, 0x01, 0xFE, 0x03, 0x22, 0x01, 0x05 }; int v[3]; gcm_unpack(r, v); CHECK(v[0] == 0x322 && v[1] == 0x1FE && v[2] == 0x211 && gcm_temperature(r) == 0x105 && !gcm_busy(r)); const uint8_t w = 0x80; CHECK(gcm_busy(&w)); }
    { int in[3] = { 1, 32, 5 }, low[3] = { 0, 5, 5 }, high[3] = { 5, 5, 33 }; CHECK(gcm_coarse_ok(in) && !gcm_coarse_ok(low) && !gcm_coarse_ok(high)); }
    { int in[3] = { 2, 1023, 512 }, low[3] = { 5, 1, 5 }, high[3] = { 1024, 5, 5 }; CHECK(gcm_raw_ok(in) && !gcm_raw_ok(low) && !gcm_raw_ok(high)); }
    for (int c = 1; c < 33; c++) for (unsigned axis = 0; axis < 3; axis++) CHECK(gcm_coarse_command(axis, c) == 0x20 * (axis + 1) + (c > 5 ? c - 5 : 0) && (gcm_coarse_command(axis, c) >> 5) == axis + 1);

    // the eight positions: no mirror, no change of length, each another one; 3 leaves everything as it is
    int seen[8][9];
    for (unsigned p = 0; p < 8; p++) {
        int m[9]; for (unsigned i = 0; i < 3; i++) { const int32_t in[3] = { i == 0, i == 1, i == 2 }; int32_t out[3]; gcm_turn(p, in, out); for (unsigned j = 0; j < 3; j++) m[3 * j + i] = out[j]; }
        CHECK(m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]) == 1);
        for (unsigned q = 0; q < p; q++) CHECK(memcmp(seen[q], m, sizeof m));
        memcpy(seen[p], m, sizeof m);
    }
    { const int same[9] = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }; CHECK(!memcmp(seen[3], same, sizeof same)); }

    CHECK(gcm_interval(0) == 0 && gcm_interval(1) == GCM_FASTEST && gcm_interval(100000) == 100000 && gcm_interval(0xFFFFFFFFU) == GCM_SLOWEST);
    { GalaxySCompassPacket p; const int32_t f[3] = { 1000, -48500, 300000 }; gcm_packet(&p, 0x1122334455667788ULL, f);
      CHECK(p.type == 21 && p.size == 48 && p.eventCount == 1 && p.timeStamp == p.eventTime && p.field[0] == 65536 && p.field[1] == -3178496 && p.field[2] == 19660800 && !p.kind); }

    printf("compass-test: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
