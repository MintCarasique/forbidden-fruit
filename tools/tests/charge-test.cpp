/*
 * Host test of the battery charge code (0090): the kernel's own galaxys_charge.h against a bit-level chip model.
 * Run: tools/tests/charge-test.sh
 */
#include <stdint.h>
#include <stdio.h>
#include "galaxys_charge_sim.h"
struct GalaxySBitBang;
static int glitch = -1;                     /* flip the read value: count of steps until SDA reads wrong */
#define gbb_delay(b) test_delay((b)->bank, (b)->gpio, (b)->sda)
static void test_delay(uint32_t bank, volatile uint32_t *gpio, unsigned sda)
{
    gsim_step(bank);
    if (glitch >= 0 && glitch-- == 0) gpio[(bank + 4) / 4] ^= 1U << sda;
}
#define GBB_IRQ_OFF()
#define GBB_IRQ_ON()
#include "galaxys_charge.h"
static int bad, checks;
#define CHECK(x) do { ++checks; if (!(x)) { ++bad; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static unsigned stood;
static void still(unsigned us) { stood += us; }

int main()
{
    GSimBus *P = &gsim_bus[1];
    GalaxySBitBang fuel = { gsim_gpio, GBAT_MP05, 1, 0 }, pmic = { gsim_gpio, GBAT_GPJ4, 0, 3 }, usb = { gsim_gpio, GBAT_GPJ3, 4, 5 };
    const GalaxySBitBang *all[3] = { &fuel, &pmic, &usb };
    gsim_gpio[GBAT_GPJ4 / 4] = 0x00001000; gsim_gpio[(GBAT_GPJ4 + 4) / 4] = 0x09;     /* as on the phone at start */
    for (int i = 0; i < 3; ++i) { gbb_set(all[i], all[i]->sda, true); gbb_set(all[i], all[i]->scl, true); }

    /* reads: every chip, every register, single and block; wrong address is not acknowledged */
    for (int i = 0; i < 3; ++i)
        for (int r = 0; r < 64; ++r) gsim_bus[i].reg[r] = (uint8_t) (r * 37 + i * 91 + 5);
    for (int i = 0; i < 3; ++i) {
        uint8_t v[8];
        for (int r = 0; r < 64; ++r) CHECK(gbb_read_regs(all[i], gsim_bus[i].addr, (uint8_t) r, v, 1) && v[0] == gsim_bus[i].reg[r]);
        CHECK(gbb_read_regs(all[i], gsim_bus[i].addr, 8, v, 8));
        for (int r = 0; r < 8; ++r) CHECK(v[r] == gsim_bus[i].reg[8 + r]);
        CHECK(!gbb_read_regs(all[i], 0x11, 0, v, 1));
        CHECK(gsim_bus[i].writes == 0);
    }

    /* the write filter, all registers and all values */
    for (int r = 0; r < 256; ++r) for (int o = 0; o < 256; ++o) for (int v = 0; v < 256; ++v) {
        bool a = gpm_write_allowed((uint8_t) r, (uint8_t) o, (uint8_t) v);
        if (!a) continue;
        bool sane = (r == 0x0C && ((v & 7) == 5 || (v & 7) == 2)) || (r == 0x0D && !(v & 0x0E) && (v & 0x30) == 0x20 && (v >> 6) == (o >> 6)) ||
                    (r == 0x1E && v == 0x11) || (r == 0x11 && v == (o | 2) && (o & 0xC0) == 0xC0) ||
                    /* USB: only its own bit, only its own half of a voltage register, only 1.1 V and 3.3 V */
                    (r == 0x11 && (v ^ o) == 4 && (o & 0x29) == 0x29) || (r == 0x12 && (v ^ o) == 0x20 && (o & 0x40)) ||
                    (r == 0x1D && (v >> 4) == (o >> 4) && (o >> 4) && (v & 15) == 6) || (r == 0x22 && (v & 15) == (o & 15) && (v >> 4) == 3) ||
                    /* the processor (D-091): from 1100 mV and more up to 1275 mV, never down and never higher */
                    (r >= 0x15 && r <= 0x18 && v == 0x15 && o >= 0x0E && o < v) ||
                    /* the cameras (D-093): one bit of their own while the panel reads on, one voltage each */
                    (r == 0x11 && (v ^ o) == 0x10 && (o & 0x29) == 0x29) || (r == 0x12 && ((v ^ o) == 4 || (v ^ o) == 2 || (v ^ o) == 1) && (o & 0x40)) ||
                    (r == 0x13 && ((v ^ o) == 0x80 || (v ^ o) == 0x40 || (v ^ o) == 0x20) && (o & 0x10)) || (r == 0x1C && v == 4) ||
                    (r == 0x23 && (v >> 5) == (o >> 5) && (v & 31) == 14) || (r == 0x24 && v == 4) || (r == 0x25 && v == 20) || (r == 0x26 && v == 6) ||
                    (r == 0x27 && v == 16) || (r == 0x28 && v == 12);
        if (!sane) { ++bad; printf("FAILED filter %02x %02x -> %02x\n", r, o, v); }
    }
    ++checks;

    /* writes: the register changes, no other one does, a second call writes nothing */
    P->reg[GPM_CHGR1] = 0x1B; P->reg[GPM_CHGR2] = 0x4F; P->reg[GPM_ONOFF1] = 0xF9; P->reg[GPM_LDO4] = 0x02;
    uint8_t before[64]; for (int r = 0; r < 64; ++r) before[r] = P->reg[r];
    GalaxySCharge c = { 0, false, 0 };
    gchg_decide(&c, true, false, 3800, 250, 0x04);
    CHECK(gchg_apply(&pmic, &c, true) == 2 && P->reg[GPM_CHGR1] == 0xDA && P->reg[GPM_CHGR2] == 0x60);
    CHECK(gchg_apply(&pmic, &c, true) == 0 && P->writes == 2);
    CHECK(gpm_set(&pmic, GPM_LDO4, 0, 0x11) == 1 && gpm_set(&pmic, GPM_ONOFF1, 0xFF, 0x02) == 1 && P->reg[GPM_ONOFF1] == 0xFB);
    CHECK(gpm_set(&pmic, GPM_ONOFF1, 0x7F, 0x02) == -1 && gpm_set(&pmic, 0x15, 0, 5) == -1 && P->reg[GPM_ONOFF1] == 0xFB);
    P->reg[GPM_ONOFF1] = 0x01; CHECK(gpm_set(&pmic, GPM_ONOFF1, 0xFF, 0x02) == -1 && P->reg[GPM_ONOFF1] == 0x01);
    for (int r = 0; r < 64; ++r) if (r != 0x0C && r != 0x0D && r != 0x11 && r != 0x1E) CHECK(P->reg[r] == before[r]);
    CHECK(P->badWrites == 0);

    /* a disturbed bus must never put a value in ONOFF1 that switches something off, nor touch another register */
    int refused = 0, reached = 0;
    for (int g = 0; g < 1200; ++g) {
        for (int r = 0; r < 64; ++r) P->reg[r] = before[r];
        P->reg[GPM_ONOFF1] = 0xF9; glitch = g;
        int rc = gpm_set(&pmic, GPM_ONOFF1, 0xFF, 0x02);
        reached += glitch < 0; glitch = -1; refused += rc < 0;
        uint8_t v; gbb_read_regs(&pmic, GBAT_MAX8998, 0, &v, 1);        /* let the bus settle */
        bool okv = P->reg[GPM_ONOFF1] == 0xF9 || P->reg[GPM_ONOFF1] == 0xFB;
        for (int r = 0; r < 64; ++r) if (r != GPM_ONOFF1 && P->reg[r] != before[r]) okv = false;
        if (!okv) printf("  step %d: ONOFF1 %02x\n", g, P->reg[GPM_ONOFF1]);
        CHECK(okv);
    }
    printf("bus disturbed at %d points: %d attempts refused, a wrong register or value would be listed above\n", reached, refused);

    /* the power of USB, from what the phone shows at start: on, off, and with a bus disturbed at any point */
    static const uint8_t regs[4] = { 0x11, 0x12, 0x1D, 0x22 }, found[4] = { 0x2B, 0x50, 0x66, 0x33 }, on[4] = { 0x2F, 0x70, 0x66, 0x33 };
    #define PUT(v) for (int r = 0; r < 64; ++r) P->reg[r] = before[r]; for (int i = 0; i < 4; ++i) P->reg[regs[i]] = (v)[i]
    #define ARE(v) (P->reg[0x11] == (v)[0] && P->reg[0x12] == (v)[1] && P->reg[0x1D] == (v)[2] && P->reg[0x22] == (v)[3])
    PUT(found); unsigned writes = P->writes;
    CHECK(gpm_usb(&pmic, true) == 0 && ARE(on) && P->writes == writes + 2);
    CHECK(gpm_usb(&pmic, true) == 0 && P->writes == writes + 2);
    CHECK(gpm_usb(&pmic, false) == 0 && ARE(found) && P->writes == writes + 4);
    static const uint8_t low[4] = { 0x2B, 0x50, 0x64, 0x03 }, odd[4] = { 0x02, 0x50, 0x66, 0x33 }, none[4] = { 0x2B, 0x50, 0x06, 0x33 };
    PUT(low); CHECK(gpm_usb(&pmic, true) == 0 && ARE(on));
    PUT(odd); CHECK(gpm_usb(&pmic, true) == 4 && ARE(odd));
    PUT(none); CHECK(gpm_usb(&pmic, true) == 0);                 /* already 1.1 V: nothing to write, so nothing to doubt */
    { static const uint8_t z[4] = { 0x2B, 0x50, 0x02, 0x33 }; PUT(z); CHECK(gpm_usb(&pmic, true) == 1 && ARE(z)); }
    reached = refused = 0;
    for (int turn = 0; turn < 3; ++turn) for (int g = 0; g < 6000; ++g) {
        const uint8_t *from = turn == 1 ? on : turn == 2 ? low : found;
        PUT(from); glitch = g;
        refused += gpm_usb(&pmic, turn != 1) != 0;
        reached += glitch < 0; glitch = -1;
        uint8_t v; gbb_read_regs(&pmic, GBAT_MAX8998, 0, &v, 1);
        bool okv = true;
        for (int i = 0; i < 4; ++i) okv &= P->reg[regs[i]] == from[i] || P->reg[regs[i]] == (turn == 1 ? found : on)[i];
        for (int r = 0; r < 64; ++r) if (r != 0x11 && r != 0x12 && r != 0x1D && r != 0x22 && P->reg[r] != before[r]) okv = false;
        if (!okv) printf("  USB, turn %d, step %d: %02x %02x %02x %02x\n", turn, g, P->reg[0x11], P->reg[0x12], P->reg[0x1D], P->reg[0x22]);
        CHECK(okv);
    }
    printf("USB power, bus disturbed at %d points: %d attempts refused\n", reached, refused);

    /* the power of the cameras: the same, from the switches the phone shows at start and voltages of a chip that nobody has set */
    {
        static const uint8_t at[10] = { 0x11, 0x12, 0x13, 0x1C, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28 };
        static const uint8_t off[10] = { 0x2B, 0x50, 0x10, 0x02, 0x4A, 0x02, 0x11, 0x0C, 0x0C, 0x0A }, lit[10] = { 0x3B, 0x57, 0xF0, 4, 0x4E, 4, 20, 6, 16, 12 };
        #define CPUT(v) do { for (int r = 0; r < 64; ++r) P->reg[r] = before[r]; for (int i = 0; i < 10; ++i) P->reg[at[i]] = (v)[i]; } while (0)
        #define CARE(v, from) ({ bool same = true; for (int i = from; i < 10; ++i) same &= P->reg[at[i]] == (v)[i]; same; })
        #define COFF() (P->reg[0x11] == 0x2B && P->reg[0x12] == 0x50 && P->reg[0x13] == 0x10)
        CPUT(off); writes = P->writes;
        CHECK(gpm_camera(&pmic, true, still) == 0 && CARE(lit, 0) && P->writes == writes + 14 && stood == 1300);
        CHECK(gpm_camera(&pmic, true, still) == 0 && P->writes == writes + 14);
        CHECK(gpm_camera(&pmic, false, still) == 0 && COFF() && CARE(lit, 3) && P->writes == writes + 21);
        CHECK(gpm_camera(&pmic, true, still) == 0 && CARE(lit, 0) && P->writes == writes + 28);      /* the voltages are still there */
        P->reg[0x11] = 0x3F; P->reg[0x12] = 0x77; CHECK(gpm_camera(&pmic, false, still) == 0 && P->reg[0x11] == 0x2F && P->reg[0x12] == 0x70);    /* USB stays on */
        CPUT(off); P->reg[0x11] = 0x3B; writes = P->writes;     /* one is on already, with another voltage: hands off */
        CHECK(gpm_camera(&pmic, true, still) == 1 && P->reg[0x1C] == 2 && P->reg[0x12] == 0x50 && P->reg[0x13] == 0x10);
        CPUT(off); P->reg[0x1C] = 0x42; CHECK(gpm_camera(&pmic, true, still) == 1 && P->reg[0x1C] == 0x42 && COFF());   /* bits nobody knows */
        CPUT(off); P->reg[0x13] = 0x00; CHECK(gpm_camera(&pmic, true, still) == 0x10 && P->reg[0x11] == 0x2B && P->reg[0x12] == 0x50 && !P->reg[0x13]);  /* the panel does not read on */
        reached = refused = 0;
        for (int turn = 0; turn < 2; ++turn) for (int g = 0; g < 24000; g += 1 + g % 3) {
            const uint8_t *from = turn ? lit : off;
            CPUT(from); glitch = g;
            const unsigned rc = gpm_camera(&pmic, !turn, still);
            refused += rc != 0; reached += glitch < 0; glitch = -1;
            uint8_t v; gbb_read_regs(&pmic, GBAT_MAX8998, 0, &v, 1);
            bool okv = (P->reg[0x11] & 0xEF) == 0x2B && (P->reg[0x12] & 0xF8) == 0x50 && (P->reg[0x13] & 0x1F) == 0x10;
            for (int i = 3; i < 10; ++i) okv &= P->reg[at[i]] == off[i] || P->reg[at[i]] == lit[i];
            if (!turn && !rc) okv &= CARE(lit, 0);
            if (turn && !rc) okv &= COFF();
            for (int i = 0; i < 7; ++i) if (P->reg[gpmCamera[i].onoff] & gpmCamera[i].bit) okv &= P->reg[gpmCamera[i].voltage] == lit[3 + i];    /* on only with the right voltage */
            for (int r = 0; r < 64; ++r) { bool ours = false; for (int i = 0; i < 10; ++i) ours |= at[i] == r; if (!ours && P->reg[r] != before[r]) okv = false; }
            if (!okv) printf("  camera, turn %d, step %d: %02x %02x %02x\n", turn, g, P->reg[0x11], P->reg[0x12], P->reg[0x13]);
            CHECK(okv);
        }
        printf("camera power, bus disturbed at %d points: %d attempts refused\n", reached, refused);
    }

    /* temperature: Samsung's own points, monotonic, limits */
    CHECK(gchg_temp(966) == 250 && gchg_temp(457) == 500 && gchg_temp(1559) == 0 && gchg_temp(264) == 650 && gchg_temp(1667) == -70);
    static const int check[][2] = { { 595, 420 }, { 487, 480 }, { 806, 320 }, { 1037, 220 }, { 1251, 130 }, { 1396, 70 }, { 1491, 30 }, { 354, 570 } };
    for (unsigned i = 0; i < 8; ++i) { int d = gchg_temp(check[i][0]) - check[i][1]; CHECK(d >= -7 && d <= 7); }
    for (int a = 51; a <= 2500; ++a) CHECK(gchg_temp(a) <= gchg_temp(a - 1 < 50 ? 50 : a - 1));
    CHECK(gchg_temp(0) == GCHG_NO_TEMP && gchg_temp(4095) == GCHG_NO_TEMP);

    /* rules */
    c.stop = 0;
    gchg_decide(&c, true, false, 3800, 250, 0x40); CHECK(c.wall && c.chgr1 == GCHG_CHGR1_AC && !c.stop);
    gchg_decide(&c, true, false, 3800, GCHG_NO_TEMP, 0x40); CHECK(c.chgr1 == GCHG_CHGR1_USB && !c.stop);
    gchg_decide(&c, true, false, 3800, 500, 0x40); CHECK(c.stop == GCHG_HOT);
    gchg_decide(&c, true, false, 3800, 450, 0x40); CHECK(c.stop == GCHG_HOT);
    gchg_decide(&c, true, false, 3800, GCHG_NO_TEMP, 0x40); CHECK(c.stop == GCHG_HOT);
    gchg_decide(&c, true, false, 3800, 420, 0x40); CHECK(!c.stop);
    gchg_decide(&c, true, false, 3800, 0, 0x04); CHECK(c.stop == GCHG_COLD);
    gchg_decide(&c, true, false, 3800, 20, 0x04); CHECK(!c.stop);
    gchg_decide(&c, true, true, 3900, 250, 0x04); CHECK(!c.stop);                       /* top-off far from 4.2 V */
    gchg_decide(&c, true, true, 4190, 250, 0x04); CHECK(c.stop == GCHG_FULL);
    CHECK(gchg_apply(&pmic, &c, true) >= 1 && (P->reg[GPM_CHGR2] & 1));
    gchg_decide(&c, true, false, 4100, 250, 0x04); CHECK(c.stop == GCHG_FULL);
    gchg_decide(&c, true, false, 4070, 250, 0x04); CHECK(!c.stop);
    CHECK(gchg_apply(&pmic, &c, true) == 1 && !(P->reg[GPM_CHGR2] & 1));
    c.stop = GCHG_HOT | GCHG_FULL; gchg_decide(&c, false, false, 3800, 600, 0); CHECK(!c.stop && c.chgr1 == GCHG_CHGR1_USB);
    /* no cable: the chip keeps both registers in reset; the driver must not write, and must set them after a re-plug */
    unsigned w = P->writes;
    gsim_vdcin = false;
    for (int i = 0; i < 20; ++i) { gchg_decide(&c, false, false, 3700, 250, 0); CHECK(gchg_apply(&pmic, &c, false) == 0); }
    CHECK(P->writes == w && gpm_set(&pmic, GPM_CHGR1, 0, GCHG_CHGR1_AC) == -1 && P->reg[GPM_CHGR1] == 0x0A);
    gsim_vdcin = true;
    gchg_decide(&c, true, false, 3800, 250, 0x40);
    CHECK(gchg_apply(&pmic, &c, true) == 2 && P->reg[GPM_CHGR1] == 0x5D && P->reg[GPM_CHGR2] == 0xA0);
    /* the chip acknowledges the settings and does not take them (run 0195): said so, nothing else touched, and taken by a later try */
    for (int turn = 0; turn < 8; ++turn) {
        GpmTrace t[2];
        P->reg[GPM_CHGR1] = 0x0A; P->reg[GPM_CHGR2] = 0x80; gsim_refuse = (unsigned) turn;
        for (int r = 0; r < 64; ++r) before[r] = P->reg[r];
        int tries = 1;
        while (gchg_apply(&pmic, &c, true, t) < 0 && tries < 20) {
            ++tries;
            CHECK(t[0].step == 8 || t[1].step == 8);
            for (int i = 0; i < 2; ++i) CHECK(t[i].step == 0 || (t[i].step == 8 && t[i].where == 0 && t[i].got == t[i].old && t[i].got != t[i].want && t[i].old == (i ? 0x80 : 0x0A)));
        }
        CHECK(tries == turn / 2 + (turn & 1) + 1 && gsim_refuse == 0 && P->reg[GPM_CHGR1] == 0x5D && P->reg[GPM_CHGR2] == 0xA0);
        for (int r = 0; r < 64; ++r) if (r != 0x0C && r != 0x0D) CHECK(P->reg[r] == before[r]);
        CHECK(gchg_apply(&pmic, &c, true, t) == 0 && t[0].step == 0 && t[1].step == 0);
    }
    /* a disturbed bus: the trace names a step whenever the write fails, and none when it is good */
    unsigned seen[9] = { 0 };
    for (int g = 0; g < 1200; ++g) {
        GpmTrace t;
        P->reg[GPM_CHGR1] = 0x0A; glitch = g;
        const int rc = gpm_set(&pmic, GPM_CHGR1, 0, GCHG_CHGR1_USB, &t);
        glitch = -1;
        CHECK((rc < 0) == (t.step != 0) && t.step <= 8 && (t.step < 4 || t.step > 6 || t.where));
        ++seen[t.step <= 8 ? t.step : 0];
        uint8_t v; gbb_read_regs(&pmic, GBAT_MAX8998, 0, &v, 1);
    }
    CHECK(seen[4] && seen[5] && seen[6]);
    printf("a write disturbed, by step:"); for (int i = 0; i < 9; ++i) printf(" %u", seen[i]); printf("\n");
    { GpmTrace t; CHECK(gpm_set(&pmic, 0x15, 0, 5, &t) == -1 && t.step == 3); }
    /* it never gives up: 15 looks one after the other, then those every 20 s; the log gets less */
    CHECK(!gchg_soon(0) && gchg_soon(1) && gchg_soon(14) && !gchg_soon(15));
    unsigned told = 0; for (unsigned n = 1; n <= 1000; ++n) told += gchg_tell(n);
    CHECK(gchg_tell(0) && gchg_tell(1) && told == 3 + 33);
    printf("%d checks, %d failed\n", checks, bad);
    return bad != 0;
}
