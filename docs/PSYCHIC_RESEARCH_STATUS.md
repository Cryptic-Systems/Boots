# Psychic Research Status and Boots Integration Boundary

**Audit snapshot:** 2026-12-22  
**Boots dependency pin:** `75f33bd7b187cc540b0378f3ede48b475a0465eb`  
**Psychic research branch inspected:** `research/psychoacoustic-foundation`

## Decision

Boots will continue developing independently while Psychic's psychoacoustic work matures. The pinned Psychic revision remains the integration baseline. Boots must not track an experimental branch or silently move its dependency pin.

This is a deliberate deferment of deep integration, not a rejection of Psychic. The native engine already exists and provides a useful foundation; the psychoacoustic research branch contains promising work that needs further validation before Boots relies on it for protective behavior.

## Relevant existing Psychic work

The inspected research branch contains work in these areas:

- Bark-band spectral analysis.
- Psychoacoustic masking calculations.
- Acoustic calibration contracts.
- Forward and backward temporal-masking research.
- Binaural cue measurements.
- Better-ear masking comparisons.
- Equalization-cancellation model experiments.
- Synthetic evaluation and regression tests.
- Research and implementation documentation describing model assumptions and specialist components.

These are relevant research assets for a future adaptive audio subsystem. They should be treated as candidate analysis capabilities, not as proof of a qualified hearing-protection product.

## Important gaps and distinctions

1. **Research is not yet a Boots-ready real-time protective pipeline.** The audit did not establish that the psychoacoustic research functions are integrated into a complete, bounded streaming path suitable for Boots.
2. **Masking analysis is not active noise cancellation.** Psychoacoustic models can estimate perceptual masking; they do not by themselves cancel sound or guarantee safe exposure.
3. **No protective performance claim is established.** No claim of certified hearing protection, impulse-noise protection, or field readiness follows from the research code.
4. **Calibration matters.** Model outputs require documented calibration assumptions, device characteristics, uncertainty bounds, and representative evaluation data.
5. **Version identity needs reconciliation.** At the audit snapshot, Psychic's README, CMake project metadata, and public header reported different version numbers (0.7.0, 0.9.0, and 0.6.1 respectively). Resolve this before a release or dependency upgrade.
6. **CI is necessary but insufficient.** Passing builds and synthetic tests do not establish perceptual validity, real-world acoustic performance, hardware compatibility, or safety.

## Boots integration policy

Until a reviewed Psychic release is ready:

- Keep the current immutable commit pin in Boots.
- Do not depend on the research branch from Boots builds.
- Build Boots features against narrow interfaces and test doubles where audio analysis would eventually be consumed.
- Keep the safety supervisor and conservative fallback independent of Psychic's adaptive analysis.
- Treat any future Psychic output as an uncertain observation with provenance, confidence, timestamps, and validity—not as an authority to relax safety limits.
- Require reproducible offline evaluation, regression tests, latency and resource measurements, hardware testing, and a documented safety review before enabling a new analysis path in a release.

## Re-entry gates

Reconsider deeper integration when all of the following are available:

- A single authoritative Psychic version and immutable release commit.
- A documented, stable public API for the required analysis functions.
- A bounded streaming design with explicit latency, memory, CPU, and failure behavior.
- Calibration and evaluation datasets with documented provenance and limitations.
- Regression tests for silence, clipping, transient/impulse inputs, changing environments, device variation, and degraded sensors.
- Measured performance on intended hardware, including thermal and power behavior.
- Independent review of hearing-protection claims and hardware requirements.

These are engineering entry gates, not a claim that software alone can provide certified protection.

## Audit references

The inspected Psychic research material included:

- `docs/PSYCHOACOUSTIC_BINAURAL_MASKING_RESEARCH_DESIGN.md`
- `docs/PSYCHOACOUSTIC_CALIBRATION_IMPLEMENTATION.md`
- `docs/ADAPTIVE_PERCEPTUAL_INTELLIGENCE_RESEARCH.md`
- `docs/FOUR_SPECIALIST_IMPLEMENTATION_INVENTORY.md`
- `docs/PSYCHOACOUSTIC_SPECIALIST.md`
- `src/audio/psychoacoustic/masking.h`
- `src/audio/psychoacoustic/masking.cpp`
- `src/audio/psychoacoustic/calibration.h`

This document records an engineering audit snapshot. Re-check the branch, implementation, CI, and release metadata before making a later integration decision.
