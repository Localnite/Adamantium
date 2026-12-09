#!/usr/bin/env bash
# Run the same build several times in a row so a change can be told apart from noise (one match swings a lot: players left at 125 s ranged 33-52
# between iterations whose changes could not explain it). Runs <name>a, <name>b, ... through run_match.sh and digests each.
#
# usage: autoimprove/run_series.sh <iteration-name> [count=2] [bots=99]     e.g. run_series.sh iter6 2 99   -> runs/iter6a, runs/iter6b
# then:  python3 -I autoimprove/compare.py iter5 iter6     (median and spread per metric, and whether the difference is outside the noise)
NAME=${1:?iteration name}; COUNT=${2:-2}; BOTS=${3:-99}
HERE="$(cd "$(dirname "$0")" && pwd)"
LETTERS=(a b c d e f)
for ((i = 0; i < COUNT && i < ${#LETTERS[@]}; i++)); do
  RUN="$NAME${LETTERS[$i]}"
  echo "=== $RUN ($((i + 1)) of $COUNT)"
  "$HERE/run_match.sh" "$RUN" "$BOTS" > "$HERE/$RUN.out" 2>&1
  cat "$HERE/runs/$RUN/result.txt" 2>/dev/null
  python3 -I "$HERE/next.py" "$RUN" > "$HERE/runs/$RUN/next.txt" 2>&1 || echo "digest failed for $RUN"
  # a crash or an abort ends the series: running on would only repeat it
  if ! grep -q "^finished" "$HERE/runs/$RUN/result.txt" 2>/dev/null; then echo "series stopped after $RUN: $(cat "$HERE/runs/$RUN/result.txt" 2>/dev/null)"; exit 1; fi
done
