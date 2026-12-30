# rastertomb2100

Native CUPS driver for the Panasonic KX-MB2100 series (KX-MB2130 and relatives). It replaces Panasonic's
x86-only `L_H0JDGCZAZ` filter and `L_H0JDJCZAZ` JBIG library with about 700 lines of C that build on any
CUPS system, including 32-bit and 64-bit Raspberry Pi OS.

Status: output is byte-identical to the original driver in 94 captured test jobs, but it has not been
tried on a real printer yet.

## Install on a Raspberry Pi

Run these in this directory.

```shell
sudo apt install cups cups-filters ghostscript gcc make libcups2-dev libcupsimage2-dev python3
make
sudo make install TABLE=../MB2130-Docker/mccgdi-2.0.10-x86_64/data/L_LGJDCT.TBL
sudo lpadmin -p mb2130 -E -v socket://PRINTER-IP:9100 -P /usr/share/ppd/panasonic/mb2100.ppd
lp -d mb2130 /usr/share/cups/data/testprint
```

`L_LGJDCT.TBL` is Panasonic's halftone table, already in this repository under `MB2130-Docker`. With it,
halftoning is identical to the original driver. Without it a built-in screen is used, which has not been
compared on paper. Pure greys can look a little darker than from the Ubuntu 16.04 container: its
Ghostscript 9.26 lightened them, current versions do not.

## Or with Docker

```shell
# from the repository root
docker build -f MB2130-Native/docker/Dockerfile -t mb2130-native .
docker run -d --restart always -p 631:631 -e PRINTER_URI=socket://PRINTER-IP:9100 mb2130-native
```

The queue is called `a` by default (`QUEUE=` changes it), so existing clients keep using
`http://HOST:631/printers/a`. Anyone who can reach port 631 can print; remote administration is off.

## Options

`PageSize`, `InputSlot`, `MediaType`, `Duplex`, `Resolution` (600dpi, 300dpi) and `TonerSave`.
As in the original, two-sided printing only happens on A4, Letter, Legal, 216x330 and 216x340 mm, with
plain or thin paper. Booklet and poster printing and custom sizes are not included.

## How it works

PDF -> Ghostscript (CUPS raster, RGB) -> `src/rastertomb2100.c` (reads pages) -> `src/gdi.c` (crop, halftone,
printer language) -> `src/strip.c` (JBIG1).

`src/strip.c` is not a stock JBIG encoder. Panasonic's library tracks where the printer's decoder reads its
input and ends a strip early when certain byte alignments come up. This driver makes the same cuts.
That this avoids a decoder fault is an inference from the code; replacing it with libjbig is not advised.

## Tests

`tests/oracle.sh CAPTURES TABLE` compares complete jobs with ones captured from the original driver
(the captures are not in this repository).
`tests/decode job.prn prefix` prints a job's commands and writes its pages as PBM images (`make build/decode`, needs libjbig-dev).
`tests/fuzz.c` round-trips random strips through libjbig.
`tests/queue.sh` prints through a real CUPS queue inside the Docker image.
