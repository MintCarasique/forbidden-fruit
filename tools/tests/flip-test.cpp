/*
 * Host test of the panel's buffers (D-059): the kernel's own galaxys_flip.h against a simulated display controller that takes
 * a new address only when it begins a picture. Drawing into the buffer that is being sent is a tear.
 * Run: tools/tests/flip-test.sh
 */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include "galaxys_flip.h"

static int bad, checks, tears;
#define CHECK(x) do { ++checks; if (!(x)) { if (++bad <= 20) printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)
static const double UNITS = 33350000.0;                 /* the phone's clock, per second */

struct Panel {
    double period, t; long long picture; uint32_t set, sent;
    Panel(double hz) : period(UNITS / hz), t(12345), picture(0), set(0), sent(0) { picture = (long long) (t / period); }
    void to(double when) { long long p = (long long) (when / period); if (p > picture) { sent = set; picture = p; } t = when; }
    int line() const { int l = (int) ((t / period - (double) picture) * 831) - 3; return l < 0 || l >= 800 ? -1 : l; }
};

int main()
{
    static const double rates[] = { 55, 60, 62.46, 65 };
    for (unsigned r = 0; r < 4; ++r) for (int mode = 0; mode < 5; ++mode) for (int seed = 0; seed < 20; ++seed) {
        srand(seed + 1);
        Panel p(rates[r]);
        gpf f = { 0, 0, 0, -1, (uint64_t) (UNITS / 62.46), 831, 0, 0 };
        long long shown = 0; uint32_t before = 0;
        for (int i = 0; i < 4000; ++i) {
            /* pauses between frames: one a picture with jitter; at random; two in one picture; long ones; exactly one a picture */
            double work = UNITS * (0.003 + (rand() % 3000) * 1e-6), pause;
            if (mode == 0) pause = p.period - work + UNITS * 1e-6 * (rand() % 2000 - 1000);
            else if (mode == 1) pause = UNITS * 1e-6 * (rand() % 40000);
            else if (mode == 2) pause = UNITS * 1e-6 * (rand() % 600);
            else if (mode == 3) pause = UNITS * (rand() % 50 ? 0.012 : 3.0);
            else { work = UNITS * 0.0038; pause = p.period - work; }
            if (pause < 0) pause = 0;
            p.to(p.t + pause);
            uint32_t b = gpf_choose(&f, (uint64_t) p.t, p.line());
            CHECK(b < GPF_BUFFERS);
            /* the GPU draws: the buffer must not be on the panel at any time until it is done */
            for (int k = 0; k < 8; ++k) { p.to(p.t + work / 8); if (p.sent == b) ++tears; CHECK(p.sent != b); }
            while (p.line() < 0 || p.line() > 791) p.to(p.t + UNITS * 20e-6);           /* as gp_flip does */
            p.set = b;
            gpf_flip(&f, b, (uint64_t) p.t, p.line());
            CHECK(f.shown == p.sent);
            if (p.sent != before) { before = p.sent; ++shown; }
        }
        CHECK(f.flips == 4000);
        if (mode == 1 || mode == 3) CHECK(shown > 2000);
        if (mode == 4) CHECK(shown > 3900);
    }
    printf("panel buffers: %d checks, %d failed, %d tears\n", checks, bad, tears);
    return bad != 0;
}
