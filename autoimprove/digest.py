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
                other["death"].append(parse_kv(text) | {"_raw": text})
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

    # ---- stuck ----
    structs = other["struggle"]
    freed = sum(1 for s in structs if "StruggleResult" in s and "got free" in s)
    emit()
    emit(f"## Stuck: {sum(1 for s in structs if s.startswith('Struggle #') or s.startswith('BotStruggle #'))} struggles, {freed} freed")
    metrics["struggles"] = sum(1 for s in structs if s.startswith("Struggle #") or s.startswith("BotStruggle #"))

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
