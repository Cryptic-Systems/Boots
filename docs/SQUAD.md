# Squad Awareness Architecture

## Purpose
Squad Awareness lets individual Boots guardians exchange enough trusted information to help teammates recognize assistance needs and maintain a shared picture of team welfare. It is not a command-and-control or tactical coordination system.

## Hybrid topology
Every wearer has an autonomous local guardian. Peers exchange authorized, compact messages over an available authenticated transport. An optional squad coordinator may aggregate status, but it is not a single point of failure and cannot override local safety policy.

    Guardian A  <---- authenticated status/events ---->  Guardian B
         ^                                                   ^
         |                                                   |
         +----------> optional squad aggregator <------------+
         |                                                   |
    Guardian C  <---- local protection continues ------------+

The drawing is logical: transport topology is replaceable and must be selected only after a threat model, privacy review, and lawful-use assessment.

## Local authority
- Audio protection, local alerts, sensor validation, and safe defaults run locally.
- Network loss, congestion, malformed messages, or peer failure cannot disable local protection.
- Remote messages cannot change compiled safety limits or directly command protective effectors.
- Each guardian records its own confidence and provenance for observations.

## Shared information
Initial message categories should be limited to welfare and system health:
- wearer_status: coarse status such as okay, needs_check_in, or unknown.
- assistance_alert: a request for human assistance with severity, confidence, timestamp, and expiry.
- connectivity_status: peer availability and last successful contact.
- environment_notice: a bounded, non-targeting hazard observation with source confidence and expiry.
- guardian_health: battery, sensor availability, software health, and degraded-mode indicators.

Do not broadcast raw microphone audio, continuous biometric streams, or precise location by default. Any optional sensitive field requires an explicit purpose, authorization, retention rule, and user-visible policy.

## Message envelope
The transport-independent envelope should include:
- protocol version and message type;
- pseudonymous device/guardian identifier;
- monotonically increasing sequence number;
- creation time and expiry;
- confidence and provenance where applicable;
- authenticated integrity protection supplied by a reviewed transport/security layer.

Receivers must validate schema, size, version, freshness, replay resistance, authorization, and rate limits. Unknown message types are ignored safely. Expired or unverifiable messages are never treated as current truth.

## Hybrid learning and shared context
Local models may adapt to their wearer and local acoustic/environmental context within approved bounds. Collective learning is a separate, opt-in and reviewable process:
- share only derived, minimized observations or model updates that pass privacy and integrity checks;
- never allow peer data to directly tune another guardian's safety limits;
- track model provenance, version, confidence, and rollback capability;
- treat conflicting or low-confidence peer observations as uncertainty, not consensus;
- validate updates offline before deployment.

The squad layer may improve awareness; it must not become a real-time control loop for another person's device.

## Degraded connectivity
1. **Connected:** exchange fresh authorized status and assistance events.
2. **Degraded:** retain local protection, mark shared data stale, and queue only eligible events with bounded storage and expiry.
3. **Disconnected:** operate independently and surface uncertainty about peer status.
4. **Reconnected:** authenticate peers, reject expired/replayed events, reconcile sequence gaps, and avoid presenting old alerts as current.

## Safety and security requirements
- End-to-end authenticated encryption using reviewed, maintained libraries; no custom cryptography.
- Pairing and identity lifecycle must support revocation and lost-device handling.
- Least-privilege message authorization and strict input validation.
- No remote control endpoint for protective effectors.
- No radio interference, jamming, spoofing, or disruption functionality.
- Threat model must cover spoofing, replay, compromised peers, denial of service, metadata leakage, and physical device capture.
- Individual protection must remain available during every network failure mode.

## Initial verification
Tests should cover malformed and oversized messages, stale timestamps, replay, duplicate delivery, out-of-order delivery, clock drift, peer loss, reconnect, storage exhaustion, conflicting reports, and compromised-peer attempts to exceed authorization.
