# Local event layer

The event ledger stores bounded, local advisory records with explicit kind, severity,
origin, confidence, source provenance, creation time and expiry. It supports duplicate
ID rejection, acknowledgement and expiry. Expired records remain available for audit
within the fixed-capacity ledger; this first version does not recycle slots.

This layer does not infer incapacitation, diagnose a condition, determine that a wearer
is in danger, or make medical/emergency decisions. Producers must explicitly publish
an event based on a reviewed rule or a wearer action. An event is not a command and
must not change another device's protective limits or control its outputs.

The ledger is single-owner and allocation-free. Platform or sensor callbacks must hand
events to its owner through a bounded queue rather than calling it concurrently.
