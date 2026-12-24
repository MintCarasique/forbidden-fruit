// Host test of what wakes the phone (galaxys_sleep.h out of the patches). Built by sleep-test.sh.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include "galaxys_sleep.h"

static unsigned checks, failed;
#define CHECK(c) do { ++checks; if (!(c)) { ++failed; printf("failed, line %d: %s\n", __LINE__, #c); } } while (0)

static const unsigned idle = ~0U;       // every line high: nobody wants anything
static const unsigned wakers[] = { GSL_POWER_CHIP, GSL_POWER_KEY, GSL_USB_SWITCH, GSL_HOME_KEY };

int main()
{
    galaxys_sleep_watch w;
    CHECK(GSL_POWER_CHIP == 1U << 7 && GSL_POWER_KEY == 1U << 22 && GSL_USB_SWITCH == 1U << 23 && GSL_HOME_KEY == 1U << 29);
    CHECK(!(GSL_WAKE & GSL_LIMIT));

    for (unsigned pin : wakers) {
        galaxys_sleep_begin(&w, idle);                          // a press
        for (int i = 0; i < 1000; ++i) CHECK(!galaxys_sleep_step(&w, idle));
        for (int i = 1; i < GSL_STEPS; ++i) CHECK(!galaxys_sleep_step(&w, idle & ~pin));
        CHECK(galaxys_sleep_step(&w, idle & ~pin) == pin);
        CHECK(w.moved == pin);

        galaxys_sleep_begin(&w, idle);                          // shorter than that: no press
        for (int i = 0; i < 100; ++i) CHECK(!galaxys_sleep_step(&w, i % GSL_STEPS ? idle & ~pin : idle));

        galaxys_sleep_begin(&w, idle & ~pin);                   // low from the start: only after it has been let go
        for (int i = 0; i < 1000; ++i) CHECK(!galaxys_sleep_step(&w, idle & ~pin));
        CHECK(!galaxys_sleep_step(&w, idle));
        for (int i = 1; i < GSL_STEPS; ++i) CHECK(!galaxys_sleep_step(&w, idle & ~pin));
        CHECK(galaxys_sleep_step(&w, idle & ~pin) == pin);
    }

    galaxys_sleep_begin(&w, idle);                              // two at once are both told
    for (int i = 1; i < GSL_STEPS; ++i) galaxys_sleep_step(&w, idle & ~(GSL_HOME_KEY | GSL_POWER_KEY));
    CHECK(galaxys_sleep_step(&w, idle & ~(GSL_HOME_KEY | GSL_POWER_KEY)) == (GSL_HOME_KEY | GSL_POWER_KEY));

    galaxys_sleep_begin(&w, 0);                                 // the other pins may do what they like, but are remembered
    unsigned moved = 0, last = 0;
    srand(1);
    for (int i = 0; i < 100000; ++i) {
        unsigned levels = ((unsigned) rand() << 16 ^ (unsigned) rand()) & ~GSL_WAKE;
        CHECK(!galaxys_sleep_step(&w, levels));
        moved |= levels ^ last; last = levels;
        CHECK(w.moved == moved);
    }
    // the length of a nap (D-087): the counter as the chip shows it after every number of its ticks
    for (unsigned t = 0; t < 2 * GSL_SECOND; t += t < 100 || t > 2 * GSL_SECOND - 100 || (t > GSL_SECOND - 100 && t < GSL_SECOND + 100) ? 1 : 7) {
        CHECK(galaxys_sleep_length(GSL_SECOND - 1 - t % GSL_SECOND, t >= GSL_SECOND) == t);
    }
    CHECK(galaxys_sleep_length(~0U, 0) == 0);                   // nonsense from the counter must not move the time by hours
    CHECK(galaxys_sleep_ticks(GSL_SECOND, 33350000) == 33350000 && galaxys_sleep_ticks(2 * GSL_SECOND, 70000000) == 140000000ULL);
    printf("sleep: %u checks, %u failed\n", checks, failed);
    return failed != 0;
}
