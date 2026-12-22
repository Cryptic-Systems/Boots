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
- **Engines / effectors** — carry out approved local actions. Audio integration uses Psychic through its public C API after its exact revision and API are verified.
- **Squad awareness** — exchanges authorized welfare, assistance, connectivity, and environmental notices. It is not a remote-control plane.

## Hybrid intelligence

Local guardians make time-critical protective decisions from their own validated sensors. Collective intelligence combines selected, privacy-preserving observations to improve shared awareness. Peer data is never treated as unquestionable truth and cannot directly modify another guardian's safety configuration.

See [docs/SQUAD.md](docs/SQUAD.md).

## Domain modules

Planned modules include:
- audio and hearing protection;
- wearer state and motion;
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

## First milestone

1. Reproducible host build and CI.
2. Safety validation tests.
3. Transport-independent squad message types and validation tests.
4. Psychic dependency/API verification and offline audio evaluation.
5. Connectivity fault simulation before selecting a field transport.
