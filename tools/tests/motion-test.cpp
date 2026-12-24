// Host test of the accelerometer code (galaxys_motion.h, galaxys_i2c.h out of the patches) against a model of the BMA023 on its two wires.
// Built by motion-test.sh. The model knows the same facts as the driver: it finds slips in the logic, not wrong facts about the real chip.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <strings.h>
static void step();
#define gbb_delay(b)    step()
#define GBB_IRQ_OFF()   ((void) 0)
#define GBB_IRQ_ON()    ((void) 0)
#include "galaxys_i2c.h"
#include "galaxys_motion.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

static volatile uint32_t gpio[1024];
static struct Chip {
    uint8_t reg[0x20], shift, at; int bit, state; bool sda, scl, out, deaf, nack; unsigned writes, bad, starts, stops, clocks;
    enum { IDLE, ADDRESS, REGISTER, WRITE, READ };
} chip;
static bool pin(unsigned n) { return ((gpio[0x2A0 / 4] >> (4 * n)) & 15) != 1; }     // true: released, pulled up; an output is always low here
static void step()
{
    for (unsigned n = 6; n < 8; n++) if (!pin(n) && (gpio[0x2A4 / 4] >> n & 1)) chip.bad++;         // a line driven high
    const bool scl = pin(7), sda = pin(6) && chip.out;                                              // the line as everybody sees it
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
                if (chip.deaf || chip.shift >> 1 != 0x38) { chip.state = Chip::IDLE; chip.out = true; }
                else next = chip.shift & 1 ? Chip::READ : Chip::REGISTER;
            } else if (chip.state == Chip::REGISTER) chip.at = chip.shift;
            else { chip.writes++; if (chip.at == 0x0A || chip.at == 0x14) chip.reg[chip.at] = chip.shift; else chip.bad++; chip.at++; }
        } else if (chip.bit == 9) {
            chip.bit = 0; chip.out = true;
            if (chip.state != Chip::READ) chip.state = next;
            if (chip.state == Chip::READ) {
                if (chip.nack) chip.state = Chip::IDLE;
                else { chip.shift = chip.reg[chip.at++ & 31]; chip.out = chip.shift >> 7; }
            }
        } else if (chip.state == Chip::READ) chip.out = chip.bit == 8 ? true : chip.shift >> (7 - chip.bit) & 1;
    }
    chip.scl = scl; chip.sda = pin(6) && chip.out;
    uint32_t in = gpio[0x2A4 / 4] & ~0xC0U; if (chip.sda) in |= 0x40; if (scl) in |= 0x80;         // what the driver reads back
    gpio[0x2A4 / 4] = in;
}
static void fresh() { memset(&chip, 0, sizeof chip); chip.sda = chip.scl = chip.out = true; memset((void *) gpio, 0, sizeof gpio); gpio[0x2A0 / 4] = 0x11223344 & 0x00FFFFFF; gpio[0x2A4 / 4] = 0xC5;
    chip.reg[0] = 2; chip.reg[1] = 0x21; chip.reg[0x0A] = 0x80; chip.reg[0x14] = 0xAE; }

int main()
{
    GalaxySBitBang b; bzero(&b, sizeof b); b.gpio = gpio; b.bank = 0x2A0; b.sda = 6; b.scl = 7; b.fast = 1;
    uint8_t v = 0, d[6]; int raw[3];
    fresh(); gbb_stop(&b);
    CHECK(gmo_read(&b, 0, &v, 1) && v == 2 && gmo_read(&b, 1, &v, 1) && v == 0x21);
    CHECK((gpio[0x2A0 / 4] & 0x00FFFFFF) == (0x11223344 & 0x00FFFFFF));                     // the neighbours: touch keys and USB switch
    CHECK(gmo_sleep(&b, true) && chip.reg[0x0A] == 0x81 && chip.writes == 1); CHECK(gmo_sleep(&b, true) && chip.writes == 1);
    CHECK(gmo_sleep(&b, false) && chip.reg[0x0A] == 0x80 && chip.writes == 2);
    CHECK(gmo_setup(&b, 100000) && chip.reg[0x14] == 0xA0); CHECK(gmo_setup(&b, 10000) && chip.reg[0x14] == 0xA1);     // the maker's bits stay
    unsigned w = chip.writes; CHECK(!gmo_change(&b, 0x16, 0xFF, 1) && !gmo_change(&b, 0x0A, 0x11, 1) && !gmo_change(&b, 0x14, 0x1F, 0x20) && chip.writes == w);
    for (int x = -512; x < 512; x++) {
        int in[3] = { x, -x - 1, (x * 7) % 512 };
        for (int i = 0; i < 3; i++) { chip.reg[2 + 2 * i] = (uint8_t) ((unsigned) in[i] << 6 | (x & 1)); chip.reg[3 + 2 * i] = (uint8_t) (in[i] >> 2); }
        CHECK(gmo_read(&b, 2, d, 6)); gmo_unpack(d, raw); CHECK(raw[0] == in[0] && raw[1] == in[1] && raw[2] == in[2]);
        GalaxySMotionPacket p; gmo_packet(&p, 77, raw);
        CHECK(p.x == -in[0] * 256 && p.y == -in[1] * 256 && p.z == -in[2] * 256 && p.size == 52 && p.type == 13 && p.eventCount == 1 && p.timeStamp == 77 && p.eventTime == 77 && !p.kind && !p.more);
    }
    CHECK(chip.bad == 0 && chip.state == Chip::IDLE);
    { int up[3] = { 0, 256, 0 }; GalaxySMotionPacket p; gmo_packet(&p, 1, up); CHECK(p.x == 0 && p.y == -65536 && p.z == 0); }          // upright: iOS says y = -1
    { int flat[3] = { 0, 0, 256 }; GalaxySMotionPacket p; gmo_packet(&p, 1, flat); CHECK(p.z == -65536); }                              // on the table: z = -1
    CHECK(gmo_interval(0) == 0 && gmo_interval(1) == 10000 && gmo_interval(100000) == 100000 && gmo_interval(0xFFFFFFFF) == 1000000 && gmo_interval(16667) == 16667);
    fresh(); chip.deaf = true; CHECK(!gmo_read(&b, 0, &v, 1) && !gmo_sleep(&b, true) && !gmo_setup(&b, 1) && chip.writes == 0);
    chip.deaf = false; gbb_stop(&b); CHECK(gmo_read(&b, 0, &v, 1) && v == 2);
    { unsigned c = chip.clocks; CHECK(gmo_read(&b, 2, d, 6)); CHECK(chip.clocks - c <= 84); }                                           // 9 bytes and a little
    printf("motion-test: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
