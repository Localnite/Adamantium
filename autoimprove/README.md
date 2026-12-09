# autoimprove

Automatic improvement loop for the bots: run a bots-only match without a player, digest the log, have an analyst subagent review it, change the source, rebuild, repeat.
See the skill `bot-autoimprove` (~/.claude/skills/bot-autoimprove/SKILL.md) for the procedure. Files:

- `run_match.sh <name> [bots]`  one full match (not time limited; ends with the match, a crash, or 12 minutes without log output) -> `runs/<name>/`
- `next.py <name> [--focus "text"]`  digest + metrics table over all iterations + the filled analyst prompt (`runs/<name>/analyst_prompt.txt`)
- `digest.py`  the log -> markdown digest and metrics.json; `analyst_prompt.md`  the analyst's brief; `LOG.md`  what each iteration changed and found.
- The telemetry itself is the "Telemetry for the automatic improvement loop" section of `Project Reboot 3.0/BotBrain.h` (lines starting `TM `), on only in -BOT_TEST runs.
