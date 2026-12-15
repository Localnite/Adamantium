#!/usr/bin/env python3
"""Turns the reboot.log of a bots-only match into a compact markdown digest (and a metrics json) for the improvement loop.

usage: digest.py <reboot.log> [--prev metrics.json] [--out digest.md] [--metrics metrics.json]

Reads the "TM ..." telemetry lines the bots write in -BOT_TEST runs (see the Telemetry section of BotBrain.h) together with the older
BotStats / BotReport / BotTest lines. The digest is meant to be read by a person or a model that cannot see the match: it says where the
bots reacted late, ignored enemies, swung a pickaxe for nothing, or moved in ways a player would not.
"""
import argparse
import collections
import json
import re
import statistics
import sys

LINE = re.compile(r"^\[(\d+)/(\d+)/(\d+)-(\d+):(\d+):(\d+)\] (\w+): (\w+): (.*)$")
KV = re.compile(r"(\w+)=(\([^)]*\)|\S+)")
PERF = re.compile(r"BotPerf: (\d+) bots, ([\d.]+) frames/s, longest gap between frames (\d+) ms; bot code per frame avg ([\d.]+) ms max ([\d.]+) ms")
# EDeathCause values seen in the logs (the DLL prints the enum at start)
DEATH_CAUSE = {0: "storm", 1: "fall", 8: "melee", 23: "vehicle", 24: "shopping cart", 26: "quad crash", 31: "environment", 17: "DBNO timeout"}

# What "good" looks like. Provisional ranges taken from the project goals in the skill (SKILL.md) and the iterations so far; change them when the goals change.
# kind "range": lo..hi is good; "max": value must stay at or under hi; "min": at or over lo.
TARGETS = {
    "react_median": ("range", 0.3, 0.8, "reaction (armed bots), s"),
    "fight_median_s": ("range", 9, 20, "fight length (median), s; real players ~12"),
    "fight_builds_5plus_pct": ("min", 15, None, "fights that placed 5+ pieces %"),
    "fight_gunless_pct": ("max", None, 35, "fights that started without a gun %"),
    "gun_hit_lt1000_pct": ("range", 22, 40, "gun hit rate under 1000u %"),
    "aim_mid_median": ("range", 8, 22, "facing error 500-1000u (median) deg; real players ~15"),
    "aim_close_within30": ("range", 65, 90, "facing within 30 deg under 500u %; real players ~76"),
    "aim_turn_p99": ("min", 220, None, "turn rate p99 deg/s (flicks); real players ~330"),
    "gun_hit_lt2000_pct": ("range", 8, 20, "gun hit rate 1000-2000u %"),
    "gun_fight_closest_median": ("max", None, 450, "closest approach in a gun fight (median), u; real players ~230"),
    "fight_with_mats_pct": ("min", 60, None, "fights that started with 40+ materials %"),
    "react_p90": ("max", None, 2.0, "reaction p90, s"),
    "noreact": ("max", None, 5, "armed bots that never fired at a visible enemy"),
    "fight_hit_pct": ("range", 15, 35, "gun-fight hit rate %"),
    "gun_share_4min_pct": ("min", 40, None, "bots holding a gun at 4 min %"),
    "lowhp_events": ("max", None, 150, "low-health events"),
    "move_flags": ("max", None, 300, "odd-movement flags"),
    "deaths_pickaxe_pct": ("max", None, 35, "deaths by pickaxe % (late game over kills)"),
    "deaths_storm_pct": ("max", None, 8, "deaths by storm %"),
    "deaths_fall_pct": ("max", None, 4, "deaths by fall %"),
    "first_gun_median": ("max", None, 90, "seconds from landing to first gun"),
    "notice_ahead_mean": ("max", None, 1.0, "seconds to notice somebody ahead"),
    "notice_behind_mean": ("max", None, 3.0, "seconds to notice somebody behind"),
    "notice_above_mean": ("max", None, 1.5, "seconds to notice somebody above"),
    "perf_bot_ms_avg": ("max", None, 10.0, "bot code per frame, ms (median)"),
    "perf_fps_median": ("min", 15, None, "server frames per second (median)"),
    "storm_seconds_per_bot": ("max", None, 6.0, "seconds a bot spent in the storm"),
}


def wall(m):
    return int(m.group(4)) * 3600 + int(m.group(5)) * 60 + int(m.group(6))


def parse_kv(text):
    return {k: v for k, v in KV.findall(text)}


def num(value, default=0.0):
    try:
        return float(str(value).rstrip("%").replace("deg/s", "").replace("s", "").replace("deg", ""))
    except ValueError:
        return default


def median(values):
    return statistics.median(values) if values else 0.0


def pct(values, q):
    if not values:
        return 0.0
    values = sorted(values)
    return values[min(len(values) - 1, int(len(values) * q))]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("--prev")
    ap.add_argument("--out")
    ap.add_argument("--metrics")
    args = ap.parse_args()

    tm = collections.defaultdict(list)       # kind -> [(t, kv, raw)]
    other = collections.defaultdict(list)
    first_wall = last_wall = None
    bus_wall = end_wall = None
    crashes = []
    left_curve = []

    with open(args.log, errors="replace") as handle:
        for raw in handle:
            m = LINE.match(raw.rstrip("\n"))
            if not m:
                continue
            w = wall(m)
            first_wall = w if first_wall is None else first_wall
            last_wall = w
            text = m.group(9)

            if text.startswith("TM "):
                parts = text[3:].split(" ", 1)
                kind = parts[0]
                rest = parts[1] if len(parts) > 1 else ""
                if kind in ("harvest", "move", "sum") and rest:
                    sub = rest.split(" ", 1)
                    if kind != "sum" or sub[0] in ("reaction",):
                        pass
                kv = parse_kv(rest)
                first_word = rest.split(" ", 1)[0] if rest and "=" not in rest.split(" ", 1)[0] else ""
                if first_word:
                    kv["_sub"] = first_word
                tm[kind].append((kv, raw.strip()))
            elif "BotPhase phase=3" in text and bus_wall is None:
                bus_wall = w
            elif "BotTest: finished after" in text:
                end_wall = w
                other["finished"].append(text)
            elif "BotTest:" in text and "players left" in text:
                mm = re.search(r"(\d+)s into the match, phase (\d+), (\d+) players left", text)
                if mm:
                    left_curve.append((int(mm.group(1)), int(mm.group(3))))
            elif text.startswith("BotReport: death"):
                other["death"].append(parse_kv(text) | {"_raw": text, "_wall": w})
            elif text.startswith("BotBrain #") and " -> " in text:
                bm = re.match(r"BotBrain #(\d+) (\w+) -> (\w+)", text)
                if bm:
                    other["trans"].append((w, int(bm.group(1)), bm.group(2), bm.group(3)))
            elif text.startswith("BotStormStuck #"):
                other["stormstuck"].append(text)
            elif text.startswith("BotUnstick #"):
                other["unstick"].append(text)
            elif "late drop" in text and "did not take" in text:
                other["latedrop_fail"].append(text)
            elif text.startswith("BotReport: killing blow"):
                other["blow"].append(parse_kv(text))
            elif text.startswith("BotPerf: "):
                pm = PERF.match(text)
                if pm:
                    other["perf"].append([float(x) for x in pm.groups()])
            elif text.startswith("BotStats"):
                other["stats"].append(text)
            elif "CRASHLOG" in text:
                crashes.append(text[:300])
            elif text.startswith("BotStruggle #") or text.startswith("Struggle #") or text.startswith("StruggleResult") or text.startswith("BotStruggleResult"):
                other["struggle"].append(text)
            elif "BotSpawnTime" in text:
                other["spawn"].append(text)

    out = []
    metrics = {}

    def emit(line=""):
        out.append(line)

    duration = (end_wall or last_wall or 0) - (bus_wall or first_wall or 0)
    metrics["match_seconds"] = duration
    metrics["crashes"] = len(crashes)
    emit("# Match digest")
    emit(f"- log span {last_wall - first_wall if first_wall is not None else 0}s, bus to end {duration}s, crashes {len(crashes)}")
    if other["finished"]:
        emit(f"- {other['finished'][-1]}")
    if left_curve:
        marks = [left_curve[0]] + [x for i, x in enumerate(left_curve) if i % max(len(left_curve) // 8, 1) == 0] + [left_curve[-1]]
        emit("- players left over time (s into match: n): " + ", ".join(f"{a}:{b}" for a, b in dict.fromkeys(marks)))
    for c in crashes[:3]:
        emit(f"- CRASH: {c}")
    if left_curve:
        for mark in (125, 245, 485, 725, 965):
            at = min(left_curve, key=lambda x: abs(x[0] - mark))
            if abs(at[0] - mark) <= 60:
                metrics[f"left_at_{mark}"] = at[1]

    # ---- reaction ----
    reacts = [num(kv.get("latency")) for kv, _ in tm["react"]]
    noreact_all = tm["noreact"]
    noreact = [x for x in noreact_all if x[0].get("gun") == "true"]  # an unarmed bot has nothing to fire: not a reaction failure
    emit()
    emit("## Reaction (first seeing an enemy -> first shot at it)")
    if reacts:
        emit(f"- {len(reacts)} logged (capped at 6 per bot): median {median(reacts):.2f}s, p90 {pct(reacts, 0.9):.2f}s, max {max(reacts):.2f}s")
        slow = sorted(tm["react"], key=lambda x: -num(x[0].get("latency")))[:5]
        for kv, raw in slow:
            emit(f"  - slow: latency {kv.get('latency')} dist {kv.get('dist')} from {kv.get('from')} skill {kv.get('skill')} (bot {kv.get('bot')})")
    else:
        emit("- no reactions logged")
    metrics["react_median"] = round(median(reacts), 3)
    metrics["react_p90"] = round(pct(reacts, 0.9), 3)
    emit(f"- never fired at an enemy that was in view for >0.8s while holding a gun (TM noreact): {len(noreact)} (plus {len(noreact_all) - len(noreact)} with no gun)")
    for kv, raw in noreact[:5]:
        emit(f"  - bot {kv.get('bot')} visible_for {kv.get('visible_for')} dist {kv.get('dist')} state {kv.get('state')} gun {kv.get('gun')} shootable {kv.get('shootable')}")
    metrics["noreact"] = len(noreact)

    # ---- missed engagements ----
    emit()
    emit("## Visible, shootable enemy but the bot is not fighting (TM miss, after 1.5s)")
    misses = tm["miss"]
    reasons = collections.Counter()
    examples = collections.defaultdict(list)
    for kv, raw in misses:
        if kv.get("breaking") == "true":
            r = "breaking an obstacle"
        elif kv.get("ignore") == "true":
            r = "ignore timer (IgnoreUntil)"
        elif kv.get("heal") == "true":
            r = "wants to heal"
        elif kv.get("holdgun") == "false":
            r = "no gun in hand"
        elif kv.get("ramp") == "true":
            r = "building a ramp"
        elif num(kv.get("dist")) > num(kv.get("range"), 1e9) and num(kv.get("range")) > 0:
            r = "beyond the held weapon's range"
        elif num(kv.get("governor"), 1) < 0.2:
            r = "governor lull (and nothing else)"
        else:
            r = "UNEXPLAINED"
        reasons[r] += 1
        if len(examples[r]) < 3:
            examples[r].append(kv)
    emit(f"- {len(misses)} episodes (capped at 8 per bot); miss_end lines {len(tm['miss_end'])}")
    for r, n in reasons.most_common():
        emit(f"  - {r}: {n}")
        for kv in examples[r]:
            emit(f"      e.g. bot {kv.get('bot')} seen_for {kv.get('seen_for')} dist {kv.get('dist')} human {kv.get('human')} state {kv.get('state')} aggr {kv.get('aggr')} skill {kv.get('skill')} hp {kv.get('hp')} moving {kv.get('moving')}")
    lasted = [num(kv.get("lasted")) for kv, _ in tm["miss_end"]]
    if lasted:
        emit(f"- how long they lasted: median {median(lasted):.1f}s, p90 {pct(lasted, 0.9):.1f}s")
    metrics["miss_episodes"] = len(misses)
    metrics["miss_unexplained"] = reasons.get("UNEXPLAINED", 0)

    # ---- fights ----
    emit()
    emit("## Fights (Engage state from start to end)")
    fights = tm["fight"]
    if fights:
        durs = [num(kv.get("dur")) for kv, _ in fights]
        shots = [num(kv.get("shots")) for kv, _ in fights]
        hits = [num(kv.get("hits")) for kv, _ in fights]
        builds = [num(kv.get("builds")) for kv, _ in fights]
        noshot = sum(1 for kv, _ in fights if num(kv.get("shots")) == 0 and num(kv.get("melee")) == 0)
        melee_only = sum(1 for kv, _ in fights if num(kv.get("shots")) == 0 and num(kv.get("melee")) > 0)
        gunless = sum(1 for kv, _ in fights if kv.get("gun") == "false")
        lost_hp = []
        for kv, _ in fights:
            a, _, b = kv.get("hp", "0->0").partition("->")
            lost_hp.append(num(a) - num(b))
        emit(f"- {len(fights)} fights: median {median(durs):.1f}s, p90 {pct(durs, 0.9):.1f}s; {noshot} ({100 * noshot // len(fights)}%) ended without a shot or a swing; {melee_only} were melee only; {gunless} started without a gun")
        gun_fights = [kv for kv, _ in fights if kv.get("gun") == "true" and num(kv.get("melee")) == 0]
        gs = sum(num(kv.get("shots")) for kv in gun_fights); gh = sum(num(kv.get("hits")) for kv in gun_fights)
        hit_gun = 100 * gh / max(gs, 1)
        emit(f"- shots/fight median {median(shots):.0f}; gun-only fights {len(gun_fights)}: hit rate {hit_gun:.0f}% ({gh:.0f}/{gs:.0f}); builds/fight median {median(builds):.0f}, fights with any build {sum(1 for b in builds if b > 0)}")
        emit(f"- health change in a fight: median {-median(lost_hp):.0f} (negative = lost)")
        ended = collections.Counter(kv.get("ended") for kv, _ in fights)
        emit("- fights ended into: " + ", ".join(f"{k} {v}" for k, v in ended.most_common()))
        short = [kv for kv, _ in fights if num(kv.get("dur")) < 2.0 and num(kv.get("shots")) == 0]
        emit(f"- quick fights with no shots (< 2s): {len(short)} (engage that was dropped at once)")
        metrics["fights"] = len(fights)
        metrics["fight_noshot_pct"] = round(100 * noshot / len(fights), 1)
        metrics["fight_hit_pct"] = round(hit_gun, 1)
        metrics["fight_builds_median"] = median(builds)
        metrics["fight_median_s"] = round(median(durs), 2)

        # build fights and fight distance (what the user sees: "no high-energy build fights"). The replays of real players (autoimprove/replay, fights.csv)
        # give: fights last ~12 s, the closest approach is ~230u (2.3 m); a build-fight footprint (somebody climbing 5 m+) in ~22% of fights.
        metrics["fight_gunless_pct"] = round(100 * gunless / len(fights), 1)
        metrics["fight_builds_5plus_pct"] = round(100 * sum(1 for b in builds if b >= 5) / len(builds), 1)
        metrics["fight_builds_any_pct"] = round(100 * sum(1 for b in builds if b >= 1) / len(builds), 1)
        gun_close = [num(kv.get("dist", "0->0").partition("->")[2]) for kv in (k for k, _ in fights) if kv.get("gun") == "true" and num(kv.get("melee")) == 0 and num(kv.get("dist", "0->0").partition("->")[2]) > 0]
        if gun_close:
            metrics["gun_fight_closest_median"] = round(median(gun_close))
        mats = [num(kv.get("mats")) for kv, _ in fights if "mats" in kv]
        if mats:
            metrics["fight_start_mats_median"] = round(median(mats))
            metrics["fight_with_mats_pct"] = round(100 * sum(1 for m in mats if m >= 40) / len(mats), 1)
        emit(f"- build fights: {metrics['fight_builds_any_pct']}% of fights placed a piece, {metrics['fight_builds_5plus_pct']}% placed 5 or more; gun fights come within {metrics.get('gun_fight_closest_median', '?')}u at the closest (median); "
             + (f"median materials at the start of a fight {metrics['fight_start_mats_median']}, {metrics['fight_with_mats_pct']}% started with 40+ (a ramp needs 10)" if mats else "materials at fight start not logged"))
    else:
        emit("- none logged")

    lowhp = tm["lowhp"]
    emit()
    emit(f"## Hurt (TM lowhp: below 50 health, one line per bot per 25 s): {len(lowhp)}")
    if lowhp:
        nohealitems = sum(1 for kv, _ in lowhp if num(kv.get("heal_items")) == 0)
        emit(f"- with no healing item at all: {nohealitems} ({100 * nohealitems // len(lowhp)}%); in state: " + ", ".join(f"{k} {v}" for k, v in collections.Counter(kv.get("state") for kv, _ in lowhp).most_common()))
        metrics["lowhp_events"] = len(lowhp)

    # ---- loadout and looting ----
    emit()
    emit("## Loadout and looting")
    loadout = [raw.split("TM sum ", 1)[-1] for kv, raw in tm["sum"] if raw.split("TM sum ", 1)[-1].startswith("loadout")]
    marks = loadout[:1] + loadout[len(loadout) // 4::max(len(loadout) // 4, 1)][:4] + loadout[-1:]
    for line in dict.fromkeys(marks):
        emit(f"- {line}")
    if loadout:
        last = loadout[min(len(loadout) - 1, 3)]
        m = re.search(r"alive=(\d+) with_gun=(\d+)", last)
        if m and int(m.group(1)):
            metrics["gun_share_4min_pct"] = round(100 * int(m.group(2)) / int(m.group(1)), 1)
    chest_line = None
    with open(args.log, errors="replace") as handle:
        for raw in handle:
            if "BotChests so far" in raw:
                chest_line = raw
    if chest_line:
        outcomes = chest_line.split("BotChests so far: ", 1)[-1].strip()
        emit("- chest outcomes: " + outcomes[:900])
        mo = re.search(r"(?:^|, )opened (\d+)", outcomes)
        ms = re.search(r"set off for a chest (\d+)", outcomes)
        if mo and ms:
            metrics["chests_opened"] = int(mo.group(1))
            metrics["chests_set_off_for"] = int(ms.group(1))

    # ---- aim / weapon stats ----
    emit()
    emit("## Accuracy (BotStats, last of the match) and aim error")
    stat_lines = other["stats"]
    last_shots = {}
    for line in stat_lines:
        m = re.match(r"BotStats shots (\w+):(.*)", line)
        if m:
            last_shots[m.group(1)] = m.group(2).strip()
    for kind, text in last_shots.items():
        emit(f"- {kind}: {text}")
    deaths_line = next((l for l in reversed(stat_lines) if l.startswith("BotStats deaths")), None)
    if deaths_line:
        emit(f"- {deaths_line}")
    aim = [kv for kv, _ in tm["sum"] if kv.get("_sub") == "aim_error:" or "aim_error:" in _]
    sums = tm["sum"]
    aim_line = next((raw for kv, raw in reversed(sums) if "aim_error" in raw), None)
    if aim_line:
        emit(f"- {aim_line.split('TM sum ', 1)[-1]}")
    react_line = next((raw for kv, raw in reversed(sums) if " reaction " in raw), None)
    if react_line:
        emit(f"- {react_line.split('TM sum ', 1)[-1]}")

    # ---- harvest ----
    emit()
    emit("## Pickaxing that does not work (TM harvest)")
    harvest = tm["harvest"]
    fails = [kv for kv, raw in harvest if kv.get("_sub") == "fail"]
    weak = [kv for kv, raw in harvest if kv.get("_sub") == "weak"]
    emit(f"- fail (asked to swing >=6 times, nothing landed): {len(fails)}; weak (landed < 1/3 of swings): {len(weak)}")
    for kv in fails[:6]:
        emit(f"  - bot {kv.get('bot')} prop {kv.get('prop')} dist {kv.get('dist')} asked {kv.get('asked')} swung {kv.get('swung')} refused {kv.get('refused')} no_pickaxe {kv.get('no_pickaxe')} waited {kv.get('waited')} for {kv.get('for')}s")
    for kv in weak[:3]:
        emit(f"  - weak: bot {kv.get('bot')} prop {kv.get('prop')} asked {kv.get('asked')} swung {kv.get('swung')} landed {kv.get('landed')}")
    metrics["harvest_fail"] = len(fails)
    metrics["harvest_weak"] = len(weak)

    # ---- movement ----
    emit()
    emit("## Odd movement (TM move: PACE back and forth, SPIN turning in place, JITTER reversals, THRASH goal changes)")
    moves = tm["move"]
    by_flag = collections.Counter(kv.get("flag") for kv, _ in moves)
    emit("- flags: " + (", ".join(f"{k} {v}" for k, v in by_flag.most_common()) or "none"))
    by_combo = collections.Counter((kv.get("flag"), kv.get("state"), kv.get("target")) for kv, _ in moves)
    for (flag, state, target), n in by_combo.most_common(8):
        emit(f"  - {flag} in {state} with target kind {target}: {n}")
    bots = collections.Counter(kv.get("bot") for kv, _ in moves)
    if bots:
        emit("- bots with the most flags: " + ", ".join(f"#{b}:{n}" for b, n in bots.most_common(6)))
    for flag in ("PACE", "SPIN", "JITTER", "THRASH"):
        sample = next(((kv) for kv, _ in moves if kv.get("flag") == flag), None)
        if sample:
            emit(f"  - e.g. {flag}: bot {sample.get('bot')} state {sample.get('state')} path {sample.get('path')} net {sample.get('net')} stop_pct {sample.get('stop_pct')} turn {sample.get('turn')} reversals {sample.get('reversals')} goal_flips {sample.get('goal_flips')} enemy {sample.get('enemy')}")
    state_sums = [raw for kv, raw in sums if "state=" in raw]
    latest = {}
    for kv, raw in sums:
        if "state=" in raw:
            latest[kv.get("state")] = raw.split("TM sum ", 1)[-1]
    for s in latest.values():
        emit(f"- {s}")
    metrics["move_flags"] = len(moves)
    for k, v in by_flag.items():
        metrics[f"move_{k}"] = v

    # ---- deaths ----
    emit()
    emit("## Deaths")
    deaths = other["death"]
    how = collections.Counter()
    for d in deaths:
        killer = d.get("killer", "?")
        how["storm/fall/other" if killer == "nobody" else ("real player" if "real" in d.get("_raw", "") else "bot")] += 1
    emit(f"- {len(deaths)} deaths: " + ", ".join(f"{k} {v}" for k, v in how.items()))
    metrics["deaths"] = len(deaths)

    # by cause: a kill with the pickaxe / a gun comes from "death" lines with a weapon; the environment (storm, fall, quad) comes from "killing blow" lines
    # that carry an EDeathCause number (the same victim can show up in both, so count each victim once)
    cause = collections.Counter()
    seen_victims = set()
    for d in deaths:
        victim = d.get("victim", "?")
        seen_victims.add(victim)
        weapon = d.get("weapon", "").strip("'")
        if "pickaxe" in weapon or "harvest" in weapon:
            cause["pickaxe"] += 1
        elif weapon:
            cause["gun"] += 1
        else:
            code = int(num(d.get("cause"), -1))
            cause[DEATH_CAUSE.get(code, f"cause {code}") if code >= 0 else "engine/other"] += 1
    for b in other["blow"]:
        victim = b.get("victim", "?")
        if victim in seen_victims or b.get("killer") != "nobody":
            continue
        seen_victims.add(victim)
        code = int(num(b.get("cause"), -1))
        cause[DEATH_CAUSE.get(code, f"cause {code}")] += 1
    total_deaths = max(sum(cause.values()), 1)
    emit("- by cause: " + ", ".join(f"{k} {v}" for k, v in cause.most_common()))
    metrics["deaths_pickaxe_pct"] = round(100.0 * cause["pickaxe"] / total_deaths, 1)
    metrics["deaths_storm_pct"] = round(100.0 * cause["storm"] / total_deaths, 1)
    metrics["deaths_fall_pct"] = round(100.0 * cause["fall"] / total_deaths, 1)
    metrics["deaths_vehicle"] = cause["quad crash"] + cause["vehicle"] + cause["shopping cart"]

    # died in a fight it went back into within 30 s of running from one (memory: iter25 had 13-15 a match)
    trans_by = collections.defaultdict(list)
    for w0, b0, frm, to in other["trans"]:
        trans_by[b0].append((w0, frm, to))
    death_wall = {}
    for d in deaths:
        vm = re.match(r"#(\d+)", d.get("victim", ""))
        if vm:
            death_wall[int(vm.group(1))] = d.get("_wall")
    reentered = 0
    for b0, dw in death_wall.items():
        if dw is None:
            continue
        last = [t for t in trans_by.get(b0, []) if t[0] <= dw]
        if last and last[-1][2] == "Engage":
            ends = [t[0] for t in last if t[1] == "Retreat"]
            if ends and last[-1][0] - max(ends) <= 30:
                reentered += 1
    metrics["deaths_reentered_fight"] = reentered
    emit(f"- died in a fight re-entered within 30 s of a retreat: {reentered}")

    # what the bot was doing when it died (TM death)
    td = [kv for kv, _ in tm["death"]]
    if td:
        states = collections.Counter(kv.get("state", "?") for kv in td)
        emit(f"- state at death (n={len(td)}): " + ", ".join(f"{k} {v}" for k, v in states.most_common()))
        metrics["deaths_in_retreat"] = states.get("Retreat", 0)
        metrics["deaths_unarmed_engage"] = sum(1 for kv in td if kv.get("state") == "Engage" and kv.get("gun") == "false")
        emit(f"- died in the storm {sum(1 for kv in td if kv.get('storm') == 'true')}, while airborne {sum(1 for kv in td if kv.get('air') == 'true')}, "
             f"with no gun {sum(1 for kv in td if kv.get('gun') == 'false')}, with a heal item {sum(1 for kv in td if num(kv.get('heal_items')) > 0)}")
        landed = [num(kv.get("landed_ago")) for kv in td if num(kv.get("landed_ago"), -1) >= 0]
        if landed:
            early = sum(1 for x in landed if x < 60)
            emit(f"- died within 60 s of landing: {early} of {len(landed)} (median time since landing {median(landed):.0f} s)")
            metrics["deaths_within_60s_of_landing"] = early

    # ---- hit rate by range (the overall rate is diluted by shots at 2000u+, which nobody hits) ----
    gun_lines = [l for l in other["stats"] if l.startswith("BotStats shots gun:")]
    if gun_lines:
        gm = re.search(r"<500: (\d+)/(\d+) hit.*?<1000: (\d+)/(\d+) hit.*?<2000: (\d+)/(\d+) hit", gun_lines[-1])
        if gm:
            h5, n5, h10, n10, h20, n20 = (int(x) for x in gm.groups())
            metrics["gun_hit_lt500_pct"] = round(100 * h5 / max(n5, 1), 1)
            metrics["gun_hit_lt1000_pct"] = round(100 * (h5 + h10) / max(n5 + n10, 1), 1)
            metrics["gun_hit_lt2000_pct"] = round(100 * h20 / max(n20, 1), 1)
            emit(f"- gun hit rate by range: under 500u {metrics['gun_hit_lt500_pct']}% ({h5}/{n5}), under 1000u {metrics['gun_hit_lt1000_pct']}% ({h5 + h10}/{n5 + n10}), 1000-2000u {metrics['gun_hit_lt2000_pct']}% ({h20}/{n20})")

    # ---- aim tracking: facing error against the bearing to a visible enemy in a fight, and turn rate (the replay tool measures the same for real players) ----
    at = [kv for kv, raw in tm["sum"] if kv.get("_sub") == "aimtrack"]
    if at:
        a = at[-1]
        emit(f"- aim tracking (armed, in a fight, enemy visible): facing error median close {a.get('close_median')} / mid {a.get('mid_median')} / far {a.get('far_median')} deg (p90 {a.get('close_p90')} / {a.get('mid_p90')} / {a.get('far_p90')}), "
             f"within 30 deg {a.get('close_within30')} / {a.get('mid_within30')} / {a.get('far_within30')}%; turn rate median {a.get('turn_median')} p90 {a.get('turn_p90')} p99 {a.get('turn_p99')} deg/s "
             f"[real players: median 15 / 15 / 9, p90 54 / 52 / 80, within 30 deg 76 / 79 / 76%; turn median 10, p90 110, p99 330]")
        for key in ("close_median", "mid_median", "far_median", "close_within30", "mid_within30", "turn_p90", "turn_p99", "turn_median"):
            if key in a and num(a[key], -1) >= 0:
                metrics["aim_" + key] = num(a[key])

    # ---- turning while walking about (outside fights): the "sudden turns" the user saw (TM sum walkturn, iter38+) ----
    wt = [kv for kv, raw in tm["sum"] if kv.get("_sub") == "walkturn"]
    if wt:
        w = wt[-1]
        emit(f"- walking turns (outside fights, moving): turn rate median {w.get('median')} p90 {w.get('p90')} p99 {w.get('p99')} deg/s; "
             f"sharp turns (over 300 deg/s) {w.get('sharp')}, {w.get('sharp_per_min')} a minute of walking")
        for key in ("p90", "p99", "sharp_per_min"):
            if key in w and num(w[key], -1) >= 0:
                metrics["walk_turn_" + key] = num(w[key])

    # ---- storm, landing, noticing, vehicles (TM sum ...) ----
    def last_sum(sub):
        found = [kv for kv, raw in tm["sum"] if kv.get("_sub") == sub]
        return found[-1] if found else None

    emit()
    emit("## Storm, landing, noticing, vehicles")
    storm = last_sum("storm")
    if storm:
        alive_est = max(num(((last_sum("loadout") or {}).get("alive")), 1), 1)
        per_bot = num(storm.get("storm_seconds_total")) / 99.0
        emit(f"- storm: {num(storm.get('storm_seconds_total')):.0f} bot-seconds in the storm in total ({per_bot:.1f} s per bot over 99 bots), {storm.get('bots_in_storm')} in it at the last sample")
        metrics["storm_seconds_per_bot"] = round(per_bot, 2)
    for kv, raw in tm["storm"][:6]:
        emit(f"  - {raw.split('TM ', 1)[-1]}")
    landing = last_sum("landing")
    if landing:
        emit(f"- landing: {landing.get('landed')} landed, median air time {landing.get('air_median')}, first gun for {landing.get('first_gun_n')} bots, median {landing.get('first_gun_median')} after landing")
        fg = num(str(landing.get("first_gun_median", "")).rstrip("s"), -1)
        if fg >= 0:
            metrics["first_gun_median"] = fg
    notice = last_sum("notice")
    if notice:
        emit(f"- noticing: ahead {notice.get('ahead_n')} (mean {notice.get('ahead_mean')}), behind {notice.get('behind_n')} (mean {notice.get('behind_mean')}), above {notice.get('above_n')} (mean {notice.get('above_mean')})")
        for key in ("ahead", "behind", "above"):
            v = num(str(notice.get(key + "_mean", "")).rstrip("s"), -1)
            if v >= 0:
                metrics["notice_" + key + "_mean"] = v
    farm = last_sum("farm")
    if farm:
        picks = max(num(farm.get("picks")), 1)
        emit(f"- farming goal: {farm.get('picks')} props picked, {farm.get('switched_while_standing')} replaced while still standing ({100 * num(farm.get('switched_while_standing')) / picks:.0f}%), "
             f"{farm.get('props_finished')} finished, {farm.get('timed_out')} timed out")
        ends = max(num(farm.get("never_got_there")) + num(farm.get("reached_no_gain")) + num(farm.get("gains")), 1)
        emit(f"- how farm goals ended: {farm.get('gains')} gained wood ({farm.get('wood_gained')} in total), {farm.get('reached_no_gain')} reached the prop and gained none, {farm.get('never_got_there')} never got there")
        metrics["farm_wood_gained"] = int(num(farm.get("wood_gained")))
        metrics["farm_never_got_there_pct"] = round(100 * num(farm.get("never_got_there")) / ends, 1)
        metrics["farm_switched_pct"] = round(100 * num(farm.get("switched_while_standing")) / picks, 1)
        metrics["farm_picks"] = int(num(farm.get("picks")))
    fp = [raw for kv, raw in tm["sum"] if kv.get("_sub") == "farm_props"]
    if fp:
        emit("- farm goals by prop type (that reached the prop): " + fp[-1].split("TM sum farm_props", 1)[-1].strip())
    fc = [raw for kv, raw in tm["sum"] if kv.get("_sub") == "farm_cuts"]
    if fc:
        emit("- what took a farm goal away (state/goal it became): " + fc[-1].split("TM sum farm_cuts", 1)[-1].strip())
    vehicle = last_sum("vehicle")
    if vehicle:
        emit(f"- vehicles: {vehicle.get('walks')} walks to one, {vehicle.get('boards')} boardings, {vehicle.get('abandoned')} walks given up, {vehicle.get('drive_seconds')} s driven over {vehicle.get('drive_distance')}")
        metrics["vehicle_boards"] = int(num(vehicle.get("boards")))
        metrics["vehicle_abandoned"] = int(num(vehicle.get("abandoned")))
    else:
        emit("- vehicles: no vehicle activity logged")

    emit(f"- storm rescue: {len(other['stormstuck'])} 'no progress towards the circle' escalations, {len(other['unstick'])} BotUnstick events "
         f"({sum(1 for u in other['unstick'] if 'put down' in u)} put down on open ground), {len(tm['snapshot'])} storm snapshots written (see runs/<iter>/snapshots, drawn by snap.py), "
         f"{len(other['latedrop_fail'])} late drops the engine refused")
    metrics["storm_stuck_escalations"] = len(other["stormstuck"])
    metrics["late_drop_failures"] = len(other["latedrop_fail"])

    # ---- server performance (BotPerf lines) ----
    perf = other["perf"]
    emit()
    emit("## Server performance (BotPerf, one line a minute)")
    if perf:
        fps = [p[1] for p in perf]
        bot_ms = [p[3] for p in perf]
        gaps = [p[2] for p in perf]
        worst = [p[4] for p in perf]
        emit(f"- frames/s: median {median(fps):.1f}, worst {min(fps):.1f}; longest gap between frames {max(gaps):.0f} ms (median {median(gaps):.0f} ms)")
        emit(f"- bot code per frame: median avg {median(bot_ms):.1f} ms, worst single frame {max(worst):.0f} ms")
        metrics["perf_fps_median"] = round(median(fps), 1)
        metrics["perf_bot_ms_avg"] = round(median(bot_ms), 1)
        metrics["perf_longest_gap_ms"] = int(max(gaps))
    else:
        emit("- no BotPerf lines")

    # ---- stuck ----
    structs = other["struggle"]
    freed = sum(1 for s in structs if "StruggleResult" in s and "got free" in s)
    emit()
    emit(f"## Stuck: {sum(1 for s in structs if s.startswith('Struggle #') or s.startswith('BotStruggle #'))} struggles, {freed} freed")
    metrics["struggles"] = sum(1 for s in structs if s.startswith("Struggle #") or s.startswith("BotStruggle #"))

    # ---- targets ----
    emit()
    emit("## Targets (provisional ranges, see TARGETS in digest.py)")
    met = 0
    judged = 0
    for key, (kind, lo, hi, label) in TARGETS.items():
        if key not in metrics:
            continue
        v = metrics[key]
        ok = (kind == "range" and lo <= v <= hi) or (kind == "max" and v <= hi) or (kind == "min" and v >= lo)
        judged += 1
        met += 1 if ok else 0
        goal = f"{lo}-{hi}" if kind == "range" else (f"<= {hi}" if kind == "max" else f">= {lo}")
        emit(f"- [{'ok ' if ok else 'MISS'}] {label}: {v} (target {goal})")
    emit(f"- {met} of {judged} targets met")
    metrics["targets_met"] = met
    metrics["targets_judged"] = judged

    # ---- compare ----
    if args.prev:
        try:
            prev = json.load(open(args.prev))
        except OSError:
            prev = {}
        emit()
        emit("## Change against the previous match")
        for key in sorted(metrics):
            if key in prev and isinstance(metrics[key], (int, float)):
                emit(f"- {key}: {prev[key]} -> {metrics[key]}")

    text = "\n".join(out) + "\n"
    if args.out:
        open(args.out, "w").write(text)
    else:
        sys.stdout.write(text)
    if args.metrics:
        json.dump(metrics, open(args.metrics, "w"), indent=1)


if __name__ == "__main__":
    main()
