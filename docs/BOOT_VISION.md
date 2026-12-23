# Boots: Product Vision

## Mission
Boots is a distributed, defensive protection system intended to help each wearer remain safe and help teammates recognize when someone needs assistance. It is a guardian for people, not a weapons or force-management system.

## The hybrid model
Boots combines two complementary forms of intelligence:

1. **Personal guardian** — each soldier's device senses and reasons locally, applies its own protective defaults, and remains useful without network connectivity.
2. **Squad awareness** — connected guardians exchange a deliberately limited set of authenticated status and assistance messages. A squad-level service may aggregate authorized observations, but it must not become a prerequisite for local protection.

Local protection always has priority over shared intelligence. A disconnected, delayed, or compromised peer must not be able to weaken another guardian's safety limits.

## Capability areas
- **Boots Audio / Psychic:** protective audio processing, sound-event awareness, speech intelligibility, and preservation of relevant ambient cues. Hearing-protection limits must be independently validated; software claims are not a substitute for certified hardware or clinical evaluation.
- **Wearer state:** cautious estimation of movement, falls, impacts, fatigue indicators, heat stress indicators, and possible incapacitation. Consequential alerts require corroboration and uncertainty handling.
- **Environment:** modular context for land, water, and air environments. Each domain describes environmental constraints and sensor confidence; it does not authorize hazardous autonomous actions.
- **Squad awareness:** wearer status, emergency assistance requests, connectivity health, and privacy-preserving environmental alerts.
- **Passive signal awareness:** where lawful and appropriate, passive observation and classification of signal-environment conditions for awareness and diagnostics. Boots does not transmit interference or disrupt communications.
- **Protective autonomy:** bounded actions such as local protective audio profiles, wearer prompts, emergency notifications, and escalation to designated human responders.

## Design principles
- Local-first protection; network is an enhancement, never a dependency.
- Hybrid intelligence: local interpretation plus carefully governed collective context.
- Safety supervisor is the final authority for every protective output.
- Fail safe on invalid, stale, missing, or contradictory inputs.
- Data minimization: share derived events and status, not continuous raw sensor streams by default.
- Human accountability for consequential decisions.
- Explainable state transitions, audit records, and testable safety invariants.
- Explicitly separate prototypes from validated, field-ready protective equipment.

## Non-goals
Boots does not target people or equipment, control weapons, coordinate armed platforms, automate use-of-force decisions, jam or spoof communications, or interfere with Wi-Fi, drone links, navigation, or emergency services.

## Development sequence
1. Repository and safety foundations.
2. Host-buildable core types and deterministic tests.
3. Audio pipeline evaluation with Psychic and safe recorded test material.
4. Local wearer-state model with uncertainty and false-alarm evaluation.
5. Squad message schema and offline/reconnect simulation.
6. Environment adapters and hardware-in-the-loop validation.
7. Independent safety, security, human-factors, and regulatory review before any field deployment.
