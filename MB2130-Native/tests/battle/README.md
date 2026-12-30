# Battle tests

Adversarial inputs for the driver core, kept separate from `oracle.sh`
(which replays captured jobs). Everything here feeds the *same* rendered
pages to this driver and to Panasonic's original filter and requires
byte-identical printer output, modulo the PJL lines that legitimately
vary per run.

## Corpus

`cases_battle` + `*.ps` — nine pages chosen to attack the fragile paths:

| file | what it stresses |
|---|---|
| `vlines.ps` | 1-px vertical lines: pixel-context lookups at every phase |
| `hlines.ps` | 1-px horizontal lines: identical-row prediction and row ends |
| `black.ps` | fully black page |
| `grad.ps` | all 256 grey levels in one page |
| `edge_greys.ps` | greys at the thresholds where the toner-save curve rounds |
| `checks.ps` | checkerboards, including 1-px cells (worst case for the arithmetic coder) |
| `flush.ps` | content flush against the printable-area edges |
| `corners.ps` | single dots in opposite corners (x=0 and x=w-1 bounds) |
| `mixed6.ps` | six alternating blank/black pages: back-page insertion at every strip boundary |

## Scripts

- `battle.sh <capture dir> <halftone table>` — byte-compare the corpus
  (needs `<dir>/pgm/*.ppm.gz` renders and `<dir>/out/*.prn` oracle captures).
- `render.sh` — how the PPM renders are produced (pstops, then Ghostscript
  ppmraw). Run inside the oracle container.
- `genras.c` — hostile CUPS raster streams via libcupsimage (1×1 page,
  unknown PageSize, sRGB, inverted K, 300 dpi, 3-page duplex,
  duplex on a non-duplexable size) that can be piped straight into
  `build/rastertomb2100`.
- `fuzz_more.c` — pattern-structured JBIG fuzzer; every strip is decoded
  back with libjbig and compared bit-exact. Pairs with `../fuzz.c`.

## Gotchas learned while building this

1. Capture oracle output with the queue network-isolated
   (`docker run --network none`): with an address the original driver
   emits an extra `@PJL JOB PCIP=` line this driver does not send.
2. The vendor PPD defaults to `DuplexNoTumble`, i.e. **duplex on** —
   an oracle harness that defaults to simplex reports a 25-byte diff
   (the `@PJL SET BINDING=LONGEDGE` line) on every duplex case.
3. `pstops` needs `PPD`/`PRINTER` exported; without them Ghostscript
   silently renders at the wrong page size and every later comparison
   is garbage.
