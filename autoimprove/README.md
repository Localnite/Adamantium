# autoimprove

Automatic improvement loop for the bots: run a bots-only match without a player, digest the log, have an analyst subagent review it, change the source, rebuild, repeat.
See the skill `bot-autoimprove` (~/.claude/skills/bot-autoimprove/SKILL.md) for the procedure. Files:

- `run_match.sh <name> [bots]`  one full match (not time limited; ends with the match, a crash, or 12 minutes without log output) -> `runs/<name>/`
- `next.py <name> [--focus "text"]`  digest + metrics table over all iterations + the filled analyst prompt (`runs/<name>/analyst_prompt.txt`)
- `digest.py`  the log -> markdown digest and metrics.json; `analyst_prompt.md`  the analyst's brief; `LOG.md`  what each iteration changed and found.
- The telemetry itself is the "Telemetry for the automatic improvement loop" section of `Project Reboot 3.0/BotBrain.h` (lines starting `TM `), on only in -BOT_TEST runs.

## Trying a build before deploying it
- `watch.sh [candidate.dll]` starts a match server with the candidate DLL (default `Build/`) the way the backend runs real matches; press Play in your client and the backend
  sends you there. The bots ignore you (watch mode, `-reboot.Bots.Watch=true`; `WATCH=false` to fight them). `deploy.sh` installs the DLL once you like it.
- (A browser map / 3D viewer fed by a stream from the DLL was tried on 2026-12-10 and dropped: too laggy to review with. It is in the git history of this folder's LOG.md only.)
