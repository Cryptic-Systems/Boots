# Architecture

Boots is a distributed defensive protection system. Each wearer has an autonomous local guardian; connected guardians contribute authorized information to a shared squad-awareness layer.

## System overview

    Local sensors
        |
        v
    Context and local state estimation <---- approved shared context
        |
        v
    Protective policy
        |
        v
    Safety supervisor
        |
        v
    Local protective engines

    Local guardian <---- authenticated, minimized events ----> Squad awareness
         |                                                        |
         +------ protection continues offline ------------------+

The squad layer is advisory. It cannot directly command another guardian's effectors or change its safety limits.

## Layers

- **Sensors** — audio first; later motion, physiological, environmental, and other approved sensors.
- **Context / state estimation** — estimates wearer and environmental state, preserving confidence, provenance, and uncertainty.
- **Local intelligence** — interprets local observations and may use reviewed shared context. It cannot alter hard safety limits.
- **Protective policy** — proposes bounded protective behavior.
- **Safety supervisor** — validates every proposal against compiled limits and defined fallbacks. It has final authority.
- **Engines / effectors** — carry out approved local actions. Psychic remains the intended audio-engine dependency, but Boots will defer deep psychoacoustic integration until its research, API, calibration, and evaluation gates are satisfied. See [the Psychic research status](docs/PSYCHIC_RESEARCH_STATUS.md).
- **Squad awareness** — exchanges authorized welfare, assistance, connectivity, and environmental notices. It is not a remote-control plane.

## Hybrid intelligence

Local guardians make time-critical protective decisions from their own validated sensors. Collective intelligence combines selected, privacy-preserving observations to improve shared awareness. Peer data is never treated as unquestionable truth and cannot directly modify another guardian's safety configuration.

See [docs/SQUAD.md](docs/SQUAD.md).

## Domain modules

Planned modules include:
- audio and hearing-protection interfaces;
- wearer status and motion observations;
- environmental context for land, water, and air;
- squad welfare and connectivity;
- platform-specific sensor adapters.

Modules propose observations or requests through narrow interfaces. They do not bypass the Safety Supervisor.

## Autonomy

Boots progresses from observation and assistance to bounded emergency notification. It does not target, control weapons, coordinate armed platforms, or automate use-of-force decisions. See [docs/AUTONOMY.md](docs/AUTONOMY.md).

## Real-time and reliability rules

- Real-time audio callbacks must avoid blocking I/O, locks, and unbounded allocation.
- Network availability is never required for local protection.
- Messages are authenticated, bounded, versioned, freshness-checked, and least-privilege.
- Stale, invalid, missing, or contradictory data must remain visibly uncertain.
- Failure of the adaptive layer returns to a conservative local protective default.

## Immediate Boots-first work

1. Keep the host build, CI, and safety tests reproducible.
2. Define validated, timestamped sensor-observation and wearer-status contracts.
3. Build local state estimation and event handling with deterministic tests and simulated inputs.
4. Strengthen squad-awareness message validation, freshness handling, and offline behavior without selecting a field transport prematurely.
5. Add environmental-context interfaces and platform adapters behind narrow boundaries.
6. Keep Psychic behind a stable adapter and revisit full integration only after its documented re-entry gates are met.
