#!/bin/bash
# Byte-compare the driver core with jobs captured from Panasonic's own filter.
# usage: oracle.sh <capture dir: in/cases_full, pgm/*.ppm.gz, out/*.prn> <halftone table>
# Only the driver version, OS, time and host lines are ignored.
O=$1; T=$2; B=${BUILD:-build}; tmp=$(mktemp -d); trap 'rm -rf $tmp' EXIT
strip_vars() { LC_ALL=C sed -E '/^@PJL (COMMENT (Driver|OS)Version|JOB TIME|JOB HOST)=/d'; }
one() { IFS='|' read -r n f o c <<< "$1"; p=Letter d=600 m=0 h=0 ts=0 dup=1 tum=0
 for x in $o; do case $x in PageSize=*) p=${x#*=};; Resolution=Draft) d=300;; InputSlot=Manual) h=1;; TonerSave=True) ts=1;;
  Duplex=None) dup=0;; Duplex=DuplexTumble) tum=1;; MediaType=Envelope) m=2;; MediaType=ThickPaper) m=3;; MediaType=Label) m=4;; MediaType=ThinPaper) m=5;; esac; done
 gzip -dc $O/pgm/$n.ppm.gz | $B/ppm2gdi $T $p $d $m $h $ts $dup $tum | strip_vars > $tmp/$n.a; strip_vars < $O/out/$n.prn > $tmp/$n.b
 if [ -s $tmp/$n.a ] && cmp -s $tmp/$n.a $tmp/$n.b; then echo "same $n"; else echo "DIFF $n $(cmp $tmp/$n.a $tmp/$n.b 2>&1 | sed 's/.*differ/differ/') sizes $(stat -c %s $tmp/$n.a $tmp/$n.b | xargs)"; fi; rm -f $tmp/$n.?; }
export -f one strip_vars; export O T B tmp
tr '\n' '\0' < $O/in/cases_full | xargs -0 -P4 -I{} bash -c 'one "$1"' _ {} > $tmp/r; grep DIFF $tmp/r | sort
s=$(grep -c ^same $tmp/r) n=$(grep -c . $O/in/cases_full); echo "$s of $n jobs byte-identical to the original driver"; [ $s = $n ]
