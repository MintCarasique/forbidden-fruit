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

/*
 * D-060: frames that are finished some time after each picture begins, now and then too late. Every frame should be on the
 * panel for one picture. Returns the frames in a thousand that were never shown; repeats: pictures without a new frame.
 */
static int pace(int queue, double middle, double spread, int seed, int *repeats)
{
    enum { FRAMES = 6000 };
    static unsigned char seen[FRAMES + 1];
    Panel p(62.46);
    gpf f = { 0, 0, 0, -1, (uint64_t) (UNITS / 62.46), 831, 0, 0, 0, 0, 0 };
    int in[GPF_BUFFERS] = { 0 }, last = 0, lost = 0;
    double first = p.period * (p.picture + 2);
    srand(seed);
    for (int i = 0; i <= FRAMES; ++i) seen[i] = 0;
    *repeats = 0;
    double done = 0;
    for (int n = 1; n <= FRAMES; ++n) {
        double ms = middle;
        for (int k = 0; k < 4; ++k) ms += spread * ((rand() % 2001 - 1000) / 1000.0) / 2;
        double at = first + p.period * n + UNITS * 1e-3 * ms;
        if (at < done + UNITS * 0.004) at = done + UNITS * 0.004;     /* the blit takes 4 ms */
        long long before = p.picture;
        while (p.t < at) {                                      /* the thread looks each millisecond */
            double to = p.t + UNITS * 1e-3; if (to > at) to = at;
            p.to(to);
            if (p.picture != before) {
                before = p.picture;
                if (in[p.sent] == last) ++*repeats;
                CHECK(in[p.sent] >= last);                      /* never back to an older frame */
                last = in[p.sent]; seen[last] = 1;
            }
            int l = p.line();
            if (l >= 0 && l < 790 && gpf_due(&f, (uint64_t) p.t, l)) { p.set = f.next; gpf_flip(&f, f.next, (uint64_t) p.t, l); }
        }
        uint32_t b = gpf_choose(&f, (uint64_t) p.t, p.line());
        CHECK(b < GPF_BUFFERS && b != p.sent);
        while (p.line() < 0 || p.line() >= 790) p.to(p.t + UNITS * 20e-6);
        if (p.picture != before) { if (in[p.sent] == last) ++*repeats; last = in[p.sent]; seen[last] = 1; }
        in[b] = n; done = p.t;
        if (queue ? gpf_finished(&f, b, (uint64_t) p.t, p.line()) : 1) { p.set = b; gpf_flip(&f, b, (uint64_t) p.t, p.line()); }
        CHECK(f.shown == p.sent);
    }
    for (int i = 1; i < FRAMES - 2; ++i) lost += !seen[i];
    return lost * 1000 / FRAMES;
}

int main()
{
    static const double load[][2] = { { 8, 3 }, { 12, 4 }, { 14, 4 }, { 16, 4 }, { 14, 8 } };
    for (unsigned l = 0; l < 5; ++l) {
        int again[2], lost[2] = { pace(0, load[l][0], load[l][1], 7, &again[0]), pace(1, load[l][0], load[l][1], 7, &again[1]) };
        printf("finished %2.0f +- %.0f ms after the picture began: never shown %3d of 1000 without the queue, %3d with it; pictures repeated %d and %d\n",
               load[l][0], load[l][1], lost[0], lost[1], again[0], again[1]);
        CHECK(lost[1] <= lost[0]);
        if (l < 4) CHECK(lost[1] <= 5);
    }
    static const double rates[] = { 55, 60, 62.46, 65 };
    for (unsigned r = 0; r < 4; ++r) for (int mode = 0; mode < 5; ++mode) for (int seed = 0; seed < 20; ++seed) {
        srand(seed + 1);
        Panel p(rates[r]);
        gpf f = { 0, 0, 0, -1, (uint64_t) (UNITS / 62.46), 831, 0, 0, 0, 0, 0 };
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
