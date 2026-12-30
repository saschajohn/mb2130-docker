#!/bin/bash
# Render tests/battle/*.ps to PPM pages, the way the working sessions did it:
# pstops first (with the vendor PPD), then Ghostscript's ppmraw device.
# usage: render.sh <dir-with-ppd> <outdir>   (run inside the oracle container;
# see ../oracle.sh for how the reference .prn captures are produced)
set -u
PPDDIR=${1:?dir containing p.ppd}; OUT=${2:?output dir for *.ppm.gz}
mkdir -p "$OUT"
/usr/sbin/cupsd >/dev/null 2>&1
for i in $(seq 50); do lpstat -r 2>/dev/null | grep -q running && break; sleep .2; done
lpadmin -p b -E -v file:/dev/null -P "$PPDDIR/p.ppd" >/dev/null 2>&1
export PRINTER=b PPD=/etc/cups/ppd/b.ppd   # MUST be set, or the page size is wrong
while IFS='|' read -r n f o c; do
	[ -f "$f" ] || continue
	CONTENT_TYPE=application/postscript /usr/lib/cups/filter/pstops 1 user title 1 "$o" "$f" > "/tmp/page.ps" 2>/dev/null </dev/null
	gs -q -dBATCH -dNOPAUSE -dPARANOIDSAFER -sDEVICE=ppmraw -sOutputFile=/tmp/page.ppm /tmp/page.ps >/dev/null 2>&1
 gzip -1 < /tmp/page.ppm > "$OUT/$n.ppm.gz" && echo "ok $n $(stat -c %s "$OUT/$n.ppm.gz")"
done < "$(dirname "$0")/cases_battle"
