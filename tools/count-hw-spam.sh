# count-hw-spam.sh <log>...: counters of repeated errors from missing hardware + times of key launches (from "galaxys top N", needs galaxys_diag=1)
P=(
 "no mib to monotonic clock|CoreTime monotonic"
 "giving up waiting for match|MG wait 5s timeout"
 "Unable to get AppleDiagnosticDataAccess|MG syscfg missing"
 "no-sdio-devices\" property not found|WiFi no-sdio"
 "WiFi device not found|WiFi device not found"
 "kMGQWifiAddress) returned NULL|MG wifi addr NULL"
 "dlci.spi-baseband|locationd baseband open"
 "AppleKeyStore error|AppleKeyStore err"
 "CAException thrown: nort|mediaserverd HAL nort"
 "sigkill 2000: mediaserverd|mediaserverd self-kill"
 "exit: accountsd|accountsd crash"
 "galaxys stubs:|stubs published"
 "galaxys peek|peek lines"
 "panic\\(|panic"
)
for L in "$@"; do
  echo "== $L ($(wc -l < $L) lines)"
  for p in "${P[@]}"; do printf "%5d  %s\n" "$(grep -a -c -E "${p%%|*}" $L)" "${p##*|}"; done
done
for L in "$@"; do
  for e in "path=/usr/libexec/backboardd" "SpringBoard.app/SpringBoard" "path=/Applications/Setup.app/Setup" "giving up waiting"; do
    LC_ALL=C awk -v E="$e" '/galaxys top [0-9]+:/ {match($0,/galaxys top [0-9]+/); t=substr($0,RSTART+12,RLENGTH-12)} index($0,E) && !done {print "  first \"" E "\" after top " t; done=1}' $L
  done
done
