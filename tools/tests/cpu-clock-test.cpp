/*
 * Host test of the change to 1 GHz (D-091) and back for a sleep (D-092): the kernel's own galaxys_cpu_clock.h against a model of the clocks, and the voltage of the
 * processor (galaxys_charge.h) against the chip model. After every write no part may be faster than it is allowed to be, the memory has to be
 * refreshed often enough, and nobody may hang on a PLL that is not locked.
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <map>
#include "galaxys_charge_sim.h"
#define gbb_delay(b) gsim_step((b)->bank)
#define GBB_IRQ_OFF() ((void) 0)
#define GBB_IRQ_ON() ((void) 0)
#include "galaxys_charge.h"

static unsigned checks, failed;
#define CHECK(x) do { ++checks; if (!(x)) { ++failed; if (failed < 30) printf("failed, line %d: %s\n", __LINE__, #x); } } while (0)

static std::map<uint32_t, uint32_t> reg;
static unsigned lock_in, locks_fail, writes, hang_at, limit = 1000;     /* reads until the PLL is locked; how many times it will not; a status that never ends */
static uint32_t gcpu_rd(uint32_t a);
static void gcpu_wr(uint32_t a, uint32_t v);
#include "galaxys_cpu_clock.h"

static double pll(uint32_t con, bool a) { return 24.0 * (con >> 16 & 0x3FF) / (con >> 8 & 0x3F) / (1 << ((con & 7) - (a ? 1 : 0))); }
static bool locked() { return reg[GCPU_APLL_CON] >> 29 & 1; }
static double cpu_mhz, bus_mhz;
static void look()
{
    const uint32_t s0 = reg[GCPU_SRC0], s2 = reg[GCPU_SRC2], d0 = reg[GCPU_DIV0], d2 = reg[GCPU_DIV2];
    const double a = pll(reg[GCPU_APLL_CON], true), m = pll(reg[GCPU_MPLL_CON], false), a2m = a / ((d0 >> 4 & 7) + 1);
    const bool on_mpll = s0 >> 16 & 1;
    cpu_mhz = (on_mpll ? m : a) / ((d0 & 7) + 1); bus_mhz = cpu_mhz / ((d0 >> 8 & 7) + 1);
    CHECK(on_mpll || locked()); CHECK(cpu_mhz <= limit + .1); CHECK(bus_mhz <= 200.1);
    CHECK((reg[GCPU_REFRESH] & 0xFFFF) / bus_mhz <= 7.81);
    for (int i = 0; i < 8; i += 4) {
        const unsigned s = s2 >> i & 3; CHECK(s || locked());
        CHECK((s ? s == 1 ? m : 0 : a2m) / ((d2 >> i & 15) + 1) <= 200.1);
    }
}
static uint32_t gcpu_rd(uint32_t a)
{
    if (a == GCPU_APLL_CON && !locked() && lock_in && !--lock_in) reg[a] |= GCPU_LOCKED;
    if (hang_at == a) return ~0U;
    return reg[a];
}
static void gcpu_wr(uint32_t a, uint32_t v)
{
    ++writes; reg[a] = v;
    if (a == GCPU_APLL_CON) { reg[a] &= ~GCPU_LOCKED; lock_in = locks_fail ? --locks_fail, 0 : 700; }
    look();
}
static void as_found(uint32_t src2 = 0, uint32_t div2 = 0)
{
    reg.clear(); reg[GCPU_APLL_CON] = 0xA0640301; reg[GCPU_MPLL_CON] = 0xA29B0C01; reg[GCPU_SRC0] = 0x10001111; reg[GCPU_SRC2] = src2;
    reg[GCPU_SRC6] = 0x01000000; reg[GCPU_DIV0] = 0x14131330; reg[GCPU_DIV2] = div2; reg[GCPU_REFRESH] = 0x618; reg[GCPU_MCS] = 0x41;
    writes = lock_in = locks_fail = hang_at = 0; limit = 1000;
}
static bool rest_as_before(const std::map<uint32_t, uint32_t> &was, bool clocks)
{
    for (std::map<uint32_t, uint32_t>::const_iterator i = was.begin(); i != was.end(); ++i)
        if (i->first != GCPU_APLL_LOCK && (clocks || (i->first != GCPU_APLL_CON && i->first != GCPU_DIV0)) && reg[i->first] != i->second) return false;
    return true;
}
int main()
{
    /* the change itself, with the GPU and the decoder on any source */
    for (unsigned s = 0; s < 4; ++s) for (unsigned d = 0; d < 3; ++d) {
        const uint32_t s2 = (s & 1) | (s & 2) << 3, d2 = d == 0 ? (s & 1 ? 3 : 0) | (s & 2 ? 0x30 : 0) : d == 1 ? 0x33 : 0x99;
        as_found(s2, d2); const std::map<uint32_t, uint32_t> was = reg;
        look(); CHECK(cpu_mhz == 800 && bus_mhz == 200);
        CHECK(gcpu_change(true) == GCPU_DONE); look(); CHECK(cpu_mhz == 1000 && bus_mhz == 200);
        CHECK(reg[GCPU_DIV0] == 0x14131440 && rest_as_before(was, false));
        writes = 0; CHECK(gcpu_change(true) == GCPU_ALREADY && !writes);
        CHECK(gcpu_change(false) == GCPU_DONE); look(); CHECK(cpu_mhz == 800 && bus_mhz == 200 && reg[GCPU_DIV0] == 0x14131330);       /* a sleep, again and again */
        std::map<uint32_t, uint32_t> now = was; now[GCPU_APLL_CON] = reg[GCPU_APLL_CON]; CHECK(rest_as_before(now, true));
        writes = 0; CHECK(gcpu_change(false) == GCPU_ALREADY && !writes);
        for (int night = 0; night < 20; ++night) { CHECK(gcpu_change(true) == GCPU_DONE); look(); CHECK(cpu_mhz == 1000 && bus_mhz == 200); CHECK(gcpu_change(false) == GCPU_DONE); }
        look(); CHECK(cpu_mhz == 800 && bus_mhz == 200 && rest_as_before(now, true));
    }
    /* anything unknown: not one write */
    static const struct { uint32_t a, v; unsigned why; } odd[] = { { GCPU_APLL_CON, 0xA0C80601, 1 }, { GCPU_APLL_CON, 0x80640301, 1 }, { GCPU_MPLL_CON, 0x829B0C01, 2 },
        { GCPU_MPLL_CON, 0xA2850C01, 2 }, { GCPU_SRC0, 0x10011111, 3 }, { GCPU_SRC0, 0x10101111, 3 }, { GCPU_SRC0, 0x11001111, 3 }, { GCPU_SRC0, 0x10001110, 3 },
        { GCPU_DIV0, 0x14131331, 4 }, { GCPU_DIV0, 0x14131440, 4 }, { GCPU_SRC6, 0, 5 }, { GCPU_REFRESH, 0x700, 6 }, { GCPU_REFRESH, 0, 6 } };
    for (unsigned i = 0; i < sizeof(odd) / sizeof(odd[0]); ++i) {
        as_found(); reg[odd[i].a] = odd[i].v; CHECK(gcpu_unknown(false) == odd[i].why); CHECK(gcpu_change(true) == GCPU_REFUSED && !writes);
    }
    /* the PLL does not lock: 800 MHz again; not that either: on the other PLL, and nobody faster than allowed */
    as_found(); std::map<uint32_t, uint32_t> was = reg; locks_fail = 1; CHECK(gcpu_change(true) == GCPU_BACK); look(); CHECK(cpu_mhz == 800 && bus_mhz == 200);
    was[GCPU_APLL_CON] = reg[GCPU_APLL_CON]; CHECK((reg[GCPU_APLL_CON] & GCPU_PLL_BITS) == GCPU_PLL_800 && rest_as_before(was, true));
    as_found(); locks_fail = 2; CHECK(gcpu_change(true) == GCPU_ON_MPLL); look(); CHECK(cpu_mhz > 666 && cpu_mhz < 668);
    /* the way down fails: 1 GHz as before; not that either: on the other PLL */
    as_found(); CHECK(gcpu_change(true) == GCPU_DONE); was = reg; locks_fail = 1; CHECK(gcpu_change(false) == GCPU_BACK); look(); CHECK(cpu_mhz == 1000 && bus_mhz == 200);
    was[GCPU_APLL_CON] = reg[GCPU_APLL_CON]; CHECK((reg[GCPU_APLL_CON] & GCPU_PLL_BITS) == GCPU_PLL_1000 && rest_as_before(was, true));
    locks_fail = 2; CHECK(gcpu_change(false) == GCPU_ON_MPLL); look(); CHECK(cpu_mhz > 666 && cpu_mhz < 668 && bus_mhz <= 200);
    as_found(); CHECK(gcpu_change(true) == GCPU_DONE); reg[GCPU_DIV0] = 0x14131330; writes = 0; CHECK(gcpu_unknown(true) == 4 && gcpu_change(false) == GCPU_REFUSED && !writes);
    /* a status that never ends: back to 800 MHz */
    static const uint32_t hangs[] = { GCPU_DIV_STAT0, GCPU_MUX_STAT0, GCPU_MUX_STAT1 };
    for (unsigned i = 0; i < 3; ++i) { as_found(); was = reg; hang_at = hangs[i]; CHECK(gcpu_change(true) == GCPU_BACK); look(); CHECK(cpu_mhz == 800 && rest_as_before(was, true)); }

    /* the voltage: only the register that the two pins select, only up, only to 1275 mV, only from 1100 mV on */
    GalaxySBitBang b; memset(&b, 0, sizeof(b)); b.gpio = gsim_gpio; b.bank = GBAT_GPJ4; b.sda = 0; b.scl = 3;
    gsim_gpio[GBAT_GPJ4 / 4] = 0x00001000; gsim_gpio[(GBAT_GPJ4 + 4) / 4] = 9;
    gbb_set(&b, b.sda, true); gbb_set(&b, b.scl, true);
    for (unsigned pins = 0; pins < 4; ++pins) for (unsigned v = 0; v < 64; ++v) for (unsigned mode = 0; mode < 3; ++mode) {
        uint8_t *p = gsim_bus[1].reg; for (unsigned i = 0; i < 4; ++i) p[GPM_BUCK1_V1 + i] = (uint8_t) (10 + i); p[GPM_BUCK1_V1 + pins] = (uint8_t) v;
        gsim_gpio[0xC00 / 4] = (mode == 1 ? 0x11000U : mode == 2 ? 0xF1000U : 0) | 0x200002U; gsim_gpio[0xC04 / 4] = pins << 3 | 0x81;
        unsigned mv = 0; const bool ok = gpm_cpu_1275(&b, &mv);
        const bool may = mode != 2 && v >= 14 && v <= 24;
        CHECK(ok == may); CHECK(p[GPM_BUCK1_V1 + pins] == (may && v < 21 ? 21 : v)); if (mode != 2) CHECK(mv == (v > 31 ? 0 : 750 + 25 * (may && v < 21 ? 21 : v)));
        for (unsigned i = 0; i < 4; ++i) CHECK(i == pins || p[GPM_BUCK1_V1 + i] == 10 + i);
    }
    CHECK(gsim_bus[1].badWrites == 0);
    printf("%u checks, %u failed\n", checks, failed);
    return failed != 0;
}
