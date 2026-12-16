#!/usr/bin/env bash
# One bots-only match for the automatic improvement loop. NOT time limited: it ends when the match does (one player left),
# when the server crashes, or when the log has not moved for STALL_MINUTES (a hang).
#
# usage: autoimprove/run_match.sh <iteration-name> [bots]      e.g. run_match.sh iter1 99
# result: autoimprove/runs/<name>/reboot.log  (+ launcher.log, result.txt with how it ended)
#
# Safety (learned the hard way, see RebootBotWork/AGENTS.md): stops only the launcher it started itself (never by name), and uses the installed
# DLL (~/localnite-launcher/Project Reboot 3.0.dll) unless DLL= says otherwise.
# PORT (default 7787): the test server's game port (the DLL's -PORT flag; its log is then reboot_<port>.log). Off 7777 it runs next to the backend's
# real matches: the backend only sends players to whoever holds 7777, so nobody lands in the test. PORT=7777 is the old way: it refuses to start,
# and stops, while a real server is running.
NAME=${1:?iteration name}; BOTS=${2:-99}
STALL_MINUTES=${STALL_MINUTES:-12}
GAME="${GAME:-/run/media/guestd/General/FortniteLinux/Season 7}"   # GAME=<other season folder> tests the DLL on another build
PORT="${PORT:-7787}"
# Seconds from the bots appearing to the bus (default 60; it was 15 until 2026-12-10). With 15 the bots sometimes landed on a map that was still streaming in
# (first world scan 560-4000 props instead of ~10000, full ~40 s after the bots appear): no chests or floor loot yet, pickaxe brawls, half the wood. That
# load timing moved the numbers more than the changes being tested (iter33-36). Results from before 60 are not comparable with results after it.
BUS_DELAY="${BUS_DELAY:-60}"
# The account the test server signs in with. It must NOT be the one the backend's match servers use (host@projectreboot.dev) when a real server can
# be running: the backend keeps one session per account and client, so the second sign-in logs the first server out, and a 7.30 server that is
# logged out mid-match goes "back to the lobby", streams the frontend maps in and crashes (iter32, twice). Set HOST_EMAIL/HOST_PASSWORD to an account
# of its own for parallel runs; with the default, only run when no real server is up.
[ -z "${HOST_EMAIL:-}" ] && [ -f "$HOME/.config/reboot-bottest" ] && . "$HOME/.config/reboot-bottest"   # made by make_test_account.sh
HOST_EMAIL="${HOST_EMAIL:-host@projectreboot.dev}"; HOST_PASSWORD="${HOST_PASSWORD:-12345678}"
LOG="$GAME/FortniteGame/Binaries/Win64/reboot.log"; [ "$PORT" != 7777 ] && LOG="$GAME/FortniteGame/Binaries/Win64/reboot_$PORT.log"
DLL="${DLL:-$HOME/localnite-launcher/Project Reboot 3.0.dll}"
HERE="$(cd "$(dirname "$0")" && pwd)"
OUT="$HERE/runs/$NAME"; mkdir -p "$OUT"
others() { ps -eo args | grep -E "[S]hipping.exe" | grep "host@projectreboot.dev" | grep -v "BOT_TEST" | wc -l; }
# on its own port and with an account of its own, a real server is no reason to stop (on the shared account it would log the test out)
[ "$PORT" != 7777 ] && [ "$HOST_EMAIL" != "host@projectreboot.dev" ] && others() { echo 0; }
if [ "$(others)" -ne 0 ]; then echo "ABORT: a real server is running, not starting a test" | tee "$OUT/result.txt"; exit 3; fi
if command -v ss >/dev/null && ss -uln 2>/dev/null | grep -q ":$PORT "; then echo "ABORT: UDP port $PORT is in use (another test?)" | tee "$OUT/result.txt"; exit 4; fi
if ! curl -s -m 3 -o /dev/null http://127.0.0.1:5000/; then echo "ABORT: the backend (port 5000) is not up" | tee "$OUT/result.txt"; exit 5; fi
[ -f "$DLL" ] || { echo "ABORT: no DLL at $DLL" | tee "$OUT/result.txt"; exit 6; }
SNAPDIR="$(dirname "$LOG")/reboot_snapshots"   # storm snapshots written by the DLL (see TelStormSnapshot); start each run with none
rm -rf "$SNAPDIR"
# the same Proton build as the backend's match servers (and the client): with a different one a second instance never started the server
BACKEND_CFG="$HOME/Documents/FortniteLinux/LawinServerV2/Config/config.json"
PROTON_TAG="${PROTON_TAG:-$( [ -f "$BACKEND_CFG" ] && python3 -I -c "import json,sys; print(json.load(open(sys.argv[1])).get('matchmaking',{}).get('ProtonTag',''))" "$BACKEND_CFG" 2>/dev/null )}"
PROTON_ARGS=(); [ -n "$PROTON_TAG" ] && PROTON_ARGS=(--proton-tag "$PROTON_TAG")
START=$(date +%s)
cd ~/localnite-launcher || exit 1
nohup ./localnite-launcher --buildpath "$GAME" --dll ./Tellurium.dll --inject-delay 3000 "${PROTON_ARGS[@]}" --helpers --debug --server --server-dll "$DLL" \
  --email "$HOST_EMAIL" --password "$HOST_PASSWORD" -- -BOT_TEST -BOT_COUNT=$BOTS -BOT_BUS_DELAY=$BUS_DELAY -BOT_MAX_SECONDS=100000000 -BOT_EXIT -PORT=$PORT $EXTRA_ARGS > "$OUT/launcher.log" 2>&1 &   # EXTRA_ARGS: more game arguments, e.g. EXTRA_ARGS=-BOT_OFF=7 (A/B switches, BotBrain.h BotOffMask)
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
  # the server never started (the log was not touched since this run began): fail after 4 minutes instead of waiting out the stall time.
  # Seen when a normal Fortnite client is already open: the second instance does not come up, and the old reboot.log is still lying there.
  if { [ ! -f "$LOG" ] || [ "$(stat -c %Y "$LOG")" -lt "$START" ]; } && [ $((NOW-START)) -gt 240 ]; then WHY="never started: reboot.log was not written (is a Fortnite client or another server already open?)"; break; fi
  if [ $((NOW-LASTMOVE)) -gt $((STALL_MINUTES*60)) ]; then WHY="stalled: no log output for $STALL_MINUTES minutes"; break; fi
  if ! kill -0 $LPID 2>/dev/null; then WHY="launcher exited"; break; fi
done
sleep 6
# never copy a log from before this run: it would be digested as if it were this match
if [ -f "$LOG" ] && [ "$(stat -c %Y "$LOG")" -ge "$START" ]; then cp "$LOG" "$OUT/reboot.log"; fi
stop_mine
if [ -d "$SNAPDIR" ]; then rm -rf "$OUT/snapshots"; cp -r "$SNAPDIR" "$OUT/snapshots"; fi
echo "$WHY after $(( $(date +%s) - START )) s" | tee "$OUT/result.txt"
