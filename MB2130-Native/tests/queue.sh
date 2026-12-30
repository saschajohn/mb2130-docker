#!/bin/bash
# Inside the image: print through a real CUPS queue to a fake network printer; jobs land in /o.
cat > /tmp/p.pl <<'P'
use IO::Socket::INET; my $s=IO::Socket::INET->new(LocalAddr=>"127.0.0.1",LocalPort=>9100,Listen=>5,ReuseAddr=>1) or die $!;
my $n=0; while(my $c=$s->accept){ $n++; open my $f,">","/o/tmp$n"; binmode $f; while(sysread($c,my $b,65536)){syswrite $f,$b} close $f; close $c; rename "/o/tmp$n","/o/job$n.prn" }
P
perl /tmp/p.pl & 
PRINTER_URI=socket://127.0.0.1:9100 /entrypoint.sh > /o/entry.log 2>&1 &
for i in $(seq 300); do lpstat -p a 2>/dev/null | grep -q idle && break; sleep .2; done; cupsctl --debug-logging; sleep 2
for i in $(seq 100); do lpstat -p a 2>/dev/null | grep -q idle && break; sleep .2; done
k=0; while IFS='|' read -r name file opts; do k=$((k+1)); t=$(date +%s%N)
 lp -s -d a -t "$name" $opts /t/$file || echo "lp failed $name"
 for i in $(seq 600); do [ -f /o/job$k.prn ] && break; sleep .1; done
 [ -f /o/job$k.prn ] && mv /o/job$k.prn /o/$name.prn && echo "$name $(( ($(date +%s%N)-t)/1000000 )) ms $(stat -c %s /o/$name.prn) bytes" || { echo "$name: NO OUTPUT"; k=$((k-1)); }
done < /t/cases_q
cp /var/log/cups/error_log /o/error_log; uname -m; file /usr/lib/cups/filter/rastertomb2100 2>/dev/null; cupstestppd -W translations -W sizes /usr/share/ppd/panasonic/mb2100.ppd
