/* Generate hostile cups-raster files with libcupsimage (authoritative layout).
 * Writes /o/battle/ras/NN_tag.ras files + manifest listing them. */
#include <cups/raster.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int nfile = 1;

typedef void (*fill_fn)(cups_page_header2_t *, unsigned char *, unsigned);

static void emit(cups_page_header2_t *h, const char *tag, unsigned pages, fill_fn fill)
{
	char fn[256];
	FILE *f;
	cups_raster_t *out;
	snprintf(fn, sizeof fn, "/o/battle/ras/%02d_%s.ras", nfile, tag);
	f = fopen(fn, "wb");
	if (!f) { perror(fn); exit(1); }
	if (!(out = cupsRasterOpen(fileno(f), CUPS_RASTER_WRITE))) { perror("cupsRasterOpen"); exit(1); }
	for (unsigned p = 0; p < pages; p++) {
		h->cupsInteger[0] = (p + 1 == pages);
		if (!cupsRasterWriteHeader2(out, h)) { perror("cupsRasterWriteHeader2"); exit(1); }
		unsigned char *row = malloc(h->cupsBytesPerLine);
		for (unsigned y = 0; y < h->cupsHeight; y++) {
			fill(h, row, y);
			if (cupsRasterWritePixels(out, row, h->cupsBytesPerLine) != h->cupsBytesPerLine) { perror("pixels"); exit(1); }
		}
		free(row);
	}
	cupsRasterClose(out);
	fclose(f);
	f = fopen("/o/battle/ras/manifest", "a");
	fprintf(f, "%s\n", fn);
	fclose(f);
	printf("%s w=%u h=%u bpp=%u cs=%u dup=%d pages=%u\n", fn, h->cupsWidth, h->cupsHeight,
	       h->cupsBitsPerPixel, h->cupsColorSpace, h->Duplex, pages);
	nfile++;
}

static void fill_white(cups_page_header2_t *h, unsigned char *r, unsigned y) { memset(r, 0xff, h->cupsBytesPerLine); }
static void fill_black(cups_page_header2_t *h, unsigned char *r, unsigned y) { memset(r, 0, h->cupsBytesPerLine); }
static void fill_grey(cups_page_header2_t *h, unsigned char *r, unsigned y) { memset(r, (unsigned char)y, h->cupsBytesPerLine); }
static void fill_noise(cups_page_header2_t *h, unsigned char *r, unsigned y) { for (unsigned x = 0; x < h->cupsBytesPerLine; x++) r[x] = rand() & 0xff; }

static void mkhdr(const char *name, unsigned w, unsigned hgt, unsigned bpp,
                  unsigned bpc, unsigned order, unsigned cs, unsigned pw, unsigned ph,
                  unsigned dpi, int duplex, int tumble, int medpos,
                  double b0, double b1, double b2, double b3, cups_page_header2_t *h)
{
	memset(h, 0, sizeof *h);
	h->cupsColorSpace = cs;
	h->cupsBitsPerColor = bpc;
	h->cupsBitsPerPixel = bpp;
	h->cupsColorOrder = order;
	h->cupsWidth = w;
	h->cupsHeight = hgt;
	h->cupsBytesPerLine = (w * bpp + 7) / 8;
	h->HWResolution[0] = h->HWResolution[1] = dpi;
	h->PageSize[0] = pw; h->PageSize[1] = ph;
	h->Duplex = duplex; h->Tumble = tumble;
	h->MediaPosition = medpos;
	h->NumCopies = 1;
	snprintf(h->MediaType, sizeof h->MediaType, "Plain");
	snprintf(h->cupsPageSizeName, sizeof h->cupsPageSizeName, "%s", name);
	h->cupsImagingBBox[0] = b0; h->cupsImagingBBox[1] = b1;
	h->cupsImagingBBox[2] = b2; h->cupsImagingBBox[3] = b3;
	h->Margins[0] = (int)b0; h->Margins[1] = (int)b1;
}

int main(void)
{
	cups_page_header2_t h;

	/* A4 white simplex */
	mkhdr("A4", 4958, 7016, 8, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_W, 595, 842, 600, 0, 0, 0, 12, 12, 583, 830, &h);
	emit(&h, "white_a4", 1, fill_white);
	/* A4 solid black */
	emit(&h, "black_a4", 1, fill_black);
	/* 1x1 pixel page */
	mkhdr("A4", 1, 1, 8, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_W, 595, 842, 600, 0, 0, 0, 12, 12, 583, 830, &h);
	emit(&h, "one_px", 1, fill_black);
	/* full-page raster (bbox covers whole page: left/top offsets become 0) */
	mkhdr("A4", 4958, 7016, 8, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_W, 595, 842, 600, 0, 0, 0, 0, 0, 595, 842, &h);
	emit(&h, "nobbox", 1, fill_grey);
	/* unknown PageSize name, matching A4 dims -> must fall back to A4 */
	mkhdr("DejaVu", 4958, 7016, 8, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_W, 595, 842, 600, 0, 0, 0, 12, 12, 583, 830, &h);
	emit(&h, "weird_size", 1, fill_noise);
	/* sRGB colour input (3 bytes/px) */
	mkhdr("A4", 4958, 7016, 24, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_SRGB, 595, 842, 600, 0, 0, 0, 12, 12, 583, 830, &h);
	emit(&h, "srgb", 1, fill_noise);
	/* inverted K colour space */
	mkhdr("A4", 4958, 7016, 8, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_K, 595, 842, 600, 0, 0, 0, 12, 12, 583, 830, &h);
	emit(&h, "inverted_k", 1, fill_grey);
	/* 300 dpi draft */
	mkhdr("A4", 2479, 3508, 8, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_W, 595, 842, 300, 0, 0, 0, 12, 12, 583, 830, &h);
	emit(&h, "draft300", 1, fill_noise);
	/* 3-page duplex long-edge */
	mkhdr("A4", 4958, 7016, 8, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_W, 595, 842, 600, 1, 0, 0, 12, 12, 583, 830, &h);
	emit(&h, "duplex3", 3, fill_noise);
	/* A5 (non-duplexable) with duplex+tumble requested: driver must force simplex */
	mkhdr("A5", 3296, 4760, 8, 8, CUPS_ORDER_CHUNKED, CUPS_CSPACE_W, 595, 842, 600, 1, 1, 0, 12, 12, 583, 830, &h);
	emit(&h, "a5_dup_tum", 3, fill_grey);
	return 0;
}
