#include "squad/peer_revocation.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #condition); return __LINE__; } } while (false)

using namespace boots::squad;

static WearerStatusMessage status_message(std::uint64_t peer,
                                          std::uint64_t sequence,
                                          std::uint64_t created,
                                          std::uint64_t expires) {
  WearerStatusMessage message{};
  message.pseudonymous_sender_id = peer;
  message.observation.sequence_number = sequence;
  message.observation.created_at_ms = created;
  message.observation.expires_at_ms = expires;
  message.observation.confidence = 0.8f;
  message.status = WearerStatus::needs_check_in;
  return message;
}

static AdvisoryEvent assistance_event(std::uint64_t peer,
                                      std::uint64_t sequence,
                                      std::uint64_t created,
                                      std::uint64_t expires) {
  AdvisoryEvent event{};
  event.pseudonymous_sender_id = peer;
  event.sequence_number = sequence;
  event.created_at_ms = created;
  event.expires_at_ms = expires;
  event.source_id = 9;
  event.source_kind = EventSourceKind::wearer_input;
  event.kind = AdvisoryEventKind::assistance_request;
  event.severity = 2;
  event.confidence = 1.0f;
  event.reason_or_channel =
      static_cast<std::uint8_t>(AssistanceReason::assistance_requested);
  return event;
}

int main() {
  PeerSessionRegistry sessions;
  SquadAdmissionGate admission;
  SquadStatusCache statuses;
  SquadEventCache events;
  SquadPeerRevocation revocation;

  // Prepare two independent peers and populate every cache.
  CHECK(sessions.provision_peer(42) == PeerSessionResult::accepted);
  CHECK(sessions.provision_peer(77) == PeerSessionResult::accepted);
  SessionVerification first_session{true, true, 42, 1, 10000};
  SessionVerification second_session{true, true, 77, 1, 10000};
  CHECK(sessions.establish(42, first_session, 1000) == PeerSessionResult::accepted);
  CHECK(sessions.establish(77, second_session, 1000) == PeerSessionResult::accepted);
  CHECK(admission.authorize_peer(42) == AdmissionResult::accepted);
  CHECK(admission.authorize_peer(77) == AdmissionResult::accepted);

  auto first_status = status_message(42, 1, 1000, 9000);
  auto second_status = status_message(77, 1, 1000, 9000);
  TransportVerification first_transport{true, true, 42, 64};
  TransportVerification second_transport{true, true, 77, 64};
  CHECK(admission.admit(first_status, first_transport, 1100) == AdmissionResult::accepted);
  CHECK(admission.admit(second_status, second_transport, 1100) == AdmissionResult::accepted);
  CHECK(statuses.store_admitted(first_status, 1100) == SquadStatusCache::StoreResult::stored);
  CHECK(statuses.store_admitted(second_status, 1100) == SquadStatusCache::StoreResult::stored);

  auto first_event = assistance_event(42, 1, 1000, 9000);
  auto second_event = assistance_event(77, 1, 1000, 9000);
  CHECK(events.store_admitted(first_event, 1100) == SquadEventCache::StoreResult::stored);
  CHECK(events.store_admitted(second_event, 1100) == SquadEventCache::StoreResult::stored);

  // Revocation clears the session, allowlist/replay state, status and events.
  const auto report = revocation.revoke(42, 1200, sessions, admission,
                                        statuses, events);
  CHECK(report.session_result == PeerSessionResult::accepted);
  CHECK(report.completed());
  CHECK(report.admission_peer_removed);
  CHECK(report.status_removed);
  CHECK(report.events_removed);
  CHECK(sessions.state(42, 1201) == PeerSessionState::revoked);
  CHECK(statuses.find(42, 1201) == nullptr);
  CHECK(events.find(42, 1, 1201) == nullptr);

  // The revoked identity cannot pass admission or silently re-establish.
  first_status.observation.sequence_number = 2;
  CHECK(admission.admit(first_status, first_transport, 1300) ==
        AdmissionResult::unknown_peer);
  auto attempted_reconnect = first_session;
  attempted_reconnect.session_epoch = 2;
  CHECK(sessions.establish(42, attempted_reconnect, 1300) ==
        PeerSessionResult::unknown_peer);

  // Unrelated peer state is preserved.
  CHECK(sessions.is_authenticated(77, 1300));
  CHECK(statuses.find(77, 1300) != nullptr);
  CHECK(events.find(77, 1, 1300) != nullptr);
  second_status.observation.sequence_number = 2;
  second_status.observation.created_at_ms = 1300;
  CHECK(admission.admit(second_status, second_transport, 1300) ==
        AdmissionResult::accepted);

  // Repeated cleanup is safe, including when session state is already revoked.
  const auto repeated = revocation.revoke(42, 1400, sessions, admission,
                                          statuses, events);
  CHECK(repeated.session_result == PeerSessionResult::accepted);
  CHECK(repeated.completed());
  CHECK(!repeated.admission_peer_removed);
  CHECK(!repeated.status_removed);
  CHECK(!repeated.events_removed);

  // Unknown session identity still purges stale entries in the other stores.
  CHECK(admission.authorize_peer(99) == AdmissionResult::accepted);
  CHECK(statuses.store_admitted(status_message(99, 1, 1500, 9000), 1600) ==
        SquadStatusCache::StoreResult::stored);
  CHECK(events.store_admitted(assistance_event(99, 1, 1500, 9000), 1600) ==
        SquadEventCache::StoreResult::stored);
  const auto orphan_cleanup = revocation.revoke(99, 1700, sessions, admission,
                                                statuses, events);
  CHECK(orphan_cleanup.session_result == PeerSessionResult::unknown_peer);
  CHECK(orphan_cleanup.completed());
  CHECK(orphan_cleanup.admission_peer_removed);
  CHECK(orphan_cleanup.status_removed);
  CHECK(orphan_cleanup.events_removed);
  CHECK(statuses.find(99, 1701) == nullptr);
  CHECK(events.find(99, 1, 1701) == nullptr);

  // Invalid input and clock regression do not partially clear the caches.
  CHECK(admission.authorize_peer(88) == AdmissionResult::accepted);
  CHECK(statuses.store_admitted(status_message(88, 1, 1800, 9000), 1900) ==
        SquadStatusCache::StoreResult::stored);
  CHECK(events.store_admitted(assistance_event(88, 1, 1800, 9000), 1900) ==
        SquadEventCache::StoreResult::stored);
  CHECK(sessions.provision_peer(88) == PeerSessionResult::accepted);
  const auto invalid = revocation.revoke(0, 2000, sessions, admission,
                                         statuses, events);
  CHECK(invalid.session_result == PeerSessionResult::invalid);
  CHECK(!invalid.completed());
  CHECK(statuses.find(88, 2001) != nullptr);
  CHECK(events.find(88, 1, 2001) != nullptr);

  // Force the registry clock ahead, then prove rollback leaves other stores
  // untouched instead of creating a partially revoked peer.
  PeerSessionState clock_state = PeerSessionState::unprovisioned;
  CHECK(sessions.query_state(88, 3000, clock_state) ==
        PeerSessionResult::accepted);
  const auto rollback = revocation.revoke(88, 2500, sessions, admission,
                                          statuses, events);
  CHECK(rollback.session_result == PeerSessionResult::clock_regression);
  CHECK(!rollback.completed());
  CHECK(statuses.find(88, 3001) != nullptr);
  CHECK(events.find(88, 1, 3001) != nullptr);
  CHECK(admission.admit(status_message(88, 1, 1800, 9000),
                        TransportVerification{true, true, 88, 64}, 3001) ==
        AdmissionResult::accepted);

  // No peer setup is needed for independent local guardian operation.
  PeerSessionRegistry offline_sessions;
  SquadAdmissionGate offline_admission;
  SquadStatusCache offline_statuses;
  SquadEventCache offline_events;
  const auto offline = revocation.revoke(123, 1000, offline_sessions,
                                         offline_admission, offline_statuses,
                                         offline_events);
  CHECK(offline.session_result == PeerSessionResult::unknown_peer);
  CHECK(offline.completed());
  CHECK(offline_sessions.provisioned_count() == 0);
  return 0;
}
