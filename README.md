# Boots

**A defensive, adaptive system whose job is to help a soldier get home safely.**

Boots senses the soldier's environment, works out what is happening, and adapts
protective and assistive systems to it. It is built on the
[Psychic](https://github.com/Cryptic-Systems/Psychic) real-time DSP engine.

## Scope

Boots is **defensive only**: protect, inform, and assist. It does not select or
engage targets and does not coordinate armed platforms. Any decision involving
force stays with a human. See [SAFETY.md](SAFETY.md).

## Status

Early planning. First milestone: **Boots Audio**, which provides adaptive hearing
protection, clear comms, and situational-awareness passthrough.

## Roadmap

1. **Audio** - impulse-noise protection, speech clarity, ambient awareness
2. **Body and motion** - fatigue, heat stress, fall and impact detection
3. **Position and hazard** - sensor fusion, hazard zones, safe-route support
4. **Squad awareness** - shared state across devices
5. **Other platforms** - vehicles and robots reporting into the same framework

New domains plug in as modules (see [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)).

## Layout

```
Boots/
|- SAFETY.md            design rules, read first
|- CMakeLists.txt       builds against a pinned Psychic release
|- src/safety/          safety profile and supervisor (owner review required)
|- docs/ARCHITECTURE.md module boundaries and expansion plan
`- .github/CODEOWNERS   who must approve safety-critical changes
```
