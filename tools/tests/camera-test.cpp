// Host test of the camera code (D-093): galaxys_camera.h out of the patches. The two wires against a model of a chip at 3C, the settings of the
// capture unit against the values that Samsung's driver computes for the same picture. The model knows the same facts as the driver: it finds slips
// in the logic, not wrong facts about the real chips.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
static void step();
#define gbb_delay(b)    step()
#define GBB_IRQ_OFF()   ((void) 0)
#define GBB_IRQ_ON()    ((void) 0)
#include "galaxys_i2c.h"
#include "galaxys_camera.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

static volatile uint32_t gpio[1024];
static const unsigned BANK = 0xC0;
static struct Chip {
    bool scl = true, sda = true, out = true, deaf = false;
    enum { IDLE, ADDRESS, WRITE, READ } state = IDLE;
    int bit = 0; uint8_t shift = 0; bool nack = false; unsigned at = 0, starts = 0, stops = 0;
    std::vector<uint8_t> got, last, answer;
} chip;
static bool pin(unsigned n) { return (gpio[BANK / 4] >> 4 * n & 15) != 1; }       // released: pulled up
static void step()
{
    const bool scl = pin(1), sda = pin(0) && chip.out;
    if (scl && chip.scl && chip.sda && !sda) { chip.state = Chip::ADDRESS; chip.bit = 0; chip.got.clear(); chip.nack = false; ++chip.starts; }
    else if (scl && chip.scl && !chip.sda && sda) { if (chip.state == Chip::WRITE) chip.last = chip.got; chip.state = Chip::IDLE; ++chip.stops; }
    else if (scl && !chip.scl && chip.state != Chip::IDLE) {
        if (chip.bit < 8 && chip.state != Chip::READ) chip.shift = (uint8_t) (chip.shift << 1 | sda);
        if (chip.bit == 8 && chip.state == Chip::READ) chip.nack = sda;
        ++chip.bit;
    } else if (!scl && chip.scl && chip.state != Chip::IDLE) {
        chip.out = true;
        if (chip.bit == 9) {
            chip.bit = 0;
            if (chip.state == Chip::ADDRESS) chip.state = chip.shift & 1 ? Chip::READ : Chip::WRITE;
            else if (chip.state == Chip::READ && chip.nack) chip.state = Chip::IDLE;
        }
        if (chip.bit == 8 && chip.state != Chip::READ) {
            if (chip.state == Chip::ADDRESS) {
                if (chip.deaf || chip.shift >> 1 != 0x3C) chip.state = Chip::IDLE;
                else { chip.out = false; chip.at = 0; }
            } else { chip.got.push_back(chip.shift); chip.out = false; }
        }
        if (chip.state == Chip::READ && chip.bit < 8) {
            const uint8_t v = chip.at < chip.answer.size() ? chip.answer[chip.at] : 0xFF;
            chip.out = v >> (7 - chip.bit) & 1;
            if (chip.bit == 7) ++chip.at;
        }
    }
    chip.scl = scl; chip.sda = pin(0) && chip.out;
    gpio[(BANK + 4) / 4] = (gpio[(BANK + 4) / 4] & ~3U) | (unsigned) chip.sda | (unsigned) scl << 1;     // what the driver reads
}

static uint32_t value(const GcmWrite *w, unsigned n, unsigned reg)
{
    uint32_t v = 0xDEAD; for (unsigned i = 0; i < n; ++i) if (w[i].reg == reg) v = w[i].value; return v;
}

int main()
{
    gpio[BANK / 4] = 0x00220000;                                            // the touch screen has two pins of the same bank
    GalaxySBitBang b; memset(&b, 0, sizeof(b)); b.gpio = gpio; b.bank = BANK; b.sda = 0; b.scl = 1;
    gbb_stop(&b);
    const uint8_t size[2] = { 0x16, 0x02 }, zero = 0;
    CHECK(gcm_send(&b, GCM_SIZE, size, 2) && chip.last == std::vector<uint8_t>({ 0x54, 0x16, 0x02 }));
    CHECK(gcm_send(&b, GCM_INIT, &zero, 1) && chip.last == std::vector<uint8_t>({ 0xF0, 0x00 }));
    chip.answer = { 0x12, 0x80, 0x7F, 0x01 };
    uint8_t v[4] = { 0, 0, 0, 0 };
    CHECK(gcm_ask(&b, GCM_VERSION, &zero, 1, v, 4) && chip.last == std::vector<uint8_t>({ 0x00, 0x00 }) && !memcmp(v, chip.answer.data(), 4));
    CHECK(gcm_ask(&b, GCM_PREVIEW_STATE, 0, 0, v, 1) && v[0] == 0x12 && chip.last == std::vector<uint8_t>({ 0x6C }));
    CHECK(chip.starts == chip.stops - 1 || chip.starts == chip.stops);
    chip.deaf = true; CHECK(!gcm_send(&b, GCM_INIT, &zero, 1) && !gcm_ask(&b, GCM_VERSION, &zero, 1, v, 4)); chip.deaf = false;
    CHECK(gcm_send(&b, GCM_INIT, &zero, 1) && pin(0) && pin(1) && (gpio[BANK / 4] & 0xFFFF0000U) == 0x00220000);

    GcmWrite w[GCM_WRITES];
    const uint32_t place[4] = { 0x40000000, 0x40100000, 0x40200000, 0x40300000 };
    GcmPicture p = { 640, 480, 640, 480, false };
    unsigned n = gcm_setup(w, &p, place);
    CHECK(n && n <= GCM_WRITES && w[n - 1].reg == GCM_CAPTURE && w[n - 1].value == 0xC0000000U);
    CHECK(value(w, n, GCM_SOURCE) == 0x828081E0U && value(w, n, GCM_CONTROL) == 0x22110000U && value(w, n, GCM_WINDOW) == 0x80000000U);
    CHECK(value(w, n, GCM_PRESCALE) == 0xA0010001U && value(w, n, GCM_PRESIZE) == 0x028001E0U && value(w, n, GCM_SCALE) == 0x61008100U);
    CHECK(value(w, n, GCM_TARGET) == 0x028001E0U && value(w, n, GCM_OUTPUT) == 8 && value(w, n, GCM_AREA) == 307200 && value(w, n, GCM_ORIGINAL) == 0x01E00280U);
    CHECK(value(w, n, GCM_Y + 12) == 0x40300000 && value(w, n, GCM_CB + 12) == 0x4034B000 && value(w, n, GCM_EXTEND) == 0 && gcm_bytes(&p) == 460800);
    p.pattern = true; n = gcm_setup(w, &p, place); CHECK(value(w, n, GCM_CONTROL) == 0x2A110000U);
    const GcmPicture hd = { 1280, 720, 640, 480, false };
    n = gcm_setup(w, &hd, place);
    CHECK(value(w, n, GCM_PRESCALE) == 0x90020001U && value(w, n, GCM_PRESIZE) == 0x028002D0U && value(w, n, GCM_SCALE) == 0x01008180U);
    for (unsigned width = 32; width <= 1280; width += 16) {               // what comes out of the two steps is as wide as wanted
        unsigned ratio, shift, fine;
        CHECK(gcm_scaler(1280, width, &ratio, &shift, &fine));
        const unsigned out = (1280 / ratio << 8) / fine;
        CHECK(out >= width && out <= width + width / 64 + 1 && fine >= 0x80 && fine < 0x200 && ratio <= 32);
    }
    const GcmPicture no[] = { { 640, 480, 0, 480, false }, { 640, 480, 8, 480, false }, { 640, 480, 640, 481, false }, { 1280, 720, 16, 11, false } };
    for (const GcmPicture &x : no) CHECK(gcm_setup(w, &x, place) == 0);

    std::vector<uint8_t> picture(460800);
    p.pattern = false;
    for (unsigned y = 0; y < 480; ++y) for (unsigned x = 0; x < 640; ++x) picture[y * 640 + x] = (uint8_t) (x / 10 + y / 10 * 4);
    for (unsigned y = 0; y < 240; ++y) for (unsigned x = 0; x < 640; ++x) picture[307200 + y * 640 + x] = (uint8_t) (x & 1 ? 200 : x / 20);
    char line[129];
    for (unsigned r = 0; r < 48; ++r) {
        CHECK(gcm_row(line, picture.data(), &p, 10, r, false) == 128);
        for (unsigned x = 0; x < 64; ++x) { unsigned got; CHECK(sscanf(line + 2 * x, "%2x", &got) == 1 && got == ((x + r * 4) & 255)); }
    }
    for (unsigned r = 0; r < 24; ++r) {
        CHECK(gcm_row(line, picture.data(), &p, 20, r, true) == 128);
        for (unsigned x = 0; x < 32; ++x) { unsigned cb, cr; CHECK(sscanf(line + 4 * x, "%2x%2x", &cb, &cr) == 2 && cb == x && cr == 200); }
    }
    printf("camera: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
