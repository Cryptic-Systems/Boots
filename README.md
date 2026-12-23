# Boots

**A distributed defensive guardian system designed to help every soldier get home safely.**

Each wearer has an independent Boots guardian. Connected guardians share carefully limited welfare and environmental awareness so teammates can recognize when someone needs help. Collective intelligence improves awareness; it never becomes a prerequisite for local protection.

Boots builds its first audio capability on [Psychic](https://github.com/Cryptic-Systems/Psychic), while keeping safety policy, wearer-state estimation, environmental context, and squad awareness as separate modules.

> A guardian that always has your back.

## Core principles

- **Defensive only** — protect, inform, and assist. No targeting, weapon control, armed-platform coordination, use-of-force automation, jamming, or communications disruption.
- **Local first, hybrid intelligence** — each guardian remains independently protective; the squad layer shares authorized, minimized observations.
- **Safety supervisor first** — learned models and network messages cannot override compiled protective limits.
- **Fail safe** — loss of sensors, intelligence, or connectivity must not disable local protective defaults.
- **Privacy by design** — share derived welfare events rather than raw audio, continuous biometrics, or precise location by default.
- **Audio first** — evaluate protective audio processing and environmental awareness with Psychic before expanding to other domains.

## Project maturity

Boots is in its repository-foundation and architecture stage. It is not certified hearing protection, a medical device, or field-ready equipment. All numerical protective limits are placeholders pending qualified review.

## Capability roadmap

1. **Boots Audio** — protective audio processing, sound-event awareness, speech intelligibility, and ambient-cue preservation.
2. **Wearer state** — cautious detection of falls, impacts, fatigue indicators, heat stress indicators, and possible incapacitation.
3. **Environmental context** — modular land, water, and air adapters.
4. **Squad awareness** — authenticated welfare status, assistance alerts, connectivity health, and privacy-preserving shared context.
5. **Bounded protective autonomy** — local protective assistance and pre-authorized human-response escalation.
6. **Assurance and qualification** — independent safety, security, human-factors, environmental, and regulatory review.

## Documentation

| Document | Purpose |
|---|---|
| [SAFETY.md](SAFETY.md) | Non-negotiable project safety rules |
| [ARCHITECTURE.md](ARCHITECTURE.md) | System layers and module boundaries |
| [docs/BOOT_VISION.md](docs/BOOT_VISION.md) | Product vision and capability boundaries |
| [docs/SQUAD.md](docs/SQUAD.md) | Hybrid squad-awareness architecture |
| [docs/AUTONOMY.md](docs/AUTONOMY.md) | Bounded protective autonomy |
| [docs/SAFETY_CASE.md](docs/SAFETY_CASE.md) | Assurance claims and release gates |
| [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md) | Repository structure and engineering workflow |

## Initial engineering milestone

Create a reproducible host build, deterministic safety tests, and a transport-independent squad message model. Hardware integrations and real-world protective claims come only after measured validation.
