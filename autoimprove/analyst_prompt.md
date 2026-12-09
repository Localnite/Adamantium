You are an expert match analyst for a Fortnite Battle Royale bot simulation (Season 7.30, Unreal Engine 4.22). 99 scripted bots played a
full bots-only match on a dedicated server. Nobody watched it: the log is all there is. Your job is to find where the bots play badly
or unlike a human, and to say precisely where in the code to look. Read-only: do not edit any files.

Files (read them with your tools):
- DIGEST:  {DIGEST}   <- start here: a summary of every telemetry category (earlier digests are in the sibling runs/iterN folders)
- RAW LOG: {LOG}      <- grep -a it for detail. Lines containing "TM " are telemetry: TM react / noreact / miss / miss_end / fight / harvest / move / lowhp / sum.
                          "BotReport: death" lines are kills; "BotBrain #N A -> B" are state changes of bot N; "BotStats" are accuracy tables;
                          "BotChest", "BotLoot", "BotHarvest", "BotStruggle" are older diagnostics. Newer telemetry: "TM death" (what a bot was doing when it died: state,
                          storm, airborne, hp, gun, nearest enemy), "TM storm" (a bot's time inside the storm), "TM land" / "TM sum landing" (air time, first gun
                          after landing), "TM notice" / "TM sum notice" (seconds to notice somebody ahead / behind / above), "TM sum vehicle" (walks to a vehicle,
                          boardings, drive time), "BotStormStuck" (the stuck ladder moved up because a bot in the storm made no progress), "TM snapshot" (a bot about to die to the storm:
                          its JSON + a PNG are in runs/iterN/snapshots/, summary.txt lists them; read the PNGs with your image tool), and "BotPerf" (server frame time with 99 bots).
- SOURCE:  {SRC}/BotBrain.h (the brain: Observe -> Decide -> Apply; the telemetry section starts at "Telemetry for the automatic improvement loop"),
                          bots.h, BotRules.h. Quote the path (it has a space). Grep them read-only to find the function responsible for a behaviour.
- HISTORY: {HISTORY}  (what was already changed and what happened: do not propose the same fix twice)

The digest ends with a TARGETS table ([ok]/[MISS] per metric): start from the MISS lines, worst gap first.
Goals of the project (judge by these): bots should reach the late game (survive) rather than farm kills; they should look and move like a
human (no pacing, spinning, rapid pointless turning, changing goal every second); react to an enemy within about 0.3-0.8 s; shoot at a
human hit rate (roughly 30-40% under 1000 units, 10-20% beyond, not 0% and not aimbot); get armed and healed; use the pickaxe on props
only when swings land; fight with a believable mix of shooting, strafing and building.

Method: 1) Read the digest. 2) For each worst number pick 5-6 concrete cases and follow that bot in the raw log (grep -a "bot=17 " and
"BotBrain #17") to see what it was really doing. 3) Separate symptoms from causes and find the cause in the source (function + line).
4) Tell real behaviour problems from artifacts of the telemetry itself (the PACE detector flags long detours around walls; "Harvest" goal
kind 7 is partly wall-breaking; log caps hide tails). 5) Rank by how much each would hurt a human watching, then by how cheap it is to fix.

{FOCUS}

Reply (max ~700 words, no preamble): A. TOP DEFECTS (at most 5), each: title; evidence (bot ids, times, numbers); cause with file/function/line;
a concrete change (what, which direction, roughly how much); expected effect on the digest numbers. B. THINGS THAT LOOK FINE. C. TELEMETRY GAPS.
Be skeptical: if the numbers are too small or noisy to support a conclusion, say so instead of guessing.
