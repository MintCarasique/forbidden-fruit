// Host test of the light and proximity code (galaxys_light.h, galaxys_i2c.h out of the patches) against a model of the GP2AP002 on its two wires.
// Built by light-test.sh. The model knows the same facts as the driver: it finds slips in the logic, not wrong facts about the real chip.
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
#include "galaxys_light.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

static volatile uint32_t gpio[1024];
static struct Chip {
    uint8_t reg[0x20], shift, at; int bit, state; bool sda, scl, out, deaf, nack; unsigned writes, bad, starts, stops, clocks;
    enum { IDLE, ADDRESS, REGISTER, WRITE, READ };
} chip;
// GPG0-2 is the clock, GPG2-2 the data; both banks belong to other people as well
static const unsigned bank[2] = { 0x1E0, 0x1A0 };
static bool pin(unsigned n) { return ((gpio[bank[n] / 4] >> 8) & 15) != 1; }     // 0 data, 1 clock; true: released, pulled up; an output is always low here
static void step()
{
    for (unsigned n = 0; n < 2; n++) if (!pin(n) && (gpio[(bank[n] + 4) / 4] >> 2 & 1)) chip.bad++;         // a line driven high
    const bool scl = pin(1), sda = pin(0) && chip.out;                                              // the line as everybody sees it
    if (scl && chip.scl && chip.sda && !sda) { chip.state = Chip::ADDRESS; chip.bit = 0; chip.nack = false; chip.starts++; }
    else if (scl && chip.scl && !chip.sda && sda) { chip.state = Chip::IDLE; chip.stops++; }
    else if (scl && !chip.scl) {                                                                    // rising clock: look
        chip.clocks++;
        if (chip.state != Chip::IDLE) {
            if (chip.bit < 8 && chip.state != Chip::READ) chip.shift = (uint8_t) (chip.shift << 1 | sda);
            if (chip.bit == 8 && chip.state == Chip::READ) chip.nack = sda;
            chip.bit++;
        }
    } else if (!scl && chip.scl && chip.state != Chip::IDLE) {                                      // falling clock: drive
        static int next;
        if (chip.bit == 8 && chip.state != Chip::READ) {                                            // a byte is in: take it, acknowledge
            next = Chip::WRITE; chip.out = false;
            if (chip.state == Chip::ADDRESS) {
                if (chip.deaf || chip.shift >> 1 != 0x44) { chip.state = Chip::IDLE; chip.out = true; }
                else next = chip.shift & 1 ? Chip::READ : Chip::REGISTER;
            } else if (chip.state == Chip::REGISTER) chip.at = chip.shift;
            else { chip.writes++; if (chip.at >= 1 && chip.at <= 4) chip.reg[chip.at] = chip.shift; else chip.bad++; chip.at++; }
        } else if (chip.bit == 9) {
            chip.bit = 0; chip.out = true;
            if (chip.state != Chip::READ) chip.state = next;
            if (chip.state == Chip::READ) {
                if (chip.nack) chip.state = Chip::IDLE;
                else { chip.shift = chip.reg[chip.at++ & 31]; chip.out = chip.shift >> 7; }
            }
        } else if (chip.state == Chip::READ) chip.out = chip.bit == 8 ? true : chip.shift >> (7 - chip.bit) & 1;
    }
    chip.scl = scl; chip.sda = pin(0) && chip.out;
    gpio[0x1E4 / 4] = (gpio[0x1E4 / 4] & ~4U) | (chip.sda ? 4 : 0); gpio[0x1A4 / 4] = (gpio[0x1A4 / 4] & ~4U) | (scl ? 4 : 0);         // what the driver reads back
}
static void fresh() { memset(&chip, 0, sizeof chip); chip.sda = chip.scl = chip.out = true; memset((void *) gpio, 0, sizeof gpio);
    gpio[0x1A0 / 4] = 0x01234056; gpio[0x1E0 / 4] = 0x02222022; gpio[0x1A4 / 4] = 0x55; gpio[0x1E4 / 4] = 0x7F; memset(chip.reg, 0xEE, sizeof chip.reg); }

int main()
{
    GalaxySBitBang b; bzero(&b, sizeof b); b.gpio = gpio; b.bank = GLT_SCL_BANK; b.scl = GLT_SCL; b.sda = GLT_SDA;
    fresh(); gbb_stop(&b);
    CHECK(glt_near_off(&b) && chip.reg[4] == 0 && chip.writes == 1);
    CHECK(glt_near_on(&b) && chip.reg[1] == 0x08 && chip.reg[2] == 0x40 && chip.reg[3] == 0x04 && chip.reg[4] == 0x01 && chip.writes == 5);
    CHECK(glt_near_said(&b, true) && chip.reg[2] == 0x20); CHECK(glt_near_said(&b, false) && chip.reg[2] == 0x40);
    unsigned w = chip.writes; CHECK(!glt_write(&b, 0, 1) && !glt_write(&b, 5, 1) && !glt_write(&b, 6, 0x18) && chip.writes == w);
    CHECK(chip.reg[0] == 0xEE && chip.reg[5] == 0xEE && chip.bad == 0 && chip.state == Chip::IDLE && chip.stops == chip.starts + 1);
    // the neighbours in both banks, among them the lines of the memory card, are as before
    CHECK((gpio[0x1A0 / 4] & ~0xF00U) == 0x01234056 && (gpio[0x1E0 / 4] & ~0xF00U) == 0x02222022 && (gpio[0x1A4 / 4] & ~4U) == 0x51 && (gpio[0x1E4 / 4] & ~4U) == 0x7B);
    CHECK(gpio[0x1C0 / 4] == 0 && gpio[0x1C4 / 4] == 0);
    fresh(); chip.deaf = true; gbb_stop(&b); CHECK(!glt_near_on(&b) && !glt_near_off(&b) && chip.writes == 0);

    // the light: against the formula of the Android library, 4 * 10^(uA / 10)
    uint32_t before = 0; double worst = 0;
    for (int adc = 0; adc < 4096; adc++) {
        const uint32_t lux = glt_lux(adc); const double uA = adc * 3.3e6 / 4095 / 47000, right = 4 * pow(10, uA / 10);
        CHECK(lux >= before); before = lux;
        if (uA < 1) { CHECK(lux <= 5); continue; }
        if (right > 99000) { CHECK(lux >= 98000 && lux <= 100000 && (right < 102000 || lux == 100000)); continue; }
        const double off = fabs(lux - right) - 0.6; if (off / right > worst) worst = off / right;
        CHECK(off <= right * 0.01);
    }
    CHECK(glt_lux(-1) == 0 && glt_lux(0) == 0 && glt_lux(5000) == 100000);
    { int a[5] = { 10, 20, -1, 30, 40 }, none[3] = { -1, -1, -1 }, zero[2] = { 0, 0 }; CHECK(glt_average(a, 5) == 25 && glt_average(none, 3) == -1 && glt_average(zero, 2) == 0); }
    CHECK(glt_interval(0) == 0 && glt_interval(1) == 50000 && glt_interval(200000) == 200000 && glt_interval(0xFFFFFFFFU) == 5000000);

    // proximity: the first state is told, one odd look changes nothing, every real change is told once
    for (unsigned first = 0; first < 2; first++) {
        GalaxySNear n; bzero(&n, sizeof n); n.trusted = true;
        CHECK(!glt_near_look(&n, first)); CHECK(glt_near_look(&n, first) && n.near == (bool) first); CHECK(!glt_near_look(&n, first));
        CHECK(!glt_near_look(&n, !first)); CHECK(!glt_near_look(&n, first)); CHECK(!glt_near_look(&n, first) && n.near == (bool) first);
        CHECK(!glt_near_look(&n, !first)); CHECK(glt_near_look(&n, !first) && n.near == !first); CHECK(!glt_near_look(&n, !first));
    }
    // a sensor that has only ever said "near" is not believed, whatever happens between; one that has said "far" is
    { GalaxySNear n; bzero(&n, sizeof n); unsigned news = 0;
      for (unsigned on = 0; on < 5; on++) { glt_near_begin(&n); for (unsigned i = 0; i < 1000; i++) if (glt_near_look(&n, true)) { news++; CHECK(!n.near); } }
      CHECK(news == 5 && !n.trusted);
      glt_near_look(&n, false); CHECK(!n.trusted); glt_near_look(&n, true); CHECK(!n.near);                        // one odd look is not enough
      glt_near_look(&n, false); glt_near_look(&n, false); CHECK(n.trusted && !n.near);
      CHECK(!glt_near_look(&n, true)); CHECK(glt_near_look(&n, true) && n.near);
      glt_near_begin(&n); CHECK(n.trusted); CHECK(!glt_near_look(&n, true)); CHECK(glt_near_look(&n, true) && n.near); }
    { GalaxySNear n; bzero(&n, sizeof n); bool told = false, known = false; unsigned news = 0; srand(1);
      for (unsigned i = 0; i < 100000; i++) { if (glt_near_look(&n, rand() & 1)) { CHECK(!known || told != n.near); told = n.near; known = true; news++; } } CHECK(news > 1000); }

    GalaxySLightPacket p;
    CHECK(glt_packet(&p, 77, true, 1234) == 72 && p.size == 0x38 && p.type == 12 && p.value == 1234 && p.timeStamp == 77 && p.eventTime == 77 && p.eventCount == 1 && !p.more[0]);
    CHECK(glt_packet(&p, 78, false, 1) == 56 && p.size == 0x28 && p.type == 14 && p.value == 0x40); CHECK(glt_packet(&p, 78, false, 0) == 56 && p.value == 0);
    printf("light-test: %u checks, %u failed; light off by at most %.2f %%\n", checks, failed, worst * 100);
    return failed != 0;
}
