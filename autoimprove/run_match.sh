#!/usr/bin/env bash
# One bots-only match for the automatic improvement loop. NOT time limited: it ends when the match does (one player left),
# when the server crashes, or when the log has not moved for STALL_MINUTES (a hang).
#
# usage: autoimprove/run_match.sh <iteration-name> [bots]      e.g. run_match.sh iter1 99
# result: autoimprove/runs/<name>/reboot.log  (+ launcher.log, result.txt with how it ended)
#
# Safety (learned the hard way, see RebootBotWork/AGENTS.md): it refuses to start when a real server is running, stops only the
# launcher it started itself (never by name), and uses the installed DLL (~/localnite-launcher/Project Reboot 3.0.dll).
NAME=${1:?iteration name}; BOTS=${2:-99}
STALL_MINUTES=${STALL_MINUTES:-12}
GAME="/run/media/guestd/General/FortniteLinux/Season 7"
LOG="$GAME/FortniteGame/Binaries/Win64/reboot.log"
DLL="${DLL:-$HOME/localnite-launcher/Project Reboot 3.0.dll}"
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="$HERE/runs/$NAME"; mkdir -p "$OUT"
others() { ps -eo args | grep -E "[S]hipping.exe" | grep "host@projectreboot.dev" | grep -v "BOT_TEST" | wc -l; }
if [ "$(others)" -ne 0 ]; then echo "ABORT: a real server is running, not starting a test" | tee "$OUT/result.txt"; exit 3; fi
if ! curl -s -m 3 -o /dev/null http://127.0.0.1:5000/; then echo "ABORT: the backend (port 5000) is not up" | tee "$OUT/result.txt"; exit 5; fi
[ -f "$DLL" ] || { echo "ABORT: no DLL at $DLL" | tee "$OUT/result.txt"; exit 6; }
START=$(date +%s)
cd ~/localnite-launcher || exit 1
nohup ./localnite-launcher --buildpath "$GAME" --dll ./Tellurium.dll --inject-delay 3000 --helpers --debug --server --server-dll "$DLL" \
  --email host@projectreboot.dev --password 12345678 -- -BOT_TEST -BOT_COUNT=$BOTS -BOT_BUS_DELAY=15 -BOT_MAX_SECONDS=100000000 -BOT_EXIT > "$OUT/launcher.log" 2>&1 &
LPID=$!
stop_mine() { kill -TERM $LPID 2>/dev/null; sleep 8; kill -KILL $LPID 2>/dev/null; }
WHY="unknown"
LASTSIZE=0; LASTMOVE=$START
while true; do
  sleep 10
  NOW=$(date +%s)
  if [ "$(others)" -ne 0 ]; then WHY="aborted: a real server appeared"; stop_mine; break; fi
  if [ -f "$LOG" ] && [ "$(stat -c %Y "$LOG")" -ge "$START" ]; then
    SIZE=$(stat -c %s "$LOG")
    if [ "$SIZE" -ne "$LASTSIZE" ]; then LASTSIZE=$SIZE; LASTMOVE=$NOW; fi
    if grep -a -q "BotTest: closing the server" "$LOG"; then WHY="finished"; break; fi
    if grep -a -q "CRASHLOG exception" "$LOG"; then WHY="crashed"; break; fi
  fi
  if [ $((NOW-LASTMOVE)) -gt $((STALL_MINUTES*60)) ]; then WHY="stalled: no log output for $STALL_MINUTES minutes"; break; fi
  if ! kill -0 $LPID 2>/dev/null; then WHY="launcher exited"; break; fi
done
sleep 6
cp "$LOG" "$OUT/reboot.log" 2>/dev/null
stop_mine
echo "$WHY after $(( $(date +%s) - START )) s" | tee "$OUT/result.txt"
