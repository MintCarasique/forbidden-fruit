/*
 * Galaxy S debug output for GenericBooter: framebuffer text + colour checkpoints, a RAM log
 * at 0x34F00000 (dumped to microSD by the U-Boot menu) and UART2 (only useful with a jig).
 */
#include "genboot.h"
#include "galaxys.h"
#include <stdarg.h>
#include <stdio.h>

#define UREG(o)     (*(volatile uint32_t *)(GALAXYS_UART2_BASE + (o)))
#define UFSTAT      0x18
#define UTXH        0x20
#define UFSTAT_TX_FULL (1U << 24)

uint32_t galaxys_fimd_state[4];

struct ramlog { uint32_t magic, length; char text[GALAXYS_LOG_SIZE - 8]; };
static struct ramlog *const ramlog = (struct ramlog *) GALAXYS_LOG_PA;

static void ramlog_putc(char c)
{
    if (ramlog->magic != GALAXYS_LOG_MAGIC) { ramlog->magic = GALAXYS_LOG_MAGIC; ramlog->length = 0; }
    if (ramlog->length < sizeof(ramlog->text)) ramlog->text[ramlog->length++] = c;
}

void uart_putchar(int c)
{
    int spins;
    if (c == '\n') uart_putchar('\r');
    for (spins = 0; spins < 100000 && (UREG(UFSTAT) & UFSTAT_TX_FULL); spins++) ;
    UREG(UTXH) = (uint32_t) c & 0xFF;
}

int uart_getchar(void) { return -1; }

static void putc_wrapper(void *p, char c)
{
    (void) p;
    ramlog_putc(c);
    uart_putchar(c);
    galaxys_fb_putc(c);
}

void galaxys_checkpoint(int index, uint32_t color, const char *what)
{
    galaxys_fb_band(index, color);
    printf("[checkpoint %d] %s\n", index, what);
}

void init_debug(void)
{
    int fb;
    ramlog->magic = GALAXYS_LOG_MAGIC;      /* fresh log on every boot attempt */
    ramlog->length = 0;
    init_printf(NULL, putc_wrapper);
    fb = galaxys_fb_init();
    printf("galaxys booter: FIMD WINCON0=%08x VIDTCON2=%08x VIDW00ADD2=%08x old fb=%08x -> %s\n",
           galaxys_fimd_state[0], galaxys_fimd_state[1], galaxys_fimd_state[2], galaxys_fimd_state[3],
           fb ? "relocated to 0x34000000, 32 bpp" : "NOT USABLE, display untouched");
    galaxys_checkpoint(0, 0x0000FF, "booter entered, caches/MMU off");
    galaxys_probe_hw();
}

void __assert_func(const char *file, int line, const char *method, const char *expression)
{
    panic("Assertion failed in file %s, line %d. (%s)\n", file, line, expression);
    while (1) ;
}

int puts(const char *s)
{
    while (*s) putc_wrapper(NULL, *s++);
    putc_wrapper(NULL, '\n');
    return 0;
}

#undef panic
void panic(const char *panicStr, ...)
{
    va_list valist;
    galaxys_fb_band(4, 0xFF0000);
    printf("panic(caller 0x%08x): ", (unsigned) __builtin_return_address(0));
    va_start(valist, panicStr);
    vprintf((char *) panicStr, valist);
    va_end(valist);
    printf("\npanic: we are hanging here...\n");
    _locore_halt_system();
}
