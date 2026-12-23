# Safety Case and Assurance Gates

Boots is an early-stage research and engineering project. Nothing in this repository should be represented as certified hearing protection, medical monitoring, or field-ready equipment.

## Core safety claims to prove
1. **Local protection survives system degradation.** Loss of intelligence, network, storage, or a nonessential sensor cannot disable basic protective defaults.
2. **No untrusted input can expand authority.** Sensor data, peer messages, model output, and configuration are validated before use.
3. **Protective limits are independent of learning.** Models may estimate context but cannot raise hard limits or bypass the safety supervisor.
4. **Uncertainty is visible.** Stale, conflicting, missing, and low-confidence observations are not silently converted into certainty.
5. **Failure is bounded and observable.** Each subsystem has a defined fallback, health signal, and testable failure behavior.

## Required engineering evidence
- Hazard analysis and failure-mode analysis for each capability.
- Unit, property, fuzz, integration, endurance, and hardware-in-the-loop tests.
- Audio measurements with calibrated equipment and qualified hearing-protection review.
- Human-factors studies for speech, alarms, fatigue, workload, and false-alert burden.
- Security threat model, dependency review, and independent protocol review.
- Environmental qualification appropriate to the intended water, land, and air use.
- Documented limitations, incident reporting, and rollback procedures.

## Release gates
No field-use claim until the relevant tests, independent reviews, applicable standards, and legal/regulatory requirements are satisfied. Placeholder numerical limits are not safe operating specifications.
