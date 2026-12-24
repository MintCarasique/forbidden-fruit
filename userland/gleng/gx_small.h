/*
 * D-061: iOS draws a picture of 640x960, the memory behind it holds 480x720. A pixel of the small picture belongs to a region of
 * the large one if its centre lies in it: the rule by which the GPU decides which pixels a rectangle covers, so a region that is
 * drawn anew and the layers in it end at the same pixels. Host test: tools/tests/small-test.sh.
 * D-074: with galaxys_tall=1 it is 640x1064 and 480x798.
 */
#ifndef GX_SMALL_INCLUDED
#define GX_SMALL_INCLUDED
#define GX_LARGE_W 640
extern int gx_large_h;		/* 960 or 1064 */
#define GX_LARGE_H gx_large_h
#define GX_SMALL_W 480
#define GX_SMALL_H (GX_LARGE_H * 3 / 4)

/* the first pixel whose centre is at or behind the edge: ceil(edge * 3/4 - 1/2) */
static int small_edge(int edge) { return (3 * edge + 1) >> 2; }

static void small_region(const int *large, int *small)		/* x, y, width, height */
{
	int i;
	for (i = 0; i < 2; i++) {
		small[i] = small_edge(large[i]);
		small[i + 2] = small_edge(large[i] + large[i + 2]) - small[i];
	}
}

/* a viewport moves what is drawn, so rounding shifts the picture: 0 = it did not have to */
static int small_inexact(const int *large) { return (large[0] | large[1] | large[2] | large[3]) & 3; }
#endif
