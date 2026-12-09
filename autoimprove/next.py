#!/usr/bin/env python3
"""Digest a finished run, compare it with the earlier ones, and write the analyst prompt for it.

usage: next.py <iterN> [--focus "text"]
Writes runs/<iterN>/digest.md, metrics.json and analyst_prompt.txt; prints a metrics table over all iterations and the survival curves.
"""
import json, os, re, subprocess, sys

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.abspath(os.path.join(HERE, "..", "Project Reboot 3.0"))
name = sys.argv[1]
focus = sys.argv[sys.argv.index("--focus") + 1] if "--focus" in sys.argv else ""
run = os.path.join(HERE, "runs", name)
log = os.path.join(run, "reboot.log")
if not os.path.exists(log):
    sys.exit(f"no log at {log}")

def iter_no(n):
    # iter6 < iter6a < iter6b < iter7 (a series of matches of one build is named with a letter suffix, see run_series.sh)
    m = re.search(r"(\d+)([a-z]?)$", n)
    return (int(m.group(1)), m.group(2)) if m else (-1, "")

others = sorted([d for d in os.listdir(os.path.join(HERE, "runs")) if os.path.exists(os.path.join(HERE, "runs", d, "metrics.json")) and d != name and iter_no(d) < iter_no(name)], key=iter_no)
cmd = [sys.executable, "-I", os.path.join(HERE, "digest.py"), log, "--out", os.path.join(run, "digest.md"), "--metrics", os.path.join(run, "metrics.json")]
if others:
    cmd += ["--prev", os.path.join(HERE, "runs", others[-1], "metrics.json")]
subprocess.run(cmd, check=True)

# storm snapshots (the DLL's "screenshots" of bots about to die to the storm): draw them next to their data
if os.path.isdir(os.path.join(run, "snapshots")):
    sp = subprocess.run([sys.executable, "-I", os.path.join(HERE, "snap.py"), name], capture_output=True, text=True)
    open(os.path.join(run, "snapshots", "summary.txt"), "w").write(sp.stdout + sp.stderr)
    print(f"storm snapshots drawn: {len([f for f in os.listdir(os.path.join(run, 'snapshots')) if f.endswith('.png')])} (runs/{name}/snapshots/*.png, summary.txt)")

with open(os.path.join(HERE, "analyst_prompt.md")) as f:
    prompt = f.read()
for key, value in {"{DIGEST}": os.path.join(run, "digest.md"), "{LOG}": log, "{SRC}": SRC, "{HISTORY}": os.path.join(HERE, "LOG.md"),
                   "{FOCUS}": ("FOCUS FOR THIS MATCH (spend most effort here):\n" + focus) if focus else ""}.items():
    prompt = prompt.replace(key, value)
open(os.path.join(run, "analyst_prompt.txt"), "w").write(prompt)

# table over all iterations
keys = ["match_seconds", "react_median", "react_p90", "miss_episodes", "noreact", "fight_hit_pct", "gun_share_4min_pct", "chests_opened", "lowhp_events", "move_PACE", "move_JITTER", "move_THRASH", "move_flags", "struggles", "deaths", "deaths_pickaxe_pct", "deaths_storm_pct", "deaths_fall_pct", "first_gun_median", "notice_behind_mean", "notice_above_mean", "storm_seconds_per_bot", "storm_stuck_escalations", "late_drop_failures", "vehicle_boards", "perf_bot_ms_avg", "perf_fps_median", "targets_met", "crashes"]
names = others + [name]
print("%-22s" % "metric" + "".join("%10s" % n for n in names))
for k in keys:
    row = []
    for n in names:
        try:
            row.append(str(json.load(open(os.path.join(HERE, "runs", n, "metrics.json"))).get(k, "-")))
        except OSError:
            row.append("-")
    print("%-22s" % k + "".join("%10s" % v for v in row))
print()
for n in names:
    pts = {}
    for l in open(os.path.join(HERE, "runs", n, "reboot.log"), errors="replace"):
        m = re.search(r"BotTest: (\d+)s into the match, phase \d+, (\d+) players left", l)
        if m:
            pts[int(m.group(1))] = int(m.group(2))
    if pts:
        at = lambda t: pts[min(pts, key=lambda x: abs(x - t))]
        print(f"{n}: players left at 125s={at(125)} 245s={at(245)} 485s={at(485)} 725s={at(725)} 965s={at(965)}")
print(f"\nanalyst prompt: {os.path.join(run, 'analyst_prompt.txt')}")
