/* Encode random strips, decode them with libjbig and compare.  fuzz [seconds] */
#include "../src/strip.h"
#include <jbig.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
int main(int c, char **v)
{
	static unsigned char a[512 * 620]; struct strip_enc *e = strip_new(); long n = 0, cuts = 0, one = 0, rows = 0; time_t end = time(0) + (c > 1 ? atoi(v[1]) : 10);
	for (srand(c > 2 ? atoi(v[2]) : 1); time(0) < end; ) {
		unsigned w = 8 * (1 + rand() % 612), s = w / 8, h = 1 + rand() % 512, mode = rand() % 5, dens = rand() % 256, y = 0;
		for (unsigned i = 0; i < s * h; i++) { unsigned char b = 0; for (int k = 0; k < 8; k++) b = b << 1 | ((rand() >> 8 & 255) < (int)dens);
			a[i] = mode == 0 ? b : mode == 1 ? (i / s % 7 ? a[i - s] : b) : mode == 2 ? (rand() % 50 ? 0 : b) : mode == 3 ? (i / s % 2 ? 0xAA : 0x55) ^ (rand() % 90 == 0) : (rand() % 50 ? 255 : b); }
		while (y < h) {
			const unsigned char *o; size_t l, used; unsigned g = strip_encode(e, a + y * s, w, s, h - y, &o, &l);
			if (!g || g > h - y) { printf("bad row count %u of %u\n", g, h - y); return 1; }
			struct jbg_dec_state d; jbg_dec_init(&d); jbg_dec_in(&d, (unsigned char *)o, l, &used); unsigned char *p = jbg_dec_getimage(&d, 0);
			if (!p || jbg_dec_getheight(&d) != g || memcmp(p, a + y * s, (size_t)g * s)) { printf("MISMATCH strip %ld w %u rows %u mode %u dens %u\n", n, w, g, mode, dens); return 1; }
			jbg_dec_free(&d); n++; rows += g; cuts += g < h - y; one += g == 1 && h - y > 1; y += g;
		}
	}
	printf("%ld strips, %ld rows round-trip exactly; %ld cut early, %ld of them after one row\n", n, rows, cuts, one); strip_free(e); return 0;
}
