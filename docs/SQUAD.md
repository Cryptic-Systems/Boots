# Squad Awareness Architecture

## Purpose
Squad Awareness lets individual Boots guardians exchange minimized, authorized information that can help teammates recognize assistance needs and maintain a shared picture of team welfare. It is not a command-and-control or tactical coordination system.

## Hybrid topology
Every wearer has an autonomous local guardian. Peers exchange compact messages over an available authenticated transport. An optional squad coordinator may aggregate status, but it is not a single point of failure and cannot override local safety policy.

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
- Squad information is advisory only; no peer observation is a command or a verified fact about another wearer.

## Shared information
Initial message categories are limited to welfare and system health:
- wearer_status: coarse status such as okay, needs_check_in, or unknown.
- assistance_alert: a request for human assistance with severity, confidence, timestamp, and expiry.
- connectivity_status: peer availability and last successful contact.
- environment_notice: a bounded, non-targeting environmental observation with source confidence and expiry.
- guardian_health: battery, sensor availability, software health, and degraded-mode indicators.

Do not broadcast raw microphone audio, continuous biometric streams, or precise location by default. Any optional sensitive field requires an explicit purpose, authorization, retention rule, and user-visible policy.

## Message envelope
The transport-independent envelope includes:
- protocol version and message type;
- pseudonymous device/guardian identifier;
- monotonically increasing sequence number;
- creation time and expiry;
- confidence and provenance where applicable;
- authenticated integrity protection supplied by a reviewed transport/security layer.

Receivers validate schema, encoded size, version, freshness, replay resistance, authorization, and rate limits. Unknown message types are ignored safely. Expired or unverifiable messages are never treated as current truth.

## Admission gate prototype
`src/squad/admission_gate.h` provides a fixed-capacity, single-owner admission gate:
- A local allowlist must provision peers before messages are considered.
- The transport adapter supplies authentication and per-message authorization results, bound to the authenticated peer identity.
- The gate checks sender/peer identity binding, message size, bounded lifetime, receiver-clock skew, expiry, strictly increasing per-peer sequence numbers, and a minimum receive interval.
- Status and typed-event messages have independent replay/rate windows.
- Revocation clears the peer's in-memory sequence state.
- A fresh authenticated session epoch may reset volatile admission windows, but only through the explicit `reset_peer_replay_state` hook after the session registry accepts the new epoch.
- No network input can add peers or alter local safety policy.

## 1.8.0 — bounded peer-session lifecycle
`src/squad/peer_session.h` adds a platform-independent, fixed-capacity state registry:
- States are UNPROVISIONED, PROVISIONED, AUTHENTICATED, DISCONNECTED, EXPIRED and REVOKED.
- Provisioning is local-only; remote packets cannot add or re-enable peers.
- Session establishment requires adapter-supplied authentication and authorization, exact authenticated identity binding, a nonzero session epoch, and a bounded expiry.
- Epochs must increase strictly. Disconnect, expiry and revocation never reset the remembered epoch; reconnection therefore requires a fresh verified epoch.
- Clock regression is rejected. Session storage is bounded to 16 peers and has no dynamic allocation.
- Revocation is explicit; re-provisioning a revoked identity retains its prior epoch high-water mark.
- The registry exposes lifecycle state only. It stores no keys, performs no cryptography, opens no sockets/radios and cannot command a peer.
- A caller must coordinate successful session establishment with the admission gate and caches: reset volatile message replay windows only after a newly authenticated epoch; on revocation clear the peer from admission and advisory caches. This orchestration is intentionally not hidden inside the registry.
- Local guardian operation does not depend on any peer being provisioned, connected or authenticated.

This is a lifecycle contract, not a secure live connection. The registry is volatile and its adapter-verification inputs are trusted caller data. Production requires reviewed authenticated encryption, secure identity/key provisioning and rotation, durable anti-replay/session epochs, adapter isolation, privacy review and independent security assessment. Do not implement custom cryptography or enable real squad transport as part of this milestone.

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
Tests cover malformed and oversized messages, stale timestamps, replay, duplicate delivery, out-of-order delivery, clock drift, peer loss, reconnect, storage exhaustion, conflicting reports, and compromised-peer attempts to exceed authorization. The admission-gate and peer-session unit tests cover the currently implemented subset; transport integration and persistent replay defense remain future work.
