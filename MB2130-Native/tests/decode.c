/* Decode a GDI job: prints its commands, writes one PBM per page.  decode job.prn prefix */
#include <ctype.h>
#include <jbig.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned le(const unsigned char *p, int n) { unsigned v = 0; while (n--) v = v << 8 | p[n]; return v; }
int main(int c, char **v)
{
	static unsigned char b[64 << 20], pg[2048 * 10000]; size_t n, i = 0, fill = 0; int page = 0, strips = 0, early = 0;
	FILE *f = c == 3 ? fopen(v[1], "rb") : 0; if (!f) return 2;
	n = fread(b, 1, sizeof b - 1, f); fclose(f);
	while (i < n) {
		if (!memcmp(b + i, "\033*b0W", 5)) {
			unsigned len = le(b + i + 5, 4), last = le(b + i + 9, 2), first = le(b + i + 11, 2), rows = le(b + i + 15, 2);
			struct jbg_dec_state d; size_t used; i += 21;
			jbg_dec_init(&d); int r = jbg_dec_in(&d, b + i, len, &used); i += len;
			unsigned w = jbg_dec_getwidth(&d), h = jbg_dec_getheight(&d); unsigned char *p = jbg_dec_getimage(&d, 0);
			if (!p || h != rows || first != (fill == 0)) { printf("\nBAD STRIP %d on page %d\n", strips + 1, page + 1); return 1; }
			early += r != JBG_EOK; memcpy(pg + fill, p, w / 8 * h); fill += w / 8 * h; jbg_dec_free(&d); strips++;
			if (last) { char s[999]; snprintf(s, sizeof s, "%s-%d.pbm", v[2], ++page); f = fopen(s, "wb");
				fprintf(f, "P4\n%u %zu\n", w, fill / (w / 8)); fwrite(pg, 1, fill, f); fclose(f);
				printf("<%d strips, %d cut> ", strips, early); fill = strips = early = 0; }
		} else if (!memcmp(b + i, "\033%-12345X", 9)) i += 9;
		else if (!memcmp(b + i, "@PJL", 4)) { unsigned char *e = memchr(b + i, '\n', n - i); *e = 0; char *s = (char *)b + i;
			if (strstr(s, "SET") || strstr(s, "NAME") || strstr(s, "EOJ")) printf("%s ", s + 5);
			i = e - b + 1; }
		else if (b[i] == 27) { size_t j = i + 1; while (j < n && !isupper(b[j])) j++; printf("%.*s ", (int)(j - i), b + i + 1); i = j + 1; }
		else { printf("\nunexpected byte %02x at %zu\n", b[i], i); return 1; }
	}
	puts(""); return fill != 0;
}
