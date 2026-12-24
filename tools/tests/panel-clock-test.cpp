/*
 * Host test of the panel clock (D-057): the kernel's own galaxys_panel_clock.h against simulated panels.
 * Run: tools/tests/panel-clock-test.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "galaxys_panel_clock.h"

static int bad, checks;
#define CHECK(x) do { ++checks; if (!(x)) { if (++bad <= 20) printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static const uint32_t TCON0 = 0u << 16 | 27u << 8 | 1u, TCON2 = 0x0018f9df;    /* 2 + 1 + 800 + 28 lines */
static const double UNITS = 33350000.0;                                        /* the phone's clock, per second */

struct Panel {
    double period, t0; int down;
    uint32_t con1(double t) const {
        double lines = (t - t0) / period * 831; long long all = (long long) lines; int l = (int) (all % 831);
        if (l < 2) return 0u << 13;
        if (l < 3) return 1u << 13;
        if (l >= 803) return 3u << 13 | 5u << 16;                               /* something in the counter: must not be used */
        return 2u << 13 | (uint32_t) (down ? 799 - (l - 3) : l - 3) << 16;
    }
};

static int begin(gpk_clock *k, const Panel &p, double *t)
{
    for (int tries = 0; tries < 40; ++tries) {
        double a = *t; *t += UNITS * (0.003 + (rand() % 100) * 1e-6);
        int ok = gpk_begin(k, (uint64_t) a, p.con1(a), (uint64_t) *t, p.con1(*t), (uint64_t) (UNITS * 0.010), (uint64_t) (UNITS * 0.025));
        *t += UNITS * 0.0011;
        if (ok) return 1;
    }
    return 0;
}

/* a program that switches its ticks on and off as backboardd does: which pictures is it told of, and how late? */
struct Program {
    uint64_t sent, planned; bool on;
    uint64_t last(double t) const { return (uint64_t) (t / 16.0); }             /* a picture every 16 ms, the first is number 0 */
    void arm(double t, bool first) { planned = gpk_next(last(t), sent, first); }
    /* the ticks that fall into t..until; returns the time of the first, or -1 */
    double run(double t, double until) {
        double when = -1, at;
        while (on && (at = planned * 16.0 > t ? planned * 16.0 : t) < until) {
            CHECK(planned > sent); CHECK(planned >= last(t));                   /* none twice, none of the past but the last */
            if (when < 0) when = at;
            sent = planned; t = at; arm(t, false);
        }
        return when;
    }
};

static void ticks(void)
{
    Program p = { 100, 0, true };                                               /* phone run 0161: off right after a tick, on 2 ms later */
    p.arm(1601, false); CHECK(p.run(1601, 1616.2) == 1616);
    p.on = false; p.on = true; p.arm(1618, true); CHECK(p.run(1618, 1700) == 1632);
    p = (Program) { 100, 0, true };                                             /* off, and on after the next picture has begun: at once */
    p.arm(1601, false); p.on = false; p.on = true; p.arm(1619, true); CHECK(p.run(1619, 1700) == 1619);
    p = (Program) { 100, 0, true };                                             /* switched on twice: the tick stays where it was */
    p.arm(1601, true); p.arm(1603, true); CHECK(p.run(1603, 1700) == 1616);
    for (int round = 0; round < 20000; ++round) {
        double t = 1600 + rand() % 4000 / 100.0, off, on, when;
        p = (Program) { p.last(t) - (uint64_t) (rand() % 3), 0, true };
        p.arm(t, rand() & 1);
        off = t + rand() % 5000 / 100.0; p.run(t, off); p.on = false;
        on = off + rand() % 5000 / 100.0; p.on = true;
        bool had = p.sent >= p.last(on);
        p.arm(on, true); when = p.run(on, on + 100);
        CHECK(when >= on && when - on <= 16.0);                                 /* never later than the next picture */
        if (!had) CHECK(when == on);                                            /* and at once if this one is not known yet */
    }
}

int main()
{
    static const double rates[] = { 48, 55.7, 59.9, 60, 60.1, 65.3, 72 };
    for (unsigned r = 0; r < sizeof(rates) / sizeof(rates[0]); ++r) for (int down = 0; down < 2; ++down) for (int seed = 0; seed < 20; ++seed) {
        srand(seed + 1);
        Panel p = { UNITS / rates[r], 1000.0 + rand() % 500000, down };
        double t = p.t0 + UNITS * (1 + (rand() % 1000) * 0.01), line = p.period / 831;
        gpk_clock k; gpk_init(&k, TCON0, TCON2);
        CHECK(k.total == 831 && k.before == 3 && k.lines == 800);
        CHECK(begin(&k, p, &t));
        CHECK(k.down == down);
        /* ticks as the display makes them: each one asks for the next start, wakes up to 1 ms late; pauses in between */
        uint64_t count = 0, last, sent = 0; double worst = 0;
        for (int i = 0; i < 3000; ++i) {
            CHECK(gpk_look(&k, (uint64_t) t, p.con1(t)));
            gpk_last(&k, (uint64_t) t, &last, &count);
            CHECK(last <= (uint64_t) t && t - last < p.period * 1.01);
            double off = (last - p.t0) / p.period; off -= (long long) (off + 0.5); off *= p.period;
            if (i > 100 && (off < 0 ? -off : off) > worst) worst = off < 0 ? -off : off;
            uint64_t n = count + 1 > sent + 1 ? count + 1 : sent + 1;
            CHECK(!sent || n == sent + 1 || i % 500 == 1);                        /* none left out, none twice */
            sent = n;
            t = last + (n - count) * (k.period / 256.0) + UNITS * 1e-6 * (rand() % 1000);
            if (i % 500 == 0) t += UNITS * (i % 1000 ? 7.77 : 61.3);             /* nothing moves: no ticks for a while */
        }
        CHECK(worst < 3 * line);
        CHECK(k.lost == 0);
        double hz = UNITS / (k.period / 256.0);
        CHECK(hz > rates[r] * 0.99999 && hz < rates[r] * 1.00001);
        /* the panel is started anew: found again, and the numbers go on */
        p.t0 += p.period * 0.4; int again = 0; uint64_t before = count;
        for (int i = 0; i < 400; ++i) {
            if (!gpk_look(&k, (uint64_t) t, p.con1(t))) { ++again; CHECK(begin(&k, p, &t)); }
            gpk_last(&k, (uint64_t) t, &last, &count);
            CHECK(count >= before); before = count;
            t += UNITS * 0.0163;
        }
        CHECK(again == 1);
        double off = (last - p.t0) / p.period; off -= (long long) (off + 0.5);
        CHECK(off * 831 < 3 && off * 831 > -3);
    }
    ticks();
    /* a counter that stands still, and one of nonsense */
    gpk_clock k; gpk_init(&k, TCON0, TCON2);
    CHECK(!gpk_begin(&k, 1000, 2u << 13 | 5u << 16, 101000, 2u << 13 | 5u << 16, 333500, 833750));
    CHECK(!gpk_begin(&k, 1000, 0, 101000, 0xFFFFFFFFu, 333500, 833750));
    CHECK(!k.period);
    printf("panel clock: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
