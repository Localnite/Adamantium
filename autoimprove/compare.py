#!/usr/bin/env python3
"""Compare two groups of matches (a baseline and a candidate) and say which differences are outside the noise.

usage: compare.py <baseline> <candidate>      e.g. compare.py iter5 iter6
A group is every run whose name is the prefix, optionally followed by one letter: "iter6" = iter6, iter6a, iter6b, ...
For each metric: the values, the median, and a verdict. A difference counts as real only when the two groups' ranges do not overlap. With one run per
group there is no noise estimate, so the verdict then says so and uses the spread seen across ALL earlier runs in runs/ as a yardstick instead.
"""
import json, os, re, statistics, sys

HERE = os.path.dirname(os.path.abspath(__file__))
RUNS = os.path.join(HERE, "runs")
# lower is better for these; everything else is higher-is-better or neutral
LOWER_BETTER = {"react_median", "react_p90", "noreact", "miss_episodes", "lowhp_events", "move_flags", "move_PACE", "move_JITTER", "move_THRASH", "struggles",
                "deaths_pickaxe_pct", "deaths_storm_pct", "deaths_fall_pct", "first_gun_median", "notice_ahead_mean", "notice_behind_mean", "notice_above_mean",
                "perf_bot_ms_avg", "perf_longest_gap_ms", "fight_noshot_pct", "chests_set_off_for", "storm_seconds_per_bot", "harvest_fail", "vehicle_abandoned", "deaths_within_60s_of_landing", "late_drop_failures", "gun_fight_closest_median", "farm_switched_pct", "fight_gunless_pct", "farm_never_got_there_pct", "deaths_in_retreat", "deaths_unarmed_engage", "deaths_reentered_fight",
                "walk_turn_p90", "walk_turn_p99", "walk_turn_sharp_per_min"}


def group(prefix):
    out = {}
    for d in sorted(os.listdir(RUNS)):
        if re.fullmatch(re.escape(prefix) + r"[a-z]?", d):
            f = os.path.join(RUNS, d, "metrics.json")
            if os.path.exists(f):
                out[d] = json.load(open(f))
    return out


def values(g, key):
    return [m[key] for m in g.values() if isinstance(m.get(key), (int, float))]


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    base, cand = group(sys.argv[1]), group(sys.argv[2])
    if not base or not cand:
        sys.exit(f"no metrics.json for {'baseline' if not base else 'candidate'} (run next.py on the runs first)")
    everything = {}
    for d in os.listdir(RUNS):
        f = os.path.join(RUNS, d, "metrics.json")
        if os.path.exists(f):
            everything[d] = json.load(open(f))
    print(f"baseline {sys.argv[1]}: {', '.join(base)}   candidate {sys.argv[2]}: {', '.join(cand)}\n")
    print("%-26s %-22s %-22s %s" % ("metric", "baseline (median)", "candidate (median)", "verdict"))
    keys = sorted({k for g in (base, cand) for m in g.values() for k, v in m.items() if isinstance(v, (int, float)) and k not in ("match_seconds",)})
    for k in keys:
        b, c = values(base, k), values(cand, k)
        if not b or not c:
            continue
        mb, mc = statistics.median(b), statistics.median(c)
        if len(b) > 1 or len(c) > 1:
            overlap = not (max(b) < min(c) or max(c) < min(b))
            verdict = "within noise (ranges overlap)" if overlap else "OUTSIDE noise"
        else:
            history = values(everything, k)
            yard = (max(history) - min(history)) if len(history) > 2 else 0
            if abs(mc - mb) > yard * 0.5 and yard > 0:
                verdict = f"n=1 each; bigger than half the spread seen so far ({yard:.4g}), repeat to confirm"
            else:
                verdict = "n=1 each; within the spread seen so far, treat as noise"
        if mb != mc:
            better = (mc < mb) if k in LOWER_BETTER else (mc > mb)
            tag = " (better)" if better else " (worse)" if (k in LOWER_BETTER or k.startswith(("gun_", "fight_hit", "left_at", "chests", "targets_met"))) else ""
        else:
            tag = ""
        print("%-26s %-22s %-22s %s%s" % (k, f"{mb:.4g} {b}" if len(b) > 1 else f"{mb:.4g}", f"{mc:.4g} {c}" if len(c) > 1 else f"{mc:.4g}", verdict, tag))


main()
