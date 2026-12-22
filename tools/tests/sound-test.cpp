/*
 * Host test of the sound code (0111): the kernel's own galaxys_i2c.h and galaxys_sound.h against a bit-level I2C codec
 * model and an interpreter of the DMA program. Run: tools/tests/sound-test.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static int bad, checks;
#define CHECK(x) do { ++checks; if (!(x)) { ++bad; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

/* the codec: 7-bit address 0x1A, 16-bit registers and values, both high byte first */
static uint32_t gpio[0x1000 / 4];
static uint16_t reg[0x1000];
static struct { bool sda, scl, active, out, outbit; int bits; uint32_t shift; unsigned byte; uint16_t addr; uint8_t sel; } chip;
static unsigned writes, stops, stuckServo;
static struct { uint16_t reg, val; } journal[4096];
struct GalaxySBitBang;
static void chip_step(uint32_t bank, unsigned sdaPin, unsigned sclPin)
{
    bool mSda = ((gpio[bank / 4] >> (4 * sdaPin)) & 0xF) == 0, mScl = ((gpio[bank / 4] >> (4 * sclPin)) & 0xF) == 0;
    bool sda = mSda && !(chip.out && !chip.outbit), scl = mScl;
    if (chip.scl && scl && chip.sda && !sda && mSda == false) { chip.active = true; chip.bits = 0; chip.byte = 0; chip.shift = 0; chip.out = false; sda = mSda; }
    else if (chip.scl && scl && !chip.sda && sda && mSda) { chip.active = false; chip.out = false; stops++; }
    else if (chip.active && !chip.scl && scl) {                     /* rising clock: sample */
        if (chip.bits < 8 && !(chip.byte && (chip.sel & 1))) chip.shift = (chip.shift << 1) | sda;
        if (chip.bits == 8 && chip.byte && (chip.sel & 1) && sda) chip.active = false;  /* master: no more */
        chip.bits++;
    } else if (chip.active && chip.scl && !scl) {                   /* falling clock: drive */
        chip.out = false;
        bool reading = chip.byte && (chip.sel & 1);
        if (chip.bits == 8 && !reading) {                           /* a byte came in: acknowledge */
            uint8_t v = (uint8_t) chip.shift;
            bool ack = true;
            if (chip.byte == 0) { chip.sel = v; ack = (v >> 1) == 0x1A; }
            else if (chip.byte == 1) chip.addr = (uint16_t) (v << 8);
            else if (chip.byte == 2) chip.addr |= v;
            else if (chip.byte & 1) reg[0xFFF] = v;                 /* high byte waits */
            else {
                uint16_t val = (uint16_t) (reg[0xFFF] << 8 | v);
                if (writes < 4096) { journal[writes].reg = chip.addr; journal[writes].val = val; }
                writes++;
                if (chip.addr == 0) memset(reg, 0, sizeof(reg));
                else reg[chip.addr & 0xFFF] = chip.addr == 0x54 && !stuckServo ? val & 3 : val;
                reg[0] = 0x8994;
            }
            chip.out = ack; chip.outbit = false;
            if (!ack) chip.active = false;
        } else if (chip.bits >= 9) { chip.bits = 0; chip.byte++; chip.shift = 0; }
        if (chip.active && chip.byte && (chip.sel & 1) && chip.bits < 8) {
            uint16_t v = reg[chip.addr & 0xFFF];
            uint8_t b = (chip.byte & 1) ? v >> 8 : v & 0xFF;
            chip.out = true; chip.outbit = (b >> (7 - chip.bits)) & 1;
        }
    }
    sda = mSda && !(chip.out && !chip.outbit);
    chip.sda = sda; chip.scl = scl;
    uint32_t *dat = &gpio[(bank + 4) / 4];
    *dat = (*dat & ~(1U << sdaPin | 1U << sclPin)) | (uint32_t) sda << sdaPin | (uint32_t) scl << sclPin;
}
#define gbb_delay(b) chip_step((b)->bank, (b)->sda, (b)->scl)
#define GBB_IRQ_OFF()
#define GBB_IRQ_ON()
#include "galaxys_i2c.h"
static GalaxySBitBang codecBus = { gpio, 0x360, 3, 2 };
static bool gsnd_write(uint16_t r, uint16_t v) { return gbb_write16(&codecBus, 0x1A, r, v); }
static bool gsnd_read(uint16_t r, uint16_t *v) { return gbb_read16(&codecBus, 0x1A, r, v); }
static unsigned slept;
#define gsnd_ms(ms) (slept += (ms))
#include "galaxys_sound.h"

/* the PL330: only what the program may contain; anything else fails */
static uint32_t dma_steps, dma_next, dma_wrong;
static void dma_run(const uint8_t *p, unsigned len, uint32_t ring, uint32_t words, uint32_t fifo, unsigned peri, uint32_t stores)
{
    uint32_t sar = 0, dar = 0, ccr = 0, fifoWord = 0; unsigned lc[2] = { 0, 0 }, pc = 0, waited = 0, held = 0, fresh = 0;
    dma_steps = dma_next = dma_wrong = 0;
    while (dma_next < stores && dma_wrong == 0) {
        if (pc >= len || dma_steps++ > stores * 8 + 1000) { dma_wrong = 1; break; }
        switch (p[pc]) {
        case 0xBC: { uint32_t v; memcpy(&v, p + pc + 2, 4); (p[pc + 1] == 0 ? sar : p[pc + 1] == 1 ? ccr : dar) = v; pc += 6; break; }
        case 0x35: fresh = p[pc + 1] == peri << 3; pc += 2; break;  /* 0113: a served request stays until it is flushed */
        case 0x13: pc++; break;
        case 0x20: lc[0] = p[pc + 1]; pc += 2; break;
        case 0x22: lc[1] = p[pc + 1]; pc += 2; break;
        case 0x30: if (p[pc + 1] != peri << 3 || !fresh || waited || held) dma_wrong = 2; waited = 1; pc += 2; break;
        case 0x04: if (!waited || held) dma_wrong = 3; held = 1; fifoWord = sar; sar += (ccr & 1) ? 4 : 0; pc++; break;
        case 0x29: if (!held || p[pc + 1] != peri << 3 || dar != fifo) dma_wrong = 4;
                   if (fifoWord != ring + 4 * (dma_next % words)) dma_wrong = 5;
                   dma_next++; held = waited = fresh = 0; dar += (ccr >> 14 & 1) ? 4 : 0; pc += 2; break;
        case 0x38: if (lc[0]) { lc[0]--; pc -= p[pc + 1]; } else pc += 2; break;
        case 0x3C: if (lc[1]) { lc[1]--; pc -= p[pc + 1]; } else pc += 2; break;
        case 0x28: pc -= p[pc + 1]; break;
        default: dma_wrong = 6;
        }
    }
    if ((ccr >> 1 & 7) != 2 || (ccr >> 15 & 7) != 2 || (ccr >> 4 & 15) || (ccr >> 18 & 15)) dma_wrong = 7;
}

int main(int argc, char **argv)
{
    /* I2C */
    chip.sda = chip.scl = true; reg[0] = 0x8994;
    gbb_set(&codecBus, 3, true); gbb_set(&codecBus, 2, true);
    uint16_t v = 0;
    CHECK(gsnd_read(0, &v) && v == 0x8994);
    CHECK(gsnd_write(0x402, 0x01A5) && reg[0x402] == 0x01A5 && writes == 1);
    CHECK(gsnd_read(0x402, &v) && v == 0x01A5);
    CHECK(!gbb_write16(&codecBus, 0x1B, 0x402, 0) && reg[0x402] == 0x01A5);
    CHECK(!gbb_read16(&codecBus, 0x36, 0x402, &v));
    for (int i = 0; i < 2000; i++) {
        uint16_t r = (uint16_t) (1 + rand() % 0xFFE), w = (uint16_t) rand();
        if (r == 0x54) continue;
        CHECK(gsnd_write(r, w) && gsnd_read(r, &v) && v == w);
    }

    /* codec: state after each step */
    writes = 0;
    CHECK(gsnd_codec_start());
    CHECK(reg[0x220] == 5 && reg[0x200] == 0x11 && reg[0x302] == 0x7000 && reg[0x420] == 0x200 && reg[1] == 3 && reg[5] == 0x303);
    unsigned fll = 0, master = 0;
    for (unsigned i = 0; i < writes; i++) { if (journal[i].reg == 0x220) fll = i; if (journal[i].reg == 0x302) master = i; }
    CHECK(fll && master > fll);
    /* 0112: measuring the master clock and back: the clock source changes only while the codec's clock is off */
    writes = 0;
    CHECK(gsnd_clock_direct() && reg[0x200] == 3 && reg[0x220] == 0);
    CHECK(gsnd_clock_fll() && reg[0x200] == 0x11 && reg[0x220] == 5 && reg[0x221] == 0x700 && reg[0x222] == 0x86C2 && reg[0x223] == 0xE5 && reg[0x224] == 0xC88);
    uint16_t clocking = 0x11;
    for (unsigned i = 0; i < writes; i++) {
        if (journal[i].reg == 0x220) CHECK(clocking == 0);
        if (journal[i].reg == 0x200) { CHECK(!clocking || !journal[i].val); clocking = journal[i].val; }
    }
    CHECK(gsnd_near(44100, 44100) && gsnd_near(43500, 44100) && !gsnd_near(48000, 44100) && !gsnd_near(61953, 44100) && !gsnd_near(0, 44100));
    CHECK(gsnd_path(GSND_SPEAKER) && reg[1] == 0x1003 && reg[3] == 0x100 && reg[0x420] == 0x80 && reg[0x26] == 0x179 && !(reg[0x27] & 0x40) && reg[0x25] == 0x160);
    CHECK(gsnd_path(GSND_HEADPHONES) && reg[1] == 0x303 && reg[3] == 0x30 && reg[0x420] == 0 && reg[0x60] == 0xEE && reg[0x4C] == 0x9F25 && reg[0x36] == 0);
    gsnd_servo_offset = 0; stuckServo = 1;                          /* the servo never ends: the shorts must stay */
    writes = 0;
    CHECK(!gsnd_path(GSND_HEADPHONES) && reg[1] == 3 && reg[0x60] == 0 && reg[0x420] == 0x200);
    for (unsigned i = 0; i < writes; i++) CHECK(!(journal[i].reg == 0x60 && (journal[i].val & 0x88)));
    stuckServo = 0;
    CHECK(gsnd_path(GSND_OFF) && reg[1] == 3 && reg[3] == 0 && reg[0x420] == 0x200);

    /* volume: monotonous, never above 0 dB */
    int prev = -1;
    for (int db = -124; db <= 20; db++) { int c = gsnd_volume_code(db, false); CHECK(c >= prev && c <= 0xC0); prev = c; }
    CHECK(gsnd_volume_code(0, false) == 0xC0 && gsnd_volume_code(-12, false) == 0xC0 - 32 && gsnd_volume_code(0, true) == 0 && gsnd_volume_code(-62, false) == 0);

    /* 0115: the output that is connected; silence until iOS has opened it; the other one's level if it never does */
    for (int m = 0; m < 8; m++) {
        GSndLevel ours = { -30, (m & 1) != 0 }, other = { -6, (m & 2) != 0 }, l = gsnd_level_for(ours, other, (m & 4) != 0);
        if (!(m & 1)) CHECK(l.db == -30 && !l.mute);
        else if (m == 5) CHECK(l.db == -6 && !l.mute);
        else CHECK(l.mute);
    }

    /* 0116: ringtones on both outputs */
    GSndTrim trim = { -16, 0 };
    writes = 0; stuckServo = 0;
    CHECK(gsnd_path(GSND_BOTH, trim) && reg[1] == 0x1303 && reg[3] == 0x130 && reg[0x420] == 0x80 && reg[0x60] == 0xEE && reg[0x4C] == 0x9F25 && reg[0x36] == 2);
    CHECK(reg[0x1C] == (0x1C0 | (0x2D - 16)) && reg[0x1D] == reg[0x1C] && reg[0x26] == 0x179 && !(reg[0x27] & 0x40));
    bool muted = false;                                             /* silent until the stages have their values */
    for (unsigned i = 0; i < writes; i++) {
        if (journal[i].reg == 0x420) muted = (journal[i].val & 0x200) != 0;
        else if (journal[i].reg != 0x54) CHECK(muted);
    }
    CHECK(!muted);
    CHECK(gsnd_path(GSND_HEADPHONES) && reg[1] == 0x303 && reg[3] == 0x30 && reg[0x36] == 0 && reg[0x420] == 0 && reg[0x1C] == 0x1ED && reg[0x1D] == 0x1ED);
    CHECK(gsnd_path(GSND_SPEAKER) && reg[1] == 0x1003 && reg[3] == 0x100 && reg[0x60] == 0 && reg[0x26] == 0x179 && reg[0x2D] == 0);
    stuckServo = 1;                                                 /* the headphones fail: the speaker alone */
    CHECK(!gsnd_path(GSND_BOTH, trim) && reg[1] == 0x1003 && reg[3] == 0x100 && reg[0x60] == 0 && reg[0x420] == 0x80 && reg[0x36] == 2);
    stuckServo = 0;
    CHECK(gsnd_path(GSND_OFF) && reg[1] == 3 && reg[3] == 0);
    for (int m = 0; m < 16; m++) {
        GSndLevel ear = { -20, (m & 1) != 0 }, speaker = { -8, (m & 2) != 0 };
        GSndPath p = gsnd_choose((m & 8) != 0, (m & 4) != 0, ear, speaker);
        CHECK(p == (!(m & 8) ? GSND_OFF : !(m & 4) ? GSND_SPEAKER : (m & 3) ? GSND_HEADPHONES : GSND_BOTH));
    }
    /* each output has the level iOS wants, and between two mixes neither is louder than the louder of its two levels */
    GSndMix last = GSndMix(); int lastEar = 0, lastSpeaker = 0;
    last.mute = true; lastEar = lastSpeaker = -999;
    for (int i = 0; i < 4000; i++) {
        GSndLevel ear = { rand() % 63 - 62, false }, speaker = { rand() % 63 - 62, false };
        int master = rand() % 4 ? 0 : -(rand() % 20);
        bool mute = rand() % 10 == 0;
        GSndMix to = gsnd_mix(GSND_BOTH, ear, ear, speaker, master, mute);
        int e = mute || ear.db + master <= -62 ? -999 : ear.db + master, sp = mute || speaker.db + master <= -62 ? -999 : speaker.db + master;
        if (i == 0) { gsnd_volume(0, true); gsnd_trim(to.trim); last.trim = to.trim; }
        uint16_t d = reg[0x402], a = reg[0x1C], b = reg[0x26];
        writes = 0;
        CHECK(gsnd_mix_set(last, to));
        for (unsigned k = 0; k <= writes; k++) {
            double level = (d & 0xFF) ? ((d & 0xFF) - 0xC0) * 0.375 : -999;
            double le = !(a & 0x40) || level < -900 ? -999 : level + (a & 0x3F) - 0x2D, ls = !(b & 0x40) || level < -900 ? -999 : level + (b & 0x3F) - 0x39;
            double me = lastEar > e ? lastEar : e, ms = lastSpeaker > sp ? lastSpeaker : sp;
            /* a stage at its end (0) is 45 dB below normal for the ears and 57 for the speaker: near silence, not the exact level */
            CHECK((ls <= ms + 0.6 || ((b & 0x3F) == 0 && ls <= -57)) && (le <= me + 0.6 || ((a & 0x3F) == 0 && le <= -45)));
            if (k == writes) {
                if (e < -900) CHECK(le < -900); else CHECK(le > e - 0.6 && (le < e + 0.6 || ((a & 0x3F) == 0 && le <= -45)));
                if (sp < -900) CHECK(ls < -900); else CHECK(ls > sp - 0.6 && (ls < sp + 0.6 || ((b & 0x3F) == 0 && ls <= -57)));
                break;
            }
            if (journal[k].reg == 0x402) d = journal[k].val;
            if (journal[k].reg == 0x1C) a = journal[k].val;
            if (journal[k].reg == 0x26) b = journal[k].val;
        }
        last = to; lastEar = e; lastSpeaker = sp;
    }

    /* DMA program: three rounds and a bit */
    for (int barrier = 0; barrier < 2; barrier++) {
        uint8_t prog[256]; memset(prog, 0xFF, sizeof(prog));
        unsigned n = gsnd_dma_program(prog, 0x34560000, 16384, 0xEEE30010, 10, false, barrier);
        CHECK(n < 128);
        dma_run(prog, n, 0x34560000, 16384, 0xEEE30010, 10, 16384 * 3 + 77);
        CHECK(dma_wrong == 0); if (dma_wrong) printf("dma: %u after %u\n", dma_wrong, dma_next);
        printf("DMA program, %u bytes:", n); for (unsigned i = 0; i < n; i++) printf(" %02x", prog[i]); printf("\n");
    }

    /* time: readings up to 60 us late, a rate a little off, over ten minutes */
    GSndClock c; uint64_t t0 = 5000000000ULL; const double rate = 44099.986; int64_t worst = 0; uint64_t lastWrap = 0, rounds = 0;
    gsnd_clock_start(&c, 100, t0);
    for (uint64_t t = t0; t < t0 + 600000000000ULL; t += 46000000 + rand() % 3000000) {
        double frames = 100 + (double) (t - t0) * rate / 1e9;
        uint64_t whole = (uint64_t) frames;
        if (gsnd_clock_look(&c, (uint32_t) (whole % 16384), t + rand() % 60000, 16384)) {
            CHECK(c.rounds == whole / 16384 && c.rounds == rounds + 1); rounds = c.rounds;
            double real = (double) t0 + ((double) c.rounds * 16384 - 100) / rate * 1e9;
            int64_t off = (int64_t) ((double) c.wrap - real); if (llabs(off) > worst) worst = llabs(off);
            CHECK(!lastWrap || (c.wrap > lastWrap && c.wrap <= t + 60000)); lastWrap = c.wrap;
        }
    }
    printf("clock: %llu rounds, worst error %lld us\n", (unsigned long long) rounds, (long long) worst / 1000);
    CHECK(rounds > 1600 && worst < 120000);

    /* start sound: loud enough, no clipping, ends in silence */
    GSndChime ch; gsnd_chime_start(&ch); int peak = 0, step = 0, was = 0; static int16_t pcm[GSND_CHIME_FRAMES + 10];
    for (int i = 0; i < GSND_CHIME_FRAMES + 10; i++) {
        int s = pcm[i] = gsnd_chime_next(&ch);
        if (abs(s) > peak) peak = abs(s);
        if (abs(s - was) > step) step = abs(s - was);
        was = s;
    }
    printf("chime: peak %d, biggest step %d\n", peak, step);
    CHECK(peak > 3000 && peak < 9000 && step < 1000 && pcm[GSND_CHIME_FRAMES] == 0 && abs(pcm[GSND_CHIME_FRAMES - 1]) < 50);
    if (argc > 1) { FILE *f = fopen(argv[1], "wb"); if (f) { fwrite(pcm, 2, GSND_CHIME_FRAMES, f); fclose(f); } }
    printf("%d checks, %d failed\n", checks, bad);
    return bad != 0;
}
