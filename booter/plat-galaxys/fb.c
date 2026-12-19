/*
 * Galaxy S (S5PV210) framebuffer for GenericBooter.
 *
 * U-Boot aries already powered the s6e63m0 panel and programmed FIMD window 0. We read
 * the window geometry back from FIMD, move the scanout buffer into OneDRAM bank0
 * (outside the 0x40000000-0x57FFFFFF range handed to XNU), convert to 32 bpp if needed,
 * and draw a scaled 8x8 text console on it. The same buffer is passed to XNU in
 * boot_args.Video. Register offsets: S5PV210 UM, "Display controller" (FIMD at 0xF8000000).
 */

#include "genboot.h"
#include "galaxys.h"
#include <string.h>

#include "consolefont.c"        /* copied from plat-htchd2 by tools/build-booter.sh */

#define FIMD(o)         (*(volatile uint32_t *)(GALAXYS_FIMD_BASE + (o)))
#define VIDTCON2        0x018   /* LINEVAL[21:11] HOZVAL[10:0] */
#define WINCON0         0x020   /* ENWIN_F[0] BPPMODE_F[5:2] BUFSEL[20] */
#define VIDW00ADD0B0    0x0A0
#define VIDW00ADD0B1    0x0A4
#define VIDW00ADD1B0    0x0D0
#define VIDW00ADD1B1    0x0D4
#define VIDW00ADD2      0x100   /* OFFSIZE[25:13] PAGEWIDTH[12:0] */

#define BPPMODE_565     0x5
#define BPPMODE_888     0xB     /* 24 bpp unpacked: one pixel per 32-bit word */

static uint32_t fb_base, fb_width, fb_height, fb_stride;
static int fb_ok;
static int con_row, con_col;
static const int scale = 2;

static int in_ram(uint32_t a)
{
    return (a >= 0x30000000 && a < 0x35000000) || (a >= 0x40000000 && a < 0x58000000);
}

int galaxys_fb_init(void)
{
    uint32_t wincon = FIMD(WINCON0), tcon2 = FIMD(VIDTCON2), add2 = FIMD(VIDW00ADD2);
    uint32_t bpp = (wincon >> 2) & 0xF, bufsel = (wincon >> 20) & 1;
    uint32_t old = bufsel ? FIMD(VIDW00ADD0B1) : FIMD(VIDW00ADD0B0);
    uint32_t w = (tcon2 & 0x7FF) + 1, h = ((tcon2 >> 11) & 0x7FF) + 1;
    uint32_t old_stride = (add2 & 0x1FFF) + ((add2 >> 13) & 0x1FFF);
    uint32_t x, y, size;

    galaxys_fimd_state[0] = wincon; galaxys_fimd_state[1] = tcon2;
    galaxys_fimd_state[2] = add2;   galaxys_fimd_state[3] = old;

    if (!(wincon & 1) || !in_ram(old) || w < 240 || w > 1024 || h < 240 || h > 1024 ||
        (bpp != BPPMODE_565 && bpp != BPPMODE_888) || old_stride < w * (bpp == BPPMODE_565 ? 2 : 4)) {
        fb_ok = 0;              /* unknown state: leave the display alone, log only */
        return 0;
    }

    fb_width = w; fb_height = h; fb_stride = w * 4;
    fb_base = GALAXYS_FB_PA;
    size = fb_stride * fb_height;
    if (size > GALAXYS_FB_SIZE) { fb_ok = 0; return 0; }

    /* Copy (and widen 565 -> 888) what U-Boot shows, then retarget the window. */
    for (y = 0; y < h; y++) {
        uint32_t *dst = (uint32_t *)(fb_base + y * fb_stride);
        if (bpp == BPPMODE_888) {
            memcpy(dst, (void *)(old + y * old_stride), w * 4);
        } else {
            const uint16_t *src = (const uint16_t *)(old + y * old_stride);
            for (x = 0; x < w; x++) {
                uint32_t p = src[x];
                dst[x] = ((p & 0xF800) << 8) | ((p & 0x07E0) << 5) | ((p & 0x001F) << 3);
            }
        }
    }
    FIMD(VIDW00ADD2) = fb_stride & 0x1FFF;                              /* OFFSIZE 0 */
    /*
     * Swap bits [18:15] BITSWP/BYTSWP/HAWSWP/WSWP: U-Boot leaves HAWSWP set for 565; with it a
     * 32-bit pixel shows R<->B swapped and no green (seen on the phone, 2026-12-19). For 32 bpp
     * only WSWP, as Linux s3c-fb does.
     */
    FIMD(WINCON0) = (wincon & ~(0xFU << 2) & ~(1U << 20) & ~(0xFU << 15))
                    | (BPPMODE_888 << 2) | (1U << 15);
    FIMD(VIDW00ADD0B0) = fb_base;
    FIMD(VIDW00ADD1B0) = (fb_base + size) & 0x00FFFFFF;                 /* end, low 24 bits */
    FIMD(VIDW00ADD0B1) = fb_base;
    FIMD(VIDW00ADD1B1) = (fb_base + size) & 0x00FFFFFF;
    __asm__ volatile("dsb" ::: "memory");

    fb_ok = 1;
    galaxys_fb_clear(0x000000);
    return 1;
}

void galaxys_fill_video(Boot_Video *v)
{
    if (!fb_ok) { memset(v, 0, sizeof(*v)); return; }
    v->v_baseAddr = fb_base;
    v->v_display = 1;
    v->v_rowBytes = fb_stride;
    v->v_width = fb_width;
    v->v_height = fb_height;
    v->v_depth = 32;
}

void galaxys_fb_clear(uint32_t color)
{
    uint32_t i, n;
    if (!fb_ok) return;
    n = fb_stride / 4 * fb_height;
    for (i = 0; i < n; i++) ((uint32_t *)fb_base)[i] = color;
    con_row = con_col = 0;
}

/* Full-width colour band: checkpoint visible even if text is unreadable on a photo. */
void galaxys_fb_band(int index, uint32_t color)
{
    uint32_t x, y, y0 = fb_height - (uint32_t)(index + 1) * 24;
    if (!fb_ok || y0 >= fb_height) return;
    for (y = y0; y < y0 + 20; y++)
        for (x = 0; x < fb_width; x++)
            ((uint32_t *)(fb_base + y * fb_stride))[x] = color;
}

static void draw_char(char c, int row, int col)
{
    int r, cc, sy, sx;
    for (r = 0; r < 8; r++) {
        int bits = console_font[((unsigned char) c) * 8 + r];
        for (cc = 0; cc < 8; cc++) {
            uint32_t px = ((bits >> (7 - cc)) & 1) ? 0xFFFFFF : 0x000000;
            for (sy = 0; sy < scale; sy++)
                for (sx = 0; sx < scale; sx++) {
                    uint32_t x = col + cc * scale + sx, y = row + r * scale + sy;
                    if (x < fb_width && y < fb_height)
                        ((uint32_t *)(fb_base + y * fb_stride))[x] = px;
                }
        }
    }
}

void galaxys_fb_putc(char c)
{
    const int cw = 8 * scale, ch = 9 * scale;
    if (!fb_ok) return;
    if (c == '\r') return;
    if (c == '\n' || con_col + cw > (int) fb_width) {
        con_col = 0;
        con_row += ch;
        if (con_row + ch > (int) fb_height - 5 * 24) {     /* keep the checkpoint bands */
            con_row = 0;                                    /* wrap: overwrite from the top */
        }
        if (c == '\n') return;
    }
    draw_char(c, con_row, con_col);
    con_col += cw;
}
