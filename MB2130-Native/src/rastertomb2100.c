/* CUPS raster filter for the Panasonic KX-MB2100 series (KX-MB2130 and relatives).
 * usage: rastertomb2100 job user title copies options [file] */
#include "gdi.h"
#include <cups/cups.h>
#include <cups/raster.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static volatile sig_atomic_t cancelled;
static void on_term(int s) { (void)s; cancelled = 1; }

static int media_code(const char *s)
{
	if (!strcasecmp(s, "ThinPaper")) return MEDIA_THIN;
	if (!strcasecmp(s, "ThickPaper")) return MEDIA_THICK;
	if (!strcasecmp(s, "Label")) return MEDIA_LABEL;
	if (!strcasecmp(s, "Envelope")) return MEDIA_ENVELOPE;
	return MEDIA_PLAIN;
}

/* Reads one page.  Returns NULL on error (already logged). */
static struct page *read_page(cups_raster_t *ras, const cups_page_header2_t *h)
{
	const struct paper *pp;
	struct page *pg;
	double pw = h->cupsPageSize[0], ph = h->cupsPageSize[1];
	int dpi = h->HWResolution[0], ncomp = h->cupsBitsPerPixel / 8, inverted, x, y;
	unsigned char *row;

	if (pw <= 0 || ph <= 0) { pw = h->PageSize[0]; ph = h->PageSize[1]; }
	if ((dpi != 600 && dpi != 300) || h->HWResolution[1] != h->HWResolution[0]
	    || h->cupsBitsPerColor != 8 || h->cupsColorOrder != CUPS_ORDER_CHUNKED
	    || (ncomp != 1 && ncomp != 3) || h->cupsBytesPerLine < h->cupsWidth * (unsigned)ncomp) {
		fprintf(stderr, "ERROR: Unsupported raster format (%ux%u dpi, %u bits per pixel).\n",
		        h->HWResolution[0], h->HWResolution[1], h->cupsBitsPerPixel);
		return 0;
	}
	switch (h->cupsColorSpace) {
	case CUPS_CSPACE_W: case CUPS_CSPACE_SW: case CUPS_CSPACE_RGB: case CUPS_CSPACE_SRGB: inverted = 0; break;
	case CUPS_CSPACE_K: inverted = 1; break;
	default:
		fprintf(stderr, "ERROR: Unsupported raster colour space %d.\n", (int)h->cupsColorSpace);
		return 0;
	}
	if (!(pp = paper_find(h->cupsPageSizeName, pw, ph))) {
		pp = paper_find("A4", 0, 0);
		fprintf(stderr, "WARNING: Page size %.0fx%.0f points is not supported, using A4.\n", pw, ph);
	}
	pg = page_new(pp, dpi, media_code(h->MediaType), h->MediaPosition == 1 || h->ManualFeed,
	              h->cupsInteger[0] == 1);
	row = malloc(h->cupsBytesPerLine);
	if (!pg || !row) {
		fputs("ERROR: Out of memory.\n", stderr);
		goto fail;
	}

	/* Where the raster sits on the page: from the imageable area Ghostscript used. */
	{
		double left = h->cupsImagingBBox[0], bottom = h->cupsImagingBBox[1];
		if (h->cupsImagingBBox[2] <= left) { left = h->Margins[0]; bottom = h->Margins[1]; }
		if (h->cupsWidth >= (unsigned)(pw * dpi / 72)) left = 0;     /* full-page raster */
		if (h->cupsHeight >= (unsigned)(ph * dpi / 72)) bottom = 0;
		x = (int)(left * dpi / 72 + .5);
		y = (int)(ph * dpi / 72 + .5) - (int)(bottom * dpi / 72 + .5) - (int)h->cupsHeight;
	}
	fprintf(stderr, "DEBUG: %s %d dpi, raster %ux%u at %d,%d, printed area %dx%d at %d,%d\n", pp->name,
	        dpi, h->cupsWidth, h->cupsHeight, x, y, pg->w, pg->h, pg->left, pg->top);

	for (unsigned i = 0; i < h->cupsHeight; i++) {
		if (cancelled) goto fail;
		if (cupsRasterReadPixels(ras, row, h->cupsBytesPerLine) != h->cupsBytesPerLine) {
			if (!cancelled) fputs("ERROR: The page data ended early.\n", stderr);
			goto fail;
		}
		if (inverted) for (unsigned k = 0; k < h->cupsBytesPerLine; k++) row[k] = ~row[k];
		page_row(pg, x, y + (int)i, row, h->cupsWidth, ncomp);
	}
	free(row);
	return pg;
fail:
	free(row);
	page_free(pg);
	return 0;
}

int main(int argc, char **argv)
{
	struct job job = { 0 };
	struct sigaction sa;
	struct page *prev = 0, *pg;
	cups_page_header2_t h;
	cups_raster_t *ras;
	const char *data = getenv("CUPS_DATADIR"), *table = getenv("MB2100_HALFTONE");
	char path[1024], host[256] = "";
	int fd = 0, n = 0, rc = 0;

	if (argc < 6 || argc > 7) {
		fputs("ERROR: usage: rastertomb2100 job user title copies options [file]\n", stderr);
		return 1;
	}
	if (argc == 7 && (fd = open(argv[6], O_RDONLY)) < 0) {
		fprintf(stderr, "ERROR: Unable to open raster file: %s\n", strerror(errno));
		return 1;
	}
	memset(&sa, 0, sizeof sa);
	sa.sa_handler = on_term;
	sigaction(SIGTERM, &sa, 0);
	signal(SIGPIPE, SIG_IGN);

	if (!table) {
		snprintf(path, sizeof path, "%s/mb2100/halftone.tbl", data ? data : "/usr/share/cups");
		table = path;
	}
	if (!halftone_load(table))
		fprintf(stderr, "DEBUG: %s not usable, using the built-in halftone screen\n", table);

	gethostname(host, sizeof host - 1);
	job.user = argv[2];
	job.title = argv[3];
	job.host = host;
	job.out = stdout;

	if (!(ras = cupsRasterOpen(fd, CUPS_RASTER_READ))) {
		fputs("ERROR: Unable to read the raster stream.\n", stderr);
		return 1;
	}
	/* The last page of a two-sided job is marked, so stay one page behind. */
	while (!cancelled && !rc && cupsRasterReadHeader2(ras, &h)) {
		if (!n) { job.duplex = h.Duplex; job.tumble = h.Tumble; }
		if (!(pg = read_page(ras, &h))) { rc = !cancelled; break; }
		if (prev) {
			rc = job_page(&job, prev, 0) != 0;
			page_free(prev);
		}
		prev = pg;
		fprintf(stderr, "PAGE: %d 1\n", ++n);
	}
	/* Also after an error or a cancel: always leave the printer with a complete job. */
	if (prev) {
		if (job_page(&job, prev, 1)) rc = 1;
		page_free(prev);
	}
	if (job_end(&job)) {
		fputs("ERROR: Unable to send the job to the printer.\n", stderr);
		rc = 1;
	}
	if (!n && !rc && !cancelled) fputs("DEBUG: The job has no pages.\n", stderr);
	cupsRasterClose(ras);
	if (fd) close(fd);
	return rc;
}
