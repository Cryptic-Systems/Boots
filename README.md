# Boots

**A squad-oriented defensive guardian system whose job is to help every soldier get home safely.**

Boots continuously senses each soldier and their environment, maintains shared situational awareness across the team, and adapts protective systems in real time. It is built on the [Psychic](https://github.com/Cryptic-Systems/Psychic) real-time DSP engine and is designed from the ground up as a **team system**, not just a collection of individual devices.

> A guardian that always has your back.

## Core Principles

- **Defensive only** — protect, inform, and assist. No targeting, no weapon control, no coordination of armed platforms. Any use-of-force decision stays with a human. See [SAFETY.md](SAFETY.md).
- **Squad first** — individual protection is necessary but not sufficient. Soldiers must be able to help each other through shared awareness.
- **Autonomy ladder** — Pure Assist (default) → Limited Protective Autonomy → Stronger Autonomy when a human is down.
- **Audio first** — the most mature and highest-leverage starting point (Psychic), then broader sensing.

## Status

Early planning and architecture.  
First milestone: **Boots Audio** — adaptive hearing protection, clear communications, and situational-awareness passthrough.

## Roadmap

1. **Audio** — impulse-noise protection, speech clarity, ambient awareness (Psychic-based)
2. **Body and motion** — fatigue, heat stress, fall and impact detection
3. **Soldier state model** — continuous estimation of individual condition
4. **Squad awareness** — shared state, mutual support, low-attention alerts
5. **Domain modules** — Land / Sea / Air / Space specializations
6. **Higher autonomy behaviors** — escalation when a soldier is compromised
7. **Platform integration** — vehicles and later systems reporting into the same framework

## Documentation

| Document | Purpose |
|----------|---------|
| [SAFETY.md](SAFETY.md) | Non-negotiable safety rules (read first) |
| [ARCHITECTURE.md](ARCHITECTURE.md) | System layers and module boundaries |
| [docs/SQUAD.md](docs/SQUAD.md) | Squad / team architecture |
| [docs/AUTONOMY.md](docs/AUTONOMY.md) | Autonomy ladder and escalation model |

## Layout
