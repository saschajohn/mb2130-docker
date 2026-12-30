/* JBIG1 (ITU-T T.82) strip encoder for Panasonic KX-MB2100 series GDI printers.
 *
 * Each strip is a single-stripe, single-plane image using the two-line template
 * (LRLTWO) and typical prediction (TPBON).
 *
 * The printer's hardware decoder has a flaw: some byte alignments between the
 * compressed data and the decoded pixels stall it.  Panasonic's encoder follows the
 * decoder's input position while it encodes and, when a bad alignment turns up, ends
 * the strip at an earlier safe row.  This file does the same.  An ordinary encoder
 * (libjbig, say) produces valid JBIG1, but without that protection.
 *
 * Decoder model: the decoder has consumed `dec` bytes.  A renormalisation can make
 * it fetch one byte or two.  Two events are unsafe:
 *   - two double fetches in a row;
 *   - a stuffed FF 00 pair arriving where a row ends just after a fetch.
 */
#include "strip.h"
#include "qmtab.h"
#include <stdlib.h>
#include <string.h>

/* Context shared by the typical-prediction flag (T.82 figure 14), expressed in this
 * file's numbering: six pixels above (x-3..x+2) in bits 9-4, four to the left in 3-0. */
#define TP_CONTEXT 0x195
#define MAXL (STRIP_LINES * 2)

struct strip_enc {
	/* output */
	unsigned char *buf;
	size_t len, cap;
	/* arithmetic coder */
	unsigned char st[1024], mps[1024];
	unsigned c, a;
	int ct, sc;
	unsigned char pend;
	int first;
	/* decoder model */
	int enc, dec;            /* bytes produced / bytes fetched by the decoder */
	int two_run;             /* last fetch was a double one */
	int two, one;            /* kind of fetch caused by the last pixel */
	int near_end;            /* a fetch happened on the last-but-one pixel */
	int row_fetch[MAXL];     /* fetch position at each row end, -1 if none */
	unsigned char row_two[MAXL];
	int nend, end_pos[MAXL], end_row[MAXL];
	unsigned width, row, keep; /* current row; rows this strip will cover */
	int force;               /* never cut: used when not even one row is safe */
};

struct strip_enc *strip_new(void) { return calloc(1, sizeof(struct strip_enc)); }
void strip_free(struct strip_enc *e) { if (e) { free(e->buf); free(e); } }

static void put(struct strip_enc *e, int b)
{
	if (e->len == e->cap) {
		size_t cap = e->cap ? e->cap * 2 : 65536;
		unsigned char *p = realloc(e->buf, cap);
		if (!p) abort();
		e->buf = p;
		e->cap = cap;
	}
	e->buf[e->len++] = (unsigned char)b;
}

/* The coder's very first byte is a placeholder and is never sent. */
static void put_code(struct strip_enc *e, int b)
{
	if (e->first) e->first = 0;
	else put(e, b);
}

/* Do stuffed bytes at positions enc..enc+n meet a recorded row end?  If so the strip
 * has to end at that row. */
static int stuffing_unsafe(struct strip_enc *e, int n)
{
	if (e->force) return 0;
	for (int i = e->nend - 1; i >= 0; i--)
		if (e->enc <= e->end_pos[i] && e->end_pos[i] <= e->enc + n) {
			e->keep = e->end_row[i];
			e->nend = i;
			return 1;
		}
	return 0;
}

/* Returns non-zero when the strip must be cut. */
static int byte_out(struct strip_enc *e)
{
	unsigned t = e->c >> 19;
	if (t == 0xff) { e->sc++; return 0; }
	if (t < 0x100) {
		if (!e->first) e->enc++;
		put_code(e, e->pend);
		if (e->sc > 0 && stuffing_unsafe(e, e->sc)) return 1;
		e->enc += e->sc;
		for (; e->sc; e->sc--) { put_code(e, 0xff); put_code(e, 0); }
	} else {
		put_code(e, ++e->pend);
		if (e->pend == 0xff) {
			put_code(e, 0);
			if (stuffing_unsafe(e, 1)) return 1;
		}
		e->enc += e->sc + 1;
		for (; e->sc; e->sc--) put_code(e, 0);
	}
	e->pend = (unsigned char)t;
	return 0;
}

static void flush_byte(struct strip_enc *e, int b)
{
	put_code(e, b & 0xff);
	if ((b & 0xff) == 0xff) { put_code(e, 0); stuffing_unsafe(e, 1); }
	e->enc++;
}

static void flush(struct strip_enc *e)
{
	unsigned t = (e->c + e->a - 1) & 0xffff0000u;
	e->c = (t < e->c ? t + 0x8000 : t) << e->ct;
	if (e->c & 0xf8000000u) {
		flush_byte(e, e->pend + 1);
		if (e->c & 0x7fff800) {
			e->enc += e->sc;
			for (; e->sc; e->sc--) put_code(e, 0);
		}
	} else {
		put_code(e, e->pend);
		e->enc++;
		if (e->sc > 0) stuffing_unsafe(e, e->sc);
		e->enc += e->sc;
		for (; e->sc; e->sc--) { put_code(e, 0xff); put_code(e, 0); }
	}
	if (e->c & 0x7fff800) {
		flush_byte(e, e->c >> 19);
		if (e->c & 0x7f800) flush_byte(e, e->c >> 11);
	}
}

/* Code one pixel.  `left` = pixels remaining in the row after this one, or the row
 * width for the typical-prediction flag.  Returns non-zero when the strip must be cut. */
static int code(struct strip_enc *e, unsigned cx, int pix, unsigned left)
{
	const struct qe *q = &qmtab[e->st[cx]];
	int before = e->two || e->two_run, fetched;

	e->a -= q->lsz;
	if (pix == e->mps[cx] && (e->a & 0x8000)) {
		e->two = e->one = e->two_run = 0;
		fetched = before;
	} else {
		int need, shifts = 0;
		if (pix != e->mps[cx]) {
			if (e->a >= q->lsz) { e->c += e->a; e->a = q->lsz; }
			if (q->swtch) e->mps[cx] ^= 1;
			e->st[cx] = q->nlps;
		} else {
			if (e->a < q->lsz) { e->c += e->a; e->a = q->lsz; }
			e->st[cx] = q->nmps;
		}
		need = e->ct < 4 ? e->ct + 5 : e->ct - 3; /* shifts until the decoder fetches */
		do {
			e->a <<= 1;
			e->c <<= 1;
			if (--e->ct == 0) {
				if (byte_out(e)) return 1;
				e->c &= 0x7ffff;
				e->ct = 8;
			}
			shifts++;
		} while (e->a < 0x8000);
		if (shifts < need) {
			e->two = e->one = e->two_run = 0;
		} else if (shifts < need + 8) {
			e->dec += 1;
			e->two = 0;
			e->one = 1;
		} else {
			e->dec += 2;
			if (e->two_run && !e->force) {
				for (unsigned i = e->keep; i; i--)
					if (e->row_two[i - 1]) e->keep = i - 1;
				return 1;
			}
			e->two_run = e->two = 1;
			e->one = 0;
		}
		fetched = e->two || e->one || before;
	}
	if (left == 1) {
		e->row_fetch[e->row] = fetched ? e->dec : -1;
		if (e->near_end) {
			e->end_pos[e->nend] = e->dec;
			e->end_row[e->nend++] = e->row;
		}
	} else if (left == 2) {
		e->near_end = fetched;
	}
	if (left == 0 || left == e->width)
		e->row_two[e->keep] = e->two || e->two_run;
	return 0;
}

/* Returns non-zero when the strip must be cut. */
static int code_rows(struct strip_enc *e, const unsigned char *rows, size_t stride, unsigned lines)
{
	unsigned w = e->width;
	size_t bytes = (w + 7) / 8;
	unsigned char *up = calloc(1, bytes + 2);
	int cut = 0, differs = 1;
	if (!up) abort();

	for (unsigned y = 0; y < lines && !cut; y++) {
		const unsigned char *cur = rows + y * stride;
		int was = differs;
		e->row = y;
		differs = memcmp(cur, up, bytes) != 0;
		cut = code(e, TP_CONTEXT, differs == was, w);
		if (!cut && differs) {
			unsigned above = up[0] >> 6, left = 0;
			for (unsigned x = 0; x < w; x++) {
				unsigned nx = x + 2;
				int pix = cur[x >> 3] >> (7 - (x & 7)) & 1;
				above = (above << 1 | (nx < w ? up[nx >> 3] >> (7 - (nx & 7)) & 1 : 0)) & 0x3f;
				if (code(e, above << 4 | left, pix, w - 1 - x)) { cut = 1; break; }
				left = (left << 1 | pix) & 0xf;
			}
			memcpy(up, cur, bytes);
		}
		if (!cut) e->keep++;
	}
	free(up);
	return cut;
}

static void be32(unsigned char *p, unsigned v)
{
	p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
}

static unsigned encode(struct strip_enc *e, const unsigned char *rows, unsigned width,
                      size_t stride, unsigned lines, const unsigned char **out, size_t *len)
{
	e->len = 0;
	for (int i = 0; i < 20; i++) put(e, 0);
	memset(e->st, 0, sizeof e->st);
	memset(e->mps, 0, sizeof e->mps);
	e->c = 0; e->a = 0x10000; e->ct = 11; e->sc = 0; e->first = 1; e->pend = 0;
	e->enc = 0; e->dec = 3; e->two_run = 0; e->nend = 0;
	e->width = width; e->keep = 0;

	code_rows(e, rows, stride, lines);

	if (!e->force && e->keep && e->row_two[e->keep - 1]) e->keep--;
	flush(e);
	/* Pad so that the end marker does not meet a fetch at a row end either. */
	put(e, 0);
	e->enc++;
	for (unsigned i = 1; i <= e->keep; ) {
		int k = e->row_fetch[e->keep - i];
		if (k != -1 && k != 0 && e->enc > k + 1) break;
		if (k + 1 == e->enc) { put(e, 0); e->enc += 1; i = 1; }
		else if (k == e->enc) { put(e, 0); put(e, 0); e->enc += 2; i = 1; }
		else i++;
	}
	put(e, 0xff);
	put(e, 0x02);

	e->buf[2] = 1; /* one bit plane */
	be32(e->buf + 4, width);
	be32(e->buf + 8, e->keep);
	be32(e->buf + 12, e->keep);
	e->buf[19] = 0x48; /* LRLTWO | TPBON */
	*out = e->buf;
	*len = e->len;
	return e->keep;
}

unsigned strip_encode(struct strip_enc *e, const unsigned char *rows, unsigned width,
                      size_t stride, unsigned lines, const unsigned char **out, size_t *len)
{
	unsigned n;

	e->force = 0;
	n = encode(e, rows, width, stride, lines, out, len);
	if (n == 0) { /* the very first row is unsafe: send it alone, there is no better cut */
		e->force = 1;
		n = encode(e, rows, width, stride, 1, out, len);
	}
	return n;
}
