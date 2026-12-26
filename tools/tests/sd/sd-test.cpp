/*
 * The card driver of the phone on an emulated Samsung SD controller: QEMU's smdkc210 (Exynos4210) has the same block as the
 * S5PV210. Runs bare, without the MMU, so cache maintenance is only checked for having been asked for.
 */
#include "stub.h"
static uint32_t semi(uint32_t op, const void *arg)
{
    register uint32_t r0 __asm__("r0") = op; register const void *r1 __asm__("r1") = arg;
    __asm__ volatile("svc 0x123456" : "+r"(r0) : "r"(r1) : "memory", "lr"); return r0;
}
static uint32_t gpio[1024], clocks[1024]; static uint8_t ramlog[0x100000] __attribute__((aligned(4096)));
static uint8_t heap[8 << 20] __attribute__((aligned(1 << 20))); static size_t used;
static uint64_t now; static int noSleep, dmaArg = 1, hsArg = 1;
/* what the test does to the driver */
extern "C" { int noFirstFlush = 1; }             /* galaxys_fast: memory is write-through, nothing to clean before a read */
static int loseInterrupts, injectError, wrongAddress, blocks, wakes, armed, flushes; static uint32_t flushVa, flushLen;
static void (*handler)(void); static bool waiting, woken;
#define HW 0x12530000U
#define R(o) (*(volatile uint32_t *) (HW + (o)))
static int failed, checks;
/* QEMU moves the data at once. Real cards take their time: "transfer complete" is shown 10 ms after it happened. */
static uint64_t doneAt;
/* High speed. The emulated card takes CMD6; the clock and the delays mean nothing to it, so the trouble is made here. */
enum { FINE, NOT_ABLE, REFUSED, READS_BREAK, READS_LIE, WRITES_BREAK, MODE_LIES };
static int trouble; static bool troubleOnlyFirst; static uint32_t clockNow, control[2], lastCommand, words, fastCommands, highSpeedSwitches;
static bool atHighClock() { return (clockNow & 0xFF04U) == 0x0104U; }
static bool modeOn;                             /* the card is in high speed mode: from CMD6 until CMD0 */
static bool troubled(int what) { return trouble == what && atHighClock() && !(troubleOnlyFirst && control[1] == 0x80800000U); }
void test_write(uint32_t address, uint32_t v)
{
    if (address == HW + 0x2C) clockNow = v;
    if (address == HW + 0x80 || address == HW + 0x84) control[(address >> 2) & 1] = v;
    if (address == HW + 0x0C) { lastCommand = v >> 24; words = 0; if (atHighClock()) ++fastCommands; if (lastCommand == 6 && (R(0x08) >> 31)) { ++highSpeedSwitches; modeOn = true; } if (!lastCommand) modeOn = false; }
    *(volatile uint32_t *) address = v;
    if (address == HW + 0x20 && ++words == 100 && troubled(WRITES_BREAK)) R(0x50) = 1U << 21;
}
uint32_t test_read(uint32_t address)
{
    uint32_t v = *(volatile uint32_t *) address;
    if (address == HW + 0x80 || address == HW + 0x84) return control[(address >> 2) & 1];
    if (address == HW + 0x20 && lastCommand == 6) {
        ++words;
        if (words == 4 && trouble == NOT_ABLE) v &= ~0x200U;                /* byte 13 bit 1 */
        if (words == 5 && trouble == REFUSED && (R(0x08) >> 31)) v |= 15U;  /* byte 16: function 15, not changed */
    }
    if (address == HW + 0x24) doneAt = 0;       /* a new command is about to start */
    if (address != HW + 0x30) return v;
    if (!(v & 2)) { doneAt = 0; return v; }
    if (!doneAt) doneAt = now + 10000000;
    return now < doneAt ? v & ~2U : v;
}
extern "C" {
vm_offset_t gGalaxySClockBase = (vm_offset_t) clocks; pmap_t kernel_pmap; void (*gGalaxySLastLog)(void); void (*galaxys_panic_flush)(void);
static void put(char **p, const char *s) { while (*s) *(*p)++ = *s++; }
int say(const char *f, ...)
{
    char b[600], *p = b; va_list a; va_start(a, f);
    for (; *f; ++f) {
        if (*f != '%') { *p++ = *f; continue; }
        char pad = ' '; int width = 0, l = 0; ++f;
        if (*f == '0') { pad = '0'; ++f; }
        while (*f >= '0' && *f <= '9') width = width * 10 + *f++ - '0';
        while (*f == 'l') { ++l; ++f; }
        if (*f == 's') { put(&p, va_arg(a, const char *)); continue; }
        unsigned long long v = l > 1 ? va_arg(a, unsigned long long) : va_arg(a, unsigned); unsigned base = *f == 'x' ? 16 : 10;
        char d[24]; int n = 0; do { d[n++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
        while (n < width) d[n++] = pad;
        while (n) *p++ = d[--n];
    }
    *p = 0; va_end(a); semi(4, b); return 0;
}
void *memcpy(void *d, const void *s, size_t n) { uint8_t *a = (uint8_t *) d; const uint8_t *b = (const uint8_t *) s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int v, size_t n) { volatile uint8_t *a = (uint8_t *) d; while (n--) *a++ = v; return d; }
int memcmp(const void *x, const void *y, size_t n) { const uint8_t *a = (const uint8_t *) x, *b = (const uint8_t *) y; for (; n--; ++a, ++b) if (*a != *b) return *a - *b; return 0; }
int strncmp(const char *a, const char *b, size_t n) { for (; n--; ++a, ++b) { if (*a != *b) return *a - *b; if (!*a) break; } return 0; }
void bzero(void *d, size_t n) { memset(d, 0, n); }
void __aeabi_memcpy(void *d, const void *s, size_t n) { memcpy(d, s, n); } void __aeabi_memcpy4(void *d, const void *s, size_t n) { memcpy(d, s, n); }
void __aeabi_memclr(void *d, size_t n) { memset(d, 0, n); } void __aeabi_memclr4(void *d, size_t n) { memset(d, 0, n); } void __aeabi_memclr8(void *d, size_t n) { memset(d, 0, n); }
void __aeabi_memset(void *d, size_t n, int v) { memset(d, v, n); }
uint64_t divide(uint64_t n, uint64_t d, uint64_t *rest) { uint64_t q = 0, r = 0; for (int i = 63; i >= 0; --i) { r = r << 1 | (n >> i & 1); if (r >= d) { r -= d; q |= 1ULL << i; } } *rest = r; return q; }
__attribute__((naked)) void __aeabi_uldivmod(void) { __asm__("push {r11, lr}\n sub sp, sp, #16\n add r12, sp, #8\n str r12, [sp]\n bl divide\n ldrd r2, r3, [sp, #8]\n add sp, sp, #16\n pop {r11, pc}"); }
void __aeabi_idiv0(void) {}
static unsigned udiv(unsigned n, unsigned d, unsigned *rest) { unsigned q = 0, r = 0; for (int i = 31; i >= 0; --i) { r = r << 1 | (n >> i & 1); if (r >= d) { r -= d; q |= 1U << i; } } *rest = r; return q; }
unsigned __aeabi_uidiv(unsigned n, unsigned d) { unsigned r; return udiv(n, d, &r); }
uint64_t __aeabi_uidivmod(unsigned n, unsigned d) { unsigned r, q = udiv(n, d, &r); return (uint64_t) r << 32 | q; }
void __cxa_pure_virtual(void) {} int __cxa_atexit(void *, void *, void *) { return 0; } void *__dso_handle; int __aeabi_atexit(void *, void *, void *) { return 0; }
int __cxa_guard_acquire(int *g) { return !*(char *) g; } void __cxa_guard_release(int *g) { *(char *) g = 1; }
void IODelay(unsigned us) { now += us * 1000ULL; } void IOSleep(unsigned ms) { now += ms * 1000000ULL; }
uint64_t mach_absolute_time(void) { return now += 100; } void absolutetime_to_nanoseconds(uint64_t a, uint64_t *ns) { *ns = a; }
boolean_t ml_get_interrupts_enabled(void) { return !noSleep; } int get_preemption_level(void) { return 0; }
boolean_t PE_parse_boot_argn(const char *n, void *v, int)
{
    if (!strncmp(n, "galaxys_sd_rw", 14)) { *(int *) v = 1; return 1; }
    if (!strncmp(n, "galaxys_sd_dma", 15)) { *(int *) v = dmaArg; return 1; }
    if (!strncmp(n, "galaxys_sd_hs", 14)) { *(int *) v = hsArg; return 1; }
    return 0;
}
void *alloc(size_t n, size_t align) { used = (used + align - 1) & ~(align - 1); void *p = heap + used; used += n; if (used > sizeof(heap)) semi(0x18, (void *) 0x20023); memset(p, 0, n); return p; }
ppnum_t pmap_find_phys(pmap_t, addr64_t va) { return ((uint32_t) va >> 12) + (wrongAddress ? 0x20 * 8 : 0); }
void flush_dcache(vm_offset_t va, unsigned length, boolean_t) 
{ ++flushes; flushVa = va; flushLen = length; if ((troubled(READS_LIE) || (trouble == MODE_LIES && modeOn)) && doneAt) ((uint32_t *) va)[length / 8] ^= 4; }
void GalaxyS_irq_attach(uint32_t irq, void (*h)(void)) { handler = irq == 60 ? h : 0; }
void GalaxyS_irq_arm(uint32_t) { armed = 1; }
wait_result_t assert_wait_timeout(event_t, int, uint32_t, uint32_t) { waiting = true; woken = false; return 0; }
void thread_wakeup(event_t) { if (waiting) woken = true; ++wakes; }
wait_result_t thread_block(void *)
{
    if (!waiting) { say("FAIL thread_block without assert_wait\n"); ++failed; }
    if (noSleep) { say("FAIL sleeps in a panic\n"); ++failed; }
    ++blocks;
    if ((injectError && !--injectError) || troubled(READS_BREAK)) R(0x50) = 1U << 21;     /* force event: data CRC error */
    for (unsigned ms = 0; ms < 100 && !woken; ++ms, now += 1000000)
        if (armed && !loseInterrupts && (test_read(HW + 0x30) & R(0x38))) { armed = 0; handler(); }
    waiting = false;
    return woken ? THREAD_AWAKENED : THREAD_TIMED_OUT;
}
void galaxys_perf_sd(unsigned, uint64_t) {} void galaxys_io_note(int, uint64_t, uint32_t) {}
}
void *operator new(size_t n) { return alloc(n, 8); } void operator delete(void *) {} void operator delete(void *, unsigned) {}
static IOCatalogue catalogue; IOCatalogue *gIOCatalogue = &catalogue;
void IOLockLock(IOLock *l) { if (l->held) { say("FAIL lock taken twice\n"); ++failed; } l->held = 1; }
void IOLockUnlock(IOLock *l) { l->held = 0; } bool IOLockTryLock(IOLock *l) { if (l->held) return false; l->held = 1; return true; }
IOMemoryDescriptor *IOMemoryDescriptor::withPhysicalAddress(uint32_t pa, uint32_t length, IODirection d)
{ IOMemoryDescriptor *m = new IOMemoryDescriptor; m->pa = pa; m->length = length; m->dir = d; return m; }
IOMemoryMap *IOMemoryDescriptor::map(int)
{ view.va = pa == 0xEB200000U ? HW : pa == 0xE0200000U ? (uint32_t) gpio : pa == 0x34F00000U ? (uint32_t) ramlog : 0; return &view; }

#include "GalaxySSDHCI.cpp"

static void check(bool ok, const char *what) { ++checks; if (!ok) { ++failed; say("FAIL %s\n", what); } }
static uint32_t pattern(uint32_t block, uint32_t word) { return (block * 2654435761U) ^ (word * 40503U) ^ 0x5bd1e995U; }   /* = sd-image.py */
static IOReturn doneResult; static uint64_t doneBytes; static int dones;
static void done(IOReturn r, uint64_t n) { doneResult = r; doneBytes = n; ++dones; }
static uint8_t buffer[512 * 1024] __attribute__((aligned(64)));
static const uint32_t first = 2048;
static bool request(GalaxySSDHCI *d, uint32_t block, uint32_t count, bool write)
{
    IOMemoryDescriptor m; m.data = buffer; m.length = count * 512; m.dir = write ? kIODirectionOut : kIODirectionIn;
    IOStorageCompletion c = { 0, done }; int before = dones;
    if (write) for (uint32_t i = 0; i < count * 128; ++i) ((uint32_t *) buffer)[i] = ~pattern(block + i / 128, i % 128);
    else memset(buffer, 0x77, count * 512);
    IOReturn r = d->doAsyncReadWrite(&m, block, count, 0, &c);
    return r == kIOReturnSuccess && dones == before + 1 && doneResult == kIOReturnSuccess && doneBytes == count * 512;
}
static bool right(uint32_t block, uint32_t count, bool inverted = false)
{
    for (uint32_t i = 0; i < count * 128; ++i)
        if (((uint32_t *) buffer)[i] != (pattern(block + i / 128, i % 128) ^ (inverted ? 0xFFFFFFFFU : 0U))) return false;
    return true;
}
static void logText(uint32_t length) { ((uint32_t *) ramlog)[0] = 0x474C5347U; ((uint32_t *) ramlog)[1] = length; for (uint32_t i = 0; i < length; ++i) ramlog[8 + i] = 'a' + i % 23; }
static bool logRight(GalaxySSDHCI *d) { uint32_t n = (((uint32_t *) ramlog)[1] + 8 + 511) / 512; return request(d, d->logLba, n, false) && !memcmp(buffer, ramlog, n * 512); }
static GalaxySSDHCI *begin(const char *name)
{
    say("-- %s\n", name);
    R(0x2C) = 1U << 24; while (R(0x2C) & (1U << 24)) ;          /* as after U-Boot: powered, clock on */
    R(0x28) = 0x0F02; R(0x2C) = 0x0005 | 0x0200; R(0x38) = 0; control[0] = 0xC00F4120U; control[1] = 0x8080U; fastCommands = highSpeedSwitches = 0;
    used = 0; wakes = blocks = flushes = armed = 0;
    GalaxySSDHCI *d = new GalaxySSDHCI; d->init(0); check(d->start(0), "start"); return d;
}
static struct { uint32_t got, calls; bool good; } pieces;
static void takePiece(void *with, uint32_t at, const uint8_t *d, uint32_t n)
{
    ++pieces.calls; if (with != &pieces || at != pieces.got || !n || n > 256 * 512U) pieces.good = false;
    for (uint32_t i = 0; i + 4 <= n; i += 4) if (*(const uint32_t *) (d + i) != pattern((at + i) / 512, (at + i) % 512 / 4)) pieces.good = false;
    pieces.got = at + n;
}
static int readPieces(const char *name, uint32_t most) { pieces.got = pieces.calls = 0; pieces.good = true; return galaxys_sd_read_file(name, most, takePiece, &pieces); }
extern "C" void test(void)
{
    hsArg = 0; logText(5000); GalaxySSDHCI *d = begin("normal, 24 MHz"); uint32_t seed = 1;
    check(!d->fast && !fastCommands && !highSpeedSwitches, "galaxys_sd_hs=0: the clock is left alone");
    check(d->logLba == 70000 + 32 + 320 + 1 && logRight(d), "log file found and written");
    { GalaxySSDHCI::RootFile f; check(d->findInRoot("note.txt", &f) && f.first && f.size == 19, "a file with a short name only");
      check(d->findInRoot("note.txt.txt", &f) && !f.first, "a file that is not there"); }
    check(!readPieces("pieces.bin", 0xFFFFFFFFU) && pieces.good && pieces.got == 700 * 512 - 100 && pieces.calls < 12, "a file in pieces, all of it");
    for (uint32_t most = 1; most < 700 * 512; most += 12343) check(!readPieces("pieces.bin", most & ~3U) && pieces.good && pieces.got == (most & ~3U), "a file in pieces, its beginning");
    check(readPieces("pieces.txt", 100) == 1 && !pieces.calls, "no such file");
    injectError = 1; check(!readPieces("pieces.bin", 400000) && pieces.good && pieces.got == 700 * 512 - 100, "a file with an error on the way");
    d->dmaErrors = 0;
    check(d->dmaOk && d->irqOk && d->irqCount, "DMA with interrupts is in use");
    check(d->bouncePa == (uint32_t) d->bounce && !(d->bouncePa & 0x1FFFF), "buffer aligned to its size");
    for (int i = 0; i < 300; ++i) {
        seed = seed * 1103515245U + 12345U; uint32_t count = i % 3 ? 1 + (seed >> 16) % 600 : 8U << (seed >> 16) % 6, b = first + (seed >> 8) % 50000;
        noFirstFlush = i & 1; int f = flushes; check(request(d, b, count, false) && right(b, count), "read");
        if (count % 256 >= 8) check(flushes >= f + (int) (count / 256 + 1) * (noFirstFlush ? 1 : 2) && flushVa == (uint32_t) d->bounce, noFirstFlush ? "cache flushed after the DMA" : "cache flushed around the DMA");
    }
    check(!d->dmaErrors && !d->irqMissed && d->dmaOk, "no errors on the way");
    say("   %u interrupts, %u waits\n", d->irqCount, blocks);
    for (int i = 0; i < 40; ++i) {
        uint32_t b = first + 52000 + i * 130, count = 1 + i * 3;
        check(request(d, b, count, true), "write"); check(request(d, b, count, false) && right(b, count, true), "read back what was written");
        check(request(d, b + count, 9, false) && right(b + count, 9), "blocks behind it untouched");
    }
    check(!request(d, 100, 8, true) && !d->faulted, "no writes outside of the HFS partitions");
    injectError = 1; check(request(d, first + 777, 64, false) && right(first + 777, 64), "read with a CRC error");
    check(d->dmaErrors == 1 && d->dmaOk, "one error: DMA stays"); check(request(d, first + 900, 256, false) && right(first + 900, 256), "read after the error");
    injectError = 1; request(d, first + 5, 256, false); check(right(first + 5, 256), "second error"); injectError = 1; request(d, first + 5, 256, false); check(right(first + 5, 256), "third error");
    check(!d->dmaOk && !d->faulted, "after three errors PIO"); check(request(d, first + 4000, 600, false) && right(first + 4000, 600), "PIO read");

    loseInterrupts = 1; d = begin("no interrupt arrives");
    check(d->dmaOk && !d->irqOk && !d->irqCount, "DMA with polling"); check(request(d, first + 31, 300, false) && right(first + 31, 300), "read"); loseInterrupts = 0;

    wrongAddress = 1; d = begin("DMA goes to a wrong address");
    check(!d->dmaOk, "PIO is used"); check(request(d, first + 31, 300, false) && right(first + 31, 300), "read"); wrongAddress = 0;

    dmaArg = 0; d = begin("galaxys_sd_dma=0"); check(!d->dmaOk && !blocks, "PIO is used"); check(request(d, first, 300, false) && right(first, 300), "read"); dmaArg = 1;

    d = begin("panic"); noSleep = 1; d->neverSleep = true; blocks = 0;
    check(request(d, first + 50, 64, false) && right(first + 50, 64) && !blocks, "reads without sleeping"); noSleep = 0;

    hsArg = 1; trouble = FINE; d = begin("high speed");
    check(d->fast && atHighClock() && highSpeedSwitches == 1 && control[1] == 0x8080U && control[0] == 0xC00F4120U, "in use, with the delays of U-Boot");
    check(logRight(d) && request(d, d->logLba + 1920, 128, false) && !buffer[0] && !memcmp(buffer, buffer + 1, 65535), "log written, its end empty again");
    for (int i = 0; i < 200; ++i) { seed = seed * 1103515245U + 12345U; uint32_t count = 1 + (seed >> 16) % 600, b = first + (seed >> 8) % 50000; check(request(d, b, count, false) && right(b, count), "read"); }
    for (int i = 0; i < 20; ++i) { uint32_t b = first + 58000 + i * 60, count = 1 + i * 2; check(request(d, b, count, true) && request(d, b, count, false) && right(b, count, true), "write and read back"); }
    logText(9000); d->flushLog(); check(logRight(d) && d->fast && !d->logErrors, "log goes on");
    injectError = 1; check(request(d, first + 77, 200, false) && right(first + 77, 200), "read with a CRC error");
    check(!d->fast && !atHighClock() && d->dmaOk && !d->dmaErrors && !d->faulted, "back to the old clock, DMA stays");
    uint32_t before = fastCommands; check(request(d, first + 99, 256, false) && right(first + 99, 256) && fastCommands == before, "goes on at the old clock");

    d = begin("high speed: a write breaks later"); check(d->fast, "in use"); trouble = WRITES_BREAK;
    check(request(d, first + 59500, 40, true) && !d->fast && !d->faulted, "written again at the old clock"); check(request(d, first + 59500, 40, false) && right(first + 59500, 40, true), "and right");
    trouble = FINE; d = begin("high speed: the log breaks later"); check(d->fast, "in use"); trouble = WRITES_BREAK; logText(20000); d->flushLog();
    check(!d->fast && !d->logErrors && d->logLba && logRight(d), "log complete at the old clock");
    trouble = FINE; d = begin("high speed: panic in the middle of a transfer"); check(d->fast, "in use"); logText(30000); d->mutex->held = 1; noSleep = 1; blocks = 0; galaxys_panic_flush(); noSleep = 0;
    check(!d->fast && !d->logErrors && !blocks, "written at the old clock without sleeping"); d->neverSleep = false; d->mutex->held = 0; check(logRight(d), "log complete");

    static const char *names[] = { "", "the card is not able", "the card refuses", "reads break", "reads lie", "writes break" };
    for (int first2 = 0; first2 < 2; ++first2) for (trouble = first2 ? READS_BREAK : NOT_ABLE; trouble <= WRITES_BREAK; ++trouble) {
        troubleOnlyFirst = first2; d = begin(names[trouble]);
        if (first2) check(d->fast && atHighClock() && control[1] == 0x80800000U && (control[0] & 0xC000U) == 0xC000U, "the second set of delays is taken");
        else check(!d->fast && !atHighClock() && control[1] == 0x8080U && control[0] == 0xC00F4120U, "old clock and old delays");
        check(highSpeedSwitches == (trouble == NOT_ABLE ? 0U : 1U) && d->dmaOk && !d->faulted && !d->dmaErrors, "the rest is untouched");
        check(request(d, first + 500, 600, false) && right(first + 500, 600), "read"); check(request(d, first + 59600, 64, true) && request(d, first + 59600, 64, false) && right(first + 59600, 64, true), "write");
        check(logRight(d), "log");
    }
    troubleOnlyFirst = false; trouble = MODE_LIES; d = begin("the card reads wrong in high speed mode, whatever the clock");
    check(!d->fast && !modeOn && !atHighClock() && d->dmaOk && request(d, first + 500, 600, false) && right(first + 500, 600) && logRight(d), "the card is started again");
    trouble = FINE; dmaArg = 0; d = begin("high speed without DMA"); check(d->fast && !d->dmaOk && request(d, first + 5, 300, false) && right(first + 5, 300), "in use"); dmaArg = 1;

    say("%u checks, %u failed\n", checks, failed);
    semi(0x18, (void *) (failed ? 0x20023 : 0x20026)); for (;;) ;
}
extern "C" __attribute__((naked, section(".start"))) void _start(void)
{ __asm__("mrc p15, 0, r0, c0, c0, 5\n ands r0, r0, #15\n1: bne 1b\n ldr sp, =0x4a000000\n bl test\n"); }
