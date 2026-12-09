#!/usr/bin/env python3
"""Draw the storm snapshots of a run (the DLL's "screenshot" of a bot that is about to die to the storm).

usage: snap.py <iterN>        reads runs/<iterN>/snapshots/*.json, writes a .png next to each and prints a one-line summary per bot.
Left panel: the whole trail (colour = time) with the circle(s), the bot's goal and its final position. Right panel: a close-up (+-2500u) with the route
the bot was following, the ring of rays (red = something in the way, the name is the nearest few blockers; knee, chest, above-head heights are different
markers) and the ground / roof heights straight below and above.
"""
import glob, json, math, os, sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.patches import Circle

HERE = os.path.dirname(os.path.abspath(__file__))
KINDS = {0: "none", 1: "wander", 2: "storm", 3: "chest", 4: "pickup", 5: "poi", 6: "investigate", 7: "harvest", 8: "hunt", 9: "perch", 10: "skybase"}


def short_name(name):
    """'/Game/.../Athena_POI_Diner_001_x.Athena_POI_Diner_001:PersistentLevel.BrickSimple_AAA_SolidWall12' -> 'Diner_001/BrickSimple_AAA_SolidWall' """
    poi = ""
    if "Athena_POI_" in name:
        poi = name.split("Athena_POI_", 1)[1].split(".")[0].split("_c")[0][:18] + "/"
    return poi + name.split(".")[-1].rstrip("0123456789_")


def draw(path):
    d = json.load(open(path))
    px, py, pz = d["pos"]
    fig, (a, b) = plt.subplots(1, 2, figsize=(16, 8))
    trail = d["trail"]
    if trail:
        xs, ys, ts = [p[1] for p in trail], [p[2] for p in trail], [p[0] for p in trail]
        a.plot(xs, ys, "-", color="0.7", lw=0.8)
        sc = a.scatter(xs, ys, c=ts, cmap="viridis", s=10)
        fig.colorbar(sc, ax=a, label="time (s)", shrink=0.6)
    z = d["zone"]
    a.add_patch(Circle(z["center"][:2], z["radius"], fill=False, color="tab:blue", lw=1.5, label="circle"))
    if z["next_known"]:
        a.add_patch(Circle(z["next_center"][:2], z["next_radius"], fill=False, color="tab:cyan", ls="--", label="next circle"))
    if d["has_target"]:
        a.plot(*d["target"][:2], "g*", ms=14, label="goal (%s)" % KINDS.get(d["target_kind"], d["target_kind"]))
    a.plot(px, py, "rx", ms=12, mew=3, label="bot now")
    a.set_aspect("equal"); a.legend(loc="best", fontsize=8); a.grid(alpha=0.2)
    a.set_title("trail (last %d s) and circle" % (int(trail[-1][0] - trail[0][0]) if len(trail) > 1 else 0))

    R = 2500
    for p in trail:
        if abs(p[1] - px) < R * 1.4 and abs(p[2] - py) < R * 1.4:
            b.plot(p[1], p[2], ".", color="0.6", ms=4)
    if d["nav"]:
        b.plot([n[0] for n in d["nav"]], [n[1] for n in d["nav"]], "-o", color="tab:orange", ms=3, lw=1, label="route it follows")
    marks = ["v", "o", "^"]
    names = []
    for h, k, dist, name in d["rays"]:
        ang = math.radians(k * 360 / 32)
        ex, ey = px + math.cos(ang) * dist, py + math.sin(ang) * dist
        blocked = bool(name)
        b.plot([px, ex], [py, ey], "-", color="red" if blocked else "tab:green", alpha=0.25 if blocked else 0.12, lw=0.8)
        if blocked:
            b.plot(ex, ey, marks[h], color="red", ms=4)
            names.append((dist, name, ex, ey, h))
    seen = set()
    for dist, name, ex, ey, h in sorted(names)[:40]:
        short = short_name(name)
        if short in seen:
            continue
        seen.add(short)
        b.annotate(short[:28], (ex, ey), fontsize=6, color="darkred")
        if len(seen) >= 10:
            break
    if d["has_target"]:
        tx, ty = d["target"][:2]
        L = math.hypot(tx - px, ty - py) or 1
        b.annotate("", xy=(px + (tx - px) / L * R * 0.8, py + (ty - py) / L * R * 0.8), xytext=(px, py), arrowprops=dict(arrowstyle="->", color="green", lw=2))
    cx, cy = z["center"][:2]
    L = math.hypot(cx - px, cy - py) or 1
    b.annotate("", xy=(px + (cx - px) / L * R * 0.6, py + (cy - py) / L * R * 0.6), xytext=(px, py), arrowprops=dict(arrowstyle="->", color="tab:blue", lw=2))
    b.plot(px, py, "rx", ms=12, mew=3)
    b.set_xlim(px - R, px + R); b.set_ylim(py - R, py + R); b.set_aspect("equal"); b.grid(alpha=0.2)
    b.set_title("close-up: bot z=%.0f, ground below %s, roof above %s\nred = blocked ray (v knee, o chest, ^ above head), blue arrow = towards circle centre, green = goal"
                % (pz, d["ground_below"], d["roof_above"]), fontsize=9)
    blocked_n = [sum(1 for r in d["rays"] if r[0] == h and r[3]) for h in range(3)]
    fig.suptitle("bot %d  t=%.0fs  hp=%.0f  state=%s  struggles=%d  stuck_stage=%d  gun=%s  landed %ss ago  |  blocked rays knee/chest/head: %d/%d/%d of 32"
                 % (d["bot"], d["t"], d["hp"], d["state"], d["struggles"], d["stuck_stage"], d["gun"], d["landed_ago"], *blocked_n), fontsize=11)
    fig.tight_layout()
    out = path[:-5] + ".png"
    fig.savefig(out, dpi=80)
    plt.close(fig)
    to_centre = math.hypot(cx - px, cy - py)
    net = math.hypot(trail[-1][1] - trail[0][1], trail[-1][2] - trail[0][2]) if len(trail) > 1 else 0
    pl = sum(math.hypot(trail[i + 1][1] - trail[i][1], trail[i + 1][2] - trail[i][2]) for i in range(len(trail) - 1))
    top = sorted(names)[:3]
    print(f"bot {d['bot']:3d} t={d['t']:6.0f} hp={d['hp']:3.0f} {d['state']:7s} goal={KINDS.get(d['target_kind'])} {to_centre:7.0f}u from centre, trail path {pl:6.0f} net {net:6.0f}, "
          f"blocked rays {blocked_n}, nearest: {', '.join(short_name(n[1]) + '@' + format(n[0], '.0f') for n in top)}  -> {os.path.basename(out)}")


if __name__ == "__main__":
    run = sys.argv[1]
    folder = os.path.join(HERE, "runs", run, "snapshots") if not os.path.isdir(run) else run
    files = sorted(glob.glob(os.path.join(folder, "*.json")))
    if not files:
        sys.exit(f"no snapshots in {folder}")
    for f in files:
        draw(f)
