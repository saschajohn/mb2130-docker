#ifndef STRIP_H
#define STRIP_H
#include <stddef.h>
/* Longest strip, in lines, that the printer accepts. */
#define STRIP_LINES 512
struct strip_enc;
struct strip_enc *strip_new(void);
void strip_free(struct strip_enc *);
/* Encode up to `lines` (<= STRIP_LINES) rows of 1-bit pixels (MSB first, 1 = black)
 * as one JBIG1 image.  Returns the number of rows the image covers, which can be
 * fewer than `lines` but is never 0; the caller must continue with a new strip from there.
 * The encoded image is available through *out / *len until the next call. */
unsigned strip_encode(struct strip_enc *, const unsigned char *rows, unsigned width,
                      size_t stride, unsigned lines, const unsigned char **out, size_t *len);
#endif
