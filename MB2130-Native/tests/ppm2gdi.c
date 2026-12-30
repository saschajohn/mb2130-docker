/* Test helper: feed full-page PPM (P6) pages through the driver core.
 * ppm2gdi table paper dpi media manual tonersave duplex tumble < pages.ppm > job.prn */
#include "../src/gdi.h"
#include <stdlib.h>
static int num(void) { int c, n = 0; while ((c = getchar()) == '#' || c <= ' ') { if (c == EOF) exit(3); if (c == '#') while (getchar() != '\n'); }
	do n = n * 10 + c - '0'; while ((c = getchar()) > ' '); return n; }
int main(int c, char **v)
{
	struct job j = { "title", "user", "host", 0, 0, stdout, 0, 0 };
	struct page *prev = 0;
	if (c != 9 || !halftone_load(v[1])) return 2;
	j.duplex = atoi(v[7]); j.tumble = atoi(v[8]);
	while (getchar() == 'P') {
		getchar();
		int w = num(), h = num(); num();
		unsigned char *row = malloc(w * 3);
		struct page *p = page_new(paper_find(v[2], 0, 0), atoi(v[3]), atoi(v[4]), atoi(v[5]), atoi(v[6]));
		for (int y = 0; y < h; y++) { if (fread(row, 3, w, stdin) != (size_t)w) return 4; page_row(p, 0, y, row, w, 3); }
		free(row);
		if (prev) { job_page(&j, prev, 0); page_free(prev); }
		prev = p;
	}
	if (prev) { job_page(&j, prev, 1); page_free(prev); }
	return job_end(&j) != 0;
}
