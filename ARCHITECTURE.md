# Architecture

Boots is structured so that new sensing domains and protective capabilities can be added without rewriting the core.

## High-Level Layers

```
Sensors → Context / State Estimation → Policy → Safety Supervisor → Engines / Effectors
                              ↑
                       Squad Awareness Layer
```

- **Sensors** — raw streams (microphones first; later IMU, physiological, environmental, position).
- **Context / State Estimation** — turns streams into a continuous model of the soldier and environment (acoustic situation, motion state, fatigue indicators, domain, etc.).
- **Policy** — maps the current state to requested protective or assistive settings. Starts rule-based; learned models can later sit behind the same interface.
- **Safety Supervisor** — validates every request against the compiled-in safety profile. Rejects, clamps, or falls back to the protective default. Has the last word.
- **Engines / Effectors** — perform the real-time work. Audio uses Psychic through its public C API (`dsp_*`) and lock-free control mailbox.
- **Squad Awareness Layer** — selective sharing of state and alerts across the team so soldiers can support one another. See [docs/SQUAD.md](docs/SQUAD.md).

## Domain Modules

Each capability area is a module with a consistent shape so expansion stays clean:

```cpp
struct DomainModule {
  virtual ~DomainModule() = default;
  virtual const char* name() const = 0;
  virtual void on_samples(const SensorFrame&) = 0;   // feed data in
  virtual ContextReport context() const = 0;         // what is happening
  virtual SettingsRequest propose() const = 0;       // what it wants changed
  virtual SafetyDefaults defaults() const = 0;       // protective fallback
};
```

Planned modules include:

- `audio` (first — built on Psychic)
- `body` (motion, impact, physiological indicators)
- `navigation` / position & hazard
- `comms`
- `squad` (team awareness and mutual support)
- later domain packs: Land, Sea, Air, Space

Modules never talk to engines directly. Only the Safety Supervisor does.

## Autonomy Model

Boots follows an explicit autonomy ladder:

1. **Pure Assist** (default)
2. **Limited Protective Autonomy**
3. **Stronger Autonomy when a human is down**

Full details are in [docs/AUTONOMY.md](docs/AUTONOMY.md).

## Design Rules

- Boots-specific code stays in this repository. General audio improvements go upstream to Psychic, then Boots bumps its pinned commit.
- Real-time paths allocate no memory and take no locks.
- Shared primitives may later move into a small common core once a second domain needs them.
- Safety-critical code lives under `src/safety/` and is protected by CODEOWNERS.
- Fail-safe behavior is mandatory: if the smart layer fails, the system drops to protective defaults and keeps running.

## Milestone 1 — Boots Audio

1. Load representative audio (impulse events, vehicle/engine noise, speech).
2. Detect loudness and impulse events.
3. Policy proposes limiter / gain / processing changes.
4. Safety Supervisor validates; only approved values reach Psychic.
5. Demonstrate protection holding while speech and critical ambient cues remain usable.

Later milestones add body/motion sensing, the continuous soldier-state model, and the squad awareness layer.
