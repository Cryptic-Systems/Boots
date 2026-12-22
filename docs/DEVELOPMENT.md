# Development Guide

## Current maturity
Boots is at the architecture and repository-foundation stage. The presence of a header or interface does not imply a validated device capability.

## Engineering rules
- Keep the core portable and host-testable before adding hardware-specific integrations.
- Keep real-time audio paths bounded: no unbounded allocation, blocking I/O, or mutex waits in the callback.
- Keep safety policy separate from adaptive intelligence and network code.
- Treat Psychic as an external dependency; pin it to a reviewed immutable commit before relying on it.
- Use maintained cryptographic and transport libraries; never design custom cryptography.
- Keep sensor data, derived observations, and shared messages as distinct types.
- Document confidence, provenance, timestamp, and expiry for observations.
- Make offline operation and fault injection first-class test scenarios.

## Suggested repository layout
    src/
      safety/        # limits, validation, safety supervisor
      audio/         # Boots audio integration and policy boundary
      intelligence/  # local state estimation and bounded adaptation
      soldier/       # wearer state and assistance detection
      environment/   # land / water / air context adapters
      squad/         # shared welfare events and synchronization
      platform/      # hardware and operating-system adapters
    tests/
      unit/
      property/
      integration/
      endurance/
    docs/

## Initial milestones
1. Establish a reproducible CMake build and CI on supported host toolchains.
2. Add deterministic tests for safety validation and message-envelope parsing.
3. Verify the Psychic API and exact dependency revision.
4. Prototype audio processing offline using representative, consented test recordings.
5. Simulate squad connectivity loss, stale messages, and recovery.
6. Add hardware only behind narrow interfaces with mock implementations.

## Definition of done
A change is not complete merely because it compiles. It needs tests, failure behavior, documentation, dependency provenance, and safety review appropriate to its impact.
