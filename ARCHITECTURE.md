# Architecture

## Layers

```
 Sensors -> Context -> Policy -> Safety Supervisor -> Engines
```

- **Sensors** - raw streams (microphones first; later IMU, heart rate, GPS).
- **Context** - turns streams into a situation (quiet, vehicle, impulse event,
  speech present, later: fatigue, hazard zone).
- **Policy** - maps a situation to requested settings. Version 1 is rule-based;
  learned models can replace rules later behind the same interface.
- **Safety Supervisor** - validates every request against the compiled-in safety
  profile. Rejects, clamps, or falls back to the protective default.
- **Engines** - do the real-time work. Audio uses Psychic through its public C API
  (`dsp_*`) and lock-free control mailbox.

## Domain modules (how expansion stays painless)

Each field is a module with the same shape, so adding one never means rewriting
the core:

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

Planned modules: `audio`, `body`, `navigation`, `comms`, `squad`.
Modules never talk to engines directly; only the supervisor does.

## Rules of the road

- Boots-specific code stays in this repo. General improvements go upstream to
  Psychic on a branch, then Boots bumps its pinned commit.
- Shared primitives (ring buffer, filters, meters) may later move into a small
  common core library once a second domain actually needs them.
- Real-time paths allocate no memory and take no locks.

## Milestone 1 (Boots Audio)

1. Load a test clip (gunfire, engine, speech).
2. Detect loudness and impulse events.
3. Policy proposes a limiter/gain change.
4. Supervisor validates it; one value is sent into Psychic's mailbox.
5. Demo shows protection holding while speech stays clear.
