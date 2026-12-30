/* Adversarial strip fuzzer #2: pattern classes tuned to trigger the decoder-fault
 * boundary logic (0xff stuffing runs, byte-aligned row ends, alternating rows,
 * long identical runs followed by dense pixels) with libjbig round-trip check.
 * usage: fuzz_more [seconds] [seed] [run-envelope] */
#include "../../src/strip.h"
#include "../../src/strip.c"   /* bring in the encoder internals for instrumented coverage */
#include <jbig.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(int argc, char **argv)
{
	static unsigned char img[512*620];
	struct strip_enc *e = strip_new();
	long n = 0, rows = 0, cut_early = 0, single = 0, had_ff = 0;
	time_t end = time(0) + (argc > 1 ? atoi(argv[1]) : 10);
	unsigned it = argc > 2 ? (unsigned)atoi(argv[2]) : 999;
	double rc = argc > 3 ? atof(argv[3]) : 4.2;

	for (; time(0) < end; it += 126611U) {
		unsigned w = 8 * (1 + it % 612);       /* multiples of 8: clean byte rows */
		size_t s = w / 8;
		unsigned h = 1 + (it >> 7) % 512;      /* 1..512 = up to a full strip */
		unsigned mode = (it >> 3) % 8;
		unsigned run = 1 + (unsigned)(it * rc) % 64;
		unsigned char pat = (unsigned char)(it >> 13);
		unsigned y, x, k, g, i; unsigned ff;
		const unsigned char *o; size_t l, used;
		struct jbg_dec_state d;

		for (y = 0; y < h; y++) {
			unsigned char *row = img + (size_t)y * s;
			for (x = 0; x < s; x++) {
				if (k == 0) { k = run; pat = (unsigned char)(it + y*7 + x*13); }
				k--;
				switch (mode) {
				case 0:  row[x] = pat; break;
				case 1:  row[x] = (unsigned char)~pat; break;
				case 2:  row[x] = (unsigned char)(((x + y) & 1) ? 0xff : 0); break;
				case 3:  row[x] = (unsigned char)(((x ^ (y >> 3)) & 1) ? 0xaa : 0); break;
				case 4:  row[x] = 0xff; break;
				case 5:  row[x] = 0; break;
				case 6:  row[x] = (unsigned char)((x & 7) == 0 ? 0xff : 0); break;
				default: row[x] = (unsigned char)((y % run) == 0 ? 0xff : 0); break;
				}
			}
			k = 0;
		}
		/* encode the whole strip candidate and decode it back */
		g = strip_encode(e, img, w, s, h, &o, &l);
		if (!g || g > h) { printf("BAD row count %u of %u\n", g, h); return 1; }
		ff = 0;
		for (i = 0; i < l; i++) if (o[i] == 0xff) { ff = 1; break; }
		had_ff += ff;
		jbg_dec_init(&d);
		jbg_dec_in(&d, (unsigned char *)o, l, &used);
		unsigned char *p = jbg_dec_getimage(&d, 0);
		if (!p || jbg_dec_getheight(&d) != g || memcmp(p, img, (size_t)g * s)) {
			printf("MISMATCH mode %u w %u h %u rows %u\n", mode, w, h, g);
			return 1;
		}
		jbg_dec_free(&d);
		n++; rows += g; cut_early += g < h; single += g == 1;
	}
	printf("%ld strips, %ld rows round-trip exactly; cut_early=%ld single=%ld had_FF=%ld\n",
	       n, rows, cut_early, single, had_ff);
	strip_free(e);
	return 0;
}
