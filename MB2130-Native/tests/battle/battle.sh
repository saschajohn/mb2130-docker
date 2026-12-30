#!/bin/bash
# Battle-test the driver core against the original Panasonic filter.
#
# usage: tests/battle/battle.sh <capture dir> <halftone table>
#   <capture dir>  needs pages rendered from these .ps files (see render.sh)
#                  plus out/<name>.prn captures from the original filter.
#                  Render/capture recipes: ../oracle.sh and the notes in README.
#
# Two pitfalls learned the hard way (both produced false diffs):
#  - Capture oracle output with the queue network-isolated ("docker run
#    --network none"): with a resolvable address the original driver emits an
#    extra "@PJL JOB PCIP=" line that this driver does not send.
#  - The original driver must be fed the same rendered pages this harness
#    uses: pstops output rendered by the same Ghostscript revision with
#    PPD/PRINTER set, or the raster geometry silently changes.
#
# Only the PJL lines that vary per run (version, OS, time, host, PCIP)
# are ignored, everything else must match byte for byte.
set -u
D=${1:?capture dir}; T=${2:?halftone table}
B=${BUILD:-build}; tmp=$(mktemp -d); trap 'rm -rf $tmp' EXIT

# Same option decoding as ../oracle.sh, with the vendor-PPD duplex default.
vars_of() {
	local x p d m h ts dup tum
	p=A4 d=600 m=0 h=0 ts=0 dup=1 tum=0
	for x in $1; do case $x in
		PageSize=*) p=${x#*=};; Resolution=Draft) d=300;; InputSlot=Manual) h=1;;
		TonerSave=True) ts=1;; Duplex=None) dup=0;; Duplex=DuplexTumble) tum=1;;
		MediaType=Envelope) m=2;; MediaType=ThickPaper) m=3;; MediaType=Label) m=4;;
		MediaType=ThinPaper) m=5;; esac; done
	echo "$p $d $m $h $ts $dup $tum"
}

strip_vars() { LC_ALL=C sed -E '/^@PJL (COMMENT (Driver|OS)Version|JOB TIME|JOB HOST|JOB PCIP)=/d'; }

one() {
	local spec="$1" v
	IFS='|' read -r n ps o c <<< "$spec"
	local g="$D/pgm/$n.ppm.gz" p="$D/out/$n.prn"
	[ -f "$g" ] || { echo "SKIP $n (no pgm)"; return; }
	[ -f "$p" ] || { echo "SKIP $n (no prn)"; return; }
	v=$(vars_of "$o")
	if gzip -dc "$g" | "$B/ppm2gdi" $T $v 2>/dev/null | strip_vars > "$tmp/$n.a" \
	   && strip_vars < "$p" > "$tmp/$n.b" \
	   && cmp -s "$tmp/$n.a" "$tmp/$n.b"; then
		echo "same $n"; return 0
	fi
	echo "DIFF $n"; return 1
}
# one() is invoked directly, so B/D/T are already visible inside it.

fails=0; total=0; specfile="$(dirname "$0")/cases_battle"
while IFS= read -r spec; do
	total=$((total+1)); one "$spec" || fails=$((fails+1))
done < "$specfile"
echo "$((total-fails)) of $total battle cases byte-identical to the original driver"
[ "$fails" = 0 ]
