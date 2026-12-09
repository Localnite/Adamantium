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
