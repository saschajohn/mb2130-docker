#ifndef GDI_H
#define GDI_H
#include <stdio.h>

struct paper {
	const char *name;
	int pw, ph;             /* page size in points */
	int code;               /* printer's paper number */
	int w, h, left;         /* printed area at 600 dpi: size and distance from the left edge */
	int envelope, manual, duplex; /* envelope; always fed from the manual tray; can be duplexed */
};
extern const struct paper papers[];
const struct paper *paper_find(const char *name, double pw, double ph); /* NULL if unknown */

enum { MEDIA_PLAIN = 0, MEDIA_ENVELOPE = 2, MEDIA_THICK = 3, MEDIA_LABEL = 4, MEDIA_THIN = 5 };

struct page {
	const struct paper *paper;
	int dpi;                /* 600 or 300 */
	int media, manual, tonersave;
	int w, h, left, top;    /* printed area in pixels, position on the page */
	size_t stride;
	unsigned char *bits;    /* 1 = black */
};

struct job {
	const char *title, *user, *host;
	int duplex, tumble;     /* what the user asked for */
	FILE *out;
	/* private */
	struct strip_enc *enc;
	int npages;
};

/* Reads Panasonic's halftone table; returns 0 and uses a built-in screen if that fails. */
int halftone_load(const char *path);

struct page *page_new(const struct paper *, int dpi, int media, int manual, int tonersave);
void page_free(struct page *);
/* Halftone one row.  x, y: position of px[0] on the full page, in pixels.
 * ncomp is 1 (grey, 0 = black) or 3 (RGB). */
void page_row(struct page *, int x, int y, const unsigned char *px, int n, int ncomp);

int job_page(struct job *, const struct page *, int last); /* 0 on success */
int job_end(struct job *);
#endif
