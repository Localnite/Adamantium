# Automatic improvement loop: history

Each iteration: run a full bots-only match (run_match.sh), digest it (digest.py), have the analyst subagent review it (analyst_prompt.md),
change the source, rebuild, install the DLL, run again. Metrics go to runs/<iter>/metrics.json; digest.py --prev shows the change.

## iter1  (baseline with telemetry; match 1217 s, no crash)
Digest highlights: median reaction 0.78 s; gun hits 46% under 500u but 1-4% beyond (mean aim error ~10 deg at every range); 70 of 97 deaths by
pickaxe; only ~13% of bot samples hold a gun (13 chests opened by 99 bots in 20 min: 292 "map says it cannot be walked to", mostly chests +330u
up on an upper floor or bots standing on roofs; 159 "no clear line"); movement flags PACE 205 / JITTER 140 / THRASH 126 (Ground, goal kinds Storm/Harvest/Chest).
Analyst (Haiku): gunless is the root of most symptoms; aim spread too wide at range; the PACE detector may be reading drift on stopped bots.
Changes for iter2: aim (recoil 0.1->0.05/shot, moving x1.3->x1.15, spread falls with sqrt(800/dist) beyond 800u, floor 0.5);
telemetry: loadout/min (gun share, loot in sight, heading to chest), melee swings + gun flag per fight, stop_pct in TM move; digest ignores noreact without a gun.

## iter2  (match 1257 s, no crash)
Aim change worked: hits <1000u 4% -> 16%, <2000u 1% -> 4%; reaction median 0.60 s. Loadout telemetry shows the real problem: with_gun 1 of 84 bots in the
first minute, 2 of 24 at minute 4; 821 set off for a chest, 9 opened; 71 of 97 deaths still pickaxe kills.
Analyst 2 (Haiku), verified in the code: chest arrival radius 250u (near-enough up to 520u) but SearchChest only opens within ChestDist 170u, so 191 of 210
arrivals were refused ("something between"); those refusals also gave shared strikes (3 = a chest closed for every bot, never expiring).
Not changed yet: NavMaxDrop 1000 (needs a nav cache rebuild), floor-loot gates (no data on how many guns lie around: floor_guns_on_map added).
Changes for iter3: chest arrival radius = 0.8*ChestDist (136u); with a clear line a chest opens up to 1.9*ChestDist (323u); shared chest strikes expire after 150 s;
telemetry floor_guns_on_map / floor_heals_on_map in TM sum loadout.

## iter3  (match 1227 s, no crash)
Aim now human-like: hits <500u 33%, <1000u 30%, <2000u 12%, <3500u 12%. Chests opened 9 -> 33 (arrival/opening radius fix worked), still 850 set-offs; the grid said
"unreachable" for 39% of 6834 queries, and any unreachable chest was dropped at once (phase is SafeZones all match, which skipped the "chest below" condition).
Gun share at minute 4 ~9%; floor_guns_on_map only 1-9 (scarce: chests are the only real source). Fights: 106 of 133 started without a gun; movement flags up
(PACE 242, JITTER 134, THRASH 148); pickaxe still 65 of 84 kills.
Analyst 3 (Haiku): reaction outliers are gunless approach time and Retreat running (metric flaw); Retreat re-picks its spot every 3 s and jitters; bots keep trading
at 1-16 hp; chest goal churn after give-ups; the digest hit rate counted melee blows.
Changes for iter4: chests the grid calls unreachable but on the same level within 1500u are walked to directly for up to 20 s; reaction clock only for armed bots
not retreating; Retreat commits to its hiding spot 6 s (was 3) and heals when out of sight at 700u (was 1400u) ; an armed bot below 30 health at >250u breaks off
(unless Bravery >= 1.5); TM lowhp telemetry; digest gun-only hit rate.

## iter4  (match 1317 s, no crash)
Big step: chests opened 33 -> 57, gun share at minute 4 8.8% -> 33%, pickaxe kills 65 -> 43 (good: more bots survive), gun-fight hit rate 23%, reaction (armed bots only) median 0.81 s p90 3.0 s,
players left at 756 s: 11 (iter1 at 726 s: 11). 94% of 215 low-health events have no healing item.
Analyst 4 (Haiku): 18 of 22 "visible enemy, not fighting" episodes are bots wall-breaking with the pickaxe while an armed enemy is in view (the break gate only counts enemies under 600/800u);
"Harvest" goal kind 7 is mostly wall breaking (the PACE/THRASH counts on kind 7 are partly artifacts); door retries at chests unbounded (125); digest bugs (struggle regex, reason order).
User direction (2026-12-08): reaching the late game matters more than kills.
Changes for iter5: an armed enemy in the open within 1500u breaks off a wall-break (bot fights back / equips the gun); chest door retries capped at 3 then the chest is struck off;
digest: BotStruggle regex, breaking checked before governor.

## iter5  (match 1247 s, no crash)  -- fifth full match: the loop is now a skill (.claude/skills/bot-autoimprove)
Armed bots no longer stand cutting a wall while an armed enemy is in view: TM miss 22 -> 1, noreact 49 -> 4, move flags 625 -> 415 (THRASH 167 -> 70), reaction median 0.76 s,
gun share at 4 min 38%, gun-fight hit rate 19%, low-health events 215 -> 176. The digest now counts struggles (158 BotStruggle, 79 freed; the old regex always read 0, so
there is no earlier number to compare with).
Worries (one match each, noisy): players left at 125 s: iter1 40, iter2 41, iter3 47, iter4 52, iter5 33 (early deaths up); chests opened 57 -> 35 and set-offs 1123 -> 423
(the door-retry cap may be striking chests too early); pickaxe kills back to 56 of 97 deaths. Run two matches per change before trusting a difference of this size.
Open ideas: give wall-breaking its own goal kind (PACE/THRASH on 'Harvest' are mostly breaks); heal supply (94% of low-health events have no healing item); nav grid says
"unreachable" for ~39% of queries (NavMaxDrop 1000, small closed components; needs a nav cache rebuild); roof-top chests; early-game survival.

## iter6 (two matches, iter6a 1277 s and iter6b 1137 s, no crash) -- first run of the build with the loot / sight / above-enemy / vehicle changes (commit 2cd5c91) and the new telemetry
New digest sections work on a live log: deaths by cause, TM death context, storm, landing, noticing, vehicles, BotPerf, targets table; run_series.sh + compare.py (noise).
(First attempt at iter6a failed: a Fortnite client was open, the second instance never started, and the stale reboot.log was digested. run_match.sh now fails after 4 min with
"never started" and never copies a log older than the run.)
Against iter5 (single run, so "outside noise" only means both new runs lie outside that one value): players left at 125/245/485 s 33/21/13 -> 47-58 / 37-49 / 24-28 (better, and back in
iter1-4's range, so iter5 was the low outlier); gun share at 4 min 38% -> 22% / 16%; armed-never-fired 4 -> 18 / 31; struggles 158 -> 358 / 484; move flags 415 -> 593 / 630;
storm deaths 14-15% (target 8%), pickaxe deaths 54-67%; notice time ahead 2.1-2.5 s, behind 2.0 s, above 4.6-5.1 s; vehicles: 6 walks, 3 boardings, 2 given up, 52 s driven.
Analyst 5 (Haiku), checked in the code/log: (1) ammo boxes are ~48% of chest goals (654 of ~1100: Tiered_Short_Ammo_3_Parent 464, Tiered_Ammo_Athena 190) and hold ammo only;
(2) TM noreact had no shootable gate (30 of 35 lines had shootable=false), so the "31" was inflated about six times; (3) the notice clock started when the enemy was first looked at
(hidden or not), so the above-time is overstated; (4) an unarmed bot engages at 700u unprovoked, and 87 of 98 deaths had no gun (54 in Engage, half within 60 s of landing).
Not changed (not verified): the analyst's claim that storm-walk goals (target kind 2) cause most struggles and PACE/THRASH (847 of ~1600 blocked events are kind 2); look at the
storm re-pick (bStale) and the route past walls next. Struggles rose partly because more bots live longer: judge per alive-second.
Changes for iter7: ammo boxes are no longer chest goals (they stay in the POI counts); unarmed engage range 700 -> 450u; TM noreact needs 0.8 s of a shootable line; the notice clock starts
when the enemy first becomes visible. Expect: gun share and chests-that-give-guns up, noreact down to single digits, notice times lower and above-time closer to ahead-time, pickaxe deaths and
deaths within 60 s of landing down. Open: storm-walk struggles, storm deaths (15%), a floor-pickup kind histogram (is floor gun supply really 1-10, or misclassified?).

## iter7 (two matches, iter7a 997 s, iter7b 1136 s, no crash) -- iter6's four fixes + the storm work (first half): ammo boxes out of the chest goals, unarmed engage 700 -> 450u, noreact needs a shootable line, notice clock from first sight; storm rule v1 (no progress towards the circle -> ladder up a step), late-drop retry, storm snapshots (reboot_snapshots/ -> snap.py PNGs)
Against iter6 (two matches each, so the verdicts are real): storm deaths 15.3% / 15.3% -> 11.2% / 8.2% (outside noise), storm seconds per bot 6.7 -> 3.8, struggles 421 -> 302, move flags 612 -> 543, targets met 6.5 -> 10 of 17,
noreact 24 -> 4 and notice times ahead / behind / above 2.3 / 2.0 / 4.9 s -> 0.23 / 0.26 / 0.41 s (these two are the metric fixes, not behaviour), first gun after landing 28 -> 16.5 s.
Not better: survival marks slightly lower but inside the noise (players left at 125/245/485 s 48/35/20 against 52/43/26), gun share at 4 min still 14-17%, 87 of 98 die without a gun, pickaxe deaths 55-65%.
Chests opened fell 36 -> 20 because ammo boxes no longer count (they were about half of the "opened" number): the number of gun chests opened is unknown; add a TM line per opened container kind.
Storm snapshots (14 of them) show the storm deaths are bots physically wedged: 31 of 32 rays blocked within ~50u at all heights in the Diner roof pockets (BrickSimple_AAA_SolidWall, Factory_QuarterWall_Curved, IND_Rusty_Catwalk_Stair), hedge walls in the Bunker maze, a shop counter
(Commerce_Counter01), a tunnel (Factory_Wall / PowerTransformer, bot died in Retreat with no trail), and some slow winding walks over terrain (path 55000, net 11000: not stuck, just far away).
Bug found from the log: "BotStormStuck ... ladder to stage 2" repeated for the same bots and never reached stage 3 (the put-down): the stage was worked out from StuckStage, which MaybeUnstick zeroes whenever the bot moves 700u. Fixed after iter7: the storm rule has its own StormStage (0 drop-off escape,
1 put down nearby, 2+ put down 2500-6000u away in the direction of the circle, TraceBlocked from 3000 above, standing room checked, only when no human is within 6000u).
Changes for iter8: StormStage as above. Expect: storm deaths down again (target 8% or less), BotStormStuck lines showing "is put down ... closer to the circle", fewer snapshots in the Diner.
Open: the nearby put-down in the Diner lands on more Diner; gun supply (is it the chests, the drops, or the bots?); an opened-container-kind TM line; vehicle seating.

## iter8 (two matches, 1207 s and 1227 s, no crash) -- iter7 + StormStage (the storm rule's own persistent stage, long put-down towards the circle)
Storm deaths 15.3 / 15.3 (iter6) -> 11.2 / 8.2 (iter7) -> 8.2 / 6.2 (iter8): the target of 8% is met in both matches, the iter7 -> iter8 step is inside the noise but the trend is steady. The long put-down fires
("is put down 6000u away ... closer to the circle", 16 times); BotUnstick events 6 -> 16. Gun share at 4 min 15% -> 29% (outside noise; ammo boxes out of the chest goals is the likeliest cause), first gun after landing 16.5 -> 21 s.
Survival marks, struggles, move flags: inside the noise. Open: iter8b had 48 refused late drops (iter8a 0, iter7 2-3): ~10 bots tried 5 times each; check whether they ended up on the spawn island; the retry gives up after 5.

## Fight work (planned after iter8; evidence from the user's own replays, autoimprove/replay/)
Replays (25 of 57 parse: the reader cannot decode the 2018-mid-2019 ones; ReplayStats reads positions and eliminations, not building pieces): 63 fights with usable positions of both players (55 human vs human).
Real fights: ~12 s, closest approach ~230u (p90 1100u), the killer gains ~2 m of height in the median fight and 6.5 m at p90, 22% of fights carry a build-fight footprint (5 m+ climb with continuous vertical movement).
Bots (iter7/8, 541 fights): median 8 s, with a gun the closest approach is 568u, median 4 shots and 1 hit, 74% of fights place no piece, 3% place 5+; and avg_mats was 2 at 90 s and 60-145 later (bots rarely had wood to build with).
Causes found in the code: gun-fight preferred range min(1500, HeldRange*0.5) = 15 m for most guns; build rules fire every 2.5-9 s (wall) and 6-12 s (ramp plan), wood gates 20-40, enemy must be > 350u; farming only below 150 wood and only when nothing else is on the list;
"ready to hunt" after 360 s regardless of wood.
iter9 changes: preferred range min(1000, HeldRange*0.4), *0.75 with 60+ wood (sniper 1500, shotgun 500 as before); build-fight rhythm in MaybeBuild (enemy visible 120-1100u, a piece every 0.8-1.8 s: wall / ramp / ramp+walls, a wall right after being hit, up to 30 pieces a fight, same height cap);
farm up to 300 wood (was 150) and "ready" needs 200 wood (or 600 s on the ground); TM fight logs mats= at the start. Digest: build-fight section (builds any/5+, closest approach, mats) and targets (5+ pieces >= 15%, closest <= 450u, fight length 9-20 s, 60% of fights start with 40+ mats).

## iter9 (two matches, 1127 s and 1227 s, no crash) -- fight changes: build-fight rhythm, preferred range min(1000, HeldRange*0.4) / *0.75 with wood, farm to 300, "ready" needs 200 wood
Against iter8 (2 matches each): closest approach in gun fights 597 -> 570-590u, fights with 5+ pieces 5% -> 6-8.5%, fight length 8.2 s unchanged, median materials at the start of a fight 6-12: the headline fight numbers barely moved.
Split by what the bot had (318 fights): gun and 60+ wood (71 fights): rhythm works, 3.5 pieces on average, 30% with 5+, 7% with 10+, closest approach 457u; gun and under 20 wood (67 fights, 42% of armed fights): 0 pieces, 606u;
no gun (160 fights = half of all fights): 159u closest (a melee brawl), 0-1 pieces. Only 22% of fights have both a gun and wood. Fights start late-ish (median 215 s after the bus) but with a median of 8 wood.
Other: pickaxe deaths 62 -> 52% (better), survival at 485 s 18.5 -> 21 (outside noise), gun share 29 -> 32%, chests opened 23 -> 31; struggles 274 -> 388 (worse), storm deaths 7% -> 14.4% (both matches): the storm deaths are now mostly late circles
(t > 1000 s, 10 damage/s, bots at 1-26 hp or even 100 hp dying within seconds) of bots that survive longer, not trapped bots: judge by BotStormStuck lines and snapshots, not by the percentage alone.
iter10 changes: farm first (an armed bot under 120 wood with a prop within 1500u, 40+ s after landing, swings before heading for the next chest); preferred range *0.55 (was *0.75) with 60+ wood.
Expect: median wood at fight start up, share of armed fights with 40+ wood up, 5+ piece fights up (target 15%), closest approach down (target 450u). Watch: struggles (farming means more props to break), pickaxe deaths.

## iter10 (two matches, 1238 s and 1237 s, no crash) -- farm first (armed bot under 120 wood, prop within 1500u, 40+ s after landing) + preferred range *0.55 with wood
Against iter9: armed fights starting with under 20 wood 67 -> 35 (farm-first works for armed bots), fights starting with 40+ wood 33% -> 37% (outside noise, small), low-health events 224 -> 188, move flags 584 -> 523, storm deaths 14.4% -> 11.8%.
Within noise: 5+ piece fights 7.3% -> 7.4%, closest approach in gun fights 580 -> 560u, fight length 8.2 -> 8.8 s, struggles 388 -> 416, pickaxe deaths 52 -> 58%. Survival at 125/245 s slightly lower (54 -> 47, 39 -> 35), at 485 s equal or better.
Split (285 fights): gun and 60+ wood 62 fights, 3.1 pieces on average, 32% with 5+; gun and under 20 wood 35; NO GUN 167 fights (59% of all fights): closest approach 148u, 0.3 pieces. The build-fight rhythm only reaches the 22% of fights where the bot has both a gun and wood;
the biggest share of fights is still an unarmed pickaxe brawl.
Conclusion: tuning ranges and cadences has reached what it can do; the structural levers left are (1) fewer gunless fights (an unarmed bot should avoid or hide from armed enemies, and get armed first), (2) letting the build rhythm run with a pickaxe too when there is wood (the 26 fights of iter9 with
wood and no gun placed 1.1 pieces on average), (3) a way to look at the fights: only a human watching can say whether they feel better; the numbers can only say they got closer and more build-heavy.

## iter11 plan -- fewer gunless fights (the user's #1 after iter10)
Baseline: 59-71% of fights start without a gun (iter10a 70.6%: 101 of 143), 87 of 98 bots die without a gun. Cause in the code: ShouldFlee refused a pickaxe-vs-gun fight only until the bot had been shot (HurtAt > 12 s), and being shot is how most of these start;
unarmed-vs-unarmed engaged at 450u. Changes: an unarmed bot flees (Retreat: run, build cover) from an enemy holding a gun at any range over 250u, shot or not; unarmed vs unarmed engages only within 300u (was 450). New digest metric/target fight_gunless_pct (<= 35%).
Expect: gunless fights down (target 35%), pickaxe deaths down, survival at 125/245 s up, chests opened / gun share up (bots keep looting instead of brawling). Watch: bots shot while fleeing (low-health events), Retreat-state oddities (pacing), struggles.

## iter11 (two matches, 1247 s and 1257 s, no crash) -- fewer gunless fights: an unarmed bot flees an armed enemy at any range over 250u (shot or not); unarmed vs unarmed engages only within 300u
Against iter10: the best survival so far. Players left at 125/245/485/725/965 s 47/35/23/12/4 -> 58/42/32/17/6 (all but the last outside noise; iter4's 52/39/24/11 was the old best). Fights starting without a gun 59% -> 39% (167 of 285 -> 146 of 372), armed fights 118 -> 226,
deaths within 60 s of landing 48% -> 40%, pickaxe deaths 58% -> 47%, chests opened 23 -> 33, gun share at 4 min 27% -> 34%, fights that placed any piece 30% -> 38%, median wood at fight start 10 -> 25: all in the right direction.
Worse: odd-movement flags 523 -> 735 and struggles 416 -> 601 (both outside noise), bot code per frame 1.6 -> 2.7 ms (fine), gun-fight hit rate 20 -> 17%, noreact 16 -> 24, fall deaths 0.5 -> 3.6%. Storm deaths 14.4% (late circles, see iter9).
The flag increase is Ground / target kind 7 (Harvest: farming and wall-breaking): PACE 75 -> 138, THRASH 77 -> 122; Retreat jitter 37 -> ~45. More bots survive and farm (iter10's farm-first), and kind 7 flags are partly wall-breaking (known artifact), but THRASH with goal_flips 4 in 8 s
suggests the harvest goal flips between props: give farming a committed target (stay on one prop until it is gone or 10 s pass) and a goal kind of its own for wall-breaking. Not done yet.
Fights per se: closest approach in gun fights still ~560u (target 450), 5+ piece fights 8% (target 15%), median fight 8.2 s. Fall deaths: check the Retreat state running off ledges.

## iter12 plan -- the farming goal's churn (movement flags 523 -> 735 in iter11, almost all Ground / target kind 7)
Looked at the flags: THRASH on kind 7 fires 5-9 times in 8 s, e.g. bot 88 stood still at z 10061 (a high landing) with an enemy 1700u away and a farm goal that flipped. Kind 7 is shared by farming, wall-breaking (StartBreak) and own-piece smashing (BeginBreak), so the three are mixed in the metric.
Not verified why the goals flip (an unreachable prop being re-picked, or something else replacing the goal). Changes: a prop picked and then replaced while it still stood is left alone for 25 s (Brain.FarmCooldown, pruned where props are picked); telemetry TM sum farm: picks / switched_while_standing / props_finished / timed_out (digest metric farm_switched_pct).
Expect: move flags back towards 520, farm_switched_pct readable (and low once the cooldown works). If it is not the farming goal after all, the numbers will say so (finished vs switched vs timed out).

## iter12 (two matches, 1217 s and 1237 s, no crash) -- farming goal: a prop replaced while it still stood is left alone for 25 s; TM sum farm telemetry
Against iter11: odd-movement flags 735 -> 634 (PACE 326 -> 284, THRASH 218 -> 186, JITTER 191 -> 165; all outside noise), struggles 601 -> 418, bot code per frame 2.65 -> 2.1 ms, noreact 24 -> 18, storm deaths 14.4% -> 8.3% (7.2 / 9.3).
Within noise or worse: survival at 125 s 58 -> 53.5 (outside noise), 245 s equal, 485 s 32 -> 27, fights starting without a gun 39.5% -> 47.3% (outside noise, worse: possibly the match-to-match spread seen before, 59% -> 39% was the iter11 step), gun share 34 -> 29%.
Farm telemetry (first reading): 4678 and 3993 farm "picks" per match (a pick is every time the branch chooses a prop, not a distinct prop), only 7-9% were replaced while the prop still stood, 264-308 props were FINISHED and 778-972 TIMED OUT (the 40 s limit, or 250 wood reached).
So about three of four farm goals end by the clock, not by the prop breaking: bots walk to props and do not get them. Wood is what makes fights; this is the next lever: log how far from the prop a timed-out goal ended (unreachable vs slow vs interrupted), shorten the timeout, prefer props the nav grid can reach.

## iter13 plan -- farming efficiency (wood at fight time is what the build fights lack)
iter12: 264-308 props finished vs 778-972 farm goals ended on the clock per match. Changes: farm search radius 6000 -> 3500u; a farm goal that has not got the bot within swinging distance of its prop after 6 s + (distance / 400 u/s) is given up (the prop goes on SkipHarvest);
telemetry TM farm_end (40 lines: reached?, never got there?, distance at pick and at the end, seconds, wood gained) and TM sum farm never_got_there / reached_no_gain / gains / wood_gained (digest: farm_never_got_there_pct, farm_wood_gained).
Expect: farm_wood_gained up, never-got-there share readable, median wood at fight start and fights with 40+ materials up (target 60%), more pieces per fight. Watch: struggles and move flags (more pick changes), survival (farming exposes bots).

## iter13 (two matches, 1177 s and 1237 s, no crash) -- farming: search radius 3500u, a goal that never gets within swinging distance is dropped after 6 s + distance/400
Against iter12: wood at fight start unchanged (median 13 -> 9, fights with 40+ materials 34% -> 33%), 5+ piece fights 7.4% -> 4.4%, farm picks equal. Not helped, and the telemetry says why: only 15-23 farm goals a match "never got there" (unreachable props are NOT the problem);
the problem is goals that REACH the prop and gain no wood: 393 and 1186 of ~600 / ~1500 ended goals (206 / 294 gained wood, 4200 / 5200 wood in total, about 15-20 per prop). The 40 farm_end lines logged are all early and 71 of 80 gained wood, so the failures are later in the match and hidden by the log cap.
Possible causes (unverified): wood spent on building during the goal (the gain was end minus start; iter14 uses the peak), props that give no wood, swings that stop landing (TM harvest says 0-1 props with 6+ swings and none landing, so swings mostly land).
Also worse in iter13: storm deaths 8.3% -> 15.4% (noise? iter11 14.4, iter12 8.3), pickaxe deaths 46 -> 51%, struggles 418 -> 479, survival at 725 s 13 -> 10.5; better: survival at 125 s 53.5 -> 56.5, move flags 634 -> 587 (inside noise).
iter14 (one match): telemetry only: gain = peak wood minus start, a tally of goals by prop type (TM sum farm_props), 40 more farm_end lines for goals that gained nothing, with the prop name.

## iter14 (one match, 1227 s) -- farm telemetry only; found a bug of mine from iter9
iter14a: 3058 farm picks, 274 goals gained wood (4809 in total), 758 reached the prop and gained none, 785 "timed out", 17 never got there. The extra farm_end lines (goals that gained nothing, with the prop name) show the cause: bots holding 251-254 wood pick a prop and the goal is over in 0 s
(bot 44 at t=331: nine different props picked within 1.2 s, wood_now=251). In iter9 I raised the pick threshold to 300 wood but the goal still ended at 250: for 250-299 wood every decision picked a prop and finished the goal at once.
That inflates picks, "timed out" and "reached, no gain", churns the goal (THRASH/PACE on target kind 7 in the movement detector) and burns decisions. Fix: one constant FarmWoodTarget = 300 for both; chests (containers) removed from the farming list (Tiered_Chest_6_Parent was in it).
By prop type (reached it): trees gain wood about as often as they do not (Pine 19/23) but those counts include the 250-299 instants; walls/floors/fences (BrickSimple_AAA_SolidWall 8/55, SM_Fence_Picket 4/39, floors 6/29, DestroyedHouse 7/32, LCD_Shrub 12/63) rarely give wood: re-read after the fix.
Expect (iter15 series): picks down by ~3-4x, "timed out" and "no gain" mostly gone, kind 7 THRASH/PACE down, move flags down, wood at fight start up a little (bots reach 300 sooner without the instant loop).

## iter15 (two matches, 1317 s and 1137 s, no crash) -- FarmWoodTarget: one threshold (300) for picking and ending a farm goal; chests out of the farming list
Against iter13 (the same farming code with the 250/300 mismatch): farm goals that reached the prop and gained no wood 393 / 1186 -> 9 / 5, goals that ran out the 40 s clock 403 / 1215 -> 25 / 33, picks 4031 -> 3281, wood gained by farming 4700 -> 5189 (+10%, inside noise),
THRASH 162 -> 143 (outside noise), struggles 479 -> 405 (outside noise), low-health events 214 -> 195, gun share at 4 min 27% -> 32%. By prop type (that reached it): trees, shrubs, archways, crates, fences, farm walls: all gain wood now (0-3 "none" of 14-23 each); the earlier "walls and fences never give wood" was the 250-299 instants.
Not moved: wood at fight start (median 9 -> 14, inside noise), fights with 40+ materials 33% -> 35%, 5+ piece fights 3.9% (target 15%), closest approach in gun fights 565u, storm deaths 15.9% (iter11 14.4, iter12 8.3, iter13 15.4: bimodal, look at what the bots were doing), survival at 125 s 56.5 -> 50.5 (outside noise, worse), at 965 s 3.5 -> 6.
Why wood is still scarce: only ~280-320 farm goals a match finish (about 17 wood each, 5000-5600 wood in all, ~55 per bot), while ~3300 picks happen: about nine in ten picks never end through the farming code: something else replaces the goal first (a fight, the storm, a chest, a sound).
Next: log what replaces a farm goal (state/goal kind it changes to, seconds since the pick, whether it had reached the prop) to see which interrupter eats the farming time; and think about whether bots should simply be given more farming time (a farming phase after the first gun, before the next chest) rather than hoping the gaps between other goals are enough.

## Open items looked at while iter16a ran (read-only, iter11-iter15 logs)
- Hit rate: not a defect. By range (iter15a): under 500u 34.5% (19/55), under 1000u 25.8%, 1000-2000u 11.0%, past 2000u 0/43: this is the human-like curve the goals ask for; the overall "fight_hit_pct" (15-17%) is diluted by far shots. The digest now reports hit rate by range (gun_hit_lt500/1000/2000_pct, targets 22-40% under 1000u and 8-20% for 1000-2000u).
- Never-fired (noreact): 42 lines in iter15, from three bots (22, 29, 63) at 1400-3300u, most of them holding a short-range weapon: legitimate fire discipline, not a defect. The counter now needs the enemy inside the effective range (shotgun 900u, anything else 1800u) for 0.8 s.
- Storm deaths: 4 to 17 per match across iter11-iter15 (mean ~11 of 98), no link to the other metrics: the "8% vs 15%" swings are match noise. Most happen 600-1000 s in with hp_before 1-2 (bots that spent ~100 s in the storm). The snapshots of the late ones (iter15: bots 40, 82, 9, 67, 71, 48) show 29-32 of 32 rays blocked at ~42u by PBWA_W1_Solid_C (player-built wood walls),
  e.g. bot 67 at the circle edge cutting through a row of consecutively numbered wall pieces (2147435820-22) with 54 struggles: the build-fight rhythm leaves dense wall lines that trap bots in the late game. PBWA pieces are breakable (213 of 214 BotBlocker lines), so the breaking is too slow for a 10 damage/s storm. Not changed yet.

## iter16 (one match, 1237 s) -- telemetry: what takes a farm goal away (TM sum farm_cuts)
Of ~1030 farm goals taken away (the other ~270 ended through the farming code: 246 gained wood, 22 timed out): 452 by a STORM goal (kind 2) after 1.0 s on average, 333 by a wall-break after 0.3 s, 111 by Investigate (a sound) after 3.7 s, 69 with no goal, 21 by Engage, 12 by Retreat.
The storm ones are a ping-pong at the edge of the safe zone: Decide sets a Storm goal whenever the bot is within StormMargin() of the circle's edge and clears it once the bot is back inside; the farm branch then picks the NEAREST prop, which can lie in that band; the bot walks out to it, is called back, picks it again, about once a second.
That is much of the PACE / THRASH on goal kinds 2 and 7. Fix (iter17): the farm branch only considers props inside the safe region (the current circle, or the next one once the bot is due to rotate), with the same StormMargin() the storm logic uses.
Also in this build: the noreact counter needs the enemy inside effective range (shotgun 900u, else 1800u); the digest reports hit rate by range (iter15a: under 500u 34.5%, under 1000u 25.8%, 1000-2000u 11%, all inside the targets).
Expect (iter17 series vs iter15): farm picks and cuts down, kind 2/7 PACE and THRASH down, more props finished (more wood), wood at fight start up, noreact lower (metric change, do not compare across).

## iter17a crashed after 806 s (kept as runs/crash17a) -- a latent race in the world scan, not the iter17 change
CRASHLOG: access violation in ReadBitfield, called from BotBrain::StepWorldScan (BotBrain.h:4018, Actor->IsActorBeingDestroyed()), breadcrumb Tick:begin. StepWorldScan fills gWorldQueue with every building actor at the start of a scan and then visits 1500 a tick: an actor destroyed and freed in between is a dangling pointer.
It had survived about fifteen matches (the window is small), so it is rare but real. Fix: the queue entry goes through IsLiveBuilding (memory probe plus __try, the same guard the prop and door lists already use) before anything is read from it. iter17 is rerun with this build.

## iter17 (rerun, two matches, 1117 s and 1107 s, no crash) -- farm only inside the safe region (no storm-edge ping-pong) + world-scan crash guard + noreact range + hit rate by range
Against iter15: farm goals taken by a Storm goal 452 (iter16) -> 25-35, farm picks 3281 -> 2032, wood gained by farming 5189 -> 6146, median wood at the start of a fight 14 -> 33, fights starting with 40+ wood 35% -> 48%, fights with 5+ pieces 3.9% -> 10.2%,
fights with any piece 37% -> 44%, THRASH 143 -> 109, JITTER 160 -> 130 (all outside noise): the build rhythm finally has wood to work with. Hit rate by range: under 500u 34-46%, under 1000u 22-31%, 1000-2000u 9-10% (on target).
Worse: gun share at 4 min 32% -> 28%, low-health events 195 -> 216, players left at 965 s 6 -> 3 (outside noise); pickaxe deaths and gunless fights inside noise but up (48 -> 54%, 42 -> 49%).
What takes farm goals now: wall-breaks 212-225 (0.5-1 s: clearing the way to the prop, legitimate), Investigate a sound 117-127 after ~5 s (60% of them had already reached the prop and were swinging), no goal 57-83.
iter18 (the user's item 2, a farming phase, in its narrow form): a bot farming with under 150 wood ignores sounds more than 1500u away until the prop is done.

## iter18 (two matches, 1246 s and 1207 s, no crash) -- a farming bot under 150 wood ignored sounds over 1500u away -- REVERTED
Sound cuts of farm goals fell (~120 -> 64 / 101), but nothing it was for moved outside the noise (wood at fight start 33 -> 25 with the two matches at 47 and 3, 5+ piece fights 10.2 -> 10.9%), while gun share at 4 min 28 -> 23%, THRASH 109 -> 144 and move flags 491 -> 570
got worse outside the noise; wall-break cuts of farm goals rose ~220 -> ~380 (bots that keep farming keep cutting their way to props). Survival marks were slightly better but inside the noise. Reverted; the installed DLL is the iter17 state again (storm-edge fix, crash guard, metric fixes).
Lesson: after the storm-edge fix the farm goal is no longer the bottleneck it was; the remaining cuts (wall-breaks to reach a prop, sounds) are mostly reasonable behaviour. Wood at fight start ~33 and 48% of fights with 40+ wood is where iter17 left it.

## Aim work (user, 2026-12-09: "more accurate to player behaviour, not aimbot; pull from replays"; this round is self-governed)
Replays (autoimprove/replay, --aim): 83 fights, killer's facing (pawn yaw, which follows the aim in a fight) against the bearing to the victim in the last 10 s within 2500u, samples ~0.1 s:
real players: facing error median 15.0 / 14.8 / 9.1 deg (under 500u / 500-1000u / 1000-2500u), p75 29 / 26 / 29, p90 54 / 52 / 80, within 30 deg 76 / 79 / 76%; turn rate median 10 deg/s, p75 40, p90 110, p95 180, p99 332.
Caveat: the camera sits over the right shoulder, so a pawn's yaw can differ from the true aim by a few degrees; the player data is a little wider than true aim error.
iter19a (one match, telemetry only: TM sum aimtrack measures the same thing for the bots): facing error median 11.3 / 4.8 / 4.3 (p90 77 / 38 / 90), within 30 deg 74 / 88 / 83%; turn median 22, p90 138, p99 484. Hit rate under 500u 32.6%, under 1000u 19.6%, 1000-2000u 5.7%.
So the bots stare at the enemy at mid and long range (4-5 deg against 9-15) and keep turning all the time (median 22 deg/s against 10): the aim offset (BotRules::AimError) was re-rolled every 0.45-0.9 s and the facing chased it.
iter20 changes: the aim offset is held 0.8-1.6 s; MaybeScanGlance: in a lull of a fight (nothing fired for 0.6 s, not hit for 1.5 s, enemy 500u+ away and visible) a bot glances 25-70 deg to one side for 0.3-0.7 s every 2.5-6 s, through the existing peek (which also widens what it notices).
Expect: facing error at mid/far up towards 9-15 deg, turn median down towards 10-15, hit rates about the same (the glances happen only between bursts).

## Big finding (while iter20 ran): bots-only matches had NO floor loot -- every iteration so far was measured on a starved map
Deaths in iter17a/b + iter19a (294): 172 in Engage (150 of them without a gun), 74 in Retreat (60 without a gun, 63 with the enemy in view), 48 on the Ground; only 6 died with heal items unused. 70% of deaths were unarmed bots.
Why so few guns: the bots' container scan always found 2461 Tiered_Athena_FloorLoot (and 73 _Warmup) spots still standing, and the log never has "Spawning floor loot". The world setup that spawns floor loot (and sets the vending machines, ammo box / llama rates,
bus skin) lived inside AFortGameModeAthena::Athena_HandleStartingNewPlayerHook and ran only when the first REAL player joined; bots do not go through that hook. So in the -BOT_TEST runs the map had chests only (25-35 opened a match) and the floor
held 1-15 guns at any time. In a real match with the user in it, floor loot spawns: gun supply, gunless fights and pickaxe deaths in the loop were artefacts of the test setup.
Fix (built, installed after iter20): the block moved unchanged into AFortGameModeAthena::SetupWorldOnce (same once-per-listen guard), called from the player hook as before and from BotBrain RefreshShared (after 3 s), whichever comes first.
Every loot / fight / survival number will shift: the first series with it (iter21) is a NEW BASELINE; do not compare loot or fight metrics across it. Watch BotPerf (thousands more pickups for the 0.5 s pickup scan) and for hangs during the spawn (HANGLOG / breadcrumbs FloorLoot:*).

## iter20 (two matches, 1247 s each, no crash) -- aim offset held 0.8-1.6 s + scan glances in fight lulls
Against iter19a (one match): facing error 500-1000u median 4.8 -> 6.35 deg, p90 38 -> 61, within 30 deg 88 -> 78% (players: 15, 52, 79%: the spread now matches, the median is still tight); far median 4.3 -> 4.45 (players 9.1).
Turn rate got LESS human: median 22 -> 25.5 (players 10, but their median is pulled down by whole-degree yaw quantization in the replays), p90 138 -> 196, p99 484 -> 546 (players 110 / 330): the glances snapped at the body-turn rate.
Reaction median 0.71 -> 0.94 s (outside noise, worse): a glance could come before the first shot. Survival 125/245/485 s 48/36/23 -> 59/49.5/32.5 (outside noise against a single run; iter17 was 49.5/38.5/27); move flags 484 -> 635 (worse); hit rate 1000-2000u 5.7 -> 8.6%.
iter21 = floor loot (SetupWorldOnce, see above) + two glance fixes: a glance turns at the hand's aim speed (TurnRate*1.3) with easing instead of the body-turn snap, and only after the bot has fired in this fight. NEW BASELINE for loot/fight/survival numbers.

## iter21 (two matches, 1237 s and 1278 s, no crash) -- NEW BASELINE: floor loot spawns in bots-only matches (first pass: 147 warmup + 637 island spots, 34 ms) + glance fixes
Against iter20: gun share at 4 min 25% -> 60%, fights without a gun 41% -> 33%, pickaxe deaths 52% -> 41% (gun deaths now the largest cause), closest approach in gun fights 557 -> 493u, reaction median 0.94 -> 0.81 s (the glance-before-first-shot fix), move flags 635 -> 526,
bot code per frame 2.4 -> 1.3 ms (floor_guns_on_map ~330). Survival 59/49.5/32.5 -> 53/39/24 at 125/245/485 s: armed bots kill each other faster. A real lobby keeps ~70% of players three minutes after the bus (the governor's own comment); here it is ~40% at 245 s: early-game pacing is the next intelligence item.
Aim (glance turn now eased): turn p90 196 -> 157, p99 546 -> 513 (players 110 / 330), facing mid median 5.35 (players 15; part of that gap is the shoulder camera offset in the replay data), within 30 deg 71 / 78 / ~80% (players 76 / 79 / 76: matched).
Still open on floor loot: only 637 of ~3100 island spots spawn in the first pass; the rest belong to sublevels that stream in later (also in a real match). iter22 adds SpawnLateFloorLoot every 15 s for the first 5 minutes.

## iter22 (two matches, 1227 s and 1247 s, no crash) -- late floor-loot pass (SpawnLateFloorLoot: 436 first-pass spots, then 1555 + 463 more as town sublevels streamed in; ~1160 floor guns on the map)
Against iter21 (first pass only): fights without a gun 33% -> 24%, pickaxe deaths 41% -> 29%, gun share at 4 min 60% -> 66%, hit rate under 1000u 20.5% -> 24.3% (now inside its target), closest approach in gun fights 493 -> 476u, survival at 485 s 24 -> 27.5 (all outside noise).
Costs: bot code per frame 1.3 -> 2.7 ms (more pickups to scan; fine), move flags 526 -> 598, reaction 0.81 -> 0.85 s. Deaths within 60 s of landing unchanged (44 -> 42.5): the landing cull is now mostly gun fights at crowded POIs (Diner 8-13 bots, City 10-12).
iter23: "gun first": an unarmed bot with a visible gun nearer than the enemy (and within 1000u), enemy beyond 250u, takes the gun instead of engaging with the pickaxe (the Ground-state engage check ran before the loot logic).

## iter23 (two matches, 1247 s and 1157 s, no crash) -- gun first (an unarmed bot takes a visible gun nearer than the enemy instead of charging with the pickaxe)
Against iter22: gun share at 4 min 66% -> 73%, pickaxe deaths 29% -> 21.6%, deaths while retreating 30 -> 20 (outside noise); unarmed deaths in Engage 38 -> 34, 5+ piece fights 9.3 -> 11.7%, survival at 485 s 27.5 -> 30 (inside noise).
Worse (outside noise): reaction median 0.85 -> 0.94 s (likely the armed-reaction clock catching bots that have just picked up a gun and are still equipping it: not verified), closest approach in gun fights 476 -> 527u. Kept.
iter24: weaving retreat (heading swings +-35 deg every 0.35-0.8 s and a jump every 0.7-1.4 s while hit in the last 2.5 s with the shooter in view); digest metrics deaths_in_retreat, deaths_unarmed_engage.

## iter24 (two matches, 1317 s and 1227 s, no crash) -- weaving retreat -- REVERTED
Deaths while retreating 20 (iter23) -> 27.5 (outside noise, back at iter22's 30), pickaxe deaths 21.5 -> 32% (noisy: 38 / 26), closest approach 527 -> 557u; better: reaction 0.94 -> 0.82 s, survival at 965 s 3 -> 6, storm deaths 14.4 -> 11.9%. No sign the weave saves retreating bots (zig-zagging
probably keeps them in the line of fire longer). Reverted.
iter25: landing cap: at most 8 bots per POI (the capacity formula never bound for the big towns: Diner / City drew 8-13). (A first iter25 start was stopped: the weave revert script had failed its final check and the weave was still in that build; fixed and restarted.)

## iter25 (two matches, 1318 s and 1147 s, no crash) -- landing cap 8 per POI (iter23 as baseline: iter24's weave was reverted)
The cap binds (Lab / Junkyard / Diner at 8, Motel 6). Deaths within 60 s of landing 42 -> 40.5, survival marks, pickaxe deaths, unarmed deaths in Engage: all inside noise. Outside noise: reaction 0.94 -> 0.78 s (better), storm deaths 14.4 -> 13.0%, deaths in retreat 20 -> 25.5 and
closest approach 527 -> 561u (worse; iter23's 20 retreat deaths look like the low outlier: iter22 had 30, iter24 27.5). Neutral: kept (one line, plausible spread).
Found while it ran: half of all fights end at exactly 8.0-8.5 s (iter24: 249 of 515). Cause: the governor's "let the other one go" rule in DecideEngage (not hurt for 12 s, fight older than 8 s, governor < 0.2, which it is for most of a match) dropped bot-vs-bot
fights that were still under way. iter26: that rule only drops a stalled fight (no shot for 6 s, enemy out of sight for 1.5 s).

## iter26 (two matches, 1097 s and 1217 s, no crash) -- the governor only drops a STALLED bot-vs-bot fight (no shot for 6 s, enemy out of sight 1.5 s)
Against iter25: fight length median 8.4 -> 10.4 s (target 9-20 met; fights ending at 8.0-8.5 s 50% -> 23%), closest approach in gun fights 561 -> 489u, move flags 583 -> 492, struggles 502 -> 335, low-health events 200 -> 182, deaths in a re-entered fight 14 -> 7.5,
unarmed deaths in Engage 35.5 -> 31, survival at 485 s 26.5 -> 30 (all outside noise). Worse: deaths while retreating 25.5 -> 32, pickaxe deaths 23 -> 31%, hit rate under 1000u 25.3 -> 20% (longer fights, more awkward shots). Kept: fights now run their course.
iter27: memory of the fight it ran from (Brain.RetreatedFrom / RetreatedAt, set when ShouldFlee sends it to Retreat): for 45 s, while under 60 health, that enemy is not re-engaged (within 15 m the bot keeps retreating, at 3 m it fights); new digest metric deaths_reentered_fight.

## iter27 (two matches, 1248 s and 1267 s, no crash) -- memory of the fight it ran from (no rematch for 45 s while under 60 health) -- REVERTED
Deaths in a fight re-entered within 30 s of a retreat 7.5 -> 19 (outside noise, the opposite of the aim): keeping the bot in Retreat runs it into DecideRetreat's "nowhere left to run: turn and fight" (7 s in Retreat, enemy within 900u) and BotMemory fired only 6-20 times a match.
Reaction 0.82 -> 1.14 s and unarmed deaths in Engage 31 -> 39.5 worse (outside noise); deaths while retreating 32 -> 22.5 and low-health events 182 -> 170 better. The two matches were far apart (players left at 245 s: 26 and 57), so this is noisy, but nothing it aimed at improved. Reverted.
iter28: retreat walls: retreating under fire (hit in the last 2 s, shooter in view, 250u+ away) puts a wall toward the shooter every 1.0-1.8 s from 10 wood (MaybeBuild, before its 20-wood gate).

## iter28 (two matches, 1107 s and 1198 s, no crash) -- retreat walls (a wall toward the shooter every 1.0-1.8 s while retreating under fire, from 10 wood)
Against iter26 (iter27 reverted): survival at 125 / 245 s 50 / 38 -> 63 / 47.5 (outside noise), 485 / 725 s 30 / 12.5 -> 35 / 16.5 (inside), pickaxe deaths 31 -> 23%; deaths while retreating 32 -> 28.5 (inside noise).
Worse (outside noise): struggles 335 -> 579, move flags 492 -> 683, deaths in a re-entered fight 7.5 -> 17, low-health events 182 -> 211 (more bots survive hurt). The walls fence bots in.
iter29: the same with a wall every 2.0-3.0 s and at most three per retreat.

## iter29 (two matches, 1217 s and 1097 s, no crash) -- retreat walls toned down (every 2-3 s, at most three per retreat)
Against iter26: survival at 125 / 245 / 485 s 50 / 38 / 30 -> 64 / 49.5 / 36 (outside noise; iter28 63 / 47.5 / 35, so the gain holds), pickaxe deaths 31 -> 24%. Still worse: struggles 335 -> 546, move flags 492 -> 651 (iter28 683), deaths in a re-entered fight 7.5 -> 13.5, reaction 0.82 -> 0.94 s,
closest approach 489 -> 558u. Deaths while retreating did NOT fall (32 -> 33.5): the survival gain is likely the walls blocking attackers in general, not the retreating bot being saved. Kept (survival is a project goal; the movement cost is down from iter28 and close to iter23-25's 580).
iter30: shot spread x0.9 under 800u (hit rate under 1000u ~20% since iter26, target 22-40%).

## iter30 (two matches, 1127 s and 1178 s, no crash) -- shot spread x0.9 under 800u
Against iter29: hit rate under 1000u 20.9 -> 24.2% (inside its 22-40% target again), fight length 10.05 -> 10.55 s, move flags 651 -> 626, deaths while retreating 33.5 -> 30.5, storm deaths 21.7 -> 16.5% (outside noise, better);
under 500u 48.9 -> 42.2% (the shot mix moved), survival at 125 / 245 s 64 / 49.5 -> 58.5 / 47 (outside noise, worse, but still far above iter26's 50 / 38). Kept.

## User feedback 2026-12-10 (after playing the iter30 build): "they're getting better at jumping you", but (1) they get stuck and do not jump or break a prop in their way, (2) movement still a little jittery; wants a preview environment before deploying
Checked in the user's match log (runs/user1210): fight movement (strafing, stepping out of the line of fire) steered with SteerDir directly and never looked at obstacles; only MoveToward (walking to a point) hops and breaks. And IsBreakableBlocker refused anything with
more than 450 health: every 600-health wall, shop window, big tree and the dump truck read "breakable=false" (53 BrickSimple walls, 41 ruins, 39 factory walls, 29 shop windows in that match).
Changes (built, NOT yet measured and NOT installed: the user's client was open, and the user wants to preview first):
- CombatObstacle after the fight steering: something low or hoppable ahead -> jump it (with the hop impulse); a wall -> strafe the other way at once.
- IsBreakableBlocker: current health up to 650 (was 450) counts as breakable for map pieces.
- Walking (not fighting, not unsticking): the applied run direction turns at most 360 deg/s towards the asked one (about-turns over 150 deg still instant); the decisions used to set it outright six times a second.
- Watch mode (-reboot.Bots.Watch=true, gBotWatch): bots do not see, hunt or hear human players.
Tools: autoimprove/watch.sh (hand-started Prod-mode match with the candidate DLL from Build/, watch mode, the backend's Proton build; the backend routes Play to it) and autoimprove/deploy.sh (install). run_match.sh now uses the backend's Proton build too.
- Live map viewer (user, 2026-12-10: "make watch.sh actually visualize the bots so my client doesn't need to connect"): the DLL streams every pawn 8x a second with -reboot.Bots.Stream=true (WatchNote / WatchFrame / WatchEvent in BotBrain.h:
  shots in FireShot, pieces in StepBuildQueue, deaths in RecordPawnReport); autoimprove/viewer (serve.py + index.html) draws it on the 7.30 minimap; watch.sh runs a bots-only match with the candidate DLL plus the viewer.
  Tested live once (12:51, 99 bots, ~1000 frames: bots on the spawn island, skydiving, landing at the right towns, breaking/farming rings, the first circle) and stopped cleanly; the recording is runs/watch-20261210-125537.
- Dropped the same day (user: "it works but too laggy for me to review"): the web viewer (2D map and 3D island) and the DLL stream behind it (-reboot.Bots.Stream, reboot_watch.jsonl, the height-map trace) are removed. watch.sh is the
  play-it-yourself preview again (Prod-mode match with the candidate DLL, bots ignore you). The minimap fit (u = 0.003980*Y + 612.3, v = 640.0 - 0.003980*X on 1024 px) and the extraction path (Athena/HUD/MiniMap/MiniMapAthena[_snow] via
  AssetServer GET + modresearch/tools/tex_extract.py) are noted here in case a viewer is wanted again.
- Harvestable check (user, 2026-12-10: "make it so bots actually check if a prop is harvestable rather than just pickaxing it blindly"): new helpers PickaxeCanDamage (not bIsInvulnerable, bCanBeDamaged) and GivesMaterials (also bAllowResourceDrop and a resource
  type) read the game's own flags (BotBoolField: offset + bitfield mask looked up once). The farming list keeps only props that give materials (the world scan logs how many wooden props it left out); IsBreakableBlocker, BeginBreak (box exit,
  roof rim, roof over a chest, skybase support) and the "wall between it and its enemy" break refuse pieces the pickaxe cannot damage (the bot goes round instead; BeginBreak logs "leaves X alone"). MaxResourcesToSpawn is NOT used as a gate (not verified
  that 0 means "gives nothing"). Built, not yet run in a match.

## User feedback 2026-12-10 (after playing): build fights scarier ("def got better on the fear factor") but build MORE; bots ignored the user's missed shots out of the circle; storm deaths from boxing in
The user pasted a 2018 (S3-S7) player-behaviour reference (archetypes, range bands, ramp-rush/1x1/box-heal habits, piece cadence). Changes (build38, all unmeasured):
- Materials: bots build in stone, then metal, when wood is under 10 (PieceClassFor; classes PBWA_S1_/PBWA_M1_ found or loaded once and logged "BotBuild: piece class ..."); every build gate uses Obs.BuildMats = wood+stone+metal
  (farming still targets wood). Edits keep the piece's material (EditShapeOf); no stone window exists in 7.30, so the window play skips stone walls.
- More building: ramp rush out to 3500u (was 2200), every 4-8 s (6-12), from 30 mats (40), PushOdds x1.0 (x0.8); crank from 30 mats; build-fight rhythm out to 1800u (1100), from 20 mats (30),
  a piece every 0.6-1.3 s (0.8-1.8), odds 0.55+ (0.45+), 40 pieces a fight (30); wall+ramp under fire from 30; random fight wall gate 0.12 (0.05); box-to-heal under 70 hp+shield from 60 mats (55 / 80).
- Near misses: a real player's shot is a line (NoteHumanShot from the ammo drop / LastFiredTime, view yaw+pitch); a bot it passes within 220u + 3% of range of is "shot at" (ShotAtAt):
  NoteAttacker-style threat (looked at first), provoked (bProvoked, re-think of an ignore "shot at it"), the hit reaction turns it to the shot's origin, under-fire building, KeepFight.
  Log: "BotAware ... was shot at by a real player". Only humans' shots (bot-vs-bot misses are not modelled).
- Storm vs fight: Engage dropped any fight 1500u+ outside the circle with the enemy past 800u. Now a bot trading shots (hurt or shot at in the last 4 s, enemy visible inside 4500u) keeps fighting while
  health+shield > 15 s of the current storm tick + 30.
- Box exit: WalledInByOwn (4 grid traces at knee height, all blocked within 420u, at least one by its own piece) at/in the storm sets BoxedAt even without a deliberate box. The exit is now
  TryExitDoor (edit its own foot-level wall towards the circle/enemy into a door, OpenDoor, walk 450u through; "BotExit ... edits a door") -> in the storm TryExitStairs (open sky above: a ramp
  in its own tile towards the circle; "BotExit ... builds stairs") -> pickaxe break as before. Edited doors do not count as closed box sides.
- iter31 (DLL build38, port 7777, the user's client open): mixed; the first world scan saw a part-loaded map (6800-8000 building actors, ~2300 props vs ~10000) and the list was not refreshed for 240 s.
  Fix: rescan in 30 s while fewer than 15000 props are known. Measured gains: move flags/JITTER/PACE down, fall deaths 4.7 -> 2.1%, storm stuck escalations 42 -> 30, door exits 2-6 a match.
  Losses: survival at 125/245/485 s, deaths within 60 s of landing 36 -> 47, pickaxe deaths 23 -> 36%, wood farmed halved, fight-start mats 55 -> 24.
- -PORT=<n> added to the DLL (log.h RebootGamePort; World::Listen; log reboot_<port>.log); run_match.sh PORT (default 7787).
- iter32 crashed twice (234 s, 835 s): NOT the bot code. The test server signs in as host@projectreboot.dev like the backend's real servers; a real server started meanwhile, the backend dropped
  the test server's session ("Login Expired or Logged In Elsewhere", ForceLogout -> return to main menu), the frontend maps streamed in mid-match and AFortTeamMemberPedestal crashed in BeginPlay
  (game log FortniteGame_2.log 23:13:15-24). run_match.sh now takes HOST_EMAIL/HOST_PASSWORD; only with an own account does it ignore real servers. (The LoadObject in MaterialPieceClass was
  removed too, on a wrong first guess; FindObject found all 16 classes anyway.)
- iter33 (build42 = everything on, port 7787, nothing else running): early-game losses confirmed (deaths <60 s of landing 36 -> 55, pickaxe deaths 23 -> 40%, wood farmed halved, left at 725 s 15.5 -> 7);
  gains confirmed (move flags 626 -> 478, storm deaths 16.5 -> 11.3%, hit rates up, react 0.89 -> 0.74 s, 19 door exits). Added -BOT_OFF=<bits> (BotOffMask) and run_match EXTRA_ARGS for A/B in one build.
- iter34off7 (stuck/jitter round off: smoother, CombatObstacle, breakable 650): pickaxe deaths back to 26%, <60 s deaths 43, survival at 125/245 s back to iter30; storm deaths 18.6% and move flags 572
  (its gains gone). Wood farmed still low (4668) -> that part is elsewhere (build tuning / harvestable check). Next: iter35off2 (CombatObstacle alone off).
- iter35off2 (CombatObstacle alone off, everything else on): survival back to iter30 at every checkpoint (55.5/47/33.5/14.5 left at 125/245/485/725 s), <60 s deaths 41.5, wood farmed 5615 (iter30 7072,
  iter33 3769), fight-start mats 46.5, chests 27.5, jitter 139 (iter30 173), react 0.82 s, hits at 10-20 m 13.4% (6.2), fights with 5+ pieces 19.6% (19.5), 18 door exits, stone/metal used.
  Storm deaths 19.5% (iter30 16.5, inside noise): the iter33 "gain" (11%) was mostly fewer bots alive late. VERDICT: CombatObstacle retired (returns at once); build43 == iter35off2.
  Still open: wood farmed and fight-start mats a little under iter30 (outside noise): candidates the build-more tuning (BOT_OFF=8) or the harvestable check (16).
- iter36off24 (BOT_OFF=24: build-more tuning and harvestable check off): no better, and one of its matches started on a part-loaded map (562 props at the first scan).
  Table of first-scan props against outcomes: the map-load timing moved results more than any code change (562 props -> 67 early deaths; ~10k -> 32-46). run_match.sh BUS_DELAY 15 -> 60
  (the map is fully loaded ~40 s after the bots appear), so iter33-36 verdicts are confounded; fresh baseline below.
- iter37 FAIR comparison, both with BUS_DELAY 60 on the same day: iter37base = iter30 DLL (e31f4d8cfdd3, port 7777, it predates -PORT), iter37cand = build43 (5f4c57bf3ad1, port 7787).
  A first iter37canda died silently at 475 s (no crash report, no error; the desktop logged window/screen-capture errors at the same second): kept in runs/x-iter37canda-died, rerun.
  Better outside noise: fall deaths 2.05 -> 0.5%, fights with 5+ pieces 9.5 -> 16.2%, aim close/far, react median 1.0 -> 0.95 s, left at 965 s 4.5 -> 7.5, harvest_fail 2 -> 0.
  Better inside noise: storm deaths 19.1 -> 15.0%, storm s/bot 8.2 -> 5.4, wood farmed 4546 -> 5038, fights with any build 34 -> 50%, targets met 14.5 -> 16.5. Door exits 12-14 a match, stone pieces used.
  Worse outside noise: JITTER 139 -> 155, THRASH 141 -> 176, noreact 12.5 -> 19.5, react p90 2.4 -> 2.7 s, fight-start mats 63.5 -> 24 (they spend what they have: expected from build-more).
  Survival at 125-485 s equal within noise. VERDICT: keep build43 (the iter33-35 early-game "losses" were mostly the map-load timing).
  Also found: late_drop_failures 0 -> 40. Bots still on the bus when it ends share a landing target and TeleportTo refuses an occupied spot; after 5 refusals 7 bots stayed on the spawn island.
  (More bots left on the bus, 15/32 vs ~10, is bus-route luck: same jump code.) Fix (build44, untested): PlaceBotInSky spreads the spot and falls back to K2_SetActorLocation, as the bus jump did.
  Next: movement thrash/jitter and noreact.

## User feedback 2026-12-11 (watched a bot): "movement is definitely weird... reduce their sudden turns and unsmooth movement, and they do kinda crap out on obstacles sometimes"
- Turning: outside aimed fire the facing stepped at a flat 600 deg/s (0 -> 600 in one tick, dead stop), snapped outright in the air (bots hop ~4x a minute), and the run direction turned at a flat
  360 deg/s. Now SmoothTurn (critically damped, SmoothDamp-style, no overshoot): walking facing 0.16 s / max 380 deg/s (30 deg in ~0.35 s peaking at 137 deg/s; 90 in ~0.4 s; about-turn ~0.6 s),
  fight turns with nothing in the sights 0.11 s / 480, run direction 0.13 s / 420 (about-turns 150+ still at once: the velocity ramp makes that a stop and run back). Aimed turns unchanged.
  -BOT_OFF=1 now switches all of that back. New telemetry: TM sum walkturn (turn rate between 0.25 s samples, outside fights, moving) -> walk_turn_p90/p99/sharp_per_min (over 300 deg/s).
- Chests on another floor: arrival is measured flat, so a bot on a roof over a chest "arrived", failed to open through the roof, re-picked it and stood there (iter37: ~104 such failures a match,
  bots frozen 6 s+ with STILL STUCK). Now SearchChest: chest underneath behind a breakable roof/floor -> BeginBreak it ("BotChest ... breaks through", at most 2 tries per chest); otherwise the
  bot crosses that chest off (VisitedChests) as well as the global strike.
- Late drop: PlaceBotInSky (bots.h) shared with the bus jump (spread spots + no-collision fallback): 0 late-drop failures in iter38 (iter37cand 40).
- iter38 (build e5384a352fa6) vs iter38off1 (same build, -BOT_OFF=1), 2 matches each: sharp walking turns 14.6 -> 6.7 a minute, walk turn p99 524 -> 421 (p90 180 -> 196: turns are spread out),
  deaths within 60 s of landing 45 -> 39.5, left at 125/245 s 52.5/40 -> 58/42.5, storm deaths 16 -> 11.8%, storm s/bot 9.0 -> 6.1, fall deaths 4.7 -> 1.6% (all outside 2-match noise);
  worse: JITTER 140 -> 162, chests opened 34 -> 25.5, gun hits <1000u 25.6 -> 21.3%, miss episodes 19 -> 29. Chest "cannot open through something" ~104 -> ~25 a match (both).
  STILL STUCK 90-135 a match (iter37cand 130-138): of 228 in iter38, 26 frozen, 54 small moves, 148 moved 150-450u (circling; struggles mostly on the storm goal, kind 2: 404).
- Found in a frozen case: the "stuck" pickaxe break started in the same second as a 960u-clear escape plan and won (bot 60 pickaxed a wall trim for 6 s). Fix (build after e5384a, untested):
  no stuck-break while a measured escape plan is being followed. Next: the circling-on-the-storm-goal struggles.

## User bug report 2026-12-11 (after playing build 581479): random pickaxing, railings/boxes, circling, fight ignored, rifts, floor loot, traps
Their match log (reboot.log 10:30-10:51) explained most of it:
- "ignored me suddenly": bot 73 was in Engage, enemy behind walls (visible=0, facing it 3 deg off, 303u); ShouldBreakOut fired at 1.5 s and MaybeBreakOut SetState(Ground) + BeginBreak: the fight was dropped
  to pickaxe its own wall. Fix: in a live fight (enemy seen < 10 s or shot at/hurt < 8 s) outside the storm no break-out for 12 s. Sight already sees 150 deg either side at full strength (0.55 behind): not touched.
- random pickaxing: my floor-over-chest break (iter38) smashed anything between a bot and a chest 500-1200u below (car crusher, conveyor, awning); now only a roof/floor under its feet with the chest < 520u down.
  Stuck-breaks also hit Tiered_Chest actors: chests/ammo boxes/llamas are no longer breakable blockers.
- circling/railings/box: StartStuckLook/StepStuckLook: 2 failed escape plans within 900u/45 s (or "no way out on foot") -> stop, sweep left/right and look up 0.9-1.6 s, then roll pickaxe (25-35%) /
  stairs (35%, only with 30+ mats) / harvest-then-stairs (40-65%). iter39: ~10 looks a match, all three choices seen.
- rifts: Decide treats a 700u+ climb since the last decision off the ground as thrown into the sky -> Skydive state (ground trace, glider, landing target). Launch pads: climb noted (1800 u/s), skydive when it starts
  to come down; not when the ground is < 2200u below (a bouncer hop). Untested: bots-only matches have no rifts.
- sweaty spec: protected (walled) retake climbs for skill > 55 / aggression > 0.6; shotgun follow-up: a hit leaving the enemy < 100 hp+shield swaps to the best non-shotgun non-sniper gun for 1.6 s (BotFollowUp).
- floor loot: ammo, materials and traps are pickup goals (reach 700 / 900-1600 / 1400u; materials weighted by how few it has; ammo is cosmetic: bots refill magazines themselves); 0.25 s stop instead of 1.5 s;
  small loot only breaks off another goal within 350u (first version: THRASH 120 -> 196 on the farm goal). iter40 (before the 350u rule): wood farmed 3782 -> 5560, fight-start mats 16.5 -> 44, fights 171 -> 243.
- traps: the game's FortDecoTool.ServerSpawnDeco cannot be used (its server code needs the tool owner's player controller, a bot's pawn has none: all refused). PlaceTrap spawns the trap actor like PlaceBuilding
  (GetBlueprintClass of the item, or the WallTrap/FloorTrap sub-item of the context trap; TrapData + AttachedTo set; team; item removed). Roles: damage (spikes, inside its own wall facing the enemy / floor when cornered),
  campfire (hurt, nobody around, stays 5 s), turret (floor, enemy near and falling back/engaged), launch pad (storm far from circle; escape when < 55 hp+shield with an enemy < 1400u), bouncer (enemy 300u+ above; escape).
  iter42: 8 traps placed in 2 matches (6 wall spikes, 1 turret, 2 campfires); no pad or bouncer in the loot; trap damage not verified in any log.
- iter41b died silently at 13:08:33 (no crash report), like iter37canda at 23:01; iter41a is the only valid iter41 match. Possibly the user closing Wine/Fortnite (shared prefix): unconfirmed.

## User bug report 2026-12-11 (after playing build 5397bb): focus, awareness (a bot "hid in stairs I built that I could easily spot it in"), hearing (missed shots), sight and other senses; window-then-shotgun trick only at close range
Context from the user: damaged player pieces have see-through parts and are often peekable even at full strength. Haiku analyst on their match (reboot.log 14:13-14:33): main verified finding = 13 storm deaths, each after "BotUnstick ... boxed in for 40s in the storm".
- hide: while HideUntil the bot only came out for an enemy within 900u. Now: enemy in view 0.7 s / aiming at it 0.3 s / hit within 1.2 s -> fights on and no hiding for 8 s ("BotHide #N is seen in its hiding place"). BotCover spots tested with CoverHolds
  (eye AND shoulder camera, head and body); player-built stairs and pieces under 70% health are not cover. At a cover spot with the enemy in view it stops waiting there.
- focus: the target it already aims at has cost x0.4 (was 0.6).
- sight: SightWeight - a ray through a player-built piece counts 0.45 (stairs) / 0.2 (others) + up to 0.45 with damage; when the shoulder camera cannot see the target, the eyes and a view from 110u above it count too (3000u).
  REAL PLAYERS ONLY (bot targets: the old yes/no rays). iter43 applied it to bots and the aim target too: 224 -> 1070 fights a match, median 0 s, 91% without a shot; iter44b (humans + aim target) still flipped
  Engage<->Ground every tick for seconds (bot 7 behind a PBWA wall at 800u); iter45 (humans only): 232 / 226 fights, median 10 s, back to normal.
- hearing: a human's shot that passes within 380u + 5% of range (was 220u + 3%) is "shot at"; one within 900u + 10% makes it alert 8 s and look that way (AttnYaw/AttnUntil, applied in Apply as the facing outside fights);
  a human's gunfire within 3200u: alert 8 s (bAlert widens and speeds noticing), stops 0.6 s, looks that way, goes to look with p >= 0.75; sounds closer than 150u count (was 400u). Sounds carry bHuman (AddSoundNow);
  only humans' gunfire triggers it (bots' own shooting did not need to set the map on edge).
- window then shotgun edit: only within 800u (was 1300u with a shotgun in hand, 2500u otherwise).
- storm unstick: put down after ~22 s (Pace 0.22) when the circle is under 25000u radius, 40 s otherwise.
- not acted on from the analyst: navmesh vs grid ratio (74% grid), bot-side fall damage on top of the engine's 0, a 3.3 s bus-drop frame gap, #-1 bot ids on some chest lines (cosmetic), per-reason counts of exactly 12 (log caps).
- Untested (bots-only matches have no human): the see-through weights, the hide-in-stairs fix, hearing a human's shots.

## 2026-12-13 user report: bots do not climb their own stairs; lag spike when bots are created (even one)
- Stairs, three causes (iter46/47): (1) the ramp turn fix is measured once per session from the first ramp; a ray hitting something else gave 0/180/-90
  instead of 90 and every wooden ramp of that session was rotated (iter45b: 1 of 60 runs climbed). Rays now count only the piece itself, unsure -> 90 and
  measure again. (2) HasBuildSupport never looked into the neighbouring tile, so the second ramp was "floating"; ground inside the storey (slope) also
  counts now. (3) no lateral steering: bots walked past beside the ramp; now they steer to the centre line, go back once, else "missed the ramp".
  Ramp end lines now carry "last refusal: ...". iter47: 27 of 55 runs gained height (iter45b 1 of 60); 10 ended "missed the ramp", still open.
- Lag: per-bot spawn work was all in one frame (~5 s for 99); now Bots.SpawnBudgetMs=12 (one+ bot a frame, 99 take ~25 s; prod countdown waits).
  Nav cache read moved to a thread (only 116 ms when the file is in the OS cache), periodic 250 MB save on the game thread now only after 50k new nodes.
  Still there: navmesh setup 2.9 s + an engine stall of ~2.4 s after it (Bots.NavMesh=false avoids it, default unchanged), a ~5 s stall right at match
  start (not in bot code per "BotHitch"), ~125 ms engine hiccups (present before). "BotHitch" lines log any such stall.
- Unverified: whether spreading the spawns brings back "one name for every bot" on connected clients (old comment); SpawnBudgetMs=0 restores all at once.
  Neither test ran to the end of a match; the NavMesh ini key was added after the last one.
- 2026-12-13: user confirmed on a client that spread spawns give every bot the same name (server-side names were distinct). SpawnBudgetMs now defaults to 0.
- 2026-12-13: from the video references (autoimprove/video/): bots keep a box closed (replace shot walls/roof), roof boxes more often, and some take cover after a kill; -BOT_OFF=32 switches all three off. Built and installed, not tested in a match (the user tests).
- 2026-12-13: finish chopping (sounds and far loot no longer break it off, half-chopped props are resumed, wood target 500), ramp push common with the shotgun out (-BOT_OFF=64 restores), materials always drop from eliminated bots and the log shows how many. Built and installed, not tested in a match.
- 2026-12-13: landing by named place (BotRules::Places, from the game's map image) with Tilted 18-28 of 99, popular towns ~7 each, rest ~2; the old 8-per-sublevel cap is gone and the town anchors are corrected (they pointed at the wrong towns). Built and installed, not tested in a match.
- 2026-12-13: bots finish the building they are in and mostly leave a taken one to whoever is there (about one in four joins), spread their landings over buildings, see and shoot a shoulder that shows past cover, and look at up to 8 enemies (-BOT_OFF=128 restores). Built and installed, not tested in a match.
- 2026-12-13: lobby pace curve 560 -> 290 s (from the videos; the old one stopped bots hunting from mid-match), armed bots hunt when well behind it, and a glance or height no longer gives all-round sight; weaker view behind (10 m behind noticed in 1.7 s, was 0.8). -BOT_OFF=256 restores. Built and installed, not tested in a match.
- 2026-12-13: rocket launchers against builds and tower bases (game's projectile, our blast damage; -BOT_OFF=512), airborne targets led and shot at, no ramping up at gliders, right-side peeks that vary (-BOT_OFF=1024), fighting range and pushing from the whole loadout (-BOT_OFF=2048). Built and installed, not tested in a match; the rocket spawn is new engine calls.
- 2026-12-13: movement (video/MOVEMENT.md 1-4): crouch only at the chest/pickup/prop, short stops at pickups (none for ammo/materials), travel hops, pickaxe out on quiet runs; -BOT_OFF=4096 restores. Built and installed, not tested in a match.
- 2026-12-13 (from the user's 18:28 match): jump when held up and over low obstacles with a direct push, leave a box through a wall (not the roof), no boxing or repairs when it is time to move (-BOT_OFF=8192). Built and installed, not tested. Open: BotUnstick can put a bot where it falls out of the world.
- 2026-12-13: unarmed bots reach for guns within 25 m, do not chop in the first 90 s and leave other unarmed players alone; a route may end beside its goal (all 4 ground-level 'cannot be walked to' cases in the saved map were stray goal nodes; -BOT_OFF=16384). Upstairs chests still cut off: stairs not connected in the nav map. Built and installed, not tested in a match.
- 2026-12-13: focus (no flicker in pickaxe duels or storm fights, stays on its target, no glances away from a player), steadier item walking, storm: cut through built walls and teleport only onto solid ground, unarmed bots search farther for chests (-BOT_OFF=32768). Built and installed, not tested.
