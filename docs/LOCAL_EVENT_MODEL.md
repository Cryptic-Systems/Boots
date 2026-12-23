# Local event model

## Purpose

The local event layer turns an explicitly published, validated observation or wearer
action into a bounded advisory record. It is intentionally separate from sensor
ingestion: raw readings do not automatically become danger or incapacitation alerts.

## Event envelope

Each event carries a schema version, unique event ID, typed kind and severity,
origin, optional sensor provenance, confidence, monotonic creation time and expiry.
The producer is responsible for the rule that justifies publication. A local sensor
event must identify its sensor; wearer-action and system-health events must not claim
sensor provenance.

## Lifecycle

- **Active:** published and not yet acknowledged or expired.
- **Acknowledged:** explicitly acknowledged by the local user/operator.
- **Expired:** expiry time reached; no longer an active alert.

IDs already in the ledger are rejected. When all 32 slots are occupied, active and
acknowledged records are preserved; an expired slot may be reclaimed to accept a new
event. Duplicate suppression is guaranteed only while the original record remains
retained. The ledger is single-owner and allocation-free.

## Non-goals and safeguards

This is not a fall detector, incapacitation detector, medical monitor, diagnosis,
emergency dispatch decision, or command channel. An event cannot change another
wearer's device settings, protective limits or outputs. Squad sharing, if later added,
must use a separate authenticated, versioned, advisory-only message boundary.

## Verification

Host tests cover malformed envelopes, source provenance, duplicate IDs, future and
expired timestamps, acknowledgement, expiry and bounded-capacity behavior.
