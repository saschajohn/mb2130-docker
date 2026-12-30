/* Page layout, halftoning and printer language for the Panasonic KX-MB2100 series. */
#include "gdi.h"
#include "strip.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <sys/utsname.h>

#ifndef VERSION
#define VERSION "1.0"
#endif

const struct paper papers[] = {
	/* name          points      code     w     h  left env man dup */
	{ "Letter",      612,  792,     2, 4896, 6400, 102, 0, 0, 1 },
	{ "Legal",       612, 1008,     3, 4896, 8200, 102, 0, 0, 1 },
	{ "A4",          595,  842,    26, 4768, 6814,  96, 0, 0, 1 },
	{ "A5",          420,  595,    25, 3296, 4760, 100, 0, 1, 0 },
	{ "B5",          516,  729,    45, 4096, 5870, 101, 0, 0, 0 },
	{ "ISOB5",       499,  709,    65, 3936, 5706, 110, 0, 0, 0 },
	{ "Env10",       297,  684,    81, 2272, 5500, 101, 1, 1, 0 },
	{ "EnvDL",       312,  624,    90, 2400, 4996,  99, 1, 1, 0 },
	{ "16K",         553,  765,    17, 4384, 6178, 110, 0, 0, 0 },
	{ "85x13",       612,  936, 10010, 4896, 7600, 102, 0, 0, 1 },
	{ "85x134",      612,  964, 10021, 4896, 7840, 102, 0, 0, 1 },
	{ "Youkei4gou",  298,  666, 10014, 2272, 5350, 104, 1, 1, 0 },
	{ "Choukei3gou", 340,  666, 10002, 2624, 5350, 105, 1, 1, 0 },
	{ "Choukei4gou", 256,  581, 10019, 1920, 4642, 102, 1, 1, 0 },
	{ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 }
};

const struct paper *paper_find(const char *name, double pw, double ph)
{
	const struct paper *p, *best = 0;
	double d, bestd = 4; /* points */

	for (p = papers; p->name; p++)
		if (name && !strcmp(name, p->name)) return p;
	for (p = papers; p->name; p++) {
		d = fabs(pw - p->pw) + fabs(ph - p->ph);
		if (d < bestd) { bestd = d; best = p; }
	}
	return best;
}

/* ---- halftoning: a pixel is black when screen[y % 96][x % 96] < curve[darkness] ---- */

#define SCREEN 96
#define TBL_SIZE 75090
static unsigned char screen[2][SCREEN][SCREEN]; /* [0] 600 dpi, [1] 300 dpi */
static unsigned char curve[2][256];

struct spot { double v; int i, tie; };
static int by_spot(const void *a, const void *b)
{
	const struct spot *p = a, *q = b;
	return p->v < q->v ? 1 : p->v > q->v ? -1 : p->tie - q->tie;
}

/* Plain 45 degree clustered dot, for when Panasonic's table is not installed. */
static void builtin_screen(int k, int period)
{
	static struct spot s[SCREEN * SCREEN];
	const double f = 2 * 3.14159265358979 / period;
	int n = SCREEN * SCREEN;

	for (int i = 0; i < n; i++) {
		int x = i % SCREEN, y = i / SCREEN;
		s[i].v = floor((cos(f * (x + y + .5)) + cos(f * (x - y + .25))) * 1e6);
		s[i].i = i;
		s[i].tie = (int)(i * 5701L % n); /* spread equal pixels evenly, or grey areas show bands */
	}
	qsort(s, n, sizeof *s, by_spot);
	for (int r = 0; r < n; r++)
		screen[k][s[r].i / SCREEN][s[r].i % SCREEN] = (unsigned char)(r * 255L / n);
	for (int i = 0; i < 256; i++) curve[k][i] = (unsigned char)i;
}

int halftone_load(const char *path)
{
	static unsigned char b[TBL_SIZE + 1];
	FILE *f = path ? fopen(path, "rb") : 0;
	size_t n = 0;

	if (f) { n = fread(b, 1, sizeof b, f); fclose(f); }
	if (n == TBL_SIZE) {
		memcpy(screen[1], b + 0x1ac, sizeof screen[1]);
		memcpy(screen[0], b + 0x922c, sizeof screen[0]);
		memcpy(curve[1], b + 0x1228c, 256);
		memcpy(curve[0], b + 0x123ec, 256);
		return 1;
	}
	builtin_screen(0, 8);
	builtin_screen(1, 6);
	return 0;
}

/* ---- pages ---- */

struct page *page_new(const struct paper *pp, int dpi, int media, int manual, int tonersave)
{
	struct page *p = calloc(1, sizeof *p);
	int half = dpi == 300, rows, extra;

	if (!p) return 0;
	p->paper = pp;
	p->dpi = dpi;
	if (pp->envelope) media = MEDIA_ENVELOPE;
	else if (media == MEDIA_ENVELOPE) media = MEDIA_PLAIN;
	p->media = media;
	p->manual = manual || pp->manual || media == MEDIA_THICK || media == MEDIA_LABEL;
	p->tonersave = tonersave;
	p->w = pp->w >> half;
	p->h = pp->h >> half;
	p->left = pp->left >> half;
	rows = (int)(pp->ph * dpi / 72.0 + .5);
	extra = rows - (p->h + dpi / 3);
	p->top = dpi / 6 + (extra > 0 ? extra : 0);
	p->stride = (size_t)p->w / 8;
	p->bits = calloc(p->h, p->stride);
	if (!p->bits) { free(p); return 0; }
	return p;
}

void page_free(struct page *p) { if (p) { free(p->bits); free(p); } }

void page_row(struct page *p, int x, int y, const unsigned char *px, int n, int ncomp)
{
	int k = p->dpi == 300;
	const unsigned char *scr;
	unsigned char *out;

	x -= p->left;
	y -= p->top;
	if (y < 0 || y >= p->h) return;
	if (x < 0) { px += (long)-x * ncomp; n += x; x = 0; }
	if (n > p->w - x) n = p->w - x;
	scr = screen[k][y % SCREEN];
	out = p->bits + y * p->stride;
	for (; n > 0; n--, x++, px += ncomp) {
		unsigned g = ncomp == 1 ? px[0] : (307u * px[0] + 604u * px[1] + 113u * px[2]) >> 10;
		unsigned d = 255 - g;
		if (!d) continue;
		if (p->tonersave) d = d * 692 / 1000;
		if (scr[x % SCREEN] < curve[k][d]) out[x >> 3] |= 0x80 >> (x & 7);
	}
}

/* ---- printer language ---- */

#define UEL "\033%-12345X"

/* Text inside a quoted PJL string: no quotes, no control characters. */
static void pjl_text(FILE *f, const char *key, const char *s)
{
	fprintf(f, "%s=\"", key);
	for (int n = 0; s && *s && n < 80; s++, n++) {
		unsigned char c = (unsigned char)*s;
		putc(c < 32 || c > 126 || c == '"' ? '_' : c, f);
	}
	fputs("\"\n", f);
}

static void le16(FILE *f, unsigned v) { putc(v & 255, f); putc(v >> 8 & 255, f); }
static void le32(FILE *f, unsigned long v) { le16(f, v & 0xffff); le16(f, v >> 16 & 0xffff); }

static void job_start(struct job *j, const struct page *p)
{
	FILE *f = j->out;
	struct utsname u;
	time_t now = time(0);
	char when[40] = "";
	struct tm *tm = localtime(&now);

	/* The printer cannot turn over small, thick or adhesive media. */
	if (!p->paper->duplex || (p->media != MEDIA_PLAIN && p->media != MEDIA_THIN)) j->duplex = 0;

	if (tm) strftime(when, sizeof when, "%Y/%m/%d %H:%M:%S", tm);
	fputs(UEL "@PJL COMMENT Panasonic KX-MB2100 GDI\n", f);
	fputs("@PJL COMMENT DriverVersion=\"rastertomb2100 " VERSION "\"\n", f);
	if (!uname(&u)) fprintf(f, "@PJL COMMENT OSVersion=\"%s %s\"\n", u.sysname, u.machine);
	fputs("@PJL COMMENT Monochrome MFP\n@PJL COMMENT Soc Type=WanLi\n", f);
	fprintf(f, "@PJL JOB TIME=\"%s\"\n", when);
	pjl_text(f, "@PJL JOB NAME", j->title);
	pjl_text(f, "@PJL JOB OWNER", j->user);
	pjl_text(f, "@PJL JOB HOST", j->host);
	fputs("@PJL SET RET=ON\n@PJL SET COPIES=1\n@PJL SET ECONOMODE=OFF\n", f);
	fprintf(f, "@PJL SET DUPLEX=%s\n", j->duplex ? "ON" : "OFF");
	if (j->duplex) fprintf(f, "@PJL SET BINDING=%s\n", j->tumble ? "SHORTEDGE" : "LONGEDGE");
	fputs("@PJL ENTER LANGUAGE=GDI\r\n", f);
}

int job_page(struct job *j, const struct page *p, int last)
{
	FILE *f = j->out;
	int marks = 0, back;

	if (!j->enc && !(j->enc = strip_new())) return -1;
	if (!j->npages) job_start(j, p);
	back = j->duplex && !j->tumble && (j->npages & 1);
	j->npages++;

	fprintf(f, "\033&&%dS", j->duplex && last ? 2 : 0);
	fprintf(f, "\033&r%dW\033&r%dL", p->dpi, p->dpi);
	fprintf(f, "\033&&%dY\033&l%dA\033&l%dH", p->media, p->paper->code, p->manual ? 6 : 2);
	fprintf(f, "\033&&11W\033*r%dT\033*r%dS\033&a%dL", p->h, p->w, p->left);
	fprintf(f, "\033&l%dE\033&&%dT", p->dpi / 6, back ? 3 : 0);

	for (int y = 0; y < p->h; ) {
		int block = p->h - y < STRIP_LINES ? p->h - y : STRIP_LINES;
		for (int end = y + block; y < end; ) {
			const unsigned char *data;
			size_t len;
			int n = (int)strip_encode(j->enc, p->bits + y * p->stride, p->w, p->stride,
			                          end - y, &data, &len);
			fputs("\033*b0W", f);
			le32(f, len);
			le16(f, y + n == p->h);
			le16(f, y == 0);
			le16(f, 11);
			le16(f, n);
			le32(f, 0);
			fwrite(data, 1, len, f);
			y += n;
		}
	}
	for (size_t i = 0, n = p->stride * p->h; i < n && !marks; i++) marks = p->bits[i] != 0;
	fprintf(f, "\033&&%dR", marks);
	return ferror(f) ? -1 : 0;
}

int job_end(struct job *j)
{
	if (j->npages) {
		fputs(UEL, j->out);
		pjl_text(j->out, "@PJL EOJ", j->title);
		fputs(UEL, j->out);
	}
	strip_free(j->enc);
	j->enc = 0;
	return fflush(j->out) || ferror(j->out) ? -1 : 0;
}
