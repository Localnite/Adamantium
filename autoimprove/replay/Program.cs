// Fight statistics from Fortnite replays (FortniteReplayReader). usage: dotnet run -c Release -- <files.replay...> [--csv out.csv]
// For every elimination whose victim and killer both have movement samples it takes the 25 s before the kill, finds the stretch where the two were within
// 2500 units, and measures it: how long, how close, how much height was gained or lost, how fast and how twitchy the movement was. The reader cannot read building
// pieces from these replays (old network versions), so "build fights" show up through their footprint: fast vertical movement in a small area.
using System.Globalization;
using FortniteReplayReader;
using FortniteReplayReader.Models;
using Unreal.Core.Models.Enums;

var files = args.Where(a => a.EndsWith(".replay")).ToList();
if (args.Contains("--aim"))
{
    // Aim behaviour of the killer in the last 10 s before an elimination, while the two are within 2500u: how far the facing (pawn yaw, which follows the aim in a fight) is off
    // the bearing to the victim, and how fast the facing turns. Only samples where both positions are known within 0.3 s.
    var err = new List<(double e, double d, bool human)>(); var turn = new List<(double r, bool human)>();
    int fightsUsed = 0;
    foreach (var f in files)
    {
        FortniteReplay r;
        try { r = new ReplayReader(null, ParseMode.Full).ReadReplay(f); } catch { continue; }
        var byId = new Dictionary<string, PlayerData>();
        foreach (var p in r.PlayerData) foreach (var key in new[] { p.EpicId, p.PlayerId, p.BotId }) if (!string.IsNullOrEmpty(key)) byId[key] = p;
        foreach (var e in r.Eliminations)
        {
            if (e.Knocked || e.IsSelfElimination || e.EliminatorInfo == null || e.EliminatedInfo == null) continue;
            if (!byId.TryGetValue(e.EliminatedInfo.Id ?? "", out var vp) || !byId.TryGetValue(e.EliminatorInfo.Id ?? "", out var kp)) continue;
            var vs = (vp.Locations ?? new List<PlayerMovement>()).Where(m => m.ReplicatedMovement != null && m.ReplicatedWorldTimeSeconds > 0).OrderBy(m => m.ReplicatedWorldTimeSeconds).ToList();
            var ks = (kp.Locations ?? new List<PlayerMovement>()).Where(m => m.ReplicatedMovement != null && m.ReplicatedWorldTimeSeconds > 0).OrderBy(m => m.ReplicatedWorldTimeSeconds).ToList();
            if (vs.Count < 10 || ks.Count < 10) continue;
            double end = (double)vs.Last().ReplicatedWorldTimeSeconds;
            bool human = !e.EliminatorInfo.IsBot;
            int used = 0; double prevYaw = double.NaN, prevT = 0;
            foreach (var k in ks.Where(m => m.ReplicatedWorldTimeSeconds >= end - 10 && m.ReplicatedWorldTimeSeconds <= end))
            {
                double t = (double)k.ReplicatedWorldTimeSeconds;
                var v = vs.LastOrDefault(m => m.ReplicatedWorldTimeSeconds <= t);
                if (v == null || t - (double)v.ReplicatedWorldTimeSeconds > 0.3) continue;
                var kl = k.ReplicatedMovement.Value.Location; var vl = v.ReplicatedMovement.Value.Location;
                double dx = vl.X - kl.X, dy = vl.Y - kl.Y, d = Math.Sqrt(dx * dx + dy * dy);
                if (d > 2500 || d < 50) continue;
                double bearing = Math.Atan2(dy, dx) * 180 / Math.PI;
                double yaw = k.ReplicatedMovement.Value.Rotation.Yaw;
                double off = Math.Abs(((yaw - bearing) % 360 + 540) % 360 - 180);
                err.Add((off, d, human)); ++used;
                if (!double.IsNaN(prevYaw) && t - prevT >= 0.05 && t - prevT <= 0.35)
                    turn.Add((Math.Abs(((yaw - prevYaw) % 360 + 540) % 360 - 180) / (t - prevT), human));
                prevYaw = yaw; prevT = t;
            }
            if (used > 5) ++fightsUsed;
        }
    }
    double Q(IEnumerable<double> xs, double p) { var l = xs.OrderBy(x => x).ToList(); return l.Count == 0 ? double.NaN : l[(int)Math.Min(l.Count - 1, p * (l.Count - 1) + 0.5)]; }
    Console.WriteLine($"fights used {fightsUsed}, aim samples {err.Count}, turn samples {turn.Count}");
    foreach (var (name, lo, hi) in new[] { ("under 500u", 0.0, 500.0), ("500-1000u", 500.0, 1000.0), ("1000-2500u", 1000.0, 2500.0), ("all", 0.0, 2500.0) })
    {
        var es = err.Where(x => x.human && x.d >= lo && x.d < hi).Select(x => x.e).ToList();
        Console.WriteLine($"humans, facing error {name,-11}: n={es.Count,5} p25 {Q(es, .25),5:F1} median {Q(es, .5),5:F1} p75 {Q(es, .75),5:F1} p90 {Q(es, .9),5:F1}  within 10 deg {100.0 * es.Count(x => x < 10) / Math.Max(1, es.Count),4:F0}%  within 30 deg {100.0 * es.Count(x => x < 30) / Math.Max(1, es.Count),4:F0}%");
    }
    var ts2 = turn.Where(x => x.human).Select(x => x.r).ToList();
    Console.WriteLine($"humans, turn rate deg/s: n={ts2.Count} median {Q(ts2, .5):F0} p75 {Q(ts2, .75):F0} p90 {Q(ts2, .9):F0} p95 {Q(ts2, .95):F0} p99 {Q(ts2, .99):F0}  share over 180 deg/s {100.0 * ts2.Count(x => x > 180) / Math.Max(1, ts2.Count):F0}%");
    var bs = err.Where(x => !x.human).Select(x => x.e).ToList();
    Console.WriteLine($"(Epic's own bots in these lobbies, facing error: n={bs.Count} median {Q(bs, .5):F1} p90 {Q(bs, .9):F1})");
    return;
}
if (args.Contains("--probe"))
{
    // print the shape of the data the reader gives (to find what aim information there is)
    var rp = new ReplayReader(null, ParseMode.Full).ReadReplay(files[0]);
    void Show(Type t, string ind, int depth)
    {
        if (depth > 2) return;
        foreach (var p in t.GetProperties())
        {
            Console.WriteLine($"{ind}{p.Name}: {p.PropertyType.Name}{(p.PropertyType.IsGenericType ? "<" + string.Join(",", p.PropertyType.GenericTypeArguments.Select(a => a.Name)) + ">" : "")}");
            var pt = p.PropertyType.IsGenericType ? p.PropertyType.GenericTypeArguments.Last() : p.PropertyType;
            if (pt.Namespace != null && (pt.Namespace.StartsWith("FortniteReplayReader") || pt.Namespace.StartsWith("Unreal")) && !pt.IsEnum) Show(pt, ind + "  ", depth + 1);
        }
    }
    Show(rp.PlayerData.First().GetType(), "  ", 0);
    var withLoc = rp.PlayerData.First(p => p.Locations?.Count > 50);
    var m = withLoc.Locations[20];
    Console.WriteLine($"sample: rot={m.ReplicatedMovement?.Rotation} vel={m.ReplicatedMovement?.LinearVelocity} t={m.ReplicatedWorldTimeSeconds}");
    var ts = withLoc.Locations.Select(l => (double)l.ReplicatedWorldTimeSeconds).Where(t => t > 0).ToList();
    var gaps = ts.Zip(ts.Skip(1), (a, b) => b - a).OrderBy(x => x).ToList();
    Console.WriteLine($"samples {ts.Count}, gap median {gaps[gaps.Count / 2]:F3}s p10 {gaps[gaps.Count / 10]:F3} p90 {gaps[gaps.Count * 9 / 10]:F3}");
    return;
}
var csvPath = args.Contains("--csv") ? args[Array.IndexOf(args, "--csv") + 1] : null;
var rows = new List<string>();
rows.Add("replay,victim_human,killer_human,duration,start_dist,min_dist,end_dist,killer_zgain,victim_zgain,killer_vert_travel,victim_vert_travel,killer_speed,victim_speed,killer_reversals_ps,victim_reversals_ps,end_dz,vert_energy_ps,build_like");
var inv = CultureInfo.InvariantCulture;

foreach (var f in files)
{
    FortniteReplay r;
    try { r = new ReplayReader(null, ParseMode.Full).ReadReplay(f); }
    catch (Exception e) { Console.Error.WriteLine($"{Path.GetFileName(f)}: skipped ({e.Message[..Math.Min(60, e.Message.Length)]})"); continue; }

    var byId = new Dictionary<string, PlayerData>();
    foreach (var p in r.PlayerData)
        foreach (var key in new[] { p.EpicId, p.PlayerId, p.BotId, p.PlatformUniqueNetId })
            if (!string.IsNullOrEmpty(key)) byId[key] = p;

    (double t, double x, double y, double z, double vx, double vy, double vz)[] Series(PlayerData p) =>
        (p.Locations ?? new List<PlayerMovement>()).Select(m =>
        {
            var rm = m.ReplicatedMovement; var l = rm?.Location; var v = rm?.LinearVelocity;
            return (t: (double)m.ReplicatedWorldTimeSeconds, x: l?.X ?? double.NaN, y: l?.Y ?? double.NaN, z: l?.Z ?? double.NaN, vx: v?.X ?? 0, vy: v?.Y ?? 0, vz: v?.Z ?? 0);
        }).Where(s => !double.IsNaN(s.x) && s.t > 0).OrderBy(s => s.t).ToArray();

    int used = 0;
    foreach (var e in r.Eliminations)
    {
        if (e.Knocked || e.IsSelfElimination) continue;
        var vid = e.EliminatedInfo?.Id; var kid = e.EliminatorInfo?.Id;
        if (vid == null || kid == null || !byId.TryGetValue(vid, out var vp) || !byId.TryGetValue(kid, out var kp)) continue;
        var vs = Series(vp); var ks = Series(kp);
        if (vs.Length < 10 || ks.Length < 10) continue;
        double end = vs.Last().t;
        // sample both on a 0.5 s grid over the last 25 s
        var grid = new List<(double t, (double x, double y, double z) a, (double x, double y, double z) b)>();
        for (double t = end - 25; t <= end + 0.01; t += 0.5)
        {
            (double x, double y, double z)? At((double t, double x, double y, double z, double vx, double vy, double vz)[] s)
            {
                int i = Array.FindLastIndex(s, q => q.t <= t);
                if (i < 0 || i + 1 >= s.Length) return i >= 0 && t - s[i].t < 1.0 ? (s[i].x, s[i].y, s[i].z) : null;
                double dt = s[i + 1].t - s[i].t; if (dt > 3.0) return null; // a gap in the samples: do not invent a path
                double u = dt > 0 ? (t - s[i].t) / dt : 0;
                return (s[i].x + (s[i + 1].x - s[i].x) * u, s[i].y + (s[i + 1].y - s[i].y) * u, s[i].z + (s[i + 1].z - s[i].z) * u);
            }
            var a = At(vs); var b = At(ks);
            if (a != null && b != null) grid.Add((t, a.Value, b.Value));
        }
        if (grid.Count < 10) continue;
        double D((double x, double y, double z) p, (double x, double y, double z) q) => Math.Sqrt((p.x - q.x) * (p.x - q.x) + (p.y - q.y) * (p.y - q.y));
        // fight = the unbroken stretch ending at the kill where the two stay within 2500u
        int start = grid.Count - 1;
        while (start > 0 && D(grid[start - 1].a, grid[start - 1].b) < 2500) --start;
        var fight = grid.Skip(start).ToList();
        if (fight.Count < 6) continue; // under 3 s: a drive-by, not a fight
        double dur = (fight.Count - 1) * 0.5;
        double minD = fight.Min(g => D(g.a, g.b));
        double zg(IEnumerable<double> zs) { var l = zs.ToList(); return l.Max() - l.First(); }
        double vert(IEnumerable<double> zs) { var l = zs.ToList(); double sum = 0; for (int i = 1; i < l.Count; ++i) sum += Math.Abs(l[i] - l[i - 1]); return sum; }
        double speed(List<(double t, (double x, double y, double z) a, (double x, double y, double z) b)> g, bool victim)
        { double s = 0; for (int i = 1; i < g.Count; ++i) s += D(victim ? g[i].a : g[i].b, victim ? g[i - 1].a : g[i - 1].b); return s / ((g.Count - 1) * 0.5); }
        double reversals(List<(double t, (double x, double y, double z) a, (double x, double y, double z) b)> g, bool victim)
        {
            int n = 0; double prev = double.NaN;
            for (int i = 2; i < g.Count; i += 2) // 1 s steps
            {
                var p0 = victim ? g[i - 2].a : g[i - 2].b; var p1 = victim ? g[i].a : g[i].b;
                if (Math.Sqrt((p1.x - p0.x) * (p1.x - p0.x) + (p1.y - p0.y) * (p1.y - p0.y)) < 100) { prev = double.NaN; continue; }
                double h = Math.Atan2(p1.y - p0.y, p1.x - p0.x) * 180 / Math.PI;
                if (!double.IsNaN(prev) && Math.Abs(((h - prev + 540) % 360) - 180) > 100) ++n;
                prev = h;
            }
            return n / dur;
        }
        double kz = zg(fight.Select(g => g.b.z)), vz = zg(fight.Select(g => g.a.z));
        double kv = vert(fight.Select(g => g.b.z)), vv = vert(fight.Select(g => g.a.z));
        double energy = (kv + vv) / dur;
        bool buildLike = Math.Max(kz, vz) > 500 && (kv + vv) / dur > 120; // somebody climbed 5 m+ during the fight and kept moving vertically
        rows.Add(string.Join(",", new[] { Path.GetFileName(f), (!e.EliminatedInfo.IsBot).ToString(), (!e.EliminatorInfo.IsBot).ToString(),
            dur.ToString("F1", inv), D(fight[0].a, fight[0].b).ToString("F0", inv), minD.ToString("F0", inv), D(fight.Last().a, fight.Last().b).ToString("F0", inv),
            kz.ToString("F0", inv), vz.ToString("F0", inv), kv.ToString("F0", inv), vv.ToString("F0", inv), speed(fight, false).ToString("F0", inv), speed(fight, true).ToString("F0", inv),
            reversals(fight, false).ToString("F2", inv), reversals(fight, true).ToString("F2", inv), (fight.Last().b.z - fight.Last().a.z).ToString("F0", inv), energy.ToString("F0", inv), buildLike ? "1" : "0" }));
        ++used;
    }
    Console.Error.WriteLine($"{Path.GetFileName(f)}: {used} fights");
}
if (csvPath != null) File.WriteAllLines(csvPath, rows);
Console.WriteLine($"{rows.Count - 1} fights written");
