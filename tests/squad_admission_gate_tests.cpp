#include "squad/admission_gate.h"

#include <cassert>

int main() {
  using namespace boots::squad;

  SquadAdmissionGate gate;
  assert(gate.authorize_peer(42) == AdmissionResult::accepted);
  assert(gate.authorize_peer(42) == AdmissionResult::accepted);

  WearerStatusMessage message{};
  message.pseudonymous_sender_id = 42;
  message.observation.sequence_number = 1;
  message.observation.created_at_ms = 1000;
  message.observation.expires_at_ms = 5000;
  message.observation.confidence = 0.8f;
  message.status = WearerStatus::needs_check_in;

  TransportVerification verified{true, true, 42, 64};
  assert(gate.admit(message, verified, 2000) == AdmissionResult::accepted);
  assert(gate.admit(message, verified, 2200) ==
         AdmissionResult::replay_or_out_of_order);

  auto next = message;
  next.observation.sequence_number = 2;
  assert(gate.admit(next, verified, 2050) == AdmissionResult::rate_limited);
  assert(gate.admit(next, verified, 2200) == AdmissionResult::accepted);

  auto rejected = next;
  rejected.observation.sequence_number = 3;
  auto transport = verified;
  transport.authentication_verified = false;
  assert(gate.admit(rejected, transport, 2400) ==
         AdmissionResult::unauthenticated);
  transport = verified;
  transport.authorization_verified = false;
  assert(gate.admit(rejected, transport, 2400) ==
         AdmissionResult::unauthorized);
  transport = verified;
  transport.authenticated_peer_id = 99;
  assert(gate.admit(rejected, transport, 2400) ==
         AdmissionResult::identity_mismatch);
  transport = verified;
  transport.encoded_message_bytes = SquadAdmissionGate::kMaximumEncodedBytes + 1;
  assert(gate.admit(rejected, transport, 2400) == AdmissionResult::oversized);

  transport = verified;
  assert(gate.admit(rejected, transport, 2400) == AdmissionResult::accepted);

  auto replay = rejected;
  replay.observation.sequence_number = 3;
  assert(gate.admit(replay, verified, 2600) ==
         AdmissionResult::replay_or_out_of_order);

  auto expired = rejected;
  expired.observation.sequence_number = 4;
  expired.observation.expires_at_ms = 2500;
  assert(gate.admit(expired, verified, 2600) == AdmissionResult::expired);

  auto future = rejected;
  future.observation.sequence_number = 4;
  future.observation.created_at_ms = 10000;
  future.observation.expires_at_ms = 12000;
  assert(gate.admit(future, verified, 2600) ==
         AdmissionResult::future_timestamp);

  auto long_lived = rejected;
  long_lived.observation.sequence_number = 4;
  long_lived.observation.expires_at_ms =
      long_lived.observation.created_at_ms +
      SquadAdmissionGate::kMaximumMessageLifetimeMs + 1;
  assert(gate.admit(long_lived, verified, 2600) ==
         AdmissionResult::excessive_lifetime);

  auto unknown = verified;
  unknown.authenticated_peer_id = 77;
  auto from_unknown = rejected;
  from_unknown.pseudonymous_sender_id = 77;
  assert(gate.admit(from_unknown, unknown, 2800) ==
         AdmissionResult::unknown_peer);

  assert(gate.revoke_peer(42));
  assert(gate.admit(rejected, verified, 3000) == AdmissionResult::unknown_peer);
  return 0;
}
