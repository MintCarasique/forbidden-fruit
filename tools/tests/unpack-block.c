/* One packed block through inflate() of the kernel's zlib, in one go or in steps. Part of unpack-test. */
#include <stdlib.h>
#include <string.h>
#include "zutil.h"

static voidpf get(voidpf o, uInt n, uInt s) { (void)o; return malloc((size_t)n * s); }
static void put(voidpf o, voidpf p) { (void)o; free(p); }

int kz_block(const unsigned char *src, unsigned n, unsigned char *to, unsigned room, unsigned *got, unsigned in_step, unsigned out_step)
{
	z_stream z;
	int r = Z_OK;
	unsigned in_left = n, out_left = room, idle = 0;
	memset(&z, 0, sizeof(z));
	z.zalloc = get; z.zfree = put;
	*got = 0;
	if (inflateInit(&z) != Z_OK) return -100;
	z.next_in = (Bytef *)src; z.next_out = to;
	if (!in_step && !out_step) {
		z.avail_in = n; z.avail_out = room;
		r = inflate(&z, Z_FINISH);
	} else while (r == Z_OK || r == Z_BUF_ERROR) {
		unsigned i, o;
		if (!z.avail_in) { i = in_step && in_step < in_left ? in_step : in_left; z.avail_in = i; in_left -= i; }
		if (!z.avail_out) { o = out_step && out_step < out_left ? out_step : out_left; z.avail_out = o; out_left -= o; }
		i = z.avail_in; o = z.avail_out;
		r = inflate(&z, Z_NO_FLUSH);
		if (i == z.avail_in && o == z.avail_out && ++idle > 3) break;
	}
	*got = (unsigned)z.total_out;
	inflateEnd(&z);
	return r == Z_STREAM_END || (r == Z_BUF_ERROR && z.total_out == room) ? 0 : r ? r : -101;
}
