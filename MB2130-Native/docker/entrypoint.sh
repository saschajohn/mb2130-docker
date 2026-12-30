#!/bin/sh
# PRINTER_URI  where the printer is, e.g. socket://192.168.1.50:9100 (required)
# QUEUE        queue name (default: a);  PAGESIZE  default paper (default: A4)
set -e
: "${PRINTER_URI:?set PRINTER_URI, e.g. socket://192.168.1.50:9100}"
QUEUE=${QUEUE:-a}
/usr/sbin/cupsd -f & pid=$!
trap 'kill $pid; wait $pid; exit 0' TERM INT
i=0; until lpstat -r 2>/dev/null | grep -q "is running"; do i=$((i+1)); [ $i -gt 100 ] && exit 1; sleep .2; done
# Printing from the network is allowed; administration stays local to the container.
cupsctl --share-printers --remote-any --no-remote-admin
i=0; until lpadmin -p "$QUEUE" -E -v "$PRINTER_URI" -P /usr/share/ppd/panasonic/mb2100.ppd \
  -o PageSize="${PAGESIZE:-A4}" -o printer-is-shared=true -o printer-error-policy=retry-job; do
  i=$((i+1)); [ $i -gt 20 ] && exit 1; sleep .5; done
wait $pid
