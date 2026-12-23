#include "squad/admission_gate.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\\n", __LINE__, #condition); return __LINE__; } } while (false)

int main() {
  using namespace boots::squad;

  SquadAdmissionGate gate;
  CHECK(gate.authorize_peer(42) == AdmissionResult::accepted);
  CHECK(gate.authorize_peer(42) == AdmissionResult::accepted);

  WearerStatusMessage message{};
  message.pseudonymous_sender_id = 42;
  message.observation.sequence_number = 1;
  message.observation.created_at_ms = 1000;
  message.observation.expires_at_ms = 5000;
  message.observation.confidence = 0.8f;
  message.status = WearerStatus::needs_check_in;

  TransportVerification verified{true, true, 42, 64};
  CHECK(gate.admit(message, verified, 2000) == AdmissionResult::accepted);
  CHECK(gate.admit(message, verified, 2200) ==
         AdmissionResult::replay_or_out_of_order);

  auto next = message;
  next.observation.sequence_number = 2;
  CHECK(gate.admit(next, verified, 2050) == AdmissionResult::rate_limited);
  CHECK(gate.admit(next, verified, 2200) == AdmissionResult::accepted);

  auto rejected = next;
  rejected.observation.sequence_number = 3;
  auto transport = verified;
  transport.authentication_verified = false;
  CHECK(gate.admit(rejected, transport, 2400) ==
         AdmissionResult::unauthenticated);
  transport = verified;
  transport.authorization_verified = false;
  CHECK(gate.admit(rejected, transport, 2400) ==
         AdmissionResult::unauthorized);
  transport = verified;
  transport.authenticated_peer_id = 99;
  CHECK(gate.admit(rejected, transport, 2400) ==
         AdmissionResult::identity_mismatch);
  transport = verified;
  transport.encoded_message_bytes = SquadAdmissionGate::kMaximumEncodedBytes + 1;
  CHECK(gate.admit(rejected, transport, 2400) == AdmissionResult::oversized);

  transport = verified;
  CHECK(gate.admit(rejected, transport, 2400) == AdmissionResult::accepted);

  auto replay = rejected;
  replay.observation.sequence_number = 3;
  CHECK(gate.admit(replay, verified, 2600) ==
         AdmissionResult::replay_or_out_of_order);

  auto expired = rejected;
  expired.observation.sequence_number = 4;
  expired.observation.expires_at_ms = 2500;
  CHECK(gate.admit(expired, verified, 2600) == AdmissionResult::expired);

  auto future = rejected;
  future.observation.sequence_number = 4;
  future.observation.created_at_ms = 10000;
  future.observation.expires_at_ms = 12000;
  CHECK(gate.admit(future, verified, 2600) ==
         AdmissionResult::future_timestamp);

  auto long_lived = rejected;
  long_lived.observation.sequence_number = 4;
  long_lived.observation.expires_at_ms =
      long_lived.observation.created_at_ms +
      SquadAdmissionGate::kMaximumMessageLifetimeMs + 1;
  CHECK(gate.admit(long_lived, verified, 2600) ==
         AdmissionResult::excessive_lifetime);

  auto unknown = verified;
  unknown.authenticated_peer_id = 77;
  auto from_unknown = rejected;
  from_unknown.pseudonymous_sender_id = 77;
  CHECK(gate.admit(from_unknown, unknown, 2800) ==
         AdmissionResult::unknown_peer);

  // Typed events share the local peer allowlist but have an independent
  // sequence/rate domain from wearer-status snapshots.
  AdvisoryEvent event{};
  event.pseudonymous_sender_id = 42;
  event.sequence_number = 1;
  event.created_at_ms = 3000;
  event.expires_at_ms = 9000;
  event.source_id = 9;
  event.source_kind = EventSourceKind::wearer_input;
  event.kind = AdvisoryEventKind::assistance_request;
  event.severity = 1;
  event.confidence = 1.0f;
  event.reason_or_channel =
      static_cast<std::uint8_t>(AssistanceReason::assistance_requested);
  CHECK(has_valid_structure(event));
  CHECK(gate.admit(event, verified, 4000) == AdmissionResult::accepted);
  CHECK(gate.admit(event, verified, 4200) ==
        AdmissionResult::replay_or_out_of_order);

  auto next_event = event;
  next_event.sequence_number = 2;
  CHECK(gate.admit(next_event, verified, 4050) == AdmissionResult::rate_limited);
  CHECK(gate.admit(next_event, verified, 4200) == AdmissionResult::accepted);

  auto event_transport = verified;
  auto rejected_event = next_event;
  rejected_event.sequence_number = 3;
  event_transport.authentication_verified = false;
  CHECK(gate.admit(rejected_event, event_transport, 4400) ==
        AdmissionResult::unauthenticated);
  event_transport = verified;
  event_transport.authorization_verified = false;
  CHECK(gate.admit(rejected_event, event_transport, 4400) ==
        AdmissionResult::unauthorized);
  event_transport = verified;
  event_transport.authenticated_peer_id = 99;
  CHECK(gate.admit(rejected_event, event_transport, 4400) ==
        AdmissionResult::identity_mismatch);
  event_transport = verified;
  event_transport.encoded_message_bytes = SquadAdmissionGate::kMaximumEncodedBytes + 1;
  CHECK(gate.admit(rejected_event, event_transport, 4400) ==
        AdmissionResult::oversized);
  event_transport = verified;
  CHECK(gate.admit(rejected_event, event_transport, 4400) ==
        AdmissionResult::accepted);

  auto event_expired = rejected_event;
  event_expired.sequence_number = 4;
  event_expired.expires_at_ms = 4300;
  CHECK(gate.admit(event_expired, verified, 4400) == AdmissionResult::expired);

  auto event_future = rejected_event;
  event_future.sequence_number = 4;
  event_future.created_at_ms = 10000;
  event_future.expires_at_ms = 12000;
  CHECK(gate.admit(event_future, verified, 4400) ==
        AdmissionResult::future_timestamp);

  auto event_invalid = rejected_event;
  event_invalid.sequence_number = 4;
  event_invalid.confidence = 2.0f;
  CHECK(gate.admit(event_invalid, verified, 4400) ==
        AdmissionResult::invalid_message);

  CHECK(gate.revoke_peer(42));
  CHECK(gate.admit(rejected, verified, 5000) == AdmissionResult::unknown_peer);
  CHECK(gate.authorize_peer(42) == AdmissionResult::accepted);
  CHECK(gate.admit(event, verified, 5000) == AdmissionResult::accepted);
  return 0;
}
