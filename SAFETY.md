# Safety Rules

These rules come before features. A change that weakens one needs explicit owner
approval and a written reason.

1. **Defensive scope only.** Boots protects, informs, and assists. No targeting,
   weapon control, or coordination of armed platforms. Any use-of-force decision
   belongs to a human.
2. **Hard limits are compiled in.** Protective limits (output ceiling, exposure
   limits, and similar) live in `src/safety/` as build-time constants. No runtime
   setting, preset file, model, or peer message can exceed them.
3. **Fail safe.** If Boots crashes, lags, or receives invalid input, the system
   drops to its conservative local protective default. Protection never depends
   on the intelligence or squad network working.
4. **Safety supervisor has the last word.** Every parameter change passes through
   the supervisor, which validates range, NaN/infinity, and rate of change before
   it reaches an engine.
5. **No remote effector control.** Squad networking is limited to authenticated,
   authorized, minimized welfare and awareness messages. It cannot remotely
   control another guardian's effectors or change its protective settings.
6. **Verified dependencies.** Psychic and every other dependency is pinned to an
   immutable revision and updated only after review. Prefer verified signed tags
   where available.
7. **Safety tests gate every change.** CI must run limit tests, input validation,
   and long-run stability tests as the implementation matures. Every loophole
   found gets a permanent regression test.
8. **Owner review for safety code.** `src/safety/` is covered by CODEOWNERS.
9. **Numbers need expert sign-off.** Any limit value must be set from recognized
   hearing-protection or human-factors standards and reviewed by someone qualified
   before field use. Values in this repo are placeholders until then.
10. **Separate trust from Resonate.** Boots and the civilian player may share
    Psychic source but never share a running instance, settings, or release
    pipeline.
11. **No communications interference.** Boots does not jam, spoof, or disrupt
    Wi-Fi, drone links, navigation, emergency services, or other radio systems.

## Before sharing this project publicly

Software for military use may be subject to export-control or handling rules that
vary by country. Get advice before sharing code or demos outside the team.
