#include "squad/peer_session.h"
#include "squad/admission_gate.h"

#include <cstdio>

#define CHECK(condition) do { if (!(condition)) { std::fprintf(stderr, "CHECK failed at line %d: %s\n", __LINE__, #condition); return __LINE__; } } while (false)

int main() {
  using namespace boots::squad;

  PeerSessionRegistry sessions;
  CHECK(sessions.state(42, 1000) == PeerSessionState::unprovisioned);
  CHECK(sessions.provision_peer(0) == PeerSessionResult::invalid);
  CHECK(sessions.provision_peer(42) == PeerSessionResult::accepted);
  CHECK(sessions.provision_peer(42) == PeerSessionResult::already_provisioned);
  CHECK(sessions.state(42, 1001) == PeerSessionState::provisioned);

  SessionVerification verified{true, true, 42, 1, 10000};
  CHECK(sessions.establish(42, verified, 1100) == PeerSessionResult::accepted);
  CHECK(sessions.is_authenticated(42, 1200));
  CHECK(sessions.session_epoch(42, 1200) == 1);

  auto stale = verified;
  stale.session_epoch = 1;
  CHECK(sessions.establish(42, stale, 1300) == PeerSessionResult::stale_epoch);
  auto missing_auth = verified;
  missing_auth.session_epoch = 2;
  missing_auth.authentication_verified = false;
  CHECK(sessions.establish(42, missing_auth, 1300) == PeerSessionResult::unauthenticated);
  auto missing_authz = verified;
  missing_authz.session_epoch = 2;
  missing_authz.authorization_verified = false;
  CHECK(sessions.establish(42, missing_authz, 1300) == PeerSessionResult::unauthorized);
  auto mismatch = verified;
  mismatch.session_epoch = 2;
  mismatch.authenticated_peer_id = 99;
  CHECK(sessions.establish(42, mismatch, 1300) == PeerSessionResult::identity_mismatch);
  auto excessive = verified;
  excessive.session_epoch = 2;
  excessive.expires_at_ms = 1300 + PeerSessionRegistry::kMaximumSessionLifetimeMs + 1;
  CHECK(sessions.establish(42, excessive, 1300) == PeerSessionResult::excessive_lifetime);
  auto already_expired = verified;
  already_expired.session_epoch = 2;
  already_expired.expires_at_ms = 1300;
  CHECK(sessions.establish(42, already_expired, 1300) == PeerSessionResult::expired_session);

  CHECK(sessions.disconnect(42, 1400) == PeerSessionResult::accepted);
  CHECK(sessions.state(42, 1401) == PeerSessionState::disconnected);
  CHECK(!sessions.is_authenticated(42, 1401));

  // Reconnection requires a fresh adapter-authenticated epoch.
  auto reconnect = verified;
  reconnect.session_epoch = 2;
  reconnect.expires_at_ms = 9000;
  CHECK(sessions.establish(42, reconnect, 1500) == PeerSessionResult::accepted);
  CHECK(sessions.session_epoch(42, 1501) == 2);
  CHECK(sessions.expire(9000) == 1);
  CHECK(sessions.state(42, 9000) == PeerSessionState::expired);
  CHECK(sessions.session_epoch(42, 9000) == 0);

  auto after_expiry = reconnect;
  after_expiry.session_epoch = 2;
  after_expiry.expires_at_ms = 12000;
  CHECK(sessions.establish(42, after_expiry, 9100) == PeerSessionResult::stale_epoch);
  after_expiry.session_epoch = 3;
  CHECK(sessions.establish(42, after_expiry, 9100) == PeerSessionResult::accepted);

  CHECK(sessions.revoke(42, 9200) == PeerSessionResult::accepted);
  CHECK(sessions.state(42, 9201) == PeerSessionState::revoked);
  CHECK(sessions.establish(42, reconnect, 9300) == PeerSessionResult::unknown_peer);
  CHECK(sessions.provision_peer(42) == PeerSessionResult::accepted);
  CHECK(sessions.state(42, 9301) == PeerSessionState::provisioned);
  auto replay_epoch = reconnect;
  replay_epoch.session_epoch = 3;
  replay_epoch.expires_at_ms = 15000;
  CHECK(sessions.establish(42, replay_epoch, 9400) == PeerSessionResult::stale_epoch);
  replay_epoch.session_epoch = 4;
  CHECK(sessions.establish(42, replay_epoch, 9400) == PeerSessionResult::accepted);

  PeerSessionState rollback_state = PeerSessionState::revoked;
  CHECK(sessions.query_state(42, 9399, rollback_state) ==
        PeerSessionResult::clock_regression);
  CHECK(rollback_state == PeerSessionState::revoked);
  CHECK(sessions.state(42, 9500) == PeerSessionState::authenticated);

  PeerSessionRegistry disconnected_expiry;
  CHECK(disconnected_expiry.provision_peer(7) == PeerSessionResult::accepted);
  SessionVerification short_session{true, true, 7, 1, 2000};
  CHECK(disconnected_expiry.establish(7, short_session, 1100) ==
        PeerSessionResult::accepted);
  CHECK(disconnected_expiry.disconnect(7, 1200) == PeerSessionResult::accepted);
  CHECK(disconnected_expiry.expire(2000) == 1);
  CHECK(disconnected_expiry.state(7, 2000) == PeerSessionState::expired);

  PeerSessionRegistry bounded;
  for (std::uint64_t id = 1; id <= PeerSessionRegistry::kPeerCapacity; ++id)
    CHECK(bounded.provision_peer(id) == PeerSessionResult::accepted);
  CHECK(bounded.provisioned_count() == PeerSessionRegistry::kPeerCapacity);
  CHECK(bounded.provision_peer(99) == PeerSessionResult::capacity);

  // A new session epoch permits the caller to reset volatile admission
  // windows, but does not change peer provisioning or bypass verification.
  SquadAdmissionGate gate;
  CHECK(gate.authorize_peer(42) == AdmissionResult::accepted);
  WearerStatusMessage status{};
  status.pseudonymous_sender_id = 42;
  status.observation.sequence_number = 8;
  status.observation.created_at_ms = 1000;
  status.observation.expires_at_ms = 5000;
  status.observation.confidence = 0.8f;
  status.status = WearerStatus::needs_check_in;
  TransportVerification transport{true, true, 42, 64};
  CHECK(gate.admit(status, transport, 2000) == AdmissionResult::accepted);
  CHECK(gate.reset_peer_replay_state(42));
  status.observation.sequence_number = 1;
  CHECK(gate.admit(status, transport, 2200) == AdmissionResult::accepted);
  CHECK(!gate.reset_peer_replay_state(77));

  // Offline/local operation has no dependency on a peer session being present.
  PeerSessionRegistry offline;
  CHECK(offline.state(123, 1000) == PeerSessionState::unprovisioned);
  CHECK(offline.provisioned_count() == 0);
  return 0;
}
